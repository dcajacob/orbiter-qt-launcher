import json
from pathlib import Path
import unittest


RESOURCES = Path(__file__).resolve().parents[1] / "resources"


def catalog(name):
    return json.loads((RESOURCES / name).read_text())


class Falcon9CatalogTest(unittest.TestCase):
    def test_standalone_flight_uses_only_falcon_vessels(self):
        mission = catalog("falcon9_release.json")
        files = mission["files"]
        vessel_root = "engine/NativeModules/Vessel/"
        self.assertEqual({name.removeprefix(vessel_root).split("/")[0]
                          for name in files if name.startswith(vessel_root)}, {"Falcon9R_V12"})
        for module in ("f9_v12", "og2", "f9_v12_stg1", "landpad", "slc40r", "f9_v12_fair_nopara"):
            self.assertIn(vessel_root + "Falcon9R_V12/" + module + ".so", files)
        self.assertIn("resources/Scenarios/SpaceX Verified Flights/Falcon 9/02 OG2 parking orbit.scn", files)
        self.assertNotIn("CrewDragonMFD", mission["initialConfig"])

    def test_shared_files_can_be_installed_in_either_order(self):
        falcon = catalog("falcon9_release.json")["files"]
        dragon = catalog("crew_dragon_release.json")["files"]
        shared = falcon.keys() & dragon.keys()
        self.assertIn("resources/Config/Earth/BaseSpaceX/Canaveral.cfg", shared)
        tiles = [name for name in falcon if name.startswith("planet-archives/")]
        self.assertTrue(tiles)
        for tile in tiles:
            self.assertIn(tile, shared)
            self.assertEqual(falcon[tile], falcon[tile.replace("planet-archives/", "resources/", 1)])
        for name in shared:
            self.assertEqual(falcon[name], dragon[name], name)

        # The stock tree fingerprint is computed over files outside each mission payload.
        player = catalog("spacex_player.json")["playerFiles"]
        stock = {str(Path(folder) / name) for folder, names in player.items() for name in names}
        self.assertFalse(stock.intersection(falcon))
        self.assertFalse(stock.intersection(dragon))


if __name__ == "__main__":
    unittest.main()
