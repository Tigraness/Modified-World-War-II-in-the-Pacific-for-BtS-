## WWII in the Pacific+ (Tigranes, build 32): unhappiness that ends by itself after some turns.
##
## Quest "The Road to Myitkyina": the losing side gets 1 unhappy face in some of its cities for 10 turns.
## The game's own temporary happiness timer is only happy, and its anger timers give 2 or 5 faces, so this lowers
## the city's extra happiness, marks the city, and puts the happiness back when the time is up.
## The mark is on the city itself: a conquered city is a new city without the old unhappiness, so it has no mark
## and gets nothing back.
##
## Only one such period runs at a time; a second one before the first is over would only prolong it.
## Cost: one look in the game script data at the start of each player's turn; one pass over all cities at the end.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()

TAG_UNTIL = "<WW2_UNREST_UNTIL=" # game script data: the turn the unhappiness ends
MARK = "<WW2_UNREST>" # city script data: this city has 1 extra unhappy face


def start(lCities, iTurns):
	'1 unhappy face in each city of the list, for iTurns turns. Returns how many cities got it.'
	iCount = 0
	for pCity in lCities:
		if pCity.getScriptData().find(MARK) != -1:
			continue
		pCity.changeExtraHappiness(-1)
		pCity.setScriptData(pCity.getScriptData() + MARK)
		iCount += 1
	if iCount > 0:
		clearUntil()
		iUntil = gc.getGame().getGameTurn() + iTurns
		gc.getGame().setScriptData(gc.getGame().getScriptData() + "%s%d>" % (TAG_UNTIL, iUntil))
		CvUtil.pyPrint("WW2 turn %d: 1 unhappy face in %d cities until turn %d" % (gc.getGame().getGameTurn(), iCount, iUntil))
	return iCount


def getUntil():
	'The turn the unhappiness ends, or -1 when there is none'
	szData = gc.getGame().getScriptData()
	i = szData.find(TAG_UNTIL)
	if i == -1:
		return -1
	return int(szData[i + len(TAG_UNTIL):szData.find(">", i)])


def clearUntil():
	szData = gc.getGame().getScriptData()
	i = szData.find(TAG_UNTIL)
	if i != -1:
		gc.getGame().setScriptData(szData[:i] + szData[szData.find(">", i) + 1:])


def onBeginPlayerTurn(iTurn):
	'The first player to start a turn at or after the end turn gives every marked city its happiness back'
	iUntil = getUntil()
	if iUntil == -1 or iTurn < iUntil:
		return
	clearUntil()
	iCount = 0
	for iPlayer in range(gc.getMAX_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if not pPlayer.isAlive():
			continue
		(pCity, iter) = pPlayer.firstCity(False)
		while pCity:
			szData = pCity.getScriptData()
			if szData.find(MARK) != -1:
				pCity.setScriptData(szData.replace(MARK, ""))
				pCity.changeExtraHappiness(1)
				iCount += 1
			(pCity, iter) = pPlayer.nextCity(iter, False)
	CvUtil.pyPrint("WW2 turn %d: the unhappiness is over in %d cities" % (iTurn, iCount))
