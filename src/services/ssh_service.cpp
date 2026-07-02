#include "ssh_service.h"
#include <libssh2.h>
#include <iostream>
#include <sstream>
#include "../utils/string_utils.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

SshService::SshService() = default;

SshService::~SshService() {
    disconnect();
}

int SshService::tcpConnect(const std::string& ip, int port) {
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));

#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        m_last_error = "Winsock 初始化失败";
        return -1;
    }
#endif

    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) <= 0) {
        m_last_error = "无效的 IP 地址: " + ip;
        return -1;
    }

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        m_last_error = "创建 Socket 失败";
        return -1;
    }

    if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
#ifdef _WIN32
        m_last_error = "TCP 连接失败: " + std::to_string(WSAGetLastError());
        closesocket(sock);
#else
        m_last_error = "TCP 连接失败: " + std::string(strerror(errno));
        close(sock);
#endif
        return -1;
    }

    return static_cast<int>(sock);
}

void SshService::tcpClose() {
    if (m_sock >= 0) {
#ifdef _WIN32
        closesocket(m_sock);
        WSACleanup();
#else
        close(m_sock);
#endif
        m_sock = -1;
    }
}

void* SshService::sshInitSession(int sock) {
    LIBSSH2_SESSION* session = libssh2_session_init_ex(nullptr, nullptr, nullptr, nullptr);
    if (!session) {
        m_last_error = "初始化 SSH 会话失败";
        return nullptr;
    }

    if (libssh2_session_handshake(session, sock) != 0) {
        m_last_error = "SSH 握手失败";
        libssh2_session_free(session);
        return nullptr;
    }

    return session;
}

bool SshService::sshAuthPassword(void* session, const std::string& username, const std::string& password) {
    if (libssh2_userauth_password(static_cast<LIBSSH2_SESSION*>(session), username.c_str(), password.c_str()) != 0) {
        char* error_desc = nullptr;
        int error_len = 0;
        libssh2_session_last_error(static_cast<LIBSSH2_SESSION*>(session), &error_desc, &error_len, 0);
        m_last_error = "SSH 认证失败: " + std::string(error_desc ? error_desc : "未知错误");
        return false;
    }
    return true;
}

std::string SshService::sshExecCommand(void* session, const std::string& command) {
    LIBSSH2_CHANNEL* channel = libssh2_channel_open_session(static_cast<LIBSSH2_SESSION*>(session));
    if (!channel) {
        m_last_error = "无法打开远程命令执行通道";
        return "";
    }

    if (libssh2_channel_exec(channel, command.c_str()) != 0) {
        m_last_error = "远程命令执行失败: " + command;
        libssh2_channel_close(channel);
        libssh2_channel_free(channel);
        return "";
    }

    std::string output;
    char buffer[4096];
    ssize_t bytes_read;

    while ((bytes_read = libssh2_channel_read(channel, buffer, sizeof(buffer))) > 0) {
        output.append(buffer, static_cast<size_t>(bytes_read));
    }

    libssh2_channel_close(channel);
    libssh2_channel_free(channel);
    return output;
}

bool SshService::connectTo(const SshConfig& config) {
    if (m_connected) disconnect();

    m_sock = tcpConnect(config.host, config.port);
    if (m_sock < 0) return false;

    m_session = sshInitSession(m_sock);
    if (!m_session) {
        tcpClose();
        return false;
    }

    if (!sshAuthPassword(m_session, config.username, config.password)) {
        libssh2_session_free(static_cast<LIBSSH2_SESSION*>(m_session));
        m_session = nullptr;
        tcpClose();
        return false;
    }

    m_connected = true;
    return true;
}

void SshService::disconnect() {
    if (m_session) {
        libssh2_session_free(static_cast<LIBSSH2_SESSION*>(m_session));
        m_session = nullptr;
    }
    tcpClose();
    m_connected = false;
}

std::string SshService::execCommand(const std::string& command) {
    if (!m_connected || !m_session) {
        m_last_error = "未连接";
        return "";
    }
    return sshExecCommand(m_session, command);
}

std::vector<GpuInfo> SshService::queryGpuInfo() {
    std::string output = execCommand("nvidia-smi");
    if (output.empty()) return {};

    return NvidiaSmiParser::parseAuto(output);
}
