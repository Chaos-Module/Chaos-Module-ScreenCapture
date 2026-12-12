/* SPDX-License-Identifier: Apache-2.0 */
#include "browser.h"
#include "cube_development.h"
#include "stream.h"
static const cube_surface_host *services;
static const cube_development_host *api;
static const cube_host_v1 *host;
static int error;
#define config (api->base.input.terminal.settings)
static void status_row(const cube_ui_v1 *ui) {
  if (error)
    ui->row(ui->parent, "操作失败", "请检查设置后重试", 0, CUBE_ROW_INFO);
}
extern int32_t capture_parse(const uint8_t *, uint8_t *);
static uint8_t options[4];
static int publish(const cube_host_v1 *owner) {
  const cube_fan_host *ext = (const void *)owner;
  if (owner->size < sizeof *ext || !ext->media_defaults)
    return 0;
  return ext->media_defaults(owner->owner, options[0] | options[1] << 1 |
                                               options[2] << 2 |
                                               options[3] << 3);
}
static int32_t activate(const cube_host_v1 *h) {
  api = cube_dev(h);
  services = (const void *)h;
  if (!api || h->size < sizeof(cube_model_host) || !services->register_encoder)
    return -71;
  if (!api || !api->media || !api->media_state || !h->open_page)
    return -71;
  int n = config.read_config(h->owner, options, sizeof options);
  if (n == -2) {
    options[0] = options[3] = 0;
    options[1] = options[2] = 1;
    uint8_t raw[8];
    if (cube_previous(h, raw, 8) == 8)
      capture_parse(raw, options);
  } else if (n == 3)
    options[3] = options[0];
  else if (n != 4)
    return -22;
  for (unsigned i = 0; i < 4; i++)
    if (options[i] > 1)
      return -22;
  int rc = services->register_encoder(h->owner, encode);
  if (rc)
    return rc;
  rc = publish(h);
  if (rc) {
    services->register_encoder(h->owner, NULL);
    return rc;
  }
  host = h;
  error = 0;
  return 0;
}
static int32_t deactivate(void) {
  if (!host)
    return 0;
  int state = api->media_state(host->owner);
  if (state < 0)
    return -16;
  if ((state & 2) && api->media(host->owner, 3, 0, 0))
    return -16;
  if ((state & 1) && api->media(host->owner, 0, 0, 0))
    return -16;
  if (services->register_encoder(host->owner, NULL))
    return -16;
  host = NULL;
  return 0;
}
static const char *title(uint32_t p) {
  return p == 0 ? "截屏与录屏"
       : p == 1 ? "录屏设置"
       : p == 2 ? "截图设置"
       : p == 3 ? "管理录屏"
       : p == 4 ? "管理截屏"
       : p == 5 ? "媒体详情"
       : p == 6 ? "删除确认"
                : NULL;
}
static const char *storage_path(int media) {
  return media ? "/data/chaos/media" : "/data/offlinelog";
}
static int32_t render(uint32_t p, const cube_ui_v1 *u) {
  /* 文件管理器页：管理录屏(3)、管理截屏(4)、详情(5)、删除确认(6) */
  if (host && p >= 3 && p <= 6)
    return browser_render(p, u, host);
  if (!host || p > 2)
    return -22;
  /* 录屏设置页 (p == 1): 偏好设置页不调用 cube_layout（其 configure_page 为 NULL）*/
  if (p == 1) {
    const cube_preference_ui_v1 *panel = (const void *)u;
    if (!u || u->size < sizeof(cube_preference_ui_v1) || !panel->preference)
      return -71;
    u->row(u->parent, "录屏保存位置", storage_path(options[3]), 0,
           CUBE_ROW_INFO | CUBE_ROW_AFTER(7));
    if (panel->preference(u->owner, "录屏存入 Chaos",
                          options[3] ? "/data/chaos/media" : "/data/offlinelog",
                          "启用", NULL, 10, options[3]) ||
        panel->preference(u->owner, "录屏模式", "设置录屏的两种模式", "APNG",
                          "GIF", 7, options[2]))
      return -12;
    status_row(u);
    return 0;
  }
  /* 截图设置页 (p == 2): 偏好设置页不调用 cube_layout */
  if (p == 2) {
    const cube_preference_ui_v1 *panel = (const void *)u;
    if (!u || u->size < sizeof(cube_preference_ui_v1) || !panel->preference)
      return -71;
    u->row(u->parent, "截图保存位置", storage_path(options[0]), 0,
           CUBE_ROW_INFO | CUBE_ROW_AFTER(7));
    if (panel->preference(
            u->owner, "截图存入 Chaos",
            "开启后存放路径将变为\n/data/chaos/media\n关闭变为设备log目录",
            "启用", NULL, 5, options[0]) ||
        panel->preference(u->owner, "截图转换为PNG",
                          "开启后截图将自动转换\n为PNG。关闭则为BMP",
                          "启用", NULL, 6, options[1]))
      return -12;
    status_row(u);
    return 0;
  }
  /* 主页 (p == 0)：与旧版结构对齐 */
  if (cube_layout(u, host->owner, 2, 9))
    return -22;
  int state = api->media_state(host->owner);
  if (state == -5) {
    error = state;
    state = 0;
  }
  if (state < 0) {
    u->row(u->parent, "采集服务不可用", NULL, 0, CUBE_ROW_INFO);
    return 0;
  }
  /* 录屏控制行：结束/开始录屏，状态副标题 */
  if (state & 8)
    u->row(u->parent, "结束录屏", "正在保存", 1,
           CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
  else
    u->row(u->parent, state & 1 ? "结束录屏" : "开始录屏",
           state & 1 ? "录制中"
                     : (options[2] ? "GIF · 15 fps" : "APNG · 60 fps"),
           1, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
  /* 管理录屏 */
  u->row(u->parent, "管理录屏", NULL, 3, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
  /* 遮盖截屏 */
  {
    const char *shot_sub = (state & 4) ? "正在截屏"
                         : (state & 2) ? "等待熄屏，点击取消"
                                       : "息屏后进行截图";
    u->row(u->parent, "遮盖截屏", shot_sub, 2,
           CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
  }
  /* 管理截屏 */
  u->row(u->parent, "管理截屏", NULL, 4, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
  /* 录屏设置 / 截图设置 */
  u->row(u->parent, "录屏设置", NULL, 5, CUBE_ROW_LINK);
  u->row(u->parent, "截图设置", NULL, 6, CUBE_ROW_LINK);
  /* 底部路径显示 */
  u->row(u->parent, "录屏储存于", storage_path(options[3]), 0,
         CUBE_ROW_INFO | CUBE_ROW_AFTER(6));
  u->row(u->parent, "截图储存于", storage_path(options[0]), 0,
         CUBE_ROW_INFO | CUBE_ROW_AFTER(6));
  status_row(u);
  return 0;
}
static int32_t event(uint32_t p, uint32_t a) {
  /* 文件管理器事件委托 */
  if (host && p >= 3 && p <= 6)
    return browser_event(host, p, a);
  if (!host)
    return -22;
  /* 录屏设置页 (p == 1): a in {7,8,10} */
  if (p == 1) {
    if (a != 7 && a != 8 && a != 10)
      return -22;
    int state = api->media_state(host->owner);
    if (state < 0) { error = state; host->redraw(host->owner); return 0; }
    if (state) { error = -16; host->redraw(host->owner); return 0; }
    uint32_t i = a == 10 ? 3 : 2;
    uint8_t old = options[i];
    options[i] = i == 2 ? (uint8_t)(a - 7) : !old;
    error = publish(host);
    if (!error)
      error = config.write_config(host->owner, options, sizeof options);
    if (error) {
      options[i] = old;
      publish(host);
    }
    host->redraw(host->owner);
    return 0;
  }
  /* 截图设置页 (p == 2): a in {5,6} */
  if (p == 2) {
    if (a < 5 || a > 6)
      return -22;
    int state = api->media_state(host->owner);
    if (state < 0) { error = state; host->redraw(host->owner); return 0; }
    if (state) { error = -16; host->redraw(host->owner); return 0; }
    uint32_t i = a - 5;
    uint8_t old = options[i];
    options[i] = !old;
    error = publish(host);
    if (!error)
      error = config.write_config(host->owner, options, sizeof options);
    if (error) {
      options[i] = old;
      publish(host);
    }
    host->redraw(host->owner);
    return 0;
  }
  /* 主页 (p == 0): a in {1..6} plus 9 (overlay shortcut capture) */
  if (p != 0 || ((a < 1 || a > 6) && a != 9))
    return -22;
  /* 进入子页 */
  if (a == 3) {
    browser_enter(3, options[3]);
    return host->open_page(host->owner, 3);
  }
  if (a == 4) {
    browser_enter(4, options[0]);
    return host->open_page(host->owner, 4);
  }
  if (a == 5)
    return host->open_page(host->owner, 1);
  if (a == 6)
    return host->open_page(host->owner, 2);
  /* 录屏开关 (a==1) 和 遮盖截屏 (a==2) */
  int state = api->media_state(host->owner);
  if (state < 0)
    error = state;
  /* Overlay shortcut: capture still/movie with the saved defaults. */
  else if (a == 9)
    error = api->media(host->owner, 5, options[0], options[1]);
  else if ((a == 1 && (state & 2)) || (a == 2 && (state & 1)))
    error = -16;
  else
    error = api->media(host->owner,
                       a == 1 ? !(state & 1) : (state & 2 ? 3 : 2),
                       options[a == 1 ? 3 : 0],
                       options[a == 1 ? 2 : 1]);
  host->redraw(host->owner);
  return 0;
}
const cube_plugin_v1 cube_plugin = {sizeof(cube_plugin_v1),
                                    CUBE_DESCRIPTOR_MAGIC,
                                    1,
                                    "screen_capture",
                                    7 | CUBE_PLUGIN_DIRECTORY,
                                    activate,
                                    deactivate,
                                    title,
                                    render,
                                    event};
