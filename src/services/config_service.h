#pragma once
#include <string>
#include "ssh_service.h"

/**
 * @brief 应用配置
 * 持久化存储在 exe 同目录的 config.json 中
 */
struct AppConfig {
    // SSH 连接
    std::string host;
    int port = 22;
    std::string username;
    std::string password;

    // 监控设置
    double interval = 1.0;  // 刷新间隔（秒）
};

/**
 * @brief 配置服务
 * 负责 JSON 配置文件的读写
 */
class ConfigService {
public:
    /**
     * @brief 加载配置文件
     * @param exeDir 可执行文件所在目录
     * @return 配置对象（文件不存在则返回默认值）
     */
    static AppConfig load(const std::string& exeDir);

    /**
     * @brief 保存配置到文件
     */
    static bool save(const std::string& exeDir, const AppConfig& config);

    /**
     * @brief 获取配置文件路径
     */
    static std::string configPath(const std::string& exeDir);

    /**
     * @brief 合并配置：命令行参数覆盖配置文件
     * 如果命令行参数为空，则使用配置文件中的值
     */
    static SshConfig merge(const SshConfig& cli, const AppConfig& file);
};
