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

def ww2ReturnCity(pPlot, iNew, szWhy, bGuestsStay, lGuards=None):
	'''Build 36: the city on pPlot goes back to iNew in peace. The old holder's culture there and on its tiles becomes the new
	owner's, Forts and Radar Stations follow, and one infantry unit with City Garrison I and II holds it. Units of other nations
	step out, or stay as guests when bGuestsStay and they may be in that nation's land. lGuards: other unit types to hold it with
	(the map of 1946). Returns True if it worked.'''
	iOld = pPlot.getOwner()
	szName = pPlot.getPlotCity().getName()
	iTurn = gc.getGame().getGameTurn()
	pNew = gc.getPlayer(iNew)
	if lGuards is None:
		lGuards = [ww2BestInfantry(iNew)]
	bCamp = ww2HasCamp(pPlot.getPlotCity())
	pNew.acquireCity(pPlot.getPlotCity(), False, True)
	if not pPlot.isCity() or pPlot.getOwner() != iNew:
		CvUtil.pyPrint("WW2 turn %d: %s: %s (%d,%d) could not go to player %d" % (iTurn, szWhy, szName.encode("ascii", "replace"), pPlot.getX(), pPlot.getY(), iNew))
		return False
	pCity = pPlot.getPlotCity()
	# the DLL hands over the old holder's culture and land with the city (CvPlayer::ww2InheritCulture)
	ww2CityClaims(pPlot, iNew, szWhy)
	iMoved = 0
	for pUnit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
		if pUnit.isNone() or pUnit.isDead() or pUnit.isCargo() or pUnit.getTeam() == pNew.getTeam():
			continue
		if bGuestsStay and pUnit.canEnterArea(pNew.getTeam(), pPlot.area(), False):
			continue
		pUnit.jumpToNearestValidPlot()
		iMoved += 1
	if bCamp:
		ww2CloseCamp(pPlot)
	for iUnit in lGuards:
		if iUnit < 0:
			continue
		pGuard = pNew.initUnit(iUnit, pPlot.getX(), pPlot.getY(), UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
		for szPromo in ("PROMOTION_CITY_GARRISON1", "PROMOTION_CITY_GARRISON2"):
			if gc.getInfoTypeForString(szPromo) >= 0:
				pGuard.setHasPromotion(gc.getInfoTypeForString(szPromo), True)
	CvUtil.pyPrint("WW2 turn %d: %s: player %d gives %s (%d,%d) to player %d; %d units moved out" % (iTurn, szWhy, iOld, szName.encode("ascii", "replace"), pPlot.getX(), pPlot.getY(), iNew, iMoved))
	return True
