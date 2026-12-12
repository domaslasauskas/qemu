/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/display/imx6_gpu.h"
#include "hw/core/register.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"
#include "migration/vmstate.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "system/physmem.h"

#define IMX6_GPU_REG_COUNT (IMX6_GPU_CORE_SIZE / sizeof(uint32_t))
#define GPU_REG_CONTROL       0x0000
#define GPU_REG_IDLE          0x0004
#define GPU_REG_CHIP_IDENTITY 0x0018
#define GPU_REG_CHIP_FEATURES 0x001c
#define GPU_REG_CHIP_MODEL    0x0020
#define GPU_REG_CHIP_REV      0x0024
#define GPU_REG_CHIP_MINOR0   0x0034
#define GPU_REG_PRODUCT_ID    0x00a8
#define GPU_REG_FE_COMMAND_CONTROL 0x0658
#define GPU_REG_FE_COMMAND_ADDRESS 0x0654
#define GPU_REG_FE_DMA_ADDRESS    0x0664
#define GPU_FE_CONTROL_ENABLE      (1U << 16)
#define GPU_FE_CONTROL_PREFETCH_MASK 0xffff
#define GPU_FE_MAX_PREFETCH         4096
#define GPU_FE_OP_SHIFT             27
#define GPU_FE_OP_MASK              0x1f
#define GPU_FE_OP_LOAD_STATE        1
#define GPU_FE_OP_END               2
#define GPU_FE_OP_NOP               3
#define GPU_FE_LOAD_STATE_COUNT_SHIFT 16
#define GPU_FE_LOAD_STATE_COUNT_MASK  0x3ff
#define GPU_FE_LOAD_STATE_OFFSET_MASK 0xffff
#define GPU_FE_STATE_BASE            0x1200
#define GPU_FE_STATE_END             0x1320
#define GPU_PROBE_REG_COUNT   11

static const char *const imx6_gpu_probe_names[] = {
    [0] = "CHIP_IDENTITY",
    [1] = "CHIP_FEATURES",
    [2] = "CHIP_MODEL",
    [3] = "CHIP_REV",
    [4] = "CHIP_MINOR_FEATURES0",
    [5] = "CHIP_PRODUCT_ID",
    [6] = "CONTROL",
    [7] = "IDLE",
    [8] = "FE_COMMAND_ADDRESS",
    [9] = "FE_COMMAND_CONTROL",
    [10] = "FE_DMA_ADDRESS",
};

enum {
    GPU_PROBE_CHIP_IDENTITY,
    GPU_PROBE_CHIP_FEATURES,
    GPU_PROBE_CHIP_MODEL,
    GPU_PROBE_CHIP_REV,
    GPU_PROBE_CHIP_MINOR0,
    GPU_PROBE_PRODUCT_ID,
    GPU_PROBE_CONTROL,
    GPU_PROBE_IDLE,
    GPU_PROBE_FE_COMMAND_ADDRESS,
    GPU_PROBE_FE_COMMAND_CONTROL,
    GPU_PROBE_FE_DMA_ADDRESS,
};

static const hwaddr imx6_gpu_probe_offsets[GPU_PROBE_REG_COUNT] = {
    [GPU_PROBE_CHIP_IDENTITY] = GPU_REG_CHIP_IDENTITY,
    [GPU_PROBE_CHIP_FEATURES] = GPU_REG_CHIP_FEATURES,
    [GPU_PROBE_CHIP_MODEL] = GPU_REG_CHIP_MODEL,
    [GPU_PROBE_CHIP_REV] = GPU_REG_CHIP_REV,
    [GPU_PROBE_CHIP_MINOR0] = GPU_REG_CHIP_MINOR0,
    [GPU_PROBE_PRODUCT_ID] = GPU_REG_PRODUCT_ID,
    [GPU_PROBE_CONTROL] = GPU_REG_CONTROL,
    [GPU_PROBE_IDLE] = GPU_REG_IDLE,
    [GPU_PROBE_FE_COMMAND_ADDRESS] = GPU_REG_FE_COMMAND_ADDRESS,
    [GPU_PROBE_FE_COMMAND_CONTROL] = GPU_REG_FE_COMMAND_CONTROL,
    [GPU_PROBE_FE_DMA_ADDRESS] = GPU_REG_FE_DMA_ADDRESS,
};

typedef struct IMX6GPUCore {
    struct IMX6GPUState *parent;
    unsigned int index;
    MemoryRegion iomem;
} IMX6GPUCore;

struct IMX6GPUState {
    SysBusDevice parent_obj;

    IMX6GPUCore core[2];
    uint32_t regs[2][IMX6_GPU_REG_COUNT];
    RegisterInfo probe_regs[2][GPU_PROBE_REG_COUNT];
    RegisterAccessInfo probe_access[2][GPU_PROBE_REG_COUNT];
    qemu_irq irq[2];
};

static int imx6_gpu_probe_reg_index(hwaddr offset);
static void imx6_gpu_run_fe(IMX6GPUCore *core, uint32_t control);

static void imx6_gpu_fe_control_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6GPUCore *core = reg->opaque;

    if (core->index != 1) {
        qemu_log_mask(LOG_UNIMP,
                      "imx6-gpu: GC880 front-end execution is unsupported\n");
        return;
    }

    imx6_gpu_run_fe(core, value);
    core->parent->regs[core->index][GPU_REG_FE_COMMAND_CONTROL / 4] &=
        ~GPU_FE_CONTROL_ENABLE;
}

static bool imx6_gpu_fetch_word(hwaddr address, uint32_t *value)
{
    uint8_t bytes[sizeof(uint32_t)];

    if (address_space_read(&address_space_memory, address,
                           MEMTXATTRS_UNSPECIFIED, bytes, sizeof(bytes)) !=
        MEMTX_OK) {
        return false;
    }
    *value = ldl_le_p(bytes);
    return true;
}

static bool imx6_gpu_load_state(IMX6GPUCore *core, hwaddr offset,
                                uint32_t value)
{
    IMX6GPUState *s = core->parent;
    int probe_reg;

    if ((offset & 3) || offset < GPU_FE_STATE_BASE ||
        offset >= GPU_FE_STATE_END) {
        return false;
    }

    probe_reg = imx6_gpu_probe_reg_index(offset);
    if (probe_reg >= 0) {
        register_write(&s->probe_regs[core->index][probe_reg], value,
                       UINT32_MAX, "imx6-gpu", false);
    } else {
        s->regs[core->index][offset / sizeof(uint32_t)] = value;
    }
    trace_imx6_gpu_register_write(core->index, offset, value);
    return true;
}

static void imx6_gpu_run_fe(IMX6GPUCore *core, uint32_t control)
{
    IMX6GPUState *s = core->parent;
    uint32_t prefetch = control & GPU_FE_CONTROL_PREFETCH_MASK;
    uint32_t words, consumed = 0;
    hwaddr address;

    if (core->index != 1 || !(control & GPU_FE_CONTROL_ENABLE)) {
        return;
    }

    address = s->regs[core->index][GPU_REG_FE_COMMAND_ADDRESS / 4];
    if ((address & 7) || !prefetch || prefetch > GPU_FE_MAX_PREFETCH) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: invalid GC320 command address/prefetch "
                      "(0x%" HWADDR_PRIx ", %u)\n", address, prefetch);
        return;
    }
    words = prefetch * 2;
    trace_imx6_gpu_command_submit(core->index, address, prefetch);

    while (consumed < words) {
        uint32_t header, opcode;
        hwaddr command_address = address + consumed * sizeof(uint32_t);

        if (!imx6_gpu_fetch_word(command_address, &header)) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 command DMA read failed at 0x%"
                          HWADDR_PRIx "\n", command_address);
            return;
        }
        consumed++;
        opcode = (header >> GPU_FE_OP_SHIFT) & GPU_FE_OP_MASK;

        if (opcode == GPU_FE_OP_END) {
            consumed = (consumed + 1) & ~1U;
            s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / 4] =
                address + consumed * sizeof(uint32_t);
            trace_imx6_gpu_command_complete(
                core->index,
                s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / 4]);
            return;
        } else if (opcode == GPU_FE_OP_NOP) {
            /* NOP has no payload. */
        } else if (opcode == GPU_FE_OP_LOAD_STATE) {
            uint32_t count = (header >> GPU_FE_LOAD_STATE_COUNT_SHIFT) &
                             GPU_FE_LOAD_STATE_COUNT_MASK;
            hwaddr state_offset =
                (header & GPU_FE_LOAD_STATE_OFFSET_MASK) * sizeof(uint32_t);
            uint32_t i;

            if (!count) {
                count = GPU_FE_LOAD_STATE_COUNT_MASK + 1;
            }
            if (header & (1U << 26) || state_offset < GPU_FE_STATE_BASE ||
                state_offset + count * sizeof(uint32_t) > GPU_FE_STATE_END) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC320 LOAD_STATE range "
                              "(0x%" HWADDR_PRIx ", %u)\n",
                              state_offset, count);
                return;
            }
            if (count > words - consumed) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: truncated GC320 LOAD_STATE payload\n");
                return;
            }
            for (i = 0; i < count; i++) {
                uint32_t value;
                command_address = address + consumed * sizeof(uint32_t);
                if (!imx6_gpu_fetch_word(command_address, &value)) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 LOAD_STATE DMA read "
                                  "failed at 0x%" HWADDR_PRIx "\n",
                                  command_address);
                    return;
                }
                consumed++;
                imx6_gpu_load_state(core,
                                    state_offset + i * sizeof(uint32_t),
                                    value);
            }
        } else {
            qemu_log_mask(LOG_UNIMP,
                          "imx6-gpu: unsupported GC320 FE opcode %u\n",
                          opcode);
            return;
        }

        if (consumed & 1) {
            if (consumed == words) {
                break;
            }
            consumed++;
        }
    }

    qemu_log_mask(LOG_GUEST_ERROR,
                  "imx6-gpu: GC320 command stream ended without END\n");
}

static uint32_t imx6_gpu_core_model(const IMX6GPUCore *core)
{
    return core->index == 0 ? 0x0880 : 0x0320;
}

static uint32_t imx6_gpu_core_revision(const IMX6GPUCore *core)
{
    /*
     * Common GC revisions supported by the matching i.MX6 vendor driver.
     * The physical XTS7 core revisions have not been read successfully.
     */
    return core->index == 0 ? 0x5106 : 0x5007;
}

static uint64_t imx6_gpu_control_post_read(RegisterInfo *reg, uint64_t value)
{
    return value | 0x00030000;
}

static uint64_t imx6_gpu_idle_post_read(RegisterInfo *reg, uint64_t value)
{
    return 1;
}

static int imx6_gpu_probe_reg_index(hwaddr offset)
{
    unsigned int i;

    for (i = 0; i < GPU_PROBE_REG_COUNT; i++) {
        if (imx6_gpu_probe_offsets[i] == offset) {
            return i;
        }
    }
    return -1;
}

static uint64_t imx6_gpu_read(void *opaque, hwaddr offset, unsigned size)
{
    IMX6GPUCore *core = opaque;
    IMX6GPUState *s = core->parent;
    int probe_reg;
    uint32_t value = 0;

    if (size != 4 || offset >= IMX6_GPU_CORE_SIZE || (offset & 3)) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: invalid read (size %u, offset 0x%" HWADDR_PRIx
                      ")\n", size, offset);
        return 0;
    }

    probe_reg = imx6_gpu_probe_reg_index(offset);
    if (probe_reg >= 0) {
        value = register_read(&s->probe_regs[core->index][probe_reg],
                              UINT32_MAX, "imx6-gpu", false);
    } else {
        value = s->regs[core->index][offset / 4];
    }

    trace_imx6_gpu_register_read(core->index, offset, value);
    return value;
}

static void imx6_gpu_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    IMX6GPUCore *core = opaque;
    IMX6GPUState *s = core->parent;
    int probe_reg;

    if (size != 4 || offset >= IMX6_GPU_CORE_SIZE || (offset & 3)) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: invalid write (size %u, offset 0x%"
                      HWADDR_PRIx ", value 0x%" PRIx64 ")\n",
                      size, offset, value);
        return;
    }

    probe_reg = imx6_gpu_probe_reg_index(offset);
    if (probe_reg >= 0) {
        register_write(&s->probe_regs[core->index][probe_reg], value,
                       UINT32_MAX, "imx6-gpu", false);
    } else {
        /* State registers outside the FE subset remain retained. */
        s->regs[core->index][offset / 4] = value;
    }
    trace_imx6_gpu_register_write(core->index, offset, value);
}

static const MemoryRegionOps imx6_gpu_ops = {
    .read = imx6_gpu_read,
    .write = imx6_gpu_write,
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

static void imx6_gpu_reset(DeviceState *dev)
{
    IMX6GPUState *s = IMX6_GPU(dev);
    unsigned int core, i;

    memset(s->regs, 0, sizeof(s->regs));
    for (core = 0; core < ARRAY_SIZE(s->core); core++) {
        for (i = 0; i < GPU_PROBE_REG_COUNT; i++) {
            register_reset(&s->probe_regs[core][i]);
        }
    }
    trace_imx6_gpu_reset();
}

static void imx6_gpu_init(Object *obj)
{
    IMX6GPUState *s = IMX6_GPU(obj);
    unsigned int i;
    unsigned int j;

    for (i = 0; i < ARRAY_SIZE(s->core); i++) {
        s->core[i].parent = s;
        s->core[i].index = i;
        for (j = 0; j < GPU_PROBE_REG_COUNT; j++) {
            RegisterInfo *reg = &s->probe_regs[i][j];
            RegisterAccessInfo *access = &s->probe_access[i][j];

            access->name = imx6_gpu_probe_names[j];
            access->addr = imx6_gpu_probe_offsets[j];
            access->ro = UINT32_MAX;
            switch (j) {
            case GPU_PROBE_CHIP_MODEL:
                access->reset = imx6_gpu_core_model(&s->core[i]);
                break;
            case GPU_PROBE_CHIP_REV:
                access->reset = imx6_gpu_core_revision(&s->core[i]);
                break;
            case GPU_PROBE_CONTROL:
                access->ro = 0x00030000;
                access->post_read = imx6_gpu_control_post_read;
                break;
            case GPU_PROBE_IDLE:
                access->post_read = imx6_gpu_idle_post_read;
                break;
            case GPU_PROBE_FE_COMMAND_ADDRESS:
                access->ro = 0;
                break;
            case GPU_PROBE_FE_COMMAND_CONTROL:
                access->ro = 0;
                access->post_write = imx6_gpu_fe_control_post_write;
                reg->opaque = &s->core[i];
                break;
            case GPU_PROBE_FE_DMA_ADDRESS:
                access->ro = UINT32_MAX;
                break;
            default:
                access->reset = 0;
                break;
            }
            reg->data = &s->regs[i][access->addr / sizeof(uint32_t)];
            reg->data_size = sizeof(uint32_t);
            reg->access = access;
            *(uint32_t *)reg->data = access->reset;
        }
    }

    for (i = 0; i < ARRAY_SIZE(s->core); i++) {
        IMX6GPUCore *core = &s->core[i];

        memory_region_init_io(&core->iomem, obj, &imx6_gpu_ops, core,
                              i ? "imx6-gpu-2d" : "imx6-gpu-3d",
                              IMX6_GPU_CORE_SIZE);
        sysbus_init_mmio(SYS_BUS_DEVICE(s), &core->iomem);
    }
    sysbus_init_irq(SYS_BUS_DEVICE(s), &s->irq[0]);
    sysbus_init_irq(SYS_BUS_DEVICE(s), &s->irq[1]);
}

static const VMStateDescription vmstate_imx6_gpu = {
    .name = TYPE_IMX6_GPU,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_2DARRAY(regs, IMX6GPUState, 2, IMX6_GPU_REG_COUNT),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_gpu_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_gpu_reset);
    dc->vmsd = &vmstate_imx6_gpu;
    dc->desc = "i.MX6 Vivante GC880/GC320 probe interface";
}

static const TypeInfo imx6_gpu_type_info = {
    .name = TYPE_IMX6_GPU,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6GPUState),
    .instance_init = imx6_gpu_init,
    .class_init = imx6_gpu_class_init,
};

static void imx6_gpu_register_types(void)
{
    type_register_static(&imx6_gpu_type_info);
}

type_init(imx6_gpu_register_types)
