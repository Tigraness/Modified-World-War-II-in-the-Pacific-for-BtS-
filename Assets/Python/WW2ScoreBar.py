## WWII in the Pacific+ (Tigranes, build 36): the Axis / Allies bar at the top of the screen, and the ranking of the scoreboard.
##
## Tigran (1 Jan 2027): "I want every civ in our game be ranked by power, just like in stock game, and appear as such in score
## board. From now, victory cities status will displayed with the bar ... we will fill it with red and blue, according to how many
## cities Axis (red) have vs Allies (blue) ... Clicking on "Axis" or "Allies" will center map on the first corresponding victory
## city, clicking again on second and so forth, looping through the cities". The model is the Great People bar of Leoreth's mod.
##
## Display only: no rule, no score and no save file is changed. CvMainInterface.py draws and clicks through this file,
## CvGameUtils.getWidgetHelp asks it for the hover text.
## Cost: about 20 plot reads when the bar is redrawn; one number per nation 4 times a second (powerChanged).

from CvPythonExtensions import *
import CvUtil
import CvScreenEnums
import WW2Vichy
import WW2Surrender
import WW2Map1946 # build 37 patches: the Chinese civil war bar shows once the map of 1946 is drawn

gc = CyGlobalContext()
localText = CyTranslator()

AXIS = 0
ALLIES = 1

# iData1 of the two names on the bar and, one more, of the bar itself (WW2TechIcons.py uses 7300 and up), for the hover text and,
# if the widget's name does not come back as given, for clicks. The game cuts a name with digits into a name and a number, so "WW2AxisText"
# may not come back whole. Keep digits out of these names.
WIDGET_BASE = 7400
WIDGET_BAR = WIDGET_BASE + 2
BAR_NAME = "AxisAlliesBar"
TEXT_NAMES = ("AxisAlliesBarAxis", "AxisAlliesBarAllies")
LABEL_KEYS = ("TXT_KEY_WW2_BAR_AXIS", "TXT_KEY_WW2_BAR_ALLIES")
HELP_KEYS = ("TXT_KEY_WW2_BAR_AXIS_HELP", "TXT_KEY_WW2_BAR_ALLIES_HELP")
BAR_COLORS = ("COLOR_PLAYER_RED", "COLOR_PLAYER_BLUE")
# See-through (Tigran, 2 Jan 2027: "make that red and blue on the score bar see through, like yellow is for Leoreth's Great
# Person progress"): 0.6 is the alpha of that bar's yellow, COLOR_GREAT_PEOPLE_RATE. 1.0 is solid, lower shows more of the map
BAR_ALPHA = 0.6

BAR_HEIGHT = 27 # iStackBarHeight in CvMainInterface.py, the research bar's
BAR_MAX_WIDTH = 320
BAR_MIN_WIDTH = 230 # with less room than this beside the research bar, the bar goes under it

g_lLast = [None, None] # the city each side's name showed last, as (x, y)
g_lPower = []
g_tShown = None # what the bar shows now: (number of Axis cities, of Allied cities, screen width), None when hidden
g_tCivilShown = None # what the civil war bar shows now: (Communist cities, Nationalist cities, screen width), None when hidden

# The Chinese civil war bar (build 37 patches; Tigran, 2 Jan 2027: "start building new victory status bar, akin to Axis and Allies. it
# will show Mao and Chiang colors and CPP(number of cities held) KMT (number of cities). clicking does nothing. it only starts if
# game continues after VJ"). It takes the Axis / Allies bar's place once the map of 1946 is drawn (WW2Map1946.TAG_MAP1946), in the
# same spot, see-through like it, in each nation's own color, filled by the share of the cities the two Chinas hold together.
# No hover text and no click. Cost: two city counts when the bar is redrawn.
CIVIL_BAR_NAME = "ChineseCivilWarBar"
CIVIL_TEXT_NAMES = ("ChineseCivilWarBarCpp", "ChineseCivilWarBarKmt") # no digits, as above
CIVIL_LABEL_KEYS = ("TXT_KEY_WW2_BAR_CCP", "TXT_KEY_WW2_BAR_KMT")
CIVIL_PLAYERS = (7, 3) # Communist China (Mao) on the left, Nationalist China (Chiang) on the right

# The Western Allies: one line with their power added up, and the three of them indented under it (Tigran, 1 Jan 2027: "I want
# Western allies to be shown their power summed up together with indented break down of 3 participants"). They are one team
WESTERN_ALLIES = (1, 2, 4) # America, the Commonwealth, the Netherlands
WESTERN_NAME = "WesternAlliesScore"
WESTERN_INDENT = 24

#################### the scoreboard ####################

def rankedPlayers():
	'Every living nation, the strongest first; equal ones in the order of the nations. Power is the number of the Power graph.'
	lRanked = []
	for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
		pPlayer = gc.getPlayer(iPlayer)
		if pPlayer.isAlive() and not pPlayer.isMinorCiv():
			lRanked.append((-pPlayer.getPower(), iPlayer))
	lRanked.sort()
	return [iPlayer for (iPower, iPlayer) in lRanked]

def scoreLines():
	'''The scoreboard from the top down, [(player, power, indented)]. Player -1 is the line of the Western Allies: it is ranked by
	their sum, and its members follow it, the strongest first. On another map, or with fewer than two of them in America's team,
	there is no such line.'''
	lRanked = rankedPlayers()
	lWest = []
	if gc.getMap().getGridWidth() > 158:
		iTeam = gc.getPlayer(WESTERN_ALLIES[0]).getTeam()
		lWest = [iPlayer for iPlayer in lRanked if iPlayer in WESTERN_ALLIES and gc.getPlayer(iPlayer).getTeam() == iTeam]
		if len(lWest) < 2:
			lWest = []
	iSum = 0
	for iPlayer in lWest:
		iSum += gc.getPlayer(iPlayer).getPower()
	lLines = []
	bWest = len(lWest) > 0 # still to be placed
	for iPlayer in lRanked:
		iPower = gc.getPlayer(iPlayer).getPower()
		if bWest and iSum >= iPower:
			lLines.append((-1, iSum, False))
			lLines.extend([(iMember, gc.getPlayer(iMember).getPower(), True) for iMember in lWest])
			bWest = False
		if iPlayer not in lWest:
			lLines.append((iPlayer, iPower, False))
	return lLines

def powerChanged():
	'True when a nation gained or lost power since the last call. The game itself redraws the scoreboard only when a score changes.'
	global g_lPower
	lPower = [gc.getPlayer(iPlayer).getPower() for iPlayer in range(gc.getMAX_CIV_PLAYERS())]
	if lPower == g_lPower:
		return False
	g_lPower = lPower
	return True

#################### the victory cities ####################

def sideOf(iPlayer):
	'''AXIS, ALLIES or -1 (neutral India). A vassal is on its master's side, as in the surrender rule (WW2Surrender.japanVictoryCities),
	so Japan's own cities count for the Allies once she is America's vassal. Otherwise the lists of the 20-city victory are used:
	Free France is an Ally after the break.'''
	pTeam = gc.getTeam(gc.getPlayer(iPlayer).getTeam())
	if pTeam.isAVassal():
		for iMaster in range(gc.getMAX_CIV_TEAMS()):
			if pTeam.isVassal(iMaster):
				iPlayer = gc.getTeam(iMaster).getLeaderID()
				break
	if iPlayer in WW2Vichy.japaneseSide():
		return AXIS
	if iPlayer in WW2Vichy.alliedSide():
		return ALLIES
	return -1

def citiesBySide():
	'([(x, y, name)] of the Axis, the same of the Allies), west to east, by who holds the victory cities now'
	lSides = ([], [])
	pMap = gc.getMap()
	if pMap.getGridWidth() <= 158: # another map, such as the Chinese Civil War: San Francisco is not on it
		return lSides
	dSide = {}
	for (iX, iY, szCity) in WW2Surrender.VICTORY_CITIES:
		pPlot = pMap.plot(iX, iY)
		if pPlot.isCity():
			pCity = pPlot.getPlotCity()
			iOwner = pCity.getOwner()
			if not dSide.has_key(iOwner):
				dSide[iOwner] = sideOf(iOwner)
			if dSide[iOwner] >= 0:
				lSides[dSide[iOwner]].append((iX, iY, pCity.getName()))
	return lSides

#################### the bar ####################

def barArea(xResolution):
	'''(x, y, width). On screens from about 1680 wide the bar is in the top row, between the research bar (or the technologies to
	choose from, 15 in a row) and the advisor buttons; on narrower ones it is right under the research bar.'''
	iLeft = 287 + (xResolution - 1024) / 2 + 15 * 34 + 8
	iRight = xResolution - 286 - 8
	if iRight - iLeft >= BAR_MIN_WIDTH:
		iWidth = min(iRight - iLeft, BAR_MAX_WIDTH)
		return (iLeft + (iRight - iLeft - iWidth) / 2, 2, iWidth)
	return (287 + (xResolution - 1024) / 2, 2 + BAR_HEIGHT, 450)

def create(screen):
	'Makes the bar, hidden. Called once by CvMainInterface.interfaceScreen'
	(iX, iY, iWidth) = barArea(screen.getXResolution())
	screen.addStackedBarGFC(BAR_NAME, iX, iY, iWidth, BAR_HEIGHT, InfoBarTypes.NUM_INFOBAR_TYPES, WidgetTypes.WIDGET_PYTHON, WIDGET_BAR, -1)
	screen.setStackedBarColorsAlpha(BAR_NAME, InfoBarTypes.INFOBAR_STORED, gc.getInfoTypeForString(BAR_COLORS[AXIS]), BAR_ALPHA)
	screen.setStackedBarColorsAlpha(BAR_NAME, InfoBarTypes.INFOBAR_RATE, gc.getInfoTypeForString(BAR_COLORS[ALLIES]), BAR_ALPHA)
	screen.setStackedBarColors(BAR_NAME, InfoBarTypes.INFOBAR_RATE_EXTRA, gc.getInfoTypeForString("COLOR_EMPTY"))
	screen.setStackedBarColors(BAR_NAME, InfoBarTypes.INFOBAR_EMPTY, gc.getInfoTypeForString("COLOR_EMPTY"))
	# build 37 patches: the Chinese civil war bar, in the same place, in Mao's and Chiang's colors
	screen.addStackedBarGFC(CIVIL_BAR_NAME, iX, iY, iWidth, BAR_HEIGHT, InfoBarTypes.NUM_INFOBAR_TYPES, WidgetTypes.WIDGET_GENERAL, -1, -1)
	lColors = [gc.getPlayerColorInfo(gc.getPlayer(iPlayer).getPlayerColor()).getColorTypePrimary() for iPlayer in CIVIL_PLAYERS]
	screen.setStackedBarColorsAlpha(CIVIL_BAR_NAME, InfoBarTypes.INFOBAR_STORED, lColors[0], BAR_ALPHA)
	screen.setStackedBarColorsAlpha(CIVIL_BAR_NAME, InfoBarTypes.INFOBAR_RATE, lColors[1], BAR_ALPHA)
	screen.setStackedBarColors(CIVIL_BAR_NAME, InfoBarTypes.INFOBAR_RATE_EXTRA, gc.getInfoTypeForString("COLOR_EMPTY"))
	screen.setStackedBarColors(CIVIL_BAR_NAME, InfoBarTypes.INFOBAR_EMPTY, gc.getInfoTypeForString("COLOR_EMPTY"))
	hide(screen)
	hideCivil(screen)

def hide(screen):
	global g_tShown
	g_tShown = None
	screen.hide(BAR_NAME)
	for szName in TEXT_NAMES:
		screen.hide(szName)

def hideCivil(screen):
	global g_tCivilShown
	g_tCivilShown = None
	screen.hide(CIVIL_BAR_NAME)
	for szName in CIVIL_TEXT_NAMES:
		screen.hide(szName)

def isCivilWar():
	'True once the game goes on after V-J Day: the map of 1946 is drawn (on this map only)'
	return gc.getMap().getGridWidth() > 158 and WW2Surrender.getTag(WW2Map1946.TAG_MAP1946) >= 0

def updateCivil(screen):
	'Draws the Chinese civil war bar, or leaves it as it is when it already shows the right numbers'
	global g_tCivilShown
	lCities = [gc.getPlayer(iPlayer).getNumCities() for iPlayer in CIVIL_PLAYERS]
	tShow = (lCities[0], lCities[1], screen.getXResolution())
	if tShow == g_tCivilShown:
		return
	hideCivil(screen)
	iAll = lCities[0] + lCities[1]
	if iAll == 0:
		return
	g_tCivilShown = tShow
	(iX, iY, iWidth) = barArea(screen.getXResolution())
	screen.setBarPercentage(CIVIL_BAR_NAME, InfoBarTypes.INFOBAR_STORED, float(lCities[0]) / iAll)
	if lCities[0] < iAll:
		screen.setBarPercentage(CIVIL_BAR_NAME, InfoBarTypes.INFOBAR_RATE, 1.0)
	else:
		screen.setBarPercentage(CIVIL_BAR_NAME, InfoBarTypes.INFOBAR_RATE, 0.0)
	screen.show(CIVIL_BAR_NAME)
	iHalf = iWidth / 2
	lMiddle = (iWidth * lCities[0] / (2 * iAll), iWidth * (2 * lCities[0] + lCities[1]) / (2 * iAll))
	for iSide in (0, 1):
		szText = localText.getText(CIVIL_LABEL_KEYS[iSide], (lCities[iSide], ))
		iEdge = CyInterface().determineWidth(szText) / 2 + 6
		iMiddle = min(max(lMiddle[iSide], iSide * iHalf + iEdge), (iSide + 1) * iHalf - iEdge)
		screen.setText(CIVIL_TEXT_NAMES[iSide], "Background", szText, CvUtil.FONT_CENTER_JUSTIFY, iX + iMiddle, iY + 1, -0.4, FontTypes.GAME_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)
		screen.show(CIVIL_TEXT_NAMES[iSide])

def isShown(xResolution):
	'Like the research bar: not in the city screen, the globe view or with the interface hidden'
	if CyInterface().getShowInterface() in (InterfaceVisibility.INTERFACE_HIDE_ALL, InterfaceVisibility.INTERFACE_MINIMAP_ONLY, InterfaceVisibility.INTERFACE_ADVANCED_START):
		return False
	if CyInterface().isCityScreenUp() or CyEngine().isGlobeviewUp():
		return False
	# under the research bar, a second row of technologies to choose from would lie on top of it
	if barArea(xResolution)[1] > 2 and CyInterface().shouldShowResearchButtons():
		return False
	return True

def update():
	'''Draws the bar again, or hides it. Nothing is touched when it already shows the right thing: a name made again between the
	press and the release of the mouse button would lose the click.'''
	global g_tShown
	screen = CyGInterfaceScreen("MainInterface", CvScreenEnums.MAIN_INTERFACE)
	if not isShown(screen.getXResolution()):
		hide(screen)
		hideCivil(screen)
		return
	if isCivilWar(): # build 37 patches: after V-J Day the Chinese civil war bar takes the place of the Axis / Allies bar
		if g_tShown is not None:
			hide(screen)
		updateCivil(screen)
		return
	if g_tCivilShown is not None:
		hideCivil(screen)
	lSides = citiesBySide()
	iAxis = len(lSides[AXIS])
	iAllies = len(lSides[ALLIES])
	tShow = (iAxis, iAllies, screen.getXResolution())
	if tShow == g_tShown:
		return
	hide(screen)
	if iAxis + iAllies == 0:
		return
	g_tShown = tShow
	(iX, iY, iWidth) = barArea(screen.getXResolution())
	iAll = len(WW2Surrender.VICTORY_CITIES)
	screen.setBarPercentage(BAR_NAME, InfoBarTypes.INFOBAR_STORED, float(iAxis) / iAll)
	# the second part of a bar is a share of what the first one leaves, as for the research bar
	if iAxis < iAll:
		screen.setBarPercentage(BAR_NAME, InfoBarTypes.INFOBAR_RATE, float(iAllies) / (iAll - iAxis))
	else:
		screen.setBarPercentage(BAR_NAME, InfoBarTypes.INFOBAR_RATE, 0.0)
	screen.show(BAR_NAME)
	# each name is in the middle of its color, but always inside its own half of the bar, so the two never touch
	iHalf = iWidth / 2
	lMiddle = (iWidth * iAxis / (2 * iAll), iWidth * (2 * iAxis + iAllies) / (2 * iAll))
	for iSide in (AXIS, ALLIES):
		szText = localText.getText(LABEL_KEYS[iSide], (len(lSides[iSide]), ))
		iEdge = CyInterface().determineWidth(szText) / 2 + 6
		iMiddle = min(max(lMiddle[iSide], iSide * iHalf + iEdge), (iSide + 1) * iHalf - iEdge)
		screen.setText(TEXT_NAMES[iSide], "Background", szText, CvUtil.FONT_CENTER_JUSTIFY, iX + iMiddle, iY + 1, -0.4, FontTypes.GAME_FONT, WidgetTypes.WIDGET_PYTHON, WIDGET_BASE + iSide, -1)
		screen.show(TEXT_NAMES[iSide])

def sideOfWidget(iData1):
	'AXIS or ALLIES for a name or, by the place of the mouse, for the color of the bar; -1 for the dark part and other widgets'
	if iData1 in (WIDGET_BASE + AXIS, WIDGET_BASE + ALLIES):
		return iData1 - WIDGET_BASE
	if iData1 != WIDGET_BAR or g_tShown is None:
		return -1
	(iAxis, iAllies, xResolution) = g_tShown
	(iX, iY, iWidth) = barArea(xResolution)
	iCity = (CyInterface().getMousePos().x - iX) * len(WW2Surrender.VICTORY_CITIES) / iWidth
	if iCity < iAxis:
		return AXIS
	if iCity < iAxis + iAllies:
		return ALLIES
	return -1

def getHelp(iData1):
	"Hover text of the bar: the victory cities of the side under the mouse. u'' if iData1 is not the bar's"
	iSide = sideOfWidget(iData1)
	if iSide == -1:
		return u""
	lCities = citiesBySide()[iSide]
	return localText.getText(HELP_KEYS[iSide], (len(lCities), u", ".join([szName for (iX, iY, szName) in lCities])))

def nextCity(iSide):
	'''The victory city to show on this click, or None. West to east, then the first again. If the last one shown has changed hands
	meanwhile, the next one after it on the list follows, so that none is skipped.'''
	lOwned = [(iX, iY) for (iX, iY, szName) in citiesBySide()[iSide]]
	if len(lOwned) == 0:
		return None
	lAll = [(iX, iY) for (iX, iY, szCity) in WW2Surrender.VICTORY_CITIES]
	iStart = 0
	if g_lLast[iSide] in lAll:
		iStart = lAll.index(g_lLast[iSide]) + 1
	for iLoop in range(len(lAll)):
		tCity = lAll[(iStart + iLoop) % len(lAll)]
		if tCity in lOwned:
			g_lLast[iSide] = tCity
			return tCity
	return None

def handleInput(inputClass):
	'1 when the click was on the bar or one of its names: the map is centered on the next victory city of that side'
	if inputClass.getNotifyCode() != NotifyCode.NOTIFY_CLICKED:
		return 0
	szName = inputClass.getFunctionName()
	if szName in TEXT_NAMES:
		iData1 = WIDGET_BASE + list(TEXT_NAMES).index(szName)
	elif szName == BAR_NAME:
		iData1 = WIDGET_BAR
	elif inputClass.getButtonType() == WidgetTypes.WIDGET_PYTHON and inputClass.getData1() in range(WIDGET_BASE, WIDGET_BAR + 1):
		iData1 = inputClass.getData1()
	else:
		return 0
	CvUtil.pyPrint("WW2 bar click: name %s, id %s, type %s, data %s" % (szName, str(inputClass.getID()), str(inputClass.getButtonType()), str(inputClass.getData1())))
	iSide = sideOfWidget(iData1)
	if iSide == -1:
		return 1
	tCity = nextCity(iSide)
	CvUtil.pyPrint("WW2 bar click: side %d, city %s" % (iSide, str(tCity)))
	if tCity is not None:
		CyCamera().JustLookAtPlot(gc.getMap().plot(tCity[0], tCity[1]))
	return 1
