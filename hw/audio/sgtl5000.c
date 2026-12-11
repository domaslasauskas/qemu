/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/audio/sgtl5000.h"
#include "hw/core/register.h"
#include "hw/core/resettable.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define SGTL5000_CHIP_ID             0x0000
#define SGTL5000_CHIP_DIG_POWER      0x0002
#define SGTL5000_CHIP_CLK_CTRL       0x0004
#define SGTL5000_CHIP_I2S_CTRL       0x0006
#define SGTL5000_CHIP_SSS_CTRL       0x000a
#define SGTL5000_CHIP_LINREG_CTRL    0x0026
#define SGTL5000_CHIP_LINE_OUT_CTRL  0x002c
#define SGTL5000_CHIP_LINE_OUT_VOL   0x002e
#define SGTL5000_CHIP_ADCDAC_CTRL    0x000e
#define SGTL5000_CHIP_DAC_VOL        0x0010
#define SGTL5000_CHIP_PAD_STRENGTH   0x0014
#define SGTL5000_CHIP_ANA_ADC_CTRL   0x0020
#define SGTL5000_CHIP_ANA_HP_CTRL    0x0022
#define SGTL5000_CHIP_ANA_CTRL       0x0024
#define SGTL5000_CHIP_REF_CTRL       0x0028
#define SGTL5000_CHIP_MIC_CTRL       0x002a
#define SGTL5000_CHIP_ANA_POWER      0x0030
#define SGTL5000_CHIP_PLL_CTRL       0x0032
#define SGTL5000_CHIP_CLK_TOP_CTRL   0x0034
#define SGTL5000_CHIP_ANA_STATUS     0x0036
#define SGTL5000_CHIP_SHORT_CTRL     0x003c
#define SGTL5000_DAP_CTRL            0x0100
#define SGTL5000_DAP_PEQ             0x0102
#define SGTL5000_DAP_BASS_ENHANCE    0x0104
#define SGTL5000_DAP_BASS_ENH_CTRL  0x0106
#define SGTL5000_DAP_AUDIO_EQ        0x0108
#define SGTL5000_DAP_SURROUND        0x010a
#define SGTL5000_DAP_EQ_BAND0        0x0116
#define SGTL5000_DAP_EQ_BAND1        0x0118
#define SGTL5000_DAP_EQ_BAND2        0x011a
#define SGTL5000_DAP_EQ_BAND3        0x011c
#define SGTL5000_DAP_EQ_BAND4        0x011e
#define SGTL5000_DAP_MAIN_CHAN       0x0120
#define SGTL5000_DAP_MIX_CHAN        0x0122
#define SGTL5000_DAP_AVC_CTRL        0x0124
#define SGTL5000_DAP_AVC_THRESHOLD   0x0126
#define SGTL5000_DAP_AVC_ATTACK      0x0128
#define SGTL5000_DAP_AVC_DECAY       0x012a
#define SGTL5000_MAX_REG_OFFSET      0x013a
#define SGTL5000_REG_COUNT           (SGTL5000_MAX_REG_OFFSET / 2 + 1)
#define SGTL5000_CHIP_ID_VALUE       0xa011

static void sgtl5000_register_reset_access(unsigned int offset,
                                           uint16_t *reset, uint16_t *ro)
{
    /* SGTL5000_CONTROL_WORD_WRITE: NXP Rev. 7 Tables 17-23, 24-45, 49-59. */
    *reset = 0;
    *ro = 0;

    switch (offset) {
    case SGTL5000_CHIP_DIG_POWER:
        *ro = 0xff80;
        break;
    case SGTL5000_CHIP_CLK_CTRL:
        *reset = 0x0008;
        *ro = 0xffc0;
        break;
    case SGTL5000_CHIP_I2S_CTRL:
        *reset = 0x0010;
        *ro = 0xfe00;
        break;
    case SGTL5000_CHIP_SSS_CTRL:
        *reset = 0x0010;
        break;
    case SGTL5000_CHIP_ADCDAC_CTRL:
        *reset = 0x020c;
        *ro = 0xfc00;
        break;
    case SGTL5000_CHIP_DAC_VOL:
        *reset = 0x3c3c;
        break;
    case SGTL5000_CHIP_PAD_STRENGTH:
        *reset = 0x015f;
        break;
    case SGTL5000_CHIP_ANA_ADC_CTRL:
        *ro = 0xfe00;
        break;
    case SGTL5000_CHIP_ANA_HP_CTRL:
        *reset = 0x1818;
        *ro = 0x8080;
        break;
    case SGTL5000_CHIP_ANA_CTRL:
        *reset = 0x0111;
        *ro = 0xfe88;
        break;
    case SGTL5000_CHIP_REF_CTRL:
        *ro = 0xfe00;
        break;
    case SGTL5000_CHIP_LINREG_CTRL:
        *ro = 0xff80;
        break;
    case SGTL5000_CHIP_MIC_CTRL:
        *ro = 0xfc8c;
        break;
    case SGTL5000_CHIP_LINE_OUT_CTRL:
        *ro = 0xf0c0;
        break;
    case SGTL5000_CHIP_LINE_OUT_VOL:
        *reset = 0x0404;
        *ro = 0xe0e0;
        break;
    case SGTL5000_CHIP_ANA_POWER:
        *reset = 0x7060;
        break;
    case SGTL5000_CHIP_PLL_CTRL:
        *reset = 0x5000;
        break;
    case SGTL5000_CHIP_CLK_TOP_CTRL:
        *ro = 0xf000;
        break;
    case SGTL5000_CHIP_ANA_STATUS:
        *ro = 0xffff;
        break;
    case SGTL5000_CHIP_SHORT_CTRL:
        *ro = 0x8880;
        break;
    case SGTL5000_DAP_CTRL:
        *ro = 0xffee;
        break;
    case SGTL5000_DAP_PEQ:
        *ro = 0xfff8;
        break;
    case SGTL5000_DAP_BASS_ENHANCE:
        *reset = 0x0040;
        *ro = 0xfe8e;
        break;
    case SGTL5000_DAP_BASS_ENH_CTRL:
        *reset = 0x051f;
        *ro = 0xc080;
        break;
    case SGTL5000_DAP_AUDIO_EQ:
        *ro = 0xfffc;
        break;
    case SGTL5000_DAP_SURROUND:
        *reset = 0x0040;
        *ro = 0xff8c;
        break;
    case SGTL5000_DAP_EQ_BAND0:
    case SGTL5000_DAP_EQ_BAND1:
    case SGTL5000_DAP_EQ_BAND2:
    case SGTL5000_DAP_EQ_BAND3:
    case SGTL5000_DAP_EQ_BAND4:
        *reset = 0x002f;
        *ro = 0xff80;
        break;
    case SGTL5000_DAP_MAIN_CHAN:
        *reset = 0x8000;
        break;
    case SGTL5000_DAP_MIX_CHAN:
        break;
    case SGTL5000_DAP_AVC_CTRL:
        *reset = 0x5100;
        *ro = 0x8cde;
        break;
    case SGTL5000_DAP_AVC_THRESHOLD:
        *reset = 0x1473;
        break;
    case SGTL5000_DAP_AVC_ATTACK:
        *reset = 0x0028;
        *ro = 0xf000;
        break;
    case SGTL5000_DAP_AVC_DECAY:
        *reset = 0x0050;
        *ro = 0xf000;
        break;
    default:
        break;
    }
}

struct SGTL5000State {
    I2CSlave parent_obj;

    uint16_t regs[SGTL5000_REG_COUNT];
    RegisterInfo reg_info[SGTL5000_REG_COUNT];
    RegisterAccessInfo reg_access[SGTL5000_REG_COUNT];

    uint16_t reg_addr;
    uint8_t addr_bytes;
    uint8_t addr_msb;
    uint8_t data_msb;
    uint16_t read_word;
    bool data_msb_valid;
    bool read_lsb_next;
};

static uint16_t sgtl5000_reg_read(SGTL5000State *s, uint16_t addr)
{
    unsigned int index;
    uint16_t value;

    if ((addr & 1) || addr > SGTL5000_MAX_REG_OFFSET) {
        qemu_log_mask(LOG_UNIMP,
                      TYPE_SGTL5000 ": read outside modeled register window "
                      "at 0x%04x\n", addr);
        trace_sgtl5000_unimplemented(addr, false);
        return 0;
    }

    index = addr / 2;
    value = register_read(&s->reg_info[index], UINT16_MAX, TYPE_SGTL5000,
                          false);
    if (addr == SGTL5000_CHIP_SSS_CTRL) {
        /* CHIP_SSS_CTRL.I2S_SELECT (bits 1:0) is write-only. */
        value &= ~0x0003;
    }
    trace_sgtl5000_register_read(addr, value);
    return value;
}

static void sgtl5000_reg_write(SGTL5000State *s, uint16_t addr, uint16_t value)
{
    unsigned int index;

    if ((addr & 1) || addr > SGTL5000_MAX_REG_OFFSET) {
        qemu_log_mask(LOG_UNIMP,
                      TYPE_SGTL5000 ": write outside modeled register window "
                      "at 0x%04x value 0x%04x\n", addr, value);
        trace_sgtl5000_unimplemented(addr, true);
        return;
    }

    index = addr / 2;
    register_write(&s->reg_info[index], value, UINT16_MAX, TYPE_SGTL5000,
                   false);
    trace_sgtl5000_register_write(addr, s->regs[index]);
}

static int sgtl5000_send(I2CSlave *i2c, uint8_t data)
{
    SGTL5000State *s = SGTL5000(i2c);

    if (s->addr_bytes < 2) {
        if (s->addr_bytes == 0) {
            s->addr_msb = data;
        } else {
            s->reg_addr = ((uint16_t)s->addr_msb << 8) | data;
        }
        s->addr_bytes++;
        return 0;
    }

    if (!s->data_msb_valid) {
        s->data_msb = data;
        s->data_msb_valid = true;
    } else {
        uint16_t value = ((uint16_t)s->data_msb << 8) | data;

        sgtl5000_reg_write(s, s->reg_addr, value);
        s->reg_addr += 2;
        s->data_msb_valid = false;
    }

    return 0;
}

static uint8_t sgtl5000_recv(I2CSlave *i2c)
{
    SGTL5000State *s = SGTL5000(i2c);
    uint8_t value;

    if (!s->read_lsb_next) {
        s->read_word = sgtl5000_reg_read(s, s->reg_addr);
        value = s->read_word >> 8;
        s->read_lsb_next = true;
    } else {
        value = s->read_word;
        s->read_lsb_next = false;
        s->reg_addr += 2;
    }

    return value;
}

static int sgtl5000_event(I2CSlave *i2c, enum i2c_event event)
{
    SGTL5000State *s = SGTL5000(i2c);

    switch (event) {
    case I2C_START_SEND:
        s->addr_bytes = 0;
        s->data_msb_valid = false;
        s->read_lsb_next = false;
        break;
    case I2C_START_RECV:
        s->read_lsb_next = false;
        break;
    case I2C_FINISH:
    case I2C_NACK:
    case I2C_START_SEND_ASYNC:
        break;
    }

    return 0;
}

static void sgtl5000_reset_hold(Object *obj, ResetType type)
{
    SGTL5000State *s = SGTL5000(obj);
    unsigned int i;

    for (i = 0; i < SGTL5000_REG_COUNT; i++) {
        register_reset(&s->reg_info[i]);
    }

    s->reg_addr = 0;
    s->addr_bytes = 0;
    s->addr_msb = 0;
    s->data_msb = 0;
    s->read_word = 0;
    s->data_msb_valid = false;
    s->read_lsb_next = false;

    trace_sgtl5000_reset();
}

static const VMStateDescription vmstate_sgtl5000 = {
    .name = TYPE_SGTL5000,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, SGTL5000State),
        VMSTATE_UINT16_ARRAY(regs, SGTL5000State, SGTL5000_REG_COUNT),
        VMSTATE_UINT16(reg_addr, SGTL5000State),
        VMSTATE_UINT8(addr_bytes, SGTL5000State),
        VMSTATE_UINT8(addr_msb, SGTL5000State),
        VMSTATE_UINT8(data_msb, SGTL5000State),
        VMSTATE_UINT16(read_word, SGTL5000State),
        VMSTATE_BOOL(data_msb_valid, SGTL5000State),
        VMSTATE_BOOL(read_lsb_next, SGTL5000State),
        VMSTATE_END_OF_LIST()
    }
};

static void sgtl5000_init(Object *obj)
{
    SGTL5000State *s = SGTL5000(obj);
    unsigned int i;

    for (i = 0; i < SGTL5000_REG_COUNT; i++) {
        uint16_t reset;
        uint16_t ro;

        sgtl5000_register_reset_access(i * 2, &reset, &ro);
        s->reg_access[i] = (RegisterAccessInfo) {
            .name = i == 0 ? "CHIP_ID" : "register word",
            .ro = i == 0 ? UINT16_MAX : ro,
            .reset = i == 0 ? SGTL5000_CHIP_ID_VALUE : reset,
            .addr = i * 2,
        };
        s->reg_info[i] = (RegisterInfo) {
            .data = &s->regs[i],
            .data_size = sizeof(s->regs[i]),
            .access = &s->reg_access[i],
        };
        register_reset(&s->reg_info[i]);
    }
}

static void sgtl5000_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *sc = I2C_SLAVE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    sc->send = sgtl5000_send;
    sc->recv = sgtl5000_recv;
    sc->event = sgtl5000_event;
    rc->phases.hold = sgtl5000_reset_hold;
    dc->desc = "SGTL5000 audio codec I2C control interface";
    dc->vmsd = &vmstate_sgtl5000;
}

static const TypeInfo sgtl5000_type_info = {
    .name = TYPE_SGTL5000,
    .parent = TYPE_I2C_SLAVE,
    .instance_size = sizeof(SGTL5000State),
    .instance_init = sgtl5000_init,
    .class_init = sgtl5000_class_init,
};

static void sgtl5000_register_types(void)
{
    type_register_static(&sgtl5000_type_info);
}

type_init(sgtl5000_register_types)
