cmake_minimum_required(VERSION 3.21)
project(MizukiQtTests LANGUAGES CXX)
get_filename_component(MIZUKI_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core Gui GuiPrivate Widgets Network QuickWidgets Concurrent Svg Test)
enable_testing()
# 同时构建真实主程序，app_resources 检查其实际资源打包。
add_subdirectory("${MIZUKI_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/application")

# ── 单元/行为测试（Qt Test） ─────────────────────────────
# 测试只编译所需源码，避免把 main.cpp 拉进测试可执行文件。
# UiFont / ResponsiveLayout 为头文件实现，无需单独编译。

set(TEST_SOURCES
        ${MIZUKI_SOURCE_DIR}/tests/tst_home.cpp

        ${MIZUKI_SOURCE_DIR}/src/Core/AppResources/AppResources.cpp

        ${MIZUKI_SOURCE_DIR}/src/Core/Defs.h
        ${MIZUKI_SOURCE_DIR}/src/Core/Paltette/Palette.cpp
        ${MIZUKI_SOURCE_DIR}/src/Core/Theme/ThemeModeController.cpp
        ${MIZUKI_SOURCE_DIR}/src/Core/Theme/SystemThemeMonitor.cpp
        ${MIZUKI_SOURCE_DIR}/src/Core/SizeManager/SizeManager.cpp
        ${MIZUKI_SOURCE_DIR}/src/Core/ResourceManager/ResourceManager.cpp
        ${MIZUKI_SOURCE_DIR}/src/index/ContentWidget.cpp
        ${MIZUKI_SOURCE_DIR}/src/index/BasicFramework.cpp
        ${MIZUKI_SOURCE_DIR}/src/widget.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/ScrollArea/ScrollArea.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/ScrollArea/ScrollAreaStyle.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/ScrollBar/ScrollBar.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/ScrollBar/ScrollBarStyle.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/BannerCarouselWidget/BannerCarouselWidget.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/TypewriterLabel/TypewriterLabel.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/WaveWidget/WaveWidget.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/ProfileCard/ProfileCard.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/ProfileCard/AvatarButton.cpp

        ${MIZUKI_SOURCE_DIR}/src/ImageProcessing/ImageRenderCache.cpp
        ${MIZUKI_SOURCE_DIR}/src/ImageProcessing/ImageScaler.cpp

        ${MIZUKI_SOURCE_DIR}/src/Widgets/MizukiCard/MizukiCard.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/SvgIcon/SvgIcon.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/CardControls/CardButton.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/PostCard/PostCard.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/CategoryBar/CategoryBar.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/Pagination/Pagination.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/SidebarCards/SidebarCards.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/SeriesCard/SeriesCard.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/CalendarCard/CalendarCard.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/MusicPlayerCard/MusicPlayerCard.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/AnnouncementCard/AnnouncementCard.cpp
        ${MIZUKI_SOURCE_DIR}/src/Widgets/SiteStatsCard/SiteStatsCard.cpp
)

# 网络行为测试：使用本地 HTTP 服务验证启动配置/字体顺序与图片异步回调。
set(NETWORK_TEST_SOURCES ${TEST_SOURCES})
list(REMOVE_ITEM NETWORK_TEST_SOURCES ${MIZUKI_SOURCE_DIR}/tests/tst_home.cpp)
list(APPEND NETWORK_TEST_SOURCES ${MIZUKI_SOURCE_DIR}/tests/tst_network.cpp)

# 控件绘制与 Palette 依赖 qrc 内的图标与配色文件。
qt_add_resources(TEST_SOURCES "${MIZUKI_SOURCE_DIR}/resource/rcc.qrc")
qt_add_resources(NETWORK_TEST_SOURCES "${MIZUKI_SOURCE_DIR}/resource/rcc.qrc")

add_executable(tst_home ${TEST_SOURCES})
target_include_directories(tst_home PRIVATE ${MIZUKI_SOURCE_DIR}/src)
target_link_libraries(tst_home PRIVATE Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Network Qt6::QuickWidgets Qt6::Concurrent Qt6::Svg Qt6::Test)

add_executable(tst_network ${NETWORK_TEST_SOURCES})
target_include_directories(tst_network PRIVATE ${MIZUKI_SOURCE_DIR}/src)
target_link_libraries(tst_network PRIVATE Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Network Qt6::QuickWidgets Qt6::Concurrent Qt6::Svg Qt6::Test)

add_test(NAME tst_home COMMAND tst_home -platform offscreen)
add_test(NAME tst_network COMMAND tst_network -platform offscreen)
set_tests_properties(tst_home tst_network PROPERTIES ENVIRONMENT "QT_QUICK_BACKEND=software")
add_test(NAME app_resources COMMAND Mizuki-Qt --check-resources -platform offscreen)
set_tests_properties(app_resources PROPERTIES ENVIRONMENT "QT_QUICK_BACKEND=software")

# ── 断点截图工具（开发期辅助） ─────────────────────────
# 复用真实首页源码（除 main.cpp）渲染离屏截图，需要静态服务在 localhost:8000 运行。
option(MIZUKI_BUILD_CAPTURE_TOOL "构建断点截图工具" OFF)
if(MIZUKI_BUILD_CAPTURE_TOOL)
    file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS
            "${MIZUKI_SOURCE_DIR}/src/*.h"
            "${MIZUKI_SOURCE_DIR}/src/*.cpp"
    )
    list(REMOVE_ITEM APP_SOURCES "${MIZUKI_SOURCE_DIR}/src/main.cpp")
    qt_add_resources(APP_SOURCES "${MIZUKI_SOURCE_DIR}/resource/rcc.qrc")

    add_executable(capture_home ${MIZUKI_SOURCE_DIR}/tests/capture_home.cpp ${APP_SOURCES})
    target_include_directories(capture_home PRIVATE ${MIZUKI_SOURCE_DIR}/src)
    target_link_libraries(capture_home PRIVATE Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Network Qt6::QuickWidgets Qt6::Concurrent Qt6::Svg)
endif()

