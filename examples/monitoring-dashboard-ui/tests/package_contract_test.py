#!/usr/bin/env python3
"""Validate the signed native UI package envelope, trailers and signed UI schemas."""
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
import tempfile

if len(sys.argv) != 4:
    raise SystemExit('usage: package_contract_test.py PACKAGE PUBLIC_KEY ELF')
package = pathlib.Path(sys.argv[1])
public_key = pathlib.Path(sys.argv[2])
elf = pathlib.Path(sys.argv[3])
root = pathlib.Path(__file__).resolve().parents[1]
declared = json.loads((root / 'plugin.json').read_text(encoding='utf-8'))
raw = package.read_bytes()
if len(raw) < 112:
    raise SystemExit('package too short')
prefix = raw[:80]
magic = prefix[:8]
version = prefix[8]
protocol = prefix[9]
sig_len = int.from_bytes(prefix[10:12], 'little')
payload_len = int.from_bytes(prefix[12:16], 'little')
plugin_version = prefix[16:48].split(b'\0', 1)[0].decode()
plugin_id = prefix[48:80].split(b'\0', 1)[0].decode()
if magic != b'Z3PKG003' or version != 3 or protocol != 7:
    raise SystemExit('not a signed native-ui package')
if plugin_id != declared['id'] or plugin_version != declared['version']:
    raise SystemExit(f'wrong package identity: {plugin_id} {plugin_version}')
if len(raw) != 80 + 32 + payload_len + sig_len:
    raise SystemExit('package length mismatch')
digest = raw[80:112]
payload = raw[112:112 + payload_len]
signature = raw[112 + payload_len:]
if hashlib.sha256(prefix + payload).digest() != digest:
    raise SystemExit('package digest mismatch')
with tempfile.TemporaryDirectory(prefix='monitoring-ui-pkg-') as tmp:
    message = pathlib.Path(tmp) / 'message.bin'
    sig = pathlib.Path(tmp) / 'signature.bin'
    message.write_bytes(prefix + payload)
    sig.write_bytes(signature)
    subprocess.run(['openssl', 'dgst', '-sha256', '-verify', str(public_key),
                    '-signature', str(sig), str(message)], check=True,
                   stdout=subprocess.DEVNULL)

known = (b'Z3UIPRV1', b'Z3UISET1', b'Z3UIINS1', b'Z3WEB001',
         b'Z3I18N01', b'Z3PLT001', b'Z3UIDEP1', b'Z3UIFAC1')
trailers = {}
remaining = payload
while len(remaining) >= 12 and remaining[-8:] in known:
    marker = remaining[-8:].decode()
    if marker in trailers:
        raise SystemExit(f'duplicate trailer {marker}')
    size = int.from_bytes(remaining[-12:-8], 'little')
    start = len(remaining) - 12 - size
    if start < 64:
        raise SystemExit(f'invalid trailer bounds: {marker}')
    trailers[marker] = remaining[start:start + size]
    remaining = remaining[:start]
for marker in ('Z3UIPRV1', 'Z3UISET1', 'Z3UIINS1', 'Z3WEB001', 'Z3I18N01', 'Z3PLT001'):
    if marker not in trailers:
        raise SystemExit(f'missing trailer {marker}')
if remaining[:4] != b'\x7fELF':
    raise SystemExit('native module ELF missing')

preview = json.loads(trailers['Z3UIPRV1'])
if (preview.get('resource_type') != 'sensor'
        or preview.get('extra_types') != ['sensor', 'sensor']
        or preview.get('min_resources') != 1):
    raise SystemExit('preview must bind one required and two optional sensors')
settings = json.loads(trailers['Z3UISET1'])
instance = json.loads(trailers['Z3UIINS1'])
if settings[1] != 2 or instance[1] != 2:
    raise SystemExit('expected breaking schema version 2')
instance_keys = {x[0] for x in instance[3]}
expected_instance = {'title', 'refresh_ms', 'history_points', 'field', 'chart', 'color',
                    'overlay_1', 'overlay_2', 'overlay_1_color', 'overlay_2_color',
                    'dual_axis', 'overlay_slots', 'time_window', 'left_min', 'left_max',
                    'right_min', 'right_max', 'threshold_warning', 'threshold_critical'}
if instance_keys != expected_instance or len(instance[3]) != 19:
    raise SystemExit('instance schema fields drifted')
if {x[0] for x in settings[3]} != {'enabled', 'title', 'refresh_ms', 'history_points'}:
    raise SystemExit('global settings schema fields drifted')
if next(x for x in instance[3] if x[0] == 'field')[5] != 63:
    raise SystemExit('field length limit drifted')

platforms = json.loads(trailers['Z3PLT001'])
if platforms.get('platforms') != sorted(declared.get('platforms', [])):
    raise SystemExit('platform trailer does not match plugin.json')
web = json.loads(trailers['Z3WEB001'])
if web.get('manifest', {}).get('preview') != 'preview.js':
    raise SystemExit('web preview component missing')

i18n = trailers['Z3I18N01']
if len(i18n) < 4:
    raise SystemExit('i18n trailer too short')
header_size = int.from_bytes(i18n[:4], 'little')
if 4 + header_size > len(i18n):
    raise SystemExit('i18n header size invalid')
i18n_header = json.loads(i18n[4:4 + header_size])
declared_i18n = declared['i18n']
if (i18n_header.get('default_locale') != declared_i18n['default_locale']
        or i18n_header.get('catalog_version') != declared_i18n['catalog_version']
        or {x['locale'] for x in i18n_header['catalogs']} != set(declared_i18n['catalogs'])):
    raise SystemExit('i18n trailer metadata does not match plugin.json')
for row in i18n_header['catalogs']:
    blob = i18n[row['offset']:row['offset'] + row['size']]
    if (row['path'] != declared_i18n['catalogs'][row['locale']]
            or len(blob) != row['size']
            or hashlib.sha256(blob).hexdigest() != row['sha256']):
        raise SystemExit(f'i18n catalog mismatch: {row["locale"]}')

if not elf.is_file() or remaining != elf.read_bytes():
    raise SystemExit('signed ELF differs from built ELF')
print('PASS signed native UI package, publisher signature, trailers, preview, i18n and schemas')
