/* SPDX-License-Identifier: Apache-2.0 */
#include "src/main.c"
#include <assert.h>
#include <string.h>
#ifndef CHAOS_DISPLAY_WIDTH
#define CHAOS_DISPLAY_WIDTH 336
#define CHAOS_DISPLAY_HEIGHT 480
#endif
#define RIGHT_ANCHOR (CHAOS_DISPLAY_WIDTH - 60u)
#define BOTTOM_ANCHOR (CHAOS_DISPLAY_HEIGHT - 60u)
static uint8_t saved[512];
static uint32_t length, rows;
static int fail, shot_checked;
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
  assert(o == 7 && x == 0 && y == 6);
  return 0;
}
static uint32_t row(uint32_t p, const char *t, const char *v, uint32_t a,
                    uint32_t f) {
  (void)p;
  if (a == 8) {
    assert(!strcmp(t, "截图时显示灵动点") && (f & CUBE_ROW_SWITCH));
    shot_checked = !!(f & CUBE_ROW_CHECKED);
  }
  (void)v;
  (void)a;
  (void)f;
  return ++rows;
}
static cube_fan_host extended;
#define model extended.base.base.base
static cube_fan_model render_fan;
static int32_t attach(uint32_t o, cube_fan_model draw) {
  assert(o == 7 && draw);
  render_fan = draw;
  return 0;
}
static void test_fan(void) {
  static uint8_t image[128 * 128 * 4];
  cube_fan_request req = {0};
  req.value = 64;
  assert(render_fan && render_fan(&req, image) == 48 && image[3] == 0);
  for (unsigned i = 1; i < 4; i++) {
    req.op = i;
    memcpy(req.clock, "13:45", 6);
    assert(render_fan(&req, image) == (256 | 130));
    int visible = 0;
    for (int j = 3; j < 128 * 128 * 4; j += 4)
      visible += image[j] != 0;
    assert(visible > 3000 && visible < 15000);
  }
  req.op = 4;
  req.x = CHAOS_DISPLAY_WIDTH - 36;
  req.y = 36;
  assert(render_fan(&req, NULL) == 3);
  req.x = CHAOS_DISPLAY_WIDTH - 135;
  req.y = 55;
  assert(render_fan(&req, NULL) == 0);
  req.op = 5;
  req.value = 500;
  assert(!render_fan(&req, NULL));
  req.op = 6;
  assert(!render_fan(&req, NULL));
  req.op = 7;
  assert(!render_fan(&req, NULL));
  req.op = 8;
  req.y++;
  assert(render_fan(&req, NULL) == 501);
  req.op = 5;
  assert(!render_fan(&req, NULL));
  req.op = 6;
  req.y = 134;
  req.x = CHAOS_DISPLAY_WIDTH - 57;
  assert(render_fan(&req, NULL) > 700);
  req.op = 9;
  assert(!render_fan(&req, NULL));
}
#define panel model.base.overlay
#define h panel.surface.base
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
  extended.fan = attach;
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
static void (*select_slot)(uint32_t);
static uint32_t action, diameter;
static int32_t overlay(uint32_t o, uint32_t d, uint32_t alpha,
                       void (*f)(uint32_t)) {
  assert(o == 7 && alpha <= 100);
  diameter = d;
  select_slot = f;
  return 0;
}
static int32_t run(uint32_t o, uint32_t id) {
  assert(o == 7);
  action = id;
  return 0;
}
static int32_t open_page(uint32_t o, uint32_t p) {
  assert(o == 7 && p == 1);
  return 0;
}
static uint32_t labels[3];
static int32_t slots(uint32_t o, uint32_t top, uint32_t middle,
                     uint32_t bottom) {
  assert(o == 7);
  labels[0] = top;
  labels[1] = middle;
  labels[2] = bottom;
  return 0;
}
static cube_dock_callback on_release;
static uint32_t anchor;
static int32_t set_dock(uint32_t o, uint32_t p, cube_dock_callback cb) {
  assert(o == 7);
  anchor = p;
  on_release = cb;
  return 0;
}
int main(void) {
  model.dock = set_dock;
  panel.slots = slots;
  cube_host_v1 *b = setup();
  b->open_page = open_page;
  h.overlay = overlay;
  h.shortcut = run;
  assert(!activate(b) && !render(0, view) && rows == 8 && !shot_checked);
  assert(!event(0, 1) && diameter == 48 && select_slot);
  test_fan();
  assert(!event(0, 4) && !render(1, view) && rows == 17);
  assert(v[3] == 0 && v[4] == 3 && v[5] == 1 && alpha[v[2]] == 83);
  assert(!event(1, 11) && v[3] == 1 && v[5] == 0);
  assert(labels[0] == 1 && labels[2] == 0);
  assert(!event(1, 12) && v[3] == 2);
  select_slot(0);
  assert(action == 2);
  cube_fan_request query = {.op = CUBE_FAN_SHOW_IN_SCREENSHOT};
  assert(!render_fan(&query, NULL));
  assert(!event(0, 8) && !error && render_fan(&query, NULL) == 1);
  assert(!render(0, view) && shot_checked && saved[9] == 1);
  fail = 1;
  assert(!event(0, 8) && error && render_fan(&query, NULL) == 1);
  assert(!event(0, 2) && error && diameter == 48);
  fail = 0;
  for (int i = 0; i < 6; i++)
    assert(!event(0, 2));
  assert(diameter == 48);
  assert(on_release && anchor == (RIGHT_ANCHOR | (12u << 16)));
  uint32_t snapped = on_release(120, BOTTOM_ANCHOR);
  assert((snapped >> 16) == BOTTOM_ANCHOR && v[6] == 3 && length == 10);
  assert(!deactivate() && !select_slot);
  assert(!activate(b) && anchor == snapped && render_fan(&query, NULL) == 1);
  fail = 1;
  assert(on_release(12, 190) == snapped);
  fail = 0;
  assert(!event(0, 7) && anchor == (RIGHT_ANCHOR | (12u << 16)));
  assert(!deactivate() && !select_slot);
  saved[9] = 2;
  assert(activate(b) < 0);
  for (int n = 9; n >= 6; n -= 3) {
    length = n;
    assert(!activate(b) && !render_fan(&query, NULL));
    assert(!event(0, 8) && length == 10 && saved[9]);
    assert(!event(0, 8) && !saved[9]);
    assert(!deactivate());
  }
  saved[4] = saved[3];
  assert(activate(b) < 0);
}
