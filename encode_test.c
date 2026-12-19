/* SPDX-License-Identifier: Apache-2.0 */
#include "src/encoder.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static int sink(void *ctx, const uint8_t *p, uint32_t n) {
  return !ctx || fwrite(p, 1, n, ctx) != n;
}
int main(int argc, char **argv) {
  assert(argc == 5);
  enum image_kind kind = atoi(argv[1]);
  uint32_t w = atoi(argv[2]), h = atoi(argv[3]), stride = w * 3 + 4;
  static uint8_t frame[(CHAOS_DISPLAY_WIDTH * 3 + 4) * CHAOS_DISPLAY_HEIGHT];
  assert(w <= CHAOS_DISPLAY_WIDTH && h <= CHAOS_DISPLAY_HEIGHT);
  image_stream s = {.write = sink};
  assert(begin_image(&s, kind, w, h, 1) < 0);
  s.context = fopen(argv[4], "wb");
  assert(s.context);
  unsigned count = kind >= MOVIE_APNG ? 2 : 1;
  assert(begin_image(&s, kind, w, h, count) == 0);
  assert(end_image(&s) < 0);
  assert(write_frame(&s, frame, stride * h - 1, stride, 70) < 0);
  for (unsigned i = 0; i < count; i++) {
    for (unsigned y = 0; y < h; y++)
      for (unsigned x = 0; x < w; x++) {
        uint8_t *p = frame + y * stride + x * 3;
        p[0] = i ? 255 : 0;
        p[1] = y % 2 ? 255 : 0;
        p[2] = x % 2 ? 255 : 0;
      }
    assert(!write_frame(&s, frame, stride * h, stride, 70));
  }
  assert(!end_image(&s));
  assert(end_image(&s) < 0);
  return fclose(s.context);
}
