"""内容规则单元测试：可见性、分类回退、封面映射、字数与稳定 id。"""
import json
import os
import re
import shutil
import tempfile
from datetime import datetime, timedelta
from pathlib import Path
from unittest import mock
from zoneinfo import ZoneInfo

from django.test import TestCase, override_settings

from . import content, service
from .taxonomy import normalise_tags, resolve_category, taxonomy_id
from .wordcount import count_words, strip_markup, summary_from_markdown

SITE_TZ = ZoneInfo("Asia/Shanghai")


def site_now(year: int = 2026, month: int = 1, day: int = 5, hour: int = 12) -> datetime:
    return datetime(year, month, day, hour, 0, tzinfo=SITE_TZ)

HOME = {
    "schema_version": 1,
    "timezone": "Asia/Shanghai",
    "profile": {"name": "Tester", "bio": "bio", "avatar_url": None},
    "home_text": {"title": "T", "subtitles": ["a"]},
    "announcement": {"id": "x", "enabled": True, "title": "n", "text": "t", "closable": True},
    "music": {"enabled": False, "default_track_id": None, "default_volume": 0.5, "default_mode": "sequence", "tracks": []},
}


class FixtureCase(TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, ignore_errors=True)
        self.www = self.root / "www"
        for name in ("posts", "series", "moments", "www/Images/Posts"):
            (self.root / name).mkdir(parents=True, exist_ok=True)
        self.write("home.json", json.dumps(HOME, ensure_ascii=False))
        content.invalidate()
        self.addCleanup(content.invalidate)
        self.override = override_settings(
            SHIRONE_CONTENT_ROOT=str(self.root), SHIRONE_WWW_ROOT=str(self.www)
        )
        self.override.enable()
        self.addCleanup(self.override.disable)

    def write(self, relative: str, text: str) -> Path:
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def post(self, relative: str, front: dict, body: str = "hello world") -> Path:
        lines = "\n".join(f"{key}: {value}" for key, value in front.items())
        return self.write(f"posts/{relative}", f"---\n{lines}\n---\n{body}\n")

    def assertVersionedUrl(self, url: object, path: str) -> re.Match:
        """媒体地址必须保留公开路径并带 8 位版本参数，供客户端区分同路径的不同字节。"""
        self.assertIsInstance(url, str)
        match = re.fullmatch(re.escape(path) + r"\?v=([0-9a-f]{8})", url)
        self.assertIsNotNone(match, f"unexpected media url: {url!r}")
        return match


class VisibilityTests(FixtureCase):
    def test_draft_hidden_and_future_are_excluded(self):
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05"})
        self.post("beta.md", {"title": "Beta", "published": "2026-01-06", "hidden": "true"})
        self.post("gamma.md", {"title": "Gamma", "published": "2999-01-01"})
        self.post("delta.md", {"title": "Delta", "published": "2026-01-07", "draft": "true"})
        snapshot = content.get_snapshot()
        self.assertEqual([post.id for post in snapshot.listable_posts()], ["alpha"])
        self.assertEqual(len(snapshot.posts), 4)

    def test_missing_flags_default_to_visible(self):
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05"})
        self.assertTrue(content.get_snapshot().listable_posts()[0].is_listable(content.get_snapshot().now()))

    def test_missing_published_is_content_error(self):
        self.post("alpha.md", {"title": "Alpha"})
        with self.assertRaises(content.ContentError):
            content.get_snapshot()


class CategoryTests(FixtureCase):
    def test_series_default_category_applies(self):
        self.write("series/s1.md", "---\ntitle: S One\ndefaultCategory: Series Cat\n---\n")
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05", "series": "s1"})
        self.assertEqual(content.get_snapshot().listable_posts()[0].category, "Series Cat")

    def test_explicit_category_wins_and_uncategorized_falls_back(self):
        self.write("series/s1.md", "---\ntitle: S One\ndefaultCategory: Series Cat\n---\n")
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05", "series": "s1", "category": "Explicit"})
        self.post("beta.md", {"title": "Beta", "published": "2026-01-06"})
        categories = {post.id: post.category for post in content.get_snapshot().listable_posts()}
        self.assertEqual(categories, {"alpha": "Explicit", "beta": "未分类"})


class CoverTests(FixtureCase):
    def test_relative_cover_maps_to_public_post_path(self):
        (self.www / "Images" / "Posts" / "alpha").mkdir(parents=True)
        (self.www / "Images" / "Posts" / "alpha" / "cover.webp").write_bytes(b"x")
        self.post("alpha/index.md", {"title": "Alpha", "published": "2026-01-05", "image": '"./cover.webp"'})
        self.assertVersionedUrl(
            content.get_snapshot().listable_posts()[0].cover_url, "/Images/Posts/alpha/cover.webp"
        )

    def test_missing_cover_is_null_not_a_broken_url(self):
        self.post("alpha/index.md", {"title": "Alpha", "published": "2026-01-05", "image": '"./nope.webp"'})
        self.assertIsNone(content.get_snapshot().listable_posts()[0].cover_url)

    def test_escaping_cover_path_is_rejected(self):
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05", "image": '"../../etc/passwd"'})
        self.assertIsNone(content.get_snapshot().listable_posts()[0].cover_url)


class SnapshotTests(FixtureCase):
    def test_duplicate_post_id_is_rejected(self):
        self.post("dup.md", {"title": "One", "published": "2026-01-05"})
        self.post("dup/index.md", {"title": "Two", "published": "2026-01-06"})
        with self.assertRaises(content.ContentError):
            content.get_snapshot()

    def test_revision_changes_when_content_changes(self):
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05"})
        first = content.get_snapshot()
        self.post("beta.md", {"title": "Beta", "published": "2026-01-06"})
        second = content.get_snapshot()
        self.assertNotEqual(first.revision, second.revision)
        self.assertEqual(len(second.listable_posts()), 2)

    def test_broken_content_keeps_previous_snapshot(self):
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05"})
        first = content.get_snapshot()
        self.write("home.json", "{not json")
        self.assertEqual(content.get_snapshot().revision, first.revision)

    def test_encrypted_hidden_home_content_is_redacted(self):
        self.post(
            "secret.md",
            {
                "title": "Secret",
                "published": "2026-01-05",
                "encrypted": "true",
                "hideHomeContent": "true",
                "password": "pw",
                "passwordHint": "hint",
                "description": "original",
            },
            body="private body text",
        )
        post = content.get_snapshot().listable_posts()[0]
        self.assertEqual(post.description, content.ENCRYPTED_DESCRIPTION)
        self.assertIsNone(post.word_count)
        self.assertIsNone(post.cover_url)


class WordCountTests(TestCase):
    def test_cjk_counts_per_character_and_latin_per_run(self):
        self.assertEqual(count_words("你好世界"), 4)
        self.assertEqual(count_words("hello world"), 2)
        self.assertEqual(count_words("hello你好world"), 4)

    def test_code_blocks_and_markup_are_stripped(self):
        text = "a\n\n```js\nconst x = 1;\n```\n\n**b** [c](https://example.com) ![img](x.png)\n<div>d</div>"
        self.assertEqual(count_words(text), 4)

    def test_strip_markup_keeps_visible_link_text(self):
        stripped = strip_markup("[guide](https://example.com/a)")
        self.assertIn("guide", stripped)
        self.assertNotIn("https://", stripped)


class TaxonomyTests(TestCase):
    def test_ids_are_stable_and_normalised(self):
        self.assertEqual(taxonomy_id("category", "Guides"), taxonomy_id("category", "Guides"))
        self.assertEqual(taxonomy_id("tag", "e\u0301"), taxonomy_id("tag", "\u00e9"))
        self.assertRegex(taxonomy_id("tag", "Demo"), r"^tag-[0-9a-f]{16}$")

    def test_tags_are_trimmed_deduped_and_sorted(self):
        self.assertEqual(normalise_tags([" b ", "a", "b", "", None, "A"]), ("A", "a", "b"))

    def test_resolve_category(self):
        self.assertEqual(resolve_category("  ", "Series"), "Series")
        self.assertEqual(resolve_category("", None), "未分类")


class PublicRevisionTests(FixtureCase):
    """revision 必须跟踪公开可见集合，但不能被 today 拖入抖动。"""

    def setUp(self):
        super().setUp()
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05"})
        self.post("future.md", {"title": "Future", "published": "2999-01-01"})
        self.write("moments/m1.md", "---\npublished: 2026-01-05T09:00:00+08:00\n---\nhello\n")

    def test_repeated_calls_return_identical_revision(self):
        snapshot = content.get_snapshot()
        now = site_now()
        self.assertEqual(snapshot.public_revision(now), snapshot.public_revision(now))
        self.assertRegex(snapshot.public_revision(now), r"^[0-9a-f]{16}$")

    def test_publication_crossing_changes_public_revision_not_base(self):
        snapshot = content.get_snapshot()
        before = snapshot.public_revision(site_now())
        after_moment = datetime(2999, 1, 2, 12, 0, tzinfo=SITE_TZ)
        after = snapshot.public_revision(after_moment)
        self.assertNotEqual(before, after)
        self.assertEqual([post.id for post in snapshot.listable_posts(site_now())], ["alpha"])
        self.assertEqual(
            [post.id for post in snapshot.listable_posts(after_moment)],
            ["alpha", "future"],
        )
        # 时间往前走不应触发快照重建，基础修订号保持不变。
        self.assertIs(content.get_snapshot(), snapshot)
        self.assertEqual(content.get_snapshot().revision, snapshot.revision)

    def test_moment_hidden_toggle_changes_revision(self):
        snapshot = content.get_snapshot()
        now = site_now()
        before = snapshot.public_revision(now)
        self.assertEqual([moment.id for moment in snapshot.listable_moments(now)], ["m1"])
        self.write(
            "moments/m1.md",
            "---\npublished: 2026-01-05T09:00:00+08:00\nhidden: true\n---\nhello\n",
        )
        updated = content.get_snapshot()
        self.assertIsNot(updated, snapshot)
        self.assertEqual(updated.listable_moments(now), [])
        self.assertNotEqual(updated.public_revision(now), before)


class ImageRevisionTests(FixtureCase):
    """引用图片的存在性/大小/mtime 必须参与快照签名与 revision。"""

    def _missing_cover(self) -> Path:
        self.post(
            "alpha/index.md",
            {"title": "Alpha", "published": "2026-01-05", "image": '"./cover.webp"'},
        )
        return self.www / "Images" / "Posts" / "alpha" / "cover.webp"

    def test_missing_cover_gains_url_and_revision_when_image_added(self):
        cover = self._missing_cover()
        first = content.get_snapshot()
        self.assertIsNone(first.listable_posts()[0].cover_url)
        self.assertIn(cover, first.image_paths)
        revision_before = first.public_revision()

        cover.parent.mkdir(parents=True, exist_ok=True)
        cover.write_bytes(b"image-bytes")

        second = content.get_snapshot()
        self.assertIsNot(second, first)
        self.assertVersionedUrl(second.listable_posts()[0].cover_url, "/Images/Posts/alpha/cover.webp")
        self.assertNotEqual(second.revision, first.revision)
        self.assertNotEqual(second.public_revision(), revision_before)

    def test_deleting_cover_clears_url_and_changes_revision(self):
        cover = self._missing_cover()
        cover.parent.mkdir(parents=True, exist_ok=True)
        cover.write_bytes(b"image-bytes")
        first = content.get_snapshot()
        self.assertVersionedUrl(first.listable_posts()[0].cover_url, "/Images/Posts/alpha/cover.webp")

        cover.unlink()
        second = content.get_snapshot()
        self.assertIsNot(second, first)
        self.assertIsNone(second.listable_posts()[0].cover_url)
        self.assertNotEqual(second.revision, first.revision)

    def test_replacing_cover_keeps_path_but_changes_version_and_revision(self):
        cover = self._missing_cover()
        cover.parent.mkdir(parents=True, exist_ok=True)
        cover.write_bytes(b"v1")
        os.utime(cover, ns=(1_000_000_000, 2_000_000_000))
        first = content.get_snapshot()
        before = self.assertVersionedUrl(
            first.listable_posts()[0].cover_url, "/Images/Posts/alpha/cover.webp"
        )

        # 同一路径换成不同字节：路径不变，但版本参数与 revision 都必须变化，
        # 客户端才能据此重新下载而不是沿用旧图。
        cover.write_bytes(b"version-two-with-different-length")
        os.utime(cover, ns=(1_000_000_000, 3_000_000_000))
        second = content.get_snapshot()
        after = self.assertVersionedUrl(
            second.listable_posts()[0].cover_url, "/Images/Posts/alpha/cover.webp"
        )
        self.assertNotEqual(after.group(1), before.group(1))
        self.assertNotEqual(second.revision, first.revision)

    def test_unchanged_cover_file_keeps_same_version_and_revision(self):
        cover = self._missing_cover()
        cover.parent.mkdir(parents=True, exist_ok=True)
        cover.write_bytes(b"v1")
        os.utime(cover, ns=(1_000_000_000, 2_000_000_000))
        first = content.get_snapshot()
        second = content.get_snapshot()
        self.assertIs(second, first)
        self.assertEqual(
            second.listable_posts()[0].cover_url, first.listable_posts()[0].cover_url
        )

    def test_unchanged_signature_reuses_snapshot_without_reparsing(self):
        cover = self._missing_cover()
        cover.parent.mkdir(parents=True, exist_ok=True)
        cover.write_bytes(b"image-bytes")
        first = content.get_snapshot()
        with mock.patch.object(
            content, "_load_posts", side_effect=AssertionError("posts reparsed")
        ):
            self.assertIs(content.get_snapshot(), first)
            self.assertIs(content.get_snapshot(), first)
        (self.www / "Images" / "unrelated.webp").write_bytes(b"x")
        self.assertIs(content.get_snapshot(), first)

    def test_cache_key_includes_resource_root(self):
        cover = self._missing_cover()
        cover.parent.mkdir(parents=True, exist_ok=True)
        cover.write_bytes(b"image-bytes")
        first = content.get_snapshot()
        self.assertVersionedUrl(first.listable_posts()[0].cover_url, "/Images/Posts/alpha/cover.webp")

        other_www = self.root / "www2"
        (other_www / "Images" / "Posts" / "alpha").mkdir(parents=True)
        with self.settings(SHIRONE_WWW_ROOT=str(other_www)):
            second = content.get_snapshot()
            self.assertIsNot(second, first)
            self.assertIsNone(second.listable_posts()[0].cover_url)

    def test_profile_avatar_and_music_cover_changes_invalidate(self):
        home = json.loads(json.dumps(HOME))
        home["profile"]["avatar_url"] = "/Images/Profile/avatar.webp"
        home["music"] = {
            "enabled": True,
            "default_track_id": "track-a",
            "default_volume": 0.5,
            "default_mode": "sequence",
            "tracks": [
                {
                    "id": "track-a",
                    "title": "A",
                    "artist": "B",
                    "cover_url": "/Images/Music/track-a.webp",
                    "duration_seconds": 10,
                }
            ],
        }
        self.write("home.json", json.dumps(home))
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05"})

        first = content.get_snapshot()
        self.assertIsNone(first.home["profile"]["avatar_url"])
        self.assertIsNone(first.home["music"]["tracks"][0]["cover_url"])

        avatar = self.www / "Images" / "Profile" / "avatar.webp"
        avatar.parent.mkdir(parents=True)
        avatar.write_bytes(b"a")
        second = content.get_snapshot()
        self.assertVersionedUrl(second.home["profile"]["avatar_url"], "/Images/Profile/avatar.webp")
        self.assertNotEqual(second.revision, first.revision)

        music = self.www / "Images" / "Music" / "track-a.webp"
        music.parent.mkdir(parents=True)
        music.write_bytes(b"m")
        third = content.get_snapshot()
        self.assertVersionedUrl(
            third.home["music"]["tracks"][0]["cover_url"], "/Images/Music/track-a.webp"
        )
        self.assertNotEqual(third.revision, second.revision)


class PublishedAtTests(FixtureCase):
    """publishedAt/updatedAt 优先级、时区与解析失败口径。"""

    def test_published_at_precision_wins_over_published_date(self):
        self.post(
            "future.md",
            {
                "title": "Future",
                "published": "2026-01-01",
                "publishedAt": "2999-01-01T00:00:00+08:00",
            },
        )
        snapshot = content.get_snapshot()
        self.assertEqual(snapshot.posts[0].published_at.year, 2999)
        self.assertEqual(snapshot.listable_posts(site_now()), [])

    def test_invalid_published_at_is_content_error(self):
        path = self.post(
            "bad.md",
            {
                "title": "Bad",
                "published": "2026-01-01",
                "publishedAt": '"tomorrow"',
            },
        )
        with self.assertRaises(content.ContentError) as raised:
            content.get_snapshot()
        message = str(raised.exception)
        self.assertIn("publishedAt", message)
        self.assertIn(str(path), message)

    def test_invalid_published_field_is_named_in_error(self):
        path = self.post("bad.md", {"title": "Bad", "published": '"not-a-date"'})
        with self.assertRaises(content.ContentError) as raised:
            content.get_snapshot()
        message = str(raised.exception)
        self.assertIn("published", message)
        self.assertIn(str(path), message)

    def test_published_at_offset_respects_site_timezone_boundary(self):
        self.post(
            "offset.md",
            {"title": "Offset", "publishedAt": '"2026-01-01T00:00:00+00:00"'},
        )
        snapshot = content.get_snapshot()
        post = snapshot.posts[0]
        expected = datetime(2026, 1, 1, 8, 0, tzinfo=SITE_TZ)
        self.assertEqual(post.published_at, expected)
        just_before = datetime(2026, 1, 1, 7, 59, tzinfo=SITE_TZ)
        self.assertEqual(snapshot.listable_posts(just_before), [])
        self.assertEqual([item.id for item in snapshot.listable_posts(expected)], ["offset"])

    def test_date_only_values_are_local_midnight(self):
        self.post("a.md", {"title": "A", "published": "2026-02-03"})
        self.post("b.md", {"title": "B", "publishedAt": '"2026-02-04"'})
        posts = {post.id: post for post in content.get_snapshot().posts}
        self.assertEqual(posts["a"].published_at, datetime(2026, 2, 3, 0, 0, tzinfo=SITE_TZ))
        self.assertEqual(posts["b"].published_at, datetime(2026, 2, 4, 0, 0, tzinfo=SITE_TZ))

    def test_naive_datetime_is_interpreted_in_site_timezone(self):
        self.post(
            "naive.md",
            {"title": "Naive", "publishedAt": '"2026-01-01T08:30:00"'},
        )
        post = content.get_snapshot().posts[0]
        self.assertEqual(post.published_at.tzinfo, SITE_TZ)
        self.assertEqual(post.published_at.utcoffset(), timedelta(hours=8))
        self.assertEqual(post.published_at, datetime(2026, 1, 1, 8, 30, tzinfo=SITE_TZ))

    def test_updated_at_precision_wins_over_updated_date(self):
        self.post(
            "alpha.md",
            {
                "title": "Alpha",
                "published": "2026-01-01",
                "updated": "2024-01-01",
                "updatedAt": '"2999-01-01T00:00:00+08:00"',
            },
        )
        self.assertEqual(content.get_snapshot().posts[0].updated_at.year, 2999)

    def test_moment_published_at_is_supported(self):
        self.write(
            "moments/m1.md",
            "---\npublishedAt: 2026-01-05T09:00:00+08:00\n---\nhello\n",
        )
        snapshot = content.get_snapshot()
        self.assertEqual([moment.id for moment in snapshot.listable_moments(site_now())], ["m1"])

    def test_moment_invalid_published_at_is_named(self):
        path = self.write(
            "moments/m1.md",
            "---\npublishedAt: \"later\"\n---\nhello\n",
        )
        with self.assertRaises(content.ContentError) as raised:
            content.get_snapshot()
        message = str(raised.exception)
        self.assertIn("publishedAt", message)
        self.assertIn(str(path), message)

    def test_calendar_and_stats_use_resolved_datetime(self):
        self.post(
            "alpha.md",
            {
                "title": "Alpha",
                "published": "2026-01-01",
                "publishedAt": '"2026-06-15T10:00:00+08:00"',
            },
        )
        snapshot = content.get_snapshot()
        calendar = service.calendar_data(snapshot, "2026-06")
        self.assertEqual(
            [(day["date"], day["count"]) for day in calendar["days"]],
            [("2026-06-15", 1)],
        )
        self.assertEqual(service.calendar_data(snapshot, "2026-01")["days"], [])
        later = datetime(2026, 12, 9, 12, 0, tzinfo=SITE_TZ)
        stats = service.stats(snapshot.listable_posts(later), 0, later.date())
        self.assertEqual(stats["last_activity"], "2026-06-15T10:00:00+08:00")


class TitleAndDescriptionTests(FixtureCase):
    """title 必须存在；description 缺失时按公开正文派生（加密正文绝不使用）。"""

    def test_missing_title_is_content_error(self):
        self.post("a.md", {"published": "2026-01-01"})
        with self.assertRaises(content.ContentError) as raised:
            content.get_snapshot()
        self.assertIn("title", str(raised.exception))

    def test_blank_title_is_content_error(self):
        self.post("a.md", {"title": '""', "published": "2026-01-01"})
        with self.assertRaises(content.ContentError) as raised:
            content.get_snapshot()
        self.assertIn("title", str(raised.exception))

    def test_non_string_title_is_content_error(self):
        self.post("a.md", {"title": "123", "published": "2026-01-01"})
        with self.assertRaises(content.ContentError) as raised:
            content.get_snapshot()
        self.assertIn("title", str(raised.exception))

    def test_description_falls_back_to_cleaned_body(self):
        body = "# Heading\n\nHello **world**! [link](https://e.com) `inline`\n\n```js\nconst hidden = 1;\n```\n"
        self.post("a.md", {"title": "A", "published": "2026-01-01"}, body=body)
        post = content.get_snapshot().posts[0]
        self.assertEqual(post.description, "Heading Hello world ! link inline")
        self.assertLessEqual(len(post.description), 160)
        self.assertNotIn("hidden", post.description)

    def test_description_falls_back_for_mdx(self):
        body = (
            "import Alert from './Alert.svelte';\n\n"
            "export const meta = {\n  title: 'T',\n};\n\n"
            "# Intro\n\nVisible **text**\n\n<Badge>tag</Badge>\n"
        )
        self.post("a.mdx", {"title": "A", "published": "2026-01-01"}, body=body)
        post = content.get_snapshot().posts[0]
        self.assertEqual(post.description, "Intro Visible text tag")
        self.assertNotIn("Alert", post.description)
        self.assertNotIn("title", post.description)

    def test_description_is_capped_at_160_characters(self):
        body = "word " * 100
        self.post("a.md", {"title": "A", "published": "2026-01-01"}, body=body)
        post = content.get_snapshot().posts[0]
        self.assertEqual(post.description, (" ".join(["word"] * 100))[:160])
        self.assertEqual(len(post.description), 160)

    def test_encrypted_post_never_derives_description_from_body(self):
        self.post(
            "secret.md",
            {"title": "Secret", "published": "2026-01-01", "encrypted": "true"},
            body="private body text",
        )
        post = content.get_snapshot().posts[0]
        self.assertEqual(post.description, "")
        self.assertNotIn("private", post.description)

    def test_encrypted_post_uses_frontmatter_description(self):
        self.post(
            "secret.md",
            {
                "title": "Secret",
                "published": "2026-01-01",
                "encrypted": "true",
                "description": '"Public summary"',
            },
            body="private body text",
        )
        self.assertEqual(content.get_snapshot().posts[0].description, "Public summary")


class PublicImageContainmentTests(FixtureCase):
    """``/Images/...`` 公开路径必须规范化并限制在 www/Images 内。"""

    def test_dotdot_in_absolute_images_url_is_rejected(self):
        (self.www / "secret.webp").write_bytes(b"x")
        self.post(
            "a.md",
            {"title": "A", "published": "2026-01-05", "image": '"/Images/../secret.webp"'},
        )
        self.assertIsNone(content.get_snapshot().posts[0].cover_url)

    def test_deep_dotdot_in_absolute_images_url_is_rejected(self):
        (self.www / "secret.webp").write_bytes(b"x")
        self.post(
            "a.md",
            {
                "title": "A",
                "published": "2026-01-05",
                "image": '"/Images/Posts/../../secret.webp"',
            },
        )
        self.assertIsNone(content.get_snapshot().posts[0].cover_url)

    def test_contained_absolute_images_url_is_normalised(self):
        cover = self.www / "Images" / "Posts" / "guide" / "cover.webp"
        cover.parent.mkdir(parents=True)
        cover.write_bytes(b"x")
        self.post(
            "a.md",
            {
                "title": "A",
                "published": "2026-01-05",
                "image": '"/Images/Posts/guide/cover.webp"',
            },
        )
        self.assertVersionedUrl(
            content.get_snapshot().posts[0].cover_url, "/Images/Posts/guide/cover.webp"
        )

    def test_home_avatar_containment_is_enforced(self):
        (self.www / "secret.webp").write_bytes(b"x")
        home = json.loads(json.dumps(HOME))
        home["profile"]["avatar_url"] = "/Images/../secret.webp"
        self.write("home.json", json.dumps(home))
        self.assertIsNone(content.get_snapshot().home["profile"]["avatar_url"])


class HomeConfigValidationTests(FixtureCase):
    """home.json 结构错误必须是 ContentError：既不能 500，也不能悄悄丢掉配置。"""

    def _write_home(self, **overrides) -> None:
        home = json.loads(json.dumps(HOME))
        home.update(overrides)
        self.write("home.json", json.dumps(home, ensure_ascii=False))

    def _assert_content_error_mentions(self, *fragments: str) -> None:
        with self.assertRaises(content.ContentError) as raised:
            content.get_snapshot()
        message = str(raised.exception)
        for fragment in fragments:
            self.assertIn(fragment, message)

    def test_music_wrong_type_is_content_error(self):
        self._write_home(music=[])
        self._assert_content_error_mentions("home.json", "music")

    def test_tracks_wrong_type_is_content_error(self):
        self._write_home(music={"enabled": True, "tracks": "nope"})
        self._assert_content_error_mentions("music.tracks")

    def test_track_entry_wrong_type_is_content_error(self):
        self._write_home(music={"enabled": True, "tracks": [1]})
        self._assert_content_error_mentions("music.tracks")

    def test_profile_wrong_type_is_content_error(self):
        self._write_home(profile=[])
        self._assert_content_error_mentions("profile")

    def test_home_text_wrong_type_is_content_error(self):
        self._write_home(home_text=[])
        self._assert_content_error_mentions("home_text")

    def test_announcement_action_wrong_type_is_content_error(self):
        self._write_home(
            announcement={
                "id": "x",
                "enabled": True,
                "title": "n",
                "text": "t",
                "closable": True,
                "action": [],
            }
        )
        self._assert_content_error_mentions("announcement.action")

    def test_schema_version_bool_is_content_error(self):
        # JSON true 在 Python 中等值于 1，必须显式排除布尔值。
        self._write_home(schema_version=True)
        self._assert_content_error_mentions("schema_version")

    def test_broken_shape_keeps_previous_valid_snapshot(self):
        self.post("alpha.md", {"title": "Alpha", "published": "2026-01-05"})
        first = content.get_snapshot()
        self._write_home(music=[])
        with self.assertLogs("blog_backend.content", level="ERROR"):
            second = content.get_snapshot()
        self.assertIs(second, first)
        self.assertEqual(second.listable_posts()[0].id, "alpha")

    def test_first_load_with_broken_shape_raises_content_error(self):
        content.invalidate()
        self._write_home(home_text=[])
        with self.assertRaises(content.ContentError):
            content.get_snapshot()


class ListableMomentsTests(FixtureCase):
    """Snapshot.listable_moments 无参调用不能因参数遮蔽而崩溃。"""

    def test_listable_moments_works_without_argument(self):
        self.write("moments/visible.md", "---\npublished: 2026-01-05T09:00:00+08:00\n---\na\n")
        self.write(
            "moments/hidden.md",
            "---\npublished: 2026-01-05T09:00:00+08:00\nhidden: true\n---\nb\n",
        )
        self.write(
            "moments/draft.md",
            "---\npublished: 2026-01-05T09:00:00+08:00\ndraft: true\n---\nc\n",
        )
        snapshot = content.get_snapshot()
        self.assertEqual([moment.id for moment in snapshot.listable_moments()], ["visible"])

    def test_listable_moments_accepts_explicit_time(self):
        self.write("moments/future.md", "---\npublished: 2999-01-01T09:00:00+08:00\n---\na\n")
        snapshot = content.get_snapshot()
        self.assertEqual(snapshot.listable_moments(site_now()), [])
        self.assertEqual(
            [moment.id for moment in snapshot.listable_moments(datetime(2999, 1, 2, tzinfo=SITE_TZ))],
            ["future"],
        )


class WordCountCleanupTests(TestCase):
    """F11：~~~ 围栏与多行 MDX import/export 不计入词数。"""

    def test_tilde_fenced_code_block_is_stripped(self):
        self.assertEqual(count_words("a\n\n~~~python\nsecret_variable = 123\n~~~\n\nb"), 2)

    def test_tilde_fence_with_info_and_longer_backtick_fence(self):
        self.assertEqual(count_words("~~~js\nconst x = 1;\n~~~\ntext"), 1)
        self.assertEqual(count_words("````markdown\n```js\nconst y = 2;\n```\n````\ntext"), 1)

    def test_multiline_export_statement_is_stripped(self):
        text = (
            "Visible\n\n"
            "export const meta = {\n  title: 'T',\n  tags: ['a', 'b'],\n};\n\n"
            "Tail"
        )
        self.assertEqual(count_words(text), 2)

    def test_multiline_import_statement_is_stripped(self):
        text = (
            'import {\n  Foo,\n  Bar,\n} from "./x";\n\n'
            "Text"
        )
        self.assertEqual(count_words(text), 1)

    def test_inline_code_text_is_kept(self):
        self.assertEqual(count_words("use `inline` code"), 3)

    def test_unclosed_fence_strips_rest_of_document(self):
        self.assertEqual(count_words("visible\n\n```js\nconst x = 1;\nstill code"), 1)

    def test_summary_from_markdown_cleans_and_limits(self):
        self.assertEqual(summary_from_markdown("**bold** [link](https://e.com)"), "bold link")
        self.assertEqual(summary_from_markdown("word " * 100, 10), "word word ")


class DirectoryOrderingTests(FixtureCase):
    """目录集合按名称码点升序，而不是按计数排序；计数仍来自完整可列出集合。"""

    def test_categories_tags_and_series_sort_by_name_not_count(self):
        self.write(
            "series/zseries.md",
            '---\ntitle: "Zulu Series"\ndefaultCategory: "Zeta"\n---\n',
        )
        self.write(
            "series/aseries.md",
            '---\ntitle: "Alpha Series"\ndefaultCategory: "Alpha"\n---\n',
        )
        # 分类计数：Zeta=3 > Alpha=1；标签计数：z-tag=2 > a-tag=1；
        # 系列计数：Zulu Series=2 > Alpha Series=1。三者按计数排序与按名称排序相反。
        self.post(
            "p1.md",
            {
                "title": "P1",
                "published": "2026-01-01",
                "category": "Zeta",
                "series": "zseries",
                "tags": '["z-tag"]',
            },
        )
        self.post(
            "p2.md",
            {
                "title": "P2",
                "published": "2026-01-02",
                "category": "Zeta",
                "series": "zseries",
                "tags": '["z-tag"]',
            },
        )
        self.post(
            "p3.md",
            {
                "title": "P3",
                "published": "2026-01-03",
                "category": "Zeta",
                "series": "aseries",
                "tags": '["a-tag"]',
            },
        )
        self.post(
            "p4.md",
            {"title": "P4", "published": "2026-01-04", "category": "Alpha"},
        )
        snapshot = content.get_snapshot()
        data = service.directory(snapshot.listable_posts(site_now()), snapshot)
        self.assertEqual(
            [(item["name"], item["count"]) for item in data["categories"]],
            [("Alpha", 1), ("Zeta", 3)],
        )
        self.assertEqual(
            [(item["name"], item["count"]) for item in data["tags"]],
            [("a-tag", 1), ("z-tag", 2)],
        )
        self.assertEqual(
            [(item["name"], item["count"]) for item in data["series"]],
            [("Alpha Series", 1), ("Zulu Series", 2)],
        )

