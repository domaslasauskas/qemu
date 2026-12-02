/*
 * *AT24C* series I2C EEPROM
 *
 * Copyright (c) 2015 Michael Davidsaver
 *
 * This work is licensed under the terms of the GNU GPL, version 2.  See
 * the LICENSE file in the top-level directory.
 */

#include "qemu/osdep.h"

#include "qapi/error.h"
#include "qemu/error-report.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "migration/vmstate.h"
#include "hw/i2c/i2c.h"
#include "hw/nvram/eeprom_at24c.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "system/block-backend.h"
#include "qom/object.h"

/* #define DEBUG_AT24C */

#ifdef DEBUG_AT24C
#define DPRINTK(FMT, ...) printf(TYPE_AT24C_EE " : " FMT, ## __VA_ARGS__)
#else
#define DPRINTK(FMT, ...) do {} while (0)
#endif

#define TYPE_AT24C_EE "at24c-eeprom"
OBJECT_DECLARE_SIMPLE_TYPE(EEPROMState, AT24C_EE)

struct EEPROMState {
    I2CSlave parent_obj;

    /* address counter */
    uint16_t cur;
    /* total size in bytes */
    uint32_t rsize;
    uint32_t page_size;
    uint8_t writable_config;
    uint8_t backend_config;
    /*
     * address byte number
     *  for  24c01, 24c02 size <= 256 byte, use only 1 byte
     *  otherwise size > 256, use 2 byte
     */
    uint8_t asize;

    bool writable;
    /* Cells changed in the current write transaction. */
    bool changed;
    uint32_t write_cycle_ms;
    uint64_t busy_until_ns;
    uint64_t busy_remaining_ns;
    /* during WRITE, # of address bytes transferred */
    uint8_t haveaddr;

    uint8_t *mem;

    BlockBackend *blk;

    const uint8_t *init_rom;
    uint32_t init_rom_size;
};

static
int at24c_eeprom_event(I2CSlave *s, enum i2c_event event)
{
    EEPROMState *ee = AT24C_EE(s);
    bool write_cycle = false;

    if ((event == I2C_START_SEND || event == I2C_START_RECV) &&
        ee->busy_until_ns > qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL)) {
        return 1;
    }

    switch (event) {
    case I2C_START_SEND:
        /* A new instruction before STOP aborts the pending page write. */
        ee->changed = false;
        ee->haveaddr = 0;
        break;
    case I2C_START_RECV:
        /* Repeated START into read mode is not the write-cycle STOP slot. */
        ee->changed = false;
        break;
    case I2C_FINISH:
        if (ee->blk && ee->changed) {
            int ret = blk_pwrite(ee->blk, 0, ee->rsize, ee->mem, 0);
            if (ret < 0) {
                error_report("%s: failed to write backing file", __func__);
            }
            DPRINTK("Wrote to backing file\n");
        }
        write_cycle = ee->changed && ee->writable && ee->write_cycle_ms;
        ee->changed = false;
        ee->haveaddr = 0;
        if (write_cycle) {
            ee->busy_until_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                                (uint64_t)ee->write_cycle_ms * SCALE_MS;
        }
        break;
    case I2C_NACK:
        break;
    default:
        return -1;
    }
    return 0;
}

static void at24c_eeprom_restart(I2CSlave *s)
{
    EEPROMState *ee = AT24C_EE(s);

    /* A repeated START is not a STOP and must not start the write cycle. */
    ee->changed = false;
    ee->haveaddr = 0;
}

static
uint8_t at24c_eeprom_recv(I2CSlave *s)
{
    EEPROMState *ee = AT24C_EE(s);
    uint8_t ret;

    /*
     * If got the byte address but not completely with address size
     * will return the invalid value
     */
    if (ee->haveaddr > 0 && ee->haveaddr < ee->asize) {
        return 0xff;
    }

    ret = ee->mem[ee->cur];

    ee->cur = (ee->cur + 1u) % ee->rsize;
    DPRINTK("Recv %02x %c\n", ret, ret);

    return ret;
}

static
int at24c_eeprom_send(I2CSlave *s, uint8_t data)
{
    EEPROMState *ee = AT24C_EE(s);

    if (ee->haveaddr < ee->asize) {
        ee->cur <<= 8;
        ee->cur |= data;
        ee->haveaddr++;
        if (ee->haveaddr == ee->asize) {
            ee->cur %= ee->rsize;
            DPRINTK("Set pointer %04x\n", ee->cur);
        }

    } else {
        if (ee->writable) {
            DPRINTK("Send %02x\n", data);
            ee->mem[ee->cur] = data;
            ee->changed = true;
        } else {
            DPRINTK("Send error %02x read-only\n", data);
        }
        if (ee->page_size) {
            uint32_t page_mask = ee->page_size - 1;

            ee->cur = (ee->cur & ~page_mask) |
                      ((ee->cur + 1) & page_mask);
        } else {
            ee->cur = (ee->cur + 1u) % ee->rsize;
        }

    }

    return 0;
}

I2CSlave *at24c_eeprom_init(I2CBus *bus, uint8_t address, uint32_t rom_size)
{
    return at24c_eeprom_init_rom(bus, address, rom_size, NULL, 0);
}

I2CSlave *at24c_eeprom_init_rom(I2CBus *bus, uint8_t address, uint32_t rom_size,
                                const uint8_t *init_rom, uint32_t init_rom_size)
{
    return at24c_eeprom_init_rom_drive(bus, address, rom_size, init_rom,
                                      init_rom_size, NULL, 0, 0);
}

I2CSlave *at24c_eeprom_init_rom_drive(I2CBus *bus, uint8_t address,
                                      uint32_t rom_size,
                                      const uint8_t *init_rom,
                                      uint32_t init_rom_size,
                                      BlockBackend *blk,
                                      uint32_t page_size,
                                      uint32_t write_cycle_ms)
{
    EEPROMState *s;
    Error **realize_errp = blk ? &error_fatal : &error_abort;

    s = AT24C_EE(i2c_slave_new(TYPE_AT24C_EE, address));

    qdev_prop_set_uint32(DEVICE(s), "rom-size", rom_size);
    qdev_prop_set_uint32(DEVICE(s), "page-size", page_size);
    qdev_prop_set_uint32(DEVICE(s), "write-cycle-time-ms", write_cycle_ms);
    if (blk) {
        qdev_prop_set_drive_err(DEVICE(s), "drive", blk, realize_errp);
    }

    /* TODO: Model init_rom with QOM properties. */
    s->init_rom = init_rom;
    s->init_rom_size = init_rom_size;

    i2c_slave_realize_and_unref(I2C_SLAVE(s), bus, realize_errp);

    return I2C_SLAVE(s);
}

static void at24c_eeprom_realize(DeviceState *dev, Error **errp)
{
    EEPROMState *ee = AT24C_EE(dev);

    if (ee->page_size &&
        ((ee->page_size & (ee->page_size - 1)) ||
         ee->page_size > (uint32_t)UINT16_MAX + 1 ||
         ee->page_size > ee->rsize ||
         ee->rsize % ee->page_size)) {
        error_setg(errp, "%s: invalid EEPROM page size %u for size %u",
                   TYPE_AT24C_EE, ee->page_size, ee->rsize);
        return;
    }

    if (ee->init_rom_size > ee->rsize) {
        error_setg(errp, "%s: init rom is larger than rom: %u > %u",
                   TYPE_AT24C_EE, ee->init_rom_size, ee->rsize);
        return;
    }

    if (ee->blk) {
        int64_t len = blk_getlength(ee->blk);

        if (len < ee->rsize) {
            error_setg(errp, "%s: Backing file size %" PRId64
                       " is smaller than EEPROM size %u",
                       TYPE_AT24C_EE, len, ee->rsize);
            return;
        }

        if (blk_set_perm(ee->blk, BLK_PERM_CONSISTENT_READ | BLK_PERM_WRITE,
                         BLK_PERM_ALL, &error_fatal) < 0)
        {
            error_setg(errp, "%s: Backing file incorrect permission",
                       TYPE_AT24C_EE);
            return;
        }
    }

    ee->writable_config = ee->writable;
    ee->backend_config = !!ee->blk;

    ee->mem = g_malloc0(ee->rsize);

    if (ee->blk) {
        int ret = blk_pread(ee->blk, 0, ee->rsize, ee->mem, 0);

        if (ret < 0) {
            error_setg(errp, "%s: Failed initial sync with backing file",
                       TYPE_AT24C_EE);
            return;
        }
        DPRINTK("Reset read backing file\n");
    } else if (ee->init_rom) {
        memcpy(ee->mem, ee->init_rom, MIN(ee->init_rom_size, ee->rsize));
    }

    /*
     * If address size didn't define with property set
     *   value is 0 as default, setting it by Rom size detecting.
     */
    if (ee->asize == 0) {
        if (ee->rsize <= 256) {
            ee->asize = 1;
        } else {
            ee->asize = 2;
        }
    }
}

static
void at24c_eeprom_reset(DeviceState *state)
{
    EEPROMState *ee = AT24C_EE(state);

    ee->changed = false;
    ee->cur = 0;
    ee->haveaddr = 0;
}

static int at24c_eeprom_pre_save(void *opaque)
{
    EEPROMState *ee = opaque;
    uint64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    /* Absolute virtual-clock deadlines are not portable across migration. */
    ee->busy_remaining_ns = ee->busy_until_ns > now ?
                            ee->busy_until_ns - now : 0;
    return 0;
}

static int at24c_eeprom_post_load(void *opaque, int version_id)
{
    EEPROMState *ee = opaque;
    uint64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (!ee->rsize || ee->cur >= ee->rsize || ee->haveaddr > ee->asize ||
        ee->busy_remaining_ns > (uint64_t)ee->write_cycle_ms * SCALE_MS ||
        ee->busy_remaining_ns > UINT64_MAX - now) {
        return -EINVAL;
    }

    ee->busy_until_ns = ee->busy_remaining_ns ?
                        now + ee->busy_remaining_ns : 0;
    return 0;
}

static const VMStateDescription vmstate_at24c_eeprom = {
    .name = TYPE_AT24C_EE,
    .version_id = 1,
    .minimum_version_id = 1,
    .pre_save = at24c_eeprom_pre_save,
    .post_load = at24c_eeprom_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_I2C_SLAVE(parent_obj, EEPROMState),
        VMSTATE_UINT32_EQUAL(rsize, EEPROMState),
        VMSTATE_UINT32_EQUAL(page_size, EEPROMState),
        VMSTATE_UINT32_EQUAL(write_cycle_ms, EEPROMState),
        VMSTATE_UINT8_EQUAL(asize, EEPROMState),
        VMSTATE_UINT8_EQUAL(writable_config, EEPROMState),
        VMSTATE_UINT8_EQUAL(backend_config, EEPROMState),
        VMSTATE_BOOL(writable, EEPROMState),
        VMSTATE_VBUFFER_UINT32(mem, EEPROMState, 1, NULL, rsize),
        VMSTATE_UINT16(cur, EEPROMState),
        VMSTATE_BOOL(changed, EEPROMState),
        VMSTATE_UINT8(haveaddr, EEPROMState),
        VMSTATE_UINT64(busy_remaining_ns, EEPROMState),
        VMSTATE_END_OF_LIST()
    }
};

static const Property at24c_eeprom_props[] = {
    DEFINE_PROP_UINT32("rom-size", EEPROMState, rsize, 0),
    DEFINE_PROP_UINT32("page-size", EEPROMState, page_size, 0),
    DEFINE_PROP_UINT32("write-cycle-time-ms", EEPROMState, write_cycle_ms, 0),
    DEFINE_PROP_UINT8("address-size", EEPROMState, asize, 0),
    DEFINE_PROP_BOOL("writable", EEPROMState, writable, true),
    DEFINE_PROP_DRIVE("drive", EEPROMState, blk),
};

static
void at24c_eeprom_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *k = I2C_SLAVE_CLASS(klass);

    dc->realize = &at24c_eeprom_realize;
    dc->vmsd = &vmstate_at24c_eeprom;
    k->event = &at24c_eeprom_event;
    k->restart = &at24c_eeprom_restart;
    k->recv = &at24c_eeprom_recv;
    k->send = &at24c_eeprom_send;

    device_class_set_props(dc, at24c_eeprom_props);
    device_class_set_legacy_reset(dc, at24c_eeprom_reset);
}

static
const TypeInfo at24c_eeprom_type = {
    .name = TYPE_AT24C_EE,
    .parent = TYPE_I2C_SLAVE,
    .instance_size = sizeof(EEPROMState),
    .class_size = sizeof(I2CSlaveClass),
    .class_init = at24c_eeprom_class_init,
};

static void at24c_eeprom_register(void)
{
    type_register_static(&at24c_eeprom_type);
}

type_init(at24c_eeprom_register)
