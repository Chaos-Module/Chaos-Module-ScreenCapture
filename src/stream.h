/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHAOS_CAPTURE_STREAM_H
#define CHAOS_CAPTURE_STREAM_H
#include "cube_development.h"
#include "encoder.h"
extern int32_t capture_gif(uint32_t, const uint8_t *, uint32_t, cube_sink);
static int recording_gif;
static image_stream movie;
static cube_sink output;
static int append(void *unused, const uint8_t *bytes, uint32_t n) {
  (void)unused;
  return output(bytes, n, UINT32_MAX);
}
static int32_t encode(uint32_t op, const uint8_t *pixels, uint32_t delay,
                      cube_sink sink) {
  if (!sink)
    return -22;
  if (op <= MOVIE_GIF)
    recording_gif = op == MOVIE_GIF;
  if (recording_gif)
    return capture_gif(op, pixels, delay, sink);
  output = sink;
  if (op <= MOVIE_GIF) {
    movie.write = append;
    return begin_image(&movie, (enum image_kind)op, CHAOS_DISPLAY_WIDTH, CHAOS_DISPLAY_HEIGHT,
                       op < 2 ? 1 : 36000);
  }
  if (op == 4)
    return write_frame(&movie, pixels, CHAOS_DISPLAY_WIDTH * CHAOS_DISPLAY_HEIGHT * 3,
                       CHAOS_DISPLAY_WIDTH * 3, (uint16_t)delay);
  if (op != 5 || !movie.frames || movie.failed)
    return -22;
  movie.total = movie.frames;
  if (end_image(&movie))
    return -5;
  if (movie.kind == MOVIE_APNG) {
    /* signature + IHDR + acTL size and tag. Patch count, loop and CRC. */
    uint8_t chunk_bytes[12] = {0};
    big(chunk_bytes, movie.frames);
    uint32_t crc = crc_update(~0u, (const uint8_t *)"acTL", 4);
    big(chunk_bytes + 8, ~crc_update(crc, chunk_bytes, 8));
    return sink(chunk_bytes, 12, 41);
  }
  return 0;
}
#endif
