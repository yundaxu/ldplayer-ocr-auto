// adb.cpp — ADB 封装实现
#include "adb.h"

#include "log.h"
#include "util.h"

Adb::Adb(const std::wstring& adb_path, const std::string& serial)
    : _adb(adb_path), _serial(serial) {}

bool Adb::run(const std::vector<std::string>& args, std::string& out, int timeout_sec) {
    std::vector<std::wstring> wargs;
    wargs.push_back(L"-s");
    wargs.push_back(util::utf8_to_wide(_serial));
    for (size_t i = 0; i < args.size(); i++) wargs.push_back(util::utf8_to_wide(args[i]));

    std::string last_err;
    for (int attempt = 0; attempt < 3; attempt++) {
        util::ProcResult r = util::run_text(_adb, wargs, (unsigned long)timeout_sec * 1000);
        if (!r.timed_out && r.exit_code == 0) {
            out = r.out;
            return true;
        }
        if (r.timed_out) {
            last_err = "超时";
        } else {
            last_err = r.err.empty() ? r.out : r.err;
        }
        if (attempt < 2) util::sleep_ms(500);
    }
    logger::error("ADB 命令失败: %s (stderr: %s)", args.empty() ? "" : args[0].c_str(),
                  util::trim(last_err).c_str());
    return false;
}

bool Adb::ok() {
    std::string out;
    std::vector<std::string> args;
    args.push_back("shell");
    args.push_back("echo");
    args.push_back("ok");
    if (!run(args, out, 5)) return false;
    return util::to_lower(out).find("ok") != std::string::npos;
}

bool Adb::wait_ready(int seconds) {
    for (int i = 0; i * 2 < seconds; i++) {
        if (i > 0) util::sleep_ms(2000);
        std::vector<std::wstring> args;
        args.push_back(L"-s");
        args.push_back(util::utf8_to_wide(_serial));
        args.push_back(L"shell");
        args.push_back(L"echo");
        args.push_back(L"ok");
        util::ProcResult r = util::run_text(_adb, args, 4000);
        if (!r.timed_out && r.exit_code == 0 &&
            util::to_lower(r.out).find("ok") != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool Adb::tap(int x, int y) {
    char buf[16];
    sprintf(buf, "%d", x);
    std::string xs = buf;
    sprintf(buf, "%d", y);
    std::string ys = buf;
    std::vector<std::string> args;
    args.push_back("shell");
    args.push_back("input");
    args.push_back("tap");
    args.push_back(xs);
    args.push_back(ys);
    std::string out;
    bool ok = run(args, out, 10);
    if (ok) logger::debug("Tap: (%d, %d)", x, y);
    return ok;
}

bool Adb::start(const std::string& pkg) {
    std::vector<std::string> args;
    args.push_back("shell");
    args.push_back("monkey");
    args.push_back("-p");
    args.push_back(pkg);
    args.push_back("-c");
    args.push_back("android.intent.category.LAUNCHER");
    args.push_back("1");
    std::string out;
    bool ok = run(args, out, 30);
    if (ok) logger::info("已启动应用: %s", pkg.c_str());
    return ok;
}

bool Adb::stop(const std::string& pkg) {
    std::vector<std::string> args;
    args.push_back("shell");
    args.push_back("am");
    args.push_back("force-stop");
    args.push_back(pkg);
    std::string out;
    bool ok = run(args, out, 10);
    if (ok) logger::info("已停止应用: %s", pkg.c_str());
    return ok;
}

bool Adb::cap(std::vector<unsigned char>& png) {
    std::vector<std::wstring> args;
    args.push_back(L"-s");
    args.push_back(util::utf8_to_wide(_serial));
    args.push_back(L"exec-out");
    args.push_back(L"screencap");
    args.push_back(L"-p");
    std::wstring cmdline = util::quote_arg(_adb);
    for (size_t i = 0; i < args.size(); i++) cmdline += L" " + util::quote_arg(args[i]);
    util::ProcResult r = util::run_raw(cmdline, 10000);  // 二进制输出，不做编码转换
    if (r.timed_out || r.exit_code != 0 || r.out.size() < 8) {
        logger::error("截图失败: %s", r.timed_out ? "超时" : util::trim(r.err).c_str());
        return false;
    }
    png.assign(r.out.begin(), r.out.end());
    return true;
}

bool Adb::res(int& w, int& h) {
    std::vector<std::string> args;
    args.push_back("shell");
    args.push_back("wm");
    args.push_back("size");
    std::string out;
    if (!run(args, out, 10)) return false;
    int a = 0, b = 0;
    if (sscanf(out.c_str(), "%*[^0-9]%dx%d", &a, &b) == 2 || sscanf(out.c_str(), "%dx%d", &a, &b) == 2) {
        w = a;
        h = b;
        return true;
    }
    w = 1080;
    h = 1920;
    return true;
}
