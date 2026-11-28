import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "resources"))
import install_bundle as installer


def sha(data):
    return hashlib.sha256(data).hexdigest()


class MercuryTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.package = Path(work.name) / "Mercury player"
        self.root = Path(work.name) / "Orbiter"
        self.base = r"DIR Earth\Base\ProjectMercury CONTEXT MercuryBases"
        self.scenario = "resources/Scenarios/Friendship 7.scn"
        self.module = "engine/NativeModules/Vessel/ProjectMercury/ProjectMercuryAtlas.so"
        self.earth = b"BEGIN_SURFBASE\r\nDIR Earth\\Base\r\nEND_SURFBASE\r\n"
        self.contents = {
            "orbiter-profile.json": b'{"executable":"engine/run-orbiter"}',
            "Orbiter.cfg": b"Mission configuration", "Keymap.cfg": b"controls",
            "launch-orbiter": b"launcher", "README-MERCURY.md": b"notes",
            "engine/orbiter-production": b"Matching engine", "engine/run-orbiter": b"wrapper",
            "resources/Config/Earth.cfg": self.earth, "licenses/Mercury.txt": b"license",
            "celestial-data/data.bin": b"data", "planet-archives/earth.bin": b"tiles",
            self.module: b"native vessel", self.scenario: b"historical mission",
        }
        tree = hashlib.sha256()
        for name, data in sorted(self.contents.items()):
            executable = name in ("launch-orbiter", "engine/run-orbiter", "engine/orbiter-production")
            path = self.write(self.package, name, data)
            path.chmod(0o755 if executable else 0o644)
            tree.update(name.encode() + b"\0" + bytes([executable]) + hashlib.sha256(data).digest())
        self.manifest = {"name": "Project Mercury X", "directorySha256": tree.hexdigest(),
                         "engine": {"orbiter-production": sha(self.contents["engine/orbiter-production"])},
                         "baseEntry": self.base, "files": {key: sha(self.contents[key])
                                                           for key in (self.scenario, self.module)}}

    @staticmethod
    def write(root, name, data):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def test_side_by_side_creates_launchable_profile_and_fresh_user_state(self):
        self.write(self.package, "user/Scenarios/Private.scn", b"personal")
        installer.setup(self.root, self.manifest, self.package)
        self.assertEqual(json.loads((self.root / "Launchpad profile.json").read_bytes())["executable"],
                         "engine/orbiter-production")
        self.assertEqual((self.root / "orbiter-profile.json").read_bytes(), self.contents["orbiter-profile.json"])
        self.assertEqual(list((self.root / "user/Scenarios").iterdir()), [])
        self.assertTrue((self.root / "engine/orbiter-production").stat().st_mode & 0o111)
        with self.assertRaisesRegex(ValueError, "already exists"):
            installer.setup(self.root, self.manifest, self.package)

    def test_package_mismatch_leaves_no_installation(self):
        (self.package / "Keymap.cfg").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "differs"):
            installer.setup(self.root, self.manifest, self.package)
        self.assertFalse(self.root.exists())

    def test_changed_source_file_cannot_partially_install(self):
        self.write(self.root, "engine/orbiter-production", b"Matching engine")
        earth = self.write(self.root, "resources/Config/Earth.cfg", self.earth)
        (self.package / self.module).write_bytes(b"different vessel")
        with self.assertRaisesRegex(ValueError, "payload differs"):
            installer.install(self.root, "bundle", self.manifest, self.package)
        self.assertFalse((self.root / self.scenario).exists())
        self.assertFalse((self.root / self.module).exists())
        self.assertEqual(earth.read_bytes(), self.earth)

    def test_overlay_installs_and_repairs_either_layout(self):
        for layout, engine, assets in (("stock", "runtime", "assets"), ("bundle", "engine", "resources")):
            with self.subTest(layout=layout):
                target = self.root / layout
                self.write(target, f"{engine}/orbiter-production", b"Matching engine")
                earth = self.write(target, f"{assets}/Config/Earth.cfg", self.earth)
                save = self.write(target, "user/Scenarios/My flight.scn", b"my own flight")
                scenario = target / assets / "Scenarios/Friendship 7.scn"
                installer.install(target, layout, self.manifest, self.package)
                scenario.unlink()
                installer.install(target, layout, self.manifest, self.package)
                installer.install(target, layout, self.manifest, None)
                self.assertEqual(scenario.read_bytes(), self.contents[self.scenario])
                self.assertEqual(save.read_bytes(), b"my own flight")
                self.assertEqual(earth.read_bytes().count(self.base.encode() + b"\r\n"), 1)

    def test_repair_requests_a_folder_only_for_missing_payload(self):
        installer.setup(self.root, self.manifest, self.package)
        def repair(*package):
            return subprocess.run([sys.executable, "-I", installer.__file__, "bundle", self.root, *package],
                                  input=json.dumps(self.manifest), text=True, capture_output=True)

        self.assertEqual(repair().returncode, 0)
        extra = "resources/Scenarios/Another flight.scn"
        source = self.write(self.package, extra, b"other scenario")
        self.manifest["files"][extra] = sha(source.read_bytes())
        self.assertEqual(repair().returncode, installer.PackageFolderRequired.exit_code)
        self.assertTrue((self.root / self.scenario).is_file())
        self.assertFalse((self.root / extra).exists())
        self.assertEqual(repair(self.package).returncode, 0)
        self.assertEqual((self.root / extra).read_bytes(), source.read_bytes())

        (self.root / extra).unlink()
        source.unlink()
        self.assertEqual(repair(self.package).returncode, installer.PackageFolderRequired.exit_code)
        (self.root / self.scenario).write_bytes(b"custom flight")
        conflict = repair()
        self.assertEqual(conflict.returncode, 1)
        self.assertIn("Existing file differs", conflict.stderr)
        self.assertEqual((self.root / self.scenario).read_bytes(), b"custom flight")

    def test_refuses_incompatible_engine_and_preserves_conflicts(self):
        host = self.write(self.root, "engine/orbiter-production", b"Different engine")
        earth = self.write(self.root, "resources/Config/Earth.cfg", self.earth)
        with self.assertRaisesRegex(ValueError, "matching OpenGL engine"):
            installer.install(self.root, "bundle", self.manifest, self.package)
        host.write_bytes(b"Matching engine")
        scenario = self.write(self.root, self.scenario, b"custom scenario")
        with self.assertRaisesRegex(ValueError, "Existing file differs"):
            installer.install(self.root, "bundle", self.manifest, self.package)
        self.assertEqual(scenario.read_bytes(), b"custom scenario")
        self.assertFalse((self.root / self.module).exists())
        self.assertEqual(earth.read_bytes(), self.earth)


if __name__ == "__main__":
    unittest.main()
