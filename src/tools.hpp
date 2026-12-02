#pragma once
#include "machine.hpp"
#include <iosfwd>
#include <string_view>

namespace chip8 {
unsigned number(std::string_view text, int base = 10);
void registers(const Machine& vm, std::ostream& out);
void debugger(Machine& vm, Clock& clock, std::istream& in, std::ostream& out);
void play(Machine& vm, Clock& clock, unsigned frame_limit = 0);
}
