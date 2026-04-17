#pragma once
#include <pebble.h>

#define TILE_KIND_BIG_NUMBER 0
#define TILE_KIND_KPI_GRID   1
#define TILE_KIND_SPARKLINE  2
#define TILE_KIND_BAR_LIST   3
#define TILE_KIND_ERROR      4
#define TILE_KIND_TABLE      5
#define TILE_KIND_GAUGE      6

#define MAX_TITLE_LEN     40
#define MAX_VALUE_LEN     24
#define MAX_SUBTITLE_LEN  40
#define MAX_ERROR_LEN     80
#define MAX_SERIES_LEN    30
#define MAX_SERIES_N      3
#define MAX_BAR_ROWS      5
#define MAX_GRID_CELLS    4
#define MAX_LABEL_LEN     16
#define MAX_CELL_VALUE    14
#define MAX_SECTIONS      4
#define MAX_LEGEND_LABEL  10

typedef struct {
  char  label[MAX_LABEL_LEN];
  char  value[MAX_CELL_VALUE];
  uint8_t pct;
} BarRow;

typedef struct {
  char label[MAX_LABEL_LEN];
  char value[MAX_CELL_VALUE];
} GridCell;

typedef struct {
  int  kind;
  int  index;
  int  count;
  char title[MAX_TITLE_LEN];
  char value[MAX_VALUE_LEN];
  char subtitle[MAX_SUBTITLE_LEN];
  char error[MAX_ERROR_LEN];
  char color[8];   // "RRGGBB" hex, empty = use default
  uint8_t series[MAX_SERIES_N][MAX_SERIES_LEN];
  int  series_lens[MAX_SERIES_N];
  char series_colors[MAX_SERIES_N][8];
  int  series_n;
  int  sections_n;
  int  section_max_pct[MAX_SECTIONS];
  char section_color[MAX_SECTIONS][8];
  char series_labels[MAX_SERIES_N][MAX_LEGEND_LABEL];
  BarRow bars[MAX_BAR_ROWS];
  int  bars_len;
  GridCell grid[MAX_GRID_CELLS];
  int  grid_len;
} TileState;

void tile_draw(GContext *ctx, GRect bounds, const TileState *t);
