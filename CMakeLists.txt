cmake_minimum_required(VERSION 3.13)

# Pull in Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(libvga C CXX ASM)
pico_sdk_init()

add_executable(libvga
    libvga.c
)

# Generate header from the PIO bitbang program.
pico_generate_pio_header(hsync ${CMAKE_CURRENT_LIST_DIR}/hsync.pio)
pico_generate_pio_header(vsync ${CMAKE_CURRENT_LIST_DIR}/vsync.pio)

target_link_libraries(libvga
    hsync
    vsync
    pico_stdlib
    hardware_pio
)

# Enable USB stdio; disable UART stdio.
pico_enable_stdio_usb(libvga 1)
pico_enable_stdio_uart(libvga 0)

# Create UF2/bin/hex outputs.
pico_add_extra_outputs(libvga)
