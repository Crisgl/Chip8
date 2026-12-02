#include "tools.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace chip8;
namespace {
void check(bool ok, const char* what) { if (!ok) throw std::runtime_error(what); }
Machine program(std::initializer_list<Word> ops) {
    std::vector<Byte> bytes;
    for (auto op : ops) { bytes.push_back(op >> 8); bytes.push_back(op & 255); }
    return Machine(bytes);
}
void steps(Machine& vm, int n) { while (n-- > 0) vm.step(); }
void fault(Machine& vm) {
    const auto pc = vm.pc();
    try { vm.step(); }
    catch (const std::runtime_error&) { check(vm.pc()==pc,"fault PC changed"); return; }
    throw std::runtime_error("expected fault");
}
void call_return() {
    auto vm=program({0x2206,0x6109,0x1204,0x6003,0x00EE});
    steps(vm,4);
    check(vm.pc()==0x204 && vm.registers()[0]==3 && vm.registers()[1]==9,"call/return");
}
void flags() {
    struct Example { Word op; Byte a,b,value,flag; };
    for (auto t : std::initializer_list<Example>{
            {0x8014,255,2,1,1},{0x8014,1,2,3,0},{0x8015,7,7,0,1},
            {0x8015,2,7,251,0},{0x8017,8,3,251,0},{0x8017,2,7,5,1},
            {0x8016,3,8,1,1},{0x801E,128,3,0,1}}) {
        auto vm=program({Word(0x6000+t.a),Word(0x6100+t.b),t.op});
        steps(vm,3);
        check(vm.registers()[0]==t.value && vm.registers()[15]==t.flag,"arithmetic/flag");
    }
    auto vm=program({0x6FFF,0x6102,0x8F14});
    steps(vm,3); check(vm.registers()[15]==1,"VF wins when also destination");
}
void logic() {
    auto vm=program({0x6012,0x613C,0x8010,0x620F,0x8021,0x8023,0x8012,0x7001});
    steps(vm,8);
    check(vm.registers()[0]==0x31,"copy, OR, XOR, AND, immediate add");
}
void skip_jump() {
    auto vm=program({0x6002,0x6102,0x3002,0x6201,0x4003,0x6202,
                     0x5010,0x6203,0x9000,0xB214,0x6204,0x6255});
    steps(vm,8);
    check(vm.registers()[2]==0x55 && vm.pc()==0x218,"conditional skips and offset jump");
}
void memory() {
    auto vm=program({0x60FF,0x6112,0xA310,0xF033,0xA320,0xF155,0x6000,0x6100,0xF165,0xF11E,0xF129});
    steps(vm,4);
    check(vm.read(0x310)==2 && vm.read(0x311)==5 && vm.read(0x312)==5,"BCD 255");
    steps(vm,5);
    check(vm.registers()[0]==255 && vm.registers()[1]==18 && vm.index()==0x320,"memory round trip");
    vm.step(); check(vm.index()==0x332,"index addition");
    vm.step(); check(vm.index()==0x5A && vm.read(0x5A)==0xF0,"font digit 2");
}
void display() {
    auto vm=program({0x60FF,0x61FF,0xA050,0xD015,0xD015,0xD015,0x00E0});
    steps(vm,4);
    check(vm.screen().back()==1 && std::count(vm.screen().begin(),vm.screen().end(),1)==1,"edge clip");
    vm.step(); check(vm.screen().back()==0 && vm.registers()[15]==1,"XOR collision");
    steps(vm,2); check(std::count(vm.screen().begin(),vm.screen().end(),1)==0,"clear");
}
void keypad() {
    auto vm=program({0xF20A,0xE29E,0x6301,0xE2A1,0x6302,0x6303});
    vm.key(4,true); vm.step(); vm.key(4,true);
    check(vm.waiting(),"held key cannot satisfy new wait");
    vm.step(); check(vm.pc()==0x202,"blocked CPU must stay put");
    vm.key(4,false); vm.key(4,true); vm.step();
    check(vm.registers()[2]==4 && vm.pc()==0x206,"wait and pressed-key skip");
    vm.key(4,false); vm.step(); check(vm.pc()==0x20A,"released-key skip");
}
void timers() {
    for (unsigned hz : {30u,60u,700u,997u,1400u}) {
        auto vm=program({0x6078,0xF015,0xF018,0xF10A,0xF207});
        steps(vm,4); Clock c(hz);
        for (unsigned i=0; i<hz; ++i) c.cycle(vm);
        check(vm.delay()==60 && vm.sound()==60 && vm.waiting(),"60 ticks per second at every CPU speed");
        vm.key(1,true); vm.step(); check(vm.registers()[2]==60,"read delay timer");
        for (unsigned i=0; i<100; ++i) vm.tick();
        check(vm.delay()==0 && vm.sound()==0,"timers saturate");
    }
}
void faults() {
    for (Word op : {0x00EE,0xFFFF,0x5011,0x9123,0x8018,0xE101}) {
        auto vm=program({op}); fault(vm);
    }
    for (Word op : {0xF133,0xF155,0xF165,0xD012}) {
        auto vm=program({0xAFFF,op}); vm.step(); fault(vm);
    }
    auto overflow=program({0x2200}); steps(overflow,16); fault(overflow);
    auto fetch=program({0x1FFF}); fetch.step(); fault(fetch);
}
void random_mask() {
    auto a=program({0xC03F,0x1200}), b=program({0xC03F,0x1200});
    bool nonzero=false;
    for (int i=0; i<32; ++i) {
        steps(a,2); steps(b,2); nonzero |= a.registers()[0]!=0;
        check(a.registers()==b.registers() && a.registers()[0]<64,"seed and mask");
    }
    check(nonzero,"random stream stuck at zero");
}
void debug_commands() {
    auto vm=program({0x6001,0x7001,0x1202}); Clock c(700);
    std::istringstream in("break 202\ncontinue\nregs\ncontinue\nstep\nregs\ndelete 202\ncontinue 3\nquit\n");
    std::ostringstream out; debugger(vm,c,in,out);
    check(out.str().find("breakpoint $202")!=std::string::npos,"breakpoint missing");
    check(out.str().find("V0=01")!=std::string::npos && out.str().find("V0=03")!=std::string::npos,"step/resume");
    check(vm.pc()==0x202 && vm.registers()[0]==4,"bounded continue after delete");
}
}
int main() {
    using Test = std::pair<const char*,void(*)()>;
    int failed=0;
    for (auto [name, run] : std::initializer_list<Test>{
        {"call/return",call_return},{"arithmetic and flags",flags},{"logic",logic},{"skips and jumps",skip_jump},
        {"memory",memory},{"display",display},{"keyboard",keypad},{"timers",timers},
        {"fault handling",faults},{"seeded random",random_mask},{"debugger",debug_commands}}) {
        try { run(); std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& e) { ++failed; std::cerr << "FAIL " << name << ": " << e.what() << '\n'; }
    }
    return failed!=0;
}
