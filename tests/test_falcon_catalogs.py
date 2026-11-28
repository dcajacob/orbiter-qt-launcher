from itertools import combinations
import json
from pathlib import Path
import unittest


RESOURCES = Path(__file__).resolve().parents[1] / "resources"


def catalog(name):
    return json.loads((RESOURCES / name).read_text())


def mission(name):
    return catalog("spacex_player.json") | catalog(name)


class FalconCatalogTest(unittest.TestCase):
    def test_standalone_flight_uses_only_falcon_vessels(self):
        falcon9 = mission("falcon9_release.json")
        files = falcon9["files"]
        vessel_root = "engine/NativeModules/Vessel/"
        self.assertEqual({name.removeprefix(vessel_root).split("/")[0]
                          for name in files if name.startswith(vessel_root)}, {"Falcon9R_V12"})
        for module in ("f9_v12", "og2", "f9_v12_stg1", "landpad", "slc40r", "f9_v12_fair_nopara"):
            self.assertIn(vessel_root + "Falcon9R_V12/" + module + ".so", files)
        self.assertIn("resources/Scenarios/SpaceX Verified Flights/Falcon 9/02 OG2 parking orbit.scn", files)
        self.assertNotIn("CrewDragonMFD", falcon9["initialConfig"])

    def test_roadster_flight_includes_vehicle_and_payload(self):
        heavy = mission("falcon_heavy_release.json")
        files = heavy["files"]
        self.assertIn("resources/Scenarios/SpaceX Showcase/Falcon Heavy - Roadster.scn", files)
        vessel_root = "engine/NativeModules/Vessel/"
        self.assertEqual({name.removeprefix(vessel_root).split("/")[0]
                          for name in files if name.startswith(vessel_root)}, {"FalconHeavy"})
        for module in ("f9h", "lc39a_strongback_h", "landpad", "barge", "f9h_stg1_port",
                       "f9h_stg1_starboard", "f9h_stg1_centre"):
            self.assertIn(vessel_root + "FalconHeavy/" + module + ".so", files)
        for name in ("Config/Vessels/tesla_roadster/f9h.cfg", "Config/Vessels/tesla_roadster/tesla_roadster.cfg",
                     "Meshes/tesla_roadster/roadster_adaptor.msh", "Meshes/tesla_roadster/tesla_roadster.msh"):
            self.assertIn("resources/" + name, files)
        self.assertNotIn("CrewDragonMFD", heavy["initialConfig"])
        self.assertIn("CrewDragonMFD", mission("crew_dragon_release.json")["initialConfig"])

    def test_shared_files_can_be_installed_in_any_order(self):
        releases = [mission(name)["files"] for name in
                    ("falcon9_release.json", "falcon_heavy_release.json", "crew_dragon_release.json")]
        player = catalog("spacex_player.json")["playerFiles"]
        stock = {str(Path(folder) / name) for folder, names in player.items() for name in names}
        for files in releases:
            self.assertFalse(stock.intersection(files))
            tiles = {name for name in files if name.startswith("planet-archives/")}
            self.assertTrue(tiles)
            for tile in tiles:
                self.assertEqual(files[tile], files[tile.replace("planet-archives/", "resources/", 1)])
        for left, right in combinations(releases, 2):
            shared = left.keys() & right.keys()
            self.assertIn("resources/Config/Earth/BaseSpaceX/Canaveral.cfg", shared)
            for tile in (name for name in left if name.startswith("planet-archives/")):
                self.assertIn(tile, shared)
            for name in shared:
                self.assertEqual(left[name], right[name], name)


if __name__ == "__main__":
    unittest.main()
