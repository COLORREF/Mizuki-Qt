from pathlib import Path
from django.test import SimpleTestCase
from .views import WASM_ROOT


class BannerTests(SimpleTestCase):
    def test_all_groups_have_two_existing_distinct_images(self):
        all_urls = set()
        for viewport in ("desktop", "mobile"):
            for theme in ("light", "dark"):
                response = self.client.get("/api/home/banner", {"viewport": viewport, "theme": theme})
                self.assertEqual(response.status_code, 200)
                self.assertEqual(response["Cache-Control"], "no-store")
                payload = response.json()
                self.assertEqual(set(payload), {"images"})
                self.assertEqual(len(payload["images"]), 2)
                for entry in payload["images"]:
                    self.assertEqual(set(entry), {"url"})
                    self.assertTrue((WASM_ROOT / entry["url"].lstrip("/")).is_file())
                    all_urls.add(entry["url"])
        self.assertEqual(len(all_urls), 8)

    def test_invalid_group(self):
        self.assertEqual(self.client.get("/api/home/banner?viewport=other").status_code, 400)
        self.assertEqual(self.client.get("/api/home/banner?theme=other").status_code, 400)
