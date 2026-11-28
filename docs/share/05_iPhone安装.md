# iPhone 安装与配置

## 1. 安装链路

服务端公网验收通过 → 配置个人地址和签名 → 生成工程 → Xcode 安装 → App 测试连接 → 配对圆屏。

使用项目的 `platforms/ios/` 目录，通过自己的 Apple 账号在 Xcode 签名和安装。

## 2. 配置地址和签名

在 Mac 项目根目录执行，替换为自己的值：

```bash
python3 scripts/replica/configure_ios_gateway.py \
  --url 'http://你的公网IPv4:9592/' \
  --bundle-id 'com.yourname.motogps' \
  --team '你的AppleTeamID'
```

已有 HTTPS 域名时，把 `--url` 改为完整的 HTTPS 根地址。

脚本会先备份需要修改的配置，再同步更新：

- `App/Info.plist` 的默认网关和 ATS 配置。
- `project.yml` 的网关、ATS、Bundle ID、Team。
- HTTP 模式下的允许主机与端口常量。

HTTP 模式要求明确 IPv4 和端口，系统例外按 IP 配置，业务请求按主机和端口校验。项目最低 iOS 17；该系统版本开始支持 ATS IP 例外，见 [Apple 的 NSExceptionDomains 说明](https://developer.apple.com/documentation/bundleresources/information-property-list/nsapptransportsecurity/nsexceptiondomains)。HTTP 请求中的地点和定位信息以明文传输。

## 3. 生成 Xcode 工程

安装 Xcode 并完成首次启动。没有 XcodeGen 时，使用自己的 Homebrew 安装：

```bash
brew install xcodegen
cd platforms/ios
xcodegen generate
open MotoGPS.xcodeproj
```

Xcode 登录自己的 Apple 账号。在 `MotoGPS` Target 的 **Signing & Capabilities** 中检查 Team 与 Bundle Identifier。免费账号签名的有效期、能力限制和重新安装要求，以 Xcode 当前提示和账号规则为准。

## 4. 安装到手机

1. 数据线连接 iPhone，解锁并信任电脑。
2. Xcode 顶部 Scheme 选择 `MotoGPS`，运行目标选择自己的 iPhone。
3. 按 `⌘R` 构建并安装。
4. 根据手机提示完成开发者模式或开发者信任，再运行 App。
5. 允许蓝牙与定位，开启精确位置。锁屏导航按 App 提示设置对应定位权限。

签名失败时查看 Xcode 的完整错误，核对 Team、设备、Bundle ID 和账号能力。

## 5. 保存网关

打开 App 的 **网关设置**，填写完整根地址，例如：

```text
http://自己的公网IP:9592/
```

点击 **测试连接**，确认“已启用实时导航配置”，再保存。App 会自动拼接接口路径。用户保存值优先于工程默认值，覆盖安装后仍需确认旧地址。

更换 HTTP 主机或端口时，先重新运行配置脚本并编译安装；已有 HTTPS 地址之间可通过 App 设置切换。

## 6. 配对和导航

1. 圆屏上电，App 进入设备连接入口，选择 `MOTO GPS` 并接受系统配对提示。
2. 搜索终点，选中候选地点。
3. 等待当前位置和候选路线，选择路线，开始导航。
4. 检查圆屏的路线、转向距离、中文路名和语音。
5. 按[验收表](06_验收与排错.md)分别记录移动数据、Wi-Fi、锁屏和断连恢复。

通过 BLE 连接设备；导航时 iPhone 保留完整路线，圆屏显示附近窗口。
