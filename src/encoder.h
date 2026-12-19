/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHAOS_CAPTURE_ENCODER_H
#define CHAOS_CAPTURE_ENCODER_H
#include <stddef.h>
#include <stdint.h>
#ifndef CHAOS_DISPLAY_WIDTH
#define CHAOS_DISPLAY_WIDTH 336
#define CHAOS_DISPLAY_HEIGHT 480
#endif
_Static_assert((CHAOS_DISPLAY_WIDTH == 336 && CHAOS_DISPLAY_HEIGHT == 480) ||
               (CHAOS_DISPLAY_WIDTH == 432 && CHAOS_DISPLAY_HEIGHT == 514),
               "unsupported capture geometry");
/* A worker owns the stream and supplies complete immutable BGR888 frames.
 * A sink must accept all bytes or fail. Discard the staging file on failure. */
enum image_kind { STILL_BMP, STILL_PNG, MOVIE_APNG, MOVIE_GIF };
typedef struct {
  int (*write)(void *, const uint8_t *, uint32_t);
  void *context;
  uint32_t width, height, total, frames, sequence;
  enum image_kind kind;
  int failed;
  /* RGB scanline plus fdAT sequence, DEFLATE framing, filter and Adler. */
  uint8_t row[3 * CHAOS_DISPLAY_WIDTH + 16];
} image_stream;
static void put(image_stream *s, const void *b, uint32_t n) {
  if (!s->failed && n && s->write(s->context, b, n))
    s->failed = 1;
}
static void little(uint8_t *b, uint32_t n) {
  for (int i = 0; i < 4; i++)
    b[i] = n >> (8 * i);
}
static void big(uint8_t *b, uint32_t n) {
  for (int i = 0; i < 4; i++)
    b[3 - i] = n >> (8 * i);
}
static uint32_t crc_update(uint32_t c, const uint8_t *b, uint32_t n) {
  while (n--) {
    c ^= *b++;
    for (int i = 0; i < 8; i++)
      c = (c >> 1) ^ ((0u - (c & 1)) & 0xedb88320u);
  }
  return c;
}
static void chunk(image_stream *s, const char *tag, const uint8_t *b,
                  uint32_t n) {
  uint8_t word[4];
  big(word, n);
  put(s, word, 4);
  put(s, tag, 4);
  put(s, b, n);
  big(word, ~crc_update(crc_update(~0u, (const uint8_t *)tag, 4), b, n));
  put(s, word, 4);
}
static int begin_image(image_stream *s, enum image_kind k, uint32_t w,
                       uint32_t h, uint32_t count) {
  if (!s || !s->write || !w || w > CHAOS_DISPLAY_WIDTH ||
      !h || h > CHAOS_DISPLAY_HEIGHT || !count ||
      count > 36000 || (unsigned)k > MOVIE_GIF ||
      (k <= STILL_PNG && count != 1))
    return -1;
  s->width = w;
  s->height = h;
  s->total = count;
  s->kind = k;
  s->frames = s->sequence = s->failed = 0;
  uint8_t b[54];
  for (unsigned i=0; i<sizeof b; ++i) ((volatile uint8_t*)b)[i]=0;
  if (k == STILL_BMP) {
    uint32_t bytes = ((3 * w + 3) & ~3u) * h;
    b[0] = 'B';
    b[1] = 'M';
    little(b + 2, 54 + bytes);
    b[10] = 54;
    b[14] = 40;
    little(b + 18, w);
    /* Positive height keeps the watch's bounded BMP decoder compatible. */
    little(b + 22, h);
    b[26] = 1;
    b[28] = 24;
    little(b + 34, bytes);
    put(s, b, 54);
  } else if (k == MOVIE_GIF) {
    put(s, "GIF89a", 6);
    little(b, w | (h << 16));
    b[4] = 0xf7;
    put(s, b, 7);
    for (unsigned i = 0; i < 256; i++) {
      b[0] = (i >> 5) * 255 / 7;
      b[1] = ((i >> 2) & 7) * 255 / 7;
      b[2] = (i & 3) * 85;
      put(s, b, 3);
    }
    put(s, "\x21\xff\x0bNETSCAPE2.0\x03\x01\0\0\0", 19);
  } else {
    put(s, "\x89PNG\r\n\x1a\n", 8);
    big(b, w);
    big(b + 4, h);
    b[8] = 8;
    b[9] = 2;
    chunk(s, "IHDR", b, 13);
    if (k == MOVIE_APNG) {
      big(b, count);
      big(b + 4, 0);
      chunk(s, "acTL", b, 8);
    }
  }
  return s->failed ? -1 : 0;
}
static void png_frame(image_stream *s, const uint8_t *src, uint32_t stride,
                      uint16_t ms) {
  if (s->kind == MOVIE_APNG) {
    uint8_t hdr[26];
    for (unsigned i=0; i<sizeof hdr; ++i) ((volatile uint8_t*)hdr)[i]=0;
    big(hdr, s->sequence++);
    big(hdr + 4, s->width);
    big(hdr + 8, s->height);
    hdr[20] = ms >> 8;
    hdr[21] = ms;
    hdr[22] = 3;
    hdr[23] = 232;
    chunk(s, "fcTL", hdr, 26);
  }
  uint32_t a = 1, b = 0, n = 1 + 3 * s->width;
  for (uint32_t y = 0; y < s->height && !s->failed; y++) {
    uint8_t *p = s->row;
    if (s->frames) {
      big(p, s->sequence++);
      p += 4;
    }
    if (!y) {
      *p++ = 0x78;
      *p++ = 1;
    }
    /* One byte-aligned stored DEFLATE block per scanline. */
    int last = y + 1 == s->height;
    *p++ = last;
    little(p, n | ((~n) << 16));
    p += 4;
    uint8_t *line = p;
    *p++ = 0;
    for (uint32_t x = 0; x < s->width; x++) {
      const uint8_t *q = src + y * stride + 3 * x;
      *p++ = q[2];
      *p++ = q[1];
      *p++ = q[0];
    }
    for (uint32_t i = 0; i < n; i++) {
      a += line[i];
      b += a;
    }
    a %= 65521;
    b %= 65521;
    if (last) {
      big(p, (b << 16) | a);
      p += 4;
    }
    chunk(s, s->frames ? "fdAT" : "IDAT", s->row, (uint32_t)(p - s->row));
  }
}
static void gif_frame(image_stream *s, const uint8_t *src, uint32_t stride,
                      uint16_t ms) {
  uint16_t delay = (ms + 5) / 10;
  if (!delay)
    delay = 1;
  uint8_t control[] = {33, 249, 4, 4, delay, delay >> 8, 0, 0, 44, 0,
                       0,  0,   0, 0, 0,     0,          0, 0, 8};
  little(control + 13, s->width | (s->height << 16));
  put(s, control, sizeof control);
  /* Reset before the decoder grows to 10-bit codes. Sub-block boundaries
   * never pad a partial code. The final byte is padded only after EOI. */
  uint32_t acc = 0, bits = 0, n = 0, total = s->width * s->height;
  for (uint32_t i = 0; i <= total && !s->failed;) {
    uint32_t code;
    if (i == total) {
      code = 257;
      i++;
    } else if (i % 224 == 0 && n == 0) {
      code = 256;
    } else {
      const uint8_t *q = src + (i / s->width) * stride + 3 * (i % s->width);
      code = (q[2] & 224) | ((q[1] >> 3) & 28) | (q[0] >> 6);
      i++;
    }
    acc |= code << bits;
    bits += 9;
    while (bits >= 8) {
      s->row[++n] = acc;
      acc >>= 8;
      bits -= 8;
    }
    if (code == 257 && bits)
      s->row[++n] = acc;
    if (code == 257 || (code < 256 && i % 224 == 0)) {
      s->row[0] = n;
      put(s, s->row, n + 1);
      n = 0;
    }
  }
  put(s, "\0", 1);
}
static int write_frame(image_stream *s, const uint8_t *bgr, size_t size,
                       uint32_t stride, uint16_t ms) {
  if (!s || !bgr || !s->width || !s->height || s->failed ||
      s->frames >= s->total || stride < 3 * s->width ||
      stride > size / s->height || (!ms && s->kind >= MOVIE_APNG))
    return -1;
  if (s->kind == STILL_BMP) {
    unsigned n = s->width * 3;
    for (unsigned y = 0; y < s->height && !s->failed; y++) {
      put(s, bgr + (s->height - 1 - y) * stride, n);
      put(s, "\0\0\0", (0u - n) & 3);
    }
  } else if (s->kind == MOVIE_GIF)
    gif_frame(s, bgr, stride, ms);
  else
    png_frame(s, bgr, stride, ms);
  if (s->failed)
    return -1;
  s->frames++;
  return 0;
}
static int end_image(image_stream *s) {
  if (!s || !s->total || s->frames != s->total || s->failed)
    return -1;
  if (s->kind == MOVIE_GIF)
    put(s, ";", 1);
  else if (s->kind != STILL_BMP)
    chunk(s, "IEND", NULL, 0);
  s->total = 0;
  return s->failed ? -1 : 0;
}
#endif
