# Lightdash for Pebble

A Pebble watchapp that rotates through your [Lightdash](https://www.lightdash.com/) saved
charts. Glance at your BI numbers from your wrist — no phone needed once the tiles load.

- **UP / DOWN** — previous / next chart
- **SELECT** — re-fetch the current chart

## Screenshots

| Platform | Big number | Multi-line | Table | Bar list | Gauge |
| -- | -- | -- | -- | -- | -- |
| Color (basalt / flint / gabbro) | ![](media/post/basalt/tile_0_4x.png) | ![](media/post/basalt/tile_1_4x.png) | ![](media/post/basalt/tile_2_4x.png) | ![](media/post/basalt/tile_4_4x.png) | ![](media/post/basalt/tile_5_4x.png) |
| B&W (aplite / diorite) | ![](media/post/aplite/tile_0_4x.png) | ![](media/post/aplite/tile_1_4x.png) | ![](media/post/aplite/tile_2_4x.png) | ![](media/post/aplite/tile_4_4x.png) | ![](media/post/aplite/tile_5_4x.png) |

On color watches, sparkline and bar-list colors come from the chart's ECharts series
config. On B&W watches, a second series is drawn with a 50% stipple (reads as gray)
and the legend swatch matches.

## Supported chart types

| Lightdash `chartConfig.type` | Rendered as |
| -- | -- |
| `big_number` | Large numeric value + optional comparison subtitle |
| `cartesian` (time x-axis) | Multi-line sparkline (up to 3 series), shared y-scale, legend |
| `cartesian` (categorical x) | Horizontal bar list, top 5 by first metric |
| `table` | 2-column table (first visible dim + first metric), top 5 |
| `pie` / `funnel` / `treemap` | Bar list |
| `gauge` | Progress bar in the active section's color + thin color-section legend |
| `sankey` / `map` / `custom` | Table with small "`<type>` not supported" notice |

## Install

Requires the Core Devices Pebble toolchain:

```sh
brew install uv
uv tool install pebble-tool --python 3.13
pebble sdk install latest
```

Then:

```sh
git clone <this repo>
cd pebble-lightdash
pebble build
pebble install --emulator basalt   # simulator
# or sideload to a paired watch over your LAN:
pebble install --phone 192.168.X.Y
```

## Configure

Open the **Pebble** app on your phone → **Apps** → **Lightdash** → tap the **gear icon**.
The configuration page asks for:

| Field | Example |
| -- | -- |
| **Lightdash URL** | `https://app.lightdash.cloud` |
| **Personal Access Token** | Generate in Lightdash → *Settings* → *Personal access tokens* |
| **Chart URLs** | One per line, pasted from your browser on a saved chart page |

Tap **Save**. Tiles refresh immediately, then every 60 seconds while the app is open.

## Limitations

- **Saved charts only** — dashboards are not supported.
- **PAT auth only** — no OAuth flow.
- Polling only runs while the watchapp is open (PebbleKit JS doesn't execute in the
  background on Pebble).
- Sankey, Map, and Custom charts show a small notice and fall back to a table of the
  underlying data.
- Pebble system fonts only ship ASCII glyphs; emoji and accented characters in chart
  names are stripped before display.

## License

MIT.
