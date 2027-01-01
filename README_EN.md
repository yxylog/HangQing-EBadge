# XiaoQi Stock Assistant — EBadge 360 (XIAOQISTOCK)

English summary of a work-in-progress port of XiaoQi Stock Assistant (1.75C `v1.1.4-fx` FX/gold branch) to an ESP32-S3, 360×360 ST77916 QSPI round LCD badge with CST816 touch.

**Status:** `v0.1.0` preview. Compiles with ESP-IDF `v5.5` + LVGL `8.3.11` and passes the upstream `pack_app.py` verifier; **not yet validated on physical hardware**.

Key points:
- Market quotes/K-line/news/watchlist logic reused from XiaoQi (A-shares, US stocks, XAUUSD and FX including USDCNH). Voice and self-managed OTA are stubbed out in v0.1.0.
- Platform BSP, LVGL 8.3.11, touch, audio/CC service and top-pull-down control center are kept intact.
- Two install modes: local USB flash into `factory` (SINGLE mode, replaces the launcher image in `factory` without erasing NVS/appdata; recover via official recovery package) or upload `XIAOQISTOCK_app.bin` (~2.06 MiB, under the 2.9 MiB slot cap) to the platform and install into an `ota_N` slot (MULTI mode, official launcher retained).
- Large Chinese font coverage is externalized: a 20px 2bpp LVGL `.bin` font covering `U+3400–U+9FFF` (~2.71 MiB) is uploaded once over Wi-Fi HTTP into `/appdata/XIAOQISTOCK/` and loaded at runtime via `lv_font_load`. Fixed UI labels use the platform subset font.

See **README.md** (Chinese, full instructions) and **PORTING.md** (architecture notes). Code license: Apache-2.0 with upstream notices retained; fonts under SIL OFL 1.1. Independent third-party port, not endorsed by SDGOODS.
