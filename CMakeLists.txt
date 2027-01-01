# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.0)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.0)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(pi_spi_ram C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Our own files. src/main.c and the files that touch the Pico's hardware are built only here;
# the hardware-free ones (bits.c, draw.c, packed.c and the like) are also built on the PC by tests/CMakeLists.txt.
set(OUR_FILES
    src/main.c
    src/stage.c
    src/demo_ball.c
    src/demo_scroll.c
    src/demo_mixed.c
    src/demo_tricks.c
    src/demo_scenes.c
    src/demo_cues.c
    src/cues.c
    src/demo_quiet.c
    src/demo_music.c
    src/mod.c
    src/pitch.c
    src/player.c
    src/tunes.c
    src/voice.c
    src/scenes.c
    src/scene_ball.c
    src/scene_scroll.c
    src/scene_mono.c
    src/scene_silhouette.c
    src/scene_interlace.c
    src/scene_logos.c
    src/scene_sprites.c
    src/sprites.c
    src/scene_scroller.c
    src/scroller.c
    src/sine.c
    src/scene_plasma.c
    src/plasma.c
    src/scene_stars.c
    src/stars.c
    src/packed.c
    src/silhouette.c
    src/bits.c
    src/button.c
    src/draw.c
    src/pictures.c
    src/text.c
    src/screen.c
    )

# The silhouette scene's film is made by a Python program at build time (tools/make_silhouette.py),
# as a C file of numbers in the build folder. It is big, so it is never committed.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/silhouette_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/make_silhouette.py
            ${CMAKE_CURRENT_BINARY_DIR}/silhouette_data.c
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tools/make_silhouette.py
    VERBATIM)

# The tunes: each MOD file in tunes/ becomes a table of bytes in the program (tools/embed_tunes.py).
file(GLOB TUNE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tunes/*.mod)
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/tunes_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/embed_tunes.py
            ${CMAKE_CURRENT_BINARY_DIR}/tunes_data.c ${TUNE_FILES}
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tools/embed_tunes.py ${TUNE_FILES}
    VERBATIM)

# The still pictures and the sprite sheets: each PNG in pictures/ and sprites/ is packed into the program (tools/pack_pictures.py,
# which needs Pillow: pip install pillow).
file(GLOB PICTURE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/pictures/*.png)
file(GLOB SPRITE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/sprites/*.png)
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/packed_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/pack_pictures.py
            ${CMAKE_CURRENT_BINARY_DIR}/packed_data.c ${PICTURE_FILES} --sprites ${SPRITE_FILES}
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tools/pack_pictures.py ${PICTURE_FILES} ${SPRITE_FILES}
    VERBATIM)

add_executable(pi_spi_ram ${OUR_FILES} ${CMAKE_CURRENT_BINARY_DIR}/silhouette_data.c
               ${CMAKE_CURRENT_BINARY_DIR}/tunes_data.c ${CMAKE_CURRENT_BINARY_DIR}/packed_data.c)
target_include_directories(pi_spi_ram PRIVATE src)

# Strict warnings, as errors, on our own files only (the SDK's files keep the SDK's settings).
set_source_files_properties(${OUR_FILES} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")

pico_set_program_name(pi_spi_ram "pi_spi_ram")
pico_set_program_version(pi_spi_ram "0.1")

# Messages (printf) go out both ways:
#  - UART: pins GP0/GP1, read through the debug probe
#  - USB: the Pico's own USB cable, as a serial port
pico_enable_stdio_uart(pi_spi_ram 1)
pico_enable_stdio_usb(pi_spi_ram 1)

# pico_cyw43_arch_none: the wireless chip, only because the onboard LED hangs off it
# hardware_spi: the Pico's SPI unit, which sends the bytes to the screen
# hardware_pwm: the Pico's pulse timers, which dim the screen's backlight
target_link_libraries(pi_spi_ram
    pico_stdlib
    pico_cyw43_arch_none
    hardware_spi
    hardware_pwm
    )

# The megademo's scenes all run from the same stretch of RAM, one at a time (src/scenes.h).
# The linker is told how in link/section_extra_post_data.incl: the Pico SDK's linker script
# reads a file of that name, empty in the SDK, and this says to look in our folder first.
pico_add_linker_script_override_path(pi_spi_ram ${CMAKE_CURRENT_LIST_DIR}/link FILES section_extra_post_data.incl)

# create map/bin/hex/uf2 files
pico_add_extra_outputs(pi_spi_ram)

# After every build: say where the memory went (RAM and flash, ours and everyone else's),
# save it as memory-report.txt, and fail the build if a function of ours landed in flash.
#
# An experiment, off unless asked for: cmake -DOUR_CODE_IN_FLASH=ON leaves our functions in flash
# (src/ram.h), to measure how much slower they run there. That build gets no memory report and
# no check, and is never the one to keep: go back with -DOUR_CODE_IN_FLASH=OFF.
option(OUR_CODE_IN_FLASH "Experiment: leave our own functions in flash, not RAM" OFF)
if(OUR_CODE_IN_FLASH)
    target_compile_definitions(pi_spi_ram PRIVATE OUR_CODE_IN_FLASH=1)
    message(WARNING "OUR_CODE_IN_FLASH is on: our code runs from flash. For measuring only.")
endif()

if(OUR_CODE_IN_FLASH)
elseif(Python3_Interpreter_FOUND)
    add_custom_command(TARGET pi_spi_ram POST_BUILD
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/mem_report.py
                --map ${CMAKE_CURRENT_BINARY_DIR}/pi_spi_ram.elf.map --check --colour always
        VERBATIM)
else()
    message(WARNING "Python 3 not found: no memory report after the build (tools/mem_report.py)")
endif()
