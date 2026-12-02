#include "machine.hpp"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace chip8 {
namespace {
constexpr Byte font[] = {
    0xF0,0x90,0x90,0x90,0xF0, 0x20,0x60,0x20,0x20,0x70,
    0xF0,0x10,0xF0,0x80,0xF0, 0xF0,0x10,0xF0,0x10,0xF0,
    0x90,0x90,0xF0,0x10,0x10, 0xF0,0x80,0xF0,0x10,0xF0,
    0xF0,0x80,0xF0,0x90,0xF0, 0xF0,0x10,0x20,0x40,0x40,
    0xF0,0x90,0xF0,0x90,0xF0, 0xF0,0x90,0xF0,0x10,0xF0,
    0xF0,0x90,0xF0,0x90,0x90, 0xE0,0x90,0xE0,0x90,0xE0,
    0xF0,0x80,0x80,0x80,0xF0, 0xE0,0x90,0x90,0x90,0xE0,
    0xF0,0x80,0xF0,0x80,0xF0, 0xF0,0x80,0xF0,0x80,0x80
};
void invalid() { throw std::runtime_error("unsupported opcode"); }
}

std::string hex(unsigned value, int digits) {
    std::ostringstream out;
    out << std::uppercase << std::hex << std::setfill('0') << std::setw(digits) << value;
    return out.str();
}

Machine::Machine(std::span<const Byte> rom, unsigned seed) : rng_(seed) {
    if (rom.empty() || rom.size() > ram_.size() - origin)
        throw std::runtime_error("ROM must contain 1 to 3584 bytes");
    std::copy(std::begin(font), std::end(font), ram_.begin() + 0x50);
    std::copy(rom.begin(), rom.end(), ram_.begin() + origin);
}

void Machine::require_range(unsigned address, unsigned length) const {
    if (address > ram_.size() || length > ram_.size() - address)
        throw std::runtime_error("memory access outside 4 KiB");
}
Byte Machine::read(unsigned address) const {
    require_range(address, 1);
    return ram_[address];
}

void Machine::key(unsigned index, bool pressed) {
    if (index >= keys_.size()) throw std::out_of_range("invalid keypad index");
    if (pressed && !keys_[index] && wait_register_) {
        v_[*wait_register_] = static_cast<Byte>(index);
        wait_register_.reset();
    }
    keys_[index] = pressed;
}
void Machine::tick() {
    if (delay_) --delay_;
    if (sound_) --sound_;
}

void Machine::arithmetic(unsigned x, unsigned y, unsigned op) {
    const unsigned a = v_[x], b = v_[y];
    switch (op) {
    case 0: v_[x] = b; break;
    case 1: v_[x] = a | b; break;
    case 2: v_[x] = a & b; break;
    case 3: v_[x] = a ^ b; break;
    case 4: v_[x] = static_cast<Byte>(a+b); v_[15] = a+b > 255; break;
    case 5: v_[x] = static_cast<Byte>(a-b); v_[15] = a >= b; break;
    case 6: v_[x] = a >> 1; v_[15] = a & 1; break;
    case 7: v_[x] = static_cast<Byte>(b-a); v_[15] = b >= a; break;
    case 0xE: v_[x] = static_cast<Byte>(a << 1); v_[15] = a >> 7; break;
    default: invalid();
    }
}

void Machine::draw(unsigned x, unsigned y, unsigned rows) {
    require_range(index_, rows);
    const int left = v_[x] % width, top = v_[y] % height;
    v_[15] = 0;
    for (unsigned row = 0; row < rows && top + static_cast<int>(row) < height; ++row) {
        for (int bit = 0; bit < 8 && left + bit < width; ++bit) {
            if (!(ram_[index_ + row] & (0x80 >> bit))) continue;
            auto& pixel = pixels_[(top + row) * width + left + bit];
            v_[15] |= pixel;
            pixel ^= 1;
        }
    }
}

void Machine::miscellaneous(unsigned x, unsigned op) {
    switch (op) {
    case 0x07: v_[x] = delay_; break;
    case 0x0A: wait_register_ = x; break;
    case 0x15: delay_ = v_[x]; break;
    case 0x18: sound_ = v_[x]; break;
    case 0x1E: index_ = (index_ + v_[x]) & 0xFFF; break;
    case 0x29: index_ = 0x50 + 5 * (v_[x] & 15); break;
    case 0x33:
        require_range(index_, 3);
        ram_[index_] = v_[x] / 100;
        ram_[index_+1] = (v_[x] / 10) % 10;
        ram_[index_+2] = v_[x] % 10;
        break;
    case 0x55:
        require_range(index_, x+1);
        std::copy_n(v_.begin(), x+1, ram_.begin()+index_);
        break;
    case 0x65:
        require_range(index_, x+1);
        std::copy_n(ram_.begin()+index_, x+1, v_.begin());
        break;
    default: invalid();
    }
}

void Machine::step() {
    if (waiting()) return;
    const auto address = pc_;
    require_range(pc_, 2);
    const Word op = (ram_[pc_] << 8) | ram_[pc_+1];
    const unsigned nnn = op & 0xFFF, x = (op >> 8) & 15, y = (op >> 4) & 15;
    const unsigned kk = op & 255, n = op & 15;
    pc_ += 2;
    try {
        switch (op >> 12) {
        case 0:
            if (op == 0x00E0) pixels_.fill(0);
            else if (op == 0x00EE) {
                if (!depth_) throw std::runtime_error("return with empty stack");
                pc_ = stack_[--depth_];
            } else invalid();
            break;
        case 1: pc_ = nnn; break;
        case 2:
            if (depth_ == stack_.size()) throw std::runtime_error("call stack full");
            stack_[depth_++] = pc_; pc_ = nnn; break;
        case 3: if (v_[x] == kk) pc_ += 2; break;
        case 4: if (v_[x] != kk) pc_ += 2; break;
        case 5: case 9:
            if (n != 0) invalid();
            if ((v_[x] == v_[y]) == ((op >> 12) == 5)) pc_ += 2;
            break;
        case 6: v_[x] = kk; break;
        case 7: v_[x] = static_cast<Byte>(v_[x] + kk); break;
        case 8: arithmetic(x,y,n); break;
        case 0xA: index_ = nnn; break;
        case 0xB: pc_ = (nnn + v_[0]) & 0xFFF; break;
        case 0xC: v_[x] = (rng_() >> 24) & kk; break;
        case 0xD: draw(x,y,n); break;
        case 0xE:
            if (kk != 0x9E && kk != 0xA1) invalid();
            if (keys_[v_[x] & 15] == (kk == 0x9E)) pc_ += 2;
            break;
        case 0xF: miscellaneous(x,kk); break;
        }
    } catch (const std::runtime_error& error) {
        pc_ = address;
        throw std::runtime_error("PC=$" + hex(pc_,3) + " opcode=$" + hex(op,4) + ": " + error.what());
    }
}

Clock::Clock(unsigned hz) : hz_(hz) {
    if (hz == 0 || hz > 100000) throw std::invalid_argument("Hz must be 1..100000");
}
void Clock::cycle(Machine& vm) {
    vm.step();
    phase_ += 60;
    while (phase_ >= hz_) {
        vm.tick();
        phase_ -= hz_;
    }
}
}
