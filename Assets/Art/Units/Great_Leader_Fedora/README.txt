Great Leader, fedora version (build 34 patches, 26 Dec 2026, made for Tigran's request
"real fedora and salt and pepper mustaches with nice glasses like button has")

Made from Art/Units/Marxist_Leader (the Marxist Political Theorist from the RFC Dawn of
Civilization Cross Overhaul mod; see the README there). That folder is left unchanged as the fallback.

Great_Leader_Fedora_FX.nif: a byte-for-byte copy of Great_Spy_Modern_FX.nif except the positions and
normals of the 38 hat vertices (indices 353-390 of the mesh "Great Spy Modern"). The top hat is
reshaped into a fedora: shorter tapered crown with a crease along the top and a pinched front, wider
brim turned down at the front and up at the back. Same vertex count, triangles, UVs, skin weights
and bones, so the stock Great Spy animations still fit.
Diplomat_256.dds: the same texture with only these 4x4 blocks re-encoded (DXT3, both mip levels):
hat felt charcoal grey with a black band (was black with a red band), moustache salt-and-pepper
grey (was dark), glasses frames dark tortoiseshell (were gold),
head hair salt-and-pepper grey (Tigran: "make his head hair salt and pepper also, to match mustashes"). Alpha is unchanged.
spy_128.dds and timebomb.dds are unchanged copies (the NIF names them next to itself).

In use since Tigran's "Switch to the fedora" (26 Dec 2026): ART_DEF_UNIT_PROPHET's NIF and SHADERNIF point to
Art/Units/Great_Leader_Fedora/Great_Leader_Fedora_FX.nif. Previews were rendered with a simple
software renderer, not the game; not tested in game.
