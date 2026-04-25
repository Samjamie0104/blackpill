#ifndef I2C_H
#define I2C_H

#include <stdint.h>

void    i2c_init(void);
uint8_t i2c_start(uint8_t addr, uint8_t rw);
void    i2c_stop(void);
void    i2c_write_byte(uint8_t byte);
void    i2c_scan(void);

#endif