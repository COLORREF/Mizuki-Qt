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
set(QT_QML_NO_QML_PREVIEW ON)
find_package(Qt6 REQUIRED COMPONENTS                                    # 查找 Qt6 依赖
        Core                                                            # 核心库 (信号槽、事件循环)
        Gui                                                             # 图形界面基础
        GuiPrivate
        Widgets                                                         # 桌面控件 (按钮、文本框等)
        Network
        Concurrent
        QuickWidgets
        Svg
)

# ── 源文件列表 ──────────────────────────────────────
file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/src/*.h"
        "${PROJECT_SOURCE_DIR}/src/*.cpp"
        "${PROJECT_SOURCE_DIR}/src/*.qrc"
        "${PROJECT_SOURCE_DIR}/src/*.ui"
)

# 所有应用构建与发布规则集中在这里维护。
# 从 QML 子目录调用函数，使目标和资源生成处于同一目录作用域，
# 同时将 Qt 的 QML 导入扫描限制在 resource/qml，避免递归扫描整个仓库。
function(mizuki_add_application)
    # 资源生成命令必须与使用其生成源码的目标在同一目录作用域，
    # 否则旧构建目录可能继续编译失去生成规则的历史 qrc_rcc.cpp。
    qt_add_resources(PROJECT_SOURCES "${PROJECT_SOURCE_DIR}/resource/rcc.qrc")

    qt_add_executable(Mizuki-Qt
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
    target_include_directories(Mizuki-Qt PRIVATE "${PROJECT_SOURCE_DIR}/src")
    set_target_properties(Mizuki-Qt PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    )

    target_link_libraries(Mizuki-Qt PRIVATE
        Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Network
        Qt6::QuickWidgets Qt6::Concurrent Qt6::Svg
    )
    if(EMSCRIPTEN)
        set_target_properties(Mizuki-Qt PROPERTIES QT_WASM_INITIAL_MEMORY "80MB")
    endif()

    # 所有 WASM 套件发布到同一静态目录，以最后一次构建为准。
    if(EMSCRIPTEN)
        set(MIZUKI_WASM_DEPLOY_DIR "${PROJECT_SOURCE_DIR}/run/server/www")
        set(MIZUKI_WASM_COPY_COMMANDS
                COMMAND ${CMAKE_COMMAND} -E make_directory
                "${MIZUKI_WASM_DEPLOY_DIR}"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_BINARY_DIR}/Mizuki-Qt.js"
                "${CMAKE_BINARY_DIR}/Mizuki-Qt.wasm"
                "${CMAKE_BINARY_DIR}/qtloader.js"
                "${MIZUKI_WASM_DEPLOY_DIR}/"
                COMMENT "Publishing WASM artifacts to ${MIZUKI_WASM_DEPLOY_DIR}"
        )
        add_custom_command(TARGET Mizuki-Qt POST_BUILD ${MIZUKI_WASM_COPY_COMMANDS} VERBATIM)
    endif()
endfunction()

add_subdirectory(resource/qml)

# 保持在顶层最终化，让 WASM loader 等生成文件仍位于构建根目录。
qt_finalize_executable(Mizuki-Qt)

# ── 测试目标（可选，默认关闭；不参与 Release 包依赖） ─
option(MIZUKI_BUILD_TESTS "构建 Qt Test 测试目标" OFF)
if(MIZUKI_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
    add_subdirectory(tests)
endif()
