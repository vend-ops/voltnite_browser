#include "duktape.h"
#include "lvgl.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
  const char *name;
  const unsigned char *data;
  size_t size;
} Asset;
#include "assets.h"
#define EQ(a, b) (strcmp((a), (b)) == 0)
static const Asset *file(const char *name) {
  for (const Asset *p = assets; p->name; p++)
    if (EQ(p->name, name))
      return p;
  return NULL;
}
typedef struct {
  char tag[16], id[32], cls[32], click[128];
  lv_obj_t *o, *label;
  lv_image_dsc_t img;
} Node;
static Node nodes[64];
static int count;
static duk_context *vm;
static const Asset *next;
static uint32_t start;
int js_timeout(void *unused) {
  (void)unused;
  return lv_tick_elaps(start) > 250;
}
static duk_ret_t open_page(duk_context *c) {
  const char *s = duk_require_string(c, 0);
  const Asset *a = file(s);
  if (!a || strlen(s) < 6 || !EQ(s + strlen(s) - 5, ".html"))
    return DUK_RET_RANGE_ERROR;
  next = a;
  return 0;
}
static duk_ret_t set_text(duk_context *c) {
  const char *id = duk_require_string(c, 0), *s = duk_require_string(c, 1);
  if (strlen(s) > 1024)
    return DUK_RET_RANGE_ERROR;
  for (int i = 0; i < count; i++)
    if (nodes[i].label && EQ(nodes[i].id, id)) {
      lv_label_set_text(nodes[i].label, s);
      return 0;
    }
  return DUK_RET_RANGE_ERROR;
}
static int run(const char *code) {
  start = lv_tick_get();
  int rc = duk_peval_string(vm, code);
  if (rc) {
    printf("JS error %s\n", duk_safe_to_string(vm, -1));
    next = NULL;
  }
  duk_pop(vm);
  return !rc;
}
static char *trim(char *p) {
  while (isspace((unsigned char)*p))
    p++;
  size_t n = strlen(p);
  while (n && isspace((unsigned char)p[n - 1]))
    p[--n] = 0;
  return p;
}
static void box(lv_obj_t *o) {
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_gap(o, 10, 0);
}
static void style(Node *n, const char *css) {
  lv_obj_t *o = n->o;
  while (css && *css) {
    const char *a = strchr(css, '{');
    if (!a || a - css >= 64)
      return;
    const char *b = strchr(a, '}');
    if (!b || b - a >= 512)
      return;
    char key[64] = {0}, body[512] = {0};
    memcpy(key, css, a - css);
    memcpy(body, a + 1, b - a - 1);
    css = b + 1;
    char *k = trim(key);
    if (!(EQ(k, n->tag) || (*k == '.' && EQ(k + 1, n->cls)) ||
          (*k == '#' && EQ(k + 1, n->id))))
      continue;
    char *save = NULL;
    for (char *p = strtok_r(body, ";", &save); p;
         p = strtok_r(NULL, ";", &save)) {
      char *v = strchr(p, ':');
      if (!v)
        continue;
      *v++ = 0;
      v = trim(v);
      p = trim(p);
      int x = atoi(v);
      if (x < 0 || x > 1024)
        x = 0;
      lv_color_t color = lv_color_hex(*v == '#' ? strtoul(v + 1, NULL, 16) : 0);
      if (EQ(p, "background-color")) {
        lv_obj_set_style_bg_color(o, color, 0);
        lv_obj_set_style_bg_opa(o, 255, 0);
      } else if (EQ(p, "color"))
        lv_obj_set_style_text_color(o, color, 0);
      else if (EQ(p, "padding"))
        lv_obj_set_style_pad_all(o, x, 0);
      else if (EQ(p, "gap"))
        lv_obj_set_style_pad_gap(o, x, 0);
      else if (EQ(p, "width"))
        lv_obj_set_width(o, x);
      else if (EQ(p, "height"))
        lv_obj_set_height(o, x);
      else if (EQ(p, "border-radius"))
        lv_obj_set_style_radius(o, x, 0);
      else if (EQ(p, "font-size") && x == 24)
        lv_obj_set_style_text_font(o, &lv_font_montserrat_24, 0);
      else if (EQ(p, "flex-direction"))
        lv_obj_set_flex_flow(o, EQ(v, "row") ? LV_FLEX_FLOW_ROW
                                             : LV_FLEX_FLOW_COLUMN);
      else if (EQ(p, "align-items") && EQ(v, "center"))
        lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
    }
  }
}
static int attr(const char *p, const char *key, char *out, size_t cap) {
  char pat[32];
  snprintf(pat, sizeof pat, " %s=\"", key);
  p = strstr(p, pat);
  if (!p)
    return 1;
  p += strlen(pat);
  const char *end = strchr(p, '"');
  if (!end || (size_t)(end - p) >= cap)
    return 0;
  memcpy(out, p, end - p);
  return 1;
}
static void clicked(lv_event_t *e) {
  Node *n = lv_event_get_user_data(e);
  if (*n->click)
    run(n->click);
}
static int parse(const Asset *a) {
  if (a->size > 16384)
    return 0;
  static char html[16385];
  memcpy(html, a->data, a->size + 1);
  const Asset *css = file("style.css");
  lv_obj_t *stack[12] = {lv_screen_active()};
  int depth = 0;
  char *p = html;
  while (*(p = trim(p))) {
    if (*p != '<')
      return 0;
    char *end = strchr(++p, '>');
    if (!end)
      return 0;
    *end = 0;
    char *tail = end + 1;
    if (EQ(p, "/div")) {
      if (!depth)
        return 0;
      depth--;
      p = tail;
      continue;
    }
    if (count >= 64)
      return 0;
    Node *n = &nodes[count++];
    if (sscanf(p, "%15s", n->tag) != 1 || !attr(p, "id", n->id, sizeof n->id) ||
        !attr(p, "class", n->cls, sizeof n->cls) ||
        !attr(p, "onclick", n->click, sizeof n->click))
      return 0;
    lv_obj_t *parent = stack[depth];
    if (EQ(n->tag, "div")) {
      if (depth >= 11)
        return 0;
      n->o = lv_obj_create(parent);
      box(n->o);
      stack[++depth] = n->o;
    } else if (EQ(n->tag, "img")) {
      char name[80] = {0};
      if (!attr(p, "src", name, sizeof name))
        return 0;
      const Asset *img = file(name);
      if (!img || img->size < 16)
        return 0;
      size_t k = 2;
      const unsigned char *b = img->data;
      while (k + 9 < img->size && b[k] == 255 && b[k + 1] != 192) {
        size_t len = b[k + 2] * 256 + b[k + 3];
        if (len < 2)
          return 0;
        k += len + 2;
      }
      if (k + 9 >= img->size || b[k] != 255 || b[k + 1] != 192)
        return 0;
      n->img.header.h = b[k + 5] * 256 + b[k + 6];
      n->img.header.w = b[k + 7] * 256 + b[k + 8];
      n->img.header.magic = LV_IMAGE_HEADER_MAGIC;
      n->img.header.cf = LV_COLOR_FORMAT_RAW;
      n->img.data = img->data;
      n->img.data_size = img->size;
      n->o = lv_image_create(parent);
      lv_image_set_src(n->o, &n->img);
    } else {
      char close[24];
      snprintf(close, sizeof close, "</%s>", n->tag);
      char *stop = strchr(tail, '<');
      if (!stop || strncmp(stop, close, strlen(close)))
        return 0;
      *stop = 0;
      if (EQ(n->tag, "button")) {
        n->o = lv_button_create(parent);
        lv_obj_remove_style_all(n->o);
        lv_obj_set_size(n->o, 180, 52);
        n->label = lv_label_create(n->o);
        lv_obj_center(n->label);
        lv_obj_add_event_cb(n->o, clicked, LV_EVENT_CLICKED, n);
      } else if (EQ(n->tag, "h1") || EQ(n->tag, "p")) {
        n->o = n->label = lv_label_create(parent);
        if (EQ(n->tag, "h1"))
          lv_obj_set_style_text_font(n->o, &lv_font_montserrat_24, 0);
      } else
        return 0;
      lv_label_set_text(n->label, trim(tail));
      tail = stop + strlen(close);
    }
    style(n, css ? (const char *)css->data : NULL);
    p = tail;
  }
  return !depth && count;
}
int navigate(void) {
  const Asset *a = next;
  if (!a)
    return 1;
  next = NULL;
  if (vm)
    duk_destroy_heap(vm);
  lv_obj_t *root = lv_screen_active();
  lv_obj_clean(root);
  lv_image_cache_drop(NULL);
  memset(nodes, 0, sizeof nodes);
  count = 0;
  box(root);
  lv_obj_set_height(root, lv_pct(100));
  lv_obj_scroll_to_y(root, 0, LV_ANIM_OFF);
  vm = duk_create_heap_default();
  if (!vm)
    return 0;
  duk_push_object(vm);
  duk_push_c_function(vm, open_page, 1);
  duk_put_prop_string(vm, -2, "openPage");
  duk_push_c_function(vm, set_text, 2);
  duk_put_prop_string(vm, -2, "setText");
  duk_put_global_string(vm, "device");
  printf("PAGE %s\n", a->name);
  const Asset *js = file("app.js");
  if (!parse(a) || (js && !run((const char *)js->data))) {
    lv_obj_clean(root);
    lv_label_set_text(lv_label_create(root), "Page error");
    return 0;
  }
  return 1;
}
int home(void) {
  next = file("index.html");
  return next && navigate();
}
int tap(int x, int y) {
  lv_obj_update_layout(lv_screen_active());
  for (int i = count - 1; i >= 0; i--) {
    Node *n = &nodes[i];
    if (!EQ(n->tag, "button"))
      continue;
    lv_area_t r;
    lv_obj_get_coords(n->o, &r);
    if (x >= r.x1 && x <= r.x2 && y >= r.y1 && y <= r.y2) {
      lv_obj_send_event(n->o, LV_EVENT_CLICKED, NULL);
      return navigate();
    }
  }
  return 0;
}
