"""只读 v1 接口合约测试：真实内容源的端到端行为。"""
import json
from datetime import date, datetime
from unittest import mock
from zoneinfo import ZoneInfo

from django.test import TestCase

from . import content

SITE_TZ = ZoneInfo("Asia/Shanghai")


def get_json(client, path, **extra):
    response = client.get(path, **extra)
    payload = json.loads(response.content) if response.content else None
    return response, payload


class HomeEndpointTests(TestCase):
    def setUp(self):
        content.invalidate()
        self.addCleanup(content.invalidate)

    def test_envelope_and_required_fields(self):
        response, payload = get_json(self.client, "/api/v1/home")
        self.assertEqual(response.status_code, 200)
        self.assertEqual(response["Content-Type"], "application/json; charset=utf-8")
        self.assertEqual(response["Cache-Control"], "no-cache")
        self.assertEqual(payload["schema_version"], 1)
        self.assertRegex(payload["revision"], r"^[0-9a-f]{16}$")
        data = payload["data"]
        for key in (
            "timezone",
            "today",
            "home_text",
            "profile",
            "announcement",
            "music",
            "categories",
            "tags",
            "series",
            "stats",
            "posts",
        ):
            self.assertIn(key, data)
        self.assertEqual(data["timezone"], "Asia/Shanghai")

    def test_stats_match_real_content(self):
        _, payload = get_json(self.client, "/api/v1/home")
        stats = payload["data"]["stats"]
        self.assertEqual(stats["posts"], 20)
        self.assertEqual(stats["moments"], 6)
        self.assertEqual(stats["categories"], 2)
        self.assertEqual(stats["series"], 2)
        self.assertEqual(stats["tags"], 27)
        self.assertEqual(stats["words"], 5856)
        earliest = date(2023, 8, 1)
        expected_days = (date.fromisoformat(payload["data"]["today"]) - earliest).days
        self.assertEqual(stats["running_days"], expected_days)
        self.assertEqual(stats["last_activity"], "2026-08-29T00:00:00+08:00")

    def test_directory_counts_and_series_default_category(self):
        _, payload = get_json(self.client, "/api/v1/home")
        data = payload["data"]
        self.assertEqual(
            [(item["name"], item["count"]) for item in data["categories"]],
            [("Examples", 7), ("Guides", 13)],
        )
        self.assertEqual(
            {item["name"]: item["count"] for item in data["categories"]},
            {"Examples": 7, "Guides": 13},
        )
        self.assertEqual(
            [(item["name"], item["count"]) for item in data["series"]],
            [("Markdown Syntax Guide", 3), ("Media Embeds", 2)],
        )
        tag_names = [item["name"] for item in data["tags"]]
        self.assertEqual(tag_names, sorted(tag_names))
        self.assertEqual(len(tag_names), 27)
        self.assertTrue(all(item["id"].startswith("category-") for item in data["categories"]))
        self.assertTrue(all(len(item["id"]) == len("category-") + 16 for item in data["categories"]))

    def test_music_metadata_matches_content(self):
        _, payload = get_json(self.client, "/api/v1/home")
        music = payload["data"]["music"]
        self.assertTrue(music["enabled"])
        self.assertEqual(music["default_track_id"], "dazbee")
        self.assertEqual(music["default_mode"], "sequence")
        self.assertAlmostEqual(music["default_volume"], 0.7)
        first = music["tracks"][0]
        self.assertEqual(first["id"], "dazbee")
        self.assertEqual(first["title"], "口笛で愛は歌えない")
        self.assertEqual(first["artist"], "Dazbee")
        self.assertEqual(first["duration_seconds"], 241)
        self.assertRegex(first["cover_url"], r"^/Images/Music/dazbee\.webp\?v=[0-9a-f]{8}$")

    def test_drafts_and_encrypted_content_are_not_leaked(self):
        response, payload = get_json(self.client, "/api/v1/home")
        body = response.content.decode("utf-8")
        ids = [item["id"] for item in payload["data"]["posts"]["items"]]
        self.assertNotIn("draft", ids)
        self.assertNotIn("markdown-fields", ids)
        self.assertNotIn("shirone-secret", body)
        self.assertNotIn("passwordHint", body)
        encrypted = next(item for item in payload["data"]["posts"]["items"] if item["id"] == "encrypted-demo")
        self.assertTrue(encrypted["encrypted"])
        self.assertTrue(encrypted["pinned"])
        self.assertIsNone(encrypted["word_count"])
        self.assertIsNone(encrypted["cover_url"])
        self.assertEqual(encrypted["description"], content.ENCRYPTED_DESCRIPTION)

    def test_post_ids_and_cover_mapping(self):
        _, payload = get_json(self.client, "/api/v1/posts?page_size=50")
        items = {item["id"]: item for item in payload["data"]["items"]}
        self.assertIn("guide", items)
        self.assertIn("image-grid-demo", items)
        self.assertRegex(
            items["guide"]["cover_url"], r"^/Images/Posts/guide/cover\.jpeg\?v=[0-9a-f]{8}$"
        )
        self.assertIsNone(items["markdown-extended"]["cover_url"])
        self.assertEqual(items["markdown-extended"]["category"]["name"], "Guides")

    def test_revision_is_stable_between_requests(self):
        _, first = get_json(self.client, "/api/v1/home")
        _, second = get_json(self.client, "/api/v1/home")
        self.assertEqual(first["revision"], second["revision"])

    def test_revision_ignores_today_but_etag_changes(self):
        day_one = datetime(2026, 12, 9, 12, 0, tzinfo=SITE_TZ)
        day_two = datetime(2026, 12, 10, 12, 0, tzinfo=SITE_TZ)
        with mock.patch.object(content, "_now", lambda tz: day_one.astimezone(tz)):
            first_response, first = get_json(self.client, "/api/v1/home")
            again_response, again = get_json(self.client, "/api/v1/home")
        with mock.patch.object(content, "_now", lambda tz: day_two.astimezone(tz)):
            second_response, second = get_json(self.client, "/api/v1/home")
        self.assertEqual(first["data"]["today"], "2026-12-09")
        self.assertEqual(second["data"]["today"], "2026-12-10")
        self.assertEqual(first["revision"], again["revision"])
        self.assertEqual(first["revision"], second["revision"])
        self.assertEqual(first_response["ETag"], again_response["ETag"])
        self.assertNotEqual(first_response["ETag"], second_response["ETag"])

    def test_publication_crossing_changes_revision_without_rebuild(self):
        snapshot = content.get_snapshot()
        base_revision = snapshot.revision
        current = datetime(2026, 12, 9, 12, 0, tzinfo=SITE_TZ)
        early = datetime(2023, 7, 1, 12, 0, tzinfo=SITE_TZ)
        self.assertFalse(snapshot.listable_posts(early))
        self.assertNotEqual(snapshot.public_revision(early), snapshot.public_revision(current))
        with mock.patch.object(content, "_now", lambda tz: early.astimezone(tz)):
            _, payload = get_json(self.client, "/api/v1/home")
        self.assertEqual(payload["data"]["stats"]["posts"], 0)
        self.assertEqual(payload["data"]["posts"]["total"], 0)
        self.assertEqual(payload["revision"], snapshot.public_revision(early))
        rebuilt = content.get_snapshot()
        self.assertIs(rebuilt, snapshot)
        self.assertEqual(rebuilt.revision, base_revision)

    def test_etag_returns_not_modified(self):
        response, _ = get_json(self.client, "/api/v1/home")
        etag = response["ETag"]
        cached = self.client.get("/api/v1/home", headers={"If-None-Match": etag})
        self.assertEqual(cached.status_code, 304)
        self.assertEqual(cached.content, b"")


class PostsEndpointTests(TestCase):
    def setUp(self):
        content.invalidate()
        self.addCleanup(content.invalidate)

    def test_default_page(self):
        _, payload = get_json(self.client, "/api/v1/posts")
        data = payload["data"]
        self.assertEqual((data["page"], data["page_size"], data["total"], data["has_more"]), (1, 10, 20, True))
        self.assertEqual(len(data["items"]), 10)
        self.assertEqual(data["filters"], {"category_id": None, "tag_id": None, "series_id": None})

    def test_pinned_first_then_published_desc(self):
        _, payload = get_json(self.client, "/api/v1/posts?page_size=50")
        items = payload["data"]["items"]
        pinned = [item["pinned"] for item in items]
        self.assertEqual(pinned[:3], [True, True, True])
        self.assertFalse(any(pinned[3:]))
        rest = [item["published_at"] for item in items[3:]]
        self.assertEqual(rest, sorted(rest, reverse=True))

    def test_pagination_advances_without_duplicates(self):
        _, first = get_json(self.client, "/api/v1/posts?page=1&page_size=7")
        _, second = get_json(self.client, "/api/v1/posts?page=2&page_size=7")
        _, third = get_json(self.client, "/api/v1/posts?page=3&page_size=7")
        ids = [item["id"] for item in first["data"]["items"] + second["data"]["items"] + third["data"]["items"]]
        self.assertEqual(len(ids), 20)
        self.assertEqual(len(set(ids)), 20)
        self.assertTrue(first["data"]["has_more"])
        self.assertFalse(third["data"]["has_more"])

    def test_page_beyond_end_is_empty_but_total_is_real(self):
        _, payload = get_json(self.client, "/api/v1/posts?page=9&page_size=10")
        self.assertEqual(payload["data"]["items"], [])
        self.assertEqual(payload["data"]["total"], 20)
        self.assertFalse(payload["data"]["has_more"])

    def test_category_filter(self):
        _, home = get_json(self.client, "/api/v1/home")
        guides = next(item for item in home["data"]["categories"] if item["name"] == "Guides")
        _, payload = get_json(self.client, f"/api/v1/posts?category_id={guides['id']}&page_size=50")
        data = payload["data"]
        self.assertEqual(data["total"], 13)
        self.assertTrue(all(item["category"]["id"] == guides["id"] for item in data["items"]))
        self.assertEqual(data["filters"]["category_id"], guides["id"])

    def test_series_filter(self):
        _, home = get_json(self.client, "/api/v1/home")
        series = next(item for item in home["data"]["series"] if item["name"] == "Media Embeds")
        _, payload = get_json(self.client, f"/api/v1/posts?series_id={series['id']}&page_size=50")
        self.assertEqual(payload["data"]["total"], 2)
        self.assertTrue(all(item["series_id"] == series["id"] for item in payload["data"]["items"]))

    def test_tag_filter(self):
        _, home = get_json(self.client, "/api/v1/home")
        tag = home["data"]["tags"][0]
        _, payload = get_json(self.client, f"/api/v1/posts?tag_id={tag['id']}&page_size=50")
        self.assertEqual(payload["data"]["total"], tag["count"])
        self.assertTrue(all(tag["id"] in [item["id"] for item in post["tags"]] for post in payload["data"]["items"]))

    def test_unknown_taxonomy_is_404(self):
        for query in ("category_id=category-0000000000000000", "tag_id=tag-0000000000000000", "series_id=nope"):
            response, payload = get_json(self.client, f"/api/v1/posts?{query}")
            self.assertEqual(response.status_code, 404, query)
            self.assertEqual(payload["error"]["code"], "unknown_taxonomy")

    def test_invalid_parameters(self):
        cases = {
            "page=0": "page",
            "page=abc": "page",
            "page_size=0": "page_size",
            "page_size=51": "page_size",
            "category_id=": "category_id",
        }
        for query, field in cases.items():
            response, payload = get_json(self.client, f"/api/v1/posts?{query}")
            self.assertEqual(response.status_code, 400, query)
            self.assertEqual(payload["error"]["code"], "invalid_parameter")
            self.assertEqual(payload["error"]["field"], field)


class CalendarEndpointTests(TestCase):
    def setUp(self):
        content.invalidate()
        self.addCleanup(content.invalidate)

    def test_month_days_are_ascending_and_only_populated(self):
        _, payload = get_json(self.client, "/api/v1/calendar?month=2026-08")
        data = payload["data"]
        self.assertEqual(data["month"], "2026-08")
        self.assertEqual(data["timezone"], "Asia/Shanghai")
        dates = [item["date"] for item in data["days"]]
        self.assertEqual(dates, sorted(dates))
        self.assertTrue(all(item["count"] > 0 for item in data["days"]))
        self.assertTrue(all(day.startswith("2026-08-") for day in dates))
        self.assertEqual(sum(item["count"] for item in data["days"]), 14)

    def test_other_month_and_empty_month(self):
        _, payload = get_json(self.client, "/api/v1/calendar?month=2023-08")
        self.assertEqual([item["date"] for item in payload["data"]["days"]], ["2023-08-01"])
        _, empty = get_json(self.client, "/api/v1/calendar?month=2024-01")
        self.assertEqual(empty["data"]["days"], [])

    def test_invalid_month(self):
        for query in ("", "?month=", "?month=2026-8", "?month=2026-13", "?month=abc"):
            response, payload = get_json(self.client, f"/api/v1/calendar{query}")
            self.assertEqual(response.status_code, 400, query)
            self.assertEqual(payload["error"]["code"], "invalid_parameter")
            self.assertEqual(payload["error"]["field"], "month")


class ErrorContractTests(TestCase):
    def setUp(self):
        content.invalidate()
        self.addCleanup(content.invalidate)

    def test_method_not_allowed(self):
        response = self.client.post("/api/v1/home")
        self.assertEqual(response.status_code, 405)
        self.assertEqual(response["Allow"], "GET")
        self.assertEqual(json.loads(response.content)["error"]["code"], "method_not_allowed")

    def test_unknown_v1_path_returns_json(self):
        response = self.client.get("/api/v1/does-not-exist")
        self.assertEqual(response.status_code, 404)
        self.assertEqual(response["Content-Type"], "application/json; charset=utf-8")

    def test_missing_content_source_is_503(self):
        from django.test import override_settings

        with override_settings(SHIRONE_CONTENT_ROOT="/nonexistent/content"):
            response, payload = get_json(self.client, "/api/v1/home")
        self.assertEqual(response.status_code, 503)
        self.assertEqual(payload["error"]["code"], "content_unavailable")
