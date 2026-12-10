# pbc_link — two PicoBoy Color Plus over the USB-C cable (D+/D- as a
# clocked two-wire line, no USB protocol). See pbc_link.c.
#
# Picked up via USER_C_MODULES from boards/PBC_PLUS/mpconfigboard.cmake.

add_library(usermod_pbc_link INTERFACE)

target_sources(usermod_pbc_link INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/pbc_link.c
    ${CMAKE_CURRENT_LIST_DIR}/usblink.c
)

target_include_directories(usermod_pbc_link INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(usermod_pbc_link INTERFACE
    hardware_resets
    hardware_clocks
    hardware_sync
    pico_time
    pico_unique_id
)

target_link_libraries(usermod INTERFACE usermod_pbc_link)
