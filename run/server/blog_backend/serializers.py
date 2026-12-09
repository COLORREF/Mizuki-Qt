"""公开序列化：只输出文档约定的字段，不泄露内部结构。"""
from __future__ import annotations

from .content import PostRecord, Snapshot
from .taxonomy import category_id, tag_id


def iso(moment) -> str | None:
    return moment.isoformat() if moment is not None else None


def category_item(name: str, count: int) -> dict:
    return {"id": category_id(name), "name": name, "count": count}


def tag_item(name: str, count: int) -> dict:
    return {"id": tag_id(name), "name": name, "count": count}


def series_item(series_id: str, name: str, count: int) -> dict:
    return {"id": series_id, "name": name, "count": count}


def post_summary(post: PostRecord) -> dict:
    return {
        "id": post.id,
        "title": post.title,
        "published_at": iso(post.published_at),
        "updated_at": iso(post.updated_at),
        "description": post.description,
        "category": {"id": category_id(post.category), "name": post.category},
        "tags": [{"id": tag_id(name), "name": name} for name in post.tags],
        "series_id": post.series_id,
        "word_count": post.word_count,
        "pinned": post.pinned,
        "encrypted": post.encrypted,
        "cover_url": post.cover_url,
    }


def page(items: list[PostRecord], total: int, page_no: int, page_size: int, filters: dict) -> dict:
    return {
        "items": [post_summary(post) for post in items],
        "page": page_no,
        "page_size": page_size,
        "total": total,
        "has_more": page_no * page_size < total,
        "filters": filters,
    }


def calendar(month: str, snapshot: Snapshot, days: list[dict], now=None) -> dict:
    current = now or snapshot.now()
    return {
        "month": month,
        "timezone": snapshot.timezone,
        "today": current.date().isoformat(),
        "days": days,
    }
