#include "mbc_none.h"

#include <utility>
#include <cstdint>
#include <vector>

MBCNone::MBCNone(std::vector<uint8_t> rom_data)
    :rom(std::move(rom_data)){}

uint8_t MBCNone::read_rom(uint16_t address) const{
    if (address < rom.size()) return rom[address];
    return 0xFF;
}

uint8_t MBCNone::read_ram(uint16_t /*address*/) const{  return 0xFF;}

void MBCNone::write_rom(uint16_t /*address*/, uint8_t /*value*/){}

void MBCNone::write_ram(uint16_t /*address*/, uint8_t /*value*/){}
