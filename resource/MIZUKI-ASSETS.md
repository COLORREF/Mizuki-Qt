# 既有 Mizuki 素材来源记录

后续开发唯一参考项目为 [LyraVoid/Shirone](https://github.com/LyraVoid/Shirone)。下表仅记录当前已复制素材的真实历史来源，不代表继续采用旧项目的设计参数。

历史来源：[已归档的 LyraVoid/Mizuki](https://github.com/LyraVoid/Mizuki)，提交 `dbdd3eb039e5e92f9375f5f8f79c3589cdf6ca16`。复制的资源用于当前 Qt 外观复刻；旧参考仓库已删除，上游仓库许可副本保存在 `resource/licenses/Mizuki/`；素材仍需结合各自来源说明。发布时需逐项确认图片与字体的授权。

替换前的 Qt 资源和文案可从本仓库提交 `0b5e24320d3828d5af948d8bcd7e12e938252b45` 恢复。对应路径包括 `resource/image/`、`run/server/www/Images/`、`run/server/www/font/`、`resource/Profiles/Profile.json`、`src/index/BasicFramework.cpp` 和 `src/Widgets/TypewriterLabel/TypewriterLabel.cpp`。其中旧首页图片、头像与字体用于服务端加载及网络失败回退；旧源码含标题和打字机文案。恢复时按需从该提交提取单个文件，避免覆盖此后其他修改。

| Qt 资源 | 上游来源 | 用途 |
| --- | --- | --- |
| `run/server/www/Images/Homepage/1.webp` 至 `4.webp` | `src/assets/public/assets/desktop-banner/` | 桌面首页轮播，由 Django 提供 |
| `run/server/www/Images/MobileBanner/1.webp` 至 `4.webp` | `src/assets/public/assets/mobile-banner/` | 移动端 Banner 资源，供后续响应式切换使用 |
| `resource/image/1.webp`、`2.webp` | 同桌面 Banner 前两张 | 网络失败时的内置回退图 |
| `run/server/www/Images/Profile/avatar.webp`、`resource/image/Mizuki/avatar.webp` | `src/assets/images/avatar.webp` | 个人资料头像与内置回退图 |
| `run/server/www/font/Mizuki/ZenMaruGothic-Medium.ttf`、`loli.ttf` | `src/assets/fonts/` | 首页字体及 CJK 字形资源 |

首页标题、副标题对应上游 `src/config/siteConfig.ts` 的 `banner.homeText`；姓名和简介对应 `src/config/profileConfig.ts`。Qt 资料卡现显示头像、姓名与简介，社交按钮仍待实现。
