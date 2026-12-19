.PHONY: all build lsp clean flash

all: build

build: build/vga_demo.uf2

lsp: lsp/compile_commands.json

clean:
	rm -rf build lsp

SDK_CMAKE = -DCMAKE_SYSTEM_NAME=Generic \
	-DCMAKE_C_COMPILER=/usr/sbin/arm-none-eabi-gcc \
	-DCMAKE_CXX_COMPILER=/usr/sbin/arm-none-eabi-g++ \
	-DCMAKE_ASM_COMPILER=/usr/sbin/arm-none-eabi-gcc \
	-DPICO_SDK_PATH=/usr/share/pico-sdk \
	-DPICO_PLATFORM=rp2040

SOURCES = libvga.c demo.c libvga.h img.h pio/*

build/vga_demo.uf2: $(SOURCES) CMakeLists.txt pico_sdk_import.cmake
	cmake -B build $(SDK_CMAKE) -DCMAKE_EXPORT_COMPILE_COMMANDS=ON && cmake --build build

flash: build/vga_demo.uf2
	cp build/vga_demo.uf2 /run/media/katzen/RPI-RP2/
