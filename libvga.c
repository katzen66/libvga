/* Generated from: test.bmp */
/* Size: 320x240, threshold: 128, invert: False, order: lsb-first */
/* 4 bits/pixel: 1->0xF, 0->0x0; 8 pixels packed per uint32_t, row padded to uint32_t */
#include "pico/stdlib.h"
#include "libvga.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hsync.pio.h"
#include "vsync.pio.h"
#include "rgb.pio.h"
#include "img.h"
#include <stdint.h>
#include <sys/types.h>

#define H_ACTIVE 655   // (active + frontporch - 1) - one cycle delay for mov
#define V_ACTIVE 479   // (active - 1)

#define H_WAIT WIDTH+16 -1
#define V_WAIT HEIGHT -1
#define RGB_ACTIVE WIDTH/2 -1

static uint hsync_sm = 0;
static uint vsync_sm = 1;
static uint rgb_sm = 2;
static PIO vga_pio = pio1;
static uint dma_chan;
static dma_channel_config dma_blanking, dma_rgb;
static uint32_t blank = 0;
void VGA_initDisplay(int vsync_pin, int hsync_pin, int r_pin)
{
  pio_enable_sm_mask_in_sync(vga_pio, 0u);
  uint hsync_offset = pio_add_program(vga_pio, &hsync_program);
  uint vsync_offset = pio_add_program(vga_pio, &vsync_program);
  uint rgb_offset = pio_add_program(vga_pio, &rgb_program);

  hsync_init(vga_pio, hsync_sm, hsync_offset, hsync_pin);
  vsync_init(vga_pio, vsync_sm, vsync_offset, vsync_pin);
  rgb_init(vga_pio, rgb_sm, rgb_offset, r_pin);

  pio_interrupt_clear(vga_pio, 7);
  pio_interrupt_clear(vga_pio, 6);

  dma_chan = dma_claim_unused_channel(true);
  dma_blanking = dma_channel_get_default_config(dma_chan);
  channel_config_set_transfer_data_size(&dma_blanking, DMA_SIZE_32);
  channel_config_set_write_increment(&dma_blanking, false);
  channel_config_set_dreq(&dma_blanking, pio_get_dreq(vga_pio, rgb_sm, true));
  dma_rgb = dma_blanking;
  channel_config_set_read_increment(&dma_blanking, false);
  channel_config_set_read_increment(&dma_rgb, true);

  pio_sm_put_blocking(vga_pio, vsync_sm, 522);
  pio_sm_put_blocking(vga_pio, rgb_sm, FBUF_WIDTH-1);
  pio_enable_sm_mask_in_sync(vga_pio, (1u << hsync_sm) | (1u << vsync_sm) | (1u << rgb_sm));
}
void VGA_putFB(const uint32_t fbuf[], uint32_t ROWS, uint32_t ROW_WORDS, uint32_t ROW_FILLER)
{
  for(uint8_t i=0; i<33; i++) for(uint8_t j=0; j<ROW_WORDS;j++) pio_sm_put_blocking(vga_pio, rgb_sm, 0);
    for(uint8_t i=0; i<ROWS;i++)
    {
      for(uint8_t j=0; j<ROW_WORDS;j++) pio_sm_put_blocking(vga_pio, rgb_sm, fbuf[i*ROW_WORDS+j]);
      for(uint8_t j=0; j<ROW_WORDS;j++) pio_sm_put_blocking(vga_pio, rgb_sm, fbuf[i*ROW_WORDS+j]);
    }
    for(uint8_t i=0; i<ROW_FILLER; i++) for(uint8_t j=0; j<ROW_WORDS;j++) pio_sm_put_blocking(vga_pio, rgb_sm, 0);
}

void VGA_putFB_DMA(const volatile uint32_t fbuf[], uint32_t ROWS, uint32_t ROW_WORDS, uint32_t ROW_FILLER)
{
  dma_channel_configure(dma_chan, &dma_blanking, &vga_pio->txf[rgb_sm], &blank, 33*ROW_WORDS, true);
  dma_channel_wait_for_finish_blocking(dma_chan);
  for(uint8_t i=0; i<ROWS;i++)
  {
    dma_channel_configure(dma_chan, &dma_rgb, &vga_pio->txf[rgb_sm], &fbuf[i*ROW_WORDS], ROW_WORDS, true);
    dma_channel_wait_for_finish_blocking(dma_chan);
    dma_channel_configure(dma_chan, &dma_rgb, &vga_pio->txf[rgb_sm], &fbuf[i*ROW_WORDS], ROW_WORDS, true);
    dma_channel_wait_for_finish_blocking(dma_chan);
  }
  dma_channel_configure(dma_chan, &dma_blanking, &vga_pio->txf[rgb_sm], &blank, ROW_FILLER*ROW_WORDS, true);
  dma_channel_wait_for_finish_blocking(dma_chan);

}
int main(void)
{
  VGA_initDisplay(16, 17, 18);
  while (true)
  {
    VGA_putFB_DMA(fbuf, FBUF_HEIGHT, FBUF_WORDS_PER_ROW, 12);
    tight_loop_contents();
  }
}
