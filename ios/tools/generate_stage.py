#!/usr/bin/env python3
"""Emit the optional, independently guarded native floor navigation target."""
import hashlib
import json
from pathlib import Path

from target_config import load_current, load_pad_manifest, manifest_path, pad_text_limit

EXPECTED_GUARD_COUNT = 114
REQUIRED_SYMBOLS = {
    'PHStageMenuObjectRVA', 'PHStageMenuImplRVA', 'PHStageParentCountOffset',
    'PHStageParentsOffset', 'PHStageFloorsOffset', 'PHStageOwnHelperOffset',
    'PHStageStaminaOffset', 'PHStageStaminaRVA', 'PHStageFloorsHandlerRVA',
    'PHStageHelperHandlerRVA', 'PHStageEntryHandlerRVA', 'PHStageButtonRectRVA',
    'PHStageScrollRVA', 'PHStageViewportRVA', 'PHStageFloorsVtableRVA',
    'PHStageHelperVtableRVA', 'PHStageEntryVtableRVA', 'PHStageParentBucketsOffset',
    'PHStageButtonVtableRVA', 'PHStageFriendButtonVtableRVA', 'PHStageClockRVA',
    'PHStageEventsOffset', 'PHStageEventBucketsOffset',
    'PHStageLayoutRVA',
    'PHStageDungeonsHandlerRVA', 'PHStageDungeonsVtableRVA', 'PHStageDungeonButtonVtableRVA',
    'PHStageSpriteManagerRVA', 'PHStageTallLayoutRVA',
    'PHStageClearSubphaseOffset', 'PHStageClearTipsDefinitionRVA', 'PHStageClearTipsCallbackRVA',
    'PHStageSaleDefinitionRVA', 'PHStageSaleCallbackRVA', 'PHStageSaleGridVtableRVA',
    'PHStageDropCountOffset', 'PHStageDropInstancesOffset', 'PHStageDropFlagsOffset',
    'PHStageOwnedCountOffset', 'PHStageOwnedBucketsOffset', 'PHStageOwnedRecordsOffset',
    'PHStageOwnedHashStateOffset',
    'PHStageStringsOffset',
    'PHStageRevealClockRVA', 'PHStageRevealOwnerRVA',
    'PHStageListFilterOffset',
    'PHStageResultAnimBaseOffset', 'PHStageRankSkipAlphaOffset',
    'PHStageSaleAlphaOffset', 'PHStageDropInstanceOffset',
    'PHStageDetailBaseOffset', 'PHStageRevealActorOffset',
    'PHStageDetailInstanceOffset', 'PHStageDetailTrackingOffset',
    'PHStageDetailOwnedOffset', 'PHStageDetailModeOffset',
    'PHStageDetailDepthOffset', 'PHStageDetailFlagsOffset',
    'PHStageDetailPhaseOffset', 'PHStageDetailModalOffset',
    'PHStageDetailExtraOffset', 'PHStageDetailRecordOffset',
    'PHStageEggHoldGuardRVA', 'PHStageRewardHoldUpdateGuardRVA',
    'PHStageRewardHoldDurationGuardRVA',
}


def generate(manifest, current=None, target=None):
    current = current or load_current()
    target = target or load_pad_manifest(current['version'])
    text_limit = pad_text_limit(target)
    if (manifest['schema'] != 1 or manifest['target_id'] != target['target_id'] or
            manifest['target_id'] != current['target_id'] or
            manifest['executable_sha256'] != target['target']['original_executable_sha256']):
        raise ValueError('Stage target identity mismatch')
    lines = [f"// Generated from ios/targets/stage-{current['version']}.json by generate_stage.py; do not edit.",
             '#pragma once', '#include "PHTargetGenerated.h"']
    if set(manifest['symbols']) != REQUIRED_SYMBOLS:
        raise ValueError('Incomplete native stage symbols')
    for name, value in manifest['symbols'].items():
        if type(value) is not int or not 0 < value < 0x3000000:
            raise ValueError(f'Invalid stage symbol: {name}')
        lines.append(f'static const uintptr_t {name} = 0x{value:x}u;')
    lines.append('static const PHTextGuard PHStageTextGuards[] = {')
    seen = set()
    for guard in manifest['guards']:
        raw = bytes.fromhex(guard['bytes_hex'])
        rva = int(guard['rva'], 0)
        if (rva in seen or not 0x4000 <= rva < text_limit or guard['id'] != f'stage_{0x100000000 + rva:x}' or
                len(raw) != 64 or guard['length_bytes'] != 64 or
                int(guard['va'], 0) - 0x100000000 != rva or
                hashlib.sha256(raw).hexdigest() != guard['sha256']):
            raise ValueError('Invalid stage guard')
        seen.add(rva)
        lines.append('    {0x%xu, 64, {%s}},' % (rva, ','.join(f'0x{x:02x}' for x in raw)))
    if len(seen) != EXPECTED_GUARD_COUNT:
        raise ValueError(f'Incomplete native stage guards: got {len(seen)}, expected {EXPECTED_GUARD_COUNT}')
    for name in ('PHStageStaminaRVA', 'PHStageButtonRectRVA', 'PHStageScrollRVA',
                 'PHStageEggHoldGuardRVA', 'PHStageRewardHoldUpdateGuardRVA',
                 'PHStageRewardHoldDurationGuardRVA'):
        if manifest['symbols'][name] not in seen:
            raise ValueError(f'Unguarded stage native call/check: {name}')
    return '\n'.join(lines + ['};', ''])


if __name__ == '__main__':
    current = load_current()
    manifest = json.loads(manifest_path('stage', current['version']).read_text(encoding='utf8'))
    output = Path('ios/generated/PHStageGenerated.h')
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(generate(manifest, current), encoding='utf8', newline='\n')
    print(f'Generated {output}')
