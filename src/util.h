#pragma once
// util.h — 字符串/进程/文件/时间/INI 工具（仅 C++11）
#include <map>
#include <string>
#include <vector>

namespace util {

// ---- string ----
std::string trim(const std::string& s);
std::vector<std::string> split(const std::string& s, char sep);
std::string to_lower(const std::string& s);
bool starts_with(const std::string& s, const std::string& prefix);
std::string wide_to_utf8(const std::wstring& ws);
std::wstring utf8_to_wide(const std::string& s);
// 系统代码页(GBK 等) -> UTF-8
std::string acp_to_utf8(const std::string& acp);

// ---- process ----
struct ProcResult {
    bool timed_out;
    unsigned long exit_code;
    std::string out;  // run_raw: 原始字节; run_text: ACP->UTF-8
    std::string err;
};
// 执行已拼好的命令行（参数需自行引号包裹），捕获 stdout/stderr，超时终止
ProcResult run_raw(const std::wstring& cmdline, unsigned long timeout_ms);
// exe + 参数（自动加引号），stdout 按 ACP 解码为 UTF-8
ProcResult run_text(const std::wstring& exe, const std::vector<std::wstring>& args,
                    unsigned long timeout_ms);
std::wstring quote_arg(const std::wstring& arg);

// ---- files ----
std::wstring exe_dir();
bool file_exists(const std::wstring& path);
bool dir_exists(const std::wstring& path);
bool read_file(const std::wstring& path, std::string& out);
bool write_file(const std::wstring& path, const std::string& data);
bool ensure_dir(const std::wstring& dir);

// ---- time ----
void sleep_ms(unsigned long ms);
std::string now_hm();     // "HH:MM"
std::string now_stamp();  // "YYYYMMDD_HHMMSS"
bool parse_hm(const std::string& s, int& h, int& m);

// ---- ini ----
typedef std::map<std::string, std::map<std::string, std::string> > Ini;
Ini read_ini(const std::wstring& path);
// 定向改写某个键（保留注释与其他内容），文件不存在时创建
bool set_ini_value(const std::wstring& path, const std::string& section,
                   const std::string& key, const std::string& value);

}  // namespace util
