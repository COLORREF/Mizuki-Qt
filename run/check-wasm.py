"""Check running Django WASM sites; browser interaction is checked separately."""
import argparse
import json
from urllib.request import Request, urlopen


def check(base):
    base = base.rstrip('/') + '/'
    paths = ['index.html', 'Mizuki-Qt.js', 'Mizuki-Qt.wasm', 'qtloader.js',
             'banner.json', 'fonts.json', 'home_text.json', 'profile.json',
             'music.json', 'announcement.json', 'posts.json', 'categories.json',
             'series.json', 'tags.json', 'stats.json', 'calendar.json']
    paths = ['config/' + path if path.endswith('.json') else path for path in paths]
    for path in paths:
        with urlopen(Request(base + path, method='HEAD'), timeout=30) as response:
            assert response.status == 200, path
            assert response.headers['Cross-Origin-Opener-Policy'] == 'same-origin', path
            assert response.headers['Cross-Origin-Embedder-Policy'] == 'require-corp', path
            assert int(response.headers['Content-Length']) > 0, path
            if path.endswith('.wasm'):
                assert response.headers.get_content_type() == 'application/wasm'
            if path.endswith('.js'):
                assert response.headers.get_content_type() in ('text/javascript', 'application/javascript')
    with urlopen(base + 'Mizuki-Qt.wasm', timeout=30) as response:
        binary = response.read()
        assert binary[:8] == b'\x00asm\x01\x00\x00\x00'
    with urlopen(base + 'config/posts.json', timeout=30) as response:
        posts = json.load(response)
        assert len(posts) > 8, 'Need multiple pages to exercise pagination'
    print(f'PASS {base}: {len(paths)} resources, isolation headers, WASM magic; '
          f'{len(binary):,} WASM bytes, {len(posts)} posts')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('urls', nargs='*', default=['http://127.0.0.1:8001', 'http://127.0.0.1:8002'])
    for url in parser.parse_args().urls:
        check(url)
