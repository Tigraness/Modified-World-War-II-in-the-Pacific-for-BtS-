## WWII in the Pacific+ (Tigranes, build 30): Forts and Radar Stations follow a city that Python hands over.
##
## Tigran (21 Dec 2026): "our general rule is forts and RS within city radius (BFC) must join the city owner
## culture". A unit that takes a city hands over the empty Forts and Radar Stations in its 21 tiles (DLL,
## build 19, doWW2CityCaptureClaims), but acquireCity from Python skips that: after the Midway reward gave
## Kiska to Japan, the Kiska radar tile stayed American and the Pips event fired for America. Every Python
## city hand-over (Midway reward, Pips, Last Levy, Singapore and Java surrenders, Soviet cities to the PRC)
## calls ww2CityClaims right after acquireCity. Unlike a capture, no war is needed (a peaceful hand-over
## follows the rule too); a Fort or Radar Station with its holder's units on it stays theirs, as in the DLL.
## The India handover keeps its own wider rule (nearest city within 5 tiles, CvWWIIEventManager).

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()

def ww2CityClaims(pCityPlot, iNewOwner, szWhy):
	'Give iNewOwner the Forts and Radar Stations of other nations in the 21 tiles of the city on pCityPlot, unless the holder has units on the tile. Returns how many changed hands.'
	iNewTeam = gc.getPlayer(iNewOwner).getTeam()
	lClaim = [gc.getInfoTypeForString('IMPROVEMENT_FORT'), gc.getInfoTypeForString('IMPROVEMENT_RADAR_STATION')]
	iCount = 0
	for iDX in range(-2, 3):
		for iDY in range(-2, 3):
			if abs(iDX) == 2 and abs(iDY) == 2:
				continue
			pPlot = plotXY(pCityPlot.getX(), pCityPlot.getY(), iDX, iDY)
			if pPlot.isNone() or pPlot.isCity() or not pPlot.isOwned() or pPlot.getImprovementType() not in lClaim:
				continue
			iHolder = pPlot.getOwner()
			iHolderTeam = pPlot.getTeam()
			if iHolderTeam == iNewTeam:
				continue
			bOccupied = False
			for i in range(pPlot.getNumUnits()):
				if pPlot.getUnit(i).getTeam() == iHolderTeam:
					bOccupied = True
			if bOccupied:
				continue
			pPlot.setOwner(iNewOwner)
			iCount += 1
			CvUtil.pyPrint("WW2 turn %d: %s: tile %d,%d (Fort or Radar Station) goes from player %d to player %d with the city at %d,%d" % (gc.getGame().getGameTurn(), szWhy, pPlot.getX(), pPlot.getY(), iHolder, iNewOwner, pCityPlot.getX(), pCityPlot.getY()))
	return iCount
