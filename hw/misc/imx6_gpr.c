/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "hw/misc/imx6_gpr.h"
#include "hw/arm/fsl-imx6.h"
#include "hw/core/register.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "trace.h"

#define IMX6_GPR0              0x000
#define IMX6_GPR1              0x004
#define IMX6_GPR2              0x008
#define IMX6_GPR3              0x00c
#define IMX6_GPR0_RW_MASK      0xffffc7ff
#define IMX6_GPR1_RW_MASK      0x977dffff
#define IMX6_GPR1_RO_MASK      0x48000000
#define IMX6_GPR1_RSVD_MASK    0x20820000
#define IMX6_GPR1_RESET        0x48400005
#define IMX6_IOMUXC_SD4_DAT1_MUX 0x344
#define IMX6_IOMUXC_SD4_DAT1_MUX_MODE_MASK 0x7
#define IMX6_IOMUXC_SD4_DAT1_SION (1U << 4)
#define IMX6_IOMUXC_SD4_DAT1_RW_MASK \
    (IMX6_IOMUXC_SD4_DAT1_MUX_MODE_MASK | IMX6_IOMUXC_SD4_DAT1_SION)
#define IMX6_IOMUXC_SD4_DAT1_RESET 0x5
#define IMX6_IOMUXC_SD4_DAT1_PWM3 0x2
#define IMX6_IOMUXC_SD4_DAT1_PAD_CTL 0x72c
#define IMX6_IOMUXC_SD4_DAT1_PAD_CTL_RW_MASK 0x0001f8f9
#define IMX6_IOMUXC_SD4_DAT1_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_SD4_DAT1_PAD_CTL_RSVD_MASK 0xfffe0706
#define IMX6_IOMUXC_AUD4_PAD_COUNT 4
#define IMX6_IOMUXC_AUD4_MUX_MASK 0x00000017
#define IMX6_IOMUXC_AUD4_MUX_RESET 0x00000005
#define IMX6_IOMUXC_AUD4_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_AUD4_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_AUD4_SELECT_MASK 0x00000001
#define IMX6_IOMUXC_I2C3_PAD_COUNT 3
#define IMX6_IOMUXC_I2C3_SELECT_COUNT 2
#define IMX6_IOMUXC_I2C3_MUX_MASK 0x00000017
#define IMX6_IOMUXC_I2C3_MUX_RESET 0x00000005
#define IMX6_IOMUXC_I2C3_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_I2C3_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_I2C3_SELECT_MASK 0x00000003
#define IMX6_IOMUXC_I2C2_PAD_COUNT 2
#define IMX6_IOMUXC_I2C2_SELECT_COUNT 2
#define IMX6_IOMUXC_I2C2_MUX_MASK 0x00000017
#define IMX6_IOMUXC_I2C2_MUX_RESET 0x00000005
#define IMX6_IOMUXC_I2C2_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_I2C2_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_I2C2_SELECT_MASK 0x00000001
#define IMX6_IOMUXC_I2C1_PAD_COUNT 2
#define IMX6_IOMUXC_I2C1_SELECT_COUNT 2
#define IMX6_IOMUXC_I2C1_MUX_MASK 0x00000017
#define IMX6_IOMUXC_I2C1_MUX_RESET 0x00000005
#define IMX6_IOMUXC_I2C1_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_I2C1_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_I2C1_SELECT_MASK 0x00000001
#define IMX6_IOMUXC_USDHC2_PAD_COUNT 6
#define IMX6_IOMUXC_USDHC2_SELECT_COUNT 1
#define IMX6_IOMUXC_USDHC2_MUX_MASK 0x00000017
#define IMX6_IOMUXC_USDHC2_MUX_RESET 0x00000005
#define IMX6_IOMUXC_USDHC2_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_USDHC2_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_USDHC2_SELECT_MASK 0x00000001
#define IMX6_IOMUXC_USDHC3_PAD_COUNT 10
#define IMX6_IOMUXC_USDHC3_SELECT_COUNT 1
#define IMX6_IOMUXC_USDHC3_MUX_MASK 0x00000017
#define IMX6_IOMUXC_USDHC3_MUX_RESET 0x00000005
#define IMX6_IOMUXC_USDHC3_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_USDHC3_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_USDHC3_SELECT_MASK 0x00000001
#define IMX6_IOMUXC_USDHC1_PAD_COUNT 6
#define IMX6_IOMUXC_USDHC1_SELECT_COUNT 1
#define IMX6_IOMUXC_USDHC1_MUX_MASK 0x00000017
#define IMX6_IOMUXC_USDHC1_MUX_RESET 0x00000005
#define IMX6_IOMUXC_USDHC1_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_USDHC1_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_USDHC1_SELECT_MASK 0x00000001
#define IMX6_IOMUXC_ENET_PAD_COUNT 11
#define IMX6_IOMUXC_ENET_SELECT_COUNT 5
#define IMX6_IOMUXC_ENET_MUX_MASK 0x00000017
#define IMX6_IOMUXC_ENET_MUX_RESET 0x00000005
#define IMX6_IOMUXC_ENET_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_ENET_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_ENET_SELECT_MASK 0x00000001
#define IMX6_IOMUXC_CSI0_PAD_COUNT 11
#define IMX6_IOMUXC_CSI0_MUX_MASK 0x00000017
#define IMX6_IOMUXC_CSI0_MUX_RESET 0x00000005
#define IMX6_IOMUXC_CSI0_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_CSI0_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_TOUCH_GPIO_COUNT 2
#define IMX6_IOMUXC_TOUCH_GPIO_MUX_MASK 0x00000017
#define IMX6_IOMUXC_TOUCH_GPIO_MUX_RESET 0x00000005
#define IMX6_IOMUXC_TOUCH_GPIO_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_TOUCH_GPIO_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_UART3_PAD_COUNT 3
#define IMX6_IOMUXC_UART4_PAD_COUNT 2
#define IMX6_IOMUXC_UART_RX_SELECT_COUNT 1
#define IMX6_IOMUXC_HOG_PIN_COUNT 3
#define IMX6_IOMUXC_UART_MUX_MASK 0x00000017
#define IMX6_IOMUXC_UART_MUX_RESET 0x00000005
#define IMX6_IOMUXC_UART_PAD_CTL_MASK 0x0001f8f9
#define IMX6_IOMUXC_UART_PAD_CTL_RESET 0x0001b0b0
#define IMX6_IOMUXC_UART_RX_SELECT_MASK 0x00000003
#define IMX6_GPR2_RW_MASK      0x003707ff
#define IMX6_GPR3_LVDS_MASK    0x000003c0
#define IMX6_GPR3_RO_MASK      0x7ffe7c3c
#define IMX6_GPR3_RSVD_MASK    0x80018003
#define IMX6_GPR3_RESET        0x01e00000
#define IMX6_GPR_UNIMP_WORDS   (FSL_IMX6_IOMUXC_SIZE / sizeof(uint32_t) / 64)

struct IMX6GPRState {
    SysBusDevice parent_obj;

    MemoryRegion mmio;
    RegisterInfo gpr0_reg_info;
    RegisterInfo gpr1_reg_info;
    RegisterInfo gpr2_reg_info;
    RegisterInfo gpr3_reg_info;
    RegisterInfo sd4_dat1_mux_reg_info;
    RegisterInfo sd4_dat1_pad_ctl_reg_info;
    RegisterInfo aud4_mux_reg_info[IMX6_IOMUXC_AUD4_PAD_COUNT];
    RegisterInfo aud4_pad_ctl_reg_info[IMX6_IOMUXC_AUD4_PAD_COUNT];
    RegisterInfo aud4_select_reg_info[IMX6_IOMUXC_AUD4_PAD_COUNT];
    RegisterInfo i2c3_mux_reg_info[IMX6_IOMUXC_I2C3_PAD_COUNT];
    RegisterInfo i2c3_pad_ctl_reg_info[IMX6_IOMUXC_I2C3_PAD_COUNT];
    RegisterInfo i2c3_select_reg_info[IMX6_IOMUXC_I2C3_SELECT_COUNT];
    RegisterInfo i2c2_mux_reg_info[IMX6_IOMUXC_I2C2_PAD_COUNT];
    RegisterInfo i2c2_pad_ctl_reg_info[IMX6_IOMUXC_I2C2_PAD_COUNT];
    RegisterInfo i2c2_select_reg_info[IMX6_IOMUXC_I2C2_SELECT_COUNT];
    RegisterInfo i2c1_mux_reg_info[IMX6_IOMUXC_I2C1_PAD_COUNT];
    RegisterInfo i2c1_pad_ctl_reg_info[IMX6_IOMUXC_I2C1_PAD_COUNT];
    RegisterInfo i2c1_select_reg_info[IMX6_IOMUXC_I2C1_SELECT_COUNT];
    RegisterInfo usdhc2_mux_reg_info[IMX6_IOMUXC_USDHC2_PAD_COUNT];
    RegisterInfo usdhc2_pad_ctl_reg_info[IMX6_IOMUXC_USDHC2_PAD_COUNT];
    RegisterInfo usdhc2_select_reg_info[IMX6_IOMUXC_USDHC2_SELECT_COUNT];
    RegisterInfo usdhc3_mux_reg_info[IMX6_IOMUXC_USDHC3_PAD_COUNT];
    RegisterInfo usdhc3_pad_ctl_reg_info[IMX6_IOMUXC_USDHC3_PAD_COUNT];
    RegisterInfo usdhc3_select_reg_info[IMX6_IOMUXC_USDHC3_SELECT_COUNT];
    RegisterInfo usdhc1_mux_reg_info[IMX6_IOMUXC_USDHC1_PAD_COUNT];
    RegisterInfo usdhc1_pad_ctl_reg_info[IMX6_IOMUXC_USDHC1_PAD_COUNT];
    RegisterInfo usdhc1_select_reg_info[IMX6_IOMUXC_USDHC1_SELECT_COUNT];
    RegisterInfo enet_mux_reg_info[IMX6_IOMUXC_ENET_PAD_COUNT];
    RegisterInfo enet_pad_ctl_reg_info[IMX6_IOMUXC_ENET_PAD_COUNT];
    RegisterInfo enet_select_reg_info[IMX6_IOMUXC_ENET_SELECT_COUNT];
    RegisterInfo csi0_mux_reg_info[IMX6_IOMUXC_CSI0_PAD_COUNT];
    RegisterInfo csi0_pad_ctl_reg_info[IMX6_IOMUXC_CSI0_PAD_COUNT];
    RegisterInfo touch_gpio_mux_reg_info[IMX6_IOMUXC_TOUCH_GPIO_COUNT];
    RegisterInfo touch_gpio_pad_ctl_reg_info[IMX6_IOMUXC_TOUCH_GPIO_COUNT];
    RegisterInfo uart3_mux_reg_info[IMX6_IOMUXC_UART3_PAD_COUNT];
    RegisterInfo uart3_pad_ctl_reg_info[IMX6_IOMUXC_UART3_PAD_COUNT];
    RegisterInfo uart3_rx_select_reg_info[IMX6_IOMUXC_UART_RX_SELECT_COUNT];
    RegisterInfo uart4_mux_reg_info[IMX6_IOMUXC_UART4_PAD_COUNT];
    RegisterInfo uart4_pad_ctl_reg_info[IMX6_IOMUXC_UART4_PAD_COUNT];
    RegisterInfo uart4_rx_select_reg_info[IMX6_IOMUXC_UART_RX_SELECT_COUNT];
    RegisterInfo hog_mux_reg_info[IMX6_IOMUXC_HOG_PIN_COUNT];
    RegisterInfo hog_pad_ctl_reg_info[IMX6_IOMUXC_HOG_PIN_COUNT];
    uint32_t gpr0;
    uint32_t gpr1;
    uint32_t gpr2;
    uint32_t gpr3;
    uint32_t sd4_dat1_mux;
    uint32_t sd4_dat1_pad_ctl;
    uint32_t aud4_mux[IMX6_IOMUXC_AUD4_PAD_COUNT];
    uint32_t aud4_pad_ctl[IMX6_IOMUXC_AUD4_PAD_COUNT];
    uint32_t aud4_select[IMX6_IOMUXC_AUD4_PAD_COUNT];
    uint32_t i2c3_mux[IMX6_IOMUXC_I2C3_PAD_COUNT];
    uint32_t i2c3_pad_ctl[IMX6_IOMUXC_I2C3_PAD_COUNT];
    uint32_t i2c3_select[IMX6_IOMUXC_I2C3_SELECT_COUNT];
    uint32_t i2c2_mux[IMX6_IOMUXC_I2C2_PAD_COUNT];
    uint32_t i2c2_pad_ctl[IMX6_IOMUXC_I2C2_PAD_COUNT];
    uint32_t i2c2_select[IMX6_IOMUXC_I2C2_SELECT_COUNT];
    uint32_t i2c1_mux[IMX6_IOMUXC_I2C1_PAD_COUNT];
    uint32_t i2c1_pad_ctl[IMX6_IOMUXC_I2C1_PAD_COUNT];
    uint32_t i2c1_select[IMX6_IOMUXC_I2C1_SELECT_COUNT];
    uint32_t usdhc2_mux[IMX6_IOMUXC_USDHC2_PAD_COUNT];
    uint32_t usdhc2_pad_ctl[IMX6_IOMUXC_USDHC2_PAD_COUNT];
    uint32_t usdhc2_select[IMX6_IOMUXC_USDHC2_SELECT_COUNT];
    uint32_t usdhc3_mux[IMX6_IOMUXC_USDHC3_PAD_COUNT];
    uint32_t usdhc3_pad_ctl[IMX6_IOMUXC_USDHC3_PAD_COUNT];
    uint32_t usdhc3_select[IMX6_IOMUXC_USDHC3_SELECT_COUNT];
    uint32_t usdhc1_mux[IMX6_IOMUXC_USDHC1_PAD_COUNT];
    uint32_t usdhc1_pad_ctl[IMX6_IOMUXC_USDHC1_PAD_COUNT];
    uint32_t usdhc1_select[IMX6_IOMUXC_USDHC1_SELECT_COUNT];
    uint32_t enet_mux[IMX6_IOMUXC_ENET_PAD_COUNT];
    uint32_t enet_pad_ctl[IMX6_IOMUXC_ENET_PAD_COUNT];
    uint32_t enet_select[IMX6_IOMUXC_ENET_SELECT_COUNT];
    uint32_t csi0_mux[IMX6_IOMUXC_CSI0_PAD_COUNT];
    uint32_t csi0_pad_ctl[IMX6_IOMUXC_CSI0_PAD_COUNT];
    uint32_t touch_gpio_mux[IMX6_IOMUXC_TOUCH_GPIO_COUNT];
    uint32_t touch_gpio_pad_ctl[IMX6_IOMUXC_TOUCH_GPIO_COUNT];
    uint32_t uart3_mux[IMX6_IOMUXC_UART3_PAD_COUNT];
    uint32_t uart3_pad_ctl[IMX6_IOMUXC_UART3_PAD_COUNT];
    uint32_t uart3_rx_select[IMX6_IOMUXC_UART_RX_SELECT_COUNT];
    uint32_t uart4_mux[IMX6_IOMUXC_UART4_PAD_COUNT];
    uint32_t uart4_pad_ctl[IMX6_IOMUXC_UART4_PAD_COUNT];
    uint32_t uart4_rx_select[IMX6_IOMUXC_UART_RX_SELECT_COUNT];
    uint32_t hog_mux[IMX6_IOMUXC_HOG_PIN_COUNT];
    uint32_t hog_pad_ctl[IMX6_IOMUXC_HOG_PIN_COUNT];
    bool pwm3_level;
    bool sd4_dat1_enabled;
    bool sd4_dat1_level;
    qemu_irq sd4_dat1_out[2];
    uint64_t unimp_reads[IMX6_GPR_UNIMP_WORDS];
    uint64_t unimp_writes[IMX6_GPR_UNIMP_WORDS];
};

static void imx6_gpr_write_post(RegisterInfo *reg, uint64_t value)
{
    trace_imx6_gpr_register_write(reg->access->addr, value);
}

static void imx6_gpr_update_sd4_dat1(IMX6GPRState *s)
{
    /* ALT2 forwards PWM3; every other mux mode disables the route. */
    bool enabled = (s->sd4_dat1_mux &
                    IMX6_IOMUXC_SD4_DAT1_MUX_MODE_MASK) ==
                   IMX6_IOMUXC_SD4_DAT1_PWM3;
    bool level = enabled && s->pwm3_level;

    if (enabled == s->sd4_dat1_enabled && level == s->sd4_dat1_level) {
        return;
    }

    s->sd4_dat1_enabled = enabled;
    s->sd4_dat1_level = level;
    qemu_set_irq(s->sd4_dat1_out[0], enabled);
    qemu_set_irq(s->sd4_dat1_out[1], level);
    trace_imx6_gpr_sd4_dat1_route(enabled, level,
                                 s->sd4_dat1_mux &
                                 IMX6_IOMUXC_SD4_DAT1_MUX_MODE_MASK);
}

static void imx6_gpr_sd4_dat1_mux_post_write(RegisterInfo *reg,
                                              uint64_t value)
{
    IMX6GPRState *s = reg->opaque;

    imx6_gpr_write_post(reg, value);
    imx6_gpr_update_sd4_dat1(s);
}

static void imx6_gpr_pwm3_input(void *opaque, int n, int level)
{
    IMX6GPRState *s = opaque;

    (void)n;
    s->pwm3_level = level;
    imx6_gpr_update_sd4_dat1(s);
}

static uint64_t imx6_gpr3_pre_write(RegisterInfo *reg, uint64_t value)
{
    uint32_t lvds0 = extract32(value, 6, 2);
    uint32_t lvds1 = extract32(value, 8, 2);

    if (lvds0 == 3 || lvds1 == 3) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "%s: reserved LVDS mux encoding at GPR3: LVDS0=%u "
                      "LVDS1=%u\n", TYPE_IMX6_GPR, lvds0, lvds1);
        trace_imx6_gpr_invalid_mux(lvds0, lvds1);
        return *(uint32_t *)reg->data;
    }

    return value;
}

static const RegisterAccessInfo imx6_gpr_access[] = {
    {
        .name = "GPR0",
        .addr = IMX6_GPR0,
        .rsvd = ~((uint64_t)IMX6_GPR0_RW_MASK),
        .reset = 0,
        .post_write = imx6_gpr_write_post,
    },
    {
        .name = "GPR1",
        .addr = IMX6_GPR1,
        .ro = IMX6_GPR1_RO_MASK,
        .rsvd = IMX6_GPR1_RSVD_MASK,
        .reset = IMX6_GPR1_RESET,
        .post_write = imx6_gpr_write_post,
    },
    {
        .name = "GPR2_LDB_CTRL",
        .addr = IMX6_GPR2,
        .rsvd = ~((uint64_t)IMX6_GPR2_RW_MASK),
        .reset = 0,
        .post_write = imx6_gpr_write_post,
    },
    {
        .name = "GPR3",
        .addr = IMX6_GPR3,
        .ro = IMX6_GPR3_RO_MASK,
        .rsvd = IMX6_GPR3_RSVD_MASK,
        .reset = IMX6_GPR3_RESET,
        .pre_write = imx6_gpr3_pre_write,
        .post_write = imx6_gpr_write_post,
    },
    {
        /* Keep SION and MUX_MODE writable while preserving reserved zeros. */
        .name = "SW_MUX_CTL_PAD_SD4_DATA1",
        .addr = IMX6_IOMUXC_SD4_DAT1_MUX,
        .rsvd = ~((uint64_t)IMX6_IOMUXC_SD4_DAT1_RW_MASK),
        .reset = IMX6_IOMUXC_SD4_DAT1_RESET,
        .post_write = imx6_gpr_sd4_dat1_mux_post_write,
    },
    {
        .name = "SW_PAD_CTL_PAD_SD4_DATA1",
        .addr = IMX6_IOMUXC_SD4_DAT1_PAD_CTL,
        .rsvd = IMX6_IOMUXC_SD4_DAT1_PAD_CTL_RSVD_MASK,
        .reset = IMX6_IOMUXC_SD4_DAT1_PAD_CTL_RESET,
        .post_write = imx6_gpr_write_post,
    },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.53-57 and 37.4.250-253, pp.2088-2091,
 * 2307-2312: AUDMUX4's active DISP0_DATA20-23 pin-control register subset.
 */
static const RegisterAccessInfo imx6_aud4_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_DISP0_DATA20", .addr = 0x0e4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_MUX_MASK),
      .reset = IMX6_IOMUXC_AUD4_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_DISP0_DATA21", .addr = 0x0e8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_MUX_MASK),
      .reset = IMX6_IOMUXC_AUD4_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_DISP0_DATA22", .addr = 0x0ec,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_MUX_MASK),
      .reset = IMX6_IOMUXC_AUD4_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_DISP0_DATA23", .addr = 0x0f0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_MUX_MASK),
      .reset = IMX6_IOMUXC_AUD4_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_aud4_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_DISP0_DATA20", .addr = 0x3f8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_AUD4_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_DISP0_DATA21", .addr = 0x3fc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_AUD4_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_DISP0_DATA22", .addr = 0x400,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_AUD4_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_DISP0_DATA23", .addr = 0x404,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_AUD4_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_aud4_select_access[] = {
    { .name = "AUD4_INPUT_DA_AMX_SELECT_INPUT", .addr = 0x798,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "AUD4_INPUT_DB_AMX_SELECT_INPUT", .addr = 0x79c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "AUD4_INPUT_TXCLK_AMX_SELECT_INPUT", .addr = 0x7a8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "AUD4_INPUT_TXFS_AMX_SELECT_INPUT", .addr = 0x7ac,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_AUD4_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.79, 127, 136, 323, 371, 380, 537-538:
 * active I2C3 pinctrl words for GPIO05, EIM_DATA18, and GPIO00.
 */
static const RegisterAccessInfo imx6_i2c3_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_GPIO05", .addr = 0x230,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_MUX_MASK),
      .reset = IMX6_IOMUXC_I2C3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_EIM_DATA18", .addr = 0x14c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_MUX_MASK),
      .reset = IMX6_IOMUXC_I2C3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_GPIO00", .addr = 0x20c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_MUX_MASK),
      .reset = IMX6_IOMUXC_I2C3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_i2c3_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_GPIO05", .addr = 0x600,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_I2C3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_EIM_DATA18", .addr = 0x51c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_I2C3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_GPIO00", .addr = 0x5dc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_I2C3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_i2c3_select_access[] = {
    { .name = "I2C3_SCL_IN_SELECT_INPUT", .addr = 0x878,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "I2C3_SDA_IN_SELECT_INPUT", .addr = 0x87c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C3_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.144, 149, 394, 399, 535, 536: active
 * I2C2 KEY_COL3/KEY_ROW3 mux, pad-control, and SCL/SDA selector words.
 */
static const RegisterAccessInfo imx6_i2c2_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_KEY_COL3", .addr = 0x250,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C2_MUX_MASK),
      .reset = IMX6_IOMUXC_I2C2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_KEY_ROW3", .addr = 0x264,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C2_MUX_MASK),
      .reset = IMX6_IOMUXC_I2C2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_i2c2_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_KEY_COL3", .addr = 0x638,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_I2C2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_KEY_ROW3", .addr = 0x64c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_I2C2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_i2c2_select_access[] = {
    { .name = "I2C2_SCL_IN_SELECT_INPUT", .addr = 0x870,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C2_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "I2C2_SDA_IN_SELECT_INPUT", .addr = 0x874,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C2_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.82, 89, 326, 333, 533, 534: active
 * I2C1 EIM_D21/EIM_D28 mux, pad-control, and SCL/SDA selector words.
 */
static const RegisterAccessInfo imx6_i2c1_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_EIM_DATA21", .addr = 0x158,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C1_MUX_MASK),
      .reset = IMX6_IOMUXC_I2C1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_EIM_DATA28", .addr = 0x174,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C1_MUX_MASK),
      .reset = IMX6_IOMUXC_I2C1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_i2c1_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_EIM_DATA21", .addr = 0x528,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_I2C1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_EIM_DATA28", .addr = 0x544,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_I2C1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_i2c1_select_access[] = {
    { .name = "I2C1_SCL_IN_SELECT_INPUT", .addr = 0x868,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C1_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "I2C1_SDA_IN_SELECT_INPUT", .addr = 0x86c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_I2C1_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.185-190, 435-440, 582: active USDHC2
 * SD2_CMD/CLK/DAT0-DAT3 mux and pad words plus the card-clock selector.
 */
static const RegisterAccessInfo imx6_usdhc2_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_SD2_CMD", .addr = 0x2f8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD2_CLK", .addr = 0x2f4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD2_DATA0", .addr = 0x2fc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD2_DATA1", .addr = 0x300,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD2_DATA2", .addr = 0x304,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD2_DATA3", .addr = 0x308,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC2_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_usdhc2_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_SD2_CMD", .addr = 0x6e0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD2_CLK", .addr = 0x6dc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD2_DATA0", .addr = 0x6e4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD2_DATA1", .addr = 0x6e8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD2_DATA2", .addr = 0x6ec,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD2_DATA3", .addr = 0x6f0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC2_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_usdhc2_select_access[] = {
    { .name = "USDHC2_CARD_CLK_IN_SELECT_INPUT", .addr = 0x930,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC2_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.191-200, 441-450, 583: active USDHC3
 * SD3_CMD/CLK/DAT0-DAT7 mux and pad words plus the card-clock selector.
 */
static const RegisterAccessInfo imx6_usdhc3_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_SD3_CMD", .addr = 0x310,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_CLK", .addr = 0x30c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA0", .addr = 0x314,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA1", .addr = 0x318,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA2", .addr = 0x31c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA3", .addr = 0x320,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA4", .addr = 0x324,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA5", .addr = 0x328,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA6", .addr = 0x32c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD3_DATA7", .addr = 0x330,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC3_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_usdhc3_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_SD3_CMD", .addr = 0x6f8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_CLK", .addr = 0x6f4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA0", .addr = 0x6fc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA1", .addr = 0x700,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA2", .addr = 0x704,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA3", .addr = 0x708,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA4", .addr = 0x70c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA5", .addr = 0x710,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA6", .addr = 0x714,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD3_DATA7", .addr = 0x718,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_usdhc3_select_access[] = {
    { .name = "USDHC3_CARD_CLK_IN_SELECT_INPUT", .addr = 0x934,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC3_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.179-184, 429-434, 580: active USDHC1
 * SD1_CMD/CLK/DAT0-DAT3 mux and pad words plus the card-clock selector.
 */
static const RegisterAccessInfo imx6_usdhc1_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_SD1_CMD", .addr = 0x2e0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD1_CLK", .addr = 0x2dc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD1_DATA0", .addr = 0x2e4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD1_DATA1", .addr = 0x2e8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD1_DATA2", .addr = 0x2ec,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_SD1_DATA3", .addr = 0x2f0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_MUX_MASK),
      .reset = IMX6_IOMUXC_USDHC1_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_usdhc1_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_SD1_CMD", .addr = 0x6c8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD1_CLK", .addr = 0x6c4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD1_DATA0", .addr = 0x6cc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD1_DATA1", .addr = 0x6d0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD1_DATA2", .addr = 0x6d4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_SD1_DATA3", .addr = 0x6d8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_USDHC1_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_usdhc1_select_access[] = {
    { .name = "USDHC1_CARD_CLK_IN_SELECT_INPUT", .addr = 0x928,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_USDHC1_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.117-126, 129-130, 361-370, 373-374,
 * 510, 511, 513, 514, 517: active FEC enetgrp-4 pin mux, pad and daisy state.
 */
static const RegisterAccessInfo imx6_enet_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_ENET_CRS_DV", .addr = 0x1e4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_GPIO16", .addr = 0x214,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_TX_EN", .addr = 0x200,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_RX_DATA1", .addr = 0x1fc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_RX_DATA0", .addr = 0x1f8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_TX_DATA1", .addr = 0x208,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_TX_DATA0", .addr = 0x204,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_MDC", .addr = 0x1e8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_MDIO", .addr = 0x1ec,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_ENET_REF_CLK", .addr = 0x1f0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_GPIO17", .addr = 0x218,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_MUX_MASK),
      .reset = IMX6_IOMUXC_ENET_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_enet_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_ENET_CRS_DV", .addr = 0x5b4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_GPIO16", .addr = 0x5e4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_TX_EN", .addr = 0x5d0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_RX_DATA1", .addr = 0x5cc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_RX_DATA0", .addr = 0x5c8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_TX_DATA1", .addr = 0x5d8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_TX_DATA0", .addr = 0x5d4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_MDC", .addr = 0x5b8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_MDIO", .addr = 0x5bc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_ENET_REF_CLK", .addr = 0x5c0,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_GPIO17", .addr = 0x5e8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_ENET_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_enet_select_access[] = {
    { .name = "ENET_MAC0_RX_EN_SELECT_INPUT", .addr = 0x828,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "ENET_REF_CLK_SELECT_INPUT", .addr = 0x80c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "ENET_MAC0_RX_DATA1_SELECT_INPUT", .addr = 0x81c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "ENET_MAC0_RX_DATA0_SELECT_INPUT", .addr = 0x818,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
    { .name = "ENET_MAC0_MDIO_SELECT_INPUT", .addr = 0x810,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_ENET_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.17-24, 32-34, 214-221, 229-231:
 * active ADV7280 CSI0 input pin group selected by ipu1grp-6.
 */
static const RegisterAccessInfo imx6_csi0_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA12", .addr = 0x054,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA13", .addr = 0x058,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA14", .addr = 0x05c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA15", .addr = 0x060,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA16", .addr = 0x064,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA17", .addr = 0x068,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA18", .addr = 0x06c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_DATA19", .addr = 0x070,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_HSYNC", .addr = 0x090,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_PIXCLK", .addr = 0x094,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_CSI0_VSYNC", .addr = 0x098,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_MUX_MASK),
      .reset = IMX6_IOMUXC_CSI0_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_csi0_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA12", .addr = 0x368,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA13", .addr = 0x36c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA14", .addr = 0x370,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA15", .addr = 0x374,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA16", .addr = 0x378,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA17", .addr = 0x37c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA18", .addr = 0x380,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_DATA19", .addr = 0x384,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_HSYNC", .addr = 0x3a4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_PIXCLK", .addr = 0x3a8,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_CSI0_VSYNC", .addr = 0x3ac,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_CSI0_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_CSI0_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

/*
 * NXP i.MX6SDL RM Rev. 3 §§37.4.138, 382, 145, 395: active ST1633I
 * interrupt GPIO_7 and reset KEY_COL4 mux and pad-control register words.
 */
static const RegisterAccessInfo imx6_touch_gpio_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_GPIO07", .addr = 0x238,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_TOUCH_GPIO_MUX_MASK),
      .reset = IMX6_IOMUXC_TOUCH_GPIO_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_KEY_COL4", .addr = 0x254,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_TOUCH_GPIO_MUX_MASK),
      .reset = IMX6_IOMUXC_TOUCH_GPIO_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_touch_gpio_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_GPIO07", .addr = 0x608,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_TOUCH_GPIO_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_TOUCH_GPIO_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_KEY_COL4", .addr = 0x63c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_TOUCH_GPIO_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_TOUCH_GPIO_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

/* Active UART3 EIM_D23/D24/D25 and UART4 KEY_COL0/KEY_ROW0 groups. */
static const RegisterAccessInfo imx6_uart3_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_EIM_DATA23", .addr = 0x160,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_EIM_DATA24", .addr = 0x164,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_EIM_DATA25", .addr = 0x168,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_uart3_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_EIM_DATA23", .addr = 0x530,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_EIM_DATA24", .addr = 0x534,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_EIM_DATA25", .addr = 0x538,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_uart3_rx_select_access[] = {
    { .name = "UART3_UART_RX_DATA_SELECT_INPUT", .addr = 0x90c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_RX_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_uart4_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_KEY_COL0", .addr = 0x244,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_KEY_ROW0", .addr = 0x258,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_uart4_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_KEY_COL0", .addr = 0x62c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_KEY_ROW0", .addr = 0x640,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_uart4_rx_select_access[] = {
    { .name = "UART4_UART_RX_DATA_SELECT_INPUT", .addr = 0x914,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_RX_SELECT_MASK),
      .reset = 0, .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_hog_mux_access[] = {
    { .name = "SW_MUX_CTL_PAD_GPIO02", .addr = 0x224,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_EIM_DATA19", .addr = 0x150,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_MUX_CTL_PAD_GPIO04", .addr = 0x22c,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_MUX_MASK),
      .reset = IMX6_IOMUXC_UART_MUX_RESET,
      .post_write = imx6_gpr_write_post },
};

static const RegisterAccessInfo imx6_hog_pad_ctl_access[] = {
    { .name = "SW_PAD_CTL_PAD_GPIO02", .addr = 0x5f4,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_EIM_DATA19", .addr = 0x520,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
    { .name = "SW_PAD_CTL_PAD_GPIO04", .addr = 0x5fc,
      .rsvd = ~((uint64_t)IMX6_IOMUXC_UART_PAD_CTL_MASK),
      .reset = IMX6_IOMUXC_UART_PAD_CTL_RESET,
      .post_write = imx6_gpr_write_post },
};

static RegisterInfo *imx6_gpr_reg(IMX6GPRState *s, hwaddr offset)
{
    unsigned int i;

    switch (offset) {
    case IMX6_GPR0:
        return &s->gpr0_reg_info;
    case IMX6_GPR1:
        return &s->gpr1_reg_info;
    case IMX6_GPR2:
        return &s->gpr2_reg_info;
    case IMX6_GPR3:
        return &s->gpr3_reg_info;
    case IMX6_IOMUXC_SD4_DAT1_MUX:
        return &s->sd4_dat1_mux_reg_info;
    case IMX6_IOMUXC_SD4_DAT1_PAD_CTL:
        return &s->sd4_dat1_pad_ctl_reg_info;
    default:
        break;
    }

    for (i = 0; i < IMX6_IOMUXC_AUD4_PAD_COUNT; i++) {
        if (offset == imx6_aud4_mux_access[i].addr) {
            return &s->aud4_mux_reg_info[i];
        }
        if (offset == imx6_aud4_pad_ctl_access[i].addr) {
            return &s->aud4_pad_ctl_reg_info[i];
        }
        if (offset == imx6_aud4_select_access[i].addr) {
            return &s->aud4_select_reg_info[i];
        }
    }

    for (i = 0; i < IMX6_IOMUXC_I2C3_PAD_COUNT; i++) {
        if (offset == imx6_i2c3_mux_access[i].addr) {
            return &s->i2c3_mux_reg_info[i];
        }
        if (offset == imx6_i2c3_pad_ctl_access[i].addr) {
            return &s->i2c3_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_I2C3_SELECT_COUNT; i++) {
        if (offset == imx6_i2c3_select_access[i].addr) {
            return &s->i2c3_select_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_I2C2_PAD_COUNT; i++) {
        if (offset == imx6_i2c2_mux_access[i].addr) {
            return &s->i2c2_mux_reg_info[i];
        }
        if (offset == imx6_i2c2_pad_ctl_access[i].addr) {
            return &s->i2c2_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_I2C2_SELECT_COUNT; i++) {
        if (offset == imx6_i2c2_select_access[i].addr) {
            return &s->i2c2_select_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_I2C1_PAD_COUNT; i++) {
        if (offset == imx6_i2c1_mux_access[i].addr) {
            return &s->i2c1_mux_reg_info[i];
        }
        if (offset == imx6_i2c1_pad_ctl_access[i].addr) {
            return &s->i2c1_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_I2C1_SELECT_COUNT; i++) {
        if (offset == imx6_i2c1_select_access[i].addr) {
            return &s->i2c1_select_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_USDHC2_PAD_COUNT; i++) {
        if (offset == imx6_usdhc2_mux_access[i].addr) {
            return &s->usdhc2_mux_reg_info[i];
        }
        if (offset == imx6_usdhc2_pad_ctl_access[i].addr) {
            return &s->usdhc2_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_USDHC2_SELECT_COUNT; i++) {
        if (offset == imx6_usdhc2_select_access[i].addr) {
            return &s->usdhc2_select_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_USDHC3_PAD_COUNT; i++) {
        if (offset == imx6_usdhc3_mux_access[i].addr) {
            return &s->usdhc3_mux_reg_info[i];
        }
        if (offset == imx6_usdhc3_pad_ctl_access[i].addr) {
            return &s->usdhc3_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_USDHC3_SELECT_COUNT; i++) {
        if (offset == imx6_usdhc3_select_access[i].addr) {
            return &s->usdhc3_select_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_USDHC1_PAD_COUNT; i++) {
        if (offset == imx6_usdhc1_mux_access[i].addr) {
            return &s->usdhc1_mux_reg_info[i];
        }
        if (offset == imx6_usdhc1_pad_ctl_access[i].addr) {
            return &s->usdhc1_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_USDHC1_SELECT_COUNT; i++) {
        if (offset == imx6_usdhc1_select_access[i].addr) {
            return &s->usdhc1_select_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_ENET_PAD_COUNT; i++) {
        if (offset == imx6_enet_mux_access[i].addr) {
            return &s->enet_mux_reg_info[i];
        }
        if (offset == imx6_enet_pad_ctl_access[i].addr) {
            return &s->enet_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_ENET_SELECT_COUNT; i++) {
        if (offset == imx6_enet_select_access[i].addr) {
            return &s->enet_select_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_CSI0_PAD_COUNT; i++) {
        if (offset == imx6_csi0_mux_access[i].addr) {
            return &s->csi0_mux_reg_info[i];
        }
        if (offset == imx6_csi0_pad_ctl_access[i].addr) {
            return &s->csi0_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_TOUCH_GPIO_COUNT; i++) {
        if (offset == imx6_touch_gpio_mux_access[i].addr) {
            return &s->touch_gpio_mux_reg_info[i];
        }
        if (offset == imx6_touch_gpio_pad_ctl_access[i].addr) {
            return &s->touch_gpio_pad_ctl_reg_info[i];
        }
    }
    for (i = 0; i < IMX6_IOMUXC_UART3_PAD_COUNT; i++) {
        if (offset == imx6_uart3_mux_access[i].addr) {
            return &s->uart3_mux_reg_info[i];
        }
        if (offset == imx6_uart3_pad_ctl_access[i].addr) {
            return &s->uart3_pad_ctl_reg_info[i];
        }
    }
    if (offset == imx6_uart3_rx_select_access[0].addr) {
        return &s->uart3_rx_select_reg_info[0];
    }
    for (i = 0; i < IMX6_IOMUXC_UART4_PAD_COUNT; i++) {
        if (offset == imx6_uart4_mux_access[i].addr) {
            return &s->uart4_mux_reg_info[i];
        }
        if (offset == imx6_uart4_pad_ctl_access[i].addr) {
            return &s->uart4_pad_ctl_reg_info[i];
        }
    }
    if (offset == imx6_uart4_rx_select_access[0].addr) {
        return &s->uart4_rx_select_reg_info[0];
    }
    for (i = 0; i < IMX6_IOMUXC_HOG_PIN_COUNT; i++) {
        if (offset == imx6_hog_mux_access[i].addr) {
            return &s->hog_mux_reg_info[i];
        }
        if (offset == imx6_hog_pad_ctl_access[i].addr) {
            return &s->hog_pad_ctl_reg_info[i];
        }
    }

    return NULL;
}

static bool imx6_gpr_first_unimplemented(IMX6GPRState *s, hwaddr offset,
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

static uint64_t imx6_gpr_read(void *opaque, hwaddr offset, unsigned size)
{
    IMX6GPRState *s = IMX6_GPR(opaque);
    RegisterInfo *reg = imx6_gpr_reg(s, offset);
    uint64_t value;

    if (!reg) {
        if (imx6_gpr_first_unimplemented(s, offset, false)) {
            qemu_log_mask(LOG_UNIMP,
                          "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                          " size %u\n", TYPE_IMX6_GPR, offset, size);
            trace_imx6_gpr_unimplemented(offset, false, 0);
        }
        return 0;
    }

    value = register_read(reg, UINT32_MAX, TYPE_IMX6_GPR, false);
    trace_imx6_gpr_register_read(offset, value);
    return value;
}

static void imx6_gpr_write(void *opaque, hwaddr offset, uint64_t value,
                           unsigned size)
{
    IMX6GPRState *s = IMX6_GPR(opaque);
    RegisterInfo *reg = imx6_gpr_reg(s, offset);

    if (!reg) {
        if (imx6_gpr_first_unimplemented(s, offset, true)) {
            qemu_log_mask(LOG_UNIMP,
                          "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                          " size %u value 0x%" PRIx64 "\n",
                          TYPE_IMX6_GPR, offset, size, value);
            trace_imx6_gpr_unimplemented(offset, true, value);
        }
        return;
    }

    register_write(reg, value, UINT32_MAX, TYPE_IMX6_GPR, false);
}

static const MemoryRegionOps imx6_gpr_ops = {
    .read = imx6_gpr_read,
    .write = imx6_gpr_write,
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

static void imx6_gpr_reset(DeviceState *dev)
{
    IMX6GPRState *s = IMX6_GPR(dev);

    register_reset(&s->gpr0_reg_info);
    register_reset(&s->gpr1_reg_info);
    register_reset(&s->gpr2_reg_info);
    register_reset(&s->gpr3_reg_info);
    register_reset(&s->sd4_dat1_mux_reg_info);
    register_reset(&s->sd4_dat1_pad_ctl_reg_info);
    for (unsigned int i = 0; i < IMX6_IOMUXC_AUD4_PAD_COUNT; i++) {
        register_reset(&s->aud4_mux_reg_info[i]);
        register_reset(&s->aud4_pad_ctl_reg_info[i]);
        register_reset(&s->aud4_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C3_PAD_COUNT; i++) {
        register_reset(&s->i2c3_mux_reg_info[i]);
        register_reset(&s->i2c3_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C3_SELECT_COUNT; i++) {
        register_reset(&s->i2c3_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C2_PAD_COUNT; i++) {
        register_reset(&s->i2c2_mux_reg_info[i]);
        register_reset(&s->i2c2_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C2_SELECT_COUNT; i++) {
        register_reset(&s->i2c2_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C1_PAD_COUNT; i++) {
        register_reset(&s->i2c1_mux_reg_info[i]);
        register_reset(&s->i2c1_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C1_SELECT_COUNT; i++) {
        register_reset(&s->i2c1_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC2_PAD_COUNT; i++) {
        register_reset(&s->usdhc2_mux_reg_info[i]);
        register_reset(&s->usdhc2_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC2_SELECT_COUNT; i++) {
        register_reset(&s->usdhc2_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC3_PAD_COUNT; i++) {
        register_reset(&s->usdhc3_mux_reg_info[i]);
        register_reset(&s->usdhc3_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC3_SELECT_COUNT; i++) {
        register_reset(&s->usdhc3_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC1_PAD_COUNT; i++) {
        register_reset(&s->usdhc1_mux_reg_info[i]);
        register_reset(&s->usdhc1_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC1_SELECT_COUNT; i++) {
        register_reset(&s->usdhc1_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_ENET_PAD_COUNT; i++) {
        register_reset(&s->enet_mux_reg_info[i]);
        register_reset(&s->enet_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_ENET_SELECT_COUNT; i++) {
        register_reset(&s->enet_select_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_CSI0_PAD_COUNT; i++) {
        register_reset(&s->csi0_mux_reg_info[i]);
        register_reset(&s->csi0_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_TOUCH_GPIO_COUNT; i++) {
        register_reset(&s->touch_gpio_mux_reg_info[i]);
        register_reset(&s->touch_gpio_pad_ctl_reg_info[i]);
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_UART3_PAD_COUNT; i++) {
        register_reset(&s->uart3_mux_reg_info[i]);
        register_reset(&s->uart3_pad_ctl_reg_info[i]);
    }
    register_reset(&s->uart3_rx_select_reg_info[0]);
    for (unsigned int i = 0; i < IMX6_IOMUXC_UART4_PAD_COUNT; i++) {
        register_reset(&s->uart4_mux_reg_info[i]);
        register_reset(&s->uart4_pad_ctl_reg_info[i]);
    }
    register_reset(&s->uart4_rx_select_reg_info[0]);
    for (unsigned int i = 0; i < IMX6_IOMUXC_HOG_PIN_COUNT; i++) {
        register_reset(&s->hog_mux_reg_info[i]);
        register_reset(&s->hog_pad_ctl_reg_info[i]);
    }
    s->pwm3_level = false;
    s->sd4_dat1_enabled = false;
    s->sd4_dat1_level = false;
    qemu_set_irq(s->sd4_dat1_out[0], false);
    qemu_set_irq(s->sd4_dat1_out[1], false);
    memset(s->unimp_reads, 0, sizeof(s->unimp_reads));
    memset(s->unimp_writes, 0, sizeof(s->unimp_writes));
    trace_imx6_gpr_reset();
}

static void imx6_gpr_init(Object *obj)
{
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    IMX6GPRState *s = IMX6_GPR(obj);

    s->gpr0_reg_info = (RegisterInfo) {
        .data = &s->gpr0,
        .data_size = sizeof(s->gpr0),
        .access = &imx6_gpr_access[0],
        .opaque = s,
    };
    s->gpr1_reg_info = (RegisterInfo) {
        .data = &s->gpr1,
        .data_size = sizeof(s->gpr1),
        .access = &imx6_gpr_access[1],
        .opaque = s,
    };
    s->gpr2_reg_info = (RegisterInfo) {
        .data = &s->gpr2,
        .data_size = sizeof(s->gpr2),
        .access = &imx6_gpr_access[2],
        .opaque = s,
    };
    s->gpr3_reg_info = (RegisterInfo) {
        .data = &s->gpr3,
        .data_size = sizeof(s->gpr3),
        .access = &imx6_gpr_access[3],
        .opaque = s,
    };
    s->sd4_dat1_mux_reg_info = (RegisterInfo) {
        .data = &s->sd4_dat1_mux,
        .data_size = sizeof(s->sd4_dat1_mux),
        .access = &imx6_gpr_access[4],
        .opaque = s,
    };
    s->sd4_dat1_pad_ctl_reg_info = (RegisterInfo) {
        .data = &s->sd4_dat1_pad_ctl,
        .data_size = sizeof(s->sd4_dat1_pad_ctl),
        .access = &imx6_gpr_access[5],
        .opaque = s,
    };
    for (unsigned int i = 0; i < IMX6_IOMUXC_AUD4_PAD_COUNT; i++) {
        s->aud4_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->aud4_mux[i],
            .data_size = sizeof(s->aud4_mux[i]),
            .access = &imx6_aud4_mux_access[i],
            .opaque = s,
        };
        s->aud4_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->aud4_pad_ctl[i],
            .data_size = sizeof(s->aud4_pad_ctl[i]),
            .access = &imx6_aud4_pad_ctl_access[i],
            .opaque = s,
        };
        s->aud4_select_reg_info[i] = (RegisterInfo) {
            .data = &s->aud4_select[i],
            .data_size = sizeof(s->aud4_select[i]),
            .access = &imx6_aud4_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C3_PAD_COUNT; i++) {
        s->i2c3_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c3_mux[i],
            .data_size = sizeof(s->i2c3_mux[i]),
            .access = &imx6_i2c3_mux_access[i],
            .opaque = s,
        };
        s->i2c3_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c3_pad_ctl[i],
            .data_size = sizeof(s->i2c3_pad_ctl[i]),
            .access = &imx6_i2c3_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C3_SELECT_COUNT; i++) {
        s->i2c3_select_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c3_select[i],
            .data_size = sizeof(s->i2c3_select[i]),
            .access = &imx6_i2c3_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C2_PAD_COUNT; i++) {
        s->i2c2_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c2_mux[i],
            .data_size = sizeof(s->i2c2_mux[i]),
            .access = &imx6_i2c2_mux_access[i],
            .opaque = s,
        };
        s->i2c2_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c2_pad_ctl[i],
            .data_size = sizeof(s->i2c2_pad_ctl[i]),
            .access = &imx6_i2c2_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C2_SELECT_COUNT; i++) {
        s->i2c2_select_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c2_select[i],
            .data_size = sizeof(s->i2c2_select[i]),
            .access = &imx6_i2c2_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C1_PAD_COUNT; i++) {
        s->i2c1_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c1_mux[i],
            .data_size = sizeof(s->i2c1_mux[i]),
            .access = &imx6_i2c1_mux_access[i],
            .opaque = s,
        };
        s->i2c1_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c1_pad_ctl[i],
            .data_size = sizeof(s->i2c1_pad_ctl[i]),
            .access = &imx6_i2c1_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_I2C1_SELECT_COUNT; i++) {
        s->i2c1_select_reg_info[i] = (RegisterInfo) {
            .data = &s->i2c1_select[i],
            .data_size = sizeof(s->i2c1_select[i]),
            .access = &imx6_i2c1_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC2_PAD_COUNT; i++) {
        s->usdhc2_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc2_mux[i],
            .data_size = sizeof(s->usdhc2_mux[i]),
            .access = &imx6_usdhc2_mux_access[i],
            .opaque = s,
        };
        s->usdhc2_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc2_pad_ctl[i],
            .data_size = sizeof(s->usdhc2_pad_ctl[i]),
            .access = &imx6_usdhc2_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC2_SELECT_COUNT; i++) {
        s->usdhc2_select_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc2_select[i],
            .data_size = sizeof(s->usdhc2_select[i]),
            .access = &imx6_usdhc2_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC3_PAD_COUNT; i++) {
        s->usdhc3_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc3_mux[i],
            .data_size = sizeof(s->usdhc3_mux[i]),
            .access = &imx6_usdhc3_mux_access[i],
            .opaque = s,
        };
        s->usdhc3_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc3_pad_ctl[i],
            .data_size = sizeof(s->usdhc3_pad_ctl[i]),
            .access = &imx6_usdhc3_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC3_SELECT_COUNT; i++) {
        s->usdhc3_select_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc3_select[i],
            .data_size = sizeof(s->usdhc3_select[i]),
            .access = &imx6_usdhc3_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC1_PAD_COUNT; i++) {
        s->usdhc1_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc1_mux[i],
            .data_size = sizeof(s->usdhc1_mux[i]),
            .access = &imx6_usdhc1_mux_access[i],
            .opaque = s,
        };
        s->usdhc1_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc1_pad_ctl[i],
            .data_size = sizeof(s->usdhc1_pad_ctl[i]),
            .access = &imx6_usdhc1_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_USDHC1_SELECT_COUNT; i++) {
        s->usdhc1_select_reg_info[i] = (RegisterInfo) {
            .data = &s->usdhc1_select[i],
            .data_size = sizeof(s->usdhc1_select[i]),
            .access = &imx6_usdhc1_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_ENET_PAD_COUNT; i++) {
        s->enet_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->enet_mux[i],
            .data_size = sizeof(s->enet_mux[i]),
            .access = &imx6_enet_mux_access[i],
            .opaque = s,
        };
        s->enet_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->enet_pad_ctl[i],
            .data_size = sizeof(s->enet_pad_ctl[i]),
            .access = &imx6_enet_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_ENET_SELECT_COUNT; i++) {
        s->enet_select_reg_info[i] = (RegisterInfo) {
            .data = &s->enet_select[i],
            .data_size = sizeof(s->enet_select[i]),
            .access = &imx6_enet_select_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_CSI0_PAD_COUNT; i++) {
        s->csi0_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->csi0_mux[i],
            .data_size = sizeof(s->csi0_mux[i]),
            .access = &imx6_csi0_mux_access[i],
            .opaque = s,
        };
        s->csi0_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->csi0_pad_ctl[i],
            .data_size = sizeof(s->csi0_pad_ctl[i]),
            .access = &imx6_csi0_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_TOUCH_GPIO_COUNT; i++) {
        s->touch_gpio_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->touch_gpio_mux[i],
            .data_size = sizeof(s->touch_gpio_mux[i]),
            .access = &imx6_touch_gpio_mux_access[i],
            .opaque = s,
        };
        s->touch_gpio_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->touch_gpio_pad_ctl[i],
            .data_size = sizeof(s->touch_gpio_pad_ctl[i]),
            .access = &imx6_touch_gpio_pad_ctl_access[i],
            .opaque = s,
        };
    }
    for (unsigned int i = 0; i < IMX6_IOMUXC_UART3_PAD_COUNT; i++) {
        s->uart3_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->uart3_mux[i],
            .data_size = sizeof(s->uart3_mux[i]),
            .access = &imx6_uart3_mux_access[i],
            .opaque = s,
        };
        s->uart3_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->uart3_pad_ctl[i],
            .data_size = sizeof(s->uart3_pad_ctl[i]),
            .access = &imx6_uart3_pad_ctl_access[i],
            .opaque = s,
        };
    }
    s->uart3_rx_select_reg_info[0] = (RegisterInfo) {
        .data = &s->uart3_rx_select[0],
        .data_size = sizeof(s->uart3_rx_select[0]),
        .access = &imx6_uart3_rx_select_access[0],
        .opaque = s,
    };
    for (unsigned int i = 0; i < IMX6_IOMUXC_UART4_PAD_COUNT; i++) {
        s->uart4_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->uart4_mux[i],
            .data_size = sizeof(s->uart4_mux[i]),
            .access = &imx6_uart4_mux_access[i],
            .opaque = s,
        };
        s->uart4_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->uart4_pad_ctl[i],
            .data_size = sizeof(s->uart4_pad_ctl[i]),
            .access = &imx6_uart4_pad_ctl_access[i],
            .opaque = s,
        };
    }
    s->uart4_rx_select_reg_info[0] = (RegisterInfo) {
        .data = &s->uart4_rx_select[0],
        .data_size = sizeof(s->uart4_rx_select[0]),
        .access = &imx6_uart4_rx_select_access[0],
        .opaque = s,
    };
    for (unsigned int i = 0; i < IMX6_IOMUXC_HOG_PIN_COUNT; i++) {
        s->hog_mux_reg_info[i] = (RegisterInfo) {
            .data = &s->hog_mux[i],
            .data_size = sizeof(s->hog_mux[i]),
            .access = &imx6_hog_mux_access[i],
            .opaque = s,
        };
        s->hog_pad_ctl_reg_info[i] = (RegisterInfo) {
            .data = &s->hog_pad_ctl[i],
            .data_size = sizeof(s->hog_pad_ctl[i]),
            .access = &imx6_hog_pad_ctl_access[i],
            .opaque = s,
        };
    }

    qdev_init_gpio_in_named(DEVICE(obj), imx6_gpr_pwm3_input, "pwm3", 1);
    qdev_init_gpio_out_named(DEVICE(obj), s->sd4_dat1_out, "sd4-dat1", 2);

    memory_region_init_io(&s->mmio, obj, &imx6_gpr_ops, s,
                          TYPE_IMX6_GPR, FSL_IMX6_IOMUXC_SIZE);
    sysbus_init_mmio(sbd, &s->mmio);
}

static int imx6_gpr_post_load(void *opaque, int version_id)
{
    IMX6GPRState *s = opaque;
    unsigned int i;

    /* Restore the mux and PWM source, then recompute the derived route. */
    if (version_id < 2) {
        s->sd4_dat1_mux = IMX6_IOMUXC_SD4_DAT1_RESET;
        s->pwm3_level = false;
    }
    if (version_id < 3) {
        s->sd4_dat1_pad_ctl = IMX6_IOMUXC_SD4_DAT1_PAD_CTL_RESET;
    }
    if (version_id < 4) {
        s->gpr0 = 0;
        s->gpr1 = IMX6_GPR1_RESET;
    }
    if (version_id < 5) {
        for (i = 0; i < IMX6_IOMUXC_AUD4_PAD_COUNT; i++) {
            s->aud4_mux[i] = IMX6_IOMUXC_AUD4_MUX_RESET;
            s->aud4_pad_ctl[i] = IMX6_IOMUXC_AUD4_PAD_CTL_RESET;
            s->aud4_select[i] = 0;
        }
    }
    if (version_id < 6) {
        for (i = 0; i < IMX6_IOMUXC_I2C3_PAD_COUNT; i++) {
            s->i2c3_mux[i] = IMX6_IOMUXC_I2C3_MUX_RESET;
            s->i2c3_pad_ctl[i] = IMX6_IOMUXC_I2C3_PAD_CTL_RESET;
        }
        for (i = 0; i < IMX6_IOMUXC_I2C3_SELECT_COUNT; i++) {
            s->i2c3_select[i] = 0;
        }
    }
    if (version_id < 7) {
        for (i = 0; i < IMX6_IOMUXC_TOUCH_GPIO_COUNT; i++) {
            s->touch_gpio_mux[i] = IMX6_IOMUXC_TOUCH_GPIO_MUX_RESET;
            s->touch_gpio_pad_ctl[i] =
                IMX6_IOMUXC_TOUCH_GPIO_PAD_CTL_RESET;
        }
    }
    if (version_id < 8) {
        for (i = 0; i < IMX6_IOMUXC_I2C2_PAD_COUNT; i++) {
            s->i2c2_mux[i] = IMX6_IOMUXC_I2C2_MUX_RESET;
            s->i2c2_pad_ctl[i] = IMX6_IOMUXC_I2C2_PAD_CTL_RESET;
        }
        for (i = 0; i < IMX6_IOMUXC_I2C2_SELECT_COUNT; i++) {
            s->i2c2_select[i] = 0;
        }
    }
    if (version_id < 9) {
        for (i = 0; i < IMX6_IOMUXC_I2C1_PAD_COUNT; i++) {
            s->i2c1_mux[i] = IMX6_IOMUXC_I2C1_MUX_RESET;
            s->i2c1_pad_ctl[i] = IMX6_IOMUXC_I2C1_PAD_CTL_RESET;
        }
        for (i = 0; i < IMX6_IOMUXC_I2C1_SELECT_COUNT; i++) {
            s->i2c1_select[i] = 0;
        }
    }
    if (version_id < 10) {
        for (i = 0; i < IMX6_IOMUXC_USDHC2_PAD_COUNT; i++) {
            s->usdhc2_mux[i] = IMX6_IOMUXC_USDHC2_MUX_RESET;
            s->usdhc2_pad_ctl[i] = IMX6_IOMUXC_USDHC2_PAD_CTL_RESET;
        }
        for (i = 0; i < IMX6_IOMUXC_USDHC2_SELECT_COUNT; i++) {
            s->usdhc2_select[i] = 0;
        }
    }
    if (version_id < 11) {
        for (i = 0; i < IMX6_IOMUXC_USDHC3_PAD_COUNT; i++) {
            s->usdhc3_mux[i] = IMX6_IOMUXC_USDHC3_MUX_RESET;
            s->usdhc3_pad_ctl[i] = IMX6_IOMUXC_USDHC3_PAD_CTL_RESET;
        }
        for (i = 0; i < IMX6_IOMUXC_USDHC3_SELECT_COUNT; i++) {
            s->usdhc3_select[i] = 0;
        }
    }
    if (version_id < 12) {
        for (i = 0; i < IMX6_IOMUXC_USDHC1_PAD_COUNT; i++) {
            s->usdhc1_mux[i] = IMX6_IOMUXC_USDHC1_MUX_RESET;
            s->usdhc1_pad_ctl[i] = IMX6_IOMUXC_USDHC1_PAD_CTL_RESET;
        }
        for (i = 0; i < IMX6_IOMUXC_USDHC1_SELECT_COUNT; i++) {
            s->usdhc1_select[i] = 0;
        }
    }
    if (version_id < 13) {
        for (i = 0; i < IMX6_IOMUXC_ENET_PAD_COUNT; i++) {
            s->enet_mux[i] = IMX6_IOMUXC_ENET_MUX_RESET;
            s->enet_pad_ctl[i] = IMX6_IOMUXC_ENET_PAD_CTL_RESET;
        }
        for (i = 0; i < IMX6_IOMUXC_ENET_SELECT_COUNT; i++) {
            s->enet_select[i] = 0;
        }
    }
    if (version_id < 14) {
        for (i = 0; i < IMX6_IOMUXC_CSI0_PAD_COUNT; i++) {
            s->csi0_mux[i] = IMX6_IOMUXC_CSI0_MUX_RESET;
            s->csi0_pad_ctl[i] = IMX6_IOMUXC_CSI0_PAD_CTL_RESET;
        }
    }
    if (version_id < 15) {
        for (i = 0; i < IMX6_IOMUXC_UART3_PAD_COUNT; i++) {
            s->uart3_mux[i] = IMX6_IOMUXC_UART_MUX_RESET;
            s->uart3_pad_ctl[i] = IMX6_IOMUXC_UART_PAD_CTL_RESET;
        }
        s->uart3_rx_select[0] = 0;
        for (i = 0; i < IMX6_IOMUXC_UART4_PAD_COUNT; i++) {
            s->uart4_mux[i] = IMX6_IOMUXC_UART_MUX_RESET;
            s->uart4_pad_ctl[i] = IMX6_IOMUXC_UART_PAD_CTL_RESET;
        }
        s->uart4_rx_select[0] = 0;
    }
    if (version_id < 16) {
        for (i = 0; i < IMX6_IOMUXC_HOG_PIN_COUNT; i++) {
            s->hog_mux[i] = IMX6_IOMUXC_UART_MUX_RESET;
            s->hog_pad_ctl[i] = IMX6_IOMUXC_UART_PAD_CTL_RESET;
        }
    }
    s->sd4_dat1_enabled = false;
    s->sd4_dat1_level = false;
    imx6_gpr_update_sd4_dat1(s);
    return 0;
}

static const VMStateDescription vmstate_imx6_gpr = {
    .name = TYPE_IMX6_GPR,
    .version_id = 16,
    .minimum_version_id = 1,
    .post_load = imx6_gpr_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(gpr2, IMX6GPRState),
        VMSTATE_UINT32(gpr3, IMX6GPRState),
        VMSTATE_UINT32_V(gpr0, IMX6GPRState, 4),
        VMSTATE_UINT32_V(gpr1, IMX6GPRState, 4),
        VMSTATE_UINT32_V(sd4_dat1_mux, IMX6GPRState, 2),
        VMSTATE_BOOL_V(pwm3_level, IMX6GPRState, 2),
        VMSTATE_UINT32_V(sd4_dat1_pad_ctl, IMX6GPRState, 3),
        VMSTATE_UINT32_ARRAY_V(aud4_mux, IMX6GPRState,
                               IMX6_IOMUXC_AUD4_PAD_COUNT, 5),
        VMSTATE_UINT32_ARRAY_V(aud4_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_AUD4_PAD_COUNT, 5),
        VMSTATE_UINT32_ARRAY_V(aud4_select, IMX6GPRState,
                               IMX6_IOMUXC_AUD4_PAD_COUNT, 5),
        VMSTATE_UINT32_ARRAY_V(i2c3_mux, IMX6GPRState,
                               IMX6_IOMUXC_I2C3_PAD_COUNT, 6),
        VMSTATE_UINT32_ARRAY_V(i2c3_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_I2C3_PAD_COUNT, 6),
        VMSTATE_UINT32_ARRAY_V(i2c3_select, IMX6GPRState,
                               IMX6_IOMUXC_I2C3_SELECT_COUNT, 6),
        VMSTATE_UINT32_ARRAY_V(touch_gpio_mux, IMX6GPRState,
                               IMX6_IOMUXC_TOUCH_GPIO_COUNT, 7),
        VMSTATE_UINT32_ARRAY_V(touch_gpio_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_TOUCH_GPIO_COUNT, 7),
        VMSTATE_UINT32_ARRAY_V(i2c2_mux, IMX6GPRState,
                               IMX6_IOMUXC_I2C2_PAD_COUNT, 8),
        VMSTATE_UINT32_ARRAY_V(i2c2_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_I2C2_PAD_COUNT, 8),
        VMSTATE_UINT32_ARRAY_V(i2c2_select, IMX6GPRState,
                               IMX6_IOMUXC_I2C2_SELECT_COUNT, 8),
        VMSTATE_UINT32_ARRAY_V(i2c1_mux, IMX6GPRState,
                               IMX6_IOMUXC_I2C1_PAD_COUNT, 9),
        VMSTATE_UINT32_ARRAY_V(i2c1_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_I2C1_PAD_COUNT, 9),
        VMSTATE_UINT32_ARRAY_V(i2c1_select, IMX6GPRState,
                               IMX6_IOMUXC_I2C1_SELECT_COUNT, 9),
        VMSTATE_UINT32_ARRAY_V(usdhc2_mux, IMX6GPRState,
                               IMX6_IOMUXC_USDHC2_PAD_COUNT, 10),
        VMSTATE_UINT32_ARRAY_V(usdhc2_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_USDHC2_PAD_COUNT, 10),
        VMSTATE_UINT32_ARRAY_V(usdhc2_select, IMX6GPRState,
                               IMX6_IOMUXC_USDHC2_SELECT_COUNT, 10),
        VMSTATE_UINT32_ARRAY_V(usdhc3_mux, IMX6GPRState,
                               IMX6_IOMUXC_USDHC3_PAD_COUNT, 11),
        VMSTATE_UINT32_ARRAY_V(usdhc3_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_USDHC3_PAD_COUNT, 11),
        VMSTATE_UINT32_ARRAY_V(usdhc3_select, IMX6GPRState,
                               IMX6_IOMUXC_USDHC3_SELECT_COUNT, 11),
        VMSTATE_UINT32_ARRAY_V(usdhc1_mux, IMX6GPRState,
                               IMX6_IOMUXC_USDHC1_PAD_COUNT, 12),
        VMSTATE_UINT32_ARRAY_V(usdhc1_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_USDHC1_PAD_COUNT, 12),
        VMSTATE_UINT32_ARRAY_V(usdhc1_select, IMX6GPRState,
                               IMX6_IOMUXC_USDHC1_SELECT_COUNT, 12),
        VMSTATE_UINT32_ARRAY_V(enet_mux, IMX6GPRState,
                               IMX6_IOMUXC_ENET_PAD_COUNT, 13),
        VMSTATE_UINT32_ARRAY_V(enet_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_ENET_PAD_COUNT, 13),
        VMSTATE_UINT32_ARRAY_V(enet_select, IMX6GPRState,
                               IMX6_IOMUXC_ENET_SELECT_COUNT, 13),
        VMSTATE_UINT32_ARRAY_V(csi0_mux, IMX6GPRState,
                               IMX6_IOMUXC_CSI0_PAD_COUNT, 14),
        VMSTATE_UINT32_ARRAY_V(csi0_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_CSI0_PAD_COUNT, 14),
        VMSTATE_UINT32_ARRAY_V(uart3_mux, IMX6GPRState,
                               IMX6_IOMUXC_UART3_PAD_COUNT, 15),
        VMSTATE_UINT32_ARRAY_V(uart3_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_UART3_PAD_COUNT, 15),
        VMSTATE_UINT32_ARRAY_V(uart3_rx_select, IMX6GPRState,
                               IMX6_IOMUXC_UART_RX_SELECT_COUNT, 15),
        VMSTATE_UINT32_ARRAY_V(uart4_mux, IMX6GPRState,
                               IMX6_IOMUXC_UART4_PAD_COUNT, 15),
        VMSTATE_UINT32_ARRAY_V(uart4_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_UART4_PAD_COUNT, 15),
        VMSTATE_UINT32_ARRAY_V(uart4_rx_select, IMX6GPRState,
                               IMX6_IOMUXC_UART_RX_SELECT_COUNT, 15),
        VMSTATE_UINT32_ARRAY_V(hog_mux, IMX6GPRState,
                               IMX6_IOMUXC_HOG_PIN_COUNT, 16),
        VMSTATE_UINT32_ARRAY_V(hog_pad_ctl, IMX6GPRState,
                               IMX6_IOMUXC_HOG_PIN_COUNT, 16),
        VMSTATE_END_OF_LIST()
    },
};

static void imx6_gpr_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, imx6_gpr_reset);
    dc->vmsd = &vmstate_imx6_gpr;
    dc->desc = "i.MX6 IOMUXC GPR and captured pad controls (partial)";
}

static const TypeInfo imx6_gpr_type_info = {
    .name = TYPE_IMX6_GPR,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IMX6GPRState),
    .instance_init = imx6_gpr_init,
    .class_init = imx6_gpr_class_init,
};

static void imx6_gpr_register_types(void)
{
    type_register_static(&imx6_gpr_type_info);
}

type_init(imx6_gpr_register_types)
