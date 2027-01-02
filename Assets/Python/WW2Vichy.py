## WWII in the Pacific+ (Tigranes, build 32; Tigran, 23 Dec 2026: "Vichy france civ who can only build Garrisons as vassal
## of Japan who breaks free and Japanese attack them in 1945"; "Lets add them now")
##
## Vichy France (player 9) holds Hanoi, Hue, Saigon, Phnom-Penh and Vientiane as Japan's vassal. History: Vichy let Japan base troops
## and planes in Indochina in 1940 and 1941 and kept running the colony itself. On 9 March 1945 the Japanese 38th Army
## struck the French garrisons without warning (Operation Bright Moon, Meigo Sakusen) and took the country in a few weeks.
##
## Until the break: the French may only build Garrisons, Flak, Merchant Ships and Laborers (CvPlayer::canTrain), and the
## Flak they build gets Immobile Garrison (onUnitBuilt); the Garrisons they build can move between their cities. Their victory cities would count for Japan.
## The break, once, on a random turn no more than WW2_VICHY_BREAK_SPREAD (5) turns before or after WW2_VICHY_BREAK_TURN (100, early
## March 1945; 0 = never), so from late December 1944 to late May 1945 (build 33; Tigran, 24 Dec 2026: "Make it random instead, so
## that nobody can exploit it"): see beginTurn and breakFree.
## Afterwards they build what they like, are at peace with every Ally and count for the Allied side.

from CvPythonExtensions import *
import CvUtil
import WW2AirRoom # build 36: planes that a script gives or moves keep to the city's plane limit
import WW2CityClaims

gc = CyGlobalContext()
localText = CyTranslator()

JAPAN = 0
SIAM = 8
VICHY = 9
ALLIES = (1, 2, 3, 4, 5, 7) # America, Britain, Nationalist China, Netherlands, Soviet Union, Communist China

# Attitudes from the night of the coup (build 33; Tigran, 24 Dec 2026: "new leader De Gaulle ... with new personality and
# traits and attitudes across the world"): player: (what De Gaulle feels about them, what they feel about him).
# America is cooler than the rest: Roosevelt did not want the French back. Siam stays at -25 both ways, as on the map.
DE_GAULLE_ATTITUDES = {
	JAPAN: (-20, -10),
	1: (2, 1), # America
	2: (6, 5), # Britain
	3: (4, 3), # Nationalist China
	4: (6, 6), # Netherlands
	5: (3, 3), # Soviet Union
	7: (1, 1), # Communist China
}

HANOI = (35, 62)
HUE = (37, 57)
SAIGON = (36, 53)
PHNOM_PENH = (33, 53)
VIENTIANE = (33, 59)
# The French islands of the Pacific, in Allied hands until the coup (returnIslands)
INDOCHINA_GIVERS = (1, 2, 3, 4, 6) # build 36: America, Britain, Nationalist China, Netherlands, India
NOUMEA = (92, 21)
BORA_BORA = (134, 26)
PAPEETE = (139, 27) # build 36: Tahiti, British at the start, French after the break
ESPIRITU_SANTO = (92, 28) # build 34: British at the start, French after the break
PONDICHERRY = (8, 52) # build 37 (8,52 since the build 37 patches): French India, British at the start like Papeete, French after the break (not one of India's cities)
WALLIS = (108, 30) # build 34: empty island; a French Fort with a Garrison appears there at the break
TRINCOMALEE = (11, 49)
# build 34 (Tigran, 26 Dec 2026, "in what if scenario of Japan not surrendering"): Free French reinforcements, by turn.
# Each entry: the turn, the text key of its name, the place ("PORT" = the first of REINFORCEMENT_PORTS that France or an
# Ally holds; "OVERLAND" = on foot, beside Hanoi, else as PORT) and the units (type, how many).
# A type that is not in the game falls back to the second name (None: no fallback). The Panhard 178B, AAC.1 Toucan and
# Foreign Legion '45 are France's own units since build 34 (CIV4UnitInfos.xml), so they need no stand-in.
# build 36 (Tigran, 28 Dec 2026: "Free France reinforcements go to Hanoi first, then to any available coastal Indochina, then
# to New Caledonia. And this time ground troops arrive in Transports"): every port is on the sea. Trincomalee is only the last
# resort, so that nothing is lost when the enemy holds all the others. Each land unit comes aboard its own Transport (one
# Transport carries one unit), inside the port, where neither mines nor submarines can reach it before it lands.
REINFORCEMENT_PORTS = (HANOI, SAIGON, HUE, PHNOM_PENH, NOUMEA, TRINCOMALEE)
LANDING_MARK = "<WW2_FR_LANDING>" # script data of those Transports: a computer France lands the troops on its turn (CvPlayerAI::AI_ww2FrenchLanding)
REINFORCEMENTS = (
	(105, "TXT_KEY_WW2_FR_REINF_5E_RIC", "PORT", (("UNIT_INFANTRY_3", None, 1), ("UNIT_DESTROYER_2", None, 1))),
	(114, "TXT_KEY_WW2_FR_REINF_CEFEO", "PORT", (("UNIT_GREAT_GENERAL", None, 1), ("UNIT_PANHARD_178", None, 1), ("UNIT_MOTORIZED_INFANTRY", None, 1))),
	(117, "TXT_KEY_WW2_FR_REINF_TOUCAN", "PORT", (("UNIT_TOUCAN", None, 2),)),
	(118, "TXT_KEY_WW2_FR_REINF_9E_DIC", "PORT", (("UNIT_INFANTRY_3", None, 2), ("UNIT_ARTILLERY", None, 1))),
	(122, "TXT_KEY_WW2_FR_REINF_ALESSANDRI", "OVERLAND", (("UNIT_FOREIGN_LEGION", None, 2),)),
	(124, "TXT_KEY_WW2_FR_REINF_3E_DIC", "PORT", (("UNIT_INFANTRY_3", None, 2),)),
)
RICHELIEU_TURN = 114 # the French ships, with Britain since turn 78 (applyUKships8a), join France with the CEFEO
FRENCH_SHIPS = ("Richelieu", "Le Fantasque") # by the names applyUKships8a gives them

# The 38th Army on the night of the coup: city, unit names. Artillery has no name.
# At Hanoi it appears next to the city, in the other four inside it (Tigran, 24 Dec 2026: "both for AI and humans only Hanoi gets
# Japanese units next to city, the rest of the 4 French cities get operation units placed directly inside French cities pushing out
# French units there who need to fight back (place one Garrison I with no XP inside Vientiane)"). GARRISON_41 is that Garrison.
ARMY = (
	(HANOI, "INFANTRY", "225 Hohei Rentai"),
	(HANOI, "INFANTRY", "82 Hohei Rentai"),
	(HANOI, "ARTILLERY", ""),
	(HUE, "INFANTRY", "34 Konsei Ryodan"),
	(SAIGON, "INFANTRY", "70 Konsei Ryodan"),
	(SAIGON, "ARTILLERY", ""),
	(PHNOM_PENH, "INFANTRY", ""),
	(VIENTIANE, "GARRISON_41", ""),
)
# What a computer Japan gets on top. Not a person (Tigran, 24 Dec 2026: "they need to plan ahead if they know history")
# Build 36 (Tigran, 29 Dec 2026: "Remove free Artillery with Immobile promotion gift in Bright Moon for all cities except for Hanoi";
# "No Artillery should have been immobile, I only meant those for Garrisons, in Hanoi they start outside and need to fight")
ARMY_EXTRA = (
	(HANOI, "ARTILLERY", ""),
	(HANOI, "GARRISON", ""),
	(HUE, "GARRISON", ""),
	(SAIGON, "GARRISON", ""),
)
MARK = "<WW2_38TH_ARMY>" # in the script data of a computer Japan's Garrisons until they are posted in a captured city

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
	'''Flak built under Japan stays in its city, like the units on the map. Garrisons may move (Tigran, 24 Dec 2026: they cannot
	capture cities and are "sometimes needed to reinforce Hanoi").'''
	if pUnit.getOwner() != VICHY or not isVassal():
		return
	if pUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_FLAK"):
		pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), True)

def annoyJapanWithVassals():
	'''build 35 (Tigran, 27 Dec 2026: "yes start her annoyed with both"): at the start of a new game Japan's attitude toward
	Siam and toward Vichy France is set to the middle of Annoyed (value -6: Annoyed runs from -3 to -9, Furious from -10),
	through the scenario's extra attitude, so the strict master of build 35 (CvPlayerAI::AI_doDiplo: no gifts, a resource
	request at most every 3 turns) acts from the first turn. Only the start is set: the usual reasons can move her later.
	Cost: at most about 50 attitude reads per vassal, once a game; every loop has a fixed limit.'''
	pJapan = gc.getPlayer(JAPAN)
	if not pJapan.isAlive():
		return
	iAnnoyed = int(AttitudeTypes.ATTITUDE_ANNOYED)
	iCautious = int(AttitudeTypes.ATTITUDE_CAUTIOUS)
	for iVassal in (SIAM, VICHY):
		pVassal = gc.getPlayer(iVassal)
		if not pVassal.isAlive() or not gc.getTeam(pVassal.getTeam()).isVassal(pJapan.getTeam()):
			continue
		iBefore = int(pJapan.AI_getAttitude(iVassal))
		iSteps = 0
		# up to the top of Cautious (value -2), then down to the top of Annoyed (-3), then 3 more down (-6)
		while int(pJapan.AI_getAttitude(iVassal)) < iCautious and iSteps < 25:
			pJapan.AI_changeAttitudeExtra(iVassal, 1)
			iSteps += 1
		while int(pJapan.AI_getAttitude(iVassal)) > iAnnoyed and iSteps < 50:
			pJapan.AI_changeAttitudeExtra(iVassal, -1)
			iSteps += 1
		if int(pJapan.AI_getAttitude(iVassal)) == iAnnoyed:
			pJapan.AI_changeAttitudeExtra(iVassal, -3)
		CvUtil.pyPrint("WW2: Japan's attitude toward player %d set at the start: %d -> %d (extra attitude %d)" % (iVassal, iBefore, int(pJapan.AI_getAttitude(iVassal)), pJapan.AI_getAttitudeExtra(iVassal)))

def nameSubmarine():
	'At the start of the game: the map file has only plain letters, so the submarine Pegase and the banker Edouard Hentsch in Saigon get their accents here.'
	if not isHere():
		return
	(pUnit, iter) = gc.getPlayer(VICHY).firstUnit(False)
	while pUnit:
		if pUnit.getNameKey() == "Pegase":
			pUnit.setName(u"P\xe9gase")
		elif pUnit.getNameKey() == "Edouard Hentsch": # build 36
			pUnit.setName(u"\xc9douard Hentsch")
		(pUnit, iter) = gc.getPlayer(VICHY).nextUnit(iter, False)

def beginTurn(iGameTurn):
	'Called from onBeginGameTurn, which runs at the end of turn iGameTurn: the break is there for the turn after it.'
	iBreak = gc.getDefineINT("WW2_VICHY_BREAK_TURN")
	if iBreak <= 0:
		return
	iSpread = max(0, gc.getDefineINT("WW2_VICHY_BREAK_SPREAD"))
	iNext = iGameTurn + 1
	if iNext < iBreak - iSpread:
		return
	if isVassal():
		# One turn in as many as are left in the window, so every turn of it is equally likely and the last one is certain.
		# The game's own shared dice: the same on every computer of a multiplayer game, and no turn is stored that a save could give away.
		iLeft = iBreak + iSpread - iNext + 1
		if iLeft <= 1 or gc.getGame().getSorenRandNum(iLeft, "WW2 Operation Bright Moon") == 0:
			breakFree(iGameTurn)
	else:
		postGarrisons()
		reinforce(iNext)
		if isHere() and not isVassal():
			alliedTechs()
			returnIndochina()

def alliedTechs():
	'''Build 34 (Tigran, 26 Dec 2026: "After Bright Moon French Indochina civ counts allied in every meaningful way and gets all
	allied techs for free"): every tech that America, Britain or the Netherlands know, and Allied Tech (TECH_ALLIED, the Allied
	civics, as Japan gets it after it surrenders). Called at the break and then every turn. Cost: 36 techs, 3 teams, a turn.'''
	pVichyTeam = gc.getTeam(gc.getPlayer(VICHY).getTeam())
	lTeams = []
	for iPlayer in (1, 2, 4):
		if gc.getPlayer(iPlayer).isAlive():
			lTeams.append(gc.getTeam(gc.getPlayer(iPlayer).getTeam()))
	iAllied = gc.getInfoTypeForString("TECH_ALLIED")
	iNew = 0
	for iTech in range(gc.getNumTechInfos()):
		if pVichyTeam.isHasTech(iTech):
			continue
		bGive = (iTech == iAllied)
		for pTeam in lTeams:
			if pTeam.isHasTech(iTech):
				bGive = True
				break
		if bGive:
			pVichyTeam.setHasTech(iTech, True, VICHY, False, False)
			iNew += 1
	if iNew > 0:
		CvUtil.pyPrint("WW2 turn %d: Free France gets %d Allied techs" % (gc.getGame().getGameTurn(), iNew))

def isFree():
	'Vichy France has broken with Japan (it is alive and no longer Japan\'s vassal) and the war with Japan goes on.'
	import WW2Surrender
	return isHere() and not isVassal() and not WW2Surrender.hasSurrendered()

def reinforcementPlot(szPlace):
	'Where a French reinforcement arrives (see REINFORCEMENTS), and whether it comes by sea. (None, False) if nowhere fits.'
	if szPlace == "OVERLAND":
		pHanoi = gc.getMap().plot(HANOI[0], HANOI[1])
		for iDX in range(-1, 2):
			for iDY in range(-1, 2):
				pPlot = gc.getMap().plot(HANOI[0] + iDX, HANOI[1] + iDY)
				if pPlot.isNone() or pPlot.isWater() or pPlot.isImpassable() or pPlot.isPeak():
					continue
				if pPlot.isCity() and pPlot.getOwner() not in alliedSide():
					continue
				if pPlot.getNumUnits() > 0 and pPlot.getUnit(0).getOwner() not in alliedSide():
					continue
				return (pPlot, False)
	for tCity in REINFORCEMENT_PORTS:
		pPlot = gc.getMap().plot(tCity[0], tCity[1])
		if pPlot.isCity() and pPlot.getOwner() in alliedSide():
			return (pPlot, True)
	return (None, False)

def reinforce(iTurn):
	'''Free French reinforcements (build 34; Tigran, 26 Dec 2026): on the turns in REINFORCEMENTS, only after the break and only
	while the war with Japan goes on. Every player sees "French reinforcements have arrived". Cost: one list look-up a turn.'''
	if not isFree():
		return
	pVichy = gc.getPlayer(VICHY)
	for (iWhen, szKey, szPlace, tUnits) in REINFORCEMENTS:
		if iWhen != iTurn:
			continue
		(pPlot, bBySea) = reinforcementPlot(szPlace)
		if pPlot is None:
			CvUtil.pyPrint("WW2 turn %d: French reinforcements (%s) have nowhere to land" % (iTurn, szKey))
			continue
		lNames = []
		iTransport = gc.getInfoTypeForString("UNIT_TRANSPORT")
		iShips = 0
		for (szType, szFallback, iCount) in tUnits:
			iType = gc.getInfoTypeForString(szType)
			if iType < 0 and szFallback is not None:
				iType = gc.getInfoTypeForString(szFallback)
			if iType < 0:
				continue
			for i in range(iCount):
				pUnit = pVichy.initUnit(iType, pPlot.getX(), pPlot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
				if bBySea and pUnit.getDomainType() == DomainTypes.DOMAIN_LAND:
					pShip = pVichy.initUnit(iTransport, pPlot.getX(), pPlot.getY(), UnitAITypes.UNITAI_ASSAULT_SEA, DirectionTypes.DIRECTION_SOUTH)
					pShip.setScriptData(LANDING_MARK)
					pUnit.setTransportUnit(pShip)
					iShips += 1
			lNames.append("%d %s" % (iCount, gc.getUnitInfo(iType).getDescription()))
		if iShips > 0:
			lNames.append("%d %s" % (iShips, gc.getUnitInfo(iTransport).getDescription()))
		szWhere = pPlot.isCity() and pPlot.getPlotCity().getName() or gc.getMap().plot(HANOI[0], HANOI[1]).getPlotCity().getName()
		szText = localText.getText("TXT_KEY_WW2_FR_REINF", (localText.getText(szKey, ()), szWhere, ", ".join(lNames)))
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			if gc.getPlayer(iPlayer).isAlive():
				CyInterface().addMessage(iPlayer, True, 20, szText, "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT")), pPlot.getX(), pPlot.getY(), True, True)
		CvUtil.pyPrint("WW2 turn %d: French reinforcements %s at (%d,%d): %s" % (iTurn, szKey, pPlot.getX(), pPlot.getY(), ", ".join(lNames)))
	if iTurn == RICHELIEU_TURN:
		joinFrenchShips()

def joinFrenchShips():
	'''Richelieu and, since build 36 (Tigran, 28 Dec 2026: "hand over of surviving ones"),
	her escort Le Fantasque: each one that Britain still has passes to France where she is, with her damage, experience and
	promotions. Each passes on its own, so a lost ship does not hold back the others. One message names those that changed flag.'''
	pBritain = gc.getPlayer(2)
	lShips = [] # first the list, then the handover: units are added and removed below
	(pUnit, iter) = pBritain.firstUnit(False)
	while pUnit:
		if pUnit.getNameNoDesc() in FRENCH_SHIPS and not pUnit.isDead():
			lShips.append(pUnit)
		(pUnit, iter) = pBritain.nextUnit(iter, False)
	lNames = []
	pNew = None
	for szName in FRENCH_SHIPS:
		for pUnit in lShips:
			if pUnit.getNameNoDesc() != szName:
				continue
			if pUnit.isCargo() or pUnit.plot().isCity() and pUnit.plot().getOwner() not in alliedSide():
				CvUtil.pyPrint("WW2 turn %d: %s stays with Britain, no place for a French ship at (%d,%d)" % (gc.getGame().getGameTurn(), szName, pUnit.getX(), pUnit.getY()))
				continue
			pNew = gc.getPlayer(VICHY).initUnit(pUnit.getUnitType(), pUnit.getX(), pUnit.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
			pNew.setName(szName)
			pNew.setDamage(pUnit.getDamage(), -1)
			pNew.setExperience(pUnit.getExperience(), -1)
			pNew.setLevel(pUnit.getLevel())
			for iPromotion in range(gc.getNumPromotionInfos()):
				if pUnit.isHasPromotion(iPromotion):
					pNew.setHasPromotion(iPromotion, True)
			pUnit.kill(False, -1)
			lNames.append(szName)
			CvUtil.pyPrint("WW2 turn %d: %s passes from Britain to France at (%d,%d)" % (gc.getGame().getGameTurn(), szName, pNew.getX(), pNew.getY()))
	if len(lNames) == 0:
		return
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, True, 20, localText.getText("TXT_KEY_WW2_FR_RICHELIEU", (", ".join(lNames), )), "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT")), pNew.getX(), pNew.getY(), True, True)

lastSeen = {} # name -> (owner, x, y) at the last report; for the log only, so it may be lost when a save is loaded

def trackFrenchShips(iGameTurn):
	'''Build 36 (Tigran, 29 Dec 2026: "Tag Richelieu and find out what is going on with her"): one line a turn in PythonDbg.log
	for each French ship: owner, tile, damage and how many warships are with her, and one line when a ship is gone.
	It only reads the game, so it cannot put a multiplayer game out of step.'''
	dNow = {}
	for iPlayer in (2, VICHY):
		(pUnit, iter) = gc.getPlayer(iPlayer).firstUnit(False)
		while pUnit:
			if pUnit.getNameNoDesc() in FRENCH_SHIPS and not pUnit.isDead():
				pPlot = pUnit.plot()
				iWith = 0
				for i in range(pPlot.getNumUnits()):
					pOther = pPlot.getUnit(i)
					if pOther.getID() != pUnit.getID() and pOther.getOwner() == iPlayer and pOther.getDomainType() == DomainTypes.DOMAIN_SEA and pOther.canFight():
						iWith += 1
				dNow[pUnit.getNameNoDesc()] = (iPlayer, pUnit.getX(), pUnit.getY())
				CvUtil.pyPrint("WW2 French ships: turn %d %s, player %d, at (%d,%d), city %d, damage %d, warships with her %d" % (iGameTurn, pUnit.getNameNoDesc(), iPlayer, pUnit.getX(), pUnit.getY(), pPlot.isCity(), pUnit.getDamage(), iWith))
			(pUnit, iter) = gc.getPlayer(iPlayer).nextUnit(iter, False)
	for szName in lastSeen.keys():
		if not dNow.has_key(szName):
			CvUtil.pyPrint("WW2 French ships: turn %d %s is gone, last seen with player %d at (%d,%d)" % ((iGameTurn, szName) + lastSeen[szName]))
	lastSeen.clear()
	lastSeen.update(dNow)

def shipKilled(pUnit, iKiller):
	'From onUnitKilled: who sank a French ship, and where. The handover from Britain has no killer (-1).'
	if iKiller >= 0 and pUnit.getOwner() in (2, VICHY) and pUnit.getNameNoDesc() in FRENCH_SHIPS:
		CvUtil.pyPrint("WW2 French ships: turn %d %s of player %d sunk at (%d,%d) by player %d" % (gc.getGame().getGameTurn(), pUnit.getNameNoDesc(), pUnit.getOwner(), pUnit.getX(), pUnit.getY(), iKiller))

def placeWallis():
	'''Build 34 (Tigran, 26 Dec 2026): a French Fort on Wallis (108,30), held by a Garrison '41 with Garrison II and Medic I.
	Only if the tile is still empty land.'''
	pPlot = gc.getMap().plot(WALLIS[0], WALLIS[1])
	if pPlot.isNone() or pPlot.isWater() or pPlot.isCity() or pPlot.getNumUnits() > 0:
		return False
	pPlot.setImprovementType(gc.getInfoTypeForString("IMPROVEMENT_FORT"))
	if pPlot.getOwner() == -1:
		pPlot.setOwner(VICHY)
	pUnit = gc.getPlayer(VICHY).initUnit(gc.getInfoTypeForString("UNIT_MACHINE_GUN"), WALLIS[0], WALLIS[1], UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
	pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_CITY_GARRISON2"), True)
	pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_MEDIC1"), True)
	pUnit.setName("Wallis Garrison")
	pUnit.setUnitAIType(UnitAITypes.UNITAI_UNKNOWN) # the computer leaves it there
	return True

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
			# build 37 patches (Tigran, 2 Jan 2027: "Japan should treat Vichy and Thai cities and Forts as her own when placing planes"):
			# the nearest base with room, a Siamese city or a Fort included (not a French one: all of them turn at once)
			pTarget = WW2AirRoom.findBasePlot(JAPAN, pCityPlot.getX(), pCityPlot.getY(), True, (VICHY,))
			if pTarget is None:
				pTarget = nearestJapaneseCity(pCityPlot.getX(), pCityPlot.getY())
		else:
			pTarget = tileOutside(pCityPlot, iDomain == DomainTypes.DOMAIN_SEA)
		if pTarget is None:
			continue
		pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), False) # a Hanoi Garrison still waiting for Borneo would be stuck outside
		pUnit.setXY(pTarget.getX(), pTarget.getY(), False, True, False)
		WW2AirRoom.note(pUnit)
		attackCity(pUnit)
		iMoved += 1
	return iMoved

def unitType(szKind):
	'Japan\'s best infantry (1945, else 1943, else 1941) and Garrison (1944, else 1941) by its techs. Its artillery is one type.'
	if szKind == "ARTILLERY":
		return gc.getInfoTypeForString("UNIT_ARTILLERY")
	if szKind == "GARRISON_41":
		return gc.getInfoTypeForString("UNIT_MACHINE_GUN")
	pTeam = gc.getTeam(gc.getPlayer(JAPAN).getTeam())
	if szKind == "GARRISON":
		iType = gc.getInfoTypeForString("UNIT_MACHINE_GUN_44")
		if pTeam.isHasTech(gc.getUnitInfo(iType).getPrereqAndTech()):
			return iType
		return gc.getInfoTypeForString("UNIT_MACHINE_GUN")
	for szType in ("UNIT_NIPPONESE_3", "UNIT_NIPPONESE_2"):
		iType = gc.getInfoTypeForString(szType)
		if pTeam.isHasTech(gc.getUnitInfo(iType).getPrereqAndTech()):
			return iType
	return gc.getInfoTypeForString("UNIT_NIPPONESE")

def raiseArmy():
	'''The 38th Army, each unit only if its city is still French on that night. Called after Japan has declared war: at Hanoi the units
	appear next to the city; in Hue, Saigon, Phnom-Penh and Vientiane they appear inside, which captures the city and pushes the
	French troops out to the nearest free tiles (CvUnit::setXY). A computer Japan also gets 1 Artillery (Hanoi) and 3 Garrisons. Those
	Garrisons are immobile: Hanoi's holds the camp beside the city until postGarrisons moves it in.'''
	bHuman = gc.getPlayer(JAPAN).isHuman()
	lArmy = ARMY
	if not bHuman:
		lArmy = ARMY + ARMY_EXTRA
	iRaised = 0
	lFrench = [] # noted first: the first unit inside a city makes it Japanese
	for tCity in (HANOI, HUE, SAIGON, PHNOM_PENH, VIENTIANE):
		pCityPlot = gc.getMap().plot(tCity[0], tCity[1])
		if pCityPlot.isCity() and pCityPlot.getOwner() == VICHY:
			lFrench.append(tCity)
	for (tCity, szKind, szName) in lArmy:
		if tCity not in lFrench:
			continue
		bInside = (tCity != HANOI)
		if bInside:
			pTarget = nearestJapaneseCity(tCity[0], tCity[1]) # it starts there and is moved in below, complete, as a normal capture
		else:
			pTarget = tileOutside(gc.getMap().plot(tCity[0], tCity[1]), False)
		if pTarget is None:
			continue
		eAI = UnitAITypes.UNITAI_ATTACK_CITY
		if szKind in ("GARRISON", "GARRISON_41"):
			eAI = UnitAITypes.UNITAI_CITY_SPECIAL
		elif tCity == PHNOM_PENH:
			eAI = UnitAITypes.UNITAI_CITY_DEFENSE # alone there: a computer Japan keeps it in the city
		pUnit = gc.getPlayer(JAPAN).initUnit(unitType(szKind), pTarget.getX(), pTarget.getY(), eAI, DirectionTypes.DIRECTION_SOUTH)
		if szKind == "GARRISON":
			pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), True)
		elif szKind != "GARRISON_41":
			pUnit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_COMBAT1"), True)
		if szKind == "GARRISON" and not bHuman:
			pUnit.setScriptData(MARK)
		if szName:
			pUnit.setName(szName)
		if bInside and (pUnit.getX(), pUnit.getY()) != tCity:
			pUnit.setXY(tCity[0], tCity[1], False, True, False)
		iRaised += 1
	return iRaised

def postGarrisons():
	'''Every turn after the break, for a computer Japan: once Hanoi, Hue or Saigon is Japanese, its 38th Army Garrison that is still
	within 2 tiles moves in and stays for good (Immobile Garrison). The Artillery is never immobile: it fights for Hanoi and goes on with the war.'''
	if gc.getPlayer(JAPAN).isHuman():
		return
	iFixed = gc.getInfoTypeForString("PROMOTION_GARRISON")
	iArtillery = gc.getInfoTypeForString("UNIT_ARTILLERY")
	for tCity in (HANOI, HUE, SAIGON):
		pCityPlot = gc.getMap().plot(tCity[0], tCity[1])
		if not pCityPlot.isCity() or pCityPlot.getOwner() != JAPAN:
			continue
		for iDX in (0, -1, 1, -2, 2):
			for iDY in (0, -1, 1, -2, 2):
				pPlot = gc.getMap().plot(tCity[0] + iDX, tCity[1] + iDY)
				if pPlot is None or pPlot.isNone():
					continue
				for pUnit in unitsOn(pPlot):
					if pUnit.isNone() or pUnit.isDead() or pUnit.getOwner() != JAPAN or pUnit.isCargo() or pUnit.getScriptData() != MARK:
						continue
					if pUnit.getUnitType() == iArtillery: # marked in a save from before build 36's change
						continue
					pUnit.setScriptData("")
					if iDX != 0 or iDY != 0:
						pUnit.setXY(tCity[0], tCity[1], False, True, False)
					pUnit.setHasPromotion(iFixed, True)
					pUnit.setUnitAIType(UnitAITypes.UNITAI_CITY_SPECIAL)

def setFixed(bFixed):
	'War and peace between Vichy France and everybody else are fixed for the whole game (as onGameStart does for all), except while the break changes them.'
	iVichyTeam = gc.getPlayer(VICHY).getTeam()
	for iPlayer in range(gc.getMAX_PLAYERS()):
		if iPlayer != VICHY and gc.getPlayer(iPlayer).isAlive():
			iTeam = gc.getPlayer(iPlayer).getTeam()
			gc.getTeam(iVichyTeam).setPermanentWarPeace(iTeam, bFixed)
			gc.getTeam(iTeam).setPermanentWarPeace(iVichyTeam, bFixed)

def changeLeader():
	'''De Gaulle takes over from Petain, and Vichy France becomes Free France (CvPlayer::ww2ChangeLeader in the DLL).'''
	pVichy = gc.getPlayer(VICHY)
	pVichy.ww2ChangeLeader(gc.getInfoTypeForString("LEADER_DE_GAULLE"), u"Free France")
	# Build 35 (Tigran, 28 Dec 2026: "replace Vichy flag with normal french flag in game once Bright moon fires"): the plain
	# tricolour on cities, units and the map. Saved with the game; the Pedia and diplomacy icon stay the nation's own.
	pVichy.ww2SetFlagDecal(u"Art/Interface/TeamColor/FlagDECAL_FreeFrance.dds")
	for iPlayer in DE_GAULLE_ATTITUDES.keys():
		(iHis, iTheirs) = DE_GAULLE_ATTITUDES[iPlayer]
		pVichy.AI_setAttitudeExtra(iPlayer, iHis)
		gc.getPlayer(iPlayer).AI_setAttitudeExtra(VICHY, iTheirs)

def placeBoraBoraOil():
	'''Build 34 (Tigran, 26 Dec 2026: "after bright moon event place one oil in bora bora directly"; his reason: the French Pacific
	territories that rallied to Free France were Allied staging and fuel hubs, with fuel farms, station tankers and oilers). One
	Oil on the Bora Bora city tile itself, his override of the rule against resources under cities, once France or an Ally
	holds it after the break; not if Japan or Thailand holds it. Returns True if placed.'''
	pPlot = gc.getMap().plot(BORA_BORA[0], BORA_BORA[1])
	if not pPlot.isCity() or pPlot.getOwner() not in alliedSide():
		return False
	iOil = gc.getInfoTypeForString("BONUS_OIL")
	if iOil < 0 or pPlot.getBonusType(-1) != -1:
		return False
	pPlot.setBonusType(iOil)
	return True

def returnIslands():
	'''The Allies give Noumea, Papeete, Bora Bora and Pondicherry back to France, now Free France (build 33; Tigran, 24 Dec 2026: "Allies will return to
	French Indochina her pacific possessions"; 25 Dec: always, also from a person). An island Japan or Thailand holds stays with them.
	Called after the open borders are signed, so Allied units there stay as guests. Returns the names of the islands.'''
	pVichy = gc.getPlayer(VICHY)
	lNames = []
	for tCity in (NOUMEA, PAPEETE, BORA_BORA, ESPIRITU_SANTO, PONDICHERRY): # build 34: Espiritu Santo too; build 36: Papeete; build 37: Pondicherry
		pCityPlot = gc.getMap().plot(tCity[0], tCity[1])
		if not pCityPlot.isCity() or pCityPlot.getOwner() not in ALLIES:
			continue
		iOld = pCityPlot.getOwner()
		pVichy.acquireCity(pCityPlot.getPlotCity(), False, True)
		if not pCityPlot.isCity() or pCityPlot.getOwner() != VICHY:
			continue
		pCity = pCityPlot.getPlotCity()
		# half of the old holder's culture becomes French with the city (CvPlayer::ww2InheritCulture, build 37 patches): the city keeps its first ring, other land follows where France already had culture
		WW2CityClaims.ww2CityClaims(pCityPlot, VICHY, "French islands returned")
		lNames.append(pCity.getName())
	return lNames

def returnIndochina():
	'''Build 36 (Tigran, 29 Dec 2026: "why Brits didn't return those cities to France"): nothing ever gave them back. A city of
	French Indochina that America, Britain, Nationalist China, the Netherlands or India frees goes to Free France once its resistance
	is over, also from a person, and also after the war. What Japan, Thailand, the Soviets or Communist China hold stays with them.
	Called every turn after the break. Cost: five tiles.'''
	iVichyTeam = gc.getPlayer(VICHY).getTeam()
	for tCity in (HANOI, HUE, SAIGON, PHNOM_PENH, VIENTIANE):
		pPlot = gc.getMap().plot(tCity[0], tCity[1])
		if not pPlot.isCity() or pPlot.getOwner() not in INDOCHINA_GIVERS or gc.getTeam(iVichyTeam).isAtWar(pPlot.getTeam()):
			continue
		if pPlot.getPlotCity().getOccupationTimer() > 0:
			continue
		if WW2CityClaims.ww2ReturnCity(pPlot, VICHY, "return to Free France", True):
			szText = localText.getText("TXT_KEY_WW2_FRENCH_CITY_RETURNED", (pPlot.getPlotCity().getNameKey(), ))
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				if gc.getPlayer(iPlayer).isAlive():
					CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), tCity[0], tCity[1], True, True)

def breakFree(iGameTurn):
	'''The Japanese coup of 9 March 1945, in this order: the Japanese garrisons step out of the French cities; Vichy France
	stops being Japan's vassal; it makes peace with the Allies; Japan is at war with it (Siam, Japan's vassal, follows by the
	game's own rules, and every resource deal ends); the French cities are caught by surprise (city defenses at zero, they
	repair as usual); French units lose Immobile Garrison; the 38th Army appears next to Hanoi and inside the other four
	cities, which it takes; open borders with the Allies; De Gaulle replaces Petain; the Allies give
	Noumea, Papeete, Bora Bora and Pondicherry back.'''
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

	iRaised = raiseArmy() # last: the French must be free to move and Japan at war with them
	postGarrisons()

	for iTeam in lAlliedTeams:
		pVichyTeam.signOpenBorders(iTeam)

	changeLeader()
	alliedTechs() # build 34
	lIslands = returnIslands()
	if placeWallis():
		CvUtil.pyPrint("WW2 turn %d: a French Fort with the Wallis Garrison stands on Wallis (108,30)" % iGameTurn)
	if placeBoraBoraOil():
		CvUtil.pyPrint("WW2 turn %d: Oil on the Bora Bora city tile (134,26)" % iGameTurn)

	szText = localText.getText("TXT_KEY_WW2_VICHY_BREAK", ())
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_DECLAREWAR", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WARNING_TEXT")), HANOI[0], HANOI[1], True, True)
			for szIsland in lIslands:
				CyInterface().addMessage(iPlayer, True, 20, localText.getText("TXT_KEY_WW2_VICHY_ISLAND", (szIsland, )), "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT")), -1, -1, False, False)
	# the photograph, for every person playing (build 33; Tigran: "Create proper event with photo to be seen by any human player")
	iTrigger = gc.getInfoTypeForString("EVENTTRIGGER_BRIGHT_MOON")
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if iTrigger >= 0 and gc.getPlayer(iPlayer).isAlive() and gc.getPlayer(iPlayer).isHuman():
			gc.getPlayer(iPlayer).trigger(iTrigger)
	CvUtil.pyPrint("WW2 turn %d: Vichy France breaks free of Japan with %d cities; %d Japanese units left them, 38th Army %d units, %d cities now French, %d islands returned" % (iGameTurn, len(lPlots), iMoved, iRaised, pVichy.getNumCities(), len(lIslands)))
