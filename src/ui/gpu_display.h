#pragma once
#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QTimer>
#include <vector>
#include "../models/gpu_info.h"
#include "../services/ssh_service.h"

/**
 * @brief GPU 监控数据显示组件
 * 使用 QTimer 定时刷新，排版显示 GPU 核心指标
 */
class GpuDisplay : public QWidget {
    Q_OBJECT
public:
    explicit GpuDisplay(QWidget* parent = nullptr);

    /**
     * @brief 设置 SSH 服务并开始监控
     */
    void start(const SshConfig& config, double intervalSec);

    /**
     * @brief 停止监控
     */
    void stop();

private slots:
    void refreshGpuData();

private:
    void buildUI();
    void updateDisplay(const std::vector<GpuInfo>& gpuList);
    void showError(const QString& msg);

    SshService m_ssh;
    QTimer* m_timer;
    double m_intervalSec;

    // UI 元素
    QLabel* m_statusLabel;
    QLabel* m_gpuNameLabel;
    QLabel* m_tempLabel;
    QLabel* m_fanLabel;
    QLabel* m_gpuUtilLabel;
    QLabel* m_powerLabel;
    QLabel* m_memLabel;
    QLabel* m_pstateLabel;
    QLabel* m_processesLabel;
    QLabel* m_timestampLabel;
};
