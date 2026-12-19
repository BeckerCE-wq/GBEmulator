#include "mbc1.h"

#include <cstddef>
#include <utility>
#include <cstdint>

MBC1::MBC1(std::vector<uint8_t> rom_data, size_t ram_size)
    : rom(std::move(rom_data)), ram(ram_size, 0) {}

uint8_t MBC1::read_rom(uint16_t address) const{
    if (address <= 0x3FFF) return rom[address];

    size_t bank = ((ram_bank_or_upper <<  5) | rom_bank) % num_rom_banks;

    return rom[bank * 0x4000 + (address - 0x4000)];
}

void MBC1::write_rom(uint16_t address, uint8_t value){
    if(address <= 0x1FFF) ram_enabled = (value & 0x0F) == 0x0A;

    else if (address <= 0x3FFF){
        rom_bank = value & 0x1F;
        if (rom_bank == 0) rom_bank = 1;
    }

    else if (address <= 0x5FFF) ram_bank_or_upper = value & 0x03;

    else mode = value & 0x01;
}

uint8_t MBC1::read_ram(uint16_t address) const{
    if (!ram_enabled || ram.empty()) return 0xFF;

    uint8_t ram_bank = (mode == 1) ? ram_bank_or_upper : 0;

    uint16_t index = (ram_bank * 0x2000 + (address - 0xA000)) % ram.size();

   return ram[index];
}

void MBC1::write_ram(uint16_t address, uint8_t value){
    if (!ram_enabled || ram.empty()) return;

    uint8_t ram_bank = (mode == 1) ? ram_bank_or_upper : 0;

    uint16_t index = (ram_bank * 0x2000 + (address - 0xA000)) % ram.size();

    ram[index] = value;
}
