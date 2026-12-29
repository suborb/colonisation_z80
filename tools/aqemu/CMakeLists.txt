# The Aquarius+ emulator without its window, run from a script (headless.cpp).  Its source is not ours and not here:
#   git clone --depth 1 https://github.com/1stage/aquarius-plus ~/emu/aquarius-plus-src
#   cmake -S tools/aqemu -B build/aqemu && cmake --build build/aqemu -j6
cmake_minimum_required(VERSION 3.15)
project(aqemu LANGUAGES C CXX)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 17)
set(AQPLUS_SRC "$ENV{HOME}/emu/aquarius-plus-src/System/emulator" CACHE PATH "the emulator's source")
find_package(SDL2 REQUIRED)
set(E ${AQPLUS_SRC})
file(GLOB_RECURSE ESP ${E}/esp32/*.cpp ${E}/esp32/*.c)
file(GLOB CORES ${E}/fpga_cores/*.cpp ${E}/fpga_cores/aqms/*.cpp ${E}/fpga_cores/aq32/*.cpp ${E}/fpga_cores/aq32/cpu/*.cpp ${E}/fpga_cores/aqua-8/*.cpp)
add_executable(aqemu headless.cpp ${E}/Config.cpp ${E}/MemoryEditor.cpp ${E}/Version.cpp ${E}/lib/Common.cpp ${E}/fpga_cores/aqplus/AqpVideo.cpp ${CORES} ${ESP}
    ${E}/external/cjson/cJSON.c ${E}/external/imgui/imgui.cpp ${E}/external/imgui/imgui_draw.cpp ${E}/external/imgui/imgui_tables.cpp ${E}/external/imgui/imgui_widgets.cpp
    ${E}/external/libz80/z80.c ${E}/external/lodepng/lodepng.cpp ${E}/external/tinyfiledialogs/tinyfiledialogs.cpp)
target_include_directories(aqemu PRIVATE ${E}/esp32/mocks ${E} ${E}/lib ${E}/fpga_cores ${E}/esp32 ${E}/esp32/FpgaCores ${E}/esp32/HID ${E}/esp32/VFS ${E}/esp32/USB
    ${E}/external/cjson ${E}/external/imgui ${E}/external/libz80 ${E}/external/lodepng ${E}/external/tinyfiledialogs ${E}/external/xz ${SDL2_INCLUDE_DIRS})
target_compile_definitions(aqemu PRIVATE EMULATOR)
target_compile_options(aqemu PRIVATE -w)
target_link_libraries(aqemu PRIVATE SDL2::SDL2)
