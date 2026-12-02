#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "tools.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <iostream>
#include <stdexcept>

namespace chip8 {
namespace {
struct Session {
    Session() {
        SDL_SetMainReady();
        if (SDL_Init(SDL_INIT_VIDEO) != 0) throw std::runtime_error(SDL_GetError());
    }
    ~Session() { SDL_Quit(); }
};
struct Tone {
    unsigned phase = 0;
    SDL_AudioDeviceID device = 0;
    static void SDLCALL fill(void* user, Uint8* data, int length) {
        auto& tone = *static_cast<Tone*>(user);
        for (int i=0; i<length; ++i) {
            data[i] = tone.phase < 24000 ? 144 : 112;
            tone.phase = (tone.phase + 440) % 48000;
        }
    }
    Tone() {
        SDL_AudioSpec spec{};
        spec.freq = 48000; spec.format = AUDIO_U8; spec.channels = 1; spec.samples = 512;
        spec.callback = fill; spec.userdata = this;
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0)
            device = SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
        if (!device) std::cerr << "Audio unavailable; continuing silently.\n";
    }
    ~Tone() { if (device) SDL_CloseAudioDevice(device); }
};
constexpr std::array<SDL_Scancode,16> layout = {
    SDL_SCANCODE_X,SDL_SCANCODE_1,SDL_SCANCODE_2,SDL_SCANCODE_3,
    SDL_SCANCODE_Q,SDL_SCANCODE_W,SDL_SCANCODE_E,SDL_SCANCODE_A,
    SDL_SCANCODE_S,SDL_SCANCODE_D,SDL_SCANCODE_Z,SDL_SCANCODE_C,
    SDL_SCANCODE_4,SDL_SCANCODE_R,SDL_SCANCODE_F,SDL_SCANCODE_V
};
}
void play(Machine& vm, Clock& clock, unsigned frame_limit) {
    Session sdl;
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("CHIP-8  |  Esc: quit",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                         width*12,height*12,SDL_WINDOW_RESIZABLE), SDL_DestroyWindow);
    if (!window) throw std::runtime_error(SDL_GetError());
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(),-1,0), SDL_DestroyRenderer);
    if (!renderer) throw std::runtime_error(SDL_GetError());
    SDL_RenderSetLogicalSize(renderer.get(),width,height);
    Tone tone;
    using namespace std::chrono;
    auto previous = steady_clock::now();
    std::int64_t credit = 0;
    unsigned frames = 0;
    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) return;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
                for (unsigned k=0; k<16; ++k) vm.key(k,false);
            if (event.type != SDL_KEYDOWN && event.type != SDL_KEYUP) continue;
            const auto code = event.key.keysym.scancode;
            if (code == SDL_SCANCODE_ESCAPE && event.type == SDL_KEYDOWN) return;
            const auto found = std::find(layout.begin(),layout.end(),code);
            if (found != layout.end() && !event.key.repeat)
                vm.key(static_cast<unsigned>(found-layout.begin()),event.type == SDL_KEYDOWN);
        }
        const auto now = steady_clock::now();
        // Treat long suspensions as pauses to avoid a burst of stale input.
        const auto elapsed = std::min(duration_cast<nanoseconds>(now-previous),nanoseconds(250000000));
        previous = now;
        credit += elapsed.count()*clock.hz();
        while (credit >= 1000000000) { clock.cycle(vm); credit -= 1000000000; }
        if (tone.device) SDL_PauseAudioDevice(tone.device, vm.sound() == 0);
        SDL_SetRenderDrawColor(renderer.get(),14,24,30,255);
        SDL_RenderClear(renderer.get());
        SDL_SetRenderDrawColor(renderer.get(),100,245,180,255);
        for (int y=0; y<height; ++y)
            for (int x=0; x<width; ++x)
                if (vm.screen()[y*width+x]) SDL_RenderDrawPoint(renderer.get(),x,y);
        SDL_RenderPresent(renderer.get());
        if (frame_limit && ++frames >= frame_limit) return;
        SDL_Delay(8);
    }
}
}
