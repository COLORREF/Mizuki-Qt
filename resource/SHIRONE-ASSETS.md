# Shirone 资源映射

来源：LyraVoid/Shirone `97d62800d44c45b2e6fe534f55ba7fe5537de80b`。

- `Images/Homepage/1.webp`：`src/assets/images/banner/desktop/1.webp`，桌面 Banner。
- `Images/MobileBanner/1.webp`：`src/assets/images/banner/mobile/1.webp`，移动 Banner 资源（当前客户端尚未切换移动图片）。
- `Images/Profile/avatar.webp` 与内置 `image/Shirone/avatar.webp`：`src/assets/images/demo-avatar.webp`，头像及离线回退。
- 内置 `image/1.webp`、`2.webp`：同一张默认桌面 Banner，兼容现有双缓冲回退入口。
- `font/Shirone/Yozai-Medium.ttf`：上游本地字体，用于 CJK 字形；Outfit 400/500/700 来自上游锁定的 @fontsource/outfit 包，将 WOFF 容器解压还原为 Qt 桌面支持的 TrueType 格式（字形及字体表不变），应用默认字体为 Outfit。
- 标题和资料卡对应 siteConfig/profileConfig；打字机内容经核对与新参考一致。

旧素材可从 Qt 提交 `2d34a65` 恢复，历史来源见 MIZUKI-ASSETS.md。本次未引入未使用的图标、文章图片和音频。字体回退与浏览器的逐字符 CSS 字体栈仍需视觉验证。
