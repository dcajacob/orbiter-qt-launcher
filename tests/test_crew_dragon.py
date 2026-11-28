import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

RESOURCES = Path(__file__).resolve().parents[1] / "resources"
sys.path.insert(0, str(RESOURCES))
import install_bundle as installer


class CrewDragonTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.source = Path(temp.name) / "Orbiter-SpaceX"
        self.target = Path(temp.name) / "Crew Dragon"
        self.scene = "resources/Scenarios/SpaceX Verified Flights/Crew Dragon/03 DM2 docked to ISS.scn"
        self.tile = "planet-archives/Textures/Earth/Surf/13/cape.dds"
        self.capsule = "engine/NativeModules/Vessel/DM2/dm2_capsule.so"
        self.host = {"engine/orbiter-production": b"engine", "orbiter-profile.json": b'{"executable":"engine/run-orbiter"}',
                     "resources/Config/Earth.cfg": b"stock earth"}
        self.addon = {self.scene: b"ISS and Dragon", self.capsule: b"capsule", self.tile: b"terrain"}
        tree = hashlib.sha256()
        paths = {}
        for name, data in sorted(self.host.items()):
            path = self.write(self.source, name, data)
            executable = name == "engine/orbiter-production"
            path.chmod(0o755 if executable else 0o644)
            tree.update(name.encode() + b"\0" + bytes([executable]) + hashlib.sha256(data).digest())
            paths.setdefault(str(Path(name).parent), []).append(path.name)
        for name, data in self.addon.items():
            self.write(self.source, name, data)
        self.catalog = {
            "name": "Crew Dragon", "baseEntry": r"DIR Earth\BaseSpaceX CONTEXT SpaceX", "playerFiles": paths, "directorySha256": tree.hexdigest(),
            "engine": {"orbiter-production": hashlib.sha256(b"engine").hexdigest()},
            "initialConfig": "ACTIVE_MODULES\n  CrewDragonMFD\nEND_MODULES\n",
            "files": {name: hashlib.sha256(data).hexdigest() for name, data in self.addon.items()},
        }

    @staticmethod
    def write(root, name, data):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def test_setup_from_full_profile_selects_only_dragon_and_stock_files(self):
        personal = self.write(self.source, "Orbiter.cfg", b"private settings")
        unrelated = ("engine/NativeModules/Vessel/FalconHeavy/f9h.so", "resources/Scenarios/Starship/test.scn",
                     "user/Scenarios/saved.scn")
        for name in unrelated:
            self.write(self.source, name, b"other")
        installer.setup(self.target, self.catalog, self.source)
        for name in unrelated:
            self.assertFalse((self.target / name).exists())
        self.assertEqual((self.target / self.scene).read_bytes(), self.addon[self.scene])
        self.assertEqual((self.target / "Orbiter.cfg").read_text(), self.catalog["initialConfig"])
        self.assertEqual(personal.read_bytes(), b"private settings")
        self.assertEqual(json.loads((self.target / "Launchpad profile.json").read_text())["executable"],
                         "engine/orbiter-production")

    def test_setup_rejects_changed_host_data_and_vessel(self):
        for name in ("resources/Config/Earth.cfg", self.capsule):
            with self.subTest(name=name):
                path = self.source / name
                original = path.read_bytes()
                path.write_bytes(b"wrong build")
                with self.assertRaisesRegex(ValueError, "differs"):
                    installer.setup(self.target, self.catalog, self.source)
                self.assertFalse(self.target.exists())
                path.write_bytes(original)

    def test_install_into_stock_layout_then_verify_and_repair(self):
        host = self.write(self.target, "runtime/orbiter-production", b"other renderer")
        earth = self.write(self.target, "assets/Config/Earth.cfg", b"BEGIN_SURFBASE\r\nDIR Earth\\Base\r\nEND_SURFBASE\r\n")
        config = self.write(self.target, "user/Orbiter.cfg", b"existing settings")
        with self.assertRaisesRegex(ValueError, "matching OpenGL engine"):
            installer.install(self.target, "stock", self.catalog, self.source)
        self.assertFalse((self.target / "assets/Scenarios").exists())
        host.write_bytes(b"engine")
        installer.install(self.target, "stock", self.catalog, self.source)
        installed = self.target / self.scene.replace("resources/", "assets/", 1)
        installed.unlink()
        installer.install(self.target, "stock", self.catalog, self.source)
        installer.install(self.target, "stock", self.catalog, None)
        self.assertEqual(installed.read_bytes(), self.addon[self.scene])
        self.assertEqual((self.target / self.tile.replace("planet-archives/", "planets/")).read_bytes(), b"terrain")
        self.assertEqual(earth.read_bytes().count(self.catalog["baseEntry"].encode()), 1)
        self.assertEqual(config.read_bytes(), b"existing settings")
        installed.write_bytes(b"custom flight")
        with self.assertRaisesRegex(ValueError, "Existing file differs"):
            installer.install(self.target, "stock", self.catalog, self.source)
        self.assertEqual(installed.read_bytes(), b"custom flight")


if __name__ == "__main__":
    unittest.main()
