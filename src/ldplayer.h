#pragma once
// ldplayer.h — 雷电模拟器安装位置查找与实例管理
#include <string>
#include <vector>

class LdPlayer {
public:
    // 查找安装目录并读取 index：
    // 1) --ld 参数 2) settings.ini 3) 注册表 4) 常见路径/Program Files 5) 交互询问
    // 成功时把检测到的路径写回 settings.ini；失败返回 false 并填 err
    bool init(const std::wstring& settings_ini, const std::wstring& opt_ld, int opt_index,
              std::string& err);

    bool running();
    bool launch();          // 启动并等待就绪(30x1s)
    bool ensure_running(bool auto_launch);
    bool quit();            // 退出实例（等待虚拟机完全退出，最长 30s）
    bool force_reset();     // 强制重置卡死的实例：quit -> quitall -> taskkill，用于开机卡住时

    std::string serial();   // ldconsole adb get-serialno，失败回退 emulator-5554+2*index
    std::wstring adb_path() const { return _path + L"\\adb.exe"; }
    std::wstring path() const { return _path; }
    int index() const { return _index; }

private:
    bool detect_path(std::wstring& found, std::string& desc);
    bool valid_dir(const std::wstring& dir);
    std::string ldconsole(const std::vector<std::wstring>& args, int timeout_sec);

    std::wstring _path;
    int _index;
    std::wstring _settings_ini;
};
