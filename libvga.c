#include "libvga.h"
#include "hardware/pio.h"
#include "hsync.pio.h"
#include "vsync.pio.h"
#include "pico/stdlib.h"

#define H_ACTIVE 655   // (active + frontporch - 1) - one cycle delay for mov
#define V_ACTIVE 479   // (active - 1)

#define H_WAIT WIDTH+16 -1
#define V_WAIT HEIGHT -1
#define RGB_ACTIVE WIDTH/2 -1
char fb[FBSIZE];
char *address_pointer = &fb[0];

void VGA_initDisplay(int vsync_pin, int hsync_pin, int r_pin)
{
  (void)r_pin;

  PIO pio = pio1;

  uint hsync_offset = pio_add_program(pio, &hsync_program);
  uint vsync_offset = pio_add_program(pio, &vsync_program);

  uint hsync_sm = 0;
  uint vsync_sm = 1;

  hsync_init(pio, hsync_sm, hsync_offset, hsync_pin);
  vsync_init(pio, vsync_sm, vsync_offset, vsync_pin);

  pio_interrupt_clear(pio, 7);
  pio_interrupt_clear(pio, 1);

  pio_sm_put_blocking(pio, hsync_sm, 317);
  pio_sm_put_blocking(pio, vsync_sm, 479);
  pio_enable_sm_mask_in_sync(pio, (1u << hsync_sm) | (1u << vsync_sm));
}

int main(void)
{
  VGA_initDisplay(16, 17, 0);

  while (true) {
    tight_loop_contents();
  }
}
