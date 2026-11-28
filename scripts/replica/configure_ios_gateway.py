#!/usr/bin/env python3
"""Configure only this checkout's iOS gateway and signing defaults."""
import argparse
import datetime as dt
import ipaddress
import json
from pathlib import Path
import plistlib
import re
import shutil
from urllib.parse import unquote, urlsplit, urlunsplit


def replace_once(text, pattern, replacement, label):
    updated, count = re.subn(pattern, lambda _: replacement, text, flags=re.MULTILINE)
    if count != 1:
        raise ValueError(f'{label}: expected one match, got {count}; no files written')
    return updated


def configure(root, address, bundle_id, team):
    if any(c.isspace() for c in address) or '?' in address or '#' in address:
        raise ValueError('地址不能包含空白、查询参数或片段')
    parts = urlsplit(address)
    host = parts.hostname
    if parts.scheme not in ('http', 'https') or not host or parts.username is not None or parts.password is not None:
        raise ValueError('需要完整的 HTTP/HTTPS 根地址，且不能包含账号密码')
    if host.endswith('.invalid') or host == 'example.invalid':
        raise ValueError('请用自己的真实网关替换占位地址')
    port = parts.port
    if port is not None and not 1 <= port <= 65535:
        raise ValueError('端口应在 1–65535 之间')
    segments = unquote(parts.path).split('/')
    if any(p in ('.', '..', 'healthz', 'v1') for p in segments):
        raise ValueError('填写根地址，接口路径由 App 拼接')
    if parts.scheme == 'http':
        ipaddress.IPv4Address(host)
        if port is None:
            raise ValueError('HTTP 模式需要显式 IPv4 地址和端口')
    if not re.fullmatch(r'[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)+', bundle_id):
        raise ValueError('Bundle ID 使用点分隔的英文字母、数字或短横线')
    if not re.fullmatch(r'[A-Z0-9]{10}', team):
        raise ValueError('Apple Team ID 应为 10 位大写字母或数字')
    address = urlunsplit((parts.scheme, parts.netloc.lower(), parts.path.rstrip('/') + '/', '', ''))
    plist_path = root / 'platforms/ios/App/Info.plist'
    yaml_path = root / 'platforms/ios/project.yml'
    swift_path = root / 'platforms/ios/Sources/MotoNavigationCore/GatewayConfiguration.swift'
    plist = plistlib.loads(plist_path.read_bytes())
    yaml = yaml_path.read_text()
    swift = swift_path.read_text()
    plist['MOTOGPSGatewayBaseURL'] = address
    ats = plist.get('NSAppTransportSecurity', {})
    exceptions = ats.get('NSExceptionDomains', {})
    previous = re.search(r'public static let httpGatewayHost = "([^"]*)"', swift)
    if previous:
        exceptions.pop(previous.group(1), None)
    if parts.scheme == 'http':
        exceptions[host] = {'NSExceptionAllowsInsecureHTTPLoads': True}
        swift = replace_once(swift, r'    public static let httpGatewayHost = "[^"]*"',
                             f'    public static let httpGatewayHost = {json.dumps(host)}', 'HTTP host')
        swift = replace_once(swift, r'    public static let httpGatewayPort = \d+',
                             f'    public static let httpGatewayPort = {port}', 'HTTP port')
    if exceptions:
        ats['NSExceptionDomains'] = exceptions
    else:
        ats.pop('NSExceptionDomains', None)
    if ats:
        plist['NSAppTransportSecurity'] = ats
    else:
        plist.pop('NSAppTransportSecurity', None)
    yaml = replace_once(yaml, r'        MOTOGPSGatewayBaseURL:.*',
                        f'        MOTOGPSGatewayBaseURL: {json.dumps(address)}', 'default URL')
    # This project's generated ATS block contains only the gateway exception.
    # Preserve unexpected/global ATS settings by refusing to silently drop them.
    if any(k != 'NSExceptionDomains' for k in ats):
        raise ValueError('检测到额外 ATS 配置，请人工合并；文件未写入')
    yaml = re.sub(r'^        NSAppTransportSecurity:\n(?: {10}[^\n]*\n)*', '', yaml, flags=re.MULTILINE)
    if exceptions:
        block = '        NSAppTransportSecurity:\n          NSExceptionDomains:\n'
        for name, settings in exceptions.items():
            if settings != {'NSExceptionAllowsInsecureHTTPLoads': True}:
                raise ValueError('检测到额外域名例外，请人工合并；文件未写入')
            block += f'            {json.dumps(name)}:\n              NSExceptionAllowsInsecureHTTPLoads: true\n'
        yaml = yaml.replace(f'        MOTOGPSGatewayBaseURL: {json.dumps(address)}\n',
                            f'        MOTOGPSGatewayBaseURL: {json.dumps(address)}\n' + block)
    yaml, count = re.subn(r'^(        PRODUCT_BUNDLE_IDENTIFIER: )[^\n]+',
                         lambda m: m.group(1) + bundle_id +
                         ('.uitests' if m.group(0).rstrip().endswith('.uitests') else
                          '.unittests' if m.group(0).rstrip().endswith('.unittests') else ''),
                         yaml, flags=re.MULTILINE)
    if count != 3:
        raise ValueError('Bundle ID 配置数量变化，请检查工程；文件未写入')
    yaml = replace_once(yaml, r'        DEVELOPMENT_TEAM:.*',
                        f'        DEVELOPMENT_TEAM: "{team}"', 'Apple Team')
    changes = {plist_path: plistlib.dumps(plist, sort_keys=False),
               yaml_path: yaml.encode(), swift_path: swift.encode()}
    backup_root = root / '.replica-config-backups' / dt.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    for path in changes:
        destination = backup_root / path.relative_to(root)
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, destination)
    for path, data in changes.items():
        path.write_bytes(data)
    print(f'网关：{address}\nBundle ID：{bundle_id}\nTeam：{team}')
    print(f'原配置已备份：{backup_root.relative_to(root)}')
    print('下一步：cd platforms/ios && xcodegen generate，然后用 Xcode 安装。')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--url', required=True)
    parser.add_argument('--bundle-id', required=True)
    parser.add_argument('--team', required=True)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[2], help=argparse.SUPPRESS)
    args = parser.parse_args()
    try:
        configure(args.root.resolve(), args.url.strip(), args.bundle_id, args.team)
    except (ValueError, OSError, plistlib.InvalidFileException) as error:
        parser.exit(1, f'配置失败：{error}\n')


if __name__ == '__main__':
    main()
