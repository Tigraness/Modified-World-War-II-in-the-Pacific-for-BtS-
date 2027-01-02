## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
#
## WWII in the Pacific
## Implementaion of miscellaneous game functions

import CvUtil
from CvPythonExtensions import *
import CvEventInterface
import WW2Vichy # build 32: which side Vichy France counts for
import WW2TechIcons
import WW2ScoreBar
import WW2Surrender # build 32: peace with Japan before an Allied victory on time


# globals
gc = CyGlobalContext()
localText = CyTranslator()

class CvGameUtils:
	"Miscellaneous game functions"
	def __init__(self): 
		pass
	
	def isVictoryTest(self):
		if ( gc.getGame().getElapsedGameTurns() > 10 ):
			WW2Surrender.beforeVictoryTest()
			return True
		else:
			return False

	def isVictory(self, argsList):
		eVictory = argsList[0]
		return True

	def isPlayerResearch(self, argsList):
		ePlayer = argsList[0]
		return True

	def getExtraCost(self, argsList):
		ePlayer = argsList[0]
		return 0

	def createBarbarianCities(self):
		return False
		
	def createBarbarianUnits(self):
		return False
		
	def skipResearchPopup(self,argsList):
		ePlayer = argsList[0]
		return False
		
	def showTechChooserButton(self,argsList):
		ePlayer = argsList[0]
		return True

	def getFirstRecommendedTech(self,argsList):
		ePlayer = argsList[0]
		return TechTypes.NO_TECH

	def getSecondRecommendedTech(self,argsList):
		ePlayer = argsList[0]
		eFirstTech = argsList[1]
		return TechTypes.NO_TECH
	
	def canRazeCity(self,argsList):
		iRazingPlayer, pCity = argsList
		# WWII in the Pacific+ (Tigranes, build 37): the Independents keep the cities they take (Tigran, 2 Jan 2027: "allow them
		# capturing cities"). The map's No City Razing option already bars razing; this keeps it so for them if the option is turned off.
		if iRazingPlayer == gc.getBARBARIAN_PLAYER():
			return False
		return True
	
	def canDeclareWar(self,argsList):
		iAttackingTeam, iDefendingTeam = argsList
		return True
	
	def skipProductionPopup(self,argsList):
		pCity = argsList[0]
		return False
		
	def showExamineCityButton(self,argsList):
		pCity = argsList[0]
		return True

	def getRecommendedUnit(self,argsList):
		pCity = argsList[0]
		return UnitTypes.NO_UNIT

	def getRecommendedBuilding(self,argsList):
		pCity = argsList[0]
		return BuildingTypes.NO_BUILDING

	def updateColoredPlots(self):
		return False

	def isActionRecommended(self,argsList):
		pUnit = argsList[0]
		iAction = argsList[1]
		return False

	def unitCannotMoveInto(self,argsList):
		ePlayer = argsList[0]		
		iUnitId = argsList[1]
		iPlotX = argsList[2]
		iPlotY = argsList[3]
		return False

	def cannotHandleAction(self,argsList):
		pPlot = argsList[0]
		iAction = argsList[1]
		bTestVisible = argsList[2]
		return False

	def canBuild(self,argsList):
		iX, iY, iBuild, iPlayer = argsList
		return -1	# Returning -1 means ignore; 0 means Build cannot be performed; 1 or greater means it can

	def cannotFoundCity(self,argsList):
		iPlayer, iPlotX, iPlotY = argsList
		return False

	def cannotSelectionListMove(self,argsList):
		pPlot = argsList[0]
		bAlt = argsList[1]
		bShift = argsList[2]
		bCtrl = argsList[3]
		return False

	def cannotSelectionListGameNetMessage(self,argsList):
		eMessage = argsList[0]
		iData2 = argsList[1]
		iData3 = argsList[2]
		iData4 = argsList[3]
		iFlags = argsList[4]
		bAlt = argsList[5]
		bShift = argsList[6]
		return False

	def cannotDoControl(self,argsList):
		eControl = argsList[0]
		return False

	def canResearch(self,argsList):
		ePlayer = argsList[0]
		eTech = argsList[1]
		bTrade = argsList[2]
		return False

	def cannotResearch(self,argsList):
		ePlayer = argsList[0]
		eTech = argsList[1]
		bTrade = argsList[2]
		return False

	def canDoCivic(self,argsList):
		ePlayer = argsList[0]
		eCivic = argsList[1]
		return False

	def cannotDoCivic(self,argsList):
		ePlayer = argsList[0]
		eCivic = argsList[1]
		# WWII in the Pacific+ (Tigranes, build 37; Tigran: "Block somehow draft army civic from KMT on VJ"): two numbers are compared
		# first, so every other call costs nothing more
		if ePlayer == WW2Surrender.KMT and WW2Surrender.kmtCannotDraft(ePlayer, eCivic):
			return True
		return False
		
	def canTrain(self,argsList):
		pCity = argsList[0]
		eUnit = argsList[1]
		bContinue = argsList[2]
		bTestVisible = argsList[3]
		bIgnoreCost = argsList[4]
		bIgnoreUpgrades = argsList[5]
		return False

	def cannotTrain(self,argsList):
		pCity = argsList[0]
		eUnit = argsList[1]
		bContinue = argsList[2]
		bTestVisible = argsList[3]
		bIgnoreCost = argsList[4]
		bIgnoreUpgrades = argsList[5]
		return False

	def canConstruct(self,argsList):
		pCity = argsList[0]
		eBuilding = argsList[1]
		bContinue = argsList[2]
		bTestVisible = argsList[3]
		bIgnoreCost = argsList[4]
		return False

	def cannotConstruct(self,argsList):
		pCity = argsList[0]
		eBuilding = argsList[1]
		bContinue = argsList[2]
		bTestVisible = argsList[3]
		bIgnoreCost = argsList[4]
		return False

	def canCreate(self,argsList):
		pCity = argsList[0]
		eProject = argsList[1]
		bContinue = argsList[2]
		bTestVisible = argsList[3]
		return False

	def cannotCreate(self,argsList):
		pCity = argsList[0]
		eProject = argsList[1]
		bContinue = argsList[2]
		bTestVisible = argsList[3]
		return False

	def canMaintain(self,argsList):
		pCity = argsList[0]
		eProcess = argsList[1]
		bContinue = argsList[2]
		return False

	def cannotMaintain(self,argsList):
		pCity = argsList[0]
		eProcess = argsList[1]
		bContinue = argsList[2]
		return False

	def AI_chooseTech(self,argsList):
		ePlayer = argsList[0]
		bFree = argsList[1]
		# WWII in the Pacific+ (Tigranes, build 32; Tigran: "Make America and Co choose to research Total Mobilization
		# from the start"): the computer America, Britain and Netherlands research it first, so Makalapa comes early
		# in the war. Before, America began it in October 1944 to October 1945 (two test games). A free technology is not steered.
		if not bFree and self.ww2WantsTotalMobilization(ePlayer):
			return gc.getInfoTypeForString("TECH_WW2_TOTAL_MOBILIZATION")
		return TechTypes.NO_TECH

	def ww2WantsTotalMobilization(self, ePlayer):
		'True for a computer player on America\'s team at the start (America, Britain, Netherlands) that can research it now'
		pPlayer = gc.getPlayer(ePlayer)
		if pPlayer.isHuman():
			return False
		lCivs = ["CIVILIZATION_AMERICA", "CIVILIZATION_ENGLAND", "CIVILIZATION_NETHERLANDS"]
		if pPlayer.getCivilizationType() not in [gc.getInfoTypeForString(szCiv) for szCiv in lCivs]:
			return False
		iTech = gc.getInfoTypeForString("TECH_WW2_TOTAL_MOBILIZATION")
		return iTech >= 0 and pPlayer.canResearch(iTech, False)

	def AI_chooseProduction(self,argsList):
		pCity = argsList[0]
		return False

	def AI_unitUpdate(self,argsList):
		pUnit = argsList[0]
		# WWII in the Pacific+ (build 15): safety net for the British fleet that idles at Addu Atoll
		if pUnit.getDomainType() == DomainTypes.DOMAIN_SEA and pUnit.canAttack():
			return self.ww2SendIdleFleetFromAddu(pUnit)
		return False

	# A British warship that has stayed within 3 tiles of Addu Atoll (2,42) for 10 turns in a row sails
	# to Trincomalee (11,49) if it is Allied, or to the sea next to it to raid if the enemy holds it.
	# The count lives in memory only, so it starts again after a save is loaded.
	ww2AdduSeen = {}
	def ww2SendIdleFleetFromAddu(self, pUnit):
		iOwner = pUnit.getOwner()
		pPlayer = gc.getPlayer(iOwner)
		if pPlayer.isHuman() or pPlayer.getCivilizationType() != gc.getInfoTypeForString("CIVILIZATION_ENGLAND"):
			return False
		key = (iOwner, pUnit.getID())
		if max(abs(pUnit.getX() - 2), abs(pUnit.getY() - 42)) > 3:
			if key in self.ww2AdduSeen:
				del self.ww2AdduSeen[key]
			return False
		iTurn = gc.getGame().getGameTurn()
		iFirst, iLast = self.ww2AdduSeen.get(key, (iTurn, iTurn))
		if iLast < iTurn - 1:
			iFirst = iTurn
		self.ww2AdduSeen[key] = (iFirst, iTurn)
		if iTurn - iFirst < 10:
			return False
		pTrinco = gc.getMap().plot(11, 49)
		iX, iY = 11, 49
		if not pTrinco.isCity() or pTrinco.getTeam() != pPlayer.getTeam():
			# raid: the first free water tile next to Trincomalee
			iX = -1
			for iDir in range(DirectionTypes.NUM_DIRECTION_TYPES):
				pAdj = plotDirection(11, 49, DirectionTypes(iDir))
				if not pAdj.isNone() and pAdj.isWater() and not pAdj.isVisibleEnemyUnit(iOwner):
					iX, iY = pAdj.getX(), pAdj.getY()
					break
			if iX < 0:
				return False
		del self.ww2AdduSeen[key]
		pUnit.getGroup().pushMoveToMission(iX, iY)
		return pUnit.getGroup().getLengthMissionQueue() > 0 or not pUnit.canMove()

	def AI_doWar(self,argsList):
		eTeam = argsList[0]
		return False

	def AI_doDiplo(self,argsList):
		ePlayer = argsList[0]
		return False

	def calculateScore(self,argsList):
		ePlayer = argsList[0]
		bFinal = argsList[1]
		bVictory = argsList[2]
		
		# return the number of objectives a player controls as score
		iScore = 0

		# City coords
		tCalcutta = (17, 63)
		tRangoon = (26, 58)
		tSingapore = (34, 43)
		tChungking = (34, 72)
		tBatavia = (35, 36)
		tPeking = (44, 83)
		tNanking = (46, 73)
		tManila = (49, 55)
		tShanghai = (49, 73)
		tOkinawa = (55, 68)
		tTokyo = (66, 78)
		tIwoJima = (68, 67)
		tSaipan = (72, 58)
		tPortMoresby = (74, 33)
		tSydney = (77, 9)
		tGuadalcanal = (87, 34)
		tKwajalein = (93, 50)
		tMidway = (107, 70)
		tPearlHarbor = (125, 63)
		tSanFrancisco = (158, 80)

		# Pacific objectives
		tObjectivesList =       [       tCalcutta,
						tRangoon,
						tSingapore,
						tChungking,
						tBatavia,
						tPeking,
						tNanking,
						tManila,
						tShanghai,
						tOkinawa,
						tTokyo,
						tIwoJima,
						tSaipan,
						tPortMoresby,
						tSydney,
						tGuadalcanal,
						tKwajalein,
						tMidway,
						tPearlHarbor,
						tSanFrancisco   ]

		# The January 1950 time victory goes to the team with the highest score, but Siam,
		# Nationalist China, Russia and Communist China are teams of their own. So, as in the
		# 20-city victory check, Japan scores the objectives held by Japan and Siam, America
		# scores those held by every Allied nation, and the other members of each side score 0.
		# India is neutral and scores its own. Vichy France (build 32) counts for Japan while it is its vassal, for the
		# Allies after it breaks free.
		tJapaneseSide = WW2Vichy.japaneseSide()
		tAlliedSide = WW2Vichy.alliedSide()
		if ePlayer == 0:
			tCounted = tJapaneseSide
		elif ePlayer == 1:
			tCounted = tAlliedSide
		elif ePlayer in tJapaneseSide or ePlayer in tAlliedSide:
			return 0
		else:
			tCounted = (ePlayer,)

		for x in tObjectivesList:
			if gc.getMap().plot(x[0],x[1]).getPlotCity().getOwner() in tCounted:
				iScore += 1

		return iScore

	def doHolyCity(self):
		return False

	def doHolyCityTech(self,argsList):
		eTeam = argsList[0]
		ePlayer = argsList[1]
		eTech = argsList[2]
		bFirst = argsList[3]
		return False

	def doGold(self,argsList):
		ePlayer = argsList[0]
		return False

	def doResearch(self,argsList):
		ePlayer = argsList[0]
		return False

	def doGoody(self,argsList):
		ePlayer = argsList[0]
		pPlot = argsList[1]
		pUnit = argsList[2]
		return False

	def doGrowth(self,argsList):
		pCity = argsList[0]
		return False

	def doProduction(self,argsList):
		pCity = argsList[0]
		return False

	def doCulture(self,argsList):
		pCity = argsList[0]
		return False

	def doPlotCulture(self,argsList):
		pCity = argsList[0]
		bUpdate = argsList[1]
		ePlayer = argsList[2]
		iCultureRate = argsList[3]
		return False

	def doReligion(self,argsList):
		pCity = argsList[0]
		return False

	def cannotSpreadReligion(self,argsList):
		iOwner, iUnitID, iReligion, iX, iY = argsList[0]
		return False

	def doGreatPeople(self,argsList):
		pCity = argsList[0]
		return False

	def doMeltdown(self,argsList):
		pCity = argsList[0]
		return False
	
	def doReviveActivePlayer(self,argsList):
		"allows you to perform an action after an AIAutoPlay"
		iPlayer = argsList[0]
		return False
	
	def doPillageGold(self, argsList):
		"controls the gold result of pillaging"
		pPlot = argsList[0]
		pUnit = argsList[1]
		
		iPillageGold = 0
		iPillageGold = CyGame().getSorenRandNum(gc.getImprovementInfo(pPlot.getImprovementType()).getPillageGold(), "Pillage Gold 1")
		iPillageGold += CyGame().getSorenRandNum(gc.getImprovementInfo(pPlot.getImprovementType()).getPillageGold(), "Pillage Gold 2")

		iPillageGold += (pUnit.getPillageChange() * iPillageGold) / 100
		
		return iPillageGold
	
	def doCityCaptureGold(self, argsList):
		"controls the gold result of capturing a city"
		
		pOldCity = argsList[0]
		
		iCaptureGold = 0
		
		iCaptureGold += gc.getDefineINT("BASE_CAPTURE_GOLD")
		iCaptureGold += (pOldCity.getPopulation() * gc.getDefineINT("CAPTURE_GOLD_PER_POPULATION"))
		iCaptureGold += CyGame().getSorenRandNum(gc.getDefineINT("CAPTURE_GOLD_RAND1"), "Capture Gold 1")
		iCaptureGold += CyGame().getSorenRandNum(gc.getDefineINT("CAPTURE_GOLD_RAND2"), "Capture Gold 2")

		if (gc.getDefineINT("CAPTURE_GOLD_MAX_TURNS") > 0):
			iCaptureGold *= cyIntRange((CyGame().getGameTurn() - pOldCity.getGameTurnAcquired()), 0, gc.getDefineINT("CAPTURE_GOLD_MAX_TURNS"))
			iCaptureGold /= gc.getDefineINT("CAPTURE_GOLD_MAX_TURNS")
		
		return iCaptureGold
	
	def citiesDestroyFeatures(self,argsList):
		iX, iY= argsList
		return True
		
	def canFoundCitiesOnWater(self,argsList):
		iX, iY= argsList
		return False
		
	def doCombat(self,argsList):
		pSelectionGroup, pDestPlot = argsList
		return False

	def getConscriptUnitType(self, argsList):
		iPlayer = argsList[0]
		iConscriptUnitType = -1 #return this with the value of the UNIT TYPE you want to be conscripted, -1 uses default system
		
		return iConscriptUnitType

	def getCityFoundValue(self, argsList):
		iPlayer, iPlotX, iPlotY = argsList
		iFoundValue = -1 # Any value besides -1 will be used
		
		return iFoundValue
		
	def canPickPlot(self, argsList):
		pPlot = argsList[0]
		return true
		
	def getUnitCostMod(self, argsList):
		iPlayer, iUnit = argsList
		iCostMod = -1 # Any value > 0 will be used
		
		return iCostMod

	def getBuildingCostMod(self, argsList):
		iPlayer, iCityID, iBuilding = argsList
		pPlayer = gc.getPlayer(iPlayer)
		pCity = pPlayer.getCity(iCityID)
		
		iCostMod = -1 # Any value > 0 will be used
		
		return iCostMod
		
	def canUpgradeAnywhere(self, argsList):
		pUnit = argsList
		
		bCanUpgradeAnywhere = 0
		
		return bCanUpgradeAnywhere
		
	def getWidgetHelp(self, argsList):
		eWidgetType, iData1, iData2, bOption = argsList
		# WWII in the Pacific+ (build 30): hover text of the tech screen's icons for DLL rules (WW2TechIcons.py)
		if eWidgetType == WidgetTypes.WIDGET_PYTHON:
			# build 36: and of the two names on the Axis / Allies bar (WW2ScoreBar.py)
			return WW2TechIcons.getHelp(iData1) or WW2ScoreBar.getHelp(iData1)
		
		return u""
		
	def getUpgradePriceOverride(self, argsList):
		iPlayer, iUnitID, iUnitTypeUpgrade = argsList
		
		return -1	# Any value 0 or above will be used
	
	def getExperienceNeeded(self, argsList):
		# use this function to set how much experience a unit needs
		iLevel, iOwner = argsList
		
		iExperienceNeeded = 0

		# regular epic game experience		
		iExperienceNeeded = iLevel * iLevel + 1

		iModifier = gc.getPlayer(iOwner).getLevelExperienceModifier()
		if (0 != iModifier):
			iExperienceNeeded += (iExperienceNeeded * iModifier + 99) / 100   # ROUND UP
			
		return iExperienceNeeded
		
