# 本机 WASM 构建与静态预览

依赖路径在本机 `CMakeUserPresets.json` 中配置。CLion 中选择
`wasm-singlethread` 或 `wasm-multithread` profile，重新加载 CMake 并构建。
不再需要额外的 WASM 构建脚本。

```powershell
# 修改文章或静态配置后单独导出内容；C++/QML 构建不会执行此步骤。
.\run\server\.venv\Scripts\python.exe run/server/build_static.py --output run/server/www
.\run\serve-wasm.ps1
.\run\server\.venv\Scripts\python.exe run/check-wasm.py
```

统一访问 http://127.0.0.1:8000/。桌面程序通过同一端口读取配置和媒体。
Django 只提供静态资源，不提供首页业务 API。start_server.bat 也使用同一8000端口，
两种启动方式选一个即可。

CMake 的 WASM POST_BUILD 将 Mizuki-Qt.js、Mizuki-Qt.wasm、qtloader.js 复制到
`run/server/www/`，不按套件分发布目录，以最后一次编译为准。编译缓存仍分别保存在
`build/wasm-multithread`、`build/wasm-singlethread`，由所选 profile 决定。

公开 JSON 位于 `www/config/`，图片、字体在 `www/Images/`、`www/font/`。
生成脚本更新配置后即可预览；C++ 或内置资源变化需要重新编译。
最终静态托管仅发布 www/，不需要 Django。多线程依赖安全上下文及 COOP/COEP，
本机 Django 中间件提供隔离头；GitHub Pages 的 Service Worker 隔离方案在
COLORREF.github.io 测试仓库中维护。

先前两种套件均通过本机 Edge 渲染、分类、分页测试。新增 SVG 波浪实验的测试结果
另见 banner-waves.md。编译时可选插件的 protoc 探测及 pthread+内存增长警告不影响
当前构建成功，但不代表多线程已带来业务性能收益。

QQuickWidget 轮播实验：背景 Quick 视图作为普通 QWidget 容器的独立底层子控件，
标题及 SVG 波浪由容器布局管理。桌面已使用真实图片完成 GPU 截图验证。
链接成功后自动将 JS/WASM/qtloader 复制到 run/server/www；默认构建还会执行
`deploy_wasm`，因此发布目录缺失文件时，即使没有重新链接也会补齐。
也可执行 `cmake --build build/wasm-multithread --target deploy_wasm` 单独同步。
