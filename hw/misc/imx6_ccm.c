/*
 * IMX6 Clock Control Module
 *
 * Copyright (c) 2015 Jean-Christophe Dubois <jcd@tribudubois.net>
 *
 * This work is licensed under the terms of the GNU GPL, version 2 or later.
 * See the COPYING file in the top-level directory.
 *
 * To get the timer frequencies right, we need to emulate at least part of
 * the CCM.
 */

#include "qemu/osdep.h"
#include "hw/misc/imx6_ccm.h"
#include "hw/core/qdev-clock.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

static const char *imx6_ccm_reg_name(uint32_t reg)
{
    static char unknown[20];

    switch (reg) {
    case CCM_CCR:
        return "CCR";
    case CCM_CCDR:
        return "CCDR";
    case CCM_CSR:
        return "CSR";
    case CCM_CCSR:
        return "CCSR";
    case CCM_CACRR:
        return "CACRR";
    case CCM_CBCDR:
        return "CBCDR";
    case CCM_CBCMR:
        return "CBCMR";
    case CCM_CSCMR1:
        return "CSCMR1";
    case CCM_CSCMR2:
        return "CSCMR2";
    case CCM_CSCDR1:
        return "CSCDR1";
    case CCM_CS1CDR:
        return "CS1CDR";
    case CCM_CS2CDR:
        return "CS2CDR";
    case CCM_CDCDR:
        return "CDCDR";
    case CCM_CHSCCDR:
        return "CHSCCDR";
    case CCM_CSCDR2:
        return "CSCDR2";
    case CCM_CSCDR3:
        return "CSCDR3";
    case CCM_CDHIPR:
        return "CDHIPR";
    case CCM_CTOR:
        return "CTOR";
    case CCM_CLPCR:
        return "CLPCR";
    case CCM_CISR:
        return "CISR";
    case CCM_CIMR:
        return "CIMR";
    case CCM_CCOSR:
        return "CCOSR";
    case CCM_CGPR:
        return "CGPR";
    case CCM_CCGR0:
        return "CCGR0";
    case CCM_CCGR1:
        return "CCGR1";
    case CCM_CCGR2:
        return "CCGR2";
    case CCM_CCGR3:
        return "CCGR3";
    case CCM_CCGR4:
        return "CCGR4";
    case CCM_CCGR5:
        return "CCGR5";
    case CCM_CCGR6:
        return "CCGR6";
    case CCM_CMEOR:
        return "CMEOR";
    default:
        snprintf(unknown, sizeof(unknown), "%u ?", reg);
        return unknown;
    }
}

static const char *imx6_analog_reg_name(uint32_t reg)
{
    static char unknown[20];

    switch (reg) {
    case CCM_ANALOG_PLL_ARM:
        return "PLL_ARM";
    case CCM_ANALOG_PLL_ARM_SET:
        return "PLL_ARM_SET";
    case CCM_ANALOG_PLL_ARM_CLR:
        return "PLL_ARM_CLR";
    case CCM_ANALOG_PLL_ARM_TOG:
        return "PLL_ARM_TOG";
    case CCM_ANALOG_PLL_USB1:
        return "PLL_USB1";
    case CCM_ANALOG_PLL_USB1_SET:
        return "PLL_USB1_SET";
    case CCM_ANALOG_PLL_USB1_CLR:
        return "PLL_USB1_CLR";
    case CCM_ANALOG_PLL_USB1_TOG:
        return "PLL_USB1_TOG";
    case CCM_ANALOG_PLL_USB2:
        return "PLL_USB2";
    case CCM_ANALOG_PLL_USB2_SET:
        return "PLL_USB2_SET";
    case CCM_ANALOG_PLL_USB2_CLR:
        return "PLL_USB2_CLR";
    case CCM_ANALOG_PLL_USB2_TOG:
        return "PLL_USB2_TOG";
    case CCM_ANALOG_PLL_SYS:
        return "PLL_SYS";
    case CCM_ANALOG_PLL_SYS_SET:
        return "PLL_SYS_SET";
    case CCM_ANALOG_PLL_SYS_CLR:
        return "PLL_SYS_CLR";
    case CCM_ANALOG_PLL_SYS_TOG:
        return "PLL_SYS_TOG";
    case CCM_ANALOG_PLL_SYS_SS:
        return "PLL_SYS_SS";
    case CCM_ANALOG_PLL_SYS_NUM:
        return "PLL_SYS_NUM";
    case CCM_ANALOG_PLL_SYS_DENOM:
        return "PLL_SYS_DENOM";
    case CCM_ANALOG_PLL_AUDIO:
        return "PLL_AUDIO";
    case CCM_ANALOG_PLL_AUDIO_SET:
        return "PLL_AUDIO_SET";
    case CCM_ANALOG_PLL_AUDIO_CLR:
        return "PLL_AUDIO_CLR";
    case CCM_ANALOG_PLL_AUDIO_TOG:
        return "PLL_AUDIO_TOG";
    case CCM_ANALOG_PLL_AUDIO_NUM:
        return "PLL_AUDIO_NUM";
    case CCM_ANALOG_PLL_AUDIO_DENOM:
        return "PLL_AUDIO_DENOM";
    case CCM_ANALOG_PLL_VIDEO:
        return "PLL_VIDEO";
    case CCM_ANALOG_PLL_VIDEO_SET:
        return "PLL_VIDEO_SET";
    case CCM_ANALOG_PLL_VIDEO_CLR:
        return "PLL_VIDEO_CLR";
    case CCM_ANALOG_PLL_VIDEO_TOG:
        return "PLL_VIDEO_TOG";
    case CCM_ANALOG_PLL_VIDEO_NUM:
        return "PLL_VIDEO_NUM";
    case CCM_ANALOG_PLL_VIDEO_DENOM:
        return "PLL_VIDEO_DENOM";
    case CCM_ANALOG_PLL_MLB:
        return "PLL_MLB";
    case CCM_ANALOG_PLL_MLB_SET:
        return "PLL_MLB_SET";
    case CCM_ANALOG_PLL_MLB_CLR:
        return "PLL_MLB_CLR";
    case CCM_ANALOG_PLL_MLB_TOG:
        return "PLL_MLB_TOG";
    case CCM_ANALOG_PLL_ENET:
        return "PLL_ENET";
    case CCM_ANALOG_PLL_ENET_SET:
        return "PLL_ENET_SET";
    case CCM_ANALOG_PLL_ENET_CLR:
        return "PLL_ENET_CLR";
    case CCM_ANALOG_PLL_ENET_TOG:
        return "PLL_ENET_TOG";
    case CCM_ANALOG_PFD_480:
        return "PFD_480";
    case CCM_ANALOG_PFD_480_SET:
        return "PFD_480_SET";
    case CCM_ANALOG_PFD_480_CLR:
        return "PFD_480_CLR";
    case CCM_ANALOG_PFD_480_TOG:
        return "PFD_480_TOG";
    case CCM_ANALOG_PFD_528:
        return "PFD_528";
    case CCM_ANALOG_PFD_528_SET:
        return "PFD_528_SET";
    case CCM_ANALOG_PFD_528_CLR:
        return "PFD_528_CLR";
    case CCM_ANALOG_PFD_528_TOG:
        return "PFD_528_TOG";
    case CCM_ANALOG_MISC0:
        return "MISC0";
    case CCM_ANALOG_MISC0_SET:
        return "MISC0_SET";
    case CCM_ANALOG_MISC0_CLR:
        return "MISC0_CLR";
    case CCM_ANALOG_MISC0_TOG:
        return "MISC0_TOG";
    case CCM_ANALOG_MISC2:
        return "MISC2";
    case CCM_ANALOG_MISC2_SET:
        return "MISC2_SET";
    case CCM_ANALOG_MISC2_CLR:
        return "MISC2_CLR";
    case CCM_ANALOG_MISC2_TOG:
        return "MISC2_TOG";
    case PMU_REG_1P1:
        return "PMU_REG_1P1";
    case PMU_REG_3P0:
        return "PMU_REG_3P0";
    case PMU_REG_2P5:
        return "PMU_REG_2P5";
    case PMU_REG_CORE:
        return "PMU_REG_CORE";
    case PMU_MISC1:
        return "PMU_MISC1";
    case PMU_MISC1_SET:
        return "PMU_MISC1_SET";
    case PMU_MISC1_CLR:
        return "PMU_MISC1_CLR";
    case PMU_MISC1_TOG:
        return "PMU_MISC1_TOG";
    case USB_ANALOG_DIGPROG:
        return "USB_ANALOG_DIGPROG";
    default:
        snprintf(unknown, sizeof(unknown), "%u ?", reg);
        return unknown;
    }
}

#define CKIH_FREQ 24000000 /* 24MHz crystal input */
#define PLL_ENABLE      (1U << 13)
#define PLL3_POWER      (1U << 12)
#define PLL2_POWERDOWN  (1U << 12)
#define PLL_AUDIO_POWERDOWN (1U << 12)
#define PLL_BYPASS      (1U << 16)
#define PLL_BYPASS_SRC_SHIFT 14
#define SSI1_CLK_SEL_SHIFT 10
#define SSI1_CLK_PRED_SHIFT 6
#define SSI1_CLK_PODF_SHIFT 0
#define AXI_SEL_SHIFT 6
#define AXI_ALT_SEL_SHIFT 7
#define AXI_PODF_SHIFT 16
#define MMDC_CH0_AXI_PODF_SHIFT 19
#define GPU2D_CORE_SEL_SHIFT 8
#define GPU2D_CORE_PODF_SHIFT 29
#define GPU3D_CORE_SEL_SHIFT 4
#define GPU3D_CORE_PODF_SHIFT 26
#define PFD1_FRAC_SHIFT 8
#define PFD3_FRAC_SHIFT 24
#define PFD1_GATE (1U << 15)
#define PFD2_GATE      (1U << 23)
#define PFD3_GATE      (1U << 31)
#define PLL_AUDIO_NUM_MASK 0x3fffffff
#define PLL_AUDIO_DENOM_MASK 0x3fffffff
#define PLL_AUDIO_DIV_MSB (1U << 23)
#define PLL_AUDIO_DIV_LSB (1U << 15)
static int imx6_ccm_post_load(void *opaque, int version_id);

static void imx6_ccm_update_ssi1(IMX6CCMState *s, bool propagate);
static bool imx6_ccm_clock_gate_enabled(uint32_t ccgr, unsigned int shift);
static uint64_t imx6_ccm_get_gpu2d_core_clk(IMX6CCMState *s);
static uint64_t imx6_ccm_get_gpu3d_core_clk(IMX6CCMState *s);

static void imx6_ccm_update_gpu_core_clocks(IMX6CCMState *s, bool propagate)
{
    uint32_t ccgr1 = s->ccm[CCM_CCGR1];
    Clock *clocks[] = { s->gpu2d_core_clk, s->gpu3d_core_clk };
    unsigned int shifts[] = { 24, 26 };
    uint64_t freqs[] = {
        imx6_ccm_get_gpu2d_core_clk(s),
        imx6_ccm_get_gpu3d_core_clk(s),
    };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(clocks); i++) {
        uint64_t freq = imx6_ccm_clock_gate_enabled(ccgr1, shifts[i]) ?
                        freqs[i] : 0;
        uint64_t period = CLOCK_PERIOD_FROM_HZ(freq);

        clock_set(clocks[i], period);
        trace_imx6_ccm_gpu_core_clock(i, freq);
        if (propagate) {
            /* Force the restored gate level into connected clock inputs. */
            clock_propagate(clocks[i]);
        }
    }
}

static const VMStateDescription vmstate_imx6_ccm = {
    .name = TYPE_IMX6_CCM,
    .version_id = 4,
    .minimum_version_id = 1,
    .post_load = imx6_ccm_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32_ARRAY(ccm, IMX6CCMState, CCM_MAX),
        VMSTATE_UINT32_ARRAY(analog, IMX6CCMState, CCM_ANALOG_MAX),
        VMSTATE_CLOCK_V(ipu1_di0_clk, IMX6CCMState, 2),
        VMSTATE_CLOCK_V(ldb_di0_serial_clk, IMX6CCMState, 3),
        VMSTATE_CLOCK_V(gpu2d_core_clk, IMX6CCMState, 4),
        VMSTATE_CLOCK_V(gpu3d_core_clk, IMX6CCMState, 4),
        VMSTATE_END_OF_LIST()
    },
};

static uint64_t imx6_analog_get_pll2_clk(IMX6CCMState *dev)
{
    uint64_t freq = 24000000;

    if (EXTRACT(dev->analog[CCM_ANALOG_PLL_SYS], DIV_SELECT)) {
        freq *= 22;
    } else {
        freq *= 20;
    }

    trace_imx6_analog_get_pll2_clk(freq);

    return freq;
}

static uint64_t imx6_analog_get_pll3_clk(IMX6CCMState *dev)
{
    uint64_t freq = 480000000;

    trace_imx6_analog_get_pll3_clk(freq);

    return freq;
}

static uint64_t imx6_analog_get_pll3_sw_clk(IMX6CCMState *s)
{
    uint32_t pll3 = s->analog[CCM_ANALOG_PLL_USB1];

    if (!(pll3 & PLL_ENABLE)) {
        return 0;
    }
    if (pll3 & PLL_BYPASS) {
        return extract32(pll3, PLL_BYPASS_SRC_SHIFT, 2) == 0 ?
               CKIH_FREQ : 0;
    }
    if (!(pll3 & PLL3_POWER)) {
        return 0;
    }
    return imx6_analog_get_pll3_clk(s);
}

static uint64_t imx6_analog_get_pll3_pfd_clk(IMX6CCMState *s,
                                            unsigned int shift,
                                            uint32_t gate)
{
    uint32_t pfd480 = s->analog[CCM_ANALOG_PFD_480];
    uint32_t frac = extract32(pfd480, shift, 6);

    if ((pfd480 & gate) || frac < 12 || frac > 35) {
        return 0;
    }
    return imx6_analog_get_pll3_sw_clk(s) * 18 / frac;
}

static uint64_t imx6_analog_get_pll4_audio_ssi(IMX6CCMState *s)
{
    uint32_t pll4 = s->analog[CCM_ANALOG_PLL_AUDIO];
    uint32_t misc2 = s->analog[CCM_ANALOG_MISC2];
    uint32_t div_select = extract32(pll4, 0, 7);
    uint32_t post_div_select = extract32(pll4, 19, 2);
    uint32_t audio_div_select =
        ((misc2 & PLL_AUDIO_DIV_MSB) ? 2 : 0) |
        ((misc2 & PLL_AUDIO_DIV_LSB) ? 1 : 0);
    uint64_t post_div;
    uint64_t audio_div;
    uint64_t pll_freq;

    if (!(pll4 & PLL_ENABLE)) {
        return 0;
    }
    if (!(pll4 & PLL_BYPASS)) {
        int64_t numerator = sextract64(
            s->analog[CCM_ANALOG_PLL_AUDIO_NUM] & PLL_AUDIO_NUM_MASK,
            0, 30);
        uint64_t denominator = s->analog[CCM_ANALOG_PLL_AUDIO_DENOM] &
                               PLL_AUDIO_DENOM_MASK;

        if ((pll4 & PLL_AUDIO_POWERDOWN) || div_select < 27 ||
            div_select > 54 ||
            !denominator || (uint64_t)llabs(numerator) >= denominator) {
            return 0;
        }
        pll_freq = (CKIH_FREQ * (div_select * denominator + numerator)) /
                   denominator;
    } else {
        /* RM and Linux disagree on PLL4 POST_DIV around BYPASS. */
        return 0;
    }

    switch (post_div_select) {
    case 0:
        post_div = 4;
        break;
    case 1:
        post_div = 2;
        break;
    case 2:
        post_div = 1;
        break;
    default:
        return 0;
    }
    switch (audio_div_select) {
    case 0:
    case 2:
        audio_div = 1;
        break;
    case 1:
        audio_div = 2;
        break;
    default:
        audio_div = 4;
        break;
    }
    return pll_freq / post_div / audio_div;
}

static uint64_t imx6_ccm_get_ssi1_frequency(IMX6CCMState *s)
{
    uint32_t selector = extract32(s->ccm[CCM_CSCMR1], SSI1_CLK_SEL_SHIFT, 2);
    uint32_t cs1cdr = s->ccm[CCM_CS1CDR];
    uint32_t ccgr5 = s->ccm[CCM_CCGR5];
    uint64_t parent_freq;
    uint64_t pred = extract32(cs1cdr, SSI1_CLK_PRED_SHIFT, 3) + 1;
    uint64_t podf = extract32(cs1cdr, SSI1_CLK_PODF_SHIFT, 6) + 1;

    if (!imx6_ccm_clock_gate_enabled(ccgr5, 18)) {
        return 0;
    }

    switch (selector) {
    case 0:
        parent_freq = imx6_analog_get_pll3_pfd_clk(s, PFD2_FRAC_SHIFT,
                                                   PFD2_GATE);
        break;
    case 1:
        parent_freq = imx6_analog_get_pll3_pfd_clk(s, PFD3_FRAC_SHIFT,
                                                  PFD3_GATE);
        break;
    case 2:
        parent_freq = imx6_analog_get_pll4_audio_ssi(s);
        break;
    default:
        parent_freq = 0;
        break;
    }

    return parent_freq / pred / podf;
}

static void imx6_ccm_update_ssi1(IMX6CCMState *s, bool propagate)
{
    uint64_t freq = imx6_ccm_get_ssi1_frequency(s);
    uint64_t period = freq ? CLOCK_PERIOD_FROM_HZ(freq) : 0;

    if (propagate) {
        clock_update(s->ssi1_clk, period);
    } else {
        clock_set(s->ssi1_clk, period);
    }
    trace_imx6_ccm_ssi1_clock(freq);
}

static uint64_t imx6_analog_get_pll2_pfd0_clk(IMX6CCMState *dev)
{
    uint64_t freq = 0;
    uint32_t pfd528 = dev->analog[CCM_ANALOG_PFD_528];
    uint32_t frac = EXTRACT(pfd528, PFD0_FRAC);

    if (!(pfd528 & (1U << 7)) && frac >= 12 && frac <= 35) {
        freq = imx6_analog_get_pll2_clk(dev) * 18
               / frac;
    }

    trace_imx6_analog_get_pll2_pfd0_clk(freq);

    return freq;
}

static uint64_t imx6_analog_get_pll2_pfd2_clk(IMX6CCMState *dev)
{
    uint64_t freq = 0;
    uint32_t pfd528 = dev->analog[CCM_ANALOG_PFD_528];
    uint32_t frac = EXTRACT(pfd528, PFD2_FRAC);

    if (!(pfd528 & (1U << 23)) && frac >= 12 && frac <= 35) {
        freq = imx6_analog_get_pll2_clk(dev) * 18
               / frac;
    }

    trace_imx6_analog_get_pll2_pfd2_clk(freq);

    return freq;
}

/*
 * GPU source routes honor the PLL2 control state. Existing CCM consumers use
 * imx6_analog_get_pll2_clk() as a configured-rate approximation.
 */
static uint64_t imx6_analog_get_gpu_pll2_sw_clk(IMX6CCMState *s)
{
    uint32_t pll2 = s->analog[CCM_ANALOG_PLL_SYS];

    if (!(pll2 & PLL_ENABLE)) {
        return 0;
    }
    if (pll2 & PLL_BYPASS) {
        return extract32(pll2, PLL_BYPASS_SRC_SHIFT, 2) == 0 ?
               CKIH_FREQ : 0;
    }
    if (pll2 & PLL2_POWERDOWN) {
        return 0;
    }
    return imx6_analog_get_pll2_clk(s);
}

static uint64_t imx6_analog_get_gpu_pll2_pfd_clk(IMX6CCMState *s,
                                                unsigned int shift,
                                                uint32_t gate)
{
    uint32_t pfd528 = s->analog[CCM_ANALOG_PFD_528];
    uint32_t frac = extract32(pfd528, shift, 6);
    uint64_t parent = imx6_analog_get_gpu_pll2_sw_clk(s);

    if (!parent || (pfd528 & gate) || frac < 12 || frac > 35) {
        return 0;
    }
    return parent * 18 / frac;
}

static uint64_t imx6_analog_get_gpu_periph_clk(IMX6CCMState *s)
{
    switch (EXTRACT(s->ccm[CCM_CBCMR], PRE_PERIPH_CLK_SEL)) {
    case 0:
        return imx6_analog_get_gpu_pll2_sw_clk(s);
    case 1:
        return imx6_analog_get_gpu_pll2_pfd_clk(s, PFD2_FRAC_SHIFT,
                                                PFD2_GATE);
    case 2:
        return imx6_analog_get_gpu_pll2_pfd_clk(s, 0, 1U << 7);
    case 3:
        return imx6_analog_get_gpu_pll2_pfd_clk(s, PFD2_FRAC_SHIFT,
                                                PFD2_GATE) / 2;
    default:
        g_assert_not_reached();
    }
}

static uint64_t imx6_analog_get_periph_clk(IMX6CCMState *dev)
{
    uint64_t freq = 0;

    switch (EXTRACT(dev->ccm[CCM_CBCMR], PRE_PERIPH_CLK_SEL)) {
    case 0:
        freq = imx6_analog_get_pll2_clk(dev);
        break;
    case 1:
        freq = imx6_analog_get_pll2_pfd2_clk(dev);
        break;
    case 2:
        freq = imx6_analog_get_pll2_pfd0_clk(dev);
        break;
    case 3:
        freq = imx6_analog_get_pll2_pfd2_clk(dev) / 2;
        break;
    default:
        /* We should never get there */
        g_assert_not_reached();
    }

    trace_imx6_analog_get_periph_clk(freq);

    return freq;
}

static uint64_t imx6_analog_get_axi_clk(IMX6CCMState *s)
{
    uint64_t parent;

    if (extract32(s->ccm[CCM_CBCMR], AXI_SEL_SHIFT, 1)) {
        parent = extract32(s->ccm[CCM_CBCMR], AXI_ALT_SEL_SHIFT, 1) ?
                 imx6_analog_get_pll3_pfd_clk(s, PFD1_FRAC_SHIFT, PFD1_GATE) :
                 imx6_analog_get_gpu_pll2_pfd_clk(s, PFD2_FRAC_SHIFT,
                                                  PFD2_GATE);
    } else {
        parent = imx6_analog_get_gpu_periph_clk(s);
    }

    return parent / (1 + extract32(s->ccm[CCM_CBCDR], AXI_PODF_SHIFT, 3));
}

static uint64_t imx6_analog_get_mmdc_ch0_axi_clk(IMX6CCMState *s)
{
    uint64_t parent = imx6_analog_get_gpu_periph_clk(s);

    return parent / (1 + extract32(s->ccm[CCM_CBCDR],
                                   MMDC_CH0_AXI_PODF_SHIFT, 3));
}

static uint64_t imx6_ccm_get_gpu2d_core_clk(IMX6CCMState *s)
{
    uint32_t selector = extract32(s->ccm[CCM_CBCMR],
                                  GPU2D_CORE_SEL_SHIFT, 2);
    uint32_t divider = extract32(s->ccm[CCM_CBCMR],
                                 GPU2D_CORE_PODF_SHIFT, 3) + 1;
    uint64_t parent;

    switch (selector) {
    case 0:
        parent = imx6_analog_get_axi_clk(s);
        break;
    case 1:
        parent = imx6_analog_get_pll3_sw_clk(s);
        break;
    case 2:
        parent = imx6_analog_get_gpu_pll2_pfd_clk(s, 0, 1U << 7);
        break;
    case 3:
        parent = imx6_analog_get_pll3_pfd_clk(s, PFD2_FRAC_SHIFT, PFD2_GATE);
        break;
    default:
        g_assert_not_reached();
    }

    return parent / divider;
}

static uint64_t imx6_ccm_get_gpu3d_core_clk(IMX6CCMState *s)
{
    uint32_t selector = extract32(s->ccm[CCM_CBCMR],
                                  GPU3D_CORE_SEL_SHIFT, 2);
    uint32_t divider = extract32(s->ccm[CCM_CBCMR],
                                 GPU3D_CORE_PODF_SHIFT, 3) + 1;
    uint64_t parent;

    switch (selector) {
    case 0:
        parent = imx6_analog_get_mmdc_ch0_axi_clk(s);
        break;
    case 1:
        parent = imx6_analog_get_pll3_sw_clk(s);
        break;
    case 2:
        parent = imx6_analog_get_gpu_pll2_pfd_clk(s, PFD1_FRAC_SHIFT,
                                                  PFD1_GATE);
        break;
    case 3:
        parent = imx6_analog_get_gpu_pll2_pfd_clk(s, PFD2_FRAC_SHIFT,
                                                  PFD2_GATE);
        break;
    default:
        g_assert_not_reached();
    }

    return parent / divider;
}

static uint64_t imx6_ccm_get_ahb_clk(IMX6CCMState *dev)
{
    uint64_t freq = 0;

    freq = imx6_analog_get_periph_clk(dev)
           / (1 + EXTRACT(dev->ccm[CCM_CBCDR], AHB_PODF));

    trace_imx6_ccm_get_ahb_clk(freq);

    return freq;
}

static uint64_t imx6_ccm_get_ipg_clk(IMX6CCMState *dev)
{
    uint64_t freq = 0;

    freq = imx6_ccm_get_ahb_clk(dev)
           / (1 + EXTRACT(dev->ccm[CCM_CBCDR], IPG_PODF));

    trace_imx6_ccm_get_ipg_clk(freq);

    return freq;
}

static uint64_t imx6_ccm_get_per_clk(IMX6CCMState *dev)
{
    uint64_t freq = 0;

    freq = imx6_ccm_get_ipg_clk(dev)
           / (1 + EXTRACT(dev->ccm[CCM_CSCMR1], PERCLK_PODF));

    trace_imx6_ccm_get_per_clk(freq);

    return freq;
}

static uint64_t imx6_ccm_get_can_clk(IMX6CCMState *dev)
{
    uint64_t freq = 0;

    freq = imx6_analog_get_pll3_clk(dev) / 8;
    freq /= (1 + EXTRACT(dev->ccm[CCM_CSCMR2], CAN_CLK_PODF));

    trace_imx6_ccm_get_can_clk(freq);

    return freq;
}

static void imx6_ccm_log_unimplemented_clock(IMX6CCMState *s,
                                              unsigned int ldb_sel,
                                              unsigned int ipu_sel)
{
    unsigned int route = (ldb_sel << 3) | ipu_sel;
    uint64_t route_bit = 1ULL << route;

    if (s->unimplemented_clock_routes & route_bit) {
        return;
    }
    s->unimplemented_clock_routes |= route_bit;

    qemu_log_mask(LOG_UNIMP,
                  "%s: unsupported IPU1 DI0 clock route LDB=%u IPU=%u\n",
                  TYPE_IMX6_CCM, ldb_sel, ipu_sel);
}

static bool imx6_ccm_clock_gate_enabled(uint32_t ccgr, unsigned int shift)
{
    unsigned int mode = extract32(ccgr, shift, 2);

    /* QEMU runs this path in normal mode; CCGR mode 2 is reserved. */
    return mode == 1 || mode == 3;
}

static void imx6_ccm_update_ipu1_di0(IMX6CCMState *s,
                                     bool log_unimplemented,
                                     bool propagate)
{
    uint32_t cscmr2 = s->ccm[CCM_CSCMR2];
    uint32_t cs2cdr = s->ccm[CCM_CS2CDR];
    uint32_t chsccdr = s->ccm[CCM_CHSCCDR];
    uint32_t ccgr3 = s->ccm[CCM_CCGR3];
    uint32_t pfd528 = s->analog[CCM_ANALOG_PFD_528];
    unsigned int ldb_sel = extract32(cs2cdr, 9, 3);
    unsigned int ipu_sel = extract32(chsccdr, 0, 3);
    uint64_t ldb_parent_freq = 0;
    uint64_t ldb_freq;
    uint64_t ipu_freq = 0;
    unsigned int frac;
    bool ldb_source_supported = false;
    bool ldb_gate = imx6_ccm_clock_gate_enabled(ccgr3, 12);
    bool ipu_gate = imx6_ccm_clock_gate_enabled(ccgr3, 2);

    switch (ldb_sel) {
    case 1:
        ldb_source_supported = true;
        frac = EXTRACT(pfd528, PFD0_FRAC);
        if (!(pfd528 & (1U << 7)) && frac >= 12 && frac <= 35) {
            ldb_parent_freq = imx6_analog_get_pll2_pfd0_clk(s);
        }
        break;
    case 2:
        ldb_source_supported = true;
        frac = EXTRACT(pfd528, PFD2_FRAC);
        if (!(pfd528 & (1U << 23)) && frac >= 12 && frac <= 35) {
            ldb_parent_freq = imx6_analog_get_pll2_pfd2_clk(s);
        }
        break;
    case 4:
        ldb_source_supported = true;
        ldb_parent_freq = imx6_analog_get_pll3_clk(s);
        break;
    default:
        break;
    }

    /* The LDB gate is only on the serial branch, not the IPU divider. */
    ldb_freq = ldb_gate ? ldb_parent_freq : 0;

    if (ipu_gate) {
        if (ipu_sel != 3) {
            if (log_unimplemented) {
                imx6_ccm_log_unimplemented_clock(s, ldb_sel, ipu_sel);
            }
        } else if (!ldb_source_supported) {
            if (log_unimplemented) {
                imx6_ccm_log_unimplemented_clock(s, ldb_sel, ipu_sel);
            }
        } else {
            ipu_freq = (ldb_parent_freq *
                        (extract32(cscmr2, 10, 1) ? 1 : 2)) / 7;
        }
    }

    if (propagate) {
        clock_update(s->ldb_di0_serial_clk,
                     CLOCK_PERIOD_FROM_HZ(ldb_freq));
        clock_update(s->ipu1_di0_clk, CLOCK_PERIOD_FROM_HZ(ipu_freq));
    } else {
        /* Clock consumers may be in an unknown state during migration. */
        clock_set(s->ldb_di0_serial_clk,
                  CLOCK_PERIOD_FROM_HZ(ldb_freq));
        clock_set(s->ipu1_di0_clk, CLOCK_PERIOD_FROM_HZ(ipu_freq));
    }
    trace_imx6_ccm_ldb_di0_serial_clock(ldb_freq);
    trace_imx6_ccm_ipu1_di0_clock(ipu_freq);
}

static void imx6_ccm_update_pwm_highfreq(IMX6CCMState *s, bool propagate)
{
    unsigned int i;
    uint64_t freq = imx6_ccm_get_per_clk(s);

    for (i = 0; i < ARRAY_SIZE(s->pwm_highfreq_clk); i++) {
        unsigned int shift = 16 + 2 * i;
        uint64_t gated_freq = imx6_ccm_clock_gate_enabled(
            s->ccm[CCM_CCGR4], shift) ? freq : 0;

        uint64_t period = gated_freq ? CLOCK_PERIOD_FROM_HZ(gated_freq) : 0;

        if (propagate) {
            clock_update(s->pwm_highfreq_clk[i], period);
        } else {
            /*
             * PWM input clocks are migrated separately; do not propagate
             * clock changes from a device post_load callback.
             */
            clock_set(s->pwm_highfreq_clk[i], period);
        }
        trace_imx6_ccm_pwm_highfreq_clock(i + 1, gated_freq);
    }
}

static int imx6_ccm_post_load(void *opaque, int version_id)
{
    IMX6CCMState *s = opaque;

    (void)version_id;
    imx6_ccm_update_ipu1_di0(s, false, false);
    imx6_ccm_update_pwm_highfreq(s, false);
    imx6_ccm_update_ssi1(s, true);
    /* GPU consumers need the migrated CCGR1 gate level propagated. */
    imx6_ccm_update_gpu_core_clocks(s, true);
    return 0;
}

static uint32_t imx6_ccm_get_clock_frequency(IMXCCMState *dev, IMXClk clock)
{
    uint32_t freq = 0;
    IMX6CCMState *s = IMX6_CCM(dev);

    switch (clock) {
    case CLK_NONE:
        break;
    case CLK_IPG:
        freq = imx6_ccm_get_ipg_clk(s);
        break;
    case CLK_IPG_HIGH:
        freq = imx6_ccm_get_per_clk(s);
        break;
    case CLK_CAN:
        freq = imx6_ccm_get_can_clk(s);
        break;
    case CLK_32k:
        freq = CKIL_FREQ;
        break;
    case CLK_HIGH:
        freq = 24000000;
        break;
    case CLK_HIGH_DIV:
        freq = 24000000 / 8;
        break;
    default:
        qemu_log_mask(LOG_GUEST_ERROR, "[%s]%s: unsupported clock %d\n",
                      TYPE_IMX6_CCM, __func__, clock);
        break;
    }

    trace_imx6_ccm_get_clock_frequency(clock, freq);

    return freq;
}

static void imx6_ccm_reset(DeviceState *dev)
{
    IMX6CCMState *s = IMX6_CCM(dev);

    trace_imx6_ccm_reset();
    s->unimplemented_clock_routes = 0;

    s->ccm[CCM_CCR] = 0x040116FF;
    s->ccm[CCM_CCDR] = 0x00000000;
    s->ccm[CCM_CSR] = 0x00000010;
    s->ccm[CCM_CCSR] = 0x00000100;
    s->ccm[CCM_CACRR] = 0x00000000;
    s->ccm[CCM_CBCDR] = 0x00018D40;
    s->ccm[CCM_CBCMR] = 0x00022324;
    s->ccm[CCM_CSCMR1] = 0x00F00000;
    s->ccm[CCM_CSCMR2] = 0x02B92F06;
    s->ccm[CCM_CSCDR1] = 0x00490B00;
    s->ccm[CCM_CS1CDR] = 0x0EC102C1;
    s->ccm[CCM_CS2CDR] = 0x000736C1;
    s->ccm[CCM_CDCDR] = 0x33F71F92;
    s->ccm[CCM_CHSCCDR] = 0x0002A150;
    s->ccm[CCM_CSCDR2] = 0x0002A150;
    s->ccm[CCM_CSCDR3] = 0x00014841;
    s->ccm[CCM_CDHIPR] = 0x00000000;
    s->ccm[CCM_CTOR] = 0x00000000;
    s->ccm[CCM_CLPCR] = 0x00000079;
    s->ccm[CCM_CISR] = 0x00000000;
    s->ccm[CCM_CIMR] = 0xFFFFFFFF;
    s->ccm[CCM_CCOSR] = 0x000A0001;
    s->ccm[CCM_CGPR] = 0x0000FE62;
    s->ccm[CCM_CCGR0] = 0xFFFFFFFF;
    s->ccm[CCM_CCGR1] = 0xFFFFFFFF;
    s->ccm[CCM_CCGR2] = 0xFC3FFFFF;
    s->ccm[CCM_CCGR3] = 0xFFFFFFFF;
    s->ccm[CCM_CCGR4] = 0xFFFFFFFF;
    s->ccm[CCM_CCGR5] = 0xFFFFFFFF;
    s->ccm[CCM_CCGR6] = 0xFFFFFFFF;
    s->ccm[CCM_CMEOR] = 0xFFFFFFFF;

    s->analog[CCM_ANALOG_PLL_ARM] = 0x00013042;
    s->analog[CCM_ANALOG_PLL_USB1] = 0x00012000;
    s->analog[CCM_ANALOG_PLL_USB2] = 0x00012000;
    s->analog[CCM_ANALOG_PLL_SYS] = 0x00013001;
    s->analog[CCM_ANALOG_PLL_SYS_SS] = 0x00000000;
    s->analog[CCM_ANALOG_PLL_SYS_NUM] = 0x00000000;
    s->analog[CCM_ANALOG_PLL_SYS_DENOM] = 0x00000012;
    s->analog[CCM_ANALOG_PLL_AUDIO] = 0x00011006;
    s->analog[CCM_ANALOG_PLL_AUDIO_NUM] = 0x05F5E100;
    s->analog[CCM_ANALOG_PLL_AUDIO_DENOM] = 0x2964619C;
    s->analog[CCM_ANALOG_PLL_VIDEO] = 0x0001100C;
    s->analog[CCM_ANALOG_PLL_VIDEO_NUM] = 0x05F5E100;
    s->analog[CCM_ANALOG_PLL_VIDEO_DENOM] = 0x10A24447;
    s->analog[CCM_ANALOG_PLL_MLB] = 0x00010000;
    s->analog[CCM_ANALOG_PLL_ENET] = 0x00011001;
    s->analog[CCM_ANALOG_PFD_480] = 0x1311100C;
    s->analog[CCM_ANALOG_PFD_528] = 0x1018101B;

    s->analog[PMU_REG_1P1] = 0x00001073;
    s->analog[PMU_REG_3P0] = 0x00000F74;
    s->analog[PMU_REG_2P5] = 0x00005071;
    s->analog[PMU_REG_CORE] = 0x00402010;
    s->analog[PMU_MISC0] = 0x04000080;
    s->analog[PMU_MISC1] = 0x00000000;
    s->analog[PMU_MISC2] = 0x00272727;

    s->analog[USB_ANALOG_USB1_VBUS_DETECT] = 0x00000004;
    s->analog[USB_ANALOG_USB1_CHRG_DETECT] = 0x00000000;
    s->analog[USB_ANALOG_USB1_VBUS_DETECT_STAT] = 0x00000000;
    s->analog[USB_ANALOG_USB1_CHRG_DETECT_STAT] = 0x00000000;
    s->analog[USB_ANALOG_USB1_MISC] = 0x00000002;
    s->analog[USB_ANALOG_USB2_VBUS_DETECT] = 0x00000004;
    s->analog[USB_ANALOG_USB2_CHRG_DETECT] = 0x00000000;
    s->analog[USB_ANALOG_USB2_MISC] = 0x00000002;
    s->analog[USB_ANALOG_DIGPROG] = 0x00630000;

    /* all PLLs need to be locked */
    s->analog[CCM_ANALOG_PLL_ARM]   |= CCM_ANALOG_PLL_LOCK;
    s->analog[CCM_ANALOG_PLL_USB1]  |= CCM_ANALOG_PLL_LOCK;
    s->analog[CCM_ANALOG_PLL_USB2]  |= CCM_ANALOG_PLL_LOCK;
    s->analog[CCM_ANALOG_PLL_SYS]   |= CCM_ANALOG_PLL_LOCK;
    s->analog[CCM_ANALOG_PLL_AUDIO] |= CCM_ANALOG_PLL_LOCK;
    s->analog[CCM_ANALOG_PLL_VIDEO] |= CCM_ANALOG_PLL_LOCK;
    s->analog[CCM_ANALOG_PLL_MLB]   |= CCM_ANALOG_PLL_LOCK;
    s->analog[CCM_ANALOG_PLL_ENET]  |= CCM_ANALOG_PLL_LOCK;

    imx6_ccm_update_ipu1_di0(s, false, true);
    imx6_ccm_update_pwm_highfreq(s, true);
    imx6_ccm_update_ssi1(s, true);
    imx6_ccm_update_gpu_core_clocks(s, true);
}

static uint64_t imx6_ccm_read(void *opaque, hwaddr offset, unsigned size)
{
    uint32_t value = 0;
    uint32_t index = offset >> 2;
    IMX6CCMState *s = opaque;

    value = s->ccm[index];

    trace_imx6_ccm_read(imx6_ccm_reg_name(index), value);

    return (uint64_t)value;
}

static void imx6_ccm_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    uint32_t index = offset >> 2;
    IMX6CCMState *s = opaque;

    trace_imx6_ccm_write(imx6_ccm_reg_name(index), (uint32_t)value);

    /*
     * We will do a better implementation later. In particular some bits
     * cannot be written to.
     */
    s->ccm[index] = (uint32_t)value;

    switch (index) {
    case CCM_CSCMR2:
    case CCM_CS2CDR:
    case CCM_CHSCCDR:
    case CCM_CCGR3:
        imx6_ccm_update_ipu1_di0(s, true, true);
        break;
    case CCM_CCGR1:
        imx6_ccm_update_gpu_core_clocks(s, true);
        break;
    case CCM_CBCMR:
    case CCM_CBCDR:
    case CCM_CSCMR1:
    case CCM_CCGR4:
        imx6_ccm_update_pwm_highfreq(s, true);
        if (index == CCM_CBCMR || index == CCM_CBCDR) {
            imx6_ccm_update_gpu_core_clocks(s, true);
        }
        break;
    default:
        break;
    }
    if (index == CCM_CSCMR1 || index == CCM_CS1CDR ||
        index == CCM_CCGR5) {
        imx6_ccm_update_ssi1(s, true);
    }
}

static uint64_t imx6_analog_read(void *opaque, hwaddr offset, unsigned size)
{
    uint32_t value;
    uint32_t index = offset >> 2;
    IMX6CCMState *s = opaque;

    switch (index) {
    case CCM_ANALOG_PLL_ARM_SET:
    case CCM_ANALOG_PLL_USB1_SET:
    case CCM_ANALOG_PLL_USB2_SET:
    case CCM_ANALOG_PLL_SYS_SET:
    case CCM_ANALOG_PLL_AUDIO_SET:
    case CCM_ANALOG_PLL_VIDEO_SET:
    case CCM_ANALOG_PLL_MLB_SET:
    case CCM_ANALOG_PLL_ENET_SET:
    case CCM_ANALOG_PFD_480_SET:
    case CCM_ANALOG_PFD_528_SET:
    case CCM_ANALOG_MISC0_SET:
    case PMU_MISC1_SET:
    case CCM_ANALOG_MISC2_SET:
    case USB_ANALOG_USB1_VBUS_DETECT_SET:
    case USB_ANALOG_USB1_CHRG_DETECT_SET:
    case USB_ANALOG_USB1_MISC_SET:
    case USB_ANALOG_USB2_VBUS_DETECT_SET:
    case USB_ANALOG_USB2_CHRG_DETECT_SET:
    case USB_ANALOG_USB2_MISC_SET:
        /*
         * All REG_NAME_SET register access are in fact targeting the
         * the REG_NAME register.
         */
        value = s->analog[index - 1];
        break;
    case CCM_ANALOG_PLL_ARM_CLR:
    case CCM_ANALOG_PLL_USB1_CLR:
    case CCM_ANALOG_PLL_USB2_CLR:
    case CCM_ANALOG_PLL_SYS_CLR:
    case CCM_ANALOG_PLL_AUDIO_CLR:
    case CCM_ANALOG_PLL_VIDEO_CLR:
    case CCM_ANALOG_PLL_MLB_CLR:
    case CCM_ANALOG_PLL_ENET_CLR:
    case CCM_ANALOG_PFD_480_CLR:
    case CCM_ANALOG_PFD_528_CLR:
    case CCM_ANALOG_MISC0_CLR:
    case PMU_MISC1_CLR:
    case CCM_ANALOG_MISC2_CLR:
    case USB_ANALOG_USB1_VBUS_DETECT_CLR:
    case USB_ANALOG_USB1_CHRG_DETECT_CLR:
    case USB_ANALOG_USB1_MISC_CLR:
    case USB_ANALOG_USB2_VBUS_DETECT_CLR:
    case USB_ANALOG_USB2_CHRG_DETECT_CLR:
    case USB_ANALOG_USB2_MISC_CLR:
        /*
         * All REG_NAME_CLR register access are in fact targeting the
         * the REG_NAME register.
         */
        value = s->analog[index - 2];
        break;
    case CCM_ANALOG_PLL_ARM_TOG:
    case CCM_ANALOG_PLL_USB1_TOG:
    case CCM_ANALOG_PLL_USB2_TOG:
    case CCM_ANALOG_PLL_SYS_TOG:
    case CCM_ANALOG_PLL_AUDIO_TOG:
    case CCM_ANALOG_PLL_VIDEO_TOG:
    case CCM_ANALOG_PLL_MLB_TOG:
    case CCM_ANALOG_PLL_ENET_TOG:
    case CCM_ANALOG_PFD_480_TOG:
    case CCM_ANALOG_PFD_528_TOG:
    case CCM_ANALOG_MISC0_TOG:
    case PMU_MISC1_TOG:
    case CCM_ANALOG_MISC2_TOG:
    case USB_ANALOG_USB1_VBUS_DETECT_TOG:
    case USB_ANALOG_USB1_CHRG_DETECT_TOG:
    case USB_ANALOG_USB1_MISC_TOG:
    case USB_ANALOG_USB2_VBUS_DETECT_TOG:
    case USB_ANALOG_USB2_CHRG_DETECT_TOG:
    case USB_ANALOG_USB2_MISC_TOG:
        /*
         * All REG_NAME_TOG register access are in fact targeting the
         * the REG_NAME register.
         */
        value = s->analog[index - 3];
        break;
    default:
        value = s->analog[index];
        break;
    }

    trace_imx6_analog_read(imx6_analog_reg_name(index), value);

    return (uint64_t)value;
}

static void imx6_analog_write(void *opaque, hwaddr offset, uint64_t value,
                              unsigned size)
{
    uint32_t index = offset >> 2;
    IMX6CCMState *s = opaque;

    trace_imx6_analog_write(imx6_analog_reg_name(index), (uint32_t)value);

    switch (index) {
    case CCM_ANALOG_PLL_ARM_SET:
    case CCM_ANALOG_PLL_USB1_SET:
    case CCM_ANALOG_PLL_USB2_SET:
    case CCM_ANALOG_PLL_SYS_SET:
    case CCM_ANALOG_PLL_AUDIO_SET:
    case CCM_ANALOG_PLL_VIDEO_SET:
    case CCM_ANALOG_PLL_MLB_SET:
    case CCM_ANALOG_PLL_ENET_SET:
    case CCM_ANALOG_PFD_480_SET:
    case CCM_ANALOG_PFD_528_SET:
    case CCM_ANALOG_MISC0_SET:
    case PMU_MISC1_SET:
    case CCM_ANALOG_MISC2_SET:
    case USB_ANALOG_USB1_VBUS_DETECT_SET:
    case USB_ANALOG_USB1_CHRG_DETECT_SET:
    case USB_ANALOG_USB1_MISC_SET:
    case USB_ANALOG_USB2_VBUS_DETECT_SET:
    case USB_ANALOG_USB2_CHRG_DETECT_SET:
    case USB_ANALOG_USB2_MISC_SET:
        /*
         * All REG_NAME_SET register access are in fact targeting the
         * the REG_NAME register. So we change the value of the
         * REG_NAME register, setting bits passed in the value.
         */
        s->analog[index - 1] |= value;
        break;
    case CCM_ANALOG_PLL_ARM_CLR:
    case CCM_ANALOG_PLL_USB1_CLR:
    case CCM_ANALOG_PLL_USB2_CLR:
    case CCM_ANALOG_PLL_SYS_CLR:
    case CCM_ANALOG_PLL_AUDIO_CLR:
    case CCM_ANALOG_PLL_VIDEO_CLR:
    case CCM_ANALOG_PLL_MLB_CLR:
    case CCM_ANALOG_PLL_ENET_CLR:
    case CCM_ANALOG_PFD_480_CLR:
    case CCM_ANALOG_PFD_528_CLR:
    case CCM_ANALOG_MISC0_CLR:
    case PMU_MISC1_CLR:
    case CCM_ANALOG_MISC2_CLR:
    case USB_ANALOG_USB1_VBUS_DETECT_CLR:
    case USB_ANALOG_USB1_CHRG_DETECT_CLR:
    case USB_ANALOG_USB1_MISC_CLR:
    case USB_ANALOG_USB2_VBUS_DETECT_CLR:
    case USB_ANALOG_USB2_CHRG_DETECT_CLR:
    case USB_ANALOG_USB2_MISC_CLR:
        /*
         * All REG_NAME_CLR register access are in fact targeting the
         * the REG_NAME register. So we change the value of the
         * REG_NAME register, unsetting bits passed in the value.
         */
        s->analog[index - 2] &= ~value;
        break;
    case CCM_ANALOG_PLL_ARM_TOG:
    case CCM_ANALOG_PLL_USB1_TOG:
    case CCM_ANALOG_PLL_USB2_TOG:
    case CCM_ANALOG_PLL_SYS_TOG:
    case CCM_ANALOG_PLL_AUDIO_TOG:
    case CCM_ANALOG_PLL_VIDEO_TOG:
    case CCM_ANALOG_PLL_MLB_TOG:
    case CCM_ANALOG_PLL_ENET_TOG:
    case CCM_ANALOG_PFD_480_TOG:
    case CCM_ANALOG_PFD_528_TOG:
    case CCM_ANALOG_MISC0_TOG:
    case PMU_MISC1_TOG:
    case CCM_ANALOG_MISC2_TOG:
    case USB_ANALOG_USB1_VBUS_DETECT_TOG:
    case USB_ANALOG_USB1_CHRG_DETECT_TOG:
    case USB_ANALOG_USB1_MISC_TOG:
    case USB_ANALOG_USB2_VBUS_DETECT_TOG:
    case USB_ANALOG_USB2_CHRG_DETECT_TOG:
    case USB_ANALOG_USB2_MISC_TOG:
        /*
         * All REG_NAME_TOG register access are in fact targeting the
         * the REG_NAME register. So we change the value of the
         * REG_NAME register, toggling bits passed in the value.
         */
        s->analog[index - 3] ^= value;
        break;
    default:
        /*
         * We will do a better implementation later. In particular some bits
         * cannot be written to.
         */
        s->analog[index] = value;
        break;
    }

    if ((index >= CCM_ANALOG_PLL_SYS &&
         index <= CCM_ANALOG_PLL_SYS_TOG) ||
        (index >= CCM_ANALOG_PFD_528 &&
         index <= CCM_ANALOG_PFD_528_TOG)) {
        imx6_ccm_update_ipu1_di0(s, true, true);
        imx6_ccm_update_pwm_highfreq(s, true);
    }

    if ((index >= CCM_ANALOG_PLL_SYS &&
         index <= CCM_ANALOG_PLL_SYS_TOG) ||
        (index >= CCM_ANALOG_PFD_528 &&
         index <= CCM_ANALOG_PFD_528_TOG) ||
        (index >= CCM_ANALOG_PLL_USB1 &&
         index <= CCM_ANALOG_PLL_USB1_TOG) ||
        (index >= CCM_ANALOG_PFD_480 &&
         index <= CCM_ANALOG_PFD_480_TOG)) {
        imx6_ccm_update_gpu_core_clocks(s, true);
    }

    if ((index >= CCM_ANALOG_PLL_USB1 &&
         index <= CCM_ANALOG_PLL_USB1_TOG) ||
        (index >= CCM_ANALOG_PLL_AUDIO &&
         index <= CCM_ANALOG_PLL_AUDIO_TOG) ||
        index == CCM_ANALOG_PLL_AUDIO_NUM ||
        index == CCM_ANALOG_PLL_AUDIO_DENOM ||
        (index >= CCM_ANALOG_PFD_480 &&
         index <= CCM_ANALOG_PFD_480_TOG) ||
        (index >= CCM_ANALOG_MISC2 &&
         index <= CCM_ANALOG_MISC2_TOG)) {
        imx6_ccm_update_ssi1(s, true);
    }
}

static const struct MemoryRegionOps imx6_ccm_ops = {
    .read = imx6_ccm_read,
    .write = imx6_ccm_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        /*
         * Our device would not work correctly if the guest was doing
         * unaligned access. This might not be a limitation on the real
         * device but in practice there is no reason for a guest to access
         * this device unaligned.
         */
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
};

static const struct MemoryRegionOps imx6_analog_ops = {
    .read = imx6_analog_read,
    .write = imx6_analog_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        /*
         * Our device would not work correctly if the guest was doing
         * unaligned access. This might not be a limitation on the real
         * device but in practice there is no reason for a guest to access
         * this device unaligned.
         */
        .min_access_size = 4,
        .max_access_size = 4,
        .unaligned = false,
    },
};

static void imx6_ccm_init(Object *obj)
{
    DeviceState *dev = DEVICE(obj);
    SysBusDevice *sd = SYS_BUS_DEVICE(obj);
    IMX6CCMState *s = IMX6_CCM(obj);

    /* initialize a container for the all memory range */
    memory_region_init(&s->container, OBJECT(dev), TYPE_IMX6_CCM, 0x5000);

    /* We initialize an IO memory region for the CCM part */
    memory_region_init_io(&s->ioccm, OBJECT(dev), &imx6_ccm_ops, s,
                          TYPE_IMX6_CCM ".ccm", CCM_MAX * sizeof(uint32_t));

    /* Add the CCM as a subregion at offset 0 */
    memory_region_add_subregion(&s->container, 0, &s->ioccm);

    /* We initialize an IO memory region for the ANALOG part */
    memory_region_init_io(&s->ioanalog, OBJECT(dev), &imx6_analog_ops, s,
                          TYPE_IMX6_CCM ".analog",
                          CCM_ANALOG_MAX * sizeof(uint32_t));

    /* Add the ANALOG as a subregion at offset 0x4000 */
    memory_region_add_subregion(&s->container, 0x4000, &s->ioanalog);

    s->ldb_di0_serial_clk = qdev_init_clock_out(dev, "ldb-di0-serial");
    s->ipu1_di0_clk = qdev_init_clock_out(dev, "ipu1-di0");
    s->ssi1_clk = qdev_init_clock_out(dev, "ssi1");
    s->gpu2d_core_clk = qdev_init_clock_out(dev, "gpu2d-core");
    s->gpu3d_core_clk = qdev_init_clock_out(dev, "gpu3d-core");
    s->pwm_highfreq_clk[0] = qdev_init_clock_out(dev,
                                                  "pwm1-ipg-highfreq");
    s->pwm_highfreq_clk[1] = qdev_init_clock_out(dev,
                                                  "pwm2-ipg-highfreq");
    s->pwm_highfreq_clk[2] = qdev_init_clock_out(dev,
                                                  "pwm3-ipg-highfreq");
    s->pwm_highfreq_clk[3] = qdev_init_clock_out(dev,
                                                  "pwm4-ipg-highfreq");

    sysbus_init_mmio(sd, &s->container);
}

static void imx6_ccm_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    IMXCCMClass *ccm = IMX_CCM_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_ccm_reset);
    dc->vmsd = &vmstate_imx6_ccm;
    dc->desc = "i.MX6 Clock Control Module";

    ccm->get_clock_frequency = imx6_ccm_get_clock_frequency;
}

static const TypeInfo imx6_ccm_info = {
    .name          = TYPE_IMX6_CCM,
    .parent        = TYPE_IMX_CCM,
    .instance_size = sizeof(IMX6CCMState),
    .instance_init = imx6_ccm_init,
    .class_init    = imx6_ccm_class_init,
};

static void imx6_ccm_register_types(void)
{
    type_register_static(&imx6_ccm_info);
}

type_init(imx6_ccm_register_types)
