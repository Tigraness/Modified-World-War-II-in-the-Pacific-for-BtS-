## WWII in the Pacific+ (Tigranes, build 37 patches): the diplomacy of 1946.
##
## Tigran (2 Jan 2027): "make a complete diplo reset if game continues after VJ, all game related offences are forgiven and new
## scripted ones are set like with a new game, this includes worst enemies. As a reference take 1946 attitudes between Leaders
## (not citizens), even if VJ comes 1945 or 1947. MacArthur must hate Mao's guts, why is he pleased with him? Keep -2 you nuked us
## for any civ that got nuked or plagued. Roosevelt represents Truman".
##
## Why MacArthur was Pleased with Mao: Japan and Mao's China both fought Chiang's China the whole war, and the game counts that as
## fighting side by side ("shared war", up to +3), even while they fought each other. V-J Day (WW2Surrender.forgetWar) wiped only
## the bad feelings toward Japan, so the +3 was left.
##
## Once a game, when the map of 1946 is drawn (WW2Map1946.run, the first turn the game goes on after V-J Day, whatever the year):
## 1. the DLL wipes every memory and diplomatic counter between every two nations (CyGame.ww2ForgetDiplomacy), good and bad, as
##    at the start of a new game. "You nuked us!" stays at -2 for every nation that was nuked or struck by PX Sakusen's plague.
##    A war still going on (the Chinese civil war) keeps its "we are at war" and its length.
## 2. every nation's attitude toward every other is set to the level of the table below (the scenario's extra attitude,
##    CyPlayer.AI_ww2SetAttitudeTarget), "You nuked us!" on top. Borders, rank, vassals and the civil war move it later as in
##    any game, so a level can drift a little, as the map's own attitudes of 1941 do.
## 3. every team picks its worst enemy again (CyGame.ww2UpdateWorstEnemies). MacArthur's Japan now has one (Mao); it is
##    still nobody's worst enemy, having no army left (CvTeamAI::AI_updateWorstEnemy).
## A game that is already past the map of 1946 gets it at the start of its next turn, once.
## War and peace do not change: they stay fixed for the whole game (onGameStart), so no attitude here can start a war.
## Cost: one pass over 10 x 10 nations, about 200 attitude evaluations, once a game. Every loop has a fixed end.

from CvPythonExtensions import *
import CvUtil

gc = CyGlobalContext()
localText = CyTranslator()

TAG_DIPLO = "<WW2_DIPLO_1946=" # the turn it was done; the DLL reads it too (isWW2Diplomacy1946)

JAPAN = 0
AMERICA = 1
BRITAIN = 2
KMT = 3
DUTCH = 4
USSR = 5
INDIA = 6
PRC = 7
SIAM = 8
FRANCE = 9

# Attitude values aimed at, the middle of each level (Friendly from +10, Pleased +3 to +9, Cautious -2 to +2, Annoyed -3 to -9,
# Furious from -10), so a level keeps some room to drift
FRIENDLY = 13
PLEASED = 6
CAUTIOUS = 0
ANNOYED = -6
FURIOUS = -13
HATRED = -16 # deeper than Furious: the enemies of the Chinese civil war

# The leaders of 1946: MacArthur rules Japan, Roosevelt's leader stands for Truman, Churchill's for the British government
# (Attlee and Bevin), Gandhi's for Nehru's interim government, De Gaulle's for the French Provisional Government, the Thai
# leader for Pridi. Each row: what that leader feels about the others. A pair that is missing is Cautious.
ATTITUDES_1946 = {
	JAPAN: { # MacArthur: hates the Chinese communists, fought the Soviets in the Allied Council for Japan, backs Chiang
		PRC: HATRED, USSR: ANNOYED, KMT: PLEASED,
		AMERICA: CAUTIOUS, BRITAIN: CAUTIOUS, DUTCH: CAUTIOUS, INDIA: CAUTIOUS, SIAM: CAUTIOUS, FRANCE: CAUTIOUS},
	AMERICA: { # Truman: the Iron Curtain at Fulton and the Iran crisis, Marshall's failed truce in China, the Free Thai
		BRITAIN: FRIENDLY, KMT: PLEASED, DUTCH: PLEASED, SIAM: PLEASED, USSR: ANNOYED, PRC: ANNOYED,
		JAPAN: CAUTIOUS, INDIA: CAUTIOUS, FRANCE: CAUTIOUS},
	BRITAIN: { # the American loan; British troops brought the Dutch back to Java and the French to Saigon; India's independence talks
		AMERICA: FRIENDLY, DUTCH: PLEASED, FRANCE: PLEASED, USSR: ANNOYED,
		JAPAN: CAUTIOUS, KMT: CAUTIOUS, INDIA: CAUTIOUS, PRC: CAUTIOUS, SIAM: CAUTIOUS},
	KMT: { # Chiang: the civil war, the Soviets stripping Manchuria, "repay evil with good" toward Japan, friendship with Nehru
		PRC: HATRED, USSR: ANNOYED, AMERICA: PLEASED, JAPAN: PLEASED, INDIA: PLEASED,
		BRITAIN: CAUTIOUS, DUTCH: CAUTIOUS, SIAM: CAUTIOUS, FRANCE: CAUTIOUS},
	DUTCH: { # the Indonesian revolution: Soviet Ukraine took it to the United Nations in January, Nehru's India stood by the Republic
		AMERICA: PLEASED, BRITAIN: PLEASED, FRANCE: PLEASED, USSR: ANNOYED, INDIA: ANNOYED,
		JAPAN: CAUTIOUS, KMT: CAUTIOUS, PRC: CAUTIOUS, SIAM: CAUTIOUS},
	USSR: { # Stalin: the Iron Curtain speech and the Iran crisis, MacArthur's occupation, arms for Mao in Manchuria
		AMERICA: ANNOYED, BRITAIN: ANNOYED, JAPAN: ANNOYED, PRC: PLEASED,
		KMT: CAUTIOUS, DUTCH: CAUTIOUS, INDIA: CAUTIOUS, SIAM: CAUTIOUS, FRANCE: CAUTIOUS},
	INDIA: { # Nehru: on the side of Indonesia, a friend of Chiang, still bargaining with Britain
		KMT: PLEASED, DUTCH: ANNOYED,
		JAPAN: CAUTIOUS, AMERICA: CAUTIOUS, BRITAIN: CAUTIOUS, USSR: CAUTIOUS, PRC: CAUTIOUS, SIAM: CAUTIOUS, FRANCE: CAUTIOUS},
	PRC: { # Mao: the civil war, MacArthur and the Americans behind Chiang, Stalin as the model
		KMT: HATRED, JAPAN: FURIOUS, AMERICA: ANNOYED, USSR: PLEASED,
		BRITAIN: CAUTIOUS, DUTCH: CAUTIOUS, INDIA: CAUTIOUS, SIAM: CAUTIOUS, FRANCE: CAUTIOUS},
	SIAM: { # Pridi: America shielded Siam from Britain's peace terms; France took back the Mekong provinces in November
		AMERICA: PLEASED, FRANCE: ANNOYED,
		JAPAN: CAUTIOUS, BRITAIN: CAUTIOUS, KMT: CAUTIOUS, DUTCH: CAUTIOUS, USSR: CAUTIOUS, INDIA: CAUTIOUS, PRC: CAUTIOUS},
	FRANCE: { # the return to Indochina with British help, the quarrel over the Mekong provinces with Siam
		BRITAIN: PLEASED, DUTCH: PLEASED, SIAM: ANNOYED,
		JAPAN: CAUTIOUS, AMERICA: CAUTIOUS, KMT: CAUTIOUS, USSR: CAUTIOUS, INDIA: CAUTIOUS, PRC: CAUTIOUS},
}

def getTag():
	import WW2Surrender
	return WW2Surrender.getTag(TAG_DIPLO)

def isDone():
	return getTag() >= 0

def targetOf(iFrom, iTo):
	dRow = ATTITUDES_1946.get(iFrom, {})
	return dRow.get(iTo, CAUTIOUS)

def levelName(iValue):
	if iValue >= 10:
		return "Friendly"
	if iValue >= 3:
		return "Pleased"
	if iValue <= -10:
		return "Furious"
	if iValue <= -3:
		return "Annoyed"
	return "Cautious"

def run():
	'Called by WW2Map1946.run at the start of every turn after V-J Day; does its work once'
	import WW2Surrender
	if isDone():
		return
	iTurn = gc.getGame().getGameTurn()
	WW2Surrender.setTag(TAG_DIPLO, iTurn) # first, so that a mistake below cannot repeat every turn
	try:
		reset(iTurn)
	except:
		import traceback
		traceback.print_exc()

def reset(iTurn):
	import WW2Surrender
	lNuked = []
	for iFrom in range(gc.getMAX_CIV_PLAYERS()):
		for iTo in range(gc.getMAX_CIV_PLAYERS()):
			if iFrom != iTo and gc.getPlayer(iFrom).AI_getMemoryCount(iTo, MemoryTypes.MEMORY_NUKED_US) > 0:
				lNuked.append("%d by %d" % (iFrom, iTo))
	iWiped = gc.getGame().ww2ForgetDiplomacy()
	lNews = []
	for iFrom in range(gc.getMAX_CIV_PLAYERS()):
		pFrom = gc.getPlayer(iFrom)
		if not pFrom.isAlive() or pFrom.isBarbarian():
			continue
		lRow = []
		for iTo in range(gc.getMAX_CIV_PLAYERS()):
			if iTo == iFrom or not gc.getPlayer(iTo).isAlive():
				continue
			iNow = pFrom.AI_ww2SetAttitudeTarget(iTo, targetOf(iFrom, iTo))
			lRow.append("%d %s %+d" % (iTo, levelName(iNow), iNow))
		lNews.append("%d: %s" % (iFrom, ", ".join(lRow)))
	gc.getGame().ww2UpdateWorstEnemies() # the DLL writes the new worst enemies to WW2_Diplomacy.log
	WW2Surrender.tellAll(localText.getText("TXT_KEY_WW2_DIPLO_1946", ()), "AS2D_POSITIVE_DINK")
	CvUtil.pyPrint("WW2 turn %d: diplomacy of 1946: %d memories wiped; nuked or plagued, kept at -2 (victim by attacker): %s" % (iTurn, iWiped, lNuked))
	CvUtil.pyPrint("WW2 turn %d: attitudes of 1946 (toward player: level value): %s" % (iTurn, " | ".join(lNews)))
