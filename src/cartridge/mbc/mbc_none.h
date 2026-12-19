#pragma once
#include "mbc.h"

#include <cstdint>
#include <vector>

class MBCNone : public MBC{
    public:
        MBCNone(std::vector<uint8_t> rom_data);

        uint8_t read_rom(uint16_t address) const override;
        void write_rom(uint16_t address, uint8_t value) override;
        uint8_t read_ram(uint16_t address) const override;
        void write_ram(uint16_t address, uint8_t value) override;

    private:
        std::vector<uint8_t> rom;
};
