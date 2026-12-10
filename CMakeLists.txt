cmake_minimum_required(VERSION 3.16)                                    # CMake 版本要求 — 最低 3.16

project(Mizuki-Qt VERSION 0.1 LANGUAGES CXX)                            # 项目名称、版本、语言

set(CMAKE_AUTOUIC ON)                                                   # 自动编译 .ui 文件
set(CMAKE_AUTOMOC ON)                                                   # 自动调用 moc 处理 Q_OBJECT 宏
set(CMAKE_AUTORCC ON)                                                   # 自动编译 .qrc 资源文件

set(CMAKE_CXX_STANDARD 17)                                              # 使用 C++17 标准
set(CMAKE_CXX_STANDARD_REQUIRED ON)                                     # 编译器不支持则报错

# ── Qt 依赖（所有平台通用） ───────────────────────────
# Respect the selected Qt toolchain/prefix (in particular the two WASM kits).
if(NOT CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_PREFIX_PATH AND NOT Qt6_DIR)
    list(APPEND CMAKE_PREFIX_PATH "D:/ProgramFiles/Qt/6.12.1/msvc2022_64")
endif()
find_package(Qt6 REQUIRED COMPONENTS                                    # 查找 Qt6 依赖
        Core                                                            # 核心库 (信号槽、事件循环)
        Gui                                                             # 图形界面基础
        Widgets                                                         # 桌面控件 (按钮、文本框等)
        Network
        Svg
)

# ── 源文件列表 ──────────────────────────────────────
file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/src/*.h"
        "${PROJECT_SOURCE_DIR}/src/*.cpp"
        "${PROJECT_SOURCE_DIR}/src/*.qrc"
        "${PROJECT_SOURCE_DIR}/src/*.ui"
)

# ── 资源文件 (qt_add_resources 自动追踪 qrc 内部依赖) ─
qt_add_resources(PROJECT_SOURCES "${PROJECT_SOURCE_DIR}/resource/rcc.qrc")

qt_add_executable(Mizuki-Qt                                            # 构建可执行文件 (Qt6 推荐方式)
        MANUAL_FINALIZATION                                             # 手动控制最终化，稍后统一调用
        ${PROJECT_SOURCES}
)

if(EMSCRIPTEN)
    set_target_properties(Mizuki-Qt PROPERTIES
            QT_WASM_INITIAL_MEMORY "80MB"
    )
endif()


target_link_libraries(Mizuki-Qt PRIVATE                                # 链接 Qt6 库
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        Qt6::Svg
)

set(PROJECT_SRC_INCLUDE_DIRS
        ${PROJECT_SOURCE_DIR}/src
)
include_directories(${PROJECT_SRC_INCLUDE_DIRS})

include(GNUInstallDirs)                                                 # 引入标准安装目录变量

qt_finalize_executable(Mizuki-Qt)                                      # Qt6 最终化 (MOC/UIC/RCC)，放在所有链接之后

# ── 测试目标（可选，默认关闭；不参与 Release 包依赖） ─
option(MIZUKI_BUILD_TESTS "构建 Qt Test 测试目标" OFF)
if(MIZUKI_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
    add_subdirectory(tests)
endif()

# Each build has its own publish directory, so kits never overwrite each other.
if(EMSCRIPTEN)
    set(MIZUKI_WASM_DEPLOY_DIR "${CMAKE_BINARY_DIR}/site" CACHE PATH "WASM publish directory")
    add_custom_command(TARGET Mizuki-Qt POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
            "${MIZUKI_WASM_DEPLOY_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/Mizuki-Qt.js"
            "${CMAKE_BINARY_DIR}/Mizuki-Qt.wasm"
            "${CMAKE_BINARY_DIR}/qtloader.js"
            "${MIZUKI_WASM_DEPLOY_DIR}/"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PROJECT_SOURCE_DIR}/run/server/www/index.html"
            "${MIZUKI_WASM_DEPLOY_DIR}/index.html"
            COMMENT "Publishing WASM artifacts to ${MIZUKI_WASM_DEPLOY_DIR}"
    )
endif()
