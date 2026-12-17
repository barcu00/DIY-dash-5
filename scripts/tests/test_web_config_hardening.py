from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]


class WebConfigHardeningTests(unittest.TestCase):
    def test_splash_upload_keeps_recoverable_previous_file(self):
        header = (ROOT / "src/storage/splash_image.h").read_text(encoding="utf-8")
        source = (ROOT / "src/net/config_portal.cpp").read_text(encoding="utf-8")
        self.assertIn("kBackupPath", header)
        self.assertIn("header_received", source)
        self.assertIn("SplashImage::kBackupPath", source)
        self.assertIn("restoreSplashBackup", source)

    def test_tf_backup_is_written_via_temporary_file(self):
        source = (ROOT / "src/net/config_portal.cpp").read_text(encoding="utf-8")
        self.assertIn("CFG.TMP", source)
        self.assertIn("replaceFile", source)

    def test_browser_uses_shared_checked_api_helper(self):
        page = (ROOT / "src/net/portal_page.h").read_text(encoding="utf-8")
        self.assertIn("async function api(", page)
        self.assertIn("await api('/api/config'", page)
        self.assertIn("await api('/api/status'", page)
        self.assertIn("Could not load", page)


if __name__ == "__main__":
    unittest.main()
