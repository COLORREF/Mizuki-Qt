# Mizuki-Qt

Mizuki-Qt 是一个使用 Qt/C++ 复刻 [LyraVoid/Shirone](https://github.com/LyraVoid/Shirone) 外观体验的个人博客项目。项目目标不是移植原项目源码，而是用完全不同的技术栈重新实现一个可在桌面端和 WebAssembly 环境运行的博客前端，并使用 Django 提供轻量后端与静态资源服务。

当前项目仍处于早期开发阶段，已经完成首页基础框架、轮播 Banner、打字机文案、波浪分隔、深浅色主题基础设施、字体/图片资源加载、Django 静态文件和图片 API，以及首页数据接入（`/api/v1` 只读接口 + Qt 端类型化解析与页面控制器）。

当前资源映射见 `resource/SHIRONE-ASSETS.md`。界面图标从参考项目使用的 Material Symbols 提取为 SVG 并编入 qrc，由 `src/Widgets/SvgIcon` 统一着色和缓存。

首页数据接入的[需求与 API 合约](docs/home-data-requirements.md)及当前实现范围已整理，后端与 Qt 客户端已完成只读数据接入。后端[示例内容集](run/server/content/shirone/README.md)包含文章、系列、瞬间、配置及图片来源清单，运行时由后端读取并序列化为 `/api/v1` 接口。

## 参考基准

Mizuki 已归档，后续尺寸参数、视觉效果及交互以其后继项目 Shirone 为准。Qt 项目名称暂保留 Mizuki-Qt。Shirone 使用 Material 3 Expressive 设计体系，Qt 端逐步对齐，尚未实现的效果不视为已经完成。

当前参考源码：`reference/Shirone`，提交 `97d62800d44c45b2e6fe534f55ba7fe5537de80b`。旧 `reference/Mizuki` 已清理；既有素材的历史来源见 `resource/MIZUKI-ASSETS.md`。参考仓库、依赖与缓存均不提交。

如果你想了解原项目，请访问：

- 当前参考项目：[Shirone](https://github.com/LyraVoid/Shirone)
- [在线演示](https://shirone.mysqil.com/) · [文档](https://docs.shirone.mysqil.com/)

## 技术栈

- C++17
- Qt 6：Core、Gui、Widgets、Network、Svg
- CMake 3.16+
- Qt for WebAssembly
- Python + Django

## 当前进度

已完成：

- 首页主体框架与响应式尺寸计算
- 文章区类别栏 UI，含首页、归档、分类数量徽标及横向滚动
- 分类、系列、标签、站点统计与日历侧栏卡片 UI 原型，包含徽标、标签换行及本地切月效果
- 音乐播放器与公告 UI 原型，音乐支持本地按钮/滑块状态展示
- 首页 Banner 图片轮播、缩放与淡入淡出
- 打字机文字组件
- 波浪形视觉组件
- 系统深浅色监听与应用主题切换基础
- 字体和首页图片资源的异步加载
- Django 后端入口、静态文件托管、首页图片接口
- 首页数据接入：`/api/v1/home`、`/api/v1/posts`、`/api/v1/calendar` 只读接口，快照缓存与统计口径
- Qt 端 `Home` 数据类型、`HomeApiClient`、`HomeController` 请求生命周期（按通道取消、乱序丢弃、分页去重、失败重试）
- 首页控件由数据驱动：分类栏筛选、文章分页、日历切月、统计/分类/系列/标签/公告/音乐/资料卡动态更新
- Windows 桌面端与 WebAssembly 运行路径的基础适配

计划中：

- 文章详情与 Markdown 渲染、文章解密
- 标签、分类、系列、归档等目标页面与导航跳转
- 搜索、评论、友链等扩展功能
- 后端配置拆分与生产部署方案
- 更完整的构建脚本和发布流程
- WebAssembly 版本的实测验证（当前未验证）

首页内容现在全部来自后端同一内容源：`ContentWidget` 通过 `HomeController` 拉取 `/api/v1/home`（含第 1 页文章）、`/api/v1/posts`（筛选与分页）、`/api/v1/calendar`（按月有文日期），控件只接收数据并发出交互意图，不在 setter 或 `paintEvent` 内发起网络请求。分类与标签卡片位于 `src/Widgets/SidebarCards`，分类和标签按参考配置排列在左侧主栏、资料卡下方，分别超过5项、6项时显示「查看全部」UI入口；站点统计和日历分别位于 `src/Widgets/SiteStatsCard`、`src/Widgets/CalendarCard`；文章区域使用 `src/Widgets/PostCard` 的有封面和无封面卡片，卡片按视口768px切换封面布局，移动封面采用内缩16px的2:1比例。封面通过 `ResourceManager::requestImage` 按 URL 请求，回调绑定控件上下文，切换文章时先清空旧图避免串位。

左侧主栏顺序为资料卡、音乐播放器、公告、分类、系列、标签；1024px以下整体置于文章区域下方，右侧统计和日历在1280px以下隐藏。音乐、公告、系列分别位于 `src/Widgets/MusicPlayerCard`、`src/Widgets/AnnouncementCard`、`src/Widgets/SeriesCard`，沿用 SidebarCard 继承方式。音乐展示信息（标题、歌手、时长、封面、默认音量）来自 `home.json` 的 `music` 段，封面按 `cover_url` 经 `requestImage` 获取；播放按钮、进度和音量仍只更新本地 UI 状态，不接音频、云歌单或 QtMultimedia。公告文案、动作按钮与关闭行为由 `announcement` 段驱动，关闭只在当前会话内隐藏（同 id 不重复出现）。系列/分类/标签条目的点击目前仅记录交互意图，目标页面尚未实现。

`CategoriesCard`、`SeriesCard`、`TagsCard` 提供 `setItems` / `setTags` 批量刷新接口，`CategoryBar` 提供 `setCategories` / `setSelectedCategory` 与 `categorySelected`、`homeRequested`、`archiveRequested` 信号，`SiteStatsCard::setItems`、`CalendarCard::setMonth/setPostDates/setToday/monthChanged` 分别承接统计与日历数据；控件只做展示与意图上报，分类筛选、分页与切月由 `HomeController` 统一调度。Live2D 暂不纳入初期开发。

下一阶段 TODO：完善 SidebarCard 的标题、内容和底部区域接口，提取分类/系列共用的计数列表及标签、索引按钮组件，并增加可继承的 SidebarCardBuilder，通过创建函数组合具体卡片，支持覆盖外壳或内容创建的扩展点。具体工作清单见 `src/Widgets/SidebarCards/SidebarCards.h`，迁移时保持现有主题配色、控件所有权及断点布局行为。

## 目录结构

```text
.
├── CMakeLists.txt
├── resource/                 # Qt 内置资源
├── docs/                     # 需求、API 合约与断点截图
├── run/
│   ├── start_server.bat      # Windows 下启动 Django 后端
│   └── server/
│       ├── blog_backend/     # Django 后端（content/service/api/serializers 分层）
│       ├── content/shirone/  # 文章、系列、瞬间与 home.json 内容源
│       ├── requirements.txt
│       └── www/              # 后端服务的前端入口、图片、字体等公开资源
├── tests/                    # Qt Test：数据解析、控制器生命周期、控件更新、断点布局
└── src/
    ├── Core/                 # 资源管理、主题控制、Home 数据层等核心模块
    ├── ImageProcessing/      # 图像处理相关代码
    ├── Widgets/              # 自定义 Qt 组件
    └── index/                # 首页基础框架与 ContentWidget 数据绑定
```

## 本地开发

Shirone 参考站点已在 `reference/Shirone` 内配置 Node 26.13.0 和 pnpm 11.28.2，默认语言为简体中文。运行时、依赖、缓存和产物均保存在该目录内，不使用全局安装：

```powershell
cd reference/Shirone
.\local-pnpm.ps1 dev --host 127.0.0.1 --port 4321
# 检查与生产预览
.\local-pnpm.ps1 check
.\local-pnpm.ps1 build
.\local-pnpm.ps1 preview --host 127.0.0.1 --port 4321
```

本地环境说明见 `reference/Shirone/LOCAL-SETUP.md`。该目录被 Git 忽略，上述命令用于当前工作区已经配置的参考环境。

准备环境：

1. 当前本机使用 Qt 6.12.1，路径为 `D:/ProgramFiles/Qt/6.12.1`，桌面套件为 `msvc2022_64`，包含 Widgets、Network、Svg 模块。
2. 如需构建 WebAssembly 版本，安装 Qt WebAssembly kit 和 Emscripten 环境。
3. 安装 Python，并在 `run/server` 下安装后端依赖。

后端依赖安装示例：

```powershell
cd run/server
python -m venv .venv
.\.venv\Scripts\python -m pip install -r requirements.txt
```

启动后端：

```powershell
cd run
.\start_server.bat
```

或直接运行：

```powershell
cd run/server
python manage.py runserver 0.0.0.0:8000
```

Qt 升级后应重新配置 CMake，避免缓存继续引用旧套件。本次已将桌面构建缓存和本地 IDE 运行路径更新至 6.12.1。在 MSVC 开发者 PowerShell 中可执行：

```powershell
cmake -S . -B cmake-build-release -U "Qt6*_DIR" -U "WINDEPLOYQT_EXECUTABLE"
cmake --build cmake-build-release -j 4
```

构建 Qt 项目：
```text
WebAssembly：暂时只支持 single-threaded 编译，推荐在Qt Creator 中选择 WASM 构建套件进行编译，其他IDE配置极其繁琐，不做推荐
Windows：跟随个人喜好，在不同 IDE 中选择使用 MSVC（推荐）或 MinGW 编译
```

WebAssembly 构建产物会在构建后自动复制到 `run/server/www`，再由 Django 服务提供访问。当前仓库不会提交 Python 运行时、CMake 构建目录、本地数据库和 WebAssembly 生成产物。

### 测试

后端内容解析、统计口径与 HTTP 合约测试：

```powershell
cd run/server
.\.venv\Scripts\python -m django test blog_backend
```

Qt 端数据解析、请求生命周期（乱序/取消/分页去重与跨修订重同步/失败重试）、控件更新与断点布局测试：

```powershell
cmake -S . -B cmake-build-release -DMIZUKI_BUILD_TESTS=ON
cmake --build cmake-build-release --config Release --target tst_home tst_network
$env:PATH = "D:/ProgramFiles/Qt/6.12.1/msvc2022_64/bin;" + $env:PATH
$env:QT_QPA_PLATFORM = "offscreen"
.\cmake-build-release\tests\tst_home.exe
```

真实网络用例（绝对截止时间、图片超时/失败、上下文销毁、真实在途请求期间页面销毁、同路径媒体版本失效；自带本地 HTTP 服务，无需启动 Django）：

```powershell
.\cmake-build-release\tests\tst_network.exe
```

断点/主题截图工具（可选，输出到 `cmake-build-release/screenshots`，需要后端已启动）：

```powershell
cmake -S . -B cmake-build-release -DMIZUKI_BUILD_TESTS=ON -DMIZUKI_BUILD_CAPTURE_TOOL=ON
cmake --build cmake-build-release --config Release --target capture_home
$env:QT_QPA_PLATFORM = "offscreen"
.\cmake-build-release\tests\capture_home.exe cmake-build-release\screenshots                 # 数据态（整页）
.\cmake-build-release\tests\capture_home.exe cmake-build-release\screenshots --loading       # 加载态（配合慢后端）
.\cmake-build-release\tests\capture_home.exe cmake-build-release\screenshots --error         # 后端不可用
.\cmake-build-release\tests\capture_home.exe cmake-build-release\screenshots --calendar-error # 日历局部错误
```

后端内容源与公开资源目录可通过 `SHIRONE_CONTENT_ROOT`、`SHIRONE_WWW_ROOT` 覆盖，默认分别为 `run/server/content/shirone` 与 `run/server/www`。

## 开源协议

Qt 界面采用 C++ 重新实现。现有部分素材复制自旧 Mizuki，来源记录见 `resource/MIZUKI-ASSETS.md`；后续视觉基准为 Shirone。

仓库代码采用 MIT License 发布。项目中使用的字体、图片、Qt、Django 等第三方内容遵循其各自许可证。

## 致谢

- [LyraVoid/Shirone](https://github.com/LyraVoid/Shirone)：视觉与体验参考来源。
- Qt、Django 以及相关开源生态。
