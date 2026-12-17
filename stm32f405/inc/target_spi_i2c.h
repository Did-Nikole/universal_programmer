#pragma once

#include <stddef.h>
#include <stdint.h>

/* Enable/disable onboard switchable 4.7k I2C pull-ups (U14/U15 via PB9) */
void target_i2c_set_pullups(uint8_t enable);

/* SPI Master over J5 level shifters (SWCLK=SCK, TDI=MOSI, TDO=MISO, SWDIO=CS_N) */
void    target_spi_init(void);
void    target_spi_tristate(void);
uint8_t target_spi_xfer(uint8_t tx_byte);
int     spi_flash_read_jedec_id(uint32_t *out_jedec_id);
int     spi_flash_chip_erase(void);
int     spi_flash_read(uint32_t addr, uint8_t *buf, size_t len);
int     spi_flash_page_program(uint32_t addr, const uint8_t *buf, size_t len);

/* AVR ISP (SPI + nSRST low) */
int     avr_isp_read_signature(uint32_t *out_sig24);

/* Open-drain emulated I2C Master over J5 (SWCLK=SCL, SWDIO=SDA via SN74LXC1T45DIR Hi-Z) */
void    target_i2c_init(uint8_t enable_pullups);
void    target_i2c_tristate(void);
int     i2c_eeprom_probe(uint8_t addr7);
int     i2c_eeprom_read(uint8_t addr7, uint16_t mem_addr, uint8_t addr16, uint8_t *buf, size_t len);
int     i2c_eeprom_write_page(uint8_t addr7, uint16_t mem_addr, uint8_t addr16,
                              const uint8_t *buf, size_t len);
