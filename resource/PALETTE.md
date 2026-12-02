# 颜色管理

Palette 是所有控件的取色入口。ThemeModeController 管理明暗状态；Palette 解析 ColorRole 并发送 appColorChange；控件更新 QPalette、样式或绘制缓存。

- ShironeSchemes.json：参考提交 97d6280 的 mc-utils.ts 生成的 360 个整数色相 × 明暗 HCT 色表，TonalSpot / 2025，种子 chroma=60、tone=50。
- ColorProfile.json：默认色相315、语义角色映射和固定色。页面浅色=surfaceContainerLow、深色=surface；卡片浅色=surfaceContainerLowest、深色=surfaceContainerHigh。
- ColorRole：公开 Material 角色和兼容现有控件的语义别名。新增应用角色时同时注册 JSON 映射，遗漏会在加载时报告。
- 文本使用 OnSurface / OnSurfaceVariant；DeepText 对应 OnPrimary，仅供主色背景上的文字。不可用作普通正文。
- 固定色采用 #RRGGBB 或 #RRGGBBAA。Banner 白字和阴影、滚动条透明色也集中注册。

生成入口：tools/export-shirone-colors.mjs。需要已配置的 reference/Shirone；用其 esbuild 将入口 bundle 为 ESM（保存在 tools 下以保留输出相对路径），再用其 Node 执行。运行客户端无需 Node 或参考仓库。

当前只覆盖参考默认 TonalSpot / 2025；其他配色风格、规范和连续小数色相未接入。浏览器持久化的色相设置需与 Qt 相同才可直接比较。后续可替换为原生 HCT 计算器，保留 Palette 对外接口及语义映射。
