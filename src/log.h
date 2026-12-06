#pragma once
// log.h — 控制台 + 文件日志（UTF-8）
#include <string>

namespace logger {

// 初始化：设置控制台 UTF-8 输出，创建日志目录并打开日志文件
void init(const std::wstring& base_dir);

void info(const char* fmt, ...);
void debug(const char* fmt, ...);
void error(const char* fmt, ...);
// 直接输出一行（控制台 + 日志文件）
void raw(const std::string& line);

}  // namespace logger
