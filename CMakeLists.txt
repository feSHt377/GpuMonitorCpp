cmake_minimum_required(VERSION 3.28)

# Auto-detect vcpkg toolchain if not already set
if(NOT CMAKE_TOOLCHAIN_FILE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/build/debug/vcpkg_installed")
    # vcpkg is already installed, set the include and lib paths manually
    set(CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/build/debug/vcpkg_installed/x64-windows" ${CMAKE_PREFIX_PATH})
    # libssh2 cmake config is in share/libssh2, so we need to set the libssh2_DIR
    set(libssh2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build/debug/vcpkg_installed/x64-windows/share/libssh2")
endif()

project(GpuMonitorCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 告诉 MSVC 源文件和使用 UTF-8 编码，避免中文字符报错
# 启用 C++ 异常处理，避免使用 std::cout/cerr 时报 C4530 警告
if(MSVC)
    add_compile_options(/utf-8 /EHsc)
endif()

# Export compile_commands.json for IDE IntelliSense
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ====================================
# 依赖查找
# ====================================

# Qt6 (Widgets + Core)
find_package(Qt6 REQUIRED COMPONENTS Widgets Core)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# libssh2
find_package(libssh2 CONFIG REQUIRED)

# nlohmann/json (header-only)
find_package(nlohmann_json CONFIG REQUIRED)

# ====================================
# 可执行文件
# ====================================

add_executable(GpuMonitorCpp
    src/main.cpp
    src/utils/string_utils.cpp
    src/services/ssh_service.cpp
    src/services/config_service.cpp
    src/ui/gpu_display.cpp
)

target_link_libraries(GpuMonitorCpp PRIVATE
    Qt6::Widgets
    Qt6::Core
    libssh2::libssh2
    nlohmann_json::nlohmann_json
)

# Windows 需要链接 Winsock 库
if(WIN32)
    target_link_libraries(GpuMonitorCpp PRIVATE ws2_32)
endif()

# ====================================
# 部署 Qt 平台插件 (vcpkg manifest mode)
# ====================================
# Qt 运行时需要在 exe 同级目录找到 platforms/qwindows.dll
# vcpkg 安装在 ${CMAKE_BINARY_DIR}/vcpkg_installed/x64-windows/
# Debug 构建需要 debug 版本的插件
foreach(PLUGIN_PREFIX "" "debug/")
    set(VCPKG_PLUGINS_CANDIDATE "${CMAKE_BINARY_DIR}/vcpkg_installed/x64-windows/${PLUGIN_PREFIX}Qt6/plugins")
    if(EXISTS "${VCPKG_PLUGINS_CANDIDATE}/platforms/qwindowsd.dll")
        set(VCPKG_PLUGINS_DIR "${VCPKG_PLUGINS_CANDIDATE}")
        set(QT_PLATFORM_DLL "qwindowsd.dll")
    elseif(EXISTS "${VCPKG_PLUGINS_CANDIDATE}/platforms/qwindows.dll")
        set(VCPKG_PLUGINS_DIR "${VCPKG_PLUGINS_CANDIDATE}")
        set(QT_PLATFORM_DLL "qwindows.dll")
    endif()
endforeach()

if(DEFINED VCPKG_PLUGINS_DIR AND DEFINED QT_PLATFORM_DLL)
    add_custom_command(TARGET GpuMonitorCpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GpuMonitorCpp>/platforms"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${VCPKG_PLUGINS_DIR}/platforms/${QT_PLATFORM_DLL}"
            "$<TARGET_FILE_DIR:GpuMonitorCpp>/platforms/"
        COMMENT "Deploying Qt6 platform plugin (${QT_PLATFORM_DLL})..."
    )
else()
    message(WARNING "Qt6 platform plugin not found — manual deployment may be required")
endif()

# Windows-specific settings
if(WIN32)
    # Debug 模式显示控制台（方便查看 qDebug 输出）
    # Release 模式隐藏控制台
    set_target_properties(GpuMonitorCpp PROPERTIES
        WIN32_EXECUTABLE $<IF:$<CONFIG:Debug>,OFF,ON>
    )
endif()
