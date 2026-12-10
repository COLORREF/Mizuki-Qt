"""静态导出行为测试：python -m unittest test_build_static。"""
import json
import tempfile
import unittest
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

from build_static import generate


class ExportTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.source = Path(self.temp.name) / "content"
        self.output = Path(self.temp.name) / "www"
        for directory in ("config", "posts", "series", "moments"):
            (self.source / directory).mkdir(parents=True)
        configs = {
            "home_text": {"title": "Blog", "timezone": "Asia/Shanghai", "subtitles": []},
            "profile": {"name": "Me", "bio": "Hello", "avatar_url": "Images/avatar.webp"},
            "announcement": {"enabled": False}, "music": {"enabled": False, "tracks": []},
        }
        for name, data in configs.items():
            (self.source / f"config/{name}.json").write_text(json.dumps(data), encoding="utf-8")
        self.now = datetime(2026, 12, 9, tzinfo=ZoneInfo("Asia/Shanghai"))

    def post(self, name, fields="", body="Hello 世界"):
        (self.source / f"posts/{name}.md").write_text(
            f"---\ntitle: {name}\npublished: 2026-08-01\n{fields}---\n{body}", encoding="utf-8")

    def export(self):
        return generate(self.source, self.output, self.now)

    def test_private_and_future_content_never_exported(self):
        self.post("visible")
        self.post("draft", "draft: true\n", "PRIVATE DRAFT")
        self.post("hidden", "hidden: true\n")
        self.post("future", "publishedAt: 2027-01-01T00:00:00+08:00\n")
        self.post("locked", "encrypted: true\nhideHomeContent: true\npassword: TOPSECRET\n", "PRIVATE BODY")
        files = self.export()
        self.assertEqual({p["id"] for p in files["posts"]}, {"visible", "locked"})
        locked = next(p for p in files["posts"] if p["id"] == "locked")
        self.assertIsNone(locked["word_count"])
        self.assertIsNone(locked["cover_url"])
        public = "".join(p.read_text(encoding="utf-8") for p in (self.output / "config").glob("*.json"))
        for secret in ("TOPSECRET", "PRIVATE BODY", "PRIVATE DRAFT", "password"):
            self.assertNotIn(secret, public)
        self.assertFalse(list(self.output.rglob("*.md")))

    def test_counts_sort_and_series_category(self):
        (self.source / "series/tutorial.md").write_text("---\ntitle: Tutorial\ndefaultCategory: Guides\n---\n", encoding="utf-8")
        self.post("normal", "series: tutorial\ntags: [Qt, Qt, Blog]\n")
        self.post("pinned", "pinned: true\ncategory: Examples\ntags: [Qt]\n")
        files = self.export()
        self.assertEqual(files["posts"][0]["id"], "pinned")
        self.assertEqual(files["stats"]["posts"], 2)
        self.assertEqual(files["stats"]["running_days"], 130)
        self.assertEqual(files["stats"]["last_activity"], "2026-08-01")
        self.assertEqual(files["home_text"]["today"], "2026-12-09")
        self.assertEqual(files["calendar"], [{"date": "2026-08-01", "count": 2}])
        self.assertEqual(files["stats"]["words"], sum(p["word_count"] for p in files["posts"]))
        self.assertEqual(sum(c["count"] for c in files["categories"]), 2)
        self.assertEqual(next(t["count"] for t in files["tags"] if t["name"] == "Qt"), 2)
        self.assertEqual(files["series"], [{"id": "tutorial", "name": "Tutorial", "count": 1}])

    def test_calendar_uses_site_timezone_and_is_independent_of_list_order(self):
        self.post("late", "publishedAt: 2026-08-01T18:30:00Z\n")
        self.post("same-day", "publishedAt: 2026-08-02T08:00:00+08:00\npinned: true\n")
        files = self.export()
        self.assertEqual(files["calendar"], [{"date": "2026-08-02", "count": 2}])
        self.assertEqual(files["stats"]["running_days"], 129)
        self.assertEqual(files["stats"]["last_activity"], "2026-08-02")

    def test_relative_images_and_content_versions(self):
        image = self.output / "Images/Posts/article/cover.webp"
        image.parent.mkdir(parents=True)
        image.write_bytes(b"first")
        (self.source / "posts/article").mkdir()
        (self.source / "posts/article/index.md").write_text(
            "---\ntitle: Article\npublished: 2026-08-01\nimage: ./cover.webp\n---\nText", encoding="utf-8")
        first = self.export()["posts"][0]["cover_url"]
        self.assertTrue(first.startswith("Images/Posts/article/cover.webp?v="))
        image.write_bytes(b"second")
        self.assertNotEqual(first, self.export()["posts"][0]["cover_url"])

    def test_empty_blog_and_independent_files(self):
        files = self.export()
        self.assertEqual(files["stats"]["posts"], 0)
        self.assertEqual(files["posts"], [])
        self.assertEqual(files["calendar"], [])
        self.assertEqual(files["stats"]["running_days"], 0)
        self.assertIsNone(files["stats"]["started_on"])
        self.assertEqual(len(list((self.output / "config").glob("*.json"))), 10)
        self.assertFalse(list(self.output.glob("*.json")))
        for name, expected in files.items():
            actual = json.loads((self.output / "config" / f"{name}.json").read_text(encoding="utf-8"))
            self.assertEqual(actual, expected)
            self.assertNotIn("schema_version", actual)

    def test_rejects_image_path_outside_public_directory(self):
        self.post("unsafe", "image: ../../../../secret.webp\n")
        with self.assertRaises(ValueError):
            self.export()


if __name__ == "__main__":
    unittest.main()
