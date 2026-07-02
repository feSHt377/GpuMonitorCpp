#include "config_service.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <filesystem>

using json = nlohmann::json;

std::string ConfigService::configPath(const std::string& exeDir) {
    return exeDir + "/config.json";
}

AppConfig ConfigService::load(const std::string& exeDir) {
    AppConfig config;
    std::string path = configPath(exeDir);

    std::ifstream file(path);
    if (!file.is_open()) {
        return config;
    }

    try {
        json data = json::parse(file);

        if (data.contains("host"))     config.host     = data["host"].get<std::string>();
        if (data.contains("port"))     config.port     = data["port"].get<int>();
        if (data.contains("username")) config.username = data["username"].get<std::string>();
        if (data.contains("password")) config.password = data["password"].get<std::string>();
        if (data.contains("interval")) config.interval = data["interval"].get<double>();

        std::cout << "[INFO] 配置文件已加载: " << path << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "[WARN] 配置文件解析失败: " << e.what() << std::endl;
    }

    return config;
}

bool ConfigService::save(const std::string& exeDir, const AppConfig& config) {
    std::string path = configPath(exeDir);

    try {
        json data;
        data["host"]     = config.host;
        data["port"]     = config.port;
        data["username"] = config.username;
        data["password"] = config.password;
        data["interval"] = config.interval;

        std::ofstream file(path);
        if (!file.is_open()) {
            std::cerr << "[WARN] 无法写入配置文件: " << path << std::endl;
            return false;
        }

        file << data.dump(2);
        std::cout << "[INFO] 配置已保存: " << path << std::endl;
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[WARN] 保存配置失败: " << e.what() << std::endl;
        return false;
    }
}

SshConfig ConfigService::merge(const SshConfig& cli, const AppConfig& file) {
    SshConfig result = cli;
    if (result.host.empty()) {
        result.host     = file.host;
        result.port     = file.port;
        result.username = file.username;
        result.password = file.password;
    }
    return result;
}
