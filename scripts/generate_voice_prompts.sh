#!/usr/bin/env bash
set -euo pipefail

repository_root="$(cd "$(dirname "$0")/.." && pwd)"
output_dir="$repository_root/platforms/esp32/main/audio"
temporary_dir="$(mktemp -d)"
trap 'rm -rf "$temporary_dir"' EXIT
mkdir -p "$output_dir"

prompts=(
  "voice_ready|语音导航已开启"
  "navigation_started|开始导航"
  "ahead_300|前方三百米"
  "ahead_100|前方一百米"
  "ahead_50|前方五十米"
  "now|现在"
  "straight|继续直行"
  "slight_left|向左前方行驶"
  "left|左转"
  "slight_right|向右前方行驶"
  "right|右转"
  "uturn|掉头"
  "roundabout|进入环岛"
  "exit|从出口驶出"
  "rerouting|正在重新规划路线"
  "arrived|已到达目的地"
)

for prompt in "${prompts[@]}"; do
  name="${prompt%%|*}"
  text="${prompt#*|}"
  aiff="$temporary_dir/$name.aiff"
  say -v Tingting -r 185 -o "$aiff" -- "$text"
  ffmpeg -hide_banner -loglevel error -y -i "$aiff" \
    -af "loudnorm=I=-17:TP=-2:LRA=7,afade=t=in:st=0:d=0.02,areverse,afade=t=in:st=0:d=0.04,areverse" \
    -ar 22050 -ac 1 -f s16le "$output_dir/$name.pcm"
done

echo "Generated ${#prompts[@]} voice prompts in $output_dir"
