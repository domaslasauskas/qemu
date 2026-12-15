/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/display/imx6_gpu.h"
#include "hw/core/register.h"
#include "hw/core/irq.h"
#include "hw/core/clock.h"
#include "hw/core/qdev-clock.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "trace.h"
#include "migration/vmstate.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "system/physmem.h"

#define IMX6_GPU_REG_COUNT (IMX6_GPU_CORE_SIZE / sizeof(uint32_t))
#define GPU_REG_CONTROL       0x0000
#define GPU_REG_IDLE          0x0004
#define GPU_REG_IRQ_ACKNOWLEDGE 0x0010
#define GPU_REG_IRQ_ENABLE    0x0014
#define GPU_REG_CHIP_IDENTITY 0x0018
#define GPU_REG_CHIP_FEATURES 0x001c
#define GPU_REG_CHIP_MODEL    0x0020
#define GPU_REG_CHIP_REV      0x0024
#define GPU_REG_CHIP_MINOR0   0x0034
#define GPU_CHIP_MINOR_2DPE20 (1U << 7)
#define GPU_REG_PRODUCT_ID    0x00a8
#define GPU_REG_FE_COMMAND_CONTROL 0x0658
#define GPU_REG_FE_COMMAND_ADDRESS 0x0654
#define GPU_REG_FE_DMA_ADDRESS    0x0664
#define GPU_FE_CONTROL_ENABLE      (1U << 16)
#define GPU_FE_CONTROL_PREFETCH_MASK 0xffff
#define GPU_FE_MAX_PREFETCH         4096
#define GPU_FE_POLL_INTERVAL_NS     1000000
#define GPU_FE_OP_SHIFT             27
#define GPU_FE_OP_MASK              0x1f
#define GPU_FE_OP_LOAD_STATE        1
#define GPU_FE_OP_END               2
#define GPU_FE_OP_NOP               3
#define GPU_FE_OP_DRAW_2D             4
#define GPU_FE_OP_WAIT              7
#define GPU_FE_OP_LINK              8
#define GPU_FE_OP_STALL             9
#define GPU_FE_LOAD_STATE_COUNT_SHIFT 16
#define GPU_FE_LOAD_STATE_COUNT_MASK  0x3ff
#define GPU_FE_LOAD_STATE_OFFSET_MASK 0xffff
#define GPU_FE_STATE_BASE            0x1200
#define GPU_FE_STATE_END             0x1320
#define GPU_FE_EVENT_STATE_OFFSET    0x3804
#define GPU_FE_EVENT_ID_MASK         0x1f
#define GPU_FE_EVENT_DEST_COMMAND    (1U << 5)
#define GPU_FE_EVENT_DEST_PIXEL      (1U << 6)
#define GPU_FE_EVENT_DELAY_STATE_BASE 0x0400
#define GPU_FE_EVENT_DELAY_STATE_COUNT 5
#define GPU_FE_3D_MMU_SAFE_ADDRESS   0x0180
#define GPU_FE_3D_MMU_CONFIGURATION 0x0184
#define GPU_FE_3D_SEMAPHORE_TOKEN    0x3808
#define GPU_FE_3D_STARTUP_STATE      0x1650
#define GPU_MMU_MTLB_SHIFT           22
#define GPU_MMU_STLB_SHIFT           12
#define GPU_MMU_PAGE_MASK            0xfffff000
#define GPU_MMU_ENTRY_PRESENT        (1U << 0)
#define GPU_MMU_MTLB_64K             (1U << 2)
#define GPU_MMU_STLB_64K_MASK        0xffffff00
#define GPU_MMU_PAGE_64K_MASK        0xffff0000
#define GPU_FE_3D_SYNC_FE_TO_PE      ((7U << 8) | 1U)
#define GPU_FE_3D_STALL_FE_TO_PE_TOKEN ((7U << 8) | 5U)
#define GPU_FE_3D_STALL_FE_TO_PE     (GPU_FE_OP_STALL << 27)
#define GPU_FE_DRAW2D_COUNT_SHIFT    8
#define GPU_FE_DRAW2D_COUNT_MASK     0xff
#define GPU_FE_DRAW2D_DATA_COUNT_SHIFT 16
#define GPU_FE_DRAW2D_DATA_COUNT_MASK 0x7ff
#define GPU_2D_DEST_ADDRESS          0x1228
#define GPU_2D_DEST_STRIDE           0x122c
#define GPU_2D_DEST_CONFIG           0x1234
#define GPU_2D_PATTERN_CONFIG        0x123c
#define GPU_2D_PATTERN_FG_COLOR      0x1254
#define GPU_2D_SRC_ADDRESS           0x1200
#define GPU_2D_SRC_STRIDE            0x1204
#define GPU_2D_SRC_ROTATION_CONFIG   0x1208
#define GPU_2D_SRC_CONFIG            0x120c
#define GPU_2D_SRC_ORIGIN            0x1210
#define GPU_2D_SRC_COLOR_BG          0x1218
#define GPU_2D_DEST_COLOR_KEY        0x12c4
#define GPU_2D_PE_TRANSPARENCY       0x12d4
#define GPU_2D_SRC_COLOR_KEY_HIGH    0x12dc
#define GPU_2D_DEST_COLOR_KEY_HIGH   0x12e0
#define GPU_2D_DEST_ROTATION_CONFIG  0x1230
#define GPU_2D_ROP                   0x125c
#define GPU_2D_CLIP_TOP_LEFT         0x1260
#define GPU_2D_CLIP_BOTTOM_RIGHT     0x1264
#define GPU_2D_CLEAR_BYTE_MASK       0x1268
#define GPU_2D_CONFIG                0x126c
#define GPU_2D_CLEAR_PIXEL_LOW       0x1270
#define GPU_2D_CLEAR_PIXEL_HIGH      0x1274
#define GPU_2D_ALPHA_CONTROL         0x127c
#define GPU_2D_FORMAT_MASK           0x1f
#define GPU_2D_SRC_FORMAT_MASK       0x0f
#define GPU_2D_PE_SRC_TRANSPARENCY_MASK 0x3
#define GPU_2D_PE_SRC_TRANSPARENCY_KEY  0x2
#define GPU_2D_PE_DEST_TRANSPARENCY_MASK (0x3 << 8)
#define GPU_2D_PE_DEST_TRANSPARENCY_KEY  (0x2 << 8)
#define GPU_2D_FORMAT_A4R4G4B4       1
#define GPU_2D_FORMAT_A1R5G5B5       3
#define GPU_2D_FORMAT_R5G6B5         4
#define GPU_2D_FORMAT_X8R8G8B8       5
#define GPU_2D_FORMAT_A8R8G8B8       6
#define GPU_2D_FORMAT_YUY2            7
#define GPU_2D_FORMAT_UYVY            8
#define GPU_2D_COMMAND_SHIFT         12
#define GPU_2D_COMMAND_MASK          0xf
#define GPU_2D_CLEAR_COMMAND         0
#define GPU_2D_LINE_COMMAND          1
#define GPU_2D_BIT_BLT_COMMAND       2
#define GPU_2D_ROP2_PATTERN_COPY     0x0c
#define GPU_2D_ROP2_SOURCE_COPY      ((1U << 20) | 0x0c)
#define GPU_2D_MAX_RECTS             255
#define GPU_2D_MAX_PIXELS            65536
#define GPU_2D_WRITE_BUFFER_SIZE     4096
#define GPU_PROBE_REG_COUNT   13

typedef struct IMX6GPURect {
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
} IMX6GPURect;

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
    [11] = "IRQ_ACKNOWLEDGE",
    [12] = "IRQ_ENABLE",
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
    GPU_PROBE_IRQ_ACKNOWLEDGE,
    GPU_PROBE_IRQ_ENABLE,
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
    [GPU_PROBE_IRQ_ACKNOWLEDGE] = GPU_REG_IRQ_ACKNOWLEDGE,
    [GPU_PROBE_IRQ_ENABLE] = GPU_REG_IRQ_ENABLE,
};

typedef struct IMX6GPUCore {
    struct IMX6GPUState *parent;
    unsigned int index;
    MemoryRegion iomem;
    Clock *core_clock;
} IMX6GPUCore;

struct IMX6GPUState {
    SysBusDevice parent_obj;

    IMX6GPUCore core[2];
    uint32_t regs[2][IMX6_GPU_REG_COUNT];
    uint8_t fe_wait_parked[2];
    QEMUTimer *fe_poll_timer[2];
    bool domain_powered;
    RegisterInfo probe_regs[2][GPU_PROBE_REG_COUNT];
    RegisterAccessInfo probe_access[2][GPU_PROBE_REG_COUNT];
    qemu_irq irq[2];
};

static int imx6_gpu_probe_reg_index(hwaddr offset);
static void imx6_gpu_run_fe(IMX6GPUCore *core, uint32_t control);
static void imx6_gpu_update_irq(IMX6GPUCore *core);
static bool imx6_gpu_fetch_word(hwaddr address, uint32_t *value);
static bool imx6_gpu_gc880_fetch_word(IMX6GPUCore *core, hwaddr address,
                                      uint32_t *value);

static void imx6_gpu_fe_poll(void *opaque);

static void imx6_gpu_schedule_fe_poll(IMX6GPUCore *core)
{
    timer_mod(core->parent->fe_poll_timer[core->index],
              qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
              GPU_FE_POLL_INTERVAL_NS);
}

static void imx6_gpu_update_irq(IMX6GPUCore *core)
{
    IMX6GPUState *s = core->parent;
    uint32_t status = s->regs[core->index]
                           [GPU_REG_IRQ_ACKNOWLEDGE / sizeof(uint32_t)];
    uint32_t enable = s->regs[core->index]
                           [GPU_REG_IRQ_ENABLE / sizeof(uint32_t)];
    bool level = (status & enable) != 0;

    trace_imx6_gpu_irq(core->index, status, enable, level);
    qemu_set_irq(s->irq[core->index], level);
}

static uint64_t imx6_gpu_irq_acknowledge_post_read(RegisterInfo *reg,
                                                  uint64_t value)
{
    IMX6GPUCore *core = reg->opaque;

    imx6_gpu_update_irq(core);
    return value;
}

static void imx6_gpu_irq_enable_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6GPUCore *core = reg->opaque;

    imx6_gpu_update_irq(core);
}

static void imx6_gpu_power_in(void *opaque, int n, int level)
{
    IMX6GPUState *s = opaque;
    unsigned int i;

    (void)n;
    s->domain_powered = level;
    trace_imx6_gpu_power_state(level);
    if (level) {
        for (i = 0; i < ARRAY_SIZE(s->core); i++) {
            if (s->fe_wait_parked[i]) {
                imx6_gpu_schedule_fe_poll(&s->core[i]);
            }
        }
    }
}

static bool imx6_gpu_event(IMX6GPUCore *core, uint32_t value)
{
    IMX6GPUState *s = core->parent;
    uint32_t destination = value & (GPU_FE_EVENT_DEST_COMMAND |
                                    GPU_FE_EVENT_DEST_PIXEL);
    uint32_t event = value & GPU_FE_EVENT_ID_MASK;

    if (value & ~(GPU_FE_EVENT_ID_MASK | GPU_FE_EVENT_DEST_COMMAND |
                  GPU_FE_EVENT_DEST_PIXEL) ||
        (destination != GPU_FE_EVENT_DEST_COMMAND &&
         destination != GPU_FE_EVENT_DEST_PIXEL)) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported EVENT value 0x%08x\n", value);
        return false;
    }

    s->regs[core->index][GPU_REG_IRQ_ACKNOWLEDGE / sizeof(uint32_t)] |=
        1U << event;
    trace_imx6_gpu_event(core->index, event, destination);
    imx6_gpu_update_irq(core);
    return true;
}

static void imx6_gpu_fe_control_post_write(RegisterInfo *reg, uint64_t value)
{
    IMX6GPUCore *core = reg->opaque;

    timer_del(core->parent->fe_poll_timer[core->index]);

    if (!core->parent->domain_powered) {
        trace_imx6_gpu_power_block(core->index);
        core->parent->regs[core->index]
            [GPU_REG_FE_COMMAND_CONTROL / 4] &= ~GPU_FE_CONTROL_ENABLE;
        return;
    }
    if (!clock_get_hz(core->core_clock)) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC%u command submission while core clock is gated\n",
                      core->index ? 320 : 880);
        core->parent->regs[core->index]
            [GPU_REG_FE_COMMAND_CONTROL / 4] &= ~GPU_FE_CONTROL_ENABLE;
        return;
    }
    core->parent->fe_wait_parked[core->index] = false;
    imx6_gpu_run_fe(core, value);
    core->parent->regs[core->index][GPU_REG_FE_COMMAND_CONTROL / 4] &=
        ~GPU_FE_CONTROL_ENABLE;
    if (core->parent->fe_wait_parked[core->index]) {
        imx6_gpu_schedule_fe_poll(core);
    }
}

/*
 * The Vivante driver appends work to its queue by replacing the WAIT at the
 * parked WAIT/LINK loop with a LINK.  That update is a guest RAM write, not an
 * MMIO doorbell, so re-fetch the parked link as a running FE would.
 */
static void imx6_gpu_fe_poll(void *opaque)
{
    IMX6GPUCore *core = opaque;
    IMX6GPUState *s = core->parent;
    unsigned int i = core->index;
    uint32_t header, opcode;
    hwaddr address = s->regs[i][GPU_REG_FE_DMA_ADDRESS / 4];

    if (!s->fe_wait_parked[i]) {
        return;
    }
    if (!s->domain_powered || !clock_get_hz(core->core_clock)) {
        imx6_gpu_schedule_fe_poll(core);
        return;
    }

    if (!(i == 0 ? imx6_gpu_gc880_fetch_word(core, address, &header) :
          imx6_gpu_fetch_word(address, &header))) {
        imx6_gpu_schedule_fe_poll(core);
        return;
    }
    opcode = (header >> GPU_FE_OP_SHIFT) & GPU_FE_OP_MASK;
    if (opcode == GPU_FE_OP_WAIT) {
        imx6_gpu_schedule_fe_poll(core);
        return;
    }

    s->fe_wait_parked[i] = false;
    s->regs[i][GPU_REG_FE_COMMAND_ADDRESS / 4] = address;
    imx6_gpu_run_fe(core,
                    GPU_FE_CONTROL_ENABLE |
                    (s->regs[i][GPU_REG_FE_COMMAND_CONTROL / 4] &
                     GPU_FE_CONTROL_PREFETCH_MASK));
    if (s->fe_wait_parked[i]) {
        imx6_gpu_schedule_fe_poll(core);
    }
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

static bool imx6_gpu_gc880_translate(IMX6GPUCore *core, uint32_t address,
                                     hwaddr *physical)
{
    uint32_t *regs = core->parent->regs[core->index];
    uint32_t mtlb = regs[GPU_FE_3D_MMU_CONFIGURATION / 4];
    uint32_t mtlb_index = address >> GPU_MMU_MTLB_SHIFT;
    uint32_t stlb_index, page_mask;
    uint32_t mtlb_entry, stlb_entry;
    hwaddr stlb;

    if (!mtlb) {
        *physical = address;
        return true;
    }

    if (!imx6_gpu_fetch_word((hwaddr)mtlb + mtlb_index * sizeof(uint32_t),
                             &mtlb_entry) ||
        !(mtlb_entry & GPU_MMU_ENTRY_PRESENT)) {
        return false;
    }

    if (mtlb_entry & GPU_MMU_MTLB_64K) {
        stlb_index = (address >> 16) & 0x3f;
        page_mask = GPU_MMU_PAGE_64K_MASK;
        stlb = mtlb_entry & GPU_MMU_STLB_64K_MASK;
    } else {
        stlb_index = (address >> GPU_MMU_STLB_SHIFT) & 0x3ff;
        page_mask = GPU_MMU_PAGE_MASK;
        stlb = mtlb_entry & GPU_MMU_PAGE_MASK;
    }
    if (!imx6_gpu_fetch_word(stlb + stlb_index * sizeof(uint32_t),
                             &stlb_entry) ||
        !(stlb_entry & GPU_MMU_ENTRY_PRESENT)) {
        return false;
    }

    *physical = (stlb_entry & page_mask) | (address & ~page_mask);
    return true;
}

static bool imx6_gpu_gc880_fetch_word(IMX6GPUCore *core, hwaddr address,
                                      uint32_t *value)
{
    hwaddr physical;

    if (address > UINT32_MAX ||
        !imx6_gpu_gc880_translate(core, address, &physical)) {
        return false;
    }
    return imx6_gpu_fetch_word(physical, value);
}

static bool imx6_gpu_gc880_load_state(IMX6GPUCore *core, hwaddr offset,
                                      uint32_t value)
{
    IMX6GPUState *s = core->parent;

    switch (offset) {
    case GPU_FE_EVENT_STATE_OFFSET:
        return imx6_gpu_event(core, value);
    case GPU_FE_3D_MMU_SAFE_ADDRESS:
        if (value & 0x3f) {
            return false;
        }
        break;
    case GPU_FE_3D_MMU_CONFIGURATION:
        if (value & 0xfff) {
            return false;
        }
        break;
    case GPU_FE_3D_SEMAPHORE_TOKEN:
        if (value != GPU_FE_3D_SYNC_FE_TO_PE) {
            return false;
        }
        break;
    case GPU_FE_3D_STARTUP_STATE:
        if (value != 1) {
            return false;
        }
        break;
    default:
        if (offset < GPU_FE_EVENT_DELAY_STATE_BASE ||
            offset >= GPU_FE_EVENT_DELAY_STATE_BASE +
                     GPU_FE_EVENT_DELAY_STATE_COUNT * sizeof(uint32_t) ||
            value != 0) {
            return false;
        }
        break;
    }

    s->regs[core->index][offset / sizeof(uint32_t)] = value;
    trace_imx6_gpu_register_write(core->index, offset, value);
    return true;
}

static void imx6_gpu_run_gc880_fe(IMX6GPUCore *core, uint32_t control)
{
    IMX6GPUState *s = core->parent;
    uint32_t prefetch = control & GPU_FE_CONTROL_PREFETCH_MASK;
    uint32_t words, consumed = 0, total_prefetch = prefetch;
    hwaddr wait_address = 0;
    bool wait_pending = false;
    hwaddr address;
    uint64_t stream_end;

    address = s->regs[core->index][GPU_REG_FE_COMMAND_ADDRESS / 4];
    if ((address & 7) || !prefetch || prefetch > GPU_FE_MAX_PREFETCH) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: invalid GC880 command address/prefetch "
                      "(0x%" HWADDR_PRIx ", %u)\n", address, prefetch);
        return;
    }

    words = prefetch * 2;
    stream_end = (uint64_t)address + (uint64_t)words * sizeof(uint32_t);
    if (stream_end > UINT32_MAX) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC880 command buffer wraps 32-bit address "
                      "space\n");
        return;
    }
    trace_imx6_gpu_command_submit(core->index, address, prefetch);

    while (consumed < words) {
        uint32_t header, opcode;
        hwaddr command_address = address + consumed * sizeof(uint32_t);

        if (!imx6_gpu_gc880_fetch_word(core, command_address, &header)) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC880 command DMA read failed at 0x%"
                          HWADDR_PRIx "\n", command_address);
            return;
        }
        consumed++;
        opcode = (header >> GPU_FE_OP_SHIFT) & GPU_FE_OP_MASK;
        trace_imx6_gpu_command_fetch(core->index, command_address, header,
                                     opcode);

        if (wait_pending && opcode != GPU_FE_OP_LINK) {
            wait_pending = false;
        }

        if (opcode == GPU_FE_OP_END) {
            uint64_t completion;

            if (header & 0x1ff) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC880 END events are unsupported\n");
                return;
            }
            consumed = (consumed + 1) & ~1U;
            completion = (uint64_t)address +
                         (uint64_t)consumed * sizeof(uint32_t);
            if (completion > UINT32_MAX) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC880 completion address wraps "
                              "32-bit address space\n");
                return;
            }
            s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / 4] =
                completion;
            trace_imx6_gpu_command_complete(
                core->index,
                s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / 4]);
            return;
        } else if (opcode == GPU_FE_OP_NOP) {
            if (header & 0x07ffffff) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC880 NOP header\n");
                return;
            }
        } else if (opcode == GPU_FE_OP_WAIT) {
            if (header & 0x07ff0000) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC880 WAIT header\n");
                return;
            }
            wait_address = command_address;
            wait_pending = true;
        } else if (opcode == GPU_FE_OP_LOAD_STATE) {
            uint32_t count = (header >> GPU_FE_LOAD_STATE_COUNT_SHIFT) &
                             GPU_FE_LOAD_STATE_COUNT_MASK;
            hwaddr state_offset =
                (header & GPU_FE_LOAD_STATE_OFFSET_MASK) * sizeof(uint32_t);
            bool delay_states =
                state_offset >= GPU_FE_EVENT_DELAY_STATE_BASE &&
                state_offset < GPU_FE_EVENT_DELAY_STATE_BASE +
                              GPU_FE_EVENT_DELAY_STATE_COUNT *
                              sizeof(uint32_t);
            uint32_t value;

            if ((delay_states ?
                 (state_offset != GPU_FE_EVENT_DELAY_STATE_BASE ||
                  count != GPU_FE_EVENT_DELAY_STATE_COUNT) :
                 count != 1) ||
                (header & (1U << 26)) ||
                count > words - consumed ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + consumed * sizeof(uint32_t), &value)) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC880 LOAD_STATE\n");
                return;
            }
            for (uint32_t i = 0; i < count; i++) {
                if (i && !imx6_gpu_gc880_fetch_word(
                             core, address + consumed * sizeof(uint32_t),
                             &value)) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: invalid GC880 LOAD_STATE data\n");
                    return;
                }
                consumed++;
                if (!imx6_gpu_gc880_load_state(
                        core, state_offset + i * sizeof(uint32_t), value)) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: unsupported GC880 state "
                                  "(0x%" HWADDR_PRIx ", 0x%08x)\n",
                                  state_offset + i * sizeof(uint32_t), value);
                    return;
                }
            }
        } else if (opcode == GPU_FE_OP_STALL) {
            uint32_t token;

            if (header != GPU_FE_3D_STALL_FE_TO_PE || consumed >= words ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + consumed * sizeof(uint32_t), &token) ||
                token != GPU_FE_3D_STALL_FE_TO_PE_TOKEN ||
                s->regs[core->index]
                       [GPU_FE_3D_SEMAPHORE_TOKEN / sizeof(uint32_t)] !=
                GPU_FE_3D_SYNC_FE_TO_PE) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC880 FE-to-PE STALL\n");
                return;
            }
            consumed++;
        } else if (opcode == GPU_FE_OP_LINK) {
            uint32_t next_prefetch = header & GPU_FE_CONTROL_PREFETCH_MASK;
            uint32_t target;
            uint64_t next_stream_end;

            if ((header & 0x07ff0000) || !next_prefetch ||
                next_prefetch > GPU_FE_MAX_PREFETCH - total_prefetch ||
                consumed >= words ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + consumed * sizeof(uint32_t), &target) ||
                (target & 7)) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC880 LINK command\n");
                return;
            }

            next_stream_end = (uint64_t)target +
                              (uint64_t)next_prefetch * 8;
            if (next_stream_end > UINT32_MAX) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC880 linked segment wraps 32-bit "
                              "address space\n");
                return;
            }

            /*
             * The Vivante driver parks its FE on a WAIT/LINK self-loop with
             * a two-word prefetch. Keep DMA at the loop while leaving the
             * queue enabled for the guest to replace WAIT and resubmit.
             */
            if (wait_pending && next_prefetch == 2 && target == wait_address) {
                s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / 4] = target;
                s->fe_wait_parked[core->index] = true;
                return;
            }

            total_prefetch += next_prefetch;
            address = target;
            words = next_prefetch * 2;
            consumed = 0;
            continue;
        } else {
            qemu_log_mask(LOG_UNIMP,
                          "imx6-gpu: unsupported GC880 FE opcode %u\n",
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
                  "imx6-gpu: GC880 command stream ended without END\n");
}

static bool imx6_gpu_clear_rects(IMX6GPUCore *core,
                                 const IMX6GPURect *rects, unsigned int count)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t config = regs[GPU_2D_DEST_CONFIG / 4];
    uint32_t command = (config >> GPU_2D_COMMAND_SHIFT) &
                       GPU_2D_COMMAND_MASK;
    uint32_t stride = regs[GPU_2D_DEST_STRIDE / 4];
    uint32_t dest = regs[GPU_2D_DEST_ADDRESS / 4];
    uint32_t clip_tl = regs[GPU_2D_CLIP_TOP_LEFT / 4];
    uint32_t clip_br = regs[GPU_2D_CLIP_BOTTOM_RIGHT / 4];
    uint32_t clip_left = clip_tl & 0x7fff;
    uint32_t clip_top = (clip_tl >> 16) & 0x7fff;
    uint32_t clip_right = clip_br & 0x7fff;
    uint32_t clip_bottom = (clip_br >> 16) & 0x7fff;
    uint32_t color = regs[GPU_2D_CLEAR_PIXEL_LOW / 4];
    uint32_t color_high = regs[GPU_2D_CLEAR_PIXEL_HIGH / 4];
    uint32_t format = config & GPU_2D_FORMAT_MASK;
    uint32_t pixel_bytes = format <= GPU_2D_FORMAT_R5G6B5 ? 2 : 4;
    uint32_t pixel = color;
    uint32_t row_pixels, i;
    uint64_t total_pixels = 0;
    uint8_t pixels[GPU_2D_WRITE_BUFFER_SIZE];

    if ((format != GPU_2D_FORMAT_A4R4G4B4 &&
         format != GPU_2D_FORMAT_A1R5G5B5 &&
         format != GPU_2D_FORMAT_X8R8G8B8 &&
         format != GPU_2D_FORMAT_R5G6B5 &&
         format != GPU_2D_FORMAT_A8R8G8B8) ||
        command != GPU_2D_CLEAR_COMMAND ||
        (config & ~(GPU_2D_FORMAT_MASK | (GPU_2D_COMMAND_MASK <<
                                          GPU_2D_COMMAND_SHIFT))) ||
        stride > 0x3ffff || !stride || (stride & (8 * pixel_bytes - 1)) ||
        (dest & (pixel_bytes - 1)) ||
        regs[GPU_2D_CLEAR_BYTE_MASK / 4] != 0xff ||
        (pixel_bytes == 2 && color_high != color) ||
        clip_left > clip_right || clip_top > clip_bottom) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported GC320 DRAW_2D clear state\n");
        return false;
    }

    row_pixels = stride / pixel_bytes;
    if (clip_right > row_pixels) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 DRAW_2D clip exceeds destination stride\n");
        return false;
    }

    for (i = 0; i < count; i++) {
        uint32_t left, top, right, bottom;
        uint64_t rect_pixels;

        if (rects[i].left > rects[i].right ||
            rects[i].top > rects[i].bottom) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: invalid GC320 DRAW_2D rectangle\n");
            return false;
        }
        left = MAX(rects[i].left, clip_left);
        top = MAX(rects[i].top, clip_top);
        right = MIN(rects[i].right, clip_right);
        bottom = MIN(rects[i].bottom, clip_bottom);
        if (left >= right || top >= bottom) {
            continue;
        }
        if (pixel_bytes == 4 && color != color_high &&
            ((rects[i].left & 1) || ((left - rects[i].left) & 1))) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: unsupported GC320 CLEAR pattern phase\n");
            return false;
        }
        rect_pixels = (uint64_t)(right - left) * (bottom - top);
        if (rect_pixels > GPU_2D_MAX_PIXELS - total_pixels) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 DRAW_2D pixel budget exceeded\n");
            return false;
        }
        if ((uint64_t)dest + (uint64_t)(bottom - 1) * stride +
            (uint64_t)right * pixel_bytes >
            (uint64_t)UINT32_MAX + 1) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 DRAW_2D destination wraps\n");
            return false;
        }
        total_pixels += rect_pixels;
    }

    if (pixel_bytes == 2) {
        switch (format) {
        case GPU_2D_FORMAT_A4R4G4B4:
            pixel = (((color >> 28) & 0xf) << 12) |
                    (((color >> 20) & 0xf) << 8) |
                    (((color >> 12) & 0xf) << 4) |
                    ((color >> 4) & 0xf);
            break;
        case GPU_2D_FORMAT_A1R5G5B5:
            pixel = (((color >> 31) & 1) << 15) |
                    (((color >> 19) & 0x1f) << 10) |
                    (((color >> 11) & 0x1f) << 5) |
                    ((color >> 3) & 0x1f);
            break;
        default:
            pixel = (((color >> 19) & 0x1f) << 11) |
                    (((color >> 10) & 0x3f) << 5) |
                    ((color >> 3) & 0x1f);
            break;
        }
        stw_le_p(pixels, pixel);
    } else {
        stl_le_p(pixels, pixel);
    }
    for (i = pixel_bytes; i < sizeof(pixels); i += pixel_bytes) {
        memcpy(pixels + i, pixels, pixel_bytes);
    }

    for (i = 0; i < count; i++) {
        uint32_t left = MAX(rects[i].left, clip_left);
        uint32_t top = MAX(rects[i].top, clip_top);
        uint32_t right = MIN(rects[i].right, clip_right);
        uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
        uint32_t y;

        for (y = top; y < bottom && left < right; y++) {
            uint32_t remaining = right - left;
            hwaddr address = (hwaddr)dest + (hwaddr)y * stride +
                             (hwaddr)left * pixel_bytes;

            while (remaining) {
                uint32_t pixels_now = MIN(remaining,
                                          sizeof(pixels) / pixel_bytes);
                size_t bytes = pixels_now * pixel_bytes;

                if (pixel_bytes == 4 && color != color_high) {
                    uint32_t x = right - remaining;

                    for (uint32_t j = 0; j < pixels_now; j++) {
                        uint32_t pattern = ((x + j) & 1) ?
                                           color_high : color;
                        stl_le_p(pixels + j * pixel_bytes, pattern);
                    }
                }

                if (address_space_write(&address_space_memory, address,
                                       MEMTXATTRS_UNSPECIFIED, pixels,
                                       bytes) != MEMTX_OK) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 DRAW_2D destination write "
                                  "failed at 0x%" HWADDR_PRIx "\n", address);
                    return false;
                }
                address += bytes;
                remaining -= pixels_now;
            }
        }
    }

    trace_imx6_gpu_draw_2d(core->index, dest, count, total_pixels, color);
    return true;
}

static bool imx6_gpu_line_rects(IMX6GPUCore *core,
                                const IMX6GPURect *lines, unsigned int count)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t dest = regs[GPU_2D_DEST_ADDRESS / 4];
    uint32_t stride = regs[GPU_2D_DEST_STRIDE / 4];
    uint32_t config = regs[GPU_2D_DEST_CONFIG / 4];
    uint32_t format = config & GPU_2D_FORMAT_MASK;
    uint32_t clip_tl = regs[GPU_2D_CLIP_TOP_LEFT / 4];
    uint32_t clip_br = regs[GPU_2D_CLIP_BOTTOM_RIGHT / 4];
    uint32_t clip_left = clip_tl & 0x7fff;
    uint32_t clip_top = (clip_tl >> 16) & 0x7fff;
    uint32_t clip_right = clip_br & 0x7fff;
    uint32_t clip_bottom = (clip_br >> 16) & 0x7fff;
    uint32_t row_pixels;
    uint32_t color = regs[GPU_2D_PATTERN_FG_COLOR / 4];
    uint32_t pixel_bytes = (format == GPU_2D_FORMAT_R5G6B5 ||
                            format == GPU_2D_FORMAT_A4R4G4B4 ||
                            format == GPU_2D_FORMAT_A1R5G5B5) ? 2 : 4;
    uint32_t pixel = color;
    uint64_t total_steps = 0;
    unsigned int i;

    if ((format != GPU_2D_FORMAT_A1R5G5B5 &&
         format != GPU_2D_FORMAT_A4R4G4B4 &&
         format != GPU_2D_FORMAT_R5G6B5 &&
         format != GPU_2D_FORMAT_X8R8G8B8 &&
         format != GPU_2D_FORMAT_A8R8G8B8) ||
        config != ((GPU_2D_LINE_COMMAND << GPU_2D_COMMAND_SHIFT) | format) ||
        regs[GPU_2D_PATTERN_CONFIG / 4] != format ||
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_ROP / 4] != GPU_2D_ROP2_PATTERN_COPY ||
        regs[GPU_2D_CONFIG / 4] || regs[GPU_2D_ALPHA_CONTROL / 4] ||
        stride > 0x3ffff || !stride ||
        (stride & (8 * pixel_bytes - 1)) ||
        (dest & (pixel_bytes - 1)) ||
        clip_left > clip_right || clip_top > clip_bottom) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported GC320 DRAW_2D line state\n");
        return false;
    }

    row_pixels = stride / pixel_bytes;
    if (clip_right > row_pixels) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 line clip exceeds destination stride\n");
        return false;
    }

    /* Validate every line before writing any destination pixel. */
    for (i = 0; i < count; i++) {
        int32_t x = lines[i].left;
        int32_t y = lines[i].top;
        int32_t end_x = lines[i].right;
        int32_t end_y = lines[i].bottom;
        int32_t dx = abs(end_x - x);
        int32_t dy = -abs(end_y - y);
        int32_t sx = x < end_x ? 1 : -1;
        int32_t sy = y < end_y ? 1 : -1;
        int32_t error = dx + dy;
        uint32_t pixels = MAX(dx, -dy);
        uint32_t step;

        if (x > 0x7fff || y > 0x7fff ||
            end_x > 0x7fff || end_y > 0x7fff ||
            pixels > GPU_2D_MAX_PIXELS - total_steps) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: invalid GC320 line coordinates/budget\n");
            return false;
        }
        total_steps += pixels;

        for (step = 0; step < pixels; step++) {
            if ((uint32_t)x >= clip_left && (uint32_t)x < clip_right &&
                (uint32_t)y >= clip_top && (uint32_t)y < clip_bottom &&
                (uint64_t)dest + (uint64_t)y * stride +
                ((uint64_t)x + 1) * pixel_bytes >
                (uint64_t)UINT32_MAX + 1) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC320 line destination wraps\n");
                return false;
            }
            if (step + 1 == pixels) {
                break;
            }
            {
                int32_t twice_error = 2 * error;

                if (twice_error >= dy) {
                    error += dy;
                    x += sx;
                }
                if (twice_error <= dx) {
                    error += dx;
                    y += sy;
                }
            }
        }
    }

    switch (format) {
    case GPU_2D_FORMAT_A1R5G5B5:
        pixel = (((color >> 31) & 1) << 15) |
                (((color >> 19) & 0x1f) << 10) |
                (((color >> 11) & 0x1f) << 5) |
                ((color >> 3) & 0x1f);
        break;
    case GPU_2D_FORMAT_A4R4G4B4:
        pixel = (((color >> 28) & 0xf) << 12) |
                (((color >> 20) & 0xf) << 8) |
                (((color >> 12) & 0xf) << 4) |
                ((color >> 4) & 0xf);
        break;
    case GPU_2D_FORMAT_R5G6B5:
        pixel = (((color >> 19) & 0x1f) << 11) |
                (((color >> 10) & 0x3f) << 5) |
                ((color >> 3) & 0x1f);
        break;
    default:
        break;
    }

    for (i = 0; i < count; i++) {
        int32_t x = lines[i].left;
        int32_t y = lines[i].top;
        int32_t end_x = lines[i].right;
        int32_t end_y = lines[i].bottom;
        int32_t dx = abs(end_x - x);
        int32_t dy = -abs(end_y - y);
        int32_t sx = x < end_x ? 1 : -1;
        int32_t sy = y < end_y ? 1 : -1;
        int32_t error = dx + dy;
        uint32_t pixels = MAX(dx, -dy);
        uint32_t step;

        for (step = 0; step < pixels; step++) {
            if ((uint32_t)x >= clip_left && (uint32_t)x < clip_right &&
                (uint32_t)y >= clip_top && (uint32_t)y < clip_bottom) {
                hwaddr address = (hwaddr)dest + (hwaddr)y * stride +
                                 (hwaddr)x * pixel_bytes;
                uint8_t pixel_data[sizeof(uint32_t)];

                if (pixel_bytes == 2) {
                    stw_le_p(pixel_data, pixel);
                } else {
                    stl_le_p(pixel_data, pixel);
                }
                if (address_space_write(&address_space_memory, address,
                                        MEMTXATTRS_UNSPECIFIED, pixel_data,
                                        pixel_bytes) != MEMTX_OK) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 line memory write failed\n");
                    return false;
                }
            }
            if (step + 1 == pixels) {
                break;
            }
            {
                int32_t twice_error = 2 * error;

                if (twice_error >= dy) {
                    error += dy;
                    x += sx;
                }
                if (twice_error <= dx) {
                    error += dx;
                    y += sy;
                }
            }
        }
    }

    trace_imx6_gpu_draw_2d(core->index, dest, count, total_steps, color);
    return true;
}

static bool imx6_gpu_format_16bpp(uint32_t format)
{
    return format <= GPU_2D_FORMAT_R5G6B5 ||
           format == GPU_2D_FORMAT_YUY2 ||
           format == GPU_2D_FORMAT_UYVY;
}

static bool imx6_gpu_bitblt_pixel_copy(bool source_key_enabled,
                                      uint32_t source_pixel,
                                      uint32_t source_key_low,
                                      uint32_t source_key_high,
                                      bool dest_key_enabled,
                                      uint32_t dest_pixel,
                                      uint32_t dest_key_low,
                                      uint32_t dest_key_high)
{
    if (source_key_enabled && source_pixel >= source_key_low &&
        source_pixel <= source_key_high) {
        return false;
    }
    if (dest_key_enabled && (dest_pixel < dest_key_low ||
                             dest_pixel > dest_key_high)) {
        return false;
    }
    return true;
}

static bool imx6_gpu_bitblt_rects(IMX6GPUCore *core,
                                  const IMX6GPURect *rects, unsigned int count)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t src = regs[GPU_2D_SRC_ADDRESS / 4];
    uint32_t src_stride = regs[GPU_2D_SRC_STRIDE / 4];
    uint32_t src_config = regs[GPU_2D_SRC_CONFIG / 4];
    uint32_t src_origin = regs[GPU_2D_SRC_ORIGIN / 4];
    uint32_t pe_transparency = regs[GPU_2D_PE_TRANSPARENCY / 4];
    uint32_t dest_color_key = regs[GPU_2D_DEST_COLOR_KEY / 4];
    uint32_t dest_color_key_high =
        regs[GPU_2D_DEST_COLOR_KEY_HIGH / 4];
    uint32_t dest = regs[GPU_2D_DEST_ADDRESS / 4];
    uint32_t dest_stride = regs[GPU_2D_DEST_STRIDE / 4];
    uint32_t dest_config = regs[GPU_2D_DEST_CONFIG / 4];
    uint32_t clip_tl = regs[GPU_2D_CLIP_TOP_LEFT / 4];
    uint32_t clip_br = regs[GPU_2D_CLIP_BOTTOM_RIGHT / 4];
    uint32_t clip_left = clip_tl & 0x7fff;
    uint32_t clip_top = (clip_tl >> 16) & 0x7fff;
    uint32_t clip_right = clip_br & 0x7fff;
    uint32_t clip_bottom = (clip_br >> 16) & 0x7fff;
    uint32_t src_origin_x = src_origin & 0xffff;
    uint32_t src_origin_y = src_origin >> 16;
    uint32_t format = src_config & GPU_2D_SRC_FORMAT_MASK;
    uint32_t color_key = regs[GPU_2D_SRC_COLOR_BG / 4];
    uint32_t color_key_high = regs[GPU_2D_SRC_COLOR_KEY_HIGH / 4];
    uint32_t pixel_bytes = imx6_gpu_format_16bpp(format) ? 2 : 4;
    bool source_color_key_enabled =
        (pe_transparency & GPU_2D_PE_SRC_TRANSPARENCY_MASK) ==
        GPU_2D_PE_SRC_TRANSPARENCY_KEY;
    bool dest_color_key_enabled =
        (pe_transparency & GPU_2D_PE_DEST_TRANSPARENCY_MASK) ==
        GPU_2D_PE_DEST_TRANSPARENCY_KEY;
    bool packed_422 = format == GPU_2D_FORMAT_YUY2 ||
                      format == GPU_2D_FORMAT_UYVY;
    uint32_t src_row_pixels, dest_row_pixels, i;
    uint64_t total_pixels = 0;
    uint64_t src_min = UINT64_MAX, src_max = 0;
    uint64_t dest_min = UINT64_MAX, dest_max = 0;
    uint8_t pixels[GPU_2D_WRITE_BUFFER_SIZE];
    uint8_t dest_pixels[GPU_2D_WRITE_BUFFER_SIZE];

    if (format > GPU_2D_FORMAT_UYVY ||
        src_config != format ||
        (pe_transparency !=
         ((source_color_key_enabled ? GPU_2D_PE_SRC_TRANSPARENCY_KEY : 0) |
          (dest_color_key_enabled ? GPU_2D_PE_DEST_TRANSPARENCY_KEY : 0))) ||
        ((source_color_key_enabled || dest_color_key_enabled) &&
         format != GPU_2D_FORMAT_X8R8G8B8 &&
         format != GPU_2D_FORMAT_A8R8G8B8) ||
        (source_color_key_enabled && color_key > color_key_high) ||
        (dest_color_key_enabled &&
         dest_color_key > dest_color_key_high) ||
        regs[GPU_2D_SRC_ROTATION_CONFIG / 4] ||
        dest_config != ((GPU_2D_BIT_BLT_COMMAND << GPU_2D_COMMAND_SHIFT) |
                        format) ||
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_ROP / 4] != GPU_2D_ROP2_SOURCE_COPY ||
        regs[GPU_2D_CONFIG / 4] || regs[GPU_2D_ALPHA_CONTROL / 4] ||
        src_stride > 0x3ffff || !src_stride ||
        (src_stride & (8 * pixel_bytes - 1)) ||
        dest_stride > 0x3ffff || !dest_stride ||
        (dest_stride & (8 * pixel_bytes - 1)) ||
        (src & (pixel_bytes - 1)) || (dest & (pixel_bytes - 1)) ||
        clip_left > clip_right || clip_top > clip_bottom) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported GC320 DRAW_2D bitblt state\n");
        return false;
    }

    src_row_pixels = src_stride / pixel_bytes;
    dest_row_pixels = dest_stride / pixel_bytes;
    if (clip_right > dest_row_pixels) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 bitblt clip exceeds destination stride\n");
        return false;
    }

    for (i = 0; i < count; i++) {
        uint32_t left, top, right, bottom, source_left, source_top;
        uint32_t source_right, source_bottom;
        uint64_t rect_pixels, source_end, dest_end;

        if (rects[i].left > rects[i].right ||
            rects[i].top > rects[i].bottom) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: invalid GC320 bitblt rectangle\n");
            return false;
        }
        left = MAX(rects[i].left, clip_left);
        top = MAX(rects[i].top, clip_top);
        right = MIN(rects[i].right, clip_right);
        bottom = MIN(rects[i].bottom, clip_bottom);
        if (left >= right || top >= bottom) {
            continue;
        }

        source_left = src_origin_x + left - rects[i].left;
        source_top = src_origin_y + top - rects[i].top;
        source_right = source_left + right - left;
        source_bottom = source_top + bottom - top;
        if (packed_422 &&
            ((clip_left | clip_right | rects[i].left | rects[i].right |
              src_origin_x | source_left | source_right) & 1)) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: unaligned GC320 packed 4:2:2 bitblt pixels\n");
            return false;
        }
        if (source_right > src_row_pixels) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 bitblt source exceeds stride\n");
            return false;
        }
        rect_pixels = (uint64_t)(right - left) * (bottom - top);
        if (rect_pixels > GPU_2D_MAX_PIXELS - total_pixels) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 bitblt pixel budget exceeded\n");
            return false;
        }
        source_end = (uint64_t)src + (uint64_t)(source_bottom - 1) *
                     src_stride + (uint64_t)source_right * pixel_bytes;
        dest_end = (uint64_t)dest + (uint64_t)(bottom - 1) * dest_stride +
                   (uint64_t)right * pixel_bytes;
        if (source_end > (uint64_t)UINT32_MAX + 1 ||
            dest_end > (uint64_t)UINT32_MAX + 1) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 bitblt address wraps\n");
            return false;
        }

        src_min = MIN(src_min, (uint64_t)src +
                      (uint64_t)source_top * src_stride +
                      (uint64_t)source_left * pixel_bytes);
        src_max = MAX(src_max, source_end);
        dest_min = MIN(dest_min, (uint64_t)dest +
                       (uint64_t)top * dest_stride +
                       (uint64_t)left * pixel_bytes);
        dest_max = MAX(dest_max, dest_end);
        total_pixels += rect_pixels;
    }

    if (src_min < dest_max && dest_min < src_max) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: overlapping GC320 bitblt surfaces unsupported\n");
        return false;
    }

    for (i = 0; i < count; i++) {
        uint32_t left = MAX(rects[i].left, clip_left);
        uint32_t top = MAX(rects[i].top, clip_top);
        uint32_t right = MIN(rects[i].right, clip_right);
        uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
        uint32_t y;

        for (y = top; y < bottom && left < right; y++) {
            uint32_t remaining = right - left;
            uint32_t source_x = src_origin_x + left - rects[i].left;
            uint32_t source_y = src_origin_y + y - rects[i].top;
            hwaddr source_address = (hwaddr)src + (hwaddr)source_y *
                                    src_stride + (hwaddr)source_x * pixel_bytes;
            hwaddr dest_address = (hwaddr)dest + (hwaddr)y * dest_stride +
                                  (hwaddr)left * pixel_bytes;

            while (remaining) {
                uint32_t pixels_now = MIN(remaining,
                                          sizeof(pixels) / pixel_bytes);
                size_t bytes = pixels_now * pixel_bytes;

                if (address_space_read(&address_space_memory, source_address,
                                       MEMTXATTRS_UNSPECIFIED, pixels,
                                       bytes) != MEMTX_OK) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 bitblt source read failed\n");
                    return false;
                }
                if (dest_color_key_enabled &&
                    address_space_read(&address_space_memory, dest_address,
                                       MEMTXATTRS_UNSPECIFIED, dest_pixels,
                                       bytes) != MEMTX_OK) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 bitblt destination read failed\n");
                    return false;
                }
                if (!source_color_key_enabled && !dest_color_key_enabled) {
                    if (address_space_write(&address_space_memory,
                                            dest_address,
                                            MEMTXATTRS_UNSPECIFIED, pixels,
                                            bytes) != MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: GC320 bitblt destination write failed\n");
                        return false;
                    }
                } else {
                    uint32_t pixel = 0;

                    while (pixel < pixels_now) {
                        uint32_t first;

                        while (pixel < pixels_now) {
                            uint32_t source_pixel = ldl_le_p(
                                pixels + pixel * pixel_bytes);
                            uint32_t dest_pixel = dest_color_key_enabled ?
                                ldl_le_p(dest_pixels + pixel * pixel_bytes) :
                                0;

                            if (imx6_gpu_bitblt_pixel_copy(
                                    source_color_key_enabled, source_pixel,
                                    color_key, color_key_high,
                                    dest_color_key_enabled, dest_pixel,
                                    dest_color_key,
                                    dest_color_key_high)) {
                                break;
                            }
                            pixel++;
                        }
                        first = pixel;
                        while (pixel < pixels_now) {
                            uint32_t source_pixel = ldl_le_p(
                                pixels + pixel * pixel_bytes);
                            uint32_t dest_pixel = dest_color_key_enabled ?
                                ldl_le_p(dest_pixels + pixel * pixel_bytes) :
                                0;

                            if (!imx6_gpu_bitblt_pixel_copy(
                                    source_color_key_enabled, source_pixel,
                                    color_key, color_key_high,
                                    dest_color_key_enabled, dest_pixel,
                                    dest_color_key,
                                    dest_color_key_high)) {
                                break;
                            }
                            pixel++;
                        }
                        if (first != pixel &&
                            address_space_write(&address_space_memory,
                                dest_address + (hwaddr)first * pixel_bytes,
                                MEMTXATTRS_UNSPECIFIED,
                                pixels + first * pixel_bytes,
                                (pixel - first) * pixel_bytes) != MEMTX_OK) {
                            qemu_log_mask(LOG_GUEST_ERROR,
                                          "imx6-gpu: GC320 bitblt destination write failed\n");
                            return false;
                        }
                    }
                }
                source_address += bytes;
                dest_address += bytes;
                remaining -= pixels_now;
            }
        }
    }

    trace_imx6_gpu_bitblt(core->index, src, dest, count, total_pixels);
    return true;
}

static bool imx6_gpu_load_state(IMX6GPUCore *core, hwaddr offset,
                                uint32_t value)
{
    IMX6GPUState *s = core->parent;
    int probe_reg;

    if (offset == GPU_FE_EVENT_STATE_OFFSET) {
        return imx6_gpu_event(core, value);
    }

    if (offset >= GPU_FE_EVENT_DELAY_STATE_BASE &&
        offset < GPU_FE_EVENT_DELAY_STATE_BASE +
                 GPU_FE_EVENT_DELAY_STATE_COUNT * sizeof(uint32_t)) {
        if (value) {
            return false;
        }
        s->regs[core->index][offset / sizeof(uint32_t)] = value;
        trace_imx6_gpu_register_write(core->index, offset, value);
        return true;
    }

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

static bool imx6_gpu_gc320_state_valid(uint32_t header, hwaddr offset,
                                       uint32_t count)
{
    if (header & (1U << 26)) {
        return false;
    }
    if (offset == GPU_FE_EVENT_STATE_OFFSET) {
        return count == 1;
    }
    if (offset == GPU_FE_EVENT_DELAY_STATE_BASE) {
        return count == GPU_FE_EVENT_DELAY_STATE_COUNT;
    }
    return offset >= GPU_FE_STATE_BASE &&
           offset + count * sizeof(uint32_t) <= GPU_FE_STATE_END;
}

static void imx6_gpu_run_fe(IMX6GPUCore *core, uint32_t control)
{
    IMX6GPUState *s = core->parent;
    uint32_t prefetch = control & GPU_FE_CONTROL_PREFETCH_MASK;
    uint32_t words, consumed = 0, total_prefetch = prefetch;
    hwaddr wait_address = 0;
    bool wait_pending = false;
    hwaddr address;
    uint64_t stream_end;

    if (!(control & GPU_FE_CONTROL_ENABLE)) {
        return;
    }

    if (core->index == 0) {
        imx6_gpu_run_gc880_fe(core, control);
        return;
    }
    if (core->index != 1) {
        return;
    }

    address = s->regs[core->index][GPU_REG_FE_COMMAND_ADDRESS / 4];
    if ((address & 7) || !prefetch || prefetch > GPU_FE_MAX_PREFETCH) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: invalid GC320 command address/prefetch "
                      "(0x%" HWADDR_PRIx ", %u)\n", address, prefetch);
        return;
    }
    stream_end = (uint64_t)address + (uint64_t)prefetch * 8;
    if (stream_end > UINT32_MAX) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 command buffer wraps 32-bit address "
                      "space\n");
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
        trace_imx6_gpu_command_fetch(core->index, command_address, header,
                                     opcode);

        if (wait_pending && opcode != GPU_FE_OP_LINK) {
            wait_pending = false;
        }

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
        } else if (opcode == GPU_FE_OP_WAIT) {
            if (header & 0x07ff0000) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC320 WAIT header\n");
                return;
            }
            wait_address = command_address;
            wait_pending = true;
        } else if (opcode == GPU_FE_OP_LINK) {
            uint32_t next_prefetch = header & GPU_FE_CONTROL_PREFETCH_MASK;
            uint32_t target;
            uint64_t next_stream_end;

            if ((header & 0x07ff0000) || !next_prefetch ||
                next_prefetch > GPU_FE_MAX_PREFETCH - total_prefetch ||
                consumed >= words ||
                !imx6_gpu_fetch_word(address + consumed * sizeof(uint32_t),
                                     &target) ||
                (target & 7)) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC320 LINK command\n");
                return;
            }
            next_stream_end = (uint64_t)target +
                              (uint64_t)next_prefetch * 8;
            if (next_stream_end > UINT32_MAX) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC320 linked segment wraps 32-bit "
                              "address space\n");
                return;
            }

            /* Match the driver's WAIT(200)/two-word LINK-to-self queue. */
            if (wait_pending && next_prefetch == 2 &&
                target == wait_address) {
                s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / 4] = target;
                s->fe_wait_parked[core->index] = true;
                return;
            }

            total_prefetch += next_prefetch;
            address = target;
            words = next_prefetch * 2;
            consumed = 0;
            continue;
        } else if (opcode == GPU_FE_OP_DRAW_2D) {
            uint32_t count = (header >> GPU_FE_DRAW2D_COUNT_SHIFT) &
                             GPU_FE_DRAW2D_COUNT_MASK;
            uint32_t data_count =
                (header >> GPU_FE_DRAW2D_DATA_COUNT_SHIFT) &
                GPU_FE_DRAW2D_DATA_COUNT_MASK;
            IMX6GPURect rects[GPU_2D_MAX_RECTS];
            uint32_t i;

            if (!count || data_count) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC320 DRAW_2D count/data "
                              "(%u, %u)\n", count, data_count);
                return;
            }
            if (consumed & 1) {
                consumed++;
            }
            if (count > (words - consumed) / 2) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: truncated GC320 DRAW_2D rectangles\n");
                return;
            }
            for (i = 0; i < count; i++) {
                uint32_t top_left, bottom_right;

                if (!imx6_gpu_fetch_word(address + consumed * 4,
                                         &top_left) ||
                    !imx6_gpu_fetch_word(address + (consumed + 1) * 4,
                                         &bottom_right)) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 DRAW_2D DMA read failed\n");
                    return;
                }
                consumed += 2;
                rects[i] = (IMX6GPURect) {
                    .left = top_left & 0xffff,
                    .top = top_left >> 16,
                    .right = bottom_right & 0xffff,
                    .bottom = bottom_right >> 16,
                };
            }
            switch ((core->parent->regs[core->index]
                     [GPU_2D_DEST_CONFIG / 4] >> GPU_2D_COMMAND_SHIFT) &
                    GPU_2D_COMMAND_MASK) {
            case GPU_2D_CLEAR_COMMAND:
                if (!imx6_gpu_clear_rects(core, rects, count)) {
                    return;
                }
                break;
            case GPU_2D_LINE_COMMAND:
                if (!imx6_gpu_line_rects(core, rects, count)) {
                    return;
                }
                break;
            case GPU_2D_BIT_BLT_COMMAND:
                if (!imx6_gpu_bitblt_rects(core, rects, count)) {
                    return;
                }
                break;
            default:
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC320 DRAW_2D operation\n");
                return;
            }
        } else if (opcode == GPU_FE_OP_LOAD_STATE) {
            uint32_t count = (header >> GPU_FE_LOAD_STATE_COUNT_SHIFT) &
                             GPU_FE_LOAD_STATE_COUNT_MASK;
            hwaddr state_offset =
                (header & GPU_FE_LOAD_STATE_OFFSET_MASK) * sizeof(uint32_t);
            uint32_t i;

            if (!count) {
                count = GPU_FE_LOAD_STATE_COUNT_MASK + 1;
            }
            if (!imx6_gpu_gc320_state_valid(header, state_offset, count)) {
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
                if (!imx6_gpu_load_state(core,
                                         state_offset +
                                         i * sizeof(uint32_t), value)) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: unsupported GC320 LOAD_STATE "
                                  "(0x%" HWADDR_PRIx ", 0x%08x)\n",
                                  state_offset + i * sizeof(uint32_t), value);
                    return;
                }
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
    /* GC880 and GC320 revisions reported by the target's read-only debugfs. */
    return core->index == 0 ? 0x5106 : 0x5007;
}

static uint64_t imx6_gpu_control_post_read(RegisterInfo *reg, uint64_t value)
{
    return value | 0x00030000;
}

static uint64_t imx6_gpu_idle_post_read(RegisterInfo *reg, uint64_t value)
{
    IMX6GPUCore *core = reg->opaque;

    if (!clock_get_hz(core->core_clock)) {
        return 0;
    }
    return core->parent->fe_wait_parked[core->index] ? 0xff : 1;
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

static void imx6_gpu_reset_core(IMX6GPUCore *core)
{
    IMX6GPUState *s = core->parent;
    unsigned int i;

    memset(s->regs[core->index], 0, sizeof(s->regs[core->index]));
    timer_del(s->fe_poll_timer[core->index]);
    s->fe_wait_parked[core->index] = false;
    qemu_set_irq(s->irq[core->index], false);
    for (i = 0; i < GPU_PROBE_REG_COUNT; i++) {
        register_reset(&s->probe_regs[core->index][i]);
    }
}

static void imx6_gpu_core_reset_irq(void *opaque, int n, int level)
{
    IMX6GPUState *s = opaque;

    if (level) {
        imx6_gpu_reset_core(&s->core[n]);
    }
}

static void imx6_gpu_reset(DeviceState *dev)
{
    IMX6GPUState *s = IMX6_GPU(dev);
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(s->core); i++) {
        imx6_gpu_reset_core(&s->core[i]);
    }
    trace_imx6_gpu_reset();
}

static int imx6_gpu_post_load(void *opaque, int version_id)
{
    IMX6GPUState *s = opaque;
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(s->core); i++) {
        imx6_gpu_update_irq(&s->core[i]);
        if (s->fe_wait_parked[i]) {
            imx6_gpu_schedule_fe_poll(&s->core[i]);
        }
    }
    return 0;
}

static void imx6_gpu_init(Object *obj)
{
    IMX6GPUState *s = IMX6_GPU(obj);
    unsigned int i;
    unsigned int j;

    s->domain_powered = true;

    for (i = 0; i < ARRAY_SIZE(s->core); i++) {
        s->core[i].parent = s;
        s->core[i].index = i;
        s->fe_poll_timer[i] = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                           imx6_gpu_fe_poll, &s->core[i]);
        s->core[i].core_clock = qdev_init_clock_in(DEVICE(obj),
                                                    i ? "gc320-core" :
                                                    "gc880-core",
                                                    NULL, NULL, 0);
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
            case GPU_PROBE_CHIP_MINOR0:
                access->reset = i == 1 ? GPU_CHIP_MINOR_2DPE20 : 0;
                break;
            case GPU_PROBE_CONTROL:
                access->ro = 0x00030000;
                access->post_read = imx6_gpu_control_post_read;
                break;
            case GPU_PROBE_IDLE:
                access->post_read = imx6_gpu_idle_post_read;
                reg->opaque = &s->core[i];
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
            case GPU_PROBE_IRQ_ACKNOWLEDGE:
                access->ro = UINT32_MAX;
                access->cor = UINT32_MAX;
                access->post_read = imx6_gpu_irq_acknowledge_post_read;
                reg->opaque = &s->core[i];
                break;
            case GPU_PROBE_IRQ_ENABLE:
                access->ro = 0;
                access->post_write = imx6_gpu_irq_enable_post_write;
                reg->opaque = &s->core[i];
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
    qdev_init_gpio_in_named(DEVICE(obj), imx6_gpu_core_reset_irq,
                            "core-reset", ARRAY_SIZE(s->core));
    qdev_init_gpio_in_named(DEVICE(obj), imx6_gpu_power_in,
                            "domain-power", 1);
}

static void imx6_gpu_unrealize(DeviceState *dev)
{
    IMX6GPUState *s = IMX6_GPU(dev);
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(s->fe_poll_timer); i++) {
        timer_free(s->fe_poll_timer[i]);
        s->fe_poll_timer[i] = NULL;
    }
}

static const VMStateDescription vmstate_imx6_gpu = {
    .name = TYPE_IMX6_GPU,
    .version_id = 2,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_2DARRAY(regs, IMX6GPUState, 2, IMX6_GPU_REG_COUNT),
        VMSTATE_UINT8_ARRAY_V(fe_wait_parked, IMX6GPUState, 2, 2),
        VMSTATE_END_OF_LIST()
    },
    .post_load = imx6_gpu_post_load,
};

static void imx6_gpu_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_gpu_reset);
    dc->unrealize = imx6_gpu_unrealize;
    dc->vmsd = &vmstate_imx6_gpu;
    dc->desc = "i.MX6 Vivante GC880/GC320 GPU";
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
