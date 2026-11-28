"""Coverage choices must not permit missing, failed or accidentally skipped gates."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from package_delivery import BROWSER_STEPS, GUI_STEPS, validate_coverage


class CoverageTests(unittest.TestCase):
    def steps(self, scope):
        steps = dict.fromkeys({'Validate target and run protocol tests', 'Compile arm64 iPhoneOS dylib',
            'Inspect Mach-O and signature', 'Upload dylib and installation notes', 'Build summary',
            'Checkout'} | BROWSER_STEPS | GUI_STEPS, 'success')
        skipped = BROWSER_STEPS if scope == 'stage' else BROWSER_STEPS | GUI_STEPS if scope == 'none' else set()
        steps.update(dict.fromkeys(skipped, 'skipped'))
        return steps

    def test_selected_gates(self):
        for scope in ('full', 'stage', 'none'):
            steps = self.steps(scope)
            validate_coverage(steps, scope)
            for gate in steps:
                changed = {**steps, gate: 'failure'}
                with self.subTest(scope=scope, gate=gate), self.assertRaises(ValueError):
                    validate_coverage(changed, scope)

    def test_missing_and_unexpected_skips(self):
        for scope in ('full', 'stage', 'none'):
            steps = self.steps(scope)
            del steps['Compile arm64 iPhoneOS dylib']
            with self.assertRaises(ValueError):
                validate_coverage(steps, scope)
            steps = self.steps(scope)
            steps['Validate target and run protocol tests'] = 'skipped'
            with self.assertRaises(ValueError):
                validate_coverage(steps, scope)

    def test_full_does_not_accept_partial_ui(self):
        for selected in ('stage', 'none'):
            with self.assertRaises(ValueError):
                validate_coverage(self.steps(selected), 'full')


if __name__ == '__main__':
    unittest.main()
