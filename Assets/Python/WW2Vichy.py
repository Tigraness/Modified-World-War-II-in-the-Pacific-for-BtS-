## WWII in the Pacific+ (Tigranes, build 32; Tigran, 23 Dec 2026: "Vichy france civ who can only build Garrisons as vassal
## of Japan who breaks free and Japanese attack them in 1945"; "Lets add them now")
##
## Vichy France (player 9) holds Hanoi, Hue, Saigon, Phnom-Penh and Vientiane as Japan's vassal. History: Vichy let Japan base troops
## and planes in Indochina in 1940 and 1941 and kept running the colony itself. On 9 March 1945 the Japanese 38th Army
## struck the French garrisons without warning (Operation Bright Moon, Meigo Sakusen) and took the country in a few weeks.
##
## Until the break: the French may only build Garrisons, Flak, Merchant Ships and Laborers (CvPlayer::canTrain), and the
## Garrisons and Flak they build get Immobile Garrison (onUnitBuilt). Their victory cities would count for Japan.
## The break, once, for turn WW2_VICHY_BREAK_TURN (100, early March 1945; 0 = never): see breakFree.
## Afterwards they build what they like, are at peace with every Ally and count for the Allied side.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()
localText = CyTranslator()

JAPAN = 0
SIAM = 8
VICHY = 9
ALLIES = (1, 2, 3, 4, 5, 7) # America, Britain, Nationalist China, Netherlands, Soviet Union, Communist China

HANOI = (35, 62)
HUE = (37, 57)
SAIGON = (36, 53)
PHNOM_PENH = (33, 53)

# The 38th Army on the night of the coup: city, unit names. Artillery has no name.
ARMY = (
	(HANOI, "INFANTRY", "225 Hohei Rentai"),
	(HANOI, "INFANTRY", "82 Hohei Rentai"),
	(HANOI, "ARTILLERY", ""),
	(HUE, "INFANTRY", "34 Konsei Ryodan"),
	(SAIGON, "INFANTRY", "70 Konsei Ryodan"),
	(SAIGON, "ARTILLERY", ""),
)

def isHere():
	'Vichy France is in this game and alive (not in saves from before build 32).'
	pVichy = gc.getPlayer(VICHY)
	return pVichy.isAlive() and pVichy.getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_FRANCE_VICHY")

def isVassal():
	'Vichy France is alive and still Japan\'s vassal.'
	return isHere() and gc.getTeam(gc.getPlayer(VICHY).getTeam()).isVassal(gc.getPlayer(JAPAN).getTeam())

def japaneseSide():
	'The players whose victory cities count for Japan: Japan, Siam, and Vichy France until it breaks free.'
	if isVassal():
		return (JAPAN, SIAM, VICHY)
	return (JAPAN, SIAM)

def alliedSide():
	'The players whose victory cities count for the Allies: Vichy France too once it is free.'
	if isHere() and not isVassal():
		return ALLIES + (VICHY,)
	return ALLIES

def onUnitBuilt(pUnit):
	'A Garrison or Flak built under Japan stays in its city, like the ones on the map.'
	if pUnit.getOwner() != VICHY or not isVassal():
		return
	if pUnit.getUnitClassType() in [gc.getInfoTypeForString(s) for s in ("UNITCLASS_MACHINE_GUN", "UNITCLASS_MACHINE_GUN_44", "UNITCLASS_FLAK")]:
		pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), True)

def beginTurn(iGameTurn):
	'Called from onBeginGameTurn, which runs at the end of turn iGameTurn: the break is there for the turn after it.'
	iBreak = gc.getDefineINT("WW2_VICHY_BREAK_TURN")
	if iBreak > 0 and iGameTurn + 1 >= iBreak and isVassal():
		breakFree(iGameTurn)

def cityPlots():
	lPlots = []
	(pCity, iter) = gc.getPlayer(VICHY).firstCity(False)
	while pCity:
		lPlots.append(pCity.plot())
		(pCity, iter) = gc.getPlayer(VICHY).nextCity(iter, False)
	return lPlots

def unitsOn(pPlot):
	return [pPlot.getUnit(i) for i in range(pPlot.getNumUnits())]

def tileOutside(pCityPlot, bWater):
	'A tile next to a French city for the Japanese who leave it: land or water, no peak, no city, nobody else on it. A tile that already has Japanese units first, then one with a road.'
	pBest = None
	iBest = -1
	for iDX in (-1, 0, 1):
		for iDY in (-1, 0, 1):
			pPlot = gc.getMap().plot(pCityPlot.getX() + iDX, pCityPlot.getY() + iDY)
			if pPlot is None or pPlot.isNone() or pPlot.isCity() or pPlot.isPeak() or pPlot.isImpassable():
				continue
			if bool(pPlot.isWater()) != bWater:
				continue
			iValue = 1
			for pUnit in unitsOn(pPlot):
				if pUnit.getOwner() != JAPAN:
					iValue = -1
					break
				iValue = 3
			if iValue == 1 and pPlot.isRoute():
				iValue = 2
			if iValue > iBest:
				iBest = iValue
				pBest = pPlot
	return pBest

def nearestJapaneseCity(iX, iY):
	pBest = None
	iBest = 9999
	(pCity, iter) = gc.getPlayer(JAPAN).firstCity(False)
	while pCity:
		iDist = plotDistance(iX, iY, pCity.getX(), pCity.getY())
		if iDist < iBest:
			iBest = iDist
			pBest = pCity.plot()
		(pCity, iter) = gc.getPlayer(JAPAN).nextCity(iter, False)
	return pBest

def attackCity(pUnit):
	'An AI Japanese land unit that can attack goes for the city; the computer gives it orders from there.'
	if not gc.getPlayer(JAPAN).isHuman() and pUnit.getDomainType() == DomainTypes.DOMAIN_LAND and pUnit.canAttack():
		pUnit.setUnitAIType(UnitAITypes.UNITAI_ATTACK_CITY)

def evict(pCityPlot):
	'The Japanese leave a French city before the shooting starts: troops to a tile next to it, ships out of the port, planes to the nearest Japanese city. Cargo goes with its ship. One with no tile to go to is moved by the game when war is declared.'
	iMoved = 0
	for pUnit in unitsOn(pCityPlot):
		if pUnit.isNone() or pUnit.isDead() or pUnit.getOwner() != JAPAN or pUnit.isCargo():
			continue
		iDomain = pUnit.getDomainType()
		if iDomain == DomainTypes.DOMAIN_AIR:
			pTarget = nearestJapaneseCity(pCityPlot.getX(), pCityPlot.getY())
		else:
			pTarget = tileOutside(pCityPlot, iDomain == DomainTypes.DOMAIN_SEA)
		if pTarget is None:
			continue
		pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), False) # a Hanoi Garrison still waiting for Borneo would be stuck outside
		pUnit.setXY(pTarget.getX(), pTarget.getY(), False, True, False)
		attackCity(pUnit)
		iMoved += 1
	return iMoved

def unitType(szKind):
	'Japan\'s best infantry by its techs (its artillery is one type).'
	if szKind == "ARTILLERY":
		return gc.getInfoTypeForString("UNIT_ARTILLERY")
	pTeam = gc.getTeam(gc.getPlayer(JAPAN).getTeam())
	for szType in ("UNIT_NIPPONESE_3", "UNIT_NIPPONESE_2"):
		iType = gc.getInfoTypeForString(szType)
		if pTeam.isHasTech(gc.getUnitInfo(iType).getPrereqAndTech()):
			return iType
	return gc.getInfoTypeForString("UNIT_NIPPONESE")

def raiseArmy():
	'The 38th Army: 4 infantry and 2 artillery beside Hanoi, Hue and Saigon, each only while that city is French.'
	iRaised = 0
	for (tCity, szKind, szName) in ARMY:
		pCityPlot = gc.getMap().plot(tCity[0], tCity[1])
		if not pCityPlot.isCity() or pCityPlot.getOwner() != VICHY:
			continue
		pTarget = tileOutside(pCityPlot, False)
		if pTarget is None:
			continue
		pUnit = gc.getPlayer(JAPAN).initUnit(unitType(szKind), pTarget.getX(), pTarget.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
		pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_COMBAT1"), True)
		if szName:
			pUnit.setName(szName)
		iRaised += 1
	return iRaised

def setFixed(bFixed):
	'War and peace between Vichy France and everybody else are fixed for the whole game (as onGameStart does for all), except while the break changes them.'
	iVichyTeam = gc.getPlayer(VICHY).getTeam()
	for iPlayer in range(gc.getMAX_PLAYERS()):
		if iPlayer != VICHY and gc.getPlayer(iPlayer).isAlive():
			iTeam = gc.getPlayer(iPlayer).getTeam()
			gc.getTeam(iVichyTeam).setPermanentWarPeace(iTeam, bFixed)
			gc.getTeam(iTeam).setPermanentWarPeace(iVichyTeam, bFixed)

def breakFree(iGameTurn):
	'''The Japanese coup of 9 March 1945, in this order: the Japanese garrisons step out of the French cities; Vichy France
	stops being Japan's vassal; it makes peace with the Allies; the 38th Army appears; Japan is at war with it (Siam, Japan's
	vassal, follows by the game's own rules, and every resource deal ends); the French cities are caught by surprise (city
	defenses at zero, they repair as usual); French units lose Immobile Garrison; open borders with the Allies.'''
	pVichy = gc.getPlayer(VICHY)
	iVichyTeam = pVichy.getTeam()
	iJapanTeam = gc.getPlayer(JAPAN).getTeam()
	pVichyTeam = gc.getTeam(iVichyTeam)
	lPlots = cityPlots()

	iMoved = 0
	for pPlot in lPlots:
		iMoved += evict(pPlot)

	pVichyTeam.setVassal(iJapanTeam, False, False)
	setFixed(False)
	lAlliedTeams = []
	for iPlayer in ALLIES:
		iTeam = gc.getPlayer(iPlayer).getTeam()
		if gc.getPlayer(iPlayer).isAlive() and iTeam not in lAlliedTeams:
			lAlliedTeams.append(iTeam)
	for iTeam in lAlliedTeams:
		if pVichyTeam.isAtWar(iTeam):
			pVichyTeam.makePeace(iTeam)

	iRaised = raiseArmy()
	gc.getTeam(iJapanTeam).declareWar(iVichyTeam, False, WarPlanTypes.WARPLAN_TOTAL)
	setFixed(True)

	for pPlot in lPlots:
		if pPlot.isCity() and pPlot.getOwner() == VICHY:
			pPlot.getPlotCity().changeDefenseDamage(gc.getMAX_CITY_DEFENSE_DAMAGE())

	iGarrison = gc.getInfoTypeForString("PROMOTION_GARRISON")
	(pUnit, iter) = pVichy.firstUnit(False)
	while pUnit:
		pUnit.setHasPromotion(iGarrison, False)
		(pUnit, iter) = pVichy.nextUnit(iter, False)

	for iTeam in lAlliedTeams:
		pVichyTeam.signOpenBorders(iTeam)

	szText = localText.getText("TXT_KEY_WW2_VICHY_BREAK", ())
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_DECLAREWAR", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WARNING_TEXT")), HANOI[0], HANOI[1], True, True)
	CvUtil.pyPrint("WW2 turn %d: Vichy France breaks free of Japan with %d cities; %d Japanese units left them, 38th Army %d units" % (iGameTurn, len(lPlots), iMoved, iRaised))
