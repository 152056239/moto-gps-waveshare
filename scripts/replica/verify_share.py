#!/usr/bin/env python3
"""Validate exported ZIP paths, hashes, critical files and public defaults."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import plistlib
import posixpath
import re
from urllib.parse import unquote
import zipfile

PRIVATE_PATHS = {'docs/share/08_分享说明.md', 'docs/ESP32_BOARD_SPEAKER_VOICE_NAV.md',
                 'scripts/replica/package_share.py'}
INTERNAL_GUIDE_TEXT = ('08_分享说明.md', '分享说明与文件清单', '可直接使用的项目介绍',
                       '发布时保留的说明', '重新打包', '反馈模板', '交付检查')


def verify(path):
    with zipfile.ZipFile(path) as archive:
        assert archive.testzip() is None, 'ZIP CRC check failed'
        names = archive.namelist()
        assert len(names) == len(set(names)), 'duplicate archive paths'
        assert len({PurePosixPath(n).parts[0] for n in names}) == 1, 'expected one root folder'
        files = {}
        for name in names:
            parts = PurePosixPath(name).parts
            assert not name.startswith('/') and '..' not in parts, f'unsafe path: {name}'
            relative = '/'.join(parts[1:])
            assert relative not in PRIVATE_PATHS and not relative.startswith(('docs/LOCAL_', 'deploy/fnos/')), name
            assert not any(p in {'.git', '.build', 'node_modules', 'managed_components',
                                 'xcuserdata', 'backups', '.replica-config-backups', 'MotoGPS.xcodeproj'}
                           for p in parts), f'private/cache directory: {name}'
            assert not PurePosixPath(name).name.startswith('.env') or name.endswith('/.env.example'), name
            assert PurePosixPath(name).suffix.lower() not in {'.bin', '.elf', '.pem', '.key', '.p12', '.p8',
                                                              '.mobileprovision', '.ipa'}, name
            files[relative] = archive.read(name)
        manifest = json.loads(files['MANIFEST.json'])
        listed = {item['path']: item for item in manifest['files']}
        assert set(listed) == set(files) - {'MANIFEST.json'}, 'manifest coverage differs from archive'
        for name, item in listed.items():
            data = files[name]
            assert item['bytes'] == len(data), f'wrong size: {name}'
            assert item['sha256'] == hashlib.sha256(data).hexdigest(), f'wrong hash: {name}'
        for required in ('LICENSE.md', 'NOTICE', 'THIRD_PARTY_NOTICES.md', 'docs/share/README.md',
                         'docs/share/阅读版.html', 'docs/share/assets/architecture.svg'):
            assert required in files, f'missing: {required}'
        for name, data in files.items():
            if name.startswith('docs/share/') and name.endswith(('.md', '.html', '.svg')):
                assert not any(term in data.decode() for term in INTERNAL_GUIDE_TEXT), f'internal text: {name}'
            if name.startswith('docs/share/') and name.endswith('.md'):
                for target in re.findall(r'\]\(([^)]+)\)', data.decode()):
                    if target.startswith(('https://', 'http://', '#')):
                        continue
                    relative = unquote(target.split('#')[0])
                    resolved = posixpath.normpath(posixpath.join(posixpath.dirname(name), relative))
                    assert resolved in files, f'broken guide link: {name} -> {target}'
        for target in re.findall(r'\]\((docs/share/[^)]+)\)', files['README.md'].decode()):
            assert target in files, f'broken entrance link: {target}'
        if 'platforms/ios/project.yml' in files:
            yaml = files['platforms/ios/project.yml'].decode()
            assert 'DEVELOPMENT_TEAM: ""' in yaml, 'Apple Team not cleared'
            assert 'com.example.motogps' in yaml, 'personal bundle ID not cleared'
            plist = plistlib.loads(files['platforms/ios/App/Info.plist'])
            assert plist['MOTOGPSGatewayBaseURL'] == 'https://example.invalid/moto-gps/api/'
            assert 'NSAppTransportSecurity' not in plist, 'public default should not contain a live HTTP exception'
            assert 'path: ../../third_party/lvgl' in files['platforms/esp32/dependencies.lock'].decode()
            for required in ('third_party/lvgl/CMakeLists.txt', 'third_party/lvgl/LICENCE.txt',
                             'platforms/esp32/main/audio/voice_ready.pcm',
                             'shared/nav_ui/assets/moto_font_nav_16.c',
                             'deploy/replica/.env.example', 'scripts/replica/configure_ios_gateway.py'):
                assert required in files, f'missing source/resource: {required}'
        print(f'{path.name}: PASS, {len(files)} files; hashes, guide links, exclusions and defaults verified')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archives', nargs='+', type=Path)
    args = parser.parse_args()
    for path in args.archives:
        verify(path)


if __name__ == '__main__':
    main()
