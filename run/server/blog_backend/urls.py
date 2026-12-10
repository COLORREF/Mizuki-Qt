"""
URL 路由配置
"""
from django.urls import path, re_path
from . import views

urlpatterns = [
    # 首页：返回 blog 入口 HTML
    # 示例：GET /
    path("", views.index_page),

    # 屏蔽浏览器安全探针请求，直接返回 204 No Content
    # 示例：GET /.well-known/traffic-advice
    re_path(r"^\.well-known/", views.well_known),

    # 兜底静态文件托管：未被以上路由匹配的路径均从 www/ 目录提供静态文件
    # 示例：GET /Images/Homepage/1.jpg  →  返回 www/Images/Homepage/1.jpg
    re_path(r"^(?P<path>.+)$", views.static_file),
]
