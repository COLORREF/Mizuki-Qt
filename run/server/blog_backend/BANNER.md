# Banner 图片清单

GET /api/home/banner?viewport=desktop&theme=light

viewport 支持 desktop/mobile，theme 支持 light/dark。响应只有 images 数组，每项只有 url。配置位于 banner_images.json，数组顺序就是播放顺序；无需连续编号或固定格式。修改配置后下一次请求立即生效。

示例图片来自 Qt 历史提交 2d34a65 的 Homepage 与 MobileBanner，各四张，1/2 分配浅色，3/4 分配深色。这是验证分组行为的示例分配，不代表上游原本就按主题划分。许可来源见 resource/MIZUKI-ASSETS.md。

Qt 启动、跨越1024px、主题切换时重新请求，不缓存场景清单。当前每组两张，先下载当前清单全部图片，再整体替换显示，播放时复用内存中的图像。更新期间保持旧画面；迟到批次不覆盖新场景；部分下载失败跳过，全部失败使用内置图片。

客户端自行决定单图静态、多图6秒轮播、1.2秒淡入淡出和隐藏时停止。接口不包含动画参数。此初期实现适合小清单；大量图片时需改为按需加载和容量限制。
