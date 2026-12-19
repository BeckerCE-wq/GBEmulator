#pragma once
#include "mbc.h"
#include <cstdint>
#include <vector>

class MBC1 : public MBC {
public:
    MBC1(std::vector<uint8_t> rom_data, size_t ram_size);

    uint8_t read_rom(uint16_t address) const override;
    void write_rom(uint16_t address, uint8_t value) override;
    uint8_t read_ram(uint16_t address) const override;
    void write_ram(uint16_t address, uint8_t value) override;

private:
    std::vector<uint8_t> rom;
    std::vector<uint8_t> ram;

    bool ram_enabled = false;
    uint8_t rom_bank = 1;          // 5 bits, nunca 0
    uint8_t ram_bank_or_upper = 0; // 2 bits
    uint8_t mode = 0;              // 0 simple, 1 avanzado

    size_t num_rom_banks = rom.size() / 0x4000;
};
