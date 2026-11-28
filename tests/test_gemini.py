import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "resources"))
import install_bundle as gemini


def checksum(data):
    return hashlib.sha256(data).hexdigest()


class GeminiTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.work = Path(work.name)
        self.root = self.work / "Orbiter"
        self.earth = b"BEGIN_SURFBASE\r\nDIR Earth\\Base\r\nEND_SURFBASE\r\n"
        self.docking = "resources/Scenarios/Gemini VIII - Native Flight/13 docking.scn"
        self.module = "engine/NativeModules/Vessel/GATV.so"
        self.files = {self.docking: b"Docked", self.module: b"Vessel"}
        self.engine = {"orbiter-production": b"Engine", "NativeModules/Graphics/OGLClient.so": b"OpenGL"}
        self.manifest = {"name": "Gemini VIII", "baseEntry": r"DIR Earth\BaseGemini CONTEXT Gemini",
                         "engine": {k: checksum(v) for k, v in self.engine.items()},
                         "files": {k: checksum(v) for k, v in self.files.items()}}
        self.profile = {"executable": "engine/run-orbiter", "assets": "resources"}
        entries = {**self.files, **{"engine/" + k: v for k, v in self.engine.items()},
                   "resources/Config/Earth.cfg": self.earth, "orbiter-profile.json": json.dumps(self.profile).encode(),
                   "Orbiter.cfg": b"Release defaults"}
        archive = io.BytesIO()
        with tarfile.open(fileobj=archive, mode="w") as tar:
            for name, content in entries.items():
                info = tarfile.TarInfo(gemini.BUNDLE + "/" + name)
                info.size = len(content)
                tar.addfile(info, io.BytesIO(content))
        self.archive = self.work / gemini.ARCHIVE
        self.archive.write_bytes(subprocess.run(["zstd", "-qc"], input=archive.getvalue(),
                                                capture_output=True, check=True).stdout)
        self.enterContext(patch.object(gemini, "ARCHIVE_HASH", gemini.digest(self.archive)))

    def write(self, name, content):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
        return path

    def stock_engine(self):
        for name, content in self.engine.items():
            self.write("runtime/" + name, content)
        return self.write("assets/Config/Earth.cfg", self.earth)

    def test_stock_install_preserves_repairs_and_merges(self):
        earth = self.stock_engine()
        save = self.write("user/Scenarios/My flight.scn", b"personal save")
        config = self.write("Orbiter.cfg", b"personal config")
        scenario = self.write(self.docking.replace("resources/", "assets/"), b"modified scenario")
        module = self.root / self.module.replace("engine/", "runtime/")
        with self.assertRaisesRegex(ValueError, "Existing file differs"):
            gemini.install(self.root, "stock", self.manifest, self.archive)
        self.assertEqual(scenario.read_bytes(), b"modified scenario")
        self.assertFalse(module.exists())
        scenario.unlink()
        gemini.install(self.root, "stock", self.manifest, self.archive)
        module.unlink()
        gemini.install(self.root, "stock", self.manifest, self.archive)
        gemini.install(self.root, "stock", self.manifest, None)  # No download to verify a complete install.
        self.assertEqual(earth.read_bytes(), self.earth.replace(b"DIR Earth", self.manifest["baseEntry"].encode() + b"\r\nDIR Earth"))
        self.assertEqual(save.read_bytes(), b"personal save")
        self.assertEqual(config.read_bytes(), b"personal config")
        self.assertEqual(scenario.read_bytes(), b"Docked")
        self.assertEqual(module.read_bytes(), b"Vessel")

    def test_setup_and_existing_bundle(self):
        gemini.setup(self.root, self.manifest, self.archive)
        self.assertEqual(json.loads((self.root / "orbiter-profile.json").read_bytes()), self.profile)
        profile = json.loads((self.root / "Launchpad profile.json").read_bytes())
        self.assertEqual(profile["executable"], "engine/orbiter-production")
        self.assertTrue((self.root / "user/Scenarios").is_dir())
        scenario = self.root / self.docking
        scenario.unlink()
        gemini.install(self.root, "bundle", self.manifest, self.archive)
        self.assertEqual(scenario.read_bytes(), b"Docked")
        with self.assertRaisesRegex(ValueError, "already exists"):
            gemini.setup(self.root, self.manifest, self.archive)

    def test_reject_incompatible_engine_or_payload_before_copy(self):
        earth = self.stock_engine()
        graphics = self.root / "runtime/NativeModules/Graphics/OGLClient.so"
        graphics.write_bytes(b"another engine")
        with self.assertRaisesRegex(ValueError, "matching OpenGL engine"):
            gemini.install(self.root, "stock", self.manifest, self.archive)
        graphics.write_bytes(self.engine["NativeModules/Graphics/OGLClient.so"])
        self.manifest["files"][self.module] = checksum(b"other vessel")
        with self.assertRaisesRegex(ValueError, "payload differs"):
            gemini.install(self.root, "stock", self.manifest, self.archive)
        self.assertEqual(earth.read_bytes(), self.earth)
        self.assertFalse((self.root / self.docking.replace("resources/", "assets/")).exists())

    def test_split_release_from_disk_and_download(self):
        data = self.archive.read_bytes()
        parts = (data[:127], data[127:])
        hashes = [(checksum(part), len(part)) for part in parts]
        first = self.work / (gemini.ARCHIVE + ".part01")
        gemini_url = gemini.URL + gemini.ARCHIVE
        with patch.object(gemini, "PARTS", hashes):
            for i, part in enumerate(parts, 1):
                first.with_suffix(f".part{i:02d}").write_bytes(part)
            with gemini.verified_archive(first, self.work) as stream:
                self.assertEqual(stream.read(), data)
            with patch.object(gemini, "urlopen", side_effect=[io.BytesIO(part) for part in parts]) as fetch:
                with gemini.verified_archive(None, self.work) as stream:
                    self.assertEqual(stream.read(), data)
                self.assertEqual([call.args[0] for call in fetch.call_args_list],
                                 [gemini_url + ".part01", gemini_url + ".part02"])
            first.with_suffix(".part02").write_bytes(b"truncated")
            with self.assertRaisesRegex(ValueError, "incorrect Gemini release part 2"):
                gemini.setup(self.root, self.manifest, first)
            self.assertFalse(self.root.exists())
        self.archive.write_bytes(b"different release")
        with self.assertRaisesRegex(ValueError, "release archive"):
            gemini.setup(self.root, self.manifest, self.archive)
        self.assertFalse(self.root.exists())


if __name__ == "__main__":
    unittest.main()
