"""Regression tests for GUI probe selection on multi-runtime Xcode images."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from select_gui_simulator import select_simulator


class SimulatorTests(unittest.TestCase):
    def setUp(self):
        self.runtime = 'com.apple.CoreSimulator.SimRuntime.iOS-'
        self.inventory = {
            'devicetypes': [
                {'name': 'iPhone 17', 'identifier': 'phone17', 'productFamily': 'iPhone'},
                {'name': 'iPhone 15', 'identifier': 'phone15', 'productFamily': 'iPhone'},
                {'name': 'iPhone Duo', 'identifier': 'duo', 'productFamily': 'iPhone'},
                {'name': 'iPad', 'identifier': 'tablet', 'productFamily': 'iPad'},
            ],
            'runtimes': [
                {'identifier': self.runtime + '27-1', 'version': '27.1', 'isAvailable': True,
                 'supportedDeviceTypes': [{'identifier': 'duo'}]},
                {'identifier': self.runtime + '27-2', 'version': '27.2', 'isAvailable': True,
                 'supportedDeviceTypes': [{'identifier': 'phone15'}]},
                {'identifier': self.runtime + '27-0', 'version': '27.0', 'isAvailable': True,
                 'supportedDeviceTypes': [{'identifier': 'phone17'}, {'identifier': 'tablet'}]},
            ],
        }

    def test_model_specific_release_does_not_take_an_unrelated_phone(self):
        self.assertEqual(select_simulator(self.inventory, '27.1'), (self.runtime + '27-0', 'phone17'))
        self.assertEqual(select_simulator(self.inventory, '27.2'), (self.runtime + '27-2', 'phone15'))
        self.inventory['runtimes'][2]['isAvailable'] = False
        self.assertEqual(select_simulator(self.inventory, '27.1'), (self.runtime + '27-1', 'duo'))

    def test_older_inventory_uses_the_devices_of_that_runtime(self):
        runtime = self.inventory['runtimes'][2]
        del runtime['supportedDeviceTypes']
        self.inventory['devices'] = {runtime['identifier']: [{'deviceTypeIdentifier': 'phone17'}]}
        self.assertEqual(select_simulator(self.inventory, '27'), (self.runtime + '27-0', 'phone17'))

    def test_no_supported_iphone(self):
        self.inventory['runtimes'][2]['supportedDeviceTypes'] = [{'identifier': 'tablet'}]
        with self.assertRaisesRegex(ValueError, 'No compatible iPhone'):
            select_simulator(self.inventory, '27.0')


if __name__ == '__main__':
    unittest.main()
