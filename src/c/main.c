#include <pebble.h>
#include "tile.h"

static Window *s_window;
static Layer  *s_canvas;

static TileState s_tile = {
  .kind  = TILE_KIND_ERROR,
  .index = 0,
  .count = 0,
  .error = "Connecting...",
};

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  tile_draw(ctx, b, &s_tile);
}

static void request_tile(int idx) {
  DictionaryIterator *it;
  AppMessageResult r = app_message_outbox_begin(&it);
  if (r != APP_MSG_OK) return;
  dict_write_int32(it, MESSAGE_KEY_TILE_INDEX, idx);
  app_message_outbox_send();
}

static int next_index(int delta) {
  int n = s_tile.count > 0 ? s_tile.count : 1;
  int i = (s_tile.index + delta) % n;
  if (i < 0) i += n;
  return i;
}

static void up_click(ClickRecognizerRef rec, void *ctx) {
  request_tile(next_index(-1));
}
static void down_click(ClickRecognizerRef rec, void *ctx) {
  request_tile(next_index(1));
}
static void select_click(ClickRecognizerRef rec, void *ctx) {
  vibes_short_pulse();
  DictionaryIterator *it;
  if (app_message_outbox_begin(&it) != APP_MSG_OK) return;
  dict_write_int32(it, MESSAGE_KEY_REFRESH_TILE, s_tile.index);
  app_message_outbox_send();
}

static void click_config(void *ctx) {
  window_single_click_subscribe(BUTTON_ID_UP,     up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN,   down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
}

static void copy_str(char *dst, size_t cap, const char *src) {
  if (!src) { dst[0] = '\0'; return; }
  strncpy(dst, src, cap - 1);
  dst[cap - 1] = '\0';
}

// Parse "12,34,...;10,20,...;..." (semicolon between series, comma between points).
static void parse_series(const char *s) {
  s_tile.series_n = 0;
  for (int i = 0; i < MAX_SERIES_N; i++) s_tile.series_lens[i] = 0;
  if (!s || !*s) return;
  int sidx = 0;
  int v = 0;
  bool any = false;
  while (sidx < MAX_SERIES_N) {
    char c = *s++;
    if (c >= '0' && c <= '9') {
      v = v * 10 + (c - '0');
      any = true;
    } else {
      if (any && s_tile.series_lens[sidx] < MAX_SERIES_LEN) {
        if (v > 63) v = 63;
        s_tile.series[sidx][s_tile.series_lens[sidx]++] = (uint8_t)v;
      }
      v = 0;
      any = false;
      if (c == '\0') break;
      if (c == ';') {
        if (s_tile.series_lens[sidx] > 0) sidx++;
      }
    }
  }
  s_tile.series_n = (s_tile.series_lens[sidx] > 0) ? sidx + 1 : sidx;
}

// Parse "70:FF3131|90:FFFF00|100:39FF14" into s_tile.section_*.
static void parse_sections(const char *s) {
  s_tile.sections_n = 0;
  if (!s || !*s) return;
  while (*s && s_tile.sections_n < MAX_SECTIONS) {
    int max_pct = 0;
    bool any_n = false;
    while (*s && *s != ':' && *s != '|') {
      if (*s >= '0' && *s <= '9') { max_pct = max_pct * 10 + (*s - '0'); any_n = true; }
      s++;
    }
    if (*s == ':') s++;
    int ci = 0;
    while (*s && *s != '|' && ci < 7) {
      s_tile.section_color[s_tile.sections_n][ci++] = *s++;
    }
    s_tile.section_color[s_tile.sections_n][ci] = '\0';
    if (any_n) {
      if (max_pct > 100) max_pct = 100;
      s_tile.section_max_pct[s_tile.sections_n] = max_pct;
      s_tile.sections_n++;
    }
    if (*s == '|') s++;
  }
}

// Parse "Merged|Total|..." into s_tile.series_labels.
static void parse_legend(const char *s) {
  for (int i = 0; i < MAX_SERIES_N; i++) s_tile.series_labels[i][0] = '\0';
  if (!s || !*s) return;
  int idx = 0, ci = 0;
  while (*s && idx < MAX_SERIES_N) {
    char c = *s++;
    if (c == '|') {
      s_tile.series_labels[idx][ci] = '\0';
      idx++; ci = 0;
    } else if (ci < MAX_LEGEND_LABEL - 1) {
      s_tile.series_labels[idx][ci++] = c;
    }
  }
  if (idx < MAX_SERIES_N) s_tile.series_labels[idx][ci] = '\0';
}

// Parse "BF00FF|00D4FF|..." into s_tile.series_colors.
static void parse_series_colors(const char *s) {
  for (int i = 0; i < MAX_SERIES_N; i++) s_tile.series_colors[i][0] = '\0';
  if (!s || !*s) return;
  int idx = 0, ci = 0;
  while (*s && idx < MAX_SERIES_N) {
    char c = *s++;
    if (c == '|') {
      s_tile.series_colors[idx][ci] = '\0';
      idx++; ci = 0;
    } else if (ci < 7) {
      s_tile.series_colors[idx][ci++] = c;
    }
  }
  if (idx < MAX_SERIES_N) s_tile.series_colors[idx][ci] = '\0';
}

// Parse "label\x1fvalue\x1fpct\x1elabel\x1fvalue\x1fpct..." (\x1e = record sep, \x1f = field sep)
static void parse_bars(const char *s) {
  s_tile.bars_len = 0;
  if (!s || !*s) return;
  const char *p = s;
  while (*p && s_tile.bars_len < MAX_BAR_ROWS) {
    BarRow *row = &s_tile.bars[s_tile.bars_len];
    int field = 0; int wi = 0; row->label[0] = '\0'; row->value[0] = '\0'; row->pct = 0;
    int pct_acc = 0; bool pct_any = false;
    while (*p && *p != '\x1e') {
      char c = *p++;
      if (c == '\x1f') { field++; wi = 0; continue; }
      if (field == 0 && wi < MAX_LABEL_LEN - 1) { row->label[wi++] = c; row->label[wi] = '\0'; }
      else if (field == 1 && wi < MAX_CELL_VALUE - 1) { row->value[wi++] = c; row->value[wi] = '\0'; }
      else if (field == 2 && c >= '0' && c <= '9') { pct_acc = pct_acc * 10 + (c - '0'); pct_any = true; }
    }
    if (pct_any) { if (pct_acc > 100) pct_acc = 100; row->pct = (uint8_t)pct_acc; }
    s_tile.bars_len++;
    if (*p == '\x1e') p++;
  }
}

// Parse "label\x1fvalue\x1elabel\x1fvalue..." for grid cells.
static void parse_grid(const char *s) {
  s_tile.grid_len = 0;
  if (!s || !*s) return;
  const char *p = s;
  while (*p && s_tile.grid_len < MAX_GRID_CELLS) {
    GridCell *cell = &s_tile.grid[s_tile.grid_len];
    int field = 0; int wi = 0; cell->label[0] = '\0'; cell->value[0] = '\0';
    while (*p && *p != '\x1e') {
      char c = *p++;
      if (c == '\x1f') { field++; wi = 0; continue; }
      if (field == 0 && wi < MAX_LABEL_LEN - 1) { cell->label[wi++] = c; cell->label[wi] = '\0'; }
      else if (field == 1 && wi < MAX_CELL_VALUE - 1) { cell->value[wi++] = c; cell->value[wi] = '\0'; }
    }
    s_tile.grid_len++;
    if (*p == '\x1e') p++;
  }
}

static void inbox_received(DictionaryIterator *it, void *ctx) {
  Tuple *t;
  if ((t = dict_find(it, MESSAGE_KEY_TILE_KIND)))     s_tile.kind  = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_TILE_INDEX)))    s_tile.index = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_TILE_COUNT)))    s_tile.count = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_TILE_TITLE)))    copy_str(s_tile.title,    MAX_TITLE_LEN,    t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_VALUE)))    copy_str(s_tile.value,    MAX_VALUE_LEN,    t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_SUBTITLE))) copy_str(s_tile.subtitle, MAX_SUBTITLE_LEN, t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_ERROR)))    copy_str(s_tile.error,    MAX_ERROR_LEN,    t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_SERIES)))   parse_series(t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_BARS)))     parse_bars(t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_GRID)))     parse_grid(t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_SECTIONS))) parse_sections(t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_LEGEND)))   parse_legend(t->value->cstring);
  if ((t = dict_find(it, MESSAGE_KEY_TILE_COLOR))) {
    // For sparkline (and others), TILE_COLOR is either a single hex
    // or pipe-separated per-series colors.
    const char *cs = t->value->cstring;
    if (cs && strchr(cs, '|')) {
      parse_series_colors(cs);
      s_tile.color[0] = '\0';
    } else {
      copy_str(s_tile.color, sizeof(s_tile.color), cs);
      for (int i = 0; i < MAX_SERIES_N; i++) s_tile.series_colors[i][0] = '\0';
    }
  }
  layer_mark_dirty(s_canvas);
}

static void inbox_dropped(AppMessageResult r, void *ctx) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "inbox dropped: %d", r);
}

static void window_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  GRect b = layer_get_bounds(root);
  s_canvas = layer_create(b);
  layer_set_update_proc(s_canvas, canvas_update_proc);
  layer_add_child(root, s_canvas);
}

static void window_unload(Window *w) {
  layer_destroy(s_canvas);
}

static void init(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorWhite);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = window_load, .unload = window_unload,
  });
  window_set_click_config_provider(s_window, click_config);

  app_message_register_inbox_received(inbox_received);
  app_message_register_inbox_dropped(inbox_dropped);
  app_message_open(512, 64);

  window_stack_push(s_window, true);
  request_tile(0);
}

static void deinit(void) {
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
