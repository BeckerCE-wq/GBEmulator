// joypad.cpp
#include "joypad.h"

uint8_t Joypad::read_byte() const {
    uint8_t result = 0xC0 | select_mask | 0x0F;
    if (!(select_mask & 0x20)) result &= (0xF0 | action_buttons);     // bit 5 en 0: botones de acción
    if (!(select_mask & 0x10)) result &= (0xF0 | direction_buttons);  // bit 4 en 0: dirección
    return result;
}

void Joypad::write_byte(uint8_t value) { select_mask = value & 0x30; }
