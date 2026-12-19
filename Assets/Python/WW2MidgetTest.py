## WWII in the Pacific+ (Tigranes, build 26 patch): the Ko-hyoteki midget submarine test.
##
## Runs only when tools/autorun/Start-Autorun.ps1 is started with -Test midget (a "test=midget" line in
## autorun.txt), on the scenario's first turn with Japan in the person's seat (-NewGame). Before the autoplay
## starts it checks the two midgets the map puts aboard the submarines off Pearl Harbor, sends them in, and
## tries the other cases with units it makes for the test and removes again. Every result is one
## "WW2 midget test" line in PythonDbg.log (logging on in CivilizationIV.ini). One attack at a time, each
## with a frame limit, so the test always ends; it costs nothing in a normal game, as it never runs there.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()

PEARL = (125, 63)          # Pearl Harbor (USA)
OFF_PEARL = (125, 62)      # coast tile south of the harbour, where the map's two midgets ride submarines
CRUISERS = (126, 62)       # coast tile with four US cruisers, next to OFF_PEARL
OCEAN_NEXT = (124, 61)     # open ocean next to OFF_PEARL: a US destroyer is put there for the test
JOHNSTON = (114, 58)       # US port with no units at all
OFF_JOHNSTON = (113, 58)
HILO = (131, 61)           # US port with one machine gun and no ships
OFF_HILO = (130, 62)
HIROSHIMA = (59, 77)       # Japanese port with submarines 21 and 6
HIROSHIMA_COAST = (58, 77) # empty coast tile next to Hiroshima: a US destroyer is put there for the test
JAPAN_LAND = (60, 77)      # Japanese land next to Hiroshima, not a city
TOKYO = (66, 78)
OFF_TOKYO = (67, 77)        # Tokyo's one water neighbour

MAX_FRAMES = 600           # frames one attack may take before the test gives up on it
SETTLE_FRAMES = 20         # frames with no combat before an attack counts as finished


def log(szText):
	CvUtil.pyPrint("WW2 midget test: " + szText)

def name(pUnit):
	try:
		return str(pUnit.getName())
	except:
		return "unit %d" % pUnit.getID()

def plot(t):
	return CyMap().plot(t[0], t[1])

def unitType(szType):
	return gc.getInfoTypeForString(szType)

def getUnit(t):
	'(owner, id) -> CyUnit, or None when the unit is gone'
	pUnit = gc.getPlayer(t[0]).getUnit(t[1])
	if pUnit == None or pUnit.isNone() or pUnit.isDead():
		return None
	return pUnit

def shipsAt(t, iOwner):
	'Damage of each ship of iOwner on a tile, by unit id'
	pPlot = plot(t)
	dShips = {}
	for i in range(pPlot.getNumUnits()):
		pUnit = pPlot.getUnit(i)
		if pUnit.getOwner() == iOwner and pUnit.getDomainType() == DomainTypes.DOMAIN_SEA:
			dShips[pUnit.getID()] = (name(pUnit), pUnit.getDamage())
	return dShips

def landAt(t, iOwner):
	pPlot = plot(t)
	iCount = 0
	for i in range(pPlot.getNumUnits()):
		pUnit = pPlot.getUnit(i)
		if pUnit.getOwner() == iOwner and pUnit.getDomainType() == DomainTypes.DOMAIN_LAND:
			iCount += 1
	return iCount


class MidgetTest:

	def __init__(self):
		self.lJobs = []        # attacks still to make: (label, unit key, target tile, target owner)
		self.job = None        # the attack under way
		self.iFrames = 0
		self.iQuiet = 0
		self.lMade = []        # (owner, id) of every unit the test made, removed at the end
		self.bDone = False

	def make(self, iOwner, szType, t, eAI):
		pUnit = gc.getPlayer(iOwner).initUnit(unitType(szType), t[0], t[1], eAI, DirectionTypes.DIRECTION_SOUTH)
		self.lMade.append((iOwner, pUnit.getID()))
		return pUnit

	def describe(self, szLabel, pMidget):
		pTransport = pMidget.getTransportUnit()
		szCargo = "not aboard"
		if pMidget.isCargo() and pTransport != None and not pTransport.isNone():
			szCargo = "aboard " + name(pTransport)
		# build 26 patch: midgets are hidden like submarines; "hidden from USA 1" means the US team cannot see it there
		iUSTeam = gc.getPlayer(1).getTeam()
		log("%s: %s at (%d,%d) %s, canAttack %d, moves %d, hidden from USA %d" % (szLabel, name(pMidget), pMidget.getX(), pMidget.getY(), szCargo, pMidget.canAttack(), pMidget.getMoves(), pMidget.isInvisible(iUSTeam, False)))

	def canHit(self, szLabel, pMidget, t, szExpect):
		bCan = pMidget.canMoveInto(plot(t), True, False, False)
		log("%s: may attack (%d,%d): %d (fixed build should say %s)" % (szLabel, t[0], t[1], bCan, szExpect))
		return bCan

	def start(self):
		iKo = unitType("UNIT_KO_HYOTEKI")
		pJapan = gc.getPlayer(0)
		pJapanTeam = gc.getTeam(pJapan.getTeam())
		log("start, turn %d, Japan human %d, at war with USA %d, with Britain %d" % (gc.getGame().getGameTurn(), pJapan.isHuman(), pJapanTeam.isAtWar(gc.getPlayer(1).getTeam()), pJapanTeam.isAtWar(gc.getPlayer(2).getTeam())))
		if iKo < 0:
			log("UNIT_KO_HYOTEKI not found, test stopped")
			self.bDone = True
			return

		# 1. the map's midgets: aboard their submarines off Pearl Harbor?
		lMap = []
		(pUnit, iter) = pJapan.firstUnit(False)
		while pUnit:
			if pUnit.getUnitType() == iKo:
				lMap.append(pUnit)
			(pUnit, iter) = pJapan.nextUnit(iter, False)
		log("1. map midgets: %d (the map should give 2, aboard submarines at (%d,%d))" % (len(lMap), OFF_PEARL[0], OFF_PEARL[1]))
		for pMidget in lMap:
			self.describe("1. map midget", pMidget)

		# 2. Pearl Harbor itself: the strongest ship in port, never the troops, never a capture
		# 3. the four cruisers on the coast tile next to them
		if len(lMap) >= 1:
			if self.canHit("2. Pearl Harbor", lMap[0], PEARL, "1"):
				self.lJobs.append(("2. Pearl Harbor", (0, lMap[0].getID()), PEARL, 1))
		if len(lMap) >= 2:
			if self.canHit("3. cruisers on the coast", lMap[1], CRUISERS, "1"):
				self.lJobs.append(("3. cruisers on the coast", (0, lMap[1].getID()), CRUISERS, 1))

		# 4. a ship on open ocean: never
		pSub = self.make(0, "UNIT_SUBMARINE", OFF_PEARL, UnitAITypes.UNITAI_RESERVE_SEA)
		pMidget = self.make(0, "UNIT_KO_HYOTEKI", OFF_PEARL, UnitAITypes.UNITAI_ATTACK)
		self.make(1, "UNIT_DESTROYER", OCEAN_NEXT, UnitAITypes.UNITAI_ATTACK_SEA)
		self.describe("4. test midget", pMidget)
		self.canHit("4. destroyer on open ocean", pMidget, OCEAN_NEXT, "0")

		# 5. a US port with nobody in it: no attack, and no capture
		self.make(0, "UNIT_SUBMARINE", OFF_JOHNSTON, UnitAITypes.UNITAI_RESERVE_SEA)
		pMidget = self.make(0, "UNIT_KO_HYOTEKI", OFF_JOHNSTON, UnitAITypes.UNITAI_ATTACK)
		self.describe("5. test midget", pMidget)
		self.canHit("5. empty port Johnston", pMidget, JOHNSTON, "0")

		# 6. a US port with troops and no ships: no attack on the troops
		self.make(0, "UNIT_SUBMARINE", OFF_HILO, UnitAITypes.UNITAI_RESERVE_SEA)
		pMidget = self.make(0, "UNIT_KO_HYOTEKI", OFF_HILO, UnitAITypes.UNITAI_ATTACK)
		self.describe("6. test midget", pMidget)
		self.canHit("6. Hilo, troops only", pMidget, HILO, "0")

		# 7. built in Hiroshima: it loads onto a submarine in port
		pMidget = self.make(0, "UNIT_KO_HYOTEKI", HIROSHIMA, UnitAITypes.UNITAI_ATTACK)
		pPort = plot(HIROSHIMA)
		pTransport = None
		for i in range(pPort.getNumUnits()):
			pLoop = pPort.getUnit(i)
			if pLoop.getOwner() == 0 and pLoop.getUnitType() == unitType("UNIT_SUBMARINE"):
				pTransport = pLoop
				break
		if pTransport == None:
			log("7. Hiroshima: no submarine in port")
		else:
			log("7. Hiroshima: may load onto %s: %d (should say 1)" % (name(pTransport), pMidget.canLoadUnit(pTransport, pPort)))
			# (Python has no MISSION_LOAD to press Load with; the check above is the rule the Load button uses)

		# 8. from a port: a midget in Hiroshima attacks a ship on the coast next to it
		pMidget = self.make(0, "UNIT_KO_HYOTEKI", HIROSHIMA, UnitAITypes.UNITAI_ATTACK)
		self.make(1, "UNIT_DESTROYER", HIROSHIMA_COAST, UnitAITypes.UNITAI_ATTACK_SEA)
		self.describe("8. test midget", pMidget)
		if self.canHit("8. from a port, destroyer on the coast", pMidget, HIROSHIMA_COAST, "1"):
			self.lJobs.append(("8. from a port, destroyer on the coast", (0, pMidget.getID()), HIROSHIMA_COAST, 1))

		# 9. beached on land: no attack
		pMidget = self.make(0, "UNIT_KO_HYOTEKI", JAPAN_LAND, UnitAITypes.UNITAI_ATTACK)
		self.describe("9. beached midget (canAttack should be 0)", pMidget)

		# 10. the Tokyo event: a US submarine next to Tokyo does not set it off, a US destroyer does. The
		# event itself is fired in afterAutoplayStarts, once the AI plays Japan (Japan's own AI may sink a
		# destroyer left here before its turn ends, so it can't be left to wait for the end of the turn).
		try:
			import CvRandomEventInterface
			pUSSub = self.make(1, "UNIT_SUBMARINE", OFF_TOKYO, UnitAITypes.UNITAI_ATTACK_SEA)
			log("10. Tokyo event, US submarine next to Tokyo: %d (should say 0)" % CvRandomEventInterface.ww2EnemySurfaceShipNextTo(0, TOKYO))
			pUSSub.kill(False, PlayerTypes.NO_PLAYER)
			self.make(1, "UNIT_DESTROYER", OFF_TOKYO, UnitAITypes.UNITAI_ATTACK_SEA)
			log("10. Tokyo event, US destroyer next to Tokyo: %d (should say 1)" % CvRandomEventInterface.ww2EnemySurfaceShipNextTo(0, TOKYO))
		except:
			log("10. Tokyo event check not there (old build)")

	def update(self):
		'Called every frame; True once the test is over'
		if self.bDone:
			return True
		if self.job == None:
			if len(self.lJobs) == 0:
				self.finish()
				return True
			self.begin(self.lJobs.pop(0))
			return False
		self.iFrames += 1
		szLabel, tKey, tTarget, iEnemy, dBefore, iLandBefore, iCityOwner = self.job
		pMidget = getUnit(tKey)
		bBusy = False
		if pMidget != None and (pMidget.isFighting() or pMidget.isAttacking()):
			bBusy = True
		pTarget = plot(tTarget)
		for i in range(pTarget.getNumUnits()):
			if pTarget.getUnit(i).isFighting():
				bBusy = True
		if bBusy:
			self.iQuiet = 0
		else:
			self.iQuiet += 1
		if self.iQuiet >= SETTLE_FRAMES or self.iFrames >= MAX_FRAMES:
			self.end()
		return False

	def begin(self, tJob):
		szLabel, tKey, tTarget, iEnemy = tJob
		pMidget = getUnit(tKey)
		if pMidget == None:
			log("%s: midget gone before its attack" % szLabel)
			return
		dBefore = shipsAt(tTarget, iEnemy)
		iLandBefore = landAt(tTarget, iEnemy)
		iCityOwner = -1
		if plot(tTarget).isCity():
			iCityOwner = plot(tTarget).getPlotCity().getOwner()
		log("%s: attacking (%d,%d): %d enemy ships, %d enemy troops there" % (szLabel, tTarget[0], tTarget[1], len(dBefore), iLandBefore))
		pMidget.getGroup().pushMission(MissionTypes.MISSION_MOVE_TO, tTarget[0], tTarget[1], 0, False, True, MissionAITypes.NO_MISSIONAI, plot(tTarget), pMidget)
		self.job = (szLabel, tKey, tTarget, iEnemy, dBefore, iLandBefore, iCityOwner)
		self.iFrames = 0
		self.iQuiet = 0

	def end(self):
		szLabel, tKey, tTarget, iEnemy, dBefore, iLandBefore, iCityOwner = self.job
		self.job = None
		dAfter = shipsAt(tTarget, iEnemy)
		lChanges = []
		for iID in dBefore.keys():
			szName, iDamage = dBefore[iID]
			if not dAfter.has_key(iID):
				lChanges.append("%s sunk" % szName)
			elif dAfter[iID][1] != iDamage:
				lChanges.append("%s damage %d -> %d" % (szName, iDamage, dAfter[iID][1]))
		if len(lChanges) == 0:
			lChanges.append("no ship hit")
		pMidget = getUnit(tKey)
		if pMidget == None:
			szMidget = "midget lost"
		else:
			szMidget = "midget still alive at (%d,%d)" % (pMidget.getX(), pMidget.getY())
		szCity = ""
		if iCityOwner >= 0:
			szCity = ", port owner %d -> %d" % (iCityOwner, plot(tTarget).getPlotCity().getOwner())
		log("%s: result after %d frames: %s; troops %d -> %d; %s%s" % (szLabel, self.iFrames, "; ".join(lChanges), iLandBefore, landAt(tTarget, iEnemy), szMidget, szCity))

	def finish(self):
		iRemoved = 0
		for tKey in self.lMade:
			pUnit = getUnit(tKey)
			if pUnit != None:
				pUnit.kill(False, PlayerTypes.NO_PLAYER)
				iRemoved += 1
		log("done, %d test units removed" % iRemoved)
		self.bDone = True

	def afterAutoplayStarts(self):
		'''10b. With the AI now playing Japan: a US destroyer next to Tokyo, then the event is fired the way
		the game fires it at the end of Japan's turn. The AI takes the event on the spot, so 3 midgets
		should appear in Tokyo and "WW2 event: midgets defend Tokyo" should be logged. All are removed
		again, and the event then counts as used for this test game.'''
		iTrigger = unitType("EVENTTRIGGER_MIDGET_TOKYO")
		if iTrigger < 0:
			log("10b. Tokyo event not there (old build)")
			return
		pJapan = gc.getPlayer(0)
		iMidget = unitType("UNIT_KO_HYOTEKI")
		def midgetsInTokyo():
			lIDs = []
			pPlot = plot(TOKYO)
			for i in range(pPlot.getNumUnits()):
				pUnit = pPlot.getUnit(i)
				if pUnit.getUnitType() == iMidget and pUnit.getOwner() == 0:
					lIDs.append(pUnit.getID())
			return lIDs
		lBefore = midgetsInTokyo()
		pShip = gc.getPlayer(1).initUnit(unitType("UNIT_DESTROYER"), OFF_TOKYO[0], OFF_TOKYO[1], UnitAITypes.UNITAI_ATTACK_SEA, DirectionTypes.DIRECTION_SOUTH)
		log("10b. Tokyo event: Japan human %d, trigger weight %d (should be -1)"  % (pJapan.isHuman(), pJapan.getEventTriggerWeight(iTrigger)))
		pJapan.trigger(iTrigger)
		lNew = [i for i in midgetsInTokyo() if i not in lBefore]
		log("10b. Tokyo event fired: %d new midgets in Tokyo (should say 3)" % len(lNew))
		for iID in lNew:
			pJapan.getUnit(iID).kill(False, PlayerTypes.NO_PLAYER)
		if not pShip.isNone() and not pShip.isDead():
			pShip.kill(False, PlayerTypes.NO_PLAYER)
		log("10b. done, the destroyer and %d midgets removed" % len(lNew))


def onCombatResult(argsList):
	'Logs every fight a Ko-hyoteki is in, test or not (only while the test runs, see CvWWIIEventManager)'
	pWinner, pLoser = argsList
	iKo = unitType("UNIT_KO_HYOTEKI")
	if pWinner.getUnitType() == iKo or pLoser.getUnitType() == iKo:
		log("combat: %s (player %d) beat %s (player %d) at (%d,%d), winner damage %d" % (name(pWinner), pWinner.getOwner(), name(pLoser), pLoser.getOwner(), pLoser.getX(), pLoser.getY(), pWinner.getDamage()))
