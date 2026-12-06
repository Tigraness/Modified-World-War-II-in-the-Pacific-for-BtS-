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


def generateCivilizationName(iCivilizationType, infoUnit, iCount):
	unitName = ""
	strCivilizationType = "DEFAULT"


	if(gc.getCivilizationInfo(iCivilizationType) != None):		
		strCivilizationType = gc.getCivilizationInfo(iCivilizationType).getType()

	strGPtype = ""

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or infoUnit == gc.getInfoTypeForString("UNITCLASS_INFANTRY_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_INFANTRY_3")):
		strGPtype = "INFANTRY"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK") or infoUnit == gc.getInfoTypeForString("UNITCLASS_TANK") or infoUnit == gc.getInfoTypeForString("UNITCLASS_HEAVY_TANK")):
		strGPtype = "TANKS"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_PARATROOPER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_PARATROOPER_2")):
		strGPtype = "PARA"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_MARINE") or infoUnit == gc.getInfoTypeForString("UNITCLASS_MARINE_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_MARINE_3")):
		strGPtype = "MARINE"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_MOTORIZED_INFANTRY") or infoUnit == gc.getInfoTypeForString("UNITCLASS_MECHANIZED_INFANTRY")):
		strGPtype = "MECH"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_DESTROYER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_DESTROYER_2")):
		strGPtype = "DD"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_SUBMARINE") or infoUnit == gc.getInfoTypeForString("UNITCLASS_SUBMARINE_2")):
		strGPtype = "SS"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_CARRIER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_CARRIER_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_SUPERCARRIER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_LIGHT_CARRIER")):
		strGPtype = "CV"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_BATTLESHIP_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_BATTLESHIP_3")):
		strGPtype = "BB"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_CRUISER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_CRUISER_2")):
		strGPtype = "CA"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_PROPHET")):
		strGPtype = "GP"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_ARTIST")):
		strGPtype = "GA"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_SCIENTIST")):
		strGPtype = "GS"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_MERCHANT")):
		strGPtype = "GM"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_ENGINEER")):
		strGPtype = "GE"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_GREAT_GENERAL")):
		strGPtype = "GG"

	if (infoUnit == gc.getInfoTypeForString("UNITCLASS_GREAT_SPY")):
		strGPtype = "GSPY"


	if(len(strGPtype) > 0 and len(UNIT.civilizationNameHash[strCivilizationType][strGPtype]) >= iCount):
                # Pick the appropriate name in the list
		unitName = UNIT.civilizationNameHash[strCivilizationType][strGPtype][iCount]

		return unitName


