#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <string>

namespace chip8 {
using Byte = std::uint8_t;
using Word = std::uint16_t;
constexpr Word origin = 0x200;
constexpr int width = 64, height = 32;
using Display = std::array<Byte, width * height>;

class Machine {
public:
    explicit Machine(std::span<const Byte> rom, unsigned seed = 1);
    void step();
    void tick();
    void key(unsigned index, bool pressed);
    Word pc() const { return pc_; }
    Word index() const { return index_; }
    Byte delay() const { return delay_; }
    Byte sound() const { return sound_; }
    const auto& registers() const { return v_; }
    const auto& screen() const { return pixels_; }
    bool waiting() const { return wait_register_.has_value(); }
    Byte read(unsigned address) const;

private:
    void require_range(unsigned address, unsigned length) const;
    void arithmetic(unsigned x, unsigned y, unsigned op);
    void miscellaneous(unsigned x, unsigned op);
    void draw(unsigned x, unsigned y, unsigned rows);

    std::array<Byte, 4096> ram_{};
    std::array<Byte, 16> v_{};
    std::array<Word, 16> stack_{};
    unsigned depth_ = 0;
    Word pc_ = origin, index_ = 0;
    Byte delay_ = 0, sound_ = 0;
    Display pixels_{};
    std::array<bool, 16> keys_{};
    std::optional<unsigned> wait_register_;
    std::mt19937 rng_;
};

// Each slot represents one CPU period, including slots spent waiting for a key.
class Clock {
public:
    explicit Clock(unsigned hz);
    void cycle(Machine& vm);
    unsigned hz() const { return hz_; }
private:
    unsigned hz_, phase_ = 0;
};

std::string hex(unsigned value, int digits);
}
