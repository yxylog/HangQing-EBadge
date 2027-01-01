# XIAOQISTOCK（小七看盘助手 → 谷仓次元屏）移植说明

## 固定来源与隔离约定
- 谷仓上游：`https://github.com/SDGOODS/SDGOODS-ESP32S3`
  - 核对基线 commit：`5ae3aea0c479c56011a4373a77ef03fa6d46811d`，`version.txt = 1.0.49`。
  - 派生命令：`python3 tools/new_app_project.py --name-zh 小七看盘助手 --name-en XIAOQISTOCK --no-trim`
  - 固定派生工程工程名：`XIAOQISTOCK`（也是 appdata 目录名 / app_id），严禁改成 `SDGOODS_LAUNCHER`。
- 小七行情基线：1.75C `v1.1.4-fx` 源码（只读参考路径 `/mnt/agents/output/xiaoqi_206_port/source_175c/XiaoQi-FX`）。
- 本项目在共享工作区的隔离目录：`/mnt/agents/work/sdgoods-port-sdg9f2/`。
  - **禁止**修改 `/mnt/agents/output/app`、任何 `XiaoQi-175C-*` / `XiaoQi-206-*` 既有目录与固件、禁止调用 `website_version_manager` 或网页发布工具。
  - 其他会话阅读源码时建议复制到各自独立目录后再改；或读取本源码包。

## 编译与打包（已在 Linux 沙盒实测通过）
依赖：ESP-IDF **标签 `v5.5`**（内部版本 `v5.5.0`）、LVGL 8.3.11（可解压官方离线包，或让组件管理器拉取；注意派生工程 `dependencies.lock` 校验 hash）、Node `lv_font_conv`（重新生成中文字体子集时用）。

```bash
export IDF_PATH=/path/to/esp-idf   # 含 .git 的 clone
export IDF_GITHUB_ASSETS=dl.espressif.cn/github_assets
eval "$("$IDF_PATH/tools/idf_tools.py" export --format=key-value)"
export IDF_PATH=/path/to/esp-idf   # eval 后再次确认保留

cd XIAOQISTOCK
# 若新增固定中文字符串，确保 tools/fonts/NotoSansSC-Regular.ttf 存在并跑字体子集：
python3 tools/fetch_fonts.py
python3 tools/gen_fonts.py --bin /path/to/node_modules/.bin/lv_font_conv
python3 tools/gen_fonts.py --bin /path/to/node_modules/.bin/lv_font_conv --check

idf.py -B build build
python3 tools/pack_app.py -b build -o dist --json
python3 tools/check_reserved_pins.py
```

注意：公开仓库的 `tools/check_env.py` 正则要求三段式版本号（如 `5.5.0`），而本标签 `idf.py --version` 输出 `ESP-IDF v5.5`，会把版本解析成 `?` 报 FAIL；这是该检查脚本的正则问题，以 `idf.py build` 和 `pack_app.py` 实测结果为准。编译时默认并行数即为 3（沙盒内存约 4GB，足够）。

外置字库再生成（确定性输出，已验证 SHA-256 可复现）：

```bash
python3 scripts/gen_stock_font.py --bin /path/to/node_modules/.bin/lv_font_conv
# 预期输出：bytes=2841176 sha256=49c8a7259587efb7b68d873566567cdf7860778cc37114a6e82c925c43f427ae
```

## 架构与关键设计（后续改代码前必读）
1. **平台层不改**：`components/sdgoods_board`、`components/sdgoods_launcher`、`platform/partitions.csv`、`platform/prebuilt/` 全部保持派生原样；引脚、屏初始化序列、内部 SRAM 双缓冲/LVGL 配置均沿用官方。`main/stock` 业务代码也不要去初始化 SPI/I2C 屏或触摸。
2. **启动装配顺序（`main/main.c`）**：
   - 平台依次完成 NVS、`sdgoods_lvgl_init`、`sdgoods_touch_init`、`sdgoods_wifi_init`（STA 已启动）、`sdgoods_ble_init`、`sdgoods_audio_init`、`sdgoods_devlink_init`（已挂好 SNTP 与时区 `CST-8`）。
   - 提前调用 `sdgoods_app_shell_init()` 与 `app_data_store_init()` 挂载 `appdata`。
   - 调用 `stock_bootstrap()`：`stock_core_init()`（`app_mutex`、PSRAM 分配 news/chart、读取 NVS `stock.settings_v4`、overview）→ `market_start()` → `stock_font_init()`（尝试从 appdata 加载外置字库）→ `board_start()` → `network_start()`（接管已启动 Wi-Fi、开配网与字库 HTTP 服务）。
   - 刻意不调用平台 `sdgoods_wifi_autoconnect()`，避免两套 Wi-Fi 管理任务抢 STA 连接。
3. **行情内核零改动复用**：`main/stock/market.c` 与 `usage.c` 来自 1.75C v1.1.4-fx，只做了：
   - 提供纯 C 整数算法的 `xq_timegm_impl`（替代 `timegm`，避免 `CONFIG_IDF_EXPERIMENTAL_FEATURES` 依赖）；
   - `parse_quote` 的 `marker` 扩到 40B、外汇 `code` 扩到 32B 并使用 `%.16s`（消除 GCC 14 `-Werror=format-truncation`）；
   - 补 Apache-2.0 来源声明头。
4. **Wi-Fi 接管（`network.c`）**：不再重复 `esp_netif_init` / `esp_wifi_init` / `esp_wifi_start` / `esp_netif_sntp_init`；SNTP 用平台 `sdgoods_devlink` 已启动实例。仅补建 AP netif，`esp_wifi_set_storage(WIFI_STORAGE_RAM)` 保护 NVS Wi-Fi 键，必要时沿用平台已有 STA 凭据。保留 `stock` 命名空间隔离与 `nvs_erase_all(stock)`（不会整片擦 NVS）。
5. **电源与熄屏（`board_port.c`、`apps_registry.c`）**：电源短按钩子统一走 `board_power_short_action()`：
   - CC 浮层开启或旧式菜单开启时交还平台处理；
   - 屏幕熄屏态：唤醒并立即触发报价；
   - 非自选主页：回自选页；
   - 自选主页亮屏态：调用 `sdgoods_power_suspend_toggle()` 熄屏挂起（LVGL loop 跳过渲染与触摸轮询，只有电源键能唤醒）。
   `board_display_on()` 直接返回 `!sdgoods_power_is_suspended()`，与平台 suspend 状态保持一致，`market.c` 的熄屏 60 秒报价间隔和暂停 K 线逻辑自然生效。
6. **LVGL 9.5 → 8.3.11 适配（`screen.c`）**：机械替换 `lv_scr_act`、`lv_obj_clear_flag`、`lv_event_get_target`、`transform_zoom`、`lv_txt_get_size`、LVGL 8 `lv_qrcode_create` 四参签名、`lv_draw_ctx_t` + `lv_draw_line(ctx,&dsc,&p1,&p2)`。
   - **自选页与详情页用手写 360 原生布局**（`r_label/r_centered/r_box/r_button`），不再缩放；标题用 `set_name_title` 测宽后优先保完整中文名。
   - 其余二级页面用 `q_rect`/`label` 通用缩放 + 圆弦宽度收束（文本按行中弦宽、矩形按四角弦宽）。**这部分尚未真机截图验证，是下一轮重点。**
   - 自研 OTA 更新页替换为提示页（`update_stub.c` 不碰 otadata），`visible(chart_bottom,false)` 在详情页隐藏以优先保证状态与底部按钮不重叠。
7. **混合中文字库方案**：
   - 固定中文文案：直接链接平台已编译进固件的 `cn_font_16` 等子集符号（不 include `sdgoods_fonts.h` 的宏别名，避免映射到运行时 `sdg_ui_font_*`），由官方 `gen_fonts.py` 扫描字面量生成；中文字体 fallback 链指向它。
   - 动态股票名与新闻：外置 `stock_cjk_20.bin` 存在 `/appdata/<project_name>/stock_cjk_20.bin`，通过 `lv_font_load("A:/appdata/...")`（`lv_fs_stdio` 驱动，`CONFIG_LV_FS_STDIO_PATH=""`）加载到内存，复制 `lv_font_t` 结构体到全局可写变量 `stock_font` 并设 `.fallback = &cn_font_16`。标签都引用 `&stock_font` 全局描述符。
   - 热上传与内存安全：HTTP 上传到 `.tmp` → 旧文件改名 `.prev` 备份 → 改名新文件 → 先在 HTTP 任务 `lv_font_load` 并做关键字自检（失败恢复原 `.prev` 文件，不动当前运行字体）→ 成功后 `sdgoods_lvgl_post` 投递到 LVGL 线程更新全局 `stock_font`、释放上一份旧 `lv_font_t`（标签只指向全局描述符，不指向旧堆对象，所以无 UAF）并调用 `screen_reload_fonts()` 重建当前页 label（刷新 LVGL 的 label 文本宽度/省略缓存）。峰值 PSRAM 仅为新旧两份字库并存（约 5.6MB）而非额外文件缓冲。
   - 内嵌资源只保留 `gbk_table.bin` 和 `setup.html`（符号名与原代码一致）；**没有内嵌** 5MB 字体、时钟字图或 PCM。

## 已知限制 / 下一轮待办
- 未在实体硬件真机验证：屏幕实际显示、触摸手势、热点配网、外置字库 FATFS 加载耗时、HTTP 上传稳定性、熄屏功耗都需要真机数据。
- 二级页面（管理自选、键盘输码、总览三股 K 线、设置、新闻列表）目前走通用缩放布局，需要按截图精调。
- 熄屏下 `market.c` 暂停 K 线请求与约 60s 报价间隔沿用原代码；长时间运行和 Wi-Fi 重连表现待测。
- 多应用模式上架：需要通过平台把 `app.bin` 装进 `ota_N` 槽验证 `sdgoods_device_is_managed_app()` 下返回启动器行为；当前本地 USB 测试走的是 `factory` SINGLE 模式。
- 语音未实现（`voice_stub.c`），自研 OTA 未实现（`update_stub.c`）。`tools/pack_app.py` 产出的 `XIAOQISTOCK_app.bin` 已通过 2.9MiB 上限校验。
- 发布时开发者账号只能上传不带地址的单个 `app.bin`，不要上传含 bootloader/分区表的合并镜像；更新已上架 App 用 `mcp-update` 原地更新并重新提审。

## 给其他会话的最短交接摘要
- 当前版本：`v0.1.0`（`app_meta.json` 与 `version.txt`），`XIAOQISTOCK_app.bin` 约 2.06MiB，`pack_app.py` 返回 `ok: true`。
- 编译主工作副本在生成它的沙盒 `/root/sdg_port/XIAOQISTOCK`（沙盒回收后丢失，**持久副本以本源码包和 `/mnt/agents/work/sdgoods-port-sdg9f2/` 为准**）。
- 真机烧录/截图与传字库脚本在 USB 工具包内（也复制在源码包的 `pc_tools/` 下，但运行 `pc_tools` 前需自行放入 `firmware/` 和 `font/` 二进制，或直接解压 USB 工具包使用）。
