#!/usr/bin/env python3
"""Regenerate catalog.json for this Zero3 plugin store repository.

Scans packages/*.z3pkg (signed NX5 ARM plugin packages, Z3PKG003), reads the
plugin id/version from the package header, the file size and sha256, and the
platform compatibility declaration from the Z3PLT001 trailer when present.
Display names are preserved from an existing catalog.json (or taken from an
optional --names JSON mapping id -> name).
"""
import argparse
import datetime
import hashlib
import json
import pathlib
import struct
import sys

HEADER = struct.Struct('<8sBBHI32s32s')  # 80-byte prefix
HEADER_LEN = 112  # prefix + sha256
PLATFORM_MARKER = b'Z3PLT001'


def parse_package(path):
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
    return {
        'id': pid,
        'version': version,
        'protocol': proto,
        'sha256': hashlib.sha256(raw).hexdigest(),
        'size': len(raw),
        'file': f'packages/{path.name}',
        'platforms': platforms,
    }


def main():
    root = pathlib.Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--packages', type=pathlib.Path, default=root / 'packages')
    parser.add_argument('--output', type=pathlib.Path, default=root / 'catalog.json')
    parser.add_argument('--repo', default=None, help='catalog repo label (default: keep existing or "Zero3 Plugins")')
    parser.add_argument('--names', type=pathlib.Path, help='JSON object mapping plugin id to display name')
    parser.add_argument('--generated', default=None, help='override timestamp (default: now UTC)')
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

    if not args.packages.is_dir():
        raise SystemExit(f'missing packages directory: {args.packages}')
    packages = {}
    for path in sorted(args.packages.glob('*.z3pkg')):
        item = parse_package(path)
        pid = item['id']
        if pid in packages:
            raise SystemExit(f'duplicate plugin id {pid}: {packages[pid]["file"]} and {item["file"]}')
        entry = {
            'id': pid,
            'name': names.get(pid) or old_names.get(pid) or pid,
            'version': item['version'],
            'file': item['file'],
            'size': item['size'],
            'sha256': item['sha256'],
        }
        if item['platforms'] is not None:
            entry['platforms'] = item['platforms']
        packages[pid] = entry

    repo = args.repo or (existing.get('repo') if isinstance(existing, dict) else None) or 'Zero3 Plugins'
    generated = args.generated or datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
    catalog = {
        'repo': repo,
        'generated': generated,
        'packages': [packages[k] for k in sorted(packages)],
    }
    args.output.write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'wrote {args.output}: {len(catalog["packages"])} packages')


if __name__ == '__main__':
    main()