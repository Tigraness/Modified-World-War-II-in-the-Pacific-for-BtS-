## WWII in the Pacific+ (Tigranes, build 32): short commands for the Python console (Shift+~, cheat mode).
##
##   more()             a won game that is stuck: asks the "one more turn?" question again
##   find("macarthur")  finds units by any part of their name, lists them and moves the map to the first one
##
## install() puts the commands among Python's built-in names, so the console needs no import line. If it ever
## says a name is not defined, type this once: from WW2Console import *
## Nothing here runs unless it is typed. In a multiplayer game (network, PBEM, hotseat) find() lists only
## units the player can see on the map; it shows hidden enemy units only in a single player game with cheats on.

from CvPythonExtensions import *

__all__ = ["more", "find"]

gc = CyGlobalContext()

MAX_LISTED = 10            # units find() lists before it only gives the count

g_eventManager = None      # knows whether cheat mode is on


def install(eventManager):
	'Called once by CvWWIIEventManager when the mod starts'
	global g_eventManager
	g_eventManager = eventManager
	import __builtin__
	__builtin__.more = more
	__builtin__.find = find

def say(szText, pPlot=None):
	'One line in the console (and PythonDbg.log) and in the message log; with a plot, an arrow points to it'
	print(szText.encode("ascii", "replace"))
	iPlayer = gc.getGame().getActivePlayer()
	if iPlayer < 0:
		return
	iX = -1
	iY = -1
	if pPlot is not None:
		iX = pPlot.getX()
		iY = pPlot.getY()
	bArrow = pPlot is not None
	CyInterface().addMessage(iPlayer, True, gc.getEVENT_MESSAGE_TIME(), szText, "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, "", gc.getInfoTypeForString("COLOR_YELLOW"), iX, iY, bArrow, bArrow)


def more():
	'Asks "one more turn?" again in a game that is over (CvGame::setGameState asks it only once)'
	game = gc.getGame()
	iState = game.getGameState()
	if iState == int(GameStateTypes.GAMESTATE_EXTENDED):
		say(u"more: this game already goes on after its victory.")
		return
	if iState != int(GameStateTypes.GAMESTATE_OVER):
		say(u"more: nobody has won this game yet, so there is nothing to continue.")
		return
	iPlayer = game.getActivePlayer()
	if iPlayer < 0 or not gc.getPlayer(iPlayer).isHuman():
		# CvPlayer::addPopup drops the question for a nation the computer plays
		say(u"more: the computer is playing your nation, so the question can't be asked.")
		return
	if game.countHumanPlayersAlive() < 1:
		# launchExtendedGamePopup would then offer only the choice to quit
		say(u"more: your nation is no longer alive, so the game can't go on.")
		return
	popupInfo = CyPopupInfo()
	popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_EXTENDED_GAME)
	popupInfo.addPopup(iPlayer)
	say(u"more: close the console and answer the question.")


def seesAll():
	'Hidden units are listed only in a single player game with cheat mode on'
	if gc.getGame().isGameMultiPlayer() or gc.getGame().isPbem() or gc.getGame().isHotSeat():
		return False
	return bool(getattr(g_eventManager, "bAllowCheats", False))

def canSee(pUnit, iTeam):
	if pUnit.getTeam() == iTeam:
		return True
	return pUnit.plot().isVisible(iTeam, False) and not pUnit.isInvisible(iTeam, False)

def where(pPlot, iTeam, bAll):
	szPlace = u"at %d,%d" % (pPlot.getX(), pPlot.getY())
	if pPlot.isCity():
		return u"in %s, %s" % (pPlot.getPlotCity().getName(), szPlace)
	pCity = None
	iBest = -1
	for iPlayer in range(gc.getMAX_PLAYERS()):
		(pLoop, iIter) = gc.getPlayer(iPlayer).firstCity(False)
		while pLoop:
			if bAll or pLoop.plot().isRevealed(iTeam, False):
				iDist = plotDistance(pLoop.getX(), pLoop.getY(), pPlot.getX(), pPlot.getY())
				if iBest == -1 or iDist < iBest:
					iBest = iDist
					pCity = pLoop
			(pLoop, iIter) = gc.getPlayer(iPlayer).nextCity(iIter, False)
	if pCity is None:
		return szPlace
	szTiles = u"tiles"
	if iBest == 1:
		szTiles = u"tile"
	return u"%s, %d %s from %s" % (szPlace, iBest, szTiles, pCity.getName())

def find(szName=""):
	'Lists the units whose name holds szName, the own nation first, and moves the map to the first one'
	szWanted = (u"%s" % szName).strip().lower()
	if szWanted == u"":
		say(u'find: type part of a unit\'s name in quotes, like find("macarthur")')
		return
	iActive = gc.getGame().getActivePlayer()
	if iActive < 0:
		return
	iTeam = gc.getPlayer(iActive).getTeam()
	bAll = seesAll()
	lFound = []
	for iPlayer in [iActive] + [i for i in range(gc.getMAX_PLAYERS()) if i != iActive]:
		pPlayer = gc.getPlayer(iPlayer)
		(pUnit, iIter) = pPlayer.firstUnit(False)
		while pUnit:
			# getName is the own name with the unit type behind it, so either can be searched for
			if pUnit.getName().lower().find(szWanted) != -1 and not pUnit.plot().isNone():
				if bAll or canSee(pUnit, iTeam):
					lFound.append(pUnit)
			(pUnit, iIter) = pPlayer.nextUnit(iIter, False)
	if len(lFound) == 0:
		if bAll:
			say(u'find: no unit named "%s" on the map.' % szWanted)
		else:
			say(u'find: no unit named "%s" that you can see.' % szWanted)
		return
	for pUnit in lFound[:MAX_LISTED]:
		say(u"%s (%s) %s" % (pUnit.getName(), gc.getPlayer(pUnit.getOwner()).getCivilizationShortDescription(0), where(pUnit.plot(), iTeam, bAll)), pUnit.plot())
	if len(lFound) > MAX_LISTED:
		say(u"find: %d units in all, the first %d are listed. Type more of the name." % (len(lFound), MAX_LISTED))
	pUnit = lFound[0]
	if pUnit.getOwner() == iActive:
		CyInterface().selectUnit(pUnit, True, False, False)
	CyCamera().JustLookAtPlot(pUnit.plot())
