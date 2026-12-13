/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/arm/boot.h"
#include "hw/arm/fsl-imx6.h"
#include "hw/core/boards.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/i2c/i2c.h"
#include "hw/misc/led.h"
#include "hw/misc/adv7280.h"
#include "hw/misc/unimp.h"
#include "hw/nvram/eeprom_at24c.h"
#include "hw/rtc/pcf8563.h"
#include "hw/audio/sgtl5000.h"
#include "hw/display/imx6_gpu.h"
#include "hw/input/st1633i.h"
#include "hw/sd/sd.h"
#include "system/block-backend.h"
#include "qemu/error-report.h"
#include "qemu/units.h"
#include "system/reset.h"
#include "system/qtest.h"

#define TYPE_CAME_XTS7_MACHINE MACHINE_TYPE_NAME("came-xts7")
OBJECT_DECLARE_SIMPLE_TYPE(CameXts7MachineState, CAME_XTS7_MACHINE)

struct CameXts7MachineState {
    MachineState parent_obj;

    FslIMX6State soc;
    DeviceState *gpu;
    struct arm_boot_info bootinfo;
    bool floorcall_pressed;
    bool alarminput_pressed;
    bool gpio_inputs_ready;
    bool eeprom_drive_locked;
    char *eeprom_drive;
};

/* Captured from hardware/at24-1-0052.bin in the Came XTS-203 export. */
static const uint8_t came_xts7_eeprom_image[128] = {
    0x01, 0x00, 0x13, 0xff, 0x4c, 0x00, 0x61, 0xdd,
    0x17, 0x09, 0x1a, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
};

static const struct {
    const char *name;
    hwaddr base;
    hwaddr size;
} came_xts7_unimplemented[] = {
    { "imx6-vpu",          0x02040000, 0x0003c000 },
    { "imx6-aipstz-1",     0x0207c000, 0x00004000 },
    { "imx6-kpp",          0x020b8000, 0x00004000 },
    { "imx6-epdc",         0x020f4000, 0x00004000 },
    { "imx6-lcdif",        0x020f8000, 0x00004000 },
    { "imx6-dma-apbh",     0x00110000, 0x00002000 },
    { "imx6-gpmi-nand",     0x00112000, 0x00004000 },
    { "imx6-caam",         0x02100000, 0x00040000 },
    { "imx6-aipstz-2",     0x0217c000, 0x00004000 },
    { "imx6-usbmisc",      0x02184800, 0x00000200 },
    { "imx6-romcp",        0x021ac000, 0x00004000 },
    { "imx6-mmdc1",        FSL_IMX6_MMDC1_ADDR, FSL_IMX6_MMDC1_SIZE },
    { "imx6-weim",         0x021b8000, 0x00004000 },
    { "imx6-ocotp",        0x021bc000, 0x00004000 },
    { "imx6-tzasc",        0x021d0000, 0x00008000 },
    { "imx6-vdoa",         0x021e4000, 0x00004000 },
};

static void came_xts7_attach_card(CameXts7MachineState *s, int slot,
                                  const char *type)
{
    DriveInfo *di = drive_get(IF_SD, 0, slot);
    BusState *bus;
    DeviceState *card;

    if (!di) {
        return;
    }

    bus = qdev_get_child_bus(DEVICE(&s->soc.usdhc[slot]), "sd-bus");
    card = qdev_new(type);
    if (g_str_equal(type, TYPE_EMMC)) {
        /* Live eMMC EXT_CSD reports all three boot mode capabilities. */
        qdev_prop_set_uint8(card, "boot-info", 0x07);
        /* Live EXT_CSD: BOOT_SIZE_MULT=16 and RPMB_SIZE_MULT=4. */
        qdev_prop_set_uint64(card, "boot-partition-size", 2 * MiB);
        qdev_prop_set_uint64(card, "rpmb-partition-size", 512 * KiB);
    }
    qdev_prop_set_drive_err(card, "drive", blk_by_legacy_dinfo(di),
                            &error_fatal);
    qdev_realize_and_unref(card, bus, &error_fatal);
}

static void came_xts7_connect_leds(CameXts7MachineState *s)
{
    LEDState *red;
    LEDState *blue;

    /* Captured gpio-leds: GPIO5 pins 23 and 24 are active high. */
    red = led_create_simple(OBJECT(s), GPIO_POLARITY_ACTIVE_HIGH,
                            LED_COLOR_RED, "LEDR");
    blue = led_create_simple(OBJECT(s), GPIO_POLARITY_ACTIVE_HIGH,
                             LED_COLOR_BLUE, "LEDB");
    qdev_connect_gpio_out(DEVICE(&s->soc.gpio[4]), 23,
                          qdev_get_gpio_in(DEVICE(red), 0));
    qdev_connect_gpio_out(DEVICE(&s->soc.gpio[4]), 24,
                          qdev_get_gpio_in(DEVICE(blue), 0));
}

static void came_xts7_update_gpio_inputs(CameXts7MachineState *s)
{
    if (!s->gpio_inputs_ready) {
        return;
    }

    /* The captured gpio-keys are active low on GPIO1 pins 6 and 3. */
    qemu_set_irq(qdev_get_gpio_in(DEVICE(&s->soc.gpio[0]), 6),
                 !s->floorcall_pressed);
    qemu_set_irq(qdev_get_gpio_in(DEVICE(&s->soc.gpio[0]), 3),
                 !s->alarminput_pressed);
}

static bool came_xts7_get_floorcall_pressed(Object *obj, Error **errp)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(obj);

    return s->floorcall_pressed;
}

static void came_xts7_set_floorcall_pressed(Object *obj, bool pressed,
                                            Error **errp)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(obj);

    s->floorcall_pressed = pressed;
    came_xts7_update_gpio_inputs(s);
}

static bool came_xts7_get_alarminput_pressed(Object *obj, Error **errp)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(obj);

    return s->alarminput_pressed;
}

static void came_xts7_set_alarminput_pressed(Object *obj, bool pressed,
                                            Error **errp)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(obj);

    s->alarminput_pressed = pressed;
    came_xts7_update_gpio_inputs(s);
}

static char *came_xts7_get_eeprom_drive(Object *obj, Error **errp)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(obj);

    return g_strdup(s->eeprom_drive ?: "");
}

static void came_xts7_set_eeprom_drive(Object *obj, const char *drive,
                                       Error **errp)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(obj);

    if (s->eeprom_drive_locked) {
        error_setg(errp,
                   "eeprom-drive must be set before machine initialization");
        return;
    }

    g_free(s->eeprom_drive);
    s->eeprom_drive = g_strdup(drive);
}

static void came_xts7_reset(MachineState *machine, ResetType type)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(machine);

    qemu_devices_reset(type);
    came_xts7_update_gpio_inputs(s);
}

static void came_xts7_init(MachineState *machine)
{
    CameXts7MachineState *s = CAME_XTS7_MACHINE(machine);
    I2CSlave *touch;
    I2CSlave *decoder;
    BlockBackend *eeprom_blk = NULL;
    unsigned int i;

    if (machine->ram_size > 512 * MiB) {
        error_report("Came XTS 7 RAM size " RAM_ADDR_FMT
                     " exceeds the captured 512 MiB board configuration",
                     machine->ram_size);
        exit(EXIT_FAILURE);
    }

    s->eeprom_drive_locked = true;

    if (s->eeprom_drive && s->eeprom_drive[0]) {
        eeprom_blk = blk_by_name(s->eeprom_drive);
        if (!eeprom_blk) {
            error_report("Came XTS 7 EEPROM block backend '%s' not found",
                         s->eeprom_drive);
            exit(EXIT_FAILURE);
        }
    }

    /* Reuse the existing i.MX6 SoC; this machine adds only Came board wiring. */
    object_initialize_child(OBJECT(machine), "soc", &s->soc, TYPE_FSL_IMX6);
    object_property_set_bool(OBJECT(&s->soc.snvs), "start-at-zero", true,
                             &error_fatal);
    object_property_set_uint(OBJECT(&s->soc.snvs), "initial-lpcr", 0x20,
                             &error_fatal);
    object_property_set_uint(OBJECT(&s->soc), "anatop-digprog",
                             FSL_IMX6_DIGPROG_IMX6DL_REV1_3, &error_fatal);
    object_property_set_uint(OBJECT(&s->soc), "fec-phy-num", 0,
                             &error_fatal);
    object_property_set_uint(OBJECT(&s->soc), "fec-phy-id2", 0xc0f1,
                             &error_fatal);
    object_property_set_uint(OBJECT(s->soc.mmdc), "boot-mdmisc",
                             0x00011740, &error_fatal);
    object_property_set_uint(OBJECT(s->soc.mmdc), "boot-mapsr",
                             0x00011006, &error_fatal);
    sysbus_realize(SYS_BUS_DEVICE(&s->soc), &error_fatal);

    /* The captured DT has independent 3D and 2D Vivante register windows. */
    s->gpu = qdev_new(TYPE_IMX6_GPU);
    object_property_add_child(OBJECT(machine), "gpu", OBJECT(s->gpu));
    qdev_connect_clock_in(s->gpu, "gc880-core", s->soc.ccm.gpu3d_core_clk);
    qdev_connect_clock_in(s->gpu, "gc320-core", s->soc.ccm.gpu2d_core_clk);
    qdev_connect_gpio_out_named(
        DEVICE(&s->soc.src), "gpu-reset", 0,
        qdev_get_gpio_in_named(s->gpu, "core-reset", 0));
    qdev_connect_gpio_out_named(
        DEVICE(&s->soc.src), "gpu-reset", 1,
        qdev_get_gpio_in_named(s->gpu, "core-reset", 1));
    qdev_connect_gpio_out_named(
        DEVICE(s->soc.gpc), "gpu-power", 0,
        qdev_get_gpio_in_named(s->gpu, "domain-power", 0));
    sysbus_realize(SYS_BUS_DEVICE(s->gpu), &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(s->gpu), 0, IMX6_GPU_3D_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(s->gpu), 1, IMX6_GPU_2D_BASE);
    sysbus_connect_irq(SYS_BUS_DEVICE(s->gpu), 0,
                       qdev_get_gpio_in(DEVICE(&s->soc.a9mpcore),
                                        FSL_IMX6_GPU3D_IRQ));
    sysbus_connect_irq(SYS_BUS_DEVICE(s->gpu), 1,
                       qdev_get_gpio_in(DEVICE(&s->soc.a9mpcore),
                                        FSL_IMX6_R2D_IRQ));

    /* These active DT ranges are absent from TYPE_FSL_IMX6, so keep them
     * visible as unimplemented instead of implying that they are modeled.
     */
    for (i = 0; i < ARRAY_SIZE(came_xts7_unimplemented); i++) {
        create_unimplemented_device(came_xts7_unimplemented[i].name,
                                    came_xts7_unimplemented[i].base,
                                    came_xts7_unimplemented[i].size);
    }

    memory_region_add_subregion(get_system_memory(), FSL_IMX6_MMDC_ADDR,
                                machine->ram);

    came_xts7_attach_card(s, 0, TYPE_SD_CARD);
    came_xts7_attach_card(s, 2, TYPE_EMMC);
    qdev_realize_and_unref(qdev_new(TYPE_CSR_UNIFI_SDIO),
        qdev_get_child_bus(DEVICE(&s->soc.usdhc[1]), "sd-bus"),
        &error_fatal);

    came_xts7_connect_leds(s);
    s->gpio_inputs_ready = true;
    came_xts7_update_gpio_inputs(s);
    at24c_eeprom_init_rom_drive(s->soc.i2c[1].bus, 0x52,
                                sizeof(came_xts7_eeprom_image),
                                came_xts7_eeprom_image,
                                sizeof(came_xts7_eeprom_image), eeprom_blk,
                                16, 5);
    i2c_slave_create_simple(s->soc.i2c[1].bus, TYPE_PCF8563, 0x51);
    i2c_slave_create_simple(s->soc.i2c[1].bus, TYPE_SGTL5000, 0x0a);
    decoder = i2c_slave_create_simple(s->soc.i2c[1].bus, TYPE_ADV7280,
                                      0x21);
    qdev_connect_gpio_out(DEVICE(&s->soc.gpio[2]), 19,
                          qdev_get_gpio_in(DEVICE(decoder), 0));
    qdev_connect_gpio_out(DEVICE(&s->soc.gpio[3]), 11,
                          qdev_get_gpio_in(DEVICE(decoder), 1));
    qdev_connect_gpio_out(DEVICE(decoder), 0,
                          qdev_get_gpio_in(DEVICE(&s->soc.gpio[0]), 4));
    qdev_connect_gpio_out(DEVICE(decoder), 1,
                          qdev_get_gpio_in(DEVICE(&s->soc.gpio[3]), 15));
    touch = i2c_slave_create_simple(s->soc.i2c[2].bus, TYPE_ST1633I, 0x55);
    /* Captured DTS: INT is GPIO1_7 and active-low RESET is GPIO4_14. */
    qdev_connect_gpio_out(DEVICE(touch), 0,
                          qdev_get_gpio_in(DEVICE(&s->soc.gpio[0]), 7));
    qdev_connect_gpio_out(DEVICE(&s->soc.gpio[3]), 14,
                          qdev_get_gpio_in(DEVICE(touch), 0));
    /* Drive the no-contact IRQ idle level after connecting the GPIO line. */
    object_property_set_bool(OBJECT(touch), "touch-active", false,
                             &error_fatal);

    s->bootinfo.loader_start = FSL_IMX6_MMDC_ADDR;
    s->bootinfo.board_id = -1;
    s->bootinfo.ram_size = machine->ram_size;
    s->bootinfo.secure_boot = true;

    if (!qtest_enabled()) {
        arm_load_kernel(&s->soc.cpu[0], machine, &s->bootinfo);
    }
}

static void came_xts7_machine_class_init(ObjectClass *oc, const void *data)
{
    MachineClass *mc = MACHINE_CLASS(oc);

    mc->desc = "Came BPT XTS 7 WIFI (i.MX6Solo)";
    mc->init = came_xts7_init;
    mc->reset = came_xts7_reset;
    mc->max_cpus = 1;
    mc->default_cpus = 1;
    mc->default_ram_size = 512 * MiB;
    mc->default_ram_id = "came-xts7.ram";
    mc->ignore_memory_transaction_failures = true;
    mc->auto_create_sdcard = false;

    object_class_property_add_bool(oc, "floorcall-pressed",
                                   came_xts7_get_floorcall_pressed,
                                   came_xts7_set_floorcall_pressed);
    object_class_property_set_description(oc, "floorcall-pressed",
        "Set the active-low floor-call key input (default: released)");
    object_class_property_add_bool(oc, "alarminput-pressed",
                                   came_xts7_get_alarminput_pressed,
                                   came_xts7_set_alarminput_pressed);
    object_class_property_set_description(oc, "alarminput-pressed",
        "Set the active-low alarm key input (default: released)");
    object_class_property_add_str(oc, "eeprom-drive",
                                  came_xts7_get_eeprom_drive,
                                  came_xts7_set_eeprom_drive);
    object_class_property_set_description(oc, "eeprom-drive",
        "Optional block backend ID for a 128-byte persistent AT24C01 image");
}

static const TypeInfo came_xts7_machine_typeinfo = {
    .name = TYPE_CAME_XTS7_MACHINE,
    .parent = TYPE_MACHINE,
    .class_init = came_xts7_machine_class_init,
    .instance_size = sizeof(CameXts7MachineState),
};

static void came_xts7_machine_init_register_types(void)
{
    type_register_static(&came_xts7_machine_typeinfo);
}

type_init(came_xts7_machine_init_register_types)
