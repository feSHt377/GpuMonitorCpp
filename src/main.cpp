#include <QApplication>
#include <QMainWindow>
#include <QStyleFactory>
#include <QSurfaceFormat>
#include <QMessageBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QScreen>
#include <QSysInfo>

#include "services/ssh_service.h"
#include "utils/string_utils.h"
#include "models/gpu_info.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/**
 * @brief 程序入口点 — Qt GUI 应用
 * 
 * 开发计划 1.3: 创建 main.cpp 入口 + QApplication 骨架
 * 开发计划 1.4: 验证构建: 空白窗口能启动
 */
int main(int argc, char* argv[]) {
    // Windows 终端编码设置（调试用）
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    QApplication app(argc, argv);
    app.setApplicationName("GpuMonitorCpp");
    app.setApplicationVersion("0.1.0");
    app.setOrganizationName("GpuMonitor");
    app.setOrganizationDomain("gpumonitordpp.local");

    // 尝试使用 Fusion 暗色主题
    if (QStyleFactory::keys().contains("Fusion")) {
        app.setStyle(QStyleFactory::create("Fusion"));
    }

    // 暗色主题样式表
    const QString dark_stylesheet = R"(
        QMainWindow {
            background-color: #1e1e1e;
        }
        QWidget {
            background-color: #1e1e1e;
            color: #d4d4d4;
            font-family: "Segoe UI", "Microsoft YaHei", sans-serif;
            font-size: 13px;
        }
        QLabel {
            color: #d4d4d4;
        }
        QGroupBox {
            border: 1px solid #3a3a3a;
            border-radius: 4px;
            margin-top: 12px;
            padding-top: 10px;
            font-weight: bold;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 5px;
        }
    )";
    app.setStyleSheet(dark_stylesheet);

    // ====== 主窗口 ======
    QMainWindow main_window;
    main_window.setWindowTitle("GpuMonitorCpp — GPU 远程监控");
    main_window.resize(520, 380);
    main_window.setWindowIcon(QIcon(":/icon.png"));

    // 中央部件
    QWidget* central = new QWidget(&main_window);
    main_window.setCentralWidget(central);
    QVBoxLayout* layout = new QVBoxLayout(central);
    layout->setSpacing(12);
    layout->setContentsMargins(20, 20, 20, 20);

    // 标题
    QLabel* title = new QLabel("🎮 GpuMonitorCpp");
    title->setStyleSheet("font-size: 20px; font-weight: bold; color: #4ec9b0; padding: 8px 0;");
    layout->addWidget(title);

    // 系统信息
    QLabel* sys_info = new QLabel();
    QString info_text = QString("Qt %1 | C++20 | libssh2 | %2")
        .arg(qVersion())
        .arg(QSysInfo::productType().toUpper());
    sys_info->setText(info_text);
    sys_info->setStyleSheet("color: #808080; padding: 4px 0;");
    layout->addWidget(sys_info);

    // SSH 测试区域
    QGroupBox* ssh_group = new QGroupBox("SSH 连接测试");
    QVBoxLayout* ssh_layout = new QVBoxLayout(ssh_group);

    QLabel* ssh_status = new QLabel("✅ Qt 应用启动成功 — 阶段一完成");
    ssh_status->setStyleSheet("color: #4ec9b0; padding: 8px;");
    ssh_layout->addWidget(ssh_status);

    QLabel* next_step = new QLabel(
        "下一步: 实现 SSH 配置面板 + 覆盖层设置\n"
        "(开发计划 阶段三 → 阶段四)"
    );
    next_step->setStyleSheet("color: #808080; padding: 4px;");
    next_step->setWordWrap(true);
    ssh_layout->addWidget(next_step);

    layout->addWidget(ssh_group);
    layout->addStretch();

    // 底部状态栏
    QLabel* footer = new QLabel("© 2026 GpuMonitorCpp — Built with Qt 6");
    footer->setStyleSheet("color: #505050; font-size: 11px; padding: 4px;");
    footer->setAlignment(Qt::AlignCenter);
    layout->addWidget(footer);

    main_window.show();
    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect geom = screen->availableGeometry();
        main_window.move(
            (geom.width() - main_window.width()) / 2,
            (geom.height() - main_window.height()) / 2
        );
    }

    return app.exec();
}
