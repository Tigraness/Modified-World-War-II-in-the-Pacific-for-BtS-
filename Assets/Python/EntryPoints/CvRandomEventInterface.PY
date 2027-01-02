# Sid Meier's Civilization 4
# Copyright Firaxis Games 2005
#
# CvRandomEventInterface.py
#
# These functions are App Entry Points from C++
# WARNING: These function names should not be changed
# WARNING: These functions can not be placed into a class
#
# No other modules should import this
#
import CvUtil
import WW2Surrender # build 30: the harsher refusal of the Japanese Surrender event
import WW2Peace # build 34: America Sues for Peace, the Japanese Domination victory
import WW2Unrest # build 32: unhappiness that ends by itself (the Myitkyina quest)
import WW2Yamamoto # build 32: Admiral Yamamoto's death when his flagship is disbanded
import WW2Vichy # build 32: which side Vichy France counts for
import WW2Famine # build 36: the famines of Bengal and Vietnam
import WW2CityClaims # build 30: Forts and Radar Stations in a handed-over city's 21 tiles join its new owner
import WW2AirRoom # build 36: planes that a script gives or moves keep to the city's plane limit
from CvPythonExtensions import *

gc = CyGlobalContext()
localText = CyTranslator()


######## BLESSED SEA ###########

def ww2YamamotoDisbanded(argsList):
	'Called by the DLL (doWW2LeaderDisbanded) just before Yamamoto\'s flagship is disbanded.'
	WW2Yamamoto.disbanded(argsList[0], argsList[1])
	return 0

def getHelpBlessedSea1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	map = gc.getMap()
	iOurMinLandmass = (3 * gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers()) / 2
	
	szHelp = localText.getText("TXT_KEY_EVENT_BLESSED_SEA_HELP", (iOurMinLandmass, ))	

	return szHelp

def canTriggerBlessedSea(argsList):
	kTriggeredData = argsList[0]
	map = gc.getMap()
		
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	iMapMinLandmass = 2 * gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers()
	iOurMaxLandmass = gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers() / 2
	
	if (map.getNumLandAreas() < iMapMinLandmass):
		return false

	iOurLandmasses = 0
	for i in range(map.getIndexAfterLastArea()):
		area = map.getArea(i)
		if not area.isNone() and not area.isWater() and area.getCitiesPerPlayer(kTriggeredData.ePlayer) > 0:
			iOurLandmasses += 1
			
	if (iOurLandmasses > iOurMaxLandmass):
		return false

	player = gc.getPlayer(kTriggeredData.ePlayer)
	if player.getUnitClassCount(CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_GALLEY')) == 0:
		if player.getUnitClassCount(CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CARAVEL')) == 0:
			if player.getUnitClassCount(CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_GALLEON')) == 0:
				return false
			
	return true

def canTriggerBlessedSea2(argsList):

	kTriggeredData = argsList[0]
	map = gc.getMap()
	iOurMinLandmass = (3 * gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers()) / 2
	
	iOurLandmasses = 0
	for i in range(map.getIndexAfterLastArea()):
		area = map.getArea(i)
		if not area.isNone() and not area.isWater() and area.getCitiesPerPlayer(kTriggeredData.ePlayer) > 0:
			iOurLandmasses += 1
			
	if (iOurLandmasses < iOurMinLandmass):
		return false
	
	return true

def applyBlessedSea2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iBuilding = -1
	
	if (-1 != kTriggeredData.eReligion):
		for i in range(gc.getNumBuildingInfos()):
			if (gc.getBuildingInfo(i).getSpecialBuildingType() == CvUtil.findInfoTypeNum(gc.getSpecialBuildingInfo,gc.getNumSpecialBuildingInfos(),'SPECIALBUILDING_TEMPLE')):
				if (gc.getBuildingInfo(i).getReligionType() == kTriggeredData.eReligion):
					iBuilding = i
					break
		
		
	if (iBuilding == -1):
		return
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	(loopCity, iter) = player.firstCity(false)

	while(loopCity):

		if (loopCity.getPopulation() >= 5):
			if (loopCity.canConstruct(iBuilding, false, false, true)):
				loopCity.setNumRealBuilding(iBuilding, 1)
				
		(loopCity, iter) = player.nextCity(iter, false)
		

def canApplyBlessedSea2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iBuilding = -1
	
	if (-1 != kTriggeredData.eReligion):
		for i in range(gc.getNumBuildingInfos()):
			if (gc.getBuildingInfo(i).getSpecialBuildingType() == CvUtil.findInfoTypeNum(gc.getSpecialBuildingInfo,gc.getNumSpecialBuildingInfos(),'SPECIALBUILDING_TEMPLE')):
				if (gc.getBuildingInfo(i).getReligionType() == kTriggeredData.eReligion):
					iBuilding = i
					break
		
		
	if (iBuilding == -1):
		return false
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	(loopCity, iter) = player.firstCity(false)
	bFound = false

	while(loopCity):

		if (loopCity.getPopulation() >= 5):
			if (loopCity.canConstruct(iBuilding, false, false, true)):
				bFound = true
				break
				
		(loopCity, iter) = player.nextCity(iter, false)

	return bFound


######## HOLY MOUNTAIN ###########

def getHelpHolyMountain1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	map = gc.getMap()
	iMinPoints = 2 * gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers()
	
	iBuilding = -1
	iReligion = gc.getPlayer(kTriggeredData.ePlayer).getStateReligion()
	
	if (-1 != iReligion):
		for i in range(gc.getNumBuildingInfos()):
			if (gc.getBuildingInfo(i).getSpecialBuildingType() == CvUtil.findInfoTypeNum(gc.getSpecialBuildingInfo, gc.getNumSpecialBuildingInfos(), 'SPECIALBUILDING_CATHEDRAL')):
				if (gc.getBuildingInfo(i).getReligionType() == iReligion):
					iBuilding = i
					break


		szHelp = localText.getText("TXT_KEY_EVENT_HOLY_MOUNTAIN_HELP", ( gc.getBuildingInfo(iBuilding).getTextKey(), gc.getBuildingInfo(iBuilding).getTextKey(), iMinPoints))

	return szHelp

def canTriggerHolyMountain(argsList):
	kTriggeredData = argsList[0]
	map = gc.getMap()
	
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if (plot.getOwner() == -1):
		return true
	
	return false

def expireHolyMountain1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if (plot == None):
		return true
	
	if (plot.getOwner() != kTriggeredData.ePlayer and plot.getOwner() != -1):
		return true
		
	return false

def canTriggerHolyMountainDone(argsList):

	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	
	if (kOrigTriggeredData == None):
		return false
		
	plot = gc.getMap().plot(kOrigTriggeredData.iPlotX, kOrigTriggeredData.iPlotY)
	if (plot == None):
		return false
	
	if (plot.getOwner() != kTriggeredData.ePlayer):
		return false
	
	return true

def canTriggerHolyMountainRevealed(argsList):

	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	
	if (kOrigTriggeredData == None):
		return false

	iNumPoints = 0		
	
	for i in range(gc.getNumBuildingInfos()):
		if (gc.getBuildingInfo(i).getReligionType() == kOrigTriggeredData.eReligion):
			if (gc.getBuildingInfo(i).getSpecialBuildingType() == CvUtil.findInfoTypeNum(gc.getSpecialBuildingInfo,gc.getNumSpecialBuildingInfos(),'SPECIALBUILDING_CATHEDRAL')):
				iNumPoints += 4 * player.countNumBuildings(i)
			elif (gc.getBuildingInfo(i).getSpecialBuildingType() == CvUtil.findInfoTypeNum(gc.getSpecialBuildingInfo,gc.getNumSpecialBuildingInfos(),'SPECIALBUILDING_TEMPLE')):
				iNumPoints += player.countNumBuildings(i)
			elif (gc.getBuildingInfo(i).getSpecialBuildingType() == CvUtil.findInfoTypeNum(gc.getSpecialBuildingInfo,gc.getNumSpecialBuildingInfos(),'SPECIALBUILDING_MONASTERY')):
				iNumPoints += player.countNumBuildings(i)
				
	if (iNumPoints < 2 * gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()):
		return false

	plot = gc.getMap().plot(kOrigTriggeredData.iPlotX, kOrigTriggeredData.iPlotY)
	if (plot == None):
		return false
		
	plot.setRevealed(player.getTeam(), true, true, -1)

	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iPlotX = kOrigTriggeredData.iPlotX
	kActualTriggeredDataObject.iPlotY = kOrigTriggeredData.iPlotY
	
	return true

def doHolyMountainRevealed(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	if (kTriggeredData.ePlayer == gc.getGame().getActivePlayer()):
		CyCamera().JustLookAtPlot( CyMap().plot( kTriggeredData.iPlotX, kTriggeredData.iPlotY ) )

	return 1

######## MARATHON ###########

def canTriggerMarathon(argsList):	
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	team = gc.getTeam(player.getTeam())
	
	if (team.AI_getAtWarCounter(otherPlayer.getTeam()) == 1):
		(loopUnit, iter) = otherPlayer.firstUnit(false)
		while( loopUnit ):
			plot = loopUnit.plot()
			if (not plot.isNone()):
				if (plot.getOwner() == kTriggeredData.ePlayer):
					return true
			(loopUnit, iter) = otherPlayer.nextUnit(iter, false)

	return false

######## WEDDING FEUD ###########

def doWeddingFeud2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	(loopCity, iter) = player.firstCity(false)

	while(loopCity):
		if loopCity.isHasReligion(kTriggeredData.eReligion):
			loopCity.changeHappinessTimer(30)
		(loopCity, iter) = player.nextCity(iter, false)
		
	return 1

def getHelpWeddingFeud2(argsList):
	iEvent = argsList[0]
	event = gc.getEventInfo(iEvent)
	kTriggeredData = argsList[1]
	religion = gc.getReligionInfo(kTriggeredData.eReligion)

	szHelp = localText.getText("TXT_KEY_EVENT_WEDDING_FEUD_2_HELP", (gc.getDefineINT("TEMP_HAPPY"), 30, religion.getChar()))

	return szHelp

def canDoWeddingFeud3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if player.getGold() - 10 * player.getNumCities() < 0:
		return false
				
	return true


def doWeddingFeud3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	destPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	for iLoopPlayer in range(gc.getMAX_CIV_PLAYERS()):
		loopPlayer = gc.getPlayer(iLoopPlayer)
		if loopPlayer.isAlive() and loopPlayer.getStateReligion() == player.getStateReligion():
			loopPlayer.AI_changeAttitudeExtra(kTriggeredData.ePlayer, 1)
			player.AI_changeAttitudeExtra(iLoopPlayer, 1)

	if gc.getTeam(destPlayer.getTeam()).canDeclareWar(player.getTeam()):			
		if destPlayer.isHuman():
			# this works only because it's a single-player only event
			popupInfo = CyPopupInfo()
			popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_PYTHON)
			popupInfo.setText(localText.getText("TXT_KEY_EVENT_WEDDING_FEUD_OTHER_3", (gc.getReligionInfo(kTriggeredData.eReligion).getAdjectiveKey(), player.getCivilizationShortDescriptionKey())))
			popupInfo.setData1(kTriggeredData.eOtherPlayer)
			popupInfo.setData2(kTriggeredData.ePlayer)
			popupInfo.setPythonModule("CvRandomEventInterface")
			popupInfo.setOnClickedPythonCallback("weddingFeud3Callback")
			popupInfo.addPythonButton(localText.getText("TXT_KEY_POPUP_YES", ()), "")
			popupInfo.addPythonButton(localText.getText("TXT_KEY_POPUP_NO", ()), "")
			popupInfo.addPopup(kTriggeredData.eOtherPlayer)
		else:
			gc.getTeam(destPlayer.getTeam()).declareWar(player.getTeam(), false, WarPlanTypes.WARPLAN_LIMITED)
			
	return 1


def weddingFeud3Callback(argsList):
	iButton = argsList[0]
	iData1 = argsList[1]
	iData2 = argsList[2]
	iData3 = argsList[3]
	szText = argsList[4]
	bOption1 = argsList[5]
	bOption2 = argsList[6]
	
	if iButton == 0:
		destPlayer = gc.getPlayer(iData1)
		player = gc.getPlayer(iData2)
		gc.getTeam(destPlayer.getTeam()).declareWar(player.getTeam(), false, WarPlanTypes.WARPLAN_LIMITED)
	
	return 0

def getHelpWeddingFeud3(argsList):
	iEvent = argsList[0]
	event = gc.getEventInfo(iEvent)
	kTriggeredData = argsList[1]
	religion = gc.getReligionInfo(kTriggeredData.eReligion)

	szHelp = localText.getText("TXT_KEY_EVENT_WEDDING_FEUD_3_HELP", (1, religion.getChar()))

	return szHelp

######## SPICY ###########

def canTriggerSpicy(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iSpice = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_SPICES')
	iHappyBonuses = 0
	bSpices = false
	for i in range(gc.getNumBonusInfos()):
		bonus = gc.getBonusInfo(i)
		iNum = player.getNumAvailableBonuses(i)
		if iNum > 0 :
			if bonus.getHappiness() > 0:
				iHappyBonuses += 1
				if iHappyBonuses > 4:
					return false
			if i == iSpice:
				return false

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if not plot.canHaveBonus(iSpice, false):
		return false
	
	return true

def doSpicy2(argsList):
#	need this because plantations are notmally not allowed unless there are already spices
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	if not plot.isNone():
		plot.setImprovementType(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_PLANTATION'))
	
	return 1

def getHelpSpicy2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iPlantation = CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_PLANTATION')
	szHelp = localText.getText("TXT_KEY_EVENT_IMPROVEMENT_GROWTH", ( gc.getImprovementInfo(iPlantation).getTextKey(), ))

	return szHelp

######## BABY BOOM ###########

def canTriggerBabyBoom(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	team = gc.getTeam(player.getTeam())

	if team.getAtWarCount(true) > 0:
		return false

	for iLoopTeam in range(gc.getMAX_CIV_TEAMS()):
		if iLoopTeam != player.getTeam():
			if team.AI_getAtPeaceCounter(iLoopTeam) == 1:
				return true

	return false

######## BARD TALE ###########

def applyBardTale3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	player.changeGold(-10 * player.getNumCities())
	
def canApplyBardTale3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if player.getGold() - 10 * player.getNumCities() < 0:
		return false
		
	return true
	

def getHelpBardTale3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	szHelp = localText.getText("TXT_KEY_EVENT_GOLD_LOST", (10 * player.getNumCities(), ))	

	return szHelp

######## LOOTERS ###########

def getHelpLooters3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	city = otherPlayer.getCity(kTriggeredData.iOtherPlayerCityId)

	szHelp = localText.getText("TXT_KEY_EVENT_LOOTERS_3_HELP", (1, 2, city.getNameKey()))

	return szHelp

def canApplyLooters3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	city = otherPlayer.getCity(kTriggeredData.iOtherPlayerCityId)

	iNumBuildings = 0	
	for iBuilding in range(gc.getNumBuildingInfos()):
		if (city.getNumRealBuilding(iBuilding) > 0 and gc.getBuildingInfo(iBuilding).getProductionCost() <= 100 and gc.getBuildingInfo(iBuilding).getProductionCost() > 0  and not isLimitedWonderClass(gc.getBuildingInfo(iBuilding).getBuildingClassType())):
			iNumBuildings += 1
		
	return (iNumBuildings > 0)
	

def applyLooters3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	city = otherPlayer.getCity(kTriggeredData.iOtherPlayerCityId)
	
	iNumBuildings = gc.getGame().getSorenRandNum(2, "Looters event number of buildings destroyed")
	iNumBuildingsDestroyed = 0

	listBuildings = []	
	for iBuilding in range(gc.getNumBuildingInfos()):
		if (city.getNumRealBuilding(iBuilding) > 0 and gc.getBuildingInfo(iBuilding).getProductionCost() <= 100 and gc.getBuildingInfo(iBuilding).getProductionCost() > 0  and not isLimitedWonderClass(gc.getBuildingInfo(iBuilding).getBuildingClassType())):
			listBuildings.append(iBuilding)

	for i in range(iNumBuildings+1):
		if len(listBuildings) > 0:
			iBuilding = listBuildings[gc.getGame().getSorenRandNum(len(listBuildings), "Looters event building destroyed")]
			szBuffer = localText.getText("TXT_KEY_EVENT_CITY_IMPROVEMENT_DESTROYED", (gc.getBuildingInfo(iBuilding).getTextKey(), ))
			CyInterface().addMessage(kTriggeredData.eOtherPlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getBuildingInfo(iBuilding).getButton(), gc.getInfoTypeForString("COLOR_RED"), city.getX(), city.getY(), true, true)
			city.setNumRealBuilding(iBuilding, 0)
			iNumBuildingsDestroyed += 1
			listBuildings.remove(iBuilding)
				
	if iNumBuildingsDestroyed > 0:
		szBuffer = localText.getText("TXT_KEY_EVENT_NUM_BUILDINGS_DESTROYED", (iNumBuildingsDestroyed, gc.getPlayer(kTriggeredData.eOtherPlayer).getCivilizationAdjectiveKey(), city.getNameKey()))
		CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", InterfaceMessageTypes.MESSAGE_TYPE_INFO, None, gc.getInfoTypeForString("COLOR_WHITE"), -1, -1, true, true)

######## BROTHERS IN NEED ###########

def canTriggerBrothersInNeed(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	
	if not player.canTradeNetworkWith(kTriggeredData.eOtherPlayer):
		return false
	
	listResources = []
	listResources.append(CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_COPPER'))
	listResources.append(CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_IRON'))
	listResources.append(CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_HORSE'))
	listResources.append(CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_IVORY'))
	listResources.append(CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_OIL'))
	listResources.append(CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_URANIUM'))

	bFound = false
	for iResource in listResources: 
		if (player.getNumTradeableBonuses(iResource) > 1 and otherPlayer.getNumAvailableBonuses(iResource) <= 0):
			bFound = true
			break
		
	if not bFound:
		return false
		
	for iTeam in range(gc.getMAX_CIV_TEAMS()):
		if iTeam != player.getTeam() and iTeam != otherPlayer.getTeam() and gc.getTeam(iTeam).isAlive():
			if gc.getTeam(iTeam).isAtWar(otherPlayer.getTeam()) and not gc.getTeam(iTeam).isAtWar(player.getTeam()):
				return true
			
	return false
	
def canDoBrothersInNeed1(argsList):
	kTriggeredData = argsList[1]
	newArgs = (kTriggeredData, )
	
	return canTriggerBrothersInNeed(newArgs)
	
######## HURRICANE ###########

def canTriggerHurricaneCity(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iCity = argsList[2]
	
	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)
	
	if city.isNone():
		return false
		
	if not city.isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN()):
		return false
		
	if city.plot().getLatitude() <= 0:
		return false
		
	if city.getPopulation() < 2:
		return false
		
	return true

def canApplyHurricane1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)
	
	listBuildings = []	
	for iBuilding in range(gc.getNumBuildingInfos()):
		if (city.getNumRealBuilding(iBuilding) > 0 and gc.getBuildingInfo(iBuilding).getProductionCost() > 0 and not isLimitedWonderClass(gc.getBuildingInfo(iBuilding).getBuildingClassType())):
			listBuildings.append(iBuilding)
			
	return (len(listBuildings) > 0)

def canApplyHurricane2(argsList):			
	return (not canApplyHurricane1(argsList))

		
def applyHurricane1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)
	
	listCheapBuildings = []	
	listExpensiveBuildings = []	
	for iBuilding in range(gc.getNumBuildingInfos()):
		if (city.getNumRealBuilding(iBuilding) > 0 and gc.getBuildingInfo(iBuilding).getProductionCost() <= 100 and gc.getBuildingInfo(iBuilding).getProductionCost() > 0 and not isLimitedWonderClass(gc.getBuildingInfo(iBuilding).getBuildingClassType())):
			listCheapBuildings.append(iBuilding)
		if (city.getNumRealBuilding(iBuilding) > 0 and gc.getBuildingInfo(iBuilding).getProductionCost() > 100 and gc.getBuildingInfo(iBuilding).getProductionCost() > 0 and not isLimitedWonderClass(gc.getBuildingInfo(iBuilding).getBuildingClassType())):
			listExpensiveBuildings.append(iBuilding)

	if len(listCheapBuildings) > 0:
		iBuilding = listCheapBuildings[gc.getGame().getSorenRandNum(len(listCheapBuildings), "Hurricane event cheap building destroyed")]
		szBuffer = localText.getText("TXT_KEY_EVENT_CITY_IMPROVEMENT_DESTROYED", (gc.getBuildingInfo(iBuilding).getTextKey(), ))
		CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getBuildingInfo(iBuilding).getButton(), gc.getInfoTypeForString("COLOR_RED"), city.getX(), city.getY(), true, true)
		city.setNumRealBuilding(iBuilding, 0)

	if len(listExpensiveBuildings) > 0:
		iBuilding = listExpensiveBuildings[gc.getGame().getSorenRandNum(len(listExpensiveBuildings), "Hurricane event expensive building destroyed")]
		szBuffer = localText.getText("TXT_KEY_EVENT_CITY_IMPROVEMENT_DESTROYED", (gc.getBuildingInfo(iBuilding).getTextKey(), ))
		CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getBuildingInfo(iBuilding).getButton(), gc.getInfoTypeForString("COLOR_RED"), city.getX(), city.getY(), true, true)
		city.setNumRealBuilding(iBuilding, 0)

		
######## CYCLONE ###########

def canTriggerCycloneCity(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iCity = argsList[2]
	
	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)
	
	if city.isNone():
		return false
		
	if not city.isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN()):
		return false
		
	if city.plot().getLatitude() >= 0:
		return false
		
	return true

######## TSUNAMI ###########

def canTriggerTsunamiCity(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iCity = argsList[2]
	
	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)
	
	if city.isNone():
		return false
		
	if not city.isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN()):
		return false
				
	return true

def canApplyTsunami1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)
	
	return (city.getPopulation() < 6)

def canApplyTsunami2(argsList):			
	return (not canApplyTsunami1(argsList))

		
def applyTsunami1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)
	
	city.kill()
	
def applyTsunami2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)
	
	listBuildings = []	
	for iBuilding in range(gc.getNumBuildingInfos()):
		if (city.getNumRealBuilding(iBuilding) > 0 and gc.getBuildingInfo(iBuilding).getProductionCost() > 0  and not isLimitedWonderClass(gc.getBuildingInfo(iBuilding).getBuildingClassType())):
			listBuildings.append(iBuilding)

	for i in range(5):
		if len(listBuildings) > 0:
			iBuilding = listBuildings[gc.getGame().getSorenRandNum(len(listBuildings), "Tsunami event building destroyed")]
			szBuffer = localText.getText("TXT_KEY_EVENT_CITY_IMPROVEMENT_DESTROYED", (gc.getBuildingInfo(iBuilding).getTextKey(), ))
			CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getBuildingInfo(iBuilding).getButton(), gc.getInfoTypeForString("COLOR_RED"), city.getX(), city.getY(), true, true)
			city.setNumRealBuilding(iBuilding, 0)
			listBuildings.remove(iBuilding)
					

def getHelpTsunami2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)

	szHelp = localText.getText("TXT_KEY_EVENT_TSUNAMI_2_HELP", (5, city.getNameKey()))

	return szHelp

		
######## MONSOON ###########

def canTriggerMonsoonCity(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iCity = argsList[2]
	
	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)
	
	if city.isNone():
		return false
		
	if city.isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN()):
		return false
		
	iJungleType = CvUtil.findInfoTypeNum(gc.getFeatureInfo, gc.getNumFeatureInfos(),'FEATURE_JUNGLE')
		
	for iDX in range(-3, 4):
		for iDY in range(-3, 4):
			pLoopPlot = plotXY(city.getX(), city.getY(), iDX, iDY)
			if not pLoopPlot.isNone() and pLoopPlot.getFeatureType() == iJungleType:
				return true
				
	return false

######## VOLCANO ###########

def getHelpVolcano1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_VOLCANO_1_HELP", ())

	return szHelp

def canApplyVolcano1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iNumImprovements = 0
	for iDX in range(-1, 2):
		for iDY in range(-1, 2):
			loopPlot = plotXY(kTriggeredData.iPlotX, kTriggeredData.iPlotY, iDX, iDY)
			if not loopPlot.isNone():
				if (iDX != 0 or iDY != 0):
					if loopPlot.getImprovementType() != -1:
						iNumImprovements += 1

	return (iNumImprovements > 0)

def applyVolcano1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	listPlots = []
	for iDX in range(-1, 2):
		for iDY in range(-1, 2):
			loopPlot = plotXY(kTriggeredData.iPlotX, kTriggeredData.iPlotY, iDX, iDY)
			if not loopPlot.isNone():
				if (iDX != 0 or iDY != 0):
					if loopPlot.getImprovementType() != -1:
						listPlots.append(loopPlot)
					
	listRuins = []
	listRuins.append(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_COTTAGE'))
	listRuins.append(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_HAMLET'))
	listRuins.append(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_VILLAGE'))
	listRuins.append(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_TOWN'))
	
	iRuins = CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_CITY_RUINS')

	for i in range(3):
		if len(listPlots) > 0:
			plot = listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Volcano event improvement destroyed")]
			iImprovement = plot.getImprovementType()
			szBuffer = localText.getText("TXT_KEY_EVENT_CITY_IMPROVEMENT_DESTROYED", (gc.getImprovementInfo(iImprovement).getTextKey(), ))
			CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getImprovementInfo(iImprovement).getButton(), gc.getInfoTypeForString("COLOR_RED"), plot.getX(), plot.getY(), true, true)
			if iImprovement in listRuins:
				plot.setImprovementType(iRuins)
			else:
				plot.setImprovementType(-1)
			listPlots.remove(plot)
			
			if i == 1 and gc.getGame().getSorenRandNum(100, "Volcano event num improvements destroyed") < 50:
				break

######## DUSTBOWL ###########

def canTriggerDustbowlCont(argsList):
	kTriggeredData = argsList[0]

	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	
	if (kOrigTriggeredData == None):
		return false

	iFarmType = CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_FARM')
	iPlainsType = CvUtil.findInfoTypeNum(gc.getTerrainInfo,gc.getNumTerrainInfos(),'TERRAIN_PLAINS')
	
	map = gc.getMap()
	iBestValue = map.getGridWidth() + map.getGridHeight()
	bestPlot = None
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == kTriggeredData.ePlayer and plot.getImprovementType() == iFarmType and plot.getTerrainType() == iPlainsType):
			iValue = plotDistance(kOrigTriggeredData.iPlotX, kOrigTriggeredData.iPlotY, plot.getX(), plot.getY())
			if iValue < iBestValue:
				iBestValue = iValue
				bestPlot = plot
				
	if bestPlot != None:
		kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
		kActualTriggeredDataObject.iPlotX = bestPlot.getX()
		kActualTriggeredDataObject.iPlotY = bestPlot.getY()
	else:
		player.resetEventOccured(trigger.getPrereqEvent(0))
		return false
		
	return true

def getHelpDustBowl2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_DUSTBOWL_2_HELP", ())

	return szHelp

######## SALTPETER ###########

def getSaltpeterNumExtraPlots():
	map = gc.getMap()	
	if map.getWorldSize() <= 1:
		return 1
	elif map.getWorldSize() <= 3:
		return 2
	elif map.getWorldSize() <= 4:
		return 3
	else:
		return 4

def getHelpSaltpeter(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_SALTPETER_HELP", (getSaltpeterNumExtraPlots(), ))

	return szHelp

def canApplySaltpeter(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	map = gc.getMap()
	
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if (plot == None):
		return false
		
	iForest = CvUtil.findInfoTypeNum(gc.getFeatureInfo,gc.getNumFeatureInfos(),'FEATURE_FOREST')
	
	iNumPlots = 0
	for i in range(map.numPlots()):
		loopPlot = map.plotByIndex(i)
		if (loopPlot.getOwner() == kTriggeredData.ePlayer and loopPlot.getFeatureType() == iForest and loopPlot.isHills()):
			iDistance = plotDistance(kTriggeredData.iPlotX, kTriggeredData.iPlotY, loopPlot.getX(), loopPlot.getY())
			if iDistance > 0:
				iNumPlots += 1
	
	return (iNumPlots >= getSaltpeterNumExtraPlots())

def applySaltpeter(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	map = gc.getMap()
	
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if (plot == None):
		return
		
	iForest = CvUtil.findInfoTypeNum(gc.getFeatureInfo,gc.getNumFeatureInfos(),'FEATURE_FOREST')
	
	listPlots = []
	for i in range(map.numPlots()):
		loopPlot = map.plotByIndex(i)
		if (loopPlot.getOwner() == kTriggeredData.ePlayer and loopPlot.getFeatureType() == iForest and loopPlot.isHills()):
			iDistance = plotDistance(kTriggeredData.iPlotX, kTriggeredData.iPlotY, loopPlot.getX(), loopPlot.getY())
			if iDistance > 0:
				listPlots.append((iDistance, loopPlot))

	listPlots.sort()
	
	iCount = getSaltpeterNumExtraPlots()
	for loopPlot in listPlots:
		if iCount == 0:
			break
		iCount -= 1
		gc.getGame().setPlotExtraYield(loopPlot[1].getX(), loopPlot[1].getY(), YieldTypes.YIELD_COMMERCE, 1)
		CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_EVENT_SALTPETER_DISCOVERED", ()), "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, None, gc.getInfoTypeForString("COLOR_WHITE"), loopPlot[1].getX(), loopPlot[1].getY(), true, true)

######## GREAT DEPRESSION ###########

def applyGreatDepression(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	corporation = gc.getCorporationInfo(kTriggeredData.eCorporation)
	
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			loopPlayer.changeGold(-loopPlayer.getGold()/4)	
			
			if iPlayer != kTriggeredData.ePlayer:
				szText = localText.getText("TXT_KEY_EVENTTRIGGER_GREAT_DEPRESSION", (player.getCivilizationAdjectiveKey(), u"", u"", u"", u"", corporation.getTextKey()))
				szText += u"\n\n" + localText.getText("TXT_KEY_EVENT_GREAT_DEPRESSION_HELP", (25, ))
				popupInfo = CyPopupInfo()
				popupInfo.setText(szText)
				popupInfo.addPopup(iPlayer)
			
	
def getHelpGreatDepression(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_GREAT_DEPRESSION_HELP", (25, ))	

	return szHelp
	
######## CHAMPION ###########

def canTriggerChampion(argsList):	
	kTriggeredData = argsList[0]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	team = gc.getTeam(player.getTeam())

	if team.getAtWarCount(true) > 0:
		return false
				
	return true
	
def canTriggerChampionUnit(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iUnit = argsList[2]
	
	player = gc.getPlayer(ePlayer)
	unit = player.getUnit(iUnit)
	
	if unit.isNone():
		return false
		
	if unit.getDamage() > 0:
		return false
		
	if unit.getExperience() < 3:
		return false

	iLeadership = CvUtil.findInfoTypeNum(gc.getPromotionInfo,gc.getNumPromotionInfos(),'PROMOTION_LEADERSHIP')
	if unit.isHasPromotion(iLeadership):
		return false

	return true
	
def applyChampion(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	player = gc.getPlayer(kTriggeredData.ePlayer)
	unit = player.getUnit(kTriggeredData.iUnitId)
	
	iLeadership = CvUtil.findInfoTypeNum(gc.getPromotionInfo,gc.getNumPromotionInfos(),'PROMOTION_LEADERSHIP')
	
	unit.setHasPromotion(iLeadership, true)
	
def getHelpChampion(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	unit = player.getUnit(kTriggeredData.iUnitId)
	
	iLeadership = CvUtil.findInfoTypeNum(gc.getPromotionInfo,gc.getNumPromotionInfos(),'PROMOTION_LEADERSHIP')

	szHelp = localText.getText("TXT_KEY_EVENT_CHAMPION_HELP", (unit.getNameKey(), gc.getPromotionInfo(iLeadership).getTextKey()))	

	return szHelp
	
######## ELECTRIC COMPANY ###########

def canTriggerElectricCompany(argsList):	
	kTriggeredData = argsList[0]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	player = gc.getPlayer(kTriggeredData.ePlayer)

	(loopCity, iter) = player.firstCity(false)

	while(loopCity):

		if (loopCity.angryPopulation(0) > 0):
			return false
				
		(loopCity, iter) = player.nextCity(iter, false)
						
	return true
	
######## GOLD RUSH ###########

def canTriggerGoldRush(argsList):	
	kTriggeredData = argsList[0]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iIndustrial = CvUtil.findInfoTypeNum(gc.getEraInfo,gc.getNumEraInfos(),'ERA_INDUSTRIAL')
	
	if player.getCurrentEra() != iIndustrial:
		return false
	
						
	return true
	
######## INFLUENZA ###########

def canTriggerInfluenza(argsList):	
	kTriggeredData = argsList[0]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	team = gc.getTeam(player.getTeam())
	
	iIndustrial = CvUtil.findInfoTypeNum(gc.getEraInfo,gc.getNumEraInfos(),'ERA_INDUSTRIAL')
	
	if player.getCurrentEra() <= iIndustrial:
		return false
	
	iMedicine = CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MEDICINE')
	
	if team.isHasTech(iMedicine):
		return false
						
	return true
	
def applyInfluenza2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	player = gc.getPlayer(kTriggeredData.ePlayer)
	eventCity = player.getCity(kTriggeredData.iCityId)

	iNumCities = 2 + gc.getGame().getSorenRandNum(3, "Influenza event number of cities")

	listCities = []	
	(loopCity, iter) = player.firstCity(false)
	while(loopCity):
		if loopCity.getPopulation() > 2:
			iDistance = plotDistance(eventCity.getX(), eventCity.getY(), loopCity.getX(), loopCity.getY())
			if iDistance > 0:
				listCities.append((iDistance, loopCity))
		(loopCity, iter) = player.nextCity(iter, false)
		
	listCities.sort()
	
	if iNumCities > len(listCities): 
		iNumCities = len(listCities)
				
	for i in range(iNumCities):
		(iDist, loopCity) = listCities[i]
		loopCity.changePopulation(-2)
		szBuffer = localText.getText("TXT_KEY_EVENT_INFLUENZA_HIT_CITY", (loopCity.getNameKey(), ))
		CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGE", InterfaceMessageTypes.MESSAGE_TYPE_INFO, None, gc.getInfoTypeForString("COLOR_RED"), loopCity.getX(), loopCity.getY(), true, true)
				

def getHelpInfluenza2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_INFLUENZA_HELP_2", (2, ))	

	return szHelp

######## SOLO FLIGHT ###########


def canTriggerSoloFlight(argsList):	
	kTriggeredData = argsList[0]

	map = gc.getMap()	
	if map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_DUEL'):
		iMinLandmass  = 3
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_TINY'):
		iMinLandmass  = 4
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_SMALL'):
		iMinLandmass  = 6
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_STANDARD'):
		iMinLandmass  = 8
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_LARGE'):
		iMinLandmass  = 10
	else:
		iMinLandmass  = 12
	
	if (map.getNumLandAreas() < iMinLandmass):
		return false
		
	if gc.getGame().isGameMultiPlayer():
		return false
	
	return true

def getHelpSoloFlight(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_SOLO_FLIGHT_HELP_1", (1, ))	

	return szHelp

def applySoloFlight(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive() and iPlayer != kTriggeredData.ePlayer:
			loopTeam = gc.getTeam(loopPlayer.getTeam())
			if loopTeam.isHasMet(gc.getPlayer(kTriggeredData.ePlayer).getTeam()):
				loopPlayer.AI_changeAttitudeExtra(kTriggeredData.ePlayer, 1)
						

######## ANTELOPE ###########

def canTriggerAntelope(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iDeer = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_DEER')
	iHappyBonuses = 0
	bDeer = false
	for i in range(gc.getNumBonusInfos()):
		bonus = gc.getBonusInfo(i)
		iNum = player.getNumAvailableBonuses(i)
		if iNum > 0 :
			if bonus.getHappiness() > 0:
				iHappyBonuses += 1
				if iHappyBonuses > 5:
					return false
			if i == iDeer:
				return false	

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if not plot.canHaveBonus(iDeer, false):
		return false
				
	return true

def doAntelope2(argsList):
#	Need this because camps are not normally allowed unless there is already deer.
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	if not plot.isNone():
		plot.setImprovementType(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_CAMP'))
	
	return 1

def getHelpAntelope2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iCamp = CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_CAMP')
	szHelp = localText.getText("TXT_KEY_EVENT_IMPROVEMENT_GROWTH", ( gc.getImprovementInfo(iCamp).getTextKey(), ))

	return szHelp

######## WHALEOFATHING ###########

def canTriggerWhaleOfAThing(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iWhale = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_WHALE')
	iHappyBonuses = 0
	bWhale = false
	for i in range(gc.getNumBonusInfos()):
		bonus = gc.getBonusInfo(i)
		iNum = player.getNumAvailableBonuses(i)
		if iNum > 0 :
			if bonus.getHappiness() > 0:
				iHappyBonuses += 1
				if iHappyBonuses > 5:
					return false
			if i == iWhale:
				return false

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if not plot.canHaveBonus(iWhale, false):
		return false
		
	return true


######## HIYOSILVER ###########

def canTriggerHiyoSilver(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iSilver = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_SILVER')
	iHappyBonuses = 0
	bSilver = false
	for i in range(gc.getNumBonusInfos()):
		bonus = gc.getBonusInfo(i)
		iNum = player.getNumAvailableBonuses(i)
		if iNum > 0 :
			if bonus.getHappiness() > 0:
				iHappyBonuses += 1
				if iHappyBonuses > 5:
					return false
			if i == iSilver:
				return false

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if not plot.canHaveBonus(iSilver, false):
		return false
				
	return true

######## WININGMONKS ###########

def canTriggerWiningMonks(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if player.getNumAvailableBonuses(CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_WINE')) > 0:
		return false
				
	return true


def doWiningMonks2(argsList):
#	Need this because wineries are not normally allowed unless there is already wine.
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	if not plot.isNone():
		plot.setImprovementType(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_WINERY'))
	
	return 1

def getHelpWiningMonks2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iImp = CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_WINERY')
	szHelp = localText.getText("TXT_KEY_EVENT_IMPROVEMENT_GROWTH", ( gc.getImprovementInfo(iImp).getTextKey(), ))

	return szHelp


######## INDEPENDENTFILMS ###########

def canTriggerIndependentFilms(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	for i in range(gc.getNumBuildingInfos()):
		if gc.getBuildingInfo(i).getFreeBonus() == CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_MOVIES'):
			if player.countNumBuildings(i) > 0:
				return false
				
	return true

def doIndependentFilms(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)

	iBonus = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_MOVIES')

	city.changeFreeBonus(iBonus, 1)
	
	return 1

def getHelpIndependentFilms(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)

	iBonus = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_MOVIES')
	
	szHelp = localText.getText("TXT_KEY_EVENT_INDEPENDENTFILMS_HELP_1", ( 1, gc.getBonusInfo(iBonus).getChar(), city.getNameKey()))

	return szHelp

######## ANCIENT OLYMPICS ###########

def canTriggerAncientOlympics(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	stateReligion = player.getStateReligion()
	
	if stateReligion == CvUtil.findInfoTypeNum(gc.getReligionInfo,gc.getNumReligionInfos(),'RELIGION_JUDAISM'):
		return false

	if stateReligion == CvUtil.findInfoTypeNum(gc.getReligionInfo,gc.getNumReligionInfos(),'RELIGION_CHRISTIANITY'):
		return false

	if stateReligion == CvUtil.findInfoTypeNum(gc.getReligionInfo,gc.getNumReligionInfos(),'RELIGION_ISLAM'):
		return false

	return true

def doAncientOlympics2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	map = gc.getMap()

	for j in range(gc.getMAX_CIV_PLAYERS()):
		loopPlayer = gc.getPlayer(j)
		if j != kTriggeredData.ePlayer and loopPlayer.isAlive() and not loopPlayer.isMinorCiv():

			for i in range(map.numPlots()):
				plot = map.plotByIndex(i)
				if not plot.isWater() and plot.getOwner() == kTriggeredData.ePlayer and plot.isAdjacentPlayer(j, true):
					loopPlayer.AI_changeMemoryCount(kTriggeredData.ePlayer, MemoryTypes.MEMORY_EVENT_GOOD_TO_US, 1)
					break
		
	return 1

def getHelpAncientOlympics2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	szHelp = localText.getText("TXT_KEY_EVENT_ANCIENTOLYMPICS_HELP_2", ( 1, ))

	return szHelp


######## MODERN OLYMPICS ###########

def canTriggerModernOlympics(argsList):

	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	
	if (kOrigTriggeredData == None):
		return false

	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iCityId = kOrigTriggeredData.iCityId
	kActualTriggeredDataObject.iPlotX = kOrigTriggeredData.iPlotX
	kActualTriggeredDataObject.iPlotY = kOrigTriggeredData.iPlotY
	
	return true

def getHelpModernOlympics(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_SOLO_FLIGHT_HELP_1", (1, ))	

	return szHelp

def applyModernOlympics(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive() and iPlayer != kTriggeredData.ePlayer:
			loopTeam = gc.getTeam(loopPlayer.getTeam())
			if loopTeam.isHasMet(gc.getPlayer(kTriggeredData.ePlayer).getTeam()):
				loopPlayer.AI_changeAttitudeExtra(kTriggeredData.ePlayer, 1)
						

######## INTERSTATE ###########

def canTriggerInterstate(argsList):

	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if not player.isCivic(CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_EMANCIPATION')):
		return false
	
	return true

def getHelpInterstate(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_UNIT_MOVEMENT", (1, gc.getRouteInfo(CvUtil.findInfoTypeNum(gc.getRouteInfo,gc.getNumRouteInfos(),'ROUTE_ROAD')).getTextKey()))	

	return szHelp

def applyInterstate(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	team = gc.getTeam(player.getTeam())
	
	iRoad = CvUtil.findInfoTypeNum(gc.getRouteInfo,gc.getNumRouteInfos(),'ROUTE_ROAD')
						
	team.changeRouteChange(iRoad, -5)
	
######## EARTH DAY ###########

def getHelpEarthDay2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_EARTHDAY_HELP_2", ())	

	return szHelp

def canApplyEarthDay2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iCivic = CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_ENVIRONMENTALISM')
	
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive() and iPlayer != kTriggeredData.ePlayer and not loopPlayer.isHuman():
			loopTeam = gc.getTeam(loopPlayer.getTeam())
			if loopTeam.isHasMet(gc.getPlayer(kTriggeredData.ePlayer).getTeam()):
				tradeData = TradeData()
				tradeData.ItemType = TradeableItems.TRADE_CIVIC
				tradeData.iData = iCivic
				if loopPlayer.canTradeItem(kTriggeredData.ePlayer, tradeData, False):
					if (loopPlayer.getTradeDenial(kTriggeredData.ePlayer, tradeData) == DenialTypes.NO_DENIAL):
						return true
	return false
	
		
def applyEarthDay2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iCivic = CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_ENVIRONMENTALISM')
	iCivicOption = CvUtil.findInfoTypeNum(gc.getCivicOptionInfo,gc.getNumCivicOptionInfos(),'CIVICOPTION_ECONOMY')
	
	listPlayers = []
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive() and iPlayer != kTriggeredData.ePlayer and not loopPlayer.isHuman():
			loopTeam = gc.getTeam(loopPlayer.getTeam())
			if loopTeam.isHasMet(gc.getPlayer(kTriggeredData.ePlayer).getTeam()):
				tradeData = TradeData()
				tradeData.ItemType = TradeableItems.TRADE_CIVIC
				tradeData.iData = iCivic
				if loopPlayer.canTradeItem(kTriggeredData.ePlayer, tradeData, False):
					if (loopPlayer.getTradeDenial(kTriggeredData.ePlayer, tradeData) == DenialTypes.NO_DENIAL):
						listPlayers.append((-loopPlayer.AI_civicValue(iCivic), iPlayer))
						
	listPlayers.sort()	
	
	if len(listPlayers) > 3:
		listPlayers = listPlayers[:2]
	
	for (iValue, iPlayer) in listPlayers:
		gc.getPlayer(iPlayer).setCivics(iCivicOption, iCivic)
		
######## FREEDOM CONCERT ###########

def getHelpFreedomConcert2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_FREEDOMCONCERT_HELP_2", ())	

	return szHelp

def canApplyFreedomConcert2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	eventCity = player.getCity(kTriggeredData.iCityId)
	
	for iReligion in range(gc.getNumReligionInfos()):
		if eventCity.isHasReligion(iReligion):		
			(loopCity, iter) = player.firstCity(false)
			while(loopCity):
				if not loopCity.isHasReligion(iReligion):
					for jReligion in range(gc.getNumReligionInfos()):
						if loopCity.isHasReligion(jReligion):
							return true
				(loopCity, iter) = player.nextCity(iter, false)

	return false
		
def applyFreedomConcert2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	eventCity = player.getCity(kTriggeredData.iCityId)
	
	for iReligion in range(gc.getNumReligionInfos()):
		if eventCity.isHasReligion(iReligion):
		
			bestCity = None
			iBestDistance = 0
			(loopCity, iter) = player.firstCity(false)
			while(loopCity):
				if not loopCity.isHasReligion(iReligion):
					bValid = false
					for jReligion in range(gc.getNumReligionInfos()):
						if loopCity.isHasReligion(jReligion):
							bValid = true
							break
					
					if bValid:				
						iDistance = plotDistance(eventCity.getX(), eventCity.getY(), loopCity.getX(), loopCity.getY())
						
						if iDistance < iBestDistance or bestCity == None:
							bestCity = loopCity
							iBestDistance = iDistance
						
				(loopCity, iter) = player.nextCity(iter, false)
				

			if bestCity != None:									
				bestCity.setHasReligion(iReligion, true, true, true)

######## HEROIC_GESTURE ###########

def canTriggerHeroicGesture(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	destPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)

	if not gc.getTeam(destPlayer.getTeam()).canChangeWarPeace(player.getTeam()):
		return false
		
	if gc.getTeam(destPlayer.getTeam()).AI_getWarSuccess(player.getTeam()) <= 0:
		return false

	if gc.getTeam(player.getTeam()).AI_getWarSuccess(destPlayer.getTeam()) <= 0:
		return false
	
	return true

def doHeroicGesture2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	destPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if destPlayer.isHuman():
		# this works only because it's a single-player only event
		popupInfo = CyPopupInfo()
		popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_PYTHON)
		popupInfo.setText(localText.getText("TXT_KEY_EVENT_HEROIC_GESTURE_OTHER_3", (player.getCivilizationAdjectiveKey(), )))
		popupInfo.setData1(kTriggeredData.eOtherPlayer)
		popupInfo.setData2(kTriggeredData.ePlayer)
		popupInfo.setPythonModule("CvRandomEventInterface")
		popupInfo.setOnClickedPythonCallback("heroicGesture2Callback")
		popupInfo.addPythonButton(localText.getText("TXT_KEY_POPUP_YES", ()), "")
		popupInfo.addPythonButton(localText.getText("TXT_KEY_POPUP_NO", ()), "")
		popupInfo.addPopup(kTriggeredData.eOtherPlayer)
	else:
		destPlayer.forcePeace(kTriggeredData.ePlayer)
		destPlayer.AI_changeAttitudeExtra(kTriggeredData.ePlayer, 1)
		player.AI_changeAttitudeExtra(kTriggeredData.eOtherPlayer, 1)

	return

def heroicGesture2Callback(argsList):
	iButton = argsList[0]
	iData1 = argsList[1]
	iData2 = argsList[2]
	iData3 = argsList[3]
	szText = argsList[4]
	bOption1 = argsList[5]
	bOption2 = argsList[6]
	
	if iButton == 0:
		destPlayer = gc.getPlayer(iData1)
		player = gc.getPlayer(iData2)
		destPlayer.forcePeace(iData2)
		destPlayer.AI_changeAttitudeExtra(iData2, 1)
		player.AI_changeAttitudeExtra(iData1, 1)		

	return 0
	
def getHelpHeroicGesture2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	destPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)

	# Get help text
	szHelp = localText.getText("TXT_KEY_EVENT_ATTITUDE_GOOD", (1, destPlayer.getNameKey()));

	return szHelp

######## GREAT_MEDIATOR ###########

def canTriggerGreatMediator(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	destPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)

	if not gc.getTeam(player.getTeam()).canChangeWarPeace(destPlayer.getTeam()):
		return false
		
	if gc.getTeam(player.getTeam()).AI_getAtWarCounter(destPlayer.getTeam()) < 10:
		return false

	return true

def doGreatMediator2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	destPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if destPlayer.isHuman():
		# this works only because it's a single-player only event
		popupInfo = CyPopupInfo()
		popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_PYTHON)
		popupInfo.setText(localText.getText("TXT_KEY_EVENT_GREAT_MEDIATOR_OTHER_3", (player.getCivilizationAdjectiveKey(), )))
		popupInfo.setData1(kTriggeredData.eOtherPlayer)
		popupInfo.setData2(kTriggeredData.ePlayer)
		popupInfo.setPythonModule("CvRandomEventInterface")
		popupInfo.setOnClickedPythonCallback("greatMediator2Callback")
		popupInfo.addPythonButton(localText.getText("TXT_KEY_POPUP_YES", ()), "")
		popupInfo.addPythonButton(localText.getText("TXT_KEY_POPUP_NO", ()), "")
		popupInfo.addPopup(kTriggeredData.eOtherPlayer)
	else:
		gc.getTeam(player.getTeam()).makePeace(destPlayer.getTeam())
		destPlayer.AI_changeAttitudeExtra(kTriggeredData.ePlayer, 1)
		player.AI_changeAttitudeExtra(kTriggeredData.eOtherPlayer, 1)

	return

def greatMediator2Callback(argsList):
	iButton = argsList[0]
	iData1 = argsList[1]
	iData2 = argsList[2]
	iData3 = argsList[3]
	szText = argsList[4]
	bOption1 = argsList[5]
	bOption2 = argsList[6]
	
	if iButton == 0:
		destPlayer = gc.getPlayer(iData1)
		player = gc.getPlayer(iData2)
		gc.getTeam(destPlayer.getTeam()).makePeace(player.getTeam())
		destPlayer.AI_changeAttitudeExtra(iData2, 1)
		player.AI_changeAttitudeExtra(iData1, 1)		

	return 0
	
def getHelpGreatMediator2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	destPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)

	# Get help text
	szHelp = localText.getText("TXT_KEY_EVENT_ATTITUDE_GOOD", (1, destPlayer.getNameKey()));

	return szHelp

######## ANCIENT_TEXTS ###########

def doAncientTexts2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive() and iPlayer != kTriggeredData.ePlayer:
			loopTeam = gc.getTeam(loopPlayer.getTeam())
			if loopTeam.isHasMet(gc.getPlayer(kTriggeredData.ePlayer).getTeam()):
				loopPlayer.AI_changeAttitudeExtra(kTriggeredData.ePlayer, 1)

	return

def getHelpAncientTexts2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_SOLO_FLIGHT_HELP_1", (1, ))	

	return szHelp


######## IMPACT_CRATER ###########

def canTriggerImpactCrater(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iUranium = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_URANIUM')
	if player.getNumAvailableBonuses(iUranium) > 0:
		return false
	
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	if not plot.canHaveBonus(iUranium, false):
		return false
	
	return true

def doImpactCrater2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	if not plot.isNone():
		plot.setImprovementType(CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_MINE'))
	
	return 1

def getHelpImpactCrater2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iMine = CvUtil.findInfoTypeNum(gc.getImprovementInfo,gc.getNumImprovementInfos(),'IMPROVEMENT_MINE')
	szHelp = localText.getText("TXT_KEY_EVENT_IMPROVEMENT_GROWTH", ( gc.getImprovementInfo(iMine).getTextKey(), ))

	return szHelp


######## THE_HUNS ###########

def canTriggerTheHuns(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
#   If Barbarians are disabled in this game, this event will not occur.
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_BARBARIANS):
		return false
			
#   At least one civ on the board must know Horseback Riding.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_HORSEBACK_RIDING')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false
					
#   At least one civ on the board must know Iron Working.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_IRON_WORKING')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false

	# Can we build the counter unit?		
	iCounterUnitClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_SPEARMAN')
	iCounterUnit = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iCounterUnitClass)
	if iCounterUnit == -1:
		return false

	(loopCity, iter) = player.firstCity(false)
	bFound = false
	while(loopCity):
		if (loopCity.canTrain(iCounterUnit, false, false)):
			bFound = true
			break
				
		(loopCity, iter) = player.nextCity(iter, false)
		
	if not bFound:
		return false

#	Find an eligible plot
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			return true

	return false
					

def getHelpTheHuns1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_THE_HUNS_HELP_1", ())	

	return szHelp


def applyTheHuns1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	listPlots = []
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			listPlots.append(i)
	
	if 0 == len(listPlots):
		return
			
	plot = map.plotByIndex(listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Hun event location")])
	
	if map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_DUEL'):
		iNumUnits  = 1
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_TINY'):
		iNumUnits  = 2
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_SMALL'):
		iNumUnits  = 3
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_STANDARD'):
		iNumUnits  = 4
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_LARGE'):
		iNumUnits  = 5
	else: 
		iNumUnits  = 6
		
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HORSE_ARCHER')

	barbPlayer = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	for i in range(iNumUnits):
		barbPlayer.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY_LEMMING, DirectionTypes.DIRECTION_SOUTH)
		

######## THE_VANDALS ###########

def canTriggerTheVandals(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
#   If Barbarians are disabled in this game, this event will not occur.
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_BARBARIANS):
		return false
			
#   At least one civ on the board must know Metal Casting.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_METAL_CASTING')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false
					
#   At least one civ on the board must know Iron Working.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_IRON_WORKING')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false

	# Can we build the counter unit?		
	iCounterUnitClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_AXEMAN')
	iCounterUnit = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iCounterUnitClass)
	if iCounterUnit == -1:
		return false

	(loopCity, iter) = player.firstCity(false)
	bFound = false
	while(loopCity):
		if (loopCity.canTrain(iCounterUnit, false, false)):
			bFound = true
			break
				
		(loopCity, iter) = player.nextCity(iter, false)
		
	if not bFound:
		return false

#	Find an eligible plot
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			return true

	return false
					

def getHelpTheVandals1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_THE_VANDALS_HELP_1", ())	

	return szHelp


def applyTheVandals1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	listPlots = []
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			listPlots.append(i)
	
	if 0 == len(listPlots):
		return
			
	plot = map.plotByIndex(listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Vandal event location")])
	
	if map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_DUEL'):
		iNumUnits  = 1
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_TINY'):
		iNumUnits  = 2
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_SMALL'):
		iNumUnits  = 3
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_STANDARD'):
		iNumUnits  = 4
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_LARGE'):
		iNumUnits  = 5
	else: 
		iNumUnits  = 6
		
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SWORDSMAN')

	barbPlayer = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	for i in range(iNumUnits):
		barbPlayer.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY_LEMMING, DirectionTypes.DIRECTION_SOUTH)
		

######## THE_GOTHS ###########

def canTriggerTheGoths(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
#   If Barbarians are disabled in this game, this event will not occur.
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_BARBARIANS):
		return false
			
#   At least one civ on the board must know Mathematics.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_MATHEMATICS')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false
					
#   At least one civ on the board must know Iron Working.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_IRON_WORKING')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false

	# Can we build the counter unit?		
	iCounterUnitClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CHARIOT')
	iCounterUnit = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iCounterUnitClass)
	if iCounterUnit == -1:
		return false

	(loopCity, iter) = player.firstCity(false)
	bFound = false
	while(loopCity):
		if (loopCity.canTrain(iCounterUnit, false, false)):
			bFound = true
			break
				
		(loopCity, iter) = player.nextCity(iter, false)
		
	if not bFound:
		return false

#	Find an eligible plot
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			return true

	return false
					

def getHelpThGoths1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_THE_GOTHS_HELP_1", ())	

	return szHelp


def applyTheGoths1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	listPlots = []
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			listPlots.append(i)
	
	if 0 == len(listPlots):
		return
			
	plot = map.plotByIndex(listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Goth event location")])
	
	if map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_DUEL'):
		iNumUnits  = 1
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_TINY'):
		iNumUnits  = 2
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_SMALL'):
		iNumUnits  = 3
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_STANDARD'):
		iNumUnits  = 4
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_LARGE'):
		iNumUnits  = 5
	else: 
		iNumUnits  = 6
		
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AXEMAN')

	barbPlayer = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	for i in range(iNumUnits):
		barbPlayer.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY_LEMMING, DirectionTypes.DIRECTION_SOUTH)
		

######## THE_PHILISTINES ###########

def canTriggerThePhilistines(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
#   If Barbarians are disabled in this game, this event will not occur.
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_BARBARIANS):
		return false
			
#   At least one civ on the board must know Monotheism.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_MONOTHEISM')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false
					
#   At least one civ on the board must know Bronze Working.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_BRONZE_WORKING')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false

	# Can we build the counter unit?		
	iCounterUnitClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_AXEMAN')
	iCounterUnit = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iCounterUnitClass)
	if iCounterUnit == -1:
		return false

	(loopCity, iter) = player.firstCity(false)
	bFound = false
	while(loopCity):
		if (loopCity.canTrain(iCounterUnit, false, false)):
			bFound = true
			break
				
		(loopCity, iter) = player.nextCity(iter, false)
		
	if not bFound:
		return false

#	Find an eligible plot
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			return true

	return false
					

def getHelpThePhilistines1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_THE_PHILISTINES_HELP_1", ())	

	return szHelp


def applyThePhilistines1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	listPlots = []
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			listPlots.append(i)
	
	if 0 == len(listPlots):
		return
			
	plot = map.plotByIndex(listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Philistine event location")])
	
	if map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_DUEL'):
		iNumUnits  = 1
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_TINY'):
		iNumUnits  = 2
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_SMALL'):
		iNumUnits  = 3
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_STANDARD'):
		iNumUnits  = 4
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_LARGE'):
		iNumUnits  = 5
	else: 
		iNumUnits  = 6
		
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SPEARMAN')

	barbPlayer = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	for i in range(iNumUnits):
		barbPlayer.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY_LEMMING, DirectionTypes.DIRECTION_SOUTH)
		

######## THE_VEDIC_ARYANS ###########

def canTriggerTheVedicAryans(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
#   If Barbarians are disabled in this game, this event will not occur.
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_BARBARIANS):
		return false
			
#   At least one civ on the board must know Polytheism.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_POLYTHEISM')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false
					
#   At least one civ on the board must know Archery.
	bFoundValid = false
	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_ARCHERY')
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():
			if gc.getTeam(loopPlayer.getTeam()).isHasTech(iTech):
				bFoundValid = true
				break
				
	if not bFoundValid:
		return false

	# Can we build the counter unit?		
	iCounterUnitClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_ARCHER')
	iCounterUnit = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iCounterUnitClass)
	if iCounterUnit == -1:
		return false

	(loopCity, iter) = player.firstCity(false)
	bFound = false
	while(loopCity):
		if (loopCity.canTrain(iCounterUnit, false, false)):
			bFound = true
			break
				
		(loopCity, iter) = player.nextCity(iter, false)
		
	if not bFound:
		return false

#	Find an eligible plot
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			return true

	return false
					

def getHelpTheVedicAryans1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_THE_VEDIC_ARYANS_HELP_1", ())	

	return szHelp


def applyTheVedicAryans1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	listPlots = []
	map = gc.getMap()	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == -1 and not plot.isWater() and not plot.isImpassable() and plot.area().getCitiesPerPlayer(kTriggeredData.ePlayer) > 0 and plot.isAdjacentPlayer(kTriggeredData.ePlayer, true)):
			listPlots.append(i)
	
	if 0 == len(listPlots):
		return
			
	plot = map.plotByIndex(listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Vedic Aryan event location")])
	
	if map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_DUEL'):
		iNumUnits  = 1
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_TINY'):
		iNumUnits  = 2
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_SMALL'):
		iNumUnits  = 3
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_STANDARD'):
		iNumUnits  = 4
	elif map.getWorldSize() == CvUtil.findInfoTypeNum(gc.getWorldInfo, gc.getNumWorldInfos(), 'WORLDSIZE_LARGE'):
		iNumUnits  = 5
	else: 
		iNumUnits  = 6
		
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARCHER')

	barbPlayer = gc.getPlayer(gc.getBARBARIAN_PLAYER())
	for i in range(iNumUnits):
		barbPlayer.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY_LEMMING, DirectionTypes.DIRECTION_SOUTH)
		
######## SECURITY_TAX ###########

def canTriggerSecurityTax(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iWalls = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_WALLS')
	if player.getNumCities() > player.getBuildingClassCount(iWalls):
		return false
	
	return true


######## LITERACY ###########

def canTriggerLiteracy(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iLibrary = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_LIBRARY')
	if player.getNumCities() > player.getBuildingClassCount(iLibrary):
		return false
	
	return true

######## TEA ###########

def canTriggerTea(argsList):

	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if player.isCivic(CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_MERCANTILISM')):
		return false

	bCanTrade = false		
	for iLoopPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if player.canHaveTradeRoutesWith(iLoopPlayer):
			bCanTrade = true	
			break
			
	if not bCanTrade:
		return false
	
	return true

######## HORSE WHISPERING ###########

def canTriggerHorseWhispering(argsList):
	kTriggeredData = argsList[0]

	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false
	
	return true

def getHelpHorseWhispering1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	map = gc.getMap()
	
	iNumStables = gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers()
	szHelp = localText.getText("TXT_KEY_EVENT_HORSE_WHISPERING_HELP", (iNumStables, ))

	return szHelp

def canTriggerHorseWhisperingDone(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iStable = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_STABLE')
	if gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() > player.getBuildingClassCount(iStable):
		return false
	
	return true

def getHelpHorseWhisperingDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	map = gc.getMap()
	
	iNumUnits = gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers()
	szHelp = localText.getText("TXT_KEY_EVENT_HORSE_WHISPERING_DONE_HELP_1", (iNumUnits, ))

	return szHelp

def applyHorseWhisperingDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	map = gc.getMap()
	plot = map.plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	iNumUnits = gc.getWorldInfo(map.getWorldSize()).getDefaultPlayers()
	iUnitClassType = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_HORSE_ARCHER')
	iUnitType = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iUnitClassType)
	
	if iUnitType != -1:
		for i in range(iNumUnits):
			player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

######## HARBORMASTER ###########

def getHelpHarbormaster1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iHarborsRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	iCaravelsRequired = iHarborsRequired / 2 + 1

	szHelp = localText.getText("TXT_KEY_EVENT_HARBORMASTER_HELP", (iHarborsRequired, iCaravelsRequired))

	return szHelp


def canTriggerHarbormaster(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	map = gc.getMap()

	iNumWater = 0
	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		
		if plot.isWater():
			iNumWater += 1
			
		if 100 * iNumWater >= 40 * map.numPlots():
			return true
		
	return false

def canTriggerHarbormasterDone(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iHarbor = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_HARBOR')
	iHarborsRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	if iHarborsRequired > player.getBuildingClassCount(iHarbor):
		return false

	iCaravel = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CARAVEL')
	iCaravelsRequired = iHarborsRequired / 2 + 1
	if iCaravelsRequired > player.getUnitClassCount(iCaravel):
		return false
	
	return true
	
######## CLASSIC LITERATURE ###########

def canTriggerClassicLiterature(argsList):
	kTriggeredData = argsList[0]
	
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	return true

def getHelpClassicLiterature1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iLibrariesRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()

	szHelp = localText.getText("TXT_KEY_EVENT_CLASSIC_LITERATURE_HELP_1", (iLibrariesRequired, ))

	return szHelp


def canTriggerClassicLiteratureDone(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iLibrary = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_LIBRARY')
	iBuildingsRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	if iBuildingsRequired > player.getBuildingClassCount(iLibrary):
		return false
	
	return true

def getHelpClassicLiteratureDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_CLASSIC_LITERATURE_DONE_HELP_2", ( ))

	return szHelp

def canApplyClassicLiteratureDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iEraAncient = CvUtil.findInfoTypeNum(gc.getEraInfo, gc.getNumEraInfos(), 'ERA_ANCIENT')

	for iTech in range(gc.getNumTechInfos()):
		if gc.getTechInfo(iTech).getEra() == iEraAncient and player.canResearch(iTech, false):
			return true
			
	return false
		
def applyClassicLiteratureDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iEraAncient = CvUtil.findInfoTypeNum(gc.getEraInfo, gc.getNumEraInfos(), 'ERA_ANCIENT')

	listTechs = []
	for iTech in range(gc.getNumTechInfos()):
		if gc.getTechInfo(iTech).getEra() == iEraAncient and player.canResearch(iTech, false):
			listTechs.append(iTech)
			
	if len(listTechs) > 0:
		iTech = listTechs[gc.getGame().getSorenRandNum(len(listTechs), "Classic Literature Event Tech selection")]
		gc.getTeam(player.getTeam()).setHasTech(iTech, true, kTriggeredData.ePlayer, true, true)
		
def getHelpClassicLiteratureDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iSpecialist = CvUtil.findInfoTypeNum(gc.getSpecialistInfo, gc.getNumSpecialistInfos(), 'SPECIALIST_SCIENTIST', )
	iGreatLibrary = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_GREAT_LIBRARY')

	szCityName = u""
	(loopCity, iter) = player.firstCity(false)
	while(loopCity):
		if (loopCity.isHasBuilding(iGreatLibrary)):
			szCityName = loopCity.getNameKey()
			break
				
		(loopCity, iter) = player.nextCity(iter, false)
	
	szHelp = localText.getText("TXT_KEY_EVENT_FREE_SPECIALIST", (1, gc.getSpecialistInfo(iSpecialist).getTextKey(), szCityName))

	return szHelp

def canApplyClassicLiteratureDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iGreatLibrary = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_GREAT_LIBRARY')

	(loopCity, iter) = player.firstCity(false)
	while(loopCity):
		if (loopCity.isHasBuilding(iGreatLibrary)):
			return true
				
		(loopCity, iter) = player.nextCity(iter, false)
			
	return false
		
def applyClassicLiteratureDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iSpecialist = CvUtil.findInfoTypeNum(gc.getSpecialistInfo, gc.getNumSpecialistInfos(), 'SPECIALIST_SCIENTIST', )
	iGreatLibrary = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_GREAT_LIBRARY')

	(loopCity, iter) = player.firstCity(false)
	while(loopCity):
		if (loopCity.isHasBuilding(iGreatLibrary)):
			loopCity.changeFreeSpecialistCount(iSpecialist, 1)
			return
				
		(loopCity, iter) = player.nextCity(iter, false)

######## MASTER BLACKSMITH ###########

def canTriggerMasterBlacksmith(argsList):
	kTriggeredData = argsList[0]
	
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	return true

def getHelpMasterBlacksmith1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	
	szHelp = localText.getText("TXT_KEY_EVENT_MASTER_BLACKSMITH_HELP_1", (iRequired, player.getCity(kTriggeredData.iCityId).getNameKey()))

	return szHelp

def expireMasterBlacksmith1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)	
	if city == None or city.getOwner() != kTriggeredData.ePlayer:
		return true
				
	return false

def canTriggerMasterBlacksmithDone(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iForge = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_FORGE')
	iBuildingsRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	if iBuildingsRequired > player.getBuildingClassCount(iForge):
		return false

	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))

	city = player.getCity(kOrigTriggeredData.iCityId)	
	if city == None or city.getOwner() != kTriggeredData.ePlayer:
		return false

	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iCityId = kOrigTriggeredData.iCityId
		
	return true

def canApplyMasterBlacksmithDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iBonus = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_COPPER')
	city = player.getCity(kTriggeredData.iCityId)
	
	if city == None:
		return false
	
	map = gc.getMap()
	iBestValue = map.getGridWidth() + map.getGridHeight()
	bestPlot = None
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if (plot.getOwner() == kTriggeredData.ePlayer and plot.canHaveBonus(iBonus, false)):
			iValue = plotDistance(city.getX(), city.getY(), plot.getX(), plot.getY())
			if iValue < iBestValue:
				iBestValue = iValue
				bestPlot = plot
				
	if bestPlot == None:
		return false

	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iPlotX = bestPlot.getX()
	kActualTriggeredDataObject.iPlotY = bestPlot.getY()
		
	return true

def applyMasterBlacksmithDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	city = player.getCity(kTriggeredData.iCityId)
	
	iBonus = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_COPPER')
	plot.setBonusType(iBonus)

	szBuffer = localText.getText("TXT_KEY_MISC_DISCOVERED_NEW_RESOURCE", (gc.getBonusInfo(iBonus).getTextKey(), city.getNameKey()))
	CyInterface().addMessage(kTriggeredData.ePlayer, false, gc.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_DISCOVERBONUS", InterfaceMessageTypes.MESSAGE_TYPE_MINOR_EVENT, gc.getBonusInfo(iBonus).getButton(), gc.getInfoTypeForString("COLOR_WHITE"), plot.getX(), plot.getY(), true, true)

def canApplyMasterBlacksmithDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if player.getStateReligion() == -1:		
		return false
		
	return true

######## THE BEST DEFENSE ###########

def canTriggerBestDefense(argsList):
	kTriggeredData = argsList[0]
	
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	return true

def getHelpBestDefense1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	
	szHelp = localText.getText("TXT_KEY_EVENT_BEST_DEFENSE_HELP_1", (iRequired, ))

	return szHelp

def canTriggerBestDefenseDone(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iCastle = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_CASTLE')
	iBuildingsRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	if iBuildingsRequired > player.getBuildingClassCount(iCastle):
		return false
		
	return true

def getHelpBestDefenseDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_BEST_DEFENSE_DONE_HELP_2", (3, ))	

	return szHelp

def applyBestDefenseDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive() and iPlayer != kTriggeredData.ePlayer:
			loopTeam = gc.getTeam(loopPlayer.getTeam())
			if loopTeam.isHasMet(gc.getPlayer(kTriggeredData.ePlayer).getTeam()):
				loopPlayer.AI_changeAttitudeExtra(kTriggeredData.ePlayer, 3)
						

def canApplyBestDefenseDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iGreatWall = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_GREAT_WALL')

	(loopCity, iter) = player.firstCity(false)
	while(loopCity):
		if (loopCity.isHasBuilding(iGreatWall)):
			return true
				
		(loopCity, iter) = player.nextCity(iter, false)
			
	return false

######## NATIONAL SPORTS LEAGUE ###########

def canTriggerSportsLeague(argsList):
	kTriggeredData = argsList[0]
	
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	return true
def getHelpSportsLeague1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	iBuilding = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_STATUE_OF_ZEUS')
	
	szHelp = localText.getText("TXT_KEY_EVENT_SPORTS_LEAGUE_HELP_1", (iRequired, gc.getBuildingInfo(iBuilding).getTextKey()))

	return szHelp

def canTriggerSportsLeagueDone(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iCastle = CvUtil.findInfoTypeNum(gc.getBuildingClassInfo, gc.getNumBuildingClassInfos(), 'BUILDINGCLASS_COLOSSEUM')
	iBuildingsRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	if iBuildingsRequired > player.getBuildingClassCount(iCastle):
		return false
		
	return true

def canApplySportsLeagueDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iZeus = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_STATUE_OF_ZEUS')

	(loopCity, iter) = player.firstCity(false)
	while(loopCity):
		if (loopCity.isHasBuilding(iZeus)):
			return true
				
		(loopCity, iter) = player.nextCity(iter, false)
			
	return false

######## CRUSADE ###########

def canTriggerCrusade(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)

	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	if holyCity.getOwner() != kTriggeredData.eOtherPlayer:
		return false
		
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iOtherPlayerCityId = holyCity.getID()	
			
	return true

def getHelpCrusade1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)
	
	szHelp = localText.getText("TXT_KEY_EVENT_CRUSADE_HELP_1", (holyCity.getNameKey(), ))

	return szHelp

def expireCrusade1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)

	if holyCity.getOwner() == kTriggeredData.ePlayer:
		return false

	if player.getStateReligion() != kTriggeredData.eReligion:
		return true

	if holyCity.getOwner() != kTriggeredData.eOtherPlayer:
		return true

	if not gc.getTeam(player.getTeam()).isAtWar(otherPlayer.getTeam()):
		return true	
					
	return false

def canTriggerCrusadeDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)

	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	holyCity = gc.getGame().getHolyCity(kOrigTriggeredData.eReligion)

	if holyCity.getOwner() != kTriggeredData.ePlayer:
		return false
					
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iCityId = holyCity.getID()
	kActualTriggeredDataObject.eOtherPlayer = kOrigTriggeredData.eOtherPlayer
	kActualTriggeredDataObject.eReligion = kOrigTriggeredData.eReligion
	
	for iBuilding in range(gc.getNumBuildingInfos()):
		if gc.getBuildingInfo(iBuilding).getHolyCity() == kOrigTriggeredData.eReligion:
			kActualTriggeredDataObject.eBuilding = BuildingTypes(iBuilding)
			break	
			
	return true

def getHelpCrusadeDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)
	szUnit = gc.getUnitInfo(holyCity.getConscriptUnit()).getTextKey()
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() / 2 + 1
	szHelp = localText.getText("TXT_KEY_EVENT_CRUSADE_DONE_HELP_1", (iNumUnits, szUnit, holyCity.getNameKey()))	

	return szHelp

def canApplyCrusadeDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)
	if -1 == holyCity.getConscriptUnit():
		return false
	
	return true

def applyCrusadeDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)						
	iUnitType = holyCity.getConscriptUnit()
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() / 2 + 1
	
	if iUnitType != -1:
		for i in range(iNumUnits):
			player.initUnit(iUnitType, holyCity.getX(), holyCity.getY(), UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)

def getHelpCrusadeDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)
	
	szHelp = localText.getText("TXT_KEY_EVENT_CRUSADE_DONE_HELP_2", (gc.getBuildingInfo(kTriggeredData.eBuilding).getTextKey(), holyCity.getNameKey()))	

	return szHelp

def canApplyCrusadeDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)
	
	if -1 == kTriggeredData.eBuilding or holyCity.isHasBuilding(kTriggeredData.eBuilding):
		return false			
	
	return true

def applyCrusadeDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)
	holyCity.setNumRealBuilding(kTriggeredData.eBuilding, 1)
						
	if (not gc.getGame().isNetworkMultiPlayer() and kTriggeredData.ePlayer == gc.getGame().getActivePlayer()):
		popupInfo = CyPopupInfo()
		popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_PYTHON_SCREEN)
		popupInfo.setData1(kTriggeredData.eBuilding)
		popupInfo.setData2(holyCity.getID())
		popupInfo.setData3(0)
		popupInfo.setText(u"showWonderMovie")
		popupInfo.addPopup(kTriggeredData.ePlayer)

def getHelpCrusadeDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iNumCities = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)
	
	szHelp = localText.getText("TXT_KEY_EVENT_CRUSADE_DONE_HELP_3", (gc.getReligionInfo(kTriggeredData.eReligion).getTextKey(), iNumCities))	

	return szHelp

def canApplyCrusadeDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iNumCities = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()

	if gc.getGame().getNumCities() == gc.getGame().countReligionLevels(kTriggeredData.eReligion):
		return false
		
	return true

def applyCrusadeDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	holyCity = gc.getGame().getHolyCity(kTriggeredData.eReligion)

	listCities = []	
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):			
		loopPlayer = gc.getPlayer(iPlayer)
		if loopPlayer.isAlive():			
			(loopCity, iter) = loopPlayer.firstCity(false)

			while(loopCity):
				if (not loopCity.isHasReligion(kTriggeredData.eReligion)):
					iDistance = plotDistance(holyCity.getX(), holyCity.getY(), loopCity.getX(), loopCity.getY())
					listCities.append((iDistance, loopCity))
						
				(loopCity, iter) = loopPlayer.nextCity(iter, false)
	
	listCities.sort()
	
	iNumCities = min(gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers(), len(listCities))
	
	for i in range(iNumCities):
		iDistance, loopCity = listCities[i]
		loopCity.setHasReligion(kTriggeredData.eReligion, true, true, true)	

######## ESTEEMEED_PLAYWRIGHT ###########

def canTriggerEsteemedPlaywright(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	# If source civ is operating this Civic, disallow the event to trigger.
	if player.isCivic(CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_SLAVERY')):
		return false

	return true


######## SECRET_KNOWLEDGE ###########
	
def getHelpSecretKnowledge2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	szHelp = localText.getText("TXT_KEY_EVENT_YIELD_CHANGE_BUILDING", (gc.getBuildingInfo(kTriggeredData.eBuilding).getTextKey(), u"+4[ICON_CULTURE]"))	

	return szHelp

def applySecretKnowledge2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	city = player.getCity(kTriggeredData.iCityId)
	city.setBuildingCommerceChange(gc.getBuildingInfo(kTriggeredData.eBuilding).getBuildingClassType(), CommerceTypes.COMMERCE_CULTURE, 4)

######## HIGH_WARLORD ###########

def canTriggerHighWarlord(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	# If source civ is operating this Civic, disallow the event to trigger.
	if player.isCivic(CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_EMANCIPATION')):
		return false

	return true


######## EXPERIENCED_CAPTAIN ###########

def canTriggerExperiencedCaptain(argsList):
	kTriggeredData = argsList[0]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	unit = player.getUnit(kTriggeredData.iUnitId)
	
	if unit.isNone():
		return false
		
	if unit.getExperience() < 7:
		return false

	return true

######## PARTISANS ###########

def getNumPartisanUnits(plot, iPlayer):
	for i in range(gc.getNumCultureLevelInfos()):
		iI = gc.getNumCultureLevelInfos() - i - 1
		if plot.getCulture(iPlayer) >= gc.getGame().getCultureThreshold(iI):
			return iI
	return 0

def getHelpPartisans1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	capital = player.getCapitalCity()
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	if None != capital and not capital.isNone():
		iNumUnits = getNumPartisanUnits(plot, kTriggeredData.ePlayer)
		szUnit = gc.getUnitInfo(capital.getConscriptUnit()).getTextKey()
		
		szHelp = localText.getText("TXT_KEY_EVENT_PARTISANS_HELP_1", (iNumUnits, szUnit))	

	return szHelp

def canApplyPartisans1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)

	if getNumPartisanUnits(plot, kTriggeredData.ePlayer) <= 0:
		return false

	for i in range(3):
		for j in range(3):
			loopPlot = gc.getMap().plot(kTriggeredData.iPlotX + i - 1, kTriggeredData.iPlotY + j - 1)
			if None != loopPlot and not loopPlot.isNone():
				if not (loopPlot.isVisibleEnemyUnit(kTriggeredData.ePlayer) or loopPlot.isWater() or loopPlot.isImpassable() or loopPlot.isCity()):
					return true
	return false
	

def applyPartisans1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)	
	capital = player.getCapitalCity()
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	if None != capital and not capital.isNone():
		iNumUnits = getNumPartisanUnits(plot, kTriggeredData.ePlayer)

		listPlots = []
		for i in range(3):
			for j in range(3):
				loopPlot = gc.getMap().plot(kTriggeredData.iPlotX + i - 1, kTriggeredData.iPlotY + j - 1)
				if None != loopPlot and not loopPlot.isNone() and (i != 1 or j != 1):
					if not (loopPlot.isVisibleEnemyUnit(kTriggeredData.ePlayer) or loopPlot.isWater() or loopPlot.isImpassable()):
						listPlots.append(loopPlot)
		
		if len(listPlots) > 0:
			for i in range(iNumUnits):
				iPlot = gc.getGame().getSorenRandNum(len(listPlots), "Partisan event placement")
				player.initUnit(capital.getConscriptUnit(), listPlots[iPlot].getX(), listPlots[iPlot].getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

def getHelpPartisans2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	capital = player.getCapitalCity()
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	if None != capital and not capital.isNone():
		iNumUnits = max(1, getNumPartisanUnits(plot, kTriggeredData.ePlayer) / 2)
		szUnit = gc.getUnitInfo(capital.getConscriptUnit()).getTextKey()
		
		szHelp = localText.getText("TXT_KEY_EVENT_PARTISANS_HELP_2", (iNumUnits, szUnit, capital.getNameKey()))	

	return szHelp

def canApplyPartisans2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	return (max(1, getNumPartisanUnits(plot, kTriggeredData.ePlayer) / 2) > 0)
	
def applyPartisans2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)	
	capital = player.getCapitalCity()
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)

	if None != capital and not capital.isNone():
		iNumUnits = max(1, getNumPartisanUnits(plot, kTriggeredData.ePlayer) / 2)
		for i in range(iNumUnits):
			player.initUnit(capital.getConscriptUnit(), capital.getX(), capital.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

######## GREED ###########

def canTriggerGreed(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	
	if not gc.getTeam(player.getTeam()).canChangeWarPeace(otherPlayer.getTeam()):
		return false

	listBonuses = []
	iOil = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_OIL')
	if 0 == player.getNumAvailableBonuses(iOil):
		listBonuses.append(iOil)
	iIron = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_IRON')
	if 0 == player.getNumAvailableBonuses(iIron):
		listBonuses.append(iIron)
	iHorse = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_HORSE')
	if 0 == player.getNumAvailableBonuses(iHorse):
		listBonuses.append(iHorse)
	iCopper = CvUtil.findInfoTypeNum(gc.getBonusInfo,gc.getNumBonusInfos(),'BONUS_COPPER')
	if 0 == player.getNumAvailableBonuses(iCopper):
		listBonuses.append(iCopper)

	map = gc.getMap()
	bFound = false
	listPlots = []
	for iBonus in listBonuses:
		for i in range(map.numPlots()):
			loopPlot = map.plotByIndex(i)
			if loopPlot.getOwner() == kTriggeredData.eOtherPlayer and loopPlot.getBonusType(player.getTeam()) == iBonus and loopPlot.isRevealed(player.getTeam(), false) and not loopPlot.isWater():
				listPlots.append(loopPlot)
				bFound = true
		if bFound:
			break
			
	if not bFound:
		return false

	plot = listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Greed event plot selection")]
	
	if -1 == getGreedUnit(player, plot):
		return false
	
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iPlotX = plot.getX()
	kActualTriggeredDataObject.iPlotY = plot.getY()
				
	return true

def getHelpGreed1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	iBonus = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY).getBonusType(player.getTeam())
	
	iTurns = gc.getGameSpeedInfo(gc.getGame().getGameSpeedType()).getGrowthPercent()
			
	szHelp = localText.getText("TXT_KEY_EVENT_GREED_HELP_1", (otherPlayer.getCivilizationShortDescriptionKey(), gc.getBonusInfo(iBonus).getTextKey(), iTurns))

	return szHelp

def expireGreed1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	otherPlayer = gc.getPlayer(kTriggeredData.eOtherPlayer)
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)

	if plot.getOwner() == kTriggeredData.ePlayer or plot.getOwner() == -1:
		return false
	
	if gc.getGame().getGameTurn() >= kTriggeredData.iTurn + gc.getGameSpeedInfo(gc.getGame().getGameSpeedType()).getGrowthPercent():
		return true
	
	if plot.getOwner() != kTriggeredData.eOtherPlayer:
		return true
				
	return false

def canTriggerGreedDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	plot = gc.getMap().plot(kOrigTriggeredData.iPlotX, kOrigTriggeredData.iPlotY)

	if plot.getOwner() != kOrigTriggeredData.ePlayer:
		return false
		
	if -1 == getGreedUnit(player, plot):
		return false

	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iPlotX = kOrigTriggeredData.iPlotX
	kActualTriggeredDataObject.iPlotY = kOrigTriggeredData.iPlotY
	kActualTriggeredDataObject.eOtherPlayer = kOrigTriggeredData.eOtherPlayer
	
	return true

def getGreedUnit(player, plot):
	iBonus = plot.getBonusType(player.getTeam())
	iBestValue = 0
	iBestUnit = -1
	for iUnitClass in range(gc.getNumUnitClassInfos()):
		iUnit = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iUnitClass)
		if -1 != iUnit and player.canTrain(iUnit, false, false) and (gc.getUnitInfo(iUnit).getDomainType() == DomainTypes.DOMAIN_LAND):
			iValue = 0
			if gc.getUnitInfo(iUnit).getPrereqAndBonus() == iBonus:
				iValue = player.AI_unitValue(iUnit, UnitAITypes.UNITAI_ATTACK, plot.area())
			else:
				for j in range(gc.getNUM_UNIT_PREREQ_OR_BONUSES()):
					if (gc.getUnitInfo(iUnit).getPrereqOrBonuses(j) == iBonus):
						iValue = player.AI_unitValue(iUnit, UnitAITypes.UNITAI_ATTACK, plot.area())
						break
			if iValue > iBestValue:
				iBestValue = iValue
				iBestUnit = iUnit
				
	return iBestUnit
	

def getHelpGreedDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
	
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() / 2 + 1
	iUnitType = getGreedUnit(player, plot)
	
	if iUnitType != -1:	
		szHelp = localText.getText("TXT_KEY_EVENT_GREED_DONE_HELP_1", (iNumUnits, gc.getUnitInfo(iUnitType).getTextKey()))	

	return szHelp

def applyGreedDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	plot = gc.getMap().plot(kTriggeredData.iPlotX, kTriggeredData.iPlotY)
		
	iUnitType = getGreedUnit(player, plot)
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() / 2 + 1
	
	if iUnitType != -1:
		for i in range(iNumUnits):
			player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)


######## WAR CHARIOTS ###########

def canTriggerWarChariots(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.eReligion = ReligionTypes(player.getStateReligion())
	
	return true

def getHelpWarChariots1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	szHelp = localText.getText("TXT_KEY_EVENT_WAR_CHARIOTS_HELP_1", (iNumUnits, ))

	return szHelp

def canTriggerWarChariotsDone(argsList):
	kTriggeredData = argsList[0]
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	iUnitClassType = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CHARIOT')
	if player.getUnitClassCount(iUnitClassType) < iNumUnits:
		return false
	
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.eReligion = kOrigTriggeredData.eReligion
		
	return true

######## ELITE SWORDSMEN ###########

def getHelpEliteSwords1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	szHelp = localText.getText("TXT_KEY_EVENT_ELITE_SWORDS_HELP_1", (iNumUnits, ))

	return szHelp

def canTriggerEliteSwordsDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	iUnitClassType = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_SWORDSMAN')
	if player.getUnitClassCount(iUnitClassType) < iNumUnits:
		return false
			
	return true


def canApplyEliteSwordsDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iCivic = CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_HEREDITARY_RULE')
	
	if not player.isCivic(iCivic):
		return false
	
	return true	

######## WARSHIPS ###########

def canTriggerWarships(argsList):
	kTriggeredData = argsList[0]
	
	map = gc.getMap()
	iNumWater = 0
	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		
		if plot.isWater():
			iNumWater += 1
			
		if 100 * iNumWater >= 55 * map.numPlots():
			return true
			
	return false

def getHelpWarships1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	
	iBuilding = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_GREAT_LIGHTHOUSE')
	szHelp = localText.getText("TXT_KEY_EVENT_WARSHIPS_HELP_1", (iNumUnits, gc.getBuildingInfo(iBuilding).getTextKey()))

	return szHelp

def canTriggerWarshipsDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers()
	iUnitClassType = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_TRIREME')

	if player.getUnitClassCount(iUnitClassType) < iNumUnits:
		return false
			
	return true


def canApplyWarshipsDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iBuilding = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_GREAT_LIGHTHOUSE')
	if player.getBuildingClassCount(gc.getBuildingInfo(iBuilding).getBuildingClassType()) == 0:
		return false

	return true	

######## GUNS NOT BUTTER ###########

def getHelpGunsButter1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	iBuilding = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_TAJ_MAHAL')
	
	szHelp = localText.getText("TXT_KEY_EVENT_GUNS_BUTTER_HELP_1", (iNumUnits, gc.getBuildingInfo(iBuilding).getTextKey()))

	return szHelp

def canTriggerGunsButterDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	iUnitClassType = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_MUSKETMAN')

	if player.getUnitClassCount(iUnitClassType) < iNumUnits:
		return false
			
	return true


def canApplyGunsButterDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iCivic = CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_VASSALAGE')
	
	if not player.isCivic(iCivic):
		return false
	
	return true	

def canApplyGunsButterDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iBuilding = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_TAJ_MAHAL')
	if player.getBuildingClassCount(gc.getBuildingInfo(iBuilding).getBuildingClassType()) == 0:
		return false

	return true	

######## NOBLE KNIGHTS ###########

def canTriggerNobleKnights(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.eReligion = ReligionTypes(player.getStateReligion())
	
	return true

def getHelpNobleKnights1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
		
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	iBuilding = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_ORACLE')
	
	szHelp = localText.getText("TXT_KEY_EVENT_NOBLE_KNIGHTS_HELP_1", (iNumUnits, gc.getBuildingInfo(iBuilding).getTextKey()))

	return szHelp

def canTriggerNobleKnightsDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iNumUnits = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	iUnitClassType = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_KNIGHT')

	if player.getUnitClassCount(iUnitClassType) < iNumUnits:
		return false
			
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.eReligion = kOrigTriggeredData.eReligion

	iBuilding = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_ORACLE')
	
	(loopCity, iter) = player.firstCity(false)
	while(loopCity):
		if (loopCity.isHasBuilding(iBuilding)):
			kActualTriggeredDataObject.iPlotX = loopCity.getX()
			kActualTriggeredDataObject.iPlotY = loopCity.getY()
			kActualTriggeredDataObject.iCityId = loopCity.getID()
			break
				
		(loopCity, iter) = player.nextCity(iter, false)

	return true

def canApplyNobleKnightsDone2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
		
	iCivic = CvUtil.findInfoTypeNum(gc.getCivicInfo,gc.getNumCivicInfos(),'CIVIC_ORGANIZED_RELIGION')
	
	if not player.isCivic(iCivic):
		return false
	
	return true	

######## OVERWHELM DOCTRINE ###########

def canTriggerOverwhelm(argsList):
	kTriggeredData = argsList[0]
	
	map = gc.getMap()
	iNumWater = 0
	
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if plot.isWater():
			iNumWater += 1
		if 100 * iNumWater >= 55 * map.numPlots():
			return true			
	return false

def getHelpOverwhelm1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iDestroyer = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	iNumDestroyers = 4
	iBattleship = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_BATTLESHIP')
	iNumBattleships = 2
	iCarrier = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CARRIER')
	iNumCarriers = 3
	iFighter = CvUtil.findInfoTypeNum(gc.getSpecialUnitInfo, gc.getNumSpecialUnitInfos(), 'SPECIALUNIT_FIGHTER')
	iNumFighters = 9
	iProject = CvUtil.findInfoTypeNum(gc.getProjectInfo, gc.getNumProjectInfos(), 'PROJECT_MANHATTAN_PROJECT')
			
	szHelp = localText.getText("TXT_KEY_EVENT_OVERWHELM_HELP_1", (iNumDestroyers, gc.getUnitInfo(iDestroyer).getTextKey(), iNumBattleships, gc.getUnitInfo(iBattleship).getTextKey(), iNumCarriers, gc.getUnitInfo(iCarrier).getTextKey(), iNumFighters, gc.getSpecialUnitInfo(iFighter).getTextKey(), gc.getProjectInfo(iProject).getTextKey()))

	return szHelp

def canTriggerOverwhelmDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iDestroyer = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_DESTROYER')
	iNumDestroyers = 4
	if player.getUnitClassCount(iDestroyer) < iNumDestroyers:
		return false
			
	iBattleship = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_BATTLESHIP')
	iNumBattleships = 2
	if player.getUnitClassCount(iBattleship) < iNumBattleships:
		return false

	iCarrier = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CARRIER')
	iNumCarriers = 3
	if player.getUnitClassCount(iCarrier) < iNumCarriers:
		return false

	iFighter = CvUtil.findInfoTypeNum(gc.getSpecialUnitInfo, gc.getNumSpecialUnitInfos(), 'SPECIALUNIT_FIGHTER')
	iNumFighters = 9
	iNumPlayerFighters = 0
	(loopUnit, iter) = player.firstUnit(false)
	while (loopUnit):
		if loopUnit.getSpecialUnitType() == iFighter:
			iNumPlayerFighters += 1
		(loopUnit, iter) = player.nextUnit(iter, false)

	if iNumPlayerFighters < iNumFighters:
		return false
			
	return true

def getHelpOverwhelmDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_OVERWHELM_DONE_HELP_3", ())
	
	return szHelp

def canApplyOverwhelmDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iProject = CvUtil.findInfoTypeNum(gc.getProjectInfo, gc.getNumProjectInfos(), 'PROJECT_MANHATTAN_PROJECT')
	if gc.getTeam(player.getTeam()).getProjectCount(iProject) == 0:
		return false
	
	return true

def applyOverwhelmDone3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	gc.getGame().changeNoNukesCount(1)
		
######## CORPORATE EXPANSION ###########

def canTriggerCorporateExpansion(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	city = gc.getGame().getHeadquarters(kTriggeredData.eCorporation)
	if None == city or city.isNone():
		return false

	# Hack to remember the number of cities you already have with the Corporation
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iOtherPlayerCityId = gc.getGame().countCorporationLevels(kTriggeredData.eCorporation)	
	kActualTriggeredDataObject.iCityId = city.getID()
	kActualTriggeredDataObject.iPlotX = city.getX()
	kActualTriggeredDataObject.iPlotY = city.getY()

	bFound = false
	for iBuilding in range(gc.getNumBuildingInfos()):
		if gc.getBuildingInfo(iBuilding).getFoundsCorporation() == kTriggeredData.eCorporation:
			kActualTriggeredDataObject.eBuilding = BuildingTypes(iBuilding)
			bFound = true
			break
			
	if not bFound:
		return false
	
	return true

def expireCorporateExpansion1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	city = player.getCity(kTriggeredData.iCityId)
	if None == city or city.isNone():
		return true

	return false

def getHelpCorporateExpansion1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	iNumCities = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1
	
	szHelp = localText.getText("TXT_KEY_EVENT_CORPORATE_EXPANSION_HELP_1", (gc.getCorporationInfo(kTriggeredData.eCorporation).getTextKey(), iNumCities))

	return szHelp

def canTriggerCorporateExpansionDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	
	iNumCitiesRequired = gc.getWorldInfo(gc.getMap().getWorldSize()).getDefaultPlayers() + 1 + kOrigTriggeredData.iOtherPlayerCityId
	
	if iNumCitiesRequired > gc.getGame().countCorporationLevels(kOrigTriggeredData.eCorporation):
		return false

				
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.eCorporation = kOrigTriggeredData.eCorporation
	kActualTriggeredDataObject.eBuilding = kOrigTriggeredData.eBuilding
	kActualTriggeredDataObject.iCityId = kOrigTriggeredData.iCityId
	kActualTriggeredDataObject.iPlotX = kOrigTriggeredData.iPlotX
	kActualTriggeredDataObject.iPlotY = kOrigTriggeredData.iPlotY
			
	return true

def getHelpCorporateExpansionDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_YIELD_CHANGE_BUILDING", (gc.getBuildingInfo(kTriggeredData.eBuilding).getTextKey(), u"+10[ICON_GOLD]"))

	return szHelp

def applyCorporateExpansionDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	city = player.getCity(kTriggeredData.iCityId)
	if None != city and not city.isNone():
		city.setBuildingCommerceChange(gc.getBuildingInfo(kTriggeredData.eBuilding).getBuildingClassType(), CommerceTypes.COMMERCE_GOLD, 10)
		
######## HOSTILE TAKEOVER ###########

def canTriggerHostileTakeover(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_ONE_CITY_CHALLENGE) and gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		return false

	city = gc.getGame().getHeadquarters(kTriggeredData.eCorporation)
	if None == city or city.isNone():
		return false

	# Hack to remember the number of cities you already have with the Corporation
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.iCityId = city.getID()
	kActualTriggeredDataObject.iPlotX = city.getX()
	kActualTriggeredDataObject.iPlotY = city.getY()

	bFound = false
	for iBuilding in range(gc.getNumBuildingInfos()):
		if gc.getBuildingInfo(iBuilding).getFoundsCorporation() == kTriggeredData.eCorporation:
			kActualTriggeredDataObject.eBuilding = BuildingTypes(iBuilding)
			bFound = true
			break
			
	if not bFound:
		return false

	listResources = getHostileTakeoverListResources(gc.getCorporationInfo(kTriggeredData.eCorporation), player)
	if len(listResources) == 0:
		return false
		
	return true

def expireHostileTakeover1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	city = player.getCity(kTriggeredData.iCityId)
	if None == city or city.isNone():
		return true

	return false

def getHostileTakeoverListResources(corporation, player):
	map = gc.getMap()
	listHave = []
	for i in range(map.numPlots()):
		plot = map.plotByIndex(i)
		if plot.getOwner() == player.getID():
			iBonus = plot.getBonusType(player.getTeam())
			if iBonus != -1:
				if not iBonus in listHave:
					listHave.append(iBonus)
	listNeed = []
	for i in range(gc.getNUM_CORPORATION_PREREQ_BONUSES()):
		iBonus = corporation.getPrereqBonus(i)
		if iBonus != -1:
			if not iBonus in listHave:
				listNeed.append(iBonus)
	return listNeed
	
def getHelpHostileTakeover1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	listResources = getHostileTakeoverListResources(gc.getCorporationInfo(kTriggeredData.eCorporation), player)
	szList = u""
	bFirst = true
	for iBonus in listResources:
		if not bFirst:
			szList += u", "
		else:
			bFirst = false
		szList += u"[COLOR_HIGHLIGHT_TEXT]" + gc.getBonusInfo(iBonus).getDescription() + u"[COLOR_REVERT]"
		
	szHelp = localText.getText("TXT_KEY_EVENT_HOSTILE_TAKEOVER_HELP_1", (len(listResources), szList))

	return szHelp

def canTriggerHostileTakeoverDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	trigger = gc.getEventTriggerInfo(kTriggeredData.eTrigger)
	kOrigTriggeredData = player.getEventOccured(trigger.getPrereqEvent(0))
	
	listResources = getHostileTakeoverListResources(gc.getCorporationInfo(kOrigTriggeredData.eCorporation), player)
	
	if len(listResources) > 0:
		return false
				
	kActualTriggeredDataObject = player.getEventTriggered(kTriggeredData.iId)
	kActualTriggeredDataObject.eCorporation = kOrigTriggeredData.eCorporation
	kActualTriggeredDataObject.eBuilding = kOrigTriggeredData.eBuilding
	kActualTriggeredDataObject.iCityId = kOrigTriggeredData.iCityId
	kActualTriggeredDataObject.iPlotX = kOrigTriggeredData.iPlotX
	kActualTriggeredDataObject.iPlotY = kOrigTriggeredData.iPlotY
			
	return true

def getHelpHostileTakeoverDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_YIELD_CHANGE_BUILDING", (gc.getBuildingInfo(kTriggeredData.eBuilding).getTextKey(), u"+20[ICON_GOLD]"))

	return szHelp

def applyHostileTakeoverDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	city = player.getCity(kTriggeredData.iCityId)
	if None != city and not city.isNone():
		city.setBuildingCommerceChange(gc.getBuildingInfo(kTriggeredData.eBuilding).getBuildingClassType(), CommerceTypes.COMMERCE_GOLD, 20)
		
		
######## Great Beast ########

def doGreatBeast3(argsList):
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	(loopCity, iter) = player.firstCity(false)

	while(loopCity):
		if loopCity.isHasReligion(kTriggeredData.eReligion):
			loopCity.changeHappinessTimer(40)
		(loopCity, iter) = player.nextCity(iter, false)

def getHelpGreatBeast3(argsList):
	kTriggeredData = argsList[1]
	religion = gc.getReligionInfo(kTriggeredData.eReligion)

	szHelp = localText.getText("TXT_KEY_EVENT_GREAT_BEAST_3_HELP", (gc.getDefineINT("TEMP_HAPPY"), 40, religion.getChar()))

	return szHelp

####### Comet Fragment ########

def canDoCometFragment(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if (player.getSpaceProductionModifier()) > 10:
		return false
	
	return true

####### Immigrants ########

def canTriggerImmigrantCity(argsList):
	ePlayer = argsList[1]
	iCity = argsList[2]
	
	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)

	if city.isNone():
		return false

	if ((city.happyLevel() - city.unhappyLevel(0) < 1) or (city.goodHealth() - city.badHealth(true) < 1)):
		return false

	if (city.getCommerceRateTimes100(CommerceTypes.COMMERCE_CULTURE) < 5500):
		return false

####### Controversial Philosopher ######

def canTriggerControversialPhilosopherCity(argsList):
	ePlayer = argsList[1]
	iCity = argsList[2]
	
	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)
	
	if city.isNone():
		return false
	if (not city.isCapital()):
		return false
	if (city.getCommerceRateTimes100(CommerceTypes.COMMERCE_RESEARCH) < 3500):
		return false

	return true

####### Spy Discovered #######


def canDoSpyDiscovered3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	if player.getNumCities() < 4:
		return false
	
	if player.getCapitalCity().isNone():
		return false
				
	return true

def doSpyDiscovered3(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = player.getCapitalCity().plot()
	iNumUnits = player.getNumCities() / 4
	iUnitClassType = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_TANK')
	iUnitType = gc.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(iUnitClassType)
	
	if iUnitType != -1:
		for i in range(iNumUnits):
			player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

def getHelpSpyDiscovered3(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	iNumUnits = player.getNumCities() / 4
	szHelp = localText.getText("TXT_KEY_EVENT_SPY_DISCOVERED_3_HELP", (iNumUnits, ))

	return szHelp

####### Nuclear Protest #######

def canTriggerNuclearProtest(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	
	iICBMClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_ICBM')
	iTacNukeClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_TACTICAL_NUKE')
	if player.getUnitClassCount(iICBMClass) + player.getUnitClassCount(iTacNukeClass) < 10:
		return false

	return true

def doNuclearProtest1(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iICBMClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_ICBM')
	iTacNukeClass = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_TACTICAL_NUKE')

	(loopUnit, iter) = player.firstUnit(false)
	while (loopUnit):
		if loopUnit.getUnitClassType() == iICBMClass or loopUnit.getUnitClassType() == iTacNukeClass:
			loopUnit.kill(false, -1)
		(loopUnit, iter) = player.nextUnit(iter, false)

def getHelpNuclearProtest1(argsList):
	szHelp = localText.getText("TXT_KEY_EVENT_NUCLEAR_PROTEST_1_HELP", ())
	return szHelp


######## Preaching Researcher #######

def canTriggerPreachingResearcherCity(argsList):
	iCity = argsList[2]
	
	player = gc.getPlayer(argsList[1])
	city = player.getCity(iCity)

	if city.isHasBuilding(gc.getInfoTypeForString("BUILDING_UNIVERSITY")):
		return true
	return false

######## Toxcatl (Aztec event) #########

def canTriggerToxcatl(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if (player.getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_AZTEC")):
		return true
	return false

######## Dissident Priest (Egyptian event) #######

def canTriggerDissidentPriest(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if (player.getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_EGYPT")):
		return true
	return false

def canTriggerDissidentPriestCity(argsList):
	iCity = argsList[2]
	
	player = gc.getPlayer(argsList[1])
	city = player.getCity(iCity)

	if city.isGovernmentCenter():
		return false
	if (city.getCommerceRateTimes100(CommerceTypes.COMMERCE_CULTURE) < 3000):
		return false
	if (player.getStateReligion() != -1):
		return false

	return true

######## Rogue Station  (Russian event) ###########

def canTriggerRogueStation(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if (player.getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_RUSSIA")):
		return true
	return false

######## Antimonarchists (French event) #########

def canTriggerAntiMonarchists(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if (player.getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_FRANCE")):
		return true
	return false

######## Impeachment (American event) ########

def canTriggerImpeachment(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if (player.getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_AMERICA")):
		return true
	return false

def canTriggerImpeachmentCity(argsList):
	iCity = argsList[2]
	
	player = gc.getPlayer(argsList[1])
	city = player.getCity(iCity)

	if city.isCapital():
		return true
	return false


#####################
#### WWII Events ####
#####################

###### Gadget ######

def canTriggerAtomTest(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iProject = CvUtil.findInfoTypeNum(gc.getProjectInfo, gc.getNumProjectInfos(), 'PROJECT_MANHATTAN_PROJECT')
	if gc.getTeam(player.getTeam()).getProjectCount(iProject) != 0:
		return true

	return false

def applyAtomTest(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_ATOMIC_BOMB')

	gc.getTeam(player.getTeam()).setHasTech(iTech, true, kTriggeredData.ePlayer, false, false)


###### US BBs Arrive 1 - Mississippi, Idaho, New Mexico, Jan '42 ######

def canTriggerUSBB1(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 23:
		if kTriggeredData.ePlayer == 1:
			return true

	return false

def canTriggerUSBB1city(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iCity = argsList[2]

	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)

	# This function is not used anymore because ships now arrive off the coast, not in the city
	if (city.getNameKey() == "San Diego"):
		if city.getOwner() != 0:
			return true

	if (city.getNameKey() == "San Francisco"):
		if city.getOwner() != 0:
			return true

	return false

def applyUSBB1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_PENNSYLVANIA')
	plot = gc.getMap().plot(163, 73)
	namedict = ["USS New Mexico", "USS Mississippi", "USS Idaho"]

	for i in range(3):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(namedict[i])
		unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_YORKTOWN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Yorktown")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DEVASTATOR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Atlanta")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("3rd Destroyer Division")
	unit.setExperience(2,2)

	# President Adams, President Hayes, President Jackson
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_TRANSPORT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

	# Silversides, Grenadier, Grampus, Grayback, Trigger
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SUBMARINE')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Silversides") # build 37 (Tigran, 2 Jan 2027: name the US submarine reinforcements)
	unit.setExperience(2,2)

	# assigned to Far East Air Force, February '42
	plot = gc.getMap().plot(158, 80)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_P40')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("49th Fighter Group")
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_B25')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("3rd Light Bombardment Group")
	unit.setExperience(2,2)



###### US BBs Arrive 2 - North Carolina, CV Wasp, 10-19 Jun '42 ######

def canTriggerUSBB2(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 33:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SOUTH_DAKOTA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS North Carolina")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_YORKTOWN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Wasp")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS San Diego")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS San Juan")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(5,5)

	# Woodworth, Bailey, Bancroft, Buchanan (May 1942)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(2,2)

	# Fuller, Heywood, George F. Elliot (May 1942)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_TRANSPORT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)




###### US BBs Arrive 3 - Washington, South Dakota, Sep '42 ######

def canTriggerUSBB3(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 39:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SOUTH_DAKOTA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Washington")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(5,5)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS South Dakota")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Juneau")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(5,5)



###### US BBs Arrive 4 - Indiana, Oct '42 ######

def canTriggerUSBB4(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 41:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB4(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SOUTH_DAKOTA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Indiana")
	unit.setExperience(5,5)

        # arrived Nov '42
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Columbia")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(2,2)



###### US BBs Arrive 5 - Massachusetts, Feb '43 ######

def canTriggerUSBB5(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 49:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB5(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SOUTH_DAKOTA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Massachusetts")
	unit.setExperience(5,5)

        # arrived Jan '43
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Wichita")
	unit.setExperience(5,5)

        # arrived Jan '43
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Cleveland")
	unit.setExperience(5,5)

        # arrived Jan '43
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Montpelier")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Denver")
	unit.setExperience(5,5)

        # arrived Mar '43
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Santa Fe")
	unit.setExperience(5,5)


###### US BBs Arrive 6 - Alabama, Sep '43 ######

def canTriggerUSBB6(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 63:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB6(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SOUTH_DAKOTA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Alabama")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Birmingham")
	unit.setExperience(5,5)



###### US BBs Arrive 7 - Iowa, New Jersey, Jan '44 ######

def canTriggerUSBB7(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 72:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB7(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_IOWA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Iowa")
	unit.setExperience(10,10)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS New Jersey")
	unit.setExperience(10,10)

        # arrived late Jan '44
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER_2')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Canberra")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(5,5)

	# build 37: USS Tang (SS-306), commissioned 15 October 1943, at Pearl Harbor 8 January 1944, first patrol 22 January
	ww2LedSubmarine(player, plot, "USS Tang (Richard O'Kane)")


###### US BBs Arrive 8 - Wisconsin, Oct '44 ######

def canTriggerUSBB8(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 90:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB8(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_IOWA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Wisconsin")
	unit.setExperience(10,10)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Astoria")
	unit.setExperience(5,5)




###### US BBs Arrive 9 - Missouri, Texas, New York, 14 Dec '44 ######

def canTriggerUSBB9(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 93:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB9(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_IOWA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Missouri")
	unit.setExperience(10,10)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_PENNSYLVANIA')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Texas")
	unit.setExperience(2,2)
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS New York")
	unit.setExperience(2,2)
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Flint")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(5,5)


###### US BBs Arrive 10 - Arkansas, Jan '45 ######

def canTriggerUSBB10(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 96:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSBB10(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_PENNSYLVANIA')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Arkansas")
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Tuscaloosa")
	unit.setExperience(5,5)



###### US Carriers Arrive 1 - Hornet, Mar '42 ######

def canTriggerUSCV1(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 26:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV1(argsList):
	# build 30 (Tigran): the Doolittle raid. A human America gets the whole force at San Francisco (158,80). AI America
	# gets the Hornet group at its sea stack nearest Tokyo, or at Midway, Pearl Harbor or the old spot (163,73),
	# whichever is nearest; the DLL then sails the Hornet to the launch point east of Honshu (WW2_DOOLITTLE_LAUNCH) and
	# flies the B-25s at Tokyo or Osaka, which AI America sees for the raid's 6 turns. The raid succeeds when a B-25
	# gets past the interceptors over Tokyo or Osaka within those 6 turns, whatever its bombs hit (doWW2DoolittleStrike in
	# the DLL). It fails when all four are intercepted (doWW2DoolittleIntercepted). The computer tries Tokyo first.
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	iGameTurn = gc.getGame().getGameTurn()

	if player.isHuman():
		plot = gc.getMap().plot(158, 80)
	else:
		plot = ww2DoolittleSpawnPlot(player)
	CvUtil.pyPrint("WW2 Doolittle raid: the Hornet group appears at %d,%d on turn %d" % (plot.getX(), plot.getY(), iGameTurn))

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_YORKTOWN')
	hornet = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
	hornet.setName("USS Hornet")
	hornet.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	hornet.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_B25_SPECIAL')
	for i in range(4):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
		unit.setTransportUnit(hornet)
		unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Vincennes")
	unit.setExperience(5,5)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Nashville")
	unit.setExperience(2,2)

	# build 30: a destroyer of the Hornet's screen in place of the 53rd Submarine Division
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Balch")
	unit.setExperience(2,2)

	# headed to New Caledonia
	plot = gc.getMap().plot(158, 80)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_P40')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("8th Fighter Group")
	unit.setExperience(2,2)

	# assigned to 5 Air Force
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_B17')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("43rd Bombardment Group")
	unit.setExperience(2,2)

	szData = gc.getGame().getScriptData()
	if szData.find("<WW2_DOO_START=") == -1:
		gc.getGame().setScriptData(szData + "<WW2_DOO_START=%d>" % iGameTurn)
	if not player.isHuman():
		ww2DoolittleReveal(True)

def ww2PlotDistance(iX1, iY1, iX2, iY2):
	'the game\'s plotDistance (no map wrap here)'
	iDX = abs(iX1 - iX2)
	iDY = abs(iY1 - iY2)
	return max(iDX, iDY) + min(iDX, iDY) / 2

def ww2DoolittleSpawnPlot(player):
	'build 30: where AI America\'s Hornet group appears. Its sea stack (3 or more warships on a water tile) nearest Tokyo, or Midway, Pearl Harbor or 163,73 if nearer.'
	tTokyo = (66, 78)
	pBest = gc.getMap().plot(163, 73)
	for (x, y) in [(107, 70), (125, 63)]:
		pCity = gc.getMap().plot(x, y).getPlotCity()
		if not pCity.isNone() and pCity.getOwner() == player.getID():
			pBest = gc.getMap().plot(x, y)
			break
	iBest = ww2PlotDistance(pBest.getX(), pBest.getY(), tTokyo[0], tTokyo[1])
	(loopUnit, iter) = player.firstUnit(False)
	while loopUnit:
		pPlot = loopUnit.plot()
		if loopUnit.getDomainType() == DomainTypes.DOMAIN_SEA and pPlot.isWater():
			iDist = ww2PlotDistance(pPlot.getX(), pPlot.getY(), tTokyo[0], tTokyo[1])
			if iDist < iBest:
				iShips = 0
				for j in range(pPlot.getNumUnits()):
					u = pPlot.getUnit(j)
					if u.getOwner() == player.getID() and u.getDomainType() == DomainTypes.DOMAIN_SEA:
						iShips += 1
				if iShips >= 3:
					pBest = pPlot
					iBest = iDist
		(loopUnit, iter) = player.nextUnit(iter, False)
	return pBest

def ww2DoolittleReveal(bOn):
	'build 30: AI America sees Tokyo (66,78) and Osaka (63,76) during the raid. The tag keeps on and off paired, also across saves.'
	szTag = "<WW2_DOO_REVEAL>"
	szData = gc.getGame().getScriptData()
	if bOn == (szData.find(szTag) != -1):
		return
	iAmerica = CvUtil.findInfoTypeNum(gc.getCivilizationInfo, gc.getNumCivilizationInfos(), 'CIVILIZATION_AMERICA')
	iTeam = -1
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).getCivilizationType() == iAmerica:
			iTeam = gc.getPlayer(iPlayer).getTeam()
	if iTeam == -1:
		return
	iChange = -1
	if bOn:
		iChange = 1
	for (x, y) in [(66, 78), (63, 76)]:
		gc.getMap().plot(x, y).changeVisibilityCount(iTeam, iChange, -1)
	if bOn:
		gc.getGame().setScriptData(szData + szTag)
	else:
		gc.getGame().setScriptData(szData.replace(szTag, ""))
	CvUtil.pyPrint("WW2 Doolittle raid: Tokyo and Osaka %s for America" % (("hidden again", "revealed")[bOn]))



###### US Carriers Arrive 2 - Essex, May '43 ######

def canTriggerUSCV2(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 56:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Essex")
	unit.setExperience(5,5)


	team = gc.getTeam(player.getTeam())
	
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_REINFORCED_CARRIER_DECKS')) and team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANICAL_BOMBSIGHTS')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

	else:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DEVASTATOR')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)



###### WWII in the Pacific+ (Tigranes): Independence-class light carriers ######
# The Independence-class CVLs (Independence, Princeton, Belleau Wood, Cowpens, Monterey, Langley, Cabot,
# Bataan, San Jacinto) were cruiser hulls with a full air group of about 33 planes, twice an escort
# carrier's. They get the red Heavy Carrier promotion (one extra plane slot) plus a fighter and a torpedo
# bomber. Fighter and torpedo bomber follow the same rule as the Essex/Yorktown events: Hellcat and
# Avenger once America has Reinforced Carrier Decks and Mechanical Bombsights, else Wildcat and Devastator.
# Escort carriers keep their single fighter.
def giveIndependenceAirGroup(player, plot, carrier):
	carrier.setHasPromotion(gc.getInfoTypeForString("PROMOTION_HEAVY_CARRIER"), True)
	team = gc.getTeam(player.getTeam())
	if team.isHasTech(gc.getInfoTypeForString('TECH_REINFORCED_CARRIER_DECKS')) and team.isHasTech(gc.getInfoTypeForString('TECH_MECHANICAL_BOMBSIGHTS')):
		lPlanes = ['UNIT_HELLCAT', 'UNIT_AVENGER']
	else:
		lPlanes = ['UNIT_WILDCAT', 'UNIT_DEVASTATOR']
	for szPlane in lPlanes:
		unit = player.initUnit(gc.getInfoTypeForString(szPlane), plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

###### US Carriers Arrive 3 - Yorktown, July '43 ######

def canTriggerUSCV3(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 60:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Yorktown")
	unit.setExperience(5,5)


	team = gc.getTeam(player.getTeam())
	
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_REINFORCED_CARRIER_DECKS')) and team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANICAL_BOMBSIGHTS')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

	else:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DEVASTATOR')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)


	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Independence")
	unit.setExperience(2,2)
	giveIndependenceAirGroup(player, plot, unit)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Belleau Wood")
	unit.setExperience(2,2)
	giveIndependenceAirGroup(player, plot, unit)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Mobile")
	unit.setExperience(5,5)



###### US Carriers Arrive 4 - Lexington, Aug '43 ######

def canTriggerUSCV4(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 62:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV4(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Lexington")
	unit.setExperience(5,5)


	team = gc.getTeam(player.getTeam())
	
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_REINFORCED_CARRIER_DECKS')) and team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANICAL_BOMBSIGHTS')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

	else:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DEVASTATOR')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)


	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Princeton")
	unit.setExperience(2,2)
	giveIndependenceAirGroup(player, plot, unit)



###### US Carriers Arrive 5 - Bunker Hill, Oct '43 ######

def canTriggerUSCV5(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 66:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV5(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Bunker Hill")
	unit.setExperience(5,5)


	team = gc.getTeam(player.getTeam())
	
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_REINFORCED_CARRIER_DECKS')) and team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANICAL_BOMBSIGHTS')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

	else:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DEVASTATOR')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)


        # arrived at Pearl Harbor 19 September 1943
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Cowpens")
	unit.setExperience(2,2)
	giveIndependenceAirGroup(player, plot, unit)

        # arrived San Diego 4 October
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER_2')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Baltimore")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(5,5)



###### US Carriers Arrive 6 - Intrepid, Dec '43 ######

def canTriggerUSCV6(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 70:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV6(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Intrepid")
	unit.setExperience(5,5)


	team = gc.getTeam(player.getTeam())
	
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_REINFORCED_CARRIER_DECKS')) and team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANICAL_BOMBSIGHTS')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

	else:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DEVASTATOR')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

        # arrived 3 November 1943
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Oakland")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(5,5)

        # arrived 4 December '43
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Biloxi")
	unit.setExperience(5,5)

        # arrived Dec '43
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER_2')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Boston")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(5,5)


###### US Carriers Arrive 7 - Hornet, Wasp, March '44 ######

def canTriggerUSCV7(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 76:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV7(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Hornet")
	unit.setExperience(5,5)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Wasp")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

        # Reno was built in San Francisco and departed 14 April 1944 after a shakedown cruise
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Reno")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(5,5)



###### US Carriers Arrive 8 - Franklin, May '44 ######

def canTriggerUSCV8(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 79:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV8(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Franklin")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

        # arrived San Diego in April '44
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Miami")
	unit.setExperience(5,5)

	# build 37: USS Barb (SS-220), Atlantic in 1942-43, Pacific from September 1943; Eugene B. Fluckey took her on her
	# eighth patrol, from Pearl Harbor on 21 May 1944
	ww2LedSubmarine(player, plot, "USS Barb (Eugene B. Fluckey)")



###### US Carriers Arrive 9 - Ticonderoga, Hancock, Sep '44 ######

def canTriggerUSCV9(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 88:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV9(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Ticonderoga")
	unit.setExperience(5,5)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Hancock")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER_2')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_TRANSPORT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(2,2)


###### US Carriers Arrive 10 - Randolph, Bennington, Jan '45 ######

def canTriggerUSCV10(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 95:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV10(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Randolph")
	unit.setExperience(5,5)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Bennington")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLCAT')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)



###### US Carriers Arrive 11 - Shangri-La, Feb '45 ######

def canTriggerUSCV11(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 97:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV11(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Shangri-La")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)



###### US Carriers Arrive 12 - Bon Homme Richard, Mar '45 ######

def canTriggerUSCV12(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 100:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV12(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Bon Homme Richard")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER_2')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Quincy")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(5,5)



###### US Carriers Arrive 13 - Antietam, June '45 ######

def canTriggerUSCV13(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 105:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV13(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Antietam")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)



###### US Carriers Arrive 14 - Boxer, Aug '45 ######

def canTriggerUSCV14(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 109:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV14(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Boxer")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)



###### US Carriers Arrive 15 - Lake Champlain, Oct '45 ######

def canTriggerUSCV15(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 113:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV15(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Lake Champlain")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)



###### US Carriers Arrive 16 - Kearsarge, Midway, Oct-Nov '45 ######

def canTriggerUSCV16(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 114:
		if kTriggeredData.ePlayer == 1:
			return true

	return false


def applyUSCV16(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ESSEX')
	plot = gc.getMap().plot(163, 73)

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Kearsarge")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)


	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MIDWAY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("USS Midway")
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CORSAIR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_HELLDIVER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)



###### USA - Aftermath of Pearl Harbor ######

def canTriggerPHA(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() < 24:
		if kTriggeredData.ePlayer == 1:
			return true

	return false

def applyPHA(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	CyInterface().playGeneralSound("AS2D_FDR_INFAMY")

	plot = gc.getMap().plot(125, 63) # Pearl Harbor
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_B25')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("30th Bombardment Group")
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_FLAK')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("64th Coastal Artillery")
	unit.setExperience(2,2)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("97th Coastal Artillery")
	unit.setExperience(2,2)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("98th Coastal Artillery")
	unit.setExperience(2,2)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("251st Coastal Artillery")
	unit.setExperience(2,2)

	plot = gc.getMap().plot(133, 116) # Anchorage
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_P36')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("11th Fighter Squadron")
	ww2MacArthurStaysSelected() # build 32



###### Japan - Divine Wind ######

def canTriggerDivineWind(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	# build 30 (Tigran's T99 save, 20 Dec): X Day or Home Islands may already have given Divine Wind; the event
	# fired again at turn 111 and gave nothing
	iTech = gc.getInfoTypeForString('TECH_DIVINE_WIND')
	if iTech >= 0 and gc.getTeam(player.getTeam()).isHasTech(iTech):
		return false

	if gc.getGame().getGameTurn() < 72:
		return false

	# 49,55 - Manila
	# 49,60 - Aparri
	# 53,49 - Davao
	# 72,58 - Saipan
	# 93,50 - Kwajalein

	# Saipan and Kwajalein cannot be Japanese
	if (gc.getMap().plot(72,58).getPlotCity().getOwner() == 0) or (gc.getMap().plot(93,50).getPlotCity().getOwner() == 0):
		return false

	# At least one Philippine city must be in Allied hands
	# Technically this could trigger if a neutral power or Siam captured a city
	if (gc.getMap().plot(49,55).getPlotCity().getOwner() == 0) and (gc.getMap().plot(49,60).getPlotCity().getOwner() == 0) and (gc.getMap().plot(53,49).getPlotCity().getOwner() == 0):
		return false

	return true


def applyDivineWind(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_DIVINE_WIND')

	gc.getTeam(player.getTeam()).setHasTech(iTech, true, kTriggeredData.ePlayer, false, false)




###### British Ships Arrive 1 - January 1942 ######

def canTriggerUKships1(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 24:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ILLUSTRIOUS')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Indomitable")
	unit.setExperience(2,2)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_FULMAR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SWORDFISH')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)

	# Aircraft were already offloaded at Ceylon
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Hermes")
	unit.setExperience(2,2)

	# build 37 (Dec 7 audit): HMAS Hobart was in the Mediterranean on 7 December 1941 and reached Singapore on 3 January 1942
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMAS Hobart")
	unit.setExperience(4,4)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SUBMARINE')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(2,2)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 2 - Feb '42 ######

def canTriggerUKships2(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 25:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Newcastle")
	unit.setExperience(4,4)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Birmingham")
	unit.setExperience(4,4)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(2,2)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 3 - Mar '42 ######

def canTriggerUKships3(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 28:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	namedict = ["HMS Caradoc", "HMS Gambia", "HMS Dorsetshire"]
	for i in range(3):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(namedict[i])
		unit.setExperience(4,4)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(2,2)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 4 - Apr '42 ######

def canTriggerUKships4(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 29:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships4(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Devonshire")
	unit.setExperience(4,4)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_QUEEN_ELIZABETH')
	namedict = ["HMS Resolution", "HMS Ramillies", "HMS Royal Sovereign", "HMS Valiant"] # build 37: HMS Revenge starts at Trincomalee (at sea from Bombay to Colombo on 7 December 1941)
	for i in range(4):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(namedict[i])
		unit.setExperience(2,2)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 5 - May '42 ######

def canTriggerUKships5(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 31:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships5(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Hermione")
	unit.setExperience(4,4)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ILLUSTRIOUS')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Illustrious")
	unit.setExperience(2,2)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_FULMAR')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SWORDFISH')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 6 - Jan-Feb '43 ######

def canTriggerUKships6(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 48:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships6(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_QUEEN_ELIZABETH')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Renown")
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ILLUSTRIOUS')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Victorious")
	unit.setExperience(2,2)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SEAFIRE')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SWORDFISH')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 7 - Jun '43 ######

def canTriggerUKships7(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 58:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships7(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')	
	namedict = ["HMS Shropshire", "HMS Sussex", "HMS London"]
	for i in range(3):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(namedict[i])
		unit.setExperience(4,4)


	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 8 - Jan '44 ######

def canTriggerUKships8(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 72:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships8(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_QUEEN_ELIZABETH')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Queen Elizabeth")
	unit.setExperience(4,4)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Kenya")
	unit.setExperience(4,4)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Nigeria")
	unit.setExperience(4,4)

	namedict = ["HMS Tally-Ho", "HMS Templar", "HMS Taurus"] # build 19: was never defined, the event stopped after the first submarine
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SUBMARINE')
	for i in range(3):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(namedict[i])
		unit.setExperience(4,4)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 8a - Apr '44 ######

def canTriggerUKships8a(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 78:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships8a(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_KING_GEORGE_V')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("Richelieu")
	unit.setExperience(4,4)

	# build 36 (Tigran, 28 Dec 2026: "Make it two ships only but make sure BB doesn't sail alone"): the destroyer leader Le Fantasque
	# sails with her, a Destroyer II like her sister Le Triomphant (WW2Vichy.REINFORCEMENTS). No unit AI is given, so she gets her own,
	# UNITAI_RESERVE_SEA: a free escort by the DLL's rule (ww2IsFreeEscort), who joins Richelieu's group on the first move. Both pass
	# to France on turn 114 by these names (WW2Vichy.joinFrenchShips).
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER_2')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("Le Fantasque")
	unit.setExperience(4,4)

	# arrived May 1944
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Phoebe")
	unit.setExperience(2,2)
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 8b - Jul '44 ######

def canTriggerUKships8b(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 84:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships8b(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_KING_GEORGE_V')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Howe")
	unit.setExperience(8,8)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### WWII in the Pacific+ (Tigranes): Hellcats for HMS Indomitable, British Pacific Fleet ######
# In 1945 HMS Indomitable flew Hellcats (1839 and 1844 Squadrons) with the British Pacific Fleet at
# Palembang and Okinawa. Britain cannot build the Hellcat (it is America's unique unit), so this event
# hands over two. They go aboard Indomitable if she is still afloat and has room; any left over are
# based in the British city nearest to Ceylon.
def giveIndomitableHellcats(player, fallbackPlot):
	iHellcat = gc.getInfoTypeForString('UNIT_HELLCAT')
	iLeft = 2
	(loopUnit, iter) = player.firstUnit(False)
	while (loopUnit):
		if not loopUnit.isDead() and loopUnit.getNameNoDesc() == "HMS Indomitable" and loopUnit.getDomainType() == DomainTypes.DOMAIN_SEA:
			iSpace = loopUnit.cargoSpaceAvailable(gc.getInfoTypeForString('SPECIALUNIT_CV_FIGHTER'), DomainTypes.DOMAIN_AIR)
			for i in range(min(iLeft, iSpace)):
				unit = player.initUnit(iHellcat, loopUnit.getX(), loopUnit.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
				unit.setExperience(4,4)
				unit.setMoves(0)
				iLeft -= 1
			break
		(loopUnit, iter) = player.nextUnit(iter, False)
	if iLeft > 0:
		city = gc.getMap().findCity(fallbackPlot.getX(), fallbackPlot.getY(), player.getID(), TeamTypes.NO_TEAM, False, False, TeamTypes.NO_TEAM, DirectionTypes.NO_DIRECTION, CyCity())
		if city and not city.isNone():
			for i in range(iLeft):
				unit = player.initUnit(iHellcat, city.getX(), city.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
				unit.setExperience(4,4)
				unit.setMoves(0)

###### British Ships Arrive 8c - Dec '44 ######

def canTriggerUKships8c(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 93:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships8c(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_IMPLACABLE')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Indefatigable")
	unit.setExperience(8,8)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SEAFIRE')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)

	giveIndomitableHellcats(player, plot)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_KING_GEORGE_V')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS King George V")
	unit.setExperience(8,8)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Argonaut")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(2,2)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Euryalus")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Newfoundland")
	unit.setExperience(2,2)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Ceylon")
	unit.setExperience(2,2)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 9 - Jan '45 ######

def canTriggerUKships9(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 96:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships9(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Venerable")
	unit.setExperience(4,4)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Vengeance")
	unit.setExperience(4,4)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SEAFIRE')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CRUISER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Uganda")
	unit.setExperience(2,2)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Cleopatra")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_INTERCEPTION1"), True)
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

	namedict = ["HMS Shakespeare", "HMS Strongbow", "HMS Stygian"] # build 19: was never defined, the event stopped after the first submarine
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SUBMARINE')
	for i in range(3):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(namedict[i])
		unit.setExperience(4,4)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Ships Arrive 10 - Jun '45 ######

def canTriggerUKships10(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 105:
		if kTriggeredData.ePlayer == 2:
			return true

	return false


def applyUKships10(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11, 47) # Off Ceylon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_IMPLACABLE')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Implacable")
	unit.setExperience(8,8)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SEAFIRE')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(4,4)
	unit.setMoves(0)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_KING_GEORGE_V')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Duke of York")
	unit.setExperience(8,8)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("HMS Anson")
	unit.setExperience(8,8)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SUBMARINE')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### The Gurkhas (build 37) ######

# Build 37 (Tigran, 2 Jan 2027: "grant only 6 with listed names, on approximate historical forming dates bundled with other British
# reinforcements (no new event, just add mention in existing announcements), make them all start as Indian Infantry 45 units with new
# red Kukri promotion"). One battalion of each regiment whose men won the Victoria Cross in Burma: its name, its regiment and the
# drop that brings it. UK_LAND_1 to 4 are the British land reinforcements at Delhi below, CHINDITS is Orde Wingate's Chindits
# (CvWWIIEventManager.ww2ChinditsArrive). The regiment decides where the battalion goes at Indian independence (1947 Tripartite
# Agreement): the 2nd, 6th, 7th and 10th Gurkha Rifles went to the British Army, the others to the Indian Army.
WW2_GURKHA_BATTALIONS = (
	("1/7th Gurkha Rifles", 7, "UK_LAND_1"),		# Burma from 1942; Ganju Lama VC, Ningthoukhong, June 1944
	("2/5th Royal Gurkha Rifles", 5, "UK_LAND_1"),	# Burma from 1942; Gaje Ghale VC 1943, Netrabahadur Thapa and Agansing Rai VC 1944
	("3/2nd Gurkha Rifles", 2, "CHINDITS"),			# the first Chindit expedition, 1943; Bhanbhagta Gurung VC, March 1945
	("3/9th Gurkha Rifles", 9, "UK_LAND_2"),		# Chindits, 1944; Frank Blaker VC, Taungni, July 1944
	("3/6th Gurkha Rifles", 6, "UK_LAND_3"),		# Chindits, 1944; Tulbahadur Pun and Michael Allmand VC, Mogaung, June 1944
	("4/8th Gurkha Rifles", 8, "UK_LAND_4"))		# Lachhiman Gurung VC, Taungdaw, May 1945
WW2_GURKHA_BRITISH_REGIMENTS = (2, 6, 7, 10)
WW2_GURKHA_MARK = "<WW2_GURKHA:"

def ww2AddGurkhas(player, iX, iY, szDrop):
	'Build 37: the Gurkha battalions of one drop, as Indian Infantry \'45 with the Kukri promotion, their name and a mark with their regiment in the unit\'s script data. Returns how many.'
	iType = gc.getInfoTypeForString("UNIT_COLONIAL_INFANTRY_3")
	iKukri = gc.getInfoTypeForString("PROMOTION_KUKRI")
	if iType < 0 or not player.isAlive():
		return 0
	iCount = 0
	for (szName, iRegiment, szWhen) in WW2_GURKHA_BATTALIONS:
		if szWhen != szDrop:
			continue
		unit = player.initUnit(iType, iX, iY, UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(szName)
		if iKukri >= 0:
			unit.setHasPromotion(iKukri, True)
		unit.setScriptData("%s%d>" % (WW2_GURKHA_MARK, iRegiment))
		iCount += 1
		CvUtil.pyPrint("WW2 Gurkhas: the %s join the Commonwealth at (%d,%d), unit id %d" % (szName, iX, iY, unit.getID()))
	return iCount

def ww2GurkhaRegiment(pUnit):
	'Build 37: the regiment of a Gurkha battalion (its script data mark, else its name), -1 for any other unit.'
	szData = pUnit.getScriptData()
	i = szData.find(WW2_GURKHA_MARK)
	if i != -1:
		j = szData.find(">", i)
		try:
			return int(szData[i + len(WW2_GURKHA_MARK):j])
		except:
			pass
	szName = pUnit.getNameNoDesc()
	for (szBattalion, iRegiment, szWhen) in WW2_GURKHA_BATTALIONS:
		if szName == szBattalion:
			return iRegiment
	return -1

def ww2GurkhaStaysBritish(pUnit):
	'Build 37: True for a battalion of the 2nd, 6th, 7th or 10th Gurkha Rifles, which stay with the Commonwealth at Indian independence.'
	return ww2GurkhaRegiment(pUnit) in WW2_GURKHA_BRITISH_REGIMENTS

###### British Land Reinforcements - Late Dec '41 ######

def canTriggerUKland1(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() != 23:
		return false

	# Delhi cannot be Japanese
	if (gc.getMap().plot(6,70).getPlotCity().getOwner() == 0):
		return false

	return true


def applyUKland1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(6,70) # Delhi

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_BRITISH_INFANTRY')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("18th Infantry Division")
	unit.setExperience(2,2)
	ww2AddGurkhas(player, 6, 70, "UK_LAND_1") # build 37

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MACHINE_GUN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Land Reinforcements - Late Mar '42 ######

def canTriggerUKland1b(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() != 28:
		return false

	return true


def applyUKland1b(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	# Trincomalee cannot be Japanese
	if (gc.getMap().plot(11,49).getPlotCity().getOwner() != 0):
		plot = gc.getMap().plot(11,49)

		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ANZAC')	
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName("6th Australian Infantry Division")
		unit.setExperience(10,10)
	# if Trincomalee has fallen
	if (gc.getMap().plot(11,49).getPlotCity().getOwner() == 0):
		if (gc.getMap().plot(6,70).getPlotCity().getOwner() != 0): # Delhi
			plot = gc.getMap().plot(6,70) 

			iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ANZAC')	
			unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
			unit.setName("6th Australian Infantry Division")
			unit.setExperience(10,10)


	# Perth cannot be Japanese
	if (gc.getMap().plot(45,11).getPlotCity().getOwner() != 0):
		plot = gc.getMap().plot(45,11)

		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ANZAC')	
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName("7th Australian Infantry Division")
		unit.setExperience(10,10)
	# if Perth has fallen
	if (gc.getMap().plot(45,11).getPlotCity().getOwner() == 0):
		if (gc.getMap().plot(59,20).getPlotCity().getOwner() != 0): # Alice Springs
			plot = gc.getMap().plot(59,20) 

			iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ANZAC')	
			unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
			unit.setName("7th Australian Infantry Division")
			unit.setExperience(10,10)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MACHINE_GUN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Land Reinforcements - Apr '43 ######

def canTriggerUKland1c(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() != 54:
		return false

	return true


def applyUKland1c(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	# Perth cannot be Japanese
	if (gc.getMap().plot(45,11).getPlotCity().getOwner() != 0):
		plot = gc.getMap().plot(45,11)

		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ANZAC')	
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName("9th Australian Infantry Division")
		unit.setExperience(16,16)
	# if Perth has fallen
	if (gc.getMap().plot(45,11).getPlotCity().getOwner() == 0):
		if (gc.getMap().plot(59,20).getPlotCity().getOwner() != 0): # Alice Springs
			plot = gc.getMap().plot(59,20) 

			iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ANZAC')	
			unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
			unit.setName("9th Australian Infantry Division")
			unit.setExperience(16,16)

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MACHINE_GUN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Land Reinforcements - Aug '43 ######

def canTriggerUKland2(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() != 62:
		return false

	# Delhi cannot be Japanese
	if (gc.getMap().plot(6,70).getPlotCity().getOwner() == 0):
		return false

	return true


def applyUKland2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(6,70) # Delhi

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_BRITISH_INFANTRY_2')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("81st West African Division")
	unit.setExperience(4,4)
	ww2AddGurkhas(player, 6, 70, "UK_LAND_2") # build 37

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MACHINE_GUN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Land Reinforcements - Nov '43 ######

def canTriggerUKland3(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() != 67:
		return false

	# Delhi cannot be Japanese
	if (gc.getMap().plot(6,70).getPlotCity().getOwner() == 0):
		return false

	return true


def applyUKland3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(6,70) # Delhi

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_COLONIAL_INFANTRY_2')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("5th Indian Division")
	unit.setExperience(13,13)
	ww2AddGurkhas(player, 6, 70, "UK_LAND_3") # build 37

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MACHINE_GUN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### British Land Reinforcements - Aug '44 ######

def canTriggerUKland4(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() != 86:
		return false

	# Delhi cannot be Japanese
	if (gc.getMap().plot(6,70).getPlotCity().getOwner() == 0):
		return false

	return true


def applyUKland4(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(6,70) # Delhi

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_BRITISH_INFANTRY_2')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("11th East African Division")
	unit.setExperience(4,4)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("82nd West African Division")
	unit.setExperience(4,4)
	ww2AddGurkhas(player, 6, 70, "UK_LAND_4") # build 37

	player = gc.getPlayer(3)
	plot = gc.getMap().plot(23, 68)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MACHINE_GUN')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CITY_SPECIAL, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(10,10)

###### Japan - Home Islands Reinforcements ######

def canTriggerHI1(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "HI1"): # build 30 console test (Army-Navy rivalry)
		return True
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() < 72:
		return false

	# Iwo Jima cannot be Japanese
	if (gc.getMap().plot(68,67).getPlotCity().getOwner() == 0):
		return false

	# Tokyo must be Japanese
	if (gc.getMap().plot(66,78).getPlotCity().getOwner() != 0):
		return false

	return true


def applyHI1(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	team = gc.getTeam(player.getTeam())

	plot = gc.getMap().plot(66, 78) # Tokyo
	# build 29: without Assault Rifles iUnitType was never set and the event failed (game 5, turn 98)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE')
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_ASSAULT_RIFLES')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE_2')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANIZED_WAVE')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE_3')

	for i in range(4):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)

	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_DIVINE_WIND')
	if not team.isHasTech(iTech):
		gc.getTeam(player.getTeam()).setHasTech(iTech, true, kTriggeredData.ePlayer, false, false)



###### Japan - Home Islands Reinforcements ######

def canTriggerHI2(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "HI2"): # build 30 console test (Army-Navy rivalry)
		return True
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() < 72:
		return false

	# Okinawa cannot be Japanese
	if (gc.getMap().plot(55,68).getPlotCity().getOwner() == 0):
		return false

	# Tokyo must be Japanese
	if (gc.getMap().plot(66,78).getPlotCity().getOwner() != 0):
		return false

	return true


def applyHI2(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	team = gc.getTeam(player.getTeam())
	plot = gc.getMap().plot(66, 78) # Tokyo
	# build 29: game 7 hit this event before Assault Rifles, iUnitType was unset and the event failed (no units, no Divine Wind)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_ASSAULT_RIFLES')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE_2')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANIZED_WAVE')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE_3')

	for i in range(6):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)


	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_DIVINE_WIND')
	if not team.isHasTech(iTech):
		gc.getTeam(player.getTeam()).setHasTech(iTech, true, kTriggeredData.ePlayer, false, false)




###### Japan - X Day ######

def canTriggerJapanXDay(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	# removed for now to prevent early landing exploit
	#if gc.getGame().getGameTurn() < 72:
		#return false

	# if any home island city falls, trigger
	# WWII in the Pacific+ (Tigran, build 29): Saipan (72,58) counts as a home island too. Build 32: and Niigata (66,81)
	if (gc.getMap().plot(72,58).getPlotCity().getOwner() == 0) and (gc.getMap().plot(66,78).getPlotCity().getOwner() == 0) and (gc.getMap().plot(59,77).getPlotCity().getOwner() == 0) and (gc.getMap().plot(57,75).getPlotCity().getOwner() == 0) and (gc.getMap().plot(63,76).getPlotCity().getOwner() == 0) and (gc.getMap().plot(68,82).getPlotCity().getOwner() == 0) and (gc.getMap().plot(66,81).getPlotCity().getOwner() == 0) and (gc.getMap().plot(68,88).getPlotCity().getOwner() == 0) and (gc.getMap().plot(71,87).getPlotCity().getOwner() == 0):
		return false

	return true


def applyJapanXDay(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	team = gc.getTeam(player.getTeam())
	plot = gc.getMap().plot(65, 79)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_ASSAULT_RIFLES')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE_2')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANIZED_WAVE')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_NIPPONESE_3')

	for i in range(10):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)


	iTech = CvUtil.findInfoTypeNum(gc.getTechInfo, gc.getNumTechInfos(), 'TECH_DIVINE_WIND')
	if not team.isHasTech(iTech):
		gc.getTeam(player.getTeam()).setHasTech(iTech, true, kTriggeredData.ePlayer, false, false)




###### Russia - August Storm ######

def canTriggerAugustStorm(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() != 109:
		return false

	# build 32: not when Japan has already lost and the game goes on after "one more turn"
	if WW2Surrender.hasSurrendered():
		return false

	return true


def applyAugustStorm(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	gc.getTeam(gc.getPlayer(5).getTeam()).declareWar(gc.getPlayer(0).getTeam(), false, WarPlanTypes.WARPLAN_TOTAL)

	# Activate the immobile garrisons in Manchuria
	iGarP = gc.getInfoTypeForString("PROMOTION_GARRISON")

	pPlot = gc.getMap().plot(52, 88) # Hsinking
	for i in range(pPlot.getNumUnits()):
		unit = pPlot.getUnit(i)
		if unit.isHasPromotion(iGarP):
			unit.setHasPromotion(iGarP, False)

	pPlot = gc.getMap().plot(54, 90) # Harbin
	for i in range(pPlot.getNumUnits()):
		unit = pPlot.getUnit(i)
		if unit.isHasPromotion(iGarP):
			unit.setHasPromotion(iGarP, False)

	pPlot = gc.getMap().plot(51, 93) # Qiqihar (Nunkiang before build 31, Heihe in build 31)
	for i in range(pPlot.getNumUnits()):
		unit = pPlot.getUnit(i)
		if unit.isHasPromotion(iGarP):
			unit.setHasPromotion(iGarP, False)

	pPlot = gc.getMap().plot(41, 86) # Kalgan
	for i in range(pPlot.getNumUnits()):
		unit = pPlot.getUnit(i)
		if unit.isHasPromotion(iGarP):
			unit.setHasPromotion(iGarP, False)

	pPlot = gc.getMap().plot(47, 86) # Rehe
	for i in range(pPlot.getNumUnits()):
		unit = pPlot.getUnit(i)
		if unit.isHasPromotion(iGarP):
			unit.setHasPromotion(iGarP, False)

	pPlot = gc.getMap().plot(51, 86) # Mukden (build 30)
	for i in range(pPlot.getNumUnits()):
		unit = pPlot.getUnit(i)
		if unit.isHasPromotion(iGarP):
			unit.setHasPromotion(iGarP, False)

	# Red Army (build 30): the same 70 units as before, split over the three real fronts of August 1945
	# instead of two big stacks in the north and east. Transbaikal Front from Mongolia toward Rehe, Mukden
	# and Hsinking (the main blow); 2nd Far Eastern Front across the Amur; 1st Far Eastern Front from Primorye.
	player = gc.getPlayer(5)
	lFronts = (
		((44, 93), (('UNIT_T34', 4, 17), ('UNIT_IS_2', 2, 10), ('UNIT_RED_INFANTRY_3', 16, 10), ('UNIT_MOBILE_ARTILLERY', 3, 10), ('UNIT_PE2', 2, 10), ('UNIT_LA7', 1, 10), ('UNIT_YAK9', 1, 10))), # Transbaikal, east of Choibalsan
		((52, 97), (('UNIT_RED_INFANTRY_3', 8, 10), ('UNIT_MOBILE_ARTILLERY', 1, 10))), # 2nd Far Eastern, on the Amur south of Blagoveshchensk, toward Qiqihar
		((52, 100), (('UNIT_LA7', 1, 10), ('UNIT_YAK9', 1, 10))), # 2nd Far Eastern air, by Blagoveshchensk
		((60, 87), (('UNIT_PE2', 2, 10), ('UNIT_LA7', 2, 10), ('UNIT_YAK9', 2, 10), ('UNIT_IS_2', 2, 10))), # 1st Far Eastern, Vladivostok
		((56, 84), (('UNIT_T34', 4, 17), ('UNIT_RED_INFANTRY_3', 16, 10), ('UNIT_MOBILE_ARTILLERY', 2, 10))), # 1st Far Eastern, toward Korea
	)
	for (iX, iY), lUnits in lFronts:
		for szUnit, iCount, iXP in lUnits:
			iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), szUnit)
			for i in range(iCount):
				unit = player.initUnit(iUnitType, iX, iY, UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
				unit.setExperience(iXP, iXP)


def getHelpAugustStorm(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_AUGUST_STORM_HELP", ())

	return szHelp



######## Quest - Guadalcanal ###########

WW2_GUADALCANAL = (87, 34)
WW2_GUADALCANAL_LAST_TURN = 49 # the quest is decided on this turn

def canTriggerGuadalcanal(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	# WWII in the Pacific+ (Tigranes, build 27): turns 37-44 (was 37-40), so a late Manila still counts
	if gc.getGame().getGameTurn() < 37 or gc.getGame().getGameTurn() > 44:
		return false

        # Don't trigger this for players other than Japan, America, and England
	if kTriggeredData.ePlayer > 2:
		return false

	# WWII in the Pacific+ (Tigranes, build 27): Japan holds Manila OR Singapore (was AND: Singapore was
	# Japanese by turn 40 in 0 of 5 build 26 games, so the quest almost never started)
	if gc.getMap().plot(49,55).getOwner() != 0 and gc.getMap().plot(34,43).getOwner() != 0:
		return false

	return true


def getHelpGuadalcanal1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_GUADALCANAL_HELP_1", ())

	return szHelp


# WWII in the Pacific+ (Tigranes, build 16): note in the game's script data that the Guadalcanal quest
# started, so the Black Cats rule (CvWWIIEventManager.ww2BlackCats, turn 49) knows the quest was fought.
def applyGuadalcanal1(argsList):
	if not ww2EventDone("WW2_GUADALCANAL_QUEST"):
		ww2SetEventDone("WW2_GUADALCANAL_QUEST")


def canTriggerGuadalcanalDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() != 49:
		return false

	if (gc.getMap().plot(87, 34).getPlotCity().getOwner() != kTriggeredData.ePlayer):
		return false
			
	return true


# WWII in the Pacific+ (Tigranes, build 35; Tigran, 28 Dec 2026: "it bothers me that if Guadalcanal gets recaptured
# after the quest nothing is reversed"): the permanent hammer loss is gone. The winner gets an Airbase and two planes
# at Guadalcanal at once and radar for its patrol planes (Japan: every Jake; the Allies: every Catalina; both in
# CvWWIIEventManager.ww2BlackCats), and from the next turn the Convoy Sunk odds follow whoever holds the island
# (ww2ConvoyPercent below).
def applyGuadalcanalDone(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer == 0:
		lPlanes = (('UNIT_A6M2_ZERO', UnitAITypes.UNITAI_DEFENSE_AIR), ('UNIT_BETTY', UnitAITypes.UNITAI_ATTACK_AIR))
	else:
		lPlanes = (('UNIT_WILDCAT', UnitAITypes.UNITAI_DEFENSE_AIR), ('UNIT_DAUNTLESS', UnitAITypes.UNITAI_ATTACK_AIR))

	# a human answers the popup a little later: no Airbase and planes if the city has fallen in between
	if ww2OwnsCity(kTriggeredData.ePlayer, WW2_GUADALCANAL):
		plot = gc.getMap().plot(WW2_GUADALCANAL[0], WW2_GUADALCANAL[1])
		plot.getPlotCity().setNumRealBuilding(gc.getInfoTypeForString("BUILDING_AIRPORT"), 1)
		for szUnit, eUnitAI in lPlanes:
			iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), szUnit)
			unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), eUnitAI, DirectionTypes.DIRECTION_SOUTH)
			unit.finishMoves()
	CvUtil.pyPrint("WW2 turn %d: Guadalcanal quest won by player %d" % (gc.getGame().getGameTurn(), kTriggeredData.ePlayer))


# every Jake gets radar (+1 sight), now and when built (CvWWIIEventManager.onUnitBuilt): Japan holds Midway on
# turn 40, or Guadalcanal at the end of its quest (build 35)
def ww2GiveJakeRadar():
	if ww2EventDone("WW2_JAKE_RADAR"):
		return
	ww2SetEventDone("WW2_JAKE_RADAR")
	iJake = gc.getInfoTypeForString("UNIT_JAKE")
	iRadar = gc.getInfoTypeForString("PROMOTION_RADAR")
	for iPlayer in range(gc.getMAX_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if not pPlayer.isAlive():
			continue
		(loopUnit, iter) = pPlayer.firstUnit(False)
		while (loopUnit):
			if loopUnit.getUnitType() == iJake:
				loopUnit.setHasPromotion(iRadar, True)
			(loopUnit, iter) = pPlayer.nextUnit(iter, False)


def getHelpGuadalcanalDone(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	if kTriggeredData.ePlayer == 0:	
		szHelp = localText.getText("TXT_KEY_EVENT_GUADALCANAL_DONE_HELP_1", ())

	elif kTriggeredData.ePlayer == 1 or kTriggeredData.ePlayer == 2:	
		szHelp = localText.getText("TXT_KEY_EVENT_GUADALCANAL_DONE_HELP_2", ())

	return szHelp



#### Quest - Midway ###########

def canTriggerMidway(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() < 27:
		return false

        # Don't trigger this for players other than Japan, America
	if kTriggeredData.ePlayer > 1:
		return false

	# WWII in the Pacific+ (Tigranes, build 27): no longer kept off when Japan holds Pearl Harbor or Hilo

	return true


# WWII in the Pacific+ (Tigranes, build 27): where a quest reward appears: the usual city if the player still owns
# it, else its current capital (a ship only if the capital is on the coast); None if neither
def ww2QuestRewardPlot(iPlayer, iX, iY, bShip):
	pPlot = gc.getMap().plot(iX, iY)
	if pPlot.isCity() and pPlot.getOwner() == iPlayer:
		return pPlot
	pCapital = gc.getPlayer(iPlayer).getCapitalCity()
	if pCapital is None or pCapital.isNone():
		return None
	if bShip and not pCapital.isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN()):
		return None
	return pCapital.plot()


def getHelpMidway1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_MIDWAY_HELP_1", ())

	return szHelp


# WWII in the Pacific+ (Tigranes, build 30; Tigran, 21 Dec 2026): "no fight no reward". Checked on turn 40.
# A fight = any air attack at Midway (107,70) or next to it on turns 27-40 (the DLL notes <WW2_MIDWAY_FIGHT>);
# recon does not count. Then:
#  1 Japan holds Midway: Japan gets Attu and Kiska from America with a Garrison '41 each, and every Jake gets
#    radar (+1 sight), also those built later. America gets nothing, even if Japan lost carriers on the way.
#  2 America holds Midway and none of the Kido Butai's six fleet carriers was lost: Japan gets the Light Carrier
#    and the Zero ("the Americans lost a golden opportunity").
#  3 America holds Midway and one or more of the six were lost: America gets the Light Carrier, the Wildcat and a
#    PBY Catalina.
# No fight, or Midway held by someone else: no reward (the end of turn 40 tells everyone so).
WW2_MIDWAY_TURN = 40
WW2_KB_CARRIER_NAMES = ("IJN Akagi", "IJN Kaga", "IJN Soryu", "IJN Hiryu", "IJN Shokaku", "IJN Zuikaku")

def ww2KidoButaiCarriersLost():
	'Build 30: how many of the six Kido Butai fleet carriers noted at game start are gone. A carrier whose id is gone counts as alive if a Japanese unit still has its name (an upgrade). Old saves without the note: counted by name.'
	szData = gc.getGame().getScriptData()
	pJapan = gc.getPlayer(0)
	lAlive = []
	(loopUnit, iter) = pJapan.firstUnit(False)
	while loopUnit:
		if loopUnit.getNameKey() in WW2_KB_CARRIER_NAMES:
			lAlive.append(loopUnit.getNameKey())
		(loopUnit, iter) = pJapan.nextUnit(iter, False)
	iStart = szData.find("<WW2_KB_CARRIERS:")
	if iStart == -1:
		iLost = 0
		for szName in WW2_KB_CARRIER_NAMES:
			if szName not in lAlive:
				iLost += 1
		return iLost
	szList = szData[iStart + 17:szData.find(">", iStart)]
	iLost = 0
	for szID in szList.split(","):
		try:
			iID = int(szID)
		except:
			continue
		pUnit = pJapan.getUnit(iID)
		if pUnit.isNone() or pUnit.isDead():
			iLost += 1
	# an id lost to an upgrade: the name lives on
	iLost = max(0, min(iLost, len(WW2_KB_CARRIER_NAMES) - len(lAlive)))
	return iLost

def ww2MidwayOutcome():
	'Build 30: 0 no reward, 1 Japan captured Midway, 2 Japan rewarded (no carrier lost), 3 America rewarded (carriers lost).'
	if gc.getGame().getScriptData().find("<WW2_MIDWAY_FIGHT>") == -1:
		return 0
	pPlot = gc.getMap().plot(107, 70)
	if not pPlot.isCity():
		return 0
	iOwner = pPlot.getPlotCity().getOwner()
	if iOwner == 0:
		return 1
	if iOwner != 1:
		return 0
	if ww2KidoButaiCarriersLost() == 0:
		return 2
	return 3

def canTriggerMidwayDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() != WW2_MIDWAY_TURN: # build 30: turn 40 (Early Sep 1942), was 35
		return false

	iOutcome = ww2MidwayOutcome()
	if iOutcome in (1, 2):
		return kTriggeredData.ePlayer == 0
	if iOutcome == 3:
		return kTriggeredData.ePlayer == 1
	return false


def applyMidwayDone(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	szData = gc.getGame().getScriptData()
	if szData.find("<WW2_MIDWAY_DONE>") != -1:
		return
	gc.getGame().setScriptData(szData + "<WW2_MIDWAY_DONE>")
	iOutcome = ww2MidwayOutcome()

	# WWII in the Pacific+ (Tigranes, build 27): Tokyo or San Francisco, else the current capital if it is on the coast
	plot = None
	if kTriggeredData.ePlayer == 0:
		plot = ww2QuestRewardPlot(0, 66, 78, True)
	elif kTriggeredData.ePlayer == 1:
		plot = ww2QuestRewardPlot(1, 158, 80, True)

	if kTriggeredData.ePlayer == 0 and iOutcome == 1:
		# the Aleutians: Attu and Kiska from America, a Garrison '41 in each (Dutch Harbor stays American)
		iGarrison = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_MACHINE_GUN')
		lGot = []
		for (iX, iY) in ((97, 101), (101, 100)):
			pPlot = gc.getMap().plot(iX, iY)
			if not pPlot.isCity():
				continue
			pCity = pPlot.getPlotCity()
			if pCity.getOwner() == 1:
				szName = pCity.getName()
				player.acquireCity(pCity, False, True)
				WW2CityClaims.ww2CityClaims(pPlot, 0, "Midway quest") # build 30: the Kiska radar tile goes with Kiska
				lGot.append(szName)
			if pPlot.isCity() and pPlot.getPlotCity().getOwner() == 0:
				unit = player.initUnit(iGarrison, iX, iY, UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
		ww2GiveJakeRadar() # now and when built (onUnitBuilt)
		CvUtil.pyPrint("WW2 turn %d: Midway quest: Japan holds Midway; Aleutians %s; Jakes get radar" % (gc.getGame().getGameTurn(), ", ".join(lGot)))

	elif kTriggeredData.ePlayer == 0 and iOutcome == 2 and plot is not None:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(4,4)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_A6M2_ZERO')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(4,4)
		unit.setMoves(0)
		CvUtil.pyPrint("WW2 turn %d: Midway quest: Midway American, no Kido Butai carrier lost: Japan gets a Light Carrier and a Zero" % gc.getGame().getGameTurn())

	elif kTriggeredData.ePlayer == 1 and iOutcome == 3 and plot is not None:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(4,4)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(4,4)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_RECON_PLANE')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes(gc.getUnitInfo(iUnitType).getDefaultUnitAIType()), DirectionTypes.DIRECTION_SOUTH)
		unit.setMoves(0)
		if gc.getGame().getScriptData().find("<WW2_BLACK_CATS>") != -1:
			unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
		CvUtil.pyPrint("WW2 turn %d: Midway quest: Kido Butai carriers lost (%d): America gets a Light Carrier, a Wildcat and a Catalina" % (gc.getGame().getGameTurn(), ww2KidoButaiCarriersLost()))


def getHelpMidwayDone1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	# build 30: the help names the outcome that fired
	iOutcome = ww2MidwayOutcome()
	if iOutcome == 1:
		return localText.getText("TXT_KEY_EVENT_MIDWAY_DONE_HELP_CAPTURE", ())
	if iOutcome == 2:
		return localText.getText("TXT_KEY_EVENT_MIDWAY_DONE_HELP_JAPAN", ())
	return localText.getText("TXT_KEY_EVENT_MIDWAY_DONE_HELP_1", ())



######## Quest - Liberation of the Philippines ###########

def canTriggerReturnToManila(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	# WWII in the Pacific+ (Tigranes, build 27): turns 71-84 (was 71-80)
	if gc.getGame().getGameTurn() < 71 or gc.getGame().getGameTurn() > 84:
		return false

        # Japan must still own Manila
	if (gc.getMap().plot(49,55).getPlotCity().getOwner() != 0):
		return false

        # Don't bother if Japan has already lost Tokyo
	if (gc.getMap().plot(66,78).getPlotCity().getOwner() != 0):
		return false

	# WWII in the Pacific+ (Tigranes, build 27): Japan has lost at least one of Kwajalein, Saipan, Midway and
	# Guadalcanal (was: all four; Kwajalein stayed Japanese in 4 of 5 build 26 games, so it never started)
	bLostOne = False
	for (iX, iY) in ((93,50), (72,58), (107,70), (87,34)):
		if gc.getMap().plot(iX, iY).getOwner() != 0:
			bLostOne = True
	if not bLostOne:
		return false

        # Only Japan and America
	if kTriggeredData.ePlayer > 1:
		return false

	return true


def getHelpReturnToManila1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_RETURN_TO_PHILIPPINES_HELP_1", ())

	return szHelp


# WWII in the Pacific+ (Tigranes, build 35; Tigran, 28 Dec 2026: "help AI America by giving them Leyte for free when
# quest fires, making it staging ground for Manila task force. Relocate some suitable land and air units from anywhere
# on the map"). When the quest begins, for Japan or for America, a computer America gets LEYTE (53,53) and a force from
# its other cities: 4 landing troops, 1 artillery, 1 city defender, and planes (fighters and bombers in turn) up to
# Leyte's air capacity, 4 at most. A unit is taken only from an American city that keeps 2 other land defenders, never
# an Immobile Garrison, MacArthur, one aboard a ship or one more than half damaged; the biggest garrisons give first.
# The units of other nations in Leyte go to their own nearest city (not Manila), ships to a coastal one; with none
# they are lost. The DLL then makes Manila the first target of America's task forces, with Leyte as their port
# (<WW2_LEYTE_STAGING> in the game script data; CvWW2TaskForce). Once per game. Cost: one pass over America's units,
# once.
WW2_LEYTE = (53, 53)
WW2_MANILA = (49, 55)

def ww2LeyteMoveOut(pPlot):
	'Units of other nations than America on Leyte go to their own nearest city. Returns how many moved and how many were lost.'
	lUnits = [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]
	iMoved = 0
	iLost = 0
	for unit in lUnits:
		if unit.isNone() or unit.getOwner() == 1 or unit.isCargo():
			continue
		pOwner = gc.getPlayer(unit.getOwner())
		pBest = None
		iBest = -1
		(pLoopCity, iter) = pOwner.firstCity(False)
		while pLoopCity:
			tXY = (pLoopCity.getX(), pLoopCity.getY())
			if tXY != WW2_LEYTE and tXY != WW2_MANILA and (unit.getDomainType() != DomainTypes.DOMAIN_SEA or pLoopCity.isCoastal(20)):
				iDistance = plotDistance(tXY[0], tXY[1], pPlot.getX(), pPlot.getY())
				if iBest < 0 or iDistance < iBest:
					iBest = iDistance
					pBest = pLoopCity
			(pLoopCity, iter) = pOwner.nextCity(iter, False)
		if pBest is None:
			unit.kill(False, PlayerTypes.NO_PLAYER)
			iLost += 1
		else:
			unit.setXY(pBest.getX(), pBest.getY(), False, True, True)
			WW2AirRoom.note(unit) # build 36
			iMoved += 1
	return (iMoved, iLost)

def ww2LeyteForce(pLeyte):
	'Moves a force from the other American cities to Leyte. Returns a list of the unit names, for the log.'
	pUS = gc.getPlayer(1)
	iGarrison = gc.getInfoTypeForString("PROMOTION_GARRISON")
	iMacArthur = gc.getInfoTypeForString("UNIT_MACARTHUR")
	dDefenders = {}
	lCandidates = []
	(pLoopCity, iter) = pUS.firstCity(False)
	while pLoopCity:
		pPlot = pLoopCity.plot()
		if (pLoopCity.getX(), pLoopCity.getY()) != WW2_LEYTE:
			iKey = pPlot.getX() * 1000 + pPlot.getY()
			iDefenders = 0
			for j in range(pPlot.getNumUnits()):
				unit = pPlot.getUnit(j)
				if unit.isNone() or unit.getOwner() != 1 or unit.isCargo():
					continue
				if unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canDefend(pPlot):
					iDefenders += 1
				if unit.getUnitType() == iMacArthur or unit.getDamage() > 50 or unit.getImmobileTimer() > 0:
					continue
				if iGarrison >= 0 and unit.isHasPromotion(iGarrison):
					continue
				lCandidates.append((iKey, unit))
			dDefenders[iKey] = iDefenders
		(pLoopCity, iter) = pUS.nextCity(iter, False)

	lNoPlanes = [gc.getInfoTypeForString(sz) for sz in ("UNIT_RECON_PLANE", "UNIT_AIRSHIP", "UNIT_B25_SPECIAL")]
	def ww2Kind(unit):
		info = gc.getUnitInfo(unit.getUnitType())
		iAI = unit.getUnitAIType()
		if unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canFight():
			if info.getUnitCombatType() == gc.getInfoTypeForString("UNITCOMBAT_SIEGE"):
				return "artillery"
			if iAI == UnitAITypes.UNITAI_CITY_DEFENSE:
				return "defender"
			if info.getInterceptionProbability() < 10 and iAI in (UnitAITypes.UNITAI_ATTACK, UnitAITypes.UNITAI_ATTACK_CITY, UnitAITypes.UNITAI_COUNTER):
				return "troop"
		# planes have no ground strength, so canFight() is always false for them (the Leyte gift of 28 Dec 2026 moved no
		# planes for that reason): their strength is airBaseCombatStr. No scouts, airships or the Doolittle B-25.
		elif unit.getDomainType() == DomainTypes.DOMAIN_AIR and unit.airBaseCombatStr() > 0 and unit.getUnitType() not in lNoPlanes:
			if iAI == UnitAITypes.UNITAI_DEFENSE_AIR and info.getInterceptionProbability() > 0:
				return "fighter"
			if iAI == UnitAITypes.UNITAI_ATTACK_AIR:
				return "bomber"
		return None

	iAir = min(4, max(0, pLeyte.getAirUnitCapacity(pUS.getTeam()) - pLeyte.plot().countNumAirUnits(pUS.getTeam())))
	lWant = ["troop", "troop", "troop", "troop", "artillery", "defender"]
	for i in range(iAir):
		lWant.append(("fighter", "bomber")[i % 2])
	lMoved = []
	for szKind in lWant:
		# the unit of this kind from the city with the most land defenders left; land units only where 2 more stay
		pBest = None
		iBestKey = -1
		for (iKey, unit) in lCandidates:
			if unit.isNone() or unit.getOwner() != 1 or (unit.getX(), unit.getY()) == WW2_LEYTE or ww2Kind(unit) != szKind:
				continue
			bLand = (unit.getDomainType() == DomainTypes.DOMAIN_LAND)
			if bLand and dDefenders[iKey] <= 2:
				continue
			if pBest is None or dDefenders[iKey] > dDefenders[iBestKey]:
				pBest = unit
				iBestKey = iKey
		if pBest is None:
			continue
		if pBest.getDomainType() == DomainTypes.DOMAIN_LAND and pBest.canDefend(pBest.plot()):
			dDefenders[iBestKey] -= 1
		szFrom = gc.getMap().plot(pBest.getX(), pBest.getY()).getPlotCity().getName()
		pBest.setXY(WW2_LEYTE[0], WW2_LEYTE[1], False, True, True)
		lMoved.append("%s %s from %s" % (szKind, pBest.getName(), szFrom))
	return lMoved

def applyReturnToManila(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	szData = gc.getGame().getScriptData()
	if szData.find("<WW2_LEYTE_DONE>") != -1:
		return
	gc.getGame().setScriptData(szData + "<WW2_LEYTE_DONE>")
	iTurn = gc.getGame().getGameTurn()
	pUS = gc.getPlayer(1)
	if not pUS.isAlive() or pUS.isHuman():
		CvUtil.pyPrint("WW2 turn %d: Return to the Philippines begins; no Leyte gift (America is human or gone)" % iTurn)
		return
	pPlot = gc.getMap().plot(WW2_LEYTE[0], WW2_LEYTE[1])
	if not pPlot.isCity():
		CvUtil.pyPrint("WW2 turn %d: Return to the Philippines begins; no city on Leyte, no gift" % iTurn)
		return
	iOwner = pPlot.getPlotCity().getOwner()
	szOut = ""
	if iOwner != 1:
		if not gc.getTeam(pUS.getTeam()).isAtWar(gc.getPlayer(iOwner).getTeam()):
			CvUtil.pyPrint("WW2 turn %d: Return to the Philippines begins; Leyte is held by friendly player %d, no gift" % (iTurn, iOwner))
			return
		(iMoved, iLost) = ww2LeyteMoveOut(pPlot)
		pUS.acquireCity(pPlot.getPlotCity(), False, True)
		WW2CityClaims.ww2CityClaims(pPlot, 1, "Leyte staging ground")
		szOut = "; Leyte handed over by player %d, %d of its units withdrew, %d lost" % (iOwner, iMoved, iLost)
	if not pPlot.isCity() or pPlot.getPlotCity().getOwner() != 1:
		CvUtil.pyPrint("WW2 turn %d: Return to the Philippines begins; Leyte hand-over failed" % iTurn)
		return
	lMoved = ww2LeyteForce(pPlot.getPlotCity())
	gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_LEYTE_STAGING>")
	CvUtil.pyPrint("WW2 turn %d: Return to the Philippines begins: Leyte is America's staging ground for Manila%s; %d units moved in: %s" % (iTurn, szOut, len(lMoved), ", ".join(lMoved)))
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive() and gc.getPlayer(iPlayer).isHuman():
			CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_WW2_LEYTE_STAGING", ()), "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", gc.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT"), WW2_LEYTE[0], WW2_LEYTE[1], True, True)


def canTriggerReturnToManilaDone(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	# WWII in the Pacific+ (build 30, MacArthur; Tigran: "If Manila captured by Dutch or British it is still his
	# victory"): when the Allies retake Manila the DLL marks the game "<WW2_MAC_RETURNED>" and fires this trigger for
	# America at once (CvGameCoreUtils doWW2MacArthurManila), whether or not the quest was running
	if kTriggeredData.ePlayer == 1 and gc.getGame().getScriptData().find("<WW2_MAC_RETURNED>") != -1:
		pManila = gc.getMap().plot(49,55).getPlotCity()
		if not pManila.isNone() and gc.getPlayer(pManila.getOwner()).getTeam() == player.getTeam():
			return true

	if gc.getGame().getGameTurn() != 95:
		return false

	if (gc.getMap().plot(49,55).getPlotCity().getOwner() != kTriggeredData.ePlayer):
		return false
			
	return true


# WWII in the Pacific+ (Tigranes, build 35): the reward units of the quest, by tech, and where they arrive. Returns
# (unit type, x, y), or None when the winner no longer holds Tokyo (Japan) or San Francisco (America).
def ww2ManilaRewardUnits(iPlayer, bSubmarines):
	player = gc.getPlayer(iPlayer)
	team = gc.getTeam(player.getTeam())
	if iPlayer == 0:
		(iX, iY) = (66, 78) # Tokyo
		lTypes = ["UNIT_NIPPONESE", "UNIT_NIPPONESE_2", "UNIT_NIPPONESE_3"]
	elif iPlayer == 1:
		(iX, iY) = (158, 80) # San Francisco
		lTypes = ["UNIT_GI", "UNIT_GI_2", "UNIT_GI_3"]
	else:
		return None
	pPlot = gc.getMap().plot(iX, iY)
	if not pPlot.isCity() or pPlot.getPlotCity().getOwner() != iPlayer:
		return None
	if bSubmarines:
		szType = "UNIT_SUBMARINE"
		if team.isHasTech(gc.getInfoTypeForString("TECH_RAIDER_PATROL")):
			szType = "UNIT_SUBMARINE_2"
	else:
		szType = lTypes[0]
		if team.isHasTech(gc.getInfoTypeForString("TECH_ASSAULT_RIFLES")):
			szType = lTypes[1]
		if team.isHasTech(gc.getInfoTypeForString("TECH_MECHANIZED_WAVE")):
			szType = lTypes[2]
	return (gc.getInfoTypeForString(szType), iX, iY)

# build 35 (Tigran, 28 Dec 2026: "I want winner to get one free tech"): with either reward choice, also after
# MacArthur's early return. A human gets the tech chooser (the one a free tech from a Great Person uses); the
# computer, which never sees that screen, gets the tech it is researching, else the cheapest one it can research.
def ww2ManilaRewardTech(iPlayer):
	player = gc.getPlayer(iPlayer)
	if not player.isAlive():
		return
	if player.isHuman():
		player.chooseTech(1, localText.getText("TXT_KEY_WW2_MANILA_FREE_TECH", ()), False)
		CvUtil.pyPrint("WW2: Return to the Philippines won by player %d: free technology to choose" % iPlayer)
		return
	team = gc.getTeam(player.getTeam())
	iTech = player.getCurrentResearch()
	if iTech < 0 or team.isHasTech(iTech) or not player.canResearch(iTech, False):
		iTech = -1
		iBestCost = -1
		for i in range(gc.getNumTechInfos()):
			if not team.isHasTech(i) and player.canResearch(i, False):
				iCost = team.getResearchCost(i)
				if iTech < 0 or iCost < iBestCost:
					iTech = i
					iBestCost = iCost
	if iTech >= 0:
		team.setHasTech(iTech, True, iPlayer, False, True)
		CvUtil.pyPrint("WW2: Return to the Philippines won by player %d: free technology %s" % (iPlayer, gc.getTechInfo(iTech).getType()))

def ww2ManilaReward(argsList, bSubmarines):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	iPlayer = kTriggeredData.ePlayer
	player = gc.getPlayer(iPlayer)
	ww2ManilaRewardTech(iPlayer)
	tUnits = ww2ManilaRewardUnits(iPlayer, bSubmarines)
	if tUnits is None:
		return
	(iUnitType, iX, iY) = tUnits
	iCount = 4
	if bSubmarines:
		iCount = 3
	for i in range(iCount):
		unit = player.initUnit(iUnitType, iX, iY, UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(4,4)

def applyReturnToManilaDone(argsList):
	ww2ManilaReward(argsList, False)

def applyReturnToManilaDone2(argsList):
	ww2ManilaReward(argsList, True)

def ww2ManilaRewardHelp(argsList, bSubmarines):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	tUnits = ww2ManilaRewardUnits(kTriggeredData.ePlayer, bSubmarines)
	if tUnits is None:
		return localText.getText("TXT_KEY_EVENT_RETURN_TO_MANILA_DONE_HELP_NONE", ())
	(iUnitType, iX, iY) = tUnits
	szKey = "TXT_KEY_EVENT_RETURN_TO_MANILA_DONE_HELP_1"
	if bSubmarines:
		szKey = "TXT_KEY_EVENT_RETURN_TO_MANILA_DONE_HELP_2"
	return localText.getText(szKey, (gc.getUnitInfo(iUnitType).getTextKey(), gc.getMap().plot(iX, iY).getPlotCity().getNameKey()))

def getHelpReturnToManilaDone1(argsList):
	return ww2ManilaRewardHelp(argsList, False)

def getHelpReturnToManilaDone2(argsList):
	return ww2ManilaRewardHelp(argsList, True)



######## Quest - The Road to Myitkyina ###########
# WWII in the Pacific+ (Tigranes, build 27, Tigran: "To show case your abilities to my friends"). Japan, America,
# the Commonwealth and Nationalist China each race for Myitkyina (27,66), the north Burma railhead and airfield.
# Starts on turns 50-60 while Japan holds Rangoon; whoever holds Myitkyina on turn 86 (August 1, 1944) wins
# (build 31: Siam holding it is a Japanese win; Nationalist China holding it is an Allied one).
# Allied win: the Ledo Road is laid on 4 tiles from (22,67) to Myitkyina, linking Assam to the Burma Road, and
# Nationalist China picks X Force or the 14th Air Force (EVENTTRIGGER_MYITKYINA_CHINA). Japanese win: every
# Nationalist Chinese city falls into disorder for 3 turns and loses its defenses (Communist China is left out).
# Build 32 (Tigran, 22 Dec 2026: "yes up the stakes for everyone"): both ends now touch every side, whoever of the
# Allies holds the town. Allied win: America gets a B-24 at Dinjan (B-24s hauled fuel over the Hump in 1944) and
# a named Seabees unit, the engineers of the road, the
# Commonwealth a veteran British and a veteran Indian Infantry there (the Fourteenth Army), and the 9 home island
# cities get 1 unhappy face for 10 turns (Tojo fell in July 1944). Japanese win: 2 veteran Japanese Infantry at
# Mandalay (the 18th Division), and 1 unhappy face for 10 turns in every American city and in the Commonwealth's
# cities in India. The end events are global, so each runs once a game.
# Cost: plot checks on turns 50-60 and 86 only; once, a pass over the cities of the nations hit and 4 tiles.

WW2_LEDO_UNREST_TURNS = 10
# America's Seabees in the Allied reward stand for the Army engineers who built the road (Tigran, 22 Dec 2026). The 45th
# Engineer General Service Regiment, an African American unit, was one of the first two on it, in December 1942
WW2_LEDO_ENGINEERS = "45th Engineer Regiment (Ledo Road)"
# where the Allied units appear: Dinjan (Nationalist China's), Imphal, Calcutta
WW2_LEDO_ALLIED_PLOTS = ((23,68), (21,67), (17,63))
# Mandalay, else Myitkyina
WW2_LEDO_JAPAN_PLOTS = ((27,63), (27,66))
# the cities of Quit India: Delhi, Indore, Bombay, Bangalore, Madras, Visakhapatnam, Kanpur, Calcutta, Imphal
WW2_LEDO_INDIA = ((6,70), (6,64), (3,59), (6,54), (9,55), (12,60), (11,67), (17,63), (21,67))
# the landmass of Tokyo: Tokyo, Osaka, Hiroshima, Nagasaki, Sendai, Niigata, Hakodate, Sapporo, Kushiro
WW2_LEDO_HOME_ISLANDS = ((66,78), (63,76), (59,77), (57,75), (68,82), (66,81), (67,86), (68,88), (71,87))


def ww2LedoPlot(iPlayer, lPlots):
	'The first city of the list that is the player\'s, a teammate\'s or a friend\'s with open borders; else the player\'s capital; None if it has none.'
	iTeam = gc.getPlayer(iPlayer).getTeam()
	for (iX, iY) in lPlots:
		pPlot = gc.getMap().plot(iX, iY)
		if not pPlot.isCity():
			continue
		iOwnerTeam = pPlot.getTeam()
		if iOwnerTeam == iTeam:
			return pPlot
		if gc.getTeam(iTeam).isOpenBorders(iOwnerTeam) and not gc.getTeam(iTeam).isAtWar(iOwnerTeam):
			return pPlot
	pCapital = gc.getPlayer(iPlayer).getCapitalCity()
	if pCapital is None or pCapital.isNone():
		return None
	return pCapital.plot()


def ww2LedoInfantry(iPlayer, szUnit):
	'The \'41, \'43 or \'45 level of an infantry type, by Assault Rifles and Mechanized Wave.'
	team = gc.getTeam(gc.getPlayer(iPlayer).getTeam())
	if team.isHasTech(gc.getInfoTypeForString("TECH_MECHANIZED_WAVE")):
		szUnit += "_3"
	elif team.isHasTech(gc.getInfoTypeForString("TECH_ASSAULT_RIFLES")):
		szUnit += "_2"
	return gc.getInfoTypeForString(szUnit)


def ww2LedoMessage(iPlayer, szKey, tArgs, szColor, iX, iY):
	CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), localText.getText(szKey, tArgs), "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", gc.getInfoTypeForString(szColor), iX, iY, True, True)


def ww2LedoReward(iPlayer, lUnits, eUnitAI, iExperience, lPlots, szKey, dNames = {}):
	'Gives the units and tells the player where they are. dNames: a unit type and the name its unit gets.'
	player = gc.getPlayer(iPlayer)
	if not player.isAlive():
		return
	pPlot = ww2LedoPlot(iPlayer, lPlots)
	if pPlot is None:
		return
	for iUnitType in lUnits:
		unit = player.initUnit(iUnitType, pPlot.getX(), pPlot.getY(), eUnitAI, DirectionTypes.DIRECTION_SOUTH)
		if iExperience > 0:
			unit.setExperience(iExperience, iExperience)
		if dNames.has_key(iUnitType):
			unit.setName(dNames[iUnitType])
	ww2LedoMessage(iPlayer, szKey, (pPlot.getPlotCity().getName(),), "COLOR_GREEN", pPlot.getX(), pPlot.getY())
	CvUtil.pyPrint("WW2 turn %d: Myitkyina quest: player %d gets %d units at %s" % (gc.getGame().getGameTurn(), iPlayer, len(lUnits), pPlot.getPlotCity().getName()))


def ww2LedoCities(iPlayer, lPlots):
	'The cities of the list that the player holds.'
	lCities = []
	for (iX, iY) in lPlots:
		pPlot = gc.getMap().plot(iX, iY)
		if pPlot.isCity() and pPlot.getOwner() == iPlayer:
			lCities.append(pPlot.getPlotCity())
	return lCities


def ww2LedoAllCities(iPlayer):
	lCities = []
	(pCity, iter) = gc.getPlayer(iPlayer).firstCity(False)
	while pCity:
		lCities.append(pCity)
		(pCity, iter) = gc.getPlayer(iPlayer).nextCity(iter, False)
	return lCities

def canTriggerMyitkyina(argsList):
	kTriggeredData = argsList[0]

	if gc.getGame().getGameTurn() < 50 or gc.getGame().getGameTurn() > 60:
		return False

	# Japan, America, the Commonwealth and Nationalist China
	if kTriggeredData.ePlayer > 3:
		return False

	# Japan holds Rangoon (Burma has fallen)
	if gc.getMap().plot(26,58).getOwner() != 0:
		return False

	if not gc.getMap().plot(27,66).isCity():
		return False

	return True


def getHelpMyitkyina1(argsList):
	return localText.getText("TXT_KEY_EVENT_MYITKYINA_HELP_1", ())


def canTriggerMyitkyinaDoneAllies(argsList):
	kTriggeredData = argsList[0]

	if gc.getGame().getGameTurn() != 86:
		return False

	if kTriggeredData.ePlayer < 1 or kTriggeredData.ePlayer > 3:
		return False

	if gc.getMap().plot(27,66).getOwner() != kTriggeredData.ePlayer:
		return False

	return True


def canTriggerMyitkyinaDoneJapan(argsList):
	kTriggeredData = argsList[0]

	if gc.getGame().getGameTurn() != 86:
		return False

	if kTriggeredData.ePlayer != 0:
		return False

	# build 31 (Tigran: "In unlikely event Siam holds it it's a win for Axis"): Siam (player 8) counts for Japan
	if gc.getMap().plot(27,66).getOwner() not in WW2Vichy.japaneseSide():
		return False

	return True


def applyMyitkyinaDoneAllies(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	# the Ledo Road: (22,67) already has a road to Imphal and Dinjan; around the peak at (25,67) to Myitkyina
	iRoad = gc.getInfoTypeForString("ROUTE_ROAD")
	for (iX, iY) in ((23,67), (24,67), (25,66), (26,66)):
		pPlot = gc.getMap().plot(iX, iY)
		if pPlot.getRouteType() < iRoad:
			pPlot.setRouteType(iRoad)

	# Nationalist China chooses its reinforcements, also when America or the Commonwealth holds Myitkyina
	pChina = gc.getPlayer(3)
	if pChina.isAlive():
		pChina.trigger(gc.getInfoTypeForString("EVENTTRIGGER_MYITKYINA_CHINA"))

	# build 32: America, the Commonwealth and Japan
	iSeabees = gc.getInfoTypeForString("UNIT_SEABEES")
	ww2LedoReward(1, [gc.getInfoTypeForString("UNIT_B24"), iSeabees], UnitAITypes.NO_UNITAI, 0, WW2_LEDO_ALLIED_PLOTS, "TXT_KEY_WW2_LEDO_USA_REWARD", {iSeabees: WW2_LEDO_ENGINEERS})
	ww2LedoReward(2, [ww2LedoInfantry(2, "UNIT_BRITISH_INFANTRY"), ww2LedoInfantry(2, "UNIT_COLONIAL_INFANTRY")], UnitAITypes.UNITAI_ATTACK, 5, WW2_LEDO_ALLIED_PLOTS, "TXT_KEY_WW2_LEDO_UK_REWARD")
	if WW2Unrest.start(ww2LedoCities(0, WW2_LEDO_HOME_ISLANDS), WW2_LEDO_UNREST_TURNS) > 0:
		ww2LedoMessage(0, "TXT_KEY_WW2_LEDO_JAPAN_UNREST", (WW2_LEDO_UNREST_TURNS,), "COLOR_RED", 27, 66)


def getHelpMyitkyinaDoneAllies(argsList):
	return localText.getText("TXT_KEY_EVENT_MYITKYINA_DONE_ALLIES_HELP_1", ())


def applyMyitkyinaDoneJapan(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	# every Nationalist Chinese city: 3 turns of disorder, defenses down to 0
	pChina = gc.getPlayer(3)
	(pCity, iter) = pChina.firstCity(false)
	while (pCity):
		pCity.setOccupationTimer(3)
		pCity.changeDefenseDamage(100)
		(pCity, iter) = pChina.nextCity(iter, false)

	# build 32: Japan, America and the Commonwealth
	iInfantry = ww2JapaneseInfantry(0)
	ww2LedoReward(0, [iInfantry, iInfantry], UnitAITypes.UNITAI_ATTACK, 5, WW2_LEDO_JAPAN_PLOTS, "TXT_KEY_WW2_LEDO_JAPAN_REWARD")
	if WW2Unrest.start(ww2LedoAllCities(1), WW2_LEDO_UNREST_TURNS) > 0:
		ww2LedoMessage(1, "TXT_KEY_WW2_LEDO_USA_UNREST", (WW2_LEDO_UNREST_TURNS,), "COLOR_RED", 27, 66)
	if WW2Unrest.start(ww2LedoCities(2, WW2_LEDO_INDIA), WW2_LEDO_UNREST_TURNS) > 0:
		ww2LedoMessage(2, "TXT_KEY_WW2_LEDO_UK_UNREST", (WW2_LEDO_UNREST_TURNS,), "COLOR_RED", 27, 66)


def getHelpMyitkyinaDoneJapan(argsList):
	return localText.getText("TXT_KEY_EVENT_MYITKYINA_DONE_JAPAN_HELP_1", ())


# Nationalist China's units appear in Kunming, else in its capital
def ww2MyitkyinaChinaPlot():
	return ww2QuestRewardPlot(3, 34, 67, False)


def ww2ChineseInfantryType(team):
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CHINESE_INFANTRY')
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_ASSAULT_RIFLES')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CHINESE_INFANTRY_2')
	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANIZED_WAVE')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CHINESE_INFANTRY_3')
	return iUnitType


# X Force: 4 veteran Chinese Infantry and 2 Artillery
def applyMyitkyinaChina1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	team = gc.getTeam(player.getTeam())
	plot = ww2MyitkyinaChinaPlot()
	if plot is None:
		return

	iUnitType = ww2ChineseInfantryType(team)
	for i in range(4):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	for i in range(2):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)


# The 14th Air Force: 3 P-40s, and every Nationalist Chinese city's defenses restored
def applyMyitkyinaChina2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	plot = ww2MyitkyinaChinaPlot()
	if plot is not None:
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_P40')
		for i in range(3):
			unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
			unit.setMoves(0)

	(pCity, iter) = player.firstCity(false)
	while (pCity):
		if pCity.getDefenseDamage() > 0:
			pCity.changeDefenseDamage(-pCity.getDefenseDamage())
		(pCity, iter) = player.nextCity(iter, false)


def getHelpMyitkyinaChina1(argsList):
	return localText.getText("TXT_KEY_EVENT_MYITKYINA_DONE_CHINA_HELP_1", ())


def getHelpMyitkyinaChina2(argsList):
	return localText.getText("TXT_KEY_EVENT_MYITKYINA_DONE_CHINA_HELP_2", ())



###### America - Attack on CONUS ######

def canTriggerCONUS(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 1:
		return false

	# Trigger if any American mainland city falls, excluding Alaska
	if (gc.getMap().plot(157,89).getPlotCity().getOwner() == 1) and (gc.getMap().plot(158,80).getPlotCity().getOwner() == 1) and (gc.getMap().plot(159,84).getPlotCity().getOwner() == 1) and (gc.getMap().plot(159,93).getPlotCity().getOwner() == 1) and (gc.getMap().plot(162,77).getPlotCity().getOwner() == 1) and (gc.getMap().plot(162,91).getPlotCity().getOwner() == 1) and (gc.getMap().plot(164,74).getPlotCity().getOwner() == 1) and (gc.getMap().plot(166,79).getPlotCity().getOwner() == 1) and (gc.getMap().plot(166,89).getPlotCity().getOwner() == 1) and (gc.getMap().plot(168,74).getPlotCity().getOwner() == 1) and (gc.getMap().plot(168,84).getPlotCity().getOwner() == 1):
		return false

	return true


def applyCONUS(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	team = gc.getTeam(player.getTeam())
	plot = gc.getMap().plot(168, 83)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_GI')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_ASSAULT_RIFLES')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_GI_2')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_MECHANIZED_WAVE')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_GI_3')

	for i in range(10):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SHERMAN')
	for i in range(4):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_ARTILLERY')
	for i in range(6):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(2,2)



###### Formation of the INA Part I - Aug-Sep '42 ######

def canTriggerINA1(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() < 39:
		return false

	# Singapore must have fallen
	if (gc.getMap().plot(34,43).getPlotCity().getOwner() != 0):
		return false

	return true


def applyINA1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(34,43) # Singapore

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_COLONIAL_INFANTRY')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)


###### Formation of the INA Part II - Mid '43 ######

def canTriggerINA2(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() < 56:
		return false

	# Singapore must have fallen
	if (gc.getMap().plot(34,43).getPlotCity().getOwner() != 0):
		return false

	# Rangoon must have fallen
	if (gc.getMap().plot(26,58).getPlotCity().getOwner() != 0):
		return false

	return true


def applyINA2(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(26,58) # Rangoon

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_COLONIAL_INFANTRY')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)



###### Formation of the INA Part III - Late '43 ######

def canTriggerINA3(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() < 67:
		return false

	# Singapore must have fallen
	if (gc.getMap().plot(34,43).getPlotCity().getOwner() != 0):
		return false

	# Rangoon must have fallen
	if (gc.getMap().plot(26,58).getPlotCity().getOwner() != 0):
		return false

	# Calcutta must have fallen
	if (gc.getMap().plot(17,63).getPlotCity().getOwner() != 0):
		return false

	return true


def applyINA3(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(17,63)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_COLONIAL_INFANTRY')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)



###### Formation of the INA Part IV - Mid '44 ######

def canTriggerINA4(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() < 82:
		return false

	# Singapore must have fallen
	if (gc.getMap().plot(34,43).getPlotCity().getOwner() != 0):
		return false

	# Rangoon must have fallen
	if (gc.getMap().plot(26,58).getPlotCity().getOwner() != 0):
		return false

	# Calcutta must have fallen
	if (gc.getMap().plot(17,63).getPlotCity().getOwner() != 0):
		return false

	# Kanpur must have fallen
	if (gc.getMap().plot(11,67).getPlotCity().getOwner() != 0):
		return false

	# Visakhapatnam must have fallen
	if (gc.getMap().plot(12,60).getPlotCity().getOwner() != 0):
		return false

	return true


def applyINA4(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(11,67)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_COLONIAL_INFANTRY')	
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)



###### The Bengal Famine ######

def canTriggerBengal(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() < 54:
		return false

	# Rangoon
	if (gc.getMap().plot(26,58).getPlotCity().getOwner() != 0):
		return false

	# Mandalay
	if (gc.getMap().plot(27,63).getPlotCity().getOwner() != 0):
		return false

	return true


def applyBengal(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	WW2Famine.start(WW2Famine.TAG_BENGAL) # build 36: the cities and the end of the famine are in WW2Famine.py

# build 36 (Tigran, 1 Jan 2027): 4000 gold avert it; a computer Britain never pays
def canDoBengalPay(argsList):
	return WW2Famine.canPay(argsList[1].ePlayer, WW2Famine.BENGAL_PRICE)

def applyBengalPay(argsList):
	WW2Famine.pay(argsList[1].ePlayer, WW2Famine.BENGAL_PRICE, "Bengal")

def getHelpBengalPay(argsList):
	return localText.getText("TXT_KEY_BENGAL_FAMINE_2_HELP", (WW2Famine.BENGAL_PRICE, ))

def getHelpBengal(argsList):
	return localText.getText("TXT_KEY_BENGAL_FAMINE_1_HELP", (WW2Famine.BENGAL_TURNS, ))


###### The Vietnamese Famine (build 36): the rules are in WW2Famine.py ######

def canTriggerVietnam(argsList):
	return WW2Famine.canTriggerVietnam(argsList[0].ePlayer)

def applyVietnam(argsList):
	WW2Famine.start(WW2Famine.TAG_VIETNAM)

def getHelpVietnam(argsList):
	(tHanoi, tHue) = WW2Famine.VIETNAM_CITIES
	return localText.getText("TXT_KEY_VIETNAM_FAMINE_1_HELP", (tHanoi[1], tHue[1]))

def canDoVietnamPay(argsList):
	return WW2Famine.canPay(argsList[1].ePlayer, WW2Famine.VIETNAM_PRICE)

def applyVietnamPay(argsList):
	WW2Famine.pay(argsList[1].ePlayer, WW2Famine.VIETNAM_PRICE, "Vietnam")

def getHelpVietnamPay(argsList):
	return localText.getText("TXT_KEY_VIETNAM_FAMINE_2_HELP", (WW2Famine.VIETNAM_PRICE, ))



###### Quit India Movement ######

def canTriggerQuitIndia(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 2:
		return false

	if gc.getGame().getGameTurn() != 37:
		return false

	return true


def applyQuitIndia(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(-16) # Delhi
	gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(-15) # Indore
	gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(-15) # Bombay
	gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(-15) # Bangalore
	gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(-15) # Madras
	gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(-15) # Visakhapatnam
	gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(-15) # Kanpur
	gc.getMap().plot(17,63).getPlotCity().changeExtraHappiness(-15) # Calcutta
	gc.getMap().plot(21,67).getPlotCity().changeExtraHappiness(-10) # Imphal

	gc.getMap().plot(11,67).getPlotCity().setOccupationTimer(3) # Kanpur


def getHelpQuitIndia(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_QUIT_INDIA_HELP", ())

	return szHelp



###### Chinese Partisans ######

def listChinesePartisanPlots(city):
	# Tigranes: empty land tiles within two tiles of the city, on the same
	# landmass. Partisans never appear on top of Japanese units.
	listPlots = []
	for iDX in range(-2, 3):
		for iDY in range(-2, 3):
			plot = gc.getMap().plot(city.getX() + iDX, city.getY() + iDY)
			if plot is None or plot.isNone():
				continue
			if plot.isWater() or plot.isPeak() or plot.isCity() or plot.isImpassable():
				continue
			if plot.getArea() != city.plot().getArea():
				continue
			if plot.getNumUnits() > 0:
				continue
			listPlots.append(plot)
	return listPlots


def isChinesePartisanFaction(iPlayer):
	# A Chinese faction can raise partisans while it is alive and at war with Japan.
	player = gc.getPlayer(iPlayer)
	if not player.isAlive():
		return false
	return gc.getTeam(player.getTeam()).isAtWar(gc.getPlayer(0).getTeam())


def pickChinesePartisanFaction(city):
	# Tigranes: guerrillas come from Nationalist China (player 3) or Communist
	# China (player 7) in rough historical proportion for the region and year.
	# Communist share of risings:
	#   North China, y >= 76 (Peking, Taiyuan, Yantai, Kaifeng): 75%.
	#     Eighth Route Army base areas; most Nationalist guerrillas there had
	#     been destroyed or gone over to the puppets by 1942.
	#   Central China, y 70-75 (Nanking, Shanghai, Wuhan): 55%.
	#     New Fourth Army against sizeable Nationalist guerrilla forces.
	#   South China, y < 70 (Canton): 25%.
	#     Mostly Nationalist guerrillas; the Communist East River Column was small.
	# From 1944 (turn 72) the Communist share rises by 10 points as their base
	# areas grew and Nationalist guerrilla forces withered.
	# Returns -1 when neither faction can raise partisans.
	iNationalist = 3
	iCommunist = 7
	bNationalist = isChinesePartisanFaction(iNationalist)
	bCommunist = isChinesePartisanFaction(iCommunist)
	if not bNationalist and not bCommunist:
		return -1
	if not bCommunist:
		return iNationalist
	if not bNationalist:
		return iCommunist

	if city.getY() >= 76:
		iCommunistShare = 75
	elif city.getY() >= 70:
		iCommunistShare = 55
	else:
		iCommunistShare = 25
	if gc.getGame().getGameTurn() >= 72:
		iCommunistShare += 10

	if gc.getGame().getSorenRandNum(100, "Chinese partisans faction") < iCommunistShare:
		return iCommunist
	return iNationalist


def canTriggerChinesePartisans(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	city = player.getCity(kTriggeredData.iCityId)
	if city is None or city.isNone():
		return false

	if len(listChinesePartisanPlots(city)) == 0:
		return false

	if not isChinesePartisanFaction(3) and not isChinesePartisanFaction(7):
		return false

	# Tigranes: the trigger is checked every turn (weight -1), so the chance
	# of a partisan rising is set here rather than left to the random-event
	# lottery. Rarer in 1942-43 (Japanese "Three Alls" reprisals), more
	# frequent from 1944 (garrisons stripped for Ichi-Go). Turn 72 = Early Jan 1944.
	if gc.getGame().getGameTurn() < 72:
		iChance = 7
	else:
		iChance = 11

	if gc.getGame().getSorenRandNum(100, "Chinese partisans chance") >= iChance:
		return false

	return true


def canTriggerChinesePartisansCity(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iCityId = argsList[2]
	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCityId)	

	if city.getPopulation() < 3:
		return false

	if city.getOwner() != 0:
		return false

	if city.getX() < 26 or city.getX() > 49:
		return false

	if city.getY() < 67 or city.getY() > 83:
		return false

	return true


def applyChinesePartisans(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	city = player.getCity(kTriggeredData.iCityId)
	if city is None or city.isNone():
		return

	# Tigranes: Nationalist or Communist partisans, see pickChinesePartisanFaction.
	iFaction = pickChinesePartisanFaction(city)
	if iFaction < 0:
		return
	otherPlayer = gc.getPlayer(iFaction)
	
	team = gc.getTeam(otherPlayer.getTeam())

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CHINESE_INFANTRY')

	if team.isHasTech(CvUtil.findInfoTypeNum(gc.getTechInfo,gc.getNumTechInfos(),'TECH_ASSAULT_RIFLES')):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CHINESE_INFANTRY_2')

	# build 36: Mechanized Wave, or Mao's own earlier technology (the DLL knows which)
	if team.isHasTech(getWW2UnitPrereqTech(gc.getInfoTypeForString('UNIT_CHINESE_INFANTRY_3'), otherPlayer.getCivilizationType())):
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CHINESE_INFANTRY_3')

	# Tigranes: a small band of 1 or 2 units on an empty tile near the city,
	# instead of 4 units dropped on the event tile (which could hold Japanese units).
	listPlots = listChinesePartisanPlots(city)
	if len(listPlots) == 0:
		return
	plot = listPlots[gc.getGame().getSorenRandNum(len(listPlots), "Chinese partisans placement")]

	iNumUnits = 1 + gc.getGame().getSorenRandNum(2, "Chinese partisans number of units")
	for i in range(iNumUnits):
		unit = otherPlayer.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_COMBAT1"), True)
		unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GUERILLA3"), True)
		unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_COMMANDO"), True)


def getHelpChinesePartisans(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_CHINESE_PARTISANS_HELP_1", ())

	return szHelp



###### The Surrender of Japan ######

def canTriggerJapaneseSurrender(argsList):
	kTriggeredData = argsList[0]

	if kTriggeredData.ePlayer != 0:
		return false

	# Build 30: the conditions now live in WW2Surrender.surrenderChecks, which the console helper
	# (import WW2Surrender as S; S.why()) prints one by one: turn 110 or later, no earlier refusal, Japan and its
	# vassals own 6 or fewer of the 20 victory cities, whichever they are (build 36), Japan has 5 or fewer carriers and
	# battleships, the USA and Britain have built 2 or more atomic bombs, and Japan has lost a
	# city to the USSR (build 32)
	return WW2Surrender.canSurrender()


def canDoJapaneseSurrender(argsList):
	'Build 32: EVENT_JAPANESE_SURRENDER_1 is closed to the AI Japan in an autorun with -JapanRefuses (see WW2Surrender.bAIMustRefuse)'
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	return WW2Surrender.canSurrenderBeChosen(kTriggeredData.ePlayer)


def applyJapaneseSurrender(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	# Build 32: already won another way while the offer waited for an answer; a second victory would end the game again
	if gc.getGame().getGameState() != int(GameStateTypes.GAMESTATE_ON):
		print("PY:WW2 Japanese surrender accepted, turn %d, but the game was already won: nothing changes" % gc.getGame().getGameTurn())
		return

	# Build 31: PythonDbg.log says so when the war ends this way, with every condition. The 21 Dec long game ended on
	# turn 210 with nothing in the logs to show why.
	print("PY:WW2 Japanese surrender accepted, turn %d: the USA wins" % gc.getGame().getGameTurn())
	for (szName, bPass, szDetail) in WW2Surrender.surrenderChecks(False):
		print("PY:WW2 surrender condition: %s: %s (%s)" % (szName, bPass, szDetail))

	# Build 32 (Tigran, 24 Dec 2026): first the peace (Japan becomes America's vassal), then setWinner, which moves
	# MacArthur to Tokyo (CvGameCoreUtils doWW2MacArthurTokyo)
	WW2Surrender.endWar("Japan accepted the surrender")
	gc.getGame().setWinner(1, 3)


def getHelpJapaneseSurrender(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_HELP_JAPANESE_SURRENDER_1", ())

	return szHelp


def applyJapaneseRefusal(argsList):
	'Build 30 (Tigran, 20 Dec 2026): refusing means the Kyujo incident succeeded. WW2Surrender.py has the rules.'
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	WW2Surrender.applyRefusal(kTriggeredData.ePlayer)


def getHelpJapaneseRefusal(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	return localText.getText("TXT_KEY_EVENT_HELP_JAPANESE_SURRENDER_2", (WW2Surrender.COUP_ANARCHY_TURNS, ))



###### America Sues for Peace (build 34) ######

def canTriggerAmericaPeace(argsList):
	'Build 34 (Tigran, 26 Dec 2026): the mirror of the Japanese Surrender, offered to America. WW2Peace.peaceChecks has the conditions; console: import WW2Peace as P; P.why()'
	kTriggeredData = argsList[0]
	if kTriggeredData.ePlayer != WW2Peace.AMERICA:
		return False
	return WW2Peace.canSueForPeace()


def canDoAmericaPeace(argsList):
	'EVENT_AMERICA_PEACE_1 is closed to the AI America in an autorun with -AmericaRefuses (see WW2Peace.bAIMustRefuse)'
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	return WW2Peace.canPeaceBeChosen(kTriggeredData.ePlayer)


def applyAmericaPeace(argsList):
	'The President sues for peace: Japan wins by Domination'
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	WW2Peace.acceptPeace(kTriggeredData.ePlayer)


def getHelpAmericaPeace(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	return localText.getText("TXT_KEY_EVENT_HELP_AMERICA_PEACE_1", ())


def applyAmericaCoup(argsList):
	'MacArthur overthrows the President. WW2Peace.py has the rules.'
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	WW2Peace.applyRefusal(kTriggeredData.ePlayer)


def getHelpAmericaCoup(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	return localText.getText("TXT_KEY_EVENT_HELP_AMERICA_PEACE_2", (WW2Peace.COUP_ANARCHY_TURNS, ))



###### The Fall of Hawaii ######

def canTriggerFallHawaii(argsList):
	kTriggeredData = argsList[0]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 1:
		return false

	if gc.getMap().plot(125,63).getPlotCity().getOwner() != 0:
		return false

	if gc.getMap().plot(131,61).getPlotCity().getOwner() != 0:
		return false

	return true


def applyFallHawaii(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(168, 84) # Salt Lake City
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_P40')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_AVENGER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_B17')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_FLAK')
	for i in range(3):
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(2,2)

	# USS Ranger transferred to the West Coast in a pinch
	iCarrier = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CARRIER')
	iCarrier2 = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CARRIER_2')
	iCarrier3 = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_MODERN_CARRIER')

	if (player.getUnitClassCount(iCarrier) + player.getUnitClassCount(iCarrier2) + player.getUnitClassCount(iCarrier3)) < 4:

		plot = gc.getMap().plot(163, 73)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_YORKTOWN')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName("USS Ranger")

		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_WILDCAT')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DEVASTATOR')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)
		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DAUNTLESS')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(5,5)
		unit.setMoves(0)

		iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_DESTROYER')
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(2,2)
		unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setExperience(2,2)



###### Convoy Sunk ######

# WWII in the Pacific+ (Tigranes, build 35; Tigran, 28 Dec 2026): after the Guadalcanal quest, the team that holds the
# island has WW2_CONVOY_HOLDER_PERCENT (50) of the normal chance of a Convoy Sunk event, the other team
# WW2_CONVOY_OTHER_PERCENT (200), for the rest of the game. Nothing is stored: the owner of the city is read each time,
# so a recapture swaps the odds at once. Build 36 (Tigran, 30 Dec 2026): no convoy is sunk after the defeat of Japan. The teams are Japan and USA/Commonwealth/Netherlands; China keeps the normal odds.
def ww2ConvoySide(iOwner):
	'0 = the Japanese side, 1 = the Allied side, -1 = nobody (barbarians)'
	if iOwner in WW2Vichy.japaneseSide():
		return 0
	if iOwner in WW2Vichy.alliedSide():
		return 1
	return -1

def ww2ConvoyOddsActive():
	return gc.getGame().getGameTurn() > WW2_GUADALCANAL_LAST_TURN and ww2EventDone("WW2_GUADALCANAL_QUEST") and not WW2Surrender.hasSurrendered()

def ww2ConvoyPercent(iPlayer):
	if iPlayer not in (0, 1, 2, 4) or not ww2ConvoyOddsActive():
		return 100
	pPlot = gc.getMap().plot(WW2_GUADALCANAL[0], WW2_GUADALCANAL[1])
	if not pPlot.isCity():
		return 100
	iHolder = ww2ConvoySide(pPlot.getPlotCity().getOwner())
	if iHolder == -1:
		return 100
	if iHolder == ww2ConvoySide(iPlayer):
		return gc.getDefineINT("WW2_CONVOY_HOLDER_PERCENT")
	return gc.getDefineINT("WW2_CONVOY_OTHER_PERCENT")

# The DLL rolls for a random event once per nation and turn (CvPlayer::doEvents). Odds above 100% get a second roll of
# the same kind here, at the start of the nation's turn: the era's event chance, then the convoy's share against the
# Monsoon, the only other random event with a weight. Odds under 100% turn down part of the DLL's convoys, in
# canTriggerConvoySunk. One city lookup per nation and turn.
def ww2ConvoyExtraRoll(iPlayer):
	iPercent = ww2ConvoyPercent(iPlayer)
	if iPercent <= 100 or gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_EVENTS):
		return
	player = gc.getPlayer(iPlayer)
	iChance = gc.getEraInfo(player.getCurrentEra()).getEventChancePerTurn()
	if gc.getGame().getSorenRandNum(10000, "WW2 convoy extra roll") >= iChance * (iPercent - 100):
		return
	iConvoy = gc.getInfoTypeForString("EVENTTRIGGER_CONVOY_SUNK")
	iWeight = player.getEventTriggerWeight(iConvoy)
	if iWeight <= 0:
		return
	iMonsoon = gc.getInfoTypeForString("EVENTTRIGGER_MONSOON")
	iMonsoonWeight = player.getEventTriggerWeight(iMonsoon)
	if iMonsoonWeight > 0:
		(city, iter) = player.firstCity(False)
		while (city):
			if canTriggerMonsoonCity((iMonsoon, iPlayer, city.getID())):
				if gc.getGame().getSorenRandNum(iWeight + iMonsoonWeight, "WW2 convoy or monsoon") >= iWeight:
					return
				break
			(city, iter) = player.nextCity(iter, False)
	player.trigger(iConvoy) # picks the city by the event's own rules; nothing happens if no city fits

# Called when Guadalcanal changes hands after the quest: everyone is told that the odds have swapped
def ww2ConvoyIslandTaken(iOldOwner, iNewOwner):
	if not ww2ConvoyOddsActive():
		return
	iSide = ww2ConvoySide(iNewOwner)
	if iSide == -1 or iSide == ww2ConvoySide(iOldOwner):
		return
	szText = localText.getText(("TXT_KEY_WW2_CONVOY_ODDS_JAPAN", "TXT_KEY_WW2_CONVOY_ODDS_ALLIES")[iSide], ())
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, True, 20, szText, "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), WW2_GUADALCANAL[0], WW2_GUADALCANAL[1], True, True)
	CvUtil.pyPrint("WW2 turn %d: Guadalcanal taken by player %d: convoy odds swap" % (gc.getGame().getGameTurn(), iNewOwner))

def canTriggerConvoySunk(argsList):
	kTriggeredData = argsList[0]

	if kTriggeredData.ePlayer > 4:
		return false

	if gc.getGame().getGameTurn() < 25:
		return false

	# build 36: the war at sea ends with the defeat of Japan
	if WW2Surrender.hasSurrendered():
		return false

	# build 35: the holder of Guadalcanal escapes part of the attacks
	iPercent = ww2ConvoyPercent(kTriggeredData.ePlayer)
	if iPercent < 100 and gc.getGame().getSorenRandNum(100, "WW2 convoy escapes") >= iPercent:
		return false

	return true


def canTriggerConvoySunkcity(argsList):
	eTrigger = argsList[0]
	ePlayer = argsList[1]
	iCity = argsList[2]

	player = gc.getPlayer(ePlayer)
	city = player.getCity(iCity)

	if city.isNone():
		return false
		
	if not city.isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN()):
		return false

	if city.getProduction() < 50 or city.getProduction() > 500:
		return false

	return true


def applyConvoySunk(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	player = gc.getPlayer(kTriggeredData.ePlayer)
	city = player.getCity(kTriggeredData.iCityId)

	CvUtil.pyPrint("WW2 turn %d: convoy sunk, player %d, city at (%d,%d) with %d hammers stored loses half (odds %d%%)" % (gc.getGame().getGameTurn(), kTriggeredData.ePlayer, city.getX(), city.getY(), city.getProduction(), ww2ConvoyPercent(kTriggeredData.ePlayer)))
	city.changeProduction(-city.getProduction() * 1 / 2)


def getHelpConvoySunk(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	
	szHelp = localText.getText("TXT_KEY_EVENT_CONVOY_SUNK_HELP_1", ())

	return szHelp



###### Lend Lease to China and the Soviet Union (redesigned in build 29) ######
# Lend-Lease costs America a real unit, not gold. When China (player 3) or the USSR (player 5) asks, America's
# player has three answers:
#   China: send an artillery unit, send a fighter, or refuse.
#   USSR:  send a land-based plane (any fighter or bomber but the B-29), send a land unit with 2 moves (tanks, motorized infantry,
#          mobile artillery, cavalry), or refuse.
# The unit sent is one of America's own: first one standing on the North American landmass (continental USA,
# with Alaska) on an American plot, else one anywhere on the map. The least experienced one goes. It is moved
# to the receiver's capital and changes owner there, keeping its promotions, damage and experience.
# A human America picks the answer himself (a give answer is shown only if he has such a unit). An AI America
# picks at random among refuse and the give answers it has a unit for.
# At most WW2_LEND_LEASE_PER_YEAR requests per receiver per game year (refusals count). The trigger does not
# come at all while America has no unit to give that receiver.
# Build 32 (Tigran, 22 Dec 2026: "3 random requests each, we need those refusals to show difficulties"): the requests came through the random
# event draw and usually lost it (0 to 4 Soviet deliveries a game). ww2LendLeaseSchedule now asks at the start of
# America's turn, from 1942 on: each receiver once in every third of the year (4 months), on a random turn of it.
# A request that cannot be made (no trade connection, or no unit to send) is tried every turn until the year ends.
# Sending gives the receiver a "You gave us help." memory of America and refusing a "You refused to help us
# during wartime!" memory (the game's own MEMORY_GIVE_HELP and MEMORY_REFUSED_HELP), each capped at
# WW2_LEND_LEASE_MEMORY_MAX. When it comes: ww2LendLeaseSchedule (iWeight of both triggers in
# CIV4EventTriggerInfos.xml is 0, so the random draw never picks them).
# Build 36 (Tigran, 30 Dec 2026: "Also stop Lend lease to all after VJ", and on a card "Stop everything, requests too"): once Japan is
# defeated nobody asks and nothing is sent, whoever plays America. This replaces his rule of 29 Dec (requests go on, always refused).

WW2_LEND_LEASE_MEMORY_MAX = 3
WW2_LEND_LEASE_PER_YEAR = 3	# spread evenly: one in every 4 months (must divide 24)
WW2_LEND_LEASE_FIRST_TURN = 24	# Early January 1942
WW2_LEND_LEASE_TRIGGERS = {5: "EVENTTRIGGER_LEND_LEASE_USSR", 3: "EVENTTRIGGER_LEND_LEASE_CHINA"}
WW2_LEND_LEASE_GIVER = 1	# America
WW2_LEND_LEASE_USA_PLOT = (158, 80)	# San Francisco: its landmass is continental USA (with Alaska and Canada)
WW2_LEND_LEASE_TAG = "<WW2_LL "
WW2_LEND_LEASE_CHINA_ARTILLERY = ("UNITCLASS_ARTILLERY", "UNITCLASS_MOBILE_ARTILLERY")
WW2_LEND_LEASE_CHINA_FIGHTERS = ("UNITCLASS_EARLY_FIGHTER", "UNITCLASS_FIGHTER", "UNITCLASS_FIGHTER_2", "UNITCLASS_FIGHTER_3")

# The AI's random answer, rolled when the trigger is set up: {receiver: (triggered data id, answer)}.
# Answers: 0 = refuse, 1 = first give option, 2 = second give option.
g_dWW2LendLeaseChoice = {}

def ww2LendLeaseMemory(iReceiver, iGiver, bHelped):
	pReceiver = gc.getPlayer(iReceiver)
	if iGiver < 0 or not pReceiver.isAlive():
		return
	if bHelped:
		eMemory = MemoryTypes.MEMORY_GIVE_HELP
	else:
		eMemory = MemoryTypes.MEMORY_REFUSED_HELP
	if pReceiver.AI_getMemoryCount(iGiver, eMemory) < WW2_LEND_LEASE_MEMORY_MAX:
		pReceiver.AI_changeMemoryCount(iGiver, eMemory, 1)
	CvUtil.pyPrint("WW2 turn %d: Lend-Lease: player %d %s player %d" % (gc.getGame().getGameTurn(), iGiver, ("helped", "refused")[not bHelped], iReceiver))

def ww2LendLeaseRequestsThisYear(iReceiver):
	szTag = "%s%d %d>" % (WW2_LEND_LEASE_TAG, iReceiver, gc.getGame().getGameTurnYear())
	return gc.getGame().getScriptData().count(szTag)

def ww2LendLeaseCountRequest(iReceiver):
	szTag = "%s%d %d>" % (WW2_LEND_LEASE_TAG, iReceiver, gc.getGame().getGameTurnYear())
	gc.getGame().setScriptData(gc.getGame().getScriptData() + szTag)

def ww2LendLeaseSchedule(iGameTurn, iPlayer):
	"""Called at the start of every player's turn: on America's, makes the requests that are due.
	One per part of the year (4 months), on a random turn of it; the last turn of the part is certain."""
	if iPlayer != WW2_LEND_LEASE_GIVER or iGameTurn < WW2_LEND_LEASE_FIRST_TURN:
		return
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_EVENTS) or not gc.getPlayer(iPlayer).isAlive():
		return
	if WW2Surrender.hasSurrendered():
		return
	for iReceiver in (5, 3):
		iLength = 24 / WW2_LEND_LEASE_PER_YEAR
		iPart = (iGameTurn % 24) / iLength
		iTurnsLeft = iLength - (iGameTurn % 24) % iLength
		iAsked = ww2LendLeaseRequestsThisYear(iReceiver)
		if iAsked < iPart or (iAsked == iPart and gc.getGame().getSorenRandNum(iTurnsLeft, "WW2 Lend-Lease date") == 0):
			# canTriggerLendLease... still refuses it without a trade connection or a unit to send
			gc.getPlayer(iPlayer).trigger(gc.getInfoTypeForString(WW2_LEND_LEASE_TRIGGERS[iReceiver]))

def ww2LendLeaseIsKind(pUnit, iReceiver, iOption):
	"""Whether this unit fits give option 1 or 2 for this receiver."""
	kInfo = gc.getUnitInfo(pUnit.getUnitType())
	szClass = gc.getUnitClassInfo(pUnit.getUnitClassType()).getType()
	if iReceiver == 3:
		if iOption == 1:
			return szClass in WW2_LEND_LEASE_CHINA_ARTILLERY
		return szClass in WW2_LEND_LEASE_CHINA_FIGHTERS
	if iOption == 1:
		# build 36 (Tigran: "change Bombers to any land based plane in regular game, except for B-29s. Fighters too"): until then only
		# the B-25 and Liberator classes, so an America that had built none found the option greyed out
		return (kInfo.getDomainType() == DomainTypes.DOMAIN_AIR and kInfo.getUnitCombatType() != -1 and kInfo.getNukeRange() < 0
			and kInfo.getSpecialUnitType() != gc.getInfoTypeForString("SPECIALUNIT_CV_FIGHTER") and szClass != "UNITCLASS_HEAVY_BOMBER")
	return kInfo.getDomainType() == DomainTypes.DOMAIN_LAND and kInfo.getMoves() == 2 and kInfo.getCombat() > 0 and kInfo.getUnitCombatType() != -1

def ww2LendLeasePlaneOption(iReceiver):
	if iReceiver == 3:
		return 2
	return 1

def ww2LendLeaseBase(iReceiver):
	"""Build 36 (Tigran, 30 Dec 2026): a plane goes to the capital if its plane limit allows, else to the receiver's nearest city with room."""
	pCapital = gc.getPlayer(iReceiver).getCapitalCity()
	if pCapital is None or pCapital.isNone():
		return None
	return WW2AirRoom.findBase(iReceiver, pCapital.getX(), pCapital.getY())

def ww2LendLeaseFindUnit(iReceiver, iOption):
	"""America's unit to send for this option, or None: continental USA first, then the whole map; least experience."""
	pGiver = gc.getPlayer(WW2_LEND_LEASE_GIVER)
	if iOption == ww2LendLeasePlaneOption(iReceiver) and ww2LendLeaseBase(iReceiver) is None:
		return None	# build 36: no city of the receiver has room for a plane
	iUSArea = gc.getMap().plot(WW2_LEND_LEASE_USA_PLOT[0], WW2_LEND_LEASE_USA_PLOT[1]).getArea()
	pBestHome = None
	pBestAway = None
	(pUnit, iter) = pGiver.firstUnit(False)
	while pUnit:
		if not pUnit.isDead() and not pUnit.isCargo() and not pUnit.hasCargo() and ww2LendLeaseIsKind(pUnit, iReceiver, iOption):
			pPlot = pUnit.plot()
			if pPlot.getArea() == iUSArea and pPlot.getOwner() == WW2_LEND_LEASE_GIVER:
				if pBestHome is None or pUnit.getExperience() < pBestHome.getExperience():
					pBestHome = pUnit
			elif pBestAway is None or pUnit.getExperience() < pBestAway.getExperience():
				pBestAway = pUnit
		(pUnit, iter) = pGiver.nextUnit(iter, False)
	if pBestHome is not None:
		return pBestHome
	return pBestAway

def ww2LendLeaseCanTrigger(kTriggeredData, iReceiver):
	if kTriggeredData.ePlayer != WW2_LEND_LEASE_GIVER:
		return False
	pReceiver = gc.getPlayer(iReceiver)
	if not pReceiver.isAlive() or pReceiver.getCapitalCity().isNone():
		return False
	if ww2LendLeaseRequestsThisYear(iReceiver) >= WW2_LEND_LEASE_PER_YEAR:
		return False
	if WW2Surrender.hasSurrendered():
		return False	# build 36: Lend-Lease ended with the war
	if not gc.getPlayer(WW2_LEND_LEASE_GIVER).canTradeNetworkWith(iReceiver):
		return False
	lOptions = [0]
	for iOption in (1, 2):
		if ww2LendLeaseFindUnit(iReceiver, iOption) is not None:
			lOptions.append(iOption)
	if len(lOptions) == 1:
		return False	# nothing to send: no request this time
	if not gc.getPlayer(WW2_LEND_LEASE_GIVER).isHuman():
		g_dWW2LendLeaseChoice[iReceiver] = (kTriggeredData.iId, lOptions[gc.getGame().getSorenRandNum(len(lOptions), "WW2 Lend-Lease answer")])
	return True

def ww2LendLeaseCanDo(kTriggeredData, iReceiver, iOption):
	if not gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		(iId, iChoice) = g_dWW2LendLeaseChoice.get(iReceiver, (-1, 0))
		if iId != kTriggeredData.iId:
			iChoice = 0	# the roll was lost (Python reloaded): refuse
		return iChoice == iOption
	if iOption == 0:
		return True
	return ww2LendLeaseFindUnit(iReceiver, iOption) is not None

def ww2LendLeaseSend(kTriggeredData, iReceiver, iOption):
	ww2LendLeaseCountRequest(iReceiver)
	pOld = ww2LendLeaseFindUnit(iReceiver, iOption)
	pCity = gc.getPlayer(iReceiver).getCapitalCity()
	if iOption == ww2LendLeasePlaneOption(iReceiver):
		pCity = ww2LendLeaseBase(iReceiver)
	if pOld is None or pCity is None or pCity.isNone():
		CvUtil.pyPrint("WW2 turn %d: Lend-Lease: nothing could be sent to player %d" % (gc.getGame().getGameTurn(), iReceiver))
		return
	iUnit = pOld.getUnitType()
	szFrom = "%d,%d" % (pOld.getX(), pOld.getY())
	pNew = gc.getPlayer(iReceiver).initUnit(iUnit, pCity.getX(), pCity.getY(), UnitAITypes(gc.getUnitInfo(iUnit).getDefaultUnitAIType()), DirectionTypes.DIRECTION_SOUTH)
	pNew.convert(pOld)	# copies promotions, damage and experience, then removes America's unit
	pNew.finishMoves()
	ww2LendLeaseMemory(iReceiver, kTriggeredData.ePlayer, True)
	CvUtil.pyPrint("WW2 turn %d: Lend-Lease: %s from %s sent to player %d at %s" % (gc.getGame().getGameTurn(), gc.getUnitInfo(iUnit).getType(), szFrom, iReceiver, pCity.getName()))
	szText = localText.getText("TXT_KEY_WW2_LEND_LEASE_SENT", (gc.getUnitInfo(iUnit).getTextKey(), gc.getPlayer(iReceiver).getCivilizationShortDescriptionKey(), pCity.getNameKey()))
	for iPlayer in (kTriggeredData.ePlayer, iReceiver):
		if gc.getPlayer(iPlayer).isHuman():
			CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), szText, None, InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getUnitInfo(iUnit).getButton(), gc.getInfoTypeForString("COLOR_WHITE"), pCity.getX(), pCity.getY(), True, True)

def ww2LendLeaseRefuse(kTriggeredData, iReceiver):
	ww2LendLeaseCountRequest(iReceiver)
	ww2LendLeaseMemory(iReceiver, kTriggeredData.ePlayer, False)

# China (player 3): EVENT_LEND_LEASE_CHINA_1 artillery, _3 fighter, _2 refuse
def canTriggerLendLeaseChina(argsList):
	return ww2LendLeaseCanTrigger(argsList[0], 3)

def canDoLendLeaseChinaArtillery(argsList):
	return ww2LendLeaseCanDo(argsList[1], 3, 1)

def canDoLendLeaseChinaFighter(argsList):
	return ww2LendLeaseCanDo(argsList[1], 3, 2)

def canDoLendLeaseChinaRefuse(argsList):
	return ww2LendLeaseCanDo(argsList[1], 3, 0)

def applyLendLeaseChinaArtillery(argsList):
	ww2LendLeaseSend(argsList[1], 3, 1)

def applyLendLeaseChinaFighter(argsList):
	ww2LendLeaseSend(argsList[1], 3, 2)

def applyLendLeaseChinaRefused(argsList):
	ww2LendLeaseRefuse(argsList[1], 3)

# Soviet Union (player 5): EVENT_LEND_LEASE_USSR_1 land-based plane, _3 land unit with 2 moves, _2 refuse
def canTriggerLendLeaseUSSR(argsList):
	return ww2LendLeaseCanTrigger(argsList[0], 5)

def canDoLendLeaseUSSRBomber(argsList):
	return ww2LendLeaseCanDo(argsList[1], 5, 1)

def canDoLendLeaseUSSRLand(argsList):
	return ww2LendLeaseCanDo(argsList[1], 5, 2)

def canDoLendLeaseUSSRRefuse(argsList):
	return ww2LendLeaseCanDo(argsList[1], 5, 0)

def applyLendLeaseUSSRBomber(argsList):
	ww2LendLeaseSend(argsList[1], 5, 1)

def applyLendLeaseUSSRLand(argsList):
	ww2LendLeaseSend(argsList[1], 5, 2)

def applyLendLeaseUSSRRefused(argsList):
	ww2LendLeaseRefuse(argsList[1], 5)

def ww2TestLendLease(iReceiver=5):
	"""Console test: import CvRandomEventInterface as P; P.ww2TestLendLease(5)   (3 = China)
	Asks America's player now (counts toward the 3 a year). An AI America answers at once; a human America
	gets the popup. Shows what America could send and the receiver's memories of America. Does nothing unless
	typed by hand."""
	if iReceiver == 5:
		szTrigger = "EVENTTRIGGER_LEND_LEASE_USSR"
	else:
		iReceiver = 3
		szTrigger = "EVENTTRIGGER_LEND_LEASE_CHINA"
	pReceiver = gc.getPlayer(iReceiver)
	lFound = []
	for iOption in (1, 2):
		pUnit = ww2LendLeaseFindUnit(iReceiver, iOption)
		if pUnit is None:
			lFound.append("none")
		else:
			lFound.append("%s at %d,%d" % (gc.getUnitInfo(pUnit.getUnitType()).getType(), pUnit.getX(), pUnit.getY()))
	szInfo = "options %s / %s; requests this year %d of %d" % (lFound[0], lFound[1], ww2LendLeaseRequestsThisYear(iReceiver), WW2_LEND_LEASE_PER_YEAR)
	if WW2Surrender.hasSurrendered():
		return "Lend-Lease test: Japan is defeated, so Lend-Lease is over (%s)" % szInfo
	if not gc.getPlayer(WW2_LEND_LEASE_GIVER).canTradeNetworkWith(iReceiver):
		return "Lend-Lease test: America and player %d have no trade connection, so the event cannot fire (%s)" % (iReceiver, szInfo)
	gc.getPlayer(WW2_LEND_LEASE_GIVER).trigger(gc.getInfoTypeForString(szTrigger))
	return "Lend-Lease test for player %d: %s; gave help %d, refused help %d (see PythonDbg.log)" % (iReceiver, szInfo, pReceiver.AI_getMemoryCount(1, MemoryTypes.MEMORY_GIVE_HELP), pReceiver.AI_getMemoryCount(1, MemoryTypes.MEMORY_REFUSED_HELP))


def ww2TestPX(iX=54, iY=90):
	"""Console test: import CvRandomEventInterface as P; P.ww2TestPX()
	PX Sakusen in one call (Tigran, 20 Dec; the console cannot paste). In the Japanese city at iX,iY (Harbin, 54,90,
	unless given): gives Japan Steam Catapults and Divine Wind if missing, adds a Laboratory if missing, puts
	PX Sakusen first in the city's build queue with all but 1 hammer done, so it completes when this turn ends.
	Human Japan then gets the I-400 and the Yozakura off Tokyo; with Ctrl+A autoplay on before ending the turn,
	the AI path runs (San Diego outbreak, damaged I-400 off the West Coast). Does nothing unless typed by hand."""
	pPlot = gc.getMap().plot(iX, iY)
	pCity = pPlot.getPlotCity()
	if pCity.isNone():
		return "PX test: no city at %d,%d" % (iX, iY)
	pPlayer = gc.getPlayer(pCity.getOwner())
	if pPlayer.getCivilizationType() != gc.getInfoTypeForString("CIVILIZATION_JAPAN"):
		return "PX test: %s is not Japanese" % pCity.getName()
	pTeam = gc.getTeam(pPlayer.getTeam())
	lDone = []
	for szTech in ("TECH_STEAM_CATAPULTS", "TECH_DIVINE_WIND"):
		iTech = gc.getInfoTypeForString(szTech)
		if not pTeam.isHasTech(iTech):
			pTeam.setHasTech(iTech, True, pCity.getOwner(), False, False)
			lDone.append(gc.getTechInfo(iTech).getDescription())
	iLab = gc.getCivilizationInfo(pCity.getCivilizationType()).getCivilizationBuildings(gc.getInfoTypeForString("BUILDINGCLASS_LABORATORY"))
	if iLab >= 0 and pCity.getNumRealBuilding(iLab) == 0:
		pCity.setNumRealBuilding(iLab, 1)
		lDone.append("Laboratory")
	iProject = gc.getInfoTypeForString("PROJECT_PLAGUE")
	if pCity.getProductionProject() != iProject:
		if not pCity.canCreate(iProject, False, False):
			return "PX test: %s cannot build PX Sakusen (needs Chinese Manpower; built once per world; closed after August Storm). Added: %s" % (pCity.getName(), ", ".join(lDone) or "nothing")
		pCity.pushOrder(OrderTypes.ORDER_CREATE, iProject, -1, False, False, False, True)
		lDone.append("PX Sakusen first in the queue")
	pCity.setProduction(max(0, pCity.getProductionNeeded() - 1))
	return "PX test: %s finishes PX Sakusen when this turn ends. Added: %s. Japan is %s." % (pCity.getName(), ", ".join(lDone) or "nothing", pPlayer.isHuman() and "human (I-400 and Yozakura off Tokyo)" or "AI (San Diego outbreak, damaged I-400 off the West Coast)")

def ww2TestPXMove():
	"""Console test: import CvRandomEventInterface as P; P.ww2TestPXMove()
	Test only (Tigran, 20 Dec: no sailing across the Pacific in a 1941 test). Moves Japan's I-400 that carries a
	Biohazard plane (the PX Sakusen I-400 with the Yozakura), with its cargo, to a free sea tile next to an
	enemy-held West Coast city: San Diego, Los Angeles, San Francisco, Portland or Seattle, the first with a free
	tile. Same units, same unit IDs, so the arming strike still counts. Does nothing unless typed by hand."""
	iSub = gc.getInfoTypeForString("UNIT_I400")
	iBio = gc.getInfoTypeForString("PROMOTION_BIOHAZARD")
	pJapan = None
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive() and gc.getPlayer(iPlayer).getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_JAPAN"):
			pJapan = gc.getPlayer(iPlayer)
			break
	if pJapan is None:
		return "PX move test: no Japan"
	pSub = None
	(pUnit, iter) = pJapan.firstUnit(False)
	while pUnit and pSub is None:
		if pUnit.getUnitType() == iSub and pUnit.hasCargo():
			pPlot = pUnit.plot()
			for i in range(pPlot.getNumUnits()):
				pCargo = pPlot.getUnit(i)
				if not pCargo.getTransportUnit().isNone() and pCargo.getTransportUnit().getID() == pUnit.getID() and pCargo.isHasPromotion(iBio):
					pSub = pUnit
					break
		(pUnit, iter) = pJapan.nextUnit(iter, False)
	if pSub is None:
		return "PX move test: no I-400 with a Biohazard plane aboard (finish PX Sakusen first: P.ww2TestPX())"
	pJapanTeam = gc.getTeam(pJapan.getTeam())
	for (szName, iX, iY) in (("San Diego", 164, 74), ("Los Angeles", 162, 77), ("San Francisco", 158, 80), ("Portland", 157, 89), ("Seattle", 159, 93)):
		pCity = gc.getMap().plot(iX, iY).getPlotCity()
		if pCity.isNone() or not pJapanTeam.isAtWar(pCity.getTeam()):
			continue
		for iDX in (-1, 0, 1):
			for iDY in (-1, 0, 1):
				pTile = gc.getMap().plot(iX + iDX, iY + iDY)
				if not pTile.isNone() and pTile.isWater() and not pTile.isLake() and pTile.getNumUnits() == 0:
					pSub.setXY(pTile.getX(), pTile.getY(), False, True, True)
					return "PX move test: %s moved with its cargo next to %s (%d,%d)" % (pSub.getName(), pCity.getName(), pTile.getX(), pTile.getY())
	return "PX move test: no free sea tile next to an enemy-held West Coast city"


###### Magic ######

def canTriggerMagic(argsList):
	kTriggeredData = argsList[0]

	if kTriggeredData.ePlayer != 1:
		return false

	if gc.getGame().getGameTurn() < 27 or gc.getGame().getGameTurn() > 33:
		return false

	if gc.getGame().getGameTurn() < 33 and gc.getGame().getSorenRandNum(100, "Magic Event Trigger Chance") < 80:
		return false

	return true


def applyMagic(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	# Hawaii if owned, or SF
	plot = gc.getMap().plot(158, 80)

	if gc.getMap().plot(125,63).getPlotCity().getOwner() == 1:
		plot = gc.getMap().plot(125, 63)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_GREAT_SPY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH) # build 36: not the AI of an attacking soldier
	unit.setName("Joseph Rochefort")


	promo = gc.getInfoTypeForString("PROMOTION_SURPRISE")
	(loopUnit, iter) = player.firstUnit(false)
	while (loopUnit):
		if loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_CV_FIGHTER") or loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_NAVAL_BOMBER") or loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_TORPEDO_BOMBER") or loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_CV_FIGHTER_2") or loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_NAVAL_BOMBER_II") or loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_TORPEDO_BOMBER_II"):
			# only carrier groups
			if loopUnit.isCargo():
				loopUnit.setHasPromotion(promo, True)
		(loopUnit, iter) = player.nextUnit(iter, false)


	# Rochefort tracks the enemy carriers
	(loopUnit, iter) = gc.getPlayer(0).firstUnit(false)
	while (loopUnit):
		if loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_CARRIER") or loopUnit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_CARRIER_2"):
			unit.setReconPlot(gc.getMap().plot(loopUnit.getX(),loopUnit.getY()))
		(loopUnit, iter) = gc.getPlayer(0).nextUnit(iter, false)

	# Build 34 (Tigran, 27 Dec 2026: "relocate one extra Flak from mainland usa the moment magic fires to Midway")
	ww2MagicFlakToMidway(player)
	# Build 35 (Tigran, 28 Dec 2026: "Yes both"): the main Buffalo squadron joins its detachment on Midway
	ww2MagicBuffaloToMidway(player)


def ww2MagicFlakToMidway(player):
	'''Build 34: when Magic fires, one American Flak from a city on the continental US (San Francisco's landmass) goes to Midway
	(107,70), if America still holds it. Taken from the city with the most Flak, and only where another Flak stays behind; with no
	such spare battery nothing moves (logged). In the Dec 26 game Magic fired on T27 and Japan took Midway on T38 with no Flak there.
	Cost: one pass over America's units, once a game.'''
	pMidway = gc.getMap().plot(107, 70)
	if not pMidway.isCity() or pMidway.getPlotCity().getOwner() != player.getID():
		print("PY:WW2 Magic: Midway is not American, no Flak sent")
		return
	iFlak = gc.getInfoTypeForString("UNITCLASS_FLAK")
	iMainland = gc.getMap().plot(158, 80).getArea()
	dCities = {} # city plot -> its Flak units
	(pUnit, iIter) = player.firstUnit(False)
	while pUnit:
		pPlot = pUnit.plot()
		if pUnit.getUnitClassType() == iFlak and pPlot.isCity() and pPlot.getArea() == iMainland and not pUnit.isCargo():
			dCities.setdefault((pPlot.getX(), pPlot.getY()), []).append(pUnit)
		(pUnit, iIter) = player.nextUnit(iIter, False)
	lBest = None
	for lUnits in dCities.values():
		if len(lUnits) >= 2 and (lBest is None or len(lUnits) > len(lBest)):
			lBest = lUnits
	if lBest is None:
		print("PY:WW2 Magic: no spare Flak on the continental US (no city with 2 or more), none sent to Midway")
		return
	pUnit = lBest[0]
	szFrom = pUnit.plot().getPlotCity().getName()
	pUnit.setXY(107, 70, False, True, False)
	pUnit.finishMoves()
	CyInterface().addMessage(player.getID(), True, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_WW2_MAGIC_FLAK", (szFrom, )), "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_INFO, pUnit.getButton(), ColorTypes(gc.getInfoTypeForString("COLOR_UNIT_TEXT")), 107, 70, True, True)
	print("PY:WW2 Magic: a Flak from %s goes to Midway (107,70)" % szFrom)


def ww2MagicBuffaloToMidway(player):
	'''Build 35 (Tigran, 28 Dec 2026, on the Buffalos: "Do we have a script to relocate ill fated fighters there?"): the 221st Marine
	Fighting Squadron (it starts in Pearl Harbor, aboard the Naval Air Station) goes to Midway (107,70) and on intercept, if it is
	alive and America still holds the island. setXY takes it off its ship. Its moves are not used up, because a plane that has
	moved does not intercept. A computer America keeps it there on patrol through turn 40 (DLL, CvUnitAI::AI_ww2MidwayBuffalos).
	Cost: one pass over America's units, once a game.'''
	pMidway = gc.getMap().plot(107, 70)
	if not pMidway.isCity() or pMidway.getPlotCity().getOwner() != player.getID():
		print("PY:WW2 Magic: Midway is not American, no Buffalos sent")
		return
	iBuffalo = gc.getInfoTypeForString("UNIT_F2A")
	(pUnit, iIter) = player.firstUnit(False)
	while pUnit:
		if pUnit.getUnitType() == iBuffalo and pUnit.getNameNoDesc() == "221st Marine Fighting Squadron" and not pUnit.isDead():
			break
		(pUnit, iIter) = player.nextUnit(iIter, False)
	if not pUnit:
		print("PY:WW2 Magic: the 221st Marine Fighting Squadron is gone, no Buffalos sent to Midway")
		return
	(iFromX, iFromY) = (pUnit.getX(), pUnit.getY())
	if (iFromX, iFromY) != (107, 70):
		pUnit.setXY(107, 70, False, True, False)
		WW2AirRoom.makeRoom(pUnit) # build 36: the Buffalos stay, another plane leaves if MIDWAY is full
		CyInterface().addMessage(player.getID(), True, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_WW2_MAGIC_BUFFALO", (pUnit.getName(), )), "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_INFO, pUnit.getButton(), ColorTypes(gc.getInfoTypeForString("COLOR_UNIT_TEXT")), 107, 70, True, True)
	pUnit.getGroup().setActivityType(ActivityTypes.ACTIVITY_INTERCEPT)
	print("PY:WW2 Magic: the 221st Marine Fighting Squadron goes from (%d,%d) to Midway (107,70), on intercept" % (iFromX, iFromY))


def getHelpMagic1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]

	szHelp = localText.getText("TXT_KEY_EVENT_HELP_MAGIC_1", ())

	return szHelp



###### Japanese Conversion of Seaplane Tenders ######

# Build 30 (Tigran, 20 Dec 2026: "Switch it on"): the trigger had weight 0 since the original mod and never fired; now
# weight -1, once per game, from turn 71 (Late December 1943) while Japan has 4 carriers or fewer and holds Tokyo,
# where the two ships appear (the Tokyo check is new: the ships were placed at Tokyo without one).
def canTriggerJapanCVLConversion1(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "CVL"): # build 30 console test (Army-Navy rivalry)
		return True
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if kTriggeredData.ePlayer != 0:
		return false

	if gc.getGame().getGameTurn() < 71:
		return false

	if not ww2OwnsCity(0, tWW2Tokyo):
		return false

	# Carrier shortage
	iCarrier = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CARRIER')
	iCarrier2 = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_CARRIER_2')
	iCarrier3 = CvUtil.findInfoTypeNum(gc.getUnitClassInfo, gc.getNumUnitClassInfos(), 'UNITCLASS_MODERN_CARRIER')

	if (player.getUnitClassCount(iCarrier) + player.getUnitClassCount(iCarrier2) + player.getUnitClassCount(iCarrier3)) > 4:
		return false

	return true


def applyJapanCVLConversion1(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(66, 78) # Tokyo
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("IJN Chitose")
	unit.setExperience(2,2)

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("IJN Chiyoda")
	unit.setExperience(2,2)



###### Japanese Battleship Commissioned - Musashi, 5 August 1942 ######

def canTriggerMusashi(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "MUSASHI"): # build 30 console test (Army-Navy rivalry)
		return True
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 37:
		if kTriggeredData.ePlayer == 0:
			# build 32: with Yamamoto alive EVENTTRIGGER_MUSASHI_FLAGSHIP comes instead, the same event with a line on him
			import WW2Yamamoto
			return WW2Yamamoto.flagship() is None

	return false


# build 32 (Tigran, 23 Dec 2026): the Musashi event while Yamamoto's flagship is afloat
def canTriggerMusashiFlagship(argsList):
	kTriggeredData = argsList[0]
	if gc.getGame().getGameTurn() != 37 or kTriggeredData.ePlayer != 0:
		return False
	import WW2Yamamoto
	return WW2Yamamoto.flagship() is not None


def applyMusashi(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(57, 75) # Nagasaki

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_YAMATO')

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("IJN Musashi")
	unit.setExperience(10,10)


###### Ko-hyoteki midget submarine raids (build 26) ######
# Midget submarines are built by human players only (CvCity::canTrain), so when Japan is AI the three historical
# raids come as events for the nation that was hit: Pearl Harbor (flavour only, as none of the five did harm),
# and Sydney in Late May 1942. One-off checks on a single turn: no cost over the game. (The Diego Suarez raid
# was dropped in the build 26 patch: Madagascar is not on the map. Tokyo's defence below took its place.)

def ww2JapanIsAI():
	pJapan = gc.getPlayer(0)
	return pJapan.isAlive() and not pJapan.isHuman()

def canTriggerMidgetPearl(argsList):
	kTriggeredData = argsList[0]
	return gc.getGame().getGameTurn() <= 23 and kTriggeredData.ePlayer == 1 and ww2JapanIsAI()

# Build 30 (Tigran, 19 Dec): "Report the contact" centres a human America's map on Pearl Harbor, which the
# player should look at anyway to see the damage. Pearl Harbor is the city at 125,63 in the map file; if that
# plot is no longer a city, the city named PEARL HARBOR is looked up instead. The AI gets nothing.
WW2_PEARL_HARBOR = (125, 63)

def ww2PearlHarborPlot():
	pPlot = gc.getMap().plot(WW2_PEARL_HARBOR[0], WW2_PEARL_HARBOR[1])
	if pPlot.isCity():
		return pPlot
	for iPlayer in range(gc.getMAX_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if not pPlayer.isAlive():
			continue
		(pCity, iter) = pPlayer.firstCity(False)
		while pCity:
			if pCity.getName().upper() == "PEARL HARBOR":
				return pCity.plot()
			(pCity, iter) = pPlayer.nextCity(iter, False)
	return pPlot

def applyMidgetPearl(argsList):
	kTriggeredData = argsList[1]
	iPlayer = kTriggeredData.ePlayer
	if not gc.getPlayer(iPlayer).isHuman() or iPlayer != gc.getGame().getActivePlayer():
		return
	CyCamera().JustLookAtPlot(ww2PearlHarborPlot())
	ww2MacArthurStaysSelected()

# Build 32 (Tigran, 23 Dec 2026): America's first active unit is MacArthur, also once an opening event has closed.
# The camera stays where the event left it.
def ww2MacArthurStaysSelected():
	import CvEventInterface
	CvEventInterface.getEventManager().ww2SelectMacArthur(False)

# Build 29: Internment (Executive Order 9066, 19 Feb 1942), turn 27, every game (human or AI Japan).
# America (1) and the Commonwealth (2) each get the popup if they hold one of their cities; each held city
# gets a Detention Camp standing in for the camp (Tanforan, Walerga, Hastings Park, Loveday). Fires once.
WW2_INTERNMENT_CITIES = {1: ((158, 80), (159, 84)), 2: ((158, 96), (66, 7))}

def canTriggerInternment(argsList):
	kTriggeredData = argsList[0]
	if gc.getGame().getGameTurn() != 27 or kTriggeredData.ePlayer not in WW2_INTERNMENT_CITIES:
		return false
	for tCoords in WW2_INTERNMENT_CITIES[kTriggeredData.ePlayer]:
		if ww2OwnsCity(kTriggeredData.ePlayer, tCoords):
			return true
	return false

def applyInternment(argsList):
	kTriggeredData = argsList[1]
	iJail = CvUtil.findInfoTypeNum(gc.getBuildingInfo, gc.getNumBuildingInfos(), 'BUILDING_JAIL')
	if iJail < 0:
		return
	lNames = []
	for tCoords in WW2_INTERNMENT_CITIES.get(kTriggeredData.ePlayer, ()):
		if ww2OwnsCity(kTriggeredData.ePlayer, tCoords):
			city = gc.getMap().plot(tCoords[0], tCoords[1]).getPlotCity()
			if city.getNumRealBuilding(iJail) == 0:
				city.setNumRealBuilding(iJail, 1)
				lNames.append(city.getName())
	CvUtil.pyPrint("WW2 turn %d: Internment: player %d gets a Detention Camp in %s" % (gc.getGame().getGameTurn(), kTriggeredData.ePlayer, ", ".join(lNames)))

# Build 29: Battle of the Pips (Tigran, 19 Dec; the US fleet off Kiska fired on radar ghosts on 26 July 1943).
# Once per game, on one random turn from Early June 1942 (turn 34) to Early August 1943 (turn 62), the owner
# of the Kiska radar tile (100,100), human or AI, pillaged or not, gets the popup, and a "* * * ?" sign
# appears on a random water tile within 2 of the radar. Option 1 ignores the pips, option 2 opens fire; a
# 50/50 roll decides whether the contacts were real. The AI picks either option at random. Cost: one
# ownership check per player per turn in the window; the outcome runs one pass over the units once.
WW2_PIPS_RADAR = (100, 100)
WW2_PIPS_KISKA = (101, 100)
WW2_PIPS_TAG = "<WW2_PIPS="
# Build 29 (Tigran, 19 Dec): plain "* * *", like a radar sign of 3 ships, so it shows nothing of whether the
# pips are real. The radar refresh that runs right after the event (CvEventInterface.radarSigns) leaves the
# tile listed in the game script data as <WW2_PIPS_SIGN=x,y,player> alone; the choice clears the listing, so
# the sign stays on the map until the next turn's radar refresh removes it like any old radar sign.
WW2_PIPS_SIGN = "* * *"
WW2_PIPS_SIGN_TAG = "<WW2_PIPS_SIGN="
# Test only (Tigran, 19 Dec): set by ww2TestPips from the Python console, never by the game. (bReal, iChoice):
# the 50/50 roll forced, and for an AI owner the choice forced (0 = the AI picks at random as usual).
WW2_PIPS_TEST = None

def ww2TestPips(iReal, iChoice=0):
	"""Console test: import CvRandomEventInterface as P; P.ww2TestPips(1, 1)
	Fires Battle of the Pips now for the owner of the Kiska radar tile, outside the turn window and even if it
	fired before. iReal 1 = the pips are real, 0 = ghosts. iChoice 1 = ignore, 2 = open fire (only used when
	the owner is an AI; a human owner gets the popup and chooses). Does nothing unless typed by hand."""
	global WW2_PIPS_TEST
	iOwner = gc.getMap().plot(WW2_PIPS_RADAR[0], WW2_PIPS_RADAR[1]).getOwner()
	iTrigger = gc.getInfoTypeForString('EVENTTRIGGER_PIPS')
	if iOwner < 0 or iTrigger < 0:
		return "Pips test: nobody owns the Kiska radar tile"
	WW2_PIPS_TEST = (iReal != 0, iChoice)
	gc.getPlayer(iOwner).trigger(iTrigger)
	return "Pips test fired for player %d (%s)" % (iOwner, gc.getPlayer(iOwner).getCivilizationShortDescription(0))

def ww2PipsClearSignTag(szData):
	i = szData.find(WW2_PIPS_SIGN_TAG)
	if i == -1:
		return szData
	j = szData.find(">", i)
	return szData[:i] + szData[j + 1:]

def canTriggerPips(argsList):
	kTriggeredData = argsList[0]
	iTurn = gc.getGame().getGameTurn()
	if (iTurn < 34 or iTurn > 62) and WW2_PIPS_TEST is None:
		return False
	pRadar = gc.getMap().plot(WW2_PIPS_RADAR[0], WW2_PIPS_RADAR[1])
	if pRadar.getOwner() != kTriggeredData.ePlayer:
		return False
	szTag = "<WW2_PIPS=%d,%d>" % (iTurn, kTriggeredData.ePlayer)
	szData = gc.getGame().getScriptData()
	if WW2_PIPS_TEST is not None:
		szData = ""
		szTag = ""
	elif szData.find(szTag) != -1:
		# Asked again on the turn it fired (the game may check a trigger more than once): same answer.
		return True
	elif szData.find(WW2_PIPS_TAG) != -1:
		return False
	# One turn in the window, each equally likely: 1 in (turns left), so turn 62 always fires.
	if WW2_PIPS_TEST is None:
		if iTurn < 62 and gc.getGame().getSorenRandNum(63 - iTurn, "Pips turn") != 0:
			return False
		gc.getGame().setScriptData(szData + szTag)
	# Build 29 (Tigran, 19 Dec): on a water tile right next to the radar tile, as a radar contact would be
	# (WW2_RADAR_RANGE 1); 2 tiles away only if no water touches it.
	lWater = []
	for iRange in (1, 2):
		if lWater:
			break
		for iDX in range(-iRange, iRange + 1):
			for iDY in range(-iRange, iRange + 1):
				pPlot = plotXY(WW2_PIPS_RADAR[0], WW2_PIPS_RADAR[1], iDX, iDY)
				if not pPlot.isNone() and pPlot.isWater():
					lWater.append(pPlot)
	if lWater:
		pPlot = lWater[gc.getGame().getSorenRandNum(len(lWater), "Pips sign")]
		CyEngine().addSign(pPlot, kTriggeredData.ePlayer, WW2_PIPS_SIGN)
		gc.getGame().setScriptData(ww2PipsClearSignTag(gc.getGame().getScriptData()) + "%s%d,%d,%d>" % (WW2_PIPS_SIGN_TAG, pPlot.getX(), pPlot.getY(), kTriggeredData.ePlayer))
	return True

def applyPips1(argsList):
	kTriggeredData = argsList[1]
	iChoice = 1
	if not gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		iChoice = 1 + gc.getGame().getSorenRandNum(2, "Pips AI choice")
		if WW2_PIPS_TEST is not None and WW2_PIPS_TEST[1] in (1, 2):
			iChoice = WW2_PIPS_TEST[1]
	ww2ResolvePips(kTriggeredData.ePlayer, iChoice)

def applyPips2(argsList):
	kTriggeredData = argsList[1]
	iChoice = 2
	if not gc.getPlayer(kTriggeredData.ePlayer).isHuman():
		iChoice = 1 + gc.getGame().getSorenRandNum(2, "Pips AI choice")
		if WW2_PIPS_TEST is not None and WW2_PIPS_TEST[1] in (1, 2):
			iChoice = WW2_PIPS_TEST[1]
	ww2ResolvePips(kTriggeredData.ePlayer, iChoice)

def ww2PipsGarrison(iPlayer, pPlot):
	# Garrison '41 (Fukkaku Garrison for Japan) with Medic I.
	szUnit = 'UNIT_MACHINE_GUN'
	if iPlayer == 0:
		szUnit = 'UNIT_MACHINE_GUN_2'
	unit = ww2GiveUnit(gc.getPlayer(iPlayer), szUnit, pPlot, UnitAITypes.UNITAI_CITY_DEFENSE)
	iMedic = gc.getInfoTypeForString('PROMOTION_MEDIC1')
	if iMedic >= 0:
		unit.setHasPromotion(iMedic, True)

def ww2PipsClaims(pCityPlot, iNewOwner, iOldOwner):
	# Tigran's test, 19 Dec: the Kiska radar tile stayed American after the landing. acquireCity from Python skips
	# the DLL's capture claims, so the Forts and Radar Stations in the city's 21 tiles are handed over here
	# (build 30: the shared rule in WW2CityClaims, used by every Python city hand-over).
	WW2CityClaims.ww2CityClaims(pCityPlot, iNewOwner, "Pips")

def ww2PipsEnemy(iPlayer):
	# The living nation at war with the radar owner whose nearest city is closest to Kiska.
	pTeam = gc.getTeam(gc.getPlayer(iPlayer).getTeam())
	iBest = -1
	iBestDist = 9999
	for iLoop in range(gc.getMAX_CIV_PLAYERS()):
		pLoop = gc.getPlayer(iLoop)
		if not pLoop.isAlive() or not pTeam.isAtWar(pLoop.getTeam()):
			continue
		(pCity, iIter) = pLoop.firstCity(False)
		while pCity:
			iDist = plotDistance(pCity.getX(), pCity.getY(), WW2_PIPS_KISKA[0], WW2_PIPS_KISKA[1])
			if iDist < iBestDist:
				iBestDist = iDist
				iBest = iLoop
			(pCity, iIter) = pLoop.nextCity(iIter, False)
	return iBest

def ww2PipsDamageShips(iTeam, bEnemy, iMax=3):
	# The 3 full-health ships closest to Kiska of the team (bEnemy False) or of its enemies (bEnemy True)
	# drop to half health.
	pTeam = gc.getTeam(iTeam)
	lShips = []
	for iLoop in range(gc.getMAX_CIV_PLAYERS()):
		pLoop = gc.getPlayer(iLoop)
		if not pLoop.isAlive():
			continue
		if bEnemy and not pTeam.isAtWar(pLoop.getTeam()):
			continue
		if not bEnemy and pLoop.getTeam() != iTeam:
			continue
		(unit, iIter) = pLoop.firstUnit(False)
		while unit:
			if unit.getDomainType() == DomainTypes.DOMAIN_SEA and unit.getDamage() == 0:
				lShips.append((plotDistance(unit.getX(), unit.getY(), WW2_PIPS_KISKA[0], WW2_PIPS_KISKA[1]), iLoop, unit.getID()))
			(unit, iIter) = pLoop.nextUnit(iIter, False)
	lShips.sort()
	for (iDist, iOwner, iID) in lShips[:iMax]:
		unit = gc.getPlayer(iOwner).getUnit(iID)
		unit.setDamage(unit.maxHitPoints() / 2, PlayerTypes.NO_PLAYER)
	return min(iMax, len(lShips))

def ww2PipsSinkTransport(iTeam, bEnemy):
	# Tigran, 19 Dec: Open fire also costs a transport. The Transport or Liberty Ship (UNITCLASS_TRANSPORT) closest
	# to Kiska of the team (bEnemy False) or of its enemies (bEnemy True) is sunk with all it carries; a random one
	# of those equally close. Returns the sunk ship's name and the number of units lost with it, or None.
	pTeam = gc.getTeam(iTeam)
	iClass = gc.getInfoTypeForString('UNITCLASS_TRANSPORT')
	lBest = []
	iBestDist = 9999
	for iLoop in range(gc.getMAX_CIV_PLAYERS()):
		pLoop = gc.getPlayer(iLoop)
		if not pLoop.isAlive():
			continue
		if bEnemy and not pTeam.isAtWar(pLoop.getTeam()):
			continue
		if not bEnemy and pLoop.getTeam() != iTeam:
			continue
		(unit, iIter) = pLoop.firstUnit(False)
		while unit:
			if unit.getUnitClassType() == iClass:
				iDist = plotDistance(unit.getX(), unit.getY(), WW2_PIPS_KISKA[0], WW2_PIPS_KISKA[1])
				if iDist < iBestDist:
					iBestDist = iDist
					lBest = []
				if iDist == iBestDist:
					lBest.append((iLoop, unit.getID()))
			(unit, iIter) = pLoop.nextUnit(iIter, False)
	if not lBest:
		return None
	(iOwner, iID) = lBest[gc.getGame().getSorenRandNum(len(lBest), 'Pips transport')]
	pShip = gc.getPlayer(iOwner).getUnit(iID)
	szShip = pShip.getName()
	pPlot = pShip.plot()
	lCargo = []
	for i in range(pPlot.getNumUnits()):
		pCargo = pPlot.getUnit(i)
		pCarrier = pCargo.getTransportUnit()
		if not pCarrier.isNone() and pCarrier.getOwner() == iOwner and pCarrier.getID() == iID:
			lCargo.append(pCargo)
	for pCargo in lCargo:
		pCargo.kill(False, PlayerTypes.NO_PLAYER)
	pShip.kill(False, PlayerTypes.NO_PLAYER)
	return (szShip, len(lCargo))

def ww2ResolvePips(iPlayer, iChoice):
	pPlayer = gc.getPlayer(iPlayer)
	iTeam = pPlayer.getTeam()
	# The sign stays for the player to look at; from now on the radar refresh treats it as an old radar sign.
	gc.getGame().setScriptData(ww2PipsClearSignTag(gc.getGame().getScriptData()))
	global WW2_PIPS_TEST
	bReal = gc.getGame().getSorenRandNum(2, "Pips real") == 0
	if WW2_PIPS_TEST is not None:
		bReal = WW2_PIPS_TEST[0]
		WW2_PIPS_TEST = None
	pKiska = gc.getMap().plot(WW2_PIPS_KISKA[0], WW2_PIPS_KISKA[1])
	szName = pPlayer.getCivilizationShortDescription(0)
	if iChoice == 1 and not bReal:
		# Right call: the pips were ghosts; Kiska gets a Garrison with Medic I.
		if pKiska.isCity() and gc.getPlayer(pKiska.getOwner()).getTeam() == iTeam:
			ww2PipsGarrison(pKiska.getOwner(), pKiska)
			szMsg = localText.getText("TXT_KEY_WW2_PIPS_IGNORE_RIGHT", (szName,))
		else:
			szMsg = localText.getText("TXT_KEY_WW2_PIPS_IGNORE_RIGHT_NO_CITY", (szName,))
	elif iChoice == 1:
		# Wrong call: the contacts were real and the nearest enemy lands on Kiska.
		iEnemy = ww2PipsEnemy(iPlayer)
		if iEnemy < 0 or not pKiska.isCity():
			szMsg = localText.getText("TXT_KEY_WW2_PIPS_IGNORE_RIGHT_NO_CITY", (szName,))
		else:
			pEnemy = gc.getPlayer(iEnemy)
			pEnemyTeam = gc.getTeam(pEnemy.getTeam())
			if pEnemyTeam.isAtWar(gc.getPlayer(pKiska.getOwner()).getTeam()):
				# Land units in the city are taken prisoner; ships and planes leave for the nearest valid tile.
				lUnits = []
				for i in range(pKiska.getNumUnits()):
					lUnits.append(pKiska.getUnit(i))
				for unit in lUnits:
					if unit.getDomainType() == DomainTypes.DOMAIN_LAND and pEnemyTeam.isAtWar(unit.getTeam()):
						unit.kill(False, iEnemy)
				iOldOwner = pKiska.getOwner()
				pEnemy.acquireCity(pKiska.getPlotCity(), False, True)
				ww2PipsClaims(pKiska, iEnemy, iOldOwner)
				lUnits = []
				for i in range(pKiska.getNumUnits()):
					lUnits.append(pKiska.getUnit(i))
				for unit in lUnits:
					if pEnemyTeam.isAtWar(unit.getTeam()):
						unit.jumpToNearestValidPlot()
			if pKiska.isCity() and pKiska.getOwner() == iEnemy:
				ww2PipsGarrison(iEnemy, pKiska)
				szMsg = localText.getText("TXT_KEY_WW2_PIPS_IGNORE_WRONG", (szName, pEnemy.getCivilizationShortDescription(0)))
			else:
				szMsg = localText.getText("TXT_KEY_WW2_PIPS_IGNORE_RIGHT_NO_CITY", (szName,))
	elif bReal:
		# Right call: a transport of the enemy goes down with its cargo and the next 2 closest unhurt enemy ships are hit.
		tSunk = ww2PipsSinkTransport(iTeam, True)
		iCount = ww2PipsDamageShips(iTeam, True, 2)
		szMsg = localText.getText("TXT_KEY_WW2_PIPS_FIRE_RIGHT", (szName, iCount))
		if tSunk:
			szMsg += " " + localText.getText("TXT_KEY_WW2_PIPS_TRANSPORT_SUNK", (tSunk[0], tSunk[1]))
	else:
		# Wrong call: shooting at ghosts in the fog hits its own side.
		# Build 29 (Tigran, 19 Dec): also one of its own transports, with its cargo, and only 2 damaged ships.
		tSunk = ww2PipsSinkTransport(iTeam, False)
		iCount = ww2PipsDamageShips(iTeam, False, 2)
		szMsg = localText.getText("TXT_KEY_WW2_PIPS_FIRE_WRONG", (szName, iCount))
		if tSunk:
			szMsg += " " + localText.getText("TXT_KEY_WW2_PIPS_TRANSPORT_SUNK", (tSunk[0], tSunk[1]))
	for iLoop in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iLoop).isAlive() and gc.getPlayer(iLoop).isHuman():
			CyInterface().addMessage(iLoop, True, gc.getEVENT_MESSAGE_TIME(), szMsg, "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", gc.getInfoTypeForString("COLOR_YELLOW"), WW2_PIPS_KISKA[0], WW2_PIPS_KISKA[1], True, True)
	CvUtil.pyPrint("WW2 turn %d: Pips: player %d choice %d real %d: %s" % (gc.getGame().getGameTurn(), iPlayer, iChoice, int(bReal), szMsg))

def canTriggerMidgetSydney(argsList):
	kTriggeredData = argsList[0]
	if gc.getGame().getGameTurn() != 33 or kTriggeredData.ePlayer == 0 or not ww2JapanIsAI():
		return false
	if not ww2OwnsCity(kTriggeredData.ePlayer, (77, 9)):
		return false
	return gc.getTeam(gc.getPlayer(0).getTeam()).isAtWar(gc.getPlayer(kTriggeredData.ePlayer).getTeam())

def applyMidgetSydney(argsList):
	'''Sydney Harbour, 31 May 1942 (turn 33, Japan AI). The weakest ship of the Commonwealth or an ally in SYDNEY (77,9) is badly
	damaged (left at 30% health or worse). Build 35 (Tigran, 28 Dec 2026: "have one fishing boat destroyed in city radius if harbor
	was empty. If there are no improvements nothing happens. And one midget must be placed in coastal tile as if stranded"): with no
	such ship in port, one Fishing Boats of the Commonwealth in SYDNEY's 21 tiles, picked at random, is destroyed instead. Either way a
	Japanese Ko-hyoteki lies stranded on a free water tile next to SYDNEY (Tigran: "Placing on land looks awkward"), badly damaged and
	immobile for the rest of the war, so it never attacks; it may stay and defend on the water (DLL, CvPlot::isValidDomainForAction),
	hidden like a submarine, so destroyers, submarines and torpedo bombers can find and sink it. Cost: a few tiles, once a game.'''
	kTriggeredData = argsList[1]
	iPlayer = kTriggeredData.ePlayer
	iTeam = gc.getPlayer(iPlayer).getTeam()
	plot = gc.getMap().plot(77, 9)
	pTarget = None
	for i in range(plot.getNumUnits()):
		unit = plot.getUnit(i)
		if unit.getTeam() == iTeam and unit.getDomainType() == DomainTypes.DOMAIN_SEA:
			if pTarget == None or unit.baseCombatStr() < pTarget.baseCombatStr():
				pTarget = unit
	if pTarget != None:
		pTarget.setDamage(max(pTarget.getDamage(), 70), 0)
		szText = localText.getText("TXT_KEY_WW2_MIDGET_SYDNEY_SHIP", (pTarget.getWW2LogName(), ))
		CvUtil.pyPrint("WW2 Sydney midgets: %s damaged to 30%% health or less" % pTarget.getName())
	else:
		# the harbour was empty: one Fishing Boats near SYDNEY, if there is one
		iBoats = gc.getInfoTypeForString("IMPROVEMENT_FISHING_BOATS")
		lBoats = []
		pCity = plot.getPlotCity()
		for i in range(gc.getNUM_CITY_PLOTS()):
			pLoopPlot = pCity.getCityIndexPlot(i)
			if pLoopPlot != None and not pLoopPlot.isNone() and pLoopPlot.getOwner() == iPlayer and pLoopPlot.getImprovementType() == iBoats:
				lBoats.append(pLoopPlot)
		szText = ""
		if lBoats:
			pBoats = lBoats[gc.getGame().getSorenRandNum(len(lBoats), "Sydney midgets: fishing boats")]
			pBoats.setImprovementType(-1)
			szText = localText.getText("TXT_KEY_WW2_MIDGET_SYDNEY_BOATS", ())
			CvUtil.pyPrint("WW2 Sydney midgets: empty harbour, Fishing Boats at (%d,%d) destroyed" % (pBoats.getX(), pBoats.getY()))
		else:
			CvUtil.pyPrint("WW2 Sydney midgets: empty harbour and no Fishing Boats, nothing hit")
	if szText:
		CyInterface().addMessage(iPlayer, True, gc.getEVENT_MESSAGE_TIME(), szText, "AS2D_BOMBARDED", InterfaceMessageTypes.MESSAGE_TYPE_INFO, "", gc.getInfoTypeForString("COLOR_RED"), 77, 9, True, True)

	# the stranded midget: a free water tile next to SYDNEY, picked at random
	iKo = gc.getInfoTypeForString("UNIT_KO_HYOTEKI")
	pJapan = gc.getPlayer(0)
	lShore = []
	for dx in (-1, 0, 1):
		for dy in (-1, 0, 1):
			pLoopPlot = gc.getMap().plot(77 + dx, 9 + dy)
			if pLoopPlot.isNone() or not pLoopPlot.isWater() or pLoopPlot.isImpassable() or pLoopPlot.getNumUnits() > 0:
				continue
			lShore.append(pLoopPlot)
	if iKo < 0 or not pJapan.isAlive() or not lShore:
		CvUtil.pyPrint("WW2 Sydney midgets: no free water tile next to SYDNEY, no stranded midget")
		return
	pShore = lShore[gc.getGame().getSorenRandNum(len(lShore), "Sydney midgets: stranded midget")]
	pMidget = pJapan.initUnit(iKo, pShore.getX(), pShore.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
	pMidget.setName("Chuman (I-27)") # M-14, caught in the harbour net on 31 May 1942
	pMidget.setImmobileTimer(999) # first: only an immobile midget may stand on water (DLL)
	pMidget.setDamage(75, 0) # its crew spent: an easy kill
	pMidget.finishMoves()
	CyInterface().addMessage(iPlayer, True, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_WW2_MIDGET_SYDNEY_WRECK", (pMidget.getWW2LogName(), )), "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, pMidget.getButton(), gc.getInfoTypeForString("COLOR_YELLOW"), pShore.getX(), pShore.getY(), True, True)
	CvUtil.pyPrint("WW2 Sydney midgets: a stranded midget at (%d,%d)" % (pShore.getX(), pShore.getY()))


###### Midgets defend Tokyo (build 26 patch) ######
# Tigran: "We can replace Madagascar with Tokyo in the event of any surface ship blocking Tokyo harbor -- 3 midgets
# can spawn to protect, like in 1945". Once a game, for Japan (human or AI), while Tokyo is Japanese: when an
# enemy surface ship (not a submarine) is on a water tile next to Tokyo, 3 Ko-hyoteki appear in Tokyo. The check
# looks at Tokyo's 8 neighbouring tiles once a turn, for Japan only: no cost to speak of, and nothing can loop.

tWW2Tokyo = (66, 78)

def ww2EnemySurfaceShipNextTo(iPlayer, tCity):
	pTeam = gc.getTeam(gc.getPlayer(iPlayer).getTeam())
	for dx in (-1, 0, 1):
		for dy in (-1, 0, 1):
			if dx == 0 and dy == 0:
				continue
			pPlot = gc.getMap().plot(tCity[0] + dx, tCity[1] + dy)
			if pPlot.isNone() or not pPlot.isWater():
				continue
			for i in range(pPlot.getNumUnits()):
				unit = pPlot.getUnit(i)
				if unit.getDomainType() != DomainTypes.DOMAIN_SEA or unit.isCargo():
					continue
				if gc.getUnitInfo(unit.getUnitType()).getInvisibleType() != -1:
					continue # a submarine
				if pTeam.isAtWar(unit.getTeam()):
					return True
	return False

def canTriggerMidgetTokyo(argsList):
	kTriggeredData = argsList[0]
	if kTriggeredData.ePlayer != 0:
		return False
	if not ww2OwnsCity(0, tWW2Tokyo):
		return False
	return ww2EnemySurfaceShipNextTo(0, tWW2Tokyo)

def applyMidgetTokyo(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	iType = gc.getInfoTypeForString("UNIT_KO_HYOTEKI")
	for i in range(3):
		player.initUnit(iType, tWW2Tokyo[0], tWW2Tokyo[1], UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	CvUtil.pyPrint("WW2 event: midgets defend Tokyo, turn %d, 3 Ko-hyoteki for player %d" % (gc.getGame().getGameTurn(), kTriggeredData.ePlayer))


###### Japanese Carrier Commissioned - Shinano, 19 November 1944 (build 26) ######
# Tigran: "Shinano is the most iconic story to me": what if she had not been sunk on her way to Kure.
# A Carrier II with only the red Heavy Carrier (+1 cargo), Medic 1 and Medic 2 promotions and no free
# experience, unlike the other event ships, and one squadron aboard: one A6M5 Zero. In Tokyo, else Osaka,
# else Nagasaki, whichever Japan still holds; no event if none.

tWW2ShinanoPorts = ((66, 78), (63, 76), (57, 75)) # Tokyo, Osaka, Nagasaki

def canTriggerShinano(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "SHINANO"): # build 30 console test (Army-Navy rivalry)
		return True
	if gc.getGame().getGameTurn() != 93 or kTriggeredData.ePlayer != 0:
		return false
	for tPort in tWW2ShinanoPorts:
		if ww2OwnsCity(0, tPort):
			return true
	return false

def applyShinano(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	plot = None
	for tPort in tWW2ShinanoPorts:
		if ww2OwnsCity(0, tPort):
			plot = gc.getMap().plot(tPort[0], tPort[1])
			break
	if plot == None:
		return
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_CARRIER_2')
	carrier = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CARRIER_SEA, DirectionTypes.DIRECTION_SOUTH)
	carrier.setName("IJN Shinano")
	lKeep = [gc.getInfoTypeForString(szPromo) for szPromo in ("PROMOTION_HEAVY_CARRIER", "PROMOTION_MEDIC1", "PROMOTION_MEDIC2")]
	for iPromo in range(gc.getNumPromotionInfos()):
		carrier.setHasPromotion(iPromo, iPromo in lKeep)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_A6M5_ZERO')
	plane = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_DEFENSE_AIR, DirectionTypes.DIRECTION_SOUTH)
	plane.setMoves(0)
	if carrier.cargoSpaceAvailable(plane.getSpecialUnitType(), plane.getDomainType()) > 0:
		plane.setTransportUnit(carrier)


###### Japanese Carriers Commissioned - Junyo, 3 May 1942 ######

def canTriggerJunyo(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "JUNYO"): # build 30 console test (Army-Navy rivalry)
		return True
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 31:
		if kTriggeredData.ePlayer == 0:
			return true

	return false


def applyJunyo(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(57, 75) # Nagasaki

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("IJN Junyo")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_HEAVY_CARRIER"), True)
	unit.setExperience(2,2)



###### Japanese Carriers Commissioned - Hiyo, 31 July 1942 ######

def canTriggerHiyo(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "HIYO"): # build 30 console test (Army-Navy rivalry)
		return True
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 37:
		if kTriggeredData.ePlayer == 0:
			return true

	return false


def applyHiyo(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(56, 76) # Off Nagasaki

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_LIGHT_CARRIER')

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("IJN Hiyo")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_HEAVY_CARRIER"), True)
	unit.setExperience(2,2)


###### German Submarines Arrive - September 1944 ######

def canTriggerGermanSubs(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "TAIHO"): # build 30 console test (Army-Navy rivalry)
		return True
	player = gc.getPlayer(kTriggeredData.ePlayer)

	if gc.getGame().getGameTurn() == 76:
		if kTriggeredData.ePlayer == 0:
			return true

	return false


def applyGermanSubs(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(66, 78) # Tokyo
	if (gc.getMap().plot(27,46).getPlotCity().getOwner() == 0):
		plot = gc.getMap().plot(27,46) # Medan
	elif (gc.getMap().plot(34,43).getPlotCity().getOwner() == 0):
		plot = gc.getMap().plot(34,43) # Singapore

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SUBMARINE_2')
	# build 30: a sea AI (it had the land AI "attack", fixed by the DLL's wrong-domain guard on turn 77 of the long run);
	# as a Submarine II it raids like every submarine (CvUnitAI::AI_ww2RaiderMove)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_RESERVE_SEA, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("U-boat Force")
	unit.setExperience(5,5)

###### Japanese Carriers Commissioned - Taiho, 7 March 1944 ######

# def canTriggerTaiho(argsList):
#	kTriggeredData = argsList[0]
#	player = gc.getPlayer(kTriggeredData.ePlayer)
#
#	if gc.getGame().getGameTurn() == 76:
#		if kTriggeredData.ePlayer == 0:
#			return true
#
#	return false
#
#
#        def applyTaiho(argsList):
#	iEvent = argsList[0]
#	kTriggeredData = argsList[1]
#	player = gc.getPlayer(kTriggeredData.ePlayer)

	plot = gc.getMap().plot(56, 76) # Off Nagasaki

	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_SHOKAKU')

	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_CARRIER_SEA, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("IJN Taiho")
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
	unit.setExperience(2,2)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_KATE_2')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_D4Y_JUDY')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_A6M5_ZERO')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), 'UNIT_A6M5_ZERO')
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	unit.setMoves(0)

######## WWII in the Pacific+ (Tigranes, build 30): German raiders for Japan, each fires once per game ########
# Tigran's spec (19 Dec 2026): Thor enters at the west edge south of Addu at Early July 1942 (turn 36); Michel at
# the same edge at Early November 1942 (turn 44), its second cruise being the computer's one return; the
# Monsun U-boats reach the Malacca Strait near Medan at Early October 1943 (turn 66), or Singapore if Japan has
# lost Medan, or Tokyo if Japan has lost both, as Submarine II with Commerce Raiding, else Submarine I. Japan (player 0) owns every unit. Each one
# goes on the nearest water tile to its spot that is not a city and holds no other team's unit. The triggers are
# not recurring, so each fires once; the turn checks cost one comparison per player per turn.

WW2_THOR_SPOT = (0, 25)
WW2_MICHEL_SPOT = (0, 20)
WW2_MEDAN = (27, 46)
WW2_SINGAPORE = (34, 43)
WW2_TOKYO = (66, 78)
WW2_MONSUN_NAMES = ("U-168", "U-183", "U-188")

def ww2RaiderSpot(iX, iY, iTeam):
	'Nearest water plot to (iX, iY), up to 7 tiles away, that is not a city and holds no other team unit; None if none.'
	pMap = gc.getMap()
	for iRange in range(8):
		for iDX in range(-iRange, iRange + 1):
			for iDY in range(-iRange, iRange + 1):
				if max(abs(iDX), abs(iDY)) != iRange:
					continue
				x = iX + iDX
				y = iY + iDY
				if x < 0 or y < 0 or x >= pMap.getGridWidth() or y >= pMap.getGridHeight():
					continue
				pPlot = pMap.plot(x, y)
				if not pPlot.isWater() or pPlot.isCity() or pPlot.isImpassable():
					continue
				bClear = True
				for i in range(pPlot.getNumUnits()):
					if pPlot.getUnit(i).getTeam() != iTeam:
						bClear = False
						break
				if bClear:
					return pPlot
	return None

def ww2RaiderJapanTurn(kTriggeredData, iTurn):
	return kTriggeredData.ePlayer == 0 and gc.getGame().getGameTurn() == iTurn and gc.getPlayer(0).isAlive()

def ww2RaiderHilfskreuzer(kTriggeredData, tSpot, szName):
	player = gc.getPlayer(kTriggeredData.ePlayer)
	iType = gc.getInfoTypeForString("UNIT_GERMAN_TRANSPORT")
	pPlot = ww2RaiderSpot(tSpot[0], tSpot[1], player.getTeam())
	if iType < 0 or pPlot == None:
		print "PY:WW2 raider %s: no unit type or no free water" % szName
		return
	unit = player.initUnit(iType, pPlot.getX(), pPlot.getY(), UnitAITypes.UNITAI_PIRATE_SEA, DirectionTypes.DIRECTION_EAST)
	unit.setName(szName)
	unit.setExperience(5, -1)
	print "PY:WW2 raider %s arrives at %d,%d" % (szName, pPlot.getX(), pPlot.getY())

def canTriggerThor(argsList):
	return ww2RaiderJapanTurn(argsList[0], 36)

def applyThor(argsList):
	ww2RaiderHilfskreuzer(argsList[1], WW2_THOR_SPOT, "KMS Thor")

def canTriggerMichel(argsList):
	return ww2RaiderJapanTurn(argsList[0], 44)

def applyMichel(argsList):
	ww2RaiderHilfskreuzer(argsList[1], WW2_MICHEL_SPOT, "KMS Michel")

def ww2MonsunBase():
	'Medan if Japan holds it, else Singapore, else Tokyo (Tigran, 19 Dec), else None (no base: the boats do not come).'
	for (x, y) in (WW2_MEDAN, WW2_SINGAPORE, WW2_TOKYO):
		pPlot = gc.getMap().plot(x, y)
		if pPlot.isCity() and pPlot.getPlotCity().getOwner() == 0:
			return (x, y)
	return None

def canTriggerMonsun(argsList):
	return ww2RaiderJapanTurn(argsList[0], 66) and ww2MonsunBase() != None

def applyMonsun(argsList):
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	tBase = ww2MonsunBase()
	if tBase == None:
		return
	iType = gc.getInfoTypeForString("UNIT_SUBMARINE")
	if gc.getTeam(player.getTeam()).isHasTech(gc.getInfoTypeForString("TECH_RAIDER_PATROL")):
		iType = gc.getInfoTypeForString("UNIT_SUBMARINE_2")
	for szName in WW2_MONSUN_NAMES:
		pPlot = ww2RaiderSpot(tBase[0], tBase[1], player.getTeam())
		if pPlot == None:
			print "PY:WW2 raider %s: no free water" % szName
			continue
		unit = player.initUnit(iType, pPlot.getX(), pPlot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(szName)
		unit.setExperience(5, -1)
		print "PY:WW2 raider %s (%s) arrives at %d,%d" % (szName, gc.getUnitInfo(iType).getType(), pPlot.getX(), pPlot.getY())

######## WWII in the Pacific+ (Tigranes, build 11): capture events, each fires once per game ########
# Ulithi (70,49) starts Japanese; the first time America or Britain takes it, the captor gets a Naval Air
# Station with three carrier planes. Rabaul (78,38) starts British; the first time Japan takes it, Japan gets
# two Garrison '41, a Naval Air Station with a Zero, and two H8K Emily flying boats.
# "Once per game" is kept in the game's script data, so it survives save and load.

tWW2Ulithi = (70, 49)
tWW2Rabaul = (78, 38)

def ww2EventDone(szFlag):
	return gc.getGame().getScriptData().find("<" + szFlag + ">") != -1

def ww2SetEventDone(szFlag):
	gc.getGame().setScriptData(gc.getGame().getScriptData() + "<" + szFlag + ">")

def ww2OwnsCity(iPlayer, tCoords):
	plot = gc.getMap().plot(tCoords[0], tCoords[1])
	return plot.isCity() and plot.getPlotCity().getOwner() == iPlayer

def ww2GiveUnit(player, szUnit, plot, eUnitAI):
	iUnitType = CvUtil.findInfoTypeNum(gc.getUnitInfo, gc.getNumUnitInfos(), szUnit)
	unit = player.initUnit(iUnitType, plot.getX(), plot.getY(), eUnitAI, DirectionTypes.DIRECTION_SOUTH)
	unit.setExperience(5,5)
	# The events fire the moment the city is taken: new units act from next turn.
	unit.finishMoves()
	return unit

def ww2GiveAirStation(player, plot, lPlanes):
	# Naval Air Station with its planes on board (three carrier planes fit on it).
	nas = ww2GiveUnit(player, 'UNIT_CARRIER', plot, UnitAITypes.UNITAI_CARRIER_SEA)
	nas.setName("NAS " + plot.getPlotCity().getName())
	for szPlane, eUnitAI in lPlanes:
		unit = ww2GiveUnit(player, szPlane, plot, eUnitAI)
		unit.setMoves(0)
		if nas.cargoSpaceAvailable(unit.getSpecialUnitType(), unit.getDomainType()) > 0:
			unit.setTransportUnit(nas)

def canTriggerUlithiUSA(argsList):
	kTriggeredData = argsList[0]
	if kTriggeredData.ePlayer != 1 or ww2EventDone("ULITHI"):
		return false
	return ww2OwnsCity(1, tWW2Ulithi)

def canTriggerUlithiUK(argsList):
	kTriggeredData = argsList[0]
	if kTriggeredData.ePlayer != 2 or ww2EventDone("ULITHI"):
		return false
	return ww2OwnsCity(2, tWW2Ulithi)

def applyUlithi(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	if ww2EventDone("ULITHI") or not ww2OwnsCity(kTriggeredData.ePlayer, tWW2Ulithi):
		return
	ww2SetEventDone("ULITHI")
	plot = gc.getMap().plot(tWW2Ulithi[0], tWW2Ulithi[1])
	if kTriggeredData.ePlayer == 1:
		# A late-1944 fast-carrier air group
		lPlanes = [('UNIT_HELLCAT', UnitAITypes.UNITAI_DEFENSE_AIR), ('UNIT_AVENGER', UnitAITypes.UNITAI_CARRIER_AIR), ('UNIT_HELLDIVER', UnitAITypes.UNITAI_CARRIER_AIR)]
	else:
		# The British Pacific Fleet's air groups, which staged at Ulithi in March 1945
		lPlanes = [('UNIT_CORSAIR', UnitAITypes.UNITAI_DEFENSE_AIR), ('UNIT_SEAFIRE', UnitAITypes.UNITAI_DEFENSE_AIR), ('UNIT_TARPON', UnitAITypes.UNITAI_CARRIER_AIR)]
	ww2GiveAirStation(player, plot, lPlanes)
	# Anti-aircraft guns for the anchorage
	ww2GiveUnit(player, 'UNIT_FLAK', plot, UnitAITypes.UNITAI_CITY_DEFENSE)

def canTriggerRabaul(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "RABAUL"): # build 30 console test (Army-Navy rivalry)
		return True
	if kTriggeredData.ePlayer != 0 or ww2EventDone("RABAUL"):
		return false
	return ww2OwnsCity(0, tWW2Rabaul)

def applyRabaul(argsList):
	iEvent = argsList[0]
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	if ww2EventDone("RABAUL") or not ww2OwnsCity(kTriggeredData.ePlayer, tWW2Rabaul):
		return
	ww2SetEventDone("RABAUL")
	plot = gc.getMap().plot(tWW2Rabaul[0], tWW2Rabaul[1])
	# The garrisons are city defenders, so the AI keeps them in the fortress.
	ww2GiveUnit(player, 'UNIT_MACHINE_GUN', plot, UnitAITypes.UNITAI_CITY_DEFENSE)
	ww2GiveUnit(player, 'UNIT_MACHINE_GUN', plot, UnitAITypes.UNITAI_CITY_DEFENSE)
	# The Emily is a flying boat like the Catalina, so it rides the Naval Air Station too.
	ww2GiveAirStation(player, plot, [('UNIT_A6M2_ZERO', UnitAITypes.UNITAI_DEFENSE_AIR), ('UNIT_H8K', UnitAITypes.UNITAI_ATTACK_AIR), ('UNIT_H8K', UnitAITypes.UNITAI_ATTACK_AIR)])

######## WWII in the Pacific+ (Tigranes, build 30): Army-Navy rivalry ########
# Tigran (20 Dec 2026): "audit all Japanese events and create Army Navy rivalry whenever possible. 2 choices if one
# branch gets reinforcements. AI always has 50 50 chance." Every Japanese reinforcement event keeps its old text and
# first choice and gets a second choice, a rebuttal from the other service, which gives that service the
# reinforcements instead. Both choices of each event have the same iAIValue (1000) and no other XML effects, so the
# AI's pick (CvPlayerAI::AI_eventValue: a random number below iAIValue, then +0 to 19 percent) is a coin flip, as in
# the Battle of the Pips. "Remember Army was obsessed with China. At any given time 3/4 Army was there": Army units
# appear in a Japanese-held city with Chinese Manpower on the mainland (ww2ArmyChinaCity), except the Home Islands
# and Rabaul ones. Every choice costs one pass over Japan's cities at most, once; nothing runs every turn.

WW2_PEKING = (44, 83)                          # on the Asian mainland: its landmass is "the mainland"
WW2_MANCHURIA = ((52, 88), (51, 86), (54, 90), (51, 93)) # Hsinking, Mukden (build 30), Harbin, Qiqihar
WW2_HOME_PORTS = ((57, 75), (59, 77), (66, 78), (63, 76)) # Nagasaki, Hiroshima, Tokyo, Osaka

# Test only: set by ww2TestRivalryPopup from the Python console, never by the game. (trigger name, turn): that
# trigger's own conditions are skipped on that turn. The triggers are not recurring, so a tested one is used up.
WW2_RIVALRY_TEST = None

def ww2RivalryTestTrigger(kTriggeredData, szName):
	return WW2_RIVALRY_TEST is not None and WW2_RIVALRY_TEST == (szName, gc.getGame().getGameTurn()) and kTriggeredData.ePlayer == 0

def ww2CivUnit(iPlayer, szClass):
	'The nation\'s own unit of a unit class (Japan: Ha-Go light tank, Type 97 tank, Chi-Nu heavy tank), with or without the tech; -1 if none.'
	iClass = gc.getInfoTypeForString(szClass)
	if iClass < 0:
		return -1
	return gc.getCivilizationInfo(gc.getPlayer(iPlayer).getCivilizationType()).getCivilizationUnits(iClass)

def ww2JapaneseInfantry(iPlayer):
	'Japanese Infantry \'41, \'43 or \'45 by Assault Rifles and Mechanized Wave, as in the Home Islands events.'
	team = gc.getTeam(gc.getPlayer(iPlayer).getTeam())
	szUnit = 'UNIT_NIPPONESE'
	if team.isHasTech(gc.getInfoTypeForString('TECH_ASSAULT_RIFLES')):
		szUnit = 'UNIT_NIPPONESE_2'
	if team.isHasTech(gc.getInfoTypeForString('TECH_MECHANIZED_WAVE')):
		szUnit = 'UNIT_NIPPONESE_3'
	return gc.getInfoTypeForString(szUnit)

def ww2LedSubmarine(player, plot, szName):
	'Build 37 (Tigran, 2 Jan 2027: USS Tang and USS Barb "lead by great general plus 10 starting XP"; "Richard O\'Kane and Eugene B. Fluckey should be the names of those Great Generals"). A Submarine II with Commerce Raiding, else a Submarine I, with a Great General aboard as if one had joined it (the stock leader promotion and leader unit type, as WW2Yamamoto.board does) and 10 experience. The skipper is named in the unit name; if she is sunk the stock message tells of it.'
	unit = player.initUnit(ww2JapaneseSubmarine(player.getID()), plot.getX(), plot.getY(), UnitAITypes.UNITAI_RESERVE_SEA, DirectionTypes.DIRECTION_SOUTH)
	unit.setName(szName)
	unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_LEADER"), True)
	unit.setLeaderUnitType(gc.getInfoTypeForString("UNIT_GREAT_GENERAL"))
	unit.setExperience(10,10)
	return unit

def ww2JapaneseSubmarine(iPlayer):
	'Submarine II with Commerce Raiding, else Submarine I (as for the Monsun boats).'
	if gc.getTeam(gc.getPlayer(iPlayer).getTeam()).isHasTech(gc.getInfoTypeForString('TECH_RAIDER_PATROL')):
		return gc.getInfoTypeForString('UNIT_SUBMARINE_2')
	return gc.getInfoTypeForString('UNIT_SUBMARINE')

def ww2CityFits(pCity, bCoastal):
	return not bCoastal or pCity.isCoastal(gc.getMIN_WATER_SIZE_FOR_OCEAN())

def ww2ArmyChinaCity(iPlayer, lPrefer=(), bCoastal=False):
	'''Where the Army's reinforcements go: the first city in lPrefer this player holds, else its most populous city with
	Chinese Manpower (RELIGION_HINDUISM) on the mainland (Peking's landmass), else its capital, else its most populous
	city; with bCoastal only coastal cities count (for a ship). None if there is none. One pass over the cities.'''
	player = gc.getPlayer(iPlayer)
	for (x, y) in lPrefer:
		pPlot = gc.getMap().plot(x, y)
		if pPlot.isCity() and pPlot.getOwner() == iPlayer and ww2CityFits(pPlot.getPlotCity(), bCoastal):
			return pPlot.getPlotCity()
	iChinese = gc.getInfoTypeForString('RELIGION_HINDUISM')
	iMainland = gc.getMap().plot(WW2_PEKING[0], WW2_PEKING[1]).getArea()
	pChina = None
	pAny = None
	(pCity, iter) = player.firstCity(False)
	while pCity:
		if ww2CityFits(pCity, bCoastal):
			if pAny is None or pCity.getPopulation() > pAny.getPopulation():
				pAny = pCity
			if iChinese >= 0 and pCity.isHasReligion(iChinese) and pCity.plot().getArea() == iMainland:
				if pChina is None or pCity.getPopulation() > pChina.getPopulation():
					pChina = pCity
		(pCity, iter) = player.nextCity(iter, False)
	if pChina is not None:
		return pChina
	pCapital = player.getCapitalCity()
	if not pCapital.isNone() and ww2CityFits(pCapital, bCoastal):
		return pCapital
	return pAny

def ww2HomePort(iPlayer, tPorts=WW2_HOME_PORTS):
	'The first of these ports the player holds, else its capital, else None.'
	for tPort in tPorts:
		if ww2OwnsCity(iPlayer, tPort):
			return gc.getMap().plot(tPort[0], tPort[1]).getPlotCity()
	pCapital = gc.getPlayer(iPlayer).getCapitalCity()
	if pCapital.isNone():
		return None
	return pCapital

def ww2RivalryUnits(lUnits):
	'[(type, count), ...] -> "2 Chi-Nu, 1 Mobile Artillery"'
	lText = []
	for (iType, iCount) in lUnits:
		if iType >= 0:
			lText.append("%d %s" % (iCount, gc.getUnitInfo(iType).getDescription()))
	return ", ".join(lText)

def ww2RivalryHelp(lUnits, pCity):
	if pCity is None:
		return localText.getText("TXT_KEY_WW2_RIVALRY_HELP_NO_CITY", ())
	return localText.getText("TXT_KEY_WW2_RIVALRY_HELP", (ww2RivalryUnits(lUnits), pCity.getName()))

def ww2RivalrySpawn(iPlayer, szEvent, lUnits, pCity, iExperience):
	'''Gives lUnits [(type, count)] in pCity with their default AI and iExperience, tells a human player where they are,
	and logs it. Units given at the start of the turn may move this turn, as in the other commissioning events.'''
	if pCity is None:
		CvUtil.pyPrint("WW2 turn %d: %s: no city for the units" % (gc.getGame().getGameTurn(), szEvent))
		return []
	player = gc.getPlayer(iPlayer)
	lNew = []
	for (iType, iCount) in lUnits:
		if iType < 0:
			continue
		for i in range(iCount):
			unit = player.initUnit(iType, pCity.getX(), pCity.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
			if iExperience > 0:
				unit.setExperience(iExperience, iExperience)
			lNew.append(unit)
	szUnits = ww2RivalryUnits(lUnits)
	if player.isHuman():
		CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_WW2_RIVALRY_ARRIVED", (szUnits, pCity.getName())), "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, "", gc.getInfoTypeForString("COLOR_YELLOW"), pCity.getX(), pCity.getY(), True, True)
	CvUtil.pyPrint("WW2 turn %d: %s: %s at %s (%d,%d) for player %d" % (gc.getGame().getGameTurn(), szEvent, szUnits, pCity.getName(), pCity.getX(), pCity.getY(), iPlayer))
	return lNew

def ww2SubsWithMidgets(iPlayer, szEvent, iCount, pCity):
	'''iCount submarines in pCity, each with a Ko-hyoteki midget aboard (Tigran, 20 Dec: midgets for the AI too, "Let them be
	please unless it will break anything"). Aboard, the midget sleeps (CvUnit::setTransportUnit); an AI one is moved only
	by the DLL's midget code, which is bounded (one strike, or a raid search of at most 3 paths a turn per submarine).
	Event midgets do not count against the cap of 5 a nation may build.'''
	if pCity is None:
		CvUtil.pyPrint("WW2 turn %d: %s: no city for the submarines" % (gc.getGame().getGameTurn(), szEvent))
		return
	player = gc.getPlayer(iPlayer)
	iSub = ww2JapaneseSubmarine(iPlayer)
	iMidget = gc.getInfoTypeForString('UNIT_KO_HYOTEKI')
	iLoaded = 0
	for i in range(iCount):
		sub = player.initUnit(iSub, pCity.getX(), pCity.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
		if iMidget < 0:
			continue
		midget = player.initUnit(iMidget, pCity.getX(), pCity.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		if sub.cargoSpaceAvailable(midget.getSpecialUnitType(), midget.getDomainType()) > 0:
			midget.setTransportUnit(sub)
			iLoaded += 1
	szUnits = ww2RivalryUnits([(iSub, iCount)])
	if player.isHuman():
		CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_WW2_RIVALRY_SUBS_ARRIVED", (szUnits, pCity.getName())), "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, "", gc.getInfoTypeForString("COLOR_YELLOW"), pCity.getX(), pCity.getY(), True, True)
	CvUtil.pyPrint("WW2 turn %d: %s: %s at %s, %d with a Ko-hyoteki aboard, for player %d" % (gc.getGame().getGameTurn(), szEvent, szUnits, pCity.getName(), iLoaded, iPlayer))

def ww2NavyCarrier(iPlayer, szName, pCity, szEvent):
	'An escort carrier: Light Carrier without the Heavy Carrier promotion, no planes, no experience (Kaiyo).'
	if pCity is None:
		return None
	unit = gc.getPlayer(iPlayer).initUnit(gc.getInfoTypeForString('UNIT_LIGHT_CARRIER'), pCity.getX(), pCity.getY(), UnitAITypes.UNITAI_CARRIER_SEA, DirectionTypes.DIRECTION_SOUTH)
	unit.setName(szName)
	iHeavy = gc.getInfoTypeForString("PROMOTION_HEAVY_CARRIER")
	if iHeavy >= 0:
		unit.setHasPromotion(iHeavy, False)
	CvUtil.pyPrint("WW2 turn %d: %s: %s at %s for player %d" % (gc.getGame().getGameTurn(), szEvent, szName, pCity.getName(), iPlayer))
	return unit

## The Army's choices of the old events ##

def ww2ArmyJunyo(iPlayer):
	return ([(ww2CivUnit(iPlayer, 'UNITCLASS_LIGHT_TANK'), 2)], ww2ArmyChinaCity(iPlayer))

def applyJunyoArmy(argsList):
	(lUnits, pCity) = ww2ArmyJunyo(argsList[1].ePlayer)
	ww2RivalrySpawn(argsList[1].ePlayer, "Junyo, Army choice", lUnits, pCity, 2)

def getHelpJunyoArmy(argsList):
	(lUnits, pCity) = ww2ArmyJunyo(argsList[1].ePlayer)
	return ww2RivalryHelp(lUnits, pCity)

def ww2ArmyMusashi(iPlayer):
	return ([(ww2CivUnit(iPlayer, 'UNITCLASS_HEAVY_TANK'), 2)], ww2ArmyChinaCity(iPlayer))

def applyMusashiArmy(argsList):
	(lUnits, pCity) = ww2ArmyMusashi(argsList[1].ePlayer)
	ww2RivalrySpawn(argsList[1].ePlayer, "Musashi, Army choice", lUnits, pCity, 10)

def getHelpMusashiArmy(argsList):
	(lUnits, pCity) = ww2ArmyMusashi(argsList[1].ePlayer)
	return ww2RivalryHelp(lUnits, pCity)

def ww2ArmyHiyo(iPlayer):
	return ([(ww2JapaneseInfantry(iPlayer), 2)], ww2ArmyChinaCity(iPlayer))

def applyHiyoArmy(argsList):
	(lUnits, pCity) = ww2ArmyHiyo(argsList[1].ePlayer)
	ww2RivalrySpawn(argsList[1].ePlayer, "Hiyo, Army choice", lUnits, pCity, 2)

def getHelpHiyoArmy(argsList):
	(lUnits, pCity) = ww2ArmyHiyo(argsList[1].ePlayer)
	return ww2RivalryHelp(lUnits, pCity)

def ww2ArmyCVL(iPlayer):
	# "Send the steel to Manchuria": Hsinking, Mukden, Harbin or Qiqihar first
	return ([(ww2CivUnit(iPlayer, 'UNITCLASS_TANK'), 2)], ww2ArmyChinaCity(iPlayer, WW2_MANCHURIA))

def applyJapanCVLConversionArmy(argsList):
	(lUnits, pCity) = ww2ArmyCVL(argsList[1].ePlayer)
	ww2RivalrySpawn(argsList[1].ePlayer, "Chitose and Chiyoda, Army choice", lUnits, pCity, 2)

def getHelpJapanCVLConversionArmy(argsList):
	(lUnits, pCity) = ww2ArmyCVL(argsList[1].ePlayer)
	return ww2RivalryHelp(lUnits, pCity)

def ww2ArmyShinano(iPlayer):
	return ([(ww2CivUnit(iPlayer, 'UNITCLASS_HEAVY_TANK'), 2), (ww2CivUnit(iPlayer, 'UNITCLASS_MOBILE_ARTILLERY'), 1)], ww2ArmyChinaCity(iPlayer))

def applyShinanoArmy(argsList):
	(lUnits, pCity) = ww2ArmyShinano(argsList[1].ePlayer)
	ww2RivalrySpawn(argsList[1].ePlayer, "Shinano, Army choice", lUnits, pCity, 0)

def getHelpShinanoArmy(argsList):
	(lUnits, pCity) = ww2ArmyShinano(argsList[1].ePlayer)
	return ww2RivalryHelp(lUnits, pCity)

def ww2ArmyTaiho(iPlayer):
	# Tigran, 20 Dec: "add Army Frank fighter even without tech"
	return ([(gc.getInfoTypeForString('UNIT_FRANK'), 2)], ww2ArmyChinaCity(iPlayer))

def applyTaihoArmy(argsList):
	(lUnits, pCity) = ww2ArmyTaiho(argsList[1].ePlayer)
	ww2RivalrySpawn(argsList[1].ePlayer, "Taiho, Army choice", lUnits, pCity, 2)

def getHelpTaihoArmy(argsList):
	(lUnits, pCity) = ww2ArmyTaiho(argsList[1].ePlayer)
	return ww2RivalryHelp(lUnits, pCity)

def applyRabaulArmy(argsList):
	'"Rabaul needs General Imamura\'s Eighth Area Army": the 2 Garrisons and 2 infantry at Rabaul, no air station. Once per game, like choice 1.'
	kTriggeredData = argsList[1]
	player = gc.getPlayer(kTriggeredData.ePlayer)
	if ww2EventDone("RABAUL") or not ww2OwnsCity(kTriggeredData.ePlayer, tWW2Rabaul):
		return
	ww2SetEventDone("RABAUL")
	plot = gc.getMap().plot(tWW2Rabaul[0], tWW2Rabaul[1])
	ww2GiveUnit(player, 'UNIT_MACHINE_GUN', plot, UnitAITypes.UNITAI_CITY_DEFENSE)
	ww2GiveUnit(player, 'UNIT_MACHINE_GUN', plot, UnitAITypes.UNITAI_CITY_DEFENSE)
	szInfantry = gc.getUnitInfo(ww2JapaneseInfantry(kTriggeredData.ePlayer)).getType()
	ww2GiveUnit(player, szInfantry, plot, UnitAITypes.UNITAI_CITY_DEFENSE)
	ww2GiveUnit(player, szInfantry, plot, UnitAITypes.UNITAI_CITY_DEFENSE)
	CvUtil.pyPrint("WW2 turn %d: Rabaul, Army choice: 2 Garrisons and 2 %s at Rabaul for player %d" % (gc.getGame().getGameTurn(), szInfantry, kTriggeredData.ePlayer))

def getHelpRabaulArmy(argsList):
	iPlayer = argsList[1].ePlayer
	lUnits = [(gc.getInfoTypeForString('UNIT_MACHINE_GUN'), 2), (ww2JapaneseInfantry(iPlayer), 2)]
	return ww2RivalryHelp(lUnits, gc.getMap().plot(tWW2Rabaul[0], tWW2Rabaul[1]).getPlotCity())

## The Navy's choices of the Home Islands events: submarines with a Ko-hyoteki aboard at Tokyo ##

def ww2HIDivineWind(iPlayer):
	'Both choices of the Home Islands events grant Divine Wind if Japan lacks it, as before (it is not a reinforcement).'
	team = gc.getTeam(gc.getPlayer(iPlayer).getTeam())
	iTech = gc.getInfoTypeForString('TECH_DIVINE_WIND')
	if iTech >= 0 and not team.isHasTech(iTech):
		team.setHasTech(iTech, True, iPlayer, False, False)

def ww2NavyHI(iPlayer, iCount, szEvent):
	pCity = None
	if ww2OwnsCity(iPlayer, tWW2Tokyo):
		pCity = gc.getMap().plot(tWW2Tokyo[0], tWW2Tokyo[1]).getPlotCity()
	ww2SubsWithMidgets(iPlayer, szEvent, iCount, pCity)
	ww2HIDivineWind(iPlayer)

def applyHI1Navy(argsList):
	ww2NavyHI(argsList[1].ePlayer, 2, "Home Islands 1 (Iwo Jima), Navy choice")

def applyHI2Navy(argsList):
	ww2NavyHI(argsList[1].ePlayer, 3, "Home Islands 2 (Okinawa), Navy choice")

def getHelpHI1Navy(argsList):
	return localText.getText("TXT_KEY_WW2_RIVALRY_HELP_SUBS", (ww2RivalryUnits([(ww2JapaneseSubmarine(argsList[1].ePlayer), 2)]),)) + ww2DivineWindHelpLine(argsList[1].ePlayer)

def getHelpHI2Navy(argsList):
	return localText.getText("TXT_KEY_WW2_RIVALRY_HELP_SUBS", (ww2RivalryUnits([(ww2JapaneseSubmarine(argsList[1].ePlayer), 3)]),)) + ww2DivineWindHelpLine(argsList[1].ePlayer)

## Build 30 (Tigran, 20 Dec: "it requires good in game explanation: Like Japan gets Devine Wind tech"): what the
## Divine Wind, Home Islands and X-Day events give, in the popup. No random numbers here (the popup is drawn
## before the choice).

def ww2DivineWindHelpLine(iPlayer):
	'A new line naming what Divine Wind brings, or nothing if Japan has it already.'
	iTech = gc.getInfoTypeForString('TECH_DIVINE_WIND')
	if iTech < 0 or gc.getTeam(gc.getPlayer(iPlayer).getTeam()).isHasTech(iTech):
		return ""
	return "\n" + localText.getText("TXT_KEY_WW2_DIVINE_WIND_HELP", ())

def getHelpDivineWind(argsList):
	szLine = ww2DivineWindHelpLine(argsList[1].ePlayer)
	if szLine == "":
		return localText.getText("TXT_KEY_WW2_DIVINE_WIND_KNOWN", ())
	return szLine[1:]

def ww2TokyoHelp(iPlayer, iCount):
	pPlot = gc.getMap().plot(tWW2Tokyo[0], tWW2Tokyo[1])
	szUnits = ww2RivalryUnits([(ww2JapaneseInfantry(iPlayer), iCount)])
	if pPlot.isCity():
		return localText.getText("TXT_KEY_WW2_RIVALRY_HELP", (szUnits, pPlot.getPlotCity().getName()))
	return localText.getText("TXT_KEY_WW2_HELP_NEXT_TO_TOKYO", (szUnits,))

def getHelpHI1(argsList):
	return ww2TokyoHelp(argsList[1].ePlayer, 4) + ww2DivineWindHelpLine(argsList[1].ePlayer)

def getHelpHI2(argsList):
	return ww2TokyoHelp(argsList[1].ePlayer, 6) + ww2DivineWindHelpLine(argsList[1].ePlayer)

def getHelpJapanXDay(argsList):
	# applyJapanXDay places them on 65,79, the tile next to Tokyo
	szUnits = ww2RivalryUnits([(ww2JapaneseInfantry(argsList[1].ePlayer), 10)])
	return localText.getText("TXT_KEY_WW2_HELP_NEXT_TO_TOKYO", (szUnits,)) + ww2DivineWindHelpLine(argsList[1].ePlayer)

## 1943: Absolute National Defense Zone (turn 65, Late September 1943; the Imperial conference of 30 September 1943) ##

def canTriggerDefenseZone(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "DEFENSE_ZONE"):
		return True
	return kTriggeredData.ePlayer == 0 and gc.getGame().getGameTurn() == 65 and ww2OwnsCity(0, tWW2Tokyo)

def applyDefenseZoneNavy(argsList):
	iPlayer = argsList[1].ePlayer
	ww2NavyCarrier(iPlayer, "IJN Kaiyo", ww2HomePort(iPlayer), "Defense Zone, Navy choice")

def getHelpDefenseZoneNavy(argsList):
	pCity = ww2HomePort(argsList[1].ePlayer)
	if pCity is None:
		return localText.getText("TXT_KEY_WW2_RIVALRY_HELP_NO_CITY", ())
	return localText.getText("TXT_KEY_WW2_DEFENSE_ZONE_HELP_1", (pCity.getName(),))

def ww2ArmyDefenseZone(iPlayer):
	# the Army's own convoy (the Maru Yu story): 2 infantry and a Transport in a coastal Chinese city
	return ([(ww2JapaneseInfantry(iPlayer), 2), (ww2CivUnit(iPlayer, 'UNITCLASS_TRANSPORT'), 1)], ww2ArmyChinaCity(iPlayer, (), True))

def applyDefenseZoneArmy(argsList):
	(lUnits, pCity) = ww2ArmyDefenseZone(argsList[1].ePlayer)
	ww2RivalrySpawn(argsList[1].ePlayer, "Defense Zone, Army choice", lUnits, pCity, 0)

def getHelpDefenseZoneArmy(argsList):
	(lUnits, pCity) = ww2ArmyDefenseZone(argsList[1].ePlayer)
	return ww2RivalryHelp(lUnits, pCity)

## 1945: The Last Levy (turn 98, Early February 1945), the swan song ##
# Tigran (20 Dec): "like a swan song, with free gift. Ichi Go was the most successful offensive in China so give one
# random non capital frontline KMT city to both AI and human player ... Navy reward is a random allied carrier sunk by
# kamikaze (just delete it from game with planes), and 2 more appear in capital even if no tech was obtained."

WW2_KMT = 3
WW2_KAMIKAZE_VICTIMS = (1, 2, 4) # USA, Commonwealth, Netherlands
WW2_FRONTLINE_RANGE = 3

def canTriggerLastLevy(argsList):
	kTriggeredData = argsList[0]
	if ww2RivalryTestTrigger(kTriggeredData, "LAST_LEVY"):
		return True
	return kTriggeredData.ePlayer == 0 and gc.getGame().getGameTurn() == 98 and ww2OwnsCity(0, tWW2Tokyo)

def ww2IchiGoCities(iPlayer):
	'''Ichi-Go targets: the Nationalist Chinese cities that are not its capital and are on the front (Japanese land, or a
	unit of Japan's team, within 3 tiles); with none on the front, the one nearest to a city of Japan. [] if the KMT is
	gone, at peace with Japan, or has only its capital. No random numbers here (the popup help calls it too). Cost: one
	look at the 49 tiles around each KMT city, once.'''
	pKMT = gc.getPlayer(WW2_KMT)
	player = gc.getPlayer(iPlayer)
	iTeam = player.getTeam()
	if not pKMT.isAlive() or not gc.getTeam(iTeam).isAtWar(pKMT.getTeam()):
		return []
	lFront = []
	lOther = []
	(pCity, iter) = pKMT.firstCity(False)
	while pCity:
		if not pCity.isCapital():
			bFront = False
			for iDX in range(-WW2_FRONTLINE_RANGE, WW2_FRONTLINE_RANGE + 1):
				for iDY in range(-WW2_FRONTLINE_RANGE, WW2_FRONTLINE_RANGE + 1):
					pPlot = plotXY(pCity.getX(), pCity.getY(), iDX, iDY)
					if pPlot.isNone() or pPlot.isWater():
						continue
					if pPlot.getOwner() >= 0 and gc.getPlayer(pPlot.getOwner()).getTeam() == iTeam:
						bFront = True
					else:
						for i in range(pPlot.getNumUnits()):
							if pPlot.getUnit(i).getTeam() == iTeam:
								bFront = True
								break
					if bFront:
						break
				if bFront:
					break
			if bFront:
				lFront.append((pCity.getX(), pCity.getY()))
			else:
				lOther.append((pCity.getX(), pCity.getY()))
		(pCity, iter) = pKMT.nextCity(iter, False)
	if lFront:
		return lFront
	lJapan = []
	(pCity, iter) = player.firstCity(False)
	while pCity:
		lJapan.append((pCity.getX(), pCity.getY()))
		(pCity, iter) = player.nextCity(iter, False)
	tBest = None
	iBest = -1
	for (x, y) in lOther:
		for (jx, jy) in lJapan:
			iDist = plotDistance(x, y, jx, jy)
			if tBest is None or iDist < iBest:
				tBest = (x, y)
				iBest = iDist
	if tBest is None:
		return []
	return [tBest]

def ww2RivalryNotify(szMsg, x, y):
	for iLoop in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iLoop).isAlive() and gc.getPlayer(iLoop).isHuman():
			CyInterface().addMessage(iLoop, True, gc.getEVENT_MESSAGE_TIME(), szMsg, "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", gc.getInfoTypeForString("COLOR_YELLOW"), x, y, True, True)

def ww2Tsurugi(iPlayer):
	'''Build 37 (Tigran, 2 Jan 2027: "design a unit gift like that and bundle it with Last Levy event regardless of navy or
	army pick"): the 343rd Naval Air Group "Tsurugi" (Sword), formed by Captain Minoru Genda at Matsuyama in December 1944
	from the Navy's surviving veteran pilots in the N1K2-J Shiden-Kai; its first big fight was over Kure on 19 March 1945.
	The mod has no Shiden-Kai, so it is a Ki-84 Frank, Japan's best fighter here, even without the tech, at Hiroshima (by
	Kure) or else the capital, with Combat I-III, Ace (its aces Naoshi Kanno and Shoichi Sugita) and 10 experience. Both
	choices of the event give it: neither gave a fighter before. WW2AirRoom moves it on if Hiroshima has no room.'''
	player = gc.getPlayer(iPlayer)
	pCity = None
	pPlot = gc.getMap().plot(59, 77) # Hiroshima
	if pPlot.isCity() and pPlot.getOwner() == iPlayer:
		pCity = pPlot.getPlotCity()
	else:
		pCity = player.getCapitalCity()
	if pCity is None or pCity.isNone():
		CvUtil.pyPrint("WW2 turn %d: Last Levy: no city for the 343rd Naval Air Group" % gc.getGame().getGameTurn())
		return
	unit = player.initUnit(gc.getInfoTypeForString('UNIT_FRANK'), pCity.getX(), pCity.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
	unit.setName("343rd Naval Air Group 'Tsurugi'")
	for szPromotion in ('PROMOTION_COMBAT1', 'PROMOTION_COMBAT2', 'PROMOTION_COMBAT3', 'PROMOTION_ACE'):
		unit.setHasPromotion(gc.getInfoTypeForString(szPromotion), True)
	unit.setExperience(10, 10)
	if player.isHuman():
		CyInterface().addMessage(iPlayer, False, gc.getEVENT_MESSAGE_TIME(), localText.getText("TXT_KEY_WW2_TSURUGI_ARRIVED", (pCity.getName(),)), "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, "", gc.getInfoTypeForString("COLOR_YELLOW"), pCity.getX(), pCity.getY(), True, True)
	CvUtil.pyPrint("WW2 turn %d: Last Levy: the 343rd Naval Air Group (Frank) at %s for player %d" % (gc.getGame().getGameTurn(), pCity.getName(), iPlayer))

def applyLastLevyArmy(argsList):
	'''Ichi-Go: Japan takes the city as if by trade (no razing, buildings kept by the trade rules); the units of other
	nations in it go to their own capital (Tigran, 20 Dec 2026, after the light run where the KMT retook Changde the same
	turn: "sending KMT defenders to capital instead and forcing 3 random land units airlifts from Tokyo"), or to the
	nearest tile they may hold if they have none; 3 random Japanese land combat units in Tokyo are airlifted into it; empty
	Forts and Radar Stations of the KMT side around it go to Japan, as when a city is taken (WW2CityClaims).'''
	iPlayer = argsList[1].ePlayer
	ww2Tsurugi(iPlayer)
	lCities = ww2IchiGoCities(iPlayer)
	if not lCities:
		CvUtil.pyPrint("WW2 turn %d: Last Levy, Army choice: no Nationalist city to take" % gc.getGame().getGameTurn())
		return
	(x, y) = lCities[gc.getGame().getSorenRandNum(len(lCities), "Ichi-Go city")]
	pPlot = gc.getMap().plot(x, y)
	pCity = pPlot.getPlotCity()
	szName = pCity.getName()
	gc.getPlayer(iPlayer).acquireCity(pCity, False, True)
	if not pPlot.isCity() or pPlot.getOwner() != iPlayer:
		CvUtil.pyPrint("WW2 turn %d: Last Levy, Army choice: the transfer of %s failed" % (gc.getGame().getGameTurn(), szName))
		return
	WW2CityClaims.ww2CityClaims(pPlot, iPlayer, "Last Levy")
	iTeam = gc.getPlayer(iPlayer).getTeam()
	iMoved = 0
	iToCapital = 0
	for unit in [pPlot.getUnit(i) for i in range(pPlot.getNumUnits())]:
		if not unit.isNone() and unit.getTeam() != iTeam:
			pCapital = gc.getPlayer(unit.getOwner()).getCapitalCity()
			if pCapital is not None and not pCapital.isNone():
				unit.setXY(pCapital.getX(), pCapital.getY(), False, True, False)
				WW2AirRoom.note(unit) # build 36
				iToCapital += 1
			else:
				unit.jumpToNearestValidPlot()
			iMoved += 1
	# The airlift: 3 random land combat units from Tokyo (not on a ship), their moves used up as by an airlift
	iAirlifted = 0
	pTokyo = gc.getMap().plot(tWW2Tokyo[0], tWW2Tokyo[1])
	if pTokyo.isCity() and pTokyo.getOwner() == iPlayer:
		lPool = []
		for i in range(pTokyo.getNumUnits()):
			unit = pTokyo.getUnit(i)
			if unit.getOwner() == iPlayer and unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canFight() and not unit.isCargo():
				lPool.append(unit)
		while lPool and iAirlifted < 3:
			unit = lPool.pop(gc.getGame().getSorenRandNum(len(lPool), "Ichi-Go airlift"))
			unit.setXY(x, y, False, True, False)
			unit.finishMoves()
			iAirlifted += 1
	ww2RivalryNotify(localText.getText("TXT_KEY_WW2_ICHIGO_TAKEN", (szName,)), x, y)
	CvUtil.pyPrint("WW2 turn %d: Last Levy, Army choice: Ichi-Go takes %s (%d,%d) for player %d; %d Nationalist units moved out (%d to their capital); %d units airlifted from Tokyo" % (gc.getGame().getGameTurn(), szName, x, y, iPlayer, iMoved, iToCapital, iAirlifted))

def getHelpLastLevyArmy(argsList):
	if not ww2IchiGoCities(argsList[1].ePlayer):
		return localText.getText("TXT_KEY_WW2_LAST_LEVY_HELP_1_NONE", ())
	return localText.getText("TXT_KEY_WW2_LAST_LEVY_HELP_1", ())

def ww2KamikazeTarget():
	'A random carrier (not a Naval Air Station) of the USA, the Commonwealth or the Netherlands; None if they have none.'
	lCarrierClasses = [gc.getInfoTypeForString(sz) for sz in ('UNITCLASS_CARRIER', 'UNITCLASS_CARRIER_2', 'UNITCLASS_MODERN_CARRIER', 'UNITCLASS_LIGHT_CARRIER')]
	iStation = gc.getInfoTypeForString('UNIT_CARRIER') # the Naval Air Station
	lTargets = []
	for iVictim in WW2_KAMIKAZE_VICTIMS:
		pVictim = gc.getPlayer(iVictim)
		if not pVictim.isAlive():
			continue
		(unit, iter) = pVictim.firstUnit(False)
		while unit:
			if unit.getUnitClassType() in lCarrierClasses and unit.getUnitType() != iStation:
				lTargets.append((iVictim, unit.getID()))
			(unit, iter) = pVictim.nextUnit(iter, False)
	if not lTargets:
		return None
	(iVictim, iID) = lTargets[gc.getGame().getSorenRandNum(len(lTargets), "Kamikaze target")]
	return gc.getPlayer(iVictim).getUnit(iID)

def applyLastLevyNavy(argsList):
	iPlayer = argsList[1].ePlayer
	player = gc.getPlayer(iPlayer)
	ww2Tsurugi(iPlayer)
	pShip = ww2KamikazeTarget()
	if pShip is not None:
		iVictim = pShip.getOwner()
		szShip = pShip.getName()
		x = pShip.getX()
		y = pShip.getY()
		pPlot = pShip.plot()
		lCargo = []
		for i in range(pPlot.getNumUnits()):
			pLoop = pPlot.getUnit(i)
			if pLoop.isCargo() and pLoop.getTransportUnit().getID() == pShip.getID() and pLoop.getOwner() == iVictim:
				lCargo.append(pLoop)
		for pCargo in lCargo:
			pCargo.kill(False, PlayerTypes.NO_PLAYER)
		pShip.kill(False, PlayerTypes.NO_PLAYER)
		ww2RivalryNotify(localText.getText("TXT_KEY_WW2_KAMIKAZE_SUNK", (szShip, gc.getPlayer(iVictim).getCivilizationShortDescription(0), len(lCargo))), x, y)
		CvUtil.pyPrint("WW2 turn %d: Last Levy, Navy choice: kamikazes sink %s of player %d at %d,%d with %d planes aboard" % (gc.getGame().getGameTurn(), szShip, iVictim, x, y, len(lCargo)))
	else:
		CvUtil.pyPrint("WW2 turn %d: Last Levy, Navy choice: no Allied carrier to strike" % gc.getGame().getGameTurn())
	pCapital = player.getCapitalCity()
	if pCapital.isNone():
		return
	iKamikaze = gc.getInfoTypeForString('UNIT_KAMIKAZE')
	for i in range(2):
		player.initUnit(iKamikaze, pCapital.getX(), pCapital.getY(), UnitAITypes.UNITAI_MISSILE_AIR, DirectionTypes.DIRECTION_SOUTH)
	CvUtil.pyPrint("WW2 turn %d: Last Levy, Navy choice: 2 Kamikaze at %s for player %d" % (gc.getGame().getGameTurn(), pCapital.getName(), iPlayer))

def getHelpLastLevyNavy(argsList):
	return localText.getText("TXT_KEY_WW2_LAST_LEVY_HELP_2", ())

## Console tests (Tigran's rule: every new event gets one) ##

class WW2FakeTrigger:
	def __init__(self, iPlayer):
		self.ePlayer = iPlayer

WW2_RIVALRY_APPLY = {
	"JUNYO": (applyJunyo, applyJunyoArmy),
	"MUSASHI": (applyMusashi, applyMusashiArmy),
	"HIYO": (applyHiyo, applyHiyoArmy),
	"CVL": (applyJapanCVLConversion1, applyJapanCVLConversionArmy),
	"HI1": (applyHI1, applyHI1Navy),
	"HI2": (applyHI2, applyHI2Navy),
	"SHINANO": (applyShinano, applyShinanoArmy),
	"RABAUL": (applyRabaul, applyRabaulArmy),
	"TAIHO": (applyGermanSubs, applyTaihoArmy),
	"DEFENSE_ZONE": (applyDefenseZoneNavy, applyDefenseZoneArmy),
	"LAST_LEVY": (applyLastLevyArmy, applyLastLevyNavy),
}

WW2_RIVALRY_TRIGGERS = {
	"JUNYO": "EVENTTRIGGER_JUNYO", "MUSASHI": "EVENTTRIGGER_MUSASHI", "HIYO": "EVENTTRIGGER_HIYO",
	"CVL": "EVENTTRIGGER_JAPAN_CVL_CONVERSION_1", "HI1": "EVENTTRIGGER_JAPAN_HOME_ISLAND_REINFORCEMENTS_1",
	"HI2": "EVENTTRIGGER_JAPAN_HOME_ISLAND_REINFORCEMENTS_2", "SHINANO": "EVENTTRIGGER_SHINANO",
	"RABAUL": "EVENTTRIGGER_RABAUL", "TAIHO": "EVENTTRIGGER_GERMAN_SUBS",
	"DEFENSE_ZONE": "EVENTTRIGGER_WW2_DEFENSE_ZONE", "LAST_LEVY": "EVENTTRIGGER_WW2_LAST_LEVY",
}

def ww2TestRivalry(szName, iChoice):
	"""Console test: import CvRandomEventInterface as P; P.ww2TestRivalry("MUSASHI", 2)
	Runs choice 1 or 2 of an Army-Navy event for Japan now, with no popup and no conditions (the trigger is not used
	up). Names: JUNYO MUSASHI HIYO CVL HI1 HI2 SHINANO RABAUL TAIHO DEFENSE_ZONE LAST_LEVY. Rabaul only works while
	Japan holds Rabaul and its event has not fired. Does nothing unless typed by hand."""
	if szName not in WW2_RIVALRY_APPLY or iChoice not in (1, 2):
		return "Rivalry test: name one of %s and choice 1 or 2" % ", ".join(WW2_RIVALRY_APPLY.keys())
	WW2_RIVALRY_APPLY[szName][iChoice - 1]([-1, WW2FakeTrigger(0)])
	return "Rivalry test: %s choice %d done for Japan (see the event log and PythonDbg.log)" % (szName, iChoice)

def ww2TestRivalryPopup(szName):
	"""Console test: import CvRandomEventInterface as P; P.ww2TestRivalryPopup("LAST_LEVY")
	Fires the real event for Japan now, skipping its turn and map conditions: a human Japan gets the popup, an AI Japan
	picks one choice by itself (50/50). The trigger fires once per game, so it is used up after this. Does nothing
	unless typed by hand."""
	global WW2_RIVALRY_TEST
	if szName not in WW2_RIVALRY_TRIGGERS:
		return "Rivalry popup test: name one of %s" % ", ".join(WW2_RIVALRY_TRIGGERS.keys())
	iTrigger = gc.getInfoTypeForString(WW2_RIVALRY_TRIGGERS[szName])
	if iTrigger < 0:
		return "Rivalry popup test: %s not found" % WW2_RIVALRY_TRIGGERS[szName]
	WW2_RIVALRY_TEST = (szName, gc.getGame().getGameTurn())
	gc.getPlayer(0).trigger(iTrigger)
	return "Rivalry popup test: %s fired for Japan (an AI Japan has already picked; see PythonDbg.log)" % szName

def ww2TestCaveFire(iX=68, iY=67):
	"""Console test: import CvRandomEventInterface as P; P.ww2TestCaveFire()
	Cave fire in one call (Tigran, 27 Dec 2026: he never managed to test it on Marines still aboard a transport).
	In the Japanese city at iX,iY (Iwo Jima, 68,67, unless given): adds a Tunnel Complex if missing and a Fukkaku
	Garrison if there is none, with its moves, then puts an American Liberty ship with two full-health U.S. Marines '45
	aboard on a free sea tile next to the city. The rule needs no earlier attack: a Fukkaku in a Tunnel Complex city
	fires (Bombard button) at up to 3 enemy land units on an adjacent tile, aboard ships included, above half health.
	Select the Fukkaku, press Bombard and click the ship's tile; WW2_Fukkaku.log gets the line. Does nothing unless
	typed by hand."""
	pCity = gc.getMap().plot(iX, iY).getPlotCity()
	if pCity.isNone():
		return "Cave fire test: no city at %d,%d" % (iX, iY)
	iJapan = pCity.getOwner()
	pJapan = gc.getPlayer(iJapan)
	if pJapan.getCivilizationType() != gc.getInfoTypeForString("CIVILIZATION_JAPAN"):
		return "Cave fire test: %s is not Japanese" % pCity.getName()
	pUS = None
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive() and gc.getPlayer(iPlayer).getCivilizationType() == gc.getInfoTypeForString("CIVILIZATION_AMERICA"):
			pUS = gc.getPlayer(iPlayer)
			break
	if pUS is None or not gc.getTeam(pJapan.getTeam()).isAtWar(pUS.getTeam()):
		return "Cave fire test: America is not at war with Japan"
	lDone = []
	iTunnel = gc.getInfoTypeForString("BUILDING_TUNNEL_COMPLEX")
	if pCity.getNumRealBuilding(iTunnel) == 0:
		pCity.setNumRealBuilding(iTunnel, 1)
		lDone.append("Tunnel Complex")
	iFukkaku = gc.getInfoTypeForString("UNIT_MACHINE_GUN_2")
	pPlot = pCity.plot()
	pGarrison = None
	for i in range(pPlot.getNumUnits()):
		pUnit = pPlot.getUnit(i)
		if pUnit.getOwner() == iJapan and pUnit.getUnitType() == iFukkaku:
			pGarrison = pUnit
			break
	if pGarrison is None:
		pGarrison = pJapan.initUnit(iFukkaku, iX, iY, UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
		lDone.append("Fukkaku Garrison")
	pSea = None
	for iDX in (-1, 0, 1):
		for iDY in (-1, 0, 1):
			pLoop = gc.getMap().plot(iX + iDX, iY + iDY)
			if pSea is None and not pLoop.isNone() and pLoop.isWater() and not pLoop.isImpassable():
				bFree = True
				for i in range(pLoop.getNumUnits()):
					if pLoop.getUnit(i).getOwner() != pUS.getID():
						bFree = False
				if bFree:
					pSea = pLoop
	if pSea is None:
		return "Cave fire test: no free sea tile next to %s. Added: %s" % (pCity.getName(), ", ".join(lDone) or "nothing")
	pShip = pUS.initUnit(gc.getInfoTypeForString("UNIT_LIBERTY_SHIP"), pSea.getX(), pSea.getY(), UnitAITypes.UNITAI_ASSAULT_SEA, DirectionTypes.DIRECTION_SOUTH)
	iMarine = gc.getInfoTypeForString("UNIT_AMERICAN_NAVY_SEAL_3")
	for i in range(2):
		pMarine = pUS.initUnit(iMarine, pSea.getX(), pSea.getY(), UnitAITypes.UNITAI_ATTACK_CITY, DirectionTypes.DIRECTION_SOUTH)
		pMarine.setTransportUnit(pShip)
	szMoves = (pGarrison.canMove() and not pGarrison.isMadeAttack()) and "can fire now" or "has used its turn: fire next turn"
	return "Cave fire test: %s at %d,%d with 2 U.S. Marines '45 aboard, next to %s. Added: %s. The Fukkaku %s (Bombard button, click the ship)." % (pShip.getName(), pSea.getX(), pSea.getY(), pCity.getName(), ", ".join(lDone) or "nothing", szMoves)

######## WWII in the Pacific+ (Tigranes, build 37 patches): the Philippine decision ########
# Tigran (2 Jan 2027): "I want a tough choice for human player. Choice one offers free full entrenchment bonus (25%, worth 5 turns
# of fortifying in normal case) with land units relocation by script to fort, but we place jungle there. Or choice two, but Manila
# residents panic for 3 turns and no airlifts coming." For a human America only, whoever plays Japan; a computer America keeps the
# open city script of CvWWIIEventManager (ww2ManilaOpenCity). Once, on the first of turns 23-24 when Japan holds Aparri and America
# holds MANILA, the moment the script would act.
# 1. War Plan Orange 3: the 1st Philippine Infantry Division and the 7 reserve divisions move from MANILA to the Bataan fort (48,56,
#    jungle since build 37 patches), else (48,57), else (48,58), the first without Japanese units, with the full fortify bonus at
#    once (MAX_FORTIFY_TURNS, 5 x 5% = 25%), which they keep while they stay. Artillery, flak and everything else stay in MANILA. No
#    Immobile Garrison and no scripted surrender: the player decides what Bataan does.
# 2. Fight for MANILA: nothing moves, MANILA is in disorder for WW2_PH_PANIC_TURNS turns (3), and America's team flies nothing
#    into MANILA, Aparri, Leyte or Davao for WW2_PH_FIGHT_NO_AIRLIFT_TURNS turns (10, his "10 turns"; the DLL reads the tag, CvUnit::canAirliftAt).
# Cost: one look at MANILA's units once.

tWW2PhManila = (49, 55)
tWW2PhAparri = (49, 60)
tWW2PhPocket = ((48, 56), (48, 57), (48, 58))
lWW2PhDivisions = ("1st Philippine Infantry Division", "21st Philippine Infantry Div. (Res.)", "31st Philippine Infantry Div. (Res.)", "11th Philippine Infantry Div. (Res.)", "41st Philippine Infantry Div. (Res.)", "51st Philippine Infantry Div. (Res.)", "71st Philippine Infantry Div. (Res.)", "Philippine Army Reserves")

def ww2PhDefine(szName, iDefault):
	iValue = gc.getDefineINT(szName)
	if iValue <= 0:
		return iDefault
	return iValue

def canTriggerPhDecision(argsList):
	kTriggeredData = argsList[0]
	if kTriggeredData.ePlayer != 1 or ww2EventDone("WW2_PH_DECISION") or not gc.getPlayer(1).isHuman():
		return False
	iTurn = gc.getGame().getGameTurn()
	if iTurn < 23 or iTurn > 24:
		return False
	return ww2OwnsCity(0, tWW2PhAparri) and ww2OwnsCity(1, tWW2PhManila)

def ww2PhDone(szWhat):
	ww2SetEventDone("WW2_PH_DECISION")
	if gc.getGame().getScriptData().find("<WW2_MANILA_OPEN_CITY ") == -1:
		gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_MANILA_OPEN_CITY none>") # the computer's script stays off for good
	CvUtil.pyPrint("WW2 turn %d: Philippine decision: %s" % (gc.getGame().getGameTurn(), szWhat))

def ww2PhMessage(szKey, x, y):
	szText = localText.getText(szKey, ())
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		if gc.getPlayer(iPlayer).isAlive():
			CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), x, y, True, True)

def applyPhOpenCity(argsList):
	if ww2EventDone("WW2_PH_DECISION"):
		return
	tPocket = None
	for (x, y) in tWW2PhPocket:
		pPlot = gc.getMap().plot(x, y)
		if pPlot.isWater():
			continue
		bJapanese = False
		for j in range(pPlot.getNumUnits()):
			if pPlot.getUnit(j).getOwner() == 0:
				bJapanese = True
		if not bJapanese:
			tPocket = (x, y)
			break
	if tPocket == None:
		ww2PhDone("open city, but Japanese units hold all three Bataan tiles: the divisions stay in MANILA")
		ww2PhMessage("TXT_KEY_WW2_PH_OPEN_CITY_BLOCKED", tWW2PhManila[0], tWW2PhManila[1])
		return
	iMax = gc.getDefineINT("MAX_FORTIFY_TURNS")
	pPlot = gc.getMap().plot(tWW2PhManila[0], tWW2PhManila[1])
	iMoved = 0
	for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
		if unit.isNone():
			continue
		if unit.getOwner() == 1 and unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.getNameKey() in lWW2PhDivisions:
			unit.setXY(tPocket[0], tPocket[1], False, True, True)
			unit.setFortifyTurns(iMax)
			iMoved += 1
	ww2PhDone("open city: %d Philippine divisions withdraw to Bataan (%d,%d), fortified %d turns" % (iMoved, tPocket[0], tPocket[1], iMax))
	ww2PhMessage("TXT_KEY_WW2_MANILA_OPEN_CITY", tPocket[0], tPocket[1])

def getHelpPhOpenCity(argsList):
	return localText.getText("TXT_KEY_WW2_PH_OPEN_CITY_HELP", ())

def applyPhFight(argsList):
	if ww2EventDone("WW2_PH_DECISION"):
		return
	iPanic = ww2PhDefine("WW2_PH_PANIC_TURNS", 3)
	iNoAirlift = ww2PhDefine("WW2_PH_FIGHT_NO_AIRLIFT_TURNS", 10)
	iTurn = gc.getGame().getGameTurn()
	pPlot = gc.getMap().plot(tWW2PhManila[0], tWW2PhManila[1])
	if pPlot.isCity():
		pPlot.getPlotCity().changeOccupationTimer(iPanic)
	gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_PH_NO_AIRLIFT_UNTIL %d>" % (iTurn + iNoAirlift))
	ww2PhDone("fight for MANILA: %d turns of disorder, no airlifts into the Philippines until turn %d" % (iPanic, iTurn + iNoAirlift))
	ww2PhMessage("TXT_KEY_WW2_PH_FIGHT_DONE", tWW2PhManila[0], tWW2PhManila[1])

def getHelpPhFight(argsList):
	return localText.getText("TXT_KEY_WW2_PH_FIGHT_HELP", (ww2PhDefine("WW2_PH_PANIC_TURNS", 3), ww2PhDefine("WW2_PH_FIGHT_NO_AIRLIFT_TURNS", 10)))

# build 36: the planes an event gave find a city with room as soon as the event is over. Keep this at the end of the file.
WW2AirRoom.wrapEvents(globals())
