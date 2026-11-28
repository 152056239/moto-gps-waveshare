#!/usr/bin/env bash
set -euo pipefail

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cd "${repo_dir}"
npx --yes lv_font_conv \
  --font third_party/lvgl/scripts/built_in_font/SourceHanSansSC-Normal.otf \
  --range 0x3000-0x303F,0x4E00-0x9FFF,0xFF00-0xFFEF \
  --size 16 \
  --bpp 4 \
  --format lvgl \
  --no-compress \
  --lv-fallback lv_font_montserrat_16 \
  -o shared/nav_ui/assets/moto_font_nav_16.c
