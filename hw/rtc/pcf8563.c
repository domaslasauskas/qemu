/*
 * NXP PCF8563 I2C real-time clock
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "hw/core/resettable.h"
#include "hw/i2c/i2c.h"
#include "hw/rtc/pcf8563.h"
#include "migration/vmstate.h"
#include "qemu/bcd.h"
#include "qemu/log.h"
#include "qom/object.h"
#include "system/rtc.h"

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

#define PCF8563_ST1_STOP  (1 << 5)
#define PCF8563_SC_LV     (1 << 7)
#define PCF8563_MO_C      (1 << 7)
#define PCF8563_ST2_TIE   (1 << 0)
#define PCF8563_ST2_AIE   (1 << 1)
#define PCF8563_ST2_TF    (1 << 2)
#define PCF8563_ST2_AF    (1 << 3)
#define PCF8563_ST2_TITP  (1 << 4)
#define PCF8563_ST2_FLAGS (PCF8563_ST2_TF | PCF8563_ST2_AF)

OBJECT_DECLARE_SIMPLE_TYPE(PCF8563State, PCF8563)

struct PCF8563State {
    I2CSlave parent_obj;

    int64_t offset;
    uint8_t weekday_offset;
    uint8_t regs[PCF8563_NUM_REGS];
    uint8_t ptr;
    bool addr_byte;
};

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
    s->offset = qemu_timedate_diff(&now);
    qemu_get_timedate(&now, s->offset);
    s->weekday_offset = (weekday + 7 - now.tm_wday) % 7;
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

    if (s->ptr <= PCF8563_YR) {
        value = s->regs[s->ptr];
    } else {
        qemu_log_mask(LOG_UNIMP,
                      "PCF8563: alarm/timer/clock-output read at register "
                      "0x%02x is not implemented\n", s->ptr);
        value = s->regs[s->ptr];
    }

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
    s->offset = qemu_timedate_diff(&now);
    if (s->ptr == PCF8563_DM || s->ptr == PCF8563_MO ||
        s->ptr == PCF8563_YR) {
        qemu_get_timedate(&now, s->offset);
        s->weekday_offset = (weekday + 7 - now.tm_wday) % 7;
    }
    pcf8563_capture_time(s);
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
        break;
    }
    case PCF8563_ST2: {
        uint8_t old = s->regs[PCF8563_ST2];

        /* AF and TF are cleared by writing zero; reserved bits read zero. */
        s->regs[PCF8563_ST2] = data &
            (PCF8563_ST2_TIE | PCF8563_ST2_AIE | PCF8563_ST2_TITP);
        s->regs[PCF8563_ST2] |= old & data & PCF8563_ST2_FLAGS;
        break;
    }
    case PCF8563_SC ... PCF8563_YR:
        pcf8563_write_time(s, data);
        break;
    default:
        qemu_log_mask(LOG_UNIMP,
                      "PCF8563: alarm/timer/clock-output write at register "
                      "0x%02x value 0x%02x is not implemented\n",
                      s->ptr, data);
        break;
    }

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
    s->regs[0x09] |= 0x80;
    s->regs[0x0a] |= 0x80;
    s->regs[0x0b] |= 0x80;
    s->regs[0x0c] |= 0x80;
    s->regs[0x0d] = (s->regs[0x0d] & 0x7c) | 0x80;
    s->regs[0x0e] = (s->regs[0x0e] & 0x7c) | 0x03;
    s->ptr = 0;
    s->addr_byte = false;
}

static const VMStateDescription vmstate_pcf8563 = {
    .name = TYPE_PCF8563,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, PCF8563State),
        VMSTATE_INT64(offset, PCF8563State),
        VMSTATE_UINT8(weekday_offset, PCF8563State),
        VMSTATE_UINT8_ARRAY(regs, PCF8563State, PCF8563_NUM_REGS),
        VMSTATE_UINT8(ptr, PCF8563State),
        VMSTATE_BOOL(addr_byte, PCF8563State),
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
    .class_init = pcf8563_class_init,
};

static void pcf8563_register_types(void)
{
    type_register_static(&pcf8563_type_info);
}

type_init(pcf8563_register_types)
