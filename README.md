# my_script_cpp — 模拟器脚本 C++ 独立版

把 `my_script` 自动化流程（原 Python 版，本仓库未包含）改写为**纯 C++ 控制台程序**：

- 只保留真正执行的 12 步流程：启动伪装定位 → OCR 找"位置/停止" → 启动运动校园 → OCR 找"课外锻炼" → 连点开始 → 等待配速 2.0/2.1 → 开始锻炼 → 停止两个应用。
- OCR 用 **ONNX Runtime + PP-OCRv4 轻量模型**（det 4.5MB + rec 10.4MB ≈ 15MB，替代原 easyocr ~100MB），无 Python 依赖。
- 首次启动**自动查找雷电模拟器安装位置**（注册表 → 常见路径 → 目录扫描 → 手动输入），找到后写入 `settings.ini`，换电脑也能用。
- 脚本跑完后**自动退出模拟器**（可在 settings.ini / 参数中关闭）。

原 Python 仓库未做任何改动，仅作为流程参考。

## 目录结构

```
my_script_cpp/
├── build.bat            # 一键构建
├── Makefile             # 构建脚本（Dev-Cpp MinGW64 g++）
├── src/                 # C++ 源码（C++11）
├── third_party/
│   ├── onnxruntime/     # ONNX Runtime DLL + C API 头（脚本生成）
│   └── stb/             # stb_image / stb_image_resize2（脚本生成）
├── models/              # PP-OCRv4 det/rec ONNX 模型（脚本生成）
├── docs/rapidocr-ref/   # rapidocr 源码参考（算法参数依据）
├── scripts/fetch_assets.py  # 资产下载脚本
├── installer/           # Inno Setup 6 安装脚本（生成的 exe 不入库）
├── toolchain.local.bat.example
└── build/               # 构建产物 = 可直接运行的目录（不入库）
    ├── my_script.exe
    ├── onnxruntime.dll / onnxruntime_providers_shared.dll
    ├── models/          # det/rec 模型
    └── settings.ini     # 首次运行自动生成
```

## 构建

依赖：MinGW64 的 `g++`、`mingw32-make`、`dlltool`，需支持 C++11（用 g++ 4.9.2 验证过）。这些程序要在 PATH 里。

本机编译器路径不要写进仓库。把 `toolchain.local.bat.example` 复制为 `toolchain.local.bat`，填入你的 `MinGW64\bin`。`build.bat` 会先调用它。也可以不建这个文件，直接把该目录加入系统 PATH。要换编译器时不必改 Makefile，用 `mingw32-make CXX=完整路径\g++.exe` 即可。

```bat
:: 首次：下载第三方资产（onnxruntime DLL/头、OCR 模型、stb 头）
python scripts\fetch_assets.py

:: 构建
build.bat

:: 构建安装包（需 Inno Setup 6，ISCC.exe 自动探测，也可用 ISCC_PATH 指定）
build.bat installer
```

产物在 `build\my_script.exe`，整个 `build\` 目录拷贝到任何电脑即可运行（需 Windows 64 位）。

## 安装包

`build.bat installer` 用 Inno Setup 6 生成 `installer\模拟器脚本_Setup_v1.0.exe`：

- 双击安装到 `%LOCALAPPDATA%\模拟器脚本`（按用户安装，不需要管理员权限），可选创建桌面快捷方式"模拟器脚本"；
- 卸载：开始菜单 → 模拟器脚本 → 卸载，或设置 → 应用 → 模拟器脚本 → 卸载；卸载时自动清理日志/截图/配置；
- 更新版本：重新构建 + 重新打包，覆盖安装即可；
- 打包工具：设置环境变量 `ISCC_PATH`，或安装 Inno Setup 6。若本机放了便携版 `tools\inno\app\ISCC.exe` 也会用；该目录不纳入版本库；
- 安装包未签名，首次在新电脑上运行若弹 SmartScreen，点"更多信息 → 仍要运行"。

## 使用

```bat
cd build
my_script.exe                 :: 立即执行一次流程（跑完自动退出模拟器）
my_script.exe --auto          :: 自启动模式：每天只自动执行一次
my_script.exe --dry-run       :: 只连设备并加载 OCR 模型（自检）
my_script.exe --ocr           :: 识别当前屏幕并列出全部文本（调 ROI/阈值用）
my_script.exe --cap           :: 截图保存到 screenshots\
my_script.exe --install-autostart / --uninstall-autostart :: 开关开机自启动（写 settings.ini）
my_script.exe --help          :: 全部参数
```

完整参数：

| 参数 | 说明 |
|------|------|
| `--index N` | 模拟器实例序号，**0 起**（默认 1；0=第一个实例） |
| `--ld 路径` | 雷电安装目录（默认自动查找并保存到 settings.ini） |
| `--adb 路径` | adb.exe 路径（默认 `<雷电目录>\adb.exe`） |
| `--serial 串口` | ADB 串口（默认自动获取） |
| `--no-launch` | 不自动启动模拟器 |
| `--keep` | 跑完后不退出模拟器 |
| `--auto` | 自启动模式：当天已自动运行过则直接跳过 |
| `--install-autostart` / `--uninstall-autostart` | 打开/关闭开机自启动（改 settings.ini 并同步注册表） |
| `--dry-run` | 只连设备并加载 OCR 模型 |
| `--cap [文件]` | 截图保存 |
| `--ocr` | 识别当前屏幕并列出全部文本 |
| `--ocr-file 图片` | 离线识别 PNG 图片（不连设备，调试 OCR 用） |
| `--keys 文件` | 指定识别字典（默认用模型内嵌字典） |

## settings.ini（exe 同目录，首次运行自动生成）

```ini
[emulator]
path = D:\leidian\LDPlayer9   ; 首次启动自动检测写入，可手改
index = 1                     ; 实例序号，0 起（0=第一个实例，1=第二个实例）

[run]
quit_after = true             ; 跑完退出模拟器
autostart = false             ; true = 开机自启动（每天只自动执行一次）
max_retries = 3               ; "停止"20 秒未出现时，重启模拟器并从头重跑的最大次数（1~10）

[state]
last_auto_run =               ; 程序维护：最近一次自动运行的日期 YYYYMMDD

[ocr]
det_model = models\ch_PP-OCRv4_det_infer.onnx
rec_model = models\ch_PP-OCRv4_rec_infer.onnx
```

- **开机自启动**：把 `autostart` 改成 `true` 后运行一次程序即可注册（写入 HKCU 的 Run 键，指向 `my_script.exe --auto`）；改回 `false` 再运行一次即注销。也可用 `--install-autostart` / `--uninstall-autostart`。
- **每天只自动运行一次**：`--auto` 模式会比对 `[state] last_auto_run`，当天已跑过就直接退出；手动运行不受限制。
- 需要定时运行的话，也可在 Windows"任务计划程序"中手动添加任务（本程序不自行注册任务）。
- **运行中"停止"20 秒未出现**：程序会自动重启模拟器，并从第 1 步重新执行整个 12 步流程，最多重试 `max_retries` 次（settings.ini 可调，范围 1~10，默认 3）。

## 模拟器位置查找（换电脑场景）

优先级：`--ld` 参数 → `settings.ini` 已保存路径 → 注册表
`HKCU\Software\leidian\<版本>\InstallDir` → 注册表卸载信息（`...\Uninstall\leidian9` 等）→
常见路径（`D:\leidian\LDPlayer9` 等）→ `Program Files`/盘符根目录扫描 →
**交互询问**（输入含 ldconsole.exe 的目录，回车退出）。

找到后自动写回 `settings.ini`，下次直接使用；路径失效（重装/移动）会自动重新查找。

## 更换更小的 OCR 模型

`settings.ini` 的 `[ocr]` 支持任意 det/rec ONNX 组合（det 需 DB 输出概率图、rec 需 CRNN+CTC 且内嵌 character 元数据或配合 `--keys` 字典文件）。想更小可以换 PP-OCRv2 系（det ~2.6MB + rec ~5.1MB，共 ~8MB），识别精度略降，对本脚本的短词目标足够。

## 常见问题

- **启动报"OCR 模型缺失"**：先运行 `python scripts\fetch_assets.py rapidocr`（或手动把两个 .onnx 放进 exe 旁的 `models\`）。
- **模拟器开机进度条一直为 0（进不了桌面）**：这是偶发的虚拟机启动挂起。程序会等 ADB 最多 180 秒，超时后自动退出并重启模拟器再试一轮；若两轮都失败，先手动打开模拟器、等桌面完全就绪，再运行程序（可加 `--no-launch` 复用已开好的模拟器）。
- **找不到模拟器**：用 `--ld` 指定，或按提示手动输入目录；确认目录里有 `ldconsole.exe` 和 `adb.exe`。
- **ADB 连接失败**：确认模拟器已启动；多实例时用 `--index` 指定（实例 1 对应串口 emulator-5556）。
- **识别不到目标文字**：先 `--ocr` 看当前屏幕识别结果；文字区域/分辨率不同时调整 `src/main.cpp` 中流程的坐标与 ROI（常量集中在流程步骤处）。
- **控制台中文乱码**：程序已自动设置 UTF-8 输出；旧版终端请用 Windows Terminal 或 chcp 65001。
- **两个实例同时运行**：程序用命名互斥量保证同一时刻只有一个实例执行，后启动者直接退出。

## 实现说明

- 构建工具链：g++ 4.9.2（C++11），静态链接 libgcc/libstdc++；运行时仅依赖同目录 onnxruntime.dll。
- ONNX Runtime 通过 C API（`OrtGetApiBase`）调用；导入库由单符号 .def + dlltool 生成；头文件对老编译器做了一处最小补丁（`NO_EXCEPTION`，见 `third_party/onnxruntime/include/onnxruntime_c_api.h` 顶部注释）。
- OCR 前/后处理参数与 rapidocr_onnxruntime 1.4.4 一致（参考 `docs/rapidocr-ref/`）：det 736 短边缩放 + (x/255-0.5)/0.5 归一化 + 0.3 二值化 + box score 0.5（连通域概率均值，即 PaddleOCR slow 模式）；rec 高 48 宽≤320 + 同归一化 + 右补归一化 -1 + CTC 贪心解码；字典 = 模型内嵌 character + 末尾空格 token。与参考实现的差异（均为简化）：角度分类模型省略（截图文字水平）、unclip 用外扩近似、最小高度阈值 12px（参考 30px 会漏掉屏幕小字）。
- 流程转录自 `pipelines/my_script.py`：12 步、ROI、等待节奏、0.05s 点击延时均保持一致；Ctrl+C 可随时中断（收尾仍会退出模拟器，除非 `--keep`）。
- 日志：控制台 + `logs\autold_YYYYMMDD.log`；程序启动时会先清空 `logs` 目录里的旧日志，只保留最近一次运行的日志。

## 第三方组件许可

- ONNX Runtime（MIT，microsoft/onnxruntime）· stb（MIT/公共领域，nothings/stb）
- PP-OCRv4 模型（Apache-2.0，PaddleOCR/RapidOCR）· 本工程 MIT（见 `LICENSE`）

## 版本库里不放什么

`.gitignore` 排除了这些内容，克隆后用 `python scripts\fetch_assets.py` 再 `build.bat` 得到：

- `build\` 整个目录、`src\*.o`
- `models\` 与 `docs\rapidocr-ref\models\` 里的 `.onnx`
- ONNX Runtime 的 DLL，以及构建时生成的 `libonnxruntime.a`
- `logs\`、`screenshots\`、`settings.ini`（里面是本机模拟器路径）
- `installer\` 下的安装包 exe、`tools\inno\`
- `toolchain.local.bat`

`third_party\onnxruntime\include` 里的头文件保留在库中：对 GCC 4.9 有一处 `NO_EXCEPTION` 补丁，`scripts\fetch_assets.py` 在头文件已存在时会直接保留，缺失重新下载时也会自动补上该补丁。

## 本次协助

2026-12-06 公开仓库前整理（先由 Grok 协助完成基础仓库整理与构建去硬编码，随后接续补齐下载与打包脚本）。自动化流程和 OCR 逻辑没有改。

- 增加 `.gitignore` 和 `LICENSE`。
- 编译器路径从 `Makefile`、`build.bat` 挪到不提交的 `toolchain.local.bat`，并将 `build.bat` 统一为 ASCII + CRLF。
- `libonnxruntime.a` 改为构建时由 `onnxruntime.def` 经 dlltool 生成。
- 修复 `scripts/fetch_assets.py`：下载/解包前自动创建缺失目录（适配全新克隆），并保留已打 GCC 4.9 补丁的头文件（缺失重下时自动补丁并拉取 `onnxruntime_ep_c_api.h`）。
- 修复 `installer/build_installer.bat`：统一为 ASCII + CRLF，并修正注册表 `InstallLocation` 到 `ISCC.exe` 的路径拼接。
- README 去掉本机目录，并把配速说明改成与代码一致的 2.0/2.1。
