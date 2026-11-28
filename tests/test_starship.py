import json
from pathlib import Path
import unittest


RESOURCES = Path(__file__).resolve().parents[1] / "resources"


def catalog(name):
    return json.loads((RESOURCES / name).read_text())


class StarshipCatalogTest(unittest.TestCase):
    def test_boca_chica_flight_is_self_contained(self):
        mission = catalog("spacex_player.json") | catalog("starship_release.json")
        files = mission["files"]
        self.assertEqual(mission["baseEntry"], r"DIR Earth\Base")
        self.assertNotIn("CrewDragonMFD", mission["initialConfig"])
        self.assertIn("resources/Scenarios/SpaceX Showcase/Starship - Boca Chica.scn", files)
        vessel_root = "engine/NativeModules/Vessel/"
        modules = {name.removeprefix(vessel_root) for name in files if name.startswith(vessel_root)}
        self.assertEqual({name.partition("/")[0] for name in modules}, {"spacex_starship"})
        for module in ("starship", "booster", "bc_pad", "bc_tower", "landingpad"):
            self.assertIn("spacex_starship/" + module + ".so", modules)
        for name in ("Config/Earth/Base/BocaChica.cfg", "Config/Earth/Base/BocaChica_LZ2.cfg",
                     "Meshes/spacex_starship/ss_upper.msh", "Meshes/spacex_starship/bc_tower.msh",
                     "Meshes/spacex_starship/bc_pad.msh", "Meshes/boca_chica_base/bc_tankfarm.msh"):
            self.assertIn("resources/" + name, files)

    def test_package_contains_matching_boca_chica_planet_tiles(self):
        files = catalog("starship_release.json")["files"]
        prefix = "Textures/Earth/Surf/"
        tiles = {path.removeprefix("planet-archives/"): checksum for path, checksum in files.items()
                 if path.startswith("planet-archives/")}
        self.assertEqual(len(tiles), 86)
        self.assertEqual(tiles, {path.removeprefix("resources/"): checksum for path, checksum in files.items()
                                 if path.startswith("resources/" + prefix)})

    def test_can_share_an_installation_with_the_other_spacex_vehicles(self):
        starship = catalog("starship_release.json")["files"]
        player = catalog("spacex_player.json")["playerFiles"]
        stock = {str(Path(folder) / name) for folder, names in player.items() for name in names}
        self.assertFalse(stock.intersection(starship))
        for other in ("crew_dragon_release.json", "falcon9_release.json", "falcon_heavy_release.json"):
            files = catalog(other)["files"]
            for name in starship.keys() & files.keys():
                self.assertEqual(starship[name], files[name], name)


if __name__ == "__main__":
    unittest.main()
