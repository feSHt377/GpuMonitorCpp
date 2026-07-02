#include "gpu_display.h"
#include <QGridLayout>
#include <QGroupBox>
#include <QFont>
#include <iostream>
#include <cmath>

#define LOG_INFO  std::cout << "[INFO] "
#define LOG_WARN  std::cout << "[WARN] "

GpuDisplay::GpuDisplay(QWidget* parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
    , m_intervalSec(1.0)
{
    buildUI();
    connect(m_timer, &QTimer::timeout, this, &GpuDisplay::refreshGpuData);
}

void GpuDisplay::buildUI() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(16, 16, 16, 16);

    // ---- 标题 + 状态 ----
    auto* headerLayout = new QHBoxLayout();
    auto* titleLabel = new QLabel("🎮 GpuMonitorCpp");
    titleLabel->setStyleSheet("font-size: 18px; font-weight: bold; color: #4ec9b0;");
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();

    m_statusLabel = new QLabel("🔌 未连接");
    m_statusLabel->setStyleSheet("font-size: 12px; color: #808080;");
    headerLayout->addWidget(m_statusLabel);
    mainLayout->addLayout(headerLayout);

    // ---- GPU 基本信息 ----
    m_gpuNameLabel = new QLabel("—");
    m_gpuNameLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #e0e0e0; padding: 4px 0;");
    mainLayout->addWidget(m_gpuNameLabel);

    // ---- 核心指标网格 ----
    auto* metricsGroup = new QGroupBox("核心指标");
    metricsGroup->setStyleSheet(
        "QGroupBox { border: 1px solid #3a3a3a; border-radius: 4px; margin-top: 10px; padding-top: 16px; font-weight: bold; color: #aaa; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }");
    auto* grid = new QGridLayout(metricsGroup);
    grid->setSpacing(8);
    grid->setContentsMargins(12, 20, 12, 12);

    // 用 lambda 创建带样式的指标行
    auto makeMetricRow = [&](int row, const QString& icon, const QString& label, QLabel*& valueLabel) {
        auto* iconLabel = new QLabel(icon);
        iconLabel->setStyleSheet("font-size: 16px; color: #888;");
        grid->addWidget(iconLabel, row, 0, Qt::AlignCenter);

        auto* nameLabel = new QLabel(label);
        nameLabel->setStyleSheet("font-size: 12px; color: #808080; padding-left: 4px;");
        grid->addWidget(nameLabel, row, 1);

        valueLabel = new QLabel("—");
        valueLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #d4d4d4; padding-left: 8px;");
        grid->addWidget(valueLabel, row, 2);
    };

    makeMetricRow(0, "🌡", "温度", m_tempLabel);
    makeMetricRow(1, "🌀", "风扇", m_fanLabel);
    makeMetricRow(2, "⚡", "功耗", m_powerLabel);
    makeMetricRow(3, "📊", "GPU 利用率", m_gpuUtilLabel);
    makeMetricRow(4, "💾", "显存", m_memLabel);
    makeMetricRow(5, "📈", "性能状态", m_pstateLabel);

    mainLayout->addWidget(metricsGroup);

    // ---- 进程列表 ----
    auto* procGroup = new QGroupBox("占用进程");
    procGroup->setStyleSheet(
        "QGroupBox { border: 1px solid #3a3a3a; border-radius: 4px; margin-top: 10px; padding-top: 16px; font-weight: bold; color: #aaa; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }");
    auto* procLayout = new QVBoxLayout(procGroup);
    m_processesLabel = new QLabel("—");
    m_processesLabel->setStyleSheet("font-size: 11px; color: #888; font-family: 'Consolas', 'Courier New', monospace; padding: 4px;");
    m_processesLabel->setWordWrap(true);
    procLayout->addWidget(m_processesLabel);
    mainLayout->addWidget(procGroup);

    mainLayout->addStretch();

    // ---- 时间戳 ----
    m_timestampLabel = new QLabel("");
    m_timestampLabel->setStyleSheet("font-size: 10px; color: #555;");
    m_timestampLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_timestampLabel);
}

void GpuDisplay::start(const SshConfig& config, double intervalSec) {
    m_intervalSec = std::max(0.1, intervalSec);

    LOG_INFO << "SSH 开始连接 " << config.host << ":" << config.port
             << " 用户:" << config.username << std::endl;
    m_statusLabel->setText("🔗 正在连接...");
    m_statusLabel->setStyleSheet("font-size: 12px; color: #dcdcaa;");

    if (m_ssh.connectTo(config)) {
        LOG_INFO << "SSH 连接成功!" << std::endl;
        m_statusLabel->setText("✅ 已连接");
        m_statusLabel->setStyleSheet("font-size: 12px; color: #4ec9b0;");
        m_timer->start(static_cast<int>(m_intervalSec * 1000));
        LOG_INFO << "定时器已启动, 刷新间隔: " << m_intervalSec << " 秒" << std::endl;
        refreshGpuData();
    } else {
        LOG_WARN << "SSH 连接失败: " << m_ssh.lastError() << std::endl;
        showError(QString::fromStdString(m_ssh.lastError()));
    }
}

void GpuDisplay::stop() {
    m_timer->stop();
    m_ssh.disconnect();
    m_statusLabel->setText("🔌 已断开");
    m_statusLabel->setStyleSheet("font-size: 12px; color: #808080;");
}

void GpuDisplay::refreshGpuData() {
    auto gpuList = m_ssh.queryGpuInfo();
    if (!gpuList.empty()) {
        const auto& gpu = gpuList[0];
        LOG_INFO << "刷新: " << gpu.gpu_name
                 << " | 温度:" << gpu.temperature_celsius << "C"
                 << " | 利用率:" << gpu.gpu_utilization_percent << "%"
                 << " | 显存:" << gpu.memory_used_mb << "/" << gpu.memory_total_mb << "MB"
                 << " | 进程:" << gpu.processes.size() << "个" << std::endl;
        updateDisplay(gpuList);
    } else {
        LOG_WARN << "查询失败: " << m_ssh.lastError() << std::endl;
        showError("查询失败: " + QString::fromStdString(m_ssh.lastError()));
    }
}

void GpuDisplay::updateDisplay(const std::vector<GpuInfo>& gpuList) {
    // 只显示第一个 GPU（多 GPU 后续扩展）
    const auto& gpu = gpuList[0];

    m_gpuNameLabel->setText(QString::fromStdString(gpu.gpu_name));

    m_tempLabel->setText(QString("%1°C").arg(gpu.temperature_celsius));
    m_fanLabel->setText(QString("%1%").arg(gpu.fan_speed_percent));
    m_powerLabel->setText(QString("%1W / %2W").arg(gpu.power_usage_watts).arg(gpu.power_cap_watts));
    m_gpuUtilLabel->setText(QString("%1%").arg(gpu.gpu_utilization_percent));

    // 显存：带百分比
    double memPct = gpu.memory_total_mb > 0
        ? static_cast<double>(gpu.memory_used_mb) / gpu.memory_total_mb * 100.0
        : 0.0;
    m_memLabel->setText(QString("%1MB / %2MB (%3%)")
        .arg(static_cast<qlonglong>(gpu.memory_used_mb))
        .arg(static_cast<qlonglong>(gpu.memory_total_mb))
        .arg(static_cast<int>(memPct)));

    m_pstateLabel->setText(QString::fromStdString(gpu.performance_state));

    // 进程列表
    if (!gpu.processes.empty()) {
        QString procText;
        for (const auto& p : gpu.processes) {
            // 截断过长的进程名
            QString name = QString::fromStdString(p.process_name);
            if (name.length() > 38) {
                name = "..." + name.right(35);
            }
            procText += QString("  PID %1  %2  %3MB  [%4]\n")
                .arg(p.pid, 8)
                .arg(name, -38)
                .arg(p.gpu_memory_mb, 5)
                .arg(QString::fromStdString(p.type).left(3));
        }
        m_processesLabel->setText(procText.trimmed());
    } else {
        m_processesLabel->setText("  无进程占用");
    }

    m_timestampLabel->setText(QString::fromStdString(gpu.query_timestamp));

    // 更新连接状态时间
    m_statusLabel->setText(QString("✅ 已连接 | 刷新间隔: %1s").arg(m_intervalSec, 0, 'f', 1));
}

void GpuDisplay::showError(const QString& msg) {
    m_statusLabel->setText("❌ " + msg);
    m_statusLabel->setStyleSheet("font-size: 12px; color: #f48771;");
}
