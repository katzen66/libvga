/* Generated from: test.bmp */
/* Size: 320x240, threshold: 128, invert: False, order: lsb-first */
/* 4 bits/pixel: 1->0xF, 0->0x0; 8 pixels packed per uint32_t, row padded to uint32_t */
#include "pico/stdlib.h"
#include "libvga.h"
#include "hardware/pio.h"
#include "hsync.pio.h"
#include "vsync.pio.h"
#include "rgb.pio.h"
#include "img.h"

#define H_ACTIVE 655   // (active + frontporch - 1) - one cycle delay for mov
#define V_ACTIVE 479   // (active - 1)

#define H_WAIT WIDTH+16 -1
#define V_WAIT HEIGHT -1
#define RGB_ACTIVE WIDTH/2 -1
char fb[WIDTH/2][HEIGHT/2];

void VGA_initDisplay(int vsync_pin, int hsync_pin, int r_pin)
{
  (void)r_pin;

  PIO pio = pio1;

  uint hsync_offset = pio_add_program(pio, &hsync_program);
  uint vsync_offset = pio_add_program(pio, &vsync_program);
  uint rgb_offset = pio_add_program(pio, &rgb_program);


  uint hsync_sm = 0;
  uint vsync_sm = 1;
  uint rgb_sm = 2;


  hsync_init(pio, hsync_sm, hsync_offset, hsync_pin);
  vsync_init(pio, vsync_sm, vsync_offset, vsync_pin);
  rgb_init(pio, rgb_sm, rgb_offset, r_pin);

  pio_interrupt_clear(pio, 2);
  pio_interrupt_clear(pio, 1);

  pio_sm_put_blocking(pio, vsync_sm, 522);
  pio_sm_put_blocking(pio, rgb_sm, FBUF_WIDTH-1);
  pio_enable_sm_mask_in_sync(pio, (1u << hsync_sm) | (1u << vsync_sm) | (1u << rgb_sm));

}

int main(void)
{
  VGA_initDisplay(16, 17, 18);
  while (true) {
    
/*    for(int y = 0; y < 480; y++)
    {
      for(int x = 0; x < 640; x++)
        pio_sm_put_blocking(pio0, 2, 0xFFFF0000);
      for(int x = 0; x < 96+16+48; x++)
        pio_sm_put_blocking(pio0, 2, 0x00000000);
    }
    for(int y = 0; y < 10+2+33; y++)
    {
      for(int x = 0; x < 640; x++)
        pio_sm_put_blocking(pio0, 2, 0x0000000);
    }*/
    for(uint8_t i=0; i<33; i++) for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(pio1, 2, 0);
    for(uint8_t i=0; i<FBUF_HEIGHT;i++)
    {
      (void)fbuf[i][i];
      for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(pio1, 2, fbuf[i][j]);
      for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(pio1, 2, fbuf[i][j]);
    }
    for(uint8_t i=0; i<12; i++) for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(pio1, 2, 0);
    tight_loop_contents();
  }
}
