#include "tile.h"

static GFont s_font_title;
static GFont s_font_value_big;
static GFont s_font_value_med;
static GFont s_font_sub;

static void ensure_fonts(void) {
  if (!s_font_title) {
    s_font_title     = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
    s_font_value_big = fonts_get_system_font(FONT_KEY_LECO_42_NUMBERS);
    s_font_value_med = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
    s_font_sub       = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  }
}

static int header_height(void) { return 22; }
static int footer_height(void) { return 14; }

static uint32_t parse_hex_color(const char *s) {
  uint32_t v = 0;
  for (int i = 0; i < 6 && s[i]; i++) {
    char c = s[i];
    int d = 0;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    v = (v << 4) | d;
  }
  return v;
}

static GColor accent_color(const TileState *t, GColor fallback) {
#ifdef PBL_COLOR
  if (t->color[0]) {
    return GColorFromHEX(parse_hex_color(t->color));
  }
#endif
  return fallback;
}

static void draw_header(GContext *ctx, GRect b, const TileState *t) {
  graphics_context_set_text_color(ctx, GColorBlack);
  GRect r = GRect(4, 0, b.size.w - 8, header_height());
  graphics_draw_text(ctx, t->title, s_font_title, r,
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft, NULL);
}

static void draw_footer(GContext *ctx, GRect b, const TileState *t) {
  if (t->count <= 0) return;
  static char buf[16];
  snprintf(buf, sizeof(buf), "%d / %d", t->index + 1, t->count);
  GRect r = GRect(0, b.size.h - footer_height(), b.size.w, footer_height());
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, buf, s_font_sub, r,
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
}

static GRect body_rect(GRect b) {
  return GRect(0, header_height(), b.size.w,
               b.size.h - header_height() - footer_height());
}

static void draw_big_number(GContext *ctx, GRect b, const TileState *t) {
  GRect body = body_rect(b);
  bool has_sub = t->subtitle[0] != '\0';
  int value_h = has_sub ? body.size.h - 22 : body.size.h;
  GRect vr = GRect(0, body.origin.y, body.size.w, value_h);
  graphics_draw_text(ctx, t->value, s_font_value_big, vr,
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
  if (has_sub) {
    GRect sr = GRect(0, body.origin.y + value_h - 6, body.size.w, 22);
    graphics_draw_text(ctx, t->subtitle, s_font_sub, sr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
  }
}

static void draw_kpi_grid(GContext *ctx, GRect b, const TileState *t) {
  GRect body = body_rect(b);
  int n = t->grid_len;
  if (n <= 0) return;
  int cols = (n >= 4) ? 2 : (n >= 2 ? 2 : 1);
  int rows = (n + cols - 1) / cols;
  int cell_w = body.size.w / cols;
  int cell_h = body.size.h / rows;
  for (int i = 0; i < n; i++) {
    int r = i / cols;
    int c = i % cols;
    int x = body.origin.x + c * cell_w;
    int y = body.origin.y + r * cell_h;
    GRect lr = GRect(x + 2, y, cell_w - 4, 16);
    GRect vr = GRect(x + 2, y + 14, cell_w - 4, cell_h - 14);
    graphics_draw_text(ctx, t->grid[i].label, s_font_sub, lr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
    graphics_draw_text(ctx, t->grid[i].value, s_font_value_med, vr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
  }
}

static GColor series_color_at(const TileState *t, int idx, GColor fallback) {
#ifdef PBL_COLOR
  if (idx >= 0 && idx < MAX_SERIES_N && t->series_colors[idx][0]) {
    return GColorFromHEX(parse_hex_color(t->series_colors[idx]));
  }
#endif
  return fallback;
}

static void draw_sparkline(GContext *ctx, GRect b, const TileState *t) {
  GRect body = body_rect(b);

  GRect vr = GRect(0, body.origin.y, body.size.w, 28);
  graphics_draw_text(ctx, t->value, s_font_value_med, vr,
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);

  int n_series = t->series_n > 0 ? t->series_n : 1;
  bool has_legend = (n_series > 1) && (t->series_labels[0][0] != '\0');
  int legend_h = has_legend ? 14 : 0;

  int chart_top = body.origin.y + 30;
  int chart_h   = body.size.h - 30 - legend_h;
  int chart_w   = body.size.w - 8;
  int x0        = 4;

  graphics_context_set_stroke_width(ctx, 2);
  for (int s = 0; s < n_series; s++) {
    int n = t->series_lens[s];
    if (n < 2) continue;
    GColor sc;
    if (n_series > 1) {
      sc = series_color_at(t, s, GColorBlack);
    } else {
      sc = accent_color(t, GColorBlack);
    }
    graphics_context_set_stroke_color(ctx, sc);

    // On B&W, paint series 1+ with a 50% checkerboard stipple so they
    // read as a softer gray line, distinct from the solid series 0.
    bool stipple = false;
#ifndef PBL_COLOR
    if (s > 0) stipple = true;
#endif

    if (stipple) {
      graphics_context_set_stroke_color(ctx, sc);
      for (int i = 1; i < n; i++) {
        int xa = x0 + ((i - 1) * chart_w) / (n - 1);
        int xb = x0 + (i * chart_w) / (n - 1);
        int ya = chart_top + chart_h - (t->series[s][i - 1] * chart_h) / 63;
        int yb = chart_top + chart_h - (t->series[s][i] * chart_h) / 63;
        int dx = xb - xa, dy = yb - ya;
        int steps = (dx < 0 ? -dx : dx);
        int adx = (dy < 0 ? -dy : dy);
        if (adx > steps) steps = adx;
        if (steps == 0) continue;
        for (int k = 0; k <= steps; k++) {
          int x = xa + (dx * k) / steps;
          int y = ya + (dy * k) / steps;
          // 50% dither across a 2px-tall stroke
          for (int dyo = 0; dyo < 2; dyo++) {
            if (((x + y + dyo) & 1) == 0) {
              graphics_draw_pixel(ctx, GPoint(x, y + dyo));
            }
          }
        }
      }
    } else {
      for (int i = 1; i < n; i++) {
        int xa = x0 + ((i - 1) * chart_w) / (n - 1);
        int xb = x0 + (i * chart_w) / (n - 1);
        int ya = chart_top + chart_h - (t->series[s][i - 1] * chart_h) / 63;
        int yb = chart_top + chart_h - (t->series[s][i] * chart_h) / 63;
        graphics_draw_line(ctx, GPoint(xa, ya), GPoint(xb, yb));
      }
    }
  }
  graphics_context_set_stroke_width(ctx, 1);

  if (has_legend) {
    int n = 0;
    for (int i = 0; i < MAX_SERIES_N; i++) {
      if (t->series_labels[i][0]) n++;
    }
    if (n == 0) return;
    int ly = body.origin.y + body.size.h - legend_h;
    int slot_w = body.size.w / n;
    for (int i = 0; i < n; i++) {
      int x = i * slot_w;
      GColor sc = series_color_at(t, i, GColorBlack);
      graphics_context_set_fill_color(ctx, sc);
#ifndef PBL_COLOR
      if (i > 0) {
        // 50% dithered swatch to match the stippled gray line
        for (int dy = 0; dy < 2; dy++) {
          for (int dx = 0; dx < 14; dx++) {
            if (((dx + dy) & 1) == 0) {
              graphics_draw_pixel(ctx, GPoint(x + 2 + dx, ly + 6 + dy));
            }
          }
        }
      } else {
        graphics_fill_rect(ctx, GRect(x + 2, ly + 6, 14, 2), 0, GCornerNone);
      }
#else
      graphics_fill_rect(ctx, GRect(x + 2, ly + 6, 14, 3), 0, GCornerNone);
#endif
      graphics_context_set_text_color(ctx, GColorBlack);
      GRect lr = GRect(x + 18, ly - 1, slot_w - 20, 14);
      graphics_draw_text(ctx, t->series_labels[i], s_font_sub, lr,
                         GTextOverflowModeTrailingEllipsis,
                         GTextAlignmentLeft, NULL);
    }
  }
}

static void draw_bar_list(GContext *ctx, GRect b, const TileState *t) {
  GRect body = body_rect(b);
  int n = t->bars_len;
  if (n <= 0) return;
  int row_h = body.size.h / n;
  if (row_h > 24) row_h = 24;
  int max_bar = body.size.w - 8;
  for (int i = 0; i < n; i++) {
    int y = body.origin.y + i * row_h;
    GRect lr = GRect(4, y, body.size.w - 8, 14);
    graphics_draw_text(ctx, t->bars[i].label, s_font_sub, lr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
    graphics_draw_text(ctx, t->bars[i].value, s_font_sub, lr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentRight, NULL);
    int bw = (max_bar * t->bars[i].pct) / 100;
    if (bw < 1 && t->bars[i].pct > 0) bw = 1;
    graphics_context_set_fill_color(ctx, accent_color(t, GColorBlack));
    graphics_fill_rect(ctx, GRect(4, y + 14, bw, 4),
                       0, GCornerNone);
  }
}

static GColor section_color_for(const TileState *t, int pct, GColor fallback) {
#ifdef PBL_COLOR
  for (int i = 0; i < t->sections_n; i++) {
    if (pct <= t->section_max_pct[i]) {
      return GColorFromHEX(parse_hex_color(t->section_color[i]));
    }
  }
#endif
  return fallback;
}

static void draw_gauge(GContext *ctx, GRect b, const TileState *t) {
  GRect body = body_rect(b);
  int top = body.origin.y;
  int pct = t->bars_len > 0 ? t->bars[0].pct : 0;

  // Big value, colored by current section on color watches
  graphics_context_set_text_color(ctx, section_color_for(t, pct, GColorBlack));
  GRect vr = GRect(0, top + 4, body.size.w, 50);
  graphics_draw_text(ctx, t->value, s_font_value_big, vr,
                     GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, GColorBlack);

  // Main progress bar
  int bar_x = 8;
  int bar_w = body.size.w - 16;
  int bar_y = top + 62;
  int bar_h = 12;

  GColor fill_color = section_color_for(t, pct, GColorBlack);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_rect(ctx, GRect(bar_x, bar_y, bar_w, bar_h));
  int fill_w = (bar_w * pct) / 100;
  if (fill_w > 0) {
    graphics_context_set_fill_color(ctx, fill_color);
    graphics_fill_rect(ctx, GRect(bar_x, bar_y, fill_w, bar_h), 0, GCornerNone);
  }

  // Thin section-legend strip below (color watches only)
  int legend_y = bar_y + bar_h + 3;
  int legend_h = 4;
#ifdef PBL_COLOR
  if (t->sections_n > 0) {
    int prev = 0;
    for (int i = 0; i < t->sections_n; i++) {
      int max_pct = t->section_max_pct[i];
      int seg_x  = bar_x + (bar_w * prev) / 100;
      int seg_x2 = bar_x + (bar_w * max_pct) / 100;
      int seg_w  = seg_x2 - seg_x;
      GColor c = GColorFromHEX(parse_hex_color(t->section_color[i]));
      graphics_context_set_fill_color(ctx, c);
      graphics_fill_rect(ctx, GRect(seg_x, legend_y, seg_w, legend_h), 0, GCornerNone);
      prev = max_pct;
    }
  } else {
    legend_h = 0;
  }
#else
  legend_h = 0;
#endif

  // Subtitle = "min\x1fmax" → split into left/right labels under the strip
  if (t->subtitle[0]) {
    char min_buf[16] = {0};
    char max_buf[16] = {0};
    int li = 0, ri = 0;
    bool seen_sep = false;
    for (int i = 0; t->subtitle[i] && i < (int)sizeof(t->subtitle); i++) {
      char c = t->subtitle[i];
      if (c == '\x1f') { seen_sep = true; continue; }
      if (!seen_sep && li < 15) min_buf[li++] = c;
      else if (seen_sep && ri < 15) max_buf[ri++] = c;
    }
    int label_y = legend_y + legend_h + 2;
    GRect lr = GRect(bar_x, label_y, bar_w, 16);
    graphics_draw_text(ctx, min_buf, s_font_sub, lr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
    graphics_draw_text(ctx, seen_sep ? max_buf : "", s_font_sub, lr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentRight, NULL);
  }
}

static void draw_table(GContext *ctx, GRect b, const TileState *t) {
  GRect body = body_rect(b);
  int top = body.origin.y;
  int avail_h = body.size.h;
  if (t->subtitle[0] != '\0') {
    GRect sr = GRect(4, top, body.size.w - 8, 14);
    graphics_draw_text(ctx, t->subtitle, s_font_sub, sr,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
    top += 14;
    avail_h -= 14;
  }
  int n = t->bars_len;
  if (n <= 0) return;
  int row_h = avail_h / n;
  if (row_h > 22) row_h = 22;
  for (int i = 0; i < n; i++) {
    int y = top + i * row_h;
    GRect r = GRect(4, y, body.size.w - 8, row_h);
    graphics_draw_text(ctx, t->bars[i].label, s_font_sub, r,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
    graphics_draw_text(ctx, t->bars[i].value, s_font_sub, r,
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentRight, NULL);
  }
}

static void draw_error(GContext *ctx, GRect b, const TileState *t) {
  GRect body = body_rect(b);
  graphics_draw_text(ctx, t->error[0] ? t->error : "No data",
                     s_font_sub, body,
                     GTextOverflowModeWordWrap,
                     GTextAlignmentCenter, NULL);
}

void tile_draw(GContext *ctx, GRect bounds, const TileState *t) {
  ensure_fonts();
  graphics_context_set_text_color(ctx, GColorBlack);
  draw_header(ctx, bounds, t);
  switch (t->kind) {
    case TILE_KIND_BIG_NUMBER: draw_big_number(ctx, bounds, t); break;
    case TILE_KIND_KPI_GRID:   draw_kpi_grid  (ctx, bounds, t); break;
    case TILE_KIND_SPARKLINE:  draw_sparkline (ctx, bounds, t); break;
    case TILE_KIND_BAR_LIST:   draw_bar_list  (ctx, bounds, t); break;
    case TILE_KIND_TABLE:      draw_table     (ctx, bounds, t); break;
    case TILE_KIND_GAUGE:      draw_gauge     (ctx, bounds, t); break;
    default:                   draw_error     (ctx, bounds, t); break;
  }
  draw_footer(ctx, bounds, t);
}
