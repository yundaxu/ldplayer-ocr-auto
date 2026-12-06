#pragma once
// adb.h — ADB 设备控制器（截屏/点击/应用启停）
#include <string>
#include <vector>

class Adb {
public:
    Adb(const std::wstring& adb_path, const std::string& serial);

    bool ok();                               // shell echo ok
    bool wait_ready(int seconds);            // 轮询等待 ADB 就绪（模拟器开机中）
    bool tap(int x, int y);                  // input tap
    bool start(const std::string& pkg);      // monkey 启动应用
    bool stop(const std::string& pkg);       // am force-stop
    bool cap(std::vector<unsigned char>& png);  // exec-out screencap -p
    bool res(int& w, int& h);                // wm size，默认 1080x1920

private:
    // 执行 ADB 文本命令（自动 3 次重试），out 为 stdout(UTF-8)
    bool run(const std::vector<std::string>& args, std::string& out, int timeout_sec);
    std::wstring _adb;
    std::string _serial;
};
