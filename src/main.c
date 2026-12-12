/* SPDX-License-Identifier: Apache-2.0 */
#include "cube_development.h"
static const cube_development_host *api;
static const cube_host_v1 *host;
static int error;
#define config (api->base.input.terminal.settings)
static void status_row(const cube_ui_v1 *ui) {
  if (error)
    ui->row(ui->parent, "操作失败", "请检查设置后重试", 0, CUBE_ROW_INFO);
}
static uint8_t v[6];
static const char *const actions[] = {"显示时间", "亮度",     "截屏",
                                      "常亮",     "回到表盘", "震动开关",
                                      "自动亮度", "录屏开关", "屏幕翻转"};
static const uint8_t alpha[] = {100, 83, 67, 50, 33};
static const char *const sizes[] = {"32px", "40px", "48px",
                                    "56px", "64px", "72px"};
static const char *const opacity[] = {"100%", "83%", "67%", "50%", "33%"};
static void shortcut(uint32_t slot) {
  if (host && v[0] && slot < 3)
    error = api->shortcut(host->owner, v[3 + slot]);
}
static int apply(const uint8_t *s) {
  int result=api->overlay(host->owner, s[0] ? 32 + 8 * s[1] : 0, alpha[s[2]],
                          s[0] ? shortcut : NULL);
  if (!result && s[0] && host->size >= sizeof(cube_overlay_host)) {
    const cube_overlay_host *panel=(const void *)host;
    if(panel->slots) result=panel->slots(host->owner,s[3],s[4],s[5]);
    if(result) api->overlay(host->owner,0,0,NULL);
  }
  return result;
}
static int32_t activate(const cube_host_v1 *h) {
  api = cube_dev(h);
  if (!api || !api->overlay || !api->shortcut || !h->open_page)
    return -71;
  int n = config.read_config(h->owner, v, sizeof v);
  if (n == -2) {
    static const uint8_t defaults[] = {0, 2, 1, 0, 3, 1};
    for (int i = 0; i < 6; i++)
      v[i] = defaults[i];
  } else if (n != 6 || v[0] > 1 || v[1] >= 6 || v[2] >= 5 || v[3] >= 9 ||
             v[4] >= 9 || v[5] >= 9 || v[3] == v[4] || v[4] == v[5] ||
             v[3] == v[5])
    return -22;
  host = h;
  error = 0;
  if (v[0] && apply(v)) {
    host = NULL;
    return -5;
  }
  return 0;
}
static int32_t deactivate(void) {
  if (host && v[0] && api->overlay(host->owner, 0, 0, NULL))
    return -16;
  host = NULL;
  return 0;
}
static const char *title(uint32_t p) {
  return p == 0 ? "灵动点" : p <= 3 ? "功能列表" : NULL;
}
static int32_t render(uint32_t p, const cube_ui_v1 *u) {
  if (!host || p > 3 || cube_layout(u, host->owner, 0, 6))
    return -22;
  if (p) {
    for (int i = 0; i < 9; i++)
      u->row(u->parent, actions[i], NULL, 10 + i,
             CUBE_ROW_RADIO | (v[2 + p] == i ? CUBE_ROW_CHECKED : 0));
  } else {
    const char *const slots[] = {"功能一", "功能二", "功能三"};
    u->row(u->parent, "启用", NULL, 1,
           CUBE_ROW_SWITCH | CUBE_ROW_AFTER(12) |
               (v[0] ? CUBE_ROW_CHECKED : 0));
    u->row(u->parent, "圆点大小", sizes[v[1]], 2,
           CUBE_ROW_LINK | CUBE_ROW_AFTER(12));
    u->row(u->parent, "不透明度", opacity[v[2]], 3,
           CUBE_ROW_LINK | CUBE_ROW_AFTER(13));
    u->row(u->parent, "功能列表", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    for (int i = 0; i < 3; i++)
      u->row(u->parent, slots[i], actions[v[3 + i]], 4 + i,
             CUBE_ROW_LINK | CUBE_ROW_AFTER(12));
  }
  status_row(u);
  return 0;
}
static int32_t event(uint32_t p, uint32_t a) {
  if (!host || p > 3)
    return -22;
  uint8_t next[6];
  for (int i = 0; i < 6; i++)
    next[i] = v[i];
  if (!p) {
    if (!a || a > 6)
      return -22;
    if (a >= 4)
      return host->open_page(host->owner, a - 3);
    next[a - 1] = (next[a - 1] + 1) % (a == 1 ? 2 : a == 2 ? 6 : 5);
  } else {
    if (a < 10 || a > 18)
      return -22;
    for (int i = 3; i < 6; i++)
      if (v[i] == a - 10)
        next[i] = v[2 + p];
    next[2 + p] = a - 10;
  }
  int update = v[0] || next[0];
  error = update ? apply(next) : 0;
  if (!error) {
    error = config.write_config(host->owner, next, sizeof next);
    if (error && update)
      apply(v);
    if (!error)
      for (int i = 0; i < 6; i++)
        v[i] = next[i];
  }
  host->redraw(host->owner);
  return 0;
}
const cube_plugin_v1 cube_plugin = {sizeof(cube_plugin_v1),
                                    CUBE_DESCRIPTOR_MAGIC,
                                    1,
                                    "floating_dot",
                                    4,
                                    activate,
                                    deactivate,
                                    title,
                                    render,
                                    event};
