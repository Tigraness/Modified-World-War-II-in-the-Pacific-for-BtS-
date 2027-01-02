## WWII in the Pacific+ (Tigranes, build 37): the First Indochina War, for flavor only.
##
## Tigran (2 Jan 2027): "script some first Indochina war situation. No major events or new civilizations, mostly for flavor. So
## basically partisan activity by barbarian Chinese infantry, 45 units named after some Ho Chi Minh units over there."
##
## Once the game goes on after V-J Day (the map of 1946 has been drawn, WW2Map1946.TAG_MAP1946), now and then a Viet Minh band,
## a barbarian Chinese Infantry '45 named after a real Viet Minh unit, appears in the jungle or the hills two or three tiles from a
## city of Indochina that France holds, most often near Hanoi (Tonkin was the Viet Minh's heartland). Every player gets a short
## message. A band pillages and ambushes, but the Viet Minh promotion it carries keeps it out of cities (CvUnit::isNoCapture): it
## can beat a garrison, but never walk in. A band that wanders more than WANDER tiles from every city of Indochina melts away, so
## the rest of the map never sees one.
##
## One random number a turn while the game is at war with Japan or before V-J Day: nothing else runs then. After V-J Day: one roll
## a turn; only when it succeeds are the barbarian units counted and 5 cities' 7x7 squares searched. No loops that can run away.
## WW2_VIET_MINH_CHANCE (GlobalDefinesAlt.xml): chance in percent per turn, 0 = off (also when the define is missing).
## WW2_VIET_MINH_MAX_BANDS: at most this many bands alive at once. At most one new band a turn.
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
PROMOTION = "PROMOTION_VIET_MINH" # keeps the band out of cities (DLL), tells the player what it is
PROMOTIONS = ("PROMOTION_COMBAT1", "PROMOTION_GUERILLA3", "PROMOTION_COMMANDO") # as the Chinese partisans
WANDER = 6 # a band farther than this from every city below melts away

HANOI = (35, 62)
HUE = (37, 57)
SAIGON = (36, 53)
PHNOM_PENH = (33, 53)
VIENTIANE = (33, 59)
# the cities of Indochina and how often a band appears near each (only while France holds it)
CITIES = ((HANOI, 4), (HUE, 2), (SAIGON, 2), (PHNOM_PENH, 1), (VIENTIANE, 1))

# Band names: the name, its home (None = any of the cities above), the first turn it may appear. ASCII, no Vietnamese accents.
NAMES = (
	("Bac Son Guerrillas", HANOI, 0), # the first guerrilla unit under the Party, Bac Son (Lang Son province), 1940
	("National Salvation Army", HANOI, 0), # Cuu Quoc Quan, founded by Chu Van Tan on 23 February 1941
	("Propaganda Liberation Army", HANOI, 0), # Giap's 34 soldiers, Tran Hung Dao forest (Cao Bang), 22 December 1944
	("Ba To Guerrillas", HUE, 0), # the Ba To uprising in Quang Ngai, central Vietnam, 11 March 1945
	("Vietnam Liberation Army", None, 0), # the merger of the two above, 15 May 1945
	("Ve Quoc Doan", None, 0), # the National Defence Force, the army's name from September 1945
	("Capital Regiment", HANOI, 0), # the 102nd, raised for the Battle of Hanoi, 1946-47
	("88th Tu Vu Regiment", None, 0), # one of the two regiments the 308th Division was formed from
	("36th Regiment", None, 0), # joined the 308th Division
	("308th Vanguard Division", HANOI, 206), # the first Viet Minh division, 28 August 1949 (turn 206 = late August 1949)
)

def isOn(iTurn):
	'After V-J Day (the map of 1946 is drawn and the game goes on), from the turn after, with the switch on'
	if gc.getDefineINT("WW2_VIET_MINH_CHANCE") <= 0:
		return False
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
	lFree = [szName for (szName, tNameHome, iFrom) in NAMES if iTurn >= iFrom and (tNameHome is None or tNameHome == tHome) and szName not in lUsed]
	if len(lFree) == 0:
		lFree = [szName for (szName, tNameHome, iFrom) in NAMES if iTurn >= iFrom and szName not in lUsed]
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
	if not isOn(iTurn):
		return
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
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, False, 15, szText, "AS2D_CITY_REVOLT", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getPromotionInfo(gc.getInfoTypeForString(PROMOTION)).getButton(), ColorTypes(gc.getInfoTypeForString("COLOR_WARNING_TEXT")), pPlot.getX(), pPlot.getY(), True, True)
