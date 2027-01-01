# 小七看盘助手 · 电子徽章圆屏版（XIAOQISTOCK）

> **当前状态：v0.1.0 预览版 —— 已通过 ESP-IDF v5.5 编译、官方 `pack_app.py` 打包校验、字库与保留引脚静态检查；尚未在实体徽章上完成真机验收。**  
> 请先在测试机上验证，不要直接当作正式稳定版长时间挂机使用。

把 [小七看盘助手 XiaoQi-Stock-Assistant](https://github.com/rhino918/XiaoQi-Stock-Assistant)（1.75C `v1.1.4-fx` 黄金外汇版）的行情内核，移植到 **ESP32-S3 + 360×360 ST77916 圆屏触摸屏**的 SDGOODS 电子徽章硬件平台上。工程严格基于上游公开脚手架派生，保留平台驱动、应用外壳、多应用运行时模式判定与官方控制中心。

## 硬件兼容性（只针对这一种硬件）

- SoC / 存储：ESP32-S3（8MB Octal PSRAM，32MB QSPI Flash），仅支持 2.4GHz Wi‑Fi。
- 屏幕：360×360 圆形 **ST77916**（QSPI，RGB565），由平台 BSP 驱动（不是 1.75C 的 CO5300 AMOLED）。
- 触摸：CST816（I²C，平台驱动；不是 1.75C 的 CST9217）。
- 按键/电源：GPIO6 电源键、GPIO7 电池供电自锁、ADC 测电池电压（**没有 AXP2101**）。
- **不要**把本固件刷进微雪 1.75C 或 2.06 设备，引脚、屏幕和电源架构完全不同，可能导致无法启动。

## 功能概览

沿用并适配 1.75C `v1.1.4-fx` 行情核心：
- A 股、美股、现货黄金（XAUUSD）与外汇（EURUSD / USDJPY / GBPUSD / USDCNH 等）报价、自选、置顶、代码搜索与添加、三股 K 线总览、新闻列表与详情。
- 现货黄金分钟线用东方财富真实 OHLC，日线/外汇报价与 K 线通道沿用原版；分钟线同屏 28 根；保留零实体细横线与非零小实体最小像素高度算法。
- 界面隐去数据源字样，品种名使用“现货黄金”“美元兑离岸人民币”等简称，外汇按品种区分价格小数位。
- **360×360 圆屏适配**：自选页与行情详情页为手调 360 原生布局（8 字长品种名“美元兑离岸人民币”一行完整显示；标题放不下代码时优先保完整中文名）；其余二级页面暂用通用缩放与圆弦宽度保护，待真机截图精修。
- **熄屏省电**：电源键短按在自选主页熄屏（平台 suspend，停止渲染与触摸轮询，触摸不唤醒），报价降为约 60 秒一次、暂停 K 线请求；再按电源键立即唤醒并补拉报价。子页面短按先回自选页；长按电源键仍走平台硬关机。顶部下滑控制中心保留。

首版暂未实现：
- **语音交互**：目标板没有原板载 ES8311/ES7210/PMIC 音频链路，首版以占位实现跳过（`voice_stub.c`）。
- **固件内自研 OTA**：多应用模式下升级归平台/启动器管，单应用模式请用 USB 重刷或平台通道升级（`update_stub.c` 不碰选槽记录）。

## 安装方式（二选一）

### 方式 A：下载 Release 里的 USB 烧录工具包（本地测试最快）
到 [Releases 页面](https://github.com/yxylog/HangQing-EBadge/releases/tag/v0.1.0-preview.1) 下载 Pre-release 附件 **`XiaoQi-EBadge-v0.1.0-USB-Flasher-Font-Pack.zip`**（中文标签：USB烧录与外置字库一键工具包）并完整解压：
- Windows 双击 `①一键烧录并截图.bat`；macOS/Linux 运行 `python3 一键烧录并截图.py`。
- 它会烧入官方预编译 `bootloader.bin`（`0x0`）、官方分区表（`0x8000`）和本应用（`0x10000`），并清除对应单应用分区表的 `otadata`（`0xFF1000`）让设备从 `factory` 直启。
- **绝不执行全片擦除**：NVS（Wi‑Fi/设置）和 `appdata`（外置字库）分区都保留。
- 本地直刷会让设备处于 **SINGLE 模式**（开机直接进看盘，官方顶部下滑控制中心仍在，`factory` 里的官方多应用桌面被临时替换）。**要恢复官方桌面请使用官方平台提供的恢复包。**
- 烧完脚本会自动收集一段启动串口日志并提示你逐页回车截图。

### 方式 B：上架/安装到平台多应用插槽（保留官方 Launcher）
使用 **`XIAOQISTOCK_app.bin`**（在 USB 包内 `firmware/` 下；纯应用镜像、无烧录地址，已通过 `pack_app.py` 校验，约 2.06 MiB < 2.9 MiB 多应用限制）：
1. 在谷仓开放平台开发者入口上传这一个 `app.bin`（开发者不要上传带 bootloader/分区表的多段合并包，会被拒），名称可填“小七看盘助手”。
2. 通过官方多应用安装通道装进 `ota_N` 插槽；官方 Launcher 继续留在 `factory`，控制中心第 5 键为 **Exit** 返回桌面。
3. 源码只此一套，运行时由平台 `sdgoods_device_mode()` 判定 SINGLE/MULTI，无需两套编译。

## 安装完整中文字库（只需一次）

固件内置了固定界面文字的子集字体作为兜底；为了显示生僻股票名与新闻中的任意汉字，建议首次开机后上传一次外置全字库：

1. 让电脑与设备同网：
   - **设备热点模式**：首次未配网时屏幕会出现热点信息，电脑连接 `XiaoQi-xxxx` 热点（密码即屏幕 8 位管理码；若系统提示无互联网请选择保持连接）。热点模式设备 IP 为 `192.168.4.1`。
   - **同一 Wi‑Fi 模式**：设备已连上家里 Wi‑Fi，使用屏幕/配网页显示的局域网 IP。
2. 解压 USB 工具包后双击 `②一键上传中文字库.bat`（或运行 `python3 上传中文字库.py`），按提示输入 IP 和屏幕 8 位管理码。
3. 脚本先做轻量管理码预检（密码错了零大文件流量直接报错），再上传 `stock_cjk_20.bin`（约 2.71 MiB，20px / 2bpp，覆盖 `U+3400–U+9FFF` 27,584 汉字与常用标点符号）。上传后在设备端做格式自检与抽样汉字校验，成功后热切换重绘。
4. 也可以用浏览器打开 `http://<设备IP>/`，用页面底部的“完整中文字库”上传卡片直接选文件上传。

字库存放在 `/appdata/XIAOQISTOCK/stock_cjk_20.bin`，因为 SINGLE 与 MULTI 模式下工程名都为 `XIAOQISTOCK`，两种模式共享这份字库，重新烧固件或更新版本都不会丢。

## 从源码构建

### 环境
- ESP-IDF 标签 **`v5.5`**（`idf.py --version` 显示 `ESP-IDF v5.5` 属正常；脚本 `check_env.py` 的版本正则只认三段号，会误报）。
- LVGL 8.3.11（首次构建组件管理器自动拉取，或用上游文档的 Gitee 离线包；版本须与 `dependencies.lock` 哈希匹配）。
- 重新生成内置中文子集需要 Node.js 和 `lv_font_conv`（不改固定中文文案则仓库自带的生成结果可直接编译）。

```bash
export IDF_PATH=$HOME/esp/esp-idf
export IDF_GITHUB_ASSETS=dl.espressif.cn/github_assets   # 国内加速可选
eval "$("$IDF_PATH/tools/idf_tools.py" export --format=key-value)"
export IDF_PATH=$HOME/esp/esp-idf

idf.py -B build build
python3 tools/pack_app.py -b build -o dist --json
python3 tools/check_reserved_pins.py
```

改了固定中文文案后运行：
```bash
python3 tools/fetch_fonts.py   # 首次下载 OFL 源字体
python3 tools/gen_fonts.py --bin /path/to/lv_font_conv
python3 tools/gen_fonts.py --bin /path/to/node_modules/.bin/lv_font_conv --check
```

重新生成外置字库（输出为确定性的 LVGL 二进制）：
```bash
python3 scripts/gen_stock_font.py --bin /path/to/node_modules/.bin/lv_font_conv
# 期望 sha256: 49c8a7259587efb7b68d873566567cdf7860778cc37114a6e82c925c43f427ae
```

### 内置字库与小七源码关系
- 工程基于 `SDGOODS-ESP32S3`（核对基线 commit `5ae3aea0c479c56011a4373a77ef03fa6d46811d`，`version.txt 1.0.49`）用 `new_app_project.py --no-trim` 派生，工程名 `XIAOQISTOCK`。
- 平台层 `components/sdgoods_board`、`components/sdgoods_launcher`、`platform/` 保持上游原样；移植代码集中在 `main/stock/` 与 `main/apps/ui_xiaoqistock.c`。
- 内部开发交接记录见 `PORTING.md`。

## 仓库与 Release 的边界
- git 仓库只存源码、文档、许可文本和脚本，**不存** `sdkconfig`、私钥（`.pem`）、`build/`、`managed_components/`、字体 TTF 或 zip 大文件。
- 外置字库二进制 `stock_cjk_20.bin`、USB 烧录包 zip 和源码快照 zip 作为 **GitHub Release 附件**分发。
- 本仓库与深圳希德创新网络有限公司无官方隶属关系；SDGOODS / 谷仓相关商标归原权利人所有。

## 许可
代码主体按 Apache-2.0 发布（上游 `NOTICE`、`LICENSING.md` 及文件头声明均保留）；字体与部分第三方组件按各自许可执行，详见 `THIRD_PARTY_NOTICES.md`、`licenses/`、`FONT-LICENSE.txt` 与 `components/sdgoods_board/fonts/OFL.txt`。
