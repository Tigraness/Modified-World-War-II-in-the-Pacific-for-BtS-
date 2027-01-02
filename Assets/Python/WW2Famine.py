## WWII in the Pacific+ (Tigranes, build 36; Tigran, 1 Jan 2027: "Introduce great Vietnamese famine, largely mirroring mechanics
## for Bengal famine. Blame both Japan and Vichy. In both cases introduce choice to pay 4000 gold for Bengal or 2000 for Vietnam to
## avert famine. Computer always chose to ignore human cost, like in real life.")
##
## Both famines are events (CvRandomEventInterface: canTriggerBengal, canTriggerVietnam). A person may pay and nothing else happens;
## the choice is gray without the gold. A computer player can't pick it (canPay). Otherwise cities lose health
## until the famine ends, and then get it back (Tigran, 2 Jan 2027: "end Bengal eventually as in history").
##
## Bengal: 18 turns (9 months) from its start. From the usual start in early April 1943 (turn 54) that is early January 1944
## (turn 72), after the record rice harvest of December 1943. Counted from the start, because it waits for Japan to hold Burma.
##
## Vietnam: once, from early October 1944 (turn 90), while Vichy France is Japan's vassal and Hanoi is in Vichy or Japanese hands.
## Japan, the master of both, is asked and pays; France only if a person plays it and the computer plays Japan.
## The coup (turn 95 to 105) falls in the middle of this famine, and a captured city is a new city without the old lost health.
## So in both famines the lost health follows each city to its new owner (cityAcquired) until the end (beginTurn).
## Vietnam's famine ends with the harvest of June 1945.
## Cost: two short looks in the game script data at the end of each game turn and when a city changes hands.

from CvPythonExtensions import *
import CvUtil
import WW2Surrender
import WW2Vichy

gc = CyGlobalContext()

BENGAL_PRICE = 4000
VIETNAM_PRICE = 2000
VIETNAM_START = 90 # early October 1944, before the first possible turn of the coup
VIETNAM_END = 106 # early June 1945, the harvest; after that no city is hungry any more
VIETNAM_CITIES = ((WW2Vichy.HANOI, 15), (WW2Vichy.HUE, 10)) # the north starved (Tonkin and northern Annam), not Saigon: city, lost health
TAG_VIETNAM = "<WW2_VIETNAM_FAMINE=" # game script data, while the famine lasts: the turn it began
BENGAL_TURNS = 18 # how long it lasts, from whatever turn it starts
BENGAL_CITIES = (((17, 63), 25), ((21, 67), 15), ((12, 60), 15)) # CALCUTTA, Imphal, Visakhapatnam (build 15; Akyab dropped)
TAG_BENGAL = "<WW2_BENGAL_FAMINE="
FAMINES = ((TAG_BENGAL, "Bengal", BENGAL_CITIES), (TAG_VIETNAM, "Vietnamese", VIETNAM_CITIES))


def canPay(iPlayer, iPrice):
	'Only a person who has the gold can avert a famine. The computer always ignores it.'
	pPlayer = gc.getPlayer(iPlayer)
	return pPlayer.isHuman() and pPlayer.getGold() >= iPrice

def pay(iPlayer, iPrice, szName):
	gc.getPlayer(iPlayer).changeGold(-iPrice)
	CvUtil.pyPrint("WW2 turn %d: player %d pays %d gold, no famine in %s" % (gc.getGame().getGameTurn(), iPlayer, iPrice, szName))

def whoDecidesVietnam():
	if gc.getPlayer(WW2Vichy.VICHY).isHuman() and not gc.getPlayer(WW2Vichy.JAPAN).isHuman():
		return WW2Vichy.VICHY
	return WW2Vichy.JAPAN

def canTriggerVietnam(iPlayer):
	iTurn = gc.getGame().getGameTurn()
	if iTurn < VIETNAM_START or iTurn >= VIETNAM_END or not WW2Vichy.isVassal() or iPlayer != whoDecidesVietnam():
		return False
	pHanoi = gc.getMap().plot(WW2Vichy.HANOI[0], WW2Vichy.HANOI[1])
	return pHanoi.isCity() and pHanoi.getOwner() in (WW2Vichy.JAPAN, WW2Vichy.VICHY)

def start(szTag):
	'The famine was ignored: its cities lose health.'
	if WW2Surrender.getTag(szTag) != -1:
		return
	WW2Surrender.setTag(szTag, gc.getGame().getGameTurn())
	changeHealth(szTag, -1)

def endTurn(szTag):
	'The first turn without hunger, or -1 when this famine is not on.'
	iStart = WW2Surrender.getTag(szTag)
	if iStart == -1:
		return -1
	if szTag == TAG_BENGAL:
		return iStart + BENGAL_TURNS
	return VIETNAM_END

def changeHealth(szTag, iSign):
	for (szFamine, szName, tCities) in FAMINES:
		if szFamine != szTag:
			continue
		for (tCity, iHealth) in tCities:
			pPlot = gc.getMap().plot(tCity[0], tCity[1])
			if pPlot.isCity():
				pCity = pPlot.getPlotCity()
				pCity.changeExtraHealth(iSign * iHealth)
				CvUtil.pyPrint("WW2 turn %d: %s famine, %s of player %d, size %d, health %+d" % (gc.getGame().getGameTurn(), szName, CvUtil.convertToStr(pCity.getName()), pCity.getOwner(), pCity.getPopulation(), iSign * iHealth))

def cityAcquired(pCity):
	'From onCityAcquired: a hungry city stays hungry under its new owner.'
	for (szTag, szName, tCities) in FAMINES:
		for (tCity, iHealth) in tCities:
			if (pCity.getX(), pCity.getY()) == tCity and WW2Surrender.getTag(szTag) != -1:
				pCity.changeExtraHealth(-iHealth)
				CvUtil.pyPrint("WW2 turn %d: %s famine goes on in %s under player %d" % (gc.getGame().getGameTurn(), szName, CvUtil.convertToStr(pCity.getName()), pCity.getOwner()))

def beginTurn(iGameTurn):
	'From onBeginGameTurn, which runs at the end of turn iGameTurn: the health is back for the turn after it.'
	for (szTag, szName, tCities) in FAMINES:
		iEnd = endTurn(szTag)
		if iEnd != -1 and iGameTurn + 1 >= iEnd:
			WW2Surrender.setTag(szTag, -1)
			changeHealth(szTag, 1)
