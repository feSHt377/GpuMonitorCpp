#pragma once
#include <string>
#include <vector>
#include "../models/gpu_info.h"

/**
 * @brief SSH 连接配置
 */
struct SshConfig {
    std::string host;
    int port = 22;
    std::string username;
    std::string password;
};

/**
 * @brief SSH 服务类
 * 封装 libssh2 连接、认证、命令执行等功能
 */
class SshService {
public:
    SshService();
    ~SshService();

    // 禁止拷贝
    SshService(const SshService&) = delete;
    SshService& operator=(const SshService&) = delete;

    /**
     * @brief 连接到远程主机
     * @return 成功返回 true
     */
    bool connectTo(const SshConfig& config);

    /**
     * @brief 断开连接
     */
    void disconnect();

    /**
     * @brief 执行远程命令
     * @return 命令输出
     */
    std::string execCommand(const std::string& command);

    /**
     * @brief 获取远程 GPU 信息
     * @return 解析后的 GPU 信息列表
     */
    std::vector<GpuInfo> queryGpuInfo();

    /**
     * @brief 检查是否已连接
     */
    bool isConnected() const { return m_connected; }

    /**
     * @brief 获取最后错误信息
     */
    std::string lastError() const { return m_last_error; }

private:
    int m_sock = -1;
    void* m_session = nullptr;
    bool m_connected = false;
    std::string m_last_error;

    int tcpConnect(const std::string& ip, int port);
    void tcpClose();
    void* sshInitSession(int sock);
    bool sshAuthPassword(void* session, const std::string& username, const std::string& password);
    std::string sshExecCommand(void* session, const std::string& command);
};
