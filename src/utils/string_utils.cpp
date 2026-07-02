#include "string_utils.h"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <regex>
#include <iostream>

namespace {

// ============================================================
// 工具函数
// ============================================================

std::string trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

/**
 * @brief 按分隔符分割字符串（保留空 token）
 */
std::vector<std::string> splitKeepEmpty(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    while (std::getline(ss, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

/**
 * @brief 从字符串中提取所有数字
 */
uint64_t extractNumber(const std::string& str) {
    std::string digits;
    for (char c : str) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            digits.push_back(c);
        }
    }
    return digits.empty() ? 0 : std::stoull(digits);
}

// ============================================================
// 表格格式解析 (nvidia-smi 默认输出)
// 使用 regex 匹配，更健壮
// ============================================================

std::vector<GpuInfo> parseTableOutputImpl(const std::string& output) {
    std::vector<GpuInfo> gpu_list;
    
    // 按行分割
    std::vector<std::string> lines;
    std::stringstream ss(output);
    std::string line;
    while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    
    // ---- 提取头部信息 ----
    std::string driver_version, cuda_version, timestamp;
    
    for (const auto& l : lines) {
        // 时间戳: "Thu Jul  2 19:46:27 2026"
        static const std::regex timestamp_re(R"((\w{3}\s+\w{3}\s+\d{1,2}\s+\d{2}:\d{2}:\d{2}\s+\d{4}))");
        std::smatch tm;
        if (std::regex_search(l, tm, timestamp_re)) {
            timestamp = tm[1].str();
        }
        
        // NVIDIA-SMI 行
        if (l.find("NVIDIA-SMI") != std::string::npos) {
            auto drv_pos = l.find("Driver Version:");
            auto cuda_pos = l.find("CUDA Version:");
            if (drv_pos != std::string::npos && cuda_pos != std::string::npos) {
                driver_version = trim(l.substr(drv_pos + 15, cuda_pos - drv_pos - 15));
                cuda_version = trim(l.substr(cuda_pos + 13));
            }
        }
    }
    
    // ---- 查找 GPU 数据行 ----
    // GPU 信息行格式:
    // "|   0  NVIDIA GeForce RTX 4090        Off |   00000000:01:00.0  On |                  Off |"
    // "| 36%   46C    P8             12W /  450W |   41566MiB /  49140MiB |      0%      Default |"
    
    // 正则: 匹配 GPU 名称行
    // |   <id>  <name>        <persist> |   <bus_id>  <disp> |                  <ecc> |
    static const std::regex gpu_name_re(
        R"(\|\s+(\d+)\s+(NVIDIA\s+\S+.*?)\s+(On|Off)\s*\|\s*([0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+\.[0-9A-Fa-f]+)\s+(On|Off)\s*\|\s*(On|Off)\s*\|)");
    
    // 正则: 匹配 GPU 数据行
    // | <fan>%   <temp>C    <pstate>             <power>W /  <cap>W |   <mem_used>MiB /  <mem_total>MiB |      <util>%      <compute> |
    static const std::regex gpu_stats_re(
        R"(\|\s*(\d+)%\s+(\d+)C\s+(P\d+)\s+(\d+)W\s*/\s*(\d+)W\s*\|\s*(\d+)MiB\s*/\s*(\d+)MiB\s*\|\s*(\d+)%)");
    
    struct GpuRowPair {
        int name_row;
        int stats_row;
    };
    
    std::vector<GpuRowPair> gpu_rows;
    
    for (size_t i = 0; i + 1 < lines.size(); i++) {
        std::smatch name_match;
        std::smatch stats_match;
        
        if (std::regex_search(lines[i], name_match, gpu_name_re) &&
            std::regex_search(lines[i + 1], stats_match, gpu_stats_re)) {
            gpu_rows.push_back({static_cast<int>(i), static_cast<int>(i + 1)});
        }
    }
    
    // ---- 解析每个 GPU ----
    for (const auto& row : gpu_rows) {
        GpuInfo info{};
        
        // 解析名称行
        std::smatch name_match;
        if (std::regex_search(lines[row.name_row], name_match, gpu_name_re)) {
            info.gpu_id = static_cast<uint32_t>(std::stoi(name_match[1].str()));
            info.gpu_name = trim(name_match[2].str());
            info.persistence_mode = (name_match[3].str() == "On");
            
            // 解析 Bus ID
            std::string bus_id = name_match[4].str();
            auto bus_parts = splitKeepEmpty(bus_id, ':');
            if (bus_parts.size() >= 3) {
                info.bus_id_domain = static_cast<uint32_t>(std::stoul(bus_parts[0], nullptr, 16));
                auto dev_func = splitKeepEmpty(bus_parts[2], '.');
                if (!dev_func.empty()) {
                    info.bus_id_device = static_cast<uint32_t>(std::stoul(dev_func[0], nullptr, 16));
                }
            }
            
            info.display_active = (name_match[5].str() == "On");
            info.ecc_errors = (name_match[6].str() == "On");
        }
        
        // 解析数据行
        std::smatch stats_match;
        if (std::regex_search(lines[row.stats_row], stats_match, gpu_stats_re)) {
            info.fan_speed_percent = static_cast<uint32_t>(std::stoi(stats_match[1].str()));
            info.temperature_celsius = static_cast<uint32_t>(std::stoi(stats_match[2].str()));
            info.performance_state = stats_match[3].str();
            info.power_usage_watts = static_cast<uint32_t>(std::stoi(stats_match[4].str()));
            info.power_cap_watts = static_cast<uint32_t>(std::stoi(stats_match[5].str()));
            info.memory_used_mb = std::stoull(stats_match[6].str());
            info.memory_total_mb = std::stoull(stats_match[7].str());
            info.gpu_utilization_percent = static_cast<uint32_t>(std::stoi(stats_match[8].str()));
        }
        
        // 设置元数据
        info.driver_version = driver_version;
        info.cuda_version = cuda_version;
        info.query_timestamp = timestamp;
        
        gpu_list.push_back(info);
    }
    
    // ---- 解析进程信息 ----
    int process_header_line = -1;
    for (int i = 0; i < static_cast<int>(lines.size()); i++) {
        if (lines[i].find("Processes:") != std::string::npos) {
            process_header_line = i;
            break;
        }
    }
    
    if (process_header_line >= 0) {
        // 进程数据行格式:
        // "|    0   N/A  N/A          393733    C+G   pavucontrol                              16MiB |"
        static const std::regex proc_re(
            R"(\|\s*(\d+)\s+N/A\s+N/A\s+(\d+)\s+([A-Z+]+)\s+(.+?)\s+(\d+)MiB\s*\|)");
        
        for (int i = process_header_line + 1; i < static_cast<int>(lines.size()); i++) {
            std::smatch m;
            if (std::regex_search(lines[i], m, proc_re)) {
                GpuProcessInfo proc;
                proc.gpu_id = static_cast<uint32_t>(std::stoi(m[1].str()));
                proc.pid = static_cast<uint32_t>(std::stoi(m[2].str()));
                proc.type = m[3].str();
                proc.process_name = trim(m[4].str());
                proc.gpu_memory_mb = std::stoull(m[5].str());
                
                for (auto& gpu : gpu_list) {
                    if (gpu.gpu_id == proc.gpu_id) {
                        gpu.processes.push_back(proc);
                        break;
                    }
                }
            }
        }
    }
    
    return gpu_list;
}

// ============================================================
// CSV 格式解析 (nvidia-smi --query-gpu=... --format=csv)
// ============================================================

std::vector<GpuInfo> parseCsvOutputImpl(const std::string& output) {
    std::vector<GpuInfo> gpu_list;
    
    std::vector<std::string> lines;
    std::stringstream ss(output);
    std::string line;
    while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t = trim(line);
        if (!t.empty()) lines.push_back(t);
    }
    
    if (lines.size() < 2) return gpu_list;
    
    // 解析 CSV (处理引号内的逗号)
    auto parseCsvLine = [](const std::string& line) -> std::vector<std::string> {
        std::vector<std::string> fields;
        std::string field;
        bool in_quotes = false;
        for (size_t i = 0; i < line.size(); i++) {
            char c = line[i];
            if (c == '"') {
                in_quotes = !in_quotes;
            } else if (c == ',' && !in_quotes) {
                fields.push_back(trim(field));
                field.clear();
            } else {
                field.push_back(c);
            }
        }
        fields.push_back(trim(field));
        return fields;
    };
    
    auto headers = parseCsvLine(lines[0]);
    
    for (size_t i = 1; i < lines.size(); i++) {
        GpuInfo info{};
        auto values = parseCsvLine(lines[i]);
        
        for (size_t j = 0; j < headers.size() && j < values.size(); j++) {
            const auto& h = headers[j];
            const auto& v = values[j];
            
            if (h == "index") info.gpu_id = static_cast<uint32_t>(extractNumber(v));
            else if (h == "name") info.gpu_name = v;
            else if (h == "temperature.gpu") info.temperature_celsius = static_cast<uint32_t>(extractNumber(v));
            else if (h == "fan.speed") info.fan_speed_percent = static_cast<uint32_t>(extractNumber(v));
            else if (h == "utilization.gpu") info.gpu_utilization_percent = static_cast<uint32_t>(extractNumber(v));
            else if (h == "utilization.memory") info.memory_utilization_percent = static_cast<uint32_t>(extractNumber(v));
            else if (h == "memory.used") info.memory_used_mb = extractNumber(v);
            else if (h == "memory.total") info.memory_total_mb = extractNumber(v);
            else if (h == "power.draw") info.power_usage_watts = static_cast<uint32_t>(extractNumber(v));
            else if (h == "power.limit") info.power_cap_watts = static_cast<uint32_t>(extractNumber(v));
            else if (h == "pstate") info.performance_state = v;
            else if (h == "clocks.current.graphics") info.gpu_clock_mhz = static_cast<uint32_t>(extractNumber(v));
            else if (h == "clocks.current.memory") info.memory_clock_mhz = static_cast<uint32_t>(extractNumber(v));
            else if (h == "driver_version") info.driver_version = v;
            else if (h == "cuda_version") info.cuda_version = v;
        }
        
        gpu_list.push_back(info);
    }
    
    return gpu_list;
}

} // anonymous namespace

// ============================================================
// 公开 API
// ============================================================

namespace NvidiaSmiParser {

std::vector<GpuInfo> parseTableOutput(const std::string& output) {
    return parseTableOutputImpl(output);
}

std::vector<GpuInfo> parseCsvOutput(const std::string& output) {
    return parseCsvOutputImpl(output);
}

std::vector<GpuInfo> parseAuto(const std::string& output) {
    // 检测格式
    if (output.find("index,") != std::string::npos || 
        output.find("name,") != std::string::npos ||
        output.find("temperature.gpu,") != std::string::npos) {
        return parseCsvOutput(output);
    }
    return parseTableOutput(output);
}

} // namespace NvidiaSmiParser
