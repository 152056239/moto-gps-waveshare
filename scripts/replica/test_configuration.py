#!/usr/bin/env python3
"""Exercise configurable HTTP/HTTPS endpoints in temporary checkouts."""
import importlib.util
from pathlib import Path
import plistlib
import shutil
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('configure_gateway', Path(__file__).with_name('configure_ios_gateway.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class ConfigurationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='moto-config-test-')
        self.root = Path(self.temp.name)
        for name in ('platforms/ios/App/Info.plist', 'platforms/ios/project.yml',
                     'platforms/ios/Sources/MotoNavigationCore/GatewayConfiguration.swift'):
            destination = self.root / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / name, destination)

    def tearDown(self):
        self.temp.cleanup()

    def configure(self, url):
        module.configure(self.root, url, 'com.example.replica', 'AB123CD456')

    def test_http_syncs_all_three_files_and_repeat_does_not_duplicate_ats(self):
        self.configure('http://203.0.113.25:18001')
        self.configure('http://203.0.113.26:18002/')
        plist = plistlib.loads((self.root / 'platforms/ios/App/Info.plist').read_bytes())
        yaml = (self.root / 'platforms/ios/project.yml').read_text()
        swift = (self.root / 'platforms/ios/Sources/MotoNavigationCore/GatewayConfiguration.swift').read_text()
        self.assertEqual(plist['MOTOGPSGatewayBaseURL'], 'http://203.0.113.26:18002/')
        self.assertEqual(list(plist['NSAppTransportSecurity']['NSExceptionDomains']), ['203.0.113.26'])
        self.assertEqual(yaml.count('        NSAppTransportSecurity:'), 1)
        self.assertNotIn('203.0.113.25', yaml)
        self.assertIn('httpGatewayHost = "203.0.113.26"', swift)
        self.assertIn('httpGatewayPort = 18002', swift)
        for suffix in ('', '.uitests', '.unittests'):
            self.assertIn('PRODUCT_BUNDLE_IDENTIFIER: com.example.replica' + suffix + '\n', yaml)
        self.assertIn('DEVELOPMENT_TEAM: "AB123CD456"', yaml)
        self.assertEqual(len(list((self.root / '.replica-config-backups').iterdir())), 2)

    def test_https_removes_prior_http_exception_and_preserves_prefix(self):
        self.configure('http://203.0.113.25:18001/')
        self.configure('https://nav.example.com/moto-gps/api')
        plist = plistlib.loads((self.root / 'platforms/ios/App/Info.plist').read_bytes())
        self.assertEqual(plist['MOTOGPSGatewayBaseURL'], 'https://nav.example.com/moto-gps/api/')
        self.assertNotIn('NSAppTransportSecurity', plist)
        self.assertNotIn('NSAppTransportSecurity:', (self.root / 'platforms/ios/project.yml').read_text())

    def test_invalid_input_leaves_configurations_unchanged(self):
        files = list(self.root.rglob('*.*'))
        before = {p: p.read_bytes() for p in files if p.is_file()}
        for address in ('http://nav.example.com:8001/', 'http://203.0.113.25/',
                        'ftp://203.0.113.25/', 'http://u:p@203.0.113.25:8001/',
                        'https://nav.example.com/healthz', 'https://nav.example.com/a/../b',
                        'https://nav.example.com/?key=secret', 'https://example.invalid/'):
            with self.assertRaises(ValueError, msg=address):
                self.configure(address)
        self.assertEqual(before, {p: p.read_bytes() for p in before})
        self.assertFalse((self.root / '.replica-config-backups').exists())


if __name__ == '__main__':
    unittest.main()
