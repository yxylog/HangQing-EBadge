## 小七看盘助手 · 谷仓电子徽章版 v0.1.0 预览

⚠️ **Pre-release 预览版**：代码已通过 ESP-IDF v5.5 编译、官方 `pack_app.py` 应用包校验（约 2.06 MiB，低于 2.9 MiB 多应用上限）与保留引脚检查，**尚未在实体徽章上真机验收**。请先用测试设备或按下面指引验证，不建议直接当稳定版长期使用。

### 本 Release 附件
1. **`XiaoQi-SDGOODS-v0.1.0-USB烧录与字库包.zip`（普通用户推荐下载这个）**
   - 含纯应用 `app.bin`、官方预编译引导层与分区表、外置全中文字库 `stock_cjk_20.bin`、官方串口截图工具，以及 Windows / macOS / Linux 一键烧录截图和一键传字库脚本。
2. **`XiaoQi-SDGOODS-v0.1.0-完整源码包.zip`**
   - 对应本版本的完整派生源码与 `PORTING.md` 架构说明（GitHub 自动生成的 Source code zip 也可以，二选一）。
3. **`stock_cjk_20.bin`**
   - 外置 20px 2bpp 中文字库单文件（约 2.71 MiB，覆盖 `U+3400–U+9FFF` 27,584 汉字及常用标点/箭头）；USB 包内 `font/` 已自带，单独放出是为了方便想直接拉文件或后续托管在线下载的用户。
4. **`SHA256SUMS-Release.txt`**：以上附件的 SHA‑256 校验值。

### 怎么安装
- **本地 USB 快速测试**：解压 USB 包 → 运行 `一键烧录并截图`。开机直进看盘（SINGLE 模式），谷仓顶部下滑控制中心保留；`factory` 内官方桌面被临时替换，恢复官方桌面请用官方恢复包。**不擦 NVS 和 appdata。**
- **保留官方 Launcher 的多应用模式**：上传纯应用 `XIAOQISTOCK_app.bin` 到谷仓平台并走多应用通道装进插槽（不要直接本地刷进 `factory`）。
- **装外置字库（一次即可）**：运行 USB 包里的 `上传中文字库`，或在浏览器打开 `http://<设备IP>/` 底部的字库卡片上传。字库永久存在 `appdata`，以后更新固件不丢。

### 首版边界
- 自选与详情页为 360 圆屏专门布局；其余二级页暂用通用缩放待截图精调。
- 首版不含语音（`voice_stub.c`）和固件内 OTA（`update_stub.c`）；升级走 USB 或平台。
- 操作细节、源码编译说明与许可见 README.md / THIRD_PARTY_NOTICES.md。
