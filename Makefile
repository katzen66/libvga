.PHONY: all build lsp clean flash

all: build

build: build/libvga.uf2

lsp: lsp/compile_commands.json

clean:
	rm -rf build lsp

SDK_CMAKE = -DCMAKE_SYSTEM_NAME=Generic \
	-DCMAKE_C_COMPILER=/usr/sbin/arm-none-eabi-gcc \
	-DCMAKE_CXX_COMPILER=/usr/sbin/arm-none-eabi-g++ \
	-DCMAKE_ASM_COMPILER=/usr/sbin/arm-none-eabi-gcc \
	-DPICO_SDK_PATH=/usr/share/pico-sdk \
	-DPICO_PLATFORM=rp2040

SOURCES = main.c vga.pio

build/libvga.uf2: $(SOURCES) CMakeLists.txt pico_sdk_import.cmake
	cmake -B build $(SDK_CMAKE) && cmake --build build

lsp/compile_commands.json: $(SOURCES) CMakeLists.txt pico_sdk_import.cmake
	cmake -B lsp $(SDK_CMAKE) -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

flash: build/libvga.uf2
	cp build/libvga.uf2 /run/media/katzen/RPI-RP2/
