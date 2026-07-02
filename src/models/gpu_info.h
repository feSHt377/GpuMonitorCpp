#pragma once
#include <string>
#include <vector>
#include <cstdint>

/**
 * @brief GPU 进程信息
 * 记录占用 GPU 的进程及其显存使用情况
 */
struct GpuProcessInfo {
    uint32_t gpu_id;              // GPU ID
    uint32_t pid;                 // 进程 ID
    std::string process_name;     // 进程名称
    uint64_t gpu_memory_mb;       // 该进程占用的显存 (MB)
    std::string type;             // 进程类型: C=Compute, G=Graphics, C+G=计算+图形
};

/**
 * @brief GPU 核心信息结构体
 * 包含从 nvidia-smi 输出中解析出的所有核心监控数据
 */
struct GpuInfo {
    // === 基本信息 ===
    uint32_t gpu_id;                      // GPU ID (0, 1, 2...)
    std::string gpu_name;                 // GPU 名称 (如 "NVIDIA GeForce RTX 4090")
    bool persistence_mode;                // 持久化模式是否开启

    // === 硬件状态 ===
    uint32_t bus_id_device;               // 总线 ID 设备部分 (如 0x00)
    uint32_t bus_id_domain;               // 总线 ID 域部分
    bool display_active;                  // 是否连接显示器
    bool ecc_errors;                      // 是否有 ECC 错误

    // === 性能指标 ===
    uint32_t fan_speed_percent;           // 风扇转速 (%)
    uint32_t temperature_celsius;         // 核心温度 (°C)
    std::string performance_state;        // 性能状态 (P0-P12, P0=最高性能)
    uint32_t power_usage_watts;           // 当前功耗 (W)
    uint32_t power_cap_watts;            // 功耗上限 (W)
    uint32_t gpu_utilization_percent;     // GPU 利用率 (%)

    // === 显存信息 ===
    uint64_t memory_used_mb;              // 已用显存 (MB)
    uint64_t memory_total_mb;             // 总显存 (MB)
    uint32_t memory_utilization_percent;  // 显存利用率 (%)

    // === 时钟信息 (可选) ===
    uint32_t gpu_clock_mhz;              // GPU 核心时钟 (MHz)
    uint32_t memory_clock_mhz;           // 显存时钟 (MHz)

    // === 进程列表 ===
    std::vector<GpuProcessInfo> processes; // 占用该 GPU 的进程列表

    // === 元数据 ===
    std::string driver_version;           // 驱动版本
    std::string cuda_version;             // CUDA 版本
    std::string query_timestamp;          // 查询时间戳
};
