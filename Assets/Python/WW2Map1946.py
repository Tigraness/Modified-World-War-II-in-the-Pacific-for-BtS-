## WWII in the Pacific+ (Tigranes, build 36): the map of 1946.
##
## Tigran (29 Dec 2026): "Once game has ended in victory, recreate the map of 1946 by swapping cities and units as needed, but do
## not touch cities of the civs still at war (Chinas)", and "Seoul Goes to America, regardless of owner".
## Runs once, at the start of the first turn after an Allied victory when the game goes on (WW2Surrender.repairOldGame). Every city
## goes to the nation that held it in 1946: the table below, else the nation that started the scenario with it. Units step out of a
## city before it changes hands and go to the nearest city their nation keeps, so nobody is lost. Japan's troops and planes go home.
## Thailand's cities and CALCUTTA have their own rules (WW2Surrender).
## The date does not matter: "Remember to apply 1946 map even in 1945 or after 1946, with India being the only difference".

from CvPythonExtensions import *
import CvUtil
import WW2AirRoom # build 36: planes that a script gives or moves keep to the city's plane limit
import WW2CityClaims

gc = CyGlobalContext()
localText = CyTranslator()

TAG_MAP1946 = "<WW2_MAP_1946=" # the turn it was done
TAG_CAMPS = "<WW2_CAMPS_1946=" # the turn the Detention Camps closed
TAG_FORTS = "<WW2_FORTS_1946=" # the turn the Forts and Radar Stations were settled
TAG_GIFT = "<WW2_SOVIET_GIFT=" # the turn the Soviets armed Communist China
TAG_TANKS = "<WW2_JAPAN_TANKS=" # the turn Japan left its tanks in China to the two Chinas
TAG_CIVIL_WAR = "<WW2_CIVIL_WAR_OVER=" # the turn the Chinese civil war ended
TAG_OIL = "<WW2_SOVIET_OIL=" # the turn the Oil appeared in a border city of Communist China
TAG_MANPOWER = "<WW2_MANPOWER_1946=" # build 37: the turn Japanese Manpower left every city outside Japan
TAG_ONODA = "<WW2_ONODA=" # build 37: the turn the holdout on Lubang was left behind
TAG_CHINAS = "<WW2_CHINAS_1946=" # build 37: the turn the two Chinas got their civil war start (chinas1946)
TAG_EXPEL = "<WW2_NEUTRALS_OUT_1946=" # build 37: the turn the foreign troops left China (expelNeutrals)
JAPAN = 0
AMERICA = 1
BRITAIN = 2
KMT = 3
DUTCH = 4
USSR = 5
INDIA = 6
PRC = 7
THAILAND = 8
FRANCE = 9
INDEPENDENCE_TURN = 159 # late August 1947, ww2IndianIndependence
SEOUL = (55, 80)
TOKYO = (66, 78)
OSAKA = (63, 76)
LHASA = (18, 73)
SHIGATSE = (14, 73) # build 37: Tibet's second city, under the same rule as Lhasa
# settled by WW2Surrender.returnCalcutta and returnThailand; Lhasa and Shigatse stay with whoever holds them
NOT_HERE = ((17, 63), (30, 56), (28, 50), (30, 61), LHASA, SHIGATSE)

# 1946 owners that differ from December 1941
OWNER_1946 = {
	(68, 67): AMERICA, (93, 50): AMERICA, (80, 66): AMERICA, (55, 68): AMERICA, (62, 50): AMERICA, # IWO JIMA, KWAJALEIN, Marcus, OKINAWA, Palau
	(72, 58): AMERICA, (78, 49): AMERICA, (70, 49): AMERICA, SEOUL: AMERICA, # SAIPAN, Truk, Ulithi, Seoul
	(69, 92): USSR, (79, 93): USSR, (80, 96): USSR, (54, 82): USSR, # Toyohara, Matsuwa, Paramushiro, Pyongyang
	(92, 21): FRANCE, (92, 28): FRANCE, (134, 26): FRANCE, (139, 27): FRANCE, # Noumea, Espiritu Santo, Bora Bora, Papeete
	(8, 52): FRANCE, # Pondicherry (build 37; 8,52 since the build 37 patches): French until 1954, never one of India's cities
	(23, 68): BRITAIN, # Dinjan (India's once she is independent)
}
# the Chinese cities Japan starts with: this counts only while Japan, Thailand or nobody holds them. The Chinas are still at war
# with each other, so what either of them holds is left alone.
CHINA_FROM_JAPAN = {
	(42, 66): KMT, (50, 66): KMT, (39, 61): KMT, (42, 77): KMT, (41, 86): PRC, # Canton, Formosa, Hainan, Kaifeng, Kalgan
	(46, 73): KMT, (44, 83): KMT, (49, 73): KMT, (40, 82): PRC, (48, 79): PRC, (41, 72): KMT, # NANKING, PEKING, SHANGHAI, Taiyuan, Yantai, Wuhan
	(51, 86): PRC, (52, 88): PRC, (54, 90): PRC, (51, 93): PRC, (47, 86): PRC, # Mukden, Hsinking, Harbin, Qiqihar, Rehe
	(50, 82): USSR, # Dairen, a Soviet base until 1955
}
# Tigran (29 Dec 2026): "Kalgan and Tayuan go to CPP unless KMT holds them when game ends in victory". So Communist China gets these
# two from every other holder, the Western Allies too.
PRC_UNLESS_KMT = ((41, 86), (40, 82)) # Kalgan, Taiyuan
# Build 37: Tsingtao (48,78) became Yantai, one tile north. Tigran (2 Jan 2027): Yantai "must be free gifted to CPP like Kalgan,
# regardless of owner on VJ": it goes to Communist China from every holder, Nationalist China too. The Eighth Route Army took
# Yantai (Chefoo) in August 1945, and it was the Communists' port to Dairen and Manchuria.
YANTAI = (48, 79)
PRC_ALWAYS = (YANTAI, )
# Forts and Radar Stations on islands of a nation whose nearest city is somebody else's: the Kurils, Sakhalin, Wallis
FORTS_1946 = {(73, 89): USSR, (69, 95): USSR, (108, 30): FRANCE}
# the cities India gets with her independence (ww2IndianIndependence)
INDIA_CITIES = ((6, 70), (3, 59), (6, 54), (6, 64), (9, 55), (11, 67), (12, 60), (21, 67), (22, 53), (23, 68))

# the seats of government in 1946, best first; a nation that holds none of its own keeps the Palace where the game put it.
# Chiang returned from CHUNGKING to NANKING in May 1946. India rules from CALCUTTA only until she gets Delhi.
CAPITALS_1946 = {
	JAPAN: ((66, 78), ), AMERICA: ((158, 80), ), BRITAIN: ((75, 7), ), # TOKYO, SAN FRANCISCO, Canberra
	KMT: ((46, 73), (34, 72)), DUTCH: ((35, 36), ), USSR: ((60, 87), ), # NANKING or CHUNGKING, BATAVIA, Vladivostok
	INDIA: ((6, 70), (17, 63)), PRC: ((37, 81), ), THAILAND: ((30, 56), ), FRANCE: ((35, 62), ), # Delhi or CALCUTTA, Yenan, Bangkok, Hanoi
}

# the Soviet parting gift to Communist China: her cities that get it, best first, what they get, how far from Mukden the Soviet units may stand
MANCHURIA = ((51, 86), (54, 90), (52, 88), (51, 93), (47, 86)) # Mukden, Harbin, Hsinking, Qiqihar, Rehe
PLANT_CITIES = MANCHURIA[:2]
# where the Oil appears, the city nearest to Soviet land first: Qiqihar and Harbin (6 tiles), Rehe (7), Hsinking (8), Mukden (9)
OIL_CITIES = ((51, 93), (54, 90), (47, 86), (52, 88), (51, 86))
SOVIET_GIFT = (("UNIT_ARTILLERY", 6), ("UNIT_YAK9", 2), ("UNIT_PE2", 2))
GIFT_REACH = 16

# the tanks Japan leaves in China. The cities Japan held there in 1941: a China that ends up with one of them gets tanks. New ones appear
# in this order: Mukden, whose arsenal gave the Communists their first two Type 97s in 1945, then Peking and the rest
TANK_CITIES = ((51, 86), (44, 83), (54, 90), (52, 88), (46, 73), (49, 73), (42, 77), (41, 86), (40, 82), (48, 79), (41, 72),
	(47, 86), (51, 93), (42, 66), (50, 82), (50, 66), (39, 61))
TANKS_MIN = 2 # for each China with such a city; what is missing is added as new Type 97s
TANKS_MAX = 4 # for each China; the other Japanese tanks go home
KMT_STUART = "UNIT_STUART" # build 37: half of Nationalist China's tanks are American M3 Stuarts

bSwapping = False # True while the cities change hands: no capture events (CvWWIIEventManager.onCityAcquired)

def owner1946(x, y, iHolder, iOriginal, bIndiaFree):
	'The nation that should hold the city at (x,y) in 1946; iHolder when it is left alone. No game calls, so it can be tested alone.'
	tCity = (x, y)
	if tCity == SEOUL:
		return AMERICA
	if tCity in NOT_HERE:
		return iHolder
	if tCity in PRC_ALWAYS:
		return PRC
	if tCity in CHINA_FROM_JAPAN or (iOriginal in (KMT, PRC) and tCity not in OWNER_1946):
		if iHolder in (KMT, PRC):
			return iHolder
		if tCity in PRC_UNLESS_KMT:
			return PRC
		if iHolder == USSR:
			if CHINA_FROM_JAPAN.get(tCity, -1) == USSR:
				return USSR
			return PRC
		if iHolder in (AMERICA, BRITAIN, DUTCH, INDIA, FRANCE):
			return KMT
		return CHINA_FROM_JAPAN.get(tCity, iOriginal)
	if bIndiaFree and tCity in INDIA_CITIES:
		return INDIA
	if tCity in OWNER_1946:
		return OWNER_1946[tCity]
	if iOriginal >= JAPAN and iOriginal <= FRANCE:
		return iOriginal
	return iHolder

def isIndiaFree(iTurn, bHuman, bHoldsAny):
	'''Has India had her independence? By the date, not by what she holds: Japan may have taken all ten cities since, and they are
	India's all the same, not Britain's. On turn 159 itself the independence comes right after this map. A person who plays India
	gets no independence, so there it counts what India holds.'''
	if bHuman:
		return bHoldsAny
	return iTurn > INDEPENDENCE_TURN

def listCities():
	'(x, y) of every city on the map'
	lCities = []
	for iPlayer in range(gc.getMAX_PLAYERS()):
		if not gc.getPlayer(iPlayer).isAlive():
			continue
		(pCity, iIter) = gc.getPlayer(iPlayer).firstCity(False)
		while pCity:
			lCities.append((pCity.getX(), pCity.getY()))
			(pCity, iIter) = gc.getPlayer(iPlayer).nextCity(iIter, False)
	return lCities

def plotOf(tCity):
	return gc.getMap().plot(tCity[0], tCity[1])

def distance(x, y, tCity):
	return plotDistance(x, y, tCity[0], tCity[1])

def unitsAt(tCity):
	pPlot = plotOf(tCity)
	return [pPlot.getUnit(i) for i in range(pPlot.getNumUnits())]

def fits(pUnit, tCity):
	'Can the unit be based in this city: a port for ships, room for planes'
	if pUnit.getDomainType() == DomainTypes.DOMAIN_SEA:
		return plotOf(tCity).getPlotCity().isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN())
	if pUnit.getDomainType() == DomainTypes.DOMAIN_AIR:
		return pUnit.canMoveInto(plotOf(tCity), False, False, True)
	return True

def nearestHome(pUnit, lKept):
	'''The nearest city in lKept [(x, y, owner)] for the unit: its own nation's, else its team's. A plane that finds no room anywhere
	goes to the nearest one all the same. None if there is no such city.'''
	for bOwn in (True, False):
		lCities = []
		for (x, y, iOwner) in lKept:
			if iOwner == pUnit.getOwner() or (not bOwn and gc.getPlayer(iOwner).getTeam() == pUnit.getTeam()):
				lCities.append((distance(pUnit.getX(), pUnit.getY(), (x, y)), x, y))
		lCities.sort()
		for (iDist, x, y) in lCities:
			if fits(pUnit, (x, y)):
				return (x, y)
		if len(lCities) > 0 and pUnit.getDomainType() == DomainTypes.DOMAIN_AIR:
			return (lCities[0][1], lCities[0][2])
	return None

def moveTo(pUnit, tCity):
	'A ship takes its cargo along'
	pUnit.setXY(tCity[0], tCity[1], False, True, False)
	WW2AirRoom.note(pUnit)

def evict(tCity, iNew, lKept):
	'''Units of other nations leave the city before it changes hands. In TOKYO the surrender battleship and American Caesar stay.
	A unit with nowhere to go stays, and ww2ReturnCity decides. Returns how many left.'''
	import WW2Surrender
	iShip = -1
	if tCity == TOKYO:
		pShip = WW2Surrender.surrenderShip()
		if pShip is not None:
			iShip = pShip.getID()
	iCaesar = gc.getInfoTypeForString("UNIT_MACARTHUR")
	iMoved = 0
	for pUnit in unitsAt(tCity):
		if pUnit.isNone() or pUnit.isDead() or pUnit.isCargo() or pUnit.getOwner() == iNew:
			continue
		if tCity == TOKYO and pUnit.getOwner() == AMERICA and (pUnit.getID() == iShip or pUnit.getUnitType() == iCaesar):
			continue
		tHome = nearestHome(pUnit, lKept)
		if tHome is not None:
			moveTo(pUnit, tHome)
			iMoved += 1
	return iMoved

def moveCulture(tCity, iFrom, iTo, lCities):
	"iFrom's culture in the city and on its 21 tiles becomes iTo's; a tile nearer to another city is left to that city"
	pPlot = plotOf(tCity)
	pCity = pPlot.getPlotCity()
	iCulture = pCity.getCulture(iFrom)
	if iCulture > 0:
		pCity.changeCulture(iTo, iCulture, False)
		pCity.setCulture(iFrom, 0, False)
	lNear = [t for t in lCities if t != tCity and distance(tCity[0], tCity[1], t) <= 4]
	for iDX in range(-2, 3):
		for iDY in range(-2, 3):
			if abs(iDX) == 2 and abs(iDY) == 2:
				continue
			pTile = plotXY(tCity[0], tCity[1], iDX, iDY)
			if pTile.isNone() or (pTile.isCity() and (iDX != 0 or iDY != 0)):
				continue
			iCulture = pTile.getCulture(iFrom)
			if iCulture <= 0:
				continue
			iDist = distance(pTile.getX(), pTile.getY(), tCity)
			bOther = False
			for t in lNear:
				if distance(pTile.getX(), pTile.getY(), t) < iDist:
					bOther = True
			if not bOther:
				pTile.changeCulture(iTo, iCulture, False)
				pTile.setCulture(iFrom, 0, True)

def swapCity(tCity, iNew, lKept, lCities):
	'Returns True if the city changed hands'
	iMoved = evict(tCity, iNew, lKept)
	pPlot = plotOf(tCity)
	# build 37 (Tigran, 2 Jan 2027: "DO NOT give each city KMT gets or holds after VJ those 2 free Infantries, Don't do it for anyone"):
	# no new guards; one of the new owner's own defenders moves in (WW2CityClaims.ww2RelocateGuard)
	if not WW2CityClaims.ww2ReturnCity(pPlot, iNew, "map of 1946 (%d units went home first)" % iMoved, True):
		return False
	pPlot.getPlotCity().setScriptData("") # a handover date set for the old holder is void
	return True

def japanGoesHome(lHome):
	'''Every Japanese land unit and plane outside the home islands goes to the home cities, spread evenly. Units aboard ships stay
	aboard, ships stay where they are. Returns how many went.'''
	if len(lHome) == 0:
		return 0
	lAreas = [plotOf(t).getArea() for t in lHome]
	lUnits = []
	(pUnit, iIter) = gc.getPlayer(JAPAN).firstUnit(False)
	while pUnit:
		if not pUnit.isDead() and not pUnit.isCargo() and pUnit.getDomainType() in (DomainTypes.DOMAIN_LAND, DomainTypes.DOMAIN_AIR):
			if pUnit.plot().getArea() not in lAreas:
				lUnits.append(pUnit)
		(pUnit, iIter) = gc.getPlayer(JAPAN).nextUnit(iIter, False)
	iNext = 0
	for pUnit in lUnits:
		tTo = lHome[iNext % len(lHome)]
		for i in range(len(lHome)):
			t = lHome[(iNext + i) % len(lHome)]
			if fits(pUnit, t):
				tTo = t
				break
		moveTo(pUnit, tTo)
		iNext += 1
	return len(lUnits)

def isInfantry(pUnit):
	return pUnit.getUnitCombatType() == gc.getInfoTypeForString("UNITCOMBAT_GUN") and pUnit.canFight() and pUnit.canDefend(pUnit.plot())

def ownLandUnits(pUnit):
	'How many land units of its nation stand on its tile'
	iCount = 0
	pPlot = pUnit.plot()
	for i in range(pPlot.getNumUnits()):
		pOther = pPlot.getUnit(i)
		if pOther.getOwner() == pUnit.getOwner() and pOther.getDomainType() == DomainTypes.DOMAIN_LAND and not pOther.isCargo():
			iCount += 1
	return iCount

def occupyJapan():
	'''The occupation of Japan, with troops that exist: the 25th Division to Osaka, the 24th to Nagasaki, one more American division each
	to TOKYO and Sapporo, a Commonwealth one to Hiroshima. Nobody leaves a tile with fewer than three land units (the 24th and 25th: the
	last defender stays). Returns what happened, for the log.'''
	lNews = []
	lSent = []
	for (tCity, iFrom, szName) in ((OSAKA, AMERICA, "Tropic Lightning"), ((57, 75), AMERICA, "'Victory' Division"), (TOKYO, AMERICA, ""), ((68, 88), AMERICA, ""), ((59, 77), BRITAIN, "")):
		pPlot = plotOf(tCity)
		if not pPlot.isCity() or not gc.getPlayer(iFrom).isAlive() or pPlot.getOwner() != JAPAN:
			continue
		pBest = None
		tBest = None
		(pUnit, iIter) = gc.getPlayer(iFrom).firstUnit(False)
		while pUnit:
			if not pUnit.isDead() and not pUnit.isCargo() and pUnit.getID() not in lSent and pUnit.getDomainType() == DomainTypes.DOMAIN_LAND and isInfantry(pUnit):
				szOwn = pUnit.getNameKey()
				bNamed = (szOwn.find("Tropic Lightning") >= 0 or szOwn.find("'Victory' Division") >= 0)
				if szName:
					bGood = (szOwn.find(szName) >= 0 and ownLandUnits(pUnit) >= 2)
				else:
					bGood = (not bNamed and ownLandUnits(pUnit) >= 3)
				if bGood and pUnit.canEnterArea(pPlot.getTeam(), pPlot.area(), False):
					tValue = (-distance(pUnit.getX(), pUnit.getY(), tCity), pUnit.baseCombatStr())
					if pBest is None or tValue > tBest:
						pBest = pUnit
						tBest = tValue
			(pUnit, iIter) = gc.getPlayer(iFrom).nextUnit(iIter, False)
		if pBest is not None:
			lSent.append(pBest.getID())
			moveTo(pBest, tCity)
			lNews.append("%s to %d,%d" % (pBest.getName().encode("ascii", "replace"), tCity[0], tCity[1]))
	return ", ".join(lNews)

def movePalace(iPlayer):
	'''The nation's Palace goes to its seat of government of 1946 if it holds it. Without this the game puts the Palace of a nation
	that lost its capital in its biggest city, and leaves it there when the capital comes back. Returns the move for the log, or "".'''
	pPlayer = gc.getPlayer(iPlayer)
	iPalace = gc.getInfoTypeForString("BUILDING_PALACE")
	if iPalace < 0 or not pPlayer.isAlive() or pPlayer.getNumCities() == 0:
		return ""
	pSeat = None
	for t in CAPITALS_1946.get(iPlayer, ()):
		if pSeat is None and plotOf(t).isCity() and plotOf(t).getOwner() == iPlayer:
			pSeat = plotOf(t).getPlotCity()
	lOld = []
	(pCity, iIter) = pPlayer.firstCity(False)
	while pCity:
		if pCity.getNumRealBuilding(iPalace) > 0:
			lOld.append(pCity)
		(pCity, iIter) = pPlayer.nextCity(iIter, False)
	if pSeat is None:
		if len(lOld) > 0:
			return ""
		pPlayer.findNewCapital()
		return "player %d: biggest city" % iPlayer
	if len(lOld) == 1 and lOld[0].getID() == pSeat.getID():
		return ""
	for pCity in lOld:
		if pCity.getID() != pSeat.getID():
			pCity.setNumRealBuilding(iPalace, 0)
	# taken out and put back if it is there already, because the game notes the capital when the Palace arrives
	pSeat.setNumRealBuilding(iPalace, 0)
	pSeat.setNumRealBuilding(iPalace, 1)
	return "player %d: %s" % (iPlayer, pSeat.getName().encode("ascii", "replace"))

def closeCamps():
	'''Tigran (29 Dec 2026): "All Japanese held POWs and Detention Barracks for USA team and Japan disappear with no workers for post
	1946 Japanese and American team." Once, right after the map of 1946, also in a game where that map was drawn before this rule: a
	city that came from Japan with its camp still gives its new owner the Repats.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_CAMPS) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_CAMPS, iTurn)
	iClosed = 0
	iRepats = 0
	for t in listCities():
		pCity = plotOf(t).getPlotCity()
		if not WW2CityClaims.ww2HasCamp(pCity):
			continue
		if pCity.getOwner() in WW2CityClaims.NO_REPATS or pCity.getPreviousOwner() == JAPAN:
			iClosed += 1
			if WW2CityClaims.ww2CloseCamp(plotOf(t)):
				iRepats += 1
	iPow = gc.getInfoTypeForString("UNIT_POW")
	lPow = []
	(pUnit, iIter) = gc.getPlayer(JAPAN).firstUnit(False)
	while pUnit:
		if pUnit.getUnitType() == iPow and not pUnit.isDead():
			lPow.append(pUnit)
		(pUnit, iIter) = gc.getPlayer(JAPAN).nextUnit(iIter, False)
	for pUnit in lPow:
		pUnit.kill(False, -1)
	CvUtil.pyPrint("WW2 turn %d: map of 1946: %d Detention Camps closed, %d Repats, %d Allied POWs of Japan went home" % (iTurn, iClosed, iRepats, len(lPow)))

def fortOwner(x, y, iHolder, lOwners):
	'''Who should hold the Fort or Radar Station at (x,y): the holder of the nearest city in lOwners [(x, y, owner)]. If cities of
	several nations are equally near, the present holder if it is one of them. What one China holds next to a city of the other is
	left alone, they are still at war.'''
	if (x, y) in FORTS_1946 and gc.getPlayer(FORTS_1946[(x, y)]).isAlive():
		return FORTS_1946[(x, y)]
	iBest = 9999
	lNearest = []
	for (iCX, iCY, iOwner) in lOwners:
		iDist = distance(x, y, (iCX, iCY))
		if iDist < iBest:
			iBest = iDist
			lNearest = []
		if iDist == iBest:
			lNearest.append(iOwner)
	if len(lNearest) > 1 and JAPAN in lNearest: # south Korea, as near to Nagasaki as to Seoul: Japan keeps nothing abroad
		lNearest = [i for i in lNearest if i != JAPAN] or [JAPAN]
	if len(lNearest) == 0 or iHolder in lNearest:
		return iHolder
	if iHolder in (KMT, PRC) and lNearest[0] in (KMT, PRC):
		return iHolder
	return lNearest[0]

def settleForts():
	'''Tigran (29 Dec 2026): "check for any wrongly owned forts and radar stations (such as Munda) and give it back according with 1946
	map". They keep their tile whatever the culture around it, so the cities' new borders didn't move those farther than two tiles
	from a city. Once, also in a game where the map of 1946 was drawn before this rule. Troops of a nation that may not stay go home.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_FORTS) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_FORTS, iTurn)
	lOwners = [(t[0], t[1], plotOf(t).getOwner()) for t in listCities()]
	lTypes = (gc.getInfoTypeForString("IMPROVEMENT_FORT"), gc.getInfoTypeForString("IMPROVEMENT_RADAR_STATION"))
	pMap = gc.getMap()
	iAll = 0
	iLeft = 0
	lDone = []
	for i in range(pMap.numPlots()):
		pPlot = pMap.plotByIndex(i)
		if pPlot.getImprovementType() not in lTypes or pPlot.isCity():
			continue
		iAll += 1
		t = (pPlot.getX(), pPlot.getY())
		iHolder = pPlot.getOwner()
		iNew = fortOwner(t[0], t[1], iHolder, lOwners)
		if iNew == iHolder or iNew < 0:
			continue
		iTeam = gc.getPlayer(iNew).getTeam()
		for pUnit in unitsAt(t):
			if pUnit.isNone() or pUnit.isDead() or pUnit.isCargo() or pUnit.getTeam() == iTeam or pUnit.canEnterArea(iTeam, pPlot.area(), False):
				continue
			tHome = nearestHome(pUnit, lOwners)
			if tHome is not None:
				moveTo(pUnit, tHome)
				iLeft += 1
		pPlot.setOwnerNoUnitCheck(iNew)
		lDone.append("%d,%d %d>%d" % (t[0], t[1], iHolder, iNew))
	CvUtil.pyPrint("WW2 turn %d: map of 1946: %d of %d Forts and Radar Stations change hands (%s), %d units went home" % (iTurn, len(lDone), iAll, "; ".join(lDone), iLeft))

def giftCities():
	"Communist China's cities for the Soviet gift, best first: those in Manchuria and Rehe, else the capital, else any city"
	lCities = [t for t in MANCHURIA if plotOf(t).isCity() and plotOf(t).getOwner() == PRC]
	if len(lCities) > 0:
		return lCities
	pCapital = gc.getPlayer(PRC).getCapitalCity()
	if pCapital is not None and not pCapital.isNone():
		return [(pCapital.getX(), pCapital.getY())]
	return [t for t in listCities() if plotOf(t).getOwner() == PRC][:1]

def airRoom(tCity):
	pPlot = plotOf(tCity)
	iTeam = gc.getPlayer(PRC).getTeam()
	return pPlot.getPlotCity().getAirUnitCapacity(iTeam) - pPlot.countNumAirUnits(iTeam)

def sovietUnits(iUnit, iMax):
	'''Up to iMax Soviet units of this type in or near Manchuria, the nearest first. None from a person who plays the Soviet Union,
	none at sea, and never the last land unit of its tile.'''
	if gc.getPlayer(USSR).isHuman():
		return []
	lNear = []
	(pUnit, iIter) = gc.getPlayer(USSR).firstUnit(False)
	while pUnit:
		if pUnit.getUnitType() == iUnit and not pUnit.isDead() and not pUnit.isCargo():
			iDist = distance(pUnit.getX(), pUnit.getY(), MANCHURIA[0])
			if iDist <= GIFT_REACH:
				lNear.append((iDist, pUnit.getID(), pUnit))
		(pUnit, iIter) = gc.getPlayer(USSR).nextUnit(iIter, False)
	lNear.sort()
	lTaken = []
	lTiles = []
	for (iDist, iID, pUnit) in lNear:
		t = (pUnit.getX(), pUnit.getY())
		if pUnit.getDomainType() == DomainTypes.DOMAIN_LAND:
			if ownLandUnits(pUnit) - lTiles.count(t) < 2:
				continue
			lTiles.append(t)
		lTaken.append(pUnit)
		if len(lTaken) >= iMax:
			break
	return lTaken

def sovietGift():
	'''Tigran (29 Dec 2026): "suggest the ways to help PRC in planes or artillery. Maybe Soviets can gift some things before they get
	expelled?", and "Yes" to 6 Artillery, 2 Yak-9 and 2 Pe-2 from the Soviet army in Manchuria, topped up with new ones, and an Aircraft
	Plant in Mukden or Harbin. Once, right after the map of 1946, also in a game where that map was drawn before this rule.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_GIFT) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_GIFT, iTurn)
	pMao = gc.getPlayer(PRC)
	pSoviet = gc.getPlayer(USSR)
	if not pMao.isAlive() or not pSoviet.isAlive() or gc.getTeam(pMao.getTeam()).isAtWar(pSoviet.getTeam()):
		return
	lCities = giftCities()
	if len(lCities) == 0:
		return
	lNews = []
	iNext = 0
	for (szUnit, iCount) in SOVIET_GIFT:
		iUnit = gc.getInfoTypeForString(szUnit)
		if iUnit < 0:
			continue
		lOld = sovietUnits(iUnit, iCount)
		bAir = (gc.getUnitInfo(iUnit).getDomainType() == DomainTypes.DOMAIN_AIR)
		for i in range(iCount):
			tTo = lCities[iNext % len(lCities)]
			if bAir: # the city with the most free places for planes, the first of them if equal
				tTo = lCities[0]
				for t in lCities[1:]:
					if airRoom(t) > airRoom(tTo):
						tTo = t
			else:
				iNext += 1
			pNew = pMao.initUnit(iUnit, tTo[0], tTo[1], UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
			if i < len(lOld):
				pNew.convert(lOld[i]) # keeps its experience and name; the Soviet unit is gone
				pNew.setDamage(0, -1)
		lNews.append("%d %s (%d from the Soviet army)" % (iCount, szUnit, len(lOld)))
	iPlant = gc.getInfoTypeForString("BUILDING_INDUSTRIAL_PARK")
	szPlant = "no Aircraft Plant, neither Mukden nor Harbin is Mao's"
	for t in PLANT_CITIES:
		if plotOf(t).isCity() and plotOf(t).getOwner() == PRC:
			pCity = plotOf(t).getPlotCity()
			if pCity.getNumRealBuilding(iPlant) <= 0:
				pCity.setNumRealBuilding(iPlant, 1)
			szPlant = "Aircraft Plant in %s" % pCity.getName().encode("ascii", "replace")
			break
	CvUtil.pyPrint("WW2 turn %d: Soviet gift to Communist China: %s; %s; cities %s" % (iTurn, ", ".join(lNews), szPlant, lCities))
	WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_SOVIET_GIFT", ()), "AS2D_POSITIVE_DINK")

def sovietOil():
	'''Tigran (29 Dec 2026): "Just place one Oil inside Soviet borderd PRC city indicating support". Build 37 (Tigran, 2 Jan 2027): the
	message tells of the Soviet barter trade (fuel for Manchurian soybeans and grain, as commerce so as not to break the treaty with
	the Nationalists) instead of Soviet engineers striking oil; the Oil itself is the same. An Oil on the city's own tile
	needs no well and no trade route. Not on the map before the victory, or Japan would have it. Once, with its own tag, so that a
	game that already had the gift of arms gets it too.
	Later the same day: "For AI only. Human player has to strike a deal with big brother." So nothing for a person who plays
	Communist China, also one who picked it in the victory window.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_OIL) >= 0:
		return
	pGame = gc.getGame()
	if pGame.getGameState() == int(GameStateTypes.GAMESTATE_OVER) and not pGame.isGameMultiPlayer():
		return # the victory window is not answered yet, so who plays Communist China is still open; asked again next turn
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_OIL, iTurn)
	pMao = gc.getPlayer(PRC)
	pSoviet = gc.getPlayer(USSR)
	if not pMao.isAlive() or not pSoviet.isAlive() or gc.getTeam(pMao.getTeam()).isAtWar(pSoviet.getTeam()):
		return
	if pMao.isHuman():
		CvUtil.pyPrint("WW2 turn %d: no Soviet oil: a person plays Communist China and has to trade for it" % iTurn)
		return
	lCities = [t for t in OIL_CITIES if plotOf(t).isCity() and plotOf(t).getOwner() == PRC]
	if len(lCities) == 0:
		lCities = giftCities()
	for t in lCities:
		if plotOf(t).getBonusType(-1) < 0: # never over another resource
			plotOf(t).setBonusType(gc.getInfoTypeForString("BONUS_OIL"))
			pCity = plotOf(t).getPlotCity()
			CvUtil.pyPrint("WW2 turn %d: Soviet oil for Communist China: 1 Oil in %s" % (iTurn, pCity.getName().encode("ascii", "replace")))
			WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_SOVIET_OIL", (pCity.getName(), )), "AS2D_POSITIVE_DINK")
			return

def tanksInChina():
	'''Japan's tanks near a Chinese city before the map of 1946 is drawn, as [(unit id, (x, y) of the nearest city)]. The nearest city
	of all on the same landmass counts, so tanks in Korea, Indochina or Burma are not in it. Not those aboard ships or led by a general.'''
	iArmor = gc.getInfoTypeForString("UNITCOMBAT_ARMOR")
	lCities = [(t, plotOf(t).getArea()) for t in listCities()]
	lTanks = []
	(pUnit, iIter) = gc.getPlayer(JAPAN).firstUnit(False)
	while pUnit:
		if pUnit.getUnitCombatType() == iArmor and not pUnit.isDead() and not pUnit.isCargo() and pUnit.getLeaderUnitType() < 0:
			iArea = pUnit.plot().getArea()
			lNear = [(distance(pUnit.getX(), pUnit.getY(), t), t) for (t, iCityArea) in lCities if iCityArea == iArea]
			if len(lNear) > 0:
				lTanks.append((pUnit.getID(), min(lNear)[1]))
		(pUnit, iIter) = gc.getPlayer(JAPAN).nextUnit(iIter, False)
	return lTanks

def leaveTanks(lTanks):
	'''Tigran (30 Dec 2026): "Make Japanese to leave some tanks stationed in China on the V-J to both sides according to final handover
	(erase their names)". lTanks comes from tanksInChina; each tank goes to the China that now holds its city, TANKS_MIN to TANKS_MAX for
	each. A China without any city that Japan held in 1941 gets none. Once, right after the map of 1946; a game where that map was
	drawn before this rule gets TANKS_MIN new ones each, because the old tanks went home. Also when a person plays Japan.
	Build 37 (Tigran, 2 Jan 2027: "Half of the KMT's tank budget will be American Stuart tanks instead of Japanese"): of the tanks
	Nationalist China gets, half (rounded down) are new American M3 Stuarts and the rest Japanese. Communist China's are unchanged.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_TANKS) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_TANKS, iTurn)
	pJapan = gc.getPlayer(JAPAN)
	iNewTank = gc.getInfoTypeForString("UNIT_TYPE97")
	iStuart = gc.getInfoTypeForString(KMT_STUART)
	dCount = {}
	lNews = []
	iStuarts = 0
	for iChina in (KMT, PRC):
		dCount[iChina] = 0
		pChina = gc.getPlayer(iChina)
		lCities = [t for t in TANK_CITIES if plotOf(t).isCity() and plotOf(t).getOwner() == iChina]
		if not pChina.isAlive() or len(lCities) == 0:
			lNews.append("player %d: none, it holds no city that was Japan's in 1941" % iChina)
			continue
		# one tank from every city before the second of any, the least experienced first
		dByCity = {}
		for (iID, t) in lTanks:
			pOld = pJapan.getUnit(iID)
			if pOld is None or pOld.isNone() or pOld.isDead() or not plotOf(t).isCity() or plotOf(t).getOwner() != iChina:
				continue
			dByCity.setdefault(t, []).append((pOld.getExperience(), iID))
		lPick = []
		for t in dByCity.keys():
			dByCity[t].sort()
			for i in range(len(dByCity[t])):
				lPick.append((i, dByCity[t][i], t))
		lPick.sort()
		iJapanese = TANKS_MAX
		iMin = TANKS_MIN
		if iChina == KMT and iStuart >= 0:
			iBudget = max(TANKS_MIN, min(len(lPick), TANKS_MAX))
			iStuarts = iBudget / 2
			iJapanese = iBudget - iStuarts
			iMin = iJapanese
		for (i, (iExperience, iID), t) in lPick[:iJapanese]:
			pOld = pJapan.getUnit(iID)
			pNew = pChina.initUnit(pOld.getUnitType(), t[0], t[1], UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
			pNew.convert(pOld) # keeps its experience and promotions; the Japanese unit is gone
			pNew.setName("") # no Japanese regiment in a Chinese army
			pNew.setDamage(0, -1)
			dCount[iChina] += 1
		iOld = dCount[iChina]
		while dCount[iChina] < iMin and iNewTank >= 0:
			t = lCities[(dCount[iChina] - iOld) % len(lCities)]
			pChina.initUnit(iNewTank, t[0], t[1], UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
			dCount[iChina] += 1
		if iChina == KMT:
			for i in range(iStuarts):
				t = lCities[i % len(lCities)]
				pChina.initUnit(iStuart, t[0], t[1], UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
		lNews.append("player %d: %d (%d from the Japanese army)" % (iChina, dCount[iChina], iOld))
	CvUtil.pyPrint("WW2 turn %d: Japan leaves tanks in China: %s; %d Japanese tanks stood there; %d American Stuarts for Nationalist China" % (iTurn, "; ".join(lNews), len(lTanks), iStuarts))
	if dCount[KMT] + dCount[PRC] > 0:
		WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_JAPAN_TANKS", (dCount[KMT], dCount[PRC])), "AS2D_POSITIVE_DINK")
	if iStuarts > 0:
		WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_KMT_STUARTS", (iStuarts, )), "AS2D_POSITIVE_DINK")

def japaneseManpower():
	'''Build 37 (Tigran, 2 Jan 2027: "Remove Japanese manpower from any city on the map, including Davao and Formosa on VJ"): once,
	right after the map of 1946, every city that is not Japan's loses its Japanese Manpower (RELIGION_JUDAISM), so nobody else raises
	Japanese infantry after the war. Japan's own cities keep it, and so does its holy city wherever it is.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_MANPOWER) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_MANPOWER, iTurn)
	iManpower = gc.getInfoTypeForString("RELIGION_JUDAISM")
	if iManpower < 0:
		return
	lGone = []
	for t in listCities():
		pCity = plotOf(t).getPlotCity()
		if pCity.getOwner() == JAPAN or not pCity.isHasReligion(iManpower) or pCity.isHolyCityByType(iManpower):
			continue
		pCity.setHasReligion(iManpower, False, False, False)
		lGone.append(pCity.getName().encode("ascii", "replace"))
	CvUtil.pyPrint("WW2 turn %d: map of 1946: Japanese Manpower gone from %d cities: %s" % (iTurn, len(lGone), ", ".join(lGone)))

# Lubang, where Second Lieutenant Onoda Hiroo held out until March 1974. The map has no island of its own for it: this is the
# north-east tip of the Mindoro islet south-west of MANILA, the land nearest to Lubang
LUBANG = (48, 53)
ONODA_UNIT = "UNIT_MACHINE_GUN" # Garrison '41
ONODA_PROMOTIONS = ("PROMOTION_GARRISON", "PROMOTION_GUERILLA1") # Immobile Garrison: he never left his island

def onodaHoldout():
	'''Build 37 (Tigran, 2 Jan 2027: "Leave one confused Japanese unit on Philippines", then "make it one Japanese GARRISON on
	Lubang"): once, right after Japan's army went home, one Japanese Garrison '41 stands on Lubang, immobile, named after Onoda.
	It is Japan's, so it is at peace with everyone (Japan is America's vassal, and a vassal may stand in its master's land), it only
	defends, and nothing counts it: the surrender and the peace count cities and ships, never land units abroad.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_ONODA) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_ONODA, iTurn)
	pJapan = gc.getPlayer(JAPAN)
	pPlot = plotOf(LUBANG)
	iUnit = gc.getInfoTypeForString(ONODA_UNIT)
	if not pJapan.isAlive() or iUnit < 0 or pPlot.isNone() or pPlot.isWater() or pPlot.isCity() or pPlot.isPeak():
		CvUtil.pyPrint("WW2 turn %d: no holdout on Lubang (Japan alive %d, tile %d,%d)" % (iTurn, pJapan.isAlive(), LUBANG[0], LUBANG[1]))
		return
	pUnit = pJapan.initUnit(iUnit, LUBANG[0], LUBANG[1], UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
	if pUnit is None or pUnit.isNone():
		return
	for szPromotion in ONODA_PROMOTIONS:
		iPromotion = gc.getInfoTypeForString(szPromotion)
		if iPromotion >= 0:
			pUnit.setHasPromotion(iPromotion, True)
	pUnit.setName(localText.getText("TXT_KEY_WW2_ONODA_NAME", ()))
	pUnit.finishMoves()
	CvUtil.pyPrint("WW2 turn %d: map of 1946: Onoda's Garrison holds out on Lubang (%d,%d), tile of player %d" % (iTurn, LUBANG[0], LUBANG[1], pPlot.getOwner()))
	WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_ONODA", ()), "AS2D_POSITIVE_DINK")

# build 37 (Tigran, 2 Jan 2027: "Add additional CPP culture to KMT cities on VJ according to your 1946 situation estimates"): the share
# of Communist culture in each city Nationalist China holds after the map of 1946, and on its tiles, in percent. A city or tile that
# has more already keeps it. Never as much as Nationalist China's own culture there, so no tile and no city changes hands by it.
# North China and Manchuria, where the Eighth Route Army and the Northeast army held the countryside around the cities, the most;
# the Yangtze, where the New Fourth Army had been, less; the south and Sichuan little; Formosa, Xinjiang and Tibet's border none.
COMMUNIST_SHARE = {
	(41, 86): 45, (48, 79): 45, (54, 90): 45, (51, 93): 45, (47, 86): 45, # Kalgan, Yantai, Harbin, Qiqihar, Rehe
	(51, 86): 40, (52, 88): 40, (40, 82): 40, (44, 83): 35, (42, 77): 35, # Mukden, Hsinking, Taiyuan, PEKING, Kaifeng
	(37, 77): 25, (46, 73): 20, (49, 73): 20, (41, 72): 20, (42, 70): 15, (39, 71): 15, # Sian, NANKING, SHANGHAI, Wuhan, Changsha, Changde
	(45, 69): 40, (39, 61): 30, (42, 66): 15, (38, 67): 10, (47, 69): 10, # Ruijin, Hainan (the Qiongya column), Canton, Kweilin, Foochow
	(34, 72): 10, (34, 67): 10, (32, 76): 5, (32, 80): 10, (33, 84): 10, (27, 78): 5, # CHUNGKING, Kunming, Chengdu, Lanchow, Ningsia, Sining
	(50, 66): 0, (29, 71): 0, (25, 75): 0, (21, 80): 0, (5, 84): 0, (15, 86): 0, (18, 91): 0, # Formosa, Kangting, Yushu, Xinjiang
}
COMMUNIST_SHARE_ELSE = 10 # any other city of Nationalist China
# both Chinas start the civil war with their own special unit, whatever their techs (Tigran: "their respective truck and cannon")
CHINA_SPECIALS = ((KMT, "UNIT_ARMORED_TRUCK"), (PRC, "UNIT_FLYING_THUNDER"))
# Communist China: a Garrison '44 with 2 experience in each of its cities, the city's garrison command ("Jingbei Silingbu")
JINGBEI_CLASS = "UNITCLASS_MACHINE_GUN_44"
JINGBEI_EXPERIENCE = 2
# the Koreans of the People's Liberation Army (the Yi Hong-gwang Detachment). North Korea is Soviet in 1946 and the Soviet border is
# closed to a nation at war, so they gather in the Communist city nearest to Pyongyang (in Pyongyang itself if it is Mao's)
PYONGYANG = (54, 82)
KOREAN_INFANTRY = ("UNIT_INFANTRY_3", ("PROMOTION_MARCH", ), 5, "TXT_KEY_WW2_KOREAN_INFANTRY") # Infantry '45
KOREAN_FLAK = ("UNITCLASS_FLAK", (), 0, "TXT_KEY_WW2_KOREAN_FLAK")
KOREAN_GARRISON = ("UNITCLASS_MACHINE_GUN_44", ("PROMOTION_MEDIC1", "PROMOTION_GARRISON"), 0, "TXT_KEY_WW2_KOREAN_GARRISON") # Garrison '44, Medic I, Immobile

# Build 37 patches (Tigran, 2 Jan 2027, "Yes to all" to five changes for a human Mao; "All I am asking is give war a chance"), all
# once at the civil war start (chinas1946), for people and the computer alike:
# Flak for Mao: one Flak in each of his cities, next to the Jingbei garrison (Chiang's bombers did the most damage in the civil war run)
MAO_FLAK_CLASS = "UNITCLASS_FLAK"
# Yantai dug in: Fortifications (the mod's walls; Japan's Yantai has none on the map) if the city has none, and its Jingbei garrison
# starts fully fortified
YANTAI_WALLS_CLASS = "BUILDINGCLASS_FORTIFICATIONS"
# Communist culture around Yantai: on the city's 21 tiles Mao's culture becomes at least twice the largest other culture there, plus
# YANTAI_CULTURE_EXTRA, so the tiles are his. A tile nearer to another city is left to that city; Forts and Radar Stations keep
# their holder as always.
YANTAI_CULTURE_EXTRA = 20
# Hill forts for Mao: a Fort on a hill by Yenan and one by Yantai, his own tiles, if he holds that city. Both hills had a mine.
# 36,80: next to Yenan, on the way from Chiang's Sian (37,77). 47,78: next to Yantai, on the railroad from the south-west (the Yantai
# mine on 48,78, the old Tsingtao tile, stays).
MAO_FORTS = (((36, 80), (37, 81)), ((47, 78), YANTAI)) # (fort, the city it guards)

def yantaiDugIn(pGarrison):
	'Fortifications in Communist Yantai and its garrison fully fortified. Returns what was done, for the log.'
	pPlot = plotOf(YANTAI)
	if not pPlot.isCity() or pPlot.getOwner() != PRC:
		return "Yantai is not Mao's"
	pCity = pPlot.getPlotCity()
	lDone = []
	iClass = gc.getInfoTypeForString(YANTAI_WALLS_CLASS)
	if iClass >= 0:
		iWalls = gc.getCivilizationInfo(gc.getPlayer(PRC).getCivilizationType()).getCivilizationBuildings(iClass)
		if iWalls >= 0:
			if pCity.getNumRealBuilding(iWalls) > 0:
				lDone.append("walls kept")
			else:
				pCity.setNumRealBuilding(iWalls, 1)
				lDone.append("walls built")
	if pGarrison is not None and not pGarrison.isNone():
		pGarrison.setFortifyTurns(gc.getDefineINT("MAX_FORTIFY_TURNS"))
		lDone.append("garrison fortified %d turns" % pGarrison.getFortifyTurns())
	return "Yantai: " + ", ".join(lDone)

def yantaiCulture():
	"Mao's culture on Yantai's tiles; returns how many tiles he holds afterwards, for the log"
	pPlot = plotOf(YANTAI)
	if not pPlot.isCity() or pPlot.getOwner() != PRC:
		return "no Yantai culture: Yantai is not Mao's"
	lOthers = [t for t in listCities() if t != YANTAI and distance(YANTAI[0], YANTAI[1], t) <= 4]
	iAdded = 0
	iMine = 0
	iTiles = 0
	for iDX in range(-2, 3):
		for iDY in range(-2, 3):
			if abs(iDX) == 2 and abs(iDY) == 2:
				continue
			pTile = plotXY(YANTAI[0], YANTAI[1], iDX, iDY)
			if pTile.isNone() or (pTile.isCity() and (iDX != 0 or iDY != 0)):
				continue
			iDist = distance(pTile.getX(), pTile.getY(), YANTAI)
			bOther = False
			for t in lOthers:
				if distance(pTile.getX(), pTile.getY(), t) < iDist:
					bOther = True
			if bOther:
				continue
			iTiles += 1
			iMost = 0
			for iPlayer in range(gc.getMAX_PLAYERS()):
				if iPlayer != PRC:
					iMost = max(iMost, pTile.getCulture(iPlayer))
			iAdd = 2 * iMost + YANTAI_CULTURE_EXTRA - pTile.getCulture(PRC)
			if iAdd > 0:
				pTile.changeCulture(PRC, iAdd, True)
				iAdded += iAdd
			if pTile.getOwner() == PRC:
				iMine += 1
	return "Yantai culture: %d added, Mao holds %d of %d tiles" % (iAdded, iMine, iTiles)

def maoForts():
	'The two hill forts; returns what was done, for the log'
	iFort = gc.getInfoTypeForString("IMPROVEMENT_FORT")
	if iFort < 0:
		return "no forts: no IMPROVEMENT_FORT"
	iMaoTeam = gc.getPlayer(PRC).getTeam()
	lDone = []
	for (t, tCity) in MAO_FORTS:
		pPlot = plotOf(t)
		pCity = plotOf(tCity)
		if pPlot.isNone() or pPlot.isCity() or not pCity.isCity() or pCity.getOwner() != PRC:
			lDone.append("%d,%d skipped (city not Mao's)" % t)
			continue
		bEnemy = False
		for pUnit in unitsAt(t):
			if not pUnit.isNone() and not pUnit.isDead() and pUnit.getTeam() != iMaoTeam:
				bEnemy = True
		if bEnemy:
			lDone.append("%d,%d skipped (foreign units there)" % t)
			continue
		if pPlot.getImprovementType() != iFort:
			pPlot.setImprovementType(iFort)
		pPlot.setOwnerNoUnitCheck(PRC)
		lDone.append("%d,%d Fort of player %d" % (t[0], t[1], pPlot.getOwner()))
	return "hill forts: " + ", ".join(lDone)

def civUnit(iPlayer, szType):
	'A unit type by name, or the nation\'s own unit of a class (UNITCLASS_...); -1 if none'
	if szType.startswith("UNITCLASS_"):
		iClass = gc.getInfoTypeForString(szType)
		if iClass < 0:
			return -1
		return gc.getCivilizationInfo(gc.getPlayer(iPlayer).getCivilizationType()).getCivilizationUnits(iClass)
	return gc.getInfoTypeForString(szType)

def capitalOf(iPlayer):
	'(x, y) of the capital, else of the first city; None without a city'
	pPlayer = gc.getPlayer(iPlayer)
	pCity = pPlayer.getCapitalCity()
	if pCity is None or pCity.isNone():
		(pCity, iIter) = pPlayer.firstCity(False)
	if pCity is None or pCity.isNone():
		return None
	return (pCity.getX(), pCity.getY())

def addCommunistShare(pPlot, iShare):
	'''Communist culture on the plot up to iShare percent of all culture there, never as much as Nationalist China's own. Returns the
	culture added.'''
	iTotal = pPlot.countTotalCulture()
	iHave = pPlot.getCulture(PRC)
	iAdd = (iShare * iTotal - 100 * iHave) / (100 - iShare)
	iAdd = min(iAdd, pPlot.getCulture(KMT) - iHave - 1)
	if iAdd <= 0:
		return 0
	pPlot.changeCulture(PRC, iAdd, True)
	return iAdd

def communistCulture():
	'Returns the cities that got Communist culture, for the log'
	lNews = []
	if not gc.getPlayer(PRC).isAlive():
		return lNews
	for t in listCities():
		pPlot = plotOf(t)
		pCity = pPlot.getPlotCity()
		if pCity.getOwner() != KMT:
			continue
		iShare = COMMUNIST_SHARE.get(t, COMMUNIST_SHARE_ELSE)
		if iShare <= 0:
			continue
		# the city's own culture (the nationality in the city screen is its tile's, below)
		iTotal = 0
		for iPlayer in range(gc.getMAX_PLAYERS()):
			iTotal += pCity.getCulture(iPlayer)
		iAdd = (iShare * iTotal - 100 * pCity.getCulture(PRC)) / (100 - iShare)
		iAdd = min(iAdd, pCity.getCulture(KMT) - pCity.getCulture(PRC) - 1)
		if iAdd > 0:
			pCity.changeCulture(PRC, iAdd, False)
		iTiles = 0
		for iDX in range(-2, 3):
			for iDY in range(-2, 3):
				if abs(iDX) == 2 and abs(iDY) == 2:
					continue
				pTile = plotXY(t[0], t[1], iDX, iDY)
				if pTile.isNone() or pTile.getOwner() != KMT or (pTile.isCity() and (iDX != 0 or iDY != 0)):
					continue
				if addCommunistShare(pTile, iShare) > 0:
					iTiles += 1
		lNews.append("%s %d%% (%d tiles)" % (pCity.getName().encode("ascii", "replace"), iShare, iTiles))
	return lNews

def newUnit(iPlayer, iUnit, t, tPromotions, iExperience, szNameKey, eAI):
	pUnit = gc.getPlayer(iPlayer).initUnit(iUnit, t[0], t[1], eAI, DirectionTypes.DIRECTION_SOUTH)
	if pUnit is None or pUnit.isNone():
		return None
	for szPromotion in tPromotions:
		iPromotion = gc.getInfoTypeForString(szPromotion)
		if iPromotion >= 0:
			pUnit.setHasPromotion(iPromotion, True)
	if iExperience > 0:
		pUnit.setExperience(iExperience, -1)
	if szNameKey:
		pUnit.setName(localText.getText(szNameKey, ()))
	return pUnit

def koreanVolunteers():
	'''Tigran (2 Jan 2027): "Tens of thousands of ethnic Koreans enlisted in the People's Liberation Army (PLA), forming dedicated units
	like the Yi Hong-gwang Detachment. Represent it on VJ with regular Infantry 45 unit belonging to CCP with free March promotion and
	5 XP in Soviet North Korean city together with Flak and Garrison II", only the Garrison with Medic and the immobile promotion.
	Returns where they stand, or why not.'''
	tTo = None
	if plotOf(PYONGYANG).isCity() and plotOf(PYONGYANG).getOwner() == PRC:
		tTo = PYONGYANG
	else:
		iArea = plotOf(PYONGYANG).getArea()
		lNear = [(distance(t[0], t[1], PYONGYANG), t) for t in listCities() if plotOf(t).getOwner() == PRC and plotOf(t).getArea() == iArea]
		if len(lNear) > 0:
			lNear.sort()
			tTo = lNear[0][1]
	if tTo is None:
		return "no Korean volunteers: Communist China has no city on the mainland"
	lDone = []
	for (szType, tPromotions, iExperience, szName) in (KOREAN_INFANTRY, KOREAN_FLAK, KOREAN_GARRISON):
		iUnit = civUnit(PRC, szType)
		if iUnit >= 0 and newUnit(PRC, iUnit, tTo, tPromotions, iExperience, szName, UnitAITypes.UNITAI_CITY_DEFENSE) is not None:
			lDone.append(gc.getUnitInfo(iUnit).getType())
	return "Korean volunteers in %s: %s" % (plotOf(tTo).getPlotCity().getName().encode("ascii", "replace"), ", ".join(lDone))

def chinas1946():
	'''Build 37 (Tigran, 2 Jan 2027), the start of the Chinese civil war, once, right after the map of 1946 and the Soviet gift:
	Communist culture in Nationalist cities, the Armored Truck for Chiang and the Flying Thunder for Mao (Tigran: "Let both Chinas
	start after VJ with their respective truck and cannon even if they don't have tech for it"), a Garrison '44 with 2 experience
	named "<city> Jingbei Silingbu" in every city of Communist China ("CPP gets one Garrison 44 with 2 XP in every city they start
	civil war with"), and the Korean volunteers. For people and the computer alike. Tigran's goal: "being Mao is not fun and my goal
	to make it difficult but possible for human player first".'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_CHINAS) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_CHINAS, iTurn)
	lCulture = communistCulture()
	CvUtil.pyPrint("WW2 turn %d: civil war start: Communist culture in Nationalist cities: %s" % (iTurn, ", ".join(lCulture)))
	lSpecial = []
	for (iChina, szUnit) in CHINA_SPECIALS:
		t = capitalOf(iChina)
		iUnit = gc.getInfoTypeForString(szUnit)
		if gc.getPlayer(iChina).isAlive() and t is not None and iUnit >= 0:
			gc.getPlayer(iChina).initUnit(iUnit, t[0], t[1], UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
			lSpecial.append("%s at %d,%d" % (szUnit, t[0], t[1]))
	pMao = gc.getPlayer(PRC)
	lJingbei = []
	iGarrison = civUnit(PRC, JINGBEI_CLASS)
	iFlak = civUnit(PRC, MAO_FLAK_CLASS)
	iFlaks = 0
	pYantaiGarrison = None
	if pMao.isAlive() and iGarrison >= 0:
		for t in listCities():
			pCity = plotOf(t).getPlotCity()
			if pCity.getOwner() != PRC:
				continue
			# no accents in the name (Tigran: "no accents just in case it will break civ4")
			szCity = pCity.getName().encode("ascii", "ignore")
			pUnit = newUnit(PRC, iGarrison, t, (), JINGBEI_EXPERIENCE, "", UnitAITypes.UNITAI_CITY_DEFENSE)
			if pUnit is not None:
				pUnit.setName(localText.getText("TXT_KEY_WW2_JINGBEI_NAME", (szCity, )))
				lJingbei.append(szCity)
				if t == YANTAI:
					pYantaiGarrison = pUnit
			if iFlak >= 0 and newUnit(PRC, iFlak, t, (), 0, "", UnitAITypes.UNITAI_CITY_DEFENSE) is not None:
				iFlaks += 1
	szKoreans = koreanVolunteers()
	CvUtil.pyPrint("WW2 turn %d: civil war start: %s; Jingbei garrisons in %d cities (%s); %s" % (iTurn, ", ".join(lSpecial), len(lJingbei), ", ".join(lJingbei), szKoreans))
	if pMao.isAlive():
		try: # a mistake here must not stop the rest of the civil war start (the tag above is set, so it is not repeated)
			CvUtil.pyPrint("WW2 turn %d: civil war start for Mao: %d Flak; %s; %s; %s" % (iTurn, iFlaks, yantaiDugIn(pYantaiGarrison), yantaiCulture(), maoForts()))
		except:
			import traceback
			traceback.print_exc()
	if len(lJingbei) > 0:
		WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_CIVIL_WAR_START", (len(lJingbei), )), "AS2D_POSITIVE_DINK")

def expelNeutrals():
	'''Build 37 (Tigran, 2 Jan 2027: "Expel neutral forces out of China right after 1946 map is drawn even with open borders. Later
	neutrals can walk around as observers, just like with usual open borders"): once, right after the map of 1946 and the start of
	the civil war, every unit that can fight (and every ship with cargo) of a nation at peace with the China whose land, city, Fort or
	waters it stands in goes to its nation's nearest city, else its team's: a port for a ship, with its cargo, and room for a plane.
	Workers, spies, Great People and executives stay. A nation at war with a China is not neutral and stays. Afterwards the usual rules
	hold: with open borders their units may come back. Cost: one pass over the units of the other nations, once.'''
	import WW2Surrender
	if WW2Surrender.getTag(TAG_EXPEL) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_EXPEL, iTurn)
	lKept = [(t[0], t[1], plotOf(t).getOwner()) for t in listCities()]
	dTeams = {}
	for iChina in (KMT, PRC):
		if gc.getPlayer(iChina).isAlive():
			dTeams[iChina] = gc.getPlayer(iChina).getTeam()
	dGone = {}
	iStay = 0
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if iPlayer in (KMT, PRC) or not pPlayer.isAlive() or pPlayer.isBarbarian():
			continue
		lOut = []
		(pUnit, iIter) = pPlayer.firstUnit(False)
		while pUnit:
			if not pUnit.isDead() and not pUnit.isCargo() and (pUnit.canFight() or pUnit.getCargo() > 0):
				iOwner = pUnit.plot().getOwner()
				if iOwner in dTeams and not gc.getTeam(pPlayer.getTeam()).isAtWar(dTeams[iOwner]):
					lOut.append(pUnit)
			(pUnit, iIter) = pPlayer.nextUnit(iIter, False)
		for pUnit in lOut:
			tHome = nearestHome(pUnit, lKept)
			if tHome is None:
				iStay += 1
				continue
			moveTo(pUnit, tHome)
			dGone[iPlayer] = dGone.get(iPlayer, 0) + 1
	iGone = 0
	for iCount in dGone.values():
		iGone += iCount
	CvUtil.pyPrint("WW2 turn %d: foreign troops leave China: %d (by nation %s), %d have nowhere to go and stay" % (iTurn, iGone, dGone, iStay))
	if iGone > 0:
		WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_NEUTRALS_LEAVE_CHINA", (iGone, )), "AS2D_POSITIVE_DINK")

def run():
	'Called at the start of every turn after the war with Japan; does its work once'
	import WW2Surrender
	if gc.getGame().getGameState() == int(GameStateTypes.GAMESTATE_ON):
		return
	lTanks = []
	if WW2Surrender.getTag(TAG_MAP1946) < 0:
		try:
			lTanks = tanksInChina() # before the map sends Japan's troops home
		except:
			import traceback
			traceback.print_exc()
		drawMap()
	japaneseManpower() # build 37
	onodaHoldout() # build 37
	leaveTanks(lTanks)
	closeCamps()
	settleForts()
	sovietGift()
	chinas1946() # build 37
	expelNeutrals() # build 37
	sovietOil()
	import WW2Diplo1946
	WW2Diplo1946.run() # build 37 patches: the diplomacy of 1946, last, once the map and the gifts are done

def civilWarVictor():
	'''The China that won the civil war, or -1. Build 36 (Tigran, 30 Dec 2026): the Always Alive rule keeps a nation without
	cities in the game, so the war is over when one China has no city left and the other still has one. Only after the map
	of 1946 is drawn, and once per game: whoever takes "one more turn" after it plays on without a third end.'''
	import WW2Surrender
	if gc.getGame().getGameState() != int(GameStateTypes.GAMESTATE_EXTENDED):
		return -1
	if WW2Surrender.getTag(TAG_MAP1946) < 0 or WW2Surrender.getTag(TAG_CIVIL_WAR) >= 0:
		return -1
	iKMT = gc.getPlayer(KMT).getNumCities()
	iPRC = gc.getPlayer(PRC).getNumCities()
	if iKMT > 0 and iPRC == 0:
		return KMT
	if iPRC > 0 and iKMT == 0:
		return PRC
	return -1

def drawMap():
	global bSwapping
	import WW2Surrender
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_MAP1946, iTurn) # first, so that a mistake below cannot repeat every turn
	bSwapping = True
	try:
		redraw(iTurn)
	except:
		import traceback
		traceback.print_exc()
	bSwapping = False

def redraw(iTurn):
	import WW2Surrender
	lCities = listCities()
	bHoldsAny = False
	for t in INDIA_CITIES:
		if plotOf(t).isCity() and plotOf(t).getOwner() == INDIA:
			bHoldsAny = True
	bIndiaFree = isIndiaFree(iTurn, gc.getPlayer(INDIA).isHuman(), bHoldsAny)
	lKept = []
	lSwap = []
	for t in lCities:
		pCity = plotOf(t).getPlotCity()
		iHolder = pCity.getOwner()
		iNew = owner1946(t[0], t[1], iHolder, pCity.getOriginalOwner(), bIndiaFree)
		if iNew == PRC and (t in PRC_UNLESS_KMT or t in PRC_ALWAYS) and not gc.getPlayer(PRC).isAlive():
			iNew = KMT # no Communist China left to take it
		if iNew == iHolder or not gc.getPlayer(iNew).isAlive():
			lKept.append((t[0], t[1], iHolder))
		else:
			lSwap.append((t, iNew))
	CvUtil.pyPrint("WW2 turn %d: map of 1946: %d cities, %d change hands, India independent %d" % (iTurn, len(lCities), len(lSwap), bIndiaFree))
	bTokyo = False
	iDone = 0
	iHome = 0
	# Japan's own cities first, so that her army has somewhere to go
	for bJapan in (True, False):
		for (t, iNew) in lSwap:
			if (iNew == JAPAN) != bJapan:
				continue
			if swapCity(t, iNew, lKept, lCities):
				iDone += 1
				lKept.append((t[0], t[1], iNew))
				if t == TOKYO:
					bTokyo = True
		if bJapan:
			iHome = japanGoesHome([(x, y) for (x, y, iOwner) in lKept if iOwner == JAPAN and gc.getPlayer(JAPAN).isAlive()])
	# Japanese culture outside Japan becomes the new holder's, or its cities would stay restless; the Chinas' own cities are left alone
	lSwapped = [t for (t, iNew) in lSwap]
	for t in lCities:
		pPlot = plotOf(t)
		if pPlot.isCity() and pPlot.getOwner() != JAPAN and (t in lSwapped or pPlot.getOwner() not in (KMT, PRC)):
			moveCulture(t, JAPAN, pPlot.getOwner(), lCities)
	lPalaces = [movePalace(iPlayer) for iPlayer in range(JAPAN, FRANCE + 1)]
	CvUtil.pyPrint("WW2 turn %d: map of 1946: Palaces moved: %s" % (iTurn, ", ".join([sz for sz in lPalaces if sz])))
	szArmy = occupyJapan()
	szShip = "the battleship was not needed"
	if bTokyo:
		szShip = WW2Surrender.sendShip()
	CvUtil.pyPrint("WW2 turn %d: map of 1946 done: %d cities changed hands, %d Japanese units went home; occupation: %s; %s" % (iTurn, iDone, iHome, szArmy, szShip))
	if iDone > 0:
		WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_MAP_1946", (iDone, )), "AS2D_POSITIVE_DINK")
