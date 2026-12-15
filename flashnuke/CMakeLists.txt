cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/pbc/boards)
set(PICO_BOARD pbc_plus CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(flashnuke C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_subdirectory(pbc)

add_executable(flashnuke main.c)
target_link_libraries(flashnuke pbc hardware_flash hardware_sync)
target_compile_options(flashnuke PRIVATE -Wall -Wextra)

# Läuft ganz aus dem RAM: nur so kann es den Flash unter sich löschen.
pico_set_binary_type(flashnuke no_flash)

pico_enable_stdio_usb(flashnuke 0)
pico_enable_stdio_uart(flashnuke 0)
pico_add_extra_outputs(flashnuke)
