/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/misc/imx6_gpr.h"
#include "hw/arm/fsl-imx6.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_GPR2              0x008
#define IMX6_GPR3              0x00c
#define IMX6_GPR2_RW_MASK      0x003707ff
#define IMX6_GPR3_LVDS_MASK    0x000003c0
#define IMX6_GPR3_RO_MASK      0x7ffe7c3c
#define IMX6_GPR3_RSVD_MASK    0x80018003
#define IMX6_GPR3_RESET        0x01e00000
#define IMX6_GPR_UNIMP_WORDS   (FSL_IMX6_IOMUXC_SIZE / sizeof(uint32_t) / 64)

struct IMX6GPRState {
    SysBusDevice parent_obj;

    MemoryRegion mmio;
    RegisterInfo gpr2_reg_info;
    RegisterInfo gpr3_reg_info;
    uint32_t gpr2;
    uint32_t gpr3;
    uint64_t unimp_reads[IMX6_GPR_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_GPR_UNIMP_WORDS];
};

static void imx6_gpr_write_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_gpr_register_write(reg->access->addr, value);
}

static uint64_t imx6_gpr3_pre_write(RegisterInfo *reg, uint64_t value)
{
    uint32_t lvds0 = extract32(value, 6, 2);
    uint32_t lvds1 = extract32(value, 8, 2);

    if (lvds0 == 3 || lvds1 == 3) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "%s: reserved LVDS mux encoding at GPR3: LVDS0=%u "
                      "LVDS1=%u\n", TYPE_IMX6_GPR, lvds0, lvds1);
        trace_imx6_gpr_invalid_mux(lvds0, lvds1);
        return *(uint32_t *)reg->data;
    }

    return value;
}

static const RegisterAccessInfo imx6_gpr_access[] = {
    {
        .name = "GPR2_LDB_CTRL",
        .addr = IMX6_GPR2,
        .rsvd = ~((uint64_t)IMX6_GPR2_RW_MASK),
        .reset = 0,
        .post_write = imx6_gpr_write_post,
    },
    {
        .name = "GPR3",
        .addr = IMX6_GPR3,
        .ro = IMX6_GPR3_RO_MASK,
        .rsvd = IMX6_GPR3_RSVD_MASK,
        .reset = IMX6_GPR3_RESET,
        .pre_write = imx6_gpr3_pre_write,
        .post_write = imx6_gpr_write_post,
    },
};

static RegisterInfo *imx6_gpr_reg(IMX6GPRState *s, hwaddr offset)
{
    switch (offset) {
    case IMX6_GPR2:
        return &s->gpr2_reg_info;
    case IMX6_GPR3:
        return &s->gpr3_reg_info;
    default:
        return NULL;
    }
}

static bool imx6_gpr_first_unimplemented(IMX6GPRState *s, hwaddr offset,
                                         bool is_write)
{
    uint64_t *accesses = is_write ? s->unimp_writes : s->unimp_reads;
    unsigned int word = offset / sizeof(uint32_t);
    uint64_t mask = 1ULL << (word % 64);

    if (accesses[word / 64] & mask) {
        return false;
    }
    accesses[word / 64] |= mask;
    return true;
}

static uint64_t imx6_gpr_read(void *opaque, hwaddr offset, unsigned size)
{
    IMX6GPRState *s = IMX6_GPR(opaque);
    RegisterInfo *reg = imx6_gpr_reg(s, offset);
    uint64_t value;

    if (!reg) {
        if (imx6_gpr_first_unimplemented(s, offset, false)) {
            qemu_log_mask(LOG_UNIMP,
                          "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                          " size %u\n", TYPE_IMX6_GPR, offset, size);
            trace_imx6_gpr_unimplemented(offset, false, 0);
        }
        return 0;
    }

    value = register_read(reg, UINT32_MAX, TYPE_IMX6_GPR, false);
    trace_imx6_gpr_register_read(offset, value);
    return value;
}

static void imx6_gpr_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    IMX6GPRState *s = IMX6_GPR(opaque);
    RegisterInfo *reg = imx6_gpr_reg(s, offset);

    if (!reg) {
        if (imx6_gpr_first_unimplemented(s, offset, true)) {
            qemu_log_mask(LOG_UNIMP,
                          "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                          " size %u value 0x%" PRIx64 "\n",
                          TYPE_IMX6_GPR, offset, size, value);
            trace_imx6_gpr_unimplemented(offset, true, value);
        }
        return;
    }

    register_write(reg, value, UINT32_MAX, TYPE_IMX6_GPR, false);
}

static const MemoryRegionOps imx6_gpr_ops = {
    .read = imx6_gpr_read,
    .write = imx6_gpr_write,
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

static void imx6_gpr_reset(DeviceState *dev)
{
    IMX6GPRState *s = IMX6_GPR(dev);

    register_reset(&s->gpr2_reg_info);
    register_reset(&s->gpr3_reg_info);
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    trace_imx6_gpr_reset();
}

static void imx6_gpr_init(Object *obj)
{
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    IMX6GPRState *s = IMX6_GPR(obj);

    s->gpr2_reg_info = (RegisterInfo) {
        .data = &s->gpr2,
        .data_size = sizeof(s->gpr2),
        .access = &imx6_gpr_access[0],
        .opaque = s,
    };
    s->gpr3_reg_info = (RegisterInfo) {
        .data = &s->gpr3,
        .data_size = sizeof(s->gpr3),
        .access = &imx6_gpr_access[1],
        .opaque = s,
    };

    memory_region_init_io(&s->mmio, obj, &imx6_gpr_ops, s,
                          TYPE_IMX6_GPR, FSL_IMX6_IOMUXC_SIZE);
    sysbus_init_mmio(sbd, &s->mmio);
}

static const VMStateDescription vmstate_imx6_gpr = {
    .name = TYPE_IMX6_GPR,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(gpr2, IMX6GPRState),
        VMSTATE_UINT32(gpr3, IMX6GPRState),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_gpr_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_gpr_reset);
    dc->vmsd = &vmstate_imx6_gpr;
    dc->desc = "i.MX6 IOMUXC GPR (partial)";
}

static const TypeInfo imx6_gpr_type_info = {
    .name = TYPE_IMX6_GPR,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6GPRState),
    .instance_init = imx6_gpr_init,
    .class_init = imx6_gpr_class_init,
};

static void imx6_gpr_register_types(void)
{
    type_register_static(&imx6_gpr_type_info);
}

type_init(imx6_gpr_register_types)
