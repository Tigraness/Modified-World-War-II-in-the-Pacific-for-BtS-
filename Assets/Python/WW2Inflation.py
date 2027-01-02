## WWII in the Pacific+ (Tigranes, build 37): post-war inflation.
##
## Tigran (2 Jan 2027): "Introduce scripted hyperinflation in post VJ world, which can be seen in Financial Advisor screen under
## Inflation break down. (Use the natural number acquired by VJ date and use KMT case as the base MAX case with drastic 4 times spike
## of inflation for 4 years, the rest civs get milder numbers according to post WW2 history, communist economies exempt)."
##
## The DLL adds an extra percent to each nation's inflation rate (CyPlayer.setWW2ExtraInflation: total = natural * (100 + extra) / 100,
## kept in saves) and shows it in the Financial Advisor. Here, at the start of every turn after V-J Day, the extra percent is set so
## that the total is the natural rate of V-J Day times the factor below: the natural rate keeps growing with the turns, and without
## this the spike would grow with it. The natural rate grows in proportion to the turns counted by CvPlayer::calculateInflationRate
## (to first order), so the rate of V-J Day is the present one times the ratio of those counts; no number needs to be saved for it.
##
## Each nation: its worst extra percent, how many turns it lasts, then over how many turns it falls to nothing (2 turns a month):
##   Nationalist China: +300% (4 times) for 4 years. The fabi lost nearly all its value, the gold yuan of August 1948 collapsed within
##     months, and prices rose several million times between 1945 and 1949.
##   Japan: +200% for 2 years, then less until the Dodge Line of 1949. Prices rose about 100 times from 1945 to 1949.
##   France and its Indochina: +100% for 2 years, then less for a year. About 50% a year in 1946-1948.
##   Thailand: +100% for a year, then less for 2 years. The baht lost most of its value after the war, with rice in short supply.
##   India: +50% for 2 years, then less for a year. The prices of the war and of partition.
##   The Netherlands: +50% for a year, then less for a year. The money purge of 1945 held prices; the war in Indonesia cost.
##   America: +40% for a year, then less for a year. The end of price controls in 1946: 8% that year, 14% in 1947.
##   The Commonwealth: +25% for 2 years, then less for a year. Rationing and cheap money kept prices near 5% a year.
##   The Soviet Union and Communist China: nothing (Tigran: "communist economies exempt").
## The game ends in January 1950, so nobody's lasts past it.
##
## Cost: at most 11 players a turn, a few sums each, only after V-J Day. Nothing loops beyond them.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()
localText = CyTranslator()

TAG_NEWS = "<WW2_INFLATION_NEWS=" # the turn everyone read about it
# player: (worst extra percent, turns at the worst, turns over which it falls to nothing)
POSTWAR = {
	3: (300, 96, 0), # Nationalist China
	0: (200, 48, 48), # Japan
	9: (100, 48, 24), # France
	8: (100, 24, 48), # Thailand
	6: (50, 48, 24), # India
	4: (50, 24, 24), # the Netherlands
	1: (40, 24, 24), # America
	2: (25, 48, 24), # the Commonwealth
}
bWarned = False # the log says once that the DLL has no setWW2ExtraInflation yet

def factor(iPlayer, iSince):
	'The extra percent over the natural rate of V-J Day, iSince turns after it'
	(iPeak, iFull, iFall) = POSTWAR.get(iPlayer, (0, 0, 0))
	if iSince < iFull:
		return iPeak
	if iSince < iFull + iFall:
		return iPeak * (iFull + iFall - iSince) / iFall
	return 0

def inflationTurns(iGameTurn):
	'The turns CvPlayer::calculateInflationRate counts on iGameTurn'
	pGame = gc.getGame()
	iElapsed = pGame.getElapsedGameTurns() - (pGame.getGameTurn() - iGameTurn)
	iTurns = (iGameTurn + iElapsed) / 2
	if pGame.getMaxTurns() > 0:
		iTurns = min(pGame.getMaxTurns(), iTurns)
	return iTurns + gc.getGameSpeedInfo(pGame.getGameSpeedType()).getInflationOffset()

def extraNow(iPlayer, iVJ, iTurn):
	'''The percent to set now: total = natural rate of V-J Day * (100 + factor) / 100, while the present natural rate is
	that of V-J Day * turns now / turns then'''
	iFactor = factor(iPlayer, iTurn - iVJ)
	if iFactor <= 0:
		return 0
	iThen = inflationTurns(iVJ)
	iNow = inflationTurns(iTurn)
	if iThen <= 0 or iNow <= iThen:
		return iFactor
	return max(0, ((100 + iFactor) * iThen) / iNow - 100)

def update():
	'From WW2Surrender.repairOldGame, at the start of every turn after V-J Day'
	global bWarned
	import WW2Surrender
	iVJ = WW2Surrender.getTag(WW2Surrender.TAG_SURRENDERED)
	if iVJ < 0:
		return
	iTurn = gc.getGame().getGameTurn()
	lNews = []
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if not pPlayer.isAlive():
			continue
		if not hasattr(pPlayer, "setWW2ExtraInflation"):
			if not bWarned:
				bWarned = True
				CvUtil.pyPrint("WW2 turn %d: post-war inflation: this DLL has no setWW2ExtraInflation" % iTurn)
			return
		iExtra = extraNow(iPlayer, iVJ, iTurn)
		if pPlayer.getWW2ExtraInflation() != iExtra:
			pPlayer.setWW2ExtraInflation(iExtra)
			lNews.append("player %d %d%%" % (iPlayer, iExtra))
	if len(lNews) > 0:
		CvUtil.pyPrint("WW2 turn %d: post-war inflation (%d turns after V-J Day): %s" % (iTurn, iTurn - iVJ, ", ".join(lNews)))
	if WW2Surrender.getTag(TAG_NEWS) < 0:
		WW2Surrender.setTag(TAG_NEWS, iTurn)
		WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_POSTWAR_INFLATION", ()), "AS2D_POSITIVE_DINK")
