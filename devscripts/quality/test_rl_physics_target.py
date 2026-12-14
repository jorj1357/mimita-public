import os
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "devscripts"))
import rl_physics_target  # noqa: E402


class FakeProgress:
    def __init__(self):
        self.lines = []

    def log(self, message):
        self.lines.append(message)


def fake_tool(command, **kwargs):
    class Result:
        returncode = 0
        stdout = ""

    if "-c" in command:
        target = Path(command[command.index("-o") + 1])
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(b"obj")
    elif "rcs" in command:
        target = Path(command[command.index("rcs") + 1])
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(b"archive")
    elif "-o" in command:
        target = Path(command[command.index("-o") + 1])
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(b"exe")
    return Result()


class RLPhysicsIsolationTest(unittest.TestCase):
    def test_core_has_no_engine_includes(self):
        for name in ("rl_physics_core.h", "rl_physics_core.cpp",
                     "rl_physics_cli.cpp"):
            text = (ROOT / "src" / "rl_physics" / name).read_text(
                encoding="utf-8")
            for forbidden in ('"world/', '"vehicles/', '"physics/',
                              '"render/', '"network/', "<glm/",
                              "physics/physical-entity.h", "vehicles/vehicle"):
                self.assertNotIn(forbidden, text, f"{name} contains {forbidden}")

    def test_worker_wires_isolated_archive_into_game_link(self):
        worker = (ROOT / "devscripts" / "game_build_worker.py").read_text(
            encoding="utf-8")
        self.assertIn("ensure_rl_physics_target", worker)
        self.assertIn('rl_physics_target["core_archive"]', worker)
        self.assertIn('"rl_physics": rl_physics_target', worker)

    def test_cache_isolated_from_engine_edits(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "repo"
            (root / "src" / "rl_physics").mkdir(parents=True)
            for name in ("rl_physics_core.h", "rl_physics_core.cpp",
                         "rl_physics_cli.cpp"):
                source = ROOT / "src" / "rl_physics" / name
                (root / "src" / "rl_physics" / name).write_bytes(
                    source.read_bytes())
            rs_root = Path(temp) / "rocketsim"
            (rs_root / "src").mkdir(parents=True)
            (rs_root / "libsrc" / "bullet3-3.24").mkdir(parents=True)
            rs_lib = Path(temp) / "libRocketSim.a"
            rs_lib.write_bytes(b"rocketsim")
            rocketsim = {
                "library": str(rs_lib),
                "library_sha256": rl_physics_target._sha256(rs_lib),
            }
            old = os.environ.get("MIMITA_ROCKETSIM_ROOT")
            os.environ["MIMITA_ROCKETSIM_ROOT"] = str(rs_root)
            try:
                first = rl_physics_target.ensure_rl_physics_target(
                    repo_root=root, compiler=str(Path(temp) / "g++.exe"),
                    jobs=1, run_build_tool=fake_tool, progress=FakeProgress(),
                    rocketsim=rocketsim)
                self.assertFalse(first["core_cache_hit"])
                second = rl_physics_target.ensure_rl_physics_target(
                    repo_root=root, compiler=str(Path(temp) / "g++.exe"),
                    jobs=1, run_build_tool=fake_tool, progress=FakeProgress(),
                    rocketsim=rocketsim)
                self.assertTrue(second["core_cache_hit"])
                self.assertTrue(second["worker_cache_hit"])
                (root / "src" / "vehicles").mkdir(parents=True)
                (root / "src" / "vehicles" / "unrelated.cpp").write_text(
                    "// engine edit", encoding="utf-8")
                third = rl_physics_target.ensure_rl_physics_target(
                    repo_root=root, compiler=str(Path(temp) / "g++.exe"),
                    jobs=1, run_build_tool=fake_tool, progress=FakeProgress(),
                    rocketsim=rocketsim)
                self.assertTrue(third["core_cache_hit"])
                self.assertEqual(first["core_archive_sha256"],
                                 third["core_archive_sha256"])
                cli = root / "src" / "rl_physics" / "rl_physics_cli.cpp"
                cli.write_text(cli.read_text(encoding="utf-8") + "\n// edit",
                               encoding="utf-8")
                fourth = rl_physics_target.ensure_rl_physics_target(
                    repo_root=root, compiler=str(Path(temp) / "g++.exe"),
                    jobs=1, run_build_tool=fake_tool, progress=FakeProgress(),
                    rocketsim=rocketsim)
                self.assertTrue(fourth["core_cache_hit"])
                self.assertFalse(fourth["worker_cache_hit"])
                core = root / "src" / "rl_physics" / "rl_physics_core.cpp"
                core.write_text(core.read_text(encoding="utf-8") + "\n// edit",
                                encoding="utf-8")
                fifth = rl_physics_target.ensure_rl_physics_target(
                    repo_root=root, compiler=str(Path(temp) / "g++.exe"),
                    jobs=1, run_build_tool=fake_tool, progress=FakeProgress(),
                    rocketsim=rocketsim)
                self.assertFalse(fifth["core_cache_hit"])
                self.assertNotEqual(first["core_cache_key"],
                                    fifth["core_cache_key"])
            finally:
                if old is None:
                    os.environ.pop("MIMITA_ROCKETSIM_ROOT", None)
                else:
                    os.environ["MIMITA_ROCKETSIM_ROOT"] = old


if __name__ == "__main__":
    unittest.main()
