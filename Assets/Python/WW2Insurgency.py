## WWII in the Pacific+ (Tigranes, build 37): the unrest of 1945-1949, played by the Independents.
##
## Tigran (2 Jan 2027): "the rest of the Independent "partisan activity" in 1945-1949 will be represented by our generic Infantry 45
## units with terrain related promotions and March, with the name indicating which faction they are but not the exact historical names
## of combat units. Adjust frequency and dates by historical severity, and global news saying what happens. Ban AI from nuking
## Independents and allow them capturing cities, which will get 2 Garrison II units with city Garrison II. The only unit exception is
## first India Pakistan war, represent Muslims Military more realistically, starting as a stack not partisans. Represent every major
## unrest, that includes Burmese civil war and Philippines insurgency."
## And earlier (the idea he had parked): Independent bands in Indonesia from late 1945 and Malaya from the June 1948 Emergency, "together
## with some Independents bothering India on invisible Pakistan's border".
##
## After V-J Day only (the map of 1946 is drawn and the game goes on: WW2Map1946.TAG_MAP1946), whatever the turn of V-J Day. Each
## movement below has its dates, the cities it rises near (while the nation named holds them) and a chance per turn with a cap on the
## bands alive at once, both set by how hard the fighting was. A band is a barbarian (Independent) Infantry '45 named after its
## movement, with the Insurgents promotion, March, and Guerilla I-II on hills or Woodsman I-II in jungle or forest. It appears on a free
## tile two or three tiles from the city (on a small island: any free tile of it) and pillages or attacks. It may take a city: the city
## then gets two Garrison '44 with City Garrison I and II (cityAcquired), and the Independents never raze (CvGameUtils.canRazeCity).
## A band more than WANDER tiles from every city of its movement melts away, and some movements end on their date (Operation Polo, the
## Kashmir ceasefire): their bands outside cities leave then.
## The Viet Minh have their own module (WW2VietMinh.py) and keep their historical unit names.
##
## The first India-Pakistan war is a stack, not partisans (kashmir): tribal lashkars and Azad Kashmir irregulars in late October 1947,
## Pakistan's army in May 1948, at the west edge of the map north of Delhi; the ceasefire of 1 January 1949 sends home what is left outside
## cities. Only against India, while she holds Delhi.
##
## Cost: after V-J Day one random number a turn for each movement in its dates (about a dozen at most), and nothing else on most turns. The
## Independents' units are listed (one pass) only on a turn a roll succeeds, and every fourth turn for the leash. A new band looks at the 49
## tiles around one city. No searches that can run away: every loop has a fixed end.
## WW2_INSURGENCY (GlobalDefinesAlt.xml): 1 = on, 0 = off. WW2_INSURGENCY_PERCENT: all chances below in percent of themselves (100 = as
## written, 0 = no bands; dated news and the Kashmir stack are not scaled).
##
## Turns: two a month, "Early" the 1st-15th, "Late" the 16th-end; Early January 1944 is turn 72, so turn = 72 + 24 x (year - 1944) +
## 2 x (month - 1) + (1 if the day is after the 15th).

from CvPythonExtensions import *
import CvUtil
import WW2Surrender

gc = CyGlobalContext()
localText = CyTranslator()

AMERICA = 1
BRITAIN = 2
KMT = 3
DUTCH = 4
INDIA = 6
FRANCE = 9

TAG_MAP1946 = "<WW2_MAP_1946=" # as in WW2Map1946
UNIT = "UNIT_INFANTRY_3" # the generic Infantry '45
PROMOTION = "PROMOTION_INSURGENT"
MARK = "<WW2_BAND=" # unit script data: <WW2_BAND=KEY>, the movement of the band
WANDER = 6 # a band farther than this from every city of its movement melts away

# cities
BATAVIA = (35, 36)
SOERABAJA = (42, 35)
PALEMBANG = (33, 40)
MEDAN = (27, 46)
PADANG = (29, 42)
MAKASSAR = (48, 38)
KUALA_LUMPUR = (31, 45)
SINGAPORE = (34, 43)
RANGOON = (26, 58)
MANDALAY = (27, 63)
AKYAB = (22, 62)
MYITKYINA = (27, 66)
MANILA = (49, 55)
APARRI = (49, 60)
SEOUL = (55, 80)
CALCUTTA = (17, 63)
DELHI = (6, 70)
KANPUR = (11, 67)
BOMBAY = (3, 59)
MADRAS = (9, 55)
VISAKHAPATNAM = (12, 60)
URUMTSI = (18, 91)
KASHGAR = (5, 84)
FORMOSA = (50, 66)
VIENTIANE = (33, 59)
PHNOM_PENH = (33, 53)

# the "invisible" border of Pakistan: the west edge of the map beside Delhi, Punjab and Kashmir beyond it
BORDER_TILES = tuple([(0, y) for y in range(67, 78)] + [(1, y) for y in range(67, 78)])
# Kashmir: the valley and hills at the west edge north of Delhi, best first
KASHMIR_TILES = ((2, 76), (3, 76), (2, 75), (3, 74), (1, 75), (2, 74), (4, 76), (1, 76), (3, 75), (1, 74))

# The movements. Each: key (kept in the unit's script data, never change it), names (name, first turn, last turn, home or None for any),
# homes (city, weight, the tiles to rise on or None for "around the city"), the nations that must hold a home for a band to rise there,
# the chance by period ((from turn, chance per turn in percent, most bands alive), ...), the last turn a band may rise, the turn the
# movement ends and its bands outside cities leave (-1: never), and the leash in tiles.
MOVEMENTS = (
	# The Indonesian National Revolution, 17 August 1945 - 27 December 1949: the hardest fighting of all. Highest in the bersiap months
	# and at Surabaya (late 1945), in the first Dutch police action (Operation Product, July-August 1947) and the guerrilla war after the
	# second (Operation Kraai, December 1948 - August 1949); lower in the truces of Linggadjati and Renville, low after the Round Table.
	("INDONESIA",
		(("Indonesian Republicans", 0, 999, None), ("Pemuda Fighters", 0, 160, None), ("Laskar Militia", 0, 999, None),
		("Hizbullah Militia", 0, 999, None), ("Darul Islam", 176, 999, BATAVIA), ("Madiun Communists", 185, 190, SOERABAJA)),
		((BATAVIA, 3, None), (SOERABAJA, 3, None), (PALEMBANG, 2, None), (MEDAN, 2, None), (PADANG, 1, None), (MAKASSAR, 1, None)),
		(DUTCH, ),
		((110, 20, 5), (129, 12, 4), (157, 20, 5), (168, 12, 4), (191, 25, 6), (212, 8, 3)),
		999, -1, WANDER),
	# The Malayan Emergency, from the killings at Sungai Siput on 16 June 1948; harder in 1949.
	("MALAYA",
		(("Malayan Communists", 0, 999, None), ("Min Yuen Fighters", 0, 999, None)),
		((KUALA_LUMPUR, 3, None), (SINGAPORE, 1, None)),
		(BRITAIN, ),
		((179, 12, 3), (192, 15, 4)),
		999, -1, WANDER),
	# Burma: the Red Flag communists underground from July 1946; the White Flag Communist Party from 28 March 1948; the White Band PVO from
	# July 1948; the Karen from 31 January 1949 (Insein, Mandalay); the Kachin mutiny of February 1949; the Mujahid of northern Arakan.
	# 1949 was the worst year: the government held little more than Rangoon.
	("BURMA_RED_FLAG",
		(("Red Flag Communists", 0, 999, None), ),
		((MANDALAY, 2, None), (RANGOON, 1, None)),
		(BRITAIN, ),
		((133, 4, 1), (173, 6, 2)),
		999, -1, WANDER),
	("BURMA_COMMUNISTS",
		(("White Flag Communists", 0, 999, None), ),
		((RANGOON, 2, None), (MANDALAY, 2, None)),
		(BRITAIN, ),
		((173, 10, 2), (192, 14, 3)),
		999, -1, WANDER),
	("BURMA_PVO",
		(("People's Volunteers", 0, 999, None), ),
		((MANDALAY, 2, None), (RANGOON, 1, None)),
		(BRITAIN, ),
		((181, 8, 2), (192, 10, 2)),
		999, -1, WANDER),
	("BURMA_KAREN",
		(("Karen Insurgents", 0, 999, None), ),
		((RANGOON, 3, None), (MANDALAY, 1, None)),
		(BRITAIN, ),
		((193, 20, 4), ),
		999, -1, WANDER),
	("BURMA_KACHIN",
		(("Kachin Insurgents", 0, 999, None), ),
		((MYITKYINA, 1, None), ),
		(BRITAIN, ),
		((194, 8, 1), ),
		999, -1, WANDER),
	("BURMA_ARAKAN",
		(("Arakan Mujahid", 0, 999, None), ),
		((AKYAB, 1, None), ),
		(BRITAIN, ),
		((174, 6, 1), ),
		999, -1, WANDER),
	# The Huk rebellion in Central Luzon, from the killing of Juan Feleo in August 1946; growing toward its peak of 1950.
	("HUKS",
		(("Hukbalahap", 0, 999, None), ("Huk Guerrillas", 0, 999, None)),
		((MANILA, 3, None), (APARRI, 1, None)),
		(AMERICA, ),
		((134, 8, 2), (192, 12, 3)),
		999, -1, WANDER),
	# South Korea: the Jeju uprising of 3 April 1948 and the Yeosu-Suncheon rebellion of 19 October 1948; partisans in the Jirisan mountains after.
	("KOREA",
		(("Korean Communist Guerrillas", 0, 999, None), ("Jirisan Partisans", 187, 999, None)),
		((SEOUL, 1, None), ),
		(AMERICA, ),
		((174, 8, 2), (187, 12, 3)),
		999, -1, WANDER),
	# Telangana: the communist peasant revolt in Hyderabad from July 1946, at its height in 1948.
	("TELANGANA",
		(("Telangana Communists", 0, 999, None), ),
		((VISAKHAPATNAM, 2, None), (MADRAS, 1, None)),
		(BRITAIN, INDIA),
		((132, 4, 1), (168, 8, 2)),
		999, -1, WANDER),
	# Hyderabad's Razakars, 1948, until Operation Polo (13-18 September 1948) ended them.
	("RAZAKARS",
		(("Razakars", 0, 999, None), ),
		((VISAKHAPATNAM, 1, None), (MADRAS, 1, None), (BOMBAY, 1, None)),
		(INDIA, BRITAIN),
		((168, 10, 2), ),
		183, 184, WANDER),
	# Raiders over Pakistan's border, from Partition to the Kashmir ceasefire of 1 January 1949.
	("BORDER_RAIDERS",
		(("Border Raiders", 0, 162, None), ("Tribal Lashkar", 163, 999, None)),
		((DELHI, 1, BORDER_TILES), ),
		(INDIA, ),
		((159, 6, 1), (163, 12, 3)),
		191, 192, 8),
	# The Kashmir stack itself (kashmir): no bands rise, but its units carry the key so that the ceasefire and the leash find them.
	("KASHMIR",
		(),
		((DELHI, 1, KASHMIR_TILES), ),
		(INDIA, ),
		(),
		-1, 192, 10),
	# Xinjiang: the Ili rebellion and the East Turkestan Republic (from November 1944); quieter after the Eleven-Point Agreement of January 1946.
	("XINJIANG",
		(("East Turkestan Rebels", 0, 999, None), ),
		((URUMTSI, 3, None), (KASHGAR, 1, None)),
		(KMT, ),
		((0, 10, 2), (120, 3, 1)),
		999, -1, WANDER),
	# Formosa: the February 28 Incident of 1947, put down within weeks.
	("FORMOSA",
		(("Formosan Insurgents", 0, 999, None), ),
		((FORMOSA, 1, None), ),
		(KMT, ),
		((147, 60, 2), ),
		148, 150, WANDER),
	# Laos and Cambodia: the Lao Issara after the French took Vientiane back in April 1946 (dissolved October 1949), and the Khmer Issarak.
	("LAO_ISSARA",
		(("Lao Issara", 0, 999, None), ),
		((VIENTIANE, 1, None), ),
		(FRANCE, ),
		((127, 4, 1), ),
		210, -1, WANDER),
	("KHMER_ISSARAK",
		(("Khmer Issarak", 0, 999, None), ),
		((PHNOM_PENH, 1, None), ),
		(FRANCE, ),
		((127, 4, 1), ),
		999, -1, WANDER),
)

# News of the unrest, by turn: (turn, text key, the city that must be held, by whom). Shown only if V-J Day came before that turn.
NEWS = (
	(116, "TXT_KEY_WW2_UNREST_SURABAYA", SOERABAJA, (DUTCH, )), # 10 November 1945
	(120, "TXT_KEY_WW2_UNREST_XINJIANG", URUMTSI, (KMT, )), # 2 January 1946, the Eleven-Point Agreement
	(127, "TXT_KEY_WW2_UNREST_LAOS", VIENTIANE, (FRANCE, )), # 24 April 1946
	(132, "TXT_KEY_WW2_UNREST_TELANGANA", VISAKHAPATNAM, (BRITAIN, INDIA)), # 4 July 1946
	(135, "TXT_KEY_WW2_UNREST_CALCUTTA", CALCUTTA, (BRITAIN, INDIA)), # 16 August 1946, Direct Action Day
	(135, "TXT_KEY_WW2_UNREST_HUKS", MANILA, (AMERICA, )), # late August 1946
	(138, "TXT_KEY_WW2_UNREST_DAEGU", SEOUL, (AMERICA, )), # 1 October 1946
	(142, "TXT_KEY_WW2_UNREST_CELEBES", MAKASSAR, (DUTCH, )), # 11 December 1946
	(147, "TXT_KEY_WW2_UNREST_FORMOSA", FORMOSA, (KMT, )), # 28 February 1947
	(157, "TXT_KEY_WW2_UNREST_PRODUCT", BATAVIA, (DUTCH, )), # 21 July 1947
	(160, "TXT_KEY_WW2_UNREST_DELHI", DELHI, (INDIA, BRITAIN)), # September 1947
	(173, "TXT_KEY_WW2_UNREST_BURMA", RANGOON, (BRITAIN, )), # 28 March 1948
	(174, "TXT_KEY_WW2_UNREST_JEJU", SEOUL, (AMERICA, )), # 3 April 1948
	(179, "TXT_KEY_WW2_UNREST_MALAYA", KUALA_LUMPUR, (BRITAIN, )), # 16-18 June 1948
	(184, "TXT_KEY_WW2_UNREST_POLO", VISAKHAPATNAM, (INDIA, BRITAIN)), # 13-18 September 1948
	(185, "TXT_KEY_WW2_UNREST_MADIUN", SOERABAJA, (DUTCH, )), # 18 September 1948
	(187, "TXT_KEY_WW2_UNREST_YEOSU", SEOUL, (AMERICA, )), # 19 October 1948
	(191, "TXT_KEY_WW2_UNREST_KRAAI", BATAVIA, (DUTCH, )), # 19 December 1948
	(193, "TXT_KEY_WW2_UNREST_KAREN", RANGOON, (BRITAIN, )), # 31 January 1949
	(196, "TXT_KEY_WW2_UNREST_MANDALAY", MANDALAY, (BRITAIN, )), # 13 March 1949
	(199, "TXT_KEY_WW2_UNREST_QUEZON", MANILA, (AMERICA, )), # 28 April 1949
	(212, "TXT_KEY_WW2_UNREST_HAGUE", BATAVIA, (DUTCH, )), # 2 November 1949
)

# Riots: a turn, cities that get 1 unhappy face for some turns (WW2Unrest), while held by the nations named
RIOTS = (
	(135, (CALCUTTA, ), (BRITAIN, INDIA), 6), # the Great Calcutta Killings
	(160, (DELHI, KANPUR), (INDIA, BRITAIN), 6), # Partition: the Delhi riots
)

# The first India-Pakistan war: (tag, first turn, last turn, news key, units: (unit, name, count, promotions))
TAG_KASHMIR = "<WW2_KASHMIR=" # the turn the first stack came
TAG_KASHMIR_ARMY = "<WW2_KASHMIR_ARMY=" # the turn Pakistan's army came
TAG_CEASEFIRE = "<WW2_KASHMIR_CEASEFIRE="
KASHMIR_WAVES = (
	(TAG_KASHMIR, 163, 191, "TXT_KEY_WW2_UNREST_KASHMIR", ( # 22 October 1947: Operation Gulmarg
		("UNIT_INFANTRY_3", "Tribal Lashkar", 3, ("PROMOTION_COMBAT1", "PROMOTION_GUERILLA1", "PROMOTION_GUERILLA2")),
		("UNIT_INFANTRY_3", "Azad Kashmir Irregulars", 1, ("PROMOTION_COMBAT1", "PROMOTION_GUERILLA1")))),
	(TAG_KASHMIR_ARMY, 176, 191, "TXT_KEY_WW2_UNREST_PAKISTAN_ARMY", ( # May 1948
		("UNIT_COLONIAL_INFANTRY_3", "Pakistani Army", 3, ("PROMOTION_COMBAT1", "PROMOTION_DRILL1")),
		("UNIT_ARTILLERY", "Pakistani Mountain Artillery", 1, ("PROMOTION_BARRAGE1", )))),
)
CEASEFIRE_TURN = 192 # 1 January 1949

GARRISON_UNIT = "UNIT_MACHINE_GUN_44" # Garrison '44
GARRISON_PROMOTIONS = ("PROMOTION_CITY_GARRISON1", "PROMOTION_CITY_GARRISON2")
GARRISON_COUNT = 2

lCache = [-1, None] # the turn and the bands listed then: {key: [units]}


def isPostwar(iTurn):
	'After V-J Day (the map of 1946 is drawn and the game goes on), from the turn after'
	iMap = WW2Surrender.getTag(TAG_MAP1946)
	return iMap >= 0 and iTurn > iMap

def isOn():
	return gc.getDefineINT("WW2_INSURGENCY") > 0

def bandKey(pUnit):
	'The movement of a band, or "" for any other unit'
	szData = pUnit.getScriptData()
	i = szData.find(MARK)
	if i == -1:
		return ""
	j = szData.find(">", i)
	if j == -1:
		return ""
	return szData[i + len(MARK):j]

def listBands(iTurn, bFresh):
	'The bands alive by movement: one pass over the Independents\' units (kept for the rest of the turn)'
	if not bFresh and lCache[0] == iTurn and lCache[1] is not None:
		return lCache[1]
	dBands = {}
	pBarb = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	(pUnit, iter) = pBarb.firstUnit(False)
	while pUnit:
		if not pUnit.isDead():
			szKey = bandKey(pUnit)
			if szKey:
				dBands.setdefault(szKey, []).append(pUnit)
		(pUnit, iter) = pBarb.nextUnit(iter, False)
	lCache[0] = iTurn
	lCache[1] = dBands
	return dBands

def cityAt(t, tOwners):
	pPlot = gc.getMap().plot(t[0], t[1])
	if pPlot.isCity() and pPlot.getOwner() in tOwners:
		return pPlot.getPlotCity()
	return None

def freeLand(pPlot, iArea, iOwner):
	'Land a band may rise on: not water, peak, city or impassable, on the landmass, the holder\'s or nobody\'s, with no unit on it'
	if pPlot is None or pPlot.isNone() or pPlot.isWater() or pPlot.isPeak() or pPlot.isCity() or pPlot.isImpassable():
		return False
	if iArea >= 0 and pPlot.getArea() != iArea:
		return False
	if pPlot.getOwner() not in (iOwner, -1):
		return False
	return pPlot.getNumUnits() == 0

def isCover(pPlot):
	iFeature = pPlot.getFeatureType()
	return pPlot.isHills() or (iFeature >= 0 and iFeature in (gc.getInfoTypeForString("FEATURE_JUNGLE"), gc.getInfoTypeForString("FEATURE_FOREST")))

def listPlots(pCity, tTiles):
	'''Where a band may rise near the city: the tiles given (any land), or hills, jungle and forest two or three tiles away;
	on a small island with none of those, any free land one to three tiles away'''
	lPlots = []
	if tTiles is not None:
		for t in tTiles:
			pPlot = gc.getMap().plot(t[0], t[1])
			if freeLand(pPlot, -1, pCity.getOwner()):
				lPlots.append(pPlot)
		return lPlots
	lAny = []
	x0 = pCity.getX()
	y0 = pCity.getY()
	iArea = pCity.plot().getArea()
	for dx in range(-3, 4):
		for dy in range(-3, 4):
			if dx == 0 and dy == 0:
				continue
			pPlot = gc.getMap().plot(x0 + dx, y0 + dy)
			if not freeLand(pPlot, iArea, pCity.getOwner()):
				continue
			if max(abs(dx), abs(dy)) >= 2 and isCover(pPlot):
				lPlots.append(pPlot)
			else:
				lAny.append(pPlot)
	if len(lPlots) == 0:
		return lAny
	return lPlots

def chanceNow(tSchedule, iTurn):
	'(chance, most bands) of the period the turn falls in, or (0, 0)'
	iChance = 0
	iMax = 0
	for (iFrom, iPercent, iMost) in tSchedule:
		if iTurn >= iFrom:
			iChance = iPercent
			iMax = iMost
	return (iChance, iMax)

def pickName(tNames, tHome, iTurn):
	lFree = [szName for (szName, iFrom, iUntil, tNameHome) in tNames if iTurn >= iFrom and iTurn <= iUntil and (tNameHome is None or tNameHome == tHome)]
	if len(lFree) == 0:
		return tNames[0][0]
	return lFree[gc.getGame().getSorenRandNum(len(lFree), "WW2 band name")]

def tellAll(szText, t, szButton, szSound):
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, False, 15, szText, szSound, InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, szButton, ColorTypes(gc.getInfoTypeForString("COLOR_WARNING_TEXT")), t[0], t[1], True, True)

def promote(pUnit, tPromotions):
	for szPromo in tPromotions:
		iPromo = gc.getInfoTypeForString(szPromo)
		if iPromo >= 0:
			pUnit.setHasPromotion(iPromo, True)

def makeBand(szKey, szName, pPlot, iUnit, eAI, tPromotions):
	pUnit = gc.getPlayer(gc.getBARBARIAN_PLAYER()).initUnit(iUnit, pPlot.getX(), pPlot.getY(), eAI, DirectionTypes.DIRECTION_SOUTH)
	if pUnit is None or pUnit.isNone():
		return None
	promote(pUnit, tPromotions)
	pUnit.setName(szName)
	pUnit.setScriptData(pUnit.getScriptData() + "%s%s>" % (MARK, szKey))
	return pUnit


def beginTurn(iTurn):
	'Called at the start of every turn (CvWWIIEventManager.onBeginGameTurn)'
	if not isOn() or not isPostwar(iTurn):
		return
	for (iDate, szKey, tCity, tOwners) in NEWS:
		if iTurn == iDate and cityAt(tCity, tOwners) is not None:
			tellAll(localText.getText(szKey, ()), tCity, "", "AS2D_CITY_REVOLT")
	for (iDate, tCities, tOwners, iTurns) in RIOTS:
		if iTurn == iDate:
			riots(tCities, tOwners, iTurns)
	try:
		kashmir(iTurn)
	except:
		import traceback
		traceback.print_exc()
	bLeash = (iTurn % 4 == 0)
	for tMove in MOVEMENTS:
		if tMove[6] == iTurn:
			bLeash = True # a movement ends this turn
	if bLeash:
		leash(iTurn)
	iScale = gc.getDefineINT("WW2_INSURGENCY_PERCENT")
	if iScale <= 0:
		return
	for tMove in MOVEMENTS:
		rise(tMove, iTurn, iScale)

def rise(tMove, iTurn, iScale):
	'Now and then a new band of the movement'
	(szKey, tNames, tHomes, tOwners, tSchedule, iLast, iEnd, iWander) = tMove
	if len(tNames) == 0 or iTurn > iLast or (iEnd >= 0 and iTurn >= iEnd):
		return
	(iChance, iMax) = chanceNow(tSchedule, iTurn)
	iChance = iChance * iScale / 100
	if iChance <= 0 or iMax <= 0:
		return
	if gc.getGame().getSorenRandNum(100, "WW2 unrest " + szKey) >= iChance:
		return
	dBands = listBands(iTurn, False)
	lBands = dBands.get(szKey, [])
	if len(lBands) >= iMax:
		return
	lChoices = []
	iTotal = 0
	for (tCity, iWeight, tTiles) in tHomes:
		pCity = cityAt(tCity, tOwners)
		if pCity is None:
			continue
		lPlots = listPlots(pCity, tTiles)
		if len(lPlots) > 0:
			lChoices.append((tCity, pCity, lPlots, iWeight))
			iTotal += iWeight
	if iTotal <= 0:
		return
	iRoll = gc.getGame().getSorenRandNum(iTotal, "WW2 unrest city")
	for (tCity, pCity, lPlots, iWeight) in lChoices:
		if iRoll < iWeight:
			break
		iRoll -= iWeight
	iUnit = gc.getInfoTypeForString(UNIT)
	if iUnit < 0:
		return
	pPlot = lPlots[gc.getGame().getSorenRandNum(len(lPlots), "WW2 unrest plot")]
	szName = pickName(tNames, tCity, iTurn)
	lPromos = [PROMOTION, "PROMOTION_MARCH"]
	iFeature = pPlot.getFeatureType()
	if pPlot.isHills():
		lPromos += ["PROMOTION_GUERILLA1", "PROMOTION_GUERILLA2"]
	elif iFeature >= 0 and iFeature in (gc.getInfoTypeForString("FEATURE_JUNGLE"), gc.getInfoTypeForString("FEATURE_FOREST")):
		lPromos += ["PROMOTION_WOODSMAN1", "PROMOTION_WOODSMAN2"]
	else:
		lPromos += ["PROMOTION_COMBAT1"]
	# half of them raid the countryside, half go for the towns
	eAI = UnitAITypes.UNITAI_PILLAGE
	if gc.getGame().getSorenRandNum(2, "WW2 unrest aim") == 0:
		eAI = UnitAITypes.UNITAI_ATTACK
	pUnit = makeBand(szKey, szName, pPlot, iUnit, eAI, lPromos)
	if pUnit is None:
		return
	dBands.setdefault(szKey, []).append(pUnit)
	CvUtil.pyPrint("WW2 turn %d: unrest: %s band %s at %d,%d near %s (%d of at most %d)" % (iTurn, szKey, szName, pPlot.getX(), pPlot.getY(), pCity.getName(), len(lBands) + 1, iMax))
	szButton = ""
	iPromo = gc.getInfoTypeForString(PROMOTION)
	if iPromo >= 0:
		szButton = gc.getPromotionInfo(iPromo).getButton()
	tellAll(localText.getText("TXT_KEY_WW2_UNREST_BAND", (szName, pCity.getName())), (pPlot.getX(), pPlot.getY()), szButton, "AS2D_CITY_REVOLT")

def leash(iTurn):
	'''Every fourth turn, and on the turn a movement ends: a band outside a city that is far from every city of its movement, or whose
	movement is over, leaves the game quietly'''
	dMoves = {}
	for tMove in MOVEMENTS:
		dMoves[tMove[0]] = tMove
	dBands = listBands(iTurn, True)
	iGone = 0
	for szKey in dBands.keys():
		tMove = dMoves.get(szKey)
		if tMove is None:
			continue
		(szKey, tNames, tHomes, tOwners, tSchedule, iLast, iEnd, iWander) = tMove
		bOver = iEnd >= 0 and iTurn >= iEnd
		lStay = []
		for pUnit in dBands[szKey]:
			if pUnit.plot().isCity() or pUnit.isCargo():
				lStay.append(pUnit)
				continue
			iNearest = 999
			for (tCity, iWeight, tTiles) in tHomes:
				iNearest = min(iNearest, plotDistance(pUnit.getX(), pUnit.getY(), tCity[0], tCity[1]))
			if bOver or iNearest > iWander:
				CvUtil.pyPrint("WW2 turn %d: unrest: %s band %s leaves at %d,%d (%d tiles from home, over %d)" % (iTurn, szKey, pUnit.getNameNoDesc(), pUnit.getX(), pUnit.getY(), iNearest, bOver))
				pUnit.kill(False, PlayerTypes.NO_PLAYER)
				iGone += 1
			else:
				lStay.append(pUnit)
		dBands[szKey] = lStay
	if iGone > 0:
		CvUtil.pyPrint("WW2 turn %d: unrest: %d bands left the game" % (iTurn, iGone))

def riots(tCities, tOwners, iTurns):
	'1 unhappy face for some turns in the cities (WW2Unrest), while held by the nations named'
	import WW2Unrest
	lCities = []
	for t in tCities:
		pCity = cityAt(t, tOwners)
		if pCity is not None:
			lCities.append(pCity)
	if len(lCities) > 0:
		WW2Unrest.start(lCities, iTurns)

def kashmir(iTurn):
	'''The first India-Pakistan war, as a stack at the west edge north of Delhi: once for each wave, the first turn after V-J Day in its
	dates, while India holds Delhi. The ceasefire of 1 January 1949 is the KASHMIR movement's end (leash).'''
	if iTurn >= CEASEFIRE_TURN:
		if WW2Surrender.getTag(TAG_CEASEFIRE) < 0 and WW2Surrender.getTag(TAG_KASHMIR) >= 0:
			WW2Surrender.setTag(TAG_CEASEFIRE, iTurn)
			tellAll(localText.getText("TXT_KEY_WW2_UNREST_CEASEFIRE", ()), DELHI, "", "AS2D_WELOVEKING")
		return
	for (szTag, iFrom, iUntil, szNews, tUnits) in KASHMIR_WAVES:
		if iTurn < iFrom or iTurn > iUntil or WW2Surrender.getTag(szTag) >= 0:
			continue
		WW2Surrender.setTag(szTag, iTurn) # first, so that a mistake below cannot repeat every turn
		pDelhi = cityAt(DELHI, (INDIA, ))
		if pDelhi is None:
			CvUtil.pyPrint("WW2 turn %d: unrest: Kashmir: India does not hold Delhi, no stack" % iTurn)
			continue
		pPlot = None
		for t in KASHMIR_TILES:
			pLoop = gc.getMap().plot(t[0], t[1])
			if pLoop.isNone() or pLoop.isWater() or pLoop.isPeak() or pLoop.isCity() or pLoop.isImpassable():
				continue
			bFree = True
			for i in range(pLoop.getNumUnits()):
				if not gc.getPlayer(pLoop.getUnit(i).getOwner()).isBarbarian():
					bFree = False
			if bFree:
				pPlot = pLoop
				break
		if pPlot is None:
			CvUtil.pyPrint("WW2 turn %d: unrest: Kashmir: no free tile at the west edge" % iTurn)
			continue
		iCount = 0
		for (szUnit, szName, iNum, tPromos) in tUnits:
			iUnit = gc.getInfoTypeForString(szUnit)
			if iUnit < 0:
				continue
			eAI = UnitAITypes.UNITAI_ATTACK_CITY
			if szUnit == "UNIT_ARTILLERY":
				eAI = UnitAITypes.UNITAI_COLLATERAL
			for i in range(iNum):
				if makeBand("KASHMIR", szName, pPlot, iUnit, eAI, tPromos) is not None:
					iCount += 1
		CvUtil.pyPrint("WW2 turn %d: unrest: Kashmir: %d units at %d,%d (%s)" % (iTurn, iCount, pPlot.getX(), pPlot.getY(), szTag))
		tellAll(localText.getText(szNews, ()), (pPlot.getX(), pPlot.getY()), "", "AS2D_CITY_REVOLT")

def cityAcquired(iPrevious, iNew, pCity, bConquest):
	'''A city the Independents conquer gets two Garrison '44 with City Garrison I and II, and everyone hears of it. Any Independent
	conquest counts (bands, the Kashmir stack, the Viet Minh). Called from CvWWIIEventManager.onCityAcquired.'''
	if not bConquest or iNew != gc.getBARBARIAN_PLAYER() or iPrevious < 0 or iPrevious == iNew:
		return
	iUnit = gc.getInfoTypeForString(GARRISON_UNIT)
	if iUnit < 0:
		return
	pBarb = gc.getPlayer(iNew)
	for i in range(GARRISON_COUNT):
		pUnit = pBarb.initUnit(iUnit, pCity.getX(), pCity.getY(), UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
		if pUnit is not None and not pUnit.isNone():
			promote(pUnit, GARRISON_PROMOTIONS)
	# who took it: the name of a band in the city, else the Independents
	szWho = ""
	pPlot = pCity.plot()
	iVietMinh = gc.getInfoTypeForString("PROMOTION_VIET_MINH")
	for i in range(pPlot.getNumUnits()):
		pUnit = pPlot.getUnit(i)
		if pUnit.getOwner() == iNew and (bandKey(pUnit) or (iVietMinh >= 0 and pUnit.isHasPromotion(iVietMinh))):
			szWho = pUnit.getNameNoDesc()
			break
	if not szWho:
		szWho = localText.getText("TXT_KEY_WW2_UNREST_SOMEONE", ())
	CvUtil.pyPrint("WW2 turn %d: unrest: %s take %s from player %d; %d Garrison '44 placed" % (gc.getGame().getGameTurn(), szWho, pCity.getName(), iPrevious, GARRISON_COUNT))
	tellAll(localText.getText("TXT_KEY_WW2_UNREST_CITY_TAKEN", (szWho, pCity.getName(), gc.getPlayer(iPrevious).getCivilizationAdjective(0))), (pCity.getX(), pCity.getY()), "", "AS2D_CITY_REVOLT")
