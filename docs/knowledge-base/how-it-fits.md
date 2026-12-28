# How the rules fit together

Short on purpose. Numbers are in `data/`, full rules in "Complete List of New Features.txt".

## Raising units
- **Manpower** is a renamed religion in the city. Infantry, marines and Indian infantry need their own nation's, so they
  come only from home cities. Conquest by the USSR or China removes Japanese Manpower.
- **Buildings**: planes need an Aircraft Plant, tanks a Factory (US: Manufacturing Plant), artillery, flak and motorised
  units a Foundry, marines, paratroopers, cavalry and anti-tank a Military Academy, destroyers, cruisers, submarines and
  light carriers a Drydock, battleships and fleet carriers a Shipyard.
- **Resources**: Oil for nearly every plane, ship and vehicle (tanks may use Rubber), Iron for cruisers and up, Aluminum
  for Midway-class carriers, Nuclear Fuel for the atomic bomb.
- 38 buildings need a minimum city size (`iCitySizePrereq`, enforced by the DLL).
- 1941 battleships and pre-war fighters cannot be built. National limits: `maxPlayer=` in `data/units.txt` (16 transports).

## Planes
- Carriers take only carrier planes (`SPECIALUNIT_CV_FIGHTER`): carrier fighters, dive and torpedo bombers, Jake.
  Land fighters, level bombers, patrol bombers and the Catalina fly from cities.
- A city bases 2 planes, an Airbase adds 3, an Air Transport 1. Only the 5 Air Transport cities can airlift:
  Omsk, Dinjan, Tokyo, San Francisco, Horn Island.
- Since build 30 planes upgrade along their lines, each nation into its own next model.

## Oil, Uranium and the bomb
Synthetic Oil Plant (Commerce Raiding, 4 Factories) gives 1 Oil, only to cities on its own landmass (build 35). Uranium does nothing alone: the Nuclear Reactor
(Experimental Nuclear Reactor, 4 Laboratories) turns it into Nuclear Fuel. The Atomic Bomb Test (Nuclear Bomb Design)
gives the team The Atomic Bomb tech. Bombs are built only in the city with the Atomic Research Complex.

## Techs that only events or the map give
Allied, Axis, Neutral and Comintern (each opens civics), Divine Wind (Kamikaze, Banzai, Fanaticism, Fukkaku), The Atomic Bomb.

## First research
Computer America, Britain and the Netherlands (one team) research Total Mobilization first, for an early Makalapa
(`AI_chooseTech` in `CvGameUtils.py`). They are not given it, and human players choose freely.

## Civics that matter most
Militarism (Axis tech, Japan and Thailand): -25% gold, population rush, double upgrade cost. Democracy: gold rush.
Drafted Army: 4 drafts a turn. Guerrilla War and Communism: population rush. Modernization has no effect in the XML.

## Defense
Fortifications +50%; bombardment cannot take the building part below half. Bunker needs Fortifications; neither is captured.
Fukkaku Garrisons stay in cities and can dig a Tunnel Complex. Ships repair only in port. A city cut off from its
capital starves its land units after 2 turns, down to half health.

## Army-Navy rivalry
Each Japanese reinforcement event offers a Navy and an Army choice; the AI picks at random, 50-50.
