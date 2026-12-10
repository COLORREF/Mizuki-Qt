# Windows 本机 WASM 构建与测试

## 项目与近期提交

项目是 Qt Widgets/C++17 博客前端，使用 Core、Gui、Widgets、Network、Svg。
`ResourceManager` 异步下载字节，`AppResources` 解析配置、注册字体并解码图片；
`BasicFramework` 等待资源初始化后创建首页。内容通过 Python 在部署前导出，
分类、分页、日历切月在客户端处理。Django 只托管公开的静态站点。

本次工作基于 `d774782`，重点检查了以下提交：

- `d774782`：分页控件对齐参考文章区，修复切页后页码消失。
- `07c8cb1`：移除业务 API，切换到静态 JSON，并统一资源加载职责。
- `492dc54`：接入首页数据和动态控件，是静态架构调整的前置实现。
- `b36c32f`：新增首页类别栏，升级到 Qt 6.12.1。

原构建强制覆盖 `CMAKE_PREFIX_PATH` 为 MSVC 路径，WASM 产物也覆盖同一个
`run/server/www`。现已尊重指定的工具链，并按套件隔离构建和发布目录。

## 工具链

- Qt：`D:\ProgramFiles\Qt\6.12.1`，使用 `wasm_singlethread`、`wasm_multithread`。
- Host Qt：同版本 `msvc2022_64`，仅提供 moc/rcc 等本机工具。
- Emscripten：`D:\ProgramFiles\emsdk`，已安装并激活 **5.0.5**。
- CMake、Qt 自带 Ninja；Python 使用 `run/server/.venv`。

版本依据：[Qt 6.12 WebAssembly 文档](https://doc.qt.io/qt-6.12/wasm.html)。
安装来源：[官方 emsdk 仓库](https://github.com/emscripten-core/emsdk)。

重装示例：

```powershell
git clone https://github.com/emscripten-core/emsdk.git D:\ProgramFiles\emsdk
Set-Location D:\ProgramFiles\emsdk
.\emsdk.bat install 5.0.5
.\emsdk.bat activate 5.0.5
```

构建脚本自动导入 SDK 环境并检查版本，无需永久修改系统 PATH。Emscripten 会
写入自身安装目录中的环境文件和缓存，执行账户需要对该目录有写权限。

## 编译

从项目根目录执行：

```powershell
.\run\build-wasm.ps1                      # 两种套件，Release，4 个并行任务
.\run\build-wasm.ps1 -Kit singlethread
.\run\build-wasm.ps1 -Kit multithread
```

可覆盖 `-QtRoot`、`-EmsdkRoot`、`-HostQt`、`-Python` 和 `-Jobs`。
脚本遇到配置、编译或静态导出失败会立即报错。输出：

| 套件 | 构建缓存 | 完整公开站点 |
| --- | --- | --- |
| 单线程 | `build/wasm-singlethread/` | `build/wasm-singlethread/site/` |
| 多线程 | `build/wasm-multithread/` | `build/wasm-multithread/site/` |

每个站点包含自定义入口、对应套件的 JS/WASM/qtloader、config/ 下的 JSON、字体及图片。
JSON 配置统一位于 config/；其中媒体路径相对站点入口目录解析。
`build_static.py` 在复制公开资源后重新生成 JSON；原稿和后端代码不发布。
Qt 6.12/Emscripten 5.0.5 的当前输出使用 JS 内置的 worker 引导逻辑，无独立
`.worker.js`。不要混用不同套件的 JS、WASM 和 qtloader。

直接调用 CMake 时，通过对应 kit 的 `qt.toolchain.cmake`、`QT_HOST_PATH`
配置交叉编译；`MIZUKI_WASM_DEPLOY_DIR` 默认是构建目录下的 `site`。
CMake 只发布运行时产物；完整资源准备由 PowerShell 脚本完成。

## Django 托管

分别在两个终端执行：

```powershell
.\run\serve-wasm.ps1 -Kit singlethread    # http://127.0.0.1:8001/
.\run\serve-wasm.ps1 -Kit multithread     # http://127.0.0.1:8002/
```

可用 `-Port` 指定端口。服务仅监听本机回环地址，Ctrl+C 停止。
脚本使用环境变量 `MIZUKI_WWW_ROOT` 指向相应站点；原有
`start_server.bat` 默认仍托管 `run/server/www`，适合桌面开发资源预览。

中间件为 HTML、JS、WASM、资源及错误响应设置：

```text
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
Cross-Origin-Resource-Policy: same-origin
```

WASM 使用 `application/wasm`。多线程依赖安全上下文及跨源隔离，本机
`http://127.0.0.1` 可用于测试；远程部署须使用 HTTPS 并保留这些响应头。
普通 `python -m http.server` 默认没有这些头，不能直接用于多线程版。

## 自动检查

保持两个服务运行，从项目根目录执行：

```powershell
.\run\server\.venv\Scripts\python.exe run/check-wasm.py
# 也可以传入一个或多个自定义站点 URL
```

检查各站点 16 个入口/运行时/配置资源、隔离响应头、JS/WASM MIME、
WASM 魔数及多页文章数据。此脚本不替代浏览器交互测试。

后端回归：

```powershell
Set-Location run/server
.\.venv\Scripts\python.exe manage.py test blog_backend
.\.venv\Scripts\python.exe -m unittest test_build_static test_generate_config_catalog
```

## 2026-12-10 本机实测

| 检查 | 单线程 | 多线程 |
| --- | --- | --- |
| Qt 6.12.1 Release 编译 | 通过 | 通过 |
| WASM 文件大小 | 20,124,423 字节 | 20,429,232 字节 |
| Django HTTP 自动检查 | 通过 | 通过 |
| 本机 Edge 启动与渲染 | 通过 | 通过 |
| 配置、字体、Banner、封面加载 | 通过 | 通过 |
| Examples 分类筛选与滚动 | 通过 | 通过 |
| 从第 1 页切到第 2 页，文章内容更新 | 通过 | 通过 |
| 测试时捕获的浏览器 error/warn 日志 | 无 | 无 |

两个版本均使用 20 篇公开文章进行测试。多线程 JS 启用共享内存和默认 4 个
pthread worker 池，浏览器能成功完成 Qt 启动。此结果只验证多线程套件可用，
不代表应用业务逻辑已并行化，也未测量性能提升。默认 Edge 窗口实测，尚未
覆盖其他浏览器、所有断点、系统主题切换或远程 HTTPS 部署。

Python 静态生成/配置枚举 11 项测试、Django 4 项测试通过。新增 Django 用例
覆盖独立发布根目录、隔离响应头、WASM MIME、路径越界拒绝。

构建存在两类非致命警告：Qt 自动探测可选 VirtualKeyboard/QML 插件时找不到
protobuf `protoc`；多线程链接时提示 `-pthread + ALLOW_MEMORY_GROWTH` 可能
降低非 WASM 代码性能。两种构建均以退出码 0 完成，未额外安装无关模块。
