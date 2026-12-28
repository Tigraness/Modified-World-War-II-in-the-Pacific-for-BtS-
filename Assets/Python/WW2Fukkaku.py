## WWII in the Pacific+ (Tigranes, build 35): the stronghold Fukkaku Garrisons.
##
## Tigran (28 Dec 2026): "Remove all starting Fukkaku Garrisons from the map but place their exact copies with historical
## names back for AI Japan in their old locations the moment she gets the tech enabling them together with Caves, bunkers
## and Fortifications. Human gets it on Iwo Jima only, just to remind him of this brand new unit."
##
## The 9 Fukkaku Garrisons that stood on the map at the start (Tokyo 1, Okinawa 2, Iwo Jima 2, Saipan 2, Palau 2) are
## gone from the map. On the first turn that Japan (player 0) can train the Fukkaku Garrison, that is when its team has
## both Divine Wind and Self-Propelled Artillery (the unit's two techs; the Fukkaku also brings the Tunnel Complex caves),
## they come back as exact copies of the map units: level 1, Immobile Garrison, Guerilla I, City Garrison I, Drill I,
## city-special AI, each with the name of the unit that held that island. A computer Japan gets all 9; a human Japan
## gets only the 109th Division on Iwo Jima, as a reminder of the new unit. A tile is skipped when it is no longer a
## Japanese city (taken, or handed over), and the log says so. Once a game, kept in the game script data.
## Cost: two tech checks at Japan's turn start until it happens, then nothing.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()

TAG_DONE = "<WW2_FUKKAKU_STRONGHOLDS>"

# (x, y, name, for a human Japan too)
STRONGHOLDS = [
	(66, 78, u"Tokyo-wan Yosai", False),            # Tokyo Bay Fortress
	(55, 68, u"24 Shidan (Okinawa)", False),        # 24th Division, 32nd Army
	(55, 68, u"62 Shidan (Okinawa)", False),        # 62nd Division, 32nd Army
	(68, 67, u"109 Shidan (Iwo Jima)", True),       # Kuribayashi's 109th Division
	(68, 67, u"2 Konsei Ryodan (Iwo Jima)", False), # 2nd Independent Mixed Brigade
	(72, 58, u"43 Shidan (Saipan)", False),         # 43rd Division
	(72, 58, u"47 Konsei Ryodan (Saipan)", False),  # 47th Independent Mixed Brigade
	(62, 50, u"14 Shidan (Palau)", False),          # 14th Division
	(62, 50, u"2 Hohei Rentai (Peleliu)", False),   # 2nd Infantry Regiment, Peleliu
]

PROMOTIONS = ("PROMOTION_GARRISON", "PROMOTION_GUERILLA1", "PROMOTION_CITY_GARRISON1", "PROMOTION_DRILL1")

def onBeginPlayerTurn(iGameTurn, iPlayer):
	if iPlayer != 0:
		return
	pJapan = gc.getPlayer(0)
	if not pJapan.isAlive():
		return
	pTeam = gc.getTeam(pJapan.getTeam())
	iDivineWind = gc.getInfoTypeForString("TECH_DIVINE_WIND")
	iSPA = gc.getInfoTypeForString("TECH_SELF_PROPELLED_ARTILLERY")
	if iDivineWind < 0 or iSPA < 0 or not pTeam.isHasTech(iDivineWind) or not pTeam.isHasTech(iSPA):
		return
	szData = gc.getGame().getScriptData()
	if szData.find(TAG_DONE) != -1:
		return
	gc.getGame().setScriptData(szData + TAG_DONE)
	placeStrongholds(iGameTurn)

def placeStrongholds(iGameTurn):
	pJapan = gc.getPlayer(0)
	bHuman = pJapan.isHuman()
	iUnit = gc.getInfoTypeForString("UNIT_MACHINE_GUN_2")
	if iUnit < 0:
		return
	lPromotions = [gc.getInfoTypeForString(sz) for sz in PROMOTIONS]
	lPlaced = []
	lSkipped = []
	for (iX, iY, szName, bForHuman) in STRONGHOLDS:
		if bHuman and not bForHuman:
			continue
		pPlot = gc.getMap().plot(iX, iY)
		if not pPlot.isCity() or pPlot.getOwner() != 0:
			lSkipped.append("%s (%d,%d) not a Japanese city" % (szName, iX, iY))
			continue
		pUnit = pJapan.initUnit(iUnit, iX, iY, UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
		if pUnit.isNone():
			lSkipped.append("%s (%d,%d) could not be placed" % (szName, iX, iY))
			continue
		for iPromotion in lPromotions:
			if iPromotion >= 0:
				pUnit.setHasPromotion(iPromotion, True)
		pUnit.setName(szName)
		lPlaced.append("%s at %s" % (szName, pPlot.getPlotCity().getName()))
	CvUtil.pyPrint("WW2 turn %d: Japan can train the Fukkaku Garrison; stronghold Fukkaku placed for a %s Japan: %d (%s); skipped %d%s" % (iGameTurn, ("computer", "human")[bHuman], len(lPlaced), ", ".join(lPlaced), len(lSkipped), (lSkipped and (": " + "; ".join(lSkipped))) or ""))
