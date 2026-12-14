# Build 28 bundle list (started Dec 14 2026)

## 1. Counter-battery fire for ranged land units (his message 12:14Z Dec 14, verbatim)
"for the build 28 the first item will be introducing antibattery action for ranged land units like Artillery and Mobile Artillery (NOT Garrisons) . One of the most lamented flaws of stock game was suicide siege weapons -- to attack or gain XP they had to be basically sacrifices against defenders hoping withdrawal chance will save them and cause colleterial damage. We have range bombard now, much more realistic representation for 1940s siege weapons. but artillery can still attack the stack and very often it loses. I propose revolutionary change: attacking a stack will not result in antibattery action if enemy has no artillery unit in the stack. If not -- no action is allowed . If yes -- attacker picks a random land based range bombard target and some kind of combat plays out -- one on one. Collateral damage is now only during range bombard and range bombard units get exempt from that. Only dedicated antibattery action can destroy enemy artillery unit with some damage and XP for the winner artillery. Drill becomes very important now. This may stop artillery from capturing city -- so be it. And we need to reduce the effectiveness of range bombard across the board. Do not change anything about Garrisons."

He edited the message 12:15Z to "if enemy has no artillery unit", which confirms this reading:
- Artillery and Mobile Artillery (not Garrisons) can no longer make a normal attack on a stack.
- Their only attack is counter-battery: allowed only if the target stack holds a land ranged-bombard unit; the attacker fights one random such unit one on one; winner gets XP, loser damaged or destroyed. Drill promotions matter.
- Collateral damage only from range bombard; ranged-bombard units are immune to collateral damage.
- Range bombard weakened ONLY for damaged units (his words 12:21Z: "only for damaged ships/land units with range bombard ability. Say if you are at half health -- you guns do half damage"): bombard damage scales with the unit's current health, ships and land units alike.
- Garrisons unchanged.
Pending at push: whether counter-battery can kill or only damage; AI use of it; human and AI both (default yes, it's a rule change).

## Item 2: generic amphibious flame tank (SUPERSEDED Dec 14 16:59Z, see Item 2b) (Dec 14 14:08-14:16Z, his voice words)
- 14:08Z: "we might need a unit from the tank family, which has amphibious promotion. Can you start the hunt for any suitable amphibious mechanized unit"
- 14:09Z: "it has to be generic. I cannot attach it to Americans only." / "Whenever you find something American, we can always repaint it and make it a little bit like ambiguous."
- 14:15Z: "combine the idea of the amphibious vehicle with the flamethrower tank ... designate that vehicle as general amphibious tank and then let the animation to be flamethrower tank."
- 14:16Z: "that's the big dream of mine. I really want them to be combined, call some kind of amphibious vehicle, attach some label to it, like some kind of generic thing, but of course, in a Pedia, you can expand on the history, on the real history."
- Findings: no tank in the mod has Amphibious now (only Marines, ANZAC, Navy SEAL, Nipponese line, Ko-hyoteki). Civ4 art: LVT(A)-1 by Jarmrik (https://forums.civfanatics.com/resources/lvt-a-1.32533/, Oct 2025, stock tank.kfm) - pick, repaint neutral; Type 3 Ka-Shi by Jarmrik (https://forums.civfanatics.com/resources/type-3-ka-shi.32534/) possible Japan version. No license stated. All flame tanks found are Civ3. Civ4 flame effect: 2008 Flamethrower unit thread (https://forums.civfanatics.com/threads/flamethrower.260037/page-2), firespray_sfx.nif "Rifleblast" effect + sound (seZereth/Arian), needs testing on a tank attack.
- Pending: generic name; stats/tech/cost; tank family slot; Pedia text with real history (LVT(A), Ka-Mi, Zippo/Satan flame tanks).

## Design rule (his words, voice Dec 14 14:17Z)
"In general, my idea is that in game, things should not be very country specific if we allow everybody to build them. But in PDA, you can expand on the real history. Remember, the game shows what if scenario."

## Item 3: resize all vehicles (his words, voice Dec 14 14:18Z)
"remember how you did resizing of all the planes? We need to do the same thing now for all the vehicles. Um, just pick the largest vehicle, probably the Tank 3, that would be the largest model on the map. as it stands now, and resize everything according to that. I'm sick and tired of seeing these ... personal carrier mechanized infantry models which occupy two tiles almost."
- Pending: confirm the largest vehicle model (check ArtDefines scales; he guesses Tank 3); find how the plane resize was done (earlier build); scale every land vehicle (APC/mech infantry, tanks, artillery vehicles, trucks) to match.

## Item 2b: replaces Item 2 (his words Dec 14 16:59Z, typed)
"change of plans. Sherman tanks with flame animation become American only new unit. Same as Sherman with a little flame change in button and art to tell them appart. same stats as Sherman but limit is 3, 50 hummers more expensive, starts with amphibious and keeps all regular tank perks. Our art for landing tanks go into all 1945 3 unit art only (like we did with Seebeas art): Axis get Japanese one, the rest american one. Leading unit (visible in single player) must be amphibious tank, coupled by 2 marine units in full animation. this is visual only, nothing else changes except that now this unit requires Oil. Again trying to avoid kitchen sink with many units: 45 Marines already cover it."
- (a) New US-only flame Sherman: Sherman stats, cost +50 hammers, limit 3, free Amphibious, keeps tank promotions; button and art changed slightly (flame) to tell it apart; flame attack animation.
- (b) 1945-tier (3) amphibious infantry art, Seabees-style: lead unit = amphibious tank (Axis: Japanese Ka-Mi/Ka-Shi model; everyone else: LVT(A)-1), plus 2 marines with full animation. Visual only; the unit now also requires Oil.
- Units (his answer 17:00Z "All four"): MARINE_3, NIPPONESE_3 (Japanese tank), ANZAC_3, AMERICAN_NAVY_SEAL_3; all four get the new art and require Oil.
- His words 17:01Z: "suggest good name for flamethrower tank and oh yes, add collaterial damage to the stats -- flames burned all oxygen in caves". Collateral damage added to the flame Sherman (values pending; check Sherman/Artillery collateral numbers in CIV4UnitInfos.xml). Name options offered 17:02Z: Zippo (pick), M4A3R3 Zippo, Sherman Flame Tank.
- Name (his pick 17:02Z): "M4A3R3 Zippo".
