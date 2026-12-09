# 首页数据接入需求与实施方案

版本：v1，2026-12-09。本文保留首页数据接入的原始需求、API合约和实施设计；当前已实现范围及验证结果见第9节。

## 1. 目标与范围

把已实现首页从静态示例切换成同一后端内容集驱动，并支持重复加载、分类筛选、文章分页、日历切月及局部更新。保留现有视觉、主题、色相、字体、SVG 与断点规则，不重新设计 UI。

本阶段完成只读数据闭环。文章详情、Markdown/MDX 渲染、解密、登录、内容编辑写入、搜索、评论、音乐实际播放、远程歌单、Live2D、完整归档/标签/系列页面不在范围内。按钮可以发出带稳定 ID 的意图信号；未实现页面不做伪跳转。公告关闭仅为本次页面会话状态。音乐仍为展示原型，不能以按钮图标变化宣称已播放音频。

后续编辑功能通过重新加载快照和控件 setter 接入，本阶段不提前实现通用 CRUD 框架、数据库 ORM 模型或 WebSocket。侧栏 Builder 重构仍是已有 TODO，不作为数据接入的前置条件。

## 2. 已核对的实现入口

| 当前入口 | 现状及改造边界 |
| --- | --- |
| `src/index/ContentWidget.cpp` | 构造首页，硬编码三篇文章、分类、系列、标签、统计及日历日期；应改为持有控件引用并应用数据 |
| `Widgets/CategoryBar` | 构造分类按钮、独占选中及横向滚动；缺稳定 ID、替换数据和选中通知 |
| `Widgets/PostCard` | `PostCardData` 使用展示字符串，只有 `setCover/setCompact`；缺元数据更新与封面请求关联 |
| `Widgets/SidebarCards`、`SeriesCard` | 构造时创建列表；系列复用 CategoriesCard，缺动态更新入口 |
| `ProfileCard` | 直接读取 qrc Profile.json，并在构造函数发头像请求；应改为数据与图片注入 |
| `MusicPlayerCard/AnnouncementCard` | 曲目、公告大多构造时固定，音乐封面可更新；需可更新元数据 |
| `SiteStatsCard/CalendarCard` | 固定输入构造；日历内部切月但没有向页面通知、没有更新日期集合接口 |
| `Core/ResourceManager` | 字体、头像、Banner、临时封面请求；保持媒体职责，不加入 JSON 文章业务 |
| `Core/ResourcePath.h` | Windows 基址与 WASM 相对路径；集中定义 API 地址和 URL 解析 |
| `run/server/blog_backend/views.py`、`urls.py` | 少量 Django 视图和 www 静态兜底，无内容解析/统计层 |

尺寸规则不可改变：文章形态按**页面视口** 768px 切换；1024px 以下左栏位于文章之后；1280px 以下隐藏右栏；左栏顺序资料、音乐、公告、分类、系列、标签。分类/系列预览上限 5，标签上限 6，超出才显示查看全部；CategoryBar 使用完整分类集合。参考 `ResponsiveLayout`、`UiMetrics` 和当前各卡片高度计算。

## 3. R1：资源与内容单一来源

已准备 `run/server/content/shirone`，具体复制清单见其 README 与 manifest。文章、瞬间、系列和片段保持私有；图片位于 `www/Images/Posts` 等公开目录。没有修改现有业务接口，旧封面 URL 保持可用。

实施步骤：

1. 在后端增加内容加载层，读取 `.md/.mdx` 文件开头的 YAML frontmatter，用安全 YAML 解析器；只解析文件首部，正文中的示例 YAML 不可误作元数据。依赖明确写入 requirements，不能假定环境已有。
2. 建议 `content_repository.py` 负责磁盘读取、frontmatter 校验与路径解析，`home_service.py` 负责筛选排序及汇总，`serializers.py` 负责公开 JSON 投影；视图只处理参数、HTTP 与调用。可按项目规模合并小模块，不能把所有逻辑堆在 views.py。
3. 文章稳定 ID 取相对于 posts 的路径，去除扩展名及末尾 `/index`，如 `guide`、`image-grid-demo`。重复 ID（如 guide.md 与 guide/index.md）视为配置错误。系列 ID 为文件名。分类/标签 ID 建议对 NFC 规范化后的名称计算 SHA-256 前 16 位并加 `category-`/`tag-` 前缀，检测冲突；名称不用于 URL 拼接。未来重命名保留 ID 属于正式管理系统迁移事项。
4. 配置 `home.json` 是此内容集的运行配置来源；`upstream-config` 只作来源证据。不要在 Python、C++、JSON 各维护一份相同示例。
5. 图片映射必须基于已知内容根目录，解析后不能越界；仅输出 `/Images/...` URL。以 `guide/index.md` 的 `./cover.jpeg` 映射到 `/Images/Posts/guide/cover.jpeg`。磁盘不存在的封面记录诊断并输出 null，不生成一定 404 的 URL。
6. 第一次请求建立不可变内容快照；显式重新加载或源文件 mtime/大小变化后重建（开发阶段每请求检查小型清单即可）。成功后整体替换，失败保留上一份有效快照；首次失败返回 503。不要每个控件请求都重复解析正文、执行 Node/Astro，也不需要数据库和复杂缓存服务。

验收：切断 reference 目录依赖后服务仍可运行；草稿/加密原文无法通过 URL 读取；相对封面映射正确；原文件、配置更新可触发新快照；异常信息含文件路径和字段，公共响应不泄露磁盘路径。

## 4. R2：内容与统计口径

所有列表、分类、标签、系列、日历、统计从同一快照派生。截图中的数量和 C++ 示例数字不是验收真值。

| 项目 | 明确规则 |
| --- | --- |
| 可列出文章 | `draft != true` 且 `hidden != true`；缺字段默认为 false。公开 API 始终排除，开发模式也不放开。未来日期按站点时区尚未到发布时刻则不列出（本期明确采用的发布规则） |
| 时间 | 站点时区 Asia/Shanghai；只有日期时解释为当地零点；响应时间戳使用带偏移 RFC3339，日期用 YYYY-MM-DD，月用 YYYY-MM |
| 排序 | 置顶优先，然后发布时间降序，再 ID 升序作为稳定兜底；分页、筛选均使用此顺序，不受目录枚举顺序影响 |
| 分类 | 显式非空 category 优先，缺省采用关联系列的 defaultCategory，再无则“未分类”；每篇仅一个分类；同一规范名称使用同一 ID |
| 标签 | 去首尾空白、NFC 规范化、单篇去重，保留大小写；按规范名称排序（Unicode 码点升序，跨端一致），仅计可列出文章 |
| 分类集合 | 名称 Unicode 码点升序；count 为完整可列出集中的文章数，不随当前分页和筛选改变。客户端可本地翻译展示名，不能把 Guides 和“指南”识别成两种后台分类 |
| 系列 | 从 series 定义读取名称和默认分类，关联可列出文章计算 count；仅返回有可列出文章的系列，名称排序。与上游可能包含空系列的统计行为差异明确为本期口径 |
| 加密文章 | 可以展示公开标题、标签、分类、置顶和锁；若 hideHomeContent=true，description 使用固定提示，word_count=null，cover_url=null。任何响应不得返回 password/passwordHint、原文或解密材料 |
| 字数 | 在服务端统一计算并给出整数，不使用 C++ 示例。建议 Markdown 解析为文本后计汉字/日文假名/韩文单字符，连续拉丁字母数字视作一个词；去 frontmatter、代码块、HTML/MDX 标签、import/export 和 URL，保留可见链接文字。MDX 不执行；扩展语法只提取可见文本。为该口径写中英混排样例测试，不宣称与 Astro remark-reading-time 完全一致 |
| 总字数 | sum(可列出文章公开 word_count)，null 不累加。本期不从受隐藏正文推算公开总字数；与上游可能计入加密正文的总字数有意不同 |
| 瞬间数量 | 读取 moments 元数据，排除 draft/hidden/尚未发布，去重 ID；不需要瞬间页面或正文 API |
| 运行天数 | 最早可列出文章的发布日到站点当日的自然日差，最小 0；空站为 0。不沿用示例 128，也不以进程启动时间计算 |
| 最近更新 | 可列出文章的 published/updated 最大值；不计文件 mtime，不计瞬间；空站 null。客户端将日期格式化为今天/昨天/N天前或绝对日期 |
| 日历 | 按站点时区的文章**发布日期**聚合，返回当月每天 count；不按 updated，不被 CategoryBar 的当前筛选影响；一天多篇只画一个标记 |

后端解析未来的 `publishedAt/updatedAt` 时优先使用精确时间字段，否则使用 `published/updated`。必填标题或发布日期无效应报告内容错误，不能静默猜成今天。MDX/片段只是原始资料，首页摘要优先 description；没有 description 时从已清洗的公开正文取前 160 个 Unicode 字符，加密隐藏正文使用提示。

验收：以独立测试夹具覆盖草稿、hidden、未来日期、置顶同日排序、系列默认分类、标签去重、中英文计数、跨时区日期、空站和加密脱敏；实际样本的统计必须能从列出集重算验证。

## 5. R3：API 合约 v1

### 通用约定

新接口统一 `/api/v1`，GET，不带末尾斜杠。UTF-8 JSON，snake_case，数字用 JSON number、布尔用 boolean、缺可选单值用 null、空集合用 []，不要混用空字符串。URL 为站点根相对路径，不返回 D 盘路径或 localhost 地址。客户端在网络边界解析 DTO，不让 QJsonObject 进入绘制控件。

成功响应统一 `{ "schema_version": 1, "revision": "<内容快照哈希>", "data": ... }`。revision 为公开配置、元数据、源内容及资源清单变化导出的不透明字符串。`today` 每日变化不强制重建原文缓存，相关响应 ETag 必须包含日期和查询参数，不可仅用 revision。

错误响应 `{ "error": { "code": "invalid_parameter", "message": "Invalid month", "field": "month" } }`，可选 field 为 null。400 参数错误，404 未知分类/标签/系列，405 非 GET，503 内容源不可用；意外异常返回通用 500 并记录服务端详情。首次实现 JSON 使用 Cache-Control: no-cache，允许 ETag/304；若尚未实现 ETag，应正常返回完整 200，不伪造 304。所有 v1 路径（包括未知路径）须在静态兜底之前处理。

| 地址 | 参数 | data 内容 |
| --- | --- | --- |
| `/api/v1/home` | 无 | 首页配置、完整分类/标签/系列、统计和首屏文章分页；用于一次初始化 |
| `/api/v1/posts` | page 默认1，page_size 默认10，1..50；可选 category_id、tag_id、series_id | 与 home.posts 相同分页结构；筛选取交集；超出末页返回空 items、真实 total、has_more=false |
| `/api/v1/calendar` | month 必填，严格 YYYY-MM，年份 0001..9999 | 指定月有文章的日期与数量；没有文章返回空 days |

不另建每个卡片一个请求。首页刷新重取 home；分类切换/分页只请求 posts；切月只请求 calendar。查看全部分类/系列/标签先消费已有完整集合并发出意图信号，完整目标页留后续。本期不提供编辑 API。

### home.data 字段

| 字段 | 类型/内容 |
| --- | --- |
| timezone、today | string，IANA 时区与服务端站点当天日期 |
| home_text | `{title: string, subtitles: string[]}`；静态打字机参数保留客户端现有值 |
| profile | `{name: string, bio: string, avatar_url: string或null}`；bio 是纯文本 |
| announcement | `{id: string, enabled: bool, title: string, text: string, closable: bool, action: null或{label:string,url:string,external:bool}}`，均不接受任意 HTML |
| music | `{enabled:bool, default_track_id:string或null, default_volume:number[0,1], default_mode:"sequence", tracks:Track[]}`；Track 为 `{id,title,artist,duration_seconds:整数或null,cover_url:string或null}`，无音频 URL，不调用云歌单 |
| categories、tags、series | 各为 `{id:string,name:string,count:非负整数}[]`；完整集合，不在服务端截断成侧栏预览 |
| stats | `{posts,moments,categories,tags,series,words,running_days:非负整数,last_activity:时间戳或null}`；上述前七个计数字段均 number |
| posts | 下方分页结构，默认第一页、10项，无分类筛选 |

### posts.data（也是 home.data.posts）示例

下例仅说明结构；字数、总量和 revision 都必须计算，不能复制为常量。

```json
{
  "items": [{
    "id": "guide",
    "title": "Shirone Authoring & Usage Guide",
    "published_at": "2026-08-26T00:00:00+08:00",
    "updated_at": "2026-08-26T00:00:00+08:00",
    "description": "A comprehensive guide to post authoring...",
    "category": {"id": "category-example", "name": "Guides"},
    "tags": [{"id": "tag-example", "name": "Shirone"}],
    "series_id": null,
    "word_count": 648,
    "pinned": true,
    "encrypted": false,
    "cover_url": "/Images/Posts/guide/cover.jpeg"
  }],
  "page": 1,
  "page_size": 10,
  "total": 1,
  "has_more": false,
  "filters": {"category_id": null, "tag_id": null, "series_id": null}
}
```

Post 的 id/title/published_at/description/category/tags/pinned/encrypted 必有；updated_at、series_id、word_count、cover_url 可 null。category/tags 中不重复 count；前端以 ID 和首页完整目录关联。

calendar.data 示例：`{"month":"2026-08","timezone":"Asia/Shanghai","today":"2026-12-09","days":[{"date":"2026-08-26","count":1}]}`。只列有文日期、按日期升序。calendar 和其他响应使用相同 schema_version/revision 包装。

### 兼容现有接口

`GET /api/home/banner?viewport=desktop|mobile&theme=light|dark` 继续保持原 `{images:[{url:...}]}`，暂不套 v1 包装或改播放策略。正式元数据和图片加载接入、调用点清理并验收后，才删除 `/api/demo/post-cover`、`/api/demo/music-cover`、对应 C++ 函数/信号和重复的 guide-cover.jpeg。旧 `www/文章` 文件不是本次内容源，不混入统计、不擅自删除。

## 6. R4：Qt 数据层与请求生命周期

建议在 `src/Core/Home` 放简单值类型与 API 客户端，在 `src/index` 放页面控制器。类名可按项目命名调整，但职责不能合并成万能单例。

| 新增/完善对象 | 职责和建议接口（设计签名，不是代码） |
| --- | --- |
| HomeData / PostSummary / TaxonomyItem / PageResult / CalendarData | 独立值类型，稳定 ID、QDate/QDateTime、可选值；解析器验证必填字段与类型，兼容忽略未知字段 |
| HomeApiClient : QObject | `fetchHome()`、`fetchPosts(query)`、`fetchCalendar(month)`；输出类型化结果与错误；持有自己的 QNetworkAccessManager，不接触 QWidget |
| HomeController : QObject | 页面级持有，协调初始加载、筛选、分页和刷新；分别保存 home/posts/calendar 请求 generation 与当前 query；管理“已加载数据/加载中/错误”状态 |
| ContentWidget | `applyHome(data)`、`replacePosts(items)`、`appendPosts(items)`、`setLoading/setError`；持有各卡片引用，创建和排列控件，不解析 HTTP/JSON |
| ResourceManager | 保留字体/Banner，新增通用图片加载入口 `requestImage(url, context, callback)`（或等价 request-id 信号），提供取消能力；多个文章封面不得共用无标识的广播信号 |
| ResourcePath | API 常量与统一 `resolveServerUrl`；Windows 解析到配置基址，WASM 解析到当前站点 origin；使用 QUrl::resolved，禁止字符串拼接双斜线或丢前缀 |

请求策略：

1. JSON 请求设合理固定截止时间，例如 10 秒；主动刷新/同通道新查询取消前一请求并递增 generation。处理完成时同时校验 generation 和查询标识，旧结果不得覆盖新筛选或新月份。home 的迟到结果也不得重置用户已经发起的新分类查询。
2. QObject context 绑定回调；控件销毁取消或忽略对应图片请求；reply 完成后 deleteLater。相同卡片换数据时检查 post ID 和 cover URL，清除旧封面再加载，不能让上一文章的图片迟到串位。
3. 普通图片可采用 10 秒截止时间，失败保留元数据与约定封面占位，不把“有封面”切成无封面结构造成跳动；只在下次刷新或新请求重试，不无限循环。最多 4 个并行普通图片任务即可，避免一页全部同时下载。
4. **Banner 不使用普通图片超时策略**：保持已有显示后立即预取、6秒切换时未就绪则中止并推进下一张、保留当前图的行为。不要因资源管理重构引入双重截止时间或失败 URL 黑名单。
5. 首次加载显示轻量加载状态；失败可重试，无数据时显示空态；已有有效数据刷新失败时保留原显示并提示，不清空整页。将错误区分于空集合。
6. 首次 home 返回后，日历按服务端 today 所在月加载；切月仅更新日历。对快速连续切月取消旧请求，不能重复重建整个页面。
7. 列表分页使用已有风格的“加载更多”按钮即可：有 has_more 显示，加载时禁用，失败保留当前页并可重试，成功后推进页码；切分类回到 page=1 并替换列表。重复响应不追加重复 ID。
8. revision 变化时不同页不能混合：分页返回新 revision，应重取当前筛选第一页及 home 目录；局部刷新保留选中 ID，若 ID 消失则回首页。每通道一次刷新合并即可，不引入复杂全局状态框架。

本阶段不要求磁盘缓存。图片复用现有 ImageRenderCache 完成缩放/DPR；网络缓存与渲染缓存是不同职责。字体失败不能阻塞元数据加载，仍使用现有系统字体回退，不重新增加本地图片兜底。

## 7. R5：控件更新接口与局部刷新

以下 setter 要支持重复调用、清空和数量变化；setter 不发网络请求，不决定 API 路径。必要时将构造函数内的局部指针提升为成员，避免靠查找文本定位子控件。

| 控件 | 待补接口和行为 |
| --- | --- |
| PostCard | `setData(PostCardData)`、`clearCover()`；展示层结构仍可保持格式化字符串，由适配器把 DTO 日期/数字变成文本。保留 post ID 给控制器关联；更新后重新计算高度并 updateGeometry |
| CategoryBar | `setCategories(items)`、`setSelectedCategory(id或空)`、categorySelected(id)、homeRequested、archiveRequested；更新时保持有效选中项，程序设置不重复触发请求 |
| CategoriesCard / SeriesCard | `setItems(items)`，保留稳定 ID，重建内部预览列表并正确更新“查看全部”；itemActivated(id)、viewAllRequested 只是意图信号 |
| TagsCard | `setTags(items)`，接受带 ID 的展示项；6项上限、换行、footer 和高度同步更新；tagActivated(id)、viewAllRequested |
| ProfileCard | `setProfile(name,bio)`、`setAvatar(pixmap)`；移出 qrc 读取和 ResourceManager 调用；纯文本转义后按原行高显示 |
| MusicPlayerCard | `setTrack(track)`、已有 setCover 加 clearCover；支持空播放列表/未知时长。切换本地展示曲目时同步重置进度和请求封面，不接 QtMultimedia |
| AnnouncementCard | `setAnnouncement(data)`、dismissRequested(id)；动态标题、文案和 action，关闭能力遵循 closable。dismiss 后仅当前会话隐藏，同 ID 刷新不反复出现，新 ID 可显示 |
| SiteStatsCard | `setStats` 或 `setItems`，固定语义到 SvgIcon 映射在客户端，后端不下发 SVG 路径/颜色/绘制指令 |
| CalendarCard | `setMonth`、`setPostDates`/`setDays`、`setToday`、monthChanged(year,month)；内部日历对象需保留引用而非只在构造函数里使用；程序应用数据不再发切月请求 |
| Banner 标题/TypewriterLabel | 增加/复用设置文案入口；更新候选句重新测量保留既有字号/动画参数；空 subtitles 安全停止，不修改轮播图片时序 |

Q_OBJECT 仅在信号/槽等确有需要时加入。QObject 所有权沿用父子树；删除动态按钮要从 layout/button group 移除并释放，不能泄漏或保留失效选择。采用“小列表整体替换、文章按 ID 复用或替换”的简单策略即可，不实现通用 diff 引擎。未变化 URL 不必重下；换封面/移除封面必须清旧图。

后续内容编辑会调用 API 后重新 fetchHome/fetchPosts 或 setter。暂不新增每个按钮的 add/remove/update 三套接口；批量替换加稳定 ID 足以支持本阶段局部刷新。Builder TODO 保留，勿与网络客户端耦合。

## 8. R6：开发顺序与交付验收

1. **内容解析与统计**：建立 DTO/内容快照，写独立小夹具验证 R1/R2，核对真实内容集的数量；记录最终统计及与截图差异。确认没有读取 reference/node_modules。
2. **HTTP 合约**：实现三个 v1 入口，验证正常/非法参数、404、405、空列表、分页、月份、修订号和脱敏；现有 Banner 与静态资源测试继续通过。
3. **Qt 数据边界**：实现类型解析、请求生命周期、通用普通图片请求；使用延迟和乱序响应验证取消、销毁、串图、跨 revision 分页，不能只测成功路径。
4. **控件 setter 与首页绑定**：逐卡替换静态数据；验证重复更新、从多项变少项和清空、无封面/有封面、长标题、多行标签、音乐无封面、空站，移除 demo 后做回归。
5. **交互最小闭环**：CategoryBar 筛选和首页复位、加载更多、日历切月、刷新与错误重试；其他导航仅信号或维持 UI 原型，不临时增加未授权页面。
6. **清理与文档**：移除被替代的硬编码/demo 接口，更新 README、CHANGELOG、资源说明及接口文档的“已实现”状态；保留许可证与 manifest，说明未实现范围。

测试至少覆盖 375、767/768、1023/1024、1279/1280、1600px，深浅主题及自定义色相，窗口反复缩放。检查标题/摘要不半行裁剪、标签和 footer 不越界、图片窄屏2:1、侧栏位置不变、滚动位置与选中状态合理保留。不要为验证方便把生产窗口固定尺寸。字体与图标继续使用 UiFont/SvgIcon，不增加自绘图标。

Windows 用 Qt 6.12.1（`D:/ProgramFiles/Qt/6.12.1/msvc2022_64`）Release 构建，Django 测试通过；WASM 同源 URL、取消及图片加载要尽可能实测。没有环境时明确列为未验证，不把 Windows 结果等同 WASM。后端目前 Django 静态兜底仅用于开发，生产静态服务方案不属于本阶段。

交付报告提供：修改模块及职责、接口样例、真实统计、通过的测试命令/结果、已知限制和可复现的验证步骤。提交变更前检查工作树，尊重已有修改，不操作 reference 仓库、凭据或用户环境。是否创建 Git 提交按委派者当次指令执行。

## 9. 当前实现与验证

截至2026-12-09，本文规定的首页只读数据接入已实现。前文保留需求提出时的现状与开发建议，当前结构以源码为准：后端使用 content/service/serializers/api，Qt 使用 HomeTypes/HomeApiClient/HomeController 和批量更新控件。

- 提供 home、posts、calendar 三个 v1 接口；Banner接口保持兼容，两个demo封面接口及重复资源已移除。
- 支持分类筛选、分页、跨revision重同步、刷新、分通道重试、日历切月及媒体版本更新。
- 图片URL附带基于文件mtime/大小的版本参数；普通图片最多4并发、8秒截止；JSON请求10秒绝对截止；Banner仍按6秒切换周期控制。
- 分类、系列、标签使用稳定ID；原稿保持非公开，素材来源与校验清单见内容目录。
- 动态文字按钮保持32px高度，宽度随文字与字体更新；现有主题、色相与响应式断点保持不变。
- 验证：Django 96项、Qt控件/控制器36项、真实网络9项通过，Qt6.12.1 Release构建通过。
- 未实现：文章详情、编辑后台、目标页导航、音频播放。WASM未构建或实测；截图工具可用于进一步视觉检查，产物保存在忽略的构建目录。
