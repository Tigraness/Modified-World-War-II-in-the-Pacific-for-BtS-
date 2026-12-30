# Sid Meier's Civilization 4
# Copyright Firaxis Games 2005
#
# CvEventInterface.py
#
# These functions are App Entry Points from C++
# WARNING: These function names should not be changed
# WARNING: These functions can not be placed into a class
#
# No other modules should import this
#
import CvUtil

from CvPythonExtensions import *

gc = CyGlobalContext()
localText = CyTranslator()

import CvWWIIEventManager

normalEventManager = CvWWIIEventManager.CvWWIIEventManager()

def getEventManager():
	return normalEventManager

def onEvent(argsList):
	'Called when a game event happens - return 1 if the event was consumed'
	return getEventManager().handleEvent(argsList)

def applyEvent(argsList):
	context, playerID, netUserData, popupReturn = argsList
	return getEventManager().applyEvent(argsList)

def beginEvent(context, argsList=-1):
	return getEventManager().beginEvent(context, argsList)

def civilWarBox(argsList):
	'Build 36: the DLL shows (2) or hides (0, 1) the "Play Chinese Civil War Instead" box on the Select a Civilization screen, or reports a click (3) or the C key (4). Returns 1 when a click closed the box'
	try:
		import WW2CivilWarWait
		if argsList[0] == WW2CivilWarWait.BOX_CLICK:
			if WW2CivilWarWait.boxScreen.click(argsList[1], argsList[2], argsList[3], argsList[4]):
				return 1
		elif argsList[0] == WW2CivilWarWait.BOX_TOGGLE:
			WW2CivilWarWait.toggle("C key")
		else:
			WW2CivilWarWait.box(argsList[0])
	except:
		import traceback
		traceback.print_exc()
	return 0


# WWII in the Pacific+ (Tigranes, build 13): radar contact signs.
# Called by the DLL when a human nation's turn begins. lContacts holds one number per tile where its
# Radar Stations saw enemies: plot index * 16 + ships * 4 + planes (each 0 to 3). The nation's old radar
# signs are removed first; its own signs are never touched (a radar sign is made only of * and .).
# Where the nation's own sign stands on a contact tile, the contact goes to the message log instead.
RADAR_SHIP = "*"
RADAR_PLANE = "."
RADAR_DATA = "WW2RADAR|"	# start of a nation's script data that lists its current radar signs

def isRadarCaption(szCaption):
	if len(szCaption) == 0:
		return False
	for c in szCaption:
		if c not in "*. ":
			return False
	return ("*" in szCaption) or ("." in szCaption)

def radarSigns(argsList):
	try:
		iPlayer, iCount, lContacts = argsList
		engine = CyEngine()
		cmap = CyMap()
		lOld = []
		lOwn = []
		lShown = []
		# Build 29: the Battle of the Pips sign (CvRandomEventInterface) is placed just before this refresh and
		# its tile is listed in the game script data until the choice is made; it is kept like an own sign.
		szGame = gc.getGame().getScriptData()
		iPips = szGame.find("<WW2_PIPS_SIGN=")
		if iPips != -1:
			lPips = szGame[iPips + 15:szGame.find(">", iPips)].split(",")
			if len(lPips) == 3 and int(lPips[2]) == iPlayer:
				lOwn.append((int(lPips[0]), int(lPips[1])))
		for i in range(engine.getNumSigns()):
			pSign = engine.getSignByIndex(i)
			if int(pSign.getPlayerType()) != iPlayer:
				continue
			pPlot = pSign.getPlot()
			if isRadarCaption(pSign.getCaption()) and (pPlot.getX(), pPlot.getY()) not in lOwn:
				lOld.append((pPlot.getX(), pPlot.getY()))
			else:
				lOwn.append((pPlot.getX(), pPlot.getY()))
		for (iX, iY) in lOld:
			engine.removeSign(cmap.plot(iX, iY), iPlayer)
		pPlayer = gc.getPlayer(iPlayer)
		szIcon = ""
		iRadar = gc.getInfoTypeForString("IMPROVEMENT_RADAR_STATION")
		if iRadar >= 0:
			szIcon = gc.getImprovementInfo(iRadar).getButton()
		for i in range(iCount):
			iCode = lContacts[i]
			pPlot = cmap.plotByIndex(iCode / 16)
			iShips = (iCode / 4) % 4
			iPlanes = iCode % 4
			lParts = []
			if iShips > 0:
				lParts.append(" ".join([RADAR_SHIP] * iShips))
			if iPlanes > 0:
				lParts.append(" ".join([RADAR_PLANE] * iPlanes))
			szRadar = "  ".join(lParts)
			# Build 14 fix: every contact also gets a line in the event log, naming the nearest own city,
			# with an arrow to the tile (one line per tile with contacts; a loop over the nation's cities).
			szCity = ""
			iBest = 999
			(pCity, iIter) = pPlayer.firstCity(False)
			while pCity:
				iDist = plotDistance(pCity.getX(), pCity.getY(), pPlot.getX(), pPlot.getY())
				if iDist < iBest:
					iBest = iDist
					szCity = pCity.getName()
				(pCity, iIter) = pPlayer.nextCity(iIter, False)
			if szCity and iBest <= 4:
				szMsg = localText.getText("TXT_KEY_WW2_RADAR_CONTACT", (szCity, szRadar))
			else:
				szMsg = localText.getText("TXT_KEY_WW2_RADAR_CONTACT_SEA", (szRadar,))
			CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), szMsg, "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, szIcon, gc.getInfoTypeForString("COLOR_YELLOW"), pPlot.getX(), pPlot.getY(), True, True)
			if (pPlot.getX(), pPlot.getY()) in lOwn:
				# The nation's own sign stands on this tile and only one sign per nation fits there, so the
				# contact is only in the message log. The own sign stays.
				continue
			engine.addSign(pPlot, iPlayer, szRadar)
			lShown.append("%d=%s" % (iCode / 16, szRadar))
		# Build 14: the signs just made are also kept in the nation's script data (saved with the game),
		# so a load that comes back without them can put them back (CvWWIIEventManager.restoreRadarSigns).
		gc.getPlayer(iPlayer).setScriptData(RADAR_DATA + ";".join(lShown))
	except:
		import traceback
		traceback.print_exc()
	return 0
