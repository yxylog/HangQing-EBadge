# 电脑端辅助脚本源码

普通用户请直接下载 GitHub Release 里的 **`XiaoQi-SDGOODS-v0.1.0-USB烧录与字库包.zip`**：解压后里面已经带好了 `firmware/`、`font/`、`tools/` 和一键启动脚本，双击即可。

本目录只是把这些电脑端脚本放进源码仓库便于审查与二次开发：
- `一键烧录并截图.py`：脚本按 `脚本所在目录/firmware/...`、`脚本所在目录/font/...` 找资源；若直接在源码目录运行，请自行放入 `firmware/XIAOQISTOCK_app.bin`、`bootloader.bin`、`partition-table.bin`（前两者来自官方工程 `platform/prebuilt/`）。
- `上传中文字库.py`：默认读取 `脚本所在目录/font/stock_cjk_20.bin`（纯 Python 标准库，也可通过 `--file` 指定路径）。
