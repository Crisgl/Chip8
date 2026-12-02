#include "tools.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    try {
        if (argc < 2 || std::string_view(argv[1]) == "--help") {
            std::cout << "chip8 ROM [--debug | --cycles N | --frames N] [--hz N] [--seed N]\n";
            return argc < 2 ? 1 : 0;
        }
        enum class Mode { play, debug, headless };
        Mode mode = Mode::play;
        unsigned hz = 700, seed = 1, cycles = 0, frames = 0;
        bool mode_set = false;
        for (int i=2; i<argc; ++i) {
            const std::string option = argv[i];
            if (option == "--hz" || option == "--seed") {
                if (++i == argc) throw std::invalid_argument("missing number for "+option);
                (option == "--hz" ? hz : seed) = chip8::number(argv[i]);
                continue;
            }
            if (mode_set) throw std::invalid_argument("choose one execution mode");
            mode_set = true;
            if (option == "--debug") mode = Mode::debug;
            else if (option == "--cycles" || option == "--frames") {
                if (++i == argc) throw std::invalid_argument("missing number for "+option);
                if (option == "--cycles") { mode = Mode::headless; cycles = chip8::number(argv[i]); }
                else if (!(frames = chip8::number(argv[i]))) throw std::invalid_argument("frames must be positive");
            } else throw std::invalid_argument("unknown option "+option);
        }

        std::ifstream file(argv[1], std::ios::binary | std::ios::ate);
        if (!file) throw std::runtime_error("cannot open ROM: "+std::string(argv[1]));
        const auto size = file.tellg();
        if (size <= 0 || size > 3584) throw std::runtime_error("ROM must contain 1 to 3584 bytes");
        std::vector<chip8::Byte> rom(static_cast<std::size_t>(size));
        file.seekg(0);
        if (!file.read(reinterpret_cast<char*>(rom.data()),rom.size())) throw std::runtime_error("ROM read failed");
        chip8::Machine vm(rom,seed);
        chip8::Clock clock(hz);
        if (mode == Mode::debug) chip8::debugger(vm,clock,std::cin,std::cout);
        else if (mode == Mode::headless) {
            for (unsigned i=0; i<cycles; ++i) clock.cycle(vm);
            chip8::registers(vm,std::cout);
            std::cout << "pixels=" << std::count(vm.screen().begin(),vm.screen().end(),1) << '\n';
        } else {
#ifdef CHIP8_VIDEO
            chip8::play(vm,clock,frames);
#else
            throw std::runtime_error("built without SDL2; use --debug or --cycles");
#endif
        }
    } catch (const std::exception& error) {
        std::cerr << "chip8: " << error.what() << '\n';
        return 1;
    }
}
