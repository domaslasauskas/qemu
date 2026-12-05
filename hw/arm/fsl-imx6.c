/*
 * Copyright (c) 2015 Jean-Christophe Dubois <jcd@tribudubois.net>
 *
 * i.MX6 SOC emulation.
 *
 * Based on hw/arm/fsl-imx31.c
 *
 *  This program is free software; you can redistribute it and/or modify it
 *  under the terms of the GNU General Public License as published by the
 *  Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful, but WITHOUT
 *  ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 *  FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
 *  for more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with this program; if not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/arm/fsl-imx6.h"
#include "hw/net/mii.h"
#include "hw/misc/unimp.h"
#include "hw/usb/imx-usb-phy.h"
#include "hw/core/boards.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "migration/vmstate.h"
#include "system/system.h"
#include "chardev/char.h"
#include "qemu/error-report.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "target/arm/cpu-qom.h"

#define IMX6_ESDHC_CAPABILITIES     0x057834b4
#define FSL_IMX6_SDMA_EVENT_SSI1_RX0 37
#define FSL_IMX6_SDMA_EVENT_SSI1_TX0 38
#define FSL_IMX6_ANATOP_PLL3_CTRL 0x010
#define FSL_IMX6_ANATOP_PLL7_CTRL 0x020
#define FSL_IMX6_ANATOP_USB_PLL_POWER (1U << 12)
#define FSL_IMX6_ANATOP_USB_PLL_WRITABLE 0x0001f043

#define NAME_SIZE 20

static bool fsl_imx6_anatop_first_unimp_access(FslIMX6State *s,
                                               hwaddr offset, bool is_write)
{
    uint64_t *accesses = is_write ? s->anatop_unimp_writes :
                                    s->anatop_unimp_reads;
    unsigned int reg = offset / sizeof(uint32_t);
    uint64_t mask = 1ULL << (reg % 64);

    if (accesses[reg / 64] & mask) {
        return false;
    }
    accesses[reg / 64] |= mask;
    return true;
}

static uint32_t fsl_imx6_anatop_pll_read(uint32_t value)
{
    if (!(value & FSL_IMX6_ANATOP_PLL_POWERDOWN)) {
        value |= FSL_IMX6_ANATOP_PLL_LOCK;
    }
    return value;
}

static void fsl_imx6_anatop_pll_write(uint32_t *reg, uint32_t value)
{
    /* LOCK is read-only; a powered PLL locks immediately in this model. */
    *reg = value & ~FSL_IMX6_ANATOP_PLL_LOCK;
}

static uint32_t fsl_imx6_anatop_usb_pll_read(uint32_t value)
{
    /* USB PLL POWER is active-high; LOCK is modeled immediately on power-up. */
    value &= ~FSL_IMX6_ANATOP_PLL_LOCK;
    if (value & FSL_IMX6_ANATOP_USB_PLL_POWER) {
        value |= FSL_IMX6_ANATOP_PLL_LOCK;
    }
    return value;
}

static void fsl_imx6_anatop_usb_pll_write(uint32_t *reg, uint32_t value)
{
    /* Preserve documented writable fields; LOCK and reserved bits read zero. */
    *reg = value & FSL_IMX6_ANATOP_USB_PLL_WRITABLE;
}

static uint64_t fsl_imx6_anatop_read(void *opaque, hwaddr offset,
                                    unsigned size)
{
    FslIMX6State *s = opaque;
    uint64_t value;

    if (offset == FSL_IMX6_ANATOP_DIGPROG && size == 4) {
        return s->anatop_digprog;
    }
    if (offset == FSL_IMX6_ANATOP_PLL1_CTRL && size == 4) {
        return fsl_imx6_anatop_pll_read(s->anatop_pll1_ctrl);
    }
    if (offset == FSL_IMX6_ANATOP_PLL2_CTRL && size == 4) {
        return fsl_imx6_anatop_pll_read(s->anatop_pll2_ctrl);
    }
    if ((offset == FSL_IMX6_ANATOP_PLL3_CTRL ||
         offset == FSL_IMX6_ANATOP_PLL7_CTRL) && size == 4) {
        if (memory_region_dispatch_read(&s->ccm.ioanalog, offset, &value,
                                        size_memop(size) | MO_LE,
                                        MEMTXATTRS_UNSPECIFIED) == MEMTX_OK) {
            return fsl_imx6_anatop_usb_pll_read(value);
        }
    }
    /* The ANATOP window overlays the CCM's analog register bank. */
    if (size == 4 && offset < CCM_ANALOG_MAX * sizeof(uint32_t) &&
            memory_region_dispatch_read(&s->ccm.ioanalog, offset, &value,
                                        size_memop(size) | MO_LE,
                                        MEMTXATTRS_UNSPECIFIED) == MEMTX_OK) {
        return value;
    }

    if (fsl_imx6_anatop_first_unimp_access(s, offset, false)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented read at offset 0x%" HWADDR_PRIx
                      " size %u\n", __func__, offset, size);
    }
    return 0;
}

static void fsl_imx6_anatop_write(void *opaque, hwaddr offset, uint64_t value,
                                  unsigned size)
{
    FslIMX6State *s = opaque;

    if (offset == FSL_IMX6_ANATOP_PLL2_CTRL && size == 4) {
        fsl_imx6_anatop_pll_write(&s->anatop_pll2_ctrl, value);
        memory_region_dispatch_write(&s->ccm.ioanalog, offset,
                                     value & ~FSL_IMX6_ANATOP_PLL_LOCK,
                                     size_memop(size) | MO_LE,
                                     MEMTXATTRS_UNSPECIFIED);
        return;
    }
    if (offset == FSL_IMX6_ANATOP_PLL1_CTRL && size == 4) {
        fsl_imx6_anatop_pll_write(&s->anatop_pll1_ctrl, value);
        return;
    }
    if (offset == FSL_IMX6_ANATOP_PLL3_CTRL && size == 4) {
        uint32_t pll = value & FSL_IMX6_ANATOP_USB_PLL_WRITABLE;

        fsl_imx6_anatop_usb_pll_write(&pll, value);
        memory_region_dispatch_write(&s->ccm.ioanalog, offset,
                                     pll,
                                     size_memop(size) | MO_LE,
                                     MEMTXATTRS_UNSPECIFIED);
        return;
    }
    if (offset == FSL_IMX6_ANATOP_PLL7_CTRL && size == 4) {
        uint32_t pll = value & FSL_IMX6_ANATOP_USB_PLL_WRITABLE;

        fsl_imx6_anatop_usb_pll_write(&pll, value);
        memory_region_dispatch_write(&s->ccm.ioanalog, offset,
                                     pll,
                                     size_memop(size) | MO_LE,
                                     MEMTXATTRS_UNSPECIFIED);
        return;
    }
    /* Forward the remaining analog registers to the shared CCM model. */
    if (size == 4 && offset < CCM_ANALOG_MAX * sizeof(uint32_t)) {
        memory_region_dispatch_write(&s->ccm.ioanalog, offset, value,
                                     size_memop(size) | MO_LE,
                                     MEMTXATTRS_UNSPECIFIED);
        return;
    }
    if (fsl_imx6_anatop_first_unimp_access(s, offset, true)) {
        qemu_log_mask(LOG_UNIMP,
                      "%s: unimplemented write at offset 0x%" HWADDR_PRIx
                      " size %u value 0x%" PRIx64 "\n", __func__, offset,
                      size, value);
    }
}

static const MemoryRegionOps fsl_imx6_anatop_ops = {
    .read = fsl_imx6_anatop_read,
    .write = fsl_imx6_anatop_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void fsl_imx6_init(Object *obj)
{
    FslIMX6State *s = FSL_IMX6(obj);
    char name[NAME_SIZE];
    int i;

    /* Direct Linux boot starts with the bootloader-configured PLLs locked. */
    s->anatop_pll1_ctrl = FSL_IMX6_ANATOP_PLL1_DIV_SELECT;
    s->anatop_pll2_ctrl = FSL_IMX6_ANATOP_PLL2_DIV_SELECT;

    object_initialize_child(obj, "a9mpcore", &s->a9mpcore, TYPE_A9MPCORE_PRIV);

    object_initialize_child(obj, "ccm", &s->ccm, TYPE_IMX6_CCM);

    object_initialize_child(obj, "src", &s->src, TYPE_IMX6_SRC);
    s->ipu1 = IMX6_IPU(qdev_new(TYPE_IMX6_IPU));
    object_property_add_child(obj, "ipu1", OBJECT(s->ipu1));
    object_unref(OBJECT(s->ipu1));

    s->ssi1 = IMX6_SSI(qdev_new(TYPE_IMX6_SSI));
    object_property_add_child(obj, "ssi1", OBJECT(s->ssi1));
    object_unref(OBJECT(s->ssi1));

    s->audmux = IMX6_AUDMUX(qdev_new(TYPE_IMX6_AUDMUX));
    object_property_add_child(obj, "audmux", OBJECT(s->audmux));
    object_unref(OBJECT(s->audmux));

    s->asrc = IMX6_ASRC(qdev_new(TYPE_IMX6_ASRC));
    object_property_add_child(obj, "asrc", OBJECT(s->asrc));
    object_unref(OBJECT(s->asrc));

    s->sdma = IMX6_SDMA(qdev_new(TYPE_IMX6_SDMA));
    object_property_add_child(obj, "sdma", OBJECT(s->sdma));
    object_unref(OBJECT(s->sdma));

    s->gpc = IMX6_GPC(qdev_new(TYPE_IMX6_GPC));
    object_property_add_child(obj, "gpc", OBJECT(s->gpc));
    object_unref(OBJECT(s->gpc));

    s->mmdc = IMX6_MMDC(qdev_new(TYPE_IMX6_MMDC));
    object_property_add_child(obj, "mmdc", OBJECT(s->mmdc));
    object_unref(OBJECT(s->mmdc));

    s->iomuxc_gpr = IMX6_GPR(qdev_new(TYPE_IMX6_GPR));
    object_property_add_child(obj, "iomuxc-gpr", OBJECT(s->iomuxc_gpr));
    object_unref(OBJECT(s->iomuxc_gpr));

    object_initialize_child(obj, "snvs", &s->snvs, TYPE_IMX7_SNVS);

    for (i = 0; i < FSL_IMX6_NUM_UARTS; i++) {
        snprintf(name, NAME_SIZE, "uart%d", i + 1);
        object_initialize_child(obj, name, &s->uart[i], TYPE_IMX_SERIAL);
    }

    object_initialize_child(obj, "gpt", &s->gpt, TYPE_IMX6_GPT);

    for (i = 0; i < FSL_IMX6_NUM_EPITS; i++) {
        snprintf(name, NAME_SIZE, "epit%d", i + 1);
        object_initialize_child(obj, name, &s->epit[i], TYPE_IMX_EPIT);
    }

    for (i = 0; i < FSL_IMX6_NUM_PWMS; i++) {
        snprintf(name, NAME_SIZE, "pwm%d", i + 1);
        object_initialize_child(obj, name, &s->pwm[i], TYPE_IMX6_PWM);
    }

    for (i = 0; i < FSL_IMX6_NUM_I2CS; i++) {
        snprintf(name, NAME_SIZE, "i2c%d", i + 1);
        object_initialize_child(obj, name, &s->i2c[i], TYPE_IMX_I2C);
    }

    for (i = 0; i < FSL_IMX6_NUM_GPIOS; i++) {
        snprintf(name, NAME_SIZE, "gpio%d", i + 1);
        object_initialize_child(obj, name, &s->gpio[i], TYPE_IMX_GPIO);
    }

    for (i = 0; i < FSL_IMX6_NUM_USDHCS; i++) {
        snprintf(name, NAME_SIZE, "sdhc%d", i + 1);
        object_initialize_child(obj, name, &s->usdhc[i], TYPE_IMX_USDHC);
    }

    for (i = 0; i < FSL_IMX6_NUM_USB_PHYS; i++) {
        snprintf(name, NAME_SIZE, "usbphy%d", i);
        object_initialize_child(obj, name, &s->usbphy[i], TYPE_IMX_USBPHY);
    }
    for (i = 0; i < FSL_IMX6_NUM_USBS; i++) {
        snprintf(name, NAME_SIZE, "usb%d", i);
        object_initialize_child(obj, name, &s->usb[i], TYPE_CHIPIDEA);
    }

    for (i = 0; i < FSL_IMX6_NUM_ECSPIS; i++) {
        snprintf(name, NAME_SIZE, "spi%d", i + 1);
        object_initialize_child(obj, name, &s->spi[i], TYPE_IMX_SPI);
    }
    for (i = 0; i < FSL_IMX6_NUM_CANS; i++) {
        snprintf(name, NAME_SIZE, "flexcan%d", i + 1);
        object_initialize_child(obj, name, &s->flexcan[i], TYPE_CAN_FLEXCAN2);
    }
    for (i = 0; i < FSL_IMX6_NUM_WDTS; i++) {
        snprintf(name, NAME_SIZE, "wdt%d", i);
        object_initialize_child(obj, name, &s->wdt[i], TYPE_IMX2_WDT);
    }


    object_initialize_child(obj, "eth", &s->eth, TYPE_IMX_ENET);

    object_initialize_child(obj, "pcie", &s->pcie, TYPE_DESIGNWARE_PCIE_HOST);
    object_initialize_child(obj, "pcie4-msi-irq", &s->pcie4_msi_irq,
                            TYPE_OR_IRQ);
}

static void fsl_imx6_reset(DeviceState *dev)
{
    FslIMX6State *s = FSL_IMX6(dev);

    /* Direct Linux boot starts with the bootloader-configured PLLs locked. */
    s->anatop_pll1_ctrl = FSL_IMX6_ANATOP_PLL1_DIV_SELECT;
    s->anatop_pll2_ctrl = FSL_IMX6_ANATOP_PLL2_DIV_SELECT;
}

static const VMStateDescription vmstate_fsl_imx6 = {
    .name = TYPE_FSL_IMX6,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT32(anatop_pll1_ctrl, FslIMX6State),
        VMSTATE_UINT32(anatop_pll2_ctrl, FslIMX6State),
        VMSTATE_END_OF_LIST()
    },
};

static void fsl_imx6_realize(DeviceState *dev, Error **errp)
{
    MachineState *ms = MACHINE(qdev_get_machine());
    FslIMX6State *s = FSL_IMX6(dev);
    uint16_t i;
    qemu_irq irq;
    unsigned int smp_cpus = ms->smp.cpus;
    DeviceState *mpcore = DEVICE(&s->a9mpcore);
    DeviceState *gic;
    char name[NAME_SIZE];

    if (smp_cpus > FSL_IMX6_NUM_CPUS) {
        error_setg(errp, "%s: Only %d CPUs are supported (%d requested)",
                   TYPE_FSL_IMX6, FSL_IMX6_NUM_CPUS, smp_cpus);
        return;
    }

    for (i = 0; i < smp_cpus; i++) {
        snprintf(name, NAME_SIZE, "cpu%d", i);
        object_initialize_child(OBJECT(dev), name, &s->cpu[i],
                                ARM_CPU_TYPE_NAME("cortex-a9"));
    }

    for (i = 0; i < smp_cpus; i++) {

        /* On uniprocessor, the CBAR is set to 0 */
        if (smp_cpus > 1) {
            object_property_set_int(OBJECT(&s->cpu[i]), "reset-cbar",
                                    FSL_IMX6_A9MPCORE_ADDR, &error_abort);
        }

        /* All CPU but CPU 0 start in power off mode */
        if (i) {
            object_property_set_bool(OBJECT(&s->cpu[i]), "start-powered-off",
                                     true, &error_abort);
        }

        if (!qdev_realize(DEVICE(&s->cpu[i]), NULL, errp)) {
            return;
        }
    }

    object_property_set_int(OBJECT(mpcore), "num-cpu", smp_cpus, &error_abort);

    object_property_set_int(OBJECT(mpcore), "num-irq",
                            FSL_IMX6_MAX_IRQ + GIC_INTERNAL, &error_abort);

    if (!sysbus_realize(SYS_BUS_DEVICE(mpcore), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(mpcore), 0, FSL_IMX6_A9MPCORE_ADDR);

    gic = mpcore;
    for (i = 0; i < smp_cpus; i++) {
        sysbus_connect_irq(SYS_BUS_DEVICE(gic), i,
                           qdev_get_gpio_in(DEVICE(&s->cpu[i]), ARM_CPU_IRQ));
        sysbus_connect_irq(SYS_BUS_DEVICE(gic), i + smp_cpus,
                           qdev_get_gpio_in(DEVICE(&s->cpu[i]), ARM_CPU_FIQ));
    }

    /* L2 cache controller */
    sysbus_create_simple("l2x0", FSL_IMX6_PL310_ADDR, NULL);

    if (!sysbus_realize(SYS_BUS_DEVICE(&s->ccm), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->ccm), 0, FSL_IMX6_CCM_ADDR);
    qdev_connect_clock_in(DEVICE(s->ipu1), "di0", s->ccm.ipu1_di0_clk);
    qdev_connect_clock_in(DEVICE(s->ssi1), "ssi1", s->ccm.ssi1_clk);

    if (!sysbus_realize(SYS_BUS_DEVICE(&s->src), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->src), 0, FSL_IMX6_SRC_ADDR);

    if (!sysbus_realize(SYS_BUS_DEVICE(s->ssi1), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->ssi1), 0, FSL_IMX6_SSI1_ADDR);
    sysbus_connect_irq(SYS_BUS_DEVICE(s->ssi1), 0,
                       qdev_get_gpio_in(gic, FSL_IMX6_SSI1_IRQ));

    if (!sysbus_realize(SYS_BUS_DEVICE(s->audmux), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->audmux), 0, FSL_IMX6_AUDMUX_ADDR);

    if (!sysbus_realize(SYS_BUS_DEVICE(s->asrc), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->asrc), 0, FSL_IMX6_ASRC_ADDR);
    sysbus_connect_irq(SYS_BUS_DEVICE(s->asrc), 0,
                       qdev_get_gpio_in(gic, FSL_IMX6_ASRC_IRQ));

    if (!sysbus_realize(SYS_BUS_DEVICE(s->sdma), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->sdma), 0, FSL_IMX6_SDMA_ADDR);
    sysbus_connect_irq(SYS_BUS_DEVICE(s->sdma), 0,
                       qdev_get_gpio_in(gic, FSL_IMX6_SDMA_IRQ));

    qdev_connect_gpio_out_named(
        DEVICE(s->ssi1), "rx0-dma-req", 0,
        qdev_get_gpio_in_named(DEVICE(s->sdma), "event",
                               FSL_IMX6_SDMA_EVENT_SSI1_RX0));
    qdev_connect_gpio_out_named(
        DEVICE(s->ssi1), "tx0-dma-req", 0,
        qdev_get_gpio_in_named(DEVICE(s->sdma), "event",
                               FSL_IMX6_SDMA_EVENT_SSI1_TX0));

    if (!sysbus_realize(SYS_BUS_DEVICE(s->gpc), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->gpc), 0, FSL_IMX6_GPC_ADDR);

    if (!sysbus_realize(SYS_BUS_DEVICE(s->mmdc), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->mmdc), 0, FSL_IMX6_MMDC0_ADDR);

    if (!sysbus_realize(SYS_BUS_DEVICE(s->iomuxc_gpr), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->iomuxc_gpr), 0,
                    FSL_IMX6_IOMUXC_ADDR);

    if (!sysbus_realize(SYS_BUS_DEVICE(s->ipu1), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(s->ipu1), 0, FSL_IMX6_IPU_1_ADDR);
    sysbus_connect_irq(SYS_BUS_DEVICE(s->ipu1), 0,
                       qdev_get_gpio_in(gic, FSL_IMX6_IPU1_SYNC_IRQ));
    sysbus_connect_irq(SYS_BUS_DEVICE(s->ipu1), 1,
                       qdev_get_gpio_in(gic, FSL_IMX6_IPU1_ERROR_IRQ));

    /* Initialize all UARTs */
    for (i = 0; i < FSL_IMX6_NUM_UARTS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq;
        } serial_table[FSL_IMX6_NUM_UARTS] = {
            { FSL_IMX6_UART1_ADDR, FSL_IMX6_UART1_IRQ },
            { FSL_IMX6_UART2_ADDR, FSL_IMX6_UART2_IRQ },
            { FSL_IMX6_UART3_ADDR, FSL_IMX6_UART3_IRQ },
            { FSL_IMX6_UART4_ADDR, FSL_IMX6_UART4_IRQ },
            { FSL_IMX6_UART5_ADDR, FSL_IMX6_UART5_IRQ },
        };

        qdev_prop_set_chr(DEVICE(&s->uart[i]), "chardev", serial_hd(i));

        if (!sysbus_realize(SYS_BUS_DEVICE(&s->uart[i]), errp)) {
            return;
        }

        sysbus_mmio_map(SYS_BUS_DEVICE(&s->uart[i]), 0, serial_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->uart[i]), 0,
                           qdev_get_gpio_in(gic, serial_table[i].irq));
    }

    object_property_set_link(OBJECT(&s->gpt), "clock-control-module",
                             OBJECT(&s->ccm), &error_abort);

    if (!sysbus_realize(SYS_BUS_DEVICE(&s->gpt), errp)) {
        return;
    }

    sysbus_mmio_map(SYS_BUS_DEVICE(&s->gpt), 0, FSL_IMX6_GPT_ADDR);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->gpt), 0,
                       qdev_get_gpio_in(gic, FSL_IMX6_GPT_IRQ));

    /* Initialize all EPIT timers */
    for (i = 0; i < FSL_IMX6_NUM_EPITS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq;
        } epit_table[FSL_IMX6_NUM_EPITS] = {
            { FSL_IMX6_EPIT1_ADDR, FSL_IMX6_EPIT1_IRQ },
            { FSL_IMX6_EPIT2_ADDR, FSL_IMX6_EPIT2_IRQ },
        };

        object_property_set_link(OBJECT(&s->epit[i]), "clock-control-module",
                                 OBJECT(&s->ccm), &error_abort);

        if (!sysbus_realize(SYS_BUS_DEVICE(&s->epit[i]), errp)) {
            return;
        }

        sysbus_mmio_map(SYS_BUS_DEVICE(&s->epit[i]), 0, epit_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->epit[i]), 0,
                           qdev_get_gpio_in(gic, epit_table[i].irq));
    }

    /* All four i.MX6 PWMv2 blocks share the same register layout. */
    for (i = 0; i < FSL_IMX6_NUM_PWMS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq;
        } pwm_table[FSL_IMX6_NUM_PWMS] = {
            { FSL_IMX6_PWM1_ADDR, FSL_IMX6_PWM1_IRQ },
            { FSL_IMX6_PWM2_ADDR, FSL_IMX6_PWM2_IRQ },
            { FSL_IMX6_PWM3_ADDR, FSL_IMX6_PWM3_IRQ },
            { FSL_IMX6_PWM4_ADDR, FSL_IMX6_PWM4_IRQ },
        };

        qdev_connect_clock_in(DEVICE(&s->pwm[i]), "ipg_clk_highfreq",
                              s->ccm.pwm_highfreq_clk[i]);
        if (!sysbus_realize(SYS_BUS_DEVICE(&s->pwm[i]), errp)) {
            return;
        }
        sysbus_mmio_map(SYS_BUS_DEVICE(&s->pwm[i]), 0, pwm_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->pwm[i]), 0,
                           qdev_get_gpio_in(gic, pwm_table[i].irq));
    }

    qdev_connect_gpio_out_named(DEVICE(&s->pwm[2]), "pwm-out", 0,
                                qdev_get_gpio_in_named(
                                    DEVICE(s->iomuxc_gpr), "pwm3", 0));

    /* Initialize all I2C */
    for (i = 0; i < FSL_IMX6_NUM_I2CS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq;
        } i2c_table[FSL_IMX6_NUM_I2CS] = {
            { FSL_IMX6_I2C1_ADDR, FSL_IMX6_I2C1_IRQ },
            { FSL_IMX6_I2C2_ADDR, FSL_IMX6_I2C2_IRQ },
            { FSL_IMX6_I2C3_ADDR, FSL_IMX6_I2C3_IRQ }
        };

        if (!sysbus_realize(SYS_BUS_DEVICE(&s->i2c[i]), errp)) {
            return;
        }

        sysbus_mmio_map(SYS_BUS_DEVICE(&s->i2c[i]), 0, i2c_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->i2c[i]), 0,
                           qdev_get_gpio_in(gic, i2c_table[i].irq));
    }

    /* Initialize all GPIOs */
    for (i = 0; i < FSL_IMX6_NUM_GPIOS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq_low;
            unsigned int irq_high;
        } gpio_table[FSL_IMX6_NUM_GPIOS] = {
            {
                FSL_IMX6_GPIO1_ADDR,
                FSL_IMX6_GPIO1_LOW_IRQ,
                FSL_IMX6_GPIO1_HIGH_IRQ
            },
            {
                FSL_IMX6_GPIO2_ADDR,
                FSL_IMX6_GPIO2_LOW_IRQ,
                FSL_IMX6_GPIO2_HIGH_IRQ
            },
            {
                FSL_IMX6_GPIO3_ADDR,
                FSL_IMX6_GPIO3_LOW_IRQ,
                FSL_IMX6_GPIO3_HIGH_IRQ
            },
            {
                FSL_IMX6_GPIO4_ADDR,
                FSL_IMX6_GPIO4_LOW_IRQ,
                FSL_IMX6_GPIO4_HIGH_IRQ
            },
            {
                FSL_IMX6_GPIO5_ADDR,
                FSL_IMX6_GPIO5_LOW_IRQ,
                FSL_IMX6_GPIO5_HIGH_IRQ
            },
            {
                FSL_IMX6_GPIO6_ADDR,
                FSL_IMX6_GPIO6_LOW_IRQ,
                FSL_IMX6_GPIO6_HIGH_IRQ
            },
            {
                FSL_IMX6_GPIO7_ADDR,
                FSL_IMX6_GPIO7_LOW_IRQ,
                FSL_IMX6_GPIO7_HIGH_IRQ
            },
        };

        object_property_set_bool(OBJECT(&s->gpio[i]), "has-edge-sel", true,
                                 &error_abort);
        object_property_set_bool(OBJECT(&s->gpio[i]), "has-upper-pin-irq",
                                 true, &error_abort);
        if (!sysbus_realize(SYS_BUS_DEVICE(&s->gpio[i]), errp)) {
            return;
        }

        sysbus_mmio_map(SYS_BUS_DEVICE(&s->gpio[i]), 0, gpio_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->gpio[i]), 0,
                           qdev_get_gpio_in(gic, gpio_table[i].irq_low));
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->gpio[i]), 1,
                           qdev_get_gpio_in(gic, gpio_table[i].irq_high));
    }

    /* Initialize all SDHC */
    for (i = 0; i < FSL_IMX6_NUM_USDHCS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq;
        } esdhc_table[FSL_IMX6_NUM_USDHCS] = {
            { FSL_IMX6_uSDHC1_ADDR, FSL_IMX6_uSDHC1_IRQ },
            { FSL_IMX6_uSDHC2_ADDR, FSL_IMX6_uSDHC2_IRQ },
            { FSL_IMX6_uSDHC3_ADDR, FSL_IMX6_uSDHC3_IRQ },
            { FSL_IMX6_uSDHC4_ADDR, FSL_IMX6_uSDHC4_IRQ },
        };

        /* UHS-I SDIO3.0 SDR104 1.8V ADMA */
        object_property_set_uint(OBJECT(&s->usdhc[i]), "capareg",
                                 IMX6_ESDHC_CAPABILITIES, &error_abort);
        if (!sysbus_realize(SYS_BUS_DEVICE(&s->usdhc[i]), errp)) {
            return;
        }
        sysbus_mmio_map(SYS_BUS_DEVICE(&s->usdhc[i]), 0, esdhc_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->usdhc[i]), 0,
                           qdev_get_gpio_in(gic, esdhc_table[i].irq));
    }

    /* USB */
    for (i = 0; i < FSL_IMX6_NUM_USB_PHYS; i++) {
        sysbus_realize(SYS_BUS_DEVICE(&s->usbphy[i]), &error_abort);
        sysbus_mmio_map(SYS_BUS_DEVICE(&s->usbphy[i]), 0,
                        FSL_IMX6_USBPHY1_ADDR + i * 0x1000);
    }
    for (i = 0; i < FSL_IMX6_NUM_USBS; i++) {
        static const int FSL_IMX6_USBn_IRQ[] = {
            FSL_IMX6_USB_OTG_IRQ,
            FSL_IMX6_USB_HOST1_IRQ,
            FSL_IMX6_USB_HOST2_IRQ,
            FSL_IMX6_USB_HOST3_IRQ,
        };

        sysbus_realize(SYS_BUS_DEVICE(&s->usb[i]), &error_abort);
        sysbus_mmio_map(SYS_BUS_DEVICE(&s->usb[i]), 0,
                        FSL_IMX6_USBOH3_USB_ADDR + i * 0x200);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->usb[i]), 0,
                           qdev_get_gpio_in(gic, FSL_IMX6_USBn_IRQ[i]));
    }

    /* Initialize all ECSPI */
    for (i = 0; i < FSL_IMX6_NUM_ECSPIS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq;
        } spi_table[FSL_IMX6_NUM_ECSPIS] = {
            { FSL_IMX6_eCSPI1_ADDR, FSL_IMX6_ECSPI1_IRQ },
            { FSL_IMX6_eCSPI2_ADDR, FSL_IMX6_ECSPI2_IRQ },
            { FSL_IMX6_eCSPI3_ADDR, FSL_IMX6_ECSPI3_IRQ },
            { FSL_IMX6_eCSPI4_ADDR, FSL_IMX6_ECSPI4_IRQ },
            { FSL_IMX6_eCSPI5_ADDR, FSL_IMX6_ECSPI5_IRQ },
        };

        /* Initialize the SPI */
        if (!sysbus_realize(SYS_BUS_DEVICE(&s->spi[i]), errp)) {
            return;
        }

        sysbus_mmio_map(SYS_BUS_DEVICE(&s->spi[i]), 0, spi_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->spi[i]), 0,
                           qdev_get_gpio_in(gic, spi_table[i].irq));
    }

    /* Initialize all FLEXCANs */
    for (i = 0; i < FSL_IMX6_NUM_CANS; i++) {
        static const struct {
            hwaddr addr;
            unsigned int irq;
        } flexcan_table[FSL_IMX6_NUM_CANS] = {
            { FSL_IMX6_CAN1_ADDR, FSL_IMX6_FLEXCAN1_IRQ },
            { FSL_IMX6_CAN2_ADDR, FSL_IMX6_FLEXCAN2_IRQ },
        };

        object_property_set_link(OBJECT(&s->flexcan[i]), "clock-control-module",
                                 OBJECT(&s->ccm), &error_abort);
        object_property_set_link(OBJECT(&s->flexcan[i]), "canbus",
                                 OBJECT(s->canbus[i]), &error_abort);

        sysbus_realize(SYS_BUS_DEVICE(&s->flexcan[i]), &error_abort);

        sysbus_mmio_map(SYS_BUS_DEVICE(&s->flexcan[i]), 0, flexcan_table[i].addr);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->flexcan[i]), 0,
                           qdev_get_gpio_in(gic, flexcan_table[i].irq));
    }

    object_property_set_uint(OBJECT(&s->eth), "phy-num", s->phy_num,
                             &error_abort);
    object_property_set_uint(OBJECT(&s->eth), "phy-id1", s->phy_id1,
                             &error_abort);
    object_property_set_uint(OBJECT(&s->eth), "phy-id2", s->phy_id2,
                             &error_abort);
    qemu_configure_nic_device(DEVICE(&s->eth), true, NULL);
    if (!sysbus_realize(SYS_BUS_DEVICE(&s->eth), errp)) {
        return;
    }
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->eth), 0, FSL_IMX6_ENET_ADDR);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->eth), 0,
                       qdev_get_gpio_in(gic, FSL_IMX6_ENET_MAC_IRQ));
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->eth), 1,
                       qdev_get_gpio_in(gic, FSL_IMX6_ENET_MAC_1588_IRQ));

    /*
     * SNVS
     */
    sysbus_realize(SYS_BUS_DEVICE(&s->snvs), &error_abort);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->snvs), 0, FSL_IMX6_SNVSHP_ADDR);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->snvs), 0,
                       qdev_get_gpio_in(gic, FSL_IMX6_SNVS_CONS_IRQ));
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->snvs), 1,
                       qdev_get_gpio_in(gic, FSL_IMX6_SNVS_SEC_IRQ));

    /*
     * Watchdog
     */
    for (i = 0; i < FSL_IMX6_NUM_WDTS; i++) {
        static const hwaddr FSL_IMX6_WDOGn_ADDR[FSL_IMX6_NUM_WDTS] = {
            FSL_IMX6_WDOG1_ADDR,
            FSL_IMX6_WDOG2_ADDR,
        };
        static const int FSL_IMX6_WDOGn_IRQ[FSL_IMX6_NUM_WDTS] = {
            FSL_IMX6_WDOG1_IRQ,
            FSL_IMX6_WDOG2_IRQ,
        };

        object_property_set_bool(OBJECT(&s->wdt[i]), "pretimeout-support",
                                 true, &error_abort);
        sysbus_realize(SYS_BUS_DEVICE(&s->wdt[i]), &error_abort);

        sysbus_mmio_map(SYS_BUS_DEVICE(&s->wdt[i]), 0, FSL_IMX6_WDOGn_ADDR[i]);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->wdt[i]), 0,
                           qdev_get_gpio_in(gic, FSL_IMX6_WDOGn_IRQ[i]));
    }

    /*
     * PCIe
     */
    sysbus_realize(SYS_BUS_DEVICE(&s->pcie), &error_abort);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->pcie), 0, FSL_IMX6_PCIe_REG_ADDR);

    object_property_set_int(OBJECT(&s->pcie4_msi_irq), "num-lines", 2,
                            &error_abort);
    qdev_realize(DEVICE(&s->pcie4_msi_irq), NULL, &error_abort);

    irq = qdev_get_gpio_in(DEVICE(&s->a9mpcore), FSL_IMX6_PCIE4_MSI_IRQ);
    qdev_connect_gpio_out(DEVICE(&s->pcie4_msi_irq), 0, irq);

    irq = qdev_get_gpio_in(DEVICE(&s->a9mpcore), FSL_IMX6_PCIE1_IRQ);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->pcie), 0, irq);
    irq = qdev_get_gpio_in(DEVICE(&s->a9mpcore), FSL_IMX6_PCIE2_IRQ);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->pcie), 1, irq);
    irq = qdev_get_gpio_in(DEVICE(&s->a9mpcore), FSL_IMX6_PCIE3_IRQ);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->pcie), 2, irq);
    irq = qdev_get_gpio_in(DEVICE(&s->pcie4_msi_irq), 0);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->pcie), 3, irq);
    irq = qdev_get_gpio_in(DEVICE(&s->pcie4_msi_irq), 1);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->pcie), 4, irq);

    /*
     * PCIe PHY
     */
    create_unimplemented_device("pcie-phy", FSL_IMX6_PCIe_ADDR,
                                FSL_IMX6_PCIe_SIZE);

    /* ANATOP DIGPROG reports the SoC product and silicon revision. */
    memory_region_init_io(&s->anatop, OBJECT(dev), &fsl_imx6_anatop_ops, s,
                          "imx6.anatop", FSL_IMX6_ANATOP_SIZE);
    memory_region_add_subregion(get_system_memory(), FSL_IMX6_ANATOP_ADDR,
                                &s->anatop);

    /* ROM memory */
    if (!memory_region_init_rom(&s->rom, OBJECT(dev), "imx6.rom",
                                FSL_IMX6_ROM_SIZE, errp)) {
        return;
    }
    memory_region_add_subregion(get_system_memory(), FSL_IMX6_ROM_ADDR,
                                &s->rom);

    /* CAAM memory */
    if (!memory_region_init_rom(&s->caam, OBJECT(dev), "imx6.caam",
                                FSL_IMX6_CAAM_MEM_SIZE, errp)) {
        return;
    }
    memory_region_add_subregion(get_system_memory(), FSL_IMX6_CAAM_MEM_ADDR,
                                &s->caam);

    /* OCRAM memory */
    if (!memory_region_init_ram(&s->ocram, NULL, "imx6.ocram",
                                FSL_IMX6_OCRAM_SIZE, errp)) {
        return;
    }
    memory_region_add_subregion(get_system_memory(), FSL_IMX6_OCRAM_ADDR,
                                &s->ocram);

    /* internal OCRAM (256 KB) is aliased over 1 MB */
    memory_region_init_alias(&s->ocram_alias, OBJECT(dev), "imx6.ocram_alias",
                             &s->ocram, 0, FSL_IMX6_OCRAM_ALIAS_SIZE);
    memory_region_add_subregion(get_system_memory(), FSL_IMX6_OCRAM_ALIAS_ADDR,
                                &s->ocram_alias);
}

static const Property fsl_imx6_properties[] = {
    DEFINE_PROP_UINT32("anatop-digprog", FslIMX6State, anatop_digprog, 0),
    DEFINE_PROP_UINT32("fec-phy-num", FslIMX6State, phy_num, 0),
    DEFINE_PROP_UINT16("fec-phy-id1", FslIMX6State, phy_id1,
                       SMSCLAN9118_PHYID1),
    DEFINE_PROP_UINT16("fec-phy-id2", FslIMX6State, phy_id2,
                       SMSCLAN9118_PHYID2),
    DEFINE_PROP_LINK("canbus0", FslIMX6State, canbus[0], TYPE_CAN_BUS,
                     CanBusState *),
    DEFINE_PROP_LINK("canbus1", FslIMX6State, canbus[1], TYPE_CAN_BUS,
                     CanBusState *),
};

static void fsl_imx6_class_init(ObjectClass *oc, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(oc);

    device_class_set_props(dc, fsl_imx6_properties);
    dc->realize = fsl_imx6_realize;
    device_class_set_legacy_reset(dc, fsl_imx6_reset);
    dc->vmsd = &vmstate_fsl_imx6;
    dc->desc = "i.MX6 SOC";
}

static const TypeInfo fsl_imx6_type_info = {
    .name = TYPE_FSL_IMX6,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(FslIMX6State),
    .instance_init = fsl_imx6_init,
    .class_init = fsl_imx6_class_init,
};

static void fsl_imx6_register_types(void)
{
    type_register_static(&fsl_imx6_type_info);
}

type_init(fsl_imx6_register_types)
