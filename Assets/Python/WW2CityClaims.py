## WWII in the Pacific+ (Tigranes, build 30): Forts and Radar Stations follow a city that Python hands over.
##
## Tigran (21 Dec 2026): "our general rule is forts and RS within city radius (BFC) must join the city owner
## culture". A unit that takes a city hands over the empty Forts and Radar Stations in its 21 tiles (DLL,
## build 19, doWW2CityCaptureClaims), but acquireCity from Python skips that: after the Midway reward gave
## Kiska to Japan, the Kiska radar tile stayed American and the Pips event fired for America. Every Python
## city hand-over (Midway reward, Pips, Last Levy, Singapore and Java surrenders, Soviet cities to the PRC)
## calls ww2CityClaims right after acquireCity. Unlike a capture, no war is needed (a peaceful hand-over
## follows the rule too); a Fort or Radar Station with its holder's units on it stays theirs, as in the DLL.
## The India handover keeps its own wider rule (nearest city within 5 tiles, CvWWIIEventManager).

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()

def ww2CityClaims(pCityPlot, iNewOwner, szWhy):
	'Give iNewOwner the Forts and Radar Stations of other nations in the 21 tiles of the city on pCityPlot, unless the holder has units on the tile. Returns how many changed hands.'
	iNewTeam = gc.getPlayer(iNewOwner).getTeam()
	lClaim = [gc.getInfoTypeForString('IMPROVEMENT_FORT'), gc.getInfoTypeForString('IMPROVEMENT_RADAR_STATION')]
	iCount = 0
	for iDX in range(-2, 3):
		for iDY in range(-2, 3):
			if abs(iDX) == 2 and abs(iDY) == 2:
				continue
			pPlot = plotXY(pCityPlot.getX(), pCityPlot.getY(), iDX, iDY)
			if pPlot.isNone() or pPlot.isCity() or not pPlot.isOwned() or pPlot.getImprovementType() not in lClaim:
				continue
			iHolder = pPlot.getOwner()
			iHolderTeam = pPlot.getTeam()
			if iHolderTeam == iNewTeam:
				continue
			bOccupied = False
			for i in range(pPlot.getNumUnits()):
				if pPlot.getUnit(i).getTeam() == iHolderTeam:
					bOccupied = True
			if bOccupied:
				continue
			pPlot.setOwner(iNewOwner)
			iCount += 1
			CvUtil.pyPrint("WW2 turn %d: %s: tile %d,%d (Fort or Radar Station) goes from player %d to player %d with the city at %d,%d" % (gc.getGame().getGameTurn(), szWhy, pPlot.getX(), pPlot.getY(), iHolder, iNewOwner, pCityPlot.getX(), pCityPlot.getY()))
	return iCount

def ww2BestInfantry(iPlayer):
	'The best infantry (1945, else 1943, else 1941) that iPlayer can train, as its own national unit; -1 if there is none.'
	pPlayer = gc.getPlayer(iPlayer)
	pCiv = gc.getCivilizationInfo(pPlayer.getCivilizationType())
	for szClass in ("UNITCLASS_INFANTRY_3", "UNITCLASS_INFANTRY_2", "UNITCLASS_INFANTRY"):
		iClass = gc.getInfoTypeForString(szClass)
		if iClass < 0:
			continue
		iUnit = pCiv.getCivilizationUnits(iClass)
		if iUnit >= 0 and (pPlayer.canTrain(iUnit, False, False) or szClass == "UNITCLASS_INFANTRY"):
			return iUnit
	return -1

NO_REPATS = (0, 1, 2, 4) # Japan and the American team: their camps close with no Laborer

def ww2HasCamp(pCity):
	'Is there a Detention Camp in the city'
	iCamp = gc.getInfoTypeForString("BUILDING_JAIL")
	return iCamp >= 0 and pCity.getNumRealBuilding(iCamp) > 0

def ww2CloseCamp(pPlot):
	'''Build 36 (Tigran, 29 Dec 2026): the Detention Camp of a city that was handed over in peace closes, and the new owner gets one
	Laborer called Repats, as after a capture (CvPlayer::acquireCity). Not Japan or the American team. Look for the camp
	before the city passes to India: the DLL removes it there, because India's Temple has the same building class. Returns True if a Laborer came.'''
	pCity = pPlot.getPlotCity()
	iOwner = pCity.getOwner()
	iClass = gc.getInfoTypeForString("BUILDINGCLASS_JAIL")
	for iBuilding in range(gc.getNumBuildingInfos()):
		if gc.getBuildingInfo(iBuilding).getBuildingClassType() == iClass and pCity.getNumRealBuilding(iBuilding) > 0:
			pCity.setNumRealBuilding(iBuilding, 0)
	if iOwner in NO_REPATS:
		return False
	pUnit = gc.getPlayer(iOwner).initUnit(gc.getInfoTypeForString("UNIT_WORKER"), pPlot.getX(), pPlot.getY(), UnitAITypes.UNITAI_WORKER, DirectionTypes.DIRECTION_SOUTH)
	pUnit.setName(CyTranslator().getText("TXT_KEY_WW2_REPATS", ()))
	return True

GARRISON_CLASSES = ("UNITCLASS_MACHINE_GUN", "UNITCLASS_MACHINE_GUN_44", "UNITCLASS_MACHINE_GUN_2")

def ww2AfterVJ():
	'The war with Japan is over (WW2Surrender.hasSurrendered, read here without importing it)'
	return gc.getGame().getScriptData().find("<WW2_JAPAN_SURRENDERED=") != -1

ARMY_REACH = 12 # build 37: a field army this close (tiles) gives the guard before a city does
lGarrisonClasses = None # filled once

def ww2IsGarrison(pUnit):
	global lGarrisonClasses
	if lGarrisonClasses is None:
		lGarrisonClasses = [gc.getInfoTypeForString(sz) for sz in GARRISON_CLASSES]
	return pUnit.getUnitClassType() in lGarrisonClasses

def ww2IsGuard(pUnit):
	'A land unit that can hold a city: infantry of any kind, or a Garrison'
	if pUnit.isNone() or pUnit.isDead() or pUnit.isCargo() or pUnit.getDomainType() != DomainTypes.DOMAIN_LAND:
		return False
	if not pUnit.canFight() or not pUnit.canDefend(pUnit.plot()):
		return False
	return pUnit.getUnitCombatType() == gc.getInfoTypeForString("UNITCOMBAT_GUN") or ww2IsGarrison(pUnit)

def ww2Guards(pPlot, iPlayer):
	'The units of iPlayer on pPlot that can hold a city'
	lGuards = []
	for i in range(pPlot.getNumUnits()):
		pUnit = pPlot.getUnit(i)
		if pUnit.getOwner() == iPlayer and ww2IsGuard(pUnit):
			lGuards.append(pUnit)
	return lGuards

def ww2RelocateGuard(pPlot, iNew):
	'''Build 37 (Tigran, 2 Jan 2027: "DO NOT give each city KMT gets or holds after VJ those 2 free Infantries, Don't do it for anyone,
	relocated existing garrisons"): a city handed over after the war gets no new units. If the new owner has no defender in it, one of
	its own moves in: from the nearest field army (see below), else from its nearest city on the same landmass that keeps another
	defender, a Garrison before infantry. Nothing moves if there is none. Returns a few words for the log. Cost: one pass over the new owner's cities, once per handover.'''
	if len(ww2Guards(pPlot, iNew)) > 0:
		return "held already"
	pNew = gc.getPlayer(iNew)
	iArea = pPlot.getArea()
	# Build 37 (Tigran, 2 Jan 2027, "#1 is good": guards from front-line armies): first from the nearest field army, a stack of 2 or
	# more of the owner's guards outside any city on the same landmass within ARMY_REACH tiles; the stack keeps at least one.
	# Infantry before Garrisons here. Cost: one pass over the owner's units per handover.
	dArmies = {}
	(pUnit, iIter) = pNew.firstUnit(False)
	while pUnit:
		if not pUnit.isDead() and not pUnit.isCargo() and ww2IsGuard(pUnit):
			pAt = pUnit.plot()
			if not pAt.isCity() and pAt.getArea() == iArea and plotDistance(pPlot.getX(), pPlot.getY(), pAt.getX(), pAt.getY()) <= ARMY_REACH:
				dArmies.setdefault((pAt.getX(), pAt.getY()), []).append(pUnit)
		(pUnit, iIter) = pNew.nextUnit(iIter, False)
	tBest = None
	pBest = None
	for (t, lUnits) in dArmies.items():
		if len(lUnits) < 2:
			continue
		iDist = plotDistance(pPlot.getX(), pPlot.getY(), t[0], t[1])
		for pUnit in lUnits:
			tValue = (-iDist, not ww2IsGarrison(pUnit), -pUnit.baseCombatStr(), pUnit.getID())
			if tBest is None or tValue > tBest:
				tBest = tValue
				pBest = pUnit
	if pBest is not None:
		szFrom = "%d,%d" % (pBest.getX(), pBest.getY())
		pBest.setXY(pPlot.getX(), pPlot.getY(), False, True, False)
		return "%s came from the army at %s" % (pBest.getName().encode("ascii", "replace"), szFrom)
	# else from the nearest city that keeps another defender, as before
	tBest = None
	pBest = None
	(pCity, iIter) = pNew.firstCity(False)
	while pCity:
		pFrom = pCity.plot()
		if pFrom.getArea() == iArea and (pFrom.getX() != pPlot.getX() or pFrom.getY() != pPlot.getY()):
			lGuards = ww2Guards(pFrom, iNew)
			if len(lGuards) >= 2:
				iDist = plotDistance(pPlot.getX(), pPlot.getY(), pFrom.getX(), pFrom.getY())
				for pUnit in lGuards:
					tValue = (-iDist, ww2IsGarrison(pUnit), -pUnit.baseCombatStr())
					if tBest is None or tValue > tBest:
						tBest = tValue
						pBest = pUnit
		(pCity, iIter) = pNew.nextCity(iIter, False)
	if pBest is None:
		return "no defender to spare"
	szFrom = "%d,%d" % (pBest.getX(), pBest.getY())
	pBest.setXY(pPlot.getX(), pPlot.getY(), False, True, False)
	return "%s came from %s" % (pBest.getName().encode("ascii", "replace"), szFrom)

def ww2NearestCity(pUnit, pNotPlot):
	'''Build 37: the nearest city for a unit that must leave pNotPlot: its own nation's, else its team's; a port for a ship, a
	city with room for a plane. None if there is none.'''
	for bOwn in (True, False):
		lCities = []
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			pPlayer = gc.getPlayer(iPlayer)
			if not pPlayer.isAlive() or (bOwn and iPlayer != pUnit.getOwner()) or (not bOwn and (iPlayer == pUnit.getOwner() or pPlayer.getTeam() != pUnit.getTeam())):
				continue
			(pCity, iIter) = pPlayer.firstCity(False)
			while pCity:
				if pCity.getX() != pNotPlot.getX() or pCity.getY() != pNotPlot.getY():
					lCities.append((plotDistance(pUnit.getX(), pUnit.getY(), pCity.getX(), pCity.getY()), pCity.getX(), pCity.getY()))
				(pCity, iIter) = pPlayer.nextCity(iIter, False)
		lCities.sort()
		for (iDist, iX, iY) in lCities:
			pTo = gc.getMap().plot(iX, iY)
			if pUnit.getDomainType() == DomainTypes.DOMAIN_SEA and not pTo.getPlotCity().isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN()):
				continue
			if pUnit.getDomainType() == DomainTypes.DOMAIN_AIR and not pUnit.canMoveInto(pTo, False, False, True):
				continue
			return pTo
	return None

def ww2ReturnCity(pPlot, iNew, szWhy, bGuestsStay, lGuards=None):
	'''Build 36: the city on pPlot goes back to iNew in peace. Half of the old holder's culture there and on its tiles becomes the new (build 37 patches; was all of it)
	owner's, Forts and Radar Stations follow, and one infantry unit with City Garrison I and II holds it. Units of other nations
	step out, or stay as guests when bGuestsStay and they may be in that nation's land. lGuards: other unit types to hold it with.
	Build 37: after the war with Japan there are no new guards (lGuards None): one of the new owner's own defenders moves in
	(ww2RelocateGuard), and units that must leave go to their nation's nearest city rather than to the nearest tile.
	Returns True if it worked.'''
	iOld = pPlot.getOwner()
	szName = pPlot.getPlotCity().getName()
	iTurn = gc.getGame().getGameTurn()
	pNew = gc.getPlayer(iNew)
	bAfterVJ = ww2AfterVJ()
	if lGuards is None:
		if bAfterVJ:
			lGuards = []
		else:
			lGuards = [ww2BestInfantry(iNew)]
	bCamp = ww2HasCamp(pPlot.getPlotCity())
	pNew.acquireCity(pPlot.getPlotCity(), False, True)
	if not pPlot.isCity() or pPlot.getOwner() != iNew:
		CvUtil.pyPrint("WW2 turn %d: %s: %s (%d,%d) could not go to player %d" % (iTurn, szWhy, szName.encode("ascii", "replace"), pPlot.getX(), pPlot.getY(), iNew))
		return False
	pCity = pPlot.getPlotCity()
	# the DLL hands over half of the old holder's culture with the city (CvPlayer::ww2InheritCulture)
	ww2CityClaims(pPlot, iNew, szWhy)
	iMoved = 0
	for pUnit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
		if pUnit.isNone() or pUnit.isDead() or pUnit.isCargo() or pUnit.getTeam() == pNew.getTeam():
			continue
		if bGuestsStay and pUnit.canEnterArea(pNew.getTeam(), pPlot.area(), False):
			continue
		pTo = None
		if bAfterVJ:
			pTo = ww2NearestCity(pUnit, pPlot)
		if pTo is not None:
			pUnit.setXY(pTo.getX(), pTo.getY(), False, True, False)
		else:
			pUnit.jumpToNearestValidPlot()
		iMoved += 1
	if bCamp:
		ww2CloseCamp(pPlot)
	szGuard = ""
	if bAfterVJ and len(lGuards) == 0:
		szGuard = "; guard: " + ww2RelocateGuard(pPlot, iNew)
	for iUnit in lGuards:
		if iUnit < 0:
			continue
		pGuard = pNew.initUnit(iUnit, pPlot.getX(), pPlot.getY(), UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
		for szPromo in ("PROMOTION_CITY_GARRISON1", "PROMOTION_CITY_GARRISON2"):
			if gc.getInfoTypeForString(szPromo) >= 0:
				pGuard.setHasPromotion(gc.getInfoTypeForString(szPromo), True)
	CvUtil.pyPrint("WW2 turn %d: %s: player %d gives %s (%d,%d) to player %d; %d units moved out%s" % (iTurn, szWhy, iOld, szName.encode("ascii", "replace"), pPlot.getX(), pPlot.getY(), iNew, iMoved, szGuard))
	return True
