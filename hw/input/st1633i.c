/*
 * Sitronix ST1633I capacitive touch controller (I2C register interface).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "hw/core/register.h"
#include "hw/core/resettable.h"
#include "hw/core/irq.h"
#include "hw/input/st1633i.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "ui/input.h"
#include "trace.h"

#define ST1633I_NUM_REGS             0x100

#define ST1633I_FIRMWARE_VERSION     0x00
#define ST1633I_STATUS_REG           0x01
#define ST1633I_DEVICE_CONTROL       0x02
#define ST1633I_TIMEOUT_TO_IDLE      0x03
#define ST1633I_XY_RESOLUTION_HIGH   0x04
#define ST1633I_X_RESOLUTION_LOW     0x05
#define ST1633I_Y_RESOLUTION_LOW     0x06
#define ST1633I_DEVICE_CONTROL2      0x09
#define ST1633I_FW_REVISION_3        0x0c
#define ST1633I_FINGERS              0x10
#define ST1633I_KEYS_REG             0x11
#define ST1633I_XY0_COORD_H          0x12
#define ST1633I_X0_COORD_L           0x13
#define ST1633I_Y0_COORD_L           0x14
#define ST1633I_A_SLOT0_EXTRA        0x15
#define ST1633I_MAX_NUM_TOUCHES      0x3f
#define ST1633I_DATA_0_HIGH          0x40
#define ST1633I_DATA_0_LOW           0x41
#define ST1633I_MISC_CONTROL         0xf1
#define ST1633I_SMART_WAKE_UP        0xf2
#define ST1633I_CHIP_ID              0xf4
#define ST1633I_NUM_X                0xf5
#define ST1633I_NUM_Y                0xf6
#define ST1633I_SENSING_MODE         0xf0
#define ST1633I_PAGE_REG             0xff

#define ST1633I_CHIP_ID_VALUE        6
#define ST1633I_NUM_X_VALUE          21
#define ST1633I_NUM_Y_VALUE          12
#define ST1633I_DEFAULT_X            512
#define ST1633I_DEFAULT_Y            300
#define ST1633I_MAX_X                1023
#define ST1633I_MAX_Y                599
#define ST1633I_COORD_VALID          0x80
#define ST1633I_RESET_PULSE_NS       1000

struct ST1633IState {
    I2CSlave parent_obj;

    uint8_t regs[ST1633I_NUM_REGS];
    RegisterInfo reg_info[ST1633I_NUM_REGS];
    RegisterAccessInfo reg_access[ST1633I_NUM_REGS];

    uint8_t reg_pointer;
    bool expect_reg_address;
    bool touch_active;
    uint32_t touch_x;
    uint32_t touch_y;
    bool report_pending;
    bool report_read_in_progress;
    uint8_t report_read_count;
    QemuInputHandlerState *input_handler;
    bool reset_asserted;
    bool reset_effective;
    QEMUTimer *reset_timer;
    qemu_irq irq;
};

static bool st1633i_reg_supported(uint8_t addr)
{
    switch (addr) {
    case ST1633I_FIRMWARE_VERSION:
    case ST1633I_STATUS_REG:
    case ST1633I_DEVICE_CONTROL:
    case ST1633I_TIMEOUT_TO_IDLE:
    case ST1633I_XY_RESOLUTION_HIGH:
    case ST1633I_X_RESOLUTION_LOW:
    case ST1633I_Y_RESOLUTION_LOW:
    case ST1633I_DEVICE_CONTROL2:
    case ST1633I_FW_REVISION_3:
    case 0x0d:
    case 0x0e:
    case 0x0f:
    case ST1633I_FINGERS:
    case ST1633I_KEYS_REG:
    case ST1633I_XY0_COORD_H:
    case ST1633I_X0_COORD_L:
    case ST1633I_Y0_COORD_L:
    case ST1633I_A_SLOT0_EXTRA:
    case ST1633I_MAX_NUM_TOUCHES:
    case ST1633I_DATA_0_HIGH:
    case ST1633I_DATA_0_LOW:
    case ST1633I_SENSING_MODE:
    case ST1633I_MISC_CONTROL:
    case ST1633I_SMART_WAKE_UP:
    case ST1633I_CHIP_ID:
    case ST1633I_NUM_X:
    case ST1633I_NUM_Y:
    case ST1633I_PAGE_REG:
        return true;
    default:
        return false;
    }
}

static bool st1633i_reg_read_only(uint8_t addr)
{
    switch (addr) {
    case ST1633I_FIRMWARE_VERSION:
    case ST1633I_STATUS_REG:
    case ST1633I_XY_RESOLUTION_HIGH:
    case ST1633I_X_RESOLUTION_LOW:
    case ST1633I_Y_RESOLUTION_LOW:
    case ST1633I_FW_REVISION_3:
    case 0x0d:
    case 0x0e:
    case 0x0f:
    case ST1633I_FINGERS:
    case ST1633I_KEYS_REG:
    case ST1633I_XY0_COORD_H:
    case ST1633I_X0_COORD_L:
    case ST1633I_Y0_COORD_L:
    case ST1633I_A_SLOT0_EXTRA:
    case ST1633I_MAX_NUM_TOUCHES:
    case ST1633I_SENSING_MODE:
    case ST1633I_CHIP_ID:
    case ST1633I_NUM_X:
    case ST1633I_NUM_Y:
        return true;
    default:
        return false;
    }
}

static uint8_t st1633i_reg_reset_value(uint8_t addr)
{
    switch (addr) {
    case ST1633I_XY_RESOLUTION_HIGH:
        return 0x42;
    case ST1633I_Y_RESOLUTION_LOW:
        return 0x58;
    case ST1633I_FW_REVISION_3:
        return 0x05;
    case 0x0d:
        return 0x0b;
    case 0x0e:
        return 0x03;
    case 0x0f:
        return 0x17;
    case ST1633I_MAX_NUM_TOUCHES:
        return 0x01;
    case ST1633I_SENSING_MODE:
        return 0x02;
    case ST1633I_CHIP_ID:
        return ST1633I_CHIP_ID_VALUE;
    case ST1633I_NUM_X:
        return ST1633I_NUM_X_VALUE;
    case ST1633I_NUM_Y:
        return ST1633I_NUM_Y_VALUE;
    default:
        return 0;
    }
}

static void st1633i_update_sample(ST1633IState *s)
{
    uint32_t x = s->touch_active ? MIN(s->touch_x, ST1633I_MAX_X) : 0;
    uint32_t y = s->touch_active ? MIN(s->touch_y, ST1633I_MAX_Y) : 0;

    s->regs[ST1633I_FINGERS] = s->touch_active ? 1 : 0;
    s->regs[ST1633I_KEYS_REG] = 0;
    s->regs[ST1633I_XY0_COORD_H] = s->touch_active ?
        ST1633I_COORD_VALID | ((x >> 4) & 0x70) | ((y >> 8) & 0x07) : 0;
    s->regs[ST1633I_X0_COORD_L] = x;
    s->regs[ST1633I_Y0_COORD_L] = y;
    /* The captured driver uses a four-byte A-format stride and ignores byte 4. */
    s->regs[ST1633I_A_SLOT0_EXTRA] = 0;
}

static void st1633i_reset_regs(ST1633IState *s);

static void st1633i_reset_pulse_end(void *opaque)
{
    ST1633IState *s = opaque;

    if (s->reset_asserted) {
        s->reset_effective = true;
        trace_st1633i_reset();
        st1633i_reset_regs(s);
    }
}

static void st1633i_update_irq(ST1633IState *s)
{
    int level = s->report_pending ? 0 : 1;

    trace_st1633i_irq(s->report_pending, level);
    qemu_set_irq(s->irq, level);
}

static void st1633i_latch_report(ST1633IState *s)
{
    if (!s->reset_effective) {
        s->report_pending = true;
    }
    st1633i_update_sample(s);
    st1633i_update_irq(s);
}

static void st1633i_reset_regs(ST1633IState *s)
{
    unsigned int i;

    for (i = 0; i < ST1633I_NUM_REGS; i++) {
        register_reset(&s->reg_info[i]);
    }

    s->reg_pointer = 0;
    s->expect_reg_address = true;
    s->touch_active = false;
    s->touch_x = ST1633I_DEFAULT_X;
    s->touch_y = ST1633I_DEFAULT_Y;
    s->report_pending = false;
    s->report_read_in_progress = false;
    s->report_read_count = 0;
    st1633i_update_sample(s);
    st1633i_update_irq(s);
}

static uint8_t st1633i_read_reg(ST1633IState *s, uint8_t addr)
{
    uint8_t value;

    if (!st1633i_reg_supported(addr)) {
        qemu_log_mask(LOG_UNIMP,
                      TYPE_ST1633I ": read from unsupported register 0x%02x\n",
                      addr);
        trace_st1633i_unimplemented(addr, false, 0);
        return 0;
    }

    st1633i_update_sample(s);
    value = register_read(&s->reg_info[addr], 0xff, TYPE_ST1633I, false);
    trace_st1633i_register_read(addr, value);
    return value;
}

static void st1633i_write_reg(ST1633IState *s, uint8_t addr, uint8_t value)
{
    if (!st1633i_reg_supported(addr)) {
        qemu_log_mask(LOG_UNIMP,
                      TYPE_ST1633I ": write to unsupported register 0x%02x "
                      "value 0x%02x\n", addr, value);
        trace_st1633i_unimplemented(addr, true, value);
        return;
    }

    if (st1633i_reg_read_only(addr)) {
        qemu_log_mask(LOG_UNIMP,
                      TYPE_ST1633I ": write to read-only register 0x%02x "
                      "value 0x%02x\n", addr, value);
        trace_st1633i_unimplemented(addr, true, value);
        return;
    }

    register_write(&s->reg_info[addr], value, 0xff, TYPE_ST1633I, false);
    trace_st1633i_register_write(addr, s->regs[addr]);
}

static int st1633i_send(I2CSlave *i2c, uint8_t data)
{
    ST1633IState *s = ST1633I(i2c);

    if (s->expect_reg_address) {
        s->reg_pointer = data;
        s->expect_reg_address = false;
        s->report_read_in_progress = data == ST1633I_KEYS_REG;
        s->report_read_count = 0;
        return 0;
    }

    st1633i_write_reg(s, s->reg_pointer, data);
    s->reg_pointer++;
    return 0;
}

static uint8_t st1633i_recv(I2CSlave *i2c)
{
    ST1633IState *s = ST1633I(i2c);
    uint8_t addr = s->reg_pointer;
    uint8_t value = st1633i_read_reg(s, s->reg_pointer);

    s->reg_pointer++;
    if (s->report_read_in_progress &&
        addr == ST1633I_KEYS_REG + s->report_read_count) {
        s->report_read_count++;
        if (s->report_read_count == 5) {
            s->report_read_in_progress = false;
            s->report_read_count = 0;
            s->report_pending = false;
            st1633i_update_irq(s);
        }
    } else if (s->report_read_in_progress) {
        s->report_read_in_progress = false;
        s->report_read_count = 0;
    }
    return value;
}

static int st1633i_event(I2CSlave *i2c, enum i2c_event event)
{
    ST1633IState *s = ST1633I(i2c);

    switch (event) {
    case I2C_START_SEND:
        s->expect_reg_address = true;
        break;
    case I2C_START_RECV:
        break;
    case I2C_FINISH:
    case I2C_NACK:
    case I2C_START_SEND_ASYNC:
        break;
    }

    return 0;
}

static void st1633i_reset_input(void *opaque, int line, int level)
{
    ST1633IState *s = opaque;
    bool asserted = !level;

    if (s->reset_asserted == asserted) {
        return;
    }

    s->reset_asserted = asserted;
    trace_st1633i_reset_pin(asserted);
    if (asserted) {
        timer_mod(s->reset_timer,
                  qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                  ST1633I_RESET_PULSE_NS);
    } else {
        timer_del(s->reset_timer);
        s->reset_effective = false;
    }
}

static void st1633i_set_touch_active(Object *obj, bool active, Error **errp)
{
    ST1633IState *s = ST1633I(obj);

    s->touch_active = active && !s->reset_effective;
    st1633i_latch_report(s);
    trace_st1633i_touch_update(active, MIN(s->touch_x, ST1633I_MAX_X),
                               MIN(s->touch_y, ST1633I_MAX_Y));
}

static void st1633i_handle_input(DeviceState *dev, QemuConsole *src,
                                QemuInputEvent *evt)
{
    ST1633IState *s = ST1633I(dev);
    uint32_t x = s->touch_x;
    uint32_t y = s->touch_y;
    bool changed = false;

    switch (evt->type) {
    case INPUT_EVENT_KIND_ABS:
        if (evt->abs.axis == INPUT_AXIS_X) {
            x = qemu_input_scale_axis(evt->abs.value, INPUT_EVENT_ABS_MIN,
                                      INPUT_EVENT_ABS_MAX, 0,
                                      ST1633I_MAX_X);
        } else if (evt->abs.axis == INPUT_AXIS_Y) {
            y = qemu_input_scale_axis(evt->abs.value, INPUT_EVENT_ABS_MIN,
                                      INPUT_EVENT_ABS_MAX, 0,
                                      ST1633I_MAX_Y);
        }
        break;
    case INPUT_EVENT_KIND_BTN:
        if (evt->btn.button == INPUT_BUTTON_LEFT) {
            bool active = evt->btn.down && !s->reset_effective;

            changed = active != s->touch_active;
            s->touch_active = active;
        }
        break;
    default:
        break;
    }

    if (x != s->touch_x || y != s->touch_y) {
        s->touch_x = x;
        s->touch_y = y;
        changed |= s->touch_active;
    }
    if (changed) {
        st1633i_latch_report(s);
        trace_st1633i_touch_update(s->touch_active, s->touch_x, s->touch_y);
    }
}

static const QemuInputHandler st1633i_input_handler = {
    .name = "Came XTS7 ST1633I touchscreen",
    .mask = INPUT_EVENT_MASK_ABS | INPUT_EVENT_MASK_BTN,
    .event = st1633i_handle_input,
};

static bool st1633i_get_touch_active(Object *obj, Error **errp)
{
    return ST1633I(obj)->touch_active;
}

static void st1633i_realize(DeviceState *dev, Error **errp)
{
    ST1633IState *s = ST1633I(dev);

    s->reset_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                  st1633i_reset_pulse_end, s);
    qdev_init_gpio_in(dev, st1633i_reset_input, 1);
    qdev_init_gpio_out(dev, &s->irq, 1);
    s->input_handler = qemu_input_handler_register(dev,
                                                    &st1633i_input_handler);
    st1633i_update_irq(s);
}

static void st1633i_unrealize(DeviceState *dev)
{
    ST1633IState *s = ST1633I(dev);

    qemu_input_handler_unregister(s->input_handler);
    s->input_handler = NULL;
    timer_free(s->reset_timer);
    s->reset_timer = NULL;
}

static void st1633i_reset_hold(Object *obj, ResetType type)
{
    ST1633IState *s = ST1633I(obj);

    timer_del(s->reset_timer);
    s->reset_effective = s->reset_asserted;
    trace_st1633i_reset();
    st1633i_reset_regs(s);
}

static int st1633i_post_load(void *opaque, int version_id)
{
    ST1633IState *s = opaque;

    if (version_id < 2) {
        /* v1 reset immediately when asserted and serialized only the pin. */
        timer_del(s->reset_timer);
        s->reset_effective = s->reset_asserted;
    }

    if (version_id < 3) {
        s->report_pending = s->touch_active;
        s->report_read_in_progress = false;
        s->report_read_count = 0;
    }

    st1633i_update_sample(s);
    st1633i_update_irq(s);
    return 0;
}

static const VMStateDescription vmstate_st1633i = {
    .name = TYPE_ST1633I,
    .version_id = 3,
    .minimum_version_id = 1,
    .post_load = st1633i_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, ST1633IState),
        VMSTATE_UINT8_ARRAY(regs, ST1633IState, ST1633I_NUM_REGS),
        VMSTATE_UINT8(reg_pointer, ST1633IState),
        VMSTATE_BOOL(expect_reg_address, ST1633IState),
        VMSTATE_BOOL(touch_active, ST1633IState),
        VMSTATE_UINT32(touch_x, ST1633IState),
        VMSTATE_UINT32(touch_y, ST1633IState),
        VMSTATE_BOOL(reset_asserted, ST1633IState),
        VMSTATE_BOOL_V(reset_effective, ST1633IState, 2),
        VMSTATE_TIMER_PTR_V(reset_timer, ST1633IState, 2),
        VMSTATE_BOOL_V(report_pending, ST1633IState, 3),
        VMSTATE_BOOL_V(report_read_in_progress, ST1633IState, 3),
        VMSTATE_UINT8_V(report_read_count, ST1633IState, 3),
        VMSTATE_END_OF_LIST()
    }
};

static void st1633i_init(Object *obj)
{
    ST1633IState *s = ST1633I(obj);
    unsigned int i;

    for (i = 0; i < ST1633I_NUM_REGS; i++) {
        s->reg_access[i] = (RegisterAccessInfo) {
            .name = "register",
            .ro = 0,
            .reset = st1633i_reg_reset_value(i),
            .addr = i,
        };
        s->reg_info[i] = (RegisterInfo) {
            .data = &s->regs[i],
            .data_size = sizeof(s->regs[i]),
            .access = &s->reg_access[i],
        };
    }

    for (i = 0; i < ST1633I_NUM_REGS; i++) {
        if (st1633i_reg_read_only(i)) {
            s->reg_access[i].ro = 0xff;
        }
    }

    st1633i_reset_regs(s);
}

static void st1633i_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *sc = I2C_SLAVE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    sc->send = st1633i_send;
    sc->recv = st1633i_recv;
    sc->event = st1633i_event;
    rc->phases.hold = st1633i_reset_hold;
    dc->realize = st1633i_realize;
    dc->unrealize = st1633i_unrealize;
    dc->desc = "Sitronix ST1633I I2C capacitive touch controller";
    dc->vmsd = &vmstate_st1633i;

    object_class_property_add_bool(klass, "touch-active",
                                   st1633i_get_touch_active,
                                   st1633i_set_touch_active);
    object_class_property_set_description(klass, "touch-active",
        "Inject a single physical contact in the captured protocol A format");
    object_class_property_add_uint32_ptr(klass, "touch-x",
                                          offsetof(ST1633IState, touch_x),
                                          OBJ_PROP_FLAG_READWRITE);
    object_class_property_add_uint32_ptr(klass, "touch-y",
                                          offsetof(ST1633IState, touch_y),
                                          OBJ_PROP_FLAG_READWRITE);
}

static const TypeInfo st1633i_type_info = {
    .name = TYPE_ST1633I,
    .parent = TYPE_I2C_SLAVE,
    .instance_size = sizeof(ST1633IState),
    .instance_init = st1633i_init,
    .class_init = st1633i_class_init,
};

static void st1633i_register_types(void)
{
    type_register_static(&st1633i_type_info);
}

type_init(st1633i_register_types)
