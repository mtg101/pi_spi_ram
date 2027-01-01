# The PC tests: builds the hardware-free files from ../src with the PC's own compiler
# (Visual Studio on Russell's PC, gcc on GitHub), not the Pico's. Nothing here needs the Pico SDK.
#
# Run through tools/run_tests.py, or by hand:
#     cmake -S tests -B build-tests
#     cmake --build build-tests
#     ctest --test-dir build-tests

cmake_minimum_required(VERSION 3.13)
project(pi_spi_ram_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Every program lands in one known folder, whichever compiler builds it.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER ${config} CONFIG)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG} ${CMAKE_BINARY_DIR}/bin)
endforeach()

# Our hardware-free files: add each new one here.
set(OUR_FILES
    ${CMAKE_CURRENT_LIST_DIR}/../src/bits.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/button.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/cues.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/draw.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/mod.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/packed.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/pictures.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/pitch.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/plasma.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/stars.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/player.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/scroller.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/silhouette.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/sine.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/sprites.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/text.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/tunes.c
    ${CMAKE_CURRENT_LIST_DIR}/../src/voice.c
)

# The silhouette film is made by a Python program at build time (tools/make_silhouette.py).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/silhouette_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/../tools/make_silhouette.py
            ${CMAKE_CURRENT_BINARY_DIR}/silhouette_data.c
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../tools/make_silhouette.py
    VERBATIM)
# Built once, as a little library every program links: many programs each making the same
# file at the same moment trip over one another.
add_library(silhouette_data STATIC ${CMAKE_CURRENT_BINARY_DIR}/silhouette_data.c)
target_include_directories(silhouette_data PRIVATE ../src)
link_libraries(silhouette_data)

# The still pictures, packed at build time the same way (tools/pack_pictures.py, which needs Pillow).
file(GLOB PICTURE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../pictures/*.png)
file(GLOB SPRITE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../sprites/*.png)
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/packed_data.c
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/../tools/pack_pictures.py
            ${CMAKE_CURRENT_BINARY_DIR}/packed_data.c ${PICTURE_FILES} --sprites ${SPRITE_FILES}
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../tools/pack_pictures.py ${PICTURE_FILES} ${SPRITE_FILES}
    VERBATIM)
add_library(packed_data STATIC ${CMAKE_CURRENT_BINARY_DIR}/packed_data.c)
target_include_directories(packed_data PRIVATE ../src)
link_libraries(packed_data)

# Unity, the test framework (someone else's code: see unity/LICENSE.txt).
add_library(unity STATIC unity/unity.c)
target_include_directories(unity PUBLIC unity)

# Strict warnings, as errors, on our own code (not on Unity).
if(MSVC)
    set(STRICT /W4 /WX /D_CRT_SECURE_NO_WARNINGS)
else()
    set(STRICT -Wall -Wextra -Werror)
endif()

# Unit tests.
add_executable(test_draw test_draw.c ${OUR_FILES})
target_include_directories(test_draw PRIVATE ../src)
target_compile_options(test_draw PRIVATE ${STRICT})
target_link_libraries(test_draw PRIVATE unity)

add_executable(test_mod test_mod.c ${OUR_FILES})
target_include_directories(test_mod PRIVATE ../src)
target_compile_options(test_mod PRIVATE ${STRICT})
target_link_libraries(test_mod PRIVATE unity)

add_executable(test_button test_button.c ${OUR_FILES})
target_include_directories(test_button PRIVATE ../src)
target_compile_options(test_button PRIVATE ${STRICT})
target_link_libraries(test_button PRIVATE unity)

add_executable(test_voice test_voice.c ${OUR_FILES})
target_include_directories(test_voice PRIVATE ../src)
target_compile_options(test_voice PRIVATE ${STRICT})
target_link_libraries(test_voice PRIVATE unity)

add_executable(test_player test_player.c ${OUR_FILES})
target_include_directories(test_player PRIVATE ../src)
target_compile_options(test_player PRIVATE ${STRICT})
target_link_libraries(test_player PRIVATE unity)

add_executable(test_pitch test_pitch.c ${OUR_FILES})
target_include_directories(test_pitch PRIVATE ../src)
target_compile_options(test_pitch PRIVATE ${STRICT})
target_link_libraries(test_pitch PRIVATE unity)

add_executable(test_bits test_bits.c ${OUR_FILES})
target_include_directories(test_bits PRIVATE ../src)
target_compile_options(test_bits PRIVATE ${STRICT})
target_link_libraries(test_bits PRIVATE unity)

add_executable(test_silhouette test_silhouette.c ${OUR_FILES})
target_include_directories(test_silhouette PRIVATE ../src)
target_compile_options(test_silhouette PRIVATE ${STRICT})
target_link_libraries(test_silhouette PRIVATE unity)

add_executable(test_tunes test_tunes.c ${OUR_FILES})
target_include_directories(test_tunes PRIVATE ../src)
target_compile_options(test_tunes PRIVATE ${STRICT})
target_link_libraries(test_tunes PRIVATE unity)

add_executable(test_packed test_packed.c ${OUR_FILES})
target_include_directories(test_packed PRIVATE ../src)
target_compile_options(test_packed PRIVATE ${STRICT})
target_link_libraries(test_packed PRIVATE unity)

add_executable(test_cues test_cues.c ${OUR_FILES})
target_include_directories(test_cues PRIVATE ../src)
target_compile_options(test_cues PRIVATE ${STRICT})
target_link_libraries(test_cues PRIVATE unity)

add_executable(test_sprites test_sprites.c ${OUR_FILES})
target_include_directories(test_sprites PRIVATE ../src)
target_compile_options(test_sprites PRIVATE ${STRICT})
target_link_libraries(test_sprites PRIVATE unity)

add_executable(test_scroller test_scroller.c ${OUR_FILES})
target_include_directories(test_scroller PRIVATE ../src)
target_compile_options(test_scroller PRIVATE ${STRICT})
target_link_libraries(test_scroller PRIVATE unity)

add_executable(test_plasma test_plasma.c ${OUR_FILES})
target_include_directories(test_plasma PRIVATE ../src)
target_compile_options(test_plasma PRIVATE ${STRICT})
target_link_libraries(test_plasma PRIVATE unity)

add_executable(test_stars test_stars.c ${OUR_FILES})
target_include_directories(test_stars PRIVATE ../src)
target_compile_options(test_stars PRIVATE ${STRICT})
target_link_libraries(test_stars PRIVATE unity)

# mod_play: plays a whole MOD tune into a .wav sound file (a tool, not a test).
add_executable(mod_play mod_play.c ${OUR_FILES})
target_include_directories(mod_play PRIVATE ../src)
target_compile_options(mod_play PRIVATE ${STRICT})

# mod_sample: plays one sample of a MOD tune into a .wav sound file (a tool, not a test).
add_executable(mod_sample mod_sample.c ${OUR_FILES})
target_include_directories(mod_sample PRIVATE ../src)
target_compile_options(mod_sample PRIVATE ${STRICT})

# mod_show: prints what is inside a MOD tune, read with our own reader (a tool, not a test).
add_executable(mod_show mod_show.c ${OUR_FILES})
target_include_directories(mod_show PRIVATE ../src)
target_compile_options(mod_show PRIVATE ${STRICT})

# Picture tests: writes frames for tools/picture_check.py to compare.
add_executable(frames frames.c ${OUR_FILES})
target_include_directories(frames PRIVATE ../src)
target_compile_options(frames PRIVATE ${STRICT})

enable_testing()
add_test(NAME test_draw COMMAND test_draw)
add_test(NAME test_mod COMMAND test_mod)
add_test(NAME test_button COMMAND test_button)
add_test(NAME test_voice COMMAND test_voice)
add_test(NAME test_player COMMAND test_player)
add_test(NAME test_pitch COMMAND test_pitch)
add_test(NAME test_bits COMMAND test_bits)
add_test(NAME test_silhouette COMMAND test_silhouette)
add_test(NAME test_tunes COMMAND test_tunes)
add_test(NAME test_packed COMMAND test_packed)
add_test(NAME test_cues COMMAND test_cues)
add_test(NAME test_sprites COMMAND test_sprites)
add_test(NAME test_scroller COMMAND test_scroller)
add_test(NAME test_plasma COMMAND test_plasma)
add_test(NAME test_stars COMMAND test_stars)
