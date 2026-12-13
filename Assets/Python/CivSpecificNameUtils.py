#  Civ-Specific Unit Names
#  Modified version for WWII in the Pacific


from CvPythonExtensions import *

import CvUtil
import pickle
import sys
import math
import string
import UnitNames

gc = CyGlobalContext()
UNIT = UnitNames.UnitNames()


# WWII in the Pacific+ (Tigranes, build 13): rewritten. The old version returned None when a unit had no
# name list or the list had run out (the >= check was off by one), and CyUnit.setName(None) raised a Python
# error popup. Now each unit class belongs to one name group, the counter picks the next name from the
# nation's list for that group, and an empty string means "keep the stock name".
NAME_GROUPS = (
	("INFANTRY", ("UNITCLASS_INFANTRY", "UNITCLASS_INFANTRY_2", "UNITCLASS_INFANTRY_3")),
	("TANKS", ("UNITCLASS_LIGHT_TANK", "UNITCLASS_TANK", "UNITCLASS_HEAVY_TANK")),
	("PARA", ("UNITCLASS_PARATROOPER", "UNITCLASS_PARATROOPER_2")),
	("MARINE", ("UNITCLASS_MARINE", "UNITCLASS_MARINE_2", "UNITCLASS_MARINE_3")),
	("MECH", ("UNITCLASS_MOTORIZED_INFANTRY", "UNITCLASS_MECHANIZED_INFANTRY")),
	("DD", ("UNITCLASS_DESTROYER", "UNITCLASS_DESTROYER_2")),
	("SS", ("UNITCLASS_SUBMARINE", "UNITCLASS_SUBMARINE_2")),
	("CV", ("UNITCLASS_CARRIER", "UNITCLASS_CARRIER_2", "UNITCLASS_SUPERCARRIER", "UNITCLASS_LIGHT_CARRIER")),
	("BB", ("UNITCLASS_BATTLESHIP_2", "UNITCLASS_BATTLESHIP_3")),
	("CA", ("UNITCLASS_CRUISER", "UNITCLASS_CRUISER_2")),
	("GP", ("UNITCLASS_PROPHET",)),
	("GA", ("UNITCLASS_ARTIST",)),
	("GS", ("UNITCLASS_SCIENTIST",)),
	("GM", ("UNITCLASS_MERCHANT",)),
	("GE", ("UNITCLASS_ENGINEER",)),
	("GG", ("UNITCLASS_GREAT_GENERAL",)),
	("GSPY", ("UNITCLASS_GREAT_SPY",)),
)

groupByClass = {}

def getNameGroup(infoUnit):
	"Returns the name group of a unit class, or an empty string if it has none."
	if len(groupByClass) == 0:
		for (strGroup, classes) in NAME_GROUPS:
			for strClass in classes:
				iClass = gc.getInfoTypeForString(strClass)
				if iClass >= 0:
					groupByClass[iClass] = strGroup
	return groupByClass.get(infoUnit, "")

def generateCivilizationName(iCivilizationType, infoUnit, iCount):
	"Returns the next historical name for this nation and unit class, or an empty string to keep the stock name."
	if iCivilizationType < 0 or iCount < 0:
		return ""
	civInfo = gc.getCivilizationInfo(iCivilizationType)
	if civInfo == None:
		return ""
	strGroup = getNameGroup(infoUnit)
	if len(strGroup) == 0:
		return ""
	names = UNIT.civilizationNameHash.get(civInfo.getType(), {}).get(strGroup, ())
	# iCount is the number of such units built before this one, so it is already the right 0-based index.
	if iCount < len(names):
		return names[iCount]
	return ""
