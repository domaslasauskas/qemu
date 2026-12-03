/*
 * NXP PCF8563 I2C real-time clock
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/resettable.h"
#include "hw/core/irq.h"
#include "hw/i2c/i2c.h"
#include "hw/rtc/pcf8563.h"
#include "migration/vmstate.h"
#include "qemu/bcd.h"
#include "qemu/log.h"
#include "qemu/timer.h"
#include "qom/object.h"
#include "system/rtc.h"
#include "system/system.h"
#include "trace.h"

#define PCF8563_NUM_REGS  0x10

#define PCF8563_ST1       0x00
#define PCF8563_ST2       0x01
#define PCF8563_SC        0x02
#define PCF8563_MN        0x03
#define PCF8563_HR        0x04
#define PCF8563_DM        0x05
#define PCF8563_DW        0x06
#define PCF8563_MO        0x07
#define PCF8563_YR        0x08
#define PCF8563_AMN       0x09
#define PCF8563_AHR       0x0a
#define PCF8563_ADM       0x0b
#define PCF8563_ADW       0x0c
#define PCF8563_CLKOUT    0x0d
#define PCF8563_TIMER_CONTROL 0x0e
#define PCF8563_TIMER_VALUE   0x0f

#define PCF8563_ST1_STOP  (1 << 5)
#define PCF8563_SC_LV     (1 << 7)
#define PCF8563_MO_C      (1 << 7)
#define PCF8563_ST2_TIE   (1 << 0)
#define PCF8563_ST2_AIE   (1 << 1)
#define PCF8563_ST2_TF    (1 << 2)
#define PCF8563_ST2_AF    (1 << 3)
#define PCF8563_ST2_TITP  (1 << 4)
#define PCF8563_ST2_FLAGS (PCF8563_ST2_TF | PCF8563_ST2_AF)
#define PCF8563_TIMER_TE  (1 << 7)
#define PCF8563_TIMER_TD_MASK 0x03
#define PCF8563_TIMER_CONTROL_MASK (PCF8563_TIMER_TE | \
                                    PCF8563_TIMER_TD_MASK)

OBJECT_DECLARE_SIMPLE_TYPE(PCF8563State, PCF8563)

struct PCF8563State {
    I2CSlave parent_obj;

    int64_t offset;
    uint8_t weekday_offset;
    uint8_t regs[PCF8563_NUM_REGS];
    uint8_t ptr;
    bool addr_byte;
    QEMUTimer *alarm_timer;
    QEMUTimer *countdown_timer;
    QEMUTimer *pulse_timer;
    qemu_irq int_n;
    Clock *clkout;
    bool alarm_match;
    uint8_t timer_load;
    bool timer_pulse_active;
    int64_t countdown_remaining_ns;
    int64_t pulse_remaining_ns;
};

static void pcf8563_update_clkout(PCF8563State *s, bool propagate)
{
    static const unsigned rates[] = { 32768, 1024, 32, 1 };
    uint8_t control = s->regs[PCF8563_CLKOUT];
    unsigned hz = (control & 0x80) ? rates[control & 0x03] : 0;

    if ((s->regs[PCF8563_ST1] & PCF8563_ST1_STOP) &&
        (control & 0x03)) {
        hz = 0;
    }

    if (propagate) {
        clock_update_hz(s->clkout, hz);
    } else {
        clock_set_hz(s->clkout, hz);
    }
    trace_pcf8563_clkout_state(control, hz);
}

static void pcf8563_capture_time(PCF8563State *s)
{
    struct tm now;

    if (s->regs[PCF8563_ST1] & PCF8563_ST1_STOP) {
        return;
    }

    qemu_get_timedate(&now, s->offset);
    s->regs[PCF8563_SC] = (s->regs[PCF8563_SC] & PCF8563_SC_LV) |
                          to_bcd(now.tm_sec);
    s->regs[PCF8563_MN] = to_bcd(now.tm_min);
    s->regs[PCF8563_HR] = to_bcd(now.tm_hour);
    s->regs[PCF8563_DM] = to_bcd(now.tm_mday);
    s->regs[PCF8563_DW] = (now.tm_wday + s->weekday_offset) % 7;
    s->regs[PCF8563_MO] = to_bcd(now.tm_mon + 1) |
                          (now.tm_year < 100 ? PCF8563_MO_C : 0);
    s->regs[PCF8563_YR] = to_bcd(now.tm_year % 100);
}

static time_t pcf8563_offset_from_rtc(struct tm *tm)
{
    struct tm rtc_now;

    qemu_get_timedate(&rtc_now, 0);
    return qemu_timedate_diff(tm) - qemu_timedate_diff(&rtc_now);
}

static void pcf8563_set_time_from_regs(PCF8563State *s)
{
    struct tm now;
    int year;
    uint8_t weekday = s->regs[PCF8563_DW] & 0x07;

    qemu_get_timedate(&now, s->offset);
    year = (s->regs[PCF8563_MO] & PCF8563_MO_C) ? 1900 : 2000;
    now.tm_sec = from_bcd(s->regs[PCF8563_SC] & 0x7f);
    now.tm_min = from_bcd(s->regs[PCF8563_MN] & 0x7f);
    now.tm_hour = from_bcd(s->regs[PCF8563_HR] & 0x3f);
    now.tm_mday = from_bcd(s->regs[PCF8563_DM] & 0x3f);
    now.tm_mon = from_bcd(s->regs[PCF8563_MO] & 0x1f) - 1;
    now.tm_year = year + from_bcd(s->regs[PCF8563_YR]) - 1900;
    s->offset = pcf8563_offset_from_rtc(&now);
    qemu_get_timedate(&now, s->offset);
    s->weekday_offset = (weekday + 7 - now.tm_wday) % 7;
}

static bool pcf8563_alarm_enabled(PCF8563State *s)
{
    int reg;

    for (reg = PCF8563_AMN; reg <= PCF8563_ADW; reg++) {
        if (!(s->regs[reg] & 0x80)) {
            return true;
        }
    }
    return false;
}

static bool pcf8563_alarm_matches(PCF8563State *s)
{
    bool enabled = false;

    pcf8563_capture_time(s);

    if (!(s->regs[PCF8563_AMN] & 0x80)) {
        enabled = true;
        if ((s->regs[PCF8563_AMN] & 0x7f) != s->regs[PCF8563_MN]) {
            return false;
        }
    }
    if (!(s->regs[PCF8563_AHR] & 0x80)) {
        enabled = true;
        if ((s->regs[PCF8563_AHR] & 0x3f) != s->regs[PCF8563_HR]) {
            return false;
        }
    }
    if (!(s->regs[PCF8563_ADM] & 0x80)) {
        enabled = true;
        if ((s->regs[PCF8563_ADM] & 0x3f) != s->regs[PCF8563_DM]) {
            return false;
        }
    }
    if (!(s->regs[PCF8563_ADW] & 0x80)) {
        enabled = true;
        if ((s->regs[PCF8563_ADW] & 0x07) != s->regs[PCF8563_DW]) {
            return false;
        }
    }

    return enabled;
}

static int pcf8563_int_n_level(PCF8563State *s)
{
    bool alarm = (s->regs[PCF8563_ST2] & PCF8563_ST2_AIE) &&
                 (s->regs[PCF8563_ST2] & PCF8563_ST2_AF);
    bool timer = (s->regs[PCF8563_ST2] & PCF8563_ST2_TIE) &&
                 ((s->regs[PCF8563_ST2] & PCF8563_ST2_TITP) ?
                  s->timer_pulse_active :
                  (s->regs[PCF8563_ST2] & PCF8563_ST2_TF));

    return alarm || timer ? 0 : 1;
}

static void pcf8563_update_irq(PCF8563State *s)
{
    int level = pcf8563_int_n_level(s);

    qemu_set_irq(s->int_n, level);
    trace_pcf8563_alarm_state(s->alarm_match, s->regs[PCF8563_ST2], level);
    trace_pcf8563_timer_state(s->regs[PCF8563_TIMER_CONTROL],
                              s->regs[PCF8563_TIMER_VALUE],
                              s->regs[PCF8563_ST2],
                              s->timer_pulse_active, level);
}

static int64_t pcf8563_timer_period_ns(PCF8563State *s)
{
    static const uint16_t rates[] = { 4096, 64, 1, 0 };
    uint8_t td = s->regs[PCF8563_TIMER_CONTROL] & PCF8563_TIMER_TD_MASK;

    if (!rates[td]) {
        return 60 * NANOSECONDS_PER_SECOND;
    }

    return (NANOSECONDS_PER_SECOND + rates[td] - 1) / rates[td];
}

static int64_t pcf8563_timer_pulse_ns(PCF8563State *s)
{
    uint8_t td = s->regs[PCF8563_TIMER_CONTROL] & PCF8563_TIMER_TD_MASK;

    /* NXP PCF8563 Table 7: pulse width depends on TD and the loaded count. */
    switch (td) {
    case 0:
        return s->timer_load == 1 ?
               (NANOSECONDS_PER_SECOND + 8191) / 8192 :
               (NANOSECONDS_PER_SECOND + 4095) / 4096;
    case 1:
        return s->timer_load == 1 ?
               NANOSECONDS_PER_SECOND / 128 :
               NANOSECONDS_PER_SECOND / 64;
    default:
        return NANOSECONDS_PER_SECOND / 64;
    }
}

static void pcf8563_countdown_arm(PCF8563State *s)
{
    timer_del(s->countdown_timer);

    if ((s->regs[PCF8563_TIMER_CONTROL] & PCF8563_TIMER_TE) &&
        !(s->regs[PCF8563_ST1] & PCF8563_ST1_STOP) &&
        s->regs[PCF8563_TIMER_VALUE]) {
        timer_mod(s->countdown_timer,
                  qemu_clock_get_ns(rtc_clock) +
                  pcf8563_timer_period_ns(s));
    }
}

static void pcf8563_countdown_tick(void *opaque)
{
    PCF8563State *s = opaque;
    int64_t now = qemu_clock_get_ns(rtc_clock);

    if (!(s->regs[PCF8563_TIMER_CONTROL] & PCF8563_TIMER_TE) ||
        (s->regs[PCF8563_ST1] & PCF8563_ST1_STOP) ||
        !s->regs[PCF8563_TIMER_VALUE]) {
        pcf8563_update_irq(s);
        return;
    }

    s->regs[PCF8563_TIMER_VALUE]--;
    if (!s->regs[PCF8563_TIMER_VALUE]) {
        s->regs[PCF8563_ST2] |= PCF8563_ST2_TF;
        if ((s->regs[PCF8563_ST2] &
             (PCF8563_ST2_TIE | PCF8563_ST2_TITP)) ==
            (PCF8563_ST2_TIE | PCF8563_ST2_TITP)) {
            s->timer_pulse_active = true;
            timer_mod(s->pulse_timer, now + pcf8563_timer_pulse_ns(s));
        }
    } else {
        timer_mod(s->countdown_timer,
                  now + pcf8563_timer_period_ns(s));
    }

    pcf8563_update_irq(s);
}

static void pcf8563_pulse_expire(void *opaque)
{
    PCF8563State *s = opaque;

    s->timer_pulse_active = false;
    pcf8563_update_irq(s);
}

static void pcf8563_alarm_timer(void *opaque)
{
    PCF8563State *s = opaque;
    bool match = pcf8563_alarm_matches(s);

    /* AF is raised on a sampled transition into a matching calendar value. */
    if (match && !s->alarm_match) {
        s->regs[PCF8563_ST2] |= PCF8563_ST2_AF;
    }
    s->alarm_match = match;
    pcf8563_update_irq(s);

    if (pcf8563_alarm_enabled(s) &&
        !(s->regs[PCF8563_ST1] & PCF8563_ST1_STOP)) {
        int64_t now = qemu_clock_get_ns(rtc_clock);
        int64_t next = (now / NANOSECONDS_PER_SECOND + 1) *
                       NANOSECONDS_PER_SECOND;

        timer_mod(s->alarm_timer, next);
    }
}

static void pcf8563_alarm_reschedule(PCF8563State *s)
{
    if (!pcf8563_alarm_enabled(s)) {
        timer_del(s->alarm_timer);
        s->alarm_match = false;
        return;
    }
    if (s->regs[PCF8563_ST1] & PCF8563_ST1_STOP) {
        timer_del(s->alarm_timer);
        return;
    }

    int64_t now = qemu_clock_get_ns(rtc_clock);
    int64_t next = (now / NANOSECONDS_PER_SECOND + 1) *
                   NANOSECONDS_PER_SECOND;

    timer_mod(s->alarm_timer, next);
}

static int pcf8563_event(I2CSlave *i2c, enum i2c_event event)
{
    PCF8563State *s = PCF8563(i2c);

    switch (event) {
    case I2C_START_RECV:
        pcf8563_capture_time(s);
        break;
    case I2C_START_SEND:
        s->addr_byte = true;
        break;
    default:
        break;
    }

    return 0;
}

static uint8_t pcf8563_recv(I2CSlave *i2c)
{
    PCF8563State *s = PCF8563(i2c);
    uint8_t value;

    switch (s->ptr) {
    case PCF8563_ST1 ... PCF8563_YR:
    case PCF8563_AMN ... PCF8563_ADW:
    case PCF8563_CLKOUT:
    case PCF8563_TIMER_CONTROL ... PCF8563_TIMER_VALUE:
        value = s->regs[s->ptr];
        break;
    default:
        qemu_log_mask(LOG_UNIMP,
                      "PCF8563: clock-output read at register "
                      "0x%02x is not implemented\n", s->ptr);
        value = s->regs[s->ptr];
        break;
    }

    trace_pcf8563_recv(s->ptr, value);
    s->ptr = (s->ptr + 1) & (PCF8563_NUM_REGS - 1);
    return value;
}

static void pcf8563_write_time(PCF8563State *s, uint8_t data)
{
    struct tm now;
    uint8_t weekday = s->regs[PCF8563_DW] & 0x07;

    switch (s->ptr) {
    case PCF8563_SC:
        data &= 0x7f;
        break;
    case PCF8563_MN:
        data &= 0x7f;
        break;
    case PCF8563_HR:
        data &= 0x3f;
        break;
    case PCF8563_DM:
        data &= 0x3f;
        break;
    case PCF8563_DW:
        data &= 0x07;
        break;
    case PCF8563_MO:
        data &= PCF8563_MO_C | 0x1f;
        break;
    default:
        break;
    }

    if (s->regs[PCF8563_ST1] & PCF8563_ST1_STOP) {
        s->regs[s->ptr] = data;
        return;
    }

    if (s->ptr == PCF8563_SC) {
        /* Writing seconds is the interface operation that clears VL. */
        s->regs[PCF8563_SC] = data;
    }

    qemu_get_timedate(&now, s->offset);
    switch (s->ptr) {
    case PCF8563_SC:
        now.tm_sec = from_bcd(data);
        break;
    case PCF8563_MN:
        now.tm_min = from_bcd(data);
        break;
    case PCF8563_HR:
        now.tm_hour = from_bcd(data);
        break;
    case PCF8563_DM:
        now.tm_mday = from_bcd(data);
        break;
    case PCF8563_DW:
        s->weekday_offset = (data + 7 - now.tm_wday) % 7;
        break;
    case PCF8563_MO:
        now.tm_mon = from_bcd(data & 0x1f) - 1;
        now.tm_year = ((data & PCF8563_MO_C) ? 1900 : 2000) +
                      (now.tm_year % 100) - 1900;
        break;
    case PCF8563_YR:
        now.tm_year = ((s->regs[PCF8563_MO] & PCF8563_MO_C) ? 1900 : 2000) +
                      from_bcd(data) - 1900;
        break;
    }
    s->offset = pcf8563_offset_from_rtc(&now);
    if (s->ptr == PCF8563_DM || s->ptr == PCF8563_MO ||
        s->ptr == PCF8563_YR) {
        qemu_get_timedate(&now, s->offset);
        s->weekday_offset = (weekday + 7 - now.tm_wday) % 7;
    }
    pcf8563_capture_time(s);
    pcf8563_alarm_reschedule(s);
}

static int pcf8563_send(I2CSlave *i2c, uint8_t data)
{
    PCF8563State *s = PCF8563(i2c);

    if (s->addr_byte) {
        s->ptr = data & (PCF8563_NUM_REGS - 1);
        s->addr_byte = false;
        return 0;
    }

    switch (s->ptr) {
    case PCF8563_ST1: {
        bool was_stopped = s->regs[PCF8563_ST1] & PCF8563_ST1_STOP;
        bool stop = data & PCF8563_ST1_STOP;

        if (!was_stopped && stop) {
            pcf8563_capture_time(s);
        }
        s->regs[PCF8563_ST1] = stop ? PCF8563_ST1_STOP : 0;
        if (was_stopped && !stop) {
            pcf8563_set_time_from_regs(s);
            pcf8563_capture_time(s);
        }
        pcf8563_alarm_reschedule(s);
        if (was_stopped != stop) {
            pcf8563_countdown_arm(s);
            pcf8563_update_clkout(s, true);
        }
        break;
    }
    case PCF8563_ST2: {
        uint8_t old = s->regs[PCF8563_ST2];

        /* AF and TF are cleared by writing zero; reserved bits read zero. */
        s->regs[PCF8563_ST2] = data &
            (PCF8563_ST2_TIE | PCF8563_ST2_AIE | PCF8563_ST2_TITP);
        s->regs[PCF8563_ST2] |= old & data & PCF8563_ST2_FLAGS;
        pcf8563_update_irq(s);
        break;
    }
    case PCF8563_SC ... PCF8563_YR:
        pcf8563_write_time(s, data);
        break;
    case PCF8563_AMN ... PCF8563_ADW:
        switch (s->ptr) {
        case PCF8563_AHR:
        case PCF8563_ADM:
            data &= 0xbf;
            break;
        case PCF8563_ADW:
            data &= 0x87;
            break;
        default:
            break;
        }
        s->regs[s->ptr] = data;
        pcf8563_alarm_reschedule(s);
        break;
    case PCF8563_CLKOUT:
        s->regs[PCF8563_CLKOUT] = data & 0x83;
        pcf8563_update_clkout(s, true);
        break;
    case PCF8563_TIMER_CONTROL: {
        uint8_t old = s->regs[PCF8563_TIMER_CONTROL];

        s->regs[PCF8563_TIMER_CONTROL] =
            data & PCF8563_TIMER_CONTROL_MASK;
        if (!(old & PCF8563_TIMER_TE) &&
            (s->regs[PCF8563_TIMER_CONTROL] & PCF8563_TIMER_TE)) {
            s->timer_load = s->regs[PCF8563_TIMER_VALUE];
        }
        if (old != s->regs[PCF8563_TIMER_CONTROL]) {
            pcf8563_countdown_arm(s);
        }
        pcf8563_update_irq(s);
        break;
    }
    case PCF8563_TIMER_VALUE:
        s->regs[PCF8563_TIMER_VALUE] = data;
        s->timer_load = data;
        pcf8563_countdown_arm(s);
        pcf8563_update_irq(s);
        break;
    default:
        qemu_log_mask(LOG_UNIMP,
                      "PCF8563: clock-output write at register "
                      "0x%02x value 0x%02x is not implemented\n",
                      s->ptr, data);
        break;
    }

    trace_pcf8563_send(s->ptr, data);
    s->ptr = (s->ptr + 1) & (PCF8563_NUM_REGS - 1);
    return 0;
}

static void pcf8563_reset_hold(Object *obj, ResetType type)
{
    PCF8563State *s = PCF8563(obj);

    /*
     * Table 27 in the PCF8563 datasheet defines these reset bits. Bits marked
     * X are undefined at power-up and unchanged by subsequent resets, so
     * preserve them while choosing zero for their initial deterministic state.
     */
    s->regs[PCF8563_ST1] = 0x08;
    s->regs[PCF8563_ST2] = 0;
    s->regs[PCF8563_SC] |= PCF8563_SC_LV;
    s->regs[PCF8563_AMN] |= 0x80;
    s->regs[PCF8563_AHR] |= 0x80;
    s->regs[PCF8563_ADM] |= 0x80;
    s->regs[PCF8563_ADW] |= 0x80;
    s->regs[PCF8563_CLKOUT] = (s->regs[PCF8563_CLKOUT] & 0x7c) | 0x80;
    pcf8563_update_clkout(s, true);
    s->regs[PCF8563_TIMER_CONTROL] =
        (s->regs[PCF8563_TIMER_CONTROL] & 0x7c) | 0x03;
    s->ptr = 0;
    s->addr_byte = false;
    s->alarm_match = false;
    timer_del(s->alarm_timer);
    timer_del(s->countdown_timer);
    timer_del(s->pulse_timer);
    s->timer_pulse_active = false;
    pcf8563_update_irq(s);
}

static int pcf8563_pre_save(void *opaque)
{
    PCF8563State *s = opaque;
    int64_t now = qemu_clock_get_ns(rtc_clock);

    s->countdown_remaining_ns = timer_pending(s->countdown_timer) ?
        MAX((int64_t)timer_expire_time_ns(s->countdown_timer) - now, 0) : 0;
    s->pulse_remaining_ns = timer_pending(s->pulse_timer) ?
        MAX((int64_t)timer_expire_time_ns(s->pulse_timer) - now, 0) : 0;
    return 0;
}

static int pcf8563_post_load(void *opaque, int version_id)
{
    PCF8563State *s = opaque;

    if (version_id < 2) {
        s->alarm_match = false;
    }
    if (version_id < 3) {
        s->timer_load = s->regs[PCF8563_TIMER_VALUE];
        s->timer_pulse_active = false;
    }
    if (version_id >= 4) {
        int64_t now = qemu_clock_get_ns(rtc_clock);

        timer_del(s->countdown_timer);
        if ((s->regs[PCF8563_TIMER_CONTROL] & PCF8563_TIMER_TE) &&
            !(s->regs[PCF8563_ST1] & PCF8563_ST1_STOP) &&
            s->regs[PCF8563_TIMER_VALUE]) {
            timer_mod(s->countdown_timer,
                      now + MAX(s->countdown_remaining_ns, 0));
        }
        timer_del(s->pulse_timer);
        if (s->timer_pulse_active) {
            timer_mod(s->pulse_timer, now + MAX(s->pulse_remaining_ns, 0));
        }
    } else {
        if (!timer_pending(s->countdown_timer)) {
            pcf8563_countdown_arm(s);
        }
        if (s->timer_pulse_active && !timer_pending(s->pulse_timer)) {
            s->timer_pulse_active = false;
        }
    }
    pcf8563_update_irq(s);
    pcf8563_update_clkout(s, false);
    pcf8563_alarm_reschedule(s);
    return 0;
}

static void pcf8563_init(Object *obj)
{
    PCF8563State *s = PCF8563(obj);

    s->alarm_timer = timer_new_ns(rtc_clock, pcf8563_alarm_timer, s);
    s->countdown_timer = timer_new_ns(rtc_clock, pcf8563_countdown_tick, s);
    s->pulse_timer = timer_new_ns(rtc_clock, pcf8563_pulse_expire, s);
    s->clkout = qdev_init_clock_out(DEVICE(s), "clkout");
    qdev_init_gpio_out_named(DEVICE(s), &s->int_n, "int_n", 1);
}

static void pcf8563_finalize(Object *obj)
{
    PCF8563State *s = PCF8563(obj);

    timer_free(s->alarm_timer);
    timer_free(s->countdown_timer);
    timer_free(s->pulse_timer);
}

static const VMStateDescription vmstate_pcf8563 = {
    .name = TYPE_PCF8563,
    .version_id = 4,
    .minimum_version_id = 1,
    .pre_save = pcf8563_pre_save,
    .post_load = pcf8563_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, PCF8563State),
        VMSTATE_INT64(offset, PCF8563State),
        VMSTATE_UINT8(weekday_offset, PCF8563State),
        VMSTATE_UINT8_ARRAY(regs, PCF8563State, PCF8563_NUM_REGS),
        VMSTATE_UINT8(ptr, PCF8563State),
        VMSTATE_BOOL(addr_byte, PCF8563State),
        VMSTATE_BOOL_V(alarm_match, PCF8563State, 2),
        VMSTATE_UINT8_V(timer_load, PCF8563State, 3),
        VMSTATE_BOOL_V(timer_pulse_active, PCF8563State, 3),
        VMSTATE_TIMER_PTR_V(countdown_timer, PCF8563State, 3),
        VMSTATE_TIMER_PTR_V(pulse_timer, PCF8563State, 3),
        VMSTATE_INT64_V(countdown_remaining_ns, PCF8563State, 4),
        VMSTATE_INT64_V(pulse_remaining_ns, PCF8563State, 4),
        VMSTATE_END_OF_LIST()
    }
};

static void pcf8563_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *sc = I2C_SLAVE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    sc->event = pcf8563_event;
    sc->recv = pcf8563_recv;
    sc->send = pcf8563_send;
    rc->phases.hold = pcf8563_reset_hold;
    dc->desc = "PCF8563 I2C RTC";
    dc->vmsd = &vmstate_pcf8563;
}

static const TypeInfo pcf8563_type_info = {
    .name = TYPE_PCF8563,
    .parent = TYPE_I2C_SLAVE,
    .instance_size = sizeof(PCF8563State),
    .instance_init = pcf8563_init,
    .instance_finalize = pcf8563_finalize,
    .class_init = pcf8563_class_init,
};

static void pcf8563_register_types(void)
{
    type_register_static(&pcf8563_type_info);
}

type_init(pcf8563_register_types)
