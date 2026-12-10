# 图片处理职责

- ImageScaler：无状态 QImage 算法。输入逻辑目标尺寸、DPR、Cover/Contain 与0～1裁切位置，输出携带 DPR 的图像。缩小始终使用 SmoothTransformation。
- ImageRenderCache：GUI线程使用的单图缓存，保存原图和一个 QPixmap 结果。原图更换会失效；尺寸、DPR、模式与位置相同时复用。没有网络、计时器或控件依赖。
- FImage：现有模糊、灰度和噪声滤镜包装。保留接口，保留 OpenCV.js 桥接代码并继续使用 #if 0 禁用；不管理显示缓存。
- 控件：负责100ms尺寸防抖、DPR事件、动画和绘制。头像绘制使用已有缓存；Banner 使用 QQuickWidget 场景中的 Image，通过 scale 和 opacity 实现缩放与混合。

头像使用一个缓存，Banner 使用两个槽位并按最大缩放倍率预留像素，淡出完成后复用旧槽位预加载下一张。网络加载继续由 ResourceManager 负责。AppResources 收到图片字节后通过 QtConcurrent::run 在后台解码。GUI 线程先查询当前 QPA 后端的 ThreadedPixmaps 能力：支持时后台直接生成 QPixmap，不支持时返回 QImage 并在 GUI 转换。QFutureWatcher 完成后在 GUI 线程发送原有 imageReady 信号，控件接口不变。请求者在解码期间销毁时丢弃结果；无效图片不发送信号。缓存缩放仍在 GUI 线程；Banner 动画由 Qt Quick 场景图绘制。

ThreadedPixmaps 检测使用 Qt6::GuiPrivate 的 QPA 接口，需要与 Qt 版本配套。已核对本机 Qt 6.12.1 的 QWindowsIntegration 和 QWasmIntegration 源码，两者均固定返回 true；这不是显卡或浏览器硬件能力。多线程 WASM 本身仍要求浏览器支持 SharedArrayBuffer 和跨源隔离。
