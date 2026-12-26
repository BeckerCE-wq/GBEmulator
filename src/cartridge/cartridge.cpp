#include "cartridge.h"

#include "mbc/mbc_none.h"
#include "mbc/mbc1.h"

#include <cstdint>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <utility>
#include <vector>

static size_t ram_size_from_code(uint8_t code){
    switch (code){
        case 0x02: return 8 * 1024;
        case 0x03: return 32 * 1024;
        case 0x04: return 128 * 1024;
        case 0x05: return 64 * 1024;
        default: return 0;
    }
}

bool Cartridge::load_rom(const std::string& filepath){
    std::ifstream file(filepath, std::ios::binary | std::ios::ate);

    if (!file.is_open()){
        std::cerr << "Error: No se pudo abrir el archivo ROM: " << filepath << std::endl;
        return false;
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> data(size);
    if (!file.read(reinterpret_cast<char*>(data.data()), size)) {
        std::cerr << "Error: No se pudo leer el archivo ROM" << std::endl;
        return false;
    }

    if (data.size() < 0x150) {
        std::cerr << "Error: ROM demasiado chica" << std::endl;
        return false;
    }

    uint8_t type = data[0x147];
    size_t ram_size = ram_size_from_code(data[0x149]);   // se lee ANTES del std::move

    switch (type) {
        case 0x00:
            mbc = std::make_unique<MBCNone>(std::move(data));
            std::cout << "Tipo de cartucho de solo ROM\n";
            break;
        case 0x01: case 0x02: case 0x03:
            mbc = std::make_unique<MBC1>(std::move(data), ram_size);
            std::cout << "Tipo de cartucho MBC1\n";
            break;
        default:
            std::cerr << "Tipo de cartucho no soportado: 0x"
                      << std::hex << +type << std::dec << std::endl;
            mbc.reset();
            return false;
    }

    std::cout << "ROM cargada con éxito. Tamaño: " << size << " bytes." << std::endl;
    return true;
}

uint8_t Cartridge::read_byte(uint16_t address) const{
    if (!mbc) return 0xFF;
    if (address <= 0x7FFF) return mbc->read_rom(address);
    if (address >= 0xA000 && address <= 0xBFFF) return mbc->read_ram(address);
    return 0xFF;
}

void Cartridge::write_byte(uint16_t address, uint8_t value){
    if (!mbc) return;
    if (address <= 0x7FFF) mbc->write_rom(address, value);        // registros del MBC
    else if (address >= 0xA000 && address <= 0xBFFF) mbc->write_ram(address, value);
}
