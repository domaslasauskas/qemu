/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/display/imx6_gpu.h"
#include "hw/display/gc880-clip.h"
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
#include <math.h>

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
#define GPU_REG_CHIP_SPECS0   0x0048
#define GPU_REG_CHIP_SPECS1   0x0080
#define GPU_REG_CHIP_MINOR1   0x0074
#define GPU_REG_CHIP_MINOR2   0x0084
#define GPU_REG_CHIP_SPECS2   0x008c
#define GPU_REG_CHIP_MINOR3   0x0088
#define GPU_REG_CHIP_SPECS3   0x009c
#define GPU_REG_CHIP_MINOR4   0x0094
#define GPU_REG_CHIP_MINOR5   0x00a0
#define GPU_REG_PRODUCT_ID    0x00a8
#define GPU_REG_FE_COMMAND_CONTROL 0x0658
#define GPU_REG_FE_COMMAND_ADDRESS 0x0654
#define GPU_REG_FE_DMA_ADDRESS    0x0664
#define GPU_FE_CONTROL_ENABLE      (1U << 16)
#define GPU_FE_CONTROL_PREFETCH_MASK 0xffff
#define GPU_FE_MAX_PREFETCH         4096
/* The captured GC880 queue links 2445 units after a 2992-unit segment. */
#define GPU_FE_MAX_GC880_CHAIN_PREFETCH 8192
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
#define GPU_FE_OP_DRAW_INSTANCED    12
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
#define GPU_FE_3D_MMU_FLUSH          0x3810
#define GPU_FE_3D_PIPE_SELECT         0x3800
#define GPU_FE_3D_FLUSH_CACHE         0x380c
#define GPU_FE_3D_VERTEX_ELEMENT_CONFIG 0x3814
#define GPU_FE_3D_VERTEX_ELEMENT_CONFIG_REUSE 0x00000010
#define GPU_FE_3D_CAPTURED_GLOBAL_STATE_381C 0x381c
#define GPU_FE_3D_VARYING_COMPONENT_USE 0x3828
#define GPU_FE_3D_UNKNOWN_STATE_3834    0x3834
#define GPU_FE_3D_UNKNOWN_STATE_3854    0x3854
#define GPU_FE_3D_API_MODE              0x384c
/* The captured GL context packet addresses are word indices * 4. */
#define GPU_FE_3D_CONTEXT_STATE_180     0x0600
#define GPU_FE_3D_CONTEXT_STATE_180_CAPTURED_COUNT 4
#define GPU_FE_3D_CONTEXT_STATE_191     0x0644
#define GPU_FE_3D_CONTEXT_STATE_191_CAPTURED_COUNT 2
#define GPU_FE_3D_CONTEXT_STATE_191_RESTORE_COUNT 4
#define GPU_FE_3D_CONTEXT_STATE_1A0     0x0680
#define GPU_FE_3D_CONTEXT_STATE_1A8     0x06a0
#define GPU_FE_3D_AUTO_FLUSH            0x0670
#define GPU_FE_3D_CONTEXT_STATE_19D     0x0674
#define GPU_FE_3D_CONTEXT_STATE_19E     0x0678
#define GPU_FE_3D_GENERIC_ATTRIB_BASE   0x06c0
#define GPU_FE_3D_GENERIC_ATTRIB_LAST   0x07bc
#define GPU_FE_3D_GENERIC_ATTRIB_SCALE  0x0780
#define GPU_FE_3D_DECODE_SELECT         0x0860
#define GPU_FE_3D_VERTEX_SHADER_SETUP   0x0804
#define GPU_FE_3D_VERTEX_INPUT_COUNT    0x0808
#define GPU_FE_3D_VERTEX_INPUT_COUNT_MASK 0x0000000f
#define GPU_FE_3D_VERTEX_INPUT_COUNT_CAPTURED_TWO 0x00000102
#define GPU_FE_3D_VERTEX_INPUT_COUNT_CAPTURED_THREE 0x00000103
#define GPU_FE_3D_VERTEX_INPUT_COUNT_CAPTURED_FOUR 0x00000204
#define GPU_FE_3D_VERTEX_TEMP_CONTROL   0x080c
#define GPU_FE_3D_VERTEX_TEMP_COUNT_MASK 0x0000003f
#define GPU_FE_3D_VERTEX_OUTPUT_0       0x0810
#define GPU_FE_3D_PIXEL_TEMP_CONTROL    0x100c
#define GPU_FE_3D_PIXEL_TEMP_COUNT_MASK 0x0000003f
#define GPU_FE_3D_TEMP_REGISTER_COUNT   128
#define GPU_FE_3D_VERTEX_INPUT_0        0x0820
#define GPU_FE_3D_VERTEX_INPUT_0_CAPTURED_VALUE 0x00020001
#define GPU_FE_3D_VERTEX_INPUT_0_UI_VALUE 0x00000001
#define GPU_FE_3D_VERTEX_INPUT_0_CAPTURED_ROUTE 0x03010200
#define GPU_FE_3D_PA_FIXED_SETUP        0x0a00
#define GPU_FE_3D_PA_ZERO_SETUP_1       0x0a08
#define GPU_FE_3D_PA_FIXED_SETUP_2      0x0a0c
#define GPU_FE_3D_PA_ZERO_SETUP_2       0x0a14
#define GPU_FE_3D_PA_LINE_WIDTH         0x0a18
#define GPU_FE_3D_PA_WIDE_LINE_WIDTH0   0x0a38
#define GPU_FE_3D_PA_WIDE_LINE_WIDTH1   0x0a3c
#define GPU_FE_3D_PA_ZERO_SETUP_3       0x0a28
#define GPU_FE_3D_PA_CONFIG             0x0a34
#define GPU_FE_3D_PA_CONFIG_FILL_MASK   0x00003000
#define GPU_FE_3D_PA_CONFIG_FILL_SOLID  0x00002000
#define GPU_FE_3D_PA_ZERO_SETUP_5       0x0a40
#define GPU_FE_3D_PA_ZERO_SETUP_6       0x0a80
#define GPU_FE_3D_PA_FIXED_SETUP_3      0x0a84
#define GPU_FE_3D_PA_ZERO_SETUP_7       0x0a88
#define GPU_FE_3D_SETUP_FIXED_BASE      0x0c00
#define GPU_FE_3D_SCISSOR_MAX_BOUND     0x10000000
#define GPU_FE_3D_SCISSOR_UNBOUNDED     0x45000000
#define GPU_FE_3D_SETUP_FLOAT_BASE      0x0c10
#define GPU_FE_3D_SETUP_FIXED_BASE_2    0x0c20
#define GPU_FE_3D_RASTER_STATE         0x0e00
#define GPU_FE_3D_RASTER_ZERO_BASE     0x0e10
#define GPU_FE_3D_RASTER_ZERO_BASE_2   0x0e40
#define GPU_FE_3D_RASTER_ZERO_STATE_20 0x0e20
#define GPU_FE_3D_RASTER_ZERO_STATE_24 0x0e24
#define GPU_FE_3D_PS_STATE_BASE        0x1004
#define GPU_FE_3D_PS_STATE_LAST        0x1010
#define GPU_FE_3D_PS_STATE_EXTRA       0x1030
#define GPU_FE_3D_TEXTURE_STATE_BASE   0x2000
#define GPU_FE_3D_TEXTURE_STATE_LAST   0x2240
#define GPU_FE_3D_TEXTURE_HINT_BASE   0x2400
#define GPU_FE_3D_TEXTURE_HINT_LAST   0x2740
#define GPU_FE_3D_TEXTURE_STRIDE       0x40
#define GPU_FE_3D_TEXTURE_STATE_COUNT  12
#define GPU_FE_3D_TEXTURE_LOD_BASE     0x2c00
#define GPU_FE_3D_TEXTURE_LOD_LAST     0x2ec0
#define GPU_FE_3D_CAPTURED_CONTEXT_BASE 0x1678
#define GPU_FE_3D_CAPTURED_CONTEXT_LAST 0x169c
#define GPU_FE_3D_COLOR_AUTO_DISABLE_COUNT 0x1674
#define GPU_FE_3D_THREAD_WALKER_BASE   0x0900
#define GPU_FE_3D_THREAD_WALKER_LAST   0x091c
#define GPU_FE_3D_THREAD_WALKER_EXTRA  0x0924
#define GPU_FE_3D_SHADER_PC_STATE      0x085c
#define GPU_FE_3D_SHADER_INSN_PC_STATE 0x101c
#define GPU_FE_3D_SHADER_INSTRUCTION_COUNT 512
#define GPU_FE_3D_SHADER_CONTEXT_BASE  0xc000
#define GPU_FE_3D_SHADER_CONTEXT_COUNT 1024
#define GPU_FE_3D_SHADER_CONTEXT_BLOCKS 2
#define GPU_FE_3D_VERTEX_UNIFORMS_BASE 0x5000
#define GPU_FE_3D_VERTEX_UNIFORMS_COUNT 4
#define GPU_FE_3D_VERTEX_UNIFORMS_SIZE 0x1000
#define GPU_FE_3D_STATE_SPACE_LAST      0x3fffc
#define GPU_FE_3D_PIXEL_ENGINE_BASE    0x1400
#define GPU_FE_3D_PIXEL_ENGINE_COUNT   4
#define GPU_FE_3D_PIXEL_ENGINE_SIZE    0x10
#define GPU_FE_3D_PIXEL_ENGINE_BASE_2  0x1414
#define GPU_FE_3D_PIXEL_ENGINE_COUNT_2 7
#define GPU_FE_3D_PIXEL_ENGINE_SIZE_2  0x1c
#define GPU_FE_3D_COLOR_TARGET_STRIDE  0x1434
#define GPU_FE_3D_PIXEL_ENGINE_BASE_3  0x1454
#define GPU_FE_3D_PIXEL_ENGINE_COUNT_3 3
#define GPU_FE_3D_PIXEL_ENGINE_BASE_4  0x1580
#define GPU_FE_3D_PIXEL_ENGINE_COUNT_4 3
#define GPU_FE_3D_PIXEL_ENGINE_BASE_5  0x14a8
#define GPU_FE_3D_PIXEL_ENGINE_COUNT_5 4
#define GPU_FE_3D_PIXEL_ENGINE_BASE_6  0x1460
#define GPU_FE_3D_PIXEL_ENGINE_COUNT_6 8
#define GPU_FE_3D_COLOR_TARGET_BASE     0x1430
#define GPU_FE_3D_RESOLVE_KICKER        0x1600
#define GPU_FE_3D_RESOLVE_BASE         0x1604
#define GPU_FE_3D_RESOLVE_CONFIG_LINEAR_A8R8G8B8 0x00000606
#define GPU_FE_3D_RESOLVE_CONFIG_TILED_A8R8G8B8  0x00000686
#define GPU_FE_3D_RESOLVE_SOURCE_TILED           (1U << 7)
#define GPU_FE_3D_RESOLVE_SWAP_RB                (1U << 29)
#define GPU_FE_3D_RESOLVE_CONFIG_LINEAR_A8R8G8B8_SWAP_RB \
    (GPU_FE_3D_RESOLVE_SWAP_RB | GPU_FE_3D_RESOLVE_CONFIG_LINEAR_A8R8G8B8)
#define GPU_FE_3D_RESOLVE_CONFIG_CAPTURED \
    (GPU_FE_3D_RESOLVE_SWAP_RB | (6U << 8) | \
     GPU_FE_3D_RESOLVE_SOURCE_TILED | 6U)
#define GPU_FE_3D_RESOLVE_STRIDE_TILING          (1U << 31)
#define GPU_FE_3D_RESOLVE_STRIDE_MULTI           (1U << 30)
#define GPU_FE_3D_RESOLVE_SUPERTILE_BYTES        0x4000
#define GPU_FE_3D_RESOLVE_COUNT        5
#define GPU_FE_3D_RESOLVE_BASE_2       0x1630
#define GPU_FE_3D_RESOLVE_COUNT_2      2
#define GPU_FE_3D_RESOLVE_BASE_3       0x1640
#define GPU_FE_3D_RESOLVE_COUNT_3      4
#define GPU_FE_3D_RESOLVE_EXTRA_CONFIG 0x16a0
#define GPU_FE_3D_RESOLVE_EXTRA_AA_MASK 0x00000003
#define GPU_FE_3D_RESOLVE_EXTRA_ENDIAN_MASK 0x00000300
#define GPU_FE_3D_TILE_STATUS_BASE     0x1658
#define GPU_FE_3D_TILE_STATUS_COUNT    8
#define GPU_FE_3D_TILE_DEPTH_BASE     0x1664
#define GPU_FE_DRAW_INSTANCED_INDEXED (1U << 20)
#define GPU_FE_DRAW_INSTANCED_TRIANGLES (4U << 16)
#define GPU_FE_DRAW_INSTANCED_TRIANGLE_FAN (6U << 16)
#define GPU_FE_DRAW_INSTANCED_MAX_VERTICES 4096
#define GPU_FE_3D_PA_W_CLIP_LIMIT      0x0a2c
#define GPU_FE_3D_MMU_V0_FE_PAGE_TABLE 0x0400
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
#define GPU_FE_3D_STALL_FE_TO_PE_TOKEN ((7U << 8) | 1U)
#define GPU_FE_3D_STALL_FE_TO_PE_TOKEN_ALT ((7U << 8) | 5U)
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
#define GPU_2D_SRC_ROTATION_HEIGHT   0x12b8
#define GPU_2D_ROT_ANGLE             0x12bc
#define GPU_2D_SRC_CONFIG            0x120c
#define GPU_2D_SRC_ORIGIN            0x1210
#define GPU_2D_SRC_COLOR_BG          0x1218
#define GPU_2D_UPLANE_ADDRESS        0x1284
#define GPU_2D_UPLANE_STRIDE         0x1288
#define GPU_2D_VPLANE_ADDRESS        0x128c
#define GPU_2D_VPLANE_STRIDE         0x1290
#define GPU_2D_DEST_COLOR_KEY        0x12c4
#define GPU_2D_PE_TRANSPARENCY       0x12d4
#define GPU_2D_SRC_COLOR_KEY_HIGH    0x12dc
#define GPU_2D_DEST_COLOR_KEY_HIGH   0x12e0
#define GPU_2D_DEST_ROTATION_CONFIG  0x1230
#define GPU_2D_DEST_ROTATION_HEIGHT  0x12b4
#define GPU_2D_STRETCH_FACTOR_LOW    0x1220
#define GPU_2D_STRETCH_FACTOR_HIGH   0x1224
#define GPU_2D_VR_CONFIG             0x1294
#define GPU_2D_VR_SOURCE_IMAGE_LOW   0x1298
#define GPU_2D_VR_SOURCE_IMAGE_HIGH  0x129c
#define GPU_2D_VR_SOURCE_ORIGIN_LOW  0x12a0
#define GPU_2D_VR_SOURCE_ORIGIN_HIGH 0x12a4
#define GPU_2D_VR_TARGET_WINDOW_LOW  0x12a8
#define GPU_2D_VR_TARGET_WINDOW_HIGH 0x12ac
#define GPU_2D_VR_CONFIG_EX          0x12e4
#define GPU_2D_FILTER_KERNEL_BASE   0x1800
#define GPU_2D_FILTER_KERNEL_ROWS   17
#define GPU_2D_FILTER_KERNEL_TAPS   9
#define GPU_2D_FILTER_KERNEL_END    \
    (GPU_2D_FILTER_KERNEL_BASE + 77 * sizeof(uint32_t))
#define GPU_2D_ROP                   0x125c
#define GPU_2D_CLIP_TOP_LEFT         0x1260
#define GPU_2D_CLIP_BOTTOM_RIGHT     0x1264
#define GPU_2D_CLEAR_BYTE_MASK       0x1268
#define GPU_2D_CONFIG                0x126c
#define GPU_2D_CLEAR_PIXEL_LOW       0x1270
#define GPU_2D_CLEAR_PIXEL_HIGH      0x1274
#define GPU_2D_ALPHA_CONTROL         0x127c
#define GPU_2D_ALPHA_MODES           0x1280
#define GPU_2D_COLOR_MULTIPLY_MODES  0x12d0
#define GPU_2D_PE_CONTROL            0x12d8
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
#define GPU_2D_FORMAT_YV12            15
#define GPU_2D_FORMAT_YUY2            7
#define GPU_2D_FORMAT_UYVY            8
#define GPU_2D_ROT_ANGLE_SRC_180      5
#define GPU_2D_ROTATION_ENABLE        (1U << 16)
#define GPU_2D_COMMAND_SHIFT         12
#define GPU_2D_COMMAND_MASK          0xf
#define GPU_2D_CLEAR_COMMAND         0
#define GPU_2D_LINE_COMMAND          1
#define GPU_2D_BIT_BLT_COMMAND       2
#define GPU_2D_STRETCH_BLT_COMMAND   4
#define GPU_2D_HOR_FILTER_BLT_COMMAND 5
#define GPU_2D_VER_FILTER_BLT_COMMAND 6
#define GPU_2D_HOR_FILTER_ROP        0x0030cccc
#define GPU_2D_ROP2_PATTERN_COPY     0x0c
#define GPU_2D_ROP2_SOURCE_COPY      ((1U << 20) | 0x0c)
#define GPU_2D_ALPHA_SRC_OVER        ((1U << 24) | (3U << 28))
#define GPU_2D_COLOR_SRC_PREMULTIPLY 1U
#define GPU_2D_MAX_RECTS             255
#define GPU_2D_MAX_PIXELS            65536
#define GPU_2D_WRITE_BUFFER_SIZE     4096
#define GPU_PROBE_REG_COUNT   22
#define GPU_FE_3D_FLUSH_CACHE_DEPTH   (1U << 0)
#define GPU_FE_3D_FLUSH_CACHE_COLOR   (1U << 1)
#define GPU_FE_3D_FLUSH_CACHE_TEXTURE (1U << 2)
#define IMX6_GPU_TEXTURE_CACHE_LINES 32
#define IMX6_GPU_TEXTURE_CACHE_LINE_BYTES 64
#define IMX6_GPU_FRAGMENT_CACHE_LINES 16
#define IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES 64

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
    [13] = "CHIP_MINOR_FEATURES1",
    [14] = "CHIP_MINOR_FEATURES2",
    [15] = "CHIP_MINOR_FEATURES3",
    [16] = "CHIP_MINOR_FEATURES4",
    [17] = "CHIP_MINOR_FEATURES5",
    [18] = "CHIP_SPECS0",
    [19] = "CHIP_SPECS1",
    [20] = "CHIP_SPECS2",
    [21] = "CHIP_SPECS3",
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
    GPU_PROBE_CHIP_MINOR1,
    GPU_PROBE_CHIP_MINOR2,
    GPU_PROBE_CHIP_MINOR3,
    GPU_PROBE_CHIP_MINOR4,
    GPU_PROBE_CHIP_MINOR5,
    GPU_PROBE_CHIP_SPECS0,
    GPU_PROBE_CHIP_SPECS1,
    GPU_PROBE_CHIP_SPECS2,
    GPU_PROBE_CHIP_SPECS3,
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
    [GPU_PROBE_CHIP_MINOR1] = GPU_REG_CHIP_MINOR1,
    [GPU_PROBE_CHIP_MINOR2] = GPU_REG_CHIP_MINOR2,
    [GPU_PROBE_CHIP_MINOR3] = GPU_REG_CHIP_MINOR3,
    [GPU_PROBE_CHIP_MINOR4] = GPU_REG_CHIP_MINOR4,
    [GPU_PROBE_CHIP_MINOR5] = GPU_REG_CHIP_MINOR5,
    [GPU_PROBE_CHIP_SPECS0] = GPU_REG_CHIP_SPECS0,
    [GPU_PROBE_CHIP_SPECS1] = GPU_REG_CHIP_SPECS1,
    [GPU_PROBE_CHIP_SPECS2] = GPU_REG_CHIP_SPECS2,
    [GPU_PROBE_CHIP_SPECS3] = GPU_REG_CHIP_SPECS3,
};

typedef struct IMX6GPUCore {
    struct IMX6GPUState *parent;
    unsigned int index;
    MemoryRegion iomem;
    Clock *core_clock;
    uint64_t render_submission_raster_pixels;
    uint64_t render_submission_shader_steps;
} IMX6GPUCore;

typedef struct IMX6GPUTextureCacheLine {
    hwaddr address;
    bool valid;
    uint8_t data[IMX6_GPU_TEXTURE_CACHE_LINE_BYTES];
} IMX6GPUTextureCacheLine;

struct IMX6GPUState {
    SysBusDevice parent_obj;

    IMX6GPUCore core[2];
    uint32_t regs[2][IMX6_GPU_REG_COUNT];
    uint32_t gc880_context_state[IMX6_GPU_GC880_CONTEXT_SIZE / 4];
    bool gc880_occlusion_query_active;
    uint64_t gc880_occlusion_query_samples;
    IMX6GPUTextureCacheLine gc880_texture_cache[IMX6_GPU_TEXTURE_CACHE_LINES];
    uint64_t gc880_color_cache_address[IMX6_GPU_FRAGMENT_CACHE_LINES];
    uint64_t gc880_depth_cache_address[IMX6_GPU_FRAGMENT_CACHE_LINES];
    uint32_t gc880_color_cache_valid;
    uint32_t gc880_color_cache_dirty;
    uint32_t gc880_color_cache_replace;
    uint32_t gc880_depth_cache_valid;
    uint32_t gc880_depth_cache_dirty;
    uint32_t gc880_depth_cache_replace;
    uint8_t gc880_color_cache_data[IMX6_GPU_FRAGMENT_CACHE_LINES *
                                   IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES];
    uint8_t gc880_depth_cache_data[IMX6_GPU_FRAGMENT_CACHE_LINES *
                                   IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES];
    uint8_t fe_wait_parked[2];
    QEMUTimer *fe_poll_timer[2];
    bool domain_powered;
    RegisterInfo probe_regs[2][GPU_PROBE_REG_COUNT];
    RegisterAccessInfo probe_access[2][GPU_PROBE_REG_COUNT];
    qemu_irq irq[2];
};

static int imx6_gpu_probe_reg_index(hwaddr offset);
static void imx6_gpu_set_fe_dma_address(IMX6GPUCore *core, uint32_t address);
static void imx6_gpu_run_fe(IMX6GPUCore *core, uint32_t control);
static void imx6_gpu_update_irq(IMX6GPUCore *core);
static bool imx6_gpu_fetch_word(hwaddr address, uint32_t *value);
static bool imx6_gpu_gc880_flush_fragment_cache(IMX6GPUCore *core,
                                                bool depth);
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

static void imx6_gpu_set_fe_dma_address(IMX6GPUCore *core, uint32_t address)
{
    IMX6GPUState *s = core->parent;

    s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / sizeof(uint32_t)] = address;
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
        uint32_t page_table =
            regs[GPU_FE_3D_MMU_V0_FE_PAGE_TABLE / sizeof(uint32_t)];

        /* MMU v0 keeps physical addresses below 2 GiB untranslated. */
        if (page_table && (address & 0x80000000)) {
            uint32_t pte;
            uint32_t page_index = (address & 0x7ffff000) >> 12;
            hwaddr pte_address = (hwaddr)page_table +
                                 (hwaddr)page_index * sizeof(uint32_t);

            if ((page_table & 0xfff) ||
                !imx6_gpu_fetch_word(pte_address, &pte) || (pte & 0xfff)) {
                return false;
            }
            *physical = (pte & GPU_MMU_PAGE_MASK) | (address & 0xfff);
            return true;
        }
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

static bool imx6_gpu_gc880_texture_state(hwaddr offset, uint32_t value)
{
    hwaddr base;

    (void)value;

    if (offset >= GPU_FE_3D_CAPTURED_CONTEXT_BASE &&
        offset <= GPU_FE_3D_CAPTURED_CONTEXT_LAST &&
        (offset & 3) == 0) {
        return value == 0;
    }
    if (offset >= GPU_FE_3D_THREAD_WALKER_BASE &&
        offset <= GPU_FE_3D_THREAD_WALKER_LAST && (offset & 3) == 0) {
        return value == 0;
    }
    if (offset == GPU_FE_3D_THREAD_WALKER_EXTRA) {
        return value == 0;
    }

    if (offset >= GPU_FE_3D_TEXTURE_LOD_BASE &&
        offset <= GPU_FE_3D_TEXTURE_LOD_LAST &&
        (offset - GPU_FE_3D_TEXTURE_LOD_BASE) %
            GPU_FE_3D_TEXTURE_STRIDE == 0) {
        return true;
    }

    if (offset >= GPU_FE_3D_TEXTURE_STATE_BASE &&
        offset < GPU_FE_3D_TEXTURE_STATE_LAST +
                 GPU_FE_3D_TEXTURE_STATE_COUNT * sizeof(uint32_t)) {
        base = GPU_FE_3D_TEXTURE_STATE_BASE +
               ((offset - GPU_FE_3D_TEXTURE_STATE_BASE) /
                GPU_FE_3D_TEXTURE_STRIDE) * GPU_FE_3D_TEXTURE_STRIDE;
    } else if (offset >= GPU_FE_3D_TEXTURE_HINT_BASE &&
               offset < GPU_FE_3D_TEXTURE_HINT_LAST +
                        GPU_FE_3D_TEXTURE_STATE_COUNT * sizeof(uint32_t)) {
        base = GPU_FE_3D_TEXTURE_HINT_BASE +
               ((offset - GPU_FE_3D_TEXTURE_HINT_BASE) /
                GPU_FE_3D_TEXTURE_STRIDE) * GPU_FE_3D_TEXTURE_STRIDE;
    } else {
        return false;
    }

    if (offset < base ||
        offset >= base + GPU_FE_3D_TEXTURE_STATE_COUNT * sizeof(uint32_t)) {
        return false;
    }

    return true;
}

static bool imx6_gpu_gc880_texture_state_block(hwaddr offset,
                                               uint32_t count)
{
    bool texture_state =
        offset >= GPU_FE_3D_TEXTURE_STATE_BASE &&
        offset <= GPU_FE_3D_TEXTURE_STATE_LAST &&
        (offset - GPU_FE_3D_TEXTURE_STATE_BASE) %
            GPU_FE_3D_TEXTURE_STRIDE == 0;
    bool texture_hint =
        offset >= GPU_FE_3D_TEXTURE_HINT_BASE &&
        offset <= GPU_FE_3D_TEXTURE_HINT_LAST &&
        (offset - GPU_FE_3D_TEXTURE_HINT_BASE) %
            GPU_FE_3D_TEXTURE_STRIDE == 0;
    bool texture_lod =
        offset >= GPU_FE_3D_TEXTURE_LOD_BASE &&
        offset <= GPU_FE_3D_TEXTURE_LOD_LAST &&
        (offset - GPU_FE_3D_TEXTURE_LOD_BASE) %
            GPU_FE_3D_TEXTURE_STRIDE == 0;

    return (count == GPU_FE_3D_TEXTURE_STATE_COUNT &&
            (texture_state || texture_hint)) ||
           (count == 1 && texture_lod);
}

static bool imx6_gpu_gc880_resolve_dma(IMX6GPUCore *core, uint32_t address,
                                       uint8_t *buffer, size_t length,
                                       bool write)
{
    while (length) {
        hwaddr physical;
        size_t chunk = MIN(length, 0x1000 - (address & 0xfff));
        MemTxResult result;

        if (!imx6_gpu_gc880_translate(core, address, &physical)) {
            return false;
        }
        result = write ?
            address_space_write(&address_space_memory, physical,
                                MEMTXATTRS_UNSPECIFIED, buffer, chunk) :
            address_space_read(&address_space_memory, physical,
                               MEMTXATTRS_UNSPECIFIED, buffer, chunk);
        if (result != MEMTX_OK) {
            return false;
        }
        address += chunk;
        buffer += chunk;
        length -= chunk;
    }
    return true;
}

typedef enum IMX6GPUSurfaceLayout {
    IMX6_GPU_SURFACE_TILED,
    IMX6_GPU_SURFACE_SUPERTILED,
    IMX6_GPU_SURFACE_LINEAR,
} IMX6GPUSurfaceLayout;

static bool imx6_gpu_render_surface_address(uint32_t base, uint32_t stride,
                                            uint32_t width, uint32_t x,
                                            uint32_t y,
                                            uint32_t bytes_per_pixel,
                                            IMX6GPUSurfaceLayout layout,
                                            hwaddr *address);

static bool imx6_gpu_gc880_resolve(IMX6GPUCore *core)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t config = regs[GPU_FE_3D_RESOLVE_BASE / 4];
    uint32_t source = regs[(GPU_FE_3D_RESOLVE_BASE + 4) / 4];
    uint32_t source_stride = regs[(GPU_FE_3D_RESOLVE_BASE + 8) / 4];
    uint32_t dest = regs[(GPU_FE_3D_RESOLVE_BASE + 12) / 4];
    uint32_t dest_stride = regs[(GPU_FE_3D_RESOLVE_BASE + 16) / 4];
    uint32_t clear_control = regs[0x163c / 4];
    uint32_t extra_config = regs[GPU_FE_3D_RESOLVE_EXTRA_CONFIG / 4];
    uint32_t clear_mode = (clear_control >> 16) & 3;
    uint32_t clear_mask = clear_control & 0xffff;
    /* CHIP_SPECS0 encodes zero pixelPipes; the HAL falls back to one. */
    uint32_t fill = regs[GPU_FE_3D_RESOLVE_BASE_3 / 4];
    uint32_t size = regs[0x1620 / 4];
    uint32_t width = size & 0xffff;
    uint32_t height = size >> 16;
    uint64_t row_bytes = (uint64_t)width * 4;
    uint64_t source_bytes = 0, last_source, last_dest;
    bool tiled_source = config ==
                        GPU_FE_3D_RESOLVE_CONFIG_TILED_A8R8G8B8 &&
                        clear_mode == 0;
    bool supertiled_source = config == GPU_FE_3D_RESOLVE_CONFIG_CAPTURED &&
                             clear_mode == 0 &&
                             source_stride ==
                             (GPU_FE_3D_RESOLVE_STRIDE_TILING |
                              GPU_FE_3D_RESOLVE_SUPERTILE_BYTES);
    bool linear_source =
        (config & ~GPU_FE_3D_RESOLVE_SWAP_RB) ==
        GPU_FE_3D_RESOLVE_CONFIG_LINEAR_A8R8G8B8;
    bool captured_clear = config == GPU_FE_3D_RESOLVE_CONFIG_CAPTURED &&
                          clear_mode == 1;
    uint64_t tiled_row_pitch = 0;
    g_autofree uint8_t *row = NULL;
    g_autofree uint8_t *source_image = NULL;
    g_autofree uint8_t *tiled_image = NULL;

    if (tiled_source) {
        uint64_t minimum_pitch = (uint64_t)width * 16;

        if (source_stride == minimum_pitch) {
            tiled_row_pitch = source_stride;
        } else if (width == 704 && height == 152 &&
                   source_stride == 0x0c00 && dest_stride == 0x0c00) {
            tiled_row_pitch = (uint64_t)source_stride * 4;
        }
    }

    if ((!linear_source && !tiled_source && !supertiled_source &&
         !captured_clear) ||
        !width || !height ||
        (uint64_t)width * height > (1U << 20) ||
        (extra_config != 0 && extra_config != 0x00100000) ||
        ((tiled_source || supertiled_source) &&
         extra_config != 0x00100000) ||
        (extra_config & (GPU_FE_3D_RESOLVE_EXTRA_AA_MASK |
                         GPU_FE_3D_RESOLVE_EXTRA_ENDIAN_MASK)) ||
        row_bytes > UINT32_MAX || dest_stride < row_bytes || (dest & 3) ||
        (dest_stride & (GPU_FE_3D_RESOLVE_STRIDE_TILING |
                        GPU_FE_3D_RESOLVE_STRIDE_MULTI)) ||
        (clear_mode == 0 && clear_control != 0) ||
        (linear_source && clear_mode == 0 &&
         (source_stride < row_bytes ||
          (source_stride & (GPU_FE_3D_RESOLVE_STRIDE_TILING |
                            GPU_FE_3D_RESOLVE_STRIDE_MULTI)) ||
          (source & 3))) ||
        (tiled_source &&
         (source & 3 ||
          !tiled_row_pitch ||
          (width & 15) || (height & 3) || (tiled_row_pitch & 63))) ||
        (supertiled_source &&
         (source & 3 || width != 1024 || height != 600)) ||
        (clear_mode != 0 &&
         ((!linear_source && !captured_clear) || clear_mask != 0xffff))) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported GC880 resolve setup "
                      "config=0x%08x source=0x%08x source-stride=0x%08x "
                      "dest=0x%08x dest-stride=0x%08x size=0x%08x "
                      "clear=0x%08x extra=0x%08x\n",
                      config, source, source_stride, dest, dest_stride,
                      size, clear_control, extra_config);
        return false;
    }
    if (linear_source && clear_mode == 0) {
        source_bytes = (uint64_t)(height - 1) * source_stride + row_bytes;
    } else if (tiled_source) {
        source_bytes = tiled_row_pitch * DIV_ROUND_UP(height, 4);
    } else if (supertiled_source) {
        source_bytes = (uint64_t)DIV_ROUND_UP(width, 64) *
                       DIV_ROUND_UP(height, 64) *
                       GPU_FE_3D_RESOLVE_SUPERTILE_BYTES;
    }
    last_source = (uint64_t)source + source_bytes;
    last_dest = (uint64_t)dest + (uint64_t)(height - 1) *
                dest_stride + row_bytes;
    if ((clear_mode == 0 && last_source > (uint64_t)UINT32_MAX + 1) ||
        last_dest > (uint64_t)UINT32_MAX + 1) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC880 resolve range wraps 32-bit address space\n");
        return false;
    }
    if (clear_mode == 0) {
        /* Snapshot source data before writes so aliases remain safe. */
        source_image = g_malloc(row_bytes * height);
        if (tiled_source || supertiled_source) {
            tiled_image = g_malloc(source_bytes);
            if (!imx6_gpu_gc880_resolve_dma(core, source, tiled_image,
                                             source_bytes, false)) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC880 resolve source DMA failed\n");
                return false;
            }
            for (uint32_t y = 0; y < height; y++) {
                for (uint32_t x = 0; x < width; x++) {
                    hwaddr pixel_address;
                    uint64_t source_offset;
                    uint8_t *pixel = source_image +
                                     ((uint64_t)y * width + x) * 4;

                    if (tiled_source) {
                        uint32_t tiles_per_row = tiled_row_pitch / 64;
                        uint64_t tiled_offset = (uint64_t)(y / 4) *
                                                tiled_row_pitch +
                                                (uint64_t)(x / 4) * 64 +
                                                ((y & 3) * 4 + (x & 3)) * 4;

                        if (x / 4 >= tiles_per_row ||
                            tiled_offset + 4 > source_bytes) {
                            qemu_log_mask(LOG_GUEST_ERROR,
                                          "imx6-gpu: invalid GC880 tiled source\n");
                            return false;
                        }
                        pixel_address = source + tiled_offset;
                    } else if (!imx6_gpu_render_surface_address(
                                   source,
                                   GPU_FE_3D_RESOLVE_SUPERTILE_BYTES,
                                   width, x, y, 4,
                                   IMX6_GPU_SURFACE_SUPERTILED,
                                   &pixel_address)) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: invalid GC880 tiled source\n");
                        return false;
                    }
                    source_offset = pixel_address - source;
                    if (source_offset + 4 > source_bytes) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: GC880 tiled source exceeds surface\n");
                        return false;
                    }
                    if (config & GPU_FE_3D_RESOLVE_SWAP_RB) {
                        pixel[0] = tiled_image[source_offset + 2];
                        pixel[1] = tiled_image[source_offset + 1];
                        pixel[2] = tiled_image[source_offset];
                        pixel[3] = tiled_image[source_offset + 3];
                    } else {
                        memcpy(pixel, tiled_image + source_offset, 4);
                    }
                }
            }
        } else {
            for (uint32_t y = 0; y < height; y++) {
                uint32_t source_row = source + y * source_stride;

                if (!imx6_gpu_gc880_resolve_dma(core, source_row,
                                                 source_image + y * row_bytes,
                                                 row_bytes, false)) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC880 resolve source DMA failed\n");
                    return false;
                }
                if (config & GPU_FE_3D_RESOLVE_SWAP_RB) {
                    for (uint32_t x = 0; x < width; x++) {
                        uint8_t *pixel = source_image +
                                         ((uint64_t)y * width + x) * 4;
                        uint8_t low_channel = pixel[0];

                        pixel[0] = pixel[2];
                        pixel[2] = low_channel;
                    }
                }
            }
        }
    } else {
        row = g_malloc(row_bytes);
        for (uint32_t x = 0; x < width; x++) {
            stl_le_p(row + x * 4, fill);
        }
    }
    for (uint32_t y = 0; y < height; y++) {
        uint32_t dest_row = dest + y * dest_stride;
        uint8_t *pixels = clear_mode == 0 ?
                          source_image + y * row_bytes : row;

        if (!imx6_gpu_gc880_resolve_dma(core, dest_row, pixels, row_bytes,
                                        true)) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC880 resolve DMA failed\n");
            return false;
        }
    }
    return true;
}

static bool imx6_gpu_gc880_vertex_stream_value_valid(hwaddr offset,
                                                      uint32_t value)
{
    if (offset >= GPU_FE_3D_CONTEXT_STATE_1A0 &&
        offset < GPU_FE_3D_CONTEXT_STATE_1A8) {
        return !(value & 3);
    }
    return offset >= GPU_FE_3D_CONTEXT_STATE_1A8 &&
           offset < GPU_FE_3D_CONTEXT_STATE_1A8 + 8 * sizeof(uint32_t) &&
           !(value & ~0xffU);
}

static bool imx6_gpu_gc880_vertex_element_value_valid(uint32_t value)
{
    uint32_t type = value & 0xf;
    uint32_t endian = (value >> 4) & 3;
    uint32_t stream = (value >> 8) & 7;
    uint32_t number = (value >> 12) & 3;
    uint32_t components = number ? number : 4;
    uint32_t normalize = (value >> 14) & 3;
    uint32_t start = (value >> 16) & 0xff;
    uint32_t end = (value >> 24) & 0xff;
    uint32_t bytes_per_component;

    if ((type != 1 && type != 8) || endian || stream >= 8 ||
        (type == 8 && normalize) ||
        (type == 1 && normalize != 0 && normalize != 2)) {
        return false;
    }
    bytes_per_component = type == 8 ? sizeof(uint32_t) : sizeof(uint8_t);
    return end >= start + components * bytes_per_component;
}

static bool imx6_gpu_gc880_pa_viewport_width_valid(uint32_t value)
{
    float parameter;
    double viewport_width;

    if (!value) {
        return true;
    }
    /*
     * The captured device uses PA state 0x0a80=0x388570af and
     * 0x38899133. The Etnaviv register map labels 0x0a80 unknown, so retain
     * these observed words as opaque state instead of applying the bounded
     * width-derived policy.
     */
    if (value == 0x388570af || value == 0x38899133) {
        return true;
    }
    memcpy(&parameter, &value, sizeof(parameter));
    if (!isfinite(parameter) || parameter <= 0.0f) {
        return false;
    }

    /* Captured GC880 state scales with viewport width. */
    viewport_width = parameter * (100000000.0 / 5.96337734375);
    return viewport_width >= 1.0 && viewport_width <= 1024.0 &&
           fabs(viewport_width - round(viewport_width)) < 0.01;
}

static bool imx6_gpu_gc880_clip_bound_valid(uint32_t value,
                                            bool allow_unbounded)
{
    if (!value || (allow_unbounded &&
                   value == GPU_FE_3D_SCISSOR_UNBOUNDED)) {
        return true;
    }
    return !(value & 0x80000000) && value <= GPU_FE_3D_SCISSOR_MAX_BOUND;
}

static bool imx6_gpu_gc880_load_state(IMX6GPUCore *core, hwaddr offset,
                                      uint32_t value,
                                      bool vertex_uniform_vector,
                                      bool vertex_uniform_scalar,
                                      bool context_180_captured_setup,
                                      bool context_191_restore_setup,
                                      bool context_191_captured_setup,
                                      bool vertex_stream_setup,
                                      bool context_1a0_captured_setup,
                                      bool context_1a8_captured_setup)
{
    IMX6GPUState *s = core->parent;
    bool depth_range_register = offset == 0x1404 || offset == 0x1408 ||
                                offset == 0x140c;
    bool depth_range_value = depth_range_register && value == 0x3f800000;
    bool depth_normalize_value = offset == 0x140c &&
                                 value == 0x4b7fffff;
    bool valid_depth_value = depth_range_value || depth_normalize_value;
    bool blend_state = offset == 0x1420 || offset == 0x1424 ||
                       offset == 0x1428 || offset == 0x142c ||
                       offset == 0x1418 || offset == 0x141c;
    bool aligned_depth_stride = offset == 0x1414 && !(value & 0xf);

    if (offset >= GPU_FE_3D_PIXEL_ENGINE_BASE &&
        offset < GPU_FE_3D_PIXEL_ENGINE_BASE +
                 GPU_FE_3D_PIXEL_ENGINE_SIZE &&
        value && offset != 0x1400 && !valid_depth_value) {
        return false;
    }
    if (offset >= GPU_FE_3D_PIXEL_ENGINE_BASE_2 &&
        offset < GPU_FE_3D_PIXEL_ENGINE_BASE_2 +
                 GPU_FE_3D_PIXEL_ENGINE_SIZE_2 &&
        value && !blend_state && !aligned_depth_stride) {
        return false;
    }
    if (((offset == 0x1410 || offset == 0x1460 || offset == 0x1480) &&
         (value & 0x3f)) ||
        (offset == 0x1414 && (value & 0xf))) {
        return false;
    }

    /* The captured stream clears the final word in the 256 KiB state space. */
    if (offset == GPU_FE_3D_STATE_SPACE_LAST) {
        if (value) {
            return false;
        }
        trace_imx6_gpu_register_write(core->index, offset, value);
        return true;
    }

    if (offset >= IMX6_GPU_CORE_SIZE) {
        bool shader_context =
            offset >= GPU_FE_3D_SHADER_CONTEXT_BASE &&
            offset < GPU_FE_3D_SHADER_CONTEXT_BASE +
                     GPU_FE_3D_SHADER_CONTEXT_BLOCKS *
                     GPU_FE_3D_SHADER_CONTEXT_COUNT * sizeof(uint32_t);
        bool uniform_context =
            (offset >= 0x5000 && offset < 0x6000) ||
            (offset >= 0x7000 && offset < 0x8000);
        bool vertex_uniform = vertex_uniform_vector &&
            offset >= GPU_FE_3D_VERTEX_UNIFORMS_BASE &&
            offset < GPU_FE_3D_VERTEX_UNIFORMS_BASE +
                     GPU_FE_3D_VERTEX_UNIFORMS_SIZE;
        bool captured_uniform_scalar = vertex_uniform_scalar &&
            offset >= GPU_FE_3D_VERTEX_UNIFORMS_BASE &&
            offset < GPU_FE_3D_VERTEX_UNIFORMS_BASE +
                     GPU_FE_3D_VERTEX_UNIFORMS_SIZE;
        bool pixel_uniform_scalar = vertex_uniform_scalar &&
            offset >= 0x7000 && offset < 0x8000;
        if ((!shader_context && !uniform_context) ||
            (!shader_context && !vertex_uniform &&
             !(uniform_context && !vertex_uniform_scalar) && value != 0 &&
             !captured_uniform_scalar && !pixel_uniform_scalar)) {
            return false;
        }
        s->gc880_context_state[offset / sizeof(uint32_t)] = value;
        trace_imx6_gpu_register_write(core->index, offset, value);
        return true;
    }

    if (imx6_gpu_gc880_texture_state(offset, value)) {
        goto store;
    }
    if (context_180_captured_setup &&
        offset >= GPU_FE_3D_CONTEXT_STATE_180 &&
        offset < GPU_FE_3D_CONTEXT_STATE_180 +
                 GPU_FE_3D_CONTEXT_STATE_180_CAPTURED_COUNT *
                 sizeof(uint32_t)) {
        goto store;
    }
    if (context_191_captured_setup &&
        offset >= GPU_FE_3D_CONTEXT_STATE_191 &&
        offset < GPU_FE_3D_CONTEXT_STATE_191 +
                 GPU_FE_3D_CONTEXT_STATE_191_CAPTURED_COUNT *
                 sizeof(uint32_t)) {
        goto store;
    }
    if (context_191_restore_setup &&
        offset >= GPU_FE_3D_CONTEXT_STATE_191 &&
        offset < GPU_FE_3D_CONTEXT_STATE_191 +
                 GPU_FE_3D_CONTEXT_STATE_191_RESTORE_COUNT *
                 sizeof(uint32_t)) {
        if ((offset == GPU_FE_3D_CONTEXT_STATE_191 && (value & 1)) ||
            (offset == GPU_FE_3D_CONTEXT_STATE_191 + sizeof(uint32_t) &&
             value != 1 &&
             !(value == 0 &&
               s->regs[core->index][GPU_FE_3D_CONTEXT_STATE_191 /
                                     sizeof(uint32_t)] == 0)) ||
            (offset >= GPU_FE_3D_CONTEXT_STATE_191 + 2 * sizeof(uint32_t) &&
             value != 0)) {
            return false;
        }
        goto store;
    }
    if (vertex_stream_setup &&
        offset >= GPU_FE_3D_CONTEXT_STATE_1A0 &&
        offset < GPU_FE_3D_CONTEXT_STATE_1A8 + 8 * sizeof(uint32_t)) {
        if (!imx6_gpu_gc880_vertex_stream_value_valid(offset, value)) {
            return false;
        }
        goto store;
    }
    if (context_1a0_captured_setup &&
        offset >= GPU_FE_3D_CONTEXT_STATE_1A0 &&
        offset < GPU_FE_3D_CONTEXT_STATE_1A0 + 2 * sizeof(uint32_t)) {
        goto store;
    }
    if (context_1a8_captured_setup &&
        offset >= GPU_FE_3D_CONTEXT_STATE_1A8 &&
        offset < GPU_FE_3D_CONTEXT_STATE_1A8 + 2 * sizeof(uint32_t)) {
        uint32_t first = s->regs[core->index]
            [GPU_FE_3D_CONTEXT_STATE_1A8 / sizeof(uint32_t)];
        bool valid_first = value == 0x14 || value == 0x10 ||
                           value == 0xc || value == 0x8;
        bool valid_second = (first == 0x14 && value == 0x4) ||
                            (first == 0x8 && value == 0x8) ||
                            ((first == 0x10 || first == 0xc) && value == 0x4);

        if (offset == GPU_FE_3D_CONTEXT_STATE_1A8 ? !valid_first :
                                                    !valid_second) {
            return false;
        }
        goto store;
    }
    if (offset >= GPU_FE_3D_PIXEL_ENGINE_BASE &&
        offset < GPU_FE_3D_PIXEL_ENGINE_BASE +
                 GPU_FE_3D_PIXEL_ENGINE_SIZE &&
        offset != 0x1400 && !depth_range_register) {
        goto store;
    }
    if (offset >= GPU_FE_3D_PIXEL_ENGINE_BASE_2 &&
        offset < GPU_FE_3D_PIXEL_ENGINE_BASE_2 +
                 GPU_FE_3D_PIXEL_ENGINE_SIZE_2 &&
        !blend_state && offset != 0x1414) {
        /* The captured glyph draw configures the blend registers here. */
        goto store;
    }
    if (offset == GPU_FE_3D_COLOR_TARGET_STRIDE) {
        /* Zero clears the context field; active strides are 16-byte aligned. */
        if (value && (value & 0xf)) {
            return false;
        }
        goto store;
    }

    switch (offset) {
    case 0x3824: /* OCCLUSION_QUERY_ADDR */
        if (!value || (value & (sizeof(uint64_t) - 1))) {
            return false;
        }
        s->gc880_occlusion_query_active = true;
        s->gc880_occlusion_query_samples = 0;
        break;
    case 0x3830: /* OCCLUSION_QUERY_CONTROL */
        if (s->gc880_occlusion_query_active) {
            uint8_t result[sizeof(uint64_t)];
            hwaddr physical;

            if (!imx6_gpu_gc880_translate(core,
                    s->regs[core->index][0x3824 / sizeof(uint32_t)],
                    &physical)) {
                return false;
            }
            stq_le_p(result, s->gc880_occlusion_query_samples);
            if (address_space_write(&address_space_memory, physical,
                                    MEMTXATTRS_UNSPECIFIED, result,
                                    sizeof(result)) != MEMTX_OK) {
                return false;
            }
            s->gc880_occlusion_query_active = false;
        }
        break;
    case GPU_FE_3D_RESOLVE_KICKER:
        if ((value & 1) && !imx6_gpu_gc880_resolve(core)) {
            return false;
        }
        break;
    case GPU_FE_EVENT_STATE_OFFSET:
        return imx6_gpu_event(core, value);
    case GPU_FE_3D_MMU_SAFE_ADDRESS:
        if (value & 0x3f) {
            return false;
        }
        break;
    case GPU_FE_3D_RASTER_ZERO_STATE_20:
        if (value != 0 && value != 0x00001000 &&
            value != 0x00007000) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_ZERO_SETUP_1:
        if (value != 0 && value != 0x3f800000) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_LINE_WIDTH:
        if (value != 0 && value != 0x3f000000) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_WIDE_LINE_WIDTH0:
    case GPU_FE_3D_PA_WIDE_LINE_WIDTH1:
        if (value != 0 && value != 0x3f000000) {
            return false;
        }
        break;
    case GPU_FE_3D_MMU_CONFIGURATION:
        if (value & 0xfff) {
            return false;
        }
        break;
    case GPU_FE_3D_MMU_FLUSH:
        /* Every access is page-walked, so this model has no TLB to flush. */
        if (value & ~0x1f) {
            return false;
        }
        break;
    case GPU_FE_3D_PIPE_SELECT:
        if (value > 1) {
            return false;
        }
        break;
    case GPU_FE_3D_FLUSH_CACHE:
        if (value & ~0x7f) {
            return false;
        }
        if ((value & GPU_FE_3D_FLUSH_CACHE_DEPTH) &&
            !imx6_gpu_gc880_flush_fragment_cache(core, true)) {
            return false;
        }
        if ((value & GPU_FE_3D_FLUSH_CACHE_COLOR) &&
            !imx6_gpu_gc880_flush_fragment_cache(core, false)) {
            return false;
        }
        if (value & GPU_FE_3D_FLUSH_CACHE_TEXTURE) {
            for (unsigned int i = 0;
                 i < IMX6_GPU_TEXTURE_CACHE_LINES; i++) {
                s->gc880_texture_cache[i].valid = false;
            }
        }
        break;
    case GPU_FE_3D_VERTEX_ELEMENT_CONFIG:
        if (value != 1 &&
            value != (1 | GPU_FE_3D_VERTEX_ELEMENT_CONFIG_REUSE)) {
            return false;
        }
        break;
    case GPU_FE_3D_VERTEX_ELEMENT_CONFIG + 4:
        if (value) {
            return false;
        }
        break;
    case GPU_FE_3D_VERTEX_ELEMENT_CONFIG + 12:
        if (value != 0 && value != 4) {
            return false;
        }
        break;
    case GPU_FE_3D_CAPTURED_GLOBAL_STATE_381C:
        if (value != 0 && value != 4) {
            return false;
        }
        break;
    case GPU_FE_3D_VARYING_COMPONENT_USE:
    case GPU_FE_3D_VARYING_COMPONENT_USE + 4:
    case GPU_FE_3D_UNKNOWN_STATE_3834:
    case GPU_FE_3D_UNKNOWN_STATE_3854:
        if (value) {
            return false;
        }
        break;
    case GPU_FE_3D_UNKNOWN_STATE_3834 + 4:
        /* Captured GC880 context value; the register meaning is unknown. */
        if (value != 0 && value != 0x80000000 &&
            value != 0x48000000) {
            return false;
        }
        break;
    case GPU_FE_3D_API_MODE:
        /* The captured stream selects OpenGL (mode 0). */
        if (value != 0) {
            return false;
        }
        break;
    case GPU_FE_3D_CONTEXT_STATE_19D:
        if (value != 0 && value != 0x0000ffff) {
            return false;
        }
        break;
    case GPU_FE_3D_DECODE_SELECT:
    case GPU_FE_3D_SHADER_PC_STATE:
        if (offset == GPU_FE_3D_SHADER_PC_STATE) {
            uint32_t first = value & 0xffff;
            uint32_t last = value >> 16;

            /*
             * GC880 RANGE selects an inclusive vertex-shader instruction
             * interval. Bound it to the shared 512-instruction
             * instruction store and reject reversed intervals. This also
             * accepts the captured firmware range 0x00390000 (instructions
             * 0 through 57).
             */
            if (last >= GPU_FE_3D_SHADER_INSTRUCTION_COUNT || first > last) {
                return false;
            }
        } else if (value != 0 && value != 0x11) {
            return false;
        }
        break;
    case GPU_FE_3D_SHADER_INSN_PC_STATE:
        if (value != 0x100) {
            uint32_t first = value & 0xffff;
            uint32_t last = value >> 16;

            if (first > last ||
                last >= GPU_FE_3D_SHADER_INSTRUCTION_COUNT) {
                return false;
            }
        }
        break;
    case GPU_FE_3D_COLOR_AUTO_DISABLE_COUNT:
        if (value != 0 && value != 0x0000a000) {
            return false;
        }
        break;
    case GPU_FE_3D_VERTEX_INPUT_0:
        if (value != 0 && value != GPU_FE_3D_VERTEX_INPUT_0_CAPTURED_VALUE &&
            value != 0x00020100 &&
            value != GPU_FE_3D_VERTEX_INPUT_0_UI_VALUE &&
            value != GPU_FE_3D_VERTEX_INPUT_0_CAPTURED_ROUTE) {
            return false;
        }
        break;
    case 0x0830:
        if (value != 0 && value != 0x0f3f0582) {
            return false;
        }
        break;
    case GPU_FE_3D_TILE_STATUS_BASE:
    case GPU_FE_3D_TILE_STATUS_BASE + 4:
    case GPU_FE_3D_TILE_DEPTH_BASE:
    case GPU_FE_3D_TILE_DEPTH_BASE + 4:
        if (value & 0x3f) {
            return false;
        }
        break;
    case GPU_FE_3D_TILE_STATUS_BASE + 8:
    case GPU_FE_3D_TILE_DEPTH_BASE + 8:
        /* Clear values are retained as opaque 32-bit state. */
        break;
    case GPU_FE_3D_PIXEL_ENGINE_BASE_3:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_3 + 4:
        if (value != 0) {
            return false;
        }
        break;
    case GPU_FE_3D_PIXEL_ENGINE_BASE_3 + 8:
        if (value != 0x10) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_W_CLIP_LIMIT:
        {
            float clip_limit;

            memcpy(&clip_limit, &value, sizeof(clip_limit));
            if (value != 0 && (!isfinite(clip_limit) || clip_limit < 0.0f ||
                               clip_limit > 65536.0f)) {
                return false;
            }
        }
        break;
    case 0x0a30:
        if (value != 0 && value != 0x00000100) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_CONFIG:
        /*
         * The captured target programs SOLID fill, SMOOTH shading and
         * WIDE_LINE.  Bit 29 is present in the device capture but is not
         * described by the available GC880 state XML; preserve it without
         * assigning it a meaning.
         */
        if (value != 0 && value != 0x00412000 && value != 0x20412000) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_ZERO_SETUP_5:
        if (value != 0 && value != 0x00000200) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_FIXED_SETUP_2:
        /* The signed 16.16 screen translation is consumed by GC880 draws. */
        break;
    case GPU_FE_3D_PA_FIXED_SETUP:
        /* The signed 16.16 screen scale is consumed by GC880 draws. */
        break;
    case GPU_FE_3D_PA_FIXED_SETUP + 4:
        /* The signed 16.16 Y scale follows the X scale in this pair. */
        break;
    case GPU_FE_3D_PA_FIXED_SETUP_2 + 4:
        /* The signed 16.16 Y offset follows the X offset in this pair. */
        break;
    case GPU_FE_3D_PA_ZERO_SETUP_6:
        if (!imx6_gpu_gc880_pa_viewport_width_valid(value)) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_FIXED_SETUP_3:
        if (value != 0 && value != 0x20000000) {
            return false;
        }
        break;
    case GPU_FE_3D_PA_ZERO_SETUP_7 + 4:
        if (value != 0 && value != 0x38000000) {
            return false;
        }
        break;
    case GPU_FE_3D_VERTEX_INPUT_COUNT:
        if (value != 0 &&
            value != GPU_FE_3D_VERTEX_INPUT_COUNT_CAPTURED_TWO &&
            value != GPU_FE_3D_VERTEX_INPUT_COUNT_CAPTURED_THREE &&
            value != GPU_FE_3D_VERTEX_INPUT_COUNT_CAPTURED_FOUR) {
            return false;
        }
        break;
    case GPU_FE_3D_VERTEX_SHADER_SETUP:
        if (value != 0 && value != 2) {
            return false;
        }
        break;
    case 0x1008:
        if (value != 0 && value != 0x00001f02) {
            return false;
        }
        break;
    case 0x1004:
        if (value != 0 && value != 1) {
            return false;
        }
        break;
    case GPU_FE_3D_PIXEL_TEMP_CONTROL:
        if (value & ~GPU_FE_3D_PIXEL_TEMP_COUNT_MASK) {
            return false;
        }
        break;
    case 0x1010:
        if (value != 0 && value != 2) {
            return false;
        }
        break;
    case GPU_FE_3D_VERTEX_TEMP_CONTROL:
        if (value & ~GPU_FE_3D_VERTEX_TEMP_COUNT_MASK) {
            return false;
        }
        break;
    case GPU_FE_3D_VERTEX_OUTPUT_0:
        if (value != 0 && value != 1 && value != 0x100 && value != 4) {
            return false;
        }
        break;
    case 0x0a28:
        if (value != 0 && value != 0x11) {
            return false;
        }
        break;
    case 0x1420:
        if (value != 0 && value != 0x70) {
            return false;
        }
        break;
    case 0x1424:
        break;
    case 0x1428:
        if (value != 0 && value != 0x05100510 && value != 0x05100511 &&
            value != 0x05110511 && value != 0x00100010) {
            return false;
        }
        break;
    case 0x142c:
        if (value != 0 && value != 0x06110f10 && value != 0x06100f10 &&
            value != 0x06010f10) {
            return false;
        }
        break;
    case 0x1400:
        if (value != 0 && value != 0x04011111 &&
            value != 0x05010111 && value != 0x04011711 &&
            value != 0x01010710) {
            return false;
        }
        break;
    case 0x1404:
    case 0x1408:
    case 0x140c:
        break;
    case 0x1410:
    case 0x1414:
    case 0x1480:
        break;
    case 0x1418:
        if (value != 0 && value != 0x00070007) {
            return false;
        }
        break;
    case 0x141c:
        if (value != 0 && value != 2) {
            return false;
        }
        break;
    case 0x14a0:
        if (value != 0 && value != 0x0000fdff && value != 0xfffffe00) {
            return false;
        }
        break;
    case 0x14b0:
    case 0x14b4:
    case 0x14b8:
    case 0x3008:
    case 0x1500:
    case 0x1520:
    case 0x1540:
    case 0x16b4:
    case 0x1670:
    case 0x16a4:
    case 0x16a8:
    case 0x16ac:
    case 0x1720:
    case 0x1724:
    case 0x1728:
    case 0x172c:
    case 0x1730:
    case 0x1734:
    case 0x1738:
    case 0x173c:
    case 0x1744:
    case 0x1748:
    case 0x174c:
    case 0x1750:
    case 0x1754:
    case 0x1758:
    case 0x175c:
    case 0x1760:
    case 0x1764:
    case 0x1768:
    case 0x176c:
    case 0x1770:
    case 0x1774:
    case 0x1778:
    case 0x177c:
        if (value != 0) {
            return false;
        }
        break;
    case GPU_FE_3D_COLOR_TARGET_BASE:
        /* GC880 color-target base addresses are 64-byte aligned. */
        if (value & 0x3f) {
            return false;
        }
        break;
    case 0x1740:
        if (value != 0 && value != 0x00c0ffee) {
            return false;
        }
        break;
    case 0x1700:
        /* Captured HAL context initializes the resolve pipe offset to 0. */
        if (value != 0) {
            return false;
        }
        break;
    case GPU_FE_3D_RESOLVE_EXTRA_CONFIG:
        /* Captured RS_EXTRA_CONFIG keeps AA/endian disabled. */
        /* Bit 20 is retained as opaque captured state. */
        if (value != 0 && value != 0x00100000) {
            return false;
        }
        break;
    case 0x163c:
        if (value != 0 && value != 0x0001ffff) {
            return false;
        }
        break;
    case 0x14a8:
    case 0x14ac:
        if (value != UINT32_MAX) {
            return false;
        }
        break;
    case 0x14a4:
        if (value != 0x000e400c && value != 0x000e406c &&
            value != 0xfffffbff && value != 0xfffffc7f &&
            value != 0x000e430c && value != 0x000e400f &&
            value != 0xff4fffff) {
            return false;
        }
        {
            uint32_t state = s->regs[core->index][offset / sizeof(uint32_t)];

            if (!(value & (1U << 4))) {
                state = (state & ~0x0000000f) | (value & 0x0000000f);
            }
            if (!(value & (1U << 7))) {
                state = (state & ~0x00000300) | (value & 0x00000300);
            }
            if (!(value & (1U << 10))) {
                state = (state & ~0x00000800) | (value & 0x00000800);
            }
            if (!(value & (1U << 23))) {
                state = (state & ~0x00300000) | (value & 0x00300000);
            }
            if (!(value & (1U << 27))) {
                state = (state & ~0x07000000) | (value & 0x07000000);
            }
            if (!(value & (1U << 30))) {
                state = (state & ~0x80000000) | (value & 0x80000000);
            }
            value = state;
        }
        break;
    case 0x0a88:
        if (value != 0 && value != 0x01000000) {
            return false;
        }
        break;
    case GPU_FE_3D_PIXEL_ENGINE_BASE_4:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_4 + 4:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_4 + 8:
        if (value != 0) {
            return false;
        }
        break;
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6:
        break;
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6 + 4:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6 + 8:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6 + 12:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6 + 16:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6 + 20:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6 + 24:
    case GPU_FE_3D_PIXEL_ENGINE_BASE_6 + 28:
        if (value != 0) {
            return false;
        }
        break;
    case GPU_FE_3D_RESOLVE_BASE:
        if (value != 0 &&
            value != GPU_FE_3D_RESOLVE_CONFIG_LINEAR_A8R8G8B8 &&
            value != GPU_FE_3D_RESOLVE_CONFIG_LINEAR_A8R8G8B8_SWAP_RB &&
            value != GPU_FE_3D_RESOLVE_CONFIG_TILED_A8R8G8B8 &&
            value != GPU_FE_3D_RESOLVE_CONFIG_CAPTURED) {
            return false;
        }
        break;
    case GPU_FE_3D_RESOLVE_BASE_2:
    case GPU_FE_3D_RESOLVE_BASE_2 + 4:
        if (value != 0 && value != UINT32_MAX) {
            return false;
        }
        break;
    case GPU_FE_3D_RESOLVE_BASE + 4:
    case GPU_FE_3D_RESOLVE_BASE + 8:
    case GPU_FE_3D_RESOLVE_BASE + 12:
        if (value != 0 && (value & 3)) {
            return false;
        }
        break;
    case GPU_FE_3D_RESOLVE_BASE + 16:
        /* Zero-initialized setup is retained; kick validates active stride. */
        break;
    case 0x1620:
        if (value && (!(value & 0xffff) || !(value >> 16) ||
                      (uint64_t)(value & 0xffff) * (value >> 16) >
                      (1U << 20))) {
            return false;
        }
        break;
    case GPU_FE_3D_RESOLVE_BASE_3:
    case GPU_FE_3D_RESOLVE_BASE_3 + 4:
    case GPU_FE_3D_RESOLVE_BASE_3 + 8:
    case GPU_FE_3D_RESOLVE_BASE_3 + 12:
        if (value != 0 && value != 0x55555555) {
            return false;
        }
        break;
    case 0x1654:
        switch (value) {
        case 0:
        case 0x00200000:
        case 0x00000022:
        case 0x00000041:
        case 0x00000043:
        case 0x00000061:
        case 0x00000063:
            break;
        default:
            return false;
        }
        break;
    case GPU_FE_3D_AUTO_FLUSH:
    case GPU_FE_3D_CONTEXT_STATE_19E:
        if (value != 0) {
            return false;
        }
        break;
    case GPU_FE_3D_CONTEXT_STATE_19E + 4:
        if (value != UINT32_MAX) {
            return false;
        }
        break;
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 4:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 8:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 12:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 16:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 20:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 24:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 28:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 32:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 36:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 40:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 44:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 48:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 52:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 56:
    case GPU_FE_3D_GENERIC_ATTRIB_SCALE + 60:
        /* The captured block clears this before setting IEEE-754 1.0. */
        if (value != 0 && value != 0x3f800000) {
            return false;
        }
        break;
    case GPU_FE_3D_SETUP_FIXED_BASE:
    case GPU_FE_3D_SETUP_FIXED_BASE + 4:
        if (!imx6_gpu_gc880_clip_bound_valid(value, false)) {
            return false;
        }
        break;
    case GPU_FE_3D_SETUP_FIXED_BASE + 8:
    case GPU_FE_3D_SETUP_FIXED_BASE + 12:
        if (!imx6_gpu_gc880_clip_bound_valid(value, true)) {
            return false;
        }
        break;
    case GPU_FE_3D_SETUP_FIXED_BASE + 32:
    case GPU_FE_3D_SETUP_FIXED_BASE + 36:
        if (!imx6_gpu_gc880_clip_bound_valid(value, false)) {
            return false;
        }
        break;
    case GPU_FE_3D_SETUP_FLOAT_BASE + 12:
        if (value != 0x42000000) {
            return false;
        }
        break;
    case GPU_FE_3D_RASTER_STATE:
        if (value != 1 && value != 3) {
            return false;
        }
        break;
    case GPU_FE_3D_RASTER_STATE + 4:
        if (value != 0 && value != 1) {
            return false;
        }
        break;
    case GPU_FE_3D_RASTER_STATE + 8:
        if (value != 0 && value != 0x31) {
            return false;
        }
        break;
    case GPU_FE_3D_SEMAPHORE_TOKEN:
        if (value != GPU_FE_3D_SYNC_FE_TO_PE &&
            value != GPU_FE_3D_STALL_FE_TO_PE_TOKEN_ALT) {
            return false;
        }
        break;
    case 0x3c00:
        if (value != GPU_FE_3D_STALL_FE_TO_PE_TOKEN_ALT) {
            return false;
        }
        break;
    case GPU_FE_3D_STARTUP_STATE:
        if (value != 1) {
            return false;
        }
        break;
    default:
        if (((offset >= GPU_FE_3D_CONTEXT_STATE_180 &&
              offset <= GPU_FE_3D_CONTEXT_STATE_180 + 60) ||
             (offset >= GPU_FE_3D_CONTEXT_STATE_191 &&
              offset <= GPU_FE_3D_CONTEXT_STATE_191 + 12) ||
             (offset >= GPU_FE_3D_CONTEXT_STATE_1A0 &&
              offset <= GPU_FE_3D_CONTEXT_STATE_1A0 + 60) ||
             (offset >= GPU_FE_3D_GENERIC_ATTRIB_BASE &&
              offset <= GPU_FE_3D_GENERIC_ATTRIB_LAST) ||
             (offset >= GPU_FE_3D_VERTEX_SHADER_SETUP &&
              offset <= GPU_FE_3D_VERTEX_SHADER_SETUP + 44) ||
             (offset >= GPU_FE_3D_PA_FIXED_SETUP &&
              offset <= GPU_FE_3D_PA_FIXED_SETUP + 4) ||
             offset == GPU_FE_3D_PA_ZERO_SETUP_1 + 4 ||
             (offset >= GPU_FE_3D_PA_FIXED_SETUP_2 &&
              offset <= GPU_FE_3D_PA_FIXED_SETUP_2 + 4) ||
             (offset >= GPU_FE_3D_PA_ZERO_SETUP_2 &&
              offset <= GPU_FE_3D_PA_ZERO_SETUP_2 + 8) ||
             (offset >= GPU_FE_3D_PA_ZERO_SETUP_3 &&
              offset <= GPU_FE_3D_PA_ZERO_SETUP_3 + 8) ||
             (offset >= GPU_FE_3D_PA_CONFIG &&
              offset <= GPU_FE_3D_PA_CONFIG + 8) ||
             (offset >= GPU_FE_3D_PA_ZERO_SETUP_5 &&
              offset <= GPU_FE_3D_PA_ZERO_SETUP_5 + 40) ||
             (offset >= GPU_FE_3D_PA_ZERO_SETUP_6 &&
              offset <= GPU_FE_3D_PA_ZERO_SETUP_6 + 4) ||
             (offset >= GPU_FE_3D_PA_FIXED_SETUP_3 &&
              offset <= GPU_FE_3D_PA_FIXED_SETUP_3 + 0) ||
             (offset >= GPU_FE_3D_PA_ZERO_SETUP_7 &&
              offset <= GPU_FE_3D_PA_ZERO_SETUP_7 + 4) ||
             (offset >= GPU_FE_3D_SETUP_FIXED_BASE &&
              offset <= GPU_FE_3D_SETUP_FIXED_BASE + 4) ||
             (offset >= GPU_FE_3D_SETUP_FLOAT_BASE &&
              offset <= GPU_FE_3D_SETUP_FLOAT_BASE + 8) ||
             (offset >= GPU_FE_3D_SETUP_FIXED_BASE_2 &&
              offset <= GPU_FE_3D_SETUP_FIXED_BASE_2 + 4) ||
             offset == GPU_FE_3D_RASTER_STATE + 4 ||
             offset == GPU_FE_3D_RASTER_ZERO_STATE_24 ||
             (offset >= GPU_FE_3D_RASTER_ZERO_BASE &&
              offset <= GPU_FE_3D_RASTER_ZERO_BASE + 12) ||
             offset == GPU_FE_3D_RASTER_ZERO_BASE_2 ||
             (offset >= GPU_FE_3D_RASTER_ZERO_BASE_2 &&
              offset <= GPU_FE_3D_RASTER_ZERO_BASE_2 + 60) ||
             (offset >= GPU_FE_3D_PS_STATE_BASE &&
              offset <= GPU_FE_3D_PS_STATE_LAST) ||
             offset == GPU_FE_3D_PS_STATE_EXTRA) && !value) {
            break;
        }
        if (offset < GPU_FE_EVENT_DELAY_STATE_BASE ||
            offset >= GPU_FE_EVENT_DELAY_STATE_BASE +
                     GPU_FE_EVENT_DELAY_STATE_COUNT * sizeof(uint32_t) ||
            value != 0) {
            return false;
        }
        break;
    }

store:
    s->regs[core->index][offset / sizeof(uint32_t)] = value;
    trace_imx6_gpu_register_write(core->index, offset, value);
    return true;
}

#define IMX6_GPU_RENDER_STATE_WORDS 0x10000
#define IMX6_GPU_RENDER_MAX_DRAW_VERTICES 4096
#define IMX6_GPU_RENDER_STATE_INDEX(reg) ((reg) / sizeof(uint32_t))
#define IMX6_GPU_RENDER_PRIMITIVE_TRIANGLES 4
#define IMX6_GPU_RENDER_PRIMITIVE_TRIANGLE_FAN 6
#define IMX6_GPU_RENDER_TEXTURE_CONFIG0_ROUND_UV (1U << 19)
#define IMX6_GPU_RENDER_TS_MEM_CONFIG 0x1654
#define IMX6_GPU_RENDER_TS_COLOR_STATUS_BASE 0x1658
#define IMX6_GPU_RENDER_TS_COLOR_SURFACE_BASE 0x165c
#define IMX6_GPU_RENDER_TS_COLOR_CLEAR_VALUE 0x1660
#define IMX6_GPU_RENDER_TS_DEPTH_FAST_CLEAR (1U << 0)
#define IMX6_GPU_RENDER_TS_COLOR_FAST_CLEAR (1U << 1)
#define IMX6_GPU_RENDER_TS_TILE_WIDTH 4
#define IMX6_GPU_RENDER_TS_TILE_HEIGHT 4
#define IMX6_GPU_RENDER_TS_CLEAR_STATUS 1
#define IMX6_GPU_RENDER_TS_DIRTY_STATUS 0
#define IMX6_GPU_RENDER_MAX_SCREEN_COORD (1U << 14)
#define IMX6_GPU_RENDER_MAX_RASTER_PIXELS (4U * 1024 * 1024)
#define IMX6_GPU_RENDER_MAX_SHADER_STEPS (3900U * 1000)
typedef struct IMX6GPUVector {
    float c[4];
} IMX6GPUVector;
typedef struct IMX6GPUVertex {
    IMX6GPUVector position;
    IMX6GPUVector varying[16];
    float x, y, z, w;
} IMX6GPUVertex;
typedef struct IMX6GPURendererState {
    IMX6GPUCore *core;
    uint32_t state[IMX6_GPU_RENDER_STATE_WORDS];
    uint32_t draw_fragments, draw_nonzero_source_alpha;
    uint32_t draw_min_source_alpha, draw_max_source_alpha, draw_max_dest_alpha;
    uint32_t draw_a8_texels, draw_a8_min_alpha, draw_a8_max_alpha;
    uint32_t draw_varying_alpha_samples, draw_varying_min_alpha;
    uint32_t draw_varying_max_alpha;
    uint32_t draw_depth_samples, draw_depth_passes;
    uint32_t draw_texture_alpha_samples, draw_texture_min_alpha;
    uint32_t draw_texture_max_alpha;
    uint64_t draw_raster_pixels;
    uint64_t draw_shader_steps;
    uint64_t draw_texture_cache_hits;
    uint64_t draw_texture_cache_misses;
    uint32_t chip_model;
} IMX6GPURendererState;
static bool imx6_gpu_render_translate_address(IMX6GPURendererState *s,
                                             hwaddr address,
                                             hwaddr *physical)
{
    return address <= UINT32_MAX &&
           imx6_gpu_gc880_translate(s->core, address, physical);
}
static MemTxResult imx6_gpu_render_dma_rw(IMX6GPURendererState *s,
                                         hwaddr address, MemTxAttrs attrs,
                                         uint8_t *buffer, hwaddr length,
                                         bool write)
{
    (void)attrs;
    return imx6_gpu_gc880_resolve_dma(s->core, address, buffer, length, write) ?
        MEMTX_OK : MEMTX_DECODE_ERROR;
}
static bool imx6_gpu_render_dma_read32(IMX6GPURendererState *s,
                                       hwaddr address, uint32_t *value)
{
    uint8_t data[4];
    if ((address & 3) || imx6_gpu_render_dma_rw(s, address,
        MEMTXATTRS_UNSPECIFIED, data, sizeof(data), false) != MEMTX_OK) {
        return false;
    }
    *value = ldl_le_p(data);
    return true;
}

static bool imx6_gpu_gc880_flush_fragment_cache_line(IMX6GPUCore *core,
                                                      bool depth,
                                                      unsigned int index)
{
    IMX6GPUState *s = core->parent;
    uint32_t *dirty = depth ? &s->gc880_depth_cache_dirty :
                              &s->gc880_color_cache_dirty;
    uint64_t *addresses = depth ? s->gc880_depth_cache_address :
                                  s->gc880_color_cache_address;
    uint8_t *data = depth ? s->gc880_depth_cache_data :
                            s->gc880_color_cache_data;
    hwaddr address = addresses[index];

    if (!(*dirty & (1U << index))) {
        return true;
    }
    if (address > UINT32_MAX ||
        address + IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES > UINT32_MAX + 1ULL ||
        !imx6_gpu_gc880_resolve_dma(
            core, address, data + index * IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES,
            IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES, true)) {
        return false;
    }
    *dirty &= ~(1U << index);
    return true;
}

static bool imx6_gpu_gc880_flush_fragment_cache(IMX6GPUCore *core,
                                                 bool depth)
{
    IMX6GPUState *s = core->parent;
    uint32_t dirty = depth ? s->gc880_depth_cache_dirty :
                             s->gc880_color_cache_dirty;
    unsigned int i;

    for (i = 0; i < IMX6_GPU_FRAGMENT_CACHE_LINES; i++) {
        if ((dirty & (1U << i)) &&
            !imx6_gpu_gc880_flush_fragment_cache_line(core, depth, i)) {
            return false;
        }
    }
    return true;
}

static bool imx6_gpu_render_fragment_cache_access(IMX6GPURendererState *s,
                                                   bool depth,
                                                   hwaddr address,
                                                   uint32_t *value,
                                                   bool write)
{
    IMX6GPUState *gpu = s->core->parent;
    uint64_t *addresses = depth ? gpu->gc880_depth_cache_address :
                                  gpu->gc880_color_cache_address;
    uint32_t *valid = depth ? &gpu->gc880_depth_cache_valid :
                              &gpu->gc880_color_cache_valid;
    uint32_t *dirty = depth ? &gpu->gc880_depth_cache_dirty :
                              &gpu->gc880_color_cache_dirty;
    uint32_t *replace = depth ? &gpu->gc880_depth_cache_replace :
                                &gpu->gc880_color_cache_replace;
    uint8_t *data = depth ? gpu->gc880_depth_cache_data :
                            gpu->gc880_color_cache_data;
    hwaddr line_address = address &
        ~(hwaddr)(IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES - 1);
    unsigned int index, i;
    uint8_t *line;

    if ((address & 3) || address + sizeof(uint32_t) >
        UINT32_MAX + 1ULL) {
        return false;
    }
    for (index = 0; index < IMX6_GPU_FRAGMENT_CACHE_LINES; index++) {
        if ((*valid & (1U << index)) && addresses[index] == line_address) {
            goto found;
        }
    }

    index = *replace % IMX6_GPU_FRAGMENT_CACHE_LINES;
    for (i = 0; i < IMX6_GPU_FRAGMENT_CACHE_LINES; i++) {
        unsigned int candidate = (index + i) % IMX6_GPU_FRAGMENT_CACHE_LINES;

        if (!(*valid & (1U << candidate))) {
            index = candidate;
            break;
        }
    }
    if ((*valid & (1U << index)) &&
        !imx6_gpu_gc880_flush_fragment_cache_line(s->core, depth, index)) {
        return false;
    }
    if (line_address + IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES >
        UINT32_MAX + 1ULL) {
        return false;
    }
    line = data + index * IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES;
    if (!imx6_gpu_gc880_resolve_dma(
            s->core, line_address, line,
            IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES, false)) {
        *valid &= ~(1U << index);
        *dirty &= ~(1U << index);
        return false;
    }
    addresses[index] = line_address;
    *valid |= 1U << index;
    *replace = (index + 1) % IMX6_GPU_FRAGMENT_CACHE_LINES;

found:
    line = data + index * IMX6_GPU_FRAGMENT_CACHE_LINE_BYTES +
           (address - line_address);
    if (write) {
        stl_le_p(line, *value);
        *dirty |= 1U << index;
    } else {
        *value = ldl_le_p(line);
    }
    return true;
}

static inline uint32_t
imx6_gpu_render_triangle_list_vertex_count(uint32_t count)
{
    return count - count % 3;
}
static inline void imx6_gpu_render_shader_add(const float a[4],
                                             const float b[4], float d[4])
{
    for (unsigned i = 0; i < 4; i++) {
        d[i] = a[i] + b[i];
    }
}
static inline bool
imx6_gpu_render_depth_compare_pass(uint32_t compare, uint32_t value,
                                  uint32_t previous)
{
    switch (compare) {
    case 0:
        return false;
    case 1:
        return value < previous;
    case 2:
        return value == previous;
    case 3:
        return value <= previous;
    case 4:
        return value > previous;
    case 5:
        return value != previous;
    case 6:
        return value >= previous;
    case 7:
        return true;
    default:
        return false;
    }
}
static inline bool
imx6_gpu_render_texture_offset(uint32_t width, uint32_t x, uint32_t y,
                               uint32_t bpp, uint32_t halign,
                               uint64_t *offset)
{
    uint32_t align, padded;
    if (!width || x >= width || !bpp || !offset) {
        return false;
    }
    if (halign == 0) {
        align = 4;
    } else if (halign == 1) {
        align = 16;
    } else {
        return false;
    }
    padded = ((width + align - 1) / align) * align;
    *offset = ((uint64_t)(y / 4) * (padded / 4) + x / 4) * 16 * bpp +
              ((y & 3) * 4 + (x & 3)) * bpp;
    return true;
}

static float imx6_gpu_render_state_float(IMX6GPURendererState *s,
                                         uint32_t offset)
{
    float value;
    uint32_t bits = s->state[IMX6_GPU_RENDER_STATE_INDEX(offset)];

    memcpy(&value, &bits, sizeof(value));
    return value;
}

static float imx6_gpu_render_state_fixed16(IMX6GPURendererState *s,
                                           uint32_t offset)
{
    return (int32_t)s->state[IMX6_GPU_RENDER_STATE_INDEX(offset)] / 65536.0f;
}

static bool imx6_gpu_render_shader_condition(uint32_t condition,
                                         float left, float right)
{
    switch (condition) {
    case 0:
        return true;
    case 1:
        return left > right;
    case 2:
        return left < right;
    case 3:
        return left >= right;
    case 4:
        return left <= right;
    case 5:
        return left == right;
    case 6:
        return left != right;
    case 7:
        return left != 0.0f && right != 0.0f;
    case 8:
        return left != 0.0f || right != 0.0f;
    case 9:
        return (left != 0.0f) != (right != 0.0f);
    case 10:
        return left == 0.0f;
    case 11:
        return left != 0.0f;
    case 12:
        return left >= 0.0f;
    case 13:
        return left > 0.0f;
    case 14:
        return left <= 0.0f;
    case 15:
        return left < 0.0f;
    default:
        return false;
    }
}

static bool imx6_gpu_render_shader_source(IMX6GPURendererState *s,
                                      IMX6GPUVector *temps,
                                      uint32_t uniform_offset,
                                      uint32_t temp_count,
                                      uint32_t group, uint32_t reg,
                                      uint32_t swizzle, bool negate,
                                      bool absolute, uint32_t address_mode,
                                      IMX6GPUVector *value)
{
    IMX6GPUVector source = { { 0, 0, 0, 0 } };
    uint32_t base;
    unsigned i;

    if (address_mode) {
        return false;
    }
    switch (group & 3) {
    case 0:
        if (reg >= temp_count || reg >= GPU_FE_3D_TEMP_REGISTER_COUNT) {
            return false;
        }
        source = temps[reg];
        break;
    case 2:
    case 3:
        base = uniform_offset / sizeof(uint32_t) +
               (reg + ((group & 1) ? 128 : 0)) * 4;
        if (base + 4 > IMX6_GPU_RENDER_STATE_WORDS) {
            return false;
        }
        for (i = 0; i < 4; i++) {
            uint32_t bits = s->state[base + i];

            memcpy(&source.c[i], &bits, sizeof(bits));
        }
        break;
    default:
        return false;
    }

    for (i = 0; i < 4; i++) {
        float component = source.c[(swizzle >> (i * 2)) & 3];

        if (absolute) {
            component = fabsf(component);
        }
        value->c[i] = negate ? -component : component;
    }
    return true;
}

static bool imx6_gpu_render_read_texel(IMX6GPURendererState *s,
                                       uint32_t sampler,
                                       uint32_t x, uint32_t y,
                                       IMX6GPUVector *color)
{
    uint32_t config = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        0x2000 + sampler * 0x40)];
    uint32_t size = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        0x2040 + sampler * 0x40)];
    uint32_t address = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        0x2400 + sampler * 0x40)];
    uint32_t halign = (s->state[IMX6_GPU_RENDER_STATE_INDEX(
        0x21c0 + sampler * 0x40)] >> 26) & 7;
    uint32_t width = size & 0xffff;
    uint32_t height = size >> 16;
    uint32_t format = (config >> 13) & 0x1f;
    uint32_t bytes_per_pixel;
    uint32_t texture_align;
    uint64_t offset;
    uint64_t texel_address, cache_address, texture_end, padded_width;
    uint32_t cache_index;
    uint32_t tile_x, tile_y, tile_width, tile_height, row;
    uint8_t *pixel;
    uint8_t tile[4 * 4 * sizeof(uint32_t)];
    IMX6GPUTextureCacheLine *line;

    if (sampler >= GPU_FE_3D_TEXTURE_STATE_COUNT ||
        (config & 7) != 2 || !width || !height ||
        x >= width || y >= height) {
        return false;
    }
    switch (format) {
    case 1: /* A8 */
        bytes_per_pixel = 1;
        break;
    case 11: /* R5G6B5 */
        bytes_per_pixel = 2;
        break;
    case 7: /* A8R8G8B8 */
    case 8: /* X8R8G8B8 */
        bytes_per_pixel = 4;
        break;
    default:
        return false;
    }

    if (!imx6_gpu_render_texture_offset(width, x, y, bytes_per_pixel, halign,
                                        &offset)) {
        return false;
    }
    if ((uint64_t)address + offset + bytes_per_pixel > UINT32_MAX + 1ULL) {
        return false;
    }
    texel_address = (uint64_t)address + offset;
    cache_address = texel_address & ~(IMX6_GPU_TEXTURE_CACHE_LINE_BYTES - 1);
    texture_align = halign == 0 ? 4 : 16;
    padded_width = (((uint64_t)width + texture_align - 1) / texture_align) *
                   texture_align;
    texture_end = (uint64_t)address +
                  (padded_width / 4) *
                  (((uint64_t)height + 3) / 4) * 16U *
                  bytes_per_pixel;
    cache_index = (cache_address / IMX6_GPU_TEXTURE_CACHE_LINE_BYTES) %
                  IMX6_GPU_TEXTURE_CACHE_LINES;
    line = &s->core->parent->gc880_texture_cache[cache_index];
    if (cache_address >= address &&
        cache_address + IMX6_GPU_TEXTURE_CACHE_LINE_BYTES <= texture_end &&
        cache_address + IMX6_GPU_TEXTURE_CACHE_LINE_BYTES <=
            UINT32_MAX + 1ULL) {
        if (line->valid && line->address == cache_address) {
            s->draw_texture_cache_hits++;
        } else {
            if (imx6_gpu_render_dma_rw(s, cache_address,
                                       MEMTXATTRS_UNSPECIFIED, line->data,
                                       IMX6_GPU_TEXTURE_CACHE_LINE_BYTES,
                                       false) != MEMTX_OK) {
                line->valid = false;
                return false;
            }
            line->address = cache_address;
            line->valid = true;
            s->draw_texture_cache_misses++;
        }
        pixel = line->data + (texel_address - cache_address);
    } else {
        hwaddr tile_address = (hwaddr)texel_address -
                              ((y & 3) * 4 + (x & 3)) * bytes_per_pixel;

        memset(tile, 0, sizeof(tile));
        tile_x = x & ~3U;
        tile_y = y & ~3U;
        tile_width = MIN(4U, width - tile_x);
        tile_height = MIN(4U, height - tile_y);
        for (row = 0; row < tile_height; row++) {
            hwaddr row_address = tile_address + row * 4 * bytes_per_pixel;

            if ((uint64_t)row_address + tile_width * bytes_per_pixel >
                    UINT32_MAX + 1ULL ||
                imx6_gpu_render_dma_rw(s, row_address,
                                       MEMTXATTRS_UNSPECIFIED,
                                       tile + row * 4 * bytes_per_pixel,
                                       tile_width * bytes_per_pixel,
                                       false) != MEMTX_OK) {
                return false;
            }
        }
        pixel = tile + ((y & 3) * 4 + (x & 3)) * bytes_per_pixel;
    }

    if (format == 1) {
        s->draw_a8_texels++;
        s->draw_a8_min_alpha = MIN(s->draw_a8_min_alpha, pixel[0]);
        s->draw_a8_max_alpha = MAX(s->draw_a8_max_alpha, pixel[0]);
        color->c[0] = 0.0f;
        color->c[1] = 0.0f;
        color->c[2] = 0.0f;
        color->c[3] = pixel[0] / 255.0f;
    } else if (format == 11) {
        uint16_t texel = lduw_le_p(pixel);

        color->c[0] = ((texel >> 11) & 0x1f) / 31.0f;
        color->c[1] = ((texel >> 5) & 0x3f) / 63.0f;
        color->c[2] = (texel & 0x1f) / 31.0f;
        color->c[3] = 1.0f;
    } else {
        color->c[0] = pixel[2] / 255.0f;
        color->c[1] = pixel[1] / 255.0f;
        color->c[2] = pixel[0] / 255.0f;
        color->c[3] = format == 7 ? pixel[3] / 255.0f : 1.0f;
    }
    return true;
}

static bool imx6_gpu_render_sample_texture(IMX6GPURendererState *s,
                                           uint32_t sampler,
                                           float u, float v,
                                           uint32_t swizzle,
                                           IMX6GPUVector *color)
{
    uint32_t config = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        0x2000 + sampler * 0x40)];
    uint32_t size = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        0x2040 + sampler * 0x40)];
    uint32_t width = size & 0xffff;
    uint32_t height = size >> 16;
    uint32_t u_wrap = (config >> 3) & 3;
    uint32_t v_wrap = (config >> 5) & 3;
    uint32_t min_filter = (config >> 7) & 3;
    uint32_t mag_filter = (config >> 11) & 3;
    bool linear = min_filter == 2 || mag_filter == 2;
    bool round_uv = config & IMX6_GPU_RENDER_TEXTURE_CONFIG0_ROUND_UV;
    float x, y, fx, fy;
    int32_t x0, y0, x1, y1;
    unsigned c;
    IMX6GPUVector samples[4];
    uint32_t coordinates[4][2];

    if (!width || !height || sampler >= GPU_FE_3D_TEXTURE_STATE_COUNT) {
        return false;
    }
    if (!isfinite(u) || !isfinite(v)) {
        return false;
    }
    if (u_wrap == 2) {
        u = CLAMP(u, 0.0f, 1.0f);
    } else if (u_wrap == 0) {
        u -= floorf(u);
    } else {
        return false;
    }
    if (v_wrap == 2) {
        v = CLAMP(v, 0.0f, 1.0f);
    } else if (v_wrap == 0) {
        v -= floorf(v);
    } else {
        return false;
    }

    x = u * width - (linear ? 0.5f : 0.0f);
    y = v * height - (linear ? 0.5f : 0.0f);
    /*
     * The i.MX6 reference manual specifies five fractional bits for texture
     * coordinates. It does not define ROUND_UV's exact rounding operation;
     * this five-bit rounding is the current fixture-calibrated interpretation.
     * Etnaviv enables ROUND_UV for the non-nearest filters used by the
     * captured glyph draw. Physical parity remains unverified.
     */
    if (linear && round_uv) {
        x = roundf(x * 32.0f) / 32.0f;
        y = roundf(y * 32.0f) / 32.0f;
    }
    if (!isfinite(x) || !isfinite(y)) {
        return false;
    }
    if (!linear) {
        x0 = floorf(x);
        y0 = floorf(y);
        x1 = x0;
        y1 = y0;
        fx = fy = 0.0f;
    } else {
        x0 = floorf(x);
        y0 = floorf(y);
        x1 = x0 + 1;
        y1 = y0 + 1;
        fx = x - x0;
        fy = y - y0;
    }
    if (u_wrap == 2) {
        x0 = CLAMP(x0, 0, (int32_t)width - 1);
        x1 = CLAMP(x1, 0, (int32_t)width - 1);
    } else {
        x0 = (x0 % (int32_t)width + (int32_t)width) % (int32_t)width;
        x1 = (x1 % (int32_t)width + (int32_t)width) % (int32_t)width;
    }
    if (v_wrap == 2) {
        y0 = CLAMP(y0, 0, (int32_t)height - 1);
        y1 = CLAMP(y1, 0, (int32_t)height - 1);
    } else {
        y0 = (y0 % (int32_t)height + (int32_t)height) % (int32_t)height;
        y1 = (y1 % (int32_t)height + (int32_t)height) % (int32_t)height;
    }
    coordinates[0][0] = x0;
    coordinates[0][1] = y0;
    coordinates[1][0] = x1;
    coordinates[1][1] = y0;
    coordinates[2][0] = x0;
    coordinates[2][1] = y1;
    coordinates[3][0] = x1;
    coordinates[3][1] = y1;
    for (c = 0; c < 4; c++) {
        if (!imx6_gpu_render_read_texel(s, sampler, coordinates[c][0],
                                    coordinates[c][1], &samples[c])) {
            return false;
        }
    }
    for (c = 0; c < 4; c++) {
        float value;
        uint32_t component = (swizzle >> (c * 2)) & 3;

        switch (component) {
        case 0:
        case 1:
        case 2:
        case 3:
            value = samples[0].c[component] * (1.0f - fx) * (1.0f - fy) +
                    samples[1].c[component] * fx * (1.0f - fy) +
                    samples[2].c[component] * (1.0f - fx) * fy +
                    samples[3].c[component] * fx * fy;
            break;
        default:
            return false;
        }
        color->c[c] = value;
    }
    return true;
}

static bool imx6_gpu_render_shader_run(IMX6GPURendererState *s,
                                       bool pixel_shader,
                                       IMX6GPUVector *temps)
{
    uint32_t range_offset = pixel_shader ? 0x101c : 0x85c;
    uint32_t uniform_offset = pixel_shader ? 0x7000 : 0x5000;
    uint32_t range = s->state[IMX6_GPU_RENDER_STATE_INDEX(range_offset)];
    uint32_t pc = range & 0xffff;
    uint32_t end = range >> 16;
    uint32_t temp_control_offset = pixel_shader ?
        GPU_FE_3D_PIXEL_TEMP_CONTROL : GPU_FE_3D_VERTEX_TEMP_CONTROL;
    uint32_t temp_count_mask = pixel_shader ?
        GPU_FE_3D_PIXEL_TEMP_COUNT_MASK : GPU_FE_3D_VERTEX_TEMP_COUNT_MASK;
    uint32_t temp_count = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        temp_control_offset)] & temp_count_mask;
    unsigned steps = 0;

    if (!temp_count || end >= GPU_FE_3D_SHADER_INSTRUCTION_COUNT ||
        pc > end) {
        return false;
    }
    while (pc <= end && steps++ < 4096) {
        uint32_t instruction[4];
        uint32_t instruction_base = IMX6_GPU_RENDER_STATE_INDEX(0xc000) +
                                   pc * 4;
        uint32_t word0, word1, word2, word3;
        uint32_t opcode, condition, dst, dst_mask;
        uint32_t src0_reg, src1_reg, src2_reg;
        uint32_t src0_group, src1_group, src2_group;
        uint32_t src0_swizzle, src1_swizzle, src2_swizzle;
        IMX6GPUVector a = { { 0, 0, 0, 0 } };
        IMX6GPUVector b = { { 0, 0, 0, 0 } };
        IMX6GPUVector c = { { 0, 0, 0, 0 } };
        IMX6GPUVector result = { { 0, 0, 0, 0 } };
        bool use0, use1, use2;
        unsigned component;

        s->draw_shader_steps++;
        s->core->render_submission_shader_steps++;
        if (s->draw_shader_steps > IMX6_GPU_RENDER_MAX_SHADER_STEPS ||
            s->core->render_submission_shader_steps >
                IMX6_GPU_RENDER_MAX_SHADER_STEPS) {
            trace_imx6_gpu_render_shader_budget_reject(
                s->draw_shader_steps,
                s->core->render_submission_shader_steps);
            return false;
        }
        if (instruction_base + ARRAY_SIZE(instruction) >
            IMX6_GPU_RENDER_STATE_WORDS) {
            return false;
        }
        memcpy(instruction, &s->state[instruction_base], sizeof(instruction));
        word0 = instruction[0];
        word1 = instruction[1];
        word2 = instruction[2];
        word3 = instruction[3];
        opcode = word0 & 0x3f;
        condition = (word0 >> 6) & 0x1f;
        dst = (word0 >> 16) & 0x7f;
        dst_mask = (word0 >> 23) & 0xf;
        src0_reg = (word1 >> 12) & 0x1ff;
        src0_swizzle = (word1 >> 22) & 0xff;
        src0_group = (word2 >> 3) & 7;
        src1_reg = (word2 >> 7) & 0x1ff;
        src1_swizzle = (word2 >> 17) & 0xff;
        src1_group = word3 & 7;
        src2_reg = (word3 >> 4) & 0x1ff;
        src2_swizzle = (word3 >> 14) & 0xff;
        src2_group = (word3 >> 28) & 7;
        use0 = word1 & (1U << 11);
        use1 = word2 & (1U << 6);
        use2 = word3 & (1U << 3);
        if ((use0 && !imx6_gpu_render_shader_source(
                 s, temps, uniform_offset, temp_count, src0_group, src0_reg,
                 src0_swizzle, word1 & (1U << 30), word1 & (1U << 31),
                 word2 & 7, &a)) ||
            (use1 && !imx6_gpu_render_shader_source(
                 s, temps, uniform_offset, temp_count, src1_group, src1_reg,
                 src1_swizzle, word2 & (1U << 25), word2 & (1U << 26),
                 (word2 >> 27) & 7, &b)) ||
            (use2 && !imx6_gpu_render_shader_source(
                 s, temps, uniform_offset, temp_count, src2_group, src2_reg,
                 src2_swizzle, word3 & (1U << 22), word3 & (1U << 23),
                 (word3 >> 25) & 7, &c))) {
            return false;
        }

        switch (opcode) {
        case 0:
            break;
        case 1: /* ADD: src0 + src2 */
            imx6_gpu_render_shader_add(a.c, c.c, result.c);
            break;
        case 2:
            for (component = 0; component < 4; component++) {
                result.c[component] = a.c[component] * b.c[component] +
                                      c.c[component];
            }
            break;
        case 3:
            for (component = 0; component < 4; component++) {
                result.c[component] = a.c[component] * b.c[component];
            }
            break;
        case 9:
            result = c;
            break;
        case 12:
            for (component = 0; component < 4; component++) {
                result.c[component] = c.c[component] != 0.0f ?
                                      1.0f / c.c[component] : INFINITY;
            }
            break;
        case 13:
            for (component = 0; component < 4; component++) {
                result.c[component] = c.c[component] > 0.0f ?
                                      1.0f / sqrtf(c.c[component]) : INFINITY;
            }
            break;
        case 15:
            for (component = 0; component < 4; component++) {
                result.c[component] = imx6_gpu_render_shader_condition(
                    condition, b.c[component], a.c[component]) ?
                    c.c[component] : b.c[component];
            }
            break;
        case 37: /* FLOOR: dst := floor(src2) */
            for (component = 0; component < 4; component++) {
                result.c[component] = floorf(c.c[component]);
            }
            break;
        case 24:
            if (!pixel_shader || !use0 ||
                !imx6_gpu_render_sample_texture(s, (word0 >> 27) & 0x1f,
                                            a.c[0], a.c[1],
                                            (word1 >> 3) & 0xff, &result)) {
                return false;
            }
            s->draw_texture_alpha_samples++;
            component = lrintf(CLAMP(result.c[3], 0.0f, 1.0f) * 255.0f);
            s->draw_texture_min_alpha = MIN(s->draw_texture_min_alpha,
                                            component);
            s->draw_texture_max_alpha = MAX(s->draw_texture_max_alpha,
                                            component);
            break;
        case 22:
            if (imx6_gpu_render_shader_condition(condition, a.c[0], b.c[0])) {
                pc = (word3 >> 7) & 0x7fff;
                continue;
            }
            break;
        default:
            return false;
        }

        if (opcode != 0 && opcode != 22 && (word0 & (1U << 12))) {
            if (dst >= temp_count || dst >= GPU_FE_3D_TEMP_REGISTER_COUNT) {
                return false;
            }
            for (component = 0; component < 4; component++) {
                if (dst_mask & (1U << component)) {
                    float value = result.c[component];

                    if (!isfinite(value)) {
                        return false;
                    }
                    if (word0 & (1U << 11)) {
                        value = CLAMP(value, 0.0f, 1.0f);
                    }
                    temps[dst].c[component] = value;
                }
            }
        }
        pc++;
    }

    if (steps >= 4096) {
        return false;
    }
    return true;
}

static void imx6_gpu_render_trace_text_shader(IMX6GPURendererState *s,
                                         uint32_t address, bool pixel)
{
    uint32_t range_offset = pixel ? 0x101c : 0x85c;
    uint32_t uniform_offset = pixel ? 0x7000 : 0x5000;
    uint32_t range = s->state[IMX6_GPU_RENDER_STATE_INDEX(range_offset)];
    uint32_t start = range & 0xffff;
    uint32_t end = range >> 16;
    bool uniform_seen[640] = { false };
    uint32_t count, pc;

    if (end >= 1024 || start > end) {
        trace_imx6_gpu_render_draw_shader_range(address, pixel, range, 0,
                                                false);
        return;
    }
    count = end - start + 1;
    trace_imx6_gpu_render_draw_shader_range(address, pixel, range,
                                        MIN(count, 64), count > 64);
    for (pc = start; pc <= end && pc - start < 64; pc++) {
        uint32_t base = IMX6_GPU_RENDER_STATE_INDEX(0xc000) + pc * 4;
        uint32_t words[4];
        uint32_t regs[3], groups[3];
        bool uses[3];
        uint32_t operand;

        if (base + ARRAY_SIZE(words) > IMX6_GPU_RENDER_STATE_WORDS) {
            return;
        }
        memcpy(words, &s->state[base], sizeof(words));
        trace_imx6_gpu_render_draw_shader_instruction(
            address, pixel, pc, words[0], words[1], words[2], words[3]);
        regs[0] = (words[1] >> 12) & 0x1ff;
        regs[1] = (words[2] >> 7) & 0x1ff;
        regs[2] = (words[3] >> 4) & 0x1ff;
        groups[0] = (words[2] >> 3) & 7;
        groups[1] = words[3] & 7;
        groups[2] = (words[3] >> 28) & 7;
        uses[0] = words[1] & (1U << 11);
        uses[1] = words[2] & (1U << 6);
        uses[2] = words[3] & (1U << 3);
        for (operand = 0; operand < ARRAY_SIZE(regs); operand++) {
            uint32_t reg, uniform_base;

            if (!uses[operand] || (groups[operand] & 3) < 2) {
                continue;
            }
            reg = regs[operand] + ((groups[operand] & 1) ? 128 : 0);
            if (reg >= ARRAY_SIZE(uniform_seen) || uniform_seen[reg]) {
                continue;
            }
            uniform_seen[reg] = true;
            uniform_base = IMX6_GPU_RENDER_STATE_INDEX(uniform_offset) +
                           reg * 4;
            if (uniform_base + 4 > IMX6_GPU_RENDER_STATE_WORDS) {
                continue;
            }
            trace_imx6_gpu_render_draw_shader_uniform(
                address, pixel, reg,
                s->state[uniform_base], s->state[uniform_base + 1],
                s->state[uniform_base + 2], s->state[uniform_base + 3]);
        }
    }
}

static bool imx6_gpu_render_project_vertex(IMX6GPURendererState *s,
                                           IMX6GPUVertex *vertex);

static bool imx6_gpu_render_fetch_vertex(IMX6GPURendererState *s,
                                         uint32_t index,
                                         IMX6GPUVertex *vertex)
{
    IMX6GPUVector temps[128] = { 0 };
    uint32_t input_count =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(
            GPU_FE_3D_VERTEX_INPUT_COUNT)] &
        GPU_FE_3D_VERTEX_INPUT_COUNT_MASK;
    uint32_t temp_count =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(
            GPU_FE_3D_VERTEX_TEMP_CONTROL)] &
        GPU_FE_3D_VERTEX_TEMP_COUNT_MASK;
    uint32_t output_count =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x804)] & 0x3ff;
    uint32_t i;

    if (!temp_count || !input_count || input_count > 16 || !output_count ||
        output_count > ARRAY_SIZE(vertex->varying) + 1) {
        return false;
    }

    for (i = 0; i < input_count; i++) {
        uint32_t element = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x600) + i];
        uint32_t type = element & 0xf;
        uint32_t endian = (element >> 4) & 3;
        uint32_t stream = (element >> 8) & 7;
        uint32_t number = (element >> 12) & 3;
        uint32_t components = number ? number : 4;
        uint32_t start = (element >> 16) & 0xff;
        uint32_t normalize = (element >> 14) & 3;
        uint32_t base = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x680) + stream];
        uint32_t stride = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x6a0) + stream]
                          & 0xff;
        uint32_t route = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x820) + i / 4];
        uint32_t temp = (route >> ((i % 4) * 8)) & 0xff;
        uint32_t bytes_per_component;
        uint8_t data[16];
        uint64_t address;
        uint32_t c;

        if (temp >= temp_count || endian ||
            (type != 1 && type != 8)) {
            return false;
        }
        bytes_per_component = type == 8 ? sizeof(uint32_t) : 1;
        if (components * bytes_per_component > sizeof(data) || !base ||
            !stride) {
            return false;
        }
        address = (uint64_t)base + (uint64_t)index * stride + start;
        if (address + components * bytes_per_component > UINT32_MAX + 1ULL ||
            imx6_gpu_render_dma_rw(s, address, MEMTXATTRS_UNSPECIFIED, data,
                               components * bytes_per_component,
                               false) != MEMTX_OK) {
            return false;
        }
        temps[temp].c[0] = 0.0f;
        temps[temp].c[1] = 0.0f;
        temps[temp].c[2] = 0.0f;
        temps[temp].c[3] = 1.0f;
        for (c = 0; c < components; c++) {
            if (type == 8) {
                uint32_t bits = ldl_le_p(data + c * sizeof(uint32_t));

                memcpy(&temps[temp].c[c], &bits, sizeof(bits));
            } else if (normalize == 2) {
                temps[temp].c[c] = data[c] / 255.0f;
            } else {
                temps[temp].c[c] = data[c];
            }
        }
    }

    if (!imx6_gpu_render_shader_run(s, false, temps)) {
        return false;
    }
    memset(vertex, 0, sizeof(*vertex));
    for (i = 0; i < output_count; i++) {
        uint32_t route = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x810) + i / 4];
        uint32_t temp = (route >> ((i % 4) * 8)) & 0xff;

        if (temp >= temp_count) {
            return false;
        }
        if (i == 0) {
            vertex->position = temps[temp];
        } else {
            vertex->varying[i - 1] = temps[temp];
        }
    }
    vertex->w = vertex->position.c[3];
    if (!isfinite(vertex->w)) {
        return false;
    }
    if (vertex->w < imx6_gpu_render_state_float(
            s, GPU_FE_3D_PA_W_CLIP_LIMIT)) {
        /* The triangle clipper projects an intersection for below-plane W. */
        vertex->x = vertex->y = vertex->z = 0.0f;
        return true;
    }
    return imx6_gpu_render_project_vertex(s, vertex);
}

static bool imx6_gpu_render_surface_address(uint32_t base, uint32_t stride,
                                       uint32_t width, uint32_t x,
                                       uint32_t y, uint32_t bytes_per_pixel,
                                       IMX6GPUSurfaceLayout layout,
                                       hwaddr *address)
{
    uint64_t offset;

    if (x >= width || !stride || !bytes_per_pixel) {
        return false;
    }
    if (layout == IMX6_GPU_SURFACE_LINEAR) {
        offset = (uint64_t)y * stride + (uint64_t)x * bytes_per_pixel;
    } else if (layout == IMX6_GPU_SURFACE_TILED) {
        uint64_t tile_row_pitch = (uint64_t)stride * 4;

        offset = (uint64_t)(y / 4) * tile_row_pitch +
                 (uint64_t)(x / 4) * 16 * bytes_per_pixel +
                 (uint64_t)((y & 3) * 4 + (x & 3)) * bytes_per_pixel;
    } else {
        uint32_t tiles_per_supertile_row = DIV_ROUND_UP(width, 64);
        uint32_t tile_x = x >> 2;
        uint32_t tile_y = y >> 2;
        uint32_t local_x = tile_x & 15;
        uint32_t local_y = tile_y & 15;
        uint32_t tile_index = (local_x & 1) |
                              ((local_y & 1) << 1) |
                              ((local_y & 2) << 1) |
                              ((local_x & 2) << 2) |
                              ((local_x & 4) << 2) |
                              ((local_x & 8) << 2) |
                              ((local_y & 4) << 4) |
                              ((local_y & 8) << 4);
        uint32_t tiles_per_supertile = 16 * 16;
        uint32_t pixel_in_tile = (y & 3) * 4 + (x & 3);
        uint64_t supertile = (uint64_t)(tile_y / 16) *
                             tiles_per_supertile_row + tile_x / 16;

        offset = supertile * tiles_per_supertile * 16 * bytes_per_pixel +
                 (uint64_t)tile_index * 16 * bytes_per_pixel +
                 (uint64_t)pixel_in_tile * bytes_per_pixel;
    }
    if ((uint64_t)base + offset + bytes_per_pixel > UINT32_MAX + 1ULL) {
        return false;
    }
    *address = (hwaddr)base + offset;
    return true;
}

static bool imx6_gpu_render_ts_color_enabled(IMX6GPURendererState *s,
                                         uint32_t surface_base)
{
    return s->chip_model == 0x0880 &&
           (s->state[IMX6_GPU_RENDER_STATE_INDEX(
                IMX6_GPU_RENDER_TS_MEM_CONFIG)] &
            IMX6_GPU_RENDER_TS_COLOR_FAST_CLEAR) &&
           surface_base &&
           s->state[IMX6_GPU_RENDER_STATE_INDEX(
                IMX6_GPU_RENDER_TS_COLOR_SURFACE_BASE)] == surface_base &&
           s->state[IMX6_GPU_RENDER_STATE_INDEX(
                IMX6_GPU_RENDER_TS_COLOR_STATUS_BASE)];
}

static bool imx6_gpu_render_ts_status(IMX6GPURendererState *s,
                                      uint32_t status_base,
                                      uint32_t width, uint32_t x, uint32_t y,
                                      uint32_t *status,
                                      uint32_t *tile_index,
                                      hwaddr *status_address,
                                      uint8_t *status_byte)
{
    uint32_t tiles_per_row, shift;
    uint64_t offset;

    if (!width || x >= width) {
        return false;
    }

    /* GC880 uses two status bits per 4x4 tile. */
    tiles_per_row = DIV_ROUND_UP(width, IMX6_GPU_RENDER_TS_TILE_WIDTH);
    tiles_per_row = ROUND_UP(tiles_per_row, 16);
    *tile_index = (y / IMX6_GPU_RENDER_TS_TILE_HEIGHT) * tiles_per_row +
                  x / IMX6_GPU_RENDER_TS_TILE_WIDTH;
    offset = *tile_index / 4;
    if ((uint64_t)status_base + offset >= UINT32_MAX + 1ULL) {
        return false;
    }
    *status_address = (hwaddr)status_base + offset;
    if (imx6_gpu_render_dma_rw(s, *status_address, MEMTXATTRS_UNSPECIFIED,
                           status_byte, 1, false) != MEMTX_OK) {
        return false;
    }
    shift = (*tile_index & 3) * 2;
    *status = (*status_byte >> shift) & 3;
    return true;
}

static bool imx6_gpu_render_ts_set_status(IMX6GPURendererState *s,
                                      hwaddr status_address,
                                      uint32_t tile_index,
                                      uint8_t status_byte,
                                      uint32_t status)
{
    uint32_t shift = (tile_index & 3) * 2;
    uint8_t value = (status_byte & ~(3U << shift)) | (status << shift);

    return imx6_gpu_render_dma_rw(s, status_address, MEMTXATTRS_UNSPECIFIED,
                              &value, 1, true) == MEMTX_OK;
}

static bool imx6_gpu_render_ts_materialize_tile(IMX6GPURendererState *s,
                                            uint32_t base,
                                            uint32_t stride,
                                            uint32_t width,
                                            uint32_t x, uint32_t y,
                                            bool supertiled,
                                            uint32_t clear_value)
{
    uint32_t tile_x = x & ~(IMX6_GPU_RENDER_TS_TILE_WIDTH - 1);
    uint32_t tile_y = y & ~(IMX6_GPU_RENDER_TS_TILE_HEIGHT - 1);
    uint32_t row_pixels = MIN(tile_x + IMX6_GPU_RENDER_TS_TILE_WIDTH, width) -
                          tile_x;
    uint8_t row_data[IMX6_GPU_RENDER_TS_TILE_WIDTH * sizeof(uint32_t)];
    uint32_t i, ty;

    for (i = 0; i < IMX6_GPU_RENDER_TS_TILE_WIDTH; i++) {
        stl_le_p(row_data + i * sizeof(uint32_t), clear_value);
    }
    for (ty = tile_y; ty < tile_y + IMX6_GPU_RENDER_TS_TILE_HEIGHT; ty++) {
        hwaddr address;

        if (!imx6_gpu_render_surface_address(base, stride, width, tile_x, ty,
                                         sizeof(uint32_t), supertiled,
                                         &address) ||
            imx6_gpu_render_dma_rw(s, address, MEMTXATTRS_UNSPECIFIED,
                               row_data, row_pixels * sizeof(uint32_t),
                               true) != MEMTX_OK) {
            return false;
        }
    }
    return true;
}

static bool imx6_gpu_render_ts_prepare_color_write(IMX6GPURendererState *s,
                                               uint32_t base,
                                               uint32_t stride,
                                               uint32_t width,
                                               uint32_t x, uint32_t y,
                                               bool supertiled)
{
    uint32_t status, tile_index;
    uint32_t clear_value = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        IMX6_GPU_RENDER_TS_COLOR_CLEAR_VALUE)];
    uint32_t status_base = s->state[IMX6_GPU_RENDER_STATE_INDEX(
        IMX6_GPU_RENDER_TS_COLOR_STATUS_BASE)];
    hwaddr status_address;
    uint8_t status_byte;

    if (!imx6_gpu_render_ts_color_enabled(s, base)) {
        if (!s->draw_fragments) {
            trace_imx6_gpu_render_ts_color(base, status_base, 0, x, y, 0);
        }
        return true;
    }
    if (!imx6_gpu_render_ts_status(s,
            status_base,
            width, x, y, &status, &tile_index,
            &status_address, &status_byte)) {
        return false;
    }
    if (!s->draw_fragments) {
        trace_imx6_gpu_render_ts_color(base, status_base, 1, x, y, status);
    }
    if (status != IMX6_GPU_RENDER_TS_CLEAR_STATUS) {
        return true;
    }
    if (!imx6_gpu_render_ts_materialize_tile(s, base, stride, width, x, y,
                                         supertiled, clear_value)) {
        return false;
    }

    return imx6_gpu_render_ts_set_status(s, status_address, tile_index,
                                     status_byte,
                                     IMX6_GPU_RENDER_TS_DIRTY_STATUS);
}

static bool imx6_gpu_render_ts_depth_enabled(IMX6GPURendererState *s,
                                         uint32_t surface_base)
{
    return s->chip_model == 0x0880 && surface_base &&
           (s->state[IMX6_GPU_RENDER_STATE_INDEX(
                IMX6_GPU_RENDER_TS_MEM_CONFIG)] &
            IMX6_GPU_RENDER_TS_DEPTH_FAST_CLEAR) &&
           s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1664)] &&
           s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1668)] == surface_base;
}

static float imx6_gpu_render_edge(float ax, float ay, float bx, float by,
                              float px, float py)
{
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

static bool imx6_gpu_render_interpolate_varying(const IMX6GPUVertex *v,
                                             float w0, float w1, float w2,
                                             IMX6GPUVector *varying)
{
    float reciprocal_w = w0 / v[0].w + w1 / v[1].w + w2 / v[2].w;
    unsigned c;

    if (!isfinite(reciprocal_w) || fabsf(reciprocal_w) < 1.0f / 1.0e20f) {
        return false;
    }
    for (c = 0; c < ARRAY_SIZE(varying->c); c++) {
        varying->c[c] = (w0 * v[0].varying[0].c[c] / v[0].w +
                         w1 * v[1].varying[0].c[c] / v[1].w +
                         w2 * v[2].varying[0].c[c] / v[2].w) / reciprocal_w;
        if (!isfinite(varying->c[c])) {
            return false;
        }
    }
    return true;
}

static bool imx6_gpu_render_top_left_edge(const IMX6GPUVertex *a,
                                      const IMX6GPUVertex *b, float area)
{
    float dx = area < 0.0f ? b->x - a->x : a->x - b->x;
    float dy = area < 0.0f ? b->y - a->y : a->y - b->y;

    /* Screen coordinates grow downwards; own top and left shared edges. */
    return dy < 0.0f || (dy == 0.0f && dx > 0.0f);
}

static bool imx6_gpu_render_edge_covered(float weight, bool top_left)
{
    const float epsilon = 0.000001f;

    return weight > epsilon || (weight >= -epsilon && top_left);
}

static bool imx6_gpu_render_depth_test(IMX6GPURendererState *s, uint32_t x,
                                   uint32_t y, uint32_t width, float depth,
                                   bool *write_depth, bool *depth_pass)
{
    uint32_t config = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1400)];
    uint32_t pipe_address =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1480)];
    uint32_t address = pipe_address ? pipe_address :
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1410)];
    uint32_t stride = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1414)];
    uint32_t compare = (config >> 8) & 7;
    uint32_t ts_status = 0, ts_tile_index = 0;
    uint32_t ts_status_base = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1664)];
    uint32_t ts_clear_value = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x166c)];
    bool ts_enabled = imx6_gpu_render_ts_depth_enabled(s, address);
    bool ts_clear = false;
    float near_value, far_value, normalize;
    uint32_t value, previous;
    uint32_t previous_data;
    uint8_t data[sizeof(uint32_t)];
    uint8_t ts_status_byte = 0;
    hwaddr ts_status_address = 0;
    hwaddr target;

    *write_depth = false;
    *depth_pass = false;
    if ((config & 3) == 0 || (config & (1U << 24))) {
        *depth_pass = true;
        return true;
    }
    s->draw_depth_samples++;
    if ((config & (1U << 4)) == 0 || !address ||
        !imx6_gpu_render_surface_address(address, stride, width, x, y, 4,
                                     config & (1U << 26) ?
                                     IMX6_GPU_SURFACE_SUPERTILED :
                                     IMX6_GPU_SURFACE_TILED, &target)) {
        return false;
    }
    if (ts_enabled) {
        if (!imx6_gpu_render_ts_status(s, ts_status_base, width, x, y,
                                   &ts_status, &ts_tile_index,
                                   &ts_status_address, &ts_status_byte)) {
            return false;
        }
        ts_clear = ts_status == IMX6_GPU_RENDER_TS_CLEAR_STATUS;
    }
    if (ts_clear) {
        previous_data = ts_clear_value;
    } else if (ts_enabled) {
        if (imx6_gpu_render_dma_rw(s, target, MEMTXATTRS_UNSPECIFIED, data,
                               sizeof(data), false) != MEMTX_OK) {
            return false;
        }
        previous_data = ldl_le_p(data);
    } else if (!imx6_gpu_render_fragment_cache_access(
                   s, true, target, &previous_data, false)) {
        return false;
    }
    previous = previous_data >> 8;
    near_value = imx6_gpu_render_state_float(s, 0x1404);
    far_value = imx6_gpu_render_state_float(s, 0x1408);
    normalize = imx6_gpu_render_state_float(s, 0x140c);
    if (!isfinite(depth) || !isfinite(near_value) || !isfinite(far_value) ||
        !isfinite(normalize)) {
        return false;
    }
    {
        float normalized = CLAMP(near_value +
                                 depth * (far_value - near_value),
                                 0.0f, 1.0f) * normalize;

        if (!isfinite(normalized)) {
            return false;
        }
        value = llroundf(CLAMP(normalized, 0.0f, 0x00ffffff));
    }
    if (!imx6_gpu_render_depth_compare_pass(compare, value, previous)) {
        /* A failed comparison drops this fragment; it is not a FE fault. */
        return true;
    }
    s->draw_depth_passes++;
    *depth_pass = true;
    *write_depth = config & (1U << 12);
    if (*write_depth) {
        if (ts_clear) {
            if (!imx6_gpu_render_ts_materialize_tile(
                    s, address, stride, width, x, y,
                    config & (1U << 26), ts_clear_value)) {
                return false;
            }
            if (!imx6_gpu_render_ts_set_status(s, ts_status_address,
                                           ts_tile_index, ts_status_byte,
                                           IMX6_GPU_RENDER_TS_DIRTY_STATUS)) {
                return false;
            }
        }
        previous_data = (value << 8) | (previous_data & 0xff);
        if (ts_enabled) {
            stl_le_p(data, previous_data);
            if (imx6_gpu_render_dma_rw(s, target,
                                       MEMTXATTRS_UNSPECIFIED, data,
                                       sizeof(data), true) != MEMTX_OK) {
                return false;
            }
        } else if (!imx6_gpu_render_fragment_cache_access(
                       s, true, target, &previous_data, true)) {
            return false;
        }
    }
    return true;
}

static uint32_t imx6_gpu_render_logic_op(uint32_t op, uint32_t src,
                                         uint32_t dst)
{
    switch (op) {
    case 0:  /* CLEAR */
        return 0;
    case 1:  /* NOR */
        return ~(src | dst);
    case 2:  /* AND_INVERTED */
        return ~src & dst;
    case 3:  /* COPY_INVERTED */
        return ~src;
    case 4:  /* AND_REVERSE */
        return src & ~dst;
    case 5:  /* INVERT */
        return ~dst;
    case 6:  /* XOR */
        return src ^ dst;
    case 7:  /* NAND */
        return ~(src & dst);
    case 8:  /* AND */
        return src & dst;
    case 9:  /* EQUIV */
        return ~(src ^ dst);
    case 10: /* NOOP */
        return dst;
    case 11: /* OR_INVERTED */
        return ~src | dst;
    case 12: /* COPY */
        return src;
    case 13: /* OR_REVERSE */
        return src | ~dst;
    case 14: /* OR */
        return src | dst;
    case 15: /* SET */
        return UINT32_MAX;
    default:
        g_assert_not_reached();
    }
}

static uint32_t imx6_gpu_render_color_base(IMX6GPURendererState *s)
{
    uint32_t pipe_base = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1460)];

    return pipe_base ? pipe_base :
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1430)];
}

static bool imx6_gpu_render_write_color(IMX6GPURendererState *s, uint32_t x,
                                    uint32_t y, uint32_t width,
                                    const IMX6GPUVector *color)
{
    uint32_t config = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x142c)];
    uint32_t format = (config & (1U << 4)) ? (config >> 24) & 0x7f :
                                             config & 0xf;
    uint32_t base = imx6_gpu_render_color_base(s);
    uint32_t stride = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1434)];
    uint32_t blend = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1428)];
    uint32_t logic_op_state = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x14a4)];
    uint32_t logic_op = logic_op_state ? logic_op_state & 0xf : 12;
    uint32_t mask = (config >> 8) & 0xf;
    uint32_t source_alpha;
    uint8_t data[sizeof(uint32_t)];
    uint32_t old_pixel = 0, pixel;
    bool fragment_cache;
    float result[4];
    float source[4];
    float destination[4];
    float blend_constant[4];
    hwaddr target = 0;
    unsigned i;

    if ((format != 5 && format != 6) || stride < width * 4 || !base ||
        !imx6_gpu_render_surface_address(base, stride, width, x, y, 4,
                                     config & (1U << 20) ?
                                     IMX6_GPU_SURFACE_SUPERTILED :
                                     IMX6_GPU_SURFACE_TILED, &target)) {
        trace_imx6_gpu_render_color_reject(1, x, y, config, base, stride,
                                       blend, format, target);
        return false;
    }
    if ((blend & 1) && logic_op != 12) {
        trace_imx6_gpu_render_color_reject(7, x, y, config, base, stride,
                                           blend, format, target);
        return false;
    }
    if (!imx6_gpu_render_ts_prepare_color_write(s, base, stride, width, x, y,
                                            config & (1U << 20))) {
        trace_imx6_gpu_render_color_reject(6, x, y, config, base, stride,
                                       blend, format, target);
        return false;
    }
    fragment_cache = !imx6_gpu_render_ts_color_enabled(s, base);
    for (i = 0; i < 4; i++) {
        source[i] = result[i] = CLAMP(color->c[i], 0.0f, 1.0f);
    }
    source_alpha = lrintf(result[3] * 255.0f);
    if (blend & 1) {
        uint32_t src_func = (blend >> 4) & 0xf;
        uint32_t dst_func = (blend >> 8) & 0xf;
        uint32_t equation = (blend >> 12) & 7;
        uint32_t src_alpha_func = (blend >> 20) & 0xf;
        uint32_t dst_alpha_func = (blend >> 24) & 0xf;
        uint32_t alpha_equation = (blend >> 28) & 7;
        bool separate_alpha = blend & (1U << 16);
        uint32_t constant = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1424)];

        if (equation != 0 ||
            (src_func != 1 && src_func != 13) ||
            (dst_func != 3 && dst_func != 5) ||
            (separate_alpha &&
             (alpha_equation != 0 ||
              (src_alpha_func != 1 && src_alpha_func != 13) ||
              (dst_alpha_func != 3 && dst_alpha_func != 5)))) {
            trace_imx6_gpu_render_color_reject(2, x, y, config, base, stride,
                                           blend, format, target);
            return false;
        }
        if (fragment_cache ?
            !imx6_gpu_render_fragment_cache_access(s, false, target,
                                                    &old_pixel, false) :
            imx6_gpu_render_dma_rw(s, target, MEMTXATTRS_UNSPECIFIED, data,
                                   sizeof(data), false) != MEMTX_OK) {
            trace_imx6_gpu_render_color_reject(3, x, y, config, base, stride,
                                           blend, format, target);
            return false;
        }
        if (!fragment_cache) {
            old_pixel = ldl_le_p(data);
        }
        if (format == 5) {
            old_pixel |= 0xff000000;
        }
        destination[0] = ((old_pixel >> 16) & 0xff) / 255.0f;
        destination[1] = ((old_pixel >> 8) & 0xff) / 255.0f;
        destination[2] = (old_pixel & 0xff) / 255.0f;
        destination[3] = ((old_pixel >> 24) & 0xff) / 255.0f;
        blend_constant[0] = ((constant >> 16) & 0xff) / 255.0f;
        blend_constant[1] = ((constant >> 8) & 0xff) / 255.0f;
        blend_constant[2] = (constant & 0xff) / 255.0f;
        blend_constant[3] = ((constant >> 24) & 0xff) / 255.0f;
        for (i = 0; i < 4; i++) {
            uint32_t src_factor = separate_alpha && i == 3 ?
                                  src_alpha_func : src_func;
            uint32_t dst_factor = separate_alpha && i == 3 ?
                                  dst_alpha_func : dst_func;
            float src_value = src_factor == 1 ? 1.0f : blend_constant[i];
            float dst_value = dst_factor == 3 ? 1.0f - source[i] :
                                               1.0f - source[3];

            result[i] = source[i] * src_value +
                        destination[i] * dst_value;
        }
    } else if (mask != 0xf || logic_op != 12) {
        if (fragment_cache ?
            !imx6_gpu_render_fragment_cache_access(s, false, target,
                                                    &old_pixel, false) :
            imx6_gpu_render_dma_rw(s, target, MEMTXATTRS_UNSPECIFIED, data,
                                   sizeof(data), false) != MEMTX_OK) {
            trace_imx6_gpu_render_color_reject(4, x, y, config, base, stride,
                                           blend, format, target);
            return false;
        }
        if (!fragment_cache) {
            old_pixel = ldl_le_p(data);
        }
        if (format == 5) {
            old_pixel |= 0xff000000;
        }
    }
    for (i = 0; i < ARRAY_SIZE(result); i++) {
        if (!isfinite(result[i])) {
            return false;
        }
    }
    pixel = ((uint32_t)(format == 5 ? 0xff :
                        lrintf(CLAMP(result[3], 0.0f, 1.0f) * 255.0f))
             << 24) |
            ((uint32_t)lrintf(CLAMP(result[0], 0.0f, 1.0f) * 255.0f)
             << 16) |
            ((uint32_t)lrintf(CLAMP(result[1], 0.0f, 1.0f) * 255.0f)
             << 8) |
            (uint32_t)lrintf(CLAMP(result[2], 0.0f, 1.0f) * 255.0f);
    pixel = imx6_gpu_render_logic_op(logic_op, pixel, old_pixel);
    if (!(mask & 8)) {
        pixel = (pixel & 0x00ffffff) | (old_pixel & 0xff000000);
    }
    if (!(mask & 4)) {
        pixel = (pixel & 0xff00ffff) | (old_pixel & 0x00ff0000);
    }
    if (!(mask & 2)) {
        pixel = (pixel & 0xffff00ff) | (old_pixel & 0x0000ff00);
    }
    if (!(mask & 1)) {
        pixel = (pixel & 0xffffff00) | (old_pixel & 0x000000ff);
    }
    stl_le_p(data, pixel);
    if (fragment_cache ?
        !imx6_gpu_render_fragment_cache_access(s, false, target, &pixel,
                                                true) :
        imx6_gpu_render_dma_rw(s, target, MEMTXATTRS_UNSPECIFIED, data,
                               sizeof(data), true) != MEMTX_OK) {
        trace_imx6_gpu_render_color_reject(5, x, y, config, base, stride,
                                       blend, format, target);
        return false;
    }
    s->draw_fragments++;
    s->draw_nonzero_source_alpha += source_alpha != 0;
    s->draw_min_source_alpha = MIN(s->draw_min_source_alpha, source_alpha);
    s->draw_max_source_alpha = MAX(s->draw_max_source_alpha, source_alpha);
    s->draw_max_dest_alpha = MAX(s->draw_max_dest_alpha, pixel >> 24);
    return true;
}

static bool imx6_gpu_render_project_vertex(IMX6GPURendererState *s,
                                           IMX6GPUVertex *vertex)
{
    float w = vertex->position.c[3];

    if (!isfinite(w) || fabsf(w) < 0.00000000000000000001f) {
        return false;
    }
    vertex->w = w;
    vertex->x = vertex->position.c[0] / w *
                imx6_gpu_render_state_fixed16(s, 0xa00) +
                imx6_gpu_render_state_fixed16(s, 0xa0c);
    vertex->y = vertex->position.c[1] / w *
                imx6_gpu_render_state_fixed16(s, 0xa04) +
                imx6_gpu_render_state_fixed16(s, 0xa10);
    vertex->z = vertex->position.c[2] / w *
                imx6_gpu_render_state_float(s, 0xa08) +
                imx6_gpu_render_state_float(s, 0xa14);
    return isfinite(vertex->x) && isfinite(vertex->y) &&
           isfinite(vertex->z) &&
           fabsf(vertex->x) <= IMX6_GPU_RENDER_MAX_SCREEN_COORD &&
           fabsf(vertex->y) <= IMX6_GPU_RENDER_MAX_SCREEN_COORD &&
           fabsf(vertex->z) <= IMX6_GPU_RENDER_MAX_SCREEN_COORD;
}

static bool imx6_gpu_render_raster_triangle_projected(
    IMX6GPURendererState *s, const IMX6GPUVertex *v)
{
    uint32_t stride = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1434)];
    uint32_t pixel_temp_count =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(
            GPU_FE_3D_PIXEL_TEMP_CONTROL)] &
        GPU_FE_3D_PIXEL_TEMP_COUNT_MASK;
    uint32_t width = pixel_temp_count < 2 ? 0 : stride / 4;
    uint32_t height;
    float clip_right = imx6_gpu_render_state_fixed16(s, 0xc20);
    float clip_bottom = imx6_gpu_render_state_fixed16(s, 0xc24);
    float scissor_left = imx6_gpu_render_state_fixed16(s, 0xc00);
    float scissor_top = imx6_gpu_render_state_fixed16(s, 0xc04);
    float scissor_right = imx6_gpu_render_state_fixed16(s, 0xc08);
    float scissor_bottom = imx6_gpu_render_state_fixed16(s, 0xc0c);
    float area;
    bool top_left0, top_left1, top_left2;
    int32_t x0, y0, x1, y1, x, y;

    if (!width || width > 4096 || !isfinite(clip_right) ||
        !isfinite(clip_bottom) || !isfinite(scissor_left) ||
        !isfinite(scissor_top) || !isfinite(scissor_right) ||
        !isfinite(scissor_bottom)) {
        trace_imx6_gpu_render_raster_reject(1, 0, 0, 0);
        return false;
    }
    area = imx6_gpu_render_edge(v[0].x, v[0].y, v[1].x, v[1].y,
                                v[2].x, v[2].y);
    if (!isfinite(area)) {
        trace_imx6_gpu_render_raster_reject(1, 0, 0, 0);
        return false;
    }
    if (MIN(clip_bottom, scissor_bottom) <= 0.0f ||
        MIN(clip_right, scissor_right) <= 0.0f) {
        trace_imx6_gpu_render_raster_reject(2, 0, 0, 0);
        return true;
    }
    /*
     * Degenerate triangles have no covered pixels; the hardware rasterizer
     * naturally discards them, including zero-area glyph/edge triangles.
     */
    if (fabsf(area) < 0.000000000001f) {
        trace_imx6_gpu_render_raster_reject(3, 0, 0, 0);
        return true;
    }
    top_left0 = imx6_gpu_render_top_left_edge(&v[1], &v[2], area);
    top_left1 = imx6_gpu_render_top_left_edge(&v[2], &v[0], area);
    top_left2 = imx6_gpu_render_top_left_edge(&v[0], &v[1], area);
    height = MIN((uint32_t)ceilf(MIN(clip_bottom, scissor_bottom)), 4096);
    x0 = floorf(CLAMP(MIN(v[0].x, MIN(v[1].x, v[2].x)),
                      0.0f, (float)width - 1));
    y0 = floorf(CLAMP(MIN(v[0].y, MIN(v[1].y, v[2].y)),
                      0.0f, (float)height - 1));
    x1 = ceilf(CLAMP(MAX(v[0].x, MAX(v[1].x, v[2].x)),
                     0.0f, (float)width - 1));
    y1 = ceilf(CLAMP(MAX(v[0].y, MAX(v[1].y, v[2].y)),
                     0.0f, (float)height - 1));
    clip_right = MIN(clip_right, scissor_right);
    clip_bottom = MIN(clip_bottom, scissor_bottom);
    if (clip_right <= 0.0f || clip_bottom <= 0.0f) {
        return true;
    }
    /*
     * Captures suggest 16.16 endpoints; fractional GC880 edge coverage is
     * unverified. The current renderer treats pixel centers as samples.
     */
    x1 = MIN(x1, (int32_t)floorf(clip_right - 0.5f));
    y1 = MIN(y1, (int32_t)floorf(clip_bottom - 0.5f));
    x0 = MAX(x0, (int32_t)ceilf(MAX(0.0f, scissor_left) - 0.5f));
    y0 = MAX(y0, (int32_t)ceilf(MAX(0.0f, scissor_top) - 0.5f));
    if (x0 > x1 || y0 > y1) {
        return true;
    }
    uint64_t raster_pixels = (uint64_t)(x1 - x0 + 1) * (y1 - y0 + 1);
    if (raster_pixels > IMX6_GPU_RENDER_MAX_RASTER_PIXELS -
                         s->draw_raster_pixels ||
        raster_pixels > IMX6_GPU_RENDER_MAX_RASTER_PIXELS -
                         s->core->render_submission_raster_pixels) {
        trace_imx6_gpu_render_raster_reject(7, x0, y0, 0);
        return false;
    }
    s->draw_raster_pixels += (uint64_t)(x1 - x0 + 1) * (y1 - y0 + 1);
    s->core->render_submission_raster_pixels += raster_pixels;

    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            float px = x + 0.5f;
            float py = y + 0.5f;
            float w0 = imx6_gpu_render_edge(v[1].x, v[1].y,
                                        v[2].x, v[2].y, px, py) / area;
            float w1 = imx6_gpu_render_edge(v[2].x, v[2].y,
                                        v[0].x, v[0].y, px, py) / area;
            float w2 = 1.0f - w0 - w1;
            IMX6GPUVector temps[GPU_FE_3D_TEMP_REGISTER_COUNT] = { 0 };
            IMX6GPUVector color;
            bool write_depth;
            bool depth_pass;
            uint32_t output_reg;

            if (!imx6_gpu_render_edge_covered(w0, top_left0) ||
                !imx6_gpu_render_edge_covered(w1, top_left1) ||
                !imx6_gpu_render_edge_covered(w2, top_left2)) {
                continue;
            }
            if (!imx6_gpu_render_interpolate_varying(v, w0, w1, w2,
                                                 &temps[1])) {
                trace_imx6_gpu_render_raster_reject(6, x, y, 0);
                return false;
            }
            s->draw_varying_alpha_samples++;
            output_reg = lrintf(CLAMP(temps[1].c[3], 0.0f, 1.0f) * 255.0f);
            s->draw_varying_min_alpha = MIN(s->draw_varying_min_alpha,
                                            output_reg);
            s->draw_varying_max_alpha = MAX(s->draw_varying_max_alpha,
                                            output_reg);
            if (!imx6_gpu_render_shader_run(s, true, temps)) {
                trace_imx6_gpu_render_raster_reject(2, x, y,
                    s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1004)]);
                return false;
            }
            output_reg = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1004)];
            if (output_reg >= pixel_temp_count) {
                trace_imx6_gpu_render_raster_reject(3, x, y, output_reg);
                return false;
            }
            color = temps[output_reg];
            if (!imx6_gpu_render_depth_test(s, x, y, width,
                                        w0 * v[0].z + w1 * v[1].z +
                                        w2 * v[2].z, &write_depth,
                                        &depth_pass)) {
                trace_imx6_gpu_render_raster_reject(4, x, y, output_reg);
                return false;
            }
            if (!depth_pass) {
                continue;
            }
            if (!imx6_gpu_render_write_color(s, x, y, width, &color)) {
                trace_imx6_gpu_render_raster_reject(5, x, y, output_reg);
                return false;
            }
            (void)write_depth;
        }
    }
    return true;
}

static bool imx6_gpu_render_raster_triangle(IMX6GPURendererState *s,
                                             const IMX6GPUVertex *vertices)
{
    IMX6GPUVertex input[3], polygon[4] = { 0 };
    GC880ClipVertex clip_input[3], clipped[4];
    unsigned int polygon_count;
    float clip_limit = imx6_gpu_render_state_float(s,
                                                   GPU_FE_3D_PA_W_CLIP_LIMIT);

    if (!isfinite(clip_limit) || clip_limit < 0.0f ||
        clip_limit > 65536.0f) {
        return false;
    }
    memcpy(input, vertices, sizeof(input));

    if (clip_limit == 0.0f) {
        for (unsigned int i = 0; i < ARRAY_SIZE(input); i++) {
            if (!imx6_gpu_render_project_vertex(s, &input[i])) {
                return false;
            }
        }
        return imx6_gpu_render_raster_triangle_projected(s, input);
    }

    /* Clip the homogeneous triangle against the captured minimum-W plane. */
    for (unsigned int i = 0; i < ARRAY_SIZE(input); i++) {
        for (unsigned int c = 0; c < 4; c++) {
            clip_input[i].position[c] = input[i].position.c[c];
        }
        for (unsigned int varying = 0; varying < 16; varying++) {
            for (unsigned int c = 0; c < 4; c++) {
                clip_input[i].varying[varying][c] =
                    input[i].varying[varying].c[c];
            }
        }
    }
    polygon_count = gc880_clip_triangle_w(clip_input, clip_limit, clipped);
    for (unsigned int i = 0; i < polygon_count; i++) {
        for (unsigned int c = 0; c < 4; c++) {
            polygon[i].position.c[c] = clipped[i].position[c];
        }
        for (unsigned int varying = 0; varying < 16; varying++) {
            for (unsigned int c = 0; c < 4; c++) {
                polygon[i].varying[varying].c[c] =
                    clipped[i].varying[varying][c];
            }
        }
        if (!imx6_gpu_render_project_vertex(s, &polygon[i])) {
            return false;
        }
    }

    if (polygon_count < 3) {
        return true;
    }
    for (unsigned int i = 1; i + 1 < polygon_count; i++) {
        IMX6GPUVertex triangle[] = { polygon[0], polygon[i], polygon[i + 1] };

        if (!imx6_gpu_render_raster_triangle_projected(s, triangle)) {
            return false;
        }
    }
    return true;
}

static bool imx6_gpu_render_draw_instanced(IMX6GPURendererState *s,
                                           hwaddr address, uint32_t header)
{
    uint32_t count, start, padding;
    uint32_t vertex_count = 0, instance_count = 0;
    uint32_t primitive = (header >> 16) & 0xf;
    bool indexed = header & (1U << 20);
    uint32_t index_type = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x648)] & 3;
    uint32_t index_address = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x644)];
    uint32_t input_count =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(
            GPU_FE_3D_VERTEX_INPUT_COUNT)] &
        GPU_FE_3D_VERTEX_INPUT_COUNT_MASK;
    uint32_t first_stride =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x6a0)] & 0xff;
    uint32_t second_stride =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x6a0) + 1] & 0xff;
    bool captured_layout =
        first_stride == 0x14 && second_stride == 4;
    uint32_t stream_mask = 0;
    uint32_t last;
    uint32_t raster_vertex_count;
    uint32_t i;
    uint32_t index_size;
    uint32_t reject_stage = 0;
    uint32_t fan_reuse_hits = 0;
    uint32_t fan_anchor_fetches = 0;
    bool vertex_reuse =
        s->state[IMX6_GPU_RENDER_STATE_INDEX(
            GPU_FE_3D_VERTEX_ELEMENT_CONFIG)] &
        GPU_FE_3D_VERTEX_ELEMENT_CONFIG_REUSE;
    float min_x = INFINITY, min_y = INFINITY;
    float max_x = -INFINITY, max_y = -INFINITY;
    IMX6GPUVertex triangle[3];

    trace_imx6_gpu_render_render_target(
        address - 4 * sizeof(uint32_t),
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x142c)],
        imx6_gpu_render_color_base(s),
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1434)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1604)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1608)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x160c)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1610)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1614)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1620)]);

    /* DRAW_INSTANCED is a four-word packet: header, counts, start, padding. */
    reject_stage = 1;
    if (!imx6_gpu_render_dma_read32(s, address, &count) ||
        !imx6_gpu_render_dma_read32(s, address + 4, &start) ||
        !imx6_gpu_render_dma_read32(s, address + 8, &padding)) {
        trace_imx6_gpu_render_draw_reject(address - 4 * sizeof(uint32_t),
                                      reject_stage, vertex_count,
                                      input_count, index_address, indexed);
        return false;
    }
    (void)padding;

    vertex_count = count & 0x00ffffff;
raster_vertex_count = primitive == IMX6_GPU_RENDER_PRIMITIVE_TRIANGLE_FAN ?
        vertex_count :
        imx6_gpu_render_triangle_list_vertex_count(vertex_count);
    instance_count = (header & 0xffff) | ((count >> 8) & 0x00ff0000);
    if (s->chip_model != 0x0880 || !vertex_count ||
        vertex_count > IMX6_GPU_RENDER_MAX_DRAW_VERTICES ||
        instance_count != 1 ||
        (primitive != IMX6_GPU_RENDER_PRIMITIVE_TRIANGLES &&
         primitive != IMX6_GPU_RENDER_PRIMITIVE_TRIANGLE_FAN) ||
        (primitive == IMX6_GPU_RENDER_PRIMITIVE_TRIANGLE_FAN && indexed) ||
        (primitive == IMX6_GPU_RENDER_PRIMITIVE_TRIANGLE_FAN &&
         vertex_count < 3)) {
        reject_stage = 2;
        goto unsupported;
    }

    /* This renderer implements the GC880 solid triangle fill path only. */
    if ((s->state[IMX6_GPU_RENDER_STATE_INDEX(GPU_FE_3D_PA_CONFIG)] &
         GPU_FE_3D_PA_CONFIG_FILL_MASK) != GPU_FE_3D_PA_CONFIG_FILL_SOLID) {
        reject_stage = 11;
        goto unsupported;
    }

    if (indexed) {
        switch (index_type) {
        case 0:
            index_size = 1;
            break;
        case 1:
            index_size = 2;
            break;
        case 2:
            index_size = 4;
            break;
        default:
            reject_stage = 3;
            goto unsupported;
        }
        if (!index_address ||
            (uint64_t)index_address +
            ((uint64_t)start + vertex_count) * index_size >
            UINT32_MAX + 1ULL) {
            reject_stage = 4;
            goto invalid;
        }
        index_address += start * index_size;
        if (vertex_count == 108 || vertex_count == 114 ||
            vertex_count == 546) {
            hwaddr physical = 0;
            bool translated = imx6_gpu_render_translate_address(
                s, index_address, &physical);

            trace_imx6_gpu_render_draw_index_capture(
                address - 4 * sizeof(uint32_t), index_address, translated,
                physical, index_size, vertex_count,
                (uint64_t)vertex_count * index_size);
        }
        last = 0;
        for (i = 0; i < vertex_count; i++) {
            uint8_t index_data[sizeof(uint32_t)];
            uint32_t value;

            if (imx6_gpu_render_dma_rw(s,
                                   (hwaddr)index_address + i * index_size,
                                   MEMTXATTRS_UNSPECIFIED, index_data,
                                   index_size, false) != MEMTX_OK) {
                reject_stage = 5;
                goto invalid;
            }
            switch (index_size) {
            case 1:
                value = index_data[0];
                break;
            case 2:
                value = lduw_le_p(index_data);
                break;
            default:
                value = ldl_le_p(index_data);
                break;
            }
            last = MAX(last, value);
        }
    } else {
        if (vertex_count - 1 > UINT32_MAX - start) {
            reject_stage = 6;
            goto invalid;
        }
        last = start + vertex_count - 1;
    }

    /* Collect the vertex streams used by the active FE input declarations. */
    if (!input_count || input_count > 16) {
        goto invalid;
    }
    /*
     * The captured interleaved layout uses a 20-byte first stream and a
     * four-byte second stream. Preserve the existing tested 16/4 and 8/8
     * layouts, whose descriptors can span record boundaries.
     */
    for (i = 0; i < input_count; i++) {
        uint32_t element = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x600) + i];
        uint32_t stream = (element >> 8) & 7;
        uint32_t type = element & 0xf;
        uint32_t number = (element >> 12) & 3;
        uint32_t components = number ? number : 4;
        uint32_t start = (element >> 16) & 0xff;
        uint32_t bytes_per_component = type == 8 ? sizeof(uint32_t) :
                                                       sizeof(uint8_t);
        uint32_t stride = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x6a0) +
                                   stream] & 0xff;

        if (captured_layout &&
            start + components * bytes_per_component > stride) {
            reject_stage = 7;
            goto invalid;
        }
        stream_mask |= 1U << stream;
    }

    /* Validate each referenced stream's last vertex span. */
    for (i = 0; i < 8; i++) {
        uint32_t vertex_address, vertex_stride;

        if (!(stream_mask & (1U << i))) {
            continue;
        }
        vertex_address = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x680) + i];
        vertex_stride = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x6a0) + i] & 0xff;
        if (!vertex_stride || !vertex_address ||
            (uint64_t)vertex_address + (uint64_t)last * vertex_stride +
            vertex_stride > UINT32_MAX + 1ULL) {
            reject_stage = 7;
            goto invalid;
        }
    }

    s->draw_fragments = 0;
    s->draw_nonzero_source_alpha = 0;
    s->draw_min_source_alpha = 255;
    s->draw_max_source_alpha = 0;
    s->draw_max_dest_alpha = 0;
    s->draw_a8_texels = 0;
    s->draw_a8_min_alpha = 255;
    s->draw_a8_max_alpha = 0;
    s->draw_varying_alpha_samples = 0;
    s->draw_varying_min_alpha = 255;
    s->draw_varying_max_alpha = 0;
    s->draw_depth_samples = 0;
    s->draw_depth_passes = 0;
    s->draw_texture_alpha_samples = 0;
    s->draw_texture_min_alpha = 255;
    s->draw_texture_max_alpha = 0;
    s->draw_raster_pixels = 0;
    s->draw_shader_steps = 0;
    s->draw_texture_cache_hits = 0;
    s->draw_texture_cache_misses = 0;

    if (vertex_count == 108 || vertex_count == 114 || vertex_count == 204 ||
        vertex_count == 258 || vertex_count == 546) {
        trace_imx6_gpu_render_draw_marker(address - 4 * sizeof(uint32_t), 0,
                                      qemu_clock_get_ns(QEMU_CLOCK_REALTIME),
                                      qemu_clock_get_ns(QEMU_CLOCK_HOST));
        imx6_gpu_render_trace_text_shader(
            s, address - 4 * sizeof(uint32_t), false);
        imx6_gpu_render_trace_text_shader(
            s, address - 4 * sizeof(uint32_t), true);
    }

    /* Fetch and execute the GC880 vertex shader for this draw's vertices. */
    for (i = 0; i < vertex_count; i++) {
        uint32_t vertex_index;
        IMX6GPUVertex vertex;

        if (indexed) {
            uint8_t index_data[sizeof(uint32_t)];

            if (imx6_gpu_render_dma_rw(s,
                                   (hwaddr)index_address + i * index_size,
                                   MEMTXATTRS_UNSPECIFIED, index_data,
                                   index_size, false) != MEMTX_OK) {
                reject_stage = 8;
                goto invalid;
            }
            switch (index_size) {
            case 1:
                vertex_index = index_data[0];
                break;
            case 2:
                vertex_index = lduw_le_p(index_data);
                break;
            default:
                vertex_index = ldl_le_p(index_data);
                break;
            }
        } else {
            vertex_index = start + i;
        }
        reject_stage = 9;
        if (!imx6_gpu_render_fetch_vertex(s, vertex_index, &vertex)) {
            goto unsupported;
        }
        if (vertex_count == 108 || vertex_count == 114 || vertex_count == 204 ||
            vertex_count == 258 || vertex_count == 546) {
            uint32_t x, y, u, v;

            memcpy(&x, &vertex.x, sizeof(x));
            memcpy(&y, &vertex.y, sizeof(y));
            memcpy(&u, &vertex.varying[0].c[0], sizeof(u));
            memcpy(&v, &vertex.varying[0].c[1], sizeof(v));
            trace_imx6_gpu_render_vertex_sample(
                address - 4 * sizeof(uint32_t), vertex_index, x, y, u, v);
        }
        min_x = MIN(min_x, vertex.x);
        min_y = MIN(min_y, vertex.y);
        max_x = MAX(max_x, vertex.x);
        max_y = MAX(max_y, vertex.y);
        reject_stage = 10;
        if (primitive == IMX6_GPU_RENDER_PRIMITIVE_TRIANGLE_FAN) {
            /* GL_TRIANGLE_FAN emits (v0, v[n - 1], vn) for n >= 2. */
            if (i == 0) {
                triangle[0] = vertex;
            } else if (i == 1) {
                triangle[1] = vertex;
            } else {
                triangle[2] = vertex;
                if (vertex_reuse) {
                    fan_reuse_hits++;
                } else {
                    /* Without FE reuse, fetch the fan anchor for each face. */
                    if (!imx6_gpu_render_fetch_vertex(s, start,
                                                      &triangle[0])) {
                        goto unsupported;
                    }
                    fan_anchor_fetches++;
                }
                if (!imx6_gpu_render_raster_triangle(s, triangle)) {
                    goto unsupported;
                }
                triangle[1] = triangle[2];
            }
        } else {
            triangle[i % 3] = vertex;
            /* GL_TRIANGLES ignores an incomplete trailing group. */
            if (i < raster_vertex_count && i % 3 == 2 &&
                !imx6_gpu_render_raster_triangle(s, triangle)) {
                goto unsupported;
            }
        }
    }

    if (primitive == IMX6_GPU_RENDER_PRIMITIVE_TRIANGLE_FAN) {
        trace_imx6_gpu_render_vertex_reuse(
            address - 4 * sizeof(uint32_t), vertex_reuse,
            fan_reuse_hits, fan_anchor_fetches);
    }

    if (vertex_count == 108 || vertex_count == 114 || vertex_count == 204 ||
        vertex_count == 258 || vertex_count == 546) {
        uint32_t input;
        uint32_t traced_stream_mask = 0;

        for (input = 0; input < input_count; input++) {
            trace_imx6_gpu_render_draw_input(
                address - 4 * sizeof(uint32_t), input,
                s->state[IMX6_GPU_RENDER_STATE_INDEX(0x600) + input],
                s->state[IMX6_GPU_RENDER_STATE_INDEX(0x820) + input / 4]);
        }
        for (input = 0; input < input_count; input++) {
            uint32_t element, stream, stride;
            uint32_t base;
            hwaddr physical = 0;
            bool translated;

            element = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x600) + input];
            stream = (element >> 8) & 7;
            if (traced_stream_mask & (1U << stream)) {
                continue;
            }
            traced_stream_mask |= 1U << stream;
            stride = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x6a0) + stream] &
                     0xff;
            base = s->state[IMX6_GPU_RENDER_STATE_INDEX(0x680) + stream];
            translated = imx6_gpu_render_translate_address(s, base, &physical);
            trace_imx6_gpu_render_draw_stream_capture(
                address - 4 * sizeof(uint32_t), input, stream, element,
                s->state[IMX6_GPU_RENDER_STATE_INDEX(0x820) + input / 4],
                base, translated, physical, stride,
                (uint64_t)(last + 1) * stride);
        }
    }
    trace_imx6_gpu_render_draw_bounds(
        address - 4 * sizeof(uint32_t), vertex_count, input_count,
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1004)],
        lrintf(CLAMP(min_x, -32768.0f, 32767.0f)),
        lrintf(CLAMP(min_y, -32768.0f, 32767.0f)),
        lrintf(CLAMP(max_x, -32768.0f, 32767.0f)),
        lrintf(CLAMP(max_y, -32768.0f, 32767.0f)),
        imx6_gpu_render_color_base(s),
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1434)]);
    if (vertex_count == 114 || vertex_count == 258 ||
        vertex_count == 204 || vertex_count == 546 || vertex_count == 42) {
        trace_imx6_gpu_render_draw_material(
            s->chip_model, address - 4 * sizeof(uint32_t), vertex_count,
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x7000)],
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x7004)],
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x7008)],
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x700c)]);
    }
    {
        uint32_t texture_address =
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x2400)];
        hwaddr texture_physical = 0;
        bool texture_translated = texture_address &&
            imx6_gpu_render_translate_address(s, texture_address,
                                          &texture_physical);

        trace_imx6_gpu_render_draw_state(
            address - 4 * sizeof(uint32_t),
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1428)],
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x101c)],
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x2000)],
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x21c0)],
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x2040)],
            texture_address, texture_translated, texture_physical);
        trace_imx6_gpu_render_draw_sampler(
            address - 4 * sizeof(uint32_t),
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x2c00)]);
    }
    trace_imx6_gpu_render_draw_coverage(
        address - 4 * sizeof(uint32_t), s->draw_fragments,
        s->draw_nonzero_source_alpha, s->draw_min_source_alpha,
        s->draw_max_source_alpha, s->draw_max_dest_alpha,
        s->draw_a8_texels, s->draw_a8_min_alpha, s->draw_a8_max_alpha);
    trace_imx6_gpu_render_draw_depth(
        address - 4 * sizeof(uint32_t),
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1400)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1480)] ?
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1480)] :
            s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1410)],
        s->state[IMX6_GPU_RENDER_STATE_INDEX(0x1414)],
        s->draw_depth_samples, s->draw_depth_passes,
        s->draw_depth_samples - s->draw_depth_passes);
    trace_imx6_gpu_render_draw_shader_alpha(
        address - 4 * sizeof(uint32_t), s->draw_varying_alpha_samples,
        s->draw_varying_min_alpha, s->draw_varying_max_alpha,
        s->draw_texture_alpha_samples, s->draw_texture_min_alpha,
        s->draw_texture_max_alpha);
    trace_imx6_gpu_render_texture_cache(
        address - 4 * sizeof(uint32_t),
        (s->state[IMX6_GPU_RENDER_STATE_INDEX(0x2000)] >> 13) & 0x1f,
        s->draw_texture_cache_hits, s->draw_texture_cache_misses);
    trace_imx6_gpu_render_draw_instanced(address - 4 * sizeof(uint32_t),
                                     vertex_count, primitive, indexed);
    trace_imx6_gpu_render_work_budget(address - 4 * sizeof(uint32_t),
                                      s->draw_raster_pixels,
                                      s->core->render_submission_raster_pixels,
                                      s->core->render_submission_shader_steps);
    if (vertex_count == 108 || vertex_count == 114 || vertex_count == 204 ||
        vertex_count == 258 || vertex_count == 546) {
        trace_imx6_gpu_render_draw_marker(address - 4 * sizeof(uint32_t), 1,
                                      qemu_clock_get_ns(QEMU_CLOCK_REALTIME),
                                      qemu_clock_get_ns(QEMU_CLOCK_HOST));
    }
    return true;

unsupported:
    trace_imx6_gpu_render_draw_reject(address - sizeof(uint32_t),
                                  0x80000000 | reject_stage, vertex_count,
                                  input_count, index_address, indexed);
    qemu_log_mask(LOG_UNIMP,
                  "vivante-gpu: unsupported DRAW_INSTANCED state at 0x%"
                  HWADDR_PRIx " "
                  "(primitive=%u, indexed=%u)\n",
                  address - sizeof(uint32_t), primitive, indexed);
    return false;

invalid:
    trace_imx6_gpu_render_draw_reject(address - sizeof(uint32_t), reject_stage,
                                  vertex_count, input_count, index_address,
                                  indexed);
    qemu_log_mask(LOG_GUEST_ERROR,
                  "vivante-gpu: invalid DRAW_INSTANCED packet at 0x%"
                  HWADDR_PRIx "\n",
                  address - sizeof(uint32_t));
    return false;
}

static bool imx6_gpu_render_gc880_draw(IMX6GPUCore *core,
                                      hwaddr packet_address,
                                      uint32_t header,
                                      uint64_t *query_samples)
{
    IMX6GPUState *s = core->parent;
    g_autofree IMX6GPURendererState *renderer = g_new0(
        IMX6GPURendererState, 1);

    renderer->core = core;
    renderer->chip_model = 0x0880;
    memcpy(renderer->state, s->gc880_context_state,
           sizeof(renderer->state));
    memcpy(renderer->state, s->regs[core->index], IMX6_GPU_CORE_SIZE);
    if (!imx6_gpu_render_draw_instanced(renderer, packet_address, header)) {
        return false;
    }
    if (query_samples) {
        *query_samples = renderer->draw_depth_samples ?
                         renderer->draw_depth_passes :
                         renderer->draw_fragments;
    }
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

    core->render_submission_raster_pixels = 0;
    core->render_submission_shader_steps = 0;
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
            imx6_gpu_set_fe_dma_address(core, completion);
            trace_imx6_gpu_command_complete(
                core->index,
                s->regs[core->index][GPU_REG_FE_DMA_ADDRESS / 4]);
            return;
        } else if (header == 0 || opcode == GPU_FE_OP_NOP) {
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
            if (!count) {
                count = GPU_FE_LOAD_STATE_COUNT_MASK + 1;
            }
            bool delay_states =
                state_offset >= GPU_FE_EVENT_DELAY_STATE_BASE &&
                state_offset < GPU_FE_EVENT_DELAY_STATE_BASE +
                              GPU_FE_EVENT_DELAY_STATE_COUNT *
                              sizeof(uint32_t);
            bool vertex_setup =
                state_offset == GPU_FE_3D_VERTEX_ELEMENT_CONFIG && count == 4;
            bool varying_setup =
                state_offset == GPU_FE_3D_VARYING_COMPONENT_USE && count == 2;
            bool reserved_setup =
                state_offset == GPU_FE_3D_UNKNOWN_STATE_3834 && count == 2;
            bool context_180_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_180 && count == 16;
            bool context_180_captured_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_180 &&
                (count == 2 || count == 3 ||
                 count == GPU_FE_3D_CONTEXT_STATE_180_CAPTURED_COUNT);
            bool context_191_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_191 &&
                count == GPU_FE_3D_CONTEXT_STATE_191_RESTORE_COUNT;
            bool context_191_captured_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_191 &&
                count == GPU_FE_3D_CONTEXT_STATE_191_CAPTURED_COUNT;
            bool context_1a0_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_1A0 && count == 16;
            bool context_1a0_captured_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_1A0 && count == 2;
            bool context_1a8_captured_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_1A8 && count == 2;
            /* The driver can update a single base or stride word at a time. */
            bool vertex_stream_singleton_setup =
                count == 1 &&
                ((state_offset >= GPU_FE_3D_CONTEXT_STATE_1A0 &&
                  state_offset < GPU_FE_3D_CONTEXT_STATE_1A0 +
                                 8 * sizeof(uint32_t)) ||
                 (state_offset >= GPU_FE_3D_CONTEXT_STATE_1A8 &&
                  state_offset < GPU_FE_3D_CONTEXT_STATE_1A8 +
                                 8 * sizeof(uint32_t)));
            bool context_19e_setup =
                state_offset == GPU_FE_3D_CONTEXT_STATE_19E && count == 2;
            bool context_generic_setup =
                state_offset == GPU_FE_3D_GENERIC_ATTRIB_BASE && count == 64;
            bool vertex_shader_setup =
                state_offset == GPU_FE_3D_VERTEX_SHADER_SETUP && count == 12;
            bool pa_fixed_setup =
                state_offset == GPU_FE_3D_PA_FIXED_SETUP && count == 2 &&
                (header & (1U << 26));
            bool pa_fixed_setup_2 =
                state_offset == GPU_FE_3D_PA_FIXED_SETUP_2 && count == 2 &&
                (header & (1U << 26));
            bool pa_fixed_setup_3 =
                state_offset == GPU_FE_3D_PA_FIXED_SETUP_3 && count == 1 &&
                (header & (1U << 26));
            bool setup_fixed =
                state_offset == GPU_FE_3D_SETUP_FIXED_BASE && count == 4 &&
                (header & (1U << 26));
            bool setup_fixed_2 =
                state_offset == GPU_FE_3D_SETUP_FIXED_BASE_2 && count == 2 &&
                (header & (1U << 26));
            bool setup_fixed_capture =
                (state_offset == GPU_FE_3D_SETUP_FIXED_BASE + 32 ||
                 state_offset == GPU_FE_3D_SETUP_FIXED_BASE + 36) &&
                count == 1 && (header & (1U << 26));
            bool pa_zero_setup_2 =
                state_offset == GPU_FE_3D_PA_ZERO_SETUP_2 && count == 3;
            bool pa_zero_setup_3 =
                state_offset == GPU_FE_3D_PA_ZERO_SETUP_3 && count == 3;
            bool pa_config_setup =
                state_offset == GPU_FE_3D_PA_CONFIG && count == 3;
            bool pa_zero_setup_5 =
                state_offset == GPU_FE_3D_PA_ZERO_SETUP_5 && count == 11;
            bool setup_float =
                state_offset == GPU_FE_3D_SETUP_FLOAT_BASE && count == 4;
            bool raster_zero_setup =
                state_offset == GPU_FE_3D_RASTER_ZERO_BASE && count == 4;
            bool raster_zero_setup_2 =
                state_offset == GPU_FE_3D_RASTER_ZERO_BASE_2 && count == 16;
            bool pixel_shader_setup =
                state_offset == GPU_FE_3D_PS_STATE_BASE && count == 4;
            bool texture_setup =
                imx6_gpu_gc880_texture_state_block(state_offset, count);
            bool captured_context_setup =
                state_offset == GPU_FE_3D_CAPTURED_CONTEXT_BASE &&
                count == 10;
            bool thread_walker_setup =
                state_offset == GPU_FE_3D_THREAD_WALKER_BASE && count == 8;
            bool context_1024_setup =
                (state_offset == 0x5000 || state_offset == 0x7000 ||
                 state_offset == GPU_FE_3D_SHADER_CONTEXT_BASE ||
                 state_offset == GPU_FE_3D_SHADER_CONTEXT_BASE +
                    GPU_FE_3D_SHADER_CONTEXT_COUNT * sizeof(uint32_t)) &&
                count == GPU_FE_3D_SHADER_CONTEXT_COUNT;
            bool uniform_context_setup =
                ((state_offset >= 0x5000 && state_offset < 0x6000 &&
                  count == 2) ||
                 (state_offset >= 0x7000 && state_offset < 0x8000 &&
                  (count == 1 || count == 4) &&
                  state_offset + count * sizeof(uint32_t) <= 0x8000));
            bool shader_context_setup =
                state_offset >= GPU_FE_3D_SHADER_CONTEXT_BASE &&
                state_offset < GPU_FE_3D_SHADER_CONTEXT_BASE +
                    GPU_FE_3D_SHADER_CONTEXT_BLOCKS *
                    GPU_FE_3D_SHADER_CONTEXT_COUNT * sizeof(uint32_t) &&
                count <= GPU_FE_3D_SHADER_CONTEXT_COUNT &&
                state_offset + count * sizeof(uint32_t) <=
                    GPU_FE_3D_SHADER_CONTEXT_BASE +
                    GPU_FE_3D_SHADER_CONTEXT_BLOCKS *
                    GPU_FE_3D_SHADER_CONTEXT_COUNT * sizeof(uint32_t);
            bool vertex_uniform_setup =
                state_offset >= GPU_FE_3D_VERTEX_UNIFORMS_BASE &&
                state_offset <= GPU_FE_3D_VERTEX_UNIFORMS_BASE +
                                GPU_FE_3D_VERTEX_UNIFORMS_SIZE -
                                GPU_FE_3D_VERTEX_UNIFORMS_COUNT *
                                sizeof(uint32_t) &&
                !((state_offset - GPU_FE_3D_VERTEX_UNIFORMS_BASE) & 0xf) &&
                count == GPU_FE_3D_VERTEX_UNIFORMS_COUNT;
            bool vertex_uniform_pair_setup =
                state_offset >= GPU_FE_3D_VERTEX_UNIFORMS_BASE &&
                state_offset < GPU_FE_3D_VERTEX_UNIFORMS_BASE +
                               GPU_FE_3D_VERTEX_UNIFORMS_SIZE &&
                count == 2;
            bool vertex_uniform_singleton =
                (((state_offset >= 0x5000 && state_offset < 0x6000) ||
                  (state_offset >= 0x7000 && state_offset < 0x8000)) &&
                 count == 1);
            bool captured_state_808 =
                state_offset == GPU_FE_3D_VERTEX_INPUT_COUNT && count == 3;
            bool captured_state_1008 = state_offset == 0x1008 && count == 3;
            bool captured_state_c00 = state_offset == 0x0c00 && count == 4;
            bool vertex_uniform_bank =
                state_offset >= GPU_FE_3D_VERTEX_UNIFORMS_BASE &&
                state_offset < GPU_FE_3D_VERTEX_UNIFORMS_BASE +
                               GPU_FE_3D_VERTEX_UNIFORMS_SIZE;
            bool pixel_engine_setup =
                state_offset == GPU_FE_3D_PIXEL_ENGINE_BASE &&
                count == GPU_FE_3D_PIXEL_ENGINE_COUNT;
            bool pixel_engine_setup_2 =
                state_offset == GPU_FE_3D_PIXEL_ENGINE_BASE_2 &&
                count == GPU_FE_3D_PIXEL_ENGINE_COUNT_2;
            bool pixel_engine_setup_3 =
                state_offset == GPU_FE_3D_PIXEL_ENGINE_BASE_3 &&
                count == GPU_FE_3D_PIXEL_ENGINE_COUNT_3;
            bool pixel_engine_setup_4 =
                state_offset == GPU_FE_3D_PIXEL_ENGINE_BASE_4 &&
                count == GPU_FE_3D_PIXEL_ENGINE_COUNT_4;
            bool pixel_engine_setup_5 =
                state_offset == GPU_FE_3D_PIXEL_ENGINE_BASE_5 &&
                count == GPU_FE_3D_PIXEL_ENGINE_COUNT_5;
            bool pixel_engine_setup_6 =
                state_offset == GPU_FE_3D_PIXEL_ENGINE_BASE_6 &&
                count == GPU_FE_3D_PIXEL_ENGINE_COUNT_6;
            bool resolve_setup =
                state_offset == GPU_FE_3D_RESOLVE_BASE &&
                count == GPU_FE_3D_RESOLVE_COUNT;
            bool resolve_setup_2 =
                state_offset == GPU_FE_3D_RESOLVE_BASE_2 &&
                count == GPU_FE_3D_RESOLVE_COUNT_2;
            bool resolve_setup_3 =
                state_offset == GPU_FE_3D_RESOLVE_BASE_3 &&
                count == GPU_FE_3D_RESOLVE_COUNT_3;
            bool tile_state_setup =
                state_offset == 0x1720 && count == 24;
            bool tile_status_setup =
                state_offset == GPU_FE_3D_TILE_STATUS_BASE &&
                count == GPU_FE_3D_TILE_STATUS_COUNT;
            bool tile_color_setup =
                state_offset == GPU_FE_3D_TILE_STATUS_BASE && count == 3;
            bool tile_depth_setup =
                state_offset == GPU_FE_3D_TILE_DEPTH_BASE && count == 3;
            bool blend_state_setup = state_offset == 0x1420 && count == 3;
            bool blend_aux_setup = state_offset == 0x1418 && count == 2;
            uint32_t value;

            if (context_180_captured_setup &&
                count == GPU_FE_3D_CONTEXT_STATE_180_CAPTURED_COUNT) {
                for (uint32_t i = 0; i < count; i++) {
                    if (!imx6_gpu_gc880_fetch_word(
                            core, address + (consumed + i) * sizeof(uint32_t),
                            &value) ||
                        !imx6_gpu_gc880_vertex_element_value_valid(value)) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: invalid GC880 vertex element "
                                      "at 0x%" HWADDR_PRIx "\n",
                                      state_offset + i * sizeof(uint32_t));
                        return;
                    }
                }
            }

            if ((delay_states ?
                 (state_offset != GPU_FE_EVENT_DELAY_STATE_BASE ||
                  count != GPU_FE_EVENT_DELAY_STATE_COUNT) :
                 (!vertex_setup && !varying_setup && !reserved_setup &&
                  !context_180_setup && !context_191_setup &&
                  !context_180_captured_setup &&
                  !context_191_captured_setup && !context_1a0_setup &&
                  !context_1a0_captured_setup &&
                  !context_1a8_captured_setup && !context_19e_setup &&
                  !vertex_stream_singleton_setup &&
                  !context_generic_setup && !vertex_shader_setup &&
                  !pa_fixed_setup &&
                  !pa_fixed_setup_2 && !pa_fixed_setup_3 && !setup_fixed &&
                  !setup_fixed_2 && !pa_zero_setup_2 && !pa_zero_setup_3 &&
                  !pa_config_setup && !pa_zero_setup_5 && !setup_float &&
                  !raster_zero_setup && !raster_zero_setup_2 &&
                  !pixel_shader_setup && !texture_setup &&
                  !captured_context_setup &&
                  !thread_walker_setup &&
                  !context_1024_setup &&
                  !uniform_context_setup &&
                  !shader_context_setup &&
                  !captured_state_808 &&
                  !captured_state_1008 &&
                  !captured_state_c00 &&
                  !vertex_uniform_setup &&
                  !pixel_engine_setup &&
                  !pixel_engine_setup_2 &&
                  !pixel_engine_setup_3 &&
                  !pixel_engine_setup_4 &&
                  !pixel_engine_setup_5 &&
                  !pixel_engine_setup_6 &&
                  !resolve_setup && !resolve_setup_2 && !resolve_setup_3 &&
                  !tile_state_setup &&
                  !tile_status_setup && !tile_color_setup &&
                  !tile_depth_setup && !blend_state_setup &&
                  !blend_aux_setup &&
                  count != 1)) ||
                ((header & (1U << 26)) && !pa_fixed_setup &&
                 !pa_fixed_setup_2 && !pa_fixed_setup_3 && !setup_fixed &&
                 !setup_fixed_2 && !setup_fixed_capture) ||
                (vertex_uniform_bank && count == 1 &&
                 !vertex_uniform_singleton) ||
                count > words - consumed ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + consumed * sizeof(uint32_t), &value)) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC880 LOAD_STATE at "
                              "0x%" HWADDR_PRIx " (count %u, consumed %u/"
                              "%u, header 0x%08x)\n",
                              state_offset, count, consumed, words, header);
                return;
            }
            if (context_1a0_setup) {
                for (uint32_t i = 0; i < count; i++) {
                    hwaddr data_address = address +
                        (consumed + i) * sizeof(uint32_t);
                    hwaddr data_offset = state_offset +
                        i * sizeof(uint32_t);

                    if (!imx6_gpu_gc880_fetch_word(core, data_address,
                                                   &value) ||
                        !imx6_gpu_gc880_vertex_stream_value_valid(
                            data_offset, value)) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: invalid GC880 vertex stream "
                                      "state at 0x%" HWADDR_PRIx "\n",
                                      data_offset);
                        return;
                    }
                }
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
                        core, state_offset + i * sizeof(uint32_t), value,
                        vertex_uniform_setup || vertex_uniform_pair_setup,
                        vertex_uniform_singleton,
                        context_180_captured_setup,
                        context_191_setup,
                        context_191_captured_setup,
                        context_1a0_setup || vertex_stream_singleton_setup,
                        context_1a0_captured_setup,
                        context_1a8_captured_setup)) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: unsupported GC880 state "
                                  "(0x%" HWADDR_PRIx ", 0x%08x)\n",
                                  state_offset + i * sizeof(uint32_t), value);
                    return;
                }
            }
            if (vertex_uniform_setup) {
                trace_imx6_gpu_vertex_uniforms(core->index, count,
                                               state_offset);
            }
        } else if (opcode == GPU_FE_OP_STALL) {
            uint32_t token;

            if (header != GPU_FE_3D_STALL_FE_TO_PE || consumed >= words ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + consumed * sizeof(uint32_t), &token) ||
                (token != GPU_FE_3D_STALL_FE_TO_PE_TOKEN &&
                 token != GPU_FE_3D_STALL_FE_TO_PE_TOKEN_ALT) ||
                s->regs[core->index]
                       [GPU_FE_3D_SEMAPHORE_TOKEN / sizeof(uint32_t)] !=
                GPU_FE_3D_SYNC_FE_TO_PE) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC880 FE-to-PE STALL\n");
                return;
            }
            consumed++;
        } else if (opcode == GPU_FE_OP_DRAW_INSTANCED) {
            uint32_t draw_count, start_index, padding;
            uint32_t instances = header & 0xffff;
            uint32_t vertex_count;
            uint32_t draw_mode = header & 0x07ff0000;
            bool triangle_fan =
                draw_mode == GPU_FE_DRAW_INSTANCED_TRIANGLE_FAN;

            if ((draw_mode != (GPU_FE_DRAW_INSTANCED_INDEXED |
                               GPU_FE_DRAW_INSTANCED_TRIANGLES) &&
                 !triangle_fan) ||
                instances != 1 ||
                consumed + 3 > words ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + consumed * sizeof(uint32_t),
                    &draw_count) ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + (consumed + 1) * sizeof(uint32_t),
                    &start_index) ||
                !imx6_gpu_gc880_fetch_word(
                    core, address + (consumed + 2) * sizeof(uint32_t),
                    &padding)) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC880 DRAW_INSTANCED header\n");
                return;
            }
            (void)padding;
            vertex_count = draw_count & 0x00ffffff;
            if ((draw_count & 0xff000000) || !vertex_count ||
                vertex_count > GPU_FE_DRAW_INSTANCED_MAX_VERTICES ||
                (triangle_fan ? vertex_count < 3 : vertex_count % 3) ||
                start_index) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC880 DRAW_INSTANCED range\n");
                return;
            }
            uint64_t query_samples = 0;

            if (!imx6_gpu_render_gc880_draw(
                    core, address + consumed * sizeof(uint32_t), header,
                    &query_samples)) {
                qemu_log_mask(LOG_UNIMP,
                              "imx6-gpu: GC880 draw was not rendered\n");
            } else if (s->gc880_occlusion_query_active) {
                s->gc880_occlusion_query_samples +=
                    MIN(UINT64_MAX - s->gc880_occlusion_query_samples,
                        query_samples);
            }
            consumed += 3;
            trace_imx6_gpu_draw_instanced(core->index, instances,
                                          vertex_count, start_index);
        } else if (opcode == GPU_FE_OP_LINK) {
            uint32_t next_prefetch = header & GPU_FE_CONTROL_PREFETCH_MASK;
            uint32_t target = 0;
            uint64_t next_stream_end;
            bool target_fetched = consumed < words &&
                imx6_gpu_gc880_fetch_word(
                    core, address + consumed * sizeof(uint32_t), &target);

            if ((header & 0x07ff0000) || !next_prefetch ||
                next_prefetch > GPU_FE_MAX_PREFETCH ||
                next_prefetch > GPU_FE_MAX_GC880_CHAIN_PREFETCH -
                                total_prefetch ||
                !target_fetched || (target & 7)) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: invalid GC880 LINK command "
                              "(header 0x%08x prefetch %u total %u "
                              "consumed %u/%u target 0x%08x fetched %u)\n",
                              header, next_prefetch, total_prefetch,
                              consumed, words, target, target_fetched);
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
                imx6_gpu_set_fe_dma_address(core, target);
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
        regs[GPU_2D_ROT_ANGLE / 4] ||
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_DEST_ROTATION_HEIGHT / 4] ||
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
        regs[GPU_2D_ROT_ANGLE / 4] ||
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_DEST_ROTATION_HEIGHT / 4] ||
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

static uint32_t imx6_gpu_bitblt_load_pixel(const uint8_t *pixel,
                                           uint32_t pixel_bytes)
{
    return pixel_bytes == 2 ? lduw_le_p(pixel) : ldl_le_p(pixel);
}

static bool imx6_gpu_bitblt_rects(IMX6GPUCore *core,
                                  const IMX6GPURect *rects, unsigned int count)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t src = regs[GPU_2D_SRC_ADDRESS / 4];
    uint32_t src_stride = regs[GPU_2D_SRC_STRIDE / 4];
    uint32_t src_rotation_config =
        regs[GPU_2D_SRC_ROTATION_CONFIG / 4];
    uint32_t src_rotation_width = src_rotation_config & 0xffff;
    uint32_t src_rotation_height =
        regs[GPU_2D_SRC_ROTATION_HEIGHT / 4] & 0xffff;
    uint32_t dest_rotation_config =
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4];
    uint32_t dest_rotation_width = dest_rotation_config & 0xffff;
    uint32_t dest_rotation_height =
        regs[GPU_2D_DEST_ROTATION_HEIGHT / 4] & 0xffff;
    uint32_t rot_angle = regs[GPU_2D_ROT_ANGLE / 4];
    uint32_t src_config = regs[GPU_2D_SRC_CONFIG / 4];
    uint32_t src_origin = regs[GPU_2D_SRC_ORIGIN / 4];
    uint32_t alpha_control = regs[GPU_2D_ALPHA_CONTROL / 4];
    uint32_t alpha_modes = regs[GPU_2D_ALPHA_MODES / 4];
    uint32_t color_multiply = regs[GPU_2D_COLOR_MULTIPLY_MODES / 4];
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
    bool source_over = alpha_control == 1 &&
                       alpha_modes == GPU_2D_ALPHA_SRC_OVER &&
                       color_multiply == GPU_2D_COLOR_SRC_PREMULTIPLY;
    bool packed_422 = format == GPU_2D_FORMAT_YUY2 ||
                      format == GPU_2D_FORMAT_UYVY;
    bool source_rotate_90 =
        src_rotation_config & GPU_2D_ROTATION_ENABLE;
    bool source_rotate_180 = rot_angle == GPU_2D_ROT_ANGLE_SRC_180;
    bool dest_rotate_90 = dest_rotation_config & GPU_2D_ROTATION_ENABLE;
    bool source_rotation_format = format == GPU_2D_FORMAT_X8R8G8B8 ||
                                  format == GPU_2D_FORMAT_A8R8G8B8 ||
                                  format == GPU_2D_FORMAT_R5G6B5 ||
                                  format == GPU_2D_FORMAT_A4R4G4B4 ||
                                  format == GPU_2D_FORMAT_A1R5G5B5;
    bool dest_rotation_format = format == GPU_2D_FORMAT_A8R8G8B8 ||
                                format == GPU_2D_FORMAT_R5G6B5 ||
                                format == GPU_2D_FORMAT_A4R4G4B4 ||
                                format == GPU_2D_FORMAT_A1R5G5B5;
    bool color_key_format = format == GPU_2D_FORMAT_X8R8G8B8 ||
                            format == GPU_2D_FORMAT_A8R8G8B8 ||
                            format == GPU_2D_FORMAT_R5G6B5 ||
                            format == GPU_2D_FORMAT_A4R4G4B4 ||
                            format == GPU_2D_FORMAT_A1R5G5B5;
    bool overlap;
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
         !color_key_format) ||
        (pixel_bytes == 2 &&
         ((source_color_key_enabled &&
           (color_key > UINT16_MAX || color_key_high > UINT16_MAX)) ||
          (dest_color_key_enabled &&
           (dest_color_key > UINT16_MAX ||
            dest_color_key_high > UINT16_MAX)))) ||
        (alpha_control &&
         (!source_over || count != 1 ||
          format != GPU_2D_FORMAT_A8R8G8B8 || source_color_key_enabled ||
          dest_color_key_enabled)) ||
        (regs[GPU_2D_ROT_ANGLE / 4] &&
         (regs[GPU_2D_ROT_ANGLE / 4] != GPU_2D_ROT_ANGLE_SRC_180 ||
          count != 1 || format != GPU_2D_FORMAT_A8R8G8B8 || alpha_control ||
          source_color_key_enabled || dest_color_key_enabled ||
          src_rotation_config)) ||
        (src_rotation_config &&
         (!source_rotate_90 || (src_rotation_config & ~0x1ffff) ||
          !src_rotation_width || !src_rotation_height || rot_angle ||
          count != 1 || !source_rotation_format || alpha_control ||
          source_color_key_enabled || dest_color_key_enabled)) ||
        (dest_rotation_config &&
         (!dest_rotate_90 || (dest_rotation_config & ~0x1ffff) ||
          !dest_rotation_width || !dest_rotation_height ||
          source_rotate_90 || source_rotate_180 || rot_angle || count != 1 ||
          !dest_rotation_format || alpha_control ||
          source_color_key_enabled || dest_color_key_enabled)) ||
        (dest_rotate_90 &&
         (regs[GPU_2D_DEST_ROTATION_HEIGHT / 4] & ~0xffff)) ||
        (!dest_rotate_90 && regs[GPU_2D_DEST_ROTATION_HEIGHT / 4]) ||
        (source_rotate_90 &&
         (regs[GPU_2D_SRC_ROTATION_HEIGHT / 4] & ~0xffff)) ||
        (!source_rotate_90 && regs[GPU_2D_SRC_ROTATION_HEIGHT / 4]) ||
        (source_color_key_enabled && color_key > color_key_high) ||
        (dest_color_key_enabled &&
         dest_color_key > dest_color_key_high) ||
        dest_config != ((GPU_2D_BIT_BLT_COMMAND << GPU_2D_COMMAND_SHIFT) |
                        format) ||
        regs[GPU_2D_ROP / 4] != GPU_2D_ROP2_SOURCE_COPY ||
        regs[GPU_2D_CONFIG / 4] ||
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
    if (source_rotate_90 && src_rotation_width > src_row_pixels) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 rotated source width exceeds stride\n");
        return false;
    }
    if ((!dest_rotate_90 && clip_right > dest_row_pixels) ||
        (dest_rotate_90 &&
         (dest_rotation_width > dest_row_pixels ||
          clip_right > dest_rotation_height ||
          clip_bottom > dest_rotation_width))) {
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

        if (source_rotate_90 &&
            ((uint64_t)src_origin_x + rects[i].bottom - rects[i].top >
             src_rotation_width ||
             (uint64_t)src_origin_y + rects[i].right - rects[i].left >
             src_rotation_height)) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 rotated source rectangle exceeds surface\n");
            return false;
        }
        if (source_rotate_90) {
            source_left = src_origin_x + top - rects[i].top;
            source_top = src_origin_y + rects[i].right - right;
        } else if (source_rotate_180) {
            source_left = src_origin_x + rects[i].right - right;
            source_top = src_origin_y + rects[i].bottom - bottom;
        } else {
            source_left = src_origin_x + left - rects[i].left;
            source_top = src_origin_y + top - rects[i].top;
        }
        if (source_rotate_90) {
            source_right = source_left + bottom - top;
            source_bottom = source_top + right - left;
        } else {
            source_right = source_left + right - left;
            source_bottom = source_top + bottom - top;
        }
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
        if (dest_rotate_90) {
            dest_end = (uint64_t)dest +
                       (uint64_t)dest_rotation_height * dest_stride;
        } else {
            dest_end = (uint64_t)dest + (uint64_t)(bottom - 1) * dest_stride +
                       (uint64_t)right * pixel_bytes;
        }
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
                       (dest_rotate_90 ? 0 : (uint64_t)top * dest_stride +
                        (uint64_t)left * pixel_bytes));
        dest_max = MAX(dest_max, dest_end);
        total_pixels += rect_pixels;
    }

    overlap = src_min < dest_max && dest_min < src_max;
    if (overlap && (count != 1 || packed_422 || source_rotate_90 ||
                    source_rotate_180 || dest_rotate_90 || alpha_control ||
                    source_color_key_enabled || dest_color_key_enabled)) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported overlapping GC320 bitblt state\n");
        return false;
    }

    if ((source_rotate_90 || source_rotate_180 || dest_rotate_90 || overlap) &&
        total_pixels) {
        uint8_t *staged = g_malloc(total_pixels * pixel_bytes);
        uint64_t staged_index = 0;

        for (i = 0; i < count; i++) {
            uint32_t left = MAX(rects[i].left, clip_left);
            uint32_t top = MAX(rects[i].top, clip_top);
            uint32_t right = MIN(rects[i].right, clip_right);
            uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
            uint32_t y;

            for (y = top; y < bottom && left < right; y++) {
                uint32_t x;

                for (x = left; x < right; x++) {
                    uint32_t source_x, source_y;
                    hwaddr address;

                    if (source_rotate_90) {
                        source_x = src_origin_x + y - rects[i].top;
                        source_y = src_origin_y + rects[i].right -
                                   rects[i].left - 1 -
                                   (x - rects[i].left);
                    } else if (source_rotate_180) {
                        source_x = src_origin_x +
                                   rects[i].right - 1 - x;
                        source_y = src_origin_y +
                                   rects[i].bottom - 1 - y;
                    } else {
                        source_x = src_origin_x + x - rects[i].left;
                        source_y = src_origin_y + y - rects[i].top;
                    }
                    address = (hwaddr)src +
                              (hwaddr)source_y * src_stride +
                              (hwaddr)source_x * pixel_bytes;

                    if (address_space_read(&address_space_memory, address,
                            MEMTXATTRS_UNSPECIFIED,
                            staged + staged_index * pixel_bytes,
                            pixel_bytes) != MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: GC320 rotated source read failed\n");
                        g_free(staged);
                        return false;
                    }
                    staged_index++;
                }
            }
        }

        staged_index = 0;
        for (i = 0; i < count; i++) {
            uint32_t left = MAX(rects[i].left, clip_left);
            uint32_t top = MAX(rects[i].top, clip_top);
            uint32_t right = MIN(rects[i].right, clip_right);
            uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
            uint32_t y;

            for (y = top; y < bottom && left < right; y++) {
                uint32_t x;

                for (x = left; x < right; x++) {
                    hwaddr dest_address;

                    if (dest_rotate_90) {
                        uint32_t dest_x = dest_rotation_width - 1 - y;
                        uint32_t dest_y = x;

                        dest_address = (hwaddr)dest +
                                       (hwaddr)dest_y * dest_stride +
                                       (hwaddr)dest_x * pixel_bytes;
                    } else {
                        dest_address = (hwaddr)dest +
                                       (hwaddr)y * dest_stride +
                                       (hwaddr)x * pixel_bytes;
                    }
                    if (address_space_write(&address_space_memory,
                            dest_address, MEMTXATTRS_UNSPECIFIED,
                            staged + staged_index * pixel_bytes,
                            pixel_bytes) != MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: GC320 rotated destination write failed\n");
                        g_free(staged);
                        return false;
                    }
                    staged_index++;
                }
            }
        }
        g_free(staged);
        trace_imx6_gpu_bitblt(core->index, src, dest, count, total_pixels);
        return true;
    }

    if (source_over && total_pixels) {
        uint32_t *staged = g_new(uint32_t, total_pixels);
        uint64_t staged_index = 0;

        /* Read and blend the complete operation before its first write. */
        for (i = 0; i < count; i++) {
            uint32_t left = MAX(rects[i].left, clip_left);
            uint32_t top = MAX(rects[i].top, clip_top);
            uint32_t right = MIN(rects[i].right, clip_right);
            uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
            uint32_t y;

            for (y = top; y < bottom && left < right; y++) {
                uint32_t x;

                for (x = left; x < right; x++) {
                    uint32_t source_x = src_origin_x + x - rects[i].left;
                    uint32_t source_y = src_origin_y + y - rects[i].top;
                    uint32_t src_pixel, dst_pixel, out = 0;
                    uint8_t src_raw[sizeof(uint32_t)];
                    uint8_t dst_raw[sizeof(uint32_t)];
                    uint32_t src_alpha;
                    unsigned int channel;

                    if (address_space_read(&address_space_memory,
                            (hwaddr)src + (hwaddr)source_y * src_stride +
                            (hwaddr)source_x * sizeof(uint32_t),
                            MEMTXATTRS_UNSPECIFIED, src_raw,
                            sizeof(src_raw)) != MEMTX_OK ||
                        address_space_read(&address_space_memory,
                            (hwaddr)dest + (hwaddr)y * dest_stride +
                            (hwaddr)x * sizeof(uint32_t),
                            MEMTXATTRS_UNSPECIFIED, dst_raw,
                            sizeof(dst_raw)) != MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: GC320 alpha blit surface read failed\n");
                        g_free(staged);
                        return false;
                    }
                    src_pixel = ldl_le_p(src_raw);
                    dst_pixel = ldl_le_p(dst_raw);
                    src_alpha = src_pixel >> 24;
                    for (channel = 0; channel < 4; channel++) {
                        uint32_t src_component =
                            (src_pixel >> (channel * 8)) & 0xff;
                        uint32_t dst_component =
                            (dst_pixel >> (channel * 8)) & 0xff;
                        uint32_t component;

                        if (channel == 3) {
                            component = src_alpha +
                                (dst_component * (255 - src_alpha) + 127) /
                                255;
                        } else {
                            component =
                                (src_component * src_alpha +
                                 dst_component * (255 - src_alpha) + 127) /
                                255;
                        }
                        component = MIN(component, 255);

                        out |= component << (channel * 8);
                    }
                    staged[staged_index++] = out;
                }
            }
        }

        staged_index = 0;
        for (i = 0; i < count; i++) {
            uint32_t left = MAX(rects[i].left, clip_left);
            uint32_t top = MAX(rects[i].top, clip_top);
            uint32_t right = MIN(rects[i].right, clip_right);
            uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
            uint32_t y;

            for (y = top; y < bottom && left < right; y++) {
                uint32_t row_pixels = right - left;

                if (address_space_write(&address_space_memory,
                        (hwaddr)dest + (hwaddr)y * dest_stride +
                        (hwaddr)left * sizeof(uint32_t),
                        MEMTXATTRS_UNSPECIFIED, staged + staged_index,
                        row_pixels * sizeof(uint32_t)) != MEMTX_OK) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 alpha blit destination write failed\n");
                    g_free(staged);
                    return false;
                }
                staged_index += row_pixels;
            }
        }
        g_free(staged);
        trace_imx6_gpu_bitblt(core->index, src, dest, count, total_pixels);
        return true;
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
                            uint32_t source_pixel =
                                imx6_gpu_bitblt_load_pixel(
                                    pixels + pixel * pixel_bytes,
                                    pixel_bytes);
                            uint32_t dest_pixel = dest_color_key_enabled ?
                                imx6_gpu_bitblt_load_pixel(
                                    dest_pixels + pixel * pixel_bytes,
                                    pixel_bytes) : 0;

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
                            uint32_t source_pixel =
                                imx6_gpu_bitblt_load_pixel(
                                    pixels + pixel * pixel_bytes,
                                    pixel_bytes);
                            uint32_t dest_pixel = dest_color_key_enabled ?
                                imx6_gpu_bitblt_load_pixel(
                                    dest_pixels + pixel * pixel_bytes,
                                    pixel_bytes) : 0;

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

static bool imx6_gpu_stretchblt_rects(IMX6GPUCore *core,
                                      const IMX6GPURect *rects,
                                      unsigned int count)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t src = regs[GPU_2D_SRC_ADDRESS / 4];
    uint32_t src_stride = regs[GPU_2D_SRC_STRIDE / 4];
    uint32_t src_origin = regs[GPU_2D_SRC_ORIGIN / 4];
    uint32_t dest = regs[GPU_2D_DEST_ADDRESS / 4];
    uint32_t dest_stride = regs[GPU_2D_DEST_STRIDE / 4];
    uint32_t dest_config = regs[GPU_2D_DEST_CONFIG / 4];
    uint32_t clip_tl = regs[GPU_2D_CLIP_TOP_LEFT / 4];
    uint32_t clip_br = regs[GPU_2D_CLIP_BOTTOM_RIGHT / 4];
    uint32_t factor_x = regs[GPU_2D_STRETCH_FACTOR_LOW / 4];
    uint32_t factor_y = regs[GPU_2D_STRETCH_FACTOR_HIGH / 4];
    uint32_t clip_left = clip_tl & 0x7fff;
    uint32_t clip_top = (clip_tl >> 16) & 0x7fff;
    uint32_t clip_right = clip_br & 0x7fff;
    uint32_t clip_bottom = (clip_br >> 16) & 0x7fff;
    uint32_t src_origin_x = src_origin & 0xffff;
    uint32_t src_origin_y = src_origin >> 16;
    uint32_t src_step_x = factor_x >> 16;
    uint32_t src_step_y = factor_y >> 16;
    uint32_t src_row_pixels, dest_row_pixels, i;
    uint64_t total_pixels = 0;
    uint64_t src_min = UINT64_MAX, src_max = 0;
    uint64_t dest_min = UINT64_MAX, dest_max = 0;
    uint8_t *pixels;
    uint64_t pixel_index = 0;

    /*
     * Etnaviv's GC320 register description documents integer-step sampling
     * for STRETCH_BLT; fractional factors belong to filter-blit modes.
     */
    if (regs[GPU_2D_SRC_CONFIG / 4] != GPU_2D_FORMAT_A8R8G8B8 ||
        dest_config != ((GPU_2D_STRETCH_BLT_COMMAND <<
                         GPU_2D_COMMAND_SHIFT) | GPU_2D_FORMAT_A8R8G8B8) ||
        (factor_x & 0x8000ffff) || (factor_y & 0x8000ffff) ||
        regs[GPU_2D_SRC_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_ROT_ANGLE / 4] ||
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_DEST_ROTATION_HEIGHT / 4] ||
        regs[GPU_2D_ROP / 4] != GPU_2D_ROP2_SOURCE_COPY ||
        regs[GPU_2D_CONFIG / 4] || regs[GPU_2D_ALPHA_CONTROL / 4] ||
        regs[GPU_2D_PE_TRANSPARENCY / 4] ||
        src_stride > 0x3ffff || !src_stride || (src_stride & 31) ||
        dest_stride > 0x3ffff || !dest_stride || (dest_stride & 31) ||
        (src & 3) || (dest & 3) || clip_left > clip_right ||
        clip_top > clip_bottom) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported GC320 DRAW_2D stretch-blit state\n");
        return false;
    }

    src_row_pixels = src_stride / 4;
    dest_row_pixels = dest_stride / 4;
    if (clip_right > dest_row_pixels) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 stretch-blit clip exceeds destination stride\n");
        return false;
    }

    for (i = 0; i < count; i++) {
        uint32_t left, top, right, bottom;
        uint64_t source_left, source_top, source_right, source_bottom;
        uint64_t rect_pixels, source_end, dest_end;

        if (rects[i].left > rects[i].right ||
            rects[i].top > rects[i].bottom) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: invalid GC320 stretch-blit rectangle\n");
            return false;
        }
        left = MAX(rects[i].left, clip_left);
        top = MAX(rects[i].top, clip_top);
        right = MIN(rects[i].right, clip_right);
        bottom = MIN(rects[i].bottom, clip_bottom);
        if (left >= right || top >= bottom) {
            continue;
        }

        source_left = (uint64_t)src_origin_x +
                      (uint64_t)(left - rects[i].left) * src_step_x;
        source_top = (uint64_t)src_origin_y +
                     (uint64_t)(top - rects[i].top) * src_step_y;
        source_right = (uint64_t)src_origin_x +
                       (uint64_t)(right - 1 - rects[i].left) * src_step_x;
        source_bottom = (uint64_t)src_origin_y +
                        (uint64_t)(bottom - 1 - rects[i].top) * src_step_y;
        if (source_right >= src_row_pixels || source_left > source_right) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 stretch-blit source exceeds stride\n");
            return false;
        }
        rect_pixels = (uint64_t)(right - left) * (bottom - top);
        if (rect_pixels > GPU_2D_MAX_PIXELS - total_pixels) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 stretch-blit pixel budget exceeded\n");
            return false;
        }
        source_end = (uint64_t)src + source_bottom * src_stride +
                     (source_right + 1) * 4;
        dest_end = (uint64_t)dest + (uint64_t)(bottom - 1) * dest_stride +
                   (uint64_t)right * 4;
        if (source_end > (uint64_t)UINT32_MAX + 1 ||
            dest_end > (uint64_t)UINT32_MAX + 1) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 stretch-blit address wraps\n");
            return false;
        }

        src_min = MIN(src_min, (uint64_t)src + source_top * src_stride +
                               source_left * 4);
        src_max = MAX(src_max, source_end);
        dest_min = MIN(dest_min, (uint64_t)dest +
                                (uint64_t)top * dest_stride + left * 4);
        dest_max = MAX(dest_max, dest_end);
        total_pixels += rect_pixels;
    }

    if (src_min < dest_max && dest_min < src_max) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: overlapping GC320 stretch-blit surfaces unsupported\n");
        return false;
    }

    if (!total_pixels) {
        trace_imx6_gpu_stretchblt(core->index, src, dest, count, 0,
                                  src_step_x, src_step_y);
        return true;
    }

    pixels = g_malloc(total_pixels * 4);
    for (i = 0; i < count; i++) {
        uint32_t left = MAX(rects[i].left, clip_left);
        uint32_t top = MAX(rects[i].top, clip_top);
        uint32_t right = MIN(rects[i].right, clip_right);
        uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
        uint32_t y;

        for (y = top; y < bottom && left < right; y++) {
            uint32_t x;
            uint64_t source_y = (uint64_t)src_origin_y +
                                (uint64_t)(y - rects[i].top) * src_step_y;

            for (x = left; x < right; x++) {
                uint64_t source_x = (uint64_t)src_origin_x +
                                    (uint64_t)(x - rects[i].left) * src_step_x;
                hwaddr source_address = (hwaddr)src +
                                        source_y * src_stride + source_x * 4;

                if (address_space_read(&address_space_memory, source_address,
                                       MEMTXATTRS_UNSPECIFIED,
                                       pixels + pixel_index * 4, 4) !=
                    MEMTX_OK) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 stretch-blit source read failed\n");
                    g_free(pixels);
                    return false;
                }
                pixel_index++;
            }
        }
    }

    pixel_index = 0;
    for (i = 0; i < count; i++) {
        uint32_t left = MAX(rects[i].left, clip_left);
        uint32_t top = MAX(rects[i].top, clip_top);
        uint32_t right = MIN(rects[i].right, clip_right);
        uint32_t bottom = MIN(rects[i].bottom, clip_bottom);
        uint32_t y;

        for (y = top; y < bottom && left < right; y++) {
            size_t row_bytes = (right - left) * 4;
            hwaddr dest_address = (hwaddr)dest + (hwaddr)y * dest_stride +
                                  (hwaddr)left * 4;

            if (address_space_write(&address_space_memory, dest_address,
                                    MEMTXATTRS_UNSPECIFIED,
                                    pixels + pixel_index * 4,
                                    row_bytes) != MEMTX_OK) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC320 stretch-blit destination write failed\n");
                g_free(pixels);
                return false;
            }
            pixel_index += right - left;
        }
    }
    g_free(pixels);

    trace_imx6_gpu_stretchblt(core->index, src, dest, count, total_pixels,
                              src_step_x, src_step_y);
    return true;
}

static int16_t imx6_gpu_filter_coefficient(const uint32_t *regs,
                                            unsigned int phase,
                                            unsigned int tap)
{
    /* Etnaviv stores 17 rows; exact phase orientation remains an inference. */
    if (phase > GPU_2D_FILTER_KERNEL_ROWS - 1) {
        phase = 2 * (GPU_2D_FILTER_KERNEL_ROWS - 1) - phase;
        tap = GPU_2D_FILTER_KERNEL_TAPS - 1 - tap;
    }
    unsigned int index = phase * GPU_2D_FILTER_KERNEL_TAPS + tap;
    uint32_t word = regs[(GPU_2D_FILTER_KERNEL_BASE +
                          (index / 2) * sizeof(uint32_t)) / 4];

    return (int16_t)(word >> ((index & 1) * 16));
}

static uint32_t imx6_gpu_yuv_to_argb(uint8_t y, uint8_t u, uint8_t v,
                                     bool bt709)
{
    int a, b, c;
    int r, g, blue;

    a = CLAMP(y, 16, 235) - 16;
    b = CLAMP(u, 16, 240) - 128;
    c = CLAMP(v, 16, 240) - 128;
    r = CLAMP((298 * a + (bt709 ? 461 : 410) * c + 128) >> 8, 0, 255);
    g = CLAMP((298 * a - (bt709 ? 55 : 101) * b -
               (bt709 ? 137 : 209) * c + 128) >> 8, 0, 255);
    blue = CLAMP((298 * a + (bt709 ? 543 : 519) * b + 128) >> 8, 0, 255);

    return 0xff000000 | (r << 16) | (g << 8) | blue;
}

static bool imx6_gpu_horizontal_filter(IMX6GPUCore *core)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t src = regs[GPU_2D_SRC_ADDRESS / 4];
    uint32_t src_stride = regs[GPU_2D_SRC_STRIDE / 4];
    uint32_t uplane = regs[GPU_2D_UPLANE_ADDRESS / 4];
    uint32_t u_stride = regs[GPU_2D_UPLANE_STRIDE / 4];
    uint32_t vplane = regs[GPU_2D_VPLANE_ADDRESS / 4];
    uint32_t v_stride = regs[GPU_2D_VPLANE_STRIDE / 4];
    uint32_t src_config = regs[GPU_2D_SRC_CONFIG / 4];
    uint32_t source_format = (src_config >> 24) & 0x1f;
    bool yv12 = source_format == GPU_2D_FORMAT_YV12;
    bool yuy2 = source_format == GPU_2D_FORMAT_YUY2;
    bool uyvy = source_format == GPU_2D_FORMAT_UYVY;
    bool packed_422 = yuy2 || uyvy;
    uint32_t dest = regs[GPU_2D_DEST_ADDRESS / 4];
    uint32_t dest_stride = regs[GPU_2D_DEST_STRIDE / 4];
    uint32_t src_low = regs[GPU_2D_VR_SOURCE_IMAGE_LOW / 4];
    uint32_t src_high = regs[GPU_2D_VR_SOURCE_IMAGE_HIGH / 4];
    uint32_t origin_x = regs[GPU_2D_VR_SOURCE_ORIGIN_LOW / 4];
    uint32_t origin_y = regs[GPU_2D_VR_SOURCE_ORIGIN_HIGH / 4];
    uint32_t target_low = regs[GPU_2D_VR_TARGET_WINDOW_LOW / 4];
    uint32_t target_high = regs[GPU_2D_VR_TARGET_WINDOW_HIGH / 4];
    uint32_t factor_x = regs[GPU_2D_STRETCH_FACTOR_LOW / 4];
    uint32_t factor_y = regs[GPU_2D_STRETCH_FACTOR_HIGH / 4];
    uint32_t src_left = src_low & 0xffff;
    uint32_t src_top = src_low >> 16;
    uint32_t src_right = src_high & 0xffff;
    uint32_t src_bottom = src_high >> 16;
    uint32_t target_left = target_low & 0xffff;
    uint32_t target_top = target_low >> 16;
    uint32_t target_right = target_high & 0xffff;
    uint32_t target_bottom = target_high >> 16;
    uint32_t src_row_pixels = yv12 ? src_stride :
                              packed_422 ? src_stride / 2 : src_stride / 4;
    uint32_t dest_row_pixels = dest_stride / 4;
    uint64_t width, height, total_pixels, src_min, src_max;
    uint64_t u_min = UINT64_MAX, u_max = 0;
    uint64_t v_min = UINT64_MAX, v_max = 0;
    uint64_t dest_min, dest_max, bytes;
    uint32_t *pixels;
    uint32_t y;
    uint64_t pixel_index = 0;

    if (core->index != 1 ||
        regs[GPU_2D_DEST_CONFIG / 4] !=
            ((GPU_2D_HOR_FILTER_BLT_COMMAND << GPU_2D_COMMAND_SHIFT) |
             GPU_2D_FORMAT_A8R8G8B8) ||
        (yv12 ? (src_config != ((GPU_2D_FORMAT_YV12 << 24) |
                                GPU_2D_FORMAT_YV12) ||
                 (regs[GPU_2D_PE_CONTROL / 4] & ~1) || !uplane || !vplane ||
                 !u_stride || !v_stride || u_stride > 0x3ffff ||
                 v_stride > 0x3ffff ||
                 ((src_right + 1) / 2) > u_stride ||
                 ((src_right + 1) / 2) > v_stride) :
                packed_422 ? (src_config != ((source_format << 24) |
                                             source_format) ||
                              (regs[GPU_2D_PE_CONTROL / 4] & ~1) ||
                              uplane || u_stride || vplane || v_stride) :
                       (src_config != GPU_2D_FORMAT_A8R8G8B8)) ||
        regs[GPU_2D_ROP / 4] != GPU_2D_HOR_FILTER_ROP ||
        regs[GPU_2D_CONFIG / 4] || regs[GPU_2D_ALPHA_CONTROL / 4] ||
        regs[GPU_2D_PE_TRANSPARENCY / 4] ||
        regs[GPU_2D_SRC_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_ROT_ANGLE / 4] ||
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_DEST_ROTATION_HEIGHT / 4] ||
        regs[GPU_2D_VR_CONFIG_EX / 4] ||
        !src_stride || src_stride > 0x3ffff ||
        ((!yv12 && (src_stride & 3)) || (packed_422 && (src_stride & 1))) ||
        !dest_stride || dest_stride > 0x3ffff || (dest_stride & 3) ||
        (src & 3) || (dest & 3) || (yv12 && ((uplane | vplane) & 3)) ||
        (factor_x & 0x80000000) || !factor_x ||
        (factor_y & 0x80000000) || !factor_y ||
        src_left >= src_right || src_top >= src_bottom ||
        target_left >= target_right || target_top >= target_bottom ||
        src_right > src_row_pixels || target_right > dest_row_pixels) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported GC320 horizontal filter state\n");
        return false;
    }

    width = target_right - target_left;
    height = target_bottom - target_top;
    total_pixels = width * height;
    if (total_pixels > GPU_2D_MAX_PIXELS ||
        (uint64_t)dest + (uint64_t)(target_bottom - 1) * dest_stride +
        (uint64_t)target_right * 4 > (uint64_t)UINT32_MAX + 1) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 horizontal filter output exceeds bounds\n");
        return false;
    }

    src_min = UINT64_MAX;
    src_max = 0;
    for (y = target_top; y < target_bottom; y++) {
        uint32_t x;
        uint64_t source_y_fixed = ((uint64_t)src_top << 16) + origin_y +
                                  (uint64_t)(y - target_top) * factor_y;
        uint64_t source_y = source_y_fixed >> 16;

        if (source_y >= src_bottom) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 horizontal filter source row exceeds window\n");
            return false;
        }
        for (x = target_left; x < target_right; x++) {
            uint64_t source_x = ((uint64_t)src_left << 16) + origin_x +
                                (uint64_t)(x - target_left) * factor_x;
            uint64_t source_pixel = source_x >> 16;
            uint64_t first = source_pixel - 4;
            uint64_t last = source_pixel + 4;
            uint64_t first_addr, last_addr;

            if (source_pixel < 4 || first < src_left || last >= src_right) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC320 horizontal filter tap exceeds source window\n");
                return false;
            }
            first_addr = (uint64_t)src + source_y * src_stride +
                         (yv12 ? first : packed_422 ? (first & ~1) * 2 :
                                                   first * 4);
            last_addr = (uint64_t)src + source_y * src_stride +
                        (yv12 ? last + 1 : packed_422 ? ((last | 1) + 1) * 2 :
                                                  (last + 1) * 4);
            if (last_addr > (uint64_t)UINT32_MAX + 1) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC320 horizontal filter source wraps\n");
                return false;
            }
            src_min = MIN(src_min, first_addr);
            src_max = MAX(src_max, last_addr);
            if (yv12) {
                uint64_t uv_y = source_y >> 1;
                uint64_t uv_first = first >> 1;
                uint64_t uv_last = (last >> 1) + 1;
                uint64_t u_first_addr = (uint64_t)uplane +
                                        uv_y * u_stride + uv_first;
                uint64_t u_last_addr = (uint64_t)uplane +
                                       uv_y * u_stride + uv_last;
                uint64_t v_first_addr = (uint64_t)vplane +
                                        uv_y * v_stride + uv_first;
                uint64_t v_last_addr = (uint64_t)vplane +
                                       uv_y * v_stride + uv_last;

                if (u_last_addr > (uint64_t)UINT32_MAX + 1 ||
                    v_last_addr > (uint64_t)UINT32_MAX + 1) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 YV12 plane wraps\n");
                    return false;
                }
                u_min = MIN(u_min, u_first_addr);
                u_max = MAX(u_max, u_last_addr);
                v_min = MIN(v_min, v_first_addr);
                v_max = MAX(v_max, v_last_addr);
            }
        }
    }

    dest_min = (uint64_t)dest + (uint64_t)target_top * dest_stride +
               (uint64_t)target_left * 4;
    dest_max = (uint64_t)dest + (uint64_t)(target_bottom - 1) * dest_stride +
               (uint64_t)target_right * 4;
    if ((src_min < dest_max && dest_min < src_max) ||
        (yv12 && ((u_min < dest_max && dest_min < u_max) ||
                  (v_min < dest_max && dest_min < v_max)))) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: overlapping GC320 horizontal filter surfaces unsupported\n");
        return false;
    }

    pixels = g_new(uint32_t, total_pixels);
    for (y = target_top; y < target_bottom; y++) {
        uint32_t x;
        uint64_t source_y_fixed = ((uint64_t)src_top << 16) + origin_y +
                                  (uint64_t)(y - target_top) * factor_y;
        uint64_t source_y = source_y_fixed >> 16;

        for (x = target_left; x < target_right; x++) {
            uint64_t source_x = ((uint64_t)src_left << 16) + origin_x +
                                (uint64_t)(x - target_left) * factor_x;
            unsigned int phase = (source_x >> 11) & 31;
            uint64_t center = source_x >> 16;
            int64_t accum[4] = { 0 };
            unsigned int tap;

            for (tap = 0; tap < GPU_2D_FILTER_KERNEL_TAPS; tap++) {
                uint64_t sample_x = center + tap - 4;
                uint64_t pixel_addr = (uint64_t)src + source_y * src_stride +
                                      (yv12 ? sample_x :
                                       packed_422 ? (sample_x & ~1) * 2 :
                                              sample_x * 4);
                uint8_t raw[sizeof(uint32_t)] = { 0 };
                uint32_t pixel;
                int16_t coefficient = imx6_gpu_filter_coefficient(regs,
                                                                  phase, tap);
                unsigned int channel;

                if (!packed_422) {
                    if (address_space_read(&address_space_memory, pixel_addr,
                                           MEMTXATTRS_UNSPECIFIED, raw,
                                           yv12 ? 1 : sizeof(raw)) !=
                        MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: horizontal filter source read failed\n");
                        g_free(pixels);
                        return false;
                    }
                }
                if (yv12) {
                    uint8_t u, v;
                    uint64_t chroma_x = sample_x >> 1;
                    uint64_t chroma_y = source_y >> 1;
                    bool bt709 = regs[GPU_2D_PE_CONTROL / 4] & 1;

                    if (address_space_read(&address_space_memory,
                                           (uint64_t)uplane +
                                           chroma_y * u_stride + chroma_x,
                                           MEMTXATTRS_UNSPECIFIED, &u, 1) !=
                            MEMTX_OK ||
                        address_space_read(&address_space_memory,
                                           (uint64_t)vplane +
                                           chroma_y * v_stride + chroma_x,
                                           MEMTXATTRS_UNSPECIFIED, &v, 1) !=
                            MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: YV12 chroma read failed\n");
                        g_free(pixels);
                        return false;
                    }
                    pixel = imx6_gpu_yuv_to_argb(raw[0], u, v, bt709);
                } else if (packed_422) {
                    uint8_t u, v;
                    uint8_t luma;
                    bool bt709 = regs[GPU_2D_PE_CONTROL / 4] & 1;

                    if (address_space_read(&address_space_memory, pixel_addr,
                                           MEMTXATTRS_UNSPECIFIED, raw,
                                           sizeof(raw)) != MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: packed 4:2:2 source read failed\n");
                        g_free(pixels);
                        return false;
                    }
                    luma = raw[uyvy ? ((sample_x & 1) ? 3 : 1) :
                                     ((sample_x & 1) ? 2 : 0)];
                    u = raw[uyvy ? 0 : 1];
                    v = raw[uyvy ? 2 : 3];
                    pixel = imx6_gpu_yuv_to_argb(luma, u, v, bt709);
                } else {
                    pixel = ldl_le_p(raw);
                }
                for (channel = 0; channel < 4; channel++) {
                    accum[channel] +=
                        (int64_t)((pixel >> (channel * 8)) & 0xff) *
                        coefficient;
                }
            }

            pixels[pixel_index++] =
                (CLAMP((accum[0] + 0x2000) >> 14, 0, 255)) |
                (CLAMP((accum[1] + 0x2000) >> 14, 0, 255) << 8) |
                (CLAMP((accum[2] + 0x2000) >> 14, 0, 255) << 16) |
                (CLAMP((accum[3] + 0x2000) >> 14, 0, 255) << 24);
        }
    }

    for (y = target_top; y < target_bottom; y++) {
        hwaddr dest_address = (hwaddr)dest + (hwaddr)y * dest_stride +
                              (hwaddr)target_left * 4;

        bytes = width * sizeof(uint32_t);
        if (address_space_write(&address_space_memory, dest_address,
                                MEMTXATTRS_UNSPECIFIED,
                                (uint8_t *)pixels +
                                (uint64_t)(y - target_top) * bytes,
                                bytes) != MEMTX_OK) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: horizontal filter destination write failed\n");
            g_free(pixels);
            return false;
        }
    }
    g_free(pixels);

    trace_imx6_gpu_horizontal_filter(core->index, src, dest, factor_x,
                                     factor_y, total_pixels);
    return true;
}

static bool imx6_gpu_vertical_filter(IMX6GPUCore *core)
{
    IMX6GPUState *s = core->parent;
    uint32_t *regs = s->regs[core->index];
    uint32_t src = regs[GPU_2D_SRC_ADDRESS / 4];
    uint32_t src_stride = regs[GPU_2D_SRC_STRIDE / 4];
    uint32_t uplane = regs[GPU_2D_UPLANE_ADDRESS / 4];
    uint32_t u_stride = regs[GPU_2D_UPLANE_STRIDE / 4];
    uint32_t vplane = regs[GPU_2D_VPLANE_ADDRESS / 4];
    uint32_t v_stride = regs[GPU_2D_VPLANE_STRIDE / 4];
    uint32_t src_config = regs[GPU_2D_SRC_CONFIG / 4];
    uint32_t source_format = ((src_config >> 24) & 0x1f) ?
                             ((src_config >> 24) & 0x1f) : src_config;
    bool yv12 = source_format == GPU_2D_FORMAT_YV12;
    bool yuy2 = source_format == GPU_2D_FORMAT_YUY2;
    bool uyvy = source_format == GPU_2D_FORMAT_UYVY;
    bool packed_422 = yuy2 || uyvy;
    uint32_t dest = regs[GPU_2D_DEST_ADDRESS / 4];
    uint32_t dest_stride = regs[GPU_2D_DEST_STRIDE / 4];
    uint32_t src_low = regs[GPU_2D_VR_SOURCE_IMAGE_LOW / 4];
    uint32_t src_high = regs[GPU_2D_VR_SOURCE_IMAGE_HIGH / 4];
    uint32_t origin_x = regs[GPU_2D_VR_SOURCE_ORIGIN_LOW / 4];
    uint32_t origin_y = regs[GPU_2D_VR_SOURCE_ORIGIN_HIGH / 4];
    uint32_t target_low = regs[GPU_2D_VR_TARGET_WINDOW_LOW / 4];
    uint32_t target_high = regs[GPU_2D_VR_TARGET_WINDOW_HIGH / 4];
    uint32_t factor_x = regs[GPU_2D_STRETCH_FACTOR_LOW / 4];
    uint32_t factor = regs[GPU_2D_STRETCH_FACTOR_HIGH / 4];
    uint32_t src_left = src_low & 0xffff;
    uint32_t src_top = src_low >> 16;
    uint32_t src_right = src_high & 0xffff;
    uint32_t src_bottom = src_high >> 16;
    uint32_t target_left = target_low & 0xffff;
    uint32_t target_top = target_low >> 16;
    uint32_t target_right = target_high & 0xffff;
    uint32_t target_bottom = target_high >> 16;
    uint32_t src_row_pixels = yv12 ? src_stride :
                              packed_422 ? src_stride / 2 : src_stride / 4;
    uint32_t dest_row_pixels = dest_stride / 4;
    uint64_t width, height, total_pixels, src_min, src_max;
    uint64_t u_min = UINT64_MAX, u_max = 0;
    uint64_t v_min = UINT64_MAX, v_max = 0;
    uint64_t dest_min, dest_max, bytes;
    uint32_t *pixels;
    uint32_t y;
    uint64_t pixel_index = 0;

    if (core->index != 1 ||
        regs[GPU_2D_DEST_CONFIG / 4] !=
            ((GPU_2D_VER_FILTER_BLT_COMMAND << GPU_2D_COMMAND_SHIFT) |
             GPU_2D_FORMAT_A8R8G8B8) ||
        (yv12 ?
             (src_config != ((source_format << 24) | source_format) ||
              (regs[GPU_2D_PE_CONTROL / 4] & ~1) || !uplane || !vplane ||
              !u_stride || !v_stride || u_stride > 0x3ffff ||
              v_stride > 0x3ffff || ((src_right + 1) / 2) > u_stride ||
              ((src_right + 1) / 2) > v_stride) :
         packed_422 ?
             (src_config != ((source_format << 24) | source_format) ||
              (regs[GPU_2D_PE_CONTROL / 4] & ~1) ||
              regs[GPU_2D_UPLANE_ADDRESS / 4] ||
              regs[GPU_2D_UPLANE_STRIDE / 4] ||
              regs[GPU_2D_VPLANE_ADDRESS / 4] ||
              regs[GPU_2D_VPLANE_STRIDE / 4]) :
             (source_format != GPU_2D_FORMAT_A8R8G8B8 ||
              regs[GPU_2D_PE_CONTROL / 4])) ||
        regs[GPU_2D_ROP / 4] != GPU_2D_HOR_FILTER_ROP ||
        regs[GPU_2D_CONFIG / 4] || regs[GPU_2D_ALPHA_CONTROL / 4] ||
        regs[GPU_2D_PE_TRANSPARENCY / 4] ||
        regs[GPU_2D_SRC_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_ROT_ANGLE / 4] ||
        regs[GPU_2D_DEST_ROTATION_CONFIG / 4] ||
        regs[GPU_2D_DEST_ROTATION_HEIGHT / 4] ||
        regs[GPU_2D_VR_CONFIG_EX / 4] ||
        !src_stride || src_stride > 0x3ffff ||
        ((!yv12 && packed_422 && (src_stride & 1)) ||
         (!yv12 && !packed_422 && (src_stride & 3))) ||
        !dest_stride || dest_stride > 0x3ffff || (dest_stride & 3) ||
        (src & 3) || (dest & 3) || (yv12 && ((uplane | vplane) & 3)) ||
        (factor_x & 0x80000000) || !factor_x ||
        (factor & 0x80000000) || !factor ||
        src_left >= src_right || src_top >= src_bottom ||
        target_left >= target_right || target_top >= target_bottom ||
        src_right > src_row_pixels || target_right > dest_row_pixels) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: unsupported GC320 vertical filter state\n");
        return false;
    }

    width = target_right - target_left;
    height = target_bottom - target_top;
    total_pixels = width * height;
    if (total_pixels > GPU_2D_MAX_PIXELS ||
        (uint64_t)dest + (uint64_t)(target_bottom - 1) * dest_stride +
        (uint64_t)target_right * 4 > (uint64_t)UINT32_MAX + 1) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: GC320 vertical filter output exceeds bounds\n");
        return false;
    }

    src_min = UINT64_MAX;
    src_max = 0;
    for (y = target_top; y < target_bottom; y++) {
        uint64_t source_y_fixed = ((uint64_t)src_top << 16) + origin_y +
                                  (uint64_t)(y - target_top) * factor;
        uint64_t center = source_y_fixed >> 16;
        uint64_t first = center - 4;
        uint64_t last = center + 4;
        uint32_t x;

        if (center < 4 || first < src_top || last >= src_bottom) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: GC320 vertical filter tap exceeds source window\n");
            return false;
        }
        for (x = target_left; x < target_right; x++) {
            uint64_t source_x_fixed = ((uint64_t)src_left << 16) + origin_x +
                                      (uint64_t)(x - target_left) * factor_x;
            uint64_t source_x = source_x_fixed >> 16;
            uint64_t first_addr, last_addr;

            if (source_x >= src_right) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC320 vertical filter source column "
                              "exceeds window\n");
                return false;
            }
            first_addr = (uint64_t)src + first * src_stride +
                         (yv12 ? source_x :
                          packed_422 ? (source_x & ~1) * 2 : source_x * 4);
            last_addr = (uint64_t)src + last * src_stride +
                        (yv12 ? source_x + 1 :
                         packed_422 ? ((source_x | 1) + 1) * 2 :
                                      (source_x + 1) * 4);
            if (last_addr > (uint64_t)UINT32_MAX + 1) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: GC320 vertical filter source wraps\n");
                return false;
            }
            src_min = MIN(src_min, first_addr);
            src_max = MAX(src_max, last_addr);
            if (yv12) {
                uint64_t chroma_first = first >> 1;
                uint64_t chroma_last = (last >> 1) + 1;
                uint64_t chroma_x = source_x >> 1;
                uint64_t u_first_addr = (uint64_t)uplane +
                                        chroma_first * u_stride + chroma_x;
                uint64_t u_last_addr = (uint64_t)uplane +
                                       (chroma_last - 1) * u_stride +
                                       chroma_x + 1;
                uint64_t v_first_addr = (uint64_t)vplane +
                                        chroma_first * v_stride + chroma_x;
                uint64_t v_last_addr = (uint64_t)vplane +
                                       (chroma_last - 1) * v_stride +
                                       chroma_x + 1;

                if (u_last_addr > (uint64_t)UINT32_MAX + 1 ||
                    v_last_addr > (uint64_t)UINT32_MAX + 1) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: GC320 YV12 plane wraps\n");
                    return false;
                }
                u_min = MIN(u_min, u_first_addr);
                u_max = MAX(u_max, u_last_addr);
                v_min = MIN(v_min, v_first_addr);
                v_max = MAX(v_max, v_last_addr);
            }
        }
    }

    dest_min = (uint64_t)dest + (uint64_t)target_top * dest_stride +
               (uint64_t)target_left * 4;
    dest_max = (uint64_t)dest + (uint64_t)(target_bottom - 1) * dest_stride +
               (uint64_t)target_right * 4;
    if ((src_min < dest_max && dest_min < src_max) ||
        (yv12 && ((u_min < dest_max && dest_min < u_max) ||
                  (v_min < dest_max && dest_min < v_max)))) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "imx6-gpu: overlapping GC320 vertical filter surfaces unsupported\n");
        return false;
    }

    pixels = g_new(uint32_t, total_pixels);
    for (y = target_top; y < target_bottom; y++) {
        uint64_t source_y_fixed = ((uint64_t)src_top << 16) + origin_y +
                                  (uint64_t)(y - target_top) * factor;
        unsigned int phase = (source_y_fixed >> 11) & 31;
        uint64_t center = source_y_fixed >> 16;
        uint32_t x;

        for (x = target_left; x < target_right; x++) {
            uint64_t source_x_fixed = ((uint64_t)src_left << 16) + origin_x +
                                      (uint64_t)(x - target_left) * factor_x;
            uint64_t source_x = source_x_fixed >> 16;
            int64_t accum[4] = { 0 };
            unsigned int tap;

            for (tap = 0; tap < GPU_2D_FILTER_KERNEL_TAPS; tap++) {
                uint64_t source_y = center + tap - 4;
                uint64_t pixel_addr = (uint64_t)src + source_y * src_stride +
                                      (yv12 ? source_x :
                                       packed_422 ? (source_x & ~1) * 2 :
                                                    source_x * 4);
                uint8_t raw[sizeof(uint32_t)] = { 0 };
                uint32_t pixel;
                int16_t coefficient = imx6_gpu_filter_coefficient(regs,
                                                                  phase, tap);
                unsigned int channel;

                if (address_space_read(&address_space_memory, pixel_addr,
                                       MEMTXATTRS_UNSPECIFIED, raw,
                                       packed_422 ? sizeof(raw) :
                                       yv12 ? 1 : sizeof(uint32_t)) !=
                    MEMTX_OK) {
                    qemu_log_mask(LOG_GUEST_ERROR,
                                  "imx6-gpu: vertical filter source read failed\n");
                    g_free(pixels);
                    return false;
                }
                if (yv12) {
                    uint8_t u, v;
                    uint64_t chroma_y = source_y >> 1;
                    uint64_t chroma_x = source_x >> 1;
                    bool bt709 = regs[GPU_2D_PE_CONTROL / 4] & 1;

                    if (address_space_read(&address_space_memory,
                                           (uint64_t)uplane +
                                           chroma_y * u_stride + chroma_x,
                                           MEMTXATTRS_UNSPECIFIED, &u, 1) !=
                            MEMTX_OK ||
                        address_space_read(&address_space_memory,
                                           (uint64_t)vplane +
                                           chroma_y * v_stride + chroma_x,
                                           MEMTXATTRS_UNSPECIFIED, &v, 1) !=
                            MEMTX_OK) {
                        qemu_log_mask(LOG_GUEST_ERROR,
                                      "imx6-gpu: vertical YV12 chroma read failed\n");
                        g_free(pixels);
                        return false;
                    }
                    pixel = imx6_gpu_yuv_to_argb(raw[0], u, v, bt709);
                } else if (packed_422) {
                    uint8_t luma = raw[uyvy ? ((source_x & 1) ? 3 : 1) :
                                             ((source_x & 1) ? 2 : 0)];
                    uint8_t u = raw[uyvy ? 0 : 1];
                    uint8_t v = raw[uyvy ? 2 : 3];
                    bool bt709 = regs[GPU_2D_PE_CONTROL / 4] & 1;

                    pixel = imx6_gpu_yuv_to_argb(luma, u, v, bt709);
                } else {
                    pixel = ldl_le_p(raw);
                }
                for (channel = 0; channel < 4; channel++) {
                    accum[channel] +=
                        (int64_t)((pixel >> (channel * 8)) & 0xff) *
                        coefficient;
                }
            }
            pixels[pixel_index++] =
                CLAMP((accum[0] + 0x2000) >> 14, 0, 255) |
                (CLAMP((accum[1] + 0x2000) >> 14, 0, 255) << 8) |
                (CLAMP((accum[2] + 0x2000) >> 14, 0, 255) << 16) |
                (CLAMP((accum[3] + 0x2000) >> 14, 0, 255) << 24);
        }
    }

    for (y = target_top; y < target_bottom; y++) {
        hwaddr dest_address = (hwaddr)dest + (hwaddr)y * dest_stride +
                              (hwaddr)target_left * 4;

        bytes = width * sizeof(uint32_t);
        if (address_space_write(&address_space_memory, dest_address,
                                MEMTXATTRS_UNSPECIFIED,
                                (uint8_t *)pixels +
                                (uint64_t)(y - target_top) * bytes,
                                bytes) != MEMTX_OK) {
            qemu_log_mask(LOG_GUEST_ERROR,
                          "imx6-gpu: vertical filter destination write failed\n");
            g_free(pixels);
            return false;
        }
    }
    g_free(pixels);

    trace_imx6_gpu_vertical_filter(core->index, src, dest, factor_x, factor,
                                   total_pixels);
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

    /* GC320 has no modeled tile-status cache to flush. */
    if (core->index == 1 && offset == GPU_FE_3D_STARTUP_STATE) {
        return value == 1;
    }
    if (core->index == 1 && offset == GPU_FE_3D_SEMAPHORE_TOKEN) {
        if (value != GPU_FE_3D_SYNC_FE_TO_PE) {
            return false;
        }
        s->regs[core->index][offset / sizeof(uint32_t)] = value;
        trace_imx6_gpu_register_write(core->index, offset, value);
        return true;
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
        (offset >= GPU_FE_STATE_END &&
         !(core->index == 1 && offset >= GPU_2D_FILTER_KERNEL_BASE &&
           offset < GPU_2D_FILTER_KERNEL_END))) {
        return false;
    }

    if (core->index == 1 && offset == GPU_2D_VR_CONFIG) {
        s->regs[core->index][offset / sizeof(uint32_t)] = value;
        trace_imx6_gpu_register_write(core->index, offset, value);
        if (value == 1) {
            return imx6_gpu_vertical_filter(core);
        }
        if (value != 0) {
            qemu_log_mask(LOG_UNIMP,
                          "imx6-gpu: unsupported GC320 filter start mode %u\n",
                          value);
            return false;
        }
        return imx6_gpu_horizontal_filter(core);
    }

    if (core->index == 1 && offset >= GPU_2D_FILTER_KERNEL_BASE &&
        offset < GPU_2D_FILTER_KERNEL_END) {
        s->regs[core->index][offset / sizeof(uint32_t)] = value;
        trace_imx6_gpu_register_write(core->index, offset, value);
        return true;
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
    if (offset == GPU_FE_3D_STARTUP_STATE) {
        return count == 1;
    }
    if (offset == GPU_FE_3D_SEMAPHORE_TOKEN) {
        return count == 1;
    }
    return (offset >= GPU_FE_STATE_BASE &&
            offset + count * sizeof(uint32_t) <= GPU_FE_STATE_END) ||
           (offset >= GPU_2D_FILTER_KERNEL_BASE &&
            offset + count * sizeof(uint32_t) <= GPU_2D_FILTER_KERNEL_END);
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
            imx6_gpu_set_fe_dma_address(
                core, address + consumed * sizeof(uint32_t));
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
        } else if (opcode == GPU_FE_OP_STALL) {
            uint32_t token;

            if (header != GPU_FE_3D_STALL_FE_TO_PE || consumed >= words ||
                !imx6_gpu_fetch_word(address + consumed * sizeof(uint32_t),
                                     &token) ||
                token != GPU_FE_3D_STALL_FE_TO_PE_TOKEN_ALT ||
                s->regs[core->index]
                       [GPU_FE_3D_SEMAPHORE_TOKEN / sizeof(uint32_t)] !=
                GPU_FE_3D_SYNC_FE_TO_PE) {
                qemu_log_mask(LOG_GUEST_ERROR,
                              "imx6-gpu: unsupported GC320 FE-to-PE STALL\n");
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
                imx6_gpu_set_fe_dma_address(core, target);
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
            case GPU_2D_STRETCH_BLT_COMMAND:
                if (!imx6_gpu_stretchblt_rects(core, rects, count)) {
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
    if (core->index == 0) {
        memset(s->gc880_context_state, 0, sizeof(s->gc880_context_state));
        s->gc880_occlusion_query_active = false;
        s->gc880_occlusion_query_samples = 0;
        memset(s->gc880_texture_cache, 0, sizeof(s->gc880_texture_cache));
        memset(s->gc880_color_cache_address, 0,
               sizeof(s->gc880_color_cache_address));
        memset(s->gc880_depth_cache_address, 0,
               sizeof(s->gc880_depth_cache_address));
        memset(s->gc880_color_cache_data, 0,
               sizeof(s->gc880_color_cache_data));
        memset(s->gc880_depth_cache_data, 0,
               sizeof(s->gc880_depth_cache_data));
        s->gc880_color_cache_valid = 0;
        s->gc880_color_cache_dirty = 0;
        s->gc880_color_cache_replace = 0;
        s->gc880_depth_cache_valid = 0;
        s->gc880_depth_cache_dirty = 0;
        s->gc880_depth_cache_replace = 0;
    }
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

    /* Texture cache contents are derived and can be dropped on migration. */
    memset(s->gc880_texture_cache, 0, sizeof(s->gc880_texture_cache));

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
            case GPU_PROBE_CHIP_FEATURES:
                access->reset = i == 0 ? 0xe02864ad : 0xe02c7eca;
                break;
            case GPU_PROBE_CHIP_MODEL:
                access->reset = imx6_gpu_core_model(&s->core[i]);
                break;
            case GPU_PROBE_CHIP_REV:
                access->reset = imx6_gpu_core_revision(&s->core[i]);
                break;
            case GPU_PROBE_CHIP_MINOR0:
                access->reset = i == 0 ? 0xc1f99eff : 0xc1399eff;
                break;
            case GPU_PROBE_CHIP_MINOR1:
                access->reset = i == 0 ? 0xeefbf2d9 : 0x020fb2db;
                break;
            case GPU_PROBE_CHIP_MINOR2:
                access->reset = i == 0 ? 0x02100284 : 0;
                break;
            case GPU_PROBE_CHIP_MINOR3:
            case GPU_PROBE_CHIP_MINOR4:
            case GPU_PROBE_CHIP_MINOR5:
                access->reset = 0;
                break;
            case GPU_PROBE_CHIP_SPECS0:
                access->reset = i == 0 ? 0x90108868 : 0xa0410a61;
                break;
            case GPU_PROBE_CHIP_SPECS1:
                access->reset = i == 0 ? 0x0100ff00 : 0x01000008;
                break;
            case GPU_PROBE_CHIP_SPECS2:
                access->reset = i == 0 ? 0x000000c0 : 0x00000080;
                break;
            case GPU_PROBE_CHIP_SPECS3:
                access->reset = i == 0 ? 0x00008000 : 0x00001000;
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
    .version_id = 5,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_2DARRAY(regs, IMX6GPUState, 2, IMX6_GPU_REG_COUNT),
        VMSTATE_UINT8_ARRAY_V(fe_wait_parked, IMX6GPUState, 2, 2),
        VMSTATE_UINT32_ARRAY_V(gc880_context_state, IMX6GPUState,
                               IMX6_GPU_GC880_CONTEXT_SIZE / 4, 3),
        VMSTATE_BOOL_V(gc880_occlusion_query_active, IMX6GPUState, 5),
        VMSTATE_UINT64_V(gc880_occlusion_query_samples, IMX6GPUState, 5),
        VMSTATE_UINT64_ARRAY_V(gc880_color_cache_address, IMX6GPUState,
                               IMX6_GPU_FRAGMENT_CACHE_LINES, 4),
        VMSTATE_UINT64_ARRAY_V(gc880_depth_cache_address, IMX6GPUState,
                               IMX6_GPU_FRAGMENT_CACHE_LINES, 4),
        VMSTATE_UINT32_V(gc880_color_cache_valid, IMX6GPUState, 4),
        VMSTATE_UINT32_V(gc880_color_cache_dirty, IMX6GPUState, 4),
        VMSTATE_UINT32_V(gc880_color_cache_replace, IMX6GPUState, 4),
        VMSTATE_UINT32_V(gc880_depth_cache_valid, IMX6GPUState, 4),
        VMSTATE_UINT32_V(gc880_depth_cache_dirty, IMX6GPUState, 4),
        VMSTATE_UINT32_V(gc880_depth_cache_replace, IMX6GPUState, 4),
        VMSTATE_UINT8_ARRAY_V(gc880_color_cache_data, IMX6GPUState,
                              sizeof(((IMX6GPUState *)0)->
                                     gc880_color_cache_data), 4),
        VMSTATE_UINT8_ARRAY_V(gc880_depth_cache_data, IMX6GPUState,
                              sizeof(((IMX6GPUState *)0)->
                                     gc880_depth_cache_data), 4),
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
