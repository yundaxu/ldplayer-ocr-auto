// log.cpp — 日志实现
#include "log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>

#include "util.h"

namespace logger {

static FILE* g_file = NULL;

void init(const std::wstring& base_dir) {
    SetConsoleOutputCP(CP_UTF8);
    std::wstring log_dir = base_dir + L"\\logs";
    util::ensure_dir(log_dir);
    // 启动时清一次旧日志，保证 logs 目录只保留最近一次运行的日志
    {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((log_dir + L"\\*.log").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                DeleteFileW((log_dir + L"\\" + fd.cFileName).c_str());
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    std::string stamp;
    {
        SYSTEMTIME st;
        GetLocalTime(&st);
        char buf[16];
        sprintf(buf, "%04d%02d%02d", (int)st.wYear, (int)st.wMonth, (int)st.wDay);
        stamp = buf;
    }
    std::wstring path = log_dir + L"\\autold_" + util::utf8_to_wide(stamp) + L".log";
    g_file = _wfopen(path.c_str(), L"ab");
    // 每个进程首次写入加分隔行
    raw("----------------------------------------");
}

static void write_line(const char* level, const char* fmt, va_list ap) {
    char msg[2048];
    vsnprintf(msg, sizeof(msg), fmt, ap);
    char line[2400];
    sprintf(line, "[%s] [%s] %s\n", util::now_stamp().c_str(), level, msg);
    fputs(line, stdout);
    fflush(stdout);
    if (g_file) {
        fputs(line, g_file);
        fflush(g_file);
    }
}

void info(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    write_line("INFO", fmt, ap);
    va_end(ap);
}

void debug(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    write_line("DEBUG", fmt, ap);
    va_end(ap);
}

void error(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    write_line("ERROR", fmt, ap);
    va_end(ap);
}

void raw(const std::string& line) {
    fputs((line + "\n").c_str(), stdout);
    fflush(stdout);
    if (g_file) {
        fputs((line + "\n").c_str(), g_file);
        fflush(g_file);
    }
}

}  // namespace logger
