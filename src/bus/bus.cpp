#include "bus.h"
#include <iostream>

void Bus::tick(uint8_t m_cycles) {
    bool timer_irq = false;
    timer.tick(m_cycles, timer_irq);
    if (timer_irq) interrupt_flag |= 0x04;     // bit 2: Timer

    ppu.tick(m_cycles);                         // pendiente: que la PPU pueda pedir VBlank (bit 0) y STAT (bit 1)
    // pendiente: apu.tick(m_cycles);
}

uint8_t Bus::read_byte(uint16_t address) {
    if (address <= 0x7FFF) return cartridge ? cartridge->read_byte(address) : 0xFF;
    if (address <= 0x9FFF) return ppu.read_vram(address - 0x8000);
    if (address <= 0xBFFF) return cartridge ? cartridge->read_byte(address) : 0xFF;
    if (address <= 0xDFFF) return wram[address - 0xC000];
    if (address <= 0xFDFF) return wram[address - 0xE000];      // Echo RAM
    if (address <= 0xFE9F) return ppu.read_oam(address - 0xFE00);
    if (address <= 0xFEFF) return 0xFF;                        // zona no usable
    if (address >= 0xFF80 && address <= 0xFFFE) return hram[address - 0xFF80];

    switch (address) {
        case 0xFF00: return joypad.read_byte();
        case 0xFF01: return serial_data;
        case 0xFF02: return serial_control;
        case 0xFF0F: return interrupt_flag | 0xE0;
        case 0xFFFF: return interrupt_enable;
    }

    if (address >= 0xFF04 && address <= 0xFF07) return timer.read_byte(address);
    if (address >= 0xFF10 && address <= 0xFF3F) return apu.read_byte(address);
    if (address >= 0xFF40 && address <= 0xFF4B) return ppu.read_register(address);
    return 0xFF;
}

void Bus::write_byte(uint16_t address, uint8_t value) {
    if (address <= 0x7FFF) { if (cartridge) cartridge->write_byte(address, value); return; }
    if (address <= 0x9FFF) { ppu.write_vram(address - 0x8000, value); return; }
    if (address <= 0xBFFF) { if (cartridge) cartridge->write_byte(address, value); return; }
    if (address <= 0xDFFF) { wram[address - 0xC000] = value; return; }
    if (address <= 0xFDFF) { wram[address - 0xE000] = value; return; }
    if (address <= 0xFE9F) { ppu.write_oam(address - 0xFE00, value); return; }
    if (address <= 0xFEFF) return;
    if (address >= 0xFF80 && address <= 0xFFFE) { hram[address - 0xFF80] = value; return; }

    switch (address) {
        case 0xFF00: joypad.write_byte(value); return;
        case 0xFF01: serial_data = value; return;
        case 0xFF02:
            serial_control = value;
            if (value & 0x80) {                                // transferencia pedida:
                std::cout << static_cast<char>(serial_data) << std::flush;
                serial_control &= 0x7F;                        // la damos por terminada
            }
            return;
        case 0xFF0F: interrupt_flag = value | 0xE0; return;
        case 0xFFFF: interrupt_enable = value; return;
    }

    if (address == 0xFF46) {                                   // DMA de OAM (copia instantánea, sin ciclos exactos)
        uint16_t source = value << 8;
        for (uint16_t i = 0; i < 160; i++) ppu.write_oam(i, read_byte(source + i));
        return;
    }

    if (address >= 0xFF04 && address <= 0xFF07) timer.write_byte(address, value);
    else if (address >= 0xFF10 && address <= 0xFF3F) apu.write_byte(address, value);
    else if (address >= 0xFF40 && address <= 0xFF4B) ppu.write_register(address, value);
}
