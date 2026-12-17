from pathlib import Path
import subprocess
import tempfile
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
        self.assertIn("api('/api/status')", page)
        self.assertIn("Could not load", page)

    def test_embedded_browser_javascript_parses(self):
        page = (ROOT / "src/net/portal_page.h").read_text(encoding="utf-8")
        script = page.split("<script>", 1)[1].split("</script>", 1)[0]
        with tempfile.NamedTemporaryFile("w", suffix=".js", encoding="utf-8", delete=False) as handle:
            handle.write(script)
            path = handle.name
        result = subprocess.run(["node", "--check", path], text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.assertEqual(0, result.returncode, result.stdout)

    def test_power_loss_journal_and_psram_rollback_are_wired(self):
        app = (ROOT / "src/app/app.cpp").read_text(encoding="utf-8")
        self.assertIn("createLarge<WebConfigRollbackState>()", app)
        self.assertIn("NvsWebTransactionStore", app)
        self.assertIn("pending settings transaction", app)

    def test_imports_warn_before_enabling_active_uds_polling(self):
        page = (ROOT / "src/net/portal_page.h").read_text(encoding="utf-8")
        self.assertIn("confirmConfigReplacement", page)
        self.assertIn("actively sends diagnostic requests", page)


if __name__ == "__main__":
    unittest.main()
