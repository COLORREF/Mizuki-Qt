# Shirone 资源映射

来源：LyraVoid/Shirone `97d62800d44c45b2e6fe534f55ba7fe5537de80b`。

- `Images/Homepage/1.webp`：`src/assets/images/banner/desktop/1.webp`，桌面 Banner。
- `Images/MobileBanner/1.webp`：`src/assets/images/banner/mobile/1.webp`，移动 Banner 资源（当前客户端尚未切换移动图片）。
- `Images/Profile/avatar.webp`：`src/assets/images/demo-avatar.webp`，后端头像资源。
- `font/Shirone/Yozai-Medium.ttf`：上游本地字体，用于 CJK 字形；Outfit 400/500/700 来自上游锁定的 @fontsource/outfit 包，将 WOFF 容器解压还原为 Qt 桌面支持的 TrueType 格式（字形及字体表不变），应用默认字体为 Outfit。
- 标题和资料卡对应 siteConfig/profileConfig；打字机内容经核对与新参考一致。

旧素材可从 Qt 提交 `2d34a65` 恢复，历史来源见 MIZUKI-ASSETS.md。本次未引入未使用的图标、文章图片和音频。字体回退与浏览器的逐字符 CSS 字体栈仍需视觉验证。

Banner 与头像均从后端加载，Qt 资源包仅保留配色和资料配置。

- 文章 UI 原型封面 `run/server/www/Images/Posts/guide-cover.jpeg` 复制自参考项目 `src/content/posts/guide/cover.jpeg`，通过临时接口 `/api/demo/post-cover` 提供；沿用参考项目许可，不嵌入 Qt 资源包。

- 音乐 UI 原型封面 `run/server/www/Images/Music/dazbee.webp` 复制自参考项目 `src/assets/images/music/dazbee.webp`，通过临时接口 `/api/demo/music-cover` 提供，沿用上游素材许可；曲目标题、歌手和时长参照 `src/data/music.ts`。本轮未复制音频。

- Qt内置图标位于 `resource/icons/MaterialSymbols`，从参考环境 `@iconify-json/material-symbols` 1.2.101 中提取当前用到的25项SVG，路径保持原样。Google Material Symbols 使用 Apache-2.0，许可副本位于 `resource/licenses/MaterialSymbols/LICENSE`，详细映射见 `SvgIcon.cpp`。

- CategoryBar 的首页图标提取为 `home.svg`，对应参考 `CategoryBar.astro` 中的 `material-symbols:home`。
