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

# Find libssh2 via vcpkg
find_package(libssh2 CONFIG REQUIRED)

# Main executable
add_executable(GpuMonitorCpp
    src/main.cpp
    src/utils/string_utils.cpp
)

target_link_libraries(GpuMonitorCpp PRIVATE
    libssh2::libssh2
)

# Windows-specific settings
if(WIN32)
    # Console subsystem
    set_target_properties(GpuMonitorCpp PROPERTIES
        WIN32_EXECUTABLE OFF
    )
endif()
