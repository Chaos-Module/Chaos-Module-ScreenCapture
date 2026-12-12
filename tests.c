/* SPDX-License-Identifier: Apache-2.0 */
#include "src/main.c"
#include <assert.h>
#include <string.h>
static uint8_t saved[512];
static uint32_t length, rows;
static int fail;
static int32_t load(uint32_t o, uint8_t *out, uint32_t n) {
  assert(o == 7);
  if (!length)
    return -2;
  if (length > n)
    return -28;
  memcpy(out, saved, length);
  return length;
}
static int32_t save(uint32_t o, const uint8_t *in, uint32_t n) {
  assert(o == 7 && n <= 512);
  if (fail)
    return -5;
  memcpy(saved, in, n);
  length = n;
  return 0;
}
static void redraw(uint32_t o) { assert(o == 7); }
static int32_t layout(uint32_t o, int32_t x, uint32_t y) {
  assert(o == 7 && x >= -24 && x <= 24 && y <= 64);
  return 0;
}
static uint32_t row(uint32_t p, const char *t, const char *v, uint32_t a,
                    uint32_t f) {
  (void)p;
  (void)t;
  (void)v;
  (void)a;
  (void)f;
  return ++rows;
}
static cube_fan_host extended;
#define model extended.base.base.base
static uint32_t defaults;
static int32_t published(uint32_t o, uint32_t flags) {
  assert(o == 7 && flags < 16);
  defaults = flags;
  return 0;
}
#define ext model.base.overlay.surface
#define h ext.base
static cube_preference_ui_v1 ui;
static cube_ui_v1 *view;
static cube_host_v1 *setup(void) {
  cube_settings_host_v1 *s = &h.base.input.terminal.settings;
  s->read_config = load;
  s->write_config = save;
  cube_host_v1 *b = &s->display.calendar.host;
  b->owner = 7;
  b->abi = 1;
  b->redraw = redraw;
  assert(cube_plugin.activate(b) < 0);
  b->size = sizeof(extended);
  extended.media_defaults = published;
  cube_page_layout_ui_v1 *l =
      &ui.candidates.navigation.list.controls.input.chinese.keyboard.layout;
  l->configure_page = layout;
  view = &l->file.file.directory.ui;
  view->size = sizeof(ui);
  view->owner = 7;
  view->abi = 1;
  view->row = row;
  return b;
}
static int state, mode, opened;
static int32_t get(uint32_t o) {
  assert(o == 7);
  return state;
}
static int32_t run(uint32_t o, uint32_t a, uint32_t path, uint32_t format) {
  assert(o == 7 && path <= 1 && format <= 1);
  mode = format;
  if (a == 4)
    opened++;
  else
    state = a == 3 ? 0 : a;
  return 0;
}
static int32_t page(uint32_t o, uint32_t p) {
  assert(o == 7 && p >= 1 && p <= 6);
  opened = (int)p;
  return 0;
}
static int32_t pref(uint32_t o, const char *t, const char *d, const char *l,
                    const char *r, uint32_t a, uint32_t s) {
  assert(o == 7 && t && d && l && (!!r == (a == 7)) && s <= 1);
  rows++;
  return 0;
}
static cube_encoder codec;
static int32_t install(uint32_t o, cube_encoder fn) {
  assert(o == 7);
  codec = fn;
  return 0;
}
static int back, previews, confirmed, removed;
static int32_t directory(uint32_t o, const uint8_t *path, uint32_t n,
                         uint32_t off, cube_directory_entry_v1 *out, uint32_t cap) {
  assert(o == 7 && cap == 9 && n >= 10);
  if (off)
    return 0;
  int log = path[0] == 'o';
  if (!log && removed)
    return 0;
  for (int i = 0; i < (log ? 8 : 1); i++) {
    out[i].kind = CUBE_DIRECTORY_FILE;
    strcpy((char *)out[i].name, log ? "other.png" : "chaos-1234567890123.bmp");
    if (log)
      out[i].name[0] = (uint8_t)('a' + i);
  }
  return log ? 8 : 1;
}
static void target(uint32_t o, const uint8_t *s, uint32_t n) {
  assert(o == 7 && n == strlen((const char *)s));
  assert(!strcmp((const char *)s, "chaos/media/chaos-1234567890123.bmp"));
}
static int32_t preview(uint32_t o, const uint8_t *s, uint32_t n) {
  target(o,s,n);
  previews++;
  return 0;
}
static int32_t confirm(uint32_t o, const uint8_t *s, uint32_t n, uint32_t a) {
  target(o,s,n);
  assert(a == 13 && !removed);
  confirmed++;
  return 0;
}
static int32_t erase(uint32_t o, const uint8_t *s, uint32_t n) {
  target(o,s,n);
  assert(confirmed && !removed);
  removed++;
  return 0;
}
static int32_t go_back(uint32_t o, uint32_t m) {
  assert(o == 7 && m == 1);
  back++;
  return 0;
}
static void browser(void) {
  cube_file_tools_ui_v1 *f = (void *)view;
  f->file.directory.read_directory = directory;
  f->show_image = preview;
  f->confirm_delete = confirm;
  f->remove_file = erase;
  f->navigate = go_back;
  assert(!render(4,view) && shown == 8 && more);
  assert(!event(4,3) && !render(4,view) && shown == 1 && !more);
  assert(!event(4,20) && opened == 5 && !render(5,view) && previews == 1);
  assert(!event(5,12) && opened == 6 && !render(6,view) && confirmed == 1);
  assert(!removed && !event(6,13) && !render(6,view) && removed && back == 1);
  assert(!render(5,view) && back == 2 && previews == 1 && event(5,12) < 0);
  assert(!render(4,view) && shown == 8 && !more && page_start == 0);
}
int main(void) {
  cube_host_v1 *b = setup();
  h.media = run;
  ext.register_encoder = install;
  h.media_state = get;
  b->open_page = page;
  ui.preference = pref;
  assert(!activate(b) && codec && !render(0, view) && rows == 8);
  assert(defaults == 6);
  assert(!event(0, 5) && opened == 1 && !render(1, view) && rows == 10);
  assert(!event(0, 6) && opened == 2 && !render(2, view) && rows == 12);
  assert(!event(0, 4) && opened == 4);
  assert(matches((const uint8_t *)"chaos-1234567890123.png"));
  assert(!matches((const uint8_t *)"chaos-1234567890123.png.part"));
  assert(matches((const uint8_t *)"other.bmp"));
  assert(!matches((const uint8_t *)"../other.bmp"));
  assert(!matches((const uint8_t *)"other.gif"));
  browser();
  assert(!event(1, 7) && !event(0, 1) && state == 1 && !mode);
  assert(!event(1, 8) && error && !options[2]);
  assert(!event(0, 1) && !state);
  assert(!event(0, 2) && state == 2 && mode);
  assert(!event(0, 2) && !state);
  assert(!event(1, 10) && options[3] && !options[0]);
  assert(matches((const uint8_t *)"Chaos-Shot-20261212-01.png"));
  assert(!matches((const uint8_t *)"Chaos-Shot-20260230-01.png"));
  uint8_t old[8] = {'C', 'A', 'P', '2', 0, 1, 0, 0x5b}, prefs[4] = {0};
  assert(!capture_parse(old, prefs) && prefs[1] && prefs[2] && prefs[3] &&
         !prefs[0]);
  old[3] = '3';
  assert(!capture_parse(old, prefs) && !prefs[1]);
  old[7] = 0;
  assert(capture_parse(old, prefs) < 0);
  fail = 1;
  assert(!event(2, 5) && error && !options[0]);
  assert(defaults == 10);
  assert(!event(0, 3) && opened == 3);
  assert(matches((const uint8_t *)"chaos-rec-12345678-abcdef10.gif"));
  assert(matches((const uint8_t *)"clip.apng"));
  assert(!matches((const uint8_t *)"other.png"));
  assert(!event(0, 2) && !deactivate() && !state);
}
