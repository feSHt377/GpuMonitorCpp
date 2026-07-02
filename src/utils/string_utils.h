#pragma once
#include <string>
#include <vector>
#include "../models/gpu_info.h"

/**
 * @brief nvidia-smi 输出解析器
 * 
 * 支持两种格式：
 * 1. 默认表格格式 (nvidia-smi)
 * 2. CSV 查询格式 (nvidia-smi --query-gpu=... --format=csv)
 */
namespace NvidiaSmiParser {

/**
 * @brief 解析 nvidia-smi 默认表格输出
 * 
 * @param output nvidia-smi 命令的完整输出字符串
 * @return 解析后的 GPU 信息列表
 */
std::vector<GpuInfo> parseTableOutput(const std::string& output);

/**
 * @brief 解析 nvidia-smi CSV 格式输出
 * 推荐使用此方式，更稳定且易于解析
 * 
 * @param output nvidia-smi --query-gpu=... --format=csv 的输出
 * @return 解析后的 GPU 信息列表
 */
std::vector<GpuInfo> parseCsvOutput(const std::string& output);

/**
 * @brief 自动检测格式并解析
 * 
 * @param output nvidia-smi 命令的输出
 * @return 解析后的 GPU 信息列表
 */
std::vector<GpuInfo> parseAuto(const std::string& output);

} // namespace NvidiaSmiParser
