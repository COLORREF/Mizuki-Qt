import json
from urllib.parse import urljoin
from django.test import SimpleTestCase
from .views import WASM_ROOT


class StaticResourceTests(SimpleTestCase):
    def test_banner_config_and_images(self):
        response = self.client.get("/banner.json")
        self.assertEqual(response.status_code, 200)
        config = json.loads(b"".join(response.streaming_content))
        for viewport in ("desktop", "mobile"):
            for theme in ("light", "dark"):
                paths = config[viewport][theme]
                self.assertTrue(paths)
                for path in paths:
                    self.assertTrue((WASM_ROOT / path).is_file())
                    self.assertTrue(urljoin("https://example.com/blog/banner.json", path)
                                    .startswith("https://example.com/blog/"))

    def test_font_config_and_files(self):
        response = self.client.get("/fonts.json")
        self.assertEqual(response.status_code, 200)
        fonts = json.loads(b"".join(response.streaming_content))
        self.assertTrue(fonts)
        for path in fonts:
            self.assertFalse(path.startswith("/"))
            self.assertTrue((WASM_ROOT / path).is_file())

    def test_home_sections_are_static_files_and_old_api_is_gone(self):
        for section in ("profile", "music", "announcement", "categories", "series", "tags", "stats", "home_text", "posts", "calendar"):
            response = self.client.get(f"/{section}.json")
            self.assertEqual(response.status_code, 200)
            data = json.loads(b"".join(response.streaming_content))
            self.assertIsInstance(data, (dict, list))
        for path in ("/api/home/banner", "/api/v1/home", "/api/v1/posts", "/api/v1/calendar"):
            self.assertEqual(self.client.get(path).status_code, 404)
