/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHAOS_MEDIA_BROWSER_H
#define CHAOS_MEDIA_BROWSER_H
#include "cube_development.h"
/* kind_filter: 1=截图, 2=录屏
 * list_page: 文件列表页页码（3=管理录屏, 4=管理截屏）
 * page_start: 已命中并跳过的匹配文件数（虚拟分页，不是目录绝对偏移）
 * entry_dir[i]: 第 i 行文件所在目录，0=offlinelog, 1=chaos/media
 * selected_dir_len: selected 中目录前缀（含'/'）的字节长度 */
static uint32_t page_start, shown, more, remove_pending;
static uint32_t kind_filter, list_page;
static uint8_t entries[8][40], entry_dir[8], selected[64];
static uint32_t selected_dir_len;

static uint32_t media_len(const uint8_t *s) {
  uint32_t n = 0;
  while (s[n])
    n++;
  return n;
}
/* 按扩展名筛选：截图=.png/.bmp，录屏=.gif/.apng；忽略进行中的 .part 文件 */
extern int32_t old_media(const uint8_t *, uint32_t);
static int prefix(const uint8_t *s, const char *p) {
  while (*p)
    if (*s++ != (uint8_t)*p++)
      return 0;
  return 1;
}
static int matches(const uint8_t *name) {
  uint32_t n = 0;
  while (n < sizeof entries[0] && name[n]) {
    if (name[n] == '/' || name[n] == '\\')
      return 0;
    ++n;
  }
  if (n <= 4 || n == sizeof entries[0] || !kind_filter)
    return 0;
  /* 旧版保留名需校验日期与序号。其他相册文件按扩展名分组。 */
  if (prefix(name, "Chaos-Shot-") || prefix(name, "Chaos-Rec-") ||
      prefix(name, "chaos-shot-") || prefix(name, "chaos-rec-"))
    return old_media(name, n) == (int32_t)kind_filter;
  const uint8_t *ext = name + n - 4;
  if (kind_filter == 1)
    return prefix(ext, ".png") || prefix(ext, ".bmp");
  return prefix(ext, ".gif") || (n > 5 && prefix(ext - 1, ".apng"));
}

/* 目录表：/data 相对路径，read_directory 在 Core 内部自动补 /data/ 前缀 */
static const char *const DIR_PATH[2] = {"offlinelog", "chaos/media"};
static const char *const DIR_LABEL[2] = {"日志", "媒体"};

static const uint8_t *folder_of(int dir) {
  return (const uint8_t *)DIR_PATH[dir];
}

/* 进入文件列表页前调用：设置页码和类型过滤。
 * 双目录扫描后不再需要初始目录参数，保留签名以兼容调用方。 */
static void browser_enter(uint32_t page, uint32_t initial_source) {
  (void)initial_source;
  list_page   = page;
  kind_filter = (page == 3) ? 2u : 1u; /* 管理录屏=2, 管理截屏=1 */
  selected[0] = 0;
  page_start = shown = more = remove_pending = 0;
}

/* 详情页和删除确认页的固定编号 */
#define BROWSER_DETAIL_PAGE 5u
#define BROWSER_DELETE_PAGE 6u

/* 用列表页选中的目录前缀和文件名拼出 selected 相对路径 */
static void build_selected(int dir, const uint8_t *file) {
  const uint8_t *folder = folder_of(dir);
  uint32_t n = media_len(folder), i;
  for (i = 0; i < n; i++)
    selected[i] = folder[i];
  selected[n++] = '/';
  selected_dir_len = n;
  do {
    selected[n++] = *file;
  } while (*file++);
}

static int browser_render(uint32_t p, const cube_ui_v1 *u) {
  if (!u || u->size < sizeof(cube_file_tools_ui_v1))
    return -71;
  const cube_file_tools_ui_v1 *f = (const void *)u;
  const cube_directory_ui_v1  *d = (const void *)u;
  if (!f->navigate || !f->show_image || !f->confirm_delete ||
      !f->remove_file || !d->read_directory)
    return -71;

  /* ── 删除确认页 ── */
  if (p == BROWSER_DELETE_PAGE) {
    if (!selected[0])
      return f->navigate(u->owner, 1);
    if (remove_pending) {
      remove_pending = 0;
      int32_t rc = f->remove_file(u->owner, selected, media_len(selected));
      if (!rc) {
        selected[0] = 0;
        /* 每次只退一层，详情页见空选中项后再退回原列表。 */
        return f->navigate(u->owner, 1);
      }
      u->row(u->parent, "删除失败", NULL, 0, CUBE_ROW_INFO);
    }
    return f->confirm_delete(u->owner, selected, media_len(selected), 13);
  }

  /* ── 媒体详情页 ── */
  if (p == BROWSER_DETAIL_PAGE) {
    if (!selected[0])
      return f->navigate(u->owner, 1);
    u->row(u->parent, "文件名", (const char *)selected + selected_dir_len, 0,
           CUBE_ROW_INFO | CUBE_ROW_WRAP);
    u->row(u->parent, "所在目录",
           selected_dir_len == 12 ? "/data/chaos/media" : "/data/offlinelog",
           0, CUBE_ROW_INFO);
    /* Core 对 P67 的原生截屏放宽至 512 KiB，解码仍受宿主限制。 */
    if (kind_filter == 1) {
      int32_t rc = f->show_image(u->owner, selected, media_len(selected));
      if (rc)
        u->row(u->parent, rc == -27 ? "图片过大，暂不支持预览" : "无法预览",
               NULL, 0, CUBE_ROW_INFO);
    }
    u->row(u->parent, "删除文件", NULL, 12, CUBE_ROW_LINK);
    return 0;
  }

  /* ── 文件列表页 (p == list_page，即 3 或 4) ──
   * 与旧版一致：同时扫描 /data/offlinelog 和 /data/chaos/media 两个目录，
   * 按类型过滤后合并展示，副标题标注文件所在位置（日志/媒体）。
   * 虚拟分页：page_start 为已跳过的命中文件数，而非目录绝对偏移，
   * 因此 offlinelog 中夹杂的系统日志不会把截图挤到后面的页。 */
  uint32_t skipped;
  int retry = 1;
scan:
  shown = more = 0;
  {
    cube_directory_entry_v1 batch[9];
    skipped = 0;
    int dir;
    for (dir = 0; dir < 2; dir++) {
      const uint8_t *folder = folder_of(dir);
      uint32_t folder_len = media_len(folder);
      uint32_t dir_off = 0;
      int dir_done = 0;
      while (!dir_done && !more) {
        int bn = d->read_directory(u->owner, folder, folder_len,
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
            break;
          }
          unsigned j = 0;
          do {
            entries[shown][j] = batch[b].name[j];
          } while (batch[b].name[j++]);
          entry_dir[shown] = (uint8_t)dir;
          u->row(u->parent, (const char *)entries[shown],
                 DIR_LABEL[dir], 20 + shown,
                 CUBE_ROW_LINK | CUBE_ROW_WRAP);
          shown++;
        }
        dir_off += (uint32_t)bn;
        if (bn < 9)
          dir_done = 1;
      }
    }
  }

  if (!shown && page_start && retry) {
    page_start = skipped ? (skipped - 1) / 8 * 8 : 0;
    retry = 0;
    goto scan;
  }
  if (!shown && !more) {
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
    if (a == 2 && page_start >= 8)
      page_start -= 8;
    else if (a == 3 && more)
      page_start += 8;
    else if (a >= 20 && a < 20 + shown) {
      build_selected(entry_dir[a - 20], entries[a - 20]);
      return h->open_page(h->owner, BROWSER_DETAIL_PAGE);
    } else if (a != 4)
      return -22;
  } else if (p == BROWSER_DETAIL_PAGE && a == 12 && selected[0])
    return h->open_page(h->owner, BROWSER_DELETE_PAGE);
  else if (p == BROWSER_DELETE_PAGE && a == 13 && selected[0])
    remove_pending = 1;
  else
    return -22;
  h->redraw(h->owner);
  return 0;
}
#endif
