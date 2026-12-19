#include <iostream>
#include "bus/bus.h"
#include "cartridge/cartridge.h"
#include "cpu/cpu.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Uso: " << argv[0] << " <archivo_rom.gb>" << std::endl;
        return 1;
    }

    Cartridge cartridge;
    if (!cartridge.load_rom(argv[1])) return 1;   // load_rom ya imprime el error

    Bus bus;
    bus.insert_cartridge(&cartridge);

    CPU cpu(&bus);

    while (true) {
        uint8_t cycles = cpu.step();
        bus.tick(cycles);
    }
}
