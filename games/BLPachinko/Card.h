#pragma once
#include <stdint.h>
namespace card {
bool begin(uint16_t preferred = 1);
bool select(uint8_t index);
bool ready();
uint8_t error();     // 0 ready, 1 no card (or it cannot be read), 2 a damaged pack, 3 no PACHINKO.DAT
uint8_t count();
uint8_t selected();
void palette();
void builtin();       // the first machine, from flash: the title's when there is no card
}
