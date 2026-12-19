/* SPDX-License-Identifier: Apache-2.0 */
#include "src/stream.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static FILE *file;
static int32_t save(const uint8_t *b, uint32_t n, uint32_t offset) {
  if (offset != UINT32_MAX && fseek(file, offset, SEEK_SET))
    return -1;
  if (fwrite(b, 1, n, file) != n)
    return -1;
  return offset != UINT32_MAX ? fseek(file, 0, SEEK_END) : 0;
}
int main(int argc, char **argv) {
  assert(argc == 3);
  file = fopen(argv[2], "wb");
  assert(file);
  static uint8_t pixels[CHAOS_DISPLAY_WIDTH * CHAOS_DISPLAY_HEIGHT * 3];
  int kind = atoi(argv[1]);
  assert(encode(kind, NULL, 0, save) == 0);
  assert(encode(4, pixels, 84, save) == 0);
  if (kind == 3)
    assert(encode(4, pixels, 73, save) == 0);
  if (kind >= 2) {
    pixels[2] = 255;
    assert(encode(4, pixels, 121, save) == 0);
  }
  assert(encode(5, NULL, 0, save) == 0);
  return fclose(file);
}
