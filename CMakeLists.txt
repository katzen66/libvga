cmake_minimum_required(VERSION 3.13)

# Pull in Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(libvga C CXX ASM)
pico_sdk_init()

add_library(vga STATIC
    libvga.c
)

# Generate headers from PIO programs.
pico_generate_pio_header(vga ${CMAKE_CURRENT_LIST_DIR}/pio/hsync.pio)
pico_generate_pio_header(vga ${CMAKE_CURRENT_LIST_DIR}/pio/vsync.pio)
pico_generate_pio_header(vga ${CMAKE_CURRENT_LIST_DIR}/pio/rgb.pio)

target_link_libraries(vga PUBLIC
    pico_stdlib
    hardware_dma
    hardware_pio
)

target_include_directories(vga PUBLIC ${CMAKE_CURRENT_LIST_DIR})

add_executable(vga_demo
    demo.c
)

target_link_libraries(vga_demo
    vga
)

# Enable USB stdio; disable UART stdio.
pico_enable_stdio_usb(vga_demo 1)
pico_enable_stdio_uart(vga_demo 0)

# Create UF2/bin/hex outputs.
pico_add_extra_outputs(vga_demo)
