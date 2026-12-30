#!/usr/bin/env python3
"""Compatibility entry point; use the shared packager in the matching Zero3 SDK."""
import argparse
import pathlib
import subprocess
import sys

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf', type=pathlib.Path, required=True)
p.add_argument('--key', type=pathlib.Path, required=True)
p.add_argument('--packer', type=pathlib.Path, required=True)
p.add_argument('--output', type=pathlib.Path, required=True)
a = p.parse_args()
root = pathlib.Path(__file__).resolve().parents[1]
helper = a.packer.resolve().with_name('package-native-ui.py')
if not helper.is_file():
    # The repository also provides tools/build-plugin-package.py as a forwarding entry.
    helper = a.packer.resolve().parent.parent / 'sdk/tools/package-native-ui.py'
if not helper.is_file():
    p.error('matching SDK package-native-ui.py required; update the host-side SDK tools')
subprocess.run([sys.executable, str(helper), '--plugin-dir', str(root),
                '--elf', str(a.elf), '--key', str(a.key), '--packer', str(a.packer),
                '--output', str(a.output)], check=True)
