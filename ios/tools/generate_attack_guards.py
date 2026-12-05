#!/usr/bin/env python3
"""Reproduce optional ATK guards from the reviewed, unmodified thin Mach-O.

--check verifies source bytes only; it never compiles or executes product code.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def generate(binary, receipt):
    data = binary.read_bytes()
    native = receipt['native']
    if hashlib.sha256(data).hexdigest() != native['sha256']:
        raise ValueError('Unreviewed native binary')
    magic, cpu, _, _, commands, _, _, _ = struct.unpack_from('<8I', data)
    if magic != 0xfeedfacf or cpu != 0x100000c:
        raise ValueError('Expected thin arm64 Mach-O')
    segments, cursor = [], 32
    for _ in range(commands):
        command, size = struct.unpack_from('<II', data, cursor)
        if size < 8 or cursor + size > len(data):
            raise ValueError('Invalid load command')
        if command == 0x19:
            vm, _, offset, length = struct.unpack_from('<4Q', data, cursor + 24)
            segments.append((vm, offset, length))
        cursor += size

    def read(va, size):
        for vm, offset, length in segments:
            if vm <= va and va + size <= vm + length:
                chunk = data[offset + va - vm:offset + va - vm + size]
                if len(chunk) == size:
                    return chunk
        raise ValueError('Function outside mapped native file')

    lines = ['// PAD 23.6.1: full ATK consumers, generated from original IDA bytes.',
             'static const PHOrbTextGuard AttackGuards[] = {']
    for fn in native['functions']:
        va, size = int(fn['va'], 16), fn['bytes']
        chunk = read(va, size)
        if hashlib.sha256(chunk).hexdigest() != fn['sha256']:
            raise ValueError('Function bytes changed: ' + fn['va'])
        if not fn['guarded']:
            continue
        if size < 64:
            raise ValueError('Short guard function')
        starts = list(range(0, size - 63, 64))
        if starts[-1] + 64 != size:
            starts.append(size - 64)
        for start in starts:
            values = ','.join(f'0x{v:02x}' for v in chunk[start:start + 64])
            lines.append(f'    {{0x{va + start - 0x100000000:x}u, {{{values}}}}},')
    return '\n'.join(lines + ['};', ''])


def main():
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('binary', type=Path)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--check', action='store_true')
    mode.add_argument('--output', type=Path)
    args = parser.parse_args()
    receipt = json.loads((root / 'ios/research/attack-planning-20261204.json').read_text(encoding='utf-8'))
    extension = json.loads((root / 'ios/research/attack-shapes-20261205.json').read_text(encoding='utf-8'))
    if extension['native']['sha256'] != receipt['native']['sha256']:
        raise ValueError('Attack guard receipts refer to different binaries')
    receipt['native']['functions'].extend(extension['native']['functions'])
    text = generate(args.binary, receipt)
    if args.check:
        saved = (root / 'ios/src/PHOrbAttackGuards.h').read_text(encoding='utf-8')
        if saved != text:
            raise ValueError('Guard header differs from reviewed bytes')
        print('Reviewed native hashes and complete attack guard header match.')
    else:
        args.output.write_text(text, encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
