#pragma once
#include <cstdint>
#include <vector>
#include <array>

class APU{

public:
    APU() = default;

    void tick(uint8_t m_cycles);

    uint8_t read_byte(uint16_t /*address*/) const { return 0xFF; }
    void write_byte(uint16_t /*address*/, uint8_t /*value*/) {}

    std::vector<float> get_audio_buffer();

private:
    std::vector<float> audio_buffer;

    std::array<uint8_t, 0x30> io_registers{}; // (0xFF10 hasta 0xFF3F)

    void update_channel_1();
    void update_channel_2();
    void update_channel_3();
    void update_channel_4();
};
