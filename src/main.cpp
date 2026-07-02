#include <iostream>   // 标准输入输出流（cout, cerr）
#include <string>     // 字符串处理
#include <vector>     // 动态数组（当前未使用，但常用于存储多个 GPU 信息等）
#include <libssh2.h>  // libssh2 核心头文件，提供 SSH 连接、认证、命令执行等功能
#include "utils/string_utils.h"  // nvidia-smi 输出解析器
#include "models/gpu_info.h"     // GPU 数据模型

#ifdef _WIN32
// 先定义这个宏，避免 windows.h 包含不必要的头文件，防止和 winsock2.h 冲突
#define WIN32_LEAN_AND_MEAN
#include <windows.h>    // 提供 SetConsoleOutputCP 等控制台 API
// Windows 平台特有的网络编程头文件
#include <winsock2.h>     // Windows Socket API
#include <ws2tcpip.h>     // 提供 inet_pton 等现代 IP 地址处理函数
#pragma comment(lib, "ws2_32.lib") // 链接 Windows Socket 库（ws2_32.dll）
#else
// Linux/macOS 平台特有的网络编程头文件
#include <sys/socket.h>   // Socket 基础 API
#include <netinet/in.h>   // 网络数据结构（如 sockaddr_in）
#include <arpa/inet.h>    // IP 地址转换函数（如 inet_pton）
#include <unistd.h>       // 提供 close() 等标准 POSIX 函数
#endif

/**
 * @brief 建立 TCP 连接到远程主机
 * 
 * SSH 协议运行在 TCP 之上，所以第一步是建立普通的 TCP 连接。
 * 相当于在终端执行：nc <ip> <port>
 * 
 * @param ip 远程主机的 IPv4 地址（如 "192.168.1.100"）
 * @param port SSH 服务监听的端口号（默认通常是 22）
 * @return 成功返回 socket 文件描述符（正整数），失败返回 -1
 */
static int tcp_connect(const std::string& ip, int port) {
    // 定义并初始化 IPv4 地址结构体
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));      // 清零，避免未初始化字段导致意外行为
    addr.sin_family = AF_INET;           // 指定地址族为 IPv4
    addr.sin_port = htons(static_cast<uint16_t>(port)); // 端口号需转换为网络字节序（大端）

#ifdef _WIN32
    // Windows 使用 Socket 前必须先初始化 Winsock 库
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[错误] Winsock 初始化失败，错误码: " << GetLastError() << std::endl;
        return -1;
    }
#endif

    // 将点分十进制 IP 字符串（如 "192.168.1.1"）转换为二进制网络格式
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) <= 0) {
        std::cerr << "[错误] 无效的 IP 地址格式: " << ip << std::endl;
        return -1;
    }

    // 创建 TCP Socket（AF_INET=IPv4, SOCK_STREAM=TCP, IPPROTO_TCP=TCP协议）
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        std::cerr << "[错误] 创建 Socket 失败" << std::endl;
        return -1;
    }

    // 发起 TCP 三次握手连接
    if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
#ifdef _WIN32
        std::cerr << "[错误] TCP 连接失败，错误码: " << WSAGetLastError() << std::endl;
        closesocket(sock);  // Windows 关闭 Socket
#else
        std::cerr << "[错误] TCP 连接失败: " << strerror(errno) << std::endl;
        close(sock);        // Linux/macOS 关闭 Socket
#endif
        return -1;
    }

    std::cout << "[信息] TCP 连接成功: " << ip << ":" << port << std::endl;
    // 将 SOCKET 类型安全转换为 int 返回（libssh2 在 Windows 上也接受 int 类型的 socket）
    return static_cast<int>(sock);
}

/**
 * @brief 关闭 TCP 连接并释放资源
 * 
 * SSH 会话结束或发生错误时调用，防止资源泄漏。
 */
static void tcp_close(int sock) {
#ifdef _WIN32
    closesocket(sock);   // Windows 关闭 Socket
    WSACleanup();        // Windows 清理 Winsock 环境（每个进程只需调用一次）
#else
    close(sock);         // Linux/macOS 关闭文件描述符
#endif
}

/**
 * @brief 初始化 SSH 会话并完成 SSH 握手
 * 
 * TCP 连接建立后，需要协商 SSH 版本、加密算法、密钥交换等。
 * 这一步完成后，通信通道被加密，但尚未进行用户身份认证。
 * 
 * @param sock 已建立 TCP 连接的 socket 描述符
 * @return 成功返回 LIBSSH2_SESSION 指针（后续所有 SSH 操作都依赖此指针），失败返回 nullptr
 */
static LIBSSH2_SESSION* ssh_init_session(int sock) {
    // 初始化 libssh2 会话上下文
    // _ex 版本允许自定义随机数、密码学回调等，传 nullptr 使用默认实现
    LIBSSH2_SESSION* session = libssh2_session_init_ex(nullptr, nullptr, nullptr, nullptr);
    if (!session) {
        std::cerr << "[错误] 初始化 SSH 会话失败（内存不足或库状态异常）" << std::endl;
        return nullptr;
    }

    // 执行 SSH 握手协议（Key Exchange）
    // 此函数会阻塞直到握手完成或超时/出错
    if (libssh2_session_handshake(session, sock) != 0) {
        std::cerr << "[错误] SSH 握手失败（可能是协议不兼容或远程主机拒绝连接）" << std::endl;
        libssh2_session_free(session);  // 握手失败需释放会话内存
        return nullptr;
    }

    std::cout << "[信息] SSH 握手完成，加密通道已建立" << std::endl;
    return session;
}

/**
 * @brief 使用用户名和密码进行 SSH 身份认证
 * 
 * 握手完成后，SSH 服务器要求客户端证明身份。
 * 常见方式有：密码认证、公钥认证、键盘交互认证等。
 * 这里使用最简单的密码认证。
 * 
 * @param session 已握手的 SSH 会话指针
 * @param username 登录用户名（如 "root" 或 "ubuntu"）
 * @param password 对应用户的登录密码
 * @return 认证成功返回 0，失败返回 -1
 */
static int ssh_auth_password(LIBSSH2_SESSION* session, const std::string& username, const std::string& password) {
    // 调用 libssh2 密码认证 API
    int auth_status = libssh2_userauth_password(session, username.c_str(), password.c_str());
    
    if (auth_status != 0) {
        // 认证失败：获取服务器返回的具体错误信息
        char* error_desc = nullptr;
        int error_len = 0;
        // libssh2_session_last_error 会填充 error_desc 指向的错误描述字符串
        libssh2_session_last_error(session, &error_desc, &error_len, 0);
        
        std::cerr << "[错误] SSH 认证失败: " 
                  << (error_desc ? error_desc : "未知错误") << std::endl;
        return -1;
    }

    std::cout << "[信息] SSH 认证成功，已登录用户: " << username << std::endl;
    return 0;
}

/**
 * @brief 通过 SSH 通道在远程主机执行命令，并捕获标准输出
 * 
 * 类似于 `ssh user@host "command"`，但通过已建立的会话复用连接。
 * 命令的标准输出（stdout）和标准错误（stderr）会混合返回。
 * 
 * @param session 已认证的 SSH 会话指针
 * @param command 要执行的 Shell 命令字符串（如 "nvidia-smi", "uname -a"）
 * @return 命令的输出内容（字符串），执行失败或无输出返回空字符串
 */
static std::string ssh_exec_command(LIBSSH2_SESSION* session, const std::string& command) {
    // 打开一个 SSH 通道（Channel），相当于在远程打开一个虚拟终端
    LIBSSH2_CHANNEL* channel = libssh2_channel_open_session(session);
    if (!channel) {
        std::cerr << "[错误] 无法打开远程命令执行通道" << std::endl;
        return "";
    }

    // 在通道中执行指定命令
    if (libssh2_channel_exec(channel, command.c_str()) != 0) {
        std::cerr << "[错误] 远程命令执行失败: " << command << std::endl;
        libssh2_channel_close(channel);  // 关闭通道
        libssh2_channel_free(channel);   // 释放通道内存
        return "";
    }

    // 读取命令输出
    std::string output;
    char buffer[4096];       // 4KB 读取缓冲区
    ssize_t bytes_read;      // 实际读取的字节数

    // 循环读取直到命令执行完毕（通道无更多数据可读）
    while ((bytes_read = libssh2_channel_read(channel, buffer, sizeof(buffer))) > 0) {
        output.append(buffer, static_cast<size_t>(bytes_read));
    }

    // 清理通道资源
    libssh2_channel_close(channel);
    libssh2_channel_free(channel);
    
    return output;
}

/**
 * @brief 打印程序使用说明
 */
static void print_usage(const char* program_name) {
    std::cout << "用法: " << program_name << " <主机IP> <端口> <用户名> <密码>" << std::endl;
    std::cout << "示例: " << program_name << " 192.168.1.100 22 root yourpassword" << std::endl;
}

/**
 * @brief 程序入口点
 * 
 * 执行流程：
 * 1. 解析命令行参数
 * 2. 建立 TCP 连接
 * 3. SSH 握手（建立加密通道）
 * 4. 密码认证
 * 5. 执行远程命令并打印结果
 * 6. 释放所有资源
 */
int main(int argc, char* argv[]) {
    // Windows 终端默认使用 GBK 编码，但程序输出是 UTF-8，需要切换终端编码
#ifdef _WIN32
    SetConsoleOutputCP(65001);  // 设置控制台输出编码为 UTF-8
    SetConsoleCP(65001);        // 设置控制台输入编码为 UTF-8
#endif

    // 检查参数个数：程序名 + 4个参数 = 5
    if (argc != 5) {
        print_usage(argv[0]);
        return 1;  // 参数错误，非零退出码表示异常
    }

    // 提取命令行参数
    std::string host     = argv[1];      // 远程主机 IP
    int port             = std::stoi(argv[2]); // SSH 端口（字符串转整数）
    std::string username = argv[3];      // 用户名
    std::string password = argv[4];      // 密码

    // 打印程序启动横幅
    std::cout << "========================================" << std::endl;
    std::cout << "  GpuMonitorCpp - SSH 连接测试程序" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "[信息] 正在连接 " << host << ":" << port << " 用户: " << username << " ..." << std::endl;

    // ================= 第一步：建立 TCP 连接 =================
    int sock = tcp_connect(host, port);
    if (sock < 0) {
        std::cerr << "[致命] TCP 连接失败，程序退出" << std::endl;
        return 1;
    }

    // ================= 第二步：SSH 握手 =================
    LIBSSH2_SESSION* session = ssh_init_session(sock);
    if (!session) {
        std::cerr << "[致命] SSH 握手失败，程序退出" << std::endl;
        tcp_close(sock);  // 清理 TCP 连接
        return 1;
    }

    // ================= 第三步：密码认证 =================
    if (ssh_auth_password(session, username, password) != 0) {
        std::cerr << "[致命] SSH 认证失败，程序退出" << std::endl;
        libssh2_session_free(session);  // 清理 SSH 会话
        tcp_close(sock);               // 清理 TCP 连接
        return 1;
    }

    // ================= 第四步：执行远程测试命令 =================
    std::cout << "\n[信息] 正在执行远程测试命令: nvidia-smi" << std::endl;
    std::string result = ssh_exec_command(session, "nvidia-smi");
    
    if (!result.empty()) {
        std::cout << "[成功] 命令执行成功，原始输出如下:" << std::endl;
        std::cout << "----------------------------------------" << std::endl;
        std::cout << result;
        std::cout << "----------------------------------------" << std::endl;
        
        // 解析 nvidia-smi 输出
        std::cout << "\n[信息] 正在解析 GPU 数据..." << std::endl;
        auto gpu_list = NvidiaSmiParser::parseAuto(result);
        
        if (!gpu_list.empty()) {
            std::cout << "[成功] 解析到 " << gpu_list.size() << " 个 GPU 的信息" << std::endl;
            
            for (const auto& gpu : gpu_list) {
                std::cout << "\n========== GPU " << gpu.gpu_id << " ==========" << std::endl;
                std::cout << "  名称:           " << gpu.gpu_name << std::endl;
                std::cout << "  驱动版本:       " << gpu.driver_version << std::endl;
                std::cout << "  CUDA 版本:      " << gpu.cuda_version << std::endl;
                std::cout << "  查询时间:       " << gpu.query_timestamp << std::endl;
                std::cout << "\n  --- 性能指标 ---" << std::endl;
                std::cout << "  核心温度:       " << gpu.temperature_celsius << "°C" << std::endl;
                std::cout << "  风扇转速:       " << gpu.fan_speed_percent << "%" << std::endl;
                std::cout << "  GPU 利用率:     " << gpu.gpu_utilization_percent << "%" << std::endl;
                std::cout << "  性能状态:       " << gpu.performance_state << std::endl;
                std::cout << "  当前功耗:       " << gpu.power_usage_watts << "W / " << gpu.power_cap_watts << "W" << std::endl;
                std::cout << "\n  --- 显存信息 ---" << std::endl;
                std::cout << "  显存占用:       " << gpu.memory_used_mb << "MB / " << gpu.memory_total_mb << "MB";
                if (gpu.memory_total_mb > 0) {
                    double pct = static_cast<double>(gpu.memory_used_mb) / gpu.memory_total_mb * 100.0;
                    std::cout << " (" << static_cast<int>(pct) << "%)";
                }
                std::cout << std::endl;
                
                // 进程信息
                if (!gpu.processes.empty()) {
                    std::cout << "\n  --- 占用进程 (" << gpu.processes.size() << " 个) ---" << std::endl;
                    for (const auto& proc : gpu.processes) {
                        std::cout << "    PID: " << proc.pid 
                                  << " | " << proc.process_name 
                                  << " | 显存: " << proc.gpu_memory_mb << "MB"
                                  << " | 类型: " << proc.type << std::endl;
                    }
                }
            }
        } else {
            std::cerr << "[警告] 未能解析 GPU 数据" << std::endl;
        }
    } else {
        std::cerr << "[警告] 命令执行无输出或失败" << std::endl;
    }

    // ================= 第五步：清理资源 =================
    libssh2_session_free(session);  // 释放 SSH 会话占用的内存
    tcp_close(sock);               // 关闭底层 TCP 连接

    std::cout << "\n[信息] 连接已正常关闭，程序退出" << std::endl;
    return 0;  // 零退出码表示正常结束
}
