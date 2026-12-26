cmake_minimum_required(VERSION 3.28)

include(${CMAKE_CURRENT_LIST_DIR}/tools/rp6502.cmake)

project(RPSopwith C CXX ASM)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_executable(RPSopwith)
rp6502_align(RPSopwith "XRAM_(?!KEYBOARD|GAMEPAD|PCM|SONG|TXT$|HUD_TXT$|SFX_DATA|GROUND_MAP|ART|COL_TILE).*")

rp6502_asset(RPSopwith help src/help.txt)

# The pictures, from tools/gen_art.py. They're committed: a build needs only Python's standard library.
rp6502_asset(RPSopwith new.bin images/new.bin)
rp6502_asset(RPSopwith old.bin images/old.bin)
rp6502_asset(RPSopwith light.bin images/light.bin)

# Music for the OPL2: VGMs from tools/gen_music.py, packed for src/music.c.
foreach(song Title Bogey Armentieres Garryowen Win Over)
    set(out ${CMAKE_CURRENT_BINARY_DIR}/${song}.opl)
    add_custom_command(
        OUTPUT ${out}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/mkopl.py ${CMAKE_CURRENT_SOURCE_DIR}/music/${song}.vgm ${out}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/mkopl.py ${CMAKE_CURRENT_SOURCE_DIR}/music/${song}.vgm
        VERBATIM
    )
    rp6502_asset(RPSopwith ${song}.opl ${out})
endforeach()

# Sound effects, from tools/gen_sfx.py: streams for the PSG, and samples.
rp6502_asset(RPSopwith XRAM(XRAM_SFX_DATA) music/sfx.bin)
# In the order of src/gen/sfx_ids.h
set(pcm boom crash blaze hit squawk moo)
list(TRANSFORM pcm PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/music/pcm/)
list(TRANSFORM pcm APPEND .wav)
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/pcm.bin
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/mkpcm.py ${CMAKE_CURRENT_BINARY_DIR}/pcm.bin ${pcm}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/mkpcm.py ${pcm}
    VERBATIM
)
rp6502_asset(RPSopwith pcm.bin ${CMAKE_CURRENT_BINARY_DIR}/pcm.bin)

rp6502_executable(RPSopwith DATA default RESET default)
# db: without one, the web player keeps no high scores.
rp6502_web(RPSopwith CONFIG [[
    title: 'Sopwith',
    db: 'RPSopwith',
]])

target_include_directories(RPSopwith PRIVATE src)
# For size: -O2 inlines more than fits.
target_compile_options(RPSopwith PRIVATE $<$<COMPILE_LANGUAGE:C>:-Oz -fno-unroll-loops -Wall -Wextra>)
target_link_options(RPSopwith PRIVATE -Oz -Wl,-mllvm,-inline-threshold=0)

target_sources(RPSopwith PRIVATE
    src/main.c
    src/sim.c
    src/gfx.c
    src/hud.c
    src/input.c
    src/save.c
    src/music.c
    src/opl.c
    src/sfx.c
    src/engine.c
    src/gen/assets.c
)
