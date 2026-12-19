#pragma once

#include <cstdint>
class MBC{
  public:
    virtual ~MBC() = default;
    virtual uint8_t read_rom(uint16_t addres) const = 0;
    virtual void write_rom(uint16_t addres, uint8_t value) = 0;
    virtual uint8_t read_ram(uint16_t addres) const = 0;
    virtual void write_ram(uint16_t addres, uint8_t value) = 0;
};
