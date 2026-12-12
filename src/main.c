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
  return p == 0   ? "截屏与录屏"
         : p == 1 ? "截屏与录屏"
         : p == 2 ? "截图与录屏"
         : p == 3 ? "媒体详情"
         : p == 4 ? "删除确认"
                  : NULL;
}
static int32_t render(uint32_t p, const cube_ui_v1 *u) {
  if (host && p >= 2 && p <= 4)
    return browser_render(p, u);
  if (!host || p > 1 || cube_layout(u, host->owner, 2, 9))
    return -22;
  if (!p) {
    int state = api->media_state(host->owner);
    if (state == -5) {
      error = state;
      state = 0;
    }
    if (state < 0) {
      u->row(u->parent, "采集服务不可用", NULL, 0, CUBE_ROW_INFO);
      return 0;
    }
    if (state & 12)
      u->row(u->parent, state & 8 ? "正在保存" : "正在截屏", NULL, 0,
             CUBE_ROW_INFO);
    else
      u->row(u->parent, state & 1 ? "停止录屏" : "开始录屏",
             options[2] ? "GIF模式" : "APNG模式", 1,
             CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    u->row(u->parent, "遮盖熄屏",
           state & 2 ? "等待熄屏，点击取消" : "点击开始/取消", 2,
           CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    if (!state)
      u->row(u->parent, "立即截屏", options[1] ? "PNG" : "BMP", 9,
             CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    u->row(u->parent, "截图/录屏管理", NULL, 3,
           CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    u->row(u->parent, "设置", NULL, 4, CUBE_ROW_LINK);
  } else {
    const cube_preference_ui_v1 *panel = (const void *)u;
    if (!panel->preference)
      return -71;
    u->row(u->parent, "截图保存位置",
           options[0] ? "/data/chaos/media" : "/data/offlinelog", 0,
           CUBE_ROW_INFO | CUBE_ROW_AFTER(7));
    if (panel->preference(
            u->owner, "截图存入 Chaos",
            "开启后存放路径将变为\n/data/chaos/media\n关闭变为设备log目录",
            "启用", NULL, 5, options[0]) ||
        panel->preference(u->owner, "截图转换为PNG",
                          "开启后截图将自动转换\n为PNG。关闭则为BMP", "启用",
                          NULL, 6, options[1]) ||
        panel->preference(u->owner, "录屏存入 Chaos",
                          options[3] ? "/data/chaos/media" : "/data/offlinelog",
                          "启用", NULL, 10, options[3]) ||
        panel->preference(u->owner, "录屏模式", "设置录屏的两种模式", "APNG",
                          "GIF", 7, options[2]))
      return -12;
  }
  status_row(u);
  return 0;
}
static int32_t event(uint32_t p, uint32_t a) {
  if (host && p >= 2 && p <= 4)
    return browser_event(host, p, a);
  if (!host || p > 1 || (!p && (a < 1 || (a > 4 && a != 9))) ||
      (p && a != 10 && (a < 5 || a > 8)))
    return -22;
  if (a == 4)
    return host->open_page(host->owner, 1);
  int state = api->media_state(host->owner);
  if (state < 0)
    error = state;
  else if (p) {
    if (state)
      error = -16;
    else {
      uint32_t i = a == 10 ? 3 : a < 7 ? a - 5 : 2;
      uint8_t old = options[i];
      options[i] = i == 2 ? a - 7 : !old;
      error = publish(host);
      if (!error)
        error = config.write_config(host->owner, options, sizeof options);
      if (error) {
        options[i] = old;
        publish(host);
      }
    }
  } else if (a == 3) {
    page_start = 0;
    source = options[0];
    return host->open_page(host->owner, 2);
  } else if (a == 9)
    error = api->media(host->owner, 5, options[0], options[1]);
  else if ((a == 1 && (state & 2)) || (a == 2 && (state & 1)))
    error = -16;
  else
    error = api->media(host->owner, a == 1 ? !(state & 1) : (state & 2 ? 3 : 2),
                       options[a == 1 ? 3 : 0], options[a == 1 ? 2 : 1]);
  host->redraw(host->owner);
  return 0;
}
const cube_plugin_v1 cube_plugin = {sizeof(cube_plugin_v1),
                                    CUBE_DESCRIPTOR_MAGIC,
                                    1,
                                    "screen_capture",
                                    5 | CUBE_PLUGIN_DIRECTORY,
                                    activate,
                                    deactivate,
                                    title,
                                    render,
                                    event};
