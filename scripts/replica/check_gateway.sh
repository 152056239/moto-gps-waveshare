#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 1 || ! "$1" =~ ^https?:// ]]; then
  printf '用法：bash scripts/replica/check_gateway.sh https://自己的网关/\n' >&2
  exit 1
fi
base_url="${1%/}"
check_dir=$(mktemp -d)
trap 'rm -f "$check_dir/health.json" "$check_dir/places.json" "$check_dir/routes.json" "$check_dir/tile.json"; rmdir "$check_dir"' EXIT
curl_args=(--noproxy '*' --fail-with-body --silent --show-error --connect-timeout 8 --max-time 45)
curl "${curl_args[@]}" "$base_url/healthz" -o "$check_dir/health.json"
curl "${curl_args[@]}" --get --data-urlencode 'keywords=济南西站' \
  "$base_url/v1/places" -o "$check_dir/places.json"
curl "${curl_args[@]}" -H 'Content-Type: application/json' \
  --data '{"protocol_version":1,"request_id":41,"route_mode":"driving","origin":{"coordinate_system":"WGS84","longitude_deg":116.397389,"latitude_deg":39.908722},"destination":{"coordinate_system":"WGS84","longitude_deg":116.410886,"latitude_deg":39.92015},"is_reroute":false}' \
  "$base_url/v1/route-options" -o "$check_dir/routes.json"
curl "${curl_args[@]}" "$base_url/v1/map/tiles/15/27023/12792" -o "$check_dir/tile.json"
python3 - "$check_dir" <<'PY'
import json
import pathlib
import sys
root = pathlib.Path(sys.argv[1])
health, places, routes, tile = [json.loads((root / name).read_text()) for name in
                              ('health.json', 'places.json', 'routes.json', 'tile.json')]
checks = {
    '健康与实时 provider': health.get('status') == 'ok' and health.get('provider') == 'amap'
                          and health.get('ready_for_live_navigation') is True,
    '地点搜索': bool(places.get('places')),
    '候选路线': any(len(r.get('polyline', [])) >= 2 for r in routes.get('routes', [])),
    '地图瓦片': tile.get('schema_version') is not None and isinstance(tile.get('roads'), list),
}
for label, passed in checks.items():
    print(f'{label}：{"通过" if passed else "失败"}')
sys.exit(0 if all(checks.values()) else 1)
PY
