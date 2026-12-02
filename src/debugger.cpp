#include "tools.hpp"
#include <charconv>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace chip8 {
unsigned number(std::string_view text, int base) {
    if (base == 16 && text.starts_with("0x")) text.remove_prefix(2);
    unsigned n = 0;
    const auto [end, err] = std::from_chars(text.data(), text.data()+text.size(), n, base);
    if (err != std::errc{} || end != text.data()+text.size())
        throw std::invalid_argument("invalid number");
    return n;
}
void registers(const Machine& vm, std::ostream& out) {
    out << "PC=" << hex(vm.pc(),3) << " I=" << hex(vm.index(),3)
        << " DT=" << unsigned(vm.delay()) << " ST=" << unsigned(vm.sound())
        << (vm.waiting() ? " WAITING" : "") << '\n';
    for (unsigned i=0; i<16; ++i)
        out << "V" << hex(i,1) << "=" << hex(vm.registers()[i],2) << (i%8 == 7 ? '\n' : ' ');
}

void debugger(Machine& vm, Clock& clock, std::istream& in, std::ostream& out) {
    std::set<unsigned> breaks;
    bool stopped_at_break = false;
    const char* help = "step [N] | break HEX | delete HEX | continue [limit] | regs | screen | key HEX down/up | quit";
    out << help << '\n';
    std::string line;
    while (out << "chip8> " << std::flush, std::getline(in,line)) {
        std::istringstream input(line);
        std::string cmd, arg, state;
        if (!(input >> cmd)) continue;
        input >> arg;
        try {
            if (cmd == "quit") return;
            if (cmd == "help") out << help << '\n';
            else if (cmd == "regs") registers(vm,out);
            else if (cmd == "break" || cmd == "delete") {
                const unsigned addr = number(arg,16);
                if (addr >= 4095) throw std::invalid_argument("address must be 000..FFE");
                if (cmd == "break") breaks.insert(addr); else breaks.erase(addr);
                out << cmd << " $" << hex(addr,3) << '\n';
            } else if (cmd == "key") {
                input >> state;
                if (state != "down" && state != "up") throw std::invalid_argument("expected down or up");
                vm.key(number(arg,16), state == "down");
            } else if (cmd == "screen") {
                for (int y=0; y<height; ++y) {
                    for (int x=0; x<width; ++x) out << (vm.screen()[y*width+x] ? '#' : '.');
                    out << '\n';
                }
            } else if (cmd == "step" || cmd == "continue") {
                const bool run = cmd == "continue";
                const unsigned limit = arg.empty() ? (run ? 100000 : 1) : number(arg);
                if (limit > 10000000) throw std::invalid_argument("limit must be <= 10000000");
                unsigned slots = 0;
                for (; slots < limit; ++slots) {
                    if (run && breaks.contains(vm.pc()) && !stopped_at_break) {
                        stopped_at_break = true;
                        out << "breakpoint $" << hex(vm.pc(),3) << '\n';
                        break;
                    }
                    stopped_at_break = false;
                    if (run && vm.waiting()) { out << "waiting for key\n"; break; }
                    clock.cycle(vm);
                }
                out << "slots=" << slots << " PC=" << hex(vm.pc(),3) << '\n';
            } else out << "unknown command; type help\n";
        } catch (const std::exception& error) { out << "error: " << error.what() << '\n'; }
    }
}
}
