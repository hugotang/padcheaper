#!/usr/bin/env python3
"""Emit separately validated, optional 4P Auto Match symbols and code guards."""
import hashlib
import json
from pathlib import Path

from target_config import load_current, load_pad_manifest, manifest_path, pad_text_limit

EXPECTED_GUARD_COUNT = 69
REQUIRED_SYMBOLS = {
    'PHFourSharedRVA', 'PHFourSeatRVA',
    'PHFourDraftCallbackRVA', 'PHFourDraftPhaseRVA', 'PHFourDraftStepRVA',
    'PHFourDraftFadeRVA', 'PHFourOfferPositionRVA', 'PHFourOfferTargetRVA',
    'PHFourStartTargetRVA', 'PHFourStartCurrentRVA',
    'PHFourDisplayModeRVA', 'PHFourResourcesRVA',
    'PHFourDispatchTableRVA',
    'PHFourLobbyHandlerRVA', 'PHFourLobbyVtableRVA', 'PHFourLobbyCallbackRVA',
    'PHFourRoomHandlerRVA', 'PHFourRoomVtableRVA', 'PHFourRoomCallbackRVA',
    'PHFourOverviewHandlerRVA', 'PHFourOverviewVtableRVA', 'PHFourOverviewCallbackRVA',
    'PHFourDraftHandlerRVA', 'PHFourDraftVtableRVA',
    'PHFourConfigTextOffset', 'PHFourConfigStringsOffset',
    'PHFourEventCountOffset', 'PHFourEventStringsOffset',
    'PHFourSkillCountOffset', 'PHFourSkillTableOffset',
    'PHFourFloorStringsOffset',
}


def generate(manifest, current=None, target=None):
    current = current or load_current()
    target = target or load_pad_manifest(current['version'])
    text_limit = pad_text_limit(target)
    if (manifest['schema'] != 1 or manifest['target_id'] != target['target_id'] or
            manifest['target_id'] != current['target_id'] or
            manifest['executable_sha256'] != target['target']['original_executable_sha256']):
        raise ValueError('4P target identity mismatch')
    symbols = manifest.get('symbols')
    if not isinstance(symbols, dict) or set(symbols) != REQUIRED_SYMBOLS:
        raise ValueError('Incomplete 4P native symbols')
    lines = [f"// Generated from ios/targets/four-{current['version']}.json by generate_four.py; do not edit.",
             '#pragma once', '#include "PHTargetGenerated.h"']
    for name, value in symbols.items():
        if type(value) is not int or not 0 < value < 0x3000000:
            raise ValueError(f'Invalid 4P symbol: {name}')
        lines.append(f'static const uintptr_t {name} = 0x{value:x}u;')
    lines.append('static const PHTextGuard PHFourTextGuards[] = {')
    seen = set()
    for guard in manifest['guards']:
        rva, raw = int(guard['rva'], 0), bytes.fromhex(guard['bytes_hex'])
        if (not 0x4000 <= rva < text_limit or rva in seen or len(raw) != 64 or guard['length_bytes'] != 64 or
                hashlib.sha256(raw).hexdigest() != guard['sha256']):
            raise ValueError('Invalid 4P code guard')
        seen.add(rva)
        lines.append('    {0x%xu, 64, {%s}},' % (rva, ','.join(f'0x{x:02x}' for x in raw)))
    if len(seen) != EXPECTED_GUARD_COUNT:
        raise ValueError(f'Incomplete 4P guards: got {len(seen)}, expected {EXPECTED_GUARD_COUNT}')
    return '\n'.join(lines + ['};', ''])


if __name__ == '__main__':
    current = load_current()
    source = json.loads(manifest_path('four', current['version']).read_text(encoding='utf8'))
    output = Path('ios/generated/PHFourGenerated.h')
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(generate(source, current), encoding='utf8', newline='\n')
    print(f'Generated {output}')
