// util.cpp — 工具函数实现（WinAPI，兼容 GCC 4.9 C++11）
#include "util.h"

#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace util {

// ---------------- string ----------------

std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) b++;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) e--;
    return s.substr(b, e - b);
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i <= s.size(); i++) {
        if (i == s.size() || s[i] == sep) {
            out.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

std::string to_lower(const std::string& s) {
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++) r[i] = (char)tolower((unsigned char)r[i]);
    return r;
}

bool starts_with(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

std::string wide_to_utf8(const std::wstring& ws) {
    if (ws.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), NULL, 0, NULL, NULL);
    if (n <= 0) return std::string();
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), &out[0], n, NULL, NULL);
    return out;
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (n <= 0) return std::wstring();
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
    return out;
}

std::string acp_to_utf8(const std::string& acp) {
    if (acp.empty()) return std::string();
    int n = MultiByteToWideChar(CP_ACP, 0, acp.c_str(), (int)acp.size(), NULL, 0);
    if (n <= 0) return std::string();
    std::wstring ws(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, acp.c_str(), (int)acp.size(), &ws[0], n);
    return wide_to_utf8(ws);
}

// ---------------- process ----------------

// 从管道读取当前所有可用数据（非阻塞式排空）
static void drain_pipe(HANDLE h, std::string& out) {
    char buf[16384];
    for (;;) {
        DWORD avail = 0;
        if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL) || avail == 0) break;
        if (avail > sizeof(buf)) avail = sizeof(buf);
        DWORD read = 0;
        if (!ReadFile(h, buf, avail, &read, NULL) || read == 0) break;
        out.append(buf, read);
    }
}

ProcResult run_raw(const std::wstring& cmdline, unsigned long timeout_ms) {
    ProcResult r;
    r.timed_out = false;
    r.exit_code = 1;

    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    HANDLE rd1 = NULL, wr1 = NULL, rd2 = NULL, wr2 = NULL;
    if (!CreatePipe(&rd1, &wr1, &sa, 0)) return r;
    if (!CreatePipe(&rd2, &wr2, &sa, 0)) {
        CloseHandle(rd1); CloseHandle(wr1);
        return r;
    }
    SetHandleInformation(rd1, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(rd2, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr1;
    si.hStdError = wr2;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    std::vector<wchar_t> cmd(cmdline.begin(), cmdline.end());
    cmd.push_back(L'\0');

    if (!CreateProcessW(NULL, &cmd[0], NULL, NULL, TRUE,
                        CREATE_NO_WINDOW | DETACHED_PROCESS, NULL, NULL, &si, &pi)) {
        CloseHandle(rd1); CloseHandle(wr1); CloseHandle(rd2); CloseHandle(wr2);
        return r;
    }
    CloseHandle(wr1);
    CloseHandle(wr2);

    // 等待进程退出的同时持续排空管道，避免大输出(如截图 PNG)填满管道死锁
    // GetTickCount 32 位回绕对 ≤30s 的超时无影响（无符号减法语义）
    DWORD deadline = GetTickCount() + timeout_ms;
    for (;;) {
        DWORD wait = WaitForSingleObject(pi.hProcess, 50);
        drain_pipe(rd1, r.out);
        drain_pipe(rd2, r.err);
        if (wait == WAIT_OBJECT_0) break;
        if (GetTickCount() - deadline < 0x80000000u) {
            TerminateProcess(pi.hProcess, 1);
            r.timed_out = true;
            r.exit_code = 1;
            break;
        }
    }
    // 进程结束后排空剩余数据
    drain_pipe(rd1, r.out);
    drain_pipe(rd2, r.err);
    if (!r.timed_out) {
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        r.exit_code = code;
    }
    CloseHandle(rd1);
    CloseHandle(rd2);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return r;
}

std::wstring quote_arg(const std::wstring& arg) {
    std::wstring q = L"\"";
    for (size_t i = 0; i < arg.size(); i++) {
        if (arg[i] == L'"') q += L"\\\"";
        else q += arg[i];
    }
    q += L"\"";
    return q;
}

ProcResult run_text(const std::wstring& exe, const std::vector<std::wstring>& args,
                    unsigned long timeout_ms) {
    std::wstring cmdline = quote_arg(exe);
    for (size_t i = 0; i < args.size(); i++) cmdline += L" " + quote_arg(args[i]);
    ProcResult r = run_raw(cmdline, timeout_ms);
    r.out = acp_to_utf8(r.out);
    r.err = acp_to_utf8(r.err);
    return r;
}

// ---------------- files ----------------

std::wstring exe_dir() {
    std::vector<wchar_t> buf(32768);
    DWORD n = GetModuleFileNameW(NULL, &buf[0], (DWORD)buf.size());
    if (n == 0) return L".";
    std::wstring path(&buf[0], n);
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L".";
    return path.substr(0, pos);
}

bool file_exists(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool dir_exists(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool read_file(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    out.clear();
    char buf[65536];
    DWORD read = 0;
    while (ReadFile(h, buf, sizeof(buf), &read, NULL) && read > 0) out.append(buf, read);
    CloseHandle(h);
    return true;
}

bool write_file(const std::wstring& path, const std::string& data) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &written, NULL);
    CloseHandle(h);
    return ok && written == data.size();
}

bool ensure_dir(const std::wstring& dir) {
    if (dir_exists(dir)) return true;
    std::wstring cur;
    for (size_t i = 0; i < dir.size(); i++) {
        if (dir[i] == L'\\' || dir[i] == L'/') {
            if (!cur.empty()) {
                CreateDirectoryW(cur.c_str(), NULL);
            }
        }
        cur += dir[i];
    }
    CreateDirectoryW(dir.c_str(), NULL);
    return dir_exists(dir);
}

// ---------------- time ----------------

void sleep_ms(unsigned long ms) { Sleep(ms); }

std::string now_hm() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[16];
    sprintf(buf, "%02d:%02d", (int)st.wHour, (int)st.wMinute);
    return buf;
}

std::string now_stamp() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[32];
    sprintf(buf, "%04d%02d%02d_%02d%02d%02d", (int)st.wYear, (int)st.wMonth,
            (int)st.wDay, (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    return buf;
}

bool parse_hm(const std::string& s, int& h, int& m) {
    if (s.size() != 5 || s[2] != ':') return false;
    if (!isdigit((unsigned char)s[0]) || !isdigit((unsigned char)s[1]) ||
        !isdigit((unsigned char)s[3]) || !isdigit((unsigned char)s[4])) return false;
    h = (s[0] - '0') * 10 + (s[1] - '0');
    m = (s[3] - '0') * 10 + (s[4] - '0');
    return h >= 0 && h <= 23 && m >= 0 && m <= 59;
}

// ---------------- ini ----------------

Ini read_ini(const std::wstring& path) {
    Ini ini;
    std::string data;
    if (!read_file(path, data)) return ini;
    std::string section;
    std::vector<std::string> lines = split(data, '\n');
    for (size_t i = 0; i < lines.size(); i++) {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[' && line[line.size() - 1] == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));
        ini[section][key] = val;
    }
    return ini;
}

bool set_ini_value(const std::wstring& path, const std::string& section,
                   const std::string& key, const std::string& value) {
    std::string data;
    std::vector<std::string> lines;
    bool have_file = read_file(path, data);
    if (have_file) {
        lines = split(data, '\n');
        if (!lines.empty() && lines.back().empty()) lines.pop_back();
    }

    bool in_section = false;
    bool replaced = false;
    std::string out;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string line = lines[i];
        std::string t = trim(line);
        if (!t.empty() && t[0] == '[' && t[t.size() - 1] == ']') {
            in_section = (t.substr(1, t.size() - 2) == section);
            out += line + "\n";
            continue;
        }
        if (in_section && !replaced) {
            size_t eq = t.find('=');
            if (eq != std::string::npos && trim(t.substr(0, eq)) == key) {
                out += key + " = " + value + "\n";
                replaced = true;
                continue;
            }
        }
        out += line + "\n";
    }
    if (!replaced) {
        if (!in_section) {
            if (!out.empty() && out[out.size() - 1] != '\n') out += "\n";
            out += "[" + section + "]\n";
        }
        out += key + " = " + value + "\n";
    }
    return write_file(path, out);
}

}  // namespace util
