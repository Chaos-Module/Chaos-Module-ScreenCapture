/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHAOS_MEDIA_BROWSER_H
#define CHAOS_MEDIA_BROWSER_H
#include "cube_development.h"
/* source: 0=offlinelog, 1=chaos/media
 * kind_filter: 1=截图, 2=录屏
 * list_page: 进入文件列表的页码（3=管理录屏, 4=管理截屏）
 * page_start: 已命中并跳过的匹配文件数（虚拟分页，不是目录绝对偏移） */
static uint32_t source, page_start, shown, more, remove_pending;
static uint32_t kind_filter, list_page;
static uint8_t entries[8][40], selected[64];

static uint32_t media_len(const uint8_t *s) {
  uint32_t n = 0;
  while (s[n])
    n++;
  return n;
}
extern int32_t old_media(const uint8_t *, uint32_t);

/* 按文件类型筛选：old_media 返回 1=截图, 2=录屏, 0=非chaos媒体 */
static int matches(const uint8_t *name) {
  uint32_t n = media_len(name);
  if (n >= 40)
    return 0;
  int kind = old_media(name, n);
  if (!kind)
    return 0;
  return (uint32_t)kind == kind_filter;
}

static const uint8_t *folder(void) {
  return (const uint8_t *)(source ? "chaos/media" : "offlinelog");
}

/* 进入文件列表页前调用：设置页码、类型过滤和初始目录 */
static void browser_enter(uint32_t page, uint32_t initial_source) {
  list_page    = page;
  kind_filter  = (page == 3) ? 2u : 1u; /* 管理录屏=2, 管理截屏=1 */
  source       = initial_source;
  page_start   = 0;
}

/* 详情页和删除确认页的固定编号 */
#define BROWSER_DETAIL_PAGE 5u
#define BROWSER_DELETE_PAGE 6u

/* h 由 main.c 传入，用于删除后通过 open_page 返回列表页 */
static int browser_render(uint32_t p, const cube_ui_v1 *u,
                          const cube_host_v1 *h) {
  if (!u || u->size < sizeof(cube_file_tools_ui_v1))
    return -71;
  const cube_file_tools_ui_v1 *f = (const void *)u;
  const cube_directory_ui_v1  *d = (const void *)u;
  if (!f->navigate || !f->show_image || !f->confirm_delete ||
      !f->remove_file || !d->read_directory)
    return -71;

  /* ── 删除确认页 ── */
  if (p == BROWSER_DELETE_PAGE) {
    if (remove_pending) {
      remove_pending = 0;
      if (!f->remove_file(u->owner, selected, media_len(selected))) {
        selected[0] = 0;
        /* 删除成功：回到列表页（open_page 而非 navigate，避免无效 mode） */
        return h->open_page(h->owner, list_page);
      }
      u->row(u->parent, "删除失败", NULL, 0, CUBE_ROW_INFO);
    }
    return f->confirm_delete(u->owner, selected, media_len(selected), 13);
  }

  /* ── 媒体详情页 ── */
  if (p == BROWSER_DETAIL_PAGE) {
    u->row(u->parent, "文件名",
           (const char *)selected + media_len(folder()) + 1, 0,
           CUBE_ROW_INFO | CUBE_ROW_WRAP);
    /* 仅截图（.bmp/.png）显示预览；录屏格式不支持 */
    const uint8_t *ext = selected + media_len(selected) - 4;
    if (ext[0] == '.' && (ext[1] == 'b' || ext[1] == 'p')) {
      if (f->show_image(u->owner, selected, media_len(selected)))
        u->row(u->parent, "无法预览", NULL, 0, CUBE_ROW_INFO);
    }
    u->row(u->parent, "删除文件", NULL, 12, CUBE_ROW_LINK);
    return 0;
  }

  /* ── 文件列表页 (p == list_page，即 3 或 4) ── */
  u->row(u->parent, source ? "/data/chaos/media" : "/data/offlinelog",
         "切换目录", 1, CUBE_ROW_LINK);

  /*
   * 虚拟分页（Bug 1 修复）：
   *   page_start = 已跳过的命中文件数，而非目录绝对偏移。
   *   反复调用 read_directory 扫描全目录，跳过非 Chaos 文件，
   *   使每页始终恰好显示最多8 个命中文件，解决 offlinelog 目录中
   *   夹杂大量系统日志导致截图"不见了"的问题。
   */
  {
    cube_directory_entry_v1 batch[9];
    uint32_t skipped = 0, dir_off = 0;
    int scan_done = 0;
    shown = more = 0;
    while (!scan_done) {
      int bn = d->read_directory(u->owner, folder(), media_len(folder()),
                                 dir_off, batch, 9);
      if (bn <= 0)
        break;
      int b;
      for (b = 0; b < bn; b++) {
        if (batch[b].kind != CUBE_DIRECTORY_FILE ||
            !matches(batch[b].name))
          continue;
        if (skipped < page_start) {
          skipped++;
          continue;
        }
        if (shown >= 8) {
          more = 1;
          scan_done = 1;
          break;
        }
        unsigned j = 0;
        do {
          entries[shown][j] = batch[b].name[j];
        } while (batch[b].name[j++]);
        u->row(u->parent, (const char *)entries[shown], NULL, 20 + shown,
               CUBE_ROW_LINK | CUBE_ROW_WRAP);
        shown++;
      }
      dir_off += (uint32_t)bn;
      if (bn < 9)
        scan_done = 1;
    }
  }

  if (!shown) {
    const char *empty = (kind_filter == 2) ? "暂无录屏" : "暂无截图";
    u->row(u->parent, empty, NULL, 0, CUBE_ROW_INFO);
  }
  if (page_start)
    u->row(u->parent, "上一页", NULL, 2, CUBE_ROW_LINK);
  if (more)
    u->row(u->parent, "下一页", NULL, 3, CUBE_ROW_LINK);
  u->row(u->parent, "刷新", NULL, 4, CUBE_ROW_LINK);
  return 0;
}

static int browser_event(const cube_host_v1 *h, uint32_t p, uint32_t a) {
  /* 文件列表页事件 */
  if (p == list_page) {
    if (a == 1) {
      source = !source;
      page_start = 0;
    } else if (a == 2 && page_start >= 8)
      page_start -= 8;
    else if (a == 3 && more)
      page_start += 8;
    else if (a >= 20 && a < 20 + shown) {
      uint32_t n = media_len(folder());
      uint32_t i;
      for (i = 0; i < n; i++)
        selected[i] = folder()[i];
      selected[n++] = '/';
      const uint8_t *file = entries[a - 20];
      do {
        selected[n++] = *file;
      } while (*file++);
      return h->open_page(h->owner, BROWSER_DETAIL_PAGE);
    } else if (a != 4)
      return -22;
  } else if (p == BROWSER_DETAIL_PAGE && a == 12)
    return h->open_page(h->owner, BROWSER_DELETE_PAGE);
  else if (p == BROWSER_DELETE_PAGE && a == 13)
    remove_pending = 1;
  else
    return -22;
  h->redraw(h->owner);
  return 0;
}
#endif
