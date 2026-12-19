#include "pico/stdlib.h"
#include "libvga.h"
#include "img.h"

int main(void)
{
  VGA_initDisplay(16, 17, 18, true, fbuf);
  while (true)
  {
    tight_loop_contents();
  }
}
