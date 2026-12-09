"""内容源加载与不可变快照构建。

内容源（``SHIRONE_CONTENT_ROOT``）是只读输入；对外数据全部从一份不可变快照派生。
快照只有在内容文件或快照引用的公开图片资源发生变化时才会重建，普通请求只做
``stat`` 级别的签名校验，不会重新解析 Markdown/YAML。
"""

from __future__ import annotations

import hashlib
import json
import logging
import threading
from collections.abc import Iterable
from dataclasses import dataclass
from datetime import date, datetime, time
from pathlib import Path
from zoneinfo import ZoneInfo

import yaml
from django.conf import settings

from .taxonomy import normalise_tags, resolve_category
from .wordcount import count_words, summary_from_markdown

logger = logging.getLogger(__name__)

SCHEMA_VERSION = 1
ENCRYPTED_DESCRIPTION = "该文章内容已加密，请输入密码后查看。"
DEFAULT_TIMEZONE = "Asia/Shanghai"
SUPPORTED_MODES = ("sequence",)
DESCRIPTION_LIMIT = 160

_POST_SUFFIXES = (".md", ".mdx")
_SCAN_DIRS = ("posts", "series", "moments")

# 日期字段优先级：Astro frontmatter 的 camelCase 字段优先于旧字段。
_PUBLISHED_FIELDS = ("publishedAt", "published")
_UPDATED_FIELDS = ("updatedAt", "updated")
_MOMENT_DATE_FIELDS = ("publishedAt", "published", "date")


class ContentError(Exception):
    """内容源不可用或格式非法。"""


def _now(tz: ZoneInfo) -> datetime:
    """当前时间接缝（测试可通过替换它模拟定时发布边界）。"""

    return datetime.now(tz)


@dataclass(frozen=True)
class PostRecord:
    id: str
    title: str
    published_at: datetime
    updated_at: datetime | None
    description: str
    category: str
    tags: tuple[str, ...]
    series_id: str | None
    pinned: bool
    encrypted: bool
    draft: bool
    hidden: bool
    word_count: int | None
    cover_url: str | None

    def is_listable(self, now: datetime) -> bool:
        return not self.draft and not self.hidden and self.published_at <= now


@dataclass(frozen=True)
class SeriesRecord:
    id: str
    name: str
    default_category: str | None


@dataclass(frozen=True)
class MomentRecord:
    id: str
    published_at: datetime
    draft: bool
    hidden: bool

    def is_listable(self, now: datetime) -> bool:
        return not self.draft and not self.hidden and self.published_at <= now


@dataclass(frozen=True)
class Snapshot:
    revision: str
    timezone: str
    home: dict
    posts: tuple[PostRecord, ...]
    series: dict[str, SeriesRecord]
    moments: tuple[MomentRecord, ...]
    # 快照引用的公开图片候选绝对路径（含当前缺失的候选，用于失效检测）。
    image_paths: tuple[Path, ...] = ()

    def tz(self) -> ZoneInfo:
        return ZoneInfo(self.timezone)

    def now(self) -> datetime:
        return _now(self.tz())

    def listable_posts(self, now: datetime | None = None) -> list[PostRecord]:
        current = now or self.now()
        return [post for post in self.posts if post.is_listable(current)]

    def listable_moments(self, now: datetime | None = None) -> list[MomentRecord]:
        current = now or self.now()
        return [moment for moment in self.moments if moment.is_listable(current)]

    def public_revision(self, now: datetime | None = None) -> str:
        """请求期公开修订号。

        由不可变快照的基础修订号加当前可见集合派生：定时文章/动态跨过发布时间时，
        即使不重建快照，revision 也会变化。日期（today）不参与，避免跨日抖动。
        """

        current = now or self.now()
        canonical = "|".join(
            (
                self.revision,
                ",".join(post.id for post in self.listable_posts(current)),
                ",".join(moment.id for moment in self.listable_moments(current)),
            )
        )
        return hashlib.sha256(canonical.encode("utf-8")).hexdigest()[:16]


# ---------------------------------------------------------------------------
# frontmatter 与基础值
# ---------------------------------------------------------------------------


def _split_frontmatter(text: str, origin: str) -> tuple[dict, str]:
    if not text.startswith("---"):
        raise ContentError(f"{origin}: 缺少 frontmatter")
    end = text.find("\n---", 3)
    if end < 0:
        raise ContentError(f"{origin}: frontmatter 未闭合")
    try:
        data = yaml.safe_load(text[3:end])
    except yaml.YAMLError as error:
        raise ContentError(f"{origin}: frontmatter YAML 解析失败: {error}") from error
    if data is None:
        data = {}
    if not isinstance(data, dict):
        raise ContentError(f"{origin}: frontmatter 必须是对象")
    body = text[end + 4 :]
    if body.startswith("\n"):
        body = body[1:]
    return data, body


def _read_frontmatter(path: Path) -> tuple[dict, str]:
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as error:
        raise ContentError(f"{path}: 读取失败: {error}") from error
    return _split_frontmatter(text, str(path))


def _flag(data: dict, key: str) -> bool:
    return data.get(key) is True


def _text(data: dict, key: str) -> str:
    value = data.get(key)
    if isinstance(value, str):
        return value.strip()
    return ""


# ---------------------------------------------------------------------------
# 日期
# ---------------------------------------------------------------------------


def _parse_datetime_string(raw: str) -> datetime:
    candidate = raw
    if candidate.endswith(("Z", "z")):
        candidate = candidate[:-1] + "+00:00"
    try:
        return datetime.fromisoformat(candidate)
    except ValueError:
        return datetime.combine(date.fromisoformat(raw), time.min)


def _as_datetime(value: object, tz: ZoneInfo, origin: str, field: str) -> datetime:
    if isinstance(value, datetime):
        parsed = value
    elif isinstance(value, date):
        parsed = datetime.combine(value, time.min)
    elif isinstance(value, str):
        raw = value.strip()
        if not raw:
            raise ContentError(f"{origin}: 字段 {field} 的日期为空")
        try:
            parsed = _parse_datetime_string(raw)
        except ValueError as error:
            raise ContentError(
                f"{origin}: 字段 {field} 无法解析日期 {value!r}"
            ) from error
    else:
        raise ContentError(f"{origin}: 字段 {field} 不是有效日期 {value!r}")
    if parsed.tzinfo is None:
        parsed = parsed.replace(tzinfo=tz)
    return parsed.astimezone(tz)


def _resolve_datetime(
    data: dict,
    keys: tuple[str, ...],
    tz: ZoneInfo,
    origin: str,
    required: bool = False,
) -> datetime | None:
    """按优先级解析日期字段。

    - 字段缺失 / null / 空字符串视为未提供，继续尝试下一个字段；
    - 字段显式提供但无法解析时抛 ContentError（绝不静默降级到其他字段）；
    - required=True 且所有字段都未提供时抛 ContentError。
    """

    for key in keys:
        if key not in data:
            continue
        value = data[key]
        if value is None:
            continue
        if isinstance(value, str) and not value.strip():
            continue
        return _as_datetime(value, tz, origin, key)
    if required:
        raise ContentError(f"{origin}: 缺少日期字段 {'/'.join(keys)}")
    return None


# ---------------------------------------------------------------------------
# 公开图片
# ---------------------------------------------------------------------------


def _contained_public_path(www_root: Path, value: str, origin: str) -> Path | None:
    """把 ``/Images/...`` 站点路径规范化为 www 内 Images 下的绝对路径。

    拒绝 ``..`` 以及解析后逃出 ``www/Images`` 的任何路径，避免输出可越界的 URL。
    """

    relative_text = value.lstrip("/")
    if "\\" in relative_text:
        relative_text = relative_text.replace("\\", "/")
    parts = Path(relative_text).parts
    if any(part == ".." for part in parts):
        logger.warning("%s: 公开图片路径包含 ..，已拒绝 %s", origin, value)
        return None
    images_root = (www_root / "Images").resolve()
    try:
        candidate = (www_root / relative_text).resolve()
    except OSError:
        logger.warning("%s: 无法解析公开图片路径 %s", origin, value)
        return None
    try:
        candidate.relative_to(images_root)
    except ValueError:
        logger.warning("%s: 公开图片路径越界，已拒绝 %s", origin, value)
        return None
    return candidate


def _image_version(path: Path) -> str:
    """同路径图片内容变化时改变版本，客户端据此重新下载，无需无条件重复请求。"""
    try:
        stat = path.stat()
    except OSError:
        return "0"
    digest = hashlib.sha256(f"{stat.st_mtime_ns}|{stat.st_size}".encode()).hexdigest()
    return digest[:8]


def _versioned_image_url(base_url: str, path: Path) -> str:
    return f"{base_url}?v={_image_version(path)}"


def _public_image(
    raw: object,
    base_dir: Path,
    www_root: Path,
    origin: str,
    posts_root: Path | None = None,
    candidates: set[Path] | None = None,
) -> str | None:
    if not isinstance(raw, str) or not raw.strip():
        return None
    value = raw.strip()
    if value.startswith("/"):
        if not value.startswith("/Images/"):
            logger.warning("%s: 忽略非 /Images/ 的公开地址 %s", origin, value)
            return None
        candidate = _contained_public_path(www_root, value, origin)
        if candidate is None:
            return None
        if candidates is not None:
            candidates.add(candidate)
        if not candidate.is_file():
            logger.warning("%s: 公开图片不存在 %s", origin, value)
            return None
        images_root = (www_root / "Images").resolve()
        return _versioned_image_url(
            "/Images/" + candidate.relative_to(images_root).as_posix(), candidate
        )

    if posts_root is None:
        logger.warning("%s: 忽略无法解析的相对图片路径 %s", origin, value)
        return None
    try:
        target = (base_dir / value).resolve()
        relative = target.relative_to(posts_root.resolve())
    except (ValueError, OSError):
        logger.warning("%s: 图片路径越界 %s", origin, value)
        return None
    candidate = www_root / "Images" / "Posts" / relative
    if candidates is not None:
        candidates.add(candidate)
    if not candidate.is_file():
        logger.warning("%s: 文章图片未发布到 www %s", origin, value)
        return None
    return _versioned_image_url("/Images/Posts/" + relative.as_posix(), candidate)


# ---------------------------------------------------------------------------
# 加载
# ---------------------------------------------------------------------------


def _post_id(relative: Path) -> str:
    parts = relative.parts
    if relative.stem == "index":
        parts = parts[:-1]
    else:
        parts = parts[:-1] + (relative.stem,)
    return "/".join(parts)


def _load_series(content_root: Path, tz: ZoneInfo) -> dict[str, SeriesRecord]:
    directory = content_root / "series"
    records: dict[str, SeriesRecord] = {}
    if not directory.is_dir():
        return records
    for path in sorted(directory.glob("*.md")):
        data, _ = _read_frontmatter(path)
        series_id = path.stem
        records[series_id] = SeriesRecord(
            id=series_id,
            name=_text(data, "title") or series_id,
            default_category=_text(data, "defaultCategory") or None,
        )
    return records


def _load_moments(content_root: Path, tz: ZoneInfo) -> tuple[MomentRecord, ...]:
    directory = content_root / "moments"
    records: list[MomentRecord] = []
    if not directory.is_dir():
        return tuple(records)
    seen: set[str] = set()
    for path in sorted(directory.glob("*.md")):
        data, _ = _read_frontmatter(path)
        moment_id = path.stem
        if moment_id in seen:
            raise ContentError(f"{path}: 动态 id 重复: {moment_id}")
        seen.add(moment_id)
        published = _resolve_datetime(
            data, _MOMENT_DATE_FIELDS, tz, str(path), required=True
        )
        assert published is not None
        records.append(
            MomentRecord(
                id=moment_id,
                published_at=published,
                draft=_flag(data, "draft"),
                hidden=_flag(data, "hidden"),
            )
        )
    return tuple(records)


def _load_posts(
    content_root: Path,
    www_root: Path,
    series: dict[str, SeriesRecord],
    tz: ZoneInfo,
    candidates: set[Path],
) -> tuple[PostRecord, ...]:
    directory = content_root / "posts"
    if not directory.is_dir():
        raise ContentError(f"{content_root}: 缺少 posts 目录")
    records: list[PostRecord] = []
    seen: set[str] = set()
    for path in sorted(directory.rglob("*")):
        if not path.is_file() or path.suffix.lower() not in _POST_SUFFIXES:
            continue
        relative = path.relative_to(directory)
        post_id = _post_id(relative)
        if post_id in seen:
            raise ContentError(f"{path}: 文章 id 重复: {post_id}")
        seen.add(post_id)
        data, body = _read_frontmatter(path)

        published = _resolve_datetime(
            data, _PUBLISHED_FIELDS, tz, str(path), required=True
        )
        assert published is not None
        updated = _resolve_datetime(data, _UPDATED_FIELDS, tz, str(path))

        title_value = data.get("title")
        if not isinstance(title_value, str) or not title_value.strip():
            raise ContentError(f"{path}: 字段 title 缺失或必须为非空字符串")
        title = title_value.strip()

        encrypted = _flag(data, "encrypted")
        hide_home = encrypted and _flag(data, "hideHomeContent")

        description = _text(data, "description")
        if hide_home:
            description = ENCRYPTED_DESCRIPTION
        elif description:
            description = description
        elif encrypted:
            # 加密文章正文不属于公开内容，不能从正文派生摘要。
            description = ""
        else:
            description = summary_from_markdown(body, DESCRIPTION_LIMIT)

        series_id = _text(data, "series") or None
        series_default: str | None = None
        if series_id is not None:
            record = series.get(series_id)
            if record is None:
                logger.warning("%s: 未知系列 %s", path, series_id)
                series_id = None
            else:
                series_default = record.default_category

        cover_url: str | None = None
        if not hide_home:
            cover_url = _public_image(
                data.get("image") or data.get("cover"),
                path.parent,
                www_root,
                str(path),
                posts_root=directory,
                candidates=candidates,
            )

        records.append(
            PostRecord(
                id=post_id,
                title=title,
                published_at=published,
                updated_at=updated,
                description=description,
                category=resolve_category(_text(data, "category"), series_default),
                tags=normalise_tags(data.get("tags")),
                series_id=series_id,
                pinned=_flag(data, "pinned"),
                encrypted=encrypted,
                draft=_flag(data, "draft"),
                hidden=_flag(data, "hidden"),
                word_count=None if hide_home else count_words(body),
                cover_url=cover_url,
            )
        )
    return tuple(records)


def _home_object(data: dict, key: str, path: Path) -> dict:
    """home.json 的配置块必须是对象；类型错误按内容错误处理，以便回退到上一个有效快照。"""
    value = data.get(key)
    if value is None:
        return {}
    if not isinstance(value, dict):
        raise ContentError(f"{path}: {key} 必须是对象")
    return value


def _load_home(
    content_root: Path, www_root: Path, candidates: set[Path]
) -> dict:
    path = content_root / "home.json"
    try:
        raw = path.read_text(encoding="utf-8")
    except OSError as error:
        raise ContentError(f"{path}: 读取失败: {error}") from error
    try:
        data = json.loads(raw)
    except json.JSONDecodeError as error:
        raise ContentError(f"{path}: JSON 解析失败: {error}") from error
    if not isinstance(data, dict):
        raise ContentError(f"{path}: 顶层必须是对象")
    schema_version = data.get("schema_version")
    if not isinstance(schema_version, int) or isinstance(schema_version, bool):
        raise ContentError(f"{path}: schema_version 必须是整数")
    if schema_version != SCHEMA_VERSION:
        raise ContentError(f"{path}: 不支持的 schema_version")

    profile = _home_object(data, "profile", path)
    announcement = _home_object(data, "announcement", path)
    music = _home_object(data, "music", path)
    home_text = _home_object(data, "home_text", path)

    raw_tracks = music.get("tracks")
    if raw_tracks is None:
        raw_tracks = []
    if not isinstance(raw_tracks, list):
        raise ContentError(f"{path}: music.tracks 必须是数组")

    tracks: list[dict] = []
    seen_tracks: set[str] = set()
    for entry in raw_tracks:
        if not isinstance(entry, dict):
            raise ContentError(f"{path}: music.tracks 的条目必须是对象")
        track_id = entry.get("id")
        if not isinstance(track_id, str) or not track_id.strip():
            raise ContentError(f"{path}: 音乐条目缺少 id")
        track_id = track_id.strip()
        if track_id in seen_tracks:
            raise ContentError(f"{path}: 音乐 id 重复: {track_id}")
        seen_tracks.add(track_id)
        duration = entry.get("duration_seconds")
        if not isinstance(duration, int) or isinstance(duration, bool) or duration < 0:
            duration = None
        tracks.append(
            {
                "id": track_id,
                "title": _text(entry, "title") or track_id,
                "artist": _text(entry, "artist"),
                "cover_url": _public_image(
                    entry.get("cover_url"),
                    content_root,
                    www_root,
                    str(path),
                    candidates=candidates,
                ),
                "duration_seconds": duration,
            }
        )
    default_track = _text(music, "default_track_id") or None
    if default_track is not None and default_track not in seen_tracks:
        default_track = None
    if default_track is None and tracks:
        default_track = tracks[0]["id"]
    volume = music.get("default_volume")
    if not isinstance(volume, (int, float)) or isinstance(volume, bool):
        volume = 0.7
    volume = min(1.0, max(0.0, float(volume)))
    mode = _text(music, "default_mode")
    if mode not in SUPPORTED_MODES:
        mode = SUPPORTED_MODES[0]

    action = announcement.get("action")
    if action is not None and not isinstance(action, dict):
        raise ContentError(f"{path}: announcement.action 必须是对象或 null")
    announcement_action = None
    if isinstance(action, dict) and isinstance(action.get("url"), str):
        announcement_action = {
            "label": _text(action, "label"),
            "url": _text(action, "url"),
            "external": action.get("external") is True,
        }

    timezone_name = data.get("timezone") or DEFAULT_TIMEZONE
    if not isinstance(timezone_name, str):
        raise ContentError(f"{path}: 未知时区 {timezone_name!r}")

    subtitles = home_text.get("subtitles")
    if subtitles is None:
        subtitles = []
    if not isinstance(subtitles, list):
        raise ContentError(f"{path}: home_text.subtitles 必须是数组")

    return {
        "timezone": timezone_name,
        "home_text": {
            "title": _text(home_text, "title"),
            "subtitles": [item for item in subtitles if isinstance(item, str)],
        },
        "profile": {
            "name": _text(profile, "name"),
            "bio": _text(profile, "bio"),
            "avatar_url": _public_image(
                profile.get("avatar_url"),
                content_root,
                www_root,
                str(path),
                candidates=candidates,
            ),
        },
        "announcement": {
            "id": _text(announcement, "id"),
            "enabled": announcement.get("enabled") is not False,
            "title": _text(announcement, "title") or "公告",
            "text": _text(announcement, "text"),
            "closable": announcement.get("closable") is not False,
            "action": announcement_action,
        },
        "music": {
            "enabled": music.get("enabled") is True,
            "default_track_id": default_track,
            "default_volume": volume,
            "default_mode": mode,
            "tracks": tracks,
        },
    }


# ---------------------------------------------------------------------------
# 修订号与签名
# ---------------------------------------------------------------------------


def _revision(
    home: dict,
    posts: tuple[PostRecord, ...],
    series: dict[str, SeriesRecord],
    moments: tuple[MomentRecord, ...],
    resource_signature: str,
) -> str:
    """快照基础修订号：公开配置/元数据/资源清单的不可变摘要。"""

    canonical = {
        "home": home,
        "posts": [
            {
                "id": post.id,
                "title": post.title,
                "published_at": post.published_at.isoformat(),
                "updated_at": post.updated_at.isoformat()
                if post.updated_at is not None
                else None,
                "description": post.description,
                "category": post.category,
                "tags": post.tags,
                "series_id": post.series_id,
                "pinned": post.pinned,
                "encrypted": post.encrypted,
                "draft": post.draft,
                "hidden": post.hidden,
                "word_count": post.word_count,
                "cover_url": post.cover_url,
            }
            for post in posts
        ],
        "series": [
            {
                "id": item.id,
                "name": item.name,
                "default_category": item.default_category,
            }
            for item in series.values()
        ],
        "moments": [
            {
                "id": moment.id,
                "published_at": moment.published_at.isoformat(),
                "draft": moment.draft,
                "hidden": moment.hidden,
            }
            for moment in moments
        ],
    }
    encoded = (
        json.dumps(canonical, ensure_ascii=False, sort_keys=True, separators=(",", ":"))
        + "|resources|"
        + resource_signature
    )
    return hashlib.sha256(encoded.encode("utf-8")).hexdigest()[:16]


def _resource_signature(www_root: Path, image_paths: Iterable[Path]) -> str:
    """引用图片资源签名：存在性 + mtime_ns + size（缺失也参与签名）。"""

    digest = hashlib.sha256()
    for path in image_paths:
        try:
            relative = path.relative_to(www_root).as_posix()
        except ValueError:
            relative = path.as_posix()
        state = "missing"
        try:
            stat = path.stat()
        except OSError:
            pass
        else:
            state = f"{stat.st_mtime_ns}|{stat.st_size}"
        digest.update(f"{relative}|{state}\n".encode("utf-8"))
    return digest.hexdigest()[:16]


def _paths(content_root: Path) -> list[Path]:
    paths: list[Path] = []
    for name in _SCAN_DIRS:
        directory = content_root / name
        if directory.is_dir():
            paths.extend(sorted(path for path in directory.rglob("*") if path.is_file()))
    home = content_root / "home.json"
    if home.is_file():
        paths.append(home)
    return paths


def source_signature(
    content_root: Path, image_paths: Iterable[Path] = ()
) -> str:
    """内容源签名：内容文件（相对路径+mtime+size）+ 引用的公开图片资源。"""

    digest = hashlib.sha256()
    for path in _paths(content_root):
        try:
            stat = path.stat()
        except OSError:
            continue
        digest.update(
            f"{path.relative_to(content_root).as_posix()}|{stat.st_mtime_ns}|{stat.st_size}\n".encode(
                "utf-8"
            )
        )
    for path in image_paths:
        state = "missing"
        try:
            stat = path.stat()
        except OSError:
            pass
        else:
            state = f"{stat.st_mtime_ns}|{stat.st_size}"
        digest.update(f"image|{path}|{state}\n".encode("utf-8"))
    return digest.hexdigest()[:16]


def build_snapshot(content_root: Path, www_root: Path) -> Snapshot:
    """构建一份完整不可变快照（仅在缓存失效时调用）。"""

    candidates: set[Path] = set()
    home = _load_home(content_root, www_root, candidates)
    try:
        tz = ZoneInfo(home["timezone"])
    except Exception as error:  # noqa: BLE001 - zoneinfo raises several types
        raise ContentError(f"{content_root / 'home.json'}: 未知时区 {home['timezone']!r}") from error
    series = _load_series(content_root, tz)
    posts = _load_posts(content_root, www_root, series, tz, candidates)
    moments = _load_moments(content_root, tz)
    image_paths = tuple(sorted(candidates, key=lambda path: path.as_posix()))
    resource_signature = _resource_signature(www_root, image_paths)
    return Snapshot(
        revision=_revision(home, posts, series, moments, resource_signature),
        timezone=home["timezone"],
        home=home,
        posts=posts,
        series=series,
        moments=moments,
        image_paths=image_paths,
    )


# ---------------------------------------------------------------------------
# 进程内快照缓存
# ---------------------------------------------------------------------------

_cache_lock = threading.Lock()
_cached: tuple[tuple[str, str, str], Snapshot] | None = None


def invalidate() -> None:
    global _cached
    with _cache_lock:
        _cached = None


def _roots() -> tuple[Path, Path]:
    return Path(settings.SHIRONE_CONTENT_ROOT), Path(settings.SHIRONE_WWW_ROOT)


def _cache_key(
    content_root: Path, www_root: Path, image_paths: Iterable[Path]
) -> tuple[str, str, str]:
    return (
        str(content_root),
        str(www_root),
        source_signature(content_root, image_paths),
    )


def get_snapshot() -> Snapshot:
    """返回当前快照；内容或引用资源变化时重建，失败时保留上一次好快照。"""

    global _cached
    content_root, www_root = _roots()
    cached = _cached
    if (
        cached is not None
        and cached[0][0] == str(content_root)
        and cached[0][1] == str(www_root)
    ):
        key = _cache_key(content_root, www_root, cached[1].image_paths)
        with _cache_lock:
            if _cached is not None and _cached[0] == key:
                return _cached[1]
    try:
        snapshot = build_snapshot(content_root, www_root)
        key = _cache_key(content_root, www_root, snapshot.image_paths)
    except ContentError:
        with _cache_lock:
            if _cached is not None and _cached[0][0] == str(content_root):
                logger.exception("内容快照重建失败，继续使用上一次快照")
                return _cached[1]
        raise
    with _cache_lock:
        _cached = (key, snapshot)
    return snapshot
