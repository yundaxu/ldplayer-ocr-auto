// main.cpp — my_script 自动化程序入口
// 流程与 pipelines/my_script.py 保持一致（原仓库未改动，仅作参考）
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "adb.h"
#include "ldplayer.h"
#include "log.h"
#include "ocr.h"
#include "util.h"

static volatile int g_abort = 0;

static BOOL WINAPI ctrl_handler(DWORD type) {
    (void)type;
    g_abort = 1;
    return TRUE;
}

// 可中断等待（100ms 粒度）
static void wait_sec(double sec) {
    unsigned long total = (unsigned long)(sec * 1000.0);
    while (total > 0 && !g_abort) {
        unsigned long chunk = total > 100 ? 100 : total;
        util::sleep_ms(chunk);
        total -= chunk;
    }
}

static void click(Adb& adb, int x, int y) {
    adb.tap(x, y);
    wait_sec(0.05);  // 与原 Touch.click 默认延时一致
}

// 截图 + ROI 内找字（与原 ocr.find 语义一致）
static bool find_in(Adb& adb, OcrEngine& ocr, const std::string& target, int x1, int y1,
                    int x2, int y2, OcrResult& out) {
    std::vector<unsigned char> png;
    if (!adb.cap(png)) return false;
    return ocr.find(target, png.data(), png.size(), x1, y1, x2, y2, out);
}

// 流程结果（三态）：重启模拟器后从头重跑，不复用旧流程位置
enum FlowResult {
    kFlowOk,
    kFlowFail,
    kFlowRestart
};

// my_script.py 的 12 步流程转录（每次调用都从第 1 步开始完整执行）
static FlowResult run_flow(Adb& adb, OcrEngine& ocr) {
    OcrResult r;

    // 1. 启动伪装定位
    if (!adb.start("com.lerist.fakelocation")) return kFlowFail;
    wait_sec(2);

    // 2. 找"位置" → 点击设置
    while (!g_abort) {
        if (find_in(adb, ocr, "位置", 68, 486, 330, 640, r)) {
            click(adb, 93, 149);
            wait_sec(0.5);
            click(adb, 457, 886);
            wait_sec(0.5);
            click(adb, 162, 1099);
            break;
        }
        wait_sec(1);
    }
    if (g_abort) return kFlowFail;

    // 3. 找"停止" → 停止定位（20 秒未出现视为异常，重启模拟器后从头重跑）
    DWORD t_stop = GetTickCount();
    while (!g_abort) {
        if (find_in(adb, ocr, "停止", 295, 1067, 432, 1162, r)) {
            click(adb, 369, 1107);
            wait_sec(2);
            click(adb, 162, 1099);
            wait_sec(3);
            click(adb, 369, 1107);
            break;
        }
        if (GetTickCount() - t_stop > 20000) {
            logger::info("20 秒内未出现'停止'，重启模拟器后从头重跑 12 步");
            return kFlowRestart;
        }
        wait_sec(2);
    }
    if (g_abort) return kFlowFail;

    // 4
    wait_sec(0.5);

    // 5. 启动运动校园
    if (!adb.start("net.crigh.cgsport")) return kFlowFail;
    wait_sec(2);

    // 6. 找"课外锻炼" → 进入
    while (!g_abort) {
        if (find_in(adb, ocr, "课外锻炼", 197, 848, 510, 940, r)) {
            click(adb, r.x, r.y);
            wait_sec(1);
            click(adb, 545, 1861);
            wait_sec(0.5);
            break;
        }
        wait_sec(1);
    }
    if (g_abort) return kFlowFail;

    // 7. 再开伪装定位并点击开始
    if (!adb.start("com.lerist.fakelocation")) return kFlowFail;
    wait_sec(2);
    wait_sec(0.5);
    click(adb, 162, 1099);
    wait_sec(1);

    // 8. 回到运动校园
    if (!adb.start("net.crigh.cgsport")) return kFlowFail;
    wait_sec(2);

    // 9. 连点 8 次
    for (int i = 0; i < 8 && !g_abort; i++) {
        wait_sec(0.5);
        click(adb, 479, 346);
    }
    if (g_abort) return kFlowFail;

    // 10. 等待配速 2.0 / 2.1 出现
    while (!g_abort) {
        std::vector<unsigned char> png;
        if (adb.cap(png)) {
            OcrResult hit;
            if (ocr.find("2.0", png.data(), png.size(), 353, 324, 741, 474, hit)) break;
            if (ocr.find("2.1", png.data(), png.size(), 353, 324, 741, 474, hit)) break;
        }
        wait_sec(2);
    }
    if (g_abort) return kFlowFail;

    // 11. 开始锻炼并等待结束
    click(adb, 831, 1616);
    wait_sec(1.784);
    click(adb, 713, 1750);
    wait_sec(2);

    // 12. 停止两个应用
    if (!adb.stop("net.crigh.cgsport")) return kFlowFail;
    wait_sec(2);
    if (!adb.stop("com.lerist.fakelocation")) return kFlowFail;
    return kFlowOk;
}

static const char* kUsage =
    "用法: my_script.exe [选项]\n"
    "  --index N           模拟器实例序号，0 起 (默认 1；0=第一个实例)\n"
    "  --ld <路径>          雷电安装目录 (默认自动查找并保存到 settings.ini)\n"
    "  --adb <路径>         adb.exe 路径 (默认 <雷电目录>\\adb.exe)\n"
    "  --serial <串口>      ADB 串口 (默认自动获取)\n"
    "  --no-launch         不自动启动模拟器\n"
    "  --keep              跑完后不退出模拟器\n"
    "  --auto              自启动模式：每天只自动执行一次 (由开机自启动调用)\n"
    "  --install-autostart 打开开机自启动 (写入 settings.ini 并注册)\n"
    "  --uninstall-autostart 关闭开机自启动\n"
    "  --dry-run           只连接设备并加载 OCR 模型\n"
    "  --cap [文件]        截图保存 (默认 screenshots\\cap_时间.png)\n"
    "  --ocr               识别当前屏幕并列出全部文本\n"
    "  --ocr-file <图片>   离线识别 PNG 图片（不连接设备，调试用）\n"
    "  --keys <文件>       指定识别字典文件 (默认用模型内嵌字典)\n"
    "  --help              显示本帮助\n";

struct Options {
    int index;
    std::wstring ld;
    std::wstring adb;
    std::string serial;
    bool no_launch;
    bool keep;
    bool auto_mode;
    bool install_autostart;
    bool uninstall_autostart;
    bool dry_run;
    bool cap_mode;
    std::wstring cap_file;
    bool ocr_mode;
    std::wstring ocr_file;
    std::wstring keys;
    bool help;
    Options() : index(-1), no_launch(false), keep(false), auto_mode(false),
                install_autostart(false), uninstall_autostart(false), dry_run(false),
                cap_mode(false), ocr_mode(false), help(false) {}
};

static bool parse_args(int argc, char** argv, Options& opt, std::string& err) {
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--help" || a == "-h") {
            opt.help = true;
        } else if (a == "--index") {
            if (i + 1 >= argc) { err = "--index 缺少参数"; return false; }
            int v = atoi(argv[++i]);
            if (v < 0) { err = "--index 必须 >= 0（0 起）"; return false; }
            opt.index = v;
        } else if (a == "--ld") {
            if (i + 1 >= argc) { err = "--ld 缺少参数"; return false; }
            opt.ld = util::utf8_to_wide(argv[++i]);
        } else if (a == "--adb") {
            if (i + 1 >= argc) { err = "--adb 缺少参数"; return false; }
            opt.adb = util::utf8_to_wide(argv[++i]);
        } else if (a == "--serial") {
            if (i + 1 >= argc) { err = "--serial 缺少参数"; return false; }
            opt.serial = argv[++i];
        } else if (a == "--no-launch") {
            opt.no_launch = true;
        } else if (a == "--keep") {
            opt.keep = true;
        } else if (a == "--auto") {
            opt.auto_mode = true;
        } else if (a == "--install-autostart") {
            opt.install_autostart = true;
        } else if (a == "--uninstall-autostart") {
            opt.uninstall_autostart = true;
        } else if (a == "--dry-run") {
            opt.dry_run = true;
        } else if (a == "--cap") {
            opt.cap_mode = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') opt.cap_file = util::utf8_to_wide(argv[++i]);
        } else if (a == "--ocr") {
            opt.ocr_mode = true;
        } else if (a == "--ocr-file") {
            if (i + 1 >= argc) { err = "--ocr-file 缺少参数"; return false; }
            opt.ocr_file = util::utf8_to_wide(argv[++i]);
        } else if (a == "--keys") {
            if (i + 1 >= argc) { err = "--keys 缺少参数"; return false; }
            opt.keys = util::utf8_to_wide(argv[++i]);
        } else {
            err = "未知参数: " + a;
            return false;
        }
    }
    return true;
}

// 首次运行写入默认配置
static void ensure_settings(const std::wstring& path) {
    if (util::file_exists(path)) return;
    const char* def =
        "; my_script_cpp 配置文件 (UTF-8)\n"
        "; 修改后下次运行生效\n"
        "\n"
        "[emulator]\n"
        "path = \n"
        "index = 1\n"
        "\n"
        "[run]\n"
        "; true = 脚本跑完后退出模拟器\n"
        "quit_after = true\n"
        "; true = 开机自启动（每天只自动执行一次）\n"
        "autostart = false\n"
        "; \"停止\"20 秒未出现时，重启模拟器并从头重跑的最大次数（1~10）\n"
        "max_retries = 3\n"
        "\n"
        "[state]\n"
        "; 由程序维护：最近一次自动运行的日期 (YYYYMMDD)\n"
        "last_auto_run = \n"
        "\n"
        "[ocr]\n"
        "det_model = models\\ch_PP-OCRv4_det_infer.onnx\n"
        "rec_model = models\\ch_PP-OCRv4_rec_infer.onnx\n";
    util::write_file(path, def);
}

// 今天的本地日期 "YYYYMMDD"
static std::string today_ymd() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[16];
    sprintf(buf, "%04d%02d%02d", (int)st.wYear, (int)st.wMonth, (int)st.wDay);
    return buf;
}

// 同步开机自启动 Run 键：enable=true 写 "exe --auto"，false 则删除
static void sync_autostart(const std::wstring& exe_path, bool enable) {
    HKEY key = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER,
                            L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0,
                            KEY_SET_VALUE | KEY_QUERY_VALUE, &key);
    if (rc != ERROR_SUCCESS) {
        logger::error("无法打开开机自启动注册表项 (错误 %ld)", (long)rc);
        return;
    }
    if (enable) {
        std::wstring val = L"\"" + exe_path + L"\" --auto";
        rc = RegSetValueExW(key, L"my_script", 0, REG_SZ, (const BYTE*)val.c_str(),
                            (DWORD)(val.size() + 1) * sizeof(wchar_t));
        if (rc == ERROR_SUCCESS) {
            logger::info("已注册开机自启动（每天自动运行一次）: %s",
                         util::wide_to_utf8(val).c_str());
        } else {
            logger::error("注册开机自启动失败 (错误 %ld)", (long)rc);
        }
    } else {
        rc = RegDeleteValueW(key, L"my_script");
        if (rc == ERROR_SUCCESS) {
            logger::info("已取消开机自启动");
        } else if (rc == ERROR_FILE_NOT_FOUND) {
            logger::info("开机自启动未注册");
        } else {
            logger::error("取消开机自启动失败 (错误 %ld)", (long)rc);
        }
    }
    RegCloseKey(key);
}

static std::wstring resolve_path(const std::wstring& base, const std::string& value) {
    std::wstring w = util::utf8_to_wide(value);
    if (w.empty()) return w;
    if (w.size() >= 2 && w[1] == L':') return w;  // 绝对路径
    return base + L"\\" + w;
}

// 加载 OCR 引擎（模型路径来自 settings.ini，相对路径按 exe 目录解析）
static bool load_ocr(const std::wstring& dir, const std::wstring& settings_ini,
                     const std::wstring& keys_opt, OcrEngine& ocr, std::string& err) {
    util::Ini ini = util::read_ini(settings_ini);
    std::wstring det = resolve_path(dir, ini["ocr"]["det_model"]);
    std::wstring rec = resolve_path(dir, ini["ocr"]["rec_model"]);
    if (det.empty()) det = dir + L"\\models\\ch_PP-OCRv4_det_infer.onnx";
    if (rec.empty()) rec = dir + L"\\models\\ch_PP-OCRv4_rec_infer.onnx";
    if (!util::file_exists(det) || !util::file_exists(rec)) {
        err = "OCR 模型缺失: models\\ch_PP-OCRv4_det_infer.onnx / rec_infer.onnx\n"
              "请先运行: python scripts\\fetch_assets.py rapidocr";
        return false;
    }
    if (!ocr.load(det, rec, err)) return false;
    if (!keys_opt.empty() && !ocr.set_chars_file(keys_opt, err)) return false;
    return true;
}

static void print_ocr_results(OcrEngine& ocr, const unsigned char* png, size_t len) {
    std::vector<OcrResult> rs = ocr.readtext(png, len);
    for (size_t i = 0; i < rs.size(); i++) {
        char line[512];
        sprintf(line, "  (%4d,%4d) conf=%.3f : %s", rs[i].x, rs[i].y, rs[i].confidence,
                rs[i].text.c_str());
        logger::raw(line);
    }
}

// 等待 ADB 就绪；卡在开机界面时强制重置虚拟机重试
static bool wait_adb_ready(LdPlayer& ld, Adb& adb) {
    if (adb.ok()) return true;
    const int wait_secs[2] = {120, 180};
    for (int attempt = 1; attempt <= 2; attempt++) {
        logger::info("等待 ADB 就绪 (第 %d/2 次，最长 %d 秒)...", attempt,
                     wait_secs[attempt - 1]);
        if (adb.wait_ready(wait_secs[attempt - 1])) return true;
        if (attempt < 2) {
            logger::info("模拟器可能卡在开机界面，强制重置后重试...");
            ld.force_reset();
            util::sleep_ms(8000);
            ld.launch();
            util::sleep_ms(5000);
        }
    }
    return false;
}

int main(int argc, char** argv) {
    std::wstring dir = util::exe_dir();
    logger::init(dir);

    Options opt;
    std::string err;
    if (!parse_args(argc, argv, opt, err)) {
        logger::error("%s", err.c_str());
        logger::raw(kUsage);
        return 1;
    }
    if (opt.help) {
        logger::raw(kUsage);
        return 0;
    }

    std::wstring settings_ini = dir + L"\\settings.ini";
    ensure_settings(settings_ini);

    // ---- 开机自启动开关（settings.ini [run] autostart 为唯一来源） ----
    {
        std::vector<wchar_t> exe(32768);
        DWORD n = GetModuleFileNameW(NULL, &exe[0], (DWORD)exe.size());
        std::wstring exe_path(&exe[0], n);
        if (opt.install_autostart || opt.uninstall_autostart) {
            util::set_ini_value(settings_ini, "run", "autostart",
                                opt.install_autostart ? "true" : "false");
            logger::raw(opt.install_autostart
                            ? "已在 settings.ini 打开自启动 (autostart = true)"
                            : "已在 settings.ini 关闭自启动 (autostart = false)");
        }
        util::Ini ini_a = util::read_ini(settings_ini);
        std::string v = ini_a["run"]["autostart"];
        bool enable = (v == "true" || v == "1");
        sync_autostart(exe_path, enable);
        if (opt.install_autostart || opt.uninstall_autostart) return 0;
    }

    // ---- 最大重试次数（settings.ini [run] max_retries，默认 3，范围 1~10） ----
    int max_retries = 3;
    {
        util::Ini ini_r = util::read_ini(settings_ini);
        std::string v = ini_r["run"]["max_retries"];
        if (!v.empty()) {
            int n = atoi(v.c_str());
            if (n >= 1 && n <= 10) {
                max_retries = n;
            } else {
                logger::info("settings.ini 中 max_retries=%s 无效（范围 1~10），使用默认 3",
                             v.c_str());
            }
        }
        logger::info("最大重试次数: %d (settings.ini [run] max_retries)", max_retries);
    }

    // ---- 自启动模式：每天只自动执行一次 ----
    if (opt.auto_mode) {
        util::Ini ini_a = util::read_ini(settings_ini);
        std::string last = ini_a["state"]["last_auto_run"];
        std::string today = today_ymd();
        if (last == today) {
            logger::raw("今天已自动运行过，跳过。");
            return 0;
        }
        util::set_ini_value(settings_ini, "state", "last_auto_run", today);
        logger::info("自启动：今天首次运行 (标记 %s)", today.c_str());
    }

    // ---- 离线 OCR 测试（无需连接设备） ----
    if (!opt.ocr_file.empty()) {
        OcrEngine ocr;
        std::string oerr;
        if (!load_ocr(dir, settings_ini, opt.keys, ocr, oerr)) {
            logger::error("%s", oerr.c_str());
            return 1;
        }
        std::string data;
        if (!util::read_file(opt.ocr_file, data)) {
            logger::error("读取图片失败: %s", util::wide_to_utf8(opt.ocr_file).c_str());
            return 1;
        }
        logger::info("OCR 模型加载成功 (字典 %d 字)，开始识别 %s", (int)ocr.char_count(),
                     util::wide_to_utf8(opt.ocr_file).c_str());
        print_ocr_results(ocr, (const unsigned char*)data.data(), data.size());
        return 0;
    }

    // ---- 单实例互斥（防止定时任务与手动运行重叠） ----
    HANDLE mutex = CreateMutexW(NULL, TRUE, L"Local\\my_script_single");
    if (mutex == NULL || GetLastError() == ERROR_ALREADY_EXISTS) {
        logger::raw("已有 my_script 实例正在运行，本次退出。");
        return 2;
    }
    SetConsoleCtrlHandler(ctrl_handler, TRUE);

    // ---- 模拟器查找/启动 ----
    LdPlayer ld;
    if (!ld.init(settings_ini, opt.ld, opt.index, err)) {
        logger::error("%s", err.c_str());
        return 1;
    }
    if (!ld.ensure_running(!opt.no_launch)) {
        if (opt.no_launch) logger::error("模拟器未运行 (--no-launch)");
        return 1;
    }

    std::wstring adb_path = opt.adb.empty() ? ld.adb_path() : opt.adb;
    if (!util::file_exists(adb_path)) {
        logger::error("未找到 adb.exe: %s (可用 --adb 指定)", util::wide_to_utf8(adb_path).c_str());
        return 1;
    }
    std::string serial = opt.serial.empty() ? ld.serial() : opt.serial;
    Adb adb(adb_path, serial);
    if (!wait_adb_ready(ld, adb)) {
        logger::error("ADB 连接失败 (serial=%s)", serial.c_str());
        logger::raw("提示: 若模拟器开机进度条一直为 0，请先手动打开模拟器，"
                    "待进入桌面后再运行本程序 (可加 --no-launch)");
        return 1;
    }
    int sw = 0, sh = 0;
    adb.res(sw, sh);
    logger::info("设备就绪: %s %dx%d", serial.c_str(), sw, sh);

    // ---- 模式：cap / ocr / dry-run / 完整运行 ----
    int result = 0;
    if (opt.cap_mode) {
        std::vector<unsigned char> png;
        if (!adb.cap(png)) result = 1;
        else {
            std::wstring file = opt.cap_file;
            if (file.empty()) {
                file = dir + L"\\screenshots\\cap_" + util::utf8_to_wide(util::now_stamp()) +
                       L".png";
            }
            util::ensure_dir(file.substr(0, file.find_last_of(L"\\/")));
            if (util::write_file(file, std::string(png.begin(), png.end()))) {
                logger::info("截图已保存: %s", util::wide_to_utf8(file).c_str());
            } else {
                logger::error("截图保存失败: %s", util::wide_to_utf8(file).c_str());
                result = 1;
            }
        }
    } else if (opt.ocr_mode || opt.dry_run) {
        OcrEngine ocr;
        std::string oerr;
        if (!load_ocr(dir, settings_ini, opt.keys, ocr, oerr)) {
            logger::error("%s", oerr.c_str());
            result = 1;
        } else {
            logger::info("OCR 模型加载成功 (字典 %d 字)", (int)ocr.char_count());
            if (opt.ocr_mode) {
                std::vector<unsigned char> png;
                if (!adb.cap(png)) result = 1;
                else print_ocr_results(ocr, png.data(), png.size());
            }
        }
    } else {
        // ---- 完整运行 ----
        util::Ini ini = util::read_ini(settings_ini);
        bool quit_after = ini["run"]["quit_after"] != "false" && ini["run"]["quit_after"] != "0";
        if (opt.keep) quit_after = false;

        OcrEngine ocr;
        std::string oerr;
        if (!load_ocr(dir, settings_ini, opt.keys, ocr, oerr)) {
            logger::error("%s", oerr.c_str());
            result = 1;
        } else {
            logger::info("开始执行 my_script 流程...");
            FlowResult fr = kFlowRestart;
            for (int attempt = 1; attempt <= max_retries && !g_abort; attempt++) {
                if (attempt > 1) {
                    logger::info("第 %d/%d 次尝试：重启模拟器后从头重跑 12 步", attempt,
                                 max_retries);
                    ld.force_reset();
                    util::sleep_ms(8000);
                    if (!ld.launch()) {
                        logger::error("模拟器重启失败");
                        break;
                    }
                    if (!wait_adb_ready(ld, adb)) {
                        logger::error("重启后 ADB 未就绪");
                        break;
                    }
                    logger::info("模拟器已重启，重新执行 12 步流程");
                }
                fr = run_flow(adb, ocr);
                if (fr != kFlowRestart) break;
            }
            if (g_abort) {
                logger::raw("已收到中断，流程停止。");
                result = 130;
            } else if (fr == kFlowOk) {
                logger::info("流程执行完成");
                result = 0;
            } else if (fr == kFlowRestart) {
                logger::error("已重试 %d 次仍未成功，流程失败", max_retries);
                result = 1;
            } else {
                logger::error("流程执行失败");
                result = 1;
            }
        }

        // ---- 收尾：跑完退出模拟器 ----
        if (quit_after) {
            ld.quit();
        }
    }

    CloseHandle(mutex);
    return result;
}
