/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/audio/imx6_ssi.h"
#include "hw/core/irq.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_SSI_MMIO_SIZE       0x4000
#define IMX6_SSI_REG_COUNT       4
#define IMX6_SSI_UNIMP_WORDS     (IMX6_SSI_MMIO_SIZE / 4 / 64)
#define IMX6_SSI_TX_FIFO_DEPTH   15

#define IMX6_SSI_STX0            0x00
#define IMX6_SSI_SCR             0x10
#define IMX6_SSI_SISR            0x14
#define IMX6_SSI_SIER            0x18
#define IMX6_SSI_STCR            0x1c
#define IMX6_SSI_SRCR            0x20
#define IMX6_SSI_SFCSR           0x2c

#define IMX6_SSI_SCR_MASK        0x00001dff
#define IMX6_SSI_STCR_MASK       0x000003ff
#define IMX6_SSI_SRCR_MASK       0x000007ff
#define IMX6_SSI_SFCSR_RO_MASK   0xff00ff00
#define IMX6_SSI_SFCSR_TFCNT0_SHIFT 8
#define IMX6_SSI_STCR_TFEN0       (1U << 7)
#define IMX6_SSI_SCR_SSIEN        (1U << 0)
#define IMX6_SSI_SCR_TE           (1U << 1)
#define IMX6_SSI_SISR_TFE0        (1U << 0)
#define IMX6_SSI_SISR_TFE1        (1U << 1)
#define IMX6_SSI_SISR_TDE0        (1U << 12)
#define IMX6_SSI_SISR_TDE1        (1U << 13)
#define IMX6_SSI_SIER_TFE0IE      (1U << 0)
#define IMX6_SSI_SIER_TDE0IE      (1U << 12)
#define IMX6_SSI_SIER_TIE         (1U << 19)
#define IMX6_SSI_SIER_TDMAE       (1U << 20)
#define IMX6_SSI_SIER_MASK        0x01ffffff
#define IMX6_SSI_SFCSR_TFWM0_MASK 0xf

static uint64_t imx6_ssi_register_read_post(RegisterInfo *reg,
                                             uint64_t value);
static void imx6_ssi_register_write_post(RegisterInfo *reg, uint64_t value);

struct IMX6SSIState {
    SysBusDevice parent_obj;

    MemoryRegion mmio;
    uint32_t regs[IMX6_SSI_REG_COUNT];
    uint32_t sier;
    uint8_t tx0_count;
    RegisterInfo reg_info[IMX6_SSI_REG_COUNT];
    RegisterInfo sier_reg_info;
    uint64_t unimp_reads[IMX6_SSI_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_SSI_UNIMP_WORDS];
    qemu_irq irq;
    qemu_irq tx0_dma_req;
    bool tx0_dma_req_level;
};

static uint32_t imx6_ssi_sisr_read(IMX6SSIState *s)
{
    /* Status is projected at read; SSI serial-bit timing is not modeled. */
    uint32_t value = IMX6_SSI_SISR_TFE1 | IMX6_SSI_SISR_TDE1;
    uint32_t watermark = s->regs[3] & IMX6_SSI_SFCSR_TFWM0_MASK;
    uint32_t empty_slots = IMX6_SSI_TX_FIFO_DEPTH - s->tx0_count;

    /* TDE0 clears on STX0 writes; occupancy tracks it without a drain path. */
    if (s->tx0_count == 0) {
        value |= IMX6_SSI_SISR_TDE0;
    }
    /* TFE0 uses TFWM0 for enabled FIFO0; disabled mode keeps the reset bit. */
    if (!(s->regs[1] & IMX6_SSI_STCR_TFEN0) ||
        empty_slots >= watermark) {
        value |= IMX6_SSI_SISR_TFE0;
    }
    return value;
}

static void imx6_ssi_update_irq(IMX6SSIState *s)
{
    uint32_t scr = s->regs[0];
    uint32_t stcr = s->regs[1];
    uint32_t status = imx6_ssi_sisr_read(s);
    bool irq = false;
    bool dma_req;

    if ((scr & (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE)) ==
        (IMX6_SSI_SCR_SSIEN | IMX6_SSI_SCR_TE) &&
        (s->sier & IMX6_SSI_SIER_TIE)) {
        if (stcr & IMX6_SSI_STCR_TFEN0) {
            irq = (status & IMX6_SSI_SISR_TFE0) &&
                  (s->sier & IMX6_SSI_SIER_TFE0IE);
        } else {
            irq = (status & IMX6_SSI_SISR_TDE0) &&
                  (s->sier & IMX6_SSI_SIER_TDE0IE);
        }
    }

    qemu_set_irq(s->irq, irq);
    trace_imx6_ssi_irq(irq);

    /* §61.9.5: TDMAE selects FIFO0 TFE0 or disabled-FIFO TDE0. */
    dma_req = (s->sier & IMX6_SSI_SIER_TDMAE) &&
              ((stcr & IMX6_SSI_STCR_TFEN0) ?
               (status & IMX6_SSI_SISR_TFE0) :
               (status & IMX6_SSI_SISR_TDE0));

    if (s->tx0_dma_req_level != dma_req) {
        s->tx0_dma_req_level = dma_req;
        qemu_set_irq(s->tx0_dma_req, dma_req);
        trace_imx6_ssi_dma_req(dma_req);
    }
}

static const RegisterAccessInfo imx6_ssi_reg_access[IMX6_SSI_REG_COUNT] = {
    {
        .name = "SCR",
        .addr = IMX6_SSI_SCR,
        .rsvd = ~((uint64_t)IMX6_SSI_SCR_MASK),
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
    {
        .name = "STCR",
        .addr = IMX6_SSI_STCR,
        .reset = 0x00000200,
        .rsvd = ~((uint64_t)IMX6_SSI_STCR_MASK),
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
    {
        .name = "SRCR",
        .addr = IMX6_SSI_SRCR,
        .reset = 0x00000200,
        .rsvd = ~((uint64_t)IMX6_SSI_SRCR_MASK),
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
    {
        .name = "SFCSR",
        .addr = IMX6_SSI_SFCSR,
        .reset = 0x00810081,
        .ro = IMX6_SSI_SFCSR_RO_MASK,
        .post_read = imx6_ssi_register_read_post,
        .post_write = imx6_ssi_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ssi_sier_reg_access = {
    .name = "SIER",
    .addr = IMX6_SSI_SIER,
    .reset = 0x00003003,
    .rsvd = ~((uint64_t)IMX6_SSI_SIER_MASK),
    .post_read = imx6_ssi_register_read_post,
    .post_write = imx6_ssi_register_write_post,
};

static int imx6_ssi_reg_index(hwaddr offset)
{
    unsigned int i;

    for (i = 0; i < IMX6_SSI_REG_COUNT; i++) {
        if (imx6_ssi_reg_access[i].addr == offset) {
            return i;
        }
    }
    return -1;
}

static bool imx6_ssi_first_unimp_access(IMX6SSIState *s, hwaddr offset,
                                        bool is_write)
{
    uint64_t *accesses = is_write ? s->unimp_writes : s->unimp_reads;
    unsigned int reg = offset / sizeof(uint32_t);
    uint64_t mask = 1ULL << (reg % 64);

    if (accesses[reg / 64] & mask) {
        return false;
    }
    accesses[reg / 64] |= mask;
    return true;
}

static uint64_t imx6_ssi_register_read_post(RegisterInfo *reg,
                                             uint64_t value)
{
    IMX6SSIState *s = reg->opaque;

    if (reg->access->addr == IMX6_SSI_SFCSR) {
        value |= (uint32_t)s->tx0_count << IMX6_SSI_SFCSR_TFCNT0_SHIFT;
    }
    trace_imx6_ssi_register_read(reg->access->addr, value);
    return value;
}

static void imx6_ssi_register_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6SSIState *s = reg->opaque;

    if (reg->access->addr == IMX6_SSI_SCR &&
        !(value & IMX6_SSI_SCR_SSIEN)) {
        s->tx0_count = 0;
    }
    trace_imx6_ssi_register_write(reg->access->addr, value);
    imx6_ssi_update_irq(s);
}

static bool imx6_ssi_valid_access(hwaddr offset, unsigned size, bool is_write)
{
    if (offset == IMX6_SSI_STX0 &&
        (size == 1 || size == 2 || size == 4) &&
        !(offset & (size - 1))) {
        return true;
    }

    if (size == 4 && !(offset & 3)) {
        return true;
    }

    qemu_log_mask(LOG_GUEST_ERROR,
                  "%s: invalid %s at offset 0x%" HWADDR_PRIx
                  " size %u (requires aligned 32-bit access)\n",
                  TYPE_IMX6_SSI, is_write ? "write" : "read", offset, size);
    trace_imx6_ssi_invalid_access(offset, size, is_write);
    return false;
}

static uint64_t imx6_ssi_read(void *opaque, hwaddr offset, unsigned size)
{
    IMX6SSIState *s = opaque;
    int index;

    if (!imx6_ssi_valid_access(offset, size, false)) {
        return 0;
    }

    index = imx6_ssi_reg_index(offset);
    if (index >= 0) {
        return register_read(&s->reg_info[index], UINT32_MAX,
                             TYPE_IMX6_SSI, false);
    }

    if (offset == IMX6_SSI_SIER) {
        return register_read(&s->sier_reg_info, UINT32_MAX,
                             TYPE_IMX6_SSI, false);
    }

    if (offset == IMX6_SSI_SISR) {
        uint32_t value = imx6_ssi_sisr_read(s);

        trace_imx6_ssi_register_read(offset, value);
        return value;
    }

    if (imx6_ssi_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size %u\n", TYPE_IMX6_SSI, offset, size);
        trace_imx6_ssi_unimplemented(offset, false);
    }
    return 0;
}

static void imx6_ssi_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    IMX6SSIState *s = opaque;
    int index;

    if (!imx6_ssi_valid_access(offset, size, true)) {
        return;
    }

    if (offset == IMX6_SSI_STX0 &&
        (s->regs[0] & IMX6_SSI_SCR_SSIEN)) {
        unsigned limit = (s->regs[1] & IMX6_SSI_STCR_TFEN0) ?
                         IMX6_SSI_TX_FIFO_DEPTH : 1;

        if (s->tx0_count < limit) {
            s->tx0_count++;
            trace_imx6_ssi_tx0_fifo((uint32_t)s->tx0_count, false);
        } else {
            trace_imx6_ssi_tx0_fifo((uint32_t)s->tx0_count, true);
        }
        imx6_ssi_update_irq(s);
        return;
    }

    index = imx6_ssi_reg_index(offset);
    if (index >= 0) {
        register_write(&s->reg_info[index], value, UINT32_MAX,
                       TYPE_IMX6_SSI, false);
        return;
    }

    if (offset == IMX6_SSI_SIER) {
        register_write(&s->sier_reg_info, value, UINT32_MAX,
                       TYPE_IMX6_SSI, false);
        return;
    }

    if (imx6_ssi_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%"
                      HWADDR_PRIx " size %u value 0x%" PRIx64 "\n",
                      TYPE_IMX6_SSI, offset, size, value);
        trace_imx6_ssi_unimplemented(offset, true);
    }
}

static const MemoryRegionOps imx6_ssi_ops = {
    .read = imx6_ssi_read,
    .write = imx6_ssi_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
        .unaligned = true,
    },
    .impl = {
        .min_access_size = 1,
        .max_access_size = 4,
        .unaligned = true,
    },
};

static void imx6_ssi_reset(DeviceState *dev)
{
    IMX6SSIState *s = IMX6_SSI(dev);
    unsigned int i;

    for (i = 0; i < IMX6_SSI_REG_COUNT; i++) {
        register_reset(&s->reg_info[i]);
    }
    register_reset(&s->sier_reg_info);
    s->tx0_count = 0;
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    imx6_ssi_update_irq(s);
    trace_imx6_ssi_reset();
}

static int imx6_ssi_post_load(void *opaque, int version_id)
{
    IMX6SSIState *s = opaque;

    (void)version_id;
    imx6_ssi_update_irq(s);
    return 0;
}

static const VMStateDescription vmstate_imx6_ssi = {
    .name = TYPE_IMX6_SSI,
    .version_id = 3,
    .minimum_version_id = 1,
    .post_load = imx6_ssi_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6SSIState, IMX6_SSI_REG_COUNT),
        VMSTATE_UINT8_V(tx0_count, IMX6SSIState, 2),
        VMSTATE_UINT32_V(sier, IMX6SSIState, 3),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_ssi_init(Object *obj)
{
    IMX6SSIState *s = IMX6_SSI(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    unsigned int i;

    for (i = 0; i < IMX6_SSI_REG_COUNT; i++) {
        s->reg_info[i] = (RegisterInfo) {
            .data = &s->regs[i],
            .data_size = sizeof(s->regs[i]),
            .access = &imx6_ssi_reg_access[i],
            .opaque = s,
        };
    }
    s->sier_reg_info = (RegisterInfo) {
        .data = &s->sier,
        .data_size = sizeof(s->sier),
        .access = &imx6_ssi_sier_reg_access,
        .opaque = s,
    };

    memory_region_init_io(&s->mmio, OBJECT(s), &imx6_ssi_ops, s,
                          TYPE_IMX6_SSI, IMX6_SSI_MMIO_SIZE);
    sysbus_init_mmio(sbd, &s->mmio);
    sysbus_init_irq(sbd, &s->irq);
    qdev_init_gpio_out_named(DEVICE(s), &s->tx0_dma_req, "tx0-dma-req", 1);
}

static void imx6_ssi_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_ssi_reset);
    dc->vmsd = &vmstate_imx6_ssi;
    dc->desc = "i.MX6 SSI v1 (probe controls, TX FIFO0 status/IRQ/DMA request)";
}

static const TypeInfo imx6_ssi_info = {
    .name = TYPE_IMX6_SSI,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6SSIState),
    .instance_init = imx6_ssi_init,
    .class_init = imx6_ssi_class_init,
};

static void imx6_ssi_register_types(void)
{
    type_register_static(&imx6_ssi_info);
}

type_init(imx6_ssi_register_types)
