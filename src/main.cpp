#include <SDL2/SDL_error.h>
#include <SDL2/SDL_video.h>
#include <SDL_events.h>
#include <SDL_stdinc.h>
#include <SDL_timer.h>
#include <cstdint>
#include <iostream>
#include <SDL2/SDL.h>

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

    // --- Ventana ---
    if(SDL_Init(SDL_INIT_VIDEO) != 0){
        std::cerr << "Error al inicializar SDL2: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("gbemu", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 160 * 4, 140 * 4, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

    SDL_RenderSetLogicalSize(renderer, 160, 144); // Escala la imagen

    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);

    std::array<uint32_t, 160 * 144> pixels; // Un array provisional con un color fijo, luego este array lo debería pasar la PPU.
    pixels.fill(0xFF3A7BD5);

    const int CYCLES_PER_FRAME = 17556;                 // M-ciclos por cuadro (70224 / 4)
    const double FRAME_MS = 1000.0 / 59.7275;           // duración real de un cuadro

    const Uint64 freq = SDL_GetPerformanceFrequency();

    bool running = true;

    while (running) {
        Uint64 frame_start = SDL_GetPerformanceCounter();

        // --- Eventos ---
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if (event.type == SDL_QUIT) running = false;
        }

        // --- Emular todos los cilos por frame ---
        int cycles_this_frame = 0;
            while (cycles_this_frame < CYCLES_PER_FRAME) {
                uint8_t cycles = cpu.step();
                bus.tick(cycles);
                cycles_this_frame += cycles;
            }

        // --- Dibujar el frame ---
        SDL_UpdateTexture(texture, nullptr, pixels.data(), 160 * sizeof(uint32_t));
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);

        // --- Delay ---
        double elapsed_ms = (SDL_GetPerformanceCounter() - frame_start) * 1000.0 / freq;
        if (elapsed_ms < FRAME_MS) SDL_Delay(static_cast<Uint32>(FRAME_MS - elapsed_ms));
    }

    // --- Destroy para evitar memory leaks

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
