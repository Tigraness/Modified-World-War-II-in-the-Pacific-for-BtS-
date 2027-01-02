## WWII in the Pacific+ (Tigranes, build 36): "Play Chinese Civil War Instead".
##
## Tigran (30 Dec 2026): "In the lower left corner of this screen create a little box and Play Chinese Civil War Instead next to it.
## When checked with the selected Civ the game will enter into autorun, with camera locked on the capital on that civ, player unable
## to play his or her civ, turn progress showing until VJ comes, and then control goes back to player."
##
## The Select a Civilization screen is drawn by the game's program and cannot be edited. The DLL notices when it asks for a leader's
## traits (CvGameTextMgr::parseLeaderTraits) and calls box() here, which lays a small screen of our own over it. The idea is f1rpo's
## ("Replacing the Custom Game screen", CivFanatics, 2021); the wait with its progress text is after Leoreth's Dawn of Civilization.
##
## The wait itself is the Ctrl+A autoplay without cheat mode (CvGame::setWW2CivilWarWait). It is kept in the game script data, so a
## save made on the way goes on waiting when it is loaded. It ends the turn after the map of 1946 is drawn. If Japan wins, or the war
## lasts until January 1950, the game ends as it always does.

from CvPythonExtensions import *
import CvUtil
import CvScreensInterface
import WW2Surrender
import WW2Map1946
import Popup as PyPopup
import time

gc = CyGlobalContext()
localText = CyTranslator()

TAG_WAIT = "<WW2_CIVIL_WAR_WAIT=" # the turn the wait began; gone once it is over
BOX_SCREEN = 7618
WAIT_SCREEN = 7619
ASK_EVENT = 7620
BOX_ART = ("Art/Interface/Screens/WW2Box_Empty.dds", "Art/Interface/Screens/WW2Box_Checked.dds")
FOOTER = 48 # height of the bar with GO BACK and OK, in pixels (it does not grow with the resolution)
CAMERA_SECONDS = 0.25

# what the DLL asks for (box)
BOX_HIDE = 0 # OK: the choice is kept
BOX_FORGET = 1 # GO BACK: so is nothing
BOX_SHOW = 2
BOX_CLICK = 3 # a click: x, y and the size of the window follow
BOX_TOGGLE = 4 # the C key
BOX_AREA = (8, 440, 40) # left, width, height; it stands on the bar

bChecked = False # the box, from the menu until a game starts
bBoxUp = False
bAsk = False # WW2_CIVIL_WAR_CHOICE 2: the question on the first turn
bStartDue = False # the wait starts when the person's turn is up
bWaiting = False
iOverSince = -1 # the turn the wait first saw the game won
iShownTurn = -1
fCameraNext = 0.0
tCapital = (-1, -1)


#################### the box on the Select a Civilization screen ####################

class BoxScreen:
	def getScreen(self):
		return CyGInterfaceScreen("WW2CivilWarBox", BOX_SCREEN)

	def show(self):
		screen = self.getScreen()
		screen.setDimensions(BOX_AREA[0], screen.getYResolution() - FOOTER - 48, BOX_AREA[1], BOX_AREA[2])
		screen.showWindowBackground(False)
		screen.setCloseOnEscape(False)
		screen.addPanel("WW2CivilWarPanel", "", "", True, False, 0, 0, 440, 40, PanelStyles.PANEL_STYLE_MAIN)
		self.draw()
		screen.showScreen(PopupStates.POPUPSTATE_IMMEDIATE, True)

	def draw(self):
		screen = self.getScreen()
		szArt = BOX_ART[0]
		if bChecked:
			szArt = BOX_ART[1]
		screen.setImageButton("WW2CivilWarCheck", szArt, 10, 8, 24, 24, WidgetTypes.WIDGET_GENERAL, -1, -1)
		szText = u"<font=3>" + localText.getText("TXT_KEY_WW2_CIVIL_WAR_BOX_KEY", ()) + u"</font>"
		screen.setText("WW2CivilWarLabel", "Background", szText, CvUtil.FONT_LEFT_JUSTIFY, 42, 10, -2.0, FontTypes.GAME_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)

	def hide(self):
		self.getScreen().hideScreen()

	def handleInput(self, inputClass):
		# in the menu the clicks on our screen did not get here (Tigran's first try, 30 Dec 2026), so the DLL reads the mouse
		# itself and click() below does the work. Nothing is toggled here, or a click that does arrive would count twice
		return 0

	def click(self, iX, iY, iWidth, iHeight):
		'A click anywhere in the window. True when it closes the box: GO BACK or OK'
		screen = self.getScreen()
		iScreenW = screen.getXResolution()
		iScreenH = screen.getYResolution()
		if iWidth <= 0 or iHeight <= 0:
			return False
		iPX = iX * iScreenW / iWidth
		iPY = iY * iScreenH / iHeight
		CvUtil.pyPrint("WW2 civil war box: click at %d,%d of %dx%d, screen %dx%d" % (iX, iY, iWidth, iHeight, iScreenW, iScreenH))
		iTop = iScreenH - FOOTER - 48
		if iPX >= BOX_AREA[0] and iPX < BOX_AREA[0] + BOX_AREA[1] and iPY >= iTop and iPY < iTop + BOX_AREA[2]:
			toggle("mouse")
		elif iPY >= iScreenH - FOOTER:
			if iPX < 180:
				box(BOX_FORGET)
				return True
			if iPX >= iScreenW - 120:
				box(BOX_HIDE)
				return True
		return False

	def update(self, fDelta):
		return

class WaitScreen:
	'The turn progress while the computer plays. Its own screen, because the main interface is hidden meanwhile.'
	def getScreen(self):
		return CyGInterfaceScreen("WW2CivilWarWait", WAIT_SCREEN)

	def show(self):
		screen = self.getScreen()
		screen.setAlwaysShown(True)
		screen.setForcedRedraw(True)
		# bottom center (Tigran, 30 Dec 2026): the news of the war is at the top, and the hidden interface leaves the bottom free
		screen.setDimensions(screen.getXResolution() / 2 - 280, screen.getYResolution() - 104 - 16, 560, 104)
		screen.showWindowBackground(False)
		screen.setCloseOnEscape(False)
		screen.addPanel("WW2WaitPanel", "", "", True, False, 0, 0, 560, 104, PanelStyles.PANEL_STYLE_MAIN)
		self.draw()
		screen.showScreen(PopupStates.POPUPSTATE_IMMEDIATE, True)

	def draw(self):
		screen = self.getScreen()
		iTurn = gc.getGame().getGameTurn()
		szDate = CyGameTextMgr().getTimeStr(iTurn, False)
		lLines = (
			("WW2WaitTitle", u"<font=3>" + localText.getText("TXT_KEY_WW2_CIVIL_WAR_WAIT_TITLE", ()) + u"</font>", 12),
			("WW2WaitTurn", u"<font=4>" + localText.getText("TXT_KEY_WW2_CIVIL_WAR_WAIT_TURN", (szDate, iTurn)) + u"</font>", 38),
			("WW2WaitHint", u"<font=2>" + localText.getText("TXT_KEY_WW2_CIVIL_WAR_WAIT_HINT", ()) + u"</font>", 72))
		for (szName, szText, iY) in lLines:
			screen.setLabel(szName, "Background", szText, CvUtil.FONT_CENTER_JUSTIFY, 280, iY, -2.0, FontTypes.GAME_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)

	def hide(self):
		self.getScreen().hideScreen()

	def handleInput(self, inputClass):
		return 0

	def update(self, fDelta):
		return

boxScreen = BoxScreen()
waitScreen = WaitScreen()
CvScreensInterface.HandleInputMap[BOX_SCREEN] = boxScreen
CvScreensInterface.HandleInputMap[WAIT_SCREEN] = waitScreen

def logError():
	import traceback
	traceback.print_exc()

def toggle(szHow):
	global bChecked
	bChecked = not bChecked
	CvUtil.pyPrint("WW2 civil war box: checked %d (%s)" % (bChecked, szHow))
	boxScreen.draw()

def box(iWhat):
	'Called by the DLL (through CvEventInterface.civilWarBox) while the menu is up'
	global bChecked, bBoxUp
	if iWhat == BOX_SHOW:
		if gc.getDefineINT("WW2_CIVIL_WAR_CHOICE") != 1 or bBoxUp:
			return
		bBoxUp = True
		boxScreen.show()
		CvUtil.pyPrint("WW2 civil war box: shown, checked %d" % bChecked)
		return
	if iWhat == BOX_FORGET:
		bChecked = False
	if bBoxUp:
		bBoxUp = False
		boxScreen.hide()
		CvUtil.pyPrint("WW2 civil war box: hidden, checked %d" % bChecked)


#################### the wait ####################

def isOurMap():
	'The Pacific map at its start, with TOKYO on it: not the separate Chinese Civil War map, nor any other'
	pMap = gc.getMap()
	(iX, iY) = WW2Map1946.TOKYO
	return pMap.getGridWidth() > 158 and pMap.plot(iX, iY).isCity() and gc.getGame().getGameTurn() < 23

def reset():
	'Another game: nothing of the last one is left'
	global bAsk, bStartDue, bWaiting, iOverSince, iShownTurn, fCameraNext, tCapital
	if bWaiting:
		showWait(False)
	bAsk = False
	bStartDue = False
	bWaiting = False
	iOverSince = -1
	iShownTurn = -1
	fCameraNext = 0.0
	tCapital = (-1, -1)

def gameStart():
	'''Top of onGameStart. With the box checked every nation is the computer's while the scenario starts up, so that the
	opening moves and events run as in a game nobody plays; gameStarted gives the person's seat back, because the game
	needs a person's turn to close its loading box.'''
	global bChecked, bStartDue, bAsk
	reset()
	freeCivicsLoad() # build 37
	bWanted = bChecked
	box(BOX_FORGET) # the choice is good for one game
	pGame = gc.getGame()
	if pGame.isGameMultiPlayer() or not isOurMap():
		return
	if gc.getDefineINT("WW2_CIVIL_WAR_CHOICE") == 2:
		bAsk = True
	if not bWanted:
		return
	bStartDue = True
	WW2Surrender.setTag(TAG_WAIT, pGame.getGameTurn())
	pGame.setWW2CivilWarWait(True)
	CvUtil.pyPrint("WW2 civil war wait: chosen in the menu, as %s" % gc.getPlayer(pGame.getActivePlayer()).getCivilizationDescription(0).encode("ascii", "replace"))

def gameStarted():
	'End of onGameStart'
	if bStartDue:
		gc.getGame().setWW2CivilWarWait(False)

def loadGame():
	'A save made during the wait goes on waiting'
	global bChecked, bStartDue
	reset()
	freeCivicsLoad() # build 37
	box(BOX_FORGET)
	if WW2Surrender.getTag(TAG_WAIT) >= 0 and not gc.getGame().isGameMultiPlayer():
		bStartDue = True

def start(manager):
	global bWaiting, iShownTurn
	pGame = gc.getGame()
	bJapanWasHuman = gc.getPlayer(WW2Map1946.JAPAN).isHuman()
	pGame.setWW2CivilWarWait(True)
	if pGame.getWW2AutoPlayTurn() <= 0:
		pGame.setWW2CivilWarWait(False)
		WW2Surrender.setTag(TAG_WAIT, -1)
		CvUtil.pyPrint("WW2 civil war wait: could not start on turn %d" % pGame.getGameTurn())
		return
	if WW2Surrender.getTag(TAG_WAIT) < 0:
		WW2Surrender.setTag(TAG_WAIT, pGame.getGameTurn())
	bWaiting = True
	iShownTurn = -1
	# an Allied victory does not end the game (CvGame::setWinner), as in the civil war autorun
	gc.setDefineINT("WW2_AUTORUN_PAST_VICTORY", 1)
	# the question on the first turn comes after the start-up, so Japan's opening may still be to do (as in ww2StartAutoPlay)
	if bJapanWasHuman and pGame.getGameTurn() < 23 and not manager.ww2JapanOpeningDone():
		manager.ww2JapanOpening()
		manager.doAIWarPlans(WW2Map1946.JAPAN)
	showWait(True)
	CvUtil.pyPrint("WW2 civil war wait: starts on turn %d, at the latest until turn %d" % (pGame.getGameTurn(), pGame.getWW2AutoPlayTurn()))

def showWait(bOn):
	if bOn:
		CyInterface().setShowInterface(InterfaceVisibility.INTERFACE_MINIMAP_ONLY)
		waitScreen.show()
	else:
		waitScreen.hide()
		CyInterface().setShowInterface(InterfaceVisibility.INTERFACE_SHOW)
	CyInterface().setDirty(InterfaceDirtyBits.MiscButtons_DIRTY_BIT, True) # the minimap and its frame
	gc.getMap().updateMinimapColor() # during the wait it shows today's owners everywhere (CvPlot::plotMinimapColor)

def lookAtCapital():
	'The capital, wherever it is now; without a city, the place of the last one'
	global tCapital
	pPlayer = gc.getPlayer(gc.getGame().getActivePlayer())
	pCity = pPlayer.getCapitalCity()
	if pCity is None or pCity.isNone():
		(pCity, iIter) = pPlayer.firstCity(False)
	if pCity is not None and not pCity.isNone():
		tCapital = (pCity.getX(), pCity.getY())
	if tCapital[0] >= 0:
		CyCamera().JustLookAtPlot(gc.getMap().plot(tCapital[0], tCapital[1]))

def update(manager):
	'From onGameUpdate, many times a second: starts the wait, keeps the camera on the capital (a click on the minimap moves it for a moment only), and ends the wait'
	global bAsk, bStartDue, iShownTurn, fCameraNext
	freeCivicsUpdate() # build 37
	if not (bWaiting or bStartDue or bAsk):
		return
	pGame = gc.getGame()
	if bWaiting:
		if pGame.getWW2AutoPlayTurn() <= 0: # the DLL gave the nation back
			finish(manager, False)
			return
		fNow = time.time()
		if fNow >= fCameraNext:
			fCameraNext = fNow + CAMERA_SECONDS
			lookAtCapital()
			if CyInterface().getShowInterface() != InterfaceVisibility.INTERFACE_MINIMAP_ONLY:
				CyInterface().setShowInterface(InterfaceVisibility.INTERFACE_MINIMAP_ONLY)
		if iShownTurn != pGame.getGameTurn():
			iShownTurn = pGame.getGameTurn()
			waitScreen.draw()
		return
	iActive = pGame.getActivePlayer()
	if iActive < 0 or not gc.getPlayer(iActive).isTurnActive():
		return
	if bStartDue:
		bStartDue = False
		start(manager)
	elif bAsk:
		bAsk = False
		manager.beginEvent(ASK_EVENT)

def beginGameTurn():
	'From onBeginGameTurn, once a turn, after the map of 1946: Japan is defeated, so the next turn is the person\'s'
	global iOverSince
	if not bWaiting:
		return
	pGame = gc.getGame()
	iTurn = pGame.getGameTurn()
	if pGame.getGameState() != int(GameStateTypes.GAMESTATE_ON):
		if iOverSince < 0:
			iOverSince = iTurn
		# the map is drawn on the first of these turns; if it ever is not, two turns are enough
		if WW2Surrender.getTag(WW2Map1946.TAG_MAP1946) >= 0 or iTurn > iOverSince + 1:
			pGame.setWW2AutoPlayTurn(iTurn + 1)
	# the autosave of the next turn comes before update sees that the wait is over, so the mark goes now
	if pGame.getWW2AutoPlayTurn() <= iTurn + 1:
		WW2Surrender.setTag(TAG_WAIT, -1)

def stopped(szKey):
	'Ctrl+A or Pause (ww2StopAutoPlay): the nation comes back next turn, in the middle of the war'
	if bWaiting:
		WW2Surrender.setTag(TAG_WAIT, -1)
		CvUtil.pyPrint("WW2 civil war wait: stopped by hand on turn %d, key %s" % (gc.getGame().getGameTurn(), szKey))

def finish(manager, bGameEnds):
	'The nation is the person\'s again. bGameEnds: Japan won, or the time is up, and the victory window says the rest'
	global bWaiting
	if not bWaiting:
		return
	bWaiting = False
	pGame = gc.getGame()
	iPlayer = pGame.getActivePlayer()
	pPlayer = gc.getPlayer(iPlayer)
	# read before the mark goes: still there = neither a key nor V-J Day ended the wait
	CvUtil.pyPrint("WW2 civil war wait: ends with game state %d, mark %d (-1 = ended by a key or by V-J Day)" % (pGame.getGameState(), WW2Surrender.getTag(TAG_WAIT)))
	WW2Surrender.setTag(TAG_WAIT, -1)
	gc.setDefineINT("WW2_AUTORUN_PAST_VICTORY", 0)
	pGame.setWW2CivilWarWait(False)
	showWait(False)
	bWon = (pGame.getGameState() == int(GameStateTypes.GAMESTATE_EXTENDED))
	CvUtil.pyPrint("WW2 civil war wait: over on turn %d, game ends %d, Japan defeated %d, player %d has %d cities" % (pGame.getGameTurn(), bGameEnds, bWon, iPlayer, pPlayer.getNumCities()))
	if bGameEnds:
		return
	lookAtCapital()
	if pPlayer.getNumCities() == 0:
		CyInterface().addImmediateMessage(localText.getText("TXT_KEY_WW2_CIVIL_WAR_NO_CITY", ()), "")
		manager.ww2CivSwitchBegin([])
		return
	freeCivicsStart(iPlayer, "the end of the wait") # build 37
	szKey = "TXT_KEY_WW2_CIVIL_WAR_STOPPED"
	if bWon:
		szKey = "TXT_KEY_WW2_CIVIL_WAR_BEGINS"
	popupInfo = CyPopupInfo()
	popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_TEXT)
	popupInfo.setText(localText.getText(szKey, (pPlayer.getCivilizationShortDescriptionKey(), pGame.getGameTurn())))
	popupInfo.addPopup(iPlayer)

def isKeyBlocked(iKey, bCtrl):
	'During the wait only the menu (Esc) and the two ways to stop (Ctrl+A, Pause) work'
	if not bWaiting:
		return False
	if iKey == int(InputTypes.KB_ESCAPE) or (bCtrl and iKey == int(InputTypes.KB_A)):
		return False
	iPause = getattr(InputTypes, "KB_PAUSE", None)
	return iPause is None or iKey != int(iPause)


#################### the question on the first turn (WW2_CIVIL_WAR_CHOICE 2) ####################

def askBegin(argsList):
	popup = PyPopup.PyPopup(ASK_EVENT, EventContextTypes.EVENTCONTEXT_SELF)
	popup.setHeaderString(localText.getText("TXT_KEY_WW2_CIVIL_WAR_ASK_TITLE", ()))
	popup.setBodyString(localText.getText("TXT_KEY_WW2_CIVIL_WAR_ASK_BODY", ()))
	popup.addButton(localText.getText("TXT_KEY_WW2_CIVIL_WAR_ASK_NO", ()))
	popup.addButton(localText.getText("TXT_KEY_WW2_CIVIL_WAR_BOX", ()))
	popup.launch(False)

def askApply(iPlayer, userData, popupReturn):
	global bStartDue
	if popupReturn.getButtonClicked() == 1:
		bStartDue = True


#################### a free change of civics for a person who takes over a China (build 37) ####################
##
## Tigran (2 Jan 2027): "Allow free civic change for human player assuming control of any China during the initial turn." A person
## who takes over Nationalist or Communist China, by the victory window's buttons, by Ctrl+C or at the end of the wait above, may change
## civics on that nation's first turn of theirs with no anarchy and no wait. The mark <WW2_FREE_CIVICS=player> in the game script data
## says which China; the DLL reads it (CvPlayer::isWW2FreeCivicTurn: no anarchy, and no revolution timer before the next change), and
## until the DLL has that, update() below ends any anarchy of that turn at once. The mark goes at that China's end of turn.
## Single player only: in a hot-seat game the seat moves every turn. Cost: one getter a frame, a few more while the mark is there.

TAG_FREE_CIVICS = "<WW2_FREE_CIVICS=" # the China whose civics are free this turn
TAG_FREE_SEEN = "<WW2_FREE_CIVICS_SEEN=" # 1 once the person's turn of that China has begun
CHINAS = (WW2Map1946.KMT, WW2Map1946.PRC)
iLastActive = -1 # the active player at the last frame
iFreePlayer = -1 # copies of the two marks, so that no frame has to read the script data
bFreeSeen = False

def freeCivicsLoad():
	'A new game or a loaded one: the copies follow the marks'
	global iLastActive, iFreePlayer, bFreeSeen
	iLastActive = -1
	iFreePlayer = WW2Surrender.getTag(TAG_FREE_CIVICS)
	bFreeSeen = WW2Surrender.getTag(TAG_FREE_SEEN) >= 0

def endAnarchy(pPlayer):
	'Returns the turns of anarchy taken away'
	iLeft = pPlayer.getAnarchyTurns()
	if iLeft > 0:
		pPlayer.changeAnarchyTurns(-iLeft)
	return max(0, iLeft)

def freeCivicsStart(iPlayer, szHow):
	'The person now plays iPlayer: if it is a China, its civics are free on its first turn'
	global iFreePlayer, bFreeSeen
	pGame = gc.getGame()
	pPlayer = gc.getPlayer(iPlayer)
	if iPlayer not in CHINAS or pGame.isGameMultiPlayer() or not pPlayer.isAlive() or not pPlayer.isHuman():
		return
	iFreePlayer = iPlayer
	bFreeSeen = False
	WW2Surrender.setTag(TAG_FREE_CIVICS, iPlayer)
	WW2Surrender.setTag(TAG_FREE_SEEN, -1)
	iAnarchy = endAnarchy(pPlayer) # the computer may have left it in anarchy
	CyInterface().addMessage(iPlayer, True, 20, localText.getText("TXT_KEY_WW2_FREE_CIVICS", (pPlayer.getCivilizationShortDescriptionKey(), )), "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT")), -1, -1, False, False)
	CvUtil.pyPrint("WW2 turn %d: free civics: the person takes over player %d (%s); anarchy ended %d, revolution timer %d" % (pGame.getGameTurn(), iPlayer, szHow, iAnarchy, pPlayer.getRevolutionTimer()))

def freeCivicsUpdate():
	'From onGameUpdate: notices that the person now plays a China (the victory window and Ctrl+C change the active player), and keeps that first turn free of anarchy'
	global iLastActive, bFreeSeen
	pGame = gc.getGame()
	iActive = pGame.getActivePlayer()
	if iActive != iLastActive:
		iOld = iLastActive
		iLastActive = iActive
		if iOld >= 0 and iActive in CHINAS and iActive != iFreePlayer and not bWaiting and not pGame.isGameMultiPlayer():
			freeCivicsStart(iActive, "player %d before" % iOld)
	if iFreePlayer < 0:
		return
	pPlayer = gc.getPlayer(iFreePlayer)
	if not pPlayer.isHuman():
		return
	if not bFreeSeen and pPlayer.isTurnActive():
		bFreeSeen = True
		WW2Surrender.setTag(TAG_FREE_SEEN, 1)
	if pPlayer.getAnarchyTurns() > 0:
		CvUtil.pyPrint("WW2 turn %d: free civics: player %d changed civics, %d turns of anarchy taken away" % (pGame.getGameTurn(), iFreePlayer, endAnarchy(pPlayer)))

def freeCivicsTurnEnds(iPlayer):
	'From onBeginPlayerTurn, the processing at the end of a player\'s turn: the free turn is over'
	global iFreePlayer, bFreeSeen
	if iPlayer != iFreePlayer or iFreePlayer < 0:
		return
	pPlayer = gc.getPlayer(iPlayer)
	if not bFreeSeen and pPlayer.isHuman():
		return # the computer's turn of this China, before the person's
	if pPlayer.isHuman():
		endAnarchy(pPlayer)
	iFreePlayer = -1
	bFreeSeen = False
	WW2Surrender.setTag(TAG_FREE_CIVICS, -1)
	WW2Surrender.setTag(TAG_FREE_SEEN, -1)
	CvUtil.pyPrint("WW2 turn %d: free civics: the first turn of player %d is over" % (gc.getGame().getGameTurn(), iPlayer))
