## WWII in the Pacific+ (Tigranes, build 36): planes that a script gives or moves keep to the city's plane limit.
##
## Tigran (30 Dec 2026): "notice how many planes are in CHinese capital! Script puts them there without regard to city
## airplane limit rules!" Every script that gives a plane (Lend-Lease, event reinforcements, quest rewards, the Soviet
## gift to Mao, the Toucans) puts it in one fixed city. The game checks the limit when a plane flies or is trained, not
## when a script creates it or sets it down.
##
## The limit is the game's own: 2 planes in a city, 3 more with an Airbase, 1 more with an Air Transport, counted for
## each team on its own. Planes aboard a ship and Kamikazes take no place.
##
## - onUnitCreated reports every new plane here (also those the DLL makes), and a script that moves planes calls note().
##   As soon as the event is over (wrapEvents), or else at the next turn start, a plane that is one too many flies to its
##   nation's nearest city with room. A person is told where it went.
## - No city of the nation has room: the plane stays, over the limit, and looks again at each start of its nation's turn
##   (its owner and id are kept in the game script data). No plane is ever destroyed here.
## - Only planes given or moved by a script are looked at. Since build 37's map audit no base starts over the limit (the
##   extra planes of Phnom-Penh, Formosa and three other bases moved to bases with room), and a city that loses its
##   Airbase keeps its planes, as before.
## - A game saved before this rule is tidied once (tidyOldSave).
## - Build 37 patches (Tigran, 2 Jan 2027: "Japan should treat Vichy and Thai cities and Forts as her own when placing planes or
##   units"): Japan's planes may go to the cities of her vassals (Vichy France while it is one, Siam) and to the Forts of all three,
##   nearest first, as if they were her own. A Fort holds 2 planes of each team (CITY_AIR_UNIT_CAPACITY). Other nations: own cities only.
## Cost: a list that is nearly always empty, looked at once per player turn. Finding a base for a Japanese plane also looks at the
## Forts: the map is scanned for them once a turn at most, and only when a Japanese plane needs a base.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()
localText = CyTranslator()

TAG_WAIT = "<WW2_AIR_WAIT="	# planes over the limit with no city to go to: owner:id,owner:id
TAG_TIDY = "<WW2_AIR_TIDY>"	# this game needs no tidying (again)
FIRST_TURN = 22			# the scenario's first turn
JAPAN = 0

lNew = []	# (owner, unit id) of planes not looked at yet
tForts = (-1, [])	# build 37 patches: (game turn, [(x, y)] of the tiles with a Fort), made when first needed in a turn
iDepth = 0	# how many event functions are running inside each other

def reset():
	'A game starts or is loaded: the planes of the map are no gifts'
	global iDepth
	del lNew[:]
	iDepth = 0

def takesRoom(iUnitType):
	pInfo = gc.getUnitInfo(iUnitType)
	return pInfo.getDomainType() == DomainTypes.DOMAIN_AIR and pInfo.getAirUnitCap() > 0

def note(pUnit):
	'A script has given or moved this unit. Anything but a plane is ignored.'
	if takesRoom(pUnit.getUnitType()) and gc.getGame().isFinalInitialized():
		lNew.append((pUnit.getOwner(), pUnit.getID()))

def room(pPlot, iTeam):
	'Free places for planes of this team in the city on this tile; below 0 if it holds too many'
	pCity = pPlot.getPlotCity()
	return pCity.getAirUnitCapacity(pCity.getTeam()) - pPlot.countNumAirUnits(iTeam)

def basePlayers(iPlayer, lSkip=()):
	'''Build 37 patches: the players whose cities take this player's planes as her own. For Japan: Japan and her vassals (Vichy France
	while it is one, Siam), minus the players in lSkip. For anyone else: that player.'''
	lPlayers = [iPlayer]
	if iPlayer == JAPAN:
		iTeam = gc.getPlayer(JAPAN).getTeam()
		for iLoop in range(gc.getMAX_CIV_PLAYERS()):
			pLoop = gc.getPlayer(iLoop)
			if iLoop != JAPAN and pLoop.isAlive() and gc.getTeam(pLoop.getTeam()).isVassal(iTeam):
				lPlayers.append(iLoop)
	return [i for i in lPlayers if i not in lSkip]

def fortTiles():
	'Build 37 patches: the tiles with a Fort (an improvement that acts as a city), found once a turn'
	global tForts
	iTurn = gc.getGame().getGameTurn()
	if tForts[0] != iTurn:
		lTiles = []
		pMap = gc.getMap()
		for i in range(pMap.numPlots()):
			pPlot = pMap.plotByIndex(i)
			iImprovement = pPlot.getImprovementType()
			if iImprovement >= 0 and not pPlot.isCity() and gc.getImprovementInfo(iImprovement).isActsAsCity():
				lTiles.append((pPlot.getX(), pPlot.getY()))
		tForts = (iTurn, lTiles)
	return tForts[1]

def fortRoom(pPlot, iTeam):
	'Free places for planes of this team in the Fort on this tile'
	return gc.getDefineINT("CITY_AIR_UNIT_CAPACITY") - pPlot.countNumAirUnits(iTeam)

def findBasePlot(iPlayer, iX, iY, bForts, lSkip=()):
	'''The tile of the base nearest to (iX, iY) with room for one more plane of this player, or None: the player's cities (Japan's: also
	her vassals', build 37 patches) and, with bForts, for Japan also the Forts of all of them. The tile itself comes first; a base on
	another landmass counts as three times as far, as in CvUnit::jumpToNearestValidPlot. On equal distance Japan's own city wins.'''
	iTeam = gc.getPlayer(iPlayer).getTeam()
	iArea = gc.getMap().plot(iX, iY).getArea()
	lPlayers = basePlayers(iPlayer, lSkip)
	lBases = [] # (distance, rank, x, y): rank 0 own city, 1 a vassal's city, 2 a Fort
	for iOwner in lPlayers:
		(pCity, iter) = gc.getPlayer(iOwner).firstCity(False)
		while pCity:
			pPlot = pCity.plot()
			if room(pPlot, iTeam) > 0:
				lBases.append((plotDistance(iX, iY, pCity.getX(), pCity.getY()), int(iOwner != iPlayer), pCity.getX(), pCity.getY()))
			(pCity, iter) = gc.getPlayer(iOwner).nextCity(iter, False)
	if bForts and iPlayer == JAPAN:
		for (iFX, iFY) in fortTiles():
			pPlot = gc.getMap().plot(iFX, iFY)
			if pPlot.getOwner() in lPlayers and fortRoom(pPlot, iTeam) > 0 and not pPlot.isVisibleEnemyUnit(iPlayer):
				lBases.append((plotDistance(iX, iY, iFX, iFY), 2, iFX, iFY))
	pBest = None
	tBest = None
	for (iDistance, iRank, iBX, iBY) in lBases:
		pPlot = gc.getMap().plot(iBX, iBY)
		if pPlot.getArea() != iArea:
			iDistance = iDistance * 3
		if tBest is None or (iDistance, iRank) < tBest:
			tBest = (iDistance, iRank)
			pBest = pPlot
	return pBest

def findBase(iPlayer, iX, iY, lSkip=()):
	'''The city nearest to the tile that has room for one more plane of this player, or None (cities only: Lend-Lease and the like
	need a city). Japan's planes may use her vassals' cities too (build 37 patches).'''
	pPlot = findBasePlot(iPlayer, iX, iY, False, lSkip)
	if pPlot is None:
		return None
	return pPlot.getPlotCity()

def baseName(pPlot):
	'Build 37 patches: the name of a city, or "the Fort at x,y", for messages'
	if pPlot.isCity():
		return pPlot.getPlotCity().getName()
	return localText.getText("TXT_KEY_WW2_FORT_AT", (pPlot.getX(), pPlot.getY()))

def overLimit(pUnit):
	if pUnit is None or pUnit.isNone() or pUnit.isDead() or pUnit.isCargo() or not takesRoom(pUnit.getUnitType()):
		return False
	pPlot = pUnit.plot()
	return pPlot.isCity() and room(pPlot, pUnit.getTeam()) < 0

def fitIn(pUnit):
	'Moves the plane if its city holds too many. False: it has to stay over the limit for now.'
	if not overLimit(pUnit):
		return True
	iOwner = pUnit.getOwner()
	pFrom = pUnit.plot().getPlotCity()
	pTo = findBasePlot(iOwner, pUnit.getX(), pUnit.getY(), True) # build 37 patches: a tile; Japan's may be a vassal's city or a Fort
	if pTo is None:
		return False
	szUnit = gc.getUnitInfo(pUnit.getUnitType()).getType()
	pUnit.setXY(pTo.getX(), pTo.getY(), False, True, False)
	CvUtil.pyPrint("WW2 turn %d: plane limit: %s of player %d goes from %d,%d to %d,%d (owner %d)" % (gc.getGame().getGameTurn(), szUnit, iOwner, pFrom.getX(), pFrom.getY(), pTo.getX(), pTo.getY(), pTo.getOwner()))
	if gc.getPlayer(iOwner).isHuman():
		szText = localText.getText("TXT_KEY_WW2_AIR_NO_ROOM", (pUnit.getNameKey(), pFrom.getNameKey(), baseName(pTo)))
		CyInterface().addMessage(iOwner, False, gc.getEVENT_MESSAGE_TIME(), szText, None, InterfaceMessageTypes.MESSAGE_TYPE_INFO, pUnit.getButton(), ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), pTo.getX(), pTo.getY(), True, True)
	return True

def getWaiting():
	szData = gc.getGame().getScriptData()
	i = szData.find(TAG_WAIT)
	if i == -1:
		return []
	lWaiting = []
	for szPair in szData[i + len(TAG_WAIT):szData.find(">", i)].split(","):
		lPair = szPair.split(":")
		lWaiting.append((int(lPair[0]), int(lPair[1])))
	return lWaiting

def setWaiting(lWaiting):
	szData = gc.getGame().getScriptData()
	i = szData.find(TAG_WAIT)
	if i != -1:
		szData = szData[:i] + szData[szData.find(">", i) + 1:]
	if len(lWaiting) > 0:
		szData = szData + TAG_WAIT + ",".join(["%d:%d" % tPlane for tPlane in lWaiting]) + ">"
	gc.getGame().setScriptData(szData)

def settle():
	'Looks at the planes given or moved since the last time'
	if len(lNew) == 0:
		return
	lPlanes = lNew[:]
	del lNew[:]
	lStay = []
	for (iOwner, iID) in lPlanes:
		if not fitIn(gc.getPlayer(iOwner).getUnit(iID)):
			lStay.append((iOwner, iID))
	if len(lStay) > 0:
		lWaiting = getWaiting()
		for tPlane in lStay:
			if tPlane not in lWaiting:
				lWaiting.append(tPlane)
				CvUtil.pyPrint("WW2 turn %d: plane limit: no city of player %d has room, plane %d waits" % (gc.getGame().getGameTurn(), tPlane[0], tPlane[1]))
		setWaiting(lWaiting)

def onBeginPlayerTurn(iPlayer):
	settle()
	lWaiting = getWaiting()
	if len(lWaiting) == 0:
		return
	lStay = []
	for (iOwner, iID) in lWaiting:
		if iOwner != iPlayer or not fitIn(gc.getPlayer(iOwner).getUnit(iID)):
			lStay.append((iOwner, iID))
	if len(lStay) != len(lWaiting):
		setWaiting(lStay)

def makeRoom(pUnit):
	'This plane has a job in the city where it stands (the Buffalos at MIDWAY): if there is one too many, the newest other plane of its owner leaves'
	if not overLimit(pUnit):
		return
	lOthers = planesAt(pUnit.plot(), pUnit.getTeam())
	for (iAge, pOther) in lOthers:
		if pOther.getOwner() == pUnit.getOwner() and pOther.getID() != pUnit.getID():
			fitIn(pOther)
			return

def planesAt(pPlot, iTeam):
	'(-id, plane) for the planes of this team that take a place on this tile, the newest first'
	lPlanes = []
	for i in range(pPlot.getNumUnits()):
		pUnit = pPlot.getUnit(i)
		if pUnit.getTeam() == iTeam and not pUnit.isDead() and not pUnit.isCargo() and takesRoom(pUnit.getUnitType()):
			lPlanes.append((-pUnit.getID(), pUnit))
	lPlanes.sort(lambda a, b: cmp(a[0], b[0]))
	return lPlanes

def tidyOldSave(iGameTurn):
	'''Once, in a game saved before this rule: in every city over the limit the newest planes leave. Not in a new game, whose opening
	bases are over the limit on purpose.'''
	szData = gc.getGame().getScriptData()
	if szData.find(TAG_TIDY) != -1:
		return
	gc.getGame().setScriptData(szData + TAG_TIDY)
	if iGameTurn <= FIRST_TURN + 1:
		return
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if not pPlayer.isAlive():
			continue
		lPlots = []
		(pUnit, iter) = pPlayer.firstUnit(False)
		while pUnit:
			if overLimit(pUnit):
				tPlot = (pUnit.getX(), pUnit.getY())
				if tPlot not in lPlots:
					lPlots.append(tPlot)
			(pUnit, iter) = pPlayer.nextUnit(iter, False)
		for (iX, iY) in lPlots:
			for (iAge, pPlane) in planesAt(gc.getMap().plot(iX, iY), pPlayer.getTeam()):
				if pPlane.getOwner() == iPlayer and overLimit(pPlane):
					lNew.append((iPlayer, pPlane.getID()))
	settle()

def wrapEvents(dNames):
	'''Called once by CvRandomEventInterface with its own names: after every event's apply... function the planes it gave are looked at.
	Only after the outermost one, when planes meant for a ship are aboard.'''
	for szName in dNames.keys():
		if szName[:5] == "apply" and callable(dNames[szName]):
			dNames[szName] = wrapped(dNames[szName])

def wrapped(fApply):
	def applyAndSettle(*args):
		global iDepth
		iDepth += 1
		try:
			result = fApply(*args)
		finally:
			iDepth -= 1
		if iDepth == 0:
			settle()
		return result
	return applyAndSettle
