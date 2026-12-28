## WWII in the Pacific+ (Tigranes, build 34): America Sues for Peace, the Japanese Domination victory.
##
## Tigran (26 Dec 2026): "ovrride. Build 34 was all about finalizing victories ... without hypothetical America sues for
## peace this will be incomplete. so craft the entire surrender (domination victory for Japan) event, mirroring events as
## much as possible. Like president tried to sue for peace but MaCArthur overthrow him starting anarchy. Bring him back to
## life if all other createria met. COme up with some cheaky text". And: "also find a suitable hypothetical image".
##
## The mirror of the Japanese Surrender (WW2Surrender.py). Japan's own war plan: take the Southern Resource Area, knock
## China out, break Britain in Asia, beat the US fleet, then make the war too costly for Washington before American
## shipyards bury Japan. EVENTTRIGGER_AMERICA_SUES_FOR_PEACE is offered to America (player 1), once a game, at its turn,
## while every line of peaceChecks passes:
##   turn 70 (Early December 1943, two years of war) or earlier; nobody has won; America has not refused before; Japan's side (Japan, Siam,
##   Vichy France while it is Japan's vassal) holds every victory city but Sydney, Pearl Harbor and San Francisco (Tigran,
##   26 Dec 2026: "mirror 6 allowed cities condition with only 3 allowed: Sydney, Pearl Harbor and San Francisco. ( It's
##   twice harder for Japan)": the surrender lets Japan keep 6 of the 20, this lets the Allies keep 3); America has 5 or
##   fewer carriers and battleships (the surrender's own fleet check, same classes and limit; light carriers and Naval Air
##   Stations do not count); America cannot build the bomb yet (Tigran, 26 Dec 2026: "no American nukes (project is not
##   yet available to build). She would not surrender with them"): its team has neither Atomic Bomb Design nor the
##   Manhattan Project, and the USA and Britain have built no atomic bomb.
## Accept (EVENT_AMERICA_PEACE_1): the President sues for peace. Every nation at war with Japan's side makes peace, and
##   Japan wins by Domination (setWinner(Japan's team, VICTORY_DOMINATION)); the DLL shows the vanilla conquest movie
##   for a Japanese win. Nothing of the Allied victory runs: no vassal, no MacArthur in Tokyo, no battleship.
## Refuse (EVENT_AMERICA_PEACE_2): the President tries to sue for peace anyway, and General MacArthur overthrows him.
##   1. MacArthur goes to the American capital; if he is dead he is brought back there (his death is then forgotten, so
##      the DLL treats him as alive again: escapes on land, the penalty if lost at sea).
##   2. America falls into anarchy for COUP_ANARCHY_TURNS (12) turns, kept the same way as Japan's coup anarchy.
##   3. Then the Caesar regime, to the end of the game: hidden building BUILDING_CAESAR_REGIME in every American city
##      (gold -50%, research -25%) and BUILDING_MARTIAL_LAW in every American city on the continental US (San
##      Francisco's landmass): -3 happiness, +25% military production. A city America takes later gets them too.
##   4. The offer never comes back (the trigger is not recurring, and canTrigger checks TAG_CAESAR too).
## AI odds as for Japan: the AI picks by a dice roll, 0-999 for peace against 0-99 for the coup (about 1 in 20 refuses).
## An autorun with -AmericaRefuses (americarefuses=1) closes the peace to the AI America.
##
## Cost: until turn 70, at the start of America's turn, a script-data lookup, then the turn, up to 17 plots and the bomb lookups;
## America's units are looped over only once everything else has passed. After turn 70 one integer compare. The city loop runs once, on
## refusal. No loop can run on: every loop is over a fixed list of cities or units.

from CvPythonExtensions import *
import CvUtil
import WW2Surrender # getTag, setTag, makePeaceAll, tellAll, COUP_ANARCHY_TURNS: the same rules as Japan's
import WW2Vichy # Japan's side

gc = CyGlobalContext()
localText = CyTranslator()

JAPAN = 0
AMERICA = 1
COUP_ANARCHY_TURNS = WW2Surrender.COUP_ANARCHY_TURNS # 12, like Japan's
CONTINENTAL_US_PLOT = (158, 80) # San Francisco; its landmass is the continental US
VICTORY_DOMINATION = "VICTORY_DOMINATION"

TAG_CAESAR = "<WW2_CAESAR_REGIME>"
TAG_COUP_LEFT = "<WW2_US_COUP_LEFT=" # America's turn processings still to run in coup anarchy
TAG_PEACE = "<WW2_US_SUED_FOR_PEACE=" # the turn America accepted
TAG_MAC_LOST = "<WW2_MAC_LOST=" # the DLL's mark that MacArthur is dead (CvGameCoreUtils ww2MacArthurLost)

PEACE_TURN = 70 # Early December 1943, two years after Pearl Harbor (T22); Tigran chose it on 26 Dec 2026 ("Turn 70"; was 60)
# every victory city but the three the Allies may keep (Sydney, Pearl Harbor, San Francisco); the 20 are tObjectivesList in
# CvWWIIEventManager.py. Ordered roughly by how late Japan tends to take them, so the trigger's check stops early
PEACE_CITIES = ((107, 70, "Midway"), (74, 33, "Port Moresby"), (34, 72, "Chungking"), (17, 63, "Calcutta"), (87, 34, "Guadalcanal"),
	(26, 58, "Rangoon"), (49, 55, "Manila"), (34, 43, "Singapore"), (35, 36, "Batavia"), (93, 50, "Kwajalein"), (72, 58, "Saipan"),
	(68, 67, "Iwo Jima"), (55, 68, "Okinawa"), (66, 78, "Tokyo"), (44, 83, "Peking"), (46, 73, "Nanking"), (49, 73, "Shanghai"))
PEACE_ALLIED_CITIES = ("Sydney", "Pearl Harbor", "San Francisco") # for the texts only
# Tigran, 26 Dec 2026: "Make mirror condition about American BB and fleet CV count": the surrender's own classes and limit
PEACE_SHIP_CLASSES = WW2Surrender.SURRENDER_SHIP_CLASSES # fleet carriers and battleships
PEACE_NOT_SHIPS = WW2Surrender.SURRENDER_NOT_SHIPS # Naval Air Stations
PEACE_MAX_SHIPS = WW2Surrender.SURRENDER_MAX_SHIPS # 5
BOMB_TECH = "TECH_ATOMIC_BOMB_DESIGN" # what lets a team build the Manhattan Project
BOMB_PROJECT = "PROJECT_MANHATTAN_PROJECT"

# Mirror of WW2Surrender.bAIMustRefuse: set by an autorun with -AmericaRefuses, cleared at every start or load
bAIMustRefuse = False

def canPeaceBeChosen(iPlayer):
	'False only for the AI America in an autorun with -AmericaRefuses; a person always has both choices'
	return not (bAIMustRefuse and iPlayer == AMERICA and not gc.getPlayer(iPlayer).isHuman())

def isCaesar():
	return gc.getGame().getScriptData().find(TAG_CAESAR) != -1

def hasSuedForPeace():
	return WW2Surrender.getTag(TAG_PEACE) >= 0


def bigShips():
	'America\'s fleet carriers and battleships as a list of units, without Naval Air Stations (the surrender\'s rule)'
	lClasses = []
	for szClass in PEACE_SHIP_CLASSES:
		lClasses.append(gc.getInfoTypeForString(szClass))
	lNot = []
	for szUnit in PEACE_NOT_SHIPS:
		lNot.append(gc.getInfoTypeForString(szUnit))
	lShips = []
	pUS = gc.getPlayer(AMERICA)
	(pUnit, iIter) = pUS.firstUnit(False)
	while pUnit:
		if pUnit.getUnitClassType() in lClasses and not pUnit.getUnitType() in lNot:
			lShips.append(pUnit)
		(pUnit, iIter) = pUS.nextUnit(iIter, False)
	return lShips

def bombBlocked():
	'''(passed, detail): America's team has neither Atomic Bomb Design nor the Manhattan Project, and the USA and Britain have
	built no atomic bomb (counted as the surrender counts them: alive, built, or our own counter)'''
	pTeam = gc.getTeam(gc.getPlayer(AMERICA).getTeam())
	iTech = gc.getInfoTypeForString(BOMB_TECH)
	iProject = gc.getInfoTypeForString(BOMB_PROJECT)
	bTech = iTech >= 0 and pTeam.isHasTech(iTech)
	bProject = iProject >= 0 and pTeam.getProjectCount(iProject) > 0
	iBombs = WW2Surrender.countAtomicBombs()
	szDetail = "Atomic Bomb Design %d, Manhattan Project %d, atomic bombs %d" % (bTech, bProject, iBombs)
	return (not bTech and not bProject and iBombs == 0, szDetail)

def peaceChecks(bStopAtFail):
	'''[(condition, passed, detail)] for America Sues for Peace; with bStopAtFail it stops at the first failed condition
	(the trigger's own use, every American turn until turn 70). America's units are looped over only at the end.'''
	lChecks = []
	iTurn = gc.getGame().getGameTurn()
	lChecks.append(("Turn %d or earlier" % PEACE_TURN, iTurn <= PEACE_TURN, "turn %d" % iTurn))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	bOpen = gc.getGame().getGameState() == int(GameStateTypes.GAMESTATE_ON)
	if bOpen:
		szOpen = "still open"
	else:
		szOpen = "the game was won or ended before"
	lChecks.append(("Nobody has won the game yet", bOpen, szOpen))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	bCaesar = isCaesar()
	if bCaesar:
		szCaesar = "America refused before: MacArthur rules"
	else:
		szCaesar = "America has not refused"
	lChecks.append(("No earlier refusal", not bCaesar, szCaesar))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	bUS = gc.getPlayer(AMERICA).isAlive()
	lChecks.append(("America is alive", bUS, str(bUS)))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	tJapaneseSide = WW2Vichy.japaneseSide()
	for (iX, iY, szName) in PEACE_CITIES:
		pPlot = gc.getMap().plot(iX, iY)
		if pPlot.isCity():
			iOwner = pPlot.getPlotCity().getOwner()
			szDetail = "%s held by %s" % (pPlot.getPlotCity().getName(), gc.getPlayer(iOwner).getCivilizationShortDescription(0))
		else:
			iOwner = -1
			szDetail = "no city there"
		lChecks.append(("%s (%d,%d) held by Japan's side" % (szName, iX, iY), iOwner in tJapaneseSide, szDetail))
		if bStopAtFail and not lChecks[-1][1]:
			return lChecks
	(bBomb, szBomb) = bombBlocked()
	lChecks.append(("America cannot build the bomb yet", bBomb, szBomb))
	if bStopAtFail and not lChecks[-1][1]:
		return lChecks
	iShips = len(bigShips())
	lChecks.append(("America has %d or fewer carriers and battleships" % PEACE_MAX_SHIPS, iShips <= PEACE_MAX_SHIPS, "%d (classes %s)" % (iShips, ", ".join(PEACE_SHIP_CLASSES))))
	return lChecks

def canSueForPeace():
	for (szName, bPass, szDetail) in peaceChecks(True):
		if not bPass:
			return False
	return True

def why():
	'Console: prints each condition of America Sues for Peace with PASS or FAIL, and the ships that count'
	lLines = []
	for (szName, bPass, szDetail) in peaceChecks(False):
		if bPass:
			szResult = "PASS"
		else:
			szResult = "FAIL"
		lLines.append("%s  %s: %s" % (szResult, szName, szDetail))
	pUS = gc.getPlayer(AMERICA)
	if pUS.isAlive():
		for pUnit in bigShips():
			lLines.append("      counts: %s (%s) at %d,%d" % (pUnit.getName(), gc.getUnitClassInfo(pUnit.getUnitClassType()).getDescription(), pUnit.getX(), pUnit.getY()))
	lFired = []
	for szEvent in ("EVENT_AMERICA_PEACE_1", "EVENT_AMERICA_PEACE_2"):
		iEvent = gc.getInfoTypeForString(szEvent)
		if iEvent >= 0 and pUS.getEventOccured(iEvent) is not None:
			lFired.append(szEvent)
	if len(lFired) > 0:
		lLines.append("Already fired this game: %s (it never comes again)" % ", ".join(lFired))
	else:
		lLines.append("Not fired yet this game. It is checked at America's turn, only while every line above says PASS.")
	for szLine in lLines:
		print szLine


## Accept: the President sues for peace

def acceptPeace(iPlayer):
	'EVENT_AMERICA_PEACE_1: peace for Japan\'s side with every nation, then the Japanese Domination victory'
	pGame = gc.getGame()
	iTurn = pGame.getGameTurn()
	if pGame.getGameState() != int(GameStateTypes.GAMESTATE_ON):
		CvUtil.pyPrint("WW2 turn %d: America sues for peace, but the game was already won: nothing changes" % iTurn)
		return
	CvUtil.pyPrint("WW2 turn %d: America sues for peace: Japan wins (Domination)" % iTurn)
	for (szName, bPass, szDetail) in peaceChecks(False):
		CvUtil.pyPrint("WW2 peace condition: %s: %s (%s)" % (szName, bPass, szDetail))
	WW2Surrender.setTag(TAG_PEACE, iTurn)
	iJapanTeam = gc.getPlayer(JAPAN).getTeam()
	# Japan's team and its vassals (Siam; Vichy France until it breaks free): peace with everyone they fight. The war
	# between the two Chinas is not Japan's and goes on
	lTeams = [iJapanTeam]
	for iP in range(gc.getMAX_CIV_PLAYERS()):
		iTeam = gc.getPlayer(iP).getTeam()
		if gc.getPlayer(iP).isAlive() and iTeam != iJapanTeam and gc.getTeam(iTeam).isVassal(iJapanTeam) and not iTeam in lTeams:
			lTeams.append(iTeam)
	for iTeam in lTeams:
		WW2Surrender.makePeaceAll(iTeam, -1)
	WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_AMERICA_PEACE", ()), "AS2D_WELOVEKING")
	lWars = []
	for iP in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iP).isAlive() and gc.getTeam(iJapanTeam).isAtWar(gc.getPlayer(iP).getTeam()):
			lWars.append(iP)
	CvUtil.pyPrint("WW2 turn %d: the war with America ends (America sued for peace): Japan still at war with players %s" % (iTurn, lWars))
	pGame.setWinner(iJapanTeam, gc.getInfoTypeForString(VICTORY_DOMINATION))


## Refuse: MacArthur's coup

def capitalCity():
	'America\'s capital (San Francisco on this map), else its most populous city, else None'
	pUS = gc.getPlayer(AMERICA)
	pCapital = pUS.getCapitalCity()
	if pCapital is not None and not pCapital.isNone():
		return pCapital
	pBest = None
	(pCity, iIter) = pUS.firstCity(False)
	while pCity:
		if pBest is None or pCity.getPopulation() > pBest.getPopulation():
			pBest = pCity
		(pCity, iIter) = pUS.nextCity(iIter, False)
	return pBest

def findMacArthur():
	iMac = gc.getInfoTypeForString("UNIT_MACARTHUR")
	pUS = gc.getPlayer(AMERICA)
	(pUnit, iIter) = pUS.firstUnit(False)
	while pUnit:
		if pUnit.getUnitType() == iMac and not pUnit.isDead():
			return pUnit
		(pUnit, iIter) = pUS.nextUnit(iIter, False)
	return None

def forgetMacArthurDeath():
	'Removes the DLL\'s <WW2_MAC_LOST=turn>, so the risen MacArthur counts as alive (his first death\'s penalty stays paid)'
	szData = gc.getGame().getScriptData()
	i = szData.find(TAG_MAC_LOST)
	if i == -1:
		return False
	j = szData.find(">", i)
	gc.getGame().setScriptData(szData[:i] + szData[j + 1:])
	return True

def macArthurToCapital():
	'''He comes home to lead the coup: moved to the capital, or, if he is dead, brought back to life there.
	Returns what happened, for the log.'''
	pCity = capitalCity()
	if pCity is None:
		return "no American city: no MacArthur"
	iMac = gc.getInfoTypeForString("UNIT_MACARTHUR")
	if iMac < 0:
		return "no UNIT_MACARTHUR"
	pMac = findMacArthur()
	if pMac is None:
		bWasDead = forgetMacArthurDeath()
		pMac = gc.getPlayer(AMERICA).initUnit(iMac, pCity.getX(), pCity.getY(), UnitAITypes.UNITAI_GENERAL, DirectionTypes.DIRECTION_SOUTH)
		pMac.setName("Douglas MacArthur")
		pMac.finishMoves()
		WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_MACARTHUR_RISES", (pCity.getName(), )), "AS2D_POSITIVE_DINK")
		return "MacArthur brought back to life in %s (death mark removed %d), unit id %d" % (pCity.getName(), bWasDead, pMac.getID())
	szFrom = "(%d,%d)" % (pMac.getX(), pMac.getY())
	if pMac.getX() != pCity.getX() or pMac.getY() != pCity.getY():
		pMac.setXY(pCity.getX(), pCity.getY(), False, True, False)
	pMac.finishMoves()
	return "MacArthur moved from %s to %s" % (szFrom, pCity.getName())

def addCaesarBuildings(pCity):
	'The Caesar regime in one American city; the continental US also gets martial law'
	iCaesar = gc.getInfoTypeForString("BUILDING_CAESAR_REGIME")
	iLaw = gc.getInfoTypeForString("BUILDING_MARTIAL_LAW")
	if iCaesar >= 0:
		pCity.setNumRealBuilding(iCaesar, 1)
	if iLaw >= 0 and pCity.plot().getArea() == gc.getMap().plot(CONTINENTAL_US_PLOT[0], CONTINENTAL_US_PLOT[1]).getArea():
		pCity.setNumRealBuilding(iLaw, 1)
		return 1
	return 0

def applyRefusal(iPlayer):
	'EVENT_AMERICA_PEACE_2: the President tries to sue for peace, and MacArthur overthrows him'
	pPlayer = gc.getPlayer(iPlayer)
	iTurn = gc.getGame().getGameTurn()
	szMac = macArthurToCapital()
	# build 35 (Tigran, 28 Dec 2026: "When AI USA gets MacArthur as leader make same switch as French Petain to De Gaulle"):
	# America's leader becomes MacArthur (picture from his unit button, George Washington's personality from Leoreth's
	# Dawn of Civilization, FDR's traits). Japan's fanatic regime keeps Hirohito. A human keeps a name they typed.
	iMacLeader = gc.getInfoTypeForString("LEADER_MACARTHUR")
	if iMacLeader >= 0 and pPlayer.getLeaderType() != iMacLeader:
		pPlayer.ww2ChangeLeader(iMacLeader, u"")
	WW2Surrender.setTag(TAG_COUP_LEFT, COUP_ANARCHY_TURNS)
	if not isCaesar():
		gc.getGame().setScriptData(gc.getGame().getScriptData() + TAG_CAESAR)
	iNeed = COUP_ANARCHY_TURNS - pPlayer.getAnarchyTurns()
	if iNeed > 0:
		pPlayer.changeAnarchyTurns(iNeed)
	iCities = 0
	iHome = 0
	(pCity, iIter) = pPlayer.firstCity(False)
	while pCity:
		iHome += addCaesarBuildings(pCity)
		iCities += 1
		(pCity, iIter) = pPlayer.nextCity(iIter, False)
	CvUtil.pyPrint("WW2 turn %d: America refused to sue for peace (MacArthur's coup): anarchy %d turns; Caesar regime in %d cities, %d on the continental US; %s" % (iTurn, pPlayer.getAnarchyTurns(), iCities, iHome, szMac.encode("ascii", "replace")))


## The coup anarchy, kept exactly as Japan's (see WW2Surrender: begin and end of the player's turn processing)

def logPeace(iTurn):
	'Every 5 turns from turn 40 to turn 70: one log line with what still stands between Japan and America\'s peace offer'
	if iTurn < 40 or iTurn > PEACE_TURN or iTurn % 5 != 0:
		return
	lMissing = []
	for (szName, bPass, szDetail) in peaceChecks(False):
		if not bPass:
			lMissing.append("%s [%s]" % (szName, szDetail.split(" (classes")[0]))
	if not lMissing:
		lMissing.append("nothing")
	CvUtil.pyPrint("WW2 US peace turn %d: still missing: %s" % (iTurn, "; ".join(lMissing)))

def onBeginPlayerTurn(iTurn, iPlayer):
	'Start of America\'s turn processing: this processing runs in anarchy and uses up one coup turn'
	if iPlayer != AMERICA:
		return
	logPeace(iTurn)
	iLeft = WW2Surrender.getTag(TAG_COUP_LEFT)
	if iLeft <= 0:
		return
	WW2Surrender.keepCoupAnarchy(gc.getPlayer(iPlayer), iLeft, iTurn)
	WW2Surrender.setTag(TAG_COUP_LEFT, iLeft - 1)

def onEndPlayerTurn(iTurn, iPlayer):
	'End of America\'s turn processing: the anarchy left matches the coup turns left; the tag goes when none are left'
	if iPlayer != AMERICA:
		return
	iLeft = WW2Surrender.getTag(TAG_COUP_LEFT)
	if iLeft < 0:
		return
	if iLeft == 0:
		WW2Surrender.setTag(TAG_COUP_LEFT, -1)
		CvUtil.pyPrint("WW2 turn %d: American coup anarchy over; the Caesar regime rules America" % iTurn)
		return
	WW2Surrender.keepCoupAnarchy(gc.getPlayer(iPlayer), iLeft, iTurn)

def onGoldenAge(iPlayer):
	'A golden age wipes anarchy: put the coup anarchy back at once'
	if iPlayer != AMERICA:
		return
	iLeft = WW2Surrender.getTag(TAG_COUP_LEFT)
	if iLeft > 0:
		WW2Surrender.keepCoupAnarchy(gc.getPlayer(iPlayer), iLeft, gc.getGame().getGameTurn())

def onCityAcquired(iPreviousOwner, iNewOwner, pCity, bConquest):
	if iNewOwner == AMERICA and isCaesar():
		addCaesarBuildings(pCity)
