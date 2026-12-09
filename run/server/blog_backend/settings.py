"""
Django 博客后端配置
"""
import os
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent.parent

SECRET_KEY = "django-insecure-blog-wasm-dev-key-2024"

DEBUG = True

ALLOWED_HOSTS = ["*"]

INSTALLED_APPS = [
    "django.contrib.contenttypes",
    "django.contrib.staticfiles",
    "corsheaders",
]

MIDDLEWARE = [
    "django.middleware.security.SecurityMiddleware",
    "django.middleware.common.CommonMiddleware",
    "django.middleware.clickjacking.XFrameOptionsMiddleware",
    "corsheaders.middleware.CorsMiddleware",
]

# 允许 WASM 跨域请求
CORS_ALLOW_ALL_ORIGINS = True

ROOT_URLCONF = "blog_backend.urls"

WSGI_APPLICATION = "blog_backend.wsgi.application"

# 模板目录: run/server/templates/
TEMPLATES = [
    {
        "BACKEND": "django.template.backends.django.DjangoTemplates",
        "DIRS": [BASE_DIR / "templates"],
        "APP_DIRS": True,
    }
]

# 数据库: SQLite, 存放在 run/server/db.sqlite3
DATABASES = {
    "default": {
        "ENGINE": "django.db.backends.sqlite3",
        "NAME": BASE_DIR / "db.sqlite3",
    }
}

LANGUAGE_CODE = "zh-hans"
TIME_ZONE = "Asia/Shanghai"
USE_I18N = True
USE_TZ = True

STATIC_URL = "/static/"
DEFAULT_AUTO_FIELD = "django.db.models.BigAutoField"

# 首页数据源: 内容原稿目录与静态资源根目录(公开图片由 /Images/... 提供)
SHIRONE_CONTENT_ROOT = BASE_DIR / "content" / "shirone"
SHIRONE_WWW_ROOT = BASE_DIR / "www"
