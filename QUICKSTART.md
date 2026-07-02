# 🚀 GpuMonitorCpp 快速上手指南

## 📁 项目文件结构

```
GpuMonitorCpp/
├── .vscode/                    ← VS Code 配置
│   ├── launch.json             ← 调试配置（F5 使用）
│   ├── tasks.json              ← 编译任务（Ctrl+Shift+B 使用）
│   ├── settings.json           ← CMake 扩展设置
│   └── c_cpp_properties.json   ← IntelliSense 头文件路径
│
├── build/                      ← 编译输出（不提交 Git）
│   ├── debug/                  ← Debug 构建目录
│   │   ├── Debug/              ← 可执行文件在这里
│   │   │   └── GpuMonitorCpp.exe
│   │   └── vcpkg_installed/    ← 自动安装的依赖库
│   └── default/                ← Default 构建目录
│
├── src/
│   └── main.cpp                ← 主程序（SSH 密码连接）
│
├── CMakeLists.txt              ← 构建指令（告诉 CMake 怎么编译）
├── CMakePresets.json           ← 构建预设（快捷方式）
├── vcpkg.json                  ← 依赖声明（类似 package.json）
└── DEVELOPMENT_PLAN.md         ← 开发计划
```

---

## 🔧 核心文件作用

### 1. `CMakeLists.txt` — 构建指令

**类比**：就像前端项目的 `webpack.config.js` 或 Python 的 `setup.py`

```cmake
# 做了什么？
① 设置 C++20 标准
② 查找 libssh2 库（头文件路径 + 库文件路径）
③ 定义可执行目标 GpuMonitorCpp
④ 链接 libssh2 库
```

### 2. `CMakePresets.json` — 构建预设

**类比**：就像 npm scripts 里的 `"build:dev"` 和 `"build:prod"`

```json
"debug" 预设 = cmake -B build/debug -G "Visual Studio 18 2026" -DCMAKE_TOOLCHAIN_FILE=...
"release" 预设 = cmake -B build/release -G "Visual Studio 18 2026" -DCMAKE_TOOLCHAIN_FILE=...
```

**好处**：不用记长命令，`cmake --preset=debug` 一行搞定

### 3. `vcpkg.json` — 依赖管理

**类比**：就像 Node.js 的 `package.json` 或 Python 的 `requirements.txt`

```json
"dependencies": ["libssh2"]
// vcpkg 会自动安装 libssh2 及其依赖：openssl, zlib
```

**工作流程**：
```
CMake 配置 → 读取 vcpkg.json → 检查依赖是否安装 → 自动安装缺失的 → 设置路径
```

---

## 🐛 如何在 VS Code 中调试

### 方法一：使用 F5（推荐）

1. **编辑 `.vscode/launch.json`**，修改 SSH 连接参数：
   ```json
   "args": [
       "192.168.1.100",   // 你的远程主机 IP
       "22",              // SSH 端口
       "root",           // 用户名
       "yourpassword"    // 密码
   ]
   ```

2. **在 `main.cpp` 中设置断点**（点击行号左侧）

3. **按 `F5`**，VS Code 会：
   - 自动编译（通过 preLaunchTask）
   - 启动程序
   - 在断点处暂停

### 方法二：手动编译 + 终端运行

```powershell
# 1. 编译
cmake --build --preset=debug --config Debug

# 2. 运行（带参数）
.\build\debug\Debug\GpuMonitorCpp.exe 192.168.1.100 22 root password123
```

### 方法三：使用 VS Code 任务

- `Ctrl + Shift + B` — 默认编译 Debug
- `Ctrl + Shift + P` → "Run Task" → 选择任务

---

## 📊 编译流程图解

```
vcpkg.json                    CMakeLists.txt
   │                              │
   ▼                              ▼
┌─────────────┐           ┌──────────────┐
│  libssh2    │           │  src/main.cpp│
│  openssl    │           │              │
│  zlib       │           └──────┬───────┘
└──────┬──────┘                  │
       └────────────────────────┘
              编译链接
                  │
                  ▼
         ┌─────────────────┐
         │ GpuMonitorCpp.exe│
         └─────────────────┘
```

---

## ⌨️ 常用快捷键

| 快捷键 | 功能 |
|--------|------|
| `F5` | 启动调试 |
| `Ctrl + Shift + B` | 编译项目 |
| `Ctrl + Shift + P` → CMake: Configure | 重新配置 CMake |
| `F9` | 切换断点 |
| `F10` | 单步跳过 |
| `F11` | 单步进入 |

---

## 🔍 常见问题

### Q: 修改了代码后怎么重新编译？
A: `Ctrl + Shift + B` 或按 `F5`（会自动编译）

### Q: 添加了新依赖怎么办？
A: 在 `vcpkg.json` 的 `dependencies` 数组中添加，然后重新配置 CMake

### Q: 怎么切换到 Release 模式？
A: 在 VS Code 底部状态栏点击 "debug" → 选择 "release"
