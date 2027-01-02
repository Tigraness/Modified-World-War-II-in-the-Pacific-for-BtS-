## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
## 
## CvWWIIEventManager
## This class is passed an argsList from CvAppInterface.onEvent
## The argsList can contain anything from mouse location to key info
## The EVENTLIST that are being notified can be found 


from CvPythonExtensions import *
import CvUtil
import CvScreensInterface
import CvDebugTools
import CvWBPopups
import PyHelpers
import Popup as PyPopup
import CvCameraControls
import CvTopCivs
import CvEventManager
import sys
import os
import time # autorun final save: how often autorun_save.txt is looked for


import CivSpecificNameUtils
import WW2MidgetTest # build 26 patch: the midget submarine test (-Test midget)
import WW2Surrender # build 30: the harsher refusal of the Japanese Surrender event (coup, anarchy, fanatic regime)
import WW2Peace # build 34: America Sues for Peace, the Japanese Domination victory (MacArthur's coup, Caesar regime)
import WW2Yamamoto # build 32: Admiral Yamamoto aboard Nagato, Yamato and Musashi, and his death
import WW2Vichy # build 32: Vichy France in Indochina, Japan's vassal until early 1945, and which side it counts for
import WW2Console # build 32: short commands for the Python console, more() and find("name")
import WW2Map1946 # build 36: the map of 1946 after an Allied victory
import WW2Famine # build 36: the famines of Bengal and Vietnam
import WW2CivilWarWait # build 36: "Play Chinese Civil War Instead", the computer plays until Japan is defeated
import WW2CityClaims # build 30: Forts and Radar Stations in a handed-over city's 21 tiles join its new owner
import WW2AirRoom # build 36: planes that a script gives or moves keep to the city's plane limit
import WW2Fukkaku # build 35: the stronghold Fukkaku Garrisons come back when Japan can train them
import WW2VietMinh # build 37: Viet Minh bands around French Indochina after V-J Day (flavor)
import WW2Insurgency # build 37: the unrest of 1945-1949 by the Independents (after V-J Day), the Kashmir war
	
gc = CyGlobalContext()
localText = CyTranslator()
PyPlayer = PyHelpers.PyPlayer
PyInfo = PyHelpers.PyInfo

# Build 29 (Tigran, 19 Dec 2026): the Greatest Civilizations pop-up never shows, in human and autorun games alike.
# Set to True to bring it back (it is the only thing the base onBeginGameTurn does).
WW2_SHOW_TOP_CIVS = False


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
tNauru = (92, 42) # build 35: the Flying Pig easter egg (onUnitMove); an empty hill with city ruins, no city
tMidway = (107, 70)
# build 30: the Kido Butai's six fleet carriers (Midway quest)
# build 34: Allies that give conquered cities with Chinese Manpower back to Nationalist China (not the USSR, which gives
# them to the PRC, nor the two Chinas). The handover waits as long as resistance would last (Tigran, 27 Dec 2026: "Replace
# 10 turn wait rules for cities liberation to KMT with as long as resistance lasts rule"), as the Soviet handover does
WW2_KMT_GIVERS = (1, 2, 4, 6, 9)
WW2_KB_CARRIER_NAMES = ("IJN Akagi", "IJN Kaga", "IJN Soryu", "IJN Hiryu", "IJN Shokaku", "IJN Zuikaku")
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


# globals
###################################################

# *Tigranes (build 14): radar signs after a load. The DLL makes a human nation's radar signs at the start
# of its turn (CvEventInterface.radarSigns), which also lists them in the nation's script data. In a PBEM
# game that turn start can run on the previous player's computer before the turn file is saved, so if a
# load comes back without a listed sign, it is put back here. A tile that already has a sign of that
# nation is left alone. Runs once per load: one pass over the signs and the short lists, no loop that
# can run on.
def restoreRadarSigns():
	try:
		szStart = "WW2RADAR|"
		engine = CyEngine()
		cmap = CyMap()
		dSigned = {}
		for i in range(engine.getNumSigns()):
			pSign = engine.getSignByIndex(i)
			pPlot = pSign.getPlot()
			dSigned[(int(pSign.getPlayerType()), pPlot.getX(), pPlot.getY())] = True
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			pPlayer = gc.getPlayer(iPlayer)
			if not pPlayer.isAlive() or not pPlayer.isHuman():
				continue
			szData = pPlayer.getScriptData()
			if not szData.startswith(szStart):
				continue
			for szEntry in szData[len(szStart):].split(";"):
				if "=" not in szEntry:
					continue
				szIndex, szCaption = szEntry.split("=", 1)
				pPlot = cmap.plotByIndex(int(szIndex))
				if pPlot.isNone() or dSigned.has_key((iPlayer, pPlot.getX(), pPlot.getY())):
					continue
				engine.addSign(pPlot, iPlayer, szCaption)
	except:
		import traceback
		traceback.print_exc()

# WWII in the Pacific+ (Tigranes, build 16): the popup event of the Ctrl+A autoplay tool
WW2_AUTOPLAY_EVENT = 7616
WW2_CIV_SWITCH_EVENT = 7617 # build 35: Ctrl+C, take over another nation (after Leoreth's Dawn of Civilization)

# WWII in the Pacific+: unattended autorun for testing (tools/autorun/Start-Autorun.ps1).
# If autorun.txt sits in the mod folder when a game starts or loads, the Ctrl+A autoplay starts by
# itself, with no keypress or popup. The file holds one line, "turns=10" (that many turns from now)
# or "turn=60" (until that turn), and may hold "seed=12345": a new seed for the random numbers. It is deleted once read, so the next ordinary game is not affected.
# Progress goes to autorun_status.txt in the same folder: "started <from> <to> as <nation>", then "done <turn>"
# at the end of the last autoplayed turn (the game autosaves the target turn right after that),
# or "failed <reason>". Autoplay needs cheat mode, as with Ctrl+A.
# A line "load=<full path of a save>" makes it hands-off from the start: the game cannot be told to load
# a save when it starts, so the launcher starts a throwaway QuickStart game instead; when that game
# starts, the scenario start-up is skipped (it expects the Pacific map), the load line is taken out of
# autorun.txt and the save is loaded (CyInterface().exitingToMainMenu(<save>, False)); the status gets
# "loading <save>", and the turns line then starts autoplay when the save has loaded, as above.
WW2_AUTORUN_REQUEST = "autorun.txt"
WW2_AUTORUN_STATUS = "autorun_status.txt"

def ww2AutorunReadRequest():
	'Returns (mod folder, text of autorun.txt), or (None, "") when there is no autorun.txt.'
	for szFolder in ww2AutorunFolders():
		szPath = os.path.join(szFolder, WW2_AUTORUN_REQUEST)
		if os.path.isfile(szPath):
			try:
				f = open(szPath, "r")
				try:
					return (szFolder, f.read())
				finally:
					f.close()
			except:
				return (szFolder, "")
	return (None, "")

# Autorun final save (Dec 2026, Tigran: "the autorun must always end with the save"): a line
# "final=<full path of a save file>" in autorun.txt makes the mod save the game to that file itself
# (CyGame.ww2SaveGame in the DLL), whatever ends the run: the target turn reached or a Ctrl+A/Pause stop
# ("done"), a victory or other game over ("over"), the launcher asking for a save by writing
# autorun_save.txt into the mod folder (on a timeout, "asked"), and every 10 turns on the way
# ("checkpoint", the same file, so a crash or a closed game loses at most 10 turns; also on the turn before the
# target). Each save adds
# "save <turn> <why>" to autorun_status.txt, or "nosave <turn> <why> <reason>" if it could not be made.
# One save per event, never in a loop; autorun_save.txt is looked for once every 5 seconds.
WW2_AUTORUN_SAVE_ASK = "autorun_save.txt"
WW2_AUTORUN_CHECKPOINT_TURNS = 10

def ww2AutorunFinalLine(szText):
	'The save file of a "final=" line in autorun.txt, as written (case and spaces kept), or "".'
	for szLine in szText.splitlines():
		szLine = szLine.strip()
		if szLine.lower().startswith("final="):
			return szLine[6:].strip()
	return ""

def ww2AutorunVJLine(szText):
	'Build 36 (-PastVictory): the save file of a "vjsave=" line in autorun.txt, as written, or "".'
	for szLine in szText.splitlines():
		szLine = szLine.strip()
		if szLine.lower().startswith("vjsave="):
			return szLine[7:].strip()
	return ""

def ww2AutorunLoadLine(szText):
	'The save path of a "load=" line in autorun.txt, as written (case and spaces kept), or "".'
	for szLine in szText.splitlines():
		szLine = szLine.strip()
		if szLine.lower().startswith("load="):
			return szLine[5:].strip()
	return ""

def ww2AutorunStartSave(szText):
	'Build 26 (-StartSave): (True, seed) when autorun.txt asks for a new game that is only saved on its first turn ("start=save"), with seed -1 when it has no "seed=" line; else (False, -1).'
	bStartSave = False
	iSeed = -1
	for szLine in szText.splitlines():
		szLine = szLine.strip().lower().replace(" ", "")
		if szLine == "start=save":
			bStartSave = True
		elif szLine.startswith("seed="):
			try:
				iSeed = int(szLine[5:])
			except:
				iSeed = -1
	if not bStartSave:
		return (False, -1)
	return (True, iSeed)

def ww2AutorunPlay(szText):
	'Build 35 (Run Autorun.cmd choice 2): (play, seat, seed) of a request to start a game for the person to play: play is True for a "play=1" line, seat the "seat=" player (-1 when none) and seed the "seed=" number (-1 when none).'
	bPlay = False
	iSeat = -1
	iSeed = -1
	for szLine in szText.splitlines():
		szLine = szLine.strip().lower().replace(" ", "")
		try:
			if szLine.startswith("play="):
				bPlay = True
			elif szLine.startswith("seat="):
				iSeat = int(szLine[5:])
			elif szLine.startswith("seed="):
				iSeed = int(szLine[5:])
		except:
			pass
	return (bPlay, iSeat, iSeed)

def ww2AutorunFolders():
	'Folders that may be the mod folder: the game runs from the Beyond the Sword folder.'
	lFolders = []
	try:
		lFolders.append(os.path.join(os.getcwd(), "Mods", "WWII in the Pacific+"))
	except:
		pass
	try:
		lFolders.append(os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..")))
	except:
		pass
	return lFolders

def ww2AutorunWriteStatus(szFolder, szLine):
	try:
		f = open(os.path.join(szFolder, WW2_AUTORUN_STATUS), "a")
		try:
			f.write(szLine + "\n")
		finally:
			f.close()
	except:
		import traceback
		traceback.print_exc()

class CvWWIIEventManager(CvEventManager.CvEventManager, object):

	def __init__(self):
		# initialize base class
		self.parent = CvEventManager.CvEventManager
		self.parent.__init__(self)
		WW2Console.install(self)
		self.lFirstUnitDone = [] # nations that got their first unit selected (ww2SelectFirstUnit), again after each start or load
		self.bRadarSignsChecked = True
		self.dWW2RevolutionTimerAtBegin = {} # build 29: minimum 2 turns of anarchy (onBeginPlayerTurn, onEndPlayerTurn)
		self.dWW2RevolutionTimerAtEnd = {}
		self.bAutorunChecked = False # autorun.txt is looked for once per game start or load
		self.szAutorunFolder = None # set while an autorun is going
		self.iAutorunTarget = 0
		self.szAutorunLoad = "" # a save to load as soon as this throwaway game runs (autorun.txt "load=")
		self.bAutorunLeaving = False # that save is being loaded: the throwaway game does nothing more
		self.fAutorunLoadAt = 0.0 # when the throwaway game may load it (its loading box has closed by then)
		self.ww2Test = None # build 26 patch: a test from autorun.txt "test=", run before the autoplay starts
		self.tWW2AutorunAfterTest = None # (folder, turn, target, seed text): the autoplay to start after it
		self.ww2AutorunSaveReset() # autorun final save (see WW2_AUTORUN_SAVE_ASK)
		self.bAutorunPastVictory = False # build 36 (-PastVictory): play on after an Allied win (Chinese civil war)
		self.bCivilWarEnding = False # build 36: True only while ww2CheckCivilWar ends the game
		self.szAutorunVJFile = "" # and the one "VJ" save, made when the map of 1946 is drawn
		# Ctrl+A autoplay popup (build 16)
		self.Events[WW2_AUTOPLAY_EVENT] = ('WW2AutoPlay', self.ww2AutoPlayApply, self.ww2AutoPlayBegin)
		self.Events[WW2_CIV_SWITCH_EVENT] = ('WW2CivSwitch', self.ww2CivSwitchApply, self.ww2CivSwitchBegin)
		self.Events[WW2CivilWarWait.ASK_EVENT] = ('WW2CivilWarAsk', WW2CivilWarWait.askApply, WW2CivilWarWait.askBegin)
		
		

	def onGameStart(self, argsList):
		'Called at the start of the game'
		WW2AirRoom.reset()
		self.parent.onGameStart(self, argsList)
		self.lFirstUnitDone = []
		self.bAutorunChecked = False
		WW2Surrender.bAIMustRefuse = False # build 32: set again by ww2CheckAutorun for an autorun with -JapanRefuses
		WW2Peace.bAIMustRefuse = False # build 34: the same for -AmericaRefuses
		self.ww2AutorunSetPastVictory(False)
		WW2CivilWarWait.gameStart()

		# autorun.txt with "load=<save>" (see WW2_AUTORUN_REQUEST): this game is a QuickStart game that only
		# exists to load that save, likely not on the Pacific map, so none of the scenario start-up runs
		szFolder, szText = ww2AutorunReadRequest()
		self.szAutorunLoad = ww2AutorunLoadLine(szText)
		if self.szAutorunLoad:
			return

		# build 26 (-StartSave): a new game that is only saved on its first turn. The game writes that save
		# itself (AutoSave_Initial) on its first update, before the turn is up, so the new seed goes in now,
		# before the scenario start-up below
		bStartSave, iSeed = ww2AutorunStartSave(szText)
		# build 35 (Tigran, 27 Dec 2026: "when selected it will ask to select 0 to 8 and start a new game with random seed in
		# full screen mod for the player matching that number"): "play=1" starts a game for the person to play (Run Autorun.cmd
		# choice 2, the New Game desktop icon). "seat=<player>" moves the person's seat from Japan to that nation now, before the
		# start-up below, which treats every nation but the person's as the computer (Pearl Harbor raid, US draft, and so on)
		bPlay, iSeat, iPlaySeed = ww2AutorunPlay(szText)
		if bPlay and szFolder != None:
			# the launcher stops pressing Enter (PLAY NOW!) at this line: the person's turn may come only after the AI turns
			ww2AutorunWriteStatus(szFolder, "starting %d" % gc.getGame().getGameTurn())
		# fix (27 Dec 2026, his first try crashed here): only the seat's data moves now; the view moves on the first game
		# update (self.iWW2SeatPending), once the game screen is up. Japan (0) is PLAY NOW!'s own seat: nothing to move
		self.iWW2SeatPending = -1
		if bPlay and iSeat > 0 and iSeat < gc.getMAX_CIV_PLAYERS() and gc.getPlayer(0).isHuman():
			if gc.getGame().setWW2HumanSeat(iSeat):
				self.iWW2SeatPending = iSeat
				CvUtil.pyPrint("WW2: new game, the person plays %s (player %d)" % (gc.getPlayer(iSeat).getCivilizationDescription(0), iSeat))
			else:
				CvUtil.pyPrint("WW2: new game, could not move the person's seat to player %d; Japan stays" % iSeat)
		if bStartSave and iSeed >= 0:
			gc.getGame().getSorenRand().init(iSeed)
			gc.getGame().getMapRand().init(iSeed)
			CvUtil.pyPrint("WW2 autorun: start save, seed %d put in at game start, turn %d" % (iSeed, gc.getGame().getGameTurn()))
		elif bPlay and iPlaySeed >= 0:
			gc.getGame().getSorenRand().init(iPlaySeed)
			gc.getGame().getMapRand().init(iPlaySeed)
			CvUtil.pyPrint("WW2: new game, seed %d from the launcher" % iPlaySeed)
		elif not szText.strip() or bPlay: # build 35: the New Game icon's "play=1" game too (it kept the map's seed)
			# build 29: the scenario map starts every new game with the same random seed, so the same battles
			# came out the same way every game (a midget sank USS Maryland at Pearl Harbor each time). An
			# ordinary new game (no autorun request) now takes its seed from the clock; autoruns are unchanged.
			import time
			iClockSeed = int(time.time() * 1000) % 2000000000
			gc.getGame().getSorenRand().init(iClockSeed)
			CvUtil.pyPrint("WW2: new game, seed %d from the clock" % iClockSeed)
		# build 29: a number for this game, kept in the save, that varies the midget's target ship (CvPlot::getBestDefender
		# reads it); before, the pick was the same at Pearl Harbor in every new game
		if gc.getGame().getScriptData().find("<WW2_SALT=") == -1:
			iSalt = 1 + gc.getGame().getSorenRandNum(60000, "WW2 midget target salt")
			gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_SALT=%d>" % iSalt)
		# build 29: mark the Forts and Radar Stations the map places, so the AI does not build over them
		# (CvPlayer::canBuild); later ones, and human players, are not affected
		iFort = gc.getInfoTypeForString("IMPROVEMENT_FORT")
		iRadar = gc.getInfoTypeForString("IMPROVEMENT_RADAR_STATION")
		iMarked = 0
		for iPlot in range(CyMap().numPlots()):
			pPlot = CyMap().plotByIndex(iPlot)
			if pPlot.getImprovementType() in (iFort, iRadar) and pPlot.getScriptData().find("WW2_START") == -1:
				pPlot.setScriptData(pPlot.getScriptData() + "WW2_START")
				iMarked += 1
		CvUtil.pyPrint("WW2: %d starting Forts and Radar Stations kept from AI builds" % iMarked)

		# build 31: the map starts America with a Standing Army (Tigran: "mass enlistment after 12-7 is a switch to draft").
		# A human switches on the free first turn; a computer America goes to Drafted Army here, as it always started
		pAmerica = gc.getPlayer(1)
		if pAmerica.isAlive() and not pAmerica.isHuman():
			pAmerica.setCivics(gc.getInfoTypeForString("CIVICOPTION_LEGAL"), gc.getInfoTypeForString("CIVIC_BARBARISM"))

		# build 30 (Midway quest): the Kido Butai's six fleet carriers, by unit id, so turn 40 can tell whether one was lost
		self.ww2NoteKidoButaiCarriers()

		# build 32: the accent in the name of the French submarine in Saigon
		WW2Vichy.nameSubmarine()
		# build 35 (Tigran): Japan starts Annoyed with Siam and Vichy France, so the strict master acts from the start
		WW2Vichy.annoyJapanWithVassals()

		# build 35 (Tigran, 27 Dec 2026: "Give human starting bombers in Indochina surprise also"): a human Japan's bombers on the
		# Indochina airfields (Saigon, Phnom Penh, 34,50: 2 Bettys, Genzan's Kates, 4 Sallys) start with Surprise, as AI Japan's
		# get it for the raid on Force Z (CvPlayerAI::AI_ww2OpeningStrikes). Taken away at the start of turn 23 with every other
		# Japanese unit's (onBeginGameTurn). Units only; nothing on the screen
		if gc.getPlayer(0).isHuman():
			iSurprise = gc.getInfoTypeForString("PROMOTION_SURPRISE")
			lBombers = (gc.getInfoTypeForString("UNIT_BETTY"), gc.getInfoTypeForString("UNIT_SALLY"), gc.getInfoTypeForString("UNIT_KATE"))
			iGiven = 0
			for (iX, iY) in ((36, 53), (33, 53), (34, 50)):
				pPlot = CyMap().plot(iX, iY)
				for iUnit in range(pPlot.getNumUnits()):
					pUnit = pPlot.getUnit(iUnit)
					if iSurprise >= 0 and pUnit.getOwner() == 0 and pUnit.getUnitType() in lBombers:
						pUnit.setHasPromotion(iSurprise, True)
						iGiven += 1
			CvUtil.pyPrint("WW2: Surprise for %d Japanese bombers in Indochina (human Japan)" % iGiven)

		# set nations to permanent peace or war
		for iPlayerLoop1 in range(gc.getMAX_PLAYERS()):
			if(gc.getPlayer(iPlayerLoop1).isAlive()):
				for iPlayerLoop2 in range(gc.getMAX_PLAYERS()):
					if(gc.getPlayer(iPlayerLoop2).isAlive()):
						gc.getTeam(gc.getPlayer(iPlayerLoop1).getTeam()).setPermanentWarPeace(iPlayerLoop2, true)

		# build 29: Japan starts with the farm and the coast two tiles south of Canton (moved to 42,66), so its
		# land reaches the sea and is not shut in by Chinese culture. Japan gets twice everyone else's culture there, plus 1000, and the tiles.
		for (iX, iY) in ((41, 64), (42, 64)):
			pPlot = CyMap().plot(iX, iY)
			iOthers = 0
			for iLoop in range(gc.getMAX_PLAYERS()):
				if iLoop != 0:
					iOthers += pPlot.getCulture(iLoop)
			pPlot.setCulture(0, 2 * iOthers + 1000, True)
			pPlot.setOwner(0)

		# build 37 patches (Tigran, 2 Jan 2027: "place fort to replace quarry in Christmas island with British culture and a
		# worker unit to be possibly captured"): the map has a Fort and a British Laborer (Christmas Island Phosphate Co) on
		# Christmas Island (34,32), 4 tiles from BATAVIA, where no city's culture reaches. The tile gets British culture the
		# same way and is Britain's, so the Fort keeps it until somebody lands and takes it (the island fell to Japan on
		# 31 March 1942).
		pPlot = CyMap().plot(34, 32)
		if not pPlot.isNone() and not pPlot.isWater():
			iOthers = 0
			for iLoop in range(gc.getMAX_PLAYERS()):
				if iLoop != 2:
					iOthers += pPlot.getCulture(iLoop)
			pPlot.setCulture(2, 2 * iOthers + 1000, True)
			pPlot.setOwner(2)

		self.ww2TokyoFish()
		self.ww2RuijinStart()
		self.ww2KengtungStart()
		if gc.getGame().getGameTurn() < 23:
			self.ww2TrukAirStation()


                # opening moves, Japan is AI (historical Dec. 1941 movements)
		if gc.getGame().getGameTurn() < 23 and not gc.getPlayer(0).isHuman():
			self.ww2JapanOpening() # build 19: moved into its own function so Ctrl+A autoplay can run it too

		# build 30 (Tigranes): "Make this event fire for Americans the moment they start the game (like it was in
		# real life)." The USS Ward midget submarine event used to wait for the end of the first US turn (T24).
		# Fired here it shows on the first turn; it is not recurring, so doEvents never fires it again.
		if gc.getGame().getGameTurn() < 23 and not gc.getPlayer(0).isHuman():
			eTrigger = gc.getInfoTypeForString("EVENTTRIGGER_MIDGET_PEARL")
			if eTrigger >= 0 and gc.getPlayer(1).isAlive():
				gc.getPlayer(1).trigger(eTrigger)

		# build 30 (Tigran, 20 Dec 2026: "Build it now"): Douglas MacArthur starts in Manila, every new game
		# build 32 (Tigran, 23 Dec 2026): before him, Yamamoto aboard IJN Nagato and "Climb Mount Niitaka"
		if gc.getGame().getGameTurn() < 23:
			WW2Yamamoto.start()
			self.ww2PlaceMacArthur()


		# total war plans
		for i in range(gc.getMAX_CIV_PLAYERS()):
			self.doAIWarPlans(i)

		WW2CivilWarWait.gameStarted()

	def ww2TrukAirStation(self):
		'Build 35 (Tigran, 28 Dec 2026: "place 1 claude on intercept and one kate loaded into truk NAS"): the map puts an A5M Claude (Chitose Air Group, on intercept) and a B5N Kate (4th Air Group) in TRUK (78,49). A map cannot place a plane aboard a ship: a plane in a city boards the Naval Air Station only when the city\'s air space is full. So at game start the Kate is put aboard Truk Lagoon, the station on the same tile. Once, new games only; the save keeps it.'
		pPlot = CyMap().plot(78, 49)
		pNAS = None
		pKate = None
		for i in range(pPlot.getNumUnits()):
			pUnit = pPlot.getUnit(i)
			if pUnit.getOwner() != 0:
				continue
			if pUnit.getUnitType() == gc.getInfoTypeForString("UNIT_CARRIER"):
				pNAS = pUnit
			elif pUnit.getUnitType() == gc.getInfoTypeForString("UNIT_KATE") and pUnit.getNameNoDesc() == "4th Air Group":
				pKate = pUnit
		if pNAS is None or pKate is None or pKate.isCargo():
			return
		if pNAS.cargoSpaceAvailable(pKate.getSpecialUnitType(), pKate.getDomainType()) > 0:
			pKate.setTransportUnit(pNAS)
			CvUtil.pyPrint("WW2: 4th Air Group (Kate) goes aboard Truk Lagoon at TRUK")

	def ww2TokyoFish(self):
		'Build 33 (Tigran: "teach Tokyo to work West coast Fish used by Niigata"; "Make Tokyo work that Osaka fish from the start"): the Fish at 65,80 touches Niigata and the Fish at 65,76 touches Osaka, so the game gave them to those cities. TOKYO claims both once, at game start, as a click on the tile in its city screen does. Same for a human and the AI; the save keeps it.'
		pTokyo = CyMap().plot(66, 78).getPlotCity()
		if pTokyo is None or pTokyo.isNone() or pTokyo.getOwner() != 0:
			return
		for (iX, iY, szFrom) in ((65, 80, "Niigata"), (65, 76, "Osaka")):
			pFish = CyMap().plot(iX, iY)
			if pFish.getOwner() != 0:
				continue
			pWorker = pFish.getWorkingCity()
			if pWorker is not None and not pWorker.isNone() and pWorker.getID() == pTokyo.getID():
				continue # already TOKYO's: another click would take a citizen off it
			for iIndex in range(gc.getNUM_CITY_PLOTS()):
				pPlot = pTokyo.getCityIndexPlot(iIndex)
				if pPlot is not None and not pPlot.isNone() and pPlot.getX() == iX and pPlot.getY() == iY:
					pTokyo.alterWorkingPlot(iIndex)
					CvUtil.pyPrint("WW2: TOKYO takes the Fish at %d,%d from %s" % (iX, iY, szFrom))
					break

	def ww2JapanOpening(self):
		'Build 19: the historical Dec. 1941 opening moves of AI Japan. Runs at game start when Japan is AI, or once when Ctrl+A autoplay takes over a human Japan before turn 23.'
		if True:

			# attack on Pearl Harbor: build 35 (Tigran, 27 Dec 2026: "remove scripted death of Z force and Pearl Harbor battleships.
			# instead teach AI proper Pearl Harbor attack"): no set damage any more. The midgets attack first, then every Kido Butai
			# plane flies Port Airbomb on Pearl Harbor in the AI's own turn (DLL, CvPlayerAI::AI_ww2OpeningStrikes), so each game
			# can go differently. Until build 34 the battleships took their historical damage here (Arizona and Oklahoma sunk).
			gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_OPENING_DONE>") # the opening ran (ww2JapanOpeningDone)

			# build 29 (Tigran: "lets make it a proper unit"): AI Japan keeps the two Ko-hyoteki midget submarines
			# the map puts aboard the submarines south of Pearl Harbor and sends them in itself (CvUnitAI), as a
			# human Japan does (build 26 patch to 28: AI Japan lost them here)

			# build 23 (Tigran: Aparri scouted right after the Pearl Harbor raid): Japan sees northern Luzon
			self.ww2LuzonRecon(True)

			# the Kido Butai (124,70; build 32: one tile closer, for the Val's range 7) withdraws to 88,73 after its raid on Pearl
			# Harbor: build 35, done in the DLL in Japan's turn (CvPlayerAI::AI_ww2OpeningStrikes), as the planes fly from there

			# invasion of Guam
			pPlot = CyMap().plot(71, 55)
			for i in range(pPlot.getNumUnits()):
				unit = pPlot.getUnit(i)
				unit.setDamage(100, PlayerTypes.NO_PLAYER)

			pPlot = CyMap().plot(66, 58)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getDomainType() == DomainTypes.DOMAIN_LAND:
					unit.setXY(71, 55, false, true, true)
					unit.finishMoves()
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getDomainType() == DomainTypes.DOMAIN_SEA:
					unit.setXY(70, 55, false, true, true)
					unit.finishMoves()

			# invasion of Sumatra (build 29, Tigran: "script Medan capture"): the 2nd Imperial Guards Division lands next to Medan
			# (26,47) from the Malaya force; Medan's defenses are down. Build 32: the 14th Armored Regiment no longer goes along, it
			# stays in Malaya: Kuala Lumpur often held out, and Singapore surrenders only once it has fallen. Game 6: Medan fell
			# on turn 23 unaided, but only by chance. History: the Imperial Guards landed at Medan on March 12, 1942.
			pPlot = CyMap().plot(30, 48)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
				if unit.isNone(): continue
				if unit.getNameKey() == "2 Imperial Guards Division":
					unit.setXY(26, 47, false, true, true)
					unit.finishMoves()
			if gc.getMap().plot(27, 46).isCity():
				gc.getMap().plot(27, 46).getPlotCity().changeDefenseDamage(100) # Medan
			# invasion of Malaya
			pPlot = CyMap().plot(30, 48)
			for i in range(pPlot.getNumUnits()):
				unit = pPlot.getUnit(0)
				unit.setXY(32, 46, false, true, true)
				unit.finishMoves()
			pPlot = CyMap().plot(42, 66) # Canton (moved 1 south in build 29)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "18 Hoheishidan":
					unit.setXY(32, 46, false, true, true)
					unit.finishMoves()
			gc.getMap().plot(31, 45).getPlotCity().changeDefenseDamage(100) # Kuala Lumpur
			gc.getMap().plot(34, 43).getPlotCity().changeDefenseDamage(100) # Singapore's defenses outflanked by land
			# build 35 (Tigran, 27 Dec 2026, AI Japan only): the 8th Australian Division starts the war in Singapore, where it was
			# in 1941-42 (it fought in Johor and went into captivity at Singapore). It held Kuala Lumpur on a hill in the 27 Dec
			# game, so Kuala Lumpur never fell and the Singapore siege never started. Once per game, one tile.
			pKL = gc.getMap().plot(31, 45)
			for unit in [pKL.getUnit(j) for j in range(pKL.getNumUnits())]:
				if unit.isNone(): continue
				if unit.getOwner() == 2 and unit.getNameKey() == "8th Australian Division" and gc.getMap().plot(34, 43).isCity() and gc.getMap().plot(34, 43).getOwner() == 2:
					unit.setXY(34, 43, false, true, true)
					CvUtil.pyPrint("WW2 turn 22: the 8th Australian Division moves from Kuala Lumpur to Singapore")

			# invasion of Hong Kong
			pPlot = CyMap().plot(43, 64)
			for i in range(pPlot.getNumUnits()):
				unit = pPlot.getUnit(i)
				unit.setDamage(100, PlayerTypes.NO_PLAYER)

			pPlot = CyMap().plot(43, 66)
			for i in range(pPlot.getNumUnits()):
				unit = pPlot.getUnit(0)
				unit.setXY(43, 64, false, true, true)
				unit.finishMoves()

			# invasion of the Philippines
			pPlot = CyMap().plot(53,49)
			for i in range(pPlot.getNumUnits()):
				unit = pPlot.getUnit(i)
				unit.setDamage(100, PlayerTypes.NO_PLAYER)

			pPlot = CyMap().plot(50, 66)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "48 Hoheishidan" or unit.getNameKey() == "65 Infantry Brigade" or unit.getNameKey() == "4 Armored Regiment" or unit.getNameKey() == "7 Armored Regiment" or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_FLAK"):
					unit.setXY(49, 60, false, true, true)
					unit.finishMoves()
				if unit.getNameKey() == "16 Hoheishidan":
					unit.setXY(51, 55, false, true, true)
					unit.finishMoves()

			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Yokosuka 1 SNLF" or unit.getNameKey() == "Yokosuka 3 SNLF":
					unit.finishMoves()

			pPlot = CyMap().plot(62, 50)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "56 Infantry Brigade":
					unit.setXY(53, 49, false, true, true)
					unit.finishMoves()

			# subsequent landings on Borneo (adjusted for city locations)
			pPlot = CyMap().plot(52, 88)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "9 Hoheishidan":
					unit.setXY(46, 44, false, true, true)
					unit.finishMoves()

			pPlot = CyMap().plot(36, 53)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Yokosuka 2 SNLF":
					unit.setXY(41, 45, false, true, true)
					unit.finishMoves()

			pPlot = CyMap().plot(50, 66)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Kure 2 SNLF":
					unit.setXY(45, 48, false, true, true)
					unit.finishMoves()

			# Japanese paratroops prepare for attack on Palembang
			pPlot = CyMap().plot(39, 61)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Dash Forward":
					unit.setXY(34, 50, false, true, true)
					unit.finishMoves()

			# landing on Tarawa 10 December 1941 (Japanese withdrew shortly thereafter)
			pPlot = CyMap().plot(93, 50) # Kwajalein
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE"):
					unit.setXY(98, 44, false, true, true) # Tarawa
					unit.finishMoves()

			# build 30 (Tigran, 21 Dec 2026: "wake must be target in Centrifugal offensive, half way scripted but not 100% kill"):
			# the Wake Invasion Force sails from the Marshalls and waits off Wake; from turn 23 the AI decides (no scripted landing)
			self.ww2WakeOpening()

			# Amboina
			pPlot = CyMap().plot(39, 61) # Hainan
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE"):
					unit.setXY(56, 39, false, true, true) # Amboina
					unit.finishMoves()

			# Sansapor
			pPlot = CyMap().plot(62, 50) # Palau
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE"):
					unit.setXY(60, 42, false, true, true) # Sansapor
					unit.finishMoves()
			# Sibu
			pPlot = CyMap().plot(36, 53) # Saigon
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE"):
					unit.setXY(41, 45, false, true, true) # Sibu
					unit.finishMoves()

			# Ternate
			pPlot = CyMap().plot(62, 50) # Palau
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MACHINE_GUN"):
					unit.setXY(56, 43, false, true, true) # Ternate
					unit.finishMoves()

			# Force Z (HMS Prince of Wales and Repulse in Singapore): build 35, no longer sunk here. Japan's bombers in Indochina
			# fly Port Airbomb on Singapore in the AI's own turn (DLL, CvPlayerAI::AI_ww2OpeningStrikes)


	def onBeginGameTurn(self, argsList):
		'Called at the beginning of a players turn'
		if WW2_SHOW_TOP_CIVS and gc.getGame().getAIAutoPlay() == 0: # build 29: Greatest Civilizations pop-up only if WW2_SHOW_TOP_CIVS (off) and never during AI autoplay
			self.parent.onBeginGameTurn(self, argsList)
		iGameTurn = argsList[0]
		try:
			WW2AirRoom.tidyOldSave(iGameTurn)
		except:
			print "PY:WW2 plane limit failed"

		# build 30: AI America's view of Tokyo and Osaka for the Doolittle raid ends after the raid's 6 turns or once it struck
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_DOO_REVEAL>") != -1:
			iPos = szData.find("<WW2_DOO_START=")
			iStart = -1
			if iPos != -1:
				iStart = int(szData[iPos + len("<WW2_DOO_START="):].split(">")[0])
			if iStart == -1 or iGameTurn > iStart + 5 or szData.find("<WW2_DOO_DONE=") != -1 or szData.find("<WW2_DOO_FAIL=") != -1:
				import CvRandomEventInterface
				CvRandomEventInterface.ww2DoolittleReveal(False)

		# build 32: Yamamoto's flag, to IJN Yamato on turn 26 and IJN Musashi on turn 50
		WW2Yamamoto.beginTurn(iGameTurn)

		# build 32: peace in a game that Japan surrendered in before the peace terms existed
		WW2Surrender.repairOldGame()
		self.ww2AutorunVJ() # build 36: the "VJ" save of the Chinese civil war autorun
		WW2CivilWarWait.beginGameTurn() # build 36: Japan is defeated, the person plays from the next turn on
		self.ww2CheckCivilWar() # build 36: one China has no city left
		try:
			WW2VietMinh.beginTurn(iGameTurn) # build 37: the First Indochina War, flavor only (after V-J Day)
		except:
			import traceback
			traceback.print_exc()
		try:
			WW2Insurgency.beginTurn(iGameTurn) # build 37: the unrest of 1945-1949, the Kashmir war (after V-J Day)
		except:
			import traceback
			traceback.print_exc()

		# check for the Conquest victory (all 20 victory cities). Build 34 (Tigran, 26 Dec 2026: "make conquest possible anytime"):
		# also checked the moment a victory city changes hands (onCityAcquired), WorldBuilder included
		self.ww2CheckConquest()

		# remove the element of surprise after the first turn
		if iGameTurn <= 24:
			player = gc.getPlayer(0)
			promo = gc.getInfoTypeForString("PROMOTION_SURPRISE")
			(loopUnit, iter) = player.firstUnit(false)
			while (loopUnit):
				loopUnit.setHasPromotion(promo, False)
				(loopUnit, iter) = player.nextUnit(iter, false)


		# build 23: AI Japan keeps seeing northern Luzon (Aparri, Lingayen Gulf, the road to Manila) through
		# turn 32, until Manila falls; then the extra sight is taken away again
		# build 36: as long as the Manila landings go on (WW2_AI_MANILA_LAST_TURN)
		iManilaLast = max(40, gc.getDefineINT("WW2_AI_MANILA_LAST_TURN"))
		self.ww2LuzonRecon(iGameTurn >= 22 and iGameTurn < iManilaLast and not gc.getPlayer(0).isHuman() and gc.getMap().plot(49, 55).getPlotCity().getOwner() != 0)

		# build 25: AI Japan's Manila push, from turn 22 (see the function); build 36: until the landings end
		if iGameTurn >= 22 and iGameTurn <= iManilaLast and not gc.getPlayer(0).isHuman():
			self.ww2ManilaPush(iGameTurn)

		# build 26: Manila an open city, the Bataan pocket and its surrender (AI Japan only since build 29; see the function)
		if iGameTurn >= 23 and iGameTurn <= 60:
			self.ww2ManilaOpenCity(iGameTurn)

		# build 29: Singapore's water cut and surrender, and Java's surrender (AI Japan only; see the functions)
		if iGameTurn >= 23 and iGameTurn <= 36 and not gc.getPlayer(0).isHuman():
			self.ww2SingaporePush(iGameTurn) # build 31: before the siege, which looks for Japanese troops next to Singapore
			self.ww2SingaporeSiege(iGameTurn)
		if iGameTurn >= 28 and iGameTurn <= 40 and not gc.getPlayer(0).isHuman():
			self.ww2JavaSurrender(iGameTurn)
		# build 29: Padang joins the Centrifugal Offensive once Medan has fallen (AI Japan only; see the function)
		if iGameTurn >= 23 and iGameTurn <= 40 and not gc.getPlayer(0).isHuman():
			self.ww2PadangPush(iGameTurn)
		# build 32: Hanoi's two Garrisons go to Borneo once Balikpapan has fallen (AI Japan only; see the function)
		if iGameTurn >= 23 and not gc.getPlayer(0).isHuman():
			self.ww2HanoiGarrisons(iGameTurn)

		# AI follow-up movements
		# build 25: this block needs Aparri (49,60) Japanese. It now runs on the first of turns 22 to 24 when it is,
		# once (a tag in the game script data remembers it, also across saves), and PythonDbg.log says when it ran.
		if iGameTurn == 22 and not gc.getPlayer(0).isHuman():
			CvUtil.pyPrint("WW2 opening turn 22: Aparri owner %d, Manila owner %d, Lingayen follow-up %s" % (gc.getMap().plot(49, 60).getPlotCity().getOwner(), gc.getMap().plot(49, 55).getPlotCity().getOwner(), ("runs now", "waits for Aparri")[gc.getMap().plot(49, 60).getPlotCity().getOwner() != 0]))
		if iGameTurn >= 22 and iGameTurn <= 24 and not gc.getPlayer(0).isHuman() and gc.getMap().plot(49, 60).getPlotCity().getOwner() == 0 and gc.getGame().getScriptData().find("<WW2_T22_DONE>") == -1:
			gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_T22_DONE>")
			if iGameTurn > 22:
				CvUtil.pyPrint("WW2 opening turn %d: Aparri is Japanese now, the turn 22 follow-up runs" % iGameTurn)

			pPlot = CyMap().plot(34, 50)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Dash Forward":
					unit.setXY(33, 40, false, true, true)
					unit.finishMoves()

			pPlot = CyMap().plot(49, 65) # landings in the Philippines
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(48, 58, false, true, true) # Lingayen Gulf
					unit.finishMoves()
			pPlot = CyMap().plot(39, 61)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(48, 58, false, true, true) # Lingayen Gulf
					unit.finishMoves()

			gc.getMap().plot(49, 55).getPlotCity().changeDefenseDamage(100) # Japanese air attacks

			# invasion of Rabaul
			pPlot = CyMap().plot(71, 55) # 144th Infantry Regiment on Guam
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getDomainType() == DomainTypes.DOMAIN_LAND:
					unit.setXY(78, 38, false, true, true)
					unit.finishMoves()

			# invasion of Wake: build 30 removed the old moves (they put the Tarawa and Saipan marines next to Wake one at a
			# time, only when Aparri had fallen, and they were picked off); the Wake Invasion Force waits off Wake from the
			# start (ww2WakeOpening) and the AI does the rest

			# Celebes operation
			pPlot = CyMap().plot(50, 66)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Yokosuka 1 SNLF" or unit.getNameKey() == "Yokosuka 3 SNLF":
					unit.setXY(48, 39, false, true, true)
					unit.finishMoves()
			# Hollandia
			pPlot = CyMap().plot(56, 39) # Amboina
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE"):
					unit.setXY(67, 40, false, true, true) # Hollandia
					unit.finishMoves()
			# Waingapoe
			pPlot = CyMap().plot(41, 45) # Sibu
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE"):
					unit.setXY(47, 34, false, true, true) # Waingapoe
					unit.finishMoves()


			# advance through Borneo
			pPlot = CyMap().plot(41, 55)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getDomainType() == DomainTypes.DOMAIN_LAND:
					unit.setXY(46, 44, false, true, true)
					unit.finishMoves()
			pPlot = CyMap().plot(45, 48)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getDomainType() == DomainTypes.DOMAIN_LAND:
					unit.setXY(46, 43, false, true, true) # Balikpapan (Tarakan at 45,44 before build 32)
					unit.finishMoves()

			# landings in Malaya
			# build 32: the Takumi and Koba Detachments (18th Division, from Canton) are the second wave, in place of the
			# Saigon and Phnom Penh Garrisons that left the map. Found by name, wherever the AI has put them since
			lSecondWave = []
			(loopUnit, iter) = gc.getPlayer(0).firstUnit(false)
			while loopUnit:
				if loopUnit.getNameKey() in ("Takumi Detachment", "Koba Detachment"):
					lSecondWave.append(loopUnit)
				(loopUnit, iter) = gc.getPlayer(0).nextUnit(iter, false)
			for unit in lSecondWave:
				if unit.getX() != 32 or unit.getY() != 46:
					unit.setXY(32, 46, false, true, true)
				unit.setUnitAIType(UnitAITypes.UNITAI_ATTACK_CITY)
				unit.finishMoves()
			CvUtil.pyPrint("WW2 turn %d: Malaya second wave, %d detachments land at (32,46)" % (iGameTurn, len(lSecondWave)))
			pPlot = CyMap().plot(36, 53) # Saigon
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(32, 46, false, true, true)
					unit.finishMoves()
			pPlot = CyMap().plot(33, 53) # Phnom-Penh
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(32, 46, false, true, true)
					unit.finishMoves()
			pPlot = CyMap().plot(39, 61) # Hainan
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(32, 46, false, true, true)
					unit.finishMoves()

			# landings in Java
			pPlot = CyMap().plot(43, 64) # Hong Kong
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(35, 35, false, true, true)
					unit.finishMoves()
			pPlot = CyMap().plot(43, 64) # Hong Kong
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(35, 35, false, true, true)
					unit.finishMoves()


		# build 32: Phnom-Penh's two Garrisons fly to Sibu and Kudat once Japan holds them (AI Japan only; see the function).
		# After the follow-up above, which takes the landing troops out of both cities
		if iGameTurn >= 22 and not gc.getPlayer(0).isHuman():
			self.ww2PhnomPenhGarrisons(iGameTurn)

		if iGameTurn == 23 and not gc.getPlayer(0).isHuman():
			pPlot = CyMap().plot(33, 40)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Dash Forward":
					unit.setXY(27, 46, false, true, true)
					unit.finishMoves()

			# Timor operation
			pPlot = CyMap().plot(48, 38)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Yokosuka 1 SNLF" or unit.getNameKey() == "Yokosuka 3 SNLF":
					unit.setXY(52, 33, false, true, true)
					unit.finishMoves()

			# landings in Java
			pPlot = CyMap().plot(54, 90) # Harbin
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(35, 35, false, true, true)
					unit.finishMoves()
			pPlot = CyMap().plot(54, 90) # Harbin
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_ARTILLERY") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_MARINE") or unit.getUnitClassType() == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK"):
					unit.setXY(35, 35, false, true, true)
					unit.finishMoves()


		if iGameTurn == 24 and not gc.getPlayer(0).isHuman():
			pPlot = CyMap().plot(52, 33)
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Yokosuka 1 SNLF" or unit.getNameKey() == "Yokosuka 3 SNLF":
					unit.setXY(47, 34, false, true, true)
					unit.finishMoves()
			# Rangoon
			pPlot = CyMap().plot(35, 62) # Saigon
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "55 Hoheishidan":
					unit.setXY(26, 58, false, true, true) # Rangoon
					unit.finishMoves()
			pPlot = CyMap().plot(66, 78) # Tokyo
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "55 Hoheishidan (Depot)":
					unit.setXY(26, 58, false, true, true) # Rangoon
					unit.finishMoves()
			# Akyab
			pPlot = CyMap().plot(66, 78) # Tokyo
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "33 Hoheishidan":
					unit.setXY(22, 62, false, true, true) # Akyab
					unit.finishMoves()
			pPlot = CyMap().plot(57, 75) # Nagasaki
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "18 Hoheishidan":
					unit.setXY(22, 62, false, true, true) # Akyab
					unit.finishMoves()
			pPlot = CyMap().plot(57, 75) # Nagasaki
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "56 Hoheishidan (Depot)":
					unit.setXY(22, 62, false, true, true) # Akyab
					unit.finishMoves()
			# Mandalay
			pPlot = CyMap().plot(57, 75) # Nagasaki
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "56 Hoheishidan":
					unit.setXY(27, 63, false, true, true) # Mandalay
					unit.finishMoves()
			# Leyte
			pPlot = CyMap().plot(47, 34) # Waingapoe
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "Kawaguchi Detachment":
					unit.setXY(53, 53, false, true, true) # Leyte
					unit.finishMoves()

		# build 31: Myitkyina surrenders with Mandalay (AI Japan only; see the function)
		if iGameTurn >= 24 and iGameTurn <= 40 and not gc.getPlayer(0).isHuman():
			self.ww2MyitkyinaSurrender(iGameTurn)

		# build 31: Nationalist China's named divisions for Burma (AI only; see the function)
		if iGameTurn >= gc.getDefineINT("WW2_AI_CHINA_BURMA_FIRST_TURN") and iGameTurn <= gc.getDefineINT("WW2_AI_CHINA_BURMA_LAST_TURN") and gc.getPlayer(3).isAlive() and not gc.getPlayer(3).isHuman():
			try:
				self.ww2BurmaRoster(iGameTurn)
			except:
				import traceback
				traceback.print_exc()

		# build 36: the landings at MANILA (was: turns 23 to 40, every unit in Aparri sent at once, even alone)
		if iGameTurn >= 23 and iGameTurn <= gc.getDefineINT("WW2_AI_MANILA_LAST_TURN") and not gc.getPlayer(0).isHuman():
			self.ww2ManilaLandings(iGameTurn)

		if iGameTurn >= 23 and iGameTurn <= 32 and not gc.getPlayer(0).isHuman():
			if gc.getMap().plot(49, 60).getPlotCity().getOwner() == 0 and gc.getMap().plot(49, 55).getPlotCity().getOwner() == 0:
			# if the Philippines are secure, move into Borneo
			# build 32: each landing only while its city is not Japanese; Hanoi's Garrisons usually take both on turn 23
				pPlot = CyMap().plot(49, 55)
				for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
					if unit.isNone() or gc.getMap().plot(39, 42).getOwner() == 0: continue
					if unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.getOwner() == 0:
						unit.setXY(39, 41, false, true, true) # next to Pontianak (39,42); was (39,42) while the city was Ketapang at (39,41)
						unit.finishMoves()
				pPlot = CyMap().plot(49, 60)
				for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 19: every unit once (the old loop skipped units)
					if unit.isNone() or gc.getMap().plot(43, 39).getOwner() == 0: continue
					if unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.getOwner() == 0:
						unit.setXY(42, 39, false, true, true)
						unit.finishMoves()
			pPlot = CyMap().plot(68, 82) # Sendai
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "4 Hoheishidan (Depot)":
					unit.setXY(29, 42, false, true, true) # Padang
					unit.finishMoves()
			pPlot = CyMap().plot(68, 82) # Sendai
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]: # build 23: every unit once (the old loop skipped units)
				if unit.isNone(): continue
				if unit.getNameKey() == "2 Hoheishidan":
					unit.setXY(87, 34, false, true, true) # Guadalcanal
					unit.finishMoves()


		# Quit India protests fade
		if iGameTurn == 45:
			gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(2) # Delhi
			gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(2) # Indore
			gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(2) # Bombay
			gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(2) # Bangalore
			gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(2) # Madras
			gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(2) # Visakhapatnam
			gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(2) # Kanpur
			gc.getMap().plot(17,63).getPlotCity().changeExtraHappiness(2) # Calcutta
			gc.getMap().plot(21,67).getPlotCity().changeExtraHappiness(2) # Imphal

		if iGameTurn == 47:
			gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(2) # Delhi
			gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(2) # Indore
			gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(2) # Bombay
			gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(2) # Bangalore
			gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(2) # Madras
			gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(2) # Visakhapatnam
			gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(2) # Kanpur
			gc.getMap().plot(17,63).getPlotCity().changeExtraHappiness(2) # Calcutta
			gc.getMap().plot(21,67).getPlotCity().changeExtraHappiness(1) # Imphal

		if iGameTurn == 51:
			gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(2) # Delhi
			gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(1) # Indore
			gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(2) # Bombay
			gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(1) # Bangalore
			gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(2) # Madras
			gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(1) # Visakhapatnam
			gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(1) # Kanpur
			gc.getMap().plot(17,63).getPlotCity().changeExtraHappiness(2) # Calcutta
			gc.getMap().plot(21,67).getPlotCity().changeExtraHappiness(1) # Imphal

		if iGameTurn == 55:
			gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(2) # Delhi
			gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(1) # Indore
			gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(1) # Bombay
			gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(1) # Bangalore
			gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(1) # Madras
			gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(1) # Visakhapatnam
			gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(1) # Kanpur
			gc.getMap().plot(17,63).getPlotCity().changeExtraHappiness(2) # Calcutta
			gc.getMap().plot(21,67).getPlotCity().changeExtraHappiness(1) # Imphal

		if iGameTurn == 59:
			gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(2) # Delhi
			gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(2) # Indore
			gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(2) # Bombay
			gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(2) # Bangalore
			gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(2) # Madras
			gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(2) # Visakhapatnam
			gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(1) # Kanpur
			gc.getMap().plot(17,63).getPlotCity().changeExtraHappiness(2) # Calcutta
			gc.getMap().plot(21,67).getPlotCity().changeExtraHappiness(1) # Imphal

		if iGameTurn == 63:
			gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(2) # Delhi
			gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(2) # Indore
			gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(2) # Bombay
			gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(2) # Bangalore
			gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(2) # Madras
			gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(2) # Visakhapatnam
			gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(1) # Kanpur
			gc.getMap().plot(17,63).getPlotCity().changeExtraHappiness(2) # Calcutta
			gc.getMap().plot(21,67).getPlotCity().changeExtraHappiness(2) # Imphal

		if iGameTurn == 67:
			gc.getMap().plot(6,70).getPlotCity().changeExtraHappiness(1) # Delhi
			gc.getMap().plot(6,64).getPlotCity().changeExtraHappiness(1) # Indore
			gc.getMap().plot(3,59).getPlotCity().changeExtraHappiness(1) # Bombay
			gc.getMap().plot(6,54).getPlotCity().changeExtraHappiness(1) # Bangalore
			gc.getMap().plot(9,55).getPlotCity().changeExtraHappiness(1) # Madras
			gc.getMap().plot(12,60).getPlotCity().changeExtraHappiness(1) # Visakhapatnam
			gc.getMap().plot(11,67).getPlotCity().changeExtraHappiness(1) # Kanpur

		# build 36: the end of the famines, Bengal after 18 turns, Vietnam with the harvest of June 1945
		try:
			WW2Famine.beginTurn(iGameTurn)
		except:
			import traceback
			traceback.print_exc()

		# build 32: Vichy France breaks away from Japan and the Japanese attack it, on a random turn from 95 to 105
		try:
			WW2Vichy.beginTurn(iGameTurn)
			WW2Vichy.trackFrenchShips(iGameTurn) # build 36: where Richelieu and Le Fantasque are, for the log
		except:
			import traceback
			traceback.print_exc()

		# Indian independence (build 15): late August 1947
		if iGameTurn == 159:
			self.ww2IndianIndependence()

		# build 30: Midway quest, no fight by turn 40: one message to everyone (the quest itself pays nobody)
		if iGameTurn == 40:
			self.ww2MidwayNoFight()

		# build 32: Orde Wingate's Chindits. This runs at the end of turn 27, so they are there for turn 28, early March 1942
		if iGameTurn == 27:
			self.ww2ChinditsArrive()

		# build 32: Merrill's Marauders and the MARS Task Force. This runs at the end of turns 74 and 93, so they are
		# there for turn 75, late February 1944, and turn 94, early December 1944
		if iGameTurn == 74:
			self.ww2CBIArrive(0)
		elif iGameTurn == 93:
			self.ww2CBIArrive(1)

		# build 33: AI Japan's fighters at Munda are topped up to two every 5th turn while its Garrison holds the Fort
		if iGameTurn % 5 == 0 and gc.getGame().getScriptData().find("<WW2_MUNDA>") != -1:
			try:
				self.ww2MundaFighters()
			except:
				import traceback
				traceback.print_exc()

		# build 32: an Allied Garrison occupies the Fort on Manus. The first check, at the end of turn 74, puts it there
		# for turn 75, late February 1944
		if iGameTurn >= 74 and iGameTurn < 95:
			try:
				self.ww2ManusGarrison(iGameTurn)
			except:
				import traceback
				traceback.print_exc()

		# Black Cats (build 16): decided once, when the Guadalcanal quest ends
		if iGameTurn == 49:
			self.ww2BlackCats()



	# WWII in the Pacific+ (Tigranes, build 16): the Black Cats. On turn 49, when the Guadalcanal quest
	# ends, every PBY Catalina on the map gets the Radar promotion (+1 sight, also on its missions), and so
	# does every Catalina built later (onUnitBuilt), unless the quest was fought and Japan or Siam holds
	# Guadalcanal (87,34). If the quest never started, the Catalinas get it anyway. Build 35: if Japan holds
	# it, every Jake gets radar instead (ww2GiveJakeRadar in CvRandomEventInterface). The
	# result is kept in the game's script data, so it survives save and load. Looks at every unit once,
	# on that one turn only; nothing runs on other turns.
	def ww2NoteKidoButaiCarriers(self):
		'Build 30 (Midway quest, Tigran 21 Dec 2026): at game start, the unit ids of the six Kido Butai fleet carriers (IJN Akagi, Kaga, Soryu, Hiryu, Shokaku, Zuikaku) go into the game script data as <WW2_KB_CARRIERS:...>. Human or AI Japan. One pass over Japan\'s units, once.'
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_KB_CARRIERS:") != -1:
			return
		lIDs = []
		(loopUnit, iter) = gc.getPlayer(0).firstUnit(False)
		while loopUnit:
			if loopUnit.getNameKey() in WW2_KB_CARRIER_NAMES:
				lIDs.append(str(loopUnit.getID()))
			(loopUnit, iter) = gc.getPlayer(0).nextUnit(iter, False)
		gc.getGame().setScriptData(szData + "<WW2_KB_CARRIERS:%s>" % ",".join(lIDs))
		CvUtil.pyPrint("WW2: %d Kido Butai fleet carriers noted for the Midway quest" % len(lIDs))

	def ww2MidwayNoFight(self):
		'Build 30: end of turn 40, once: if no air attack hit Midway during the quest (turns 27-40), everyone is told there is no Midway reward.'
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_MIDWAY_FIGHT>") != -1 or szData.find("<WW2_MIDWAY_NO_FIGHT>") != -1:
			return
		gc.getGame().setScriptData(szData + "<WW2_MIDWAY_NO_FIGHT>")
		szText = localText.getText("TXT_KEY_WW2_MIDWAY_NO_FIGHT", ())
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			if gc.getPlayer(iPlayer).isAlive():
				CyInterface().addMessage(iPlayer, True, 20, szText, "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), 107, 70, True, True)
		CvUtil.pyPrint("WW2 turn 40: Midway quest: no fight at Midway, no reward")

	def ww2BlackCats(self):
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_BLACK_CATS>") != -1 or szData.find("<WW2_NO_BLACK_CATS>") != -1:
			return
		bQuest = szData.find("<WW2_GUADALCANAL_QUEST>") != -1
		pPlot = gc.getMap().plot(87, 34)
		bJapanHolds = pPlot.isCity() and pPlot.getPlotCity().getOwner() in WW2Vichy.japaneseSide()
		if bQuest and bJapanHolds:
			gc.getGame().setScriptData(szData + "<WW2_NO_BLACK_CATS>")
			import CvRandomEventInterface
			CvRandomEventInterface.ww2GiveJakeRadar()
			szText = localText.getText("TXT_KEY_WW2_JAKE_RADAR", ())
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				if gc.getPlayer(iPlayer).isAlive():
					CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), 87, 34, True, True)
			return
		gc.getGame().setScriptData(szData + "<WW2_BLACK_CATS>")
		iCatalina = gc.getInfoTypeForString("UNIT_RECON_PLANE")
		iRadar = gc.getInfoTypeForString("PROMOTION_RADAR")
		for iPlayer in range(gc.getMAX_PLAYERS()):
			pPlayer = gc.getPlayer(iPlayer)
			if not pPlayer.isAlive():
				continue
			(loopUnit, iter) = pPlayer.firstUnit(False)
			while (loopUnit):
				if loopUnit.getUnitType() == iCatalina:
					loopUnit.setHasPromotion(iRadar, True)
				(loopUnit, iter) = pPlayer.nextUnit(iter, False)
		# build 18: only claim the Allies held Guadalcanal when the quest was actually fought
		if bQuest:
			szText = localText.getText("TXT_KEY_WW2_BLACK_CATS", ())
		else:
			szText = localText.getText("TXT_KEY_WW2_BLACK_CATS_NO_QUEST", ())
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			if gc.getPlayer(iPlayer).isAlive():
				CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), 87, 34, True, True)

	# WWII in the Pacific+ (Tigranes, build 15): Indian independence, as in the last PBEM house rule.
	# These cities go to the computer's India (player 6), whoever holds them. Calcutta, Trincomalee,
	# Addu and Akyab stay. The land of each city (its 21 tiles that the old holder owned) becomes Indian.
	# Every foreign unit on Indian land moves to the nearest tile outside it, except the three levels
	# of Indian Infantry: those stay and join India's army. Runs once; it looks at the map once and
	# at up to 15 tiles around each unit it moves, so expect a short pause on that turn.
	def ww2IndianIndependence(self):
		iIndia = 6
		pIndia = gc.getPlayer(iIndia)
		if pIndia.isHuman():
			return
		lCities = [(6,70), (3,59), (6,54), (6,64), (9,55), (11,67), (12,60), (21,67), (22,53), (23,68)] # Delhi first
		lIndianInfantry = []
		for szType in ("UNIT_COLONIAL_INFANTRY", "UNIT_COLONIAL_INFANTRY_2", "UNIT_COLONIAL_INFANTRY_3", "UNIT_INDIAN_FAST_WORKER"): # Fast Workers: build 36
			iType = gc.getInfoTypeForString(szType)
			if iType >= 0:
				lIndianInfantry.append(iType)

		# 1. The cities and their land
		for (iX, iY) in lCities:
			pPlot = gc.getMap().plot(iX, iY)
			if not pPlot.isCity():
				continue
			pCity = pPlot.getPlotCity()
			iOld = pCity.getOwner()
			if iOld == iIndia:
				continue
			bCamp = WW2CityClaims.ww2HasCamp(pCity)
			pIndia.acquireCity(pCity, False, True)
			if bCamp and pPlot.isCity() and pPlot.getOwner() == iIndia: # build 36: its prisoners become Repats
				WW2CityClaims.ww2CloseCamp(pPlot)
			# build 36: the DLL hands over the old holder's culture and land with the city (CvPlayer::ww2InheritCulture)
		if pIndia.getNumCities() == 0:
			return

		# 1b. Forts and Radar Stations (build 18). They keep their tile whatever the culture, so the land
		# handover above left every one of them with its old holder (the build 17 autorun: Britain kept
		# all of them). A Fort or Radar Station of another nation now goes to India when an Indian city
		# is its nearest city, at most 5 tiles away and strictly nearer than any other nation's city. A
		# tie stays as it is (the Dhaka Fort, 2 tiles from both Calcutta and Imphal, stays British).
		# Done before the units move, so troops standing in those Forts leave India too. One pass over
		# the map; only Fort and Radar tiles do any work, against a list of city positions.
		lClaimTypes = [gc.getInfoTypeForString("IMPROVEMENT_FORT"), gc.getInfoTypeForString("IMPROVEMENT_RADAR_STATION")]
		lIndianXY = []
		lOtherXY = []
		for iPlayer in range(gc.getMAX_PLAYERS()):
			pPlayer = gc.getPlayer(iPlayer)
			if not pPlayer.isAlive():
				continue
			(pCity, iter) = pPlayer.firstCity(False)
			while pCity:
				if iPlayer == iIndia:
					lIndianXY.append((pCity.getX(), pCity.getY()))
				else:
					lOtherXY.append((pCity.getX(), pCity.getY()))
				(pCity, iter) = pPlayer.nextCity(iter, False)
		pMap = gc.getMap()
		for iPlot in range(pMap.numPlots()):
			pPlot = pMap.plotByIndex(iPlot)
			if pPlot.getImprovementType() not in lClaimTypes:
				continue
			iHolder = pPlot.getOwner()
			if iHolder < 0 or iHolder == iIndia or pPlot.isCity():
				continue
			iX = pPlot.getX()
			iY = pPlot.getY()
			iIndianDist = 99
			for (iCX, iCY) in lIndianXY:
				iIndianDist = min(iIndianDist, max(abs(iCX - iX), abs(iCY - iY)))
			if iIndianDist > 5:
				continue
			bNearer = True
			for (iCX, iCY) in lOtherXY:
				if max(abs(iCX - iX), abs(iCY - iY)) <= iIndianDist:
					bNearer = False
					break
			if bNearer:
				pPlot.setOwnerNoUnitCheck(iIndia)

		# India starts with Britain's techs (build 18). One pass over the tech list, once.
		pBritain = gc.getPlayer(2)
		if pBritain.isAlive():
			pBritishTeam = gc.getTeam(pBritain.getTeam())
			pIndianTeam = gc.getTeam(pIndia.getTeam())
			for iTech in range(gc.getNumTechInfos()):
				if pBritishTeam.isHasTech(iTech) and not pIndianTeam.isHasTech(iTech):
					pIndianTeam.setHasTech(iTech, True, iIndia, False, False)

		# India is on Democracy, Gandhi's favourite civic (build 22, Tigran: "Whatever it is the answer is yes just not Militarism for Ghandi").
		# The map starts India there too; this covers games that began from an older map or save.
		iGovOption = gc.getInfoTypeForString("CIVICOPTION_GOVERNMENT")
		iDemocracy = gc.getInfoTypeForString("CIVIC_UNIVERSAL_SUFFRAGE")
		if iGovOption >= 0 and iDemocracy >= 0 and pIndia.getCivics(iGovOption) != iDemocracy and pIndia.canDoCivics(iDemocracy):
			pIndia.setCivics(iGovOption, iDemocracy)

		# Delhi is the capital
		# build 36: and the only one, since India may already rule from CALCUTTA
		WW2Map1946.movePalace(iIndia)

		# 2. Foreign units on Indian land
		# build 37: Gurkha battalions of the 2nd, 6th, 7th and 10th Gurkha Rifles stay with their owner and leave India like any
		# foreign unit (1947 Tripartite Agreement: those four regiments went to the British Army, the others to the Indian Army)
		import CvRandomEventInterface
		lMove = []
		for iPlot in range(pMap.numPlots()):
			pPlot = pMap.plotByIndex(iPlot)
			if pPlot.getOwner() != iIndia:
				continue
			for i in range(pPlot.getNumUnits()):
				pUnit = pPlot.getUnit(i)
				if pUnit.getOwner() == iIndia or pUnit.isCargo():
					continue
				if pUnit.getUnitType() not in lIndianInfantry or CvRandomEventInterface.ww2GurkhaStaysBritish(pUnit):
					lMove.append(pUnit)
		iJoined = self.ww2IndianUnitsJoin(iIndia, lIndianInfantry)
		for pUnit in lMove:
			if pUnit.isNone() or pUnit.isDead():
				continue
			pTarget = self.ww2FindTileOutsideIndia(pUnit, iIndia)
			if pTarget is None:
				pUnit.kill(False, -1)
			else:
				pUnit.setXY(pTarget.getX(), pTarget.getY(), False, True, False)
				WW2AirRoom.note(pUnit) # build 36
		szText = localText.getText("TXT_KEY_WW2_INDIA_INDEPENDENCE", (iJoined, ))
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			if gc.getPlayer(iPlayer).isAlive():
				CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_REVOLTSTART", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WARNING_TEXT")), 6, 70, True, True)

	def ww2IndianUnitsJoin(self, iIndia, lTypes):
		'''Build 36 (Tigran, 29 Dec 2026): "make ANY Indian infantry units or fast worker unitchanging flag on Indian independence".
		Every one of them on the map joins India, whoever has it, aboard ships too. On India's land it stays where it is, from anywhere
		else it comes home to the nearest Indian city. A city that loses its last defender this way gets one infantry unit of its
		own nation, or a war that is still going on would find it empty. Returns how many joined.
		Build 37 (Tigran, 2 Jan 2027): the Gurkha battalions of the 1st, 3rd, 4th, 5th, 8th and 9th Gurkha Rifles join India with the
		rest; those of the 2nd, 6th, 7th and 10th stay where they are (1947 Tripartite Agreement).'''
		import CvRandomEventInterface
		pIndia = gc.getPlayer(iIndia)
		lHome = []
		(pCity, iter) = pIndia.firstCity(False)
		while pCity:
			lHome.append((pCity.getX(), pCity.getY()))
			(pCity, iter) = pIndia.nextCity(iter, False)
		if len(lHome) == 0:
			return 0
		lJoin = []
		for iPlayer in range(gc.getMAX_PLAYERS()):
			if iPlayer == iIndia or not gc.getPlayer(iPlayer).isAlive():
				continue
			(pUnit, iter) = gc.getPlayer(iPlayer).firstUnit(False)
			while pUnit:
				if pUnit.getUnitType() in lTypes and not pUnit.isDead() and not CvRandomEventInterface.ww2GurkhaStaysBritish(pUnit):
					lJoin.append(pUnit)
				(pUnit, iter) = gc.getPlayer(iPlayer).nextUnit(iter, False)
		lLeft = []
		iAbroad = 0
		for pUnit in lJoin:
			iX = pUnit.getX()
			iY = pUnit.getY()
			pPlot = pUnit.plot()
			if pUnit.isCargo():
				pUnit.setTransportUnit(None) # or convert would put India's unit aboard the foreign ship
			if pPlot.getOwner() != iIndia or pPlot.isWater():
				if pPlot.isCity() and (iX, iY) not in lLeft:
					lLeft.append((iX, iY))
				iBest = 9999
				for (iCX, iCY) in lHome:
					iDist = plotDistance(pUnit.getX(), pUnit.getY(), iCX, iCY)
					if iDist < iBest:
						iBest = iDist
						(iX, iY) = (iCX, iCY)
				iAbroad += 1
			pNewUnit = pIndia.initUnit(pUnit.getUnitType(), iX, iY, UnitAITypes(pUnit.getUnitAIType()), DirectionTypes.DIRECTION_SOUTH)
			pNewUnit.convert(pUnit)
		iRelief = 0
		for (iX, iY) in lLeft:
			pPlot = gc.getMap().plot(iX, iY)
			iOwner = pPlot.getOwner()
			bHeld = False
			for i in range(pPlot.getNumUnits()):
				pUnit = pPlot.getUnit(i)
				if (pUnit.getUnitType() not in lTypes or CvRandomEventInterface.ww2GurkhaStaysBritish(pUnit)) and not pUnit.isDead() and not pUnit.isCargo() and pUnit.getTeam() == pPlot.getTeam() and pUnit.getDomainType() == DomainTypes.DOMAIN_LAND and pUnit.canFight() and pUnit.canDefend(pPlot):
					bHeld = True
			iGuard = WW2CityClaims.ww2BestInfantry(iOwner)
			if not bHeld and iGuard >= 0:
				gc.getPlayer(iOwner).initUnit(iGuard, iX, iY, UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
				iRelief += 1
		CvUtil.pyPrint("WW2 turn %d: Indian independence: %d Indian Infantry and Fast Workers join India, %d of them from abroad; %d emptied cities got a new garrison" % (gc.getGame().getGameTurn(), len(lJoin), iAbroad, iRelief))
		return len(lJoin)

	def ww2FindTileOutsideIndia(self, pUnit, iIndia):
		iOwner = pUnit.getOwner()
		iTeam = pUnit.getTeam()
		iDomain = pUnit.getDomainType()
		iX = pUnit.getX()
		iY = pUnit.getY()
		pMap = gc.getMap()
		if iDomain == DomainTypes.DOMAIN_AIR:
			# nearest city of its own team outside India
			pBest = None
			iBest = 9999
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if not pPlayer.isAlive() or pPlayer.getTeam() != iTeam:
					continue
				(pCity, iter) = pPlayer.firstCity(False)
				while pCity:
					iDist = plotDistance(iX, iY, pCity.getX(), pCity.getY())
					if iDist < iBest:
						iBest = iDist
						pBest = pCity.plot()
					(pCity, iter) = pPlayer.nextCity(iter, False)
			return pBest
		# Build 18: a land unit goes to the nearest city of its own team outside India on the same
		# landmass (Calcutta for the British), so it can still fight or sail. In the build 17 autorun,
		# 42 British units from Delhi were left on one empty tile in a strip of unclaimed land west of
		# Indore. No such city: the nearest free tile outside India, as before.
		if iDomain == DomainTypes.DOMAIN_LAND:
			iArea = pUnit.plot().getArea()
			pBest = None
			iBest = 9999
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if not pPlayer.isAlive() or pPlayer.getTeam() != iTeam:
					continue
				(pCity, iter) = pPlayer.firstCity(False)
				while pCity:
					if pCity.getOwner() != iIndia and pCity.plot().getArea() == iArea:
						iDist = plotDistance(iX, iY, pCity.getX(), pCity.getY())
						if iDist < iBest:
							iBest = iDist
							pBest = pCity.plot()
					(pCity, iter) = pPlayer.nextCity(iter, False)
			if pBest is not None:
				return pBest
		for iRange in range(1, 16):
			for iDX in range(-iRange, iRange + 1):
				for iDY in range(-iRange, iRange + 1):
					if max(abs(iDX), abs(iDY)) != iRange:
						continue
					pPlot = pMap.plot(iX + iDX, iY + iDY)
					if pPlot is None or pPlot.isNone() or pPlot.getOwner() == iIndia:
						continue
					if iDomain == DomainTypes.DOMAIN_SEA:
						if not pPlot.isWater() and not (pPlot.isCity() and pPlot.getTeam() == iTeam and pPlot.getPlotCity().isCoastal(10)):
							continue
					else:
						if pPlot.isWater() or pPlot.isImpassable() or pPlot.isPeak():
							continue
						if pPlot.isCity() and pPlot.getTeam() != iTeam:
							continue
					if pPlot.isVisibleEnemyUnit(iOwner):
						continue
					return pPlot
		return None

	def onGameUpdate(self, argsList):
		'Called many times a second while the game runs'
		self.parent.onGameUpdate(self, argsList)

		# build 35 (Run Autorun.cmd choice 2): the seat moved in onGameStart; now that the game screen is up, the person sees
		# their own nation (setActivePlayer without the hot-seat hand-over). Once
		if getattr(self, "iWW2SeatPending", -1) >= 0:
			iSeat = self.iWW2SeatPending
			self.iWW2SeatPending = -1
			gc.getGame().setActivePlayer(iSeat, False)
			pCapital = gc.getPlayer(iSeat).getCapitalCity()
			if pCapital is not None and not pCapital.isNone():
				CyCamera().JustLookAtPlot(pCapital.plot())
			CvUtil.pyPrint("WW2: new game, the view is now %s's" % gc.getPlayer(iSeat).getCivilizationDescription(0))

		# autorun.txt "load=": this throwaway game only exists to load the save (see WW2_AUTORUN_REQUEST).
		# Until the save has loaded (onLoadGame), nothing else runs here, so the turns line is kept for it.
		if self.bAutorunLeaving:
			return
		if self.szAutorunLoad:
			# build 29 (Tigran, 16 Dec 2026): the throwaway game's "Finishing" loading box stayed on the map
			# over the loaded save, both when the save was asked for on the first update and 5 seconds later.
			# The box closes when the person's first turn begins, so wait for that (and 2 seconds more);
			# after 60 seconds the save is loaded anyway.
			import time
			fNow = time.time()
			if self.fAutorunLoadAt == 0.0:
				self.fAutorunLoadAt = fNow + 60.0
			iActive = gc.getGame().getActivePlayer()
			if iActive >= 0 and gc.getPlayer(iActive).isTurnActive() and self.fAutorunLoadAt > fNow + 2.0:
				self.fAutorunLoadAt = fNow + 2.0
			if fNow < self.fAutorunLoadAt:
				return
			szLoad = self.szAutorunLoad
			self.szAutorunLoad = ""
			self.bAutorunLeaving = True
			self.ww2AutorunLoadSave(szLoad)
			return

		# *Tigranes (build 14): once, on the first update after a load, put back any radar signs
		# the load came back without (see restoreRadarSigns).
		if not self.bRadarSignsChecked:
			self.bRadarSignsChecked = True
			restoreRadarSigns()

		# autorun.txt (see WW2_AUTORUN_REQUEST): once per start or load, when a person's turn is up,
		# which is when Ctrl+A would be pressed
		if not self.bAutorunChecked:
			iActive = gc.getGame().getActivePlayer()
			if iActive >= 0 and gc.getPlayer(iActive).isTurnActive():
				self.bAutorunChecked = True
				self.ww2CheckAutorun()

		WW2CivilWarWait.update(self) # build 36: "Play Chinese Civil War Instead"

		# autorun final save (see WW2_AUTORUN_SAVE_ASK): a save that is due is made here, between frames
		if self.szAutorunSaveFile:
			self.ww2AutorunSaveUpdate()

		# build 26 patch: autorun.txt "test=": the test plays its moves first, a frame at a time, then the
		# autoplay starts. Nothing else runs here meanwhile.
		if self.ww2Test != None:
			try:
				bOver = self.ww2Test.update()
			except:
				import traceback
				traceback.print_exc()
				CvUtil.pyPrint("WW2 midget test: stopped by a Python error (see PythonErr.log)")
				bOver = True
			if bOver:
				pTest = self.ww2Test
				self.ww2Test = None
				tAfter = self.tWW2AutorunAfterTest
				self.tWW2AutorunAfterTest = None
				if tAfter != None:
					self.ww2AutorunBegin(tAfter[0], tAfter[1], tAfter[2], tAfter[3])
					try:
						pTest.afterAutoplayStarts()
					except:
						import traceback
						traceback.print_exc()
						CvUtil.pyPrint("WW2 midget test: stopped by a Python error (see PythonErr.log)")
			return

		self.ww2SelectFirstUnit()

	def ww2SelectFirstUnit(self):
		'The unit a person starts the scenario with: a Kido Butai plane for Japan, MacArthur for America (build 32). On turn 22, once for each nation per game start or load, so a reloaded first turn, a hotseat seat and a PBEM player all get it.'
		# scenario start, early December 1941. Each player on a shared computer has the active seat in turn
		if gc.getGame().getGameTurn() != 22:
			return
		iPlayer = gc.getGame().getActivePlayer()
		if iPlayer not in (0, 1) or iPlayer in self.lFirstUnitDone:
			return
		if not gc.getPlayer(iPlayer).isHuman() or not gc.getPlayer(iPlayer).isTurnActive():
			return
		self.lFirstUnitDone.append(iPlayer)

		if iPlayer == 1:
			# build 32 (Tigran, 23 Dec 2026): "if humans starts a game as America he will always see first unit active as MaCArthur"
			self.ww2SelectMacArthur(True)
			return

		# *Tigranes: a human Japan starts the scenario with a Kido Butai plane
		# selected and the camera on the carriers, instead of a tank in Malaya.
		pPlot = CyMap().plot(124, 70) # build 32: one tile closer, for the Val's range 7
		for szType in ("UNIT_KATE", "UNIT_D3A1_VAL", "UNIT_A6M2_ZERO"):
			iType = gc.getInfoTypeForString(szType)
			for i in range(pPlot.getNumUnits()):
				pUnit = pPlot.getUnit(i)
				if pUnit.getOwner() == 0 and pUnit.getUnitType() == iType and pUnit.canMove():
					CyInterface().selectUnit(pUnit, True, False, False)
					CyCamera().JustLookAtPlot(pPlot)
					return

	def ww2SelectMacArthur(self, bCamera):
		'Build 32: selects MacArthur for the person playing America, on turn 22 while he can still move. Called again when an opening event closes (CvRandomEventInterface), which may have given the selection to another unit.'
		if gc.getGame().getActivePlayer() != 1 or gc.getGame().getGameTurn() != 22:
			return
		pUS = gc.getPlayer(1)
		if not pUS.isHuman() or not pUS.isTurnActive():
			return
		iMac = gc.getInfoTypeForString("UNIT_MACARTHUR")
		(pUnit, iter) = pUS.firstUnit(False)
		while pUnit:
			if pUnit.getUnitType() == iMac:
				if pUnit.canMove():
					CyInterface().selectUnit(pUnit, True, False, False)
					if bCamera:
						CyCamera().JustLookAtPlot(pUnit.plot())
				return
			(pUnit, iter) = pUS.nextUnit(iter, False)


	# WWII in the Pacific+ (Tigranes, build 16): Ctrl+A autoplay, for testing. With cheat mode on, Ctrl+A
	# opens a popup with the current turn: type a turn (60) or a count (+10). Every nation a person plays
	# goes to the AI until that turn starts, then comes back with a message (CvGame::setWW2AutoPlayTurn).
	# While it runs, Ctrl+A or Pause stops it at the end of the turn being played. Loading a game stops it.
	def onKbdEvent(self, argsList):
		'keypress handler - return 1 if the event was consumed'
		eventType, key, mx, my, px, py = argsList
		if eventType == self.EventKeyDown:
			theKey = int(key)
			bRunning = gc.getGame().getWW2AutoPlayTurn() > 0
			if theKey == int(InputTypes.KB_A) and self.bCtrl and not self.bAlt and not self.bShift:
				if bRunning:
					self.ww2StopAutoPlay("Ctrl+A")
					return 1
				if getattr(self, "bAllowCheats", True):
					self.beginEvent(WW2_AUTOPLAY_EVENT)
					return 1
			# build 35 (Tigran, 28 Dec 2026: "Leoreth has Ctrl C debug tool that allows one to take control of any civ from drop down menu"):
			# Ctrl+C, cheat mode, single player, not during the Ctrl+A autoplay
			if theKey == int(InputTypes.KB_C) and self.bCtrl and not self.bAlt and not self.bShift:
				if getattr(self, "bAllowCheats", False) and not gc.getGame().isGameMultiPlayer() and not bRunning:
					self.beginEvent(WW2_CIV_SWITCH_EVENT)
				else:
					CyInterface().addImmediateMessage(localText.getText("TXT_KEY_WW2_CIV_SWITCH_NOT_HERE", ()), "")
				return 1
			iPause = getattr(InputTypes, "KB_PAUSE", None)
			if bRunning and iPause != None and theKey == int(iPause):
				self.ww2StopAutoPlay("Pause")
				return 1
			if WW2CivilWarWait.isKeyBlocked(theKey, self.bCtrl): # build 36
				return 1
		return self.parent.onKbdEvent(self, argsList)

	def onMouseEvent(self, argsList):
		'mouse handler - returns 1 if the event was consumed'
		if WW2CivilWarWait.bWaiting: # build 36: no orders while the computer plays until V-J Day
			return 1
		return self.parent.onMouseEvent(self, argsList)

	def ww2CivSwitchBegin(self, argsList):
		'Build 35, Ctrl+C (after Leoreth\'s civ switch in Dawn of Civilization, Shortcuts.py): a list of the living nations; the one picked becomes the person\'s.'
		popup = PyPopup.PyPopup(WW2_CIV_SWITCH_EVENT, EventContextTypes.EVENTCONTEXT_SELF)
		popup.setHeaderString(localText.getText("TXT_KEY_WW2_CIV_SWITCH_TITLE", ()))
		popup.setBodyString(localText.getText("TXT_KEY_WW2_CIV_SWITCH_BODY", ()))
		popup.createPullDown(0)
		iActive = gc.getGame().getActivePlayer()
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			pPlayer = gc.getPlayer(iPlayer)
			if iPlayer != iActive and pPlayer.isAlive() and not pPlayer.isBarbarian() and pPlayer.getNumCities() > 0:
				popup.addPullDownString(pPlayer.getCivilizationShortDescription(0), iPlayer, 0)
		popup.launch()

	def ww2CivSwitchApply(self, playerID, userData, popupReturn):
		'The person\'s nation goes to the AI and the picked one becomes theirs (CvGame::setWW2HumanSeat swaps the seat, difficulty and net id). Turns are played in order, so the AI finishes the old nation\'s turn and plays every nation between, and the game stops at the new nation\'s turn: this turn if it comes later in the order, else the next one. Nothing loops: no autoplay counter is used, the game simply waits at the first turn of a human nation.'
		iNew = popupReturn.getSelectedPullDownValue(0)
		iOld = gc.getGame().getActivePlayer()
		if iNew < 0 or iNew == iOld or gc.getGame().isGameMultiPlayer():
			return
		if not gc.getGame().setWW2HumanSeat(iNew):
			CyInterface().addImmediateMessage(localText.getText("TXT_KEY_WW2_CIV_SWITCH_FAILED", ()), "")
			return
		gc.getGame().setActivePlayer(iNew, False)
		CvUtil.pyPrint("WW2: Ctrl+C, the person now plays %s (player %d) instead of player %d" % (gc.getPlayer(iNew).getCivilizationDescription(0), iNew, iOld))
		CyInterface().addImmediateMessage(localText.getText("TXT_KEY_WW2_CIV_SWITCH_DONE", (gc.getPlayer(iNew).getCivilizationShortDescription(0), )), "")

	def ww2StopAutoPlay(self, szKey):
		iNext = gc.getGame().getGameTurn() + 1
		if gc.getGame().getWW2AutoPlayTurn() > iNext:
			gc.getGame().setWW2AutoPlayTurn(iNext)
		WW2CivilWarWait.stopped(szKey)
		CyInterface().addImmediateMessage(localText.getText("TXT_KEY_WW2_AUTOPLAY_STOPPING", ()), "")

	def ww2AutoPlayBegin(self, argsList):
		popup = PyPopup.PyPopup(WW2_AUTOPLAY_EVENT, EventContextTypes.EVENTCONTEXT_SELF)
		popup.setHeaderString(localText.getText("TXT_KEY_WW2_AUTOPLAY_TITLE", ()))
		popup.setBodyString(localText.getText("TXT_KEY_WW2_AUTOPLAY_BODY", (gc.getGame().getGameTurn(), )))
		popup.createEditBox("+10")
		popup.setEditBoxMaxCharCount(5)
		popup.launch()

	def ww2AutoPlayApply(self, playerID, userData, popupReturn):
		szText = str(popupReturn.getEditBoxString(0)).strip()
		iTurn = gc.getGame().getGameTurn()
		try:
			if szText.startswith("+"):
				iTarget = iTurn + int(szText[1:])
			else:
				iTarget = int(szText)
		except:
			return
		if iTarget <= iTurn:
			return
		self.ww2StartAutoPlay(iTarget)

	def ww2StartAutoPlay(self, iTarget):
		'Starts the Ctrl+A autoplay until iTarget; returns the target the DLL accepted, 0 if none (no cheat mode).'
		iTurn = gc.getGame().getGameTurn()
		bJapanWasHuman = gc.getPlayer(0).isHuman() # build 19
		gc.getGame().setWW2AutoPlayTurn(iTarget)
		iSet = gc.getGame().getWW2AutoPlayTurn()
		if iSet > 0:
			CyInterface().addImmediateMessage(localText.getText("TXT_KEY_WW2_AUTOPLAY_STARTED", (iSet, )), "")
			# build 19: the AI Japan opening (Pearl Harbor, the first landings, Rabaul on turn 22) used to run
			# only when Japan was AI at game start. If autoplay takes over a human Japan before turn 23,
			# run it now, once. The turn-22 follow-up checks isHuman() itself, so autoplay covers it.
			if bJapanWasHuman and not gc.getPlayer(0).isHuman() and iTurn < 23 and not self.ww2JapanOpeningDone():
				self.ww2JapanOpening()
				self.doAIWarPlans(0)
		else:
			CyInterface().addImmediateMessage(localText.getText("TXT_KEY_WW2_AUTOPLAY_NEEDS_CHEATS", ()), "")
		return iSet

	def ww2AutorunLoadSave(self, szLoad):
		'Takes the load line out of autorun.txt, so the loaded game does not load again, and loads szLoad.'
		szFolder, szText = ww2AutorunReadRequest()
		if szFolder == None:
			return
		if not os.path.isfile(szLoad):
			ww2AutorunWriteStatus(szFolder, "failed save not found: " + szLoad)
			return
		lKeep = []
		for szLine in szText.splitlines():
			if not szLine.strip().lower().startswith("load="):
				lKeep.append(szLine)
		try:
			f = open(os.path.join(szFolder, WW2_AUTORUN_REQUEST), "w")
			try:
				f.write("\n".join(lKeep) + "\n")
			finally:
				f.close()
		except:
			ww2AutorunWriteStatus(szFolder, "failed could not rewrite " + WW2_AUTORUN_REQUEST)
			return
		ww2AutorunWriteStatus(szFolder, "loading " + szLoad)
		try:
			# (save file, False): as the Afterworld mod calls it for a plain exit to the menu
			CyInterface().exitingToMainMenu(szLoad, False)
		except:
			import traceback
			traceback.print_exc()
			ww2AutorunWriteStatus(szFolder, "failed the save could not be loaded (see PythonErr.log)")

	def ww2CheckAutorun(self):
		'Starts autoplay from autorun.txt in the mod folder, if it is there (see WW2_AUTORUN_REQUEST).'
		szFolder = None
		for szCandidate in ww2AutorunFolders():
			if os.path.isfile(os.path.join(szCandidate, WW2_AUTORUN_REQUEST)):
				szFolder = szCandidate
				break
		if szFolder == None:
			return
		szPath = os.path.join(szFolder, WW2_AUTORUN_REQUEST)
		szText = ""
		try:
			f = open(szPath, "r")
			try:
				szText = f.read()
			finally:
				f.close()
		except:
			pass
		try:
			os.remove(szPath)
		except:
			ww2AutorunWriteStatus(szFolder, "failed could not delete " + WW2_AUTORUN_REQUEST)
			return

		iTurn = gc.getGame().getGameTurn()

		# build 29 (Open-Save.ps1, double-clicking a save): "play=1" only loads the save for the person to play,
		# no autoplay
		for szLine in szText.splitlines():
			if szLine.strip().lower().startswith("play="):
				iActive = gc.getGame().getActivePlayer()
				ww2AutorunWriteStatus(szFolder, "playing %d as %s" % (iTurn, gc.getPlayer(iActive).getCivilizationDescription(0)))
				# build 35: a seat moved at game start (seat=) leaves the camera on Japan; look at the person's capital
				pCapital = gc.getPlayer(iActive).getCapitalCity()
				if iActive != 0 and pCapital is not None and not pCapital.isNone():
					CyCamera().JustLookAtPlot(pCapital.plot())
				return

		# build 26 (-StartSave): the seed went in at game start (onGameStart) and the game has saved the first
		# turn by itself (AutoSave_Initial); the launcher copies that save and closes the game. No autoplay.
		bStartSave, iSeed = ww2AutorunStartSave(szText)
		if bStartSave:
			szSeed = ""
			if iSeed >= 0:
				szSeed = " seed %d" % iSeed
			szCiv = gc.getPlayer(gc.getGame().getActivePlayer()).getCivilizationDescription(0)
			CvUtil.pyPrint("WW2 autorun: start save, turn %d as %s%s" % (iTurn, szCiv, szSeed))
			ww2AutorunWriteStatus(szFolder, "saved %d as %s%s" % (iTurn, szCiv, szSeed))
			return

		self.ww2AutorunSaveReset()
		self.szAutorunSaveNext = ww2AutorunFinalLine(szText) # kept until the autoplay has started

		iTarget = 0
		iSeed = -1
		szTest = ""
		self.bWW2AutorunLight = False # build 29: light=1 (-Light): a light autorun, speed-ups allowed (Soviet sleep)
		self.bAutorunStopFuture = False # build 30: stop=futuretech (-StopAtFutureTech): end on the first Future Tech
		self.bAutorunPastVictory = False # build 36: pastvictory=1 (-PastVictory): play on after an Allied win
		self.szAutorunVJFile = ww2AutorunVJLine(szText)
		for szLine in szText.splitlines():
			szLine = szLine.strip().lower().replace(" ", "")
			if szLine == "light=1":
				self.bWW2AutorunLight = True
				continue
			if szLine == "japanrefuses=1": # build 32 (-JapanRefuses): the AI Japan always refuses to surrender
				WW2Surrender.bAIMustRefuse = True
				CvUtil.pyPrint("WW2 autorun: Japan will refuse to surrender (-JapanRefuses)")
				continue
			if szLine == "americarefuses=1": # build 34 (-AmericaRefuses): the AI America never sues for peace
				WW2Peace.bAIMustRefuse = True
				CvUtil.pyPrint("WW2 autorun: America will refuse to sue for peace (-AmericaRefuses)")
				continue
			if szLine == "pastvictory=1":
				self.bAutorunPastVictory = True
				continue
			if szLine == "stop=futuretech":
				self.bAutorunStopFuture = True
				continue
			if szLine.startswith("test="): # build 26 patch: a test to run before the autoplay (-Test)
				szTest = szLine[5:]
				continue
			try:
				if szLine.startswith("turns="):
					iTarget = iTurn + int(szLine[6:])
				elif szLine.startswith("turn="):
					iTarget = int(szLine[5:])
				elif szLine.startswith("seed="):
					iSeed = int(szLine[5:])
			except:
				if not szLine.startswith("seed="):
					iTarget = 0
		if iTarget <= iTurn:
			ww2AutorunWriteStatus(szFolder, "failed no turn after %d in %s: %s" % (iTurn, WW2_AUTORUN_REQUEST, szText.strip()))
			return

		# seed=N: a save holds the state of the game's random numbers, so every run from one save would
		# play out the same; a new seed for the game's (combat, AI) and map random numbers gives a new war,
		# and the same seed again repeats a run
		szSeed = ""
		if iSeed >= 0:
			gc.getGame().getSorenRand().init(iSeed)
			gc.getGame().getMapRand().init(iSeed)
			szSeed = " seed %d" % iSeed

		# build 26 patch: -Test midget runs the Ko-hyoteki test (WW2MidgetTest.py) first, in the person's
		# seat, and the autoplay starts once it is over (onGameUpdate)
		if szTest == "midget":
			ww2AutorunWriteStatus(szFolder, "testing midget")
			self.ww2Test = WW2MidgetTest.MidgetTest()
			self.tWW2AutorunAfterTest = (szFolder, iTurn, iTarget, szSeed)
			try:
				self.ww2Test.start()
			except:
				import traceback
				traceback.print_exc()
				CvUtil.pyPrint("WW2 midget test: stopped by a Python error (see PythonErr.log)")
				self.ww2Test.bDone = True
			return
		elif szTest:
			CvUtil.pyPrint("WW2 test: unknown test %s, ignored" % szTest)

		self.ww2AutorunBegin(szFolder, iTurn, iTarget, szSeed)

	def ww2AutorunBegin(self, szFolder, iTurn, iTarget, szSeed):
		'Starts the autoplay that autorun.txt asked for (split out of ww2CheckAutorun in the build 26 patch, so a test can run first).'
		iSet = self.ww2StartAutoPlay(iTarget)
		if iSet <= 0:
			ww2AutorunWriteStatus(szFolder, "failed autoplay did not start (cheat mode off? set CheatCode = chipotle in CivilizationIV.ini)")
			return
		self.szAutorunFolder = szFolder
		self.iAutorunTarget = iSet
		# build 29: only a light autorun (-Light) may play faster than the real game: WW2_AUTORUN_ACTIVE lets the DLL
		# use its speed-ups (Soviet sleep, WW2_AUTORUN_SOVIET_SLEEP). Normal autoruns and human games play unchanged.
		if getattr(self, "bWW2AutorunLight", False):
			gc.setDefineINT("WW2_AUTORUN_ACTIVE", 1)
			CvUtil.pyPrint("WW2 autorun: light autorun, speed-ups on (Soviet sleep)")
		self.ww2AutorunSetPastVictory(self.bAutorunPastVictory)
		# autorun final save: from now on the run is saved however it ends
		if self.szAutorunSaveNext:
			self.szAutorunSaveFile = self.szAutorunSaveNext
			self.szAutorunSaveFolder = szFolder
			self.iAutorunSaveFrom = iTurn
			self.iAutorunSaveTurnSeen = iTurn
			self.szAutorunSaveNext = ""
		# the nation in the person's seat, which the autoplay plays too (the launcher reads only the turns)
		ww2AutorunWriteStatus(szFolder, "started %d %d as %s%s" % (iTurn, iSet,
			gc.getPlayer(gc.getGame().getActivePlayer()).getCivilizationDescription(0), szSeed))

	def onCombatResult(self, argsList):
		'Combat result. Build 26 patch: while the midget test runs, its fights are logged.'
		self.parent.onCombatResult(self, argsList)
		if self.ww2Test != None:
			try:
				WW2MidgetTest.onCombatResult(argsList)
			except:
				pass

	def onNukeExplosion(self, argsList):
		'Build 32 (Tigran: "Mashroom is sideways, not vertical"): the mushroom cloud of an atomic bomb. As a part of the falling bomb it leaned the way the bomb flew; started here, on the tile itself, it stands upright whatever side the plane came from. Looks only.'
		pPlot, pNukeUnit = argsList
		self.parent.onNukeExplosion(self, argsList)
		if pNukeUnit and not pNukeUnit.isNone() and pPlot.isVisible(gc.getGame().getActiveTeam(), False):
			iEffect = gc.getInfoTypeForString("EFFECT_ICBM_NUCLEAR_EXPLOSION")
			if iEffect != -1:
				CyEngine().triggerEffect(iEffect, pPlot.getPoint())

	def onUnitKilled(self, argsList):
		'Unit killed by another player. Build 30: a Hilfskreuzer that is sunk comes back once.'
		# build 30 fix: this used to hang on onUnitLost, but BtS sends unitLost only with USE_ON_UNIT_LOST_CALLBACK = 1
		# (it is 0 in PythonCallbackDefines.xml), so Komet never came back. unitKilled always fires, once, when an
		# enemy sinks a unit (battle, bombard, air strike, mine); a disbanded unit or one lost with its nation has no
		# killer and does not fire it.
		self.parent.onUnitKilled(self, argsList)
		try:
			self.ww2HilfskreuzerReturn(argsList[0])
		except:
			print "PY:WW2 Hilfskreuzer return failed"
		WW2Yamamoto.killed(argsList[0], argsList[1]) # build 32: Yamamoto's flagship sunk
		try:
			WW2Vichy.shipKilled(argsList[0], argsList[1]) # build 36: who sank Richelieu
		except:
			print "PY:WW2 French ship report failed"

	def onUnitMove(self, argsList):
		'Build 35 easter egg (Tigran, 28 Dec 2026, "every game must have an easter egg"): the first unit to set foot on Nauru finds the Flying Pig, once a game.'
		self.parent.onUnitMove(self, argsList)
		pPlot = argsList[0]
		if argsList[1].getUnitType() == self.ww2PigType():
			try:
				self.ww2PigFoodAt(argsList[1]) # build 35: the Pigs tile's +1 food comes and goes with the pig
			except:
				print "PY:WW2 Flying Pig food failed"
		if pPlot.getX() != tNauru[0] or pPlot.getY() != tNauru[1]:
			return # every move of every unit comes here: three compares and out
		try:
			self.ww2FlyingPig(pPlot, argsList[1])
		except:
			print "PY:WW2 Flying Pig failed"

	def ww2FlyingPig(self, pPlot, pUnit):
		'The Flying Pig (UNIT_FLYING_PIG: hidden from the Civilopedia, never built) joins the finder on Nauru. The game script data mark makes it once a game. No AI code points at Nauru, so the AI only finds it by chance.'
		if pUnit.isNone() or pUnit.getDomainType() != DomainTypes.DOMAIN_LAND:
			return
		iOwner = pUnit.getOwner()
		if iOwner < 0 or gc.getPlayer(iOwner).isBarbarian():
			return
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_FLYING_PIG>") != -1:
			return
		iPig = gc.getInfoTypeForString("UNIT_FLYING_PIG")
		if iPig < 0:
			return
		gc.getGame().setScriptData(szData + "<WW2_FLYING_PIG>") # first, so the pig's own arrival here does not count
		pPig = gc.getPlayer(iOwner).initUnit(iPig, pPlot.getX(), pPlot.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.DIRECTION_SOUTH)
		szText = localText.getText("TXT_KEY_WW2_FLYING_PIG_FOUND", (pUnit.getName(),))
		CyInterface().addMessage(iOwner, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, gc.getUnitInfo(iPig).getButton(), ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), pPlot.getX(), pPlot.getY(), True, True)
		print "PY:WW2 Flying Pig found on Nauru by player %d (unit type %d) on turn %d" % (iOwner, pUnit.getUnitType(), gc.getGame().getGameTurn())

	def onUnitCreated(self, argsList):
		'Build 35: the Flying Pig is the only unit of its type; its owner and id are kept in the game script data (it changes hands by capture, which makes a new unit).'
		self.parent.onUnitCreated(self, argsList)
		pUnit = argsList[0]
		WW2AirRoom.note(pUnit) # build 36
		if pUnit.getUnitType() == self.ww2PigType():
			self.ww2SetTag("<WW2_PIG=", "%d,%d" % (pUnit.getOwner(), pUnit.getID()))

	def ww2SetTag(self, szStart, szValue):
		'Replaces <...=value> (or adds it) in the game script data; an empty value removes it.'
		szData = gc.getGame().getScriptData(); i = szData.find(szStart)
		if i != -1:
			szData = szData[:i] + szData[szData.find(">", i) + 1:]
		if szValue:
			szData = szData + szStart + szValue + ">"
		gc.getGame().setScriptData(szData)

	def ww2GetTag(self, szStart):
		'The (int, int) of <...=a,b> in the game script data, or None.'
		szData = gc.getGame().getScriptData(); i = szData.find(szStart)
		if i == -1:
			return None
		l = szData[i + len(szStart):szData.find(">", i)].split(",")
		return (int(l[0]), int(l[1]))

	def ww2PigUnit(self):
		'The Flying Pig (a CyUnit) and its owner, or (None, -1) when nobody has it.'
		tPig = self.ww2GetTag("<WW2_PIG=")
		if tPig is None:
			return (None, -1)
		pPig = gc.getPlayer(tPig[0]).getUnit(tPig[1])
		if pPig is None or pPig.isNone() or pPig.isDead() or pPig.getUnitType() != gc.getInfoTypeForString("UNIT_FLYING_PIG"):
			return (None, -1)
		return (pPig, tPig[0])

	def ww2PigType(self):
		'UNIT_FLYING_PIG, looked up once.'
		if getattr(self, "iWW2PigType", None) is None:
			self.iWW2PigType = gc.getInfoTypeForString("UNIT_FLYING_PIG")
		return self.iWW2PigType

	def ww2PigFoodAt(self, pPig):
		'Build 35 (Tigran, 28 Dec 2026: "the moment flying pig joins Pig resource the tile should grant one extra 1 food, with or without pasture, flat"): a land tile with Pigs under the Flying Pig gives 1 more food (CyGame.setPlotExtraYield adds), from the moment it arrives (onUnitMove) until it leaves. The tile is kept in <WW2_PIG_FOOD=x,y>. pPig None: the pig is gone, the food too.'
		tFood = self.ww2GetTag("<WW2_PIG_FOOD=")
		tNew = None
		if pPig is not None and not pPig.isCargo():
			pPlot = pPig.plot()
			if not pPlot.isWater() and pPlot.getBonusType(-1) == gc.getInfoTypeForString("BONUS_PIG"):
				tNew = (pPlot.getX(), pPlot.getY())
		if tNew == tFood:
			return
		if tFood is not None:
			gc.getGame().setPlotExtraYield(tFood[0], tFood[1], YieldTypes.YIELD_FOOD, -1)
			print "PY:WW2 Flying Pig food taken off %d,%d" % tFood
		if tNew is not None:
			gc.getGame().setPlotExtraYield(tNew[0], tNew[1], YieldTypes.YIELD_FOOD, 1)
			self.ww2SetTag("<WW2_PIG_FOOD=", "%d,%d" % tNew)
			print "PY:WW2 Flying Pig food: +1 on %d,%d for player %d" % (tNew[0], tNew[1], pPig.getOwner())
		else:
			self.ww2SetTag("<WW2_PIG_FOOD=", "")

	def ww2PigFood(self, iPlayer):
		'Build 35: a check at each turn end, for a pig that boarded a ship, was disbanded or died: the food follows the pig as it is now.'
		(pPig, iOwner) = self.ww2PigUnit()
		if pPig is None and self.ww2GetTag("<WW2_PIG_FOOD=") is None:
			return
		self.ww2PigFoodAt(pPig)

	def ww2PigAI(self, iPlayer):
		'Build 35: a computer nation sends the Flying Pig to the nearest Pigs tile of its own on the same landmass (a worked one first) and keeps it there; with none it leaves the pig to the normal AI. One look over its cities\' tiles a turn, for one unit in the whole game.'
		(pPig, iOwner) = self.ww2PigUnit()
		if pPig is None or iOwner != iPlayer or gc.getPlayer(iPlayer).isHuman() or pPig.isCargo():
			return
		pPlayer = gc.getPlayer(iPlayer); pHere = pPig.plot(); iPigBonus = gc.getInfoTypeForString("BONUS_PIG")
		pBest = None; iBest = 999999
		(pCity, iter) = pPlayer.firstCity(False)
		while pCity:
			for i in range(21):
				pPlot = pCity.getCityIndexPlot(i)
				if pPlot is None or pPlot.isNone() or pPlot.getBonusType(-1) != iPigBonus or pPlot.isWater():
					continue
				if pPlot.getOwner() != iPlayer or pPlot.getArea() != pHere.getArea():
					continue
				iValue = plotDistance(pHere.getX(), pHere.getY(), pPlot.getX(), pPlot.getY())
				if not pPlot.isBeingWorked():
					iValue += 100
				if iValue < iBest:
					pBest = pPlot; iBest = iValue
			(pCity, iter) = pPlayer.nextCity(iter, False)
		if pBest is None:
			return
		if pBest.getX() == pHere.getX() and pBest.getY() == pHere.getY():
			pPig.getGroup().pushMission(MissionTypes.MISSION_SKIP, -1, -1, 0, False, False, MissionAITypes.NO_MISSIONAI, pHere, pPig)
		else:
			pPig.getGroup().pushMission(MissionTypes.MISSION_MOVE_TO, pBest.getX(), pBest.getY(), 0, False, False, MissionAITypes.NO_MISSIONAI, pBest, pPig)

	def ww2HilfskreuzerCorner(self, iTeam):
		'The lower-left corner tile, or the nearest open water within 3 tiles that holds no other team unit; None if none.'
		pMap = CyMap()
		for iRange in range(4):
			for iX in range(iRange + 1):
				for iY in range(iRange + 1):
					if max(iX, iY) != iRange:
						continue
					pPlot = pMap.plot(iX, iY)
					if pPlot.isNone() or not pPlot.isWater() or pPlot.isCity():
						continue
					bClear = True
					for i in range(pPlot.getNumUnits()):
						if pPlot.getUnit(i).getTeam() != iTeam:
							bClear = False
							break
					if bClear:
						return pPlot
		return None

	def ww2HilfskreuzerReturn(self, pUnit):
		'Build 30, changed in build 36 (Tigran, 1 Jan 2027): a sunk Hilfskreuzer (UNIT_GERMAN_TRANSPORT) of a computer player comes back once, with the same name, at half health and 5 XP, in Tokyo, or in the lower-left corner of the map (the Indian Ocean) if its owner does not hold Tokyo. A human player gets no second life.'
		iType = gc.getInfoTypeForString("UNIT_GERMAN_TRANSPORT")
		if iType < 0 or pUnit.isNone() or pUnit.getUnitType() != iType:
			return
		# only a ship sunk by an enemy (onUnitKilled); not one disbanded or removed with its nation
		# one return only: the returned ship is marked, so sinking it again is final
		if pUnit.getScriptData() == "WW2 HSK returned":
			return
		pPlayer = gc.getPlayer(pUnit.getOwner())
		if not pPlayer.isAlive() or pPlayer.isHuman():
			return
		szKey = "TXT_KEY_WW2_HILFSKREUZER_RETURNS"
		pBest = CyMap().plot(tTokyo[0], tTokyo[1])
		if not pBest.isCity() or pBest.getPlotCity().getOwner() != pUnit.getOwner():
			szKey = "TXT_KEY_WW2_HILFSKREUZER_RETURNS_SEA"
			pBest = self.ww2HilfskreuzerCorner(pPlayer.getTeam())
		if pBest == None:
			return
		szName = pUnit.getNameNoDesc()
		pNew = pPlayer.initUnit(iType, pBest.getX(), pBest.getY(), UnitAITypes.UNITAI_PIRATE_SEA, DirectionTypes.DIRECTION_NORTH)
		if pNew.isNone():
			return
		if szName:
			pNew.setName(szName)
		pNew.setDamage(pNew.maxHitPoints() / 2, PlayerTypes.NO_PLAYER)
		pNew.setExperience(5, -1)
		pNew.setScriptData("WW2 HSK returned")
		szText = localText.getText(szKey, (pNew.getName(),))
		CyInterface().addMessage(pUnit.getOwner(), True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), pBest.getX(), pBest.getY(), True, True)
		print "PY:WW2 Hilfskreuzer %s returns at %d,%d" % (szName, pBest.getX(), pBest.getY())

	def onEndGameTurn(self, argsList):
		'Called at the end of each game turn, before the turn number goes up'
		self.parent.onEndGameTurn(self, argsList)
		iGameTurn = argsList[0]
		self.ww2LogEconomy(iGameTurn)
		self.ww2LogRice(iGameTurn)
		if iGameTurn % 50 == 0:
			self.ww2LogDemographics(iGameTurn, "every 50")
		self.ww2LogAtomic(iGameTurn)
		self.ww2LogEvents(iGameTurn)
		# build 30 (-StopAtFutureTech): once a nation has Future Tech, the target becomes the next turn, so the
		# run ends right below as if it had reached its target, with its final save. One look per turn.
		if self.iAutorunTarget > 0 and getattr(self, "bAutorunStopFuture", False):
			self.ww2AutorunFutureTechStop(iGameTurn)
		# autorun: the DLL ends autoplay when the next turn reaches its target, and the game autosaves
		# that turn right after this event, so say "done" now. A Ctrl+A or Pause stop lowers the target,
		# so this also catches an autorun stopped by hand.
		if self.iAutorunTarget > 0:
			iPlayTurn = gc.getGame().getWW2AutoPlayTurn()
			if iPlayTurn <= iGameTurn + 1:
				ww2AutorunWriteStatus(self.szAutorunFolder, "done %d" % (iGameTurn + 1))
				if self.bAutorunPastVictory:
					self.ww2LogChina("end")
				self.ww2AutorunSetPastVictory(False)
				self.iAutorunTarget = 0
				self.szAutorunFolder = None
				# autorun final save: made on the next update, once the turn is over and the nations are back
				if self.szAutorunSaveFile:
					self.szAutorunSaveDue = "end"

	def ww2AutorunFutureTechStop(self, iGameTurn):
		'Build 30 (-StopAtFutureTech): ends the autorun after this turn if any nation knows Future Tech. Read only otherwise; at most one look at each team per turn.'
		try:
			iFuture = gc.getInfoTypeForString("TECH_FUTURE_TECH")
			if iFuture < 0:
				return
			lWho = []
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if pPlayer.isAlive() and gc.getTeam(pPlayer.getTeam()).getTechCount(iFuture) > 0: # a repeating tech is counted, never "had" (CvTeam::setHasTech)
					lWho.append(pPlayer.getCivilizationDescription(0))
			if not lWho:
				return
			self.bAutorunStopFuture = False
			CvUtil.pyPrint("WW2 autorun: first Future Tech on turn %d: %s; the run ends" % (iGameTurn, ", ".join(lWho)))
			gc.getGame().setWW2AutoPlayTurn(iGameTurn + 1)
		except:
			import traceback
			traceback.print_exc()

	def ww2AutorunSaveReset(self):
		'Autorun final save (see WW2_AUTORUN_SAVE_ASK): nothing to save yet.'
		self.szAutorunSaveFile = "" # the file this autorun is saved to; "" when no autorun asked for it
		self.szAutorunSaveNext = "" # the "final=" file read from autorun.txt, until the autoplay has started
		self.szAutorunSaveFolder = None # the mod folder: autorun_status.txt and autorun_save.txt
		self.szAutorunSaveDue = "" # "end" or "over": a save to make on the next update
		self.iAutorunSaveFrom = 0 # the turn the autoplay started on, for the checkpoints
		self.iAutorunSaveTurnSeen = -1
		self.fAutorunSaveNextLook = 0.0 # when to look for autorun_save.txt next
		self.fAutorunSaveAskTime = -1.0 # the time stamp of the last autorun_save.txt answered

	def ww2AutorunSaveUpdate(self):
		'Autorun final save: makes the save that is due (run over, checkpoint turn, or the launcher asks), at most one per call.'
		szWhy = self.szAutorunSaveDue
		iTurn = gc.getGame().getGameTurn()
		if not szWhy and self.iAutorunTarget > 0 and iTurn != self.iAutorunSaveTurnSeen:
			self.iAutorunSaveTurnSeen = iTurn
			if iTurn > self.iAutorunSaveFrom and (iTurn - self.iAutorunSaveFrom) % WW2_AUTORUN_CHECKPOINT_TURNS == 0:
				szWhy = "checkpoint"
			# and the last turn before the target, so a save exists even if the game-over at the target
			# turn (the Jan 1950 time victory, turn 216) stops anything from running after it
			elif iTurn == self.iAutorunTarget - 1:
				szWhy = "checkpoint"
		if not szWhy:
			fNow = time.time()
			if fNow < self.fAutorunSaveNextLook:
				return
			self.fAutorunSaveNextLook = fNow + 5.0
			szAsk = os.path.join(self.szAutorunSaveFolder, WW2_AUTORUN_SAVE_ASK)
			if not os.path.isfile(szAsk):
				return
			try:
				fAsk = os.path.getmtime(szAsk)
			except:
				return
			# a file the game may not delete (Program Files) is answered once, not every 5 seconds
			if fAsk == self.fAutorunSaveAskTime:
				return
			self.fAutorunSaveAskTime = fAsk
			try:
				os.remove(szAsk)
			except:
				pass
			szWhy = "asked"
		self.szAutorunSaveDue = ""
		self.ww2AutorunSaveNow(szWhy)

	def ww2AutorunSaveNow(self, szWhy):
		'Autorun final save: saves the game to the "final=" file and says so in autorun_status.txt.'
		pGame = gc.getGame()
		iTurn = pGame.getGameTurn()
		szFile = self.szAutorunSaveFile
		szFolder = self.szAutorunSaveFolder
		if getattr(pGame, "ww2SaveGame", None) == None:
			ww2AutorunWriteStatus(szFolder, "nosave %d %s the DLL has no ww2SaveGame (older CvGameCoreDLL.dll)" % (iTurn, szWhy))
			self.szAutorunSaveFile = "" # said once; the launcher falls back to the game's autosaves
			return
		# Dec 19 2026 (Tigran: a popup asked to overwrite an existing save during autoruns): every checkpoint
		# saves to the same file, and the engine's save asks before replacing one, which stopped the run.
		# The old save is removed first, so the newest one replaces it without a question.
		for szOld in (szFile, szFile + ".CivBeyondSwordSave"):
			try:
				if os.path.isfile(szOld):
					os.remove(szOld)
			except:
				pass
		try:
			pGame.ww2SaveGame(szFile)
		except:
			import traceback
			traceback.print_exc()
			ww2AutorunWriteStatus(szFolder, "nosave %d %s Python error (see PythonErr.log)" % (iTurn, szWhy))
			return
		szSeen = ""
		if not os.path.isfile(szFile) and not os.path.isfile(szFile + ".CivBeyondSwordSave"):
			szSeen = " unconfirmed" # not on disk yet; the launcher waits for it
		ww2AutorunWriteStatus(szFolder, "save %d %s%s" % (iTurn, szWhy, szSeen))
		CvUtil.pyPrint("WW2 autorun: saved turn %d (%s)%s" % (iTurn, szWhy, szSeen))

	def onGameEnd(self, argsList):
		'Called once when the game is over (a victory, or the time limit). Logs the winner ("WW2 game over") and the F9 Demographics, and for an autorun writes "over <turn>" and makes the final save at once.'
		# Dec 20 2026 fix (the 19 Dec long run, Allied time victory on T216): this class had a second onGameEnd
		# further down (build 29, the F9 Demographics at game end). Python keeps only the last method of a name, so
		# this one never ran: no "WW2 game over" line, no "over" in autorun_status.txt and no save on game over.
		# Both are one method now. The save is made here and not on the next update, because once the game is
		# over the game stops sending updates (the launcher asked for a save then and got no answer in 10 minutes).
		# The game calls this once per game, so it is one save, no loop.
		self.parent.onGameEnd(self, argsList)
		WW2CivilWarWait.finish(self, True)
		if not self.bCivilWarEnding: # build 36: the winner of the war was logged when it was won
			self.ww2LogGameOver()
			self.ww2LogDemographics(gc.getGame().getGameTurn(), "end")
		iTurn = gc.getGame().getGameTurn()
		szFolder = self.szAutorunSaveFolder or self.szAutorunFolder
		if szFolder:
			ww2AutorunWriteStatus(szFolder, "over %d" % iTurn)
		if self.bAutorunPastVictory:
			self.ww2LogChina("end") # Japan won, or nobody did before the time limit
		self.ww2AutorunSetPastVictory(False)
		self.iAutorunTarget = 0
		self.szAutorunFolder = None
		if self.szAutorunSaveFile:
			self.szAutorunSaveDue = ""
			self.ww2AutorunSaveNow("over")
			self.szAutorunSaveFile = "" # the run is over: no checkpoint or "asked" save after this one

	def onVictory(self, argsList):
		'''Build 36 (Run Autorun.cmd choice 5): a victory that does not end the game (an autorun that plays on) never
		calls onGameEnd, so the winner and the F9 Demographics are logged here. Once per game: there is one victory.'''
		self.parent.onVictory(self, argsList)
		if self.bAutorunPastVictory and gc.getGame().getGameState() == int(GameStateTypes.GAMESTATE_EXTENDED):
			iTurn = gc.getGame().getGameTurn()
			self.ww2LogGameOver()
			self.ww2LogDemographics(iTurn, "end")
			CvUtil.pyPrint("WW2 autorun: victory on turn %d, the game plays on" % iTurn)
			if self.szAutorunFolder:
				ww2AutorunWriteStatus(self.szAutorunFolder, "victory %d" % iTurn)

	def ww2CheckCivilWar(self):
		'''Build 36 (Tigran, 30 Dec 2026: "Could you put a simple message Chinese Civil war is over and the victor is..., save
		that turn and make sure game ends both in autorun and with human player?"). Once a turn, four quick reads. An
		autorun makes its final save in onGameEnd, as at every end; a person gets a save with a name of its own.'''
		iVictor = WW2Map1946.civilWarVictor()
		if iVictor < 0:
			return
		pGame = gc.getGame()
		if getattr(pGame, "endWW2CivilWar", None) == None: # an older DLL
			return
		iTurn = pGame.getGameTurn()
		WW2Surrender.setTag(WW2Map1946.TAG_CIVIL_WAR, iTurn) # first, so that a mistake below cannot repeat every turn
		pVictor = gc.getPlayer(iVictor)
		CvUtil.pyPrint("WW2 civil war over turn %d | victor %d %s | cities %d" % (iTurn, iVictor, pVictor.getCivilizationShortDescription(0).encode("ascii", "replace"), pVictor.getNumCities()))
		pCapital = pVictor.getCapitalCity()
		iX = -1
		iY = -1
		if pCapital and not pCapital.isNone():
			iX = pCapital.getX()
			iY = pCapital.getY()
		szText = localText.getText("TXT_KEY_WW2_CIVIL_WAR_OVER", (pVictor.getCivilizationShortDescriptionKey(), ))
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			if gc.getPlayer(iPlayer).isAlive():
				CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT")), iX, iY, True, True)
		bAutorunSave = (self.szAutorunSaveFile != "")
		if not self.bAutorunPastVictory:
			self.ww2LogChina("end")
		self.bCivilWarEnding = True
		try:
			pGame.endWW2CivilWar(iVictor)
		except:
			import traceback
			traceback.print_exc()
		self.bCivilWarEnding = False
		if bAutorunSave:
			return
		szSide = "KMT"
		if iVictor == WW2Map1946.PRC:
			szSide = "PRC"
		szSaved = pGame.ww2SaveNamed("Chinese Civil War over, %s wins, turn %d" % (szSide, iTurn))
		CvUtil.pyPrint("WW2 civil war save: '%s'" % szSaved)
		if szSaved:
			CyInterface().addMessage(pGame.getActivePlayer(), True, 20, localText.getText("TXT_KEY_WW2_CIVIL_WAR_SAVED", (szSaved, )), "", InterfaceMessageTypes.MESSAGE_TYPE_INFO, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), -1, -1, False, False)

	def ww2AutorunSetPastVictory(self, bOn):
		'Build 36 (-PastVictory): tells the DLL (CvGame::setWinner) whether an Allied win ends the game. Off again after the run.'
		iOn = 0
		if bOn:
			iOn = 1
		self.bAutorunPastVictory = (iOn == 1)
		gc.setDefineINT("WW2_AUTORUN_PAST_VICTORY", iOn)
		if not bOn:
			self.szAutorunVJFile = ""

	def ww2AutorunVJ(self):
		'''Build 36 (Tigran, 29 Dec 2026: "One additional auto save must be labeled VJ auto save, so that I can compare
		starting "1946" situation"). Called at the start of a turn's end, right after the map of 1946 is drawn with its
		handovers, the Soviet gift and the Oil. Nothing else of the turn has run and no nation has moved, so this is
		the only moment that shows the two Chinas as they start. Its own file, written once.'''
		if not self.bAutorunPastVictory or self.iAutorunTarget <= 0:
			return
		iTurn = gc.getGame().getGameTurn()
		iMap = WW2Surrender.getTag(WW2Map1946.TAG_MAP1946)
		if iMap < 0:
			return
		if iMap != iTurn:
			if (iTurn - iMap) % 10 == 0:
				self.ww2LogChina("later")
			return
		self.ww2LogChina("VJ")
		szFile = self.szAutorunVJFile
		self.szAutorunVJFile = ""
		if not szFile:
			return
		szSeen = "vjsave %d" % iTurn
		try:
			gc.getGame().ww2SaveGame(szFile)
		except:
			import traceback
			traceback.print_exc()
			szSeen = "novjsave %d Python error (see PythonErr.log)" % iTurn
		ww2AutorunWriteStatus(self.szAutorunFolder, szSeen)
		CvUtil.pyPrint("WW2 autorun: %s" % szSeen)

	def ww2LogChina(self, szWhen):
		'Build 36: one "WW2 china" line for Nationalist China (3) and one for Communist China (7), read by summarize_logs.py. At VJ, every 10 turns after it and at the end of the run, so its cost does not matter.'
		try:
			for iPlayer in (3, 7):
				pPlayer = gc.getPlayer(iPlayer)
				iLand = 0
				iAir = 0
				iSea = 0
				(pUnit, iter) = pPlayer.firstUnit(False)
				while pUnit:
					if pUnit.baseCombatStr() > 0 or pUnit.airBaseCombatStr() > 0:
						if pUnit.getDomainType() == DomainTypes.DOMAIN_AIR:
							iAir += 1
						elif pUnit.getDomainType() == DomainTypes.DOMAIN_SEA:
							iSea += 1
						else:
							iLand += 1
					(pUnit, iter) = pPlayer.nextUnit(iter, False)
				lCities = []
				(pCity, iter) = pPlayer.firstCity(False)
				while pCity:
					lCities.append(pCity.getName().encode("ascii", "replace"))
					(pCity, iter) = pPlayer.nextCity(iter, False)
				CvUtil.pyPrint("WW2 china turn %d %s player %d | cities %d pop %d land %d air %d sea %d power %d production %d gold %d | %s" % (
					gc.getGame().getGameTurn(), szWhen, iPlayer, pPlayer.getNumCities(), pPlayer.getTotalPopulation(), iLand, iAir, iSea,
					pPlayer.getPower(), pPlayer.calculateTotalYield(YieldTypes.YIELD_PRODUCTION), pPlayer.getGold(), ", ".join(lCities)))
		except:
			import traceback
			traceback.print_exc()

	def ww2LogGameOver(self):
		'Dec 2026 (Tigran: the run summary should start with who won and how): one "WW2 game over" line in PythonDbg.log when the game ends, with the winner, the kind of victory (VICTORY_CONQUEST is the mod\'s 20-victory-city win, set in onBeginGameTurn; VICTORY_TIME the time limit, decided by CvGameUtils.calculateScore) and the victory cities each side holds, counted as those two count them. Read by tools/autorun/summarize_logs.py. Runs once per game; an error never stops the game.'
		try:
			pGame = gc.getGame()
			iWinner = pGame.getWinner()
			iVictory = pGame.getVictory()
			szWinner = "none"
			if iWinner >= 0:
				szWinner = gc.getTeam(iWinner).getName()
			szVictory = "NO_VICTORY"
			if iVictory >= 0:
				szVictory = gc.getVictoryInfo(iVictory).getType()
			iJapan = 0
			iAllies = 0
			iIndia = 0
			for x in tObjectivesList:
				iOwner = gc.getMap().plot(x[0], x[1]).getPlotCity().getOwner()
				if iOwner in WW2Vichy.japaneseSide():
					iJapan += 1
				elif iOwner in WW2Vichy.alliedSide():
					iAllies += 1
				elif iOwner == 6:
					iIndia += 1
			CvUtil.pyPrint("WW2 game over turn %d | winner %d %s | victory %s | victory cities Japan side %d Allied side %d India %d of %d" % (
				pGame.getGameTurn(), iWinner, szWinner, szVictory, iJapan, iAllies, iIndia, len(tObjectivesList)))
		except:
			import traceback
			traceback.print_exc()

	def ww2LogEconomy(self, iGameTurn):
		'Build 23 (Tigran: "we will need data in the future"): one line per living nation at the end of each game turn in PythonDbg.log (logging on in the ini), read by tools/autorun/summarize_logs.py. Gold in the treasury and net gold per turn, gold income, total costs with the unit and city parts, the tax and science sliders, beakers per turn, commerce and production of all cities, cities, population, units, and whether the nation is on strike (out of gold). Read only; an error never stops the turn. Sliders are plain numbers: a percent sign in the line is read as a format code on its way to PythonDbg.log ("40% science" came out as "40Pcience").'
		try:
			iFutureTech = gc.getInfoTypeForString("TECH_FUTURE_TECH")
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if not pPlayer.isAlive() or pPlayer.isBarbarian():
					continue
				iStrike = 0
				if pPlayer.isStrike():
					iStrike = 1
				# build 29: techs known and Future Techs, to see when each nation reaches Future Tech
				pTeam = gc.getTeam(pPlayer.getTeam())
				iTechs = 0
				for iTech in range(gc.getNumTechInfos()):
					if pTeam.isHasTech(iTech):
						iTechs += 1
				iFuture = 0
				if iFutureTech >= 0:
					iFuture = pTeam.getTechCount(iFutureTech)
				CvUtil.pyPrint("WW2 economy turn %d player %d %s | gold %d net %d | income %d costs %d unitcost %d citycost %d | tax %d science %d beakers %d | commerce %d production %d | cities %d pop %d units %d | strike %d | techs %d future %d | weariness %d" % (
					iGameTurn, iPlayer, pPlayer.getCivilizationShortDescription(0),
					pPlayer.getGold(), pPlayer.calculateGoldRate(),
					pPlayer.getCommerceRate(CommerceTypes.COMMERCE_GOLD), pPlayer.calculateInflatedCosts(),
					pPlayer.calculateUnitCost(), pPlayer.getTotalMaintenance(),
					pPlayer.getCommercePercent(CommerceTypes.COMMERCE_GOLD),
					pPlayer.getCommercePercent(CommerceTypes.COMMERCE_RESEARCH),
					pPlayer.calculateResearchRate(TechTypes.NO_TECH),
					pPlayer.calculateTotalYield(YieldTypes.YIELD_COMMERCE),
					pPlayer.calculateTotalYield(YieldTypes.YIELD_PRODUCTION),
					pPlayer.getNumCities(), pPlayer.getTotalPopulation(), pPlayer.getNumUnits(), iStrike, iTechs, iFuture, pPlayer.getWarWearinessPercentAnger()))
		except:
			import traceback
			traceback.print_exc()

	def ww2LogRice(self, iGameTurn):
		'Build 36 (Rice gives health to Imperialistic leaders): one "WW2 rice" line in PythonDbg.log at the end of each turn for every living nation with the Imperialistic trait and for Vichy France: copies of Rice in the capital, imported and exported, how many cities are sick, the food they lose to sickness, and the five sickest cities with health and sickness. Read only; an error never stops the turn.'
		try:
			iRice = gc.getInfoTypeForString("BONUS_RICE")
			iTrait = gc.getInfoTypeForString("TRAIT_IMPERIALIST")
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if not pPlayer.isAlive() or pPlayer.isBarbarian() or not (pPlayer.hasTrait(iTrait) or iPlayer == 9):
					continue
				lSick = []
				iLost = 0
				(pCity, iter) = pPlayer.firstCity(False)
				while pCity:
					iSick = pCity.badHealth(False) - pCity.goodHealth()
					if iSick > 0:
						lSick.append((iSick, CvUtil.convertToStr(pCity.getName()), pCity.getPopulation(), pCity.goodHealth(), pCity.badHealth(False)))
						iLost += iSick
					(pCity, iter) = pPlayer.nextCity(iter, False)
				lSick.sort()
				lSick.reverse()
				szWorst = ", ".join(["%s size %d health %d sickness %d" % (x[1], x[2], x[3], x[4]) for x in lSick[:5]])
				CvUtil.pyPrint("WW2 rice turn %d player %d | rice %d import %d export %d | cities %d sick %d foodlost %d | %s" % (
					iGameTurn, iPlayer, pPlayer.getNumAvailableBonuses(iRice), pPlayer.getBonusImport(iRice), pPlayer.getBonusExport(iRice),
					pPlayer.getNumCities(), len(lSick), iLost, szWorst))
		except:
			import traceback
			traceback.print_exc()

	def ww2LogDemographics(self, iGameTurn, szWhen):
		'Build 29 (Tigran: log the F9 Demographics screen, "maybe every 50 turns and one in the end"): one "WW2 demographics" line per living nation in PythonDbg.log on turns that are multiples of 50 and when the game ends, with the nine numbers of the F9 Demographics screen worked out as that screen does (CvInfoScreen.py): GNP (total commerce), manufactured goods (production), crop yield (food), soldiers (power x 1000), land area (tiles x 1000), population, approval rate and life expectancy (happy and healthy share, in percent) and exports minus imports. Plus the number of Workers (capped at 16 in build 29). Read only; an error never stops the turn.'
		try:
			iWorker = gc.getInfoTypeForString("UNITCLASS_WORKER")
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if not pPlayer.isAlive() or pPlayer.isBarbarian():
					continue
				iHappy = pPlayer.calculateTotalCityHappiness()
				iUnhappy = pPlayer.calculateTotalCityUnhappiness()
				iGood = pPlayer.calculateTotalCityHealthiness()
				iBad = pPlayer.calculateTotalCityUnhealthiness()
				iWorkers = 0
				if iWorker >= 0:
					iWorkers = pPlayer.getUnitClassCount(iWorker)
				CvUtil.pyPrint("WW2 demographics turn %d (%s) player %d %s | gnp %d mfg %d crop %d | soldiers %d land %d population %d | approval %d life %d trade %d | workers %d" % (
					iGameTurn, szWhen, iPlayer, pPlayer.getCivilizationShortDescription(0),
					pPlayer.calculateTotalCommerce(),
					pPlayer.calculateTotalYield(YieldTypes.YIELD_PRODUCTION),
					pPlayer.calculateTotalYield(YieldTypes.YIELD_FOOD),
					pPlayer.getPower() * 1000, pPlayer.getTotalLand() * 1000, pPlayer.getRealPopulation(),
					(iHappy * 100) / max(1, iHappy + iUnhappy), (iGood * 100) / max(1, iGood + iBad),
					pPlayer.calculateTotalExports(YieldTypes.YIELD_COMMERCE) - pPlayer.calculateTotalImports(YieldTypes.YIELD_COMMERCE),
					iWorkers))
		except:
			import traceback
			traceback.print_exc()

	def ww2LogEvents(self, iGameTurn):
		'Build 26 (Tigran: quests "never fire"): a "WW2 event" line in PythonDbg.log for every event a nation takes (the AI picks its choice itself, as a human would from the popup), with its trigger and whether it is a quest; and, on the turns the three WW2 quests can start or end, a "WW2 quest" line with the owners of the cities their conditions read and which of Japan, America and the Commonwealth have taken each quest event. Events that happened before a save was loaded are logged once as "before this session". Read only; an error never stops the turn.'
		try:
			bFirst = False
			if getattr(self, "ww2EventSeen", None) is None:
				self.ww2EventSeen = {}
				bFirst = True
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if not pPlayer.isAlive() or pPlayer.isBarbarian():
					continue
				for iEvent in range(gc.getNumEventInfos()):
					kData = pPlayer.getEventOccured(iEvent)
					if kData is None:
						continue
					tKey = (iPlayer, iEvent)
					tSeen = (kData.iId, kData.iTurn)
					if self.ww2EventSeen.get(tKey) == tSeen:
						continue
					self.ww2EventSeen[tKey] = tSeen
					kEvent = gc.getEventInfo(iEvent)
					szTrigger = "-"
					if kData.eTrigger >= 0:
						szTrigger = gc.getEventTriggerInfo(kData.eTrigger).getType()
					szWhen = "turn %d" % kData.iTurn
					if bFirst and kData.iTurn < iGameTurn:
						szWhen = "turn %d, before this session" % kData.iTurn
					szFor = ""
					if kData.ePlayer != iPlayer and kData.ePlayer >= 0:
						szFor = " | shared from player %d" % kData.ePlayer
					CvUtil.pyPrint("WW2 event turn %d player %d %s | %s | trigger %s | quest %d | fired %s%s" % (
						iGameTurn, iPlayer, pPlayer.getCivilizationShortDescription(0), kEvent.getType(), szTrigger, kEvent.isQuest(), szWhen, szFor))
			# The quests' own windows (CvRandomEventInterface.PY): Midway starts from turn 27, done on 40 (build 30, was 35);
			# Guadalcanal starts on 37-44, done on 49; Return to the Philippines starts on 71-84, done on 95;
			# build 27: The Road to Myitkyina starts on 50-60, done on 86.
			if (27 <= iGameTurn <= 44) or (48 <= iGameTurn <= 60) or (70 <= iGameTurn <= 88) or iGameTurn in (94, 95, 96):
				lCities = [("Manila", 49, 55), ("Singapore", 34, 43), ("Tokyo", 66, 78), ("Pearl Harbor", 125, 63), ("Hilo", 131, 61), ("Midway", 107, 70), ("Guadalcanal", 87, 34), ("Kwajalein", 93, 50), ("Saipan", 72, 58), ("Rangoon", 26, 58), ("Myitkyina", 27, 66)]
				lOwners = []
				for (szCity, iX, iY) in lCities:
					pPlot = CyMap().plot(iX, iY)
					szOwner = "no city"
					if pPlot.isCity():
						iOwner = pPlot.getPlotCity().getOwner()
						szOwner = "%d %s" % (iOwner, gc.getPlayer(iOwner).getCivilizationShortDescription(0))
					lOwners.append("%s %s" % (szCity, szOwner))
				lFired = []
				for szEvent in ["EVENT_MIDWAY_1", "EVENT_MIDWAY_DONE_1", "EVENT_GUADALCANAL_1", "EVENT_GUADALCANAL_DONE_1", "EVENT_RETURN_TO_PHILIPPINES_1", "EVENT_RETURN_TO_PHILIPPINES_DONE_1", "EVENT_RETURN_TO_PHILIPPINES_DONE_2", "EVENT_MYITKYINA_1", "EVENT_MYITKYINA_DONE_ALLIES_1", "EVENT_MYITKYINA_DONE_JAPAN_1", "EVENT_MYITKYINA_DONE_CHINA_1", "EVENT_MYITKYINA_DONE_CHINA_2"]:
					iEvent = gc.getInfoTypeForString(szEvent)
					if iEvent < 0:
						continue
					lWho = []
					for iPlayer in range(4):
						if gc.getPlayer(iPlayer).getEventOccured(iEvent) is not None:
							lWho.append(str(iPlayer))
					if len(lWho) == 0:
						lWho.append("nobody")
					lFired.append("%s %s" % (szEvent[6:].lower(), ",".join(lWho)))
				CvUtil.pyPrint("WW2 quest turn %d | %s | taken: %s" % (iGameTurn, ", ".join(lOwners), "; ".join(lFired)))
		except:
			import traceback
			traceback.print_exc()

	def ww2LogAtomic(self, iGameTurn):
		'Build 26 (Tigran: "check if anyone try to build nuclear bomb"): a "WW2 atomic" line in PythonDbg.log at the end of each game turn for each nation that researches one of the four atomic techs, has any of them, or has or builds an Atomic Research building, the Manhattan Project or an Atomic Bomb. Nations with none of it get no line. A bomb that goes off is already logged by the base event manager ("Nuke detonated at x, y"). Read only; an error never stops the turn.'
		try:
			lTechs = []
			for szTech in ["TECH_ATOMIC_RESEARCH_INITIATIVE", "TECH_FISSION", "TECH_ATOMIC_BOMB_DESIGN", "TECH_ATOMIC_BOMB"]:
				iTech = gc.getInfoTypeForString(szTech)
				if iTech >= 0:
					lTechs.append((szTech[5:].lower(), iTech))
			iLabClass = gc.getInfoTypeForString("BUILDINGCLASS_ATOMIC_RESEARCH")
			iLab = gc.getInfoTypeForString("BUILDING_ATOMIC_RESEARCH")
			iProject = gc.getInfoTypeForString("PROJECT_MANHATTAN_PROJECT")
			iBombClass = gc.getInfoTypeForString("UNITCLASS_ATOMIC")
			iBomb = gc.getInfoTypeForString("UNIT_ATOMIC")
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				pPlayer = gc.getPlayer(iPlayer)
				if not pPlayer.isAlive() or pPlayer.isBarbarian():
					continue
				pTeam = gc.getTeam(pPlayer.getTeam())
				szResearch = "-"
				iResearch = pPlayer.getCurrentResearch()
				lHas = []
				for (szName, iTech) in lTechs:
					if pTeam.isHasTech(iTech):
						lHas.append(szName)
					if iTech == iResearch:
						szResearch = "%s (%d/%d)" % (szName, pTeam.getResearchProgress(iTech), pTeam.getResearchCost(iTech))
				iLabs = 0
				if iLabClass >= 0:
					iLabs = pPlayer.getBuildingClassCount(iLabClass)
				iManhattan = 0
				if iProject >= 0:
					iManhattan = pTeam.getProjectCount(iProject)
				iBombs = 0
				if iBombClass >= 0:
					iBombs = pPlayer.getUnitClassCount(iBombClass)
				lBuilding = []
				(loopCity, iter) = pPlayer.firstCity(False)
				while loopCity:
					if iProject >= 0 and loopCity.getProductionProject() == iProject:
						lBuilding.append("Manhattan Project in %s (%d/%d)" % (loopCity.getName(), loopCity.getProduction(), loopCity.getProductionNeeded()))
					elif iLab >= 0 and loopCity.getProductionBuilding() == iLab:
						lBuilding.append("Atomic Research in %s (%d/%d)" % (loopCity.getName(), loopCity.getBuildingProduction(iLab), loopCity.getProductionNeeded()))
					elif iBomb >= 0 and loopCity.getProductionUnit() == iBomb:
						lBuilding.append("Atomic Bomb in %s (%d/%d)" % (loopCity.getName(), loopCity.getUnitProduction(iBomb), loopCity.getProductionNeeded()))
					(loopCity, iter) = pPlayer.nextCity(iter, False)
				if szResearch == "-" and len(lHas) == 0 and iLabs == 0 and iManhattan == 0 and iBombs == 0 and len(lBuilding) == 0:
					continue
				szHas = "none"
				if len(lHas) > 0:
					szHas = ", ".join(lHas)
				szBuilding = "nothing"
				if len(lBuilding) > 0:
					szBuilding = "; ".join(lBuilding)
				CvUtil.pyPrint("WW2 atomic turn %d player %d %s | researching %s | has %s | atomic research buildings %d | Manhattan Project %d | atomic bombs %d | building %s" % (
					iGameTurn, iPlayer, pPlayer.getCivilizationShortDescription(0), szResearch, szHas, iLabs, iManhattan, iBombs, szBuilding))
		except:
			import traceback
			traceback.print_exc()

	def ww2LuzonRecon(self, bOn):
		'Build 23 (Tigran: Aparri scouted right after the Pearl Harbor raid): reconnaissance over northern Luzon. AI Japan sees every tile from Aparri (49,60) down to Manila (49,55), Lingayen Gulf and the coast around them (x 46-52, y 53-61), so its attack on Manila is planned from what is there. 63 tiles, changed once when turned on and once when turned off. The tag in the game script data keeps the two paired, also across saves, so the sight is never taken away twice.'
		szTag = "<WW2_LUZON_RECON>"
		szData = gc.getGame().getScriptData()
		bSet = szData.find(szTag) != -1
		if bOn == bSet:
			return
		iTeam = gc.getPlayer(0).getTeam()
		iChange = -1
		if bOn:
			iChange = 1
		for x in range(46, 53):
			for y in range(53, 62):
				pPlot = gc.getMap().plot(x, y)
				if not pPlot.isNone():
					pPlot.changeVisibilityCount(iTeam, iChange, -1)
		if bOn:
			gc.getGame().setScriptData(szData + szTag)
		else:
			gc.getGame().setScriptData(szData.replace(szTag, ""))

	def ww2ForeignUnitOn(self, x, y, iPlayer):
		'Build 26: True when a unit not owned by iPlayer stands on tile (x, y).'
		pPlot = gc.getMap().plot(x, y)
		for j in range(pPlot.getNumUnits()):
			if pPlot.getUnit(j).getOwner() != iPlayer:
				return True
		return False

	def ww2PlaceMacArthur(self):
		'Build 30: one MacArthur (UNIT_MACARTHUR, "American Caesar") for the United States (player 1) in Manila (49,55), if Manila is American and he is not on the map yet. His rules are in the DLL (CvGameCoreUtils, getWW2MacArthur and the functions after it).'
		iMac = gc.getInfoTypeForString("UNIT_MACARTHUR")
		iClass = gc.getInfoTypeForString("UNITCLASS_MACARTHUR")
		pUS = gc.getPlayer(1)
		if iMac < 0 or iClass < 0 or not pUS.isAlive() or pUS.getUnitClassCount(iClass) > 0:
			return
		pPlot = gc.getMap().plot(49, 55)
		if not pPlot.isCity() or pPlot.getPlotCity().getOwner() != 1:
			CvUtil.pyPrint("WW2 MacArthur: Manila is not American at the start, no MacArthur")
			return
		pUnit = pUS.initUnit(iMac, 49, 55, UnitAITypes.UNITAI_GENERAL, DirectionTypes.DIRECTION_SOUTH)
		pUnit.setName("Douglas MacArthur")
		CvUtil.pyPrint("WW2 MacArthur: placed in Manila (49,55), unit id %d" % pUnit.getID())

	def ww2ManilaOpenCity(self, iGameTurn):
		'Build 26 (Tigran: Manila never fell in build 25; its 7 Philippine reserve divisions made it about 1.5 times stronger than all of Japan on Luzon). History: MacArthur ordered the withdrawal to Bataan (WPO-3) on Dec 23 1941 and declared Manila an open city on Dec 26; the Japanese entered it on Jan 2 1942 and Bataan surrendered on Apr 9. Only when Japan (player 0) is AI (build 29, Tigran: "Once America opted to defend peninsula they had no where to go and help never came. Might as well script it (AI Japan only)"); since build 37 patches a human America makes the Philippine decision instead (EVENTTRIGGER_PH_DECISION). The divisions get Immobile Garrison (PROMOTION_GARRISON) on Bataan, so they cannot walk back to Manila. Once, on the first of turns 23-24 when Japan holds Aparri (49,60) and the US holds Manila (49,55): the 1st Philippine Infantry Division and the 7 reserve divisions leave Manila for Bataan: the Bataan fort (48,56; build 29 map, it is also Clark Field), else (48,57), else (48,58), the first without Japanese units; if Japanese units hold all three, they stay. The artillery and flak stay as Manila\'s rearguard. Turns 24-29 the divisions still on the pocket tile end their moves each turn (they defend if attacked); on turn 30 (early April 1942) those left surrender: each becomes an Allied POW for Japan (build 29, Tigran: Bataan about 76,000 men = 8 POWs). Cost: one look at Manila once, up to 8 units a turn for 6 turns, one removal pass. The tags in the game script data keep it to once, also across saves.'
		if gc.getPlayer(0).isHuman():
			return
		lNames = ("1st Philippine Infantry Division", "21st Philippine Infantry Div. (Res.)", "31st Philippine Infantry Div. (Res.)", "11th Philippine Infantry Div. (Res.)", "41st Philippine Infantry Div. (Res.)", "51st Philippine Infantry Div. (Res.)", "71st Philippine Infantry Div. (Res.)", "Philippine Army Reserves")
		szData = gc.getGame().getScriptData()
		iTag = szData.find("<WW2_MANILA_OPEN_CITY ")
		if iTag == -1:
			if iGameTurn > 24:
				return
			# build 37 patches (Tigran, 2 Jan 2027: "I want a tough choice for human player"): a human America makes the Philippine
			# decision instead (EVENTTRIGGER_PH_DECISION in CvRandomEventInterface.PY); this script is for a computer America only
			if gc.getPlayer(1).isHuman():
				return
			pManila = gc.getMap().plot(49, 55).getPlotCity()
			pAparri = gc.getMap().plot(49, 60).getPlotCity()
			if pManila.isNone() or pAparri.isNone() or pAparri.getOwner() != 0 or pManila.getOwner() != 1:
				return
			tPocket = None
			for (x, y) in ((48, 56), (48, 57), (48, 58)):
				pPlot = gc.getMap().plot(x, y)
				bJapanese = False
				for j in range(pPlot.getNumUnits()):
					if pPlot.getUnit(j).getOwner() == 0:
						bJapanese = True
				if not bJapanese and not pPlot.isWater():
					tPocket = (x, y)
					break
			if tPocket == None:
				gc.getGame().setScriptData(szData + "<WW2_MANILA_OPEN_CITY none>")
				CvUtil.pyPrint("WW2 turn %d: Manila open city: Japanese units hold all three Bataan tiles, the divisions stay in Manila" % iGameTurn)
				return
			pPlot = gc.getMap().plot(49, 55)
			iMoved = 0
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
				if unit.isNone(): continue
				if unit.getOwner() == 1 and unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.getNameKey() in lNames:
					unit.setXY(tPocket[0], tPocket[1], False, True, True)
					unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), True) # build 29 (Tigran): they marched back into Manila on turn 24-25 in build 29b, since finishMoves lasts only until the US turn gives fresh moves; Immobile Garrison (-1 move) pins them on Bataan for good
					unit.finishMoves()
					iMoved += 1
			gc.getGame().setScriptData(szData + "<WW2_MANILA_OPEN_CITY %d,%d>" % tPocket)
			CvUtil.pyPrint("WW2 turn %d: Manila open city: %d Philippine divisions withdraw to Bataan (%d,%d)" % (iGameTurn, iMoved, tPocket[0], tPocket[1]))
			szText = localText.getText("TXT_KEY_WW2_MANILA_OPEN_CITY", ())
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				if gc.getPlayer(iPlayer).isAlive():
					CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), tPocket[0], tPocket[1], True, True)
			return
		szPocket = szData[iTag + len("<WW2_MANILA_OPEN_CITY "):szData.find(">", iTag)]
		if szPocket == "none" or szData.find("<WW2_BATAAN_SURRENDER>") != -1:
			return
		x, y = [int(s) for s in szPocket.split(",")]
		pPlot = gc.getMap().plot(x, y)
		lUnits = [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]
		lUnits = [unit for unit in lUnits if not unit.isNone() and unit.getOwner() == 1 and unit.getNameKey() in lNames]
		if iGameTurn < 30:
			for unit in lUnits:
				unit.finishMoves()
			return
		# build 29 (Tigran, 17 Dec: 1 POW = about 10,000 prisoners; Bataan about 76,000 = 8 POWs): each surrendering division becomes an Allied POW owned by Japan, placed in Japan's city nearest to Bataan
		for unit in lUnits:
			unit.kill(False, -1)
		szWhere = self.ww2GiveJapanPOWs(len(lUnits), x, y)
		gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_BATAAN_SURRENDER>")
		CvUtil.pyPrint("WW2 turn %d: Bataan surrenders: %d Philippine divisions surrender at (%d,%d), %d POWs for Japan in %s" % (iGameTurn, len(lUnits), x, y, len(lUnits), szWhere))
		if len(lUnits) > 0:
			szText = localText.getText("TXT_KEY_WW2_BATAAN_SURRENDER", ())
			for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
				if gc.getPlayer(iPlayer).isAlive():
					CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), x, y, True, True)

	def ww2GiveJapanPOWs(self, iNum, x, y):
		'Build 29: puts iNum Allied POWs (UNIT_POW) for Japan in the Japanese city nearest to (x, y). Returns the city name for the log, or "nowhere" when Japan has no city or iNum is 0.'
		iPOW = gc.getInfoTypeForString("UNIT_POW")
		pJapan = gc.getPlayer(0)
		if iNum <= 0 or iPOW == -1 or pJapan.getNumCities() == 0:
			return "nowhere"
		pBest = None
		iBest = 10000
		(loopCity, iter) = pJapan.firstCity(False)
		while loopCity:
			iDist = plotDistance(x, y, loopCity.getX(), loopCity.getY())
			if iDist < iBest:
				iBest = iDist
				pBest = loopCity
			(loopCity, iter) = pJapan.nextCity(iter, False)
		if pBest == None:
			return "nowhere"
		for i in range(iNum):
			pJapan.initUnit(iPOW, pBest.getX(), pBest.getY(), UnitAITypes.UNITAI_WORKER, DirectionTypes.DIRECTION_SOUTH)
		return pBest.getName()

	def ww2JapaneseLandNear(self, x, y):
		'Build 29: True when a Japanese land unit stands on one of the 8 tiles around (x, y).'
		for dx in range(-1, 2):
			for dy in range(-1, 2):
				if dx == 0 and dy == 0: continue
				pPlot = gc.getMap().plot(x + dx, y + dy)
				if pPlot.isNone(): continue
				for j in range(pPlot.getNumUnits()):
					unit = pPlot.getUnit(j)
					if unit.getOwner() == 0 and unit.getDomainType() == DomainTypes.DOMAIN_LAND:
						return True
		return False

	def ww2MarchIn(self, x, y):
		'Build 30: after a surrender hands a city to Japan, the Japanese land units that can fight on the 8 tiles around it, also those still aboard ships there, march into it, so the city is not left empty. In the build 30 long run (20 Dec 2026) Singapore surrendered on turn 35 while the Japanese troops waited aboard the task force next to it; the city went to Japan with only the 8 POWs in it, and the Commonwealth retook it on turn 36. Returns how many moved. Cost: a look at 8 tiles, once per surrender.'
		iPOW = gc.getInfoTypeForString("UNIT_POW")
		iMoved = 0
		for dx in range(-1, 2):
			for dy in range(-1, 2):
				if dx == 0 and dy == 0: continue
				pPlot = gc.getMap().plot(x + dx, y + dy)
				if pPlot.isNone(): continue
				for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
					if unit.isNone() or unit.getOwner() != 0 or unit.getDomainType() != DomainTypes.DOMAIN_LAND: continue
					if unit.getUnitType() == iPOW or unit.baseCombatStr() <= 0: continue
					unit.setXY(x, y, False, True, True)
					unit.finishMoves()
					iMoved += 1
		return iMoved

	def ww2SurrenderPlot(self, pPlot, lPorts):
		'Build 29: clears one tile for a surrender. Ships and planes of nations at war with Japan sail or fly to the first city in lPorts (x, y) held by their owner or a nation at peace with it and at war with Japan; with none, they are lost. Their land units surrender (removed). Returns the number of land units removed.'
		pJapanTeam = gc.getTeam(gc.getPlayer(0).getTeam())
		iLand = 0
		for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
			if unit.isNone() or unit.getOwner() == 0: continue
			if not pJapanTeam.isAtWar(unit.getTeam()): continue
			if unit.getDomainType() == DomainTypes.DOMAIN_LAND:
				unit.kill(False, -1)
				iLand += 1
				continue
			tPort = None
			for (px, py) in lPorts:
				pPort = gc.getMap().plot(px, py).getPlotCity()
				if pPort.isNone() or pPort.getOwner() == 0: continue
				if pJapanTeam.isAtWar(pPort.getTeam()) and not gc.getTeam(pPort.getTeam()).isAtWar(unit.getTeam()):
					tPort = (px, py)
					break
			if tPort == None:
				unit.kill(False, -1)
			else:
				unit.setXY(tPort[0], tPort[1], False, True, True)
				unit.finishMoves()
		return iLand

	def ww2MessageAll(self, szKey, x, y, szColor = "COLOR_WHITE"):
		szText = localText.getText(szKey, ())
		for iPlayer in range(gc.getMAX_CIV_PLAYERS()):
			if gc.getPlayer(iPlayer).isAlive():
				CyInterface().addMessage(iPlayer, True, 20, szText, "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString(szColor)), x, y, True, True)

	def ww2SingaporePush(self, iGameTurn):
		'Build 31 (AI Japan only): turns 23-36, while Japan holds Kuala Lumpur (31,45) and Singapore is an enemy city, the Japanese troops in Kuala Lumpur cross to (33,44), the only land tile next to Singapore. The strongest one stays as garrison; from turn 27, when Singapore can surrender, a lone unit goes too. This used to run later in the turn than the surrender check, and by the next check the AI had taken the troops back, so Singapore surrendered only when the carrier fleet came with troops aboard, and never again once the fleet went to Midway first (no surrender in any run log from 20 Dec 2026 21:15 on). It also emptied Kuala Lumpur every turn. Cost: one tile, once a turn.'
		pKL = gc.getMap().plot(31, 45).getPlotCity()
		pCity = gc.getMap().plot(34, 43).getPlotCity()
		if pKL.isNone() or pKL.getOwner() != 0 or pCity.isNone() or pCity.getOwner() == 0:
			return
		if not gc.getTeam(gc.getPlayer(0).getTeam()).isAtWar(pCity.getTeam()):
			return
		iGarrison = gc.getInfoTypeForString("PROMOTION_GARRISON")
		pPlot = pKL.plot()
		lUnits = []
		for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
			if unit.isNone() or unit.getOwner() != 0 or unit.getDomainType() != DomainTypes.DOMAIN_LAND: continue
			if unit.baseCombatStr() <= 0 or unit.isHasPromotion(iGarrison): continue
			lUnits.append((unit.baseCombatStr() * (100 - unit.getDamage()), unit.getID(), unit))
		lUnits.sort()
		if len(lUnits) > 1 or iGameTurn < 27:
			lUnits = lUnits[:-1]
		for (iStr, iID, unit) in lUnits:
			unit.setXY(33, 44, False, True, True)
			unit.finishMoves()
		CvUtil.pyPrint("WW2 turn %d: Singapore push: %d Japanese units cross from Kuala Lumpur to (33,44)" % (iGameTurn, len(lUnits)))

	def ww2SingaporeSiege(self, iGameTurn):
		'Build 29 (Tigran, 16 Dec, all four: water cut, Percival surrenders, POWs, ships escape; AI Japan only). History: Singapore surrendered on 15 Feb 1942, a week after the Japanese crossed from Johor and took the reservoirs; about 80,000 British, Indian and Australian troops went into captivity (Tigran: 8 POWs). Turns 23-36, while Singapore (34,43) is not Japanese. (1) Water cut: while Japan holds Kuala Lumpur (31,45), Singapore loses 25% defense each turn and each Allied land unit in it takes 10 damage, up to 50. (2) From turn 27 (late Feb 1942), when a Japanese land unit stands next to Singapore: ships and planes in Singapore leave for Batavia (35,36) or Trincomalee (11,49), whichever an Ally holds; the land units surrender (removed); Singapore goes to Japan (as by trade: no razing); Japan gets 8 POWs in Singapore. Once, kept in the game script data.'
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_SINGAPORE_SURRENDER>") != -1:
			return
		pCity = gc.getMap().plot(34, 43).getPlotCity()
		if pCity.isNone() or pCity.getOwner() == 0:
			return
		pKL = gc.getMap().plot(31, 45).getPlotCity()
		if not pKL.isNone() and pKL.getOwner() == 0:
			pCity.changeDefenseDamage(25)
			pPlot = pCity.plot()
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
				if unit.isNone() or unit.getOwner() == 0 or unit.getDomainType() != DomainTypes.DOMAIN_LAND: continue
				if unit.getDamage() < 50:
					unit.setDamage(min(50, unit.getDamage() + 10), PlayerTypes.NO_PLAYER)
			if szData.find("<WW2_SINGAPORE_WATER>") == -1:
				gc.getGame().setScriptData(szData + "<WW2_SINGAPORE_WATER>")
				szData = gc.getGame().getScriptData()
				CvUtil.pyPrint("WW2 turn %d: Singapore's water supply cut (Japan holds Kuala Lumpur)" % iGameTurn)
				self.ww2MessageAll("TXT_KEY_WW2_SINGAPORE_WATER", 34, 43)
		if iGameTurn < 27 or not self.ww2JapaneseLandNear(34, 43):
			return
		iLand = self.ww2SurrenderPlot(pCity.plot(), ((35, 36), (11, 49)))
		gc.getPlayer(0).acquireCity(pCity, False, True)
		WW2CityClaims.ww2CityClaims(gc.getMap().plot(34, 43), 0, "Singapore surrender")
		iMarch = self.ww2MarchIn(34, 43)
		szWhere = self.ww2GiveJapanPOWs(8, 34, 43)
		gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_SINGAPORE_SURRENDER>")
		CvUtil.pyPrint("WW2 turn %d: Singapore surrenders: %d Allied land units surrender, city to Japan, %d Japanese units march in, 8 POWs for Japan in %s" % (iGameTurn, iLand, iMarch, szWhere))
		self.ww2MessageAll("TXT_KEY_WW2_SINGAPORE_SURRENDER", 34, 43)

	def ww2JavaSurrender(self, iGameTurn):
		'Build 29 (Tigran, 17 and 19 Dec; AI Japan only; works like Singapore and Bataan). History: the KNIL surrendered at Kalijati on 8 Mar 1942; Japan kept about 42,000 European KNIL and navy men in camps (Tigran, 19 Dec: 5 POWs), and small KNIL bands fought on in the hills and jungle. Turns 28-40 (early March 1942 on), once a Japanese land unit stands on Java (the land area of Batavia, 35,36) while the Netherlands still hold a city there: ships and planes in those cities leave for Darwin (59,31), Broome (51,25) or Perth (45,11), whichever an Ally holds; the two strongest Dutch land units on Java withdraw into the jungle of central Java (38,35, else 40,35, the first without Japanese units; with neither free, they surrender too) and get Immobile Garrison (PROMOTION_GARRISON) so they hold out there; every other Allied land unit on Java surrenders (removed); the Dutch cities on Java go to Japan (as by trade: no razing); Japan gets 5 POWs in its city nearest Batavia. Cost: a look at about 80 tiles a turn until it fires. Once, kept in the game script data.'
		if gc.getGame().getScriptData().find("<WW2_JAVA_SURRENDER>") != -1:
			return
		iArea = gc.getMap().plot(35, 36).getArea()
		pJapanTeam = gc.getTeam(gc.getPlayer(0).getTeam())
		lPlots = []
		bJapanese = False
		for x in range(31, 47):
			for y in range(31, 39):
				pPlot = gc.getMap().plot(x, y)
				if pPlot.isNone() or pPlot.isWater() or pPlot.getArea() != iArea: continue
				lPlots.append(pPlot)
				for j in range(pPlot.getNumUnits()):
					unit = pPlot.getUnit(j)
					if unit.getOwner() == 0 and unit.getDomainType() == DomainTypes.DOMAIN_LAND:
						bJapanese = True
		lCities = [pPlot.getPlotCity() for pPlot in lPlots if pPlot.isCity() and pPlot.getPlotCity().getOwner() == 4]
		if not bJapanese or len(lCities) == 0:
			return
		# the jungle tile the holdouts withdraw to
		tJungle = None
		for (x, y) in ((38, 35), (40, 35)):
			pPlot = gc.getMap().plot(x, y)
			if pPlot.isNone() or pPlot.isWater() or pPlot.isCity(): continue
			bTaken = False
			for j in range(pPlot.getNumUnits()):
				if pPlot.getUnit(j).getOwner() == 0:
					bTaken = True
			if not bTaken:
				tJungle = (x, y)
				break
		lDutch = []
		for pPlot in lPlots:
			for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
				if unit.isNone() or unit.getOwner() != 4 or unit.getDomainType() != DomainTypes.DOMAIN_LAND: continue
				if unit.getUnitType() == gc.getInfoTypeForString("UNIT_POW") or unit.baseCombatStr() <= 0: continue
				lDutch.append((unit.baseCombatStr(), unit))
		lDutch.sort(lambda a, b: cmp(b[0], a[0]))
		iWithdrawn = 0
		if tJungle != None:
			for (iStr, unit) in lDutch[:2]:
				unit.setXY(tJungle[0], tJungle[1], False, True, True)
				unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), True)
				unit.finishMoves()
				iWithdrawn += 1
		iLand = 0
		for pPlot in lPlots:
			if tJungle != None and pPlot.getX() == tJungle[0] and pPlot.getY() == tJungle[1]: continue
			if pPlot.isCity() and pPlot.getPlotCity().getOwner() == 4:
				iLand += self.ww2SurrenderPlot(pPlot, ((59, 31), (51, 25), (45, 11)))
			else:
				for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
					if unit.isNone() or unit.getOwner() == 0 or unit.getDomainType() != DomainTypes.DOMAIN_LAND: continue
					if pJapanTeam.isAtWar(unit.getTeam()):
						unit.kill(False, -1)
						iLand += 1
		lNames = []
		for pCity in lCities:
			lNames.append(pCity.getName())
			iCX = pCity.getX()
			iCY = pCity.getY()
			gc.getPlayer(0).acquireCity(pCity, False, True)
			WW2CityClaims.ww2CityClaims(gc.getMap().plot(iCX, iCY), 0, "Java surrender")
			self.ww2MarchIn(iCX, iCY) # build 30: no surrendered city is left empty
		szWhere = self.ww2GiveJapanPOWs(5, 35, 36)
		gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_JAVA_SURRENDER>")
		if tJungle == None:
			tJungle = (-1, -1)
		CvUtil.pyPrint("WW2 turn %d: Java surrenders: %d Allied land units surrender, %d Dutch units withdraw into the jungle at (%d,%d), %s to Japan, 5 POWs for Japan in %s" % (iGameTurn, iLand, iWithdrawn, tJungle[0], tJungle[1], ", ".join(lNames), szWhere))
		self.ww2MessageAll("TXT_KEY_WW2_JAVA_SURRENDER", 35, 36)

	def ww2MyitkyinaSurrender(self, iGameTurn):
		'Build 31 (Tigran, 22 Dec 2026: hand the entire Burma to Japanese AI from start and let them fight, the onus must be on Allies to win the quest; AI Japan only). Once, on the first of turns 24-40 when Japan holds Mandalay, Myitkyina (27,66) surrenders to Japan: its land units are lost, planes fly to India. One Japanese land unit marches in: the 18th Division if it stands within 8 tiles, else the one from the nearest city that keeps another. History: Myitkyina fell on 8 May 1942 and the 18th Division held it in 1944.'
		if gc.getGame().getScriptData().find("<WW2_MYITKYINA_SURRENDER>") != -1:
			return
		pMandalay = gc.getMap().plot(27, 63).getPlotCity()
		pCity = gc.getMap().plot(27, 66).getPlotCity()
		if pMandalay.isNone() or pMandalay.getOwner() != 0 or pCity.isNone():
			return
		if pCity.getOwner() != 0 and not gc.getTeam(gc.getPlayer(0).getTeam()).isAtWar(pCity.getTeam()):
			return
		gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_MYITKYINA_SURRENDER>")
		if pCity.getOwner() == 0:
			return
		iPOW = gc.getInfoTypeForString("UNIT_POW")
		lSources = []
		(loopCity, iter) = gc.getPlayer(0).firstCity(False)
		while loopCity:
			iDist = plotDistance(27, 66, loopCity.getX(), loopCity.getY())
			if iDist <= 8:
				pPlot = loopCity.plot()
				lUnits = [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]
				lUnits = [u for u in lUnits if not u.isNone() and u.getOwner() == 0 and u.getDomainType() == DomainTypes.DOMAIN_LAND and u.getUnitType() != iPOW and u.baseCombatStr() > 0]
				if len(lUnits) >= 2:
					for unit in lUnits:
						lSources.append((unit.getNameKey() != "18 Hoheishidan", iDist, unit.getID(), loopCity.getName()))
			(loopCity, iter) = gc.getPlayer(0).nextCity(iter, False)
		lSources.sort()
		iLand = self.ww2SurrenderPlot(pCity.plot(), ((21, 67), (17, 63), (34, 67)))
		gc.getPlayer(0).acquireCity(pCity, False, True)
		WW2CityClaims.ww2CityClaims(gc.getMap().plot(27, 66), 0, "Myitkyina surrender")
		iMarch = self.ww2MarchIn(27, 66)
		szFrom = "nowhere"
		if len(lSources) > 0:
			unit = gc.getPlayer(0).getUnit(lSources[0][2])
			unit.setXY(27, 66, False, True, True)
			unit.finishMoves()
			iMarch += 1
			szFrom = lSources[0][3]
		CvUtil.pyPrint("WW2 turn %d: Myitkyina surrenders with Mandalay: %d Allied land units lost, %d Japanese units march in (from %s)" % (iGameTurn, iLand, iMarch, szFrom))
		self.ww2MessageAll("TXT_KEY_WW2_MYITKYINA_SURRENDER", 27, 66)

	# build 32: where the Chindits form, best first: Kanpur, Delhi, Indore, Calcutta, Imphal
	lWW2ChinditPlots = ((11, 67), (6, 70), (6, 64), (17, 63), (21, 67))
	# the promotions the unit had on the starting map
	lWW2ChinditPromotions = ["PROMOTION_MARCH", "PROMOTION_COMMANDO", "PROMOTION_WOODSMAN1", "PROMOTION_WOODSMAN2", "PROMOTION_WOODSMAN3", "PROMOTION_CITY_GARRISON1", "PROMOTION_DRILL1", "PROMOTION_DRILL2"]

	def ww2ChinditsArrive(self):
		'Build 32 (Tigran, 23 Dec 2026: "for British player remove initial Chindits. no new event just announcement to this effect: Orde Wingate was summoned to organize CHindits March 1942 and then place a unit. no events"). The same British Infantry \'43 that used to stand on the map from the start, now in the first of these cities the Commonwealth holds. History: Wavell called Wingate to the theater early in 1942, he reached Burma in March, and his 77th Indian Infantry Brigade trained in the jungles of central India that summer.'
		pBritain = gc.getPlayer(2)
		if not pBritain.isAlive():
			return
		# a game started on the older map still has the first Chindits
		(unit, iter) = pBritain.firstUnit(False)
		while unit:
			if not unit.isDead() and unit.getNameNoDesc() == "Chindits":
				CvUtil.pyPrint("WW2 Chindits: already on the map, no second unit")
				return
			(unit, iter) = pBritain.nextUnit(iter, False)
		for (x, y) in self.lWW2ChinditPlots:
			pPlot = gc.getMap().plot(x, y)
			if pPlot.isCity() and pPlot.getOwner() == 2:
				break
		else:
			CvUtil.pyPrint("WW2 Chindits: the Commonwealth holds none of their cities, they do not come")
			return
		unit = pBritain.initUnit(gc.getInfoTypeForString("UNIT_BRITISH_INFANTRY_2"), x, y, UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName("Chindits")
		for szPromotion in self.lWW2ChinditPromotions:
			unit.setHasPromotion(gc.getInfoTypeForString(szPromotion), True)
		unit.setExperience(5, -1)
		unit.setLevel(3)
		CvUtil.pyPrint("WW2 Chindits: they form at (%d,%d), unit id %d" % (x, y, unit.getID()))
		# build 37: the 3/2nd Gurkha Rifles, the Gurkha battalion of the first Chindit expedition (1943)
		import CvRandomEventInterface
		CvRandomEventInterface.ww2AddGurkhas(pBritain, x, y, "CHINDITS")
		self.ww2MessageAll("TXT_KEY_WW2_CHINDITS_FORMED", x, y, "COLOR_YELLOW")

	# build 32: the two American units of the CBI Theater. Name, unit, last turn AI America keeps it as garrison, the towns it marches
	# on in order, whether it comes only while Japan or Siam holds the first of them, and its message
	lWW2CBIUnits = [
		("Merrill's Marauders (5307th)", "UNIT_GI_2", 86, ((27, 66),), True, "TXT_KEY_WW2_MARAUDERS_ARRIVED"),
		("MARS Task Force (5332nd Brigade)", "UNIT_GI_3", 108, ((27, 66), (27, 63)), False, "TXT_KEY_WW2_MARS_ARRIVED")]
	# Box Defense: they lived on C-47 parachute drops. March is left out on purpose: malaria wears them down
	lWW2CBIPromotions = ["PROMOTION_WOODSMAN1", "PROMOTION_WOODSMAN2", "PROMOTION_WOODSMAN3", "PROMOTION_COMMANDO", "PROMOTION_WW2_BOX_DEFENSE"]
	# camps next to Myitkyina and Mandalay, best first: jungle hills on the way there, then the other open sides
	dWW2CBICamps = {(27, 66): ((26, 67), (26, 66), (27, 65), (28, 65)), (27, 63): ((27, 64), (28, 64), (26, 64), (26, 62))}

	def ww2CBIPromote(self, unit):
		for szPromotion in self.lWW2CBIPromotions:
			unit.setHasPromotion(gc.getInfoTypeForString(szPromotion), True)

	def ww2CBIArrive(self, iUnit):
		'Build 32 (Tigran, 22 Dec 2026: "Merrill\'s Marauders (5307th Composite Unit) is certainly the most famous American ground combat unit in the China-Burma-India (CBI) Theater"; "a simple yellow line announcing to all they have arrived is enough"; "Do the same work for MARS Task Force", "lets make them one unit but GI 45 instead"). One American unit at Myitkyina if its side holds it, else Dinjan, Imphal or Calcutta. History: about 3,000 Marauders marched out of Ledo in late February 1944 and took the airfield of Myitkyina on 17 May; the MARS Task Force, built around their survivors, marched south from Myitkyina in November and December 1944 and reached the Burma Road on 17 January 1945.'
		(szName, szUnit, iLastTurn, lTowns, bOnlyIfEnemy, szKey) = self.lWW2CBIUnits[iUnit]
		pUS = gc.getPlayer(1)
		if not pUS.isAlive():
			return
		if bOnlyIfEnemy and gc.getMap().plot(lTowns[0][0], lTowns[0][1]).getOwner() not in WW2Vichy.japaneseSide():
			CvUtil.pyPrint("WW2 CBI: Japan does not hold Myitkyina, %s does not come" % szName)
			return
		import CvRandomEventInterface
		lPlots = ((27, 66),) + CvRandomEventInterface.WW2_LEDO_ALLIED_PLOTS
		pPlot = CvRandomEventInterface.ww2LedoPlot(1, lPlots)
		# ww2LedoPlot falls back on the American capital, which is no use here
		if pPlot is None or (pPlot.getX(), pPlot.getY()) not in lPlots:
			CvUtil.pyPrint("WW2 CBI: Dinjan, Imphal and Calcutta are all lost, %s does not come" % szName)
			return
		unit = pUS.initUnit(gc.getInfoTypeForString(szUnit), pPlot.getX(), pPlot.getY(), UnitAITypes.UNITAI_ATTACK, DirectionTypes.DIRECTION_SOUTH)
		unit.setName(szName)
		self.ww2CBIPromote(unit)
		if not pUS.isHuman():
			unit.setUnitAIType(UnitAITypes.UNITAI_UNKNOWN) # see ww2CBIMarch
		if gc.getGame().getScriptData().find("<WW2_CBI_UNITS>") == -1:
			gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_CBI_UNITS>")
		CvUtil.pyPrint("WW2 CBI: %s arrives at (%d,%d), unit id %d" % (szName, pPlot.getX(), pPlot.getY(), unit.getID()))
		self.ww2MessageAll(szKey, pPlot.getX(), pPlot.getY(), "COLOR_YELLOW")

	def ww2CBITurn(self, iGameTurn):
		'Build 32: end of each American turn while one of the two lives. An upgrade takes away promotions that can be earned (CvUnit::applyWW2UpgradeExperience); they get theirs back. Then AI America\'s march. Cost: one pass over America\'s units a turn, until both are lost.'
		lFound = []
		(unit, iter) = gc.getPlayer(1).firstUnit(False)
		while unit:
			if not unit.isDead():
				szName = unit.getNameNoDesc()
				for tUnit in self.lWW2CBIUnits:
					if szName == tUnit[0]:
						lFound.append((unit, tUnit))
			(unit, iter) = gc.getPlayer(1).nextUnit(iter, False)
		if len(lFound) == 0:
			gc.getGame().setScriptData(gc.getGame().getScriptData().replace("<WW2_CBI_UNITS>", ""))
			CvUtil.pyPrint("WW2 turn %d: no American CBI unit is left" % iGameTurn)
			return
		for (unit, tUnit) in lFound:
			self.ww2CBIPromote(unit)
			if not gc.getPlayer(1).isHuman():
				self.ww2CBIMarch(unit, tUnit, iGameTurn)

	def ww2CBIOdds(self, unit, tTown):
		'Build 32: the unit\'s odds, of 1000, against the best defender of the town, also from a distance; 1000 if nobody defends it.'
		pDefender = gc.getMap().plot(tTown[0], tTown[1]).getBestDefender(-1, 1, unit, True, False, False)
		if pDefender.isNone():
			return 1000
		return getCombatOdds(unit, pDefender)

	def ww2CBISiege(self, tTown):
		'Build 32: the tiles next to the town where 3 or more land units of nations fighting its owner stand, the most first. The Marauders and the MARS Task Force join such a siege.'
		iTownTeam = gc.getMap().plot(tTown[0], tTown[1]).getTeam()
		lStacks = []
		for x in range(tTown[0] - 1, tTown[0] + 2):
			for y in range(tTown[1] - 1, tTown[1] + 2):
				if (x, y) == tTown:
					continue
				pPlot = gc.getMap().plot(x, y)
				iCount = 0
				for j in range(pPlot.getNumUnits()):
					unit = pPlot.getUnit(j)
					if unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canFight() and gc.getTeam(unit.getTeam()).isAtWar(iTownTeam):
						iCount += 1
				if iCount >= 3:
					lStacks.append((-iCount, x, y))
		lStacks.sort()
		return [(x, y) for (iCount, x, y) in lStacks]

	def ww2CBIApproach(self, tTown):
		'Build 32: how many tiles from the town the nearest Allied army on its way there is (4 or more land units on one tile, not in a city or a fort, within 5 tiles); 99 if there is none.'
		iTownTeam = gc.getMap().plot(tTown[0], tTown[1]).getTeam()
		iFort = gc.getInfoTypeForString("IMPROVEMENT_FORT")
		iBest = 99
		for x in range(tTown[0] - 5, tTown[0] + 6):
			for y in range(tTown[1] - 5, tTown[1] + 6):
				pPlot = gc.getMap().plot(x, y)
				if pPlot.getNumUnits() < 4 or pPlot.isCity() or pPlot.getImprovementType() == iFort:
					continue
				iCount = 0
				for j in range(pPlot.getNumUnits()):
					unit = pPlot.getUnit(j)
					if unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canFight() and gc.getTeam(unit.getTeam()).isAtWar(iTownTeam):
						iCount += 1
				if iCount >= 4:
					iBest = min(iBest, plotDistance(x, y, tTown[0], tTown[1]))
		return iBest

	def ww2CBIShelters(self, unit):
		'Build 32: Myitkyina, Dinjan, Imphal and Calcutta while not in enemy hands, the nearest first, then Fort Hertz (28,68), which can only be reached around Myitkyina.'
		import CvRandomEventInterface
		pTeam = gc.getTeam(gc.getPlayer(1).getTeam())
		lCities = []
		for (x, y) in ((27, 66),) + CvRandomEventInterface.WW2_LEDO_ALLIED_PLOTS:
			pPlot = gc.getMap().plot(x, y)
			if pPlot.isCity() and not pTeam.isAtWar(pPlot.getTeam()):
				lCities.append((plotDistance(unit.getX(), unit.getY(), x, y), x, y))
		lCities.sort()
		lShelters = [(x, y) for (iDist, x, y) in lCities]
		pFort = gc.getMap().plot(28, 68)
		if pFort.getImprovementType() == gc.getInfoTypeForString("IMPROVEMENT_FORT") and pFort.getOwner() != -1 and not pTeam.isAtWar(pFort.getTeam()):
			lShelters.append((28, 68))
		return lShelters

	def ww2CBIMarch(self, unit, tUnit, iGameTurn):
		'Build 32, AI America only. With the AI type "unknown" the DLL lets the unit wait out its turn (CvUnitAI::AI_update), so it is not flown or shipped elsewhere; here, at the end of it, it uses its own unused moves. It waits in a friendly city (or Fort Hertz) while its odds against the first of its towns in enemy hands are under 60 percent or it is hurt. When Allied troops besiege the town (ww2CBISiege) it joins their stack at once, and attacks with them at 60 percent. When an Allied army is on its way (ww2CBIApproach) it sets out too, so as not to come after the battle as in the second build 32 game, but steps next to the town only once that army is within 3 tiles of it. At 60 percent or better it marches to a camp next to the town and gets the attack AI for one turn, so the assault itself is a normal AI attack; if the odds drop on the way it goes back. The first build 32 game had it camp at once, at odds of 0.3 and 9 percent: the Marauders were lost in 2 turns, and the MARS Task Force threw itself at the town as soon as its orders ended. So the orders now last as long as such a town is in enemy hands. With none left it garrisons the last one, through the last turn in the table; then the usual AI takes over.'
		(szName, szUnit, iLastTurn, lTowns, bOnlyIfEnemy, szKey) = tUnit
		pTeam = gc.getTeam(gc.getPlayer(1).getTeam())
		tTown = None
		for (x, y) in lTowns:
			pPlot = gc.getMap().plot(x, y)
			if pPlot.isCity() and pTeam.isAtWar(pPlot.getTeam()):
				tTown = (x, y)
				break
		if tTown == None and iGameTurn > iLastTurn:
			if unit.getUnitAIType() == UnitAITypes.UNITAI_UNKNOWN:
				unit.setUnitAIType(UnitAITypes.UNITAI_ATTACK)
			return
		unit.setUnitAIType(UnitAITypes.UNITAI_UNKNOWN)
		if unit.isCargo():
			return
		tHere = (unit.getX(), unit.getY())
		bGo = False
		if tTown == None:
			lTargets = [lTowns[-1]]
		else:
			iOdds = self.ww2CBIOdds(unit, tTown)
			lSiege = self.ww2CBISiege(tTown)
			iApproach = self.ww2CBIApproach(tTown)
			bGo = (iOdds >= 600 or len(lSiege) > 0 or iApproach < 99) and unit.getDamage() <= 20
			if len(lSiege) > 0 and bGo:
				lTargets = lSiege
			elif bGo:
				lTargets = self.dWW2CBICamps[tTown]
			else:
				lTargets = self.ww2CBIShelters(unit)
			CvUtil.pyPrint("WW2 turn %d: %s at (%d,%d), odds %d of 1000 against (%d,%d), damage %d" % (iGameTurn, szName, tHere[0], tHere[1], iOdds, tTown[0], tTown[1], unit.getDamage()))
		if tHere not in lTargets and unit.movesLeft() > 0:
			for (x, y) in lTargets:
				if not unit.generatePath(gc.getMap().plot(x, y), 0, False, None):
					continue
				pEnd = unit.getPathEndTurnPlot()
				(iX, iY) = (pEnd.getX(), pEnd.getY())
				bEnemy = pEnd.isCity() and pTeam.isAtWar(pEnd.getTeam())
				for j in range(pEnd.getNumUnits()):
					if pTeam.isAtWar(pEnd.getUnit(j).getTeam()):
						bEnemy = True
				if bGo and iOdds < 600 and len(lSiege) == 0 and iApproach > 3 and plotDistance(iX, iY, tTown[0], tTown[1]) <= 1:
					continue
				if bEnemy or (iX, iY) == tHere:
					continue
				unit.setXY(iX, iY, False, True, True)
				unit.finishMoves()
				CvUtil.pyPrint("WW2 turn %d: %s marches to (%d,%d) on the way to (%d,%d)" % (iGameTurn, szName, iX, iY, x, y))
				break
		if bGo and plotDistance(unit.getX(), unit.getY(), tTown[0], tTown[1]) == 1 and self.ww2CBIOdds(unit, tTown) >= 600:
			unit.setUnitAIType(UnitAITypes.UNITAI_ATTACK)
			CvUtil.pyPrint("WW2 turn %d: %s attacks (%d,%d) next turn" % (iGameTurn, szName, tTown[0], tTown[1]))

	def ww2JungleFortMedic(self, unit):
		'''Build 34 (Tigran, 26 Dec 2026: "if a script is sending any unit to jungled fort the very first one always given Medic I
		promotion (to survive)"; and of Munda: "the original Garrison should clearly have medic 1, or else they will die there").
		Every script that sends the first unit to a Fort calls this after the move: in jungle it gets Medic I.'''
		pPlot = unit.plot()
		if pPlot.getImprovementType() == gc.getInfoTypeForString("IMPROVEMENT_FORT") and pPlot.getFeatureType() == gc.getInfoTypeForString("FEATURE_JUNGLE"):
			unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_MEDIC1"), True)
			CvUtil.pyPrint("WW2: %s gets Medic I in the jungle Fort at (%d,%d)" % (unit.getName(), pPlot.getX(), pPlot.getY()))

	def ww2ManusGarrison(self, iGameTurn):
		'Build 32 (Tigran, 23 Dec 2026: "we need to get it occupied", "scripted Allied Garrison relocation connected to some event", "The name of that random Garrison must be Manus Base Garrison"). Once the quest Return to the Philippines has begun, and not before late February 1944 (turn 75), one EXISTING Garrison picked at random moves to the empty Fort on Manus (73,41) and takes that name. History: the 1st Cavalry Division landed on 29 February 1944, and the fleet for Leyte gathered in Seeadler Harbor. Without the quest it moves by turn 85, right after the quest\'s last start date. It never lands on enemy units: it waits for the tile to be free until the quest is decided on turn 95, then the plan is dropped. An empty Fort in enemy hands is taken. America\'s Garrisons come first, then the Commonwealth\'s, then the Dutch: unnamed ones, at most half damaged, in cities with 2 or more other defenders and no enemy within 2 tiles. If there is none, America gets a new Garrison. Cost: one tile a turn on turns 74 to 94; one pass over at most three nations\' units, once.'
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_MANUS>") != -1:
			return
		pPlot = gc.getMap().plot(73, 41)
		if pPlot.getImprovementType() != gc.getInfoTypeForString("IMPROVEMENT_FORT"):
			return
		if iGameTurn < 84:
			iQuest = gc.getInfoTypeForString("EVENT_RETURN_TO_PHILIPPINES_1")
			if gc.getPlayer(0).getEventOccured(iQuest) is None and gc.getPlayer(1).getEventOccured(iQuest) is None:
				return
		lOwners = [iPlayer for iPlayer in (1, 2, 4) if gc.getPlayer(iPlayer).isAlive()]
		if len(lOwners) == 0:
			return
		iTeam = gc.getPlayer(lOwners[0]).getTeam()
		pTeam = gc.getTeam(iTeam)
		bHeld = False
		for j in range(pPlot.getNumUnits()):
			unit = pPlot.getUnit(j)
			if pTeam.isAtWar(unit.getTeam()):
				CvUtil.pyPrint("WW2 turn %d: enemy units hold Manus, the Garrison waits" % iGameTurn)
				return
			if unit.getTeam() == iTeam and unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canFight():
				bHeld = True
		gc.getGame().setScriptData(szData + "<WW2_MANUS>")
		if bHeld:
			CvUtil.pyPrint("WW2 turn %d: the Allies already hold Manus, no Garrison is moved" % iGameTurn)
			return

		pGarrison = None
		szFrom = ""
		for iPlayer in lOwners:
			lSpare = self.ww2SpareGarrisons(iPlayer)
			if len(lSpare) > 0:
				pGarrison = lSpare[gc.getGame().getSorenRandNum(len(lSpare), "WW2 Manus Garrison")]
				szFrom = pGarrison.plot().getPlotCity().getName()
				pGarrison.setXY(73, 41, False, True, True)
				break
		if pGarrison is None:
			iPlayer = lOwners[0]
			pGarrison = gc.getPlayer(iPlayer).initUnit(gc.getInfoTypeForString("UNIT_MACHINE_GUN"), 73, 41, UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
		pGarrison.setName("Manus Base Garrison")
		self.ww2JungleFortMedic(pGarrison) # build 34: Medic I if Manus is ever in jungle
		pGarrison.finishMoves()
		if not gc.getPlayer(iPlayer).isHuman():
			pGarrison.setUnitAIType(UnitAITypes.UNITAI_UNKNOWN) # the computer leaves it there, see ww2CBIMarch
		CvUtil.pyPrint("WW2 turn %d: Manus Base Garrison of player %d lands on Manus, from %s, unit id %d" % (iGameTurn, iPlayer, szFrom or "nowhere (new unit)", pGarrison.getID()))
		self.ww2MessageAll("TXT_KEY_WW2_MANUS_OCCUPIED", 73, 41, "COLOR_YELLOW")
		# only its owner is told which city it left
		if szFrom != "" and gc.getPlayer(iPlayer).isHuman():
			CyInterface().addMessage(iPlayer, True, 20, localText.getText("TXT_KEY_WW2_MANUS_FROM", (szFrom,)), "", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_YELLOW")), 73, 41, True, True)

	def ww2SpareGarrisons(self, iPlayer):
		'Build 32: the nation\'s unnamed Garrisons, at most half damaged, in cities that keep at least 2 other land defenders and have no enemy unit within 2 tiles.'
		lTypes = [gc.getInfoTypeForString("UNIT_MACHINE_GUN"), gc.getInfoTypeForString("UNIT_MACHINE_GUN_44")]
		pTeam = gc.getTeam(gc.getPlayer(iPlayer).getTeam())
		dSafe = {}
		lSpare = []
		(unit, iter) = gc.getPlayer(iPlayer).firstUnit(False)
		while unit:
			if unit.getUnitType() in lTypes and not unit.isDead() and not unit.isCargo() and unit.getNameNoDesc() == "" and unit.getDamage() <= 50 and unit.plot().isCity():
				tCity = (unit.getX(), unit.getY())
				if tCity not in dSafe:
					pCity = unit.plot()
					iDefenders = 0
					for j in range(pCity.getNumUnits()):
						pOther = pCity.getUnit(j)
						if pOther.getDomainType() == DomainTypes.DOMAIN_LAND and pOther.canFight() and not pOther.isCargo():
							iDefenders += 1
					dSafe[tCity] = iDefenders >= 3
					for x in range(tCity[0] - 2, tCity[0] + 3):
						for y in range(tCity[1] - 2, tCity[1] + 3):
							pNear = gc.getMap().plot(x, y)
							if pNear is None or pNear.isNone():
								continue
							for j in range(pNear.getNumUnits()):
								if pTeam.isAtWar(pNear.getUnit(j).getTeam()):
									dSafe[tCity] = False
				if dSafe[tCity]:
					lSpare.append(unit)
			(unit, iter) = gc.getPlayer(iPlayer).nextUnit(iter, False)
		return lSpare

	lWW2BurmaDivisions = ["New 38th Division", "New 22nd Division", "200th Division", "New 30th Division", "14th Division", "50th Division"]
	lWW2BurmaGuns = ["5th Artillery Regiment", "4th Artillery Regiment", "12th Artillery Regiment"]

	def ww2BurmaRoster(self, iGameTurn):
		'Build 31 (Tigran, 22 Dec 2026: designate historically named KMT divisions with a couple of artillery to follow Stilwell; AI China only). The DLL (ww2IsBurmaRoster) knows the Burma army by these names. Names that no living unit bears go to EXISTING unnamed Chinese Infantry and guns, nearest to Kunming (34,67) first, within 10 tiles, in cities that keep at least 4 other defenders; no unit is given. All at once the first time, then one name a turn. The 200th Division, China\'s only motorized one, is the tank at Kweilin and is never replaced. Cost: one pass over China\'s units a turn.'
		pChina = gc.getPlayer(3)
		lInfantry = [gc.getInfoTypeForString("UNIT_CHINESE_INFANTRY")]
		iAttack = UnitAITypes.UNITAI_ATTACK
		iGunAI = UnitAITypes.UNITAI_COLLATERAL
		lNames = self.lWW2BurmaDivisions + self.lWW2BurmaGuns
		dHave = {}
		lFree = []
		(unit, iter) = pChina.firstUnit(False)
		while unit:
			if not unit.isDead() and unit.getDomainType() == DomainTypes.DOMAIN_LAND:
				szName = unit.getNameNoDesc()
				bGun = gc.getUnitInfo(unit.getUnitType()).getBombardRate() > 0
				if szName in lNames:
					dHave[szName] = 1
					iAI = iAttack
					if bGun:
						iAI = iGunAI
					if unit.getUnitAIType() != iAI:
						unit.setUnitAIType(iAI)
				elif (bGun or unit.getUnitType() in lInfantry) and not unit.isCargo() and (len(szName) == 0 or szName[:7] == "Xinbian"):
					pCity = unit.plot().getPlotCity()
					iDist = plotDistance(34, 67, unit.getX(), unit.getY())
					if iDist <= 10 and not pCity.isNone() and pCity.getOwner() == 3:
						lFree.append((iDist, unit.getID(), bGun))
			(unit, iter) = pChina.nextUnit(iter, False)
		lFree.sort()
		szData = gc.getGame().getScriptData()
		iMax = 1
		if szData.find("<WW2_BURMA_ROSTER>") == -1:
			gc.getGame().setScriptData(szData + "<WW2_BURMA_ROSTER>")
			iMax = len(lNames)
		dTaken = {}
		for szName in lNames:
			if iMax <= 0:
				break
			if dHave.has_key(szName) or szName == "200th Division":
				continue
			bWantGun = szName in self.lWW2BurmaGuns
			for i in range(len(lFree)):
				(iDist, iID, bGun) = lFree[i]
				if bool(bGun) != bWantGun:
					continue
				unit = pChina.getUnit(iID)
				tPlot = (unit.getX(), unit.getY())
				if not dTaken.has_key(tPlot):
					# defenders already in the Burma army do not count for the city
					pPlot = unit.plot()
					iNamed = 0
					for j in range(pPlot.getNumUnits()):
						other = pPlot.getUnit(j)
						if not other.isNone() and other.getOwner() == 3 and other.getNameNoDesc() in lNames:
							iNamed += 1
					dTaken[tPlot] = iNamed
				if not bGun and unit.plot().getNumDefenders(3) - dTaken[tPlot] <= 4:
					continue
				dTaken[tPlot] += 1
				unit.setName(szName)
				if bGun:
					unit.setUnitAIType(iGunAI)
				else:
					unit.setUnitAIType(iAttack)
				del lFree[i]
				iMax -= 1
				CvUtil.pyPrint("WW2 turn %d: %s joins China's Burma army at (%d,%d)" % (iGameTurn, szName, tPlot[0], tPlot[1]))
				break

	def ww2StilwellFollows(self, iGameTurn):
		'Build 31: America moves before China, so Stilwell would stand alone in the jungle each time the Chinese divisions march on. At the end of the Chinese turn he uses his own unused moves to reach their stack (3 or more units, outside the cities or in Myitkyina), only when he can get there this turn; it costs him the rest of his moves. AI America only. Cost: a pass over two unit lists a turn.'
		pStilwell = None
		iGeneral = gc.getInfoTypeForString("UNIT_GREAT_GENERAL")
		(unit, iter) = gc.getPlayer(1).firstUnit(False)
		while unit:
			if unit.getUnitType() == iGeneral and unit.getNameNoDesc().find("Stilwell") != -1:
				pStilwell = unit
				break
			(unit, iter) = gc.getPlayer(1).nextUnit(iter, False)
		if pStilwell == None or pStilwell.isCargo() or pStilwell.movesLeft() <= 0:
			return
		lNames = self.lWW2BurmaDivisions + self.lWW2BurmaGuns
		dStacks = {}
		(unit, iter) = gc.getPlayer(3).firstUnit(False)
		while unit:
			if unit.getNameNoDesc() in lNames:
				tPlot = (unit.getX(), unit.getY())
				if tPlot == (27, 66) or not unit.plot().isCity():
					dStacks[tPlot] = dStacks.get(tPlot, 0) + 1
			(unit, iter) = gc.getPlayer(3).nextUnit(iter, False)
		tBest = None
		for tPlot in dStacks.keys():
			if dStacks[tPlot] >= 3 and (tBest == None or dStacks[tPlot] > dStacks[tBest]):
				tBest = tPlot
		if tBest == None or tBest == (pStilwell.getX(), pStilwell.getY()):
			return
		pTo = gc.getMap().plot(tBest[0], tBest[1])
		if not pStilwell.generatePath(pTo, 0, False, None):
			return
		pEnd = pStilwell.getPathEndTurnPlot()
		if pEnd.getX() != tBest[0] or pEnd.getY() != tBest[1]:
			return
		pStilwell.setXY(tBest[0], tBest[1], False, True, True)
		pStilwell.finishMoves()
		CvUtil.pyPrint("WW2 turn %d: Stilwell follows the Chinese divisions to (%d,%d)" % (iGameTurn, tBest[0], tBest[1]))

	def ww2PadangPush(self, iGameTurn):
		'Build 29 (Tigran, 19 Dec: add Padang to the Centrifugal Offensive; AI Japan only). Padang (29,42) fell in only 1 of 3 build 29 games (turn 94), since the Medan force stayed in Medan as its garrison. History: the Imperial Guards went on from Medan down Sumatra in March 1942, and the Dutch on Sumatra surrendered on 28 March. Turns 23-40, once, on the first turn Japan holds Medan (27,46) while Padang is not Japanese: (1) up to 2 Japanese Garrison \'41 (UNIT_MACHINE_GUN) move into Medan from the Japanese cities nearest it that hold at least 2 of them (each such city keeps one); (2) if Medan then still has a Japanese defender, the Japanese land units in Medan that can attack march to the hills next to Padang (28,43; else the jungle at 29,43, the first without Allied units) and Padang\'s defenses go to 0. Cost: one look at Japan\'s cities, once. Kept in the game script data.'
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_PADANG_PUSH>") != -1:
			return
		pMedan = gc.getMap().plot(27, 46).getPlotCity()
		pPadang = gc.getMap().plot(29, 42).getPlotCity()
		if pMedan.isNone() or pMedan.getOwner() != 0 or pPadang.isNone() or pPadang.getOwner() == 0:
			return
		pJapan = gc.getPlayer(0)
		iGarrison = gc.getInfoTypeForString("UNIT_MACHINE_GUN")
		lSources = []
		(loopCity, iter) = pJapan.firstCity(False)
		while loopCity:
			if not (loopCity.getX() == 27 and loopCity.getY() == 46):
				pPlot = loopCity.plot()
				lG = [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]
				lG = [u for u in lG if not u.isNone() and u.getOwner() == 0 and u.getUnitType() == iGarrison]
				if len(lG) >= 2:
					lSources.append((plotDistance(27, 46, loopCity.getX(), loopCity.getY()), loopCity.getName(), lG))
			(loopCity, iter) = pJapan.nextCity(iter, False)
		lSources.sort()
		lFrom = []
		iMoved = 0
		for (iDist, szName, lG) in lSources:
			for unit in lG[:len(lG) - 1]:
				if iMoved >= 2: break
				unit.setXY(27, 46, False, True, True)
				unit.finishMoves()
				iMoved += 1
				lFrom.append(szName)
			if iMoved >= 2: break
		pPlot = pMedan.plot()
		lUnits = [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]
		lUnits = [u for u in lUnits if not u.isNone() and u.getOwner() == 0 and u.getDomainType() == DomainTypes.DOMAIN_LAND]
		lAttack = [u for u in lUnits if u.canAttack() and u.getUnitType() != iGarrison]
		pJapanTeam = gc.getTeam(pJapan.getTeam())
		tStage = None
		for (x, y) in ((28, 43), (29, 43)):
			pStage = gc.getMap().plot(x, y)
			if pStage.isNone() or pStage.isWater() or pStage.isCity(): continue
			bEnemy = False
			for j in range(pStage.getNumUnits()):
				if pJapanTeam.isAtWar(pStage.getUnit(j).getTeam()):
					bEnemy = True
			if not bEnemy:
				tStage = (x, y)
				break
		iMarched = 0
		if tStage != None and len(lAttack) > 0 and len(lUnits) > len(lAttack):
			for unit in lAttack:
				unit.setXY(tStage[0], tStage[1], False, True, True)
				unit.finishMoves()
				iMarched += 1
			pPadang.changeDefenseDamage(100)
		gc.getGame().setScriptData(gc.getGame().getScriptData() + "<WW2_PADANG_PUSH>")
		if tStage == None:
			tStage = (-1, -1)
		CvUtil.pyPrint("WW2 turn %d: Padang push: %d Garrisons to Medan (from %s), %d units march from Medan to (%d,%d) next to Padang" % (iGameTurn, iMoved, ", ".join(lFrom), iMarched, tStage[0], tStage[1]))

	def ww2JapaneseGarrisonsAt(self, x, y):
		'The Japanese Garrisons (UNIT_MACHINE_GUN) on this tile.'
		iGarrison = gc.getInfoTypeForString("UNIT_MACHINE_GUN")
		pPlot = gc.getMap().plot(x, y)
		lUnits = [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]
		return [u for u in lUnits if not u.isNone() and u.getOwner() == 0 and u.getUnitType() == iGarrison]

	def ww2HanoiGarrisons(self, iGameTurn):
		'Build 32 (Tigran, 24 Dec 2026: "Give those 2 unnamed Garrisons in Hanoi Immobile promotion and script them to relocate into last 2 remaining cities in Borneo", "and the other one in West Kalimantan", "make the trigger the fall of Balikpapan"; AI Japan only). The trigger was Banjarmasin first, but Japan took it in only 3 of 7 build 30 games and in neither autorun of 24 Dec, while Balikpapan (Tarakan then) fell on turn 22 in all 7. Banjarmasin (43,39) and Pontianak (39,42, West Kalimantan; Ketapang at 39,41 before) are the last two Borneo cities of the Centrifugal Offensive. From turn 23, while Japan holds Balikpapan (46,43): one Garrison with Immobile Garrison goes from Hanoi to Banjarmasin, the other to Pontianak. It is placed inside the city, whoever holds it (Tigran: "place those Hanoi garrisons directly INSIDE Dutch cities, it will push defenders out"): the game then gives Japan the city and moves the defenders to the nearest free tile, as at Ternate. History: the Japanese took Pontianak in late January 1942 and Banjarmasin on 10 February, almost without a fight. Each city gets one, once, kept in the game script data. While Balikpapan is not Japanese they stay in Hanoi; a dead one is not replaced. They start with Immobile Garrison on the map, for a human Japan too, and keep it. Cost: a few tile lookups a turn.'
		if not WW2Vichy.isVassal(): # from the break on a Garrison in Hanoi is part of the coup's garrison
			return
		szData = gc.getGame().getScriptData()
		iLeft = 2 - szData.count("<WW2_HANOI_TO_BANJARMASIN>") - szData.count("<WW2_HANOI_TO_PONTIANAK>")
		if iLeft <= 0:
			return
		# they used to be found by their promotion, so in a game or start save begun before it existed neither ever left
		iPromo = gc.getInfoTypeForString("PROMOTION_GARRISON")
		lUnits = self.ww2JapaneseGarrisonsAt(35, 62)[:iLeft]
		for unit in lUnits:
			unit.setHasPromotion(iPromo, True)
		pBalikpapan = gc.getMap().plot(46, 43)
		if iGameTurn % 12 == 0 or iGameTurn == 23:
			CvUtil.pyPrint("WW2 turn %d: %d Garrisons in Hanoi for Borneo; owners: Balikpapan %d, Banjarmasin %d, Pontianak %d" % (iGameTurn, len(lUnits), pBalikpapan.getOwner(), gc.getMap().plot(43, 39).getOwner(), gc.getMap().plot(39, 42).getOwner()))
		if not pBalikpapan.isCity() or pBalikpapan.getOwner() != 0:
			return
		pJapanTeam = gc.getTeam(gc.getPlayer(0).getTeam())
		for (x, y, szTag) in ((43, 39, "<WW2_HANOI_TO_BANJARMASIN>"), (39, 42, "<WW2_HANOI_TO_PONTIANAK>")):
			if len(lUnits) == 0:
				return
			if gc.getGame().getScriptData().find(szTag) != -1:
				continue
			pPlot = gc.getMap().plot(x, y)
			if not pPlot.isCity() or (pPlot.getOwner() != 0 and not pJapanTeam.isAtWar(pPlot.getTeam())):
				continue
			unit = lUnits.pop(0)
			unit.setXY(x, y, False, True, True)
			unit.finishMoves()
			gc.getGame().setScriptData(gc.getGame().getScriptData() + szTag)
			CvUtil.pyPrint("WW2 turn %d: a Garrison from Hanoi moves to (%d,%d) on Borneo" % (iGameTurn, x, y))

	def ww2PhnomPenhGarrisons(self, iGameTurn):
		'Build 32 (Tigran, 24 Dec 2026: "Sibu and Kudat need to get Garrisons too, but AFTER capture. Fly them out of Phnom Pen"; AI Japan only). Both British cities fell on turn 22 in all 7 build 30 games, but the turn 22 follow-up sends the landing troops on to Waingapoe and Balikpapan, which left them empty: the Dutch walked into Sibu on turn 25 in 2 of the 7. From turn 22: once Japan holds Sibu (41,45), one of the two Japanese Garrisons in Phnom-Penh (33,53) is placed there, and the other in Kudat (45,48) once that is Japanese. Unlike the Hanoi pair they never take a city. They get Immobile Garrison on arrival, so the AI leaves them there. Each city gets one, once, kept in the game script data; a dead one is not replaced. Cost: a few tile lookups a turn until both have left.'
		if not WW2Vichy.isVassal(): # from the break on they have left Phnom-Penh with the other Japanese troops
			return
		for (x, y, szTag) in ((41, 45, "<WW2_PHNOMPENH_TO_SIBU>"), (45, 48, "<WW2_PHNOMPENH_TO_KUDAT>")):
			if gc.getGame().getScriptData().find(szTag) != -1:
				continue
			pPlot = gc.getMap().plot(x, y)
			if not pPlot.isCity() or pPlot.getPlotCity().getOwner() != 0:
				continue
			lUnits = self.ww2JapaneseGarrisonsAt(33, 53)
			if len(lUnits) == 0:
				return
			unit = lUnits[0]
			unit.setXY(x, y, False, True, True)
			unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_GARRISON"), True)
			unit.finishMoves()
			gc.getGame().setScriptData(gc.getGame().getScriptData() + szTag)
			CvUtil.pyPrint("WW2 turn %d: a Garrison from Phnom-Penh flies to %s (%d,%d)" % (iGameTurn, pPlot.getPlotCity().getName(), x, y))

	def ww2WakeOpening(self):
		'Build 30 (Tigran, 21 Dec 2026: "wake must be target in Centrifugal offensive, half way scripted but not 100% kill. analyze starting stacks and direct them from openning for AI Japan, as in history"). AI Japan only, at game start (part of ww2JapanOpening). History: on 8 Dec 1941 bombers of the Chitose Air Group from Roi (Kwajalein) wrecked 8 of the 12 Wildcats on Wake; the Wake Invasion Force of the 4th Fleet (light cruisers Yubari, Tenryu, Tatsuta, destroyers, transports with about 450 SNLF) was beaten off on 11 Dec, and the second landing with some 1,500 men and carrier support took Wake on 23 Dec. Here: (1) the Wildcats in Wake (92,61) start 60 percent damaged; (2) the Wake Invasion Force the map puts at sea at (93,56) (Yubari, Tenryu, Tatsuta, 23/29/30 Kuchikukantai, Kamakura Maru with the 51st Guards Force SNLF aboard) sails to the coast next to Wake (93,60) and waits there for turn 22. Build 30, 21 Dec (Tigran: "Remove script about landing there ... let\'s observe what will happen to Wake"): no scripted landing any more; from turn 23 the AI decides what the force does, and its SNLF, an Amphibious unit, attacks straight from the transport (CvUnitAI). Real units only; the US garrison stays as the map has it. Cost: a look at 2 tiles, once.'
		pWake = gc.getMap().plot(92, 61)
		if not pWake.isCity() or pWake.getOwner() == 0:
			return
		iWildcat = gc.getInfoTypeForString("UNIT_WILDCAT")
		iHit = 0
		for unit in [pWake.getUnit(j) for j in range(pWake.getNumUnits())]:
			if unit.isNone(): continue
			if unit.getUnitType() == iWildcat and unit.getDamage() < 60:
				unit.setDamage(60, PlayerTypes.NO_PLAYER)
				iHit += 1
		iShips = 0
		pFrom = gc.getMap().plot(93, 56)
		if gc.getMap().plot(93, 60).getNumUnits() == 0: # the coast next to Wake must be clear
			for unit in [pFrom.getUnit(j) for j in range(pFrom.getNumUnits())]:
				if unit.isNone() or unit.getOwner() != 0 or unit.getDomainType() != DomainTypes.DOMAIN_SEA: continue
				unit.setXY(93, 60, False, True, True) # a transport takes its cargo along
				unit.finishMoves()
				iShips += 1
		CvUtil.pyPrint("WW2 opening: Wake Invasion Force, %d ships off Wake (93,60), %d Wildcats in Wake damaged" % (iShips, iHit))

	def ww2ManilaTroops(self, x, y, bLanding):
		'Build 36: the Japanese land units on tile (x, y) that can attack. With bLanding also the others, except one defender that stays behind.'
		lTroops = []
		lOthers = []
		pPlot = gc.getMap().plot(x, y)
		for unit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
			if unit.isNone() or unit.getOwner() != 0 or unit.getDomainType() != DomainTypes.DOMAIN_LAND or unit.isCargo(): continue
			if unit.canFight() and not unit.isOnlyDefensive():
				lTroops.append(unit)
			else:
				lOthers.append(unit)
		if bLanding:
			for unit in lOthers:
				if unit.canFight():
					lOthers.remove(unit) # this one holds the port
					break
			return lTroops + lOthers
		return lTroops

	def ww2ManilaLandings(self, iGameTurn):
		'Build 36 (Tigran: MANILA never fell in the game of 28 Dec 2026): while Aparri (49,60) is Japanese and MANILA (49,55) is not, the Japanese troops in Aparri and at (51,55) land next to MANILA together, only when at least WW2_AI_MANILA_LANDING_UNITS of them are there or already next to it. Before, each unit went alone the turn it reached Aparri and was lost alone. From WW2_AI_MANILA_REINFORCE_TURN, every 3rd turn, large garrisons send the troops that are missing, as the 4th Division and the Nagano Detachment were sent to Luzon in 1942.'
		pMap = gc.getMap()
		pAparri = pMap.plot(49, 60).getPlotCity()
		pManila = pMap.plot(49, 55).getPlotCity()
		if pAparri.isNone() or pManila.isNone() or pAparri.getOwner() != 0 or pManila.getOwner() == 0:
			return
		if not gc.getTeam(gc.getPlayer(0).getTeam()).isAtWar(gc.getPlayer(pManila.getOwner()).getTeam()):
			return
		iNeed = max(1, gc.getDefineINT("WW2_AI_MANILA_LANDING_UNITS"))
		# the troops next to MANILA, and the best free tile next to it: the one with most of them, then (50,56)
		iThere = 0
		tTarget = None
		iBest = -1
		for (x, y) in ((50, 56), (49, 56), (48, 56), (50, 55), (48, 55), (50, 54), (49, 54), (48, 54)):
			pPlot = pMap.plot(x, y)
			if pPlot.isNone() or pPlot.isWater() or pPlot.isImpassable() or pPlot.isCity(): continue
			iHere = len(self.ww2ManilaTroops(x, y, False))
			iThere += iHere
			if iHere > iBest and not self.ww2ForeignUnitOn(x, y, 0):
				iBest = iHere
				tTarget = (x, y)
		if tTarget == None and not self.ww2ForeignUnitOn(49, 57, 0):
			tTarget = (49, 57)
		if tTarget == None:
			return
		iWaiting = len(self.ww2ManilaTroops(49, 60, False)) + len(self.ww2ManilaTroops(51, 55, False))
		iFirst = gc.getDefineINT("WW2_AI_MANILA_REINFORCE_TURN")
		iMissing = iNeed + 1 - iThere - iWaiting
		if iGameTurn >= iFirst and (iGameTurn - iFirst) % 3 == 0 and iMissing > 0:
			iWaiting += self.ww2ManilaReinforce(iGameTurn, iMissing)
		if iWaiting <= 0 or iThere + iWaiting < iNeed:
			return
		iMoved = 0
		for (x, y) in ((49, 60), (51, 55)):
			for unit in self.ww2ManilaTroops(x, y, True):
				unit.setXY(tTarget[0], tTarget[1], False, True, True)
				unit.finishMoves()
				iMoved += 1
		CvUtil.pyPrint("WW2 opening turn %d: %d Japanese units land at (%d,%d) near MANILA, %d were next to it" % (iGameTurn, iMoved, tTarget[0], tTarget[1], iThere))

	def ww2ManilaReinforce(self, iGameTurn, iMissing):
		'Build 36: up to iMissing healthy Japanese troops go to Aparri (49,60), always from the garrison with the most land units, which keeps at least 4 and has no enemy next to it. Returns how many went.'
		lCities = []
		(pCity, iter) = gc.getPlayer(0).firstCity(False)
		while pCity:
			x = pCity.getX()
			y = pCity.getY()
			if (x, y) != (49, 60) and pCity.isCoastal(10):
				bEnemy = False
				for dx in range(-1, 2):
					for dy in range(-1, 2):
						pNear = gc.getMap().plot(x + dx, y + dy)
						if not pNear.isNone() and pNear.isVisibleEnemyUnit(0):
							bEnemy = True
				if not bEnemy:
					pPlot = pCity.plot()
					iLand = 0
					for j in range(pPlot.getNumUnits()):
						unit = pPlot.getUnit(j)
						if unit.getOwner() == 0 and unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canFight() and not unit.isCargo():
							iLand += 1
					lTroops = [unit for unit in self.ww2ManilaTroops(x, y, False) if unit.getDamage() == 0]
					if iLand > 4 and len(lTroops) > 0:
						lCities.append([iLand, pCity.getID(), pCity.getName(), lTroops])
			(pCity, iter) = gc.getPlayer(0).nextCity(iter, False)
		iSent = 0
		while iSent < iMissing:
			lCities = [lCity for lCity in lCities if lCity[0] > 4 and len(lCity[3]) > 0]
			if len(lCities) == 0:
				break
			lBest = lCities[0]
			for lCity in lCities:
				if lCity[0] > lBest[0]:
					lBest = lCity
			unit = lBest[3].pop()
			lBest[0] -= 1
			CvUtil.pyPrint("WW2 opening turn %d: %s goes from %s to Aparri for MANILA" % (iGameTurn, CvUtil.convertToStr(unit.getName()), CvUtil.convertToStr(lBest[2])))
			unit.setXY(49, 60, False, True, True)
			unit.finishMoves()
			iSent += 1
		return iSent

	def ww2ManilaPush(self, iGameTurn):
		'Build 25 (Tigran: Manila should fall in 4 games of 5): while AI Japan has a land unit next to Manila (49,55), turns 22 to WW2_AI_MANILA_LAST_TURN, Manila starts each turn with its defenses at 0 (Japanese air raids). The DLL then orders the Japanese stacks next to Manila to attack once they are 1.5 times as strong as the defenders (WW2_JapanOpening.log). One look at the 8 tiles around Manila a turn.'
		pCity = gc.getMap().plot(49, 55).getPlotCity()
		if pCity.isNone() or pCity.getOwner() == 0:
			return
		bAdjacent = False
		for dx in range(-1, 2):
			for dy in range(-1, 2):
				if dx == 0 and dy == 0: continue
				pPlot = gc.getMap().plot(49 + dx, 55 + dy)
				if pPlot.isNone(): continue
				for j in range(pPlot.getNumUnits()):
					unit = pPlot.getUnit(j)
					if unit.getOwner() == 0 and unit.getDomainType() == DomainTypes.DOMAIN_LAND:
						bAdjacent = True
						break
				if bAdjacent: break
			if bAdjacent: break
		if bAdjacent and pCity.getDefenseModifier(False) > 0:
			pCity.changeDefenseDamage(100)
			CvUtil.pyPrint("WW2 opening turn %d: Japanese troops next to Manila, its defenses bombed to 0" % iGameTurn)

	def ww2JapanOpeningDone(self):
		'Build 35: the opening leaves <WW2_OPENING_DONE> in the game script data (the Pearl Harbor raid is no longer scripted, so the USS Arizona may survive it). Older games: until build 34 the opening sank the USS Arizona at Pearl Harbor (125,63), so a game without her has had it.'
		if gc.getGame().getScriptData().find("<WW2_OPENING_DONE>") != -1:
			return True
		pPlot = CyMap().plot(125, 63)
		for z in range(pPlot.getNumUnits()):
			if pPlot.getUnit(z).getNameKey() == "USS Arizona":
				return False
		return True

	def onLoadGame(self, argsList):
		'Called when a saved game is loaded'
		WW2AirRoom.reset()
		self.parent.onLoadGame(self, argsList)
		self.lFirstUnitDone = []
		self.bRadarSignsChecked = False
		# loading turns autoplay off, so an autorun going on stops here
		if self.iAutorunTarget > 0:
			ww2AutorunWriteStatus(self.szAutorunFolder, "failed a game was loaded during the autorun")
			self.iAutorunTarget = 0
			self.szAutorunFolder = None
		self.bAutorunChecked = False
		WW2Surrender.bAIMustRefuse = False # build 32: as in onGameStart
		WW2Peace.bAIMustRefuse = False # build 34: as in onGameStart
		self.ww2AutorunSetPastVictory(False)
		WW2CivilWarWait.loadGame()
		self.szAutorunLoad = ""
		self.bAutorunLeaving = False # the save asked for by autorun.txt "load=" (if any) is now loaded
		self.ww2AutorunSaveReset() # another game: an autorun's final save never goes over it
		# build 34 fix: a save made before the fix can carry a stale victory-city count on the scoreboard; recount it on load
		gc.getGame().updateScore(True)

		# build 32 (23 Dec 2026, Tigran: "I am unable to move a single unit" in an autorun's last save): that save
		# is made the moment the game is won, before the game asks "one more turn?". A won game takes no
		# orders until that is answered, and the question is not in the save, so it is asked again here.
		pGame = gc.getGame()
		if pGame.getGameState() == GameStateTypes.GAMESTATE_OVER and not pGame.isGameMultiPlayer():
			popupInfo = CyPopupInfo()
			popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_EXTENDED_GAME)
			popupInfo.addPopup(pGame.getActivePlayer())

	def onCityAcquired(self, argsList):
		'City Acquired: Ulithi and Rabaul events fire at the moment of capture'
		self.parent.onCityAcquired(self, argsList)
		iPreviousOwner, iNewOwner, pCity, bConquest, bTrade = argsList
		# Build 36: the famines of Bengal and Vietnam follow a city to its new owner, whatever the way it changed hands
		try:
			WW2Famine.cityAcquired(pCity)
		except:
			import traceback
			traceback.print_exc()
		if WW2Map1946.bSwapping: # build 36: the peace settlement is no capture, so no capture events
			return
		# Build 37: a city the Independents take gets two Garrison '44 with City Garrison I and II
		try:
			WW2Insurgency.cityAcquired(iPreviousOwner, iNewOwner, pCity, bConquest)
		except:
			import traceback
			traceback.print_exc()
		tPlot = (pCity.getX(), pCity.getY())
		lTriggers = []
		if tPlot == (70, 49):
			lTriggers = [(1, 'EVENTTRIGGER_ULITHI_USA'), (2, 'EVENTTRIGGER_ULITHI_UK')]
		elif tPlot == (78, 38):
			lTriggers = [(0, 'EVENTTRIGGER_RABAUL')]
		for iPlayer, szTrigger in lTriggers:
			if iPlayer == iNewOwner:
				eTrigger = gc.getInfoTypeForString(szTrigger)
				if eTrigger >= 0:
					gc.getPlayer(iNewOwner).trigger(eTrigger)
		# Build 35 (Tigran, 28 Dec 2026): Guadalcanal retaken after its quest: the convoy odds swap, everyone is told
		if tPlot == (87, 34):
			try:
				import CvRandomEventInterface
				CvRandomEventInterface.ww2ConvoyIslandTaken(iPreviousOwner, iNewOwner)
			except:
				import traceback
				traceback.print_exc()
		# Build 32 (Tigran, 22 Dec 2026): the 4th South Seas Garrison Unit goes from Hiroshima to Bougainville the turn Rabaul falls
		if tPlot == (78, 38) and iNewOwner == 0:
			self.ww2SouthSeasGarrison()
		# Build 33: AI Japan occupies the Fort at Munda, New Georgia, once it holds Rabaul or Guadalcanal
		if tPlot in ((78, 38), (87, 34)) and iNewOwner == 0:
			self.ww2MundaBase()
		# Build 30: a Chinese city the Soviets conquer goes to the PRC once the resistance it would have had is over
		if iNewOwner == 5 and bConquest:
			self.ww2NoteSovietHandoverTurn(pCity)
		# Build 34: a Chinese city another Ally conquers goes back to Nationalist China once its would-be resistance is over
		if iNewOwner in WW2_KMT_GIVERS and bConquest:
			self.ww2NoteKMTHandoverTurn(pCity)
		# Build 31 (Tigran, 22 Dec 2026): no drafting of Japanese infantry by the USSR or either China
		if iNewOwner in (3, 5, 7) and bConquest:
			self.ww2DropJapaneseManpower(iNewOwner, pCity)
		self.ww2RuijinReturns(iNewOwner, pCity)
		# Build 30: a city Japan takes under the fanatic regime gets the regime's hidden buildings.
		# Build 32: the first city Japan loses to the USSR is remembered; Japan surrenders only after such a loss
		try:
			WW2Surrender.onCityAcquired(iPreviousOwner, iNewOwner, pCity, bConquest)
		except:
			import traceback
			traceback.print_exc()
		# Build 34: a city America takes under the Caesar regime gets the regime's hidden buildings
		try:
			WW2Peace.onCityAcquired(iPreviousOwner, iNewOwner, pCity, bConquest)
		except:
			import traceback
			traceback.print_exc()
		# Build 34: the 20th victory city wins at once, not at the start of the next turn
		if (pCity.getX(), pCity.getY()) in tObjectivesList:
			self.ww2CheckConquest()


	def ww2CheckConquest(self):
		'''Build 34: the Conquest victory, all 20 victory cities held by one side. Before, this ran only at the start of a game turn,
		so a side that took its 20th city won only when the next turn began (cities given in WorldBuilder counted only then too).
		Now it runs then and whenever a victory city changes hands. Cost: 20 plot reads.'''
		iJapScore = 0
		iAlliedScore = 0
		tJapaneseSide = WW2Vichy.japaneseSide() # Japan, Siam, and Vichy France while it is Japan's vassal
		tAlliedSide = WW2Vichy.alliedSide() # and Vichy France once it is free

		for x in tObjectivesList:
                        # count the number of Japanese objectives
			if gc.getMap().plot(x[0],x[1]).getPlotCity().getOwner() in tJapaneseSide:
				iJapScore += 1
                        # count the number of Allied objectives
			# Allies: America, Britain, Nationalist China, Netherlands, Russia, Communist China
			if gc.getMap().plot(x[0],x[1]).getPlotCity().getOwner() in tAlliedSide:
				iAlliedScore += 1

		# Build 34 fix (Tigran's "Send fix 1", Dec 26 fanatics game): the scoreboard's victory-city count is the game's cached
		# score, recomputed only when the game marks scores dirty. After the USSR took PEKING (the 20th city) mid-turn, the
		# final save, made in this very step, still showed Japan 1. Recompute it now, before any win or save. Cost: 20 plot
		# reads for each of the 10 nations (CvGameUtils.calculateScore), only when a victory city changes hands and once a turn
		gc.getGame().updateScore(True)
		CyInterface().setDirty(InterfaceDirtyBits.Score_DIRTY_BIT, True) # build 36: the Axis / Allies bar is drawn again with it

		# Build 32 (Tigran, 23 Dec 2026: "game can continue even after victory"): the first victory is the only one.
		# CvGame::setWinner takes a second, different one, which would end a game that goes on after "one more turn"
		if gc.getGame().getGameState() != int(GameStateTypes.GAMESTATE_ON):
			pass

		elif iJapScore == 20:
			gc.getGame().setWinner(0, 2)

		elif iAlliedScore == 20:
			WW2Surrender.endWar("the Allies hold all 20 victory cities") # build 32: peace first, then the victory
			gc.getGame().setWinner(1, 2)

	def ww2MundaBase(self):
		'Build 33 (Tigran, 25 Dec 2026, on Munda and New Georgia: "We need to get a fort there and ensure AI Japan presence both ground and air."). When the computer Japan takes Rabaul or GUADALCANAL, one EXISTING unnamed Garrison goes to the Fort at Munda (83,35), from Truk if Truk can spare one, else from the nearest city that can, and two existing fighters follow. If an enemy holds the Fort or no Garrison can be spared, the other of the two captures is a second chance. History: the Japanese built Munda airfield in November and December 1942. Nothing is created. Cost: one pass over the units of Japan at most twice a game.'
		if gc.getPlayer(0).isHuman():
			return
		szData = gc.getGame().getScriptData()
		if szData.find("<WW2_MUNDA>") != -1:
			return
		pFort = gc.getMap().plot(83, 35)
		if pFort.getImprovementType() != gc.getInfoTypeForString("IMPROVEMENT_FORT"):
			return
		for j in range(pFort.getNumUnits()):
			if gc.getTeam(gc.getPlayer(0).getTeam()).isAtWar(pFort.getUnit(j).getTeam()):
				CvUtil.pyPrint("WW2 turn %d: an enemy holds Munda, no Japanese Garrison is sent" % gc.getGame().getGameTurn())
				return
		lSpare = [(plotDistance(unit.getX(), unit.getY(), 78, 49), unit.getID()) for unit in self.ww2SpareGarrisons(0)]
		if len(lSpare) == 0:
			CvUtil.pyPrint("WW2 turn %d: Japan has no Garrison to spare for Munda" % gc.getGame().getGameTurn())
			return
		lSpare.sort()
		unit = gc.getPlayer(0).getUnit(lSpare[0][1])
		tFrom = (unit.getX(), unit.getY())
		unit.setXY(83, 35, False, True, True)
		unit.setName("Munda Garrison")
		self.ww2JungleFortMedic(unit) # build 34: Medic I in the jungle Fort
		unit.finishMoves()
		unit.setUnitAIType(UnitAITypes.UNITAI_UNKNOWN) # the computer leaves it there, see ww2ManusGarrison
		gc.getGame().setScriptData(szData + "<WW2_MUNDA>")
		CvUtil.pyPrint("WW2 turn %d: Munda Garrison goes to New Georgia (83,35) from (%d,%d)" % (gc.getGame().getGameTurn(), tFrom[0], tFrom[1]))
		self.ww2MundaFighters()

	def ww2MundaFighters(self):
		'Build 33: keeps two fighters of the computer Japan in the Fort at Munda while a Japanese land unit holds it. They are existing, unhurt, unnamed fighters from the nearest cities that keep two more. In the DLL (CvUnitAI::AI_ww2FortFighters) they stay there on air patrol. Called at the capture and then every 5th turn. Cost: one tile; one pass over the units of Japan only when a fighter is missing.'
		if gc.getPlayer(0).isHuman() or not gc.getPlayer(0).isAlive():
			return
		pFort = gc.getMap().plot(83, 35)
		if pFort.getImprovementType() != gc.getInfoTypeForString("IMPROVEMENT_FORT"):
			return
		if pFort.getFeatureType() != -1: # jungle: planes there catch malaria and the DLL lets them leave, so none are sent
			return
		bHeld = False
		iFighters = 0
		for j in range(pFort.getNumUnits()):
			unit = pFort.getUnit(j)
			if unit.getOwner() == 0:
				if unit.getDomainType() == DomainTypes.DOMAIN_LAND and unit.canFight():
					bHeld = True
				elif unit.getDomainType() == DomainTypes.DOMAIN_AIR:
					iFighters += 1
		if not bHeld or iFighters >= 2:
			return
		dCities = {}
		(unit, iter) = gc.getPlayer(0).firstUnit(False)
		while unit:
			if unit.getDomainType() == DomainTypes.DOMAIN_AIR and unit.getUnitAIType() == UnitAITypes.UNITAI_DEFENSE_AIR and not unit.isDead() and not unit.isCargo() and unit.plot().isCity():
				dCities.setdefault((unit.getX(), unit.getY()), []).append(unit)
			(unit, iter) = gc.getPlayer(0).nextUnit(iter, False)
		lCities = [(plotDistance(tCity[0], tCity[1], 83, 35), tCity) for tCity in dCities.keys()]
		lCities.sort()
		for iDistance, tCity in lCities:
			iSpare = len(dCities[tCity]) - 2
			for unit in dCities[tCity]:
				if iFighters >= 2 or iSpare <= 0:
					break
				if unit.getDamage() > 0 or unit.getNameNoDesc() != "":
					continue
				unit.setXY(83, 35, False, True, True)
				unit.finishMoves()
				iFighters += 1
				iSpare -= 1
				CvUtil.pyPrint("WW2 turn %d: %s flies to Munda from (%d,%d)" % (gc.getGame().getGameTurn(), gc.getUnitInfo(unit.getUnitType()).getType(), tCity[0], tCity[1]))
			if iFighters >= 2:
				break

	def ww2SouthSeasGarrison(self):
		'Build 32 (Tigran, 22 Dec 2026): when Japan (computer or human) takes Rabaul, the 4th South Seas Garrison Unit moves the same turn from Hiroshima (59,77) to the fort in northern Bougainville (81,38). It has Immobile Garrison, so it is in Hiroshima until then and stays in the fort afterwards; once it has left Hiroshima nothing happens again. If an enemy unit stands in the fort it stays in Hiroshima. Cost: one look at Hiroshima when Rabaul changes hands.'
		pFort = gc.getMap().plot(81, 38)
		pHome = gc.getMap().plot(59, 77)
		for unit in [pHome.getUnit(j) for j in range(pHome.getNumUnits())]:
			if unit.isNone() or unit.getOwner() != 0 or unit.getNameKey() != "4th South Seas Garrison Unit": continue
			for other in [pFort.getUnit(j) for j in range(pFort.getNumUnits())]:
				if not other.isNone() and gc.getTeam(unit.getTeam()).isAtWar(other.getTeam()):
					CvUtil.pyPrint("WW2 turn %d: 4th South Seas Garrison Unit stays in Hiroshima, an enemy holds the Bougainville fort" % gc.getGame().getGameTurn())
					return
			unit.setXY(81, 38, False, True, True)
			unit.finishMoves()
			CvUtil.pyPrint("WW2 turn %d: 4th South Seas Garrison Unit moves from Hiroshima to the Bougainville fort (81,38)" % gc.getGame().getGameTurn())
			CyInterface().addMessage(0, True, 20, localText.getText("TXT_KEY_WW2_SOUTH_SEAS_GARRISON", ()), "AS2D_POSITIVE_DINK", InterfaceMessageTypes.MESSAGE_TYPE_MAJOR_EVENT, "", ColorTypes(gc.getInfoTypeForString("COLOR_WHITE")), 81, 38, True, True)
			return

	def ww2RuijinStart(self):
		'Build 32 (Tigran, 22 Dec 2026): Ruijin (45,69), KMT-held, starts half KMT and half CCP and remembers that it was the capital of the Chinese Soviet Republic (1931-34) before the Long March. The map gives the city 100 culture of each, but the nationality bar reads the culture of the TILE, where the map leaves only about one turn of growth, so the CPP half would fade in a few turns: both get WW2_RUIJIN_START_CULTURE there (0 = off). The tag on the tile lasts through saves and captures.'
		iCulture = gc.getDefineINT("WW2_RUIJIN_START_CULTURE")
		pPlot = gc.getMap().plot(45, 69)
		if iCulture <= 0 or not pPlot.isCity() or pPlot.getOwner() != 3:
			return
		pPlot.setCulture(3, iCulture, True) # the KMT first, so it never trails in its own city
		pPlot.setCulture(7, iCulture, True)
		pPlot.getPlotCity().setEverOwned(7, True) # the DLL then rates it 3 points higher when a computer CCP picks cities to attack
		# Foochow (47,69), two tiles away, is no part of this: without this line it starts with some CCP culture and unhappiness
		gc.getMap().plot(47, 69).setCulture(7, 0, True)
		if pPlot.getScriptData().find("<WW2_ONCE_CPP>") == -1:
			pPlot.setScriptData(pPlot.getScriptData() + "<WW2_ONCE_CPP>")
		CvUtil.pyPrint("WW2: Ruijin starts with KMT culture %d percent, CCP %d percent" % (pPlot.calculateCulturePercent(3), pPlot.calculateCulturePercent(7)))

	def ww2KengtungStart(self):
		'Build 32 (Tigran, 23 Dec 2026: "Thai were supposed to capture it on Turn one"): Kengtung (30,64) starts empty with the Thai Phayap Army next to it, but Britain rushed a Garrison there before Thailand moved, even with 200 gold, because a computer nation gets its income before its cities buy. The city now starts with 1 turn of resistance: a city in resistance can neither rush, draft nor produce, whatever the gold. The game counts it down at the end of the British turn, so it is over before Thailand moves. Only for a DLL without the rule "no gold rush in a city that is cut off" (it has isWW2Supplied): that rule does the job by itself.'
		pPlot = gc.getMap().plot(30, 64)
		if gc.getGame().getGameTurn() < 23 and pPlot.isCity() and pPlot.getOwner() == 2 and not hasattr(pPlot.getPlotCity(), "isWW2Supplied"):
			pPlot.getPlotCity().setOccupationTimer(1)
			CvUtil.pyPrint("WW2: Kengtung starts with 1 turn of resistance, no rushed Garrison on turn one")

	def ww2KengtungFalls(self):
		'Build 32: the safety net of ww2KengtungStart. A computer Thailand normally walks into empty Kengtung by itself on turn 22. If it has not by the end of its turn, the Phayap Army marches in here. Nothing happens if anyone defends the city, or if Thailand is human.'
		pPlot = gc.getMap().plot(30, 64)
		pThai = gc.getPlayer(8)
		if pThai.isHuman() or not pPlot.isCity() or pPlot.getOwner() != 2 or pPlot.getNumUnits() > 0:
			return
		if not gc.getTeam(pThai.getTeam()).isAtWar(gc.getPlayer(2).getTeam()):
			return
		for iX in range(28, 33):
			for iY in range(62, 67):
				pLoop = gc.getMap().plot(iX, iY)
				for i in range(pLoop.getNumUnits()):
					unit = pLoop.getUnit(i)
					if unit.getOwner() == 8 and unit.getNameKey() == "Phayap Army":
						unit.setXY(30, 64, false, true, true)
						CvUtil.pyPrint("WW2 turn 22: the Phayap Army marched into empty Kengtung")
						return

	def ww2RuijinReturns(self, iNewOwner, pCity):
		'Build 32: the first time Communist China gets the city tagged by ww2RuijinStart, everyone reads that the Red Army is back. A message only; the tag then goes.'
		pPlot = pCity.plot()
		szData = pPlot.getScriptData()
		if iNewOwner != 7 or szData.find("<WW2_ONCE_CPP>") == -1:
			return
		pPlot.setScriptData(szData.replace("<WW2_ONCE_CPP>", ""))
		self.ww2MessageAll("TXT_KEY_WW2_RUIJIN_RETURNS", pPlot.getX(), pPlot.getY())
		CvUtil.pyPrint("WW2 turn %d: Ruijin is Communist again" % gc.getGame().getGameTurn())

	def ww2DropJapaneseManpower(self, iNewOwner, pCity):
		'Build 31 (Tigran, 22 Dec 2026): a city the USSR, Nationalist China or Communist China conquers loses its Japanese Manpower (RELIGION_JUDAISM) at once, because it lets the owner draft very strong Japanese infantry. The home islands (the landmass of Tokyo) keep theirs. Cost: one check a conquest.'
		iJapanese = gc.getInfoTypeForString("RELIGION_JUDAISM")
		if iJapanese < 0 or not pCity.isHasReligion(iJapanese):
			return
		if pCity.plot().getArea() == gc.getMap().plot(66, 78).getArea(): # Tokyo
			return
		pCity.setHasReligion(iJapanese, False, False, False)
		CvUtil.pyPrint("WW2 turn %d: player %d took %s (%d,%d): Japanese Manpower removed" % (gc.getGame().getGameTurn(), iNewOwner, pCity.getName(), pCity.getX(), pCity.getY()))

	def ww2AnarchyBase(self, pPlayer):
		'The revolution timer a civic change sets, before its anarchy turns are added (CvPlayer::revolution)'
		return max(1, ((100 + pPlayer.getAnarchyModifier()) * gc.getDefineINT("MIN_REVOLUTION_TURNS")) / 100)

	def onBeginPlayerTurn(self, argsList):
		'Called at the beginning of a players turn'
		self.parent.onBeginPlayerTurn(self, argsList)
		iGameTurn, iPlayer = argsList
		try:
			WW2AirRoom.onBeginPlayerTurn(iPlayer) # build 36: planes given by a script since the last turn, and those waiting for room
		except:
			print "PY:WW2 plane limit failed"
		try:
			self.ww2PigAI(iPlayer) # build 35: a computer nation takes the Flying Pig to a Pigs tile
		except:
			print "PY:WW2 Flying Pig AI failed"
		# Build 29 (Tigran, 17 Dec 2026: "minimum anarchy to change civic 2 turns"). The game gives 1 turn for most
		# changes on this map (normal speed 50%, industrial era 34%). A human changes civics during the turn, so the
		# fresh 1-turn anarchy is seen here, before the turn's processing counts it down: the revolution timer was 0
		# at the end of the last turn and anarchy is exactly 1. Golden-age or Spiritual changes (no anarchy) stay free.
		pPlayer = gc.getPlayer(iPlayer)
		iTimer = pPlayer.getRevolutionTimer()
		if self.dWW2RevolutionTimerAtEnd.get(iPlayer, -1) == 0 and iTimer > 0 and pPlayer.getAnarchyTurns() == 1:
			pPlayer.changeAnarchyTurns(1)
			CvUtil.pyPrint("WW2 turn %d: player %d changed civics with 1 turn of anarchy; made 2 (minimum)" % (iGameTurn, iPlayer))
		self.dWW2RevolutionTimerAtBegin[iPlayer] = iTimer
		self.ww2DesertAttrition(iGameTurn, pPlayer)
		# Build 32 (Tigran, 22 Dec 2026): Lend-Lease requests, 3 a year each for the USSR and China
		try:
			import CvRandomEventInterface
			CvRandomEventInterface.ww2LendLeaseSchedule(iGameTurn, iPlayer)
		except:
			import traceback
			traceback.print_exc()
		# Build 35 (Tigran, 28 Dec 2026): after the Guadalcanal quest, the side without the island rolls twice for a sunk convoy
		try:
			import CvRandomEventInterface
			CvRandomEventInterface.ww2ConvoyExtraRoll(iPlayer)
		except:
			import traceback
			traceback.print_exc()
		# Build 30: the coup anarchy after Japan refuses to surrender runs its full length
		try:
			WW2Surrender.onBeginPlayerTurn(iGameTurn, iPlayer)
			WW2CivilWarWait.freeCivicsTurnEnds(iPlayer) # build 37: the free change of civics of a China the person took over
		except:
			import traceback
			traceback.print_exc()
		# Build 35: the stronghold Fukkaku Garrisons, once Japan can train them
		try:
			WW2Fukkaku.onBeginPlayerTurn(iGameTurn, iPlayer)
		except:
			import traceback
			traceback.print_exc()
		# Build 34: the same for America after MacArthur's coup
		try:
			WW2Peace.onBeginPlayerTurn(iGameTurn, iPlayer)
		except:
			import traceback
			traceback.print_exc()

	def ww2WouldBeResistanceTurns(self, pCity, iConqueror):
		'Build 34: the turns resistance lasts (or would last, for a Paranoid conqueror) in a city just conquered, by the stock rule of CvPlayer::acquireCity: when the conqueror\'s team culture share is under OCCUPATION_CULTURE_PERCENT_THRESHOLD, (BASE_OCCUPATION_TURNS + size x OCCUPATION_TURNS_POPULATION_PERCENT / 100) x (100 - share) / 100, else 0. Returns (turns, share).'
		iShare = pCity.calculateTeamCulturePercent(gc.getPlayer(iConqueror).getTeam())
		iTurns = 0
		if iShare < gc.getDefineINT("OCCUPATION_CULTURE_PERCENT_THRESHOLD"):
			iTurns = ((gc.getDefineINT("BASE_OCCUPATION_TURNS") + (pCity.getPopulation() * gc.getDefineINT("OCCUPATION_TURNS_POPULATION_PERCENT")) / 100) * (100 - iShare)) / 100
		return (iTurns, iShare)

	def ww2NoteSovietHandoverTurn(self, pCity):
		'Build 30 (Tigran, 20 Dec: "Let\'s delay city transfer to PRC by would be resistance turn count"). Stalin\'s Paranoid trait means no resistance, so at the Soviet conquest this works out the turns resistance would have lasted under the stock rule (CvPlayer::acquireCity: when the Soviet culture share in the city is under OCCUPATION_CULTURE_PERCENT_THRESHOLD, (BASE_OCCUPATION_TURNS + size x OCCUPATION_TURNS_POPULATION_PERCENT / 100) x (100 - share) / 100) and keeps the turn the handover is due in the city\'s script data ("WW2HandoverTurn=N"), which is saved with the game. Cost: a few numbers, once per Soviet conquest.'
		(iTurns, iShare) = self.ww2WouldBeResistanceTurns(pCity, 5)
		iDue = gc.getGame().getGameTurn() + iTurns
		pCity.setScriptData("WW2HandoverTurn=%d" % iDue)
		CvUtil.pyPrint("WW2 turn %d: the Soviets take %s (%d,%d): Soviet culture %d percent, would-be resistance %d turns, PRC handover due turn %d if it qualifies" % (gc.getGame().getGameTurn(), pCity.getName(), pCity.getX(), pCity.getY(), iShare, iTurns, iDue))

	def ww2SovietHandoverDue(self, pCity):
		'Build 30: the turn the Soviet handover of this city is due (see ww2NoteSovietHandoverTurn); 0 when no turn is kept (a city that came by trade, or a game from before this rule), so it goes at once.'
		szData = pCity.getScriptData()
		if szData.startswith("WW2HandoverTurn="):
			try:
				return int(szData[len("WW2HandoverTurn="):])
			except ValueError:
				return 0
		return 0

	def ww2NoteKMTHandoverTurn(self, pCity):
		'''Build 34 (Tigran, 26 Dec 2026: "similar to Soviet handover of cities with Chinese manpower to CPP, any other civ capturing
		a city with Chinese manpower(religion) will hand it back to KMT, with any Japanese manpower removed (after 10 turns, just like
		Soviets are doing now). Completely replace the existing Japanese culture with KMT."). Notes the turn the handover is due.
		27 Dec 2026 (Tigran: "as long as resistance lasts"): no longer 10 turns, but the conqueror's resistance turns, worked out at the
		capture by the same rule as the Soviet handover (0 turns, so the next end of turn, where the conqueror has the culture).'''
		iChinese = gc.getInfoTypeForString("RELIGION_HINDUISM")
		if iChinese < 0 or not pCity.isHasReligion(iChinese):
			return
		(iTurns, iShare) = self.ww2WouldBeResistanceTurns(pCity, pCity.getOwner())
		iDue = gc.getGame().getGameTurn() + iTurns
		pCity.setScriptData("WW2KMTHandoverTurn=%d" % iDue)
		CvUtil.pyPrint("WW2 turn %d: player %d takes %s (%d,%d), a city with Chinese Manpower: culture %d percent, resistance %d turns, handover to Nationalist China due turn %d" % (gc.getGame().getGameTurn(), pCity.getOwner(), pCity.getName(), pCity.getX(), pCity.getY(), iShare, iTurns, iDue))

	def ww2KMTHandover(self, iPlayer, iGameTurn):
		'''Build 34: at the end of the turn of an Ally other than the USSR and the two Chinas, each city it conquered with Chinese
		Manpower (noted in ww2NoteKMTHandoverTurn) goes to Nationalist China once its resistance turns have passed, while the two are at peace.
		The city loses its Japanese Manpower, all Japanese culture there and on its tiles becomes Nationalist culture, the giver's
		units step out, and a Nationalist infantry unit with City Garrison II holds it. Cost: one pass over this player's cities.'''
		pGiver = gc.getPlayer(iPlayer)
		pKMT = gc.getPlayer(3)
		if not pKMT.isAlive() or gc.getTeam(pGiver.getTeam()).isAtWar(pKMT.getTeam()):
			return
		lCities = []
		(pCity, iter) = pGiver.firstCity(False)
		while pCity:
			szData = pCity.getScriptData()
			if szData.startswith("WW2KMTHandoverTurn="):
				try:
					iDue = int(szData[len("WW2KMTHandoverTurn="):])
				except ValueError:
					iDue = 0
				if iGameTurn >= iDue:
					lCities.append((pCity.getX(), pCity.getY()))
			(pCity, iter) = pGiver.nextCity(iter, False)
		if not lCities:
			return
		pCivKMT = gc.getCivilizationInfo(pKMT.getCivilizationType())
		iUnit = -1
		for szClass in ("UNITCLASS_INFANTRY_3", "UNITCLASS_INFANTRY_2", "UNITCLASS_INFANTRY"):
			iClass = gc.getInfoTypeForString(szClass)
			if iClass < 0: continue
			iLoop = pCivKMT.getCivilizationUnits(iClass)
			if iLoop >= 0 and (pKMT.canTrain(iLoop, False, False) or szClass == "UNITCLASS_INFANTRY"):
				iUnit = iLoop
				break
		iJapanese = gc.getInfoTypeForString("RELIGION_JUDAISM")
		for (x, y) in lCities:
			pPlot = gc.getMap().plot(x, y)
			szName = pPlot.getPlotCity().getName()
			pKMT.acquireCity(pPlot.getPlotCity(), False, True)
			WW2CityClaims.ww2CityClaims(pPlot, 3, "handover to Nationalist China")
			pCity = pPlot.getPlotCity()
			if pCity.isNone() or pCity.getOwner() != 3:
				CvUtil.pyPrint("WW2 turn %d: handover of %s to Nationalist China failed" % (iGameTurn, szName))
				continue
			pCity.setScriptData("")
			if iJapanese >= 0 and pCity.isHasReligion(iJapanese):
				pCity.setHasReligion(iJapanese, False, False, False)
			iCulture = pCity.getCulture(0)
			if iCulture > 0:
				pCity.setCulture(0, 0, False)
				pCity.changeCulture(3, iCulture, False)
			iTiles = 0
			for i in range(21):
				pLoopPlot = pCity.getCityIndexPlot(i)
				if pLoopPlot.isNone(): continue
				iPlotCulture = pLoopPlot.getCulture(0)
				if iPlotCulture > 0:
					pLoopPlot.setCulture(0, 0, False)
					pLoopPlot.changeCulture(3, iPlotCulture, True)
					iTiles += 1
			iMoved = 0
			for pUnit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
				if not pUnit.isNone() and pUnit.getOwner() == iPlayer and not pUnit.isCargo():
					pUnit.jumpToNearestValidPlot()
					iMoved += 1
			if iUnit >= 0:
				pNew = pKMT.initUnit(iUnit, x, y, UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
				for szPromo in ("PROMOTION_CITY_GARRISON1", "PROMOTION_CITY_GARRISON2"):
					if gc.getInfoTypeForString(szPromo) >= 0:
						pNew.setHasPromotion(gc.getInfoTypeForString(szPromo), True)
			self.ww2MessageAll("TXT_KEY_WW2_KMT_HANDOVER", x, y)
			CvUtil.pyPrint("WW2 turn %d: handover: player %d gives %s (%d,%d) to Nationalist China; Japanese Manpower and culture removed (city %d, %d tiles); %d units moved out" % (iGameTurn, iPlayer, szName, x, y, iCulture, iTiles, iMoved))

	def ww2SovietHandover(self, iGameTurn):
		'Build 30 (Tigran, 20 Dec, override: "automatically gifting any city with Chinese power captured by Soviets back to PRC", "yes for Dalian" (Dairen stays Soviet), "all Japanese culture gets converted" and a Garrison II unit for the PRC). At the end of each Soviet turn, every Soviet city with Chinese Manpower (RELIGION_HINDUISM) that the USSR did not found goes to the PRC (player 7), as by trade: Dairen (50,82) stays Soviet, and Pyongyang (54,82) and Seoul (55,80) are Korean and stay too. Only while the PRC is alive and not at war with the USSR; otherwise the city waits and goes at a later Soviet turn end. Japanese culture in the city and on its 21 tiles becomes PRC culture; the PRC gets its best infantry it can train (Chinese Infantry III, II or I) in the city with City Garrison I and II; Soviet units in the city move to the nearest tile they may hold. Works for a human USSR too (a scenario rule). Victory cities: the USSR and the PRC both count for the Allies, so the tally does not change. Logged in PythonDbg.log; WW2_Captures.log has the trade line. Cost: one pass over the Soviet cities a Soviet turn.'
		pUSSR = gc.getPlayer(5)
		pPRC = gc.getPlayer(7)
		if not pUSSR.isAlive() or not pPRC.isAlive():
			return
		if gc.getTeam(pUSSR.getTeam()).isAtWar(pPRC.getTeam()):
			return
		iChinese = gc.getInfoTypeForString("RELIGION_HINDUISM")
		if iChinese < 0:
			return
		lKeep = ((50, 82), (54, 82), (55, 80))
		lCities = []
		(pCity, iter) = pUSSR.firstCity(False)
		while pCity:
			# a city the USSR held at the start has itself as original owner and no previous owner (the map sets neither)
			if pCity.getOriginalOwner() != 5 and pCity.getPreviousOwner() not in (-1, 5) and pCity.isHasReligion(iChinese) and (pCity.getX(), pCity.getY()) not in lKeep and iGameTurn >= self.ww2SovietHandoverDue(pCity):
				lCities.append((pCity.getX(), pCity.getY()))
			(pCity, iter) = pUSSR.nextCity(iter, False)
		if not lCities:
			return
		pCivPRC = gc.getCivilizationInfo(pPRC.getCivilizationType())
		iUnit = -1
		for szClass in ("UNITCLASS_INFANTRY_3", "UNITCLASS_INFANTRY_2", "UNITCLASS_INFANTRY"):
			iClass = gc.getInfoTypeForString(szClass)
			if iClass < 0: continue
			iLoop = pCivPRC.getCivilizationUnits(iClass)
			if iLoop >= 0 and (pPRC.canTrain(iLoop, False, False) or szClass == "UNITCLASS_INFANTRY"):
				iUnit = iLoop
				break
		lPromos = [gc.getInfoTypeForString("PROMOTION_CITY_GARRISON1"), gc.getInfoTypeForString("PROMOTION_CITY_GARRISON2")]
		for (x, y) in lCities:
			pPlot = gc.getMap().plot(x, y)
			pCity = pPlot.getPlotCity()
			szName = pCity.getName()
			pPRC.acquireCity(pCity, False, True)
			WW2CityClaims.ww2CityClaims(pPlot, 7, "Soviet handover to the PRC")
			pCity = pPlot.getPlotCity()
			if pCity.isNone() or pCity.getOwner() != 7:
				CvUtil.pyPrint("WW2 turn %d: Soviet handover of %s to the PRC failed" % (iGameTurn, szName))
				continue
			pCity.setScriptData("")
			# Japanese culture becomes PRC culture: the city's own, then its tiles
			iCulture = pCity.getCulture(0)
			if iCulture > 0:
				pCity.setCulture(0, 0, False)
				pCity.changeCulture(7, iCulture, False)
			iTiles = 0
			for i in range(21):
				pLoopPlot = pCity.getCityIndexPlot(i)
				if pLoopPlot.isNone(): continue
				iPlotCulture = pLoopPlot.getCulture(0)
				if iPlotCulture > 0:
					pLoopPlot.setCulture(0, 0, False)
					pLoopPlot.changeCulture(7, iPlotCulture, True)
					iTiles += 1
			# Soviet units in the city move out
			iMoved = 0
			for pUnit in [pPlot.getUnit(j) for j in range(pPlot.getNumUnits())]:
				if not pUnit.isNone() and pUnit.getOwner() == 5 and not pUnit.isCargo():
					pUnit.jumpToNearestValidPlot()
					iMoved += 1
			szUnit = "none"
			if iUnit >= 0:
				pNew = pPRC.initUnit(iUnit, x, y, UnitAITypes.UNITAI_CITY_DEFENSE, DirectionTypes.DIRECTION_SOUTH)
				for iPromo in lPromos:
					if iPromo >= 0:
						pNew.setHasPromotion(iPromo, True)
				szUnit = gc.getUnitInfo(iUnit).getType()
			CvUtil.pyPrint("WW2 turn %d: Soviet handover: %s (%d,%d) to the PRC; Japanese culture moved on the city and %d tiles (%d in the city); %d Soviet units moved out; PRC garrison %s with City Garrison II" % (iGameTurn, szName, x, y, iTiles, iCulture, iMoved, szUnit))

	def ww2DesertAttrition(self, iGameTurn, pPlayer):
		'Build 29 (Tigran, 17 Dec 2026): desert has no feature, and the game\'s per-turn damage (Jungle 10%) only works on features. Once per player turn, each land combat unit of this player standing on desert outside a city, and not carried, loses 5% health (heat and thirst), like the Jungle damage; a unit can die of it. Units are listed first and damaged after, as one may die. Cost: one pass over the player\'s units.'
		iDesert = gc.getInfoTypeForString("TERRAIN_DESERT")
		if iDesert < 0 or pPlayer.isBarbarian():
			return
		lUnits = []
		(pUnit, iter) = pPlayer.firstUnit(False)
		while pUnit:
			if pUnit.getDomainType() == DomainTypes.DOMAIN_LAND and pUnit.baseCombatStr() > 0 and not pUnit.isCargo():
				pPlot = pUnit.plot()
				if pPlot.getTerrainType() == iDesert and not pPlot.isCity():
					lUnits.append(pUnit)
			(pUnit, iter) = pPlayer.nextUnit(iter, False)
		for pUnit in lUnits:
			pUnit.changeDamage(5, PlayerTypes.NO_PLAYER)
		if lUnits:
			CvUtil.pyPrint("WW2 turn %d: desert attrition: %d units of player %d lose 5 percent health" % (iGameTurn, len(lUnits), pPlayer.getID()))

	def onEndPlayerTurn(self, argsList):
		'Called at the end of a players turn'
		self.parent.onEndPlayerTurn(self, argsList)
		iGameTurn, iPlayer = argsList
		try:
			self.ww2PigFood(iPlayer) # build 35: the Flying Pig's +1 food on a Pigs tile, checked again (it is given as the pig moves)
		except:
			print "PY:WW2 Flying Pig food failed"
		# Build 29: the AI changes civics inside its turn processing, before anarchy is counted down, so a
		# 1-turn change has already used its turn here. The timer was 0 at the start and is now set: the
		# anarchy length was timer + 1 - base; if that was 1, one more anarchy turn makes 2.
		pPlayer = gc.getPlayer(iPlayer)
		iTimer = pPlayer.getRevolutionTimer()
		if self.dWW2RevolutionTimerAtBegin.get(iPlayer, -1) == 0 and iTimer > 0 and pPlayer.getAnarchyTurns() == 0 and iTimer + 1 - self.ww2AnarchyBase(pPlayer) == 1:
			pPlayer.changeAnarchyTurns(1)
			CvUtil.pyPrint("WW2 turn %d: player %d (AI) changed civics with 1 turn of anarchy; made 2 (minimum)" % (iGameTurn, iPlayer))
		self.dWW2RevolutionTimerAtEnd[iPlayer] = pPlayer.getRevolutionTimer()
		# build 32: Kengtung falls to Thailand on turn 22
		if iPlayer == 8 and iGameTurn == 22:
			self.ww2KengtungFalls()
		# build 30: Chinese cities the Soviets take go to the PRC at the end of the Soviet turn
		if iPlayer == 5:
			self.ww2SovietHandover(iGameTurn)
		# build 34: Chinese cities other Allies take go back to Nationalist China at the end of their turn
		if iPlayer in WW2_KMT_GIVERS:
			self.ww2KMTHandover(iPlayer, iGameTurn)
		# build 32: Merrill's Marauders and the MARS Task Force keep their promotions, and march in Burma for AI America
		if iPlayer == 1 and gc.getGame().getScriptData().find("<WW2_CBI_UNITS>") != -1:
			try:
				self.ww2CBITurn(iGameTurn)
			except:
				import traceback
				traceback.print_exc()
		# build 31: General Stilwell keeps up with the Chinese divisions
		if iPlayer == 3 and iGameTurn <= gc.getDefineINT("WW2_AI_CHINA_BURMA_LAST_TURN") and not gc.getPlayer(1).isHuman():
			try:
				self.ww2StilwellFollows(iGameTurn)
			except:
				import traceback
				traceback.print_exc()
		try:
			WW2Surrender.onEndPlayerTurn(iGameTurn, iPlayer)
		except:
			import traceback
			traceback.print_exc()
		try:
			WW2Peace.onEndPlayerTurn(iGameTurn, iPlayer)
		except:
			import traceback
			traceback.print_exc()

	def onGoldenAge(self, argsList):
		'Golden Age. Build 30: a golden age wipes anarchy, so the coup anarchy is put back at once (WW2Surrender)'
		self.parent.onGoldenAge(self, argsList)
		try:
			WW2Surrender.onGoldenAge(argsList[0])
		except:
			import traceback
			traceback.print_exc()
		try:
			WW2Peace.onGoldenAge(argsList[0])
		except:
			import traceback
			traceback.print_exc()



	def onUnitBuilt(self, argsList):
		'Unit Completed'
		self.parent.onUnitBuilt(self, argsList)
		city = argsList[0]
		unit = argsList[1]
		owner = unit.getOwner()
		player = PyPlayer(owner)
		infoUnit = unit.getUnitClassType()
		iCivilizationType = player.player.getCivilizationType()
		iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, unit.getUnitType())

		# Build 30: count the atomic bombs the USA and Britain build (Japanese Surrender event)
		try:
			WW2Surrender.onBombBuilt(unit)
		except:
			import traceback
			traceback.print_exc()

		# build 32: the Flak Vichy France builds cannot leave its city while it is Japan's vassal
		WW2Vichy.onUnitBuilt(unit)

		# Black Cats (build 16): new Catalinas get radar once the Allies have won at Guadalcanal
		if unit.getUnitType() == gc.getInfoTypeForString("UNIT_RECON_PLANE") and gc.getGame().getScriptData().find("<WW2_BLACK_CATS>") != -1:
			unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)
		# build 30: new Jakes get radar once Japan has won the Midway quest, or the Guadalcanal quest (build 35)
		if unit.getUnitType() == gc.getInfoTypeForString("UNIT_JAKE") and gc.getGame().getScriptData().find("<WW2_JAKE_RADAR>") != -1:
			unit.setHasPromotion(gc.getInfoTypeForString("PROMOTION_RADAR"), True)

		# Override for certain units, helps to consolidate naming (optimize ?)
		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_CARRIER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_CARRIER_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_SUPERCARRIER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_LIGHT_CARRIER")):
			if (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_AMERICA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_YORKTOWN")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_ESSEX")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_MIDWAY")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_LIGHT_CARRIER"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_JAPAN")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_SORYU")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_SHOKAKU")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_UNRYU")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_LIGHT_CARRIER"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_ENGLAND")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_ILLUSTRIOUS")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_IMPLACABLE")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_AUDACIOUS")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_LIGHT_CARRIER"))
			else:
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CARRIER")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CARRIER_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_SUPERCARRIER")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_LIGHT_CARRIER"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_BATTLESHIP_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_BATTLESHIP_3")):
			if (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_AMERICA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_SOUTH_DAKOTA")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_IOWA"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_JAPAN")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_NAGATO")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_YAMATO"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_ENGLAND")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_NELSON")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_KING_GEORGE_V"))
			else:
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_BATTLESHIP_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_BATTLESHIP_3"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_INFANTRY") or infoUnit == gc.getInfoTypeForString("UNITCLASS_INFANTRY_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_INFANTRY_3")):
			if (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_AMERICA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_GI")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_GI_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_GI_3"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_JAPAN")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_NIPPONESE")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_NIPPONESE_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_NIPPONESE_3"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_ENGLAND")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_BRITISH_INFANTRY")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_BRITISH_INFANTRY_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_BRITISH_INFANTRY_3"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_CHINA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CHINESE_INFANTRY")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CHINESE_INFANTRY_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CHINESE_INFANTRY_3"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_RUSSIA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_RED_INFANTRY")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_RED_INFANTRY_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_RED_INFANTRY_3"))
			else:
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_INFANTRY")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_INFANTRY_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_INFANTRY_3"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_LIGHT_TANK") or infoUnit == gc.getInfoTypeForString("UNITCLASS_TANK") or infoUnit == gc.getInfoTypeForString("UNITCLASS_HEAVY_TANK")):
			if (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_AMERICA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_STUART")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_SHERMAN")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_PERSHING"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_JAPAN")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_HA_GO")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_TYPE97")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CHI_NU"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_ENGLAND")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_BRITISH_STUART")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_MATILDA")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CHURCHILL"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_FRANCE_VICHY")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_PANHARD_178")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CHAR_B1")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_ARL_44"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_RUSSIA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_BT7")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_T34")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_HEAVY_TANK"))
			else:
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_LIGHT_TANK")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_TANK")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_HEAVY_TANK"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_MARINE") or infoUnit == gc.getInfoTypeForString("UNITCLASS_MARINE_2") or infoUnit == gc.getInfoTypeForString("UNITCLASS_MARINE_3")):
			if (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_AMERICA")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_AMERICAN_NAVY_SEAL")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_AMERICAN_NAVY_SEAL_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_AMERICAN_NAVY_SEAL_3"))
			elif (iCivilizationType == gc.getInfoTypeForString("CIVILIZATION_ENGLAND")):
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_ANZAC")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_ANZAC_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_ANZAC_3"))
			else:
				iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_MARINE")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_MARINE_2")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_MARINE_3"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_MOTORIZED_INFANTRY") or infoUnit == gc.getInfoTypeForString("UNITCLASS_MECHANIZED_INFANTRY")):
			iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_MOTORIZED_INFANTRY")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_ARMORED_TRUCK")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_MECHANIZED_INFANTRY"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_DESTROYER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_DESTROYER_2")):
			iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_DESTROYER")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_DESTROYER_2"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_SUBMARINE") or infoUnit == gc.getInfoTypeForString("UNITCLASS_SUBMARINE_2")):
			iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_SUBMARINE")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_SUBMARINE_2"))

		if (infoUnit == gc.getInfoTypeForString("UNITCLASS_CRUISER") or infoUnit == gc.getInfoTypeForString("UNITCLASS_CRUISER_2")):
			iCount = CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CRUISER")) + CyStatistics().getPlayerNumUnitsBuilt(owner, gc.getInfoTypeForString("UNIT_CRUISER_2"))


		if(len(unit.getNameNoDesc()) == 0): # Rename units with no names
			# Pass the civilization, unit type and counter along to the renamer
			szName = CivSpecificNameUtils.generateCivilizationName(iCivilizationType, infoUnit, iCount)
			if len(szName) > 0: # an empty name keeps the stock name (build 13)
				unit.setName(szName)
		


	def onGreatPersonBorn(self, argsList):
		'Great Person Born'
		pUnit, iPlayer, pCity = argsList
		player = PyPlayer(iPlayer)
		infoUnit = pUnit.getUnitClassType()	
		iCivilizationType = player.player.getCivilizationType()
		iCount = CyStatistics().getPlayerNumUnitsBuilt(iPlayer, pUnit.getUnitType())

		# build 29 (Tigran: how many Great Leaders the game makes): one line per great person, for the autorun summary
		# build 30 (Tigran, 20 Dec: "stop logging all great people: just leaders and generals"): only Great Generals
		# and Great Leaders (UNITCLASS_PROPHET, renamed in this mod)
		if not pUnit.isNone() and gc.getUnitClassInfo(pUnit.getUnitClassType()).getType() in ("UNITCLASS_GREAT_GENERAL", "UNITCLASS_PROPHET"):
			if pCity.isNone():
				szWhere = "no city (%d,%d)" % (pUnit.getX(), pUnit.getY())
			else:
				szWhere = "%s (%d,%d)" % (pCity.getName(), pCity.getX(), pCity.getY())
			CvUtil.pyPrint("WW2 great person turn %d player %d %s | %s | %s" % (gc.getGame().getGameTurn(), iPlayer, gc.getPlayer(iPlayer).getCivilizationShortDescription(0), gc.getUnitInfo(pUnit.getUnitType()).getType(), szWhere))

		# Check if we should even show the popup:
		if pUnit.isNone() or pCity.isNone():
			return
		
		if(len(pUnit.getNameNoDesc()) == 0):
			# Pass the civilization and unit type along to the renamer
			szName = CivSpecificNameUtils.generateCivilizationName(iCivilizationType, infoUnit, iCount)
			if len(szName) > 0: # an empty name keeps the stock name (build 13)
				pUnit.setName(szName)



	# Force AI war plan to Total War
	def doAIWarPlans(self, playerNum):
		pPlayer = gc.getPlayer(playerNum)
		iTeam = pPlayer.getTeam()
		pTeam = gc.getTeam(iTeam)
		if (not pPlayer.isHuman() and pPlayer.isAlive()):
			if (pTeam.getAtWarCount(false) > 0):
				for iLoopTeam in range(gc.getMAX_CIV_TEAMS()):
					if (iTeam != iLoopTeam):
						if (pTeam.isAtWar(iLoopTeam)):
							pTeam.AI_setWarPlan(iLoopTeam, WarPlanTypes.WARPLAN_TOTAL)
			else:
				for iLoopTeam in range(gc.getMAX_CIV_TEAMS()):
					if (iTeam != iLoopTeam):
						pTeam.AI_setWarPlan(iLoopTeam, WarPlanTypes.WARPLAN_PREPARING_TOTAL)
		return
