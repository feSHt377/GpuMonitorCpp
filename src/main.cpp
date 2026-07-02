#include <QApplication>
#include <QMainWindow>
#include <QStyleFactory>
#include <QMessageBox>
#include <QGuiApplication>
#include <QScreen>
#include <QVBoxLayout>
#include <QDebug>
#include <QSysInfo>

#include "ui/gpu_display.h"
#include "services/ssh_service.h"
#include "models/gpu_info.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/**
 * @brief 打印使用帮助
 */
static void printUsage(const char* prog) {
    printf("GpuMonitorCpp — NVIDIA GPU 远程监控工具\n\n");
    printf("用法: %s <主机:端口> <用户名> <密码> [刷新间隔秒数]\n\n", prog);
    printf("示例:\n");
    printf("  %s 100.64.0.13:22 fuzihan password\n", prog);
    printf("  %s 100.64.0.13:22 fuzihan password 0.5\n", prog);
    printf("\n参数:\n");
    printf("  主机:端口      SSH 服务器地址和端口（默认端口 22）\n");
    printf("  用户名          SSH 登录用户名\n");
    printf("  密码            SSH 登录密码\n");
    printf("  刷新间隔        数据刷新间隔，单位秒（默认 1.0）\n");
}

/**
 * @brief 解析 "host:port" 格式的主机地址
 */
static SshConfig parseArgs(const QStringList& args) {
    SshConfig config;

    // host:port
    QString hostPort = args[0];
    int colonPos = hostPort.lastIndexOf(':');
    if (colonPos > 0) {
        config.host = hostPort.left(colonPos).toStdString();
        config.port = hostPort.mid(colonPos + 1).toInt();
    } else {
        config.host = hostPort.toStdString();
        config.port = 22;
    }

    config.username = args[1].toStdString();
    config.password = args[2].toStdString();
    return config;
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    QApplication app(argc, argv);
    app.setApplicationName("GpuMonitorCpp");
    app.setApplicationVersion("0.1.0");

    qDebug() << "========================================";
    qDebug() << "  GpuMonitorCpp v0.1.0 启动";
    qDebug() << "  Qt" << qVersion() << "| C++20 | libssh2 |" << QSysInfo::productType();
    qDebug() << "========================================";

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
    // 移除程序名本身
    args.removeFirst();

    if (args.size() < 3) {
        printUsage(argv[0]);
        qWarning() << "[参数] 命令行参数不足 (需要 >=3, 实际:" << args.size() << ")";
        qWarning() << "[参数] 将以无连接模式启动 GUI";
    }

    SshConfig config;
    double interval = 1.0;

    if (args.size() >= 3) {
        config = parseArgs(args);
        qDebug() << "[参数] 主机:" << config.host.c_str() << "端口:" << config.port;
        qDebug() << "[参数] 用户名:" << config.username.c_str();
        qDebug() << "[参数] 密码:" << QString(config.password.size(), '*');
        if (args.size() >= 4) {
            interval = args[3].toDouble();
            if (interval <= 0.01) interval = 0.1;
        }
        qDebug() << "[参数] 刷新间隔:" << interval << "秒";
    }

    // ====== 主窗口 ======
    QMainWindow mainWindow;
    mainWindow.setWindowTitle("GpuMonitorCpp — GPU 远程监控");
    mainWindow.resize(500, 520);

    // 中央部件
    QWidget* central = new QWidget(&mainWindow);
    mainWindow.setCentralWidget(central);
    QVBoxLayout* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);

    // GPU 数据面板
    GpuDisplay* gpuDisplay = new GpuDisplay(&mainWindow);
    layout->addWidget(gpuDisplay);

    // 如果有命令行参数，直接连接
    if (args.size() >= 3) {
        qDebug() << "[连接] 正在连接" << config.host.c_str() << ":" << config.port << "...";
        gpuDisplay->start(config, interval);
    }

    // 居中显示
    mainWindow.show();
    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect geom = screen->availableGeometry();
        mainWindow.move(
            (geom.width() - mainWindow.width()) / 2,
            (geom.height() - mainWindow.height()) / 2
        );
    }

    qDebug() << "[窗口] 主窗口已显示";
    return app.exec();
}
