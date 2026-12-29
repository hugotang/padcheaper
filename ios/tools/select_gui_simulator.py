"""Choose a compatible iOS runtime and iPhone type for the GUI probe."""
import json
import sys


def version(value):
    parts = tuple(map(int, value.split('.')))
    return parts + (0,) * (3 - len(parts))


def select_simulator(inventory, sdk_version):
    sdk = version(sdk_version)
    phones = [t for t in inventory['devicetypes'] if t.get('productFamily') == 'iPhone']
    runtimes = [r for r in inventory['runtimes'] if r.get('isAvailable')
                and r['identifier'].startswith('com.apple.CoreSimulator.SimRuntime.iOS-')
                and (16, 0, 0) <= version(r['version']) <= sdk]
    fallback = None
    for runtime in sorted(runtimes, key=lambda r: version(r['version']), reverse=True):
        runtime_id = runtime['identifier']
        if 'supportedDeviceTypes' in runtime:
            supported = {t['identifier'] for t in runtime['supportedDeviceTypes']}
        else:
            # Older inventories can expose the pairing only on existing devices.
            supported = {d.get('deviceTypeIdentifier') for d in inventory.get('devices', {}).get(runtime_id, [])
                         if d.get('isAvailable', True)}
        # A newer runtime can be limited to a single model, as with iOS 27.1.
        for phone in reversed(phones):
            if phone['identifier'] not in supported:
                continue
            pair = runtime_id, phone['identifier']
            if phone['name'] in ('iPhone 17', 'iPhone 16', 'iPhone 15'):
                return pair
            if fallback is None:
                fallback = pair
    if fallback is None:
        raise ValueError('No compatible iPhone simulator for iOS SDK ' + sdk_version)
    return fallback


if __name__ == '__main__':
    try:
        print(*select_simulator(json.load(sys.stdin), sys.argv[1]))
    except ValueError as error:
        sys.exit(str(error))
