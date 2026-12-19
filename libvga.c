/* Generated from: test.bmp */
/* Size: 320x240, threshold: 128, invert: False, order: lsb-first */
/* 4 bits/pixel: 1->0xF, 0->0x0; 8 pixels packed per uint32_t, row padded to uint32_t */
#include "pico/stdlib.h"
#include "libvga.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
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
static uint data_chan, ctrl_chan, cycl_chan;
static dma_channel_config dma_blanking, dma_rgb;
static uint32_t blank = 0;
typedef struct {
    uintptr_t read_addr;
    uintptr_t write_addr;
    uint32_t  transfer_count;
    uint32_t  ctrl;
} dma_cmd_t;
#define ROW_FILLER 12
// 33 top blank + 480 visible (240 rows * 2) + 12 bottom blank + 1 restart command
static dma_cmd_t rgb_cmdlist[1 + (2 * FBUF_HEIGHT) + 1 + 1];
static const uintptr_t rgb_cmdlist_start = (uintptr_t)&rgb_cmdlist[0];

static void init_dma()
{
  data_chan = dma_claim_unused_channel(true);
  dma_blanking = dma_channel_get_default_config(data_chan);
  channel_config_set_transfer_data_size(&dma_blanking, DMA_SIZE_32);
  channel_config_set_write_increment(&dma_blanking, false);
  channel_config_set_read_increment(&dma_blanking, false);
  channel_config_set_dreq(&dma_blanking, pio_get_dreq(vga_pio, rgb_sm, true));
  channel_config_set_irq_quiet(&dma_blanking, false); // IRQ0 on completion -> reload ctrl_chan

  dma_rgb = dma_blanking;
  channel_config_set_read_increment(&dma_rgb, true);

  uint32_t blank_ctrl = channel_config_get_ctrl_value(&dma_blanking);
  uint32_t rgb_ctrl   = channel_config_get_ctrl_value(&dma_rgb);

  // front porch / top blank
  rgb_cmdlist[0] = (dma_cmd_t){
    .read_addr      = (uintptr_t)&blank,
    .write_addr     = (uintptr_t)&vga_pio->txf[rgb_sm],
    .transfer_count = 33 * FBUF_WORDS_PER_ROW,
    .ctrl           = blank_ctrl,
  };

  // visible area: each framebuffer row sent twice (2x vertical)
  size_t cmd = 1;
  for (size_t row = 0; row < FBUF_HEIGHT; row++) {
    dma_cmd_t line = (dma_cmd_t){
      .read_addr      = (uintptr_t)&fbuf[row * FBUF_WORDS_PER_ROW],
      .write_addr     = (uintptr_t)&vga_pio->txf[rgb_sm],
      .transfer_count = FBUF_WORDS_PER_ROW,
      .ctrl           = rgb_ctrl,
    };
    rgb_cmdlist[cmd++] = line;
    rgb_cmdlist[cmd++] = line;
  }

  // bottom blank
  rgb_cmdlist[cmd++] = (dma_cmd_t){
    .read_addr      = (uintptr_t)&blank,
    .write_addr     = (uintptr_t)&vga_pio->txf[rgb_sm],
    .transfer_count = ROW_FILLER * FBUF_WORDS_PER_ROW,
    .ctrl           = blank_ctrl,
  };

  ctrl_chan = dma_claim_unused_channel(true);

  // restart: reset ctrl_chan read address back to start of command list
  dma_channel_config restart_cfg = dma_channel_get_default_config(data_chan);
  channel_config_set_transfer_data_size(&restart_cfg, DMA_SIZE_32);
  channel_config_set_read_increment(&restart_cfg, false);
  channel_config_set_write_increment(&restart_cfg, false);
  channel_config_set_dreq(&restart_cfg, DREQ_FORCE);
  channel_config_set_irq_quiet(&restart_cfg, false);
  rgb_cmdlist[cmd++] = (dma_cmd_t){
    .read_addr      = (uintptr_t)&rgb_cmdlist_start,
    .write_addr     = (uintptr_t)&dma_hw->ch[ctrl_chan].read_addr,
    .transfer_count = 1,
    .ctrl           = channel_config_get_ctrl_value(&restart_cfg),
  };
  dma_channel_config ctrl_cfg = dma_channel_get_default_config(ctrl_chan);
  channel_config_set_transfer_data_size(&ctrl_cfg, DMA_SIZE_32);
  channel_config_set_read_increment(&ctrl_cfg, true);   // walk the command list
  channel_config_set_write_increment(&ctrl_cfg, true);  // walk data_chan's 4 regs
  channel_config_set_ring(&ctrl_cfg, true, 4);          // wrap write addr every 16 bytes (4 regs)
  channel_config_set_dreq(&ctrl_cfg, DREQ_FORCE);
  channel_config_set_irq_quiet(&ctrl_cfg, true);
  dma_channel_configure(
      ctrl_chan,
      &ctrl_cfg,
      &dma_hw->ch[data_chan].read_addr, // write target: data_chan MMIO registers
      &rgb_cmdlist[0],                   // read source: command list
      4,                                 // 1 command = 4 words
      false
  );

  // Enable on IRQ0 lane so completion latches in dma_hw->ints0 (polled in main).
  dma_hw->ints0 = 1u << data_chan;
  dma_channel_set_irq0_enabled(data_chan, true);
}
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

  init_dma();

  pio_sm_put_blocking(vga_pio, vsync_sm, 522);
  pio_sm_put_blocking(vga_pio, rgb_sm, FBUF_WIDTH-1);
  pio_enable_sm_mask_in_sync(vga_pio, (1u << hsync_sm) | (1u << vsync_sm) | (1u << rgb_sm));

  // kick off command-driven DMA loop
  dma_channel_hw_addr(ctrl_chan)->al1_transfer_count_trig = 4;
}
void VGA_putFB(const uint32_t fbuf[])
{
  for(uint8_t i=0; i<33; i++) for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(vga_pio, rgb_sm, 0);
    for(uint8_t i=0; i<FBUF_HEIGHT;i++)
    {
      for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(vga_pio, rgb_sm, fbuf[i*FBUF_WORDS_PER_ROW+j]);
      for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(vga_pio, rgb_sm, fbuf[i*FBUF_WORDS_PER_ROW+j]);
    }
    for(uint8_t i=0; i<ROW_FILLER; i++) for(uint8_t j=0; j<FBUF_WORDS_PER_ROW;j++) pio_sm_put_blocking(vga_pio, rgb_sm, 0);
}

void VGA_putFB_DMA(const volatile uint32_t fbuf[])
{
  dma_channel_configure(data_chan, &dma_blanking, &vga_pio->txf[rgb_sm], &blank, 33*FBUF_WORDS_PER_ROW, true);
  dma_channel_wait_for_finish_blocking(data_chan);
  for(uint8_t i=0; i<FBUF_HEIGHT;i++)
  {
    dma_channel_configure(data_chan, &dma_rgb, &vga_pio->txf[rgb_sm], &fbuf[i*FBUF_WORDS_PER_ROW], FBUF_WORDS_PER_ROW, true);
    dma_channel_wait_for_finish_blocking(data_chan);
    dma_channel_configure(data_chan, &dma_rgb, &vga_pio->txf[rgb_sm], &fbuf[i*FBUF_WORDS_PER_ROW], FBUF_WORDS_PER_ROW, true);
    dma_channel_wait_for_finish_blocking(data_chan);
  }
  dma_channel_configure(data_chan, &dma_blanking, &vga_pio->txf[rgb_sm], &blank, ROW_FILLER*FBUF_WORDS_PER_ROW, true);
  dma_channel_wait_for_finish_blocking(data_chan);

}
int main(void)
{
  VGA_initDisplay(16, 17, 18);
  while (true)
  {
    if (dma_hw->ints0 & (1u << data_chan)) {
      dma_hw->ints0 = 1u << data_chan;
      dma_channel_hw_addr(ctrl_chan)->al1_transfer_count_trig = 4;
    }
    tight_loop_contents();
  }
}
