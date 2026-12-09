"""分类、标签与系列标识的规范化。

标识由名称派生：`category-` / `tag-` 加 NFC 名称 SHA-256 前 16 位十六进制，
因此名称可以在前端展示、链接里只出现稳定 id。系列沿用文件名。
"""
from __future__ import annotations

import hashlib
import unicodedata

UNCATEGORIZED = "未分类"

CATEGORY_PREFIX = "category"
TAG_PREFIX = "tag"


def nfc(value: str) -> str:
    return unicodedata.normalize("NFC", value)


def taxonomy_id(prefix: str, name: str) -> str:
    digest = hashlib.sha256(nfc(name).encode("utf-8")).hexdigest()[:16]
    return f"{prefix}-{digest}"


def category_id(name: str) -> str:
    return taxonomy_id(CATEGORY_PREFIX, name)


def tag_id(name: str) -> str:
    return taxonomy_id(TAG_PREFIX, name)


def normalise_tags(raw) -> tuple[str, ...]:
    """去空白、NFC、单篇去重（区分大小写），按码位升序。"""
    if not isinstance(raw, list):
        return ()
    names = []
    for item in raw:
        if not isinstance(item, str):
            continue
        name = nfc(item.strip())
        if name:
            names.append(name)
    return tuple(sorted(set(names)))


def resolve_category(explicit, series_default) -> str:
    """显式分类 → 系列默认分类 → 未分类。"""
    for candidate in (explicit, series_default):
        if isinstance(candidate, str) and candidate.strip():
            return nfc(candidate.strip())
    return UNCATEGORIZED
