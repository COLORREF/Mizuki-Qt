"""配置清单生成测试：python -m unittest test_generate_config_catalog。"""
import json
import tempfile
import unittest
from pathlib import Path

from generate_config_catalog import generate, replace_enum


class CatalogTests(unittest.TestCase):
    def test_content_updates_and_empty_arrays_keep_catalog_unchanged(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "home_text.json").write_text('{"title":"First"}', encoding="utf-8")
            posts = root / "posts.json"
            posts.write_text('[{"title":"Post"}]', encoding="utf-8")
            before = generate(root)
            posts.write_text("[]", encoding="utf-8")
            (root / "home_text.json").write_text('{"title":"Updated"}', encoding="utf-8")
            self.assertEqual(generate(root), before)
            self.assertIn("home_text,", before)
            self.assertNotIn("Configs", before)

    def test_generated_header_matches_published_configs(self):
        server = Path(__file__).resolve().parent
        header = server.parents[1] / "src/Core/Defs.h"
        source = header.read_text(encoding="utf-8")
        self.assertEqual(replace_enum(source, generate(server / "www/config")), source)

    def test_replaces_only_enum_body_and_ignores_comments_and_literals(self):
        prefix = '''// enum class ConfigId { fake };
const char *text = "enum class ConfigId { fake };";
const char *raw = R"cpp(enum class ConfigId { fake };)cpp";
enum class Theme { Light, Dark };
namespace ResourcePath::Server {
Q_NAMESPACE
enum /* comment */ class ConfigId : unsigned int
{'''
        suffix = '''};
Q_ENUM_NS(ConfigId)
}
enum class Other { A, B };
'''
        source = prefix + '\n    old = (int[]{1, 2})[0], // }\n' + suffix
        result = replace_enum(source, '    home_text,\n    profile,')
        self.assertEqual(result, prefix + '\n    home_text,\n    profile,\n' + suffix)
        self.assertEqual(replace_enum(result, '    home_text,\n    profile,'), result)

    def test_missing_ambiguous_or_incomplete_enum_is_rejected(self):
        for source in ['enum class Other {};',
                       'enum class ConfigId {}; enum class ConfigId {};',
                       'enum class ConfigId {', 'enum class ConfigId {}']:
            with self.subTest(source=source), self.assertRaises(ValueError):
                replace_enum(source, '    profile,')

    def test_invalid_config_is_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            path = root / "profile.json"
            path.write_text(json.dumps("not an object"), encoding="utf-8")
            with self.assertRaises(ValueError):
                generate(root)
            path.unlink()
            (root / "bad-name.json").write_text("{}", encoding="utf-8")
            with self.assertRaises(ValueError):
                generate(root)


if __name__ == "__main__":
    unittest.main()
