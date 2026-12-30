=======================================
WWII in the Pacific+
=======================================

Credits
- Gaius Octavius: original author of "World War II in the Pacific" (his readme follows below)
- Tigranes: lead developer of WWII in the Pacific+, rules, maps and testing
- Claude (Anthropic's AI): co-developer; new rules, the rebuilt game DLL and its cloud build
- Dale: author of Dale's Combat Mod (DCM). DCM 2.6 is the base of the new DLL, and its air bombing missions and ranged bombardment are Dale's work
- Chuggi: Asian Worker (Modern) model, used for Chinese, Thai and Korean workers (build 12)
- CrossRFC: Morale Directorate building model (east_admiralty), from his Dawn of Civilization Cross Overhaul mod (build 30)
- RFC Dawn of Civilization Cross Overhaul (CrossRFC's mod): the Marxist Political Theorist model, used for the Great Leader of every nation but India (build 34; reshaped here with a fedora, salt-and-pepper moustache and dark glasses). The mod's credits do not name the model's maker
- World War II - 1939 mod: models, animations and buttons of the generic Light, Medium and Heavy Tank, the Chi-Nu, Ha-Go, T-34-85 and Pershing, the Bofors Flak and the bunker Fort (build 32), and of France's Foreign Legion and Char B1 bis, the animations and button of its Panhard 178B, and the animations of its ARL 44 (build 34) Build 35: the models of the School (its city hall), the Stadium, the Harbor (its modern harbor) and the Department Store, and the Stadium, Harbor and Department Store buttons.
- dailidgleb: "Panhard AMD 178 (47mm gun) Low Poly Armored Car" 3D model (https://sketchfab.com/3d-models/panhard-amd-178-47mm-gun-low-poly-armored-car-b469d13133c2419c9827588c9bd89546), licensed under CC BY 4.0 (http://creativecommons.org/licenses/by/4.0/); converted, repainted and used for the French Panhard 178B (build 34)
- kiwitt: the intro movie of his scenario The Road to War, reworked into the victory movie with the Pacific War+ title (build 34); lettering in the movie drawn with the fonts Tenor Sans and Cormorant Garamond (SIL Open Font License)
- Bcxfu75k (Wikimedia Commons): noise-removed version of Emperor Hirohito's 1945 surrender broadcast (original file: https://commons.wikimedia.org/wiki/File:Imperial_Rescript_on_the_Termination_of_the_War.ogg), CC BY-SA 4.0 (https://creativecommons.org/licenses/by-sa/4.0/); one passage cut, levelled and mixed into the victory movie's soundtrack, which is shared under the same licence (build 34)
- Kathy and merijn_v1: Channel Tunnel model (Kathy's original, improved by merijn_v1), via Leoreth's Dawn of Civilization; used for the Tunnel Complex (build 30)
- Leoreth: Dawn of Civilization, the source of the rubber resource art, the Channel Tunnel model, the plague effect files (whose original author DoC does not name; their node names point to Fall from Heaven II) and the unit upgrade rule (builds 13 and 30)
- Savy: Ko-hyoteki midget submarine 3D model (CC BY 4.0), drawn for the midget submarine button (build 26)

See "Complete List of New Features.txt" for everything that differs from standard BtS 3.19.


=======================================
World War II in the Pacific
Public Beta 2 for Beyond the Sword 3.19
=======================================


================
Mod Description:
================

This scenario is a simulation of the Pacific theatre of World War II for Civilization 4: Beyond 
the Sword 3.19. Originally a limited conversion of the Civ 3 Conquest, it has been revised and expanded 
throughout the past four years to include many new custom units, technologies, special events, 
and other rule changes aimed at enhancing realism and strategic depth.

The game begins in December 1941 with the Japanese surprise attacks on Pearl Harbor, the Philippines, 
the Dutch East Indies, and Malaya; it ends in January 1950 after 194 turns of two weeks. 
Starting orders of battle are historical.

Victory is achieved through a point-based objective system: the team controlling the most objective cities 
(listed  below) in January 1950 is declared the winner. If either team manages to take all 20 objectives before that 
time, it will win a conquest victory.

Unlike most other WWII scenarios out there, this one is intended for MP. It's probably best suited 
for PBEM due to the number of units, but can be quite enjoyable in hotseat or LAN if you have time for multiple 
sessions. I do not recommend single-player mode due to the AI's well known incompetence with all things naval.


=============
Installation:
=============

Extract the contents of the zip file to C:\Program Files\Firaxis Games\Sid Meier's Civilization 4\Beyond 
the Sword\Mods\ (or wherever you installed BTS). It is not recommended that you use the My Documents path, 
as sometimes suggested, since this can cause loading problems.

After installing, simply load the mod using the option from the main menu as you would with any other mod. 
The scenario should appear first in the list of maps after you select "Play a Scenario."


==================================
Summary of Important Rule Changes:
==================================

Veterans of the old WWII in the Pacific will find that much has changed in the new version.

The air combat system has been overhauled to model the carrier-to-carrier naval battles and strategic bombing 
raids of the Pacific War. Naval aircraft will target enemy carriers first when running air strikes on sea 
plots to eliminate opposing air power, and there is a distinction between land- and carrier-based aircraft. 
This means you cannot (for instance) base P-38s on CVs anymore. Finally, bombers can destroy city buildings, 
sink ships in port, and damage city production, courtesy of Dale's Combat Mod.

Most units are restricted in terms of where and how they can be built. Infantry require your civilization's 
national manpower, which is present only in your homeland, and tanks and aircraft need special factories. 
You will now have to raise armies at home and ship them overseas instead of rushing new units with gold 
in conquered territories.

Capital ships take a long time to build and cannot be replaced as easily as they can in normal BTS. 
Not only is this much more realistic in terms of production, it forces players to think carefully about where 
and when to deploy battleships or carriers.

Any transports conducting an amphibious assault or landing troops on an empty tile lose all movement points
for that turn. This simulates the time needed to get men and equipment ashore in the face of enemy fire without
proper dock facilities. The penalty does not apply to ships that unload cargo in a friendly port.

All damaged ships must return to port to make repairs.


==================================
The Magic Event and U.S. Carriers:
==================================

This event has the potential to cause some confusion among first-time players and some explanation is necessary.

One of the critical Allied assets in the early phase of the war was intelligence, particularly the breaking of the 
JN-25 codes. This gave the Americans the timing and a virtually complete orbat of the Midway operation, which 
led directly to the ambush and destruction of 4 Japanese carriers, turning the war's tide. However, it is not 
possible to simulate this with the existing espionage system, and testing has revealed that it is very difficult 
to inflict significant damage to the Kido Butai in the first six months, even with additional carriers and a bit 
of luck. The Magic event fixes this.

Sometime between March and June 1942, U.S. cryptologists will break into JN-25, triggering the "Magic" event. 
Magic reveals the location of a Japanese carrier force and provides USN carrier groups with the surprise promotion, 
a one-time boost to their offensive power. After the planes run any combat mission the promotion disappears. 
(Save them for the right opportunity.)

With Magic, the Americans now have a fighting chance to draw the Japanese into a trap and eliminate the bulk of 
their air power in one blow, as actually happened.


===========
Objectives:
===========

There are 20 cities on the map marked as objectives. Controlling them largely determines who wins and 
loses the war:

Calcutta, Rangoon, Singapore, Chungking, Batavia, Peking, Nanking, Manila, Shanghai, Okinawa, Tokyo, 
Iwo Jima, Saipan, Port Moresby, Sydney, Guadalcanal, Kwajalein, Midway, Pearl Harbor, and San Francisco.


=============
Unique Units:
=============

Carrier Planes:
A6M2 'Zero', A6M5 'Zero', B5N2 'Kate', B6N 'Jill', D3A1 'Val', D4Y 'Judy', F4F Wildcat, F4U Corsair, 
Fairey Swordfish, SB2C Helldiver, SBD Dauntless, TBD Devastator, TBF Avenger, Supermarine Seafire,
F2A Buffalo, A5M 'Claude', Fairey Fulmar

Bombers:
Avro Lancaster, Bristol Blenheim, B-17 Flying Fortress, B-25 Mitchell, B-29 Superfortress, G4M 'Betty', 
G8N 'Rita', Ki-21 'Sally', Vickers Wellington

Land Fighters:
Ki-43 'Oscar', Ki-61 'Tony', Ki-84 'Frank', Hawker Hurricane, Hawker Tempest, P-38 Lightning, P-40 Warhawk, 
P-47 Thunderbolt, Supermarine Spitfire, Ki-27 'Nate', P-36 Hawk

Carrier Classes:
Audacious, Essex, Illustrious, Implacable, Midway, Shokaku, Soryu, Unryu, Yorktown

Battleship Classes:
Yamato, Iowa, King George V, Kongo, Nagato, Pennsylvania, Queen Elizabeth, South Dakota, Vanguard

Tanks:
M3 Stuart, M4 Sherman, M26 Pershing, Matilda II, Type 3, Type 95, Type 97

Infantry:
American, Australian, British, Chinese, Indian, Japanese (3 models of each)


================
Scripted Events:
================

The Aftermath of Pearl Harbor
Australian Divisions Recalled
USS Hornet / Doolittle Raid
"Magic" Decrypts
Battle of Midway Quest
Battle of Guadalcanal Quest
The Indian National Army
Quit India Movement
Bengal Famine of 1943
Return to the Philippines Quest
Japanese Divine Wind
Operation August Storm
Japanese Surrender Negotiations
Many other small reinforcement events (and a few surprises!)

A note on reinforcements: I have included all fleet carriers and battleships built by the United States
after 1941 to reflect America's industrial advantage over Japan. Otherwise, it is nearly impossible to build
all the ships that the United States actually built in addition to infantry, tanks and planes. However, I have 
limited the smaller reinforcements (cruisers, light carriers etc.) to ships that were already built or were 
under construction at the time of the attack on Pearl Harbor.


==========
Known Bugs
==========

There is a graphical glitch with the Atomic Bomb unit that causes the game to crash on some systems 
whenever a nuclear strike is ordered. This only occurs with the custom atom bomb drop animation, not the 
actual nuclear mission, so by default the nuclear bomber art is the regular B-29. Unfortunately, this means 
there is no mushroom cloud effect when you launch an atom bomb, but it is purely aesthetic and has no 
other impact on the game.

Update (build 32, Tigranes): the animation is repaired and switched on again, not yet tested in the game.
See "Mushroom cloud for the Atomic Bomb" in "Complete List of New Features.txt", also for the way back.


=======
Contact
=======

If you have any questions or comments, please visit the thread at CFC:
http://forums.civfanatics.com/showthread.php?t=222733

Feedback on game balance is especially appreciated.


========================
Credits & Special Thanks
========================

GeneralMatt
dutchking
asioasioasio
Snake_B (PBY Catalina and Short Sunderland models; the Sunderland is the base of the H8K Emily)
Dale
Snafusmith
Wolfshanze
nautil
GarretSidzaka
The Coyote
Chuggi
KrugerPritz
Walter Hawkwood
Nuvoloblu
ArdRaeiss
bmarnz
Shqype
snipperrabbit
fk2006
SirLamphead
Leoreth (rubber resource art from Dawn of Civilization)
The Hearts of Iron 2 CORE Project
The Pacific War Online Encyclopedia by Kent G. Budge
WWII Orders of Battle by Dr. Leo Niehorster
Civ 4 Desert War and Road to War teams
seZereth (flame spray effect) and AlazkanAssassin (flamethrower unit and sound fix), CivFanatics flamethrower thread: Zippo flame tank, build 28
Jarmrik (LVT(A)-1 and Type 3 Ka-Chi amphibious tank models), CivFanatics: 1945 marines, build 28


======================
Changelog from Beta #1
======================

Updated starting orbats
Added new American UU's: Liberty Ship, P-36 Hawk
Added new British UU's: Seafire, Fulmar
Added new Japanese UU's: A5M 'Claude', Ki-27 'Nate', D4Y 'Judy'
Added new British, American, Dutch UU: F2A Buffalo
Added new Soviet UU's: Pe-2, BT-7, T-34, Yak-9, La-7
Added new Chinese UB: Training Grounds
Added new building: Fortifications
Added new national wonder: Synthetic Oil Plant
Adjusted starting city sizes to reflect historical populations
Reduced transport capacity to 1 to reflect logistical constraints on amphibious operations
Unit cost tweaks
Added new UI and unit art
Updated reinforcement events to include previously missed carriers and cruisers
Added cities: Weipa, Broken Hill, Reno, Paramushiro, Matsuwa, Bora Bora, Marcus, Johnston, Espiritu Santo, Canton Is., Addu, Makassar
Tweaks to starting city buildings
Changed some hill terrain in New Guinea and Burma to impassable mountains
Infantry draft cost, population threshold lowered
British carriers now suffer 50% less damage from air attacks (they had armored flight decks)
Removed C3C-style skip first turn code for Britain and America
Transports now end their turn when disembarking land units
Ships must now return to port to repair damage
Reduced random chance to sink ships in DCM bombing missions
Added Surprise promotion for Japan's first turn to increase damage inflicted
Added "Magic" event, giving the Americans a chance to ambush the Kido Butai
Added China Lend-Lease event
Added German U-boats event
Added Japanese ship commissioning and carrier conversion events
Added Radar promotion
Added Rubber resource
Reduced Flak range to 1 tile (its own tile: Flak shoots only at planes that strike or bomb the tile it stands on)
Tweaked espionage mission costs
Changed locations of oil and rubber plots to actual 1941 locations
Added Nuclear Fuel resource, Nuclear Reactor national wonder
Changed Atomic Bombs to require enriched Nuclear Fuel instead of raw uranium
Rebalanced effects of The Kremlin, Shwedagon Paya
Ships can no longer enter fort tiles (exploit)
Switched Sally and Betty bombers in the tech tree
Increased evasion chance of torpedo and dive bombers
Submarines now do flank attacks against carriers and transports
Kawasaki no longer provides free oil
Removed an exploit where planes could conduct port strikes without first doing a recon of the target

Event photos (WWII in the Pacific+): Naval Base Ulithi - "Murderers' Row", US Navy photo 80-G-294131, National Archives, public domain. Fortress Rabaul - Zeros at a Rabaul airfield, 1942, Japanese wartime photo, public domain.
Event photos (build 26): Shinano - sea trials, 11 November 1944, photo by Hiroshi Arakawa, Kure Maritime History Science Museum (Yamato Museum) PG070856, public domain in Japan. Midget submarine raids - HA-19 aground off Oahu, U.S. Naval History and Heritage Command NH 91331; midget submarine raised from Sydney Harbour, June 1942, photo by R. N. Keam; HMS Ramillies off Diego Suarez, Imperial War Museum A 8858. All public domain. The Ko-hyoteki button uses the same HA-19 photo.
Event photo (build 34): America Sues for Peace - General Douglas MacArthur addressing 50,000 people at Soldier Field, Chicago, 25 April 1951, U.S. Information Agency, National Archives 306-PS-51(6988) (Wikimedia Commons: "Douglas MacArthur speaking at Soldier Field HD-SN-99-03036.JPEG"), public domain.
Flying Thunder and Armored Truck (build 36): models, skins and buttons made for this mod by Tigranes and Claude, on the skeletons of the 1939 mod's 152 mm gun and M3 halftrack. The two gunners are the mod's own Chinese Infantry in new poses.
