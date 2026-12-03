/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/core/register.h"
#include "hw/core/resettable.h"
#include "hw/core/irq.h"
#include "hw/i2c/i2c.h"
#include "hw/misc/adv7280.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "trace.h"

#define ADV7280_NUM_REGS                0x100
#define ADV7280_MAP_SELECT              0x0e
#define ADV7280_POWER                   0x0f
#define ADV7280_STATUS1                 0x10
#define ADV7280_IDENT                   0x11
#define ADV7280_STATUS1_IN_LOCK         BIT(0)
#define ADV7280_STATUS1_LOST_LOCK       BIT(1)
#define ADV7280_STATUS1_FSC_LOCK        BIT(2)
#define ADV7280_INTRQ_CONFIG1           0x40
#define ADV7280_INTRQ_STATUS1           0x42
#define ADV7280_INTRQ_CLEAR1            0x43
#define ADV7280_INTRQ_MASK1             0x44
#define ADV7280_INTRQ_SD_LOCK           BIT(0)
#define ADV7280_INTRQ_SD_UNLOCK         BIT(1)
#define ADV7280_INTRQ_LOCK_MASK         (ADV7280_INTRQ_SD_LOCK | \
                                         ADV7280_INTRQ_SD_UNLOCK)
#define ADV7280_INTRQ_OUTPUT_MASK       0x03
#define ADV7280_INTRQ_DURATION_MASK     0xc0
#define ADV7280_INTRQ_RESERVED_OUTPUT   0x03
#define ADV7280_INTRQ_PERIOD_NS         35
#define ADV7280_MAP_MASK                0x60
#define ADV7280_POWERDOWN_BIT           BIT(5)
#define ADV7280_SOFTWARE_RESET_BIT      BIT(7)
#define ADV7280_RESET_PIN_MIN_NS        (5 * NANOSECONDS_PER_SECOND / 1000)
#define ADV7280_SOFTWARE_RESET_NS       (2 * NANOSECONDS_PER_SECOND / 1000)

enum {
    ADV7280_GPIO_PWRDWN,
    ADV7280_GPIO_RESET_N,
    ADV7280_GPIO_INPUTS,
};

enum {
    ADV7280_OUT_INTRQ,
    ADV7280_OUT_VST,
    ADV7280_GPIO_OUTPUTS,
};

typedef struct ADV7280RegDef {
    uint8_t addr;
    const char *name;
    uint8_t reset;
    uint8_t ro;
    uint8_t rsvd;
} ADV7280RegDef;

static const ADV7280RegDef adv7280_reg_defs[] = {
    { 0x00, "INPUT_CTRL", 0x0e, 0, 0 },
    { 0x01, "VIDEO_SEL1", 0xc8, 0, 0 },
    { 0x02, "VIDEO_SEL2", 0x04, 0, 0 },
    { 0x03, "OUTPUT_CTRL", 0x4c, 0, 0 },
    { 0x04, "EXT_OUTPUT_CTRL", 0x35, 0, 0 },
    { 0x07, "AUTODETECT", 0x7f, 0, 0 },
    { 0x08, "CONTRAST", 0x80, 0, 0 },
    { 0x0a, "BRIGHTNESS", 0x00, 0, 0 },
    { 0x0b, "HUE", 0x00, 0, 0 },
    { 0x0c, "DEFAULT_Y", 0x36, 0, 0 },
    { 0x0d, "DEFAULT_C", 0x7c, 0, 0 },
    { ADV7280_MAP_SELECT, "ADI_CTRL1", 0x00, 0, 0x9f },
    { ADV7280_POWER, "POWER", 0x20, 0, 0x5f },
    /* STATUS1 is dynamic; zero is only a deterministic emulator reset value. */
    { ADV7280_STATUS1, "STATUS1", 0x00, 0xff, 0 },
    { ADV7280_IDENT, "IDENT", 0x42, 0xff, 0 },
    { ADV7280_INTRQ_CONFIG1, "INTRQ_CONFIG1", 0x00, 0, 0x08 },
    { ADV7280_INTRQ_STATUS1, "INTRQ_STATUS1", 0x00, 0xff, 0 },
    { ADV7280_INTRQ_MASK1, "INTRQ_MASK1", 0x00, 0, 0x9c },
};

struct ADV7280State {
    I2CSlave parent_obj;

    uint8_t regs[ADV7280_NUM_REGS];
    RegisterInfo reg_info[ADV7280_NUM_REGS];
    RegisterAccessInfo reg_access[ADV7280_NUM_REGS];
    uint8_t reg_pointer;
    uint8_t active_map;
    bool expect_reg_address;
    bool pwrdown_pin_level;
    bool reset_pin_asserted;
    bool reset_applied;
    bool software_reset_active;
    bool intrq_level_high;
    bool intrq_test_override;
    bool intrq_pulse_active;
    int64_t intrq_remaining_ns;
    bool vst_level_high;
    qemu_irq gpio_out[ADV7280_GPIO_OUTPUTS];
    QEMUTimer *reset_timer;
    QEMUTimer *software_reset_timer;
    QEMUTimer *intrq_timer;
};

static void adv7280_update_intrq(ADV7280State *s);

static uint8_t adv7280_pending_intrq(ADV7280State *s)
{
    return s->regs[ADV7280_INTRQ_STATUS1] &
           s->regs[ADV7280_INTRQ_MASK1] & ADV7280_INTRQ_LOCK_MASK;
}

static void adv7280_update_intrq(ADV7280State *s)
{
    uint8_t output_mode = s->regs[ADV7280_INTRQ_CONFIG1] &
                          ADV7280_INTRQ_OUTPUT_MASK;
    bool active;
    bool level_high;

    if (s->intrq_test_override) {
        level_high = s->intrq_level_high;
    } else {
        if (output_mode == ADV7280_INTRQ_RESERVED_OUTPUT) {
            active = false;
        } else if ((s->regs[ADV7280_INTRQ_CONFIG1] &
                    ADV7280_INTRQ_DURATION_MASK) ==
                   ADV7280_INTRQ_DURATION_MASK) {
            active = adv7280_pending_intrq(s) != 0;
        } else {
            active = s->intrq_pulse_active;
        }

        /* GPIO carries a logic level; open drain uses the board pull-up. */
        level_high = output_mode == 2 ? active : !active;
    }

    s->intrq_level_high = level_high;
    qemu_set_irq(s->gpio_out[ADV7280_OUT_INTRQ], level_high);
    trace_adv7280_gpio("intrq", level_high);
}

static void adv7280_trigger_intrq(ADV7280State *s)
{
    static const uint8_t cycles[] = { 3, 15, 63 };
    unsigned int duration =
        (s->regs[ADV7280_INTRQ_CONFIG1] & ADV7280_INTRQ_DURATION_MASK) >> 6;

    if (s->intrq_test_override || !adv7280_pending_intrq(s) ||
        (s->regs[ADV7280_INTRQ_CONFIG1] & ADV7280_INTRQ_OUTPUT_MASK) ==
        ADV7280_INTRQ_RESERVED_OUTPUT) {
        adv7280_update_intrq(s);
        return;
    }

    if (duration < ARRAY_SIZE(cycles)) {
        s->intrq_pulse_active = true;
        timer_mod_ns(s->intrq_timer,
                     qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                     cycles[duration] * ADV7280_INTRQ_PERIOD_NS);
    }
    adv7280_update_intrq(s);
}

static void adv7280_intrq_timer(void *opaque)
{
    ADV7280State *s = opaque;

    s->intrq_pulse_active = false;
    adv7280_update_intrq(s);
}

static void adv7280_update_power_trace(ADV7280State *s)
{
    bool reg_powerdown = s->regs[ADV7280_POWER] & ADV7280_POWERDOWN_BIT;
    bool pin_powerdown = !s->pwrdown_pin_level;

    trace_adv7280_powerdown(reg_powerdown, s->pwrdown_pin_level,
                            reg_powerdown || pin_powerdown);
}

static void adv7280_load_defaults(ADV7280State *s)
{
    unsigned int i;

    timer_del(s->intrq_timer);
    s->intrq_pulse_active = false;
    s->intrq_test_override = false;
    s->active_map = 0;
    for (i = 0; i < ARRAY_SIZE(adv7280_reg_defs); i++) {
        register_reset(&s->reg_info[adv7280_reg_defs[i].addr]);
    }
    s->reg_pointer = 0;
    s->expect_reg_address = true;
    s->regs[ADV7280_INTRQ_STATUS1] = 0;
    adv7280_update_intrq(s);
    adv7280_update_power_trace(s);
}

static uint64_t adv7280_register_read_post(RegisterInfo *reg,
                                           uint64_t value)
{
    ADV7280State *s = ADV7280(reg->opaque);

    trace_adv7280_register_read(s->active_map, reg->access->addr, value);
    return value;
}

static void adv7280_map_select_post_write(RegisterInfo *reg, uint64_t value)
{
    ADV7280State *s = ADV7280(reg->opaque);

    s->active_map = (value & ADV7280_MAP_MASK) >> 5;
    trace_adv7280_map_select(s->active_map);
}

static void adv7280_intrq_mask_post_write(RegisterInfo *reg, uint64_t value)
{
    ADV7280State *s = ADV7280(reg->opaque);

    adv7280_trigger_intrq(s);
}

static void adv7280_power_post_write(RegisterInfo *reg, uint64_t value)
{
    ADV7280State *s = ADV7280(reg->opaque);

    if (value & ADV7280_SOFTWARE_RESET_BIT) {
        s->software_reset_active = true;
        adv7280_load_defaults(s);
        timer_mod_ns(s->software_reset_timer,
                     qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                     ADV7280_SOFTWARE_RESET_NS);
        trace_adv7280_reset("software", true, true);
    } else {
        adv7280_update_power_trace(s);
    }
}

static void adv7280_register_write(ADV7280State *s, uint8_t addr,
                                   uint8_t value)
{
    RegisterInfo *reg;
    uint8_t old_value;

    if (s->active_map == 1 && addr == ADV7280_INTRQ_CLEAR1) {
        s->regs[ADV7280_INTRQ_STATUS1] &=
            ~(value & ADV7280_INTRQ_LOCK_MASK);
        trace_adv7280_register_write(s->active_map, addr, value);
        adv7280_update_intrq(s);
        return;
    }

    reg = &s->reg_info[addr];
    old_value = s->regs[addr];

    if (reg->access->ro && ((old_value ^ value) & reg->access->ro)) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      TYPE_ADV7280 ": write changed read-only bits in %s: "
                      "0x%02x\n", reg->access->name, value);
    }

    register_write(reg, value, 0xff, TYPE_ADV7280, false);
    trace_adv7280_register_write(s->active_map, addr, s->regs[addr]);
    if (s->active_map == 1 && addr == ADV7280_INTRQ_CONFIG1) {
        timer_del(s->intrq_timer);
        s->intrq_pulse_active = false;
        adv7280_update_intrq(s);
    }
}

static const ADV7280RegDef *adv7280_find_reg(uint8_t addr)
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(adv7280_reg_defs); i++) {
        if (adv7280_reg_defs[i].addr == addr) {
            return &adv7280_reg_defs[i];
        }
    }
    return NULL;
}

static bool adv7280_reg_available(ADV7280State *s, uint8_t addr)
{
    if (addr == ADV7280_MAP_SELECT) {
        return true;
    }
    if (s->active_map == 0) {
        return adv7280_find_reg(addr) != NULL;
    }
    if (s->active_map == 1) {
        return addr == ADV7280_INTRQ_CONFIG1 ||
               addr == ADV7280_INTRQ_STATUS1 ||
               addr == ADV7280_INTRQ_CLEAR1 ||
               addr == ADV7280_INTRQ_MASK1;
    }
    return false;
}

static bool adv7280_reg_readable(ADV7280State *s, uint8_t addr)
{
    return adv7280_reg_available(s, addr) &&
           !(s->active_map == 1 && addr == ADV7280_INTRQ_CLEAR1);
}

static void adv7280_unimplemented(ADV7280State *s, uint8_t addr,
                                  bool is_write, uint8_t value)
{
    qemu_log_mask(LOG_UNIMP,
                  TYPE_ADV7280 ": unsupported map %u register 0x%02x "
                  "%s value 0x%02x\n", s->active_map, addr,
                  is_write ? "write" : "read", value);
    trace_adv7280_unimplemented(s->active_map, addr, is_write, value);
}

static int adv7280_send(I2CSlave *i2c, uint8_t value)
{
    ADV7280State *s = ADV7280(i2c);
    bool software_reset_write;

    if (s->reset_pin_asserted || s->software_reset_active) {
        return 1;
    }

    if (s->expect_reg_address) {
        if (!adv7280_reg_available(s, value)) {
            adv7280_unimplemented(s, value, false, 0);
            return 1;
        }
        s->reg_pointer = value;
        s->expect_reg_address = false;
        return 0;
    }

    if (!adv7280_reg_available(s, s->reg_pointer)) {
        adv7280_unimplemented(s, s->reg_pointer, true, value);
        return 1;
    }

    software_reset_write = s->reg_pointer == ADV7280_POWER &&
                           s->active_map == 0 &&
                           (value & ADV7280_SOFTWARE_RESET_BIT);
    adv7280_register_write(s, s->reg_pointer, value);
    s->reg_pointer++;

    return software_reset_write ? 1 : 0;
}

static uint8_t adv7280_recv(I2CSlave *i2c)
{
    ADV7280State *s = ADV7280(i2c);
    uint8_t value;

    if (s->reset_pin_asserted || s->software_reset_active) {
        return 0xff;
    }
    if (!adv7280_reg_readable(s, s->reg_pointer)) {
        adv7280_unimplemented(s, s->reg_pointer, false, 0);
        return 0xff;
    }

    value = register_read(&s->reg_info[s->reg_pointer], 0xff,
                          TYPE_ADV7280, false);
    s->reg_pointer++;
    return value;
}

static int adv7280_event(I2CSlave *i2c, enum i2c_event event)
{
    ADV7280State *s = ADV7280(i2c);

    if (s->reset_pin_asserted || s->software_reset_active) {
        return 1;
    }

    switch (event) {
    case I2C_START_SEND:
        s->expect_reg_address = true;
        break;
    case I2C_START_RECV:
        if (!adv7280_reg_readable(s, s->reg_pointer)) {
            adv7280_unimplemented(s, s->reg_pointer, false, 0);
            return 1;
        }
        break;
    case I2C_FINISH:
    case I2C_NACK:
    case I2C_START_SEND_ASYNC:
        break;
    }
    return 0;
}

static void adv7280_gpio_input(void *opaque, int line, int level)
{
    ADV7280State *s = opaque;

    switch (line) {
    case ADV7280_GPIO_PWRDWN:
        s->pwrdown_pin_level = !!level;
        trace_adv7280_gpio("pwrdown", !!level);
        adv7280_update_power_trace(s);
        break;
    case ADV7280_GPIO_RESET_N:
        if (s->reset_pin_asserted == !level) {
            break;
        }
        s->reset_pin_asserted = !level;
        trace_adv7280_reset_pin(s->reset_pin_asserted,
                                s->reset_applied);
        if (s->reset_pin_asserted) {
            timer_del(s->software_reset_timer);
            s->reset_applied = false;
            s->software_reset_active = false;
            timer_mod_ns(s->reset_timer,
                         qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                         ADV7280_RESET_PIN_MIN_NS);
        } else {
            timer_del(s->reset_timer);
            s->reset_applied = false;
        }
        break;
    default:
        g_assert_not_reached();
    }
}

static void adv7280_reset_timer(void *opaque)
{
    ADV7280State *s = opaque;

    if (s->reset_pin_asserted) {
        adv7280_load_defaults(s);
        s->reset_applied = true;
        trace_adv7280_reset_pin(true, true);
    }
}

static void adv7280_software_reset_timer(void *opaque)
{
    ADV7280State *s = opaque;

    s->software_reset_active = false;
    trace_adv7280_reset("software", false, true);
}

static void adv7280_set_intrq_level_high(Object *obj, bool level,
                                         Error **errp)
{
    ADV7280State *s = ADV7280(obj);

    s->intrq_level_high = level;
    s->intrq_test_override = true;
    qemu_set_irq(s->gpio_out[ADV7280_OUT_INTRQ], level);
    trace_adv7280_gpio("intrq", level);
}

static bool adv7280_get_intrq_level_high(Object *obj, Error **errp)
{
    return ADV7280(obj)->intrq_level_high;
}

static void adv7280_set_input_locked(Object *obj, bool level, Error **errp)
{
    ADV7280State *s = ADV7280(obj);
    bool was_locked = s->regs[ADV7280_STATUS1] & ADV7280_STATUS1_IN_LOCK;

    if (level && !was_locked) {
        s->regs[ADV7280_STATUS1] |= ADV7280_STATUS1_IN_LOCK;
        s->regs[ADV7280_INTRQ_STATUS1] |= ADV7280_INTRQ_SD_LOCK;
        adv7280_trigger_intrq(s);
    } else if (!level && was_locked) {
        s->regs[ADV7280_STATUS1] &= ~ADV7280_STATUS1_IN_LOCK;
        s->regs[ADV7280_STATUS1] |= ADV7280_STATUS1_LOST_LOCK;
        s->regs[ADV7280_INTRQ_STATUS1] |= ADV7280_INTRQ_SD_UNLOCK;
        adv7280_trigger_intrq(s);
    }
    trace_adv7280_status1_lock(s->regs[ADV7280_STATUS1] &
                               ADV7280_STATUS1_IN_LOCK,
                               s->regs[ADV7280_STATUS1] &
                               ADV7280_STATUS1_FSC_LOCK);
}

static bool adv7280_get_input_locked(Object *obj, Error **errp)
{
    return ADV7280(obj)->regs[ADV7280_STATUS1] & ADV7280_STATUS1_IN_LOCK;
}

static void adv7280_set_fsc_locked(Object *obj, bool level, Error **errp)
{
    ADV7280State *s = ADV7280(obj);

    if (level) {
        s->regs[ADV7280_STATUS1] |= ADV7280_STATUS1_FSC_LOCK;
    } else {
        s->regs[ADV7280_STATUS1] &= ~ADV7280_STATUS1_FSC_LOCK;
    }
    trace_adv7280_status1_lock(s->regs[ADV7280_STATUS1] &
                               ADV7280_STATUS1_IN_LOCK,
                               s->regs[ADV7280_STATUS1] &
                               ADV7280_STATUS1_FSC_LOCK);
}

static bool adv7280_get_fsc_locked(Object *obj, Error **errp)
{
    return ADV7280(obj)->regs[ADV7280_STATUS1] & ADV7280_STATUS1_FSC_LOCK;
}

static void adv7280_set_vst_level_high(Object *obj, bool level,
                                       Error **errp)
{
    ADV7280State *s = ADV7280(obj);

    s->vst_level_high = level;
    qemu_set_irq(s->gpio_out[ADV7280_OUT_VST], level);
    trace_adv7280_gpio("vst", level);
}

static bool adv7280_get_vst_level_high(Object *obj, Error **errp)
{
    return ADV7280(obj)->vst_level_high;
}

static void adv7280_reset_hold(Object *obj, ResetType type)
{
    ADV7280State *s = ADV7280(obj);

    timer_del(s->reset_timer);
    timer_del(s->software_reset_timer);
    s->reset_pin_asserted = true;
    s->reset_applied = true;
    s->software_reset_active = false;
    s->pwrdown_pin_level = false;
    s->intrq_level_high = true;
    s->vst_level_high = false;
    adv7280_load_defaults(s);
    qemu_set_irq(s->gpio_out[ADV7280_OUT_VST], false);
    trace_adv7280_reset("device", true, true);
}

static int adv7280_pre_save(void *opaque)
{
    ADV7280State *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    s->intrq_remaining_ns = timer_pending(s->intrq_timer) ?
        MAX((int64_t)timer_expire_time_ns(s->intrq_timer) - now, 0) : 0;
    return 0;
}

static int adv7280_post_load(void *opaque, int version_id)
{
    ADV7280State *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (version_id < 2) {
        s->intrq_test_override = false;
        s->intrq_pulse_active = false;
    }
    if (version_id >= 3) {
        timer_del(s->intrq_timer);
        if (s->intrq_pulse_active &&
            (s->regs[ADV7280_INTRQ_CONFIG1] &
             ADV7280_INTRQ_DURATION_MASK) != ADV7280_INTRQ_DURATION_MASK) {
            timer_mod_ns(s->intrq_timer,
                         now + MAX(s->intrq_remaining_ns, 0));
        }
    }

    adv7280_update_intrq(s);
    qemu_set_irq(s->gpio_out[ADV7280_OUT_VST], s->vst_level_high);
    adv7280_update_power_trace(s);
    return 0;
}

static const VMStateDescription vmstate_adv7280 = {
    .name = TYPE_ADV7280,
    .version_id = 3,
    .minimum_version_id = 1,
    .pre_save = adv7280_pre_save,
    .post_load = adv7280_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, ADV7280State),
        VMSTATE_UINT8_ARRAY(regs, ADV7280State, ADV7280_NUM_REGS),
        VMSTATE_UINT8(reg_pointer, ADV7280State),
        VMSTATE_UINT8(active_map, ADV7280State),
        VMSTATE_BOOL(expect_reg_address, ADV7280State),
        VMSTATE_BOOL(pwrdown_pin_level, ADV7280State),
        VMSTATE_BOOL(reset_pin_asserted, ADV7280State),
        VMSTATE_BOOL(reset_applied, ADV7280State),
        VMSTATE_BOOL(software_reset_active, ADV7280State),
        VMSTATE_BOOL(intrq_level_high, ADV7280State),
        VMSTATE_BOOL_V(intrq_test_override, ADV7280State, 2),
        VMSTATE_BOOL_V(intrq_pulse_active, ADV7280State, 2),
        VMSTATE_BOOL(vst_level_high, ADV7280State),
        VMSTATE_TIMER_PTR(reset_timer, ADV7280State),
        VMSTATE_TIMER_PTR(software_reset_timer, ADV7280State),
        VMSTATE_TIMER_PTR_V(intrq_timer, ADV7280State, 2),
        VMSTATE_INT64_V(intrq_remaining_ns, ADV7280State, 3),
        VMSTATE_END_OF_LIST()
    }
};

static void adv7280_realize(DeviceState *dev, Error **errp)
{
    ADV7280State *s = ADV7280(dev);

    qdev_init_gpio_in(dev, adv7280_gpio_input, ADV7280_GPIO_INPUTS);
    qdev_init_gpio_out(dev, s->gpio_out, ADV7280_GPIO_OUTPUTS);
    qemu_set_irq(s->gpio_out[ADV7280_OUT_INTRQ], s->intrq_level_high);
    qemu_set_irq(s->gpio_out[ADV7280_OUT_VST], s->vst_level_high);
}

static void adv7280_instance_init(Object *obj)
{
    ADV7280State *s = ADV7280(obj);
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(adv7280_reg_defs); i++) {
        const ADV7280RegDef *def = &adv7280_reg_defs[i];
        RegisterAccessInfo *access = &s->reg_access[def->addr];

        *access = (RegisterAccessInfo) {
            .name = def->name,
            .ro = def->ro,
            .reset = def->reset,
            .rsvd = def->rsvd,
            .addr = def->addr,
            .post_read = adv7280_register_read_post,
        };
        s->reg_info[def->addr] = (RegisterInfo) {
            .data = &s->regs[def->addr],
            .data_size = sizeof(s->regs[def->addr]),
            .access = access,
            .opaque = s,
        };
    }
    s->reg_access[ADV7280_MAP_SELECT].post_write =
        adv7280_map_select_post_write;
    s->reg_access[ADV7280_POWER].post_write = adv7280_power_post_write;
    s->reg_access[ADV7280_STATUS1].cor = ADV7280_STATUS1_LOST_LOCK;
    s->reg_access[ADV7280_INTRQ_MASK1].post_write =
        adv7280_intrq_mask_post_write;
    s->expect_reg_address = true;
    s->reset_pin_asserted = true;
    s->reset_applied = true;
    s->pwrdown_pin_level = false;
    s->intrq_level_high = true;
    s->reset_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                  adv7280_reset_timer, s);
    s->software_reset_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                          adv7280_software_reset_timer, s);
    s->intrq_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                  adv7280_intrq_timer, s);
}

static void adv7280_instance_finalize(Object *obj)
{
    ADV7280State *s = ADV7280(obj);

    timer_free(s->reset_timer);
    timer_free(s->software_reset_timer);
    timer_free(s->intrq_timer);
}

static void adv7280_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *sc = I2C_SLAVE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    sc->send = adv7280_send;
    sc->recv = adv7280_recv;
    sc->event = adv7280_event;
    rc->phases.hold = adv7280_reset_hold;
    dc->realize = adv7280_realize;
    dc->desc = "Analog Devices ADV7280 SD video decoder";
    dc->vmsd = &vmstate_adv7280;

    object_class_property_add_bool(klass, "intrq-level-high",
                                   adv7280_get_intrq_level_high,
                                   adv7280_set_intrq_level_high);
    object_class_property_set_description(klass, "intrq-level-high",
        "Override the modeled INTRQ output with a raw logic-level test stimulus");
    object_class_property_add_bool(klass, "input-locked",
                                   adv7280_get_input_locked,
                                   adv7280_set_input_locked);
    object_class_property_set_description(klass, "input-locked",
        "Inject the current User-map STATUS1 IN_LOCK status bit");
    object_class_property_add_bool(klass, "fsc-locked",
                                   adv7280_get_fsc_locked,
                                   adv7280_set_fsc_locked);
    object_class_property_set_description(klass, "fsc-locked",
        "Inject the current User-map STATUS1 FSC_LOCK status bit");
    object_class_property_add_bool(klass, "vst-level-high",
                                   adv7280_get_vst_level_high,
                                   adv7280_set_vst_level_high);
    object_class_property_set_description(klass, "vst-level-high",
        "Inject the raw electrical level on the captured VST GPIO");
}

static const TypeInfo adv7280_type_info = {
    .name = TYPE_ADV7280,
    .parent = TYPE_I2C_SLAVE,
    .instance_size = sizeof(ADV7280State),
    .instance_init = adv7280_instance_init,
    .instance_finalize = adv7280_instance_finalize,
    .class_init = adv7280_class_init,
};

static void adv7280_register_types(void)
{
    type_register_static(&adv7280_type_info);
}

type_init(adv7280_register_types)
