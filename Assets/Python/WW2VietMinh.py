## WWII in the Pacific+ (Tigranes, build 37): the First Indochina War, for flavor only.
##
## Tigran (2 Jan 2027): "script some first Indochina war situation. No major events or new civilizations, mostly for flavor. So
## basically partisan activity by barbarian Chinese infantry, 45 units named after some Ho Chi Minh units over there."
##
## Once the game goes on after V-J Day (the map of 1946 has been drawn, WW2Map1946.TAG_MAP1946), now and then a Viet Minh band,
## a barbarian Chinese Infantry '45 named after a real Viet Minh unit, appears in the jungle or the hills two or three tiles from a
## city of Indochina that France holds, most often near Hanoi (Tonkin was the Viet Minh's heartland). Every player gets a short
## message. A band pillages and ambushes. Until the unrest of 1945-1949 was added (WW2Insurgency.py) the Viet Minh promotion kept it out
## of cities; now, as every Independent, it may take one (Tigran, 2 Jan 2027: "allow them capturing cities"). A band that wanders more than WANDER tiles from every city of Indochina melts away, so
## the rest of the map never sees one.
##
## One random number a turn while the game is at war with Japan or before V-J Day: nothing else runs then. After V-J Day: one roll
## a turn; only when it succeeds are the barbarian units counted and 5 cities' 7x7 squares searched. No loops that can run away.
## WW2_VIET_MINH_CHANCE (GlobalDefinesAlt.xml): chance in percent per turn, 0 = off (also when the define is missing).
## WW2_VIET_MINH_MAX_BANDS: at most this many bands alive at once. At most one new band a turn.
##
## Build 37 additions (Tigran, 2 Jan 2027: "Number 1 and 2 is a go ... Chinese occupation will be symbolic: on VJ 1946 borders give French
## all their cities. After final KMT troops are established the largest stack starts relocated all the way to around Hue. It will buy Mao
## some time. Don't forget we don't know the exact VJ turn so everything must be scripted accordingly."):
## - a Binh Xuyen band near Saigon (until mid-1948, when the Binh Xuyen went over to the French);
## - three dated messages (DATED), each only if V-J Day came before its date: a date already past at V-J Day is skipped;
## - Lu Han's occupation (luHan): once, the turn after the civil war start (WW2Map1946.TAG_CHINAS) and the expulsion of neutrals, whatever the
##   turn of V-J Day, Nationalist China's largest land stack moves next to Hue and walks home by itself: the open borders Nationalist China and
##   France signed at the break with Vichy are kept (signed again if cancelled) until all of those units are back on Nationalist land
##   (WW2_LU_HAN_OCCUPATION, 1 = on, 0 = off). The cities stay French (the map of 1946 already gives France every city of Indochina).
##
## History: the Viet Minh, the League for the Independence of Vietnam, was founded by Ho Chi Minh in 1941. Its guerrillas took
## power in Hanoi in the August Revolution of 1945; the French came back to Saigon in September 1945 and to Hanoi in March 1946,
## and the war began in earnest with the Battle of Hanoi on 19 December 1946. Until 1950 it was a guerrilla war of ambushes and
## raids from the hills of Tonkin; the Viet Minh did not take and hold French towns until the border battles of late 1950.

from CvPythonExtensions import *
import CvUtil
import WW2Surrender

gc = CyGlobalContext()
localText = CyTranslator()

FRANCE = 9
TAG_MAP1946 = "<WW2_MAP_1946=" # as in WW2Map1946 (not imported here, so that this module stays light)
UNIT = "UNIT_CHINESE_INFANTRY_3" # Chinese Infantry '45
PROMOTION = "PROMOTION_VIET_MINH" # marks the band and tells the player what it is
PROMOTIONS = ("PROMOTION_COMBAT1", "PROMOTION_GUERILLA3", "PROMOTION_COMMANDO") # as the Chinese partisans
WANDER = 6 # a band farther than this from every city below melts away

HANOI = (35, 62)
HUE = (37, 57)
SAIGON = (36, 53)
PHNOM_PENH = (33, 53)
VIENTIANE = (33, 59)
# the cities of Indochina and how often a band appears near each (only while France holds it)
CITIES = ((HANOI, 4), (HUE, 2), (SAIGON, 2), (PHNOM_PENH, 1), (VIENTIANE, 1))

# Band names: the name, its home (None = any of the cities above), the first and the last turn it may appear. ASCII, no Vietnamese accents.
# Turns: Early January 1944 is turn 72, two turns a month ("Early" 1st-15th, "Late" 16th-end).
NAMES = (
	("Bac Son Guerrillas", HANOI, 0, 999), # the first guerrilla unit under the Party, Bac Son (Lang Son province), 1940
	("National Salvation Army", HANOI, 0, 999), # Cuu Quoc Quan, founded by Chu Van Tan on 23 February 1941
	("Propaganda Liberation Army", HANOI, 0, 999), # Giap's 34 soldiers, Tran Hung Dao forest (Cao Bang), 22 December 1944
	("Ba To Guerrillas", HUE, 0, 999), # the Ba To uprising in Quang Ngai, central Vietnam, 11 March 1945
	("Vietnam Liberation Army", None, 0, 999), # the merger of the two above, 15 May 1945
	("Ve Quoc Doan", None, 0, 999), # the National Defence Force, the army's name from September 1945
	("Capital Regiment", HANOI, 0, 999), # the 102nd, raised for the Battle of Hanoi, 1946-47
	("88th Tu Vu Regiment", None, 0, 999), # one of the two regiments the 308th Division was formed from
	("36th Regiment", None, 0, 999), # joined the 308th Division
	("Binh Xuyen", SAIGON, 0, 177), # the Saigon river gangs who fought the French beside the Viet Minh until mid-1948 (turn 178 = Early June 1948)
	("308th Vanguard Division", HANOI, 207, 999), # the first Viet Minh division, 28 August 1949 (turn 207 = Late August 1949)
)

# News of the war, by turn: (turn, text key, the city France must hold). Shown only if V-J Day came before that turn.
DATED = (
	(141, "TXT_KEY_WW2_INDOCHINA_HAIPHONG", HANOI), # 23 November 1946: the French cruiser Suffren shells Haiphong
	(143, "TXT_KEY_WW2_INDOCHINA_HANOI", HANOI), # 19 December 1946: the Battle of Hanoi, the war begins in earnest
	(196, "TXT_KEY_WW2_INDOCHINA_ELYSEE", SAIGON), # 8 March 1949: the Elysee Accords, Bao Dai's State of Vietnam
)

KMT = 3
TAG_CHINAS = "<WW2_CHINAS_1946=" # as in WW2Map1946: the civil war start
TAG_EXPEL = "<WW2_NEUTRALS_OUT_1946=" # as in WW2Map1946: the foreign troops left China
TAG_LU_HAN = "<WW2_LU_HAN=" # the turn Nationalist China's largest stack went to Hue
TAG_LU_HAN_HOME = "<WW2_LU_HAN_HOME=" # the turn the last of it was home (or none was left)
LU_HAN_MARK = "<WW2_LU_HAN>" # script data of the units that went
LU_HAN_KEEP = 2 # a stack taken from a city leaves this many units behind


def isPostwar(iTurn):
	'After V-J Day (the map of 1946 is drawn and the game goes on), from the turn after'
	iMap = WW2Surrender.getTag(TAG_MAP1946)
	return iMap >= 0 and iTurn > iMap

def listBands():
	'The Viet Minh bands alive: barbarian units with the Viet Minh promotion'
	iPromo = gc.getInfoTypeForString(PROMOTION)
	lBands = []
	if iPromo < 0:
		return lBands
	pBarb = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	(pUnit, iter) = pBarb.firstUnit(False)
	while pUnit:
		if not pUnit.isDead() and pUnit.isHasPromotion(iPromo):
			lBands.append(pUnit)
		(pUnit, iter) = pBarb.nextUnit(iter, False)
	return lBands

def frenchCity(t):
	pPlot = gc.getMap().plot(t[0], t[1])
	if pPlot.isCity() and pPlot.getOwner() == FRANCE:
		return pPlot.getPlotCity()
	return None

def listPlots(pCity):
	'Free jungle, forest or hill tiles two or three tiles from the city, on its landmass, French or nobody\'s, with no unit on them'
	iJungle = gc.getInfoTypeForString("FEATURE_JUNGLE")
	iForest = gc.getInfoTypeForString("FEATURE_FOREST")
	lPlots = []
	x0 = pCity.getX()
	y0 = pCity.getY()
	iArea = pCity.plot().getArea()
	for dx in range(-3, 4):
		for dy in range(-3, 4):
			if max(abs(dx), abs(dy)) < 2:
				continue # never next to the city: its garrison gets a turn to see the band coming
			pPlot = gc.getMap().plot(x0 + dx, y0 + dy)
			if pPlot is None or pPlot.isNone() or pPlot.isWater() or pPlot.isPeak() or pPlot.isCity() or pPlot.isImpassable():
				continue
			if pPlot.getArea() != iArea or pPlot.getNumUnits() > 0:
				continue
			if pPlot.getOwner() not in (FRANCE, -1):
				continue
			iFeature = pPlot.getFeatureType()
			if pPlot.isHills() or (iFeature >= 0 and iFeature in (iJungle, iForest)):
				lPlots.append(pPlot)
	return lPlots

def pickName(tHome, iTurn, lBands):
	'A name no living band has, for a band near the city at tHome; the same name again only when all are taken'
	lUsed = [pUnit.getNameNoDesc() for pUnit in lBands]
	lFree = [szName for (szName, tNameHome, iFrom, iUntil) in NAMES if iTurn >= iFrom and iTurn <= iUntil and (tNameHome is None or tNameHome == tHome) and szName not in lUsed]
	if len(lFree) == 0:
		lFree = [szName for (szName, tNameHome, iFrom, iUntil) in NAMES if iTurn >= iFrom and iTurn <= iUntil and szName not in lUsed]
	if len(lFree) == 0:
		return NAMES[0][0]
	return lFree[gc.getGame().getSorenRandNum(len(lFree), "Viet Minh band name")]

def meltAway(lBands):
	'A band far from every city of Indochina leaves the game quietly. Returns the bands that stay.'
	lStay = []
	for pUnit in lBands:
		iNearest = 999
		for (t, iWeight) in CITIES:
			iNearest = min(iNearest, plotDistance(pUnit.getX(), pUnit.getY(), t[0], t[1]))
		if iNearest > WANDER and not pUnit.isCargo():
			CvUtil.pyPrint("WW2 turn %d: Viet Minh band %s melts away at %d,%d (%d tiles from Indochina)" % (gc.getGame().getGameTurn(), pUnit.getNameNoDesc(), pUnit.getX(), pUnit.getY(), iNearest))
			pUnit.kill(False, PlayerTypes.NO_PLAYER)
		else:
			lStay.append(pUnit)
	return lStay

def beginTurn(iTurn):
	'Called at the start of every turn (CvWWIIEventManager.onBeginGameTurn)'
	if not isPostwar(iTurn):
		return
	for (iDate, szKey, tCity) in DATED:
		if iTurn == iDate and frenchCity(tCity) is not None:
			tellAll(localText.getText(szKey, ()), tCity, "")
	luHan(iTurn)
	if gc.getDefineINT("WW2_VIET_MINH_CHANCE") > 0:
		bands(iTurn)

def tellAll(szText, t, szButton):
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, False, 15, szText, "AS2D_CITY_REVOLT", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, szButton, ColorTypes(gc.getInfoTypeForString("COLOR_WARNING_TEXT")), t[0], t[1], True, True)

def bands(iTurn):
	'A new Viet Minh band now and then, and the leash'
	lBands = None
	if iTurn % 4 == 0: # the leash: every fourth turn is enough
		lBands = meltAway(listBands())
	iChance = gc.getDefineINT("WW2_VIET_MINH_CHANCE")
	if gc.getGame().getSorenRandNum(100, "Viet Minh band") >= iChance:
		return
	if lBands is None:
		lBands = listBands()
	if len(lBands) >= max(1, gc.getDefineINT("WW2_VIET_MINH_MAX_BANDS")):
		return
	# the city: French-held, with room for a band, by weight
	lChoices = []
	iTotal = 0
	for (t, iWeight) in CITIES:
		pCity = frenchCity(t)
		if pCity is None:
			continue
		lPlots = listPlots(pCity)
		if len(lPlots) > 0:
			lChoices.append((t, pCity, lPlots, iWeight))
			iTotal += iWeight
	if iTotal <= 0:
		return
	iRoll = gc.getGame().getSorenRandNum(iTotal, "Viet Minh city")
	for (t, pCity, lPlots, iWeight) in lChoices:
		if iRoll < iWeight:
			break
		iRoll -= iWeight
	iUnit = gc.getInfoTypeForString(UNIT)
	if iUnit < 0:
		return
	pPlot = lPlots[gc.getGame().getSorenRandNum(len(lPlots), "Viet Minh plot")]
	szName = pickName(t, iTurn, lBands)
	pBarb = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	pUnit = pBarb.initUnit(iUnit, pPlot.getX(), pPlot.getY(), UnitAITypes.UNITAI_PILLAGE, DirectionTypes.DIRECTION_SOUTH)
	if pUnit is None or pUnit.isNone():
		return
	for szPromo in PROMOTIONS + (PROMOTION, ):
		iPromo = gc.getInfoTypeForString(szPromo)
		if iPromo >= 0:
			pUnit.setHasPromotion(iPromo, True)
	pUnit.setName(szName)
	CvUtil.pyPrint("WW2 turn %d: Viet Minh band %s at %d,%d near %s (%d bands now)" % (iTurn, szName, pPlot.getX(), pPlot.getY(), pCity.getName(), len(lBands) + 1))
	szText = localText.getText("TXT_KEY_WW2_VIET_MINH_BAND", (szName, pCity.getName()))
	tellAll(szText, (pPlot.getX(), pPlot.getY()), gc.getPromotionInfo(gc.getInfoTypeForString(PROMOTION)).getButton())

def luHan(iTurn):
	'''Lu Han's occupation of northern Indochina: once, the turn after the civil war start and the expulsion of neutrals, Nationalist
	China's largest stack of land units that can move and fight goes next to Hue. Its way home is its own: Nationalist China and France
	keep the open borders they signed at the break with Vichy (WW2Vichy.breakFree), and until every unit of that stack is back on
	Nationalist land they are signed again if either side cancelled them (Tigran, 2 Jan 2027: "Let them keep open borders they had since the war with
	Japanese"). Cost: one script data lookup a turn; while the stack is away, one pass over Nationalist China's units a turn.'''
	if gc.getDefineINT("WW2_LU_HAN_OCCUPATION") <= 0:
		return
	if WW2Surrender.getTag(TAG_LU_HAN) >= 0:
		if WW2Surrender.getTag(TAG_LU_HAN_HOME) < 0:
			luHanWatch(iTurn)
		return
	iChinas = WW2Surrender.getTag(TAG_CHINAS)
	iExpel = WW2Surrender.getTag(TAG_EXPEL)
	if iChinas < 0 or iExpel < 0 or iTurn <= max(iChinas, iExpel):
		return
	WW2Surrender.setTag(TAG_LU_HAN, iTurn) # first, so that a mistake below cannot repeat every turn
	pKMT = gc.getPlayer(KMT)
	pHue = frenchCity(HUE)
	if not pKMT.isAlive() or pHue is None:
		WW2Surrender.setTag(TAG_LU_HAN_HOME, iTurn)
		CvUtil.pyPrint("WW2 turn %d: Lu Han: nothing to do (Nationalist China alive %d, Hue French %d)" % (iTurn, pKMT.isAlive(), pHue is not None))
		return
	# the stacks: land units that can fight and move, not aboard a ship
	dStacks = {}
	(pUnit, iter) = pKMT.firstUnit(False)
	while pUnit:
		if not pUnit.isDead() and not pUnit.isCargo() and pUnit.getDomainType() == DomainTypes.DOMAIN_LAND and pUnit.canFight() and pUnit.baseMoves() > 0:
			t = (pUnit.getX(), pUnit.getY())
			dStacks.setdefault(t, []).append(pUnit)
		(pUnit, iter) = pKMT.nextUnit(iter, False)
	lBest = []
	tFrom = None
	lPlots = list(dStacks.keys())
	lPlots.sort()
	for t in lPlots:
		lUnits = dStacks[t]
		if gc.getMap().plot(t[0], t[1]).isCity():
			lUnits = lUnits[LU_HAN_KEEP:] # the city keeps its first defenders
		if len(lUnits) > len(lBest):
			lBest = lUnits
			tFrom = t
	pTo = hueTile()
	if len(lBest) == 0 or pTo is None:
		WW2Surrender.setTag(TAG_LU_HAN_HOME, iTurn)
		CvUtil.pyPrint("WW2 turn %d: Lu Han: no stack (%d units) or no free tile by Hue" % (iTurn, len(lBest)))
		return
	for pUnit in lBest:
		pUnit.setXY(pTo.getX(), pTo.getY(), False, True, False)
		pUnit.setScriptData(pUnit.getScriptData() + LU_HAN_MARK) # added to what is there
	szFrom = "%d,%d" % tFrom
	pFromPlot = gc.getMap().plot(tFrom[0], tFrom[1])
	if pFromPlot.isCity():
		szFrom = pFromPlot.getPlotCity().getName()
	keepBorders()
	CvUtil.pyPrint("WW2 turn %d: Lu Han: %d Nationalist units from %s to %d,%d by Hue; open borders with France %d" % (iTurn, len(lBest), szFrom, pTo.getX(), pTo.getY(), gc.getTeam(pKMT.getTeam()).isOpenBorders(gc.getPlayer(FRANCE).getTeam())))
	tellAll(localText.getText("TXT_KEY_WW2_LU_HAN", (len(lBest), )), (pTo.getX(), pTo.getY()), "")

def keepBorders():
	'Nationalist China and France keep open borders (signed again if cancelled), while both are alive and at peace'
	pKMT = gc.getPlayer(KMT)
	pFrance = gc.getPlayer(FRANCE)
	if not pKMT.isAlive() or not pFrance.isAlive():
		return
	pTeam = gc.getTeam(pKMT.getTeam())
	iFranceTeam = pFrance.getTeam()
	if pTeam.isAtWar(iFranceTeam) or pTeam.isOpenBorders(iFranceTeam):
		return
	pTeam.signOpenBorders(iFranceTeam)
	CvUtil.pyPrint("WW2 turn %d: Lu Han: open borders between Nationalist China and France signed again: %d" % (gc.getGame().getGameTurn(), pTeam.isOpenBorders(iFranceTeam)))

def hueTile():
	'The nearest free land tile to Hue, one to three tiles away, on its landmass, French or nobody\'s, with no unit of another team'
	pHue = gc.getMap().plot(HUE[0], HUE[1])
	iTeam = gc.getPlayer(KMT).getTeam()
	for iRange in (1, 2, 3):
		for dx in range(-iRange, iRange + 1):
			for dy in range(-iRange, iRange + 1):
				if max(abs(dx), abs(dy)) != iRange:
					continue
				pPlot = gc.getMap().plot(HUE[0] + dx, HUE[1] + dy)
				if pPlot is None or pPlot.isNone() or pPlot.isWater() or pPlot.isPeak() or pPlot.isCity() or pPlot.isImpassable():
					continue
				if pPlot.getArea() != pHue.getArea() or pPlot.getOwner() not in (FRANCE, -1):
					continue
				bFree = True
				for i in range(pPlot.getNumUnits()):
					if pPlot.getUnit(i).getTeam() != iTeam:
						bFree = False
				if bFree:
					return pPlot
	return None

def luHanWatch(iTurn):
	'''Each turn while the stack is away: a marked unit back on Nationalist China's own land loses its mark; while any marked unit is
	still away, the open borders with France stay. When none is left (home or dead) the watch ends for good (TAG_LU_HAN_HOME).'''
	pKMT = gc.getPlayer(KMT)
	iLeft = 0
	(pUnit, iter) = pKMT.firstUnit(False)
	while pUnit:
		if not pUnit.isDead() and pUnit.getScriptData().find(LU_HAN_MARK) != -1:
			if pUnit.plot().getOwner() != KMT:
				iLeft += 1
			else:
				pUnit.setScriptData(pUnit.getScriptData().replace(LU_HAN_MARK, ""))
		(pUnit, iter) = pKMT.nextUnit(iter, False)
	if iLeft > 0 and pKMT.isAlive():
		keepBorders()
		return
	WW2Surrender.setTag(TAG_LU_HAN_HOME, iTurn)
	CvUtil.pyPrint("WW2 turn %d: Lu Han: the Nationalist army is home" % iTurn)
	tellAll(localText.getText("TXT_KEY_WW2_LU_HAN_HOME", ()), HUE, "")
