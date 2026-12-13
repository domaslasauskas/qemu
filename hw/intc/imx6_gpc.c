/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/intc/imx6_gpc.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_GPC_CNTR                 0x000
#define IMX6_GPC_IMR1                 0x008
#define IMX6_GPC_IMR2                 0x00c
#define IMX6_GPC_IMR3                 0x010
#define IMX6_GPC_IMR4                 0x014
#define IMX6_GPC_GPU_PGC_CTRL         0x260
#define IMX6_GPC_GPU_PUPSCR           0x264
#define IMX6_GPC_GPU_PDNSCR           0x268
#define IMX6_GPC_GPU_SR               0x26c
#define IMX6_GPC_MMIO_SIZE            0x4000
#define IMX6_GPC_REG_COUNT            (IMX6_GPC_MMIO_SIZE / sizeof(uint32_t))
#define IMX6_GPC_CNTR_GPCIRQM         BIT(21)
#define IMX6_GPC_CNTR_RESERVED_ONE    BIT(20)
#define IMX6_GPC_CNTR_REQ_MASK        (BIT(1) | BIT(0))
#define IMX6_GPC_CNTR_WRITE_MASK      (IMX6_GPC_CNTR_GPCIRQM | \
                                       IMX6_GPC_CNTR_REQ_MASK)
#define IMX6_GPC_GPU_PGC_CTRL_MASK    0x00000001
#define IMX6_GPC_GPU_SEQ_MASK         0x00003f3f
#define IMX6_GPC_GPU_VPU_PUP_REQ      BIT(1)
#define IMX6_GPC_GPU_VPU_PDN_REQ      BIT(0)
#define IMX6_GPC_GPU_SR_PSR           BIT(0)
#define IMX6_GPC_UNIMP_WORDS          (IMX6_GPC_REG_COUNT / 64)

struct IMX6GPCState {
    SysBusDevice parent_obj;

    uint32_t regs[IMX6_GPC_REG_COUNT];
    RegisterInfo *regs_info;
    RegisterAccessInfo *regs_access;
    uint64_t unimp_reads[IMX6_GPC_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_GPC_UNIMP_WORDS];
    bool gpu_domain_powered;
    qemu_irq gpu_power_irq;
};

static void imx6_gpc_set_gpu_powered(IMX6GPCState *s, bool powered)
{
    if (s->gpu_domain_powered == powered) {
        return;
    }

    s->gpu_domain_powered = powered;
    qemu_set_irq(s->gpu_power_irq, powered);
    trace_imx6_gpc_gpu_power_state(powered);
}

static uint64_t imx6_gpc_read_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_gpc_register_read(reg->access->addr, value);
    return value;
}

/* GPC_CNTR bit 20 reads as one, including state loaded from older migration. */
static uint64_t imx6_gpc_cntr_read_post(RegisterInfo *reg, uint64_t value)
{
    value &= IMX6_GPC_CNTR_GPCIRQM | IMX6_GPC_CNTR_RESERVED_ONE;
    value |= IMX6_GPC_CNTR_RESERVED_ONE;
    trace_imx6_gpc_register_read(reg->access->addr, value);
    return value;
}

static void imx6_gpc_write_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_gpc_register_write(reg->access->addr, value);
}

/* GPC_RULE_CNTR_POWER_REQUEST */
static void imx6_gpc_cntr_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6GPCState *s = IMX6_GPC(reg->opaque);
    uint32_t *stored = reg->data;

    trace_imx6_gpc_register_write(reg->access->addr, value);
    if (value & IMX6_GPC_GPU_VPU_PDN_REQ) {
        if (s->regs[IMX6_GPC_GPU_PGC_CTRL / 4] &
            IMX6_GPC_GPU_PGC_CTRL_MASK) {
            s->regs[IMX6_GPC_GPU_SR / 4] |= IMX6_GPC_GPU_SR_PSR;
            imx6_gpc_set_gpu_powered(s, false);
        }
    }
    if (value & IMX6_GPC_GPU_VPU_PUP_REQ) {
        imx6_gpc_set_gpu_powered(s, true);
    }
    *stored &= ~(IMX6_GPC_GPU_VPU_PUP_REQ | IMX6_GPC_GPU_VPU_PDN_REQ);
    *stored &= IMX6_GPC_CNTR_GPCIRQM | IMX6_GPC_CNTR_RESERVED_ONE;
    *stored |= IMX6_GPC_CNTR_RESERVED_ONE;
    trace_imx6_gpc_cntr_complete(value, *stored);
}

static bool imx6_gpc_first_unimp_access(IMX6GPCState *s, hwaddr offset,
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

/* GPC_RULE_UNIMPLEMENTED_READ */
static uint64_t imx6_gpc_unimp_read_post(RegisterInfo *reg, uint64_t value)
{
    IMX6GPCState *s = IMX6_GPC(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_gpc_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size 4\n", TYPE_IMX6_GPC, offset);
        trace_imx6_gpc_unimplemented(offset, false);
    }
    return 0;
}

/* GPC_RULE_UNIMPLEMENTED_WRITE */
static void imx6_gpc_unimp_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6GPCState *s = IMX6_GPC(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_gpc_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size 4 value 0x%" PRIx64 "\n",
                      TYPE_IMX6_GPC, offset, value);
        trace_imx6_gpc_unimplemented(offset, true);
    }
    *(uint32_t *)reg->data = 0;
}

static const MemoryRegionOps imx6_gpc_ops = {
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

/* GPC_RESET */
static void imx6_gpc_reset(DeviceState *dev)
{
    IMX6GPCState *s = IMX6_GPC(dev);

    memset(s->regs, 0, sizeof(s->regs));
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    s->regs[IMX6_GPC_CNTR / sizeof(uint32_t)] =
        IMX6_GPC_CNTR_RESERVED_ONE;
    s->regs[IMX6_GPC_GPU_PUPSCR / 4] = 0x00000f01;
    s->regs[IMX6_GPC_GPU_PDNSCR / 4] = 0x00000101;
    s->regs[IMX6_GPC_GPU_SR / 4] = 0;
    imx6_gpc_set_gpu_powered(s, true);
    trace_imx6_gpc_reset();
}

static const RegisterAccessInfo imx6_gpc_known_regs[] = {
    /* GPC_CNTR_POWER_REQUEST */
    {
        .name = "GPC_CNTR",
        .addr = IMX6_GPC_CNTR,
        .ro = IMX6_GPC_CNTR_RESERVED_ONE,
        .rsvd = ~(uint64_t)(IMX6_GPC_CNTR_WRITE_MASK |
                            IMX6_GPC_CNTR_RESERVED_ONE),
        .reset = IMX6_GPC_CNTR_RESERVED_ONE,
        .post_read = imx6_gpc_cntr_read_post,
        .post_write = imx6_gpc_cntr_post_write,
    },
    /* GPC_IMR1_WRITE */
    {
        .name = "GPC_IMR1",
        .addr = IMX6_GPC_IMR1,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
    /* GPC_IMR2_WRITE */
    {
        .name = "GPC_IMR2",
        .addr = IMX6_GPC_IMR2,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
    /* GPC_IMR3_WRITE */
    {
        .name = "GPC_IMR3",
        .addr = IMX6_GPC_IMR3,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
    /* GPC_IMR4_WRITE */
    {
        .name = "GPC_IMR4",
        .addr = IMX6_GPC_IMR4,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
    /* PGC_GPU_CTRL_WRITE */
    {
        .name = "PGC_GPU_CTRL",
        .addr = IMX6_GPC_GPU_PGC_CTRL,
        .rsvd = ~IMX6_GPC_GPU_PGC_CTRL_MASK,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
    /* PGC_GPU_PUPSCR_WRITE */
    {
        .name = "PGC_GPU_PUPSCR",
        .addr = IMX6_GPC_GPU_PUPSCR,
        .rsvd = ~IMX6_GPC_GPU_SEQ_MASK,
        .reset = 0x00000f01,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
    /* PGC_GPU_PDNSCR_WRITE */
    {
        .name = "PGC_GPU_PDNSCR",
        .addr = IMX6_GPC_GPU_PDNSCR,
        .rsvd = ~IMX6_GPC_GPU_SEQ_MASK,
        .reset = 0x00000101,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
    /* PGC_GPU_SR_POWER_STATUS_W1C */
    {
        .name = "PGC_GPU_SR",
        .addr = IMX6_GPC_GPU_SR,
        .w1c = IMX6_GPC_GPU_SR_PSR,
        .rsvd = ~IMX6_GPC_GPU_SR_PSR,
        .reset = 0,
        .post_read = imx6_gpc_read_post,
        .post_write = imx6_gpc_write_post,
    },
};

static void imx6_gpc_init(Object *obj)
{
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    IMX6GPCState *s = IMX6_GPC(obj);
    RegisterInfoArray *reg_array;
    unsigned int i;

    s->regs_info = g_new0(RegisterInfo, IMX6_GPC_REG_COUNT);
    s->regs_access = g_new0(RegisterAccessInfo, IMX6_GPC_REG_COUNT);
    for (i = 0; i < IMX6_GPC_REG_COUNT; i++) {
        s->regs_access[i] = (RegisterAccessInfo) {
            .name = "UNIMPLEMENTED",
            .addr = i * sizeof(uint32_t),
            .post_read = imx6_gpc_unimp_read_post,
            .post_write = imx6_gpc_unimp_write_post,
        };
    }

    for (i = 0; i < ARRAY_SIZE(imx6_gpc_known_regs); i++) {
        const RegisterAccessInfo *reg = &imx6_gpc_known_regs[i];

        s->regs_access[reg->addr / sizeof(uint32_t)] = *reg;
    }
    reg_array = register_init_block32(DEVICE(obj), s->regs_access,
                                      IMX6_GPC_REG_COUNT, s->regs_info,
                                      s->regs, &imx6_gpc_ops, false,
                                      IMX6_GPC_MMIO_SIZE);
    s->regs_info[IMX6_GPC_CNTR / sizeof(uint32_t)].opaque = s;
    sysbus_init_mmio(sbd, &reg_array->mem);
    qdev_init_gpio_out_named(DEVICE(obj), &s->gpu_power_irq,
                             "gpu-power", 1);
    /* Let reset drive the initial powered state onto the connected output. */
    s->gpu_domain_powered = false;
}

static void imx6_gpc_finalize(Object *obj)
{
    IMX6GPCState *s = IMX6_GPC(obj);

    g_free(s->regs_access);
    g_free(s->regs_info);
}

/* GPC v1 migration predates the GPU power-domain state. */
static int imx6_gpc_post_load(void *opaque, int version_id)
{
    IMX6GPCState *s = opaque;
    uint32_t *cntr = &s->regs[IMX6_GPC_CNTR / sizeof(uint32_t)];

    if (version_id < 2) {
        s->gpu_domain_powered = true;
    }
    *cntr = (*cntr & IMX6_GPC_CNTR_GPCIRQM) |
            IMX6_GPC_CNTR_RESERVED_ONE;
    qemu_set_irq(s->gpu_power_irq, s->gpu_domain_powered);
    return 0;
}

static const VMStateDescription vmstate_imx6_gpc = {
    .name = TYPE_IMX6_GPC,
    .version_id = 2,
    .minimum_version_id = 1,
    .post_load = imx6_gpc_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6GPCState, IMX6_GPC_REG_COUNT),
        VMSTATE_BOOL_V(gpu_domain_powered, IMX6GPCState, 2),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_gpc_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_gpc_reset);
    dc->vmsd = &vmstate_imx6_gpc;
    dc->desc = "i.MX6 GPC v1 (partial)";
}

static const TypeInfo imx6_gpc_info = {
    .name = TYPE_IMX6_GPC,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6GPCState),
    .instance_init = imx6_gpc_init,
    .instance_finalize = imx6_gpc_finalize,
    .class_init = imx6_gpc_class_init,
};

static void imx6_gpc_register_types(void)
{
    type_register_static(&imx6_gpc_info);
}
type_init(imx6_gpc_register_types)
