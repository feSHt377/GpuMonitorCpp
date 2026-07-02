#include <QApplication>
#include <QMainWindow>
#include <QStyleFactory>
#include <QMessageBox>
#include <QGuiApplication>
#include <QScreen>
#include <QVBoxLayout>
#include <QSysInfo>
#include <iostream>

#include "ui/gpu_display.h"
#include "services/ssh_service.h"
#include "models/gpu_info.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// 用 std::cout 替代 qDebug 避免 Windows 控制台中文乱码
#define LOG_INFO  std::cout << "[INFO] "
#define LOG_WARN  std::cout << "[WARN] "
#define LOG_ERROR std::cerr << "[ERR]  "

/**
 * @brief 打印使用帮助
 */
static void printUsage(const char* prog) {
    printf("GpuMonitorCpp — NVIDIA GPU 远程监控工具\n\n");
    printf("用法: %s <主机:端口> <用户名> <密码> [刷新间隔]\n", prog);
    printf("       %s <主机> <端口> <用户名> <密码> [刷新间隔]\n\n", prog);
    printf("示例:\n");
    printf("  %s 100.64.0.13:22 fuzihan password 0.5\n", prog);
    printf("  %s 100.64.0.13 22 fuzihan password 0.5\n", prog);
}

/**
 * @brief 智能解析参数，兼容 host:port 和 host port 两种格式
 */
static SshConfig parseArgs(const QStringList& args) {
    SshConfig config;
    int userIdx = 1, passIdx = 2; // 默认 host:port 格式时的索引

    // 尝试 host:port 格式
    QString hostPort = args[0];
    int colonPos = hostPort.lastIndexOf(':');
    if (colonPos > 0) {
        config.host = hostPort.left(colonPos).toStdString();
        config.port = hostPort.mid(colonPos + 1).toInt();
    }
    // 否则检查是否 host port 分开格式 (args[1] 是纯数字)
    else if (args.size() >= 4) {
        bool isPort = true;
        for (const QChar& ch : args[1]) {
            if (!ch.isDigit()) { isPort = false; break; }
        }
        if (isPort) {
            config.host = args[0].toStdString();
            config.port = args[1].toInt();
            userIdx = 2;
            passIdx = 3;
        }
    }

    if (config.port <= 0) config.port = 22;

    if (args.size() > userIdx)
        config.username = args[userIdx].toStdString();
    if (args.size() > passIdx)
        config.password = args[passIdx].toStdString();

    return config;
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    // 使 std::cout 能输出中文
    std::ios::sync_with_stdio(false);
    std::cout.imbue(std::locale(""));
#endif

    QApplication app(argc, argv);
    app.setApplicationName("GpuMonitorCpp");
    app.setApplicationVersion("0.1.0");

    LOG_INFO << "========================================" << std::endl;
    LOG_INFO << "  GpuMonitorCpp v0.1.0 启动" << std::endl;
    LOG_INFO << "  Qt " << qVersion() << " | C++20 | libssh2" << std::endl;
    LOG_INFO << "========================================" << std::endl;

    // Fusion 暗色主题
    if (QStyleFactory::keys().contains("Fusion")) {
        app.setStyle(QStyleFactory::create("Fusion"));
    }

    const QString darkStyle = R"(
        QMainWindow { background-color: #1e1e1e; }
        QWidget { background-color: #1e1e1e; color: #d4d4d4; font-family: "Segoe UI", "Microsoft YaHei", sans-serif; font-size: 12px; }
        QLabel { color: #d4d4d4; }
        QGroupBox { border: 1px solid #3a3a3a; border-radius: 4px; margin-top: 12px; padding-top: 10px; font-weight: bold; }
        QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }
    )";
    app.setStyleSheet(darkStyle);

    // ====== 命令行参数解析 ======
    QStringList args = QCoreApplication::arguments();
    args.removeFirst();

    LOG_INFO << "共收到 " << args.size() << " 个参数:" << std::endl;
    for (int i = 0; i < args.size(); i++) {
        LOG_INFO << "  arg[" << i << "] = " << args[i].toStdString() << std::endl;
    }

    if (args.size() < 3) {
        printUsage(argv[0]);
        LOG_WARN << "命令行参数不足 (需要 >=3, 实际: " << args.size() << ")" << std::endl;
        LOG_WARN << "将以无连接模式启动 GUI" << std::endl;
    }

    SshConfig config;
    double interval = 1.0;

    if (args.size() >= 3) {
        config = parseArgs(args);
        LOG_INFO << "解析结果:" << std::endl;
        LOG_INFO << "  主机:     " << config.host << std::endl;
        LOG_INFO << "  端口:     " << config.port << std::endl;
        LOG_INFO << "  用户名:   " << config.username << std::endl;
        LOG_INFO << "  密码:     " << config.password << std::endl;

        // 刷新间隔: 最后一个参数如果是数字就当作间隔
        QString lastArg = args.last();
        bool isNum = !lastArg.isEmpty();
        for (const QChar& ch : lastArg) {
            if (!ch.isDigit() && ch != '.') { isNum = false; break; }
        }
        // 排除是密码的情况 (args 只有 3 或 4 个时最后一个可能是密码)
        if (isNum && args.size() >= 4) {
            interval = lastArg.toDouble();
        }
        if (interval <= 0.01) interval = 1.0;
        LOG_INFO << "  刷新间隔: " << interval << " 秒" << std::endl;
    }

    // ====== 主窗口 ======
    QMainWindow mainWindow;
    mainWindow.setWindowTitle("GpuMonitorCpp - GPU 远程监控");
    mainWindow.resize(500, 520);

    QWidget* central = new QWidget(&mainWindow);
    mainWindow.setCentralWidget(central);
    QVBoxLayout* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);

    GpuDisplay* gpuDisplay = new GpuDisplay(&mainWindow);
    layout->addWidget(gpuDisplay);

    if (args.size() >= 3 && !config.host.empty()) {
        LOG_INFO << "正在连接 " << config.host << ":" << config.port << " ..." << std::endl;
        gpuDisplay->start(config, interval);
    }

    mainWindow.show();
    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect geom = screen->availableGeometry();
        mainWindow.move(
            (geom.width() - mainWindow.width()) / 2,
            (geom.height() - mainWindow.height()) / 2
        );
    }

    LOG_INFO << "主窗口已显示" << std::endl;
    return app.exec();
}
