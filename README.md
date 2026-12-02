# CHIP-8 debugger

A C++20 CHIP-8 emulator with a graphical player, a deterministic terminal debugger, and an original playable ROM. Pixel Pilot puts a small ship on a 64 × 32 display. Steer it into the hollow diamond to score. The score is a hexadecimal digit in the upper left. The first target is six moves to the right.

## Play on Windows x64

Extract the entire Windows download, then open **Jugar.cmd**. Use **W A S D** to move and **Esc** to quit. Hold D briefly to collect the first target. Open **Depurar.cmd** for the debugger. Keep chip8.exe and SDL2.dll together.

In PowerShell, from the extracted Windows package:

```powershell
.\chip8.exe .\roms\pixel-pilot.ch8
.\chip8.exe .\roms\pixel-pilot.ch8 --cycles 16
.\chip8.exe .\roms\pixel-pilot.ch8 --debug
```

The second command runs a deterministic check without opening a window. Its last line should be `pixels=24`. Supply any compatible raw ROM path to play a different program. `--hz N` changes CPU slots per second (default 700). `--seed N` sets the deterministic random generator (default 1). `--frames N` closes the graphical player after N rendered frames.

## Try the debugger

Start with a fresh ROM in debug mode and enter one command per line:

```
break 20A
continue
regs
step 9
screen
quit
```

At the breakpoint, PC is 20A (hex), V0 and V1 are 10, and V2 is 28. The next nine instructions clear the screen and draw the ship, target and score. The listing in `roms/pixel-pilot.lst` identifies every address. For another experiment, `tests/collect-target.commands` holds the right key across six frames, releases it and inspects the score in V4.

| Command | Behavior |
| --- | --- |
| step [N] | Advance N CPU slots (default 1), including timer progression. |
| break HEX / delete HEX | Add or remove an execution breakpoint. Addresses default to hexadecimal. |
| continue [N] | Stop before the next breakpoint, when waiting for a key, or after N slots (default 100000). Continuing from a breakpoint executes that instruction once. |
| regs / screen | Print registers and timers, or the 64 × 32 display. |
| key HEX down / key HEX up | Send a virtual keypad transition. |
| help / quit | Show commands or exit. |

The debugger advances virtual time only while executing slots. At a key wait, `step N` can advance timers. Switch between the window and the debugger by starting a fresh run.

## Build from source

Use a C++20 compiler and CMake 3.16 or later. The graphical player also needs the SDL2 development package and its CMake configuration.

On Linux with SDL2 development files installed:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
(cd build && ctest --output-on-failure)
./build/chip8 roms/pixel-pilot.ch8
```

On Windows x64 with Visual Studio's C++ desktop workload, run the following in Developer PowerShell from the repository root. If SDL2 is missing, the first configuration downloads and verifies the official Visual C++ development package. An existing SDL2 installation can be selected with `-DSDL2_DIR=...`.

```powershell
cmake -S . -B build-vs -A x64
cmake --build build-vs --config Release
Push-Location build-vs
ctest -C Release --output-on-failure
Pop-Location
.\build-vs\Release\chip8.exe .\roms\pixel-pilot.ch8
```

For a dependency-free headless build, configure with `-DCHIP8_VIDEO=OFF`. The terminal debugger and ROM tests work in this configuration.

## Architecture and compatibility

- **Machine** owns the 4 KiB address space, stack, registers, keypad, timers and XOR framebuffer. ROMs start at 0x200, and the 16 built-in font digits start at 0x050. Memory and stack boundaries are checked. Unsupported opcodes report their address and opcode.
- **Clock** accumulates integer phase to generate 60 timer ticks per virtual second independently of the selected CPU frequency. The GUI converts wall time into CPU slots. Real-time gaps longer than 250 ms are capped on resume.
- **Player** uses SDL2 for input, rendering and a 440 Hz square-wave buzzer. Loss of keyboard focus releases held keys. A missing audio device allows silent play.
- **Interpreter profile:** base CHIP-8, 64 × 32. Shifts use Vx; register transfers preserve I; Bnnn uses V0. Logic operations preserve VF unless VF is their destination. Starting sprite coordinates wrap and overflowing pixels clip. Fx0A consumes the next fresh key-down. Index addition wraps to 12 bits. 0nnn machine calls and extended Super-CHIP/XO instructions are unsupported.
- **Key layout:** the physical rows `1234 / QWER / ASDF / ZXCV` map to the virtual keypad `123C / 456D / 789E / A0BF`.

## Verification

CTest runs the core/debugger suite, the ROM display check and the first-target gameplay test. Graphical builds also exercise a short SDL session using dummy video and audio devices. The CPU suite covers arithmetic flags, register aliasing, conditional branches, stack errors, memory transfers, drawing collisions, key waits, deterministic random masks, and timer progression across five CPU frequencies.

Instruction reference: [Cowgod's CHIP-8 Technical Reference](https://devernay.free.fr/hacks/chip8/C8TECH10.HTM).
