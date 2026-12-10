# ── 单元/行为测试（Qt Test） ─────────────────────────────
# 测试只编译所需源码，避免把 main.cpp 拉进测试可执行文件。
# UiFont / ResponsiveLayout 为头文件实现，无需单独编译。

set(TEST_SOURCES
        ${PROJECT_SOURCE_DIR}/tests/tst_home.cpp

        ${PROJECT_SOURCE_DIR}/src/Core/AppResources/AppResources.cpp

        ${PROJECT_SOURCE_DIR}/src/Core/Defs.h
        ${PROJECT_SOURCE_DIR}/src/Core/Paltette/Palette.cpp
        ${PROJECT_SOURCE_DIR}/src/Core/Theme/ThemeModeController.cpp
        ${PROJECT_SOURCE_DIR}/src/Core/Theme/SystemThemeMonitor.cpp
        ${PROJECT_SOURCE_DIR}/src/Core/SizeManager/SizeManager.cpp
        ${PROJECT_SOURCE_DIR}/src/Core/ResourceManager/ResourceManager.cpp
        ${PROJECT_SOURCE_DIR}/src/index/ContentWidget.cpp
        ${PROJECT_SOURCE_DIR}/src/index/BasicFramework.cpp
        ${PROJECT_SOURCE_DIR}/src/widget.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/ScrollArea/ScrollArea.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/ScrollArea/ScrollAreaStyle.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/ScrollBar/ScrollBar.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/ScrollBar/ScrollBarStyle.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/BannerCarouselWidget/BannerCarouselWidget.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/TypewriterLabel/TypewriterLabel.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/WaveWidget/WaveWidget.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/ProfileCard/ProfileCard.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/ProfileCard/AvatarButton.cpp

        ${PROJECT_SOURCE_DIR}/src/ImageProcessing/ImageRenderCache.cpp
        ${PROJECT_SOURCE_DIR}/src/ImageProcessing/ImageScaler.cpp

        ${PROJECT_SOURCE_DIR}/src/Widgets/MizukiCard/MizukiCard.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/SvgIcon/SvgIcon.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/CardControls/CardButton.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/PostCard/PostCard.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/CategoryBar/CategoryBar.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/Pagination/Pagination.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/SidebarCards/SidebarCards.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/SeriesCard/SeriesCard.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/CalendarCard/CalendarCard.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/MusicPlayerCard/MusicPlayerCard.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/AnnouncementCard/AnnouncementCard.cpp
        ${PROJECT_SOURCE_DIR}/src/Widgets/SiteStatsCard/SiteStatsCard.cpp
)

# 网络行为测试：使用本地 HTTP 服务验证启动配置/字体顺序与图片异步回调。
set(NETWORK_TEST_SOURCES ${TEST_SOURCES})
list(REMOVE_ITEM NETWORK_TEST_SOURCES ${PROJECT_SOURCE_DIR}/tests/tst_home.cpp)
list(APPEND NETWORK_TEST_SOURCES ${PROJECT_SOURCE_DIR}/tests/tst_network.cpp)

# 控件绘制与 Palette 依赖 qrc 内的图标与配色文件。
qt_add_resources(TEST_SOURCES "${PROJECT_SOURCE_DIR}/resource/rcc.qrc")
qt_add_resources(NETWORK_TEST_SOURCES "${PROJECT_SOURCE_DIR}/resource/rcc.qrc")

add_executable(tst_home ${TEST_SOURCES})
target_include_directories(tst_home PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(tst_home PRIVATE Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Network Qt6::QuickWidgets Qt6::Concurrent Qt6::Svg Qt6::Test)

add_executable(tst_network ${NETWORK_TEST_SOURCES})
target_include_directories(tst_network PRIVATE ${PROJECT_SOURCE_DIR}/src)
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
            "${PROJECT_SOURCE_DIR}/src/*.h"
            "${PROJECT_SOURCE_DIR}/src/*.cpp"
    )
    list(REMOVE_ITEM APP_SOURCES "${PROJECT_SOURCE_DIR}/src/main.cpp")
    qt_add_resources(APP_SOURCES "${PROJECT_SOURCE_DIR}/resource/rcc.qrc")

    add_executable(capture_home ${PROJECT_SOURCE_DIR}/tests/capture_home.cpp ${APP_SOURCES})
    target_include_directories(capture_home PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(capture_home PRIVATE Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Network Qt6::QuickWidgets Qt6::Concurrent Qt6::Svg)
endif()

