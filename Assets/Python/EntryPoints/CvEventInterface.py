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


# WWII in the Pacific+ (Tigranes, build 13): radar contact signs.
# Called by the DLL when a human nation's turn begins. lContacts holds one number per tile where its
# Radar Stations saw enemies: plot index * 16 + ships * 4 + planes (each 0 to 3). The nation's old radar
# signs are removed first; its own signs are never touched (a radar sign is made only of * and .).
RADAR_SHIP = "*"
RADAR_PLANE = "."

def isRadarCaption(szCaption):
	if len(szCaption) == 0:
		return False
	for c in szCaption:
		if c not in "*. ":
			return False
	return True

def radarSigns(argsList):
	try:
		iPlayer, iCount, lContacts = argsList
		engine = CyEngine()
		cmap = CyMap()
		lOld = []
		lOwn = []
		for i in range(engine.getNumSigns()):
			pSign = engine.getSignByIndex(i)
			if int(pSign.getPlayerType()) != iPlayer:
				continue
			pPlot = pSign.getPlot()
			if isRadarCaption(pSign.getCaption()):
				lOld.append((pPlot.getX(), pPlot.getY()))
			else:
				lOwn.append((pPlot.getX(), pPlot.getY()))
		for (iX, iY) in lOld:
			engine.removeSign(cmap.plot(iX, iY), iPlayer)
		for i in range(iCount):
			iCode = lContacts[i]
			pPlot = cmap.plotByIndex(iCode / 16)
			if (pPlot.getX(), pPlot.getY()) in lOwn:
				continue
			iShips = (iCode / 4) % 4
			iPlanes = iCode % 4
			lParts = []
			if iShips > 0:
				lParts.append(" ".join([RADAR_SHIP] * iShips))
			if iPlanes > 0:
				lParts.append(" ".join([RADAR_PLANE] * iPlanes))
			engine.addSign(pPlot, iPlayer, "  ".join(lParts))
	except:
		import traceback
		traceback.print_exc()
	return 0
