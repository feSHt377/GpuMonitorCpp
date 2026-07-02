# 🎮 GpuMonitorCpp — C++ 重构开发计划

> **目标**：将 C# WPF (.NET 10.0) 版本的 GpuMonitor 重构为 C++ (Qt 6 静态链接)，消除 .NET Runtime 依赖，减少包体和内存占用，加快响应速度。

---

## 📊 技术选型

| 层面 | 选型 | 理由 |
|------|------|------|
| **GUI 框架** | Qt 6.8 LTS (静态链接) | 成熟稳定的跨平台GUI，静态链接后单exe分发 |
| **构建系统** | CMake 3.28+ | 跨平台，生态成熟 |
| **SSH 库** | libssh2 1.11+ (静态链接) | 轻量C库，静态链接 ~300KB |
| **JSON 解析** | nlohmann/json (header-only) | 零依赖，现代C++接口 |
| **编译器** | MSVC 2022 / Clang 18+ | C++20 标准 |
| **包管理** | vcpkg (manifest mode) | 统一管理 Qt、libssh2 依赖 |

---

## 🗂️ 项目结构

```
GpuMonitorCpp/
├── CMakeLists.txt                  # 顶层 CMake
├── vcpkg.json                      # vcpkg 依赖清单
├── CMakePresets.json               # CMake 预设 (Debug/Release)
├── DEVELOPMENT_PLAN.md             # 本文件 — 开发总调度
├── src/
│   ├── CMakeLists.txt              # src 子目录 CMake
│   ├── main.cpp                    # 入口、QApplication、消息循环
│   ├── models/
│   │   └── gpu_info.h/cpp          # GPU 数据模型 (struct + parser)
│   ├── services/
│   │   ├── ssh_service.h/cpp       # SSH 连接管理 + nvidia-smi 执行
│   │   └── config_service.h/cpp    # JSON 配置读写 (nlohmann/json)
│   ├── ui/
│   │   ├── main_window.h/cpp       # 主设置窗口 (SSH配置、覆盖层设置)
│   │   └── overlay_window.h/cpp    # 悬浮监控覆盖层 (核心)
│   ├── system/
│   │   ├── tray_manager.h/cpp      # 系统托盘管理
│   │   └── hotkey_manager.h/cpp    # 全局快捷键注册
│   └── utils/
│       └── string_utils.h/cpp      # 字符串工具 (nvidia-smi 解析)
└── resources/
    ├── resources.qrc               # Qt 资源文件
    ├── icon.png                    # 应用图标
    └── app.rc                      # Windows 资源 (exe图标)
```

---

## ✅ 开发任务清单

### 🔴 阶段一：项目骨架与环境搭建

| # | 任务 | 状态 | 说明 |
|---|------|------|------|
| 1.1 | 创建 CMakeLists.txt + vcpkg.json | ⬜ | 配置 Qt6(Widgets)、libssh2、nlohmann/json |
| 1.2 | 配置 CMakePresets.json | ⬜ | Debug/Release/MinSizeRel 预设 |
| 1.3 | 创建 main.cpp 入口 + QApplication 骨架 | ⬜ | 基础消息循环、资源初始化 |
| 1.4 | 验证构建: 空白窗口能启动 | ⬜ | 确保 Qt 静态链接成功运行 |

### 🟠 阶段二：数据层 — SSH + GPU 数据

| # | 任务 | 状态 | 说明 |
|---|------|------|------|
| 2.1 | 定义 `GpuInfo` 数据结构 | ⬜ | 温度/利用率/显存/功耗/风扇/时钟等字段 |
| 2.2 | 实现 `SshService` 连接管理 | ⬜ | libssh2 封装：连接、认证、断开、重连 |
| 2.3 | 实现 `nvidia-smi` 命令执行 | ⬜ | SSH 远程执行 `nvidia-smi --query-gpu=... --format=csv` |
| 2.4 | 实现 `nvidia-smi` 输出解析器 | ⬜ | 解析 CSV 输出 → `GpuInfo` 结构体 |
| 2.5 | 编写单元测试 | ⬜ | 解析正确性验证 (离线样本数据) |

### 🟡 阶段三：配置管理

| # | 任务 | 状态 | 说明 |
|---|------|------|------|
| 3.1 | 定义 `AppConfig` 数据结构 | ⬜ | SSH信息、覆盖层设置、窗口位置 |
| 3.2 | 实现 `ConfigService` | ⬜ | JSON 序列化/反序列化 (nlohmann/json) |
| 3.3 | 配置文件路径管理 | ⬜ | `%LocalAppData%\GpuMonitorCpp\config.json` |
| 3.4 | 默认配置 + 迁移逻辑 | ⬜ | 首次运行自动生成默认配置 |

### 🟢 阶段四：主设置窗口 UI

| # | 任务 | 状态 | 说明 |
|---|------|------|------|
| 4.1 | 主窗口框架 | ⬜ | QWidget/QDialog, 暗色主题样式表 |
| 4.2 | SSH 配置面板 | ⬜ | IP/端口/用户名/密码输入、测试连接按钮 |
| 4.3 | 覆盖层设置面板 | ⬜ | 停靠位置、紧凑模式、透明度、对齐方式 |
| 4.4 | 保存/取消/应用逻辑 | ⬜ | 配置同步到 ConfigService |
| 4.5 | 暗色主题样式表 | ⬜ | 接近原 WPF 暗色主题的 Qt StyleSheet |

### 🔵 阶段五：悬浮覆盖层 (核心)

| # | 任务 | 状态 | 说明 |
|---|------|------|------|
| 5.1 | 覆盖层窗口基础 | ⬜ | `Qt::WindowStaysOnTopHint | Qt::FramelessWindowHint | Qt::Tool` |
| 5.2 | 点击穿透 | ⬜ | Windows: `WS_EX_TRANSPARENT | WS_EX_LAYERED` + `SetWindowLong` |
| 5.3 | 背景透明度控制 | ⬜ | `setWindowOpacity()` |
| 5.4 | 数据渲染 (单行/多行) | ⬜ | QPainter 绘制 GPU 数据文字 |
| 5.5 | 停靠位置计算 | ⬜ | 根据屏幕尺寸和停靠设置定位窗口 |
| 5.6 | 定时刷新机制 | ⬜ | QTimer: 可配置刷新间隔 (默认1s) |
| 5.7 | 颜色随状态变化 | ⬜ | 温度绿→黄→红, 利用率渐变 |

### 🟣 阶段六：系统集成

| # | 任务 | 状态 | 说明 |
|---|------|------|------|
| 6.1 | 系统托盘图标 + 菜单 | ⬜ | QSystemTrayIcon + 右键菜单: 显示/隐藏/切换覆盖层/退出 |
| 6.2 | 全局快捷键 `Ctrl+Shift+G` | ⬜ | Windows: `RegisterHotKey` + `QAbstractNativeEventFilter` |
| 6.3 | 最小化到托盘 | ⬜ | 关闭主窗口 → hide() + 托盘 |
| 6.4 | 单实例检测 | ⬜ | `QSharedMemory` 或 Windows Mutex |

### ⚪ 阶段七：优化与发布

| # | 任务 | 状态 | 说明 |
|---|------|------|------|
| 7.1 | Release 静态编译配置 | ⬜ | `/MT`, LTCG, 符号裁剪, UPX 压缩 |
| 7.2 | 错误处理与日志 | ⬜ | SSH 断线重连、超时处理、日志文件 |
| 7.3 | 包体/内存基准测试 | ⬜ | 对比 C# 原版，验证目标达成 |
| 7.4 | README 更新 | ⬜ | C++ 版使用说明 |
| 7.5 | CI/CD (GitHub Actions) | ⬜ | 自动构建 Release |

---

## 📈 里程碑

| 里程碑 | 预计完成标志 | 状态 |
|--------|-------------|------|
| **M1: 骨架可运行** | 阶段一完成，空白窗口启动 | ⬜ |
| **M2: 核心数据链路** | 阶段二完成，SSH 获取 GPU 数据 | ⬜ |
| **M3: 可视化 MVP** | 阶段五完成，覆盖层显示 GPU 数据 | ⬜ |
| **M4: 功能完整** | 阶段四+六完成，全功能可用 | ⬜ |
| **M5: 发布就绪** | 阶段七完成，Release 包 < 20MB | ⬜ |

---

## 📝 注意事项

1. **Qt 6 静态编译** 需要自行编译 Qt 或使用 vcpkg 的静态 triplet (`x64-windows-static`).
2. **libssh2** 静态链接需要同时静态链接 OpenSSL 或使用 WinCNG 后端.
3. **点击穿透** 是 Windows 专属功能，需 `#ifdef Q_OS_WIN` 条件编译.
4. C# 原版的配置文件 `config.json` 可考虑兼容读取.
5. 目标包体：**< 15MB** (Qt Widgets 静态链接 + libssh2 + OpenSSL).
