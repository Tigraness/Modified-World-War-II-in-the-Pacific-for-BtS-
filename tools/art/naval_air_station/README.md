# Naval Air Station island (build 35)

Makes the Naval Air Station model from scratch: a flat island in the style of Ford Island, Pearl Harbor, with a concrete
runway, hangars, barracks, fuel tanks, piers, trees and a shallow-water rim. Original work for this mod.

    cd tools/art/naval_air_station
    python3 nas_nif.py A        # writes out_A/: naval_air_station.nif, naval_air_station_fx.nif, the two textures, the damage decal
    python3 button.py           # button_A.png (64 px), saved as naval_air_station.dds with ../ddswrite.py
    python3 sheet.py            # preview sheets

Needs PyFFI 2.2.3, numpy, scipy and Pillow. Variant B (the old carrier deck as the runway) was not chosen.

- The NIFs are copies of the carrier `Art/Units/Russia/WW2CV/p71.nif` with the same node tree, so `Carrier.kfm` and the
  effect nodes still work; the carrier mesh is replaced by the island, skinned to `DUMMY_Carrier_Hull` with the carrier's
  own skin data. (The first version was an unskinned shape under `Carrier_Model` and did not show in the game.)
- 1,971 triangles, one 512 x 512 DXT1 texture with no alpha (Civ4 shows the owner's colour where a unit texture is see-through) (top half: the island seen from above with baked shadows; bottom half: wall
  patches), a 128 px gloss map and a copy of the carrier's damage decal.
- `orient()` swaps x and y because a new unit faces south: the island lies across the screen, trees on the left.
