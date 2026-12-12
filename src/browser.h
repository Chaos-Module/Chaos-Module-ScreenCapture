/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHAOS_MEDIA_BROWSER_H
#define CHAOS_MEDIA_BROWSER_H
#include "cube_development.h"
static uint32_t source, page_start, shown, more, remove_pending;
static uint8_t entries[8][40], selected[64];
static uint32_t media_len(const uint8_t *s) {
  uint32_t n = 0;
  while (s[n])
    n++;
  return n;
}
extern int32_t old_media(const uint8_t *, uint32_t);
static int matches(const uint8_t *name) {
  uint32_t n = media_len(name);
  if (n >= 40)
    return 0;
  if (old_media(name, n))
    return 1;
  if (n < 23)
    return 0;
  const char *prefix = "chaos-";
  for (int i = 0; i < 6; i++)
    if (name[i] != prefix[i])
      return 0;
  for (int i = 6; i < 19; i++)
    if (name[i] < '0' || name[i] > '9')
      return 0;
  const char *ext[] = {".png", ".bmp", ".gif", ".apng"};
  for (int i = 0; i < 4; i++) {
    unsigned n = 0;
    while (ext[i][n] && name[19 + n] == ext[i][n])
      n++;
    if (!ext[i][n] && !name[19 + n])
      return 1;
  }
  return 0;
}
static const uint8_t *folder(void) {
  return (const uint8_t *)(source ? "chaos/media" : "offlinelog");
}
static int browser_render(uint32_t p, const cube_ui_v1 *u) {
  if (!u || u->size < sizeof(cube_file_tools_ui_v1))
    return -71;
  const cube_file_tools_ui_v1 *f = (const void *)u;
  const cube_directory_ui_v1 *d = (const void *)u;
  if (!f->navigate || !f->show_image || !f->confirm_delete || !f->remove_file ||
      !d->read_directory)
    return -71;
  if (p == 4) {
    if (remove_pending) {
      remove_pending = 0;
      if (!f->remove_file(u->owner, selected, media_len(selected))) {
        selected[0] = 0;
        return f->navigate(u->owner, 2);
      }
      u->row(u->parent, "删除失败", NULL, 0, CUBE_ROW_INFO);
    }
    return f->confirm_delete(u->owner, selected, media_len(selected), 13);
  }
  if (p == 3) {
    u->row(u->parent, "文件名",
           (const char *)selected + media_len(folder()) + 1, 0,
           CUBE_ROW_INFO | CUBE_ROW_WRAP);
    const uint8_t *ext = selected + media_len(selected) - 4;
    if (ext[0] == '.' && (ext[1] == 'b' || ext[1] == 'p')) {
      if (f->show_image(u->owner, selected, media_len(selected)))
        u->row(u->parent, "无法预览", NULL, 0, CUBE_ROW_INFO);
    }
    u->row(u->parent, "删除文件", NULL, 12, CUBE_ROW_LINK);
    return 0;
  }
  u->row(u->parent, source ? "/data/chaos/media" : "/data/offlinelog",
         "切换目录", 1, CUBE_ROW_LINK);
  shown = more = 0;
  cube_directory_entry_v1 rows[9];
  int n = d->read_directory(u->owner, folder(), media_len(folder()), page_start,
                            rows, 9);
  if (n > 9)
    return -5;
  more = n > 8;
  for (int i = 0; i < n && i < 8; i++) {
    if (rows[i].kind != CUBE_DIRECTORY_FILE || !matches(rows[i].name))
      continue;
    unsigned j = 0;
    do {
      entries[shown][j] = rows[i].name[j];
    } while (rows[i].name[j++]);
    u->row(u->parent, (const char *)entries[shown], NULL, 20 + shown,
           CUBE_ROW_LINK | CUBE_ROW_WRAP);
    shown++;
  }
  if (!shown)
    u->row(u->parent, "暂无截图或录屏", NULL, 0, CUBE_ROW_INFO);
  if (page_start)
    u->row(u->parent, "上一页", NULL, 2, CUBE_ROW_LINK);
  if (more)
    u->row(u->parent, "下一页", NULL, 3, CUBE_ROW_LINK);
  u->row(u->parent, "刷新", NULL, 4, CUBE_ROW_LINK);
  return 0;
}
static int browser_event(const cube_host_v1 *h, uint32_t p, uint32_t a) {
  if (p == 2) {
    if (a == 1) {
      source = !source;
      page_start = 0;
    } else if (a == 2 && page_start)
      page_start -= 8;
    else if (a == 3 && more)
      page_start += 8;
    else if (a >= 20 && a < 20 + shown) {
      uint32_t n = media_len(folder());
      for (uint32_t i = 0; i < n; i++)
        selected[i] = folder()[i];
      selected[n++] = '/';
      const uint8_t *file = entries[a - 20];
      do {
        selected[n++] = *file;
      } while (*file++);
      return h->open_page(h->owner, 3);
    } else if (a != 4)
      return -22;
  } else if (p == 3 && a == 12)
    return h->open_page(h->owner, 4);
  else if (p == 4 && a == 13)
    remove_pending = 1;
  else
    return -22;
  h->redraw(h->owner);
  return 0;
}
#endif
