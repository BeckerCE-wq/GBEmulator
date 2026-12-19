// ppu.cpp (provisorio)
#include "ppu.h"

PPU::PPU() {}
void PPU::tick(uint8_t) {}

uint8_t PPU::read_vram(uint16_t addr) const { return vram[addr]; }
void PPU::write_vram(uint16_t addr, uint8_t val) { vram[addr] = val; }
uint8_t PPU::read_oam(uint16_t addr) const { return oam[addr]; }
void PPU::write_oam(uint16_t addr, uint8_t val) { oam[addr] = val; }

uint8_t PPU::read_register(uint16_t addr) const {
    if (addr == 0xFF44) return 0x90;    // LY provisorio, para que los tests no esperen eternamente
    return 0xFF;
}
void PPU::write_register(uint16_t, uint8_t) {}
