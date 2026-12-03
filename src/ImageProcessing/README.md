# 图片处理职责

- ImageScaler：无状态 QImage 算法。输入逻辑目标尺寸、DPR、Cover/Contain 与0～1裁切位置，输出携带 DPR 的图像。缩小始终使用 SmoothTransformation。
- ImageRenderCache：GUI线程使用的单图缓存，保存原图和一个 QPixmap 结果。原图更换会失效；尺寸、DPR、模式与位置相同时复用。没有网络、计时器或控件依赖。
- FImage：现有模糊、灰度和噪声滤镜包装。保留接口，保留 OpenCV.js 桥接代码并继续使用 #if 0 禁用；不管理显示缓存。
- 控件：负责100ms尺寸防抖、DPR事件、动画和绘制。paintEvent 只使用已有缓存；等待更新时可临时拉伸旧缓存。

头像使用一个缓存，Banner 使用两个槽位并按最大缩放倍率预留像素，淡出完成后复用旧槽位预加载下一张。网络加载继续由 ResourceManager 负责。未来后台计算只运行 QImage 算法，QPixmap 转换仍留在 GUI 线程。
