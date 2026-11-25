/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/misc/imx6_mmdc.h"
#include "hw/core/register.h"
#include "hw/core/qdev-properties.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_MMDC_MDMISC             0x018
#define IMX6_MMDC_MAPSR              0x404
#define IMX6_MMDC_MMIO_SIZE          0x4000
#define IMX6_MMDC_REG_COUNT          (IMX6_MMDC_MMIO_SIZE / sizeof(uint32_t))
#define IMX6_MMDC_MAPSR_PSD          BIT(0)
#define IMX6_MMDC_MAPSR_PSS          BIT(4)
#define IMX6_MMDC_UNIMP_WORDS        (IMX6_MMDC_REG_COUNT / 64)

struct IMX6MMDCState {
    SysBusDevice parent_obj;

    uint32_t regs[IMX6_MMDC_REG_COUNT];
    RegisterInfo *regs_info;
    RegisterAccessInfo *regs_access;
    uint64_t unimp_reads[IMX6_MMDC_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_MMDC_UNIMP_WORDS];
    uint32_t boot_mdmisc;
    uint32_t boot_mapsr;
};

static uint64_t imx6_mmdc_read_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_mmdc_register_read(reg->access->addr, value);
    return value;
}

static void imx6_mmdc_write_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_mmdc_register_write(reg->access->addr, value);
}

/* MMDC_RULE_MAPSR_AUTO_POWER_SAVE */
static void imx6_mmdc_mapsr_post_write(RegisterInfo *reg, uint64_t value)
{
    uint32_t *stored = reg->data;
    bool enabled = !(value & IMX6_MMDC_MAPSR_PSD);

    if (enabled) {
        *stored |= IMX6_MMDC_MAPSR_PSS;
    } else {
        *stored &= ~IMX6_MMDC_MAPSR_PSS;
    }

    trace_imx6_mmdc_register_write(reg->access->addr, value);
    trace_imx6_mmdc_mapsr_transition(enabled, *stored);
}

static bool imx6_mmdc_first_unimp_access(IMX6MMDCState *s, hwaddr offset,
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

/* MMDC_RULE_UNIMPLEMENTED_READ */
static uint64_t imx6_mmdc_unimp_read_post(RegisterInfo *reg, uint64_t value)
{
    IMX6MMDCState *s = IMX6_MMDC(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_mmdc_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size 4\n", TYPE_IMX6_MMDC, offset);
        trace_imx6_mmdc_unimplemented(offset, false);
    }
    return 0;
}

/* MMDC_RULE_UNIMPLEMENTED_WRITE */
static void imx6_mmdc_unimp_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6MMDCState *s = IMX6_MMDC(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_mmdc_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size 4 value 0x%" PRIx64 "\n",
                      TYPE_IMX6_MMDC, offset, value);
        trace_imx6_mmdc_unimplemented(offset, true);
    }
    *(uint32_t *)reg->data = 0;
}

static RegisterInfo *imx6_mmdc_find_reg(RegisterInfoArray *reg_array,
                                        hwaddr offset)
{
    int i;

    for (i = 0; i < reg_array->num_elements; i++) {
        RegisterInfo *reg = reg_array->r[i];

        if (reg->access->addr == offset) {
            return reg;
        }
    }
    return NULL;
}

static void imx6_mmdc_write(void *opaque, hwaddr offset, uint64_t value,
                            unsigned size)
{
    RegisterInfoArray *reg_array = opaque;
    RegisterInfo *reg = imx6_mmdc_find_reg(reg_array, offset);

    if (reg && reg->access->ro) {
        uint32_t old = *(uint32_t *)reg->data;
        uint32_t write_mask = size >= 4 ? UINT32_MAX : MAKE_64BIT_MASK(0,
                                                                       size * 8);
        uint32_t changed_ro = (old ^ value) & reg->access->ro & write_mask;

        if (changed_ro) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "%s: write changed read-only bits at offset 0x%"
                          HWADDR_PRIx ": 0x%08x\n", TYPE_IMX6_MMDC,
                          offset, changed_ro);
        }
    }

    register_write_memory(opaque, offset, value, size);
}

static const MemoryRegionOps imx6_mmdc_ops = {
    .read = register_read_memory,
    .write = imx6_mmdc_write,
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

static const RegisterAccessInfo imx6_mmdc_known_regs[] = {
    /* MMDC_RULE_MDMISC_DDR_TYPE */
    {
        .name = "MDMISC",
        .addr = IMX6_MMDC_MDMISC,
        .post_read = imx6_mmdc_read_post,
        .post_write = imx6_mmdc_write_post,
    },
    /* MMDC_RULE_MAPSR_AUTO_POWER_SAVE */
    {
        .name = "MAPSR",
        .addr = IMX6_MMDC_MAPSR,
        .ro = IMX6_MMDC_MAPSR_PSS,
        .post_read = imx6_mmdc_read_post,
        .post_write = imx6_mmdc_mapsr_post_write,
    },
};

static void imx6_mmdc_reset(DeviceState *dev)
{
    IMX6MMDCState *s = IMX6_MMDC(dev);

    memset(s->regs, 0, sizeof(s->regs));
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    s->regs[IMX6_MMDC_MDMISC / sizeof(uint32_t)] = s->boot_mdmisc;
    s->regs[IMX6_MMDC_MAPSR / sizeof(uint32_t)] = s->boot_mapsr;
    trace_imx6_mmdc_reset(s->boot_mdmisc, s->boot_mapsr);
}

static void imx6_mmdc_init(Object *obj)
{
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    IMX6MMDCState *s = IMX6_MMDC(obj);
    RegisterInfoArray *reg_array;
    unsigned int i;

    s->regs_info = g_new0(RegisterInfo, IMX6_MMDC_REG_COUNT);
    s->regs_access = g_new0(RegisterAccessInfo, IMX6_MMDC_REG_COUNT);
    for (i = 0; i < IMX6_MMDC_REG_COUNT; i++) {
        s->regs_access[i] = (RegisterAccessInfo) {
            .name = "UNIMPLEMENTED",
            .addr = i * sizeof(uint32_t),
            .post_read = imx6_mmdc_unimp_read_post,
            .post_write = imx6_mmdc_unimp_write_post,
        };
    }

    for (i = 0; i < ARRAY_SIZE(imx6_mmdc_known_regs); i++) {
        const RegisterAccessInfo *reg = &imx6_mmdc_known_regs[i];

        s->regs_access[reg->addr / sizeof(uint32_t)] = *reg;
    }

    reg_array = register_init_block32(DEVICE(obj), s->regs_access,
                                      IMX6_MMDC_REG_COUNT, s->regs_info,
                                      s->regs, &imx6_mmdc_ops, false,
                                      IMX6_MMDC_MMIO_SIZE);
    sysbus_init_mmio(sbd, &reg_array->mem);
}

static void imx6_mmdc_finalize(Object *obj)
{
    IMX6MMDCState *s = IMX6_MMDC(obj);

    g_free(s->regs_access);
    g_free(s->regs_info);
}

static const VMStateDescription vmstate_imx6_mmdc = {
    .name = TYPE_IMX6_MMDC,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6MMDCState, IMX6_MMDC_REG_COUNT),
        VMSTATE_END_OF_LIST()
    },
};

static const Property imx6_mmdc_properties[] = {
    DEFINE_PROP_UINT32("boot-mdmisc", IMX6MMDCState, boot_mdmisc, 0),
    DEFINE_PROP_UINT32("boot-mapsr", IMX6MMDCState, boot_mapsr, 0),
};

static void imx6_mmdc_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_mmdc_reset);
    device_class_set_props(dc, imx6_mmdc_properties);
    dc->vmsd = &vmstate_imx6_mmdc;
    dc->desc = "i.MX6 MMDC0 (partial)";
}

static const TypeInfo imx6_mmdc_info = {
    .name = TYPE_IMX6_MMDC,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6MMDCState),
    .instance_init = imx6_mmdc_init,
    .instance_finalize = imx6_mmdc_finalize,
    .class_init = imx6_mmdc_class_init,
};

static void imx6_mmdc_register_types(void)
{
    type_register_static(&imx6_mmdc_info);
}

type_init(imx6_mmdc_register_types)
