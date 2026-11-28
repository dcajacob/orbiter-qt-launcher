import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "resources"))
import install_nassp as nassp


class InstallTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        profile = {"executable": "runtime/orbiter-production", "modules": "runtime/NativeModules",
                   "assets": "assets", "data": "data"}
        (self.root / "Launchpad profile.json").write_text(json.dumps(profile))
        self.host = self.root / profile["executable"]
        self.host.parent.mkdir()
        self.host.write_bytes(b"engine")
        registry = self.root / nassp.REGISTRY
        registry.parent.mkdir(parents=True)
        registry.write_bytes(b"Existing.cfg\r\n")
        self.files = {name: name.encode() for name in nassp.AGC_FILES}
        self.files["assets/Scenarios/Apollo.scn"] = b"stock Apollo scenario"
        self.manifest = {"runtime": {profile["executable"]: nassp.digest(self.host)},
                         "files": {name: hashlib.sha256(data).hexdigest() for name, data in self.files.items()}}
        data = io.BytesIO()
        with zipfile.ZipFile(data, "w") as package:
            for name, content in self.files.items():
                package.writestr("payload/" + name, content)
            package.writestr("nassp.json", json.dumps(self.manifest))
        self.package = zipfile.ZipFile(data)
        self.addCleanup(self.package.close)

    def test_reject_unrecognized_manifest(self):
        with self.assertRaisesRegex(ValueError, "supported unified"):
            nassp.checked_manifest(self.package)

    def test_host_mismatch_before_install(self):
        self.host.write_bytes(b"other engine")
        with self.assertRaisesRegex(ValueError, "matching Orbiter runtime"):
            nassp.install(self.package, self.manifest, self.root, False)
        self.assertFalse((self.root / nassp.AGC_FILES[0]).exists())

    def test_preserve_conflict_and_retry(self):
        scenario = self.root / "assets/Scenarios/Apollo.scn"
        scenario.parent.mkdir()
        scenario.write_bytes(b"user copy")
        with self.assertRaisesRegex(ValueError, "Existing file differs"):
            nassp.install(self.package, self.manifest, self.root, False)
        self.assertEqual(scenario.read_bytes(), b"user copy")
        self.assertFalse((self.root / nassp.AGC_FILES[0]).exists())
        scenario.rename(scenario.with_suffix(".backup"))
        nassp.install(self.package, self.manifest, self.root, False)
        (self.root / nassp.AGC_FILES[0]).unlink()
        nassp.install(self.package, self.manifest, self.root, False)
        nassp.install(self.package, self.manifest, self.root, True)
        self.assertEqual((self.root / nassp.REGISTRY).read_bytes(), b"Existing.cfg\r\n" + nassp.AGC_ENTRY + b"\r\n")
        self.assertEqual(scenario.with_suffix(".backup").read_bytes(), b"user copy")


if __name__ == "__main__":
    unittest.main()
