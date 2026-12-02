cmake_minimum_required(VERSION 3.16)
project(chip8_debugger VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(CHIP8_VIDEO "Build the graphical SDL2 player" ON)

add_library(chip8_core src/machine.cpp src/debugger.cpp)
target_include_directories(chip8_core PUBLIC src)
add_executable(chip8 src/main.cpp)
target_link_libraries(chip8 PRIVATE chip8_core)

if(CHIP8_VIDEO)
    if(MSVC AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|X86|x86)$")
        find_package(SDL2 CONFIG QUIET)
        if(NOT SDL2_FOUND)
            include(FetchContent)
            if(POLICY CMP0135)
                cmake_policy(SET CMP0135 NEW)
            endif()
            FetchContent_Declare(chip8_sdl2_sdk
                URL https://www.libsdl.org/release/SDL2-devel-2.32.4-VC.zip
                URL_HASH SHA256=28681dbef9c31a2bb4af6cbda90fdabc27c7415d65b9393da83d5abd12c4a265
            )
            FetchContent_MakeAvailable(chip8_sdl2_sdk)
            find_package(SDL2 CONFIG REQUIRED
                PATHS "${chip8_sdl2_sdk_SOURCE_DIR}/cmake" NO_DEFAULT_PATH)
        endif()
    else()
        find_package(SDL2 CONFIG REQUIRED)
    endif()
    target_sources(chip8 PRIVATE src/video.cpp)
    target_link_libraries(chip8 PRIVATE SDL2::SDL2)
    target_compile_definitions(chip8 PRIVATE CHIP8_VIDEO=1)
    if(WIN32)
        add_custom_command(TARGET chip8 POST_BUILD COMMAND ${CMAKE_COMMAND} -E
            copy_if_different $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:chip8>)
    endif()
endif()

enable_testing()
add_executable(chip8_tests tests/core_tests.cpp)
target_link_libraries(chip8_tests PRIVATE chip8_core)
add_test(NAME core COMMAND chip8_tests)
set(demo "${CMAKE_CURRENT_SOURCE_DIR}/roms/pixel-pilot.ch8")
add_test(NAME demo COMMAND chip8 "${demo}" --cycles 16)
set_tests_properties(demo PROPERTIES PASS_REGULAR_EXPRESSION "pixels=24")
if(CHIP8_VIDEO)
    add_test(NAME graphical_smoke COMMAND chip8 "${demo}" --frames 4)
    set_tests_properties(graphical_smoke PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endif()
add_test(NAME collect_first_target COMMAND ${CMAKE_COMMAND}
    "-Dplayer=$<TARGET_FILE:chip8>" "-Drom=${demo}"
    "-Dcommands=${CMAKE_CURRENT_SOURCE_DIR}/tests/collect-target.commands"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/demo.cmake")
