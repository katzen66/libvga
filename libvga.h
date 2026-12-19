#ifndef _LIBVGA_H
#define _LIBVGA_H

#include <stdint.h>
#include <stdbool.h>

#define WIDTH 640
#define HEIGHT 480
#define FBSIZE WIDTH*HEIGHT/2 //(2 pixels per byte)

#define FBUF_WIDTH 320
#define FBUF_HEIGHT 240
#define FBUF_WORDS_PER_ROW 40

enum VGACOLOR
{
  BLACK = 0b00,
  RED = 0b100,
  GREEN = 0b010,
  YELLOW = 0b110,
  BLUE = 0b001,
  MAGENTA = 0b101,
  CYAN = 0b011,
  WHITE = 0b111,
};
void VGA_setpx(int x, int y, char color);
void VGA_initDisplay(int vsync_pin, int hsync_pin, int r_pin, bool useDMA, const uint32_t *fb);
void VGA_putFB(const uint32_t fbuf[]);
void VGA_putFB_DMA(const uint32_t fbuf[]);
void VGA_fillScreen(char color);
#endif
