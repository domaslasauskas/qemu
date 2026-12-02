/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef EEPROM_AT24C_H
#define EEPROM_AT24C_H

#include "hw/i2c/i2c.h"
#include "system/block-backend.h"

/*
 * Create and realize an AT24C EEPROM device on the heap.
 * @bus: I2C bus to put it on
 * @address: I2C address of the EEPROM slave when put on a bus
 * @rom_size: size of the EEPROM
 *
 * Create the device state structure, initialize it, put it on the specified
 * @bus, and drop the reference to it (the device is realized).
 */
I2CSlave *at24c_eeprom_init(I2CBus *bus, uint8_t address, uint32_t rom_size);


/*
 * Create and realize an AT24C EEPROM device on the heap with initial data.
 * @bus: I2C bus to put it on
 * @address: I2C address of the EEPROM slave when put on a bus
 * @rom_size: size of the EEPROM
 * @init_rom: Array of bytes to initialize EEPROM memory with
 * @init_rom_size: Size of @init_rom, must be less than or equal to @rom_size
 *
 * Create the device state structure, initialize it, put it on the specified
 * @bus, and drop the reference to it (the device is realized). Copies the data
 * from @init_rom to the beginning of the EEPROM memory buffer.
 */
I2CSlave *at24c_eeprom_init_rom(I2CBus *bus, uint8_t address, uint32_t rom_size,
                                const uint8_t *init_rom, uint32_t init_rom_size);

/*
 * Create and realize an AT24C EEPROM with initial data and an optional
 * persistent block backend. When @blk is non-NULL, it must contain at least
 * @rom_size bytes and supplies the initial EEPROM contents; guest writes are
 * written back through the backend by the generic AT24C model. @page_size
 * enables page-local write-address rollover, or zero keeps linear writes.
 * @write_cycle_ms configures the post-write busy interval; zero disables it.
 */
I2CSlave *at24c_eeprom_init_rom_drive(I2CBus *bus, uint8_t address,
                                      uint32_t rom_size,
                                      const uint8_t *init_rom,
                                      uint32_t init_rom_size,
                                      BlockBackend *blk,
                                      uint32_t page_size,
                                      uint32_t write_cycle_ms);

#endif
