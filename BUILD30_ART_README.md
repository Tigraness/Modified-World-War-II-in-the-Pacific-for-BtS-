# Build 30 art (branch claude/build30-art)

Art only, ready for the build 30 session to wire up: no XML, Python or DLL changes on this branch.
Nothing here has been loaded in the game yet.

## Tunnel Complex (building)
- Assets/Art/Structures/Buildings/TunnelComplex/TunnelComplex.nif - model, 872 triangles, no animation
- Assets/Art/Structures/Buildings/TunnelComplex/Levee_DIFF.dds - texture
- Assets/Art/Structures/Buildings/TunnelComplex/Tunnel_Stone03_DIFF.dds - texture
- Assets/Art/Interface/Buttons/Buildings/TunnelComplex.dds - button (64x64 DXT3)
- Intended art define: ART_DEF_BUILDING_TUNNEL_COMPLEX in Assets/XML/Art/CIV4ArtDefines_Building.xml.
  The build action of the Fukkaku Garrison shows this same button (construct actions use the building's button).
- Credits: model is the Channel Tunnel wonder from Leoreth's Dawn of Civilization; original model by Kathy,
  improved by merijn_v1; rail meshes removed for this mod. No reuse terms were posted by either author.
  Button photo: "Silhouetted against the entrance to one of the caves that honeycomb the Okinawa hills",
  USMC, circa June 1945, NARA 532558 (127-N-123169), public domain.

Suggested entry (fScale 0.10 is about 125 x 106 units, a bit larger than the Pillbox; DoC used 0.15):

```xml
<BuildingArtInfo>
	<Type>ART_DEF_BUILDING_TUNNEL_COMPLEX</Type>
	<LSystem>LSYSTEM_1x1</LSystem>
	<bAnimated>0</bAnimated>
	<fScale>0.10</fScale>
	<fInterfaceScale>1.0</fInterfaceScale>
	<NIF>Art/Structures/Buildings/TunnelComplex/TunnelComplex.nif</NIF>
	<KFM/>
	<Button>Art/Interface/Buttons/Buildings/TunnelComplex.dds</Button>
</BuildingArtInfo>
```

## German transport (unit)
- Assets/Art/Units/Germany/GermanTransport/GermanTransport.nif, GermanTransport_FX.nif - copies of the Liberty ship
  NIFs; only the texture name differs
- Assets/Art/Units/Germany/GermanTransport/GermanTransport.kfm and GermanTransport_MD_*.kf - the Liberty ship
  animations, renamed
- Assets/Art/Units/Germany/GermanTransport/GermanTransport.dds - texture, 512 px, DXT3 with full mipmaps:
  red-field Balkenkreuz flags on the four hatch covers and both hull sides
- Assets/Art/Interface/Buttons/Units/GermanTransport.dds - button (64x64 DXT3, 7 mipmaps): Liberty ship button with
  the flag. Placeholder until a stock Transport-based button is made.
- Intended art define: ART_DEF_UNIT_GERMAN_TRANSPORT in Assets/XML/Art/CIV4ArtDefines_Unit.xml
  (copied from ART_DEF_UNIT_LIBERTY_SHIP with the new paths).
- Same polygon count as the Liberty ship.

```xml
<UnitArtInfo>
			<Type>ART_DEF_UNIT_GERMAN_TRANSPORT</Type>
			<Button>Art/Interface/Buttons/Units/GermanTransport.dds</Button>
			<fScale>0.72</fScale>
			<fInterfaceScale>1.3</fInterfaceScale>
			<bActAsLand>0</bActAsLand>
			<bActAsAir>0</bActAsAir>
			<NIF>Art/Units/Germany/GermanTransport/GermanTransport.nif</NIF>
			<KFM>Art/Units/Germany/GermanTransport/GermanTransport.kfm</KFM>
			<SHADERNIF>Art/Units/Germany/GermanTransport/GermanTransport_FX.nif</SHADERNIF>
			<ShadowDef>
				<ShadowNIF>Art/Units/01_UnitShadows/TransportShadow.nif</ShadowNIF>
				<ShadowAttachNode>BIP Pelvis</ShadowAttachNode>
				<fShadowScale>1.0</fShadowScale>
			</ShadowDef>
			<iDamageStates>4</iDamageStates>
			<TrailDefinition>
				<Texture>Art/Shared/water_ship_wake.dds</Texture>
				<fWidth>1</fWidth>
				<fLength>180.0</fLength>
				<fTaper>1</fTaper>
				<fFadeStartTime>.2</fFadeStartTime>
				<fFadeFalloff>0.35</fFadeFalloff>
			</TrailDefinition>
			<fBattleDistance>0.35</fBattleDistance>
			<fRangedDeathTime>0.31</fRangedDeathTime>
			<bSmoothMove>1</bSmoothMove>
			<fAngleInterpRate>720.0</fAngleInterpRate>
			<fBankRate>.2</fBankRate>
			<fExchangeAngle>25.0</fExchangeAngle>
			<bActAsRanged>0</bActAsRanged>
			<TrainSound>AS2D_UNIT_BUILD_UNIT</TrainSound>
			<AudioRunSounds>
				<AudioRunTypeLoop>LOOPSTEP_TRANSPORT</AudioRunTypeLoop>
				<AudioRunTypeEnd>ENDSTEP_TRANSPORT</AudioRunTypeEnd>
			</AudioRunSounds>
			<SelectionSound>AS3D_UN_TRANSPORT_FORT</SelectionSound>
			<ActionSound>AS3D_UN_TRANSPORT_FORT</ActionSound>
		</UnitArtInfo>
```

## Plague (Biological Weapons Program, build 30 item 5)
Wired in build 30: PROJECT_PLAGUE and the hidden BUILDING_PLAGUE use this art (rules in CvGameCoreDLL/CvWW2Plague.cpp).
- Assets/Art/Structures/Buildings/Plague/Plague.NIF with grystrkcyl.tga, gryghostcyl.tga, lgskull2.dds - the skull
  over an infected city: two camera-facing discs with scrolling textures, additive glow (very light: 2 meshes,
  no particles). Art define ART_DEF_BUILDING_PLAGUE is in CIV4ArtDefines_Building.xml (DoC's scale: LSYSTEM_2x2,
  fScale 7, fInterfaceScale 0.07). Give the hidden BUILDING_PLAGUE that ArtDefineTag and the skull shows over the city.
- Assets/Art/Interface/Buttons/Buildings/Plague.dds - button (64x64 DXT3, 7 mipmaps): a big yellow biohazard sign in
  the center on a daylight sky with white clouds like the B-29 nuke bomber's button (his pick, Dec 20; was a dark green glow), with DoC's skull (lgskull2.dds) small in each corner (his pick). Use it for the project's
  <Button> and for BUILDING_PLAGUE. The biohazard sign is Wikimedia Commons "Biohazard symbol.svg" (public domain),
  recoloured yellow.
- Sound: AS2D_PLAGUE is already defined in Audio2DScripts.xml (SND_PLAGUE -> Sounds/Plague); the file is not in this
  repo, so it comes from the base game. Check it plays on the PC.
- Credits: Leoreth's Dawn of Civilization (Plague setup and these files). The NIF's node names (towerofnecromancy,
  corpselight_redskull) point to Fall from Heaven II effects as the original source; DoC's credits do not name the
  author.
