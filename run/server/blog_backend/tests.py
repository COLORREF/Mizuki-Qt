import json
import tempfile
from pathlib import Path
from urllib.parse import urljoin
from django.test import SimpleTestCase
from .views import WASM_ROOT


class StaticResourceTests(SimpleTestCase):
    def test_isolated_wasm_publish_root(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'index.html').write_text('isolated kit', encoding='utf-8')
            (root / 'app.wasm').write_bytes(b'\x00asm\x01\x00\x00\x00')
            (root / 'app.js').write_text('// runtime', encoding='utf-8')
            with self.settings(MIZUKI_WWW_ROOT=root):
                self.assertContains(self.client.get('/'), 'isolated kit')
                for path in ('/', '/app.wasm', '/app.js', '/missing.js'):
                    response = self.client.get(path)
                    self.assertEqual(response['Cross-Origin-Opener-Policy'], 'same-origin')
                    self.assertEqual(response['Cross-Origin-Embedder-Policy'], 'require-corp')
                    if path == '/app.wasm':
                        self.assertEqual(response['Content-Type'], 'application/wasm')
                    response.close()
                # Shared source files must not leak into an isolated publish root.
                self.assertEqual(self.client.get('/config/profile.json').status_code, 404)
                self.assertEqual(self.client.get('/../manage.py').status_code, 400)

    def test_banner_config_and_images(self):
        response = self.client.get("/config/banner.json")
        self.assertEqual(response.status_code, 200)
        config = json.loads(b"".join(response.streaming_content))
        for viewport in ("desktop", "mobile"):
            for theme in ("light", "dark"):
                paths = config[viewport][theme]
                self.assertTrue(paths)
                for path in paths:
                    self.assertTrue((WASM_ROOT / path).is_file())
                    self.assertTrue(urljoin("https://example.com/blog/", path)
                                    .startswith("https://example.com/blog/"))

    def test_font_config_and_files(self):
        response = self.client.get("/config/fonts.json")
        self.assertEqual(response.status_code, 200)
        fonts = json.loads(b"".join(response.streaming_content))
        self.assertTrue(fonts)
        for path in fonts:
            self.assertFalse(path.startswith("/"))
            self.assertTrue((WASM_ROOT / path).is_file())

    def test_home_sections_are_static_files_and_old_api_is_gone(self):
        for section in ("profile", "music", "announcement", "categories", "series", "tags", "stats", "home_text", "posts", "calendar"):
            response = self.client.get(f"/config/{section}.json")
            self.assertEqual(response.status_code, 200)
            data = json.loads(b"".join(response.streaming_content))
            self.assertIsInstance(data, (dict, list))
            self.assertEqual(self.client.get(f"/{section}.json").status_code, 404)
        for path in ("/api/home/banner", "/api/v1/home", "/api/v1/posts", "/api/v1/calendar"):
            self.assertEqual(self.client.get(path).status_code, 404)
