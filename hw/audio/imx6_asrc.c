/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/audio/imx6_asrc.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_ASRC_MMIO_SIZE       0x4000
#define IMX6_ASRC_REG_COUNT       (IMX6_ASRC_MMIO_SIZE / sizeof(uint32_t))
#define IMX6_ASRC_UNIMP_WORDS     (IMX6_ASRC_REG_COUNT / 64)
#define IMX6_ASRC_ASRCTR          0x00
#define IMX6_ASRC_ASRIER           0x04
#define IMX6_ASRC_ASRPM1           0x40
#define IMX6_ASRC_ASRPM2           0x44
#define IMX6_ASRC_ASRPM3           0x48
#define IMX6_ASRC_ASRPM4           0x4c
#define IMX6_ASRC_ASRPM5           0x50
#define IMX6_ASRC_ASRTFR1          0x54
#define IMX6_ASRC_ASR76K           0x98
#define IMX6_ASRC_ASR56K           0x9c
#define IMX6_ASRC_TF_BASE_MASK     0x00001fc0

struct IMX6ASRCState {
    SysBusDevice parent_obj;

    RegisterInfo *regs_info;
    RegisterAccessInfo *regs_access;
    uint32_t regs[IMX6_ASRC_REG_COUNT];
    uint64_t unimp_reads[IMX6_ASRC_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_ASRC_UNIMP_WORDS];
    qemu_irq irq;
};

static bool imx6_asrc_is_known(hwaddr offset)
{
    switch (offset) {
    case IMX6_ASRC_ASRCTR:
    case IMX6_ASRC_ASRIER:
    case IMX6_ASRC_ASRPM1:
    case IMX6_ASRC_ASRPM2:
    case IMX6_ASRC_ASRPM3:
    case IMX6_ASRC_ASRPM4:
    case IMX6_ASRC_ASRPM5:
    case IMX6_ASRC_ASRTFR1:
    case IMX6_ASRC_ASR76K:
    case IMX6_ASRC_ASR56K:
        return true;
    default:
        return false;
    }
}

static bool imx6_asrc_first_unimp_access(IMX6ASRCState *s, hwaddr offset,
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

static uint64_t imx6_asrc_register_read_post(RegisterInfo *reg,
                                             uint64_t value)
{
    trace_imx6_asrc_register_read(reg->access->addr, value);
    return value;
}

static void imx6_asrc_register_write_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_asrc_register_write(reg->access->addr, value);
}

static uint64_t imx6_asrc_unimplemented_read_post(RegisterInfo *reg,
                                                 uint64_t value)
{
    IMX6ASRCState *s = IMX6_ASRC(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_asrc_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size 4\n", TYPE_IMX6_ASRC, offset);
        trace_imx6_asrc_unimplemented(offset, false);
    }
    return 0;
}

static uint64_t imx6_asrc_unimplemented_write_pre(RegisterInfo *reg,
                                                 uint64_t value)
{
    IMX6ASRCState *s = IMX6_ASRC(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_asrc_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size 4 value 0x%" PRIx64 "\n",
                      TYPE_IMX6_ASRC, offset, value);
        trace_imx6_asrc_unimplemented(offset, true);
    }
    return 0;
}

static bool imx6_asrc_valid_access(void *opaque, hwaddr offset,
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
                  TYPE_IMX6_ASRC, is_write ? "write" : "read", offset, size);
    trace_imx6_asrc_invalid_access(offset, size, is_write);
    return false;
}

static const MemoryRegionOps imx6_asrc_ops = {
    .read = register_read_memory,
    .write = register_write_memory,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .accepts = imx6_asrc_valid_access,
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

static const RegisterAccessInfo imx6_asrc_asrctr = {
    .name = "ASRCTR",
    .addr = IMX6_ASRC_ASRCTR,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asrier = {
    .name = "ASRIER",
    .addr = IMX6_ASRC_ASRIER,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asrpm1 = {
    .name = "ASRPM1",
    .addr = IMX6_ASRC_ASRPM1,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asrpm2 = {
    .name = "ASRPM2",
    .addr = IMX6_ASRC_ASRPM2,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asrpm3 = {
    .name = "ASRPM3",
    .addr = IMX6_ASRC_ASRPM3,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asrpm4 = {
    .name = "ASRPM4",
    .addr = IMX6_ASRC_ASRPM4,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asrpm5 = {
    .name = "ASRPM5",
    .addr = IMX6_ASRC_ASRPM5,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

/* ASRC_INIT_TASK_BASE: Linux programs the documented TF_BASE field [12:6]. */
static const RegisterAccessInfo imx6_asrc_asrtfr1 = {
    .name = "ASRTFR1",
    .addr = IMX6_ASRC_ASRTFR1,
    .rsvd = ~((uint64_t)IMX6_ASRC_TF_BASE_MASK),
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asr76k = {
    .name = "ASR76K",
    .addr = IMX6_ASRC_ASR76K,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static const RegisterAccessInfo imx6_asrc_asr56k = {
    .name = "ASR56K",
    .addr = IMX6_ASRC_ASR56K,
    .post_read = imx6_asrc_register_read_post,
    .post_write = imx6_asrc_register_write_post,
};

static void imx6_asrc_reset(DeviceState *dev)
{
    IMX6ASRCState *s = IMX6_ASRC(dev);

    memset(s->regs, 0, sizeof(s->regs));
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    trace_imx6_asrc_reset();
}

static void imx6_asrc_init(Object *obj)
{
    IMX6ASRCState *s = IMX6_ASRC(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    RegisterInfoArray *reg_array;
    unsigned int i;

    s->regs_info = g_new0(RegisterInfo, IMX6_ASRC_REG_COUNT);
    s->regs_access = g_new0(RegisterAccessInfo, IMX6_ASRC_REG_COUNT);
    for (i = 0; i < IMX6_ASRC_REG_COUNT; i++) {
        s->regs_access[i] = (RegisterAccessInfo) {
            .name = "UNIMPLEMENTED",
            .addr = i * sizeof(uint32_t),
            .pre_write = imx6_asrc_unimplemented_write_pre,
            .post_read = imx6_asrc_unimplemented_read_post,
        };
    }

    s->regs_access[IMX6_ASRC_ASRCTR / 4] = imx6_asrc_asrctr;
    s->regs_access[IMX6_ASRC_ASRIER / 4] = imx6_asrc_asrier;
    s->regs_access[IMX6_ASRC_ASRPM1 / 4] = imx6_asrc_asrpm1;
    s->regs_access[IMX6_ASRC_ASRPM2 / 4] = imx6_asrc_asrpm2;
    s->regs_access[IMX6_ASRC_ASRPM3 / 4] = imx6_asrc_asrpm3;
    s->regs_access[IMX6_ASRC_ASRPM4 / 4] = imx6_asrc_asrpm4;
    s->regs_access[IMX6_ASRC_ASRPM5 / 4] = imx6_asrc_asrpm5;
    s->regs_access[IMX6_ASRC_ASRTFR1 / 4] = imx6_asrc_asrtfr1;
    s->regs_access[IMX6_ASRC_ASR76K / 4] = imx6_asrc_asr76k;
    s->regs_access[IMX6_ASRC_ASR56K / 4] = imx6_asrc_asr56k;

    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRCTR / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRIER / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRPM1 / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRPM2 / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRPM3 / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRPM4 / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRPM5 / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASRTFR1 / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASR76K / 4].addr));
    g_assert(imx6_asrc_is_known(s->regs_access[IMX6_ASRC_ASR56K / 4].addr));

    reg_array = register_init_block32(DEVICE(obj), s->regs_access,
                                      IMX6_ASRC_REG_COUNT, s->regs_info,
                                      s->regs, &imx6_asrc_ops, false,
                                      IMX6_ASRC_MMIO_SIZE);
    sysbus_init_mmio(sbd, &reg_array->mem);
    /* IRQ output is wired at the SoC boundary; interrupt behavior is TBD. */
    sysbus_init_irq(sbd, &s->irq);
}

static void imx6_asrc_finalize(Object *obj)
{
    IMX6ASRCState *s = IMX6_ASRC(obj);

    g_free(s->regs_access);
    g_free(s->regs_info);
}

static const VMStateDescription vmstate_imx6_asrc = {
    .name = TYPE_IMX6_ASRC,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6ASRCState, IMX6_ASRC_REG_COUNT),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_asrc_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_asrc_reset);
    dc->vmsd = &vmstate_imx6_asrc;
    dc->desc = "i.MX6 ASRC (captured initialization register subset)";
}

static const TypeInfo imx6_asrc_info = {
    .name = TYPE_IMX6_ASRC,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6ASRCState),
    .instance_init = imx6_asrc_init,
    .instance_finalize = imx6_asrc_finalize,
    .class_init = imx6_asrc_class_init,
};

static void imx6_asrc_register_types(void)
{
    type_register_static(&imx6_asrc_info);
}

type_init(imx6_asrc_register_types)
