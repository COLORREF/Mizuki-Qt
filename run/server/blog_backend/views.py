"""
API 视图
"""
from pathlib import Path
from django.http import HttpResponse, Http404

WASM_ROOT = Path(__file__).resolve().parent.parent / "www"


def index_page(request):
    """博客首页"""
    index_path = WASM_ROOT / "index.html"
    if not index_path.is_file():
        raise Http404("index.html not found")
    return HttpResponse(
        index_path.read_bytes(),
        content_type="text/html; charset=utf-8",
    )


def well_known(request, path=None):
    """屏蔽浏览器探针请求（.well-known/*）"""
    return HttpResponse(status=204)


def banner_images(request):
    """只提供内容顺序与资源地址，播放行为由客户端决定。"""
    import json
    from django.http import JsonResponse
    viewport = request.GET.get("viewport", "desktop")
    theme = request.GET.get("theme", "light")
    if viewport not in ("desktop", "mobile") or theme not in ("light", "dark"):
        return JsonResponse({"error": "Invalid viewport or theme"}, status=400)
    config = json.loads(Path(__file__).with_name("banner_images.json").read_text(encoding="utf-8"))
    response = JsonResponse({"images": [{"url": url} for url in config[viewport][theme]]})
    response["Cache-Control"] = "no-store"
    return response


def demo_post_cover(request):
    """TODO: UI 原型专用，正式文章接口接入后移除此入口。"""
    from django.http import FileResponse
    return FileResponse((WASM_ROOT / "Images/Posts/guide-cover.jpeg").open("rb"), content_type="image/jpeg")


def demo_music_cover(request):
    """TODO: 音乐播放器 UI 原型封面，正式曲目接口接入后移除。"""
    from django.http import FileResponse
    return FileResponse((WASM_ROOT / "Images/Music/dazbee.webp").open("rb"), content_type="image/webp")
