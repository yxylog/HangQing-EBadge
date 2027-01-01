# 第三方声明（XiaoQi-Stock-Assistant-EBadge 移植版）

本文件针对**谷仓 360×360 电子徽章移植版**的真实组成编写。原 1.75C 版本里用到的 CO5300 屏幕驱动、CST9217 触摸驱动、AXP2101 电源管理、ES8311/ES7210 音频编解码和 ESP-SR 组件**没有编译进本移植版固件**，因此不列为本版固件运行依赖（微雪板级代码目录不在本工程内）。

## 1. 小七看盘助手（XiaoQi-Stock-Assistant）
- 上游地址：https://github.com/rhino918/XiaoQi-Stock-Assistant
- 许可：Apache License 2.0（见根目录 `LICENSE`）。
- 本移植复用并修改了其 A 股/美股/黄金/外汇行情抓取与解析、K 线数据与蜡烛算法、自选股与 NVS 设置结构、网页配网逻辑、用量统计及部分界面结构（位于 `main/stock/`）。

## 2. SDGOODS-ESP32S3 基础工程（平台 BSP / 启动器 SDK / 脚手架）
- 上游地址：https://github.com/SDGOODS/SDGOODS-ESP32S3
- 许可：Apache License 2.0（平台层与应用层；`main/patches/` 下 LVGL 补丁为 MIT，`components/sdgoods_board/fonts/` 字体衍生文件遵循 SIL OFL 1.1）。代码声明与版权头保留在各源文件中。
- 相关文件：根目录 `NOTICE`、`LICENSING.md`、`TRADEMARK.md` 均原样保留。
- **商标说明**：SDGOODS、谷仓、谷仓次元屏等名称与标识不属于代码许可授权范围。本仓库及固件是第三方移植作品，与深圳希德创新网络有限公司无官方隶属或背书关系；本仓库名使用通用电子徽章名称 `EBadge`，应用名使用“小七看盘助手”。

## 3. Espressif ESP-IDF 与组件管理器依赖
- ESP-IDF 及其包含的第三方组件按各自许可证发布（主要为 Apache-2.0，部分组件 MIT/BSD 等），详见 ESP-IDF 源码与各组件目录。
- 固件锁定的直接组件见 `dependencies.lock`：
  - `lvgl/lvgl`（本工程使用 LVGL 8.3.11，MIT 许可）：许可文本见 `licenses/LVGL-LICENCE.txt` 及下载组件内 `LICENCE.txt`。
  - cJSON（MIT 许可）：许可文本见 `licenses/CJSON-LICENSE.txt`。
  - LVGL 的 GIF 解码器相关补丁文件位于 `main/patches/`（MIT 许可，保持上游 MIT 声明，不另加限制）。

## 4. 字体与字模许可（SIL Open Font License 1.1）
- 内置 `cn_font_14` / `cn_font_16` / `si_yuan_black_icon_*` 由 Noto Sans SC（思源黑体同源）通过官方子集工具生成，OFL 文本位于 `components/sdgoods_board/fonts/OFL.txt`。
- 外置动态中文字库 `stock_cjk_20.bin`（作为 Release 附件或放入设备 `appdata` 分区，不直接提交进 git 源码树）由 `tools/fetch_fonts.py` 获取的 Noto Sans SC（SIL OFL 1.1）经 `lv_font_conv` 以 20px / 2bpp 生成，字体版权与许可文本同时见 `FONT-LICENSE.txt` 与 USB 工具包内 `font/OFL.txt`。
- 生成的衍生字体文件不把 `Noto` / `Source` 作为产品主字体名称使用；原字体文件不在仓库再分发（构建时用脚本自行下载）。
