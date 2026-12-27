# Air Transport building model (build 35)

Makes the Air Transport model from scratch: a small WWII cargo airfield with two twin-engine transports of the
C-47 Skytrain / DC-3 kind (one rolling on the concrete runway, one parked at the hangar with its cargo door open), an
arched hangar, a control tower, a windsock, crates and fuel drums. No national markings: the DC-3 flew for the
Allies as the C-47 and for Japan as the licence-built Showa / Nakajima L2D. Original work for this mod.

    cd tools/art/air_transport
    python3 at_nif.py C ../../../Assets/Art/Structures/Buildings/AirTransport    # air_transport.nif, air_transport.dds
    python3 previews.py A B C                                                     # quick renders
    python3 sheet.py                                                              # option sheet (needs out_A, out_B, out_C)

Needs PyFFI 2.2.3, numpy and Pillow. Variants A (one plane) and B (steel-mat strip, truck, tent) were not chosen.

- The NIF copies the node tree of the mod's Airbase model (`Assets/Art/Structures/Buildings/airbase/Airbase.nif`):
  a static Scene Root with two plain NiTriShapes, no animation. `Airfield` (planes, hangar, tower, cargo) is opaque;
  `Ground` (field, runway, aprons, baked shadows) is alpha blended, with a soft edge and grass that lets a little of
  the map's own ground through.
- Same size as the Airbase model (about 148 x 74 units), so the art define keeps LSYSTEM_3x2 and fScale 2.64.
- 1,927 triangles and one 512 x 512 DXT3 texture: top half the ground seen from above, bottom half material patches.
- Axes: x along the runway, -y towards the camera, z up. Sun from the front right, as the game lights buildings.
