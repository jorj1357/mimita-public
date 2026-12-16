#!/usr/bin/env python3
"""C02 discoverable capability registry regression + mutation tests (offline).

Runs the same registry validator/docs check used by the CI entry point and
mutates a copy of the registry/config to prove each required failure mode is
detected. No product build, executable launch, or network access is required.
"""

from __future__ import annotations

import copy
import importlib.util
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DOCS_SCRIPT = ROOT / "devscripts" / "luau-api-docs.py"
REGISTRY = ROOT / "config" / "luau" / "capabilities.json"


def load_docs_module():
    spec = importlib.util.spec_from_file_location("luau_api_docs", DOCS_SCRIPT)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


class CapabilityRegistryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.module = load_docs_module()
        cls.data = json.loads(REGISTRY.read_text(encoding="utf-8"))
        cls.entries = cls.data["entries"]

    def test_current_registry_and_generated_outputs_are_valid(self):
        result = subprocess.run(
            [sys.executable, str(DOCS_SCRIPT), "--check"],
            cwd=ROOT, capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.assertIn("entries valid", result.stdout)
        names = {entry["name"] for entry in self.entries}
        self.assertIn("world.get_time", names)
        self.assertIn("functions.list", names)
        self.assertIn("functions.describe", names)
        self.assertIn("functions.call", names)
        required = set(self.module.REQUIRED)
        for entry in self.entries:
            self.assertTrue(required.issubset(entry), entry["name"])
            self.assertTrue(entry["emitted_events"], entry["name"])
            for arg in entry["args"]:
                self.assertIn("type", arg, entry["name"])
                self.assertIn("required", arg, entry["name"])
                self.assertIn("default", arg, entry["name"])

    def test_generated_reference_and_stub_match_registry(self):
        docs = (ROOT / "docs" / "specs" / "mods" / "luau-api-reference.md").read_text(
            encoding="utf-8")
        stub = (ROOT / "config" / "luau" / "mimita-api.luau").read_text(
            encoding="utf-8")
        for entry in self.entries:
            self.assertIn(f"`{entry['name']}`", docs)
            self.assertIn(entry["description"], docs)
        self.assertIn("mimita.functions = mimita.functions or {}", stub)
        self.assertIn("function mimita.functions.list(", stub)
        self.assertIn("function mimita.world.get_time", stub)

    def test_remote_safe_entries_are_read_only_and_narrow(self):
        remote = {entry["name"] for entry in self.entries if entry.get("remote_safe")}
        self.assertEqual(
            remote,
            {"world.get_time", "game.round", "functions.list", "functions.describe"})
        for entry in self.entries:
            if entry["name"] in remote:
                self.assertEqual(entry["reversibility"], "read-only")
                self.assertFalse(entry["persistent_state"])
            self.assertNotIn(entry["namespace"], ("os", "io", "fs", "file", "native"))

    def test_mutation_duplicate_name_fails(self):
        data = copy.deepcopy(self.data)
        data["entries"].append(copy.deepcopy(data["entries"][0]))
        issues = self.module.validate_registry_data(data, ROOT)
        self.assertTrue(any("duplicate capability name" in issue for issue in issues),
                        issues)

    def test_mutation_missing_owner_or_source_fails(self):
        data = copy.deepcopy(self.data)
        data["entries"][0].pop("owner")
        data["entries"][1].pop("source_location")
        issues = self.module.validate_registry_data(data, ROOT)
        self.assertTrue(any("missing owner" in issue for issue in issues), issues)
        self.assertTrue(any("missing source_location" in issue for issue in issues), issues)

    def test_mutation_missing_proof_event_emitter_fails(self):
        data = copy.deepcopy(self.data)
        target = next(entry for entry in data["entries"]
                      if entry["name"] == "world.get_time")
        target["emitted_events"].append("luau.nonexistent.proof")
        issues = self.module.validate_registry_data(data, ROOT)
        self.assertTrue(any("no source emitter literal: luau.nonexistent.proof" in issue
                            for issue in issues), issues)

    def test_mutation_removed_or_renamed_entry_fails_binding_coverage(self):
        data = copy.deepcopy(self.data)
        data["entries"] = [entry for entry in data["entries"]
                           if entry["name"] != "world.get_time"]
        issues = self.module.validate_registry_data(data, ROOT)
        self.assertTrue(any("undocumented binding: world.get_time" in issue
                            for issue in issues), issues)
        data = copy.deepcopy(self.data)
        target = next(entry for entry in data["entries"]
                      if entry["name"] == "world.get_time")
        target["name"] = "world.get_time_renamed"
        issues = self.module.validate_registry_data(data, ROOT)
        self.assertTrue(any("undocumented binding: world.get_time" in issue
                            for issue in issues), issues)
        self.assertTrue(any("registry entry without binding: world.get_time_renamed" in issue
                            for issue in issues), issues)

    def test_mutation_binding_removed_from_source_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            host = root / "src" / "luau" / "luau-script-host.cpp"
            host.parent.mkdir(parents=True, exist_ok=True)
            host.write_text(
                'const ApiFunctionDef kApiFunctions[] = {\n'
                '    {"world", "get_time", api_world_get_time},\n'
                '};\n', encoding="utf-8")
            bindings = self.module.scan_lua_bindings(root)
            self.assertEqual(bindings, {"world.get_time"})
            declared = {entry["name"] for entry in self.entries if entry["kind"] == "lua"}
            self.assertTrue(sorted(declared - bindings)[:5])

    def test_mutation_remote_safe_leak_policy_fails(self):
        data = copy.deepcopy(self.data)
        target = next(entry for entry in data["entries"]
                      if entry["name"] == "entity.spawn_part")
        target["remote_safe"] = True
        issues = self.module.validate_registry_data(data, ROOT)
        self.assertTrue(any("remote_safe capability must be read-only" in issue
                            for issue in issues), issues)

    def test_mutation_forbidden_native_namespace_fails(self):
        data = copy.deepcopy(self.data)
        data["entries"].append({
            **copy.deepcopy(data["entries"][0]),
            "name": "os.execute",
            "namespace": "os",
            "capability": "os.execute",
            "permission": "os.execute",
        })
        issues = self.module.validate_registry_data(data, ROOT)
        self.assertTrue(any("forbidden native/OS/filesystem" in issue for issue in issues),
                        issues)

    def test_mutation_stale_generated_doc_fails_check(self):
        with tempfile.TemporaryDirectory() as directory:
            directory_path = Path(directory)
            docs = directory_path / "reference.md"
            stub = directory_path / "stub.luau"
            docs.write_text("stale\n", encoding="utf-8")
            stub.write_text("stale\n", encoding="utf-8")
            result = subprocess.run(
                [sys.executable, str(DOCS_SCRIPT), "--check",
                 "--docs", str(docs), "--stub", str(stub)],
                cwd=ROOT, capture_output=True, text=True, check=False)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("stale generated files", result.stderr)


if __name__ == "__main__":
    unittest.main(verbosity=2)
