/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (c) 2018, Impinj, Inc. */
/* i.MX Secure Non-Volatile Storage */

#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/cutils.h"
#include "qemu/timer.h"
#include "hw/core/register.h"
#include "hw/core/irq.h"
#include "hw/misc/imx7_snvs.h"
#include "hw/core/qdev-properties.h"
#include "migration/vmstate.h"
#include "qemu/module.h"
#include "system/system.h"
#include "system/rtc.h"
#include "system/runstate.h"
#include "trace.h"

#define SNVS_LPCR              0x038
#define SNVS_LPSR              0x04c
#define SNVS_LPSRTCMR          0x050
#define SNVS_LPSRTCLR          0x054
#define SNVS_LPTAR             0x058
#define SNVS_LPPGDR            0x064
#define SNVS_MMIO_SIZE         0x1000
#define SNVS_REG_COUNT         (SNVS_MMIO_SIZE / sizeof(uint32_t))
#define SNVS_RTC_FREQ          32768ULL
#define SNVS_RTC_SHIFT         15
#define SNVS_COUNTER_MASK      MAKE_64BIT_MASK(0, 47)
#define SNVS_LPCR_SRTC_ENV     BIT(0)
#define SNVS_LPCR_LPTA_EN      BIT(1)
#define SNVS_LPCR_LPWUI_EN     BIT(3)
#define SNVS_LPCR_DP_EN        BIT(5)
#define SNVS_LPCR_TOP          BIT(6)
#define SNVS_LPCR_MODELED_MASK (SNVS_LPCR_SRTC_ENV | SNVS_LPCR_LPTA_EN | \
                                SNVS_LPCR_LPWUI_EN | SNVS_LPCR_DP_EN | \
                                SNVS_LPCR_TOP)
#define SNVS_LPSR_LPTA         BIT(0)
#define SNVS_LPSRTCMR_MASK     MAKE_64BIT_MASK(0, 15)

struct IMX7SNVSStatePrivate {
    uint32_t regs[SNVS_REG_COUNT];
    RegisterInfo *regs_info;
    uint64_t counter_base;
    int64_t counter_base_ns;
    bool counter_running;
    bool alarm_irq_level;
    QEMUTimer *alarm_timer;
    qemu_irq alarm_irq;
    qemu_irq secure_irq;
};

static uint64_t imx7_snvs_get_count(IMX7SNVSState *s)
{
    struct IMX7SNVSStatePrivate *p = s->impl;
    uint64_t count = p->counter_base;

    if (p->counter_running) {
        int64_t now = qemu_clock_get_ns(rtc_clock);

        if (now > p->counter_base_ns) {
            count += muldiv64(now - p->counter_base_ns, SNVS_RTC_FREQ,
                              NANOSECONDS_PER_SECOND);
        }
    }

    return count & SNVS_COUNTER_MASK;
}

static void imx7_snvs_set_count(IMX7SNVSState *s, uint64_t count)
{
    struct IMX7SNVSStatePrivate *p = s->impl;

    p->counter_base = count & SNVS_COUNTER_MASK;
    p->counter_base_ns = qemu_clock_get_ns(rtc_clock);
}

static void imx7_snvs_update_irq(IMX7SNVSState *s)
{
    struct IMX7SNVSStatePrivate *p = s->impl;
    bool level = (p->regs[SNVS_LPSR / 4] & SNVS_LPSR_LPTA) &&
                 (p->regs[SNVS_LPCR / 4] & SNVS_LPCR_LPTA_EN);

    if (level != p->alarm_irq_level) {
        p->alarm_irq_level = level;
        qemu_set_irq(p->alarm_irq, level);
        trace_imx7_snvs_alarm_irq(level);
    }
}

static void imx7_snvs_schedule_alarm(IMX7SNVSState *s)
{
    struct IMX7SNVSStatePrivate *p = s->impl;
    uint64_t count, ticks_until, delay_ns;
    uint32_t target, seconds;

    timer_del(p->alarm_timer);
    imx7_snvs_update_irq(s);

    if (!p->counter_running ||
        !(p->regs[SNVS_LPCR / 4] & SNVS_LPCR_LPTA_EN) ||
        (p->regs[SNVS_LPSR / 4] & SNVS_LPSR_LPTA)) {
        return;
    }

    count = imx7_snvs_get_count(s);
    target = p->regs[SNVS_LPTAR / 4];
    seconds = (count >> SNVS_RTC_SHIFT) & UINT32_MAX;
    ticks_until = (uint32_t)(target - seconds) * SNVS_RTC_FREQ;

    if (!ticks_until && (count & ((1U << SNVS_RTC_SHIFT) - 1))) {
        ticks_until = (1ULL << 32) * SNVS_RTC_FREQ;
    }
    if (ticks_until) {
        ticks_until -= count & ((1U << SNVS_RTC_SHIFT) - 1);
    }

    delay_ns = muldiv64(ticks_until, NANOSECONDS_PER_SECOND,
                        SNVS_RTC_FREQ);
    if (muldiv64(delay_ns, SNVS_RTC_FREQ, NANOSECONDS_PER_SECOND) <
        ticks_until) {
        delay_ns++;
    }

    trace_imx7_snvs_alarm_enable(target, delay_ns);
    timer_mod_ns(p->alarm_timer,
                 qemu_clock_get_ns(rtc_clock) + delay_ns);
}

static void imx7_snvs_alarm_expire(void *opaque)
{
    IMX7SNVSState *s = IMX7_SNVS(opaque);
    struct IMX7SNVSStatePrivate *p = s->impl;
    uint64_t count = imx7_snvs_get_count(s);
    uint32_t target = p->regs[SNVS_LPTAR / 4];
    uint32_t seconds = (count >> SNVS_RTC_SHIFT) & UINT32_MAX;

    if (!p->counter_running ||
        !(p->regs[SNVS_LPCR / 4] & SNVS_LPCR_LPTA_EN)) {
        return;
    }

    if (seconds != target) {
        imx7_snvs_schedule_alarm(s);
        return;
    }

    p->regs[SNVS_LPSR / 4] |= SNVS_LPSR_LPTA;
    trace_imx7_snvs_alarm_expiry(target, count);
    imx7_snvs_update_irq(s);
}

static uint64_t imx7_snvs_lpcr_pre_write(RegisterInfo *reg, uint64_t value)
{
    (void)reg;
    return value & SNVS_LPCR_MODELED_MASK;
}

static uint64_t imx7_snvs_lpsr_pre_write(RegisterInfo *reg, uint64_t value)
{
    (void)reg;
    return value & SNVS_LPSR_LPTA;
}

static uint64_t imx7_snvs_counter_read_post(RegisterInfo *reg,
                                           uint64_t value)
{
    IMX7SNVSState *s = IMX7_SNVS(reg->opaque);
    uint64_t count = imx7_snvs_get_count(s);

    if (reg->access->addr == SNVS_LPSRTCMR) {
        value = extract64(count, 32, 15);
    } else {
        value = extract64(count, 0, 32);
    }

    trace_imx7_snvs_read(reg->access->addr, value, sizeof(uint32_t));
    trace_imx7_snvs_counter_read(reg->access->addr, count);
    return value;
}

static uint64_t imx7_snvs_register_read_post(RegisterInfo *reg,
                                            uint64_t value)
{
    trace_imx7_snvs_read(reg->access->addr, value, sizeof(uint32_t));
    return value;
}

static void imx7_snvs_lpcr_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX7SNVSState *s = IMX7_SNVS(reg->opaque);
    struct IMX7SNVSStatePrivate *p = s->impl;
    bool was_running = p->counter_running;
    uint64_t count = imx7_snvs_get_count(s);
    bool run = value & SNVS_LPCR_SRTC_ENV;

    p->counter_base = count;
    p->counter_base_ns = qemu_clock_get_ns(rtc_clock);
    p->counter_running = run;
    s->lpcr = value;

    if (run != was_running) {
        trace_imx7_snvs_counter_enable(run, count);
    }

    if ((value & (SNVS_LPCR_TOP | SNVS_LPCR_DP_EN)) ==
        (SNVS_LPCR_TOP | SNVS_LPCR_DP_EN)) {
        qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
    }

    trace_imx7_snvs_write(reg->access->addr, value, sizeof(uint32_t));
    imx7_snvs_schedule_alarm(s);
}

static void imx7_snvs_status_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX7SNVSState *s = IMX7_SNVS(reg->opaque);

    trace_imx7_snvs_write(reg->access->addr, value, sizeof(uint32_t));
    imx7_snvs_schedule_alarm(s);
}

static void imx7_snvs_counter_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX7SNVSState *s = IMX7_SNVS(reg->opaque);
    uint64_t count = imx7_snvs_get_count(s);

    if (reg->access->addr == SNVS_LPSRTCMR) {
        count = deposit64(count, 32, 15, value & SNVS_LPSRTCMR_MASK);
    } else {
        count = deposit64(count, 0, 32, value);
    }

    imx7_snvs_set_count(s, count);
    trace_imx7_snvs_counter_update(count);
    trace_imx7_snvs_write(reg->access->addr, value, sizeof(uint32_t));
    imx7_snvs_schedule_alarm(s);
}

static void imx7_snvs_lptar_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX7SNVSState *s = IMX7_SNVS(reg->opaque);

    trace_imx7_snvs_write(reg->access->addr, value, sizeof(uint32_t));
    imx7_snvs_schedule_alarm(s);
}

static void imx7_snvs_simple_post_write(RegisterInfo *reg, uint64_t value)
{
    trace_imx7_snvs_write(reg->access->addr, value, sizeof(uint32_t));
}

static const RegisterAccessInfo imx7_snvs_registers[] = {
    {
        .name = "LPCR",
        .addr = SNVS_LPCR,
        .unimp = ~((uint64_t)SNVS_LPCR_MODELED_MASK),
        .pre_write = imx7_snvs_lpcr_pre_write,
        .post_read = imx7_snvs_register_read_post,
        .post_write = imx7_snvs_lpcr_post_write,
    },
    {
        .name = "LPSR",
        .addr = SNVS_LPSR,
        .w1c = SNVS_LPSR_LPTA,
        .unimp = ~((uint64_t)SNVS_LPSR_LPTA),
        .pre_write = imx7_snvs_lpsr_pre_write,
        .post_read = imx7_snvs_register_read_post,
        .post_write = imx7_snvs_status_post_write,
    },
    {
        .name = "LPSRTCMR",
        .addr = SNVS_LPSRTCMR,
        .rsvd = ~((uint64_t)SNVS_LPSRTCMR_MASK),
        .post_read = imx7_snvs_counter_read_post,
        .post_write = imx7_snvs_counter_post_write,
    },
    {
        .name = "LPSRTCLR",
        .addr = SNVS_LPSRTCLR,
        .post_read = imx7_snvs_counter_read_post,
        .post_write = imx7_snvs_counter_post_write,
    },
    {
        .name = "LPTAR",
        .addr = SNVS_LPTAR,
        .post_read = imx7_snvs_register_read_post,
        .post_write = imx7_snvs_lptar_post_write,
    },
    {
        .name = "LPPGDR",
        .addr = SNVS_LPPGDR,
        .post_read = imx7_snvs_register_read_post,
        .post_write = imx7_snvs_simple_post_write,
    },
};

static const MemoryRegionOps imx7_snvs_ops = {
    .read = register_read_memory,
    .write = register_write_memory,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
};

static void imx7_snvs_reset(DeviceState *dev)
{
    IMX7SNVSState *s = IMX7_SNVS(dev);
    struct IMX7SNVSStatePrivate *p = s->impl;
    uint64_t count = imx7_snvs_get_count(s);

    timer_del(p->alarm_timer);
    memset(p->regs, 0, sizeof(p->regs));
    p->counter_base = count;
    p->counter_base_ns = qemu_clock_get_ns(rtc_clock);
    p->regs[SNVS_LPCR / 4] = s->initial_lpcr & SNVS_LPCR_MODELED_MASK;
    p->counter_running = p->regs[SNVS_LPCR / 4] & SNVS_LPCR_SRTC_ENV;
    p->alarm_irq_level = false;
    s->lpcr = p->regs[SNVS_LPCR / 4];
    qemu_set_irq(p->alarm_irq, 0);
    qemu_set_irq(p->secure_irq, 0);
    trace_imx7_snvs_reset();
}

static void imx7_snvs_realize(DeviceState *dev, Error **errp)
{
    IMX7SNVSState *s = IMX7_SNVS(dev);
    struct IMX7SNVSStatePrivate *p = s->impl;

    if (s->start_at_zero) {
        p->counter_base = 0;
    } else {
        struct tm tm;
        uint64_t seconds;

        qemu_get_timedate(&tm, 0);
        seconds = mktimegm(&tm);
        p->counter_base = seconds * SNVS_RTC_FREQ;
    }
    p->counter_base_ns = qemu_clock_get_ns(rtc_clock);
    p->regs[SNVS_LPCR / 4] = s->initial_lpcr & SNVS_LPCR_MODELED_MASK;
    p->counter_running = p->regs[SNVS_LPCR / 4] & SNVS_LPCR_SRTC_ENV;
    s->lpcr = p->regs[SNVS_LPCR / 4];
    (void)errp;
}

static int imx7_snvs_pre_save(void *opaque)
{
    IMX7SNVSState *s = opaque;
    struct IMX7SNVSStatePrivate *p = s->impl;
    uint64_t now_ticks;

    p->counter_base = imx7_snvs_get_count(s);
    p->counter_base_ns = qemu_clock_get_ns(rtc_clock);
    s->lpcr = p->regs[SNVS_LPCR / 4];
    now_ticks = muldiv64(p->counter_base_ns, SNVS_RTC_FREQ,
                         NANOSECONDS_PER_SECOND);
    s->tick_offset = p->counter_base - now_ticks;
    return 0;
}

static int imx7_snvs_post_load(void *opaque, int version_id)
{
    IMX7SNVSState *s = opaque;
    struct IMX7SNVSStatePrivate *p = s->impl;
    uint64_t now = qemu_clock_get_ns(rtc_clock);

    if (version_id < 2) {
        p->counter_base = (s->tick_offset +
            muldiv64(now, SNVS_RTC_FREQ, NANOSECONDS_PER_SECOND)) &
            SNVS_COUNTER_MASK;
        p->regs[SNVS_LPCR / 4] = s->lpcr;
    }

    p->counter_base_ns = now;
    p->counter_running = p->regs[SNVS_LPCR / 4] & SNVS_LPCR_SRTC_ENV;
    imx7_snvs_update_irq(s);
    imx7_snvs_schedule_alarm(s);
    return 0;
}

static const VMStateDescription vmstate_imx7_snvs_private = {
    .name = "imx7.snvs.private",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, struct IMX7SNVSStatePrivate,
                             SNVS_REG_COUNT),
        VMSTATE_UINT64(counter_base, struct IMX7SNVSStatePrivate),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_imx7_snvs = {
    .name = TYPE_IMX7_SNVS,
    .version_id = 2,
    .minimum_version_id = 1,
    .pre_save = imx7_snvs_pre_save,
    .post_load = imx7_snvs_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT64_V(tick_offset, IMX7SNVSState, 1),
        VMSTATE_UINT64_V(lpcr, IMX7SNVSState, 1),
        VMSTATE_STRUCT_POINTER_V(impl, IMX7SNVSState, 2,
                                 vmstate_imx7_snvs_private,
                                 struct IMX7SNVSStatePrivate),
        VMSTATE_END_OF_LIST()
    }
};

static void imx7_snvs_init(Object *obj)
{
    IMX7SNVSState *s = IMX7_SNVS(obj);
    struct IMX7SNVSStatePrivate *p;
    RegisterInfoArray *reg_array;
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);

    p = g_new0(struct IMX7SNVSStatePrivate, 1);
    s->impl = p;
    p->regs_info = g_new0(RegisterInfo, SNVS_REG_COUNT);
    p->alarm_timer = timer_new_ns(rtc_clock, imx7_snvs_alarm_expire, s);

    reg_array = register_init_block32(DEVICE(obj), imx7_snvs_registers,
                                      ARRAY_SIZE(imx7_snvs_registers),
                                      p->regs_info, p->regs,
                                      &imx7_snvs_ops, false, SNVS_MMIO_SIZE);
    sysbus_init_mmio(sbd, &reg_array->mem);
    sysbus_init_irq(sbd, &p->alarm_irq);
    sysbus_init_irq(sbd, &p->secure_irq);
}

static void imx7_snvs_finalize(Object *obj)
{
    IMX7SNVSState *s = IMX7_SNVS(obj);
    struct IMX7SNVSStatePrivate *p = s->impl;

    timer_free(p->alarm_timer);
    g_free(p->regs_info);
    g_free(p);
}

static const Property imx7_snvs_properties[] = {
    DEFINE_PROP_BOOL("start-at-zero", IMX7SNVSState, start_at_zero, false),
    DEFINE_PROP_UINT32("initial-lpcr", IMX7SNVSState, initial_lpcr, 0),
};

static void imx7_snvs_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx7_snvs_reset);
    device_class_set_props(dc, imx7_snvs_properties);
    dc->realize = imx7_snvs_realize;
    dc->vmsd = &vmstate_imx7_snvs;
    dc->desc = "i.MX Secure Non-Volatile Storage Module";
}

static const TypeInfo imx7_snvs_info = {
    .name          = TYPE_IMX7_SNVS,
    .parent        = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX7SNVSState),
    .instance_init = imx7_snvs_init,
    .instance_finalize = imx7_snvs_finalize,
    .class_init    = imx7_snvs_class_init,
};

static void imx7_snvs_register_type(void)
{
    type_register_static(&imx7_snvs_info);
}
type_init(imx7_snvs_register_type)
