import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools/generate_menu.py"
CONFIG = ROOT / "config/menu.json"


def load_config():
    return json.loads(CONFIG.read_text(encoding="utf-8"))


def find_item(raw, item_id):
    def search(items):
        for item in items:
            if item.get("id") == item_id:
                return item
            children = item.get("items")
            if isinstance(children, list):
                found = search(children)
                if found is not None:
                    return found
        return None

    found = search(raw["root"]["items"])
    if found is None:
        raise KeyError(item_id)
    return found


class GeneratorTests(unittest.TestCase):
    def run_generator(self, directory, config=CONFIG, check=False):
        command = [sys.executable, "-X", "utf8", str(SCRIPT), "--config", str(config),
                   "--header", str(directory / "generated.h"),
                   "--source", str(directory / "generated.c"),
                   "--param-source", str(directory / "generated_params.c")]
        if check:
            command.append("--check")
        return subprocess.run(command, text=True, encoding="utf-8", capture_output=True)

    def assert_no_outputs(self, directory):
        for filename in ("generated.h", "generated.c", "generated_params.c"):
            self.assertFalse((directory / filename).exists(), filename)

    def test_current_config_validates(self):
        with tempfile.TemporaryDirectory() as name:
            result = self.run_generator(Path(name))
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_generation_is_deterministic_and_checkable(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            first = self.run_generator(directory)
            self.assertEqual(first.returncode, 0, first.stderr)
            original = (directory / "generated.c").read_bytes()
            second = self.run_generator(directory)
            self.assertEqual(second.returncode, 0, second.stderr)
            self.assertEqual(original, (directory / "generated.c").read_bytes())
            self.assertEqual(self.run_generator(directory, check=True).returncode, 0)

    def test_check_detects_stale_output(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            self.assertEqual(self.run_generator(directory).returncode, 0)
            (directory / "generated.h").write_text("stale", encoding="ascii")
            self.assertEqual(self.run_generator(directory, check=True).returncode, 1)

    def test_check_detects_crlf_line_endings(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            self.assertEqual(self.run_generator(directory).returncode, 0)
            path = directory / "generated.c"
            original = path.read_bytes()
            self.assertIn(b"\n", original)
            self.assertNotIn(b"\r", original)
            path.write_bytes(original.replace(b"\n", b"\r\n"))
            self.assertEqual(self.run_generator(directory, check=True).returncode, 1)

    def test_check_detects_missing_output(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            self.assertEqual(self.run_generator(directory).returncode, 0)
            (directory / "generated_params.c").unlink()
            self.assertEqual(self.run_generator(directory, check=True).returncode, 1)

    def test_invalid_config_does_not_create_outputs(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            config = directory / "invalid.json"
            raw = load_config()
            find_item(raw, "measurements")["title"] = "非 ASCII"
            config.write_text(json.dumps(raw, ensure_ascii=False), encoding="utf-8")
            result = self.run_generator(directory, config=config)
            self.assertEqual(result.returncode, 2)
            self.assert_no_outputs(directory)

    def test_invalid_version_types_are_rejected(self):
        for version in (True, 1.0):
            with self.subTest(version=version), tempfile.TemporaryDirectory() as name:
                directory = Path(name)
                config = directory / "invalid_version.json"
                raw = load_config()
                raw["version"] = version
                config.write_text(json.dumps(raw), encoding="utf-8")
                result = self.run_generator(directory, config=config)
                self.assertEqual(result.returncode, 2)
                self.assertIn("$.version", result.stderr)
                self.assert_no_outputs(directory)

    def test_unknown_fields_are_rejected(self):
        def add_top_level_field(raw):
            raw["extra"] = True

        def add_root_field(raw):
            raw["root"]["extra"] = True

        def add_item_field(raw):
            find_item(raw, "contrast")["persit"] = False

        cases = (
            ("top-level", add_top_level_field, r"\$\.extra: 未知字段"),
            ("root", add_root_field, r"\$\.root\.extra: 未知字段"),
            ("item", add_item_field, r"\$\.root\.items\[\d+\]\.items\[\d+\]\.persit: 未知字段"),
        )
        for name, mutate, error_pattern in cases:
            with self.subTest(name=name), tempfile.TemporaryDirectory() as name:
                directory = Path(name)
                config = directory / "unknown_field.json"
                raw = load_config()
                mutate(raw)
                config.write_text(json.dumps(raw), encoding="utf-8")
                result = self.run_generator(directory, config=config)
                self.assertEqual(result.returncode, 2)
                self.assertRegex(result.stderr, error_pattern)
                self.assert_no_outputs(directory)

    def test_zero_numeric_parameters_generate_c51_compatible_storage(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            config = directory / "measurement_only.json"
            raw = {
                "version": 1,
                "root": {
                    "id": "main",
                    "title": "Main Menu",
                    "items": [{"id": "measurements", "type": "measurement", "title": "Measurements"}],
                },
            }
            config.write_text(json.dumps(raw), encoding="utf-8")
            result = self.run_generator(directory, config=config)
            self.assertEqual(result.returncode, 0, result.stderr)
            header = (directory / "generated.h").read_text(encoding="ascii")
            source = (directory / "generated_params.c").read_text(encoding="ascii")
            self.assertIn("#define PARAMETER_COUNT 0", header)
            self.assertIn("#define PARAMETER_STORAGE_COUNT 1", header)
            self.assertNotIn("[0]", header + source)
            self.assertIn("{0, 0, 0, 0, 0, 0, 0, 0, 0}", source)

    def test_local_handlers_reject_wrong_type_and_range(self):
        invalid_changes = (
            {"valueType": "float32", "default": 1.0, "min": 0.0, "max": 1.0},
            {"valueType": "int16", "default": 1, "min": 0, "max": 2},
            {"valueType": "int16", "default": 1, "min": 0, "max": None},
        )
        for changes in invalid_changes:
            with self.subTest(changes=changes), tempfile.TemporaryDirectory() as name:
                directory = Path(name)
                config = directory / "invalid_handler.json"
                raw = load_config()
                item = find_item(raw, "inverse")
                for key, value in changes.items():
                    if value is None:
                        item.pop(key, None)
                    else:
                        item[key] = value
                config.write_text(json.dumps(raw), encoding="utf-8")
                result = self.run_generator(directory, config=config)
                self.assertEqual(result.returncode, 2)

    def test_menu_title_reserves_last_column_for_arrow(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            config = directory / "title_limit.json"
            raw = load_config()
            find_item(raw, "measurements")["title"] = "12345678901234567890"
            config.write_text(json.dumps(raw), encoding="utf-8")
            self.assertEqual(self.run_generator(directory, config=config).returncode, 0)
            find_item(raw, "measurements")["title"] += "1"
            config.write_text(json.dumps(raw), encoding="utf-8")
            self.assertEqual(self.run_generator(directory, config=config).returncode, 2)

    def test_root_title_limit_matches_item_limit(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            config = directory / "root_title_limit.json"
            raw = load_config()
            raw["root"]["title"] = "12345678901234567890"
            config.write_text(json.dumps(raw), encoding="utf-8")
            self.assertEqual(self.run_generator(directory, config=config).returncode, 0)
            raw["root"]["title"] += "1"
            config.write_text(json.dumps(raw), encoding="utf-8")
            self.assertEqual(self.run_generator(directory, config=config).returncode, 2)

    def test_animation_handlers_enforce_practical_ranges(self):
        invalid_changes = (
            {"min": 1},
            {"max": 17},
            {"valueType": "int32"},
        )
        for changes in invalid_changes:
            with self.subTest(changes=changes), tempfile.TemporaryDirectory() as name:
                directory = Path(name)
                config = directory / "invalid_animation.json"
                raw = load_config()
                item = find_item(raw, "animation_factor")
                item.update(changes)
                config.write_text(json.dumps(raw), encoding="utf-8")
                self.assertEqual(self.run_generator(directory, config=config).returncode, 2)


if __name__ == "__main__":
    unittest.main()
