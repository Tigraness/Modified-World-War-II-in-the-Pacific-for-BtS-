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

gc = CyGlobalContext()
localText = CyTranslator()

AXIS = 0
ALLIES = 1

# iData1 of the two names on the bar, for the hover text (WW2TechIcons.py uses 7300 and up)
WIDGET_BASE = 7400
TEXT_NAMES = ("WW2AxisText", "WW2AlliesText")
LABEL_KEYS = ("TXT_KEY_WW2_BAR_AXIS", "TXT_KEY_WW2_BAR_ALLIES")
HELP_KEYS = ("TXT_KEY_WW2_BAR_AXIS_HELP", "TXT_KEY_WW2_BAR_ALLIES_HELP")
BAR_COLORS = ("COLOR_PLAYER_RED", "COLOR_PLAYER_BLUE")

BAR_HEIGHT = 27 # iStackBarHeight in CvMainInterface.py, the research bar's
BAR_MAX_WIDTH = 320
BAR_MIN_WIDTH = 230 # with less room than this beside the research bar, the bar goes under it

g_lLast = [None, None] # the city each side's name showed last, as (x, y)
g_lPower = []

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
	screen.addStackedBarGFC("WW2SidesBar", iX, iY, iWidth, BAR_HEIGHT, InfoBarTypes.NUM_INFOBAR_TYPES, WidgetTypes.WIDGET_GENERAL, -1, -1)
	screen.setStackedBarColors("WW2SidesBar", InfoBarTypes.INFOBAR_STORED, gc.getInfoTypeForString(BAR_COLORS[AXIS]))
	screen.setStackedBarColors("WW2SidesBar", InfoBarTypes.INFOBAR_RATE, gc.getInfoTypeForString(BAR_COLORS[ALLIES]))
	screen.setStackedBarColors("WW2SidesBar", InfoBarTypes.INFOBAR_RATE_EXTRA, gc.getInfoTypeForString("COLOR_EMPTY"))
	screen.setStackedBarColors("WW2SidesBar", InfoBarTypes.INFOBAR_EMPTY, gc.getInfoTypeForString("COLOR_EMPTY"))
	hide(screen)

def hide(screen):
	screen.hide("WW2SidesBar")
	for szName in TEXT_NAMES:
		screen.hide(szName)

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
	'Draws the bar again, or hides it'
	screen = CyGInterfaceScreen("MainInterface", CvScreenEnums.MAIN_INTERFACE)
	hide(screen)
	if not isShown(screen.getXResolution()):
		return
	lSides = citiesBySide()
	iAxis = len(lSides[AXIS])
	iAllies = len(lSides[ALLIES])
	if iAxis + iAllies == 0:
		return
	(iX, iY, iWidth) = barArea(screen.getXResolution())
	iAll = len(WW2Surrender.VICTORY_CITIES)
	screen.setBarPercentage("WW2SidesBar", InfoBarTypes.INFOBAR_STORED, float(iAxis) / iAll)
	# the second part of a bar is a share of what the first one leaves, as for the research bar
	if iAxis < iAll:
		screen.setBarPercentage("WW2SidesBar", InfoBarTypes.INFOBAR_RATE, float(iAllies) / (iAll - iAxis))
	else:
		screen.setBarPercentage("WW2SidesBar", InfoBarTypes.INFOBAR_RATE, 0.0)
	screen.show("WW2SidesBar")
	# each name is in the middle of its color, but always inside its own half of the bar, so the two never touch
	iHalf = iWidth / 2
	lMiddle = (iWidth * iAxis / (2 * iAll), iWidth * (2 * iAxis + iAllies) / (2 * iAll))
	for iSide in (AXIS, ALLIES):
		szText = localText.getText(LABEL_KEYS[iSide], (len(lSides[iSide]), ))
		iEdge = CyInterface().determineWidth(szText) / 2 + 6
		iMiddle = min(max(lMiddle[iSide], iSide * iHalf + iEdge), (iSide + 1) * iHalf - iEdge)
		screen.setText(TEXT_NAMES[iSide], "Background", szText, CvUtil.FONT_CENTER_JUSTIFY, iX + iMiddle, iY + 1, -0.4, FontTypes.GAME_FONT, WidgetTypes.WIDGET_PYTHON, WIDGET_BASE + iSide, -1)
		screen.show(TEXT_NAMES[iSide])

def getHelp(iData1):
	"Hover text of one of the two names: that side's victory cities. u'' if iData1 is not one of them"
	iSide = iData1 - WIDGET_BASE
	if iSide not in (AXIS, ALLIES):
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
	'1 when the click was on one of the two names: the map is centered on the next victory city of that side'
	if inputClass.getNotifyCode() != NotifyCode.NOTIFY_CLICKED or inputClass.getFunctionName() not in TEXT_NAMES:
		return 0
	tCity = nextCity(list(TEXT_NAMES).index(inputClass.getFunctionName()))
	if tCity is not None:
		CyCamera().JustLookAtPlot(gc.getMap().plot(tCity[0], tCity[1]))
	return 1
