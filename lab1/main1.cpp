// OS-LaB : แสดงข้อมูลของระบบปฏิบัติการ
//  1. ชื่อ CPU
//  2. จำนวนหน่วยความจำ (RAM)
//  3. ชื่อและเวอร์ชันของระบบปฏิบัติการ
//  4. พื้นที่จัดเก็บข้อมูล (Disk)
//  5. Process ที่ทำงานอยู่ในระบบ
//
// Compile (Linux) : g++ -std=c++17 -O2 main1.cpp -o sysinfo
// Compile (Windows): g++ -std=c++17 -O2 main1.cpp -o sysinfo.exe
// Usage            : ./sysinfo [จำนวน process สูงสุดที่ต้องการแสดง]  (0 = ทั้งหมด)

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
    #include <windows.h>
    #include <tlhelp32.h>
#else
    #include <dirent.h>
    #include <sys/statvfs.h>
    #include <sys/sysinfo.h>
    #include <sys/utsname.h>
#endif

namespace {

struct ProcessInfo {
    unsigned long pid;
    std::string name;
};

// ตัดช่องว่าง/zero-width ออกจากข้อความที่อ่านจากไฟล์
std::string trim(const std::string& text) {
    const std::string spaces = " \t\r\n";
    const auto first = text.find_first_not_of(spaces);
    if (first == std::string::npos) return "";
    const auto last = text.find_last_not_of(spaces);
    return text.substr(first, last - first + 1);
}

// แปลงจำนวนไบต์ให้อ่านง่าย (KB / MB / GB / TB)
std::string formatBytes(unsigned long long bytes) {
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    const double tb = gb * 1024.0;
    std::ostringstream out;
    out << std::fixed << std::setprecision(2);
    if (bytes >= static_cast<unsigned long long>(tb))
        out << bytes / tb << " TB";
    else if (bytes >= static_cast<unsigned long long>(gb))
        out << bytes / gb << " GB";
    else if (bytes >= static_cast<unsigned long long>(mb))
        out << bytes / mb << " MB";
    else if (bytes >= static_cast<unsigned long long>(kb))
        out << bytes / kb << " KB";
    else
        out << bytes << " bytes";
    return out.str();
}

void printLine(const std::string& label, const std::string& value) {
    std::cout << std::left << std::setw(22) << label << ": " << value << '\n';
}

// ---------------------------------------------------------------- 1. CPU

std::string getCpuName() {
#if defined(_WIN32)
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                      "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                      0, KEY_READ, &key) == ERROR_SUCCESS) {
        char buffer[256] = {};
        DWORD size = sizeof(buffer);
        if (RegQueryValueExA(key, "ProcessorNameString", nullptr, nullptr,
                             reinterpret_cast<LPBYTE>(buffer), &size) == ERROR_SUCCESS) {
            RegCloseKey(key);
            return trim(buffer);
        }
        RegCloseKey(key);
    }
    return "Unknown CPU";
#else
    std::ifstream cpuinfo("/proc/cpuinfo");
    std::string line;
    while (std::getline(cpuinfo, line)) {
        const auto pos = line.find(':');
        if (pos == std::string::npos) continue;
        const std::string key = trim(line.substr(0, pos));
        if (key == "model name" || key == "Hardware" || key == "Processor") {
            const std::string value = trim(line.substr(pos + 1));
            if (!value.empty()) return value;
        }
    }
    utsname info{};
    if (uname(&info) == 0) return std::string("Unknown (") + info.machine + ")";
    return "Unknown CPU";
#endif
}

// --------------------------------------------------------------- 2. Memory

void showMemory() {
#if defined(_WIN32)
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) {
        printLine(" RAM ทั้งหมด", formatBytes(status.ullTotalPhys));
        printLine(" RAM ใช้ได้", formatBytes(status.ullAvailPhys));
        printLine(" การใช้งาน", std::to_string(status.dwMemoryLoad) + "%");
    } else {
        printLine(" RAM", "ไม่สามารถอ่านข้อมูลได้");
    }
#else
    struct sysinfo memInfo{};
    if (sysinfo(&memInfo) == 0) {
        const auto total = static_cast<unsigned long long>(memInfo.totalram) * memInfo.mem_unit;
        const auto freeMem = static_cast<unsigned long long>(memInfo.freeram) * memInfo.mem_unit;
        const auto used = total > freeMem ? total - freeMem : 0ULL;
        printLine(" RAM ทั้งหมด", formatBytes(total));
        printLine(" RAM ใช้ได้", formatBytes(freeMem));
        printLine(" RAM ที่ใช้ไป", formatBytes(used));
    } else {
        printLine(" RAM", "ไม่สามารถอ่านข้อมูลได้");
    }
#endif
}

// ------------------------------------------------------- 3. OS name/version

std::string getOsName() {
#if defined(_WIN32)
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                      "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                      0, KEY_READ, &key) == ERROR_SUCCESS) {
        auto readValue = [&](const char* name) {
            char buffer[256] = {};
            DWORD size = sizeof(buffer);
            if (RegQueryValueExA(key, name, nullptr, nullptr,
                                 reinterpret_cast<LPBYTE>(buffer), &size) == ERROR_SUCCESS)
                return trim(buffer);
            return std::string();
        };
        const std::string product = readValue("ProductName");
        const std::string version = readValue("DisplayVersion");
        const std::string build = readValue("CurrentBuild");
        RegCloseKey(key);
        std::string result = product.empty() ? "Windows" : product;
        if (!version.empty()) result += " " + version;
        if (!build.empty()) result += " (Build " + build + ")";
        return result;
    }
    return "Windows (ไม่ทราบเวอร์ชัน)";
#else
    std::string pretty;
    std::ifstream release("/etc/os-release");
    std::string line;
    while (std::getline(release, line)) {
        if (line.rfind("PRETTY_NAME=", 0) == 0) {
            pretty = trim(line.substr(std::string("PRETTY_NAME=").size()));
            if (pretty.size() >= 2 && pretty.front() == '"' && pretty.back() == '"')
                pretty = pretty.substr(1, pretty.size() - 2);
            break;
        }
    }
    utsname info{};
    const std::string kernel = (uname(&info) == 0)
                             ? std::string(info.sysname) + " " + info.release + " " + info.machine
                             : "Unknown kernel";
    return pretty.empty() ? kernel : pretty + " [Kernel: " + kernel + "]";
#endif
}

// --------------------------------------------------------------- 4. Storage

void showStorage() {
#if defined(_WIN32)
    ULARGE_INTEGER freeAvailable{}, total{}, totalFree{};
    if (GetDiskFreeSpaceExA(nullptr, &freeAvailable, &total, &totalFree)) {
        printLine(" Disk ทั้งหมด (C:)", formatBytes(total.QuadPart));
        printLine(" Disk ใช้ได้", formatBytes(freeAvailable.QuadPart));
        printLine(" Disk ที่ใช้ไป", formatBytes(total.QuadPart - totalFree.QuadPart));
    } else {
        printLine(" Disk", "ไม่สามารถอ่านข้อมูลได้");
    }
#else
    struct statvfs disk{};
    if (statvfs("/", &disk) == 0) {
        const auto blockSize = static_cast<unsigned long long>(disk.f_frsize);
        const auto total = static_cast<unsigned long long>(disk.f_blocks) * blockSize;
        const auto available = static_cast<unsigned long long>(disk.f_bavail) * blockSize;
        const auto used = total - static_cast<unsigned long long>(disk.f_bfree) * blockSize;
        printLine(" Disk ทั้งหมด (/)", formatBytes(total));
        printLine(" Disk ใช้ได้", formatBytes(available));
        printLine(" Disk ที่ใช้ไป", formatBytes(used));
    } else {
        printLine(" Disk", "ไม่สามารถอ่านข้อมูลได้");
    }
#endif
}

// ------------------------------------------------------------- 5. Processes

std::vector<ProcessInfo> getProcesses() {
    std::vector<ProcessInfo> processes;
#if defined(_WIN32)
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        if (Process32First(snapshot, &entry)) {
            do {
                processes.push_back({static_cast<unsigned long>(entry.th32ProcessID),
                                     entry.szExeFile});
            } while (Process32Next(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }
#else
    DIR* dir = opendir("/proc");
    if (dir != nullptr) {
        while (dirent* entry = readdir(dir)) {
            const std::string name = entry->d_name;
            if (name.empty() || !std::all_of(name.begin(), name.end(),
                                             [](unsigned char c) { return c >= '0' && c <= '9'; }))
                continue;

            std::ifstream comm("/proc/" + name + "/comm");
            std::string processName;
            std::getline(comm, processName);
            if (processName.empty()) processName = "<unknown>";
            processes.push_back({std::strtoul(name.c_str(), nullptr, 10), processName});
        }
        closedir(dir);
    }
#endif
    std::sort(processes.begin(), processes.end(),
              [](const ProcessInfo& a, const ProcessInfo& b) { return a.pid < b.pid; });
    return processes;
}

void showProcesses(std::size_t limit) {
    const auto processes = getProcesses();
    const std::size_t shown = (limit == 0 || limit > processes.size())
                            ? processes.size() : limit;

    printLine(" จำนวน Process ทั้งหมด", std::to_string(processes.size()));
    std::cout << "\n  " << std::left << std::setw(10) << "PID" << "Process Name\n";
    std::cout << "  " << std::string(60, '-') << '\n';
    for (std::size_t i = 0; i < shown; ++i)
        std::cout << "  " << std::left << std::setw(10) << processes[i].pid
                  << processes[i].name << '\n';
    if (shown < processes.size())
        std::cout << "  ... แสดง " << shown << " จาก " << processes.size()
                  << " process (ระบุจำนวนเป็น argument เพื่อดูเพิ่ม)\n";
}

} // namespace

int main(int argc, char* argv[]) {
    std::size_t limit = 0; // 0 = แสดงทั้งหมด
    if (argc > 1) {
        const long value = std::strtol(argv[1], nullptr, 10);
        if (value > 0) limit = static_cast<std::size_t>(value);
    }

    std::cout << "============================================================\n";
    std::cout << "            SYSTEM INFORMATION (OS-LaB)\n";
    std::cout << "============================================================\n\n";

    std::cout << "[1] CPU\n";
    printLine(" ชื่อ CPU", getCpuName());
    std::cout << '\n';

    std::cout << "[2] หน่วยความจำ (Memory)\n";
    showMemory();
    std::cout << '\n';

    std::cout << "[3] ระบบปฏิบัติการ (OS)\n";
    printLine(" ชื่อ / เวอร์ชัน", getOsName());
    std::cout << '\n';

    std::cout << "[4] พื้นที่จัดเก็บข้อมูล (Storage)\n";
    showStorage();
    std::cout << '\n';

    std::cout << "[5] Process ที่ทำงานอยู่ในระบบ\n";
    showProcesses(limit);

    std::cout << "\n============================================================\n";
    return 0;
}
