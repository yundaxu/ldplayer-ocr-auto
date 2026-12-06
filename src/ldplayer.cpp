// ldplayer.cpp — 雷电模拟器位置查找与实例管理
#include "ldplayer.h"

#include <windows.h>

#include <cstdio>
#include <iostream>

#include "log.h"
#include "util.h"

// ---- 位置检测 ----

static bool reg_get_sz(HKEY root, const wchar_t* subkey, const wchar_t* value,
                       std::wstring& out) {
    wchar_t buf[1024];
    DWORD size = sizeof(buf);
    LSTATUS rc = RegGetValueW(root, subkey, value, RRF_RT_REG_SZ, NULL, buf, &size);
    if (rc != ERROR_SUCCESS) return false;
    out.assign(buf, size / sizeof(wchar_t) - 1);
    return !out.empty();
}

// HKCU\Software\leidian\<LDPlayer9|LDPlayer4|LDPlayer>\InstallDir
static bool reg_hkcu_leidian(std::wstring& out) {
    const wchar_t* names[] = {L"LDPlayer9", L"LDPlayer4", L"LDPlayer", L"LDPlayer3"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        std::wstring key = std::wstring(L"Software\\leidian\\") + names[i];
        if (reg_get_sz(HKEY_CURRENT_USER, key.c_str(), L"InstallDir", out)) return true;
    }
    return false;
}

// 卸载表: <name>UninstallString/DisplayIcon 的目录
static bool uninstall_scan(HKEY root, const wchar_t* base, std::wstring& out) {
    HKEY hk = NULL;
    if (RegOpenKeyExW(root, base, 0, KEY_READ, &hk) != ERROR_SUCCESS) return false;
    wchar_t name[256];
    for (DWORD i = 0;; i++) {
        DWORD size = sizeof(name) / sizeof(name[0]);
        if (RegEnumKeyExW(hk, i, name, &size, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        std::wstring lname = name;
        // 转小写比较
        std::wstring low;
        for (size_t k = 0; k < lname.size(); k++) {
            wchar_t c = lname[k];
            if (c >= L'A' && c <= L'Z') c = c - L'A' + L'a';
            low += c;
        }
        if (low.find(L"leidian") == std::wstring::npos &&
            low.find(L"ldplayer") == std::wstring::npos)
            continue;
        std::wstring full = std::wstring(base) + L"\\" + lname;
        std::wstring s;
        if (reg_get_sz(root, full.c_str(), L"UninstallString", s) ||
            reg_get_sz(root, full.c_str(), L"DisplayIcon", s) ||
            reg_get_sz(root, full.c_str(), L"InstallLocation", s)) {
            size_t pos = s.find_last_of(L"\\/");
            if (pos != std::wstring::npos) s = s.substr(0, pos);
            if (!s.empty()) {
                out = s;
                RegCloseKey(hk);
                return true;
            }
        }
    }
    RegCloseKey(hk);
    return false;
}

static bool reg_uninstall(std::wstring& out) {
    if (uninstall_scan(HKEY_LOCAL_MACHINE,
                       L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
                       out))
        return true;
    return uninstall_scan(HKEY_LOCAL_MACHINE,
                          L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", out);
}

// 常见固定路径
static const wchar_t* kCommonPaths[] = {
    L"D:\\leidian\\LDPlayer9", L"C:\\leidian\\LDPlayer9",
    L"D:\\LDPlayer\\LDPlayer9", L"C:\\LDPlayer\\LDPlayer9",
    L"D:\\leidian\\LDPlayer4", L"C:\\leidian\\LDPlayer4",
    L"D:\\LDPlayer\\LDPlayer4", L"C:\\LDPlayer\\LDPlayer4",
};

static bool common_paths(std::wstring& out) {
    for (size_t i = 0; i < sizeof(kCommonPaths) / sizeof(kCommonPaths[0]); i++) {
        if (util::file_exists(std::wstring(kCommonPaths[i]) + L"\\ldconsole.exe")) {
            out = kCommonPaths[i];
            return true;
        }
    }
    return false;
}

// Program Files 下扫描 *leidian*/*LDPlayer*
static bool progfiles_scan(std::wstring& out) {
    const wchar_t* bases[] = {
        L"C:\\Program Files", L"D:\\Program Files", L"C:\\Program Files (x86)",
        L"D:\\Program Files (x86)", L"C:\\",          L"D:\\",
    };
    const wchar_t* pats[] = {L"*leidian*", L"*LDPlayer*"};
    for (size_t b = 0; b < sizeof(bases) / sizeof(bases[0]); b++) {
        if (!util::dir_exists(bases[b])) continue;
        for (size_t p = 0; p < sizeof(pats) / sizeof(pats[0]); p++) {
            std::wstring pattern = std::wstring(bases[b]) + L"\\" + pats[p];
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
            if (h == INVALID_HANDLE_VALUE) continue;
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                if (fd.cFileName[0] == L'.') continue;
                std::wstring dir = std::wstring(bases[b]) + L"\\" + fd.cFileName;
                if (util::file_exists(dir + L"\\ldconsole.exe")) {
                    out = dir;
                    FindClose(h);
                    return true;
                }
                // 再深入一层（如 leidian\LDPlayer9）
                std::wstring subpattern = dir + L"\\*";
                WIN32_FIND_DATAW fd2;
                HANDLE h2 = FindFirstFileW(subpattern.c_str(), &fd2);
                if (h2 != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fd2.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                        if (fd2.cFileName[0] == L'.') continue;
                        std::wstring sub = dir + L"\\" + fd2.cFileName;
                        if (util::file_exists(sub + L"\\ldconsole.exe")) {
                            out = sub;
                            FindClose(h2);
                            FindClose(h);
                            return true;
                        }
                    } while (FindNextFileW(h2, &fd2));
                    FindClose(h2);
                }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    return false;
}

bool LdPlayer::valid_dir(const std::wstring& dir) {
    return util::file_exists(dir + L"\\ldconsole.exe");
}

bool LdPlayer::detect_path(std::wstring& found, std::string& desc) {
    if (reg_hkcu_leidian(found)) {
        desc = "注册表 HKCU\\Software\\leidian";
        return true;
    }
    if (reg_uninstall(found)) {
        desc = "注册表卸载信息";
        return true;
    }
    if (common_paths(found)) {
        desc = "常见安装路径";
        return true;
    }
    if (progfiles_scan(found)) {
        desc = "目录扫描";
        return true;
    }
    return false;
}

// 十进制整型转字符串（index 可能 > 9）
static std::string istr(int v) {
    char buf[16];
    sprintf(buf, "%d", v);
    return buf;
}

bool LdPlayer::init(const std::wstring& settings_ini, const std::wstring& opt_ld,
                    int opt_index, std::string& err) {
    _settings_ini = settings_ini;
    // index 从 0 起合法（0 = 第一个实例）；-1 表示命令行未指定
    _index = opt_index >= 0 ? opt_index : 1;

    // 1) 命令行参数
    if (!opt_ld.empty()) {
        if (!valid_dir(opt_ld)) {
            err = "--ld 指定的目录不存在 ldconsole.exe: " + util::wide_to_utf8(opt_ld);
            return false;
        }
        _path = opt_ld;
        logger::info("模拟器目录(参数): %s", util::wide_to_utf8(_path).c_str());
        return true;
    }

    // 2) settings.ini 已保存路径
    util::Ini ini = util::read_ini(settings_ini);
    std::string saved = ini["emulator"]["path"];
    if (!saved.empty()) {
        std::wstring w = util::utf8_to_wide(saved);
        if (valid_dir(w)) {
            _path = w;
            std::string idx = ini["emulator"]["index"];
            if (!idx.empty()) {
                int v = atoi(idx.c_str());
                if (v >= 0 && opt_index < 0) _index = v;
            }
            logger::info("模拟器目录(已保存): %s", saved.c_str());
            return true;
        }
        logger::info("settings.ini 中保存的模拟器路径已失效，重新查找...");
    }

    // 3) 自动检测
    std::wstring found;
    std::string desc;
    if (detect_path(found, desc)) {
        if (!valid_dir(found)) {
            err = "检测到的目录无效: " + util::wide_to_utf8(found);
            return false;
        }
        _path = found;
        logger::info("自动找到模拟器目录(%s): %s", desc.c_str(),
                     util::wide_to_utf8(_path).c_str());
        util::set_ini_value(settings_ini, "emulator", "path",
                            util::wide_to_utf8(_path));
        util::set_ini_value(settings_ini, "emulator", "index", istr(_index));
        return true;
    }

    // 4) 交互询问
    logger::raw("未自动找到雷电模拟器安装目录。");
    for (;;) {
        logger::raw("请输入包含 ldconsole.exe 的安装目录（如 D:\\leidian\\LDPlayer9），");
        logger::raw("直接回车退出: ");
        std::wstring line;
        if (!std::getline(std::wcin, line) || util::trim(util::wide_to_utf8(line)).empty()) {
            err = "未提供模拟器安装目录";
            return false;
        }
        std::wstring dir = util::utf8_to_wide(util::trim(util::wide_to_utf8(line)));
        // 去掉首尾引号
        if (dir.size() >= 2 && dir[0] == L'"' && dir[dir.size() - 1] == L'"')
            dir = dir.substr(1, dir.size() - 2);
        if (valid_dir(dir)) {
            _path = dir;
            util::set_ini_value(settings_ini, "emulator", "path",
                                util::wide_to_utf8(_path));
            util::set_ini_value(settings_ini, "emulator", "index", istr(_index));
            logger::info("模拟器目录(手动): %s", util::wide_to_utf8(_path).c_str());
            return true;
        }
        logger::raw("该目录下未找到 ldconsole.exe，请重新输入。");
    }
}

static std::wstring wint(int v) {
    wchar_t buf[16];
    swprintf(buf, 16, L"%d", v);
    return buf;
}

std::string LdPlayer::ldconsole(const std::vector<std::wstring>& args, int timeout_sec) {
    std::wstring exe = _path + L"\\ldconsole.exe";
    util::ProcResult r = util::run_text(exe, args, (unsigned long)timeout_sec * 1000);
    if (r.timed_out) return "";
    return util::trim(r.out);
}

bool LdPlayer::running() {
    std::vector<std::wstring> args;
    args.push_back(L"isrunning");
    args.push_back(L"--index");
    args.push_back(wint(_index));
    std::string out = ldconsole(args, 10);
    return util::to_lower(out).find("running") != std::string::npos;
}

bool LdPlayer::launch() {
    logger::info("正在启动模拟器实例 %d ...", _index);
    std::vector<std::wstring> args;
    args.push_back(L"launch");
    args.push_back(L"--index");
    args.push_back(wint(_index));
    ldconsole(args, 20);
    for (int i = 0; i < 30; i++) {
        util::sleep_ms(1000);
        if (running()) {
            logger::info("模拟器已启动");
            return true;
        }
    }
    logger::error("模拟器启动超时");
    return false;
}

bool LdPlayer::ensure_running(bool auto_launch) {
    if (running()) return true;
    if (!auto_launch) return false;
    return launch();
}

bool LdPlayer::quit() {
    logger::info("正在退出模拟器实例 %d ...", _index);
    std::vector<std::wstring> args;
    args.push_back(L"quit");
    args.push_back(L"--index");
    args.push_back(wint(_index));
    ldconsole(args, 20);
    // 等待虚拟机完全退出（最长 30 秒），避免残留状态导致下次启动卡在开机界面
    for (int i = 0; i < 30; i++) {
        util::sleep_ms(1000);
        if (!running()) {
            logger::info("模拟器已退出");
            return true;
        }
    }
    logger::error("模拟器退出失败 (30 秒后仍显示运行中)");
    return false;
}

bool LdPlayer::force_reset() {
    // 卡在开机界面时：普通退出无效的话，先 quitall 再强杀进程，保证下次能干净启动
    logger::info("强制重置模拟器实例 %d ...", _index);
    {
        std::vector<std::wstring> args;
        args.push_back(L"quit");
        args.push_back(L"--index");
        args.push_back(wint(_index));
        ldconsole(args, 15);
    }
    for (int i = 0; i < 15; i++) {
        util::sleep_ms(1000);
        if (!running()) {
            logger::info("实例已退出");
            return true;
        }
    }
    // quit 无效，用 quitall 强制退出所有实例
    {
        std::vector<std::wstring> args;
        args.push_back(L"quitall");
        ldconsole(args, 15);
    }
    for (int i = 0; i < 10; i++) {
        util::sleep_ms(1000);
        if (!running()) {
            logger::info("实例已强制退出 (quitall)");
            return true;
        }
    }
    // 仍不行：直接结束雷电进程（任务管理器级重置）
    logger::info("quitall 无效，直接结束雷电进程...");
    std::wstring cmdline =
        L"\"taskkill.exe\" /F /IM dnplayer.exe /IM LdVBoxHeadless.exe /T";
    util::run_raw(cmdline, 30000);
    util::sleep_ms(5000);
    if (!running()) {
        logger::info("实例已强制重置 (taskkill)");
        return true;
    }
    logger::error("强制重置失败，请手动关闭模拟器窗口后重试");
    return false;
}

std::string LdPlayer::serial() {
    std::vector<std::wstring> args;
    args.push_back(L"adb");
    args.push_back(L"--index");
    args.push_back(wint(_index));
    args.push_back(L"--command");
    args.push_back(L"get-serialno");
    std::string out = ldconsole(args, 20);
    if (!out.empty() && util::to_lower(out).find("error") == std::string::npos) {
        logger::info("ADB 串口(ldconsole): %s", out.c_str());
        return out;
    }
    char buf[32];
    sprintf(buf, "emulator-%d", 5554 + _index * 2);
    std::string serial = buf;
    logger::info("ADB 串口(计算): %s", serial.c_str());
    return serial;
}
