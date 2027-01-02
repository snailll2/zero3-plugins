#!/usr/bin/env python3
"""Regenerate catalog.json for this Zero3 plugin store repository.

Scans packages/**/*.z3pkg recursively (signed plugin packages, Z3PKG003), reads
the plugin id/version from the package header, the file size and sha256, and
the platform compatibility declaration from the Z3PLT001 trailer when present.

One package per plugin id yields the flat entry shape (file/size/sha256/
platforms). Several packages for one id (one per device platform, staged under
packages/<platform>/) yield a per-platform "files" map:
  "files": {"nx5": {"file": "...", "size": ..., "sha256": "...", "version": "..."}, ...}
Same platform covered twice keeps the highest version and reports the drop.
Display names are preserved from an existing catalog.json (or taken from an
optional --names JSON mapping id -> name). Descriptions come from
descriptions.json (or --descriptions) and icons from icons/<id>.svg; both are
emitted only for the plugin ids they cover.
"""
import argparse
import datetime
import hashlib
import json
import pathlib
import re
import struct
import sys

HEADER = struct.Struct('<8sBBHI32s32s')  # 80-byte prefix
HEADER_LEN = 112  # prefix + sha256
PLATFORM_MARKER = b'Z3PLT001'


def version_key(version):
    """Natural sort key: digit runs compare numerically, the rest as strings."""
    return tuple(int(part) if part.isdigit() else part
                 for part in re.split(r'(\d+)', str(version)))


def parse_package(path, packages_dir):
    raw = path.read_bytes()
    if len(raw) < HEADER_LEN:
        raise ValueError(f'{path.name}: too short for a Z3PKG header')
    magic, _version, proto, siglen, datalen, version_b, id_b = HEADER.unpack_from(raw, 0)
    if magic != b'Z3PKG003':
        raise ValueError(f'{path.name}: expected signed Z3PKG003 package, got {magic!r}')
    if HEADER_LEN + datalen + siglen > len(raw):
        raise ValueError(f'{path.name}: truncated payload/signature')
    pid = id_b.split(b'\0')[0].decode('ascii')
    version = version_b.split(b'\0')[0].decode('ascii')
    if not pid or not version:
        raise ValueError(f'{path.name}: empty plugin id or version')
    data = raw[HEADER_LEN:HEADER_LEN + datalen]
    platforms = None
    # Binary assets may themselves contain marker strings.
    end = len(data)
    if proto in (10, 11):
        if not data.startswith(b'Z3BND001') or HEADER_LEN+datalen+siglen != len(raw):
            raise ValueError(f'{path.name}: invalid bundle')
        if data.endswith(b'Z3I18N01'):
            end -= 12 + struct.unpack_from('<I', data, end - 12)[0]
        idx = end - 8 if end >= 12 and data[end-8:end] == PLATFORM_MARKER else -1
    else:
        idx = data.find(PLATFORM_MARKER)
    if idx >= 4:
        length = struct.unpack_from('<I', data, idx - 4)[0]
        start = idx - 4 - length
        if start >= 0:
            try:
                declaration = json.loads(data[start:idx - 4].decode('utf-8'))
            except (UnicodeDecodeError, json.JSONDecodeError):
                declaration = None
            if isinstance(declaration, dict) and isinstance(declaration.get('platforms'), list):
                platforms = sorted(str(p) for p in declaration['platforms'])
    rel = path.relative_to(packages_dir.parent).as_posix()
    return {
        'id': pid,
        'version': version,
        'protocol': proto,
        'sha256': hashlib.sha256(raw).hexdigest(),
        'size': len(raw),
        'file': rel,
        'platforms': platforms,
    }


def main():
    root = pathlib.Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--packages', type=pathlib.Path, default=root / 'packages')
    parser.add_argument('--output', type=pathlib.Path, default=root / 'catalog.json')
    parser.add_argument('--repo', default=None, help='catalog repo label (default: keep existing or "Zero3 Plugins")')
    parser.add_argument('--names', type=pathlib.Path, help='JSON object mapping plugin id to display name')
    parser.add_argument('--descriptions', type=pathlib.Path,
                        help='JSON object mapping plugin id to description (default: descriptions.json next to catalog.json)')
    parser.add_argument('--icons-dir', type=pathlib.Path,
                        help='directory of per-plugin <id>.svg files (default: icons/ next to catalog.json)')
    parser.add_argument('--generated', default=None, help='override timestamp (default: now UTC)')
    parser.add_argument('--no-prune', action='store_true',
                        help='keep superseded version files instead of deleting them')
    args = parser.parse_args()

    existing = {}
    if args.output.is_file():
        try:
            old = json.loads(args.output.read_text(encoding='utf-8'))
            if isinstance(old, dict):
                existing = old
        except (OSError, json.JSONDecodeError):
            existing = {}
    old_names = {p['id']: p.get('name') for p in existing.get('packages', [])
                 if isinstance(p, dict) and isinstance(p.get('id'), str)} if isinstance(existing, dict) else {}
    names = {}
    if args.names and args.names.is_file():
        loaded = json.loads(args.names.read_text(encoding='utf-8'))
        if not isinstance(loaded, dict):
            raise SystemExit('--names must be a JSON object mapping id to name')
        names = {str(k): str(v) for k, v in loaded.items()}
    old_descriptions = {p['id']: p.get('description') for p in existing.get('packages', [])
                        if isinstance(p, dict) and isinstance(p.get('id'), str)} if isinstance(existing, dict) else {}
    descriptions = {}
    default_desc = root / 'descriptions.json'
    desc_path = args.descriptions if args.descriptions else (default_desc if default_desc.is_file() else None)
    if desc_path and desc_path.is_file():
        loaded = json.loads(desc_path.read_text(encoding='utf-8'))
        if not isinstance(loaded, dict):
            raise SystemExit('--descriptions must be a JSON object mapping id to description')
        descriptions = {str(k): str(v).strip() for k, v in loaded.items() if str(v).strip()}
    icons_dir = args.icons_dir if args.icons_dir is not None else root / 'icons'

    if not args.packages.is_dir():
        raise SystemExit(f'missing packages directory: {args.packages}')
    scanned = {}
    kept_files = set()
    for path in sorted(args.packages.rglob('*.z3pkg')):
        item = parse_package(path, args.packages)
        # 平台子目录就是平台真值：包内 Z3PLT001 可能声明过宽（构建时写的是
        # plugin.json 的全集，单平台二进制会被过宽声明错误归组），只对放在
        # 根目录的旧式包采信包内声明。
        rel = pathlib.PurePosixPath(item['file'])
        parent = rel.parent.name
        if parent and parent != 'packages':
            item['platforms'] = [parent]
        scanned.setdefault((item['protocol'] in (10, 11), item['id']), []).append(item)

    packages = {}
    bundles = {}
    for (bundle, pid), items in sorted(scanned.items()):
        # 同一平台被多份包覆盖：保留版本最高的一份并报告丢弃。
        chosen = {}
        for item in sorted(items, key=lambda x: version_key(x['version'])):
            for platform in (item['platforms'] or ['*']):
                previous = chosen.get(platform)
                if previous is not None and version_key(previous['version']) > version_key(item['version']):
                    print(f"  drop {item['file']} (older than {previous['file']} for platform {platform})")
                    continue
                if previous is not None and previous['file'] != item['file']:
                    print(f"  drop {previous['file']} (older than {item['file']} for platform {platform})")
                chosen[platform] = item
        kept = {id(item): item for item in chosen.values()}
        kept_files.update(item['file'] for item in chosen.values())
        primary = max(kept.values(), key=lambda x: version_key(x['version']))
        entry = {
            'id': pid,
            'name': names.get(pid) or old_names.get(pid) or pid,
            'version': primary['version'],
            'file': primary['file'],
            'size': primary['size'],
            'sha256': primary['sha256'],
        }
        description = descriptions.get(pid) or old_descriptions.get(pid)
        if description:
            entry['description'] = description
        icon = icons_dir / f'{pid}.svg'
        if icon.is_file():
            entry['icon'] = f'icons/{pid}.svg'
        union = sorted({p for item in kept.values() for p in (item['platforms'] or [])})
        if union:
            entry['platforms'] = union
        if len(kept) > 1:
            entry['files'] = {
                platform: {'file': item['file'], 'size': item['size'],
                           'sha256': item['sha256'], 'version': item['version']}
                for platform, item in sorted(chosen.items()) if platform != '*'
            }
        (bundles if bundle else packages)[pid] = entry

    repo = args.repo or (existing.get('repo') if isinstance(existing, dict) else None) or 'Zero3 Plugins'
    generated = args.generated or datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
    catalog = {
        'repo': repo,
        'generated': generated,
        'packages': [packages[k] for k in sorted(packages)],
    }
    if bundles:
        catalog["bundle_packages"] = list(bundles.values())
    args.output.write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'wrote {args.output}: {len(catalog["packages"])} packages')

    # 更新包发布后旧版本文件不再有任何引用（catalog 只指向最高版本）：
    # 删除被取代的版本文件，避免仓库随每次发布无限膨胀。--no-prune 关闭。
    if not args.no_prune:
        stale = [path for path in sorted(args.packages.rglob('*.z3pkg'))
                 if path.relative_to(args.packages.parent).as_posix() not in kept_files]
        if stale:
            total = sum(path.stat().st_size for path in stale)
            for path in stale:
                path.unlink()
                print(f'  pruned {path.relative_to(args.packages.parent).as_posix()} (superseded)')
            print(f'  pruned {len(stale)} superseded package files, {total / 1048576:.1f} MiB freed')


if __name__ == '__main__':
    main()