/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/core/clock.h"
#include "libqtest.h"
#include "libqos/i2c.h"
#include "hw/i2c/imx_i2c.h"
#include "hw/display/imx6_gpu.h"
#include "qemu/bcd.h"
#include "qemu/units.h"
#include "qobject/qdict.h"
#include "qobject/qlist.h"
#include <glib/gstdio.h>
#include <unistd.h>

#define RAM_BASE 0x10000000
#define RAM_SIZE (512 * 1024 * 1024ULL)
#define FEC_BASE 0x02188000
#define FEC_MMFR (FEC_BASE + 0x40)
#define USDHC1_BASE 0x02190000
#define USDHC2_BASE 0x02194000
#define USDHC3_BASE 0x02198000
#define USDHC4_BASE 0x0219c000
#define SDHC_SYSAD 0x00
#define SDHC_HOSTCTL 0x28
#define I2C2_BASE 0x021a4000
#define I2C3_BASE 0x021a8000
#define GPU2D_FE_CONTROL (IMX6_GPU_2D_BASE + 0x658)
#define GPU2D_FE_COMMAND_ADDRESS (IMX6_GPU_2D_BASE + 0x654)
#define GPU2D_FE_DMA_ADDRESS (IMX6_GPU_2D_BASE + 0x664)
#define GPU2D_IDLE (IMX6_GPU_2D_BASE + 0x004)
#define GPU2D_IRQ_ACKNOWLEDGE (IMX6_GPU_2D_BASE + 0x010)
#define GPU2D_IRQ_ENABLE (IMX6_GPU_2D_BASE + 0x014)
#define GPU2D_DE_DEST_ADDRESS (IMX6_GPU_2D_BASE + 0x1228)
#define GPU2D_DE_SRC_ADDRESS (IMX6_GPU_2D_BASE + 0x1200)
#define GPU2D_DE_SRC_STRIDE (IMX6_GPU_2D_BASE + 0x1204)
#define GPU2D_DE_SRC_CONFIG (IMX6_GPU_2D_BASE + 0x120c)
#define GPU2D_DE_SRC_ORIGIN (IMX6_GPU_2D_BASE + 0x1210)
#define GPU2D_DE_SRC_COLOR_BG (IMX6_GPU_2D_BASE + 0x1218)
#define GPU2D_DE_PE_TRANSPARENCY (IMX6_GPU_2D_BASE + 0x12d4)
#define GPU2D_DE_SRC_COLOR_KEY_HIGH (IMX6_GPU_2D_BASE + 0x12dc)
#define GPU2D_DE_DEST_COLOR_KEY (IMX6_GPU_2D_BASE + 0x12c4)
#define GPU2D_DE_DEST_COLOR_KEY_HIGH (IMX6_GPU_2D_BASE + 0x12e0)
#define GPU2D_DE_DEST_STRIDE (IMX6_GPU_2D_BASE + 0x122c)
#define GPU2D_DE_DEST_CONFIG (IMX6_GPU_2D_BASE + 0x1234)
#define GPU2D_DE_PATTERN_CONFIG (IMX6_GPU_2D_BASE + 0x123c)
#define GPU2D_DE_PATTERN_FG_COLOR (IMX6_GPU_2D_BASE + 0x1254)
#define GPU2D_DE_ROP (IMX6_GPU_2D_BASE + 0x125c)
#define GPU2D_DE_CLIP_TOP_LEFT (IMX6_GPU_2D_BASE + 0x1260)
#define GPU2D_DE_CLIP_BOTTOM_RIGHT (IMX6_GPU_2D_BASE + 0x1264)
#define GPU2D_DE_CLEAR_BYTE_MASK (IMX6_GPU_2D_BASE + 0x1268)
#define GPU2D_DE_CLEAR_PIXEL_LOW (IMX6_GPU_2D_BASE + 0x1270)
#define GPU2D_DE_CLEAR_PIXEL_HIGH (IMX6_GPU_2D_BASE + 0x1274)
#define GPU2D_BIT_BLT_COMMAND 2
#define GPU2D_LINE_COMMAND 1
#define GPU2D_DRAW2D_COMMAND_SIZE 112
#define GPU2D_DRAW2D_BLIT_COMMAND_SIZE 160
#define GPU2D_DRAW2D_KEY_COMMAND_SIZE 192
#define GPU2D_DRAW2D_LINE_COMMAND_SIZE 144
#define GPU3D_FE_CONTROL (IMX6_GPU_3D_BASE + 0x658)
#define GPU3D_FE_COMMAND_ADDRESS (IMX6_GPU_3D_BASE + 0x654)
#define GPU3D_FE_DMA_ADDRESS (IMX6_GPU_3D_BASE + 0x664)
#define GPU3D_IDLE (IMX6_GPU_3D_BASE + 0x004)
#define GPU3D_IRQ_ACKNOWLEDGE (IMX6_GPU_3D_BASE + 0x010)
#define GPU3D_IRQ_ENABLE (IMX6_GPU_3D_BASE + 0x014)
#define GPU3D_CHIP_MINOR_FEATURES1 (IMX6_GPU_3D_BASE + 0x074)
#define GPU3D_MMU_SAFE_ADDRESS (IMX6_GPU_3D_BASE + 0x180)
#define GPU3D_MMU_CONFIGURATION (IMX6_GPU_3D_BASE + 0x184)
#define GPU3D_MMU_FLUSH (IMX6_GPU_3D_BASE + 0x3810)
#define GPU3D_PIPE_SELECT (IMX6_GPU_3D_BASE + 0x3800)
#define GPU3D_FLUSH_CACHE (IMX6_GPU_3D_BASE + 0x380c)
#define GPU3D_MMU_V0_FE_PAGE_TABLE (IMX6_GPU_3D_BASE + 0x400)
#define GPU3D_SEMAPHORE_TOKEN (IMX6_GPU_3D_BASE + 0x3808)
#define ADV7280_ADDR 0x21
#define PCF8563_ADDR 0x51
#define AT24C01_ADDR 0x52
#define SGTL5000_ADDR 0x0a
#define ST1633I_ADDR 0x55
#define SGTL5000_CHIP_ID 0x0000
#define SGTL5000_CHIP_DIG_POWER 0x0002
#define SGTL5000_CHIP_CLK_CTRL 0x0004
#define SGTL5000_CHIP_I2S_CTRL 0x0006
#define SGTL5000_CHIP_SSS_CTRL 0x000a
#define SGTL5000_CHIP_LINREG_CTRL 0x0026
#define SGTL5000_CHIP_LINE_OUT_CTRL 0x002c
#define SGTL5000_CHIP_LINE_OUT_VOL 0x002e
#define SGTL5000_CHIP_ADCDAC_CTRL 0x000e
#define SGTL5000_CHIP_DAC_VOL 0x0010
#define SGTL5000_CHIP_PAD_STRENGTH 0x0014
#define SGTL5000_CHIP_ANA_ADC_CTRL 0x0020
#define SGTL5000_CHIP_ANA_HP_CTRL 0x0022
#define SGTL5000_CHIP_ANA_CTRL 0x0024
#define SGTL5000_CHIP_REF_CTRL 0x0028
#define SGTL5000_CHIP_MIC_CTRL 0x002a
#define SGTL5000_CHIP_ANA_POWER 0x0030
#define SGTL5000_CHIP_PLL_CTRL 0x0032
#define SGTL5000_CHIP_CLK_TOP_CTRL 0x0034
#define SGTL5000_CHIP_ANA_STATUS 0x0036
#define SGTL5000_CHIP_SHORT_CTRL 0x003c
#define SGTL5000_DAP_CTRL 0x0100
#define SGTL5000_DAP_PEQ 0x0102
#define SGTL5000_DAP_BASS_ENHANCE 0x0104
#define SGTL5000_DAP_BASS_ENH_CTRL 0x0106
#define SGTL5000_DAP_AUDIO_EQ 0x0108
#define SGTL5000_DAP_SURROUND 0x010a
#define SGTL5000_DAP_EQ_BAND0 0x0116
#define SGTL5000_DAP_EQ_BAND1 0x0118
#define SGTL5000_DAP_EQ_BAND2 0x011a
#define SGTL5000_DAP_EQ_BAND3 0x011c
#define SGTL5000_DAP_EQ_BAND4 0x011e
#define SGTL5000_DAP_MAIN_CHAN 0x0120
#define SGTL5000_DAP_MIX_CHAN 0x0122
#define SGTL5000_DAP_AVC_CTRL 0x0124
#define SGTL5000_DAP_AVC_THRESHOLD 0x0126
#define SGTL5000_DAP_AVC_ATTACK 0x0128
#define SGTL5000_DAP_AVC_DECAY 0x012a
#define SGTL5000_MAX_REG_OFFSET 0x013a
#define GPIO5_BASE 0x020ac000
#define GPIO4_BASE 0x020a8000
#define GPIO3_BASE 0x020a4000
#define GPIO1_BASE 0x0209c000
#define GPIO_DATA 0x00
#define GPIO_DIRECTION 0x04
#define GPIO_PAD_STATUS 0x08
#define GPIO_INTERRUPT_MASK 0x14
#define GPIO_INTERRUPT_STATUS 0x18
#define GPIO_LED_RED (1U << 23)
#define GPIO_LED_BLUE (1U << 24)
#define GPIO_FLOORCALL (1U << 6)
#define GPIO_ALARMINPUT (1U << 3)
#define GPIO_TOUCH_INT (1U << 7)
#define GPIO_TOUCH_RESET (1U << 14)
#define GPIO_ADV7280_PWRDWN (1U << 19)
#define GPIO_ADV7280_RESET_N (1U << 11)
#define GPIO_ADV7280_INTRQ (1U << 4)
#define GPIO_ADV7280_VST (1U << 15)
#define GPIO1_LOW_IRQ 66
#define PCF8563_QOM_PATH "/machine/soc/i2c2/i2c-bus.1/child[1]"
#define ST1633I_QOM_PATH "/machine/soc/i2c3/i2c-bus.2/child[0]"
#define ADV7280_QOM_PATH "/machine/soc/i2c2/i2c-bus.1/child[3]"
#define ST1633I_STATUS 0x01
#define ST1633I_DEVICE_CONTROL 0x02
#define ST1633I_RESOLUTION 0x04
#define ST1633I_FW_REVISION 0x0c
#define ST1633I_FINGERS 0x10
#define ST1633I_KEYS 0x11
#define ST1633I_MAX_TOUCHES 0x3f
#define ST1633I_SENSING_MODE 0xf0
#define ST1633I_CHIP_ID 0xf4
#define ANATOP_BASE 0x020c8000
#define CCM_BASE 0x020c4000
#define CCM_CCGR1 (CCM_BASE + 0x6c)
#define CCM_CBCDR (CCM_BASE + 0x14)
#define CCM_CBCMR (CCM_BASE + 0x18)
#define CCM_CSCMR1 (CCM_BASE + 0x1c)
#define CCM_CSCMR2 (CCM_BASE + 0x20)
#define CCM_CS1CDR (CCM_BASE + 0x28)
#define CCM_CS2CDR (CCM_BASE + 0x2c)
#define CCM_CHSCCDR (CCM_BASE + 0x34)
#define CCM_CCGR3 (CCM_BASE + 0x74)
#define CCM_CCGR4 (CCM_BASE + 0x78)
#define CCM_CCGR5 (CCM_BASE + 0x7c)
#define SRC_BASE 0x020d8000
#define SRC_SCR_ADDR SRC_BASE
#define ANATOP_PLL2_CTRL_ADDR (ANATOP_BASE + 0x30)
#define ANATOP_PLL3_CTRL (ANATOP_BASE + 0x10)
#define ANATOP_PLL7_CTRL (ANATOP_BASE + 0x20)
#define ANATOP_PLL4_AUDIO (ANATOP_BASE + 0x70)
#define ANATOP_PLL4_AUDIO_NUM (ANATOP_BASE + 0x80)
#define ANATOP_PLL4_AUDIO_DENOM (ANATOP_BASE + 0x90)
#define ANATOP_PFD_480 (ANATOP_BASE + 0xf0)
#define ANATOP_PLL_USB1 (ANATOP_BASE + 0x10)
#define ANATOP_MISC2 (ANATOP_BASE + 0x170)
#define ANATOP_PFD_528 (ANATOP_BASE + 0x100)
#define ANATOP_PFD1_FRAC_SHIFT 8
#define ANATOP_PFD1_FRAC_MASK (0x3fU << ANATOP_PFD1_FRAC_SHIFT)
#define ANATOP_PFD1_GATE (1U << 15)
#define ANATOP_PFD_528_SET (ANATOP_BASE + 0x104)
#define ANATOP_PFD_528_CLR (ANATOP_BASE + 0x108)
#define ANATOP_PFD_528_TOG (ANATOP_BASE + 0x10c)
#define IPU1_DI0_CCM_CLOCK_QOM_PATH "/machine/soc/ccm/ipu1-di0"
#define IPU1_DI0_IPU_CLOCK_QOM_PATH "/machine/soc/ipu1/di0"
#define LDB_DI0_SERIAL_CLOCK_QOM_PATH "/machine/soc/ccm/ldb-di0-serial"
#define GPU2D_CCM_CLOCK_QOM_PATH "/machine/soc/ccm/gpu2d-core"
#define GPU3D_CCM_CLOCK_QOM_PATH "/machine/soc/ccm/gpu3d-core"
#define GPU3D_INPUT_CLOCK_QOM_PATH "/machine/gpu/gc880-core"
#define SSI1_CCM_CLOCK_QOM_PATH "/machine/soc/ccm/ssi1"
#define SSI1_INPUT_CLOCK_QOM_PATH "/machine/soc/ssi1/ssi1"
#define IPU1_BASE 0x02400000
#define IPU1_IDMAC_CHA_EN1 (IPU1_BASE + 0x00208004)
#define IPU1_IDMAC_CHA_EN2 (IPU1_BASE + 0x00208008)
#define IPU1_IDMAC_SUB_ADDR(n) \
    (IPU1_BASE + 0x0020802c + ((n) * 4))
#define IPU1_GPR (IPU1_BASE + 0x002000e4)
#define IPU1_CH_DB_MODE0 (IPU1_BASE + 0x00200150)
#define IPU1_CH_DB_MODE1 (IPU1_BASE + 0x00200154)
#define IPU1_CH_TRB_MODE0 (IPU1_BASE + 0x00200178)
#define IPU1_CH_TRB_MODE1 (IPU1_BASE + 0x0020017c)
#define IPU1_TRIPLE_CUR_BUF0 (IPU1_BASE + 0x00200258)
#define IPU1_TRIPLE_CUR_BUF1 (IPU1_BASE + 0x0020025c)
#define IPU1_TRIPLE_CUR_BUF2 (IPU1_BASE + 0x00200260)
#define IPU1_TRIPLE_CUR_BUF3 (IPU1_BASE + 0x00200264)
#define IPU1_CHA_BUF0_RDY0 (IPU1_BASE + 0x00200268)
#define IPU1_CHA_BUF0_RDY1 (IPU1_BASE + 0x0020026c)
#define IPU1_CHA_BUF1_RDY0 (IPU1_BASE + 0x00200270)
#define IPU1_CHA_BUF1_RDY1 (IPU1_BASE + 0x00200274)
#define IPU1_CHA_BUF2_RDY0 (IPU1_BASE + 0x00200288)
#define IPU1_CHA_BUF2_RDY1 (IPU1_BASE + 0x0020028c)
#define IPU1_CUR_BUF_0 (IPU1_BASE + 0x0020023c)
#define IPU1_CUR_BUF_1 (IPU1_BASE + 0x00200240)
#define IPU1_INT_CTRL_BASE (IPU1_BASE + 0x0020003c)
#define IPU1_INT_CTRL(n) (IPU1_INT_CTRL_BASE + ((n) - 1) * 4)
#define IPU1_INT_STAT_BASE (IPU1_BASE + 0x00200200)
#define IPU1_INT_STAT(n) (IPU1_INT_STAT_BASE + ((n) - 1) * 4)
#define IPU1_NFACK23 (1U << 23)
#define IPU1_EOF23 (1U << 23)
#define IPU1_FRAME_PERIOD_NS 22727273LL
#define IPU1_SYNC_GIC_INPUT 6
#define IPU1_CPMEM_BASE (IPU1_BASE + 0x00300000)
#define IPU1_CPMEM_ROW_STRIDE 0x20
#define IPU1_CPMEM_LAST_WORD \
    (IPU1_CPMEM_BASE + 159 * IPU1_CPMEM_ROW_STRIDE + 16)
#define IPU1_CONF (IPU1_BASE + 0x00200000)
#define IPU1_CONF_MASK 0xfe401fef
#define IPU1_DMFC_BASE (IPU1_BASE + 0x00260000)
#define IPU1_DMFC_WR_CHAN (IPU1_DMFC_BASE + 0x04)
#define IPU1_DMFC_WR_CHAN_DEF (IPU1_DMFC_BASE + 0x08)
#define IPU1_DMFC_DP_CHAN (IPU1_DMFC_BASE + 0x0c)
#define IPU1_DMFC_DP_CHAN_DEF (IPU1_DMFC_BASE + 0x10)
#define IPU1_DMFC_GENERAL1 (IPU1_DMFC_BASE + 0x14)
#define IPU1_DMFC_GENERAL2 (IPU1_DMFC_BASE + 0x18)
#define IPU1_DMFC_IC_CTRL (IPU1_DMFC_BASE + 0x1c)
#define IPU1_CSI1_BASE (IPU1_BASE + 0x00238000)
#define IPU1_CSI1_CPD_CTRL (IPU1_CSI1_BASE + 0x28)
#define IPU1_CSI1_CPD_RC0 (IPU1_CSI1_BASE + 0x2c)
#define IPU1_CSI1_CPD_RC1 (IPU1_CSI1_BASE + 0x30)
#define IPU1_CSI1_CPD_RC2 (IPU1_CSI1_BASE + 0x34)
#define IPU1_CSI1_CPD_RC3 (IPU1_CSI1_BASE + 0x38)
#define IPU1_CSI1_CPD_RC4 (IPU1_CSI1_BASE + 0x3c)
#define IPU1_CSI1_CPD_GRC1 (IPU1_CSI1_BASE + 0x60)
#define IPU1_CSI1_CPD_GRC2 (IPU1_CSI1_BASE + 0x64)
#define IPU1_CSI0_SENS_CONF (IPU1_BASE + 0x00230000)
#define IPU1_CSI0_SENS_FRM_SIZE (IPU1_BASE + 0x00230004)
#define IPU1_CSI0_ACT_FRM_SIZE (IPU1_BASE + 0x00230008)
#define IPU1_CSI0_OUT_FRM_CTRL (IPU1_BASE + 0x0023000c)
#define IPU1_CSI0_CCIR_CODE_1 (IPU1_BASE + 0x00230014)
#define IPU1_DISP_GEN (IPU1_BASE + 0x00200000 + 0x000000c4)
#define IPU1_DISP_GEN_MASK 0x03ff007f
#define IPU1_DISP_GEN_PIPE_CLR BIT(6)
#define IPU1_DISP_GEN_RESET 0x00400000
#define IPU1_MEM_RST (IPU1_BASE + 0x00200000 + 0x000000dc)
#define IPU1_MEM_RST_START BIT(31)
#define IPU1_MEM_RST_ENABLE_MASK 0x007fffff
#define IPU1_DC_MAP_PTR (IPU1_BASE + 0x00258108)
#define IPU1_DC_MAP_DATA (IPU1_BASE + 0x00258144)
#define IPU1_DC_MAP_PTR_MASK 0x7fff7fff
#define IPU1_DC_MAP_DATA_MASK 0x1fff1fff
#define IPU1_DC_UGDE0_0 (IPU1_BASE + 0x00258174)
#define IPU1_DC_UGDE1_0 (IPU1_BASE + 0x00258184)
#define IPU1_DC_UGDE_RW_MASK 0x1effff7f
#define IPU1_DC_DISP_CONF1_0 (IPU1_BASE + 0x002580d8)
#define IPU1_DC_DISP_CONF1_COUNT 4
#define IPU1_DC_DISP_CONF1_RW_MASK 0x000000ff
#define IPU1_DC_DISP_CONF1_RESET 0x00000042
#define IPU1_DC_DISP_CONF2_0 (IPU1_BASE + 0x002580e8)
#define IPU1_DC_DISP_CONF2_0_RW_MASK 0x1fffffff
#define IPU1_DI0_BS_CLKGEN0 (IPU1_BASE + 0x00240004)
#define IPU1_DI0_BS_CLKGEN0_MASK 0x01ff0fff
#define IPU1_DI0_BS_CLKGEN1 (IPU1_BASE + 0x00240008)
#define IPU1_DI0_BS_CLKGEN1_MASK 0x01ff01ff
#define IPU1_DI0_GENERAL (IPU1_BASE + 0x00240000)
#define IPU1_DI0_GENERAL_MASK 0xfffeffff
#define IPU1_DI0_GENERAL_RESET 0x00200000
#define IPU1_DI0_POL (IPU1_BASE + 0x00240164)
#define IPU1_DI0_POL_MASK 0x07ffffff
#define IPU1_DI0_SYNC_AS_GEN (IPU1_BASE + 0x00240054)
#define IPU1_DI0_SYNC_AS_GEN_MASK 0x1000efff
#define IPU1_DI0_DW_GEN0 (IPU1_BASE + 0x00240058)
#define IPU1_DI0_DW_GEN1 (IPU1_BASE + 0x0024005c)
#define IPU1_DI0_DW_SET3_0 (IPU1_BASE + 0x00240118)
#define IPU1_DI0_DW_SET3_0_RW_MASK 0x01ff01ff
#define IPU1_DI0_SW_GEN0_1 (IPU1_BASE + 0x0024000c)
#define IPU1_DI0_SW_GEN0_2 (IPU1_BASE + 0x00240010)
#define IPU1_DI0_SW_GEN1_1 (IPU1_BASE + 0x00240030)
#define IPU1_DI0_SW_GEN1_2 (IPU1_BASE + 0x00240034)
#define IPU1_DI0_SW_GEN0_3 (IPU1_BASE + 0x00240014)
#define IPU1_DI0_SW_GEN1_3 (IPU1_BASE + 0x00240038)
#define IPU1_DI0_SW_GEN3_9_COUNT 7
#define IPU1_DI0_SW_GEN_RW_MASK 0x7fff7fff
#define IPU1_DI0_STP_REP1 (IPU1_BASE + 0x00240148)
#define IPU1_DI0_STP_REP1_RW_MASK 0x0fff0fff
#define IPU1_DI0_STP_REP2 (IPU1_BASE + 0x0024014c)
#define IPU1_DI0_STP_REP3 (IPU1_BASE + 0x00240150)
#define IPU1_DI0_STP_REP4 (IPU1_BASE + 0x00240154)
#define IPU1_DI0_STP_REP9 (IPU1_BASE + 0x00240158)
#define IPU1_DI0_SCR_CONF (IPU1_BASE + 0x00240170)
#define IPU1_DI0_SCR_CONF_RW_MASK 0x00000fff
#define IPU1_DI0_STP_REP_RW_MASK 0x0fff0fff
#define IPU1_DI0_STP_REP9_RW_MASK 0x00000fff
#define IOMUXC_GPR_BASE 0x020e0000
#define IOMUXC_GPR0 (IOMUXC_GPR_BASE + 0x00)
#define IOMUXC_GPR1 (IOMUXC_GPR_BASE + 0x04)
#define IOMUXC_GPR2 (IOMUXC_GPR_BASE + 0x08)
#define IOMUXC_GPR3 (IOMUXC_GPR_BASE + 0x0c)
#define IOMUXC_GPR0_RW_MASK 0xffffc7ff
#define IOMUXC_GPR1_RW_MASK 0x977dffff
#define IOMUXC_GPR1_RO_MASK 0x48000000
#define IOMUXC_GPR1_RESET 0x48400005
#define IOMUXC_GPR2_RW_MASK 0x003707ff
#define IOMUXC_GPR3_RESET 0x01e00000
#define IOMUXC_GPR3_LVDS_MASK 0x000003c0
#define IOMUXC_AUD4_MUX0 (IOMUXC_GPR_BASE + 0x0e4)
#define IOMUXC_AUD4_MUX1 (IOMUXC_GPR_BASE + 0x0e8)
#define IOMUXC_AUD4_MUX2 (IOMUXC_GPR_BASE + 0x0ec)
#define IOMUXC_AUD4_MUX3 (IOMUXC_GPR_BASE + 0x0f0)
#define IOMUXC_AUD4_PAD0 (IOMUXC_GPR_BASE + 0x3f8)
#define IOMUXC_AUD4_PAD1 (IOMUXC_GPR_BASE + 0x3fc)
#define IOMUXC_AUD4_PAD2 (IOMUXC_GPR_BASE + 0x400)
#define IOMUXC_AUD4_PAD3 (IOMUXC_GPR_BASE + 0x404)
#define IOMUXC_AUD4_SELECT_DA (IOMUXC_GPR_BASE + 0x798)
#define IOMUXC_AUD4_SELECT_DB (IOMUXC_GPR_BASE + 0x79c)
#define IOMUXC_AUD4_SELECT_TXCLK (IOMUXC_GPR_BASE + 0x7a8)
#define IOMUXC_AUD4_SELECT_TXFS (IOMUXC_GPR_BASE + 0x7ac)
#define IOMUXC_AUD4_MUX_MASK 0x00000017
#define IOMUXC_AUD4_PAD_MASK 0x0001f8f9
#define IOMUXC_AUD4_MUX_RESET 0x00000005
#define IOMUXC_AUD4_PAD_RESET 0x0001b0b0
#define IOMUXC_I2C3_MUX_GPIO05 (IOMUXC_GPR_BASE + 0x230)
#define IOMUXC_I2C3_MUX_EIM18 (IOMUXC_GPR_BASE + 0x14c)
#define IOMUXC_I2C3_MUX_GPIO00 (IOMUXC_GPR_BASE + 0x20c)
#define IOMUXC_I2C3_PAD_GPIO05 (IOMUXC_GPR_BASE + 0x600)
#define IOMUXC_I2C3_PAD_EIM18 (IOMUXC_GPR_BASE + 0x51c)
#define IOMUXC_I2C3_PAD_GPIO00 (IOMUXC_GPR_BASE + 0x5dc)
#define IOMUXC_I2C3_SELECT_SCL (IOMUXC_GPR_BASE + 0x878)
#define IOMUXC_I2C3_SELECT_SDA (IOMUXC_GPR_BASE + 0x87c)
#define IOMUXC_I2C3_MUX_MASK 0x00000017
#define IOMUXC_I2C3_PAD_MASK 0x0001f8f9
#define IOMUXC_I2C3_SELECT_MASK 0x00000003
#define IOMUXC_I2C3_MUX_RESET 0x00000005
#define IOMUXC_I2C3_PAD_RESET 0x0001b0b0
#define IOMUXC_I2C2_MUX_KEYCOL3 (IOMUXC_GPR_BASE + 0x250)
#define IOMUXC_I2C2_MUX_KEYROW3 (IOMUXC_GPR_BASE + 0x264)
#define IOMUXC_I2C2_PAD_KEYCOL3 (IOMUXC_GPR_BASE + 0x638)
#define IOMUXC_I2C2_PAD_KEYROW3 (IOMUXC_GPR_BASE + 0x64c)
#define IOMUXC_I2C2_SELECT_SCL (IOMUXC_GPR_BASE + 0x870)
#define IOMUXC_I2C2_SELECT_SDA (IOMUXC_GPR_BASE + 0x874)
#define IOMUXC_I2C2_MUX_MASK 0x00000017
#define IOMUXC_I2C2_PAD_MASK 0x0001f8f9
#define IOMUXC_I2C2_SELECT_MASK 0x00000001
#define IOMUXC_I2C2_MUX_RESET 0x00000005
#define IOMUXC_I2C2_PAD_RESET 0x0001b0b0
#define IOMUXC_I2C1_MUX_EIM_D21 (IOMUXC_GPR_BASE + 0x158)
#define IOMUXC_I2C1_MUX_EIM_D28 (IOMUXC_GPR_BASE + 0x174)
#define IOMUXC_I2C1_PAD_EIM_D21 (IOMUXC_GPR_BASE + 0x528)
#define IOMUXC_I2C1_PAD_EIM_D28 (IOMUXC_GPR_BASE + 0x544)
#define IOMUXC_I2C1_SELECT_SCL (IOMUXC_GPR_BASE + 0x868)
#define IOMUXC_I2C1_SELECT_SDA (IOMUXC_GPR_BASE + 0x86c)
#define IOMUXC_I2C1_MUX_MASK 0x00000017
#define IOMUXC_I2C1_PAD_MASK 0x0001f8f9
#define IOMUXC_I2C1_SELECT_MASK 0x00000001
#define IOMUXC_I2C1_MUX_RESET 0x00000005
#define IOMUXC_I2C1_PAD_RESET 0x0001b0b0
#define IOMUXC_USDHC2_MUX_CMD (IOMUXC_GPR_BASE + 0x2f8)
#define IOMUXC_USDHC2_MUX_CLK (IOMUXC_GPR_BASE + 0x2f4)
#define IOMUXC_USDHC2_MUX_DAT0 (IOMUXC_GPR_BASE + 0x2fc)
#define IOMUXC_USDHC2_MUX_DAT1 (IOMUXC_GPR_BASE + 0x300)
#define IOMUXC_USDHC2_MUX_DAT2 (IOMUXC_GPR_BASE + 0x304)
#define IOMUXC_USDHC2_MUX_DAT3 (IOMUXC_GPR_BASE + 0x308)
#define IOMUXC_USDHC2_PAD_CMD (IOMUXC_GPR_BASE + 0x6e0)
#define IOMUXC_USDHC2_PAD_CLK (IOMUXC_GPR_BASE + 0x6dc)
#define IOMUXC_USDHC2_PAD_DAT0 (IOMUXC_GPR_BASE + 0x6e4)
#define IOMUXC_USDHC2_PAD_DAT1 (IOMUXC_GPR_BASE + 0x6e8)
#define IOMUXC_USDHC2_PAD_DAT2 (IOMUXC_GPR_BASE + 0x6ec)
#define IOMUXC_USDHC2_PAD_DAT3 (IOMUXC_GPR_BASE + 0x6f0)
#define IOMUXC_USDHC2_SELECT_CLK (IOMUXC_GPR_BASE + 0x930)
#define IOMUXC_USDHC2_MUX_MASK 0x00000017
#define IOMUXC_USDHC2_PAD_MASK 0x0001f8f9
#define IOMUXC_USDHC2_SELECT_MASK 0x00000001
#define IOMUXC_USDHC2_MUX_RESET 0x00000005
#define IOMUXC_USDHC2_PAD_RESET 0x0001b0b0
#define IOMUXC_USDHC3_MUX_CMD (IOMUXC_GPR_BASE + 0x310)
#define IOMUXC_USDHC3_MUX_CLK (IOMUXC_GPR_BASE + 0x30c)
#define IOMUXC_USDHC3_MUX_DAT0 (IOMUXC_GPR_BASE + 0x314)
#define IOMUXC_USDHC3_MUX_DAT1 (IOMUXC_GPR_BASE + 0x318)
#define IOMUXC_USDHC3_MUX_DAT2 (IOMUXC_GPR_BASE + 0x31c)
#define IOMUXC_USDHC3_MUX_DAT3 (IOMUXC_GPR_BASE + 0x320)
#define IOMUXC_USDHC3_MUX_DAT4 (IOMUXC_GPR_BASE + 0x324)
#define IOMUXC_USDHC3_MUX_DAT5 (IOMUXC_GPR_BASE + 0x328)
#define IOMUXC_USDHC3_MUX_DAT6 (IOMUXC_GPR_BASE + 0x32c)
#define IOMUXC_USDHC3_MUX_DAT7 (IOMUXC_GPR_BASE + 0x330)
#define IOMUXC_USDHC3_PAD_CMD (IOMUXC_GPR_BASE + 0x6f8)
#define IOMUXC_USDHC3_PAD_CLK (IOMUXC_GPR_BASE + 0x6f4)
#define IOMUXC_USDHC3_PAD_DAT0 (IOMUXC_GPR_BASE + 0x6fc)
#define IOMUXC_USDHC3_PAD_DAT1 (IOMUXC_GPR_BASE + 0x700)
#define IOMUXC_USDHC3_PAD_DAT2 (IOMUXC_GPR_BASE + 0x704)
#define IOMUXC_USDHC3_PAD_DAT3 (IOMUXC_GPR_BASE + 0x708)
#define IOMUXC_USDHC3_PAD_DAT4 (IOMUXC_GPR_BASE + 0x70c)
#define IOMUXC_USDHC3_PAD_DAT5 (IOMUXC_GPR_BASE + 0x710)
#define IOMUXC_USDHC3_PAD_DAT6 (IOMUXC_GPR_BASE + 0x714)
#define IOMUXC_USDHC3_PAD_DAT7 (IOMUXC_GPR_BASE + 0x718)
#define IOMUXC_USDHC3_SELECT_CLK (IOMUXC_GPR_BASE + 0x934)
#define IOMUXC_USDHC3_MUX_MASK 0x00000017
#define IOMUXC_USDHC3_PAD_MASK 0x0001f8f9
#define IOMUXC_USDHC3_SELECT_MASK 0x00000001
#define IOMUXC_USDHC3_MUX_RESET 0x00000005
#define IOMUXC_USDHC3_PAD_RESET 0x0001b0b0
#define IOMUXC_USDHC1_MUX_CMD (IOMUXC_GPR_BASE + 0x2e0)
#define IOMUXC_USDHC1_MUX_CLK (IOMUXC_GPR_BASE + 0x2dc)
#define IOMUXC_USDHC1_MUX_DAT0 (IOMUXC_GPR_BASE + 0x2e4)
#define IOMUXC_USDHC1_MUX_DAT1 (IOMUXC_GPR_BASE + 0x2e8)
#define IOMUXC_USDHC1_MUX_DAT2 (IOMUXC_GPR_BASE + 0x2ec)
#define IOMUXC_USDHC1_MUX_DAT3 (IOMUXC_GPR_BASE + 0x2f0)
#define IOMUXC_USDHC1_PAD_CMD (IOMUXC_GPR_BASE + 0x6c8)
#define IOMUXC_USDHC1_PAD_CLK (IOMUXC_GPR_BASE + 0x6c4)
#define IOMUXC_USDHC1_PAD_DAT0 (IOMUXC_GPR_BASE + 0x6cc)
#define IOMUXC_USDHC1_PAD_DAT1 (IOMUXC_GPR_BASE + 0x6d0)
#define IOMUXC_USDHC1_PAD_DAT2 (IOMUXC_GPR_BASE + 0x6d4)
#define IOMUXC_USDHC1_PAD_DAT3 (IOMUXC_GPR_BASE + 0x6d8)
#define IOMUXC_USDHC1_SELECT_CLK (IOMUXC_GPR_BASE + 0x928)
#define IOMUXC_USDHC1_MUX_MASK 0x00000017
#define IOMUXC_USDHC1_PAD_MASK 0x0001f8f9
#define IOMUXC_USDHC1_SELECT_MASK 0x00000001
#define IOMUXC_USDHC1_MUX_RESET 0x00000005
#define IOMUXC_USDHC1_PAD_RESET 0x0001b0b0
#define IOMUXC_ENET_MUX_CRS_DV (IOMUXC_GPR_BASE + 0x1e4)
#define IOMUXC_ENET_MUX_GPIO16 (IOMUXC_GPR_BASE + 0x214)
#define IOMUXC_ENET_MUX_TX_EN (IOMUXC_GPR_BASE + 0x200)
#define IOMUXC_ENET_MUX_RXD1 (IOMUXC_GPR_BASE + 0x1fc)
#define IOMUXC_ENET_MUX_RXD0 (IOMUXC_GPR_BASE + 0x1f8)
#define IOMUXC_ENET_MUX_TXD1 (IOMUXC_GPR_BASE + 0x208)
#define IOMUXC_ENET_MUX_TXD0 (IOMUXC_GPR_BASE + 0x204)
#define IOMUXC_ENET_MUX_MDC (IOMUXC_GPR_BASE + 0x1e8)
#define IOMUXC_ENET_MUX_MDIO (IOMUXC_GPR_BASE + 0x1ec)
#define IOMUXC_ENET_MUX_REF_CLK (IOMUXC_GPR_BASE + 0x1f0)
#define IOMUXC_ENET_MUX_GPIO17 (IOMUXC_GPR_BASE + 0x218)
#define IOMUXC_ENET_PAD_CRS_DV (IOMUXC_GPR_BASE + 0x5b4)
#define IOMUXC_ENET_PAD_GPIO16 (IOMUXC_GPR_BASE + 0x5e4)
#define IOMUXC_ENET_PAD_TX_EN (IOMUXC_GPR_BASE + 0x5d0)
#define IOMUXC_ENET_PAD_RXD1 (IOMUXC_GPR_BASE + 0x5cc)
#define IOMUXC_ENET_PAD_RXD0 (IOMUXC_GPR_BASE + 0x5c8)
#define IOMUXC_ENET_PAD_TXD1 (IOMUXC_GPR_BASE + 0x5d8)
#define IOMUXC_ENET_PAD_TXD0 (IOMUXC_GPR_BASE + 0x5d4)
#define IOMUXC_ENET_PAD_MDC (IOMUXC_GPR_BASE + 0x5b8)
#define IOMUXC_ENET_PAD_MDIO (IOMUXC_GPR_BASE + 0x5bc)
#define IOMUXC_ENET_PAD_REF_CLK (IOMUXC_GPR_BASE + 0x5c0)
#define IOMUXC_ENET_PAD_GPIO17 (IOMUXC_GPR_BASE + 0x5e8)
#define IOMUXC_ENET_SELECT_RX_EN (IOMUXC_GPR_BASE + 0x828)
#define IOMUXC_ENET_SELECT_REF_CLK (IOMUXC_GPR_BASE + 0x80c)
#define IOMUXC_ENET_SELECT_RXD1 (IOMUXC_GPR_BASE + 0x81c)
#define IOMUXC_ENET_SELECT_RXD0 (IOMUXC_GPR_BASE + 0x818)
#define IOMUXC_ENET_SELECT_MDIO (IOMUXC_GPR_BASE + 0x810)
#define IOMUXC_ENET_MUX_MASK 0x00000017
#define IOMUXC_ENET_PAD_MASK 0x0001f8f9
#define IOMUXC_ENET_SELECT_MASK 0x00000001
#define IOMUXC_ENET_MUX_RESET 0x00000005
#define IOMUXC_ENET_PAD_RESET 0x0001b0b0
#define IOMUXC_CSI0_MUX_DAT12 (IOMUXC_GPR_BASE + 0x054)
#define IOMUXC_CSI0_MUX_DAT13 (IOMUXC_GPR_BASE + 0x058)
#define IOMUXC_CSI0_MUX_DAT14 (IOMUXC_GPR_BASE + 0x05c)
#define IOMUXC_CSI0_MUX_DAT15 (IOMUXC_GPR_BASE + 0x060)
#define IOMUXC_CSI0_MUX_DAT16 (IOMUXC_GPR_BASE + 0x064)
#define IOMUXC_CSI0_MUX_DAT17 (IOMUXC_GPR_BASE + 0x068)
#define IOMUXC_CSI0_MUX_DAT18 (IOMUXC_GPR_BASE + 0x06c)
#define IOMUXC_CSI0_MUX_DAT19 (IOMUXC_GPR_BASE + 0x070)
#define IOMUXC_CSI0_MUX_HSYNC (IOMUXC_GPR_BASE + 0x090)
#define IOMUXC_CSI0_MUX_PIXCLK (IOMUXC_GPR_BASE + 0x094)
#define IOMUXC_CSI0_MUX_VSYNC (IOMUXC_GPR_BASE + 0x098)
#define IOMUXC_CSI0_PAD_DAT12 (IOMUXC_GPR_BASE + 0x368)
#define IOMUXC_CSI0_PAD_DAT13 (IOMUXC_GPR_BASE + 0x36c)
#define IOMUXC_CSI0_PAD_DAT14 (IOMUXC_GPR_BASE + 0x370)
#define IOMUXC_CSI0_PAD_DAT15 (IOMUXC_GPR_BASE + 0x374)
#define IOMUXC_CSI0_PAD_DAT16 (IOMUXC_GPR_BASE + 0x378)
#define IOMUXC_CSI0_PAD_DAT17 (IOMUXC_GPR_BASE + 0x37c)
#define IOMUXC_CSI0_PAD_DAT18 (IOMUXC_GPR_BASE + 0x380)
#define IOMUXC_CSI0_PAD_DAT19 (IOMUXC_GPR_BASE + 0x384)
#define IOMUXC_CSI0_PAD_HSYNC (IOMUXC_GPR_BASE + 0x3a4)
#define IOMUXC_CSI0_PAD_PIXCLK (IOMUXC_GPR_BASE + 0x3a8)
#define IOMUXC_CSI0_PAD_VSYNC (IOMUXC_GPR_BASE + 0x3ac)
#define IOMUXC_CSI0_MUX_MASK 0x00000017
#define IOMUXC_CSI0_PAD_MASK 0x0001f8f9
#define IOMUXC_CSI0_MUX_RESET 0x00000005
#define IOMUXC_CSI0_PAD_RESET 0x0001b0b0
#define IOMUXC_CSI0_PAD_MIGRATION_VALUE(i) \
    ((IOMUXC_CSI0_PAD_RESET & ~0x000000f9) | (((i) + 1) << 3))
#define IOMUXC_TOUCH_GPIO_MUX_IRQ (IOMUXC_GPR_BASE + 0x238)
#define IOMUXC_TOUCH_GPIO_MUX_RESET (IOMUXC_GPR_BASE + 0x254)
#define IOMUXC_TOUCH_GPIO_PAD_IRQ (IOMUXC_GPR_BASE + 0x608)
#define IOMUXC_TOUCH_GPIO_PAD_RESET (IOMUXC_GPR_BASE + 0x63c)
#define IOMUXC_TOUCH_GPIO_MUX_MASK 0x00000017
#define IOMUXC_TOUCH_GPIO_PAD_MASK 0x0001f8f9
#define IOMUXC_TOUCH_GPIO_MUX_RESET_VALUE 0x00000005
#define IOMUXC_TOUCH_GPIO_PAD_RESET_VALUE 0x0001b0b0
#define IOMUXC_UART3_MUX_D23 (IOMUXC_GPR_BASE + 0x160)
#define IOMUXC_UART3_MUX_D24 (IOMUXC_GPR_BASE + 0x164)
#define IOMUXC_UART3_MUX_D25 (IOMUXC_GPR_BASE + 0x168)
#define IOMUXC_UART3_PAD_D23 (IOMUXC_GPR_BASE + 0x530)
#define IOMUXC_UART3_PAD_D24 (IOMUXC_GPR_BASE + 0x534)
#define IOMUXC_UART3_PAD_D25 (IOMUXC_GPR_BASE + 0x538)
#define IOMUXC_UART3_RX_SELECT (IOMUXC_GPR_BASE + 0x90c)
#define IOMUXC_UART4_MUX_KEY_COL0 (IOMUXC_GPR_BASE + 0x244)
#define IOMUXC_UART4_MUX_KEY_ROW0 (IOMUXC_GPR_BASE + 0x258)
#define IOMUXC_UART4_PAD_KEY_COL0 (IOMUXC_GPR_BASE + 0x62c)
#define IOMUXC_UART4_PAD_KEY_ROW0 (IOMUXC_GPR_BASE + 0x640)
#define IOMUXC_UART4_RX_SELECT (IOMUXC_GPR_BASE + 0x914)
#define IOMUXC_UART_MUX_MASK 0x00000017
#define IOMUXC_UART_PAD_MASK 0x0001f8f9
#define IOMUXC_UART_RX_SELECT_MASK 0x00000003
#define IOMUXC_UART_MUX_RESET 0x00000005
#define IOMUXC_UART_PAD_RESET 0x0001b0b0
#define IOMUXC_HOG_GPIO2_MUX (IOMUXC_GPR_BASE + 0x224)
#define IOMUXC_HOG_EIM_D19_MUX (IOMUXC_GPR_BASE + 0x150)
#define IOMUXC_HOG_GPIO4_MUX (IOMUXC_GPR_BASE + 0x22c)
#define IOMUXC_HOG_GPIO2_PAD (IOMUXC_GPR_BASE + 0x5f4)
#define IOMUXC_HOG_EIM_D19_PAD (IOMUXC_GPR_BASE + 0x520)
#define IOMUXC_HOG_GPIO4_PAD (IOMUXC_GPR_BASE + 0x5fc)
#define IOMUXC_SD4_DAT1_MUX (IOMUXC_GPR_BASE + 0x344)
#define IOMUXC_SD4_DAT1_PAD_CTL (IOMUXC_GPR_BASE + 0x72c)
#define IOMUXC_SD4_DAT1_PAD_CTL_RW_MASK 0x0001f8f9
#define IOMUXC_SD4_DAT1_PAD_CTL_RESET 0x0001b0b0
#define ANATOP_PLL1_CTRL 0x00
#define ANATOP_PLL2_CTRL 0x30
#define ANATOP_DIGPROG 0x260
#define IMX6DL_REV1_3_DIGPROG 0x00610003
#define ANATOP_PLL_LOCK (1U << 31)
#define ANATOP_PLL3_POWER (1U << 12)
#define ANATOP_USB_PLL_RESET 0x00012000
#define ANATOP_USB_PLL_WRITABLE 0x0001f043
#define ANATOP_PLL_POWERDOWN (1U << 12)
#define ANATOP_PLL2_DIV_SELECT (1U << 0)
#define ANATOP_PLL1_DIV_SELECT 66U
#define GPC_BASE 0x020dc000
#define GPC_CNTR 0x000
#define GPC_IMR1 0x008
#define GPC_IMR2 0x00c
#define GPC_IMR3 0x010
#define GPC_IMR4 0x014
#define GPC_GPU_PGC_CTRL 0x260
#define GPC_GPU_PUPSCR 0x264
#define GPC_GPU_PDNSCR 0x268
#define GPC_GPU_SR 0x26c
#define MMDC0_BASE 0x021b0000
#define MMDC1_BASE 0x021b4000
#define AUDMUX_BASE 0x021d8000
#define AUDMUX_PTCR1 0x00
#define AUDMUX_PDCR1 0x04
#define AUDMUX_PTCR4 0x18
#define AUDMUX_PDCR4 0x1c
#define AUDMUX_PTCR_MASK 0xfffff800
#define AUDMUX_PDCR_MASK 0x0000f3ff
#define ASRC_BASE 0x02034000
#define ASRC_ASRCTR 0x00
#define ASRC_ASRIER 0x04
#define ASRC_ASRPM1 0x40
#define ASRC_ASRPM2 0x44
#define ASRC_ASRPM3 0x48
#define ASRC_ASRPM4 0x4c
#define ASRC_ASRPM5 0x50
#define ASRC_ASRTFR1 0x54
#define ASRC_ASR76K 0x98
#define ASRC_ASR56K 0x9c
#define ASRC_TF_BASE_MASK 0x00001fc0
#define SNVS_BASE 0x020cc000
#define IMX7_SNVS_BASE 0x30370000
#define SNVS_LPCR 0x038
#define SNVS_LPSR 0x04c
#define SNVS_LPSRTCMR 0x050
#define SNVS_LPSRTCLR 0x054
#define SNVS_LPTAR 0x058
#define SNVS_LPPGDR 0x064
#define SNVS_LPCR_SRTC_ENV (1U << 0)
#define SNVS_LPCR_LPTA_EN (1U << 1)
#define SNVS_LPCR_LPWUI_EN (1U << 3)
#define SNVS_LPCR_DP_EN (1U << 5)
#define SNVS_LPSR_LPTA (1U << 0)
#define SNVS_RTC_FREQ 32768ULL
#define SNVS_ALARM_IRQ 19
#define SDMA_BASE 0x020ec000
#define SDMA_H_C0PTR 0x000
#define SDMA_H_INTR 0x004
#define SDMA_H_STATSTOP 0x008
#define SDMA_H_START 0x00c
#define SDMA_H_EVTOVR 0x010
#define SDMA_H_DSPOVR 0x014
#define SDMA_H_HOSTOVR 0x018
#define SDMA_H_EVTPEND 0x01c
#define SDMA_H_CONFIG 0x038
#define SDMA_H_EVT_MIRROR 0x060
#define SDMA_H_EVT_MIRROR2 0x064
#define SDMA_CHN0ADDR 0x05c
#define SDMA_CHNPRI_0 0x100
#define SDMA_CHNENBL0 0x200
#define SDMA_H_CONFIG_MASK 0x00001813
#define SDMA_TEST_CCB (RAM_BASE + 0x1000)
#define SDMA_TEST_BD (RAM_BASE + 0x1100)
#define SDMA_TEST_SOURCE (RAM_BASE + 0x1200)
#define SDMA_TEST_DEST (RAM_BASE + 0x1300)
#define SDMA_TEST_READONLY_DEST 0x00000100

static void came_xts7_sdma_channel0_prepare(QTestState *qts,
                                             uint8_t command,
                                             uint8_t status,
                                             uint16_t count,
                                             uint32_t buffer_addr,
                                             uint32_t ext_addr)
{
    qtest_writel(qts, SDMA_TEST_CCB, SDMA_TEST_BD);
    qtest_writel(qts, SDMA_TEST_CCB + 4, SDMA_TEST_BD);
    qtest_writel(qts, SDMA_TEST_BD,
                 ((uint32_t)command << 24) | ((uint32_t)status << 16) |
                 count);
    qtest_writel(qts, SDMA_TEST_BD + 4, buffer_addr);
    qtest_writel(qts, SDMA_TEST_BD + 8, ext_addr);
    qtest_writel(qts, SDMA_BASE + SDMA_H_C0PTR, SDMA_TEST_CCB);
    qtest_writel(qts, SDMA_BASE + SDMA_H_EVTOVR, 1);
    qtest_writel(qts, SDMA_BASE + SDMA_H_DSPOVR, 1);
    qtest_writel(qts, SDMA_BASE + SDMA_CHNPRI_0, 7);
}
#define SSI1_BASE 0x02028000
#define SSI1_QOM_PATH "/machine/soc/ssi1"
#define SSI_STX0 0x00
#define SSI_STX1 0x04
#define SSI_SRX0 0x08
#define SSI_SRX1 0x0c
#define SSI_SCR 0x10
#define SSI_SISR 0x14
#define SSI_SIER 0x18
#define SSI_STCR 0x1c
#define SSI_SRCR 0x20
#define SSI_SFCSR 0x2c
#define SSI_IRQ_SPI 46
#define SSI_SIER_TFE0IE (1U << 0)
#define SSI_SIER_TDE0IE (1U << 12)
#define SSI_SIER_TIE (1U << 19)
#define SSI_SIER_TDMAE (1U << 20)
#define SSI_SIER_RIE (1U << 21)
#define SSI_SIER_RDMAE (1U << 22)
#define SSI_SIER_RFF0IE (1U << 2)
#define SSI_SIER_ROE0IE (1U << 10)
#define SSI_SIER_RDR0IE (1U << 14)
#define SSI_SIER_RFF1IE (1U << 3)
#define SSI_SIER_ROE1IE (1U << 11)
#define SSI_SIER_RDR1IE (1U << 15)
#define SSI_SIER_RLSIE (1U << 4)
#define SSI_SIER_TLSIE (1U << 5)
#define SSI_SCR_SSIEN (1U << 0)
#define SSI_SCR_TE (1U << 1)
#define SSI_SCR_RE (1U << 2)
#define SSI_SCR_TCH_EN (1U << 8)
#define SSI_SRCR_RFEN0 (1U << 7)
#define SSI_SRCR_RFEN1 (1U << 8)
#define SSI_STCR_TFEN1 (1U << 8)
#define SSI_SISR_TFE1 (1U << 1)
#define SSI_SISR_TDE1 (1U << 13)
#define SSI_SISR_RLS (1U << 4)
#define SSI_SISR_TLS (1U << 5)
#define SSI_SISR_RFF1 (1U << 3)
#define SSI_SISR_ROE1 (1U << 11)
#define SSI_SISR_RDR1 (1U << 15)
#define SSI_SIER_TFE1IE (1U << 1)
#define SSI_SIER_TDE1IE (1U << 13)
#define MMDC_MDMISC 0x018
#define MMDC_MAPSR 0x404
#define MMDC_MAPSR_PSD (1U << 0)
#define MMDC_MAPSR_PSS (1U << 4)
#define MMDC_BOOT_MDMISC 0x00011740
#define MMDC_BOOT_MAPSR 0x00011006
#define SDHC_PRESENT_STATE 0x24
#define SDHC_NORMAL_INT_STATUS 0x30
#define SDHC_NORMAL_INT_STATUS_ENABLE 0x34
#define SDHC_NORMAL_INT_SIGNAL_ENABLE 0x38
#define SDHC_INT_CARD 0x0100
#define SDHC_PRESENT_DAT1 (1U << 21)
#define SDHC_CARD_PRESENT (1 << 16)
#define SDHC_ARGUMENT 0x08
#define SDHC_ARGUMENT2 0x00
#define SDHC_CMDREG 0x0e
#define SDHC_RSPREG0 0x10
#define SDHC_BDATA 0x20
#define SDHC_ADMASYSADDR 0x58
#define SDHC_BLKSIZE 0x04
#define SDHC_BLKCNT 0x06
#define SDHC_TRNMOD 0x0c
#define SDHC_MIX_CTRL 0x48
#define SDHC_CLKCON 0x2c
#define SDHC_CMD_RESPONSE (3 << 0)
#define SDHC_CMD_ABORT ((3 << 6))
#define SDHC_CMD_DATA_PRESENT (1 << 5)
#define SD_R1_CURRENT_STATE_SHIFT 9
#define SD_R1_CURRENT_STATE_MASK 0xf
#define SD_STATE_TRANSFER 4
#define SDHC_TRNS_READ 0x0010
#define SDHC_TRNS_DMA 0x0001
#define CSR_UNIFI_SDIO_QOM_PATH "/machine/soc/sdhc2/sd-bus/child[0]"
#define USDHC2_GIC_SPI 23
#define SDHC_TRNS_BLK_CNT_EN 0x0002
#define SDHC_TRNS_MULTI 0x0020
#define SDHC_TRNS_ACMD23 0x0008
#define ESDHC_MIX_CTRL_AC23EN (1U << 7)
#define SDHC_CLOCK_ENABLE 0x0007
#define SDHC_DATA_TRANSFER_STATE (0x00000f06)
#define SDHC_CTRL_SDMA 0x00
#define SDHC_CTRL_ADMA2_32 0x10
#define SDIO_CMD(cmd) ((cmd) << 8)
#define SDIO_CMD5_OCR 0x00ff8000
#define SDIO_CMD52_WRITE (1U << 31)
#define SDIO_FUNCTION1 (1U << 28)
#define SDIO_R5_ERROR (1U << 11)
#define SDIO_R5_FUNCTION_NUMBER (1U << 9)
#define SDIO_R5_OUT_OF_RANGE (1U << 8)
#define PWM1_BASE 0x02080000
#define PWM2_BASE 0x02084000
#define PWM3_BASE 0x02088000
#define PWM4_BASE 0x0208c000
#define PWMCR 0x00
#define PWMSR 0x04
#define PWMIR 0x08
#define PWMSAR 0x0c
#define PWMPR 0x10
#define PWMCNR 0x14
#define PWMCR_EN (1U << 0)
#define PWMCR_SWR (1U << 3)
#define PWMCR_DOZEN (1U << 24)
#define PWMCR_WAITEN (1U << 23)
#define PWMCR_DBGEN (1U << 22)
#define PWMCR_STOPEN (1U << 25)
#define PWMSR_FWE (1U << 6)
#define PWMSR_CMP (1U << 5)
#define PWMSR_ROV (1U << 4)
#define PWMSR_FE (1U << 3)
#define PWMIR_FIE (1U << 0)
#define PWMIR_RIE (1U << 1)
#define PWMIR_CIE (1U << 2)
#define PWMCR_REPEAT_SHIFT 1
#define PWMCR_POUTC_SHIFT 18
#define PWMCR_FWM_SHIFT 26
#define PWM3_GIC_SPI 85
#define IMX6_GIC_QOM_PATH "/machine/soc/a9mpcore/gic"
#define CAME_XTS7_EMMC_USER_SIZE 3959422976ULL
#define CAME_XTS7_EMMC_TEST_BLOCKS 8

static uint8_t came_xts7_emmc_test_marker(size_t partition, size_t block)
{
    if (block == 0) {
        return '0' + partition;
    } else if (block == 1) {
        return 'a' + partition;
    }
    return 'A' + partition * CAME_XTS7_EMMC_TEST_BLOCKS + block;
}

static gchar *create_test_image(void)
{
    gchar *path = NULL;
    int fd = g_file_open_tmp("came-xts7-qtest-XXXXXX", &path, NULL);

    g_assert_cmpint(fd, >=, 0);
    g_assert_cmpint(ftruncate(fd, 4096), ==, 0);
    close(fd);
    return path;
}

static gchar *create_test_emmc_image(void)
{
    gchar *path = NULL;
    int fd = g_file_open_tmp("came-xts7-emmc-qtest-XXXXXX", &path, NULL);
    uint64_t size = 2 * 2 * MiB + 512 * KiB + CAME_XTS7_EMMC_USER_SIZE;
    uint8_t sector[512];
    uint64_t offsets[] = {
        0,
        2 * MiB,
        2 * 2 * MiB + 512 * KiB,
    };
    size_t i, block;

    g_assert_cmpint(fd, >=, 0);
    g_assert_cmpint(ftruncate(fd, size), ==, 0);

    for (i = 0; i < ARRAY_SIZE(offsets); i++) {
        for (block = 0; block < CAME_XTS7_EMMC_TEST_BLOCKS; block++) {
            memset(sector, came_xts7_emmc_test_marker(i, block),
                   sizeof(sector));
            g_assert_cmpint(pwrite(fd, sector, sizeof(sector),
                                   offsets[i] + block * sizeof(sector)), ==,
                            sizeof(sector));
        }
    }

    close(fd);
    return path;
}

static size_t count_trace_events(const gchar *trace, const gchar *event)
{
    const gchar *cursor = trace;
    size_t count = 0;

    while ((cursor = strstr(cursor, event))) {
        count++;
        cursor += strlen(event);
    }
    return count;
}

static void assert_trace_event_order(const gchar *trace,
                                     const gchar * const *events,
                                     size_t event_count)
{
    const gchar *cursor = trace;
    size_t i;

    for (i = 0; i < event_count; i++) {
        cursor = strstr(cursor, events[i]);
        g_assert_nonnull(cursor);
        if (!cursor) {
            return;
        }
        cursor += strlen(events[i]);
    }
}

#define MMC_CMD(cmd) ((cmd) << 8)
#define EXT_CSD_RPMB_MULT 168
#define EXT_CSD_PART_CONFIG 179
#define EXT_CSD_BOOT_MULT 226
#define EXT_CSD_BOOT_INFO 228

static uint32_t came_xts7_mmc_command(QTestState *qts, uint32_t argument,
                                      uint16_t command)
{
    qtest_writel(qts, USDHC3_BASE + SDHC_ARGUMENT, argument);
    qtest_writew(qts, USDHC3_BASE + SDHC_CMDREG,
                 command | SDHC_CMD_RESPONSE);
    return qtest_readl(qts, USDHC3_BASE + SDHC_RSPREG0);
}

static void came_xts7_mmc_read_ext_csd(QTestState *qts, uint8_t *ext_csd)
{
    size_t i;

    qtest_writew(qts, USDHC3_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    came_xts7_mmc_command(qts, 0x40ff8080, MMC_CMD(1));
    came_xts7_mmc_command(qts, 0, MMC_CMD(2));
    came_xts7_mmc_command(qts, 1U << 16, MMC_CMD(3));
    came_xts7_mmc_command(qts, 1U << 16, MMC_CMD(7));

    qtest_writew(qts, USDHC3_BASE + SDHC_BLKSIZE, 512);
    qtest_writew(qts, USDHC3_BASE + SDHC_BLKCNT, 1);
    qtest_writew(qts, USDHC3_BASE + SDHC_TRNMOD,
                 SDHC_TRNS_READ | SDHC_TRNS_BLK_CNT_EN);
    qtest_writel(qts, USDHC3_BASE + SDHC_ARGUMENT, 0);
    qtest_writew(qts, USDHC3_BASE + SDHC_CMDREG,
                 MMC_CMD(8) | SDHC_CMD_RESPONSE | SDHC_CMD_DATA_PRESENT);

    for (i = 0; i < 512; i += sizeof(uint32_t)) {
        uint32_t word = qtest_readl(qts, USDHC3_BASE + SDHC_BDATA);

        stl_le_p(ext_csd + i, word);
    }
}

static void came_xts7_mmc_read_sector(QTestState *qts, uint32_t lba,
                                      uint8_t *sector)
{
    size_t i;

    qtest_writew(qts, USDHC3_BASE + SDHC_BLKSIZE, 512);
    qtest_writew(qts, USDHC3_BASE + SDHC_BLKCNT, 1);
    qtest_writew(qts, USDHC3_BASE + SDHC_TRNMOD,
                 SDHC_TRNS_READ | SDHC_TRNS_BLK_CNT_EN);
    came_xts7_mmc_command(qts, lba,
                          MMC_CMD(17) | SDHC_CMD_DATA_PRESENT);

    for (i = 0; i < 512; i += sizeof(uint32_t)) {
        stl_le_p(sector + i, qtest_readl(qts, USDHC3_BASE + SDHC_BDATA));
    }
}

static void came_xts7_mmc_read_multi(QTestState *qts, uint32_t lba,
                                     uint16_t block_count, uint8_t *data)
{
    size_t i;

    qtest_writew(qts, USDHC3_BASE + SDHC_BLKSIZE, 512);
    qtest_writew(qts, USDHC3_BASE + SDHC_BLKCNT, block_count);
    qtest_writew(qts, USDHC3_BASE + SDHC_TRNMOD,
                 SDHC_TRNS_READ | SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI);
    came_xts7_mmc_command(qts, lba,
                          MMC_CMD(18) | SDHC_CMD_DATA_PRESENT);

    for (i = 0; i < block_count * 512; i += sizeof(uint32_t)) {
        stl_le_p(data + i, qtest_readl(qts, USDHC3_BASE + SDHC_BDATA));
    }
}

static uint32_t came_xts7_mmc_read_multi_auto_cmd23(QTestState *qts,
                                                    uint32_t lba,
                                                    uint16_t block_count,
                                                    uint8_t *data)
{
    size_t i;

    qtest_writew(qts, USDHC3_BASE + SDHC_BLKSIZE, 512);
    qtest_writew(qts, USDHC3_BASE + SDHC_BLKCNT, block_count);
    qtest_writel(qts, USDHC3_BASE + SDHC_ARGUMENT2, block_count);
    qtest_writel(qts, USDHC3_BASE + SDHC_MIX_CTRL,
                 ESDHC_MIX_CTRL_AC23EN | SDHC_TRNS_READ |
                 SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI);
    g_assert_cmphex(qtest_readl(qts, USDHC3_BASE + SDHC_MIX_CTRL), ==,
                    ESDHC_MIX_CTRL_AC23EN | SDHC_TRNS_READ |
                    SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI);
    g_assert_cmphex(qtest_readl(qts, USDHC3_BASE + SDHC_ARGUMENT2), ==,
                    block_count);
    g_assert_cmphex(qtest_readw(qts, USDHC3_BASE + SDHC_TRNMOD), ==,
                    SDHC_TRNS_READ | SDHC_TRNS_BLK_CNT_EN |
                    SDHC_TRNS_MULTI | SDHC_TRNS_ACMD23);
    came_xts7_mmc_command(qts, lba,
                          MMC_CMD(18) | SDHC_CMD_DATA_PRESENT);

    for (i = 0; i < block_count * 512; i += sizeof(uint32_t)) {
        stl_le_p(data + i, qtest_readl(qts, USDHC3_BASE + SDHC_BDATA));
    }

    qtest_writel(qts, USDHC3_BASE + SDHC_MIX_CTRL, 0);
    return came_xts7_mmc_command(qts, 1U << 16, MMC_CMD(13));
}

static uint32_t came_xts7_mmc_write_multi_auto_cmd23(QTestState *qts,
                                                     uint32_t lba,
                                                     uint16_t block_count,
                                                     const uint8_t *data)
{
    size_t i;
    uint32_t mix_ctrl = ESDHC_MIX_CTRL_AC23EN |
                        SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI;

    qtest_writew(qts, USDHC3_BASE + SDHC_BLKSIZE, 512);
    qtest_writew(qts, USDHC3_BASE + SDHC_BLKCNT, block_count);
    qtest_writel(qts, USDHC3_BASE + SDHC_ARGUMENT2, block_count);
    qtest_writel(qts, USDHC3_BASE + SDHC_MIX_CTRL, mix_ctrl);
    g_assert_cmphex(qtest_readl(qts, USDHC3_BASE + SDHC_MIX_CTRL), ==,
                    mix_ctrl);
    g_assert_cmphex(qtest_readw(qts, USDHC3_BASE + SDHC_TRNMOD), ==,
                    SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI |
                    SDHC_TRNS_ACMD23);
    came_xts7_mmc_command(qts, lba,
                          MMC_CMD(25) | SDHC_CMD_DATA_PRESENT);

    for (i = 0; i < block_count * 512; i += sizeof(uint32_t)) {
        qtest_writel(qts, USDHC3_BASE + SDHC_BDATA, ldl_le_p(data + i));
    }

    qtest_writel(qts, USDHC3_BASE + SDHC_MIX_CTRL, 0);
    return came_xts7_mmc_command(qts, 1U << 16, MMC_CMD(13));
}

static void came_xts7_mmc_select_partition(QTestState *qts, uint8_t access)
{
    uint32_t argument = (3 << 24) | (EXT_CSD_PART_CONFIG << 16) |
                        (access << 8);

    came_xts7_mmc_command(qts, argument, MMC_CMD(6));
}

static void test_came_xts7_emmc_boot_partitions(void)
{
    gchar *sd_image = create_test_image();
    gchar *emmc_image = create_test_emmc_image();
    QTestState *qts;
    uint8_t sector[512];
    uint8_t auto_multi[2 * 512];
    uint8_t auto_write[2 * 512];
    uint8_t auto_written[2 * 512];
    uint8_t multi[CAME_XTS7_EMMC_TEST_BLOCKS * 512];
    uint32_t status;
    const uint8_t partition_access[] = { 0, 1, 2 };
    const size_t image_partition[] = { 2, 0, 1 };

    qts = qtest_initf("-machine came-xts7 "
                      "-drive file=%s,format=raw,if=sd,index=0 "
                      "-drive file=%s,format=raw,if=sd,index=2",
                      sd_image, emmc_image);

    qtest_writew(qts, USDHC3_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    came_xts7_mmc_command(qts, 0x40ff8080, MMC_CMD(1));
    came_xts7_mmc_command(qts, 0, MMC_CMD(2));
    came_xts7_mmc_command(qts, 1U << 16, MMC_CMD(3));
    came_xts7_mmc_command(qts, 1U << 16, MMC_CMD(7));

    status = came_xts7_mmc_read_multi_auto_cmd23(
        qts, 0, 2, auto_multi);
    g_assert_cmpuint((status >> SD_R1_CURRENT_STATE_SHIFT) &
                     SD_R1_CURRENT_STATE_MASK, ==, SD_STATE_TRANSFER);
    for (size_t i = 0; i < sizeof(auto_multi); i++) {
        g_assert_cmphex(auto_multi[i], ==,
                        came_xts7_emmc_test_marker(2, i / 512));
    }

    for (size_t i = 0; i < sizeof(auto_write); i++) {
        auto_write[i] = (i * 37 + 0x5a) & 0xff;
    }
    status = came_xts7_mmc_write_multi_auto_cmd23(qts, 8, 2, auto_write);
    g_assert_cmpuint((status >> SD_R1_CURRENT_STATE_SHIFT) &
                     SD_R1_CURRENT_STATE_MASK, ==, SD_STATE_TRANSFER);
    status = came_xts7_mmc_read_multi_auto_cmd23(qts, 8, 2, auto_written);
    g_assert_cmpuint((status >> SD_R1_CURRENT_STATE_SHIFT) &
                     SD_R1_CURRENT_STATE_MASK, ==, SD_STATE_TRANSFER);
    g_assert_cmpmem(auto_written, sizeof(auto_written),
                    auto_write, sizeof(auto_write));

    came_xts7_mmc_read_sector(qts, 0, sector);
    for (size_t i = 0; i < sizeof(sector); i++) {
        g_assert_cmphex(sector[i], ==,
                        came_xts7_emmc_test_marker(2, 0));
    }

    came_xts7_mmc_select_partition(qts, 1);
    came_xts7_mmc_read_sector(qts, 0, sector);
    for (size_t i = 0; i < sizeof(sector); i++) {
        g_assert_cmphex(sector[i], ==,
                        came_xts7_emmc_test_marker(0, 0));
    }

    came_xts7_mmc_select_partition(qts, 2);
    came_xts7_mmc_read_sector(qts, 0, sector);
    for (size_t i = 0; i < sizeof(sector); i++) {
        g_assert_cmphex(sector[i], ==,
                        came_xts7_emmc_test_marker(1, 0));
    }

    came_xts7_mmc_select_partition(qts, 0);
    came_xts7_mmc_read_sector(qts, 0, sector);
    for (size_t i = 0; i < sizeof(sector); i++) {
        g_assert_cmphex(sector[i], ==,
                        came_xts7_emmc_test_marker(2, 0));
    }

    for (size_t p = 0; p < ARRAY_SIZE(partition_access); p++) {
        came_xts7_mmc_select_partition(qts, partition_access[p]);
        came_xts7_mmc_read_sector(qts, 1, sector);
        for (size_t i = 0; i < sizeof(sector); i++) {
            g_assert_cmphex(sector[i], ==,
                            came_xts7_emmc_test_marker(image_partition[p], 1));
        }
        came_xts7_mmc_read_multi(qts, 0, CAME_XTS7_EMMC_TEST_BLOCKS, multi);
        for (size_t block = 0; block < CAME_XTS7_EMMC_TEST_BLOCKS; block++) {
            for (size_t i = 0; i < 512; i++) {
                g_assert_cmphex(multi[block * 512 + i], ==,
                                came_xts7_emmc_test_marker(image_partition[p],
                                                           block));
            }
        }

        came_xts7_mmc_command(qts, 0,
                              MMC_CMD(12) | SDHC_CMD_ABORT);
        status = came_xts7_mmc_command(qts, 1U << 16, MMC_CMD(13));
        g_assert_cmpuint((status >> SD_R1_CURRENT_STATE_SHIFT) &
                         SD_R1_CURRENT_STATE_MASK, ==, SD_STATE_TRANSFER);
        came_xts7_mmc_read_sector(qts, CAME_XTS7_EMMC_TEST_BLOCKS - 1,
                                  sector);
        for (size_t i = 0; i < sizeof(sector); i++) {
            g_assert_cmphex(sector[i], ==,
                            came_xts7_emmc_test_marker(
                                image_partition[p],
                                CAME_XTS7_EMMC_TEST_BLOCKS - 1));
        }
    }

    qtest_quit(qts);
    g_unlink(sd_image);
    g_unlink(emmc_image);
    g_free(sd_image);
    g_free(emmc_image);
}

static void test_came_xts7_topology(void)
{
    gchar *sd_image = create_test_image();
    gchar *emmc_image = create_test_emmc_image();
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;
    QDict *response;
    QList *cpus;
    uint32_t value;
    uint8_t ext_csd[512];

    trace_fd = g_file_open_tmp("came-xts7-ledtrace-XXXXXX", &trace_path,
                               NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-drive file=%s,format=raw,if=sd,index=0 "
                      "-drive file=%s,format=raw,if=sd,index=2 "
                      "-trace enable=led_set_intensity "
                      "-trace enable=imx_gpio_write -trace file=%s",
                      sd_image, emmc_image, trace_path);

    response = qtest_qmp(qts, "{ 'execute': 'query-cpus-fast' }");
    g_assert(qdict_haskey(response, "return"));
    cpus = qdict_get_qlist(response, "return");
    g_assert_cmpuint(qlist_size(cpus), ==, 1);
    qobject_unref(response);

    g_assert_cmphex(qtest_readl(qts, ANATOP_BASE + ANATOP_DIGPROG), ==,
                    IMX6DL_REV1_3_DIGPROG);
    g_assert_cmphex(qtest_readl(qts, ANATOP_BASE + ANATOP_PLL1_CTRL), ==,
                    ANATOP_PLL_LOCK | ANATOP_PLL1_DIV_SELECT);
    qtest_writel(qts, ANATOP_BASE + ANATOP_PLL1_CTRL,
                 ANATOP_PLL_POWERDOWN);
    g_assert_cmphex(qtest_readl(qts, ANATOP_BASE + ANATOP_PLL1_CTRL), ==,
                    ANATOP_PLL_POWERDOWN);
    qtest_writel(qts, ANATOP_BASE + ANATOP_PLL1_CTRL, ANATOP_PLL1_DIV_SELECT);
    g_assert_cmphex(qtest_readl(qts, ANATOP_BASE + ANATOP_PLL1_CTRL), ==,
                    ANATOP_PLL_LOCK | ANATOP_PLL1_DIV_SELECT);
    g_assert_cmphex(qtest_readl(qts, ANATOP_BASE + ANATOP_PLL2_CTRL), ==,
                    ANATOP_PLL_LOCK | ANATOP_PLL2_DIV_SELECT);
    qtest_writel(qts, ANATOP_BASE + ANATOP_PLL2_CTRL,
                 ANATOP_PLL_POWERDOWN);
    g_assert_cmphex(qtest_readl(qts, ANATOP_BASE + ANATOP_PLL2_CTRL), ==,
                    ANATOP_PLL_POWERDOWN);
    qtest_writel(qts, ANATOP_BASE + ANATOP_PLL2_CTRL, 0);
    g_assert_cmphex(qtest_readl(qts, ANATOP_BASE + ANATOP_PLL2_CTRL), ==,
                    ANATOP_PLL_LOCK);
    qtest_writel(qts, ANATOP_BASE + ANATOP_PLL2_CTRL,
                 ANATOP_PLL2_DIV_SELECT);

    value = 0x12345678;
    qtest_memwrite(qts, RAM_BASE, &value, sizeof(value));
    g_assert_cmphex(qtest_readl(qts, RAM_BASE), ==, value);
    qtest_memwrite(qts, RAM_BASE + RAM_SIZE - sizeof(value), &value,
                   sizeof(value));
    g_assert_cmphex(qtest_readl(qts, RAM_BASE + RAM_SIZE - sizeof(value)),
                    ==, value);

    g_assert_cmphex(qtest_readl(qts, USDHC1_BASE + SDHC_PRESENT_STATE) &
                    SDHC_CARD_PRESENT, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_CARD_PRESENT, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC3_BASE + SDHC_PRESENT_STATE) &
                    SDHC_CARD_PRESENT, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC4_BASE + SDHC_PRESENT_STATE) &
                    SDHC_CARD_PRESENT, ==, 0);

    came_xts7_mmc_read_ext_csd(qts, ext_csd);
    g_assert_cmphex(ext_csd[EXT_CSD_BOOT_MULT], ==, 16);
    g_assert_cmphex(ext_csd[EXT_CSD_RPMB_MULT], ==, 4);
    g_assert_cmphex(ext_csd[EXT_CSD_BOOT_INFO], ==, 0x07);
    g_assert_cmphex(ext_csd[EXT_CSD_PART_CONFIG], ==, 0);

    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    (GPIO_FLOORCALL | GPIO_ALARMINPUT), ==,
                    GPIO_FLOORCALL | GPIO_ALARMINPUT);
    qtest_qom_set_bool(qts, "/machine", "floorcall-pressed", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_FLOORCALL, ==, 0);
    qtest_qom_set_bool(qts, "/machine", "alarminput-pressed", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ALARMINPUT, ==, 0);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    (GPIO_FLOORCALL | GPIO_ALARMINPUT), ==, 0);
    qtest_qom_set_bool(qts, "/machine", "floorcall-pressed", false);
    qtest_qom_set_bool(qts, "/machine", "alarminput-pressed", false);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    (GPIO_FLOORCALL | GPIO_ALARMINPUT), ==,
                    GPIO_FLOORCALL | GPIO_ALARMINPUT);

    qtest_writel(qts, GPIO5_BASE + GPIO_DIRECTION,
                 GPIO_LED_RED | GPIO_LED_BLUE);
    g_assert_cmphex(qtest_readl(qts, GPIO5_BASE + GPIO_DIRECTION), ==,
                    GPIO_LED_RED | GPIO_LED_BLUE);
    qtest_writel(qts, GPIO5_BASE + GPIO_DATA, GPIO_LED_RED);
    g_assert_cmphex(qtest_readl(qts, GPIO5_BASE + GPIO_DATA), ==,
                    GPIO_LED_RED);
    qtest_writel(qts, GPIO5_BASE + GPIO_DATA,
                 GPIO_LED_RED | GPIO_LED_BLUE);
    qtest_writel(qts, GPIO5_BASE + GPIO_DATA, GPIO_LED_BLUE);
    qtest_writel(qts, GPIO5_BASE + GPIO_DATA, 0);
    g_assert_cmphex(qtest_readl(qts, GPIO5_BASE + GPIO_DATA), ==, 0);

    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                           "desc:'LEDR' color:red intensity: 100%"));
    g_assert_nonnull(strstr(trace,
                           "desc:'LEDR' color:red intensity: 0%"));
    g_assert_nonnull(strstr(trace,
                           "desc:'LEDB' color:blue intensity: 100%"));
    g_assert_nonnull(strstr(trace,
                           "desc:'LEDB' color:blue intensity: 0%"));
    g_assert_nonnull(strstr(trace,
                           "/machine/soc/gpio5:[GDIR] <- 0x1800000"));
    g_assert_nonnull(strstr(trace,
                           "/machine/soc/gpio5:[DR] <- 0x1800000"));
    g_assert_nonnull(strstr(trace, "/machine/soc/gpio5:[DR] <- 0x0"));
    g_assert_cmpuint(count_trace_events(
                         trace,
                         "desc:'LEDR' color:red intensity: 100%"), ==, 2);
    g_assert_cmpuint(count_trace_events(
                         trace,
                         "desc:'LEDR' color:red intensity: 0%"), ==, 3);
    g_assert_cmpuint(count_trace_events(
                         trace,
                         "desc:'LEDB' color:blue intensity: 100%"), ==, 2);
    g_assert_cmpuint(count_trace_events(
                         trace,
                         "desc:'LEDB' color:blue intensity: 0%"), ==, 3);
    {
        static const gchar * const events[] = {
            "/machine/soc/gpio5:[GDIR] <- 0x1800000",
            "desc:'LEDR' color:red intensity: 0%",
            "desc:'LEDB' color:blue intensity: 0%",
            "/machine/soc/gpio5:[DR] <- 0x800000",
            "desc:'LEDR' color:red intensity: 100%",
            "desc:'LEDB' color:blue intensity: 0%",
            "/machine/soc/gpio5:[DR] <- 0x1800000",
            "desc:'LEDR' color:red intensity: 100%",
            "desc:'LEDB' color:blue intensity: 100%",
            "/machine/soc/gpio5:[DR] <- 0x1000000",
            "desc:'LEDR' color:red intensity: 0%",
            "desc:'LEDB' color:blue intensity: 100%",
            "/machine/soc/gpio5:[DR] <- 0x0",
            "desc:'LEDR' color:red intensity: 0%",
            "desc:'LEDB' color:blue intensity: 0%",
        };

        assert_trace_event_order(trace, events, ARRAY_SIZE(events));
    }
    g_free(trace);
    g_unlink(trace_path);
    g_free(trace_path);
    g_unlink(sd_image);
    g_unlink(emmc_image);
    g_free(sd_image);
    g_free(emmc_image);
}

static uint16_t came_xts7_fec_mii_read(QTestState *qts, unsigned int reg)
{
    uint32_t frame = BIT(30) | BIT(29) | (reg << 18) | (2 << 16);

    qtest_writel(qts, FEC_MMFR, frame);
    return qtest_readl(qts, FEC_MMFR);
}

static void test_came_xts7_fec_phy_id(void)
{
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M");

    g_assert_cmphex(came_xts7_fec_mii_read(qts, 2), ==, 0x0007);
    g_assert_cmphex(came_xts7_fec_mii_read(qts, 3), ==, 0xc0f1);

    qtest_quit(qts);
}

static uint32_t came_xts7_sdio_command(QTestState *qts, uint32_t argument,
                                       uint16_t command)
{
    qtest_writel(qts, USDHC2_BASE + SDHC_ARGUMENT, argument);
    qtest_writew(qts, USDHC2_BASE + SDHC_CMDREG,
                 command | SDHC_CMD_RESPONSE);
    return qtest_readl(qts, USDHC2_BASE + SDHC_RSPREG0);
}

static uint32_t came_xts7_sdio_data_command(QTestState *qts,
                                             uint32_t argument,
                                             uint16_t command, bool write,
                                             int dma_type)
{
    uint16_t transfer_mode = SDHC_TRNS_BLK_CNT_EN;

    qtest_writeb(qts, USDHC2_BASE + SDHC_HOSTCTL,
                 dma_type < 0 ? SDHC_CTRL_SDMA : dma_type);
    if (!write) {
        transfer_mode |= SDHC_TRNS_READ;
    }
    if (dma_type >= 0) {
        transfer_mode |= SDHC_TRNS_DMA;
        if (dma_type == SDHC_CTRL_ADMA2_32) {
            qtest_writel(qts, USDHC2_BASE + SDHC_ADMASYSADDR,
                         RAM_BASE + 0x100);
        } else {
            qtest_writel(qts, USDHC2_BASE + SDHC_SYSAD, RAM_BASE);
        }
    }
    qtest_writew(qts, USDHC2_BASE + SDHC_BLKSIZE, 1);
    qtest_writew(qts, USDHC2_BASE + SDHC_BLKCNT, 1);
    qtest_writew(qts, USDHC2_BASE + SDHC_TRNMOD, transfer_mode);
    qtest_writel(qts, USDHC2_BASE + SDHC_ARGUMENT, argument);
    qtest_writew(qts, USDHC2_BASE + SDHC_CMDREG,
                 command | SDHC_CMD_RESPONSE | SDHC_CMD_DATA_PRESENT);
    return qtest_readl(qts, USDHC2_BASE + SDHC_RSPREG0);
}

static void came_xts7_sdio_read_bytes(QTestState *qts, uint32_t argument,
                                      uint8_t *bytes, size_t len)
{
    size_t i;

    qtest_writew(qts, USDHC2_BASE + SDHC_BLKSIZE, len);
    qtest_writew(qts, USDHC2_BASE + SDHC_BLKCNT, 1);
    qtest_writew(qts, USDHC2_BASE + SDHC_TRNMOD,
                 SDHC_TRNS_READ | SDHC_TRNS_BLK_CNT_EN);
    qtest_writel(qts, USDHC2_BASE + SDHC_ARGUMENT, argument);
    qtest_writew(qts, USDHC2_BASE + SDHC_CMDREG,
                 SDIO_CMD(53) | SDHC_CMD_RESPONSE | SDHC_CMD_DATA_PRESENT);

    for (i = 0; i < len; i += 4) {
        uint32_t value = qtest_readl(qts, USDHC2_BASE + SDHC_BDATA);
        size_t count = MIN(len - i, sizeof(value));

        memcpy(bytes + i, &value, count);
    }
}

static uint32_t came_xts7_sdio_window_transfer(QTestState *qts,
                                              uint32_t argument,
                                              uint8_t *bytes, size_t len,
                                              bool write)
{
    size_t i;
    uint32_t response;
    uint16_t transfer_mode = SDHC_TRNS_BLK_CNT_EN |
        (write ? 0 : SDHC_TRNS_READ);

    g_assert_cmpuint(len, >, 0);
    g_assert_cmpuint(len, <=, 512);
    g_assert_cmpuint(len % sizeof(uint16_t), ==, 0);
    qtest_writeb(qts, USDHC2_BASE + SDHC_HOSTCTL, SDHC_CTRL_SDMA);
    qtest_writew(qts, USDHC2_BASE + SDHC_BLKSIZE, len);
    qtest_writew(qts, USDHC2_BASE + SDHC_BLKCNT, 1);
    qtest_writel(qts, USDHC2_BASE + SDHC_MIX_CTRL, transfer_mode);
    qtest_writel(qts, USDHC2_BASE + SDHC_ARGUMENT, argument);
    qtest_writew(qts, USDHC2_BASE + SDHC_CMDREG,
                 SDIO_CMD(53) | SDHC_CMD_RESPONSE | SDHC_CMD_DATA_PRESENT);
    response = qtest_readl(qts, USDHC2_BASE + SDHC_RSPREG0);
    if (response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                    SDIO_R5_OUT_OF_RANGE)) {
        return response;
    }

    for (i = 0; i < len; ) {
        uint32_t value;
        size_t count = MIN(len - i, sizeof(value));
        size_t j;

        if (write) {
            value = 0;
            for (j = 0; j < count; j++) {
                value |= (uint32_t)bytes[i + j] << (j * 8);
            }
            if (count == 4) {
                qtest_writel(qts, USDHC2_BASE + SDHC_BDATA, value);
            } else {
                qtest_writew(qts, USDHC2_BASE + SDHC_BDATA, value);
            }
        } else {
            if (count == 4) {
                value = qtest_readl(qts, USDHC2_BASE + SDHC_BDATA);
            } else {
                value = qtest_readw(qts, USDHC2_BASE + SDHC_BDATA);
            }
            for (j = 0; j < count; j++) {
                bytes[i + j] = value >> (j * 8);
            }
        }
        i += count;
    }
    return response;
}

static uint32_t came_xts7_sdio_block_transfer(QTestState *qts,
                                              uint32_t address,
                                              uint8_t *bytes,
                                              unsigned int blocks,
                                              bool increment,
                                              bool write)
{
    const unsigned int block_size = 512;
    unsigned int i;
    uint16_t transfer_mode = SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI |
        (write ? 0 : SDHC_TRNS_READ);
    uint32_t argument = SDIO_FUNCTION1 | (1U << 27) | (address << 9) |
                        (blocks & 0x1ff);
    uint32_t response;

    g_assert_cmpuint(blocks, >, 0);
    g_assert_cmpuint(blocks, <=, 0x1ff);
    g_assert_cmpuint(address, <=, 0x1ffff);
    if (increment) {
        argument |= 1U << 26;
    }
    qtest_writeb(qts, USDHC2_BASE + SDHC_HOSTCTL, SDHC_CTRL_SDMA);
    qtest_writew(qts, USDHC2_BASE + SDHC_BLKSIZE, block_size);
    qtest_writew(qts, USDHC2_BASE + SDHC_BLKCNT, blocks);
    qtest_writel(qts, USDHC2_BASE + SDHC_MIX_CTRL, transfer_mode);
    if (write) {
        argument |= SDIO_CMD52_WRITE;
    }
    qtest_writel(qts, USDHC2_BASE + SDHC_ARGUMENT, argument);
    qtest_writew(qts, USDHC2_BASE + SDHC_CMDREG,
                 SDIO_CMD(53) | SDHC_CMD_RESPONSE | SDHC_CMD_DATA_PRESENT);
    response = qtest_readl(qts, USDHC2_BASE + SDHC_RSPREG0);
    if (response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                    SDIO_R5_OUT_OF_RANGE)) {
        return response;
    }

    for (i = 0; i < blocks * block_size; i += sizeof(uint32_t)) {
        if (write) {
            uint32_t value = bytes[i] | (uint32_t)bytes[i + 1] << 8 |
                             (uint32_t)bytes[i + 2] << 16 |
                             (uint32_t)bytes[i + 3] << 24;

            qtest_writel(qts, USDHC2_BASE + SDHC_BDATA, value);
        } else {
            uint32_t value = qtest_readl(qts, USDHC2_BASE + SDHC_BDATA);

            bytes[i] = value;
            bytes[i + 1] = value >> 8;
            bytes[i + 2] = value >> 16;
            bytes[i + 3] = value >> 24;
        }
    }
    return response;
}

static uint32_t came_xts7_sdio_fn1_cmd52(QTestState *qts, bool write,
                                         uint32_t address, uint8_t value)
{
    uint32_t argument = SDIO_FUNCTION1 | (address << 9) | value;

    if (write) {
        argument |= SDIO_CMD52_WRITE;
    }
    return came_xts7_sdio_command(qts, argument, SDIO_CMD(52));
}

static void came_xts7_sdio_prepare_function1(QTestState *qts)
{
    uint32_t response;

    qtest_writew(qts, USDHC2_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    came_xts7_sdio_command(qts, SDIO_CMD5_OCR, SDIO_CMD(5));
    response = came_xts7_sdio_command(qts, 0, SDIO_CMD(3));
    g_assert_cmphex(response >> 16, ==, 1);
    came_xts7_sdio_command(qts, 1U << 16, SDIO_CMD(7));
    response = came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x02 << 9) | 0x02, SDIO_CMD(52));
    g_assert_cmphex(response & SDIO_R5_FUNCTION_NUMBER, ==, 0);
}

static void came_xts7_sdio_set_window_page(QTestState *qts,
                                            uint32_t address, uint16_t page)
{
    uint32_t response;

    response = came_xts7_sdio_fn1_cmd52(qts, true, address, page & 0xff);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                                SDIO_R5_OUT_OF_RANGE), ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, true, address + 1,
                                        page >> 8);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                                SDIO_R5_OUT_OF_RANGE), ==, 0);
}

static uint16_t came_xts7_sdio_read_window_page(QTestState *qts,
                                                uint32_t address)
{
    uint32_t low = came_xts7_sdio_fn1_cmd52(qts, false, address, 0);
    uint32_t high = came_xts7_sdio_fn1_cmd52(qts, false, address + 1, 0);

    g_assert_cmphex((low | high) & (SDIO_R5_ERROR |
                                    SDIO_R5_FUNCTION_NUMBER |
                                    SDIO_R5_OUT_OF_RANGE), ==, 0);
    return (low & 0xff) | ((high & 0xff) << 8);
}

static uint32_t came_xts7_sdio_window_argument(uint32_t address, size_t len,
                                                bool write)
{
    uint32_t argument = SDIO_FUNCTION1 | (1U << 26) | (address << 9) |
                        (len & 0x1ff);

    if (write) {
        argument |= SDIO_CMD52_WRITE;
    }
    return argument;
}

static void test_came_xts7_sdio(void)
{
    QTestState *qts = qtest_init("-machine came-xts7");
    uint32_t response;

    qtest_writew(qts, USDHC2_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    response = came_xts7_sdio_command(qts, SDIO_CMD5_OCR, SDIO_CMD(5));
    g_assert_cmphex((response >> 28) & 0x7, ==, 1);
    g_assert_cmphex(response & (1U << 31), !=, 0);

    response = came_xts7_sdio_command(qts, 0, SDIO_CMD(3));
    g_assert_cmphex(response >> 16, ==, 1);
    came_xts7_sdio_command(qts, 1U << 16, SDIO_CMD(7));

    /* The target reports SDIO vendor/product 0x032a:0x0007. */
    response = came_xts7_sdio_command(qts, 0x100e << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x07);
    response = came_xts7_sdio_command(qts, 0x100d << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x03);

    /* WF111 CCCR/FBR1 capability bits described in the datasheet. */
    response = came_xts7_sdio_command(qts, 0x07 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x40);
    came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x07 << 9) | 0x02, SDIO_CMD(52));
    response = came_xts7_sdio_command(qts, 0x07 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x42);
    response = came_xts7_sdio_command(qts, 0x12 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x01);
    came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x12 << 9) | 0xff, SDIO_CMD(52));
    response = came_xts7_sdio_command(qts, 0x12 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x01);
    response = came_xts7_sdio_command(qts, 0x102 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x01);
    came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x102 << 9) | 0xff, SDIO_CMD(52));
    response = came_xts7_sdio_command(qts, 0x102 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x01);

    {
        uint8_t cis[17];
        uint8_t function_cis[44];

        came_xts7_sdio_read_bytes(qts, (1U << 26) | (0x1000 << 9),
                                  cis, sizeof(cis));
        g_assert_cmphex(cis[0], ==, 0x21);
        g_assert_cmphex(cis[1], ==, 0x02);
        g_assert_cmphex(cis[4], ==, 0x22);
        g_assert_cmphex(cis[5], ==, 0x04);
        g_assert_cmphex(cis[10], ==, 0x20);
        g_assert_cmphex(cis[11], ==, 0x04);
        g_assert_cmphex(cis[12], ==, 0x2a);
        g_assert_cmphex(cis[13], ==, 0x03);
        g_assert_cmphex(cis[14], ==, 0x07);
        g_assert_cmphex(cis[15], ==, 0x00);
        g_assert_cmphex(cis[16], ==, 0xff);

        came_xts7_sdio_read_bytes(qts,
            (1U << 26) | (0x2000 << 9) | sizeof(function_cis),
            function_cis, sizeof(function_cis));
        g_assert_cmphex(function_cis[0], ==, 0x21);
        g_assert_cmphex(function_cis[1], ==, 0x02);
        g_assert_cmphex(function_cis[4], ==, 0x22);
        g_assert_cmphex(function_cis[5], ==, 0x2a);
        g_assert_cmphex(function_cis[6], ==, 0x01);
        g_assert_cmphex(function_cis[18], ==, 0x00);
        g_assert_cmphex(function_cis[19], ==, 0x02);
    }

    /* Function 1 rejects direct reads until the driver enables it. */
    response = came_xts7_sdio_command(qts,
        SDIO_FUNCTION1 | (0x1fd02 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & SDIO_R5_FUNCTION_NUMBER, !=, 0);

    /* Enable function 1 and read the version register reported by the driver. */
    response = came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x02 << 9) | 0x02, SDIO_CMD(52));
    response = came_xts7_sdio_command(qts, 0x03 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x02);

    response = came_xts7_sdio_command(qts,
        SDIO_FUNCTION1 | (0x1fd02 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & SDIO_R5_FUNCTION_NUMBER, ==, 0);

    response = came_xts7_sdio_command(qts,
        SDIO_FUNCTION1 | (0x100 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);

    {
        const uint8_t chip_version[] = { 0x22, 0x3a };
        uint8_t read_data[sizeof(chip_version)];
        uint32_t transfer = SDIO_FUNCTION1 | (1U << 26) |
                            (0x1fd02 << 9) | sizeof(chip_version);

        came_xts7_sdio_read_bytes(qts, transfer, read_data,
                                  sizeof(read_data));
        g_assert_cmpmem(read_data, sizeof(read_data), chip_version,
                        sizeof(chip_version));
    }

    response = came_xts7_sdio_command(qts,
        SDIO_FUNCTION1 | (0x1fd02 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x22);
    response = came_xts7_sdio_command(qts,
        SDIO_FUNCTION1 | (0x1fd03 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x3a);

    /* Rejected CMD53 commands return R5 status without starting data. */
    response = came_xts7_sdio_data_command(qts,
        SDIO_FUNCTION1 | (0x100 << 9) | 1, SDIO_CMD(53), false, -1);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
    response = came_xts7_sdio_data_command(qts,
        SDIO_CMD52_WRITE | SDIO_FUNCTION1 | (0x100 << 9) | 1,
        SDIO_CMD(53), true, -1);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);

    /* Rejected SDMA requests must leave card and guest memory untouched. */
    qtest_writeb(qts, RAM_BASE, 0xa5);
    response = came_xts7_sdio_data_command(qts,
        SDIO_FUNCTION1 | (0x100 << 9) | 1, SDIO_CMD(53), false,
        SDHC_CTRL_SDMA);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
    g_assert_cmphex(qtest_readb(qts, RAM_BASE), ==, 0xa5);

    response = came_xts7_sdio_data_command(qts,
        SDIO_CMD52_WRITE | SDIO_FUNCTION1 | (0x100 << 9) | 1,
        SDIO_CMD(53), true, SDHC_CTRL_SDMA);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
    g_assert_cmphex(qtest_readb(qts, RAM_BASE), ==, 0xa5);

    /* Same checks with the ADMA2 mode advertised by the i.MX6 USDHC. */
    {
        uint8_t descriptor[] = {
            0x23, 0x00, 0x01, 0x00, 0x00, 0x02, 0x00, 0x10
        };

        qtest_memwrite(qts, RAM_BASE + 0x100, descriptor,
                       sizeof(descriptor));
        qtest_writeb(qts, RAM_BASE + 0x200, 0xa5);
        response = came_xts7_sdio_data_command(qts,
            SDIO_FUNCTION1 | (0x100 << 9) | 1, SDIO_CMD(53), false,
            SDHC_CTRL_ADMA2_32);
        g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
        g_assert_cmphex(qtest_readl(qts,
                        USDHC2_BASE + SDHC_PRESENT_STATE) &
                        SDHC_DATA_TRANSFER_STATE, ==, 0);
        g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
        g_assert_cmphex(qtest_readb(qts, RAM_BASE + 0x200), ==, 0xa5);

        response = came_xts7_sdio_data_command(qts,
            SDIO_CMD52_WRITE | SDIO_FUNCTION1 | (0x100 << 9) | 1,
            SDIO_CMD(53), true, SDHC_CTRL_ADMA2_32);
        g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
        g_assert_cmphex(qtest_readl(qts,
                        USDHC2_BASE + SDHC_PRESENT_STATE) &
                        SDHC_DATA_TRANSFER_STATE, ==, 0);
        g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
        g_assert_cmphex(qtest_readb(qts, RAM_BASE + 0x200), ==, 0xa5);
    }

    /* Card reset restores advertised capabilities and writable bus state. */
    qtest_system_reset(qts);
    qtest_writew(qts, USDHC2_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    came_xts7_sdio_command(qts, SDIO_CMD5_OCR, SDIO_CMD(5));
    came_xts7_sdio_command(qts, 0, SDIO_CMD(3));
    came_xts7_sdio_command(qts, 1U << 16, SDIO_CMD(7));
    response = came_xts7_sdio_command(qts, 0x07 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x40);
    response = came_xts7_sdio_command(qts, 0x12 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x01);
    response = came_xts7_sdio_command(qts, 0x102 << 9, SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0x01);

    qtest_quit(qts);
}

static void test_came_xts7_sdio_uf60xx_bootstrap(void)
{
    static const struct {
        uint32_t address;
        uint16_t value;
    } clock_setup[] = {
        { 0x1f038, 0x00ff },
        { 0x1f018, 0x1fff },
        { 0x1f44a, 0x001f },
        { 0x1f008, 0x00ff },
        { 0x1f004, 0x0fff },
    };
    QTestState *qts = qtest_init("-machine came-xts7");
    uint32_t response;
    unsigned int i;

    came_xts7_sdio_prepare_function1(qts);

    for (i = 0; i < ARRAY_SIZE(clock_setup); i++) {
        uint32_t address = clock_setup[i].address;
        uint16_t value = clock_setup[i].value;

        response = came_xts7_sdio_fn1_cmd52(qts, true, address, value);
        g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                                    SDIO_R5_OUT_OF_RANGE), ==, 0);
        response = came_xts7_sdio_fn1_cmd52(qts, true, address + 1,
                                             value >> 8);
        g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                                    SDIO_R5_OUT_OF_RANGE), ==, 0);
        response = came_xts7_sdio_fn1_cmd52(qts, false, address, 0);
        g_assert_cmphex(response & 0xff, ==, value & 0xff);
        response = came_xts7_sdio_fn1_cmd52(qts, false, address + 1, 0);
        g_assert_cmphex(response & 0xff, ==, value >> 8);
    }

    /* UF60xx aliases MAILBOX2 to the SDIO HIP handshake. */
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f09a, 0x34);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f09b, 0x12);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f09a, 0);
    g_assert_cmphex(response & 0xff, ==, 0x34);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f09b, 0);
    g_assert_cmphex(response & 0xff, ==, 0x12);

    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f03a, 0xcd);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f03b, 0xab);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f03a, 0);
    g_assert_cmphex(response & 0xff, ==, 0xcd);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f03b, 0);
    g_assert_cmphex(response & 0xff, ==, 0xab);

    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f096, 0);
    g_assert_cmphex(response & 0xff, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f098, 0);
    g_assert_cmphex(response & 0xff, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f09c, 0x9a);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f09d, 0x78);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f09c, 0);
    g_assert_cmphex(response & 0xff, ==, 0x9a);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f09d, 0);
    g_assert_cmphex(response & 0xff, ==, 0x78);

    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f03c, 0x78);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f03d, 0x56);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f03c, 0);
    g_assert_cmphex(response & 0xff, ==, 0x78);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f03d, 0);
    g_assert_cmphex(response & 0xff, ==, 0x56);

    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f03e, 0);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f03e, 0xff);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);

    /* Function disable resets the firmware mailboxes used by the driver. */
    came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x02 << 9), SDIO_CMD(52));
    came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x02 << 9) | 0x02, SDIO_CMD(52));
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f09a, 0);
    g_assert_cmphex(response & 0xff, ==, 0);

    /* CCCR ABORT function reset must clear the same firmware mailboxes. */
    response = came_xts7_sdio_fn1_cmd52(qts, true, 0x1f09a, 0x5a);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x06 << 9) | 0x08, SDIO_CMD(52));
    came_xts7_sdio_prepare_function1(qts);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f09a, 0);
    g_assert_cmphex(response & 0xff, ==, 0);

    qtest_system_reset(qts);
    came_xts7_sdio_prepare_function1(qts);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f09a, 0);
    g_assert_cmphex(response & 0xff, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f03c, 0);
    g_assert_cmphex(response & 0xff, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x1f038, 0);
    g_assert_cmphex(response & 0xff, ==, 0);

    qtest_quit(qts);
}

static void test_came_xts7_sdio_window(void)
{
    QTestState *qts = qtest_init("-machine came-xts7");
    const uint8_t program_data[] = { 0x12, 0x34, 0x56, 0x78 };
    const uint8_t program_other[] = { 0x9a, 0xbc, 0xde, 0xf0 };
    const uint8_t dmem_data[] = { 0x87, 0x65, 0x43, 0x21 };
    const uint8_t logical_page_data[4][sizeof(program_data)] = {
        { 0x01, 0x23, 0x45, 0x67 },
        { 0x89, 0xab, 0xcd, 0xef },
        { 0xfe, 0xdc, 0xba, 0x98 },
        { 0x76, 0x54, 0x32, 0x10 },
    };
    const uint8_t selector_bytes[] = { 0x35, 0x12 };
    const uint8_t selector_expected[] = { 0x34, 0x12 };
    uint8_t actual[sizeof(program_data)] = { 0 };
    uint8_t page_actual[sizeof(program_data)];
    uint8_t selector_readback[sizeof(selector_bytes)] = { 0 };
    uint32_t response;
    int i;

    came_xts7_sdio_prepare_function1(qts);

    /* The driver writes 16-bit selectors through CMD52 byte accesses. */
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x1234);
    came_xts7_sdio_set_window_page(qts, 0x1f15c, 0x5678);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15a), ==,
                    0x1234);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15c), ==,
                    0x5678);

    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x1f15a, sizeof(selector_bytes), true),
        (uint8_t *)selector_bytes, sizeof(selector_bytes), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15a), ==,
                    0x1235);
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x1234);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x1f15a, sizeof(selector_readback),
                                       false),
        selector_readback, sizeof(selector_readback), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(selector_readback, sizeof(selector_readback),
                    selector_expected, sizeof(selector_expected));

    /* Program RAM page 0x1234 is zeroed until its first write. */
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), (uint8_t[sizeof(actual)]) { 0 },
                    sizeof(actual));

    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(program_data), true),
        (uint8_t *)program_data, sizeof(program_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    memset(actual, 0, sizeof(actual));
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), program_data, sizeof(program_data));
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x1235);
    memset(actual, 0xff, sizeof(actual));
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), (uint8_t[sizeof(actual)]) { 0 },
                    sizeof(actual));
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(program_other), true),
        (uint8_t *)program_other, sizeof(program_other), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x1234);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15a), ==,
                    0x1234);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), program_data, sizeof(program_data));

    /* Shared DMEM uses a distinct selector and does not alias program RAM. */
    came_xts7_sdio_set_window_page(qts, 0x1f15c, 0x1234);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x8000, sizeof(dmem_data), true),
        (uint8_t *)dmem_data, sizeof(dmem_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x8000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), dmem_data, sizeof(dmem_data));
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), program_data, sizeof(program_data));

    /* Use the captured driver map bases for program memory and shared DMEM. */
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x3800);
    came_xts7_sdio_set_window_page(qts, 0x1f15c, 0x0000);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(program_data), true),
        (uint8_t *)program_data, sizeof(program_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x8000, sizeof(dmem_data), true),
        (uint8_t *)dmem_data, sizeof(dmem_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), program_data, sizeof(program_data));
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x8000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), dmem_data, sizeof(dmem_data));

    /* The driver maps each 16 KiB range through four 4 KiB selector pages. */
    for (i = 0; i < 4; i++) {
        came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x3800 + i);
        response = came_xts7_sdio_window_transfer(qts,
            came_xts7_sdio_window_argument(0x4000,
                sizeof(logical_page_data[i]), true),
            (uint8_t *)logical_page_data[i], sizeof(logical_page_data[i]),
            true);
        g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE),
                        ==, 0);
    }
    for (i = 0; i < 4; i++) {
        came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x3800 + i);
        response = came_xts7_sdio_window_transfer(qts,
            came_xts7_sdio_window_argument(0x4000, sizeof(page_actual),
                                           false),
            page_actual, sizeof(page_actual), false);
        g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE),
                        ==, 0);
        g_assert_cmpmem(page_actual, sizeof(page_actual),
                        logical_page_data[i], sizeof(page_actual));
    }
    for (i = 0; i < 4; i++) {
        came_xts7_sdio_set_window_page(qts, 0x1f15c, i);
        response = came_xts7_sdio_window_transfer(qts,
            came_xts7_sdio_window_argument(0x8000,
                sizeof(logical_page_data[i]), true),
            (uint8_t *)logical_page_data[i], sizeof(logical_page_data[i]),
            true);
        g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE),
                        ==, 0);
    }
    for (i = 0; i < 4; i++) {
        came_xts7_sdio_set_window_page(qts, 0x1f15c, i);
        response = came_xts7_sdio_window_transfer(qts,
            came_xts7_sdio_window_argument(0x8000, sizeof(page_actual),
                                           false),
            page_actual, sizeof(page_actual), false);
        g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE),
                        ==, 0);
        g_assert_cmpmem(page_actual, sizeof(page_actual),
                        logical_page_data[i], sizeof(page_actual));
    }
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x3800);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(program_data), true),
        (uint8_t *)program_data, sizeof(program_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    came_xts7_sdio_set_window_page(qts, 0x1f15c, 0x0000);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x8000, sizeof(dmem_data), true),
        (uint8_t *)dmem_data, sizeof(dmem_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);

    /* Raw addresses outside the apertures and boundary increments reject. */
    response = came_xts7_sdio_fn1_cmd52(qts, false, 0x5000, 0);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x5000, 4, false), SDIO_CMD(53),
        false, -1);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x5000, 4, true), SDIO_CMD(53),
        true, -1);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x9000, 4, false), SDIO_CMD(53),
        false, -1);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x9000, 4, true), SDIO_CMD(53),
        true, -1);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x4ffe, 4, false), SDIO_CMD(53),
        false, -1);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x4ffe, 4, true), SDIO_CMD(53),
        true, -1);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x8ffe, 4, false), SDIO_CMD(53),
        false, -1);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);
    response = came_xts7_sdio_data_command(qts,
        came_xts7_sdio_window_argument(0x8ffe, 4, true), SDIO_CMD(53),
        true, -1);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 1);

    /* CMD0 retains the window state; a system reset clears it (policy). */
    came_xts7_sdio_command(qts, 0, SDIO_CMD(0));
    came_xts7_sdio_prepare_function1(qts);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15a), ==,
                    0x3800);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15c), ==,
                    0x0000);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), program_data, sizeof(program_data));
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x8000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), dmem_data, sizeof(dmem_data));

    qtest_system_reset(qts);
    came_xts7_sdio_prepare_function1(qts);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15a), ==, 0);
    g_assert_cmphex(came_xts7_sdio_read_window_page(qts, 0x1f15c), ==, 0);
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x3800);
    came_xts7_sdio_set_window_page(qts, 0x1f15c, 0x0000);
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), (uint8_t[sizeof(actual)]) { 0 },
                    sizeof(actual));
    response = came_xts7_sdio_window_transfer(qts,
        came_xts7_sdio_window_argument(0x8000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), (uint8_t[sizeof(actual)]) { 0 },
                    sizeof(actual));

    qtest_quit(qts);
}

static void test_came_xts7_sdio_block(void)
{
    enum { transfer_size = 4 * 512 };
    uint8_t write_data[transfer_size];
    uint8_t read_data[transfer_size] = { 0 };
    uint8_t fixed_readback[transfer_size];
    QTestState *qts = qtest_init("-machine came-xts7");
    uint32_t response;
    size_t i;

    came_xts7_sdio_prepare_function1(qts);
    /* The Unit111 driver configures 512-byte function-1 blocks. */
    response = came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x110 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x111 << 9) | 2, SDIO_CMD(52));
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_command(qts, (0x110 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 0);
    response = came_xts7_sdio_command(qts, (0x111 << 9), SDIO_CMD(52));
    g_assert_cmphex(response & 0xff, ==, 2);

    for (i = 0; i < transfer_size; i++) {
        write_data[i] = (i * 37 + 11) & 0xff;
    }

    /* sdio_writesb uses CMD53 block mode with a fixed function address. */
    came_xts7_sdio_set_window_page(qts, 0x1f15a, 0x3800);
    response = came_xts7_sdio_block_transfer(qts, 0x4000, write_data, 4,
                                              false, true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                                SDIO_R5_OUT_OF_RANGE), ==, 0);
    response = came_xts7_sdio_block_transfer(qts, 0x4000, fixed_readback, 4,
                                              false, false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_FUNCTION_NUMBER |
                                SDIO_R5_OUT_OF_RANGE), ==, 0);
    memset(read_data, write_data[transfer_size - 1], sizeof(read_data));
    g_assert_cmpmem(fixed_readback, sizeof(fixed_readback), read_data,
                    sizeof(read_data));

    /* Incrementing mode rejects a block transfer across the 4 KiB aperture. */
    response = came_xts7_sdio_block_transfer(qts, 0x4e00, read_data, 2,
                                              true, false);
    g_assert_cmphex(response & SDIO_R5_OUT_OF_RANGE, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 2);
    response = came_xts7_sdio_block_transfer(qts, 0x4e00, write_data, 2,
                                              true, true);
    g_assert_cmphex(response & SDIO_R5_ERROR, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_DATA_TRANSFER_STATE, ==, 0);
    g_assert_cmphex(qtest_readw(qts, USDHC2_BASE + SDHC_BLKCNT), ==, 2);

    qtest_quit(qts);
}

static void test_came_xts7_rtc(void)
{
    QTestState *qts = qtest_init("-machine came-xts7");
    IMXI2C i2c;
    uint8_t set_time[] = { 0x02, 0x56, 0x34, 0x12, 0x03, 0x04, 0x05, 0x26 };
    uint8_t reg = 0;
    uint8_t reset_regs[3];
    uint8_t values[7];

    imx_i2c_init(&i2c, qts, I2C2_BASE);
    i2c.parent.send(&i2c.parent, PCF8563_ADDR, &reg, 1);
    i2c.parent.recv(&i2c.parent, PCF8563_ADDR, reset_regs,
                    sizeof(reset_regs));
    g_assert_cmphex(reset_regs[0], ==, 0x08);
    g_assert_cmphex(reset_regs[1], ==, 0x00);
    g_assert_cmphex(reset_regs[2] & 0x80, ==, 0x80);

    reg = 0x09;
    i2c.parent.send(&i2c.parent, PCF8563_ADDR, &reg, 1);
    i2c.parent.recv(&i2c.parent, PCF8563_ADDR, values, 1);
    g_assert_cmphex(values[0] & 0x80, ==, 0x80);

    i2c.parent.send(&i2c.parent, PCF8563_ADDR, set_time, sizeof(set_time));
    reg = 0x02;
    i2c.parent.send(&i2c.parent, PCF8563_ADDR, &reg, 1);
    i2c.parent.recv(&i2c.parent, PCF8563_ADDR, values, sizeof(values));

    g_assert_cmphex(values[0] & 0x80, ==, 0x00);
    g_assert_cmpuint(from_bcd(values[1] & 0x7f), ==, 34);
    g_assert_cmpuint(from_bcd(values[2] & 0x3f), ==, 12);
    g_assert_cmpuint(from_bcd(values[3] & 0x3f), ==, 3);
    g_assert_cmpuint(values[4] & 0x07, ==, 4);
    g_assert_cmpuint(from_bcd(values[5] & 0x1f), ==, 5);
    g_assert_cmpuint(from_bcd(values[6]), ==, 26);

    {
        uint8_t stop[] = { 0x00, 0x20 };
        uint8_t frozen_time[] = {
            0x02, 0x10, 0x34, 0x12, 0x03, 0x04, 0x85, 0x26
        };
        uint8_t resume[] = { 0x00, 0x00 };

        i2c.parent.send(&i2c.parent, PCF8563_ADDR, stop, sizeof(stop));
        i2c.parent.send(&i2c.parent, PCF8563_ADDR, frozen_time,
                        sizeof(frozen_time));
        reg = 0x02;
        i2c.parent.send(&i2c.parent, PCF8563_ADDR, &reg, 1);
        i2c.parent.recv(&i2c.parent, PCF8563_ADDR, values, sizeof(values));
        g_assert_cmphex(values[0], ==, 0x10);
        g_assert_cmphex(values[5], ==, 0x85);
        g_assert_cmphex(values[6], ==, 0x26);
        i2c.parent.send(&i2c.parent, PCF8563_ADDR, resume, sizeof(resume));
    }

    qtest_quit(qts);
}

static void pcf8563_i2c_write(IMXI2C *i2c, uint8_t reg,
                              const uint8_t *data, size_t len)
{
    uint8_t buf[16];

    g_assert_cmpuint(len, <=, sizeof(buf) - 1);
    buf[0] = reg;
    memcpy(&buf[1], data, len);
    i2c->parent.send(&i2c->parent, PCF8563_ADDR, buf, len + 1);
}

static void pcf8563_i2c_read(IMXI2C *i2c, uint8_t reg,
                             uint8_t *data, size_t len)
{
    i2c->parent.send(&i2c->parent, PCF8563_ADDR, &reg, 1);
    i2c->parent.recv(&i2c->parent, PCF8563_ADDR, data, len);
}

static uint8_t pcf8563_read_status(IMXI2C *i2c)
{
    uint8_t status;

    pcf8563_i2c_read(i2c, 0x01, &status, 1);
    return status;
}

static void test_came_xts7_rtc_alarm(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    uint8_t alarm[4];
    uint8_t alarm_masks[] = { 0xff, 0xff, 0xff };
    uint8_t set_time[] = { 0x58, 0x34, 0x12, 0x03, 0x03, 0x04, 0x26 };
    uint8_t alarm_time[] = { 0x35, 0x13, 0x03, 0x03 };
    uint8_t value;
    uint8_t control;
    int trace_fd;
    QTestState *qts;
    IMXI2C i2c;

    trace_fd = g_file_open_tmp("came-xts7-pcf8563-alarm-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 -rtc clock=vm "
                      "-trace enable=pcf8563_send "
                      "-trace enable=pcf8563_recv "
                      "-trace enable=pcf8563_alarm_state "
                      "-trace file=%s", trace_path);
    imx_i2c_init(&i2c, qts, I2C2_BASE);
    qtest_irq_intercept_out_named(qts, PCF8563_QOM_PATH, "int_n");

    pcf8563_i2c_read(&i2c, 0x09, alarm, sizeof(alarm));
    g_assert_cmphex(alarm[0], ==, 0x80);
    g_assert_cmphex(alarm[1], ==, 0x80);
    g_assert_cmphex(alarm[2], ==, 0x80);
    g_assert_cmphex(alarm[3], ==, 0x80);

    pcf8563_i2c_write(&i2c, 0x0a, alarm_masks, sizeof(alarm_masks));
    pcf8563_i2c_read(&i2c, 0x0a, alarm, 3);
    g_assert_cmphex(alarm[0], ==, 0xbf);
    g_assert_cmphex(alarm[1], ==, 0xbf);
    g_assert_cmphex(alarm[2], ==, 0x87);

    /* Drive the line once so qtest observes its inactive high level. */
    value = 0x02;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    g_assert_true(qtest_get_irq(qts, 0));

    /* Freeze the RTC while configuring a minute alarm and calendar. */
    control = 0x20;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    pcf8563_i2c_write(&i2c, 0x02, set_time, sizeof(set_time));
    pcf8563_i2c_write(&i2c, 0x09, alarm_time, sizeof(alarm_time));
    control = 0;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);

    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0);

    /* Correct the enabled hour field; the next matching sample sets AF. */
    value = 0x12;
    pcf8563_i2c_write(&i2c, 0x0a, &value, 1);
    qtest_clock_step(qts, 1000000000LL);
    /* PCF_ALARM_MATCH: 12:35 with matching day and weekday sets sticky AF. */
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0x08);
    g_assert_false(qtest_get_irq(qts, 0));

    /* AIE gates the output without clearing the pending alarm flag. */
    value = 0x08;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0x08);
    g_assert_true(qtest_get_irq(qts, 0));
    value = 0x0a;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    g_assert_false(qtest_get_irq(qts, 0));

    /* PCF_ALARM_W0C: AF clears, but a continuing match does not relatch. */
    value = 0x02;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0);

    /* Leave the current match, then enter the next minute's match. */
    value = 0x36;
    pcf8563_i2c_write(&i2c, 0x09, &value, 1);
    qtest_clock_step(qts, 1000000000LL);
    qtest_clock_step(qts, 56000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0x08);
    g_assert_false(qtest_get_irq(qts, 0));

    /* STOP cancels sampling; resume continues against the frozen calendar. */
    value = 0x02;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    value = 0x37;
    pcf8563_i2c_write(&i2c, 0x09, &value, 1);
    control = 0x20;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    qtest_clock_step(qts, 2000000000LL);
    pcf8563_i2c_read(&i2c, 0x02, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0);
    control = 0;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    qtest_clock_step(qts, 1000000000LL);
    qtest_clock_step(qts, 58000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0x08);
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(pcf8563_read_status(&i2c), ==, 0);
    pcf8563_i2c_read(&i2c, 0x09, alarm, sizeof(alarm));
    g_assert_cmphex(alarm[0] & 0x80, ==, 0x80);
    g_assert_cmphex(alarm[1] & 0x80, ==, 0x80);
    g_assert_cmphex(alarm[2] & 0x80, ==, 0x80);
    g_assert_cmphex(alarm[3] & 0x80, ==, 0x80);
    g_assert_cmphex(alarm[0] & 0x7f, ==, 0x37);
    g_assert_cmphex(alarm[1] & 0x3f, ==, 0x12);
    g_assert_cmphex(alarm[2] & 0x3f, ==, 0x03);
    g_assert_cmphex(alarm[3] & 0x07, ==, 0x03);
    g_assert_true(qtest_get_irq(qts, 0));

    /* A timer match also asserts INT when AIE was enabled before the match. */
    control = 0x20;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    pcf8563_i2c_write(&i2c, 0x02, set_time, sizeof(set_time));
    value = 0x35;
    pcf8563_i2c_write(&i2c, 0x09, &value, 1);
    value = 0x02;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    control = 0;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    qtest_clock_step(qts, 2000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0x08);
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "pcf8563_send"), >, 0);
    g_assert_cmpuint(count_trace_events(trace, "pcf8563_recv"), >, 0);
    g_assert_cmpuint(count_trace_events(trace, "pcf8563_alarm_state"), >=, 4);
    g_assert_nonnull(strstr(trace, "matched 1"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_rtc_timer(void)
{
    static const struct {
        uint8_t td;
        int64_t period_ns;
    } rates[] = {
        { 0, 244141 },
        { 1, 15625000 },
        { 2, 1000000000LL },
        { 3, 60000000000LL },
    };
    gchar *trace_path = NULL;
    gchar *trace;
    uint8_t set_time[] = { 0x58, 0x34, 0x12, 0x03, 0x03, 0x04, 0x26 };
    uint8_t alarm[] = { 0x35, 0x80, 0x80, 0x80 };
    uint8_t value;
    uint8_t control;
    int trace_fd;
    size_t i;
    QTestState *qts;
    IMXI2C i2c;

    trace_fd = g_file_open_tmp("came-xts7-pcf8563-timer-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 -rtc clock=vm "
                      "-trace enable=pcf8563_send "
                      "-trace enable=pcf8563_recv "
                      "-trace enable=pcf8563_timer_state "
                      "-trace file=%s", trace_path);
    imx_i2c_init(&i2c, qts, I2C2_BASE);
    qtest_irq_intercept_out_named(qts, PCF8563_QOM_PATH, "int_n");

    pcf8563_i2c_read(&i2c, 0x0e, &value, 1);
    g_assert_cmphex(value, ==, 0x03);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    g_assert_cmphex(pcf8563_read_status(&i2c), ==, 0);

    /* A loaded value does not count while TE is clear. */
    value = 2;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    qtest_clock_step(qts, 1000000000LL);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 2);

    /* PCF_TIMER_TICK/EXPIRE: each TD is checked just before and at its edge. */
    for (i = 0; i < ARRAY_SIZE(rates); i++) {
        value = 0x01;
        pcf8563_i2c_write(&i2c, 0x01, &value, 1);
        value = 1;
        pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
        control = 0x80 | rates[i].td;
        pcf8563_i2c_write(&i2c, 0x0e, &control, 1);
        qtest_clock_step(qts, rates[i].period_ns - 1);
        pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
        g_assert_cmphex(value, ==, 1);
        g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0);
        qtest_clock_step(qts, 1);
        pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
        g_assert_cmphex(value, ==, 0);
        g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0x04);
        g_assert_false(qtest_get_irq(qts, 0));
    }

    /* PCF_TIMER_TF_W0C: clear TF while preserving the TIE enable. */
    value = 0x01;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    g_assert_cmphex(pcf8563_read_status(&i2c), ==, 0x01);
    g_assert_true(qtest_get_irq(qts, 0));

    /* TE disable freezes the count; enabling resumes it. */
    value = 3;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    control = 0x82;
    pcf8563_i2c_write(&i2c, 0x0e, &control, 1);
    qtest_clock_step(qts, 1000000000LL);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 2);
    control = 0x02;
    pcf8563_i2c_write(&i2c, 0x0e, &control, 1);
    qtest_clock_step(qts, 5000000000LL);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 2);
    control = 0x82;
    pcf8563_i2c_write(&i2c, 0x0e, &control, 1);
    qtest_clock_step(qts, 2000000000LL);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 0);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0x04);

    /* Writing Timer during operation reloads the current count. */
    value = 0x01;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    value = 2;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    qtest_clock_step(qts, 1000000000LL);
    value = 1;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0x04);

    /* PCF_TIMER_STOP/RESUME preserve the current value while STOP is set. */
    value = 0x01;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    value = 2;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    control = 0x20;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    qtest_clock_step(qts, 3000000000LL);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 2);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0);
    control = 0;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    qtest_clock_step(qts, 2000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0x04);

    /* PCF_TIMER_IRQ_PULSE: TF remains set after the Table 7 output pulse. */
    value = 0x11;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    value = 1;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0x04);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 15624999);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 1);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0x04);

    /* A latched alarm continues to hold INT after the timer pulse ends. */
    control = 0x20;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    pcf8563_i2c_write(&i2c, 0x02, set_time, sizeof(set_time));
    pcf8563_i2c_write(&i2c, 0x09, alarm, sizeof(alarm));
    value = 0x02;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    control = 0;
    pcf8563_i2c_write(&i2c, 0x00, &control, 1);
    qtest_clock_step(qts, 2000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x08, ==, 0x08);
    g_assert_false(qtest_get_irq(qts, 0));
    value = 0x1b;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    value = 1;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    qtest_clock_step(qts, 1000000000LL);
    qtest_clock_step(qts, 15625000);
    g_assert_false(qtest_get_irq(qts, 0));
    value = 0x17;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    g_assert_true(qtest_get_irq(qts, 0));

    /* Reset stops the countdown, resets control/status, and preserves Timer. */
    value = 0x01;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    value = 5;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    control = 0x82;
    pcf8563_i2c_write(&i2c, 0x0e, &control, 1);
    qtest_clock_step(qts, 1000000000LL);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    pcf8563_i2c_read(&i2c, 0x0e, &value, 1);
    g_assert_cmphex(value, ==, 0x03);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 4);
    g_assert_cmphex(pcf8563_read_status(&i2c), ==, 0);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 5000000000LL);
    pcf8563_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 4);

    /* Reset during a live TI_TP pulse cancels the output immediately. */
    value = 0x11;
    pcf8563_i2c_write(&i2c, 0x01, &value, 1);
    value = 1;
    pcf8563_i2c_write(&i2c, 0x0f, &value, 1);
    control = 0x82;
    pcf8563_i2c_write(&i2c, 0x0e, &control, 1);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&i2c) & 0x04, ==, 0x04);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(pcf8563_read_status(&i2c), ==, 0);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 15625000);
    g_assert_true(qtest_get_irq(qts, 0));

    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "pcf8563_send"), >, 0);
    g_assert_cmpuint(count_trace_events(trace, "pcf8563_recv"), >, 0);
    g_assert_cmpuint(count_trace_events(trace, "pcf8563_timer_state"), >, 10);
    g_assert_nonnull(strstr(trace, "pulse 1"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void came_xts7_wait_migration_complete(QTestState *qts)
{
    gint64 deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;

    for (;;) {
        QDict *response = qtest_qmp_assert_success_ref(
            qts, "{ 'execute': 'query-migrate' }");
        const char *status = qdict_get_try_str(response, "status");

        g_assert_nonnull(status);
        if (g_str_equal(status, "completed")) {
            qobject_unref(response);
            return;
        }
        g_assert_false(g_str_equal(status, "failed"));
        qobject_unref(response);
        g_assert_cmpint(g_get_monotonic_time(), <, deadline);
        g_usleep(1000);
    }
}

static void came_xts7_expect_incoming_failure(const char *uri,
                                              const char *reason)
{
    const char *qemu = g_getenv("QTEST_QEMU_BINARY");
    gchar *stderr_output = NULL;
    gchar *stdout_output = NULL;
    gchar **argv = g_new0(gchar *, 14);
    gint wait_status;
    GError *error = NULL;

    g_assert_nonnull(qemu);
    argv[0] = g_strdup(qemu);
    argv[1] = g_strdup("-machine");
    argv[2] = g_strdup("came-xts7");
    argv[3] = g_strdup("-m");
    argv[4] = g_strdup("16M");
    argv[5] = g_strdup("-incoming");
    argv[6] = g_strdup(uri);
    argv[7] = g_strdup("-global");
    argv[8] = g_strdup("at24c-eeprom.writable=false");
    argv[9] = g_strdup("-accel");
    argv[10] = g_strdup("qtest");
    argv[11] = g_strdup("-display");
    argv[12] = g_strdup("none");
    g_assert_true(g_spawn_sync(NULL, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL,
                               &stdout_output, &stderr_output, &wait_status,
                               &error));
    g_assert_no_error(error);
    g_assert_false(g_spawn_check_exit_status(wait_status, &error));
    g_assert_nonnull(error);
    g_clear_error(&error);
    g_test_message("incoming migration stderr: %s", stderr_output);
    g_assert_nonnull(strstr(stderr_output, reason));

    g_free(stdout_output);
    g_free(stderr_output);
    g_strfreev(argv);
}

static void pcf8563_migrate(QTestState *src, QTestState *dst,
                            const char *uri)
{
    qtest_qmp_assert_success(src,
                             "{ 'execute': 'migrate',"
                             " 'arguments': { 'uri': %s } }", uri);
    qtest_qmp_eventwait(src, "STOP");
    came_xts7_wait_migration_complete(src);
    qtest_qmp_assert_success(dst,
                             "{ 'execute': 'migrate-incoming',"
                             " 'arguments': { 'uri': %s } }", uri);
    qtest_qmp_eventwait(dst, "RESUME");
}

static void test_came_xts7_emmc_auto_cmd23_migration(void)
{
    gchar *emmc_image = create_test_emmc_image();
    gchar *migration_path = NULL;
    gchar *uri;
    uint8_t data[2 * 512];
    uint32_t status;
    int fd = g_file_open_tmp("came-xts7-emmc-migration-XXXXXX",
                             &migration_path, NULL);
    QTestState *src;
    QTestState *dst;
    size_t i;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(migration_path);
    uri = g_strdup_printf("file:%s", migration_path);
    src = qtest_initf("-machine came-xts7 "
                      "-drive file=%s,format=raw,if=sd,index=2", emmc_image);
    dst = qtest_initf("-machine came-xts7 "
                      "-drive file=%s,format=raw,if=sd,index=2 "
                      "-incoming defer", emmc_image);

    qtest_writew(src, USDHC3_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    came_xts7_mmc_command(src, 0x40ff8080, MMC_CMD(1));
    came_xts7_mmc_command(src, 0, MMC_CMD(2));
    came_xts7_mmc_command(src, 1U << 16, MMC_CMD(3));
    came_xts7_mmc_command(src, 1U << 16, MMC_CMD(7));
    qtest_writew(src, USDHC3_BASE + SDHC_BLKSIZE, 512);
    qtest_writew(src, USDHC3_BASE + SDHC_BLKCNT, 2);
    qtest_writel(src, USDHC3_BASE + SDHC_ARGUMENT2, 2);
    qtest_writel(src, USDHC3_BASE + SDHC_MIX_CTRL,
                 ESDHC_MIX_CTRL_AC23EN | SDHC_TRNS_READ |
                 SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI);

    pcf8563_migrate(src, dst, uri);

    g_assert_cmphex(qtest_readl(dst, USDHC3_BASE + SDHC_ARGUMENT2), ==, 2);
    g_assert_cmphex(qtest_readl(dst, USDHC3_BASE + SDHC_MIX_CTRL), ==,
                    ESDHC_MIX_CTRL_AC23EN | SDHC_TRNS_READ |
                    SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI);
    g_assert_cmphex(qtest_readw(dst, USDHC3_BASE + SDHC_TRNMOD), ==,
                    SDHC_TRNS_ACMD23 | SDHC_TRNS_READ |
                    SDHC_TRNS_BLK_CNT_EN | SDHC_TRNS_MULTI);

    came_xts7_mmc_command(dst, 0, MMC_CMD(18) | SDHC_CMD_DATA_PRESENT);
    for (i = 0; i < sizeof(data); i += sizeof(uint32_t)) {
        stl_le_p(data + i, qtest_readl(dst, USDHC3_BASE + SDHC_BDATA));
    }
    for (i = 0; i < sizeof(data); i++) {
        g_assert_cmphex(data[i], ==,
                        came_xts7_emmc_test_marker(2, i / 512));
    }
    qtest_writel(dst, USDHC3_BASE + SDHC_MIX_CTRL, 0);
    status = came_xts7_mmc_command(dst, 1U << 16, MMC_CMD(13));
    g_assert_cmpuint((status >> SD_R1_CURRENT_STATE_SHIFT) &
                     SD_R1_CURRENT_STATE_MASK, ==, SD_STATE_TRANSFER);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(emmc_image);
    unlink(migration_path);
    g_free(uri);
    g_free(migration_path);
    g_free(emmc_image);
}

static void test_came_xts7_anatop_usb_plls(void)
{
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M");
    uint32_t powered = (1U << 13) | ANATOP_PLL3_POWER | (1U << 6);

    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL3_CTRL), ==,
                    ANATOP_USB_PLL_RESET);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL7_CTRL), ==,
                    ANATOP_USB_PLL_RESET);

    /* USB PLL POWER is active high and LOCK is read-only synthesized state. */
    qtest_writel(qts, ANATOP_PLL3_CTRL, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL3_CTRL), ==,
                    ANATOP_PLL_LOCK | ANATOP_USB_PLL_WRITABLE);
    qtest_writel(qts, ANATOP_PLL3_CTRL, 1U << 13);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL3_CTRL), ==, 1U << 13);
    qtest_writel(qts, ANATOP_PLL3_CTRL, powered);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL3_CTRL), ==,
                    ANATOP_PLL_LOCK | powered);

    /* The second USB PLL has independent state. */
    qtest_writel(qts, ANATOP_PLL7_CTRL, 1U << 6);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL7_CTRL), ==, 1U << 6);
    qtest_writel(qts, ANATOP_PLL7_CTRL,
                 ANATOP_PLL3_POWER | (1U << 6));
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL7_CTRL), ==,
                    ANATOP_PLL_LOCK | ANATOP_PLL3_POWER | (1U << 6));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL3_CTRL), ==,
                    ANATOP_USB_PLL_RESET);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL7_CTRL), ==,
                    ANATOP_USB_PLL_RESET);
    qtest_quit(qts);
}

static void test_came_xts7_anatop_usb_plls_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-anatop-usb-pll-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, ANATOP_PLL3_CTRL,
                 (1U << 13) | ANATOP_PLL3_POWER | (1U << 6));
    qtest_writel(src, ANATOP_PLL7_CTRL, (1U << 13) | (1U << 6));
    pcf8563_migrate(src, dst, uri);

    g_assert_cmphex(qtest_readl(dst, ANATOP_PLL3_CTRL), ==,
                    ANATOP_PLL_LOCK | (1U << 13) |
                    ANATOP_PLL3_POWER | (1U << 6));
    g_assert_cmphex(qtest_readl(dst, ANATOP_PLL7_CTRL), ==,
                    (1U << 13) | (1U << 6));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static uint64_t pcf8563_clkout_period(QTestState *qts)
{
    QDict *response = qtest_qmp(qts,
        "{ 'execute': 'qom-get', 'arguments': { 'path': %s,"
        " 'property': %s } }", PCF8563_QOM_PATH "/clkout",
        "qtest-clock-period");
    uint64_t period;

    g_assert_false(qdict_haskey(response, "error"));
    period = qdict_get_int(response, "return");
    qobject_unref(response);
    return period;
}

static void test_came_xts7_rtc_clkout(void)
{
    static const uint8_t controls[] = { 0x80, 0x81, 0x82, 0x83 };
    static const uint32_t rates[] = { 32768, 1024, 32, 1 };
    gchar *trace_path = NULL;
    gchar *migration_path = NULL;
    gchar *uri;
    gchar *trace;
    uint8_t value;
    int trace_fd;
    int migration_fd;
    QTestState *src;
    QTestState *dst;
    IMXI2C src_i2c;
    IMXI2C dst_i2c;
    size_t i;

    trace_fd = g_file_open_tmp("came-xts7-clkout-trace-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    src = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=pcf8563_clkout_state "
                      "-trace file=%s", trace_path);

    migration_fd = g_file_open_tmp("came-xts7-clkout-migration-XXXXXX",
                                   &migration_path, NULL);
    g_assert_cmpint(migration_fd, >=, 0);
    close(migration_fd);
    unlink(migration_path);
    uri = g_strdup_printf("file:%s", migration_path);
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    imx_i2c_init(&src_i2c, src, I2C2_BASE);
    imx_i2c_init(&dst_i2c, dst, I2C2_BASE);

    pcf8563_i2c_read(&src_i2c, 0x0d, &value, 1);
    g_assert_cmphex(value, ==, 0x80);
    g_assert_cmpuint(pcf8563_clkout_period(src), ==,
                     CLOCK_PERIOD_FROM_HZ(32768));
    for (i = 0; i < ARRAY_SIZE(controls); i++) {
        pcf8563_i2c_write(&src_i2c, 0x0d, &controls[i], 1);
        pcf8563_i2c_read(&src_i2c, 0x0d, &value, 1);
        g_assert_cmphex(value, ==, controls[i]);
        g_assert_cmpuint(pcf8563_clkout_period(src), ==,
                         CLOCK_PERIOD_FROM_HZ(rates[i]));
    }

    value = 0xff;
    pcf8563_i2c_write(&src_i2c, 0x0d, &value, 1);
    pcf8563_i2c_read(&src_i2c, 0x0d, &value, 1);
    g_assert_cmphex(value, ==, 0x83);
    g_assert_cmpuint(pcf8563_clkout_period(src), ==, CLOCK_PERIOD_FROM_HZ(1));

    value = 0x03;
    pcf8563_i2c_write(&src_i2c, 0x0d, &value, 1);
    pcf8563_i2c_read(&src_i2c, 0x0d, &value, 1);
    g_assert_cmphex(value, ==, 0x03);
    g_assert_cmpuint(pcf8563_clkout_period(src), ==, 0);

    for (i = 0; i < ARRAY_SIZE(controls); i++) {
        uint64_t expected = i ? 0 : CLOCK_PERIOD_FROM_HZ(rates[i]);

        pcf8563_i2c_write(&src_i2c, 0x0d, &controls[i], 1);
        value = 0x20;
        pcf8563_i2c_write(&src_i2c, 0x00, &value, 1);
        g_assert_cmpuint(pcf8563_clkout_period(src), ==, expected);
        pcf8563_i2c_write(&src_i2c, 0x0d, &controls[i], 1);
        g_assert_cmpuint(pcf8563_clkout_period(src), ==, expected);
        value = 0;
        pcf8563_i2c_write(&src_i2c, 0x00, &value, 1);
        g_assert_cmpuint(pcf8563_clkout_period(src), ==,
                         CLOCK_PERIOD_FROM_HZ(rates[i]));
    }

    value = 0x82;
    pcf8563_i2c_write(&src_i2c, 0x0d, &value, 1);
    value = 0x20;
    pcf8563_i2c_write(&src_i2c, 0x00, &value, 1);
    g_assert_cmpuint(pcf8563_clkout_period(src), ==, 0);
    pcf8563_migrate(src, dst, uri);
    pcf8563_i2c_read(&dst_i2c, 0x0d, &value, 1);
    g_assert_cmphex(value, ==, 0x82);
    g_assert_cmpuint(pcf8563_clkout_period(dst), ==, 0);
    value = 0;
    pcf8563_i2c_write(&dst_i2c, 0x00, &value, 1);
    g_assert_cmpuint(pcf8563_clkout_period(dst), ==, CLOCK_PERIOD_FROM_HZ(32));

    qtest_qmp_assert_success(dst, "{ 'execute': 'system_reset' }");
    pcf8563_i2c_read(&dst_i2c, 0x0d, &value, 1);
    g_assert_cmphex(value, ==, 0x80);
    g_assert_cmpuint(pcf8563_clkout_period(dst), ==,
                     CLOCK_PERIOD_FROM_HZ(32768));

    qtest_quit(dst);
    qtest_quit(src);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "frequency 1024 Hz"));
    g_assert_nonnull(strstr(trace, "frequency 0 Hz"));
    g_free(trace);
    unlink(trace_path);
    unlink(migration_path);
    g_free(trace_path);
    g_free(migration_path);
    g_free(uri);
}

static void test_came_xts7_rtc_timer_migration_countdown(void)
{
    gchar *path = NULL;
    gchar *uri;
    uint8_t value;
    uint8_t control;
    int fd;
    QTestState *src;
    QTestState *dst;
    IMXI2C src_i2c;
    IMXI2C dst_i2c;

    fd = g_file_open_tmp("came-xts7-timer-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M -rtc clock=vm");
    dst = qtest_initf("-machine came-xts7 -m 16M -rtc clock=vm "
                      "-incoming defer");
    imx_i2c_init(&src_i2c, src, I2C2_BASE);
    imx_i2c_init(&dst_i2c, dst, I2C2_BASE);
    qtest_irq_intercept_out_named(dst, PCF8563_QOM_PATH, "int_n");

    value = 0x01;
    pcf8563_i2c_write(&src_i2c, 0x01, &value, 1);
    value = 3;
    pcf8563_i2c_write(&src_i2c, 0x0f, &value, 1);
    control = 0x82;
    pcf8563_i2c_write(&src_i2c, 0x0e, &control, 1);
    qtest_clock_step(src, 1000000000LL);
    qtest_clock_step(src, 500000000LL);
    pcf8563_i2c_read(&src_i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 2);

    pcf8563_migrate(src, dst, uri);
    pcf8563_i2c_read(&dst_i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 2);
    g_assert_cmphex(pcf8563_read_status(&dst_i2c) & 0x04, ==, 0);
    g_assert_true(qtest_get_irq(dst, 0));

    /* The half-second remainder survives migration with the count. */
    qtest_clock_step(dst, 499999999);
    pcf8563_i2c_read(&dst_i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 2);
    qtest_clock_step(dst, 1);
    pcf8563_i2c_read(&dst_i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 1);
    qtest_clock_step(dst, 1000000000LL);
    g_assert_cmphex(pcf8563_read_status(&dst_i2c) & 0x04, ==, 0x04);
    g_assert_false(qtest_get_irq(dst, 0));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_rtc_timer_migration_pulse(void)
{
    gchar *path = NULL;
    gchar *uri;
    uint8_t value;
    uint8_t control;
    int fd;
    QTestState *src;
    QTestState *dst;
    IMXI2C src_i2c;
    IMXI2C dst_i2c;

    fd = g_file_open_tmp("came-xts7-pulse-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M -rtc clock=vm");
    dst = qtest_initf("-machine came-xts7 -m 16M -rtc clock=vm "
                      "-incoming defer");
    imx_i2c_init(&src_i2c, src, I2C2_BASE);
    imx_i2c_init(&dst_i2c, dst, I2C2_BASE);
    qtest_irq_intercept_out_named(dst, PCF8563_QOM_PATH, "int_n");

    value = 0x11;
    pcf8563_i2c_write(&src_i2c, 0x01, &value, 1);
    value = 1;
    pcf8563_i2c_write(&src_i2c, 0x0f, &value, 1);
    control = 0x82;
    pcf8563_i2c_write(&src_i2c, 0x0e, &control, 1);
    qtest_clock_step(src, 1000000000LL);
    qtest_clock_step(src, 5000000);
    g_assert_cmphex(pcf8563_read_status(&src_i2c) & 0x04, ==, 0x04);
    g_assert_false(qtest_get_irq(src, 0));

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(pcf8563_read_status(&dst_i2c) & 0x04, ==, 0x04);
    g_assert_false(qtest_get_irq(dst, 0));

    /* The active pulse retains its remaining width across migration. */
    qtest_clock_step(dst, 10624999);
    g_assert_false(qtest_get_irq(dst, 0));
    qtest_clock_step(dst, 1);
    g_assert_true(qtest_get_irq(dst, 0));
    g_assert_cmphex(pcf8563_read_status(&dst_i2c) & 0x04, ==, 0x04);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static uint64_t imx7_snvs_read_counter(QTestState *qts, hwaddr base)
{
    uint64_t high = qtest_readl(qts, base + SNVS_LPSRTCMR) & 0x7fff;
    uint64_t low = qtest_readl(qts, base + SNVS_LPSRTCLR);

    return (high << 32) | low;
}

static void test_came_xts7_snvs_rtc(void)
{
    QTestState *qts = qtest_initf("-M came-xts7 -rtc clock=vm "
                                  "-d guest_errors");
    uint64_t count;

    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");

    /* The Came instance follows the target's uptime-like SNVS rtc1. */
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPCR), ==,
                    SNVS_LPCR_DP_EN);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPSR), ==, 0);
    g_assert_cmphex(imx7_snvs_read_counter(qts, SNVS_BASE), ==, 0);
    g_assert_false(qtest_get_irq(qts, SNVS_ALARM_IRQ));

    qtest_writel(qts, SNVS_BASE + SNVS_LPPGDR, 0x41736166);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPPGDR), ==,
                    0x41736166);

    /* SRTC_ENV advances at 32768 Hz; clearing it freezes both halves. */
    qtest_writel(qts, SNVS_BASE + SNVS_LPCR,
                 SNVS_LPCR_SRTC_ENV | SNVS_LPCR_DP_EN);
    qtest_clock_step(qts, 1000000000LL);
    count = imx7_snvs_read_counter(qts, SNVS_BASE);
    g_assert_cmphex(count, ==, SNVS_RTC_FREQ);

    qtest_writel(qts, SNVS_BASE + SNVS_LPCR, SNVS_LPCR_DP_EN);
    qtest_clock_step(qts, 2000000000LL);
    g_assert_cmphex(imx7_snvs_read_counter(qts, SNVS_BASE), ==, count);

    /* Linux set_time writes the low half, then the upper 15 counter bits. */
    qtest_writel(qts, SNVS_BASE + SNVS_LPSRTCLR, 10U << 15);
    qtest_writel(qts, SNVS_BASE + SNVS_LPSRTCMR, 0);
    g_assert_cmphex(imx7_snvs_read_counter(qts, SNVS_BASE), ==, 10U << 15);
    qtest_writel(qts, SNVS_BASE + SNVS_LPCR,
                 SNVS_LPCR_SRTC_ENV | SNVS_LPCR_DP_EN);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(imx7_snvs_read_counter(qts, SNVS_BASE), ==, 11U << 15);

    /* A programmed alarm remains idle until the driver enables LPTA_EN. */
    qtest_writel(qts, SNVS_BASE + SNVS_LPTAR, 12);
    qtest_writel(qts, SNVS_BASE + SNVS_LPSR, SNVS_LPSR_LPTA);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPSR), ==, 0);
    g_assert_false(qtest_get_irq(qts, SNVS_ALARM_IRQ));

    /* Driver flow: disable, program, W1C, enable, then take the alarm IRQ. */
    qtest_writel(qts, SNVS_BASE + SNVS_LPTAR, 14);
    qtest_writel(qts, SNVS_BASE + SNVS_LPSR, SNVS_LPSR_LPTA);
    qtest_writel(qts, SNVS_BASE + SNVS_LPCR,
                 SNVS_LPCR_SRTC_ENV | SNVS_LPCR_LPTA_EN |
                 SNVS_LPCR_LPWUI_EN | SNVS_LPCR_DP_EN);
    qtest_clock_step(qts, 2000000000LL);
    g_assert_cmphex(imx7_snvs_read_counter(qts, SNVS_BASE) >> 15, ==, 14);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPSR), ==,
                    SNVS_LPSR_LPTA);
    g_assert_true(qtest_get_irq(qts, SNVS_ALARM_IRQ));

    qtest_writel(qts, SNVS_BASE + SNVS_LPCR,
                 SNVS_LPCR_SRTC_ENV | SNVS_LPCR_DP_EN);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPSR), ==,
                    SNVS_LPSR_LPTA);
    g_assert_false(qtest_get_irq(qts, SNVS_ALARM_IRQ));
    qtest_writel(qts, SNVS_BASE + SNVS_LPSR, SNVS_LPSR_LPTA);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPSR), ==, 0);
    g_assert_false(qtest_get_irq(qts, SNVS_ALARM_IRQ));

    /* Upper bits outside the documented 15-bit high half are ignored. */
    qtest_writel(qts, SNVS_BASE + SNVS_LPCR, 0);
    qtest_writel(qts, SNVS_BASE + SNVS_LPSRTCMR, 0x8001);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPSRTCMR), ==, 1);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + 0x06c), ==, 0);

    count = imx7_snvs_read_counter(qts, SNVS_BASE);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPCR), ==,
                    SNVS_LPCR_DP_EN);
    g_assert_cmphex(qtest_readl(qts, SNVS_BASE + SNVS_LPSR), ==, 0);
    g_assert_cmphex(imx7_snvs_read_counter(qts, SNVS_BASE), ==, count);
    g_assert_false(qtest_get_irq(qts, SNVS_ALARM_IRQ));

    qtest_quit(qts);
}

static void test_came_xts7_snvs_generic_defaults(void)
{
    QTestState *qts = qtest_initf("-M mcimx7d-sabre -rtc clock=vm");
    uint64_t count = imx7_snvs_read_counter(qts, IMX7_SNVS_BASE);
    int64_t seconds_delta = (int64_t)(count >> 15) - time(NULL);

    /* Generic instances keep the host-time origin and LPCR zero policy. */
    g_assert_cmphex(qtest_readl(qts, IMX7_SNVS_BASE + SNVS_LPCR), ==, 0);
    if (seconds_delta < 0) {
        seconds_delta = -seconds_delta;
    }
    g_assert_cmpint(seconds_delta, <=, 5);

    qtest_writel(qts, IMX7_SNVS_BASE + SNVS_LPCR, SNVS_LPCR_SRTC_ENV);
    qtest_clock_step(qts, 1000000000LL);
    g_assert_cmphex(imx7_snvs_read_counter(qts, IMX7_SNVS_BASE), ==,
                    count + SNVS_RTC_FREQ);

    qtest_writel(qts, IMX7_SNVS_BASE + SNVS_LPCR, 0);
    count = imx7_snvs_read_counter(qts, IMX7_SNVS_BASE);
    qtest_clock_step(qts, 2000000000LL);
    g_assert_cmphex(imx7_snvs_read_counter(qts, IMX7_SNVS_BASE), ==, count);

    qtest_quit(qts);
}

static void came_xts7_eeprom_seed(uint8_t image[128])
{
    static const uint8_t captured_prefix[] = {
        0x01, 0x00, 0x13, 0xff, 0x4c, 0x00, 0x61, 0xdd,
        0x17, 0x09, 0x1a,
    };

    memset(image, 0xff, 128);
    memcpy(image, captured_prefix, sizeof(captured_prefix));
}

static void came_xts7_eeprom_read(IMXI2C *i2c, uint8_t image[128])
{
    uint8_t pointer = 0;

    i2c->parent.send(&i2c->parent, AT24C01_ADDR, &pointer, 1);
    i2c->parent.recv(&i2c->parent, AT24C01_ADDR, image, 128);
}

static void came_xts7_eeprom_address_expect_nack(IMXI2C *i2c, bool read)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX | I2CR_TXAK;
    uint8_t status;

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    g_assert_cmphex(qtest_readb(qts, i2c->addr + I2SR_ADDR) & I2SR_IBB,
                    !=, 0);
    qtest_writeb(qts, i2c->addr + I2DR_ADDR,
                 (AT24C01_ADDR << 1) | read);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, ==, 0);
    g_assert_cmphex(status & I2SR_RXAK, !=, 0);

    control &= ~(I2CR_MSTA | I2CR_MTX);
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    g_assert_cmphex(qtest_readb(qts, i2c->addr + I2SR_ADDR) & I2SR_IBB,
                    ==, 0);
}

static void came_xts7_eeprom_address_expect_ack(IMXI2C *i2c)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX | I2CR_TXAK;
    uint8_t status;

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    qtest_writeb(qts, i2c->addr + I2DR_ADDR, AT24C01_ADDR << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, !=, 0);
    g_assert_cmphex(status & I2SR_RXAK, ==, 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);

    control &= ~(I2CR_MSTA | I2CR_MTX);
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    g_assert_cmphex(qtest_readb(qts, i2c->addr + I2SR_ADDR) & I2SR_IBB,
                    ==, 0);
}

static void came_xts7_eeprom_write_repeated_start(IMXI2C *i2c,
                                                   uint8_t offset,
                                                   uint8_t value)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX | I2CR_TXAK;
    uint8_t status;
    uint8_t bytes[] = { offset, value };
    size_t i;

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    qtest_writeb(qts, i2c->addr + I2DR_ADDR, AT24C01_ADDR << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, !=, 0);
    g_assert_cmphex(status & I2SR_RXAK, ==, 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);

    for (i = 0; i < ARRAY_SIZE(bytes); i++) {
        qtest_writeb(qts, i2c->addr + I2DR_ADDR, bytes[i]);
        status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
        g_assert_cmphex(status & I2SR_IIF, !=, 0);
        g_assert_cmphex(status & I2SR_RXAK, ==, 0);
        qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);
    }

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control | I2CR_RSTA);
    qtest_writeb(qts, i2c->addr + I2DR_ADDR, (AT24C01_ADDR << 1) | 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, !=, 0);
    g_assert_cmphex(status & I2SR_RXAK, ==, 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);

    control &= ~(I2CR_MSTA | I2CR_MTX);
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    g_assert_cmphex(qtest_readb(qts, i2c->addr + I2SR_ADDR) & I2SR_IBB,
                    ==, 0);
}

static void came_xts7_eeprom_restart_to_rtc(IMXI2C *i2c,
                                             uint8_t offset,
                                             uint8_t value)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX | I2CR_TXAK;
    uint8_t status;
    uint8_t bytes[] = { offset, value };
    uint8_t rtc_bytes[] = { 0x02, 0x25 };
    uint8_t rtc_seconds;
    size_t i;

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    qtest_writeb(qts, i2c->addr + I2DR_ADDR, AT24C01_ADDR << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_RXAK, ==, 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);
    for (i = 0; i < ARRAY_SIZE(bytes); i++) {
        qtest_writeb(qts, i2c->addr + I2DR_ADDR, bytes[i]);
        status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
        g_assert_cmphex(status & I2SR_RXAK, ==, 0);
        qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);
    }

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control | I2CR_RSTA);
    qtest_writeb(qts, i2c->addr + I2DR_ADDR, PCF8563_ADDR << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, !=, 0);
    g_assert_cmphex(status & I2SR_RXAK, ==, 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);
    for (i = 0; i < ARRAY_SIZE(rtc_bytes); i++) {
        qtest_writeb(qts, i2c->addr + I2DR_ADDR, rtc_bytes[i]);
        status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
        g_assert_cmphex(status & I2SR_RXAK, ==, 0);
        qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);
    }

    control &= ~(I2CR_MSTA | I2CR_MTX);
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    g_assert_cmphex(qtest_readb(qts, i2c->addr + I2SR_ADDR) & I2SR_IBB,
                    ==, 0);

    pcf8563_i2c_read(i2c, 0x02, &rtc_seconds, 1);
    g_assert_cmphex(rtc_seconds, ==, 0x25);
}

static void test_came_xts7_eeprom(void)
{
    QTestState *qts = qtest_init("-machine came-xts7");
    IMXI2C i2c;
    uint8_t expected[128];
    uint8_t actual[128];
    uint8_t pointer;
    uint8_t write[] = { 0x10, 0xa5 };
    uint8_t page_write[] = { 0x0f, 0x31, 0x42, 0x53 };
    static const uint8_t page_addresses[] = { 0x0f, 0x00, 0x01, 0x10 };
    static const uint8_t page_values[] = { 0x31, 0x42, 0x53, 0xa5 };
    uint8_t value;
    unsigned i;

    came_xts7_eeprom_seed(expected);
    imx_i2c_init(&i2c, qts, I2C2_BASE);

    /* Read the entire captured 24C01 image through the i.MX6 I2C2 MMIO path. */
    came_xts7_eeprom_read(&i2c, actual);
    g_assert_cmpmem(actual, sizeof(actual), expected, sizeof(expected));

    /* The generic AT24 model remains writable. */
    i2c.parent.send(&i2c.parent, AT24C01_ADDR, write, sizeof(write));
    came_xts7_eeprom_address_expect_nack(&i2c, false);
    came_xts7_eeprom_address_expect_nack(&i2c, true);
    qtest_clock_step(qts, 4999999);
    came_xts7_eeprom_address_expect_nack(&i2c, false);
    qtest_clock_step(qts, 1);
    pointer = write[0];
    i2c.parent.send(&i2c.parent, AT24C01_ADDR, &pointer, 1);
    i2c.parent.recv(&i2c.parent, AT24C01_ADDR, &value, 1);
    g_assert_cmphex(value, ==, write[1]);
    expected[write[0]] = write[1];

    /* AT24_PAGE_WRAP: payload bytes wrap at the configured 16-byte page. */
    i2c.parent.send(&i2c.parent, AT24C01_ADDR, page_write,
                    sizeof(page_write));
    came_xts7_eeprom_address_expect_nack(&i2c, false);
    qtest_clock_step(qts, 5000000);
    expected[0x0f] = page_write[1];
    expected[0x00] = page_write[2];
    expected[0x01] = page_write[3];
    for (i = 0; i < ARRAY_SIZE(page_addresses); i++) {
        pointer = page_addresses[i];
        i2c.parent.send(&i2c.parent, AT24C01_ADDR, &pointer, 1);
        i2c.parent.recv(&i2c.parent, AT24C01_ADDR, &value, 1);
        g_assert_cmphex(value, ==, page_values[i]);
    }

    /* STOP after the RSTA read address is not the data-byte ACK time slot. */
    came_xts7_eeprom_write_repeated_start(&i2c, 0x20, 0x6b);
    came_xts7_eeprom_address_expect_ack(&i2c);

    /* STOP immediately after a data-byte ACK starts the write cycle. */
    write[0] = 0x22;
    write[1] = 0x81;
    i2c.parent.send(&i2c.parent, AT24C01_ADDR, write, sizeof(write));
    came_xts7_eeprom_address_expect_nack(&i2c, false);
    came_xts7_eeprom_address_expect_nack(&i2c, true);
    qtest_clock_step(qts, 4999999);
    came_xts7_eeprom_address_expect_nack(&i2c, false);
    qtest_clock_step(qts, 1);
    expected[0x20] = 0x6b;
    expected[0x22] = 0x81;

    came_xts7_eeprom_restart_to_rtc(&i2c, 0x21, 0x7c);
    /* Readdressing away from the EEPROM did not create a STOP write cycle. */
    came_xts7_eeprom_address_expect_ack(&i2c);
    expected[0x20] = 0x6b;
    expected[0x21] = 0x7c;
    came_xts7_eeprom_address_expect_ack(&i2c);

    /* Device reset clears the address pointer and keeps the data contents. */
    pointer = 0x7f;
    i2c.parent.send(&i2c.parent, AT24C01_ADDR, &pointer, 1);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    i2c.parent.recv(&i2c.parent, AT24C01_ADDR, &value, 1);
    g_assert_cmphex(value, ==, expected[0]);

    pointer = 0;
    i2c.parent.send(&i2c.parent, AT24C01_ADDR, &pointer, 1);
    i2c.parent.recv(&i2c.parent, AT24C01_ADDR, actual, sizeof(actual));
    g_assert_cmpmem(actual, sizeof(actual), expected, sizeof(expected));

    qtest_quit(qts);
}

static void test_came_xts7_eeprom_persistence(void)
{
    uint8_t write[] = { 0x20, 0x5a };
    gchar *path = NULL;
    gchar *backing = NULL;
    gsize backing_size;
    GError *error = NULL;
    uint8_t expected[128];
    uint8_t actual[128];
    uint8_t backing_image[512];
    QTestState *qts;
    IMXI2C i2c;
    int fd;

    fd = g_file_open_tmp("came-xts7-eeprom-persistent-XXXXXX", &path,
                         &error);
    g_assert_no_error(error);
    g_assert_cmpint(fd, >=, 0);
    close(fd);

    came_xts7_eeprom_seed(expected);

    /* A 128-byte raw file may report a 512-byte block-layer view. */
    g_assert_true(g_file_set_contents(path, (const gchar *)expected,
                                      sizeof(expected), &error));
    g_assert_no_error(error);
    qts = qtest_initf("-drive if=none,id=xts7-eeprom,file=%s,format=raw "
                      "-machine came-xts7,eeprom-drive=xts7-eeprom", path);
    {
        QDict *response = qtest_qmp(qts,
            "{ 'execute': 'qom-set', 'arguments': { 'path': '/machine', "
            "'property': 'eeprom-drive', 'value': '' } }");

        g_assert_true(qdict_haskey(response, "error"));
        qobject_unref(response);
    }
    imx_i2c_init(&i2c, qts, I2C2_BASE);
    came_xts7_eeprom_read(&i2c, actual);
    g_assert_cmpmem(actual, sizeof(actual), expected, sizeof(expected));
    qtest_quit(qts);

    /* A larger backend is accepted, but bytes beyond the chip stay opaque. */
    memset(backing_image, 0xa5, sizeof(backing_image));
    memcpy(backing_image, expected, sizeof(expected));
    g_assert_true(g_file_set_contents(path, (const gchar *)backing_image,
                                      sizeof(backing_image), &error));
    g_assert_no_error(error);

    qts = qtest_initf("-drive if=none,id=xts7-eeprom,file=%s,format=raw "
                      "-machine came-xts7,eeprom-drive=xts7-eeprom", path);
    imx_i2c_init(&i2c, qts, I2C2_BASE);
    came_xts7_eeprom_read(&i2c, actual);
    g_assert_cmpmem(actual, sizeof(actual), expected, sizeof(expected));

    /* A completed I2C write is flushed through the selected block backend. */
    i2c.parent.send(&i2c.parent, AT24C01_ADDR, write, sizeof(write));
    expected[write[0]] = write[1];
    backing_image[write[0]] = write[1];
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(path, &backing, &backing_size, &error));
    g_assert_no_error(error);
    g_assert_cmpuint(backing_size, ==, sizeof(backing_image));
    g_assert_cmpmem(backing, backing_size, backing_image,
                    sizeof(backing_image));
    g_clear_pointer(&backing, g_free);

    /* A new machine process reads the modified image from the same backend. */
    qts = qtest_initf("-drive if=none,id=xts7-eeprom,file=%s,format=raw "
                      "-machine came-xts7,eeprom-drive=xts7-eeprom", path);
    imx_i2c_init(&i2c, qts, I2C2_BASE);
    came_xts7_eeprom_read(&i2c, actual);
    g_assert_cmpmem(actual, sizeof(actual), expected, sizeof(expected));
    qtest_quit(qts);

    unlink(path);
    g_free(path);
}

static void test_came_xts7_eeprom_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    uint8_t expected[128];
    uint8_t actual[128];
    uint8_t write[] = { 0x30, 0xa5, 0x5a };
    uint8_t cursor_value;
    int fd;
    QTestState *src;
    QTestState *dst;
    IMXI2C src_i2c;
    IMXI2C dst_i2c;

    fd = g_file_open_tmp("came-xts7-eeprom-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_init("-machine came-xts7 -m 16M -rtc clock=vm");
    dst = qtest_init("-machine came-xts7 -m 16M -rtc clock=vm "
                     "-incoming defer");
    imx_i2c_init(&src_i2c, src, I2C2_BASE);
    imx_i2c_init(&dst_i2c, dst, I2C2_BASE);
    came_xts7_eeprom_seed(expected);

    /* AT24_MIGRATION_BUSY: migrate during the post-STOP busy period. */
    src_i2c.parent.send(&src_i2c.parent, AT24C01_ADDR, write,
                        sizeof(write));
    expected[0x30] = write[1];
    expected[0x31] = write[2];
    qtest_clock_step(src, 2000000);

    pcf8563_migrate(src, dst, uri);

    came_xts7_eeprom_address_expect_nack(&dst_i2c, false);
    came_xts7_eeprom_address_expect_nack(&dst_i2c, true);
    qtest_clock_step(dst, 2999999);
    came_xts7_eeprom_address_expect_nack(&dst_i2c, false);
    came_xts7_eeprom_address_expect_nack(&dst_i2c, true);
    qtest_clock_step(dst, 1);
    came_xts7_eeprom_address_expect_ack(&dst_i2c);

    /* The pointer advanced to 0x32 and the complete image moved with it. */
    dst_i2c.parent.recv(&dst_i2c.parent, AT24C01_ADDR, &cursor_value, 1);
    g_assert_cmphex(cursor_value, ==, expected[0x32]);
    came_xts7_eeprom_read(&dst_i2c, actual);
    g_assert_cmpmem(actual, sizeof(actual), expected, sizeof(expected));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_eeprom_migration_config_mismatch(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;

    fd = g_file_open_tmp("came-xts7-eeprom-config-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_init("-machine came-xts7 -m 16M");
    qtest_qmp_assert_success(src,
                             "{ 'execute': 'migrate',"
                             " 'arguments': { 'uri': %s } }", uri);
    qtest_qmp_eventwait(src, "STOP");
    came_xts7_wait_migration_complete(src);
    came_xts7_expect_incoming_failure(
        uri, "device 'at24c-eeprom': 0 != 1");
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void qtest_qom_set_uint32(QTestState *qts, const char *path,
                                 const char *property, uint32_t value)
{
    QDict *response = qtest_qmp(qts,
        "{ 'execute': 'qom-set', 'arguments': "
        "{ 'path': %s, 'property': %s, 'value': %u } }",
        path, property, value);

    g_assert(qdict_haskey(response, "return"));
    qobject_unref(response);
}

static uint64_t qtest_clock_period(QTestState *qts, const char *path)
{
    QDict *response = qtest_qmp(qts,
        "{ 'execute': 'qom-get', 'arguments': "
        "{ 'path': %s, 'property': 'qtest-clock-period' } }", path);

    g_assert(qdict_haskey(response, "return"));
    uint64_t period = qdict_get_int(response, "return");
    qobject_unref(response);
    return period;
}

static void came_xts7_assert_pwm_highfreq(QTestState *qts, unsigned int channel,
                                           uint64_t hz)
{
    g_autofree char *ccm_path = g_strdup_printf(
        "/machine/soc/ccm/pwm%u-ipg-highfreq", channel);
    g_autofree char *pwm_path = g_strdup_printf(
        "/machine/soc/pwm%u/ipg_clk_highfreq", channel);
    uint64_t period = hz ? CLOCK_PERIOD_FROM_HZ(hz) : 0;

    g_assert_cmpuint(qtest_clock_period(qts, ccm_path), ==, period);
    g_assert_cmpuint(qtest_clock_period(qts, pwm_path), ==, period);
}

static void came_xts7_set_pwm_clock_profile(QTestState *qts)
{
    qtest_writel(qts, CCM_CBCMR, 0x00a61224);
    qtest_writel(qts, CCM_CBCDR, 0x000189c0);
    qtest_writel(qts, CCM_CSCMR1, 0x00900000);
    qtest_writel(qts, CCM_CCGR4, 0x0030c30c);
}

static void test_came_xts7_pwm_clock(void)
{
    unsigned int i;
    uint32_t value;
    uint32_t ccgr4;
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M");

    came_xts7_set_pwm_clock_profile(qts);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, i == 3 ? 66000000 : 0);
    }

    /* All channels share the selected PLL2 PFD2 parent gate. */
    ccgr4 = qtest_readl(qts, CCM_CCGR4);
    qtest_writel(qts, CCM_CCGR4, 0x00ff0000);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 66000000);
    }
    value = qtest_readl(qts, ANATOP_PFD_528);
    g_assert_cmphex(value & (1U << 23), ==, 0);
    qtest_writel(qts, ANATOP_PFD_528_SET, 1U << 23);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 0);
    }
    qtest_writel(qts, ANATOP_PFD_528_CLR, 1U << 23);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 66000000);
    }

    /* Only the documented PFD fraction range produces a parent clock. */
    qtest_writel(qts, ANATOP_PFD_528_CLR, 0x3fU << 16);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 0);
    }
    qtest_writel(qts, ANATOP_PFD_528_SET, 11U << 16);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 0);
    }
    qtest_writel(qts, ANATOP_PFD_528_CLR, 0x3fU << 16);
    qtest_writel(qts, ANATOP_PFD_528_SET, 36U << 16);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 0);
    }
    qtest_writel(qts, ANATOP_PFD_528_CLR, 0x3fU << 16);
    qtest_writel(qts, ANATOP_PFD_528_SET, 24U << 16);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 66000000);
    }
    qtest_writel(qts, CCM_CCGR4, ccgr4);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, i == 3 ? 66000000 : 0);
    }

    /* Each CCGR4 PWM field gates only its own high-frequency input. */
    for (i = 0; i < 4; i++) {
        unsigned int shift = 16 + 2 * i;
        unsigned int channel = i + 1;
        uint32_t gate = 3U << shift;

        qtest_writel(qts, CCM_CCGR4, gate);
        for (unsigned int j = 1; j <= 4; j++) {
            came_xts7_assert_pwm_highfreq(qts, j,
                                           j == channel ? 66000000 : 0);
        }
        qtest_writel(qts, CCM_CCGR4, 0);
        came_xts7_assert_pwm_highfreq(qts, channel, 0);
        qtest_writel(qts, CCM_CCGR4, 1U << shift);
        came_xts7_assert_pwm_highfreq(qts, channel, 66000000);
        qtest_writel(qts, CCM_CCGR4, 2U << shift);
        came_xts7_assert_pwm_highfreq(qts, channel, 0);
    }

    /* Restore the target profile and verify IPG_PER and IPG divider changes. */
    came_xts7_set_pwm_clock_profile(qts);
    value = qtest_readl(qts, CCM_CSCMR1);
    qtest_writel(qts, CCM_CSCMR1, value | 1U);
    came_xts7_assert_pwm_highfreq(qts, 3, 33000000);
    qtest_writel(qts, CCM_CSCMR1, value);
    came_xts7_assert_pwm_highfreq(qts, 3, 66000000);

    value = qtest_readl(qts, CCM_CBCDR);
    qtest_writel(qts, CCM_CBCDR, value & ~(3U << 8));
    came_xts7_assert_pwm_highfreq(qts, 3, 132000000);
    qtest_writel(qts, CCM_CBCDR, value);
    came_xts7_assert_pwm_highfreq(qts, 3, 66000000);

    qtest_system_reset(qts);
    for (i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(qts, i, 66000000);
    }
    qtest_quit(qts);
}

static void test_came_xts7_pwm_clock_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-pwm-clock-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    came_xts7_set_pwm_clock_profile(src);
    qtest_writel(src, CCM_CSCMR1,
                 qtest_readl(src, CCM_CSCMR1) | 1U);
    for (unsigned int i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(src, i, i == 3 ? 33000000 : 0);
    }

    pcf8563_migrate(src, dst, uri);
    for (unsigned int i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(dst, i, i == 3 ? 33000000 : 0);
    }

    qtest_writel(dst, CCM_CSCMR1,
                 qtest_readl(dst, CCM_CSCMR1) & ~1U);
    for (unsigned int i = 1; i <= 4; i++) {
        came_xts7_assert_pwm_highfreq(dst, i, i == 3 ? 66000000 : 0);
    }

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void came_xts7_assert_ssi1_clock(QTestState *qts, uint64_t hz)
{
    uint64_t period = hz ? CLOCK_PERIOD_FROM_HZ(hz) : 0;

    g_assert_cmpuint(qtest_clock_period(qts, SSI1_CCM_CLOCK_QOM_PATH), ==,
                     period);
    g_assert_cmpuint(qtest_clock_period(qts, SSI1_INPUT_CLOCK_QOM_PATH), ==,
                     period);
}

static void test_came_xts7_ssi1_clock(void)
{
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M");
    uint32_t value;

    /* PLL3's reset bypass selects the 24 MHz oscillator. */
    came_xts7_assert_ssi1_clock(qts, 3176470);

    /* Exercise PLL3 PFD2/PFD3 and both plus-one dividers. */
    qtest_writel(qts, ANATOP_PLL3_CTRL, ANATOP_PLL_LOCK | ANATOP_PLL3_POWER);
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL3_CTRL,
                 ANATOP_PLL_LOCK | (1U << 13));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL3_CTRL,
                 ANATOP_PLL_LOCK | (1U << 13) | (1U << 16) | (1U << 14));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL3_CTRL,
                 ANATOP_PLL_LOCK | (1U << 13) | ANATOP_PLL3_POWER);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL3_CTRL), ==,
                    ANATOP_PLL_LOCK | (1U << 13) | ANATOP_PLL3_POWER);
    value = qtest_readl(qts, ANATOP_PFD_480);
    value = (value & ~((0x3fU << 16) | (0x3fU << 24))) |
            (24U << 16) | (12U << 24);
    qtest_writel(qts, ANATOP_PFD_480, value);
    qtest_writel(qts, CCM_CS1CDR, 2U << 6 | 4U);
    qtest_writel(qts, CCM_CSCMR1,
                 (qtest_readl(qts, CCM_CSCMR1) & ~(3U << 10)) | (0U << 10));
    came_xts7_assert_ssi1_clock(qts, 24000000);
    value = qtest_readl(qts, ANATOP_PFD_480);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 16)) | (35U << 16));
    came_xts7_assert_ssi1_clock(qts, 16457142);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 16)) | (12U << 16));
    came_xts7_assert_ssi1_clock(qts, 48000000);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 16)) | (11U << 16));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 16)) | (36U << 16));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 16)) | (24U << 16) | (1U << 23));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 16)) | (24U << 16));
    came_xts7_assert_ssi1_clock(qts, 24000000);
    qtest_writel(qts, CCM_CSCMR1,
                 (qtest_readl(qts, CCM_CSCMR1) & ~(3U << 10)) | (1U << 10));
    came_xts7_assert_ssi1_clock(qts, 48000000);

    /* Invalid PFD fractions and CLKGATE stop the selected source. */
    value = qtest_readl(qts, ANATOP_PFD_480);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 24)) | (35U << 24));
    came_xts7_assert_ssi1_clock(qts, 16457142);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 24)) | (36U << 24));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 24)) | (11U << 24));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 24)) | (24U << 24) | (1U << 31));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PFD_480,
                 (value & ~(0x3fU << 24)) | (12U << 24));
    came_xts7_assert_ssi1_clock(qts, 48000000);

    /* PLL4 Audio: fractional numerator, post-divider and AUDIO_DIV. */
    qtest_writel(qts, CCM_CSCMR1,
                 (qtest_readl(qts, CCM_CSCMR1) & ~(3U << 10)) | (2U << 10));
    qtest_writel(qts, CCM_CS1CDR, 0);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (30U << 0) | (2U << 19));
    qtest_writel(qts, ANATOP_PLL4_AUDIO_NUM, 1);
    qtest_writel(qts, ANATOP_PLL4_AUDIO_DENOM, 2);
    qtest_writel(qts, ANATOP_MISC2, 0);
    came_xts7_assert_ssi1_clock(qts, 732000000);
    qtest_writel(qts, ANATOP_PLL4_AUDIO_NUM, 0x3fffffff);
    came_xts7_assert_ssi1_clock(qts, 708000000);
    qtest_writel(qts, ANATOP_PLL4_AUDIO_NUM, 0x3ffffffe);
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL4_AUDIO_NUM, 1);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 ANATOP_PLL_POWERDOWN | (30U << 0) | (2U << 19));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK |
                 (30U << 0) | (2U << 19));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (30U << 0) | (2U << 19));
    came_xts7_assert_ssi1_clock(qts, 732000000);
    qtest_writel(qts, ANATOP_MISC2, 1U << 15);
    came_xts7_assert_ssi1_clock(qts, 366000000);
    qtest_writel(qts, ANATOP_MISC2, 1U << 23);
    came_xts7_assert_ssi1_clock(qts, 732000000);
    qtest_writel(qts, ANATOP_MISC2, (1U << 23) | (1U << 15));
    came_xts7_assert_ssi1_clock(qts, 183000000);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (30U << 0) | (3U << 19));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (30U << 0) | (2U << 19));
    came_xts7_assert_ssi1_clock(qts, 183000000);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (30U << 0));
    came_xts7_assert_ssi1_clock(qts, 45750000);
    qtest_writel(qts, ANATOP_PLL4_AUDIO_DENOM, 0);
    came_xts7_assert_ssi1_clock(qts, 0);

    /* PLL enable, CCGR5 gate modes and reserved mux input. */
    qtest_writel(qts, ANATOP_PLL4_AUDIO_DENOM, 2);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (1U << 16) | (30U << 0) | (2U << 19));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (1U << 16) | (1U << 14) | (30U << 0) | (2U << 19));
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, ANATOP_PLL4_AUDIO, ANATOP_PLL_LOCK | (1U << 13) |
                 (30U << 0) | (2U << 19));
    qtest_writel(qts, ANATOP_MISC2, 1U << 15);
    qtest_writel(qts, CCM_CCGR5, 0);
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, CCM_CCGR5, 1U << 18);
    came_xts7_assert_ssi1_clock(qts, 366000000);
    qtest_writel(qts, CCM_CCGR5, 2U << 18);
    came_xts7_assert_ssi1_clock(qts, 0);
    qtest_writel(qts, CCM_CCGR5, 3U << 18);
    came_xts7_assert_ssi1_clock(qts, 366000000);
    qtest_writel(qts, CCM_CSCMR1,
                 (qtest_readl(qts, CCM_CSCMR1) & ~(3U << 10)) | (3U << 10));
    came_xts7_assert_ssi1_clock(qts, 0);

    qtest_system_reset(qts);
    came_xts7_assert_ssi1_clock(qts, 3176470);
    qtest_quit(qts);
}

static void test_came_xts7_ssi1_clock_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ssi1-clock-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, ANATOP_PLL3_CTRL,
                 ANATOP_PLL_LOCK | (1U << 13) | ANATOP_PLL3_POWER);
    qtest_writel(src, ANATOP_PFD_480,
                 (qtest_readl(src, ANATOP_PFD_480) & ~(0x3fU << 16)) |
                 (24U << 16));
    qtest_writel(src, CCM_CSCMR1,
                 qtest_readl(src, CCM_CSCMR1) & ~(3U << 10));
    qtest_writel(src, CCM_CS1CDR, 0);
    came_xts7_assert_ssi1_clock(src, 360000000);

    pcf8563_migrate(src, dst, uri);
    came_xts7_assert_ssi1_clock(dst, 360000000);
    qtest_writel(dst, CCM_CS1CDR, 1U);
    came_xts7_assert_ssi1_clock(dst, 180000000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void came_xts7_set_di0_route(QTestState *qts)
{
    uint32_t value;

    value = qtest_readl(qts, CCM_CS2CDR);
    qtest_writel(qts, CCM_CS2CDR, (value & ~(7U << 9)) | (1U << 9));
    value = qtest_readl(qts, CCM_CHSCCDR);
    qtest_writel(qts, CCM_CHSCCDR, (value & ~7U) | 3U);
    value = qtest_readl(qts, CCM_CCGR3);
    value |= (3U << 2) | (3U << 12);
    qtest_writel(qts, CCM_CCGR3, value);
}

static void came_xts7_assert_di0_period(QTestState *qts, uint64_t hz)
{
    uint64_t period = CLOCK_PERIOD_FROM_HZ(hz);

    g_assert_cmpuint(qtest_clock_period(qts, IPU1_DI0_CCM_CLOCK_QOM_PATH),
                     ==, period);
    g_assert_cmpuint(qtest_clock_period(qts, IPU1_DI0_IPU_CLOCK_QOM_PATH),
                     ==, period);
}

static void came_xts7_assert_ldb_di0_serial_period(QTestState *qts,
                                                   uint64_t hz)
{
    uint64_t period = CLOCK_PERIOD_FROM_HZ(hz);

    g_assert_cmpuint(qtest_clock_period(qts,
                                        LDB_DI0_SERIAL_CLOCK_QOM_PATH),
                     ==, period);
}

static void came_xts7_sdio_set_ienx(QTestState *qts, uint8_t value)
{
    uint32_t argument = SDIO_CMD52_WRITE | (0x04 << 9) | value;

    came_xts7_sdio_command(qts, argument, SDIO_CMD(52));
}

static uint8_t came_xts7_sdio_read_intx(QTestState *qts)
{
    uint32_t response = came_xts7_sdio_command(qts, 0x05 << 9,
                                                SDIO_CMD(52));

    return response & 0xff;
}

static void test_came_xts7_sdio_irq(void)
{
    QTestState *qts = qtest_init("-machine came-xts7");
    uint32_t present;

    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");
    qtest_writew(qts, USDHC2_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    qtest_qom_set_uint32(qts, CSR_UNIFI_SDIO_QOM_PATH,
                         "pending-functions", 0x02);

    /* INTx reports pending state even while both IENx gates are disabled. */
    g_assert_cmphex(came_xts7_sdio_read_intx(qts), ==, 0x02);
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE,
                 SDHC_INT_CARD);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS) &
                    SDHC_INT_CARD, ==, 0);
    present = qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE);
    g_assert_cmphex(present & SDHC_PRESENT_DAT1, !=, 0);
    g_assert_false(qtest_get_irq(qts, USDHC2_GIC_SPI));

    /* Function enable without the master enable must not assert DAT1. */
    came_xts7_sdio_set_ienx(qts, 0x02);
    present = qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE);
    g_assert_cmphex(present & SDHC_PRESENT_DAT1, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, 0);

    /* Master enable without function 1 must not assert DAT1 either. */
    came_xts7_sdio_set_ienx(qts, 0x01);
    present = qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE);
    g_assert_cmphex(present & SDHC_PRESENT_DAT1, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, 0);

    /* Master enable plus function 1 pending asserts DAT1 and CARD_INT. */
    came_xts7_sdio_set_ienx(qts, 0x03);
    present = qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE);
    g_assert_cmphex(present & SDHC_PRESENT_DAT1, ==, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    g_assert_false(qtest_get_irq(qts, USDHC2_GIC_SPI));

    /* Masking function 1 releases DAT1 but leaves INTx pending. */
    came_xts7_sdio_set_ienx(qts, 0x00);
    g_assert_cmphex(came_xts7_sdio_read_intx(qts), ==, 0x02);
    present = qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE);
    g_assert_cmphex(present & SDHC_PRESENT_DAT1, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    /* The host masks CARD_INT while its interrupt handler drains the cause. */
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, 0);

    /* Re-enable the card while host masking is still active. */
    came_xts7_sdio_set_ienx(qts, 0x03);
    present = qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE);
    g_assert_cmphex(present & SDHC_PRESENT_DAT1, ==, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, 0);

    /* Host status-enable resamples the active card line. */
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE,
                 SDHC_INT_CARD);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);

    /* Signal enable gates the USDHC2 output routed to GIC SPI 23. */
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_SIGNAL_ENABLE,
                 SDHC_INT_CARD);
    g_assert_true(qtest_get_irq(qts, USDHC2_GIC_SPI));
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_SIGNAL_ENABLE, 0);
    g_assert_false(qtest_get_irq(qts, USDHC2_GIC_SPI));
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_SIGNAL_ENABLE,
                 SDHC_INT_CARD);
    g_assert_true(qtest_get_irq(qts, USDHC2_GIC_SPI));

    /* CARD_INT is held while status-enable is on, even after guest W1C. */
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS,
                 SDHC_INT_CARD);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    g_assert_true(qtest_get_irq(qts, USDHC2_GIC_SPI));

    /* Disabling status-enable clears the latch but keeps the card pending. */
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, 0);
    g_assert_false(qtest_get_irq(qts, USDHC2_GIC_SPI));
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_PRESENT_DAT1, ==, 0);

    /* Re-enabling status-enable resamples the still-asserted card line. */
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE,
                 SDHC_INT_CARD);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    g_assert_true(qtest_get_irq(qts, USDHC2_GIC_SPI));

    /* INTx is read-only; only the host-side stimulus clears this event. */
    came_xts7_sdio_command(qts,
        SDIO_CMD52_WRITE | (0x05 << 9), SDIO_CMD(52));
    g_assert_cmphex(came_xts7_sdio_read_intx(qts), ==, 0x02);
    qtest_qom_set_uint32(qts, CSR_UNIFI_SDIO_QOM_PATH,
                         "pending-functions", 0);
    g_assert_cmphex(came_xts7_sdio_read_intx(qts), ==, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_PRESENT_DAT1, !=, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);

    /* A fresh host enable does not relatch after the card deasserts. */
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE, 0);
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE,
                 SDHC_INT_CARD);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, 0);
    g_assert_false(qtest_get_irq(qts, USDHC2_GIC_SPI));

    /* CMD0 resets card pending/enables but leaves the host status latched. */
    qtest_qom_set_uint32(qts, CSR_UNIFI_SDIO_QOM_PATH,
                         "pending-functions", 0x02);
    came_xts7_sdio_set_ienx(qts, 0x03);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_PRESENT_DAT1, ==, 0);
    came_xts7_sdio_command(qts, 0, SDIO_CMD(0));
    g_assert_cmphex(came_xts7_sdio_read_intx(qts), ==, 0);
    g_assert_cmphex(qtest_readl(qts, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_PRESENT_DAT1, !=, 0);
    g_assert_true(qtest_get_irq(qts, USDHC2_GIC_SPI));
    qtest_writel(qts, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE, 0);
    g_assert_false(qtest_get_irq(qts, USDHC2_GIC_SPI));

    qtest_quit(qts);
}

static void test_came_xts7_sdio_irq_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-sdio-irq-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, "/machine/soc/a9mpcore/gic");
    qtest_irq_intercept_in(dst, "/machine/soc/a9mpcore/gic");

    qtest_writew(src, USDHC2_BASE + SDHC_CLKCON, SDHC_CLOCK_ENABLE);
    qtest_qom_set_uint32(src, CSR_UNIFI_SDIO_QOM_PATH,
                         "pending-functions", 0x02);
    came_xts7_sdio_set_ienx(src, 0x03);
    qtest_writel(src, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE,
                 SDHC_INT_CARD);
    qtest_writel(src, USDHC2_BASE + SDHC_NORMAL_INT_SIGNAL_ENABLE,
                 SDHC_INT_CARD);
    g_assert_true(qtest_get_irq(src, USDHC2_GIC_SPI));

    pcf8563_migrate(src, dst, uri);
    g_assert_true(qtest_get_irq(dst, USDHC2_GIC_SPI));
    g_assert_cmphex(qtest_readl(dst, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    g_assert_cmphex(qtest_readl(dst, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_PRESENT_DAT1, ==, 0);
    g_assert_cmphex(came_xts7_sdio_read_intx(dst), ==, 0x02);

    qtest_qom_set_uint32(dst, CSR_UNIFI_SDIO_QOM_PATH,
                         "pending-functions", 0);
    g_assert_cmphex(qtest_readl(dst, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_PRESENT_DAT1, !=, 0);
    g_assert_true(qtest_get_irq(dst, USDHC2_GIC_SPI));
    g_assert_cmphex(qtest_readl(dst, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    qtest_writel(dst, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE, 0);
    g_assert_false(qtest_get_irq(dst, USDHC2_GIC_SPI));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_sdio_window_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    const uint8_t program_data[] = { 0xde, 0xad, 0xbe, 0xef };
    const uint8_t dmem_data[] = { 0xca, 0xfe, 0xba, 0xbe };
    uint8_t actual[sizeof(program_data)] = { 0 };
    uint32_t response;

    fd = g_file_open_tmp("came-xts7-sdio-window-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, "/machine/soc/a9mpcore/gic");
    qtest_irq_intercept_in(dst, "/machine/soc/a9mpcore/gic");

    came_xts7_sdio_prepare_function1(src);
    came_xts7_sdio_set_window_page(src, 0x1f15a, 0x2345);
    came_xts7_sdio_set_window_page(src, 0x1f15c, 0x6789);
    response = came_xts7_sdio_window_transfer(src,
        came_xts7_sdio_window_argument(0x4000, sizeof(program_data), true),
        (uint8_t *)program_data, sizeof(program_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    response = came_xts7_sdio_window_transfer(src,
        came_xts7_sdio_window_argument(0x8000, sizeof(dmem_data), true),
        (uint8_t *)dmem_data, sizeof(dmem_data), true);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    response = came_xts7_sdio_fn1_cmd52(src, true, 0x1f038, 0x5a);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);
    response = came_xts7_sdio_fn1_cmd52(src, true, 0x1f098, 0xa5);
    g_assert_cmphex(response & SDIO_R5_ERROR, ==, 0);

    qtest_qom_set_uint32(src, CSR_UNIFI_SDIO_QOM_PATH,
                         "pending-functions", 0x02);
    came_xts7_sdio_set_ienx(src, 0x03);
    qtest_writel(src, USDHC2_BASE + SDHC_NORMAL_INT_STATUS_ENABLE,
                 SDHC_INT_CARD);
    qtest_writel(src, USDHC2_BASE + SDHC_NORMAL_INT_SIGNAL_ENABLE,
                 SDHC_INT_CARD);
    g_assert_true(qtest_get_irq(src, USDHC2_GIC_SPI));

    pcf8563_migrate(src, dst, uri);
    g_assert_true(qtest_get_irq(dst, USDHC2_GIC_SPI));
    g_assert_cmphex(came_xts7_sdio_read_window_page(dst, 0x1f15a), ==,
                    0x2345);
    g_assert_cmphex(came_xts7_sdio_read_window_page(dst, 0x1f15c), ==,
                    0x6789);
    response = came_xts7_sdio_fn1_cmd52(dst, false, 0x1f038, 0);
    g_assert_cmphex(response & 0xff, ==, 0x5a);
    response = came_xts7_sdio_fn1_cmd52(dst, false, 0x1f098, 0);
    g_assert_cmphex(response & 0xff, ==, 0xa5);
    response = came_xts7_sdio_window_transfer(dst,
        came_xts7_sdio_window_argument(0x4000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), program_data, sizeof(program_data));
    response = came_xts7_sdio_window_transfer(dst,
        came_xts7_sdio_window_argument(0x8000, sizeof(actual), false),
        actual, sizeof(actual), false);
    g_assert_cmphex(response & (SDIO_R5_ERROR | SDIO_R5_OUT_OF_RANGE), ==, 0);
    g_assert_cmpmem(actual, sizeof(actual), dmem_data, sizeof(dmem_data));
    g_assert_cmphex(qtest_readl(dst, USDHC2_BASE + SDHC_PRESENT_STATE) &
                    SDHC_PRESENT_DAT1, ==, 0);
    g_assert_cmphex(qtest_readl(dst, USDHC2_BASE +
                                SDHC_NORMAL_INT_STATUS) & SDHC_INT_CARD,
                    ==, SDHC_INT_CARD);
    g_assert_cmphex(came_xts7_sdio_read_intx(dst), ==, 0x02);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void st1633i_i2c_read(IMXI2C *i2c, uint8_t reg, uint8_t *bytes,
                             size_t length)
{
    i2c->parent.send(&i2c->parent, ST1633I_ADDR, &reg, 1);
    i2c->parent.recv(&i2c->parent, ST1633I_ADDR, bytes, length);
}

static void st1633i_i2c_write(IMXI2C *i2c, uint8_t reg, uint8_t value)
{
    uint8_t bytes[] = { reg, value };

    i2c->parent.send(&i2c->parent, ST1633I_ADDR, bytes, sizeof(bytes));
}

static void adv7280_i2c_read(IMXI2C *i2c, uint8_t reg, uint8_t *bytes,
                             size_t length)
{
    i2c->parent.send(&i2c->parent, ADV7280_ADDR, &reg, 1);
    i2c->parent.recv(&i2c->parent, ADV7280_ADDR, bytes, length);
}

static void adv7280_i2c_write(IMXI2C *i2c, uint8_t reg, uint8_t value)
{
    uint8_t bytes[] = { reg, value };

    i2c->parent.send(&i2c->parent, ADV7280_ADDR, bytes, sizeof(bytes));
}

static void adv7280_i2c_write_expect_nack(IMXI2C *i2c, uint8_t addr,
                                           const uint8_t *bytes, size_t len,
                                           int nack_index)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX | I2CR_TXAK;
    uint8_t status;
    size_t index;

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IBB, !=, 0);

    qtest_writeb(qts, i2c->addr + I2DR_ADDR, addr << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, !=, 0);
    g_assert_cmphex(status & I2SR_RXAK, ==, 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);

    for (index = 0; index < len; index++) {
        bool expected_ack = index != nack_index;

        qtest_writeb(qts, i2c->addr + I2DR_ADDR, bytes[index]);
        status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
        if (!expected_ack) {
            /* The i.MX controller ends a transfer on a slave NACK. */
            g_assert_cmphex(status & I2SR_IIF, ==, 0);
            g_assert_cmphex(status & I2SR_RXAK, !=, 0);
            control &= ~(I2CR_MSTA | I2CR_MTX);
            qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
            status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
            g_assert_cmphex(status & I2SR_IBB, ==, 0);
            return;
        }
        g_assert_cmphex(status & I2SR_IIF, !=, 0);
        g_assert_cmphex(status & I2SR_RXAK, ==, 0);
        qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);
    }

    control &= ~(I2CR_MSTA | I2CR_MTX);
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IBB, ==, 0);
}

static void adv7280_i2c_address_expect_nack(IMXI2C *i2c)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX | I2CR_TXAK;
    uint8_t status;

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IBB, !=, 0);

    qtest_writeb(qts, i2c->addr + I2DR_ADDR, ADV7280_ADDR << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, ==, 0);
    g_assert_cmphex(status & I2SR_RXAK, !=, 0);

    control &= ~(I2CR_MSTA | I2CR_MTX);
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IBB, ==, 0);
}

static void adv7280_i2c_address_expect_ack(IMXI2C *i2c)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX | I2CR_TXAK;
    uint8_t status;

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IBB, !=, 0);

    qtest_writeb(qts, i2c->addr + I2DR_ADDR, ADV7280_ADDR << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IIF, !=, 0);
    g_assert_cmphex(status & I2SR_RXAK, ==, 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);

    control &= ~(I2CR_MSTA | I2CR_MTX);
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert_cmphex(status & I2SR_IBB, ==, 0);
}

static void adv7280_check_reset_registers(IMXI2C *i2c,
                                          const uint8_t *registers,
                                          const uint8_t *values,
                                          size_t count)
{
    uint8_t value;
    size_t i;

    for (i = 0; i < count; i++) {
        adv7280_i2c_read(i2c, registers[i], &value, 1);
        g_assert_cmphex(value, ==, values[i]);
    }
}

static void test_came_xts7_adv7280(void)
{
    static const uint8_t reset_regs[] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x07, 0x08, 0x0a,
        0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11,
    };
    static const uint8_t reset_values[] = {
        0x0e, 0xc8, 0x04, 0x4c, 0x35, 0x7f, 0x80, 0x00,
        0x00, 0x36, 0x7c, 0x00, 0x20, 0x00, 0x42,
    };
    gchar *trace_path = NULL;
    gchar *trace;
    uint8_t defaults[5];
    uint8_t control[4];
    uint8_t value;
    int trace_fd;
    QTestState *qts;
    IMXI2C i2c;
    uint32_t gpio4_data;
    uint32_t gpio4_direction;
    uint32_t gpio3_data;
    uint32_t gpio3_direction;
    size_t i;
    const uint8_t invalid_subaddress[] = { 0x05 };
    const uint8_t non_user_subaddress[] = { 0x00 };
    const uint8_t software_reset[] = { 0x0f, 0x80 };
    static const uint8_t map_values[] = { 0x00, 0x20, 0x40, 0x60 };

    trace_fd = g_file_open_tmp("came-xts7-adv7280-trace-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=adv7280_register_read "
                      "-trace enable=adv7280_register_write "
                      "-trace enable=adv7280_map_select "
                      "-trace enable=adv7280_powerdown "
                      "-trace enable=adv7280_reset "
                      "-trace enable=adv7280_reset_pin "
                      "-trace enable=adv7280_gpio "
                      "-trace enable=adv7280_status1_lock "
                      "-trace enable=adv7280_unimplemented "
                      "-trace file=%s", trace_path);
    imx_i2c_init(&i2c, qts, I2C2_BASE);

    /* GPIO_RESET: release the captured initially-in-reset, active-low line. */
    gpio4_data = qtest_readl(qts, GPIO4_BASE + GPIO_DATA) |
                 GPIO_ADV7280_RESET_N;
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, gpio4_data);
    gpio4_direction = qtest_readl(qts, GPIO4_BASE + GPIO_DIRECTION) |
                      GPIO_ADV7280_RESET_N;
    qtest_writel(qts, GPIO4_BASE + GPIO_DIRECTION, gpio4_direction);
    qtest_clock_step(qts, 5000000);

    /* RESET_DEFAULTS: published byte defaults, power state and silicon ID. */
    adv7280_i2c_read(&i2c, 0x00, defaults, sizeof(defaults));
    g_assert_cmpmem(defaults, sizeof(defaults),
                    ((uint8_t[]) { 0x0e, 0xc8, 0x04, 0x4c, 0x35 }), 5);
    adv7280_i2c_read(&i2c, 0x0e, control, sizeof(control));
    g_assert_cmpmem(control, sizeof(control),
                    ((uint8_t[]) { 0x00, 0x20, 0x00, 0x42 }), 4);
    adv7280_check_reset_registers(&i2c, reset_regs, reset_values,
                                  ARRAY_SIZE(reset_regs));

    /* ADV_R_INPUT_LOCK/FSC_LOCK: host stimuli feed read-only STATUS1 bits. */
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    adv7280_i2c_write(&i2c, 0x10, 0x05);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", true);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x01);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "fsc-locked", true);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x05);
    adv7280_i2c_write(&i2c, 0x10, 0x00);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x05);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", false);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x06);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x04);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "fsc-locked", false);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x00);

    /* LOCK_INTERRUPT: captured lock edges feed the documented INTRQ map. */
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x40, 0xd1);
    adv7280_i2c_write(&i2c, 0x44, 0x03);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x01);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_read(&i2c, 0x42, &value, 1);
    g_assert_cmphex(value, ==, 0x01);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);

    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", false);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x02);
    adv7280_i2c_read(&i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_read(&i2c, 0x42, &value, 1);
    g_assert_cmphex(value, ==, 0x03);
    adv7280_i2c_write(&i2c, 0x43, 0x01);
    adv7280_i2c_read(&i2c, 0x42, &value, 1);
    g_assert_cmphex(value, ==, 0x02);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    adv7280_i2c_write(&i2c, 0x43, 0x02);
    adv7280_i2c_read(&i2c, 0x42, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);

    /* INTRQ_MASK: masked lock is latched; unmasking asserts level mode. */
    adv7280_i2c_write(&i2c, 0x40, 0xd1);
    adv7280_i2c_write(&i2c, 0x44, 0xff);
    adv7280_i2c_read(&i2c, 0x44, &value, 1);
    g_assert_cmphex(value, ==, 0x63);
    adv7280_i2c_write(&i2c, 0x44, 0x00);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_read(&i2c, 0x42, &value, 1);
    g_assert_cmphex(value, ==, 0x01);
    adv7280_i2c_write(&i2c, 0x44, 0x01);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    adv7280_i2c_write(&i2c, 0x43, 0x01);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);
    adv7280_i2c_write(&i2c, 0x44, 0x03);

    /* INTRQ_DURATION: pulse expires after 3, 15 and 63 35 ns periods. */
    for (i = 0; i < 4; i++) {
        static const uint8_t config[] = { 0x00, 0x01, 0x41, 0x81 };
        static const int64_t duration_ns[] = { 105, 105, 525, 2205 };

        adv7280_i2c_write(&i2c, 0x0e, 0x20);
        adv7280_i2c_write(&i2c, 0x43, 0x03);
        adv7280_i2c_write(&i2c, 0x40, config[i]);
        adv7280_i2c_write(&i2c, 0x0e, 0x00);
        qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", false);
        qtest_clock_step(qts, duration_ns[i] - 1);
        qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", true);
        g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                        GPIO_ADV7280_INTRQ, ==, 0);
        qtest_clock_step(qts, duration_ns[i] - 1);
        g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                        GPIO_ADV7280_INTRQ, ==, 0);
        qtest_clock_step(qts, 1);
        g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                        GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);
        qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", false);
    }
    /* Reprogramming output config cancels an active finite pulse by policy. */
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x40, 0x01);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x40, 0x02);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", false);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x40, 0xd2);
    adv7280_i2c_write(&i2c, 0x44, 0x03);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", false);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x40, 0xd1);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);

    /* Reserved output mode 11 fails closed and leaves INTRQ inactive. */
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x40, 0xd3);
    adv7280_i2c_write(&i2c, 0x44, 0x03);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "input-locked", false);
    adv7280_i2c_write(&i2c, 0x0e, 0x20);
    adv7280_i2c_write(&i2c, 0x43, 0x03);
    adv7280_i2c_write(&i2c, 0x40, 0xd1);
    adv7280_i2c_write(&i2c, 0x0e, 0x00);

    /* REGISTER_ACCESS and IDENT: storage is writable; identity is read-only. */
    adv7280_i2c_write(&i2c, 0x00, 0x5a);
    adv7280_i2c_read(&i2c, 0x00, &value, 1);
    g_assert_cmphex(value, ==, 0x5a);
    adv7280_i2c_write(&i2c, 0x11, 0x00);
    adv7280_i2c_read(&i2c, 0x11, &value, 1);
    g_assert_cmphex(value, ==, 0x42);

    /* POWERDOWN: both the software bit and raw PWRDWN pin leave I2C usable. */
    adv7280_i2c_write(&i2c, 0x0f, 0x00);
    gpio3_data = qtest_readl(qts, GPIO3_BASE + GPIO_DATA) &
                 ~GPIO_ADV7280_PWRDWN;
    qtest_writel(qts, GPIO3_BASE + GPIO_DATA, gpio3_data);
    gpio3_direction = qtest_readl(qts, GPIO3_BASE + GPIO_DIRECTION) |
                      GPIO_ADV7280_PWRDWN;
    qtest_writel(qts, GPIO3_BASE + GPIO_DIRECTION, gpio3_direction);
    adv7280_i2c_read(&i2c, 0x11, &value, 1);
    g_assert_cmphex(value, ==, 0x42);
    gpio3_data |= GPIO_ADV7280_PWRDWN;
    qtest_writel(qts, GPIO3_BASE + GPIO_DATA, gpio3_data);
    adv7280_i2c_write(&i2c, 0x0f, 0x20);
    adv7280_i2c_read(&i2c, 0x11, &value, 1);
    g_assert_cmphex(value, ==, 0x42);
    adv7280_i2c_write(&i2c, 0x0f, 0x00);

    /* MAP_SELECT: User only; other documented maps and selector 11 fail closed. */
    for (i = 0; i < ARRAY_SIZE(map_values); i++) {
        adv7280_i2c_write(&i2c, 0x0e, map_values[i]);
        adv7280_i2c_read(&i2c, 0x0e, &value, 1);
        g_assert_cmphex(value, ==, map_values[i]);
        if (map_values[i]) {
            adv7280_i2c_write_expect_nack(&i2c, ADV7280_ADDR,
                                          non_user_subaddress,
                                          sizeof(non_user_subaddress), 0);
        }
    }
    adv7280_i2c_write(&i2c, 0x0e, 0x00);

    /* Unsupported subaddresses are NACKed at the subaddress byte. */
    adv7280_i2c_write_expect_nack(&i2c, ADV7280_ADDR, invalid_subaddress,
                                  sizeof(invalid_subaddress), 0);

    /* RESET_N shorter than 5 ms preserves state; 5 ms restores defaults. */
    gpio4_data = qtest_readl(qts, GPIO4_BASE + GPIO_DATA) |
                 GPIO_ADV7280_RESET_N;
    adv7280_i2c_write(&i2c, 0x00, 0x6b);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA,
                 gpio4_data & ~GPIO_ADV7280_RESET_N);
    qtest_clock_step(qts, 4000000);
    adv7280_i2c_address_expect_nack(&i2c);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, gpio4_data);
    adv7280_i2c_address_expect_ack(&i2c);
    qtest_clock_step(qts, 5000000);
    adv7280_i2c_read(&i2c, 0x00, &value, 1);
    g_assert_cmphex(value, ==, 0x6b);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA,
                 gpio4_data & ~GPIO_ADV7280_RESET_N);
    qtest_clock_step(qts, 5000000);
    adv7280_i2c_address_expect_nack(&i2c);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, gpio4_data);
    adv7280_i2c_address_expect_ack(&i2c);
    qtest_clock_step(qts, 5000000);
    adv7280_i2c_read(&i2c, 0x00, &value, 1);
    g_assert_cmphex(value, ==, 0x0e);
    adv7280_check_reset_registers(&i2c, reset_regs, reset_values,
                                  ARRAY_SIZE(reset_regs));

    /* NACK during the 2 ms reset, then honor the 5 ms recommended wait. */
    adv7280_i2c_write_expect_nack(&i2c, ADV7280_ADDR, software_reset,
                                  sizeof(software_reset), 1);
    adv7280_i2c_address_expect_nack(&i2c);
    qtest_clock_step(qts, 2000000);
    adv7280_i2c_address_expect_ack(&i2c);
    qtest_clock_step(qts, 5000000);
    adv7280_i2c_read(&i2c, 0x00, &value, 1);
    g_assert_cmphex(value, ==, 0x0e);
    adv7280_i2c_read(&i2c, 0x0f, &value, 1);
    g_assert_cmphex(value, ==, 0x20);
    adv7280_check_reset_registers(&i2c, reset_regs, reset_values,
                                  ARRAY_SIZE(reset_regs));

    /* Captured raw GPIO outputs route to GPIO1_4 and GPIO4_15. */
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "intrq-level-high", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "intrq-level-high", false);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "vst-level-high", true);
    g_assert_cmphex(qtest_readl(qts, GPIO4_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_VST, ==, GPIO_ADV7280_VST);
    qtest_qom_set_bool(qts, ADV7280_QOM_PATH, "vst-level-high", false);
    g_assert_cmphex(qtest_readl(qts, GPIO4_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_VST, ==, 0);

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "map=0 reg=0x11 value=0x42"));
    g_assert_nonnull(strstr(trace, "map=2"));
    g_assert_nonnull(strstr(trace, "map=3 reg=0x00 is_write=0"));
    g_assert_nonnull(strstr(trace, "effective=1"));
    g_assert_nonnull(strstr(trace, "effective=0"));
    g_assert_nonnull(strstr(trace, "reg=0x05 is_write=0"));
    g_assert_nonnull(strstr(trace, "software asserted=1 applied=1"));
    g_assert_nonnull(strstr(trace, "asserted=1 applied=1"));
    g_assert_nonnull(strstr(trace, "intrq level=1"));
    g_assert_nonnull(strstr(trace, "vst level=1"));
    g_assert_nonnull(strstr(trace,
                           "input_locked=1 fsc_locked=1"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_st1633i(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;
    IMXI2C i2c;
    uint8_t status;
    uint8_t resolution[3];
    uint8_t firmware[4];
    uint8_t identity[3];
    uint8_t value;
    uint8_t points[5];
    const uint8_t point_sample[] = { 0x00, 0xa1, 0xab, 0x2d, 0 };

    trace_fd = g_file_open_tmp("came-xts7-st1633i-trace-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=st1633i_register_read "
                      "-trace enable=st1633i_register_write "
                      "-trace enable=st1633i_unimplemented "
                      "-trace enable=st1633i_touch_update "
                      "-trace enable=st1633i_irq "
                      "-trace enable=st1633i_reset_pin "
                      "-trace file=%s", trace_path);
    imx_i2c_init(&i2c, qts, I2C3_BASE);

    /* IDENTITY_READ, PROBE_SEQUENCE: captured driver probe values. */
    st1633i_i2c_read(&i2c, ST1633I_STATUS, &status, 1);
    g_assert_cmphex(status, ==, 0);
    st1633i_i2c_read(&i2c, ST1633I_RESOLUTION, resolution,
                     sizeof(resolution));
    g_assert_cmphex(resolution[0], ==, 0x42);
    g_assert_cmphex(resolution[1], ==, 0x00);
    g_assert_cmphex(resolution[2], ==, 0x58);
    g_assert_cmpuint(((resolution[0] & 0xf0) << 4) | resolution[1], ==,
                     1024);
    g_assert_cmpuint(((resolution[0] & 0x0f) << 8) | resolution[2], ==,
                     600);
    st1633i_i2c_read(&i2c, ST1633I_CHIP_ID, identity, sizeof(identity));
    g_assert_cmphex(identity[0], ==, 6);
    g_assert_cmphex(identity[1], ==, 21);
    g_assert_cmphex(identity[2], ==, 12);
    st1633i_i2c_read(&i2c, ST1633I_FW_REVISION, firmware,
                     sizeof(firmware));
    g_assert_cmphex(firmware[0], ==, 5);
    g_assert_cmphex(firmware[1], ==, 11);
    g_assert_cmphex(firmware[2], ==, 3);
    g_assert_cmphex(firmware[3], ==, 23);
    /* The driver selects protocol A from chip ID 6 and reads sensing at 0xf0. */
    st1633i_i2c_read(&i2c, ST1633I_SENSING_MODE, &value, 1);
    g_assert_cmphex(value & 0x03, ==, 2);
    /* Generic I2C_PROTOCOL (0x3e) is not read by the captured chip-ID path. */
    st1633i_i2c_read(&i2c, 0x3e, &value, 1);
    g_assert_cmphex(value, ==, 0);
    st1633i_i2c_read(&i2c, ST1633I_MAX_TOUCHES, &value, 1);
    g_assert_cmphex(value, ==, 1);

    /* Reserved offsets return zero and captured identity bytes stay read-only. */
    st1633i_i2c_read(&i2c, 0x0a, &value, 1);
    g_assert_cmphex(value, ==, 0);
    st1633i_i2c_write(&i2c, 0x0a, 0x5a);
    /* This single-contact protocol-A variant has no protocol-B slot 1. */
    st1633i_i2c_read(&i2c, 0x16, &value, 1);
    g_assert_cmphex(value, ==, 0);
    st1633i_i2c_write(&i2c, 0x16, 0x5a);
    st1633i_i2c_read(&i2c, 0x16, &value, 1);
    g_assert_cmphex(value, ==, 0);
    st1633i_i2c_write(&i2c, ST1633I_CHIP_ID, 0);
    st1633i_i2c_read(&i2c, ST1633I_CHIP_ID, &value, 1);
    g_assert_cmphex(value, ==, 6);

    /* TOUCH_RELEASE: idle has no valid point and IRQ is deasserted high. */
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points), (uint8_t[5]){ 0 }, 5);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);

    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");
    qtest_writel(qts, GPIO1_BASE + GPIO_INTERRUPT_MASK, GPIO_TOUCH_INT);
    /* TOUCH_ASSERT: report one protocol-A point with its four-byte stride. */
    qtest_qom_set_uint32(qts, ST1633I_QOM_PATH, "touch-x", 0x2ab);
    qtest_qom_set_uint32(qts, ST1633I_QOM_PATH, "touch-y", 0x12d);
    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    g_assert_true(qtest_get_irq(qts, GPIO1_LOW_IRQ));
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points), point_sample,
                    sizeof(point_sample));
    /* Protocol A uses a four-byte stride; byte 4 is ignored by the driver. */
    g_assert_cmphex(points[4], ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_INTERRUPT_STATUS) &
                    GPIO_TOUCH_INT, ==, GPIO_TOUCH_INT);
    qtest_writel(qts, GPIO1_BASE + GPIO_INTERRUPT_STATUS, GPIO_TOUCH_INT);
    g_assert_false(qtest_get_irq(qts, GPIO1_LOW_IRQ));

    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", false);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    qtest_writel(qts, GPIO1_BASE + GPIO_INTERRUPT_STATUS, GPIO_TOUCH_INT);
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmphex(points[1] & 0x80, ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);

    /* Host coordinates outside the captured panel dimensions are clamped. */
    qtest_qom_set_uint32(qts, ST1633I_QOM_PATH, "touch-x", UINT32_MAX);
    qtest_qom_set_uint32(qts, ST1633I_QOM_PATH, "touch-y", UINT32_MAX);
    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", true);
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points),
                    ((uint8_t[]) { 0x00, 0xb2, 0xff, 0x57, 0 }), 5);
    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", false);

    /* HARDWARE_RESET: GPIO4_14 is the captured active-low reset input. */
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, GPIO_TOUCH_RESET);
    qtest_writel(qts, GPIO4_BASE + GPIO_DIRECTION, GPIO_TOUCH_RESET);
    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", true);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    st1633i_i2c_write(&i2c, ST1633I_DEVICE_CONTROL, 0x5a);
    st1633i_i2c_read(&i2c, ST1633I_DEVICE_CONTROL, &value, 1);
    g_assert_cmphex(value, ==, 0x5a);
    /* Datasheet reset needs a full 1 us low pulse; 999 ns is ignored. */
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, 0);
    qtest_clock_step(qts, 999);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, GPIO_TOUCH_RESET);
    st1633i_i2c_read(&i2c, ST1633I_DEVICE_CONTROL, &value, 1);
    g_assert_cmphex(value, ==, 0x5a);
    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", false);
    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", true);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, 0);
    qtest_clock_step(qts, 1000);
    qtest_qom_set_bool(qts, ST1633I_QOM_PATH, "touch-active", true);
    st1633i_i2c_read(&i2c, ST1633I_FINGERS, &value, 1);
    g_assert_cmphex(value, ==, 0);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, GPIO_TOUCH_RESET);
    st1633i_i2c_read(&i2c, ST1633I_DEVICE_CONTROL, &value, 1);
    g_assert_cmphex(value, ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points), (uint8_t[5]){ 0 }, 5);
    qtest_writel(qts, GPIO4_BASE + GPIO_DATA, GPIO_TOUCH_RESET);
    st1633i_i2c_read(&i2c, ST1633I_CHIP_ID, identity, sizeof(identity));
    g_assert_cmphex(identity[0], ==, 6);
    g_assert_cmphex(identity[1], ==, 21);
    g_assert_cmphex(identity[2], ==, 12);
    st1633i_i2c_read(&i2c, ST1633I_SENSING_MODE, &value, 1);
    g_assert_cmphex(value, ==, 2);

    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "reg=0xf4 value=0x06"));
    g_assert_nonnull(strstr(trace, "reg=0x04 value=0x42"));
    g_assert_nonnull(strstr(trace, "reg=0x0a is_write=0 value=0x00"));
    g_assert_nonnull(strstr(trace, "reg=0x0a is_write=1 value=0x5a"));
    g_assert_nonnull(strstr(trace, "reg=0x3e is_write=0 value=0x00"));
    g_assert_nonnull(strstr(trace, "reg=0x16 is_write=0 value=0x00"));
    g_assert_nonnull(strstr(trace, "reg=0x16 is_write=1 value=0x5a"));
    g_assert_nonnull(strstr(trace, "reg=0xf4 is_write=1 value=0x00"));
    g_assert_nonnull(strstr(trace, "active=1 x=683 y=301"));
    g_assert_nonnull(strstr(trace, "active=1 x=1023 y=599"));
    g_assert_nonnull(strstr(trace, "asserted=1"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_st1633i_host_input(void)
{
    uint8_t points[5];
    const uint8_t no_contact[5] = { 0 };
    QTestState *qts = qtest_init("-machine came-xts7 -display none");
    IMXI2C i2c;

    imx_i2c_init(&i2c, qts, I2C3_BASE);
    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");
    qtest_writel(qts, GPIO1_BASE + GPIO_INTERRUPT_MASK, GPIO_TOUCH_INT);

    /* A QMP absolute pointer press becomes a panel-coordinate report. */
    qtest_qmp_assert_success(qts,
        "{'execute':'input-send-event','arguments':{'events':["
        "{'type':'abs','data':{'axis':'x','value':32767}},"
        "{'type':'abs','data':{'axis':'y','value':0}},"
        "{'type':'btn','data':{'down':true,'button':'left'}}]}}");
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    g_assert_true(qtest_get_irq(qts, GPIO1_LOW_IRQ));
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points),
                    ((uint8_t[]) { 0x00, 0xb0, 0xff, 0x00, 0x00 }), 5);
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);
    qtest_writel(qts, GPIO1_BASE + GPIO_INTERRUPT_STATUS, GPIO_TOUCH_INT);
    g_assert_false(qtest_get_irq(qts, GPIO1_LOW_IRQ));

    /* A move while held generates a new falling IRQ and updated coordinates. */
    qtest_qmp_assert_success(qts,
        "{'execute':'input-send-event','arguments':{'events':["
        "{'type':'abs','data':{'axis':'x','value':16384}},"
        "{'type':'abs','data':{'axis':'y','value':32767}}]}}");
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points),
                    ((uint8_t[]) { 0x00, 0x92, 0xff, 0x57, 0x00 }), 5);
    qtest_writel(qts, GPIO1_BASE + GPIO_INTERRUPT_STATUS, GPIO_TOUCH_INT);

    /* Release is itself reported so Linux can emit BTN_TOUCH-up. */
    qtest_qmp_assert_success(qts,
        "{'execute':'input-send-event','arguments':{'events':["
        "{'type':'btn','data':{'down':false,'button':'left'}}]}}");
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    st1633i_i2c_read(&i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points), no_contact, sizeof(no_contact));
    g_assert_cmphex(qtest_readl(qts, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);
    qtest_writel(qts, GPIO1_BASE + GPIO_INTERRUPT_STATUS, GPIO_TOUCH_INT);
    g_assert_false(qtest_get_irq(qts, GPIO1_LOW_IRQ));
    qtest_quit(qts);
}

static void test_came_xts7_st1633i_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    uint8_t points[5];
    int fd;
    QTestState *src;
    QTestState *dst;
    IMXI2C src_i2c;
    IMXI2C dst_i2c;
    uint8_t value;
    const uint8_t released_points[] = { 0, 0, 0, 0, 0 };
    const uint8_t expected[] = { 0x00, 0x91, 0x55, 0x51, 0x00 };

    fd = g_file_open_tmp("came-xts7-st1633i-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_init("-machine came-xts7 -rtc clock=vm");
    dst = qtest_init("-machine came-xts7 -rtc clock=vm -incoming defer");
    imx_i2c_init(&src_i2c, src, I2C3_BASE);
    imx_i2c_init(&dst_i2c, dst, I2C3_BASE);

    qtest_irq_intercept_in(src, "/machine/soc/a9mpcore/gic");
    qtest_irq_intercept_in(dst, "/machine/soc/a9mpcore/gic");
    qtest_writel(src, GPIO1_BASE + GPIO_INTERRUPT_MASK, GPIO_TOUCH_INT);
    qtest_qom_set_uint32(src, ST1633I_QOM_PATH, "touch-x", 0x155);
    qtest_qom_set_uint32(src, ST1633I_QOM_PATH, "touch-y", 0x151);
    qtest_qom_set_bool(src, ST1633I_QOM_PATH, "touch-active", true);
    g_assert_cmphex(qtest_readl(src, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    g_assert_true(qtest_get_irq(src, GPIO1_LOW_IRQ));

    /* Migrate while the qualified reset timer is pending. */
    qtest_writel(src, GPIO4_BASE + GPIO_DATA, GPIO_TOUCH_RESET);
    qtest_writel(src, GPIO4_BASE + GPIO_DIRECTION, GPIO_TOUCH_RESET);
    st1633i_i2c_write(&src_i2c, ST1633I_DEVICE_CONTROL, 0x5a);
    qtest_writel(src, GPIO4_BASE + GPIO_DATA, 0);
    qtest_clock_step(src, 500);

    pcf8563_migrate(src, dst, uri);

    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    st1633i_i2c_read(&dst_i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points), expected, sizeof(expected));
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_INTERRUPT_STATUS) &
                    GPIO_TOUCH_INT, ==, GPIO_TOUCH_INT);
    qtest_writel(dst, GPIO1_BASE + GPIO_INTERRUPT_STATUS, GPIO_TOUCH_INT);
    g_assert_false(qtest_get_irq(dst, GPIO1_LOW_IRQ));

    qtest_clock_step(dst, 1000);
    qtest_writel(dst, GPIO4_BASE + GPIO_DATA, GPIO_TOUCH_RESET);
    st1633i_i2c_read(&dst_i2c, ST1633I_DEVICE_CONTROL, &value, 1);
    g_assert_cmphex(value, ==, 0);
    st1633i_i2c_read(&dst_i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmpmem(points, sizeof(points), released_points,
                    sizeof(released_points));
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);

    qtest_qom_set_bool(dst, ST1633I_QOM_PATH, "touch-active", false);
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, ==, 0);
    qtest_writel(dst, GPIO1_BASE + GPIO_INTERRUPT_STATUS, GPIO_TOUCH_INT);
    st1633i_i2c_read(&dst_i2c, ST1633I_KEYS, points, sizeof(points));
    g_assert_cmphex(points[1] & 0x80, ==, 0);
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_TOUCH_INT, !=, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void sgtl5000_i2c_write(IMXI2C *i2c, uint16_t reg,
                               const uint16_t *values, size_t nvalues)
{
    uint8_t *buffer = g_malloc(2 + 2 * nvalues);
    size_t i;

    buffer[0] = reg >> 8;
    buffer[1] = reg;
    for (i = 0; i < nvalues; i++) {
        buffer[2 + 2 * i] = values[i] >> 8;
        buffer[3 + 2 * i] = values[i];
    }
    i2c->parent.send(&i2c->parent, SGTL5000_ADDR, buffer,
                     2 + 2 * nvalues);
    g_free(buffer);
}

static void sgtl5000_i2c_read(IMXI2C *i2c, uint16_t reg,
                              uint8_t *buffer, uint16_t length)
{
    uint8_t address[] = { reg >> 8, reg };

    i2c->parent.send(&i2c->parent, SGTL5000_ADDR, address, sizeof(address));
    i2c->parent.recv(&i2c->parent, SGTL5000_ADDR, buffer, length);
}

static void sgtl5000_i2c_read_repeated_start(IMXI2C *i2c, uint16_t reg,
                                              uint8_t *buffer,
                                              uint16_t length)
{
    QTestState *qts = i2c->parent.qts;
    uint8_t control = I2CR_IEN | I2CR_IIEN | I2CR_MSTA | I2CR_MTX |
                      I2CR_TXAK;
    uint8_t status;
    uint8_t address[] = { reg >> 8, reg };
    size_t i;

    g_assert_cmpuint(length, >, 0);

    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control);
    qtest_writeb(qts, i2c->addr + I2DR_ADDR, SGTL5000_ADDR << 1);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert((status & I2SR_IIF) != 0);
    g_assert((status & I2SR_RXAK) == 0);
    qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);

    for (i = 0; i < sizeof(address); i++) {
        qtest_writeb(qts, i2c->addr + I2DR_ADDR, address[i]);
        status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
        g_assert((status & I2SR_IIF) != 0);
        g_assert((status & I2SR_RXAK) == 0);
        qtest_writeb(qts, i2c->addr + I2SR_ADDR, 0);
    }

    /* Keep master mode asserted and set RSTA to issue a repeated START. */
    qtest_writeb(qts, i2c->addr + I2CR_ADDR, control | I2CR_RSTA);
    status = qtest_readb(qts, i2c->addr + I2SR_ADDR);
    g_assert((status & I2SR_IBB) != 0);

    /* The regular receive helper issues the read address without a new STOP. */
    i2c->parent.recv(&i2c->parent, SGTL5000_ADDR, buffer, length);
}

static void test_came_xts7_adv7280_intrq_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    uint8_t value;
    uint32_t gpio4_data;
    uint32_t gpio4_direction;
    int fd;
    QTestState *src;
    QTestState *dst;
    IMXI2C src_i2c;
    IMXI2C dst_i2c;

    fd = g_file_open_tmp("came-xts7-adv7280-intrq-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M -rtc clock=vm");
    dst = qtest_initf("-machine came-xts7 -m 16M -rtc clock=vm "
                      "-incoming defer");
    imx_i2c_init(&src_i2c, src, I2C2_BASE);
    imx_i2c_init(&dst_i2c, dst, I2C2_BASE);

    gpio4_data = qtest_readl(src, GPIO4_BASE + GPIO_DATA) |
                 GPIO_ADV7280_RESET_N;
    qtest_writel(src, GPIO4_BASE + GPIO_DATA, gpio4_data);
    gpio4_direction = qtest_readl(src, GPIO4_BASE + GPIO_DIRECTION) |
                      GPIO_ADV7280_RESET_N;
    qtest_writel(src, GPIO4_BASE + GPIO_DIRECTION, gpio4_direction);
    qtest_clock_step(src, 5000000);

    adv7280_i2c_write(&src_i2c, 0x0e, 0x20);
    adv7280_i2c_write(&src_i2c, 0x40, 0x01);
    adv7280_i2c_write(&src_i2c, 0x44, 0x03);
    adv7280_i2c_write(&src_i2c, 0x0e, 0x00);
    qtest_qom_set_bool(src, ADV7280_QOM_PATH, "input-locked", true);
    g_assert_cmphex(qtest_readl(src, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    qtest_clock_step(src, 50);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    qtest_clock_step(dst, 54);
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, 0);
    qtest_clock_step(dst, 1);
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);

    qtest_qom_set_bool(dst, ADV7280_QOM_PATH, "input-locked", false);
    adv7280_i2c_read(&dst_i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x02);
    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, GPIO1_BASE + GPIO_PAD_STATUS) &
                    GPIO_ADV7280_INTRQ, ==, GPIO_ADV7280_INTRQ);
    gpio4_data = qtest_readl(dst, GPIO4_BASE + GPIO_DATA) |
                 GPIO_ADV7280_RESET_N;
    qtest_writel(dst, GPIO4_BASE + GPIO_DATA, gpio4_data);
    gpio4_direction = qtest_readl(dst, GPIO4_BASE + GPIO_DIRECTION) |
                      GPIO_ADV7280_RESET_N;
    qtest_writel(dst, GPIO4_BASE + GPIO_DIRECTION, gpio4_direction);
    qtest_clock_step(dst, 5000000);
    adv7280_i2c_read(&dst_i2c, 0x10, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    adv7280_i2c_write(&dst_i2c, 0x0e, 0x20);
    adv7280_i2c_read(&dst_i2c, 0x40, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    adv7280_i2c_read(&dst_i2c, 0x42, &value, 1);
    g_assert_cmphex(value, ==, 0x00);
    adv7280_i2c_read(&dst_i2c, 0x44, &value, 1);
    g_assert_cmphex(value, ==, 0x00);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_sgtl5000(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;
    IMXI2C i2c;
    const uint16_t control_words[] = { 0x1234, 0xabcd };
    const uint16_t target_dig_power[] = { 0x0063 };
    const uint16_t target_clock_ctrl[] = { 0x0023 };
    const uint16_t target_i2s_ctrl[] = { 0x01b0 };
    const uint16_t target_sss_ctrl[] = { 0x0010 };
    const uint16_t target_linreg_ctrl[] = { 0x0008 };
    const uint16_t target_pll_ctrl[] = { 0x8312 };
    const uint16_t target_clk_top_ctrl[] = { 0x0008 };
    const uint16_t target_line_out_ctrl[] = { 0x0322 };
    const uint16_t target_line_out_vol[] = { 0x0404 };
    const uint16_t power_value[] = { 0x57fb };
    const uint16_t all_ones[] = { 0xffff };
    const uint16_t target_dac_volume[] = { 0x5a5e };
    const uint16_t target_adc_volume[] = { 0x00a0 };
    const uint16_t target_hp_volume[] = { 0x4040 };
    const uint16_t target_analog_ctrl[] = { 0x0022, 0x0026 };
    const uint16_t target_ref_ctrl[] = { 0x0120 };
    const uint16_t target_mic_ctrl[] = { 0x0002 };
    const uint16_t alternate_id[] = { 0xdead };
    const uint16_t outside_value[] = { 0xbeef };
    static const struct {
        uint16_t offset;
        uint16_t reset;
        uint16_t ro;
    } active_registers[] = {
        { SGTL5000_CHIP_DIG_POWER, 0x0000, 0xff80 },
        { SGTL5000_CHIP_CLK_CTRL, 0x0008, 0xffc0 },
        { SGTL5000_CHIP_I2S_CTRL, 0x0010, 0xfe00 },
        { SGTL5000_CHIP_SSS_CTRL, 0x0010, 0x0000 },
        { SGTL5000_CHIP_LINREG_CTRL, 0x0000, 0xff80 },
        { SGTL5000_CHIP_ADCDAC_CTRL, 0x020c, 0xfc00 },
        { SGTL5000_CHIP_DAC_VOL, 0x3c3c, 0x0000 },
        { SGTL5000_CHIP_ANA_ADC_CTRL, 0x0000, 0xfe00 },
        { SGTL5000_CHIP_ANA_HP_CTRL, 0x1818, 0x8080 },
        { SGTL5000_CHIP_ANA_CTRL, 0x0111, 0xfe88 },
        { SGTL5000_CHIP_REF_CTRL, 0x0000, 0xfe00 },
        { SGTL5000_CHIP_MIC_CTRL, 0x0000, 0xfc8c },
        { SGTL5000_CHIP_LINE_OUT_CTRL, 0x0000, 0xf0c0 },
        { SGTL5000_CHIP_LINE_OUT_VOL, 0x0404, 0xe0e0 },
        { SGTL5000_CHIP_ANA_POWER, 0x7060, 0x0000 },
        { SGTL5000_CHIP_PLL_CTRL, 0x5000, 0x0000 },
        { SGTL5000_CHIP_CLK_TOP_CTRL, 0x0000, 0xf000 },
        { SGTL5000_CHIP_ANA_STATUS, 0x0000, 0xffff },
        { SGTL5000_CHIP_SHORT_CTRL, 0x0000, 0x8880 },
        { SGTL5000_DAP_CTRL, 0x0000, 0xffee },
        { SGTL5000_DAP_PEQ, 0x0000, 0xfff8 },
        { SGTL5000_DAP_BASS_ENHANCE, 0x0040, 0xfe8e },
        { SGTL5000_DAP_BASS_ENH_CTRL, 0x051f, 0xc080 },
        { SGTL5000_DAP_AUDIO_EQ, 0x0000, 0xfffc },
        { SGTL5000_DAP_SURROUND, 0x0040, 0xff8c },
        { SGTL5000_DAP_EQ_BAND0, 0x002f, 0xff80 },
        { SGTL5000_DAP_EQ_BAND1, 0x002f, 0xff80 },
        { SGTL5000_DAP_EQ_BAND2, 0x002f, 0xff80 },
        { SGTL5000_DAP_EQ_BAND3, 0x002f, 0xff80 },
        { SGTL5000_DAP_EQ_BAND4, 0x002f, 0xff80 },
        { SGTL5000_DAP_MAIN_CHAN, 0x8000, 0x0000 },
        { SGTL5000_DAP_MIX_CHAN, 0x0000, 0x0000 },
        { SGTL5000_DAP_AVC_CTRL, 0x5100, 0x8cde },
        { SGTL5000_DAP_AVC_THRESHOLD, 0x1473, 0x0000 },
        { SGTL5000_DAP_AVC_ATTACK, 0x0028, 0xf000 },
        { SGTL5000_DAP_AVC_DECAY, 0x0050, 0xf000 },
    };
    static const struct {
        uint16_t offset;
        uint16_t reset;
        uint16_t target;
    } target_dap_registers[] = {
        { SGTL5000_DAP_CTRL, 0x0000, 0x0000 },
        { SGTL5000_DAP_PEQ, 0x0000, 0x0000 },
        { SGTL5000_DAP_BASS_ENHANCE, 0x0040, 0x0040 },
        { SGTL5000_DAP_BASS_ENH_CTRL, 0x051f, 0x051f },
        { SGTL5000_DAP_AUDIO_EQ, 0x0000, 0x0000 },
        { SGTL5000_DAP_SURROUND, 0x0040, 0x0040 },
        { SGTL5000_DAP_EQ_BAND0, 0x002f, 0x002f },
        { SGTL5000_DAP_EQ_BAND1, 0x002f, 0x002f },
        { SGTL5000_DAP_EQ_BAND2, 0x002f, 0x002f },
        { SGTL5000_DAP_EQ_BAND3, 0x002f, 0x002f },
        { SGTL5000_DAP_EQ_BAND4, 0x002f, 0x002f },
        { SGTL5000_DAP_MAIN_CHAN, 0x8000, 0x8000 },
        { SGTL5000_DAP_MIX_CHAN, 0x0000, 0x0000 },
        { SGTL5000_DAP_AVC_THRESHOLD, 0x1473, 0x1473 },
        { SGTL5000_DAP_AVC_ATTACK, 0x0028, 0x0028 },
        { SGTL5000_DAP_AVC_DECAY, 0x0050, 0x0050 },
    };
    uint8_t id[2];
    uint8_t words[4];
    uint8_t readback[2];
    uint8_t incomplete[] = { 0x00, 0x24, 0xaa };
    size_t i;

    trace_fd = g_file_open_tmp("came-xts7-sgtl5000-trace-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=sgtl5000_reset "
                      "-trace enable=sgtl5000_register_read "
                      "-trace enable=sgtl5000_register_write "
                      "-trace enable=sgtl5000_unimplemented "
                      "-trace file=%s", trace_path);
    imx_i2c_init(&i2c, qts, I2C2_BASE);

    /* CHIP_ID returns the captured part and revision bytes, MSB first. */
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ID, id, sizeof(id));
    g_assert_cmphex(id[0], ==, 0xa0);
    g_assert_cmphex(id[1], ==, 0x11);

    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_PAD_STRENGTH, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x015f);

    /* SGTL5000_RESET: the active control defaults come from the data sheet. */
    for (i = 0; i < ARRAY_SIZE(active_registers); i++) {
        uint16_t expected;

        sgtl5000_i2c_read(&i2c, active_registers[i].offset, readback,
                          sizeof(readback));
        g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==,
                        active_registers[i].reset);

        sgtl5000_i2c_write(&i2c, active_registers[i].offset, all_ones,
                           ARRAY_SIZE(all_ones));
        sgtl5000_i2c_read(&i2c, active_registers[i].offset, readback,
                          sizeof(readback));
        expected = (uint16_t)(UINT16_MAX & ~active_registers[i].ro) |
                   (active_registers[i].reset & active_registers[i].ro);
        if (active_registers[i].offset == SGTL5000_CHIP_SSS_CTRL) {
            expected &= ~0x0003;
        }
        g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==,
                        expected);
    }

    /* Table 23 documents these upper reserved bits as read/write. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_PAD_STRENGTH,
                       (uint16_t[]){ 0xc15f }, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_PAD_STRENGTH, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0xc15f);

    /* Captured Linux writes CHIP_PAD_STRENGTH=0x015f during probe. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_PAD_STRENGTH,
                       (uint16_t[]){ 0x015f }, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_PAD_STRENGTH, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x015f);

    /* Start the ALSA control translation from documented reset defaults. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_PAD_STRENGTH, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x015f);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_LINE_OUT_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0000);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_LINE_OUT_VOL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0404);

    /* DAP registers expose documented state; the DSP itself is not modeled. */
    for (i = 0; i < ARRAY_SIZE(target_dap_registers); i++) {
        sgtl5000_i2c_read(&i2c, target_dap_registers[i].offset, readback,
                          sizeof(readback));
        g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==,
                        target_dap_registers[i].reset);
        if (target_dap_registers[i].offset == SGTL5000_DAP_BASS_ENHANCE) {
            sgtl5000_i2c_write(&i2c, SGTL5000_DAP_BASS_ENHANCE,
                               (uint16_t[]){ 0x0060 }, 1);
            sgtl5000_i2c_read(&i2c, SGTL5000_DAP_BASS_ENHANCE, readback,
                              sizeof(readback));
            g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==,
                            0x0060);
        }
        sgtl5000_i2c_write(&i2c, target_dap_registers[i].offset,
                           (uint16_t[]){ target_dap_registers[i].target }, 1);
        sgtl5000_i2c_read(&i2c, target_dap_registers[i].offset, readback,
                          sizeof(readback));
        g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==,
                        target_dap_registers[i].target);
    }

    /* Linux's cached 0x0510 write is masked by the Table 56 RO bits. */
    sgtl5000_i2c_write(&i2c, SGTL5000_DAP_AVC_CTRL,
                       (uint16_t[]){ 0x0510 }, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_DAP_AVC_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0100);
    sgtl5000_i2c_write(&i2c, SGTL5000_DAP_AVC_CTRL,
                       (uint16_t[]){ 0x51ff }, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_DAP_AVC_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x5121);

    /* Status bits have no modeled PLL/short-detect producer. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_ANA_STATUS,
                       (uint16_t[]){ 0x0017 }, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_STATUS, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0000);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_REF_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0000);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_SHORT_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0000);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_REF_CTRL,
                       target_ref_ctrl, ARRAY_SIZE(target_ref_ctrl));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_REF_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0120);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_STATUS, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0000);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_REF_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0000);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_SHORT_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0000);
    sgtl5000_i2c_read(&i2c, SGTL5000_DAP_AVC_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x5100);

    /* Captured Linux sets CHIP_LINREG_CTRL.D_PROGRAMMING to 0x8. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_LINREG_CTRL,
                       target_linreg_ctrl, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_LINREG_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0008);

    /* Target regmap values match the documented line-output configuration. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_LINE_OUT_CTRL,
                       target_line_out_ctrl, ARRAY_SIZE(target_line_out_ctrl));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_LINE_OUT_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0322);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_LINE_OUT_VOL,
                       target_line_out_vol, ARRAY_SIZE(target_line_out_vol));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_LINE_OUT_VOL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0404);

    /* Captured Linux sets CHIP_REF_CTRL.VAG_VAL from the measured VDDA. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_REF_CTRL,
                       target_ref_ctrl, ARRAY_SIZE(target_ref_ctrl));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_REF_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0120);

    /* CHIP_SSS_CTRL.I2S_SELECT is write-only and reads back as zero. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_SSS_CTRL, all_ones, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_SSS_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0xfffc);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_SSS_CTRL,
                       target_sss_ctrl, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_SSS_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0010);

    /* The captured driver configures the PLL divisor before PLL_POWERUP. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_PLL_CTRL, target_pll_ctrl, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_PLL_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x8312);
    /* INPUT_FREQ_DIV2 is set in the captured clock-top control word. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_CLK_TOP_CTRL,
                       target_clk_top_ctrl, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_CLK_TOP_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0008);

    /* The target regmap reports CHIP_DIG_POWER=0x0063 during active streams. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_DIG_POWER,
                       target_dig_power, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_DIG_POWER, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0063);

    /* The captured codec configuration selects this I2S control word. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_I2S_CTRL,
                       target_i2s_ctrl, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_I2S_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x01b0);

    /*
     * The captured Linux probe fully writes HP/ADC ZC bits, clearing the
     * other writable reset bits. The selected LINE_IN mux then sets bit 2.
     */
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0111);
    g_assert_cmphex((((uint16_t)readback[0] << 8) | readback[1]) & 0x0040,
                    ==, 0);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_ANA_CTRL,
                       &target_analog_ctrl[0], 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0022);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_ANA_CTRL,
                       &target_analog_ctrl[1], 1);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_DAC_VOL, target_dac_volume, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_DAC_VOL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x5a5e);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_ANA_ADC_CTRL,
                       target_adc_volume, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_ADC_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x00a0);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_ANA_HP_CTRL, target_hp_volume, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_HP_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x4040);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0026);
    g_assert_cmphex((((uint16_t)readback[0] << 8) | readback[1]) & 0x0066,
                    ==, 0x0026);
    g_assert_cmphex((((uint16_t)readback[0] << 8) | readback[1]) & 0x0040,
                    ==, 0);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_MIC_CTRL, target_mic_ctrl, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_MIC_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0002);

    /* The real Linux codec probe uses a repeated-START register read. */
    sgtl5000_i2c_read_repeated_start(&i2c, SGTL5000_CHIP_ID,
                                     id, sizeof(id));
    g_assert_cmphex(id[0], ==, 0xa0);
    g_assert_cmphex(id[1], ==, 0x11);

    /* CHIP_ID is read-only. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_ID, alternate_id,
                       ARRAY_SIZE(alternate_id));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ID, id, sizeof(id));
    g_assert_cmphex(id[0], ==, 0xa0);
    g_assert_cmphex(id[1], ==, 0x11);

    /* Two complete words write and read back with address auto-increment. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_CLK_CTRL, control_words,
                       ARRAY_SIZE(control_words));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_CLK_CTRL, words, sizeof(words));
    g_assert_cmphex(words[0], ==, 0x00);
    g_assert_cmphex(words[1], ==, 0x34);
    g_assert_cmphex(words[2], ==, 0x01);
    g_assert_cmphex(words[3], ==, 0xcd);

    /* An incomplete I2C data pair does not commit its high byte. */
    i2c.parent.send(&i2c.parent, SGTL5000_ADDR, incomplete,
                    sizeof(incomplete));
    sgtl5000_i2c_read(&i2c, 0x0024, readback, sizeof(readback));
    g_assert_cmphex(readback[0], ==, 0x00);
    g_assert_cmphex(readback[1], ==, 0x26);

    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_ANA_POWER, power_value,
                       ARRAY_SIZE(power_value));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ANA_POWER, readback,
                      sizeof(readback));
    g_assert_cmphex(readback[0], ==, 0x57);
    g_assert_cmphex(readback[1], ==, 0xfb);

    /* Driver powers the configured PLL before selecting it in CHIP_CLK_CTRL. */
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_CLK_CTRL, target_clock_ctrl, 1);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_CLK_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==, 0x0023);

    /* Out-of-window reads are zero and writes are discarded by policy. */
    sgtl5000_i2c_write(&i2c, SGTL5000_MAX_REG_OFFSET + 2, outside_value,
                       ARRAY_SIZE(outside_value));
    sgtl5000_i2c_read(&i2c, SGTL5000_MAX_REG_OFFSET + 2,
                      readback, sizeof(readback));
    g_assert_cmphex(readback[0], ==, 0x00);
    g_assert_cmphex(readback[1], ==, 0x00);
    sgtl5000_i2c_write(&i2c, SGTL5000_CHIP_CLK_CTRL + 1, outside_value,
                       ARRAY_SIZE(outside_value));
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_CLK_CTRL + 1,
                      readback, sizeof(readback));
    g_assert_cmphex(readback[0], ==, 0x00);
    g_assert_cmphex(readback[1], ==, 0x00);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_ID, id, sizeof(id));
    g_assert_cmphex(id[0], ==, 0xa0);
    g_assert_cmphex(id[1], ==, 0x11);
    sgtl5000_i2c_read(&i2c, SGTL5000_CHIP_CLK_CTRL, readback,
                      sizeof(readback));
    g_assert_cmphex(readback[0], ==, 0x00);
    g_assert_cmphex(readback[1], ==, 0x08);
    for (i = 0; i < ARRAY_SIZE(active_registers); i++) {
        sgtl5000_i2c_read(&i2c, active_registers[i].offset, readback,
                          sizeof(readback));
        g_assert_cmphex(((uint16_t)readback[0] << 8) | readback[1], ==,
                        active_registers[i].reset);
    }

    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "reg=0x0000 value=0xa011"));
    g_assert_nonnull(strstr(trace, "reg=0x0002 value=0x0063"));
    g_assert_nonnull(strstr(trace, "reg=0x0004 value=0x0023"));
    g_assert_nonnull(strstr(trace, "reg=0x0004 value=0x0034"));
    g_assert_nonnull(strstr(trace, "reg=0x0006 value=0x01b0"));
    g_assert_nonnull(strstr(trace, "reg=0x000a value=0xfffc"));
    g_assert_nonnull(strstr(trace, "reg=0x000a value=0x0010"));
    g_assert_nonnull(strstr(trace, "reg=0x0026 value=0x0008"));
    g_assert_nonnull(strstr(trace, "reg=0x002c value=0x0322"));
    g_assert_nonnull(strstr(trace, "reg=0x002e value=0x0404"));
    g_assert_nonnull(strstr(trace, "reg=0x0032 value=0x8312"));
    g_assert_nonnull(strstr(trace, "reg=0x0034 value=0x0008"));
    g_assert_nonnull(strstr(trace, "reg=0x0036 value=0x0000"));
    g_assert_nonnull(strstr(trace, "reg=0x0104 value=0x0060"));
    g_assert_nonnull(strstr(trace, "reg=0x0124 value=0x0100"));
    g_assert_nonnull(strstr(trace, "reg=0x0124 value=0x5121"));
    for (i = 0; i < ARRAY_SIZE(target_dap_registers); i++) {
        g_autofree gchar *expected =
            g_strdup_printf("reg=0x%04x value=0x%04x",
                            target_dap_registers[i].offset,
                            target_dap_registers[i].target);

        g_assert_nonnull(strstr(trace, expected));
    }
    g_assert_nonnull(strstr(trace, "reg=0x0006 value=0x01cd"));
    g_assert_nonnull(strstr(trace, "reg=0x0030 value=0x57fb"));
    g_assert_cmpuint(count_trace_events(trace,
                                       "sgtl5000_unimplemented"), ==, 4);
    g_assert_cmpuint(count_trace_events(trace, "sgtl5000_reset"), ==, 4);
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_gpc(void)
{
    static const uint32_t imr_offsets[] = {
        GPC_IMR1, GPC_IMR2, GPC_IMR3, GPC_IMR4,
    };
    static const uint32_t imr_values[] = {
        0xaaaaaaaa, 0x55555555, 0x12345678, 0x87654321,
    };
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;
    size_t i;

    trace_fd = g_file_open_tmp("came-xts7-gpc-trace-XXXXXX", &trace_path,
                               NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=imx6_gpc_reset "
                      "-trace enable=imx6_gpc_register_read "
                      "-trace enable=imx6_gpc_register_write "
                      "-trace enable=imx6_gpc_unimplemented "
                      "-trace enable=imx6_gpc_cntr_complete "
                      "-trace file=%s", trace_path);

    /* GPC_CNTR reset is defined by the i.MX6Solo/DualLite Rev.3 manual. */
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PGC_CTRL), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PUPSCR), ==,
                    0x00000f01);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PDNSCR), ==,
                    0x00000101);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 0);
    /* GPC_IMR1_WRITE through GPC_IMR4_WRITE */
    for (i = 0; i < ARRAY_SIZE(imr_offsets); i++) {
        g_assert_cmphex(qtest_readl(qts, GPC_BASE + imr_offsets[i]), ==, 0);
        qtest_writel(qts, GPC_BASE + imr_offsets[i], imr_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(imr_offsets); i++) {
        g_assert_cmphex(qtest_readl(qts, GPC_BASE + imr_offsets[i]), ==,
                        imr_values[i]);
    }

    /* GPC_CNTR bit 20 reads one, bit 21 is GPCIRQM, bits 1:0 self-clear. */
    qtest_writel(qts, GPC_BASE + GPC_CNTR, 0x00200002);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00300000);
    qtest_writel(qts, GPC_BASE + GPC_CNTR, 0x00000001);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);

    /* Reserved bits are ignored and the read-only-one bit cannot be cleared. */
    qtest_writel(qts, GPC_BASE + GPC_CNTR, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00300000);
    qtest_writel(qts, GPC_BASE + GPC_CNTR, 0x00000000);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    qtest_writeb(qts, GPC_BASE + GPC_CNTR, 0xff);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    qtest_writew(qts, GPC_BASE + GPC_CNTR, 0xffff);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    qtest_writel(qts, GPC_BASE + GPC_CNTR + 1, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);

    /* PGC_GPU_CTRL_WRITE, PGC_GPU_PUPSCR_WRITE, PGC_GPU_PDNSCR_WRITE */
    qtest_writel(qts, GPC_BASE + GPC_GPU_PGC_CTRL, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PGC_CTRL), ==, 1);
    qtest_writel(qts, GPC_BASE + GPC_GPU_PUPSCR, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PUPSCR), ==,
                    0x00003f3f);
    qtest_writel(qts, GPC_BASE + GPC_GPU_PDNSCR, 0x00001234);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PDNSCR), ==,
                    0x00001234);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 0);

    /* GPC_RULE_UNIMPLEMENTED_READ / GPC_RULE_UNIMPLEMENTED_WRITE */
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + 0x100), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + 0x100), ==, 0);
    qtest_writel(qts, GPC_BASE + 0x100, 0xdeadbeef);
    qtest_writel(qts, GPC_BASE + 0x100, 0xcafebabe);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + 0x100), ==, 0);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    for (i = 0; i < ARRAY_SIZE(imr_offsets); i++) {
        g_assert_cmphex(qtest_readl(qts, GPC_BASE + imr_offsets[i]), ==, 0);
    }
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PGC_CTRL), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PUPSCR), ==,
                    0x00000f01);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PDNSCR), ==,
                    0x00000101);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 0);
    /* Reset clears diagnostic suppression, so the same offset logs again. */
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + 0x100), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + 0x100), ==, 0);
    qtest_writel(qts, GPC_BASE + 0x100, 0xdeadbeef);
    qtest_writel(qts, GPC_BASE + 0x100, 0xcafebabe);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_gpc_unimplemented"), ==, 4);
    g_assert_cmpuint(count_trace_events(trace,
                         "offset 0x100 is_write 0"), ==, 2);
    g_assert_cmpuint(count_trace_events(trace,
                         "offset 0x100 is_write 1"), ==, 2);
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_gpc_cntr_complete"), ==, 4);
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_gpc_register_write"), ==, 11);
    g_assert_nonnull(strstr(trace, "imx6_gpc_register_read"));
    g_assert_nonnull(strstr(trace, "imx6_gpc_reset"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_gpc_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    const char *legacy_binary = g_getenv("CAME_XTS7_GPC_LEGACY_QEMU");
    g_autofree gchar *current_binary = g_strdup(g_getenv("QTEST_QEMU_BINARY"));
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-gpc-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    if (legacy_binary) {
        g_assert_nonnull(current_binary);
        g_setenv("QTEST_QEMU_BINARY", legacy_binary, TRUE);
    }
    src = qtest_initf("-machine came-xts7 -m 16M");
    if (legacy_binary) {
        g_setenv("QTEST_QEMU_BINARY", current_binary, TRUE);
        qtest_writel(src, GPC_BASE + GPC_CNTR, 0x80a5ffff);
        g_assert_cmphex(qtest_readl(src, GPC_BASE + GPC_CNTR), ==,
                        0x80a5fffc);
    } else {
        qtest_writel(src, GPC_BASE + GPC_CNTR, 0x00200003);
        g_assert_cmphex(qtest_readl(src, GPC_BASE + GPC_CNTR), ==,
                        0x00300000);
    }
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, GPC_BASE + GPC_IMR4, 0xa55a0123);
    pcf8563_migrate(src, dst, uri);

    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_CNTR), ==, 0x00300000);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_IMR4), ==, 0xa55a0123);
    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_IMR4), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_mmdc(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;

    trace_fd = g_file_open_tmp("came-xts7-mmdc-trace-XXXXXX", &trace_path,
                               NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=imx6_mmdc_register_read "
                      "-trace enable=imx6_mmdc_register_write "
                      "-trace enable=imx6_mmdc_mapsr_transition "
                      "-trace enable=imx6_mmdc_unimplemented "
                      "-trace enable=imx6_mmdc_reset "
                      "-trace file=%s", trace_path);

    /* MMDC_RULE_MDMISC_DDR_TYPE: values are taken from the captured DCD. */
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MDMISC), ==,
                    MMDC_BOOT_MDMISC);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MAPSR), ==,
                    MMDC_BOOT_MAPSR);
    g_assert_cmphex(qtest_readl(qts, MMDC1_BASE), ==, 0);

    /* MMDC_RULE_MAPSR_AUTO_POWER_SAVE: emulator completion policy. */
    qtest_writel(qts, MMDC0_BASE + MMDC_MAPSR, MMDC_BOOT_MAPSR);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MAPSR), ==,
                    MMDC_BOOT_MAPSR | MMDC_MAPSR_PSS);
    qtest_writel(qts, MMDC0_BASE + MMDC_MAPSR,
                 MMDC_BOOT_MAPSR | MMDC_MAPSR_PSS | MMDC_MAPSR_PSD);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MAPSR), ==,
                    MMDC_BOOT_MAPSR | MMDC_MAPSR_PSD);

    /* PSS is status; an unsupported width/alignment does not change MAPSR. */
    qtest_writeb(qts, MMDC0_BASE + MMDC_MAPSR, 0xff);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MAPSR), ==,
                    MMDC_BOOT_MAPSR | MMDC_MAPSR_PSD);
    qtest_writel(qts, MMDC0_BASE + MMDC_MAPSR + 1, 0);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MAPSR), ==,
                    MMDC_BOOT_MAPSR | MMDC_MAPSR_PSD);

    /* MDMISC retains writes in the register-access subset. */
    qtest_writel(qts, MMDC0_BASE + MMDC_MDMISC, 0);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MDMISC), ==, 0);
    qtest_writel(qts, MMDC0_BASE + MMDC_MDMISC, MMDC_BOOT_MDMISC);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MDMISC), ==,
                    MMDC_BOOT_MDMISC);

    /* MMDC_RULE_UNIMPLEMENTED_READ / MMDC_RULE_UNIMPLEMENTED_WRITE */
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + 0x100), ==, 0);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + 0x100), ==, 0);
    qtest_writel(qts, MMDC0_BASE + 0x100, 0xdeadbeef);
    qtest_writel(qts, MMDC0_BASE + 0x100, 0xcafebabe);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + 0x100), ==, 0);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MDMISC), ==,
                    MMDC_BOOT_MDMISC);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + MMDC_MAPSR), ==,
                    MMDC_BOOT_MAPSR);
    /* Reset clears unimplemented-access suppression state. */
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + 0x100), ==, 0);
    g_assert_cmphex(qtest_readl(qts, MMDC0_BASE + 0x100), ==, 0);
    qtest_writel(qts, MMDC0_BASE + 0x100, 0xdeadbeef);
    qtest_writel(qts, MMDC0_BASE + 0x100, 0xcafebabe);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_mmdc_unimplemented"), ==, 4);
    g_assert_cmpuint(count_trace_events(trace,
                         "offset 0x100 is_write 0"), ==, 2);
    g_assert_cmpuint(count_trace_events(trace,
                         "offset 0x100 is_write 1"), ==, 2);
    g_assert_cmpuint(count_trace_events(trace,
                         "imx6_mmdc_mapsr_transition"), ==, 2);
    g_assert_nonnull(strstr(trace, "automatic power saving enabled 1"));
    g_assert_nonnull(strstr(trace, "automatic power saving enabled 0"));
    g_assert_nonnull(strstr(trace, "offset 0x18 value 0x11740"));
    g_assert_nonnull(strstr(trace, "offset 0x404 value 0x11006"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ssi1(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;

    trace_fd = g_file_open_tmp("came-xts7-ssi-trace-XXXXXX", &trace_path,
                               NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=imx6_ssi_register_read "
                      "-trace enable=imx6_ssi_register_write "
                      "-trace enable=imx6_ssi_unimplemented "
                      "-trace enable=imx6_ssi_invalid_access "
                      "-trace enable=imx6_ssi_tx0_fifo "
                      "-trace enable=imx6_ssi_reset -trace file=%s",
                      trace_path);

    /* SSI1_RESET: documented i.MX6SDL register reset values. */
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SCR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_STCR), ==, 0x200);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRCR), ==, 0x200);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810081);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);

    /* Probe-format values from the captured NXP fsl_ssi driver. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0x1058);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x20d);
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0x20d);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 0x00dd00dd);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SCR), ==, 0x1058);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_STCR), ==, 0x20d);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRCR), ==, 0x20d);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00dd00dd);

    /* RegisterInfo masks reserved bits and read-only FIFO count fields. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0xffffffff);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0xffffffff);
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0xffffffff);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SCR), ==, 0x1dff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_STCR), ==, 0x3ff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRCR), ==, 0x7ff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00ff00ff);

    /* SSI1_INVALID_ACCESS: strict width/alignment policy does not mutate. */
    qtest_writeb(qts, SSI1_BASE + SSI_SCR, 0x5a);
    (void)qtest_readw(qts, SSI1_BASE + SSI_SCR);
    qtest_writel(qts, SSI1_BASE + SSI_SCR + 1, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SCR), ==, 0x1dff);

    /* STX0 reads remain placeholders; SISR reports the modeled status bits. */
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + 0x00), ==, 0);
    qtest_writel(qts, SSI1_BASE + 0x00, 0xdeadbeef);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + 0x00), ==, 0);
    qtest_writel(qts, SSI1_BASE + 0x00, 0xcafebabe);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00ff02ff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x2002);
    qtest_writel(qts, SSI1_BASE + SSI_SISR, 0xcafebabe);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x2002);
    qtest_writel(qts, SSI1_BASE + SSI_SISR, 1);

    /* Unsupported accesses do not change any modeled control register. */
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SCR), ==, 0x1dff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_STCR), ==, 0x3ff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRCR), ==, 0x7ff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00ff02ff);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SCR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_STCR), ==, 0x200);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRCR), ==, 0x200);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810081);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);

    /* SSI1 Tx FIFO0 holds up to 15 words when enabled, otherwise one. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    for (unsigned i = 0; i < 16; i++) {
        qtest_writel(qts, SSI1_BASE + 0x00, i);
    }
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810f81);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0);
    qtest_writel(qts, SSI1_BASE + 0x00, 0xfeedface);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810f81);
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810081);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810081);

    /* TFE0 follows empty FIFO slots and the programmed TFWM0 threshold. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 13);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);
    qtest_writel(qts, SSI1_BASE + 0x00, 0x11111111);
    qtest_writel(qts, SSI1_BASE + 0x00, 0x22222222);
    /* 13 empty slots meets TFWM0=13; TDE0 clears after data is written. */
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x2003);
    qtest_writel(qts, SSI1_BASE + 0x00, 0x33333333);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x2002);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 12);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x2003);
    for (unsigned i = 3; i < 15; i++) {
        qtest_writel(qts, SSI1_BASE + 0x00, i);
    }
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x2002);

    /* STX0 supports the manual's 8-, 16-, and 32-bit data accesses. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writeb(qts, SSI1_BASE + 0x00, 0x5a);
    qtest_writew(qts, SSI1_BASE + 0x00, 0x1234);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810281);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");

    /* Without TFEN0, STX0 is a one-word holding register. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    qtest_writel(qts, SSI1_BASE + 0x00, 0x12345678);
    qtest_writel(qts, SSI1_BASE + 0x00, 0x87654321);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x00810181);
    /* Disabled-FIFO TFE0 stays high by the documented model policy. */
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x2003);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");

    /* Reset clears the once-per-offset/direction diagnostic suppression. */
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + 0x00), ==, 0);
    qtest_writel(qts, SSI1_BASE + 0x00, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + 0x00), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);
    qtest_writel(qts, SSI1_BASE + SSI_SISR, 0x87654321);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);

    qtest_qmp_assert_success(qts, "{ 'execute': 'quit' }");
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_ssi_unimplemented"), ==, 5);
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_ssi_tx0_fifo"), ==, 38);
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_ssi_invalid_access"), ==, 3);
    g_assert_nonnull(strstr(trace,
                            "offset 0x00000010 value 0x00001058"));
    g_assert_nonnull(strstr(trace,
                            "offset 0x0000001c value 0x0000020d"));
    g_assert_nonnull(strstr(trace,
                            "offset 0x00000020 value 0x0000020d"));
    g_assert_nonnull(strstr(trace,
                            "offset 0x0000002c value 0x00dd00dd"));
    g_assert_nonnull(strstr(trace, "offset 0x0 is_write 0"));
    g_assert_nonnull(strstr(trace, "offset 0x0 is_write 1"));
    g_assert_nonnull(strstr(trace, "offset 0x14 is_write 1"));
    g_assert_nonnull(strstr(trace,
                            "imx6_ssi_register_read "
                            "offset 0x00000014 value 0x00002003"));
    g_assert_nonnull(strstr(trace,
                            "imx6_ssi_register_read "
                            "offset 0x00000014 value 0x00002002"));
    g_assert_cmpuint(count_trace_events(trace,
                                        "offset 0x0 is_write 0"), ==, 2);
    g_assert_cmpuint(count_trace_events(trace,
                                        "offset 0x0 is_write 1"), ==, 1);
    g_assert_cmpuint(
        count_trace_events(trace,
                           "imx6_ssi_register_read offset 0x00000014"),
        >=, 10);
    g_assert_cmpuint(count_trace_events(trace,
                                        "offset 0x14 is_write 1"), ==, 2);
    g_assert_nonnull(strstr(trace, "imx6_ssi_reset"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static uint32_t ssi1_qom_get_shifted_word(QTestState *qts)
{
    QDict *response = qtest_qmp(qts,
        "{ 'execute': 'qom-get', 'arguments': { 'path': %s, "
        "'property': %s } }", SSI1_QOM_PATH, "tx0-shifted-word");
    uint32_t value = qdict_get_int(response, "return");

    qobject_unref(response);
    return value;
}

static void test_came_xts7_ssi1_tx0_shift(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");

    qtest_irq_intercept_out_named(qts, SSI1_QOM_PATH, "tx0-dma-req");
    qtest_writel(qts, SSI1_BASE + SSI_SCR, SSI_SCR_SSIEN | SSI_SCR_TE);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 14);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TFE0IE | SSI_SIER_TDMAE);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000000e);

    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x11223344);
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0xaabbccdd);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000020e);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR) & 1, ==, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR) & (1U << 12),
                    ==, 0);
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==,
                    0x11223344);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000010e);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & (1U << 12));
    g_assert_true(qtest_get_irq(qts, 0));

    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x778899aa);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & (1U << 12));
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==,
                    0xaabbccdd);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & (1U << 12));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000010e);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==, 0x778899aa);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000000e);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==, 0x778899aa);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    qtest_writel(qts, SSI1_BASE + SSI_SCR, SSI_SCR_SSIEN | SSI_SCR_TE);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 14);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TFE0IE | SSI_SIER_TDMAE);
    for (uint32_t i = 0; i < 15; i++) {
        qtest_writel(qts, SSI1_BASE + SSI_STX0, i);
    }
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 8 & 0xf,
                    ==, 15);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==, 0);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & (1U << 12));
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0xabcdef01);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & (1U << 12));
    for (uint32_t i = 1; i < 15; i++) {
        qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
        g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==, i);
        if (i == 14) {
            g_assert_true(qtest_get_irq(qts, 0));
            g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & 1);
        }
    }
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==, 0xabcdef01);

    qtest_writel(qts, SSI1_BASE + SSI_SCR, SSI_SCR_SSIEN);
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x55667788);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(qts), ==,
                    0xabcdef01);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000010e);

    qtest_quit(qts);
}

static void test_came_xts7_ssi1_tx0_shift_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ssi1-tx0-shift-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");

    qtest_writel(src, SSI1_BASE + SSI_SCR, SSI_SCR_SSIEN | SSI_SCR_TE);
    qtest_writel(src, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(src, SSI1_BASE + SSI_SFCSR, 14);
    qtest_writel(src, SSI1_BASE + SSI_STX0, 0x11223344);
    qtest_writel(src, SSI1_BASE + SSI_STX0, 0xaabbccdd);
    qtest_qom_set_bool(src, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(src), ==, 0x11223344);
    g_assert_true(qtest_readl(src, SSI1_BASE + SSI_SISR) & (1U << 12));
    g_assert_cmphex(qtest_readl(src, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000010e);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(ssi1_qom_get_shifted_word(dst), ==, 0x11223344);
    g_assert_true(qtest_readl(dst, SSI1_BASE + SSI_SISR) & (1U << 12));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000010e);
    qtest_qom_set_bool(dst, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_cmphex(ssi1_qom_get_shifted_word(dst), ==, 0xaabbccdd);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SFCSR), ==,
                    0x0000000e);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_irq(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;
    uint32_t tie = SSI_SIER_TIE | 0x3003;

    trace_fd = g_file_open_tmp("came-xts7-ssi1-irq-trace-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_ssi_irq -trace file=%s",
                      trace_path);
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SIER), ==, 0x3003);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SIER, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SIER), ==,
                    0x01ffffff);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, 0x3003);

    qtest_writel(qts, SSI1_BASE + SSI_SCR, 3);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, tie & ~SSI_SIER_TFE0IE);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SIER, tie);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));

    qtest_writel(qts, SSI1_BASE + SSI_SIER, 0x3003);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SIER, tie);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 3);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));

    for (unsigned i = 0; i < 15; i++) {
        qtest_writel(qts, SSI1_BASE + SSI_STX0, i);
    }
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SIER), ==, 0x3003);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));

    /* With FIFO0 disabled, TDE0 and TDE0IE select the transmit IRQ. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 3);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TDE0IE);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_TIE);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TDE0IE);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0xdeadbeef);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0xcafebabe);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "imx6_ssi_irq level 1"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_irq level 0"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ssi1_irq_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    uint32_t tie = SSI_SIER_TIE | 0x3003;

    fd = g_file_open_tmp("came-xts7-ssi1-irq-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, IMX6_GIC_QOM_PATH);
    qtest_irq_intercept_in(dst, IMX6_GIC_QOM_PATH);

    qtest_writel(src, SSI1_BASE + SSI_SCR, 3);
    qtest_writel(src, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(src, SSI1_BASE + SSI_SIER, tie);
    g_assert_true(qtest_get_irq(src, SSI_IRQ_SPI));
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SIER), ==, tie);
    g_assert_true(qtest_get_irq(dst, SSI_IRQ_SPI));

    for (unsigned i = 0; i < 15; i++) {
        qtest_writel(dst, SSI1_BASE + SSI_STX0, i);
    }
    g_assert_false(qtest_get_irq(dst, SSI_IRQ_SPI));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_last_slot(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint32_t tx_enables = SSI_SIER_TIE | SSI_SIER_TLSIE;
    uint32_t rx_enables = SSI_SIER_RIE | SSI_SIER_RLSIE;
    uint32_t both = SSI_SISR_TLS | SSI_SISR_RLS;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));

    /* The host event inputs do not synthesize a slot while TX/RX is off. */
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx-last-slot", true);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "rx-last-slot", true);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & both);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));

    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | 2);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, tx_enables);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx-last-slot", true);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TLS);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RLS);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TLS);

    /* TIE without TLSIE suppresses the TX last-slot interrupt. */
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_TIE);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx-last-slot", true);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TLS);

    /* TLS status is independent of both interrupt enables. */
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_TLSIE);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx-last-slot", true);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TLS);

    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | 4);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, rx_enables);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "rx-last-slot", true);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RLS);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RLS);

    /* RIE and RLSIE independently qualify the RX last-slot interrupt. */
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RLSIE);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "rx-last-slot", true);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RLS);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RIE);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "rx-last-slot", true);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RLS);

    /* One read clears both latched indications and their IRQ contribution. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | 2 | 4);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 tx_enables | rx_enables);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx-last-slot", true);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "rx-last-slot", true);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR) & both, ==, both);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR) & both, ==, 0);

    /* SSIEN clear is an SSI reset and discards both event latches. */
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx-last-slot", true);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "rx-last-slot", true);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR) & both, ==, 0);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR) & both, ==, 0);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_quit(qts);
}

static void test_came_xts7_ssi1_last_slot_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    uint32_t status = SSI_SISR_TLS | SSI_SISR_RLS;
    uint32_t enables = SSI_SIER_TIE | SSI_SIER_TLSIE |
                       SSI_SIER_RIE | SSI_SIER_RLSIE;

    fd = g_file_open_tmp("came-xts7-ssi1-last-slot-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, IMX6_GIC_QOM_PATH);
    qtest_irq_intercept_in(dst, IMX6_GIC_QOM_PATH);

    qtest_writel(src, SSI1_BASE + SSI_SCR, 1 | 2 | 4);
    qtest_writel(src, SSI1_BASE + SSI_SIER, enables);
    qtest_qom_set_bool(src, SSI1_QOM_PATH, "tx-last-slot", true);
    qtest_qom_set_bool(src, SSI1_QOM_PATH, "rx-last-slot", true);
    g_assert_true(qtest_get_irq(src, SSI_IRQ_SPI));
    pcf8563_migrate(src, dst, uri);

    g_assert_true(qtest_get_irq(dst, SSI_IRQ_SPI));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SISR) & status, ==,
                    status);
    g_assert_false(qtest_get_irq(dst, SSI_IRQ_SPI));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SISR) & status, ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_dma_req(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd = g_file_open_tmp("came-xts7-ssi1-dma-trace-XXXXXX",
                                   &trace_path, NULL);
    QTestState *qts;

    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=imx6_ssi_dma_req -trace file=%s",
                      trace_path);

    qtest_irq_intercept_out_named(qts, "/machine/soc/ssi1", "tx0-dma-req");
    g_assert_false(qtest_get_irq(qts, 0));

    /* The SISR reset row sets TDE0, which qualifies TDMAE here. */
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_TDMAE);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 3);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x12345678);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x12345679);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_true(qtest_get_irq(qts, 0));

    /* Enabled FIFO requests follow TFE0 and its programmed watermark. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 15);
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x87654321);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 14);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_SIER, 0);
    g_assert_false(qtest_get_irq(qts, 0));

    /* With FIFO0 disabled, TXSR transfer sets TDE0 and an STX write clears. */
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_TDMAE);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 3);
    qtest_qom_set_bool(qts, SSI1_QOM_PATH, "tx0-shift", true);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x87654322);
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "imx6_ssi_dma_req tx level 1"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_dma_req tx level 0"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ssi1_sdma_event_wiring(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd = g_file_open_tmp("came-xts7-ssi1-sdma-event-XXXXXX",
                                   &trace_path, NULL);
    QTestState *qts;

    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=imx6_sdma_event "
                      "-trace enable=imx6_sdma_event_pending -trace file=%s",
                      trace_path);

    /* SSI1 TX0/RX0 events 38/37 select the captured channels 1/2. */
    qtest_writel(qts, SDMA_BASE + SDMA_CHNENBL0 + 37 * 4, 1U << 2);
    qtest_writel(qts, SDMA_BASE + SDMA_CHNENBL0 + 38 * 4, 1U << 1);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVTPEND), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVT_MIRROR2), ==, 0);

    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_TDMAE);
    qtest_writel(qts, SSI1_BASE + SSI_SCR, SSI_SCR_SSIEN | SSI_SCR_TE);
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x12345678);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVTPEND), ==,
                    1U << 1);

    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RDMAE);
    qtest_writel(qts, SSI1_BASE + SSI_SCR, SSI_SCR_SSIEN | SSI_SCR_RE);
    qtest_qom_set_uint32(qts, "/machine/soc/ssi1", "rx0-input-word",
                         0x89abcdef);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVTPEND), ==,
                    (1U << 1) | (1U << 2));
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVT_MIRROR2), ==,
                    (1U << (37 - 32)) | (1U << (38 - 32)));
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVT_MIRROR2), ==, 0);
    qtest_writel(qts, SDMA_BASE + SDMA_H_EVTPEND, 1U << 1);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVTPEND), ==,
                    1U << 2);
    qtest_writel(qts, SDMA_BASE + SDMA_H_EVTPEND, 1U << 2);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVTPEND), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX0), ==,
                    0x89abcdef);

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "imx6_sdma_event event 38 level 1"));
    g_assert_nonnull(strstr(trace, "imx6_sdma_event event 38 level 0"));
    g_assert_nonnull(strstr(trace, "imx6_sdma_event event 37 level 1"));
    g_assert_nonnull(strstr(trace, "imx6_sdma_event event 37 level 0"));
    g_assert_nonnull(strstr(trace,
                            "imx6_sdma_event_pending event 38 "
                            "channels 0x00000002 pending 0x00000002"));
    g_assert_nonnull(strstr(trace,
                            "imx6_sdma_event_pending event 37 "
                            "channels 0x00000004 pending 0x00000006"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ssi1_dma_req_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ssi1-dma-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");

    qtest_writel(src, SDMA_BASE + SDMA_CHNENBL0 + 38 * 4, 1U << 1);
    qtest_writel(src, SSI1_BASE + SSI_SIER, SSI_SIER_TDMAE);
    g_assert_cmphex(qtest_readl(src, SDMA_BASE + SDMA_H_EVTPEND), ==,
                    1U << 1);
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SIER), ==,
                    SSI_SIER_TDMAE);
    g_assert_cmphex(qtest_readl(dst, SDMA_BASE + SDMA_H_EVTPEND), ==,
                    1U << 1);
    g_assert_cmphex(qtest_readl(dst, SDMA_BASE + SDMA_H_EVT_MIRROR2), ==,
                    1U << (38 - 32));
    g_assert_cmphex(qtest_readl(dst, SDMA_BASE + SDMA_H_EVT_MIRROR2), ==, 0);
    qtest_writel(dst, SDMA_BASE + SDMA_H_EVTPEND, 1U << 1);
    g_assert_cmphex(qtest_readl(dst, SDMA_BASE + SDMA_H_EVTPEND), ==, 0);
    qtest_writel(dst, SSI1_BASE + SSI_SCR, 1);
    qtest_writel(dst, SSI1_BASE + SSI_STX0, 0xabcdef01);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_tx1_fifo(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd = g_file_open_tmp("came-xts7-ssi1-tx1-trace-XXXXXX",
                                   &trace_path, NULL);
    QTestState *qts;
    uint32_t status;

    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_ssi_invalid_access "
                      "-trace enable=imx6_ssi_tx1_fifo "
                      "-trace file=%s", trace_path);
    qtest_irq_intercept_out_named(qts, "/machine/soc/ssi1", "tx0-dma-req");

    status = qtest_readl(qts, SSI1_BASE + SSI_SISR);
    g_assert_true(status & SSI_SISR_TFE1);
    g_assert_true(status & SSI_SISR_TDE1);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 0);
    g_assert_false(qtest_get_irq(qts, 0));

    /* FIFO1 is invalid unless TCH_EN selects two-channel mode. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 0x11223344);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 0);

    /* Single holding-register mode uses TDE1; a pending write clears it. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR,
                 1 | 2 | SSI_SCR_TCH_EN);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 15);
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x01020304);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TDE1IE | SSI_SIER_TDMAE);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TDE1);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 0x55667788);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 1);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TDE1);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 0xaabbccdd);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 1);

    /* Enabled FIFO1 TFE1 and the shared TDMAE request follow TFWM1. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SCR,
                 1 | 2 | SSI_SCR_TCH_EN);
    qtest_writel(qts, SSI1_BASE + SSI_STCR,
                 0x80 | SSI_STCR_TFEN1);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, (13U << 16) | 15);
    qtest_writel(qts, SSI1_BASE + SSI_STX0, 0x01020304);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TFE1IE | SSI_SIER_TDE1IE |
                 SSI_SIER_TDMAE);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TFE1);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 1);
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 2);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TFE1);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 2);
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 3);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_TFE1);
    g_assert_false(qtest_get_irq(qts, 0));
    for (unsigned i = 3; i < 15; i++) {
        qtest_writel(qts, SSI1_BASE + SSI_STX1, i);
    }
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 15);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 15);

    /* FIFO0 is unchanged and can independently qualify the same TX request. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | 2);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0x80);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 15);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_TDMAE);
    g_assert_true(qtest_get_irq(qts, 0));

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                           "imx6_ssi_invalid_access offset 0x4 "
                           "size 4 is_write 1"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_tx1_fifo count 15 overflow 1"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);

    qts = qtest_init("-machine came-xts7 -m 16M");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, SSI1_BASE + SSI_SCR,
                 1 | 2 | SSI_SCR_TCH_EN);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, SSI_STCR_TFEN1);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 13U << 16);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TFE1IE | SSI_SIER_TDE1IE);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 1);
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 2);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_STX1, 3);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TFE1IE);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SCR,
                 1 | 2 | SSI_SCR_TCH_EN);
    qtest_writel(qts, SSI1_BASE + SSI_STCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TDE1IE);
    g_assert_true(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    g_assert_false(qtest_get_irq(qts, SSI_IRQ_SPI));
    qtest_quit(qts);
}

static void test_came_xts7_ssi1_tx1_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ssi1-tx1-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_out_named(src, "/machine/soc/ssi1", "tx0-dma-req");
    qtest_irq_intercept_out_named(dst, "/machine/soc/ssi1", "tx0-dma-req");

    qtest_writel(src, SSI1_BASE + SSI_SCR, 1 | 2 | SSI_SCR_TCH_EN);
    qtest_writel(src, SSI1_BASE + SSI_STCR,
                 0x80 | SSI_STCR_TFEN1);
    qtest_writel(src, SSI1_BASE + SSI_SFCSR, (13U << 16) | 15);
    qtest_writel(src, SSI1_BASE + SSI_STX0, 0x01020304);
    qtest_writel(src, SSI1_BASE + SSI_SIER,
                 SSI_SIER_TIE | SSI_SIER_TFE1IE | SSI_SIER_TDE1IE |
                 SSI_SIER_TDMAE);
    qtest_writel(src, SSI1_BASE + SSI_STX1, 1);
    qtest_writel(src, SSI1_BASE + SSI_STX1, 2);
    g_assert_cmphex(qtest_readl(src, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 2);
    g_assert_true(qtest_get_irq(src, 0));

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 2);
    g_assert_true(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_TFE1);
    g_assert_true(qtest_get_irq(dst, 0));
    qtest_writel(dst, SSI1_BASE + SSI_STX1, 3);
    g_assert_false(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_TFE1);
    g_assert_false(qtest_get_irq(dst, 0));
    qtest_writel(dst, SSI1_BASE + SSI_SCR, 0);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SFCSR) >> 24 & 0xf,
                    ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_rx0_fifo(void)
{
    const uint32_t rff0 = 1U << 2;
    const uint32_t roe0 = 1U << 10;
    const uint32_t rdr0 = 1U << 14;
    const char *ssi = "/machine/soc/ssi1";
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd = g_file_open_tmp("came-xts7-ssi1-rx-trace-XXXXXX",
                                   &trace_path, NULL);
    QTestState *qts;

    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=imx6_ssi_rx_irq "
                      "-trace file=%s", trace_path);
    qtest_irq_intercept_out_named(qts, ssi, "rx0-dma-req");
    g_assert_false(qtest_get_irq(qts, 0));

    /* Host stimulus supplies decoded samples; the board codec is not wired. */
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 1U << 7);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 0x20);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RDMAE | SSI_SIER_RFF0IE |
                 SSI_SIER_ROE0IE);
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0xaaaaaaaa);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 12 & 0xf,
                    ==, 0);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rdr0);
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1);
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0xbbbbbbbb);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 12 & 0xf,
                    ==, 0);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rdr0);
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | (1U << 2));
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0x12345678);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 12 & 0xf,
                    ==, 1);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rdr0);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rff0);
    g_assert_false(qtest_get_irq(qts, 0));

    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0x89abcdef);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rff0);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX0), ==, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 12 & 0xf,
                    ==, 1);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX0), ==, 0x89abcdef);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rdr0);

    /* FIFO-full input is dropped and sets the manual-defined ROE0 W1C flag. */
    for (unsigned i = 0; i < 15; i++) {
        qtest_qom_set_uint32(qts, ssi, "rx0-input-word", i);
    }
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0xffffffff);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & roe0);
    qtest_writel(qts, SSI1_BASE + SSI_SISR, roe0);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & roe0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 12 & 0xf,
                    ==, 15);

    /* With FIFO0 disabled, RDMAE follows the single-word RDR0 flag. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RDMAE);
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | (1U << 2));
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0xfeedc0de);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rdr0);
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0xfacefeed);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & roe0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX0), ==, 0xfeedc0de);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_writel(qts, SSI1_BASE + SSI_SISR, roe0);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & roe0);

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "imx6_ssi_rx_irq rx level 1"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_rx_irq rx level 0"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ssi1_rx0_migration(void)
{
    const char *ssi = "/machine/soc/ssi1";
    gchar *path = NULL;
    gchar *uri;
    int fd = g_file_open_tmp("came-xts7-ssi1-rx-migration-XXXXXX", &path,
                             NULL);
    QTestState *src;
    QTestState *dst;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_out_named(src, ssi, "rx0-dma-req");
    qtest_irq_intercept_out_named(dst, ssi, "rx0-dma-req");

    qtest_writel(src, SSI1_BASE + SSI_SCR, 1 | (1U << 2));
    qtest_writel(src, SSI1_BASE + SSI_SRCR, 1U << 7);
    qtest_writel(src, SSI1_BASE + SSI_SFCSR, 0x10);
    qtest_writel(src, SSI1_BASE + SSI_SIER, SSI_SIER_RDMAE);
    qtest_qom_set_uint32(src, ssi, "rx0-input-word", 0x13579bdf);
    g_assert_true(qtest_get_irq(src, 0));

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SFCSR) >> 12 & 0xf,
                    ==, 1);
    g_assert_true(qtest_readl(dst, SSI1_BASE + SSI_SISR) & (1U << 2));
    g_assert_true(qtest_get_irq(dst, 0));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SRX0), ==, 0x13579bdf);
    g_assert_false(qtest_get_irq(dst, 0));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_rx1_fifo(void)
{
    const uint32_t scr_rx_tch = 1 | (1U << 2) | SSI_SCR_TCH_EN;
    const char *ssi = SSI1_QOM_PATH;
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd = g_file_open_tmp("came-xts7-ssi1-rx1-trace-XXXXXX",
                                   &trace_path, NULL);
    QTestState *qts;

    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 "
                      "-trace enable=imx6_ssi_rx1_input "
                      "-trace enable=imx6_ssi_rx_irq "
                      "-trace enable=imx6_ssi_rx_dma_req "
                      "-trace file=%s", trace_path);

    qtest_irq_intercept_out_named(qts, ssi, "rx0-dma-req");

    /* RX1 requires SSIEN, RE and two-channel mode. */
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0xdeadbeef);
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | (1U << 2));
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0xdeadbeef);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 0);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RDR1);

    qtest_writel(qts, SSI1_BASE + SSI_SCR, scr_rx_tch);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RDMAE | SSI_SIER_RDR1IE |
                 SSI_SIER_ROE1IE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x11223344);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 1);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RDR1);
    g_assert_true(qtest_get_irq(qts, 0));

    /* Disabled RFEN1 is a one-word SRX1 holding register. */
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x55667788);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_ROE1);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX1), ==, 0x11223344);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RDR1);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_ROE1);
    qtest_writel(qts, SSI1_BASE + SSI_SISR, SSI_SISR_ROE1);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_ROE1);
    g_assert_false(qtest_get_irq(qts, 0));

    /* FIFO1 watermark, threshold IRQ/DMA, ordered reads and full-drop W1C. */
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, SSI_SRCR_RFEN1);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 2U << 20);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RDMAE | SSI_SIER_RFF1IE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x10000000);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RDR1);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x20000000);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX1), ==, 0x10000000);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX1), ==, 0x20000000);

    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 15U << 20);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RIE |
                 SSI_SIER_ROE1IE);
    for (unsigned int i = 0; i < 15; i++) {
        qtest_qom_set_uint32(qts, ssi, "rx1-input-word", i);
    }
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 15);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_ROE1);
    qtest_writel(qts, SSI1_BASE + SSI_SISR, SSI_SISR_ROE1);
    for (unsigned int i = 0; i < 15; i++) {
        g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX1), ==, i);
    }
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 0);

    /* RDMAE is one aggregate receive request across the two enabled FIFOs. */
    qtest_writel(qts, SSI1_BASE + SSI_SRCR,
                 SSI_SRCR_RFEN0 | SSI_SRCR_RFEN1);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, (1U << 20) | 0x10);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RDMAE);
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0xaabbccdd);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x12345678);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX1), ==, 0x12345678);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX0), ==, 0xaabbccdd);
    g_assert_false(qtest_get_irq(qts, 0));

    /* Reset must discard a pending FIFO1 word and lower the shared request. */
    qtest_writel(qts, SSI1_BASE + SSI_SCR, scr_rx_tch);
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, SSI_SRCR_RFEN1);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 1U << 20);
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RDMAE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0xabcdef01);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 0);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "imx6_ssi_rx1_input"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_rx_dma_req rx0 level 1"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_rx_dma_req rx0 level 0"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_rx_irq rx level 1"));
    g_assert_nonnull(strstr(trace, "imx6_ssi_rx_irq rx level 0"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ssi1_rx1_irq(void)
{
    const char *ssi = SSI1_QOM_PATH;
    QTestState *qts = qtest_init("-machine came-xts7");

    /* Observe RX1 interrupt causes on the existing GIC SPI 46. */
    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | SSI_SCR_TCH_EN);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RDR1IE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0xdeadbeef);
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 0);
    g_assert_false(qtest_get_irq(qts, 46));

    qtest_writel(qts, SSI1_BASE + SSI_SCR,
                 1 | (1U << 2) | SSI_SCR_TCH_EN);
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RDR1IE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x10203040);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RDR1);
    g_assert_true(qtest_get_irq(qts, 46));
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SRX1), ==, 0x10203040);
    g_assert_false(qtest_get_irq(qts, 46));

    qtest_writel(qts, SSI1_BASE + SSI_SRCR, SSI_SRCR_RFEN1);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 2U << 20);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RFF1IE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x11111111);
    g_assert_false(qtest_get_irq(qts, 46));
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x22222222);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_true(qtest_get_irq(qts, 46));
    qtest_readl(qts, SSI1_BASE + SSI_SRX1);
    g_assert_false(qtest_get_irq(qts, 46));
    qtest_readl(qts, SSI1_BASE + SSI_SRX1);

    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_ROE1IE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x33333333);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x44444444);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & SSI_SISR_ROE1);
    g_assert_true(qtest_get_irq(qts, 46));
    qtest_writel(qts, SSI1_BASE + SSI_SISR, SSI_SISR_ROE1);
    g_assert_false(qtest_get_irq(qts, 46));
    qtest_readl(qts, SSI1_BASE + SSI_SRX1);

    qtest_writel(qts, SSI1_BASE + SSI_SCR,
                 1 | (1U << 2) | SSI_SCR_TCH_EN);
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 0);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RDR1IE);
    qtest_qom_set_uint32(qts, ssi, "rx1-input-word", 0x55555555);
    g_assert_true(qtest_get_irq(qts, 46));
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SSI1_BASE + SSI_SISR), ==, 0x3003);
    g_assert_false(qtest_get_irq(qts, 46));

    qtest_quit(qts);
}

static void test_came_xts7_ssi1_rx1_migration(void)
{
    const char *ssi = SSI1_QOM_PATH;
    gchar *path = NULL;
    gchar *uri;
    int fd = g_file_open_tmp("came-xts7-ssi1-rx1-migration-XXXXXX", &path,
                             NULL);
    QTestState *src;
    QTestState *dst;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_out_named(src, ssi, "rx0-dma-req");
    qtest_irq_intercept_out_named(dst, ssi, "rx0-dma-req");

    qtest_writel(src, SSI1_BASE + SSI_SCR,
                 1 | (1U << 2) | SSI_SCR_TCH_EN);
    qtest_writel(src, SSI1_BASE + SSI_SRCR, SSI_SRCR_RFEN1);
    qtest_writel(src, SSI1_BASE + SSI_SFCSR, 2U << 20);
    qtest_writel(src, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RDMAE | SSI_SIER_RFF1IE);
    qtest_qom_set_uint32(src, ssi, "rx1-input-word", 0x0badc0de);
    qtest_qom_set_uint32(src, ssi, "rx1-input-word", 0x10203040);
    for (unsigned int i = 0; i < 13; i++) {
        qtest_qom_set_uint32(src, ssi, "rx1-input-word", 0x80000000 | i);
    }
    qtest_qom_set_uint32(src, ssi, "rx1-input-word", 0xffffffff);
    g_assert_true(qtest_get_irq(src, 0));

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 15);
    g_assert_true(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_true(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_ROE1);
    g_assert_true(qtest_get_irq(dst, 0));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SRX1), ==, 0x0badc0de);
    g_assert_true(qtest_get_irq(dst, 0));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SRX1), ==, 0x10203040);
    for (unsigned int i = 0; i < 13; i++) {
        g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SRX1), ==,
                        0x80000000 | i);
    }
    g_assert_false(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_false(qtest_get_irq(dst, 0));
    qtest_writel(dst, SSI1_BASE + SSI_SISR, SSI_SISR_ROE1);
    g_assert_false(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_ROE1);
    g_assert_false(qtest_get_irq(dst, 0));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_rx1_irq_migration(void)
{
    const char *ssi = SSI1_QOM_PATH;
    gchar *path = NULL;
    gchar *uri;
    int fd = g_file_open_tmp("came-xts7-ssi1-rx1-irq-migration-XXXXXX",
                             &path, NULL);
    QTestState *src;
    QTestState *dst;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, "/machine/soc/a9mpcore/gic");
    qtest_irq_intercept_in(dst, "/machine/soc/a9mpcore/gic");

    qtest_writel(src, SSI1_BASE + SSI_SCR,
                 1 | (1U << 2) | SSI_SCR_TCH_EN);
    qtest_writel(src, SSI1_BASE + SSI_SRCR, SSI_SRCR_RFEN1);
    qtest_writel(src, SSI1_BASE + SSI_SFCSR, 2U << 20);
    qtest_writel(src, SSI1_BASE + SSI_SIER, SSI_SIER_RIE | SSI_SIER_RFF1IE);
    qtest_qom_set_uint32(src, ssi, "rx1-input-word", 0x76543210);
    qtest_qom_set_uint32(src, ssi, "rx1-input-word", 0xfedcba98);
    g_assert_true(qtest_get_irq(src, 46));

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SFCSR) >> 28 & 0xf,
                    ==, 2);
    g_assert_true(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_true(qtest_get_irq(dst, 46));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SRX1), ==, 0x76543210);
    g_assert_false(qtest_readl(dst, SSI1_BASE + SSI_SISR) & SSI_SISR_RFF1);
    g_assert_false(qtest_get_irq(dst, 46));
    g_assert_cmphex(qtest_readl(dst, SSI1_BASE + SSI_SRX1), ==, 0xfedcba98);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ssi1_rx0_irq(void)
{
    const uint32_t rff0 = 1U << 2;
    const uint32_t roe0 = 1U << 10;
    const char *ssi = "/machine/soc/ssi1";
    QTestState *qts = qtest_init("-machine came-xts7");

    /* Observe SSI1's actual connection to GIC SPI 46. */
    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");
    qtest_writel(qts, SSI1_BASE + SSI_SCR, 1 | (1U << 2));
    qtest_writel(qts, SSI1_BASE + SSI_SRCR, 1U << 7);
    qtest_writel(qts, SSI1_BASE + SSI_SFCSR, 0x20);
    qtest_writel(qts, SSI1_BASE + SSI_SIER,
                 SSI_SIER_RIE | SSI_SIER_RFF0IE);

    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0x10101010);
    g_assert_false(qtest_get_irq(qts, 46));
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0x20202020);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rff0);
    g_assert_true(qtest_get_irq(qts, 46));
    qtest_readl(qts, SSI1_BASE + SSI_SRX0);
    g_assert_false(qtest_readl(qts, SSI1_BASE + SSI_SISR) & rff0);
    g_assert_false(qtest_get_irq(qts, 46));

    /* An overrun can independently select the FIFO0 receive IRQ. */
    qtest_writel(qts, SSI1_BASE + SSI_SIER, SSI_SIER_RIE | SSI_SIER_ROE0IE);
    for (unsigned i = 0; i < 15; i++) {
        qtest_qom_set_uint32(qts, ssi, "rx0-input-word", i);
    }
    qtest_qom_set_uint32(qts, ssi, "rx0-input-word", 0xffffffff);
    g_assert_true(qtest_readl(qts, SSI1_BASE + SSI_SISR) & roe0);
    g_assert_true(qtest_get_irq(qts, 46));
    qtest_writel(qts, SSI1_BASE + SSI_SISR, roe0);
    g_assert_false(qtest_get_irq(qts, 46));

    qtest_quit(qts);
}

static void test_came_xts7_audmux(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;

    trace_fd = g_file_open_tmp("came-xts7-audmux-trace-XXXXXX", &trace_path,
                               NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 "
                      "-d guest_errors "
                      "-trace enable=imx6_audmux_register_read "
                      "-trace enable=imx6_audmux_register_write "
                      "-trace enable=imx6_audmux_unimplemented "
                      "-trace enable=imx6_audmux_invalid_access "
                      "-trace enable=imx6_audmux_reset -trace file=%s",
                      trace_path);

    /* AUDMUX_RESET: zero is the deterministic QEMU policy, not a silicon claim. */
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR4), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR4), ==, 0);

    /* AUDMUX_R1..R4: captured Linux configuration for internal port 1/external port 4. */
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PTCR1, 0x9cc00800);
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PDCR1, 0x00006000);
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PTCR4, 0x00000800);
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PDCR4, 0x00000000);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR1), ==,
                    0x9cc00800);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR1), ==,
                    0x00006000);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR4), ==,
                    0x00000800);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR4), ==, 0);

    /* Defined-bit masks are from the AUDMUX v2 PTCR and PDCR fields. */
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PTCR1, UINT32_MAX);
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PDCR1, UINT32_MAX);
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PTCR4, UINT32_MAX);
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PDCR4, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR1), ==,
                    AUDMUX_PTCR_MASK);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR1), ==,
                    AUDMUX_PDCR_MASK);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR4), ==,
                    AUDMUX_PTCR_MASK);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR4), ==,
                    AUDMUX_PDCR_MASK);

    /* AUDMUX_INVALID: reject byte, halfword and unaligned accesses. */
    qtest_writeb(qts, AUDMUX_BASE + AUDMUX_PTCR1, 0x5a);
    (void)qtest_readw(qts, AUDMUX_BASE + AUDMUX_PTCR1);
    /* qtest splits this unaligned word into byte/halfword MMIO transactions. */
    qtest_writel(qts, AUDMUX_BASE + AUDMUX_PTCR1 + 1, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR1), ==,
                    AUDMUX_PTCR_MASK);

    /* AUDMUX_UNIMPLEMENTED: other ports remain visible as zero/discard placeholders. */
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + 0x20), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + 0x20), ==, 0);
    qtest_writel(qts, AUDMUX_BASE + 0x20, 0xdeadbeef);
    qtest_writel(qts, AUDMUX_BASE + 0x20, 0xcafebabe);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + 0x20), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR1), ==,
                    AUDMUX_PTCR_MASK);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR1), ==,
                    AUDMUX_PDCR_MASK);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PTCR4), ==, 0);
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + AUDMUX_PDCR4), ==, 0);

    /* Reset clears the once-per-offset/direction suppression state. */
    g_assert_cmphex(qtest_readl(qts, AUDMUX_BASE + 0x20), ==, 0);
    qtest_writel(qts, AUDMUX_BASE + 0x20, 0x12345678);
    qtest_qmp_assert_success(qts, "{ 'execute': 'quit' }");
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_audmux_unimplemented"), ==, 4);
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_audmux_invalid_access"), ==, 5);
    g_assert_nonnull(strstr(trace, "offset 0x00000000 value 0x9cc00800"));
    g_assert_nonnull(strstr(trace, "offset 0x00000004 value 0x00006000"));
    g_assert_nonnull(strstr(trace, "offset 0x00000018 value 0x00000800"));
    g_assert_nonnull(strstr(trace, "offset 0x0000001c value 0x00000000"));
    g_assert_nonnull(strstr(trace, "offset 0x20 is_write 0"));
    g_assert_nonnull(strstr(trace, "offset 0x20 is_write 1"));
    g_assert_cmpuint(count_trace_events(trace, "offset 0x20 is_write 0"), ==, 2);
    g_assert_cmpuint(count_trace_events(trace, "offset 0x20 is_write 1"), ==, 2);
    g_assert_cmpuint(count_trace_events(trace, "imx6_audmux_reset"), >=, 2);
    g_assert_cmpuint(count_trace_events(
                         trace,
                         "change of value in reserved bitfields: 0xffff0c00"),
                     ==, 2);
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_asrc(void)
{
    static const uint32_t offsets[] = {
        ASRC_ASRCTR, ASRC_ASRIER, ASRC_ASRPM1, ASRC_ASRPM2,
        ASRC_ASRPM3, ASRC_ASRPM4, ASRC_ASRPM5, ASRC_ASRTFR1,
        ASRC_ASR76K, ASRC_ASR56K,
    };
    static const uint32_t values[] = {
        0x00000001, 0x00000000, 0x007fffff, 0x00255555,
        0x00ff7280, 0x00ff7280, 0x00ff7280, 0x00001f00,
        0x000006d6, 0x00000947,
    };
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;
    size_t i;

    trace_fd = g_file_open_tmp("came-xts7-asrc-trace-XXXXXX", &trace_path,
                               NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 -d guest_errors "
                      "-trace enable=imx6_asrc_register_read "
                      "-trace enable=imx6_asrc_register_write "
                      "-trace enable=imx6_asrc_unimplemented "
                      "-trace enable=imx6_asrc_invalid_access "
                      "-trace enable=imx6_asrc_reset -trace file=%s",
                      trace_path);

    /* ASRC_RESET: zeros are QEMU policy; captured silicon reset is unknown. */
    for (i = 0; i < ARRAY_SIZE(offsets); i++) {
        g_assert_cmphex(qtest_readl(qts, ASRC_BASE + offsets[i]), ==, 0);
    }

    /* ASRC_INIT_*: retain the values seen in the captured Linux init trace. */
    for (i = 0; i < ARRAY_SIZE(offsets); i++) {
        qtest_writel(qts, ASRC_BASE + offsets[i], values[i]);
        g_assert_cmphex(qtest_readl(qts, ASRC_BASE + offsets[i]), ==,
                        values[i]);
    }

    /* ASRTFR1 exposes only TF_BASE[12:6], including the captured value 0x7c. */
    qtest_writel(qts, ASRC_BASE + ASRC_ASRTFR1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, ASRC_BASE + ASRC_ASRTFR1), ==,
                    ASRC_TF_BASE_MASK);

    /* ASRC_INVALID: reject subword and misaligned operations before dispatch. */
    qtest_writeb(qts, ASRC_BASE + ASRC_ASRCTR, 0x5a);
    (void)qtest_readw(qts, ASRC_BASE + ASRC_ASRCTR);
    qtest_writel(qts, ASRC_BASE + ASRC_ASRCTR + 1, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, ASRC_BASE + ASRC_ASRCTR), ==, 1);

    /* ASRC_UNIMPLEMENTED: all non-captured words remain visible placeholders. */
    g_assert_cmphex(qtest_readl(qts, ASRC_BASE + 0x38), ==, 0);
    g_assert_cmphex(qtest_readl(qts, ASRC_BASE + 0x38), ==, 0);
    qtest_writel(qts, ASRC_BASE + 0x38, 0xdeadbeef);
    qtest_writel(qts, ASRC_BASE + 0x38, 0xcafebabe);
    g_assert_cmphex(qtest_readl(qts, ASRC_BASE + 0x38), ==, 0);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    for (i = 0; i < ARRAY_SIZE(offsets); i++) {
        g_assert_cmphex(qtest_readl(qts, ASRC_BASE + offsets[i]), ==, 0);
    }
    g_assert_cmphex(qtest_readl(qts, ASRC_BASE + 0x38), ==, 0);
    qtest_writel(qts, ASRC_BASE + 0x38, 0x12345678);
    qtest_qmp_assert_success(qts, "{ 'execute': 'quit' }");
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_asrc_unimplemented"),
                     ==, 4);
    g_assert_cmpuint(count_trace_events(trace, "imx6_asrc_invalid_access"),
                     ==, 5);
    g_assert_cmpuint(count_trace_events(trace, "imx6_asrc_reset"), >=, 2);
    g_assert_nonnull(strstr(trace, "offset 0x00000000 value 0x00000001"));
    g_assert_nonnull(strstr(trace, "offset 0x00000040 value 0x007fffff"));
    g_assert_nonnull(strstr(trace, "offset 0x00000044 value 0x00255555"));
    g_assert_nonnull(strstr(trace, "offset 0x00000048 value 0x00ff7280"));
    g_assert_nonnull(strstr(trace, "offset 0x0000004c value 0x00ff7280"));
    g_assert_nonnull(strstr(trace, "offset 0x00000050 value 0x00ff7280"));
    g_assert_nonnull(strstr(trace, "offset 0x00000054 value 0x00001f00"));
    g_assert_nonnull(strstr(trace, "offset 0x00000098 value 0x000006d6"));
    g_assert_nonnull(strstr(trace, "offset 0x0000009c value 0x00000947"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_sdma(void)
{
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;

    trace_fd = g_file_open_tmp("came-xts7-sdma-trace-XXXXXX", &trace_path,
                               NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);

    qts = qtest_initf("-machine came-xts7 -d guest_errors "
                      "-trace enable=imx6_sdma_register_read "
                      "-trace enable=imx6_sdma_register_write "
                      "-trace enable=imx6_sdma_unimplemented "
                      "-trace enable=imx6_sdma_invalid_access "
                      "-trace enable=imx6_sdma_reset "
                      "-trace enable=imx6_sdma_channel0 "
                      "-trace enable=imx6_sdma_channel0_dm "
                      "-trace enable=imx6_sdma_context -trace file=%s",
                      trace_path);
    qtest_irq_intercept_out_named(qts, "/machine/soc/sdma", "sysbus-irq");

    /* SDMA_RESET uses explicit QEMU zeros; silicon reset values are unknown. */
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_C0PTR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_STATSTOP), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVTPEND), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVT_MIRROR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVT_MIRROR2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_CONFIG), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNPRI_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNENBL0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNENBL0 + 47 * 4),
                    ==, 0);

    /* SDMA_CAPTURED_INIT: representative retained control and bank words. */
    qtest_writel(qts, SDMA_BASE + SDMA_H_C0PTR, 0x22000000);
    qtest_writel(qts, SDMA_BASE + SDMA_H_EVTOVR, 1);
    qtest_writel(qts, SDMA_BASE + SDMA_H_DSPOVR, 1);
    qtest_writel(qts, SDMA_BASE + SDMA_H_HOSTOVR, 0);
    qtest_writel(qts, SDMA_BASE + SDMA_H_CONFIG, 3);
    qtest_writel(qts, SDMA_BASE + SDMA_CHN0ADDR, 0x4050);
    qtest_writel(qts, SDMA_BASE + SDMA_CHNPRI_0, 7);
    qtest_writel(qts, SDMA_BASE + SDMA_CHNENBL0, 0x12345678);
    qtest_writel(qts, SDMA_BASE + SDMA_CHNENBL0 + 47 * 4, 0x80000001);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_C0PTR), ==,
                    0x22000000);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVTOVR), ==, 1);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_DSPOVR), ==, 1);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_HOSTOVR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_CONFIG), ==, 3);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHN0ADDR), ==,
                    0x4050);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNPRI_0), ==, 7);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNENBL0), ==,
                    0x12345678);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNENBL0 + 47 * 4), ==,
                    0x80000001);

    /* Fields are retained; commands self-clear without running an engine. */
    qtest_writel(qts, SDMA_BASE + SDMA_H_CONFIG, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_CONFIG), ==,
                    SDMA_H_CONFIG_MASK);
    qtest_writel(qts, SDMA_BASE + SDMA_CHNPRI_0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNPRI_0), ==, 7);
    qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_START), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_STATSTOP), ==, 0);
    qtest_writel(qts, SDMA_BASE + SDMA_H_INTR, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
    qtest_writel(qts, SDMA_BASE + SDMA_H_EVT_MIRROR2, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVT_MIRROR2), ==, 0);
    qtest_writel(qts, SDMA_BASE + SDMA_H_EVT_MIRROR, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_EVT_MIRROR), ==, 0);

    /* SDMA_INVALID: reject byte, halfword and unaligned accesses. */
    qtest_writeb(qts, SDMA_BASE + SDMA_H_C0PTR, 0x5a);
    (void)qtest_readw(qts, SDMA_BASE + SDMA_H_C0PTR);
    qtest_writel(qts, SDMA_BASE + SDMA_H_C0PTR + 1, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_C0PTR), ==,
                    0x22000000);

    /* SDMA_UNIMPLEMENTED: unsupported words read zero and discard writes. */
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + 0x03c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + 0x03c), ==, 0);
    qtest_writel(qts, SDMA_BASE + 0x03c, 0xdeadbeef);
    qtest_writel(qts, SDMA_BASE + 0x03c, 0xcafebabe);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + 0x03c), ==, 0);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_C0PTR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_STATSTOP), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_CONFIG), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNPRI_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNENBL0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNENBL0 + 47 * 4),
                    ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_CHNPRI_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, SDMA_BASE + 0x03c), ==, 0);
    qtest_writel(qts, SDMA_BASE + 0x03c, 0x12345678);

    /* The bounded channel-0 helper copies PM shorts and completes its BD. */
    {
        const uint8_t source[] = { 0x12, 0x34, 0x56, 0x78,
                                   0x9a, 0xbc, 0xde, 0xf0 };
        uint8_t destination[sizeof(source)] = { 0 };
        const uint32_t done_iwe = 0x8b;
        const uint32_t done_we = 0x83;

        qtest_memwrite(qts, SDMA_TEST_SOURCE, source, sizeof(source));
        came_xts7_sdma_channel0_prepare(qts, 0x04, done_iwe, 4,
                                         SDMA_TEST_SOURCE, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x048a0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 1);
        g_assert_true(qtest_get_irq(qts, 0));

        qtest_writel(qts, SDMA_BASE + SDMA_H_INTR, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        came_xts7_sdma_channel0_prepare(qts, 0x06, done_iwe, 4,
                                         SDMA_TEST_DEST, 0x1000);
        qtest_memwrite(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        qtest_memread(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        g_assert_cmpmem(destination, sizeof(destination),
                        source, sizeof(source));
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x068a0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 1);
        g_assert_true(qtest_get_irq(qts, 0));
        qtest_writel(qts, SDMA_BASE + SDMA_H_INTR, 1);
        g_assert_false(qtest_get_irq(qts, 0));

        /* A completed BD without I copies data but leaves HI[0] clear. */
        memset(destination, 0, sizeof(destination));
        qtest_memwrite(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        came_xts7_sdma_channel0_prepare(qts, 0x06, done_we, 4,
                                         SDMA_TEST_DEST, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        qtest_memread(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        g_assert_cmpmem(destination, sizeof(destination),
                        source, sizeof(source));
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x06820004);

        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        /* The final PM short is valid; a two-short overrun is rejected. */
        came_xts7_sdma_channel0_prepare(qts, 0x06, done_iwe, 1,
                                         SDMA_TEST_DEST, 0x1fff);
        memset(destination, 0xa5, sizeof(destination));
        qtest_memwrite(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        qtest_memread(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        g_assert_cmphex(destination[0], ==, 0);
        g_assert_cmphex(destination[1], ==, 0);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x068a0001);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 1);
        qtest_writel(qts, SDMA_BASE + SDMA_H_INTR, 1);

        came_xts7_sdma_channel0_prepare(qts, 0x06, done_iwe, 2,
                                         SDMA_TEST_DEST, 0x1fff);
        memset(destination, 0xa5, sizeof(destination));
        qtest_memwrite(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        qtest_memread(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        g_assert_cmphex(destination[0], ==, 0xa5);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x068b0002);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        /* Unknown commands and disabled channel 0 cannot fake completion. */
        came_xts7_sdma_channel0_prepare(qts, 0x55, done_iwe, 4,
                                         SDMA_TEST_DEST, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x558b0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        qtest_writel(qts, SDMA_BASE + SDMA_CHNPRI_0, 0);
        came_xts7_sdma_channel0_prepare(qts, 0x04, done_iwe, 4,
                                         SDMA_TEST_SOURCE, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_CHNPRI_0, 0);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x048b0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        /* C0_SET_DM/C0_GET_DM count 32-bit words in the DM address range. */
        {
            const uint8_t dm_source[] = {
                0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
            };
            uint8_t dm_destination[sizeof(dm_source)] = { 0 };

            qtest_memwrite(qts, SDMA_TEST_SOURCE, dm_source,
                           sizeof(dm_source));
            came_xts7_sdma_channel0_prepare(qts, 0x01, done_iwe, 2,
                                             SDMA_TEST_SOURCE, 0x0800);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x018a0002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 1);
            g_assert_true(qtest_get_irq(qts, 0));
            qtest_writel(qts, SDMA_BASE + SDMA_H_INTR, 1);
            g_assert_false(qtest_get_irq(qts, 0));

            came_xts7_sdma_channel0_prepare(qts, 0x02, done_we, 2,
                                             SDMA_TEST_DEST, 0x0800);
            qtest_memwrite(qts, SDMA_TEST_DEST, dm_destination,
                           sizeof(dm_destination));
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, dm_destination,
                          sizeof(dm_destination));
            g_assert_cmpmem(dm_destination, sizeof(dm_destination),
                            dm_source, sizeof(dm_source));
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x02820002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));

            /* PM 0x1800 and DM 0x0c00 alias the same internal RAM bytes. */
            {
                const uint8_t alias_source[] = {
                    0x89, 0xab, 0xcd, 0xef,
                };
                uint8_t alias_destination[sizeof(alias_source)] = { 0 };

                qtest_memwrite(qts, SDMA_TEST_SOURCE, alias_source,
                               sizeof(alias_source));
                came_xts7_sdma_channel0_prepare(qts, 0x04, done_we, 2,
                                                 SDMA_TEST_SOURCE, 0x1800);
                qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
                g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                                0x04820002);
                came_xts7_sdma_channel0_prepare(qts, 0x02, done_we, 1,
                                                 SDMA_TEST_DEST, 0x0c00);
                qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
                qtest_memread(qts, SDMA_TEST_DEST, alias_destination,
                              sizeof(alias_destination));
                g_assert_cmpmem(alias_destination, sizeof(alias_destination),
                                alias_source, sizeof(alias_source));
            }

            /* Failed guest ranges preserve DM contents and BD ownership. */
            came_xts7_sdma_channel0_prepare(qts, 0x01, done_iwe, 2,
                                             0x40000000, 0x0800);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x018b0002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));

            came_xts7_sdma_channel0_prepare(qts, 0x02, done_iwe, 2,
                                             0x40000000, 0x0800);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x028b0002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));

            came_xts7_sdma_channel0_prepare(qts, 0x02, done_we, 2,
                                             SDMA_TEST_DEST, 0x0800);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, dm_destination,
                          sizeof(dm_destination));
            g_assert_cmpmem(dm_destination, sizeof(dm_destination),
                            dm_source, sizeof(dm_source));

            /* The lower bound and the exclusive upper bound are rejected. */
            came_xts7_sdma_channel0_prepare(qts, 0x01, done_iwe, 1,
                                             SDMA_TEST_SOURCE, 0x07ff);
            qtest_memwrite(qts, SDMA_TEST_SOURCE, dm_source,
                           sizeof(uint32_t));
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x018b0001);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));

            came_xts7_sdma_channel0_prepare(qts, 0x02, done_we, 2,
                                             SDMA_TEST_DEST, 0x0800);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, dm_destination,
                          sizeof(dm_destination));
            g_assert_cmpmem(dm_destination, sizeof(dm_destination),
                            dm_source, sizeof(dm_source));

            memset(dm_destination, 0xa5, sizeof(dm_destination));
            qtest_memwrite(qts, SDMA_TEST_DEST, dm_destination,
                           sizeof(dm_destination));
            came_xts7_sdma_channel0_prepare(qts, 0x02, done_iwe, 1,
                                             SDMA_TEST_DEST, 0x1000);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, dm_destination,
                          sizeof(dm_destination));
            g_assert_cmphex(dm_destination[0], ==, 0xa5);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x028b0001);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));

            /* The last DM word is valid; a two-word overrun is rejected. */
            came_xts7_sdma_channel0_prepare(qts, 0x01, done_we, 1,
                                             SDMA_TEST_SOURCE, 0x0fff);
            qtest_memwrite(qts, SDMA_TEST_SOURCE, dm_source,
                           sizeof(uint32_t));
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x01820001);

            memset(dm_destination, 0xa5, sizeof(dm_destination));
            qtest_memwrite(qts, SDMA_TEST_DEST, dm_destination,
                           sizeof(dm_destination));
            came_xts7_sdma_channel0_prepare(qts, 0x02, done_iwe, 2,
                                             SDMA_TEST_DEST, 0x0fff);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, dm_destination,
                          sizeof(dm_destination));
            g_assert_cmphex(dm_destination[0], ==, 0xa5);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x028b0002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));
        }

        /* Context commands select a channel page from command/count. */
        {
            const uint8_t context_source[] = {
                0xde, 0xad, 0xbe, 0xef, 0x12, 0x34, 0x56, 0x78,
            };
            const uint8_t boundary_sentinel[] = { 0x5a, 0xa5, 0xc3, 0x3c };
            uint8_t context_destination[sizeof(context_source)] = { 0 };
            uint8_t boundary_readback[sizeof(boundary_sentinel)] = { 0 };

            qtest_memwrite(qts, SDMA_TEST_SOURCE, context_source,
                           sizeof(context_source));
            /* SMSZ=0 reserves 24 words per channel context page. */
            came_xts7_sdma_channel0_prepare(qts, 0x0f, done_we, 2,
                                             SDMA_TEST_SOURCE, 0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            came_xts7_sdma_channel0_prepare(qts, 0x0b, done_we, 2,
                                             SDMA_TEST_DEST, 0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, context_destination,
                          sizeof(context_destination));
            g_assert_cmpmem(context_destination, sizeof(context_destination),
                            context_source, sizeof(context_source));

            /* Captured CHN0ADDR=0x4050 sets SMSZ, reserving 32 words. */
            qtest_writel(qts, SDMA_BASE + SDMA_CHN0ADDR, 0x4050);
            /* C0_SETCTX channel 1 is (1 << 3) | 7; ext_addr is unused. */
            came_xts7_sdma_channel0_prepare(qts, 0x0f, done_iwe, 2,
                                             SDMA_TEST_SOURCE, 0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x0f8a0002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 1);
            g_assert_true(qtest_get_irq(qts, 0));
            qtest_writel(qts, SDMA_BASE + SDMA_H_INTR, 1);
            g_assert_false(qtest_get_irq(qts, 0));

            /* GETCTX channel 1 reads the same two-word context. */
            came_xts7_sdma_channel0_prepare(qts, 0x0b, done_we, 2,
                                             SDMA_TEST_DEST, 0xffffffff);
            qtest_memwrite(qts, SDMA_TEST_DEST, context_destination,
                           sizeof(context_destination));
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, context_destination,
                          sizeof(context_destination));
            g_assert_cmpmem(context_destination, sizeof(context_destination),
                            context_source, sizeof(context_source));
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x0b820002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));

            /* Channel 31's 32-word context page starts at DM 0x0be0. */
            came_xts7_sdma_channel0_prepare(qts, 0xff, done_we, 2,
                                             SDMA_TEST_SOURCE, 0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0xff820002);
            came_xts7_sdma_channel0_prepare(qts, 0xfb, done_we, 2,
                                             SDMA_TEST_DEST, 0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, context_destination,
                          sizeof(context_destination));
            g_assert_cmpmem(context_destination, sizeof(context_destination),
                            context_source, sizeof(context_source));

            /* More than 32 words crosses the selected context page. */
            qtest_memwrite(qts, SDMA_TEST_SOURCE, boundary_sentinel,
                           sizeof(boundary_sentinel));
            came_xts7_sdma_channel0_prepare(qts, 0x01, done_we, 1,
                                             SDMA_TEST_SOURCE, 0x0be0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            came_xts7_sdma_channel0_prepare(qts, 0xff, done_iwe, 33,
                                             SDMA_TEST_SOURCE, 0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0xff8b0021);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));

            /* The valid prefix remains unchanged after the rejected copy. */
            came_xts7_sdma_channel0_prepare(qts, 0x02, done_we, 1,
                                             SDMA_TEST_DEST, 0x0be0);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_DEST, boundary_readback,
                          sizeof(boundary_readback));
            g_assert_cmpmem(boundary_readback, sizeof(boundary_readback),
                            boundary_sentinel, sizeof(boundary_sentinel));
        }

        /* Reset clears loaded DM words under the explicit QEMU zero policy. */
        memset(destination, 0xa5, sizeof(destination));
        qtest_memwrite(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
        came_xts7_sdma_channel0_prepare(qts, 0x02, done_we, 2,
                                         SDMA_TEST_DEST, 0x0800);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        qtest_memread(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        g_assert_cmphex(ldl_le_p(destination), ==, 0);
        g_assert_cmphex(ldl_le_p(destination + 4), ==, 0);

        /* Reset-zero PM RAM is visible through the documented GET_PM command. */
        qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));
        memset(destination, 0xa5, sizeof(destination));
        qtest_memwrite(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        came_xts7_sdma_channel0_prepare(qts, 0x06, done_we, 4,
                                         SDMA_TEST_DEST, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        qtest_memread(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        g_assert_cmphex(ldl_le_p(destination), ==, 0);
        g_assert_cmphex(ldl_le_p(destination + 4), ==, 0);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x06820004);

        /* An inaccessible CCB cannot consume or complete the pending BD. */
        came_xts7_sdma_channel0_prepare(qts, 0x04, done_iwe, 4,
                                         SDMA_TEST_SOURCE, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_C0PTR, 0x40000000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x048b0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        /* An inaccessible current BD pointer has the same fail-closed result. */
        came_xts7_sdma_channel0_prepare(qts, 0x04, done_iwe, 4,
                                         SDMA_TEST_SOURCE, 0x1000);
        qtest_writel(qts, SDMA_TEST_CCB, 0x40000000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x048b0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        /* Missing ownership and a zero count are malformed, not completions. */
        came_xts7_sdma_channel0_prepare(qts, 0x04, 0x8a, 4,
                                         SDMA_TEST_SOURCE, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x048a0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        came_xts7_sdma_channel0_prepare(qts, 0x04, done_iwe, 0,
                                         SDMA_TEST_SOURCE, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x048b0000);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        /* A failed SET_PM source read leaves the existing PM bytes intact. */
        qtest_memwrite(qts, SDMA_TEST_SOURCE, source, sizeof(source));
        came_xts7_sdma_channel0_prepare(qts, 0x04, done_we, 4,
                                         SDMA_TEST_SOURCE, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        came_xts7_sdma_channel0_prepare(qts, 0x04, done_iwe, 4,
                                         0x40000000, 0x1000);
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                        0x048b0004);
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        came_xts7_sdma_channel0_prepare(qts, 0x06, done_we, 4,
                                         SDMA_TEST_DEST, 0x1000);
        memset(destination, 0, sizeof(destination));
        qtest_memwrite(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
        qtest_memread(qts, SDMA_TEST_DEST, destination, sizeof(destination));
        g_assert_cmpmem(destination, sizeof(destination),
                        source, sizeof(source));
        g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
        g_assert_false(qtest_get_irq(qts, 0));

        /* GET_PM validates the complete destination before writing any byte. */
        {
            const uint8_t sentinel[] = { 0xa5, 0x5a };
            uint8_t readback[sizeof(sentinel)];
            uint32_t last_ram = RAM_BASE + RAM_SIZE - sizeof(sentinel);

            qtest_memwrite(qts, last_ram, sentinel, sizeof(sentinel));
            came_xts7_sdma_channel0_prepare(qts, 0x06, done_iwe, 2,
                                             last_ram, 0x1000);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, last_ram, readback, sizeof(readback));
            g_assert_cmpmem(readback, sizeof(readback),
                            sentinel, sizeof(sentinel));
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x068b0002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));
        }

        /* A mapped read-only ROM destination is rejected without any write. */
        {
            uint8_t rom_before[4];
            uint8_t rom_after[sizeof(rom_before)];

            qtest_memread(qts, SDMA_TEST_READONLY_DEST,
                          rom_before, sizeof(rom_before));
            came_xts7_sdma_channel0_prepare(qts, 0x06, done_iwe, 2,
                                             SDMA_TEST_READONLY_DEST, 0x1000);
            qtest_writel(qts, SDMA_BASE + SDMA_H_START, 1);
            qtest_memread(qts, SDMA_TEST_READONLY_DEST,
                          rom_after, sizeof(rom_after));
            g_assert_cmpmem(rom_after, sizeof(rom_after),
                            rom_before, sizeof(rom_before));
            g_assert_cmphex(qtest_readl(qts, SDMA_TEST_BD), ==,
                            0x068b0002);
            g_assert_cmphex(qtest_readl(qts, SDMA_BASE + SDMA_H_INTR), ==, 0);
            g_assert_false(qtest_get_irq(qts, 0));
        }
    }

    qtest_qmp_assert_success(qts, "{ 'execute': 'quit' }");
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_sdma_unimplemented"),
                     ==, 4);
    g_assert_cmpuint(count_trace_events(trace, "imx6_sdma_invalid_access"),
                     ==, 5);
    g_assert_cmpuint(count_trace_events(trace, "imx6_sdma_reset"), >=, 2);
    g_assert_cmpuint(count_trace_events(trace, "imx6_sdma_channel0"), >=, 17);
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_sdma_channel0_dm"), ==, 14);
    g_assert_cmpuint(count_trace_events(trace, "imx6_sdma_context"), ==, 7);
    g_assert_nonnull(strstr(trace, "offset 0x00000000 value 0x22000000"));
    g_assert_nonnull(strstr(trace, "offset 0x00000010 value 0x00000001"));
    g_assert_nonnull(strstr(trace, "offset 0x0000005c value 0x00004050"));
    g_assert_nonnull(strstr(trace, "offset 0x0000000c value 0x00000001"));
    g_assert_nonnull(strstr(trace,
                            "command 0x00 count 0 buffer 0x00000000 "
                            "pm 0x0000 result 4"));
    g_assert_nonnull(strstr(trace,
                            "command 0x04 count 4 buffer 0x40000000 "
                            "pm 0x1000 result 4"));
    g_assert_nonnull(strstr(trace,
                            "command 0x04 count 4 buffer 0x10001200 "
                            "pm 0x1000 result 2"));
    g_assert_nonnull(strstr(trace,
                            "command 0x04 count 0 buffer 0x10001200 "
                            "pm 0x1000 result 2"));
    g_assert_nonnull(strstr(trace,
                            "command 0x06 count 2 buffer 0x2ffffffe "
                            "pm 0x1000 result 4"));
    g_assert_nonnull(strstr(trace,
                            "command 0x06 count 2 buffer 0x00000100 "
                            "pm 0x1000 result 4"));
    g_assert_nonnull(strstr(trace,
                            "command 0x01 count 2 buffer 0x10001200 "
                            "dm 0x0800 result 0"));
    g_assert_nonnull(strstr(trace,
                            "command 0x02 count 2 buffer 0x10001300 "
                            "dm 0x0800 result 0"));
    g_assert_nonnull(strstr(trace,
                            "command 0x02 count 2 buffer 0x10001300 "
                            "dm 0x0fff result 6"));
    g_assert_nonnull(strstr(trace,
                            "command 0x01 count 1 buffer 0x10001200 "
                            "dm 0x07ff result 6"));
    g_assert_nonnull(strstr(trace,
                            "command 0x02 count 1 buffer 0x10001300 "
                            "dm 0x1000 result 6"));
    g_assert_nonnull(strstr(trace,
                            "command 0x0f channel 1 count 2 "
                            "buffer 0x10001200 dm 0x0818 result 0"));
    g_assert_nonnull(strstr(trace,
                            "command 0x0f channel 1 count 2 "
                            "buffer 0x10001200 dm 0x0820 result 0"));
    g_assert_nonnull(strstr(trace,
                            "command 0x0b channel 1 count 2 "
                            "buffer 0x10001300 dm 0x0820 result 0"));
    g_assert_nonnull(strstr(trace,
                            "command 0xff channel 31 count 33 "
                            "buffer 0x10001200 dm 0x0be0 result 6"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_sdma_dm_migration(void)
{
    const uint8_t source[] = { 0xde, 0xad, 0xbe, 0xef,
                               0x01, 0x23, 0x45, 0x67 };
    uint8_t destination[sizeof(source)] = { 0 };
    g_autofree gchar *migration_path = NULL;
    g_autofree gchar *uri = NULL;
    QTestState *src;
    QTestState *dst;
    int fd;

    fd = g_file_open_tmp("came-xts7-sdma-migration-XXXXXX",
                         &migration_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(migration_path);
    uri = g_strdup_printf("file:%s", migration_path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_memwrite(src, SDMA_TEST_SOURCE, source, sizeof(source));
    came_xts7_sdma_channel0_prepare(src, 0x01, 0x83, 2,
                                     SDMA_TEST_SOURCE, 0x0800);
    qtest_writel(src, SDMA_BASE + SDMA_H_START, 1);
    g_assert_cmphex(qtest_readl(src, SDMA_TEST_BD), ==, 0x01820002);

    pcf8563_migrate(src, dst, uri);
    qtest_memwrite(dst, SDMA_TEST_DEST, destination, sizeof(destination));
    came_xts7_sdma_channel0_prepare(dst, 0x06, 0x83, 4,
                                     SDMA_TEST_DEST, 0x1000);
    qtest_writel(dst, SDMA_BASE + SDMA_H_START, 1);
    qtest_memread(dst, SDMA_TEST_DEST, destination, sizeof(destination));
    g_assert_cmpmem(destination, sizeof(destination), source, sizeof(source));

    qtest_qmp_assert_success(src, "{ 'execute': 'quit' }");
    qtest_quit(src);
    qtest_qmp_assert_success(dst, "{ 'execute': 'quit' }");
    qtest_quit(dst);
    unlink(migration_path);
}

static void test_came_xts7_pwm(void)
{
    static const hwaddr pwm_bases[] = {
        PWM1_BASE, PWM2_BASE, PWM3_BASE, PWM4_BASE,
    };
    gchar *trace_path = NULL;
    gchar *trace;
    int trace_fd;
    QTestState *qts;
    size_t i;

    trace_fd = g_file_open_tmp("came-xts7-pwm-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    qts = qtest_initf("-machine came-xts7 -m 16M -d guest_errors "
                      "-trace enable=imx6_pwm_unimplemented "
                      "-trace enable=imx6_pwm_invalid_access "
                      "-trace file=%s", trace_path);

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);

    /* Each shared SoC PWM instance has the documented reset state. */
    for (i = 0; i < ARRAY_SIZE(pwm_bases); i++) {
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMCR), ==, 0);
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMSR), ==, PWMSR_FE);
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMIR), ==, 0);
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMPR), ==, 0xfffe);
    }

    /* Defined-bit masks discard reserved fields across control registers. */
    qtest_writeb(qts, PWM2_BASE + PWMCR, PWMCR_EN);
    qtest_writel(qts, PWM2_BASE + PWMCR + 1, PWMCR_EN);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMCR), ==, 0);
    qtest_writel(qts, PWM2_BASE + PWMCR, 0xf0000005);
    qtest_writel(qts, PWM2_BASE + PWMIR, 0xffffffff);
    qtest_writel(qts, PWM2_BASE + PWMPR, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMCR), ==, 0x5);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMIR), ==, 0x7);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMPR), ==, 0xffff);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMCR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMSR), ==, PWMSR_FE);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMIR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMPR), ==, 0xfffe);

    /* Channel state is independent. */
    qtest_writel(qts, PWM1_BASE + PWMPR, 0x1234);
    qtest_writel(qts, PWM3_BASE + PWMPR, 0x5678);
    g_assert_cmphex(qtest_readl(qts, PWM1_BASE + PWMPR), ==, 0x1234);
    g_assert_cmphex(qtest_readl(qts, PWM2_BASE + PWMPR), ==, 0xfffe);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMPR), ==, 0x5678);

    /* FE is W1C and gates the routed PWM3 SPI 85 interrupt through FIE. */
    qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_FIE);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FE);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_FE, ==, 0);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));

    /* FIFO accepts four samples, reports its occupancy, and rejects a fifth. */
    /* The Linux driver primes PWMSAR/PWMPR while PWM3 is disabled. */
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x11);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 1);
    qtest_writel(qts, PWM3_BASE + PWMPR, 0x4000);
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_EN);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x22);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x33);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x44);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x55);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x66);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 0x7f,
                    ==, PWMSR_FWE | 4);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x11);
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FWE);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 0x7f, ==,
                    4);

    /* HCTR selects the upper halfword of the sample data register. */
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_EN | (1U << 20));
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x00110000);
    /* BCTR reverses the sample's byte order on the bus. */
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_EN | (1U << 21));
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x1100);

    /*
     * SWR leaves these fields out of the reset side effect. The ordinary
     * PWMCR word write still supplies their values for this transaction.
     */
    qtest_writel(qts, PWM3_BASE + PWMPR, 0x4321);
    qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_FIE);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 PWMCR_SWR | PWMCR_STOPEN | PWMCR_DOZEN |
                 PWMCR_WAITEN | PWMCR_DBGEN);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCR), ==,
                    PWMCR_STOPEN | PWMCR_DOZEN | PWMCR_WAITEN | PWMCR_DBGEN);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR), ==, PWMSR_FE);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMIR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMPR), ==, 0xfffe);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMCR, 1U << 20);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0xbeef1234);
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_EN | (1U << 20));
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0xbeef0000);
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_EN);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0xbeef);
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_SWR);
    qtest_writel(qts, PWM3_BASE + PWMCR, 1U << 21);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x1234);
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_EN | (1U << 21));
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x1234);
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_EN);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x3412);

    /* R38_PWM_COUNTER_CNR_RO rejects writes without changing a live count. */
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2638);
    qtest_writel(qts, PWM3_BASE + PWMCR, (2U << 16) | PWMCR_EN);
    qtest_clock_step(qts, 1000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 66);
    qtest_writel(qts, PWM3_BASE + PWMCNR, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 66);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + 0x18), ==, 0);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + 0x18), ==, 0);
    qtest_writel(qts, PWM3_BASE + 0x18, 0x12345678);
    qtest_writel(qts, PWM3_BASE + 0x18, 0x12345678);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    for (i = 0; i < ARRAY_SIZE(pwm_bases); i++) {
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMCR), ==, 0);
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMSR), ==, PWMSR_FE);
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMIR), ==, 0);
        g_assert_cmphex(qtest_readl(qts, pwm_bases[i] + PWMPR), ==, 0xfffe);
    }
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + 0x14), ==, 0);

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "PWMSAR read while disabled"));
    g_assert_cmpuint(count_trace_events(trace, "imx6_pwm_unimplemented"),
                     ==, 2);
    g_assert_cmpuint(count_trace_events(trace, "imx6_pwm_invalid_access"),
                     ==, 1);
    g_assert_nonnull(strstr(trace, "write to read-only PWMCNR"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_pwm_events(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int trace_fd;
    QTestState *qts;
    uint32_t source = 2U << 16;
    uint32_t ccgr4;
    unsigned fwm;

    trace_fd = g_file_open_tmp("came-xts7-pwm-events-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_pwm_event "
                      "-trace enable=imx6_pwm_irq "
                      "-trace enable=imx6_pwm_fifo -trace file=%s",
                      trace_path);
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    came_xts7_set_pwm_clock_profile(qts);

    /* The queued first sample becomes active; CMP fires at its count. */
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_CIE);
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FE);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 2);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 0);
    qtest_clock_step(qts, 16);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 1);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_CMP, ==, 0);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));

    /* The event deadline pauses with the CCM-gated PWM3 input clock. */
    ccgr4 = qtest_readl(qts, CCM_CCGR4);
    qtest_writel(qts, CCM_CCGR4, ccgr4 & ~(3U << 20));
    qtest_clock_step(qts, 64);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 1);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_CMP, ==, 0);
    qtest_writel(qts, CCM_CCGR4, ccgr4);
    qtest_clock_step(qts, 16);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 2);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_CMP,
                    ==, PWMSR_CMP);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_CMP);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMCR, source);
    qtest_clock_step(qts, 64);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 32);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_CMP,
                    ==, PWMSR_CMP);

    /* A sample written with EN set waits for the current period boundary. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x10);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 1);
    qtest_clock_step(qts, 64);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x10);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 0);

    /* EN=0 resets CNR but retains queued samples until PWM resumes. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x31);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x42);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x31);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 1);
    qtest_writel(qts, PWM3_BASE + PWMCR, source);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 1);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x42);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 0);

    /* ROV is latched at PR + 2 counter ticks and gates the second IRQ cause. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0x10);
    qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_RIE);
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FE);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 64);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_ROV,
                    ==, PWMSR_ROV);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_ROV);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));

    /* FE, ROV and CMP combine as an OR of independently latched causes. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMIR,
                 PWMIR_FIE | PWMIR_RIE | PWMIR_CIE);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (3U << PWMCR_FWM_SHIFT));
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 1);
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FE);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (3U << PWMCR_FWM_SHIFT) | PWMCR_EN);
    qtest_clock_step(qts, 32);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_CMP,
                    ==, PWMSR_CMP);
    qtest_clock_step(qts, 32);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) &
                    (PWMSR_FE | PWMSR_ROV | PWMSR_CMP),
                    ==, PWMSR_FE | PWMSR_ROV | PWMSR_CMP);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_RIE | PWMIR_CIE);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_RIE);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMIR, 0);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_FIE);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FE);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMIR,
                 PWMIR_FIE | PWMIR_RIE | PWMIR_CIE);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_CMP);
    g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_ROV);
    g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));

    /* Every repeat encoding keeps the current sample for 1/2/4/8 periods. */
    for (fwm = 0; fwm < 4; fwm++) {
        unsigned periods = 1U << fwm;

        qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
        came_xts7_set_pwm_clock_profile(qts);
        qtest_writel(qts, PWM3_BASE + PWMPR, 2);
        qtest_writel(qts, PWM3_BASE + PWMSAR, 0x1111);
        qtest_writel(qts, PWM3_BASE + PWMSAR, 0x2222);
        qtest_writel(qts, PWM3_BASE + PWMCR,
                     source | (fwm << PWMCR_REPEAT_SHIFT));
        qtest_writel(qts, PWM3_BASE + PWMCR,
                     source | (fwm << PWMCR_REPEAT_SHIFT) | PWMCR_EN);
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x1111);
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 1);
        if (periods > 1) {
            qtest_clock_step(qts, 64 * (periods - 1));
            g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==,
                            0x1111);
        }
        qtest_clock_step(qts, 64);
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x2222);
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & 7, ==, 0);
        qtest_clock_step(qts, 128);
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSAR), ==, 0x2222);
    }

    /*
     * FWM encodings select 3/2/1/0 pending entries. Verify W1C re-arm policy.
     */
    for (fwm = 0; fwm < 4; fwm++) {
        unsigned threshold = 3 - fwm;
        unsigned pending;
        unsigned i;
        uint32_t cr = source | (fwm << PWMCR_FWM_SHIFT);

        qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
        came_xts7_set_pwm_clock_profile(qts);
        qtest_writel(qts, PWM3_BASE + PWMPR, 2);
        qtest_writel(qts, PWM3_BASE + PWMIR, PWMIR_FIE);
        qtest_writel(qts, PWM3_BASE + PWMCR, cr);
        for (i = 0; i < 4; i++) {
            qtest_writel(qts, PWM3_BASE + PWMSAR, 0x1000 + i);
        }
        qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FE);
        qtest_writel(qts, PWM3_BASE + PWMCR, cr | PWMCR_EN);
        for (i = 0; i < 4 &&
             !(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_FE); i++) {
            qtest_clock_step(qts, 64);
        }
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_FE,
                        ==, PWMSR_FE);
        g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));

        qtest_writel(qts, PWM3_BASE + PWMSR, PWMSR_FE);
        g_assert_false(qtest_get_irq(qts, PWM3_GIC_SPI));
        qtest_clock_step(qts, 64);
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_FE,
                        ==, 0);

        pending = qtest_readl(qts, PWM3_BASE + PWMSR) & 7;
        while (pending < threshold + 1) {
            qtest_writel(qts, PWM3_BASE + PWMSAR, 0x2000 + pending);
            pending++;
        }
        qtest_clock_step(qts, 64);
        g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_FE,
                        ==, PWMSR_FE);
        g_assert_true(qtest_get_irq(qts, PWM3_GIC_SPI));
    }

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "event compare"));
    g_assert_nonnull(strstr(trace, "event rollover"));
    g_assert_nonnull(strstr(trace, "event fifo-empty"));
    g_assert_nonnull(strstr(trace, "IRQ level 1"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_pwm_output(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int trace_fd;
    int migration_fd;
    QTestState *qts;
    QTestState *src;
    QTestState *dst;
    uint32_t source = 2U << 16;
    uint32_t ccgr4;
    gchar *migration_path = NULL;
    gchar *uri;

    trace_fd = g_file_open_tmp("came-xts7-pwm-output-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_pwm_output -trace file=%s",
                      trace_path);
    qtest_irq_intercept_out_named(qts, "/machine/soc/pwm3", "pwm-out");
    came_xts7_set_pwm_clock_profile(qts);
    g_assert_false(qtest_get_irq(qts, 0));

    /* POUTC=00: enable high, compare low, rollover high. */
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 16);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 16);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 2);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 32);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    g_assert_true(qtest_get_irq(qts, 0));

    /* POUTC=01: compare sets high and rollover clears low. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (1U << PWMCR_POUTC_SHIFT) | PWMCR_EN);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 64);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 32);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 2);
    g_assert_true(qtest_get_irq(qts, 0));

    /* The RM's disconnected modes cause no binary-line transitions. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (2U << PWMCR_POUTC_SHIFT) | PWMCR_EN);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 96);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | PWMCR_EN);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (2U << PWMCR_POUTC_SHIFT) | PWMCR_EN);
    qtest_clock_step(qts, 96);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (3U << PWMCR_POUTC_SHIFT) | PWMCR_EN);
    qtest_clock_step(qts, 96);
    g_assert_true(qtest_get_irq(qts, 0));

    /* Zero samples settle to their documented static level. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 0);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (1U << PWMCR_POUTC_SHIFT) | PWMCR_EN);
    g_assert_true(qtest_get_irq(qts, 0));

    /* A sample beyond PR+2 never compares; rollover alone sets/clears. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 5);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 64);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_CMP,
                    ==, 0);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 5);
    qtest_writel(qts, PWM3_BASE + PWMCR,
                 source | (1U << PWMCR_POUTC_SHIFT) | PWMCR_EN);
    qtest_clock_step(qts, 64);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMSR) & PWMSR_CMP,
                    ==, 0);

    /* Clock gating pauses the output until the next PWM counter edge. */
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 16);
    ccgr4 = qtest_readl(qts, CCM_CCGR4);
    qtest_writel(qts, CCM_CCGR4, ccgr4 & ~(3U << 20));
    qtest_clock_step(qts, 128);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 1);
    g_assert_true(qtest_get_irq(qts, 0));
    qtest_writel(qts, CCM_CCGR4, ccgr4);
    qtest_clock_step(qts, 16);
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_clock_step(qts, 32);
    g_assert_true(qtest_get_irq(qts, 0));

    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "output enable level 1"));
    g_assert_nonnull(strstr(trace, "output compare level 0"));
    g_assert_nonnull(strstr(trace, "output rollover level 1"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);

    /* Migration restores the current output level and pending edge timing. */
    migration_fd = g_file_open_tmp("came-xts7-pwm-output-migration-XXXXXX",
                                   &migration_path, NULL);
    g_assert_cmpint(migration_fd, >=, 0);
    close(migration_fd);
    unlink(migration_path);
    uri = g_strdup_printf("file:%s", migration_path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_out_named(src, "/machine/soc/pwm3", "pwm-out");
    qtest_irq_intercept_out_named(dst, "/machine/soc/pwm3", "pwm-out");
    came_xts7_set_pwm_clock_profile(src);
    qtest_writel(src, PWM3_BASE + PWMPR, 2);
    qtest_writel(src, PWM3_BASE + PWMSAR, 2);
    qtest_writel(src, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(src, 16);
    g_assert_true(qtest_get_irq(src, 0));
    pcf8563_migrate(src, dst, uri);
    g_assert_true(qtest_get_irq(dst, 0));
    qtest_clock_step(dst, 16);
    g_assert_false(qtest_get_irq(dst, 0));
    qtest_quit(dst);
    qtest_quit(src);
    unlink(migration_path);
    g_free(migration_path);
    g_free(uri);
}

static void test_came_xts7_sd4_dat1_pwm3_mux(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    QTestState *qts;
    QTestState *src;
    QTestState *dst;
    int trace_fd;
    int migration_fd;
    gchar *migration_path = NULL;
    gchar *uri;
    uint32_t source = 2U << 16;

    trace_fd = g_file_open_tmp("came-xts7-sd4-dat1-mux-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_gpr_sd4_dat1_route "
                      "-trace file=%s", trace_path);
    qtest_irq_intercept_out_named(qts, "/machine/soc/iomuxc-gpr",
                                  "sd4-dat1");

    /* RM reset is ALT5; selecting ALT2 routes PWM3_OUT to SD4_DAT1. */
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_MUX), ==, 5);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_false(qtest_get_irq(qts, 1));
    qtest_writel(qts, IOMUXC_SD4_DAT1_MUX, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_MUX), ==, 0x17);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_false(qtest_get_irq(qts, 1));
    qtest_writel(qts, IOMUXC_SD4_DAT1_MUX, 2 | (1U << 4));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_MUX), ==,
                    2 | (1U << 4));
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_false(qtest_get_irq(qts, 1));

    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_true(qtest_get_irq(qts, 1));
    qtest_clock_step(qts, 32);
    g_assert_false(qtest_get_irq(qts, 1));

    /* ALT1 and ALT5 disconnect PWM3 from this logical pad output. */
    qtest_writel(qts, IOMUXC_SD4_DAT1_MUX, 1);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_false(qtest_get_irq(qts, 1));
    qtest_clock_step(qts, 32);
    g_assert_false(qtest_get_irq(qts, 1));
    g_assert_false(qtest_get_irq(qts, 0));
    qtest_writel(qts, IOMUXC_SD4_DAT1_MUX, 5);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_false(qtest_get_irq(qts, 1));
    qtest_writel(qts, IOMUXC_SD4_DAT1_MUX, 2);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_true(qtest_get_irq(qts, 1));

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_MUX), ==, 5);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_false(qtest_get_irq(qts, 1));
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "enabled=1 level=1 mux_mode=2"));
    g_assert_nonnull(strstr(trace, "enabled=0 level=0 mux_mode=1"));
    g_assert_nonnull(strstr(trace, "enabled=0 level=0 mux_mode=5"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);

    migration_fd = g_file_open_tmp("came-xts7-sd4-dat1-migration-XXXXXX",
                                   &migration_path, NULL);
    g_assert_cmpint(migration_fd, >=, 0);
    close(migration_fd);
    unlink(migration_path);
    uri = g_strdup_printf("file:%s", migration_path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_out_named(src, "/machine/soc/iomuxc-gpr",
                                  "sd4-dat1");
    qtest_irq_intercept_out_named(dst, "/machine/soc/iomuxc-gpr",
                                  "sd4-dat1");
    qtest_writel(src, IOMUXC_SD4_DAT1_MUX, 2);
    came_xts7_set_pwm_clock_profile(src);
    qtest_writel(src, PWM3_BASE + PWMPR, 2);
    qtest_writel(src, PWM3_BASE + PWMSAR, 2);
    qtest_writel(src, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_true(qtest_get_irq(src, 0));
    g_assert_true(qtest_get_irq(src, 1));
    pcf8563_migrate(src, dst, uri);
    g_assert_true(qtest_get_irq(dst, 0));
    g_assert_true(qtest_get_irq(dst, 1));
    qtest_clock_step(dst, 32);
    g_assert_false(qtest_get_irq(dst, 1));
    qtest_quit(dst);
    qtest_quit(src);
    unlink(migration_path);
    g_free(migration_path);
    g_free(uri);
}

static void test_came_xts7_sd4_dat1_pad_control(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    gchar *migration_path = NULL;
    gchar *uri;
    int migration_fd;
    int trace_fd;
    QTestState *qts;
    QTestState *src;
    QTestState *dst;
    uint32_t source = 2U << 16;

    trace_fd = g_file_open_tmp("came-xts7-padctl-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 16M -d guest_errors "
                      "-trace enable=imx6_gpr_register_write "
                      "-trace enable=imx6_gpr_sd4_dat1_route "
                      "-trace file=%s", trace_path);
    qtest_irq_intercept_out_named(qts, "/machine/soc/iomuxc-gpr",
                                  "sd4-dat1");

    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_PAD_CTL), ==,
                    IOMUXC_SD4_DAT1_PAD_CTL_RESET);

    /* RegisterInfo stores only documented writable fields. */
    qtest_writel(qts, IOMUXC_SD4_DAT1_PAD_CTL, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_PAD_CTL), ==,
                    IOMUXC_SD4_DAT1_PAD_CTL_RW_MASK);

    /* The captured DT/live value changes SRE without changing PWM routing. */
    qtest_writel(qts, IOMUXC_SD4_DAT1_MUX, 2);
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2);
    qtest_writel(qts, PWM3_BASE + PWMSAR, 2);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_true(qtest_get_irq(qts, 1));
    qtest_writel(qts, IOMUXC_SD4_DAT1_PAD_CTL, 0x1b0b1);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_PAD_CTL), ==, 0x1b0b1);
    g_assert_true(qtest_get_irq(qts, 0));
    g_assert_true(qtest_get_irq(qts, 1));

    /* Reserved writes read back as zero under the RegisterInfo policy. */
    qtest_writel(qts, IOMUXC_SD4_DAT1_PAD_CTL,
                 0x1b0b1 | (1U << 31) | (1U << 9) | (1U << 1));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_PAD_CTL), ==, 0x1b0b1);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_PAD_CTL), ==,
                    IOMUXC_SD4_DAT1_PAD_CTL_RESET);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_SD4_DAT1_MUX), ==, 5);
    g_assert_false(qtest_get_irq(qts, 0));
    g_assert_false(qtest_get_irq(qts, 1));
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace, "change of value in reserved bitfields"));
    g_assert_nonnull(strstr(trace, "imx6_gpr_sd4_dat1_route"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);

    migration_fd = g_file_open_tmp("came-xts7-padctl-migration-XXXXXX",
                                   &migration_path, NULL);
    g_assert_cmpint(migration_fd, >=, 0);
    close(migration_fd);
    unlink(migration_path);
    uri = g_strdup_printf("file:%s", migration_path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IOMUXC_SD4_DAT1_PAD_CTL, 0x1b0b1);
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IOMUXC_SD4_DAT1_PAD_CTL), ==, 0x1b0b1);
    qtest_quit(dst);
    qtest_quit(src);
    unlink(migration_path);
    g_free(migration_path);
    g_free(uri);
}

static void test_came_xts7_pwm_event_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    uint32_t source = 2U << 16;

    fd = g_file_open_tmp("came-xts7-pwm-event-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, IMX6_GIC_QOM_PATH);
    qtest_irq_intercept_in(dst, IMX6_GIC_QOM_PATH);
    came_xts7_set_pwm_clock_profile(src);
    qtest_writel(src, PWM3_BASE + PWMPR, 2);
    qtest_writel(src, PWM3_BASE + PWMIR, PWMIR_CIE | PWMIR_RIE);
    qtest_writel(src, PWM3_BASE + PWMSR, PWMSR_FE);
    qtest_writel(src, PWM3_BASE + PWMSAR, 2);
    qtest_writel(src, PWM3_BASE + PWMSAR, 1);
    qtest_writel(src, PWM3_BASE + PWMCR,
                 source | (1U << PWMCR_REPEAT_SHIFT) | PWMCR_EN);
    qtest_clock_step(src, 16);
    g_assert_cmphex(qtest_readl(src, PWM3_BASE + PWMCNR), ==, 1);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMCNR), ==, 1);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSAR), ==, 2);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSR) & 7, ==, 1);
    qtest_clock_step(dst, 16);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSR) & PWMSR_CMP,
                    ==, PWMSR_CMP);
    g_assert_true(qtest_get_irq(dst, PWM3_GIC_SPI));
    qtest_clock_step(dst, 32);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSAR), ==, 2);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSR) & 7, ==, 1);
    qtest_clock_step(dst, 64);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSAR), ==, 1);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSR) & 7, ==, 0);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSR) & PWMSR_ROV,
                    ==, PWMSR_ROV);
    qtest_writel(dst, PWM3_BASE + PWMSR, PWMSR_CMP);
    g_assert_true(qtest_get_irq(dst, PWM3_GIC_SPI));
    qtest_writel(dst, PWM3_BASE + PWMSR, PWMSR_ROV);
    g_assert_false(qtest_get_irq(dst, PWM3_GIC_SPI));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_pwm_counter(void)
{
    const uint32_t source = 2U << 16;
    uint32_t ccgr4;
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M "
                                 "-d guest_errors");

    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2638);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 10000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 660);

    /* R38_PWM_COUNTER_PHASE: reads preserve partial prescaler ticks. */
    qtest_writel(qts, PWM3_BASE + PWMPR, 2638);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | (2U << 4) | PWMCR_EN);
    qtest_clock_step(qts, 45);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    qtest_clock_step(qts, 1);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 1);

    /* R38_PWM_COUNTER_PERIOD: the count wraps after PERIOD + 2 clocks. */
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2638);
    qtest_clock_step(qts, 39985);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 2639);
    qtest_clock_step(qts, 15);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);

    /* R38_PWM_COUNTER_RESET: period, enable, disable and SWR reset CNR. */
    qtest_clock_step(qts, 1000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 66);
    qtest_writel(qts, PWM3_BASE + PWMPR, 100);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    qtest_clock_step(qts, 1000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 66);
    qtest_writel(qts, PWM3_BASE + PWMCR, source);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    qtest_clock_step(qts, 1000);
    qtest_writel(qts, PWM3_BASE + PWMCR, PWMCR_SWR);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);

    /* R38_PWM_COUNTER_CLOCK_GATE: CCGR4 stops and restores the active input. */
    came_xts7_set_pwm_clock_profile(qts);
    qtest_writel(qts, PWM3_BASE + PWMPR, 2638);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 1000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 66);
    ccgr4 = qtest_readl(qts, CCM_CCGR4);
    qtest_writel(qts, CCM_CCGR4, ccgr4 & ~(3U << 20));
    qtest_clock_step(qts, 1000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 66);
    qtest_writel(qts, CCM_CCGR4, ccgr4);
    qtest_clock_step(qts, 1000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 132);

    /* The maximum period aliases 0xfffe and rolls after 65,536 ticks. */
    qtest_writel(qts, PWM3_BASE + PWMCR, source);
    qtest_writel(qts, PWM3_BASE + PWMPR, 0xffff);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 992969);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 65535);
    qtest_clock_step(qts, 31);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 2);
    qtest_clock_step(qts, 1000);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 68);
    qtest_writel(qts, PWM3_BASE + PWMCR, source);
    qtest_writel(qts, PWM3_BASE + PWMPR, 0xfffe);
    qtest_writel(qts, PWM3_BASE + PWMCR, source | PWMCR_EN);
    qtest_clock_step(qts, 992969);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 65535);
    qtest_clock_step(qts, 31);
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 2);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, PWM3_BASE + PWMCNR), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_pwm_counter_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-pwm-counter-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    came_xts7_set_pwm_clock_profile(src);
    qtest_writel(src, PWM3_BASE + PWMPR, 2638);
    qtest_writel(src, PWM3_BASE + PWMCR, (2U << 16) | PWMCR_EN);
    qtest_clock_step(src, 1000);
    g_assert_cmphex(qtest_readl(src, PWM3_BASE + PWMCNR), ==, 66);
    qtest_writel(src, PWM3_BASE + PWMCR,
                 (2U << 16) | (2U << 4) | PWMCR_EN);
    qtest_clock_step(src, 45);
    g_assert_cmphex(qtest_readl(src, PWM3_BASE + PWMCNR), ==, 66);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMCNR), ==, 66);
    qtest_clock_step(dst, 16);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMCNR), ==, 67);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_pwm_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-pwm-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, PWM3_BASE + PWMCR, PWMCR_EN);
    qtest_writel(src, PWM3_BASE + PWMSAR, 0x4242);
    qtest_writel(src, PWM3_BASE + PWMSAR, 0x4343);
    g_assert_cmphex(qtest_readl(src, PWM3_BASE + PWMSR) & 7, ==, 2);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMCR), ==, PWMCR_EN);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSR) & 7, ==, 2);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSAR), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_pwm_irq_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-pwm-irq-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, IMX6_GIC_QOM_PATH);
    qtest_irq_intercept_in(dst, IMX6_GIC_QOM_PATH);
    qtest_writel(src, PWM3_BASE + PWMIR, PWMIR_FIE);
    g_assert_true(qtest_get_irq(src, PWM3_GIC_SPI));

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMSR), ==, PWMSR_FE);
    g_assert_cmphex(qtest_readl(dst, PWM3_BASE + PWMIR), ==, PWMIR_FIE);
    g_assert_true(qtest_get_irq(dst, PWM3_GIC_SPI));
    qtest_writel(dst, PWM3_BASE + PWMSR, PWMSR_FE);
    g_assert_false(qtest_get_irq(dst, PWM3_GIC_SPI));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_channel_ready(void)
{
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M");
    static const hwaddr ready_map[] = {
        IPU1_CHA_BUF0_RDY0, IPU1_CHA_BUF0_RDY1,
        IPU1_CHA_BUF1_RDY0, IPU1_CHA_BUF1_RDY1,
    };
    static const unsigned ready_gpr_bit[] = { 28, 29, 30, 31 };
    uint32_t channel23 = BIT(23);
    unsigned i;

    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_GPR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY1), ==, 0);

    qtest_writel(qts, IPU1_IDMAC_CHA_EN1, channel23);
    qtest_writel(qts, IPU1_IDMAC_CHA_EN2, BIT(5));
    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN1), ==, channel23);
    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN2), ==, BIT(5));

    /* Other documented IPU_GPR fields retain their guest-visible bits. */
    qtest_writel(qts, IPU1_GPR, 0x00cabcde);
    g_assert_cmphex(qtest_readl(qts, IPU1_GPR), ==, 0x00cabcde);
    qtest_writel(qts, IPU1_GPR, 0);

    /* GPR reset selects write-one-to-set for the channel-ready maps. */
    qtest_writel(qts, IPU1_CHA_BUF0_RDY0, channel23);
    qtest_writel(qts, IPU1_CHA_BUF0_RDY1, BIT(5));
    qtest_writel(qts, IPU1_CHA_BUF1_RDY0, channel23);
    qtest_writel(qts, IPU1_CHA_BUF1_RDY1, BIT(5));
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY0), ==, channel23);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY1), ==, BIT(5));
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY0), ==, channel23);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY1), ==, BIT(5));

    /* Each W1C selector controls its own map in the manual's bit order. */
    qtest_writel(qts, IPU1_GPR, 0xf0000000);
    qtest_writel(qts, IPU1_CHA_BUF0_RDY0, channel23);
    qtest_writel(qts, IPU1_CHA_BUF0_RDY1, BIT(5));
    qtest_writel(qts, IPU1_CHA_BUF1_RDY0, channel23);
    qtest_writel(qts, IPU1_CHA_BUF1_RDY1, BIT(5));
    for (i = 0; i < ARRAY_SIZE(ready_map); i++) {
        qtest_writel(qts, IPU1_GPR, BIT(ready_gpr_bit[i]));
        qtest_writel(qts, ready_map[i], BIT(7));
        g_assert_cmphex(qtest_readl(qts, ready_map[i]), ==, 0);
        qtest_writel(qts, IPU1_GPR, 0);
        qtest_writel(qts, ready_map[i], BIT(7));
        g_assert_cmphex(qtest_readl(qts, ready_map[i]), ==, BIT(7));
        qtest_writel(qts, IPU1_GPR, BIT(ready_gpr_bit[i]));
        qtest_writel(qts, ready_map[i], BIT(7));
        g_assert_cmphex(qtest_readl(qts, ready_map[i]), ==, 0);
    }

    /* Linux selects write-one-to-clear for all four maps via IPU_GPR. */
    qtest_writel(qts, IPU1_GPR, 0xf0300000);
    g_assert_cmphex(qtest_readl(qts, IPU1_GPR), ==, 0xf0300000);
    qtest_writel(qts, IPU1_CHA_BUF0_RDY0, channel23);
    qtest_writel(qts, IPU1_CHA_BUF0_RDY1, BIT(5));
    qtest_writel(qts, IPU1_CHA_BUF1_RDY0, channel23);
    qtest_writel(qts, IPU1_CHA_BUF1_RDY1, BIT(5));
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_GPR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF0_RDY1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY1), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_ipu_current_buffer(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-current-buffer-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_ipu_current_buffer_read "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_CUR_BUF_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CUR_BUF_1), ==, 0);

    qtest_writel(qts, IPU1_CUR_BUF_0, BIT(23));
    qtest_writel(qts, IPU1_CUR_BUF_1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_CUR_BUF_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CUR_BUF_1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_CUR_BUF_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CUR_BUF_1), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "current-buffer read offset 0x20023c value 0"));
    g_assert_nonnull(strstr(trace,
                            "current-buffer read offset 0x200240 value 0"));
    unlink(trace_path);
    g_free(trace);
    g_free(trace_path);
}

static void test_came_xts7_ipu_triple_buffer(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd = g_file_open_tmp("came-xts7-ipu-triple-XXXXXX",
                             &trace_path, NULL);
    QTestState *qts;
    static const hwaddr current[] = {
        IPU1_TRIPLE_CUR_BUF0, IPU1_TRIPLE_CUR_BUF1,
        IPU1_TRIPLE_CUR_BUF2, IPU1_TRIPLE_CUR_BUF3,
    };

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_ipu_current_buffer_read "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_CH_DB_MODE0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_DB_MODE1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_TRB_MODE0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_TRB_MODE1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY1), ==, 0);

    qtest_writel(qts, IPU1_CHA_BUF2_RDY0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY0), ==,
                    0x18a02705);
    qtest_writel(qts, IPU1_GPR, BIT(20));
    qtest_writel(qts, IPU1_CHA_BUF2_RDY0, 0x18a02705);
    qtest_writel(qts, IPU1_GPR, 0);

    /* Manual DB selector masks preserve only documented channel fields. */
    qtest_writel(qts, IPU1_CH_DB_MODE0, UINT32_MAX);
    qtest_writel(qts, IPU1_CH_DB_MODE1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_DB_MODE0), ==,
                    0xbffeff2f);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_DB_MODE1), ==,
                    0x001fff02);
    qtest_writel(qts, IPU1_CH_DB_MODE0, 0);
    qtest_writel(qts, IPU1_CH_DB_MODE1, 0);

    /* Triple mode exposes the driver's per-channel selector words. */
    qtest_writel(qts, IPU1_CH_TRB_MODE0, BIT(23));
    qtest_writel(qts, IPU1_CH_TRB_MODE1, BIT(5));
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_TRB_MODE0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_TRB_MODE1), ==, BIT(5));

    /* Triple-current fields are RO; no QEMU DMA producer advances them. */
    for (unsigned int i = 0; i < ARRAY_SIZE(current); i++) {
        g_assert_cmphex(qtest_readl(qts, current[i]), ==, 0);
        qtest_writel(qts, current[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, current[i]), ==, 0);
    }

    /* GPR bits 20/21 independently select W1S/W1C for buffer-2 maps. */
    qtest_writel(qts, IPU1_CHA_BUF2_RDY0, BIT(23));
    qtest_writel(qts, IPU1_CHA_BUF2_RDY1, BIT(5));
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY1), ==, BIT(5));
    qtest_writel(qts, IPU1_GPR, BIT(20) | BIT(21));
    qtest_writel(qts, IPU1_CHA_BUF2_RDY0, BIT(23));
    qtest_writel(qts, IPU1_CHA_BUF2_RDY1, BIT(5));
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_DB_MODE0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_DB_MODE1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_TRB_MODE0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CH_TRB_MODE1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY1), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "current-buffer read offset 0x200258 value 0"));
    g_assert_nonnull(strstr(trace,
                            "current-buffer read offset 0x200264 value 0"));
    unlink(trace_path);
    g_free(trace);
    g_free(trace_path);
}

static void test_came_xts7_ipu_triple_buffer_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd = g_file_open_tmp("came-xts7-ipu-triple-migration-XXXXXX",
                             &path, NULL);
    QTestState *src;
    QTestState *dst;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");

    qtest_writel(src, IPU1_CH_DB_MODE0, BIT(23));
    qtest_writel(src, IPU1_CH_DB_MODE1, BIT(1));
    qtest_writel(src, IPU1_CH_TRB_MODE0, BIT(23));
    qtest_writel(src, IPU1_CH_TRB_MODE1, BIT(5));
    qtest_writel(src, IPU1_CHA_BUF2_RDY0, BIT(23));
    qtest_writel(src, IPU1_CHA_BUF2_RDY1, BIT(5));
    qtest_writel(src, IPU1_GPR, BIT(20) | BIT(21));
    pcf8563_migrate(src, dst, uri);

    g_assert_cmphex(qtest_readl(dst, IPU1_CH_DB_MODE0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_DB_MODE1), ==, BIT(1));
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_TRB_MODE0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_TRB_MODE1), ==, BIT(5));
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF2_RDY0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF2_RDY1), ==, BIT(5));
    g_assert_cmphex(qtest_readl(dst, IPU1_TRIPLE_CUR_BUF1), ==, 0);

    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_DB_MODE0), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_DB_MODE1), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_TRB_MODE0), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_TRB_MODE1), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF2_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF2_RDY1), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_sub_addr(void)
{
    static const uint32_t masks[] = {
        UINT32_MAX, 0x7f7f7f7f, 0x007f7f7f, 0x7f7f7f7f, 0x007f7f7f,
    };
    static const uint32_t target_values[] = {
        0, 0x00000045, 0, 0x46004241, 0x00444047,
    };
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M");

    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN1), ==, 0);
    qtest_writel(qts, IPU1_IDMAC_CHA_EN1, BIT(23));
    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN1), ==, BIT(23));

    for (unsigned int i = 0; i < ARRAY_SIZE(masks); i++) {
        hwaddr addr = IPU1_IDMAC_SUB_ADDR(i);

        g_assert_cmphex(qtest_readl(qts, addr), ==, 0);
        qtest_writel(qts, addr, UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, addr), ==, masks[i]);
        qtest_writel(qts, addr, target_values[i]);
        g_assert_cmphex(qtest_readl(qts, addr), ==, target_values[i]);
    }

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_CHA_EN1), ==, 0);
    for (unsigned int i = 0; i < ARRAY_SIZE(masks); i++) {
        g_assert_cmphex(qtest_readl(qts, IPU1_IDMAC_SUB_ADDR(i)), ==, 0);
    }
    qtest_quit(qts);
}

static void test_came_xts7_ipu_sub_addr_migration(void)
{
    static const uint32_t values[] = {
        0x89abcdef, 0x46004241, 0x00551223, 0x24681357, 0x00444047,
    };
    static const uint32_t masks[] = {
        UINT32_MAX, 0x7f7f7f7f, 0x007f7f7f, 0x7f7f7f7f, 0x007f7f7f,
    };
    gchar *path = NULL;
    gchar *uri;
    int fd = g_file_open_tmp("came-xts7-ipu-sub-addr-migration-XXXXXX",
                             &path, NULL);
    QTestState *src;
    QTestState *dst;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");

    for (unsigned int i = 0; i < ARRAY_SIZE(values); i++) {
        qtest_writel(src, IPU1_IDMAC_SUB_ADDR(i), values[i]);
    }
    pcf8563_migrate(src, dst, uri);

    for (unsigned int i = 0; i < ARRAY_SIZE(values); i++) {
        g_assert_cmphex(qtest_readl(dst, IPU1_IDMAC_SUB_ADDR(i)), ==,
                        values[i] & masks[i]);
    }
    qtest_system_reset(dst);
    for (unsigned int i = 0; i < ARRAY_SIZE(values); i++) {
        g_assert_cmphex(qtest_readl(dst, IPU1_IDMAC_SUB_ADDR(i)), ==, 0);
    }

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_int_stat(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-int-stat-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_ipu_int_stat_read "
                      "-trace file=%s", trace_path);

    for (unsigned int i = 1; i <= 15; i++) {
        g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(i)), ==, 0);
        qtest_writel(qts, IPU1_INT_STAT(i), UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(i)), ==, 0);
    }

    qtest_system_reset(qts);
    for (unsigned int i = 1; i <= 15; i++) {
        g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(i)), ==, 0);
    }
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU interrupt-status read offset "
                            "0x200200 value 0"));
    g_assert_nonnull(strstr(trace,
                            "IPU interrupt-status read offset "
                            "0x200238 value 0"));
    unlink(trace_path);
    g_free(trace);
    g_free(trace_path);
}

static void test_came_xts7_ipu_channel_ready_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-channel-ready-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");

    qtest_writel(src, IPU1_IDMAC_CHA_EN1, BIT(23));
    qtest_writel(src, IPU1_IDMAC_CHA_EN2, BIT(5));
    qtest_writel(src, IPU1_CHA_BUF0_RDY0, BIT(23));
    qtest_writel(src, IPU1_CHA_BUF1_RDY1, BIT(5));
    qtest_writel(src, IPU1_GPR, 0xf0300000);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_IDMAC_CHA_EN1), ==, BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_IDMAC_CHA_EN2), ==, BIT(5));
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF0_RDY0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF1_RDY1), ==, BIT(5));
    g_assert_cmphex(qtest_readl(dst, IPU1_GPR), ==, 0xf0300000);

    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, IPU1_IDMAC_CHA_EN1), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_IDMAC_CHA_EN2), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF0_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF1_RDY1), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_GPR), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_conf(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace enable=imx6_ipu_reset -trace file=%s",
                      trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_CONF), ==, 0);
    qtest_writel(qts, IPU1_CONF, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_CONF), ==, IPU1_CONF_MASK);
    qtest_writel(qts, IPU1_CONF, BIT(4));
    g_assert_cmphex(qtest_readl(qts, IPU1_CONF), ==, 0);

    qtest_readl(qts, IPU1_BASE);
    qtest_readl(qts, IPU1_BASE);
    qtest_writel(qts, IPU1_BASE + 4, 0x12345678);
    qtest_writel(qts, IPU1_BASE + 4, 0x87654321);
    g_assert_cmphex(qtest_readl(qts, IPU1_BASE + 4), ==, 0);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, IPU1_CONF), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_register_write"),
                     >=, 2);
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_unimplemented"),
                     ==, 3);
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_reset"), >=, 2);
    g_assert_nonnull(strstr(trace, "unimplemented read at offset 0x0"));
    g_assert_nonnull(strstr(trace, "unimplemented write at offset 0x4"));
    g_assert_nonnull(strstr(trace, "change of value in reserved bitfields"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_dmfc(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-dmfc-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");

    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_WR_CHAN), ==, 0);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_WR_CHAN_DEF), ==,
                    0x20202020);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_DP_CHAN), ==, 0);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_DP_CHAN_DEF), ==,
                    0x20202020);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_GENERAL1), ==, 3);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_GENERAL2), ==, 0);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_IC_CTRL), ==, 2);

    qtest_writel(src, IPU1_DMFC_WR_CHAN, 0x00000090);
    qtest_writel(src, IPU1_DMFC_WR_CHAN_DEF, 0x202020f6);
    qtest_writel(src, IPU1_DMFC_DP_CHAN, 0x00009694);
    qtest_writel(src, IPU1_DMFC_DP_CHAN_DEF, 0x2020f6f6);
    qtest_writel(src, IPU1_DMFC_GENERAL1, UINT32_MAX);
    qtest_writel(src, IPU1_DMFC_GENERAL2, 0x12345678);
    qtest_writel(src, IPU1_DMFC_IC_CTRL, 0x12345678);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_WR_CHAN), ==, 0x90);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_WR_CHAN_DEF), ==,
                    0x202020f6);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_DP_CHAN), ==, 0x9694);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_DP_CHAN_DEF), ==,
                    0x2020f6f6);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_GENERAL1), ==,
                    0x01fffe63);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_GENERAL2), ==,
                    0x12345678 & 0x1fff1fff);
    g_assert_cmphex(qtest_readl(src, IPU1_DMFC_IC_CTRL), ==,
                    0x12345678 & 0xfffffff7);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_WR_CHAN), ==, 0x90);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_WR_CHAN_DEF), ==,
                    0x202020f6);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_DP_CHAN), ==, 0x9694);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_DP_CHAN_DEF), ==,
                    0x2020f6f6);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_GENERAL1), ==,
                    0x01fffe63);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_GENERAL2), ==,
                    0x12345678 & 0x1fff1fff);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_IC_CTRL), ==,
                    0x12345678 & 0xfffffff7);

    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_WR_CHAN), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_WR_CHAN_DEF), ==,
                    0x20202020);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_DP_CHAN), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_DP_CHAN_DEF), ==,
                    0x20202020);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_GENERAL1), ==, 3);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_GENERAL2), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_DMFC_IC_CTRL), ==, 2);
    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_int_ctrl(void)
{
    static const uint32_t masks[15] = {
        0xbffeff2f, 0x001fff02, 0xbffeff2f, 0x001fff02,
        0xbffeff2f, 0x001fff02, 0xbf8fffff, 0x00181e02,
        0xdc000001, 0x777f000f, 0x0670182f, 0x0007ffff,
        0xbffeff2f, 0x001fff02, UINT32_MAX,
    };
    gchar *path = NULL;
    gchar *uri;
    gchar *trace_path = NULL;
    gchar *trace;
    int fd;
    QTestState *qts;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-int-ctrl-trace-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-trace enable=imx6_ipu_int_ctrl_write "
                      "-trace file=%s", trace_path);

    /*
     * Interrupt-control reset, writable-state, and reserved-zero readback;
     * no interrupt causes are generated.
     */
    for (unsigned int i = 0; i < ARRAY_SIZE(masks); i++) {
        hwaddr addr = IPU1_INT_CTRL(i + 1);

        g_assert_cmphex(qtest_readl(qts, addr), ==, 0);
        qtest_writel(qts, addr, UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, addr), ==, masks[i]);
    }
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    for (unsigned int i = 0; i < ARRAY_SIZE(masks); i++) {
        g_assert_cmphex(qtest_readl(qts, IPU1_INT_CTRL(i + 1)), ==, 0);
    }
    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace,
                                       "imx6_ipu_int_ctrl_write"),
                     >=, 15);
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);

    fd = g_file_open_tmp("came-xts7-ipu-int-ctrl-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    qts = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(qts, IPU1_INT_CTRL(5), 0x81234567);
    pcf8563_migrate(qts, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_CTRL(5)), ==,
                    0x81234567 & masks[4]);
    qtest_quit(dst);
    qtest_quit(qts);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_csi1_cpd(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    const hwaddr regs[] = {
        IPU1_CSI1_CPD_RC0, IPU1_CSI1_CPD_RC1, IPU1_CSI1_CPD_RC2,
        IPU1_CSI1_CPD_RC3, IPU1_CSI1_CPD_RC4,
        IPU1_CSI1_CPD_GRC1, IPU1_CSI1_CPD_GRC2,
    };

    fd = g_file_open_tmp("came-xts7-ipu-csi1-cpd-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");

    qtest_writel(src, IPU1_CSI1_CPD_CTRL, 0x8885);
    g_assert_cmphex(qtest_readl(src, IPU1_CSI1_CPD_CTRL), ==, 0);
    qtest_writel(src, IPU1_CSI1_CPD_RC0, 0x0380);
    qtest_writel(src, IPU1_CSI1_CPD_RC1, 0x8845);
    qtest_writel(src, IPU1_CSI1_CPD_RC2, 0x0180);
    qtest_writel(src, IPU1_CSI1_CPD_RC3, 0x0000);
    qtest_writel(src, IPU1_CSI1_CPD_RC4, 0x0280);
    qtest_writel(src, IPU1_CSI1_CPD_GRC1, 0x8805);
    qtest_writel(src, IPU1_CSI1_CPD_GRC2, 0x0380);
    const uint32_t captured[] = { 0x0180, 0x0045, 0x0180, 0, 0x0080,
                                  0x0005, 0x0180 };
    for (unsigned i = 0; i < ARRAY_SIZE(regs); i++) {
        g_assert_cmphex(qtest_readl(src, regs[i]), ==, captured[i]);
    }

    for (unsigned i = 0; i < ARRAY_SIZE(regs); i++) {
        qtest_writel(src, regs[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(src, regs[i]), ==, 0x01ff01ff);
    }
    qtest_writel(src, IPU1_CSI1_CPD_CTRL, UINT32_MAX);
    g_assert_cmphex(qtest_readl(src, IPU1_CSI1_CPD_CTRL), ==, 0);

    pcf8563_migrate(src, dst, uri);
    for (unsigned i = 0; i < ARRAY_SIZE(regs); i++) {
        g_assert_cmphex(qtest_readl(dst, regs[i]), ==, 0x01ff01ff);
    }

    qtest_system_reset(dst);
    for (unsigned i = 0; i < ARRAY_SIZE(regs); i++) {
        g_assert_cmphex(qtest_readl(dst, regs[i]), ==, 0);
    }
    g_assert_cmphex(qtest_readl(dst, IPU1_CSI1_CPD_CTRL), ==, 0);
    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_csi0_setup(void)
{
    const hwaddr regs[] = {
        IPU1_CSI0_SENS_CONF, IPU1_CSI0_SENS_FRM_SIZE,
        IPU1_CSI0_ACT_FRM_SIZE, IPU1_CSI0_OUT_FRM_CTRL,
        IPU1_CSI0_CCIR_CODE_1,
    };
    const uint32_t masks[] = {
        0x9fffffff, 0x0fff1fff, 0x0fff1fff, 0xdfff0fff, 0x013f0fff,
    };
    const uint32_t captured[] = {
        0x00000a00, 0x027002cf, 0x01df027f, 0, 0,
    };
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M -d unimp");

    for (unsigned int i = 0; i < ARRAY_SIZE(regs); i++) {
        g_assert_cmphex(qtest_readl(qts, regs[i]), ==, 0);
        qtest_writel(qts, regs[i], captured[i]);
        g_assert_cmphex(qtest_readl(qts, regs[i]), ==, captured[i]);
    }
    qtest_writel(qts, IPU1_CSI0_SENS_CONF, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_CSI0_SENS_CONF), ==, masks[0]);
    for (unsigned int i = 1; i < ARRAY_SIZE(regs); i++) {
        qtest_writel(qts, regs[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, regs[i]), ==, masks[i]);
    }
    qtest_writel(qts, IPU1_CSI0_SENS_CONF, 0x20000000);
    g_assert_cmphex(qtest_readl(qts, IPU1_CSI0_SENS_CONF), ==, 0);
    qtest_system_reset(qts);
    for (unsigned int i = 0; i < ARRAY_SIZE(regs); i++) {
        g_assert_cmphex(qtest_readl(qts, regs[i]), ==, 0);
    }
    qtest_quit(qts);
}

static void test_came_xts7_ipu_csi0_setup_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    const hwaddr regs[] = {
        IPU1_CSI0_SENS_CONF, IPU1_CSI0_SENS_FRM_SIZE,
        IPU1_CSI0_ACT_FRM_SIZE, IPU1_CSI0_OUT_FRM_CTRL,
        IPU1_CSI0_CCIR_CODE_1,
    };
    const uint32_t values[] = {
        0x00000a00, 0x027002cf, 0x01df027f, 0x12345678, 0x01020304,
    };
    const uint32_t masks[] = {
        0x9fffffff, 0x0fff1fff, 0x0fff1fff, 0xdfff0fff, 0x013f0fff,
    };

    fd = g_file_open_tmp("came-xts7-ipu-csi0-setup-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");

    for (unsigned int i = 0; i < ARRAY_SIZE(regs); i++) {
        qtest_writel(src, regs[i], values[i]);
    }
    pcf8563_migrate(src, dst, uri);
    for (unsigned int i = 0; i < ARRAY_SIZE(regs); i++) {
        g_assert_cmphex(qtest_readl(dst, regs[i]), ==, values[i] & masks[i]);
    }
    qtest_system_reset(dst);
    for (unsigned int i = 0; i < ARRAY_SIZE(regs); i++) {
        g_assert_cmphex(qtest_readl(dst, regs[i]), ==, 0);
    }
    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_cpmem(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-cpmem-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_cpmem_read "
                      "-trace enable=imx6_ipu_cpmem_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace enable=imx6_ipu_reset -trace file=%s",
                      trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE + 4), ==, 0);
    qtest_writel(qts, IPU1_CPMEM_BASE, 0x12345678);
    qtest_writel(qts, IPU1_CPMEM_BASE + 4, 0x89abcdef);
    qtest_writel(qts, IPU1_CPMEM_BASE + IPU1_CPMEM_ROW_STRIDE,
                 0x0badc0de);
    qtest_writel(qts, IPU1_CPMEM_BASE + 2 * IPU1_CPMEM_ROW_STRIDE,
                 0xfeedface);
    qtest_writel(qts, IPU1_CPMEM_LAST_WORD, 0x76543210);
    qtest_writeb(qts, IPU1_CPMEM_BASE, 0x55);
    g_assert_cmphex(qtest_readb(qts, IPU1_CPMEM_BASE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE), ==, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE + 4), ==, 0x89abcdef);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE +
                                IPU1_CPMEM_ROW_STRIDE), ==, 0x0badc0de);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE +
                                2 * IPU1_CPMEM_ROW_STRIDE), ==, 0xfeedface);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_LAST_WORD), ==, 0x76543210);

    qtest_writel(qts, IPU1_CPMEM_BASE + 0x14, 0x11223344);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE + 0x14), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE + 0x1400), ==, 0);

    qtest_writel(qts, IPU1_MEM_RST, IPU1_MEM_RST_START | BIT(1));
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE), ==, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_LAST_WORD), ==, 0x76543210);

    qtest_writel(qts, IPU1_MEM_RST, IPU1_MEM_RST_START | BIT(2));
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_LAST_WORD), ==, 0);

    qtest_writel(qts, IPU1_CPMEM_BASE, 0x55aa55aa);
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, IPU1_CPMEM_BASE), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_cpmem_read"), >=, 9);
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_cpmem_write"), >=, 6);
    g_assert_cmpuint(count_trace_events(trace,
                                        "imx6_ipu_unimplemented"), ==, 3);
    g_assert_nonnull(strstr(trace, "unimplemented write at offset 0x300014"));
    g_assert_nonnull(strstr(trace, "unimplemented read at offset 0x300014"));
    g_assert_nonnull(strstr(trace, "unimplemented read at offset 0x301400"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void came_xts7_test_cpmem_field(uint32_t *words, unsigned int row,
                                       unsigned int first,
                                       unsigned int width, uint32_t value)
{
    unsigned int base = row * 5;

    for (unsigned int bit = 0; bit < width; bit++) {
        unsigned int pos = first + bit;

        words[base + pos / 32] |= ((value >> bit) & 1) << (pos % 32);
    }
}

static void test_came_xts7_ipu_scanout(void)
{
    static const uint32_t pixels[] = {
        0xff112233, 0xff445566, 0xff778899, 0xffaabbcc,
        0xffddee11, 0xff224466, 0xff88aacc, 0xff13579b,
    };
    static const uint8_t expected_rgb[] = {
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb,
        0xcc, 0xdd, 0xee, 0x11, 0x22, 0x44, 0x66, 0x88, 0xaa, 0xcc, 0x13,
        0x57, 0x9b,
    };
    const uint64_t fb = RAM_BASE + 0x1000;
    const uint64_t cpmem = IPU1_CPMEM_BASE + 23 * 0x40;
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint32_t words[10] = { 0 };
    g_autofree char *path = NULL;
    g_autofree char *ppm = NULL;
    gsize ppm_len;
    unsigned int width, height, maxval;
    int header_len = 0;
    int fd;
    QDict *response;

    for (unsigned int i = 0; i < ARRAY_SIZE(pixels); i++) {
        uint8_t le_pixel[sizeof(uint32_t)];

        stl_le_p(le_pixel, pixels[i]);
        qtest_memwrite(qts, fb + i * sizeof(uint32_t), le_pixel,
                       sizeof(le_pixel));
    }

    /* Channel 23: 4x2 RGB32, 16-byte stride, EBA0 at fb. */
    came_xts7_test_cpmem_field(words, 0, 125, 13, 3);
    came_xts7_test_cpmem_field(words, 0, 138, 12, 1);
    came_xts7_test_cpmem_field(words, 1, 0, 29, fb >> 3);
    came_xts7_test_cpmem_field(words, 1, 85, 4, 7);
    came_xts7_test_cpmem_field(words, 1, 102, 14, 15);
    for (unsigned int i = 0; i < ARRAY_SIZE(words); i++) {
        hwaddr addr = cpmem + (i / 5) * IPU1_CPMEM_ROW_STRIDE +
                      (i % 5) * sizeof(uint32_t);

        qtest_writel(qts, addr, words[i]);
    }
    qtest_writel(qts, IPU1_IDMAC_CHA_EN1, 1U << 23);

    fd = g_file_open_tmp("came-xts7-ipu-scanout-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    response = qtest_qmp(qts,
        "{ 'execute': 'screendump', 'arguments': "
        "{ 'filename': %s, 'format': 'ppm' } }", path);
    g_assert_nonnull(response);
    g_assert_null(qdict_get(response, "error"));
    qobject_unref(response);

    g_assert_true(g_file_get_contents(path, &ppm, &ppm_len, NULL));
    g_assert_cmpint(sscanf(ppm, "P6\n%u %u\n%u\n%n", &width, &height,
                           &maxval, &header_len), ==, 3);
    g_assert_cmpuint(width, ==, 4);
    g_assert_cmpuint(height, ==, 2);
    g_assert_cmpuint(maxval, ==, 255);
    g_assert_cmpuint(ppm_len, >=, (gsize)header_len + sizeof(expected_rgb));
    g_assert_cmpmem(ppm + header_len, sizeof(expected_rgb), expected_rgb,
                    sizeof(expected_rgb));

    /* Disabling scanout retains the last valid host surface. */
    qtest_writel(qts, IPU1_IDMAC_CHA_EN1, 0);
    g_clear_pointer(&ppm, g_free);
    response = qtest_qmp(qts,
        "{ 'execute': 'screendump', 'arguments': "
        "{ 'filename': %s, 'format': 'ppm' } }", path);
    g_assert_nonnull(response);
    g_assert_null(qdict_get(response, "error"));
    qobject_unref(response);
    g_assert_true(g_file_get_contents(path, &ppm, &ppm_len, NULL));
    header_len = 0;
    g_assert_cmpint(sscanf(ppm, "P6\n%u %u\n%u\n%n", &width, &height,
                           &maxval, &header_len), ==, 3);
    g_assert_cmpuint(width, ==, 4);
    g_assert_cmpuint(height, ==, 2);
    g_assert_cmpuint(maxval, ==, 255);
    g_assert_cmpuint(ppm_len, >=, (gsize)header_len + sizeof(expected_rgb));
    g_assert_cmpmem(ppm + header_len, sizeof(expected_rgb), expected_rgb,
                    sizeof(expected_rgb));

    /* An unsupported PFS value also retains the last valid host surface. */
    words[7] = (words[7] & ~(0xfU << 21)) | (6U << 21);
    qtest_writel(qts, cpmem + IPU1_CPMEM_ROW_STRIDE + 2 * sizeof(uint32_t),
                 words[7]);
    qtest_writel(qts, IPU1_IDMAC_CHA_EN1, 1U << 23);
    g_clear_pointer(&ppm, g_free);
    response = qtest_qmp(qts,
        "{ 'execute': 'screendump', 'arguments': "
        "{ 'filename': %s, 'format': 'ppm' } }", path);
    g_assert_nonnull(response);
    g_assert_null(qdict_get(response, "error"));
    qobject_unref(response);
    g_assert_true(g_file_get_contents(path, &ppm, &ppm_len, NULL));
    header_len = 0;
    g_assert_cmpint(sscanf(ppm, "P6\n%u %u\n%u\n%n", &width, &height,
                           &maxval, &header_len), ==, 3);
    g_assert_cmpuint(width, ==, 4);
    g_assert_cmpuint(height, ==, 2);
    g_assert_cmpuint(maxval, ==, 255);
    g_assert_cmpuint(ppm_len, >=, (gsize)header_len + sizeof(expected_rgb));
    g_assert_cmpmem(ppm + header_len, sizeof(expected_rgb), expected_rgb,
                    sizeof(expected_rgb));

    qtest_quit(qts);
    unlink(path);
}

static void test_came_xts7_ipu_fb_page_flip(void)
{
    const uint64_t fb0 = RAM_BASE + 0x1000;
    const uint64_t fb1 = fb0 + 1024 * 600 * 4;
    const uint64_t fb2 = fb1 + 1024 * 600 * 4;
    const uint64_t cpmem = IPU1_CPMEM_BASE + 23 * 0x40;
    const uint64_t cpmem_buf2 = IPU1_CPMEM_BASE + 69 * 0x40;
    uint32_t words[10] = { 0 };
    uint32_t buf2_words[10] = { 0 };
    uint8_t pixel[4];
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    g_autofree char *path = NULL;
    g_autofree char *ppm = NULL;
    gsize ppm_len;
    unsigned int width, height, maxval;
    int header_len = 0;
    int fd;
    QDict *response;

    stl_le_p(pixel, 0xff112233);
    qtest_memwrite(qts, fb0, pixel, sizeof(pixel));
    stl_le_p(pixel, 0xffaabbcc);
    qtest_memwrite(qts, fb1, pixel, sizeof(pixel));
    stl_le_p(pixel, 0xff778899);
    qtest_memwrite(qts, fb2, pixel, sizeof(pixel));
    came_xts7_test_cpmem_field(words, 0, 125, 13, 1023);
    came_xts7_test_cpmem_field(words, 0, 138, 12, 599);
    came_xts7_test_cpmem_field(words, 1, 0, 29, fb0 >> 3);
    came_xts7_test_cpmem_field(words, 1, 29, 29, fb1 >> 3);
    came_xts7_test_cpmem_field(words, 1, 85, 4, 7);
    came_xts7_test_cpmem_field(words, 1, 102, 14, 4095);
    came_xts7_test_cpmem_field(buf2_words, 1, 0, 29, fb2 >> 3);
    for (unsigned int i = 0; i < ARRAY_SIZE(words); i++) {
        qtest_writel(qts, cpmem + (i / 5) * IPU1_CPMEM_ROW_STRIDE +
                     (i % 5) * sizeof(uint32_t), words[i]);
        qtest_writel(qts, cpmem_buf2 + (i / 5) * IPU1_CPMEM_ROW_STRIDE +
                     (i % 5) * sizeof(uint32_t), buf2_words[i]);
    }
    qtest_writel(qts, IPU1_CH_TRB_MODE0, BIT(23));
    qtest_writel(qts, IPU1_IDMAC_CHA_EN1, BIT(23));

    fd = g_file_open_tmp("came-xts7-ipu-page-flip-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    response = qtest_qmp(qts,
        "{ 'execute': 'screendump', 'arguments': "
        "{ 'filename': %s, 'format': 'ppm' } }", path);
    g_assert_nonnull(response);
    g_assert_null(qdict_get(response, "error"));
    qobject_unref(response);
    g_assert_true(g_file_get_contents(path, &ppm, &ppm_len, NULL));
    g_assert_cmpint(sscanf(ppm, "P6\n%u %u\n%u\n%n", &width, &height,
                           &maxval, &header_len), ==, 3);
    g_assert_cmpuint(width, ==, 1024);
    g_assert_cmpuint(height, ==, 600);
    g_assert_cmpmem(ppm + header_len, 3, "\x11\x22\x33", 3);

    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");
    qtest_writel(qts, IPU1_INT_CTRL(1), BIT(23));
    qtest_writel(qts, IPU1_CHA_BUF1_RDY0, BIT(23));
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY0) & BIT(23), !=, 0);
    qtest_clock_step(qts, IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(qts, IPU1_TRIPLE_CUR_BUF1) & (3 << 14), ==,
                    1 << 14);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY0) & BIT(23), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(1)) & BIT(23), ==,
                    BIT(23));
    g_assert_true(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));

    g_clear_pointer(&ppm, g_free);
    response = qtest_qmp(qts,
        "{ 'execute': 'screendump', 'arguments': "
        "{ 'filename': %s, 'format': 'ppm' } }", path);
    g_assert_nonnull(response);
    g_assert_null(qdict_get(response, "error"));
    qobject_unref(response);
    g_assert_true(g_file_get_contents(path, &ppm, &ppm_len, NULL));
    header_len = 0;
    g_assert_cmpint(sscanf(ppm, "P6\n%u %u\n%u\n%n", &width, &height,
                           &maxval, &header_len), ==, 3);
    g_assert_cmpmem(ppm + header_len, 3, "\xaa\xbb\xcc", 3);

    qtest_writel(qts, IPU1_CHA_BUF2_RDY0, BIT(23));
    qtest_clock_step(qts, IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(qts, IPU1_TRIPLE_CUR_BUF1) & (3 << 14), ==,
                    2 << 14);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY0) & BIT(23), ==, 0);
    g_clear_pointer(&ppm, g_free);
    response = qtest_qmp(qts,
        "{ 'execute': 'screendump', 'arguments': "
        "{ 'filename': %s, 'format': 'ppm' } }", path);
    g_assert_nonnull(response);
    g_assert_null(qdict_get(response, "error"));
    qobject_unref(response);
    g_assert_true(g_file_get_contents(path, &ppm, &ppm_len, NULL));
    header_len = 0;
    g_assert_cmpint(sscanf(ppm, "P6\n%u %u\n%u\n%n", &width, &height,
                           &maxval, &header_len), ==, 3);
    g_assert_cmpmem(ppm + header_len, 3, "\x77\x88\x99", 3);

    qtest_writel(qts, IPU1_INT_STAT(1), BIT(23));
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_TRIPLE_CUR_BUF1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF1_RDY0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_CHA_BUF2_RDY0), ==, 0);
    g_assert_false(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));
    qtest_quit(qts);
    unlink(path);
}

static void came_xts7_ipu_configure_nfack_frame(QTestState *qts,
                                                uint32_t width,
                                                uint32_t height,
                                                uint32_t stride)
{
    const uint64_t fb = RAM_BASE + 0x1000;
    const uint64_t cpmem = IPU1_CPMEM_BASE + 23 * 0x40;
    uint32_t words[10] = { 0 };

    came_xts7_test_cpmem_field(words, 0, 125, 13, width - 1);
    came_xts7_test_cpmem_field(words, 0, 138, 12, height - 1);
    came_xts7_test_cpmem_field(words, 1, 0, 29, fb >> 3);
    came_xts7_test_cpmem_field(words, 1, 85, 4, 7);
    came_xts7_test_cpmem_field(words, 1, 102, 14, stride - 1);
    for (unsigned int i = 0; i < ARRAY_SIZE(words); i++) {
        hwaddr addr = cpmem + (i / 5) * IPU1_CPMEM_ROW_STRIDE +
                      (i % 5) * sizeof(uint32_t);

        qtest_writel(qts, addr, words[i]);
    }
}

static void test_came_xts7_ipu_page_flip_migration(void)
{
    const uint64_t cpmem = IPU1_CPMEM_BASE + 23 * 0x40;
    const uint64_t fb0 = RAM_BASE + 0x1000;
    const uint64_t fb1 = fb0 + 1024 * 600 * 4;
    uint32_t words[10] = { 0 };
    g_autofree char *path = NULL;
    g_autofree char *uri = NULL;
    int fd = g_file_open_tmp("came-xts7-ipu-page-flip-migrate-XXXXXX",
                             &path, NULL);
    QTestState *src;
    QTestState *dst;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");

    came_xts7_test_cpmem_field(words, 0, 125, 13, 1023);
    came_xts7_test_cpmem_field(words, 0, 138, 12, 599);
    came_xts7_test_cpmem_field(words, 1, 0, 29, fb0 >> 3);
    came_xts7_test_cpmem_field(words, 1, 29, 29, fb1 >> 3);
    came_xts7_test_cpmem_field(words, 1, 85, 4, 7);
    came_xts7_test_cpmem_field(words, 1, 102, 14, 4095);
    for (unsigned int i = 0; i < ARRAY_SIZE(words); i++) {
        qtest_writel(src, cpmem + (i / 5) * IPU1_CPMEM_ROW_STRIDE +
                     (i % 5) * sizeof(uint32_t), words[i]);
    }
    qtest_writel(src, IPU1_CH_TRB_MODE0, BIT(23));
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, BIT(23));
    qtest_writel(src, IPU1_CHA_BUF1_RDY0, BIT(23));
    g_assert_cmphex(qtest_readl(src, IPU1_CHA_BUF1_RDY0) & BIT(23), !=, 0);
    qtest_clock_step(src, IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(1)) & BIT(23), ==,
                    BIT(23));
    g_assert_cmphex(qtest_readl(src, IPU1_TRIPLE_CUR_BUF1) & (3 << 14), ==,
                    1 << 14);
    g_assert_cmphex(qtest_readl(src, IPU1_CHA_BUF1_RDY0) & BIT(23), ==, 0);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_TRB_MODE0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_TRIPLE_CUR_BUF1) & (3 << 14), ==,
                    1 << 14);
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF1_RDY0) & BIT(23), ==, 0);

    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, IPU1_TRIPLE_CUR_BUF1), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_TRB_MODE0), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");

    for (unsigned int i = 0; i < ARRAY_SIZE(words); i++) {
        qtest_writel(src, cpmem + (i / 5) * IPU1_CPMEM_ROW_STRIDE +
                     (i % 5) * sizeof(uint32_t), words[i]);
    }
    qtest_writel(src, IPU1_CH_DB_MODE0, BIT(23));
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, BIT(23));
    qtest_writel(src, IPU1_CHA_BUF1_RDY0, BIT(23));
    qtest_clock_step(src, IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(src, IPU1_CUR_BUF_0) & BIT(23), ==,
                    BIT(23));
    g_assert_cmphex(qtest_readl(src, IPU1_CHA_BUF1_RDY0) & BIT(23), ==, 0);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_DB_MODE0), ==, BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_CUR_BUF_0) & BIT(23), ==,
                    BIT(23));
    g_assert_cmphex(qtest_readl(dst, IPU1_CHA_BUF1_RDY0) & BIT(23), ==, 0);
    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, IPU1_CUR_BUF_0), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IPU1_CH_DB_MODE0), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
}

static void test_came_xts7_ipu_channel23_nfack_frame_irq(void)
{
    g_autofree char *path = NULL;
    g_autofree char *uri = NULL;
    int fd = g_file_open_tmp("came-xts7-ipu-nfack-XXXXXX", &path, NULL);
    QTestState *src, *dst;

    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, "/machine/soc/a9mpcore/gic");
    qtest_irq_intercept_in(dst, "/machine/soc/a9mpcore/gic");

    came_xts7_ipu_configure_nfack_frame(src, 1024, 600, 4096);
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, IPU1_NFACK23);
    g_assert_false(qtest_get_irq(src, IPU1_SYNC_GIC_INPUT));
    qtest_clock_step(src, IPU1_FRAME_PERIOD_NS - 1);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, 0);
    qtest_clock_step(src, 1);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, IPU1_NFACK23);
    g_assert_false(qtest_get_irq(src, IPU1_SYNC_GIC_INPUT));

    qtest_writel(src, IPU1_INT_CTRL(3), IPU1_NFACK23);
    g_assert_true(qtest_get_irq(src, IPU1_SYNC_GIC_INPUT));
    qtest_writel(src, IPU1_INT_STAT(3), IPU1_NFACK23);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, 0);
    g_assert_false(qtest_get_irq(src, IPU1_SYNC_GIC_INPUT));

    qtest_clock_step(src, IPU1_FRAME_PERIOD_NS);
    g_assert_true(qtest_get_irq(src, IPU1_SYNC_GIC_INPUT));
    qtest_writel(src, IPU1_INT_STAT(3), IPU1_NFACK23);
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, 0);
    qtest_clock_step(src, 2 * IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, 0);
    g_assert_false(qtest_get_irq(src, IPU1_SYNC_GIC_INPUT));

    /* The captured cadence must not be applied to a different display mode. */
    came_xts7_ipu_configure_nfack_frame(src, 640, 480, 2560);
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, IPU1_NFACK23);
    qtest_clock_step(src, 2 * IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, 0);
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, 0);

    /* Reset with the captured mode active cancels its pending frame timer. */
    came_xts7_ipu_configure_nfack_frame(src, 1024, 600, 4096);
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, IPU1_NFACK23);
    qtest_clock_step(src, IPU1_FRAME_PERIOD_NS / 2);
    qtest_system_reset(src);
    g_assert_cmphex(qtest_readl(src, IPU1_IDMAC_CHA_EN1), ==, 0);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)), ==, 0);
    g_assert_false(qtest_get_irq(src, IPU1_SYNC_GIC_INPUT));
    qtest_clock_step(src, 2 * IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(dst, "/machine/soc/a9mpcore/gic");
    qtest_writel(src, IPU1_INT_CTRL(3), IPU1_NFACK23);
    qtest_writel(src, IPU1_INT_CTRL(1), IPU1_EOF23);
    came_xts7_ipu_configure_nfack_frame(src, 1024, 600, 4096);
    qtest_writel(src, IPU1_IDMAC_CHA_EN1, IPU1_NFACK23);
    qtest_clock_step(src, IPU1_FRAME_PERIOD_NS);
    g_assert_cmphex(qtest_readl(src, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, IPU1_NFACK23);
    qtest_clock_step(src, IPU1_FRAME_PERIOD_NS - 1);
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_IDMAC_CHA_EN1), ==,
                    IPU1_NFACK23);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_CTRL(3)), ==,
                    IPU1_NFACK23);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_CTRL(1)), ==, IPU1_EOF23);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, IPU1_NFACK23);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_STAT(1)) & IPU1_EOF23,
                    ==, IPU1_EOF23);
    g_assert_true(qtest_get_irq(dst, IPU1_SYNC_GIC_INPUT));
    qtest_writel(dst, IPU1_INT_STAT(1), IPU1_EOF23);
    g_assert_true(qtest_get_irq(dst, IPU1_SYNC_GIC_INPUT));
    qtest_writel(dst, IPU1_INT_STAT(3), IPU1_NFACK23);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, 0);
    g_assert_false(qtest_get_irq(dst, IPU1_SYNC_GIC_INPUT));
    qtest_clock_step(dst, 1);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, IPU1_NFACK23);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_STAT(1)) & IPU1_EOF23,
                    ==, IPU1_EOF23);
    g_assert_true(qtest_get_irq(dst, IPU1_SYNC_GIC_INPUT));
    qtest_writel(dst, IPU1_INT_STAT(1), IPU1_EOF23);
    g_assert_true(qtest_get_irq(dst, IPU1_SYNC_GIC_INPUT));
    qtest_writel(dst, IPU1_INT_STAT(3), IPU1_NFACK23);
    g_assert_false(qtest_get_irq(dst, IPU1_SYNC_GIC_INPUT));

    qtest_system_reset(dst);
    g_assert_cmphex(qtest_readl(dst, IPU1_INT_STAT(3)), ==, 0);
    g_assert_false(qtest_get_irq(dst, IPU1_SYNC_GIC_INPUT));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
}

static void test_came_xts7_ipu_channel23_eof_frame_irq(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");

    qtest_irq_intercept_in(qts, "/machine/soc/a9mpcore/gic");
    came_xts7_ipu_configure_nfack_frame(qts, 1024, 600, 4096);
    qtest_writel(qts, IPU1_IDMAC_CHA_EN1, IPU1_NFACK23);

    /* BG_SYNC_EOF is functional interrupt 23 in INT_STAT/CTRL bank 1. */
    g_assert_false(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));
    qtest_clock_step(qts, IPU1_FRAME_PERIOD_NS - 1);
    g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(1)) & IPU1_EOF23,
                    ==, 0);
    qtest_clock_step(qts, 1);
    g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(1)) & IPU1_EOF23,
                    ==, IPU1_EOF23);
    g_assert_false(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));

    qtest_writel(qts, IPU1_INT_CTRL(1), IPU1_EOF23);
    g_assert_true(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));
    qtest_writel(qts, IPU1_INT_STAT(1), IPU1_EOF23);
    g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(1)) & IPU1_EOF23,
                    ==, 0);
    g_assert_false(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));

    /* The shared frame source also retains the independent NFACK cause. */
    g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(3)) & IPU1_NFACK23,
                    ==, IPU1_NFACK23);
    qtest_clock_step(qts, IPU1_FRAME_PERIOD_NS);
    g_assert_true(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));
    qtest_writel(qts, IPU1_INT_STAT(1), IPU1_EOF23);
    g_assert_false(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(1)), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_INT_STAT(3)), ==, 0);
    g_assert_false(qtest_get_irq(qts, IPU1_SYNC_GIC_INPUT));
    qtest_quit(qts);
}

static void test_came_xts7_ipu_cpmem_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-cpmem-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_CPMEM_BASE + 4, 0x12345678);
    qtest_writel(src, IPU1_CPMEM_LAST_WORD, 0x87654321);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_CPMEM_BASE + 4), ==, 0x12345678);
    g_assert_cmphex(qtest_readl(dst, IPU1_CPMEM_LAST_WORD), ==, 0x87654321);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_conf_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_CONF, 0x80400a25);
    g_assert_cmphex(qtest_readl(src, IPU1_CONF), ==,
                    0x80400a25 & IPU1_CONF_MASK);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_CONF), ==,
                    0x80400a25 & IPU1_CONF_MASK);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_disp_gen(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-disp-gen-XXXXXX", &trace_path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace enable=imx6_ipu_reset -trace file=%s",
                      trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DISP_GEN), ==,
                    IPU1_DISP_GEN_RESET);
    qtest_writel(qts, IPU1_DISP_GEN, 0x00600000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DISP_GEN), ==, 0x00600000);

    /* All documented writable fields retain state; DP_PIPE_CLR self-clears. */
    qtest_writel(qts, IPU1_DISP_GEN, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DISP_GEN), ==,
                    IPU1_DISP_GEN_MASK & ~IPU1_DISP_GEN_PIPE_CLR);
    qtest_writel(qts, IPU1_DISP_GEN,
                 0x00600000 | IPU1_DISP_GEN_PIPE_CLR);
    g_assert_cmphex(qtest_readl(qts, IPU1_DISP_GEN), ==,
                    0x00600000);

    qtest_readl(qts, IPU1_DISP_GEN + 4);
    qtest_readl(qts, IPU1_DISP_GEN + 4);
    qtest_writel(qts, IPU1_DISP_GEN + 4, 0x12345678);
    qtest_writel(qts, IPU1_DISP_GEN + 4, 0x87654321);
    g_assert_cmphex(qtest_readl(qts, IPU1_DISP_GEN + 4), ==, 0);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, IPU1_DISP_GEN), ==,
                    IPU1_DISP_GEN_RESET);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_register_write"),
                     >=, 4);
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_unimplemented"),
                     ==, 2);
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_reset"), >=, 2);
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0xc4 value 0x600000"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x2000c8 size 4"));
    g_assert_nonnull(strstr(trace,
                            "change of value in reserved bitfields"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_disp_gen_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-disp-gen-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DISP_GEN, 0x00600000);
    g_assert_cmphex(qtest_readl(src, IPU1_DISP_GEN), ==, 0x00600000);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DISP_GEN), ==, 0x00600000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_mem_rst(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-mem-rst-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace enable=imx6_ipu_reset -trace file=%s",
                      trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_MEM_RST), ==, 0);
    qtest_writel(qts, IPU1_MEM_RST, 0x807fffff);
    g_assert_cmphex(qtest_readl(qts, IPU1_MEM_RST), ==,
                    IPU1_MEM_RST_ENABLE_MASK);

    /* Reserved bits are ignored and START completes synchronously. */
    qtest_writel(qts, IPU1_MEM_RST, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_MEM_RST), ==,
                    IPU1_MEM_RST_ENABLE_MASK);

    qtest_readl(qts, IPU1_MEM_RST + 4);
    qtest_readl(qts, IPU1_MEM_RST + 4);
    qtest_writel(qts, IPU1_MEM_RST + 4, 0x12345678);
    qtest_writel(qts, IPU1_MEM_RST + 4, 0x87654321);
    g_assert_cmphex(qtest_readl(qts, IPU1_MEM_RST + 4), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_MEM_RST), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_register_write"),
                     >=, 5);
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_unimplemented"),
                     ==, 2);
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0xdc value 0x7fffff"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x2000e0 size 4"));
    g_assert_nonnull(strstr(trace,
                            "change of value in reserved bitfields"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_mem_rst_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-mem-rst-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_MEM_RST, 0x807fffff);
    g_assert_cmphex(qtest_readl(src, IPU1_MEM_RST), ==,
                    IPU1_MEM_RST_ENABLE_MASK);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_MEM_RST), ==,
                    IPU1_MEM_RST_ENABLE_MASK);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_dc_map(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-dc-map-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented -trace file=%s",
                      trace_path);

    /* DC_MAP_CONF_0: six 5-bit pointers, with bits 31 and 15 reserved. */
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_PTR), ==, 0);
    qtest_writel(qts, IPU1_DC_MAP_PTR, 0x14830820);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_PTR), ==, 0x14830820);
    qtest_writel(qts, IPU1_DC_MAP_PTR, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_PTR), ==,
                    IPU1_DC_MAP_PTR_MASK);

    /* The last pointer word is register 14 at IPU-relative offset 0x258140. */
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_PTR + 14 * 4), ==, 0);
    qtest_writel(qts, IPU1_DC_MAP_PTR + 14 * 4, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_PTR + 14 * 4), ==,
                    IPU1_DC_MAP_PTR_MASK);

    /* DC_MAP_CONF_15: two offset/mask pairs with reserved bits filtered. */
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA), ==, 0);
    qtest_writel(qts, IPU1_DC_MAP_DATA, 0x0fff07ff);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA), ==, 0x0fff07ff);
    qtest_writel(qts, IPU1_DC_MAP_DATA, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA), ==,
                    IPU1_DC_MAP_DATA_MASK);

    /* DC_MAP_CONF_26 is the final modeled word at IPU-relative 0x258170. */
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA + 11 * 4), ==, 0);
    qtest_writel(qts, IPU1_DC_MAP_DATA + 11 * 4, 0x00000007);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA + 11 * 4), ==, 7);
    qtest_writel(qts, IPU1_DC_MAP_DATA + 11 * 4, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA + 11 * 4), ==,
                    IPU1_DC_MAP_DATA_MASK);

    /* Other UGDE words remain visible on the unimplemented fallback. */
    qtest_readl(qts, IPU1_BASE + 0x00258178);
    qtest_readl(qts, IPU1_BASE + 0x00258178);
    qtest_writel(qts, IPU1_BASE + 0x00258178, 0x12345678);
    qtest_writel(qts, IPU1_BASE + 0x00258178, 0x87654321);
    g_assert_cmphex(qtest_readl(qts, IPU1_BASE + 0x00258178), ==, 0);
    qtest_readl(qts, IPU1_BASE + 0x00258188);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_PTR), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_PTR + 14 * 4), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_MAP_DATA + 11 * 4), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_register_write"),
                     >=, 8);
    g_assert_cmpuint(count_trace_events(trace, "imx6_ipu_unimplemented"),
                     ==, 3);
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x258108 value "
                            "0x14830820"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x258144 value "
                            "0xfff07ff"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x258178 size 4"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x258188 size 4"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_dc_map_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-dc-map-migration-XXXXXX", &path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DC_MAP_PTR, 0x14830820);
    qtest_writel(src, IPU1_DC_MAP_PTR + 7 * 4, 0x12345678);
    qtest_writel(src, IPU1_DC_MAP_DATA, 0x0fff07ff);
    qtest_writel(src, IPU1_DC_MAP_DATA + 6 * 4, 0x1abc1234);
    qtest_writel(src, IPU1_DC_MAP_DATA + 11 * 4, 7);
    qtest_writel(src, IPU1_DC_UGDE0_0, 7);
    qtest_writel(src, IPU1_DC_UGDE1_0, 0x14830820);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_MAP_PTR), ==, 0x14830820);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_MAP_PTR + 7 * 4), ==,
                    0x12345678 & IPU1_DC_MAP_PTR_MASK);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_MAP_DATA), ==, 0x0fff07ff);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_MAP_DATA + 6 * 4), ==,
                    0x1abc1234 & IPU1_DC_MAP_DATA_MASK);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_MAP_DATA + 11 * 4), ==, 7);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_UGDE0_0), ==, 7);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_UGDE1_0), ==,
                    0x14830820 & IPU1_DC_UGDE_RW_MASK);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_dc_disp_conf2_0(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-dc-disp-conf2-0-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DC_DISP_CONF2_0), ==, 0);
    qtest_writel(qts, IPU1_DC_DISP_CONF2_0, 0x00000400);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_DISP_CONF2_0), ==, 0x00000400);
    qtest_writel(qts, IPU1_DC_DISP_CONF2_0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_DISP_CONF2_0), ==,
                    IPU1_DC_DISP_CONF2_0_RW_MASK);
    qtest_readl(qts, IPU1_DC_DISP_CONF2_0 + 4);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_DISP_CONF2_0), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x2580e8 value "
                            "0x400"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x2580e8 value "
                            "0x1fffffff"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x2580ec size 4"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_dc_disp_conf2_0_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-dc-disp-conf2-0-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DC_DISP_CONF2_0, 0x00000400);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_DISP_CONF2_0), ==, 0x00000400);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_dc_disp_conf1(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-dc-disp-conf1-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    for (unsigned int i = 0; i < IPU1_DC_DISP_CONF1_COUNT; i++) {
        hwaddr addr = IPU1_DC_DISP_CONF1_0 + i * sizeof(uint32_t);

        g_assert_cmphex(qtest_readl(qts, addr), ==,
                        IPU1_DC_DISP_CONF1_RESET);
        qtest_writel(qts, addr, UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, addr), ==,
                        IPU1_DC_DISP_CONF1_RW_MASK);
    }
    qtest_readl(qts, IPU1_DC_DISP_CONF1_0 + 0x14);

    qtest_system_reset(qts);
    for (unsigned int i = 0; i < IPU1_DC_DISP_CONF1_COUNT; i++) {
        g_assert_cmphex(qtest_readl(qts, IPU1_DC_DISP_CONF1_0 +
                                    i * sizeof(uint32_t)), ==,
                        IPU1_DC_DISP_CONF1_RESET);
    }
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x2580d8 value "
                            "0xff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x2580e4 value "
                            "0xff"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x2580ec size 4"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_dc_disp_conf1_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-dc-disp-conf1-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DC_DISP_CONF1_0 + 3 * sizeof(uint32_t), 0x000000ff);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DC_DISP_CONF1_0 +
                                3 * sizeof(uint32_t)), ==, 0x000000ff);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_dc_ugde(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-dc-ugde-XXXXXX", &trace_path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented -trace file=%s",
                      trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DC_UGDE0_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_UGDE1_0), ==, 0);
    qtest_writel(qts, IPU1_DC_UGDE0_0, 7);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_UGDE0_0), ==, 7);

    /* Exercise each documented writable field and all reserved bits. */
    qtest_writel(qts, IPU1_DC_UGDE0_0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_UGDE0_0), ==,
                    IPU1_DC_UGDE_RW_MASK);
    qtest_writel(qts, IPU1_DC_UGDE1_0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_UGDE1_0), ==,
                    IPU1_DC_UGDE_RW_MASK);

    /* UGDE register words 1-3 stay on the unimplemented fallback. */
    qtest_readl(qts, IPU1_BASE + 0x00258178);
    qtest_readl(qts, IPU1_BASE + 0x00258188);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_UGDE0_0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DC_UGDE1_0), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x258174 value 0x7"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x258184 value "
                            "0x1effff7f"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x258174 value "
                            "0x1effff7f"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x258178 size 4"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x258188 size 4"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_clockgen(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-clockgen-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M "
                      "-d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented -trace file=%s",
                      trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN1), ==, 0);
    qtest_writel(qts, IPU1_DI0_BS_CLKGEN0, 0x10);
    qtest_writel(qts, IPU1_DI0_BS_CLKGEN1, 0x10000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN0), ==, 0x10);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN1), ==, 0x10000);

    qtest_writel(qts, IPU1_DI0_BS_CLKGEN0, UINT32_MAX);
    qtest_writel(qts, IPU1_DI0_BS_CLKGEN1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN0), ==,
                    IPU1_DI0_BS_CLKGEN0_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN1), ==,
                    IPU1_DI0_BS_CLKGEN1_MASK);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_GENERAL), ==,
                    IPU1_DI0_GENERAL_RESET);
    qtest_writel(qts, IPU1_DI0_GENERAL, 0x00300000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_GENERAL), ==, 0x00300000);
    qtest_writel(qts, IPU1_DI0_GENERAL, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_GENERAL), ==,
                    IPU1_DI0_GENERAL_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_BS_CLKGEN1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_GENERAL), ==,
                    IPU1_DI0_GENERAL_RESET);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240004 value 0x10"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240008 value "
                            "0x10000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240004 value "
                            "0x1ff0fff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240008 value "
                            "0x1ff01ff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240000 value "
                            "0x300000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240000 value "
                            "0xfffeffff"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_general_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-general-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_GENERAL, 0x00300000);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_GENERAL), ==, 0x00300000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_pol(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-pol-XXXXXX", &trace_path,
                         NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_POL), ==, 0);
    qtest_writel(qts, IPU1_DI0_POL, 0x10);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_POL), ==, 0x10);
    qtest_writel(qts, IPU1_DI0_POL, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_POL), ==, IPU1_DI0_POL_MASK);
    qtest_readl(qts, IPU1_BASE + 0x00240168);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_POL), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240164 value 0x10"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240164 value "
                            "0x7ffffff"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x240168 size 4"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_pol_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-pol-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_POL, 0x10);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_POL), ==, 0x10);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_sync_as_gen(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-as-gen-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SYNC_AS_GEN), ==, 0);
    qtest_writel(qts, IPU1_DI0_SYNC_AS_GEN, 0x00004002);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SYNC_AS_GEN), ==, 0x00004002);
    qtest_writel(qts, IPU1_DI0_SYNC_AS_GEN, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SYNC_AS_GEN), ==,
                    IPU1_DI0_SYNC_AS_GEN_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SYNC_AS_GEN), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240054 value "
                            "0x4002"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240054 value "
                            "0x1000efff"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_sync_as_gen_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-as-gen-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_SYNC_AS_GEN, 0x00004002);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_SYNC_AS_GEN), ==, 0x00004002);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_dw_gen0(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-dw-gen0-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);
    qtest_writel(qts, IPU1_DI0_DW_GEN0, 0x00000300);
    qtest_writel(qts, IPU1_DI0_DW_GEN1, 0x12345678);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN0), ==, 0x00000300);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0x12345678);
    qtest_writel(qts, IPU1_DI0_DW_GEN0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN0), ==, UINT32_MAX);
    qtest_writel(qts, IPU1_DI0_DW_GEN1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, UINT32_MAX);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240058 value "
                            "0x300"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240058 value "
                            "0xffffffff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x24005c value "
                            "0x12345678"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x24005c value "
                            "0xffffffff"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_dw_gen0_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-dw-gen0-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_DW_GEN0, 0x00000300);
    qtest_writel(src, IPU1_DI0_DW_GEN1, 0x00001234);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_DW_GEN0), ==, 0x00000300);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_DW_GEN1), ==, 0x00001234);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_sync_wave1(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-wave1-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_1), ==, 0);
    qtest_writel(qts, IPU1_DI0_SW_GEN0_1, 0x2bb90000);
    qtest_writel(qts, IPU1_DI0_SW_GEN1_1, 0x10000000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_1), ==,
                    0x2bb90000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_1), ==,
                    0x10000000);

    qtest_writel(qts, IPU1_DI0_SW_GEN0_1, UINT32_MAX);
    qtest_writel(qts, IPU1_DI0_SW_GEN1_1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_1), ==,
                    IPU1_DI0_SW_GEN_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_1), ==,
                    IPU1_DI0_SW_GEN_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_1), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_1), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x24000c value "
                            "0x2bb90000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240030 value "
                            "0x10000000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x24000c value "
                            "0x7fff7fff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240030 value "
                            "0x7fff7fff"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_sync_wave1_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-wave1-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_SW_GEN0_1, 0x2bb90000);
    qtest_writel(src, IPU1_DI0_SW_GEN1_1, 0x10000000);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_SW_GEN0_1), ==,
                    0x2bb90000);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_SW_GEN1_1), ==,
                    0x10000000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_sync_wave2(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-wave2-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_2), ==, 0);
    qtest_writel(qts, IPU1_DI0_SW_GEN0_2, 0x2bb90001);
    qtest_writel(qts, IPU1_DI0_SW_GEN1_2, 0x31601000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_2), ==, 0x2bb90001);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_2), ==, 0x31601000);

    qtest_writel(qts, IPU1_DI0_SW_GEN0_2, UINT32_MAX);
    qtest_writel(qts, IPU1_DI0_SW_GEN1_2, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_2), ==,
                    IPU1_DI0_SW_GEN_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_2), ==,
                    IPU1_DI0_SW_GEN_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN0_2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SW_GEN1_2), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240010 value "
                            "0x2bb90001"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240034 value "
                            "0x31601000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240010 value "
                            "0x7fff7fff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240034 value "
                            "0x7fff7fff"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_sync_wave2_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-wave2-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_SW_GEN0_2, 0x2bb90001);
    qtest_writel(src, IPU1_DI0_SW_GEN1_2, 0x31601000);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_SW_GEN0_2), ==, 0x2bb90001);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_SW_GEN1_2), ==, 0x31601000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_sync_wave3_9(void)
{
    static const uint32_t gen0_values[IPU1_DI0_SW_GEN3_9_COUNT] = {
        0x18fa0000, 0x00030463, 0x000108a1, 0, 0, 0, 0,
    };
    static const uint32_t gen1_values[IPU1_DI0_SW_GEN3_9_COUNT] = {
        0x30a02000, 0x08000000, 0x0a000000, 0, 0, 0, 0,
    };
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-wave3-9-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    for (unsigned int i = 0; i < IPU1_DI0_SW_GEN3_9_COUNT; i++) {
        hwaddr gen0 = IPU1_DI0_SW_GEN0_3 + i * sizeof(uint32_t);
        hwaddr gen1 = IPU1_DI0_SW_GEN1_3 + i * sizeof(uint32_t);

        g_assert_cmphex(qtest_readl(qts, gen0), ==, 0);
        g_assert_cmphex(qtest_readl(qts, gen1), ==, 0);
        qtest_writel(qts, gen0, gen0_values[i]);
        qtest_writel(qts, gen1, gen1_values[i]);
        g_assert_cmphex(qtest_readl(qts, gen0), ==, gen0_values[i]);
        g_assert_cmphex(qtest_readl(qts, gen1), ==, gen1_values[i]);
    }
    for (unsigned int i = 0; i < IPU1_DI0_SW_GEN3_9_COUNT; i++) {
        hwaddr gen0 = IPU1_DI0_SW_GEN0_3 + i * sizeof(uint32_t);
        hwaddr gen1 = IPU1_DI0_SW_GEN1_3 + i * sizeof(uint32_t);

        qtest_writel(qts, gen0, UINT32_MAX);
        qtest_writel(qts, gen1, UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, gen0), ==,
                        IPU1_DI0_SW_GEN_RW_MASK);
        g_assert_cmphex(qtest_readl(qts, gen1), ==,
                        IPU1_DI0_SW_GEN_RW_MASK);
    }
    qtest_system_reset(qts);
    for (unsigned int i = 0; i < IPU1_DI0_SW_GEN3_9_COUNT; i++) {
        g_assert_cmphex(qtest_readl(qts,
                                    IPU1_DI0_SW_GEN0_3 + i * sizeof(uint32_t)),
                        ==, 0);
        g_assert_cmphex(qtest_readl(qts,
                                    IPU1_DI0_SW_GEN1_3 + i * sizeof(uint32_t)),
                        ==, 0);
    }
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    for (unsigned int i = 0; i < IPU1_DI0_SW_GEN3_9_COUNT; i++) {
        gchar *expected;

        expected = g_strdup_printf("IPU register write offset 0x%x value 0x%x",
                                   0x240014 + i * 4, gen0_values[i]);
        g_assert_nonnull(strstr(trace, expected));
        g_free(expected);
        expected = g_strdup_printf("IPU register write offset 0x%x value 0x%x",
                                   0x240038 + i * 4, gen1_values[i]);
        g_assert_nonnull(strstr(trace, expected));
        g_free(expected);
    }
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_sync_wave3_9_migration(void)
{
    static const uint32_t gen0_values[IPU1_DI0_SW_GEN3_9_COUNT] = {
        0x18fa0000, 0x00030463, 0x000108a1, 0x00010001, 0x00020002,
        0x00030003, 0x00040004,
    };
    static const uint32_t gen1_values[IPU1_DI0_SW_GEN3_9_COUNT] = {
        0x30a02000, 0x08000000, 0x0a000000, 0x00050005, 0x00060006,
        0x00070007, 0x00080008,
    };
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-sync-wave3-9-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");

    for (unsigned int i = 0; i < IPU1_DI0_SW_GEN3_9_COUNT; i++) {
        qtest_writel(src, IPU1_DI0_SW_GEN0_3 + i * sizeof(uint32_t),
                     gen0_values[i]);
        qtest_writel(src, IPU1_DI0_SW_GEN1_3 + i * sizeof(uint32_t),
                     gen1_values[i]);
    }
    pcf8563_migrate(src, dst, uri);
    for (unsigned int i = 0; i < IPU1_DI0_SW_GEN3_9_COUNT; i++) {
        g_assert_cmphex(qtest_readl(dst,
                                    IPU1_DI0_SW_GEN0_3 + i * sizeof(uint32_t)),
                        ==, gen0_values[i] & IPU1_DI0_SW_GEN_RW_MASK);
        g_assert_cmphex(qtest_readl(dst,
                                    IPU1_DI0_SW_GEN1_3 + i * sizeof(uint32_t)),
                        ==, gen1_values[i] & IPU1_DI0_SW_GEN_RW_MASK);
    }
    qtest_system_reset(dst);
    for (unsigned int i = 0; i < IPU1_DI0_SW_GEN3_9_COUNT; i++) {
        g_assert_cmphex(qtest_readl(dst,
                                    IPU1_DI0_SW_GEN0_3 + i * sizeof(uint32_t)),
                        ==, 0);
        g_assert_cmphex(qtest_readl(dst,
                                    IPU1_DI0_SW_GEN1_3 + i * sizeof(uint32_t)),
                        ==, 0);
    }
    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_dw_set3_0(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-dw-set3-0-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_SET3_0), ==, 0);
    qtest_writel(qts, IPU1_DI0_DW_SET3_0, 0x00020000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_SET3_0), ==, 0x00020000);
    qtest_writel(qts, IPU1_DI0_DW_SET3_0, 0x01ff01ff);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_SET3_0), ==, 0x01ff01ff);
    qtest_writel(qts, IPU1_DI0_DW_SET3_0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_SET3_0), ==,
                    IPU1_DI0_DW_SET3_0_RW_MASK);
    qtest_readl(qts, IPU1_BASE + 0x0024011c);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_SET3_0), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240118 value "
                            "0x20000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240118 value "
                            "0x1ff01ff"));
    g_assert_nonnull(strstr(trace,
                            "unimplemented read at offset 0x24011c size 4"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_dw_set3_0_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-dw-set3-0-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_DW_SET3_0, 0x00020000);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_DW_SET3_0), ==, 0x00020000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_stp_rep1(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-stp-rep1-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP1), ==, 0);
    qtest_writel(qts, IPU1_DI0_STP_REP1, 0x00000abc);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP1), ==, 0x00000abc);
    qtest_writel(qts, IPU1_DI0_STP_REP1, 0x0def0000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP1), ==, 0x0def0000);
    qtest_writel(qts, IPU1_DI0_STP_REP1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP1), ==,
                    IPU1_DI0_STP_REP1_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP1), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240148 value "
                            "0xabc"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240148 value "
                            "0xdef0000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240148 value "
                            "0xfff0fff"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_stp_rep1_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-stp-rep1-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_STP_REP1, 0x0abc0def);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_STP_REP1), ==, 0x0abc0def);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_stp_rep23(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-stp-rep23-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);

    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP3), ==, 0);
    qtest_writel(qts, IPU1_DI0_STP_REP2, 0x02580000);
    qtest_writel(qts, IPU1_DI0_STP_REP3, 0x00000400);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP2), ==, 0x02580000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP3), ==, 0x00000400);

    qtest_writel(qts, IPU1_DI0_STP_REP2, 0x00000abc);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP2), ==, 0x00000abc);
    qtest_writel(qts, IPU1_DI0_STP_REP2, 0x0def0000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP2), ==, 0x0def0000);
    qtest_writel(qts, IPU1_DI0_STP_REP3, 0x00000abc);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP3), ==, 0x00000abc);
    qtest_writel(qts, IPU1_DI0_STP_REP3, 0x0def0000);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP3), ==, 0x0def0000);

    qtest_writel(qts, IPU1_DI0_STP_REP2, UINT32_MAX);
    qtest_writel(qts, IPU1_DI0_STP_REP3, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP2), ==,
                    IPU1_DI0_STP_REP_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP3), ==,
                    IPU1_DI0_STP_REP_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_DW_GEN1), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP3), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x24014c value "
                            "0x2580000"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240150 value "
                            "0x400"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x24014c value "
                            "0xfff0fff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240150 value "
                            "0xfff0fff"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_stp_rep23_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-stp-rep23-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_STP_REP2, 0x02580000);
    qtest_writel(src, IPU1_DI0_STP_REP3, 0x00000400);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_STP_REP2), ==, 0x02580000);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_STP_REP3), ==, 0x00000400);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_stp_rep49(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-stp-rep49-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP4), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP9), ==, 0);
    qtest_writel(qts, IPU1_DI0_STP_REP4, 0x01230456);
    qtest_writel(qts, IPU1_DI0_STP_REP9, 0x00000abc);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP4), ==, 0x01230456);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP9), ==, 0x00000abc);
    qtest_writel(qts, IPU1_DI0_STP_REP4, UINT32_MAX);
    qtest_writel(qts, IPU1_DI0_STP_REP9, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP4), ==,
                    IPU1_DI0_STP_REP_RW_MASK);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP9), ==,
                    IPU1_DI0_STP_REP9_RW_MASK);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP4), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_STP_REP9), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240154 value "
                            "0x1230456"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240158 value "
                            "0xabc"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240154 value "
                            "0xfff0fff"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240158 value "
                            "0xfff"));
    g_assert_null(strstr(trace, "unimplemented read at offset 0x240154"));
    g_assert_null(strstr(trace, "unimplemented read at offset 0x240158"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_stp_rep49_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-stp-rep49-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_STP_REP4, 0x01230456);
    qtest_writel(src, IPU1_DI0_STP_REP9, 0x00000abc);
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_STP_REP4), ==, 0x01230456);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_STP_REP9), ==, 0x00000abc);
    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_scr_conf(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-ipu-di0-scr-conf-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_ipu_register_write "
                      "-trace enable=imx6_ipu_unimplemented "
                      "-trace file=%s", trace_path);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SCR_CONF), ==, 0);
    qtest_writel(qts, IPU1_DI0_SCR_CONF, 0x31f);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SCR_CONF), ==, 0x31f);
    qtest_writel(qts, IPU1_DI0_SCR_CONF, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SCR_CONF), ==,
                    IPU1_DI0_SCR_CONF_RW_MASK);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IPU1_DI0_SCR_CONF), ==, 0);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240170 value "
                            "0x31f"));
    g_assert_nonnull(strstr(trace,
                            "IPU register write offset 0x240170 value "
                            "0xfff"));
    g_assert_null(strstr(trace, "unimplemented read at offset 0x240170"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_ipu_di0_scr_conf_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-scr-conf-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_SCR_CONF, 0x31f);
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_SCR_CONF), ==, 0x31f);
    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_ipu_di0_clockgen_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-ipu-di0-clockgen-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IPU1_DI0_BS_CLKGEN0, 0x10);
    qtest_writel(src, IPU1_DI0_BS_CLKGEN1, 0x10000);

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_BS_CLKGEN0), ==, 0x10);
    g_assert_cmphex(qtest_readl(dst, IPU1_DI0_BS_CLKGEN1), ==, 0x10000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_display_clock(void)
{
    QTestState *qts = qtest_initf("-machine came-xts7 -m 16M");
    uint32_t value;

    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 0);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PFD_528), ==, 0x1018101b);

    came_xts7_set_di0_route(qts);
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);

    /* The alternate LDB divider is 2/7 rather than 1/7. */
    value = qtest_readl(qts, CCM_CSCMR2);
    qtest_writel(qts, CCM_CSCMR2, value & ~BIT(10));
    came_xts7_assert_di0_period(qts, 100571428);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);
    qtest_writel(qts, CCM_CSCMR2, value | BIT(10));
    came_xts7_assert_di0_period(qts, 50285714);

    /* LDB DI0 can also select PFD2; reset fraction 24 gives 396 MHz. */
    value = qtest_readl(qts, CCM_CS2CDR);
    qtest_writel(qts, CCM_CS2CDR, (value & ~(7U << 9)) | (2U << 9));
    came_xts7_assert_di0_period(qts, 56571428);
    came_xts7_assert_ldb_di0_serial_period(qts, 396000000);
    qtest_writel(qts, CCM_CS2CDR, (value & ~(7U << 9)) | (4U << 9));
    came_xts7_assert_di0_period(qts, 68571428);
    came_xts7_assert_ldb_di0_serial_period(qts, 480000000);
    qtest_writel(qts, CCM_CS2CDR, (value & ~(7U << 9)) | (1U << 9));

    /* The LDB source remains clocked when IPU DI0 selects another source. */
    value = qtest_readl(qts, CCM_CHSCCDR);
    qtest_writel(qts, CCM_CHSCCDR, value & ~7U);
    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);
    qtest_writel(qts, CCM_CHSCCDR, value);
    came_xts7_assert_di0_period(qts, 50285714);

    /* PLL2's DIV_SELECT and PFD0 fractional divider feed the output. */
    value = qtest_readl(qts, ANATOP_PLL2_CTRL_ADDR);
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR, value & ~BIT(0));
    came_xts7_assert_di0_period(qts, 45714285);
    came_xts7_assert_ldb_di0_serial_period(qts, 320000000);
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR, value);
    came_xts7_assert_di0_period(qts, 50285714);

    value = qtest_readl(qts, ANATOP_PFD_528);
    qtest_writel(qts, ANATOP_PFD_528,
                 (value & ~0x3fU) | 28U);
    came_xts7_assert_di0_period(qts, 48489795);
    came_xts7_assert_ldb_di0_serial_period(qts, 339428571);
    qtest_writel(qts, ANATOP_PFD_528, value | BIT(7));
    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 0);
    qtest_writel(qts, ANATOP_PFD_528, value);
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);

    /* The ANATOP aliases reach the same CCM-backed PFD register. */
    g_assert_cmphex(qtest_readl(qts, ANATOP_PFD_528_SET), ==, value);
    qtest_writel(qts, ANATOP_PFD_528_SET, BIT(7));
    g_assert_cmphex(qtest_readl(qts, ANATOP_PFD_528) & BIT(7), ==, BIT(7));
    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 0);
    qtest_writel(qts, ANATOP_PFD_528_CLR, BIT(7));
    g_assert_cmphex(qtest_readl(qts, ANATOP_PFD_528) & BIT(7), ==, 0);
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);
    qtest_writel(qts, ANATOP_PFD_528_TOG, BIT(7));
    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 0);
    qtest_writel(qts, ANATOP_PFD_528_TOG, BIT(7));
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);

    /* The IPU gate stops pixels; the LDB gate only stops the serial branch. */
    value = qtest_readl(qts, CCM_CCGR3);
    qtest_writel(qts, CCM_CCGR3, value & ~(3U << 2));
    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);
    qtest_writel(qts, CCM_CCGR3, value & ~(3U << 12));
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 0);
    qtest_writel(qts, CCM_CCGR3, value);
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);

    /* Run-mode gates are active; the reserved 10 encoding is treated off. */
    value = qtest_readl(qts, CCM_CCGR3);
    qtest_writel(qts, CCM_CCGR3,
                 (value & ~((3U << 2) | (3U << 12))) |
                 (1U << 2) | (1U << 12));
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);
    qtest_writel(qts, CCM_CCGR3,
                 (value & ~((3U << 2) | (3U << 12))) |
                 (2U << 2) | (3U << 12));
    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 352000000);
    qtest_writel(qts, CCM_CCGR3,
                 (value & ~((3U << 2) | (3U << 12))) |
                 (3U << 2) | (2U << 12));
    came_xts7_assert_di0_period(qts, 50285714);
    came_xts7_assert_ldb_di0_serial_period(qts, 0);

    /* System reset returns PLL2_CTRL and its CCM-derived rate together. */
    value = qtest_readl(qts, ANATOP_PLL2_CTRL_ADDR);
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR, value & ~BIT(0));
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL2_CTRL_ADDR), ==,
                    ANATOP_PLL_LOCK);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, ANATOP_PLL2_CTRL_ADDR), ==,
                    ANATOP_PLL_LOCK | ANATOP_PLL2_DIV_SELECT);
    came_xts7_assert_di0_period(qts, 0);
    came_xts7_assert_ldb_di0_serial_period(qts, 0);

    qtest_quit(qts);
}

static void test_came_xts7_display_clock_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-display-clock-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    came_xts7_set_di0_route(src);
    qtest_writel(src, ANATOP_PLL2_CTRL_ADDR,
                 qtest_readl(src, ANATOP_PLL2_CTRL_ADDR) & ~BIT(0));
    came_xts7_assert_di0_period(src, 45714285);
    came_xts7_assert_ldb_di0_serial_period(src, 320000000);
    g_assert_cmphex(qtest_readl(src, ANATOP_PLL2_CTRL_ADDR), ==,
                    ANATOP_PLL_LOCK);

    pcf8563_migrate(src, dst, uri);
    came_xts7_assert_di0_period(dst, 45714285);
    came_xts7_assert_ldb_di0_serial_period(dst, 320000000);
    g_assert_cmphex(qtest_readl(dst, ANATOP_PLL2_CTRL_ADDR), ==,
                    ANATOP_PLL_LOCK);
    g_assert_cmphex(qtest_readl(dst, ANATOP_PFD_528), ==, 0x1018101b);

    qtest_writel(dst, CCM_CSCMR2,
                 qtest_readl(dst, CCM_CSCMR2) & ~BIT(10));
    came_xts7_assert_di0_period(dst, 91428571);
    came_xts7_assert_ldb_di0_serial_period(dst, 320000000);
    qtest_writel(dst, ANATOP_PLL2_CTRL_ADDR,
                 qtest_readl(dst, ANATOP_PLL2_CTRL_ADDR) | BIT(0));
    came_xts7_assert_di0_period(dst, 100571428);
    came_xts7_assert_ldb_di0_serial_period(dst, 352000000);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_iomuxc_gpr(void)
{
    static const hwaddr aud4_mux[] = {
        IOMUXC_AUD4_MUX0, IOMUXC_AUD4_MUX1,
        IOMUXC_AUD4_MUX2, IOMUXC_AUD4_MUX3,
    };
    static const hwaddr aud4_pad[] = {
        IOMUXC_AUD4_PAD0, IOMUXC_AUD4_PAD1,
        IOMUXC_AUD4_PAD2, IOMUXC_AUD4_PAD3,
    };
    static const hwaddr aud4_select[] = {
        IOMUXC_AUD4_SELECT_DA, IOMUXC_AUD4_SELECT_DB,
        IOMUXC_AUD4_SELECT_TXCLK, IOMUXC_AUD4_SELECT_TXFS,
    };
    static const uint32_t aud4_pad_values[] = {
        0x000130b0, 0x000110b0, 0x000130b0, 0x000130b0,
    };
    static const hwaddr i2c3_mux[] = {
        IOMUXC_I2C3_MUX_GPIO05, IOMUXC_I2C3_MUX_EIM18,
        IOMUXC_I2C3_MUX_GPIO00,
    };
    static const hwaddr i2c3_pad[] = {
        IOMUXC_I2C3_PAD_GPIO05, IOMUXC_I2C3_PAD_EIM18,
        IOMUXC_I2C3_PAD_GPIO00,
    };
    static const hwaddr i2c3_select[] = {
        IOMUXC_I2C3_SELECT_SCL, IOMUXC_I2C3_SELECT_SDA,
    };
    static const uint32_t i2c3_mux_values[] = { 0x16, 0x16, 0x00 };
    static const uint32_t i2c3_pad_values[] = {
        0x0001b8b1, 0x0001b8b1, 0x00013090,
    };
    static const uint32_t i2c3_select_values[] = { 0x02, 0x00 };
    static const hwaddr i2c2_mux[] = {
        IOMUXC_I2C2_MUX_KEYCOL3, IOMUXC_I2C2_MUX_KEYROW3,
    };
    static const hwaddr i2c2_pad[] = {
        IOMUXC_I2C2_PAD_KEYCOL3, IOMUXC_I2C2_PAD_KEYROW3,
    };
    static const hwaddr i2c2_select[] = {
        IOMUXC_I2C2_SELECT_SCL, IOMUXC_I2C2_SELECT_SDA,
    };
    static const uint32_t i2c2_mux_values[] = { 0x14, 0x14 };
    static const uint32_t i2c2_pad_values[] = { 0x0001b8b1, 0x0001b8b1 };
    static const uint32_t i2c2_select_values[] = { 1, 1 };
    static const hwaddr i2c1_mux[] = {
        IOMUXC_I2C1_MUX_EIM_D21, IOMUXC_I2C1_MUX_EIM_D28,
    };
    static const hwaddr i2c1_pad[] = {
        IOMUXC_I2C1_PAD_EIM_D21, IOMUXC_I2C1_PAD_EIM_D28,
    };
    static const hwaddr i2c1_select[] = {
        IOMUXC_I2C1_SELECT_SCL, IOMUXC_I2C1_SELECT_SDA,
    };
    static const uint32_t i2c1_mux_values[] = { 0x16, 0x11 };
    static const uint32_t i2c1_pad_values[] = { 0x0001b8b1, 0x0001b8b1 };
    static const uint32_t i2c1_select_values[] = { 1, 1 };
    static const hwaddr usdhc2_mux[] = {
        IOMUXC_USDHC2_MUX_CMD, IOMUXC_USDHC2_MUX_CLK,
        IOMUXC_USDHC2_MUX_DAT0, IOMUXC_USDHC2_MUX_DAT1,
        IOMUXC_USDHC2_MUX_DAT2, IOMUXC_USDHC2_MUX_DAT3,
    };
    static const hwaddr usdhc2_pad[] = {
        IOMUXC_USDHC2_PAD_CMD, IOMUXC_USDHC2_PAD_CLK,
        IOMUXC_USDHC2_PAD_DAT0, IOMUXC_USDHC2_PAD_DAT1,
        IOMUXC_USDHC2_PAD_DAT2, IOMUXC_USDHC2_PAD_DAT3,
    };
    static const uint32_t usdhc2_pad_values[] = {
        0x00017050, 0x00010050, 0x00017050,
        0x00017050, 0x00017050, 0x00017050,
    };
    static const hwaddr usdhc3_mux[] = {
        IOMUXC_USDHC3_MUX_CMD, IOMUXC_USDHC3_MUX_CLK,
        IOMUXC_USDHC3_MUX_DAT0, IOMUXC_USDHC3_MUX_DAT1,
        IOMUXC_USDHC3_MUX_DAT2, IOMUXC_USDHC3_MUX_DAT3,
        IOMUXC_USDHC3_MUX_DAT4, IOMUXC_USDHC3_MUX_DAT5,
        IOMUXC_USDHC3_MUX_DAT6, IOMUXC_USDHC3_MUX_DAT7,
    };
    static const hwaddr usdhc3_pad[] = {
        IOMUXC_USDHC3_PAD_CMD, IOMUXC_USDHC3_PAD_CLK,
        IOMUXC_USDHC3_PAD_DAT0, IOMUXC_USDHC3_PAD_DAT1,
        IOMUXC_USDHC3_PAD_DAT2, IOMUXC_USDHC3_PAD_DAT3,
        IOMUXC_USDHC3_PAD_DAT4, IOMUXC_USDHC3_PAD_DAT5,
        IOMUXC_USDHC3_PAD_DAT6, IOMUXC_USDHC3_PAD_DAT7,
    };
    static const uint32_t usdhc3_pad_values[] = {
        0x00017059, 0x00010059, 0x00017059, 0x00017059, 0x00017059,
        0x00017059, 0x00017059, 0x00017059, 0x00017059, 0x00017059,
    };
    static const hwaddr usdhc1_mux[] = {
        IOMUXC_USDHC1_MUX_CMD, IOMUXC_USDHC1_MUX_CLK,
        IOMUXC_USDHC1_MUX_DAT0, IOMUXC_USDHC1_MUX_DAT1,
        IOMUXC_USDHC1_MUX_DAT2, IOMUXC_USDHC1_MUX_DAT3,
    };
    static const hwaddr usdhc1_pad[] = {
        IOMUXC_USDHC1_PAD_CMD, IOMUXC_USDHC1_PAD_CLK,
        IOMUXC_USDHC1_PAD_DAT0, IOMUXC_USDHC1_PAD_DAT1,
        IOMUXC_USDHC1_PAD_DAT2, IOMUXC_USDHC1_PAD_DAT3,
    };
    static const uint32_t usdhc1_pad_values[] = {
        0x00017070, 0x00010070, 0x00017070,
        0x00017070, 0x00017070, 0x00017070,
    };
    static const hwaddr enet_mux[] = {
        IOMUXC_ENET_MUX_CRS_DV, IOMUXC_ENET_MUX_GPIO16,
        IOMUXC_ENET_MUX_TX_EN, IOMUXC_ENET_MUX_RXD1,
        IOMUXC_ENET_MUX_RXD0, IOMUXC_ENET_MUX_TXD1,
        IOMUXC_ENET_MUX_TXD0, IOMUXC_ENET_MUX_MDC,
        IOMUXC_ENET_MUX_MDIO, IOMUXC_ENET_MUX_REF_CLK,
        IOMUXC_ENET_MUX_GPIO17,
    };
    static const hwaddr enet_pad[] = {
        IOMUXC_ENET_PAD_CRS_DV, IOMUXC_ENET_PAD_GPIO16,
        IOMUXC_ENET_PAD_TX_EN, IOMUXC_ENET_PAD_RXD1,
        IOMUXC_ENET_PAD_RXD0, IOMUXC_ENET_PAD_TXD1,
        IOMUXC_ENET_PAD_TXD0, IOMUXC_ENET_PAD_MDC,
        IOMUXC_ENET_PAD_MDIO, IOMUXC_ENET_PAD_REF_CLK,
        IOMUXC_ENET_PAD_GPIO17,
    };
    static const uint32_t enet_mux_values[] = {
        1, 2, 1, 1, 1, 1, 1, 1, 1, 5, 5,
    };
    static const uint32_t enet_pad_values[] = {
        0x0001b0b0, 0x0001b0b1, 0x0001b0b0, 0x0001b0b0,
        0x0001b0b0, 0x0001b0b0, 0x0001b0b0, 0x0001b0b0,
        0x0001b0b0, 0x0001b0b0, 0x0001b0b0,
    };
    static const hwaddr enet_select[] = {
        IOMUXC_ENET_SELECT_RX_EN, IOMUXC_ENET_SELECT_REF_CLK,
        IOMUXC_ENET_SELECT_RXD1, IOMUXC_ENET_SELECT_RXD0,
        IOMUXC_ENET_SELECT_MDIO,
    };
    static const hwaddr csi0_mux[] = {
        IOMUXC_CSI0_MUX_DAT12, IOMUXC_CSI0_MUX_DAT13,
        IOMUXC_CSI0_MUX_DAT14, IOMUXC_CSI0_MUX_DAT15,
        IOMUXC_CSI0_MUX_DAT16, IOMUXC_CSI0_MUX_DAT17,
        IOMUXC_CSI0_MUX_DAT18, IOMUXC_CSI0_MUX_DAT19,
        IOMUXC_CSI0_MUX_HSYNC, IOMUXC_CSI0_MUX_PIXCLK,
        IOMUXC_CSI0_MUX_VSYNC,
    };
    static const hwaddr csi0_pad[] = {
        IOMUXC_CSI0_PAD_DAT12, IOMUXC_CSI0_PAD_DAT13,
        IOMUXC_CSI0_PAD_DAT14, IOMUXC_CSI0_PAD_DAT15,
        IOMUXC_CSI0_PAD_DAT16, IOMUXC_CSI0_PAD_DAT17,
        IOMUXC_CSI0_PAD_DAT18, IOMUXC_CSI0_PAD_DAT19,
        IOMUXC_CSI0_PAD_HSYNC, IOMUXC_CSI0_PAD_PIXCLK,
        IOMUXC_CSI0_PAD_VSYNC,
    };
    static const uint32_t csi0_mux_values[] = {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    static const uint32_t csi0_pad_values[] = {
        0x0001b0b0, 0x0001b0b0, 0x0001b0b0, 0x0001b0b0,
        0x0001b0b0, 0x0001b0b0, 0x0001b0b0, 0x0001b0b0,
        0x0001b0b0, 0x0001b0b0, 0x0001b0b0,
    };
    static const hwaddr touch_gpio_mux[] = {
        IOMUXC_TOUCH_GPIO_MUX_IRQ, IOMUXC_TOUCH_GPIO_MUX_RESET,
    };
    static const hwaddr touch_gpio_pad[] = {
        IOMUXC_TOUCH_GPIO_PAD_IRQ, IOMUXC_TOUCH_GPIO_PAD_RESET,
    };
    static const hwaddr uart3_mux[] = {
        IOMUXC_UART3_MUX_D23, IOMUXC_UART3_MUX_D24,
        IOMUXC_UART3_MUX_D25,
    };
    static const hwaddr uart3_pad[] = {
        IOMUXC_UART3_PAD_D23, IOMUXC_UART3_PAD_D24,
        IOMUXC_UART3_PAD_D25,
    };
    static const hwaddr uart4_mux[] = {
        IOMUXC_UART4_MUX_KEY_COL0, IOMUXC_UART4_MUX_KEY_ROW0,
    };
    static const hwaddr uart4_pad[] = {
        IOMUXC_UART4_PAD_KEY_COL0, IOMUXC_UART4_PAD_KEY_ROW0,
    };
    static const hwaddr hog_mux[] = {
        IOMUXC_HOG_GPIO2_MUX, IOMUXC_HOG_EIM_D19_MUX,
        IOMUXC_HOG_GPIO4_MUX,
    };
    static const hwaddr hog_pad[] = {
        IOMUXC_HOG_GPIO2_PAD, IOMUXC_HOG_EIM_D19_PAD,
        IOMUXC_HOG_GPIO4_PAD,
    };
    static const uint32_t hog_pad_values[] = {
        0x0001f059, 0x0001f059, 0x0001b0b0,
    };
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    int fd;
    unsigned int i;
    QTestState *qts;

    fd = g_file_open_tmp("came-xts7-gpr-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d unimp,guest_errors "
                      "-trace enable=imx6_gpr_register_read "
                      "-trace enable=imx6_gpr_register_write "
                      "-trace enable=imx6_gpr_unimplemented "
                      "-trace enable=imx6_gpr_invalid_mux "
                      "-trace enable=imx6_gpr_reset -trace file=%s",
                      trace_path);

    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RESET);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET);
    for (i = 0; i < ARRAY_SIZE(i2c3_select); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c3_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(i2c2_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c2_mux[i]), ==,
                        IOMUXC_I2C2_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c2_pad[i]), ==,
                        IOMUXC_I2C2_PAD_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c2_select[i]), ==, 0);
        qtest_writel(qts, i2c2_mux[i], UINT32_MAX);
        qtest_writel(qts, i2c2_pad[i], UINT32_MAX);
        qtest_writel(qts, i2c2_select[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, i2c2_mux[i]), ==,
                        IOMUXC_I2C2_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, i2c2_pad[i]), ==,
                        IOMUXC_I2C2_PAD_MASK);
        g_assert_cmphex(qtest_readl(qts, i2c2_select[i]), ==,
                        IOMUXC_I2C2_SELECT_MASK);
        qtest_writel(qts, i2c2_mux[i], i2c2_mux_values[i]);
        qtest_writel(qts, i2c2_pad[i], i2c2_pad_values[i]);
        qtest_writel(qts, i2c2_select[i], i2c2_select_values[i]);
        g_assert_cmphex(qtest_readl(qts, i2c2_mux[i]), ==,
                        i2c2_mux_values[i]);
        g_assert_cmphex(qtest_readl(qts, i2c2_pad[i]), ==,
                        i2c2_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, i2c2_select[i]), ==,
                        i2c2_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c1_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c1_mux[i]), ==,
                        IOMUXC_I2C1_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c1_pad[i]), ==,
                        IOMUXC_I2C1_PAD_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c1_select[i]), ==, 0);
        qtest_writel(qts, i2c1_mux[i], UINT32_MAX);
        qtest_writel(qts, i2c1_pad[i], UINT32_MAX);
        qtest_writel(qts, i2c1_select[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, i2c1_mux[i]), ==,
                        IOMUXC_I2C1_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, i2c1_pad[i]), ==,
                        IOMUXC_I2C1_PAD_MASK);
        g_assert_cmphex(qtest_readl(qts, i2c1_select[i]), ==,
                        IOMUXC_I2C1_SELECT_MASK);
        qtest_writel(qts, i2c1_mux[i], i2c1_mux_values[i]);
        qtest_writel(qts, i2c1_pad[i], i2c1_pad_values[i]);
        qtest_writel(qts, i2c1_select[i], i2c1_select_values[i]);
        g_assert_cmphex(qtest_readl(qts, i2c1_mux[i]), ==,
                        i2c1_mux_values[i]);
        g_assert_cmphex(qtest_readl(qts, i2c1_pad[i]), ==,
                        i2c1_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, i2c1_select[i]), ==,
                        i2c1_select_values[i]);
    }

    /* The active AUDMUX4 pin group exposes four mux, pad, and daisy words. */
    for (i = 0; i < ARRAY_SIZE(aud4_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, aud4_mux[i]), ==,
                        IOMUXC_AUD4_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, aud4_pad[i]), ==,
                        IOMUXC_AUD4_PAD_RESET);
        g_assert_cmphex(qtest_readl(qts, aud4_select[i]), ==, 0);

        qtest_writel(qts, aud4_mux[i], UINT32_MAX);
        qtest_writel(qts, aud4_pad[i], UINT32_MAX);
        qtest_writel(qts, aud4_select[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, aud4_mux[i]), ==,
                        IOMUXC_AUD4_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, aud4_pad[i]), ==,
                        IOMUXC_AUD4_PAD_MASK);
        g_assert_cmphex(qtest_readl(qts, aud4_select[i]), ==, 1);

        /* Captured pinctrl selects ALT3 and the documented AUDMUX4 pads. */
        qtest_writel(qts, aud4_mux[i], 0x03);
        qtest_writel(qts, aud4_pad[i], aud4_pad_values[i]);
        qtest_writel(qts, aud4_select[i], 0);
        g_assert_cmphex(qtest_readl(qts, aud4_mux[i]), ==, 0x03);
        g_assert_cmphex(qtest_readl(qts, aud4_pad[i]), ==,
                        aud4_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, aud4_select[i]), ==, 0);
    }

    /* Active I2C3 group values include Linux's decoded SION marker. */
    for (i = 0; i < ARRAY_SIZE(i2c3_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c3_mux[i]), ==,
                        IOMUXC_I2C3_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c3_pad[i]), ==,
                        IOMUXC_I2C3_PAD_RESET);

        qtest_writel(qts, i2c3_mux[i], UINT32_MAX);
        qtest_writel(qts, i2c3_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, i2c3_mux[i]), ==,
                        IOMUXC_I2C3_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, i2c3_pad[i]), ==,
                        IOMUXC_I2C3_PAD_MASK);
        if (i < ARRAY_SIZE(i2c3_select)) {
            qtest_writel(qts, i2c3_select[i], UINT32_MAX);
            g_assert_cmphex(qtest_readl(qts, i2c3_select[i]), ==,
                            IOMUXC_I2C3_SELECT_MASK);
        }

        qtest_writel(qts, i2c3_mux[i], i2c3_mux_values[i]);
        qtest_writel(qts, i2c3_pad[i], i2c3_pad_values[i]);
        if (i < ARRAY_SIZE(i2c3_select)) {
            qtest_writel(qts, i2c3_select[i], i2c3_select_values[i]);
        }
        g_assert_cmphex(qtest_readl(qts, i2c3_mux[i]), ==,
                        i2c3_mux_values[i]);
        g_assert_cmphex(qtest_readl(qts, i2c3_pad[i]), ==,
                        i2c3_pad_values[i]);
        if (i < ARRAY_SIZE(i2c3_select)) {
            g_assert_cmphex(qtest_readl(qts, i2c3_select[i]), ==,
                            i2c3_select_values[i]);
        }
    }

    /* The captured ST1633I interrupt/reset groups select GPIO ALT5. */
    for (i = 0; i < ARRAY_SIZE(touch_gpio_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, touch_gpio_mux[i]), ==,
                        IOMUXC_TOUCH_GPIO_MUX_RESET_VALUE);
        g_assert_cmphex(qtest_readl(qts, touch_gpio_pad[i]), ==,
                        IOMUXC_TOUCH_GPIO_PAD_RESET_VALUE);
        qtest_writel(qts, touch_gpio_mux[i], UINT32_MAX);
        qtest_writel(qts, touch_gpio_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, touch_gpio_mux[i]), ==,
                        IOMUXC_TOUCH_GPIO_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, touch_gpio_pad[i]), ==,
                        IOMUXC_TOUCH_GPIO_PAD_MASK);
        qtest_writel(qts, touch_gpio_mux[i],
                     IOMUXC_TOUCH_GPIO_MUX_RESET_VALUE);
        qtest_writel(qts, touch_gpio_pad[i],
                     IOMUXC_TOUCH_GPIO_PAD_RESET_VALUE);
        g_assert_cmphex(qtest_readl(qts, touch_gpio_mux[i]), ==,
                        IOMUXC_TOUCH_GPIO_MUX_RESET_VALUE);
        g_assert_cmphex(qtest_readl(qts, touch_gpio_pad[i]), ==,
                        IOMUXC_TOUCH_GPIO_PAD_RESET_VALUE);
    }
    /* GPR0 clock and DMA request selectors preserve only defined fields. */
    qtest_writel(qts, IOMUXC_GPR0, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR0), ==,
                    IOMUXC_GPR0_RW_MASK);
    qtest_writel(qts, IOMUXC_GPR0, 0x80000041);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR0), ==, 0x80000041);

    /* GPR1 retains the documented read-only reset bits and reserved zeros. */
    qtest_writel(qts, IOMUXC_GPR1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RW_MASK | IOMUXC_GPR1_RO_MASK);
    qtest_writel(qts, IOMUXC_GPR1, 0x1000);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RO_MASK | 0x1000);
    qtest_writel(qts, IOMUXC_GPR1, 0x48441005);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==, 0x48441005);
    /* GPR1 bits 19/20 select MIPI IPU1/IPU2 gasket versus IOMUX. */
    qtest_writel(qts, IOMUXC_GPR1, 1U << 19);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RO_MASK | (1U << 19));
    qtest_writel(qts, IOMUXC_GPR1, 1U << 20);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RO_MASK | (1U << 20));
    qtest_writel(qts, IOMUXC_GPR1, (1U << 19) | (1U << 20));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RO_MASK | (1U << 19) | (1U << 20));

    /* GPR3 reserved fields preserve their prior value. */
    qtest_writel(qts, IOMUXC_GPR3, IOMUXC_GPR3_RESET | (1U << 15));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET);
    /*
     * GPR2 stores the exact target LDB control profile, including reserved
     * bits.
     */
    qtest_writel(qts, IOMUXC_GPR2, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR2), ==,
                    IOMUXC_GPR2_RW_MASK);
    qtest_writel(qts, IOMUXC_GPR2, 0x221);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR2), ==, 0x221);

    /* The GPR bank accepts only aligned 32-bit transactions. */
    qtest_writew(qts, IOMUXC_GPR2, 0xffff);
    qtest_writeb(qts, IOMUXC_GPR2, 0xff);
    qtest_writel(qts, IOMUXC_GPR2 + 1, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR2), ==, 0x221);

    /* LVDS mux fields accept the three manual-defined source choices. */
    qtest_writel(qts, IOMUXC_GPR3, IOMUXC_GPR3_RESET | (1U << 6));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (1U << 6));
    qtest_writel(qts, IOMUXC_GPR3, IOMUXC_GPR3_RESET | (2U << 6));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (2U << 6));
    qtest_writel(qts, IOMUXC_GPR3, IOMUXC_GPR3_RESET | (1U << 8));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (1U << 8));
    qtest_writel(qts, IOMUXC_GPR3, IOMUXC_GPR3_RESET | (2U << 8));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (2U << 8));

    /* Encoding 11 is reserved by the RM; reject and preserve current state. */
    qtest_writel(qts, IOMUXC_GPR3, IOMUXC_GPR3_RESET | (3U << 6));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (2U << 8));
    qtest_writel(qts, IOMUXC_GPR3, IOMUXC_GPR3_RESET | (3U << 8));
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (2U << 8));

    /* GPR3's target LVDS fields preserve the exact reset-only non-LVDS bits. */
    qtest_writel(qts, IOMUXC_GPR3,
                 IOMUXC_GPR3_RESET | IOMUXC_GPR3_LVDS_MASK);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (2U << 8));

    /* Other GPR and IOMUXC pad offsets remain visible placeholders. */
    qtest_readl(qts, IOMUXC_GPR_BASE + 0x14);
    qtest_writel(qts, IOMUXC_GPR_BASE + 0x14, 0x12345678);
    qtest_writel(qts, IOMUXC_GPR_BASE + 0x14, 0x87654321);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR_BASE + 0x14), ==, 0);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_reset' }");
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RESET);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR2), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET);
    for (i = 0; i < ARRAY_SIZE(aud4_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, aud4_mux[i]), ==,
                        IOMUXC_AUD4_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, aud4_pad[i]), ==,
                        IOMUXC_AUD4_PAD_RESET);
        g_assert_cmphex(qtest_readl(qts, aud4_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c3_mux[i]), ==,
                        IOMUXC_I2C3_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c3_pad[i]), ==,
                        IOMUXC_I2C3_PAD_RESET);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_select); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c3_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(touch_gpio_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, touch_gpio_mux[i]), ==,
                        IOMUXC_TOUCH_GPIO_MUX_RESET_VALUE);
        g_assert_cmphex(qtest_readl(qts, touch_gpio_pad[i]), ==,
                        IOMUXC_TOUCH_GPIO_PAD_RESET_VALUE);
    }
    for (i = 0; i < ARRAY_SIZE(i2c2_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c2_mux[i]), ==,
                        IOMUXC_I2C2_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c2_pad[i]), ==,
                        IOMUXC_I2C2_PAD_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c2_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(i2c1_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, i2c1_mux[i]), ==,
                        IOMUXC_I2C1_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c1_pad[i]), ==,
                        IOMUXC_I2C1_PAD_RESET);
        g_assert_cmphex(qtest_readl(qts, i2c1_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(usdhc2_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, usdhc2_mux[i]), ==,
                        IOMUXC_USDHC2_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, usdhc2_pad[i]), ==,
                        IOMUXC_USDHC2_PAD_RESET);
        qtest_writel(qts, usdhc2_mux[i], UINT32_MAX);
        qtest_writel(qts, usdhc2_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, usdhc2_mux[i]), ==,
                        IOMUXC_USDHC2_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, usdhc2_pad[i]), ==,
                        IOMUXC_USDHC2_PAD_MASK);
        qtest_writel(qts, usdhc2_mux[i], 0);
        qtest_writel(qts, usdhc2_pad[i], usdhc2_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, usdhc2_mux[i]), ==, 0);
        g_assert_cmphex(qtest_readl(qts, usdhc2_pad[i]), ==,
                        usdhc2_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC2_SELECT_CLK), ==, 0);
    qtest_writel(qts, IOMUXC_USDHC2_SELECT_CLK, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC2_SELECT_CLK), ==,
                    IOMUXC_USDHC2_SELECT_MASK);
    qtest_writel(qts, IOMUXC_USDHC2_SELECT_CLK, 1);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC2_SELECT_CLK), ==, 1);
    for (i = 0; i < ARRAY_SIZE(usdhc3_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, usdhc3_mux[i]), ==,
                        IOMUXC_USDHC3_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, usdhc3_pad[i]), ==,
                        IOMUXC_USDHC3_PAD_RESET);
        qtest_writel(qts, usdhc3_mux[i], UINT32_MAX);
        qtest_writel(qts, usdhc3_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, usdhc3_mux[i]), ==,
                        IOMUXC_USDHC3_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, usdhc3_pad[i]), ==,
                        IOMUXC_USDHC3_PAD_MASK);
        qtest_writel(qts, usdhc3_mux[i], 0);
        qtest_writel(qts, usdhc3_pad[i], usdhc3_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, usdhc3_mux[i]), ==, 0);
        g_assert_cmphex(qtest_readl(qts, usdhc3_pad[i]), ==,
                        usdhc3_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC3_SELECT_CLK), ==, 0);
    qtest_writel(qts, IOMUXC_USDHC3_SELECT_CLK, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC3_SELECT_CLK), ==,
                    IOMUXC_USDHC3_SELECT_MASK);
    qtest_writel(qts, IOMUXC_USDHC3_SELECT_CLK, 1);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC3_SELECT_CLK), ==, 1);
    for (i = 0; i < ARRAY_SIZE(usdhc1_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, usdhc1_mux[i]), ==,
                        IOMUXC_USDHC1_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, usdhc1_pad[i]), ==,
                        IOMUXC_USDHC1_PAD_RESET);
        qtest_writel(qts, usdhc1_mux[i], UINT32_MAX);
        qtest_writel(qts, usdhc1_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, usdhc1_mux[i]), ==,
                        IOMUXC_USDHC1_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, usdhc1_pad[i]), ==,
                        IOMUXC_USDHC1_PAD_MASK);
        qtest_writel(qts, usdhc1_mux[i], 0);
        qtest_writel(qts, usdhc1_pad[i], usdhc1_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, usdhc1_mux[i]), ==, 0);
        g_assert_cmphex(qtest_readl(qts, usdhc1_pad[i]), ==,
                        usdhc1_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC1_SELECT_CLK), ==, 0);
    qtest_writel(qts, IOMUXC_USDHC1_SELECT_CLK, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC1_SELECT_CLK), ==,
                    IOMUXC_USDHC1_SELECT_MASK);
    qtest_writel(qts, IOMUXC_USDHC1_SELECT_CLK, 1);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_USDHC1_SELECT_CLK), ==, 1);
    for (i = 0; i < ARRAY_SIZE(enet_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, enet_mux[i]), ==,
                        IOMUXC_ENET_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, enet_pad[i]), ==,
                        IOMUXC_ENET_PAD_RESET);
        qtest_writel(qts, enet_mux[i], UINT32_MAX);
        qtest_writel(qts, enet_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, enet_mux[i]), ==,
                        IOMUXC_ENET_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, enet_pad[i]), ==,
                        IOMUXC_ENET_PAD_MASK);
        qtest_writel(qts, enet_mux[i], enet_mux_values[i]);
        qtest_writel(qts, enet_pad[i], enet_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, enet_mux[i]), ==,
                        enet_mux_values[i]);
        g_assert_cmphex(qtest_readl(qts, enet_pad[i]), ==,
                        enet_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(enet_select); i++) {
        g_assert_cmphex(qtest_readl(qts, enet_select[i]), ==, 0);
        qtest_writel(qts, enet_select[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, enet_select[i]), ==,
                        IOMUXC_ENET_SELECT_MASK);
        qtest_writel(qts, enet_select[i], 0);
        g_assert_cmphex(qtest_readl(qts, enet_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(csi0_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, csi0_mux[i]), ==,
                        IOMUXC_CSI0_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, csi0_pad[i]), ==,
                        IOMUXC_CSI0_PAD_RESET);
        qtest_writel(qts, csi0_mux[i], UINT32_MAX);
        qtest_writel(qts, csi0_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, csi0_mux[i]), ==,
                        IOMUXC_CSI0_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, csi0_pad[i]), ==,
                        IOMUXC_CSI0_PAD_MASK);
        qtest_writel(qts, csi0_mux[i], csi0_mux_values[i]);
        qtest_writel(qts, csi0_pad[i], csi0_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, csi0_mux[i]), ==,
                        csi0_mux_values[i]);
        g_assert_cmphex(qtest_readl(qts, csi0_pad[i]), ==,
                        csi0_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(uart3_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, uart3_mux[i]), ==,
                        IOMUXC_UART_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, uart3_pad[i]), ==,
                        IOMUXC_UART_PAD_RESET);
        qtest_writel(qts, uart3_mux[i], UINT32_MAX);
        qtest_writel(qts, uart3_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, uart3_mux[i]), ==,
                        IOMUXC_UART_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, uart3_pad[i]), ==,
                        IOMUXC_UART_PAD_MASK);
        qtest_writel(qts, uart3_mux[i], 0x02);
        qtest_writel(qts, uart3_pad[i], 0x1b0b1);
        g_assert_cmphex(qtest_readl(qts, uart3_mux[i]), ==, 0x02);
        g_assert_cmphex(qtest_readl(qts, uart3_pad[i]), ==, 0x1b0b1);
    }
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART3_RX_SELECT), ==, 0);
    qtest_writel(qts, IOMUXC_UART3_RX_SELECT, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART3_RX_SELECT), ==,
                    IOMUXC_UART_RX_SELECT_MASK);
    qtest_writel(qts, IOMUXC_UART3_RX_SELECT, 1);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART3_RX_SELECT), ==, 1);
    for (i = 0; i < ARRAY_SIZE(uart4_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, uart4_mux[i]), ==,
                        IOMUXC_UART_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, uart4_pad[i]), ==,
                        IOMUXC_UART_PAD_RESET);
        qtest_writel(qts, uart4_mux[i], UINT32_MAX);
        qtest_writel(qts, uart4_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, uart4_mux[i]), ==,
                        IOMUXC_UART_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, uart4_pad[i]), ==,
                        IOMUXC_UART_PAD_MASK);
        qtest_writel(qts, uart4_mux[i], 0x04);
        qtest_writel(qts, uart4_pad[i], 0x1b0b1);
        g_assert_cmphex(qtest_readl(qts, uart4_mux[i]), ==, 0x04);
        g_assert_cmphex(qtest_readl(qts, uart4_pad[i]), ==, 0x1b0b1);
    }
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART4_RX_SELECT), ==, 0);
    qtest_writel(qts, IOMUXC_UART4_RX_SELECT, UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART4_RX_SELECT), ==,
                    IOMUXC_UART_RX_SELECT_MASK);
    qtest_writel(qts, IOMUXC_UART4_RX_SELECT, 3);
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART4_RX_SELECT), ==, 3);

    for (i = 0; i < ARRAY_SIZE(hog_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, hog_mux[i]), ==,
                        IOMUXC_UART_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, hog_pad[i]), ==,
                        IOMUXC_UART_PAD_RESET);
        qtest_writel(qts, hog_mux[i], UINT32_MAX);
        qtest_writel(qts, hog_pad[i], UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, hog_mux[i]), ==,
                        IOMUXC_UART_MUX_MASK);
        g_assert_cmphex(qtest_readl(qts, hog_pad[i]), ==,
                        IOMUXC_UART_PAD_MASK);
        qtest_writel(qts, hog_mux[i], 5);
        qtest_writel(qts, hog_pad[i], hog_pad_values[i]);
        g_assert_cmphex(qtest_readl(qts, hog_mux[i]), ==, 5);
        g_assert_cmphex(qtest_readl(qts, hog_pad[i]), ==,
                        hog_pad_values[i]);
    }

    qtest_system_reset(qts);
    for (i = 0; i < ARRAY_SIZE(uart3_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, uart3_mux[i]), ==,
                        IOMUXC_UART_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, uart3_pad[i]), ==,
                        IOMUXC_UART_PAD_RESET);
    }
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART3_RX_SELECT), ==, 0);
    for (i = 0; i < ARRAY_SIZE(uart4_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, uart4_mux[i]), ==,
                        IOMUXC_UART_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, uart4_pad[i]), ==,
                        IOMUXC_UART_PAD_RESET);
    }
    g_assert_cmphex(qtest_readl(qts, IOMUXC_UART4_RX_SELECT), ==, 0);
    for (i = 0; i < ARRAY_SIZE(hog_mux); i++) {
        g_assert_cmphex(qtest_readl(qts, hog_mux[i]), ==,
                        IOMUXC_UART_MUX_RESET);
        g_assert_cmphex(qtest_readl(qts, hog_pad[i]), ==,
                        IOMUXC_UART_PAD_RESET);
    }
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_cmpuint(count_trace_events(trace, "imx6_gpr_register_write"),
                     >=, 8);
    g_assert_cmpuint(count_trace_events(trace, "imx6_gpr_unimplemented"),
                     ==, 2);
    g_assert_cmpuint(count_trace_events(trace, "imx6_gpr_invalid_mux"),
                     ==, 3);
    g_assert_cmpuint(count_trace_events(trace, "imx6_gpr_reset"), >=, 2);
    g_assert_nonnull(strstr(trace, "unimplemented write at offset 0x14"));
    g_assert_nonnull(strstr(trace, "change of value in reserved bitfields"));
    g_assert_nonnull(strstr(trace, "reserved LVDS mux encoding at GPR3"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_iomuxc_gpr_migration(void)
{
    static const hwaddr aud4_mux[] = {
        IOMUXC_AUD4_MUX0, IOMUXC_AUD4_MUX1,
        IOMUXC_AUD4_MUX2, IOMUXC_AUD4_MUX3,
    };
    static const hwaddr aud4_pad[] = {
        IOMUXC_AUD4_PAD0, IOMUXC_AUD4_PAD1,
        IOMUXC_AUD4_PAD2, IOMUXC_AUD4_PAD3,
    };
    static const hwaddr aud4_select[] = {
        IOMUXC_AUD4_SELECT_DA, IOMUXC_AUD4_SELECT_DB,
        IOMUXC_AUD4_SELECT_TXCLK, IOMUXC_AUD4_SELECT_TXFS,
    };
    static const uint32_t aud4_pad_values[] = {
        0x000130b0, 0x000110b0, 0x000130b0, 0x000130b0,
    };
    static const hwaddr i2c3_mux[] = {
        IOMUXC_I2C3_MUX_GPIO05, IOMUXC_I2C3_MUX_EIM18,
        IOMUXC_I2C3_MUX_GPIO00,
    };
    static const hwaddr i2c3_pad[] = {
        IOMUXC_I2C3_PAD_GPIO05, IOMUXC_I2C3_PAD_EIM18,
        IOMUXC_I2C3_PAD_GPIO00,
    };
    static const hwaddr i2c3_select[] = {
        IOMUXC_I2C3_SELECT_SCL, IOMUXC_I2C3_SELECT_SDA,
    };
    static const uint32_t i2c3_mux_values[] = { 0x16, 0x16, 0x00 };
    static const uint32_t i2c3_pad_values[] = {
        0x0001b8b1, 0x0001b8b1, 0x00013090,
    };
    static const uint32_t i2c3_select_values[] = { 0x02, 0x00 };
    static const hwaddr i2c2_mux[] = {
        IOMUXC_I2C2_MUX_KEYCOL3, IOMUXC_I2C2_MUX_KEYROW3,
    };
    static const hwaddr i2c2_pad[] = {
        IOMUXC_I2C2_PAD_KEYCOL3, IOMUXC_I2C2_PAD_KEYROW3,
    };
    static const hwaddr i2c2_select[] = {
        IOMUXC_I2C2_SELECT_SCL, IOMUXC_I2C2_SELECT_SDA,
    };
    static const uint32_t i2c2_mux_values[] = { 0x12, 0x12 };
    static const uint32_t i2c2_pad_values[] = { 0x000130b0, 0x000110b0 };
    static const uint32_t i2c2_select_values[] = { 1, 1 };
    static const hwaddr i2c1_mux[] = {
        IOMUXC_I2C1_MUX_EIM_D21, IOMUXC_I2C1_MUX_EIM_D28,
    };
    static const hwaddr i2c1_pad[] = {
        IOMUXC_I2C1_PAD_EIM_D21, IOMUXC_I2C1_PAD_EIM_D28,
    };
    static const hwaddr i2c1_select[] = {
        IOMUXC_I2C1_SELECT_SCL, IOMUXC_I2C1_SELECT_SDA,
    };
    static const uint32_t i2c1_mux_values[] = { 0x16, 0x11 };
    static const uint32_t i2c1_pad_values[] = { 0x0001b8b1, 0x0001b8b1 };
    static const uint32_t i2c1_select_values[] = { 1, 1 };
    static const hwaddr usdhc2_mux[] = {
        IOMUXC_USDHC2_MUX_CMD, IOMUXC_USDHC2_MUX_CLK,
        IOMUXC_USDHC2_MUX_DAT0, IOMUXC_USDHC2_MUX_DAT1,
        IOMUXC_USDHC2_MUX_DAT2, IOMUXC_USDHC2_MUX_DAT3,
    };
    static const hwaddr usdhc2_pad[] = {
        IOMUXC_USDHC2_PAD_CMD, IOMUXC_USDHC2_PAD_CLK,
        IOMUXC_USDHC2_PAD_DAT0, IOMUXC_USDHC2_PAD_DAT1,
        IOMUXC_USDHC2_PAD_DAT2, IOMUXC_USDHC2_PAD_DAT3,
    };
    static const uint32_t usdhc2_mux_values[] = { 0, 0, 0, 0, 0, 0 };
    static const uint32_t usdhc2_pad_values[] = {
        0x00017050, 0x00010050, 0x00017050,
        0x00017050, 0x00017050, 0x00017050,
    };
    static const uint32_t usdhc2_select_value = 1;
    static const hwaddr usdhc3_mux[] = {
        IOMUXC_USDHC3_MUX_CMD, IOMUXC_USDHC3_MUX_CLK,
        IOMUXC_USDHC3_MUX_DAT0, IOMUXC_USDHC3_MUX_DAT1,
        IOMUXC_USDHC3_MUX_DAT2, IOMUXC_USDHC3_MUX_DAT3,
        IOMUXC_USDHC3_MUX_DAT4, IOMUXC_USDHC3_MUX_DAT5,
        IOMUXC_USDHC3_MUX_DAT6, IOMUXC_USDHC3_MUX_DAT7,
    };
    static const hwaddr usdhc3_pad[] = {
        IOMUXC_USDHC3_PAD_CMD, IOMUXC_USDHC3_PAD_CLK,
        IOMUXC_USDHC3_PAD_DAT0, IOMUXC_USDHC3_PAD_DAT1,
        IOMUXC_USDHC3_PAD_DAT2, IOMUXC_USDHC3_PAD_DAT3,
        IOMUXC_USDHC3_PAD_DAT4, IOMUXC_USDHC3_PAD_DAT5,
        IOMUXC_USDHC3_PAD_DAT6, IOMUXC_USDHC3_PAD_DAT7,
    };
    static const uint32_t usdhc3_mux_values[] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };
    static const uint32_t usdhc3_pad_values[] = {
        0x17059, 0x10059, 0x17059, 0x17059, 0x17059,
        0x17059, 0x17059, 0x17059, 0x17059, 0x17059,
    };
    static const uint32_t usdhc3_select_value = 1;
    static const hwaddr usdhc1_mux[] = {
        IOMUXC_USDHC1_MUX_CMD, IOMUXC_USDHC1_MUX_CLK,
        IOMUXC_USDHC1_MUX_DAT0, IOMUXC_USDHC1_MUX_DAT1,
        IOMUXC_USDHC1_MUX_DAT2, IOMUXC_USDHC1_MUX_DAT3,
    };
    static const hwaddr usdhc1_pad[] = {
        IOMUXC_USDHC1_PAD_CMD, IOMUXC_USDHC1_PAD_CLK,
        IOMUXC_USDHC1_PAD_DAT0, IOMUXC_USDHC1_PAD_DAT1,
        IOMUXC_USDHC1_PAD_DAT2, IOMUXC_USDHC1_PAD_DAT3,
    };
    static const uint32_t usdhc1_mux_values[] = { 0, 0, 0, 0, 0, 0 };
    static const uint32_t usdhc1_pad_values[] = {
        0x00017070, 0x00010070, 0x00017070,
        0x00017070, 0x00017070, 0x00017070,
    };
    static const uint32_t usdhc1_select_value = 1;
    static const hwaddr enet_mux[] = {
        IOMUXC_ENET_MUX_CRS_DV, IOMUXC_ENET_MUX_GPIO16,
        IOMUXC_ENET_MUX_TX_EN, IOMUXC_ENET_MUX_RXD1,
        IOMUXC_ENET_MUX_RXD0, IOMUXC_ENET_MUX_TXD1,
        IOMUXC_ENET_MUX_TXD0, IOMUXC_ENET_MUX_MDC,
        IOMUXC_ENET_MUX_MDIO, IOMUXC_ENET_MUX_REF_CLK,
        IOMUXC_ENET_MUX_GPIO17,
    };
    static const hwaddr enet_pad[] = {
        IOMUXC_ENET_PAD_CRS_DV, IOMUXC_ENET_PAD_GPIO16,
        IOMUXC_ENET_PAD_TX_EN, IOMUXC_ENET_PAD_RXD1,
        IOMUXC_ENET_PAD_RXD0, IOMUXC_ENET_PAD_TXD1,
        IOMUXC_ENET_PAD_TXD0, IOMUXC_ENET_PAD_MDC,
        IOMUXC_ENET_PAD_MDIO, IOMUXC_ENET_PAD_REF_CLK,
        IOMUXC_ENET_PAD_GPIO17,
    };
    static const uint32_t enet_mux_values[] = {
        1, 2, 1, 1, 1, 1, 1, 1, 1, 5, 5,
    };
    static const uint32_t enet_pad_values[] = {
        0x0001b0b0, 0x0001b0b1, 0x0001b0b0, 0x0001b0b0,
        0x0001b0b0, 0x0001b0b0, 0x0001b0b0, 0x0001b0b0,
        0x0001b0b0, 0x0001b0b0, 0x0001b0b0,
    };
    static const hwaddr enet_select[] = {
        IOMUXC_ENET_SELECT_RX_EN, IOMUXC_ENET_SELECT_REF_CLK,
        IOMUXC_ENET_SELECT_RXD1, IOMUXC_ENET_SELECT_RXD0,
        IOMUXC_ENET_SELECT_MDIO,
    };
    static const hwaddr csi0_mux[] = {
        IOMUXC_CSI0_MUX_DAT12, IOMUXC_CSI0_MUX_DAT13,
        IOMUXC_CSI0_MUX_DAT14, IOMUXC_CSI0_MUX_DAT15,
        IOMUXC_CSI0_MUX_DAT16, IOMUXC_CSI0_MUX_DAT17,
        IOMUXC_CSI0_MUX_DAT18, IOMUXC_CSI0_MUX_DAT19,
        IOMUXC_CSI0_MUX_HSYNC, IOMUXC_CSI0_MUX_PIXCLK,
        IOMUXC_CSI0_MUX_VSYNC,
    };
    static const hwaddr csi0_pad[] = {
        IOMUXC_CSI0_PAD_DAT12, IOMUXC_CSI0_PAD_DAT13,
        IOMUXC_CSI0_PAD_DAT14, IOMUXC_CSI0_PAD_DAT15,
        IOMUXC_CSI0_PAD_DAT16, IOMUXC_CSI0_PAD_DAT17,
        IOMUXC_CSI0_PAD_DAT18, IOMUXC_CSI0_PAD_DAT19,
        IOMUXC_CSI0_PAD_HSYNC, IOMUXC_CSI0_PAD_PIXCLK,
        IOMUXC_CSI0_PAD_VSYNC,
    };
    static const uint32_t csi0_mux_values[] = {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    static const hwaddr touch_gpio_mux[] = {
        IOMUXC_TOUCH_GPIO_MUX_IRQ, IOMUXC_TOUCH_GPIO_MUX_RESET,
    };
    static const hwaddr touch_gpio_pad[] = {
        IOMUXC_TOUCH_GPIO_PAD_IRQ, IOMUXC_TOUCH_GPIO_PAD_RESET,
    };
    static const uint32_t touch_gpio_mux_values[] = { 0x16, 0x04 };
    static const uint32_t touch_gpio_pad_values[] = {
        0x000130b0, 0x000110b0,
    };
    static const hwaddr uart3_mux[] = {
        IOMUXC_UART3_MUX_D23, IOMUXC_UART3_MUX_D24,
        IOMUXC_UART3_MUX_D25,
    };
    static const hwaddr uart3_pad[] = {
        IOMUXC_UART3_PAD_D23, IOMUXC_UART3_PAD_D24,
        IOMUXC_UART3_PAD_D25,
    };
    static const uint32_t uart3_mux_values[] = { 1, 2, 3 };
    static const uint32_t uart3_pad_values[] = {
        0x1b0b1, 0x1b0b9, 0x1b0c1,
    };
    static const hwaddr uart4_mux[] = {
        IOMUXC_UART4_MUX_KEY_COL0, IOMUXC_UART4_MUX_KEY_ROW0,
    };
    static const hwaddr uart4_pad[] = {
        IOMUXC_UART4_PAD_KEY_COL0, IOMUXC_UART4_PAD_KEY_ROW0,
    };
    static const uint32_t uart4_mux_values[] = { 6, 7 };
    static const uint32_t uart4_pad_values[] = { 0x1b0d1, 0x1b0f1 };
    static const hwaddr hog_mux[] = {
        IOMUXC_HOG_GPIO2_MUX, IOMUXC_HOG_EIM_D19_MUX,
        IOMUXC_HOG_GPIO4_MUX,
    };
    static const hwaddr hog_pad[] = {
        IOMUXC_HOG_GPIO2_PAD, IOMUXC_HOG_EIM_D19_PAD,
        IOMUXC_HOG_GPIO4_PAD,
    };
    static const uint32_t hog_mux_values[] = { 1, 2, 3 };
    static const uint32_t hog_pad_values[] = {
        0x1b0b1, 0x1f059, 0x1b0b9,
    };
    gchar *path = NULL;
    gchar *uri;
    int fd;
    unsigned int i;
    QTestState *src;
    QTestState *dst;

    fd = g_file_open_tmp("came-xts7-gpr-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_initf("-machine came-xts7 -m 16M");
    dst = qtest_initf("-machine came-xts7 -m 16M -incoming defer");
    qtest_writel(src, IOMUXC_GPR0, 0x12345678 & IOMUXC_GPR0_RW_MASK);
    qtest_writel(src, IOMUXC_GPR1, 0x1000);
    qtest_writel(src, IOMUXC_GPR2, 0x221);
    qtest_writel(src, IOMUXC_GPR3,
                 IOMUXC_GPR3_RESET | (1U << 6) | (2U << 8));
    for (i = 0; i < ARRAY_SIZE(aud4_mux); i++) {
        qtest_writel(src, aud4_mux[i], 0x03);
        qtest_writel(src, aud4_pad[i], aud4_pad_values[i]);
        qtest_writel(src, aud4_select[i], 1);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_mux); i++) {
        qtest_writel(src, i2c3_mux[i], i2c3_mux_values[i]);
        qtest_writel(src, i2c3_pad[i], i2c3_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_select); i++) {
        qtest_writel(src, i2c3_select[i], i2c3_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c2_mux); i++) {
        qtest_writel(src, i2c2_mux[i], i2c2_mux_values[i]);
        qtest_writel(src, i2c2_pad[i], i2c2_pad_values[i]);
        qtest_writel(src, i2c2_select[i], i2c2_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c1_mux); i++) {
        qtest_writel(src, i2c1_mux[i], i2c1_mux_values[i]);
        qtest_writel(src, i2c1_pad[i], i2c1_pad_values[i]);
        qtest_writel(src, i2c1_select[i], i2c1_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(usdhc2_mux); i++) {
        qtest_writel(src, usdhc2_mux[i], usdhc2_mux_values[i]);
        qtest_writel(src, usdhc2_pad[i], usdhc2_pad_values[i]);
    }
    qtest_writel(src, IOMUXC_USDHC2_SELECT_CLK, usdhc2_select_value);
    for (i = 0; i < ARRAY_SIZE(usdhc3_mux); i++) {
        qtest_writel(src, usdhc3_mux[i], usdhc3_mux_values[i]);
        qtest_writel(src, usdhc3_pad[i], usdhc3_pad_values[i]);
    }
    qtest_writel(src, IOMUXC_USDHC3_SELECT_CLK, usdhc3_select_value);
    for (i = 0; i < ARRAY_SIZE(usdhc1_mux); i++) {
        qtest_writel(src, usdhc1_mux[i], usdhc1_mux_values[i]);
        qtest_writel(src, usdhc1_pad[i], usdhc1_pad_values[i]);
    }
    qtest_writel(src, IOMUXC_USDHC1_SELECT_CLK, usdhc1_select_value);
    for (i = 0; i < ARRAY_SIZE(enet_mux); i++) {
        qtest_writel(src, enet_mux[i], enet_mux_values[i]);
        qtest_writel(src, enet_pad[i], enet_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(enet_select); i++) {
        qtest_writel(src, enet_select[i], 0);
    }
    for (i = 0; i < ARRAY_SIZE(csi0_mux); i++) {
        qtest_writel(src, csi0_mux[i], csi0_mux_values[i]);
        qtest_writel(src, csi0_pad[i], IOMUXC_CSI0_PAD_MIGRATION_VALUE(i));
    }
    for (i = 0; i < ARRAY_SIZE(touch_gpio_mux); i++) {
        qtest_writel(src, touch_gpio_mux[i], touch_gpio_mux_values[i]);
        qtest_writel(src, touch_gpio_pad[i], touch_gpio_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(uart3_mux); i++) {
        qtest_writel(src, uart3_mux[i], uart3_mux_values[i]);
        qtest_writel(src, uart3_pad[i], uart3_pad_values[i]);
    }
    qtest_writel(src, IOMUXC_UART3_RX_SELECT, 2);
    for (i = 0; i < ARRAY_SIZE(uart4_mux); i++) {
        qtest_writel(src, uart4_mux[i], uart4_mux_values[i]);
        qtest_writel(src, uart4_pad[i], uart4_pad_values[i]);
    }
    qtest_writel(src, IOMUXC_UART4_RX_SELECT, 2);
    for (i = 0; i < ARRAY_SIZE(hog_mux); i++) {
        qtest_writel(src, hog_mux[i], hog_mux_values[i]);
        qtest_writel(src, hog_pad[i], hog_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c2_mux); i++) {
        g_assert_cmphex(qtest_readl(src, i2c2_mux[i]), ==,
                        i2c2_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, i2c2_pad[i]), ==,
                        i2c2_pad_values[i]);
        g_assert_cmphex(qtest_readl(src, i2c2_select[i]), ==,
                        i2c2_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c1_mux); i++) {
        g_assert_cmphex(qtest_readl(src, i2c1_mux[i]), ==,
                        i2c1_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, i2c1_pad[i]), ==,
                        i2c1_pad_values[i]);
        g_assert_cmphex(qtest_readl(src, i2c1_select[i]), ==,
                        i2c1_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(usdhc2_mux); i++) {
        g_assert_cmphex(qtest_readl(src, usdhc2_mux[i]), ==,
                        usdhc2_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, usdhc2_pad[i]), ==,
                        usdhc2_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(src, IOMUXC_USDHC2_SELECT_CLK), ==,
                    usdhc2_select_value);
    for (i = 0; i < ARRAY_SIZE(usdhc3_mux); i++) {
        g_assert_cmphex(qtest_readl(src, usdhc3_mux[i]), ==,
                        usdhc3_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, usdhc3_pad[i]), ==,
                        usdhc3_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(src, IOMUXC_USDHC3_SELECT_CLK), ==,
                    usdhc3_select_value);
    for (i = 0; i < ARRAY_SIZE(usdhc1_mux); i++) {
        g_assert_cmphex(qtest_readl(src, usdhc1_mux[i]), ==,
                        usdhc1_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, usdhc1_pad[i]), ==,
                        usdhc1_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(src, IOMUXC_USDHC1_SELECT_CLK), ==,
                    usdhc1_select_value);
    for (i = 0; i < ARRAY_SIZE(enet_mux); i++) {
        g_assert_cmphex(qtest_readl(src, enet_mux[i]), ==,
                        enet_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, enet_pad[i]), ==,
                        enet_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(enet_select); i++) {
        g_assert_cmphex(qtest_readl(src, enet_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(csi0_mux); i++) {
        g_assert_cmphex(qtest_readl(src, csi0_mux[i]), ==,
                        csi0_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, csi0_pad[i]), ==,
                        IOMUXC_CSI0_PAD_MIGRATION_VALUE(i));
    }
    g_assert_cmphex(qtest_readl(src, IOMUXC_GPR0), ==,
                    0x12345678 & IOMUXC_GPR0_RW_MASK);
    g_assert_cmphex(qtest_readl(src, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RO_MASK | 0x1000);
    g_assert_cmphex(qtest_readl(src, IOMUXC_GPR2), ==, 0x221);
    g_assert_cmphex(qtest_readl(src, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (1U << 6) | (2U << 8));
    for (i = 0; i < ARRAY_SIZE(aud4_mux); i++) {
        g_assert_cmphex(qtest_readl(src, aud4_mux[i]), ==, 0x03);
        g_assert_cmphex(qtest_readl(src, aud4_pad[i]), ==,
                        aud4_pad_values[i]);
        g_assert_cmphex(qtest_readl(src, aud4_select[i]), ==, 1);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_mux); i++) {
        g_assert_cmphex(qtest_readl(src, i2c3_mux[i]), ==,
                        i2c3_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, i2c3_pad[i]), ==,
                        i2c3_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_select); i++) {
        g_assert_cmphex(qtest_readl(src, i2c3_select[i]), ==,
                        i2c3_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(touch_gpio_mux); i++) {
        g_assert_cmphex(qtest_readl(src, touch_gpio_mux[i]), ==,
                        touch_gpio_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, touch_gpio_pad[i]), ==,
                        touch_gpio_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(uart3_mux); i++) {
        g_assert_cmphex(qtest_readl(src, uart3_mux[i]), ==,
                        uart3_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, uart3_pad[i]), ==,
                        uart3_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(src, IOMUXC_UART3_RX_SELECT), ==, 2);
    for (i = 0; i < ARRAY_SIZE(uart4_mux); i++) {
        g_assert_cmphex(qtest_readl(src, uart4_mux[i]), ==,
                        uart4_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, uart4_pad[i]), ==,
                        uart4_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(src, IOMUXC_UART4_RX_SELECT), ==, 2);
    for (i = 0; i < ARRAY_SIZE(hog_mux); i++) {
        g_assert_cmphex(qtest_readl(src, hog_mux[i]), ==,
                        hog_mux_values[i]);
        g_assert_cmphex(qtest_readl(src, hog_pad[i]), ==,
                        hog_pad_values[i]);
    }
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IOMUXC_GPR0), ==,
                    0x12345678 & IOMUXC_GPR0_RW_MASK);
    g_assert_cmphex(qtest_readl(dst, IOMUXC_GPR1), ==,
                    IOMUXC_GPR1_RO_MASK | 0x1000);
    g_assert_cmphex(qtest_readl(dst, IOMUXC_GPR2), ==, 0x221);
    g_assert_cmphex(qtest_readl(dst, IOMUXC_GPR3), ==,
                    IOMUXC_GPR3_RESET | (1U << 6) | (2U << 8));
    for (i = 0; i < ARRAY_SIZE(aud4_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, aud4_mux[i]), ==, 0x03);
        g_assert_cmphex(qtest_readl(dst, aud4_pad[i]), ==,
                        aud4_pad_values[i]);
        g_assert_cmphex(qtest_readl(dst, aud4_select[i]), ==, 1);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, i2c3_mux[i]), ==,
                        i2c3_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, i2c3_pad[i]), ==,
                        i2c3_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c3_select); i++) {
        g_assert_cmphex(qtest_readl(dst, i2c3_select[i]), ==,
                        i2c3_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(touch_gpio_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, touch_gpio_mux[i]), ==,
                        touch_gpio_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, touch_gpio_pad[i]), ==,
                        touch_gpio_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(uart3_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, uart3_mux[i]), ==,
                        uart3_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, uart3_pad[i]), ==,
                        uart3_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(dst, IOMUXC_UART3_RX_SELECT), ==, 2);
    for (i = 0; i < ARRAY_SIZE(uart4_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, uart4_mux[i]), ==,
                        uart4_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, uart4_pad[i]), ==,
                        uart4_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(dst, IOMUXC_UART4_RX_SELECT), ==, 2);
    for (i = 0; i < ARRAY_SIZE(hog_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, hog_mux[i]), ==,
                        hog_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, hog_pad[i]), ==,
                        hog_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c2_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, i2c2_mux[i]), ==,
                        i2c2_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, i2c2_pad[i]), ==,
                        i2c2_pad_values[i]);
        g_assert_cmphex(qtest_readl(dst, i2c2_select[i]), ==,
                        i2c2_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(i2c1_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, i2c1_mux[i]), ==,
                        i2c1_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, i2c1_pad[i]), ==,
                        i2c1_pad_values[i]);
        g_assert_cmphex(qtest_readl(dst, i2c1_select[i]), ==,
                        i2c1_select_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(usdhc2_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, usdhc2_mux[i]), ==,
                        usdhc2_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, usdhc2_pad[i]), ==,
                        usdhc2_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(dst, IOMUXC_USDHC2_SELECT_CLK), ==,
                    usdhc2_select_value);
    for (i = 0; i < ARRAY_SIZE(usdhc3_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, usdhc3_mux[i]), ==,
                        usdhc3_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, usdhc3_pad[i]), ==,
                        usdhc3_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(dst, IOMUXC_USDHC3_SELECT_CLK), ==,
                    usdhc3_select_value);
    for (i = 0; i < ARRAY_SIZE(usdhc1_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, usdhc1_mux[i]), ==,
                        usdhc1_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, usdhc1_pad[i]), ==,
                        usdhc1_pad_values[i]);
    }
    g_assert_cmphex(qtest_readl(dst, IOMUXC_USDHC1_SELECT_CLK), ==,
                    usdhc1_select_value);
    for (i = 0; i < ARRAY_SIZE(enet_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, enet_mux[i]), ==,
                        enet_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, enet_pad[i]), ==,
                        enet_pad_values[i]);
    }
    for (i = 0; i < ARRAY_SIZE(enet_select); i++) {
        g_assert_cmphex(qtest_readl(dst, enet_select[i]), ==, 0);
    }
    for (i = 0; i < ARRAY_SIZE(csi0_mux); i++) {
        g_assert_cmphex(qtest_readl(dst, csi0_mux[i]), ==,
                        csi0_mux_values[i]);
        g_assert_cmphex(qtest_readl(dst, csi0_pad[i]), ==,
                        IOMUXC_CSI0_PAD_MIGRATION_VALUE(i));
    }

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_gpu_identity(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x20), ==, 0x0880);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x24), ==, 0x5106);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1c), ==,
                    0xe02864ad);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x34), ==,
                    0xc1f99eff);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x48), ==,
                    0x90108868);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x74), ==,
                    0xeefbf2d9);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x80), ==,
                    0x0100ff00);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x84), ==,
                    0x02100284);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x88), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x8c), ==,
                    0x000000c0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x94), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x9c), ==,
                    0x00008000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xa0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x20), ==, 0x0320);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x24), ==, 0x5007);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x1c), ==,
                    0xe02c7eca);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x34), ==,
                    0xc1399eff);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x48), ==,
                    0xa0410a61);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x74), ==,
                    0x020fb2db);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x80), ==,
                    0x01000008);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x84), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x88), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x8c), ==,
                    0x00000080);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x94), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x9c), ==,
                    0x00001000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0xa0), ==, 0);
    qtest_writel(qts, IMX6_GPU_3D_BASE + 0x20, 0);
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x24, 0);
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x1c, UINT32_MAX);
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x34, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x20), ==, 0x0880);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x24), ==, 0x5007);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x1c), ==,
                    0xe02c7eca);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x34), ==,
                    0xc1399eff);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1c), ==,
                    0xe02864ad);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x34), ==,
                    0xc1f99eff);
    qtest_writel(qts, IMX6_GPU_3D_BASE + 0x418, 0x10203040);
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x418, 0x50607080);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x418), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x418), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x20), ==, 0x0880);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x20), ==, 0x0320);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x34), ==,
                    0xc1399eff);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1c), ==,
                    0xe02864ad);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x34), ==,
                    0xc1f99eff);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_probe_reset(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t core = IMX6_GPU_3D_BASE;

    /* Match the matching galcore reset sequence and its ready polls. */
    qtest_writel(qts, core + 0x104, 0);
    qtest_writel(qts, core + 0x10c, 0x015b0880);
    qtest_writel(qts, core + 0x10c, 0x015b0881);
    qtest_writel(qts, core + 0x10c, 0x015b0880);
    qtest_writel(qts, core, 0x00000b00);
    qtest_writel(qts, core, 0x00000900);
    qtest_writel(qts, core, 0x00080900);
    qtest_writel(qts, core, 0x00081900);
    qtest_writel(qts, core, 0x00080900);
    qtest_writel(qts, core, 0x00000900);
    g_assert_cmphex(qtest_readl(qts, core + 0x04) & 1, ==, 1);
    g_assert_cmphex(qtest_readl(qts, core) & 0x00030000, ==, 0x00030000);

    /* The 2D core has the same probe/reset contract in its own window. */
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x104, 0);
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x10c, 0x015b0880);
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x10c, 0x015b0881);
    qtest_writel(qts, IMX6_GPU_2D_BASE + 0x10c, 0x015b0880);
    qtest_writel(qts, IMX6_GPU_2D_BASE, 0x00000b00);
    qtest_writel(qts, IMX6_GPU_2D_BASE, 0x00000900);
    qtest_writel(qts, IMX6_GPU_2D_BASE, 0x00080900);
    qtest_writel(qts, IMX6_GPU_2D_BASE, 0x00081900);
    qtest_writel(qts, IMX6_GPU_2D_BASE, 0x00080900);
    qtest_writel(qts, IMX6_GPU_2D_BASE, 0x00000900);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x04) & 1, ==, 1);
    g_assert_cmphex(qtest_readl(qts, core), ==, 0x00030900);
    qtest_quit(qts);
}

static size_t gpu_build_draw2d_clear(uint8_t *commands, uint32_t dest,
                                    uint32_t stride, uint32_t config,
                                    uint32_t clip_tl, uint32_t clip_br,
                                    uint32_t clear_mask, uint32_t color_low,
                                    uint32_t color_high, uint32_t rect_tl,
                                    uint32_t rect_br)
{
    uint32_t state[20] = { 0 };
    size_t word = 0;
    unsigned int i;

    memset(commands, 0, GPU2D_DRAW2D_COMMAND_SIZE);
    state[0] = dest;
    state[1] = stride;
    state[3] = config;
    state[14] = clip_tl;
    state[15] = clip_br;
    state[16] = clear_mask;
    state[18] = color_low;
    state[19] = color_high;

    stl_le_p(commands + word++ * 4,
             (1U << 27) | (ARRAY_SIZE(state) << 16) |
             (0x1228U / sizeof(uint32_t)));
    for (i = 0; i < ARRAY_SIZE(state); i++) {
        stl_le_p(commands + word++ * 4, state[i]);
    }
    word = (word + 1) & ~1U;
    stl_le_p(commands + word++ * 4, (4U << 27) | (1U << 8));
    word = (word + 1) & ~1U;
    stl_le_p(commands + word++ * 4, rect_tl);
    stl_le_p(commands + word++ * 4, rect_br);
    stl_le_p(commands + word++ * 4, 2U << 27);
    word = (word + 1) & ~1U;
    return word * sizeof(uint32_t);
}

static size_t gpu_build_draw2d_lines(uint8_t *commands, uint32_t dest,
                                    uint32_t stride, uint32_t format,
                                    uint32_t color, uint32_t clip_tl,
                                    uint32_t clip_br,
                                    const uint32_t *points,
                                    unsigned int line_count)
{
    uint32_t state[22] = { 0 };
    size_t word = 0;
    unsigned int i;

    g_assert_cmpuint(line_count, >, 0);
    g_assert_cmpuint(line_count, <=, 255);
    memset(commands, 0, GPU2D_DRAW2D_LINE_COMMAND_SIZE);
    state[0] = dest;
    state[1] = stride;
    state[3] = (GPU2D_LINE_COMMAND << 12) | format;
    state[5] = format; /* Solid-color pattern in the destination format. */
    state[11] = color;
    state[13] = 0x0c; /* ROP2 pattern copy. */
    state[14] = clip_tl;
    state[15] = clip_br;

    stl_le_p(commands + word++ * 4,
             (1U << 27) | (ARRAY_SIZE(state) << 16) |
             (0x1228U / sizeof(uint32_t)));
    for (i = 0; i < ARRAY_SIZE(state); i++) {
        stl_le_p(commands + word++ * 4, state[i]);
    }
    word = (word + 1) & ~1U;
    stl_le_p(commands + word++ * 4,
             (4U << 27) | (line_count << 8));
    word = (word + 1) & ~1U;
    for (i = 0; i < line_count * 2; i++) {
        stl_le_p(commands + word++ * 4, points[i]);
    }
    stl_le_p(commands + word++ * 4, 2U << 27);
    word = (word + 1) & ~1U;
    g_assert_cmpuint(word * sizeof(uint32_t), <=,
                     GPU2D_DRAW2D_LINE_COMMAND_SIZE);
    return word * sizeof(uint32_t);
}

static size_t gpu_build_draw2d_bitblt(uint8_t *commands, uint32_t src,
                                     uint32_t src_stride,
                                     uint32_t src_config,
                                     uint32_t src_origin, uint32_t dest,
                                     uint32_t dest_stride,
                                     uint32_t dest_config, uint32_t rop,
                                     uint32_t clip_tl, uint32_t clip_br,
                                     uint32_t rect_tl, uint32_t rect_br)
{
    uint32_t state[32] = { 0 };
    size_t word = 0;
    unsigned int i;

    memset(commands, 0, GPU2D_DRAW2D_BLIT_COMMAND_SIZE);
    state[0] = src;
    state[1] = src_stride;
    state[3] = src_config;
    state[4] = src_origin;
    state[10] = dest;
    state[11] = dest_stride;
    state[13] = dest_config;
    state[23] = rop;
    state[24] = clip_tl;
    state[25] = clip_br;

    stl_le_p(commands + word++ * 4,
             (1U << 27) | (ARRAY_SIZE(state) << 16) |
             (0x1200U / sizeof(uint32_t)));
    for (i = 0; i < ARRAY_SIZE(state); i++) {
        stl_le_p(commands + word++ * 4, state[i]);
    }
    word = (word + 1) & ~1U;
    stl_le_p(commands + word++ * 4, (4U << 27) | (1U << 8));
    word = (word + 1) & ~1U;
    stl_le_p(commands + word++ * 4, rect_tl);
    stl_le_p(commands + word++ * 4, rect_br);
    stl_le_p(commands + word++ * 4, 2U << 27);
    word = (word + 1) & ~1U;
    return word * sizeof(uint32_t);
}

static size_t gpu_build_draw2d_bitblt_key(uint8_t *commands, uint32_t src,
                                         uint32_t src_stride,
                                         uint32_t src_format,
                                         uint32_t src_origin,
                                         uint32_t source_key_low,
                                         uint32_t source_key_high,
                                         uint32_t dest,
                                         uint32_t dest_stride,
                                         uint32_t dest_config, uint32_t rop,
                                         uint32_t clip_tl, uint32_t clip_br,
                                         uint32_t rect_tl, uint32_t rect_br)
{
    const size_t draw_offset = 34 * sizeof(uint32_t);
    size_t size = gpu_build_draw2d_bitblt(commands, src, src_stride,
        src_format, src_origin, dest, dest_stride, dest_config,
        rop, clip_tl, clip_br, rect_tl, rect_br);

    stl_le_p(commands + sizeof(uint32_t) * (1 + 6), source_key_low);
    memmove(commands + draw_offset + 4 * sizeof(uint32_t),
            commands + draw_offset, size - draw_offset);
    stl_le_p(commands + draw_offset,
             (1U << 27) | (3U << 16) | (0x12d4U / sizeof(uint32_t)));
    stl_le_p(commands + draw_offset + sizeof(uint32_t), 2);
    stl_le_p(commands + draw_offset + 2 * sizeof(uint32_t), 0);
    stl_le_p(commands + draw_offset + 3 * sizeof(uint32_t), source_key_high);
    return size + 4 * sizeof(uint32_t);
}

static size_t gpu_build_draw2d_bitblt_dest_key(
    uint8_t *commands, uint32_t src, uint32_t src_stride,
    uint32_t src_format, uint32_t src_origin, uint32_t dest_color_key,
    uint32_t dest_color_key_high, uint32_t pe_transparency, uint32_t dest,
    uint32_t dest_stride, uint32_t dest_config, uint32_t rop,
    uint32_t clip_tl, uint32_t clip_br, uint32_t rect_tl, uint32_t rect_br)
{
    const size_t draw_offset = 34 * sizeof(uint32_t);
    size_t size;

    memset(commands, 0, GPU2D_DRAW2D_KEY_COMMAND_SIZE);
    size = gpu_build_draw2d_bitblt(commands, src, src_stride, src_format,
        src_origin, dest, dest_stride, dest_config, rop, clip_tl, clip_br,
        rect_tl, rect_br);
    memmove(commands + draw_offset + 6 * sizeof(uint32_t),
            commands + draw_offset, size - draw_offset);
    stl_le_p(commands + draw_offset,
             (1U << 27) | (1U << 16) |
             (0x12c4U / sizeof(uint32_t)));
    stl_le_p(commands + draw_offset + sizeof(uint32_t), dest_color_key);
    stl_le_p(commands + draw_offset + 2 * sizeof(uint32_t),
             (1U << 27) | (1U << 16) |
             (0x12e0U / sizeof(uint32_t)));
    stl_le_p(commands + draw_offset + 3 * sizeof(uint32_t),
             dest_color_key_high);
    stl_le_p(commands + draw_offset + 4 * sizeof(uint32_t),
             (1U << 27) | (1U << 16) |
             (0x12d4U / sizeof(uint32_t)));
    stl_le_p(commands + draw_offset + 5 * sizeof(uint32_t), pe_transparency);
    return size + 6 * sizeof(uint32_t);
}

static size_t gpu_build_draw2d_bitblt_both_keys(
    uint8_t *commands, uint32_t src, uint32_t src_stride,
    uint32_t src_format, uint32_t src_origin, uint32_t source_key_low,
    uint32_t source_key_high, uint32_t dest_color_key,
    uint32_t dest_color_key_high, uint32_t dest, uint32_t dest_stride,
    uint32_t dest_config, uint32_t rop, uint32_t clip_tl, uint32_t clip_br,
    uint32_t rect_tl, uint32_t rect_br)
{
    const size_t draw_offset = 34 * sizeof(uint32_t);
    const uint32_t transparency = (2U << 8) | 2U;
    size_t size = gpu_build_draw2d_bitblt(commands, src, src_stride,
        src_format, src_origin, dest, dest_stride, dest_config, rop,
        clip_tl, clip_br, rect_tl, rect_br);

    stl_le_p(commands + sizeof(uint32_t) * (1 + 6), source_key_low);
    memmove(commands + draw_offset + 8 * sizeof(uint32_t),
            commands + draw_offset, size - draw_offset);
    stl_le_p(commands + draw_offset,
             (1U << 27) | (3U << 16) |
             (0x12d4U / sizeof(uint32_t)));
    stl_le_p(commands + draw_offset + sizeof(uint32_t), transparency);
    stl_le_p(commands + draw_offset + 2 * sizeof(uint32_t), 0);
    stl_le_p(commands + draw_offset + 3 * sizeof(uint32_t),
             source_key_high);
    stl_le_p(commands + draw_offset + 4 * sizeof(uint32_t),
             (1U << 27) | (1U << 16) |
             (0x12c4U / sizeof(uint32_t)));
    stl_le_p(commands + draw_offset + 5 * sizeof(uint32_t), dest_color_key);
    stl_le_p(commands + draw_offset + 6 * sizeof(uint32_t),
             (1U << 27) | (1U << 16) |
             (0x12e0U / sizeof(uint32_t)));
    stl_le_p(commands + draw_offset + 7 * sizeof(uint32_t),
             dest_color_key_high);
    return size + 8 * sizeof(uint32_t);
}

static void gpu_submit_commands(QTestState *qts, uint64_t command_address,
                                const uint8_t *commands, size_t command_size)
{
    qtest_memwrite(qts, command_address, commands, command_size);
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, command_address);
    qtest_writel(qts, GPU2D_FE_CONTROL,
                 (1U << 16) | (command_size / 8));
}

static size_t gpu_build_gc880_mmu_bootstrap(uint8_t *commands,
                                             uint32_t mtlb_configuration,
                                             uint32_t safe_address,
                                             uint32_t semaphore_token)
{
    uint32_t words[] = {
        (1U << 27) | (1U << 16) | 0x61,
        mtlb_configuration,
        (1U << 27) | (1U << 16) | 0x60,
        safe_address,
        (1U << 27) | (1U << 16) | 0x0e02,
        semaphore_token,
        9U << 27,
        (7U << 8) | 1U,
        2U << 27,
        0,
    };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(words); i++) {
        stl_le_p(commands + i * sizeof(uint32_t), words[i]);
    }
    return sizeof(words);
}

static void test_came_xts7_gpu_3d_fe_captured_startup(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[64] = { 0 };
    const uint32_t command_address = RAM_BASE + 0x1000;
    uint32_t words[] = {
        (8U << 27) | 6U, command_address + 0x10,
        (8U << 27) | 2U, command_address,
        (1U << 27) | (1U << 16) | 0x594U, 1,
        (1U << 27) | (1U << 16) | 0x0e02U, 0x701,
        9U << 27, 0x705,
        2U << 27, 0,
        (8U << 27) | 2U, command_address + 0x28,
    };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(words); i++) {
        stl_le_p(commands + i * sizeof(uint32_t), words[i]);
    }
    qtest_memwrite(qts, command_address, commands, sizeof(commands));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_address);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 2U);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1650), ==, 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_SEMAPHORE_TOKEN), ==, 0x701);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + 0x30);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1650), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void gpu_submit_gc880_commands(QTestState *qts,
                                      uint64_t command_address,
                                      const uint8_t *commands,
                                      size_t command_size)
{
    qtest_memwrite(qts, command_address, commands, command_size);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_address);
    qtest_writel(qts, GPU3D_FE_CONTROL,
                 (1U << 16) | (command_size / 8));
}

static size_t gpu_append_gc880_load_state(uint8_t *commands, size_t offset,
                                          uint16_t state_index,
                                          unsigned int count, bool fixedpoint,
                                          const uint32_t *values)
{
    uint32_t header = (1U << 27) | ((count & 0x3ff) << 16) | state_index;

    if (fixedpoint) {
        header |= 1U << 26;
    }
    stl_le_p(commands + offset, header);
    for (unsigned int i = 0; i < count; i++) {
        stl_le_p(commands + offset + 4 + i * 4, values[i]);
    }
    offset += (count + 1) * 4;
    if ((offset / 4) & 1) {
        stl_le_p(commands + offset, 0xdeaddead);
        offset += 4;
    }
    return offset;
}

static size_t gpu_build_pixel_event(uint8_t *commands, uint32_t event,
                                    uint32_t delay_state_value);

static void test_came_xts7_gpu_3d_fe_terminal_state(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    uint32_t state = 0;
    uint8_t commands[32] = { 0 };
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xffff, 1, false, &state);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Only the captured zero write is accepted at the terminal state offset. */
    qtest_system_reset(qts);
    state = 1;
    memset(commands, 0, sizeof(commands));
    command_size = 0;
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xffff, 1, false, &state);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_captured_logic_depth_mask(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    uint32_t logic_op = 0x000e430c;
    uint32_t depth_mask = 0xff4fffff;
    uint8_t commands[64] = { 0 };
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x14a4 / 4, 1, false,
                                                &logic_op);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x14a4 / 4, 1, false,
                                                &depth_mask);
    command_size += gpu_build_pixel_event(commands + command_size, 29, 0);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a4), ==,
                    0x0000030c);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a4) & 0xf, ==,
                    0xc);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a4) & 0x300,
                    ==, 0x300);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    depth_mask = 0xff4ffffe;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x14a4 / 4,
                                                1, false, &depth_mask);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_captured_hdepth_control(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    uint32_t hdepth_control = 0x00001000;
    uint8_t commands[40] = { 0 };
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e20 / 4, 1, false,
                                                &hdepth_control);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0e20), ==,
                    hdepth_control);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    hdepth_control = 0;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0e20 / 4,
                                                1, false, &hdepth_control);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0e20), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    hdepth_control = 0x00007001;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0e20 / 4,
                                                1, false, &hdepth_control);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    hdepth_control = 0x00001001;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0e20 / 4,
                                                1, false, &hdepth_control);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_captured_viewport_scale_z(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    uint32_t scale_z = 0x3f800000;
    uint8_t commands[40] = { 0 };
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0a08 / 4, 1, false,
                                                &scale_z);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a08), ==,
                    scale_z);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    scale_z = 0;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0a08 / 4,
                                                1, false, &scale_z);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a08), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    scale_z = 0x3f800001;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0a08 / 4,
                                                1, false, &scale_z);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_captured_line_width(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    uint32_t line_width = 0x3f000000;
    uint8_t commands[40] = { 0 };
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a18), ==, 0);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0a18 / 4, 1, false,
                                                &line_width);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a18), ==,
                    line_width);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    line_width = 0;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0a18 / 4,
                                                1, false, &line_width);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a18), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    line_width = 0x3f000001;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0a18 / 4,
                                                1, false, &line_width);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a18), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_captured_pa_config_and_wide_line_widths(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    uint32_t pa_setup[] = { 0x20412000, 0x3f000000, 0x3f000000 };
    uint8_t commands[40] = { 0 };
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a34), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a38), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a3c), ==, 0);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0a34 / 4, 3, false,
                                                pa_setup);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a34), ==,
                    pa_setup[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a38), ==,
                    pa_setup[1]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a3c), ==,
                    pa_setup[2]);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a34), ==, 0);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    pa_setup[0] = 0;
    pa_setup[1] = 0;
    pa_setup[2] = 0;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0a38 / 4,
                                                1, false, &pa_setup[1]);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a38), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a3c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    pa_setup[0] = 0x20412000;
    pa_setup[1] = 0x3f000000;
    pa_setup[2] = 0x3f000001;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0a38 / 4,
                                                1, false, &pa_setup[2]);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a38), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a3c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    pa_setup[0] = 0x20412001;
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0a34 / 4,
                                                1, false, &pa_setup[0]);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a34), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_color_auto_disable_count(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    uint32_t state[] = { 0, 0x0000a000 };
    uint8_t commands[40] = { 0 };
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1674), ==, 0);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1674 / 4, 1, false,
                                                &state[0]);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1674 / 4, 1, false,
                                                &state[1]);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1674), ==,
                    0x0000a000);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1674), ==, 0);
    state[0] = 0x0000a001;
    command_size = 0;
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1674 / 4, 1, false,
                                                &state[0]);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_draw_instanced_fe(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t color_tile[] = { 0x2c880000, 0x2c600000, 0 };
    const uint32_t depth_tile[] = { 0x2c882800, 0x2c895000,
                                    0xffffff00 };
    const uint32_t color_mem_config = 0x22;
    const uint32_t depth_mem_config = 0x63;
    uint8_t commands[96] = { 0 };
    size_t command_size;
    QTestState *qts;
    int fd;

    fd = g_file_open_tmp("came-xts7-gpu-draw-instanced-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d guest_errors "
                      "-trace enable=imx6_gpu_draw_instanced "
                      "-trace file=%s", trace_path);
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

    /* Captured color and depth tile state precedes this draw in the FDR. */
    command_size = gpu_append_gc880_load_state(commands, 0,
                                                0x1658 / 4, 3, false,
                                                color_tile);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1654 / 4, 1, false,
                                                &color_mem_config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1664 / 4, 3, false,
                                                depth_tile);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1654 / 4, 1, false,
                                                &depth_mem_config);
    /* Captured indexed triangle packet: one instance, six vertices. */
    stl_le_p(commands + command_size, 0x60140001);
    stl_le_p(commands + command_size + 4, 6);
    stl_le_p(commands + command_size + 8, 0);
    stl_le_p(commands + command_size + 12,
             0x25fdec01); /* captured alignment word */
    command_size += 16;
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1658), ==,
                    color_tile[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x165c), ==,
                    color_tile[1]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1660), ==,
                    color_tile[2]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1664), ==,
                    depth_tile[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1668), ==,
                    depth_tile[1]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x166c), ==,
                    depth_tile[2]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1654), ==,
                    depth_mem_config);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1654), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1658), ==, 0);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, 0x60140001);
    /* Triangle vertex count must be divisible by three. */
    stl_le_p(commands + 4, 5);
    stl_le_p(commands + 8, 0);
    command_size = 16;
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, 0x60160001);
    stl_le_p(commands + 4, 4);
    stl_le_p(commands + 8, 0);
    command_size = 16;
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "DRAW_INSTANCED instances 1 vertices 6 start 0"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static size_t gpu_build_pixel_event(uint8_t *commands, uint32_t event,
                                    uint32_t delay_state_value);

static bool gpu_frame695_stride8_mode;
static bool gpu_frame695_captured_depth_mode;
static bool gpu_frame695_captured_viewport_xy_mode;
static bool gpu_frame695_captured_viewport_xy_offset_mode;
static bool gpu_frame695_scissor_test_mode;
static uint32_t gpu_frame695_scissor_test_right;
static uint32_t gpu_frame695_scissor_test_bottom;
static uint32_t gpu_frame695_test_clip_right;
static uint32_t gpu_frame695_test_clip_bottom;
static uint32_t gpu_frame695_pa_zero_setup_6_value;
static bool gpu_frame695_triangle_fan_mode;
static bool gpu_frame695_vertex_reuse_mode;
static bool gpu_frame695_pixel_uniform_mode;
static bool gpu_frame695_linear_color_target_mode;
static bool gpu_frame695_depth_disabled_mode;
static bool gpu_frame695_captured_hdepth_control_mode;
static bool gpu_frame695_captured_pa_config_mode;
static bool gpu_frame695_captured_input_count_mode;
static bool gpu_frame695_captured_temp_count_mode;
static bool gpu_frame695_captured_vertex_elements_mode;

static void test_came_xts7_gpu_frame695_replay(void)
{
    enum {
        TARGET_WORDS = 0x280000 / sizeof(uint32_t),
        TARGET_BYTES = 0x280000,
        DEPTH_WORDS = TARGET_WORDS,
        RESOLVE_WIDTH = 1024, RESOLVE_HEIGHT = 600,
        RESOLVE_BYTES = RESOLVE_WIDTH * RESOLVE_HEIGHT * 4,
        INSERTED_STATE_WORDS = 32,
        ROI_X = 332, ROI_Y = 220, ROI_WIDTH = 360, ROI_HEIGHT = 160,
        ROI_RGB_BYTES = ROI_WIDTH * ROI_HEIGHT * 3,
    };
    const uint32_t blue = 0xff0089ff;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t resolve_dest = 0x26a58000;
    g_autofree gchar *command_path = g_test_build_filename(
        G_TEST_DIST, "vivante-frame695", "command.bin", NULL);
    g_autofree gchar *before_path = g_test_build_filename(
        G_TEST_DIST, "vivante-frame695", "center-before.rgb", NULL);
    g_autofree gchar *after_path = g_test_build_filename(
        G_TEST_DIST, "vivante-frame695", "center-after.rgb", NULL);
    g_autofree gchar *trace_path = NULL;
    gchar *commands, *before, *after, *trace;
    gsize command_size, before_size, after_size;
    uint32_t *target = g_new(uint32_t, TARGET_WORDS);
    g_autofree uint32_t *target_initial = g_new(uint32_t, TARGET_WORDS);
    uint32_t *color_decoy = g_new(uint32_t, TARGET_WORDS);
    uint32_t *depth_target = g_new(uint32_t, DEPTH_WORDS);
    uint32_t *depth_decoy = g_new(uint32_t, DEPTH_WORDS);
    g_autofree uint8_t *resolved = g_malloc(RESOLVE_BYTES);
    size_t draws[] = { 1244, 1384 };
    size_t inserted_state_words = INSERTED_STATE_WORDS;
    size_t changed = 0, changed_surface_words = 0;
    size_t captured_temp_count_writes = 0;
    size_t changed_scissor_inside = 0, changed_scissor_outside = 0;
    size_t changed_depth_samples = 0, error_sum = 0;
    size_t changed_scissor_depth_inside = 0;
    size_t changed_scissor_depth_outside = 0;
    size_t budget_events = 0;
    size_t budget_draw_rejections = 0;
    uint32_t logic_sample_x = 0, logic_sample_y = 0;
    uint32_t max_error = 0;
    uint32_t max_error_x = 0, max_error_y = 0;
    size_t max_error_channel = 0;
    uint8_t max_error_actual = 0, max_error_expected = 0;
    const char *rejected_stage;
    QTestState *qts;
    int trace_fd;

    trace_fd = g_file_open_tmp("came-xts7-gpu-frame695-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 512M -display none "
                      "-d guest_errors "
                      "-trace enable=imx6_gpu_draw_instanced "
                      "-trace enable=imx6_gpu_render_draw_reject "
                      "-trace enable=imx6_gpu_render_raster_reject "
                      "-trace enable=imx6_gpu_render_work_budget "
                      "-trace enable=imx6_gpu_render_shader_budget_reject "
                      "-trace enable=imx6_gpu_render_ts_color "
                      "-trace enable=imx6_gpu_render_draw_input "
                      "-trace enable=imx6_gpu_render_draw_stream_capture "
                      "-trace enable=imx6_gpu_render_vertex_reuse "
                      "-trace file=%s", trace_path);
    qtest_writel(qts, ANATOP_PLL_USB1,
                 (qtest_readl(qts, ANATOP_PLL_USB1) & ~(1U << 16)) |
                 (1U << 12));
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | 1U);
    uint32_t cbcmr = qtest_readl(qts, CCM_CBCMR);
    cbcmr &= ~((3U << 8) | (7U << 29) | (3U << 4) | (7U << 26));
    cbcmr |= (2U << 8) | (2U << 4);
    qtest_writel(qts, CCM_CBCMR, cbcmr);
    qtest_writel(qts, CCM_CCGR1,
                 qtest_readl(qts, CCM_CCGR1) | (3U << 26));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), >, 0);
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_INPUT_CLOCK_QOM_PATH), >, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 1);
    for (size_t i = 0; i < TARGET_WORDS; i++) {
        stl_le_p((uint8_t *)target + i * sizeof(*target), blue);
        stl_le_p((uint8_t *)color_decoy + i * sizeof(*color_decoy), blue);
    }
    for (size_t i = 0; i < DEPTH_WORDS; i++) {
        stl_le_p((uint8_t *)depth_target + i * sizeof(*depth_target),
                 0xffffff00);
        stl_le_p((uint8_t *)depth_decoy + i * sizeof(*depth_decoy),
                 0xffffff00);
    }
    g_assert_true(g_file_get_contents(before_path, &before, &before_size,
                                      NULL));
    g_assert_cmpuint(before_size, ==, ROI_RGB_BYTES);
    g_assert_true(g_file_get_contents(after_path, &after, &after_size, NULL));
    g_assert_cmpuint(after_size, ==, ROI_RGB_BYTES);
    if (!gpu_frame695_triangle_fan_mode) {
        for (uint32_t y = 0; y < ROI_HEIGHT; y++) {
            for (uint32_t x = 0; x < ROI_WIDTH; x++) {
                size_t rgb = ((size_t)y * ROI_WIDTH + x) * 3;
                uint32_t tx = ROI_X + x, ty = ROI_Y + y;
                uint32_t lx = (tx >> 2) & 15, ly = (ty >> 2) & 15;
                uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                    ((ly & 2) << 1) | ((lx & 2) << 2) |
                    ((lx & 4) << 2) | ((lx & 8) << 2) |
                    ((ly & 4) << 4) | ((ly & 8) << 4);
                size_t supertile = (size_t)(ty >> 6) * 16 + (tx >> 6);
                size_t pixel = gpu_frame695_linear_color_target_mode ?
                    (size_t)ty * 1024 + tx :
                    supertile * 4096 + tile * 16 +
                    (ty & 3) * 4 + (tx & 3);
                stl_le_p((uint8_t *)target + pixel * sizeof(*target),
                         0xff000000 |
                    ((uint32_t)(uint8_t)before[rgb] << 16) |
                    ((uint32_t)(uint8_t)before[rgb + 1] << 8) |
                    (uint8_t)before[rgb + 2]);
            }
        }
    }
    memcpy(target_initial, target, TARGET_BYTES);
    qtest_memwrite(qts, 0x2d000000, (const uint8_t *)depth_target,
                   TARGET_WORDS * sizeof(*depth_target));
    qtest_memwrite(qts, 0x2e400000, (const uint8_t *)depth_decoy,
                   TARGET_WORDS * sizeof(*depth_decoy));
    qtest_memwrite(qts, 0x2c600000, (const uint8_t *)color_decoy,
                   TARGET_WORDS * sizeof(*color_decoy));
    qtest_memwrite(qts, 0x2c880000, (const uint8_t *)target,
                   TARGET_WORDS * sizeof(*target));
    qtest_writel(qts, 0x2cb00000, 0x5a5aa5a5);
    qtest_writel(qts, 0x2f000000, 0x5a5aa5a5);
    qtest_writel(qts, resolve_dest - 4, 0xa55a3cc3);
    qtest_writel(qts, resolve_dest + RESOLVE_BYTES, 0xc33c5aa5);
    const struct {
        const char *name;
        uint64_t captured_address;
        uint64_t test_address;
    } fixtures[] = {
        { "label-atlas.bin", 0x2d0dd780, 0x240dd780 },
        { "label-stream-index.bin", 0x2c88e6f8, 0x2488e6f8 },
        { "dots-vertices.bin", 0x2c885f98, 0x24885f98 },
        { "dots-indices.bin", 0x2c88f780, 0x2488f780 },
    };
    gsize fixture_sizes[ARRAY_SIZE(fixtures)];
    for (size_t i = 0; i < ARRAY_SIZE(fixtures); i++) {
        g_autofree gchar *path = g_test_build_filename(
            G_TEST_DIST, "vivante-frame695", fixtures[i].name, NULL);
        gchar *data;
        gsize size;

        g_assert_true(g_file_get_contents(path, &data, &size, NULL));
        fixture_sizes[i] = size;
        qtest_memwrite(qts, fixtures[i].test_address, (const uint8_t *)data,
                       size);
        g_free(data);
    }
    g_assert_true(g_file_get_contents(command_path, &commands,
                                      &command_size, NULL));
    g_assert_cmpuint(command_size, ==, 1386 * sizeof(uint32_t));
    size_t captured_pa_config_writes = 0;
    size_t captured_input_count_writes = 0;
    for (size_t word = 0; word < command_size / sizeof(uint32_t); word++) {
        uint8_t *data = (uint8_t *)commands + word * sizeof(uint32_t);
        uint32_t value = ldl_le_p(data);

        if (gpu_frame695_captured_input_count_mode && word > 0 &&
            value == 0x00000103 &&
            ldl_le_p(data - sizeof(uint32_t)) == 0x08030202) {
            stl_le_p(data, 0x00000102);
            value = 0x00000102;
            captured_input_count_writes++;
        }

        if (gpu_frame695_captured_temp_count_mode && word > 1 &&
            value == 4 &&
            ldl_le_p(data - sizeof(uint32_t)) == 0x00000102 &&
            ldl_le_p(data - 2 * sizeof(uint32_t)) == 0x08030202) {
            stl_le_p(data, 2);
            value = 2;
            captured_temp_count_writes++;
        }

        if (gpu_frame695_captured_pa_config_mode && word > 0 &&
            value == 0x00412000 &&
            ldl_le_p(data - sizeof(uint32_t)) == 0x0801028d) {
            stl_le_p(data, 0x20412000);
            value = 0x20412000;
            captured_pa_config_writes++;
        }

        if (gpu_frame695_linear_color_target_mode &&
            (value == 0x06110f10 || value == 0x06100f10)) {
            stl_le_p(data, 0x06010f10);
            value = 0x06010f10;
        }

        for (size_t i = 0; i < ARRAY_SIZE(fixtures); i++) {
            if (value >= fixtures[i].captured_address &&
                value - fixtures[i].captured_address < fixture_sizes[i]) {
                stl_le_p(data, fixtures[i].test_address +
                         value - fixtures[i].captured_address);
                break;
            }
        }
    }
    if (gpu_frame695_captured_pa_config_mode) {
        g_assert_cmpuint(captured_pa_config_writes, ==, 6);
    }
    if (gpu_frame695_captured_input_count_mode) {
        g_assert_cmpuint(captured_input_count_writes, ==, 6);
    }
    if (gpu_frame695_captured_temp_count_mode) {
        g_assert_cmpuint(captured_temp_count_writes, ==, 6);
    }
    /* Replay the UI's two-word FE context and first VS input route. */
    g_assert_cmphex(ldl_le_p((uint8_t *)commands + 148 * 4), ==,
                    0x08030180);
    g_assert_cmphex(ldl_le_p((uint8_t *)commands + 152 * 4), ==,
                    0x08010208);
    /* count 2 still occupies four words including the alignment word. */
    stl_le_p((uint8_t *)commands + 148 * 4, 0x08020180);
    stl_le_p((uint8_t *)commands + 149 * 4, 0x08002088);
    stl_le_p((uint8_t *)commands + 150 * 4, 0x08002188);
    stl_le_p((uint8_t *)commands + 151 * 4, 0);
    stl_le_p((uint8_t *)commands + 153 * 4, 0x00000001);
    /* Exercise the target's four-word restore form with its indexed draw. */
    g_assert_cmphex(ldl_le_p((uint8_t *)commands + 162 * 4), ==,
                    0x08020191);
    g_assert_cmphex(ldl_le_p((uint8_t *)commands + 163 * 4), ==,
                    0x2c88c200);
    g_assert_cmphex(ldl_le_p((uint8_t *)commands + 164 * 4), ==, 1);
    commands = g_realloc(commands, command_size + 2 * sizeof(uint32_t));
    memmove((uint8_t *)commands + 165 * 4 + 2 * sizeof(uint32_t),
            (uint8_t *)commands + 165 * 4,
            command_size - 165 * 4);
    stl_le_p((uint8_t *)commands + 162 * 4, 0x08040191);
    stl_le_p((uint8_t *)commands + 165 * 4, 0);
    stl_le_p((uint8_t *)commands + 166 * 4, 0);
    command_size += 2 * sizeof(uint32_t);
    {
        if (gpu_frame695_stride8_mode) {
            const size_t stream_control_words[] = { 1188, 1286 };

            for (size_t i = 0; i < ARRAY_SIZE(stream_control_words); i++) {
                size_t word = stream_control_words[i];

                g_assert_cmphex(ldl_le_p((uint8_t *)commands + word * 4),
                                ==, 0x080201a8);
                /* Execute the target's captured 8-byte vertex strides. */
                stl_le_p((uint8_t *)commands + (word + 1) * 4, 8);
                stl_le_p((uint8_t *)commands + (word + 2) * 4, 8);
            }
        } else {
            enum { STREAM_SETUP_WORD = 1282, OLD_SETUP_WORDS = 8,
                   NEW_SETUP_WORDS = 18 };
            uint32_t stream_setup[16] = { 0 };
            size_t tail_offset = (STREAM_SETUP_WORD + OLD_SETUP_WORDS) * 4;

            g_assert_cmphex(ldl_le_p((uint8_t *)commands +
                                     STREAM_SETUP_WORD * 4), ==,
                            0x080201a0);
            g_assert_cmphex(ldl_le_p((uint8_t *)commands +
                                     (STREAM_SETUP_WORD + 4) * 4), ==,
                            0x080201a8);
            stream_setup[0] = ldl_le_p((uint8_t *)commands +
                                       (STREAM_SETUP_WORD + 1) * 4);
            stream_setup[1] = ldl_le_p((uint8_t *)commands +
                                       (STREAM_SETUP_WORD + 2) * 4);
            stream_setup[8] = ldl_le_p((uint8_t *)commands +
                                       (STREAM_SETUP_WORD + 5) * 4);
            stream_setup[9] = ldl_le_p((uint8_t *)commands +
                                       (STREAM_SETUP_WORD + 6) * 4);
            commands = g_realloc(commands, command_size +
                                 (NEW_SETUP_WORDS - OLD_SETUP_WORDS) * 4);
            memmove((uint8_t *)commands +
                    (STREAM_SETUP_WORD + NEW_SETUP_WORDS) * 4,
                    (uint8_t *)commands + tail_offset,
                    command_size - tail_offset);
            stl_le_p((uint8_t *)commands + STREAM_SETUP_WORD * 4,
                     0x081001a0);
            for (size_t i = 0; i < ARRAY_SIZE(stream_setup); i++) {
                stl_le_p((uint8_t *)commands +
                         (STREAM_SETUP_WORD + 1 + i) * 4, stream_setup[i]);
            }
            stl_le_p((uint8_t *)commands +
                     (STREAM_SETUP_WORD + 17) * 4, 0);
            command_size += (NEW_SETUP_WORDS - OLD_SETUP_WORDS) * 4;
            draws[1] += NEW_SETUP_WORDS - OLD_SETUP_WORDS;
        }
    }
    if (gpu_frame695_captured_vertex_elements_mode) {
        static const uint32_t captured_elements[] = {
            0x08002008, 0x0c088001, 0x140c2088, 0x04001188,
        };
        size_t layout_word = 0;
        bool found_layout = false;

        for (size_t word = 0; word + 3 < command_size / 4; word++) {
            uint8_t *layout = (uint8_t *)commands + word * 4;

            if (ldl_le_p(layout) == 0x08020180 &&
                ldl_le_p(layout + 4) == 0x08002088 &&
                ldl_le_p(layout + 8) == 0x08002188 &&
                ldl_le_p(layout + 12) == 0) {
                layout_word = word;
                found_layout = true;
                break;
            }
        }
        g_assert_true(found_layout);
        commands = g_realloc(commands, command_size + 2 * sizeof(uint32_t));
        memmove((uint8_t *)commands + (layout_word + 6) * sizeof(uint32_t),
                (uint8_t *)commands + (layout_word + 4) * sizeof(uint32_t),
                command_size - (layout_word + 4) * sizeof(uint32_t));
        stl_le_p((uint8_t *)commands + layout_word * sizeof(uint32_t),
                 0x08040180);
        for (size_t i = 0; i < ARRAY_SIZE(captured_elements); i++) {
            stl_le_p((uint8_t *)commands + (layout_word + 1 + i) *
                     sizeof(uint32_t), captured_elements[i]);
        }
        stl_le_p((uint8_t *)commands + (layout_word + 5) * sizeof(uint32_t),
                 0);
        command_size += 2 * sizeof(uint32_t);
        draws[0] += 2;
        draws[1] += 2;
    }
    for (size_t i = 0; i + 3 < command_size / sizeof(uint32_t); i++) {
        uint8_t *command = (uint8_t *)commands + i * sizeof(uint32_t);
        bool keep = false;

        if (ldl_le_p(command) == ((1U << 27) | (1U << 16) |
                                  (0x1654 / 4)) &&
            ldl_le_p(command + sizeof(uint32_t)) == 0x63) {
            stl_le_p(command + sizeof(uint32_t), 0x61);
        }
        if (ldl_le_p(command) != 0x60140001) {
            continue;
        }
        for (size_t j = 0; j < ARRAY_SIZE(draws); j++) {
            keep |= i == draws[j];
        }
        if (!keep) {
            for (size_t j = 0; j < 4; j++) {
                stl_le_p((uint8_t *)commands +
                         (i + j) * sizeof(uint32_t), 3U << 27);
            }
        }
        i += 3;
    }
    if (gpu_frame695_triangle_fan_mode) {
        stl_le_p((uint8_t *)commands + draws[0] * 4, 0x60060001);
        stl_le_p((uint8_t *)commands + (draws[0] + 1) * 4, 4);
        stl_le_p((uint8_t *)commands + (draws[0] + 2) * 4, 0);
        stl_le_p((uint8_t *)commands + (draws[0] + 3) * 4, 0);
        for (size_t i = 0; i < 4; i++) {
            stl_le_p((uint8_t *)commands + (draws[1] + i) * 4, 3U << 27);
        }
    }
    g_assert_cmphex(ldl_le_p((uint8_t *)commands + draws[0] * 4), ==,
                    gpu_frame695_triangle_fan_mode ? 0x60060001 :
                                                     0x60140001);
    g_assert_cmphex(ldl_le_p((uint8_t *)commands + draws[1] * 4), ==,
                    gpu_frame695_triangle_fan_mode ? 3U << 27 :
                                                     0x60140001);
    /* Configure the captured render target through the guest FE stream. */
    {
        const uint32_t color_base = gpu_frame695_triangle_fan_mode ?
                                    0x2c880000 : 0x2c600000;
        const uint32_t pipe_color_base = gpu_frame695_triangle_fan_mode ?
                                         0 : 0x2c880000;
        const uint32_t color_stride = 0x00001000;
        const uint32_t color_format = 0x06100f10;
        const uint32_t logic_op_state = 0x000e430c;
        const uint32_t logic_op_mask = 0xfffffc7f;
        size_t insert_offset = draws[0] * sizeof(uint32_t);
        size_t state_size = 0;
        const uint32_t vertex_element_config = 0x11;

        const uint32_t depth_config = gpu_frame695_triangle_fan_mode ?
                                      0 :
                                      gpu_frame695_depth_disabled_mode ?
                                      0x01010710 :
                                      gpu_frame695_captured_depth_mode ?
                                      0x04011111 : 0x04011711;
        const uint32_t depth_range = 0x3f800000;
        const uint32_t depth_normalize = 0x4b7fffff;
        const uint32_t viewport_scale_z = 0x3f800000;
        const uint32_t viewport_offset_z = 0;
        const uint32_t depth_base = 0x2e400000;
        const uint32_t pipe_depth_base = 0x2d000000;
        const uint32_t depth_stride = 0x1000;
        const uint32_t color_tile_state[] = { 0x2dc00000, 0x2c880000, 0 };
        const uint32_t w_clip_limit = 0x3dcccccd;
        const uint32_t viewport_scale_xy[] = { 0x01b98000, 0x00368000 };
        const uint32_t viewport_scale_xy_offset[] = {
            0x00c50000, 0x007f8000,
        };
        const uint32_t viewport_offset_xy[] = { 0x00c50000, 0x007f8000 };
        const uint32_t pa_zero_setup_6 =
            gpu_frame695_pa_zero_setup_6_value;
        size_t state_bytes = 128;

        if (gpu_frame695_triangle_fan_mode) {
            state_bytes += 8;
        }
        if (gpu_frame695_vertex_reuse_mode) {
            state_bytes += 8;
        }
        if (gpu_frame695_pixel_uniform_mode) {
            state_bytes += 88;
        }

        if (gpu_frame695_captured_viewport_xy_mode ||
            gpu_frame695_captured_viewport_xy_offset_mode) {
            state_bytes += 16;
        }
        if (gpu_frame695_captured_viewport_xy_offset_mode) {
            state_bytes += 16;
        }
        if (gpu_frame695_pa_zero_setup_6_value) {
            state_bytes += 8;
        }
        if (gpu_frame695_scissor_test_mode) {
            state_bytes += 24;
            state_bytes += 16;
        }
        if (gpu_frame695_captured_hdepth_control_mode) {
            state_bytes += 8;
        }
        commands = g_realloc(commands, command_size + state_bytes);
        memmove(commands + insert_offset + state_bytes,
                commands + insert_offset, command_size - insert_offset);
        if (gpu_frame695_triangle_fan_mode) {
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x142c / 4, 1, false, &color_format);
            inserted_state_words += 2;
        }
        if (gpu_frame695_vertex_reuse_mode) {
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x3814 / 4, 1, false, &vertex_element_config);
            inserted_state_words += 2;
        }
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1430 / 4, 1, false, &color_base);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1434 / 4, 1, false, &color_stride);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1460 / 4, 1, false, &pipe_color_base);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x14a4 / 4, 1, false, &logic_op_state);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x14a4 / 4, 1, false, &logic_op_mask);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1400 / 4, 1, false, &depth_config);
        if (gpu_frame695_captured_hdepth_control_mode) {
            const uint32_t hdepth_control = 0x00007000;

            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x0e20 / 4, 1, false, &hdepth_control);
            inserted_state_words += 2;
        }
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1408 / 4, 1, false, &depth_range);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x140c / 4, 1, false, &depth_normalize);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1410 / 4, 1, false, &depth_base);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1414 / 4, 1, false, &depth_stride);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1480 / 4, 1, false, &pipe_depth_base);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x0a08 / 4, 1, false, &viewport_scale_z);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x0a14 / 4, 1, false, &viewport_offset_z);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x0a2c / 4, 1, false, &w_clip_limit);
        state_size = gpu_append_gc880_load_state(
            (uint8_t *)commands + insert_offset, state_size,
            0x1658 / 4, 3, false, color_tile_state);
        if (gpu_frame695_captured_viewport_xy_mode ||
            gpu_frame695_captured_viewport_xy_offset_mode) {
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x0a00 / 4, 2, true,
                gpu_frame695_captured_viewport_xy_offset_mode ?
                viewport_scale_xy_offset : viewport_scale_xy);
            inserted_state_words += 4;
        }
        if (gpu_frame695_captured_viewport_xy_offset_mode) {
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x0a0c / 4, 2, true, viewport_offset_xy);
            inserted_state_words += 4;
        }
        if (gpu_frame695_pa_zero_setup_6_value) {
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x0a80 / 4, 1, false, &pa_zero_setup_6);
            inserted_state_words += 2;
        }
        if (gpu_frame695_scissor_test_mode) {
            const uint32_t scissor[] = {
                0, 0, gpu_frame695_scissor_test_right,
                gpu_frame695_scissor_test_bottom,
            };
            const uint32_t clip[] = {
                gpu_frame695_test_clip_right,
                gpu_frame695_test_clip_bottom,
            };

            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x0c00 / 4, ARRAY_SIZE(scissor), false, scissor);
            inserted_state_words += 6;
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x0c20 / 4, ARRAY_SIZE(clip), true, clip);
            inserted_state_words += 4;
        }
        if (gpu_frame695_pixel_uniform_mode) {
            const uint32_t initial_uniform[4] = {
                0x3e800000, 0x3f000000, 0x3e800000, 0x3f800000,
            };
            const uint32_t captured_uniform = 0x3f7f667a;
            const uint32_t pixel_shader_state[4] = { 0, 0, 2, 0 };
            const uint32_t pixel_shader_range = 0x01ff01ff;
            const uint32_t pixel_shader_mov[4] = {
                9 | (1U << 12) | (0xfU << 23),
                0,
                0,
                (2U << 28) | (0xe4U << 14) | (1U << 3),
            };

            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x7000 / 4, ARRAY_SIZE(initial_uniform), false,
                initial_uniform);
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x7000 / 4, 1, false, &captured_uniform);
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x1004 / 4, ARRAY_SIZE(pixel_shader_state), false,
                pixel_shader_state);
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0x101c / 4, 1, false, &pixel_shader_range);
            state_size = gpu_append_gc880_load_state(
                (uint8_t *)commands + insert_offset, state_size,
                0xdff0 / 4, ARRAY_SIZE(pixel_shader_mov), false,
                pixel_shader_mov);
            inserted_state_words += state_size / sizeof(uint32_t);
        }
        g_assert_cmpuint(state_size, ==, state_bytes);
        command_size += state_size;
    }
    {
        uint8_t event_commands[40];
        size_t event_size = gpu_build_pixel_event(event_commands, 29, 0);

        commands = g_realloc(commands, command_size + event_size);
        memcpy((uint8_t *)commands + command_size, event_commands,
               event_size);
        command_size += event_size;
    }
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
    qtest_memwrite(qts, command_address, (const uint8_t *)commands,
                   command_size);
    qtest_writel(qts, IMX6_GPU_3D_BASE + 0x654, command_address);
    qtest_writel(qts, IMX6_GPU_3D_BASE + 0x658,
                 0x00010000 | (command_size / 8));
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x654), ==,
                    command_address);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x664), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a0), ==,
                    gpu_frame695_stride8_mode ? 8 : 0xc);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a4), ==,
                    gpu_frame695_stride8_mode ? 8 : 4);
    if (gpu_frame695_depth_disabled_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1400), ==,
                        0x01010710);
    }
    if (gpu_frame695_captured_hdepth_control_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0e20), ==,
                        0x00007000);
    }
    if (gpu_frame695_captured_pa_config_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a34), ==,
                        0x20412000);
    }
    if (gpu_frame695_captured_input_count_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0808), ==,
                        0x00000102);
    }
    if (gpu_frame695_captured_temp_count_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x080c), ==, 2);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x100c), ==, 2);
    }
    if (gpu_frame695_captured_viewport_xy_mode ||
        gpu_frame695_captured_viewport_xy_offset_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a00), ==,
                        gpu_frame695_captured_viewport_xy_offset_mode ?
                        0x00c50000 : 0x01b98000);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a04), ==,
                        gpu_frame695_captured_viewport_xy_offset_mode ?
                        0x007f8000 : 0x00368000);
    }
    if (gpu_frame695_captured_viewport_xy_offset_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a0c), ==,
                        0x00c50000);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a10), ==,
                        0x007f8000);
    }
    if (gpu_frame695_pa_zero_setup_6_value) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a80), ==,
                        gpu_frame695_pa_zero_setup_6_value);
    }
    if (gpu_frame695_scissor_test_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c00), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c04), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c08), ==,
                        gpu_frame695_scissor_test_right);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c0c), ==,
                        gpu_frame695_scissor_test_bottom);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c20), ==,
                        gpu_frame695_test_clip_right);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c24), ==,
                        gpu_frame695_test_clip_bottom);
    }
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1654), ==, 0x61);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1430), ==,
                    gpu_frame695_triangle_fan_mode ? 0x2c880000 :
                                                     0x2c600000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1460), ==,
                    gpu_frame695_triangle_fan_mode ? 0 : 0x2c880000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1434), ==,
                    0x00001000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x142c), ==,
                    gpu_frame695_linear_color_target_mode ?
                    0x06010f10 : 0x06100f10);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a4), ==, 0xc);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1480), ==,
                    0x2d000000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a2c), ==,
                    0x3dcccccd);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 1U << 29);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_memread(qts, 0x2c880000, (uint8_t *)target,
                  TARGET_WORDS * sizeof(*target));
    for (size_t i = 0; i < TARGET_WORDS; i++) {
        changed_surface_words += target[i] != target_initial[i];
    }
    if (gpu_frame695_captured_temp_count_mode) {
        /* This fixture's VS shader writes temp register 3. */
        goto frame695_cleanup;
    }
    if (gpu_frame695_pixel_uniform_mode) {
        const uint32_t expected = 0xfffe8040;
        size_t matching_uniform_pixels = 0;
        size_t uniform_pixel = SIZE_MAX;

        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x101c), ==,
                        0x01ff01ff);
        g_assert_cmphex(changed_surface_words, >, 0);
        for (size_t i = 0; i < TARGET_WORDS; i++) {
            if (target[i] == expected && target_initial[i] != expected) {
                matching_uniform_pixels++;
                uniform_pixel = MIN(uniform_pixel, i);
            }
        }
        g_test_message("pixel uniform expected=%08x matches=%zu sample=%08x",
                       expected, matching_uniform_pixels,
                       uniform_pixel == SIZE_MAX ? 0 : target[uniform_pixel]);
        g_assert_cmpuint(matching_uniform_pixels, ==, 5604);
        g_assert_cmphex(qtest_readl(qts, 0x2cb00000), ==, 0x5a5aa5a5);
        g_assert_cmphex(qtest_readl(qts, 0x2f000000), ==, 0x5a5aa5a5);
        g_test_message("fragment uniform draw changed %zu words; sample=0x%08x",
                       changed_surface_words, target[uniform_pixel]);

        qtest_system_reset(qts);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x101c), ==, 0);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        qtest_qmp_assert_success(qts, "{ 'execute': 'quit' }");
        qtest_wait_qemu(qts);
        qtest_quit(qts);
        g_free(target);
        g_free(color_decoy);
        g_free(depth_target);
        g_free(depth_decoy);
        g_free(commands);
        g_free(before);
        g_free(after);
        unlink(trace_path);
        return;
    }
    if (gpu_frame695_triangle_fan_mode) {
        size_t changed_color_decoy = 0;

        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x142c), ==,
                        0x06100f10);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1400), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a80), ==,
                        gpu_frame695_pa_zero_setup_6_value);
        g_test_message("captured triangle fan changed %zu surface words",
                       changed_surface_words);
        g_assert_cmpuint(changed_surface_words, ==, 5180);
        qtest_memread(qts, 0x2c600000, (uint8_t *)color_decoy,
                      TARGET_BYTES);
        for (size_t i = 0; i < TARGET_WORDS; i++) {
            changed_color_decoy += ldl_le_p((uint8_t *)color_decoy +
                                            i * sizeof(*color_decoy)) != blue;
        }
        g_assert_cmpuint(changed_color_decoy, ==, 0);
        g_assert_cmphex(qtest_readl(qts, 0x2cb00000), ==, 0x5a5aa5a5);
        qtest_quit(qts);
        g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
        g_assert_nonnull(strstr(
            trace, "DRAW_INSTANCED instances 1 vertices 4 start 0"));
        if (gpu_frame695_vertex_reuse_mode) {
            g_assert_nonnull(strstr(
                trace, "imx6_gpu_render_vertex_reuse"));
            g_assert_nonnull(strstr(
                trace, "enabled=1 anchor_hits=2 anchor_fetches=0"));
        }
        g_free(trace);
        g_free(target);
        g_free(color_decoy);
        g_free(depth_target);
        g_free(depth_decoy);
        g_free(commands);
        g_free(before);
        g_free(after);
        unlink(trace_path);
        return;
    }
    if (gpu_frame695_scissor_test_mode) {
        for (uint32_t y = 0; y < 640; y++) {
            for (uint32_t x = 0; x < 1024; x++) {
                uint32_t lx = (x >> 2) & 15, ly = (y >> 2) & 15;
                uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                    ((ly & 2) << 1) | ((lx & 2) << 2) |
                    ((lx & 4) << 2) | ((lx & 8) << 2) |
                    ((ly & 4) << 4) | ((ly & 8) << 4);
                size_t supertile = (size_t)(y >> 6) * 16 + (x >> 6);
                size_t pixel = supertile * 4096 + tile * 16 +
                               (y & 3) * 4 + (x & 3);

                uint64_t pixel_x = ((uint64_t)x << 16) + 0x8000;
                uint64_t pixel_y = ((uint64_t)y << 16) + 0x8000;
                if (ldl_le_p((uint8_t *)target + pixel * sizeof(*target)) !=
                    ldl_le_p((uint8_t *)target_initial +
                             pixel * sizeof(*target_initial))) {
                    if (pixel_x < gpu_frame695_scissor_test_right &&
                        pixel_y < gpu_frame695_scissor_test_bottom) {
                        changed_scissor_inside++;
                    } else {
                        changed_scissor_outside++;
                    }
                }
            }
        }
        g_assert_cmpuint(changed_scissor_inside, >, 0);
        g_assert_cmpuint(changed_scissor_outside, ==, 0);
    }
    qtest_memread(qts, 0x2d000000, (uint8_t *)depth_target,
                  TARGET_WORDS * sizeof(*depth_target));
    for (size_t i = 0; i < DEPTH_WORDS; i++) {
        changed_depth_samples +=
            ldl_le_p((uint8_t *)depth_target + i * sizeof(*depth_target)) !=
            0xffffff00;
    }
    if (gpu_frame695_scissor_test_mode) {
        for (uint32_t y = 0; y < 640; y++) {
            for (uint32_t x = 0; x < 1024; x++) {
                uint32_t lx = (x >> 2) & 15, ly = (y >> 2) & 15;
                uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                    ((ly & 2) << 1) | ((lx & 2) << 2) |
                    ((lx & 4) << 2) | ((lx & 8) << 2) |
                    ((ly & 4) << 4) | ((ly & 8) << 4);
                size_t supertile = (size_t)(y >> 6) * 16 + (x >> 6);
                size_t pixel = supertile * 4096 + tile * 16 +
                               (y & 3) * 4 + (x & 3);
                uint64_t pixel_x = ((uint64_t)x << 16) + 0x8000;
                uint64_t pixel_y = ((uint64_t)y << 16) + 0x8000;

                if (ldl_le_p((uint8_t *)depth_target +
                             pixel * sizeof(*depth_target)) != 0xffffff00) {
                    if (pixel_x < gpu_frame695_scissor_test_right &&
                        pixel_y < gpu_frame695_scissor_test_bottom) {
                        changed_scissor_depth_inside++;
                    } else {
                        changed_scissor_depth_outside++;
                    }
                }
            }
        }
        g_assert_cmpuint(changed_scissor_depth_inside, ==,
                         changed_depth_samples);
        g_assert_cmpuint(changed_scissor_depth_outside, ==, 0);
    }
    qtest_memread(qts, 0x2e400000, (uint8_t *)depth_decoy,
                  TARGET_WORDS * sizeof(*depth_decoy));
    qtest_memread(qts, 0x2c600000, (uint8_t *)color_decoy,
                  TARGET_WORDS * sizeof(*color_decoy));
    {
        size_t changed_decoy = 0;

        for (size_t i = 0; i < DEPTH_WORDS; i++) {
            changed_decoy += ldl_le_p((uint8_t *)depth_decoy +
                                      i * sizeof(*depth_decoy)) !=
                             0xffffff00;
        }
        g_test_message("pipe depth target=%08x decoy=%zu", 0x2d000000,
                       changed_decoy);
        g_assert_cmpuint(changed_decoy, ==, 0);
    }
    g_assert_cmphex(qtest_readl(qts, 0x2cb00000), ==, 0x5a5aa5a5);
    g_assert_cmphex(qtest_readl(qts, 0x2f000000), ==, 0x5a5aa5a5);
    {
        size_t changed_color_decoy = 0;

        for (size_t i = 0; i < TARGET_WORDS; i++) {
            changed_color_decoy += ldl_le_p((uint8_t *)color_decoy +
                                            i * sizeof(*color_decoy)) != blue;
        }
        g_assert_cmpuint(changed_color_decoy, ==, 0);
    }
    for (uint32_t y = 0; y < ROI_HEIGHT; y++) {
        for (uint32_t x = 0; x < ROI_WIDTH; x++) {
            size_t rgb = ((size_t)y * ROI_WIDTH + x) * 3;
            uint32_t tx = ROI_X + x, ty = ROI_Y + y;
            uint32_t lx = (tx >> 2) & 15, ly = (ty >> 2) & 15;
            uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                ((ly & 2) << 1) | ((lx & 2) << 2) |
                ((lx & 4) << 2) | ((lx & 8) << 2) |
                ((ly & 4) << 4) | ((ly & 8) << 4);
            size_t supertile = (size_t)(ty >> 6) * 16 + (tx >> 6);
            size_t pixel = gpu_frame695_linear_color_target_mode ?
                (size_t)ty * 1024 + tx :
                supertile * 4096 + tile * 16 +
                (ty & 3) * 4 + (tx & 3);
            uint32_t value = ldl_le_p((uint8_t *)target +
                                      pixel * sizeof(*target));
            uint8_t actual[] = { value >> 16, value >> 8, value };

            if (memcmp(actual, before + rgb, 3)) {
                changed++;
                if (!logic_sample_x && !logic_sample_y) {
                    logic_sample_x = tx;
                    logic_sample_y = ty;
                }
            }
            if (!gpu_frame695_stride8_mode) {
                for (size_t c = 0; c < ARRAY_SIZE(actual); c++) {
                    uint32_t err = ABS((int)actual[c] -
                                       (uint8_t)after[rgb + c]);

                    error_sum += err;
                    if (err > max_error) {
                        max_error = err;
                        max_error_x = tx;
                        max_error_y = ty;
                        max_error_channel = c;
                        max_error_actual = actual[c];
                        max_error_expected = (uint8_t)after[rgb + c];
                    }
                }
            }
        }
    }
    if (gpu_frame695_captured_depth_mode ||
        gpu_frame695_captured_viewport_xy_mode ||
        gpu_frame695_captured_viewport_xy_offset_mode ||
        gpu_frame695_scissor_test_mode ||
        gpu_frame695_depth_disabled_mode) {
        g_autofree gchar *surface_sha256 = g_compute_checksum_for_data(
            G_CHECKSUM_SHA256, (const guchar *)target,
            TARGET_WORDS * sizeof(*target));
        g_autofree gchar *depth_sha256 = g_compute_checksum_for_data(
            G_CHECKSUM_SHA256, (const guchar *)depth_target,
            DEPTH_WORDS * sizeof(*depth_target));

        g_test_message("captured viewport/depth color target=%08x "
                       "roi_changed=%zu surface_words=%zu depth=%zu "
                       "surface_sha256=%s depth_sha256=%s", 0x2c880000,
                       changed,
                       changed_surface_words, changed_depth_samples,
                       surface_sha256, depth_sha256);
        if (gpu_frame695_scissor_test_mode) {
            g_test_message("scissor test bounds %ux%u changed_inside=%zu "
                           "changed_outside=%zu depth=%zu",
                           gpu_frame695_scissor_test_right >> 16,
                           gpu_frame695_scissor_test_bottom >> 16,
                           changed_scissor_inside,
                           changed_scissor_outside,
                           changed_depth_samples);
            if (gpu_frame695_scissor_test_right != 0x018a1119) {
                g_assert_cmpuint(changed, ==, 319);
                g_assert_cmpuint(changed_surface_words, ==, 5439);
                g_assert_cmpuint(changed_depth_samples, ==, 973);
                g_assert_cmpuint(changed_scissor_inside,
                                 ==, changed_surface_words);
                g_assert_cmpstr(surface_sha256, ==,
                                "4499111b5c3aad191de0e9784240893d"
                                "983f9107d78102721733737247da1f12");
                g_assert_cmpstr(depth_sha256, ==,
                                "e2aeab0450e45b2112567e5c041ca5ce"
                                "2595c70573f684aebce30528b133b666");
            } else if (gpu_frame695_scissor_test_bottom == 0x00fe1111) {
                g_assert_cmpuint(changed_surface_words, ==, 5120);
                g_assert_cmpuint(changed_scissor_inside, ==, 5120);
                g_assert_cmpuint(changed_depth_samples, ==, 0);
                g_assert_cmpstr(surface_sha256, ==,
                                "3d283d28a235eacfa1b8be64a1b48f95"
                                "d3a6227759d567db9a069c94b642e495");
                g_assert_cmpstr(depth_sha256, ==,
                                "b334bb56091a92dbbaecb86bc9668318"
                                "a960bb27dfbaf4c499a857d73835c4ea");
            } else {
                g_assert_cmpuint(changed_surface_words, >, 0);
                g_assert_cmpuint(changed_depth_samples, >, 0);
                g_assert_cmpuint(changed_scissor_inside, ==,
                                 changed_surface_words);
            }
        } else if (gpu_frame695_captured_viewport_xy_offset_mode) {
            g_test_message("captured viewport XY scale+offset target=%08x "
                           "surface_words=%zu depth=%zu surface_sha256=%s "
                           "depth_sha256=%s", 0x2c880000,
                           changed_surface_words, changed_depth_samples,
                           surface_sha256, depth_sha256);
            g_assert_cmpuint(changed_surface_words, ==, 5490);
            g_assert_cmpuint(changed_depth_samples, ==, 845);
            g_assert_cmpstr(surface_sha256, ==,
                            "d8d40604042513d4879fc8b77d399f67"
                            "13f10240da89b44ab173cb8bc7b96d0c");
            g_assert_cmpstr(depth_sha256, ==,
                            "ee5ff5e00447b6246c983f007d58efa7"
                            "c78a26d4414a0b6362f44bf364426a43");
        } else if (gpu_frame695_captured_viewport_xy_mode) {
            g_assert_cmpuint(changed, ==, 319);
            g_assert_cmpuint(changed_depth_samples, ==, 973);
            g_assert_cmpstr(surface_sha256, ==,
                            "4499111b5c3aad191de0e9784240893d"
                            "983f9107d78102721733737247da1f12");
        } else if (gpu_frame695_depth_disabled_mode) {
            g_assert_cmpuint(changed, >, 0);
            g_assert_cmpuint(changed_depth_samples, ==, 0);
        } else {
            g_assert_cmpuint(changed, >, 0);
            g_assert_cmpuint(changed_depth_samples, >, 0);
        }
    }
    if (!gpu_frame695_captured_depth_mode && gpu_frame695_stride8_mode) {
        g_autofree gchar *surface_sha256 = g_compute_checksum_for_data(
            G_CHECKSUM_SHA256, (const guchar *)target,
            TARGET_WORDS * sizeof(*target));

        g_test_message("stride8 color target=%08x changed=%zu sample=%u,%u "
                       "surface_sha256=%s", 0x2c880000, changed,
                       logic_sample_x, logic_sample_y, surface_sha256);
        g_assert_cmpuint(changed, ==, 3919);
        g_assert_cmpstr(surface_sha256, ==,
                        "8b48288e93b1b7a8c698df1fdf022f0d"
                        "cdce392c76d789f1527ae96618c162c8");
    }
    if (!gpu_frame695_captured_depth_mode &&
        !gpu_frame695_stride8_mode) {
        g_test_message("pipe color target=%08x decoy=%08x changed=%zu "
                       "error=%zu max=%u at=%u,%u channel=%zu actual=%u "
                       "expected=%u", 0x2c880000, 0x2c600000, changed,
                       error_sum, max_error, max_error_x, max_error_y,
                       max_error_channel, max_error_actual, max_error_expected);
        if (gpu_frame695_linear_color_target_mode) {
            g_assert_cmpuint(changed, >, 0);
        } else {
            g_assert_cmpuint(changed, ==, 2318);
        }
        g_assert_cmpuint(error_sum, <=, ROI_RGB_BYTES / 20);
        g_assert_cmpuint(max_error, <=, 4);
    }
    {
        const uint32_t config = gpu_frame695_linear_color_target_mode ?
                                0x00000606 : 0x20000686;
        const uint32_t source = 0x2c880000;
        const uint32_t source_stride = gpu_frame695_linear_color_target_mode ?
                                       0x1000 : 0x80004000;
        const uint32_t dest = resolve_dest;
        const uint32_t dest_stride = 0x1000;
        const uint32_t window_size = (RESOLVE_HEIGHT << 16) |
                                     RESOLVE_WIDTH;
        const uint32_t extra_config = 0x00100000;
        const uint32_t kicker = 0xbadabeeb;
        const uint32_t clear_control = 0;
        const uint32_t dither[] = { UINT32_MAX, UINT32_MAX };
        const uint32_t cache_flush = 3;
        const uint32_t resolve_flush = 1;
        const uint32_t pipe_offset = 0;
        const uint32_t event = (1U << 5) | 29;
        uint8_t resolve_commands[160] = { 0 };
        size_t resolve_size = 0;

        qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
        qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x380c / 4, 1, false,
            &cache_flush);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1650 / 4, 1, false,
            &resolve_flush);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x380c / 4, 1, false,
            &cache_flush);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1604 / 4, 1, false, &config);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1608 / 4, 1, false, &source);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x160c / 4, 1, false,
            &source_stride);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1610 / 4, 1, false, &dest);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1614 / 4, 1, false,
            &dest_stride);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1620 / 4, 1, false,
            &window_size);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x16a0 / 4, 1, false,
            &extra_config);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1630 / 4, ARRAY_SIZE(dither),
            false, dither);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x163c / 4, 1, false,
            &clear_control);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1700 / 4, 1, false,
            &pipe_offset);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0x1600 / 4, 1, false, &kicker);
        resolve_size = gpu_append_gc880_load_state(
            resolve_commands, resolve_size, 0xe01, 1, false, &event);
        stl_le_p(resolve_commands + resolve_size, 2U << 27);
        resolve_size += 8;
        gpu_submit_gc880_commands(qts, command_address + 0x20000,
                                  resolve_commands, resolve_size);

        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        command_address + 0x20000 + resolve_size);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==,
                        config);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x160c), ==,
                        source_stride);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1610), ==,
                        dest);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1620), ==,
                        window_size);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1630), ==,
                        UINT32_MAX);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1634), ==,
                        UINT32_MAX);
        g_assert_true(qtest_get_irq(qts, 9));
        g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                        1U << 29);
        g_assert_false(qtest_get_irq(qts, 9));

        qtest_memread(qts, dest, resolved, RESOLVE_BYTES);
        for (uint32_t y = 0; y < RESOLVE_HEIGHT; y++) {
            for (uint32_t x = 0; x < RESOLVE_WIDTH; x++) {
                uint32_t lx = (x >> 2) & 15, ly = (y >> 2) & 15;
                uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                    ((ly & 2) << 1) | ((lx & 2) << 2) |
                    ((lx & 4) << 2) | ((lx & 8) << 2) |
                    ((ly & 4) << 4) | ((ly & 8) << 4);
                size_t supertile = (size_t)(y >> 6) * 16 + (x >> 6);
                size_t source_pixel = gpu_frame695_linear_color_target_mode ?
                    (size_t)y * RESOLVE_WIDTH + x :
                    supertile * 4096 + tile * 16 + (y & 3) * 4 + (x & 3);
                uint32_t input = ldl_le_p((uint8_t *)target +
                                          source_pixel * sizeof(*target));
                uint32_t expected = gpu_frame695_linear_color_target_mode ?
                    input :
                    (input & 0xff00ff00) |
                    ((input & 0x00ff0000) >> 16) |
                    ((input & 0x000000ff) << 16);
                uint32_t output = ldl_le_p(resolved +
                                  ((size_t)y * RESOLVE_WIDTH + x) * 4);

                g_assert_cmphex(output, ==, expected);
            }
        }
        g_assert_cmphex(qtest_readl(qts, dest - 4), ==, 0xa55a3cc3);
        g_assert_cmphex(qtest_readl(qts, dest + RESOLVE_BYTES), ==,
                        0xc33c5aa5);
        qtest_memread(qts, source, (uint8_t *)color_decoy, TARGET_BYTES);
        g_assert_cmpmem(color_decoy, TARGET_BYTES, target, TARGET_BYTES);
        g_assert_cmphex(qtest_readl(qts, source + TARGET_BYTES), ==,
                        0x5a5aa5a5);
        qtest_memread(qts, 0x2c600000, (uint8_t *)color_decoy, TARGET_BYTES);
        {
            size_t changed_decoy_after_resolve = 0;
            size_t first_changed_decoy = TARGET_WORDS;

            for (size_t i = 0; i < TARGET_WORDS; i++) {
                uint32_t value = ldl_le_p((uint8_t *)color_decoy + (i << 2));

                if (value != blue) {
                    changed_decoy_after_resolve++;
                    first_changed_decoy = MIN(first_changed_decoy, i);
                }
            }
            g_test_message("post-resolve color decoy changed=%zu first=%zu",
                           changed_decoy_after_resolve,
                           first_changed_decoy);
            g_assert_cmpuint(changed_decoy_after_resolve, ==, 0);
        }

        {
            const uint32_t bad_source_stride =
                gpu_frame695_linear_color_target_mode ? 0x0ffc : 0x80004004;
            uint8_t rejected[32] = { 0 };
            uint32_t dma_before = qtest_readl(qts, GPU3D_FE_DMA_ADDRESS);
            size_t rejected_size = gpu_append_gc880_load_state(
                rejected, 0, 0x160c / 4, 1, false, &bad_source_stride);

            rejected_size = gpu_append_gc880_load_state(
                rejected, rejected_size, 0x1600 / 4, 1, false, &kicker);
            rejected_size = gpu_append_gc880_load_state(
                rejected, rejected_size, 0xe01, 1, false, &event);
            stl_le_p(rejected + rejected_size, 2U << 27);
            rejected_size += 8;
            gpu_submit_gc880_commands(qts, command_address + 0x21000,
                                      rejected, rejected_size);
            g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                            dma_before);
            g_assert_false(qtest_get_irq(qts, 9));
            g_assert_cmphex(qtest_readl(qts, dest), ==,
                            ldl_le_p(resolved));
        }
        if (!gpu_frame695_linear_color_target_mode) {
            const uint32_t uncaptured_extra_config = 0;
            uint8_t rejected[32] = { 0 };
            uint32_t dma_before = qtest_readl(qts, GPU3D_FE_DMA_ADDRESS);
            size_t rejected_size = gpu_append_gc880_load_state(
                rejected, 0, 0x160c / 4, 1, false, &source_stride);

            rejected_size = gpu_append_gc880_load_state(
                rejected, rejected_size, 0x16a0 / 4, 1, false,
                &uncaptured_extra_config);

            rejected_size = gpu_append_gc880_load_state(
                rejected, rejected_size, 0x1600 / 4, 1, false, &kicker);
            rejected_size = gpu_append_gc880_load_state(
                rejected, rejected_size, 0xe01, 1, false, &event);
            stl_le_p(rejected + rejected_size, 2U << 27);
            rejected_size += 8;
            gpu_submit_gc880_commands(qts, command_address + 0x22000,
                                      rejected, rejected_size);
            g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                            dma_before);
            g_assert_false(qtest_get_irq(qts, 9));
            g_assert_cmphex(qtest_readl(qts, dest), ==,
                            ldl_le_p(resolved));
        }
        if (gpu_frame695_depth_disabled_mode) {
            const uint32_t unsupported_depth_config = 0x01010711;
            uint8_t rejected[32] = { 0 };
            uint32_t dma_before = qtest_readl(qts, GPU3D_FE_DMA_ADDRESS);
            size_t rejected_size = gpu_append_gc880_load_state(
                rejected, 0, 0x1400 / 4, 1, false,
                &unsupported_depth_config);

            stl_le_p(rejected + rejected_size, 2U << 27);
            rejected_size += 8;
            gpu_submit_gc880_commands(qts, command_address + 0x23000,
                                      rejected, rejected_size);
            g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                            dma_before);
            g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1400), ==,
                            0x01010710);
            g_assert_false(qtest_get_irq(qts, 9));
        }
    }
    if (gpu_frame695_linear_color_target_mode) {
        goto frame695_cleanup;
    }
    if (!gpu_frame695_scissor_test_mode) {
        size_t changed_depth = 0;

        for (size_t i = 0; i < DEPTH_WORDS; i++) {
            changed_depth += ldl_le_p((uint8_t *)depth_target +
                                      i * sizeof(*depth_target)) !=
                             0xffffff00;
        }
        g_assert_cmpuint(changed_depth, >, 0);
        {
            uint32_t tx = logic_sample_x, ty = logic_sample_y;
            uint32_t lx = (tx >> 2) & 15, ly = (ty >> 2) & 15;
            uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                ((ly & 2) << 1) | ((lx & 2) << 2) |
                ((lx & 4) << 2) | ((lx & 8) << 2) |
                ((ly & 4) << 4) | ((ly & 8) << 4);
            size_t supertile = (size_t)(ty >> 6) * 16 + (tx >> 6);
            size_t pixel = supertile * 4096 + tile * 16 +
                           (ty & 3) * 4 + (tx & 3);

            g_assert_cmphex(ldl_le_p((uint8_t *)depth_target +
                            pixel * sizeof(*depth_target)), !=,
                            0xffffff00);
        }
    }

    /* PE_LOGIC_OP SET writes all ones only at covered render samples. */
    {
        g_autofree gchar *set_commands = g_memdup2(commands, command_size);
        bool state_found = false;
        uint32_t tx = logic_sample_x, ty = logic_sample_y;
        uint32_t lx = (tx >> 2) & 15, ly = (ty >> 2) & 15;
        uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
            ((ly & 2) << 1) | ((lx & 2) << 2) |
            ((lx & 4) << 2) | ((lx & 8) << 2) |
            ((ly & 4) << 4) | ((ly & 8) << 4);
        size_t supertile = (size_t)(ty >> 6) * 16 + (tx >> 6);
        size_t pixel_offset = gpu_frame695_linear_color_target_mode ?
            (size_t)ty * 1024 + tx :
            supertile * 4096 + tile * 16 + (ty & 3) * 4 + (tx & 3);
        uint32_t sample;
        uint32_t expected_sample =
            gpu_frame695_captured_depth_mode ?
            ldl_le_p((uint8_t *)target + pixel_offset * sizeof(*target)) :
            UINT32_MAX;
        uint32_t outside_before = target[0], outside_after;
        size_t blend_offset = (draws[0] + inserted_state_words) *
                              sizeof(uint32_t);

        /* SET is tested with the captured blend stage disabled. */
        set_commands = g_realloc(set_commands, command_size + 8);
        memmove(set_commands + blend_offset + 8,
                set_commands + blend_offset, command_size - blend_offset);
        stl_le_p((uint8_t *)set_commands + blend_offset,
                 (1U << 27) | (1U << 16) | (0x1428 / 4));
        stl_le_p((uint8_t *)set_commands + blend_offset + 4, 0);
        command_size += 8;

        for (size_t i = 0; i + 1 < command_size / sizeof(uint32_t); i++) {
            uint8_t *command = (uint8_t *)set_commands + i * sizeof(uint32_t);

            if (ldl_le_p(command) == ((1U << 27) | (1U << 16) |
                                      (0x14a4 / 4)) &&
                ldl_le_p(command + sizeof(uint32_t)) == 0x000e430c) {
                stl_le_p(command + sizeof(uint32_t), 0x000e400f);
                state_found = true;
            }
        }
        g_assert_true(state_found);
        qtest_memwrite(qts, command_address, (const uint8_t *)set_commands,
                       command_size);
        qtest_writel(qts, IMX6_GPU_3D_BASE + 0x654, command_address);
        qtest_writel(qts, IMX6_GPU_3D_BASE + 0x658,
                     0x00010000 | (command_size / 8));
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        command_address + command_size);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a4) & 0xf,
                        ==, 0xf);
        qtest_memread(qts, 0x2c880000 +
                      pixel_offset * sizeof(*target),
                      (uint8_t *)&sample, sizeof(sample));
        g_assert_cmphex(sample, ==, expected_sample);
        qtest_memread(qts, 0x2c880000, (uint8_t *)&outside_after,
                      sizeof(outside_after));
        g_assert_cmphex(outside_after, ==, outside_before);
    }

    /* Repeated draws beyond the captured vertex span are rejected. */
    {
        enum { BUDGET_DRAWS = 2047, DRAW_WORDS = 4 };
        uint8_t budget_commands[BUDGET_DRAWS * DRAW_WORDS * sizeof(uint32_t) +
                                2 * sizeof(uint32_t)] = { 0 };
        size_t budget_size = 0;

        for (size_t i = 0; i < BUDGET_DRAWS; i++) {
            memcpy(budget_commands + budget_size +
                   i * DRAW_WORDS * sizeof(uint32_t),
                   (uint8_t *)commands + (draws[0] + inserted_state_words) *
                   sizeof(uint32_t),
                   DRAW_WORDS * sizeof(uint32_t));
        }
        budget_size += BUDGET_DRAWS * DRAW_WORDS * sizeof(uint32_t);
        stl_le_p(budget_commands + budget_size, 2U << 27);
        stl_le_p(budget_commands + budget_size + sizeof(uint32_t), 0);
        budget_size += 2 * sizeof(uint32_t);
        gpu_submit_gc880_commands(qts, command_address, budget_commands,
                                  budget_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        command_address + budget_size);
    }

    {
        uint8_t state_commands[48] = { 0 };
        uint32_t captured_c0c = 0x02581111;
        size_t state_size = gpu_append_gc880_load_state(
            state_commands, 0, 0xc0c / 4, 1, false, &captured_c0c);
        uint32_t captured_c24 = 0x0258ffff;

        state_size = gpu_append_gc880_load_state(
            state_commands, state_size, 0xc24 / 4, 1, false,
            &captured_c24);
        uint32_t captured_blend = 0x00100010;

        state_size = gpu_append_gc880_load_state(
            state_commands, state_size, 0x1428 / 4, 1, false,
            &captured_blend);
        uint32_t captured_color_base = 0x2c600000;

        state_size = gpu_append_gc880_load_state(
            state_commands, state_size, 0x1460 / 4, 1, false,
            &captured_color_base);
        uint32_t captured_status_base = 0x2c890000;

        state_size = gpu_append_gc880_load_state(
            state_commands, state_size, 0x1460 / 4, 1, false,
            &captured_status_base);

        stl_le_p(state_commands + state_size, 2U << 27);
        stl_le_p(state_commands + state_size + sizeof(uint32_t), 0);
        state_size += 2 * sizeof(uint32_t);
        gpu_submit_gc880_commands(qts, command_address, state_commands,
                                  state_size);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xc0c), ==,
                        captured_c0c);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xc24), ==,
                        captured_c24);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1428), ==,
                        captured_blend);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1460), ==,
                        captured_status_base);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        command_address + state_size);
    }

    if (gpu_frame695_captured_viewport_xy_mode ||
        gpu_frame695_captured_viewport_xy_offset_mode) {
        goto after_fast_clear_variants;
    }
    /* Isolate a captured color-fast-clear tile and test materialization. */
    {
        uint32_t clear_x = 0, clear_y = 0, clear_neighbor_x = 0;
        uint32_t clear_neighbor_y = 0;
        bool found_tile = false, state_found = false;
        g_autofree gchar *fast_clear = g_memdup2(commands, command_size);
        g_autofree uint8_t *status_map = g_malloc(8192);
        uint32_t tile_index, shift;
        uint32_t depth_tile_index, depth_shift, expected_depth_sample;
        uint32_t actual_depth_sample, actual_depth_neighbor;
        size_t depth_pixel, depth_neighbor_pixel;
        size_t fast_clear_size;
        size_t rendered_pixels = 0;
        uint32_t depth_lx, depth_ly, depth_tile;
        size_t depth_supertile;
        uint8_t status;
        g_autofree uint8_t *depth_status_map = g_malloc(8192);
        bool depth_state_found = false;

        for (uint32_t ty = (ROI_Y / 4) * 4;
             ty < ROI_Y + ROI_HEIGHT && !found_tile; ty += 4) {
            for (uint32_t tx = (ROI_X / 4) * 4;
                 tx < ROI_X + ROI_WIDTH && !found_tile; tx += 4) {
                bool changed_in_tile = false;
                bool unchanged_in_tile = false;
                bool unchanged_nonzero = false;
                bool depth_untouched_in_tile = false;
                uint32_t changed_x = 0, changed_y = 0;
                uint32_t depth_untouched_x = 0, depth_untouched_y = 0;

                for (uint32_t dy = 0; dy < 4; dy++) {
                    for (uint32_t dx = 0; dx < 4; dx++) {
                        uint32_t x = tx + dx, y = ty + dy;
                        size_t rgb = ((size_t)(y - ROI_Y) * ROI_WIDTH +
                                      (x - ROI_X)) * 3;

                        if (x < ROI_X || x >= ROI_X + ROI_WIDTH ||
                            y < ROI_Y || y >= ROI_Y + ROI_HEIGHT) {
                            continue;
                        }
                        if (memcmp(before + rgb, after + rgb, 3)) {
                            changed_in_tile = true;
                            changed_x = x;
                            changed_y = y;
                        } else {
                            unchanged_in_tile = true;
                            unchanged_nonzero |= before[rgb] ||
                                before[rgb + 1] || before[rgb + 2];
                            uint32_t lx = (x >> 2) & 15;
                            uint32_t ly = (y >> 2) & 15;
                            uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                                ((ly & 2) << 1) | ((lx & 2) << 2) |
                                ((lx & 4) << 2) | ((lx & 8) << 2) |
                                ((ly & 4) << 4) | ((ly & 8) << 4);
                            size_t supertile = (size_t)(y >> 6) * 16 +
                                               (x >> 6);
                            size_t pixel = supertile * 4096 + tile * 16 +
                                           (y & 3) * 4 + (x & 3);

                            if (ldl_le_p((uint8_t *)depth_target +
                                         pixel * sizeof(*depth_target)) ==
                                0xffffff00) {
                                depth_untouched_in_tile = true;
                                depth_untouched_x = x;
                                depth_untouched_y = y;
                            }
                        }
                    }
                }
                if (changed_in_tile && unchanged_in_tile &&
                    unchanged_nonzero && depth_untouched_in_tile) {
                    clear_x = changed_x;
                    clear_y = changed_y;
                    clear_neighbor_x = depth_untouched_x;
                    clear_neighbor_y = depth_untouched_y;
                    found_tile = true;
                }
            }
        }
        g_assert_true(found_tile);

        /* Keep the tile's pre-draw depth result as an exact reference. */
        depth_lx = (clear_x >> 2) & 15;
        depth_ly = (clear_y >> 2) & 15;
        depth_tile = (depth_lx & 1) | ((depth_ly & 1) << 1) |
                     ((depth_ly & 2) << 1) | ((depth_lx & 2) << 2) |
                     ((depth_lx & 4) << 2) | ((depth_lx & 8) << 2) |
                     ((depth_ly & 4) << 4) | ((depth_ly & 8) << 4);
        depth_supertile = (size_t)(clear_y >> 6) * 16 + (clear_x >> 6);
        depth_pixel = depth_supertile * 4096 + depth_tile * 16 +
                      (clear_y & 3) * 4 + (clear_x & 3);
        depth_neighbor_pixel = depth_supertile * 4096 + depth_tile * 16 +
                               (clear_neighbor_y & 3) * 4 +
                               (clear_neighbor_x & 3);
        expected_depth_sample = ldl_le_p((uint8_t *)depth_target +
                                         depth_pixel * sizeof(*depth_target));

        for (size_t i = 0; i + 1 < command_size / sizeof(uint32_t); i++) {
            uint8_t *command = (uint8_t *)fast_clear + i * sizeof(uint32_t);

            if (ldl_le_p(command) == ((1U << 27) | (1U << 16) |
                                      (0x1654 / 4)) &&
                ldl_le_p(command + sizeof(uint32_t)) == 0x61) {
                stl_le_p(command + sizeof(uint32_t), 0x43);
                state_found = true;
            }
            if (ldl_le_p(command) == ((1U << 27) | (3U << 16) |
                                      (0x1664 / 4))) {
                stl_le_p(command + sizeof(uint32_t), 0x2e800000);
                stl_le_p(command + 2 * sizeof(uint32_t), 0x2d000000);
                stl_le_p(command + 3 * sizeof(uint32_t), 0xffffff00);
                depth_state_found = true;
            }
        }
        g_assert_true(state_found);
        g_assert_true(depth_state_found);
        /*
         * The second captured draw references a vertex span outside the
         * uploaded fixture. End the supported first draw with the captured
         * pixel-event packet so this submission proves draw completion too.
         */
        fast_clear_size = (draws[1] + inserted_state_words) *
                          sizeof(uint32_t);
        g_assert_cmpuint(fast_clear_size, <, command_size);
        fast_clear = g_realloc(fast_clear,
                               fast_clear_size + 10 * sizeof(uint32_t));
        fast_clear_size += gpu_build_pixel_event(
            (uint8_t *)fast_clear + fast_clear_size, 29, 0);
        qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
        qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
        memset(depth_status_map, 0x55, 8192);
        for (size_t i = 0; i < DEPTH_WORDS; i++) {
            stl_le_p((uint8_t *)depth_target + i * sizeof(*depth_target),
                     0x12345600);
        }
        qtest_memwrite(qts, 0x2d000000, (const uint8_t *)depth_target,
                       DEPTH_WORDS * sizeof(*depth_target));
        qtest_memwrite(qts, 0x2e800000, depth_status_map, 8192);
        qtest_writel(qts, 0x2d280000, 0x5a5aa5a5);
        qtest_writel(qts, 0x2dc02000, 0x5a5aa5a5);
        qtest_writel(qts, 0x2e802000, 0x5a5aa5a5);
        tile_index = (clear_y / 4) * (0x1000 / 16) + clear_x / 4;
        shift = (tile_index & 3) * 2;
        memset(status_map, 0x55, 8192);
        qtest_memwrite(qts, 0x2dc00000, status_map, 8192);
        qtest_memwrite(qts, command_address, (const uint8_t *)fast_clear,
                       fast_clear_size);
        qtest_writel(qts, IMX6_GPU_3D_BASE + 0x654, command_address);
        qtest_writel(qts, IMX6_GPU_3D_BASE + 0x658,
                     0x00010000 | (fast_clear_size / 8));
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x654), ==,
                        command_address);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        command_address + fast_clear_size);
        g_assert_true(qtest_get_irq(qts, 9));
        g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                        1U << 29);
        g_assert_false(qtest_get_irq(qts, 9));
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1654), ==,
                        0x43);
        qtest_memread(qts, 0x2c880000, (uint8_t *)target,
                      TARGET_WORDS * sizeof(*target));
        qtest_memread(qts, 0x2dc00000, status_map, 8192);
        qtest_memread(qts, 0x2d000000, (uint8_t *)depth_target,
                      DEPTH_WORDS * sizeof(*depth_target));
        qtest_memread(qts, 0x2e800000, depth_status_map, 8192);
        for (uint32_t y = 0; y < ROI_HEIGHT; y++) {
            for (uint32_t x = 0; x < ROI_WIDTH; x++) {
                size_t rgb = ((size_t)y * ROI_WIDTH + x) * 3;
                uint32_t tx = ROI_X + x, ty = ROI_Y + y;
                uint32_t lx = (tx >> 2) & 15, ly = (ty >> 2) & 15;
                uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                    ((ly & 2) << 1) | ((lx & 2) << 2) |
                    ((lx & 4) << 2) | ((lx & 8) << 2) |
                    ((ly & 4) << 4) | ((ly & 8) << 4);
                size_t supertile = (size_t)(ty >> 6) * 16 + (tx >> 6);
                size_t pixel = supertile * 4096 + tile * 16 +
                               (ty & 3) * 4 + (tx & 3);
                uint32_t color_value = ldl_le_p((uint8_t *)target +
                                                pixel * sizeof(*target));
                uint8_t actual_rgb[] = { color_value >> 16,
                                         color_value >> 8, color_value };

                rendered_pixels += memcmp(actual_rgb, before + rgb, 3) != 0;
            }
        }
        g_assert_cmpuint(rendered_pixels, >, 0);
        actual_depth_sample = ldl_le_p((uint8_t *)depth_target +
                                       depth_pixel * sizeof(*depth_target));
        actual_depth_neighbor = ldl_le_p((uint8_t *)depth_target +
                                         depth_neighbor_pixel *
                                         sizeof(*depth_target));
        size_t changed_status_bytes = 0;
        uint32_t expected_tile_status =
            gpu_frame695_captured_viewport_xy_mode ? 1 : 0;
        for (size_t i = 0; i < 8192; i++) {
            changed_status_bytes += status_map[i] != 0x55;
        }
        g_test_message("fast-clear tile=%u status=%u changed-status-bytes=%zu",
                       tile_index, (status_map[tile_index / 4] >> shift) & 3,
                       changed_status_bytes);
        g_assert_cmphex(status_map[tile_index / 4] >> shift & 3, ==,
                        expected_tile_status);
        depth_tile_index = (clear_y / 4) * (0x1000 / 16) + clear_x / 4;
        depth_shift = (depth_tile_index & 3) * 2;
        g_test_message("TS depth state status=%08x surface=%08x clear=%08x "
                       "tile=%u status=%u sample=%08x expected=%08x "
                       "neighbor=%08x", qtest_readl(qts,
                       IMX6_GPU_3D_BASE + 0x1664), qtest_readl(qts,
                       IMX6_GPU_3D_BASE + 0x1668), qtest_readl(qts,
                       IMX6_GPU_3D_BASE + 0x166c), depth_tile_index,
                       (depth_status_map[depth_tile_index / 4] >>
                        depth_shift) & 3,
                       actual_depth_sample, expected_depth_sample,
                       actual_depth_neighbor);
        g_assert_cmphex(depth_status_map[depth_tile_index / 4] >>
                        depth_shift & 3, ==, 0);
        g_assert_cmphex(depth_status_map[0], ==, 0x55);
        g_assert_cmphex(actual_depth_sample, ==, expected_depth_sample);
        g_assert_cmphex(actual_depth_neighbor, ==, 0xffffff00);
        g_assert_cmphex(qtest_readl(qts, 0x2d280000), ==, 0x5a5aa5a5);
        g_assert_cmphex(qtest_readl(qts, 0x2dc02000), ==, 0x5a5aa5a5);
        g_assert_cmphex(qtest_readl(qts, 0x2e802000), ==, 0x5a5aa5a5);
        g_assert_cmphex(qtest_readl(qts, 0x2f000000), ==, 0x5a5aa5a5);
        {
            uint32_t tx = clear_neighbor_x, ty = clear_neighbor_y;
            uint32_t lx = (tx >> 2) & 15, ly = (ty >> 2) & 15;
            uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                ((ly & 2) << 1) | ((lx & 2) << 2) |
                ((lx & 4) << 2) | ((lx & 8) << 2) |
                ((ly & 4) << 4) | ((ly & 8) << 4);
            size_t supertile = (size_t)(ty >> 6) * 16 + (tx >> 6);
            size_t pixel = supertile * 4096 + tile * 16 +
                           (ty & 3) * 4 + (tx & 3);

            g_assert_cmphex(ldl_le_p((uint8_t *)target +
                            pixel * sizeof(*target)), ==, 0);
        }
        status = qtest_readb(qts, 0x2dc00000 + tile_index / 4);
        g_assert_cmphex((status >> shift) & 3, ==, expected_tile_status);
        (void)clear_x;
        (void)clear_y;

        /*
         * The captured follow-up mode disables color fast-clear but keeps
         * depth fast-clear. Execute the same indexed draw and verify that
         * only the depth status map is materialized while color rendering
         * and FE completion continue.
         */
        {
            size_t color_words = TARGET_WORDS;
            size_t changed_color_words = 0;
            size_t cleared_depth_samples = 0;
            uint8_t *color_status = g_malloc(8192);
            size_t depth_bytes = DEPTH_WORDS * sizeof(*depth_target);
            hwaddr depth_only_command_address = command_address + 0x1000;
            bool depth_only_config_found = false;

            for (size_t i = 0; i + 1 < fast_clear_size /
                                      sizeof(uint32_t); i++) {
                uint8_t *command = (uint8_t *)fast_clear +
                                   i * sizeof(uint32_t);

                if (ldl_le_p(command) == ((1U << 27) | (1U << 16) |
                                          (0x1654 / 4)) &&
                    ldl_le_p(command + sizeof(uint32_t)) == 0x43) {
                    stl_le_p(command + sizeof(uint32_t), 0x41);
                    depth_only_config_found = true;
                }
            }
            g_assert_true(depth_only_config_found);
            memset(target, 0, color_words * sizeof(*target));
            qtest_memwrite(qts, 0x2c880000, (const uint8_t *)target,
                           color_words * sizeof(*target));
            memset(status_map, 0x55, 8192);
            qtest_memwrite(qts, 0x2dc00000, status_map, 8192);
            for (size_t i = 0; i < DEPTH_WORDS; i++) {
                stl_le_p((uint8_t *)depth_target + i * sizeof(*depth_target),
                         0x12345600);
            }
            qtest_memwrite(qts, 0x2d000000, (const uint8_t *)depth_target,
                           depth_bytes);
            memset(depth_status_map, 0x55, 8192);
            qtest_memwrite(qts, 0x2e800000, depth_status_map, 8192);

            qtest_memwrite(qts, depth_only_command_address,
                           (const uint8_t *)fast_clear, fast_clear_size);
            qtest_writel(qts, IMX6_GPU_3D_BASE + 0x654,
                         depth_only_command_address);
            qtest_writel(qts, IMX6_GPU_3D_BASE + 0x658,
                         0x00010000 | (fast_clear_size / 8));
            g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                            depth_only_command_address + fast_clear_size);
            g_assert_true(qtest_get_irq(qts, 9));
            g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                            1U << 29);
            g_assert_false(qtest_get_irq(qts, 9));
            g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1654), ==,
                            0x41);

            qtest_memread(qts, 0x2c880000, (uint8_t *)target,
                          color_words * sizeof(*target));
            for (size_t i = 0; i < color_words; i++) {
                changed_color_words += target[i] != 0;
            }
            g_assert_cmpuint(changed_color_words, >, 0);
            qtest_memread(qts, 0x2dc00000, color_status, 8192);
            qtest_memread(qts, 0x2d000000, (uint8_t *)depth_target,
                          depth_bytes);
            qtest_memread(qts, 0x2e800000, depth_status_map, 8192);
            for (uint32_t y = clear_y & ~3U; y < (clear_y & ~3U) + 4; y++) {
                for (uint32_t x = clear_x & ~3U; x < (clear_x & ~3U) + 4;
                     x++) {
                    uint32_t lx = (x >> 2) & 15, ly = (y >> 2) & 15;
                    uint32_t tile = (lx & 1) | ((ly & 1) << 1) |
                        ((ly & 2) << 1) | ((lx & 2) << 2) |
                        ((lx & 4) << 2) | ((lx & 8) << 2) |
                        ((ly & 4) << 4) | ((ly & 8) << 4);
                    size_t supertile = (size_t)(y >> 6) * 16 + (x >> 6);
                    size_t pixel = supertile * 4096 + tile * 16 +
                                   (y & 3) * 4 + (x & 3);

                    cleared_depth_samples +=
                        ldl_le_p((uint8_t *)depth_target +
                                 pixel * sizeof(*depth_target)) == 0xffffff00;
                }
            }
            g_assert_cmphex((color_status[tile_index / 4] >> shift) & 3,
                            ==, 1);
            g_assert_cmphex((depth_status_map[depth_tile_index / 4] >>
                             depth_shift) & 3, ==, 0);
            g_assert_cmpuint(cleared_depth_samples, >, 0);
            g_assert_cmphex(qtest_readl(qts, 0x2dc02000), ==, 0x5a5aa5a5);
            g_assert_cmphex(qtest_readl(qts, 0x2e802000), ==, 0x5a5aa5a5);
            g_test_message("depth-only fast-clear changed-color-words=%zu "
                           "depth-status=%u color-status=%u",
                           changed_color_words,
                           (depth_status_map[depth_tile_index / 4] >>
                            depth_shift) & 3,
                           (color_status[tile_index / 4] >> shift) & 3);
            g_free(color_status);

            /*
             * With tile status disabled, the same draw writes directly to
             * the color/depth surfaces and leaves both status maps intact.
             */
            {
                size_t changed_depth_words = 0;
                hwaddr direct_command_address = command_address + 0x2000;
                uint32_t initial_depth =
                    gpu_frame695_captured_depth_mode ? 0xffffff00 :
                                                       0x12345600;
                bool disabled_config_found = false;

                for (size_t i = 0; i + 1 < fast_clear_size /
                                          sizeof(uint32_t); i++) {
                    uint8_t *command = (uint8_t *)fast_clear +
                                       i * sizeof(uint32_t);

                    if (ldl_le_p(command) == ((1U << 27) | (1U << 16) |
                                              (0x1654 / 4)) &&
                        ldl_le_p(command + sizeof(uint32_t)) == 0x41) {
                        stl_le_p(command + sizeof(uint32_t), 0);
                        disabled_config_found = true;
                    }
                }
                g_assert_true(disabled_config_found);
                changed_color_words = 0;
                memset(target, 0, color_words * sizeof(*target));
                qtest_memwrite(qts, 0x2c880000, (const uint8_t *)target,
                               color_words * sizeof(*target));
                for (size_t i = 0; i < DEPTH_WORDS; i++) {
                    stl_le_p((uint8_t *)depth_target +
                             i * sizeof(uint32_t), initial_depth);
                }
                qtest_memwrite(qts, 0x2d000000,
                               (const uint8_t *)depth_target, depth_bytes);
                memset(status_map, 0x55, 8192);
                qtest_memwrite(qts, 0x2dc00000, status_map, 8192);
                memset(depth_status_map, 0x55, 8192);
                qtest_memwrite(qts, 0x2e800000, depth_status_map, 8192);
                qtest_memwrite(qts, direct_command_address,
                               (const uint8_t *)fast_clear, fast_clear_size);
                qtest_writel(qts, IMX6_GPU_3D_BASE + 0x654,
                             direct_command_address);
                qtest_writel(qts, IMX6_GPU_3D_BASE + 0x658,
                             0x00010000 | (fast_clear_size / 8));
                g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                                direct_command_address + fast_clear_size);
                g_assert_true(qtest_get_irq(qts, 9));
                g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                                1U << 29);
                g_assert_false(qtest_get_irq(qts, 9));
                g_assert_cmphex(qtest_readl(qts,
                                IMX6_GPU_3D_BASE + 0x1654), ==, 0);
                qtest_memread(qts, 0x2c880000, (uint8_t *)target,
                              color_words * sizeof(*target));
                for (size_t i = 0; i < color_words; i++) {
                    changed_color_words += target[i] != 0;
                }
                qtest_memread(qts, 0x2d000000,
                              (uint8_t *)depth_target, depth_bytes);
                for (size_t i = 0; i < DEPTH_WORDS; i++) {
                    changed_depth_words += depth_target[i] != initial_depth;
                }
                qtest_memread(qts, 0x2dc00000, status_map, 8192);
                qtest_memread(qts, 0x2e800000, depth_status_map, 8192);
                g_assert_cmpuint(changed_color_words, >, 0);
                g_assert_cmpuint(changed_depth_words, >, 0);
                for (size_t i = 0; i < 8192; i++) {
                    g_assert_cmphex(status_map[i], ==, 0x55);
                    g_assert_cmphex(depth_status_map[i], ==, 0x55);
                }
                g_assert_cmphex(qtest_readl(qts, 0x2dc02000), ==,
                                0x5a5aa5a5);
                g_assert_cmphex(qtest_readl(qts, 0x2e802000), ==,
                                0x5a5aa5a5);
                g_assert_cmphex(qtest_readl(qts, 0x2d280000), ==,
                                0x5a5aa5a5);
                g_assert_cmphex(qtest_readl(qts, 0x2cb00000), ==,
                                0x5a5aa5a5);
                g_test_message("tile-status-disabled color-words=%zu "
                               "depth-words=%zu",
                               changed_color_words, changed_depth_words);
            }
        }
    }

after_fast_clear_variants:
    /* Exercise rejection before any guest-controlled float-to-int cast. */
    {
        uint8_t malformed[8 * sizeof(uint32_t)] = { 0 };
        uint32_t bad_scale = 0x7fffffff;
        size_t malformed_size = gpu_append_gc880_load_state(
            malformed, 0, 0xa0c / 4, 1, false, &bad_scale);

        memcpy(malformed + malformed_size,
               (uint8_t *)commands +
               (draws[0] + inserted_state_words) * sizeof(uint32_t),
               4 * sizeof(uint32_t));
        malformed_size += 4 * sizeof(uint32_t);
        stl_le_p(malformed + malformed_size, 2U << 27);
        stl_le_p(malformed + malformed_size + sizeof(uint32_t), 0);
        malformed_size += 2 * sizeof(uint32_t);
        qtest_memwrite(qts, command_address, malformed, malformed_size);
        qtest_writel(qts, IMX6_GPU_3D_BASE + 0x654, command_address);
        qtest_writel(qts, IMX6_GPU_3D_BASE + 0x658,
                     0x00010000 | (malformed_size / 8));
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xa0c), ==,
                        bad_scale);
    }
    /* Reject a misaligned guest render target before consuming the queue. */
    {
        uint8_t invalid_target[16] = { 0 };
        uint32_t unaligned_base = 0x2c600001;
        size_t invalid_size = 0;

        qtest_system_reset(qts);
        invalid_size = gpu_append_gc880_load_state(
            invalid_target, invalid_size, 0x1430 / 4, 1, false,
            &unaligned_base);
        stl_le_p(invalid_target + invalid_size, 2U << 27);
        invalid_size += 8;
        gpu_submit_gc880_commands(qts, command_address, invalid_target,
                                  invalid_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1430), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1408), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x140c), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1410), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1480), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1414), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
    }
    {
        uint8_t invalid_pipe_color[16] = { 0 };
        uint32_t unaligned_pipe_color_base = 0x2c880001;
        size_t invalid_size = gpu_append_gc880_load_state(
            invalid_pipe_color, 0, 0x1460 / 4, 1, false,
            &unaligned_pipe_color_base);

        qtest_system_reset(qts);
        stl_le_p(invalid_pipe_color + invalid_size, 2U << 27);
        invalid_size += 8;
        gpu_submit_gc880_commands(qts, command_address, invalid_pipe_color,
                                  invalid_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1460), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
    }
    {
        uint8_t invalid_pipe_depth[16] = { 0 };
        uint32_t unaligned_pipe_base = 0x2c895001;
        size_t invalid_size = gpu_append_gc880_load_state(
            invalid_pipe_depth, 0, 0x1480 / 4, 1, false,
            &unaligned_pipe_base);

        qtest_system_reset(qts);
        stl_le_p(invalid_pipe_depth + invalid_size, 2U << 27);
        invalid_size += 8;
        gpu_submit_gc880_commands(qts, command_address, invalid_pipe_depth,
                                  invalid_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1480), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
    }
    {
        uint8_t invalid_depth[16] = { 0 };
        uint32_t unsupported_far = 0x40000000;
        size_t invalid_size = gpu_append_gc880_load_state(
            invalid_depth, 0, 0x1408 / 4, 1, false, &unsupported_far);

        stl_le_p(invalid_depth + invalid_size, 2U << 27);
        invalid_size += 8;
        gpu_submit_gc880_commands(qts, command_address, invalid_depth,
                                  invalid_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1408), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
    }
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a00), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a04), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a0c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a10), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a80), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c00), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c04), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c08), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c0c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c20), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c24), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1600), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x16a0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x142c), ==, 0);
    if (gpu_frame695_captured_hdepth_control_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0e20), ==, 0);
    }
    {
        uint8_t invalid_pa_viewport[16] = { 0 };
        uint32_t beyond_capture_limit = 0x38801004;
        size_t invalid_size = gpu_append_gc880_load_state(
            invalid_pa_viewport, 0, 0x0a80 / 4, 1, false,
            &beyond_capture_limit);

        stl_le_p(invalid_pa_viewport + invalid_size, 2U << 27);
        invalid_size += 8;
        gpu_submit_gc880_commands(qts, command_address,
                                  invalid_pa_viewport, invalid_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a80), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
    }
    {
        uint8_t invalid_scissor[16] = { 0 };
        uint32_t right = 0x10800000;
        size_t invalid_size = gpu_append_gc880_load_state(
            invalid_scissor, 0, 0x0c08 / 4, 1, false, &right);

        stl_le_p(invalid_scissor + invalid_size, 2U << 27);
        invalid_size += 8;
        gpu_submit_gc880_commands(qts, command_address, invalid_scissor,
                                  invalid_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0c08), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
    }
frame695_cleanup:
    g_free(target);
    g_free(color_decoy);
    g_free(depth_target);
    g_free(depth_decoy);
    g_free(before);
    g_free(after);
    g_free(commands);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1654), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1658), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1664), ==, 0);
    if (gpu_frame695_depth_disabled_mode) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1400), ==, 0);
    }
    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    if (gpu_frame695_captured_vertex_elements_mode) {
        g_assert_nonnull(strstr(trace,
                                "input=0 element=0x08002008"));
        g_assert_nonnull(strstr(trace,
                                "input=1 element=0x10082088"));
        g_assert_nonnull(strstr(trace,
                                "input=2 element=0x04001188"));
        g_assert_nonnull(strstr(trace,
                                "element=0x08002008"));
        g_assert_nonnull(strstr(trace,
                                "element=0x04001188"));
        g_assert_nonnull(strstr(trace,
                                "imx6_gpu_render_draw_stream_capture"));
    }
    if (gpu_frame695_captured_temp_count_mode) {
        g_assert_nonnull(strstr(trace, "imx6_gpu_render_draw_reject"));
        g_assert_nonnull(strstr(trace, "stage=0x80000009"));
        g_assert_null(strstr(trace, "imx6_gpu_render_work_budget"));
        g_free(trace);
        unlink(trace_path);
        return;
    }
    if (gpu_frame695_linear_color_target_mode) {
        g_free(trace);
        unlink(trace_path);
        return;
    }
    rejected_stage = gpu_frame695_stride8_mode ?
                     "stage=0x80000009" : "stage=0x7";
    {
        bool stream0_stride = false, stream1_stride = false;
        const char *stride0 = gpu_frame695_stride8_mode ? "stride=8" :
                                                        "stride=16";
        const char *stride1 = gpu_frame695_stride8_mode ? "stride=8" :
                                                        "stride=4";
        gchar **lines = g_strsplit(trace, "\n", -1);

        for (size_t i = 0; lines[i]; i++) {
            if (!strstr(lines[i], "imx6_gpu_render_draw_stream_capture")) {
                continue;
            }
            stream0_stride |= strstr(lines[i], "stream=0") &&
                              strstr(lines[i], stride0);
            stream1_stride |= strstr(lines[i], "stream=1") &&
                              strstr(lines[i], stride1);
        }
        g_strfreev(lines);
        g_assert_true(stream0_stride);
        g_assert_true(stream1_stride);
    }
    if (!gpu_frame695_scissor_test_mode) {
        g_assert_nonnull(strstr(trace, "imx6_gpu_render_ts_color"));
    }
    if (!gpu_frame695_scissor_test_mode) {
        if (gpu_frame695_captured_viewport_xy_mode ||
            gpu_frame695_captured_viewport_xy_offset_mode) {
            g_assert_nonnull(strstr(trace, "enabled=0"));
            g_assert_nonnull(strstr(trace, "status=0"));
        } else {
            g_assert_nonnull(strstr(trace, "enabled=1"));
            g_assert_nonnull(strstr(trace, "status=1"));
        }
    }
    g_assert_nonnull(strstr(trace, "imx6_gpu_render_draw_reject"));
    g_assert_nonnull(strstr(trace, rejected_stage));
    for (char *cursor = trace;
         (cursor = strstr(cursor, "imx6_gpu_render_work_budget"));
         cursor += strlen("imx6_gpu_render_work_budget")) {
        budget_events++;
    }
    for (char *cursor = trace;
         (cursor = strstr(cursor, "imx6_gpu_render_draw_reject"));
         cursor += strlen("imx6_gpu_render_draw_reject")) {
        budget_draw_rejections++;
    }
    g_assert_cmpuint(budget_events, >, 0);
    g_assert_cmpuint(budget_draw_rejections, >, 1000);
    g_assert_nonnull(strstr(trace, rejected_stage));
    g_free(trace);
    unlink(trace_path);
}

static void test_came_xts7_gpu_frame695_stride8_replay(void)
{
    gpu_frame695_stride8_mode = true;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_stride8_mode = false;
}

static void test_came_xts7_gpu_frame695_triangle_fan(void)
{
    static const uint32_t pa_setup_values[] = {
        0x38801003, 0x37f49e96,
    };

    gpu_frame695_triangle_fan_mode = true;
    for (size_t i = 0; i < ARRAY_SIZE(pa_setup_values); i++) {
        gpu_frame695_pa_zero_setup_6_value = pa_setup_values[i];
        test_came_xts7_gpu_frame695_replay();
    }
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_triangle_fan_mode = false;
}

static void test_came_xts7_gpu_frame695_vertex_reuse_fan(void)
{
    gpu_frame695_triangle_fan_mode = true;
    gpu_frame695_vertex_reuse_mode = true;
    gpu_frame695_pa_zero_setup_6_value = 0x38801003;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_vertex_reuse_mode = false;
    gpu_frame695_triangle_fan_mode = false;
}

static void test_came_xts7_gpu_frame695_pixel_uniform(void)
{
    gpu_frame695_pixel_uniform_mode = true;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pixel_uniform_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_depth_replay(void)
{
    gpu_frame695_captured_depth_mode = true;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_captured_depth_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_viewport_xy_replay(void)
{
    gpu_frame695_captured_depth_mode = true;
    gpu_frame695_captured_viewport_xy_mode = true;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_captured_viewport_xy_mode = false;
    gpu_frame695_captured_depth_mode = false;
}

static void test_came_xts7_gpu_frame695_viewport_offset(void)
{
    gpu_frame695_captured_depth_mode = true;
    gpu_frame695_captured_viewport_xy_mode = true;
    gpu_frame695_captured_viewport_xy_offset_mode = true;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_captured_viewport_xy_offset_mode = false;
    gpu_frame695_captured_viewport_xy_mode = false;
    gpu_frame695_captured_depth_mode = false;
}

static void test_came_xts7_gpu_frame695_pa_viewport_setup(void)
{
    static const uint32_t values[] = {
        0x38801003, 0x3829d53c, 0x38089113, 0x37f49e96,
        0x38669cd5, 0x37c518a5, 0x385e9bd5, 0x3805d0bb,
    };

    for (size_t i = 0; i < ARRAY_SIZE(values); i++) {
        gpu_frame695_captured_depth_mode = true;
        gpu_frame695_captured_viewport_xy_mode = true;
        gpu_frame695_captured_viewport_xy_offset_mode = true;
        gpu_frame695_pa_zero_setup_6_value = values[i];
        test_came_xts7_gpu_frame695_replay();
    }
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_captured_viewport_xy_offset_mode = false;
    gpu_frame695_captured_viewport_xy_mode = false;
    gpu_frame695_captured_depth_mode = false;
}

static void test_came_xts7_gpu_frame695_linear_color_target(void)
{
    gpu_frame695_linear_color_target_mode = true;
    gpu_frame695_pa_zero_setup_6_value = 0x3805d0bb;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_linear_color_target_mode = false;
}

static void test_came_xts7_gpu_frame695_linear_color_depth_disabled(void)
{
    gpu_frame695_linear_color_target_mode = true;
    gpu_frame695_depth_disabled_mode = true;
    gpu_frame695_pa_zero_setup_6_value = 0x3805d0bb;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_depth_disabled_mode = false;
    gpu_frame695_linear_color_target_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_hdepth_linear_color(void)
{
    gpu_frame695_linear_color_target_mode = true;
    gpu_frame695_depth_disabled_mode = true;
    gpu_frame695_captured_hdepth_control_mode = true;
    gpu_frame695_pa_zero_setup_6_value = 0x3805d0bb;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_captured_hdepth_control_mode = false;
    gpu_frame695_depth_disabled_mode = false;
    gpu_frame695_linear_color_target_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_pa_config(void)
{
    gpu_frame695_linear_color_target_mode = true;
    gpu_frame695_depth_disabled_mode = true;
    gpu_frame695_captured_hdepth_control_mode = true;
    gpu_frame695_captured_pa_config_mode = true;
    gpu_frame695_pa_zero_setup_6_value = 0x3805d0bb;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_captured_pa_config_mode = false;
    gpu_frame695_captured_hdepth_control_mode = false;
    gpu_frame695_depth_disabled_mode = false;
    gpu_frame695_linear_color_target_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_input_count(void)
{
    gpu_frame695_linear_color_target_mode = true;
    gpu_frame695_depth_disabled_mode = true;
    gpu_frame695_captured_hdepth_control_mode = true;
    gpu_frame695_captured_pa_config_mode = true;
    gpu_frame695_captured_input_count_mode = true;
    gpu_frame695_pa_zero_setup_6_value = 0x3805d0bb;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_captured_input_count_mode = false;
    gpu_frame695_captured_pa_config_mode = false;
    gpu_frame695_captured_hdepth_control_mode = false;
    gpu_frame695_depth_disabled_mode = false;
    gpu_frame695_linear_color_target_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_temp_count(void)
{
    gpu_frame695_linear_color_target_mode = true;
    gpu_frame695_depth_disabled_mode = true;
    gpu_frame695_captured_hdepth_control_mode = true;
    gpu_frame695_captured_pa_config_mode = true;
    gpu_frame695_captured_input_count_mode = true;
    gpu_frame695_captured_temp_count_mode = true;
    gpu_frame695_pa_zero_setup_6_value = 0x3805d0bb;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_pa_zero_setup_6_value = 0;
    gpu_frame695_captured_temp_count_mode = false;
    gpu_frame695_captured_input_count_mode = false;
    gpu_frame695_captured_pa_config_mode = false;
    gpu_frame695_captured_hdepth_control_mode = false;
    gpu_frame695_depth_disabled_mode = false;
    gpu_frame695_linear_color_target_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_vertex_elements(void)
{
    gpu_frame695_captured_vertex_elements_mode = true;
    test_came_xts7_gpu_frame695_replay();
    gpu_frame695_captured_vertex_elements_mode = false;
}

static void test_came_xts7_gpu_frame695_captured_scissor(void)
{
    /*
     * Only 1024x600 is present in the retained firmware trace; the smaller
     * bounds stress the model's range handling and are not capture claims.
     */
    static const struct {
        uint32_t right;
        uint32_t bottom;
    } scissor_test_cases[] = {
        { 0x018a1119, 0x00fe1111 },
        { 0x018a1119, 0x02581111 },
        { 0x02a71119, 0x02581111 },
        { 0x039a1119, 0x02581111 },
        { 0x04001119, 0x02581111 },
    };

    for (size_t i = 0; i < ARRAY_SIZE(scissor_test_cases); i++) {
        gpu_frame695_captured_depth_mode = true;
        gpu_frame695_captured_viewport_xy_mode = true;
        gpu_frame695_scissor_test_mode = true;
        gpu_frame695_scissor_test_right = scissor_test_cases[i].right;
        gpu_frame695_scissor_test_bottom = scissor_test_cases[i].bottom;
        gpu_frame695_test_clip_right =
            (scissor_test_cases[i].right & 0xffff0000) | 0xffff;
        gpu_frame695_test_clip_bottom =
            (scissor_test_cases[i].bottom & 0xffff0000) | 0xffff;
        test_came_xts7_gpu_frame695_replay();
    }
    gpu_frame695_scissor_test_mode = false;
    gpu_frame695_captured_viewport_xy_mode = false;
    gpu_frame695_captured_depth_mode = false;
    gpu_frame695_scissor_test_right = 0;
    gpu_frame695_scissor_test_bottom = 0;
    gpu_frame695_test_clip_right = 0;
    gpu_frame695_test_clip_bottom = 0;
}

static void test_came_xts7_gpu_3d_vs_uniform_fe(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t scalar_zero = 0;
    const uint32_t invalid_uniform_scalar = 0x3f800000;
    const uint32_t uniforms[][4] = {
        { 0x3b000000, 0, 0, 0 },
        { 0x3c000000, 1, 2, 3 },
        { 0x3d000000, 4, 5, 6 },
    };
    const uint32_t uniform_offsets[] = { 0x5000, 0x5010, 0x5ff0 };
    uint8_t commands[96] = { 0 };
    size_t command_size = 0;
    QTestState *qts;
    int fd;

    fd = g_file_open_tmp("came-xts7-gpu-vs-uniform-XXXXXX",
                         &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d guest_errors "
                      "-trace enable=imx6_gpu_vertex_uniforms "
                      "-trace enable=imx6_gpu_register_write "
                      "-trace file=%s", trace_path);
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

    /* The UI writes four-word vectors across the VS_UNIFORMS bank. */
    for (unsigned int i = 0; i < ARRAY_SIZE(uniform_offsets); i++) {
        command_size = gpu_append_gc880_load_state(
            commands, command_size, uniform_offsets[i] / 4, 4, false,
            uniforms[i]);
    }
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x5040 / 4, 1, false,
                                                &scalar_zero);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0,
                                                0x5000 / 4, 3, false,
                                                uniforms[0]);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0,
                                                0x5004 / 4, 4, false,
                                                uniforms[0]);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0,
                                                0x5004 / 4, 1, false,
                                                &invalid_uniform_scalar);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "loaded 4 vertex shader uniform words at 0x5000"));
    g_assert_nonnull(strstr(trace,
                            "loaded 4 vertex shader uniform words at 0x5010"));
    g_assert_nonnull(strstr(trace,
                            "loaded 4 vertex shader uniform words at 0x5ff0"));
    g_assert_nonnull(strstr(trace,
                            "write offset 0x5000 value 0x3b000000"));
    g_assert_nonnull(strstr(trace,
                            "write offset 0x5ffc value 0x00000006"));
    g_assert_nonnull(strstr(trace,
                            "write offset 0x5040 value 0x00000000"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_gpu_3d_fe_to_vs_state(void)
{
    gchar *trace_path = NULL;
    gchar *trace = NULL;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t state[] = { 0x10203040, 0x55667788, 0xdeadbeef };
    const uint32_t ui_context[] = { 0x08002088, 0x08002188 };
    const uint32_t ui_vertex_input = 0x00000001;
    uint8_t commands[64] = { 0 };
    size_t command_size;
    QTestState *qts;
    int fd;

    fd = g_file_open_tmp("came-xts7-gpu-fe-to-vs-XXXXXX", &trace_path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(trace_path);

    qts = qtest_initf("-machine came-xts7 -m 16M -d guest_errors "
                      "-trace enable=imx6_gpu_register_write "
                      "-trace file=%s", trace_path);
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

    command_size = gpu_append_gc880_load_state(commands, 0, 0x600 / 4, 3,
                                                false, state);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x600), ==, state[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x604), ==, state[1]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x608), ==, state[2]);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x600), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x604), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x608), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x820), ==, 0);
    memset(commands, 0, sizeof(commands));
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x600 / 4, 2,
                                                false, ui_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x820 / 4, 1, false,
                                                &ui_vertex_input);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x600), ==,
                    ui_context[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x604), ==,
                    ui_context[1]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x820), ==,
                    ui_vertex_input);
    g_assert_true(qtest_get_irq(qts, 9));
    (void)qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x600), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x604), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x820), ==, 0);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x604 / 4, 3,
                                                false, state);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "write offset 0x600 value 0x10203040"));
    g_assert_nonnull(strstr(trace,
                            "write offset 0x604 value 0x55667788"));
    g_assert_nonnull(strstr(trace,
                            "write offset 0x608 value 0xdeadbeef"));
    g_free(trace);
    unlink(trace_path);
    g_free(trace_path);
}

static void test_came_xts7_gpu_captured_vertex_elements_state(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_irq = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t elements[] = {
        0x08002008, 0x0c088001, 0x140c2088, 0x04001188,
    };
    uint32_t invalid_elements[ARRAY_SIZE(elements)];
    uint8_t commands[64] = { 0 };
    size_t command_size;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x600 / 4,
                                                ARRAY_SIZE(elements), false,
                                                elements);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    for (size_t i = 0; i < ARRAY_SIZE(elements); i++) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x600 + i * 4),
                        ==, elements[i]);
    }
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_irq);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    memcpy(invalid_elements, elements, sizeof(elements));
    invalid_elements[1] = (invalid_elements[1] & ~0xfU) | 3;
    memset(commands, 0, sizeof(commands));
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x600 / 4,
                                                ARRAY_SIZE(invalid_elements),
                                                false, invalid_elements);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    for (size_t i = 0; i < ARRAY_SIZE(elements); i++) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x600 + i * 4),
                        ==, 0);
    }
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_vs_input_state(void)
{
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t captured_input = 0x00020001;
    const uint32_t invalid_input = 0x00020002;
    uint8_t commands[40] = { 0 };
    size_t command_size;
    QTestState *qts;

    qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

    command_size = gpu_append_gc880_load_state(commands, 0, 0x820 / 4, 1,
                                                false, &captured_input);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x820), ==,
                    captured_input);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x820), ==, 0);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x820 / 4, 1,
                                                false, &invalid_input);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x824 / 4, 1,
                                                false, &captured_input);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_captured_vs_input_count(void)
{
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    uint32_t captured_count[] = { 0x00000102, 4, 1 };
    uint32_t invalid_count = 0x00000101;
    uint8_t commands[48] = { 0 };
    size_t command_size;
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0808 / 4,
                                                ARRAY_SIZE(captured_count),
                                                false, captured_count);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0808), ==,
                    captured_count[0]);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0808), ==, 0);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x0808 / 4,
                                                1, false, &invalid_count);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_captured_vs_temp_count(void)
{
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t captured_count = 3;
    const uint32_t reserved_bits = 0x40;
    uint8_t commands[48] = { 0 };
    size_t command_size;
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x080c / 4,
                                                1, false, &captured_count);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x100c / 4, 1, false,
                                                &captured_count);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x080c), ==, 3);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x100c), ==, 3);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x080c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x100c), ==, 0);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x080c / 4,
                                                1, false,
                                                &reserved_bits);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    command_size = gpu_append_gc880_load_state(commands, 0, 0x100c / 4,
                                                1, false, &reserved_bits);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_context_1a0_state(void)
{
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t captured_context[] = { 0x2c88abe0, 0x2c88ac20 };
    uint32_t captured_streams[16] = {
        0x2c88abe0, 0x2c88ac20, 0, 0, 0, 0, 0, 0,
        0xc, 0x4, 0, 0, 0, 0, 0, 0,
    };
    g_autofree gchar *trace_path = NULL;
    g_autofree gchar *trace = NULL;
    uint8_t commands[96] = { 0 };
    size_t command_size;
    QTestState *qts;
    int trace_fd;

    trace_fd = g_file_open_tmp("came-xts7-gpu-stream-state-XXXXXX",
                               &trace_path, NULL);
    g_assert_cmpint(trace_fd, >=, 0);
    close(trace_fd);
    unlink(trace_path);
    qts = qtest_initf("-machine came-xts7 -m 16M -d guest_errors "
                      "-trace enable=imx6_gpu_register_write "
                      "-trace file=%s", trace_path);
    qtest_writel(qts, ANATOP_PLL_USB1,
                 (qtest_readl(qts, ANATOP_PLL_USB1) & ~(1U << 16)) |
                 (1U << 12));
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | 1U);
    uint32_t cbcmr = qtest_readl(qts, CCM_CBCMR);
    cbcmr &= ~((3U << 8) | (7U << 29) | (3U << 4) | (7U << 26));
    cbcmr |= (2U << 8) | (2U << 4);
    qtest_writel(qts, CCM_CBCMR, cbcmr);
    qtest_writel(qts, CCM_CCGR1,
                 qtest_readl(qts, CCM_CCGR1) | (3U << 26));
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

    command_size = gpu_append_gc880_load_state(commands, 0, 0x680 / 4, 2,
                                                false, captured_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x680), ==,
                    captured_context[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x684), ==,
                    captured_context[1]);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x680 / 4, 16,
                                                false, captured_streams);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address + 0x100, commands,
                              command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + 0x100 + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    uint32_t completed_dma = command_address + 0x100 + command_size;

    captured_streams[8] = 0x1000c;
    captured_streams[0] = 0x2c88ac00;
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x680 / 4, 16,
                                                false, captured_streams);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address + 0x200, commands,
                              command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, completed_dma);
    g_assert_false(qtest_get_irq(qts, 9));

    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x680 / 4, 1,
                                                false, captured_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address + 0x300, commands,
                              command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, completed_dma);
    g_assert_false(qtest_get_irq(qts, 9));

    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x684 / 4, 2,
                                                false, captured_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address + 0x400, commands,
                              command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, completed_dma);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x680), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x684), ==, 0);
    qtest_quit(qts);
    g_assert_true(g_file_get_contents(trace_path, &trace, NULL, NULL));
    g_assert_nonnull(strstr(trace,
                            "write offset 0x680 value 0x2c88abe0"));
    g_assert_null(strstr(trace,
                         "write offset 0x680 value 0x2c88ac00"));
    unlink(trace_path);
}

static void test_came_xts7_gpu_3d_context_1a8_state(void)
{
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t captured_context[] = { 0x10, 0x4 };
    const uint32_t captured_context_12_4[] = { 0xc, 0x4 };
    const uint32_t captured_stride8_context[] = { 0x8, 0x8 };
    const uint32_t zero_context = 0;
    const uint32_t invalid_context[] = { 0x11, 0x4 };
    const uint32_t invalid_stride8_context[] = { 0x8, 0x4 };
    uint8_t commands[40] = { 0 };
    size_t command_size;
    QTestState *qts;

    qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

    command_size = gpu_append_gc880_load_state(commands, 0, 0x6a0 / 4, 2,
                                                false, captured_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a0), ==,
                    captured_context[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a4), ==,
                    captured_context[1]);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(
        commands, 0, 0x6a0 / 4, 2, false, captured_context_12_4);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a0), ==,
                    captured_context_12_4[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a4), ==,
                    captured_context_12_4[1]);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(
        commands, 0, 0x6a0 / 4, 2, false, captured_stride8_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a0), ==,
                    captured_stride8_context[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a4), ==,
                    captured_stride8_context[1]);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Preserve the generic zero-valued context write path. */
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x6a0 / 4, 1,
                                                false, &zero_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6a4), ==, 0);
    qtest_quit(qts);

    qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x6a0 / 4, 2,
                                                false, invalid_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(
        commands, 0, 0x6a0 / 4, 2, false, invalid_stride8_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_quit(qts);
    qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x6a0 / 4, 1,
                                                false, captured_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_quit(qts);
    qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x6a4 / 4, 2,
                                                false, captured_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_context_191_state(void)
{
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t captured_context[] = { 0, 0 };
    const uint32_t opaque_context[] = { 0x12345678, 0x9abcdef0 };
    const uint32_t zero_context = 0;
    const uint32_t zero_context_block[4] = { 0 };
    const uint32_t captured_restore_block[4] = {
        0x2c88b460, 1, 0, 0,
    };
    const struct {
        unsigned offset;
        unsigned count;
        uint32_t values[4];
    } invalid[] = {
        { 0x644 / 4, 1, { 1, 0 } },
        { 0x648 / 4, 2, { 0, 0 } },
        { 0x644 / 4, 4, { 0x2c88b460, 0, 0, 0 } },
        { 0x644 / 4, 4, { 0x2c88b460, 2, 0, 0 } },
        { 0x644 / 4, 4, { 0x2c88b460, 3, 0, 0 } },
        { 0x644 / 4, 4, { 0x2c88b460, 1, 1, 0 } },
        { 0x644 / 4, 4, { 0x2c88b461, 1, 0, 0 } },
    };
    uint8_t commands[40] = { 0 };
    size_t command_size;
    QTestState *qts;

    qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

    command_size = gpu_append_gc880_load_state(commands, 0, 0x644 / 4, 2,
                                                false, captured_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x644), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x648), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x644 / 4, 2,
                                                false, opaque_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x644), ==,
                    opaque_context[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x648), ==,
                    opaque_context[1]);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Keep the existing generic one-word zero context write behavior. */
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x644 / 4, 1,
                                                false, &zero_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Retain the pre-existing four-word zero context restore behavior. */
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x644 / 4, 4,
                                                false, zero_context_block);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    /* The captured four-word restore feeds the indexed draw state. */
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(
        commands, 0, 0x644 / 4, ARRAY_SIZE(captured_restore_block), false,
        captured_restore_block);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x644), ==,
                    captured_restore_block[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x648), ==,
                    captured_restore_block[1]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x64c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x650), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Ensure reset clears nonzero values after the zero restore checks. */
    memset(commands, 0, sizeof(commands));
    command_size = gpu_append_gc880_load_state(commands, 0, 0x644 / 4, 2,
                                                false, opaque_context);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x644), ==,
                    opaque_context[0]);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x648), ==,
                    opaque_context[1]);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x644), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x648), ==, 0);
    qtest_quit(qts);

    for (unsigned i = 0; i < ARRAY_SIZE(invalid); i++) {
        memset(commands, 0, sizeof(commands));
        qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
        qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
        qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);

        command_size = gpu_append_gc880_load_state(
            commands, 0, invalid[i].offset, invalid[i].count, false,
            invalid[i].values);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0xe01, 1, false, &event);
        stl_le_p(commands + command_size, 2U << 27);
        command_size += 8;
        gpu_submit_gc880_commands(qts, command_address, commands,
                                  command_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
        qtest_quit(qts);
    }
}

static void test_came_xts7_gpu_captured_state_381c(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t event_mask = 1U << 29;
    const uint32_t state_values[] = { 1, 0, 4, 4 };
    const uint32_t event = (1U << 5) | 29;
    uint8_t commands[40] = { 0 };
    size_t command_size;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    command_size = gpu_append_gc880_load_state(commands, 0,
                                                0x3814 / 4,
                                                ARRAY_SIZE(state_values),
                                                false, state_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3814), ==, 1);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3818), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x381c), ==, 4);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3820), ==, 4);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_mask);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3814), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x381c), ==, 0);
    qtest_quit(qts);

    /* Accept only the captured base/reuse configurations for 0x3814. */
    for (uint32_t value = 0; value < 3; value++) {
        const uint32_t invalid_configs[] = { 3, 0x10, 0x31 };
        uint32_t invalid_config = invalid_configs[value];

        qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
        qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
        qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
        memset(commands, 0, sizeof(commands));
        command_size = gpu_append_gc880_load_state(
            commands, 0, 0x3814 / 4, 1, false, &invalid_config);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0xe01, 1, false, &event);
        stl_le_p(commands + command_size, 2U << 27);
        command_size += 8;
        gpu_submit_gc880_commands(qts, command_address, commands,
                                  command_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
        qtest_quit(qts);
    }

    for (uint32_t value = 3; value <= 5; value += 2) {
        qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
        qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
        qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
        {
            uint32_t rejected[] = { 1, 0, value, 0 };

            memset(commands, 0, sizeof(commands));
            command_size = gpu_append_gc880_load_state(
                commands, 0, 0x3814 / 4, ARRAY_SIZE(rejected), false,
                rejected);
        }
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0xe01, 1, false, &event);
        stl_le_p(commands + command_size, 2U << 27);
        command_size += 8;
        gpu_submit_gc880_commands(qts, command_address, commands,
                                  command_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
        qtest_quit(qts);
    }

    /* The next word after the captured pair remains unsupported. */
    qts = qtest_init("-machine came-xts7 -m 16M -d guest_errors");
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_mask);
    {
        const uint32_t adjacent[] = { 4 };

        memset(commands, 0, sizeof(commands));
        command_size = gpu_append_gc880_load_state(commands, 0,
                                                    0x3824 / 4, 1, false,
                                                    adjacent);
    }
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void gpu_submit_event(QTestState *qts, uint64_t core_base,
                             uint64_t command_address, uint32_t value)
{
    uint8_t commands[16] = { 0 };

    stl_le_p(commands, (1U << 27) | (1U << 16) | 0xe01);
    stl_le_p(commands + 4, value);
    stl_le_p(commands + 8, 2U << 27);
    qtest_memwrite(qts, command_address, commands, sizeof(commands));
    qtest_writel(qts, core_base + 0x654, command_address);
    qtest_writel(qts, core_base + 0x658, (1U << 16) | 2);
}

static void test_came_xts7_gpu_3d_resolve_copy(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x2000;
    const uint64_t source_address = RAM_BASE + 0x10000;
    const uint64_t dest_address = source_address + 8;
    const uint32_t event_irq = 1U << 29;
    uint8_t commands[128] = { 0 };
    uint8_t source[32] = { 0 };
    uint8_t dest[32];
    const uint32_t config = 0x606;
    const uint32_t source_addr = source_address;
    const uint32_t source_stride = 12;
    const uint32_t dest_addr = dest_address;
    const uint32_t dest_stride = 16;
    const uint32_t window_size = (2U << 16) | 2U;
    const uint32_t extra_config = 0x00100000;
    const uint32_t kicker = 0xbadabeeb;
    const uint32_t event = (1U << 5) | 29;
    size_t command_size = 0;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
    memset(source, 0xaa, sizeof(source));
    source[0] = 0x10;
    source[1] = 0x21;
    source[2] = 0x32;
    source[3] = 0xff;
    source[4] = 0x43;
    source[5] = 0x54;
    source[6] = 0x65;
    source[7] = 0xff;
    source[12] = 0x76;
    source[13] = 0x87;
    source[14] = 0x98;
    source[15] = 0xff;
    source[16] = 0xa9;
    source[17] = 0xba;
    source[18] = 0xcb;
    source[19] = 0xff;
    memset(dest, 0xaa, sizeof(dest));
    qtest_memwrite(qts, source_address, source, sizeof(source));

    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1604 / 4, 1, false,
                                                &config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1608 / 4, 1, false,
                                                &source_addr);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x160c / 4, 1, false,
                                                &source_stride);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1610 / 4, 1, false,
                                                &dest_addr);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1614 / 4, 1, false,
                                                &dest_stride);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1620 / 4, 1, false,
                                                &window_size);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x16a0 / 4, 1, false,
                                                &extra_config);
    {
        const uint32_t pipe_offset = 0;

        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x1700 / 4, 1, false,
                                                    &pipe_offset);
    }
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1600 / 4, 1, false,
                                                &kicker);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false,
                                                &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1608), ==,
                    source_address);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x160c), ==,
                    source_stride);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1610), ==,
                    dest_address);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1614), ==,
                    dest_stride);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x16a0), ==,
                    extra_config);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1700), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1600), ==,
                    kicker);
    qtest_memread(qts, dest_address, dest, sizeof(dest));
    g_assert_cmphex(dest[0], ==, 0x10);
    g_assert_cmphex(dest[1], ==, 0x21);
    g_assert_cmphex(dest[2], ==, 0x32);
    g_assert_cmphex(dest[3], ==, 0xff);
    g_assert_cmphex(dest[4], ==, 0x43);
    g_assert_cmphex(dest[5], ==, 0x54);
    g_assert_cmphex(dest[6], ==, 0x65);
    g_assert_cmphex(dest[7], ==, 0xff);
    g_assert_cmphex(dest[16], ==, 0x76);
    g_assert_cmphex(dest[17], ==, 0x87);
    g_assert_cmphex(dest[18], ==, 0x98);
    g_assert_cmphex(dest[19], ==, 0xff);
    g_assert_cmphex(dest[20], ==, 0xa9);
    g_assert_cmphex(dest[21], ==, 0xba);
    g_assert_cmphex(dest[22], ==, 0xcb);
    g_assert_cmphex(dest[23], ==, 0xff);
    g_assert_cmphex(dest[8], ==, 0xa9);
    g_assert_cmphex(dest[15], ==, 0xaa);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_irq);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Bit 0 clear is consumed without executing the configured resolve. */
    {
        const uint32_t no_kick = kicker & ~1U;
        uint8_t expected[sizeof(dest)];

        memset(dest, 0xaa, sizeof(dest));
        memcpy(expected, dest, sizeof(dest));
        qtest_memwrite(qts, dest_address, dest, sizeof(dest));
        command_size = 0;
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x1604 / 4, 1, false,
                                                    &config);
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x1608 / 4, 1, false,
                                                    &source_addr);
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x160c / 4, 1, false,
                                                    &source_stride);
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x1610 / 4, 1, false,
                                                    &dest_addr);
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x1614 / 4, 1, false,
                                                    &dest_stride);
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x1620 / 4, 1, false,
                                                    &window_size);
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x16a0 / 4, 1, false,
                                                    &extra_config);
        {
            const uint32_t pipe_offset = 0;

            command_size = gpu_append_gc880_load_state(
                commands, command_size, 0x1700 / 4, 1, false, &pipe_offset);
        }
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                    0x1600 / 4, 1, false,
                                                    &no_kick);
        stl_le_p(commands + command_size, 2U << 27);
        command_size += 8;
        gpu_submit_gc880_commands(qts, command_address, commands, command_size);
        qtest_memread(qts, dest_address, dest, sizeof(dest));
        g_assert_cmpmem(dest, sizeof(dest), expected, sizeof(expected));
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        command_address + command_size);
        g_assert_false(qtest_get_irq(qts, 9));
    }
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1600), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x16a0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static size_t gpu_build_gc880_tiled_resolve_commands(
    uint8_t *commands, uint32_t source_addr, uint32_t source_stride,
    uint32_t dest_addr, uint32_t dest_stride, uint32_t width,
    uint32_t height)
{
    const uint32_t config = 0x686;
    const uint32_t window_size = (height << 16) | width;
    const uint32_t dither[2] = { UINT32_MAX, UINT32_MAX };
    const uint32_t clear_control = 0;
    const uint32_t extra_config = 0x00100000;
    const uint32_t pipe_offset = 0;
    const uint32_t kicker = 0xbadabeeb;
    const uint32_t event = (1U << 5) | 29;
    size_t command_size = 0;

    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1604 / 4, 1, false,
                                                &config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1608 / 4, 1, false,
                                                &source_addr);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x160c / 4, 1, false,
                                                &source_stride);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1610 / 4, 1, false,
                                                &dest_addr);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1614 / 4, 1, false,
                                                &dest_stride);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1620 / 4, 1, false,
                                                &window_size);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1630 / 4, 2, false,
                                                dither);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x163c / 4, 1, false,
                                                &clear_control);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x16a0 / 4, 1, false,
                                                &extra_config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1700 / 4, 1, false,
                                                &pipe_offset);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1600 / 4, 1, false,
                                                &kicker);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0xe01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    return command_size + 8;
}

static void test_came_xts7_gpu_3d_resolve_captured_tiled(void)
{
    enum { DEST_GUARD = 32 };
    static const struct {
        uint32_t width;
        uint32_t height;
        uint32_t source_stride;
        uint32_t source_pitch;
        uint32_t dest_stride;
    } captured[] = {
        { 704, 152, 0x0c00, 0x3000, 0x0c00 },
        { 544, 180, 0x2200, 0x2200, 0x0c00 },
        { 704, 180, 0x2c00, 0x2c00, 0x0c00 },
    };
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x2000;
    const uint32_t source_address = RAM_BASE + 0x30000;
    const uint32_t dest_buffer_address = RAM_BASE + 0x120000;
    const uint32_t dest_address = dest_buffer_address + DEST_GUARD;
    const uint32_t event_irq = 1U << 29;
    uint8_t commands[256] = { 0 };

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    for (size_t case_index = 0; case_index < ARRAY_SIZE(captured);
         case_index++) {
        uint32_t width = captured[case_index].width;
        uint32_t height = captured[case_index].height;
        uint32_t source_stride = captured[case_index].source_stride;
        uint32_t source_pitch = captured[case_index].source_pitch;
        uint32_t dest_stride = captured[case_index].dest_stride;
        uint32_t source_size = source_pitch * (height / 4);
        uint32_t dest_buffer_size = height * dest_stride + 2 * DEST_GUARD;
        uint8_t *source = g_malloc(source_size);
        uint8_t *source_readback = g_malloc(source_size);
        uint8_t *dest = g_malloc(dest_buffer_size);
        uint8_t *expected = g_malloc(dest_buffer_size);
        size_t command_size;

        memset(source, 0x5a, source_size);
        memset(dest, 0xa5, dest_buffer_size);
        memset(expected, 0xa5, dest_buffer_size);
        for (uint32_t y = 0; y < height; y++) {
            for (uint32_t x = 0; x < width; x++) {
                uint32_t tile_offset = (y / 4) * source_pitch +
                                       (x / 4) * 64 +
                                       ((y & 3) * 4 + (x & 3)) * 4;
                uint8_t value[4] = { (uint8_t)x, (uint8_t)y,
                                     (uint8_t)(x ^ y), 0xff };

                memcpy(source + tile_offset, value, sizeof(value));
                memcpy(expected + DEST_GUARD + y * dest_stride + x * 4,
                       value, sizeof(value));
            }
        }
        qtest_memwrite(qts, source_address, source, source_size);
        qtest_memwrite(qts, dest_buffer_address, dest, dest_buffer_size);
        qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
        memset(commands, 0, sizeof(commands));
        command_size = gpu_build_gc880_tiled_resolve_commands(
            commands, source_address, source_stride, dest_address, dest_stride,
            width, height);
        gpu_submit_gc880_commands(qts, command_address, commands,
                                  command_size);

        qtest_memread(qts, dest_buffer_address, dest, dest_buffer_size);
        g_assert_cmpmem(dest, dest_buffer_size, expected, dest_buffer_size);
        qtest_memread(qts, source_address, source_readback, source_size);
        g_assert_cmpmem(source_readback, source_size, source, source_size);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        command_address + command_size);
        g_assert_true(qtest_get_irq(qts, 9));
        g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                        event_irq);
        g_assert_false(qtest_get_irq(qts, 9));

        qtest_system_reset(qts);
        g_free(expected);
        g_free(dest);
        g_free(source_readback);
        g_free(source);
    }

    /* An uncaptured stride leaves output intact and prevents the EVENT. */
    {
        const uint32_t width = 848, height = 112;
        const uint32_t source_stride = 0x34fc;
        const uint32_t dest_stride = 0x1000;
        const uint32_t dest_buffer_size = height * dest_stride +
                                          2 * DEST_GUARD;
        uint8_t *dest = g_malloc(dest_buffer_size);
        uint8_t *expected = g_malloc(dest_buffer_size);
        size_t command_size;

        memset(dest, 0xa5, dest_buffer_size);
        memcpy(expected, dest, dest_buffer_size);
        qtest_memwrite(qts, dest_buffer_address, dest, dest_buffer_size);
        qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
        memset(commands, 0, sizeof(commands));
        command_size = gpu_build_gc880_tiled_resolve_commands(
            commands, source_address, source_stride, dest_address, dest_stride,
            width, height);
        gpu_submit_gc880_commands(qts, command_address, commands,
                                  command_size);
        qtest_memread(qts, dest_buffer_address, dest, dest_buffer_size);
        g_assert_cmpmem(dest, dest_buffer_size, expected, dest_buffer_size);
        g_assert_false(qtest_get_irq(qts, 9));
        g_free(expected);
        g_free(dest);
    }
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_resolve_clear(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x2000;
    const uint64_t dest_address = RAM_BASE + 0x11000;
    const uint32_t event_irq = 1U << 29;
    const uint32_t config = 0x606;
    const uint32_t dest_addr = dest_address;
    const uint32_t dest_stride = 12;
    const uint32_t window_size = (2U << 16) | 2U;
    const uint32_t clear_control = 0x0001ffff;
    const uint32_t extra_config = 0x00100000;
    const uint32_t fill = 0x55555555;
    const uint32_t kicker = 0xbadabeeb;
    const uint32_t event = (1U << 5) | 29;
    uint8_t commands[160] = { 0 };
    uint8_t dest[32];
    size_t command_size = 0;

    memset(dest, 0xaa, sizeof(dest));
    qtest_memwrite(qts, dest_address, dest, sizeof(dest));
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1604 / 4, 1, false,
                                                &config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1610 / 4, 1, false,
                                                &dest_addr);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1614 / 4, 1, false,
                                                &dest_stride);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1620 / 4, 1, false,
                                                &window_size);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x163c / 4, 1, false,
                                                &clear_control);
    /* The captured single-pipe command writes only FILL_VALUE[0]. */
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1640 / 4, 1, false, &fill);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x16a0 / 4, 1, false,
                                                &extra_config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1600 / 4, 1, false,
                                                &kicker);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false,
                                                &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x16a0), ==,
                    extra_config);
    qtest_memread(qts, dest_address, dest, sizeof(dest));
    for (unsigned int row = 0; row < 2; row++) {
        for (unsigned int x = 0; x < 8; x++) {
            g_assert_cmphex(dest[row * dest_stride + x], ==, 0x55);
        }
        for (unsigned int x = 8; x < dest_stride; x++) {
            g_assert_cmphex(dest[row * dest_stride + x], ==, 0xaa);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_irq);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x163c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x16a0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_resolve_captured_clear(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x2000;
    const uint64_t dest_address = RAM_BASE + 0x20000;
    const uint32_t event_irq = 1U << 29;
    const uint32_t config = 0x20000686;
    const uint32_t dest_addr = dest_address;
    const uint32_t dest_stride = 0x200;
    const uint32_t window_size = (20U << 16) | 128U;
    const uint32_t clear_control = 0x0001ffff;
    const uint32_t extra_config = 0x00100000;
    const uint32_t fill = 0x55555555;
    const uint32_t kicker = 0xbadabeeb;
    const uint32_t event = (1U << 5) | 29;
    uint8_t commands[160] = { 0 };
    uint8_t dest[128 * 20 * 4 + 32];
    size_t command_size = 0;

    memset(dest, 0xaa, sizeof(dest));
    qtest_memwrite(qts, dest_address, dest, sizeof(dest));
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1604 / 4, 1, false,
                                                &config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1610 / 4, 1, false,
                                                &dest_addr);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1614 / 4, 1, false,
                                                &dest_stride);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1620 / 4, 1, false,
                                                &window_size);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x163c / 4, 1, false,
                                                &clear_control);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1640 / 4, 1, false, &fill);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x16a0 / 4, 1, false,
                                                &extra_config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1600 / 4, 1, false,
                                                &kicker);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==,
                    config);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1610), ==,
                    dest_addr);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1614), ==,
                    dest_stride);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1620), ==,
                    window_size);
    qtest_memread(qts, dest_address, dest, sizeof(dest));
    for (unsigned int i = 0; i < 128 * 20 * 4; i++) {
        g_assert_cmphex(dest[i], ==, 0x55);
    }
    for (unsigned int i = 128 * 20 * 4; i < sizeof(dest); i++) {
        g_assert_cmphex(dest[i], ==, 0xaa);
    }
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_irq);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    memset(dest, 0xaa, sizeof(dest));
    qtest_memwrite(qts, dest_address, dest, sizeof(dest));
    {
        const uint32_t copy_mode = 0;

        command_size = 0;
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x1604 / 4, 1, false, &config);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x1610 / 4, 1, false, &dest_addr);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x1614 / 4, 1, false, &dest_stride);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x1620 / 4, 1, false, &window_size);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x163c / 4, 1, false, &copy_mode);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x1640 / 4, 1, false, &fill);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x16a0 / 4, 1, false, &extra_config);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x1600 / 4, 1, false, &kicker);
        command_size = gpu_append_gc880_load_state(
            commands, command_size, 0x0e01, 1, false, &event);
        stl_le_p(commands + command_size, 2U << 27);
        command_size += 8;

        qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
        gpu_submit_gc880_commands(qts, command_address, commands,
                                  command_size);
        qtest_memread(qts, dest_address, dest, sizeof(dest));
        for (unsigned int i = 0; i < sizeof(dest); i++) {
            g_assert_cmphex(dest[i], ==, 0xaa);
        }
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
        g_assert_false(qtest_get_irq(qts, 9));
    }
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1610), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1614), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_large_link_resolve(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x2000;
    const uint64_t continuation_address = RAM_BASE + 0x8000;
    const uint64_t dest_address = RAM_BASE + 0x20000;
    const uint32_t event_irq = 1U << 29;
    const uint32_t event = (1U << 5) | 29;
    const uint32_t config = 0x20000686;
    const uint32_t dest_addr = dest_address;
    const uint32_t dest_stride = 0x200;
    const uint32_t window_size = (20U << 16) | 128U;
    const uint32_t clear_control = 0x0001ffff;
    const uint32_t extra_config = 0x00100000;
    const uint32_t fill = 0x55555555;
    const uint32_t kicker = 0xbadabeeb;
    const uint32_t target_prefetch = 2445;
    const uint32_t preceding_prefetch = 2992;
    uint8_t link[8];
    uint8_t commands[160] = { 0 };
    uint8_t dest[128 * 20 * 4 + 32];
    size_t command_size = 0;

    memset(dest, 0xaa, sizeof(dest));
    qtest_memwrite(qts, dest_address, dest, sizeof(dest));
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1604 / 4, 1, false,
                                                &config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1610 / 4, 1, false,
                                                &dest_addr);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1614 / 4, 1, false,
                                                &dest_stride);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1620 / 4, 1, false,
                                                &window_size);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x163c / 4, 1, false,
                                                &clear_control);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1640 / 4, 1, false, &fill);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x16a0 / 4, 1, false,
                                                &extra_config);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x1600 / 4, 1, false,
                                                &kicker);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                                0x0e01, 1, false, &event);
    stl_le_p(commands + command_size, 2U << 27);
    command_size += 8;

    /* Captured XTS7 link header and aggregate segment sizes. */
    stl_le_p(link, (8U << 27) | target_prefetch);
    stl_le_p(link + 4, continuation_address);
    qtest_memwrite(qts, command_address, link, sizeof(link));
    qtest_memwrite(qts, continuation_address, commands, command_size);

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_irq);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_address);
    qtest_writel(qts, GPU3D_FE_CONTROL,
                 (1U << 16) | preceding_prefetch);

    qtest_memread(qts, dest_address, dest, sizeof(dest));
    for (unsigned int i = 0; i < 128 * 20 * 4; i++) {
        g_assert_cmphex(dest[i], ==, 0x55);
    }
    for (unsigned int i = 128 * 20 * 4; i < sizeof(dest); i++) {
        g_assert_cmphex(dest[i], ==, 0xaa);
    }
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    continuation_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_irq);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static size_t gpu_build_pixel_event(uint8_t *commands, uint32_t event,
                                    uint32_t delay_state_value)
{
    uint32_t words[] = {
        (1U << 27) | (1U << 16) | 0xe01,
        (1U << 6) | event,
        (1U << 27) | (5U << 16) | 0x100,
        delay_state_value,
        delay_state_value,
        delay_state_value,
        delay_state_value,
        delay_state_value,
        2U << 27,
        0,
    };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(words); i++) {
        stl_le_p(commands + i * sizeof(uint32_t), words[i]);
    }
    return sizeof(words);
}

static void test_came_xts7_gpu_2d_fe_tile_status_flush(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x3000;
    const uint32_t event_irq = 1U << 5;
    uint32_t commands[] = {
        (1U << 27) | (1U << 16) | (0x1650 / 4), 1,
        (1U << 27) | (1U << 16) | (0x3808 / 4), 0x701,
        9U << 27, 0x705,
        (1U << 27) | (1U << 16) | 0xe01, (1U << 5) | 5,
        2U << 27, 0,
    };
    uint32_t bad_commands[] = {
        (1U << 27) | (1U << 16) | (0x1650 / 4), 1,
        (1U << 27) | (1U << 16) | (0x3808 / 4), 0x701,
        9U << 27, 0x701,
        (1U << 27) | (1U << 16) | 0xe01, (1U << 5) | 5,
        2U << 27, 0,
    };

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU2D_IRQ_ENABLE, event_irq);
    gpu_submit_commands(qts, command_address, (uint8_t *)commands,
                        sizeof(commands));

    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x3808), ==, 0x701);
    g_assert_true(qtest_get_irq(qts, 10));
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, event_irq);
    g_assert_false(qtest_get_irq(qts, 10));

    qtest_system_reset(qts);
    gpu_submit_commands(qts, command_address, (uint8_t *)bad_commands,
                        sizeof(bad_commands));
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 10));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_event_irq(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t gc320_command = RAM_BASE + 0x1000;
    const uint64_t gc880_command = RAM_BASE + 0x2000;
    uint8_t gc880_pixel_commands[40] = { 0 };
    uint8_t gc320_pixel_commands[40] = { 0 };
    uint8_t gc880_short_delay[sizeof(uint32_t) * 6] = { 0 };
    const uint32_t event_bit = 1U << 5;
    const uint32_t gc880_event_bit = 1U << 29;
    size_t gc880_pixel_size;
    size_t gc320_pixel_size;
    uint32_t dma_before_invalid_event;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ENABLE), ==, 0);
    /* Target bit 3 tells the HAL not to append the optional delay states. */
    g_assert_cmphex(qtest_readl(qts, GPU3D_CHIP_MINOR_FEATURES1), ==,
                    0xeefbf2d9);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x038), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    g_assert_false(qtest_get_irq(qts, 10));

    /* GC320 command event asserts SPI 10, and ACK is clear on read. */
    qtest_writel(qts, GPU2D_IRQ_ENABLE, event_bit);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 5);
    g_assert_true(qtest_get_irq(qts, 10));
    g_assert_false(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, event_bit);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 10));

    /* A masked pending event is delivered when its enable bit is set. */
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 0);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 6);
    g_assert_false(qtest_get_irq(qts, 10));
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 1U << 6);
    g_assert_true(qtest_get_irq(qts, 10));
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 0);
    g_assert_false(qtest_get_irq(qts, 10));
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 1U << 6);
    g_assert_true(qtest_get_irq(qts, 10));
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==,
                    1U << 6);
    g_assert_false(qtest_get_irq(qts, 10));

    /* GC880 command-destination event has independent status and SPI 9. */
    qtest_writel(qts, GPU3D_IRQ_ENABLE, gc880_event_bit);
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_false(qtest_get_irq(qts, 10));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    gc880_event_bit);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Short pixel event completes and raises the GC880 event interrupt. */
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 6) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_command + 16);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    gc880_event_bit);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Explicit five-word zero padding remains accepted by the FE. */
    gc880_pixel_size = gpu_build_pixel_event(
        gc880_pixel_commands, 29, 0);
    qtest_memwrite(qts, gc880_command, gc880_pixel_commands,
                   gc880_pixel_size);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, gc880_command);
    qtest_writel(qts, GPU3D_FE_CONTROL,
                 (1U << 16) | (gc880_pixel_size / 8));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_command + gc880_pixel_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    gc880_event_bit);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Nonzero delay data is rejected and does not complete END. */
    dma_before_invalid_event = qtest_readl(qts, GPU3D_FE_DMA_ADDRESS);
    gc880_pixel_size = gpu_build_pixel_event(
        gc880_pixel_commands, 29, 1);
    qtest_memwrite(qts, gc880_command, gc880_pixel_commands,
                   gc880_pixel_size);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, gc880_command);
    qtest_writel(qts, GPU3D_FE_CONTROL,
                 (1U << 16) | (gc880_pixel_size / 8));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    dma_before_invalid_event);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    gc880_event_bit);
    g_assert_false(qtest_get_irq(qts, 9));

    /* The spacing range rejects a one-state packet even when its data is 0. */
    stl_le_p(gc880_short_delay, (1U << 27) | (1U << 16) | 0xe01);
    stl_le_p(gc880_short_delay + 4, (1U << 6) | 29);
    stl_le_p(gc880_short_delay + 8, (1U << 27) | (1U << 16) | 0x100);
    stl_le_p(gc880_short_delay + 16, 2U << 27);
    dma_before_invalid_event = qtest_readl(qts, GPU3D_FE_DMA_ADDRESS);
    qtest_memwrite(qts, gc880_command, gc880_short_delay,
                   sizeof(gc880_short_delay));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, gc880_command);
    qtest_writel(qts, GPU3D_FE_CONTROL,
                 (1U << 16) | (sizeof(gc880_short_delay) / 8));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    dma_before_invalid_event);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    gc880_event_bit);
    g_assert_false(qtest_get_irq(qts, 9));

    /* The spacing range rejects a five-state packet at the wrong index. */
    gc880_pixel_size = gpu_build_pixel_event(
        gc880_pixel_commands, 29, 0);
    stl_le_p(gc880_pixel_commands + 8,
             (1U << 27) | (5U << 16) | 0x101);
    dma_before_invalid_event = qtest_readl(qts, GPU3D_FE_DMA_ADDRESS);
    qtest_memwrite(qts, gc880_command, gc880_pixel_commands,
                   gc880_pixel_size);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, gc880_command);
    qtest_writel(qts, GPU3D_FE_CONTROL,
                 (1U << 16) | (gc880_pixel_size / 8));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    dma_before_invalid_event);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    gc880_event_bit);
    g_assert_false(qtest_get_irq(qts, 9));

    /* The HAL's padded pixel event completes and latches while masked. */
    gc320_pixel_size = gpu_build_pixel_event(
        gc320_pixel_commands, 3, 0);
    qtest_memwrite(qts, gc320_command, gc320_pixel_commands,
                   gc320_pixel_size);
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, gc320_command);
    qtest_writel(qts, GPU2D_FE_CONTROL,
                 (1U << 16) | (gc320_pixel_size / 8));
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_command + gc320_pixel_size);
    g_assert_false(qtest_get_irq(qts, 10));
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 1U << 3);
    g_assert_true(qtest_get_irq(qts, 10));
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 0);
    g_assert_false(qtest_get_irq(qts, 10));
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 1U << 3);
    g_assert_true(qtest_get_irq(qts, 10));
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==,
                    1U << 3);
    g_assert_false(qtest_get_irq(qts, 10));

    /* Reserved EVENT payload bits are rejected without latching status. */
    dma_before_invalid_event = qtest_readl(qts, GPU2D_FE_DMA_ADDRESS);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | (1U << 8) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    dma_before_invalid_event);
    g_assert_false(qtest_get_irq(qts, 10));

    qtest_writel(qts, GPU2D_IRQ_ENABLE, 1U << 5);
    gc320_pixel_size = gpu_build_pixel_event(
        gc320_pixel_commands, 5, 0);
    qtest_memwrite(qts, gc320_command, gc320_pixel_commands,
                   gc320_pixel_size);
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, gc320_command);
    qtest_writel(qts, GPU2D_FE_CONTROL,
                 (1U << 16) | (gc320_pixel_size / 8));
    g_assert_true(qtest_get_irq(qts, 10));
    qtest_writel(qts, GPU3D_IRQ_ENABLE, gc880_event_bit);
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 6) | 29);
    g_assert_true(qtest_get_irq(qts, 9));
    qtest_system_reset(qts);
    g_assert_false(qtest_get_irq(qts, 9));
    g_assert_false(qtest_get_irq(qts, 10));
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_pgc_power(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t gc320_command = RAM_BASE + 0x1000;
    const uint64_t gc880_command = RAM_BASE + 0x2000;
    const uint64_t clear_command = RAM_BASE + 0x3000;
    const uint64_t dest = RAM_BASE + 0x4000;
    uint8_t clear_commands[GPU2D_DRAW2D_COMMAND_SIZE];
    uint32_t initial[8 * 4];
    size_t clear_size;
    uint32_t gc320_dma;
    uint32_t gc880_dma;
    unsigned int x, y;

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 1U << 5);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PUPSCR), ==,
                    0x00000f01);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PDNSCR), ==,
                    0x00000101);

    /* PCR clear makes PDN_REQ self-clear without switching off the domain. */
    qtest_writel(qts, GPC_BASE + GPC_CNTR, 1);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 0);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_command + 16);
    g_assert_true(qtest_get_irq(qts, 10));
    (void)qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE);
    g_assert_false(qtest_get_irq(qts, 10));
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_command + 16);
    g_assert_true(qtest_get_irq(qts, 9));
    (void)qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE);
    g_assert_false(qtest_get_irq(qts, 9));

    gc320_dma = qtest_readl(qts, GPU2D_FE_DMA_ADDRESS);
    gc880_dma = qtest_readl(qts, GPU3D_FE_DMA_ADDRESS);
    for (unsigned int i = 0; i < ARRAY_SIZE(initial); i++) {
        initial[i] = 0xa5a5a5a5;
    }
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    clear_size = gpu_build_draw2d_clear(
        clear_commands, dest, 32, 5, (1U << 16) | 1, (4U << 16) | 6,
        0xff, 0xff123456, 0xff123456, 0, (3U << 16) | 5);

    /* Enabled PDN_REQ gates both FEs and sets the documented PSR latch. */
    qtest_writel(qts, GPC_BASE + GPC_GPU_PGC_CTRL, 1);
    qtest_writel(qts, GPC_BASE + GPC_CNTR, 1);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 1);
    qtest_memwrite(qts, clear_command, clear_commands, clear_size);
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, clear_command);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | (clear_size / 8));
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, gc320_dma);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, gc880_dma);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    g_assert_false(qtest_get_irq(qts, 10));
    for (unsigned int i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, initial[i]);
    }

    /* PUP_REQ resumes both cores; PSR remains set until explicitly cleared. */
    qtest_writel(qts, GPC_BASE + GPC_CNTR, 1U << 1);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 1);
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, clear_command);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | (clear_size / 8));
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    clear_command + clear_size);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t expected = (y >= 1 && y < 3 && x >= 1 && x < 5) ?
                                0xff123456 : 0xa5a5a5a5;

            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 5);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_command + 16);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_command + 16);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_true(qtest_get_irq(qts, 10));
    (void)qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE);
    (void)qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE);
    g_assert_false(qtest_get_irq(qts, 9));
    g_assert_false(qtest_get_irq(qts, 10));

    qtest_writel(qts, GPC_BASE + GPC_GPU_SR, 1);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 0);
    qtest_writel(qts, GPC_BASE + GPC_GPU_PGC_CTRL, 0xffffffff);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PGC_CTRL), ==, 1);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PGC_CTRL), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PUPSCR), ==,
                    0x00000f01);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_PDNSCR), ==,
                    0x00000101);
    g_assert_cmphex(qtest_readl(qts, GPC_BASE + GPC_GPU_SR), ==, 0);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_command + 16);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_pgc_power_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    const uint64_t command_address = RAM_BASE + 0x1000;
    uint32_t value;

    fd = g_file_open_tmp("came-xts7-gpc-gpu-power-migration-XXXXXX",
                         &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);
    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, IMX6_GIC_QOM_PATH);
    qtest_irq_intercept_in(dst, IMX6_GIC_QOM_PATH);

    qtest_writel(src, GPC_BASE + GPC_GPU_PGC_CTRL, 1);
    qtest_writel(src, GPC_BASE + GPC_CNTR, 1);
    g_assert_cmphex(qtest_readl(src, GPC_BASE + GPC_GPU_SR), ==, 1);
    gpu_submit_event(src, IMX6_GPU_2D_BASE, command_address,
                     (1U << 5) | 5);
    g_assert_cmphex(qtest_readl(src, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(src, 10));

    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_GPU_PGC_CTRL), ==, 1);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_GPU_SR), ==, 1);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_CNTR), ==, 0x00100000);
    gpu_submit_event(dst, IMX6_GPU_2D_BASE, command_address,
                     (1U << 5) | 5);
    g_assert_cmphex(qtest_readl(dst, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(dst, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(dst, 10));

    qtest_writel(dst, GPC_BASE + GPC_CNTR, 1U << 1);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_GPU_SR), ==, 1);
    qtest_writel(dst, GPU2D_IRQ_ENABLE, 1U << 5);
    gpu_submit_event(dst, IMX6_GPU_2D_BASE, command_address,
                     (1U << 5) | 5);
    g_assert_cmphex(qtest_readl(dst, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + 16);
    g_assert_true(qtest_get_irq(dst, 10));
    value = qtest_readl(dst, GPU2D_IRQ_ACKNOWLEDGE);
    g_assert_cmphex(value, ==, 1U << 5);
    g_assert_false(qtest_get_irq(dst, 10));
    qtest_writel(dst, GPC_BASE + GPC_GPU_SR, 1);
    g_assert_cmphex(qtest_readl(dst, GPC_BASE + GPC_GPU_SR), ==, 0);

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

static void test_came_xts7_gpu_draw2d_clear(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_COMMAND_SIZE];
    uint8_t initial[8 * 4 * sizeof(uint32_t)];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0xff332211;
    size_t command_size;
    unsigned int x, y;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 5, (1U << 16) | 1, (4U << 16) | 6,
        0xff, color, color, 0, (3U << 16) | 5);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    gpu_submit_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_ADDRESS), ==, dest);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_STRIDE), ==, 32);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_CLIP_TOP_LEFT), ==,
                    (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_CLIP_BOTTOM_RIGHT), ==,
                    (4U << 16) | 6);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_CLEAR_BYTE_MASK), ==, 0xff);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_CLEAR_PIXEL_LOW), ==, color);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_CLEAR_PIXEL_HIGH), ==, color);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t expected = (y >= 1 && y < 3 && x >= 1 && x < 5) ?
                               color : 0xa5a5a5a5;
            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x04) & 1, ==, 1);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, dest + (1 * 8 + 1) * 4), ==, color);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_pattern_clear(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_COMMAND_SIZE];
    uint32_t initial[8];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color_low = 0xff332211;
    const uint32_t color_high = 0x88776655;
    size_t command_size;
    unsigned int x;

    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        initial[x] = 0xa5a5a5a5;
    }
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 5, 2, (1U << 16) | 8,
        0xff, color_low, color_high, 0, (1U << 16) | 7);
    gpu_submit_commands(qts, command_address, commands, command_size);

    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        uint32_t expected = (x >= 2 && x < 7) ?
                            ((x & 1) ? color_high : color_low) : initial[x];
        g_assert_cmphex(qtest_readl(qts, dest + x * sizeof(uint32_t)), ==,
                        expected);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 5, 1, (1U << 16) | 8,
        0xff, color_low, color_high, 0, (1U << 16) | 7);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * sizeof(uint32_t)), ==,
                        initial[x]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 5, 2, (1U << 16) | 8,
        0xff, color_low, color_high, 3, (1U << 16) | 7);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * sizeof(uint32_t)), ==,
                        initial[x]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_line(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_LINE_COMMAND_SIZE];
    uint32_t initial[8 * 6];
    const uint32_t points[] = {
        (1U << 16) | 1, (4U << 16) | 7,
        (5U << 16) | 0, (5U << 16) | 4,
        (0U << 16) | 6, (5U << 16) | 2,
    };
    bool expected[6][8] = { 0 };
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0xff123456;
    size_t command_size;
    unsigned int x, y;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_lines(
        commands, dest, 32, 5, color, 2, (6U << 16) | 6,
        points, ARRAY_SIZE(points) / 2);
    gpu_submit_commands(qts, command_address, commands, command_size);

    /* P1 is excluded; clip [2,6) x [0,6). */
    expected[2][2] = true;
    expected[2][3] = true;
    expected[3][4] = true;
    expected[3][5] = true;
    expected[5][2] = true;
    expected[5][3] = true;
    expected[1][5] = true;
    expected[2][4] = true;
    expected[3][4] = true;
    expected[4][3] = true;
    for (y = 0; y < 6; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t value = qtest_readl(qts, dest + (y * 8 + x) * 4);

            if (value != (expected[y][x] ? color : 0xa5a5a5a5)) {
                g_test_message("unexpected pixel at (%u,%u): 0x%08x",
                               x, y, value);
            }
            g_assert_cmphex(value, ==,
                           expected[y][x] ? color : 0xa5a5a5a5);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==,
                    (GPU2D_LINE_COMMAND << 12) | 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    memset(initial, 0x5a, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_lines(
        commands, dest, 32, 7, color, 2, (6U << 16) | 6,
        points, 1);
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, 0x5a5a5a5a);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_r5g6b5_line(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_LINE_COMMAND_SIZE];
    uint16_t initial[8 * 4];
    const uint32_t points[] = {
        (1U << 16) | 1, (1U << 16) | 6,
        0, (4U << 16) | 4,
    };
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0xffcc8844;
    const uint16_t rgb565 = ((0xcc >> 3) << 11) |
                            ((0x88 >> 2) << 5) | (0x44 >> 3);
    size_t command_size;
    unsigned int x, y;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_lines(
        commands, dest, 16, 4, color, 2, (4U << 16) | 7,
        points, ARRAY_SIZE(points) / 2);
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==,
                    (GPU2D_LINE_COMMAND << 12) | 4);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_PATTERN_CONFIG), ==, 4);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_PATTERN_FG_COLOR), ==, color);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_CLIP_TOP_LEFT), ==, 2);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_CLIP_BOTTOM_RIGHT), ==,
                    (4U << 16) | 7);

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            bool horizontal = y == 1 && x >= 2 && x < 6;
            bool diagonal = (y == 2 && x == 2) || (y == 3 && x == 3);
            uint16_t expected = horizontal || diagonal ? rgb565 : 0xa5a5;

            g_assert_cmphex(qtest_readw(qts, dest + (y * 8 + x) * 2), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    memset(initial, 0x5a, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_lines(
        commands, dest, 32, 7, color, 2, (4U << 16) | 7,
        points, ARRAY_SIZE(points) / 2);
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readw(qts, dest + x * 2), ==, 0x5a5a);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_a4r4g4b4_line(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_LINE_COMMAND_SIZE];
    uint16_t initial[8 * 4];
    const uint32_t points[] = {
        (1U << 16) | 1, (1U << 16) | 6,
        0, (4U << 16) | 4,
    };
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0x7fcc8844;
    const uint16_t argb4444 = 0x7c84;
    size_t command_size;
    unsigned int x, y;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_lines(
        commands, dest, 16, 1, color, 2, (4U << 16) | 7,
        points, ARRAY_SIZE(points) / 2);
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==,
                    (GPU2D_LINE_COMMAND << 12) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            bool horizontal = y == 1 && x >= 2 && x < 6;
            bool diagonal = (y == 2 && x == 2) || (y == 3 && x == 3);
            uint16_t expected = horizontal || diagonal ? argb4444 : 0xa5a5;

            g_assert_cmphex(qtest_readw(qts, dest + (y * 8 + x) * 2), ==,
                            expected);
        }
    }

    qtest_system_reset(qts);
    memset(initial, 0x5a, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_lines(
        commands, dest, 16, 7, color, 2, (4U << 16) | 7,
        points, ARRAY_SIZE(points) / 2);
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readw(qts, dest + x * 2), ==, 0x5a5a);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_a1r5g5b5_line(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_LINE_COMMAND_SIZE];
    uint16_t initial[8 * 4];
    const uint32_t points[] = {
        (1U << 16) | 1, (1U << 16) | 6,
        0, (4U << 16) | 4,
    };
    const uint32_t colors[] = { 0x7fcc8844, 0x80cc8844 };
    const uint16_t pixels[] = { 0x6628, 0xe628 };
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int test, x, y;

    for (test = 0; test < ARRAY_SIZE(colors); test++) {
        if (test) {
            qtest_system_reset(qts);
        }
        memset(initial, 0xa5, sizeof(initial));
        qtest_memwrite(qts, dest, initial, sizeof(initial));
        command_size = gpu_build_draw2d_lines(
            commands, dest, 16, 3, colors[test], 2, (4U << 16) | 7,
            points, ARRAY_SIZE(points) / 2);
        gpu_submit_commands(qts, command_address, commands, command_size);
        g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==,
                        (GPU2D_LINE_COMMAND << 12) | 3);
        g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                        command_address + command_size);

        for (y = 0; y < 4; y++) {
            for (x = 0; x < 8; x++) {
                bool horizontal = y == 1 && x >= 2 && x < 6;
                bool diagonal = (y == 2 && x == 2) ||
                                (y == 3 && x == 3);
                uint16_t expected = horizontal || diagonal ? pixels[test] :
                                    0xa5a5;

                g_assert_cmphex(qtest_readw(qts, dest + (y * 8 + x) * 2), ==,
                                expected);
            }
        }
    }

    qtest_system_reset(qts);
    memset(initial, 0x5a, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_lines(
        commands, dest, 16, 7, colors[0], 2, (4U << 16) | 7,
        points, ARRAY_SIZE(points) / 2);
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readw(qts, dest + x * 2), ==, 0x5a5a);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_r5g6b5_clear(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_COMMAND_SIZE];
    uint16_t initial[8 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0xffcc8844;
    const uint16_t rgb565 = ((0xcc >> 3) << 11) |
                            ((0x88 >> 2) << 5) | (0x44 >> 3);
    size_t command_size;
    unsigned int x, y;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), !=, 0);
    qtest_writel(qts, CCM_CCGR1, qtest_readl(qts, CCM_CCGR1) | (3U << 24));
    command_size = gpu_build_draw2d_clear(
        commands, dest, 16, 4, (1U << 16) | 1, (4U << 16) | 7,
        0xff, color, color, 0, (3U << 16) | 7);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            uint16_t expected = (y >= 1 && y < 3 && x >= 1 && x < 7) ?
                                rgb565 : 0xa5a5;
            g_assert_cmphex(qtest_readw(qts, dest + (y * 8 + x) * 2), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 4);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readw(qts, dest + (1 * 8 + 1) * 2), ==, rgb565);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_packed16_clear(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_COMMAND_SIZE];
    uint16_t initial[8 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t formats[] = { 1, 3, 3 };
    const uint32_t colors[] = { 0x7fcc8844, 0x7fcc8844, 0x80cc8844 };
    const uint16_t pixels[] = { 0x7c84, 0x6628, 0xe628 };
    size_t command_size;
    unsigned int test, x, y;

    memset(initial, 0xa5, sizeof(initial));
    for (test = 0; test < ARRAY_SIZE(formats); test++) {
        if (test) {
            qtest_system_reset(qts);
        }
        qtest_memwrite(qts, dest, initial, sizeof(initial));
        command_size = gpu_build_draw2d_clear(
            commands, dest, 16, formats[test], (1U << 16) | 1,
            (3U << 16) | 7, 0xff, colors[test], colors[test], 0,
            (4U << 16) | 8);
        g_assert_cmpuint(command_size, ==, sizeof(commands));
        gpu_submit_commands(qts, command_address, commands, command_size);

        for (y = 0; y < 4; y++) {
            for (x = 0; x < 8; x++) {
                uint16_t expected = (y >= 1 && y < 3 && x >= 1 && x < 7) ?
                                    pixels[test] : 0xa5a5;
                g_assert_cmphex(qtest_readw(qts,
                                            dest + (y * 8 + x) * 2),
                                ==, expected);
            }
        }
        g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==,
                        formats[test]);
        g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                        command_address + command_size);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_a8r8g8b8_clear(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_COMMAND_SIZE];
    uint32_t initial[8 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0x7fcc8844;
    size_t command_size;
    unsigned int x, y;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 6, (1U << 16) | 1, (4U << 16) | 7,
        0xff, color, color, 0, (3U << 16) | 7);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t expected = (y >= 1 && y < 3 && x >= 1 && x < 7) ?
                                color : 0xa5a5a5a5;
            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 6);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, dest + (1 * 8 + 1) * 4), ==, color);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_2d_fe_waitlink(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t waitlink[16] = { 0 };
    uint8_t clear[GPU2D_DRAW2D_COMMAND_SIZE];
    uint32_t initial[8 * 4];
    const uint64_t wait_address = RAM_BASE + 0x1000;
    const uint64_t clear_address = RAM_BASE + 0x2000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0xff123456;
    size_t clear_size;
    unsigned int i;
    const struct {
        uint32_t header;
        uint32_t target;
        uint32_t prefetch;
    } invalid_links[] = {
        { 8U << 27, RAM_BASE + 0x3000, 1 }, /* zero LINK prefetch */
        { (8U << 27) | (1U << 16) | 1, RAM_BASE + 0x3000, 1 },
        { (8U << 27) | 1, RAM_BASE + 0x3004, 1 }, /* unaligned target */
        { (8U << 27) | 4095, RAM_BASE + 0x3000, 2 }, /* total bound */
        { (8U << 27) | 1, 0xfffffff8, 1 }, /* segment wraps 32-bit */
    };

    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 1);
    stl_le_p(waitlink, (7U << 27) | 200);
    stl_le_p(waitlink + 8, (8U << 27) | 2);
    stl_le_p(waitlink + 12, wait_address);
    qtest_memwrite(qts, wait_address, waitlink, sizeof(waitlink));
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, wait_address);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    wait_address);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 0xff);

    /* Reset cancels a parked queue and restores the idle register. */
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 1);

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    qtest_memwrite(qts, wait_address, waitlink, sizeof(waitlink));
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, wait_address);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 0xff);

    clear_size = gpu_build_draw2d_clear(
        clear, dest, 32, 5, 0, (4U << 16) | 8, 0xff, color, color,
        0, (3U << 16) | 7);
    g_assert_cmpuint(clear_size, ==, sizeof(clear));
    stl_le_p(waitlink, (8U << 27) | (clear_size / 8));
    stl_le_p(waitlink + 4, clear_address);
    qtest_memwrite(qts, wait_address, waitlink, sizeof(waitlink));
    qtest_memwrite(qts, clear_address, clear, clear_size);
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, wait_address);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | 2);

    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    clear_address + clear_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 1);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        uint32_t expected = ((i / 8) < 3 && (i % 8) < 7) ? color :
                            0xa5a5a5a5;
        g_assert_cmphex(qtest_readl(qts, dest + i * sizeof(uint32_t)), ==,
                        expected);
    }

    /* Reserved WAIT bits reject the queue without reporting idle parking. */
    qtest_system_reset(qts);
    stl_le_p(waitlink, (7U << 27) | (1U << 16) | 200);
    stl_le_p(waitlink + 8, (8U << 27) | 2);
    stl_le_p(waitlink + 12, wait_address);
    qtest_memwrite(qts, wait_address, waitlink, sizeof(waitlink));
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, wait_address);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 1);

    for (i = 0; i < ARRAY_SIZE(invalid_links); i++) {
        qtest_system_reset(qts);
        stl_le_p(waitlink, invalid_links[i].header);
        stl_le_p(waitlink + 4, invalid_links[i].target);
        qtest_memwrite(qts, wait_address, waitlink, 8);
        qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, wait_address);
        qtest_writel(qts, GPU2D_FE_CONTROL,
                     (1U << 16) | invalid_links[i].prefetch);
        g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
        g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 1);
        g_assert_cmphex(qtest_readl(qts, dest), ==, color);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_2d_fe_waitlink_dma_resume(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t waitlink[16] = { 0 };
    uint8_t clear[GPU2D_DRAW2D_COMMAND_SIZE];
    uint32_t initial[8 * 4];
    const uint64_t wait_address = RAM_BASE + 0x1000;
    const uint64_t clear_address = RAM_BASE + 0x2000;
    const uint64_t dest = RAM_BASE + 0x4000;
    const uint32_t color = 0xff123456;
    size_t clear_size;
    unsigned int i;

    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), !=, 0);
    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));

    stl_le_p(waitlink, (7U << 27) | 200);
    stl_le_p(waitlink + 8, (8U << 27) | 2);
    stl_le_p(waitlink + 12, wait_address);
    qtest_memwrite(qts, wait_address, waitlink, sizeof(waitlink));
    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, wait_address);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, wait_address);
    qtest_clock_step(qts, 1000000);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, wait_address);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 0xff);

    clear_size = gpu_build_draw2d_clear(
        clear, dest, 32, 5, 0, (4U << 16) | 8, 0xff, color, color,
        0, (3U << 16) | 7);
    qtest_memwrite(qts, clear_address, clear, clear_size);
    /* The guest replaces WAIT with LINK; it does not ring another doorbell. */
    stl_le_p(waitlink, (8U << 27) | (clear_size / 8));
    stl_le_p(waitlink + 4, clear_address);
    qtest_memwrite(qts, wait_address, waitlink, 8);
    qtest_clock_step(qts, 1000000);

    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    clear_address + clear_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 1);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        uint32_t expected = ((i / 8) < 3 && (i % 8) < 7) ? color :
                            0xa5a5a5a5;
        g_assert_cmphex(qtest_readl(qts, dest + i * sizeof(uint32_t)), ==,
                        expected);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_bitblt(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint8_t source[8 * 4 * sizeof(uint32_t)];
    uint32_t initial[8 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            stl_le_p(source + (y * 8 + x) * sizeof(uint32_t),
                     0x10000000 | (y << 8) | x);
        }
    }
    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 32, 5, 2, dest, 32, 0x2005,
        (1U << 20) | 0x0c, (1U << 16) | 1, (4U << 16) | 6,
        0, (3U << 16) | 5);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    gpu_submit_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_ADDRESS), ==,
                    source_address);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_STRIDE), ==, 32);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_CONFIG), ==, 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_ORIGIN), ==, 2);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 0x2005);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_ROP), ==,
                    (1U << 20) | 0x0c);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t expected = (y >= 1 && y < 3 && x >= 1 && x < 5) ?
                                (0x10000000 | (y << 8) | (x + 2)) :
                                0xa5a5a5a5;
            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, dest + (1 * 8 + 1) * 4), ==,
                    (0x10000000 | (1 << 8) | 3));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_bitblt_color_key(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_KEY_COMMAND_SIZE];
    uint8_t source[8 * 3 * sizeof(uint32_t)];
    uint32_t initial[8 * 3];
    const uint32_t source_key = 0xff00aa55;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t color = 0xff000000 | (y << 8) | x;

            if ((x == 2 && y == 1) || (x == 4 && y == 2)) {
                color = source_key;
            }
            stl_le_p(source + (y * 8 + x) * sizeof(uint32_t), color);
        }
    }
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        initial[x] = 0xa5a5a5a5;
    }
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));

    command_size = gpu_build_draw2d_bitblt_key(
        commands, source_address, 32, 5, 0, source_key, source_key,
        dest, 32, 0x2005,
        (1U << 20) | 0x0c, (1U << 16) | 1, (3U << 16) | 7,
        0, (3U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_CONFIG), ==, 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_PE_TRANSPARENCY), ==, 2);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_COLOR_BG), ==, source_key);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_COLOR_KEY_HIGH), ==,
                    source_key);
    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t pixel = ldl_le_p(source + (y * 8 + x) * sizeof(uint32_t));
            uint32_t expected = (y >= 1 && y < 3 && x >= 1 && x < 7 &&
                                 pixel != source_key) ? pixel : 0xa5a5a5a5;

            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_CONFIG), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_PE_TRANSPARENCY), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_COLOR_BG), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_COLOR_KEY_HIGH), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_key(
        commands, source_address, 16, 4, 0, source_key, source_key,
        dest, 16, 0x2004,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8,
        0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_key(
        commands, source_address, 32, 5, 0, source_key + 1, source_key,
        dest, 32, 0x2005, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_bitblt_dest_color_key(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_KEY_COMMAND_SIZE];
    uint8_t source[8 * 3 * sizeof(uint32_t)];
    uint32_t initial[8 * 3];
    const uint32_t dest_key = 0xff00aa55;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            stl_le_p(source + (y * 8 + x) * sizeof(uint32_t),
                     0xff000000 | (y << 8) | x);
            initial[y * 8 + x] = 0xa5a5a5a5;
        }
    }
    initial[1 * 8 + 2] = dest_key;
    initial[1 * 8 + 4] = dest_key ^ 1;
    initial[2 * 8 + 5] = dest_key;
    initial[2 * 8 + 7] = dest_key; /* Outside the clip rectangle. */
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));

    command_size = gpu_build_draw2d_bitblt_dest_key(
        commands, source_address, 32, 5, 0, dest_key, dest_key,
        2U << 8, dest, 32, 0x2005, (1U << 20) | 0x0c,
        (1U << 16) | 1, (3U << 16) | 7, 0, (3U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_CONFIG), ==, 5);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_PE_TRANSPARENCY), ==, 2U << 8);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_COLOR_KEY), ==, dest_key);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_COLOR_KEY_HIGH), ==,
                    dest_key);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            bool in_clip = y >= 1 && y < 3 && x >= 1 && x < 7;
            uint32_t expected = in_clip && initial[y * 8 + x] == dest_key ?
                                ldl_le_p(source +
                                    (y * 8 + x) * sizeof(uint32_t)) :
                                initial[y * 8 + x];

            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_PE_TRANSPARENCY), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_COLOR_KEY), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_COLOR_KEY_HIGH), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_dest_key(
        commands, source_address, 32, 5, 0, dest_key + 1, dest_key,
        2U << 8, dest, 32, 0x2005, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, initial[x]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_dest_key(
        commands, source_address, 16, 4, 0, dest_key, dest_key,
        2U << 8, dest, 16, 0x2004, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, initial[x]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_dest_key(
        commands, source_address, 32, 5, 0, dest_key, dest_key,
        (3U << 8) | 2U, dest, 32, 0x2005, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, initial[x]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_bitblt_color_key_range(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_KEY_COMMAND_SIZE];
    uint8_t source[8 * 3 * sizeof(uint32_t)];
    uint32_t initial[8 * 3];
    const uint32_t key_low = 0xff00aa55;
    const uint32_t key_high = 0xff00aa66;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t pixel = 0xff010000 | (y << 8) | x;

            if (y == 1 && x == 2) {
                pixel = key_low - 1;
            } else if (y == 1 && x == 3) {
                pixel = key_low;
            } else if (y == 1 && x == 4) {
                pixel = key_high;
            } else if (y == 1 && x == 5) {
                pixel = key_high + 1;
            }
            stl_le_p(source + (y * 8 + x) * sizeof(uint32_t), pixel);
            initial[y * 8 + x] = 0xa5a5a5a5;
        }
    }
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));

    command_size = gpu_build_draw2d_bitblt_key(
        commands, source_address, 32, 5, 0, key_low, key_high,
        dest, 32, 0x2005, (1U << 20) | 0x0c,
        (1U << 16) | 1, (2U << 16) | 7,
        0, (2U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t pixel = ldl_le_p(source + (y * 8 + x) * 4);
            bool clipped = y == 1 && x >= 1 && x < 7;
            uint32_t expected = clipped &&
                (pixel < key_low || pixel > key_high) ? pixel :
                initial[y * 8 + x];

            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_key(
        commands, source_address, 32, 5, 0, key_high, key_low,
        dest, 32, 0x2005, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, initial[x]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_bitblt_dest_color_key_range(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_KEY_COMMAND_SIZE];
    uint8_t source[8 * 3 * sizeof(uint32_t)];
    uint32_t initial[8 * 3];
    const uint32_t key_low = 0xff00aa55;
    const uint32_t key_high = 0xff00aa66;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            stl_le_p(source + (y * 8 + x) * sizeof(uint32_t),
                     0xff100000 | (y << 8) | x);
            initial[y * 8 + x] = 0xa5a5a5a5;
        }
    }
    initial[1 * 8 + 2] = key_low;
    initial[1 * 8 + 3] = key_high;
    initial[1 * 8 + 4] = key_low + 1;
    initial[1 * 8 + 5] = key_low - 1;
    initial[1 * 8 + 6] = key_high + 1;
    initial[1 * 8 + 7] = key_low; /* Outside the clip rectangle. */
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));

    command_size = gpu_build_draw2d_bitblt_dest_key(
        commands, source_address, 32, 5, 0, key_low, key_high,
        2U << 8, dest, 32, 0x2005, (1U << 20) | 0x0c,
        (1U << 16) | 1, (2U << 16) | 7,
        0, (2U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (y = 0; y < 3; y++) {
        for (x = 0; x < 8; x++) {
            bool clipped = y == 1 && x >= 1 && x < 7;
            bool in_key_range = initial[y * 8 + x] >= key_low &&
                                initial[y * 8 + x] <= key_high;
            uint32_t expected = clipped && in_key_range ?
                ldl_le_p(source + (y * 8 + x) * 4) : initial[y * 8 + x];

            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_dest_key(
        commands, source_address, 32, 5, 0, key_high, key_low,
        2U << 8, dest, 32, 0x2005, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (x = 0; x < ARRAY_SIZE(initial); x++) {
        g_assert_cmphex(qtest_readl(qts, dest + x * 4), ==, initial[x]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_bitblt_both_color_key_ranges(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_KEY_COMMAND_SIZE];
    uint8_t source[8 * sizeof(uint32_t)];
    uint32_t initial[8];
    const uint32_t source_low = 0xff00aa55;
    const uint32_t source_high = 0xff00aa66;
    const uint32_t dest_low = 0xff010020;
    const uint32_t dest_high = 0xff010030;
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        stl_le_p(source + i * sizeof(uint32_t), source_high + 1 + i);
        initial[i] = dest_low + 2;
    }

    /* Source-inside/destination-inside: source transparency preserves. */
    stl_le_p(source + 1 * sizeof(uint32_t), source_low);
    initial[1] = dest_low;
    /* Source-outside/destination-inside: copy. */
    stl_le_p(source + 2 * sizeof(uint32_t), source_low - 1);
    initial[2] = dest_high;
    /* Both endpoints are inclusive; source-high still preserves. */
    stl_le_p(source + 3 * sizeof(uint32_t), source_high);
    initial[3] = dest_low + 1;
    /* Both tests reject: destination transparency preserves. */
    stl_le_p(source + 4 * sizeof(uint32_t), source_high + 1);
    initial[4] = dest_low - 1;
    /* Source-outside/destination-inside, at destination low: copy. */
    stl_le_p(source + 5 * sizeof(uint32_t), source_high + 2);
    initial[5] = dest_low;
    /* Source-outside/destination-outside, above destination range: preserve. */
    stl_le_p(source + 6 * sizeof(uint32_t), source_high + 3);
    initial[6] = dest_high + 1;
    /* Clipped out: no effect even though both keys would allow the copy. */
    stl_le_p(source + 0 * sizeof(uint32_t), source_high + 4);
    initial[0] = dest_low;

    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_both_keys(
        commands, source_address, 32, 5, 0, source_low, source_high,
        dest_low, dest_high, dest, 32, 0x2005, (1U << 20) | 0x0c,
        1, (1U << 16) | 6, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_PE_TRANSPARENCY), ==,
                    (2U << 8) | 2U);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_COLOR_BG), ==, source_low);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_COLOR_KEY_HIGH), ==,
                    source_high);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_COLOR_KEY), ==, dest_low);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_COLOR_KEY_HIGH), ==,
                    dest_high);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        bool clipped = i >= 1 && i < 6;
        bool source_outside = ldl_le_p(source + i * sizeof(uint32_t)) <
                              source_low ||
                              ldl_le_p(source + i * sizeof(uint32_t)) >
                              source_high;
        bool dest_inside = initial[i] >= dest_low && initial[i] <= dest_high;
        uint32_t expected = clipped && source_outside && dest_inside ?
                            ldl_le_p(source + i * sizeof(uint32_t)) :
                            initial[i];

        g_assert_cmphex(qtest_readl(qts, dest + i * sizeof(uint32_t)), ==,
                        expected);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    /* Reversed source and destination ranges reject before writes or END. */
    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_both_keys(
        commands, source_address, 32, 5, 0, source_high, source_low,
        dest_low, dest_high, dest, 32, 0x2005, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * sizeof(uint32_t)), ==,
                        initial[i]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt_both_keys(
        commands, source_address, 32, 5, 0, source_low, source_high,
        dest_high, dest_low, dest, 32, 0x2005, (1U << 20) | 0x0c,
        0, (1U << 16) | 8, 0, (1U << 16) | 8);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * sizeof(uint32_t)), ==,
                        initial[i]);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_r5g6b5_bitblt(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint8_t source[8 * 4 * sizeof(uint16_t)];
    uint16_t initial[8 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            stw_le_p(source + (y * 8 + x) * sizeof(uint16_t),
                     0x5000 | (y << 8) | x);
        }
    }
    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 16, 4, 1, dest, 16, 0x2004,
        (1U << 20) | 0x0c, (1U << 16) | 1, (3U << 16) | 6,
        0, (3U << 16) | 5);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    gpu_submit_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_CONFIG), ==, 4);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 0x2004);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            uint16_t expected = (y >= 1 && y < 3 && x >= 1 && x < 5) ?
                                (0x5000 | (y << 8) | (x + 1)) : 0xa5a5;
            g_assert_cmphex(qtest_readw(qts, dest + (y * 8 + x) * 2), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readw(qts, dest + (1 * 8 + 1) * 2), ==,
                    (0x5000 | (1 << 8) | 2));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_a8r8g8b8_bitblt(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint8_t source[8 * 4 * sizeof(uint32_t)];
    uint32_t initial[8 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            stl_le_p(source + (y * 8 + x) * sizeof(uint32_t),
                     0x80000000 | (y << 8) | x);
        }
    }
    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 32, 6, 1, dest, 32, 0x2006,
        (1U << 20) | 0x0c, (1U << 16) | 1, (3U << 16) | 6,
        0, (3U << 16) | 5);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_CONFIG), ==, 6);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 0x2006);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            uint32_t expected = (y >= 1 && y < 3 && x >= 1 && x < 5) ?
                                (0x80000000 | (y << 8) | (x + 1)) :
                                0xa5a5a5a5;
            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 4), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, dest + (1 * 8 + 1) * 4), ==,
                    (0x80000000 | (1 << 8) | 2));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_packed16_bitblt(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint32_t formats[] = { 0, 1, 2, 3, 8 };
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint8_t source[8 * 4 * sizeof(uint16_t)];
    uint16_t initial[8 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int f, x, y;

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x++) {
            stw_le_p(source + (y * 8 + x) * sizeof(uint16_t),
                     0x4000 | (y << 8) | x);
        }
    }
    for (f = 0; f < ARRAY_SIZE(formats); f++) {
        uint32_t format = formats[f];
        bool packed_422 = format == 8;
        uint32_t left = packed_422 ? 2 : 1;
        uint32_t right = packed_422 ? 6 : 7;
        uint32_t origin = packed_422 ? 2 : 1;

        if (f) {
            qtest_system_reset(qts);
        }
        memset(initial, 0xa5, sizeof(initial));
        qtest_memwrite(qts, source_address, source, sizeof(source));
        qtest_memwrite(qts, dest, initial, sizeof(initial));
        command_size = gpu_build_draw2d_bitblt(
            commands, source_address, 16, format, origin, dest, 16,
            (GPU2D_BIT_BLT_COMMAND << 12) | format,
            (1U << 20) | 0x0c, (1U << 16) | left,
            (3U << 16) | right, 0, (3U << 16) | 8);
        g_assert_cmpuint(command_size, ==, sizeof(commands));
        gpu_submit_commands(qts, command_address, commands, command_size);

        for (y = 0; y < 4; y++) {
            for (x = 0; x < 8; x++) {
                uint16_t expected =
                    (y >= 1 && y < 3 && x >= left && x < right) ?
                    (0x4000 | (y << 8) | (x + origin)) : 0xa5a5;
                g_assert_cmphex(qtest_readw(qts,
                                            dest + (y * 8 + x) * 2), ==,
                                expected);
            }
        }
        g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                        command_address + command_size);
    }
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_yuy2_bitblt(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint8_t source[4 * 4 * sizeof(uint32_t)];
    uint32_t initial[4 * 4];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int x, y;

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 4; x++) {
            stl_le_p(source + (y * 4 + x) * sizeof(uint32_t),
                     0x80000000 | (y << 24) | (x << 16) |
                     ((0x40 + y) << 8) | (0x20 + x));
        }
    }
    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, source_address, source, sizeof(source));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 16, 7, 2, dest, 16, 0x2007,
        (1U << 20) | 0x0c, (1U << 16) | 2, (3U << 16) | 6,
        0, (3U << 16) | 8);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    gpu_submit_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_CONFIG), ==, 7);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_CONFIG), ==, 0x2007);
    for (y = 0; y < 4; y++) {
        for (x = 0; x < 8; x += 2) {
            uint32_t expected = (y >= 1 && y < 3 && x >= 2 && x < 6) ?
                                (0x80000000 | (y << 24) |
                                 (((x + 2) / 2) << 16) |
                                 ((0x40 + y) << 8) | (0x20 + (x + 2) / 2)) :
                                0xa5a5a5a5;
            g_assert_cmphex(qtest_readl(qts, dest + (y * 8 + x) * 2), ==,
                            expected);
        }
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_SRC_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, dest + (1 * 8 + 2) * 2), ==,
                    0x80000000 | (1 << 24) | (2 << 16) |
                    (0x41 << 8) | 0x22);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_yuy2_bitblt_reject(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint32_t initial[8];
    const uint32_t formats[] = { 7, 8 };
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int f, i;

    memset(initial, 0xa5, sizeof(initial));
    for (f = 0; f < ARRAY_SIZE(formats); f++) {
        if (f) {
            qtest_system_reset(qts);
        }
        qtest_memwrite(qts, dest, initial, sizeof(initial));
        command_size = gpu_build_draw2d_bitblt(
            commands, source_address, 16, formats[f], 0, dest, 16,
            (GPU2D_BIT_BLT_COMMAND << 12) | formats[f],
            (1U << 20) | 0x0c, 1, (1U << 16) | 7,
            0, (1U << 16) | 8);
        gpu_submit_commands(qts, command_address, commands, command_size);
        for (i = 0; i < ARRAY_SIZE(initial); i++) {
            g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==,
                            0xa5a5a5a5);
        }
        g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_r5g6b5_bitblt_reject(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint16_t initial[8];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int i;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 16, 4, 0, dest, 16, 0x2005,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readw(qts, dest + i * 2), ==, 0xa5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 16, 4, 7, dest, 16, 0x2004,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readw(qts, dest + i * 2), ==, 0xa5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_bitblt_reject(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint32_t initial[8];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int i;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 32, 5, 0, dest, 32, 0x2005,
        0, 0, (1U << 16) | 8, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 32, 5, 7, dest, 32, 0x2005,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_bitblt(
        commands, dest, 32, 5, 0, dest, 32, 0x2005,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_bitblt(
        commands, UINT32_MAX - 3, 32, 5, 0, dest, 32, 0x2005,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 32, 5, 0, UINT32_MAX - 7, 32, 0x2005,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < ARRAY_SIZE(initial); i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_draw2d_reject(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[GPU2D_DRAW2D_COMMAND_SIZE];
    uint8_t initial[8 * sizeof(uint32_t)];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t dest = RAM_BASE + 0x4000;
    size_t command_size;
    unsigned int i;

    memset(initial, 0xa5, sizeof(initial));
    qtest_memwrite(qts, dest, initial, sizeof(initial));
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 7, 0, (1U << 16) | 8, 0xff,
        0xff332211, 0xff332211, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < 8; i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_clear(
        commands, dest, 16, 8, 0, (1U << 16) | 8, 0xff,
        0xff332211, 0xff332211, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < 8; i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 5, 0, (1U << 16) | 8, 0x7f,
        0xff332211, 0xff332211, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < 8; i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 5, 0, (1U << 16) | 8, 0xff,
        0xff332211, 0xff332211, 0, (1U << 16) | 4);
    stl_le_p(commands + 22 * sizeof(uint32_t), (4U << 27) | (1U << 16) |
             (1U << 8));
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < 8; i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 5 | (1U << 8), 0, (1U << 16) | 8, 0xff,
        0xff332211, 0xff332211, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < 8; i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    command_size = gpu_build_draw2d_clear(
        commands, dest, 32, 4, 0, (1U << 16) | 8, 0xff,
        0xff332211, 0xff332210, 0, (1U << 16) | 4);
    gpu_submit_commands(qts, command_address, commands, command_size);
    for (i = 0; i < 8; i++) {
        g_assert_cmphex(qtest_readl(qts, dest + i * 4), ==, 0xa5a5a5a5);
    }
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);

    for (i = 0; i < 2; i++) {
        uint16_t initial16[8];
        unsigned int x;

        qtest_system_reset(qts);
        memset(initial16, 0xa5, sizeof(initial16));
        qtest_memwrite(qts, dest, initial16, sizeof(initial16));
        command_size = gpu_build_draw2d_clear(
            commands, dest, 16, i ? 2 : 0, 0, (1U << 16) | 8, 0xff,
            0x7fcc8844, 0x7fcc8844, 0, (1U << 16) | 4);
        gpu_submit_commands(qts, command_address, commands, command_size);
        for (x = 0; x < ARRAY_SIZE(initial16); x++) {
            g_assert_cmphex(qtest_readw(qts, dest + x * 2), ==, 0xa5a5);
        }
        g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    }
    qtest_quit(qts);
}

static void test_came_xts7_gpu_command_load_state(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[16];
    const uint64_t command_address = RAM_BASE + 0x1000;

    /* LOAD_STATE(DE_DEST_ADDRESS, 1), END, and 64-bit padding. */
    stl_le_p(commands, (1U << 27) | (1U << 16) |
             (0x1228U / sizeof(uint32_t)));
    stl_le_p(commands + 4, 0x12345678);
    stl_le_p(commands + 8, 2U << 27);
    stl_le_p(commands + 12, 0);
    qtest_memwrite(qts, command_address, commands, sizeof(commands));

    qtest_writel(qts, GPU2D_FE_COMMAND_ADDRESS, command_address);
    qtest_writel(qts, GPU2D_FE_CONTROL, (1U << 16) | 2);

    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_ADDRESS), ==,
                    0x12345678);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    command_address + sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_2D_BASE + 0x04) & 1, ==, 1);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_CONTROL) & (1U << 16), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU2D_DE_DEST_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_unsupported(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[16] = { 0 };
    const uint64_t command_address = RAM_BASE + 0x1000;

    stl_le_p(commands, 5U << 27); /* DRAW_PRIMITIVES remains unsupported. */
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, (1U << 27) | (1U << 16) | (0x1700 / 4));
    stl_le_p(commands + 4, 1);
    stl_le_p(commands + 8, 2U << 27);
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1700), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, (1U << 27) | (1U << 16) | (0x16a0 / 4));
    stl_le_p(commands + 4, 1); /* Nonzero AA remains unsupported. */
    stl_le_p(commands + 8, 2U << 27);
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x16a0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_mmu_bootstrap(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[40];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint32_t mtlb_configuration = RAM_BASE + 0x4000;
    const uint32_t safe_address = RAM_BASE + 0x8000;
    const uint32_t boot_stlb = RAM_BASE + 0x9000;
    const uint32_t token = (7U << 8) | 1U;
    size_t command_size;

    command_size = gpu_build_gc880_mmu_bootstrap(commands,
                                                  mtlb_configuration,
                                                  safe_address, token);
    g_assert_cmpuint(command_size, ==, sizeof(commands));
    qtest_writel(qts, mtlb_configuration + 0x100, boot_stlb | 1);
    qtest_writel(qts, boot_stlb + 4, command_address | 5);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);

    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_CONFIGURATION), ==,
                    mtlb_configuration);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==,
                    safe_address);
    g_assert_cmphex(qtest_readl(qts, GPU3D_SEMAPHORE_TOKEN), ==, token);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x04) & 1, ==, 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_CONFIGURATION), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_SEMAPHORE_TOKEN), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_mmu_bootstrap_reject(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t commands[24] = { 0 };
    const uint64_t command_address = RAM_BASE + 0x1000;

    /* A non-whitelisted LOAD_STATE must not complete. */
    stl_le_p(commands, (1U << 27) | (1U << 16) | 0x62);
    stl_le_p(commands + 4, RAM_BASE + 0x4000);
    stl_le_p(commands + 8, 2U << 27);
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, (1U << 27) | (1U << 16) | 0x60);
    stl_le_p(commands + 4, RAM_BASE + 0x8001);
    stl_le_p(commands + 8, 2U << 27);
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, (1U << 27) | (1U << 16) | 0x0e02);
    stl_le_p(commands + 4, 0x201);
    stl_le_p(commands + 8, 2U << 27);
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, GPU3D_SEMAPHORE_TOKEN), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, (1U << 27) | (1U << 16) | 0x0e02);
    stl_le_p(commands + 4, (7U << 8) | 1U);
    stl_le_p(commands + 8, (9U << 27) | (7U << 8) | 1U);
    stl_le_p(commands + 12, (7U << 8) | 1U);
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, (1U << 27) | (1U << 16) | 0x0e02);
    stl_le_p(commands + 4, (7U << 8) | 1U);
    stl_le_p(commands + 8, 9U << 27);
    stl_le_p(commands + 12, 0x201); /* Wrong FE-to-PE token. */
    stl_le_p(commands + 16, 2U << 27);
    gpu_submit_gc880_commands(qts, command_address, commands,
                              sizeof(commands));
    g_assert_cmphex(qtest_readl(qts, GPU3D_SEMAPHORE_TOKEN), ==,
                    (7U << 8) | 1U);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);

    qtest_system_reset(qts);
    memset(commands, 0, sizeof(commands));
    stl_le_p(commands, (1U << 27) | (1U << 16) | 0x61);
    gpu_submit_gc880_commands(qts, command_address, commands, 8);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_CONFIGURATION), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_mmu_flush(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t command_address = RAM_BASE + 0x1000;
    uint8_t commands[32768] = { 0 };
    const uint32_t zero_values[16] = { 0 };
    const uint32_t tile_state_values[24] = { 0 };
    const uint32_t texture_zero_values[12] = { 0 };
    const uint32_t shader_context_values[1024] = { 0 };
    const uint32_t texture_reset_values[12] = {
        0x00321000, 0x00321000, 0x00321000, 0x00321000,
        0x00321000, 0x00321000, 0x00321000, 0x00321000,
        0x00321000, 0x00321000, 0x00321000, 0x00321000,
    };
    const uint32_t fixed_setup_values[4] = { 0, 0, 0x45000000,
                                             0x45000000 };
    const uint32_t float_setup_values[4] = { 0, 0, 0, 0x42000000 };
    size_t command_size;
    unsigned int i;

    /* The captured GC880 startup stream flushes all five translation units. */
    stl_le_p(commands, (1U << 27) | (1U << 16) | 0xe04);
    stl_le_p(commands + 4, 0x1f);
    stl_le_p(commands + 8, (1U << 27) | (1U << 16) | 0xe00);
    stl_le_p(commands + 12, 0); /* Select 3D pipe. */
    stl_le_p(commands + 16, (1U << 27) | (1U << 16) | 0xe03);
    stl_le_p(commands + 20, 0x27);
    stl_le_p(commands + 24, (1U << 27) | (4U << 16) | 0xe05);
    stl_le_p(commands + 28, 1);
    stl_le_p(commands + 32, 0);
    stl_le_p(commands + 36, 0);
    stl_le_p(commands + 40, 0);
    stl_le_p(commands + 44, 0);
    stl_le_p(commands + 48, (1U << 27) | (2U << 16) | 0xe0a);
    stl_le_p(commands + 52, 0);
    stl_le_p(commands + 56, 0);
    stl_le_p(commands + 60, 0);
    stl_le_p(commands + 64, (1U << 27) | (2U << 16) | 0xe0d);
    stl_le_p(commands + 68, 0);
    stl_le_p(commands + 72, 0);
    stl_le_p(commands + 76, 0);
    stl_le_p(commands + 80, (1U << 27) | (1U << 16) | 0xe15);
    stl_le_p(commands + 84, 0);
    stl_le_p(commands + 88, (1U << 27) | (1U << 16) | 0xe13);
    stl_le_p(commands + 92, 0); /* OpenGL API mode. */
    stl_le_p(commands + 96, (1U << 27) | (16U << 16) | 0x180);
    stl_le_p(commands + 168, (1U << 27) | (4U << 16) | 0x191);
    stl_le_p(commands + 192, (1U << 27) | (16U << 16) | 0x1a0);
    stl_le_p(commands + 264, (1U << 27) | (1U << 16) | 0x19d);
    stl_le_p(commands + 268, 0);
    stl_le_p(commands + 272, (1U << 27) | (1U << 16) | 0x19c);
    stl_le_p(commands + 276, 0);
    stl_le_p(commands + 280, (1U << 27) | (2U << 16) | 0x19e);
    stl_le_p(commands + 284, 0);
    stl_le_p(commands + 288, UINT32_MAX);
    stl_le_p(commands + 296, (1U << 27) | (64U << 16) | 0x1b0);
    for (i = 0; i < 16; i++) {
        stl_le_p(commands + 560 + i * 8,
                 (1U << 27) | (1U << 16) | (0x1e0 + i));
        stl_le_p(commands + 564 + i * 8, 0x3f800000);
    }
    stl_le_p(commands + 688, (1U << 27) | (1U << 16) | 0x218);
    stl_le_p(commands + 692, 0); /* Decode select uses the VS path. */
    stl_le_p(commands + 696, (1U << 27) | (12U << 16) | 0x201);
    stl_le_p(commands + 752, (1U << 27) | (1U << 26) |
             (2U << 16) | 0x280);
    command_size = 768;
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x282, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x283, 2, true,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x285, 3, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x28a, 3, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x290, 11, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x28d, 3, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x2a0, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x2a1, 1, true,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x2a3, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x2a2, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x300, 4, true,
                                               fixed_setup_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x304, 4, false,
                                               float_setup_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x308, 2, true,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x380, 1, false,
                                               (uint32_t[]){ 1 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x384, 4, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x381, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x390, 16, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x382, 1, false,
                                               (uint32_t[]){ 0x31 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x389, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x388, 1, false,
                                               zero_values);
    for (i = 0x2000; i <= 0x2240; i += 0x40) {
        command_size = gpu_append_gc880_load_state(
            commands, command_size, i / 4, 12, false,
            i == 0x21c0 ? texture_reset_values : texture_zero_values);
    }
    for (i = 0x2400; i <= 0x2740; i += 0x40) {
        command_size = gpu_append_gc880_load_state(
            commands, command_size, i / 4, 12, false,
            texture_zero_values);
    }
    for (i = 0x2c00; i <= 0x2ec0; i += 0x40) {
        command_size = gpu_append_gc880_load_state(
            commands, command_size, i / 4, 1, false, texture_zero_values);
    }
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1678 / 4, 10, false,
                                               texture_zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x0900 / 4, 8, false,
                                               texture_zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x0924 / 4, 1, false,
                                               texture_zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x085c / 4, 1, false,
                                               texture_zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x101c / 4, 1, false,
                                               (uint32_t[]){ 0x100 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0xc000 / 4, 1024, false,
                                               shader_context_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0xd000 / 4, 1024, false,
                                               shader_context_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x5000 / 4, 1024, false,
                                               shader_context_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x7000 / 4, 1024, false,
                                               shader_context_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1400 / 4, 4, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1414 / 4, 7, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1434 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x1454 / 4, 3, false,
        (uint32_t[]){ 0, 0, 0x10 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x14a0 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x14a8 / 4, 4, false,
        (uint32_t[]){ UINT32_MAX, UINT32_MAX, 0, 0 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x14a4 / 4, 1, false,
                                               (uint32_t[]){ 0x000e400c });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1580 / 4, 3, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x14b8 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x3008 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1460 / 4, 8, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1430 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1410 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1480 / 4, 1, false,
                                               zero_values);
    for (i = 0x1500; i <= 0x1540; i += 0x20) {
        command_size = gpu_append_gc880_load_state(commands, command_size,
                                                   i / 4, 1, false,
                                                   zero_values);
    }
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1604 / 4, 5, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1620 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1630 / 4, 2, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1640 / 4, 4, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x1640 / 4, 4, false,
        (uint32_t[]){ 0x55555555, 0x55555555, 0x55555555, 0x55555555 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x163c / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x16a0 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x16b4 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x1654 / 4, 1, false,
        (uint32_t[]){ 0x00200000 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1658 / 4, 8, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x16a4 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x16ac / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x16a8 / 4, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x1720 / 4, 24, false,
                                               tile_state_values);
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x0a2c / 4, 1, false,
        (uint32_t[]){ 0x34000001 });
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x401, 4, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(commands, command_size,
                                               0x40c, 1, false,
                                               zero_values);
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x14a4 / 4, 1, false,
        (uint32_t[]){ 0x000e406c });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x14a4 / 4, 1, false,
        (uint32_t[]){ 0xfffffbff });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x0a28 / 4, 1, false,
        (uint32_t[]){ 0x11 });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x0a88 / 4, 1, false,
        (uint32_t[]){ 0x01000000 });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x3808 / 4, 1, false,
        (uint32_t[]){ 0x705 });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x3c00 / 4, 1, false,
        (uint32_t[]){ 0x705 });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x1604 / 4, 1, false,
        (uint32_t[]){ 0x606 });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x1630 / 4, 1, false,
        (uint32_t[]){ UINT32_MAX });
    command_size = gpu_append_gc880_load_state(
        commands, command_size, 0x1634 / 4, 1, false,
        (uint32_t[]){ UINT32_MAX });
    stl_le_p(commands + command_size,
             (1U << 27) | (1U << 16) | 0xe01);
    stl_le_p(commands + command_size + 4, (1U << 5) | 29);
    stl_le_p(commands + command_size + 8, 2U << 27);
    command_size += 12;
    if ((command_size / 4) & 1) {
        command_size += 4;
    }

    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_FLUSH), ==, 0x1f);
    g_assert_cmphex(qtest_readl(qts, GPU3D_PIPE_SELECT), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FLUSH_CACHE), ==, 0x27);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3814), ==, 1);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3818), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x381c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3820), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3828), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x382c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3834), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3838), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3854), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x384c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x600), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x63c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x644), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x650), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x680), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6bc), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x674), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x670), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x678), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x67c), ==,
                    UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x6c0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x7bc), ==,
                    0x3f800000);
    for (i = 0; i < 16; i++) {
        g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x780 + i * 4), ==,
                        0x3f800000);
    }
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x860), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x804), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x830), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xa00), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xa04), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xa68), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xc08), ==,
                    0x45000000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xc1c), ==,
                    0x42000000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xe00), ==, 1);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xe08), ==, 0x31);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xe20), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xe24), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1004), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1010), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1030), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x2000), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x21c0), ==,
                    0x00321000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x21ec), ==,
                    0x00321000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x2740), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x2c00), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x2ec0), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1678), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x169c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0900), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x091c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0924), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x085c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x101c), ==, 0x100);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1400), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x140c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1414), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x142c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1434), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1454), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x145c), ==, 0x10);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a8), ==,
                    UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a4) & 0xf, ==,
                    0xc);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x14a4) & 0x800, ==,
                    0x800);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1580), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1588), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3008), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1460), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x147c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1430), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1410), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1480), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1500), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1540), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==, 0x606);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1614), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1630), ==,
                    UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1634), ==,
                    UINT32_MAX);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1640), ==,
                    0x55555555);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x164c), ==,
                    0x55555555);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x16b4), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1654), ==,
                    0x00200000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1674), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1720), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x177c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a2c), ==,
                    0x34000001);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a88), ==,
                    0x01000000);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x0a28), ==, 0x11);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3808), ==, 0x705);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x3c00), ==, 0x705);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0x1604), ==, 0x606);
    g_assert_cmphex(qtest_readl(qts, IMX6_GPU_3D_BASE + 0xe7c), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address + command_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    1U << 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    /* Reserved bits are rejected and cannot complete a following event. */
    qtest_system_reset(qts);
    stl_le_p(commands + 4, 0x20);
    gpu_submit_gc880_commands(qts, command_address, commands, command_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));

    /* The captured context state is accepted only with its zero value. */
    qtest_system_reset(qts);
    stl_le_p(commands + 268, 1);
    gpu_submit_gc880_commands(qts, command_address, commands, 288);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_mmu_v0(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint32_t page_table = RAM_BASE + 0x4000;
    const uint32_t command_page = RAM_BASE + 0x8000;
    const uint32_t command_va = 0xffff0000;
    const uint32_t pte_address = page_table +
        ((command_va & 0x7ffff000) >> 12) * sizeof(uint32_t);
    uint8_t commands[16] = { 0 };

    stl_le_p(commands, (1U << 27) | (1U << 16) | 0xe01);
    stl_le_p(commands + 4, (1U << 5) | 29);
    stl_le_p(commands + 8, 2U << 27);
    qtest_memwrite(qts, command_page, commands, sizeof(commands));
    qtest_writel(qts, pte_address, command_page);
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
    qtest_writel(qts, GPU3D_MMU_V0_FE_PAGE_TABLE, page_table);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_va);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 2);

    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_va + sizeof(commands));
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 1U << 29);
    g_assert_false(qtest_get_irq(qts, 9));

    /* The driver's 0xabc invalid-entry fill must stop FE DMA. */
    qtest_system_reset(qts);
    qtest_writel(qts, pte_address, 0xabc);
    qtest_writel(qts, GPU3D_MMU_V0_FE_PAGE_TABLE, page_table);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_va);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_V0_FE_PAGE_TABLE), ==,
                    page_table);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_mmu_fetch(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t bootstrap[40];
    uint8_t end[8] = { 0 };
    const uint64_t bootstrap_address = RAM_BASE + 0x1000;
    const uint64_t mtlb = RAM_BASE + 0x4000;
    const uint64_t data_stlb = RAM_BASE + 0x6000;
    const uint64_t boot_stlb = RAM_BASE + 0x7000;
    const uint64_t physical_page = RAM_BASE + 0x8000;
    const uint64_t physical_page_64k = RAM_BASE + 0x10000;
    const uint32_t virtual_address = 0x40000000;
    size_t bootstrap_size;

    stl_le_p(end, 2U << 27);
    qtest_memwrite(qts, physical_page, end, sizeof(end));
    qtest_writel(qts, mtlb + 0x100, boot_stlb | 1);
    qtest_writel(qts, boot_stlb + 4, bootstrap_address | 5);
    qtest_writel(qts, mtlb + 0x400, data_stlb | 1);
    qtest_writel(qts, data_stlb, physical_page | 5);

    bootstrap_size = gpu_build_gc880_mmu_bootstrap(
        bootstrap, mtlb, mtlb + 0x1000, (7U << 8) | 1U);
    gpu_submit_gc880_commands(qts, bootstrap_address, bootstrap,
                              bootstrap_size);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_CONFIGURATION), ==, mtlb);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==,
                    mtlb + 0x1000);

    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, virtual_address);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    virtual_address + sizeof(end));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);

    /* An absent MTLB entry must not advance the completed virtual pointer. */
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, 0x80000000);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    virtual_address + sizeof(end));

    /* A 64 KiB MTLB entry selects the 64-entry table format. */
    qtest_writel(qts, mtlb + 0x200 * sizeof(uint32_t), data_stlb | 5);
    qtest_memwrite(qts, physical_page_64k, end, sizeof(end));
    qtest_writel(qts, data_stlb, physical_page_64k | 5);
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, 0x80000000);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    0x80000000 + sizeof(end));

    /* A nonzero page offset uses the same 64 KiB mapping. */
    qtest_memwrite(qts, physical_page_64k + 0x40, end, sizeof(end));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, 0x80000040);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    0x80000040 + sizeof(end));

    /* A missing 64 KiB STLB slot preserves the last completion pointer. */
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, 0x80010000);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    0x80000040 + sizeof(end));

    /* A present MTLB entry with an absent STLB entry must also fault. */
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, virtual_address + 0x1000);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    0x80000040 + sizeof(end));

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_CONFIGURATION), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_link(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t link[8];
    uint8_t continuation[16];
    const uint32_t link_address = RAM_BASE + 0x1000;
    const uint32_t continuation_address = RAM_BASE + 0x2000;
    const uint32_t safe_address = RAM_BASE + 0x4000;

    stl_le_p(link, (8U << 27) | 2);
    stl_le_p(link + 4, continuation_address);
    stl_le_p(continuation, (1U << 27) | (1U << 16) | 0x60);
    stl_le_p(continuation + 4, safe_address);
    stl_le_p(continuation + 8, 2U << 27);
    stl_le_p(continuation + 12, 0);
    qtest_memwrite(qts, link_address, link, sizeof(link));
    qtest_memwrite(qts, continuation_address, continuation,
                   sizeof(continuation));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, link_address);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);

    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==,
                    safe_address);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    continuation_address + sizeof(continuation));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);

    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_waitlink(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t waitlink[16] = { 0 };
    uint8_t link[8];
    uint8_t continuation[16] = { 0 };
    const uint32_t command_address = RAM_BASE + 0x1000;
    const uint32_t continuation_address = RAM_BASE + 0x2000;
    const uint32_t safe_address = RAM_BASE + 0x4000;

    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 1);
    stl_le_p(waitlink, (7U << 27) | 200);
    stl_le_p(waitlink + 8, (8U << 27) | 2);
    stl_le_p(waitlink + 12, command_address);
    gpu_submit_gc880_commands(qts, command_address, waitlink,
                              sizeof(waitlink));
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    command_address);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0xff);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_CONTROL) & (1U << 16), ==, 0);

    /* Replace the vendor WAIT header with a LINK to useful commands. */
    stl_le_p(link, (8U << 27) | 2);
    stl_le_p(link + 4, continuation_address);
    stl_le_p(continuation, (1U << 27) | (1U << 16) | 0x60);
    stl_le_p(continuation + 4, safe_address);
    stl_le_p(continuation + 8, 2U << 27);
    qtest_memwrite(qts, continuation_address, continuation,
                   sizeof(continuation));
    gpu_submit_gc880_commands(qts, command_address, link, sizeof(link));
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==,
                    safe_address);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    continuation_address + sizeof(continuation));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 1);

    gpu_submit_gc880_commands(qts, command_address, waitlink,
                              sizeof(waitlink));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0xff);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 1);

    /* Reserved bits in a WAIT header reject the queue without completion. */
    memset(waitlink, 0, sizeof(waitlink));
    stl_le_p(waitlink, (7U << 27) | (1U << 16) | 200);
    gpu_submit_gc880_commands(qts, command_address, waitlink, 8);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_waitlink_dma_resume(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t waitlink[16] = { 0 };
    uint8_t link[8];
    uint8_t event_commands[40] = { 0 };
    const uint32_t wait_address = RAM_BASE + 0x1000;
    const uint32_t event_address = RAM_BASE + 0x2000;
    const uint32_t event_bit = 1U << 29;
    size_t event_size;

    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), !=, 0);
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, event_bit);
    stl_le_p(waitlink, (7U << 27) | 200);
    stl_le_p(waitlink + 8, (8U << 27) | 2);
    stl_le_p(waitlink + 12, wait_address);
    qtest_memwrite(qts, wait_address, waitlink, sizeof(waitlink));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, wait_address);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, wait_address);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_clock_step(qts, 1000000);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, wait_address);
    g_assert_false(qtest_get_irq(qts, 9));

    event_size = gpu_build_pixel_event(event_commands, 29, 0);
    qtest_memwrite(qts, event_address, event_commands, event_size);
    /* Replacing the parked WAIT is sufficient to resume the GC880 FE. */
    stl_le_p(link, (8U << 27) | (event_size / 8));
    stl_le_p(link + 4, event_address);
    qtest_memwrite(qts, wait_address, link, sizeof(link));
    qtest_clock_step(qts, 1000000);

    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    event_address + event_size);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, event_bit);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_link_mmu(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t bootstrap[40];
    uint8_t link[8];
    uint8_t continuation[16];
    const uint32_t bootstrap_address = RAM_BASE + 0x1000;
    const uint32_t mtlb = RAM_BASE + 0x4000;
    const uint32_t safe_address = RAM_BASE + 0x8000;
    const uint32_t boot_stlb = RAM_BASE + 0x9000;
    const uint32_t stlb = RAM_BASE + 0xa000;
    const uint32_t link_page = RAM_BASE + 0xb000;
    const uint32_t continuation_page = RAM_BASE + 0xc000;
    const uint32_t stlb_64k = RAM_BASE + 0xd100;
    const uint32_t page_64k = RAM_BASE + 0x20000;
    const uint32_t virtual_link = 0x40000000;
    const uint32_t virtual_continuation = 0x40001000;
    const uint32_t token = (7U << 8) | 1U;
    size_t bootstrap_size;

    bootstrap_size = gpu_build_gc880_mmu_bootstrap(
        bootstrap, mtlb, safe_address, token);
    qtest_writel(qts, mtlb + 0x100, boot_stlb | 1);
    qtest_writel(qts, boot_stlb + 4, bootstrap_address | 5);
    qtest_writel(qts, mtlb + 0x400, stlb | 1);
    qtest_writel(qts, stlb, link_page | 5);
    qtest_writel(qts, stlb + 4, continuation_page | 5);
    gpu_submit_gc880_commands(qts, bootstrap_address, bootstrap,
                              bootstrap_size);

    stl_le_p(link, (8U << 27) | 2);
    stl_le_p(link + 4, virtual_continuation);
    stl_le_p(continuation, (1U << 27) | (1U << 16) | 0x60);
    stl_le_p(continuation + 4, RAM_BASE + 0x10000);
    stl_le_p(continuation + 8, 2U << 27);
    stl_le_p(continuation + 12, 0);
    qtest_memwrite(qts, link_page, link, sizeof(link));
    qtest_memwrite(qts, continuation_page, continuation,
                   sizeof(continuation));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, virtual_link);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);

    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==,
                    RAM_BASE + 0x10000);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    virtual_continuation + sizeof(continuation));

    /* The successor target also traverses the existing 64 KiB MMU mode. */
    qtest_writel(qts, mtlb + 0x200 * sizeof(uint32_t), stlb_64k | 5);
    qtest_writel(qts, stlb_64k, page_64k | 5);
    stl_le_p(link, (8U << 27) | 2);
    stl_le_p(link + 4, 0x80000100);
    stl_le_p(continuation, (1U << 27) | (1U << 16) | 0x60);
    stl_le_p(continuation + 4, RAM_BASE + 0x12000);
    stl_le_p(continuation + 8, 2U << 27);
    stl_le_p(continuation + 12, 0);
    qtest_memwrite(qts, page_64k + 0x40, link, sizeof(link));
    qtest_memwrite(qts, page_64k + 0x100, continuation,
                   sizeof(continuation));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, 0x80000040);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_MMU_SAFE_ADDRESS), ==,
                    RAM_BASE + 0x12000);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    0x80000100 + sizeof(continuation));

    /* Reject a mapped successor that wraps the FE DMA address. */
    qtest_writel(qts, mtlb + 0x3ff * sizeof(uint32_t), stlb | 1);
    qtest_writel(qts, stlb + 0x3ff * sizeof(uint32_t), link_page | 5);
    stl_le_p(link, (8U << 27) | 1);
    stl_le_p(link + 4, 0xfffffff8);
    qtest_memwrite(qts, link_page + 0xff0, link, sizeof(link));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, 0xfffffff0);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    0x80000100 + sizeof(continuation));
    qtest_quit(qts);
}

static void test_came_xts7_gpu_3d_fe_link_reject(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    uint8_t end[8] = { 0 };
    uint8_t link[8];
    const uint32_t command_address = RAM_BASE + 0x1000;
    const uint32_t completion = command_address + sizeof(end);
    unsigned int i;
    const struct {
        uint32_t header;
        uint32_t target;
        uint32_t initial_prefetch;
    } invalid[] = {
        { 8U << 27, RAM_BASE + 0x2000, 1 }, /* zero prefetch */
        { (8U << 27) | (1U << 16) | 1, RAM_BASE + 0x2000, 1 },
        { (8U << 27) | 1, RAM_BASE + 0x2004, 1 }, /* unaligned target */
        { (8U << 27) | 4097, RAM_BASE + 0x2000, 1 }, /* segment bound */
    };

    stl_le_p(end, 2U << 27);
    qtest_memwrite(qts, command_address, end, sizeof(end));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_address);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, completion);

    for (i = 0; i < ARRAY_SIZE(invalid); i++) {
        qtest_system_reset(qts);
        qtest_memwrite(qts, command_address, end, sizeof(end));
        qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_address);
        qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 1);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        completion);

        stl_le_p(link, invalid[i].header);
        stl_le_p(link + 4, invalid[i].target);
        qtest_memwrite(qts, command_address, link, sizeof(link));
        qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_address);
        qtest_writel(qts, GPU3D_FE_CONTROL,
                     (1U << 16) | invalid[i].initial_prefetch);
        g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                        completion);
    }

    /* Two individually valid segments exceed the 8,192-unit chain bound. */
    qtest_system_reset(qts);
    stl_le_p(link, (8U << 27) | 4096);
    stl_le_p(link + 4, RAM_BASE + 0x2000);
    qtest_memwrite(qts, command_address, link, sizeof(link));
    stl_le_p(link, (8U << 27) | 2);
    stl_le_p(link + 4, RAM_BASE + 0x3000);
    qtest_memwrite(qts, RAM_BASE + 0x2000, link, sizeof(link));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, command_address);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 4095);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_clock_reset(void)
{
    QTestState *qts = qtest_init("-machine came-xts7 -m 16M");
    const uint64_t gc880_command = RAM_BASE + 0x1000;
    const uint64_t gc880_wait = RAM_BASE + 0x3000;
    const uint64_t gc880_retry = RAM_BASE + 0x4000;
    const uint64_t gc320_command = RAM_BASE + 0x2000;
    const uint64_t gpu2d_sources[] = {
        264000000, 480000000, 352000000, (480000000ULL * 18) / 17,
    };
    const uint64_t gpu3d_sources[] = {
        528000000, 480000000, 594000000, 396000000,
    };
    uint8_t gc880_waitlink[16] = { 0 };
    uint32_t cbcmr;
    unsigned int selector;
    uint32_t scr;

    /* Silicon reset selects the PLL2 bypass source and PLL3 bypass. */
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ((24000000ULL * 18) / 17));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ((24000000ULL * 18) / 16));
    qtest_writel(qts, ANATOP_PLL_USB1,
                 (qtest_readl(qts, ANATOP_PLL_USB1) & ~(1U << 16)) |
                 (1U << 12));
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | 1U);
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(594000000));
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ((480000000ULL * 18) / 17));

    /* Each 2-bit selector is live; every encoded Solo parent is covered. */
    cbcmr = qtest_readl(qts, CCM_CBCMR);
    for (selector = 0; selector < ARRAY_SIZE(gpu2d_sources); selector++) {
        uint32_t programmed = (cbcmr & ~(3U << 8)) | (selector << 8);

        qtest_writel(qts, CCM_CBCMR, programmed);
        g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH),
                         ==, CLOCK_PERIOD_FROM_HZ(gpu2d_sources[selector]));
    }
    for (selector = 0; selector < ARRAY_SIZE(gpu3d_sources); selector++) {
        uint32_t programmed = (cbcmr & ~(3U << 4)) | (selector << 4);

        qtest_writel(qts, CCM_CBCMR, programmed);
        g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH),
                         ==, CLOCK_PERIOD_FROM_HZ(gpu3d_sources[selector]));
    }

    qtest_system_reset(qts);
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ((24000000ULL * 18) / 17));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ((24000000ULL * 18) / 16));
    qtest_writel(qts, ANATOP_PLL_USB1,
                 (qtest_readl(qts, ANATOP_PLL_USB1) & ~(1U << 16)) |
                 (1U << 12));
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | 1U);

    cbcmr = qtest_readl(qts, CCM_CBCMR);
    cbcmr &= ~((3U << 8) | (7U << 29) | (3U << 4) | (7U << 26));
    cbcmr |= (2U << 8) | (2U << 4);
    qtest_writel(qts, CCM_CBCMR, cbcmr);
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(352000000));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(594000000));

    cbcmr |= (1U << 29) | (1U << 26);
    qtest_writel(qts, CCM_CBCMR, cbcmr);
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(176000000));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(297000000));

    qtest_writel(qts, ANATOP_PFD_528,
                 (qtest_readl(qts, ANATOP_PFD_528) &
                  ~ANATOP_PFD1_FRAC_MASK) | (18U << ANATOP_PFD1_FRAC_SHIFT));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(264000000));

    cbcmr &= ~((7U << 29) | (7U << 26));
    qtest_writel(qts, CCM_CBCMR, cbcmr);
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(352000000));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(528000000));
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 16) | (1U << 13) | 1U);
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(24000000));
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | (1U << 12) | 1U);
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==, 0);
    qtest_writel(qts, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | 1U);
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(528000000));
    qtest_irq_intercept_in(qts, IMX6_GIC_QOM_PATH);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
    qtest_writel(qts, GPU2D_IRQ_ENABLE, 1U << 29);

    /* A selected PFD gate also stalls FE work until the guest reopens it. */
    qtest_writel(qts, ANATOP_PFD_528,
                 qtest_readl(qts, ANATOP_PFD_528) | ANATOP_PFD1_GATE);
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0);
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_wait,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_writel(qts, ANATOP_PFD_528,
                 qtest_readl(qts, ANATOP_PFD_528) & ~ANATOP_PFD1_GATE);
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(528000000));
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_retry,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_retry + 16);
    g_assert_true(qtest_get_irq(qts, 9));
    (void)qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE);

    qtest_writel(qts, CCM_CCGR1, qtest_readl(qts, CCM_CCGR1) &
                 ~(3U << 26));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0);
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_retry + 16);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    qtest_writel(qts, CCM_CCGR1, qtest_readl(qts, CCM_CCGR1) | (3U << 26));
    g_assert_cmpuint(qtest_clock_period(qts, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(528000000));
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_command + 16);
    g_assert_true(qtest_get_irq(qts, 9));
    (void)qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE);

    stl_le_p(gc880_waitlink, (7U << 27) | 200);
    stl_le_p(gc880_waitlink + 8, (8U << 27) | 2);
    stl_le_p(gc880_waitlink + 12, gc880_wait);
    qtest_memwrite(qts, gc880_wait, gc880_waitlink,
                   sizeof(gc880_waitlink));
    qtest_writel(qts, GPU3D_FE_COMMAND_ADDRESS, gc880_wait);
    qtest_writel(qts, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, gc880_wait);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0xff);
    qtest_writel(qts, CCM_CCGR1, qtest_readl(qts, CCM_CCGR1) &
                 ~(3U << 26));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0);
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_retry,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==, gc880_wait);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0);
    qtest_writel(qts, CCM_CCGR1, qtest_readl(qts, CCM_CCGR1) | (3U << 26));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IDLE), ==, 0xff);
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_retry,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_retry + 16);
    g_assert_true(qtest_get_irq(qts, 9));
    (void)qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE);

    qtest_writel(qts, CCM_CCGR1, qtest_readl(qts, CCM_CCGR1) &
                 ~(3U << 24));
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IDLE), ==, 0);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 10));
    qtest_writel(qts, CCM_CCGR1, qtest_readl(qts, CCM_CCGR1) | (3U << 24));
    g_assert_cmpuint(qtest_clock_period(qts, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(352000000));
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 29);
    g_assert_cmphex(qtest_readl(qts, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_command + 16);
    g_assert_true(qtest_get_irq(qts, 10));
    (void)qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE);

    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    gpu_submit_event(qts, IMX6_GPU_2D_BASE, gc320_command,
                     (1U << 5) | 29);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_true(qtest_get_irq(qts, 10));
    scr = qtest_readl(qts, SRC_SCR_ADDR);
    qtest_writel(qts, SRC_SCR_ADDR, scr | (1U << 1));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 9));
    g_assert_true(qtest_get_irq(qts, 10));
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 1U << 29);
    qtest_writel(qts, GPU3D_IRQ_ENABLE, 1U << 29);
    gpu_submit_event(qts, IMX6_GPU_3D_BASE, gc880_command,
                     (1U << 5) | 29);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, SRC_SCR_ADDR) & (1U << 1), ==, 0);
    qtest_writel(qts, SRC_SCR_ADDR,
                 qtest_readl(qts, SRC_SCR_ADDR) | (1U << 4));
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ENABLE), ==, 0);
    g_assert_cmphex(qtest_readl(qts, GPU2D_IRQ_ACKNOWLEDGE), ==, 0);
    g_assert_false(qtest_get_irq(qts, 10));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ENABLE), ==, 1U << 29);
    g_assert_true(qtest_get_irq(qts, 9));
    g_assert_cmphex(qtest_readl(qts, GPU3D_IRQ_ACKNOWLEDGE), ==, 1U << 29);
    g_assert_cmphex(qtest_readl(qts, SRC_SCR_ADDR) & (1U << 4), ==, 0);
    qtest_quit(qts);
}

static void test_came_xts7_gpu_migration(void)
{
    gchar *path = NULL;
    gchar *uri;
    int fd;
    QTestState *src;
    QTestState *dst;
    uint8_t commands[GPU2D_DRAW2D_BLIT_COMMAND_SIZE];
    uint8_t gc880_commands[256];
    uint8_t gc880_end[8] = { 0 };
    uint8_t gc880_link[8];
    uint8_t gc880_continuation[16];
    uint8_t gc880_waitlink[16] = { 0 };
    uint8_t gc880_pixel_commands[40] = { 0 };
    uint8_t gc880_gate_event[16] = { 0 };
    uint8_t gc320_waitlink[16] = { 0 };
    uint8_t gc320_end[8] = { 0 };
    uint8_t gc320_pixel_commands[40] = { 0 };
    const uint64_t gc320_irq_command = RAM_BASE + 0xb000;
    const uint32_t gc320_dest_key = 0xff00aa55;
    const uint32_t gc880_vs_uniforms[] = {
        0x3f800000, 0x40000000, 0x40400000, 0x40800000,
    };
    const uint32_t gc880_ps_uniform = 0x3f7f667a;
    const uint32_t gc880_fe2vs_state[] = {
        0x08002008, 0x0c088001, 0x140c2088, 0x04001188,
    };
    const uint32_t gc880_vs_input = 0x00000001;
    const uint32_t gc880_context_1a0[] = { 0x2c88abe0, 0x2c88ac20 };
    const uint32_t gc880_context_1a8[] = { 0x8, 0x8 };
    const uint32_t gc880_context_191[] = { 0x12345678, 0x9abcdef0 };
    const uint32_t gc880_captured_global_state[] = { 0x11, 0, 4, 0 };
    const uint32_t gc880_w_clip_limit = 0x3dcccccd;
    const uint32_t gc880_pa_zero_setup_6 = 0x38089113;
    const uint32_t gc880_hdepth_control = 0x00007000;
    uint8_t source[2 * sizeof(uint32_t)];
    const uint64_t command_address = RAM_BASE + 0x1000;
    const uint64_t gc880_command_address = RAM_BASE + 0x8000;
    const uint64_t gc880_mtlb = RAM_BASE + 0x10000;
    const uint64_t gc880_boot_stlb = RAM_BASE + 0x12000;
    const uint64_t gc880_stlb = RAM_BASE + 0x13000;
    const uint64_t gc880_stlb_64k = RAM_BASE + 0x16000;
    const uint64_t gc880_page0 = RAM_BASE + 0x14000;
    const uint64_t gc880_page1 = RAM_BASE + 0x15000;
    const uint64_t gc880_page_64k = RAM_BASE + 0x20000;
    const uint64_t gc880_page2 = RAM_BASE + 0x17000;
    const uint64_t gc320_wait_address = RAM_BASE + 0x9000;
    const uint64_t gc320_continuation = RAM_BASE + 0xa000;
    const uint32_t gc880_virtual_address = 0x40000000;
    const uint32_t gc320_source_key = 0xff00aa55;
    const uint64_t source_address = RAM_BASE + 0x6000;
    const uint64_t dest = RAM_BASE + 0x4000;
    uint32_t cbcmr;
    size_t command_size;
    size_t gc880_command_size;
    size_t gc880_pixel_size;
    size_t gc320_pixel_size;

    fd = g_file_open_tmp("came-xts7-gpu-migration-XXXXXX", &path, NULL);
    g_assert_cmpint(fd, >=, 0);
    close(fd);
    unlink(path);
    uri = g_strdup_printf("file:%s", path);

    src = qtest_init("-machine came-xts7 -m 16M");
    dst = qtest_init("-machine came-xts7 -m 16M -incoming defer");
    qtest_irq_intercept_in(src, IMX6_GIC_QOM_PATH);
    qtest_irq_intercept_in(dst, IMX6_GIC_QOM_PATH);

    qtest_writel(src, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | 1U);
    stl_le_p(source, 0x11223344);
    stl_le_p(source + sizeof(uint32_t), 0x55667788);
    qtest_memwrite(src, source_address, source, sizeof(source));
    command_size = gpu_build_draw2d_bitblt(
        commands, source_address, 32, 5, 1, dest, 32, 0x2005,
        (1U << 20) | 0x0c, 0, (1U << 16) | 8, 0, (1U << 16) | 2);
    gpu_submit_commands(src, command_address, commands, command_size);
    qtest_writel(src, GPU2D_DE_SRC_CONFIG, 5);
    qtest_writel(src, GPU2D_DE_PE_TRANSPARENCY, 2U << 8);
    qtest_writel(src, GPU2D_DE_SRC_COLOR_BG, gc320_source_key);
    qtest_writel(src, GPU2D_DE_SRC_COLOR_KEY_HIGH, gc320_source_key + 0x22);
    qtest_writel(src, GPU2D_DE_DEST_COLOR_KEY, gc320_dest_key);
    qtest_writel(src, GPU2D_DE_DEST_COLOR_KEY_HIGH, gc320_dest_key + 0x11);
    qtest_writel(src, gc880_mtlb + 0x100, gc880_boot_stlb | 1);
    qtest_writel(src, gc880_boot_stlb + 8 * sizeof(uint32_t),
                 gc880_command_address | 5);
    qtest_writel(src, gc880_mtlb + 0x400, gc880_stlb | 1);
    qtest_writel(src, gc880_stlb, gc880_page0 | 5);
    qtest_writel(src, gc880_stlb + 4, gc880_page1 | 5);
    qtest_writel(src, gc880_stlb + 2 * sizeof(uint32_t), gc880_page2 | 5);
    qtest_writel(src, gc880_mtlb + 0x200 * sizeof(uint32_t),
                 gc880_stlb_64k | 5);
    qtest_writel(src, gc880_stlb_64k, gc880_page_64k | 5);
    gc880_command_size = gpu_build_gc880_mmu_bootstrap(
        gc880_commands, gc880_mtlb, gc880_mtlb + 0x1000,
        (7U << 8) | 1U);
    gpu_submit_gc880_commands(src, gc880_command_address, gc880_commands,
                              gc880_command_size);
    g_assert_cmphex(qtest_readl(src, GPU3D_MMU_CONFIGURATION), ==,
                    gc880_mtlb);
    g_assert_cmphex(qtest_readl(src, GPU3D_MMU_SAFE_ADDRESS), ==,
                    gc880_mtlb + 0x1000);
    stl_le_p(gc880_end, 2U << 27);
    qtest_memwrite(src, gc880_page0, gc880_end, sizeof(gc880_end));
    qtest_memwrite(src, gc880_page1, gc880_end, sizeof(gc880_end));
    qtest_memwrite(src, gc880_page_64k, gc880_end, sizeof(gc880_end));
    qtest_writel(src, GPU3D_FE_COMMAND_ADDRESS, gc880_virtual_address);
    qtest_writel(src, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(src, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address + sizeof(gc880_end));
    stl_le_p(gc880_waitlink, (7U << 27) | 200);
    stl_le_p(gc880_waitlink + 8, (8U << 27) | 2);
    stl_le_p(gc880_waitlink + 12, gc880_virtual_address);
    qtest_memwrite(src, gc880_page0, gc880_waitlink,
                   sizeof(gc880_waitlink));
    qtest_writel(src, GPU3D_FE_COMMAND_ADDRESS, gc880_virtual_address);
    qtest_writel(src, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(src, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address);
    qtest_writel(src, GPU3D_IRQ_ENABLE, 1U << 29);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0e20,
                 gc880_hdepth_control);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x0e20), ==,
                    gc880_hdepth_control);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x080c, 2);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x100c, 2);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x080c), ==, 2);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x100c), ==, 2);
    gc880_pixel_size = gpu_build_pixel_event(
        gc880_pixel_commands, 29, 0);
    qtest_memwrite(src, gc880_page1, gc880_pixel_commands,
                   gc880_pixel_size);
    qtest_writel(src, GPU3D_FE_COMMAND_ADDRESS,
                 gc880_virtual_address + 0x1000);
    qtest_writel(src, GPU3D_FE_CONTROL,
                 (1U << 16) | (gc880_pixel_size / 8));
    g_assert_true(qtest_get_irq(src, 9));
    g_assert_cmphex(qtest_readl(src, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address + 0x1000 + gc880_pixel_size);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, 0, 0x600 / 4, ARRAY_SIZE(gc880_fe2vs_state), false,
        gc880_fe2vs_state);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x820 / 4, 1, false,
        &gc880_vs_input);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x680 / 4,
        ARRAY_SIZE(gc880_context_1a0), false, gc880_context_1a0);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x6a0 / 4,
        ARRAY_SIZE(gc880_context_1a8), false, gc880_context_1a8);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x644 / 4,
        ARRAY_SIZE(gc880_context_191), false, gc880_context_191);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x3814 / 4,
        ARRAY_SIZE(gc880_captured_global_state), false,
        gc880_captured_global_state);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x5000 / 4,
        ARRAY_SIZE(gc880_vs_uniforms), false,
        gc880_vs_uniforms);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x7000 / 4, 1, false,
        &gc880_ps_uniform);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x0a2c / 4, 1, false,
        &gc880_w_clip_limit);
    gc880_command_size = gpu_append_gc880_load_state(
        gc880_commands, gc880_command_size, 0x0a80 / 4, 1, false,
        &gc880_pa_zero_setup_6);
    stl_le_p(gc880_commands + gc880_command_size, 2U << 27);
    gc880_command_size += 8;
    qtest_memwrite(src, gc880_page1, gc880_commands, gc880_command_size);
    qtest_writel(src, GPU3D_FE_COMMAND_ADDRESS,
                 gc880_virtual_address + 0x1000);
    qtest_writel(src, GPU3D_FE_CONTROL,
                 (1U << 16) | (gc880_command_size / 8));
    g_assert_cmphex(qtest_readl(src, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address + 0x1000 + gc880_command_size);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x600), ==,
                    gc880_fe2vs_state[0]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x604), ==,
                    gc880_fe2vs_state[1]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x608), ==,
                    gc880_fe2vs_state[2]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x60c), ==,
                    gc880_fe2vs_state[3]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x820), ==,
                    gc880_vs_input);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x680), ==,
                    gc880_context_1a0[0]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x684), ==,
                    gc880_context_1a0[1]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x6a0), ==,
                    gc880_context_1a8[0]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x6a4), ==,
                    gc880_context_1a8[1]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x644), ==,
                    gc880_context_191[0]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x648), ==,
                    gc880_context_191[1]);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x381c), ==, 4);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x0a2c), ==,
                    gc880_w_clip_limit);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x0a80), ==,
                    gc880_pa_zero_setup_6);
    /* Keep the queue parked while carrying the pending pixel event. */
    qtest_memwrite(src, gc880_page0, gc880_waitlink,
                   sizeof(gc880_waitlink));
    qtest_writel(src, GPU3D_FE_COMMAND_ADDRESS, gc880_virtual_address);
    qtest_writel(src, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(src, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address);
    g_assert_cmphex(qtest_readl(src, GPU3D_IDLE), ==, 0xff);
    /* Restore the mapped END fixture used by the existing migration checks. */
    qtest_memwrite(src, gc880_page1, gc880_end, sizeof(gc880_end));
    stl_le_p(gc320_waitlink, (7U << 27) | 200);
    stl_le_p(gc320_waitlink + 8, (8U << 27) | 2);
    stl_le_p(gc320_waitlink + 12, gc320_wait_address);
    qtest_memwrite(src, gc320_wait_address, gc320_waitlink,
                   sizeof(gc320_waitlink));
    qtest_writel(src, GPU2D_FE_COMMAND_ADDRESS, gc320_wait_address);
    qtest_writel(src, GPU2D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(src, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_wait_address);
    g_assert_cmphex(qtest_readl(src, GPU2D_IDLE), ==, 0xff);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x418, 0x10203040);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x16a0, 0x00100000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1604, 0x20000686);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1604, 0x00000686);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1610, RAM_BASE + 0x11000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1614, 0x200);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1620, 0x00140080);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x163c, 0x0001ffff);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1640, 0x55555555);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1674, 0x0000a000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1654, 0x00000043);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1658, 0x2c880000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x165c, 0x2c600000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1660, 0x00000000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1664, 0x2c882800);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1668, 0x2c895000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x166c, 0xffffff00);
    qtest_writel(src, IMX6_GPU_2D_BASE + 0x418, 0x90a0b0c0);
    qtest_writel(src, GPU2D_IRQ_ENABLE, 1U << 29);
    gc320_pixel_size = gpu_build_pixel_event(
        gc320_pixel_commands, 29, 0);
    qtest_memwrite(src, gc320_irq_command, gc320_pixel_commands,
                   gc320_pixel_size);
    qtest_writel(src, GPU2D_FE_COMMAND_ADDRESS, gc320_irq_command);
    qtest_writel(src, GPU2D_FE_CONTROL,
                 (1U << 16) | (gc320_pixel_size / 8));
    g_assert_cmphex(qtest_readl(src, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_irq_command + gc320_pixel_size);
    g_assert_true(qtest_get_irq(src, 10));
    g_assert_true(qtest_get_irq(src, 9));
    /* Keep the independently parked GC320 queue state unchanged as well. */
    qtest_memwrite(src, gc320_wait_address, gc320_waitlink,
                   sizeof(gc320_waitlink));
    qtest_writel(src, GPU2D_FE_COMMAND_ADDRESS, gc320_wait_address);
    qtest_writel(src, GPU2D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(src, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_wait_address);
    qtest_writel(src, ANATOP_PFD_528,
                 (qtest_readl(src, ANATOP_PFD_528) &
                  ~ANATOP_PFD1_FRAC_MASK) | (18U << ANATOP_PFD1_FRAC_SHIFT));
    qtest_writel(src, ANATOP_PLL_USB1,
                 (qtest_readl(src, ANATOP_PLL_USB1) & ~(1U << 16)) |
                 (1U << 12));
    qtest_writel(src, ANATOP_PLL2_CTRL_ADDR,
                 ANATOP_PLL_LOCK | (1U << 13) | 1U);
    cbcmr = qtest_readl(src, CCM_CBCMR);
    cbcmr &= ~((3U << 8) | (7U << 29) | (3U << 4) | (7U << 26));
    cbcmr |= (2U << 8) | (2U << 4);
    qtest_writel(src, CCM_CBCMR, cbcmr);
    g_assert_cmpuint(qtest_clock_period(src, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(528000000));
    g_assert_cmpuint(qtest_clock_period(src, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(352000000));
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x14a4, 0xc);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x14a4), ==, 0xc);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1408, 0x3f800000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x140c, 0x4b7fffff);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1410, 0x2e000000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0a34, 0x20412000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0808, 0x00000102);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0a0c, 0x00c50000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0a10, 0x007f8000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0c00, 0);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0c04, 0);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0c08, 0x018a1119);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0c0c, 0x00fe1111);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0c20, 0x018affff);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x0c24, 0x00feffff);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1460, 0x2c880000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1480, 0x2c895000);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1414, 0x1000);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x1654), ==,
                    0x00000043);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1654, 0x00000041);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x1654), ==,
                    0x00000041);
    qtest_writel(src, IMX6_GPU_3D_BASE + 0x1654, 0x00000000);
    g_assert_cmphex(qtest_readl(src, IMX6_GPU_3D_BASE + 0x1654), ==, 0);
    qtest_writel(src, GPU2D_DE_DEST_CONFIG, 4);
    qtest_writel(src, CCM_CCGR1, qtest_readl(src, CCM_CCGR1) &
                 ~(3U << 26));
    pcf8563_migrate(src, dst, uri);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0a0c), ==,
                    0x00c50000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0a10), ==,
                    0x007f8000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0c00), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0c04), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0c08), ==,
                    0x018a1119);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0c0c), ==,
                    0x00fe1111);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0c20), ==,
                    0x018affff);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0c24), ==,
                    0x00feffff);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x418), ==,
                    0x10203040);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1604), ==,
                    0x00000686);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1610), ==,
                    RAM_BASE + 0x11000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1614), ==,
                    0x200);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1620), ==,
                    0x00140080);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x163c), ==,
                    0x0001ffff);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1640), ==,
                    0x55555555);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x16a0), ==,
                    0x00100000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1674), ==,
                    0x0000a000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1654), ==,
                    0x00000000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1658), ==,
                    0x2c880000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x165c), ==,
                    0x2c600000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1660), ==, 0);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1664), ==,
                    0x2c882800);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1668), ==,
                    0x2c895000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x166c), ==,
                    0xffffff00);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x14a4), ==, 0xc);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0e20), ==,
                    gc880_hdepth_control);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0a34), ==,
                    0x20412000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0808), ==,
                    0x00000102);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x080c), ==, 2);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x100c), ==, 2);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1408), ==,
                    0x3f800000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x140c), ==,
                    0x4b7fffff);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1410), ==,
                    0x2e000000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1460), ==,
                    0x2c880000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1480), ==,
                    0x2c895000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x1414), ==,
                    0x1000);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_2D_BASE + 0x418), ==,
                    0x90a0b0c0);
    g_assert_true(qtest_get_irq(dst, 10));
    g_assert_true(qtest_get_irq(dst, 9));
    g_assert_cmphex(qtest_readl(dst, GPU2D_IRQ_ENABLE), ==, 1U << 29);
    g_assert_cmphex(qtest_readl(dst, GPU2D_IRQ_ACKNOWLEDGE), ==,
                    1U << 29);
    g_assert_false(qtest_get_irq(dst, 10));
    g_assert_cmphex(qtest_readl(dst, GPU3D_IRQ_ENABLE), ==, 1U << 29);
    g_assert_cmphex(qtest_readl(dst, GPU3D_IRQ_ACKNOWLEDGE), ==,
                    1U << 29);
    g_assert_false(qtest_get_irq(dst, 9));
    g_assert_cmphex(qtest_readl(dst, GPU3D_MMU_CONFIGURATION), ==,
                    gc880_mtlb);
    g_assert_cmphex(qtest_readl(dst, GPU3D_MMU_SAFE_ADDRESS), ==,
                    gc880_mtlb + 0x1000);
    g_assert_cmphex(qtest_readl(dst, GPU3D_SEMAPHORE_TOKEN), ==,
                    (7U << 8) | 1U);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x600), ==,
                    gc880_fe2vs_state[0]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x604), ==,
                    gc880_fe2vs_state[1]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x608), ==,
                    gc880_fe2vs_state[2]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x60c), ==,
                    gc880_fe2vs_state[3]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x820), ==,
                    gc880_vs_input);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x680), ==,
                    gc880_context_1a0[0]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x684), ==,
                    gc880_context_1a0[1]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x6a0), ==,
                    gc880_context_1a8[0]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x6a4), ==,
                    gc880_context_1a8[1]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x644), ==,
                    gc880_context_191[0]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x648), ==,
                    gc880_context_191[1]);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x3814), ==, 0x11);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x381c), ==, 4);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0a2c), ==,
                    gc880_w_clip_limit);
    g_assert_cmphex(qtest_readl(dst, IMX6_GPU_3D_BASE + 0x0a80), ==,
                    gc880_pa_zero_setup_6);
    g_assert_cmphex(qtest_readl(dst, CCM_CBCMR) &
                    ((3U << 8) | (7U << 29) | (3U << 4) | (7U << 26)), ==,
                    cbcmr &
                    ((3U << 8) | (7U << 29) | (3U << 4) | (7U << 26)));
    g_assert_cmphex(qtest_readl(dst, ANATOP_PFD_528) &
                    ANATOP_PFD1_FRAC_MASK, ==, 18U << ANATOP_PFD1_FRAC_SHIFT);
    g_assert_cmphex(qtest_readl(dst, ANATOP_PLL_USB1) &
                    ((1U << 16) | (1U << 13) | (1U << 12)), ==,
                    qtest_readl(src, ANATOP_PLL_USB1) &
                    ((1U << 16) | (1U << 13) | (1U << 12)));
    g_assert_cmphex(qtest_readl(dst, ANATOP_PLL2_CTRL_ADDR) &
                    ((1U << 16) | (1U << 13) | (1U << 12)), ==,
                    qtest_readl(src, ANATOP_PLL2_CTRL_ADDR) &
                    ((1U << 16) | (1U << 13) | (1U << 12)));
    g_assert_cmphex(qtest_readl(dst, CCM_CCGR1) & (3U << 26), ==, 0);
    g_assert_cmpuint(qtest_clock_period(dst, GPU3D_CCM_CLOCK_QOM_PATH), ==, 0);
    g_assert_cmphex(qtest_readl(dst, GPU3D_IDLE), ==, 0);
    g_assert_cmphex(qtest_readl(dst, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_wait_address);
    g_assert_cmphex(qtest_readl(dst, GPU2D_IDLE), ==, 0xff);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_DEST_ADDRESS), ==,
                    dest);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_DEST_CONFIG), ==, 4);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_SRC_ADDRESS), ==,
                    source_address);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_SRC_CONFIG), ==, 5);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_PE_TRANSPARENCY), ==,
                    2U << 8);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_SRC_COLOR_BG), ==,
                    gc320_source_key);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_SRC_COLOR_KEY_HIGH), ==,
                    gc320_source_key + 0x22);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_DEST_COLOR_KEY), ==,
                    gc320_dest_key);
    g_assert_cmphex(qtest_readl(dst, GPU2D_DE_DEST_COLOR_KEY_HIGH), ==,
                    gc320_dest_key + 0x11);
    g_assert_cmphex(qtest_readl(dst, dest), ==, 0x55667788);
    g_assert_cmphex(qtest_readl(dst, dest + 4), ==, 0);
    g_assert_cmphex(qtest_readl(dst, dest + 8), ==, 0);

    /* The migrated CCM gate still blocks GC880 submission until reopened. */
    (void)qtest_readl(dst, GPU3D_IRQ_ACKNOWLEDGE);
    stl_le_p(gc880_gate_event, (1U << 27) | (1U << 16) | 0xe01);
    stl_le_p(gc880_gate_event + 4, (1U << 5) | 29);
    stl_le_p(gc880_gate_event + 8, 2U << 27);
    qtest_memwrite(dst, gc880_page2, gc880_gate_event,
                   sizeof(gc880_gate_event));
    qtest_writel(dst, GPU3D_FE_COMMAND_ADDRESS,
                 gc880_virtual_address + 0x2000);
    qtest_writel(dst, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address);
    g_assert_false(qtest_get_irq(dst, 9));
    qtest_writel(dst, CCM_CCGR1,
                 qtest_readl(dst, CCM_CCGR1) | (3U << 26));
    g_assert_cmpuint(qtest_clock_period(dst, GPU3D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(528000000));
    g_assert_cmpuint(qtest_clock_period(dst, GPU2D_CCM_CLOCK_QOM_PATH), ==,
                     CLOCK_PERIOD_FROM_HZ(352000000));
    qtest_writel(dst, GPU3D_FE_COMMAND_ADDRESS,
                 gc880_virtual_address + 0x2000);
    qtest_writel(dst, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address + 0x2000 + 16);
    g_assert_true(qtest_get_irq(dst, 9));

    /* The migrated root and guest RAM tables translate a second page. */
    qtest_writel(dst, GPU3D_FE_COMMAND_ADDRESS,
                 gc880_virtual_address + 0x1000);
    qtest_writel(dst, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address + 0x1000 + sizeof(gc880_end));

    /* Migrated page tables and guest RAM drive a linked continuation. */
    stl_le_p(gc880_link, (8U << 27) | 2);
    stl_le_p(gc880_link + 4, gc880_virtual_address + 0x2000);
    stl_le_p(gc880_continuation,
             (1U << 27) | (1U << 16) | 0x60);
    stl_le_p(gc880_continuation + 4, gc880_mtlb + 0x2000);
    stl_le_p(gc880_continuation + 8, 2U << 27);
    stl_le_p(gc880_continuation + 12, 0);
    qtest_memwrite(dst, gc880_page1, gc880_link, sizeof(gc880_link));
    qtest_memwrite(dst, gc880_page2, gc880_continuation,
                   sizeof(gc880_continuation));
    qtest_writel(dst, GPU3D_FE_COMMAND_ADDRESS,
                 gc880_virtual_address + 0x1000);
    qtest_writel(dst, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(dst, GPU3D_MMU_SAFE_ADDRESS), ==,
                    gc880_mtlb + 0x2000);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address + 0x2000 +
                    sizeof(gc880_continuation));
    g_assert_cmphex(qtest_readl(dst, GPU3D_IDLE), ==, 1);

    /* Migrated GC320 WAIT state resumes from its guest-RAM LINK update. */
    stl_le_p(gc320_waitlink, (8U << 27) | 1);
    stl_le_p(gc320_waitlink + 4, gc320_continuation);
    stl_le_p(gc320_end, 2U << 27);
    qtest_memwrite(dst, gc320_wait_address, gc320_waitlink,
                   sizeof(gc320_waitlink));
    qtest_memwrite(dst, gc320_continuation, gc320_end, sizeof(gc320_end));
    qtest_clock_step(dst, 1000000);
    g_assert_cmphex(qtest_readl(dst, GPU2D_FE_DMA_ADDRESS), ==,
                    gc320_continuation + sizeof(gc320_end));
    g_assert_cmphex(qtest_readl(dst, GPU2D_IDLE), ==, 1);

    /* Re-park at the migrated queue head before changing it through RAM. */
    stl_le_p(gc880_waitlink, (7U << 27) | 200);
    stl_le_p(gc880_waitlink + 8, (8U << 27) | 2);
    stl_le_p(gc880_waitlink + 12, gc880_virtual_address);
    qtest_memwrite(dst, gc880_page0, gc880_waitlink,
                   sizeof(gc880_waitlink));
    qtest_writel(dst, GPU3D_FE_COMMAND_ADDRESS, gc880_virtual_address);
    qtest_writel(dst, GPU3D_FE_CONTROL, (1U << 16) | 2);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address);

    /* Replace the parked WAIT with LINK and resume without an MMIO doorbell. */
    stl_le_p(gc880_link, (8U << 27) | 2);
    stl_le_p(gc880_link + 4, gc880_virtual_address + 0x2000);
    stl_le_p(gc880_continuation,
             (1U << 27) | (1U << 16) | 0x60);
    stl_le_p(gc880_continuation + 4, gc880_mtlb + 0x3000);
    stl_le_p(gc880_continuation + 8, 2U << 27);
    stl_le_p(gc880_continuation + 12, 0);
    qtest_memwrite(dst, gc880_page0, gc880_link, sizeof(gc880_link));
    qtest_memwrite(dst, gc880_page2, gc880_continuation,
                   sizeof(gc880_continuation));
    qtest_clock_step(dst, 1000000);
    g_assert_cmphex(qtest_readl(dst, GPU3D_MMU_SAFE_ADDRESS), ==,
                    gc880_mtlb + 0x3000);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    gc880_virtual_address + 0x2000 +
                    sizeof(gc880_continuation));
    g_assert_cmphex(qtest_readl(dst, GPU3D_IDLE), ==, 1);

    /* Migrated guest RAM also supplies the 64 KiB STLB and mapped page. */
    qtest_writel(dst, GPU3D_FE_COMMAND_ADDRESS, 0x80000000);
    qtest_writel(dst, GPU3D_FE_CONTROL, (1U << 16) | 1);
    g_assert_cmphex(qtest_readl(dst, GPU3D_FE_DMA_ADDRESS), ==,
                    0x80000000 + sizeof(gc880_end));

    qtest_quit(dst);
    qtest_quit(src);
    unlink(path);
    g_free(path);
    g_free(uri);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    qtest_add_func("came-xts7/topology", test_came_xts7_topology);
    qtest_add_func("came-xts7/fec-phy-id", test_came_xts7_fec_phy_id);
    qtest_add_func("came-xts7/emmc-boot-partitions",
                   test_came_xts7_emmc_boot_partitions);
    qtest_add_func("came-xts7/emmc-auto-cmd23-migration",
                   test_came_xts7_emmc_auto_cmd23_migration);
    qtest_add_func("came-xts7/anatop-usb-plls",
                   test_came_xts7_anatop_usb_plls);
    qtest_add_func("came-xts7/anatop-usb-plls-migration",
                   test_came_xts7_anatop_usb_plls_migration);
    qtest_add_func("came-xts7/sdio", test_came_xts7_sdio);
    qtest_add_func("came-xts7/sdio-window", test_came_xts7_sdio_window);
    qtest_add_func("came-xts7/sdio-uf60xx-bootstrap",
                   test_came_xts7_sdio_uf60xx_bootstrap);
    qtest_add_func("came-xts7/sdio-block", test_came_xts7_sdio_block);
    qtest_add_func("came-xts7/sdio-irq", test_came_xts7_sdio_irq);
    qtest_add_func("came-xts7/sdio-irq-migration",
                   test_came_xts7_sdio_irq_migration);
    qtest_add_func("came-xts7/sdio-window-migration",
                   test_came_xts7_sdio_window_migration);
    qtest_add_func("came-xts7/rtc", test_came_xts7_rtc);
    qtest_add_func("came-xts7/rtc-alarm", test_came_xts7_rtc_alarm);
    qtest_add_func("came-xts7/rtc-timer", test_came_xts7_rtc_timer);
    qtest_add_func("came-xts7/rtc-clkout", test_came_xts7_rtc_clkout);
    qtest_add_func("came-xts7/rtc-timer-migration-countdown",
                   test_came_xts7_rtc_timer_migration_countdown);
    qtest_add_func("came-xts7/rtc-timer-migration-pulse",
                   test_came_xts7_rtc_timer_migration_pulse);
    qtest_add_func("came-xts7/snvs-rtc", test_came_xts7_snvs_rtc);
    qtest_add_func("came-xts7/snvs-generic-defaults",
                   test_came_xts7_snvs_generic_defaults);
    qtest_add_func("came-xts7/eeprom", test_came_xts7_eeprom);
    qtest_add_func("came-xts7/eeprom-persistence",
                   test_came_xts7_eeprom_persistence);
    qtest_add_func("came-xts7/eeprom-migration",
                   test_came_xts7_eeprom_migration);
    qtest_add_func("came-xts7/eeprom-migration-config-mismatch",
                   test_came_xts7_eeprom_migration_config_mismatch);
    qtest_add_func("came-xts7/st1633i", test_came_xts7_st1633i);
    qtest_add_func("came-xts7/st1633i-host-input",
                   test_came_xts7_st1633i_host_input);
    qtest_add_func("came-xts7/st1633i-migration",
                   test_came_xts7_st1633i_migration);
    qtest_add_func("came-xts7/adv7280", test_came_xts7_adv7280);
    qtest_add_func("came-xts7/adv7280-intrq-migration",
                   test_came_xts7_adv7280_intrq_migration);
    qtest_add_func("came-xts7/sgtl5000", test_came_xts7_sgtl5000);
    qtest_add_func("came-xts7/gpc", test_came_xts7_gpc);
    qtest_add_func("came-xts7/gpc-migration",
                   test_came_xts7_gpc_migration);
    qtest_add_func("came-xts7/mmdc", test_came_xts7_mmdc);
    qtest_add_func("came-xts7/ssi1", test_came_xts7_ssi1);
    qtest_add_func("came-xts7/ssi1-irq", test_came_xts7_ssi1_irq);
    qtest_add_func("came-xts7/ssi1-tx0-shift",
                   test_came_xts7_ssi1_tx0_shift);
    qtest_add_func("came-xts7/ssi1-tx0-shift-migration",
                   test_came_xts7_ssi1_tx0_shift_migration);
    qtest_add_func("came-xts7/ssi1-irq-migration",
                   test_came_xts7_ssi1_irq_migration);
    qtest_add_func("came-xts7/ssi1-last-slot",
                   test_came_xts7_ssi1_last_slot);
    qtest_add_func("came-xts7/ssi1-last-slot-migration",
                   test_came_xts7_ssi1_last_slot_migration);
    qtest_add_func("came-xts7/ssi1-dma-req", test_came_xts7_ssi1_dma_req);
    qtest_add_func("came-xts7/ssi1-sdma-event-wiring",
                   test_came_xts7_ssi1_sdma_event_wiring);
    qtest_add_func("came-xts7/ssi1-dma-req-migration",
                   test_came_xts7_ssi1_dma_req_migration);
    qtest_add_func("came-xts7/ssi1-tx1-fifo",
                   test_came_xts7_ssi1_tx1_fifo);
    qtest_add_func("came-xts7/ssi1-tx1-migration",
                   test_came_xts7_ssi1_tx1_migration);
    qtest_add_func("came-xts7/ssi1-rx0-fifo",
                   test_came_xts7_ssi1_rx0_fifo);
    qtest_add_func("came-xts7/ssi1-rx0-migration",
                   test_came_xts7_ssi1_rx0_migration);
    qtest_add_func("came-xts7/ssi1-rx0-irq",
                   test_came_xts7_ssi1_rx0_irq);
    qtest_add_func("came-xts7/ssi1-rx1-fifo",
                   test_came_xts7_ssi1_rx1_fifo);
    qtest_add_func("came-xts7/ssi1-rx1-irq",
                   test_came_xts7_ssi1_rx1_irq);
    qtest_add_func("came-xts7/ssi1-rx1-migration",
                   test_came_xts7_ssi1_rx1_migration);
    qtest_add_func("came-xts7/ssi1-rx1-irq-migration",
                   test_came_xts7_ssi1_rx1_irq_migration);
    qtest_add_func("came-xts7/audmux", test_came_xts7_audmux);
    qtest_add_func("came-xts7/asrc", test_came_xts7_asrc);
    qtest_add_func("came-xts7/sdma", test_came_xts7_sdma);
    qtest_add_func("came-xts7/sdma-dm-migration",
                   test_came_xts7_sdma_dm_migration);
    qtest_add_func("came-xts7/pwm", test_came_xts7_pwm);
    qtest_add_func("came-xts7/pwm-events", test_came_xts7_pwm_events);
    qtest_add_func("came-xts7/pwm-output", test_came_xts7_pwm_output);
    qtest_add_func("came-xts7/sd4-dat1-pwm3-mux",
                   test_came_xts7_sd4_dat1_pwm3_mux);
    qtest_add_func("came-xts7/sd4-dat1-pad-control",
                   test_came_xts7_sd4_dat1_pad_control);
    qtest_add_func("came-xts7/pwm-event-migration",
                   test_came_xts7_pwm_event_migration);
    qtest_add_func("came-xts7/pwm-clock", test_came_xts7_pwm_clock);
    qtest_add_func("came-xts7/pwm-clock-migration",
                   test_came_xts7_pwm_clock_migration);
    qtest_add_func("came-xts7/ssi1-clock", test_came_xts7_ssi1_clock);
    qtest_add_func("came-xts7/ssi1-clock-migration",
                   test_came_xts7_ssi1_clock_migration);
    qtest_add_func("came-xts7/pwm-counter",
                   test_came_xts7_pwm_counter);
    qtest_add_func("came-xts7/pwm-counter-migration",
                   test_came_xts7_pwm_counter_migration);
    qtest_add_func("came-xts7/pwm-migration",
                   test_came_xts7_pwm_migration);
    qtest_add_func("came-xts7/pwm-irq-migration",
                   test_came_xts7_pwm_irq_migration);
    qtest_add_func("came-xts7/ipu-channel-ready",
                   test_came_xts7_ipu_channel_ready);
    qtest_add_func("came-xts7/ipu-current-buffer",
                   test_came_xts7_ipu_current_buffer);
    qtest_add_func("came-xts7/ipu-triple-buffer",
                   test_came_xts7_ipu_triple_buffer);
    qtest_add_func("came-xts7/ipu-triple-buffer-migration",
                   test_came_xts7_ipu_triple_buffer_migration);
    qtest_add_func("came-xts7/ipu-sub-addr",
                   test_came_xts7_ipu_sub_addr);
    qtest_add_func("came-xts7/ipu-sub-addr-migration",
                   test_came_xts7_ipu_sub_addr_migration);
    qtest_add_func("came-xts7/ipu-int-stat",
                   test_came_xts7_ipu_int_stat);
    qtest_add_func("came-xts7/ipu-channel-ready-migration",
                   test_came_xts7_ipu_channel_ready_migration);
    qtest_add_func("came-xts7/ipu-conf", test_came_xts7_ipu_conf);
    qtest_add_func("came-xts7/ipu-dmfc", test_came_xts7_ipu_dmfc);
    qtest_add_func("came-xts7/ipu-int-ctrl",
                   test_came_xts7_ipu_int_ctrl);
    qtest_add_func("came-xts7/ipu-csi1-cpd",
                   test_came_xts7_ipu_csi1_cpd);
    qtest_add_func("came-xts7/ipu-csi0-setup",
                   test_came_xts7_ipu_csi0_setup);
    qtest_add_func("came-xts7/ipu-csi0-setup-migration",
                   test_came_xts7_ipu_csi0_setup_migration);
    qtest_add_func("came-xts7/ipu-cpmem", test_came_xts7_ipu_cpmem);
    qtest_add_func("came-xts7/ipu-scanout", test_came_xts7_ipu_scanout);
    qtest_add_func("came-xts7/ipu-fb-page-flip",
                   test_came_xts7_ipu_fb_page_flip);
    qtest_add_func("came-xts7/ipu-page-flip-migration",
                   test_came_xts7_ipu_page_flip_migration);
    qtest_add_func("came-xts7/ipu-channel23-nfack-frame-irq",
                   test_came_xts7_ipu_channel23_nfack_frame_irq);
    qtest_add_func("came-xts7/ipu-channel23-eof-frame-irq",
                   test_came_xts7_ipu_channel23_eof_frame_irq);
    qtest_add_func("came-xts7/ipu-cpmem-migration",
                   test_came_xts7_ipu_cpmem_migration);
    qtest_add_func("came-xts7/ipu-conf-migration",
                   test_came_xts7_ipu_conf_migration);
    qtest_add_func("came-xts7/ipu-disp-gen",
                   test_came_xts7_ipu_disp_gen);
    qtest_add_func("came-xts7/ipu-disp-gen-migration",
                   test_came_xts7_ipu_disp_gen_migration);
    qtest_add_func("came-xts7/ipu-mem-rst", test_came_xts7_ipu_mem_rst);
    qtest_add_func("came-xts7/ipu-mem-rst-migration",
                   test_came_xts7_ipu_mem_rst_migration);
    qtest_add_func("came-xts7/ipu-dc-map", test_came_xts7_ipu_dc_map);
    qtest_add_func("came-xts7/ipu-dc-map-migration",
                   test_came_xts7_ipu_dc_map_migration);
    qtest_add_func("came-xts7/ipu-dc-disp-conf2-0",
                   test_came_xts7_ipu_dc_disp_conf2_0);
    qtest_add_func("came-xts7/ipu-dc-disp-conf2-0-migration",
                   test_came_xts7_ipu_dc_disp_conf2_0_migration);
    qtest_add_func("came-xts7/ipu-dc-disp-conf1",
                   test_came_xts7_ipu_dc_disp_conf1);
    qtest_add_func("came-xts7/ipu-dc-disp-conf1-migration",
                   test_came_xts7_ipu_dc_disp_conf1_migration);
    qtest_add_func("came-xts7/ipu-dc-ugde",
                   test_came_xts7_ipu_dc_ugde);
    qtest_add_func("came-xts7/ipu-di0-clockgen",
                   test_came_xts7_ipu_di0_clockgen);
    qtest_add_func("came-xts7/ipu-di0-clockgen-migration",
                   test_came_xts7_ipu_di0_clockgen_migration);
    qtest_add_func("came-xts7/ipu-di0-general-migration",
                   test_came_xts7_ipu_di0_general_migration);
    qtest_add_func("came-xts7/ipu-di0-pol", test_came_xts7_ipu_di0_pol);
    qtest_add_func("came-xts7/ipu-di0-pol-migration",
                   test_came_xts7_ipu_di0_pol_migration);
    qtest_add_func("came-xts7/ipu-di0-sync-as-gen",
                   test_came_xts7_ipu_di0_sync_as_gen);
    qtest_add_func("came-xts7/ipu-di0-sync-as-gen-migration",
                   test_came_xts7_ipu_di0_sync_as_gen_migration);
    qtest_add_func("came-xts7/ipu-di0-dw-gen0",
                   test_came_xts7_ipu_di0_dw_gen0);
    qtest_add_func("came-xts7/ipu-di0-dw-gen0-migration",
                   test_came_xts7_ipu_di0_dw_gen0_migration);
    qtest_add_func("came-xts7/ipu-di0-sync-wave1",
                   test_came_xts7_ipu_di0_sync_wave1);
    qtest_add_func("came-xts7/ipu-di0-sync-wave1-migration",
                   test_came_xts7_ipu_di0_sync_wave1_migration);
    qtest_add_func("came-xts7/ipu-di0-sync-wave2",
                   test_came_xts7_ipu_di0_sync_wave2);
    qtest_add_func("came-xts7/ipu-di0-sync-wave2-migration",
                   test_came_xts7_ipu_di0_sync_wave2_migration);
    qtest_add_func("came-xts7/ipu-di0-sync-wave3-9",
                   test_came_xts7_ipu_di0_sync_wave3_9);
    qtest_add_func("came-xts7/ipu-di0-sync-wave3-9-migration",
                   test_came_xts7_ipu_di0_sync_wave3_9_migration);
    qtest_add_func("came-xts7/ipu-di0-dw-set3-0",
                   test_came_xts7_ipu_di0_dw_set3_0);
    qtest_add_func("came-xts7/ipu-di0-dw-set3-0-migration",
                   test_came_xts7_ipu_di0_dw_set3_0_migration);
    qtest_add_func("came-xts7/ipu-di0-stp-rep1",
                   test_came_xts7_ipu_di0_stp_rep1);
    qtest_add_func("came-xts7/ipu-di0-stp-rep1-migration",
                   test_came_xts7_ipu_di0_stp_rep1_migration);
    qtest_add_func("came-xts7/ipu-di0-stp-rep23",
                   test_came_xts7_ipu_di0_stp_rep23);
    qtest_add_func("came-xts7/ipu-di0-stp-rep23-migration",
                   test_came_xts7_ipu_di0_stp_rep23_migration);
    qtest_add_func("came-xts7/ipu-di0-stp-rep49",
                   test_came_xts7_ipu_di0_stp_rep49);
    qtest_add_func("came-xts7/ipu-di0-stp-rep49-migration",
                   test_came_xts7_ipu_di0_stp_rep49_migration);
    qtest_add_func("came-xts7/ipu-di0-scr-conf",
                   test_came_xts7_ipu_di0_scr_conf);
    qtest_add_func("came-xts7/ipu-di0-scr-conf-migration",
                   test_came_xts7_ipu_di0_scr_conf_migration);
    qtest_add_func("came-xts7/display-clock",
                   test_came_xts7_display_clock);
    qtest_add_func("came-xts7/display-clock-migration",
                   test_came_xts7_display_clock_migration);
    qtest_add_func("came-xts7/iomuxc-gpr",
                   test_came_xts7_iomuxc_gpr);
    qtest_add_func("came-xts7/iomuxc-gpr-migration",
                   test_came_xts7_iomuxc_gpr_migration);
    qtest_add_func("came-xts7/gpu-identity",
                   test_came_xts7_gpu_identity);
    qtest_add_func("came-xts7/gpu-probe-reset",
                   test_came_xts7_gpu_probe_reset);
    qtest_add_func("came-xts7/gpu-event-irq",
                   test_came_xts7_gpu_event_irq);
    qtest_add_func("came-xts7/gpu-2d-fe-tile-status-flush",
                   test_came_xts7_gpu_2d_fe_tile_status_flush);
    qtest_add_func("came-xts7/gpu-3d-fe-mmu-flush",
                   test_came_xts7_gpu_3d_fe_mmu_flush);
    qtest_add_func("came-xts7/gpu-3d-fe-mmu-v0",
                   test_came_xts7_gpu_3d_fe_mmu_v0);
    qtest_add_func("came-xts7/gpu-pgc-power",
                   test_came_xts7_gpu_pgc_power);
    qtest_add_func("came-xts7/gpu-pgc-power-migration",
                   test_came_xts7_gpu_pgc_power_migration);
    qtest_add_func("came-xts7/gpu-command-load-state",
                   test_came_xts7_gpu_command_load_state);
    qtest_add_func("came-xts7/gpu-draw2d-clear",
                   test_came_xts7_gpu_draw2d_clear);
    qtest_add_func("came-xts7/gpu-draw2d-pattern-clear",
                   test_came_xts7_gpu_draw2d_pattern_clear);
    qtest_add_func("came-xts7/gpu-draw2d-line",
                   test_came_xts7_gpu_draw2d_line);
    qtest_add_func("came-xts7/gpu-draw2d-r5g6b5-line",
                   test_came_xts7_gpu_draw2d_r5g6b5_line);
    qtest_add_func("came-xts7/gpu-draw2d-a4r4g4b4-line",
                   test_came_xts7_gpu_draw2d_a4r4g4b4_line);
    qtest_add_func("came-xts7/gpu-draw2d-a1r5g5b5-line",
                   test_came_xts7_gpu_draw2d_a1r5g5b5_line);
    qtest_add_func("came-xts7/gpu-draw2d-r5g6b5-clear",
                   test_came_xts7_gpu_draw2d_r5g6b5_clear);
    qtest_add_func("came-xts7/gpu-draw2d-packed16-clear",
                   test_came_xts7_gpu_draw2d_packed16_clear);
    qtest_add_func("came-xts7/gpu-draw2d-a8r8g8b8-clear",
                   test_came_xts7_gpu_draw2d_a8r8g8b8_clear);
    qtest_add_func("came-xts7/gpu-2d-fe-waitlink",
                   test_came_xts7_gpu_2d_fe_waitlink);
    qtest_add_func("came-xts7/gpu-2d-fe-waitlink-dma-resume",
                   test_came_xts7_gpu_2d_fe_waitlink_dma_resume);
    qtest_add_func("came-xts7/gpu-draw2d-bitblt",
                   test_came_xts7_gpu_draw2d_bitblt);
    qtest_add_func("came-xts7/gpu-draw2d-bitblt-color-key",
                   test_came_xts7_gpu_draw2d_bitblt_color_key);
    qtest_add_func("came-xts7/gpu-draw2d-bitblt-dest-color-key",
                   test_came_xts7_gpu_draw2d_bitblt_dest_color_key);
    qtest_add_func("came-xts7/gpu-draw2d-bitblt-color-key-range",
                   test_came_xts7_gpu_draw2d_bitblt_color_key_range);
    qtest_add_func("came-xts7/gpu-draw2d-bitblt-dest-color-key-range",
                   test_came_xts7_gpu_draw2d_bitblt_dest_color_key_range);
    qtest_add_func("came-xts7/gpu-draw2d-bitblt-both-color-key-ranges",
                   test_came_xts7_gpu_draw2d_bitblt_both_color_key_ranges);
    qtest_add_func("came-xts7/gpu-draw2d-r5g6b5-bitblt",
                   test_came_xts7_gpu_draw2d_r5g6b5_bitblt);
    qtest_add_func("came-xts7/gpu-draw2d-r5g6b5-bitblt-reject",
                   test_came_xts7_gpu_draw2d_r5g6b5_bitblt_reject);
    qtest_add_func("came-xts7/gpu-draw2d-a8r8g8b8-bitblt",
                   test_came_xts7_gpu_draw2d_a8r8g8b8_bitblt);
    qtest_add_func("came-xts7/gpu-draw2d-packed16-bitblt",
                   test_came_xts7_gpu_draw2d_packed16_bitblt);
    qtest_add_func("came-xts7/gpu-draw2d-yuy2-bitblt",
                   test_came_xts7_gpu_draw2d_yuy2_bitblt);
    qtest_add_func("came-xts7/gpu-draw2d-yuy2-bitblt-reject",
                   test_came_xts7_gpu_draw2d_yuy2_bitblt_reject);
    qtest_add_func("came-xts7/gpu-draw2d-bitblt-reject",
                   test_came_xts7_gpu_draw2d_bitblt_reject);
    qtest_add_func("came-xts7/gpu-draw2d-reject",
                   test_came_xts7_gpu_draw2d_reject);
    qtest_add_func("came-xts7/gpu-3d-fe-unsupported",
                   test_came_xts7_gpu_3d_fe_unsupported);
    qtest_add_func("came-xts7/gpu-3d-fe-mmu-bootstrap",
                   test_came_xts7_gpu_3d_fe_mmu_bootstrap);
    qtest_add_func("came-xts7/gpu-3d-fe-captured-startup",
                   test_came_xts7_gpu_3d_fe_captured_startup);
    qtest_add_func("came-xts7/gpu-3d-fe-terminal-state",
                   test_came_xts7_gpu_3d_fe_terminal_state);
    qtest_add_func("came-xts7/gpu-captured-logic-depth-mask",
                   test_came_xts7_gpu_captured_logic_depth_mask);
    qtest_add_func("came-xts7/gpu-captured-hdepth-control",
                   test_came_xts7_gpu_captured_hdepth_control);
    qtest_add_func("came-xts7/gpu-captured-viewport-scale-z",
                   test_came_xts7_gpu_captured_viewport_scale_z);
    qtest_add_func("came-xts7/gpu-captured-line-width",
                   test_came_xts7_gpu_captured_line_width);
    qtest_add_func("came-xts7/gpu-captured-pa-config-wide-line-widths",
                   test_came_xts7_gpu_captured_pa_config_and_wide_line_widths);
    qtest_add_func("came-xts7/gpu-3d-color-auto-disable-count",
                   test_came_xts7_gpu_3d_color_auto_disable_count);
    qtest_add_func("came-xts7/gpu-3d-resolve-copy",
                   test_came_xts7_gpu_3d_resolve_copy);
    qtest_add_func("came-xts7/gpu-3d-resolve-captured-tiled",
                   test_came_xts7_gpu_3d_resolve_captured_tiled);
    qtest_add_func("came-xts7/gpu-3d-resolve-clear",
                   test_came_xts7_gpu_3d_resolve_clear);
    qtest_add_func("came-xts7/gpu-3d-resolve-captured-clear",
                   test_came_xts7_gpu_3d_resolve_captured_clear);
    qtest_add_func("came-xts7/gpu-3d-fe-large-link-resolve",
                   test_came_xts7_gpu_3d_fe_large_link_resolve);
    qtest_add_func("came-xts7/gpu-3d-draw-instanced-fe",
                   test_came_xts7_gpu_3d_draw_instanced_fe);
    qtest_add_func("came-xts7/gpu-frame695-render",
                   test_came_xts7_gpu_frame695_replay);
    qtest_add_func("came-xts7/gpu-frame695-triangle-fan",
                   test_came_xts7_gpu_frame695_triangle_fan);
    qtest_add_func("came-xts7/gpu-frame695-vertex-reuse-fan",
                   test_came_xts7_gpu_frame695_vertex_reuse_fan);
    qtest_add_func("came-xts7/gpu-frame695-pixel-uniform",
                   test_came_xts7_gpu_frame695_pixel_uniform);
    qtest_add_func("came-xts7/gpu-frame695-stride8-render",
                   test_came_xts7_gpu_frame695_stride8_replay);
    qtest_add_func("came-xts7/gpu-frame695-captured-depth-render",
                   test_came_xts7_gpu_frame695_captured_depth_replay);
    qtest_add_func("came-xts7/gpu-frame695-captured-viewport-xy-render",
                   test_came_xts7_gpu_frame695_captured_viewport_xy_replay);
    qtest_add_func("came-xts7/gpu-frame695-captured-viewport-xy-offset-render",
                   test_came_xts7_gpu_frame695_viewport_offset);
    qtest_add_func("came-xts7/gpu-frame695-pa-viewport-setup-render",
                   test_came_xts7_gpu_frame695_pa_viewport_setup);
    qtest_add_func("came-xts7/gpu-frame695-linear-color-target-render",
                   test_came_xts7_gpu_frame695_linear_color_target);
    qtest_add_func("came-xts7/gpu-frame695-linear-color-depth-disabled-render",
                   test_came_xts7_gpu_frame695_linear_color_depth_disabled);
    qtest_add_func("came-xts7/gpu-frame695-captured-hdepth-linear-color",
                   test_came_xts7_gpu_frame695_captured_hdepth_linear_color);
    qtest_add_func("came-xts7/gpu-frame695-captured-pa-config",
                   test_came_xts7_gpu_frame695_captured_pa_config);
    qtest_add_func("came-xts7/gpu-frame695-captured-vs-input-count",
                   test_came_xts7_gpu_frame695_captured_input_count);
    qtest_add_func("came-xts7/gpu-frame695-captured-vs-temp-count",
                   test_came_xts7_gpu_frame695_captured_temp_count);
    qtest_add_func("came-xts7/gpu-frame695-captured-vertex-elements",
                   test_came_xts7_gpu_frame695_captured_vertex_elements);
    qtest_add_func("came-xts7/gpu-frame695-captured-scissor-render",
                   test_came_xts7_gpu_frame695_captured_scissor);
    qtest_add_func("came-xts7/gpu-3d-vs-uniform-fe",
                   test_came_xts7_gpu_3d_vs_uniform_fe);
    qtest_add_func("came-xts7/gpu-3d-fe-to-vs-state",
                   test_came_xts7_gpu_3d_fe_to_vs_state);
    qtest_add_func("came-xts7/gpu-captured-vertex-elements-state",
                   test_came_xts7_gpu_captured_vertex_elements_state);
    qtest_add_func("came-xts7/gpu-3d-vs-input-state",
                   test_came_xts7_gpu_3d_vs_input_state);
    qtest_add_func("came-xts7/gpu-captured-vs-input-count",
                   test_came_xts7_gpu_captured_vs_input_count);
    qtest_add_func("came-xts7/gpu-captured-vs-temp-count",
                   test_came_xts7_gpu_captured_vs_temp_count);
    qtest_add_func("came-xts7/gpu-3d-context-1a0-state",
                   test_came_xts7_gpu_3d_context_1a0_state);
    qtest_add_func("came-xts7/gpu-3d-context-1a8-state",
                   test_came_xts7_gpu_3d_context_1a8_state);
    qtest_add_func("came-xts7/gpu-3d-context-191-state",
                   test_came_xts7_gpu_3d_context_191_state);
    qtest_add_func("came-xts7/gpu-captured-state-381c",
                   test_came_xts7_gpu_captured_state_381c);
    qtest_add_func("came-xts7/gpu-3d-fe-mmu-bootstrap-reject",
                   test_came_xts7_gpu_3d_fe_mmu_bootstrap_reject);
    qtest_add_func("came-xts7/gpu-3d-fe-mmu-fetch",
                   test_came_xts7_gpu_3d_fe_mmu_fetch);
    qtest_add_func("came-xts7/gpu-3d-fe-link",
                   test_came_xts7_gpu_3d_fe_link);
    qtest_add_func("came-xts7/gpu-3d-fe-waitlink",
                   test_came_xts7_gpu_3d_fe_waitlink);
    qtest_add_func("came-xts7/gpu-3d-fe-waitlink-dma-resume",
                   test_came_xts7_gpu_3d_fe_waitlink_dma_resume);
    qtest_add_func("came-xts7/gpu-3d-fe-link-mmu",
                   test_came_xts7_gpu_3d_fe_link_mmu);
    qtest_add_func("came-xts7/gpu-3d-fe-link-reject",
                   test_came_xts7_gpu_3d_fe_link_reject);
    qtest_add_func("came-xts7/gpu-clock-reset",
                   test_came_xts7_gpu_clock_reset);
    qtest_add_func("came-xts7/gpu-migration",
                   test_came_xts7_gpu_migration);
    return g_test_run();
}
