/*
 * i.MX6 PWMv2 register and FIFO subset.
 *
 * Copyright (C) 2026 OpenAI
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "hw/timer/imx6_pwm.h"
#include "hw/core/register.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "trace.h"

#define PWMCR   0x00
#define PWMSR   0x04
#define PWMIR   0x08
#define PWMSAR  0x0c
#define PWMPR   0x10
#define PWMCNR  0x14

#define PWMCR_SWR       (1U << 3)
#define PWMCR_BCTR      (1U << 21)
#define PWMCR_HCTR      (1U << 20)
#define PWMCR_DBGEN     (1U << 22)
#define PWMCR_STOPEN    (1U << 25)
#define PWMCR_DOZEN     (1U << 24)
#define PWMCR_WAITEN    (1U << 23)
#define PWMIR_FIE       (1U << 0)
#define PWMCR_PRESCALER_SHIFT 4
#define PWMCR_PRESCALER_MASK  (0xfffU << PWMCR_PRESCALER_SHIFT)
#define PWMCR_CLKSRC_SHIFT    16
#define PWMCR_CLKSRC_MASK     (3U << PWMCR_CLKSRC_SHIFT)
#define PWMCR_CLKSRC_IPG_HIGH (2U << PWMCR_CLKSRC_SHIFT)
#define PWMSR_FWE       (1U << 6)
#define PWMSR_FE        (1U << 3)
#define PWMSR_FIFOAV    0x7

static uint32_t imx6_pwm_counter_value(IMX6PWMState *s, int64_t now,
                                       uint32_t *phase);

static void imx6_pwm_sync_counter(IMX6PWMState *s)
{
    uint32_t phase;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    s->counter_base = imx6_pwm_counter_value(s, now, &phase);
    s->counter_phase = phase;
    s->counter_last_ns = now;
}

static uint32_t imx6_pwm_counter_period(uint32_t pr)
{
    pr &= 0xffff;
    return pr >= 0xfffe ? 0x10000 : pr + 2;
}

static uint32_t imx6_pwm_counter_value(IMX6PWMState *s, int64_t now,
                                       uint32_t *phase)
{
    uint32_t divider = ((s->cr & PWMCR_PRESCALER_MASK) >>
                        PWMCR_PRESCALER_SHIFT) + 1;
    uint32_t period = imx6_pwm_counter_period(s->pr);
    uint64_t input_ticks = 0;
    uint64_t counter_ticks;
    uint32_t remainder = s->counter_phase;

    if (!(s->cr & 1)) {
        if (phase) {
            *phase = 0;
        }
        return 0;
    }

    if ((s->cr & PWMCR_CLKSRC_MASK) == PWMCR_CLKSRC_IPG_HIGH) {
        if (now > s->counter_last_ns) {
            input_ticks = clock_ns_to_ticks(s->ipg_clk_highfreq,
                                             now - s->counter_last_ns);
        }
        input_ticks += remainder;
        counter_ticks = input_ticks / divider;
        remainder = input_ticks % divider;
    } else {
        counter_ticks = 0;
    }

    if (phase) {
        *phase = remainder;
    }
    return (s->counter_base + counter_ticks) % period;
}

static uint64_t imx6_pwm_counter_read(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);
    uint32_t source = (s->cr & PWMCR_CLKSRC_MASK) >> PWMCR_CLKSRC_SHIFT;
    uint32_t count;

    if ((s->cr & 1) && source != 2 && !s->clock_source_unimp_reported) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: PWM clock source %u has no connected input\n",
                      TYPE_IMX6_PWM, source);
        s->clock_source_unimp_reported = true;
    } else if (source == 2) {
        s->clock_source_unimp_reported = false;
    }

    count = imx6_pwm_counter_value(s,
                                    qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL),
                                    NULL);
    return count;
}

static uint64_t imx6_pwm_cr_pre_write(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);

    s->counter_old_cr = s->cr;
    imx6_pwm_sync_counter(s);
    return value;
}

static uint64_t imx6_pwm_pr_pre_write(RegisterInfo *reg, uint64_t value)
{
    imx6_pwm_sync_counter(IMX6_PWM(reg->opaque));
    return value;
}

static uint64_t imx6_pwm_status_read(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);

    return (value & ~PWMSR_FIFOAV) | s->fifo_count;
}

static void imx6_pwm_update_irq(IMX6PWMState *s)
{
    bool level = (s->sr & PWMSR_FE) && (s->ir & PWMIR_FIE);

    trace_imx6_pwm_irq(DEVICE(s)->canonical_path,
                       level, s->sr, s->ir);
    qemu_set_irq(s->irq, level);
}

static void imx6_pwm_reset_state(IMX6PWMState *s, uint32_t preserve_cr)
{
    unsigned i;

    for (i = 0; i < ARRAY_SIZE(s->regs); i++) {
        register_reset(&s->regs[i]);
    }
    s->cr = preserve_cr;
    memset(s->fifo, 0, sizeof(s->fifo));
    s->fifo_head = 0;
    s->fifo_count = 0;
    s->counter_base = 0;
    s->counter_phase = 0;
    s->counter_old_cr = 0;
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    s->clock_source_unimp_reported = false;
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    imx6_pwm_update_irq(s);
    trace_imx6_pwm_reset(DEVICE(s)->canonical_path);
}

static void imx6_pwm_cr_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);
    uint32_t old_cr = s->counter_old_cr;

    if (value & PWMCR_SWR) {
        uint32_t preserve = value & (PWMCR_DBGEN | PWMCR_STOPEN |
                                     PWMCR_DOZEN | PWMCR_WAITEN);

        imx6_pwm_reset_state(s, preserve);
    } else if (!(old_cr & 1) && (value & 1)) {
        s->counter_base = 0;
        s->counter_phase = 0;
        s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    } else if ((old_cr & 1) && !(value & 1)) {
        s->counter_base = 0;
        s->counter_phase = 0;
        s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    } else if ((old_cr ^ value) & (PWMCR_PRESCALER_MASK |
                                   PWMCR_CLKSRC_MASK)) {
        s->counter_phase = 0;
        s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    }
}

static void imx6_pwm_clock_pre_update(void *opaque, ClockEvent event)
{
    (void)event;
    imx6_pwm_sync_counter(IMX6_PWM(opaque));
}

static void imx6_pwm_pr_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6PWMState *s = IMX6_PWM(reg->opaque);

    s->counter_base = 0;
    s->counter_phase = 0;
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

static const RegisterAccessInfo imx6_pwm_regs[] = {
    { .name = "PWMCR", .addr = PWMCR, .rsvd = ~0x0fffffffU,
      .pre_write = imx6_pwm_cr_pre_write,
      .post_write = imx6_pwm_cr_post_write },
    { .name = "PWMSR", .addr = PWMSR, .ro = PWMSR_FIFOAV,
      .w1c = 0x78, .reset = PWMSR_FE, .rsvd = ~0x7fU,
      .post_read = imx6_pwm_status_read },
    { .name = "PWMIR", .addr = PWMIR, .rsvd = ~0x7U },
    { .name = "PWMPR", .addr = PWMPR, .reset = 0xfffe,
      .pre_write = imx6_pwm_pr_pre_write,
      .post_write = imx6_pwm_pr_post_write,
      .rsvd = ~0xffffU },
    { .name = "PWMCNR", .addr = PWMCNR, .ro = UINT32_MAX,
      .rsvd = ~0xffffU, .post_read = imx6_pwm_counter_read },
};

static RegisterInfo *imx6_pwm_reg(IMX6PWMState *s, hwaddr offset)
{
    switch (offset) {
    case PWMCR:
        return &s->regs[0];
    case PWMSR:
        return &s->regs[1];
    case PWMIR:
        return &s->regs[2];
    case PWMPR:
        return &s->regs[3];
    case PWMCNR:
        return &s->regs[4];
    default:
        return NULL;
    }
}

static bool imx6_pwm_first_unimp(IMX6PWMState *s, hwaddr offset,
                                 bool is_write)
{
    uint64_t *accesses = is_write ? s->unimp_writes : s->unimp_reads;
    unsigned reg = offset / sizeof(uint32_t);
    uint64_t mask = 1ULL << (reg % 64);

    if (accesses[reg / 64] & mask) {
        return false;
    }
    accesses[reg / 64] |= mask;
    return true;
}

static uint64_t imx6_pwm_read(void *opaque, hwaddr offset, unsigned size)
{
    IMX6PWMState *s = IMX6_PWM(opaque);
    RegisterInfo *reg = imx6_pwm_reg(s, offset);
    uint64_t value = 0;

    if (reg) {
        value = register_read(reg, UINT32_MAX, TYPE_IMX6_PWM, false);
    } else if (offset == PWMSAR) {
        if (s->cr & 1) {
            uint16_t sample = s->fifo_count ? s->fifo[s->fifo_head] : 0;

            if (s->cr & PWMCR_BCTR) {
                sample = bswap16(sample);
            }
            if (s->cr & PWMCR_HCTR) {
                value = (uint32_t)sample << 16;
            } else {
                value = sample;
            }
        } else {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: PWMSAR read while disabled\n", TYPE_IMX6_PWM);
        }
    } else if (imx6_pwm_first_unimp(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size %u\n", TYPE_IMX6_PWM, offset, size);
        trace_imx6_pwm_unimplemented(DEVICE(s)->canonical_path,
                                     offset, false);
    }

    trace_imx6_pwm_read(DEVICE(s)->canonical_path, offset,
                        value);
    return value;
}

static void imx6_pwm_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    IMX6PWMState *s = IMX6_PWM(opaque);
    RegisterInfo *reg = imx6_pwm_reg(s, offset);

    if (reg) {
        if (offset == PWMCNR) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: write to read-only PWMCNR\n", TYPE_IMX6_PWM);
            trace_imx6_pwm_invalid_access(DEVICE(s)->canonical_path,
                                          offset, value);
        }
        register_write(reg, value, UINT32_MAX, TYPE_IMX6_PWM, false);
        if (offset == PWMIR || offset == PWMSR) {
            imx6_pwm_update_irq(s);
        }
    } else if (offset == PWMSAR) {
        if (s->fifo_count == ARRAY_SIZE(s->fifo)) {
            s->sr |= PWMSR_FWE;
            trace_imx6_pwm_fifo(DEVICE(s)->canonical_path,
                                "full", value & 0xffff, s->fifo_count);
        } else {
            unsigned tail = (s->fifo_head + s->fifo_count) %
                            ARRAY_SIZE(s->fifo);

            uint16_t sample = (value >> ((s->cr & PWMCR_HCTR) ? 16 : 0)) &
                              0xffff;

            s->fifo[tail] = (s->cr & PWMCR_BCTR) ? bswap16(sample) : sample;
            s->fifo_count++;
            trace_imx6_pwm_fifo(DEVICE(s)->canonical_path,
                                "push", s->fifo[tail], s->fifo_count);
        }
        imx6_pwm_update_irq(s);
    } else if (imx6_pwm_first_unimp(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size %u value 0x%" PRIx64 "\n", TYPE_IMX6_PWM,
                      offset, size, value);
        trace_imx6_pwm_unimplemented(DEVICE(s)->canonical_path,
                                     offset, true);
    }

    trace_imx6_pwm_write(DEVICE(s)->canonical_path, offset,
                         value);
}

static const MemoryRegionOps imx6_pwm_ops = {
    .read = imx6_pwm_read,
    .write = imx6_pwm_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void imx6_pwm_reset(DeviceState *dev)
{
    imx6_pwm_reset_state(IMX6_PWM(dev), 0);
}

static void imx6_pwm_init(Object *obj)
{
    IMX6PWMState *s = IMX6_PWM(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    unsigned i;
    static const size_t offsets[] = {
        offsetof(IMX6PWMState, cr),
        offsetof(IMX6PWMState, sr),
        offsetof(IMX6PWMState, ir),
        offsetof(IMX6PWMState, pr),
        offsetof(IMX6PWMState, counter_base),
    };

    for (i = 0; i < ARRAY_SIZE(imx6_pwm_regs); i++) {
        s->regs[i].data = (char *)s + offsets[i];
        s->regs[i].data_size = sizeof(uint32_t);
        s->regs[i].access = &imx6_pwm_regs[i];
        s->regs[i].opaque = s;
    }

    memory_region_init_io(&s->iomem, obj, &imx6_pwm_ops, s, TYPE_IMX6_PWM,
                          IMX6_PWM_MMIO_SIZE);
    sysbus_init_mmio(sbd, &s->iomem);
    sysbus_init_irq(sbd, &s->irq);
    s->ipg_clk_highfreq = qdev_init_clock_in(DEVICE(obj),
                                             "ipg_clk_highfreq",
                                             imx6_pwm_clock_pre_update, s,
                                             ClockPreUpdate);
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

static int imx6_pwm_pre_save(void *opaque)
{
    imx6_pwm_sync_counter(IMX6_PWM(opaque));
    return 0;
}

static int imx6_pwm_post_load(void *opaque, int version_id)
{
    IMX6PWMState *s = opaque;

    if (s->fifo_head >= ARRAY_SIZE(s->fifo) ||
        s->fifo_count > ARRAY_SIZE(s->fifo)) {
        return -EINVAL;
    }
    if (version_id < 3) {
        s->counter_base = 0;
        s->counter_phase = 0;
    }
    s->counter_last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    imx6_pwm_update_irq(s);
    return 0;
}

static const VMStateDescription vmstate_imx6_pwm = {
    .name = TYPE_IMX6_PWM,
    .version_id = 3,
    .minimum_version_id = 1,
    .pre_save = imx6_pwm_pre_save,
    .post_load = imx6_pwm_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(cr, IMX6PWMState),
        VMSTATE_UINT32(sr, IMX6PWMState),
        VMSTATE_UINT32(ir, IMX6PWMState),
        VMSTATE_UINT32(pr, IMX6PWMState),
        VMSTATE_UINT16_ARRAY(fifo, IMX6PWMState, 4),
        VMSTATE_UINT8(fifo_head, IMX6PWMState),
        VMSTATE_UINT8(fifo_count, IMX6PWMState),
        VMSTATE_CLOCK_V(ipg_clk_highfreq, IMX6PWMState, 2),
        VMSTATE_UINT32_V(counter_base, IMX6PWMState, 3),
        VMSTATE_UINT32_V(counter_phase, IMX6PWMState, 3),
        VMSTATE_END_OF_LIST()
    }
};

static void imx6_pwm_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_pwm_reset);
    dc->vmsd = &vmstate_imx6_pwm;
    dc->desc = "i.MX6 PWMv2 register, FIFO and counter subset";
}

static const TypeInfo imx6_pwm_info = {
    .name = TYPE_IMX6_PWM,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6PWMState),
    .instance_init = imx6_pwm_init,
    .class_init = imx6_pwm_class_init,
};

static void imx6_pwm_register_types(void)
{
    type_register_static(&imx6_pwm_info);
}

type_init(imx6_pwm_register_types)
