## WWII in the Pacific+ (Tigranes, build 30): the harsher refusal of the Japanese Surrender event.
##
## Tigran (20 Dec 2026): "Knowing Hirohito the refusal means he was kidnapped or some fanatics took over,
## like those who had a failed coup ... entire empire might go into anarchy: while units play to bitter end
## economy and people do not." Then: "Make anarchy longer".
##
## Refusal = the Kyujo incident of 14-15 August 1945 succeeds:
##   1. Japan falls into anarchy for COUP_ANARCHY_TURNS turns (no production, growth or commerce; unit and
##      civic upkeep are also zero in anarchy, so the treasury does not drain and no unit strikes).
##   2. Then the fanatic regime, to the end of the game: hidden building BUILDING_FANATIC_REGIME in every
##      Japanese city (half the research, done in the DLL since build 34; gold -75%), and BUILDING_HOMELAND_MOBILIZATION in every
##      Japanese city on the home islands (Tokyo's landmass: Kyushu, Honshu, Hokkaido): -4 happiness.
##      Both buildings are never captured; a city Japan takes later gets them too (onCityAcquired).
##   3. The offer never comes back (the trigger is not recurring, and canTrigger checks TAG_REGIME too).
## Bug fix with it: the trigger counted only atomic bombs still alive, and a dropped bomb is used up.
## Build 36: it counts the American and British bombs that went off on a home-island city (homeBombs); the count of bombs
## built (game statistics and a counter of our own) is still used by WW2Peace.py.
##
## Cost: nothing per turn but a script-data lookup for Japan at the start and end of its turn; the city loop
## runs once, on refusal. No loop can run on: every loop is over a fixed list of cities or unit types.

from CvPythonExtensions import *
import CvUtil
import WW2CityClaims
import WW2Map1946 # build 36: every city goes to its owner of 1946 after an Allied victory
import WW2Unrest # build 32: unhappiness that ends by itself (the Myitkyina quest)
import WW2Inflation # build 37: post-war inflation

gc = CyGlobalContext()
localText = CyTranslator()

COUP_ANARCHY_TURNS = 12 # Tigran: "Make anarchy longer" (12 turns, about half a year at 2 turns a month)
JAPAN = 0
BOMB_OWNERS = (1, 2) # USA, Commonwealth
USSR = 5
HOME_ISLANDS_PLOT = (66, 78) # Tokyo; its landmass is the home islands

TAG_REGIME = "<WW2_FANATIC_REGIME>"
TAG_COUP_LEFT = "<WW2_COUP_LEFT=" # turn processings still to run in coup anarchy
TAG_ABOMBS = "<WW2_ABOMBS_BUILT=" # atomic bombs built by the USA and Britain (WW2Peace.py)
TAG_HOME_BOMBS = "<WW2_ALLIED_HOME_BOMBS=" # build 36: American and British bombs on a home-island city, kept by the DLL
TAG_SOVIETS = "<WW2_SOVIETS_TOOK_CITY=" # the turn the USSR first conquered a city from Japan

TAG_OCCUPIED_AGAIN = "<WW2_JAPAN_OCCUPIED_AGAIN=" # build 36: the turn a Japan that had broken free became America's vassal again
TAG_POSTWAR = "<WW2_JAPAN_POSTWAR=" # build 36: the turn the defeated Japan got Neutral Tech and its postwar civics
TAG_RELATIONS = "<WW2_JAPAN_RELATIONS=" # build 36: the turn the grudges of the war between Japan and the others ended
TAG_PEACE_CIVICS = "<WW2_PEACE_CIVICS=" # build 36: the turn the other nations got their peacetime civics
TAG_CHINA_TECHS = "<WW2_CHINA_TECHS=" # build 36: the turn the two Chinas got their allies' techs
TAG_CALCUTTA = "<WW2_CALCUTTA_INDIA=" # build 36: the turn CALCUTTA went to India
CALCUTTA = (17, 63)
TAG_THAI = "<WW2_THAI_CITIES=" # build 36: which of Thailand's cities are settled (1 BANGKOK, 2 Phuket, 4 Chiang Mai, 8 open borders)
THAI_CITIES = ((30, 56), (28, 50), (30, 61)) # Bangkok first
THAILAND = 8
KMT = 3
INDIA = 6
PRC = 7
# Japan after 1945: the 1947 constitution (Democracy; Article 25, public welfare; Article 9, no war), an ordinary army instead of
# the drafted one, and the rebuilding of its industry
POSTWAR_CIVICS = ("CIVIC_UNIVERSAL_SUFFRAGE", "CIVIC_BUREAUCRACY", "CIVIC_SLAVERY", "CIVIC_MERCANTILISM", "CIVIC_PAGANISM")
# the other nations' civics of 1946 (Tigran, 29 Dec 2026: "Adjust peace time civics for everyone except Chinas"): nobody stays in
# Mobilization. (player, side techs the civics need, civics)
PEACE_CIVICS = (
	(1, (), ("CIVIC_UNIVERSAL_SUFFRAGE", "CIVIC_BUREAUCRACY", "CIVIC_SERFDOM", "CIVIC_DECENTRALIZATION", "CIVIC_ORGANIZED_RELIGION")), # America: the consumer boom, the Truman Doctrine
	(2, ("TECH_NEUTRAL", ), ("CIVIC_UNIVERSAL_SUFFRAGE", "CIVIC_BUREAUCRACY", "CIVIC_SLAVERY", "CIVIC_MERCANTILISM", "CIVIC_ORGANIZED_RELIGION")), # Commonwealth: Attlee's welfare state, export drive
	(4, ("TECH_NEUTRAL", ), ("CIVIC_UNIVERSAL_SUFFRAGE", "CIVIC_BARBARISM", "CIVIC_SLAVERY", "CIVIC_MERCANTILISM", "CIVIC_ORGANIZED_RELIGION")), # Netherlands: conscripts sent to Java, reconstruction
	(5, ("TECH_NEUTRAL", ), ("CIVIC_HEREDITARY_RULE", "CIVIC_BUREAUCRACY", "CIVIC_TRIBALISM", "CIVIC_MERCANTILISM", "CIVIC_ORGANIZED_RELIGION")), # USSR: Stalin, the fourth Five-Year Plan
	(6, ("TECH_ALLIED", "TECH_NEUTRAL"), ("CIVIC_UNIVERSAL_SUFFRAGE", "CIVIC_BUREAUCRACY", "CIVIC_SLAVERY", "CIVIC_MERCANTILISM", "CIVIC_PAGANISM")), # India: Nehru's planning and non-alignment
	(8, ("TECH_ALLIED", "TECH_NEUTRAL"), ("CIVIC_UNIVERSAL_SUFFRAGE", "CIVIC_BUREAUCRACY", "CIVIC_SERFDOM", "CIVIC_DECENTRALIZATION", "CIVIC_PAGANISM")), # Thailand: the constitution of May 1946, rice trade
	(9, ("TECH_ALLIED", "TECH_NEUTRAL"), ("CIVIC_UNIVERSAL_SUFFRAGE", "CIVIC_BARBARISM", "CIVIC_SLAVERY", "CIVIC_MERCANTILISM", "CIVIC_ORGANIZED_RELIGION")), # France: Social Security, the Monnet Plan, Indochina
)

lBombUnits = None # unit types of UNITCLASS_ATOMIC, filled once

# Build 32 (Tigran, 23 Dec 2026: "I need to ensure Japan will reject the surrender"): an autorun started with
# -JapanRefuses (japanrefuses=1 in autorun.txt) sets this, and the AI Japan is then not offered the surrender,
# only the refusal, so a test game runs on to January 1950. The AI picks by a dice roll, 0-999 for surrender
# against 0-99 for refusal, so otherwise it refuses only about 1 time in 20. Not kept in saves: every start or
# load of a game clears it (CvWWIIEventManager.py), so other games keep the usual odds.
bAIMustRefuse = False

def canSurrenderBeChosen(iPlayer):
	'False only for the AI Japan in an autorun with -JapanRefuses; a person always has both choices'
	return not (bAIMustRefuse and iPlayer == JAPAN and not gc.getPlayer(iPlayer).isHuman())


def getTag(szTag):
	'Number stored after szTag in the game script data, or -1'
	szData = gc.getGame().getScriptData()
	i = szData.find(szTag)
	if i == -1:
		return -1
	j = szData.find(">", i)
	try:
		return int(szData[i + len(szTag):j])
	except:
		return -1

def setTag(szTag, iValue):
	'Stores szTag<iValue> in the game script data (replaces the old value); iValue < 0 removes it'
	szData = gc.getGame().getScriptData()
	i = szData.find(szTag)
	if i != -1:
		j = szData.find(">", i)
		szData = szData[:i] + szData[j + 1:]
	if iValue >= 0:
		szData = szData + "%s%d>" % (szTag, iValue)
	gc.getGame().setScriptData(szData)

def isRegime():
	return gc.getGame().getScriptData().find(TAG_REGIME) != -1


def bombUnits():
	global lBombUnits
	if lBombUnits is None:
		lBombUnits = []
		iClass = gc.getInfoTypeForString("UNITCLASS_ATOMIC")
		for iUnit in range(gc.getNumUnitInfos()):
			if gc.getUnitInfo(iUnit).getUnitClassType() == iClass:
				lBombUnits.append(iUnit)
	return lBombUnits

def onBombBuilt(pUnit):
	'Called from onUnitBuilt: counts an atomic bomb built by the USA or Britain'
	if pUnit.getOwner() in BOMB_OWNERS and pUnit.getUnitType() in bombUnits():
		setTag(TAG_ABOMBS, max(0, getTag(TAG_ABOMBS)) + 1)

def bombCounts():
	'(alive, built by the game statistics, our own counter) for the atomic bombs of the USA and Britain'
	iClass = gc.getInfoTypeForString("UNITCLASS_ATOMIC")
	iAlive = 0
	iBuilt = 0
	for iPlayer in BOMB_OWNERS:
		iAlive += gc.getPlayer(iPlayer).getUnitClassCount(iClass)
		for iUnit in bombUnits():
			iBuilt += CyStatistics().getPlayerNumUnitsBuilt(iPlayer, iUnit)
	return (iAlive, iBuilt, getTag(TAG_ABOMBS))

def countAtomicBombs():
	'Atomic bombs the USA and Britain have built, dropped or still hold: the largest of the three counts'
	(iAlive, iBuilt, iTag) = bombCounts()
	return max(iAlive, iBuilt, iTag)


## Build 30 (Tigran, 20 Dec: "Create helper"): the conditions of the Japanese Surrender event in one place.
## canTriggerJapaneseSurrender uses surrenderChecks, so the console helper shows exactly what the trigger tests:
##     import WW2Surrender as S; S.why()

SURRENDER_TURN = 110
# Build 36 (Tigran, 28 Dec 2026: "Japan with vassals owns 6 or less, Japan and vassals own 17 or more"): it no longer matters
# which victory cities. Those of Japan and of its vassals of the moment count together ("their are doing the bidding of their
# Master"), one number for this surrender (6 or fewer) and for America's peace (17 or more, WW2Peace.py). Builds 34 and 35
# asked for 14 named cities, so one Japanese outpost could keep a beaten Japan in the war.
# SURRENDER_MAX_CITIES has a copy for the AI in GlobalDefinesAlt.xml, WW2_AI_SURRENDER_MAX_CITIES: keep the two the same
SURRENDER_MAX_CITIES = 6
# the 20 victory cities, the same as tObjectivesList in CvWWIIEventManager.py; WW2Peace counts them too
VICTORY_CITIES = ((17, 63, "Calcutta"), (26, 58, "Rangoon"), (34, 43, "Singapore"), (34, 72, "Chungking"), (35, 36, "Batavia"),
	(44, 83, "Peking"), (46, 73, "Nanking"), (49, 55, "Manila"), (49, 73, "Shanghai"), (55, 68, "Okinawa"), (66, 78, "Tokyo"),
	(68, 67, "Iwo Jima"), (72, 58, "Saipan"), (74, 33, "Port Moresby"), (77, 9, "Sydney"), (87, 34, "Guadalcanal"),
	(93, 50, "Kwajalein"), (107, 70, "Midway"), (125, 63, "Pearl Harbor"), (158, 80, "San Francisco"))
SURRENDER_SHIP_CLASSES = ("UNITCLASS_CARRIER", "UNITCLASS_CARRIER_2", "UNITCLASS_MODERN_CARRIER",
	"UNITCLASS_BATTLESHIP", "UNITCLASS_BATTLESHIP_2", "UNITCLASS_BATTLESHIP_3")
SURRENDER_NOT_SHIPS = ("UNIT_CARRIER",) # Naval Air Stations share UNITCLASS_CARRIER but are bases (Tigran, 22 Dec 2026)
SURRENDER_MAX_SHIPS = 5
# Build 36 (Tigran, 30 Dec 2026: "surrender requires 2 drops on home islands"; first he asked for one): before, 2 bombs built
# were enough, dropped or not. How many are needed is WW2_SURRENDER_HOME_BOMBS in GlobalDefinesAlt.xml.

def homeBombs():
	'''American and British atomic bombs that went off on a home-island city. The DLL counts them (CvUnit::nuke). A game
	saved before this rule has no count until its next bomb there, so the cities are asked how many bombs ever hit them.'''
	iCount = getTag(TAG_HOME_BOMBS)
	if iCount >= 0:
		return iCount
	iCount = 0
	iHome = gc.getMap().plot(HOME_ISLANDS_PLOT[0], HOME_ISLANDS_PLOT[1]).getArea()
	for iPlayer in range(gc.getMAX_PLAYERS()):
		(pCity, iIter) = gc.getPlayer(iPlayer).firstCity(False)
		while pCity:
			if pCity.plot().getArea() == iHome:
				iCount += pCity.plot().getWW2NukeStrikes()
			(pCity, iIter) = gc.getPlayer(iPlayer).nextCity(iIter, False)
	return iCount

def bigShips():
	'Japan\'s carriers and battleships as a list of units, without the Naval Air Stations (same rule as ww2IsBigShip in the DLL)'
	lClasses = []
	for szClass in SURRENDER_SHIP_CLASSES:
		lClasses.append(gc.getInfoTypeForString(szClass))
	lNotShips = []
	for szUnit in SURRENDER_NOT_SHIPS:
		lNotShips.append(gc.getInfoTypeForString(szUnit))
	lShips = []
	pJapan = gc.getPlayer(JAPAN)
	(pUnit, iIter) = pJapan.firstUnit(False)
	while pUnit:
		if pUnit.getUnitClassType() in lClasses and not pUnit.getUnitType() in lNotShips:
			lShips.append(pUnit)
		(pUnit, iIter) = pJapan.nextUnit(iIter, False)
	return lShips

def sovietBlow():
	'''(passed, detail): has Japan lost a city to the USSR? Build 32 (Tigran, 23 Dec 2026: "Just add 'lost a city to
	Soviets'"): Tokyo's last hope was Soviet mediation. Any city counts, and it still counts after the USSR hands it to
	the PRC, or it is retaken or razed: onCityAcquired keeps the turn of the first one. A game from before this rule has
	no such turn, so the cities on the map are asked which nations ever owned them (only while the two are at war).'''
	iTurn = getTag(TAG_SOVIETS)
	if iTurn >= 0:
		return (True, "the first one fell on turn %d" % iTurn)
	if gc.getTeam(gc.getPlayer(USSR).getTeam()).isAtWar(gc.getPlayer(JAPAN).getTeam()):
		for iPlayer in range(gc.getMAX_PLAYERS()):
			(pCity, iIter) = gc.getPlayer(iPlayer).firstCity(False)
			while pCity:
				# a Soviet city from the start counts only once the USSR has it back from Japan
				if pCity.isEverOwned(JAPAN) and pCity.isEverOwned(USSR) and (iPlayer == USSR or pCity.getOriginalOwner() != USSR):
					return (True, "%s was taken" % pCity.getName())
				(pCity, iIter) = gc.getPlayer(iPlayer).nextCity(iIter, False)
	return (False, "none yet")

def japanVictoryCities():
	'The names of the victory cities that Japan and its vassals own now'
	iJapanTeam = gc.getPlayer(JAPAN).getTeam()
	lHeld = []
	for (iX, iY, szCity) in VICTORY_CITIES:
		pPlot = gc.getMap().plot(iX, iY)
		if pPlot.isCity():
			iTeam = gc.getPlayer(pPlot.getPlotCity().getOwner()).getTeam()
			if iTeam == iJapanTeam or gc.getTeam(iTeam).isVassal(iJapanTeam):
				lHeld.append(szCity)
	return lHeld

def surrenderChecks(bStopAtFail):
	'''[(condition, passed, detail)] for the Japanese Surrender event; with bStopAtFail it stops at the first
	failed condition (the trigger's own use, every Japanese turn). A few lookups and 20 plots; Japan's units
	are looped over only once the turn and the city count have passed.'''
	lChecks = []
	iTurn = gc.getGame().getGameTurn()
	lChecks.append(("Turn %d or later" % SURRENDER_TURN, iTurn >= SURRENDER_TURN, "turn %d" % iTurn))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	# build 32: in a game that goes on after a victory ("one more turn") a surrender has nothing left to decide
	bOpen = gc.getGame().getGameState() == int(GameStateTypes.GAMESTATE_ON)
	if bOpen:
		szOpen = "still open"
	else:
		szOpen = "the game was won or ended before"
	lChecks.append(("Nobody has won the game yet", bOpen, szOpen))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	bRegime = isRegime()
	if bRegime:
		szRegime = "Japan refused before: the fanatic regime rules"
	else:
		szRegime = "Japan has not refused"
	lChecks.append(("No earlier refusal", not bRegime, szRegime))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	lHeld = japanVictoryCities()
	lChecks.append(("Japan and its vassals own %d or fewer victory cities" % SURRENDER_MAX_CITIES, len(lHeld) <= SURRENDER_MAX_CITIES, "%d: %s" % (len(lHeld), ", ".join(lHeld))))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	iShips = len(bigShips())
	lChecks.append(("Japan has %d or fewer carriers and battleships" % SURRENDER_MAX_SHIPS, iShips <= SURRENDER_MAX_SHIPS, "%d (classes %s)" % (iShips, ", ".join(SURRENDER_SHIP_CLASSES))))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	iBombs = homeBombs()
	iNeed = gc.getDefineINT("WW2_SURRENDER_HOME_BOMBS")
	lChecks.append(("%d or more American or British atomic bombs went off on a home-island city" % iNeed, iBombs >= iNeed, "%d; %d built in all" % (iBombs, countAtomicBombs())))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	(bBlow, szBlow) = sovietBlow()
	lChecks.append(("Japan has lost a city to the USSR", bBlow, szBlow))
	return lChecks

def canSurrender():
	for (szName, bPass, szDetail) in surrenderChecks(True):
		if not bPass:
			return False
	return True

def why():
	'Console: prints each condition of the Japanese Surrender event with PASS or FAIL, and the ships that count'
	lLines = []
	for (szName, bPass, szDetail) in surrenderChecks(False):
		if bPass:
			szResult = "PASS"
		else:
			szResult = "FAIL"
		lLines.append("%s  %s: %s" % (szResult, szName, szDetail))
	pJapan = gc.getPlayer(JAPAN)
	for pUnit in bigShips():
		lLines.append("      counts: %s (%s) at %d,%d" % (pUnit.getName(), gc.getUnitClassInfo(pUnit.getUnitClassType()).getDescription(), pUnit.getX(), pUnit.getY()))
	lFired = []
	for szEvent in ("EVENT_JAPANESE_SURRENDER_1", "EVENT_JAPANESE_SURRENDER_2"):
		iEvent = gc.getInfoTypeForString(szEvent)
		if iEvent >= 0 and pJapan.getEventOccured(iEvent) is not None:
			lFired.append(szEvent)
	if len(lFired) > 0:
		lLines.append("Already fired this game: %s (it never comes again)" % ", ".join(lFired))
	else:
		lLines.append("Not fired yet this game. It is checked at the start of Japan's turn, only while every line above says PASS.")
	for szLine in lLines:
		print szLine


def addRegimeBuildings(pCity):
	'The fanatic regime in one Japanese city; the home islands also get the mobilization'
	iRegime = gc.getInfoTypeForString("BUILDING_FANATIC_REGIME")
	iHome = gc.getInfoTypeForString("BUILDING_HOMELAND_MOBILIZATION")
	if iRegime >= 0:
		pCity.setNumRealBuilding(iRegime, 1)
	if iHome >= 0 and pCity.plot().getArea() == gc.getMap().plot(HOME_ISLANDS_PLOT[0], HOME_ISLANDS_PLOT[1]).getArea():
		pCity.setNumRealBuilding(iHome, 1)
		return 1
	return 0

# The coup anarchy is kept as a count of turn processings still to run in anarchy (TAG_COUP_LEFT), not as a
# turn number, so it does not matter when the choice was made. Japan's onBeginPlayerTurn and onEndPlayerTurn
# both fire inside CvPlayer::doTurn, the processing at the END of a player's turn: begin -> gold, research,
# cities (no production or growth in anarchy) -> anarchy counted down -> events (an AI makes its event choice
# here) -> end. A human makes the choice when the pop-up shows, outside that processing.

def applyRefusal(iPlayer):
	'EVENT_JAPANESE_SURRENDER_2: the war faction seizes the Imperial Palace'
	pPlayer = gc.getPlayer(iPlayer)
	iTurn = gc.getGame().getGameTurn()
	setTag(TAG_COUP_LEFT, COUP_ANARCHY_TURNS)
	if gc.getGame().getScriptData().find(TAG_REGIME) == -1:
		gc.getGame().setScriptData(gc.getGame().getScriptData() + TAG_REGIME)
	iNeed = COUP_ANARCHY_TURNS - pPlayer.getAnarchyTurns()
	if iNeed > 0:
		pPlayer.changeAnarchyTurns(iNeed)
	iCities = 0
	iHome = 0
	(pCity, iter) = pPlayer.firstCity(False)
	while pCity:
		iHome += addRegimeBuildings(pCity)
		iCities += 1
		(pCity, iter) = pPlayer.nextCity(iter, False)
	CvUtil.pyPrint("WW2 turn %d: Japan refused to surrender (coup): anarchy %d turns; fanatic regime in %d cities, %d on the home islands; Allied atomic bombs built %d, on home-island cities %d" % (iTurn, pPlayer.getAnarchyTurns(), iCities, iHome, countAtomicBombs(), homeBombs()))

def keepCoupAnarchy(pPlayer, iLeft, iTurn):
	'Anarchy can be cut short only by a golden age (CvPlayer::changeGoldenAgeTurns wipes it); put it back'
	if pPlayer.getAnarchyTurns() < iLeft:
		CvUtil.pyPrint("WW2 turn %d: coup anarchy put back to %d turns (was %d)" % (iTurn, iLeft, pPlayer.getAnarchyTurns()))
		pPlayer.changeAnarchyTurns(iLeft - pPlayer.getAnarchyTurns())

def logSurrender(iTurn):
	'Every 5 turns from turn 90: one log line with what still stands between Japan and surrender'
	if iTurn < 90 or iTurn % 5 != 0:
		return
	lMissing = []
	for (szName, bPass, szDetail) in surrenderChecks(False):
		if not bPass:
			lMissing.append("%s [%s]" % (szName, szDetail.split(" (classes")[0]))
	if not lMissing:
		lMissing.append("nothing")
	CvUtil.pyPrint("WW2 surrender turn %d: still missing: %s" % (iTurn, "; ".join(lMissing)))

def onBeginPlayerTurn(iTurn, iPlayer):
	'Start of Japan\'s turn processing: this processing runs in anarchy and uses up one coup turn'
	# build 32: called from here because this runs at the start of every player's turn
	WW2Unrest.onBeginPlayerTurn(iTurn)
	if iPlayer == KMT and hasSurrendered():
		kmtLeavesDraft("start of its turn") # build 37: should it have the draft again
	if iPlayer != JAPAN:
		return
	logSurrender(iTurn)
	iLeft = getTag(TAG_COUP_LEFT)
	if iLeft <= 0:
		return
	keepCoupAnarchy(gc.getPlayer(iPlayer), iLeft, iTurn)
	setTag(TAG_COUP_LEFT, iLeft - 1)

def onEndPlayerTurn(iTurn, iPlayer):
	'End of Japan\'s turn processing: the anarchy left matches the coup turns left; the tag goes when none are left'
	if iPlayer != JAPAN:
		return
	iLeft = getTag(TAG_COUP_LEFT)
	if iLeft < 0:
		return
	if iLeft == 0:
		setTag(TAG_COUP_LEFT, -1)
		CvUtil.pyPrint("WW2 turn %d: coup anarchy over; the fanatic regime rules Japan" % iTurn)
		return
	keepCoupAnarchy(gc.getPlayer(iPlayer), iLeft, iTurn)

def onGoldenAge(iPlayer):
	'A golden age wipes anarchy: put the coup anarchy back at once'
	if iPlayer != JAPAN:
		return
	iLeft = getTag(TAG_COUP_LEFT)
	if iLeft > 0:
		keepCoupAnarchy(gc.getPlayer(iPlayer), iLeft, gc.getGame().getGameTurn())

def onCityAcquired(iPreviousOwner, iNewOwner, pCity, bConquest):
	if iPreviousOwner == JAPAN and iNewOwner == USSR and bConquest and getTag(TAG_SOVIETS) < 0:
		setTag(TAG_SOVIETS, gc.getGame().getGameTurn())
		CvUtil.pyPrint("WW2 turn %d: Japan loses its first city to the USSR: %s (%d,%d)" % (gc.getGame().getGameTurn(), pCity.getName(), pCity.getX(), pCity.getY()))
	if iNewOwner == JAPAN and isRegime():
		addRegimeBuildings(pCity)


## Build 32 (Tigran, 24 Dec 2026): Japan accepted the surrender, America won, MacArthur came to TOKYO, and the diplomacy
## screen still showed everybody at war. "Lets specify what should happen upon Japan losing in any way: peace is granted
## with Japan becoming American vassal and getting Allied Tech, so she can switch her civics. Only then MacArthur arrives,
## together with some battleship in Tokyo (Missouri would be nice touch if still afloat)".
## endWar does all of it, once a game, just BEFORE setWinner: setWinner itself moves MacArthur (doWW2MacArthurTokyo in the
## DLL, which wants TAG_SURRENDERED) and an autorun makes its final save there. It is called on every road to an Allied
## victory: the surrender event, all 20 victory cities (onBeginGameTurn) and January 1950 (beforeVictoryTest).
## The two Chinas stay at war with each other: that war is not Japan's.

AMERICA = 1
TAG_SURRENDERED = "<WW2_JAPAN_SURRENDERED=" # the turn the war with Japan ended; the DLL reads it too
MISSOURI = "USS Missouri" # the name applyUSBB9 gives her on turn 93
BATTLESHIP_CLASSES = ("UNITCLASS_BATTLESHIP", "UNITCLASS_BATTLESHIP_2", "UNITCLASS_BATTLESHIP_3")

def hasSurrendered():
	'The war with Japan is over (endWar has run)'
	return getTag(TAG_SURRENDERED) >= 0

def tellAll(szText, szSound):
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, True, 20, szText, szSound, InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT")), HOME_ISLANDS_PLOT[0], HOME_ISLANDS_PLOT[1], True, True)

def makePeaceAll(iTeam, iExceptTeam):
	'Peace between iTeam and every nation it is at war with, but not iExceptTeam (-1 = nobody) and not the barbarians'
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		iOther = pPlayer.getTeam()
		if pPlayer.isAlive() and iOther != iTeam and iOther != iExceptTeam and gc.getTeam(iTeam).isAtWar(iOther):
			gc.getTeam(iTeam).makePeace(iOther)

def endRegime():
	'The occupation sweeps away the fanatic regime of an earlier refusal, and what is left of its coup anarchy'
	if not isRegime():
		return
	pJapan = gc.getPlayer(JAPAN)
	gc.getGame().setScriptData(gc.getGame().getScriptData().replace(TAG_REGIME, ""))
	if getTag(TAG_COUP_LEFT) >= 0:
		setTag(TAG_COUP_LEFT, -1)
		if pJapan.getAnarchyTurns() > 0:
			pJapan.changeAnarchyTurns(-pJapan.getAnarchyTurns())
	for szBuilding in ("BUILDING_FANATIC_REGIME", "BUILDING_HOMELAND_MOBILIZATION"):
		iBuilding = gc.getInfoTypeForString(szBuilding)
		if iBuilding < 0:
			continue
		(pCity, iIter) = pJapan.firstCity(False)
		while pCity:
			pCity.setNumRealBuilding(iBuilding, 0)
			(pCity, iIter) = pJapan.nextCity(iIter, False)

def surrenderShip():
	'USS Missouri if she is afloat, else the strongest American battleship (the least damaged of equals), else None'
	lClasses = [gc.getInfoTypeForString(szClass) for szClass in BATTLESHIP_CLASSES]
	pBest = None
	tBest = None
	(pUnit, iIter) = gc.getPlayer(AMERICA).firstUnit(False)
	while pUnit:
		if pUnit.getUnitClassType() in lClasses and not pUnit.isDead():
			tValue = (pUnit.getNameKey() == MISSOURI, pUnit.baseCombatStr(), -pUnit.getDamage())
			if pBest is None or tValue > tBest:
				pBest = pUnit
				tBest = tValue
		(pUnit, iIter) = gc.getPlayer(AMERICA).nextUnit(iIter, False)
	return pBest

def sendShip():
	'''The battleship drops anchor in TOKYO, where MacArthur is about to arrive. Like him she stays away from a Soviet
	TOKYO, and from one whose owner lets no American ship in. Returns what happened, for the log.'''
	(iX, iY) = HOME_ISLANDS_PLOT
	pPlot = gc.getMap().plot(iX, iY)
	if not pPlot.isCity():
		return "no ship: TOKYO is gone"
	if not gc.getPlayer(AMERICA).isAlive():
		return "no ship: America is gone"
	pShip = surrenderShip()
	if pShip is None:
		return "no ship: America has no battleship left"
	if pPlot.getOwner() == USSR or not pShip.canEnterArea(pPlot.getTeam(), pPlot.area(), False):
		return "no ship: TOKYO is held by player %d" % pPlot.getOwner()
	szName = pShip.getNameKey() # her own name, without the class that getName adds
	if not szName:
		szName = pShip.getName()
	if pShip.getX() != iX or pShip.getY() != iY:
		pShip.setXY(iX, iY, False, True, False)
	pShip.finishMoves()
	tellAll(localText.getText("TXT_KEY_WW2_SURRENDER_SHIP", (szName, )), "AS2D_POSITIVE_DINK")
	return "%s is in TOKYO" % szName.encode("ascii", "replace")

def endWar(szHow):
	'''Japan has lost, whichever way. In this order: peace for Japan and its vassals with everybody else, the vassals go
	free, Japan becomes America's vassal (that deal also ends the war with America's team, and lets American units stay
	in Japan), Allied Tech, the battleship. MacArthur follows in setWinner.'''
	if hasSurrendered():
		return
	iTurn = gc.getGame().getGameTurn()
	setTag(TAG_SURRENDERED, iTurn)
	iJapanTeam = gc.getPlayer(JAPAN).getTeam()
	iUSTeam = gc.getPlayer(AMERICA).getTeam()
	pJapanTeam = gc.getTeam(iJapanTeam)
	bJapan = gc.getPlayer(JAPAN).isAlive()

	# Thailand, and Vichy France until March 1945. First, while they are still in the war on Japan's side: America's new
	# vassal would otherwise have to declare war on them
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		iTeam = gc.getPlayer(iPlayer).getTeam()
		if iPlayer != JAPAN and gc.getPlayer(iPlayer).isAlive() and gc.getTeam(iTeam).isVassal(iJapanTeam):
			makePeaceAll(iTeam, -1)
			pJapanTeam.freeVassal(iTeam) # ends the deal, if there is one
			if gc.getTeam(iTeam).isVassal(iJapanTeam): # a vassal from the map has no deal
				gc.getTeam(iTeam).setVassal(iJapanTeam, False, False)

	if bJapan and gc.getPlayer(AMERICA).isAlive():
		makePeaceAll(iJapanTeam, iUSTeam)
		gc.getTeam(iUSTeam).assignVassal(iJapanTeam, True)
	if bJapan:
		makePeaceAll(iJapanTeam, -1) # nothing is left to end, unless America is gone
		endRegime()
		pJapanTeam.setHasTech(gc.getInfoTypeForString("TECH_ALLIED"), True, JAPAN, False, False)
		tellAll(localText.getText("TXT_KEY_WW2_JAPAN_PEACE", ()), "AS2D_WELOVEKING")
		postwarJapan()
		macArthurJapan()
		forgetWar()
	peaceCivics()
	shareChinaTechs()
	kmtLeavesDraft("V-J Day") # build 37
	kmtDemobilizes() # build 37
	szShip = sendShip()

	lWars = []
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if bJapan and gc.getPlayer(iPlayer).isAlive() and pJapanTeam.isAtWar(gc.getPlayer(iPlayer).getTeam()):
			lWars.append(iPlayer)
	CvUtil.pyPrint("WW2 turn %d: the war with Japan ends (%s): Japan alive %d, vassal of America %d, still at war with players %s; %s" % (iTurn, szHow, bJapan, pJapanTeam.isVassal(iUSTeam), lWars, szShip))

def postwarJapan():
	'''Build 36 (Tigran, 29 Dec 2026: "give defeated Japan Neutral tech so they can be set on Isolationism. apply real life
	civics if player continues"): once, Neutral Tech and the civics Japan really had after the war, at once and without anarchy.
	A person can change them later; a computer Japan keeps them (CvPlayerAI::AI_doCivics).'''
	pJapan = gc.getPlayer(JAPAN)
	if getTag(TAG_POSTWAR) >= 0 or not pJapan.isAlive():
		return
	setTag(TAG_POSTWAR, gc.getGame().getGameTurn())
	for szTech in ("TECH_ALLIED", "TECH_NEUTRAL"):
		gc.getTeam(pJapan.getTeam()).setHasTech(gc.getInfoTypeForString(szTech), True, JAPAN, False, False)
	lDone = []
	for szCivic in POSTWAR_CIVICS:
		iCivic = gc.getInfoTypeForString(szCivic)
		if iCivic >= 0 and pJapan.canDoCivics(iCivic):
			pJapan.setCivics(gc.getCivicInfo(iCivic).getCivicOptionType(), iCivic)
			lDone.append(szCivic)
	tellAll(localText.getText("TXT_KEY_WW2_JAPAN_POSTWAR", ()), "AS2D_POSITIVE_DINK")
	CvUtil.pyPrint("WW2 turn %d: postwar Japan: Neutral Tech and civics %s" % (gc.getGame().getGameTurn(), lDone))

def macArthurJapan():
	'''Build 36 (Tigran, 29 Dec 2026: "Make Civ Leader MaCArthur Japan's new leader upon surrender with Japan's red color
	background rather than blue"). Only Hirohito is replaced, so it happens once. A person who plays
	Japan keeps a name typed by hand (CvPlayer::ww2ChangeLeader).'''
	pJapan = gc.getPlayer(JAPAN)
	iNew = gc.getInfoTypeForString("LEADER_MACARTHUR_JAPAN")
	if iNew < 0 or not pJapan.isAlive() or pJapan.getLeaderType() != gc.getInfoTypeForString("LEADER_HIROHITO"):
		return
	pJapan.ww2ChangeLeader(iNew, u"")
	tellAll(localText.getText("TXT_KEY_WW2_MACARTHUR_LEADS_JAPAN", ()), "AS2D_POSITIVE_DINK")
	CvUtil.pyPrint("WW2 turn %d: MacArthur is the leader of Japan" % gc.getGame().getGameTurn())

def peaceCivics():
	'''Build 36: once, the peacetime civics of every nation but Japan (postwarJapan) and the two Chinas, at once and without
	anarchy. A person can change them later; computer nations keep them (CvPlayerAI::AI_doCivics).'''
	if getTag(TAG_PEACE_CIVICS) >= 0:
		return
	setTag(TAG_PEACE_CIVICS, gc.getGame().getGameTurn())
	lNews = []
	for (iPlayer, lTechs, lCivics) in PEACE_CIVICS:
		pPlayer = gc.getPlayer(iPlayer)
		if not pPlayer.isAlive():
			continue
		for szTech in lTechs:
			gc.getTeam(pPlayer.getTeam()).setHasTech(gc.getInfoTypeForString(szTech), True, iPlayer, False, False)
		iNew = 0
		for szCivic in lCivics:
			iCivic = gc.getInfoTypeForString(szCivic)
			if iCivic < 0 or not pPlayer.canDoCivics(iCivic):
				lNews.append("player %d cannot adopt %s" % (iPlayer, szCivic))
				continue
			iOption = gc.getCivicInfo(iCivic).getCivicOptionType()
			if pPlayer.getCivics(iOption) != iCivic:
				pPlayer.setCivics(iOption, iCivic)
				iNew += 1
		lNews.append("player %d: %d new" % (iPlayer, iNew))
	tellAll(localText.getText("TXT_KEY_WW2_PEACE_CIVICS", ()), "AS2D_POSITIVE_DINK")
	CvUtil.pyPrint("WW2 turn %d: peacetime civics: %s" % (gc.getGame().getGameTurn(), "; ".join(lNews)))

def forgetWar():
	'''Build 36 (Tigran, 29 Dec 2026: "Adjust relations between MacArthur and the rest, including worst enemies. He doe snot need
	to love American president, just remove past events malus"): once, both ways between Japan and every other nation: the hostility
	written in the map ("Past events have drawn our people apart") and the memories of the war are gone. Good feelings stay.
	The worst enemies are in the DLL (CvTeamAI::AI_updateWorstEnemy).'''
	pJapan = gc.getPlayer(JAPAN)
	if getTag(TAG_RELATIONS) >= 0 or not pJapan.isAlive():
		return
	setTag(TAG_RELATIONS, gc.getGame().getGameTurn())
	lMemories = (MemoryTypes.MEMORY_DECLARED_WAR, MemoryTypes.MEMORY_DECLARED_WAR_ON_FRIEND, MemoryTypes.MEMORY_HIRED_WAR_ALLY,
		MemoryTypes.MEMORY_NUKED_US, MemoryTypes.MEMORY_NUKED_FRIEND, MemoryTypes.MEMORY_RAZED_CITY, MemoryTypes.MEMORY_RAZED_HOLY_CITY,
		MemoryTypes.MEMORY_SPY_CAUGHT, MemoryTypes.MEMORY_EVENT_BAD_TO_US)
	lNews = []
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if iPlayer == JAPAN or not pPlayer.isAlive():
			continue
		lNews.append("%d: %d and %d" % (iPlayer, pPlayer.AI_getAttitudeExtra(JAPAN), pJapan.AI_getAttitudeExtra(iPlayer)))
		for (pWho, iAbout) in ((pPlayer, JAPAN), (pJapan, iPlayer)):
			if pWho.AI_getAttitudeExtra(iAbout) < 0:
				pWho.AI_setAttitudeExtra(iAbout, 0)
			for iMemory in lMemories:
				iCount = pWho.AI_getMemoryCount(iAbout, iMemory)
				if iCount > 0:
					pWho.AI_changeMemoryCount(iAbout, iMemory, -iCount)
	CvUtil.pyPrint("WW2 turn %d: grudges between Japan and the others end; past events before (toward Japan, Japan's): %s" % (gc.getGame().getGameTurn(), "; ".join(lNews)))

## Build 37 (Tigran, 2 Jan 2027: "Block somehow draft army civic from KMT on VJ"): from the end of the war with Japan Nationalist China
## cannot have the Drafted Army (CIVIC_BARBARISM), people and the computer alike. It leaves it on V-J Day with no anarchy, for the
## Standing Army. CvGameUtils.cannotDoCivic keeps it from being chosen again, and the start of each of its turns takes it off again
## should it have it anyway (one civic check a turn).
DRAFT_CIVIC = "CIVIC_BARBARISM" # Drafted Army
KMT_ARMY_CIVICS = ("CIVIC_BUREAUCRACY", "CIVIC_VASSALAGE") # Standing Army, else Guerrilla War
iDraftCivic = -2

def draftCivic():
	global iDraftCivic
	if iDraftCivic == -2:
		iDraftCivic = gc.getInfoTypeForString(DRAFT_CIVIC)
	return iDraftCivic

def kmtCannotDraft(iPlayer, iCivic):
	'For CvGameUtils.cannotDoCivic: the two numbers are compared before the script data is read'
	return iPlayer == KMT and iCivic == draftCivic() and hasSurrendered()

def kmtLeavesDraft(szWhen):
	pKMT = gc.getPlayer(KMT)
	iDraft = draftCivic()
	if iDraft < 0 or not pKMT.isAlive() or not pKMT.isCivic(iDraft):
		return
	for szCivic in KMT_ARMY_CIVICS:
		iCivic = gc.getInfoTypeForString(szCivic)
		if iCivic >= 0 and iCivic != iDraft and pKMT.canDoCivics(iCivic):
			pKMT.setCivics(gc.getCivicInfo(iCivic).getCivicOptionType(), iCivic)
			CvUtil.pyPrint("WW2 turn %d: Nationalist China leaves the Drafted Army for %s (%s); cannotDoCivic callback %d" % (gc.getGame().getGameTurn(), szCivic, szWhen, gc.getDefineINT("USE_CANNOT_DO_CIVIC_CALLBACK")))
			return

## Build 37 (Tigran, 2 Jan 2027: "Right after any side accepting surrender or conquest victory -- disband half of the KMT Laborers, Flaks,
## Artillery and Infantry of any kind (41,43,45) chosen randomly (historically both official disbandments and widespread desertions
## occurred within KMT forces shortly after VJ Day in August 1945)"): once, at the end of the war with Japan, whichever way it ends.
## Half of each group, rounded down, picked by the game's own dice (the same in every copy of a network game). The last defender of a
## city always stays, so no city of Chiang is left empty by it.
TAG_KMT_DEMOB = "<WW2_KMT_DEMOBILIZED=" # the turn it happened
KMT_DEMOB_GROUPS = (("UNITCLASS_INFANTRY", "UNITCLASS_INFANTRY_2", "UNITCLASS_INFANTRY_3"), ("UNITCLASS_ARTILLERY", ),
	("UNITCLASS_FLAK", ), ("UNITCLASS_WORKER", ))
# Build 37 patches (Tigran, 2 Jan 2027, "Yes to all" to "Chiang's V-J demobilization also disbands half of his planes"): a fifth group,
# every plane of Chiang's (fighters, bombers, transports; not missiles or other one-shot weapons), half of them picked the same way
KMT_DEMOB_PLANES = len(KMT_DEMOB_GROUPS)

def kmtDemobilizes():
	if getTag(TAG_KMT_DEMOB) >= 0:
		return
	iTurn = gc.getGame().getGameTurn()
	setTag(TAG_KMT_DEMOB, iTurn)
	pKMT = gc.getPlayer(KMT)
	if not pKMT.isAlive():
		return
	dGroup = {}
	for i in range(len(KMT_DEMOB_GROUPS)):
		for szClass in KMT_DEMOB_GROUPS[i]:
			dGroup[gc.getInfoTypeForString(szClass)] = i
	llUnits = [[] for i in range(len(KMT_DEMOB_GROUPS) + 1)]
	dGuards = {} # city tile: defenders of Chiang there
	(pUnit, iIter) = pKMT.firstUnit(False)
	while pUnit:
		if not pUnit.isDead():
			i = dGroup.get(pUnit.getUnitClassType(), -1)
			if i < 0 and pUnit.getDomainType() == DomainTypes.DOMAIN_AIR and not gc.getUnitInfo(pUnit.getUnitType()).isSuicide():
				i = KMT_DEMOB_PLANES
			if i >= 0:
				llUnits[i].append(pUnit)
			if pUnit.plot().isCity() and WW2CityClaims.ww2IsGuard(pUnit):
				t = (pUnit.getX(), pUnit.getY())
				dGuards[t] = dGuards.get(t, 0) + 1
		(pUnit, iIter) = pKMT.nextUnit(iIter, False)
	lGone = []
	for lUnits in llUnits:
		for i in range(len(lUnits) - 1, 0, -1): # shuffled with the game's dice
			j = gc.getGame().getSorenRandNum(i + 1, "WW2 KMT demobilization")
			(lUnits[i], lUnits[j]) = (lUnits[j], lUnits[i])
		iWant = len(lUnits) / 2
		iDone = 0
		for pUnit in lUnits:
			if iDone >= iWant:
				break
			t = (pUnit.getX(), pUnit.getY())
			if pUnit.plot().isCity() and WW2CityClaims.ww2IsGuard(pUnit):
				if dGuards.get(t, 0) <= 1:
					continue # the last defender of the city
				dGuards[t] -= 1
			pUnit.kill(False, -1)
			iDone += 1
		lGone.append(iDone)
	CvUtil.pyPrint("WW2 turn %d: Nationalist China demobilizes: infantry %d of %d, artillery %d of %d, flak %d of %d, laborers %d of %d, planes %d of %d disbanded" % (iTurn, lGone[0], len(llUnits[0]), lGone[1], len(llUnits[1]), lGone[2], len(llUnits[2]), lGone[3], len(llUnits[3]), lGone[4], len(llUnits[4])))
	if sum(lGone) > 0:
		tellAll(localText.getText("TXT_KEY_WW2_KMT_DEMOBILIZED", (lGone[0], lGone[1], lGone[2], lGone[3], lGone[4])), "AS2D_POSITIVE_DINK")

def giveTechs(iGiver, iChina):
	'''Every tech the giver knows and this China lacks. Techs that can never be traded (the atomic ones, and the side techs such
	as Comintern and Allied) and nuclear fission stay home. Returns the techs given.'''
	lNew = []
	if not gc.getPlayer(iGiver).isAlive() or not gc.getPlayer(iChina).isAlive():
		return lNew
	iFission = gc.getInfoTypeForString("TECH_FISSION")
	pGiverTeam = gc.getTeam(gc.getPlayer(iGiver).getTeam())
	pChinaTeam = gc.getTeam(gc.getPlayer(iChina).getTeam())
	for iTech in range(gc.getNumTechInfos()):
		if iTech != iFission and gc.getTechInfo(iTech).isTrade() and pGiverTeam.isHasTech(iTech) and not pChinaTeam.isHasTech(iTech):
			pChinaTeam.setHasTech(iTech, True, iChina, False, False)
			lNew.append(iTech)
	return lNew

def shareChinaTechs():
	'''Build 36 (Tigran, 29 Dec 2026: "Make Soviets and America share all non nuclear techs they have discovered with respective
	Chinas after Japanese surrender/defeat"): once. Then, for Communist China only (Tigran, 30 Dec 2026: "make him automatically
	get any tech Soviets researched and will research AFTER VJ"; the nuclear ones stay off limits), again at the start of every
	turn, so that a new Soviet tech reaches Mao by the next turn.
	Build 37 (Tigran, 2 Jan 2027: "stop free gifts of techs to Chinas after the initial big gifts on VJ from Soviets and American
	team"): only the gift of V-J Day is left. After it both Chinas research, trade or steal what they need.'''
	iTurn = gc.getGame().getGameTurn()
	if getTag(TAG_CHINA_TECHS) >= 0:
		return
	setTag(TAG_CHINA_TECHS, iTurn)
	iKMT = len(giveTechs(AMERICA, KMT))
	iPRC = len(giveTechs(USSR, PRC))
	if iKMT + iPRC > 0:
		tellAll(localText.getText("TXT_KEY_WW2_CHINA_TECHS", (iKMT, iPRC)), "AS2D_POSITIVE_DINK")
	CvUtil.pyPrint("WW2 turn %d: techs after the war: America gives Nationalist China %d, the Soviets give Communist China %d" % (iTurn, iKMT, iPRC))
	# Build 37 (Tigran, 2 Jan 2027: "give Mao his Infantry 45 tech (and techs leading to it) for free if Stalin didnt manage to research
	# it by VJ day"): right after the gift, so only what the Soviets could not give
	try:
		maoInfantry45(iTurn)
	except:
		import traceback
		traceback.print_exc()

def techsLeadingTo(pTeam, iTech, lNeed):
	'''Adds to lNeed the techs the team lacks to research iTech, prerequisites first, and iTech itself: every AND prerequisite, and of
	the OR prerequisites none when one is known, else the first. Each tech is looked at once, so this ends (at most every tech).'''
	if iTech < 0 or pTeam.isHasTech(iTech) or iTech in lNeed:
		return
	pInfo = gc.getTechInfo(iTech)
	for i in range(gc.getNUM_AND_TECH_PREREQS()):
		techsLeadingTo(pTeam, pInfo.getPrereqAndTechs(i), lNeed)
	lOr = [pInfo.getPrereqOrTechs(i) for i in range(gc.getNUM_OR_TECH_PREREQS()) if pInfo.getPrereqOrTechs(i) >= 0]
	bKnown = False
	for iOr in lOr:
		if pTeam.isHasTech(iOr) or iOr in lNeed:
			bKnown = True
	if not bKnown and len(lOr) > 0:
		techsLeadingTo(pTeam, lOr[0], lNeed)
	if iTech not in lNeed:
		lNeed.append(iTech)

def maoInfantry45(iTurn):
	'Communist China gets the tech of Chinese Infantry \'45 and the techs leading to it, if the V-J Day gift did not bring them'
	pMao = gc.getPlayer(PRC)
	if not pMao.isAlive():
		return
	# Mao's own tech for the unit (WW2_MAO_INFANTRY_45_TECH, CvGameCoreUtils getWW2UnitPrereqTech), not the unit's XML one
	iTech = getWW2UnitPrereqTech(gc.getInfoTypeForString("UNIT_CHINESE_INFANTRY_3"), pMao.getCivilizationType())
	pTeam = gc.getTeam(pMao.getTeam())
	lNeed = []
	techsLeadingTo(pTeam, iTech, lNeed)
	for i in lNeed:
		pTeam.setHasTech(i, True, PRC, False, False)
	CvUtil.pyPrint("WW2 turn %d: Mao's Infantry '45: %d techs given (%s)" % (iTurn, len(lNeed), ", ".join([gc.getTechInfo(i).getType() for i in lNeed])))
	if len(lNeed) > 0:
		tellAll(localText.getText("TXT_KEY_WW2_MAO_INFANTRY_45", (len(lNeed), )), "AS2D_POSITIVE_DINK")

def returnCalcutta():
	'''Build 36 (Tigran, 29 Dec 2026: "finally return CALCUTTA to India"): once, when Japan is defeated and the game already has
	its winner, so that the city can no longer count for or against a victory. From whoever holds it.
	Then: "Culcatta became Indian too early (remember India follows separate map rule)". Until independence it is Britain's, like
	her other Indian cities. On turn 159 this runs right before ww2IndianIndependence, which then clears its land of foreign units.'''
	if gc.getGame().getGameState() == int(GameStateTypes.GAMESTATE_ON):
		return
	pPlot = gc.getMap().plot(CALCUTTA[0], CALCUTTA[1])
	pIndia = gc.getPlayer(INDIA)
	if not WW2Map1946.isIndiaFree(gc.getGame().getGameTurn() + 1, pIndia.isHuman(), pIndia.getNumCities() > 0):
		# also a game in which India got the city too early: Britain has it back until independence
		if pPlot.isCity() and pPlot.getOwner() in (INDIA, JAPAN) and gc.getPlayer(WW2Map1946.BRITAIN).isAlive():
			if not gc.getTeam(pPlot.getTeam()).isAtWar(gc.getPlayer(WW2Map1946.BRITAIN).getTeam()) and pPlot.getPlotCity().getOccupationTimer() <= 0:
				if WW2CityClaims.ww2ReturnCity(pPlot, WW2Map1946.BRITAIN, "British until independence", True):
					setTag(TAG_CALCUTTA, -1)
		return
	if getTag(TAG_CALCUTTA) >= 0:
		return
	if not pPlot.isCity() or not gc.getPlayer(INDIA).isAlive() or gc.getTeam(gc.getPlayer(INDIA).getTeam()).isAtWar(pPlot.getTeam()):
		return
	if pPlot.getOwner() != INDIA:
		if pPlot.getPlotCity().getOccupationTimer() > 0:
			return
		if WW2CityClaims.ww2ReturnCity(pPlot, INDIA, "return to India", False):
			tellAll(localText.getText("TXT_KEY_WW2_CALCUTTA_INDIA", ()), "AS2D_POSITIVE_DINK")
	setTag(TAG_CALCUTTA, gc.getGame().getGameTurn())

def returnThailand():
	'''Build 36 (Tigran, 29 Dec 2026: "Treat Thailand nicely after war, American team to open borders and return 3 starting
	cities , Bangkok first"; then: "from whomever holds them, not just American team"). Like CALCUTTA: once the game has its winner.
	Each city is settled once, so one that Thailand loses later stays lost.'''
	iDone = max(0, getTag(TAG_THAI))
	if iDone == 15 or gc.getGame().getGameState() == int(GameStateTypes.GAMESTATE_ON):
		return
	pThai = gc.getPlayer(THAILAND)
	if not pThai.isAlive():
		return
	iOld = iDone
	pThaiTeam = gc.getTeam(pThai.getTeam())
	iUSTeam = gc.getPlayer(AMERICA).getTeam()
	# the borders first, so that American, British and Dutch troops can stay in the cities as guests
	if not (iDone & 8) and not pThaiTeam.isAtWar(iUSTeam):
		if gc.getPlayer(AMERICA).isAlive() and not pThaiTeam.isOpenBorders(iUSTeam):
			pThaiTeam.signOpenBorders(iUSTeam)
		iDone |= 8
		CvUtil.pyPrint("WW2 turn %d: Thailand after the war: open borders with America's team %d" % (gc.getGame().getGameTurn(), pThaiTeam.isOpenBorders(iUSTeam)))
	for i in range(len(THAI_CITIES)):
		pPlot = gc.getMap().plot(THAI_CITIES[i][0], THAI_CITIES[i][1])
		if (iDone & (1 << i)) or not pPlot.isCity():
			continue
		if pPlot.getOwner() != THAILAND:
			if pThaiTeam.isAtWar(pPlot.getTeam()) or pPlot.getPlotCity().getOccupationTimer() > 0:
				continue # tried again next turn
			if not WW2CityClaims.ww2ReturnCity(pPlot, THAILAND, "return to Thailand", True):
				continue
			tellAll(localText.getText("TXT_KEY_WW2_THAI_CITY", (pPlot.getPlotCity().getNameKey(), )), "AS2D_POSITIVE_DINK")
			WW2Map1946.movePalace(THAILAND) # to Bangkok, also when it comes back later than the others
		iDone |= (1 << i)
	if iDone != iOld:
		setTag(TAG_THAI, iDone)

def repairOldGame():
	'''A game that Japan surrendered in before endWar existed has the tag but still the war: it gets its peace at the end of
	the turn (from onBeginGameTurn). One script data lookup a turn; the rest runs only after a surrender.'''
	if not hasSurrendered():
		return
	# build 36: also for a game that was won before these rules existed; each runs once
	postwarJapan()
	macArthurJapan()
	forgetWar()
	peaceCivics()
	shareChinaTechs()
	returnCalcutta()
	returnThailand()
	WW2Map1946.run()
	WW2Inflation.update() # build 37
	if not gc.getPlayer(JAPAN).isAlive():
		return
	if gc.getTeam(gc.getPlayer(JAPAN).getTeam()).isAtWar(gc.getPlayer(AMERICA).getTeam()):
		setTag(TAG_SURRENDERED, -1)
		endWar("a surrender from before the peace terms")
	occupyAgain()

def occupyAgain():
	'''Build 36 (Tigran, 30 Dec 2026: "MaCArthur always breaks free the very first turn after V-J"): once, in a game where Japan
	broke free before the DLL kept it (CvTeam::canVassalRevolt), it becomes America's vassal again, and a computer Japan that went
	back to Fanaticism returns to its postwar civic. Nothing happens in a new game, or once the occupation is over.'''
	pJapan = gc.getPlayer(JAPAN)
	pAmerica = gc.getPlayer(AMERICA)
	if getTag(TAG_OCCUPIED_AGAIN) >= 0 or not pJapan.isAlive() or not pAmerica.isAlive():
		return
	iTurn = gc.getGame().getGameTurn()
	pJapanTeam = gc.getTeam(pJapan.getTeam())
	pUSTeam = gc.getTeam(pAmerica.getTeam())
	if pJapanTeam.isAVassal() or pUSTeam.isAVassal() or iTurn >= getTag(TAG_SURRENDERED) + gc.getDefineINT("WW2_JAPAN_OCCUPATION_TURNS"):
		return
	setTag(TAG_OCCUPIED_AGAIN, iTurn)
	pUSTeam.assignVassal(pJapan.getTeam(), True)
	iFanaticism = gc.getInfoTypeForString("CIVIC_THEOCRACY")
	if not pJapan.isHuman() and iFanaticism >= 0 and pJapan.isCivic(iFanaticism):
		iPostwar = gc.getInfoTypeForString("CIVIC_PAGANISM")
		pJapan.setCivics(gc.getCivicInfo(iPostwar).getCivicOptionType(), iPostwar)
	CvUtil.pyPrint("WW2 turn %d: Japan had broken free and is America's vassal again: %d" % (iTurn, pJapanTeam.isVassal(pAmerica.getTeam())))

def beforeVictoryTest():
	'''Called by CvGameUtils.isVictoryTest, once a turn, right after the game has updated the scores and right before it
	looks for a winner. On the last turn, if the Allies are about to win on time (America alone ahead of every other team,
	the same test as CvGame::testVictory), the war ends first. A Japanese win changes nothing.'''
	pGame = gc.getGame()
	if pGame.getMaxTurns() <= 0 or pGame.getElapsedGameTurns() < pGame.getMaxTurns():
		return
	if pGame.getGameState() != int(GameStateTypes.GAMESTATE_ON) or hasSurrendered() or not gc.getPlayer(AMERICA).isAlive():
		return
	iUSTeam = gc.getPlayer(AMERICA).getTeam()
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		iTeam = gc.getPlayer(iPlayer).getTeam()
		if gc.getPlayer(iPlayer).isAlive() and iTeam != iUSTeam and pGame.getTeamScore(iTeam) >= pGame.getTeamScore(iUSTeam):
			return
	endWar("January 1950, the Allies hold more victory cities")
