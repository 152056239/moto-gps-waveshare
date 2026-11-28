# NAS 与外网部署

## 1. 端口关系

```text
iPhone → 公网服务器:9592 → FRPC → NAS 127.0.0.1:8001 → 容器:8787
```

三个端口分别属于公网、NAS、容器。`8787` 保留给 Node；NAS 主机绑定 `8001` 对接已有 FRPC。公网端口以自己获准使用的配置为准。

在 `deploy/replica/` 启动地图服务。FRPC 的目标和公网端口在第 6 步配置。

## 2. 在 NAS 准备源码

把复刻源码包解压到 NAS 的独立目录。通过 SSH 登录，进入这个目录；后续命令都在 NAS 项目根目录执行。

```bash
pwd
ls backend/package.json deploy/replica/compose.yaml
sudo docker image ls
```

NAS 账号没有 home 目录时，可以先在文件管理器创建项目目录并使用真实路径。SSH 公钥安装需要可写的 home；该问题与 Node 服务启动分开处理。

## 3. 选择已有 Node 镜像

如果 NAS 已有 `node:latest`，先检查版本和镜像 ID。

```bash
sudo docker run --rm --pull=never node:latest node --version
sudo docker image inspect node:latest --format '{{.Id}}'
```

Node 需为 20 或更高版本。记录版本和镜像 ID；`latest` 标签会随下载变化。

如果本机没有 Node 镜像，在 NAS 镜像管理中取得可用镜像，再执行版本检查。只凭镜像站名称无法判断当前网络是否可达。离线迁移时，镜像架构需匹配 NAS，可在其他 Docker 主机使用 `docker save` 导出并在 NAS `docker load` 导入。

## 4. 配置与启动

```bash
cp deploy/replica/.env.example deploy/replica/.env
chmod 600 deploy/replica/.env
```

编辑 `.env`，填自己的高德 Key：

```dotenv
AMAP_WEB_SERVICE_KEY=填自己的高德Web服务Key
MOTO_NODE_IMAGE=node:latest
MOTO_HOST_PORT=8001
MOTO_CONTAINER_NAME=moto-gps-gateway-8001
```

然后执行：

```bash
sudo bash deploy/replica/start.sh
```

脚本会检查镜像版本、检查项目依赖、必要时安装 npm 依赖，启动单个地图网关并检查本地服务。镜像使用本机缓存；首次 npm 安装仍需访问 npm 仓库。源码通过只读挂载提供给服务，地图缓存使用命名卷。

在飞牛 **Docker → 容器** 中查看实际容器名；本模板通过 Compose 启动，也可在 Compose 项目中查看。若此前已经用 `docker run` 创建同名容器，先使用下节命令核对，按[迁移说明](07_修改与后续计划.md)选择维护方式。

## 5. 本地检查

```bash
sudo docker ps -a --filter name=moto-gps-gateway-8001
sudo docker logs --tail=80 moto-gps-gateway-8001
curl --fail-with-body http://127.0.0.1:8001/healthz
```

健康结果应包含：

```json
{"status":"ok","provider":"amap","ready_for_live_navigation":true}
```

这表示真实 provider 已配置。高德实际可用性还需要搜索和路线接口验证。

## 6. 接上 FRPC

已有 `127.0.0.1:8001 → 公网9592` 时，直接使用这条映射。

首次配置的人在自己的 FRPC 增加一条独立 TCP 代理：

```toml
[[proxies]]
name = "moto-gps"
type = "tcp"
localIP = "127.0.0.1"
localPort = 8001
remotePort = 9592
```

服务地址、凭据与获准端口沿用自己的 FRPC 主配置。`9592` 是本例业务入口；FRPS 控制连接端口另有用途。新增配置前保存原配置副本，保留其他代理条目。

这个目标地址要求 FRPC 可以访问 NAS 主机回环地址。若 FRPC 自身运行在桥接容器里，`127.0.0.1` 指向该容器，需要自行配置主机网络或另一条可达路径。

## 7. 外网验收

在自己的电脑终端设置真实地址：

```bash
export MOTO_GATEWAY_URL='http://你的公网IP:9592/'
bash scripts/replica/check_gateway.sh "$MOTO_GATEWAY_URL"
```

脚本检查健康、地点、候选路线和一块地图瓦片。再用手机关闭 Wi-Fi、使用移动数据访问自己的 `/healthz`，并在 App 测试连接。

HTTP 明文方案与当前跑通链路一致。已有 HTTPS 反向代理的人可让 HTTPS 域名转发到公网业务端口，并让手机填写 HTTPS 根地址。该模板不自动申请证书或配置公网反向代理。

## 8. 日常操作

```bash
sudo docker logs --tail=100 moto-gps-gateway-8001
sudo docker restart moto-gps-gateway-8001
```

换 Key 后需要重建容器以重新读取环境变量。使用本模板时重新执行 `start.sh`。缓存卷独立于容器保留；备份 `.env` 时按密钥文件处理。
