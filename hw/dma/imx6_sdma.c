/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/dma/imx6_sdma.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_SDMA_MMIO_SIZE       0x4000
#define IMX6_SDMA_REG_COUNT       (IMX6_SDMA_MMIO_SIZE / sizeof(uint32_t))
#define IMX6_SDMA_UNIMP_WORDS     (IMX6_SDMA_REG_COUNT / 64)

#define IMX6_SDMA_H_C0PTR         0x000
#define IMX6_SDMA_H_INTR          0x004
#define IMX6_SDMA_H_STATSTOP      0x008
#define IMX6_SDMA_H_START         0x00c
#define IMX6_SDMA_H_EVTOVR        0x010
#define IMX6_SDMA_H_DSPOVR        0x014
#define IMX6_SDMA_H_HOSTOVR       0x018
#define IMX6_SDMA_H_INTRMSK       0x02c
#define IMX6_SDMA_H_CONFIG        0x038
#define IMX6_SDMA_CHN0ADDR        0x05c
#define IMX6_SDMA_CHNPRI_0        0x100
#define IMX6_SDMA_CHNPRI_COUNT    32
#define IMX6_SDMA_CHNENBL0        0x200
#define IMX6_SDMA_EVENT_COUNT     48
#define IMX6_SDMA_H_CONFIG_MASK   0x00001813
#define IMX6_SDMA_CHNPRI_MASK     0x00000007

struct IMX6SDMAState {
    SysBusDevice parent_obj;

    RegisterInfo *regs_info;
    RegisterAccessInfo *regs_access;
    uint32_t regs[IMX6_SDMA_REG_COUNT];
    uint64_t unimp_reads[IMX6_SDMA_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_SDMA_UNIMP_WORDS];
    uint32_t channel_running;
    qemu_irq irq;
};

static bool imx6_sdma_is_known(hwaddr offset)
{
    if (offset >= IMX6_SDMA_CHNPRI_0 &&
        offset < IMX6_SDMA_CHNPRI_0 + IMX6_SDMA_CHNPRI_COUNT * 4) {
        return true;
    }
    if (offset >= IMX6_SDMA_CHNENBL0 &&
        offset < IMX6_SDMA_CHNENBL0 + IMX6_SDMA_EVENT_COUNT * 4) {
        return true;
    }

    switch (offset) {
    case IMX6_SDMA_H_C0PTR:
    case IMX6_SDMA_H_INTR:
    case IMX6_SDMA_H_STATSTOP:
    case IMX6_SDMA_H_START:
    case IMX6_SDMA_H_EVTOVR:
    case IMX6_SDMA_H_DSPOVR:
    case IMX6_SDMA_H_HOSTOVR:
    case IMX6_SDMA_H_INTRMSK:
    case IMX6_SDMA_H_CONFIG:
    case IMX6_SDMA_CHN0ADDR:
        return true;
    default:
        return false;
    }
}

static bool imx6_sdma_first_unimp_access(IMX6SDMAState *s, hwaddr offset,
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

static uint64_t imx6_sdma_register_read_post(RegisterInfo *reg,
                                             uint64_t value)
{
    trace_imx6_sdma_register_read(reg->access->addr, value);
    return value;
}

static void imx6_sdma_register_write_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_sdma_register_write(reg->access->addr, value);
}

static void imx6_sdma_command_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);

    /* The register accepts the command, but no channel engine is modeled. */
    s->regs[reg->access->addr / sizeof(uint32_t)] = 0;
    trace_imx6_sdma_register_write(reg->access->addr, value);
}

static uint64_t imx6_sdma_status_read_post(RegisterInfo *reg,
                                           uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);

    /* No channel execution is modeled, so no channel reports running. */
    value = s->channel_running;
    return imx6_sdma_register_read_post(reg, value);
}

static uint64_t imx6_sdma_unimplemented_read_post(RegisterInfo *reg,
                                                  uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_sdma_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size 4\n", TYPE_IMX6_SDMA, offset);
        trace_imx6_sdma_unimplemented(offset, false);
    }
    return 0;
}

static uint64_t imx6_sdma_unimplemented_write_pre(RegisterInfo *reg,
                                                  uint64_t value)
{
    IMX6SDMAState *s = IMX6_SDMA(reg->opaque);
    hwaddr offset = reg->access->addr;

    if (imx6_sdma_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size 4 value 0x%" PRIx64 "\n",
                      TYPE_IMX6_SDMA, offset, value);
        trace_imx6_sdma_unimplemented(offset, true);
    }
    return 0;
}

static bool imx6_sdma_valid_access(void *opaque, hwaddr offset,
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
                  TYPE_IMX6_SDMA, is_write ? "write" : "read", offset, size);
    trace_imx6_sdma_invalid_access(offset, size, is_write);
    return false;
}

static const MemoryRegionOps imx6_sdma_ops = {
    .read = register_read_memory,
    .write = register_write_memory,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .accepts = imx6_sdma_valid_access,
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

static const RegisterAccessInfo imx6_sdma_default = {
    .name = "UNIMPLEMENTED",
    .pre_write = imx6_sdma_unimplemented_write_pre,
    .post_read = imx6_sdma_unimplemented_read_post,
};

static const RegisterAccessInfo imx6_sdma_rw = {
    .name = "SDMA_REGISTER",
    .post_read = imx6_sdma_register_read_post,
    .post_write = imx6_sdma_register_write_post,
};

static const RegisterAccessInfo imx6_sdma_h_intr = {
    .name = "H_INTR",
    .w1c = UINT32_MAX,
    .post_read = imx6_sdma_register_read_post,
    .post_write = imx6_sdma_register_write_post,
};

static const RegisterAccessInfo imx6_sdma_command = {
    .name = "SDMA_COMMAND",
    .post_read = imx6_sdma_status_read_post,
    .post_write = imx6_sdma_command_write_post,
};

static void imx6_sdma_set_access(IMX6SDMAState *s, hwaddr offset,
                                 const RegisterAccessInfo *access)
{
    s->regs_access[offset / sizeof(uint32_t)] = *access;
    s->regs_access[offset / sizeof(uint32_t)].addr = offset;
}

static void imx6_sdma_reset(DeviceState *dev)
{
    IMX6SDMAState *s = IMX6_SDMA(dev);

    memset(s->regs, 0, sizeof(s->regs));
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    s->channel_running = 0;
    trace_imx6_sdma_reset();
}

static void imx6_sdma_init(Object *obj)
{
    IMX6SDMAState *s = IMX6_SDMA(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    RegisterInfoArray *reg_array;
    unsigned int i;

    s->regs_info = g_new0(RegisterInfo, IMX6_SDMA_REG_COUNT);
    s->regs_access = g_new0(RegisterAccessInfo, IMX6_SDMA_REG_COUNT);
    for (i = 0; i < IMX6_SDMA_REG_COUNT; i++) {
        s->regs_access[i] = imx6_sdma_default;
        s->regs_access[i].addr = i * sizeof(uint32_t);
    }

    imx6_sdma_set_access(s, IMX6_SDMA_H_C0PTR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_INTR, &imx6_sdma_h_intr);
    imx6_sdma_set_access(s, IMX6_SDMA_H_STATSTOP, &imx6_sdma_command);
    imx6_sdma_set_access(s, IMX6_SDMA_H_START, &imx6_sdma_command);
    imx6_sdma_set_access(s, IMX6_SDMA_H_EVTOVR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_DSPOVR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_HOSTOVR, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_INTRMSK, &imx6_sdma_rw);
    imx6_sdma_set_access(s, IMX6_SDMA_H_CONFIG, &imx6_sdma_rw);
    s->regs_access[IMX6_SDMA_H_CONFIG / 4].rsvd = ~((uint64_t)IMX6_SDMA_H_CONFIG_MASK);
    imx6_sdma_set_access(s, IMX6_SDMA_CHN0ADDR, &imx6_sdma_rw);

    for (i = 0; i < IMX6_SDMA_CHNPRI_COUNT; i++) {
        hwaddr offset = IMX6_SDMA_CHNPRI_0 + i * 4;

        imx6_sdma_set_access(s, offset, &imx6_sdma_rw);
        s->regs_access[offset / 4].rsvd = ~((uint64_t)IMX6_SDMA_CHNPRI_MASK);
    }
    for (i = 0; i < IMX6_SDMA_EVENT_COUNT; i++) {
        imx6_sdma_set_access(s, IMX6_SDMA_CHNENBL0 + i * 4,
                             &imx6_sdma_rw);
    }

    for (i = 0; i < IMX6_SDMA_REG_COUNT; i++) {
        g_assert(imx6_sdma_is_known(s->regs_access[i].addr) ==
                 (s->regs_access[i].name != imx6_sdma_default.name));
    }

    reg_array = register_init_block32(DEVICE(obj), s->regs_access,
                                      IMX6_SDMA_REG_COUNT, s->regs_info,
                                      s->regs, &imx6_sdma_ops, false,
                                      IMX6_SDMA_MMIO_SIZE);
    sysbus_init_mmio(sbd, &reg_array->mem);
    /* SPI 2 is routed by the shared i.MX6 GIC; this subset never asserts it. */
    sysbus_init_irq(sbd, &s->irq);
}

static void imx6_sdma_finalize(Object *obj)
{
    IMX6SDMAState *s = IMX6_SDMA(obj);

    g_free(s->regs_access);
    g_free(s->regs_info);
}

static const VMStateDescription vmstate_imx6_sdma = {
    .name = TYPE_IMX6_SDMA,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(regs, IMX6SDMAState, IMX6_SDMA_REG_COUNT),
        VMSTATE_UINT32(channel_running, IMX6SDMAState),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_sdma_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_sdma_reset);
    dc->vmsd = &vmstate_imx6_sdma;
    dc->desc = "i.MX6 SDMA (captured Linux init/control register subset)";
}

static const TypeInfo imx6_sdma_info = {
    .name = TYPE_IMX6_SDMA,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6SDMAState),
    .instance_init = imx6_sdma_init,
    .instance_finalize = imx6_sdma_finalize,
    .class_init = imx6_sdma_class_init,
};

static void imx6_sdma_register_types(void)
{
    type_register_static(&imx6_sdma_info);
}

type_init(imx6_sdma_register_types)
