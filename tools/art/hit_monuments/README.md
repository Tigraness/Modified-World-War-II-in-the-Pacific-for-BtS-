# Hit Movies and Hit Singles map art (build 35)

Beyond the Sword gives Hit Movies (`BONUS_MOVIES`) and Hit Singles (`BONUS_MUSIC`) the wheat model, because they are
not meant to be on the map. These are small gilded monuments on a granite plinth: a 1930s film camera on a tripod and a
1930s broadcast microphone. Original work for this mod.

    python3 monuments.py out      # hit_movies.nif, hit_singles.nif, hit_monuments.dds (256 x 128, DXT1)

The NIFs reuse the static node tree of `Assets/Art/Terrain/Resources/Rubber/silk.nif` (one unskinned mesh under
`MD NonAccum`, no animation). Art scale 1.5 in `CIV4ArtDefines_Bonus.xml`. Needs PyFFI 2.2.3, numpy, Pillow.
