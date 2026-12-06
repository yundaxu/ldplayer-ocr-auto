# Makefile — my_script_cpp（MinGW64 g++，C++11）
# 默认使用 PATH 中的 g++。覆盖示例：
#   mingw32-make CXX=C:/MinGW64/bin/g++.exe
CXX      ?= g++
CXXFLAGS := -std=c++11 -Os -static-libgcc -static-libstdc++ \
            -finput-charset=UTF-8 -fexec-charset=UTF-8 \
            -Wall -Isrc -Ithird_party/stb -Ithird_party/onnxruntime/include
LDFLAGS  := -s -static-libgcc -static-libstdc++ \
            -Lthird_party/onnxruntime/lib -lonnxruntime -ladvapi32

SRCS := src/main.cpp src/util.cpp src/log.cpp src/adb.cpp src/ldplayer.cpp \
        src/ocr.cpp src/dbnet.cpp src/crnn.cpp src/image.cpp
OBJS := $(SRCS:.cpp=.o)

TARGET := build/my_script.exe
ORT_DEF := third_party/onnxruntime/lib/onnxruntime.def
ORT_LIB := third_party/onnxruntime/lib/libonnxruntime.a

all: $(TARGET)

# 导入库只导出 OrtGetApiBase，由 dlltool 从 .def 生成，不提交 .a
$(ORT_LIB): $(ORT_DEF)
	dlltool -d $(ORT_DEF) -l $(ORT_LIB) -D onnxruntime.dll

$(TARGET): $(OBJS) $(ORT_LIB)
	@if not exist build\NUL mkdir build
	$(CXX) $(CXXFLAGS) $(OBJS) $(LDFLAGS) -o $(TARGET)
	copy /y third_party\onnxruntime\lib\onnxruntime.dll build\ >nul
	copy /y third_party\onnxruntime\lib\onnxruntime_providers_shared.dll build\ >nul
	@if not exist build\models\NUL mkdir build\models
	copy /y models\*.onnx build\models\ >nul
	copy /y README.md build\ >nul
	@echo == 构建完成: build\my_script.exe ==

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	@if exist src\*.o del /q src\*.o
	@if exist build\my_script.exe del /q build\my_script.exe
	@if exist build\onnxruntime.dll del /q build\onnxruntime.dll
	@if exist build\onnxruntime_providers_shared.dll del /q build\onnxruntime_providers_shared.dll
	@if exist third_party\onnxruntime\lib\libonnxruntime.a del /q third_party\onnxruntime\lib\libonnxruntime.a

.PHONY: all clean
