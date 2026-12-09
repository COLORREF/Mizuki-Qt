"""业务聚合：目录计数、站点统计、分页与日历。

所有计数都以“可列出”的文章集合为准（排除草稿、hidden 与未来发布），
分类筛选只影响列表本身，不影响目录与统计口径。
"""
from __future__ import annotations

import calendar as calendar_module
from collections import Counter
from datetime import date

from . import serializers, taxonomy
from .content import PostRecord, Snapshot

DEFAULT_PAGE_SIZE = 10
MAX_PAGE_SIZE = 50


def ordered(posts: list[PostRecord]) -> list[PostRecord]:
    """置顶优先，其次发布时间倒序，最后按 id 升序保证稳定。"""
    return sorted(posts, key=lambda post: (not post.pinned, -post.published_at.timestamp(), post.id))


def directory(posts: list[PostRecord], snapshot: Snapshot) -> dict:
    categories = Counter(post.category for post in posts)
    tags = Counter(name for post in posts for name in post.tags)
    series = Counter(post.series_id for post in posts if post.series_id)
    return {
        # 目录集合按名称 Unicode 码点升序（默认 str 排序），计数仍来自完整可列出集合。
        "categories": [
            serializers.category_item(name, count)
            for name, count in sorted(categories.items())
        ],
        "tags": [
            serializers.tag_item(name, count)
            for name, count in sorted(tags.items())
        ],
        "series": [
            serializers.series_item(
                series_id, snapshot.series[series_id].name if series_id in snapshot.series else series_id, count
            )
            for series_id, count in sorted(
                series.items(),
                key=lambda item: (
                    snapshot.series[item[0]].name if item[0] in snapshot.series else item[0],
                    item[0],
                ),
            )
        ],
    }


def stats(posts: list[PostRecord], moments: int, today: date) -> dict:
    published = [post.published_at for post in posts]
    running_days = (today - min(published).date()).days if published else 0
    activity = [max(post.published_at, post.updated_at or post.published_at) for post in posts]
    return {
        "posts": len(posts),
        "moments": moments,
        "categories": len({post.category for post in posts}),
        "tags": len({name for post in posts for name in post.tags}),
        "series": len({post.series_id for post in posts if post.series_id}),
        "words": sum(post.word_count for post in posts if post.word_count is not None),
        "running_days": max(0, running_days),
        "last_activity": serializers.iso(max(activity)) if activity else None,
    }


def filter_posts(posts: list[PostRecord], filters: dict) -> list[PostRecord]:
    """按 id 过滤；None 表示该维度不筛选。"""
    category = filters.get("category_id")
    tag = filters.get("tag_id")
    series = filters.get("series_id")
    return [
        post
        for post in posts
        if (category is None or taxonomy.category_id(post.category) == category)
        and (tag is None or tag in {taxonomy.tag_id(name) for name in post.tags})
        and (series is None or post.series_id == series)
    ]


def page_data(posts: list[PostRecord], page_no: int, page_size: int, filters: dict) -> dict:
    start = (page_no - 1) * page_size
    return serializers.page(ordered(posts)[start : start + page_size], len(posts), page_no, page_size, filters)


def home_data(
    snapshot: Snapshot, page_size: int = DEFAULT_PAGE_SIZE, now=None
) -> dict:
    current = now or snapshot.now()
    posts = snapshot.listable_posts(current)
    moments = snapshot.listable_moments(current)
    data = {
        "timezone": snapshot.timezone,
        "today": current.date().isoformat(),
        "home_text": snapshot.home["home_text"],
        "profile": snapshot.home["profile"],
        "announcement": snapshot.home["announcement"],
        "music": snapshot.home["music"],
    }
    data.update(directory(posts, snapshot))
    data["stats"] = stats(posts, len(moments), current.date())
    data["posts"] = page_data(
        posts, 1, page_size, {"category_id": None, "tag_id": None, "series_id": None}
    )
    return data


def calendar_data(snapshot: Snapshot, month: str, now=None) -> dict:
    current = now or snapshot.now()
    year, month_no = (int(part) for part in month.split("-"))
    days_in_month = calendar_module.monthrange(year, month_no)[1]
    counts = Counter(
        post.published_at.date()
        for post in snapshot.listable_posts(current)
        if post.published_at.year == year and post.published_at.month == month_no
    )
    days = [
        {"date": date(year, month_no, day).isoformat(), "count": counts[date(year, month_no, day)]}
        for day in range(1, days_in_month + 1)
        if counts[date(year, month_no, day)]
    ]
    return serializers.calendar(month, snapshot, days, now=current)
