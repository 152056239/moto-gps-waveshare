# MOTO GPS 圆屏导航复刻

2026-11-28 · 微雪 1.75C + iPhone + 自建网关

iPhone 负责定位和规划路线，经蓝牙把转向、距离和路名发到微雪 1.75C 圆屏。圆屏支持滑动调亮度和板载语音。高德搜索、路线和地图数据由自建网关提供。

[在线阅读手册](docs/share/README.md) · [PDF 手册](docs/share/复刻手册.pdf) · [下载说明包、离线网页和复刻源码 ZIP](https://github.com/152056239/moto-gps-waveshare/releases/tag/v2026.11.28)

![网关、iPhone 和 ESP32 的系统架构](docs/share/assets/architecture.svg)

## 开始操作

可以从 Releases 下载完整复刻源码包，也可以通过 Git 克隆并初始化 LVGL 子模块。

```bash
git clone --recurse-submodules https://github.com/152056239/moto-gps-waveshare.git
```

1. [准备微雪板、iPhone、开发工具和高德 Key](docs/share/02_准备材料.md)。
2. [部署 NAS 地图服务并检查公网访问](docs/share/03_NAS与外网.md)。
3. [备份、编译并烧录 ESP32 固件](docs/share/04_固件与烧录.md)。
4. [配置网关、签名并安装 iPhone App](docs/share/05_iPhone安装.md)。
5. [配对圆屏并检查搜索、路线、亮度和播报](docs/share/06_验收与排错.md)。

项目包含固件、iPhone、网关源码及 LVGL。请按手册准备 SDK、npm 依赖、网关地址和签名。

基于 Maler X 的 MOTO GPS · Waveshare Edition，起点为上游提交 `2ddc164`。[上游项目](https://github.com/mx3353672833-debug/moto-gps-waveshare)

项目原创部分沿用 PolyForm Noncommercial 1.0.0。上游署名和第三方许可随源码保留。[许可证](LICENSE.md) · [署名](NOTICE) · [第三方声明](THIRD_PARTY_NOTICES.md)
