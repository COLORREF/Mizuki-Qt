# 本机 WASM 构建与静态预览

Qt 6.12.1 位于 `D:/ProgramFiles/Qt/6.12.1`，Emscripten 5.0.5 位于
`D:/ProgramFiles/emsdk`。构建脚本自动导入 SDK 环境，默认使用 wasm_multithread。

```powershell
.\run\build-wasm.ps1
.\run\serve-wasm.ps1
.\run\server\.venv\Scripts\python.exe run/check-wasm.py
```

统一访问 http://127.0.0.1:8000/。桌面程序通过同一端口读取配置和媒体。
Django 只提供静态资源，不提供首页业务 API。start_server.bat 也使用同一8000端口，
两种启动方式选一个即可。

CMake 的 WASM POST_BUILD 将 Mizuki-Qt.js、Mizuki-Qt.wasm、qtloader.js 复制到
`run/server/www/`，不按套件分发布目录，以最后一次编译为准。编译缓存仍分别保存在
`build/wasm-multithread`、`build/wasm-singlethread`；需要时可传 `-Kit singlethread`。
`-QtRoot`、`-EmsdkRoot`、`-HostQt`、`-Python`、`-Jobs` 可覆盖本机默认配置。

公开 JSON 位于 `www/config/`，图片、字体在 `www/Images/`、`www/font/`。
生成脚本更新配置后即可预览；C++ 或内置资源变化需要重新编译。
最终静态托管仅发布 www/，不需要 Django。多线程依赖安全上下文及 COOP/COEP，
本机 Django 中间件提供隔离头；GitHub Pages 的 Service Worker 隔离方案在
COLORREF.github.io 测试仓库中维护。

先前两种套件均通过本机 Edge 渲染、分类、分页测试。新增 SVG 波浪实验的测试结果
另见 banner-waves.md。编译时可选插件的 protoc 探测及 pthread+内存增长警告不影响
当前构建成功，但不代表多线程已带来业务性能收益。
