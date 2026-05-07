#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <array>
#include <memory>
#include <sys/statvfs.h>
#include <unistd.h>

std::string execCommand(const char* cmd) {
    std::array<char, 128> buffer{};
    std::string result;

    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd, "r"), pclose);

    if (!pipe) {
        return "";
    }

    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }

    if (!result.empty() && result.back() == '\n') {
        result.pop_back();
    }

    return result;
}

double getCpuTemp() {
    std::ifstream file("/sys/class/thermal/thermal_zone0/temp");
    double tempMilli = 0;

    if (file >> tempMilli) {
        return tempMilli / 1000.0;
    }

    return -1.0;
}

double getCpuUsage() {
    static long long prevIdle = 0;
    static long long prevTotal = 0;

    std::ifstream file("/proc/stat");
    std::string cpu;
    long long user, nice, system, idle, iowait, irq, softirq, steal;

    file >> cpu >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal;

    long long idleAll = idle + iowait;
    long long nonIdle = user + nice + system + irq + softirq + steal;
    long long total = idleAll + nonIdle;

    long long totalDiff = total - prevTotal;
    long long idleDiff = idleAll - prevIdle;

    prevTotal = total;
    prevIdle = idleAll;

    if (totalDiff == 0) {
        return 0.0;
    }

    return (double)(totalDiff - idleDiff) * 100.0 / totalDiff;
}

double getRamUsage() {
    std::ifstream file("/proc/meminfo");
    std::string key;
    long long value;
    std::string unit;

    long long memTotal = 0;
    long long memAvailable = 0;

    while (file >> key >> value >> unit) {
        if (key == "MemTotal:") {
            memTotal = value;
        } else if (key == "MemAvailable:") {
            memAvailable = value;
        }
    }

    if (memTotal == 0) {
        return -1.0;
    }

    return (double)(memTotal - memAvailable) * 100.0 / memTotal;
}

double getDiskUsage(const char* path = "/") {
    struct statvfs stat{};

    if (statvfs(path, &stat) != 0) {
        return -1.0;
    }

    unsigned long total = stat.f_blocks;
    unsigned long free = stat.f_bfree;

    if (total == 0) {
        return -1.0;
    }

    return (double)(total - free) * 100.0 / total;
}

double getUptimeSeconds() {
    std::ifstream file("/proc/uptime");
    double uptime = 0;

    if (file >> uptime) {
        return uptime;
    }

    return -1.0;
}

std::string getIpAddress() {
    return execCommand("hostname -I | awk '{print $1}'");
}

std::string getWifiRssi(const std::string interface_name) {
    std::string cmd = "iw dev " + interface_name + " link | grep signal | awk '{print $2 \" \" $3}'";
    return execCommand(cmd.c_str());
}

std::string getThrottledStatus() {
    return execCommand("vcgencmd get_throttled 2>/dev/null");
}

int main() {
    // Primeira leitura da CPU é usada como referência
    getCpuUsage();
    sleep(1);

    double cpuTemp = getCpuTemp();
    double cpuUsage = getCpuUsage();
    double ramUsage = getRamUsage();
    double diskUsage = getDiskUsage("/");
    double uptime = getUptimeSeconds();

    std::string ip = getIpAddress();
    std::string wifiRssi = getWifiRssi("wlp0s20f3");
    std::string throttled = getThrottledStatus();

    std::cout << "{\n";
    std::cout << "  \"cpu_temp\": " << cpuTemp << ",\n";
    std::cout << "  \"cpu_usage\": " << cpuUsage << ",\n";
    std::cout << "  \"ram_usage\": " << ramUsage << ",\n";
    std::cout << "  \"disk_usage\": " << diskUsage << ",\n";
    std::cout << "  \"uptime_seconds\": " << uptime << ",\n";
    std::cout << "  \"ip\": \"" << ip << "\",\n";
    std::cout << "  \"wifi_rssi\": \"" << wifiRssi << "\",\n";
    std::cout << "  \"throttled\": \"" << throttled << "\"\n";
    std::cout << "}\n";

    return 0;
}