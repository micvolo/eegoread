#pragma once
#include <stdio.h>
#define esp_rom_printf printf
static inline void esp_rom_delay_us(unsigned) {}
