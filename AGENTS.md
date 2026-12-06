# 仓库贡献指南

## 项目结构与模块划分

本项目是面向 Windows x64 的 C++11 控制台程序，通过 ADB 和 PP-OCRv4 文字识别实现雷电模拟器自动化。

- `src/`：`main.cpp` 编排执行流程；`adb`、`ldplayer` 控制模拟器；`ocr`、`dbnet`、`crnn`、`image` 实现文字识别；`util`、`log` 提供公共工具和日志功能。
- `models/`、`third_party/`：下载的 ONNX 模型、ONNX Runtime 和 stb 依赖。
- `scripts/fetch_assets.py`：依赖下载脚本；`docs/rapidocr-ref/`：Python 算法参考实现，不属于测试代码。
- `installer/`、`tools/inno/`：安装包脚本及随项目提供的 Inno Setup 编译器。
- `build/`：可执行文件、DLL 和复制的模型。项目目前没有自动化测试目录。

## 构建、测试与开发命令

在仓库根目录使用 PowerShell 执行。工具链为 MinGW64 GCC，需支持 C++11（本机用 Dev-Cpp 的 g++ 4.9.2 验证）。编译器不写进仓库：复制 `toolchain.local.bat.example` 为 `toolchain.local.bat` 并填入 `MinGW64\bin`，或把该目录加入 PATH。需要指定编译器时用 `mingw32-make CXX=路径\g++.exe`。

- `python scripts\fetch_assets.py`：下载依赖和模型；仅准备依赖时需要 Python。
- `.\build.bat`：编译并将 `build\my_script.exe` 与运行资源放入构建目录。
- `.\build.bat clean`：删除目标文件、可执行文件及复制的 DLL。Makefile 未跟踪头文件依赖，修改头文件后应先清理再构建。
- `.\build.bat installer`：构建程序并使用 Inno Setup 6 打包；可通过 `ISCC_PATH` 指定安装包编译器。
- `.\build\my_script.exe --help`：查看命令行参数。不带参数运行会执行自动化流程。

## 代码风格与命名约定

保持 GCC 4.9.2/C++11 兼容。使用四空格缩进，左花括号与语句同行，头文件使用 `#pragma once`。文件名、函数和变量使用 `snake_case`，类型使用 `PascalCase`，私有字段使用 `_member`，常量使用 `kName`。

保留 UTF-8 文本；Windows 路径使用 `std::wstring`，编码转换使用 `util` 中的辅助函数。项目未配置格式化或静态检查工具，应遵循相邻代码风格并处理 `-Wall` 编译警告。新增源文件时，将其加入 `Makefile` 的 `SRCS`。

## 测试指南

项目尚未配置自动化测试框架、测试命名规则或覆盖率门槛。修改后先构建，再按改动范围执行手动检查：

- `.\build\my_script.exe --ocr-file C:\fixtures\screen.png`：对已知 PNG 图片执行离线识别，对比文字和检测框；请替换为实际图片路径。
- `.\build\my_script.exe --dry-run --index 1`：检查模拟器连接及模型加载。
- `.\build\my_script.exe --ocr --index 1`：检查当前屏幕的识别结果。

记录执行命令、模拟器配置和实际结果。不要提交生成的日志、截图、配置、二进制文件及下载的依赖资源。

## 提交与合并请求规范

当前目录没有可用的 Git 历史，无法核实既有提交约定。建议使用简短、明确的动作式标题，例如 `修复 OCR 区域匹配`，每次提交聚焦一项改动。

合并请求应说明行为变化、关联相关问题，并提供验证结果；涉及 OCR 的修改应附有代表性的截图。命令行参数或配置发生变化时，同步更新 `README.md`。
