/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/audio/imx6_audmux.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_AUDMUX_MMIO_SIZE       0x4000
#define IMX6_AUDMUX_REG_COUNT       (IMX6_AUDMUX_MMIO_SIZE / sizeof(uint32_t))
#define IMX6_AUDMUX_UNIMP_WORDS     (IMX6_AUDMUX_REG_COUNT / 64)
#define IMX6_AUDMUX_PTCR_MASK       0xfffff800
#define IMX6_AUDMUX_PDCR_MASK       0x0000f3ff

struct IMX6AUDMUXState {
    SysBusDevice parent_obj;

    RegisterInfo *regs_info;
    RegisterAccessInfo *regs_access;
    uint32_t regs[IMX6_AUDMUX_REG_COUNT];
    uint64_t unimp_reads[IMX6_AUDMUX_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_AUDMUX_UNIMP_WORDS];
};

static bool imx6_audmux_is_known(hwaddr offset)
{
    return offset == 0x00 || offset == 0x04 ||
           offset == 0x18 || offset == 0x1c;
}

static bool imx6_audmux_first_unimp_access(IMX6AUDMUXState *s,
                                           hwaddr offset, bool is_write)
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

static uint64_t imx6_audmux_register_read_post(RegisterInfo *reg,
                                                uint64_t value)
{
    trace_imx6_audmux_register_read(reg->access->addr, value);
    return value;
}

static void imx6_audmux_register_write_post(RegisterInfo *reg,
                                            uint64_t value)
{
    trace_imx6_audmux_register_write(reg->access->addr, value);
}

static uint64_t imx6_audmux_unimplemented_read_post(RegisterInfo *reg,
                                                     uint64_t value)
{
    IMX6AUDMUXState *s = IMX6_AUDMUX(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_audmux_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size 4\n", TYPE_IMX6_AUDMUX, offset);
        trace_imx6_audmux_unimplemented(offset, false);
    }
    return 0;
}

static uint64_t imx6_audmux_unimplemented_write_pre(RegisterInfo *reg,
                                                    uint64_t value)
{
    IMX6AUDMUXState *s = IMX6_AUDMUX(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_audmux_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size 4 value 0x%" PRIx64 "\n",
                      TYPE_IMX6_AUDMUX, offset, value);
        trace_imx6_audmux_unimplemented(offset, true);
    }
    return 0;
}

static bool imx6_audmux_valid_access(void *opaque, hwaddr offset,
                                    unsigned size, bool is_write,
                                    MemTxAttrs attrs)
{
    (void)opaque;
    (void)attrs;

    if (size == sizeof(uint32_t) && !(offset & (sizeof(uint32_t) - 1))) {
        return true;
    }

    qemu_log_mask(LOG_GUEST_ERROR,
                  "%s: invalid %s at offset 0x%" HWADDR_PRIx
                  " size %u (requires aligned 32-bit access)\n",
                  TYPE_IMX6_AUDMUX, is_write ? "write" : "read",
                  offset, size);
    trace_imx6_audmux_invalid_access(offset, size, is_write);
    return false;
}

static const MemoryRegionOps imx6_audmux_ops = {
    .read = register_read_memory,
    .write = register_write_memory,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .accepts = imx6_audmux_valid_access,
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

static const RegisterAccessInfo imx6_audmux_ptcr1 = {
    .name = "PTCR1",
    .addr = 0x00,
    .rsvd = ~((uint64_t)IMX6_AUDMUX_PTCR_MASK),
    .post_read = imx6_audmux_register_read_post,
    .post_write = imx6_audmux_register_write_post,
};

static const RegisterAccessInfo imx6_audmux_pdcr1 = {
    .name = "PDCR1",
    .addr = 0x04,
    .rsvd = ~((uint64_t)IMX6_AUDMUX_PDCR_MASK),
    .post_read = imx6_audmux_register_read_post,
    .post_write = imx6_audmux_register_write_post,
};

static const RegisterAccessInfo imx6_audmux_ptcr4 = {
    .name = "PTCR4",
    .addr = 0x18,
    .rsvd = ~((uint64_t)IMX6_AUDMUX_PTCR_MASK),
    .post_read = imx6_audmux_register_read_post,
    .post_write = imx6_audmux_register_write_post,
};

static const RegisterAccessInfo imx6_audmux_pdcr4 = {
    .name = "PDCR4",
    .addr = 0x1c,
    .rsvd = ~((uint64_t)IMX6_AUDMUX_PDCR_MASK),
    .post_read = imx6_audmux_register_read_post,
    .post_write = imx6_audmux_register_write_post,
};

static void imx6_audmux_reset(DeviceState *dev)
{
    IMX6AUDMUXState *s = IMX6_AUDMUX(dev);

    memset(s->regs, 0, sizeof(s->regs));
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    trace_imx6_audmux_reset();
}

static void imx6_audmux_init(Object *obj)
{
    IMX6AUDMUXState *s = IMX6_AUDMUX(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    RegisterInfoArray *reg_array;
    unsigned int i;

    s->regs_info = g_new0(RegisterInfo, IMX6_AUDMUX_REG_COUNT);
    s->regs_access = g_new0(RegisterAccessInfo, IMX6_AUDMUX_REG_COUNT);
    for (i = 0; i < IMX6_AUDMUX_REG_COUNT; i++) {
        s->regs_access[i] = (RegisterAccessInfo) {
            .name = "UNIMPLEMENTED",
            .addr = i * sizeof(uint32_t),
            .pre_write = imx6_audmux_unimplemented_write_pre,
            .post_read = imx6_audmux_unimplemented_read_post,
        };
    }

    s->regs_access[0] = imx6_audmux_ptcr1;
    s->regs_access[1] = imx6_audmux_pdcr1;
    s->regs_access[6] = imx6_audmux_ptcr4;
    s->regs_access[7] = imx6_audmux_pdcr4;

    g_assert(imx6_audmux_is_known(s->regs_access[0].addr));
    g_assert(imx6_audmux_is_known(s->regs_access[1].addr));
    g_assert(imx6_audmux_is_known(s->regs_access[6].addr));
    g_assert(imx6_audmux_is_known(s->regs_access[7].addr));

    reg_array = register_init_block32(DEVICE(obj), s->regs_access,
                                      IMX6_AUDMUX_REG_COUNT, s->regs_info,
                                      s->regs, &imx6_audmux_ops, false,
                                      IMX6_AUDMUX_MMIO_SIZE);
    sysbus_init_mmio(sbd, &reg_array->mem);
}

static void imx6_audmux_finalize(Object *obj)
{
    IMX6AUDMUXState *s = IMX6_AUDMUX(obj);

    g_free(s->regs_access);
    g_free(s->regs_info);
}

static const VMStateDescription vmstate_imx6_audmux = {
    .name = TYPE_IMX6_AUDMUX,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6AUDMUXState, IMX6_AUDMUX_REG_COUNT),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_audmux_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_audmux_reset);
    dc->vmsd = &vmstate_imx6_audmux;
    dc->desc = "i.MX6 AUDMUX v2 (captured port control subset)";
}

static const TypeInfo imx6_audmux_info = {
    .name = TYPE_IMX6_AUDMUX,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6AUDMUXState),
    .instance_init = imx6_audmux_init,
    .instance_finalize = imx6_audmux_finalize,
    .class_init = imx6_audmux_class_init,
};

static void imx6_audmux_register_types(void)
{
    type_register_static(&imx6_audmux_info);
}

type_init(imx6_audmux_register_types)
