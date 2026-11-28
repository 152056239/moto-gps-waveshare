#!/usr/bin/env bash
# Only manages this gateway. No FRPC edits, global Docker changes or deletions.
set -euo pipefail
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
project_dir=$(cd -- "$script_dir/../.." && pwd)
env_file="$script_dir/.env"
if [[ ! -f "$env_file" ]]; then
  printf '%s\n' '先复制 deploy/replica/.env.example 为 .env，填写自己的高德 Key。' >&2
  exit 1
fi
if grep -q 'replace_with_your_amap_web_service_key' "$env_file"; then
  printf '%s\n' '请先填写自己的高德 Web 服务 Key。' >&2
  exit 1
fi
compose=(docker compose --env-file "$env_file" -f "$script_dir/compose.yaml")
image=$("${compose[@]}" config --images)
docker image inspect "$image" --format '使用本地镜像：{{.Id}}'
docker run --rm --pull=never "$image" node -e \
  'console.log("Node",process.version); if(Number(process.versions.node.split(".")[0])<20)process.exit(1)'
container_name=$("${compose[@]}" config --format json | \
  docker run --rm -i --pull=never "$image" node -e \
  'let s="";process.stdin.on("data",x=>s+=x);process.stdin.on("end",()=>console.log(JSON.parse(s).services.gateway.container_name))')
if docker container inspect "$container_name" >/dev/null 2>&1; then
  existing_project=$(docker inspect --format '{{index .Config.Labels "com.docker.compose.project"}}' "$container_name")
  if [[ "$existing_project" != 'moto-gps-replica' ]]; then
    printf '容器 %s 已存在且由其他方式管理。请按迁移说明保留原容器，选择独立名字和空闲端口。\n' "$container_name" >&2
    exit 1
  fi
fi
if ! docker run --rm --pull=never \
  --mount "type=bind,source=$project_dir/backend,target=/app,readonly" \
  -w /app "$image" node --input-type=module -e \
  'await Promise.all([import("@mapbox/vector-tile"),import("pbf"),import("pmtiles")])'; then
  printf '%s\n' '安装 package-lock.json 对应依赖；此步骤需要 npm 仓库网络。'
  docker run --rm --pull=never \
    --mount "type=bind,source=$project_dir/backend,target=/app" \
    -w /app "$image" npm ci --omit=dev --cache /tmp/moto-npm-cache
fi
"${compose[@]}" up -d --no-build --pull never
for attempt in {1..30}; do
  if "${compose[@]}" exec -T gateway node -e \
    'fetch("http://127.0.0.1:8787/healthz").then(async r=>{const j=await r.json();if(!r.ok||j.provider!=="amap"||!j.ready_for_live_navigation)process.exit(1);console.log(JSON.stringify(j))}).catch(()=>process.exit(1))'; then
    "${compose[@]}" ps
    exit 0
  fi
  sleep 2
done
"${compose[@]}" logs --tail=100 gateway >&2
printf '%s\n' '容器内健康检查未通过，请检查上方日志。' >&2
exit 1
