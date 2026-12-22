/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/display/imx6_ipu.h"
#include "hw/arm/fsl-imx6.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/register.h"
#include "qemu/units.h"
#include "ui/console.h"
#include "hw/display/framebuffer.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "system/address-spaces.h"
#include "trace.h"
#include "ui/pixel_ops.h"

#define IPU_CM_BASE             0x00200000
#define IPU_IDMAC_BASE          0x00008000
#define IPU_IDMAC_CHA_EN_BASE   (IPU_CM_BASE + IPU_IDMAC_BASE + 0x0004)
#define IPU_IDMAC_SUB_ADDR_BASE (IPU_CM_BASE + IPU_IDMAC_BASE + 0x002c)
#define IPU_IDMAC_SUB_ADDR_COUNT 5
#define IPU_GPR                 (IPU_CM_BASE + 0x0000e4)
#define IPU_GPR_RW_MASK         UINT32_MAX
#define IPU_CHA_BUF0_RDY_BASE   (IPU_CM_BASE + 0x00000268)
#define IPU_CHA_BUF1_RDY_BASE   (IPU_CM_BASE + 0x00000270)
#define IPU_CHA_BUF2_RDY_BASE   (IPU_CM_BASE + 0x00000288)
#define IPU_CHA_BUF2_RDY0_MASK  0x18a02705
#define IPU_CHA_DB_MODE_BASE    (IPU_CM_BASE + 0x00000150)
#define IPU_CHA_DB_MODE0_MASK   0xbffeff2f
#define IPU_CHA_DB_MODE1_MASK   0x001fff02
#define IPU_CHA_TRB_MODE_BASE   (IPU_CM_BASE + 0x00000178)
#define IPU_TRIPLE_CUR_BUF_BASE (IPU_CM_BASE + 0x00000258)
#define IPU_TRIPLE_CUR_BUF_COUNT 4
#define IPU_CUR_BUF_0           (IPU_CM_BASE + 0x0000023c)
#define IPU_CUR_BUF_1           (IPU_CM_BASE + 0x00000240)
#define IPU_INT_STAT_BASE       (IPU_CM_BASE + 0x00000200)
#define IPU_INT_STAT_COUNT      15
#define IPU_CPMEM_BASE          (IPU_CM_BASE + 0x00100000)
#define IPU_CPMEM_ROW_COUNT     160
#define IPU_CPMEM_ROW_STRIDE    0x20
#define IPU_CPMEM_WORDS_PER_ROW 5
#define IPU_CPMEM_SIZE          (IPU_CPMEM_ROW_COUNT * IPU_CPMEM_ROW_STRIDE)
#define IPU_CPMEM_WORD_COUNT    (IPU_CPMEM_ROW_COUNT * \
                                 IPU_CPMEM_WORDS_PER_ROW)
#define IPU_SCANOUT_CHANNEL     23
#define IPU_SCANOUT_FRAME_PERIOD_NS 22727273
#define IPU_CAPTURED_FRAME_WIDTH         1024
#define IPU_CAPTURED_FRAME_HEIGHT        600
#define IPU_CAPTURED_FRAME_STRIDE        4096
#define IPU_SCANOUT_WIDTH_MAX   2048
#define IPU_SCANOUT_HEIGHT_MAX  2048
#define IPU_CONF                0x00000000
#define IPU_CONF_RW_MASK        0xfe401fef
#define IPU_DISP_GEN            0x000000c4
#define IPU_DISP_GEN_RW_MASK    0x03ff007f
#define IPU_DISP_GEN_PIPE_CLR   (1U << 6)
#define IPU_DISP_GEN_RESET      0x00400000
#define IPU_MEM_RST             0x000000dc
#define IPU_MEM_RST_START       (1U << 31)
#define IPU_MEM_RST_ENABLE_MASK 0x007fffff
#define IPU_DC_MAP_PTR          (IPU_CM_BASE + 0x00058108)
#define IPU_DC_MAP_DATA         (IPU_CM_BASE + 0x00058144)
#define IPU_DC_MAP_PTR_COUNT    15
#define IPU_DC_MAP_DATA_COUNT   12
#define IPU_DC_MAP_PTR_RW_MASK  0x7fff7fff
#define IPU_DC_MAP_DATA_RW_MASK 0x1fff1fff
#define IPU_DC_DISP_CONF1       (IPU_CM_BASE + 0x000580d8)
#define IPU_DC_DISP_CONF1_COUNT 4
#define IPU_DC_DISP_CONF1_RW_MASK 0x000000ff
#define IPU_DC_DISP_CONF1_RESET 0x00000042
#define IPU_DC_DISP_CONF2_0     (IPU_CM_BASE + 0x000580e8)
#define IPU_DC_DISP_CONF2_0_RW_MASK 0x1fffffff
#define IPU_DC_UGDE0_0          (IPU_CM_BASE + 0x00058174)
#define IPU_DC_UGDE1_0          (IPU_CM_BASE + 0x00058184)
#define IPU_DC_UGDE_RW_MASK     0x1effff7f
#define IPU_DI0_BS_CLKGEN0      (IPU_CM_BASE + 0x00040004)
#define IPU_DI0_BS_CLKGEN0_RW_MASK 0x01ff0fff
#define IPU_DI0_BS_CLKGEN1      (IPU_CM_BASE + 0x00040008)
#define IPU_DI0_BS_CLKGEN1_RW_MASK 0x01ff01ff
#define IPU_DI0_GENERAL         (IPU_CM_BASE + 0x00040000)
#define IPU_DI0_GENERAL_RW_MASK 0xfffeffff
#define IPU_DI0_GENERAL_RESET   0x00200000
#define IPU_DI0_POL             (IPU_CM_BASE + 0x00040164)
#define IPU_DI0_POL_RW_MASK     0x07ffffff
#define IPU_DI0_SYNC_AS_GEN     (IPU_CM_BASE + 0x00040054)
#define IPU_DI0_SYNC_AS_GEN_RW_MASK 0x1000efff
#define IPU_DI0_DW_GEN0         (IPU_CM_BASE + 0x00040058)
#define IPU_DI0_DW_GEN0_RW_MASK 0xffffffff
#define IPU_DI0_DW_GEN1         (IPU_CM_BASE + 0x0004005c)
#define IPU_DI0_DW_GEN1_RW_MASK 0xffffffff
#define IPU_DI0_DW_SET3_0       (IPU_CM_BASE + 0x00040118)
#define IPU_DI0_DW_SET3_0_RW_MASK 0x01ff01ff
#define IPU_DI0_SW_GEN0_1       (IPU_CM_BASE + 0x0004000c)
#define IPU_DI0_SW_GEN0_1_RW_MASK 0x7fff7fff
#define IPU_DI0_SW_GEN0_2       (IPU_CM_BASE + 0x00040010)
#define IPU_DI0_SW_GEN0_2_RW_MASK 0x7fff7fff
#define IPU_DI0_SW_GEN0_3       (IPU_CM_BASE + 0x00040014)
#define IPU_DI0_SW_GEN1_1       (IPU_CM_BASE + 0x00040030)
#define IPU_DI0_SW_GEN1_1_RW_MASK 0x7fff7fff
#define IPU_DI0_SW_GEN1_2       (IPU_CM_BASE + 0x00040034)
#define IPU_DI0_SW_GEN1_2_RW_MASK 0x7fff7fff
#define IPU_DI0_SW_GEN1_3       (IPU_CM_BASE + 0x00040038)
#define IPU_DI0_SW_GEN3_9_COUNT 7
#define IPU_DI0_SW_GEN3_9_RW_MASK 0x7fff7fff
#define IPU_DI0_STP_REP1        (IPU_CM_BASE + 0x00040148)
#define IPU_DI0_STP_REP1_RW_MASK 0x0fff0fff
#define IPU_DI0_STP_REP2        (IPU_CM_BASE + 0x0004014c)
#define IPU_DI0_STP_REP2_RW_MASK 0x0fff0fff
#define IPU_DI0_STP_REP3        (IPU_CM_BASE + 0x00040150)
#define IPU_DI0_STP_REP3_RW_MASK 0x0fff0fff
#define IPU_DI0_STP_REP4        (IPU_CM_BASE + 0x00040154)
#define IPU_DI0_STP_REP4_RW_MASK 0x0fff0fff
#define IPU_DI0_STP_REP9        (IPU_CM_BASE + 0x00040158)
#define IPU_DI0_STP_REP9_RW_MASK 0x00000fff
#define IPU_DI0_SCR_CONF        (IPU_CM_BASE + 0x00040170)
#define IPU_DI0_SCR_CONF_RW_MASK 0x00000fff
#define IPU_DMFC_BASE           (IPU_CM_BASE + 0x00060000)
#define IPU_DMFC_REG_COUNT      8
#define IPU_DMFC_WR_CHAN        0x04
#define IPU_DMFC_WR_CHAN_DEF    0x08
#define IPU_DMFC_DP_CHAN        0x0c
#define IPU_DMFC_DP_CHAN_DEF    0x10
#define IPU_DMFC_GENERAL1       0x14
#define IPU_DMFC_GENERAL2       0x18
#define IPU_DMFC_IC_CTRL        0x1c
#define IPU_DMFC_DEF_RW_MASK    0xfefefefe
#define IPU_DMFC_GENERAL1_RW_MASK 0x01fffe63
#define IPU_DMFC_GENERAL2_RW_MASK 0x1fff1fff
#define IPU_DMFC_IC_CTRL_RW_MASK 0xfffffff7
#define IPU_INT_CTRL_BASE        (IPU_CM_BASE + 0x0000003c)
#define IPU_INT_CTRL_COUNT       15
#define IPU_CSI1_BASE           (IPU_CM_BASE + 0x00038000)
#define IPU_CSI1_CPD_CTRL       (IPU_CSI1_BASE + 0x28)
#define IPU_CSI1_CPD_RC_0       (IPU_CSI1_BASE + 0x2c)
#define IPU_CSI1_CPD_RC_1       (IPU_CSI1_BASE + 0x30)
#define IPU_CSI1_CPD_RC_2       (IPU_CSI1_BASE + 0x34)
#define IPU_CSI1_CPD_RC_3       (IPU_CSI1_BASE + 0x38)
#define IPU_CSI1_CPD_RC_4       (IPU_CSI1_BASE + 0x3c)
#define IPU_CSI1_CPD_GRC_1      (IPU_CSI1_BASE + 0x60)
#define IPU_CSI1_CPD_GRC_2      (IPU_CSI1_BASE + 0x64)
#define IPU_CSI1_CPD_REG_COUNT  6
#define IPU_CSI1_CPD_GRC_COUNT  2
#define IPU_CSI1_CPD_CONST_MASK 0x01ff01ff
#define IPU_CSI0_BASE           (IPU_CM_BASE + 0x00030000)
#define IPU_CSI0_SENS_CONF      (IPU_CSI0_BASE + 0x00)
#define IPU_CSI0_SENS_FRM_SIZE  (IPU_CSI0_BASE + 0x04)
#define IPU_CSI0_ACT_FRM_SIZE   (IPU_CSI0_BASE + 0x08)
#define IPU_CSI0_OUT_FRM_CTRL   (IPU_CSI0_BASE + 0x0c)
#define IPU_CSI0_CCIR_CODE_1    (IPU_CSI0_BASE + 0x14)
#define IPU_CSI0_SETUP_COUNT    5
#define IPU_CSI0_SENS_CONF_MASK 0xbfffffff
#define IPU_CSI0_FRAME_SIZE_MASK 0x0fff1fff
#define IPU_CSI0_OUT_FRM_CTRL_MASK 0xdfff0fff
#define IPU_CSI0_CCIR_CODE_1_MASK 0x013f0fff
#define IPU_UNIMP_WORDS         (FSL_IMX6_IPU_1_SIZE / 4 / 64)

struct IMX6IPUState {
    SysBusDevice parent_obj;

    MemoryRegion container;
    MemoryRegion unimplemented;
    MemoryRegion cpmem_mr;
    QemuConsole *con;
    MemoryRegionSection fbsection;
    hwaddr fb_base;
    uint32_t fb_stride;
    uint32_t fb_width;
    uint32_t fb_height;
    uint8_t fb_component_shift[3];
    bool fb_invalidate;
    uint32_t cpmem[IPU_CPMEM_WORD_COUNT];
    uint32_t idmac_cha_en[2];
    uint32_t idmac_sub_addr[IPU_IDMAC_SUB_ADDR_COUNT];
    uint32_t gpr;
    uint32_t channel_ready[4];
    uint32_t channel_ready2[2];
    uint32_t current_buffer[2];
    uint32_t db_mode[2];
    uint32_t trb_mode[2];
    uint32_t triple_current[IPU_TRIPLE_CUR_BUF_COUNT];
    RegisterInfo idmac_cha_en_reg_info[2];
    RegisterInfo idmac_sub_addr_reg_info[IPU_IDMAC_SUB_ADDR_COUNT];
    RegisterInfo gpr_reg_info;
    RegisterInfo channel_ready_reg_info[4];
    RegisterInfo channel_ready2_reg_info[2];
    RegisterInfo current_buffer_reg_info[2];
    RegisterInfo db_mode_reg_info[2];
    RegisterInfo trb_mode_reg_info[2];
    RegisterInfo triple_current_reg_info[IPU_TRIPLE_CUR_BUF_COUNT];
    RegisterInfo dmfc_reg_info[IPU_DMFC_REG_COUNT];
    uint32_t dmfc[IPU_DMFC_REG_COUNT];
    RegisterInfo int_ctrl_reg_info[IPU_INT_CTRL_COUNT];
    uint32_t int_ctrl[IPU_INT_CTRL_COUNT];
    RegisterInfo int_stat_reg_info[IPU_INT_STAT_COUNT];
    uint32_t int_stat[IPU_INT_STAT_COUNT];
    QEMUTimer *frame_timer;
    uint64_t nfack_remaining_ns;
    RegisterInfo csi1_cpd_reg_info[IPU_CSI1_CPD_REG_COUNT];
    uint32_t csi1_cpd[IPU_CSI1_CPD_REG_COUNT];
    RegisterInfo csi1_grc_reg_info[IPU_CSI1_CPD_GRC_COUNT];
    uint32_t csi1_grc[IPU_CSI1_CPD_GRC_COUNT];
    RegisterInfo csi0_setup_reg_info[IPU_CSI0_SETUP_COUNT - 1];
    RegisterInfo csi0_ccir_code1_reg_info;
    uint32_t csi0_setup[IPU_CSI0_SETUP_COUNT];
    RegisterInfo conf_reg_info;
    uint32_t conf;
    RegisterInfo disp_gen_reg_info;
    uint32_t disp_gen;
    RegisterInfo mem_rst_reg_info;
    uint32_t mem_rst;
    RegisterInfo dc_map_ptr_reg_info[IPU_DC_MAP_PTR_COUNT];
    uint32_t dc_map_ptr[IPU_DC_MAP_PTR_COUNT];
    RegisterInfo dc_map_data_reg_info[IPU_DC_MAP_DATA_COUNT];
    uint32_t dc_map_data[IPU_DC_MAP_DATA_COUNT];
    RegisterInfo dc_disp_conf1_reg_info[IPU_DC_DISP_CONF1_COUNT];
    uint32_t dc_disp_conf1[IPU_DC_DISP_CONF1_COUNT];
    RegisterInfo dc_disp_conf2_0_reg_info;
    uint32_t dc_disp_conf2_0;
    RegisterInfo ugde0_reg_info;
    uint32_t ugde0;
    RegisterInfo ugde1_reg_info;
    uint32_t ugde1;
    RegisterInfo di0_clkgen0_reg_info;
    uint32_t di0_clkgen0;
    RegisterInfo di0_clkgen1_reg_info;
    uint32_t di0_clkgen1;
    RegisterInfo di0_general_reg_info;
    uint32_t di0_general;
    RegisterInfo di0_pol_reg_info;
    uint32_t di0_pol;
    RegisterInfo di0_sync_as_gen_reg_info;
    uint32_t di0_sync_as_gen;
    RegisterInfo di0_dw_gen0_reg_info;
    uint32_t di0_dw_gen0;
    RegisterInfo di0_dw_gen1_reg_info;
    uint32_t di0_dw_gen1;
    RegisterInfo di0_dw_set3_0_reg_info;
    uint32_t di0_dw_set3_0;
    RegisterInfo di0_sw_gen0_1_reg_info;
    uint32_t di0_sw_gen0_1;
    RegisterInfo di0_sw_gen0_2_reg_info;
    uint32_t di0_sw_gen0_2;
    RegisterInfo di0_sw_gen1_1_reg_info;
    uint32_t di0_sw_gen1_1;
    RegisterInfo di0_sw_gen1_2_reg_info;
    uint32_t di0_sw_gen1_2;
    RegisterInfo di0_sw_gen0_3_9_reg_info[IPU_DI0_SW_GEN3_9_COUNT];
    uint32_t di0_sw_gen0_3_9[IPU_DI0_SW_GEN3_9_COUNT];
    RegisterInfo di0_sw_gen1_3_9_reg_info[IPU_DI0_SW_GEN3_9_COUNT];
    uint32_t di0_sw_gen1_3_9[IPU_DI0_SW_GEN3_9_COUNT];
    RegisterInfo di0_stp_rep1_reg_info;
    uint32_t di0_stp_rep1;
    RegisterInfo di0_stp_rep2_reg_info;
    uint32_t di0_stp_rep2;
    RegisterInfo di0_stp_rep3_reg_info;
    uint32_t di0_stp_rep3;
    RegisterInfo di0_stp_rep4_reg_info;
    uint32_t di0_stp_rep4;
    RegisterInfo di0_stp_rep9_reg_info;
    uint32_t di0_stp_rep9;
    RegisterInfo di0_scr_conf_reg_info;
    uint32_t di0_scr_conf;
    uint64_t *unimp_reads;
    uint64_t *unimp_writes;
    qemu_irq sync_irq;
    qemu_irq error_irq;
    Clock *di0_clk;
};

static uint32_t imx6_ipu_cpmem_field(IMX6IPUState *s, unsigned channel,
                                    unsigned row, unsigned first,
                                    unsigned width)
{
    unsigned int base = channel * 2 * IPU_CPMEM_WORDS_PER_ROW +
                        row * IPU_CPMEM_WORDS_PER_ROW;
    uint32_t value = 0;

    for (unsigned int bit = 0; bit < width; bit++) {
        unsigned int pos = first + bit;

        if (s->cpmem[base + pos / 32] & (1U << (pos % 32))) {
            value |= 1U << bit;
        }
    }

    return value;
}

static void imx6_ipu_invalidate_display(IMX6IPUState *s)
{
    s->fb_invalidate = true;
    if (s->con) {
        qemu_console_hw_invalidate(s->con);
    }
}

static void imx6_ipu_display_invalidate(void *opaque)
{
    IMX6_IPU(opaque)->fb_invalidate = true;
}

static void imx6_ipu_draw_line_xrgb8888(void *opaque, uint8_t *dst,
                                       const uint8_t *src, int width,
                                       int dststep)
{
    IMX6IPUState *s = opaque;
    uint32_t *dst32 = (uint32_t *)dst;

    for (int x = 0; x < width; x++) {
        uint32_t pixel = ldl_le_p(src);

        *dst32++ = rgb_to_pixel32(
            (pixel >> s->fb_component_shift[0]) & 0xff,
            (pixel >> s->fb_component_shift[1]) & 0xff,
            (pixel >> s->fb_component_shift[2]) & 0xff);
        src += 4;
    }
}

static hwaddr imx6_ipu_scanout_base(IMX6IPUState *s)
{
    unsigned int current;
    unsigned int channel = IPU_SCANOUT_CHANNEL;
    unsigned int triple_index = 0;
    hwaddr base0 = imx6_ipu_cpmem_field(s, channel, 1, 0, 29) << 3;
    hwaddr base1 = imx6_ipu_cpmem_field(s, channel, 1, 29, 29) << 3;

    if (s->trb_mode[0] & (1U << channel)) {
        triple_index = (s->triple_current[channel / 16] >>
                        ((channel % 16) * 2)) & 3;
        if (triple_index == 2) {
            return (hwaddr)imx6_ipu_cpmem_field(s, 69, 1, 0, 29) << 3;
        }
    } else if (s->db_mode[0] & (1U << channel)) {
        current = (s->current_buffer[channel / 32] >> (channel % 32)) & 1;
        triple_index = current;
    }

    return triple_index ? base1 : base0;
}

static bool imx6_ipu_scanout_config(IMX6IPUState *s, uint32_t *width,
                                    uint32_t *height, uint32_t *stride,
                                    hwaddr *base)
{
    uint32_t format;
    uint32_t offsets[3];
    uint32_t widths[3];

    *width = imx6_ipu_cpmem_field(s, IPU_SCANOUT_CHANNEL, 0, 125, 13) + 1;
    *height = imx6_ipu_cpmem_field(s, IPU_SCANOUT_CHANNEL, 0, 138, 12) + 1;
    *stride = imx6_ipu_cpmem_field(s, IPU_SCANOUT_CHANNEL, 1, 102, 14) + 1;
    format = imx6_ipu_cpmem_field(s, IPU_SCANOUT_CHANNEL, 1, 85, 4);
    *base = imx6_ipu_scanout_base(s);

    for (unsigned int i = 0; i < ARRAY_SIZE(offsets); i++) {
        widths[i] = imx6_ipu_cpmem_field(
            s, IPU_SCANOUT_CHANNEL, 1, 116 + i * 3, 3) + 1;
        offsets[i] = imx6_ipu_cpmem_field(
            s, IPU_SCANOUT_CHANNEL, 1, 128 + i * 5, 5);
        if (widths[i] != 8 || offsets[i] + widths[i] > 32) {
            return false;
        }
        s->fb_component_shift[i] = 32 - offsets[i] - widths[i];
    }

    return format == 7 && *width <= IPU_SCANOUT_WIDTH_MAX &&
           *height <= IPU_SCANOUT_HEIGHT_MAX && *stride >= *width * 4 &&
           *base != 0 && (hwaddr)*stride * *height <= 16 * MiB;
}

static bool imx6_ipu_frame_active(IMX6IPUState *s)
{
    uint32_t width, height, stride;
    hwaddr base;

    if (!(s->idmac_cha_en[0] & BIT(IPU_SCANOUT_CHANNEL)) ||
        !imx6_ipu_scanout_config(s, &width, &height, &stride, &base)) {
        return false;
    }

    /* The captured 44 Hz mode scopes this modeled frame cadence. */
    return width == IPU_CAPTURED_FRAME_WIDTH &&
           height == IPU_CAPTURED_FRAME_HEIGHT &&
           stride == IPU_CAPTURED_FRAME_STRIDE;
}

static void imx6_ipu_update_sync_irq(IMX6IPUState *s)
{
    bool pending = false;

    for (unsigned int i = 0; i < IPU_INT_STAT_COUNT; i++) {
        pending |= (s->int_stat[i] & s->int_ctrl[i]) != 0;
    }
    qemu_set_irq(s->sync_irq, pending);
}

static void imx6_ipu_update_frame_timer(IMX6IPUState *s)
{
    if (!s->frame_timer) {
        return;
    }

    if (!imx6_ipu_frame_active(s)) {
        timer_del(s->frame_timer);
    } else if (!timer_pending(s->frame_timer)) {
        timer_mod_ns(s->frame_timer,
                     qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                     IPU_SCANOUT_FRAME_PERIOD_NS);
    }
}

static void imx6_ipu_channel23_latch_buffer(IMX6IPUState *s)
{
    const uint32_t mask = BIT(IPU_SCANOUT_CHANNEL);
    unsigned current, next;
    uint32_t *ready;

    if (s->trb_mode[0] & mask) {
        uint32_t shift = (IPU_SCANOUT_CHANNEL % 16) * 2;

        current = (s->triple_current[IPU_SCANOUT_CHANNEL / 16] >> shift) & 3;
        for (next = 0; next < 3; next++) {
            ready = next == 2 ? s->channel_ready2 :
                    &s->channel_ready[next ? 2 : 0];
            if (next != current && (*ready & mask)) {
                *ready &= ~mask;
                s->triple_current[IPU_SCANOUT_CHANNEL / 16] =
                    (s->triple_current[IPU_SCANOUT_CHANNEL / 16] &
                     ~(3U << shift)) | (next << shift);
                imx6_ipu_invalidate_display(s);
                return;
            }
        }
    } else if (s->db_mode[0] & mask) {
        current = (s->current_buffer[0] >> IPU_SCANOUT_CHANNEL) & 1;
        for (next = 0; next < 2; next++) {
            if (next != current &&
                (s->channel_ready[next ? 2 : 0] & mask)) {
                s->channel_ready[next ? 2 : 0] &= ~mask;
                s->current_buffer[0] =
                    (s->current_buffer[0] & ~mask) | (next <<
                                                       IPU_SCANOUT_CHANNEL);
                imx6_ipu_invalidate_display(s);
                return;
            }
        }
    }
}

static void imx6_ipu_frame_timer(void *opaque)
{
    IMX6IPUState *s = opaque;

    if (!imx6_ipu_frame_active(s)) {
        return;
    }

    imx6_ipu_channel23_latch_buffer(s);

    /* Channel 23 is the captured 44 Hz background sync framebuffer. */
    /* Linux maps BG_SYNC_EOF to functional IRQ 23 (STAT/CTRL bank 1). */
    s->int_stat[0] |= BIT(IPU_SCANOUT_CHANNEL);
    s->int_stat[2] |= BIT(IPU_SCANOUT_CHANNEL);
    trace_imx6_ipu_eof_frame(IPU_SCANOUT_CHANNEL);
    trace_imx6_ipu_nfack_frame(IPU_SCANOUT_CHANNEL);
    imx6_ipu_update_sync_irq(s);
    timer_mod_ns(s->frame_timer,
                 qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                 IPU_SCANOUT_FRAME_PERIOD_NS);
}

static bool imx6_ipu_update_display(void *opaque)
{
    IMX6IPUState *s = opaque;
    DisplaySurface *surface = qemu_console_surface(s->con);
    uint32_t width, height, stride;
    hwaddr base;
    int first = 0, last = 0;

    if (!(s->idmac_cha_en[0] & (1U << IPU_SCANOUT_CHANNEL))) {
        return true;
    }

    if (!imx6_ipu_scanout_config(s, &width, &height, &stride, &base)) {
        return true;
    }
    if (surface_width(surface) != width || surface_height(surface) != height) {
        qemu_console_resize(s->con, width, height);
        surface = qemu_console_surface(s->con);
        s->fb_invalidate = true;
    }

    if (s->fb_invalidate || s->fb_base != base || s->fb_stride != stride ||
        s->fb_width != width || s->fb_height != height) {
        if (s->fbsection.mr) {
            memory_region_unref(s->fbsection.mr);
            memset(&s->fbsection, 0, sizeof(s->fbsection));
        }
        framebuffer_update_memory_section(&s->fbsection, get_system_memory(),
                                          base, height, stride);
        if (!s->fbsection.mr) {
            return true;
        }
        s->fb_base = base;
        s->fb_stride = stride;
        s->fb_width = width;
        s->fb_height = height;
    }

    framebuffer_update_display(surface, &s->fbsection, width, height, stride,
                               surface_stride(surface), 0, s->fb_invalidate,
                               imx6_ipu_draw_line_xrgb8888, s, &first, &last);
    if (first >= 0) {
        qemu_console_update(s->con, 0, first, width, last - first + 1);
    }
    s->fb_invalidate = false;
    return true;
}

static const GraphicHwOps imx6_ipu_graphic_ops = {
    .invalidate = imx6_ipu_display_invalidate,
    .gfx_update = imx6_ipu_update_display,
};

static void imx6_ipu_realize(DeviceState *dev, Error **errp)
{
    IMX6IPUState *s = IMX6_IPU(dev);

    s->fb_invalidate = true;
    s->frame_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                  imx6_ipu_frame_timer, s);
    s->con = qemu_graphic_console_create(dev, 0, &imx6_ipu_graphic_ops, s);
}

static void imx6_ipu_unrealize(DeviceState *dev)
{
    IMX6IPUState *s = IMX6_IPU(dev);

    timer_free(s->frame_timer);
    s->frame_timer = NULL;
    if (s->fbsection.mr) {
        memory_region_unref(s->fbsection.mr);
        s->fbsection.mr = NULL;
    }
    if (s->con) {
        qemu_graphic_console_close(s->con);
        s->con = NULL;
    }
}

static const MemoryRegionOps imx6_ipu_register_ops = {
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

static uint64_t imx6_ipu_unimplemented_read(void *opaque, hwaddr offset,
                                            unsigned size);
static void imx6_ipu_unimplemented_write(void *opaque, hwaddr offset,
                                         uint64_t value, unsigned size);

static bool imx6_ipu_cpmem_index(hwaddr offset, unsigned *index)
{
    unsigned int row, word;

    if (offset >= IPU_CPMEM_SIZE || (offset & 3)) {
        return false;
    }

    row = offset / IPU_CPMEM_ROW_STRIDE;
    word = (offset % IPU_CPMEM_ROW_STRIDE) / sizeof(uint32_t);
    if (word >= IPU_CPMEM_WORDS_PER_ROW) {
        return false;
    }

    *index = row * IPU_CPMEM_WORDS_PER_ROW + word;
    return true;
}

static uint64_t imx6_ipu_cpmem_read(void *opaque, hwaddr offset,
                                    unsigned size)
{
    IMX6IPUState *s = IMX6_IPU(opaque);
    unsigned int index;

    if (!imx6_ipu_cpmem_index(offset, &index)) {
        return imx6_ipu_unimplemented_read(opaque, IPU_CPMEM_BASE + offset,
                                           size);
    }

    trace_imx6_ipu_cpmem_read(offset, s->cpmem[index]);
    return s->cpmem[index];
}

static void imx6_ipu_cpmem_write(void *opaque, hwaddr offset, uint64_t value,
                                 unsigned size)
{
    IMX6IPUState *s = IMX6_IPU(opaque);
    unsigned int index;

    if (!imx6_ipu_cpmem_index(offset, &index)) {
        imx6_ipu_unimplemented_write(opaque, IPU_CPMEM_BASE + offset, value,
                                     size);
        return;
    }

    s->cpmem[index] = value;
    trace_imx6_ipu_cpmem_write(offset, value);
    if (index / (2 * IPU_CPMEM_WORDS_PER_ROW) == IPU_SCANOUT_CHANNEL ||
        index / (2 * IPU_CPMEM_WORDS_PER_ROW) == 69) {
        imx6_ipu_invalidate_display(s);
        imx6_ipu_update_frame_timer(s);
    }
}

static const MemoryRegionOps imx6_ipu_cpmem_ops = {
    .read = imx6_ipu_cpmem_read,
    .write = imx6_ipu_cpmem_write,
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

static uint64_t imx6_ipu_channel_ready_pre_write(RegisterInfo *reg,
                                                  uint64_t value)
{
    IMX6IPUState *s = IMX6_IPU(reg->opaque);
    static const unsigned gpr_bit[] = { 28, 29, 30, 31 };
    unsigned index = reg->access->addr / sizeof(uint32_t);

    assert(index < ARRAY_SIZE(s->channel_ready));

    if (s->gpr & (1U << gpr_bit[index])) {
        return s->channel_ready[index] & ~value;
    }

    return s->channel_ready[index] | value;
}

static uint64_t imx6_ipu_channel_ready2_pre_write(RegisterInfo *reg,
                                                   uint64_t value)
{
    IMX6IPUState *s = IMX6_IPU(reg->opaque);
    unsigned index = reg->access->addr / sizeof(uint32_t);

    assert(index < ARRAY_SIZE(s->channel_ready2));

    if (s->gpr & (1U << (20 + index))) {
        return s->channel_ready2[index] & ~value;
    }

    return s->channel_ready2[index] | value;
}

static void imx6_ipu_register_write_post(RegisterInfo *reg, uint64_t value)
{
    IMX6IPUState *s = IMX6_IPU(reg->opaque);
    uint32_t *data = reg->data;
    uintptr_t data_addr = (uintptr_t)data;
    hwaddr offset = reg->access->addr;
    uintptr_t ptr_start = (uintptr_t)&s->dc_map_ptr[0];
    uintptr_t data_start = (uintptr_t)&s->dc_map_data[0];
    uintptr_t conf1_start = (uintptr_t)&s->dc_disp_conf1[0];
    uintptr_t dmfc_start = (uintptr_t)&s->dmfc[0];
    uintptr_t idmac_start = (uintptr_t)&s->idmac_cha_en[0];
    uintptr_t sub_addr_start = (uintptr_t)&s->idmac_sub_addr[0];
    uintptr_t gpr_addr = (uintptr_t)&s->gpr;
    uintptr_t ready_start = (uintptr_t)&s->channel_ready[0];
    uintptr_t ready2_start = (uintptr_t)&s->channel_ready2[0];
    uintptr_t db_mode_start = (uintptr_t)&s->db_mode[0];
    uintptr_t trb_mode_start = (uintptr_t)&s->trb_mode[0];
    uintptr_t csi1_cpd_start = (uintptr_t)&s->csi1_cpd[0];
    uintptr_t csi1_grc_start = (uintptr_t)&s->csi1_grc[0];
    uintptr_t csi0_setup_start = (uintptr_t)&s->csi0_setup[0];
    uintptr_t di0_sw_gen0_3_9_start = (uintptr_t)&s->di0_sw_gen0_3_9[0];
    uintptr_t di0_sw_gen1_3_9_start = (uintptr_t)&s->di0_sw_gen1_3_9[0];
    uintptr_t int_ctrl_start = (uintptr_t)&s->int_ctrl[0];
    uintptr_t int_stat_start = (uintptr_t)&s->int_stat[0];
    bool int_ctrl_write = false;

    if (data_addr >= int_ctrl_start &&
        data_addr < int_ctrl_start + sizeof(s->int_ctrl)) {
        offset = IPU_INT_CTRL_BASE + data_addr - int_ctrl_start;
        int_ctrl_write = true;
    } else if (data_addr >= int_stat_start &&
               data_addr < int_stat_start + sizeof(s->int_stat)) {
        offset = IPU_INT_STAT_BASE + data_addr - int_stat_start;
    } else if (data_addr >= dmfc_start &&
        data_addr < dmfc_start + sizeof(s->dmfc)) {
        offset = IPU_DMFC_BASE + data_addr - dmfc_start;
    } else if (data_addr >= idmac_start &&
               data_addr < idmac_start + sizeof(s->idmac_cha_en)) {
        offset = IPU_IDMAC_CHA_EN_BASE + data_addr - idmac_start;
    } else if (data_addr >= sub_addr_start &&
               data_addr < sub_addr_start + sizeof(s->idmac_sub_addr)) {
        offset = IPU_IDMAC_SUB_ADDR_BASE + data_addr - sub_addr_start;
    } else if (data_addr == gpr_addr) {
        offset = IPU_GPR;
    } else if (data_addr >= ready_start &&
               data_addr < ready_start + sizeof(s->channel_ready)) {
        offset = IPU_CHA_BUF0_RDY_BASE + data_addr - ready_start;
    } else if (data_addr >= ready2_start &&
               data_addr < ready2_start + sizeof(s->channel_ready2)) {
        offset = IPU_CHA_BUF2_RDY_BASE + data_addr - ready2_start;
    } else if (data_addr >= db_mode_start &&
               data_addr < db_mode_start + sizeof(s->db_mode)) {
        offset = IPU_CHA_DB_MODE_BASE + data_addr - db_mode_start;
    } else if (data_addr >= trb_mode_start &&
               data_addr < trb_mode_start + sizeof(s->trb_mode)) {
        offset = IPU_CHA_TRB_MODE_BASE + data_addr - trb_mode_start;
    } else if (data_addr >= csi1_cpd_start &&
               data_addr < csi1_cpd_start + sizeof(s->csi1_cpd)) {
        offset = IPU_CSI1_CPD_CTRL + data_addr - csi1_cpd_start;
    } else if (data_addr >= csi1_grc_start &&
               data_addr < csi1_grc_start + sizeof(s->csi1_grc)) {
        offset = IPU_CSI1_CPD_GRC_1 + data_addr - csi1_grc_start;
    } else if (data_addr >= csi0_setup_start &&
               data_addr < csi0_setup_start + sizeof(s->csi0_setup)) {
        static const hwaddr csi0_offsets[] = {
            IPU_CSI0_SENS_CONF, IPU_CSI0_SENS_FRM_SIZE,
            IPU_CSI0_ACT_FRM_SIZE, IPU_CSI0_OUT_FRM_CTRL,
            IPU_CSI0_CCIR_CODE_1,
        };
        unsigned int index = (data_addr - csi0_setup_start) / sizeof(uint32_t);

        offset = csi0_offsets[index];
    } else if (data_addr >= di0_sw_gen0_3_9_start &&
               data_addr < di0_sw_gen0_3_9_start +
                           sizeof(s->di0_sw_gen0_3_9)) {
        offset = IPU_DI0_SW_GEN0_3 + data_addr - di0_sw_gen0_3_9_start;
    } else if (data_addr >= di0_sw_gen1_3_9_start &&
               data_addr < di0_sw_gen1_3_9_start +
                           sizeof(s->di0_sw_gen1_3_9)) {
        offset = IPU_DI0_SW_GEN1_3 + data_addr - di0_sw_gen1_3_9_start;
    } else if (data == &s->disp_gen) {
        offset = IPU_DISP_GEN;
    } else if (data == &s->mem_rst) {
        offset = IPU_MEM_RST;
    } else if (data == &s->ugde0) {
        offset = IPU_DC_UGDE0_0;
    } else if (data == &s->ugde1) {
        offset = IPU_DC_UGDE1_0;
    } else if (data == &s->dc_disp_conf2_0) {
        offset = IPU_DC_DISP_CONF2_0;
    } else if (data_addr >= conf1_start &&
               data_addr < conf1_start + sizeof(s->dc_disp_conf1)) {
        offset = IPU_DC_DISP_CONF1 +
                 (data_addr - conf1_start) / sizeof(s->dc_disp_conf1[0]) * 4;
    } else if (data == &s->di0_clkgen0) {
        offset = IPU_DI0_BS_CLKGEN0;
    } else if (data == &s->di0_clkgen1) {
        offset = IPU_DI0_BS_CLKGEN1;
    } else if (data == &s->di0_general) {
        offset = IPU_DI0_GENERAL;
    } else if (data == &s->di0_pol) {
        offset = IPU_DI0_POL;
    } else if (data == &s->di0_sync_as_gen) {
        offset = IPU_DI0_SYNC_AS_GEN;
    } else if (data == &s->di0_dw_gen0) {
        offset = IPU_DI0_DW_GEN0;
    } else if (data == &s->di0_dw_gen1) {
        offset = IPU_DI0_DW_GEN1;
    } else if (data == &s->di0_dw_set3_0) {
        offset = IPU_DI0_DW_SET3_0;
    } else if (data == &s->di0_sw_gen0_1) {
        offset = IPU_DI0_SW_GEN0_1;
    } else if (data == &s->di0_sw_gen0_2) {
        offset = IPU_DI0_SW_GEN0_2;
    } else if (data == &s->di0_sw_gen1_1) {
        offset = IPU_DI0_SW_GEN1_1;
    } else if (data == &s->di0_sw_gen1_2) {
        offset = IPU_DI0_SW_GEN1_2;
    } else if (data == &s->di0_stp_rep1) {
        offset = IPU_DI0_STP_REP1;
    } else if (data == &s->di0_stp_rep2) {
        offset = IPU_DI0_STP_REP2;
    } else if (data == &s->di0_stp_rep3) {
        offset = IPU_DI0_STP_REP3;
    } else if (data == &s->di0_stp_rep4) {
        offset = IPU_DI0_STP_REP4;
    } else if (data == &s->di0_stp_rep9) {
        offset = IPU_DI0_STP_REP9;
    } else if (data == &s->di0_scr_conf) {
        offset = IPU_DI0_SCR_CONF;
    } else if (data_addr >= ptr_start &&
               data_addr < ptr_start + sizeof(s->dc_map_ptr)) {
        offset = IPU_DC_MAP_PTR + (data_addr - ptr_start);
    } else if (data_addr >= data_start &&
               data_addr < data_start + sizeof(s->dc_map_data)) {
        offset = IPU_DC_MAP_DATA + (data_addr - data_start);
    }

    trace_imx6_ipu_register_write(offset, value);
    if (int_ctrl_write) {
        trace_imx6_ipu_int_ctrl_write(offset, value);
    }

    if (reg->data && offset == IPU_DISP_GEN) {
        /* Model the documented self-clear, not an IPU display-pipe effect. */
        *(uint32_t *)reg->data &= ~IPU_DISP_GEN_PIPE_CLR;
    }

    if ((offset >= IPU_IDMAC_CHA_EN_BASE &&
         offset < IPU_IDMAC_CHA_EN_BASE + sizeof(s->idmac_cha_en)) ||
        (offset >= IPU_CHA_DB_MODE_BASE &&
         offset < IPU_CHA_DB_MODE_BASE + sizeof(s->db_mode)) ||
        (offset >= IPU_CHA_TRB_MODE_BASE &&
         offset < IPU_CHA_TRB_MODE_BASE + sizeof(s->trb_mode))) {
        imx6_ipu_invalidate_display(s);
        imx6_ipu_update_frame_timer(s);
    }
    imx6_ipu_update_sync_irq(s);
}

static uint64_t imx6_ipu_current_buffer_post_read(RegisterInfo *reg,
                                                   uint64_t value)
{
    trace_imx6_ipu_current_buffer_read(reg->access->addr + IPU_CUR_BUF_0,
                                       value);
    return value;
}

static uint64_t imx6_ipu_triple_current_post_read(RegisterInfo *reg,
                                                   uint64_t value)
{
    trace_imx6_ipu_current_buffer_read(
        reg->access->addr + IPU_TRIPLE_CUR_BUF_BASE, value);
    return value;
}

static uint64_t imx6_ipu_int_stat_post_read(RegisterInfo *reg,
                                             uint64_t value)
{
    uint32_t implemented_sources = 0;

    if (reg->access->addr == 0 ||
        reg->access->addr == 2 * sizeof(uint32_t)) {
        implemented_sources = BIT(IPU_SCANOUT_CHANNEL);
    }
    if (value & ~implemented_sources) {
        qemu_log_mask(LOG_UNIMP,
                      "IPU interrupt status event generation is not implemented\n");
    }
    trace_imx6_ipu_int_stat_read(reg->access->addr + IPU_INT_STAT_BASE,
                                 value);
    return value;
}

static uint64_t imx6_ipu_mem_rst_pre_write(RegisterInfo *reg, uint64_t value)
{
    IMX6IPUState *s = IMX6_IPU(reg->opaque);

    if ((value & IPU_MEM_RST_START) && (value & BIT(2))) {
        memset(s->cpmem, 0, sizeof(s->cpmem));
    }

    return value & ~IPU_MEM_RST_START;
}

static const RegisterAccessInfo imx6_ipu_conf_access[] = {
    {
        .name = "IPU_CONF",
        .addr = IPU_CONF,
        .rsvd = ~((uint64_t)IPU_CONF_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_gpr_access[] = {
    {
        .name = "IPU_GPR",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_GPR_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_idmac_cha_en_access[] = {
    {
        .name = "IDMAC_CHA_EN_1",
        .addr = 0,
        .rsvd = 0,
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
    {
        .name = "IDMAC_CHA_EN_2",
        .addr = sizeof(uint32_t),
        .rsvd = 0,
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

#define IPU_SUB_ADDR_ACCESS(index, mask) \
    { .name = "IDMAC_SUB_ADDR_" #index, \
      .addr = (index) * sizeof(uint32_t), \
      .rsvd = ~((uint64_t)(mask)), .reset = 0, \
      .post_write = imx6_ipu_register_write_post }

static const RegisterAccessInfo imx6_ipu_idmac_sub_addr_access[] = {
    IPU_SUB_ADDR_ACCESS(0, UINT32_MAX),
    IPU_SUB_ADDR_ACCESS(1, 0x7f7f7f7f),
    IPU_SUB_ADDR_ACCESS(2, 0x007f7f7f),
    IPU_SUB_ADDR_ACCESS(3, 0x7f7f7f7f),
    IPU_SUB_ADDR_ACCESS(4, 0x007f7f7f),
};

static const RegisterAccessInfo imx6_ipu_channel_ready_access[] = {
    {
        .name = "IPU_CH_BUF0_RDY0",
        .addr = 0,
        .pre_write = imx6_ipu_channel_ready_pre_write,
        .post_write = imx6_ipu_register_write_post,
    },
    {
        .name = "IPU_CH_BUF0_RDY1",
        .addr = sizeof(uint32_t),
        .pre_write = imx6_ipu_channel_ready_pre_write,
        .post_write = imx6_ipu_register_write_post,
    },
    {
        .name = "IPU_CH_BUF1_RDY0",
        .addr = 2 * sizeof(uint32_t),
        .pre_write = imx6_ipu_channel_ready_pre_write,
        .post_write = imx6_ipu_register_write_post,
    },
    {
        .name = "IPU_CH_BUF1_RDY1",
        .addr = 3 * sizeof(uint32_t),
        .pre_write = imx6_ipu_channel_ready_pre_write,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_channel_ready2_access[] = {
    {
        .name = "IPU_CH_BUF2_RDY0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_CHA_BUF2_RDY0_MASK),
        .pre_write = imx6_ipu_channel_ready2_pre_write,
        .post_write = imx6_ipu_register_write_post,
    },
    {
        .name = "IPU_CH_BUF2_RDY1",
        .addr = sizeof(uint32_t),
        .pre_write = imx6_ipu_channel_ready2_pre_write,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_db_mode_access[] = {
    {
        .name = "IPU_CH_DB_MODE_SEL0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_CHA_DB_MODE0_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
    {
        .name = "IPU_CH_DB_MODE_SEL1",
        .addr = sizeof(uint32_t),
        .rsvd = ~((uint64_t)IPU_CHA_DB_MODE1_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_trb_mode_access[] = {
    {
        .name = "IPU_CH_TRB_MODE_SEL0",
        .addr = 0,
        .rsvd = 0,
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
    {
        .name = "IPU_CH_TRB_MODE_SEL1",
        .addr = sizeof(uint32_t),
        .rsvd = 0,
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_triple_current_access[] = {
    {
        .name = "IPU_TRIPLE_CUR_BUF_0",
        .addr = 0,
        .ro = UINT32_MAX,
        .reset = 0,
        .post_read = imx6_ipu_triple_current_post_read,
    },
    {
        .name = "IPU_TRIPLE_CUR_BUF_1",
        .addr = sizeof(uint32_t),
        .ro = UINT32_MAX,
        .reset = 0,
        .post_read = imx6_ipu_triple_current_post_read,
    },
    {
        .name = "IPU_TRIPLE_CUR_BUF_2",
        .addr = 2 * sizeof(uint32_t),
        .ro = UINT32_MAX,
        .reset = 0,
        .post_read = imx6_ipu_triple_current_post_read,
    },
    {
        .name = "IPU_TRIPLE_CUR_BUF_3",
        .addr = 3 * sizeof(uint32_t),
        .ro = UINT32_MAX,
        .reset = 0,
        .post_read = imx6_ipu_triple_current_post_read,
    },
};

static const RegisterAccessInfo imx6_ipu_current_buffer_access[] = {
    {
        .name = "IPU_CUR_BUF_0",
        .addr = 0,
        .ro = UINT32_MAX,
        .reset = 0,
        .post_read = imx6_ipu_current_buffer_post_read,
    },
    {
        .name = "IPU_CUR_BUF_1",
        .addr = sizeof(uint32_t),
        .ro = UINT32_MAX,
        .reset = 0,
        .post_read = imx6_ipu_current_buffer_post_read,
    },
};

static const RegisterAccessInfo imx6_ipu_disp_gen_access[] = {
    {
        .name = "IPU_DISP_GEN",
        /* This register array is mapped at IPU_CM_BASE + IPU_DISP_GEN. */
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DISP_GEN_RW_MASK),
        .reset = IPU_DISP_GEN_RESET,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_mem_rst_access[] = {
    {
        .name = "IPU_MEM_RST",
        /* This register array is mapped at IPU_CM_BASE + IPU_MEM_RST. */
        .addr = 0,
        .rsvd = ~((uint64_t)(IPU_MEM_RST_ENABLE_MASK | IPU_MEM_RST_START)),
        .reset = 0,
        .pre_write = imx6_ipu_mem_rst_pre_write,
        .post_write = imx6_ipu_register_write_post,
    },
};

#define IPU_DMFC_ACCESS(reg, offset, mask, reset_value) \
    { \
        .name = (reg), \
        .addr = (offset), \
        .rsvd = ~((uint64_t)(mask)), \
        .reset = (reset_value), \
        .post_write = imx6_ipu_register_write_post, \
    }

static const RegisterAccessInfo imx6_ipu_dmfc_access[] = {
    IPU_DMFC_ACCESS("DMFC_WR_CHAN", IPU_DMFC_WR_CHAN, UINT32_MAX, 0),
    IPU_DMFC_ACCESS("DMFC_WR_CHAN_DEF", IPU_DMFC_WR_CHAN_DEF,
                    IPU_DMFC_DEF_RW_MASK, 0x20202020),
    IPU_DMFC_ACCESS("DMFC_DP_CHAN", IPU_DMFC_DP_CHAN, UINT32_MAX, 0),
    IPU_DMFC_ACCESS("DMFC_DP_CHAN_DEF", IPU_DMFC_DP_CHAN_DEF,
                    IPU_DMFC_DEF_RW_MASK, 0x20202020),
    IPU_DMFC_ACCESS("DMFC_GENERAL1", IPU_DMFC_GENERAL1,
                    IPU_DMFC_GENERAL1_RW_MASK, 0x00000003),
    IPU_DMFC_ACCESS("DMFC_GENERAL2", IPU_DMFC_GENERAL2,
                    IPU_DMFC_GENERAL2_RW_MASK, 0),
    IPU_DMFC_ACCESS("DMFC_IC_CTRL", IPU_DMFC_IC_CTRL,
                    IPU_DMFC_IC_CTRL_RW_MASK, 0x00000002),
};

/* Interrupt-enable storage/readback only; no IRQ causes are generated. */
#define IPU_INT_CTRL_ACCESS(index, reg_name, mask) \
    { .name = (reg_name), \
      .addr = (index) * sizeof(uint32_t), \
      .rsvd = ~((uint64_t)(mask)), .reset = 0, \
      .post_write = imx6_ipu_register_write_post }

static const RegisterAccessInfo imx6_ipu_int_ctrl_access[] = {
    IPU_INT_CTRL_ACCESS(0, "IPU_INT_CTRL_1", 0xbffeff2f),
    IPU_INT_CTRL_ACCESS(1, "IPU_INT_CTRL_2", 0x001fff02),
    IPU_INT_CTRL_ACCESS(2, "IPU_INT_CTRL_3", 0xbffeff2f),
    IPU_INT_CTRL_ACCESS(3, "IPU_INT_CTRL_4", 0x001fff02),
    IPU_INT_CTRL_ACCESS(4, "IPU_INT_CTRL_5", 0xbffeff2f),
    IPU_INT_CTRL_ACCESS(5, "IPU_INT_CTRL_6", 0x001fff02),
    IPU_INT_CTRL_ACCESS(6, "IPU_INT_CTRL_7", 0xbf8fffff),
    IPU_INT_CTRL_ACCESS(7, "IPU_INT_CTRL_8", 0x00181e02),
    /* Live target readback and Linux usage support stored CTRL9 enables. */
    IPU_INT_CTRL_ACCESS(8, "IPU_INT_CTRL_9", 0xdc000001),
    IPU_INT_CTRL_ACCESS(9, "IPU_INT_CTRL_10", 0x777f000f),
    IPU_INT_CTRL_ACCESS(10, "IPU_INT_CTRL_11", 0x0670182f),
    IPU_INT_CTRL_ACCESS(11, "IPU_INT_CTRL_12", 0x0007ffff),
    IPU_INT_CTRL_ACCESS(12, "IPU_INT_CTRL_13", 0xbffeff2f),
    IPU_INT_CTRL_ACCESS(13, "IPU_INT_CTRL_14", 0x001fff02),
    IPU_INT_CTRL_ACCESS(14, "IPU_INT_CTRL_15", UINT32_MAX),
};

#define IPU_INT_STAT_ACCESS(index, mask) \
    { .name = "IPU_INT_STAT", \
      .addr = (index) * sizeof(uint32_t), \
      .rsvd = ~((uint64_t)(mask)), .w1c = (mask), .reset = 0, \
      .post_read = imx6_ipu_int_stat_post_read, \
      .post_write = imx6_ipu_register_write_post }

static const RegisterAccessInfo imx6_ipu_int_stat_access[] = {
    IPU_INT_STAT_ACCESS(0, 0xbffeff2f),
    IPU_INT_STAT_ACCESS(1, 0x001fff02),
    IPU_INT_STAT_ACCESS(2, 0xbffeff2f),
    IPU_INT_STAT_ACCESS(3, 0x001fff02),
    IPU_INT_STAT_ACCESS(4, 0xbffeff2f),
    IPU_INT_STAT_ACCESS(5, 0x001fff02),
    IPU_INT_STAT_ACCESS(6, 0xbf8fffff),
    IPU_INT_STAT_ACCESS(7, 0x00181e02),
    IPU_INT_STAT_ACCESS(8, 0xdc000001),
    IPU_INT_STAT_ACCESS(9, 0x777f000f),
    IPU_INT_STAT_ACCESS(10, 0x0670182f),
    IPU_INT_STAT_ACCESS(11, 0x0007ffff),
    IPU_INT_STAT_ACCESS(12, 0xbffeff2f),
    IPU_INT_STAT_ACCESS(13, 0x001fff02),
    IPU_INT_STAT_ACCESS(14, UINT32_MAX),
};

#undef IPU_INT_STAT_ACCESS

static const RegisterAccessInfo imx6_ipu_csi1_cpd_access[] = {
    { .name = "CSI1_CPD_CTRL", .addr = 0x00,
      .rsvd = UINT32_MAX, .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI1_CPD_RC_0", .addr = 0x04,
      .rsvd = ~((uint64_t)IPU_CSI1_CPD_CONST_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI1_CPD_RC_1", .addr = 0x08,
      .rsvd = ~((uint64_t)IPU_CSI1_CPD_CONST_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI1_CPD_RC_2", .addr = 0x0c,
      .rsvd = ~((uint64_t)IPU_CSI1_CPD_CONST_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI1_CPD_RC_3", .addr = 0x10,
      .rsvd = ~((uint64_t)IPU_CSI1_CPD_CONST_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI1_CPD_RC_4", .addr = 0x14,
      .rsvd = ~((uint64_t)IPU_CSI1_CPD_CONST_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
};

static const RegisterAccessInfo imx6_ipu_csi1_grc_access[] = {
    { .name = "CSI1_CPD_GRC_1", .addr = 0x00,
      .rsvd = ~((uint64_t)IPU_CSI1_CPD_CONST_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI1_CPD_GRC_2", .addr = 0x04,
      .rsvd = ~((uint64_t)IPU_CSI1_CPD_CONST_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
};

static uint64_t imx6_ipu_csi0_sens_conf_pre_write(RegisterInfo *reg,
                                                   uint64_t value)
{
    if (value & BIT(29)) {
        qemu_log_mask(LOG_UNIMP,
                      "IPU CSI0 force-EOF event is not implemented\n");
        value &= ~BIT(29);
    }
    return value;
}

static const RegisterAccessInfo imx6_ipu_csi0_setup_access[] = {
    { .name = "CSI0_SENS_CONF", .addr = 0,
      .rsvd = ~((uint64_t)IPU_CSI0_SENS_CONF_MASK), .reset = 0,
      .pre_write = imx6_ipu_csi0_sens_conf_pre_write,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI0_SENS_FRM_SIZE", .addr = 4,
      .rsvd = ~((uint64_t)IPU_CSI0_FRAME_SIZE_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI0_ACT_FRM_SIZE", .addr = 8,
      .rsvd = ~((uint64_t)IPU_CSI0_FRAME_SIZE_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
    { .name = "CSI0_OUT_FRM_CTRL", .addr = 12,
      .rsvd = ~((uint64_t)IPU_CSI0_OUT_FRM_CTRL_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
};

static const RegisterAccessInfo imx6_ipu_csi0_ccir_code1_access[] = {
    { .name = "CSI0_CCIR_CODE_1", .addr = 0,
      .rsvd = ~((uint64_t)IPU_CSI0_CCIR_CODE_1_MASK), .reset = 0,
      .post_write = imx6_ipu_register_write_post },
};

#define IPU_DC_MAP_PTR_ACCESS(index) \
    { \
        .name = "IPU_DC_MAP_CONF_PTR_" #index, \
        .addr = (index) * sizeof(uint32_t), \
        .rsvd = ~((uint64_t)IPU_DC_MAP_PTR_RW_MASK), \
        .reset = 0, \
        .post_write = imx6_ipu_register_write_post, \
    }

static const RegisterAccessInfo imx6_ipu_dc_map_ptr_access[] = {
    IPU_DC_MAP_PTR_ACCESS(0),
    IPU_DC_MAP_PTR_ACCESS(1),
    IPU_DC_MAP_PTR_ACCESS(2),
    IPU_DC_MAP_PTR_ACCESS(3),
    IPU_DC_MAP_PTR_ACCESS(4),
    IPU_DC_MAP_PTR_ACCESS(5),
    IPU_DC_MAP_PTR_ACCESS(6),
    IPU_DC_MAP_PTR_ACCESS(7),
    IPU_DC_MAP_PTR_ACCESS(8),
    IPU_DC_MAP_PTR_ACCESS(9),
    IPU_DC_MAP_PTR_ACCESS(10),
    IPU_DC_MAP_PTR_ACCESS(11),
    IPU_DC_MAP_PTR_ACCESS(12),
    IPU_DC_MAP_PTR_ACCESS(13),
    IPU_DC_MAP_PTR_ACCESS(14),
};

#define IPU_DC_MAP_DATA_ACCESS(index) \
    { \
        .name = "IPU_DC_MAP_CONF_DATA_" #index, \
        .addr = (index) * sizeof(uint32_t), \
        .rsvd = ~((uint64_t)IPU_DC_MAP_DATA_RW_MASK), \
        .reset = 0, \
        .post_write = imx6_ipu_register_write_post, \
    }

static const RegisterAccessInfo imx6_ipu_dc_map_data_access[] = {
    IPU_DC_MAP_DATA_ACCESS(0),
    IPU_DC_MAP_DATA_ACCESS(1),
    IPU_DC_MAP_DATA_ACCESS(2),
    IPU_DC_MAP_DATA_ACCESS(3),
    IPU_DC_MAP_DATA_ACCESS(4),
    IPU_DC_MAP_DATA_ACCESS(5),
    IPU_DC_MAP_DATA_ACCESS(6),
    IPU_DC_MAP_DATA_ACCESS(7),
    IPU_DC_MAP_DATA_ACCESS(8),
    IPU_DC_MAP_DATA_ACCESS(9),
    IPU_DC_MAP_DATA_ACCESS(10),
    IPU_DC_MAP_DATA_ACCESS(11),
};

static const RegisterAccessInfo imx6_ipu_ugde0_access[] = {
    {
        .name = "IPU_DC_UGDE0_0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DC_UGDE_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_ugde1_access[] = {
    {
        .name = "IPU_DC_UGDE1_0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DC_UGDE_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_dc_disp_conf2_0_access[] = {
    {
        .name = "IPU_DC_DISP_CONF2_0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DC_DISP_CONF2_0_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

#define IPU_DC_DISP_CONF1_ACCESS(index) \
    { \
        .name = "IPU_DC_DISP_CONF1_" #index, \
        .addr = (index) * sizeof(uint32_t), \
        .rsvd = ~((uint64_t)IPU_DC_DISP_CONF1_RW_MASK), \
        .reset = IPU_DC_DISP_CONF1_RESET, \
        .post_write = imx6_ipu_register_write_post, \
    }

static const RegisterAccessInfo imx6_ipu_dc_disp_conf1_access[] = {
    IPU_DC_DISP_CONF1_ACCESS(0),
    IPU_DC_DISP_CONF1_ACCESS(1),
    IPU_DC_DISP_CONF1_ACCESS(2),
    IPU_DC_DISP_CONF1_ACCESS(3),
};

static const RegisterAccessInfo imx6_ipu_di0_clkgen0_access[] = {
    {
        .name = "IPU_DI0_BS_CLKGEN0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_BS_CLKGEN0_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_clkgen1_access[] = {
    {
        .name = "IPU_DI0_BS_CLKGEN1",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_BS_CLKGEN1_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_general_access[] = {
    {
        .name = "IPU_DI0_GENERAL",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_GENERAL_RW_MASK),
        .reset = IPU_DI0_GENERAL_RESET,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_pol_access[] = {
    {
        .name = "IPU_DI0_POL",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_POL_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_sync_as_gen_access[] = {
    {
        .name = "IPU_DI0_SYNC_AS_GEN",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_SYNC_AS_GEN_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_dw_gen0_access[] = {
    {
        .name = "IPU_DI0_DW_GEN_0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_DW_GEN0_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_dw_gen1_access[] = {
    {
        .name = "IPU_DI0_DW_GEN_1",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_DW_GEN1_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_dw_set3_0_access[] = {
    {
        .name = "IPU_DI0_DW_SET3_0",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_DW_SET3_0_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_sw_gen0_1_access[] = {
    {
        .name = "IPU_DI0_SW_GEN0_1",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_SW_GEN0_1_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_sw_gen0_2_access[] = {
    {
        .name = "IPU_DI0_SW_GEN0_2",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_SW_GEN0_2_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_sw_gen1_1_access[] = {
    {
        .name = "IPU_DI0_SW_GEN1_1",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_SW_GEN1_1_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_sw_gen1_2_access[] = {
    {
        .name = "IPU_DI0_SW_GEN1_2",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_SW_GEN1_2_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

#define IPU_DI0_SW_GEN3_9_ACCESS(reg_name, index) \
    { \
        .name = reg_name, \
        .addr = (index) * sizeof(uint32_t), \
        .rsvd = ~((uint64_t)IPU_DI0_SW_GEN3_9_RW_MASK), \
        .reset = 0, \
        .post_write = imx6_ipu_register_write_post, \
    }

static const RegisterAccessInfo imx6_ipu_di0_sw_gen0_3_9_access[] = {
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN0_3", 0),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN0_4", 1),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN0_5", 2),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN0_6", 3),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN0_7", 4),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN0_8", 5),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN0_9", 6),
};

static const RegisterAccessInfo imx6_ipu_di0_sw_gen1_3_9_access[] = {
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN1_3", 0),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN1_4", 1),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN1_5", 2),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN1_6", 3),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN1_7", 4),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN1_8", 5),
    IPU_DI0_SW_GEN3_9_ACCESS("IPU_DI0_SW_GEN1_9", 6),
};

#undef IPU_DI0_SW_GEN3_9_ACCESS

static const RegisterAccessInfo imx6_ipu_di0_stp_rep1_access[] = {
    {
        .name = "IPU_DI0_STP_REP_1",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_STP_REP1_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_stp_rep2_access[] = {
    {
        .name = "IPU_DI0_STP_REP_2",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_STP_REP2_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_stp_rep3_access[] = {
    {
        .name = "IPU_DI0_STP_REP_3",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_STP_REP3_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_stp_rep4_access[] = {
    {
        .name = "IPU_DI0_STP_REP_4",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_STP_REP4_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_stp_rep9_access[] = {
    {
        .name = "IPU_DI0_STP_REP_9",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_STP_REP9_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static const RegisterAccessInfo imx6_ipu_di0_scr_conf_access[] = {
    {
        .name = "IPU_DI0_SCR_CONF",
        .addr = 0,
        .rsvd = ~((uint64_t)IPU_DI0_SCR_CONF_RW_MASK),
        .reset = 0,
        .post_write = imx6_ipu_register_write_post,
    },
};

static bool imx6_ipu_first_unimplemented(IMX6IPUState *s, hwaddr offset,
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

static uint64_t imx6_ipu_unimplemented_read(void *opaque, hwaddr offset,
                                           unsigned size)
{
    IMX6IPUState *s = IMX6_IPU(opaque);

    if (imx6_ipu_first_unimplemented(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size %u\n", TYPE_IMX6_IPU, offset, size);
        trace_imx6_ipu_unimplemented(offset, false, 0);
    }
    return 0;
}

static void imx6_ipu_unimplemented_write(void *opaque, hwaddr offset,
                                        uint64_t value, unsigned size)
{
    IMX6IPUState *s = IMX6_IPU(opaque);

    if (imx6_ipu_first_unimplemented(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size %u value 0x%" PRIx64 "\n",
                      TYPE_IMX6_IPU, offset, size, value);
        trace_imx6_ipu_unimplemented(offset, true, value);
    }
}

static const MemoryRegionOps imx6_ipu_unimplemented_ops = {
    .read = imx6_ipu_unimplemented_read,
    .write = imx6_ipu_unimplemented_write,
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

static void imx6_ipu_reset(DeviceState *dev)
{
    IMX6IPUState *s = IMX6_IPU(dev);

    timer_del(s->frame_timer);
    register_reset(&s->conf_reg_info);
    register_reset(&s->gpr_reg_info);
    for (unsigned int i = 0; i < ARRAY_SIZE(s->idmac_cha_en_reg_info); i++) {
        register_reset(&s->idmac_cha_en_reg_info[i]);
    }
    for (unsigned int i = 0; i < ARRAY_SIZE(s->idmac_sub_addr_reg_info); i++) {
        register_reset(&s->idmac_sub_addr_reg_info[i]);
    }
    for (unsigned int i = 0; i < ARRAY_SIZE(s->channel_ready_reg_info); i++) {
        register_reset(&s->channel_ready_reg_info[i]);
    }
    for (unsigned int i = 0; i < ARRAY_SIZE(s->channel_ready2_reg_info); i++) {
        register_reset(&s->channel_ready2_reg_info[i]);
    }
    for (unsigned int i = 0; i < ARRAY_SIZE(s->current_buffer_reg_info); i++) {
        register_reset(&s->current_buffer_reg_info[i]);
    }
    for (unsigned int i = 0; i < ARRAY_SIZE(s->db_mode_reg_info); i++) {
        register_reset(&s->db_mode_reg_info[i]);
        register_reset(&s->trb_mode_reg_info[i]);
    }
    for (unsigned int i = 0;
         i < ARRAY_SIZE(s->triple_current_reg_info); i++) {
        register_reset(&s->triple_current_reg_info[i]);
    }
    register_reset(&s->disp_gen_reg_info);
    register_reset(&s->mem_rst_reg_info);
    for (unsigned int i = 1; i < IPU_DMFC_REG_COUNT; i++) {
        register_reset(&s->dmfc_reg_info[i]);
    }
    for (unsigned int i = 0; i < IPU_INT_CTRL_COUNT; i++) {
        register_reset(&s->int_ctrl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IPU_INT_STAT_COUNT; i++) {
        register_reset(&s->int_stat_reg_info[i]);
    }
    for (unsigned int i = 0; i < IPU_CSI1_CPD_REG_COUNT; i++) {
        register_reset(&s->csi1_cpd_reg_info[i]);
    }
    for (unsigned int i = 0; i < IPU_CSI1_CPD_GRC_COUNT; i++) {
        register_reset(&s->csi1_grc_reg_info[i]);
    }
    for (unsigned int i = 0; i < IPU_CSI0_SETUP_COUNT - 1; i++) {
        register_reset(&s->csi0_setup_reg_info[i]);
    }
    register_reset(&s->csi0_ccir_code1_reg_info);
    for (unsigned int i = 0; i < IPU_DC_MAP_PTR_COUNT; i++) {
        register_reset(&s->dc_map_ptr_reg_info[i]);
    }
    for (unsigned int i = 0; i < IPU_DC_MAP_DATA_COUNT; i++) {
        register_reset(&s->dc_map_data_reg_info[i]);
    }
    for (unsigned int i = 0; i < IPU_DC_DISP_CONF1_COUNT; i++) {
        register_reset(&s->dc_disp_conf1_reg_info[i]);
    }
    register_reset(&s->dc_disp_conf2_0_reg_info);
    register_reset(&s->ugde0_reg_info);
    register_reset(&s->ugde1_reg_info);
    register_reset(&s->di0_clkgen0_reg_info);
    register_reset(&s->di0_clkgen1_reg_info);
    register_reset(&s->di0_general_reg_info);
    register_reset(&s->di0_pol_reg_info);
    register_reset(&s->di0_sync_as_gen_reg_info);
    register_reset(&s->di0_dw_gen0_reg_info);
    register_reset(&s->di0_dw_gen1_reg_info);
    register_reset(&s->di0_dw_set3_0_reg_info);
    register_reset(&s->di0_sw_gen0_1_reg_info);
    register_reset(&s->di0_sw_gen0_2_reg_info);
    register_reset(&s->di0_sw_gen1_1_reg_info);
    register_reset(&s->di0_sw_gen1_2_reg_info);
    for (unsigned int i = 0; i < IPU_DI0_SW_GEN3_9_COUNT; i++) {
        register_reset(&s->di0_sw_gen0_3_9_reg_info[i]);
        register_reset(&s->di0_sw_gen1_3_9_reg_info[i]);
    }
    register_reset(&s->di0_stp_rep1_reg_info);
    register_reset(&s->di0_stp_rep2_reg_info);
    register_reset(&s->di0_stp_rep3_reg_info);
    register_reset(&s->di0_stp_rep4_reg_info);
    register_reset(&s->di0_stp_rep9_reg_info);
    register_reset(&s->di0_scr_conf_reg_info);
    memset(s->unimp_reads, 0, IPU_UNIMP_WORDS * sizeof(uint64_t));
    memset(s->unimp_writes, 0, IPU_UNIMP_WORDS * sizeof(uint64_t));
    memset(s->cpmem, 0, sizeof(s->cpmem));
    s->nfack_remaining_ns = 0;
    s->fb_base = 0;
    s->fb_stride = 0;
    s->fb_width = 0;
    s->fb_height = 0;
    imx6_ipu_invalidate_display(s);
    imx6_ipu_update_sync_irq(s);
    trace_imx6_ipu_reset();
}

static int imx6_ipu_pre_save(void *opaque)
{
    IMX6IPUState *s = opaque;

    s->nfack_remaining_ns = 0;
    if (timer_pending(s->frame_timer)) {
        int64_t deadline = timer_expire_time_ns(s->frame_timer);
        int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

        if (deadline > now) {
            s->nfack_remaining_ns = deadline - now;
        }
    }
    return 0;
}

static int imx6_ipu_post_load(void *opaque, int version_id)
{
    IMX6IPUState *s = opaque;

    if (version_id < 23) {
        /* Earlier streams did not carry DMFC state. */
        s->dmfc[1] = 0;
        s->dmfc[2] = 0x20202020;
        s->dmfc[3] = 0;
        s->dmfc[4] = 0x20202020;
        s->dmfc[5] = 0x00000003;
        s->dmfc[6] = 0;
        s->dmfc[7] = 0x00000002;
    }
    if (version_id < 25) {
        memset(s->int_ctrl, 0, sizeof(s->int_ctrl));
    }
    if (version_id < 28) {
        memset(s->idmac_sub_addr, 0, sizeof(s->idmac_sub_addr));
    }
    if (version_id < 29) {
        memset(s->csi0_setup, 0, sizeof(s->csi0_setup));
    }
    if (version_id < 30) {
        memset(s->di0_sw_gen0_3_9, 0, sizeof(s->di0_sw_gen0_3_9));
        memset(s->di0_sw_gen1_3_9, 0, sizeof(s->di0_sw_gen1_3_9));
    }
    if (version_id < 31) {
        memset(s->int_stat, 0, sizeof(s->int_stat));
        s->nfack_remaining_ns = 0;
    }
    if (version_id < 32) {
        memset(s->current_buffer, 0, sizeof(s->current_buffer));
    }
    if (version_id < 24) {
        /* Earlier streams did not carry the captured CSI1 compander setup. */
        memset(s->csi1_cpd, 0, sizeof(s->csi1_cpd));
        memset(s->csi1_grc, 0, sizeof(s->csi1_grc));
    }
    if (version_id < 3) {
        /* Older streams treated this offset as unimplemented and read as 0. */
        s->disp_gen = 0;
    }
    if (version_id < 4) {
        /* Older streams treated this offset as unimplemented and read as 0. */
        s->mem_rst = 0;
    }
    if (version_id < 5) {
        /* Older streams treated these words as unimplemented and read as 0. */
        memset(s->dc_map_ptr, 0, sizeof(s->dc_map_ptr));
        memset(s->dc_map_data, 0, sizeof(s->dc_map_data));
    }
    if (version_id < 6) {
        /* Older streams treated these event registers as unimplemented. */
        s->ugde0 = 0;
        s->ugde1 = 0;
    }
    if (version_id < 7) {
        /* Older streams treated these DI registers as unimplemented. */
        s->di0_clkgen0 = 0;
        s->di0_clkgen1 = 0;
    }
    if (version_id < 8) {
        /* Older streams treated DI0_GENERAL as unimplemented and read as 0. */
        s->di0_general = IPU_DI0_GENERAL_RESET;
    }
    if (version_id < 9) {
        /* Older streams treated DI0_POL as unimplemented and read as 0. */
        s->di0_pol = 0;
    }
    if (version_id < 10) {
        /* Older streams treated DI0_SYNC_AS_GEN as unimplemented. */
        s->di0_sync_as_gen = 0;
    }
    if (version_id < 11) {
        /* Older streams treated DI0_DW_GEN_0 as unimplemented. */
        s->di0_dw_gen0 = 0;
    }
    if (version_id < 12) {
        /* Older streams treated these sync-wave registers as unimplemented. */
        s->di0_sw_gen0_1 = 0;
        s->di0_sw_gen1_1 = 0;
    }
    if (version_id < 21) {
        /* Older streams treated DI0_DW_GEN_1 as unimplemented. */
        s->di0_dw_gen1 = 0;
    }
    if (version_id < 22) {
        memset(s->cpmem, 0, sizeof(s->cpmem));
    }
    if (version_id < 13) {
        /* Older streams treated this step-repeat word as unimplemented. */
        s->di0_stp_rep1 = 0;
    }
    if (version_id < 14) {
        /* Older streams treated these words as unimplemented. */
        s->di0_stp_rep2 = 0;
        s->di0_stp_rep3 = 0;
    }
    if (version_id < 15) {
        /* Older streams treated these words as unimplemented. */
        s->di0_stp_rep4 = 0;
        s->di0_stp_rep9 = 0;
    }
    if (version_id < 16) {
        /* Older streams treated this word as unimplemented. */
        s->di0_scr_conf = 0;
    }
    if (version_id < 17) {
        /* Older streams treated these sync-wave words as unimplemented. */
        s->di0_sw_gen0_2 = 0;
        s->di0_sw_gen1_2 = 0;
    }
    if (version_id < 19) {
        /* Older streams treated this DC configuration word as unimplemented. */
        s->dc_disp_conf2_0 = 0;
    }
    if (version_id < 20) {
        /* Older streams omitted these formerly unimplemented words. */
        for (unsigned int i = 0; i < IPU_DC_DISP_CONF1_COUNT; i++) {
            s->dc_disp_conf1[i] = IPU_DC_DISP_CONF1_RESET;
        }
    }
    if (version_id < 18) {
        /* Older streams treated this data-wave word as unimplemented. */
        s->di0_dw_set3_0 = 0;
    }
    s->fb_base = 0;
    s->fb_stride = 0;
    s->fb_width = 0;
    s->fb_height = 0;
    imx6_ipu_invalidate_display(s);
    if (s->nfack_remaining_ns) {
        timer_mod_ns(s->frame_timer,
                     qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                     s->nfack_remaining_ns);
        s->nfack_remaining_ns = 0;
    }
    imx6_ipu_update_sync_irq(s);
    imx6_ipu_update_frame_timer(s);
    return 0;
}

static void imx6_ipu_init(Object *obj)
{
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    IMX6IPUState *s = IMX6_IPU(obj);
    RegisterInfoArray *reg_array;

    s->unimp_reads = g_new0(uint64_t, IPU_UNIMP_WORDS);
    s->unimp_writes = g_new0(uint64_t, IPU_UNIMP_WORDS);
    s->di0_clk = qdev_init_clock_in(DEVICE(obj), "di0", NULL, NULL, 0);

    memory_region_init(&s->container, obj, TYPE_IMX6_IPU,
                       FSL_IMX6_IPU_1_SIZE);
    memory_region_init_io(&s->unimplemented, obj,
                          &imx6_ipu_unimplemented_ops, s,
                          "imx6-ipu-unimplemented",
                          FSL_IMX6_IPU_1_SIZE);
    memory_region_add_subregion_overlap(&s->container, 0,
                                        &s->unimplemented, 0);

    memory_region_init_io(&s->cpmem_mr, obj, &imx6_ipu_cpmem_ops, s,
                          "imx6-ipu-cpmem", IPU_CPMEM_SIZE);
    memory_region_add_subregion_overlap(&s->container, IPU_CPMEM_BASE,
                                        &s->cpmem_mr, 1);

    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_conf_access,
                                      ARRAY_SIZE(imx6_ipu_conf_access),
                                      &s->conf_reg_info, &s->conf,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_CM_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_gpr_access,
                                      ARRAY_SIZE(imx6_ipu_gpr_access),
                                      &s->gpr_reg_info, &s->gpr,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_GPR,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_idmac_cha_en_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_idmac_cha_en_access),
                                      s->idmac_cha_en_reg_info,
                                      s->idmac_cha_en,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->idmac_cha_en));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_IDMAC_CHA_EN_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_idmac_sub_addr_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_idmac_sub_addr_access),
                                      s->idmac_sub_addr_reg_info,
                                      s->idmac_sub_addr,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->idmac_sub_addr));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_IDMAC_SUB_ADDR_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_channel_ready_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_channel_ready_access),
                                      s->channel_ready_reg_info,
                                      s->channel_ready,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->channel_ready));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CHA_BUF0_RDY_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_channel_ready2_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_channel_ready2_access),
                                      s->channel_ready2_reg_info,
                                      s->channel_ready2,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->channel_ready2));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CHA_BUF2_RDY_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_db_mode_access,
                                      ARRAY_SIZE(imx6_ipu_db_mode_access),
                                      s->db_mode_reg_info, s->db_mode,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->db_mode));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CHA_DB_MODE_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_trb_mode_access,
                                      ARRAY_SIZE(imx6_ipu_trb_mode_access),
                                      s->trb_mode_reg_info, s->trb_mode,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->trb_mode));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CHA_TRB_MODE_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_triple_current_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_triple_current_access),
                                      s->triple_current_reg_info,
                                      s->triple_current,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->triple_current));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_TRIPLE_CUR_BUF_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_current_buffer_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_current_buffer_access),
                                      s->current_buffer_reg_info,
                                      s->current_buffer,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->current_buffer));
    memory_region_add_subregion_overlap(&s->container, IPU_CUR_BUF_0,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_disp_gen_access,
                                      ARRAY_SIZE(imx6_ipu_disp_gen_access),
                                      &s->disp_gen_reg_info, &s->disp_gen,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CM_BASE + IPU_DISP_GEN,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_mem_rst_access,
                                      ARRAY_SIZE(imx6_ipu_mem_rst_access),
                                      &s->mem_rst_reg_info, &s->mem_rst,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CM_BASE + IPU_MEM_RST,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_dmfc_access,
                                      ARRAY_SIZE(imx6_ipu_dmfc_access),
                                      s->dmfc_reg_info, s->dmfc,
                                      &imx6_ipu_register_ops, false,
                                      IPU_DMFC_REG_COUNT * sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DMFC_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_int_ctrl_access,
                                      ARRAY_SIZE(imx6_ipu_int_ctrl_access),
                                      s->int_ctrl_reg_info, s->int_ctrl,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->int_ctrl));
    memory_region_add_subregion_overlap(&s->container, IPU_INT_CTRL_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_int_stat_access,
                                      ARRAY_SIZE(imx6_ipu_int_stat_access),
                                      s->int_stat_reg_info, s->int_stat,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->int_stat));
    memory_region_add_subregion_overlap(&s->container, IPU_INT_STAT_BASE,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_csi1_cpd_access,
                                      ARRAY_SIZE(imx6_ipu_csi1_cpd_access),
                                      s->csi1_cpd_reg_info, s->csi1_cpd,
                                      &imx6_ipu_register_ops, false, 0x18);
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CSI1_CPD_CTRL,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_csi1_grc_access,
                                      ARRAY_SIZE(imx6_ipu_csi1_grc_access),
                                      s->csi1_grc_reg_info, s->csi1_grc,
                                      &imx6_ipu_register_ops, false, 0x08);
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_CSI1_CPD_GRC_1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_csi0_setup_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_csi0_setup_access),
                                      s->csi0_setup_reg_info,
                                      s->csi0_setup,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->csi0_setup) -
                                      sizeof(s->csi0_setup[0]));
    memory_region_add_subregion_overlap(&s->container, IPU_CSI0_SENS_CONF,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_csi0_ccir_code1_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_csi0_ccir_code1_access),
                                      &s->csi0_ccir_code1_reg_info,
                                      &s->csi0_setup[4],
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->csi0_setup[4]));
    memory_region_add_subregion_overlap(&s->container, IPU_CSI0_CCIR_CODE_1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_dc_map_ptr_access,
                                      ARRAY_SIZE(imx6_ipu_dc_map_ptr_access),
                                      s->dc_map_ptr_reg_info, s->dc_map_ptr,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->dc_map_ptr));
    memory_region_add_subregion_overlap(&s->container, IPU_DC_MAP_PTR,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_dc_map_data_access,
                                      ARRAY_SIZE(imx6_ipu_dc_map_data_access),
                                      s->dc_map_data_reg_info, s->dc_map_data,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->dc_map_data));
    memory_region_add_subregion_overlap(&s->container, IPU_DC_MAP_DATA,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_dc_disp_conf1_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_dc_disp_conf1_access),
                                      s->dc_disp_conf1_reg_info,
                                      s->dc_disp_conf1,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->dc_disp_conf1));
    memory_region_add_subregion_overlap(&s->container, IPU_DC_DISP_CONF1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_ugde0_access,
                                      ARRAY_SIZE(imx6_ipu_ugde0_access),
                                      &s->ugde0_reg_info, &s->ugde0,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->ugde0));
    memory_region_add_subregion_overlap(&s->container, IPU_DC_UGDE0_0,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_ugde1_access,
                                      ARRAY_SIZE(imx6_ipu_ugde1_access),
                                      &s->ugde1_reg_info, &s->ugde1,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->ugde1));
    memory_region_add_subregion_overlap(&s->container, IPU_DC_UGDE1_0,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_dc_disp_conf2_0_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_dc_disp_conf2_0_access),
                                      &s->dc_disp_conf2_0_reg_info,
                                      &s->dc_disp_conf2_0,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container,
                                        IPU_DC_DISP_CONF2_0,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_clkgen0_access,
                                      ARRAY_SIZE(imx6_ipu_di0_clkgen0_access),
                                      &s->di0_clkgen0_reg_info,
                                      &s->di0_clkgen0,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_BS_CLKGEN0,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_clkgen1_access,
                                      ARRAY_SIZE(imx6_ipu_di0_clkgen1_access),
                                      &s->di0_clkgen1_reg_info,
                                      &s->di0_clkgen1,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_BS_CLKGEN1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_general_access,
                                      ARRAY_SIZE(imx6_ipu_di0_general_access),
                                      &s->di0_general_reg_info,
                                      &s->di0_general,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_GENERAL,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj), imx6_ipu_di0_pol_access,
                                      ARRAY_SIZE(imx6_ipu_di0_pol_access),
                                      &s->di0_pol_reg_info, &s->di0_pol,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_POL,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_sync_as_gen_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_sync_as_gen_access),
                                      &s->di0_sync_as_gen_reg_info,
                                      &s->di0_sync_as_gen,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SYNC_AS_GEN,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_dw_gen0_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_dw_gen0_access),
                                      &s->di0_dw_gen0_reg_info,
                                      &s->di0_dw_gen0,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_DW_GEN0,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_dw_gen1_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_dw_gen1_access),
                                      &s->di0_dw_gen1_reg_info,
                                      &s->di0_dw_gen1,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_DW_GEN1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_dw_set3_0_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_dw_set3_0_access),
                                      &s->di0_dw_set3_0_reg_info,
                                      &s->di0_dw_set3_0,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_DW_SET3_0,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_sw_gen0_1_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_sw_gen0_1_access),
                                      &s->di0_sw_gen0_1_reg_info,
                                      &s->di0_sw_gen0_1,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SW_GEN0_1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_sw_gen0_2_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_sw_gen0_2_access),
                                      &s->di0_sw_gen0_2_reg_info,
                                      &s->di0_sw_gen0_2,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SW_GEN0_2,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_sw_gen1_1_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_sw_gen1_1_access),
                                      &s->di0_sw_gen1_1_reg_info,
                                      &s->di0_sw_gen1_1,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SW_GEN1_1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_sw_gen1_2_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_sw_gen1_2_access),
                                      &s->di0_sw_gen1_2_reg_info,
                                      &s->di0_sw_gen1_2,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SW_GEN1_2,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_sw_gen0_3_9_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_sw_gen0_3_9_access),
                                      s->di0_sw_gen0_3_9_reg_info,
                                      s->di0_sw_gen0_3_9,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->di0_sw_gen0_3_9));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SW_GEN0_3,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_sw_gen1_3_9_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_sw_gen1_3_9_access),
                                      s->di0_sw_gen1_3_9_reg_info,
                                      s->di0_sw_gen1_3_9,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(s->di0_sw_gen1_3_9));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SW_GEN1_3,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_stp_rep1_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_stp_rep1_access),
                                      &s->di0_stp_rep1_reg_info,
                                      &s->di0_stp_rep1,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_STP_REP1,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_stp_rep2_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_stp_rep2_access),
                                      &s->di0_stp_rep2_reg_info,
                                      &s->di0_stp_rep2,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_STP_REP2,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_stp_rep3_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_stp_rep3_access),
                                      &s->di0_stp_rep3_reg_info,
                                      &s->di0_stp_rep3,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_STP_REP3,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_stp_rep4_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_stp_rep4_access),
                                      &s->di0_stp_rep4_reg_info,
                                      &s->di0_stp_rep4,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_STP_REP4,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_stp_rep9_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_stp_rep9_access),
                                      &s->di0_stp_rep9_reg_info,
                                      &s->di0_stp_rep9,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_STP_REP9,
                                        &reg_array->mem, 1);
    reg_array = register_init_block32(DEVICE(obj),
                                      imx6_ipu_di0_scr_conf_access,
                                      ARRAY_SIZE(
                                          imx6_ipu_di0_scr_conf_access),
                                      &s->di0_scr_conf_reg_info,
                                      &s->di0_scr_conf,
                                      &imx6_ipu_register_ops, false,
                                      sizeof(uint32_t));
    memory_region_add_subregion_overlap(&s->container, IPU_DI0_SCR_CONF,
                                        &reg_array->mem, 1);
    sysbus_init_mmio(sbd, &s->container);
    sysbus_init_irq(sbd, &s->sync_irq);
    sysbus_init_irq(sbd, &s->error_irq);
}

static void imx6_ipu_finalize(Object *obj)
{
    IMX6IPUState *s = IMX6_IPU(obj);

    g_free(s->unimp_reads);
    g_free(s->unimp_writes);
}

static const VMStateDescription vmstate_imx6_ipu = {
    .name = TYPE_IMX6_IPU,
    .version_id = 32,
    .minimum_version_id = 1,
    .pre_save = imx6_ipu_pre_save,
    .post_load = imx6_ipu_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(conf, IMX6IPUState),
        VMSTATE_CLOCK_V(di0_clk, IMX6IPUState, 2),
        VMSTATE_UINT32_V(disp_gen, IMX6IPUState, 3),
        VMSTATE_UINT32_V(mem_rst, IMX6IPUState, 4),
        VMSTATE_UINT32_ARRAY_V(dc_map_ptr, IMX6IPUState,
                               IPU_DC_MAP_PTR_COUNT, 5),
        VMSTATE_UINT32_ARRAY_V(dc_map_data, IMX6IPUState,
                               IPU_DC_MAP_DATA_COUNT, 5),
        VMSTATE_UINT32_V(ugde0, IMX6IPUState, 6),
        VMSTATE_UINT32_V(ugde1, IMX6IPUState, 6),
        VMSTATE_UINT32_V(dc_disp_conf2_0, IMX6IPUState, 19),
        VMSTATE_UINT32_ARRAY_V(dc_disp_conf1, IMX6IPUState,
                               IPU_DC_DISP_CONF1_COUNT, 20),
        VMSTATE_UINT32_V(di0_dw_gen1, IMX6IPUState, 21),
        VMSTATE_UINT32_ARRAY_V(cpmem, IMX6IPUState,
                               IPU_CPMEM_WORD_COUNT, 22),
        VMSTATE_UINT32_ARRAY_V(dmfc, IMX6IPUState,
                               IPU_DMFC_REG_COUNT, 23),
        VMSTATE_UINT32_ARRAY_V(int_ctrl, IMX6IPUState,
                               IPU_INT_CTRL_COUNT, 25),
        VMSTATE_UINT32_ARRAY_V(int_stat, IMX6IPUState,
                               IPU_INT_STAT_COUNT, 31),
        VMSTATE_UINT64_V(nfack_remaining_ns, IMX6IPUState, 31),
        VMSTATE_UINT32_ARRAY_V(idmac_cha_en, IMX6IPUState, 2, 26),
        VMSTATE_UINT32_ARRAY_V(idmac_sub_addr, IMX6IPUState,
                               IPU_IDMAC_SUB_ADDR_COUNT, 28),
        VMSTATE_UINT32_V(gpr, IMX6IPUState, 26),
        VMSTATE_UINT32_ARRAY_V(channel_ready, IMX6IPUState, 4, 26),
        VMSTATE_UINT32_ARRAY_V(channel_ready2, IMX6IPUState, 2, 27),
        VMSTATE_UINT32_ARRAY_V(db_mode, IMX6IPUState, 2, 27),
        VMSTATE_UINT32_ARRAY_V(trb_mode, IMX6IPUState, 2, 27),
        VMSTATE_UINT32_ARRAY_V(triple_current, IMX6IPUState,
                               IPU_TRIPLE_CUR_BUF_COUNT, 27),
        VMSTATE_UINT32_ARRAY_V(current_buffer, IMX6IPUState, 2, 32),
        VMSTATE_UINT32_ARRAY_V(csi1_cpd, IMX6IPUState,
                               IPU_CSI1_CPD_REG_COUNT, 24),
        VMSTATE_UINT32_ARRAY_V(csi1_grc, IMX6IPUState,
                               IPU_CSI1_CPD_GRC_COUNT, 24),
        VMSTATE_UINT32_ARRAY_V(csi0_setup, IMX6IPUState,
                               IPU_CSI0_SETUP_COUNT, 29),
        VMSTATE_UINT32_V(di0_clkgen0, IMX6IPUState, 7),
        VMSTATE_UINT32_V(di0_clkgen1, IMX6IPUState, 7),
        VMSTATE_UINT32_V(di0_general, IMX6IPUState, 8),
        VMSTATE_UINT32_V(di0_pol, IMX6IPUState, 9),
        VMSTATE_UINT32_V(di0_sync_as_gen, IMX6IPUState, 10),
        VMSTATE_UINT32_V(di0_dw_gen0, IMX6IPUState, 11),
        VMSTATE_UINT32_V(di0_sw_gen0_1, IMX6IPUState, 12),
        VMSTATE_UINT32_V(di0_sw_gen1_1, IMX6IPUState, 12),
        VMSTATE_UINT32_V(di0_sw_gen0_2, IMX6IPUState, 17),
        VMSTATE_UINT32_V(di0_sw_gen1_2, IMX6IPUState, 17),
        VMSTATE_UINT32_ARRAY_V(di0_sw_gen0_3_9, IMX6IPUState,
                               IPU_DI0_SW_GEN3_9_COUNT, 30),
        VMSTATE_UINT32_ARRAY_V(di0_sw_gen1_3_9, IMX6IPUState,
                               IPU_DI0_SW_GEN3_9_COUNT, 30),
        VMSTATE_UINT32_V(di0_dw_set3_0, IMX6IPUState, 18),
        VMSTATE_UINT32_V(di0_stp_rep1, IMX6IPUState, 13),
        VMSTATE_UINT32_V(di0_stp_rep2, IMX6IPUState, 14),
        VMSTATE_UINT32_V(di0_stp_rep3, IMX6IPUState, 14),
        VMSTATE_UINT32_V(di0_stp_rep4, IMX6IPUState, 15),
        VMSTATE_UINT32_V(di0_stp_rep9, IMX6IPUState, 15),
        VMSTATE_UINT32_V(di0_scr_conf, IMX6IPUState, 16),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_ipu_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = imx6_ipu_realize;
    dc->unrealize = imx6_ipu_unrealize;
    device_class_set_legacy_reset(dc, imx6_ipu_reset);
    dc->vmsd = &vmstate_imx6_ipu;
    dc->desc = "i.MX6 IPUv3H (partial)";
}

static const TypeInfo imx6_ipu_type_info = {
    .name = TYPE_IMX6_IPU,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6IPUState),
    .instance_init = imx6_ipu_init,
    .instance_finalize = imx6_ipu_finalize,
    .class_init = imx6_ipu_class_init,
};

static void imx6_ipu_register_types(void)
{
    type_register_static(&imx6_ipu_type_info);
}

type_init(imx6_ipu_register_types)
