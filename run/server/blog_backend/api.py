"""只读 v1 HTTP 接口：参数校验、错误信封与缓存头。

这一层只做请求校验与响应包装，业务口径在 service，内容读取在 content。
"""
from __future__ import annotations

import hashlib
import json
import logging
import re

from django.http import HttpResponse

from . import content, service

logger = logging.getLogger(__name__)

_MONTH_PATTERN = re.compile(r"^(\d{4})-(\d{2})$")
_TAXONOMY_FIELDS = ("category_id", "tag_id", "series_id")


def _error(status: int, code: str, message: str, field: str | None = None) -> HttpResponse:
    body = {"error": {"code": code, "message": message, "field": field}}
    response = HttpResponse(
        json.dumps(body, ensure_ascii=False), status=status, content_type="application/json; charset=utf-8"
    )
    response["Cache-Control"] = "no-cache"
    return response


def _envelope(request, data: dict, revision: str) -> HttpResponse:
    body = json.dumps(
        {"schema_version": content.SCHEMA_VERSION, "revision": revision, "data": data},
        ensure_ascii=False,
        separators=(",", ":"),
    ).encode("utf-8")
    etag = '"%s"' % hashlib.sha256(body).hexdigest()[:32]
    if request.headers.get("If-None-Match") == etag:
        response = HttpResponse(status=304)
    else:
        response = HttpResponse(body, content_type="application/json; charset=utf-8")
    response["ETag"] = etag
    response["Cache-Control"] = "no-cache"
    return response


def _int_param(request, name: str, default: int, minimum: int, maximum: int):
    raw = request.GET.get(name)
    if raw is None or raw == "":
        return default, None
    try:
        value = int(raw)
    except ValueError:
        return None, _error(400, "invalid_parameter", f"{name} 必须是整数", name)
    if not minimum <= value <= maximum:
        return None, _error(400, "invalid_parameter", f"{name} 必须在 {minimum}..{maximum} 之间", name)
    return value, None


def _taxonomy_param(request, name: str):
    raw = request.GET.get(name)
    if raw is None:
        return None, None
    if not raw.strip():
        return None, _error(400, "invalid_parameter", f"{name} 不能为空", name)
    return raw.strip(), None


def _query(request):
    """解析 /posts 的查询参数；返回 (query, error_response)。"""
    page, error = _int_param(request, "page", 1, 1, 1_000_000)
    if error:
        return None, error
    page_size, error = _int_param(request, "page_size", service.DEFAULT_PAGE_SIZE, 1, service.MAX_PAGE_SIZE)
    if error:
        return None, error
    query = {"page": page, "page_size": page_size}
    for field in _TAXONOMY_FIELDS:
        value, error = _taxonomy_param(request, field)
        if error:
            return None, error
        query[field] = value
    return query, None


def _unknown_taxonomy(query: dict, directory: dict) -> str | None:
    known = {
        "category_id": {item["id"] for item in directory["categories"]},
        "tag_id": {item["id"] for item in directory["tags"]},
        "series_id": {item["id"] for item in directory["series"]},
    }
    for field in _TAXONOMY_FIELDS:
        if query[field] is not None and query[field] not in known[field]:
            return field
    return None


def _home(request) -> HttpResponse:
    snapshot = content.get_snapshot()
    now = snapshot.now()
    return _envelope(
        request, service.home_data(snapshot, now=now), snapshot.public_revision(now)
    )


def _posts(request) -> HttpResponse:
    query, error = _query(request)
    if error:
        return error
    snapshot = content.get_snapshot()
    now = snapshot.now()
    listable = snapshot.listable_posts(now)
    unknown = _unknown_taxonomy(query, service.directory(listable, snapshot))
    if unknown:
        return _error(404, "unknown_taxonomy", f"未知的 {unknown}", unknown)
    filters = {field: query[field] for field in _TAXONOMY_FIELDS}
    data = service.page_data(service.filter_posts(listable, filters), query["page"], query["page_size"], filters)
    return _envelope(request, data, snapshot.public_revision(now))


def _calendar(request) -> HttpResponse:
    raw = request.GET.get("month")
    if raw is None or not raw.strip():
        return _error(400, "invalid_parameter", "month 必填，格式 YYYY-MM", "month")
    match = _MONTH_PATTERN.match(raw.strip())
    if not match:
        return _error(400, "invalid_parameter", "month 格式必须是 YYYY-MM", "month")
    year, month_no = int(match.group(1)), int(match.group(2))
    if not 1 <= month_no <= 12 or not 1 <= year <= 9999:
        return _error(400, "invalid_parameter", "month 超出有效范围", "month")
    snapshot = content.get_snapshot()
    now = snapshot.now()
    return _envelope(
        request,
        service.calendar_data(snapshot, f"{year:04d}-{month_no:02d}", now=now),
        snapshot.public_revision(now),
    )


_ROUTES = {"home": _home, "posts": _posts, "calendar": _calendar}


def v1(request, path: str) -> HttpResponse:
    """处理 /api/v1/<path>；未知路径也返回 JSON，避免落到静态文件兜底。"""
    try:
        if request.method != "GET":
            response = _error(405, "method_not_allowed", "仅支持 GET")
            response["Allow"] = "GET"
            return response
        handler = _ROUTES.get(path.strip("/"))
        if handler is None:
            return _error(404, "not_found", f"未知接口 /api/v1/{path}")
        return handler(request)
    except content.ContentError:
        logger.exception("内容源不可用")
        return _error(503, "content_unavailable", "内容源暂不可用")
    except Exception:  # noqa: BLE001 - 兜底保证 v1 始终返回 JSON 错误
        logger.exception("v1 接口处理失败")
        return _error(500, "internal_error", "服务器内部错误")
