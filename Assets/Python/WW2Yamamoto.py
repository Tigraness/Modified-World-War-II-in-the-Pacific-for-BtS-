## WWII in the Pacific+ (Tigranes, build 32; Tigran, 23 Dec 2026: "make IJN Nagato start with great general promotion
## named Isoroku Yamamoto"; "unlike America, I want Japan's Champion to be an actual fighting great general unit")
##
## Admiral Yamamoto is not a unit. He is the Great General aboard one Japanese battleship, his flagship: the ship has the
## stock leader promotion and leader unit type, as if a Great General had joined it, and the mark MARK in its script data.
## The DLL reads the same mark (CvGameCoreUtils.cpp, isWW2YamamotoShip): his name on the ship, her disbanding (his death too), the AI.
##
## IJN Nagato from the start, IJN Yamato from turn WW2_YAMAMOTO_YAMATO_TURN (26, Feb 12 1942), IJN Musashi from turn
## WW2_YAMAMOTO_MUSASHI_TURN (50, Feb 11 1943). Each move happens once, on its turn, wherever the ships are. If the next
## ship is not afloat he stays where he is; if his flagship was sunk he is dead and nothing moves any more.
## His leader promotion and every promotion only a led unit can take (Leadership, Tactics, Combat VI, Morale, Medic III)
## go with him. Level, experience and all other promotions stay with the ship; the new flagship gets his 20 experience (build 37).
## Flagship sunk by an enemy: every human player gets EVENTTRIGGER_YAMAMOTO_DEAD (photograph and penalty), everyone a
## message, and Japan WW2_YAMAMOTO_ANARCHY turns of anarchy and WW2_YAMAMOTO_UNHAPPY unhappiness in every city for good.
## Saves from before this have no flagship: nothing here does anything in them.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()
localText = CyTranslator()

JAPAN = 0
MARK = "<WW2_YAMAMOTO>"
MARK_OWN = "<WW2_YAMAMOTO_OWN_GENERAL>" # the ship already had a Great General when he came: that one stays
MARK_LEFT = "<WW2_YAMAMOTO_LEFT>" # he has moved on (the DLL then treats IJN Yamato as an ordinary battleship)
TAG_DEAD = "<WW2_YAMAMOTO_DEAD="

def ships():
	'Japan\'s ships afloat, as a list (safe to change them while looping).'
	lShips = []
	(pUnit, iter) = gc.getPlayer(JAPAN).firstUnit(False)
	while pUnit:
		if pUnit.getDomainType() == DomainTypes.DOMAIN_SEA and not pUnit.isDead():
			lShips.append(pUnit)
		(pUnit, iter) = gc.getPlayer(JAPAN).nextUnit(iter, False)
	return lShips

def isFlagship(pUnit):
	return pUnit.getLeaderUnitType() != -1 and pUnit.getScriptData().find(MARK) != -1

def flagship():
	'The ship he is aboard, or None (dead, or a save from before this feature).'
	for pUnit in ships():
		if isFlagship(pUnit):
			return pUnit
	return None

def findShip(szName):
	for pUnit in ships():
		if pUnit.getNameKey() == szName:
			return pUnit
	return None

def leaderOnly():
	'The promotions that need a Great General aboard.'
	iLeader = gc.getInfoTypeForString("PROMOTION_LEADER")
	return [i for i in range(gc.getNumPromotionInfos()) if gc.getPromotionInfo(i).getPrereqPromotion() == iLeader]

def board(pShip, lPromotions):
	szData = pShip.getScriptData().replace(MARK_LEFT, "") + MARK
	if pShip.getLeaderUnitType() != -1:
		szData += MARK_OWN
	pShip.setHasPromotion(gc.getInfoTypeForString("PROMOTION_LEADER"), True)
	for iPromotion in lPromotions:
		pShip.setHasPromotion(iPromotion, True)
	pShip.setLeaderUnitType(gc.getInfoTypeForString("UNIT_GREAT_GENERAL"))
	pShip.setScriptData(szData)

def leave(pShip):
	'He goes ashore. Returns the leader-only promotions he takes along.'
	szData = pShip.getScriptData()
	lPromotions = []
	if szData.find(MARK_OWN) == -1:
		for iPromotion in leaderOnly():
			if pShip.isHasPromotion(iPromotion):
				lPromotions.append(iPromotion)
				pShip.setHasPromotion(iPromotion, False)
		pShip.setHasPromotion(gc.getInfoTypeForString("PROMOTION_LEADER"), False)
		pShip.setLeaderUnitType(-1)
	pShip.setScriptData(szData.replace(MARK_OWN, "").replace(MARK, "") + MARK_LEFT)
	return lPromotions

def tellAll(szText, szSound, szButton, szColor = "COLOR_WHITE"):
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), szText, szSound, InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, szButton, gc.getInfoTypeForString(szColor), -1, -1, False, False)

def joinExperience(pShip):
	'The experience a Great General brings to the unit he joins (20), as when he first joins one as warlord.'
	iExperience = gc.getUnitInfo(gc.getInfoTypeForString("UNIT_GREAT_GENERAL")).getLeaderExperience()
	pShip.setExperience(pShip.getExperience() + iExperience, -1)
	pShip.setPromotionReady(pShip.getExperience() >= pShip.experienceNeeded())

def start():
	'New game: he is aboard IJN Nagato, and everyone reads his order for Pearl Harbor.'
	pShip = findShip("IJN Nagato")
	if pShip is None or flagship() is not None:
		CvUtil.pyPrint("WW2 Yamamoto: no IJN Nagato at the start, he does not appear")
		return
	board(pShip, [])
	joinExperience(pShip)
	tellAll(localText.getText("TXT_KEY_WW2_YAMAMOTO_NIITAKA", ()), "", pShip.getButton(), "COLOR_YELLOW")
	CvUtil.pyPrint("WW2 Yamamoto: aboard IJN Nagato at %d,%d, unit id %d" % (pShip.getX(), pShip.getY(), pShip.getID()))

def beginTurn(iGameTurn):
	'The two moves of his flag, each on one turn only.'
	if iGameTurn == gc.getDefineINT("WW2_YAMAMOTO_YAMATO_TURN"):
		moveFlag("IJN Yamato")
	elif iGameTurn == gc.getDefineINT("WW2_YAMAMOTO_MUSASHI_TURN"):
		moveFlag("IJN Musashi")

def moveFlag(szName):
	pOld = flagship()
	if pOld is None or pOld.getNameKey() == szName:
		return
	pNew = findShip(szName)
	iTurn = gc.getGame().getGameTurn()
	if pNew is None:
		CvUtil.pyPrint("WW2 turn %d: Yamamoto stays aboard %s, there is no %s" % (iTurn, pOld.getNameKey(), szName))
		return
	board(pNew, leave(pOld))
	# build 37 (Tigran, 2 Jan 2027: "when he gets new ship via event he brings with him free 20 exp as if it was his first time
	# attached as warlord. old exp stay with old ship just unchanged"): the new flagship gets the 20 too; only the move of
	# build 32 forgot it. The old ship's experience was and is left as it is.
	joinExperience(pNew)
	if gc.getPlayer(JAPAN).isHuman():
		szText = localText.getText("TXT_KEY_WW2_YAMAMOTO_MOVES", (szName, pOld.getNameKey()))
		CyInterface().addMessage(JAPAN, False, gc.getEVENT_MESSAGE_TIME(), szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, pNew.getButton(), gc.getInfoTypeForString("COLOR_YELLOW"), pNew.getX(), pNew.getY(), True, True)
	CvUtil.pyPrint("WW2 turn %d: Yamamoto moves his flag from %s to %s at %d,%d (health %d of %d)" % (iTurn, pOld.getNameKey(), szName, pNew.getX(), pNew.getY(), pNew.currHitPoints(), pNew.maxHitPoints()))

def disbanded(iPlayer, iUnit):
	'From the DLL (CvUnit::scrap), just before a human player disbands the flagship: he dies with her.'
	pUnit = gc.getPlayer(iPlayer).getUnit(iUnit)
	if pUnit and not pUnit.isNone():
		killed(pUnit, -1)

def killed(pUnit, iKiller):
	'From onUnitKilled: a unit was destroyed by an enemy. iKiller -1: disbanded by her owner.'
	if not isFlagship(pUnit) or gc.getGame().getScriptData().find(TAG_DEAD) != -1:
		return
	iTurn = gc.getGame().getGameTurn()
	gc.getGame().setScriptData(gc.getGame().getScriptData() + "%s%d>" % (TAG_DEAD, iTurn))
	pJapan = gc.getPlayer(JAPAN)
	iAnarchy = max(0, gc.getDefineINT("WW2_YAMAMOTO_ANARCHY"))
	iUnhappy = max(0, gc.getDefineINT("WW2_YAMAMOTO_UNHAPPY"))
	if iAnarchy > 0:
		pJapan.changeAnarchyTurns(iAnarchy)
	if iUnhappy > 0:
		pJapan.changeExtraHappiness(-iUnhappy)
	tellAll(localText.getText("TXT_KEY_WW2_YAMAMOTO_DEAD", (pUnit.getWW2LogName(), iAnarchy, iUnhappy)), "AS2D_DEATH", pUnit.getButton())
	iTrigger = gc.getInfoTypeForString("EVENTTRIGGER_YAMAMOTO_DEAD")
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if iTrigger >= 0 and gc.getPlayer(iPlayer).isAlive() and gc.getPlayer(iPlayer).isHuman():
			gc.getPlayer(iPlayer).trigger(iTrigger)
	CvUtil.pyPrint("WW2 turn %d: YAMAMOTO DEAD: %s sunk by player %d (-1: disbanded) at %d,%d: %d turns of anarchy and %d unhappiness in every Japanese city" % (iTurn, pUnit.getNameKey(), iKiller, pUnit.getX(), pUnit.getY(), iAnarchy, iUnhappy))
