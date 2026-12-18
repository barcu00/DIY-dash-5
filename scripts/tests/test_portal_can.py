import pathlib
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class PortalCanTests(unittest.TestCase):
    def test_browser_can_controls_and_script_parse(self):
        page = (ROOT / 'src/net/portal_page.h').read_text(encoding='utf-8')
        script = page.split('<script>', 1)[1].split('</script>', 1)[0]
        subprocess.run(['node', '--check'], input=script, text=True, check=True)
        for key in ('Direct PT-CAN', 'OBD / Diagnostics', 'CAN source', '/api/can'):
            self.assertIn(key, script)
