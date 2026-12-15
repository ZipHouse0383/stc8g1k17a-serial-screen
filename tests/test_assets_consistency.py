import importlib.util
import json
import re
import subprocess
import sys
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
HTML = ROOT / "tools/menu_editor.html"
CONFIG = ROOT / "config/menu.json"
SCRIPT = ROOT / "tools/generate_menu.py"


def load_generator():
    spec = importlib.util.spec_from_file_location("generate_menu", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class AssetConsistencyTests(unittest.TestCase):
    def test_html_initial_config_matches_menu_json(self):
        html = HTML.read_text(encoding="utf-8")
        match = re.search(
            r'<script type="application/json" id="initial-config">(.*?)</script>',
            html,
            re.S,
        )
        self.assertIsNotNone(match)
        embedded = json.loads(match.group(1))
        config = json.loads(CONFIG.read_text(encoding="utf-8"))
        self.assertEqual(embedded, config)

    def test_html_handlers_match_generator(self):
        html = HTML.read_text(encoding="utf-8")
        match = re.search(r"const HANDLERS = (\{.*?\n\});", html, re.S)
        self.assertIsNotNone(match)
        embedded = json.loads(match.group(1))
        generator = load_generator()
        expected = {
            name: {"valueType": policy[1], "min": policy[2], "max": policy[3]}
            for name, policy in generator.HANDLERS.items()
        }
        self.assertEqual(embedded, expected)

    def test_repo_generated_files_are_current(self):
        result = subprocess.run(
            [sys.executable, "-X", "utf8", str(SCRIPT), "--check"],
            text=True,
            encoding="utf-8",
            capture_output=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
