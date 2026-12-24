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
/* Bytes 0..8 belong to the existing dock model. The last byte is a
 * screenshot preference, independent of drag/size/slot updates. */
enum { SHOW_IN_SHOT = 9, CONFIG_BYTES = 10 };
static uint8_t v[CONFIG_BYTES];
extern uint32_t dot_fan(const uint8_t *, const cube_fan_request *, uint8_t *);
static uint32_t fan(const cube_fan_request *request, uint8_t *pixels) {
  if (request && request->op == CUBE_FAN_SHOW_IN_SCREENSHOT)
    return v[SHOW_IN_SHOT];
  return dot_fan(v, request, pixels);
}
extern int32_t dot_parse(const uint8_t *, uint32_t, uint8_t *);
extern uint32_t dot_update(uint8_t *, uint32_t, int32_t, int32_t);
static uint32_t released(int32_t x, int32_t y) {
  uint8_t next[CONFIG_BYTES];
  for (int i = 0; i < CONFIG_BYTES; i++)
    next[i] = v[i];
  uint32_t anchor = dot_update(next, 1, x, y);
  error = config.write_config(host->owner, next, sizeof next);
  if (error)
    return dot_update(v, 0, 0, 0);
  for (int i = 0; i < CONFIG_BYTES; i++)
    v[i] = next[i];
  return anchor;
}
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
static int apply(uint8_t *s) {
  int result = api->overlay(host->owner, s[0] ? 32 + 8 * s[1] : 0, alpha[s[2]],
                            s[0] ? shortcut : NULL);
  if (!result && s[0] && host->size >= sizeof(cube_overlay_host)) {
    const cube_overlay_host *panel = (const void *)host;
    if (panel->slots)
      result = panel->slots(host->owner, s[3], s[4], s[5]);
    const cube_model_host *model = (const void *)host;
    if (!result)
      result = model->dock(host->owner, dot_update(s, 0, 0, 0), released);
    if (!result && host->size >= sizeof(cube_fan_host)) {
      const cube_fan_host *ext = (const void *)host;
      if (ext->fan)
        result = ext->fan(host->owner, fan);
    }
    if (result)
      api->overlay(host->owner, 0, 0, NULL);
  }
  return result;
}
static int32_t activate(const cube_host_v1 *h) {
  api = cube_dev(h);
  if (!api || !api->overlay || !api->shortcut || !h->open_page)
    return -71;
  if (h->size < sizeof(cube_model_host) || !((const cube_model_host *)h)->dock)
    return -71;
  uint8_t bytes[16] = {0};
  int n = config.read_config(h->owner, bytes, sizeof bytes);
  v[SHOW_IN_SHOT] = 0;
  if (n == CONFIG_BYTES) {
    if (bytes[SHOW_IN_SHOT] > 1)
      return -22;
    v[SHOW_IN_SHOT] = bytes[SHOW_IN_SHOT];
    n = 9;
  }
  if (n == -2) {
    n = cube_previous(h, bytes, sizeof bytes);
    if (n < 0 || dot_parse(bytes, n, v))
      dot_parse(bytes, 0, v);
  } else if ((n != 6 && n != 9) || dot_parse(bytes, n, v))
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
    u->row(u->parent, "截图时显示灵动点", NULL, 8,
           CUBE_ROW_SWITCH | CUBE_ROW_AFTER(12) |
               (v[SHOW_IN_SHOT] ? CUBE_ROW_CHECKED : 0));
    if (v[6] != 1 || v[7] || v[8])
      u->row(u->parent, "恢复右上角", NULL, 7, CUBE_ROW_LINK);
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
  uint8_t next[CONFIG_BYTES];
  for (int i = 0; i < CONFIG_BYTES; i++)
    next[i] = v[i];
  if (!p) {
    if (!a || a > 8)
      return -22;
    if (a == 8)
      next[SHOW_IN_SHOT] ^= 1;
    else if (a == 7)
      dot_update(next, 3, 0, 0);
    else if (a >= 4)
      return host->open_page(host->owner, a - 3);
    else
      next[a - 1] = (next[a - 1] + 1) % (a == 1 ? 2 : a == 2 ? 6 : 5);
  } else {
    if (a < 10 || a > 18)
      return -22;
    dot_update(next, 2, p - 1, a - 10);
  }
  int update = a != 8 && (v[0] || next[0]);
  error = update ? apply(next) : 0;
  if (!error) {
    error = config.write_config(host->owner, next, sizeof next);
    if (error && update)
      apply(v);
    if (!error)
      for (int i = 0; i < CONFIG_BYTES; i++)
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
