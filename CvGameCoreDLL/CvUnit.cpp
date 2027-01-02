// unit.cpp

#include "CvGameCoreDLL.h"
#include "CvUnit.h"
#include "CvArea.h"
#include "CvPlot.h"
#include "CvCity.h"
#include "CvGlobals.h"
#include "CvGameCoreUtils.h"
#include "CvGameAI.h"
#include "CvMap.h"
#include "CvPlayerAI.h"
#include "CvRandom.h"
#include "CvTeamAI.h"
#include "CvGameCoreUtils.h"
#include "CyUnit.h"
#include "CyArgsList.h"
#include "CyPlot.h"
#include "CvDLLEntityIFaceBase.h"
#include "CvDLLInterfaceIFaceBase.h"
#include "CvDLLEngineIFaceBase.h"
#include "CvEventReporter.h"
#include "CvDLLPythonIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CvInfos.h"
#include "FProfiler.h"
#include "CvPopupInfo.h"
#include "CvArtFileMgr.h"
#include "FVariableSystem.h"
#include "CvWW2Plague.h"	// WWII in the Pacific+ (build 30)

/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes): bombing rule helpers                                        */
/* Every chance used by the bombing rules is read from GlobalDefinesAlt.xml, so the numbers can */
/* be changed without rebuilding the DLL. The second argument is the value used if the define  */
/* is missing from the XML.                                                                     */
/************************************************************************************************/
static int getWW2Define(const char* szName, int iDefault)
{
	int iValue = iDefault;
	GC.getDefinesVarSystem()->GetValue(szName, iValue);
	return iValue;
}

static bool hasWW2Surprise(const CvUnit* pUnit)
{
	static PromotionTypes eSurprise = NO_PROMOTION;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eSurprise = (PromotionTypes)GC.getInfoTypeForString("PROMOTION_SURPRISE", true);
		bLookedUp = true;
	}
	return (eSurprise != NO_PROMOTION && pUnit->isHasPromotion(eSurprise));
}

// WWII in the Pacific+ (build 34; Tigran, 26 Dec 2026: "the main problem is that America does not know how to capitalize
// on the intel from Magic. They might waste surprise promotion against some stupid targets. Perhaps AI USA should keep
// surprise for the designated planes until they attempt to attack ANY carrier (regardless of outcome)"). True when this
// plane of the computer United States still has Surprise (from Magic) and pTarget holds no enemy carrier: it then makes
// no air strike or bombing mission there. Its Surprise goes after its first strike on a tile with a carrier, as for any
// plane. When the enemy has no carriers left anywhere, the hold ends. Cost: nothing for planes without Surprise; else one
// pass over the units of one tile and, only if none is a carrier, a count over the players.
static bool isWW2SurpriseHeldFor(const CvUnit* pUnit, const CvPlot* pTarget)
{
	if (pTarget == NULL || !hasWW2Surprise(pUnit) || !GET_PLAYER(pUnit->getOwnerINLINE()).AI_isWW2America())
	{
		return false;
	}
	// Tigran, 26 Dec 2026: "End it on turn 40" (the Midway quest's deadline); from turn 41 these planes strike anything
	if (GC.getGameINLINE().getGameTurn() > getWW2Define("WW2_AI_MIDWAY_MAGIC_UNTIL", 40))
	{
		return false;
	}
	static int aiCarrier[4] = {-2, -2, -2, -2};
	if (aiCarrier[0] == -2)
	{
		const char* aszClass[4] = {"UNITCLASS_CARRIER", "UNITCLASS_CARRIER_2", "UNITCLASS_MODERN_CARRIER", "UNITCLASS_LIGHT_CARRIER"};
		for (int iI = 0; iI < 4; iI++)
		{
			aiCarrier[iI] = GC.getInfoTypeForString(aszClass[iI], true);
		}
	}
	CLLNode<IDInfo>* pUnitNode = pTarget->headUnitNode();
	while (pUnitNode != NULL)
	{
		const CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pTarget->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && atWar(pLoopUnit->getTeam(), pUnit->getTeam()))
		{
			for (int iI = 0; iI < 4; iI++)
			{
				if (aiCarrier[iI] >= 0 && pLoopUnit->getUnitClassType() == (UnitClassTypes)aiCarrier[iI])
				{
					return false;
				}
			}
		}
	}
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		const CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iPlayer);
		if (kEnemy.isAlive() && atWar(kEnemy.getTeam(), pUnit->getTeam()))
		{
			for (int iI = 0; iI < 4; iI++)
			{
				if (aiCarrier[iI] >= 0 && kEnemy.getUnitClassCount((UnitClassTypes)aiCarrier[iI]) > 0)
				{
					return true;
				}
			}
		}
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 20): Surprise is for the first strike only. Called right after an air
// strike or an air bombing mission has been carried out (the strike's own rolls have already used Surprise).
// A plane shot down on the way is skipped. Cost: one promotion check per strike.
void CvUnit::loseWW2Surprise()
{
	if (!isDead() && hasWW2Surprise(this))
	{
		setHasPromotion((PromotionTypes)GC.getInfoTypeForString("PROMOTION_SURPRISE"), false);
	}
}
// WWII in the Pacific+ (Tigranes, build 30; Tigran, 21 Dec 2026: "no fight no reward ... If any air mission was fired
// against Midway, other than scouting, there was a fight there"). An air strike, air bombing mission of any kind, fighter
// engagement, nuke or biological attack aimed at Midway or a tile next to it (WW2_MIDWAY_FIGHT: x,y,first turn,last turn,
// the quest window 27-40), by anyone, puts <WW2_MIDWAY_FIGHT> in the game's script data once; the Midway quest
// (CvRandomEventInterface.PY) reads it on turn 40. Recon, paradrops and airlifts do not count. Cost: a define parsed once,
// a turn and distance check per air mission; the script data is read only for a mission at Midway in the window.
void ww2NoteMidwayFight(const CvPlot* pPlot)
{
	static int s_iX = -2, s_iY = -1, s_iFirst = 0, s_iLast = -1;
	if (s_iX == -2)
	{
		s_iX = -1;
		const char* szDef = GC.getDefineSTRING("WW2_MIDWAY_FIGHT");
		int iX, iY, iFirst, iLast;
		if (szDef != NULL && sscanf(szDef, "%d,%d,%d,%d", &iX, &iY, &iFirst, &iLast) == 4)
		{
			s_iX = iX;
			s_iY = iY;
			s_iFirst = iFirst;
			s_iLast = iLast;
		}
	}
	if (pPlot == NULL || s_iX < 0)
	{
		return;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (iTurn < s_iFirst || iTurn > s_iLast || stepDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), s_iX, s_iY) > 1)
	{
		return;
	}
	std::string szData = GC.getGameINLINE().getScriptData();
	if (szData.find("<WW2_MIDWAY_FIGHT>") != std::string::npos)
	{
		return;
	}
	GC.getGameINLINE().setScriptData(szData + "<WW2_MIDWAY_FIGHT>");
	CvString szLine;
	szLine.Format("Turn %d: first air attack at Midway (%d,%d), the Midway quest has a fight\n", iTurn, pPlot->getX_INLINE(), pPlot->getY_INLINE());
	gDLL->logMsg("WW2_Objectives.log", szLine);
}


/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 13): Fukkaku positions. Japan's Fukkaku Garrison         */
/* (UNIT_MACHINE_GUN_2) fought from caves and tunnels that bombardment barely touched: air        */
/* strikes, naval and artillery ranged fire, opportunity fire and collateral damage cannot take  */
/* them below WW2_FUKKAKU_MIN_HEALTH (75%) health. Direct attacks are not limited.               */
/************************************************************************************************/
// The ability belongs to the unit type itself, so it shows in the Civilopedia under the unit (no promotion).
bool isWW2FukkakuUnit(UnitTypes eUnit)
{
	static UnitTypes eFukkaku = NO_UNIT;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eFukkaku = (UnitTypes)GC.getInfoTypeForString("UNIT_MACHINE_GUN_2", true);
		bLookedUp = true;
	}
	return (eFukkaku != NO_UNIT && eUnit == eFukkaku);
}

static bool hasWW2Fukkaku(const CvUnit* pUnit)
{
	return isWW2FukkakuUnit(pUnit->getUnitType());
}

// WWII in the Pacific+ (build 30; Tigran, 20 Dec: "Start special log on Fukkaku. We need to balance it from game
// results"): one line per Fukkaku Garrison event in Logs/WW2_Fukkaku.log. Called only for Fukkaku units.
void logWW2Fukkaku(const CvUnit* pUnit, const char* szWhat)
{
	if (pUnit == NULL)
	{
		return;
	}
	CvPlot* pPlot = pUnit->plot();
	CvCity* pCity = (pPlot != NULL) ? pPlot->getPlotCity() : NULL;
	CvString szLine;
	szLine.Format("turn %d: player %d Fukkaku %d at (%d,%d) %S: %s\n", GC.getGameINLINE().getGameTurn(), (int)pUnit->getOwnerINLINE(), pUnit->getID(),
		pUnit->getX_INLINE(), pUnit->getY_INLINE(), (pCity != NULL) ? pCity->getName().GetCString() : L"(no city)", szWhat);
	gDLL->logMsg("WW2_Fukkaku.log", szLine);
}

// WWII in the Pacific+ (build 32; Tigran, 22 Dec 2026: "Would be nice to log total worker deaths and captures"):
// Logs/WW2_Workers.log, one line per worker lost and, when they change, one line of running totals per nation. Log
// only: nothing in the game reads it. "Worker" is any land unit that can work (Laborers, Coolies, Seabees, POWs).
enum WW2WorkerLossTypes { WW2_WORKER_MALARIA, WW2_WORKER_CAPTURED, WW2_WORKER_DISBANDED, WW2_WORKER_KILLED, WW2_WORKER_LOST, NUM_WW2_WORKER_LOSS };
static int s_aiWW2WorkerLoss[MAX_PLAYERS][NUM_WW2_WORKER_LOSS];
static int s_aiWW2WorkerTaken[MAX_PLAYERS];
static bool s_abWW2WorkerChanged[MAX_PLAYERS];
static int s_iWW2WorkerTurn = -1;
// kill(true) only marks a unit; it is removed later, by a second kill that no longer knows why. The reason waits here,
// by owner and unit. "" = write no line (the unit was only changed into another type, or was a capture thrown away).
static std::map<std::pair<int, int>, std::pair<int, CvString> > s_mapWW2WorkerReason;

static bool isWW2WorkerUnit(const CvUnit* pUnit)
{
	return (pUnit->getUnitInfo().getWorkRate() > 0 && pUnit->getDomainType() == DOMAIN_LAND);
}

static CvString getWW2WorkerPlayer(PlayerTypes ePlayer)
{
	const char* szCiv = GC.getCivilizationInfo(GET_PLAYER(ePlayer).getCivilizationType()).getType();
	if (strncmp(szCiv, "CIVILIZATION_", 13) == 0)
	{
		szCiv += 13;
	}
	return CvString::format("player %d %s", (int)ePlayer, szCiv);
}

static void noteWW2WorkerReason(const CvUnit* pUnit, int iKind, const CvString& szReason)
{
	std::pair<int, int> kKey((int)pUnit->getOwnerINLINE(), pUnit->getID());
	if (s_mapWW2WorkerReason.find(kKey) == s_mapWW2WorkerReason.end()) // the first reason is the real one
	{
		s_mapWW2WorkerReason[kKey] = std::make_pair(iKind, szReason);
	}
}

static void logWW2WorkerLoss(PlayerTypes eOwner, PlayerTypes eCaptor, int iKind, const CvString& szUnit, const CvString& szReason)
{
	static const char* aszKind[NUM_WW2_WORKER_LOSS] = { "malaria", "captured", "captured and disbanded", "killed", "lost" };
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (iTurn < s_iWW2WorkerTurn) // another game was started or an older save loaded: count from zero
	{
		memset(s_aiWW2WorkerLoss, 0, sizeof(s_aiWW2WorkerLoss));
		memset(s_aiWW2WorkerTaken, 0, sizeof(s_aiWW2WorkerTaken));
		memset(s_abWW2WorkerChanged, 0, sizeof(s_abWW2WorkerChanged));
	}
	s_iWW2WorkerTurn = iTurn;
	s_aiWW2WorkerLoss[eOwner][iKind]++;
	s_abWW2WorkerChanged[eOwner] = true;
	if (eCaptor != NO_PLAYER)
	{
		s_aiWW2WorkerTaken[eCaptor]++;
		s_abWW2WorkerChanged[eCaptor] = true;
	}
	CvString szLine;
	szLine.Format("turn %d | %s | %s | %s | %s\n", iTurn, aszKind[iKind], getWW2WorkerPlayer(eOwner).GetCString(), szUnit.GetCString(), szReason.GetCString());
	gDLL->logMsg("WW2_Workers.log", szLine);
}

// called once a turn by CvGame::doTurn
void ww2FlushWorkerTotals()
{
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (s_abWW2WorkerChanged[iI])
		{
			s_abWW2WorkerChanged[iI] = false;
			CvString szLine;
			szLine.Format("turn %d | totals | %s | malaria %d | captured %d | captured and disbanded %d | killed %d | lost %d | took %d\n",
				GC.getGameINLINE().getGameTurn(), getWW2WorkerPlayer((PlayerTypes)iI).GetCString(), s_aiWW2WorkerLoss[iI][WW2_WORKER_MALARIA],
				s_aiWW2WorkerLoss[iI][WW2_WORKER_CAPTURED], s_aiWW2WorkerLoss[iI][WW2_WORKER_DISBANDED], s_aiWW2WorkerLoss[iI][WW2_WORKER_KILLED],
				s_aiWW2WorkerLoss[iI][WW2_WORKER_LOST], s_aiWW2WorkerTaken[iI]);
			gDLL->logMsg("WW2_Workers.log", szLine);
		}
	}
}

// WW2 build 29 (Tigran): bombardment kills only broken units in the open. "Open" depends on who fires:
// - a city without Fortifications is open to every bombardment (planes, artillery, ships, opportunity fire);
// - a city with Fortifications is open to planes only; a city with a Bunker is not open at all;
// - a Fort (an improvement that acts as a city) is never open; any other plot is open.
// bAir: the fire comes from a plane.
static bool isWW2OpenToBombard(const CvPlot* pPlot, bool bAir)
{
	if (pPlot == NULL)
	{
		return false;
	}
	if (pPlot->getImprovementType() != NO_IMPROVEMENT && GC.getImprovementInfo(pPlot->getImprovementType()).isActsAsCity())
	{
		return false;
	}
	CvCity* pCity = pPlot->getPlotCity();
	if (pCity == NULL)
	{
		return true;
	}
	static int iBunker = -2;
	static int iFortifications = -2;
	if (iBunker == -2)
	{
		iBunker = GC.getInfoTypeForString("BUILDING_BUNKER");
		iFortifications = GC.getInfoTypeForString("BUILDING_FORTIFICATIONS");
	}
	if (iBunker >= 0 && pCity->getNumBuilding((BuildingTypes)iBunker) > 0)
	{
		return false;
	}
	if (iFortifications >= 0 && pCity->getNumBuilding((BuildingTypes)iFortifications) > 0)
	{
		return bAir;
	}
	return true;
}

// True if fire from pAttacker (an air strike, range bombard or opportunity fire) may finish pVictim off: a land unit
// that is open to that fire (isWW2OpenToBombard), is not a Fukkaku Garrison, and whose health is already below
// WW2_BOMBARD_KILL_HEALTH percent (25). pAttacker NULL counts as ground fire.
bool isWW2BombardKillable(const CvUnit* pVictim, const CvUnit* pAttacker)
{
	if (pVictim == NULL || pVictim->getDomainType() != DOMAIN_LAND || hasWW2Fukkaku(pVictim))
	{
		return false;
	}
	if (!isWW2OpenToBombard(pVictim->plot(), pAttacker != NULL && pAttacker->getDomainType() == DOMAIN_AIR))
	{
		return false;
	}
	// build 35 (Tigran, 27 Dec 2026: "any plane now allowed to bombard/strafe any unit to death, ships included, just no one
	// shots for any fighter plane and respect the floor rules in forts cities"): a plane may kill troops that are open to air
	// fire at any health. Ground fire still kills only broken units
	if (pAttacker != NULL && pAttacker->getDomainType() == DOMAIN_AIR)
	{
		return true;
	}
	int iKillHealth = std::max(0, std::min(100, getWW2Define("WW2_BOMBARD_KILL_HEALTH", 25)));
	return (pVictim->currHitPoints() * 100 < pVictim->maxHitPoints() * iKillHealth);
}

// Returns the damage pVictim may end up with from bombardment, given the damage it would get.
// Fukkaku Garrisons keep WW2_FUKKAKU_MIN_HEALTH (75%). Build 29: any other land unit stops at
// WW2_BOMBARD_MAX_DAMAGE (75%) unless isWW2BombardKillable; ships keep their own rules (they can be sunk).
static int capWW2BombardDamageImpl(const CvUnit* pVictim, int iNewDamage, const CvUnit* pAttacker, bool bLog)
{
	if (iNewDamage <= pVictim->getDamage())
	{
		return iNewDamage;
	}
	int iMaxDamage;
	if (hasWW2Fukkaku(pVictim))
	{
		int iMinHealth = std::max(0, std::min(100, getWW2Define("WW2_FUKKAKU_MIN_HEALTH", 75)));
		iMaxDamage = (pVictim->maxHitPoints() * (100 - iMinHealth)) / 100;
		// build 30: WW2_Fukkaku.log, fire that the 75% floor stopped (not the AI's look-ahead checks)
		if (bLog && iNewDamage > iMaxDamage)
		{
			logWW2Fukkaku(pVictim, CvString::format("bombardment by player %d %S stopped at the floor: would have taken %d, took %d",
				(pAttacker != NULL) ? (int)pAttacker->getOwnerINLINE() : -1, (pAttacker != NULL) ? pAttacker->getName().GetCString() : L"(unknown)",
				iNewDamage - pVictim->getDamage(), std::max(0, iMaxDamage - pVictim->getDamage())).GetCString());
		}
	}
	else if (pVictim->getDomainType() == DOMAIN_LAND && !isWW2BombardKillable(pVictim, pAttacker))
	{
		iMaxDamage = (pVictim->maxHitPoints() * std::max(0, std::min(100, getWW2Define("WW2_BOMBARD_MAX_DAMAGE", 75)))) / 100;
	}
	else
	{
		return iNewDamage;
	}
	return std::max(pVictim->getDamage(), std::min(iNewDamage, iMaxDamage));
}

static int capWW2BombardDamage(const CvUnit* pVictim, int iNewDamage, const CvUnit* pAttacker)
{
	return capWW2BombardDamageImpl(pVictim, iNewDamage, pAttacker, true);
}

// build 35: the damage pVictim would have after an air attack by pAttacker that deals iDamage, under the same rules as
// airStrike (no air combat limit, the floors). For the AI's target values; nothing is logged.
int getWW2AirStrikeNewDamage(const CvUnit* pVictim, int iDamage, const CvUnit* pAttacker)
{
	int iNew = std::max(pVictim->getDamage(), std::min(pVictim->getDamage() + std::max(0, iDamage), pVictim->maxHitPoints()));
	return capWW2BombardDamageImpl(pVictim, iNew, pAttacker, false);
}

// WW2 build 29: one line per unit killed by bombardment in WW2_BombardKills.log (call before the damage is set).
static void logWW2BombardKill(const CvUnit* pAttacker, const CvUnit* pVictim, int iNewDamage, const char* szKind)
{
	if (pVictim == NULL || pVictim->getDomainType() != DOMAIN_LAND || iNewDamage < pVictim->maxHitPoints())
	{
		return;
	}
	CvWString szAttacker = pAttacker->getName();
	CvWString szVictim = pVictim->getName();
	CvString szLine;
	szLine.Format("turn %d: %s by player %d %S from (%d,%d) killed player %d %S at (%d,%d), health before %d of %d\n",
		GC.getGameINLINE().getGameTurn(), szKind, (int)pAttacker->getOwnerINLINE(), szAttacker.GetCString(),
		pAttacker->getX_INLINE(), pAttacker->getY_INLINE(), (int)pVictim->getOwnerINLINE(), szVictim.GetCString(),
		pVictim->getX_INLINE(), pVictim->getY_INLINE(), pVictim->currHitPoints(), pVictim->maxHitPoints());
	gDLL->logMsg("WW2_BombardKills.log", szLine);
}

// WW2 build 30: a German raider (isWW2Raider) won a battle: one line in WW2_Raiders.log (its losses are logged in kill)
static void logWW2RaiderWin(const CvUnit* pWinner, const CvUnit* pLoser, bool bAttacking)
{
	if (pWinner == NULL || pLoser == NULL || !isWW2Raider(pWinner))
	{
		return;
	}
	CvWString szLoser = pLoser->getName();
	CvString szWhat;
	szWhat.Format("sank %S of player %d at %d,%d (%s), own health %d of %d", szLoser.GetCString(), (int)pLoser->getOwnerINLINE(),
		pLoser->getX_INLINE(), pLoser->getY_INLINE(), bAttacking ? "attacking" : "defending", pWinner->currHitPoints(), pWinner->maxHitPoints());
	logWW2Raider(pWinner, szWhat.GetCString());
}

// WW2 build 35 (Tigran, 28 Dec 2026: "the word SUNK must be all caps for easy spotting in logs ... use destroyed not sunk
// for NAS"): a ship (or a Ko-hyoteki midget submarine) that dies is SUNK in messages, a Naval Air Station is DESTROYED.
// The verb is an extra text argument; the stock texts for land and air units simply do not use it.
static bool isWW2SinkingUnit(const CvUnit* pUnit)
{
	static int s_iKoHyoteki = -2;
	if (s_iKoHyoteki == -2)
	{
		s_iKoHyoteki = GC.getInfoTypeForString("UNIT_KO_HYOTEKI", true);
	}
	return pUnit != NULL && (pUnit->getDomainType() == DOMAIN_SEA || pUnit->getUnitType() == s_iKoHyoteki);
}

static CvWString getWW2SinkVerb(const CvUnit* pUnit)
{
	static int s_iNAS = -2;
	if (s_iNAS == -2)
	{
		s_iNAS = GC.getInfoTypeForString("UNIT_CARRIER", true); // the Naval Air Station
	}
	if (!isWW2SinkingUnit(pUnit))
	{
		return CvWString();
	}
	return gDLL->getText((pUnit->getUnitType() == s_iNAS) ? "TXT_KEY_WW2_VERB_DESTROYED" : "TXT_KEY_WW2_VERB_SUNK");
}

// the stock combat texts, or their ship versions ("Your X has SUNK the Y!") when the unit that died is a ship
static const char* getWW2LossKey(const char* szKey, const CvUnit* pLoser)
{
	if (!isWW2SinkingUnit(pLoser))
	{
		return szKey;
	}
	std::string sKey(szKey);
	if (sKey == "TXT_KEY_MISC_YOU_UNIT_DESTROYED_ENEMY") return "TXT_KEY_WW2_SHIP_YOU_SANK";
	if (sKey == "TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED_UNKNOWN") return "TXT_KEY_WW2_SHIP_SUNK_UNKNOWN";
	if (sKey == "TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED") return "TXT_KEY_WW2_SHIP_SUNK_BY";
	if (sKey == "TXT_KEY_MISC_YOU_UNIT_DIED_ATTACKING") return "TXT_KEY_WW2_SHIP_SUNK_ATTACKING";
	if (sKey == "TXT_KEY_MISC_YOU_KILLED_ENEMY_UNIT") return "TXT_KEY_WW2_SHIP_YOU_SANK_DEFENDING";
	return szKey;
}

// WW2 build 29: a unit killed by range bombard (in the open or in an open city): wins, war weariness, war success,
// messages and the combatResult event, as DCM's RevolutionDCM bombard fix meant to do. Call before the damage is set.
static void reportWW2RangedKill(CvUnit* pAttacker, CvUnit* pLoopUnit, CvPlot* pPlot)
{
	CvWString szBuffer;
	if (pLoopUnit->isBarbarian())
	{
		GET_PLAYER(pAttacker->getOwnerINLINE()).changeWinsVsBarbs(1);
	}
	if (!pAttacker->getUnitInfo().isHiddenNationality() && !pLoopUnit->getUnitInfo().isHiddenNationality())
	{
		GET_TEAM(pLoopUnit->getTeam()).changeWarWeariness(pAttacker->getTeam(), *pPlot, GC.getDefineINT("WW_UNIT_KILLED_DEFENDING"));
		GET_TEAM(pAttacker->getTeam()).changeWarWeariness(pLoopUnit->getTeam(), *pPlot, GC.getDefineINT("WW_KILLED_UNIT_ATTACKING"));
		GET_TEAM(pAttacker->getTeam()).AI_changeWarSuccess(pLoopUnit->getTeam(), GC.getDefineINT("WAR_SUCCESS_ATTACKING"));
	}
	szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_DESTROYED_ENEMY", pLoopUnit), pAttacker->getWW2LogName().GetCString(), pLoopUnit->getWW2LogName().GetCString(), getWW2SinkVerb(pLoopUnit).GetCString());
	gDLL->getInterfaceIFace()->addMessage(pAttacker->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			
	if (pAttacker->getVisualOwner(pLoopUnit->getTeam()) != pAttacker->getOwnerINLINE())
	{
		szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED_UNKNOWN", pLoopUnit), pLoopUnit->getWW2LogName().GetCString(), pAttacker->getWW2LogName().GetCString(), getWW2SinkVerb(pLoopUnit).GetCString());
	}
	else
	{
		szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED", pLoopUnit), pLoopUnit->getWW2LogName().GetCString(), pAttacker->getWW2LogName().GetCString(), pAttacker->getVisualCivAdjective(pLoopUnit->getTeam()), getWW2SinkVerb(pLoopUnit).GetCString());
	}
	gDLL->getInterfaceIFace()->addMessage(pLoopUnit->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer,GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	// report event to Python, along with some other key state
	CvEventReporter::getInstance().combatResult(pAttacker, pLoopUnit);
}

// WW2 build 19: true for a Fukkaku Garrison already at its bombardment floor, which no air strike can hurt.
// Build 29: also any land unit at the 75% bombardment floor (WW2_BOMBARD_MAX_DAMAGE) that may not be killed.
// CvPlot::getBestDefender skips such a unit for a plane, the same way it skips a unit at the plane's air combat
// limit, so the AI stops sending strikes that do nothing (12 wasted Catalina strikes in the build 18 autorun).
bool isWW2FukkakuAtFloor(const CvUnit* pUnit, const CvUnit* pAttacker)
{
	if (pUnit == NULL || pUnit->getDomainType() != DOMAIN_LAND)
	{
		return false;
	}
	return (capWW2BombardDamageImpl(pUnit, pUnit->maxHitPoints(), pAttacker, false) <= pUnit->getDamage());
}

// Rolls a percentage chance: returns true iChance times out of 100.
static bool rollWW2Chance(int iChance, const char* szLog)
{
	if (iChance <= 0)
	{
		return false;
	}
	if (iChance >= 100)
	{
		return true;
	}
	return (GC.getGameINLINE().getSorenRandNum(100, szLog) < iChance);
}

// Air attack on a ship (air strike or Port Airbomb): WW2_SHIP_MISS_CHANCE percent of attacks miss and do no
// damage; the rest deal the normal air strike damage times a random WW2_SHIP_DAMAGE_MIN_PERCENT to
// WW2_SHIP_DAMAGE_MAX_PERCENT percent, so hits range from scratches to heavy damage.
static int rollWW2ShipDamage(int iBaseDamage, bool& bMissed)
{
	bMissed = rollWW2Chance(getWW2Define("WW2_SHIP_MISS_CHANCE", 20), "Air attack on ship: miss");
	if (bMissed)
	{
		return 0;
	}
	int iMin = std::max(0, getWW2Define("WW2_SHIP_DAMAGE_MIN_PERCENT", 50));
	int iMax = std::max(iMin, getWW2Define("WW2_SHIP_DAMAGE_MAX_PERCENT", 150));
	int iPercent = iMin + GC.getGameINLINE().getSorenRandNum(iMax - iMin + 1, "Air attack on ship: damage");
	return std::max(1, (iBaseDamage * iPercent) / 100);
}

// Civilian losses from stray bombs (Tigranes): every bombing raid on a city rolls once. Level bombers with a bomb
// rate of at least WW2_STRATEGIC_MIN_BOMB_RATE (12: the mid-war and heavy bombers) kill 1 population
// WW2_STRATEGIC_POP_LOSS_CHANCE (20%) of the time; every other plane WW2_TACTICAL_POP_LOSS_CHANCE (2%).
// Red promotions (Tigranes): Biohazard (Japan, level bombers) adds WW2_BIOHAZARD_POP_LOSS_BONUS against Chinese
// cities; Firebombing (America, Heavy Bomber class = B-29) adds WW2_FIREBOMB_POP_LOSS_BONUS everywhere, and its
// civilian losses cost WW2_FIREBOMB_EXTRA_POP_LOSS more population.
static bool hasWW2Promotion(const CvUnit* pUnit, const char* szPromotion)
{
	int iPromotion = GC.getInfoTypeForString(szPromotion);
	return (iPromotion != NO_PROMOTION && pUnit->isHasPromotion((PromotionTypes)iPromotion));
}

static bool isWW2CivType(PlayerTypes ePlayer, const char* szCiv)
{
	return (ePlayer != NO_PLAYER && GET_PLAYER(ePlayer).getCivilizationType() == (CivilizationTypes)GC.getInfoTypeForString(szCiv));
}

static int getWW2PopLossChance(const CvUnit* pPlane, const CvCity* pCity)
{
	int iChance;
	if (GC.getUnitInfo(pPlane->getUnitType()).getBombRate() >= getWW2Define("WW2_STRATEGIC_MIN_BOMB_RATE", 12))
	{
		iChance = getWW2Define("WW2_STRATEGIC_POP_LOSS_CHANCE", 20);
	}
	else
	{
		iChance = getWW2Define("WW2_TACTICAL_POP_LOSS_CHANCE", 2);
	}
	// build 30: the Biohazard bonus against Chinese cities is gone; Biohazard planes fly Biological Attack instead
	// (CvUnit::ww2BioAttack, once PX Sakusen is armed)
	if (hasWW2Promotion(pPlane, "PROMOTION_FIREBOMBING"))
	{
		iChance += getWW2Define("WW2_FIREBOMB_POP_LOSS_BONUS", 20);
	}
	return iChance;
}

// Population a civilian-loss hit removes; a city never drops below size 1.
static int getWW2PopLossAmount(const CvUnit* pPlane, const CvCity* pCity)
{
	int iLoss = 1;
	if (hasWW2Promotion(pPlane, "PROMOTION_FIREBOMBING"))
	{
		iLoss += std::max(0, getWW2Define("WW2_FIREBOMB_EXTRA_POP_LOSS", 1));
	}
	return std::max(0, std::min(iLoss, pCity->getPopulation() - 1));
}

// WWII in the Pacific+ (build 23): one line per Hangar or Port raid in WW2_AirRaids.log, for the autorun summary.
// szKind is "hangar" or "port". pTarget is the plane or ship hit (NULL when the raid was intercepted or found no
// target); iNewDamage is its damage after the raid, compared with its damage before.
// Build 24: no percent sign in the line. logMsg reads the line as a printf format, so "45%" followed by the
// newline was read as a format code; that is why the autorun summary said "No raids logged" (the PC session
// found the same bug in the Python economy log, a4882ba). The last number is the damage done, in percent.
// Build 30 (Tigran Dec 20 2026, log slimming item 3): the raid lines stay, one per raid result, and each turn ends
// with one total line per nation ("raid totals"). The per-plane "flies from land" line of the carrier planes (3,692
// lines in game 2) is now only counted into that total. Cost: a few integer adds; the total is written once a turn.
// Slots: 0 raids, 1 sunk, 2 destroyed, 3 damaged, 4 miss, 5 intercepted, 6 no target, 7 carrier planes from land.
static int s_iWW2RaidTotalsTurn = -1;
static int s_aaiWW2RaidTotals[MAX_PLAYERS][8];

void ww2FlushAirRaidTotals()
{
	if (s_iWW2RaidTotalsTurn < 0)
	{
		return;
	}
	for (int iP = 0; iP < MAX_PLAYERS; iP++)
	{
		int* ai = s_aaiWW2RaidTotals[iP];
		if (ai[0] > 0 || ai[7] > 0)
		{
			CvString szLine;
			szLine.Format("turn %d player %d raid totals: raids %d (sunk %d destroyed %d damaged %d miss %d intercepted %d no target %d), carrier planes flying from land %d\n",
				s_iWW2RaidTotalsTurn, iP, ai[0], ai[1], ai[2], ai[3], ai[4], ai[5], ai[6], ai[7]);
			gDLL->logMsg("WW2_AirRaids.log", szLine);
		}
		for (int iS = 0; iS < 8; iS++)
		{
			ai[iS] = 0;
		}
	}
	s_iWW2RaidTotalsTurn = -1;
}

void ww2AirRaidCount(PlayerTypes ePlayer, int iSlot)
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (s_iWW2RaidTotalsTurn != iTurn)
	{
		ww2FlushAirRaidTotals(); // a turn that CvGame::doTurn did not close (first call after a load)
		for (int iP = 0; iP < MAX_PLAYERS; iP++)
		{
			for (int iS = 0; iS < 8; iS++)
			{
				s_aaiWW2RaidTotals[iP][iS] = 0;
			}
		}
		s_iWW2RaidTotalsTurn = iTurn;
	}
	if (ePlayer >= 0 && ePlayer < MAX_PLAYERS && iSlot >= 0 && iSlot < 8)
	{
		s_aaiWW2RaidTotals[ePlayer][iSlot]++;
	}
}

static void logWW2AirRaid(const CvUnit* pRaider, const CvPlot* pPlot, const char* szKind, const char* szResult, const CvUnit* pTarget, int iNewDamage)
{
	CvWString szRaider = pRaider->getName();
	CvWString szPlace = (pPlot->getPlotCity() != NULL) ? pPlot->getPlotCity()->getName() : CvWString(L"base");
	CvWString szTarget = (pTarget != NULL) ? pTarget->getName() : CvWString(L"none");
	const char* szOutcome = szResult;
	int iPercent = 0;
	if (pTarget != NULL)
	{
		int iMax = std::max(1, pTarget->maxHitPoints());
		iPercent = ((iNewDamage - pTarget->getDamage()) * 100) / iMax;
		if (iNewDamage >= pTarget->maxHitPoints())
		{
			szOutcome = (pTarget->getDomainType() == DOMAIN_SEA) ? "sunk" : "destroyed";
		}
		else if (iNewDamage > pTarget->getDamage())
		{
			szOutcome = "damaged";
		}
		else
		{
			szOutcome = "miss";
		}
	}
	CvString szLine;
	szLine.Format("turn %d player %d %s raid by %S from (%d,%d) on %S (%d,%d) owner %d: %s %S %d\n",
		GC.getGameINLINE().getGameTurn(), (int)pRaider->getOwnerINLINE(), szKind, szRaider.GetCString(),
		pRaider->getX_INLINE(), pRaider->getY_INLINE(), szPlace.GetCString(), pPlot->getX_INLINE(), pPlot->getY_INLINE(),
		(int)pPlot->getOwnerINLINE(), szOutcome, szTarget.GetCString(), iPercent);
	gDLL->logMsg("WW2_AirRaids.log", szLine);
	PlayerTypes eRaider = pRaider->getOwnerINLINE();
	ww2AirRaidCount(eRaider, 0);
	static const char* s_aszOutcome[6] = { "sunk", "destroyed", "damaged", "miss", "intercepted", "no target" };
	for (int iO = 0; iO < 6; iO++)
	{
		if (strcmp(szOutcome, s_aszOutcome[iO]) == 0)
		{
			ww2AirRaidCount(eRaider, iO + 1);
			break;
		}
	}
}
// Port Airbomb target weight (Tigranes): WW2_PORT_TARGET_BY_SIZE 0 gives every ship the same chance (DCM 2.6),
// 1 weights by strength, 2 (default) by strength squared, so battleships draw more bombs than cruisers.
static int getWW2PortTargetWeight(const CvUnit* pShip)
{
	int iStrength = std::max(1, pShip->baseCombatStr());
	// build 35 (Tigran, 27 Dec 2026: stations drawn by raids "as often as a destroyer"): a Naval Air Station (a ship with no
	// moves, strength 16) is a big target on its airfield. It now weighs as a destroyer (WW2_PORT_TARGET_NAS_STRENGTH, 30):
	// 900 in place of 256 with the default weighting. A full Pearl Harbor strike then sinks a station in about 14% of
	// games (was 3%); battleships sunk 1.73 -> 1.68 (estimate of the planning thread). Cost: one compare per ship.
	if (pShip->baseMoves() <= 0)
	{
		iStrength = std::max(iStrength, getWW2Define("WW2_PORT_TARGET_NAS_STRENGTH", 30));
	}
	switch (getWW2Define("WW2_PORT_TARGET_BY_SIZE", 2))
	{
	case 0:
		return 1;
	case 1:
		return iStrength;
	default:
		return iStrength * iStrength;
	}
}

// Fighters (Tigranes, build 11): a plane that can intercept is a fighter. Fighters strafe: they still damage
// ships (and can finish off a damaged one), but never get the lucky one-shot that sinks a ship outright.
static bool isWW2Fighter(const CvUnit* pUnit)
{
	return pUnit->getDomainType() == DOMAIN_AIR && GC.getUnitInfo(pUnit->getUnitType()).getInterceptionProbability() > 0;
}

// Experience for a plane that sinks a ship (stock air strikes and DCM bombing give none).
static void giveWW2SinkExperience(CvUnit* pPlane, const CvPlot* pPlot)
{
	int iXP = getWW2Define("WW2_SINK_SHIP_XP", 2);
	if (iXP > 0)
	{
		pPlane->changeExperience(iXP, GC.getDefineINT("MAX_EXPERIENCE_PER_COMBAT"), true, pPlot->getOwnerINLINE() == pPlane->getOwnerINLINE(), true);
	}
}
/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes): bombing rule helpers                    END                 */
/************************************************************************************************/

// Public Functions...


CvUnit::CvUnit()
{
	m_aiExtraDomainModifier = new int[NUM_DOMAIN_TYPES];

	m_pabHasPromotion = NULL;

	m_paiTerrainDoubleMoveCount = NULL;
	m_paiFeatureDoubleMoveCount = NULL;
	m_paiExtraTerrainAttackPercent = NULL;
	m_paiExtraTerrainDefensePercent = NULL;
	m_paiExtraFeatureAttackPercent = NULL;
	m_paiExtraFeatureDefensePercent = NULL;
	m_paiExtraUnitCombatModifier = NULL;

	CvDLLEntity::createUnitEntity(this);		// create and attach entity to unit

	reset(0, NO_UNIT, NO_PLAYER, true);
}


CvUnit::~CvUnit()
{
	if (!gDLL->GetDone() && GC.IsGraphicsInitialized())						// don't need to remove entity when the app is shutting down, or crash can occur
	{
		gDLL->getEntityIFace()->RemoveUnitFromBattle(this);
		CvDLLEntity::removeEntity();		// remove entity from engine
	}

	CvDLLEntity::destroyEntity();			// delete CvUnitEntity and detach from us

	uninit();

	SAFE_DELETE_ARRAY(m_aiExtraDomainModifier);
}

void CvUnit::reloadEntity()
{
	//destroy old entity
	if (!gDLL->GetDone() && GC.IsGraphicsInitialized())						// don't need to remove entity when the app is shutting down, or crash can occur
	{
		gDLL->getEntityIFace()->RemoveUnitFromBattle(this);
		CvDLLEntity::removeEntity();		// remove entity from engine
	}
	
	CvDLLEntity::destroyEntity();			// delete CvUnitEntity and detach from us

	//creat new one
	CvDLLEntity::createUnitEntity(this);		// create and attach entity to unit
	setupGraphical();
}


void CvUnit::init(int iID, UnitTypes eUnit, UnitAITypes eUnitAI, PlayerTypes eOwner, int iX, int iY, DirectionTypes eFacingDirection)
{
	CvWString szBuffer;
	int iUnitName;
	int iI, iJ;

	FAssert(NO_UNIT != eUnit);

	//--------------------------------
	// Init saved data
	reset(iID, eUnit, eOwner);

	if(eFacingDirection == NO_DIRECTION)
		m_eFacingDirection = DIRECTION_SOUTH;
	else
		m_eFacingDirection = eFacingDirection;

	//--------------------------------
	// Init containers

	//--------------------------------
	// Init pre-setup() data
	setXY(iX, iY, false, false);
	setWW2MacArthurSeen(this); // build 30: MacArthur's cached unit (no-op for any other unit)

	//--------------------------------
	// Init non-saved data
	setupGraphical();

	//--------------------------------
	// Init other game data
	plot()->updateCenterUnit();

	plot()->setFlagDirty(true);

	iUnitName = GC.getGameINLINE().getUnitCreatedCount(getUnitType());
	int iNumNames = m_pUnitInfo->getNumUnitNames();
	if (iUnitName < iNumNames)
	{
		int iOffset = GC.getGameINLINE().getSorenRandNum(iNumNames, "Unit name selection");

		for (iI = 0; iI < iNumNames; iI++)
		{
			int iIndex = (iI + iOffset) % iNumNames;
			CvWString szName = gDLL->getText(m_pUnitInfo->getUnitNames(iIndex));
			if (!GC.getGameINLINE().isGreatPersonBorn(szName))
			{
				setName(szName);
				GC.getGameINLINE().addGreatPersonBornName(szName);
				break;
			}
		}
	}

	setGameTurnCreated(GC.getGameINLINE().getGameTurn());

	GC.getGameINLINE().incrementUnitCreatedCount(getUnitType());

	GC.getGameINLINE().incrementUnitClassCreatedCount((UnitClassTypes)(m_pUnitInfo->getUnitClassType()));
	GET_TEAM(getTeam()).changeUnitClassCount(((UnitClassTypes)(m_pUnitInfo->getUnitClassType())), 1);
	GET_PLAYER(getOwnerINLINE()).changeUnitClassCount(((UnitClassTypes)(m_pUnitInfo->getUnitClassType())), 1);

	GET_PLAYER(getOwnerINLINE()).changeExtraUnitCost(m_pUnitInfo->getExtraCost());

	if (m_pUnitInfo->getNukeRange() != -1)
	{
		GET_PLAYER(getOwnerINLINE()).changeNumNukeUnits(1);
	}

	if (m_pUnitInfo->isMilitarySupport())
	{
		GET_PLAYER(getOwnerINLINE()).changeNumMilitaryUnits(1);
	}

	GET_PLAYER(getOwnerINLINE()).changeAssets(m_pUnitInfo->getAssetValue());

	GET_PLAYER(getOwnerINLINE()).changePower(m_pUnitInfo->getPowerValue());

	for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
	{
		if (m_pUnitInfo->getFreePromotions(iI))
		{
			setHasPromotion(((PromotionTypes)iI), true);
		}
	}
/************************************************************************************************/
/* DCM									   START												*/
/************************************************************************************************/
	setDCMBombAccuracy(GC.getUnitInfo(getUnitType()).getDCMBombAccuracy());  //Ninja2
/************************************************************************************************/
/* DCM									   END												*/
/************************************************************************************************/

	FAssertMsg((GC.getNumTraitInfos() > 0), "GC.getNumTraitInfos() is less than or equal to zero but is expected to be larger than zero in CvUnit::init");
	for (iI = 0; iI < GC.getNumTraitInfos(); iI++)
	{
		if (GET_PLAYER(getOwnerINLINE()).hasTrait((TraitTypes)iI))
		{
			for (iJ = 0; iJ < GC.getNumPromotionInfos(); iJ++)
			{
				// build 37: a trait that names ships gives them only the promotions ships can take (Aggressive: Drill I to ships,
				// Combat I to troops), see CvPlayer::isWW2TraitFreePromotion
				if (CvPlayer::isWW2TraitFreePromotion((TraitTypes)iI, (PromotionTypes)iJ, getUnitCombatType()))
				{
					setHasPromotion(((PromotionTypes)iJ), true);
				}
			}
		}
	}

	if (NO_UNITCOMBAT != getUnitCombatType())
	{
		for (iJ = 0; iJ < GC.getNumPromotionInfos(); iJ++)
		{
			if (GET_PLAYER(getOwnerINLINE()).isFreePromotion(getUnitCombatType(), (PromotionTypes)iJ))
			{
				setHasPromotion(((PromotionTypes)iJ), true);
			}
		}
	}

	if (NO_UNITCLASS != getUnitClassType())
	{
		for (iJ = 0; iJ < GC.getNumPromotionInfos(); iJ++)
		{
			if (GET_PLAYER(getOwnerINLINE()).isFreePromotion(getUnitClassType(), (PromotionTypes)iJ))
			{
				setHasPromotion(((PromotionTypes)iJ), true);
			}
		}
	}

	if (getDomainType() == DOMAIN_LAND)
	{
		if (baseCombatStr() > 0)
		{
			if ((GC.getGameINLINE().getBestLandUnit() == NO_UNIT) || (baseCombatStr() > GC.getGameINLINE().getBestLandUnitCombat()))
			{
				GC.getGameINLINE().setBestLandUnit(getUnitType());
			}
		} 
	}

	if (getOwnerINLINE() == GC.getGameINLINE().getActivePlayer())
	{
		gDLL->getInterfaceIFace()->setDirty(GameData_DIRTY_BIT, true);
	}

	// build 30 (Tigran, in game T22: "McArthur would argue he is a self made man ... come up with different notification
	// message"): MacArthur is a one-per-game unit, so the stock "<leader> has created <unit>!" line for world units fired
	// when Python placed him. He gets his own line instead (to every player and the replay); his later moves use setXY,
	// not init, so they never show a "created" line.
	if (getUnitType() == getWW2MacArthurType())
	{
		CvCity* pWW2City = plot()->getPlotCity();
		szBuffer = gDLL->getText("TXT_KEY_WW2_MACARTHUR_ARRIVES", (pWW2City != NULL) ? pWW2City->getNameKey() : L"the Philippines");
		for (iI = 0; iI < MAX_PLAYERS; iI++)
		{
			if (GET_PLAYER((PlayerTypes)iI).isAlive())
			{
				gDLL->getInterfaceIFace()->addMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDER_UNIT_BUILD", MESSAGE_TYPE_MAJOR_EVENT, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_UNIT_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
			}
		}
		GC.getGameINLINE().addReplayMessage(REPLAY_MESSAGE_MAJOR_EVENT, getOwnerINLINE(), szBuffer, getX_INLINE(), getY_INLINE(), (ColorTypes)GC.getInfoTypeForString("COLOR_UNIT_TEXT"));
	}
	else if (isWorldUnitClass((UnitClassTypes)(m_pUnitInfo->getUnitClassType())))
	{
		for (iI = 0; iI < MAX_PLAYERS; iI++)
		{
			if (GET_PLAYER((PlayerTypes)iI).isAlive())
			{
				if (GET_TEAM(getTeam()).isHasMet(GET_PLAYER((PlayerTypes)iI).getTeam()))
				{
					szBuffer = gDLL->getText("TXT_KEY_MISC_SOMEONE_CREATED_UNIT", GET_PLAYER(getOwnerINLINE()).getNameKey(), getWW2LogName().GetCString());
					gDLL->getInterfaceIFace()->addMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDER_UNIT_BUILD", MESSAGE_TYPE_MAJOR_EVENT, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_UNIT_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
				}
				else
				{
					szBuffer = gDLL->getText("TXT_KEY_MISC_UNKNOWN_CREATED_UNIT", getWW2LogName().GetCString());
					gDLL->getInterfaceIFace()->addMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDER_UNIT_BUILD", MESSAGE_TYPE_MAJOR_EVENT, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_UNIT_TEXT"));
				}
			}
		}

		szBuffer = gDLL->getText("TXT_KEY_MISC_SOMEONE_CREATED_UNIT", GET_PLAYER(getOwnerINLINE()).getNameKey(), getWW2LogName().GetCString());
		GC.getGameINLINE().addReplayMessage(REPLAY_MESSAGE_MAJOR_EVENT, getOwnerINLINE(), szBuffer, getX_INLINE(), getY_INLINE(), (ColorTypes)GC.getInfoTypeForString("COLOR_UNIT_TEXT"));
	}

	AI_init(eUnitAI);

	// build 30: WW2_Fukkaku.log
	if (isWW2FukkakuUnit(getUnitType()) && GC.getGameINLINE().isFinalInitialized())
	{
		logWW2Fukkaku(this, "appears (trained, drafted, upgraded or given)");
	}

	CvEventReporter::getInstance().unitCreated(this);
}


void CvUnit::uninit()
{
	SAFE_DELETE_ARRAY(m_pabHasPromotion);

	SAFE_DELETE_ARRAY(m_paiTerrainDoubleMoveCount);
	SAFE_DELETE_ARRAY(m_paiFeatureDoubleMoveCount);
	SAFE_DELETE_ARRAY(m_paiExtraTerrainAttackPercent);
	SAFE_DELETE_ARRAY(m_paiExtraTerrainDefensePercent);
	SAFE_DELETE_ARRAY(m_paiExtraFeatureAttackPercent);
	SAFE_DELETE_ARRAY(m_paiExtraFeatureDefensePercent);
	SAFE_DELETE_ARRAY(m_paiExtraUnitCombatModifier);
}


// FUNCTION: reset()
// Initializes data members that are serialized.
void CvUnit::reset(int iID, UnitTypes eUnit, PlayerTypes eOwner, bool bConstructorCall)
{
	int iI;

	//--------------------------------
	// Uninit class
	uninit();

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// Dale - RB: Field Bombard START
	m_iDCMBombRange = 0;
	m_iDCMBombAccuracy = 0;
	m_iWW2PlotTurn = 0; // WW2 build 30
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/

	m_iID = iID;
	m_iGroupID = FFreeList::INVALID_INDEX;
	m_iHotKeyNumber = -1;
	m_iX = INVALID_PLOT_COORD;
	m_iY = INVALID_PLOT_COORD;
	m_iLastMoveTurn = 0;
	m_iReconX = INVALID_PLOT_COORD;
	m_iReconY = INVALID_PLOT_COORD;
	m_iGameTurnCreated = 0;
	m_iDamage = 0;
	m_iMoves = 0;
	m_iExperience = 0;
	m_iLevel = 1;
	m_iCargo = 0;
	m_iAttackPlotX = INVALID_PLOT_COORD;
	m_iAttackPlotY = INVALID_PLOT_COORD;
	m_iCombatTimer = 0;
	m_iCombatFirstStrikes = 0;
	m_iFortifyTurns = 0;
	m_iBlitzCount = 0;
	m_iAmphibCount = 0;
	m_iRiverCount = 0;
	m_iEnemyRouteCount = 0;
	m_iAlwaysHealCount = 0;
	m_iHillsDoubleMoveCount = 0;
	m_iImmuneToFirstStrikesCount = 0;
	m_iExtraVisibilityRange = 0;
	m_iExtraMoves = 0;
	m_iExtraMoveDiscount = 0;
	m_iExtraAirRange = 0;
	m_iExtraIntercept = 0;
	m_iExtraEvasion = 0;
	m_iExtraFirstStrikes = 0;
	m_iExtraChanceFirstStrikes = 0;
	m_iExtraWithdrawal = 0;
	m_iExtraCollateralDamage = 0;
	m_iExtraBombardRate = 0;
	m_iExtraEnemyHeal = 0;
	m_iExtraNeutralHeal = 0;
	m_iExtraFriendlyHeal = 0;
	m_iSameTileHeal = 0;
	m_iAdjacentTileHeal = 0;
	m_iExtraCombatPercent = 0;
	m_iExtraCityAttackPercent = 0;
	m_iExtraCityDefensePercent = 0;
	m_iExtraHillsAttackPercent = 0;
	m_iExtraHillsDefensePercent = 0;
	m_iRevoltProtection = 0;
	m_iCollateralDamageProtection = 0;
	m_iPillageChange = 0;
	m_iUpgradeDiscount = 0;
	m_iExperiencePercent = 0;
	m_iKamikazePercent = 0;
	m_eFacingDirection = DIRECTION_SOUTH;
	m_iImmobileTimer = 0;

	m_bMadeAttack = false;
	m_bMadeInterception = false;
	m_bPromotionReady = false;
	m_bDeathDelay = false;
	m_bCombatFocus = false;
	m_bInfoBarDirty = false;
	m_bBlockading = false;
	m_bAirCombat = false;

	m_eOwner = eOwner;
	m_eCapturingPlayer = NO_PLAYER;
	m_eUnitType = eUnit;
	m_pUnitInfo = (NO_UNIT != m_eUnitType) ? &GC.getUnitInfo(m_eUnitType) : NULL;
	m_iBaseCombat = (NO_UNIT != m_eUnitType) ? m_pUnitInfo->getCombat() : 0;
	m_eLeaderUnitType = NO_UNIT;
	m_iCargoCapacity = (NO_UNIT != m_eUnitType) ? m_pUnitInfo->getCargoSpace() : 0;

	m_combatUnit.reset();
	m_transportUnit.reset();

	for (iI = 0; iI < NUM_DOMAIN_TYPES; iI++)
	{
		m_aiExtraDomainModifier[iI] = 0;
	}

	m_szName.clear();
	m_szScriptData ="";

	if (!bConstructorCall)
	{
		FAssertMsg((0 < GC.getNumPromotionInfos()), "GC.getNumPromotionInfos() is not greater than zero but an array is being allocated in CvUnit::reset");
		m_pabHasPromotion = new bool[GC.getNumPromotionInfos()];
		for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
		{
			m_pabHasPromotion[iI] = false;
		}

		FAssertMsg((0 < GC.getNumTerrainInfos()), "GC.getNumTerrainInfos() is not greater than zero but a float array is being allocated in CvUnit::reset");
		m_paiTerrainDoubleMoveCount = new int[GC.getNumTerrainInfos()];
		m_paiExtraTerrainAttackPercent = new int[GC.getNumTerrainInfos()];
		m_paiExtraTerrainDefensePercent = new int[GC.getNumTerrainInfos()];
		for (iI = 0; iI < GC.getNumTerrainInfos(); iI++)
		{
			m_paiTerrainDoubleMoveCount[iI] = 0;
			m_paiExtraTerrainAttackPercent[iI] = 0;
			m_paiExtraTerrainDefensePercent[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumFeatureInfos()), "GC.getNumFeatureInfos() is not greater than zero but a float array is being allocated in CvUnit::reset");
		m_paiFeatureDoubleMoveCount = new int[GC.getNumFeatureInfos()];
		m_paiExtraFeatureDefensePercent = new int[GC.getNumFeatureInfos()];
		m_paiExtraFeatureAttackPercent = new int[GC.getNumFeatureInfos()];
		for (iI = 0; iI < GC.getNumFeatureInfos(); iI++)
		{
			m_paiFeatureDoubleMoveCount[iI] = 0;
			m_paiExtraFeatureAttackPercent[iI] = 0;
			m_paiExtraFeatureDefensePercent[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumUnitCombatInfos()), "GC.getNumUnitCombatInfos() is not greater than zero but an array is being allocated in CvUnit::reset");
		m_paiExtraUnitCombatModifier = new int[GC.getNumUnitCombatInfos()];
		for (iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
		{
			m_paiExtraUnitCombatModifier[iI] = 0;
		}

		AI_reset();
	}
}


//////////////////////////////////////
// graphical only setup
//////////////////////////////////////
void CvUnit::setupGraphical()
{
	if (!GC.IsGraphicsInitialized())
	{
		return;
	}

	CvDLLEntity::setup();

	if (getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
	{
		airCircle(true);
	}
}


void CvUnit::convert(CvUnit* pUnit)
{
	CvPlot* pPlot = plot();

	for (int iI = 0; iI < GC.getNumPromotionInfos(); iI++)
	{
		setHasPromotion(((PromotionTypes)iI), (pUnit->isHasPromotion((PromotionTypes)iI) || m_pUnitInfo->getFreePromotions(iI)));
	}

	setGameTurnCreated(pUnit->getGameTurnCreated());
	setDamage(pUnit->getDamage());
	setMoves(pUnit->getMoves());

	setLevel(pUnit->getLevel());
	int iOldModifier = std::max(1, 100 + GET_PLAYER(pUnit->getOwnerINLINE()).getLevelExperienceModifier());
	int iOurModifier = std::max(1, 100 + GET_PLAYER(getOwnerINLINE()).getLevelExperienceModifier());
	setExperience(std::max(0, (pUnit->getExperience() * iOurModifier) / iOldModifier));

	setName(pUnit->getNameNoDesc());
	setLeaderUnitType(pUnit->getLeaderUnitType());
	if (isWW2YamamotoShip(pUnit)) // build 32: Yamamoto stays aboard his flagship when she is given away
	{
		setScriptData(pUnit->getScriptData());
		pUnit->setScriptData("");
	}

	CvUnit* pTransportUnit = pUnit->getTransportUnit();
	if (pTransportUnit != NULL)
	{
		pUnit->setTransportUnit(NULL);
		setTransportUnit(pTransportUnit);
	}

	std::vector<CvUnit*> aCargoUnits;
	pUnit->getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		aCargoUnits[i]->setTransportUnit(this);
	}

	noteWW2PlagueUnitConverted(pUnit, this); // WW2 build 30: an upgraded Yozakura or I-400 is still THAT unit for PX Sakusen

	if (isWW2WorkerUnit(pUnit)) // build 32: WW2_Workers.log, not a loss
	{
		noteWW2WorkerReason(pUnit, WW2_WORKER_LOST, "");
	}
	pUnit->kill(true);
}


void CvUnit::kill(bool bDelay, PlayerTypes ePlayer)
{
	PROFILE_FUNC();

	// build 30: MacArthur killed on land moves to Brisbane (or the capital) instead; at sea he dies (see CvGameCoreUtils)
	if (getUnitType() == getWW2MacArthurType() && doWW2MacArthurSurvive(this, ePlayer))
	{
		return;
	}
	
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pTransportUnit;
	CvUnit* pLoopUnit;
	CvPlot* pPlot;
	CvWString szBuffer;
	PlayerTypes eOwner;
	PlayerTypes eCapturingPlayer;
	UnitTypes eCaptureUnitType;

	pPlot = plot();
	FAssertMsg(pPlot != NULL, "Plot is not assigned a valid value");

	static std::vector<IDInfo> oldUnits;
	oldUnits.clear();
	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		oldUnits.push_back(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
	}

	for (uint i = 0; i < oldUnits.size(); i++)
	{
		pLoopUnit = ::getUnit(oldUnits[i]);
		
		if (pLoopUnit != NULL)
		{
			if (pLoopUnit->getTransportUnit() == this)
			{
				//save old units because kill will clear the static list
				std::vector<IDInfo> tempUnits = oldUnits;

				if (pPlot->isValidDomainForLocation(*pLoopUnit))
				{
					pLoopUnit->setCapturingPlayer(NO_PLAYER);
				}
				
				pLoopUnit->kill(false, ePlayer);

				oldUnits = tempUnits;
			}
		}
	}

	if (ePlayer != NO_PLAYER)
	{
		if (isWW2FukkakuUnit(getUnitType())) // build 30: WW2_Fukkaku.log
		{
			logWW2Fukkaku(this, CvString::format("killed by player %d%s, health %d of %d", (int)ePlayer, isCargo() ? " (aboard a ship)" : "", currHitPoints(), maxHitPoints()).GetCString());
		}
		if (isWW2Raider(this)) // build 30: WW2_Raiders.log
		{
			logWW2Raider(this, CvString::format("lost: sunk by player %d%s", (int)ePlayer, plot()->isCity() ? " in port" : " at sea").GetCString());
		}
		CvEventReporter::getInstance().unitKilled(this, ePlayer);

		if (NO_UNIT != getLeaderUnitType() && !isWW2YamamotoShip(this)) // build 32: "Operation Vengeance" tells of him
		{
			for (int iI = 0; iI < MAX_PLAYERS; iI++)
			{
				if (GET_PLAYER((PlayerTypes)iI).isAlive())
				{
					szBuffer = gDLL->getText("TXT_KEY_MISC_GENERAL_KILLED", getWW2LogName().GetCString());
					gDLL->getInterfaceIFace()->addMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_MAJOR_EVENT);
				}
			}
		}
	}

	if (bDelay && isWW2WorkerUnit(this)) // build 32: WW2_Workers.log
	{
		if (ePlayer != NO_PLAYER)
		{
			noteWW2WorkerReason(this, WW2_WORKER_KILLED, "by " + getWW2WorkerPlayer(ePlayer));
		}
	}

	if (bDelay)
	{
		startDelayedDeath();
		return;
	}

	if (isMadeAttack() && nukeRange() != -1)
	{
		CvPlot* pTarget = getAttackPlot();
		if (pTarget)
		{
			pTarget->nukeExplosion(nukeRange(), this);
			setAttackPlot(NULL, false);
		}
	}

	finishMoves();

	if (IsSelected())
	{
		if (gDLL->getInterfaceIFace()->getLengthSelectionList() == 1)
		{
			if (!(gDLL->getInterfaceIFace()->isFocused()) && !(gDLL->getInterfaceIFace()->isCitySelection()) && !(gDLL->getInterfaceIFace()->isDiploOrPopupWaiting()))
			{
				GC.getGameINLINE().updateSelectionList();
			}

			if (IsSelected())
			{
				gDLL->getInterfaceIFace()->setCycleSelectionCounter(1);
			}
			else
			{
				gDLL->getInterfaceIFace()->setDirty(SelectionCamera_DIRTY_BIT, true);
			}
		}
	}

	gDLL->getInterfaceIFace()->removeFromSelectionList(this);

	// XXX this is NOT a hack, without it, the game crashes.
	gDLL->getEntityIFace()->RemoveUnitFromBattle(this);

	FAssertMsg(!isCombat(), "isCombat did not return false as expected");

	pTransportUnit = getTransportUnit();

	if (pTransportUnit != NULL)
	{
		setTransportUnit(NULL);
	}

	setReconPlot(NULL);
	setBlockading(false);

	FAssertMsg(getAttackPlot() == NULL, "The current unit instance's attack plot is expected to be NULL");
	FAssertMsg(getCombatUnit() == NULL, "The current unit instance's combat unit is expected to be NULL");

	GET_TEAM(getTeam()).changeUnitClassCount((UnitClassTypes)m_pUnitInfo->getUnitClassType(), -1);
	GET_PLAYER(getOwnerINLINE()).changeUnitClassCount((UnitClassTypes)m_pUnitInfo->getUnitClassType(), -1);

	GET_PLAYER(getOwnerINLINE()).changeExtraUnitCost(-(m_pUnitInfo->getExtraCost()));

	if (m_pUnitInfo->getNukeRange() != -1)
	{
		GET_PLAYER(getOwnerINLINE()).changeNumNukeUnits(-1);
	}

	if (m_pUnitInfo->isMilitarySupport())
	{
		GET_PLAYER(getOwnerINLINE()).changeNumMilitaryUnits(-1);
	}

	GET_PLAYER(getOwnerINLINE()).changeAssets(-(m_pUnitInfo->getAssetValue()));

	GET_PLAYER(getOwnerINLINE()).changePower(-(m_pUnitInfo->getPowerValue()));

	GET_PLAYER(getOwnerINLINE()).AI_changeNumAIUnits(AI_getUnitAIType(), -1);

	eOwner = getOwnerINLINE();
	eCapturingPlayer = getCapturingPlayer();
	eCaptureUnitType = ((eCapturingPlayer != NO_PLAYER) ? getCaptureUnitType(GET_PLAYER(eCapturingPlayer).getCivilizationType()) : NO_UNIT);

	// build 36 (Tigran, 29 Dec 2026): prisoners freed in the field become a Laborer called Repats; known before the unit is gone
	bool bWW2Repats = (eCaptureUnitType != NO_UNIT && getUnitType() == (UnitTypes)GC.getInfoTypeForString("UNIT_POW", true) && eCaptureUnitType != getUnitType());

	// build 32: WW2_Workers.log; what is needed is kept here, because the unit is gone when the line is written
	bool bWW2Worker = isWW2WorkerUnit(this);
	bool bWW2Taken = false;
	int iWW2Kind = WW2_WORKER_LOST;
	CvString szWW2Unit;
	CvString szWW2Reason = "no killer (disbanded, or its nation gone)";
	if (bWW2Worker)
	{
		szWW2Unit.Format("%s \"%S\" at %d,%d", m_pUnitInfo->getType(), getName().GetCString(), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		if (ePlayer != NO_PLAYER)
		{
			iWW2Kind = WW2_WORKER_KILLED;
			szWW2Reason = "by " + getWW2WorkerPlayer(ePlayer);
		}
		std::map<std::pair<int, int>, std::pair<int, CvString> >::iterator itWW2 = s_mapWW2WorkerReason.find(std::make_pair((int)eOwner, getID()));
		if (itWW2 != s_mapWW2WorkerReason.end())
		{
			iWW2Kind = itWW2->second.first;
			szWW2Reason = itWW2->second.second;
			s_mapWW2WorkerReason.erase(itWW2);
			bWW2Worker = !szWW2Reason.empty();
		}
	}

	setXY(INVALID_PLOT_COORD, INVALID_PLOT_COORD, true);

	joinGroup(NULL, false, false);

	CvEventReporter::getInstance().unitLost(this);

	GET_PLAYER(getOwnerINLINE()).deleteUnit(getID());

	if ((eCapturingPlayer != NO_PLAYER) && (eCaptureUnitType != NO_UNIT) && !(GET_PLAYER(eCapturingPlayer).isBarbarian()))
	{
		if (bWW2Worker) // build 32: WW2_Workers.log, until the captor is seen to keep it
		{
			iWW2Kind = WW2_WORKER_DISBANDED;
			szWW2Reason = "by " + getWW2WorkerPlayer(eCapturingPlayer);
		}
		// build 36 (Tigran, 30 Dec 2026: "yes keep them always they will help to rebuild worn torn land"): a computer nation
		// always keeps a freed Allied POW, also with an enemy near or far from its own land
		if (bWW2Repats || GET_PLAYER(eCapturingPlayer).isHuman() || GET_PLAYER(eCapturingPlayer).AI_captureUnit(eCaptureUnitType, pPlot) || 0 == GC.getDefineINT("AI_CAN_DISBAND_UNITS"))
		{
			CvUnit* pkCapturedUnit = GET_PLAYER(eCapturingPlayer).initUnit(eCaptureUnitType, pPlot->getX_INLINE(), pPlot->getY_INLINE());

			if (pkCapturedUnit != NULL)
			{
				if (bWW2Repats)
				{
					pkCapturedUnit->setName(gDLL->getText("TXT_KEY_WW2_REPATS"));
				}

				szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_CAPTURED_UNIT", GC.getUnitInfo(eCaptureUnitType).getTextKeyWide());
				gDLL->getInterfaceIFace()->addMessage(eCapturingPlayer, true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_UNITCAPTURE", MESSAGE_TYPE_INFO, pkCapturedUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

				// Add a captured mission
				CvMissionDefinition kMission;
				kMission.setMissionTime(GC.getMissionInfo(MISSION_CAPTURED).getTime() * gDLL->getSecsPerTurn());
				kMission.setUnit(BATTLE_UNIT_ATTACKER, pkCapturedUnit);
				kMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
				kMission.setPlot(pPlot);
				kMission.setMissionType(MISSION_CAPTURED);
				gDLL->getEntityIFace()->AddMission(&kMission);

				pkCapturedUnit->finishMoves();
				bWW2Taken = true;

				if (!GET_PLAYER(eCapturingPlayer).isHuman())
				{
					CvPlot* pPlot = pkCapturedUnit->plot();
					if (pPlot && !pPlot->isCity(false))
					{
						if (!bWW2Repats && GET_PLAYER(eCapturingPlayer).AI_getPlotDanger(pPlot) && GC.getDefineINT("AI_CAN_DISBAND_UNITS"))
						{
							if (isWW2WorkerUnit(pkCapturedUnit)) // the line below tells it
							{
								noteWW2WorkerReason(pkCapturedUnit, WW2_WORKER_LOST, "");
							}
							bWW2Taken = false;
							pkCapturedUnit->kill(false);
						}
					}
				}
			}
		}
	}

	if (bWW2Worker) // build 32: WW2_Workers.log. No member of this unit may be used here, it is already deleted
	{
		if (bWW2Taken)
		{
			iWW2Kind = WW2_WORKER_CAPTURED;
			szWW2Reason += CvString(", now ") + GC.getUnitInfo(eCaptureUnitType).getType();
		}
		logWW2WorkerLoss(eOwner, (iWW2Kind == WW2_WORKER_CAPTURED) ? eCapturingPlayer : NO_PLAYER, iWW2Kind, szWW2Unit, szWW2Reason);
	}
}


void CvUnit::NotifyEntity(MissionTypes eMission)
{
	gDLL->getEntityIFace()->NotifyEntity(getUnitEntity(), eMission);
}


void CvUnit::doTurn()
{
	PROFILE("CvUnit::doTurn()")

	FAssertMsg(!isDead(), "isDead did not return false as expected");
	FAssertMsg(getGroup() != NULL, "getGroup() is not expected to be equal with NULL");

	testPromotionReady();

	if (isBlockading())
	{
		collectBlockadeGold();
	}

	if (isSpy() && isIntruding() && !isCargo())
	{
		TeamTypes eTeam = plot()->getTeam();
		if (NO_TEAM != eTeam)
		{
			if (GET_TEAM(getTeam()).isOpenBorders(eTeam))
			{
				testSpyIntercepted(plot()->getOwnerINLINE(), GC.getDefineINT("ESPIONAGE_SPY_NO_INTRUDE_INTERCEPT_MOD"));
			}
			else
			{
				testSpyIntercepted(plot()->getOwnerINLINE(), GC.getDefineINT("ESPIONAGE_SPY_INTERCEPT_MOD"));
			}
		}
	}

	// WWII in the Pacific+ (Tigranes, build 32): Tigran, 23 Dec 2026: "Do the planes get sick if based in jungle forts? See
	// that they do at the same rate". Planes have an air strength instead of a combat strength, so the stock test skipped
	// them. A plane aboard a carrier is on water and stays healthy.
	if (baseCombatStr() > 0 || (getDomainType() == DOMAIN_AIR && airBaseCombatStr() > 0))
	{
		FeatureTypes eFeature = plot()->getFeatureType();
		if (NO_FEATURE != eFeature)
		{
			if (0 != GC.getFeatureInfo(eFeature).getTurnDamage())
			{
				changeDamage(GC.getFeatureInfo(eFeature).getTurnDamage(), NO_PLAYER);
			}
		}
	}

	// WWII in the Pacific+ (Tigranes, build 35): cargo damage leak for planes (see isWW2LeakCargo). A plane aboard a carrier that
	// is healthier than the carrier, for example one healed in port before she sailed, drops to her level at the turn's start
	// once she is at sea. Cost: two compares for a unit that is not a plane on a ship.
	if (getDomainType() == DOMAIN_AIR && getTransportUnit() != NULL && getTransportUnit()->getDamage() > 0)
	{
		setDamage(getDamage(), NO_PLAYER);
	}

	// WWII in the Pacific+ (Tigranes, build 36; Tigran, 29 Dec 2026: "why not a single American plane has free firebombing?"): an
	// American B-29 that starts its turn in a city of its own team with a Laboratory gets Firebombing, wherever it was made or
	// upgraded. Cost: one compare for a unit that is not a plane, a city and a building lookup for a plane.
	if (getDomainType() == DOMAIN_AIR)
	{
		const CvCity* pWW2LabCity = plot()->getPlotCity();
		if (pWW2LabCity != NULL && pWW2LabCity->getTeam() == getTeam())
		{
			pWW2LabCity->grantWW2LaboratoryPromotions(this, false);
		}
	}

	// WWII in the Pacific+ (Tigranes, build 32): radiation. Every unit with strength in a city with fallout, planes and
	// ships in port included and of any nation, loses WW2_RADIATION_DAMAGE percent of full health each turn and can die
	// of it. It does not heal there (healRate). Unarmed workers have no health to lose and can clear the fallout.
	if (plot()->getWW2Radiation() > 0 && !isDelayedDeath() && (canFight() || airBaseCombatStr() > 0))
	{
		int iRadiation = (maxHitPoints() * std::max(0, getWW2Define("WW2_RADIATION_DAMAGE", 10))) / 100;
		if (iRadiation > 0)
		{
			if (getDamage() + iRadiation >= maxHitPoints())
			{
				CvWString szWW2Message = gDLL->getText("TXT_KEY_WW2_RADIATION_DEATH", getWW2LogName().GetCString(), plot()->getPlotCity()->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szWW2Message, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
			}
			changeDamage(iRadiation, NO_PLAYER);
		}
	}

	// WWII in the Pacific+ (Tigranes, build 14): a ship starting its turn in an enemy minefield is hit again
	// (applied after all units have done their turn, in CvPlayer::doTurnUnits)
	noteWW2MineStrike(this);

	if (hasMoved())
	{
		if (isAlwaysHeal())
		{
			doHeal();
		}
	}
	else
	{
		if (isHurt())
		{
			doHeal();
		}

		if (!isCargo())
		{
			changeFortifyTurns(1);
		}
	}

	changeImmobileTimer(-1);

	setMadeAttack(false);
	setMadeInterception(false);

	setReconPlot(NULL);

	setMoves(0);
}


void CvUnit::updateAirStrike(CvPlot* pPlot, bool bQuick, bool bFinish)
{
	bool bVisible = false;

	if (!bFinish)
	{
		if (isFighting())
		{
			return;
		}

		if (!bQuick)
		{
			bVisible = isCombatVisible(NULL);
		}

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
		// Dale - NB: A-Bomb START
		if(canNuke(pPlot))
		{
			kill(true);
			return;
		}
		// Dale - NB: A-Bomb END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/

		if (!airStrike(pPlot))
		{
			return;
		}
		loseWW2Surprise(); // WW2 build 20: Surprise is for the first strike only

		if (bVisible)
		{
			CvAirMissionDefinition kAirMission;
			kAirMission.setMissionType(MISSION_AIRSTRIKE);
			kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
			kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
			kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
			kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
			kAirMission.setPlot(pPlot);
			setCombatTimer(GC.getMissionInfo(MISSION_AIRSTRIKE).getTime());
			GC.getGameINLINE().incrementTurnTimer(getCombatTimer());
			kAirMission.setMissionTime(getCombatTimer() * gDLL->getSecsPerTurn());

			if (pPlot->isActiveVisible(false))
			{
				gDLL->getEntityIFace()->AddMission(&kAirMission);
			}

			return;
		}
	}

	CvUnit *pDefender = getCombatUnit();
	if (pDefender != NULL)
	{
		pDefender->setCombatUnit(NULL);
	}
	setCombatUnit(NULL);
	setAttackPlot(NULL, false);

	getGroup()->clearMissionQueue();

	if (isSuicide() && !isDead())
	{
		kill(true);
	}
}

void CvUnit::resolveAirCombat(CvUnit* pInterceptor, CvPlot* pPlot, CvAirMissionDefinition& kBattle)
{
	CvWString szBuffer;

	int iTheirStrength = (DOMAIN_AIR == pInterceptor->getDomainType() ? pInterceptor->airCurrCombatStr(this) : pInterceptor->currCombatStr(NULL, NULL));
	int iOurStrength = (DOMAIN_AIR == getDomainType() ? airCurrCombatStr(pInterceptor) : currCombatStr(NULL, NULL));
	int iTotalStrength = iOurStrength + iTheirStrength;
	if (0 == iTotalStrength)
	{
		FAssert(false);
		return;
	}

	int iOurOdds = (100 * iOurStrength) / std::max(1, iTotalStrength);

	int iOurRoundDamage = (pInterceptor->currInterceptionProbability() * GC.getDefineINT("MAX_INTERCEPTION_DAMAGE")) / 100;
	int iTheirRoundDamage = (currInterceptionProbability() * GC.getDefineINT("MAX_INTERCEPTION_DAMAGE")) / 100;
	if (getDomainType() == DOMAIN_AIR)
	{
		iTheirRoundDamage = std::max(GC.getDefineINT("MIN_INTERCEPTION_DAMAGE"), iTheirRoundDamage);
	}

	int iTheirDamage = 0;
	int iOurDamage = 0;

	for (int iRound = 0; iRound < GC.getDefineINT("INTERCEPTION_MAX_ROUNDS"); ++iRound)
	{
		if (GC.getGameINLINE().getSorenRandNum(100, "Air combat") < iOurOdds)
		{
			if (DOMAIN_AIR == pInterceptor->getDomainType())
			{
				iTheirDamage += iTheirRoundDamage;
				pInterceptor->changeDamage(iTheirRoundDamage, getOwnerINLINE());
				if (pInterceptor->isDead())
				{
					break;
				}
			}
		}
		else
		{
			iOurDamage += iOurRoundDamage;
			changeDamage(iOurRoundDamage, pInterceptor->getOwnerINLINE());
			if (isDead())
			{
				break;
			}
		}
	}

	if (isDead())
	{
		if (iTheirRoundDamage > 0)
		{
			int iExperience = attackXPValue();
			iExperience = (iExperience * iOurStrength) / std::max(1, iTheirStrength);
			iExperience = range(iExperience, GC.getDefineINT("MIN_EXPERIENCE_PER_COMBAT"), GC.getDefineINT("MAX_EXPERIENCE_PER_COMBAT"));
			pInterceptor->changeExperience(iExperience, maxXPValue(), true, pPlot->getOwnerINLINE() == pInterceptor->getOwnerINLINE(), !isBarbarian());
		}
	}
	else if (pInterceptor->isDead())
	{
		int iExperience = pInterceptor->defenseXPValue();
		iExperience = (iExperience * iTheirStrength) / std::max(1, iOurStrength);
		iExperience = range(iExperience, GC.getDefineINT("MIN_EXPERIENCE_PER_COMBAT"), GC.getDefineINT("MAX_EXPERIENCE_PER_COMBAT"));
		changeExperience(iExperience, pInterceptor->maxXPValue(), true, pPlot->getOwnerINLINE() == getOwnerINLINE(), !pInterceptor->isBarbarian());
	}
	else if (iOurDamage > 0)
	{
		if (iTheirRoundDamage > 0)
		{
			pInterceptor->changeExperience(GC.getDefineINT("EXPERIENCE_FROM_WITHDRAWL"), maxXPValue(), true, pPlot->getOwnerINLINE() == pInterceptor->getOwnerINLINE(), !isBarbarian());
		}
	}
	else if (iTheirDamage > 0)
	{
		changeExperience(GC.getDefineINT("EXPERIENCE_FROM_WITHDRAWL"), pInterceptor->maxXPValue(), true, pPlot->getOwnerINLINE() == getOwnerINLINE(), !pInterceptor->isBarbarian());
	}

	kBattle.setDamage(BATTLE_UNIT_ATTACKER, iOurDamage);
	kBattle.setDamage(BATTLE_UNIT_DEFENDER, iTheirDamage);
}


void CvUnit::updateAirCombat(bool bQuick)
{
	CvUnit* pInterceptor = NULL;
	bool bFinish = false;

	FAssert(getDomainType() == DOMAIN_AIR || getDropRange() > 0);

	if (getCombatTimer() > 0)
	{
		changeCombatTimer(-1);

		if (getCombatTimer() > 0)
		{
			return;
		}
		else
		{
			bFinish = true;
		}
	}

	CvPlot* pPlot = getAttackPlot();
	if (pPlot == NULL)
	{
		return;
	}

	if (bFinish)
	{
		pInterceptor = getCombatUnit();
	}
	else
	{
		pInterceptor = bestInterceptor(pPlot);
	}


	if (pInterceptor == NULL)
	{
		setAttackPlot(NULL, false);
		setCombatUnit(NULL);

		getGroup()->clearMissionQueue();

		return;
	}

	//check if quick combat
	bool bVisible = false;
	if (!bQuick)
	{
		bVisible = isCombatVisible(pInterceptor);
	}

	//if not finished and not fighting yet, set up combat damage and mission
	if (!bFinish)
	{
		if (!isFighting())
		{
			if (plot()->isFighting() || pPlot->isFighting())
			{
				return;
			}

			setMadeAttack(true);

			setCombatUnit(pInterceptor, true);
			pInterceptor->setCombatUnit(this, false);
		}

		FAssertMsg(pInterceptor != NULL, "Defender is not assigned a valid value");

		FAssertMsg(plot()->isFighting(), "Current unit instance plot is not fighting as expected");
		FAssertMsg(pInterceptor->plot()->isFighting(), "pPlot is not fighting as expected");

		CvAirMissionDefinition kAirMission;
		if (DOMAIN_AIR != getDomainType())
		{
			kAirMission.setMissionType(MISSION_PARADROP);
		}
		else
		{
			kAirMission.setMissionType(MISSION_AIRSTRIKE);
		}
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, pInterceptor);

		resolveAirCombat(pInterceptor, pPlot, kAirMission);

		if (!bVisible)
		{
			bFinish = true;
		}
		else
		{
			kAirMission.setPlot(pPlot);
			kAirMission.setMissionTime(GC.getMissionInfo(MISSION_AIRSTRIKE).getTime() * gDLL->getSecsPerTurn());
			setCombatTimer(GC.getMissionInfo(MISSION_AIRSTRIKE).getTime());
			GC.getGameINLINE().incrementTurnTimer(getCombatTimer());

			if (pPlot->isActiveVisible(false))
			{
				gDLL->getEntityIFace()->AddMission(&kAirMission);
			}
		}

		changeMoves(GC.getMOVE_DENOMINATOR());
		if (DOMAIN_AIR != pInterceptor->getDomainType())
		{
			pInterceptor->setMadeInterception(true);
		}

		if (isDead())
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_SHOT_DOWN_ENEMY", pInterceptor->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(pInterceptor->getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pInterceptor->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_SHOT_DOWN", getWW2LogName().GetCString(), pInterceptor->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, pInterceptor->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
		else if (kAirMission.getDamage(BATTLE_UNIT_ATTACKER) > 0)
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_HURT_ENEMY_AIR", pInterceptor->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_ATTACKER)), getVisualCivAdjective(pInterceptor->getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pInterceptor->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIR_UNIT_HURT", getWW2LogName().GetCString(), pInterceptor->getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_ATTACKER)));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, pInterceptor->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}

		if (pInterceptor->isDead())
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_SHOT_DOWN_ENEMY", getWW2LogName().GetCString(), pInterceptor->getWW2LogName().GetCString(), pInterceptor->getVisualCivAdjective(getTeam()));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, pInterceptor->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_SHOT_DOWN", pInterceptor->getWW2LogName().GetCString(), getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pInterceptor->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
		else if (kAirMission.getDamage(BATTLE_UNIT_DEFENDER) > 0)
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_DAMAGED_ENEMY_AIR", getWW2LogName().GetCString(), pInterceptor->getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_DEFENDER)), pInterceptor->getVisualCivAdjective(getTeam()));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, pInterceptor->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_AIR_UNIT_DAMAGED", pInterceptor->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_DEFENDER)));
			gDLL->getInterfaceIFace()->addMessage(pInterceptor->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}

		if (0 == kAirMission.getDamage(BATTLE_UNIT_ATTACKER) + kAirMission.getDamage(BATTLE_UNIT_DEFENDER))
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ABORTED_ENEMY_AIR", pInterceptor->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pInterceptor->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, pInterceptor->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_AIR_UNIT_ABORTED", getWW2LogName().GetCString(), pInterceptor->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
	}

	if (bFinish)
	{
		setAttackPlot(NULL, false);
		setCombatUnit(NULL);
		pInterceptor->setCombatUnit(NULL);

		if (!isDead() && isSuicide())
		{
			kill(true);
		}
	}
}

void CvUnit::resolveCombat(CvUnit* pDefender, CvPlot* pPlot, CvBattleDefinition& kBattle)
{
	CombatDetails cdAttackerDetails;
	CombatDetails cdDefenderDetails;

	int iAttackerStrength = currCombatStr(NULL, NULL, &cdAttackerDetails);
	int iAttackerFirepower = currFirepower(NULL, NULL);
	int iDefenderStrength;
	int iAttackerDamage;
	int iDefenderDamage;
	int iDefenderOdds;

	// build 30: MacArthur's leap (no landing or river penalty) is paid with 1 of his moves after the fight
	CvUnit* pWW2MacArthur = getWW2MacArthurLeap(this, pPlot);

	// build 30: WW2_Fukkaku.log (odds worked out only when a Fukkaku Garrison defends)
	const bool bWW2FukkakuDefends = isWW2FukkakuUnit(pDefender->getUnitType());
	const int iWW2AttackerOdds = bWW2FukkakuDefends ? getCombatOdds(this, pDefender) : 0;
	const int iWW2HealthBefore = pDefender->currHitPoints();

	getDefenderCombatValues(*pDefender, pPlot, iAttackerStrength, iAttackerFirepower, iDefenderOdds, iDefenderStrength, iAttackerDamage, iDefenderDamage, &cdDefenderDetails);
	// WWII in the Pacific+ (Tigranes, build 36): a midget against a destroyer is settled by one roll, whatever the
	// health of either: the destroyer wins every round, or (1 time in 100) the midget does.
	const int iWW2MidgetWinPercent = getWW2MidgetWinPercentVs(pDefender);
	if (iWW2MidgetWinPercent >= 0)
	{
		const bool bWW2MidgetWins = (GC.getGameINLINE().getSorenRandNum(100, "WW2 midget against destroyer") < iWW2MidgetWinPercent);
		iDefenderOdds = bWW2MidgetWins ? 0 : GC.getDefineINT("COMBAT_DIE_SIDES");
	}
	int iAttackerKillOdds = iDefenderOdds * (100 - withdrawalProbability()) / 100;

	if (isHuman() || pDefender->isHuman())
	{
		//Added ST
		CyArgsList pyArgsCD;
		pyArgsCD.add(gDLL->getPythonIFace()->makePythonObject(&cdAttackerDetails));
		pyArgsCD.add(gDLL->getPythonIFace()->makePythonObject(&cdDefenderDetails));
		pyArgsCD.add(getCombatOdds(this, pDefender));
		CvEventReporter::getInstance().genericEvent("combatLogCalc", pyArgsCD.makeFunctionArgs());
	}

	// WW2 build 28: a counter-battery fight is one gun against one gun, with no collateral damage; field
	// artillery does collateral damage only when it fires a range bombard
	if (!isWW2CounterBattery())
	{
		collateralCombat(pPlot, pDefender);
	}

	while (true)
	{
		if (GC.getGameINLINE().getSorenRandNum(GC.getDefineINT("COMBAT_DIE_SIDES"), "Combat") < iDefenderOdds)
		{
			if (getCombatFirstStrikes() == 0)
			{
				// build 36: a midget never withdraws
				if (!isWW2KoHyoteki() && getDamage() + iAttackerDamage >= maxHitPoints() && GC.getGameINLINE().getSorenRandNum(100, "Withdrawal") < withdrawalProbability())
				{
					flankingStrikeCombat(pPlot, iAttackerStrength, iAttackerFirepower, iAttackerKillOdds, iDefenderDamage, pDefender);

					changeExperience(GC.getDefineINT("EXPERIENCE_FROM_WITHDRAWL"), pDefender->maxXPValue(), true, pPlot->getOwnerINLINE() == getOwnerINLINE(), !pDefender->isBarbarian());
					break;
				}

				changeDamage(iAttackerDamage, pDefender->getOwnerINLINE());

				if (pDefender->getCombatFirstStrikes() > 0 && pDefender->isRanged())
				{
					kBattle.addFirstStrikes(BATTLE_UNIT_DEFENDER, 1);
					kBattle.addDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_RANGED, iAttackerDamage);
				}

				cdAttackerDetails.iCurrHitPoints = currHitPoints();

				if (isHuman() || pDefender->isHuman())
				{
					CyArgsList pyArgs;
					pyArgs.add(gDLL->getPythonIFace()->makePythonObject(&cdAttackerDetails));
					pyArgs.add(gDLL->getPythonIFace()->makePythonObject(&cdDefenderDetails));
					pyArgs.add(1);
					pyArgs.add(iAttackerDamage);
					CvEventReporter::getInstance().genericEvent("combatLogHit", pyArgs.makeFunctionArgs());
				}
			}
		}
		else
		{
			if (pDefender->getCombatFirstStrikes() == 0)
			{
				if (std::min(GC.getMAX_HIT_POINTS(), pDefender->getDamage() + iDefenderDamage) > ww2CombatLimitVs(pDefender))
				{
					changeExperience(GC.getDefineINT("EXPERIENCE_FROM_WITHDRAWL"), pDefender->maxXPValue(), true, pPlot->getOwnerINLINE() == getOwnerINLINE(), !pDefender->isBarbarian());
					int iWW2FinalDamage = ww2CombatLimitVs(pDefender);
					if (isWW2KoHyoteki())
					{
						// WWII in the Pacific+ (Tigranes, build 36): every midget that got through left its target at exactly
						// the combat limit (25% health). Its torpedoes now do WW2_MIDGET_HIT_DAMAGE_MIN to _MAX damage, rolled
						// for each attack and added to what the ship had before the fight, never past the limit.
						const int iWW2Min = std::max(0, getWW2Define("WW2_MIDGET_HIT_DAMAGE_MIN", 40));
						const int iWW2Max = std::max(iWW2Min, getWW2Define("WW2_MIDGET_HIT_DAMAGE_MAX", 75));
						const int iWW2DamageBefore = pDefender->maxHitPoints() - iWW2HealthBefore;
						iWW2FinalDamage = std::min(iWW2FinalDamage, iWW2DamageBefore + iWW2Min + GC.getGameINLINE().getSorenRandNum(iWW2Max - iWW2Min + 1, "WW2 midget torpedo hit"));
					}
					pDefender->setDamage(iWW2FinalDamage, getOwnerINLINE());
					break;
				}

				pDefender->changeDamage(iDefenderDamage, getOwnerINLINE());

				if (getCombatFirstStrikes() > 0 && isRanged())
				{
					kBattle.addFirstStrikes(BATTLE_UNIT_ATTACKER, 1);
					kBattle.addDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_RANGED, iDefenderDamage);
				}

				cdDefenderDetails.iCurrHitPoints=pDefender->currHitPoints();

				if (isHuman() || pDefender->isHuman())
				{
					CyArgsList pyArgs;
					pyArgs.add(gDLL->getPythonIFace()->makePythonObject(&cdAttackerDetails));
					pyArgs.add(gDLL->getPythonIFace()->makePythonObject(&cdDefenderDetails));
					pyArgs.add(0);
					pyArgs.add(iDefenderDamage);
					CvEventReporter::getInstance().genericEvent("combatLogHit", pyArgs.makeFunctionArgs());
				}
			}
		}

		if (getCombatFirstStrikes() > 0)
		{
			changeCombatFirstStrikes(-1);
		}

		if (pDefender->getCombatFirstStrikes() > 0)
		{
			pDefender->changeCombatFirstStrikes(-1);
		}

		if (isDead() || pDefender->isDead())
		{
			if (isDead())
			{
				// WWII in the Pacific+ (Tigranes, build 29): a Ko-hyoteki that is sunk has already fired its torpedoes:
				// the ship takes WW2_MIDGET_TORPEDO_DAMAGE more, never past the midget's combat limit against it (75
				// for a warship) and never sinking it here. The rounds of the fight, and so the odds, are unchanged.
				// Build 36: a destroyer sinks it before it can fire, so it takes nothing.
				if (isWW2KoHyoteki() && pDefender->getDomainType() == DOMAIN_SEA && iWW2MidgetWinPercent < 0)
				{
					int iWW2Cap = std::min(ww2CombatLimitVs(pDefender), GC.getMAX_HIT_POINTS() - 1);
					if (pDefender->getDamage() < iWW2Cap)
					{
						pDefender->setDamage(std::min(iWW2Cap, pDefender->getDamage() + std::max(0, getWW2Define("WW2_MIDGET_TORPEDO_DAMAGE", 25))), getOwnerINLINE());
					}
				}

				int iExperience = defenseXPValue();
				iExperience = ((iExperience * iAttackerStrength) / iDefenderStrength);
				iExperience = range(iExperience, GC.getDefineINT("MIN_EXPERIENCE_PER_COMBAT"), GC.getDefineINT("MAX_EXPERIENCE_PER_COMBAT"));
				pDefender->changeExperience(iExperience, maxXPValue(), true, pPlot->getOwnerINLINE() == pDefender->getOwnerINLINE(), !isBarbarian());
			}
			else
			{
				flankingStrikeCombat(pPlot, iAttackerStrength, iAttackerFirepower, iAttackerKillOdds, iDefenderDamage, pDefender);

				int iExperience = pDefender->attackXPValue();
				iExperience = ((iExperience * iDefenderStrength) / iAttackerStrength);
				iExperience = range(iExperience, GC.getDefineINT("MIN_EXPERIENCE_PER_COMBAT"), GC.getDefineINT("MAX_EXPERIENCE_PER_COMBAT"));
				changeExperience(iExperience, pDefender->maxXPValue(), true, pPlot->getOwnerINLINE() == getOwnerINLINE(), !pDefender->isBarbarian());
			}

			break;
		}
	}
	// build 36: WW2_Midget.log, how every midget attack ended
	if (isWW2KoHyoteki())
	{
		CvString szWW2Midget;
		szWW2Midget.Format("turn %d midget result: %S against %S of %S at %d,%d: ship health %d -> %d, %s\n", GC.getGameINLINE().getGameTurn(),
			getName().GetCString(), pDefender->getName().GetCString(), GET_PLAYER(pDefender->getOwnerINLINE()).getName(), pPlot->getX_INLINE(), pPlot->getY_INLINE(),
			iWW2HealthBefore, pDefender->currHitPoints(), isDead() ? "midget sunk in the attack" : (pDefender->isDead() ? "ship sunk" : "torpedoes hit"));
		gDLL->logMsg("WW2_Midget.log", szWW2Midget);
	}
	// build 30: WW2_Fukkaku.log, a Fukkaku Garrison defending (attacker, its win odds, result, health before and after)
	if (bWW2FukkakuDefends)
	{
		logWW2Fukkaku(pDefender, CvString::format("defends against player %d %S at (%d,%d): attacker win odds %d.%d pct, health %d -> %d of %d, %s",
			(int)getOwnerINLINE(), getName().GetCString(), getX_INLINE(), getY_INLINE(), iWW2AttackerOdds / 10, iWW2AttackerOdds % 10, iWW2HealthBefore,
			pDefender->currHitPoints(), pDefender->maxHitPoints(), pDefender->isDead() ? "Fukkaku killed" : (isDead() ? "attacker killed" : "attacker withdrew")).GetCString());
	}
	if (pWW2MacArthur != NULL)
	{
		pWW2MacArthur->changeMoves(GC.getMOVE_DENOMINATOR());
		logWW2MacArthur(CvString::format("leap: player %d %S attacks from (%d,%d)%s to (%d,%d) with no %s penalty, %s; MacArthur has %d of %d moves left",
			(int)getOwnerINLINE(), getName().GetCString(), getX_INLINE(), getY_INLINE(), plot()->isWater() ? " (from a ship)" : "", pPlot->getX_INLINE(), pPlot->getY_INLINE(),
			plot()->isWater() ? "landing" : "river", isDead() ? "attacker killed" : (pDefender->isDead() ? "defender killed" : "both live"),
			pWW2MacArthur->movesLeft() / GC.getMOVE_DENOMINATOR(), pWW2MacArthur->maxMoves() / GC.getMOVE_DENOMINATOR()));
	}
}


// WWII in the Pacific+ (Tigranes, build 37; Tigran, 2 Jan 2027: "Provide both China '45 Infantries with new ability -- they
// can now capture any defeated unit with 20% chance, this new unit is given just 10% health and sent to capital for
// re-education. Message should say something about "CPP/KMT forces defeated and absorbed..."). When a Chinese Infantry '45
// (UNIT_CHINESE_INFANTRY_3, the '45 infantry of both Nationalist and Communist China) wins a fight, attacking or
// defending, and the loser dies, then WW2_ABSORB_CHANCE (20) times out of 100 its owner gets a unit of the loser's class:
// its own nation's unit of that class (a Japanese Infantry '45 comes back as a Chinese Infantry '45, a tank as China's
// tank), in its capital, with WW2_ABSORB_HEALTH (10) percent health and no moves left. Nothing is absorbed when the loser
// is not a land unit, is a great person, spy, executive or American Caesar, when the winner's nation has no unit of that
// class, when that class is at its limit for the winner, or when the winner has no capital. One roll, made only after
// these checks. Both sides get a message; Logs/WW2_Absorb.log has one line each time. The computer needs nothing new.
// Cost: a few compares after a won fight; a unit is created only on a successful roll.
static void doWW2AbsorbDefeated(CvUnit* pWinner, CvUnit* pLoser)
{
	static int s_iAbsorber = -2;
	static int s_iPeople = -2;
	static int s_iKMT = -2;
	static int s_iCCP = -2;
	if (s_iAbsorber == -2)
	{
		s_iAbsorber = GC.getInfoTypeForString("UNIT_CHINESE_INFANTRY_3", true);
		s_iPeople = GC.getInfoTypeForString("SPECIALUNIT_PEOPLE", true);
		s_iKMT = GC.getInfoTypeForString("CIVILIZATION_CHINA", true);
		s_iCCP = GC.getInfoTypeForString("CIVILIZATION_COMMUNIST_CHINA", true);
	}
	if (pWinner == NULL || pLoser == NULL || s_iAbsorber < 0 || (int)pWinner->getUnitType() != s_iAbsorber || pWinner->isDead())
	{
		return;
	}
	if (pLoser->getDomainType() != DOMAIN_LAND || pLoser->getUnitType() == getWW2MacArthurType()
		|| (s_iPeople >= 0 && (int)pLoser->getSpecialUnitType() == s_iPeople) || pLoser->getUnitInfo().isHiddenNationality())
	{
		return;
	}
	PlayerTypes eWinner = pWinner->getOwnerINLINE();
	CvPlayer& kWinner = GET_PLAYER(eWinner);
	CvCity* pCapital = kWinner.getCapitalCity();
	if (pCapital == NULL)
	{
		return;
	}
	UnitClassTypes eClass = pLoser->getUnitClassType();
	UnitTypes eNew = (UnitTypes)GC.getCivilizationInfo(kWinner.getCivilizationType()).getCivilizationUnits(eClass);
	if (eNew == NO_UNIT || GC.getUnitInfo(eNew).getDomainType() != DOMAIN_LAND)
	{
		return;
	}
	if (GC.getGameINLINE().isUnitClassMaxedOut(eClass) || GET_TEAM(kWinner.getTeam()).isUnitClassMaxedOut(eClass) || kWinner.isUnitClassMaxedOut(eClass))
	{
		return;
	}
	if (!rollWW2Chance(getWW2Define("WW2_ABSORB_CHANCE", 20), "WW2 absorb defeated unit"))
	{
		return;
	}

	CvUnit* pNew = kWinner.initUnit(eNew, pCapital->getX_INLINE(), pCapital->getY_INLINE(), (UnitAITypes)GC.getUnitInfo(eNew).getDefaultUnitAIType());
	if (pNew == NULL)
	{
		return;
	}
	int iHealth = std::max(1, std::min(100, getWW2Define("WW2_ABSORB_HEALTH", 10)));
	pNew->setDamage(std::min(pNew->maxHitPoints() - 1, (pNew->maxHitPoints() * (100 - iHealth)) / 100));
	pNew->finishMoves();

	int iCiv = (int)kWinner.getCivilizationType();
	CvWString szSide;
	if (iCiv == s_iKMT)
	{
		szSide = gDLL->getText("TXT_KEY_WW2_B37_SIDE_KMT");
	}
	else if (iCiv == s_iCCP)
	{
		szSide = gDLL->getText("TXT_KEY_WW2_B37_SIDE_CCP");
	}
	else
	{
		szSide = kWinner.getCivilizationAdjective();
	}
	CvWString szLoserName = pLoser->getWW2LogName();
	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_B37_ABSORB_YOU", szSide.GetCString(), szLoserName.GetCString(), pCapital->getNameKey(), pNew->getName().GetCString());
	gDLL->getInterfaceIFace()->addMessage(eWinner, true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_UNIT_BUILD_UNIT", MESSAGE_TYPE_INFO, pNew->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCapital->getX_INLINE(), pCapital->getY_INLINE(), true, true);
	if (pLoser->getOwnerINLINE() != eWinner)
	{
		szBuffer = gDLL->getText("TXT_KEY_WW2_B37_ABSORB_THEM", szSide.GetCString(), szLoserName.GetCString(), pCapital->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(pLoser->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, NULL, MESSAGE_TYPE_INFO, pLoser->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pLoser->getX_INLINE(), pLoser->getY_INLINE());
	}

	CvWString szNewName = pNew->getName();
	CvString szLine;
	szLine.Format("turn %d: player %d absorbed %S of player %d at (%d,%d): %S in its capital (%d,%d)\n",
		GC.getGameINLINE().getGameTurn(), (int)eWinner, szLoserName.GetCString(), (int)pLoser->getOwnerINLINE(),
		pLoser->getX_INLINE(), pLoser->getY_INLINE(), szNewName.GetCString(), pCapital->getX_INLINE(), pCapital->getY_INLINE());
	gDLL->logMsg("WW2_Absorb.log", szLine);
}

void CvUnit::updateCombat(bool bQuick)
{
/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// Dale - SA: Stack Attack START
	//if (GC.isDCM_STACK_ATTACK())
	if (GC.getGameINLINE().isOption(GAMEOPTION_DCM_STACK_ATTACK))
	{
		updateStackCombat(bQuick);
		return;
	}
	// Dale - SA: Stack Attack END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/

	CvWString szBuffer;

	bool bFinish = false;
	bool bVisible = false;

	if (getCombatTimer() > 0)
	{
		changeCombatTimer(-1);

		if (getCombatTimer() > 0)
		{
			return;
		}
		else
		{
			bFinish = true;
		}
	}

	CvPlot* pPlot = getAttackPlot();

	if (pPlot == NULL)
	{
		return;
	}

	if (getDomainType() == DOMAIN_AIR)
	{
		updateAirStrike(pPlot, bQuick, bFinish);
		return;
	}

	CvUnit* pDefender = NULL;
	if (bFinish)
	{
		pDefender = getCombatUnit();
	}
	else
	{
		pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
	}

	if (pDefender == NULL)
	{
		setAttackPlot(NULL, false);
		setCombatUnit(NULL);

		// WWII in the Pacific+ (Tigranes, build 26 patch): a Ko-hyoteki whose ship target is gone stays where it is.
		// WW2 build 28: so does field artillery whose target gun is gone while other defenders remain.
		if (isWW2KoHyoteki() || (isWW2CounterBattery() && pPlot->getNumVisibleEnemyDefenders(this) > 0))
		{
			getGroup()->clearMissionQueue();
			return;
		}

		getGroup()->groupMove(pPlot, true, ((canAdvance(pPlot, 0)) ? this : NULL));

		getGroup()->clearMissionQueue();

		return;
	}

	//check if quick combat
	if (!bQuick)
	{
		bVisible = isCombatVisible(pDefender);
	}

	//FAssertMsg((pPlot == pDefender->plot()), "There is not expected to be a defender or the defender's plot is expected to be pPlot (the attack plot)");

	//if not finished and not fighting yet, set up combat damage and mission
	if (!bFinish)
	{
		if (!isFighting())
		{
			if (plot()->isFighting() || pPlot->isFighting())
			{
				return;
			}

			setMadeAttack(true);

			//rotate to face plot
			DirectionTypes newDirection = estimateDirection(this->plot(), pDefender->plot());
			if (newDirection != NO_DIRECTION)
			{
				setFacingDirection(newDirection);
			}

			//rotate enemy to face us
			newDirection = estimateDirection(pDefender->plot(), this->plot());
			if (newDirection != NO_DIRECTION)
			{
				pDefender->setFacingDirection(newDirection);
			}

			setCombatUnit(pDefender, true);
			pDefender->setCombatUnit(this, false);

			pDefender->getGroup()->clearMissionQueue();

			bool bFocused = (bVisible && isCombatFocus() && gDLL->getInterfaceIFace()->isCombatFocus());

			if (bFocused)
			{
				DirectionTypes directionType = directionXY(plot(), pPlot);
				//								N			NE				E				SE					S				SW					W				NW
				NiPoint2 directions[8] = {NiPoint2(0, 1), NiPoint2(1, 1), NiPoint2(1, 0), NiPoint2(1, -1), NiPoint2(0, -1), NiPoint2(-1, -1), NiPoint2(-1, 0), NiPoint2(-1, 1)};
				NiPoint3 attackDirection = NiPoint3(directions[directionType].x, directions[directionType].y, 0);
				float plotSize = GC.getPLOT_SIZE();
				NiPoint3 lookAtPoint(plot()->getPoint().x + plotSize / 2 * attackDirection.x, plot()->getPoint().y + plotSize / 2 * attackDirection.y, (plot()->getPoint().z + pPlot->getPoint().z) / 2);
				attackDirection.Unitize();
				gDLL->getInterfaceIFace()->lookAt(lookAtPoint, (((getOwnerINLINE() != GC.getGameINLINE().getActivePlayer()) || gDLL->getGraphicOption(GRAPHICOPTION_NO_COMBAT_ZOOM)) ? CAMERALOOKAT_BATTLE : CAMERALOOKAT_BATTLE_ZOOM_IN), attackDirection);
			}
			else
			{
				PlayerTypes eAttacker = getVisualOwner(pDefender->getTeam());
				CvWString szMessage;
				if (BARBARIAN_PLAYER != eAttacker)
				{
					szMessage = gDLL->getText("TXT_KEY_MISC_YOU_UNITS_UNDER_ATTACK", GET_PLAYER(getOwnerINLINE()).getNameKey());
				}
				else
				{
					szMessage = gDLL->getText("TXT_KEY_MISC_YOU_UNITS_UNDER_ATTACK_UNKNOWN");
				}

				gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szMessage, "AS2D_COMBAT", MESSAGE_TYPE_DISPLAY_ONLY, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true);
			}
		}

		FAssertMsg(pDefender != NULL, "Defender is not assigned a valid value");

		FAssertMsg(plot()->isFighting(), "Current unit instance plot is not fighting as expected");
		FAssertMsg(pPlot->isFighting(), "pPlot is not fighting as expected");

		// WWII in the Pacific+ (Tigranes, build 29): a ship in port cannot defend against land units, so it used to
		// 'surrender' here and die at once when a Ko-hyoteki picked it: no battle, so the combat limit never applied
		// (USS Maryland sunk at Pearl Harbor every game). The midget now fights it normally.
		if (!pDefender->canDefend() && !(isWW2KoHyoteki() && pDefender->getDomainType() == DOMAIN_SEA && pDefender->canFight()))
		{
			if (!bVisible)
			{
				bFinish = true;
			}
			else
			{
				CvMissionDefinition kMission;
				kMission.setMissionTime(getCombatTimer() * gDLL->getSecsPerTurn());
				kMission.setMissionType(MISSION_SURRENDER);
				kMission.setUnit(BATTLE_UNIT_ATTACKER, this);
				kMission.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
				kMission.setPlot(pPlot);
				gDLL->getEntityIFace()->AddMission(&kMission);

				// Surrender mission
				setCombatTimer(GC.getMissionInfo(MISSION_SURRENDER).getTime());

				GC.getGameINLINE().incrementTurnTimer(getCombatTimer());
			}

			// Kill them!
			pDefender->setDamage(GC.getMAX_HIT_POINTS());
		}
		else
		{
			CvBattleDefinition kBattle;
			kBattle.setUnit(BATTLE_UNIT_ATTACKER, this);
			kBattle.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
			kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_BEGIN, getDamage());
			kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_BEGIN, pDefender->getDamage());

			resolveCombat(pDefender, pPlot, kBattle);

			if (!bVisible)
			{
				bFinish = true;
			}
			else
			{
				kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_END, getDamage());
				kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_END, pDefender->getDamage());
				kBattle.setAdvanceSquare(canAdvance(pPlot, 1));

				if (isRanged() && pDefender->isRanged())
				{
					kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_END));
					kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_END));
				}
				else
				{
					kBattle.addDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_BEGIN));
					kBattle.addDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_BEGIN));
				}

				int iTurns = planBattle( kBattle);
				kBattle.setMissionTime(iTurns * gDLL->getSecsPerTurn());
				setCombatTimer(iTurns);

				GC.getGameINLINE().incrementTurnTimer(getCombatTimer());

				if (pPlot->isActiveVisible(false))
				{
					ExecuteMove(0.5f, true);
					gDLL->getEntityIFace()->AddMission(&kBattle);
				}
			}
		}
	}

	if (bFinish)
	{
		if (bVisible)
		{
			if (isCombatFocus() && gDLL->getInterfaceIFace()->isCombatFocus())
			{
				if (getOwnerINLINE() == GC.getGameINLINE().getActivePlayer())
				{
					gDLL->getInterfaceIFace()->releaseLockedCamera();
				}
			}
		}

		//end the combat mission if this code executes first
		gDLL->getEntityIFace()->RemoveUnitFromBattle(this);
		gDLL->getEntityIFace()->RemoveUnitFromBattle(pDefender);
		setAttackPlot(NULL, false);
		setCombatUnit(NULL);
		pDefender->setCombatUnit(NULL);
		NotifyEntity(MISSION_DAMAGE);
		pDefender->NotifyEntity(MISSION_DAMAGE);

		if (isDead())
		{
			logWW2RaiderWin(pDefender, this, false); // build 30: WW2_Raiders.log
			if (isBarbarian())
			{
				GET_PLAYER(pDefender->getOwnerINLINE()).changeWinsVsBarbs(1);
			}

			if (!m_pUnitInfo->isHiddenNationality() && !pDefender->getUnitInfo().isHiddenNationality())
			{
				GET_TEAM(getTeam()).changeWarWeariness(pDefender->getTeam(), *pPlot, GC.getDefineINT("WW_UNIT_KILLED_ATTACKING"));
				GET_TEAM(pDefender->getTeam()).changeWarWeariness(getTeam(), *pPlot, GC.getDefineINT("WW_KILLED_UNIT_DEFENDING"));
				GET_TEAM(pDefender->getTeam()).AI_changeWarSuccess(getTeam(), GC.getDefineINT("WAR_SUCCESS_DEFENDING"));
			}

			szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_DIED_ATTACKING", this), getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), getWW2SinkVerb(this).GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_KILLED_ENEMY_UNIT", this), pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(pDefender->getTeam()), getWW2SinkVerb(this).GetCString());
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			// report event to Python, along with some other key state
			CvEventReporter::getInstance().combatResult(pDefender, this);
			doWW2AbsorbDefeated(pDefender, this); // build 37: Chinese Infantry '45 may absorb the beaten attacker
		}
		else if (pDefender->isDead())
		{
			logWW2RaiderWin(this, pDefender, true); // build 30: WW2_Raiders.log
			if (pDefender->isBarbarian())
			{
				GET_PLAYER(getOwnerINLINE()).changeWinsVsBarbs(1);
			}

			if (!m_pUnitInfo->isHiddenNationality() && !pDefender->getUnitInfo().isHiddenNationality())
			{
				GET_TEAM(pDefender->getTeam()).changeWarWeariness(getTeam(), *pPlot, GC.getDefineINT("WW_UNIT_KILLED_DEFENDING"));
				GET_TEAM(getTeam()).changeWarWeariness(pDefender->getTeam(), *pPlot, GC.getDefineINT("WW_KILLED_UNIT_ATTACKING"));
				GET_TEAM(getTeam()).AI_changeWarSuccess(pDefender->getTeam(), GC.getDefineINT("WAR_SUCCESS_ATTACKING"));
			}

			szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_DESTROYED_ENEMY", pDefender), getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), getWW2SinkVerb(pDefender).GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			if (getVisualOwner(pDefender->getTeam()) != getOwnerINLINE())
			{
				szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED_UNKNOWN", pDefender), pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getWW2SinkVerb(pDefender).GetCString());
			}
			else
			{
				szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED", pDefender), pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(pDefender->getTeam()), getWW2SinkVerb(pDefender).GetCString());
			}
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer,GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			// report event to Python, along with some other key state
			CvEventReporter::getInstance().combatResult(this, pDefender);
			doWW2AbsorbDefeated(this, pDefender); // build 37: Chinese Infantry '45 may absorb the beaten defender

			bool bAdvance = false;

			if (isSuicide())
			{
				kill(true);

				pDefender->kill(false);
				pDefender = NULL;
			}
			else
			{
				bAdvance = canAdvance(pPlot, ((pDefender->canDefend()) ? 1 : 0));

				if (bAdvance)
				{
					if (!isNoCapture())
					{
						pDefender->setCapturingPlayer(getOwnerINLINE());
					}
				}


				pDefender->kill(false);
				pDefender = NULL;

				if (!bAdvance)
				{
					changeMoves(std::max(GC.getMOVE_DENOMINATOR(), pPlot->movementCost(this, plot())));
					checkRemoveSelectionAfterAttack();
				}
			}

			// WWII in the Pacific+ (Tigranes, build 26 patch): a Ko-hyoteki dies in its attack, win or lose, so it
			// never moves into the tile (a port with no land defenders left would otherwise be captured).
			if (!isWW2KoHyoteki() && pPlot->getNumVisibleEnemyDefenders(this) == 0)
			{
				getGroup()->groupMove(pPlot, true, ((bAdvance) ? this : NULL));
			}

			// This is is put before the plot advancement, the unit will always try to walk back
			// to the square that they came from, before advancing.
			getGroup()->clearMissionQueue();
		}
		else if (isWW2KoHyoteki())
		{
			// build 36: its torpedoes hit and the ship still floats; the midget is lost all the same
			loseWW2MidgetAfterHit(pDefender, pPlot);
			getGroup()->clearMissionQueue();
		}
		else
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_WITHDRAW", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_OUR_WITHDRAWL", MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_UNIT_WITHDRAW", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_THEIR_WITHDRAWL", MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			changeMoves(std::max(GC.getMOVE_DENOMINATOR(), pPlot->movementCost(this, plot())));
			checkRemoveSelectionAfterAttack();

			getGroup()->clearMissionQueue();
		}
	}
}

void CvUnit::checkRemoveSelectionAfterAttack()
{
	if (!canMove() || !isBlitz())
	{
		if (IsSelected())
		{
			if (gDLL->getInterfaceIFace()->getLengthSelectionList() > 1)
			{
				gDLL->getInterfaceIFace()->removeFromSelectionList(this);
			}
		}
	}
}


bool CvUnit::isActionRecommended(int iAction)
{
	CvCity* pWorkingCity;
	CvPlot* pPlot;
	ImprovementTypes eImprovement;
	ImprovementTypes eFinalImprovement;
	BuildTypes eBuild;
	RouteTypes eRoute;
	BonusTypes eBonus;
	int iIndex;

	if (getOwnerINLINE() != GC.getGameINLINE().getActivePlayer())
	{
		return false;
	}

	if (GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_NO_UNIT_RECOMMENDATIONS))
	{
		return false;
	}

	CyUnit* pyUnit = new CyUnit(this);
	CyArgsList argsList;
	argsList.add(gDLL->getPythonIFace()->makePythonObject(pyUnit));	// pass in unit class
	argsList.add(iAction);
	long lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "isActionRecommended", argsList.makeFunctionArgs(), &lResult);
	delete pyUnit;	// python fxn must not hold on to this pointer 
	if (lResult == 1)
	{
		return true;
	}

	pPlot = gDLL->getInterfaceIFace()->getGotoPlot();

	if (pPlot == NULL)
	{
		if (gDLL->shiftKey())
		{
			pPlot = getGroup()->lastMissionPlot();
		}
	}

	if (pPlot == NULL)
	{
		pPlot = plot();
	}

	if (GC.getActionInfo(iAction).getMissionType() == MISSION_FORTIFY)
	{
		if (pPlot->isCity(true, getTeam()))
		{
			if (canDefend(pPlot))
			{
				if (pPlot->getNumDefenders(getOwnerINLINE()) < ((atPlot(pPlot)) ? 2 : 1))
				{
					return true;
				}
			}
		}
	}

	if (GC.getActionInfo(iAction).getMissionType() == MISSION_HEAL)
	{
		if (isHurt())
		{
			if (!hasMoved())
			{
				if ((pPlot->getTeam() == getTeam()) || (healTurns(pPlot) < 4))
				{
					return true;
				}
			}
		}
	}

	if (GC.getActionInfo(iAction).getMissionType() == MISSION_FOUND)
	{
		if (canFound(pPlot))
		{
			if (pPlot->isBestAdjacentFound(getOwnerINLINE()))
			{
				return true;
			}
		}
	}

	if (GC.getActionInfo(iAction).getMissionType() == MISSION_BUILD)
	{
		if (pPlot->getOwnerINLINE() == getOwnerINLINE())
		{
			eBuild = ((BuildTypes)(GC.getActionInfo(iAction).getMissionData()));
			FAssert(eBuild != NO_BUILD);
			FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

			// WW2 build 32: never recommend a job that kills the worker (malaria)
			if (canBuild(pPlot, eBuild) && !pPlot->isWW2MalariaBuild(eBuild, getTeam()))
			{
				eImprovement = ((ImprovementTypes)(GC.getBuildInfo(eBuild).getImprovement()));
				eRoute = ((RouteTypes)(GC.getBuildInfo(eBuild).getRoute()));
				eBonus = pPlot->getBonusType(getTeam());
				pWorkingCity = pPlot->getWorkingCity();

				if (pPlot->getImprovementType() == NO_IMPROVEMENT)
				{
					if (pWorkingCity != NULL)
					{
						iIndex = pWorkingCity->getCityPlotIndex(pPlot);

						if (iIndex != -1)
						{
							if (pWorkingCity->AI_getBestBuild(iIndex) == eBuild)
							{
								return true;
							}
						}
					}

					if (eImprovement != NO_IMPROVEMENT)
					{
						if (eBonus != NO_BONUS)
						{
							if (GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eBonus))
							{
								return true;
							}
						}

						if (pPlot->getImprovementType() == NO_IMPROVEMENT)
						{
							if (!(pPlot->isIrrigated()) && pPlot->isIrrigationAvailable(true))
							{
								if (GC.getImprovementInfo(eImprovement).isCarriesIrrigation())
								{
									return true;
								}
							}

							if (pWorkingCity != NULL)
							{
								if (GC.getImprovementInfo(eImprovement).getYieldChange(YIELD_FOOD) > 0)
								{
									return true;
								}

								if (pPlot->isHills())
								{
									if (GC.getImprovementInfo(eImprovement).getYieldChange(YIELD_PRODUCTION) > 0)
									{
										return true;
									}
								}
								else
								{
									if (GC.getImprovementInfo(eImprovement).getYieldChange(YIELD_COMMERCE) > 0)
									{
										return true;
									}
								}
							}
						}
					}
				}

				if (eRoute != NO_ROUTE)
				{
					if (!(pPlot->isRoute()))
					{
						if (eBonus != NO_BONUS)
						{
							return true;
						}

						if (pWorkingCity != NULL)
						{
							if (pPlot->isRiver())
							{
								return true;
							}
						}
					}

					eFinalImprovement = eImprovement;

					if (eFinalImprovement == NO_IMPROVEMENT)
					{
						eFinalImprovement = pPlot->getImprovementType();
					}

					if (eFinalImprovement != NO_IMPROVEMENT)
					{
						if ((GC.getImprovementInfo(eFinalImprovement).getRouteYieldChanges(eRoute, YIELD_FOOD) > 0) ||
							(GC.getImprovementInfo(eFinalImprovement).getRouteYieldChanges(eRoute, YIELD_PRODUCTION) > 0) ||
							(GC.getImprovementInfo(eFinalImprovement).getRouteYieldChanges(eRoute, YIELD_COMMERCE) > 0))
						{
							return true;
						}
					}
				}
			}
		}
	}

	if (GC.getActionInfo(iAction).getCommandType() == COMMAND_PROMOTION)
	{
		return true;
	}

	return false;
}


bool CvUnit::isBetterDefenderThan(const CvUnit* pDefender, const CvUnit* pAttacker) const
{
	int iOurDefense;
	int iTheirDefense;

	if (pDefender == NULL)
	{
		return true;
	}

	TeamTypes eAttackerTeam = NO_TEAM;
	if (NULL != pAttacker)
	{
		eAttackerTeam = pAttacker->getTeam();
	}

	if (canCoexistWithEnemyUnit(eAttackerTeam))
	{
		return false;
	}

	if (!canDefend())
	{
		return false;
	}

	if (canDefend() && !(pDefender->canDefend()))
	{
		return true;
	}

	if (pAttacker)
	{
		if (isTargetOf(*pAttacker) && !pDefender->isTargetOf(*pAttacker))
		{
			return true;
		}

		if (!isTargetOf(*pAttacker) && pDefender->isTargetOf(*pAttacker))
		{
			return false;
		}

		if (pAttacker->canAttack(*pDefender) && !pAttacker->canAttack(*this))
		{
			return false;
		}

		if (pAttacker->canAttack(*this) && !pAttacker->canAttack(*pDefender))
		{
			return true;
		}
	}

	iOurDefense = currCombatStr(plot(), pAttacker);
	if (::isWorldUnitClass(getUnitClassType()))
	{
		iOurDefense /= 2;
	}

	if (NULL == pAttacker)
	{
		if (pDefender->collateralDamage() > 0)
		{
			iOurDefense *= (100 + pDefender->collateralDamage());
			iOurDefense /= 100;
		}

		if (pDefender->currInterceptionProbability() > 0)
		{
			iOurDefense *= (100 + pDefender->currInterceptionProbability());
			iOurDefense /= 100;
		}
	}
	else
	{
		if (!(pAttacker->immuneToFirstStrikes()))
		{
			iOurDefense *= ((((firstStrikes() * 2) + chanceFirstStrikes()) * ((GC.getDefineINT("COMBAT_DAMAGE") * 2) / 5)) + 100);
			iOurDefense /= 100;
		}

		if (immuneToFirstStrikes())
		{
			iOurDefense *= ((((pAttacker->firstStrikes() * 2) + pAttacker->chanceFirstStrikes()) * ((GC.getDefineINT("COMBAT_DAMAGE") * 2) / 5)) + 100);
			iOurDefense /= 100;
		}
	}

	int iAssetValue = std::max(1, getUnitInfo().getAssetValue());
	int iCargoAssetValue = 0;
	std::vector<CvUnit*> aCargoUnits;
	getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		iCargoAssetValue += aCargoUnits[i]->getUnitInfo().getAssetValue();
	}
	iOurDefense = iOurDefense * iAssetValue / std::max(1, iAssetValue + iCargoAssetValue);

	iTheirDefense = pDefender->currCombatStr(plot(), pAttacker);
	if (::isWorldUnitClass(pDefender->getUnitClassType()))
	{
		iTheirDefense /= 2;
	}

	if (NULL == pAttacker)
	{
		if (collateralDamage() > 0)
		{
			iTheirDefense *= (100 + collateralDamage());
			iTheirDefense /= 100;
		}

		if (currInterceptionProbability() > 0)
		{
			iTheirDefense *= (100 + currInterceptionProbability());
			iTheirDefense /= 100;
		}
	}
	else
	{
		if (!(pAttacker->immuneToFirstStrikes()))
		{
			iTheirDefense *= ((((pDefender->firstStrikes() * 2) + pDefender->chanceFirstStrikes()) * ((GC.getDefineINT("COMBAT_DAMAGE") * 2) / 5)) + 100);
			iTheirDefense /= 100;
		}

		if (pDefender->immuneToFirstStrikes())
		{
			iTheirDefense *= ((((pAttacker->firstStrikes() * 2) + pAttacker->chanceFirstStrikes()) * ((GC.getDefineINT("COMBAT_DAMAGE") * 2) / 5)) + 100);
			iTheirDefense /= 100;
		}
	}

	iAssetValue = std::max(1, pDefender->getUnitInfo().getAssetValue());
	iCargoAssetValue = 0;
	pDefender->getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		iCargoAssetValue += aCargoUnits[i]->getUnitInfo().getAssetValue();
	}
	iTheirDefense = iTheirDefense * iAssetValue / std::max(1, iAssetValue + iCargoAssetValue);

	if (iOurDefense == iTheirDefense)
	{
		if (NO_UNIT == getLeaderUnitType() && NO_UNIT != pDefender->getLeaderUnitType())
		{
			++iOurDefense;
		}
		else if (NO_UNIT != getLeaderUnitType() && NO_UNIT == pDefender->getLeaderUnitType())
		{
			++iTheirDefense;
		}
		else if (isBeforeUnitCycle(this, pDefender))
		{
			++iOurDefense;
		}
	}

	return (iOurDefense > iTheirDefense);
}


bool CvUnit::canDoCommand(CommandTypes eCommand, int iData1, int iData2, bool bTestVisible, bool bTestBusy)
{
	CvUnit* pUnit;

	if (bTestBusy && getGroup()->isBusy())
	{
		return false;
	}

	switch (eCommand)
	{
	case COMMAND_PROMOTION:
		if (canPromote((PromotionTypes)iData1, iData2))
		{
			return true;
		}
		break;

	case COMMAND_UPGRADE:
		if (canUpgrade(((UnitTypes)iData1), bTestVisible))
		{
			return true;
		}
		break;

	case COMMAND_AUTOMATE:
		if (canAutomate((AutomateTypes)iData1))
		{
			return true;
		}
		break;

	case COMMAND_WAKE:
		if (!isAutomated() && isWaiting())
		{
			return true;
		}
		break;

	case COMMAND_CANCEL:
	case COMMAND_CANCEL_ALL:
		if (!isAutomated() && (getGroup()->getLengthMissionQueue() > 0))
		{
			return true;
		}
		break;

	case COMMAND_STOP_AUTOMATION:
		if (isAutomated())
		{
			return true;
		}
		break;

	case COMMAND_DELETE:
		if (canScrap())
		{
			return true;
		}
		break;

	case COMMAND_GIFT:
		if (canGift(bTestVisible))
		{
			return true;
		}
		break;

	case COMMAND_LOAD:
		if (canLoad(plot()))
		{
			return true;
		}
		break;

	case COMMAND_LOAD_UNIT:
		pUnit = ::getUnit(IDInfo(((PlayerTypes)iData1), iData2));
		if (pUnit != NULL)
		{
			if (canLoadUnit(pUnit, plot()))
			{
				return true;
			}
		}
		break;

	case COMMAND_UNLOAD:
		if (canUnload())
		{
			return true;
		}
		break;

	case COMMAND_UNLOAD_ALL:
		if (canUnloadAll())
		{
			return true;
		}
		break;

	case COMMAND_HOTKEY:
		if (isGroupHead())
		{
			return true;
		}
		break;

	default:
		FAssert(false);
		break;
	}

	return false;
}


void CvUnit::doCommand(CommandTypes eCommand, int iData1, int iData2)
{
	CvUnit* pUnit;
	bool bCycle;

	bCycle = false;

	FAssert(getOwnerINLINE() != NO_PLAYER);

	if (canDoCommand(eCommand, iData1, iData2))
	{
		switch (eCommand)
		{
		case COMMAND_PROMOTION:
			promote((PromotionTypes)iData1, iData2);
			break;

		case COMMAND_UPGRADE:
			upgrade((UnitTypes)iData1);
			bCycle = true;
			break;

		case COMMAND_AUTOMATE:
			automate((AutomateTypes)iData1);
			bCycle = true;
			break;

		case COMMAND_WAKE:
			getGroup()->setActivityType(ACTIVITY_AWAKE);
			break;

		case COMMAND_CANCEL:
			getGroup()->popMission();
			break;

		case COMMAND_CANCEL_ALL:
			getGroup()->clearMissionQueue();
			break;

		case COMMAND_STOP_AUTOMATION:
			getGroup()->setAutomateType(NO_AUTOMATE);
			break;

		case COMMAND_DELETE:
			scrap();
			bCycle = true;
			break;

		case COMMAND_GIFT:
			gift();
			bCycle = true;
			break;

		case COMMAND_LOAD:
			load();
			bCycle = true;
			break;

		case COMMAND_LOAD_UNIT:
			pUnit = ::getUnit(IDInfo(((PlayerTypes)iData1), iData2));
			if (pUnit != NULL)
			{
				loadUnit(pUnit);
				bCycle = true;
			}
			break;

		case COMMAND_UNLOAD:
			unload();
			bCycle = true;
			break;

		case COMMAND_UNLOAD_ALL:
			unloadAll();
			bCycle = true;
			break;

		case COMMAND_HOTKEY:
			setHotKeyNumber(iData1);
			break;

		default:
			FAssert(false);
			break;
		}
	}

	if (bCycle)
	{
		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setCycleSelectionCounter(1);
		}
	}

	getGroup()->doDelayedDeath();
}


FAStarNode* CvUnit::getPathLastNode() const
{
	return getGroup()->getPathLastNode();
}


CvPlot* CvUnit::getPathEndTurnPlot() const
{
	return getGroup()->getPathEndTurnPlot();
}


bool CvUnit::generatePath(const CvPlot* pToPlot, int iFlags, bool bReuse, int* piPathTurns) const
{
	return getGroup()->generatePath(plot(), pToPlot, iFlags, bReuse, piPathTurns);
}


bool CvUnit::canEnterTerritory(TeamTypes eTeam, bool bIgnoreRightOfPassage) const
{
	if (GET_TEAM(getTeam()).isFriendlyTerritory(eTeam))
	{
		return true;
	}

	if (eTeam == NO_TEAM)
	{
		return true;
	}

	if (isEnemy(eTeam))
	{
		return true;
	}

	// WWII in the Pacific+ (Tigranes, build 36): a neutral's borders are closed to the forces of a nation at war, open borders
	// or not, submarines and merchant ships too. Without open borders the other units are stopped below anyway, so the wars
	// are counted only for the few units that could pass.
	if ((isRivalTerritory() || m_pUnitInfo->isHiddenNationality() || GET_TEAM(getTeam()).isOpenBorders(eTeam)) && isWW2NeutralBorderClosed(eTeam))
	{
		return false;
	}

	if (isRivalTerritory())
	{
		return true;
	}

	if (alwaysInvisible())
	{
		return true;
	}

	if (m_pUnitInfo->isHiddenNationality())
	{
		return true;
	}

	if (!bIgnoreRightOfPassage)
	{
		if (GET_TEAM(getTeam()).isOpenBorders(eTeam))
		{
			return true;
		}
	}

	return false;
}


bool CvUnit::canEnterArea(TeamTypes eTeam, const CvArea* pArea, bool bIgnoreRightOfPassage) const
{
	if (!canEnterTerritory(eTeam, bIgnoreRightOfPassage))
	{
		return false;
	}

	if (isBarbarian() && DOMAIN_LAND == getDomainType())
	{
		if (eTeam != NO_TEAM && eTeam != getTeam())
		{
			if (pArea && pArea->isBorderObstacle(eTeam))
			{
				return false;
			}
		}
	}

	return true;
}


// Returns the ID of the team to declare war against
TeamTypes CvUnit::getDeclareWarMove(const CvPlot* pPlot) const
{
	CvUnit* pUnit;
	TeamTypes eRevealedTeam;

	FAssert(isHuman());

	if (getDomainType() != DOMAIN_AIR)
	{
		eRevealedTeam = pPlot->getRevealedTeam(getTeam(), false);

		if (eRevealedTeam != NO_TEAM)
		{
			if (!canEnterArea(eRevealedTeam, pPlot->area()) || (getDomainType() == DOMAIN_SEA && !canCargoEnterArea(eRevealedTeam, pPlot->area(), false) && getGroup()->isAmphibPlot(pPlot)))
			{
				if (GET_TEAM(getTeam()).canDeclareWar(pPlot->getTeam()))
				{
					return eRevealedTeam;
				}
			}
		}
		else
		{
			if (pPlot->isActiveVisible(false))
			{
				if (canMoveInto(pPlot, true, true, true))
				{
					pUnit = pPlot->plotCheck(PUF_canDeclareWar, getOwnerINLINE(), isAlwaysHostile(pPlot), NO_PLAYER, NO_TEAM, PUF_isVisible, getOwnerINLINE());

					if (pUnit != NULL)
					{
						return pUnit->getTeam();
					}
				}
			}
		}
	}

	return NO_TEAM;
}

bool CvUnit::willRevealByMove(const CvPlot* pPlot) const
{
	int iRange = visibilityRange() + 1;
	for (int i = -iRange; i <= iRange; ++i)
	{
		for (int j = -iRange; j <= iRange; ++j)
		{
			CvPlot* pLoopPlot = ::plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), i, j);
			if (NULL != pLoopPlot)
			{
				if (!pLoopPlot->isRevealed(getTeam(), false) && pPlot->canSeePlot(pLoopPlot, getTeam(), visibilityRange(), NO_DIRECTION))
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool CvUnit::canMoveInto(const CvPlot* pPlot, bool bAttack, bool bDeclareWar, bool bIgnoreLoad) const
{
	FAssertMsg(pPlot != NULL, "Plot is not assigned a valid value");

	if (atPlot(pPlot))
	{
		return false;
	}

	// WWII in the Pacific+ (build 30; Tigran, 20 Dec: "Yes please"): a Fukkaku Garrison stays in cities. From a city of
	// its team, or aboard a transport, it may enter only a tile with a city of its team: airlifts, boarding and
	// unloading in port and the Tunnel Complex still work; walking into the open, landing on a beach or manning a
	// fort do not. One standing outside a city (placed there, or its city lost) may move freely until it is back in
	// one. The path finder asks this same function, so the AI never plans a route through the open. Cost: a type
	// compare for every other unit.
	if (isWW2FukkakuUnit(getUnitType()) && plot() != NULL)
	{
		const bool bHome = isCargo() || (plot()->isCity() && plot()->getTeam() == getTeam());
		if (bHome && !(pPlot->isCity() && pPlot->getTeam() == getTeam()))
		{
			return false;
		}
	}

	if (pPlot->isImpassable())
	{
		if (!canMoveImpassable())
		{
			return false;
		}
	}

	// Cannot move around in unrevealed land freely
	if (m_pUnitInfo->isNoRevealMap() && willRevealByMove(pPlot))
	{
		return false;
	}

	if (GC.getUSE_SPIES_NO_ENTER_BORDERS())
	{
		if (isSpy() && NO_PLAYER != pPlot->getOwnerINLINE())
		{
			if (!GET_PLAYER(getOwnerINLINE()).canSpiesEnterBorders(pPlot->getOwnerINLINE()))
			{
				return false;
			}
		}
	}

	CvArea *pPlotArea = pPlot->area();
	TeamTypes ePlotTeam = pPlot->getTeam();
	bool bCanEnterArea = canEnterArea(ePlotTeam, pPlotArea);
	if (bCanEnterArea)
	{
		if (pPlot->getFeatureType() != NO_FEATURE)
		{
			if (m_pUnitInfo->getFeatureImpassable(pPlot->getFeatureType()))
			{
				TechTypes eTech = (TechTypes)m_pUnitInfo->getFeaturePassableTech(pPlot->getFeatureType());
				if (NO_TECH == eTech || !GET_TEAM(getTeam()).isHasTech(eTech))
				{
					if (DOMAIN_SEA != getDomainType() || pPlot->getTeam() != getTeam())  // sea units can enter impassable in own cultural borders
					{
						return false;
					}
				}
			}
		}
		else
		{
			if (m_pUnitInfo->getTerrainImpassable(pPlot->getTerrainType()))
			{
				TechTypes eTech = (TechTypes)m_pUnitInfo->getTerrainPassableTech(pPlot->getTerrainType());
				if (NO_TECH == eTech || !GET_TEAM(getTeam()).isHasTech(eTech))
				{
					if (DOMAIN_SEA != getDomainType() || pPlot->getTeam() != getTeam())  // sea units can enter impassable in own cultural borders
					{
						if (bIgnoreLoad || !canLoad(pPlot)) 
						{ 
							return false;
						}
					}
				}
			}
		}
	}

	switch (getDomainType())
	{
	case DOMAIN_SEA:
		if (!pPlot->isWater() && !canMoveAllTerrain())
		{
			// WWII in the Pacific+ (Tigranes, build 29): ships enter real cities only, never a Fort (stock BtS let them sail
			// through a friendly coastal Fort as if it were a canal)
			if (!pPlot->isFriendlyCity(*this, true) || !pPlot->isCoastalLand() || pPlot->getPlotCity() == NULL)
			{
				return false;
			}
		}
		break;

	case DOMAIN_AIR:
		if (!bAttack)
		{
			bool bValid = false;

			if (pPlot->isFriendlyCity(*this, true))
			{
				bValid = true;

				if (m_pUnitInfo->getAirUnitCap() > 0)
				{
					if (pPlot->airUnitSpaceAvailable(getTeam()) <= 0)
					{
						bValid = false;
					}
				}
			}

			if (!bValid)
			{
				if (bIgnoreLoad || !canLoad(pPlot))
				{
					return false;
				}
			}
		}

		break;

	case DOMAIN_LAND:
		// WWII in the Pacific+ (Tigranes, build 35; Tigran, 28 Dec 2026: "midgets cannot leave cities and travel on land"):
		// a Ko-hyoteki never steps onto open land, and never walks from one city to the next. It may enter its own (or a
		// friend's) port from the water, jump to a far friendly city when it is bumped, and get back into a city if an old
		// save left it on land. Its attacks on ships in ports, from a submarine, are not moves and are not affected.
		if (!bAttack && !pPlot->isWater() && isWW2KoHyoteki())
		{
			if (!pPlot->isFriendlyCity(*this, true))
			{
				return false;
			}
			if (!plot()->isWater() && plot()->isCity() && plotDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) <= 1)
			{
				return false;
			}
		}
		// WWII in the Pacific+ (Tigranes, build 26 patch): a Ko-hyoteki may attack the ships on a water tile next
		// to it (only an attack; what it may attack is checked below). It never moves onto water.
		if (pPlot->isWater() && !canMoveAllTerrain() && !(bAttack && isWW2KoHyoteki()))
		{
			if (!pPlot->isCity() || 0 == GC.getDefineINT("LAND_UNITS_CAN_ATTACK_WATER_CITIES"))
			{
				if (bIgnoreLoad || !isHuman() || plot()->isWater() || !canLoad(pPlot))
				{
					return false;
				}
			}
		}
		break;

	case DOMAIN_IMMOBILE:
		return false;
		break;

	default:
		FAssert(false);
		break;
	}

	if (isAnimal())
	{
		if (pPlot->isOwned())
		{
			return false;
		}

		if (!bAttack)
		{
			if (pPlot->getBonusType() != NO_BONUS)
			{
				return false;
			}

			if (pPlot->getImprovementType() != NO_IMPROVEMENT)
			{
				return false;
			}

			if (pPlot->getNumUnits() > 0)
			{
				return false;
			}
		}
	}

	if (isNoCapture())
	{
		if (!bAttack)
		{
			if (pPlot->isEnemyCity(*this))
			{
				return false;
			}
		}
	}

	if (bAttack)
	{
		if (isMadeAttack() && !isBlitz())
		{
			return false;
		}
	}

	if (getDomainType() == DOMAIN_AIR)
	{
		if (bAttack)
		{
			if (!canAirStrike(pPlot))
			{
				return false;
			}
		}
	}
	else
	{
		if (canAttack())
		{
			if (bAttack || !canCoexistWithEnemyUnit(NO_TEAM))
			{
				if (!isHuman() || (pPlot->isVisible(getTeam(), false)))
				{
					if (pPlot->isVisibleEnemyUnit(this) != bAttack)
					{
						//FAssertMsg(isHuman() || (!bDeclareWar || (pPlot->isVisibleOtherUnit(getOwnerINLINE()) != bAttack)), "hopefully not an issue, but tracking how often this is the case when we dont want to really declare war");
						if (!bDeclareWar || (pPlot->isVisibleOtherUnit(getOwnerINLINE()) != bAttack && !(bAttack && pPlot->getPlotCity() && !isNoCapture())))
						{
							return false;
						}
					}
				}
			}

			if (bAttack)
			{
				CvUnit* pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
				// WWII in the Pacific+ (Tigranes, build 26 patch): a Ko-hyoteki attacks only ships, on a coast tile
				// or in a port (never on open ocean). getBestDefender gives it only ships, so with no ship there is
				// no attack, and it can never walk into a city or onto water when the ships are gone.
				if (isWW2KoHyoteki())
				{
					if (NULL == pDefender)
					{
						return false;
					}
					static int iWW2Coast = -2;
					if (iWW2Coast == -2)
					{
						iWW2Coast = GC.getInfoTypeForString("TERRAIN_COAST", true);
					}
					if (pPlot->isWater() && pPlot->getTerrainType() != iWW2Coast)
					{
						return false;
					}
				}
				// WW2 build 28: field artillery attacks only enemy field artillery (counter-battery fire).
				// getBestDefender gives it only those guns; with none on a tile that has defenders, no attack.
				if (NULL == pDefender && isWW2CounterBattery() && pPlot->getNumVisibleEnemyDefenders(this) > 0)
				{
					return false;
				}
				if (NULL != pDefender)
				{
					if (!canAttack(*pDefender))
					{
						return false;
					}
				}
			}
		}
		else
		{
			if (bAttack)
			{
				return false;
			}

			if (!canCoexistWithEnemyUnit(NO_TEAM))
			{
				if (!isHuman() || pPlot->isVisible(getTeam(), false))
				{
					if (pPlot->isEnemyCity(*this))
					{
						return false;
					}

					if (pPlot->isVisibleEnemyUnit(this))
					{
						return false;
					}
				}
			}
		}

		if (isHuman())
		{
			ePlotTeam = pPlot->getRevealedTeam(getTeam(), false);
			bCanEnterArea = canEnterArea(ePlotTeam, pPlotArea);
		}

		if (!bCanEnterArea)
		{
			FAssert(ePlotTeam != NO_TEAM);

			if (!(GET_TEAM(getTeam()).canDeclareWar(ePlotTeam)))
			{
				return false;
			}

			if (isHuman())
			{
				if (!bDeclareWar)
				{
					return false;
				}
			}
			else
			{
				if (GET_TEAM(getTeam()).AI_isSneakAttackReady(ePlotTeam))
				{
					if (!(getGroup()->AI_isDeclareWar(pPlot)))
					{
						return false;
					}
				}
				else
				{
					return false;
				}
			}
		}
	}

	if (GC.getUSE_UNIT_CANNOT_MOVE_INTO_CALLBACK())
	{
		// Python Override
		CyArgsList argsList;
		argsList.add(getOwnerINLINE());	// Player ID
		argsList.add(getID());	// Unit ID
		argsList.add(pPlot->getX());	// Plot X
		argsList.add(pPlot->getY());	// Plot Y
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "unitCannotMoveInto", argsList.makeFunctionArgs(), &lResult);

		if (lResult != 0)
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::canMoveOrAttackInto(const CvPlot* pPlot, bool bDeclareWar) const
{
	return (canMoveInto(pPlot, false, bDeclareWar) || canMoveInto(pPlot, true, bDeclareWar));
}


bool CvUnit::canMoveThrough(const CvPlot* pPlot) const
{
	return canMoveInto(pPlot, false, false, true);
}


// WWII in the Pacific+ (build 30; Gaius's rule from the original mod, Readme: "Any transports conducting an amphibious
// assault or landing troops on an empty tile lose all movement points for that turn ... The penalty does not apply
// to ships that unload cargo in a friendly port."): this land unit lands from its ship on pLandingPlot, or attacks
// it from the ship. The ship loses its remaining moves unless it is in a port (a city it may enter, as for healing)
// or pLandingPlot is a city of a team not at war with this unit. Planes carrying troops are not affected. O(1).
void CvUnit::applyWW2LandingPenalty(const CvPlot* pLandingPlot)
{
	CvUnit* pTransport = getTransportUnit();
	if (pTransport == NULL || pLandingPlot == NULL || getDomainType() != DOMAIN_LAND || pTransport->getDomainType() != DOMAIN_SEA || pLandingPlot->isWater())
	{
		return;
	}
	// build 35 (Tigran, 28 Dec 2026: "Do we have a rule that releasing midget ends the turn for mother submarine? If so change it"):
	// a Ko-hyoteki that strikes ships in an enemy port from its submarine is no landing; the submarine keeps its moves.
	// No loop: the midget attacks once and is always lost, and a submarine carries only one.
	if (isWW2KoHyoteki())
	{
		return;
	}
	if (!pTransport->isWW2ShipAwayFromPort(pTransport->plot()))
	{
		return;
	}
	CvCity* pLandingCity = pLandingPlot->getPlotCity();
	if (pLandingCity != NULL && !isEnemy(pLandingCity->getTeam(), pLandingPlot))
	{
		return;
	}
	pTransport->finishMoves();
}

void CvUnit::attack(CvPlot* pPlot, bool bQuick)
{
	FAssert(canMoveInto(pPlot, true));
	FAssert(getCombatTimer() == 0);

	// WW2 build 30: an amphibious assault costs the ship its remaining moves, whatever the result
	if (isCargo())
	{
		applyWW2LandingPenalty(pPlot);
	}

	setAttackPlot(pPlot, false);

	updateCombat(bQuick);
}

void CvUnit::fightInterceptor(const CvPlot* pPlot, bool bQuick)
{
	FAssert(getCombatTimer() == 0);

	setAttackPlot(pPlot, true);

	updateAirCombat(bQuick);
}

void CvUnit::attackForDamage(CvUnit *pDefender, int attackerDamageChange, int defenderDamageChange)
{
	FAssert(getCombatTimer() == 0);
	FAssert(pDefender != NULL);
	FAssert(!isFighting());

	if(pDefender == NULL)
	{
		return;
	}

	setAttackPlot(pDefender->plot(), false);

	CvPlot* pPlot = getAttackPlot();
	if (pPlot == NULL)
	{
		return;
	}

	//rotate to face plot
	DirectionTypes newDirection = estimateDirection(this->plot(), pDefender->plot());
	if(newDirection != NO_DIRECTION)
	{
		setFacingDirection(newDirection);
	}

	//rotate enemy to face us
	newDirection = estimateDirection(pDefender->plot(), this->plot());
	if(newDirection != NO_DIRECTION)
	{
		pDefender->setFacingDirection(newDirection);
	}

	//check if quick combat
	bool bVisible = isCombatVisible(pDefender);

	//if not finished and not fighting yet, set up combat damage and mission
	if (!isFighting())
	{
		if (plot()->isFighting() || pPlot->isFighting())
		{
			return;
		}

		setCombatUnit(pDefender, true);
		pDefender->setCombatUnit(this, false);

		pDefender->getGroup()->clearMissionQueue();

		bool bFocused = (bVisible && isCombatFocus() && gDLL->getInterfaceIFace()->isCombatFocus());

		if (bFocused)
		{
			DirectionTypes directionType = directionXY(plot(), pPlot);
			//								N			NE				E				SE					S				SW					W				NW
			NiPoint2 directions[8] = {NiPoint2(0, 1), NiPoint2(1, 1), NiPoint2(1, 0), NiPoint2(1, -1), NiPoint2(0, -1), NiPoint2(-1, -1), NiPoint2(-1, 0), NiPoint2(-1, 1)};
			NiPoint3 attackDirection = NiPoint3(directions[directionType].x, directions[directionType].y, 0);
			float plotSize = GC.getPLOT_SIZE();
			NiPoint3 lookAtPoint(plot()->getPoint().x + plotSize / 2 * attackDirection.x, plot()->getPoint().y + plotSize / 2 * attackDirection.y, (plot()->getPoint().z + pPlot->getPoint().z) / 2);
			attackDirection.Unitize();
			gDLL->getInterfaceIFace()->lookAt(lookAtPoint, (((getOwnerINLINE() != GC.getGameINLINE().getActivePlayer()) || gDLL->getGraphicOption(GRAPHICOPTION_NO_COMBAT_ZOOM)) ? CAMERALOOKAT_BATTLE : CAMERALOOKAT_BATTLE_ZOOM_IN), attackDirection);
		}
		else
		{
			PlayerTypes eAttacker = getVisualOwner(pDefender->getTeam());
			CvWString szMessage;
			if (BARBARIAN_PLAYER != eAttacker)
			{
				szMessage = gDLL->getText("TXT_KEY_MISC_YOU_UNITS_UNDER_ATTACK", GET_PLAYER(getOwnerINLINE()).getNameKey());
			}
			else
			{
				szMessage = gDLL->getText("TXT_KEY_MISC_YOU_UNITS_UNDER_ATTACK_UNKNOWN");
			}

			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szMessage, "AS2D_COMBAT", MESSAGE_TYPE_DISPLAY_ONLY, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true);
		}
	}

	FAssertMsg(plot()->isFighting(), "Current unit instance plot is not fighting as expected");
	FAssertMsg(pPlot->isFighting(), "pPlot is not fighting as expected");

	//setup battle object
	CvBattleDefinition kBattle;
	kBattle.setUnit(BATTLE_UNIT_ATTACKER, this);
	kBattle.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
	kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_BEGIN, getDamage());
	kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_BEGIN, pDefender->getDamage());

	changeDamage(attackerDamageChange, pDefender->getOwnerINLINE());
	pDefender->changeDamage(defenderDamageChange, getOwnerINLINE());

	if (bVisible)
	{
		kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_END, getDamage());
		kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_END, pDefender->getDamage());
		kBattle.setAdvanceSquare(canAdvance(pPlot, 1));

		kBattle.addDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_BEGIN));
		kBattle.addDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_BEGIN));

		int iTurns = planBattle( kBattle);
		kBattle.setMissionTime(iTurns * gDLL->getSecsPerTurn());
		setCombatTimer(iTurns);

		GC.getGameINLINE().incrementTurnTimer(getCombatTimer());

		if (pPlot->isActiveVisible(false))
		{
			ExecuteMove(0.5f, true);
			gDLL->getEntityIFace()->AddMission(&kBattle);
		}
	}
	else
	{
		setCombatTimer(1);
	}
}


void CvUnit::move(CvPlot* pPlot, bool bShow)
{
	FAssert(canMoveOrAttackInto(pPlot) || isMadeAttack());

	CvPlot* pOldPlot = plot();

	changeMoves(pPlot->movementCost(this, plot()));

	setXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true, bShow && pPlot->isVisibleToWatchingHuman(), bShow);

	//change feature
	FeatureTypes featureType = pPlot->getFeatureType();
	if(featureType != NO_FEATURE)
	{
		CvString featureString(GC.getFeatureInfo(featureType).getOnUnitChangeTo());
		if(!featureString.IsEmpty())
		{
			FeatureTypes newFeatureType = (FeatureTypes) GC.getInfoTypeForString(featureString);
			pPlot->setFeatureType(newFeatureType);
		}
	}

	if (getOwnerINLINE() == GC.getGameINLINE().getActivePlayer())
	{
		if (!(pPlot->isOwned()))
		{
			//spawn birds if trees present - JW
			if (featureType != NO_FEATURE)
			{
				if (GC.getASyncRand().get(100) < GC.getFeatureInfo(featureType).getEffectProbability())
				{
					EffectTypes eEffect = (EffectTypes)GC.getInfoTypeForString(GC.getFeatureInfo(featureType).getEffectType());
					gDLL->getEngineIFace()->TriggerEffect(eEffect, pPlot->getPoint(), (float)(GC.getASyncRand().get(360)));
					gDLL->getInterfaceIFace()->playGeneralSound("AS3D_UN_BIRDS_SCATTER", pPlot->getPoint());
				}
			}
		}
	}

	CvEventReporter::getInstance().unitMove(pPlot, this, pOldPlot);
}

// false if unit is killed
bool CvUnit::jumpToNearestValidPlot()
{
	CvCity* pNearestCity;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iI;

	FAssertMsg(!isAttacking(), "isAttacking did not return false as expected");
	FAssertMsg(!isFighting(), "isFighting did not return false as expected");

	pNearestCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), getOwnerINLINE());

	iBestValue = MAX_INT;
	pBestPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->isValidDomainForLocation(*this))
		{
			if (canMoveInto(pLoopPlot))
			{
				if (canEnterArea(pLoopPlot->getTeam(), pLoopPlot->area()) && !isEnemy(pLoopPlot->getTeam(), pLoopPlot))
				{
					FAssertMsg(!atPlot(pLoopPlot), "atPlot(pLoopPlot) did not return false as expected");

					if ((getDomainType() != DOMAIN_AIR) || pLoopPlot->isFriendlyCity(*this, true))
					{
						if (pLoopPlot->isRevealed(getTeam(), false))
						{
							iValue = (plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()) * 2);

							if (pNearestCity != NULL)
							{
								iValue += plotDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), pNearestCity->getX_INLINE(), pNearestCity->getY_INLINE());
							}

							if (getDomainType() == DOMAIN_SEA && !plot()->isWater())
							{
								if (!pLoopPlot->isWater() || !pLoopPlot->isAdjacentToArea(area()))
								{
									iValue *= 3;
								}
							}
							else
							{
								if (pLoopPlot->area() != area())
								{
									iValue *= 3;
								}
							}

							if (iValue < iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}

	bool bValid = true;
	if (pBestPlot != NULL)
	{
		setXY(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	}
	// WWII in the Pacific+ (Tigranes, build 36): pushed out of a neutral's borders (Tigran, 29 Dec 2026: "just pushed out") but
	// nowhere to go, a plane with no friendly city left, say: it stays and tries again every turn, it is not destroyed
	else if (isWW2NeutralBorderClosed(plot()->getTeam()))
	{
		bValid = true;
	}
	else
	{
		kill(false);
		bValid = false;
	}

	return bValid;
}


bool CvUnit::canAutomate(AutomateTypes eAutomate) const
{
	if (eAutomate == NO_AUTOMATE)
	{
		return false;
	}

	if (!isGroupHead())
	{
		return false;
	}

	switch (eAutomate)
	{
	case AUTOMATE_BUILD:
		if ((AI_getUnitAIType() != UNITAI_WORKER) && (AI_getUnitAIType() != UNITAI_WORKER_SEA))
		{
			return false;
		}
		break;

	case AUTOMATE_NETWORK:
		if ((AI_getUnitAIType() != UNITAI_WORKER) || !canBuildRoute())
		{
			return false;
		}
		break;

	case AUTOMATE_CITY:
		if (AI_getUnitAIType() != UNITAI_WORKER)
		{
			return false;
		}
		break;

	case AUTOMATE_EXPLORE:
		if ((!canFight() && (getDomainType() != DOMAIN_SEA)) || (getDomainType() == DOMAIN_AIR) || (getDomainType() == DOMAIN_IMMOBILE))
		{
			return false;
		}
		break;

	case AUTOMATE_RELIGION:
		if (AI_getUnitAIType() != UNITAI_MISSIONARY)
		{
			return false;
		}
		break;

	default:
		FAssert(false);
		break;
	}

	return true;
}


void CvUnit::automate(AutomateTypes eAutomate)
{
	if (!canAutomate(eAutomate))
	{
		return;
	}

	getGroup()->setAutomateType(eAutomate);
}


bool CvUnit::canScrap() const
{
	if (plot()->isFighting())
	{
		return false;
	}

	return true;
}


void CvUnit::scrap()
{
	if (!canScrap())
	{
		return;
	}

	// build 32 (Tigran, 23 Dec 2026: "every unit is treated the same way"): MacArthur and Yamamoto's flagship can be
	// disbanded too. It counts as the man's death, with his event and penalty; the computer never does it.
	if (getUnitType() == getWW2MacArthurType() || isWW2YamamotoShip(this))
	{
		if (!isHuman())
		{
			return;
		}
		doWW2LeaderDisbanded(this);
	}

	kill(true);
}


bool CvUnit::canGift(bool bTestVisible, bool bTestTransport)
{
	CvPlot* pPlot = plot();
	CvUnit* pTransport = getTransportUnit();

	if (!(pPlot->isOwned()))
	{
		return false;
	}

	if (pPlot->getOwnerINLINE() == getOwnerINLINE())
	{
		return false;
	}

	if (pPlot->isVisibleEnemyUnit(this))
	{
		return false;
	}

	if (pPlot->isVisibleEnemyUnit(pPlot->getOwnerINLINE()))
	{
		return false;
	}

	if (!pPlot->isValidDomainForLocation(*this) && NULL == pTransport)
	{
		return false;
	}

	for (int iCorp = 0; iCorp < GC.getNumCorporationInfos(); ++iCorp)
	{
		if (m_pUnitInfo->getCorporationSpreads(iCorp) > 0)
		{
			return false;
		}
	}

	if (bTestTransport)
	{
		if (pTransport && pTransport->getTeam() != pPlot->getTeam())
		{
			return false;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 12, PBEM house rule #3): no unit gifts between two human players.
	// Gifts to or from a computer player stay possible, within the limits below.
	if (isHuman() && GET_PLAYER(pPlot->getOwnerINLINE()).isHuman())
	{
		return false;
	}

	if (!bTestVisible)
	{
		// WWII in the Pacific+ (build 12): a gifted plane must fit the receiver's airfield (2 planes in a city
		// without an Airport). Within one team the count does not change, so only gifts across teams are checked.
		if (getDomainType() == DOMAIN_AIR && pTransport == NULL && pPlot->getTeam() != getTeam() && !ww2AirSpaceFor(pPlot, pPlot->getOwnerINLINE()))
		{
			return false;
		}

		if (GET_TEAM(pPlot->getTeam()).isUnitClassMaxedOut(getUnitClassType(), GET_TEAM(pPlot->getTeam()).getUnitClassMaking(getUnitClassType())))
		{
			return false;
		}

		if (GET_PLAYER(pPlot->getOwnerINLINE()).isUnitClassMaxedOut(getUnitClassType(), GET_PLAYER(pPlot->getOwnerINLINE()).getUnitClassMaking(getUnitClassType())))
		{
			return false;
		}

		if (!(GET_PLAYER(pPlot->getOwnerINLINE()).AI_acceptUnit(this)))
		{
			return false;
		}
	}

	return !atWar(pPlot->getTeam(), getTeam());
}


void CvUnit::gift(bool bTestTransport)
{
	CvUnit* pGiftUnit;
	CvWString szBuffer;
	PlayerTypes eOwner;

	if (!canGift(false, bTestTransport))
	{
		return;
	}

	std::vector<CvUnit*> aCargoUnits;
	getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		aCargoUnits[i]->gift(false);
	}

	FAssertMsg(plot()->getOwnerINLINE() != NO_PLAYER, "plot()->getOwnerINLINE() is not expected to be equal with NO_PLAYER");
	pGiftUnit = GET_PLAYER(plot()->getOwnerINLINE()).initUnit(getUnitType(), getX_INLINE(), getY_INLINE(), AI_getUnitAIType());

	FAssertMsg(pGiftUnit != NULL, "GiftUnit is not assigned a valid value");

	eOwner = getOwnerINLINE();

	pGiftUnit->convert(this);

	GET_PLAYER(pGiftUnit->getOwnerINLINE()).AI_changePeacetimeGrantValue(eOwner, (pGiftUnit->getUnitInfo().getProductionCost() / 5));

	szBuffer = gDLL->getText("TXT_KEY_MISC_GIFTED_UNIT_TO_YOU", GET_PLAYER(eOwner).getNameKey(), pGiftUnit->getWW2LogName().GetCString());
	gDLL->getInterfaceIFace()->addMessage(pGiftUnit->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_UNITGIFTED", MESSAGE_TYPE_INFO, pGiftUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), pGiftUnit->getX_INLINE(), pGiftUnit->getY_INLINE(), true, true);

	// Python Event
	CvEventReporter::getInstance().unitGifted(pGiftUnit, getOwnerINLINE(), plot());
}


bool CvUnit::canLoadUnit(const CvUnit* pUnit, const CvPlot* pPlot) const
{
	FAssert(pUnit != NULL);
	FAssert(pPlot != NULL);

	if (pUnit == this)
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 32; Tigran, 22 Dec: "They cannot load into other sea transports or carriers"):
	// an early helicopter is never cargo. Coast and sea tiles are closed to it by the same check, because a land unit may
	// enter water only to board a ship there.
	if (isWW2Helicopter(getUnitType()))
	{
		return false;
	}

	// build 36: a midget submarine counts as a civilian for the submarine that carries it, but no helicopter or truck lifts it
	if (isWW2KoHyoteki() && isWW2GarrisonCarrier(pUnit->getUnitType()))
	{
		return false;
	}

	// build 36: a dug in unit (Immobile Garrison, 0 moves) does not leave its place in an Armored Truck
	if (maxMoves() <= 0 && isWW2GarrisonCarrier(pUnit->getUnitType()) && !isWW2Helicopter(pUnit->getUnitType()))
	{
		return false;
	}

	// build 30: the AI puts MacArthur on a ship only of a strong task force forming in port (a sinking would kill him and
	// throw America into anarchy; CvPlayerAI::AI_ww2MacArthurMayBoard)
	if (!isHuman() && getUnitType() == getWW2MacArthurType() && !GET_PLAYER(getOwnerINLINE()).AI_ww2MacArthurMayBoard(pUnit))
	{
		return false;
	}

	// build 32: the AI Kido Butai takes a limited number of troops to Midway (CvPlayerAI::AI_ww2MidwayTroopsFull)
	if (!isHuman() && getDomainType() == DOMAIN_LAND && getUnitType() != getWW2MacArthurType() && GET_PLAYER(getOwnerINLINE()).AI_ww2MidwayTroopsFull(pUnit))
	{
		return false;
	}

	if (pUnit->getTeam() != getTeam())
	{
		return false;
	}

	if (getCargo() > 0)
	{
		return false;
	}

	if (pUnit->isCargo())
	{
		return false;
	}

	if (!(pUnit->cargoSpaceAvailable(getSpecialUnitType(), getDomainType())))
	{
		return false;
	}

	if (!(pUnit->atPlot(pPlot)))
	{
		return false;
	}

	if (!m_pUnitInfo->isHiddenNationality() && pUnit->getUnitInfo().isHiddenNationality())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 12, PBEM house rule #1): no switching transports or carriers at sea.
	// A unit that is already cargo may move onto another transport or carrier only in a port (city tile). This
	// covers every cargo: troops, spies in submarines, planes on carriers. Planes can still rebase to a carrier
	// on another tile (that move loads them on arrival, when they are no longer cargo), and loading from the
	// shore onto a ship is untouched. The AI picks transports through this same check.
	if (isCargo() && atPlot(pPlot) && !pPlot->isCity())
	{
		return false;
	}

	if (NO_SPECIALUNIT != getSpecialUnitType())
	{
		if (GC.getSpecialUnitInfo(getSpecialUnitType()).isCityLoad())
		{
			if (!pPlot->isCity(true, getTeam()))
			{
				return false;
			}
		}
	}

	return true;
}


void CvUnit::loadUnit(CvUnit* pUnit)
{
	if (!canLoadUnit(pUnit, plot()))
	{
		return;
	}

	setTransportUnit(pUnit);
}

bool CvUnit::shouldLoadOnMove(const CvPlot* pPlot) const
{
	if (isCargo())
	{
		return false;
	}

	switch (getDomainType())
	{
	case DOMAIN_LAND:
		if (pPlot->isWater())
		{
			return true;
		}
		break;
	case DOMAIN_AIR:
		if (!pPlot->isFriendlyCity(*this, true))
		{
			return true;
		}

		if (m_pUnitInfo->getAirUnitCap() > 0)
		{
			if (pPlot->airUnitSpaceAvailable(getTeam()) <= 0)
			{
				return true;
			}
		}
		break;
	default:
		break;
	}

	if (m_pUnitInfo->getTerrainImpassable(pPlot->getTerrainType())) 
	{ 
		TechTypes eTech = (TechTypes)m_pUnitInfo->getTerrainPassableTech(pPlot->getTerrainType()); 
		if (NO_TECH == eTech || !GET_TEAM(getTeam()).isHasTech(eTech)) 
		{ 
			return true; 
		} 
	} 

	return false;
}


bool CvUnit::canLoad(const CvPlot* pPlot) const
{
	PROFILE_FUNC();

	FAssert(pPlot != NULL);

	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (canLoadUnit(pLoopUnit, pPlot))
		{
			return true;
		}
	}

	return false;
}


void CvUnit::load()
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvPlot* pPlot;
	int iPass;

	if (!canLoad(plot()))
	{
		return;
	}

	pPlot = plot();

	for (iPass = 0; iPass < 2; iPass++)
	{
		pUnitNode = pPlot->headUnitNode();

		while (pUnitNode != NULL)
		{
			pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);

			if (canLoadUnit(pLoopUnit, pPlot))
			{
				if ((iPass == 0) ? (pLoopUnit->getOwnerINLINE() == getOwnerINLINE()) : (pLoopUnit->getTeam() == getTeam()))
				{
					setTransportUnit(pLoopUnit);
					break;
				}
			}
		}

		if (isCargo())
		{
			break;
		}
	}
}


bool CvUnit::canUnload() const
{
	CvPlot& kPlot = *(plot());

	if (getTransportUnit() == NULL)
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 32; Tigran, 22 Dec: "yes" to blocking it): a Fukkaku Garrison gets off a
	// transport only in a city of its team. canMoveInto stops it from walking off elsewhere, but a helicopter could set
	// it down on the open tile under it, and from there it was free to walk.
	if (isWW2FukkakuUnit(getUnitType()) && !(kPlot.isCity() && kPlot.getTeam() == getTeam()))
	{
		return false;
	}

	if (!kPlot.isValidDomainForLocation(*this))
	{
		return false;
	}

	if (getDomainType() == DOMAIN_AIR)
	{
		if (kPlot.isFriendlyCity(*this, true))
		{
			int iNumAirUnits = kPlot.countNumAirUnits(getTeam());
			CvCity* pCity = kPlot.getPlotCity();
			if (NULL != pCity)
			{
				if (iNumAirUnits >= pCity->getAirUnitCapacity(getTeam()))
				{
					return false;
				}
			}
			else
			{
				if (iNumAirUnits >= GC.getDefineINT("CITY_AIR_UNIT_CAPACITY"))
				{
					return false;
				}
			}
		}
	}

	return true;
}


void CvUnit::unload()
{
	if (!canUnload())
	{
		return;
	}

	setTransportUnit(NULL);
}


bool CvUnit::canUnloadAll() const
{
	if (getCargo() == 0)
	{
		return false;
	}

	return true;
}


void CvUnit::unloadAll()
{
	if (!canUnloadAll())
	{
		return;
	}

	std::vector<CvUnit*> aCargoUnits;
	getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		CvUnit* pCargo = aCargoUnits[i];
		if (pCargo->canUnload())
		{
			pCargo->setTransportUnit(NULL);
		}
		else
		{
			FAssert(isHuman() || pCargo->getDomainType() == DOMAIN_AIR);
			pCargo->getGroup()->setActivityType(ACTIVITY_AWAKE);
		}
	}
}


bool CvUnit::canHold(const CvPlot* pPlot) const
{
	return true;
}


bool CvUnit::canSleep(const CvPlot* pPlot) const
{
	if (isFortifyable())
	{
		return false;
	}

	if (isWaiting())
	{
		return false;
	}

	return true;
}


bool CvUnit::canFortify(const CvPlot* pPlot) const
{
	if (!isFortifyable())
	{
		return false;
	}

	if (isWaiting())
	{
		return false;
	}

	return true;
}


bool CvUnit::canAirPatrol(const CvPlot* pPlot) const
{
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}

	if (!canAirDefend(pPlot))
	{
		return false;
	}

	if (isWaiting())
	{
		return false;
	}

	return true;
}


bool CvUnit::canSeaPatrol(const CvPlot* pPlot) const
{
	if (!pPlot->isWater())
	{
		return false;
	}

	if (getDomainType() != DOMAIN_SEA)
	{
		return false;
	}

	if (!canFight() || isOnlyDefensive())
	{
		return false;
	}

	if (isWaiting())
	{
		return false;
	}

	return true;
}


void CvUnit::airCircle(bool bStart)
{
	if (!GC.IsGraphicsInitialized())
	{
		return;
	}

	if ((getDomainType() != DOMAIN_AIR) || (maxInterceptionProbability() == 0))
	{
		return;
	}

	//cancel previos missions
	gDLL->getEntityIFace()->RemoveUnitFromBattle( this );

	if (bStart)
	{
		CvAirMissionDefinition kDefinition;
		kDefinition.setPlot(plot());
		kDefinition.setUnit(BATTLE_UNIT_ATTACKER, this);
		kDefinition.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kDefinition.setMissionType(MISSION_AIRPATROL);
		kDefinition.setMissionTime(1.0f); // patrol is indefinite - time is ignored

		gDLL->getEntityIFace()->AddMission( &kDefinition );
	}
}


// WW2 build 30: true for a ship (submarines included) on a tile that is not a port where it may heal: a port is any
// city that is not at war with the ship's team (its own team's, the other Allies' or an open-borders partner's,
// as these are the only cities a ship can enter). A Fort is never a port (ships may not enter Forts since build 29).
bool CvUnit::isWW2ShipAwayFromPort(const CvPlot* pPlot) const
{
	if (getDomainType() != DOMAIN_SEA || pPlot == NULL)
	{
		return false;
	}
	CvCity* pCity = pPlot->getPlotCity();
	return (pCity == NULL || isEnemy(pCity->getTeam(), pPlot));
}

// Build 35 (Tigran, 27 Dec 2026: "remove free march promotion from German transports but instead make them exeption from
// healing in port only rule we have for the rest of the ships. they can heal according to vanila game rules anywhere with
// different rate (Nazis had supply ships not represented in game)"): the Hilfskreuzer (UNIT_GERMAN_TRANSPORT) heals at sea
// at the stock rates (neutral or enemy waters). O(1): one cached type lookup.
bool CvUnit::isWW2HealsAtSea() const
{
	static UnitTypes eHilfskreuzer = NO_UNIT;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eHilfskreuzer = (UnitTypes)GC.getInfoTypeForString("UNIT_GERMAN_TRANSPORT", true);
		bLookedUp = true;
	}
	return (eHilfskreuzer != NO_UNIT && getUnitType() == eHilfskreuzer);
}

bool CvUnit::isWW2ShipBarredFromHealing(const CvPlot* pPlot) const
{
	return (isWW2ShipAwayFromPort(pPlot) && !isWW2HealsAtSea());
}

// Build 33 (Tigran, 24 Dec 2026: "That 43rd group was parked on jungle fort for many turns now but health doesn't decay
// much"): true for a plane on a tile with malaria (jungle) and no city. The Fort's 12% healing hid the 10% it loses a turn.
bool CvUnit::isWW2PlaneInSickBase(const CvPlot* pPlot) const
{
	if (getDomainType() != DOMAIN_AIR || pPlot == NULL || pPlot->getFeatureType() == NO_FEATURE || pPlot->isCity())
	{
		return false;
	}
	return (GC.getFeatureInfo(pPlot->getFeatureType()).getTurnDamage() > 0);
}

bool CvUnit::canHeal(const CvPlot* pPlot) const
{
	if (!isHurt())
	{
		return false;
	}

	if (isWaiting())
	{
		return false;
	}

	if (healRate(pPlot) <= 0)
	{
		return false;
	}

	return true;
}


bool CvUnit::canSentry(const CvPlot* pPlot) const
{
	if (!canDefend(pPlot))
	{
		return false;
	}

	if (isWaiting())
	{
		return false;
	}

	return true;
}


int CvUnit::healRate(const CvPlot* pPlot) const
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvCity* pCity;
	CvUnit* pLoopUnit;
	CvPlot* pLoopPlot;
	int iTotalHeal;
	int iHeal;
	int iBestHeal;
	int iI;

	pCity = pPlot->getPlotCity();

	// WW2 build 30 (Tigran, 20 Dec: "ships are not supposed to heal anywhere except friendly port"): a ship heals
	// nothing at sea, friendly waters included; a Medic aboard another ship (Shinano) adds only in port too.
	// Build 35: not the Hilfskreuzer, which heals at sea at the stock rates.
	if (isWW2ShipBarredFromHealing(pPlot))
	{
		return 0;
	}

	// build 33: planes based in a jungle Fort only get sicker
	if (isWW2PlaneInSickBase(pPlot))
	{
		return 0;
	}

	// build 32: nothing heals in a radioactive city
	if (pPlot->getWW2Radiation() > 0)
	{
		return 0;
	}

	// WW2 supply rule (Tigranes, build 13): land units don't heal in a starving city of their team.
	// Build 15: units with March heal there as normal (they still starve unless they have Box Defense).
	// Build 27: the same in a starving Fort of the unit's team (CvGame::doWW2FortSupply).
	if ((pCity != NULL && getDomainType() == DOMAIN_LAND && pCity->getTeam() == getTeam() && pCity->isWW2Starving())
		|| (pCity == NULL && getDomainType() == DOMAIN_LAND && pPlot->getTeam() == getTeam() && pPlot->getImprovementType() == getWW2FortImprovement()
			&& pPlot->getImprovementType() != NO_IMPROVEMENT && GC.getGameINLINE().isWW2FortStarving(pPlot)))
	{
		PromotionTypes eMarch = getWW2MarchPromotion();
		if (eMarch == NO_PROMOTION || !isHasPromotion(eMarch))
		{
			return 0;
		}
	}

	iTotalHeal = 0;

	if (pPlot->isCity(true, getTeam()))
	{
		iTotalHeal += GC.getDefineINT("CITY_HEAL_RATE") + (GET_TEAM(getTeam()).isFriendlyTerritory(pPlot->getTeam()) ? getExtraFriendlyHeal() : getExtraNeutralHeal());
		if (pCity && !pCity->isOccupation())
		{
			iTotalHeal += pCity->getHealRate();
		}
	}
	else
	{
		if (!GET_TEAM(getTeam()).isFriendlyTerritory(pPlot->getTeam()))
		{
			if (isEnemy(pPlot->getTeam(), pPlot))
			{
				iTotalHeal += (GC.getDefineINT("ENEMY_HEAL_RATE") + getExtraEnemyHeal());
			}
			else
			{
				iTotalHeal += (GC.getDefineINT("NEUTRAL_HEAL_RATE") + getExtraNeutralHeal());
			}
		}
		else
		{
			iTotalHeal += (GC.getDefineINT("FRIENDLY_HEAL_RATE") + getExtraFriendlyHeal());
		}
	}

	// XXX optimize this (save it?)
	iBestHeal = 0;

	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTeam() == getTeam()) // XXX what about alliances?
		{
			iHeal = pLoopUnit->getSameTileHeal();

			if (iHeal > iBestHeal)
			{
				iBestHeal = iHeal;
			}
		}
	}

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

		if (pLoopPlot != NULL)
		{
			if (pLoopPlot->area() == pPlot->area())
			{
				pUnitNode = pLoopPlot->headUnitNode();

				while (pUnitNode != NULL)
				{
					pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

					if (pLoopUnit->getTeam() == getTeam()) // XXX what about alliances?
					{
						iHeal = pLoopUnit->getAdjacentTileHeal();

						if (iHeal > iBestHeal)
						{
							iBestHeal = iHeal;
						}
					}
				}
			}
		}
	}

	iTotalHeal += iBestHeal;
	// XXX

	return iTotalHeal;
}


int CvUnit::healTurns(const CvPlot* pPlot) const
{
	int iHeal;
	int iTurns;

	if (!isHurt())
	{
		return 0;
	}

	iHeal = healRate(pPlot);

	if (iHeal > 0)
	{
		iTurns = (getDamage() / iHeal);

		if ((getDamage() % iHeal) != 0)
		{
			iTurns++;
		}

		return iTurns;
	}
	else
	{
		return MAX_INT;
	}
}


void CvUnit::doHeal()
{
	changeDamage(-(healRate(plot())));
}


bool CvUnit::canAirlift(const CvPlot* pPlot) const
{
	CvCity* pCity;

	if (getDomainType() != DOMAIN_LAND)
	{
		return false;
	}

	if (hasMoved())
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getCurrAirlift() >= pCity->getMaxAirlift())
	{
		return false;
	}

	if (pCity->getTeam() != getTeam())
	{
		return false;
	}

	// build 37 patches (Tigran: "limit airlifts one per human team even if they own 2 air transports"): see CvTeam::isWW2HumanAirliftUsed
	if (isHuman() && GET_TEAM(getTeam()).isWW2HumanAirliftUsed())
	{
		return false;
	}

	return true;
}


bool CvUnit::canAirliftAt(const CvPlot* pPlot, int iX, int iY) const
{
	CvPlot* pTargetPlot;
	CvCity* pTargetCity;

	if (!canAirlift(pPlot))
	{
		return false;
	}

	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	if (!canMoveInto(pTargetPlot))
	{
		return false;
	}

	pTargetCity = pTargetPlot->getPlotCity();

	if (pTargetCity == NULL)
	{
		return false;
	}

	if (pTargetCity->isAirliftTargeted())
	{
		return false;
	}

	if (pTargetCity->getTeam() != getTeam() && !GET_TEAM(pTargetCity->getTeam()).isVassal(getTeam()))
	{
		return false;
	}

	// build 36: no airlift into a city that is cut off from its capital, for anyone
	if (!pTargetCity->isWW2AirliftOpen())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 37 patches; Tigran, 2 Jan 2027: "Or choice two, but Manila residents panic for 3 turns and no
	// airlifts coming"): after a human America chose to fight for MANILA in the Philippine decision, America's team flies no units into
	// MANILA, Aparri, Leyte or Davao until the turn in the tag <WW2_PH_NO_AIRLIFT_UNTIL n> that the event's Python leaves in the game's
	// script data. Cost: a string search only for those four cities.
	if (getTeam() == GET_PLAYER((PlayerTypes)1).getTeam()
		&& ((iX == 49 && (iY == 55 || iY == 60)) || (iX == 53 && (iY == 53 || iY == 49))))
	{
		std::string szData = GC.getGameINLINE().getScriptData();
		std::string::size_type iTag = szData.find("<WW2_PH_NO_AIRLIFT_UNTIL ");
		if (iTag != std::string::npos && GC.getGameINLINE().getGameTurn() < atoi(szData.c_str() + iTag + 25))
		{
			return false;
		}
	}

	// WWII Pacific+ build 29 (Tigran: "Yes block until recapture. We need our quests."): while AI Japan
	// (player 0) has never held Manila (49,55), nobody flies units into it, human or AI. Build 25 blocked only
	// the AI US through turn 40; the build 29b games then flew 22 and 3 units in from turn 43 on, and Manila
	// never fell, so the Guadalcanal and Return to the Philippines quests never started. Once Japan has taken
	// it (isEverOwned), airlifts to a recaptured Manila are normal. Cost: a few compares per airlift test.
	if (iX == 49 && iY == 55 && !pTargetCity->isEverOwned((PlayerTypes)0) && GET_PLAYER((PlayerTypes)0).AI_ww2IsJapanAI())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 31): an AI nation that has just captured a victory city flies combat units
	// there and nothing anywhere else (AI_ww2HoldCity). Workers and Seabees wait: a city takes one airlift a turn.
	// The opening draftees of AI Japan (turns 22-38) still fly to the cities without a defender: with Manila and Batavia
	// taken in those turns this rule stopped nearly all of them, and other units used up Tokyo's one airlift.
	if (!isHuman())
	{
		CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
		if (kOwner.AI_ww2DraftFlyerReserves(this))
		{
			return false;
		}
		bool bDraftee = (getID() == kOwner.AI_ww2DraftFlyer() && GC.getGameINLINE().getGameTurn() <= 38 && kOwner.AI_ww2IsJapanAI());
		// build 31: AI Japan's Midway force needs troops: Tokyo's airlift is theirs, before any captured city
		CvCity* pMidwayPort = bDraftee ? NULL : kOwner.AI_ww2MidwayTroopPort();
		if (pMidwayPort != NULL && pMidwayPort->isWW2AirliftOpen()) // build 36: a cut-off city must not hold up the others
		{
			return (pMidwayPort == pTargetCity && kOwner.AI_ww2IsMidwayAttacker(this));
		}
		CvCity* pHoldCity = bDraftee ? NULL : kOwner.AI_ww2HoldCity(this);
		if (pHoldCity != NULL && pHoldCity->isWW2AirliftOpen() && (pHoldCity != pTargetCity || !canFight()
			|| (pHoldCity == kOwner.AI_ww2MagicMidway() && !kOwner.AI_ww2IsMidwayDefender(this))))
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::airlift(int iX, int iY)
{
	CvCity* pCity;
	CvCity* pTargetCity;
	CvPlot* pTargetPlot;

	if (!canAirliftAt(plot(), iX, iY))
	{
		return false;
	}

	pCity = plot()->getPlotCity();
	FAssert(pCity != NULL);
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	FAssert(pTargetPlot != NULL);
	pTargetCity = pTargetPlot->getPlotCity();
	FAssert(pTargetCity != NULL);
	FAssert(pCity != pTargetCity);

	pCity->changeCurrAirlift(1);
	if (isHuman())
	{
		GET_TEAM(getTeam()).setWW2HumanAirliftUsed(); // build 37 patches: the team's one airlift of this turn
	}
	if (pTargetCity->getMaxAirlift() == 0)
	{
		pTargetCity->setAirliftTargeted(true);
	}

	if (isWW2FukkakuUnit(getUnitType())) // build 30: WW2_Fukkaku.log
	{
		logWW2Fukkaku(this, CvString::format("airlifted to %S (%d,%d)", pTargetCity->getName().GetCString(), pTargetCity->getX_INLINE(), pTargetCity->getY_INLINE()).GetCString());
	}

	// WWII Pacific+ build 22: every airlift by the AI USA goes into WW2_Transports.log (which unit, its AI,
	// from where to where), so an autorun shows whether landing troops reach the front port. One line each.
	if (!isHuman() && getOwnerINLINE() == 1)
	{
		CvWString szWW2Unit = getName();
		CvWString szWW2From = pCity->getName();
		CvWString szWW2To = pTargetCity->getName();
		CvString szWW2Line;
		szWW2Line.Format("turn %d airlift %S unitAI %d from %S (%d,%d) to %S (%d,%d)\n",
			GC.getGameINLINE().getGameTurn(), szWW2Unit.GetCString(), (int)AI_getUnitAIType(),
			szWW2From.GetCString(), pCity->getX_INLINE(), pCity->getY_INLINE(),
			szWW2To.GetCString(), iX, iY);
		gDLL->logMsg("WW2_Transports.log", szWW2Line);
	}
	// build 25: every AI airlift of Japan and the US also goes into WW2_Airlifts.log, with the nation
	// (player 0 Japan, 1 US), so the autorun summary can count Japanese airlifts too. One line each.
	// build 31: every AI nation's (Omsk and Dinjan too).
	if (!isHuman())
	{
		CvWString szWW2Unit = getName();
		CvWString szWW2From = pCity->getName();
		CvWString szWW2To = pTargetCity->getName();
		CvString szWW2Line;
		szWW2Line.Format("turn %d player %d airlift %S unitAI %d level %d from %S (%d,%d) to %S (%d,%d)\n",
			GC.getGameINLINE().getGameTurn(), (int)getOwnerINLINE(), szWW2Unit.GetCString(), (int)AI_getUnitAIType(),
			getLevel(), szWW2From.GetCString(), pCity->getX_INLINE(), pCity->getY_INLINE(),
			szWW2To.GetCString(), iX, iY);
		gDLL->logMsg("WW2_Airlifts.log", szWW2Line);
	}

	finishMoves();

	setXY(pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE());

	return true;
}


bool CvUnit::isNukeVictim(const CvPlot* pPlot, TeamTypes eTeam) const
{
	CvPlot* pLoopPlot;
	int iDX, iDY;

	if (!(GET_TEAM(eTeam).isAlive()))
	{
		return false;
	}

	if (eTeam == getTeam())
	{
		return false;
	}

	for (iDX = -(nukeRange()); iDX <= nukeRange(); iDX++)
	{
		for (iDY = -(nukeRange()); iDY <= nukeRange(); iDY++)
		{
			pLoopPlot	= plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->getTeam() == eTeam)
				{
					return true;
				}

				if (pLoopPlot->plotCheck(PUF_isCombatTeam, eTeam, getTeam()) != NULL)
				{
					return true;
				}
			}
		}
	}

	return false;
}


bool CvUnit::canNuke(const CvPlot* pPlot) const
{
	if (nukeRange() == -1)
	{
		return false;
	}

	return true;
}


bool CvUnit::canNukeAt(const CvPlot* pPlot, int iX, int iY) const
{
	CvPlot* pTargetPlot;
	int iI;

	if (!canNuke(pPlot))
	{
		return false;
	}

	int iDistance = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iX, iY);
	if (iDistance <= nukeRange())
	{
		return false;
	}

	if (airRange() > 0 && iDistance > airRange())
	{
		return false;
	}

	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
		// Dale - NB: A-Bomb START
		if (!((TeamTypes)iI == GET_TEAM(getTeam()).getID()))
		{
			if (isNukeVictim(pTargetPlot, ((TeamTypes)iI)))
			{
				if (!isEnemy((TeamTypes)iI))
				{
					return false;
				}
			}
		}
		// Dale - NB: A-Bomb END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	}

	// WWII in the Pacific+ (Tigranes, build 37 patches): no computer atomic bomb on the Independents' land. In the build 37 civil
	// war autorun (T153) America and the Commonwealth, at peace with everyone else after V-J Day, both bombed Lhasa: the barbarian
	// player is always an enemy, so Tibet was the only target left. Now a target whose blast would reach a tile owned by the
	// Independents (Tibet, or any city of theirs) is refused to the computer; since the unrest of 1945-1949, so is one near their units.
	// People keep the old rule. Cost: the blast's few tiles, only for computer bombs.
	if (!isHuman())
	{
		for (int iDX = -(nukeRange()); iDX <= nukeRange(); iDX++)
		{
			for (int iDY = -(nukeRange()); iDY <= nukeRange(); iDY++)
			{
				CvPlot* pLoopPlot = plotXY(iX, iY, iDX, iDY);
				if (pLoopPlot != NULL && pLoopPlot->isOwned() && GET_PLAYER(pLoopPlot->getOwnerINLINE()).isBarbarian())
				{
					return false;
				}
				// build 37 (Tigran, 2 Jan 2027: "Ban AI from nuking Independents"): their units in the open count too, wherever they
				// stand (the bands of 1945-1949 rise on other nations' land). A few units per tile at most.
				if (pLoopPlot != NULL)
				{
					CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
						if (pLoopUnit != NULL && pLoopUnit->isBarbarian())
						{
							return false;
						}
					}
				}
			}
		}
	}

	return true;
}


// Build 30 fix (game 3: "the US built 4 bombs and dropped none"). They did drop: PythonDbg.log shows three
// detonations (Palembang 33,40; Rangoon 26,58; Phuket 28,50) and one bomb shot down, but WW2_Nuclear.log never
// had a line for a drop, so the summary could not see them. Now every atomic attack writes one line: the target,
// and whether it was shot down by fighters, stopped by nuclear interception or hit. One line per bomb.
extern CvArea* ww2NukeHomeArea(); // CvUnitAI.cpp

// WWII in the Pacific+ (Tigranes, build 36): counts the atomic bombs that fell on Japan's home islands, for
// WW2_AI_NUKE_HOME_FIRST (CvUnitAI.cpp, ww2NukeHomeFirst). Kept in the game's script data, so saves keep their format.
// ww2TakeTag cuts a number kept as <NAME=n> out of the script data and returns it, or -1 when it is not there.
static int ww2TakeTag(std::string& szData, const std::string& szTag)
{
	const std::string::size_type iPos = szData.find(szTag);
	if (iPos == std::string::npos)
	{
		return -1;
	}
	const int iValue = atoi(szData.c_str() + iPos + szTag.size());
	const std::string::size_type iEnd = szData.find(">", iPos);
	szData.erase(iPos, (iEnd == std::string::npos) ? std::string::npos : iEnd - iPos + 1);
	return iValue;
}

// Tigran, 30 Dec 2026: "just one atomic bomb successfully detonated on against island city": the second count, for
// WW2Surrender.py, is of American and British bombs on a home-island city. It is kept at every bomb there, so it still
// counts when the city changes hands or is razed. A game saved before this rule has no such count: it starts from the
// bombs the home-island cities remember (getWW2NukeStrikes; who dropped those is not known). Runs before the explosion.
static void ww2CountHomeBomb(const CvUnit* pBomb, const CvPlot* pTarget)
{
	CvArea* pHome = ww2NukeHomeArea();
	if (pHome == NULL || pTarget->area() != pHome)
	{
		return;
	}
	std::string szData = GC.getGameINLINE().getScriptData();
	const int iAll = std::max(0, ww2TakeTag(szData, "<WW2_HOME_BOMBS=")) + 1;
	int iAllied = ww2TakeTag(szData, "<WW2_ALLIED_HOME_BOMBS=");
	if (iAllied < 0)
	{
		iAllied = 0;
		for (int iP = 0; iP < MAX_PLAYERS; iP++)
		{
			int iLoop;
			for (CvCity* pCity = GET_PLAYER((PlayerTypes)iP).firstCity(&iLoop); pCity != NULL; pCity = GET_PLAYER((PlayerTypes)iP).nextCity(&iLoop))
			{
				if (pCity->area() == pHome)
				{
					iAllied += pCity->plot()->getWW2NukeStrikes();
				}
			}
		}
	}
	const int iCiv = GET_PLAYER(pBomb->getOwnerINLINE()).getCivilizationType();
	if (pTarget->isCity() && (iCiv == GC.getInfoTypeForString("CIVILIZATION_AMERICA", true) || iCiv == GC.getInfoTypeForString("CIVILIZATION_ENGLAND", true)))
	{
		iAllied++;
	}
	szData += CvString::format("<WW2_HOME_BOMBS=%d><WW2_ALLIED_HOME_BOMBS=%d>", iAll, iAllied).GetCString();
	GC.getGameINLINE().setScriptData(szData);

	CvString szLine;
	szLine.Format("turn %d: bombs on the home islands: %d, American or British on a city there: %d\n", GC.getGameINLINE().getGameTurn(), iAll, iAllied);
	gDLL->logMsg("WW2_Nuclear.log", szLine);
}

static void logWW2NukeEvent(const CvUnit* pBomb, const CvPlot* pTarget, const char* szResult)
{
	CvWString szCity = (pTarget->getPlotCity() != NULL) ? CvWString(pTarget->getPlotCity()->getName()) : CvWString(L"open ground");
	CvString szLine;
	szLine.Format("turn %d: player %d atomic bomb %d from %d,%d at %S (%d,%d) owner %d: %s\n", GC.getGameINLINE().getGameTurn(),
		(int)pBomb->getOwnerINLINE(), pBomb->getID(), pBomb->getX_INLINE(), pBomb->getY_INLINE(), szCity.GetCString(),
		pTarget->getX_INLINE(), pTarget->getY_INLINE(), (int)pTarget->getOwnerINLINE(), szResult);
	gDLL->logMsg("WW2_Nuclear.log", szLine);
}

bool CvUnit::nuke(int iX, int iY)
{
	CvPlot* pPlot;
	CvWString szBuffer;
	bool abTeamsAffected[MAX_TEAMS];
	TeamTypes eBestTeam;
	int iBestInterception;
	int iI, iJ, iK;

	if (!canNukeAt(plot(), iX, iY))
	{
		return false;
	}

	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		abTeamsAffected[iI] = isNukeVictim(pPlot, ((TeamTypes)iI));
	}

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (abTeamsAffected[iI])
		{
			if (!isEnemy((TeamTypes)iI))
			{
/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
				// Dale - NB: A-Bomb START
				if (!((TeamTypes)iI == GET_TEAM(getTeam()).getID()))
				{
					CvWW2DiploCause kWW2Cause("an atomic bomb hit its units or cities"); // build 30: WW2_Diplomacy.log
					GET_TEAM(getTeam()).declareWar(((TeamTypes)iI), false, WARPLAN_TOTAL);
				}
				// Dale - NB: A-Bomb END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
			}
		}
	}

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// Dale - NB: A-Bomb START
	if(airBaseCombatStr() != 0)
	{
		ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
		if (interceptTest(pPlot))
		{
			logWW2NukeEvent(this, pPlot, "met by fighters, no drop"); // build 30
			return true;
		}
	}
	// Dale - NB: A-Bomb END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	iBestInterception = 0;
	eBestTeam = NO_TEAM;

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (abTeamsAffected[iI])
		{
			if (GET_TEAM((TeamTypes)iI).getNukeInterception() > iBestInterception)
			{
				iBestInterception = GET_TEAM((TeamTypes)iI).getNukeInterception();
				eBestTeam = ((TeamTypes)iI);
			}
		}
	}

	iBestInterception *= (100 - m_pUnitInfo->getEvasionProbability());
	iBestInterception /= 100;

	setReconPlot(pPlot);

	if (GC.getGameINLINE().getSorenRandNum(100, "Nuke") < iBestInterception)
	{
		for (iI = 0; iI < MAX_PLAYERS; iI++)
		{
			if (GET_PLAYER((PlayerTypes)iI).isAlive())
			{
				szBuffer = gDLL->getText("TXT_KEY_MISC_NUKE_INTERCEPTED", GET_PLAYER(getOwnerINLINE()).getNameKey(), getWW2LogName().GetCString(), GET_TEAM(eBestTeam).getName().GetCString());
				gDLL->getInterfaceIFace()->addMessage(((PlayerTypes)iI), (((PlayerTypes)iI) == getOwnerINLINE()), GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NUKE_INTERCEPTED", MESSAGE_TYPE_MAJOR_EVENT, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			}
		}

		if (pPlot->isActiveVisible(false))
		{
			// Nuke entity mission
			CvMissionDefinition kDefiniton;
			kDefiniton.setMissionTime(GC.getMissionInfo(MISSION_NUKE).getTime() * gDLL->getSecsPerTurn());
			kDefiniton.setMissionType(MISSION_NUKE);
			kDefiniton.setPlot(pPlot);
			kDefiniton.setUnit(BATTLE_UNIT_ATTACKER, this);
			kDefiniton.setUnit(BATTLE_UNIT_DEFENDER, this);

			// Add the intercepted mission (defender is not NULL)
			gDLL->getEntityIFace()->AddMission(&kDefiniton);
		}

		logWW2NukeEvent(this, pPlot, "stopped by nuclear interception"); // build 30
		kill(true);
		return true; // Intercepted!!! (XXX need special event for this...)
	}

	if (pPlot->isActiveVisible(false))
	{
/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
		// Dale - NB: A-Bomb START
		if(airBaseCombatStr() != 0)
		{
			CvAirMissionDefinition kAirMission;

			kAirMission.setMissionTime(GC.getMissionInfo(MISSION_AIRSTRIKE).getTime() * gDLL->getSecsPerTurn());
			kAirMission.setMissionType(MISSION_AIRSTRIKE);
			kAirMission.setPlot(pPlot);
			kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
			kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
			kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
			kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);

			gDLL->getEntityIFace()->AddMission(&kAirMission);
		}
		else
		{
			// Nuke entity mission
			CvMissionDefinition kDefiniton;
			kDefiniton.setMissionTime(GC.getMissionInfo(MISSION_NUKE).getTime() * gDLL->getSecsPerTurn());
			kDefiniton.setMissionType(MISSION_NUKE);
			kDefiniton.setPlot(pPlot);
			kDefiniton.setUnit(BATTLE_UNIT_ATTACKER, this);
			kDefiniton.setUnit(BATTLE_UNIT_DEFENDER, NULL);

			// Add the non-intercepted mission (defender is NULL)
			gDLL->getEntityIFace()->AddMission(&kDefiniton);
		}
		// Dale - NB: A-Bomb END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	}

	setMadeAttack(true);
	setAttackPlot(pPlot, false);
	logWW2NukeEvent(this, pPlot, "dropped"); // build 30
	ww2CountHomeBomb(this, pPlot); // build 36

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (abTeamsAffected[iI])
		{
			GET_TEAM((TeamTypes)iI).changeWarWeariness(getTeam(), 100 * GC.getDefineINT("WW_HIT_BY_NUKE"));
			GET_TEAM(getTeam()).changeWarWeariness(((TeamTypes)iI), 100 * GC.getDefineINT("WW_ATTACKED_WITH_NUKE"));
			GET_TEAM(getTeam()).AI_changeWarSuccess(((TeamTypes)iI), GC.getDefineINT("WAR_SUCCESS_NUKE"));
		}
	}

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (iI != getTeam())
			{
				if (abTeamsAffected[iI])
				{
					for (iJ = 0; iJ < MAX_PLAYERS; iJ++)
					{
						if (GET_PLAYER((PlayerTypes)iJ).isAlive())
						{
							if (GET_PLAYER((PlayerTypes)iJ).getTeam() == ((TeamTypes)iI))
							{
								GET_PLAYER((PlayerTypes)iJ).AI_changeMemoryCount(getOwnerINLINE(), MEMORY_NUKED_US, 1);
							}
						}
					}
				}
				else
				{
					for (iJ = 0; iJ < MAX_TEAMS; iJ++)
					{
						if (GET_TEAM((TeamTypes)iJ).isAlive())
						{
							if (abTeamsAffected[iJ])
							{
								if (GET_TEAM((TeamTypes)iI).isHasMet((TeamTypes)iJ))
								{
									if (GET_TEAM((TeamTypes)iI).AI_getAttitude((TeamTypes)iJ) >= ATTITUDE_CAUTIOUS)
									{
										for (iK = 0; iK < MAX_PLAYERS; iK++)
										{
											if (GET_PLAYER((PlayerTypes)iK).isAlive())
											{
												if (GET_PLAYER((PlayerTypes)iK).getTeam() == ((TeamTypes)iI))
												{
													GET_PLAYER((PlayerTypes)iK).AI_changeMemoryCount(getOwnerINLINE(), MEMORY_NUKED_FRIEND, 1);
												}
											}
										}
										break;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	// XXX some AI should declare war here...

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_NUKE_LAUNCHED", GET_PLAYER(getOwnerINLINE()).getNameKey(), getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(((PlayerTypes)iI), (((PlayerTypes)iI) == getOwnerINLINE()), GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NUKE_EXPLODES", MESSAGE_TYPE_MAJOR_EVENT, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
	}

	if (isSuicide())
	{
		kill(true);
	}

	return true;
}


bool CvUnit::canRecon(const CvPlot* pPlot) const
{
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}

	if (airRange() == 0)
	{
		return false;
	}

	if (m_pUnitInfo->isSuicide())
	{
		return false;
	}

	return true;
}



bool CvUnit::canReconAt(const CvPlot* pPlot, int iX, int iY) const
{
	if (!canRecon(pPlot))
	{
		return false;
	}

	int iDistance = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iX, iY);
	if (iDistance > airRange() || 0 == iDistance)
	{
		return false;
	}

	return true;
}


bool CvUnit::recon(int iX, int iY)
{
	CvPlot* pPlot;

	if (!canReconAt(plot(), iX, iY))
	{
		return false;
	}

	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);

	setReconPlot(pPlot);

	finishMoves();

	// WWII in the Pacific+ (Tigranes, build 16): scouting is risky. WW2_RECON_RISK_PERCENT (10) times out of
	// 100 the plane is hit and loses WW2_RECON_RISK_DAMAGE_PERCENT (25) percent of its full health; a plane
	// already at WW2_RECON_LOST_HEALTH (34) percent health or less (the red part of the bar) is lost instead.
	// The tiles it scouted stay revealed this turn either way. One roll per mission, no loops.
	// Build 36 (Tigran, 30 Dec 2026: "Random damage from scouting must be in red and should discontinue after VJ"): both
	// messages are red, and there is no risk once Japan is defeated, for any nation.
	if (!isWW2JapanDefeated() && rollWW2Chance(getWW2Define("WW2_RECON_RISK_PERCENT", 10), "WW2 recon risk"))
	{
		CvWString szBuffer;
		if (currHitPoints() * 100 <= maxHitPoints() * getWW2Define("WW2_RECON_LOST_HEALTH", 34))
		{
			szBuffer = gDLL->getText("TXT_KEY_WW2_RECON_PLANE_LOST", getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_COMBAT", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			kill(true);
			return true;
		}
		changeDamage((maxHitPoints() * getWW2Define("WW2_RECON_RISK_DAMAGE_PERCENT", 25)) / 100, NO_PLAYER);
		szBuffer = gDLL->getText("TXT_KEY_WW2_RECON_PLANE_HIT", getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_COMBAT", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	}

	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_RECON);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_RECON).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}

	return true;
}


bool CvUnit::canParadrop(const CvPlot* pPlot) const
{
	if (getDropRange() <= 0)
	{
		return false;
	}

	if (hasMoved())
	{
		return false;
	}

	if (!pPlot->isFriendlyCity(*this, true))
	{
		return false;
	}

	return true;
}



bool CvUnit::canParadropAt(const CvPlot* pPlot, int iX, int iY) const
{
	if (!canParadrop(pPlot))
	{
		return false;
	}

	CvPlot* pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (NULL == pTargetPlot || pTargetPlot == pPlot)
	{
		return false;
	}

	if (!pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 27): paratroopers may drop on an enemy Fort that holds only planes
	// (no unit there can defend). The planes are lost or captured as when a city falls (CvUnit::setXY), and the
	// Fort changes hands. Any other tile with a visible enemy unit is still refused.
	bool bWW2PlaneFort = false;
	if (!canCoexistWithEnemyUnit(NO_TEAM) && getDomainType() == DOMAIN_LAND && !pTargetPlot->isCity()
		&& pTargetPlot->getImprovementType() != NO_IMPROVEMENT && pTargetPlot->getImprovementType() == getWW2FortImprovement()
		&& pTargetPlot->isOwned() && GET_TEAM(getTeam()).isAtWar(pTargetPlot->getTeam())
		&& pTargetPlot->isVisibleEnemyUnit(this) && !pTargetPlot->isVisibleEnemyDefender(this))
	{
		bWW2PlaneFort = true;
	}

	if (!canMoveInto(pTargetPlot, bWW2PlaneFort, false, true))
	{
		return false;
	}

	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iX, iY) > getDropRange())
	{
		return false;
	}

	if (!canCoexistWithEnemyUnit(NO_TEAM))
	{
		if (pTargetPlot->isEnemyCity(*this))
		{
			return false;
		}

		if (pTargetPlot->isVisibleEnemyUnit(this) && !bWW2PlaneFort)
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::paradrop(int iX, int iY)
{
	if (!canParadropAt(plot(), iX, iY))
	{
		return false;
	}

	CvPlot* pPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	changeMoves(GC.getMOVE_DENOMINATOR() / 2);
	setMadeAttack(true);

	setXY(pPlot->getX_INLINE(), pPlot->getY_INLINE());

	//check if intercepted
	if(interceptTest(pPlot))
	{
		return true;
	}
	
	//play paradrop animation by itself
	// WWII in the Pacific+ (Tigranes, build 13): Seabees and other non-combat units are flown in, so no parachute animation
	if (pPlot->isActiveVisible(false) && canFight() && m_pUnitInfo->getWorkRate() <= 0)
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_PARADROP);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_PARADROP).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}

	return true;
}


bool CvUnit::canAirBomb(const CvPlot* pPlot) const
{
	if (isWW2DoolittleBomber(this)) // build 30: the Doolittle B-25s fly strategic bombing only
	{
		return false;
	}
/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// Dale - AB: Bombing START
	//if (GC.isDCM_AIR_BOMBING())
	if (GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
	{
		if (isHuman())
		{
			return false;
		}
	}
	// Dale - AB: Bombing END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}

	if (airBombBaseRate() == 0)
	{
		return false;
	}

	if (isMadeAttack())
	{
		return false;
	}

	return true;
}


bool CvUnit::canAirBombAt(const CvPlot* pPlot, int iX, int iY) const
{
	if (isWW2SurpriseHeldFor(this, GC.getMapINLINE().plotINLINE(iX, iY))) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}
	CvCity* pCity;
	CvPlot* pTargetPlot;

	if (!canAirBomb(pPlot))
	{
		return false;
	}

	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}

	if (pTargetPlot->isOwned())
	{
		if (!potentialWarAction(pTargetPlot))
		{
			return false;
		}
	}

	pCity = pTargetPlot->getPlotCity();

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
		// Dale - AB: Bombing START
	if (pTargetPlot->getImprovementType() != NO_IMPROVEMENT)
	{
		if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).isActsAsCity() && pCity == NULL)
		{
			if (GC.getUnitInfo(getUnitType()).getDCMAirBomb4())
			{
				int iCount = 0;
				CvUnit* pUnit = NULL;
				CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
				CvUnit* pLoopUnit;
				while (pUnitNode != NULL)
				{
					pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pPlot->nextUnitNode(pUnitNode);
					if (pLoopUnit->getDomainType() == DOMAIN_SEA && atWar(pLoopUnit->getTeam(), getTeam()))
					{
						iCount++;
					}
				}
				if (iCount > 0)
				{
					return true;
				}
			}
			//DCM HANGAR AIRBOMB START//
			if (GC.getUnitInfo(getUnitType()).getDCMAirBomb6())
			{
				int iCount = 0;
				CvUnit* pUnit = NULL;
				CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
				CvUnit* pLoopUnit;
				while (pUnitNode != NULL)
				{
					pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pPlot->nextUnitNode(pUnitNode);
					
					if (pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
					{
						if (pLoopUnit->getDomainType() == DOMAIN_AIR && atWar(pLoopUnit->getTeam(), getTeam()))
						{
							iCount++;
						}
					}
				}
				if (iCount > 0)
				{
					return true;
				}
			//DCM HANGAR AIRBOMB END
			}
		}
	}
	else if (pCity != NULL)
	{
		if (GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
		{
			int iI, iLoop;
			CvUnit* pLoopUnit;
			for (iI = 0; iI < MAX_PLAYERS; ++iI)
			{
				if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
				{
					for(pLoopUnit = GET_PLAYER((PlayerTypes)iI).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iI).nextUnit(&iLoop))
					{
						if (pLoopUnit->plot() == pTargetPlot)
						{
							if (pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
							{
								if (pLoopUnit->getDomainType() == DOMAIN_AIR)
								{
									return true;
								}
							}
						}
					}
				}
			}
			if (pCity->isBombardable(this))
			{
				return true;
			}
			return false;
		} 
		else 
		{
			if (!(pCity->isBombardable(this)))
			{
				return false;
			}
		}
		// Dale - AB: Bombing END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	}
	else
	{
		if (pTargetPlot->getImprovementType() == NO_IMPROVEMENT)
		{
/*************************************************************************************************/
/**Can bomb routes                        31/12/09                                NotSoGood      */
/**                                                                                              */
/**                                                                                              */
/*************************************************************************************************/
/**Original code start
			return false;
/**Original code end**/
			// WWII in the Pacific+ (build 16): route bombing is always on
			return pTargetPlot->getRouteType() != NO_ROUTE;
/*************************************************************************************************/
/**Can bomb routes                        END                                                    */
/*************************************************************************************************/
		}

		if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).isPermanent())
		{
			return false;
		}

		if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).getAirBombDefense() == -1)
		{
			// WW2 build 30: City Ruins (a destroyed Fort) cannot be bombed, but the road or railroad under them can
			return pTargetPlot->getRouteType() != NO_ROUTE;
		}
	}

	return true;
}


bool CvUnit::airBomb(int iX, int iY)
{
	CvCity* pCity;
	CvPlot* pPlot;
	CvWString szBuffer;
/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// Dale - AB: Bombing START
	int iCount = 0;
	CvUnit* pUnit = NULL;
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	// Dale - AB: Bombing END

	if (!canAirBombAt(plot(), iX, iY))
	{
		return false;
	}

	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);

/*************************************************************************************************/
/**allowes air bombing unowned plots         12/01/10                             NotSoGood      */
/**                                                                                              */
/**                                                                                              */
/*************************************************************************************************/
/**Original code start
	if (!isEnemy(pPlot->getTeam()))
	{
		getGroup()->groupDeclareWar(pPlot, true);
	}

	if (!isEnemy(pPlot->getTeam()))
	{
		return false;
	}
/**Original code end**/
	if (pPlot->isOwned())
	{
		if (!isEnemy(pPlot->getTeam()))
		{
			getGroup()->groupDeclareWar(pPlot, true);
		}

		if (!isEnemy(pPlot->getTeam()))
		{
			return false;
		}
	}
/*************************************************************************************************/
/**allowes air bombing unowned plots              END                                            */
/*************************************************************************************************/
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		return true;
	}
	pCity = pPlot->getPlotCity();
	// RevolutionDCM start - AB Bombing<->BTS interaction bug fix
	if (pPlot->getImprovementType() != NO_IMPROVEMENT)
	{
		if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
		{
			// RevolutionDCM start - vanilla airbomb behaviour
			// WWII in the Pacific+ (build 16): the improvement first, then the route on a later strike
			airBombWW2Tile(pPlot);
			// RevolutionDCM end - vanilla airbomb behaviour
		} 
		else
		// RevolutionDCM end - AB Bombing<->BTS interaction bug fix
		{
			// Dale - AB: AI Bombing START
			//Hangar Airbomb START//
			if (GC.getImprovementInfo(pPlot->getImprovementType()).isActsAsCity() && pCity == NULL)
			{
				bool bWW2RaidFired = false;	// WW2 build 30
				if (GC.getUnitInfo(getUnitType()).getDCMAirBomb4())
				{
					iCount = 0;
					pUnit = NULL;
					pUnitNode = pPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						pLoopUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = pPlot->nextUnitNode(pUnitNode);
						if (pLoopUnit->getDomainType() == DOMAIN_SEA)
						{
							iCount++;
						}
					}
					if (iCount > 0)
					{
						bWW2RaidFired = airBomb4(iX, iY) || bWW2RaidFired;
					}
				}
				//Hangar Airbomb START//
				if (GC.getUnitInfo(getUnitType()).getDCMAirBomb6())
				{
					iCount = 0;
					pUnit = NULL;
					pUnitNode = pPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						pLoopUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = pPlot->nextUnitNode(pUnitNode);
						if (pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
						{
							if (pLoopUnit->getDomainType() == DOMAIN_AIR)
							{
								iCount++;
							}
						}
					}
					if (iCount > 0)
					{
						bWW2RaidFired = airBomb6(iX, iY) || bWW2RaidFired;
					}
				}	
			//Hangar Airbomb END//
				// WW2 build 30 (Tigran, 20 Dec): with no ship or plane there to raid, the bomb falls on the Fort itself
				// (one roll, WW2_FORT_DESTROY_CHANCE); before, it did nothing
				if (!bWW2RaidFired)
				{
					airBombWW2Tile(pPlot);
				}
			}
			else if (pCity == NULL)
			{
				// WWII in the Pacific+ (build 16): any other improvement is bombed as with Airbomb Defenses
				airBombWW2Tile(pPlot);
			}
			// Dale - AB: AI Bombing END
		}
	} 
	else if (pCity == NULL)
	{
		// WWII in the Pacific+ (build 16): a tile with only a road or railroad
		airBombWW2Tile(pPlot);
	}
	else
	{
		// RevolutionDCM start - AB Bombing<->BTS interaction bug fix					
		if (pCity != NULL)
		{
			//if (!GC.isDCM_AIR_BOMBING())
			if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
			{
				// RevolutionDCM start - vanilla airbomb behaviour
				// WWII in the Pacific+ (build 13): the bombard defense also protects against planes
				pCity->changeDefenseModifier(-(airBombCurrRate() * std::max(0, 100 - pCity->getBuildingBombardDefense())) / 100);
				
				szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_DEFENSES_REDUCED_TO", pCity->getNameKey(), pCity->getDefenseModifier(false), getWW2LogName().GetCString());
				gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
				
				szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_DEFENSES_REDUCED_TO", getWW2LogName().GetCString(), pCity->getNameKey(), pCity->getDefenseModifier(false));
				gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE());
				// RevolutionDCM end - vanilla airbomb behaviour
			} 
			else
			{
				// Dale - AB: AI Bombing START
				if(pCity->getPopulation() > 1)
				{
					if (rollWW2Chance(getWW2PopLossChance(this, pCity), "Airbomb population"))
					{
						pCity->changePopulation(-getWW2PopLossAmount(this, pCity));
						szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
						gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
							
						szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB_POP");
						gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
					}
				}
				// Dale - AB: AI Bombing END
			}
		// RevolutionDCM end - AB Bombing<->BTS interaction bug fix
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
		}
	}
	setReconPlot(pPlot);

	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());

	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());

		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}

	if (isSuicide())
	{
		kill(true);
	}

	return true;
}


CvCity* CvUnit::bombardTarget(const CvPlot* pPlot) const
{
	int iBestValue = MAX_INT;
	CvCity* pBestCity = NULL;

	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

		if (pLoopPlot != NULL)
		{
			CvCity* pLoopCity = pLoopPlot->getPlotCity();

			if (pLoopCity != NULL)
			{
				if (pLoopCity->isBombardable(this))
				{
					int iValue = pLoopCity->getDefenseDamage();

					// always prefer cities we are at war with
					if (isEnemy(pLoopCity->getTeam(), pPlot))
					{
						iValue *= 128;
					}

					if (iValue < iBestValue)
					{
						iBestValue = iValue;
						pBestCity = pLoopCity;
					}
				}
			}
		}
	}

	return pBestCity;
}

/************************************************************************************************/
/* DCM                       				START                                               */
/************************************************************************************************/
bool CvUnit::canBombard(const CvPlot* pPlot) const
{
	// Dale - Field Bombard: make sure the unit can bombard start
	//if (GC.isDCM_RANGE_BOMBARD())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD))
	{
		if(getDCMBombRange() < 1)
		{
            return false;
		}
	} 
	else 
	{
		// Dale - Field Bombard: the old....
		if (bombardTarget(pPlot) == NULL)
		{
			return false;
		}
	}
	// Dale - Field Bombard: make sure the unit can bombard end
	if (bombardRate() <= 0)
	{
		return false;
	}

	if (isMadeAttack())
	{
		return false;
	}

	if (isCargo())
	{
		return false;
	}

/************************************************************************************************/
/* DCM 2.0                                                                                      */
/************************************************************************************************/
// Dale - Field Bombard: moved above
//	if (bombardTarget(pPlot) == NULL)
//	{
//		return false;
//	}
/************************************************************************************************/
/* DCM 2.0                                     END                                              */
/************************************************************************************************/

	return true;
}


bool CvUnit::bombard()
{
	CvWW2BombardFire kWW2Fire;	// WW2 build 28: a bombardment, not a counter-battery attack
	CvPlot* pPlot = plot();
	if (!canBombard(pPlot))
	{
		return false;
	}

	CvCity* pBombardCity = bombardTarget(pPlot);
	FAssertMsg(pBombardCity != NULL, "BombardCity is not assigned a valid value");

	// Dale - RB: Bug Fix (RevolutionDCM - just checks for a null value)
	if (pBombardCity != NULL)
	{
		CvPlot* pTargetPlot = pBombardCity->plot();

		if (!isEnemy(pTargetPlot->getTeam()))
		{
			getGroup()->groupDeclareWar(pTargetPlot, true);
		}

		if (!isEnemy(pTargetPlot->getTeam()))
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 13): the city's bombard defense (Fortifications: 50%)
		// now protects against every bombarding unit. Before, ships, planes and artillery all had
		// bIgnoreBuildingDefense, which also skipped the bombard defense, so it never applied.
		int iBombardModifier = -pBombardCity->getBuildingBombardDefense();

		pBombardCity->changeDefenseModifier(-(ww2HealthScaled(bombardRate()) * std::max(0, 100 + iBombardModifier)) / 100);	// WW2 build 28: health

		setMadeAttack(true);
		changeMoves(GC.getMOVE_DENOMINATOR());

		CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_DEFENSES_IN_CITY_REDUCED_TO", pBombardCity->getNameKey(), pBombardCity->getDefenseModifier(false), GET_PLAYER(getOwnerINLINE()).getNameKey());
		gDLL->getInterfaceIFace()->addMessage(pBombardCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pBombardCity->getX_INLINE(), pBombardCity->getY_INLINE(), true, true);

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_REDUCE_CITY_DEFENSES", getWW2LogName().GetCString(), pBombardCity->getNameKey(), pBombardCity->getDefenseModifier(false));
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pBombardCity->getX_INLINE(), pBombardCity->getY_INLINE());

		if (pPlot->isActiveVisible(false))
		{
			CvUnit *pDefender = pBombardCity->plot()->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);

			// Bombard entity mission
			CvMissionDefinition kDefiniton;
			kDefiniton.setMissionTime(GC.getMissionInfo(MISSION_BOMBARD).getTime() * gDLL->getSecsPerTurn());
			kDefiniton.setMissionType(MISSION_BOMBARD);
			kDefiniton.setPlot(pBombardCity->plot());
			kDefiniton.setUnit(BATTLE_UNIT_ATTACKER, this);
			kDefiniton.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
			gDLL->getEntityIFace()->AddMission(&kDefiniton);
		}
	}//DCM Bug Fix END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	return true;
}


bool CvUnit::canPillage(const CvPlot* pPlot) const
{
	if (!(m_pUnitInfo->isPillage()))
	{
		return false;
	}

	if (pPlot->isCity())
	{
		return false;
	}

	if (pPlot->getImprovementType() == NO_IMPROVEMENT)
	{
		if (!(pPlot->isRoute()))
		{
			return false;
		}
	}
	else
	{
		if (GC.getImprovementInfo(pPlot->getImprovementType()).isPermanent())
		{
			return false;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 36; Tigran: "Military units should be able to pillage improvements and roads
	// anywhere on the map, friend, foe, or self alike"): a human player's units need no war for it. Computer players keep
	// the old limits, so that they never wreck their own or a friend's land.
	if (pPlot->isOwned() && !isHuman())
	{
		if (!potentialWarAction(pPlot))
		{
			if ((pPlot->getImprovementType() == NO_IMPROVEMENT) || (pPlot->getOwnerINLINE() != getOwnerINLINE()))
			{
				return false;
			}
		}
	}

	if (!(pPlot->isValidDomainForAction(*this)))
	{
		return false;
	}

	return true;
}


// WWII in the Pacific+ (Tigranes, build 36): one line in WW2_Routes.log for every road or railroad a bomb hits or misses and
// every one pillaged, so a finished game can tell how often it happens. Logging only. Call before the route changes.
static void ww2LogRouteHit(const CvUnit* pUnit, const CvPlot* pPlot, bool bBomb, bool bDestroyed)
{
	CvWString szUnit = pUnit->getName();
	CvWString szNation = GET_PLAYER(pUnit->getOwnerINLINE()).getCivilizationShortDescription();
	CvWString szRoute = GC.getRouteInfo(pPlot->getRouteType()).getDescription();
	CvString szLine;
	szLine.Format("turn %d | %s | %s | %S at (%d,%d), tile of player %d | by player %d %S%s, %S from (%d,%d)",
		GC.getGameINLINE().getGameTurn(), bBomb ? "bomb" : "pillage", bDestroyed ? "DESTROYED" : "missed",
		szRoute.GetCString(), pPlot->getX_INLINE(), pPlot->getY_INLINE(), (int)pPlot->getOwnerINLINE(),
		(int)pUnit->getOwnerINLINE(), szNation.GetCString(), pUnit->isHuman() ? " (human)" : "",
		szUnit.GetCString(), pUnit->getX_INLINE(), pUnit->getY_INLINE());
	gDLL->logMsg("WW2_Routes.log", szLine);
}

// WWII in the Pacific+ (Tigranes, build 37 patches; Tigran, 2 Jan 2027, yes to "Pillage log: one line for each improvement
// destroyed, saying who did it, where and whose tile it was"): one line in WW2_Pillage.log for every improvement a unit
// destroys (pillage, air bomb, bombing of a Fort or Radar Station, spy sabotage). Logging only, and only with logging on.
// Call before the improvement changes.
static void ww2LogImprovementLoss(const CvUnit* pUnit, const CvPlot* pPlot, const char* szHow)
{
	if (pPlot->getImprovementType() == NO_IMPROVEMENT)
	{
		return;
	}
	CvWString szUnit = pUnit->getName();
	CvWString szNation = GET_PLAYER(pUnit->getOwnerINLINE()).getCivilizationShortDescription();
	CvWString szImprovement = GC.getImprovementInfo(pPlot->getImprovementType()).getDescription();
	CvString szLine;
	szLine.Format("turn %d | %s | %S at (%d,%d), tile of player %d | by player %d %S%s, %S from (%d,%d)",
		GC.getGameINLINE().getGameTurn(), szHow, szImprovement.GetCString(), pPlot->getX_INLINE(), pPlot->getY_INLINE(),
		(int)pPlot->getOwnerINLINE(), (int)pUnit->getOwnerINLINE(), szNation.GetCString(), pUnit->isHuman() ? " (human)" : "",
		szUnit.GetCString(), pUnit->getX_INLINE(), pUnit->getY_INLINE());
	gDLL->logMsg("WW2_Pillage.log", szLine);
}

bool CvUnit::pillage()
{
	CvWString szBuffer;
	int iPillageGold;
	long lPillageGold;
	ImprovementTypes eTempImprovement = NO_IMPROVEMENT;
	RouteTypes eTempRoute = NO_ROUTE;
	int iWW2RaiderGold = 0;

	CvPlot* pPlot = plot();

	if (!canPillage(pPlot))
	{
		return false;
	}

	if (pPlot->isOwned() && !isHuman()) // build 36: humans pillage anywhere, see canPillage
	{
		// we should not be calling this without declaring war first, so do not declare war here
		if (!isEnemy(pPlot->getTeam(), pPlot))
		{
			if ((pPlot->getImprovementType() == NO_IMPROVEMENT) || (pPlot->getOwnerINLINE() != getOwnerINLINE()))
			{
				return false;
			}
		}
	}

	if (pPlot->isWater())
	{
		CvUnit* pInterceptor = bestSeaPillageInterceptor(this, GC.getDefineINT("COMBAT_DIE_SIDES") / 2);
		if (NULL != pInterceptor)
		{
			setMadeAttack(false);

			int iWithdrawal = withdrawalProbability();
			changeExtraWithdrawal(-iWithdrawal); // no withdrawal since we are really the defender
			attack(pInterceptor->plot(), false);
			changeExtraWithdrawal(iWithdrawal);

			return false;
		}
	}

	if (pPlot->getImprovementType() != NO_IMPROVEMENT)
	{
		eTempImprovement = pPlot->getImprovementType();

		// WWII in the Pacific+ (Tigranes, build 36): no gold from a nation we are at peace with, or a friend's land could be
		// looted again and again. Its owner still gets the message. Enemy land and land nobody owns pay as before.
		if (pPlot->isOwned() && pPlot->getTeam() != getTeam() && !isEnemy(pPlot->getTeam(), pPlot))
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_IMP_DESTROYED", GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide(), getWW2LogName().GetCString(), getVisualCivAdjective(pPlot->getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pPlot->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
		else if (pPlot->getTeam() != getTeam())
		{
			// Use python to determine pillage amounts...
			lPillageGold = 0;
			
			CyPlot* pyPlot = new CyPlot(pPlot);
			CyUnit* pyUnit = new CyUnit(this);

			CyArgsList argsList;
			argsList.add(gDLL->getPythonIFace()->makePythonObject(pyPlot));	// pass in plot class
			argsList.add(gDLL->getPythonIFace()->makePythonObject(pyUnit));	// pass in unit class

			gDLL->getPythonIFace()->callFunction(PYGameModule, "doPillageGold", argsList.makeFunctionArgs(),&lPillageGold);

			delete pyPlot;	// python fxn must not hold on to this pointer 
			delete pyUnit;	// python fxn must not hold on to this pointer 

			iPillageGold = getWW2InterventionLoot(getOwnerINLINE(), (int)lPillageGold); // build 36: +50% under Interventionism
			iWW2RaiderGold = iPillageGold; // build 30: WW2_Raiders.log

			if (iPillageGold > 0)
			{
				GET_PLAYER(getOwnerINLINE()).changeGold(iPillageGold);

				szBuffer = gDLL->getText("TXT_KEY_MISC_PLUNDERED_GOLD_FROM_IMP", iPillageGold, GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide());
				gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGE", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

				if (pPlot->isOwned())
				{
					szBuffer = gDLL->getText("TXT_KEY_MISC_IMP_DESTROYED", GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide(), getWW2LogName().GetCString(), getVisualCivAdjective(pPlot->getTeam()));
					gDLL->getInterfaceIFace()->addMessage(pPlot->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
				}
			}
		}

		if (isWW2Raider(this)) // build 30: WW2_Raiders.log
		{
			CvWString szImprovement = GC.getImprovementInfo(pPlot->getImprovementType()).getDescription();
			logWW2Raider(this, CvString::format("pillaged %S of player %d, gold %d", szImprovement.GetCString(), (int)pPlot->getOwnerINLINE(), iWW2RaiderGold).GetCString());
		}
		ww2LogImprovementLoss(this, pPlot, "pillage"); // build 37 patches
		pPlot->setImprovementType((ImprovementTypes)(GC.getImprovementInfo(pPlot->getImprovementType()).getImprovementPillage()));
	}
	else if (pPlot->isRoute())
	{
		eTempRoute = pPlot->getRouteType();
		ww2LogRouteHit(this, pPlot, false, true);
		pPlot->setRouteType(NO_ROUTE, true); // XXX downgrade rail???
	}

	changeMoves(GC.getMOVE_DENOMINATOR());

	if (pPlot->isActiveVisible(false))
	{
		// Pillage entity mission
		CvMissionDefinition kDefiniton;
		kDefiniton.setMissionTime(GC.getMissionInfo(MISSION_PILLAGE).getTime() * gDLL->getSecsPerTurn());
		kDefiniton.setMissionType(MISSION_PILLAGE);
		kDefiniton.setPlot(pPlot);
		kDefiniton.setUnit(BATTLE_UNIT_ATTACKER, this);
		kDefiniton.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		gDLL->getEntityIFace()->AddMission(&kDefiniton);
	}

	if (eTempImprovement != NO_IMPROVEMENT || eTempRoute != NO_ROUTE)
	{
		CvEventReporter::getInstance().unitPillage(this, eTempImprovement, eTempRoute, getOwnerINLINE());
	}

	return true;
}


bool CvUnit::canPlunder(const CvPlot* pPlot, bool bTestVisible) const
{
	if (getDomainType() != DOMAIN_SEA)
	{
		return false;
	}

	if (!(m_pUnitInfo->isPillage()))
	{
		return false;
	}

	if (!pPlot->isWater())
	{
		return false;
	}

	if (pPlot->isFreshWater())
	{
		return false;
	}

	if (!pPlot->isValidDomainForAction(*this))
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (pPlot->getTeam() == getTeam())
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::plunder()
{
	CvPlot* pPlot = plot();

	if (!canPlunder(pPlot))
	{
		return false;
	}

	setBlockading(true);

	finishMoves();

	return true;
}


void CvUnit::updatePlunder(int iChange, bool bUpdatePlotGroups)
{
	int iBlockadeRange = GC.getDefineINT("SHIP_BLOCKADE_RANGE");

	bool bOldTradeNet;
	bool bChanged = false;

	for (int iTeam = 0; iTeam < MAX_TEAMS; ++iTeam)
	{
		if (isEnemy((TeamTypes)iTeam))
		{
			for (int i = -iBlockadeRange; i <= iBlockadeRange; ++i)
			{
				for (int j = -iBlockadeRange; j <= iBlockadeRange; ++j)
				{
					CvPlot* pLoopPlot = ::plotXY(getX_INLINE(), getY_INLINE(), i, j);

					if (NULL != pLoopPlot && pLoopPlot->isWater() && pLoopPlot->area() == area())
					{
						if (!bChanged)
						{
							bOldTradeNet = pLoopPlot->isTradeNetwork((TeamTypes)iTeam);
						}

						pLoopPlot->changeBlockadedCount((TeamTypes)iTeam, iChange);

						if (!bChanged)
						{
							bChanged = (bOldTradeNet != pLoopPlot->isTradeNetwork((TeamTypes)iTeam));
						}
					}
				}
			}
		}
	}

	if (bChanged)
	{
		gDLL->getInterfaceIFace()->setDirty(BlockadedPlots_DIRTY_BIT, true);

		if (bUpdatePlotGroups)
		{
			GC.getGameINLINE().updatePlotGroups();
		}
	}
}


int CvUnit::sabotageCost(const CvPlot* pPlot) const
{
	return GC.getDefineINT("BASE_SPY_SABOTAGE_COST");
}


// XXX compare with destroy prob...
int CvUnit::sabotageProb(const CvPlot* pPlot, ProbabilityTypes eProbStyle) const
{
	CvPlot* pLoopPlot;
	int iDefenseCount;
	int iCounterSpyCount;
	int iProb;
	int iI;

	iProb = 0; // XXX

	if (pPlot->isOwned())
	{
		iDefenseCount = pPlot->plotCount(PUF_canDefend, -1, -1, NO_PLAYER, pPlot->getTeam());
		iCounterSpyCount = pPlot->plotCount(PUF_isCounterSpy, -1, -1, NO_PLAYER, pPlot->getTeam());

		for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

			if (pLoopPlot != NULL)
			{
				iCounterSpyCount += pLoopPlot->plotCount(PUF_isCounterSpy, -1, -1, NO_PLAYER, pPlot->getTeam());
			}
		}
	}
	else
	{
		iDefenseCount = 0;
		iCounterSpyCount = 0;
	}

	if (eProbStyle == PROBABILITY_HIGH)
	{
		iCounterSpyCount = 0;
	}

	iProb += (40 / (iDefenseCount + 1)); // XXX

	if (eProbStyle != PROBABILITY_LOW)
	{
		iProb += (50 / (iCounterSpyCount + 1)); // XXX
	}

	return iProb;
}


bool CvUnit::canSabotage(const CvPlot* pPlot, bool bTestVisible) const
{
	if (!(m_pUnitInfo->isSabotage()))
	{
		return false;
	}

	if (pPlot->getTeam() == getTeam())
	{
		return false;
	}

	if (pPlot->isCity())
	{
		return false;
	}

	if (pPlot->getImprovementType() == NO_IMPROVEMENT)
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (GET_PLAYER(getOwnerINLINE()).getGold() < sabotageCost(pPlot))
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::sabotage()
{
	CvCity* pNearestCity;
	CvPlot* pPlot;
	CvWString szBuffer;
	bool bCaught;

	if (!canSabotage(plot()))
	{
		return false;
	}

	pPlot = plot();

	bCaught = (GC.getGameINLINE().getSorenRandNum(100, "Spy: Sabotage") > sabotageProb(pPlot));

	GET_PLAYER(getOwnerINLINE()).changeGold(-(sabotageCost(pPlot)));

	if (!bCaught)
	{
		ww2LogImprovementLoss(this, pPlot, "sabotage"); // build 37 patches
		pPlot->setImprovementType((ImprovementTypes)(GC.getImprovementInfo(pPlot->getImprovementType()).getImprovementPillage()));

		finishMoves();

		pNearestCity = GC.getMapINLINE().findCity(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pPlot->getOwnerINLINE(), NO_TEAM, false);

		if (pNearestCity != NULL)
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_SPY_SABOTAGED", getWW2LogName().GetCString(), pNearestCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_SABOTAGE", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			if (pPlot->isOwned())
			{
				szBuffer = gDLL->getText("TXT_KEY_MISC_SABOTAGE_NEAR", pNearestCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(pPlot->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_SABOTAGE", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			}
		}

		if (pPlot->isActiveVisible(false))
		{
			NotifyEntity(MISSION_SABOTAGE);
		}
	}
	else
	{
		if (pPlot->isOwned())
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_SPY_CAUGHT_AND_KILLED", GET_PLAYER(getOwnerINLINE()).getCivilizationAdjective(), getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pPlot->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSE", MESSAGE_TYPE_INFO);
		}

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_SPY_CAUGHT", getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSED", MESSAGE_TYPE_INFO);

		if (plot()->isActiveVisible(false))
		{
			NotifyEntity(MISSION_SURRENDER);
		}

		if (pPlot->isOwned())
		{
			if (!isEnemy(pPlot->getTeam(), pPlot))
			{
				GET_PLAYER(pPlot->getOwnerINLINE()).AI_changeMemoryCount(getOwnerINLINE(), MEMORY_SPY_CAUGHT, 1);
			}
		}

		kill(true, pPlot->getOwnerINLINE());
	}

	return true;
}


int CvUnit::destroyCost(const CvPlot* pPlot) const
{
	CvCity* pCity;
	bool bLimited;

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return 0;
	}

	bLimited = false;

	if (pCity->isProductionUnit())
	{
		bLimited = isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo(pCity->getProductionUnit()).getUnitClassType()));
	}
	else if (pCity->isProductionBuilding())
	{
		bLimited = isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pCity->getProductionBuilding()).getBuildingClassType()));
	}
	else if (pCity->isProductionProject())
	{
		bLimited = isLimitedProject(pCity->getProductionProject());
	}

	return (GC.getDefineINT("BASE_SPY_DESTROY_COST") + (pCity->getProduction() * ((bLimited) ? GC.getDefineINT("SPY_DESTROY_COST_MULTIPLIER_LIMITED") : GC.getDefineINT("SPY_DESTROY_COST_MULTIPLIER"))));
}


int CvUnit::destroyProb(const CvPlot* pPlot, ProbabilityTypes eProbStyle) const
{
	CvCity* pCity;
	CvPlot* pLoopPlot;
	int iDefenseCount;
	int iCounterSpyCount;
	int iProb;
	int iI;

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return 0;
	}

	iProb = 0; // XXX

	iDefenseCount = pPlot->plotCount(PUF_canDefend, -1, -1, NO_PLAYER, pPlot->getTeam());

	iCounterSpyCount = pPlot->plotCount(PUF_isCounterSpy, -1, -1, NO_PLAYER, pPlot->getTeam());

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

		if (pLoopPlot != NULL)
		{
			iCounterSpyCount += pLoopPlot->plotCount(PUF_isCounterSpy, -1, -1, NO_PLAYER, pPlot->getTeam());
		}
	}

	if (eProbStyle == PROBABILITY_HIGH)
	{
		iCounterSpyCount = 0;
	}

	iProb += (25 / (iDefenseCount + 1)); // XXX

	if (eProbStyle != PROBABILITY_LOW)
	{
		iProb += (50 / (iCounterSpyCount + 1)); // XXX
	}

	iProb += std::min(25, pCity->getProductionTurnsLeft()); // XXX

	return iProb;
}


bool CvUnit::canDestroy(const CvPlot* pPlot, bool bTestVisible) const
{
	CvCity* pCity;

	if (!(m_pUnitInfo->isDestroy()))
	{
		return false;
	}

	if (pPlot->getTeam() == getTeam())
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getProduction() == 0)
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (GET_PLAYER(getOwnerINLINE()).getGold() < destroyCost(pPlot))
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::destroy()
{
	CvCity* pCity;
	CvWString szBuffer;
	bool bCaught;

	if (!canDestroy(plot()))
	{
		return false;
	}

	bCaught = (GC.getGameINLINE().getSorenRandNum(100, "Spy: Destroy") > destroyProb(plot()));

	pCity = plot()->getPlotCity();
	FAssertMsg(pCity != NULL, "City is not assigned a valid value");

	GET_PLAYER(getOwnerINLINE()).changeGold(-(destroyCost(plot())));

	if (!bCaught)
	{
		pCity->setProduction(pCity->getProduction() / 2);

		finishMoves();

		szBuffer = gDLL->getText("TXT_KEY_MISC_SPY_DESTROYED_PRODUCTION", getWW2LogName().GetCString(), pCity->getProductionNameKey(), pCity->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_DESTROY", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE());

		szBuffer = gDLL->getText("TXT_KEY_MISC_CITY_PRODUCTION_DESTROYED", pCity->getProductionNameKey(), pCity->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_DESTROY", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

		if (plot()->isActiveVisible(false))
		{
			NotifyEntity(MISSION_DESTROY);
		}
	}
	else
	{
		szBuffer = gDLL->getText("TXT_KEY_MISC_SPY_CAUGHT_AND_KILLED", GET_PLAYER(getOwnerINLINE()).getCivilizationAdjective(), getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSE", MESSAGE_TYPE_INFO);

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_SPY_CAUGHT", getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSED", MESSAGE_TYPE_INFO);

		if (plot()->isActiveVisible(false))
		{
			NotifyEntity(MISSION_SURRENDER);
		}

		if (!isEnemy(pCity->getTeam()))
		{
			GET_PLAYER(pCity->getOwnerINLINE()).AI_changeMemoryCount(getOwnerINLINE(), MEMORY_SPY_CAUGHT, 1);
		}

		kill(true, pCity->getOwnerINLINE());
	}

	return true;
}


int CvUnit::stealPlansCost(const CvPlot* pPlot) const
{
	CvCity* pCity;

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return 0;
	}

	return (GC.getDefineINT("BASE_SPY_STEAL_PLANS_COST") + ((GET_TEAM(pCity->getTeam()).getTotalLand() + GET_TEAM(pCity->getTeam()).getTotalPopulation()) * GC.getDefineINT("SPY_STEAL_PLANS_COST_MULTIPLIER")));
}


// XXX compare with destroy prob...
int CvUnit::stealPlansProb(const CvPlot* pPlot, ProbabilityTypes eProbStyle) const
{
	CvCity* pCity;
	CvPlot* pLoopPlot;
	int iDefenseCount;
	int iCounterSpyCount;
	int iProb;
	int iI;

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return 0;
	}

	iProb = ((pCity->isGovernmentCenter()) ? 20 : 0); // XXX

	iDefenseCount = pPlot->plotCount(PUF_canDefend, -1, -1, NO_PLAYER, pPlot->getTeam());

	iCounterSpyCount = pPlot->plotCount(PUF_isCounterSpy, -1, -1, NO_PLAYER, pPlot->getTeam());

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

		if (pLoopPlot != NULL)
		{
			iCounterSpyCount += pLoopPlot->plotCount(PUF_isCounterSpy, -1, -1, NO_PLAYER, pPlot->getTeam());
		}
	}

	if (eProbStyle == PROBABILITY_HIGH)
	{
		iCounterSpyCount = 0;
	}

	iProb += (20 / (iDefenseCount + 1)); // XXX

	if (eProbStyle != PROBABILITY_LOW)
	{
		iProb += (50 / (iCounterSpyCount + 1)); // XXX
	}

	return iProb;
}


bool CvUnit::canStealPlans(const CvPlot* pPlot, bool bTestVisible) const
{
	CvCity* pCity;

	if (!(m_pUnitInfo->isStealPlans()))
	{
		return false;
	}

	if (pPlot->getTeam() == getTeam())
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (GET_PLAYER(getOwnerINLINE()).getGold() < stealPlansCost(pPlot))
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::stealPlans()
{
	CvCity* pCity;
	CvWString szBuffer;
	bool bCaught;

	if (!canStealPlans(plot()))
	{
		return false;
	}

	bCaught = (GC.getGameINLINE().getSorenRandNum(100, "Spy: Steal Plans") > stealPlansProb(plot()));

	pCity = plot()->getPlotCity();
	FAssertMsg(pCity != NULL, "City is not assigned a valid value");

	GET_PLAYER(getOwnerINLINE()).changeGold(-(stealPlansCost(plot())));

	if (!bCaught)
	{
		GET_TEAM(getTeam()).changeStolenVisibilityTimer(pCity->getTeam(), 2);

		finishMoves();

		szBuffer = gDLL->getText("TXT_KEY_MISC_SPY_STOLE_PLANS", getWW2LogName().GetCString(), pCity->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_STEALPLANS", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE());

		szBuffer = gDLL->getText("TXT_KEY_MISC_PLANS_STOLEN", pCity->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_STEALPLANS", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

		if (plot()->isActiveVisible(false))
		{
			NotifyEntity(MISSION_STEAL_PLANS);
		}
	}
	else
	{
		szBuffer = gDLL->getText("TXT_KEY_MISC_SPY_CAUGHT_AND_KILLED", GET_PLAYER(getOwnerINLINE()).getCivilizationAdjective(), getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSE", MESSAGE_TYPE_INFO);

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_SPY_CAUGHT", getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSED", MESSAGE_TYPE_INFO);

		if (plot()->isActiveVisible(false))
		{
			NotifyEntity(MISSION_SURRENDER);
		}

		if (!isEnemy(pCity->getTeam()))
		{
			GET_PLAYER(pCity->getOwnerINLINE()).AI_changeMemoryCount(getOwnerINLINE(), MEMORY_SPY_CAUGHT, 1);
		}

		kill(true, pCity->getOwnerINLINE());
	}

	return true;
}


bool CvUnit::canFound(const CvPlot* pPlot, bool bTestVisible) const
{
	if (!isFound())
	{
		return false;
	}

	if (!(GET_PLAYER(getOwnerINLINE()).canFound(pPlot->getX_INLINE(), pPlot->getY_INLINE(), bTestVisible)))
	{
		return false;
	}

	return true;
}


bool CvUnit::found()
{
	if (!canFound(plot()))
	{
		return false;
	}

	if (GC.getGameINLINE().getActivePlayer() == getOwnerINLINE())
	{
		gDLL->getInterfaceIFace()->lookAt(plot()->getPoint(), CAMERALOOKAT_NORMAL);
	}

	GET_PLAYER(getOwnerINLINE()).found(getX_INLINE(), getY_INLINE());

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_FOUND);
	}

	kill(true);

	return true;
}


bool CvUnit::canSpread(const CvPlot* pPlot, ReligionTypes eReligion, bool bTestVisible) const
{
	CvCity* pCity;

	if (GC.getUSE_USE_CANNOT_SPREAD_RELIGION_CALLBACK())
	{
		CyArgsList argsList;
		argsList.add(getOwnerINLINE());
		argsList.add(getID());
		argsList.add((int) eReligion);
		argsList.add(pPlot->getX());
		argsList.add(pPlot->getY());
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "cannotSpreadReligion", argsList.makeFunctionArgs(), &lResult);
		if (lResult > 0)
		{
			return false;
		}
	}

	if (eReligion == NO_RELIGION)
	{
		return false;
	}

	if (m_pUnitInfo->getReligionSpreads(eReligion) <= 0)
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->isHasReligion(eReligion))
	{
		return false;
	}

	if (!canEnterArea(pPlot->getTeam(), pPlot->area()))
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (pCity->getTeam() != getTeam())
		{
			if (GET_PLAYER(pCity->getOwnerINLINE()).isNoNonStateReligionSpread())
			{
				if (eReligion != GET_PLAYER(pCity->getOwnerINLINE()).getStateReligion())
				{
					return false;
				}
			}
		}
	}

	return true;
}


bool CvUnit::spread(ReligionTypes eReligion)
{
	CvCity* pCity;
	CvWString szBuffer;
	int iSpreadProb;

	if (!canSpread(plot(), eReligion))
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		iSpreadProb = m_pUnitInfo->getReligionSpreads(eReligion);

		if (pCity->getTeam() != getTeam())
		{
			iSpreadProb /= 2;
		}

		bool bSuccess;

		iSpreadProb += (((GC.getNumReligionInfos() - pCity->getReligionCount()) * (100 - iSpreadProb)) / GC.getNumReligionInfos());

		if (GC.getGameINLINE().getSorenRandNum(100, "Unit Spread Religion") < iSpreadProb)
		{
			pCity->setHasReligion(eReligion, true, true, false);
			bSuccess = true;
		}
		else
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_RELIGION_FAILED_TO_SPREAD", getWW2LogName().GetCString(), GC.getReligionInfo(eReligion).getChar(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NOSPREAD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE());
			bSuccess = false;
		}

		// Python Event
		CvEventReporter::getInstance().unitSpreadReligionAttempt(this, eReligion, bSuccess);
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_SPREAD);
	}

	kill(true);

	return true;
}


bool CvUnit::canSpreadCorporation(const CvPlot* pPlot, CorporationTypes eCorporation, bool bTestVisible) const
{
	if (NO_CORPORATION == eCorporation)
	{
		return false;
	}

	if (!GET_PLAYER(getOwnerINLINE()).isActiveCorporation(eCorporation))
	{
		return false;
	}

	if (m_pUnitInfo->getCorporationSpreads(eCorporation) <= 0)
	{
		return false;
	}

	CvCity* pCity = pPlot->getPlotCity();

	if (NULL == pCity)
	{
		return false;
	}

	if (pCity->isHasCorporation(eCorporation))
	{
		return false;
	}

	if (!canEnterArea(pPlot->getTeam(), pPlot->area()))
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (!GET_PLAYER(pCity->getOwnerINLINE()).isActiveCorporation(eCorporation))
		{
			return false;
		}

		for (int iCorporation = 0; iCorporation < GC.getNumCorporationInfos(); ++iCorporation)
		{
			if (pCity->isHeadquarters((CorporationTypes)iCorporation))
			{
				if (GC.getGameINLINE().isCompetingCorporation((CorporationTypes)iCorporation, eCorporation))
				{
					return false;
				}
			}
		}

		bool bValid = false;
		for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
		{
			BonusTypes eBonus = (BonusTypes)GC.getCorporationInfo(eCorporation).getPrereqBonus(i);
			if (NO_BONUS != eBonus)
			{
				if (pCity->hasBonus(eBonus))
				{
					bValid = true;
					break;
				}
			}
		}

		if (!bValid)
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 36): corporations that use cereals spread only to cities with Phosphate
		if (isWW2PhosphateCorporation(eCorporation) && getWW2PhosphateBonus() != NO_BONUS && !pCity->hasBonus(getWW2PhosphateBonus()))
		{
			return false;
		}

		if (GET_PLAYER(getOwnerINLINE()).getGold() < spreadCorporationCost(eCorporation, pCity))
		{
			return false;
		}
	}

	return true;
}

int CvUnit::spreadCorporationCost(CorporationTypes eCorporation, CvCity* pCity) const
{
	int iCost = std::max(0, GC.getCorporationInfo(eCorporation).getSpreadCost() * (100 + GET_PLAYER(getOwnerINLINE()).calculateInflationRate()));
	iCost /= 100;

	if (NULL != pCity)
	{
		if (getTeam() != pCity->getTeam() && !GET_TEAM(pCity->getTeam()).isVassal(getTeam()))
		{
			iCost *= GC.getDefineINT("CORPORATION_FOREIGN_SPREAD_COST_PERCENT");
			iCost /= 100;
		}

		for (int iCorp = 0; iCorp < GC.getNumCorporationInfos(); ++iCorp)
		{
			if (iCorp != eCorporation)
			{
				if (pCity->isActiveCorporation((CorporationTypes)iCorp))
				{
					if (GC.getGameINLINE().isCompetingCorporation(eCorporation, (CorporationTypes)iCorp))
					{
						iCost *= 100 + GC.getCorporationInfo((CorporationTypes)iCorp).getSpreadFactor();
						iCost /= 100;
					}
				}
			}
		}
	}

	return iCost;
}

bool CvUnit::spreadCorporation(CorporationTypes eCorporation)
{
	int iSpreadProb;

	if (!canSpreadCorporation(plot(), eCorporation))
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();

	if (NULL != pCity)
	{
		GET_PLAYER(getOwnerINLINE()).changeGold(-spreadCorporationCost(eCorporation, pCity));

		iSpreadProb = m_pUnitInfo->getCorporationSpreads(eCorporation);

		if (pCity->getTeam() != getTeam())
		{
			iSpreadProb /= 2;
		}

		iSpreadProb += (((GC.getNumCorporationInfos() - pCity->getCorporationCount()) * (100 - iSpreadProb)) / GC.getNumCorporationInfos());

		if (GC.getGameINLINE().getSorenRandNum(100, "Unit Spread Corporation") < iSpreadProb)
		{
			pCity->setHasCorporation(eCorporation, true, true, false);
		}
		else
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_CORPORATION_FAILED_TO_SPREAD", getWW2LogName().GetCString(), GC.getCorporationInfo(eCorporation).getChar(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NOSPREAD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE());
		}
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_SPREAD_CORPORATION);
	}

	kill(true);

	return true;
}


bool CvUnit::canJoin(const CvPlot* pPlot, SpecialistTypes eSpecialist) const
{
	CvCity* pCity;

	if (eSpecialist == NO_SPECIALIST)
	{
		return false;
	}

	if (!(m_pUnitInfo->getGreatPeoples(eSpecialist)))
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (!(pCity->canJoin()))
	{
		return false;
	}

	if (pCity->getTeam() != getTeam())
	{
		return false;
	}

	if (isDelayedDeath())
	{
		return false;
	}

	return true;
}


bool CvUnit::join(SpecialistTypes eSpecialist)
{
	CvCity* pCity;

	if (!canJoin(plot(), eSpecialist))
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		pCity->changeFreeSpecialistCount(eSpecialist, 1);
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_JOIN);
	}

	kill(true);

	return true;
}


bool CvUnit::canConstruct(const CvPlot* pPlot, BuildingTypes eBuilding, bool bTestVisible) const
{
	CvCity* pCity;

	if (eBuilding == NO_BUILDING)
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (getTeam() != pCity->getTeam())
	{
		return false;
	}

	if (pCity->getNumRealBuilding(eBuilding) > 0)
	{
		return false;
	}

	if (!(m_pUnitInfo->getForceBuildings(eBuilding)))
	{
		if (!(m_pUnitInfo->getBuildings(eBuilding)))
		{
			return false;
		}

		if (!(pCity->canConstruct(eBuilding, false, bTestVisible, true)))
		{
			return false;
		}

		// WWII in the Pacific+ (build 30; Tigran, 19 Dec: Tunnel Complexes "require Fatatisism civic"): the
		// Tunnel Complex needs the owner in Fanaticism (CIVIC_THEOCRACY); the button still shows without it.
		static int iWW2Tunnel = -2;
		static int iWW2Fanaticism = -2;
		if (iWW2Tunnel == -2)
		{
			iWW2Tunnel = GC.getInfoTypeForString("BUILDING_TUNNEL_COMPLEX", true);
			iWW2Fanaticism = GC.getInfoTypeForString("CIVIC_THEOCRACY", true);
		}
		if (!bTestVisible && eBuilding == (BuildingTypes)iWW2Tunnel && iWW2Fanaticism >= 0 && !GET_PLAYER(getOwnerINLINE()).isCivic((CivicTypes)iWW2Fanaticism))
		{
			return false;
		}
	}

	if (isDelayedDeath())
	{
		return false;
	}

	return true;
}


bool CvUnit::construct(BuildingTypes eBuilding)
{
	CvCity* pCity;

	if (!canConstruct(plot(), eBuilding))
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		pCity->setNumRealBuilding(eBuilding, pCity->getNumRealBuilding(eBuilding) + 1);

		CvEventReporter::getInstance().buildingBuilt(pCity, eBuilding);
	}

	if (isWW2FukkakuUnit(getUnitType())) // build 30: WW2_Fukkaku.log
	{
		logWW2Fukkaku(this, CvString::format("builds %s and is used up", GC.getBuildingInfo(eBuilding).getType()).GetCString());
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_CONSTRUCT);
	}

	if (isWW2WorkerUnit(this)) // build 32: WW2_Workers.log
	{
		noteWW2WorkerReason(this, WW2_WORKER_LOST, CvString::format("used up: builds %s", GC.getBuildingInfo(eBuilding).getType()));
	}

	kill(true);

	return true;
}


TechTypes CvUnit::getDiscoveryTech() const
{
	return ::getDiscoveryTech(getUnitType(), getOwnerINLINE());
}


int CvUnit::getDiscoverResearch(TechTypes eTech) const
{
	int iResearch;

	iResearch = (m_pUnitInfo->getBaseDiscover() + (m_pUnitInfo->getDiscoverMultiplier() * GET_TEAM(getTeam()).getTotalPopulation()));

	iResearch *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getUnitDiscoverPercent();
	iResearch /= 100;

    if (eTech != NO_TECH)
    {
        iResearch = std::min(GET_TEAM(getTeam()).getResearchLeft(eTech), iResearch);
    }

	return std::max(0, iResearch);
}


bool CvUnit::canDiscover(const CvPlot* pPlot) const
{
	TechTypes eTech;

	eTech = getDiscoveryTech();

	if (eTech == NO_TECH)
	{
		return false;
	}

	if (getDiscoverResearch(eTech) == 0)
	{
		return false;
	}

	if (isDelayedDeath())
	{
		return false;
	}

	return true;
}


bool CvUnit::discover()
{
	TechTypes eDiscoveryTech;

	if (!canDiscover(plot()))
	{
		return false;
	}

	eDiscoveryTech = getDiscoveryTech();
	FAssertMsg(eDiscoveryTech != NO_TECH, "DiscoveryTech is not assigned a valid value");

	GET_TEAM(getTeam()).changeResearchProgress(eDiscoveryTech, getDiscoverResearch(eDiscoveryTech), getOwnerINLINE());

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_DISCOVER);
	}

	kill(true);

	return true;
}


int CvUnit::getMaxHurryProduction(CvCity* pCity) const
{
	int iProduction;

	iProduction = (m_pUnitInfo->getBaseHurry() + (m_pUnitInfo->getHurryMultiplier() * pCity->getPopulation()));

	iProduction *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getUnitHurryPercent();
	iProduction /= 100;

	return std::max(0, iProduction);
}


int CvUnit::getHurryProduction(const CvPlot* pPlot) const
{
	CvCity* pCity;
	int iProduction;

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return 0;
	}

	iProduction = getMaxHurryProduction(pCity);

	iProduction = std::min(pCity->productionLeft(), iProduction);

	return std::max(0, iProduction);
}


// WWII in the Pacific+ (build 30, Tigran): the Allied POW (UNITCLASS_POW) rushes production as labour.
bool CvUnit::isWW2PowLabour() const
{
	static int iWW2PowClass = -2;
	if (iWW2PowClass == -2)
	{
		iWW2PowClass = GC.getInfoTypeForString("UNITCLASS_POW", true);
	}
	return (iWW2PowClass >= 0 && getUnitClassType() == (UnitClassTypes)iWW2PowClass);
}

bool CvUnit::canHurry(const CvPlot* pPlot, bool bTestVisible) const
{
	if (isDelayedDeath())
	{
		return false;
	}

	CvCity* pCity;

	if (getHurryProduction(pPlot) == 0)
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	// WWII in the Pacific+ (build 30, Tigran: "Split them"): a POW has its own Rush Production action, so the Great
	// Engineer's Hurry Production keeps its stock button and name.
	if (isWW2PowLabour())
	{
		return false;
	}

	if (pCity->getProductionTurnsLeft() == 1)
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (!(pCity->isProductionBuilding()))
		{
			return false;
		}
	}

	return true;
}

// Build 33: scrapped (Tigran, 25 Dec 2026). The POW's iBaseHurry is 0, so this always returns false.
// WWII in the Pacific+ (build 30, Tigran): Rush Production, the Allied POW's own action (MISSION_WW2_RUSH_PRODUCTION).
// Same as the stock hurry (buildings only, wonders too, never a unit or project; the amount is getHurryProduction),
// but only in the POW owner's own city and only one POW per city per turn.
bool CvUnit::canWW2RushProduction(const CvPlot* pPlot, bool bTestVisible) const
{
	if (isDelayedDeath() || !isWW2PowLabour())
	{
		return false;
	}

	if (getHurryProduction(pPlot) == 0)
	{
		return false;
	}

	CvCity* pCity = pPlot->getPlotCity();
	if (pCity == NULL || pCity->getOwnerINLINE() != getOwnerINLINE())
	{
		return false;
	}

	if (pCity->getProductionTurnsLeft() == 1)
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (!(pCity->isProductionBuilding()) || pCity->isWW2PowRushedThisTurn())
		{
			return false;
		}
	}

	return true;
}

bool CvUnit::ww2RushProduction()
{
	if (!canWW2RushProduction(plot()))
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();
	if (pCity != NULL)
	{
		pCity->changeProduction(getHurryProduction(plot()));
		pCity->setWW2PowRushedThisTurn();
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_WW2_RUSH_PRODUCTION);
	}

	if (isWW2WorkerUnit(this)) // build 32: WW2_Workers.log
	{
		noteWW2WorkerReason(this, WW2_WORKER_LOST, "used up: Rush Production");
	}

	kill(true);

	return true;
}


bool CvUnit::hurry()
{
	CvCity* pCity;

	if (!canHurry(plot()))
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		pCity->changeProduction(getHurryProduction(plot()));
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_HURRY);
	}

	kill(true);

	return true;
}


int CvUnit::getTradeGold(const CvPlot* pPlot) const
{
	CvCity* pCapitalCity;
	CvCity* pCity;
	int iGold;

	pCity = pPlot->getPlotCity();
	pCapitalCity = GET_PLAYER(getOwnerINLINE()).getCapitalCity();

	if (pCity == NULL)
	{
		return 0;
	}

	iGold = (m_pUnitInfo->getBaseTrade() + (m_pUnitInfo->getTradeMultiplier() * ((pCapitalCity != NULL) ? pCity->calculateTradeProfit(pCapitalCity) : 0)));

	iGold *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getUnitTradePercent();
	iGold /= 100;

	return std::max(0, iGold);
}


bool CvUnit::canTrade(const CvPlot* pPlot, bool bTestVisible) const
{
	if (isDelayedDeath())
	{
		return false;
	}

	CvCity* pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (getTradeGold(pPlot) == 0)
	{
		return false;
	}

	if (!canEnterArea(pPlot->getTeam(), pPlot->area()))
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (pCity->getTeam() == getTeam())
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::trade()
{
	if (!canTrade(plot()))
	{
		return false;
	}

	GET_PLAYER(getOwnerINLINE()).changeGold(getTradeGold(plot()));

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_TRADE);
	}

	kill(true);

	return true;
}


int CvUnit::getGreatWorkCulture(const CvPlot* pPlot) const
{
	int iCulture;

	iCulture = m_pUnitInfo->getGreatWorkCulture();

	iCulture *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getUnitGreatWorkPercent();
	iCulture /= 100;

	return std::max(0, iCulture);
}


bool CvUnit::canGreatWork(const CvPlot* pPlot) const
{
	if (isDelayedDeath())
	{
		return false;
	}

	CvCity* pCity = pPlot->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getOwnerINLINE() != getOwnerINLINE())
	{
		return false;
	}

	if (getGreatWorkCulture(pPlot) == 0)
	{
		return false;
	}

	return true;
}


bool CvUnit::greatWork()
{
	if (!canGreatWork(plot()))
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		pCity->setCultureUpdateTimer(0);
		pCity->setOccupationTimer(0);
		pCity->doWW2ResistanceOver();	// build 36

		int iCultureToAdd = 100 * getGreatWorkCulture(plot());
		int iNumTurnsApplied = (GC.getDefineINT("GREAT_WORKS_CULTURE_TURNS") * GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getUnitGreatWorkPercent()) / 100;

		for (int i = 0; i < iNumTurnsApplied; ++i)
		{
			pCity->changeCultureTimes100(getOwnerINLINE(), iCultureToAdd / iNumTurnsApplied, true, true);
		}

		if (iNumTurnsApplied > 0)
		{
			pCity->changeCultureTimes100(getOwnerINLINE(), iCultureToAdd % iNumTurnsApplied, false, true);
		}
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_GREAT_WORK);
	}

	kill(true);

	return true;
}


int CvUnit::getEspionagePoints(const CvPlot* pPlot) const
{
	int iEspionagePoints;

	iEspionagePoints = m_pUnitInfo->getEspionagePoints();

	iEspionagePoints *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getUnitGreatWorkPercent();
	iEspionagePoints /= 100;

	return std::max(0, iEspionagePoints);
}

bool CvUnit::canInfiltrate(const CvPlot* pPlot, bool bTestVisible) const
{
	if (isDelayedDeath())
	{
		return false;
	}

	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_ESPIONAGE))
	{
		return false;
	}

	if (getEspionagePoints(NULL) == 0)
	{
		return false;
	}

	CvCity* pCity = pPlot->getPlotCity();
	if (pCity == NULL || pCity->isBarbarian())
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (NULL != pCity && pCity->getTeam() == getTeam())
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::infiltrate()
{
	if (!canInfiltrate(plot()))
	{
		return false;
	}

	int iPoints = getEspionagePoints(NULL);
	GET_TEAM(getTeam()).changeEspionagePointsAgainstTeam(GET_PLAYER(plot()->getOwnerINLINE()).getTeam(), iPoints);
	GET_TEAM(getTeam()).changeEspionagePointsEver(iPoints);

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_INFILTRATE);
	}

	kill(true);

	return true;
}


bool CvUnit::canEspionage(const CvPlot* pPlot, bool bTestVisible) const
{
	if (isDelayedDeath())
	{
		return false;
	}

	if (!isSpy())
	{
		return false;
	}

	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_ESPIONAGE))
	{
		return false;
	}

	PlayerTypes ePlotOwner = pPlot->getOwnerINLINE();
	if (NO_PLAYER == ePlotOwner)
	{
		return false;
	}

	CvPlayer& kTarget = GET_PLAYER(ePlotOwner);

	if (kTarget.isBarbarian())
	{
		return false;
	}

	if (kTarget.getTeam() == getTeam())
	{
		return false;
	}

	if (GET_TEAM(getTeam()).isVassal(kTarget.getTeam()))
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (isMadeAttack())
		{
			return false;
		}

		if (hasMoved())
		{
			return false;
		}

		if (kTarget.getTeam() != getTeam() && !isInvisible(kTarget.getTeam(), false))
		{
			return false;
		}
	}

	return true;
}

bool CvUnit::espionage(EspionageMissionTypes eMission, int iData)
{
	if (!canEspionage(plot()))
	{
		return false;
	}

	PlayerTypes eTargetPlayer = plot()->getOwnerINLINE();

	if (NO_ESPIONAGEMISSION == eMission)
	{
		FAssert(GET_PLAYER(getOwnerINLINE()).isHuman());
		CvPopupInfo* pInfo = new CvPopupInfo(BUTTONPOPUP_DOESPIONAGE);
		if (NULL != pInfo)
		{
			gDLL->getInterfaceIFace()->addPopup(pInfo, getOwnerINLINE(), true);
		}
	}
	else if (GC.getEspionageMissionInfo(eMission).isTwoPhases() && -1 == iData)
	{
		FAssert(GET_PLAYER(getOwnerINLINE()).isHuman());
		CvPopupInfo* pInfo = new CvPopupInfo(BUTTONPOPUP_DOESPIONAGE_TARGET);
		if (NULL != pInfo)
		{
			pInfo->setData1(eMission);
			gDLL->getInterfaceIFace()->addPopup(pInfo, getOwnerINLINE(), true);
		}
	}
	else
	{
		if (testSpyIntercepted(eTargetPlayer, GC.getEspionageMissionInfo(eMission).getDifficultyMod()))
		{
			// build 30: a Paranoid player's spy caught on a steal-tech mission goes to WW2_Paranoid.log
			if (GC.getEspionageMissionInfo(eMission).getBuyTechCostFactor() > 0 && isWW2ParanoidPlayer(getOwnerINLINE()))
			{
				logWW2ParanoidSpy(getOwnerINLINE(), eTargetPlayer, iData, -1, "spy caught");
			}
			return false;
		}

		if (GET_PLAYER(getOwnerINLINE()).doEspionageMission(eMission, eTargetPlayer, plot(), iData, this))
		{
			logWW2Spy(this, CvString::format("mission done: %s", GC.getEspionageMissionInfo(eMission).getType()).GetCString()); // build 32

			if (plot()->isActiveVisible(false))
			{
				NotifyEntity(MISSION_ESPIONAGE);
			}

			if (!testSpyIntercepted(eTargetPlayer, GC.getDefineINT("ESPIONAGE_SPY_MISSION_ESCAPE_MOD")))
			{
				setFortifyTurns(0);
				setMadeAttack(true);
				finishMoves();

				CvCity* pCapital = GET_PLAYER(getOwnerINLINE()).getCapitalCity();
				if (NULL != pCapital)
				{
					setXY(pCapital->getX_INLINE(), pCapital->getY_INLINE(), false, false, false);

					CvWString szBuffer = gDLL->getText("TXT_KEY_ESPIONAGE_SPY_SUCCESS", getWW2LogName().GetCString(), pCapital->getNameKey());
					gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_POSITIVE_DINK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), pCapital->getX_INLINE(), pCapital->getY_INLINE(), true, true);
				}
			}

			return true;
		}
	}

	return false;
}

bool CvUnit::testSpyIntercepted(PlayerTypes eTargetPlayer, int iModifier)
{
	CvPlayer& kTargetPlayer = GET_PLAYER(eTargetPlayer);

	if (kTargetPlayer.isBarbarian())
	{
		return false;
	}

	if (GC.getGameINLINE().getSorenRandNum(10000, "Spy Interception") >= getSpyInterceptPercent(kTargetPlayer.getTeam()) * (100 + iModifier))
	{
		return false;
	}

	CvString szFormatNoReveal;
	CvString szFormatReveal;

	if (GET_TEAM(kTargetPlayer.getTeam()).getCounterespionageModAgainstTeam(getTeam()) > 0)
	{
		szFormatNoReveal = "TXT_KEY_SPY_INTERCEPTED_MISSION";
		szFormatReveal = "TXT_KEY_SPY_INTERCEPTED_MISSION_REVEAL";
	}
	else if (plot()->isEspionageCounterSpy(kTargetPlayer.getTeam()))
	{
		szFormatNoReveal = "TXT_KEY_SPY_INTERCEPTED_SPY";
		szFormatReveal = "TXT_KEY_SPY_INTERCEPTED_SPY_REVEAL";
	}
	else
	{
		szFormatNoReveal = "TXT_KEY_SPY_INTERCEPTED";
		szFormatReveal = "TXT_KEY_SPY_INTERCEPTED_REVEAL";
	}

	CvWString szCityName = kTargetPlayer.getCivilizationShortDescription();
	CvCity* pClosestCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), eTargetPlayer, kTargetPlayer.getTeam(), true, false);
	if (pClosestCity != NULL)
	{
		szCityName = pClosestCity->getName();
	}

	CvWString szBuffer = gDLL->getText(szFormatReveal.GetCString(), GET_PLAYER(getOwnerINLINE()).getCivilizationAdjectiveKey(), getWW2LogName().GetCString(), kTargetPlayer.getCivilizationAdjectiveKey(), szCityName.GetCString());
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);

	if (GC.getGameINLINE().getSorenRandNum(100, "Spy Reveal identity") < GC.getDefineINT("ESPIONAGE_SPY_REVEAL_IDENTITY_PERCENT"))
	{
		if (!isEnemy(kTargetPlayer.getTeam()))
		{
			GET_PLAYER(eTargetPlayer).AI_changeMemoryCount(getOwnerINLINE(), MEMORY_SPY_CAUGHT, 1);
		}

		gDLL->getInterfaceIFace()->addMessage(eTargetPlayer, true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSE", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE(), true, true);
	}
	else
	{
		szBuffer = gDLL->getText(szFormatNoReveal.GetCString(), getWW2LogName().GetCString(), kTargetPlayer.getCivilizationAdjectiveKey(), szCityName.GetCString());
		gDLL->getInterfaceIFace()->addMessage(eTargetPlayer, true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_EXPOSE", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE(), true, true);
	}

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_SURRENDER);
	}

	logWW2Spy(this, "caught"); // build 32
	kill(true);

	return true;
}

int CvUnit::getSpyInterceptPercent(TeamTypes eTargetTeam) const
{
	FAssert(isSpy());
	FAssert(getTeam() != eTargetTeam);

	int iSuccess = 0;

	int iTargetPoints = GET_TEAM(eTargetTeam).getEspionagePointsEver();
	int iOurPoints = GET_TEAM(getTeam()).getEspionagePointsEver();
	iSuccess += (GC.getDefineINT("ESPIONAGE_INTERCEPT_SPENDING_MAX") * iTargetPoints) / std::max(1, iTargetPoints + iOurPoints);

	if (plot()->isEspionageCounterSpy(eTargetTeam))
	{
		iSuccess += GC.getDefineINT("ESPIONAGE_INTERCEPT_COUNTERSPY");
	}

	if (GET_TEAM(eTargetTeam).getCounterespionageModAgainstTeam(getTeam()) > 0)
	{
		iSuccess += GC.getDefineINT("ESPIONAGE_INTERCEPT_COUNTERESPIONAGE_MISSION");
	}

	if (0 == getFortifyTurns() || plot()->plotCount(PUF_isSpy, -1, -1, NO_PLAYER, getTeam()) > 1)
	{
		iSuccess += GC.getDefineINT("ESPIONAGE_INTERCEPT_RECENT_MISSION");
	}

	return std::min(100, std::max(0, iSuccess));
}

bool CvUnit::isIntruding() const
{
	TeamTypes eLocalTeam = plot()->getTeam();
	
	if (NO_TEAM == eLocalTeam || eLocalTeam == getTeam())
	{
		return false;
	}

	if (GET_TEAM(eLocalTeam).isVassal(getTeam()))
	{
		return false;
	}

	return true;
}

bool CvUnit::canGoldenAge(const CvPlot* pPlot, bool bTestVisible) const
{
	if (!isGoldenAge())
	{
		return false;
	}

	if (!bTestVisible)
	{
		if (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge() > GET_PLAYER(getOwnerINLINE()).unitsGoldenAgeReady())
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::goldenAge()
{
	if (!canGoldenAge(plot()))
	{
		return false;
	}

	GET_PLAYER(getOwnerINLINE()).killGoldenAgeUnits(this);

	GET_PLAYER(getOwnerINLINE()).changeGoldenAgeTurns(GET_PLAYER(getOwnerINLINE()).getGoldenAgeLength());
	GET_PLAYER(getOwnerINLINE()).changeNumUnitGoldenAges(1);

	if (plot()->isActiveVisible(false))
	{
		NotifyEntity(MISSION_GOLDEN_AGE);
	}

	kill(true);

	return true;
}


bool CvUnit::canBuild(const CvPlot* pPlot, BuildTypes eBuild, bool bTestVisible) const
{
    FAssertMsg(eBuild < GC.getNumBuildInfos(), "Index out of bounds");
	if (!(m_pUnitInfo->getBuilds(eBuild)))
	{
		return false;
	}

	if (!(GET_PLAYER(getOwnerINLINE()).canBuild(pPlot, eBuild, false, bTestVisible)))
	{
		return false;
	}

	if (!pPlot->isValidDomainForAction(*this))
	{
		return false;
	}

	return true;
}

// Returns true if build finished...
bool CvUnit::build(BuildTypes eBuild)
{
	bool bFinished;

	FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

	if (!canBuild(plot(), eBuild))
	{
		return false;
	}

	// Note: notify entity must come before changeBuildProgress - because once the unit is done building,
	// that function will notify the entity to stop building.
	NotifyEntity((MissionTypes)GC.getBuildInfo(eBuild).getMissionType());

	GET_PLAYER(getOwnerINLINE()).changeGold(-(GET_PLAYER(getOwnerINLINE()).getBuildCost(plot(), eBuild)));

	bool bWW2Malaria = plot()->isWW2MalariaBuild(eBuild, getTeam()); // build 32

	bFinished = plot()->changeBuildProgress(eBuild, workRate(false), getTeam());

	finishMoves(); // needs to be at bottom because movesLeft() can affect workRate()...

	if (bFinished)
	{
		// WWII in the Pacific+ (Tigranes, build 13; Forts too since build 14): a Radar Station or Fort built
		// on a neutral tile makes the tile the builder's, and it stays the builder's while it stands (CvPlot::calculateCulturalOwner).
		if (!plot()->isOwned() && isWW2ClaimImprovement(plot()->getImprovementType()))
		{
			plot()->setOwner(getOwnerINLINE(), true, true);
		}

		if (GC.getBuildInfo(eBuild).isKill())
		{
			kill(true);
		}
		// WWII in the Pacific+ (Tigranes, build 32): the worker that finishes a road or any improvement on jungle
		// before Future Tech dies of malaria. Only the unit that finishes the job; others working with it live.
		else if (bWW2Malaria)
		{
			CvWString szWW2Built = (GC.getBuildInfo(eBuild).getImprovement() != NO_IMPROVEMENT) ? GC.getImprovementInfo((ImprovementTypes)GC.getBuildInfo(eBuild).getImprovement()).getDescription() : GC.getRouteInfo((RouteTypes)GC.getBuildInfo(eBuild).getRoute()).getDescription();
			CvWString szWW2Message = gDLL->getText("TXT_KEY_WW2_MALARIA_DEATH", getWW2LogName().GetCString(), szWW2Built.GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szWW2Message, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
			if (isWW2WorkerUnit(this)) // WW2_Workers.log
			{
				noteWW2WorkerReason(this, WW2_WORKER_MALARIA, CvString("after ") + GC.getBuildInfo(eBuild).getType());
			}
			kill(true);
		}
	}

	// Python Event
	CvEventReporter::getInstance().unitBuildImprovement(this, eBuild, bFinished);

	return bFinished;
}


bool CvUnit::canPromote(PromotionTypes ePromotion, int iLeaderUnitId) const
{
	if (iLeaderUnitId >= 0)
	{
		if (iLeaderUnitId == getID())
		{
			return false;
		}

		// The command is always possible if it's coming from a Warlord unit that gives just experience points
		CvUnit* pWarlord = GET_PLAYER(getOwnerINLINE()).getUnit(iLeaderUnitId);
		if (pWarlord && 
			NO_UNIT != pWarlord->getUnitType() && 
			pWarlord->getUnitInfo().getLeaderExperience() > 0 && 
			NO_PROMOTION == pWarlord->getUnitInfo().getLeaderPromotion() &&
			canAcquirePromotionAny())
		{
			return true;
		}
	}

	if (ePromotion == NO_PROMOTION)
	{
		return false;
	}

	if (!canAcquirePromotion(ePromotion))
	{
		return false;
	}

	if (GC.getPromotionInfo(ePromotion).isLeader())
	{
		if (iLeaderUnitId >= 0)
		{
			CvUnit* pWarlord = GET_PLAYER(getOwnerINLINE()).getUnit(iLeaderUnitId);
			if (pWarlord && NO_UNIT != pWarlord->getUnitType())
			{
				return (pWarlord->getUnitInfo().getLeaderPromotion() == ePromotion);
			}
		}
		return false;
	}
	else
	{
		if (!isPromotionReady())
		{
			return false;
		}
	}

	return true;
}

void CvUnit::promote(PromotionTypes ePromotion, int iLeaderUnitId)
{
	if (!canPromote(ePromotion, iLeaderUnitId))
	{
		return;
	}

	if (iLeaderUnitId >= 0)
	{
		CvUnit* pWarlord = GET_PLAYER(getOwnerINLINE()).getUnit(iLeaderUnitId);
		if (pWarlord)
		{
			pWarlord->giveExperience();
			if (!pWarlord->getNameNoDesc().empty())
			{
				setName(pWarlord->getNameKey());
			}

			//update graphics models
			m_eLeaderUnitType = pWarlord->getUnitType();
			reloadEntity();
		}
	}

	if (!GC.getPromotionInfo(ePromotion).isLeader())
	{
		changeLevel(1);
		// WW2 build 30: a promotion heals half the damage, but not a ship away from port (build 35: the Hilfskreuzer may)
		if (!isWW2ShipBarredFromHealing(plot()))
		{
			changeDamage(-(getDamage() / 2));
		}
	}

	setHasPromotion(ePromotion, true);

	testPromotionReady();

	if (IsSelected())
	{
		gDLL->getInterfaceIFace()->playGeneralSound(GC.getPromotionInfo(ePromotion).getSound());

		gDLL->getInterfaceIFace()->setDirty(UnitInfo_DIRTY_BIT, true);
	}
	else
	{
		setInfoBarDirty(true);
	}

	CvEventReporter::getInstance().unitPromoted(this, ePromotion);
}

bool CvUnit::lead(int iUnitId)
{
	if (!canLead(plot(), iUnitId))
	{
		return false;
	}

	PromotionTypes eLeaderPromotion = (PromotionTypes)m_pUnitInfo->getLeaderPromotion();

	if (-1 == iUnitId)
	{
		CvPopupInfo* pInfo = new CvPopupInfo(BUTTONPOPUP_LEADUNIT, eLeaderPromotion, getID());
		if (pInfo)
		{
			gDLL->getInterfaceIFace()->addPopup(pInfo, getOwnerINLINE(), true);
		}
		return false;
	}
	else
	{
		CvUnit* pUnit = GET_PLAYER(getOwnerINLINE()).getUnit(iUnitId);

		if (!pUnit || !pUnit->canPromote(eLeaderPromotion, getID()))			
		{
			return false;
		}

		pUnit->joinGroup(NULL, true, true);

		pUnit->promote(eLeaderPromotion, getID());

		if (plot()->isActiveVisible(false))
		{
			NotifyEntity(MISSION_LEAD);
		}

		kill(true);

		return true;
	}
}


int CvUnit::canLead(const CvPlot* pPlot, int iUnitId) const
{
	PROFILE_FUNC();

	if (isDelayedDeath())
	{
		return 0;
	}

	if (NO_UNIT == getUnitType())
	{
		return 0;
	}

	int iNumUnits = 0;
	CvUnitInfo& kUnitInfo = getUnitInfo();

	if (-1 == iUnitId)
	{
		CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
		while(pUnitNode != NULL)
		{
			CvUnit* pUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);

			if (pUnit && pUnit != this && pUnit->getOwnerINLINE() == getOwnerINLINE() && pUnit->canPromote((PromotionTypes)kUnitInfo.getLeaderPromotion(), getID()))
			{
				++iNumUnits;
			}
		}
	}
	else
	{
		CvUnit* pUnit = GET_PLAYER(getOwnerINLINE()).getUnit(iUnitId);
		if (pUnit && pUnit != this && pUnit->canPromote((PromotionTypes)kUnitInfo.getLeaderPromotion(), getID()))
		{
			iNumUnits = 1;
		}
	}
	return iNumUnits;
}


int CvUnit::canGiveExperience(const CvPlot* pPlot) const
{
	int iNumUnits = 0;

	if (NO_UNIT != getUnitType() && m_pUnitInfo->getLeaderExperience() > 0)
	{
		CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
		while(pUnitNode != NULL)
		{
			CvUnit* pUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);

			if (pUnit && pUnit != this && pUnit->getOwnerINLINE() == getOwnerINLINE() && pUnit->canAcquirePromotionAny())
			{
				++iNumUnits;
			}
		}
	}

	return iNumUnits;
}

bool CvUnit::giveExperience()
{
	CvPlot* pPlot = plot();

	if (pPlot)
	{
		int iNumUnits = canGiveExperience(pPlot);
		if (iNumUnits > 0)
		{
			int iTotalExperience = getStackExperienceToGive(iNumUnits);

			int iMinExperiencePerUnit = iTotalExperience / iNumUnits;
			int iRemainder = iTotalExperience % iNumUnits;

			CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
			int i = 0;
			while(pUnitNode != NULL)
			{
				CvUnit* pUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pPlot->nextUnitNode(pUnitNode);

				if (pUnit && pUnit != this && pUnit->getOwnerINLINE() == getOwnerINLINE() && pUnit->canAcquirePromotionAny())
				{
					pUnit->changeExperience(i < iRemainder ? iMinExperiencePerUnit+1 : iMinExperiencePerUnit);
					pUnit->testPromotionReady();
				}

				i++;
			}

			return true;
		}
	}

	return false;
}

int CvUnit::getStackExperienceToGive(int iNumUnits) const
{
	return (m_pUnitInfo->getLeaderExperience() * (100 + std::min(50, (iNumUnits - 1) * GC.getDefineINT("WARLORD_EXTRA_EXPERIENCE_PER_UNIT_PERCENT")))) / 100;
}

int CvUnit::upgradePrice(UnitTypes eUnit) const
{
	int iPrice;

	CyArgsList argsList;
	argsList.add(getOwnerINLINE());
	argsList.add(getID());
	argsList.add((int) eUnit);
	long lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "getUpgradePriceOverride", argsList.makeFunctionArgs(), &lResult);
	if (lResult >= 0)
	{
		return lResult;
	}

	if (isBarbarian())
	{
		return 0;
	}

	iPrice = GC.getDefineINT("BASE_UNIT_UPGRADE_COST");

	iPrice += (std::max(0, (GET_PLAYER(getOwnerINLINE()).getProductionNeeded(eUnit) - GET_PLAYER(getOwnerINLINE()).getProductionNeeded(getUnitType()))) * GC.getDefineINT("UNIT_UPGRADE_COST_PER_PRODUCTION"));

	if (!isHuman() && !isBarbarian())
	{
		iPrice *= GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIUnitUpgradePercent();
		iPrice /= 100;

		iPrice *= std::max(0, ((GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIPerEraModifier() * GET_PLAYER(getOwnerINLINE()).getCurrentEra()) + 100));
		iPrice /= 100;
	}

	// WWII in the Pacific+ (Tigranes, build 29): Militarism (Police State) multiplies upgrade costs by
	// WW2_MILITARISM_UPGRADE_PERCENT (200 = double), and each Future Tech the team has cuts them by
	// WW2_FUTURE_TECH_UPGRADE_DISCOUNT percent, up to WW2_FUTURE_TECH_UPGRADE_DISCOUNT_MAX. Gold spent on
	// upgrades costs more for a militarist state; research pays it back. AI_goldToUpgradeAllUnits uses this
	// price too, so the AI's gold target follows the same rule.
	{
		static CivicTypes eMilitarism = (CivicTypes)GC.getInfoTypeForString("CIVIC_POLICE_STATE");
		static TechTypes eFutureTech = (TechTypes)GC.getInfoTypeForString("TECH_FUTURE_TECH");
		if (eMilitarism != NO_CIVIC && GET_PLAYER(getOwnerINLINE()).isCivic(eMilitarism))
		{
			iPrice *= std::max(0, getWW2Define("WW2_MILITARISM_UPGRADE_PERCENT", 200));
			iPrice /= 100;
		}
		if (eFutureTech != NO_TECH)
		{
			int iFutureCut = GET_TEAM(getTeam()).getTechCount(eFutureTech) * getWW2Define("WW2_FUTURE_TECH_UPGRADE_DISCOUNT", 5);
			iFutureCut = std::max(0, std::min(iFutureCut, getWW2Define("WW2_FUTURE_TECH_UPGRADE_DISCOUNT_MAX", 50)));
			iPrice -= (iPrice * iFutureCut) / 100;
		}
	}

	iPrice -= (iPrice * getUpgradeDiscount()) / 100;

	return iPrice;
}


bool CvUnit::upgradeAvailable(UnitTypes eFromUnit, UnitClassTypes eToUnitClass, int iCount) const
{
	UnitTypes eLoopUnit;
	int iI;
	int numUnitClassInfos = GC.getNumUnitClassInfos();

	if (iCount > numUnitClassInfos)
	{
		return false;
	}

	CvUnitInfo &fromUnitInfo = GC.getUnitInfo(eFromUnit);

	if (fromUnitInfo.getUpgradeUnitClass(eToUnitClass))
	{
		return true;
	}

	for (iI = 0; iI < numUnitClassInfos; iI++)
	{
		if (fromUnitInfo.getUpgradeUnitClass(iI))
		{
			eLoopUnit = ((UnitTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(iI)));

			if (eLoopUnit != NO_UNIT)
			{
				if (upgradeAvailable(eLoopUnit, eToUnitClass, (iCount + 1)))
				{
					return true;
				}
			}
		}
	}

	return false;
}


bool CvUnit::canUpgrade(UnitTypes eUnit, bool bTestVisible) const
{
	if (eUnit == NO_UNIT)
	{
		return false;
	}
	if(!isReadyForUpgrade())
	{
		return false;
	}
	
	if (!bTestVisible)
	{
		if (GET_PLAYER(getOwnerINLINE()).getGold() < upgradePrice(eUnit))
		{
			return false;
		}
	}
	
	if (hasUpgrade(eUnit))
	{
		return true;
	}

	return false;
}

bool CvUnit::isReadyForUpgrade() const
{
	if (!canMove())
	{
		return false;
	}

	if (plot()->getTeam() != getTeam())
	{
		return false;
	}

	return true;
}

// has upgrade is used to determine if an upgrade is possible,
// it specifically does not check whether the unit can move, whether the current plot is owned, enough gold
// those are checked in canUpgrade()
// does not search all cities, only checks the closest one
bool CvUnit::hasUpgrade(bool bSearch) const
{
	return (getUpgradeCity(bSearch) != NULL);
}

// has upgrade is used to determine if an upgrade is possible,
// it specifically does not check whether the unit can move, whether the current plot is owned, enough gold
// those are checked in canUpgrade()
// does not search all cities, only checks the closest one
bool CvUnit::hasUpgrade(UnitTypes eUnit, bool bSearch) const
{
	return (getUpgradeCity(eUnit, bSearch) != NULL);
}

// finds the 'best' city which has a valid upgrade for the unit,
// it specifically does not check whether the unit can move, or if the player has enough gold to upgrade
// those are checked in canUpgrade()
// if bSearch is true, it will check every city, if not, it will only check the closest valid city
// NULL result means the upgrade is not possible
CvCity* CvUnit::getUpgradeCity(bool bSearch) const
{
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	UnitAITypes eUnitAI = AI_getUnitAIType();
	CvArea* pArea = area();

	int iCurrentValue = kPlayer.AI_unitValue(getUnitType(), eUnitAI, pArea);

	int iBestSearchValue = MAX_INT;
	CvCity* pBestUpgradeCity = NULL;
	
	for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		int iNewValue = kPlayer.AI_unitValue(((UnitTypes)iI), eUnitAI, pArea);
		if (iNewValue > iCurrentValue)
		{
			int iSearchValue;
			CvCity* pUpgradeCity = getUpgradeCity((UnitTypes)iI, bSearch, &iSearchValue);
			if (pUpgradeCity != NULL)
			{
				// if not searching or close enough, then this match will do
				if (!bSearch || iSearchValue < 16)
				{
					return pUpgradeCity;
				}
				
				if (iSearchValue < iBestSearchValue)
				{
					iBestSearchValue = iSearchValue;
					pBestUpgradeCity = pUpgradeCity;
				}
			}
		}
	}

	return pBestUpgradeCity;
}

// finds the 'best' city which has a valid upgrade for the unit, to eUnit type
// it specifically does not check whether the unit can move, or if the player has enough gold to upgrade
// those are checked in canUpgrade()
// if bSearch is true, it will check every city, if not, it will only check the closest valid city
// if iSearchValue non NULL, then on return it will be the city's proximity value, lower is better
// NULL result means the upgrade is not possible
CvCity* CvUnit::getUpgradeCity(UnitTypes eUnit, bool bSearch, int* iSearchValue) const
{
	if (eUnit == NO_UNIT)
	{
		return false;
	}
	
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvUnitInfo& kUnitInfo = GC.getUnitInfo(eUnit);

	if (GC.getCivilizationInfo(kPlayer.getCivilizationType()).getCivilizationUnits(kUnitInfo.getUnitClassType()) != eUnit)
	{
		return false;
	}

	if (!upgradeAvailable(getUnitType(), ((UnitClassTypes)(kUnitInfo.getUnitClassType()))))
	{
		return false;
	}

	if (kUnitInfo.getCargoSpace() < getCargo())
	{
		return false;
	}

	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (!isWW2SpecialCargoAllowed(eUnit, pLoopUnit->getSpecialUnitType()))
			{
				return false;
			}

			if (kUnitInfo.getDomainCargo() != NO_DOMAIN)
			{
				if (kUnitInfo.getDomainCargo() != pLoopUnit->getDomainType())
				{
					return false;
				}
			}
		}
	}
	
	// sea units must be built on the coast
	bool bCoastalOnly = (getDomainType() == DOMAIN_SEA);

	// results
	int iBestValue = MAX_INT;
	CvCity* pBestCity = NULL;
		
	// if search is true, check every city for our team
	if (bSearch)
	{
		// air units can travel any distance
		bool bIgnoreDistance = (getDomainType() == DOMAIN_AIR);

		TeamTypes eTeam = getTeam();
		int iArea = getArea();
		int iX = getX_INLINE(), iY = getY_INLINE();

		// check every player on our team's cities
		for (int iI = 0; iI < MAX_PLAYERS; iI++)
		{
			// is this player on our team?
			CvPlayerAI& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
			if (kLoopPlayer.isAlive() && kLoopPlayer.getTeam() == eTeam)
			{
				int iLoop;
				for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
				{
					// if coastal only, then make sure we are coast
					CvArea* pWaterArea = NULL;
					if (!bCoastalOnly || ((pWaterArea = pLoopCity->waterArea()) != NULL && !pWaterArea->isLake()))
					{
						// can this city tran this unit?
						if (pLoopCity->canTrain(eUnit, false, false, true))
						{
							// if we do not care about distance, then the first match will do
							if (bIgnoreDistance)
							{
								// if we do not care about distance, then return 1 for value
								if (iSearchValue != NULL)
								{
									*iSearchValue = 1;
								}

								return pLoopCity;
							}

							int iValue = plotDistance(iX, iY, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());

							// if not same area, not as good (lower numbers are better)
							if (iArea != pLoopCity->getArea() && (!bCoastalOnly || iArea != pWaterArea->getID()))
							{
								iValue *= 16;
							}

							// if we cannot path there, not as good (lower numbers are better)
							if (!generatePath(pLoopCity->plot(), 0, true))
							{
								iValue *= 16;
							}

							if (iValue < iBestValue)
							{
								iBestValue = iValue;
								pBestCity = pLoopCity;
							}
						}
					}
				}
			}
		}
	}
	else
	{
		// find the closest city
		CvCity* pClosestCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), NO_PLAYER, getTeam(), true, bCoastalOnly);
		if (pClosestCity != NULL)
		{
			// if we can train, then return this city (otherwise it will return NULL)
			if (pClosestCity->canTrain(eUnit, false, false, true))
			{
				// did not search, always return 1 for search value
				iBestValue = 1;

				pBestCity = pClosestCity;
			}
		}
	}

	// return the best value, if non-NULL
	if (iSearchValue != NULL)
	{
		*iSearchValue = iBestValue;
	}

	return pBestCity;
}

void CvUnit::upgrade(UnitTypes eUnit)
{
	CvUnit* pUpgradeUnit;

	if (!canUpgrade(eUnit))
	{
		return;
	}

	GET_PLAYER(getOwnerINLINE()).changeGold(-(upgradePrice(eUnit)));

	pUpgradeUnit = GET_PLAYER(getOwnerINLINE()).initUnit(eUnit, getX_INLINE(), getY_INLINE(), AI_getUnitAIType());

	FAssertMsg(pUpgradeUnit != NULL, "UpgradeUnit is not assigned a valid value");

	pUpgradeUnit->joinGroup(getGroup());

	pUpgradeUnit->convert(this);

	pUpgradeUnit->finishMoves();

	// WWII in the Pacific+ (build 30, Tigran): upgrades follow Leoreth's Dawn of Civilization (CvUnit::convert in
	// dguenms/Dawn-of-Civilization) instead of the stock cap of MAX_EXPERIENCE_AFTER_UPGRADE (10) experience:
	// - experience is scaled by old strength / new strength when the new unit is stronger (planes compare air
	//   strength), except for a unit led by a Great General;
	// - the unit starts again at level 1 and loses its earned promotions, so the kept experience buys them again
	//   (free promotions of the new unit and Great General promotions stay). Promotions no unit can earn (the mod's
	//   scripted ones like Immobile Garrison, Heavy Ship or Surprise Attack) are kept as they are.
	pUpgradeUnit->applyWW2UpgradeExperience(this);
}

void CvUnit::applyWW2UpgradeExperience(const CvUnit* pOldUnit)
{
	const CvUnitInfo& kOld = GC.getUnitInfo(pOldUnit->getUnitType());
	const CvUnitInfo& kNew = GC.getUnitInfo(getUnitType());

	int iExperience = getExperience();
	if (getLeaderUnitType() == NO_UNIT)
	{
		bool bAir = (kOld.getCombat() <= 0 || kNew.getCombat() <= 0);
		int iOldStrength = bAir ? kOld.getAirCombat() : kOld.getCombat();
		int iNewStrength = bAir ? kNew.getAirCombat() : kNew.getCombat();
		if (iOldStrength > 0 && iNewStrength > iOldStrength)
		{
			iExperience = (iExperience * iOldStrength) / iNewStrength;
		}
	}

	for (int iI = 0; iI < GC.getNumPromotionInfos(); iI++)
	{
		PromotionTypes ePromotion = (PromotionTypes)iI;
		if (!isHasPromotion(ePromotion) || kNew.getFreePromotions(iI))
		{
			continue;
		}
		const CvPromotionInfo& kPromotion = GC.getPromotionInfo(ePromotion);
		if (kPromotion.isLeader())
		{
			continue;
		}
		bool bEarnable = false;
		for (int iJ = 0; iJ < GC.getNumUnitCombatInfos(); iJ++)
		{
			if (kPromotion.getUnitCombat(iJ))
			{
				bEarnable = true;
				break;
			}
		}
		if (bEarnable)
		{
			setHasPromotion(ePromotion, false);
		}
	}

	setLevel(1);
	setExperience(std::max(0, iExperience));
	testPromotionReady(); // so the kept experience shows as promotions to pick (and the AI picks them)
}


HandicapTypes CvUnit::getHandicapType() const
{
	return GET_PLAYER(getOwnerINLINE()).getHandicapType();
}


CivilizationTypes CvUnit::getCivilizationType() const
{
	return GET_PLAYER(getOwnerINLINE()).getCivilizationType();
}

const wchar* CvUnit::getVisualCivAdjective(TeamTypes eForTeam) const
{
	if (getVisualOwner(eForTeam) == getOwnerINLINE())
	{
		return GC.getCivilizationInfo(getCivilizationType()).getAdjectiveKey();
	}

	return L"";
}

SpecialUnitTypes CvUnit::getSpecialUnitType() const
{
	return ((SpecialUnitTypes)(m_pUnitInfo->getSpecialUnitType()));
}


// WWII in the Pacific+ (Tigranes, build 29): capture rules for the 5 worker units (Laborer, Seabees, Korean Laborers,
// Allied POW, Fast Worker). Japan capturing a Laborer or Seabees of a Caucasian nation (America, the Commonwealth, the
// Netherlands, the USSR, France since build 36) gets a POW; a POW captured by anyone becomes a Laborer; any other worker unit stays what it
// is, whoever captures it (also where the capturer's civ could not build it). Returns NO_UNIT for any other unit.
UnitTypes CvUnit::getWW2WorkerCaptureType(CivilizationTypes eCivilization) const
{
	static int aiWW2[11] = {-2};
	if (aiWW2[0] == -2)
	{
		aiWW2[0] = GC.getInfoTypeForString("UNIT_WORKER", true);
		aiWW2[1] = GC.getInfoTypeForString("UNIT_SEABEES", true);
		aiWW2[2] = GC.getInfoTypeForString("UNIT_KOREAN_LABORERS", true);
		aiWW2[3] = GC.getInfoTypeForString("UNIT_POW", true);
		aiWW2[4] = GC.getInfoTypeForString("UNIT_INDIAN_FAST_WORKER", true);
		aiWW2[5] = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
		aiWW2[6] = GC.getInfoTypeForString("CIVILIZATION_AMERICA", true);
		aiWW2[7] = GC.getInfoTypeForString("CIVILIZATION_ENGLAND", true);
		aiWW2[8] = GC.getInfoTypeForString("CIVILIZATION_NETHERLANDS", true);
		aiWW2[9] = GC.getInfoTypeForString("CIVILIZATION_RUSSIA", true);
		aiWW2[10] = GC.getInfoTypeForString("CIVILIZATION_FRANCE_VICHY", true);
	}

	int iType = getUnitType();
	if (iType < 0 || (iType != aiWW2[0] && iType != aiWW2[1] && iType != aiWW2[2] && iType != aiWW2[3] && iType != aiWW2[4]))
	{
		return NO_UNIT;
	}

	if (iType == aiWW2[3])
	{
		return (UnitTypes)aiWW2[0];
	}

	if ((iType == aiWW2[0] || iType == aiWW2[1]) && aiWW2[3] >= 0 && aiWW2[5] >= 0 && eCivilization == aiWW2[5])
	{
		int iOwnerCiv = getCivilizationType();
		if (iOwnerCiv == aiWW2[6] || iOwnerCiv == aiWW2[7] || iOwnerCiv == aiWW2[8] || iOwnerCiv == aiWW2[9] || (aiWW2[10] >= 0 && iOwnerCiv == aiWW2[10]))
		{
			return (UnitTypes)aiWW2[3];
		}
	}

	return (UnitTypes)iType;
}

UnitTypes CvUnit::getCaptureUnitType(CivilizationTypes eCivilization) const
{
	FAssert(eCivilization != NO_CIVILIZATION);
	UnitTypes eWW2Worker = getWW2WorkerCaptureType(eCivilization);
	if (eWW2Worker != NO_UNIT)
	{
		return eWW2Worker;
	}
	return ((m_pUnitInfo->getUnitCaptureClassType() == NO_UNITCLASS) ? NO_UNIT : (UnitTypes)GC.getCivilizationInfo(eCivilization).getCivilizationUnits(m_pUnitInfo->getUnitCaptureClassType()));
}


UnitCombatTypes CvUnit::getUnitCombatType() const
{
	return ((UnitCombatTypes)(m_pUnitInfo->getUnitCombatType()));
}


DomainTypes CvUnit::getDomainType() const
{
	return ((DomainTypes)(m_pUnitInfo->getDomainType()));
}

// WWII in the Pacific+ (patch 28c, experiment): the game engine draws units by their domain, and with Single Unit
// Graphics off it does not draw a land unit at sea. The Ko-hyoteki midget is a land unit riding in a submarine, so it
// was invisible there. The engine (only the engine) is given this function under the name getDomainType through the
// linker line below: a land unit with submarine invisibility on a water tile is drawn as a sea unit. All game rules in
// this DLL and in Python still call the real getDomainType above.
#pragma comment(linker, "/EXPORT:?getDomainType@CvUnit@@QBE?AW4DomainTypes@@XZ=?getDrawDomainType@CvUnit@@QBE?AW4DomainTypes@@XZ")
DomainTypes CvUnit::getDrawDomainType() const
{
	static int iSubInvisible = -2;
	DomainTypes eDomain = getDomainType();
	if (eDomain == DOMAIN_LAND && plot() != NULL && plot()->isWater())
	{
		if (iSubInvisible == -2)
		{
			iSubInvisible = GC.getInfoTypeForString("INVISIBLE_SUBMARINE");
		}
		if (iSubInvisible >= 0 && getInvisibleType() == (InvisibleTypes)iSubInvisible)
		{
			return DOMAIN_SEA;
		}
	}
	return eDomain;
}


InvisibleTypes CvUnit::getInvisibleType() const
{
	return ((InvisibleTypes)(m_pUnitInfo->getInvisibleType()));
}

int CvUnit::getNumSeeInvisibleTypes() const
{
	return m_pUnitInfo->getNumSeeInvisibleTypes();
}

InvisibleTypes CvUnit::getSeeInvisibleType(int i) const
{
	return (InvisibleTypes)(m_pUnitInfo->getSeeInvisibleType(i));
}


int CvUnit::flavorValue(FlavorTypes eFlavor) const
{
	return m_pUnitInfo->getFlavorValue(eFlavor);
}


bool CvUnit::isBarbarian() const
{
	return GET_PLAYER(getOwnerINLINE()).isBarbarian();
}


bool CvUnit::isHuman() const
{
	return GET_PLAYER(getOwnerINLINE()).isHuman();
}


int CvUnit::visibilityRange() const
{
	return (GC.getDefineINT("UNIT_VISIBILITY_RANGE") + getExtraVisibilityRange());
}


int CvUnit::baseMoves() const
{
	return (m_pUnitInfo->getMoves() + getExtraMoves() + GET_TEAM(getTeam()).getExtraMoves(getDomainType()));
}


int CvUnit::maxMoves() const
{
	return (baseMoves() * GC.getMOVE_DENOMINATOR());
}


int CvUnit::movesLeft() const
{
	return std::max(0, (maxMoves() - getMoves()));
}


bool CvUnit::canMove() const
{
	if (isDead())
	{
		return false;
	}

	if (getMoves() >= maxMoves())
	{
		return false;
	}

	if (getImmobileTimer() > 0)
	{
		return false;
	}

	return true;
}


bool CvUnit::hasMoved()	const
{
	return (getMoves() > 0);
}


int CvUnit::airRange() const
{
	return (m_pUnitInfo->getAirRange() + getExtraAirRange());
}


int CvUnit::nukeRange() const
{
	return m_pUnitInfo->getNukeRange();
}


// XXX should this test for coal?
bool CvUnit::canBuildRoute() const
{
	int iI;

	for (iI = 0; iI < GC.getNumBuildInfos(); iI++)
	{
		if (GC.getBuildInfo((BuildTypes)iI).getRoute() != NO_ROUTE)
		{
			if (m_pUnitInfo->getBuilds(iI))
			{
				if (GET_TEAM(getTeam()).isHasTech((TechTypes)(GC.getBuildInfo((BuildTypes)iI).getTechPrereq())))
				{
					return true;
				}
			}
		}
	}

	return false;
}

BuildTypes CvUnit::getBuildType() const
{
	BuildTypes eBuild;

	if (getGroup()->headMissionQueueNode() != NULL)
	{
		switch (getGroup()->headMissionQueueNode()->m_data.eMissionType)
		{
		case MISSION_MOVE_TO:
			break;

		case MISSION_ROUTE_TO:
			if (getGroup()->getBestBuildRoute(plot(), &eBuild) != NO_ROUTE)
			{
				return eBuild;
			}
			break;

		case MISSION_MOVE_TO_UNIT:
		case MISSION_SKIP:
		case MISSION_SLEEP:
		case MISSION_FORTIFY:
		case MISSION_PLUNDER:
		case MISSION_AIRPATROL:
		case MISSION_SEAPATROL:
		case MISSION_HEAL:
		case MISSION_SENTRY:
		case MISSION_AIRLIFT:
		case MISSION_NUKE:
		case MISSION_RECON:
		case MISSION_PARADROP:
		case MISSION_AIRBOMB:
		case MISSION_BOMBARD:
		case MISSION_RANGE_ATTACK:
		case MISSION_PILLAGE:
		case MISSION_SABOTAGE:
		case MISSION_DESTROY:
		case MISSION_STEAL_PLANS:
		case MISSION_FOUND:
		case MISSION_SPREAD:
		case MISSION_SPREAD_CORPORATION:
		case MISSION_JOIN:
		case MISSION_CONSTRUCT:
		case MISSION_DISCOVER:
		case MISSION_HURRY:
		case MISSION_TRADE:
		case MISSION_GREAT_WORK:
		case MISSION_INFILTRATE:
		case MISSION_GOLDEN_AGE:
		case MISSION_LEAD:
		case MISSION_ESPIONAGE:
		case MISSION_DIE_ANIMATION:
/************************************************************************************************/
/* DCM                                     START                                                */
/************************************************************************************************/
// Dale - AB: Bombing START
		case MISSION_AIRBOMB1:
		case MISSION_FACTORY_AIRBOMB:
		case MISSION_BUILDING_AIRBOMB:
		case MISSION_PORT_AIRBOMB:
		case MISSION_PRODUCTION_AIRBOMB:
		case MISSION_WW2_LAY_MINES: // WWII in the Pacific+ (build 14)
		case MISSION_WW2_SWEEP_MINES:
		case MISSION_WW2_ENCOURAGE_EMIGRATION: // build 15
		case MISSION_WW2_RUSH_PRODUCTION: // build 30
		case MISSION_WW2_BIO_ATTACK: // build 30
		case MISSION_WW2_CAVE_FIRE: // build 30
		//Hangar Airbomb START//
		case MISSION_HANGAR_AIRBOMB:
		//Hangar Airbomb END//

		// Dale - AB: Bombing END
		// Dale - RB: Field Bombard START
		case MISSION_RBOMBARD:
		// Dale - RB: Field Bombard END
		// Dale - FE: Fighters START
		case MISSION_FENGAGE:
		// Dale - FE: Fighters END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
			break;

		case MISSION_BUILD:
			return (BuildTypes)getGroup()->headMissionQueueNode()->m_data.iData1;
			break;

		default:
			FAssert(false);
			break;
		}
	}

	return NO_BUILD;
}


int CvUnit::workRate(bool bMax) const
{
	int iRate;

	if (!bMax)
	{
		if (!canMove())
		{
			return 0;
		}
	}

	iRate = m_pUnitInfo->getWorkRate();

	iRate *= std::max(0, (GET_PLAYER(getOwnerINLINE()).getWorkerSpeedModifier() + 100));
	iRate /= 100;

	if (!isHuman() && !isBarbarian())
	{
		iRate *= std::max(0, (GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIWorkRateModifier() + 100));
		iRate /= 100;
	}

	return iRate;
}


bool CvUnit::isAnimal() const
{
	return m_pUnitInfo->isAnimal();
}


bool CvUnit::isNoBadGoodies() const
{
	return m_pUnitInfo->isNoBadGoodies();
}


bool CvUnit::isOnlyDefensive() const
{
	return m_pUnitInfo->isOnlyDefensive();
}


bool CvUnit::isNoCapture() const
{
	// WWII in the Pacific+ (Tigranes, build 37): the Viet Minh band's ban on taking cities (PROMOTION_VIET_MINH) is gone again. Tigran,
	// 2 Jan 2027, on all the Independents of 1945-1949: "allow them capturing cities".
	return m_pUnitInfo->isNoCapture();
}


bool CvUnit::isRivalTerritory() const
{
	return m_pUnitInfo->isRivalTerritory();
}


bool CvUnit::isMilitaryHappiness() const
{
	return m_pUnitInfo->isMilitaryHappiness();
}


bool CvUnit::isInvestigate() const
{
	return m_pUnitInfo->isInvestigate();
}


bool CvUnit::isCounterSpy() const
{
	return m_pUnitInfo->isCounterSpy();
}


bool CvUnit::isSpy() const
{
	return m_pUnitInfo->isSpy();
}


bool CvUnit::isFound() const
{
	return m_pUnitInfo->isFound();
}


bool CvUnit::isGoldenAge() const
{
	if (isDelayedDeath())
	{
		return false;
	}

	return m_pUnitInfo->isGoldenAge();
}

bool CvUnit::canCoexistWithEnemyUnit(TeamTypes eTeam) const
{
	if (isWW2MacArthurOccupier(this)) // build 32: MacArthur in surrendered Tokyo
	{
		return true;
	}

	if (NO_TEAM == eTeam)
	{
		if(alwaysInvisible())
		{
			return true;
		}
		
		return false;
	}

	if(isInvisible(eTeam, false))
	{
		return true;
	}

	return false;
}

bool CvUnit::isFighting() const
{
	return (getCombatUnit() != NULL);
}


bool CvUnit::isAttacking() const
{
	return (getAttackPlot() != NULL && !isDelayedDeath());
}


bool CvUnit::isDefending() const
{
	return (isFighting() && !isAttacking());
}


bool CvUnit::isCombat() const
{
	return (isFighting() || isAttacking());
}


int CvUnit::maxHitPoints() const
{
	return GC.getMAX_HIT_POINTS();
}


int CvUnit::currHitPoints()	const
{
	return (maxHitPoints() - getDamage());
}


bool CvUnit::isHurt() const
{
	return (getDamage() > 0);
}


bool CvUnit::isDead() const
{
	return (getDamage() >= maxHitPoints());
}


void CvUnit::setBaseCombatStr(int iCombat)
{
	m_iBaseCombat = iCombat;
}

int CvUnit::baseCombatStr() const
{
	return m_iBaseCombat;
}


// maxCombatStr can be called in four different configurations
//		pPlot == NULL, pAttacker == NULL for combat when this is the attacker
//		pPlot valid, pAttacker valid for combat when this is the defender
//		pPlot valid, pAttacker == NULL (new case), when this is the defender, attacker unknown
//		pPlot valid, pAttacker == this (new case), when the defender is unknown, but we want to calc approx str
//			note, in this last case, it is expected pCombatDetails == NULL, it does not have to be, but some 
//			values may be unexpectedly reversed in this case (iModifierTotal will be the negative sum)
int CvUnit::maxCombatStr(const CvPlot* pPlot, const CvUnit* pAttacker, CombatDetails* pCombatDetails) const
{
	int iCombat;

	FAssertMsg((pPlot == NULL) || (pPlot->getTerrainType() != NO_TERRAIN), "(pPlot == NULL) || (pPlot->getTerrainType() is not expected to be equal with NO_TERRAIN)");
	
	// handle our new special case
	const	CvPlot*	pAttackedPlot = NULL;
	bool	bAttackingUnknownDefender = false;
	if (pAttacker == this)
	{
		bAttackingUnknownDefender = true;
		pAttackedPlot = pPlot;
		
		// reset these values, we will fiddle with them below
		pPlot = NULL;
		pAttacker = NULL;
	}
	// otherwise, attack plot is the plot of us (the defender)
	else if (pAttacker != NULL)
	{
		pAttackedPlot = plot();
	}

	if (pCombatDetails != NULL)
	{
		pCombatDetails->iExtraCombatPercent = 0;
		pCombatDetails->iAnimalCombatModifierTA = 0;
		pCombatDetails->iAIAnimalCombatModifierTA = 0;
		pCombatDetails->iAnimalCombatModifierAA = 0;
		pCombatDetails->iAIAnimalCombatModifierAA = 0;
		pCombatDetails->iBarbarianCombatModifierTB = 0;
		pCombatDetails->iAIBarbarianCombatModifierTB = 0;
		pCombatDetails->iBarbarianCombatModifierAB = 0;
		pCombatDetails->iAIBarbarianCombatModifierAB = 0;
		pCombatDetails->iPlotDefenseModifier = 0;
		pCombatDetails->iFortifyModifier = 0;
		pCombatDetails->iCityDefenseModifier = 0;
		pCombatDetails->iHillsAttackModifier = 0;
		pCombatDetails->iHillsDefenseModifier = 0;
		pCombatDetails->iFeatureAttackModifier = 0;
		pCombatDetails->iFeatureDefenseModifier = 0;
		pCombatDetails->iTerrainAttackModifier = 0;
		pCombatDetails->iTerrainDefenseModifier = 0;
		pCombatDetails->iCityAttackModifier = 0;
		pCombatDetails->iDomainDefenseModifier = 0;
		pCombatDetails->iCityBarbarianDefenseModifier = 0;
		pCombatDetails->iClassDefenseModifier = 0;
		pCombatDetails->iClassAttackModifier = 0;
		pCombatDetails->iCombatModifierA = 0;
		pCombatDetails->iCombatModifierT = 0;
		pCombatDetails->iDomainModifierA = 0;
		pCombatDetails->iDomainModifierT = 0;
		pCombatDetails->iAnimalCombatModifierA = 0;
		pCombatDetails->iAnimalCombatModifierT = 0;
		pCombatDetails->iRiverAttackModifier = 0;
		pCombatDetails->iAmphibAttackModifier = 0;
		pCombatDetails->iKamikazeModifier = 0;
		pCombatDetails->iModifierTotal = 0;
		pCombatDetails->iBaseCombatStr = 0;
		pCombatDetails->iCombat = 0;
		pCombatDetails->iMaxCombatStr = 0;
		pCombatDetails->iCurrHitPoints = 0;
		pCombatDetails->iMaxHitPoints = 0;
		pCombatDetails->iCurrCombatStr = 0;
		pCombatDetails->eOwner = getOwnerINLINE();
		pCombatDetails->eVisualOwner = getVisualOwner();
		pCombatDetails->sUnitName = getName().GetCString();
	}

	if (baseCombatStr() == 0)
	{
		return 0;
	}

	int iModifier = 0;
	int iExtraModifier;

	iExtraModifier = getExtraCombatPercent();
	iModifier += iExtraModifier;
	if (pCombatDetails != NULL)
	{
		pCombatDetails->iExtraCombatPercent = iExtraModifier;
	}
	
	// do modifiers for animals and barbarians (leaving these out for bAttackingUnknownDefender case)
	if (pAttacker != NULL)
	{
		if (isAnimal())
		{
			if (pAttacker->isHuman())
			{
				iExtraModifier = GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAnimalCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAnimalCombatModifierTA = iExtraModifier;
				}
			}
			else
			{
				iExtraModifier = GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIAnimalCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAIAnimalCombatModifierTA = iExtraModifier;
				}
			}
		}

		if (pAttacker->isAnimal())
		{
			if (isHuman())
			{
				iExtraModifier = -GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAnimalCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAnimalCombatModifierAA = iExtraModifier;
				}
			}
			else
			{
				iExtraModifier = -GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIAnimalCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAIAnimalCombatModifierAA = iExtraModifier;
				}
			}
		}

		if (isBarbarian())
		{
			if (pAttacker->isHuman())
			{
				iExtraModifier = GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getBarbarianCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iBarbarianCombatModifierTB = iExtraModifier;
				}
			}
			else
			{
				iExtraModifier = GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIBarbarianCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAIBarbarianCombatModifierTB = iExtraModifier;
				}
			}
		}

		if (pAttacker->isBarbarian())
		{
			if (isHuman())
			{
				iExtraModifier = -GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getBarbarianCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iBarbarianCombatModifierAB = iExtraModifier;
				}
			}
			else
			{
				iExtraModifier = -GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIBarbarianCombatModifier();
				iModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAIBarbarianCombatModifierTB = iExtraModifier;
				}
			}
		}
	}
	
	// add defensive bonuses (leaving these out for bAttackingUnknownDefender case)
	if (pPlot != NULL)
	{
		// WW2 build 29: a ship hit by a Ko-hyoteki's torpedo gets no harbour or city defense bonus
		if (!noDefensiveBonus() && !(pAttacker != NULL && pAttacker->isWW2KoHyoteki() && getDomainType() == DOMAIN_SEA))
		{
			iExtraModifier = pPlot->defenseModifier(getTeam(), (pAttacker != NULL) ? pAttacker->ignoreBuildingDefense() : true);
			iModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iPlotDefenseModifier = iExtraModifier;
			}
		}

		iExtraModifier = fortifyModifier();
		iModifier += iExtraModifier;
		if (pCombatDetails != NULL)
		{
			pCombatDetails->iFortifyModifier = iExtraModifier;
		}

		if (pPlot->isCity(true, getTeam()))
		{
			iExtraModifier = cityDefenseModifier();
			iModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iCityDefenseModifier = iExtraModifier;
			}
		}

		if (pPlot->isHills())
		{
			iExtraModifier = hillsDefenseModifier();
			iModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iHillsDefenseModifier = iExtraModifier;
			}
		}

		if (pPlot->getFeatureType() != NO_FEATURE)
		{
			iExtraModifier = featureDefenseModifier(pPlot->getFeatureType());
			iModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iFeatureDefenseModifier = iExtraModifier;
			}
		}
		else
		{
			iExtraModifier = terrainDefenseModifier(pPlot->getTerrainType());
			iModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iTerrainDefenseModifier = iExtraModifier;
			}
		}
	}

	// if we are attacking to an plot with an unknown defender, the calc the modifier in reverse
	if (bAttackingUnknownDefender)
	{
		pAttacker = this;
	}

	// calc attacker bonueses
	if (pAttacker != NULL)
	{
		int iTempModifier = 0;		

		if (pAttackedPlot->isCity(true, getTeam()))
		{
			iExtraModifier = -pAttacker->cityAttackModifier();
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iCityAttackModifier = iExtraModifier;
			}

			if (pAttacker->isBarbarian())
			{
				iExtraModifier = GC.getDefineINT("CITY_BARBARIAN_DEFENSE_MODIFIER");
				iTempModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iCityBarbarianDefenseModifier = iExtraModifier;
				}
			}
		}

		if (pAttackedPlot->isHills())
		{
			iExtraModifier = -pAttacker->hillsAttackModifier();
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iHillsAttackModifier = iExtraModifier;
			}
		}
		
		if (pAttackedPlot->getFeatureType() != NO_FEATURE)
		{
			iExtraModifier = -pAttacker->featureAttackModifier(pAttackedPlot->getFeatureType());
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iFeatureAttackModifier = iExtraModifier;
			}
		}
		else
		{
			iExtraModifier = -pAttacker->terrainAttackModifier(pAttackedPlot->getTerrainType());
			iModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iTerrainAttackModifier = iExtraModifier;
			}
		}

		// only compute comparisions if we are the defender with a known attacker
		if (!bAttackingUnknownDefender)
		{
			FAssertMsg(pAttacker != this, "pAttacker is not expected to be equal with this");

			iExtraModifier = unitClassDefenseModifier(pAttacker->getUnitClassType());
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iClassDefenseModifier = iExtraModifier;
			}

			iExtraModifier = -pAttacker->unitClassAttackModifier(getUnitClassType());
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iClassAttackModifier = iExtraModifier;
			}

			if (pAttacker->getUnitCombatType() != NO_UNITCOMBAT)
			{
				iExtraModifier = unitCombatModifier(pAttacker->getUnitCombatType());
				iTempModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iCombatModifierA = iExtraModifier;
				}
			}
			if (getUnitCombatType() != NO_UNITCOMBAT)
			{
				iExtraModifier = -pAttacker->unitCombatModifier(getUnitCombatType());
				iTempModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iCombatModifierT = iExtraModifier;
				}
			}

			iExtraModifier = domainModifier(pAttacker->getDomainType());
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iDomainModifierA = iExtraModifier;
			}

			iExtraModifier = -pAttacker->domainModifier(getDomainType());
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iDomainModifierT = iExtraModifier;
			}

			if (pAttacker->isAnimal())
			{
				iExtraModifier = animalCombatModifier();
				iTempModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAnimalCombatModifierA = iExtraModifier;
				}
			}

			if (isAnimal())
			{
				iExtraModifier = -pAttacker->animalCombatModifier();
				iTempModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAnimalCombatModifierT = iExtraModifier;
				}
			}
		}

		// build 30: a land unit attacking from MacArthur's tile has no river or landing penalty while he has a move left
		const bool bWW2MacArthurLeap = (getWW2MacArthurLeap(pAttacker, pAttackedPlot) != NULL);

		if (!(pAttacker->isRiver()) && !bWW2MacArthurLeap)
		{
			if (pAttacker->plot()->isRiverCrossing(directionXY(pAttacker->plot(), pAttackedPlot)))
			{
				iExtraModifier = -GC.getRIVER_ATTACK_MODIFIER();
				iTempModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iRiverAttackModifier = iExtraModifier;
				}
			}
		}

		if (!(pAttacker->isAmphib()) && !bWW2MacArthurLeap)
		{
			if (!(pAttackedPlot->isWater()) && pAttacker->plot()->isWater())
			{
				iExtraModifier = -GC.getAMPHIB_ATTACK_MODIFIER();
				iTempModifier += iExtraModifier;
				if (pCombatDetails != NULL)
				{
					pCombatDetails->iAmphibAttackModifier = iExtraModifier;
				}
			}
		}

		if (pAttacker->getKamikazePercent() != 0)
		{
			iExtraModifier = pAttacker->getKamikazePercent();
			iTempModifier += iExtraModifier;
			if (pCombatDetails != NULL)
			{
				pCombatDetails->iKamikazeModifier = iExtraModifier;
			}
		}
		
		// if we are attacking an unknown defender, then use the reverse of the modifier
		if (bAttackingUnknownDefender)
		{
			iModifier -= iTempModifier;
		}
		else
		{
			iModifier += iTempModifier;
		}
	}

	if (pCombatDetails != NULL)
	{
		pCombatDetails->iModifierTotal = iModifier;
		pCombatDetails->iBaseCombatStr = baseCombatStr();
	}

	if (iModifier > 0)
	{
		iCombat = (baseCombatStr() * (iModifier + 100));
	}
	else
	{
		iCombat = ((baseCombatStr() * 10000) / (100 - iModifier));
	}

	if (pCombatDetails != NULL)
	{
		pCombatDetails->iCombat = iCombat;
		pCombatDetails->iMaxCombatStr = std::max(1, iCombat);
		pCombatDetails->iCurrHitPoints = currHitPoints();
		pCombatDetails->iMaxHitPoints = maxHitPoints();
		pCombatDetails->iCurrCombatStr = ((pCombatDetails->iMaxCombatStr * pCombatDetails->iCurrHitPoints) / pCombatDetails->iMaxHitPoints);
	}

	return std::max(1, iCombat);
}


int CvUnit::currCombatStr(const CvPlot* pPlot, const CvUnit* pAttacker, CombatDetails* pCombatDetails) const
{
	return ((maxCombatStr(pPlot, pAttacker, pCombatDetails) * currHitPoints()) / maxHitPoints());
}


int CvUnit::currFirepower(const CvPlot* pPlot, const CvUnit* pAttacker) const
{
	return ((maxCombatStr(pPlot, pAttacker) + currCombatStr(pPlot, pAttacker) + 1) / 2);
}

// this nomalizes str by firepower, useful for quick odds calcs
// the effect is that a damaged unit will have an effective str lowered by firepower/maxFirepower
// doing the algebra, this means we mulitply by 1/2(1 + currHP)/maxHP = (maxHP + currHP) / (2 * maxHP)
int CvUnit::currEffectiveStr(const CvPlot* pPlot, const CvUnit* pAttacker, CombatDetails* pCombatDetails) const
{
	int currStr = currCombatStr(pPlot, pAttacker, pCombatDetails);

	currStr *= (maxHitPoints() + currHitPoints());
	currStr /= (2 * maxHitPoints());
	
	return currStr;
}

float CvUnit::maxCombatStrFloat(const CvPlot* pPlot, const CvUnit* pAttacker) const
{
	return (((float)(maxCombatStr(pPlot, pAttacker))) / 100.0f);
}


float CvUnit::currCombatStrFloat(const CvPlot* pPlot, const CvUnit* pAttacker) const
{
	return (((float)(currCombatStr(pPlot, pAttacker))) / 100.0f);
}


bool CvUnit::canFight() const
{
	return (baseCombatStr() > 0);
}


bool CvUnit::canAttack() const
{
	if (!canFight())
	{
		return false;
	}

	if (isOnlyDefensive())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 26): a Ko-hyoteki midget submarine attacks only from the submarine
	// that carries it or from a city. Beached on open land it is a wreck that can neither fight well nor strike.
	if (isWW2KoHyoteki() && !plot()->isWater() && !plot()->isCity(true))
	{
		return false;
	}

	return true;
}

// WWII in the Pacific+ (Tigranes, build 26 patch): true for a Ko-hyoteki midget submarine. It is a land unit
// (so it rides a submarine as cargo, like a spy) that attacks only ships: see canMoveInto, CvPlot::getBestDefender
// and updateCombat.
bool CvUnit::isWW2KoHyoteki() const
{
	static int iWW2KoHyoteki = -2;
	if (iWW2KoHyoteki == -2)
	{
		iWW2KoHyoteki = GC.getInfoTypeForString("UNIT_KO_HYOTEKI", true);
	}
	return (iWW2KoHyoteki >= 0 && getUnitType() == iWW2KoHyoteki);
}

// WWII in the Pacific+ (Tigranes, build 29): midget submarine targets. A cargo ship is a Transport or Liberty Ship
// (UNITCLASS_TRANSPORT) or a Merchant Ship (UNITCLASS_WORKBOAT); a battleship is any UNITCLASS_BATTLESHIP* class.
bool CvUnit::isWW2CargoShip() const
{
	static int iTransport = -2, iMerchant = -2;
	if (iTransport == -2)
	{
		iTransport = GC.getInfoTypeForString("UNITCLASS_TRANSPORT", true);
		iMerchant = GC.getInfoTypeForString("UNITCLASS_WORKBOAT", true);
	}
	const int iClass = getUnitClassType();
	return (getDomainType() == DOMAIN_SEA && iClass >= 0 && (iClass == iTransport || iClass == iMerchant));
}

bool CvUnit::isWW2Battleship() const
{
	const int iClass = getUnitClassType();
	return (getDomainType() == DOMAIN_SEA && iClass >= 0 && strncmp(GC.getUnitClassInfo((UnitClassTypes)iClass).getType(), "UNITCLASS_BATTLESHIP", 20) == 0);
}

bool CvUnit::isWW2Destroyer() const
{
	const int iClass = getUnitClassType();
	return (getDomainType() == DOMAIN_SEA && iClass >= 0 && strncmp(GC.getUnitClassInfo((UnitClassTypes)iClass).getType(), "UNITCLASS_DESTROYER", 19) == 0);
}

// WWII in the Pacific+ (Tigranes, build 36): "they also should loose against destroyers like 99 times out of 100".
// Strength cannot give that at every health (a half-dead destroyer needs two hits), so the chance is fixed:
// WW2_MIDGET_VS_DESTROYER_WIN_PERCENT. Used by resolveCombat, getCombatOdds and AI_attackOdds, so the odds shown are
// the odds played. -1: not a midget against a destroyer, normal combat.
int CvUnit::getWW2MidgetWinPercentVs(const CvUnit* pDefender) const
{
	if (pDefender == NULL || !isWW2KoHyoteki() || !pDefender->isWW2Destroyer())
	{
		return -1;
	}
	return std::max(0, std::min(100, getWW2Define("WW2_MIDGET_VS_DESTROYER_WIN_PERCENT", 1)));
}

// WWII in the Pacific+ (Tigranes, build 36): a midget that got through used to end in the "withdrew" branch of
// updateCombat, which never looked at bSuicide, so it lived to attack again. It is now lost there too.
void CvUnit::loseWW2MidgetAfterHit(CvUnit* pDefender, const CvPlot* pPlot)
{
	const int iHealth = (100 * pDefender->currHitPoints()) / std::max(1, pDefender->maxHitPoints());
	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_MIDGET_HIT_YOU", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), iHealth);
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	szBuffer = gDLL->getText("TXT_KEY_WW2_MIDGET_HIT_ENEMY", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), iHealth);
	gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	kill(true);
}

// true when a warship (a ship that can fight and is not a cargo ship) of the same owner shares the tile
bool CvUnit::isWW2EscortedCargoShip() const
{
	const CvPlot* pPlot = plot();
	if (pPlot == NULL)
	{
		return false;
	}
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		const CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit != this && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_SEA
			&& !pLoopUnit->isCargo() && pLoopUnit->canFight() && !pLoopUnit->isWW2CargoShip())
		{
			return true;
		}
	}
	return false;
}

// The combat limit against one defender: a Ko-hyoteki can sink a cargo ship that has no warship with it
// (Tigran, 17 Dec 2026); against every other ship it stops at its combat limit (75).
int CvUnit::ww2CombatLimitVs(const CvUnit* pDefender) const
{
	if (pDefender != NULL && isWW2KoHyoteki() && pDefender->isWW2CargoShip() && !pDefender->isWW2EscortedCargoShip())
	{
		return GC.getMAX_HIT_POINTS();
	}
	return combatLimit();
}

/************************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 28): counter-battery fire.                                         */
/* Field artillery (a land unit with range bombard: Artillery and Mobile Artillery; Garrisons have none) no */
/* longer attacks a stack in the old suicidal way. It may attack a tile only if an enemy field artillery    */
/* unit is there, and then it fights one of those guns, picked at random, one on one: normal combat, no     */
/* collateral damage, and the loser can be destroyed (combat limit 100). Everything else it does with       */
/* range bombard. See CvPlot::getBestDefender, canMoveInto, canAttack, combatLimit and updateCombat.        */
/* While a unit fires a bombardment (range bombard, city bombard, opportunity fire, and the AI weighing one) */
/* a CvWW2BombardFire object is alive, and getBestDefender gives the usual best defender instead.           */
/************************************************************************************************************/
int CvWW2BombardFire::s_iDepth = 0;
CvWW2BombardFire::CvWW2BombardFire() { ++s_iDepth; }
CvWW2BombardFire::~CvWW2BombardFire() { --s_iDepth; }
bool CvWW2BombardFire::isActive() { return (s_iDepth > 0); }

bool CvUnit::isWW2FieldArtillery() const
{
	return (getDomainType() == DOMAIN_LAND && getDCMBombRange() > 0 && bombardRate() > 0);
}

bool CvUnit::isWW2CounterBattery() const
{
	return (isWW2FieldArtillery() && GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD));
}

// WWII in the Pacific+ (Tigranes, build 28): a damaged gun or ship bombards with what it has left. At half
// health it does half the damage, to units, to city defenses and as collateral damage.
int CvUnit::ww2HealthScaled(int iValue) const
{
	return (iValue * currHitPoints()) / std::max(1, maxHitPoints());
}
bool CvUnit::canAttack(const CvUnit& defender) const
{
	if (!canAttack())
	{
		return false;
	}

	if (defender.getDamage() >= ww2CombatLimitVs(&defender))
	{
		return false;
	}

	// Artillery can't amphibious attack
	if (plot()->isWater() && !defender.plot()->isWater())
	{
		// WW2 build 28: combatLimit() is 100 for field artillery now, so test it by name
		// WW2 build 29: a Ko-hyoteki (combat limit 75) may still attack ships in a port city
		if ((combatLimit() < 100 && !(isWW2KoHyoteki() && defender.getDomainType() == DOMAIN_SEA)) || isWW2CounterBattery())
		{
			return false;
		}
	}

	return true;
}

bool CvUnit::canDefend(const CvPlot* pPlot) const
{
	if (pPlot == NULL)
	{
		pPlot = plot();
	}

	if (!canFight())
	{
		return false;
	}

	if (!pPlot->isValidDomainForAction(*this))
	{
		if (GC.getDefineINT("LAND_UNITS_CAN_ATTACK_WATER_CITIES") == 0)
		{
			return false;
		}
	}

	return true;
}


bool CvUnit::canSiege(TeamTypes eTeam) const
{
	if (!canDefend())
	{
		return false;
	}

	if (!isEnemy(eTeam))
	{
		return false;
	}

	if (!isNeverInvisible())
	{
		return false;
	}

	return true;
}


int CvUnit::airBaseCombatStr() const
{
	return m_pUnitInfo->getAirCombat();
}


int CvUnit::airMaxCombatStr(const CvUnit* pOther) const
{
	int iModifier;
	int iCombat;

	if (airBaseCombatStr() == 0)
	{
		return 0;
	}

	iModifier = getExtraCombatPercent();

	if (getKamikazePercent() != 0)
	{
		iModifier += getKamikazePercent();
	}

	// build 35 (bug, Tigran 27 Dec 2026: "leave the promotions alone, unless this is happening with planes without surprise
	// across the game"): getExtraCombatPercent was added a second time here, so a plane's Combat promotions counted double
	// in every air strike, port raid and dogfight, for every plane (Combat III gave +60%, not +30%). Counted once now, as on
	// land and at sea.

	if (NULL != pOther)
	{
		if (pOther->getUnitCombatType() != NO_UNITCOMBAT)
		{
			iModifier += unitCombatModifier(pOther->getUnitCombatType());
		}

		iModifier += domainModifier(pOther->getDomainType());

		if (pOther->isAnimal())
		{
			iModifier += animalCombatModifier();
		}
	}

	if (iModifier > 0)
	{
		iCombat = (airBaseCombatStr() * (iModifier + 100));
	}
	else
	{
		iCombat = ((airBaseCombatStr() * 10000) / (100 - iModifier));
	}

	return std::max(1, iCombat);
}


int CvUnit::airCurrCombatStr(const CvUnit* pOther) const
{
	return ((airMaxCombatStr(pOther) * currHitPoints()) / maxHitPoints());
}


float CvUnit::airMaxCombatStrFloat(const CvUnit* pOther) const
{
	return (((float)(airMaxCombatStr(pOther))) / 100.0f);
}


float CvUnit::airCurrCombatStrFloat(const CvUnit* pOther) const
{
	return (((float)(airCurrCombatStr(pOther))) / 100.0f);
}


int CvUnit::combatLimit() const
{
	// WW2 build 28: a counter-battery fight can destroy the losing gun (Artillery has a combat limit of 85)
	if (isWW2CounterBattery())
	{
		return GC.getMAX_HIT_POINTS();
	}
	return m_pUnitInfo->getCombatLimit();
}


int CvUnit::airCombatLimit() const
{
	return m_pUnitInfo->getAirCombatLimit();
}


bool CvUnit::canAirAttack() const
{
	return (airBaseCombatStr() > 0);
}


bool CvUnit::canAirDefend(const CvPlot* pPlot) const
{
	if (pPlot == NULL)
	{
		pPlot = plot();
	}

	if (maxInterceptionProbability() == 0)
	{
		return false;
	}

	if (getDomainType() != DOMAIN_AIR)
	{
		if (!pPlot->isValidDomainForLocation(*this))
		{
			return false;
		}
	}

	return true;
}


int CvUnit::airCombatDamage(const CvUnit* pDefender) const
{
	CvCity* pCity;
	CvPlot* pPlot;
	int iOurStrength;
	int iTheirStrength;
	int iStrengthFactor;
	int iDamage;

	pPlot = pDefender->plot();

	iOurStrength = airCurrCombatStr(pDefender);
	FAssertMsg(iOurStrength > 0, "Air combat strength is expected to be greater than zero");
	iTheirStrength = pDefender->maxCombatStr(pPlot, this);

	iStrengthFactor = ((iOurStrength + iTheirStrength + 1) / 2);

	iDamage = std::max(1, ((GC.getDefineINT("AIR_COMBAT_DAMAGE") * (iOurStrength + iStrengthFactor)) / (iTheirStrength + iStrengthFactor)));

	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		iDamage *= std::max(0, (pCity->getAirModifier() + 100));
		iDamage /= 100;
	}

	return iDamage;
}


int CvUnit::rangeCombatDamage(const CvUnit* pDefender) const
{
	CvPlot* pPlot;
	int iOurStrength;
	int iTheirStrength;
	int iStrengthFactor;
	int iDamage;

	pPlot = pDefender->plot();

	iOurStrength = airCurrCombatStr(pDefender);
	FAssertMsg(iOurStrength > 0, "Combat strength is expected to be greater than zero");
	iTheirStrength = pDefender->maxCombatStr(pPlot, this);

	iStrengthFactor = ((iOurStrength + iTheirStrength + 1) / 2);

	iDamage = std::max(1, ((GC.getDefineINT("RANGE_COMBAT_DAMAGE") * (iOurStrength + iStrengthFactor)) / (iTheirStrength + iStrengthFactor)));

	return iDamage;
}


CvUnit* CvUnit::bestInterceptor(const CvPlot* pPlot) const
{
	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	iBestValue = 0;
	pBestUnit = NULL;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (isEnemy(GET_PLAYER((PlayerTypes)iI).getTeam()) && !isInvisible(GET_PLAYER((PlayerTypes)iI).getTeam(), false, false))
			{
				for(pLoopUnit = GET_PLAYER((PlayerTypes)iI).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iI).nextUnit(&iLoop))
				{
					if (pLoopUnit->canAirDefend())
					{
						if (!pLoopUnit->isMadeInterception())
						{
							if ((pLoopUnit->getDomainType() != DOMAIN_AIR) || !(pLoopUnit->hasMoved()))
							{
								if ((pLoopUnit->getDomainType() != DOMAIN_AIR) || (pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT))
								{
									if (plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) <= pLoopUnit->airRange())
									{
										iValue = pLoopUnit->currInterceptionProbability();

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestUnit = pLoopUnit;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	return pBestUnit;
}


CvUnit* CvUnit::bestSeaPillageInterceptor(CvUnit* pPillager, int iMinOdds) const
{
	CvUnit* pBestUnit = NULL;

	for (int iDX = -1; iDX <= 1; ++iDX)
	{
		for (int iDY = -1; iDY <= 1; ++iDY)
		{
			CvPlot* pLoopPlot = plotXY(pPillager->getX_INLINE(), pPillager->getY_INLINE(), iDX, iDY);

			if (NULL != pLoopPlot)
			{
				CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();

				while (NULL != pUnitNode)
				{
					CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

					if (NULL != pLoopUnit)
					{
						if (pLoopUnit->area() == pPillager->plot()->area())
						{
							if (!pLoopUnit->isInvisible(getTeam(), false))
							{
								if (isEnemy(pLoopUnit->getTeam()))
								{
									if (DOMAIN_SEA == pLoopUnit->getDomainType())
									{
										if (ACTIVITY_PATROL == pLoopUnit->getGroup()->getActivityType())
										{
											if (NULL == pBestUnit || pLoopUnit->isBetterDefenderThan(pBestUnit, this))
											{
												if (getCombatOdds(pPillager, pLoopUnit) < iMinOdds)
												{
													pBestUnit = pLoopUnit;
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	return pBestUnit;
}


bool CvUnit::isAutomated() const
{
	return getGroup()->isAutomated();
}


bool CvUnit::isWaiting() const
{
	return getGroup()->isWaiting();
}


bool CvUnit::isFortifyable() const
{
	if (!canFight() || noDefensiveBonus() || ((getDomainType() != DOMAIN_LAND) && (getDomainType() != DOMAIN_IMMOBILE)))
	{
		return false;
	}

	return true;
}


int CvUnit::fortifyModifier() const
{
	if (!isFortifyable())
	{
		return 0;
	}

	return (getFortifyTurns() * GC.getFORTIFY_MODIFIER_PER_TURN());
}


int CvUnit::experienceNeeded() const
{
	// Use python to determine pillage amounts...
	int iExperienceNeeded;
	long lExperienceNeeded;

	lExperienceNeeded = 0;
	iExperienceNeeded = 0;

	CyArgsList argsList;
	argsList.add(getLevel());	// pass in the units level
	argsList.add(getOwnerINLINE());	// pass in the units 

	gDLL->getPythonIFace()->callFunction(PYGameModule, "getExperienceNeeded", argsList.makeFunctionArgs(),&lExperienceNeeded);

	iExperienceNeeded = (int)lExperienceNeeded;

	return iExperienceNeeded;
}


int CvUnit::attackXPValue() const
{
	return m_pUnitInfo->getXPValueAttack();
}


int CvUnit::defenseXPValue() const
{
	return m_pUnitInfo->getXPValueDefense();
}


int CvUnit::maxXPValue() const
{
	int iMaxValue;

	iMaxValue = MAX_INT;

	if (isAnimal())
	{
		iMaxValue = std::min(iMaxValue, GC.getDefineINT("ANIMAL_MAX_XP_VALUE"));
	}

	if (isBarbarian())
	{
		iMaxValue = std::min(iMaxValue, GC.getDefineINT("BARBARIAN_MAX_XP_VALUE"));
	}

	return iMaxValue;
}


int CvUnit::firstStrikes() const
{
	return std::max(0, (m_pUnitInfo->getFirstStrikes() + getExtraFirstStrikes()));
}


int CvUnit::chanceFirstStrikes() const
{
	return std::max(0, (m_pUnitInfo->getChanceFirstStrikes() + getExtraChanceFirstStrikes()));
}


int CvUnit::maxFirstStrikes() const
{
	return (firstStrikes() + chanceFirstStrikes());
}


bool CvUnit::isRanged() const
{
	int i;
	CvUnitInfo * pkUnitInfo = &getUnitInfo();
	for ( i = 0; i < pkUnitInfo->getGroupDefinitions(); i++ )
	{
		if ( !getArtInfo(i, GET_PLAYER(getOwnerINLINE()).getCurrentEra())->getActAsRanged() )
		{
			return false;
		}
	}	
	return true;
}


bool CvUnit::alwaysInvisible() const
{
	return m_pUnitInfo->isInvisible();
}


bool CvUnit::immuneToFirstStrikes() const
{
	return (m_pUnitInfo->isFirstStrikeImmune() || (getImmuneToFirstStrikesCount() > 0));
}


bool CvUnit::noDefensiveBonus() const
{
	return m_pUnitInfo->isNoDefensiveBonus();
}


bool CvUnit::ignoreBuildingDefense() const
{
	return m_pUnitInfo->isIgnoreBuildingDefense();
}


bool CvUnit::canMoveImpassable() const
{
	return m_pUnitInfo->isCanMoveImpassable();
}

bool CvUnit::canMoveAllTerrain() const
{
	return m_pUnitInfo->isCanMoveAllTerrain();
}

bool CvUnit::flatMovementCost() const
{
	return m_pUnitInfo->isFlatMovementCost();
}


bool CvUnit::ignoreTerrainCost() const
{
	return m_pUnitInfo->isIgnoreTerrainCost();
}


bool CvUnit::isNeverInvisible() const
{
	return (!alwaysInvisible() && (getInvisibleType() == NO_INVISIBLE));
}


bool CvUnit::isInvisible(TeamTypes eTeam, bool bDebug, bool bCheckCargo) const
{
	if (bDebug && GC.getGameINLINE().isDebugMode())
	{
		return false;
	}

	if (getTeam() == eTeam)
	{
		return false;
	}

	if (alwaysInvisible())
	{
		return true;
	}

	if (bCheckCargo && isCargo())
	{
		return true;
	}

	if (getInvisibleType() == NO_INVISIBLE)
	{
		return false;
	}

	return !(plot()->isInvisibleVisible(eTeam, getInvisibleType()));
}


bool CvUnit::isNukeImmune() const
{
	return m_pUnitInfo->isNukeImmune();
}


int CvUnit::maxInterceptionProbability() const
{
	return std::max(0, m_pUnitInfo->getInterceptionProbability() + getExtraIntercept());
}


int CvUnit::currInterceptionProbability() const
{
	if (getDomainType() != DOMAIN_AIR)
	{
		return maxInterceptionProbability();
	}
	else
	{
		return ((maxInterceptionProbability() * currHitPoints()) / maxHitPoints());
	}
}


int CvUnit::evasionProbability() const
{
	return std::max(0, m_pUnitInfo->getEvasionProbability() + getExtraEvasion());
}


// WWII in the Pacific+ (Tigranes, build 34; Tigran, 27 Dec 2026: "make 20% withdrawal chance to Zippos and all 45 marines",
// as a beaten landing that goes back aboard): a land unit attacking from a ship has no withdrawal chance in the stock game,
// except the Marine '45 class (Marine '45, U.S. Marine '45, ANZAC Infantry '45) and the Zippo, which keep theirs (20) and
// stay aboard when they withdraw. Cost: one cached class compare, only for land units on water.
static bool isWW2WithdrawsFromShip(const CvUnit* pUnit)
{
	static UnitClassTypes eMarine = NO_UNITCLASS;
	static UnitClassTypes eZippo = NO_UNITCLASS;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eMarine = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_MARINE_3", true);
		eZippo = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_ZIPPO", true);
		bLookedUp = true;
	}
	UnitClassTypes eClass = pUnit->getUnitClassType();
	return (eClass != NO_UNITCLASS && (eClass == eMarine || eClass == eZippo));
}

int CvUnit::withdrawalProbability() const
{
	if (getDomainType() == DOMAIN_LAND && plot()->isWater() && !isWW2WithdrawsFromShip(this))
	{
		return 0;
	}

	return std::max(0, (m_pUnitInfo->getWithdrawalProbability() + getExtraWithdrawal()));
}


int CvUnit::collateralDamage() const
{
	return std::max(0, (m_pUnitInfo->getCollateralDamage()));
}


int CvUnit::collateralDamageLimit() const
{
	return std::max(0, m_pUnitInfo->getCollateralDamageLimit() * GC.getMAX_HIT_POINTS() / 100);
}


int CvUnit::collateralDamageMaxUnits() const
{
	return std::max(0, m_pUnitInfo->getCollateralDamageMaxUnits());
}


int CvUnit::cityAttackModifier() const
{
	return (m_pUnitInfo->getCityAttackModifier() + getExtraCityAttackPercent());
}


int CvUnit::cityDefenseModifier() const
{
	return (m_pUnitInfo->getCityDefenseModifier() + getExtraCityDefensePercent());
}


int CvUnit::animalCombatModifier() const
{
	return m_pUnitInfo->getAnimalCombatModifier();
}


int CvUnit::hillsAttackModifier() const
{
	return (m_pUnitInfo->getHillsAttackModifier() + getExtraHillsAttackPercent());
}


int CvUnit::hillsDefenseModifier() const
{
	return (m_pUnitInfo->getHillsDefenseModifier() + getExtraHillsDefensePercent());
}


int CvUnit::terrainAttackModifier(TerrainTypes eTerrain) const
{
	FAssertMsg(eTerrain >= 0, "eTerrain is expected to be non-negative (invalid Index)");
	FAssertMsg(eTerrain < GC.getNumTerrainInfos(), "eTerrain is expected to be within maximum bounds (invalid Index)");
	return (m_pUnitInfo->getTerrainAttackModifier(eTerrain) + getExtraTerrainAttackPercent(eTerrain));
}


int CvUnit::terrainDefenseModifier(TerrainTypes eTerrain) const
{
	FAssertMsg(eTerrain >= 0, "eTerrain is expected to be non-negative (invalid Index)");
	FAssertMsg(eTerrain < GC.getNumTerrainInfos(), "eTerrain is expected to be within maximum bounds (invalid Index)");
	return (m_pUnitInfo->getTerrainDefenseModifier(eTerrain) + getExtraTerrainDefensePercent(eTerrain));
}


int CvUnit::featureAttackModifier(FeatureTypes eFeature) const
{
	FAssertMsg(eFeature >= 0, "eFeature is expected to be non-negative (invalid Index)");
	FAssertMsg(eFeature < GC.getNumFeatureInfos(), "eFeature is expected to be within maximum bounds (invalid Index)");
	return (m_pUnitInfo->getFeatureAttackModifier(eFeature) + getExtraFeatureAttackPercent(eFeature));
}

int CvUnit::featureDefenseModifier(FeatureTypes eFeature) const
{
	FAssertMsg(eFeature >= 0, "eFeature is expected to be non-negative (invalid Index)");
	FAssertMsg(eFeature < GC.getNumFeatureInfos(), "eFeature is expected to be within maximum bounds (invalid Index)");
	return (m_pUnitInfo->getFeatureDefenseModifier(eFeature) + getExtraFeatureDefensePercent(eFeature));
}

int CvUnit::unitClassAttackModifier(UnitClassTypes eUnitClass) const
{
	FAssertMsg(eUnitClass >= 0, "eUnitClass is expected to be non-negative (invalid Index)");
	FAssertMsg(eUnitClass < GC.getNumUnitClassInfos(), "eUnitClass is expected to be within maximum bounds (invalid Index)");
	return m_pUnitInfo->getUnitClassAttackModifier(eUnitClass);
}


int CvUnit::unitClassDefenseModifier(UnitClassTypes eUnitClass) const
{
	FAssertMsg(eUnitClass >= 0, "eUnitClass is expected to be non-negative (invalid Index)");
	FAssertMsg(eUnitClass < GC.getNumUnitClassInfos(), "eUnitClass is expected to be within maximum bounds (invalid Index)");
	return m_pUnitInfo->getUnitClassDefenseModifier(eUnitClass);
}


int CvUnit::unitCombatModifier(UnitCombatTypes eUnitCombat) const
{
	FAssertMsg(eUnitCombat >= 0, "eUnitCombat is expected to be non-negative (invalid Index)");
	FAssertMsg(eUnitCombat < GC.getNumUnitCombatInfos(), "eUnitCombat is expected to be within maximum bounds (invalid Index)");
	return (m_pUnitInfo->getUnitCombatModifier(eUnitCombat) + getExtraUnitCombatModifier(eUnitCombat));
}


int CvUnit::domainModifier(DomainTypes eDomain) const
{
	FAssertMsg(eDomain >= 0, "eDomain is expected to be non-negative (invalid Index)");
	FAssertMsg(eDomain < NUM_DOMAIN_TYPES, "eDomain is expected to be within maximum bounds (invalid Index)");
	return (m_pUnitInfo->getDomainModifier(eDomain) + getExtraDomainModifier(eDomain));
}


int CvUnit::bombardRate() const
{
	return (m_pUnitInfo->getBombardRate() + getExtraBombardRate());
}


int CvUnit::airBombBaseRate() const
{
	return m_pUnitInfo->getBombRate();
}


int CvUnit::airBombCurrRate() const
{
	return ((airBombBaseRate() * currHitPoints()) / maxHitPoints());
}


SpecialUnitTypes CvUnit::specialCargo() const
{
	return ((SpecialUnitTypes)(m_pUnitInfo->getSpecialCargo()));
}


DomainTypes CvUnit::domainCargo() const
{
	return ((DomainTypes)(m_pUnitInfo->getDomainCargo()));
}


int CvUnit::cargoSpace() const
{
	return m_iCargoCapacity;
}

void CvUnit::changeCargoSpace(int iChange)
{
	if (iChange != 0)
	{
		m_iCargoCapacity += iChange;
		FAssert(m_iCargoCapacity >= 0);
		setInfoBarDirty(true);
	}
}

bool CvUnit::isFull() const
{
	return (getCargo() >= cargoSpace());
}


int CvUnit::cargoSpaceAvailable(SpecialUnitTypes eSpecialCargo, DomainTypes eDomainCargo) const
{
	if (!isWW2SpecialCargoAllowed(getUnitType(), eSpecialCargo)) // build 36: helicopters take civilians too
	{
		return 0;
	}

	if (domainCargo() != NO_DOMAIN)
	{
		if (domainCargo() != eDomainCargo)
		{
			return 0;
		}
	}

	return std::max(0, (cargoSpace() - getCargo()));
}


bool CvUnit::hasCargo() const
{
	return (getCargo() > 0);
}


bool CvUnit::canCargoAllMove() const
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvPlot* pPlot;

	pPlot = plot();

	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (pLoopUnit->getDomainType() == DOMAIN_LAND)
			{
				if (!(pLoopUnit->canMove()))
				{
					return false;
				}
			}
		}
	}

	return true;
}

bool CvUnit::canCargoEnterArea(TeamTypes eTeam, const CvArea* pArea, bool bIgnoreRightOfPassage) const
{
	CvPlot* pPlot = plot();

	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (!pLoopUnit->canEnterArea(eTeam, pArea, bIgnoreRightOfPassage))
			{
				return false;
			}
		}
	}

	return true;
}

int CvUnit::getUnitAICargo(UnitAITypes eUnitAI) const
{
	int iCount = 0;

	std::vector<CvUnit*> aCargoUnits;
	getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		if (aCargoUnits[i]->AI_getUnitAIType() == eUnitAI)
		{
			++iCount;
		}
	}

	return iCount;
}


int CvUnit::getID() const
{
	return m_iID;
}


int CvUnit::getIndex() const
{
	return (getID() & FLTA_INDEX_MASK);
}


IDInfo CvUnit::getIDInfo() const
{
	IDInfo unit(getOwnerINLINE(), getID());
	return unit;
}


void CvUnit::setID(int iID)
{
	m_iID = iID;
}


int CvUnit::getGroupID() const
{
	return m_iGroupID;
}


bool CvUnit::isInGroup() const
{
	return(getGroupID() != FFreeList::INVALID_INDEX);
}


bool CvUnit::isGroupHead() const // XXX is this used???
{
	return (getGroup()->getHeadUnit() == this);
}


CvSelectionGroup* CvUnit::getGroup() const
{
	return GET_PLAYER(getOwnerINLINE()).getSelectionGroup(getGroupID());
}


bool CvUnit::canJoinGroup(const CvPlot* pPlot, CvSelectionGroup* pSelectionGroup) const
{
	CvUnit* pHeadUnit;
	
	// do not allow someone to join a group that is about to be split apart
	// this prevents a case of a never-ending turn
	if (pSelectionGroup->AI_isForceSeparate())
	{
		return false;
	}
	
	if (pSelectionGroup->getOwnerINLINE() == NO_PLAYER)
	{
		pHeadUnit = pSelectionGroup->getHeadUnit();

		if (pHeadUnit != NULL)
		{
			if (pHeadUnit->getOwnerINLINE() != getOwnerINLINE())
			{
				return false;
			}
		}
	}
	else
	{
		if (pSelectionGroup->getOwnerINLINE() != getOwnerINLINE())
		{
			return false;
		}
	}

	if (pSelectionGroup->getNumUnits() > 0)
	{
		if (!(pSelectionGroup->atPlot(pPlot)))
		{
			return false;
		}

		if (pSelectionGroup->getDomainType() != getDomainType())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 32): a computer player's Naval Air Station (0 moves) and its ships never share
		// a stack: a stack moves only when every unit in it can, so escorts that joined one stayed in port for good.
		if (getDomainType() == DOMAIN_SEA && !isHuman())
		{
			CvUnit* pStackHead = pSelectionGroup->getHeadUnit();
			if (pStackHead != NULL && (baseMoves() <= 0) != (pStackHead->baseMoves() <= 0))
			{
				return false;
			}
		}

		// WWII in the Pacific+ (Tigranes, build 24): an AI task force keeps its roster. Its ships only group
		// with ships of the same task force, and other ships never join its stack (CvWW2TaskForce.cpp).
		if (getDomainType() == DOMAIN_SEA && !isHuman() && GET_PLAYER(getOwnerINLINE()).AI_ww2NumTaskForces() > 0)
		{
			CvUnit* pGroupHead = pSelectionGroup->getHeadUnit();
			if (pGroupHead != NULL && GET_PLAYER(getOwnerINLINE()).AI_ww2TaskForceIndex(this) != GET_PLAYER(getOwnerINLINE()).AI_ww2TaskForceIndex(pGroupHead))
			{
				return false;
			}
		}
	}

	return true;
}


void CvUnit::joinGroup(CvSelectionGroup* pSelectionGroup, bool bRemoveSelected, bool bRejoin)
{
	CvSelectionGroup* pOldSelectionGroup;
	CvSelectionGroup* pNewSelectionGroup;
	CvPlot* pPlot;

	pOldSelectionGroup = GET_PLAYER(getOwnerINLINE()).getSelectionGroup(getGroupID());

	if ((pSelectionGroup != pOldSelectionGroup) || (pOldSelectionGroup == NULL))
	{
		pPlot = plot();

		if (pSelectionGroup != NULL)
		{
			pNewSelectionGroup = pSelectionGroup;
		}
		else
		{
			if (bRejoin)
			{
				pNewSelectionGroup = GET_PLAYER(getOwnerINLINE()).addSelectionGroup();
				pNewSelectionGroup->init(pNewSelectionGroup->getID(), getOwnerINLINE());
			}
			else
			{
				pNewSelectionGroup = NULL;
			}
		}

		if ((pNewSelectionGroup == NULL) || canJoinGroup(pPlot, pNewSelectionGroup))
		{
			if (pOldSelectionGroup != NULL)
			{
				bool bWasHead = false;
				if (!isHuman())
				{
					if (pOldSelectionGroup->getNumUnits() > 1)
					{
						if (pOldSelectionGroup->getHeadUnit() == this)
						{
							bWasHead = true;
						}
					}
				}

				pOldSelectionGroup->removeUnit(this);

				// if we were the head, if the head unitAI changed, then force the group to separate (non-humans)
				if (bWasHead)
				{
					FAssert(pOldSelectionGroup->getHeadUnit() != NULL);
					if (pOldSelectionGroup->getHeadUnit()->AI_getUnitAIType() != AI_getUnitAIType())
					{
						pOldSelectionGroup->AI_makeForceSeparate();
					}
				}
			}

			if ((pNewSelectionGroup != NULL) && pNewSelectionGroup->addUnit(this, false))
			{
				m_iGroupID = pNewSelectionGroup->getID();
			}
			else
			{
				m_iGroupID = FFreeList::INVALID_INDEX;
			}

			if (getGroup() != NULL)
			{
				if (getGroup()->getNumUnits() > 1)
				{
					getGroup()->setActivityType(ACTIVITY_AWAKE);
				}
				else
				{
					GET_PLAYER(getOwnerINLINE()).updateGroupCycle(this);
				}
			}

			if (getTeam() == GC.getGameINLINE().getActiveTeam())
			{
				if (pPlot != NULL)
				{
					pPlot->setFlagDirty(true);
				}
			}

			if (pPlot == gDLL->getInterfaceIFace()->getSelectionPlot())
			{
				gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
			}
		}

		if (bRemoveSelected)
		{
			if (IsSelected())
			{
				gDLL->getInterfaceIFace()->removeFromSelectionList(this);
			}
		}
	}
}


int CvUnit::getHotKeyNumber()
{
	return m_iHotKeyNumber;
}


void CvUnit::setHotKeyNumber(int iNewValue)
{
	CvUnit* pLoopUnit;
	int iLoop;

	FAssert(getOwnerINLINE() != NO_PLAYER);

	if (getHotKeyNumber() != iNewValue)
	{
		if (iNewValue != -1)
		{
			for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
			{
				if (pLoopUnit->getHotKeyNumber() == iNewValue)
				{
					pLoopUnit->setHotKeyNumber(-1);
				}
			}
		}

		m_iHotKeyNumber = iNewValue;

		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
		}
	}
}


int CvUnit::getX() const
{
	return m_iX;
}


int CvUnit::getY() const
{
	return m_iY;
}


/* WWII in the Pacific+ (Tigranes, build 15): ships in a captured city. A ship above the red      */
/* health threshold (more than WW2_SHIP_ESCAPE_MIN_HEALTH percent, default 34, the bottom-panel  */
/* health bar turns red at 34% or less) moves to the first adjacent water tile it may legally   */
/* enter (no enemy there, borders respected). Returns false if it can't, and the caller then     */
/* captures or kills it as before.                                                               */
bool CvUnit::doWW2EscapeCapturedCity(CvPlot* pCityPlot)
{
	static int iMinHealth = -1;
	if (iMinHealth < 0)
	{
		iMinHealth = std::max(0, std::min(100, GC.getDefineINT("WW2_SHIP_ESCAPE_MIN_HEALTH")));
		if (iMinHealth == 0)
		{
			iMinHealth = 34;
		}
	}

	if (currHitPoints() * 100 <= maxHitPoints() * iMinHealth)
	{
		return false;
	}

	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pAdjacentPlot = plotDirection(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), ((DirectionTypes)iI));
		if (pAdjacentPlot == NULL || !pAdjacentPlot->isWater())
		{
			continue;
		}
		if (pAdjacentPlot->isVisibleEnemyUnit(this) || !canMoveInto(pAdjacentPlot))
		{
			continue;
		}

		CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_SHIP_ESCAPED_CITY", getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, NULL, MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WARNING_TEXT"), pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE());

		joinGroup(NULL);
		setXY(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE());
		return true;
	}

	return false;
}

void CvUnit::setXY(int iX, int iY, bool bGroup, bool bUpdate, bool bShow, bool bCheckPlotVisible)
{
	CLLNode<IDInfo>* pUnitNode;
	CvCity* pOldCity;
	CvCity* pNewCity;
	CvCity* pWorkingCity;
	CvUnit* pTransportUnit;
	CvUnit* pLoopUnit;
	CvPlot* pOldPlot;
	CvPlot* pNewPlot;
	CvPlot* pLoopPlot;
	CLinkList<IDInfo> oldUnits;
	ActivityTypes eOldActivityType;
	int iI;

	// OOS!! Temporary for Out-of-Sync madness debugging...
	if (GC.getLogging())
	{
		if (gDLL->getChtLvl() > 0)
		{
			char szOut[1024];
			sprintf(szOut, "Player %d Unit %d (%S's %S) moving from %d:%d to %d:%d\n", getOwnerINLINE(), getID(), GET_PLAYER(getOwnerINLINE()).getNameKey(), getName().GetCString(), getX_INLINE(), getY_INLINE(), iX, iY);
			gDLL->messageControlLog(szOut);
		}
	}

	FAssert(!at(iX, iY));
	FAssert(!isFighting());
	FAssert((iX == INVALID_PLOT_COORD) || (GC.getMapINLINE().plotINLINE(iX, iY)->getX_INLINE() == iX));
	FAssert((iY == INVALID_PLOT_COORD) || (GC.getMapINLINE().plotINLINE(iX, iY)->getY_INLINE() == iY));

	if (getGroup() != NULL)
	{
		eOldActivityType = getGroup()->getActivityType();
	}
	else
	{
		eOldActivityType = NO_ACTIVITY;
	}

	setBlockading(false);

	if (!bGroup || isCargo())
	{
		joinGroup(NULL, true);
		bShow = false;
	}

	pNewPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	if (pNewPlot != NULL)
	{
		pTransportUnit = getTransportUnit();

		if (pTransportUnit != NULL)
		{
			if (!(pTransportUnit->atPlot(pNewPlot)))
			{
				// WW2 build 30: landing from the ship onto the next tile costs the ship its moves (Gaius's rule);
				// a unit moved farther by a script or event is no landing
				if (plotDistance(pTransportUnit->getX_INLINE(), pTransportUnit->getY_INLINE(), pNewPlot->getX_INLINE(), pNewPlot->getY_INLINE()) == 1)
				{
					applyWW2LandingPenalty(pNewPlot);
				}
				setTransportUnit(NULL);
			}
		}

		if (canFight())
		{
			oldUnits.clear();

			pUnitNode = pNewPlot->headUnitNode();

			while (pUnitNode != NULL)
			{
				oldUnits.insertAtEnd(pUnitNode->m_data);
				pUnitNode = pNewPlot->nextUnitNode(pUnitNode);
			}

			pUnitNode = oldUnits.head();

			while (pUnitNode != NULL)
			{
				pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = oldUnits.next(pUnitNode);

				// build 37 fix: a ship that slipped out above took its cargo along; that cargo is no longer on this tile and
				// must not be jumped off the ship or killed here
				if (pLoopUnit != NULL && pLoopUnit->atPlot(pNewPlot))
				{
					if (isEnemy(pLoopUnit->getTeam(), pNewPlot) || pLoopUnit->isEnemy(getTeam()))
					{
						if (!pLoopUnit->canCoexistWithEnemyUnit(getTeam()))
						{
							// WWII in the Pacific+ (Tigranes, build 15): a ship in a city that falls slips out to a
							// free adjacent water tile if it is not in the red (more than 34% health); otherwise,
							// or if no tile is free, it is lost as before. At most 8 tiles checked per ship.
							if (pLoopUnit->getDomainType() == DOMAIN_SEA && pNewPlot->isCity() && pLoopUnit->doWW2EscapeCapturedCity(pNewPlot))
							{
								continue;
							}
							// build 37 (Tigran: "Only airborne (on intercept) planes in the city can escape to nearest friendly city or
							// fort if enemy captured the city. Other parked planes get destroyed"): CvPlayer::doWW2PlaneFromCapturedCity
							if (pLoopUnit->getDomainType() == DOMAIN_AIR && pNewPlot->isCity() && GET_PLAYER(pLoopUnit->getOwnerINLINE()).doWW2PlaneFromCapturedCity(pLoopUnit, pNewPlot, getOwnerINLINE()))
							{
								continue;
							}
							if (NO_UNITCLASS == pLoopUnit->getUnitInfo().getUnitCaptureClassType() && pLoopUnit->canDefend(pNewPlot))
							{
								pLoopUnit->jumpToNearestValidPlot(); // can kill unit
							}
							else
							{
								if (!m_pUnitInfo->isHiddenNationality() && !pLoopUnit->getUnitInfo().isHiddenNationality())
								{
									GET_TEAM(pLoopUnit->getTeam()).changeWarWeariness(getTeam(), *pNewPlot, GC.getDefineINT("WW_UNIT_CAPTURED"));
									GET_TEAM(getTeam()).changeWarWeariness(pLoopUnit->getTeam(), *pNewPlot, GC.getDefineINT("WW_CAPTURED_UNIT"));
									GET_TEAM(getTeam()).AI_changeWarSuccess(pLoopUnit->getTeam(), GC.getDefineINT("WAR_SUCCESS_UNIT_CAPTURING"));
								}

								if (!isNoCapture())
								{
									pLoopUnit->setCapturingPlayer(getOwnerINLINE());
								}

								pLoopUnit->kill(false, getOwnerINLINE());
							}
						}
					}
				}
			}
		}

		if (pNewPlot->isGoody(getTeam()))
		{
			GET_PLAYER(getOwnerINLINE()).doGoody(pNewPlot, this);
		}
	}

	pOldPlot = plot();

	if (pOldPlot != NULL)
	{
		pOldPlot->removeUnit(this, bUpdate && !hasCargo());

		pOldPlot->changeAdjacentSight(getTeam(), visibilityRange(), false, this, true);

		pOldPlot->area()->changeUnitsPerPlayer(getOwnerINLINE(), -1);
		pOldPlot->area()->changePower(getOwnerINLINE(), -(m_pUnitInfo->getPowerValue()));

		if (AI_getUnitAIType() != NO_UNITAI)
		{
			pOldPlot->area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), -1);
		}

		if (isAnimal())
		{
			pOldPlot->area()->changeAnimalsPerPlayer(getOwnerINLINE(), -1);
		}

		if (pOldPlot->getTeam() != getTeam() && (pOldPlot->getTeam() == NO_TEAM || !GET_TEAM(pOldPlot->getTeam()).isVassal(getTeam())))
		{
			GET_PLAYER(getOwnerINLINE()).changeNumOutsideUnits(-1);
		}

		setLastMoveTurn(GC.getGameINLINE().getTurnSlice());

		pOldCity = pOldPlot->getPlotCity();

		if (pOldCity != NULL)
		{
			if (isMilitaryHappiness())
			{
				pOldCity->changeMilitaryHappinessUnits(-1);
			}
		}

		pWorkingCity = pOldPlot->getWorkingCity();

		if (pWorkingCity != NULL)
		{
			if (canSiege(pWorkingCity->getTeam()))
			{
				pWorkingCity->AI_setAssignWorkDirty(true);
			}
		}

		if (pOldPlot->isWater())
		{
			for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				pLoopPlot = plotDirection(pOldPlot->getX_INLINE(), pOldPlot->getY_INLINE(), ((DirectionTypes)iI));

				if (pLoopPlot != NULL)
				{
					if (pLoopPlot->isWater())
					{
						pWorkingCity = pLoopPlot->getWorkingCity();

						if (pWorkingCity != NULL)
						{
							if (canSiege(pWorkingCity->getTeam()))
							{
								pWorkingCity->AI_setAssignWorkDirty(true);
							}
						}
					}
				}
			}
		}

		if (pOldPlot->isActiveVisible(true))
		{
			pOldPlot->updateMinimapColor();
		}

		if (pOldPlot == gDLL->getInterfaceIFace()->getSelectionPlot())
		{
			gDLL->getInterfaceIFace()->verifyPlotListColumn();

			gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
		}
	}

	if (pNewPlot != NULL)
	{
		if (pNewPlot != pOldPlot)
		{
			m_iWW2PlotTurn = GC.getGameINLINE().getGameTurn(); // WW2 build 30: arrival turn on this tile (crowded-city supply)
		}
		m_iX = pNewPlot->getX_INLINE();
		m_iY = pNewPlot->getY_INLINE();
	}
	else
	{
		m_iX = INVALID_PLOT_COORD;
		m_iY = INVALID_PLOT_COORD;
	}

	FAssertMsg(plot() == pNewPlot, "plot is expected to equal pNewPlot");

	if (pNewPlot != NULL)
	{
		pNewCity = pNewPlot->getPlotCity();

		if (pNewCity != NULL)
		{
			if (isEnemy(pNewCity->getTeam()) && !canCoexistWithEnemyUnit(pNewCity->getTeam()) && canFight())
			{
				GET_TEAM(getTeam()).changeWarWeariness(pNewCity->getTeam(), *pNewPlot, GC.getDefineINT("WW_CAPTURED_CITY"));
				GET_TEAM(getTeam()).AI_changeWarSuccess(pNewCity->getTeam(), GC.getDefineINT("WAR_SUCCESS_CITY_CAPTURING"));

				PlayerTypes eNewOwner = GET_PLAYER(getOwnerINLINE()).pickConqueredCityOwner(*pNewCity);

				if (NO_PLAYER != eNewOwner)
				{
					PlayerTypes eOldCityOwner = pNewCity->getOwnerINLINE(); // WW2 build 19
					GET_PLAYER(eNewOwner).acquireCity(pNewCity, true, false, true); // will delete the pointer
					pNewCity = NULL;
					// WW2 build 19: the empty Forts and Radar Stations around the city go to the conqueror
					doWW2CityCaptureClaims(pNewPlot, eNewOwner, eOldCityOwner);
					// build 37 patches: a city Japan took went to her vassal (CvPlayer::getWW2VassalClaim); Japan is told
					if (eNewOwner != getOwnerINLINE() && pNewPlot->getPlotCity() != NULL)
					{
						gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), gDLL->getText("TXT_KEY_WW2_CITY_TO_VASSAL", pNewPlot->getPlotCity()->getNameKey(), GET_PLAYER(eNewOwner).getCivilizationShortDescriptionKey()), "AS2D_CITYCAPTURE", MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), pNewPlot->getX_INLINE(), pNewPlot->getY_INLINE(), true, true);
						CvString szWW2Line;
						szWW2Line.Format("turn %d city at %d,%d taken by player %d goes to its vassal %d (vassal claim)\n", GC.getGameINLINE().getGameTurn(), pNewPlot->getX_INLINE(), pNewPlot->getY_INLINE(), (int)getOwnerINLINE(), (int)eNewOwner);
						gDLL->logMsg("WW2_Captures.log", szWW2Line);
					}
				}
			}
		}

		// WWII in the Pacific+ (Tigranes, build 13; Forts too since build 14): a land combat unit that enters
		// an enemy (or unowned) Radar Station or Fort captures it, and the tile changes owner. One check per move, no loop.
		// Build 32: the early helicopters capture them too, although they cannot capture cities (Tigran, 22 Dec).
		if (pNewCity == NULL && getDomainType() == DOMAIN_LAND && canFight() && (!isNoCapture() || isWW2Helicopter(getUnitType())) && !isBarbarian()
			&& isWW2ClaimImprovement(pNewPlot->getImprovementType())
			&& pNewPlot->getOwnerINLINE() != getOwnerINLINE() && !pNewPlot->isCity()
			&& (!pNewPlot->isOwned() || GET_TEAM(getTeam()).isAtWar(pNewPlot->getTeam())))
		{
			PlayerTypes eOldRadarOwner = pNewPlot->getOwnerINLINE();
			// Build 17: inside the radius of a teammate's or master's city, the capture goes to that city's owner.
			pNewPlot->setOwner(getWW2ClaimHandover(pNewPlot, getOwnerINLINE()), false, true);
			if (eOldRadarOwner != NO_PLAYER)
			{
				gDLL->getInterfaceIFace()->addMessage(eOldRadarOwner, false, GC.getEVENT_MESSAGE_TIME(), gDLL->getText(pNewPlot->getImprovementType() == getWW2RadarImprovement() ? "TXT_KEY_WW2_RADAR_LOST" : "TXT_KEY_WW2_FORT_LOST"), "AS2D_CULTUREFLIP", MESSAGE_TYPE_INFO, GC.getImprovementInfo(pNewPlot->getImprovementType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pNewPlot->getX_INLINE(), pNewPlot->getY_INLINE(), true, true);
			}
		}

		//update facing direction
		if(pOldPlot != NULL)
		{
			DirectionTypes newDirection = estimateDirection(pOldPlot, pNewPlot);
			if(newDirection != NO_DIRECTION)
				m_eFacingDirection = newDirection;
		}

		//update cargo mission animations
		if (isCargo())
		{
			if (eOldActivityType != ACTIVITY_MISSION)
			{
				getGroup()->setActivityType(eOldActivityType);
			}
		}

		setFortifyTurns(0);

		pNewPlot->changeAdjacentSight(getTeam(), visibilityRange(), true, this, true); // needs to be here so that the square is considered visible when we move into it...

		pNewPlot->addUnit(this, bUpdate && !hasCargo());

		// WWII in the Pacific+ (Tigranes, build 13): a ship or plane entering a tile near an enemy Radar Station is noted
		recordWW2RadarContact(this, pNewPlot);
		// WWII in the Pacific+ (Tigranes, build 14): a ship entering an enemy minefield is hit once the move is done
		noteWW2MineStrike(this);

		pNewPlot->area()->changeUnitsPerPlayer(getOwnerINLINE(), 1);
		pNewPlot->area()->changePower(getOwnerINLINE(), m_pUnitInfo->getPowerValue());

		if (AI_getUnitAIType() != NO_UNITAI)
		{
			pNewPlot->area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), 1);
		}

		if (isAnimal())
		{
			pNewPlot->area()->changeAnimalsPerPlayer(getOwnerINLINE(), 1);
		}

		if (pNewPlot->getTeam() != getTeam() && (pNewPlot->getTeam() == NO_TEAM || !GET_TEAM(pNewPlot->getTeam()).isVassal(getTeam())))
		{
			GET_PLAYER(getOwnerINLINE()).changeNumOutsideUnits(1);
		}

		if (shouldLoadOnMove(pNewPlot))
		{
			load();
		}

		for (iI = 0; iI < MAX_CIV_TEAMS; iI++)
		{
			if (GET_TEAM((TeamTypes)iI).isAlive())
			{
				if (!isInvisible(((TeamTypes)iI), false))
				{
					if (pNewPlot->isVisible((TeamTypes)iI, false))
					{
						GET_TEAM((TeamTypes)iI).meet(getTeam(), true);
					}
				}
			}
		}

		pNewCity = pNewPlot->getPlotCity();

		if (pNewCity != NULL)
		{
			if (isMilitaryHappiness())
			{
				pNewCity->changeMilitaryHappinessUnits(1);
			}
		}

		pWorkingCity = pNewPlot->getWorkingCity();

		if (pWorkingCity != NULL)
		{
			if (canSiege(pWorkingCity->getTeam()))
			{
				pWorkingCity->verifyWorkingPlot(pWorkingCity->getCityPlotIndex(pNewPlot));
			}
		}

		if (pNewPlot->isWater())
		{
			for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				pLoopPlot = plotDirection(pNewPlot->getX_INLINE(), pNewPlot->getY_INLINE(), ((DirectionTypes)iI));

				if (pLoopPlot != NULL)
				{
					if (pLoopPlot->isWater())
					{
						pWorkingCity = pLoopPlot->getWorkingCity();

						if (pWorkingCity != NULL)
						{
							if (canSiege(pWorkingCity->getTeam()))
							{
								pWorkingCity->verifyWorkingPlot(pWorkingCity->getCityPlotIndex(pLoopPlot));
							}
						}
					}
				}
			}
		}

		if (pNewPlot->isActiveVisible(true))
		{
			pNewPlot->updateMinimapColor();
		}

		if (GC.IsGraphicsInitialized())
		{
			//override bShow if check plot visible
			if(bCheckPlotVisible && pNewPlot->isVisibleToWatchingHuman())
				bShow = true;

			if (bShow)
			{
				QueueMove(pNewPlot);
			}
			else
			{
				SetPosition(pNewPlot);
			}
		}

		if (pNewPlot == gDLL->getInterfaceIFace()->getSelectionPlot())
		{
			gDLL->getInterfaceIFace()->verifyPlotListColumn();

			gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
		}
	}

	if (pOldPlot != NULL)
	{
		if (hasCargo())
		{
			pUnitNode = pOldPlot->headUnitNode();

			while (pUnitNode != NULL)
			{
				pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pOldPlot->nextUnitNode(pUnitNode);

				if (pLoopUnit->getTransportUnit() == this)
				{
					pLoopUnit->setXY(iX, iY, bGroup, false);
				}
			}
		}
	}

	if (bUpdate && hasCargo())
	{
		if (pOldPlot != NULL)
		{
			pOldPlot->updateCenterUnit();
			pOldPlot->setFlagDirty(true);
		}

		if (pNewPlot != NULL)
		{
			pNewPlot->updateCenterUnit();
			pNewPlot->setFlagDirty(true);
		}
	}

	FAssert(pOldPlot != pNewPlot);
	GET_PLAYER(getOwnerINLINE()).updateGroupCycle(this);

	// WWII in the Pacific+ (Tigranes, build 36; Tigran, 29 Dec 2026: "pilots must get sick too"): a plane that lands in a
	// city with fallout takes the turn's radiation at once. Until now only planes already there when their owner's turn
	// began were hurt, and planes change bases so often that nearly all of them escaped it. Landing alone never kills.
	if (pOldPlot != NULL && pNewPlot != NULL && getDomainType() == DOMAIN_AIR && !isDelayedDeath() && airBaseCombatStr() > 0
		&& GC.getGameINLINE().isFinalInitialized() && pNewPlot->getWW2Radiation() > 0)
	{
		int iRadiation = (maxHitPoints() * std::max(0, getWW2Define("WW2_RADIATION_DAMAGE", 10))) / 100;
		iRadiation = std::min(iRadiation, maxHitPoints() - 1 - getDamage());
		if (iRadiation > 0)
		{
			changeDamage(iRadiation, NO_PLAYER);
		}
	}

	setInfoBarDirty(true);

	if (IsSelected())
	{
		if (isFound())
		{
			gDLL->getInterfaceIFace()->setDirty(GlobeLayer_DIRTY_BIT, true);
			gDLL->getEngineIFace()->updateFoundingBorder();
		}

		gDLL->getInterfaceIFace()->setDirty(ColoredPlots_DIRTY_BIT, true);
	}

	//update glow
	if (pNewPlot != NULL)
	{
		gDLL->getEntityIFace()->updateEnemyGlow(getUnitEntity());
	}

	// report event to Python, along with some other key state
	CvEventReporter::getInstance().unitSetXY(pNewPlot, this);
}


bool CvUnit::at(int iX, int iY) const
{
	return((getX_INLINE() == iX) && (getY_INLINE() == iY));
}


bool CvUnit::atPlot(const CvPlot* pPlot) const
{
	return (plot() == pPlot);
}


CvPlot* CvUnit::plot() const
{
	return GC.getMapINLINE().plotSorenINLINE(getX_INLINE(), getY_INLINE());
}


int CvUnit::getArea() const
{
	return plot()->getArea();
}


CvArea* CvUnit::area() const
{
	return plot()->area();
}


bool CvUnit::onMap() const
{
	return (plot() != NULL);
}


int CvUnit::getLastMoveTurn() const
{
	return m_iLastMoveTurn;
}


void CvUnit::setLastMoveTurn(int iNewValue)
{
	m_iLastMoveTurn = iNewValue;
	FAssert(getLastMoveTurn() >= 0);
}


CvPlot* CvUnit::getReconPlot() const
{
	return GC.getMapINLINE().plotSorenINLINE(m_iReconX, m_iReconY);
}


void CvUnit::setReconPlot(CvPlot* pNewValue)
{
	CvPlot* pOldPlot;

	pOldPlot = getReconPlot();

	if (pOldPlot != pNewValue)
	{
		if (pOldPlot != NULL)
		{
			pOldPlot->changeAdjacentSight(getTeam(), reconVisibilityRange(), false, this, true);
			pOldPlot->changeReconCount(-1); // changeAdjacentSight() tests for getReconCount()
		}

		if (pNewValue == NULL)
		{
			m_iReconX = INVALID_PLOT_COORD;
			m_iReconY = INVALID_PLOT_COORD;
		}
		else
		{
			m_iReconX = pNewValue->getX_INLINE();
			m_iReconY = pNewValue->getY_INLINE();

			pNewValue->changeReconCount(1); // changeAdjacentSight() tests for getReconCount()
			pNewValue->changeAdjacentSight(getTeam(), reconVisibilityRange(), true, this, true);
		}
	}
}

// WWII in the Pacific+ (Tigranes, build 16): a plane's own extra sight (the Radar promotion of the Black
// Cats) also widens what its missions reveal. Same value on the way in and out, so sight counts stay true.
int CvUnit::reconVisibilityRange() const
{
	int iRange = GC.getDefineINT("RECON_VISIBILITY_RANGE");
	if (getDomainType() == DOMAIN_AIR)
	{
		iRange += getExtraVisibilityRange();
	}
	return iRange;
}


int CvUnit::getGameTurnCreated() const
{
	return m_iGameTurnCreated;
}


void CvUnit::setGameTurnCreated(int iNewValue)
{
	m_iGameTurnCreated = iNewValue;
	FAssert(getGameTurnCreated() >= 0);
}


int CvUnit::getDamage() const
{
	return m_iDamage;
}


// WWII in the Pacific+ (Tigranes, build 35; Tigran, 28 Dec 2026: "damage leaking rule of transports must be adopted by
// Carriers also: any damaged Carrier makes it planes more ineffective by the same flat % and planes never heal past that %
// unless all get back in port"): the cargo damage leak (setDamage) holds for a land unit aboard any transport, and for a
// plane aboard a ship (carrier, Naval Air Station) that is not in a city. In port the planes are free of it.
static bool isWW2LeakCargo(const CvUnit* pCargo, const CvUnit* pTransport)
{
	if (pCargo->getDomainType() == DOMAIN_LAND)
	{
		return true;
	}
	return (pCargo->getDomainType() == DOMAIN_AIR && pTransport->getDomainType() == DOMAIN_SEA && pTransport->plot() != NULL
		&& !pTransport->plot()->isCity());
}

void CvUnit::setDamage(int iNewValue, PlayerTypes ePlayer, bool bNotifyEntity)
{
	int iOldValue;

	iOldValue = getDamage();

	m_iDamage = range(iNewValue, 0, maxHitPoints());

	// WWII in the Pacific+ (build 30; Tigran, 15 Dec: "Damaged transport represent damage to landing logistics ...
	// You need to heal transports or else it will weaken your cargo", "Unit should not be able to heal above the damage
	// level of transport"): a land unit aboard a transport is never healthier, in percent, than the transport, for every
	// nation (WW2_CARGO_DAMAGE_LEAK 1 = on). It never kills: a living transport is below 100%, so is its cargo.
	// Cost: two compares for a unit that is not cargo; for a transport whose damage rises, one pass over its tile.
	static int iWW2Leak = -1;
	if (iWW2Leak < 0)
	{
		iWW2Leak = (getWW2Define("WW2_CARGO_DAMAGE_LEAK", 1) > 0) ? 1 : 0;
	}
	if (iWW2Leak > 0 && plot() != NULL)
	{
		CvUnit* pWW2Transport = getTransportUnit();
		if (pWW2Transport != NULL && isWW2LeakCargo(this, pWW2Transport) && pWW2Transport->maxHitPoints() > 0)
		{
			int iFloor = (pWW2Transport->getDamage() * maxHitPoints()) / pWW2Transport->maxHitPoints();
			iFloor = std::min(iFloor, maxHitPoints() - 1);
			m_iDamage = std::max(m_iDamage, iFloor);
		}
		if (m_iDamage > iOldValue && m_iDamage < maxHitPoints() && hasCargo())
		{
			int iFloorCargo = m_iDamage;
			CLLNode<IDInfo>* pWW2Node = plot()->headUnitNode();
			while (pWW2Node != NULL)
			{
				CvUnit* pWW2Cargo = ::getUnit(pWW2Node->m_data);
				pWW2Node = plot()->nextUnitNode(pWW2Node);
				if (pWW2Cargo != NULL && pWW2Cargo->getTransportUnit() == this && isWW2LeakCargo(pWW2Cargo, this))
				{
					int iCargoFloor = std::min((iFloorCargo * pWW2Cargo->maxHitPoints()) / maxHitPoints(), pWW2Cargo->maxHitPoints() - 1);
					if (pWW2Cargo->getDamage() < iCargoFloor)
					{
						pWW2Cargo->setDamage(iCargoFloor, ePlayer, bNotifyEntity);
					}
				}
			}
		}
	}

	FAssertMsg(currHitPoints() >= 0, "currHitPoints() is expected to be non-negative (invalid Index)");

	if (iOldValue != getDamage())
	{
		if (GC.getGameINLINE().isFinalInitialized() && bNotifyEntity)
		{
			NotifyEntity(MISSION_DAMAGE);
		}

		setInfoBarDirty(true);

		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
		}

		if (plot() == gDLL->getInterfaceIFace()->getSelectionPlot())
		{
			gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
		}
	}

	if (isDead())
	{
		kill(true, ePlayer);
	}
}


void CvUnit::changeDamage(int iChange, PlayerTypes ePlayer) 
{
	setDamage((getDamage() + iChange), ePlayer);
}


int CvUnit::getMoves() const
{
	return m_iMoves;
}


void CvUnit::setMoves(int iNewValue)
{
	CvPlot* pPlot;

	if (getMoves() != iNewValue)
	{
		pPlot = plot();

		m_iMoves = iNewValue;

		FAssert(getMoves() >= 0);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			if (pPlot != NULL)
			{
				pPlot->setFlagDirty(true);
			}
		}

		if (IsSelected())
		{
			gDLL->getFAStarIFace()->ForceReset(&GC.getInterfacePathFinder());

			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
		}

		if (pPlot == gDLL->getInterfaceIFace()->getSelectionPlot())
		{
			gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
		}
	}
}


void CvUnit::changeMoves(int iChange)														
{
	setMoves(getMoves() + iChange);
}


void CvUnit::finishMoves()																			
{
	setMoves(maxMoves());
}


int CvUnit::getExperience() const
{
	return m_iExperience;
}

void CvUnit::setExperience(int iNewValue, int iMax)
{
	if ((getExperience() != iNewValue) && (getExperience() < ((iMax == -1) ? MAX_INT : iMax)))
	{
		m_iExperience = std::min(((iMax == -1) ? MAX_INT : iMax), iNewValue);
		FAssert(getExperience() >= 0);

		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
		}
	}
}

void CvUnit::changeExperience(int iChange, int iMax, bool bFromCombat, bool bInBorders, bool bUpdateGlobal)
{
	int iUnitExperience = iChange;

	if (bFromCombat)
	{
		CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());

		int iCombatExperienceMod = 100 + kPlayer.getGreatGeneralRateModifier();

		if (bInBorders)
		{
			iCombatExperienceMod += kPlayer.getDomesticGreatGeneralRateModifier() + kPlayer.getExpInBorderModifier();
			iUnitExperience += (iChange * kPlayer.getExpInBorderModifier()) / 100;
		}

		// build 30: units on MacArthur's tile earn no Great General points (the glory goes to him)
		if (bUpdateGlobal && !isWW2MacArthurOnPlot(plot(), getTeam()))
		{
			kPlayer.changeCombatExperience((iChange * iCombatExperienceMod) / 100);
		}

		if (getExperiencePercent() != 0)
		{
			iUnitExperience *= std::max(0, 100 + getExperiencePercent());
			iUnitExperience /= 100;
		}
	}

	setExperience((getExperience() + iUnitExperience), iMax);
}

int CvUnit::getLevel() const
{
	return m_iLevel;
}

void CvUnit::setLevel(int iNewValue)
{
	if (getLevel() != iNewValue)
	{
		m_iLevel = iNewValue;
		FAssert(getLevel() >= 0);

		if (getLevel() > GET_PLAYER(getOwnerINLINE()).getHighestUnitLevel())
		{
			GET_PLAYER(getOwnerINLINE()).setHighestUnitLevel(getLevel());
		}

		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
		}
	}
}

void CvUnit::changeLevel(int iChange)
{
	setLevel(getLevel() + iChange);
}

int CvUnit::getCargo() const
{
	return m_iCargo;
}

void CvUnit::changeCargo(int iChange)																
{
	m_iCargo += iChange;
	FAssert(getCargo() >= 0);
}

void CvUnit::getCargoUnits(std::vector<CvUnit*>& aUnits) const
{
	aUnits.clear();

	if (hasCargo())
	{
		CvPlot* pPlot = plot();
		CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);
			if (pLoopUnit->getTransportUnit() == this)
			{
				aUnits.push_back(pLoopUnit);
			}
		}
	}

	FAssert(getCargo() == aUnits.size());
}

CvPlot* CvUnit::getAttackPlot() const
{
	return GC.getMapINLINE().plotSorenINLINE(m_iAttackPlotX, m_iAttackPlotY);
}


void CvUnit::setAttackPlot(const CvPlot* pNewValue, bool bAirCombat)
{
	if (getAttackPlot() != pNewValue)
	{
		if (pNewValue != NULL)
		{
			m_iAttackPlotX = pNewValue->getX_INLINE();
			m_iAttackPlotY = pNewValue->getY_INLINE();
		}
		else
		{
			m_iAttackPlotX = INVALID_PLOT_COORD;
			m_iAttackPlotY = INVALID_PLOT_COORD;
		}
	}

	m_bAirCombat = bAirCombat;
}

bool CvUnit::isAirCombat() const
{
	return m_bAirCombat;
}

int CvUnit::getCombatTimer() const
{
	return m_iCombatTimer;
}

void CvUnit::setCombatTimer(int iNewValue)			
{
	m_iCombatTimer = iNewValue;
	FAssert(getCombatTimer() >= 0);
}

void CvUnit::changeCombatTimer(int iChange)			
{
	setCombatTimer(getCombatTimer() + iChange);
}

int CvUnit::getCombatFirstStrikes() const
{
	return m_iCombatFirstStrikes;
}

void CvUnit::setCombatFirstStrikes(int iNewValue)			
{
	m_iCombatFirstStrikes = iNewValue;
	FAssert(getCombatFirstStrikes() >= 0);
}

void CvUnit::changeCombatFirstStrikes(int iChange)			
{
	setCombatFirstStrikes(getCombatFirstStrikes() + iChange);
}

int CvUnit::getFortifyTurns() const
{
	return m_iFortifyTurns;
}

void CvUnit::setFortifyTurns(int iNewValue)
{
	iNewValue = range(iNewValue, 0, GC.getDefineINT("MAX_FORTIFY_TURNS"));

	if (iNewValue != getFortifyTurns())
	{
		m_iFortifyTurns = iNewValue;
		setInfoBarDirty(true);
	}
}

void CvUnit::changeFortifyTurns(int iChange)
{
	setFortifyTurns(getFortifyTurns() + iChange);
}

int CvUnit::getBlitzCount() const
{
	return m_iBlitzCount;
}

bool CvUnit::isBlitz() const
{
	return (getBlitzCount() > 0);
}

void CvUnit::changeBlitzCount(int iChange)			
{
	m_iBlitzCount += iChange;
	FAssert(getBlitzCount() >= 0);
}

int CvUnit::getAmphibCount() const
{
	return m_iAmphibCount;
}

bool CvUnit::isAmphib() const
{
	return (getAmphibCount() > 0);
}

void CvUnit::changeAmphibCount(int iChange)
{
	m_iAmphibCount += iChange;
	FAssert(getAmphibCount() >= 0);
}

int CvUnit::getRiverCount() const
{
	return m_iRiverCount;
}

bool CvUnit::isRiver() const
{
	return (getRiverCount() > 0);
}

void CvUnit::changeRiverCount(int iChange)
{
	m_iRiverCount += iChange;
	FAssert(getRiverCount() >= 0);
}

int CvUnit::getEnemyRouteCount() const
{
	return m_iEnemyRouteCount;
}

bool CvUnit::isEnemyRoute() const
{
	return (getEnemyRouteCount() > 0);
}

void CvUnit::changeEnemyRouteCount(int iChange)
{
	m_iEnemyRouteCount += iChange;
	FAssert(getEnemyRouteCount() >= 0);
}

int CvUnit::getAlwaysHealCount() const
{
	return m_iAlwaysHealCount;
}

bool CvUnit::isAlwaysHeal() const
{
	return (getAlwaysHealCount() > 0);
}

void CvUnit::changeAlwaysHealCount(int iChange)
{
	m_iAlwaysHealCount += iChange;
	FAssert(getAlwaysHealCount() >= 0);
}

int CvUnit::getHillsDoubleMoveCount() const
{
	return m_iHillsDoubleMoveCount;
}

bool CvUnit::isHillsDoubleMove() const
{
	return (getHillsDoubleMoveCount() > 0);
}

void CvUnit::changeHillsDoubleMoveCount(int iChange)
{
	m_iHillsDoubleMoveCount += iChange;
	FAssert(getHillsDoubleMoveCount() >= 0);
}

int CvUnit::getImmuneToFirstStrikesCount() const
{
	return m_iImmuneToFirstStrikesCount;
}

void CvUnit::changeImmuneToFirstStrikesCount(int iChange)
{
	m_iImmuneToFirstStrikesCount += iChange;
	FAssert(getImmuneToFirstStrikesCount() >= 0);
}


int CvUnit::getExtraVisibilityRange() const																	
{
	return m_iExtraVisibilityRange;
}

void CvUnit::changeExtraVisibilityRange(int iChange)
{
	if (iChange != 0)
	{
		plot()->changeAdjacentSight(getTeam(), visibilityRange(), false, this, true);
		// WW2 build 16: the mission sight depends on it too, so take it off and put it back
		CvPlot* pReconPlot = getReconPlot();
		if (pReconPlot != NULL)
		{
			pReconPlot->changeAdjacentSight(getTeam(), reconVisibilityRange(), false, this, true);
		}

		m_iExtraVisibilityRange += iChange;
		FAssert(getExtraVisibilityRange() >= 0);

		plot()->changeAdjacentSight(getTeam(), visibilityRange(), true, this, true);
		if (pReconPlot != NULL)
		{
			pReconPlot->changeAdjacentSight(getTeam(), reconVisibilityRange(), true, this, true);
		}
	}
}

int CvUnit::getExtraMoves() const												
{
	return m_iExtraMoves;
}


void CvUnit::changeExtraMoves(int iChange)			
{
	m_iExtraMoves += iChange;
	FAssert(getExtraMoves() >= 0);
}


int CvUnit::getExtraMoveDiscount() const
{
	return m_iExtraMoveDiscount;
}


void CvUnit::changeExtraMoveDiscount(int iChange)			
{
	m_iExtraMoveDiscount += iChange;
	FAssert(getExtraMoveDiscount() >= 0);
}

int CvUnit::getExtraAirRange() const												
{
	return m_iExtraAirRange;
}

void CvUnit::changeExtraAirRange(int iChange)			
{
	m_iExtraAirRange += iChange;
}

int CvUnit::getExtraIntercept() const												
{
	return m_iExtraIntercept;
}

void CvUnit::changeExtraIntercept(int iChange)			
{
	m_iExtraIntercept += iChange;
}

int CvUnit::getExtraEvasion() const												
{
	return m_iExtraEvasion;
}

void CvUnit::changeExtraEvasion(int iChange)			
{
	m_iExtraEvasion += iChange;
}

int CvUnit::getExtraFirstStrikes() const
{
	return m_iExtraFirstStrikes;
}

void CvUnit::changeExtraFirstStrikes(int iChange)			
{
	m_iExtraFirstStrikes += iChange;
	FAssert(getExtraFirstStrikes() >= 0);
}

int CvUnit::getExtraChanceFirstStrikes() const
{
	return m_iExtraChanceFirstStrikes;
}

void CvUnit::changeExtraChanceFirstStrikes(int iChange)			
{
	m_iExtraChanceFirstStrikes += iChange;
	FAssert(getExtraChanceFirstStrikes() >= 0);
}


int CvUnit::getExtraWithdrawal() const
{
	return m_iExtraWithdrawal;
}


void CvUnit::changeExtraWithdrawal(int iChange)															
{
	m_iExtraWithdrawal += iChange;
	FAssert(getExtraWithdrawal() >= 0);
}

int CvUnit::getExtraCollateralDamage() const
{
	return m_iExtraCollateralDamage;
}

void CvUnit::changeExtraCollateralDamage(int iChange)													
{
	m_iExtraCollateralDamage += iChange;
	FAssert(getExtraCollateralDamage() >= 0);
}

int CvUnit::getExtraBombardRate() const
{
	return m_iExtraBombardRate;
}

void CvUnit::changeExtraBombardRate(int iChange)													
{
	m_iExtraBombardRate += iChange;
	FAssert(getExtraBombardRate() >= 0);
}

int CvUnit::getExtraEnemyHeal() const
{
	return m_iExtraEnemyHeal;
}

void CvUnit::changeExtraEnemyHeal(int iChange)						
{
	m_iExtraEnemyHeal += iChange;
	FAssert(getExtraEnemyHeal() >= 0);
}

int CvUnit::getExtraNeutralHeal() const
{
	return m_iExtraNeutralHeal;
}

void CvUnit::changeExtraNeutralHeal(int iChange)			
{
	m_iExtraNeutralHeal += iChange;
	FAssert(getExtraNeutralHeal() >= 0);
}

int CvUnit::getExtraFriendlyHeal() const
{
	return m_iExtraFriendlyHeal;
}


void CvUnit::changeExtraFriendlyHeal(int iChange)			
{
	m_iExtraFriendlyHeal += iChange;
	FAssert(getExtraFriendlyHeal() >= 0);
}

int CvUnit::getSameTileHeal() const
{
	return m_iSameTileHeal;
}

void CvUnit::changeSameTileHeal(int iChange)
{
	m_iSameTileHeal += iChange;
	FAssert(getSameTileHeal() >= 0);
}

int CvUnit::getAdjacentTileHeal() const
{
	return m_iAdjacentTileHeal;
}

void CvUnit::changeAdjacentTileHeal(int iChange)
{
	m_iAdjacentTileHeal += iChange;
	FAssert(getAdjacentTileHeal() >= 0);
}

int CvUnit::getExtraCombatPercent() const
{
	return m_iExtraCombatPercent;
}

void CvUnit::changeExtraCombatPercent(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraCombatPercent += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraCityAttackPercent() const
{
	return m_iExtraCityAttackPercent;
}

void CvUnit::changeExtraCityAttackPercent(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraCityAttackPercent += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraCityDefensePercent() const
{
	return m_iExtraCityDefensePercent;
}

void CvUnit::changeExtraCityDefensePercent(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraCityDefensePercent += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraHillsAttackPercent() const
{
	return m_iExtraHillsAttackPercent;
}

void CvUnit::changeExtraHillsAttackPercent(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraHillsAttackPercent += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraHillsDefensePercent() const
{
	return m_iExtraHillsDefensePercent;
}

void CvUnit::changeExtraHillsDefensePercent(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraHillsDefensePercent += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getRevoltProtection() const
{
	return m_iRevoltProtection;
}

void CvUnit::changeRevoltProtection(int iChange)
{
	if (iChange != 0)
	{
		m_iRevoltProtection += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getCollateralDamageProtection() const
{
	return m_iCollateralDamageProtection;
}

void CvUnit::changeCollateralDamageProtection(int iChange)
{
	if (iChange != 0)
	{
		m_iCollateralDamageProtection += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getPillageChange() const
{
	return m_iPillageChange;
}

void CvUnit::changePillageChange(int iChange)
{
	if (iChange != 0)
	{
		m_iPillageChange += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getUpgradeDiscount() const
{
	return m_iUpgradeDiscount;
}

void CvUnit::changeUpgradeDiscount(int iChange)
{
	if (iChange != 0)
	{
		m_iUpgradeDiscount += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExperiencePercent() const
{
	return m_iExperiencePercent;
}

void CvUnit::changeExperiencePercent(int iChange)
{
	if (iChange != 0)
	{
		m_iExperiencePercent += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getKamikazePercent() const
{
	return m_iKamikazePercent;
}

void CvUnit::changeKamikazePercent(int iChange)
{
	if (iChange != 0)
	{
		m_iKamikazePercent += iChange;

		setInfoBarDirty(true);
	}
}

DirectionTypes CvUnit::getFacingDirection(bool checkLineOfSightProperty) const
{
	if (checkLineOfSightProperty)
	{
		if (m_pUnitInfo->isLineOfSight())
		{
			return m_eFacingDirection; //only look in facing direction
		}
		else
		{
			return NO_DIRECTION; //look in all directions
		}
	}
	else
	{
		return m_eFacingDirection;
	}
}

void CvUnit::setFacingDirection(DirectionTypes eFacingDirection)
{
	if (eFacingDirection != m_eFacingDirection)
	{
		if (m_pUnitInfo->isLineOfSight())
		{
			//remove old fog
			plot()->changeAdjacentSight(getTeam(), visibilityRange(), false, this, true);

			//change direction
			m_eFacingDirection = eFacingDirection;

			//clear new fog
			plot()->changeAdjacentSight(getTeam(), visibilityRange(), true, this, true);

			gDLL->getInterfaceIFace()->setDirty(ColoredPlots_DIRTY_BIT, true);
		}
		else
		{
			m_eFacingDirection = eFacingDirection;
		}

		//update formation
		NotifyEntity(NO_MISSION);
	}
}

void CvUnit::rotateFacingDirectionClockwise()
{
	//change direction
	DirectionTypes eNewDirection = (DirectionTypes) ((m_eFacingDirection + 1) % NUM_DIRECTION_TYPES);
	setFacingDirection(eNewDirection);
}

void CvUnit::rotateFacingDirectionCounterClockwise()
{
	//change direction
	DirectionTypes eNewDirection = (DirectionTypes) ((m_eFacingDirection + NUM_DIRECTION_TYPES - 1) % NUM_DIRECTION_TYPES);
	setFacingDirection(eNewDirection);
}

int CvUnit::getImmobileTimer() const
{
	return m_iImmobileTimer;
}

void CvUnit::setImmobileTimer(int iNewValue)
{
	if (iNewValue != getImmobileTimer())
	{
		m_iImmobileTimer = iNewValue;

		setInfoBarDirty(true);
	}
}

void CvUnit::changeImmobileTimer(int iChange)
{
	if (iChange != 0)
	{
		setImmobileTimer(std::max(0, getImmobileTimer() + iChange));
	}
}

bool CvUnit::isMadeAttack() const
{
	return m_bMadeAttack;
}


void CvUnit::setMadeAttack(bool bNewValue)
{
	if (m_bMadeAttack != bNewValue)
	{
		m_bMadeAttack = bNewValue;
		// WWII in the Pacific+ (Tigranes): redraw the map overlays, so the dashed range-bombard squares of a unit
		// that has just fired or attacked disappear at once instead of staying until the selection changes.
		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setDirty(ColoredPlots_DIRTY_BIT, true);
		}
	}
}


bool CvUnit::isMadeInterception() const
{
	return m_bMadeInterception;
}


void CvUnit::setMadeInterception(bool bNewValue)
{
	m_bMadeInterception = bNewValue;
}


bool CvUnit::isPromotionReady() const
{
	return m_bPromotionReady;
}


void CvUnit::setPromotionReady(bool bNewValue)
{
	if (isPromotionReady() != bNewValue)
	{
		m_bPromotionReady = bNewValue;

		if (m_bPromotionReady)
		{
			getGroup()->setAutomateType(NO_AUTOMATE);
			getGroup()->clearMissionQueue();
			getGroup()->setActivityType(ACTIVITY_AWAKE);
		}

		gDLL->getEntityIFace()->showPromotionGlow(getUnitEntity(), bNewValue);

		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
		}
	}
}


void CvUnit::testPromotionReady()
{
	setPromotionReady((getExperience() >= experienceNeeded()) && canAcquirePromotionAny());
}


bool CvUnit::isDelayedDeath() const
{
	return m_bDeathDelay;
}


void CvUnit::startDelayedDeath()			
{
	m_bDeathDelay = true;
}


// Returns true if killed...
bool CvUnit::doDelayedDeath()
{
	if (m_bDeathDelay && !isFighting())
	{
		kill(false);
		return true;
	}

	return false;
}


bool CvUnit::isCombatFocus() const
{
	return m_bCombatFocus;
}


bool CvUnit::isInfoBarDirty() const
{
	return m_bInfoBarDirty;
}


void CvUnit::setInfoBarDirty(bool bNewValue)
{
	m_bInfoBarDirty = bNewValue;
}

bool CvUnit::isBlockading() const
{
	return m_bBlockading;
}

void CvUnit::setBlockading(bool bNewValue)
{
	if (bNewValue != isBlockading())
	{
		m_bBlockading = bNewValue;

		updatePlunder(isBlockading() ? 1 : -1, true);
	}
}

void CvUnit::collectBlockadeGold()
{
	if (plot()->getTeam() == getTeam())
	{
		return;
	}

	int iBlockadeRange = GC.getDefineINT("SHIP_BLOCKADE_RANGE");

	for (int i = -iBlockadeRange; i <= iBlockadeRange; ++i)
	{
		for (int j = -iBlockadeRange; j <= iBlockadeRange; ++j)
		{
			CvPlot* pLoopPlot = ::plotXY(getX_INLINE(), getY_INLINE(), i, j);

			if (NULL != pLoopPlot && pLoopPlot->isRevealed(getTeam(), false))
			{
				CvCity* pCity = pLoopPlot->getPlotCity();

				if (NULL != pCity && !pCity->isPlundered() && isEnemy(pCity->getTeam()) && !atWar(pCity->getTeam(), getTeam()))
				{
					if (pCity->area() == area() || pCity->plot()->isAdjacentToArea(area()))
					{
						int iGold = pCity->calculateTradeProfit(pCity) * pCity->getTradeRoutes();
						if (iGold > 0)
						{
							pCity->setPlundered(true);
							GET_PLAYER(getOwnerINLINE()).changeGold(iGold);
							GET_PLAYER(pCity->getOwnerINLINE()).changeGold(-iGold);

							CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_TRADE_ROUTE_PLUNDERED", getWW2LogName().GetCString(), pCity->getNameKey(), iGold);
							gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BUILD_BANK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE());

							szBuffer = gDLL->getText("TXT_KEY_MISC_TRADE_ROUTE_PLUNDER", getWW2LogName().GetCString(), pCity->getNameKey(), iGold);
							gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BUILD_BANK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE());
						}
					}
				}
			}
		}
	}
}


PlayerTypes CvUnit::getOwner() const
{
	return getOwnerINLINE();
}

PlayerTypes CvUnit::getVisualOwner(TeamTypes eForTeam) const
{
	if (NO_TEAM == eForTeam)
	{
		eForTeam = GC.getGameINLINE().getActiveTeam();
	}

	if (getTeam() != eForTeam && eForTeam != BARBARIAN_TEAM)
	{
		if (m_pUnitInfo->isHiddenNationality())
		{
			if (!plot()->isCity(true, getTeam()))
			{
				return BARBARIAN_PLAYER;
			}
		}
	}

	return getOwnerINLINE();
}


PlayerTypes CvUnit::getCombatOwner(TeamTypes eForTeam, const CvPlot* pPlot) const
{
	if (eForTeam != NO_TEAM && getTeam() != eForTeam && eForTeam != BARBARIAN_TEAM)
	{
		if (isAlwaysHostile(pPlot))
		{
			return BARBARIAN_PLAYER;
		}
	}

	return getOwnerINLINE();
}

TeamTypes CvUnit::getTeam() const
{
	return GET_PLAYER(getOwnerINLINE()).getTeam();
}


PlayerTypes CvUnit::getCapturingPlayer() const
{
	return m_eCapturingPlayer;
}


void CvUnit::setCapturingPlayer(PlayerTypes eNewValue)
{
	m_eCapturingPlayer = eNewValue;
}


const UnitTypes CvUnit::getUnitType() const
{
	return m_eUnitType;
}

CvUnitInfo &CvUnit::getUnitInfo() const
{
	return *m_pUnitInfo;
}


UnitClassTypes CvUnit::getUnitClassType() const
{
	return (UnitClassTypes)m_pUnitInfo->getUnitClassType();
}

const UnitTypes CvUnit::getLeaderUnitType() const
{
	return m_eLeaderUnitType;
}

void CvUnit::setLeaderUnitType(UnitTypes leaderUnitType)
{
	if(m_eLeaderUnitType != leaderUnitType)
	{
		m_eLeaderUnitType = leaderUnitType;
		reloadEntity();
	}
}

CvUnit* CvUnit::getCombatUnit() const
{
	return getUnit(m_combatUnit);
}


void CvUnit::setCombatUnit(CvUnit* pCombatUnit, bool bAttacking)
{
	if (isCombatFocus())
	{
		gDLL->getInterfaceIFace()->setCombatFocus(false);
	}

	if (pCombatUnit != NULL)
	{
		if (bAttacking)
		{
			if (GC.getLogging())
			{
				if (gDLL->getChtLvl() > 0)
				{
					// Log info about this combat...
					char szOut[1024];
					sprintf( szOut, "*** KOMBAT!\n     ATTACKER: Player %d Unit %d (%S's %S), CombatStrength=%d\n     DEFENDER: Player %d Unit %d (%S's %S), CombatStrength=%d\n",
						getOwnerINLINE(), getID(), GET_PLAYER(getOwnerINLINE()).getName(), getName().GetCString(), currCombatStr(NULL, NULL),
						pCombatUnit->getOwnerINLINE(), pCombatUnit->getID(), GET_PLAYER(pCombatUnit->getOwnerINLINE()).getName(), pCombatUnit->getName().GetCString(), pCombatUnit->currCombatStr(pCombatUnit->plot(), this));
					gDLL->messageControlLog(szOut);
				}
			}

			if (getDomainType() == DOMAIN_LAND
				&& !m_pUnitInfo->isIgnoreBuildingDefense()
				&& pCombatUnit->plot()->getPlotCity() 
				&& pCombatUnit->plot()->getPlotCity()->getBuildingDefense() > 0 
				&& cityAttackModifier() >= GC.getDefineINT("MIN_CITY_ATTACK_MODIFIER_FOR_SIEGE_TOWER"))
			{
				CvDLLEntity::SetSiegeTower(true);
			}
		}

		FAssertMsg(getCombatUnit() == NULL, "Combat Unit is not expected to be assigned");
		FAssertMsg(!(plot()->isFighting()), "(plot()->isFighting()) did not return false as expected");
		m_bCombatFocus = (bAttacking && !(gDLL->getInterfaceIFace()->isFocusedWidget()) && ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) || ((pCombatUnit->getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && !(GC.getGameINLINE().isMPOption(MPOPTION_SIMULTANEOUS_TURNS)))));
		m_combatUnit = pCombatUnit->getIDInfo();
		setCombatFirstStrikes((pCombatUnit->immuneToFirstStrikes()) ? 0 : (firstStrikes() + GC.getGameINLINE().getSorenRandNum(chanceFirstStrikes() + 1, "First Strike")));
	}
	else
	{
		if(getCombatUnit() != NULL)
		{
			FAssertMsg(getCombatUnit() != NULL, "getCombatUnit() is not expected to be equal with NULL");
			FAssertMsg(plot()->isFighting(), "plot()->isFighting is expected to be true");
			m_bCombatFocus = false;
			m_combatUnit.reset();
			setCombatFirstStrikes(0);

			if (IsSelected())
			{
				gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
			}

			if (plot() == gDLL->getInterfaceIFace()->getSelectionPlot())
			{
				gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
			}

			CvDLLEntity::SetSiegeTower(false);
		}
	}

	setCombatTimer(0);
	setInfoBarDirty(true);

	if (isCombatFocus())
	{
		gDLL->getInterfaceIFace()->setCombatFocus(true);
	}
}


CvUnit* CvUnit::getTransportUnit() const
{
	return getUnit(m_transportUnit);
}


bool CvUnit::isCargo() const
{
	return (getTransportUnit() != NULL);
}


void CvUnit::setTransportUnit(CvUnit* pTransportUnit)
{
	CvUnit* pOldTransportUnit;

	pOldTransportUnit = getTransportUnit();

	// build 30: an AI MacArthur is never loaded, even by a group load that skips canLoadUnit, except aboard a strong task force
	if (pTransportUnit != NULL && pOldTransportUnit == NULL && !isHuman() && getUnitType() == getWW2MacArthurType()
		&& !GET_PLAYER(getOwnerINLINE()).AI_ww2MacArthurMayBoard(pTransportUnit))
	{
		return;
	}

	// build 32: an early helicopter is never cargo, not even through a group load that skips canLoadUnit
	if (pTransportUnit != NULL && isWW2Helicopter(getUnitType()))
	{
		return;
	}

	// build 36: nor does a helicopter or truck lift a midget submarine
	if (pTransportUnit != NULL && isWW2KoHyoteki() && isWW2GarrisonCarrier(pTransportUnit->getUnitType()))
	{
		return;
	}

	// build 36: nor does an Armored Truck lift a dug in unit (Immobile Garrison)
	if (pTransportUnit != NULL && maxMoves() <= 0 && isWW2GarrisonCarrier(pTransportUnit->getUnitType()) && !isWW2Helicopter(pTransportUnit->getUnitType()))
	{
		return;
	}

	if (pOldTransportUnit != pTransportUnit && isWW2FukkakuUnit(getUnitType()) && GC.getGameINLINE().isFinalInitialized()) // build 30: WW2_Fukkaku.log
	{
		logWW2Fukkaku(this, (pTransportUnit != NULL) ? CvString::format("boards %S %d", pTransportUnit->getName().GetCString(), pTransportUnit->getID()).GetCString() : "leaves its ship");
	}

	if (pOldTransportUnit != pTransportUnit)
	{
		if (pOldTransportUnit != NULL)
		{
			pOldTransportUnit->changeCargo(-1);

			// WWII in the Pacific+ (Tigranes, build 32; Tigran, 22 Dec: "They end turn after unloading those Garrisons"): a
			// helicopter that sets a Garrison down has no moves left this turn, whether the Garrison was unloaded or walked off
			// build 36: the same for the Armored Truck
			if (isWW2GarrisonCarrier(pOldTransportUnit->getUnitType()) && GC.getGameINLINE().isFinalInitialized())
			{
				pOldTransportUnit->finishMoves();
			}
		}

		if (pTransportUnit != NULL)
		{
			FAssertMsg(pTransportUnit->cargoSpaceAvailable(getSpecialUnitType(), getDomainType()) > 0, "Cargo space is expected to be available");

			joinGroup(NULL, true); // Because what if a group of 3 tries to get in a transport which can hold 2...

			m_transportUnit = pTransportUnit->getIDInfo();

			if (getDomainType() != DOMAIN_AIR)
			{
				getGroup()->setActivityType(ACTIVITY_SLEEP);
			}

			if (GC.getGameINLINE().isFinalInitialized())
			{
				finishMoves();
			}

			pTransportUnit->changeCargo(1);
			pTransportUnit->getGroup()->setActivityType(ACTIVITY_AWAKE);

			// build 30: cargo damage leak (see setDamage): boarding a damaged transport brings this unit down to its level
			if (isWW2LeakCargo(this, pTransportUnit) && pTransportUnit->getDamage() > 0) // build 35: planes on a carrier at sea too
			{
				setDamage(getDamage(), NO_PLAYER);
			}
		}
		else
		{
			m_transportUnit.reset();

			getGroup()->setActivityType(ACTIVITY_AWAKE);
		}

#ifdef _DEBUG
		std::vector<CvUnit*> aCargoUnits;
		if (pOldTransportUnit != NULL)
		{
			pOldTransportUnit->getCargoUnits(aCargoUnits);
		}
		if (pTransportUnit != NULL)
		{
			pTransportUnit->getCargoUnits(aCargoUnits);
		}
#endif

	}
}


int CvUnit::getExtraDomainModifier(DomainTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < NUM_DOMAIN_TYPES, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiExtraDomainModifier[eIndex];
}


void CvUnit::changeExtraDomainModifier(DomainTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < NUM_DOMAIN_TYPES, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiExtraDomainModifier[eIndex] = (m_aiExtraDomainModifier[eIndex] + iChange);
}


const CvWString CvUnit::getName(uint uiForm) const
{
	CvWString szBuffer;

	if (m_szName.empty())
	{
		return m_pUnitInfo->getDescription(uiForm);
	}

	szBuffer.Format(L"%s (%s)", m_szName.GetCString(), m_pUnitInfo->getDescription(uiForm));

	return szBuffer;
}


const wchar* CvUnit::getNameKey() const
{
	if (m_szName.empty())
	{
		return m_pUnitInfo->getTextKeyWide();
	}
	else
	{
		return m_szName.GetCString();
	}
}


const CvWString& CvUnit::getNameNoDesc() const
{
	return m_szName;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// WW2 build 35: unit type tags in messages (Tigran, 27 Dec 2026: PBEM players could not tell which unit a ship or
// plane name means). getWW2LogName() is the unit's name followed by its short type tag, "HMS Prince of Wales (BB2)".
// Tags come from the string define WW2_UNIT_LOG_TAGS (GlobalDefinesAlt.xml): "UNITCLASS_X=TAG;UNIT_Y=TAG;...";
// a UNIT_ entry wins over its class. Read once into a table by unit type; a unit with no tag shows its name alone.
// Cost: the table is built on the first message of a session (one pass over the define); after that a lookup.
// getNameKey() is left alone: the task force code and Python compare ship names with it. Nothing is saved.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
static const CvWString& getWW2UnitLogTag(UnitTypes eUnit)
{
	static std::vector<CvWString> s_aszTags;
	static bool bInit = false;
	static const CvWString s_szNone;
	if (!bInit)
	{
		bInit = true;
		s_aszTags.resize(GC.getNumUnitInfos());
		std::vector<bool> abFromUnit(GC.getNumUnitInfos(), false);
		const char* szList = GC.getDefineSTRING("WW2_UNIT_LOG_TAGS");
		if (szList != NULL)
		{
			std::string sAll(szList);
			size_t iPos = 0;
			while (iPos < sAll.size())
			{
				size_t iEnd = sAll.find(';', iPos);
				if (iEnd == std::string::npos)
				{
					iEnd = sAll.size();
				}
				std::string sEntry = sAll.substr(iPos, iEnd - iPos);
				iPos = iEnd + 1;
				size_t iEq = sEntry.find('=');
				if (iEq == std::string::npos || iEq == 0 || iEq + 1 >= sEntry.size())
				{
					continue;
				}
				std::string sName = sEntry.substr(0, iEq);
				CvWString szTag(sEntry.substr(iEq + 1).c_str());
				if (sName.find("UNITCLASS_") == 0)
				{
					int iClass = GC.getInfoTypeForString(sName.c_str());
					if (iClass < 0)
					{
						continue;
					}
					for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
					{
						if (!abFromUnit[iI] && GC.getUnitInfo((UnitTypes)iI).getUnitClassType() == iClass)
						{
							s_aszTags[iI] = szTag;
						}
					}
				}
				else
				{
					int iUnit = GC.getInfoTypeForString(sName.c_str());
					if (iUnit >= 0 && iUnit < GC.getNumUnitInfos())
					{
						s_aszTags[iUnit] = szTag;
						abFromUnit[iUnit] = true;
					}
				}
			}
		}
	}
	if (eUnit < 0 || eUnit >= (int)s_aszTags.size())
	{
		return s_szNone;
	}
	return s_aszTags[eUnit];
}


CvWString CvUnit::getWW2LogName() const
{
	CvWString szName = m_szName.empty() ? CvWString(m_pUnitInfo->getDescription()) : m_szName;
	const CvWString& szTag = getWW2UnitLogTag(getUnitType());
	if (!szTag.empty())
	{
		szName += L" (";
		szName += szTag;
		szName += L")";
	}
	return szName;
}


void CvUnit::setName(CvWString szNewValue)
{
	gDLL->stripSpecialCharacters(szNewValue);

	m_szName = szNewValue;

	if (IsSelected())
	{
		gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
	}
}


std::string CvUnit::getScriptData() const
{
	return m_szScriptData;
}


void CvUnit::setScriptData(std::string szNewValue)
{
	m_szScriptData = szNewValue;
}


int CvUnit::getTerrainDoubleMoveCount(TerrainTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumTerrainInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiTerrainDoubleMoveCount[eIndex];
}


bool CvUnit::isTerrainDoubleMove(TerrainTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumTerrainInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return (getTerrainDoubleMoveCount(eIndex) > 0);
}


void CvUnit::changeTerrainDoubleMoveCount(TerrainTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumTerrainInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	m_paiTerrainDoubleMoveCount[eIndex] = (m_paiTerrainDoubleMoveCount[eIndex] + iChange);
	FAssert(getTerrainDoubleMoveCount(eIndex) >= 0);
}


int CvUnit::getFeatureDoubleMoveCount(FeatureTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumFeatureInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiFeatureDoubleMoveCount[eIndex];
}


bool CvUnit::isFeatureDoubleMove(FeatureTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumFeatureInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return (getFeatureDoubleMoveCount(eIndex) > 0);
}


void CvUnit::changeFeatureDoubleMoveCount(FeatureTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumFeatureInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	m_paiFeatureDoubleMoveCount[eIndex] = (m_paiFeatureDoubleMoveCount[eIndex] + iChange);
	FAssert(getFeatureDoubleMoveCount(eIndex) >= 0);
}


int CvUnit::getExtraTerrainAttackPercent(TerrainTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumTerrainInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiExtraTerrainAttackPercent[eIndex];
}


void CvUnit::changeExtraTerrainAttackPercent(TerrainTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumTerrainInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");

	if (iChange != 0)
	{
		m_paiExtraTerrainAttackPercent[eIndex] += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraTerrainDefensePercent(TerrainTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumTerrainInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiExtraTerrainDefensePercent[eIndex];
}


void CvUnit::changeExtraTerrainDefensePercent(TerrainTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumTerrainInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");

	if (iChange != 0)
	{
		m_paiExtraTerrainDefensePercent[eIndex] += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraFeatureAttackPercent(FeatureTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumFeatureInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiExtraFeatureAttackPercent[eIndex];
}


void CvUnit::changeExtraFeatureAttackPercent(FeatureTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumFeatureInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");

	if (iChange != 0)
	{
		m_paiExtraFeatureAttackPercent[eIndex] += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraFeatureDefensePercent(FeatureTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumFeatureInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiExtraFeatureDefensePercent[eIndex];
}


void CvUnit::changeExtraFeatureDefensePercent(FeatureTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumFeatureInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");

	if (iChange != 0)
	{
		m_paiExtraFeatureDefensePercent[eIndex] += iChange;

		setInfoBarDirty(true);
	}
}

int CvUnit::getExtraUnitCombatModifier(UnitCombatTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumUnitCombatInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiExtraUnitCombatModifier[eIndex];
}


void CvUnit::changeExtraUnitCombatModifier(UnitCombatTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumUnitCombatInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	m_paiExtraUnitCombatModifier[eIndex] = (m_paiExtraUnitCombatModifier[eIndex] + iChange);
}


bool CvUnit::canAcquirePromotion(PromotionTypes ePromotion) const
{
	FAssertMsg(ePromotion >= 0, "ePromotion is expected to be non-negative (invalid Index)");
	FAssertMsg(ePromotion < GC.getNumPromotionInfos(), "ePromotion is expected to be within maximum bounds (invalid Index)");

	if (isHasPromotion(ePromotion))
	{
		return false;
	}

	if (GC.getPromotionInfo(ePromotion).getPrereqPromotion() != NO_PROMOTION)
	{
		if (!isHasPromotion((PromotionTypes)(GC.getPromotionInfo(ePromotion).getPrereqPromotion())))
		{
			return false;
		}
	}

	if (GC.getPromotionInfo(ePromotion).getPrereqOrPromotion1() != NO_PROMOTION)
	{
		if (!isHasPromotion((PromotionTypes)(GC.getPromotionInfo(ePromotion).getPrereqOrPromotion1())))
		{
			if ((GC.getPromotionInfo(ePromotion).getPrereqOrPromotion2() == NO_PROMOTION) || !isHasPromotion((PromotionTypes)(GC.getPromotionInfo(ePromotion).getPrereqOrPromotion2())))
			{
				return false;
			}
		}
	}

	// WWII in the Pacific+ (Tigranes): national red promotions. Biohazard: Japanese level bombers (units that can fly
	// Strategic Airbomb). Firebombing: American Heavy Bomber class (the B-29 Superfortress).
	if (ePromotion == (PromotionTypes)GC.getInfoTypeForString("PROMOTION_BIOHAZARD"))
	{
		if (!isWW2CivType(getOwnerINLINE(), "CIVILIZATION_JAPAN") || !GC.getUnitInfo(getUnitType()).getDCMAirBomb3())
		{
			return false;
		}
	}
	// Banzai (Tigranes): Japan only; the unit types are limited in isWW2NationalPromotionValid.
	if (ePromotion == (PromotionTypes)GC.getInfoTypeForString("PROMOTION_KAMIKAZE"))
	{
		if (!isWW2CivType(getOwnerINLINE(), "CIVILIZATION_JAPAN"))
		{
			return false;
		}
	}
	if (ePromotion == (PromotionTypes)GC.getInfoTypeForString("PROMOTION_FIREBOMBING"))
	{
		if (!isWW2CivType(getOwnerINLINE(), "CIVILIZATION_AMERICA") || getUnitClassType() != (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_HEAVY_BOMBER"))
		{
			return false;
		}
	}

	if (GC.getPromotionInfo(ePromotion).getTechPrereq() != NO_TECH)
	{
		if (!(GET_TEAM(getTeam()).isHasTech((TechTypes)(GC.getPromotionInfo(ePromotion).getTechPrereq()))))
		{
			return false;
		}
	}

	if (GC.getPromotionInfo(ePromotion).getStateReligionPrereq() != NO_RELIGION)
	{
		if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != GC.getPromotionInfo(ePromotion).getStateReligionPrereq())
		{
			return false;
		}
	}

	if (!isPromotionValid(ePromotion))
	{
		return false;
	}

	return true;
}

bool CvUnit::isPromotionValid(PromotionTypes ePromotion) const
{
	if (!::isPromotionValid(ePromotion, getUnitType(), true))
	{
		return false;
	}

	CvPromotionInfo& promotionInfo = GC.getPromotionInfo(ePromotion);

	if (promotionInfo.getWithdrawalChange() + m_pUnitInfo->getWithdrawalProbability() + getExtraWithdrawal() > GC.getDefineINT("MAX_WITHDRAWAL_PROBABILITY"))
	{
		return false;
	}

	if (promotionInfo.getInterceptChange() + maxInterceptionProbability() > GC.getDefineINT("MAX_INTERCEPTION_PROBABILITY"))
	{
		return false;
	}

	if (promotionInfo.getEvasionChange() + evasionProbability() > GC.getDefineINT("MAX_EVASION_PROBABILITY"))
	{
		return false;
	}

	return true;
}


bool CvUnit::canAcquirePromotionAny() const
{
	int iI;

	for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
	{
		if (canAcquirePromotion((PromotionTypes)iI))
		{
			return true;
		}
	}

	return false;
}


bool CvUnit::isHasPromotion(PromotionTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumPromotionInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_pabHasPromotion[eIndex];
}


void CvUnit::setHasPromotion(PromotionTypes eIndex, bool bNewValue)
{
	int iChange;
	int iI;

	if (isHasPromotion(eIndex) != bNewValue)
	{
		m_pabHasPromotion[eIndex] = bNewValue;

		iChange = ((isHasPromotion(eIndex)) ? 1 : -1);

		changeBlitzCount((GC.getPromotionInfo(eIndex).isBlitz()) ? iChange : 0);
		changeAmphibCount((GC.getPromotionInfo(eIndex).isAmphib()) ? iChange : 0);
		changeRiverCount((GC.getPromotionInfo(eIndex).isRiver()) ? iChange : 0);
		changeEnemyRouteCount((GC.getPromotionInfo(eIndex).isEnemyRoute()) ? iChange : 0);
		changeAlwaysHealCount((GC.getPromotionInfo(eIndex).isAlwaysHeal()) ? iChange : 0);
		changeHillsDoubleMoveCount((GC.getPromotionInfo(eIndex).isHillsDoubleMove()) ? iChange : 0);
		changeImmuneToFirstStrikesCount((GC.getPromotionInfo(eIndex).isImmuneToFirstStrikes()) ? iChange : 0);

		changeExtraVisibilityRange(GC.getPromotionInfo(eIndex).getVisibilityChange() * iChange);
		changeExtraMoves(GC.getPromotionInfo(eIndex).getMovesChange() * iChange);
		changeExtraMoveDiscount(GC.getPromotionInfo(eIndex).getMoveDiscountChange() * iChange);
		changeExtraAirRange(GC.getPromotionInfo(eIndex).getAirRangeChange() * iChange);
		changeExtraIntercept(GC.getPromotionInfo(eIndex).getInterceptChange() * iChange);
		changeExtraEvasion(GC.getPromotionInfo(eIndex).getEvasionChange() * iChange);
		changeExtraFirstStrikes(GC.getPromotionInfo(eIndex).getFirstStrikesChange() * iChange);
		changeExtraChanceFirstStrikes(GC.getPromotionInfo(eIndex).getChanceFirstStrikesChange() * iChange);
		changeExtraWithdrawal(GC.getPromotionInfo(eIndex).getWithdrawalChange() * iChange);
		changeExtraCollateralDamage(GC.getPromotionInfo(eIndex).getCollateralDamageChange() * iChange);
		changeExtraBombardRate(GC.getPromotionInfo(eIndex).getBombardRateChange() * iChange);
/************************************************************************************************/
/* DCM                                     START                                                */
/************************************************************************************************/
		changeDCMBombAccuracy(GC.getPromotionInfo(eIndex).getDCMBombAccuracyChange() * iChange);  //Ninja2
/************************************************************************************************/
/* DCM                                     END                                                */
/************************************************************************************************/
		changeExtraEnemyHeal(GC.getPromotionInfo(eIndex).getEnemyHealChange() * iChange);
		changeExtraNeutralHeal(GC.getPromotionInfo(eIndex).getNeutralHealChange() * iChange);
		changeExtraFriendlyHeal(GC.getPromotionInfo(eIndex).getFriendlyHealChange() * iChange);
		changeSameTileHeal(GC.getPromotionInfo(eIndex).getSameTileHealChange() * iChange);
		changeAdjacentTileHeal(GC.getPromotionInfo(eIndex).getAdjacentTileHealChange() * iChange);
		changeExtraCombatPercent(GC.getPromotionInfo(eIndex).getCombatPercent() * iChange);
		changeExtraCityAttackPercent(GC.getPromotionInfo(eIndex).getCityAttackPercent() * iChange);
		changeExtraCityDefensePercent(GC.getPromotionInfo(eIndex).getCityDefensePercent() * iChange);
		changeExtraHillsAttackPercent(GC.getPromotionInfo(eIndex).getHillsAttackPercent() * iChange);
		changeExtraHillsDefensePercent(GC.getPromotionInfo(eIndex).getHillsDefensePercent() * iChange);
		changeRevoltProtection(GC.getPromotionInfo(eIndex).getRevoltProtection() * iChange);
		changeCollateralDamageProtection(GC.getPromotionInfo(eIndex).getCollateralDamageProtection() * iChange);
		changePillageChange(GC.getPromotionInfo(eIndex).getPillageChange() * iChange);
		changeUpgradeDiscount(GC.getPromotionInfo(eIndex).getUpgradeDiscount() * iChange);
		changeExperiencePercent(GC.getPromotionInfo(eIndex).getExperiencePercent() * iChange);
		changeKamikazePercent((GC.getPromotionInfo(eIndex).getKamikazePercent()) * iChange);
		changeCargoSpace(GC.getPromotionInfo(eIndex).getCargoChange() * iChange);

		for (iI = 0; iI < GC.getNumTerrainInfos(); iI++)
		{
			changeExtraTerrainAttackPercent(((TerrainTypes)iI), (GC.getPromotionInfo(eIndex).getTerrainAttackPercent(iI) * iChange));
			changeExtraTerrainDefensePercent(((TerrainTypes)iI), (GC.getPromotionInfo(eIndex).getTerrainDefensePercent(iI) * iChange));
			changeTerrainDoubleMoveCount(((TerrainTypes)iI), ((GC.getPromotionInfo(eIndex).getTerrainDoubleMove(iI)) ? iChange : 0));
		}

		for (iI = 0; iI < GC.getNumFeatureInfos(); iI++)
		{
			changeExtraFeatureAttackPercent(((FeatureTypes)iI), (GC.getPromotionInfo(eIndex).getFeatureAttackPercent(iI) * iChange));
			changeExtraFeatureDefensePercent(((FeatureTypes)iI), (GC.getPromotionInfo(eIndex).getFeatureDefensePercent(iI) * iChange));
			changeFeatureDoubleMoveCount(((FeatureTypes)iI), ((GC.getPromotionInfo(eIndex).getFeatureDoubleMove(iI)) ? iChange : 0));
		}

		for (iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
		{
			changeExtraUnitCombatModifier(((UnitCombatTypes)iI), (GC.getPromotionInfo(eIndex).getUnitCombatModifierPercent(iI) * iChange));
		}

		for (iI = 0; iI < NUM_DOMAIN_TYPES; iI++)
		{
			changeExtraDomainModifier(((DomainTypes)iI), (GC.getPromotionInfo(eIndex).getDomainModifierPercent(iI) * iChange));
		}

		if (IsSelected())
		{
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true);
		}

		//update graphics
		gDLL->getEntityIFace()->updatePromotionLayers(getUnitEntity());
	}
}


int CvUnit::getSubUnitCount() const
{
	return m_pUnitInfo->getGroupSize();
}


int CvUnit::getSubUnitsAlive() const
{
	return getSubUnitsAlive( getDamage());
}


int CvUnit::getSubUnitsAlive(int iDamage) const
{
	if (iDamage >= maxHitPoints())
	{
		return 0;
	}
	else
	{
		return std::max(1, (((m_pUnitInfo->getGroupSize() * (maxHitPoints() - iDamage)) + (maxHitPoints() / ((m_pUnitInfo->getGroupSize() * 2) + 1))) / maxHitPoints()));
	}
}
// returns true if unit can initiate a war action with plot (possibly by declaring war)
bool CvUnit::potentialWarAction(const CvPlot* pPlot) const
{
	TeamTypes ePlotTeam = pPlot->getTeam();
	TeamTypes eUnitTeam = getTeam();
	
	if (ePlotTeam == NO_TEAM)
	{
		return false;
	}

	if (isEnemy(ePlotTeam, pPlot))
	{
		return true;
	}
	
	if (getGroup()->AI_isDeclareWar(pPlot) && GET_TEAM(eUnitTeam).AI_getWarPlan(ePlotTeam) != NO_WARPLAN)
	{
		return true;
	}

	return false;
}

void CvUnit::read(FDataStreamBase* pStream)
{
	// Init data before load
	reset();

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// Dale - RB: Field Bombard START
	pStream->Read(&m_iDCMBombRange);
	pStream->Read(&m_iDCMBombAccuracy);
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	pStream->Read(&m_iID);
	pStream->Read(&m_iGroupID);
	pStream->Read(&m_iHotKeyNumber);
	pStream->Read(&m_iX);
	pStream->Read(&m_iY);
	pStream->Read(&m_iLastMoveTurn);
	pStream->Read(&m_iReconX);
	pStream->Read(&m_iReconY);
	pStream->Read(&m_iGameTurnCreated);
	pStream->Read(&m_iDamage);
	pStream->Read(&m_iMoves);
	pStream->Read(&m_iExperience);
	pStream->Read(&m_iLevel);
	pStream->Read(&m_iCargo);
	pStream->Read(&m_iCargoCapacity);
	pStream->Read(&m_iAttackPlotX);
	pStream->Read(&m_iAttackPlotY);
	pStream->Read(&m_iCombatTimer);
	pStream->Read(&m_iCombatFirstStrikes);
	if (uiFlag < 2)
	{
		int iCombatDamage;
		pStream->Read(&iCombatDamage);
	}
	pStream->Read(&m_iFortifyTurns);
	pStream->Read(&m_iBlitzCount);
	pStream->Read(&m_iAmphibCount);
	pStream->Read(&m_iRiverCount);
	pStream->Read(&m_iEnemyRouteCount);
	pStream->Read(&m_iAlwaysHealCount);
	pStream->Read(&m_iHillsDoubleMoveCount);
	pStream->Read(&m_iImmuneToFirstStrikesCount);
	pStream->Read(&m_iExtraVisibilityRange);
	pStream->Read(&m_iExtraMoves);
	pStream->Read(&m_iExtraMoveDiscount);
	pStream->Read(&m_iExtraAirRange);
	pStream->Read(&m_iExtraIntercept);
	pStream->Read(&m_iExtraEvasion);
	pStream->Read(&m_iExtraFirstStrikes);
	pStream->Read(&m_iExtraChanceFirstStrikes);
	pStream->Read(&m_iExtraWithdrawal);
	pStream->Read(&m_iExtraCollateralDamage);
	pStream->Read(&m_iExtraBombardRate);
	pStream->Read(&m_iExtraEnemyHeal);
	pStream->Read(&m_iExtraNeutralHeal);
	pStream->Read(&m_iExtraFriendlyHeal);
	pStream->Read(&m_iSameTileHeal);
	pStream->Read(&m_iAdjacentTileHeal);
	pStream->Read(&m_iExtraCombatPercent);
	pStream->Read(&m_iExtraCityAttackPercent);
	pStream->Read(&m_iExtraCityDefensePercent);
	pStream->Read(&m_iExtraHillsAttackPercent);
	pStream->Read(&m_iExtraHillsDefensePercent);
	pStream->Read(&m_iRevoltProtection);
	pStream->Read(&m_iCollateralDamageProtection);
	pStream->Read(&m_iPillageChange);
	pStream->Read(&m_iUpgradeDiscount);
	pStream->Read(&m_iExperiencePercent);
	pStream->Read(&m_iKamikazePercent);
	pStream->Read(&m_iBaseCombat);
	pStream->Read((int*)&m_eFacingDirection);
	pStream->Read(&m_iImmobileTimer);

	pStream->Read(&m_bMadeAttack);
	pStream->Read(&m_bMadeInterception);
	pStream->Read(&m_bPromotionReady);
	pStream->Read(&m_bDeathDelay);
	pStream->Read(&m_bCombatFocus);
	// m_bInfoBarDirty not saved...
	pStream->Read(&m_bBlockading);
	if (uiFlag > 0)
	{
		pStream->Read(&m_bAirCombat);
	}

	pStream->Read((int*)&m_eOwner);
	pStream->Read((int*)&m_eCapturingPlayer);
	pStream->Read((int*)&m_eUnitType);
	FAssert(NO_UNIT != m_eUnitType);
	m_pUnitInfo = (NO_UNIT != m_eUnitType) ? &GC.getUnitInfo(m_eUnitType) : NULL;
	pStream->Read((int*)&m_eLeaderUnitType);

	pStream->Read((int*)&m_combatUnit.eOwner);
	pStream->Read(&m_combatUnit.iID);
	pStream->Read((int*)&m_transportUnit.eOwner);
	pStream->Read(&m_transportUnit.iID);

	pStream->Read(NUM_DOMAIN_TYPES, m_aiExtraDomainModifier);

	pStream->ReadString(m_szName);
	pStream->ReadString(m_szScriptData);

	pStream->Read(GC.getNumPromotionInfos(), m_pabHasPromotion);

	pStream->Read(GC.getNumTerrainInfos(), m_paiTerrainDoubleMoveCount);
	pStream->Read(GC.getNumFeatureInfos(), m_paiFeatureDoubleMoveCount);
	pStream->Read(GC.getNumTerrainInfos(), m_paiExtraTerrainAttackPercent);
	pStream->Read(GC.getNumTerrainInfos(), m_paiExtraTerrainDefensePercent);
	pStream->Read(GC.getNumFeatureInfos(), m_paiExtraFeatureAttackPercent);
	pStream->Read(GC.getNumFeatureInfos(), m_paiExtraFeatureDefensePercent);
	pStream->Read(GC.getNumUnitCombatInfos(), m_paiExtraUnitCombatModifier);
	if (uiFlag >= 3)
	{
		pStream->Read(&m_iWW2PlotTurn); // WW2 build 30 (older saves: 0, so their units count as long settled)
	}

	// WW2 build 30 (Tigran, 20 Dec: "missing target must be something like 20-30% not each time"): a unit's bombard
	// accuracy was copied from its unit type when it was made and saved with it, so a change to iDCMBombAccuracy never
	// reached units already on the map. Work it out again from the unit type and the promotions it holds; once per
	// unit per load, one pass over the promotions.
	if (m_pUnitInfo != NULL)
	{
		m_iDCMBombAccuracy = m_pUnitInfo->getDCMBombAccuracy();
		for (int iI = 0; iI < GC.getNumPromotionInfos(); iI++)
		{
			if (m_pabHasPromotion[iI])
			{
				m_iDCMBombAccuracy += GC.getPromotionInfo((PromotionTypes)iI).getDCMBombAccuracyChange();
			}
		}
	}

	// WW2 build 36: the number of seats is saved with each unit too. Armored Trucks built before they could carry anyone
	// were saved with none; they get their seat when the game is loaded.
	if (isWW2GarrisonCarrier(m_eUnitType) && m_iCargoCapacity < m_pUnitInfo->getCargoSpace())
	{
		m_iCargoCapacity = m_pUnitInfo->getCargoSpace();
	}
}


void CvUnit::write(FDataStreamBase* pStream)
{
	uint uiFlag=3;	// WW2 build 30: 3 = m_iWW2PlotTurn at the end
	pStream->Write(uiFlag);		// flag for expansion

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// Dale - RB: Field Bombard START
	pStream->Write(m_iDCMBombRange);
	pStream->Write(m_iDCMBombAccuracy);
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	pStream->Write(m_iID);
	pStream->Write(m_iGroupID);
	pStream->Write(m_iHotKeyNumber);
	pStream->Write(m_iX);
	pStream->Write(m_iY);
	pStream->Write(m_iLastMoveTurn);
	pStream->Write(m_iReconX);
	pStream->Write(m_iReconY);
	pStream->Write(m_iGameTurnCreated);
	pStream->Write(m_iDamage);
	pStream->Write(m_iMoves);
	pStream->Write(m_iExperience);
	pStream->Write(m_iLevel);
	pStream->Write(m_iCargo);
	pStream->Write(m_iCargoCapacity);
	pStream->Write(m_iAttackPlotX);
	pStream->Write(m_iAttackPlotY);
	pStream->Write(m_iCombatTimer);
	pStream->Write(m_iCombatFirstStrikes);
	pStream->Write(m_iFortifyTurns);
	pStream->Write(m_iBlitzCount);
	pStream->Write(m_iAmphibCount);
	pStream->Write(m_iRiverCount);
	pStream->Write(m_iEnemyRouteCount);
	pStream->Write(m_iAlwaysHealCount);
	pStream->Write(m_iHillsDoubleMoveCount);
	pStream->Write(m_iImmuneToFirstStrikesCount);
	pStream->Write(m_iExtraVisibilityRange);
	pStream->Write(m_iExtraMoves);
	pStream->Write(m_iExtraMoveDiscount);
	pStream->Write(m_iExtraAirRange);
	pStream->Write(m_iExtraIntercept);
	pStream->Write(m_iExtraEvasion);
	pStream->Write(m_iExtraFirstStrikes);
	pStream->Write(m_iExtraChanceFirstStrikes);
	pStream->Write(m_iExtraWithdrawal);
	pStream->Write(m_iExtraCollateralDamage);
	pStream->Write(m_iExtraBombardRate);
	pStream->Write(m_iExtraEnemyHeal);
	pStream->Write(m_iExtraNeutralHeal);
	pStream->Write(m_iExtraFriendlyHeal);
	pStream->Write(m_iSameTileHeal);
	pStream->Write(m_iAdjacentTileHeal);
	pStream->Write(m_iExtraCombatPercent);
	pStream->Write(m_iExtraCityAttackPercent);
	pStream->Write(m_iExtraCityDefensePercent);
	pStream->Write(m_iExtraHillsAttackPercent);
	pStream->Write(m_iExtraHillsDefensePercent);
	pStream->Write(m_iRevoltProtection);
	pStream->Write(m_iCollateralDamageProtection);
	pStream->Write(m_iPillageChange);
	pStream->Write(m_iUpgradeDiscount);
	pStream->Write(m_iExperiencePercent);
	pStream->Write(m_iKamikazePercent);
	pStream->Write(m_iBaseCombat);
	pStream->Write(m_eFacingDirection);
	pStream->Write(m_iImmobileTimer);

	pStream->Write(m_bMadeAttack);
	pStream->Write(m_bMadeInterception);
	pStream->Write(m_bPromotionReady);
	pStream->Write(m_bDeathDelay);
	pStream->Write(m_bCombatFocus);
	// m_bInfoBarDirty not saved...
	pStream->Write(m_bBlockading);
	pStream->Write(m_bAirCombat);

	pStream->Write(m_eOwner);
	pStream->Write(m_eCapturingPlayer);
	pStream->Write(m_eUnitType);
	pStream->Write(m_eLeaderUnitType);

	pStream->Write(m_combatUnit.eOwner);
	pStream->Write(m_combatUnit.iID);
	pStream->Write(m_transportUnit.eOwner);
	pStream->Write(m_transportUnit.iID);

	pStream->Write(NUM_DOMAIN_TYPES, m_aiExtraDomainModifier);

	pStream->WriteString(m_szName);
	pStream->WriteString(m_szScriptData);

	pStream->Write(GC.getNumPromotionInfos(), m_pabHasPromotion);

	pStream->Write(GC.getNumTerrainInfos(), m_paiTerrainDoubleMoveCount);
	pStream->Write(GC.getNumFeatureInfos(), m_paiFeatureDoubleMoveCount);
	pStream->Write(GC.getNumTerrainInfos(), m_paiExtraTerrainAttackPercent);
	pStream->Write(GC.getNumTerrainInfos(), m_paiExtraTerrainDefensePercent);
	pStream->Write(GC.getNumFeatureInfos(), m_paiExtraFeatureAttackPercent);
	pStream->Write(GC.getNumFeatureInfos(), m_paiExtraFeatureDefensePercent);
	pStream->Write(GC.getNumUnitCombatInfos(), m_paiExtraUnitCombatModifier);
	pStream->Write(m_iWW2PlotTurn); // WW2 build 30
}

// Protected Functions...

bool CvUnit::canAdvance(const CvPlot* pPlot, int iThreshold) const
{
	FAssert(canFight());
	FAssert(!(isAnimal() && pPlot->isCity()));
	FAssert(getDomainType() != DOMAIN_AIR);
	FAssert(getDomainType() != DOMAIN_IMMOBILE);

	if (pPlot->getNumVisibleEnemyDefenders(this) > iThreshold)
	{
		return false;
	}

	if (isNoCapture())
	{
		if (pPlot->isEnemyCity(*this))
		{
			return false;
		}
	}

	return true;
}


void CvUnit::collateralCombat(const CvPlot* pPlot, CvUnit* pSkipUnit)
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	CvWString szBuffer;
	int iTheirStrength;
	int iStrengthFactor;
	int iCollateralDamage;
	int iUnitDamage;
	int iDamageCount;
	int iPossibleTargets;
	int iCount;
	int iValue;
	int iBestValue;
	std::map<CvUnit*, int> mapUnitDamage;
	std::map<CvUnit*, int>::iterator it;

	int iCollateralStrength = (getDomainType() == DOMAIN_AIR ? airBaseCombatStr() : baseCombatStr()) * collateralDamage() / 100;
	// WW2 build 28: the collateral damage of a bombardment also falls with the firing unit's health
	if (CvWW2BombardFire::isActive())
	{
		iCollateralStrength = ww2HealthScaled(iCollateralStrength);
	}
	if (iCollateralStrength == 0)
	{
		return;
	}

	iPossibleTargets = std::min((pPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits());

	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		// WW2 build 28: field artillery (Artillery, Mobile Artillery) takes no collateral damage from other field
		// artillery; against guns, guns must fire counter-battery or aim a bombard at them. Bombers, ships and
		// the Zippo still do collateral damage to guns.
		if (pLoopUnit != pSkipUnit && !(pLoopUnit->isWW2CounterBattery() && isWW2FieldArtillery()))
		{
			if (isEnemy(pLoopUnit->getTeam(), pPlot))
			{
				if (!(pLoopUnit->isInvisible(getTeam(), false)))
				{
					if (pLoopUnit->canDefend())
					{
						iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "Collateral Damage"));

						iValue *= pLoopUnit->currHitPoints();

						mapUnitDamage[pLoopUnit] = iValue;
					}
				}
			}
		}
	}

	CvCity* pCity = NULL;
	if (getDomainType() == DOMAIN_AIR)
	{
		pCity = pPlot->getPlotCity();
	}

	iDamageCount = 0;
	iCount = 0;

	while (iCount < iPossibleTargets)
	{
		iBestValue = 0;
		pBestUnit = NULL;

		for (it = mapUnitDamage.begin(); it != mapUnitDamage.end(); it++)
		{
			if (it->second > iBestValue)
			{
				iBestValue = it->second;
				pBestUnit = it->first;
			}
		}

		if (pBestUnit != NULL)
		{
			mapUnitDamage.erase(pBestUnit);

			if (NO_UNITCOMBAT == getUnitCombatType() || !pBestUnit->getUnitInfo().getUnitCombatCollateralImmune(getUnitCombatType()))
			{
				iTheirStrength = pBestUnit->baseCombatStr();

				iStrengthFactor = ((iCollateralStrength + iTheirStrength + 1) / 2);

				iCollateralDamage = (GC.getDefineINT("COLLATERAL_COMBAT_DAMAGE") * (iCollateralStrength + iStrengthFactor)) / (iTheirStrength + iStrengthFactor);

				iCollateralDamage *= 100 + getExtraCollateralDamage();

				iCollateralDamage *= std::max(0, 100 - pBestUnit->getCollateralDamageProtection());
				iCollateralDamage /= 100;

				if (pCity != NULL)
				{
					iCollateralDamage *= 100 + pCity->getAirModifier();
					iCollateralDamage /= 100;
				}

				iCollateralDamage /= 100;

				iCollateralDamage = std::max(0, iCollateralDamage);

				int iMaxDamage = std::min(collateralDamageLimit(), (collateralDamageLimit() * (iCollateralStrength + iStrengthFactor)) / (iTheirStrength + iStrengthFactor));
				iUnitDamage = std::max(pBestUnit->getDamage(), std::min(pBestUnit->getDamage() + iCollateralDamage, iMaxDamage));
				iUnitDamage = capWW2BombardDamage(pBestUnit, iUnitDamage, this);	// WW2: Fukkaku positions

				if (pBestUnit->getDamage() != iUnitDamage)
				{
					pBestUnit->setDamage(iUnitDamage, getOwnerINLINE());
					iDamageCount++;
				}
			}

			iCount++;
		}
		else
		{
			break;
		}
	}

	if (iDamageCount > 0)
	{
		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_SUFFER_COL_DMG", iDamageCount);
		gDLL->getInterfaceIFace()->addMessage(pSkipUnit->getOwnerINLINE(), (pSkipUnit->getDomainType() != DOMAIN_AIR), GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_COLLATERAL", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pSkipUnit->getX_INLINE(), pSkipUnit->getY_INLINE(), true, true);

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_INFLICT_COL_DMG", getWW2LogName().GetCString(), iDamageCount);
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_COLLATERAL", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pSkipUnit->getX_INLINE(), pSkipUnit->getY_INLINE());
	}
}


void CvUnit::flankingStrikeCombat(const CvPlot* pPlot, int iAttackerStrength, int iAttackerFirepower, int iDefenderOdds, int iDefenderDamage, CvUnit* pSkipUnit)
{
	if (pPlot->isCity(true, pSkipUnit->getTeam()))
	{
		return;
	}

	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();

	std::vector< std::pair<CvUnit*, int> > listFlankedUnits;
	while (NULL != pUnitNode)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit != pSkipUnit)
		{
			if (!pLoopUnit->isDead() && isEnemy(pLoopUnit->getTeam(), pPlot))
			{
				if (!(pLoopUnit->isInvisible(getTeam(), false)))
				{
					if (pLoopUnit->canDefend())
					{
						int iFlankingStrength = m_pUnitInfo->getFlankingStrikeUnitClass(pLoopUnit->getUnitClassType());

						if (iFlankingStrength > 0)
						{
							int iFlankedDefenderStrength;
							int iFlankedDefenderOdds;
							int iAttackerDamage;
							int iFlankedDefenderDamage;

							getDefenderCombatValues(*pLoopUnit, pPlot, iAttackerStrength, iAttackerFirepower, iFlankedDefenderOdds, iFlankedDefenderStrength, iAttackerDamage, iFlankedDefenderDamage);

							if (GC.getGameINLINE().getSorenRandNum(GC.getDefineINT("COMBAT_DIE_SIDES"), "Flanking Combat") >= iDefenderOdds)
							{
								int iCollateralDamage = (iFlankingStrength * iDefenderDamage) / 100;
								int iUnitDamage = std::max(pLoopUnit->getDamage(), std::min(pLoopUnit->getDamage() + iCollateralDamage, collateralDamageLimit()));

								if (pLoopUnit->getDamage() != iUnitDamage)
								{
									listFlankedUnits.push_back(std::make_pair(pLoopUnit, iUnitDamage));
								}
							}
						}
					}
				}
			}
		}
	}

	int iNumUnitsHit = std::min((int)listFlankedUnits.size(), collateralDamageMaxUnits());

	for (int i = 0; i < iNumUnitsHit; ++i)
	{
		int iIndexHit = GC.getGameINLINE().getSorenRandNum(listFlankedUnits.size(), "Pick Flanked Unit");
		CvUnit* pUnit = listFlankedUnits[iIndexHit].first;
		int iDamage = listFlankedUnits[iIndexHit].second;
		pUnit->setDamage(iDamage, getOwnerINLINE());
		if (pUnit->isDead())
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_KILLED_UNIT_BY_FLANKING", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString(), pUnit->getVisualCivAdjective(getTeam()));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_UNIT_DIED_BY_FLANKING", pUnit->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(pUnit->getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			pUnit->kill(false); 
		}
		
		listFlankedUnits.erase(std::remove(listFlankedUnits.begin(), listFlankedUnits.end(), listFlankedUnits[iIndexHit]));
	}

	if (iNumUnitsHit > 0)
	{
		CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_DAMAGED_UNITS_BY_FLANKING", getWW2LogName().GetCString(), iNumUnitsHit);
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

		if (NULL != pSkipUnit)
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_UNITS_DAMAGED_BY_FLANKING", getWW2LogName().GetCString(), iNumUnitsHit);
			gDLL->getInterfaceIFace()->addMessage(pSkipUnit->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
	}
}


// Returns true if we were intercepted...
bool CvUnit::interceptTest(const CvPlot* pPlot)
{
	if (GC.getGameINLINE().getSorenRandNum(100, "Evasion Rand") >= evasionProbability())
	{
		CvUnit* pInterceptor = bestInterceptor(pPlot);

		if (pInterceptor != NULL)
		{
			if (GC.getGameINLINE().getSorenRandNum(100, "Intercept Rand (Air)") < pInterceptor->currInterceptionProbability())
			{
				fightInterceptor(pPlot, false);

				return true;
			}
		}
	}

	return false;
}


CvUnit* CvUnit::airStrikeTarget(const CvPlot* pPlot) const
{
	CvUnit* pDefender;

	pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);

	if (pDefender != NULL)
	{
		if (!pDefender->isDead())
		{
			if (pDefender->canDefend())
			{
				return pDefender;
			}
		}
	}

	return NULL;
}


bool CvUnit::canAirStrike(const CvPlot* pPlot) const
{
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	if (isWW2DoolittleBomber(this)) // build 30: no strikes on ships or troops, strategic bombing only
	{
		return false;
	}

	if (!canAirAttack())
	{
		return false;
	}

	if (pPlot == plot())
	{
		return false;
	}

	if (!pPlot->isVisible(getTeam(), false))
	{
		return false;
	}

	if (plotDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > airRange())
	{
		return false;
	}

	if (isWW2SurpriseHeldFor(this, pPlot)) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}

	if (airStrikeTarget(pPlot) == NULL)
	{
		return false;
	}

	return true;
}


bool CvUnit::airStrike(CvPlot* pPlot)
{
	if (!canAirStrike(pPlot))
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		return false;
	}

	CvUnit* pDefender = airStrikeTarget(pPlot);

	FAssert(pDefender != NULL);
	FAssert(pDefender->canDefend());

	setReconPlot(pPlot);

	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());

	int iDamage = airCombatDamage(pDefender);

/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes): One-shot (Gaius called it "Lucky hit")                      */
/* Replaces DCM 2.6's "critical hit" (Ninja2), whose defines the mod never set.                 */
/* Build 35: every plane can damage a ship all the way to 100%, so ships can be sunk; planes    */
/* other than fighters also get a one-shot roll that sinks the ship outright: WW2_ONE_SHOT_CHANCE (5%), or  */
/* WW2_ONE_SHOT_SURPRISE_CHANCE (20% since build 35) with the Surprise promotion (2011: 10/20%). */
/* Same rule as Gaius Octavius's 2011 DLL, except the plane now gets the kill and experience.  */
/************************************************************************************************/
	// build 35 (Tigran): no air combat limit any more: a plane can damage any unit all the way, ships included; the floors
	// (capWW2BombardDamage: Fukkaku positions, troops in a Fort or a city with a Bunker) still hold
	int iAirLimit = pDefender->maxHitPoints();
	bool bLuckyHit = false;
	bool bMissed = false;

	if (pDefender->getDomainType() == DOMAIN_SEA)
	{
		iDamage = rollWW2ShipDamage(iDamage, bMissed);
	}

	// Build 11 (Tigranes): fighters never roll the one-shot.
	if (pDefender->getDomainType() == DOMAIN_SEA && !bMissed && !isWW2Fighter(this))
	{
		int iLuckyChance = hasWW2Surprise(this) ? getWW2Define("WW2_ONE_SHOT_SURPRISE_CHANCE", 10) : getWW2Define("WW2_ONE_SHOT_CHANCE", 5);
		bLuckyHit = rollWW2Chance(iLuckyChance, "One-shot");
	}
	int iUnitDamage = std::max(pDefender->getDamage(), std::min((pDefender->getDamage() + iDamage), iAirLimit));
	iUnitDamage = capWW2BombardDamage(pDefender, iUnitDamage, this);	// WW2: Fukkaku positions, build 29 kill rule
	logWW2BombardKill(this, pDefender, iUnitDamage, "air strike");
	if (bLuckyHit)
	{
		iUnitDamage = pDefender->maxHitPoints();
	}
	bool bSunk = (pDefender->getDomainType() == DOMAIN_SEA && iUnitDamage >= pDefender->maxHitPoints());

	CvWString szBuffer;
	if (bSunk)
	{
		szBuffer = gDLL->getText(bLuckyHit ? "TXT_KEY_WW2_LUCKY_HIT_ENEMY" : "TXT_KEY_WW2_AIRSTRIKE_SINK_ENEMY", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), getWW2SinkVerb(pDefender).GetCString());
		gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

		szBuffer = gDLL->getText(bLuckyHit ? "TXT_KEY_WW2_LUCKY_HIT_YOU" : "TXT_KEY_WW2_AIRSTRIKE_SINK_YOU", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), getWW2SinkVerb(pDefender).GetCString());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACKED", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	}
	else
	{
		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ARE_ATTACKED_BY_AIR", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
		gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ATTACK_BY_AIR", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACKED", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	}

	collateralCombat(pPlot, pDefender);

	pDefender->setDamage(iUnitDamage, getOwnerINLINE());

	if (bSunk)
	{
		giveWW2SinkExperience(this, pPlot);
	}
/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes): One-shot                                END                 */
/************************************************************************************************/

	return true;
}

bool CvUnit::canRangeStrike() const
{
	if (getDomainType() == DOMAIN_AIR)
	{
		return false;
	}

	if (airRange() <= 0)
	{
		return false;
	}

	if (airBaseCombatStr() <= 0)
	{
		return false;
	}

	if (!canFight())
	{
		return false;
	}

	if (isMadeAttack() && !isBlitz())
	{
		return false;
	}

	if (!canMove() && getMoves() > 0)
	{
		return false;
	}

	return true;
}

bool CvUnit::canRangeStrikeAt(const CvPlot* pPlot, int iX, int iY) const
{
	if (!canRangeStrike())
	{
		return false;
	}

	CvPlot* pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	if (NULL == pTargetPlot)
	{
		return false;
	}

	if (!pPlot->isVisible(getTeam(), false))
	{
		return false;
	}

	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}

	CvUnit* pDefender = airStrikeTarget(pTargetPlot);
	if (NULL == pDefender)
	{
		return false;
	}

	if (!pPlot->canSeePlot(pTargetPlot, getTeam(), airRange(), getFacingDirection(true)))
	{
		return false;
	}
	
	return true;
}


bool CvUnit::rangeStrike(int iX, int iY)
{
	CvUnit* pDefender;
	CvWString szBuffer;
	int iUnitDamage;
	int iDamage;

	CvPlot* pPlot = GC.getMapINLINE().plot(iX, iY);
	if (NULL == pPlot)
	{
		return false;
	}

	if (!canRangeStrikeAt(pPlot, iX, iY))
	{
		return false;
	}

	pDefender = airStrikeTarget(pPlot);

	FAssert(pDefender != NULL);
	FAssert(pDefender->canDefend());

	if (GC.getDefineINT("RANGED_ATTACKS_USE_MOVES") == 0)
	{
		setMadeAttack(true);
	}
	changeMoves(GC.getMOVE_DENOMINATOR());

	iDamage = rangeCombatDamage(pDefender);

	iUnitDamage = std::max(pDefender->getDamage(), std::min((pDefender->getDamage() + iDamage), isWW2BombardKillable(pDefender, this) ? pDefender->maxHitPoints() : airCombatLimit()));	// WW2 build 29
	iUnitDamage = capWW2BombardDamage(pDefender, iUnitDamage, this);	// WW2: Fukkaku positions, build 29 kill rule
	logWW2BombardKill(this, pDefender, iUnitDamage, "range strike");

	szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ARE_ATTACKED_BY_AIR", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
	//red icon over attacking unit
	gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_COMBAT", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), this->getX_INLINE(), this->getY_INLINE(), true, true);
	//white icon over defending unit
	gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, 0, L"", "AS2D_COMBAT", MESSAGE_TYPE_DISPLAY_ONLY, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), pDefender->getX_INLINE(), pDefender->getY_INLINE(), true, true);

	szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ATTACK_BY_AIR", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_COMBAT", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

	collateralCombat(pPlot, pDefender);

	//set damage but don't update entity damage visibility
	pDefender->setDamage(iUnitDamage, getOwnerINLINE(), false);

	if (pPlot->isActiveVisible(false))
	{
		// Range strike entity mission
		CvMissionDefinition kDefiniton;
		kDefiniton.setMissionTime(GC.getMissionInfo(MISSION_RANGE_ATTACK).getTime() * gDLL->getSecsPerTurn());
		kDefiniton.setMissionType(MISSION_RANGE_ATTACK);
		kDefiniton.setPlot(pDefender->plot());
		kDefiniton.setUnit(BATTLE_UNIT_ATTACKER, this);
		kDefiniton.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
		gDLL->getEntityIFace()->AddMission(&kDefiniton);

		//delay death
		pDefender->getGroup()->setMissionTimer(GC.getMissionInfo(MISSION_RANGE_ATTACK).getTime());
	}

	return true;
}

//------------------------------------------------------------------------------------------------
// FUNCTION:    CvUnit::planBattle
//! \brief      Determines in general how a battle will progress.
//!
//!				Note that the outcome of the battle is not determined here. This function plans
//!				how many sub-units die and in which 'rounds' of battle.
//! \param      kBattleDefinition The battle definition, which receives the battle plan.
//! \retval     The number of game turns that the battle should be given.
//------------------------------------------------------------------------------------------------
int CvUnit::planBattle( CvBattleDefinition & kBattleDefinition ) const
{
#define BATTLE_TURNS_SETUP 4
#define BATTLE_TURNS_ENDING 4
#define BATTLE_TURNS_MELEE 6
#define BATTLE_TURNS_RANGED 6
#define BATTLE_TURN_RECHECK 4

	int								aiUnitsBegin[BATTLE_UNIT_COUNT];
	int								aiUnitsEnd[BATTLE_UNIT_COUNT];
	int								aiToKillMelee[BATTLE_UNIT_COUNT];
	int								aiToKillRanged[BATTLE_UNIT_COUNT];
	CvBattleRoundVector::iterator	iIterator;
	int								i, j;
	bool							bIsLoser;
	int								iRoundIndex;
	int								iTotalRounds = 0;
	int								iRoundCheck = BATTLE_TURN_RECHECK;

	// Initial conditions
	kBattleDefinition.setNumRangedRounds(0);
	kBattleDefinition.setNumMeleeRounds(0);

	int iFirstStrikesDelta = kBattleDefinition.getFirstStrikes(BATTLE_UNIT_ATTACKER) - kBattleDefinition.getFirstStrikes(BATTLE_UNIT_DEFENDER);
	if (iFirstStrikesDelta > 0) // Attacker first strikes
	{
		int iKills = computeUnitsToDie( kBattleDefinition, true, BATTLE_UNIT_DEFENDER );
		kBattleDefinition.setNumRangedRounds(std::max(iFirstStrikesDelta, iKills / iFirstStrikesDelta));
	}
	else if (iFirstStrikesDelta < 0) // Defender first strikes
	{
		int iKills = computeUnitsToDie( kBattleDefinition, true, BATTLE_UNIT_ATTACKER );
		iFirstStrikesDelta = -iFirstStrikesDelta;
		kBattleDefinition.setNumRangedRounds(std::max(iFirstStrikesDelta, iKills / iFirstStrikesDelta));
	}
	increaseBattleRounds( kBattleDefinition);


	// Keep randomizing until we get something valid
	do 
	{
		iRoundCheck++;
		if ( iRoundCheck >= BATTLE_TURN_RECHECK )
		{
			increaseBattleRounds( kBattleDefinition);
			iTotalRounds = kBattleDefinition.getNumRangedRounds() + kBattleDefinition.getNumMeleeRounds();
			iRoundCheck = 0;
		}

		// Make sure to clear the battle plan, we may have to do this again if we can't find a plan that works.
		kBattleDefinition.clearBattleRounds();

		// Create the round list
		CvBattleRound kRound;
		kBattleDefinition.setBattleRound(iTotalRounds, kRound);

		// For the attacker and defender
		for ( i = 0; i < BATTLE_UNIT_COUNT; i++ )
		{
			// Gather some initial information
			BattleUnitTypes unitType = (BattleUnitTypes) i;
			aiUnitsBegin[unitType] = kBattleDefinition.getUnit(unitType)->getSubUnitsAlive(kBattleDefinition.getDamage(unitType, BATTLE_TIME_BEGIN));
			aiToKillRanged[unitType] = computeUnitsToDie( kBattleDefinition, true, unitType);
			aiToKillMelee[unitType] = computeUnitsToDie( kBattleDefinition, false, unitType);
			aiUnitsEnd[unitType] = aiUnitsBegin[unitType] - aiToKillMelee[unitType] - aiToKillRanged[unitType];

			// Make sure that if they aren't dead at the end, they have at least one unit left
			if ( aiUnitsEnd[unitType] == 0 && !kBattleDefinition.getUnit(unitType)->isDead() )
			{
				aiUnitsEnd[unitType]++;
				if ( aiToKillMelee[unitType] > 0 )
				{
					aiToKillMelee[unitType]--;
				}
				else
				{
					aiToKillRanged[unitType]--;
				}
			}

			// If one unit is the loser, make sure that at least one of their units dies in the last round
			if ( aiUnitsEnd[unitType] == 0 )
			{
				kBattleDefinition.getBattleRound(iTotalRounds - 1).addNumKilled(unitType, 1);
				if ( aiToKillMelee[unitType] > 0)
				{
					aiToKillMelee[unitType]--;
				}
				else
				{
					aiToKillRanged[unitType]--;
				}
			}

			// Randomize in which round each death occurs
			bIsLoser = aiUnitsEnd[unitType] == 0;

			// Randomize the ranged deaths
			for ( j = 0; j < aiToKillRanged[unitType]; j++ )
			{
				iRoundIndex = GC.getGameINLINE().getSorenRandNum( range( kBattleDefinition.getNumRangedRounds(), 0, kBattleDefinition.getNumRangedRounds()), "Ranged combat death");
				kBattleDefinition.getBattleRound(iRoundIndex).addNumKilled(unitType, 1);
			}

			// Randomize the melee deaths
			for ( j = 0; j < aiToKillMelee[unitType]; j++ )
			{
				iRoundIndex = GC.getGameINLINE().getSorenRandNum( range( kBattleDefinition.getNumMeleeRounds() - (bIsLoser ? 1 : 2 ), 0, kBattleDefinition.getNumMeleeRounds()), "Melee combat death");
				kBattleDefinition.getBattleRound(kBattleDefinition.getNumRangedRounds() + iRoundIndex).addNumKilled(unitType, 1);
			}

			// Compute alive sums
			int iNumberKilled = 0;
			for(int j=0;j<kBattleDefinition.getNumBattleRounds();j++)
			{
				CvBattleRound &round = kBattleDefinition.getBattleRound(j);
				round.setRangedRound(j < kBattleDefinition.getNumRangedRounds());
				iNumberKilled += round.getNumKilled(unitType);
				round.setNumAlive(unitType, aiUnitsBegin[unitType] - iNumberKilled);
			}
		}

		// Now compute wave sizes
		for(int i=0;i<kBattleDefinition.getNumBattleRounds();i++)
		{
			CvBattleRound &round = kBattleDefinition.getBattleRound(i);
			round.setWaveSize(computeWaveSize(round.isRangedRound(), round.getNumAlive(BATTLE_UNIT_ATTACKER) + round.getNumKilled(BATTLE_UNIT_ATTACKER), round.getNumAlive(BATTLE_UNIT_DEFENDER) + round.getNumKilled(BATTLE_UNIT_DEFENDER)));
		}

		if ( iTotalRounds > 400 )
		{
			kBattleDefinition.setNumMeleeRounds(1);
			kBattleDefinition.setNumRangedRounds(0);
			break;
		}
	} 
	while ( !verifyRoundsValid( kBattleDefinition ));

	//add a little extra time for leader to surrender
	bool attackerLeader = false;
	bool defenderLeader = false;
	bool attackerDie = false;
	bool defenderDie = false;
	int lastRound = kBattleDefinition.getNumBattleRounds() - 1;
	if(kBattleDefinition.getUnit(BATTLE_UNIT_ATTACKER)->getLeaderUnitType() != NO_UNIT)
		attackerLeader = true;
	if(kBattleDefinition.getUnit(BATTLE_UNIT_DEFENDER)->getLeaderUnitType() != NO_UNIT)
		defenderLeader = true;
	if(kBattleDefinition.getBattleRound(lastRound).getNumAlive(BATTLE_UNIT_ATTACKER) == 0)
		attackerDie = true;
	if(kBattleDefinition.getBattleRound(lastRound).getNumAlive(BATTLE_UNIT_DEFENDER) == 0)
		defenderDie = true;

	int extraTime = 0;
	if((attackerLeader && attackerDie) || (defenderLeader && defenderDie))
		extraTime = BATTLE_TURNS_MELEE;
	if(gDLL->getEntityIFace()->GetSiegeTower(kBattleDefinition.getUnit(BATTLE_UNIT_ATTACKER)->getUnitEntity()) || gDLL->getEntityIFace()->GetSiegeTower(kBattleDefinition.getUnit(BATTLE_UNIT_DEFENDER)->getUnitEntity()))
		extraTime = BATTLE_TURNS_MELEE;

	return BATTLE_TURNS_SETUP + BATTLE_TURNS_ENDING + kBattleDefinition.getNumMeleeRounds() * BATTLE_TURNS_MELEE + kBattleDefinition.getNumRangedRounds() * BATTLE_TURNS_MELEE + extraTime;
}

//------------------------------------------------------------------------------------------------
// FUNCTION:	CvBattleManager::computeDeadUnits
//! \brief		Computes the number of units dead, for either the ranged or melee portion of combat.
//! \param		kDefinition The battle definition.
//! \param		bRanged true if computing the number of units that die during the ranged portion of combat,
//!					false if computing the number of units that die during the melee portion of combat.
//! \param		iUnit The index of the unit to compute (BATTLE_UNIT_ATTACKER or BATTLE_UNIT_DEFENDER).
//! \retval		The number of units that should die for the given unit in the given portion of combat
//------------------------------------------------------------------------------------------------
int CvUnit::computeUnitsToDie( const CvBattleDefinition & kDefinition, bool bRanged, BattleUnitTypes iUnit ) const
{
	FAssertMsg( iUnit == BATTLE_UNIT_ATTACKER || iUnit == BATTLE_UNIT_DEFENDER, "Invalid unit index");

	BattleTimeTypes iBeginIndex = bRanged ? BATTLE_TIME_BEGIN : BATTLE_TIME_RANGED;
	BattleTimeTypes iEndIndex = bRanged ? BATTLE_TIME_RANGED : BATTLE_TIME_END;
	return kDefinition.getUnit(iUnit)->getSubUnitsAlive(kDefinition.getDamage(iUnit, iBeginIndex)) - 
		kDefinition.getUnit(iUnit)->getSubUnitsAlive( kDefinition.getDamage(iUnit, iEndIndex));
}

//------------------------------------------------------------------------------------------------
// FUNCTION:    CvUnit::verifyRoundsValid
//! \brief      Verifies that all rounds in the battle plan are valid
//! \param      vctBattlePlan The battle plan
//! \retval     true if the battle plan (seems) valid, false otherwise
//------------------------------------------------------------------------------------------------
bool CvUnit::verifyRoundsValid( const CvBattleDefinition & battleDefinition ) const
{
	for(int i=0;i<battleDefinition.getNumBattleRounds();i++)
	{
		if(!battleDefinition.getBattleRound(i).isValid())
			return false;
	}
	return true;
}

//------------------------------------------------------------------------------------------------
// FUNCTION:    CvUnit::increaseBattleRounds
//! \brief      Increases the number of rounds in the battle.
//! \param      kBattleDefinition The definition of the battle
//------------------------------------------------------------------------------------------------
void CvUnit::increaseBattleRounds( CvBattleDefinition & kBattleDefinition ) const
{
	if ( kBattleDefinition.getUnit(BATTLE_UNIT_ATTACKER)->isRanged() && kBattleDefinition.getUnit(BATTLE_UNIT_DEFENDER)->isRanged())
	{
		kBattleDefinition.addNumRangedRounds(1);
	}
	else
	{
		kBattleDefinition.addNumMeleeRounds(1);
	}
}

//------------------------------------------------------------------------------------------------
// FUNCTION:    CvUnit::computeWaveSize
//! \brief      Computes the wave size for the round.
//! \param      bRangedRound true if the round is a ranged round
//! \param		iAttackerMax The maximum number of attackers that can participate in a wave (alive)
//! \param		iDefenderMax The maximum number of Defenders that can participate in a wave (alive)
//! \retval     The desired wave size for the given parameters
//------------------------------------------------------------------------------------------------
int CvUnit::computeWaveSize( bool bRangedRound, int iAttackerMax, int iDefenderMax ) const
{
	FAssertMsg( getCombatUnit() != NULL, "You must be fighting somebody!" );
	int aiDesiredSize[BATTLE_UNIT_COUNT];
	if ( bRangedRound )
	{
		aiDesiredSize[BATTLE_UNIT_ATTACKER] = getUnitInfo().getRangedWaveSize();
		aiDesiredSize[BATTLE_UNIT_DEFENDER] = getCombatUnit()->getUnitInfo().getRangedWaveSize();
	}
	else
	{
		aiDesiredSize[BATTLE_UNIT_ATTACKER] = getUnitInfo().getMeleeWaveSize();
		aiDesiredSize[BATTLE_UNIT_DEFENDER] = getCombatUnit()->getUnitInfo().getMeleeWaveSize();
	}

	aiDesiredSize[BATTLE_UNIT_DEFENDER] = aiDesiredSize[BATTLE_UNIT_DEFENDER] <= 0 ? iDefenderMax : aiDesiredSize[BATTLE_UNIT_DEFENDER];
	aiDesiredSize[BATTLE_UNIT_ATTACKER] = aiDesiredSize[BATTLE_UNIT_ATTACKER] <= 0 ? iDefenderMax : aiDesiredSize[BATTLE_UNIT_ATTACKER];
	return std::min( std::min( aiDesiredSize[BATTLE_UNIT_ATTACKER], iAttackerMax ), std::min( aiDesiredSize[BATTLE_UNIT_DEFENDER],
		iDefenderMax) );
}

bool CvUnit::isTargetOf(const CvUnit& attacker) const
{
	CvUnitInfo& attackerInfo = attacker.getUnitInfo();
	CvUnitInfo& ourInfo = getUnitInfo();

	if (!plot()->isCity(true, getTeam()))
	{
		if (NO_UNITCLASS != getUnitClassType() && attackerInfo.getTargetUnitClass(getUnitClassType()))
		{
			return true;
		}

		if (NO_UNITCOMBAT != getUnitCombatType() && attackerInfo.getTargetUnitCombat(getUnitCombatType()))
		{
			return true;
		}
	}

	if (NO_UNITCLASS != attackerInfo.getUnitClassType() && ourInfo.getDefenderUnitClass(attackerInfo.getUnitClassType()))
	{
		return true;
	}

	if (NO_UNITCOMBAT != attackerInfo.getUnitCombatType() && ourInfo.getDefenderUnitCombat(attackerInfo.getUnitCombatType()))
	{
		return true;
	}

	return false;
}

bool CvUnit::isEnemy(TeamTypes eTeam, const CvPlot* pPlot) const
{
	if (NULL == pPlot)
	{
		pPlot = plot();
	}

	return (atWar(GET_PLAYER(getCombatOwner(eTeam, pPlot)).getTeam(), eTeam));
}

bool CvUnit::isPotentialEnemy(TeamTypes eTeam, const CvPlot* pPlot) const
{
	if (NULL == pPlot)
	{
		pPlot = plot();
	}

	return (::isPotentialEnemy(GET_PLAYER(getCombatOwner(eTeam, pPlot)).getTeam(), eTeam));
}

bool CvUnit::isSuicide() const
{
	return (m_pUnitInfo->isSuicide() || getKamikazePercent() != 0);
}

int CvUnit::getDropRange() const
{
	return m_pUnitInfo->getDropRange();
}

void CvUnit::getDefenderCombatValues(CvUnit& kDefender, const CvPlot* pPlot, int iOurStrength, int iOurFirepower, int& iTheirOdds, int& iTheirStrength, int& iOurDamage, int& iTheirDamage, CombatDetails* pTheirDetails) const
{
	iTheirStrength = kDefender.currCombatStr(pPlot, this, pTheirDetails);
	int iTheirFirepower = kDefender.currFirepower(pPlot, this);

	FAssert((iOurStrength + iTheirStrength) > 0);
	FAssert((iOurFirepower + iTheirFirepower) > 0);

	iTheirOdds = ((GC.getDefineINT("COMBAT_DIE_SIDES") * iTheirStrength) / (iOurStrength + iTheirStrength));

	if (kDefender.isBarbarian())
	{
		if (GET_PLAYER(getOwnerINLINE()).getWinsVsBarbs() < GC.getHandicapInfo(GET_PLAYER(getOwnerINLINE()).getHandicapType()).getFreeWinsVsBarbs())
		{
			iTheirOdds = std::min((10 * GC.getDefineINT("COMBAT_DIE_SIDES")) / 100, iTheirOdds);
		}
	}
	if (isBarbarian())
	{
		if (GET_PLAYER(kDefender.getOwnerINLINE()).getWinsVsBarbs() < GC.getHandicapInfo(GET_PLAYER(kDefender.getOwnerINLINE()).getHandicapType()).getFreeWinsVsBarbs())
		{
			iTheirOdds =  std::max((90 * GC.getDefineINT("COMBAT_DIE_SIDES")) / 100, iTheirOdds);
		}
	}

	int iStrengthFactor = ((iOurFirepower + iTheirFirepower + 1) / 2);

	iOurDamage = std::max(1, ((GC.getDefineINT("COMBAT_DAMAGE") * (iTheirFirepower + iStrengthFactor)) / (iOurFirepower + iStrengthFactor)));
	iTheirDamage = std::max(1, ((GC.getDefineINT("COMBAT_DAMAGE") * (iOurFirepower + iStrengthFactor)) / (iTheirFirepower + iStrengthFactor)));
}

int CvUnit::getTriggerValue(EventTriggerTypes eTrigger, const CvPlot* pPlot, bool bCheckPlot) const
{
	CvEventTriggerInfo& kTrigger = GC.getEventTriggerInfo(eTrigger);
	if (kTrigger.getNumUnits() <= 0)
	{
		return MIN_INT;
	}

	if (isDead())
	{
		return MIN_INT;
	}

	if (!CvString(kTrigger.getPythonCanDoUnit()).empty())
	{
		long lResult;

		CyArgsList argsList;
		argsList.add(eTrigger);
		argsList.add(getOwnerINLINE());
		argsList.add(getID());

		gDLL->getPythonIFace()->callFunction(PYRandomEventModule, kTrigger.getPythonCanDoUnit(), argsList.makeFunctionArgs(), &lResult);

		if (0 == lResult)
		{
			return MIN_INT;
		}
	}

	if (kTrigger.getNumUnitsRequired() > 0)
	{
		bool bFoundValid = false;
		for (int i = 0; i < kTrigger.getNumUnitsRequired(); ++i)
		{
			if (getUnitClassType() == kTrigger.getUnitRequired(i))
			{
				bFoundValid = true;
				break;
			}
		}

		if (!bFoundValid)
		{
			return MIN_INT;
		}
	}

	if (bCheckPlot)
	{
		if (kTrigger.isUnitsOnPlot())
		{
			if (!plot()->canTrigger(eTrigger, getOwnerINLINE()))
			{
				return MIN_INT;
			}
		}
	}

	int iValue = 0;

	if (0 == getDamage() && kTrigger.getUnitDamagedWeight() > 0)
	{
		return MIN_INT;
	}

	iValue += getDamage() * kTrigger.getUnitDamagedWeight();

	iValue += getExperience() * kTrigger.getUnitExperienceWeight();

	if (NULL != pPlot)
	{
		iValue += plotDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) * kTrigger.getUnitDistanceWeight();
	}

	return iValue;
}

bool CvUnit::canApplyEvent(EventTypes eEvent) const
{
	CvEventInfo& kEvent = GC.getEventInfo(eEvent);

	if (0 != kEvent.getUnitExperience())
	{
		if (!canAcquirePromotionAny())
		{
			return false;
		}
	}

	if (NO_PROMOTION != kEvent.getUnitPromotion())
	{
		if (!canAcquirePromotion((PromotionTypes)kEvent.getUnitPromotion()))
		{
			return false;
		}
	}

	if (kEvent.getUnitImmobileTurns() > 0)
	{
		if (!canAttack())
		{
			return false;
		}
	}

	return true;
}

void CvUnit::applyEvent(EventTypes eEvent)
{
	if (!canApplyEvent(eEvent))
	{
		return;
	}
	
	CvEventInfo& kEvent = GC.getEventInfo(eEvent);

	if (0 != kEvent.getUnitExperience())
	{
		setDamage(0);
		changeExperience(kEvent.getUnitExperience());
	}

	if (NO_PROMOTION != kEvent.getUnitPromotion())
	{
		setHasPromotion((PromotionTypes)kEvent.getUnitPromotion(), true);
	}

	if (kEvent.getUnitImmobileTurns() > 0)
	{
		changeImmobileTimer(kEvent.getUnitImmobileTurns());
		CvWString szText = gDLL->getText("TXT_KEY_EVENT_UNIT_IMMOBILE", getWW2LogName().GetCString(), kEvent.getUnitImmobileTurns());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szText, "AS2D_UNITGIFTED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_UNIT_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
	}

	CvWString szNameKey(kEvent.getUnitNameKey());

	if (!szNameKey.empty())
	{
		setName(gDLL->getText(kEvent.getUnitNameKey()));
	}

	if (kEvent.isDisbandUnit())
	{
		kill(false);
	}
}

const CvArtInfoUnit* CvUnit::getArtInfo(int i, EraTypes eEra) const
{
	return m_pUnitInfo->getArtInfo(i, eEra, (UnitArtStyleTypes) GC.getCivilizationInfo(getCivilizationType()).getUnitArtStyleType());
}

const TCHAR* CvUnit::getButton() const
{
	const CvArtInfoUnit* pArtInfo = getArtInfo(0, GET_PLAYER(getOwnerINLINE()).getCurrentEra());

	if (NULL != pArtInfo)
	{
		return pArtInfo->getButton();
	}

	return m_pUnitInfo->getButton();
}

int CvUnit::getGroupSize() const
{
	return m_pUnitInfo->getGroupSize();
}

int CvUnit::getGroupDefinitions() const
{
	return m_pUnitInfo->getGroupDefinitions();
}

int CvUnit::getUnitGroupRequired(int i) const
{
	return m_pUnitInfo->getUnitGroupRequired(i);
}

bool CvUnit::isRenderAlways() const
{
	return m_pUnitInfo->isRenderAlways();
}

float CvUnit::getAnimationMaxSpeed() const
{
	return m_pUnitInfo->getUnitMaxSpeed();
}

float CvUnit::getAnimationPadTime() const
{
	return m_pUnitInfo->getUnitPadTime();
}

const char* CvUnit::getFormationType() const
{
	return m_pUnitInfo->getFormationType();
}

bool CvUnit::isMechUnit() const
{
	return m_pUnitInfo->isMechUnit();
}

bool CvUnit::isRenderBelowWater() const
{
	return m_pUnitInfo->isRenderBelowWater();
}

int CvUnit::getRenderPriority(UnitSubEntityTypes eUnitSubEntity, int iMeshGroupType, int UNIT_MAX_SUB_TYPES) const
{
	if (eUnitSubEntity == UNIT_SUB_ENTITY_SIEGE_TOWER)
	{
		return (getOwner() * (GC.getNumUnitInfos() + 2) * UNIT_MAX_SUB_TYPES) + iMeshGroupType;
	}
	else
	{
		return (getOwner() * (GC.getNumUnitInfos() + 2) * UNIT_MAX_SUB_TYPES) + m_eUnitType * UNIT_MAX_SUB_TYPES + iMeshGroupType;
	}
}

bool CvUnit::isAlwaysHostile(const CvPlot* pPlot) const
{
	if (!m_pUnitInfo->isAlwaysHostile())
	{
		return false;
	}

	if (NULL != pPlot && pPlot->isCity(true, getTeam()))
	{
		return false;
	}

	return true;
}

bool CvUnit::verifyStackValid()
{
	if (!alwaysInvisible())
	{
		if (plot()->isVisibleEnemyUnit(this))
		{
			return jumpToNearestValidPlot();
		}
	}

	return true;
}


// Private Functions...

//check if quick combat
bool CvUnit::isCombatVisible(const CvUnit* pDefender) const
{
	bool bVisible = false;

	if (!m_pUnitInfo->isQuickCombat())
	{
		if (NULL == pDefender || !pDefender->getUnitInfo().isQuickCombat())
		{
			if (isHuman())
			{
				if (!GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_QUICK_ATTACK))
				{
					bVisible = true;
				}
			}
			else if (NULL != pDefender && pDefender->isHuman())
			{
				if (!GET_PLAYER(pDefender->getOwnerINLINE()).isOption(PLAYEROPTION_QUICK_DEFENSE))
				{
					bVisible = true;
				}
			}
		}
	}

	return bVisible;
}

// used by the executable for the red glow and plot indicators
bool CvUnit::shouldShowEnemyGlow(TeamTypes eForTeam) const
{
	if (isDelayedDeath())
	{
		return false;
	}

	if (getDomainType() == DOMAIN_AIR)
	{
		return false;
	}

	if (!canFight())
	{
		return false;
	}

	CvPlot* pPlot = plot();
	if (pPlot == NULL)
	{
		return false;
	}

	TeamTypes ePlotTeam = pPlot->getTeam();
	if (ePlotTeam != eForTeam)
	{
		return false;
	}

	if (!isEnemy(ePlotTeam))
	{
		return false;
	}

	return true;
}

bool CvUnit::shouldShowFoundBorders() const
{
	return isFound();
}


void CvUnit::cheat(bool bCtrl, bool bAlt, bool bShift)
{
	if (gDLL->getChtLvl() > 0)
	{
		if (bCtrl)
		{
			setPromotionReady(true);
		}
	}
}

float CvUnit::getHealthBarModifier() const
{
	return (GC.getDefineFLOAT("HEALTH_BAR_WIDTH") / (GC.getGameINLINE().getBestLandUnitCombat() * 2));
}

void CvUnit::getLayerAnimationPaths(std::vector<AnimationPathTypes>& aAnimationPaths) const
{
	for (int i=0; i < GC.getNumPromotionInfos(); ++i)
	{
		PromotionTypes ePromotion = (PromotionTypes) i;
		if (isHasPromotion(ePromotion))
		{
			AnimationPathTypes eAnimationPath = (AnimationPathTypes) GC.getPromotionInfo(ePromotion).getLayerAnimationPath();
			if(eAnimationPath != ANIMATIONPATH_NONE)
			{
				aAnimationPaths.push_back(eAnimationPath);
			}
		}
	}
}

int CvUnit::getSelectionSoundScript() const
{
	int iScriptId = getArtInfo(0, GET_PLAYER(getOwnerINLINE()).getCurrentEra())->getSelectionSoundScriptId();
	if (iScriptId == -1)
	{
		iScriptId = GC.getCivilizationInfo(getCivilizationType()).getSelectionSoundScriptId();
	}
	return iScriptId;
}
/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
// Dale - AB: Bombing START
bool CvUnit::canAirBomb1(const CvPlot* pPlot) const
{
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
	{
		return false;
	}

	if (!GC.getUnitInfo(getUnitType()).getDCMAirBomb1())
	{
		return false;
	}
	
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}

	if (airBombBaseRate() == 0)
	{
		return false;
	}

	if (isMadeAttack())
	{
		return false;
	}

	return true;
}

bool CvUnit::canAirBomb1At(const CvPlot* pPlot, int iX, int iY) const
{
	if (isWW2SurpriseHeldFor(this, GC.getMapINLINE().plotINLINE(iX, iY))) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}
	CvCity* pCity;
	CvPlot* pTargetPlot;

	if (!canAirBomb1(pPlot))
	{
		return false;
	}

	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}

	if (pTargetPlot->isOwned())
	{
		if (!atWar(pTargetPlot->getTeam(), getTeam()))
		{
			return false;
		}
	}

	pCity = pTargetPlot->getPlotCity();

	if (pCity != NULL)
	{
		if (!(pCity->isBombardable(this)))
		{
			return false;
		}
	}
	else
	{
		if (pTargetPlot->getImprovementType() == NO_IMPROVEMENT)
		{
/*************************************************************************************************/
/**Can bomb routes                        31/12/09                                NotSoGood      */
/*************************************************************************************************/
/**Original code start
			return false;
/**Original code end**/
			// WWII in the Pacific+ (build 16): route bombing is always on
			return pTargetPlot->getRouteType() != NO_ROUTE;
		}
/*************************************************************************************************/
/**Can bomb routes                        END                                                    */
/*************************************************************************************************/

		if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).isPermanent())
		{
			return false;
		}

		if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).getAirBombDefense() == -1)
		{
			// WW2 build 30: City Ruins (a destroyed Fort) cannot be bombed, but the road or railroad under them can
			return pTargetPlot->getRouteType() != NO_ROUTE;
		}
	}

	return true;
}

// WWII in the Pacific+ (Tigranes, build 35): the defense damage one Airbomb Defenses raid by this plane would do to the
// city on that tile, or 0 if it cannot fly the raid or the raid would not take at least one point off the city's defense.
// The AI asks this before it bombs defenses. Cost: integer checks on one city; no search.
int CvUnit::getWW2DefenseRaidCut(const CvPlot* pTargetPlot) const
{
	CvCity* pCity = (pTargetPlot != NULL) ? pTargetPlot->getPlotCity() : NULL;
	if (pCity == NULL || !canAirBomb1At(plot(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()))
	{
		return 0;
	}
	int iCut = (airBombCurrRate() * std::max(0, 100 - pCity->getBuildingBombardDefense())) / 100; // as in airBomb1
	int iMax = GC.getMAX_CITY_DEFENSE_DAMAGE();
	iCut = std::min(iCut, iMax - pCity->getDefenseDamage());
	if (iCut <= 0)
	{
		return 0;
	}
	// the city's defense after the raid, as CvCity::getDefenseModifier counts it: the Fortifications part never falls below
	// its floor (WW2_BUILDING_DEFENSE_FLOOR_PERCENT), so at the floor a raid takes nothing off and the planes do other work
	int iLeft = std::max(0, iMax - (pCity->getDefenseDamage() + iCut));
	int iBuilding = std::max(pCity->getBuildingDefenseFloor(), (pCity->getBuildingDefense() * iLeft) / iMax);
	int iAfter = std::max(iBuilding, (pCity->getNaturalDefense() * iLeft) / iMax) + (GET_PLAYER(pCity->getOwnerINLINE()).getCityDefenseModifier() * iLeft) / iMax;
	if (iAfter >= pCity->getDefenseModifier(false))
	{
		return 0;
	}
	return iCut;
}

bool CvUnit::airBomb1(int iX, int iY)
{
	CvCity* pCity;
	CvPlot* pPlot;
	CvWString szBuffer;

	if (!canAirBomb1At(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		return true;
	}
/*************************************************************************************************/
/**allowes air bombing unowned plots         12/01/10                             NotSoGood      */
/**                                                                                              */
/**                                                                                              */
/*************************************************************************************************/
/**Original code start
	if (!isEnemy(pPlot->getTeam()))
	{
		getGroup()->groupDeclareWar(pPlot, true);
	}
	if (!isEnemy(pPlot->getTeam()))
	{
		return false;
	}
/**Original code end**/
	if (pPlot->isOwned())
	{
		if (!isEnemy(pPlot->getTeam()))
		{
			getGroup()->groupDeclareWar(pPlot, true);
		}

		if (!isEnemy(pPlot->getTeam()))
		{
			return false;
		}
	}
/*************************************************************************************************/
/**allowes air bombing unowned plots              END                                            */
/*************************************************************************************************/
	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		// WWII in the Pacific+ (build 13): the bombard defense also protects against planes
		pCity->changeDefenseDamage((airBombCurrRate() * std::max(0, 100 - pCity->getBuildingBombardDefense())) / 100);

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_DEFENSES_REDUCED_TO", pCity->getNameKey(), pCity->getDefenseModifier(false), getWW2LogName().GetCString());
		gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

		szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_DEFENSES_REDUCED_TO", getWW2LogName().GetCString(), pCity->getNameKey(), pCity->getDefenseModifier(false));
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE());
	}
	else
	{
		// WWII in the Pacific+ (build 16): the improvement first, then the route
		airBombWW2Tile(pPlot);
	}

	setReconPlot(pPlot);
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());

	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());

		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}
// WWII in the Pacific+ (Tigranes, build 37; Tigran, 2 Jan 2027: "If a plane is conducting Airbomb defense mission
// against improvements with wokers present and strike rolled to be successful, it can instead kill worker with 20%."):
// called by airBombWW2Tile when its roll has hit an improvement. If an enemy worker (any land unit that can work:
// Laborer, Seabees, Korean Laborers, Indian Fast Worker, Allied POW) stands on the tile, then WW2_AIRBOMB_WORKER_KILL_CHANCE
// (20) times out of 100 the bomb kills that worker instead and the improvement stays; both sides get a message. Returns
// true when a worker was killed. Cost: one pass over the units of one tile, only after a hit; the roll is made only
// when a worker is there, so a tile without workers uses the random numbers as before.
static bool killWW2WorkerByAirBomb(CvUnit* pBomber, CvPlot* pPlot, const CvImprovementInfo& kImprovement)
{
	CvUnit* pWorker = NULL;
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL && pWorker == NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && !pLoopUnit->isDead() && !pLoopUnit->isCargo() && isWW2WorkerUnit(pLoopUnit)
			&& pBomber->isEnemy(pLoopUnit->getTeam(), pPlot))
		{
			pWorker = pLoopUnit;
		}
	}
	if (pWorker == NULL || !rollWW2Chance(getWW2Define("WW2_AIRBOMB_WORKER_KILL_CHANCE", 20), "Air Bomb - worker killed"))
	{
		return false;
	}

	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_B37_AIRBOMB_WORKER_YOU", pBomber->getWW2LogName().GetCString(), pWorker->getWW2LogName().GetCString(), kImprovement.getTextKeyWide());
	gDLL->getInterfaceIFace()->addMessage(pBomber->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, pBomber->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	szBuffer = gDLL->getText("TXT_KEY_WW2_B37_AIRBOMB_WORKER_THEM", pWorker->getWW2LogName().GetCString(), kImprovement.getTextKeyWide(), pBomber->getWW2LogName().GetCString(), pBomber->getVisualCivAdjective(pWorker->getTeam()));
	gDLL->getInterfaceIFace()->addMessage(pWorker->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, pBomber->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

	CvString szLine;
	szLine.Format("turn %d: air bomb by player %d from (%d,%d) killed a worker of player %d at (%d,%d) instead of hitting the improvement\n",
		GC.getGameINLINE().getGameTurn(), (int)pBomber->getOwnerINLINE(), pBomber->getX_INLINE(), pBomber->getY_INLINE(),
		(int)pWorker->getOwnerINLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	gDLL->logMsg("WW2_BombardKills.log", szLine);

	pWorker->kill(true, pBomber->getOwnerINLINE());	// counted in WW2_Workers.log as killed
	return true;
}

// WWII in the Pacific+ (Tigranes, build 16): one air strike on a tile without a city. An improvement is
// always hit first; a hit steps it down once (town > village > hamlet > cottage > nothing; any other
// improvement is destroyed) and leaves the road alone. Only a tile with no improvement left has its route
// bombed: a railroad is destroyed WW2_ROUTE_BOMB_RAILROAD_PERCENT (81) times out of 100, a road
// WW2_ROUTE_BOMB_ROAD_PERCENT (41). A railroad that is hit is gone with its road, as before.
void CvUnit::airBombWW2Tile(CvPlot* pPlot)
{
	CvWString szBuffer;

	if (pPlot->getImprovementType() != NO_IMPROVEMENT)
	{
		const CvImprovementInfo& kImprovement = GC.getImprovementInfo(pPlot->getImprovementType());
		if (kImprovement.isPermanent())
		{
			return;
		}
	}
	// WW2 build 30: an improvement that bombs cannot touch (City Ruins, as a destroyed Fort leaves) no longer
	// shields the tile's road or railroad, which is bombed below as on a bare tile
	if (pPlot->getImprovementType() != NO_IMPROVEMENT && GC.getImprovementInfo(pPlot->getImprovementType()).getAirBombDefense() != -1)
	{
		const CvImprovementInfo& kImprovement = GC.getImprovementInfo(pPlot->getImprovementType());
		// WW2 build 30 (Tigran, 20 Dec): a Fort falls to one bomb in 20 (WW2_FORT_DESTROY_CHANCE) and leaves City Ruins,
		// a Radar Station to one in 10 (WW2_RADAR_DESTROY_CHANCE), whatever the bomb rate; one roll per bomb, no loop
		int iWW2Chance = getWW2AirBombDestroyChance(pPlot->getImprovementType());
		bool bWW2Hit;
		if (iWW2Chance >= 0)
		{
			bWW2Hit = rollWW2Chance(iWW2Chance, "Air Bomb - Fort or Radar Station");
		}
		else
		{
			bWW2Hit = (GC.getGameINLINE().getSorenRandNum(airBombCurrRate(), "Air Bomb - Offense") >=
				GC.getGameINLINE().getSorenRandNum(kImprovement.getAirBombDefense(), "Air Bomb - Defense"));
		}
		// build 37: a hit may kill a worker on the tile instead (20%); the improvement then stays
		if (bWW2Hit && killWW2WorkerByAirBomb(this, pPlot, kImprovement))
		{
			return;
		}
		if (bWW2Hit && iWW2Chance >= 0)
		{
			reportWW2ClaimImprovementBombed(pPlot, iWW2Chance);
			ww2LogImprovementLoss(this, pPlot, "air bomb"); // build 37 patches
			pPlot->setImprovementType((ImprovementTypes)(kImprovement.getImprovementPillage()));
		}
		else if (bWW2Hit)
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_DESTROYED_IMP", getWW2LogName().GetCString(), kImprovement.getTextKeyWide());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_PILLAGE", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			if (pPlot->isOwned())
			{
				szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_IMP_WAS_DESTROYED", kImprovement.getTextKeyWide(), getWW2LogName().GetCString(), GET_PLAYER(getOwnerINLINE()).getCivilizationAdjectiveKey());
				gDLL->getInterfaceIFace()->addMessage(pPlot->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_PILLAGED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			}
			ww2LogImprovementLoss(this, pPlot, "air bomb"); // build 37 patches
			pPlot->setImprovementType((ImprovementTypes)(kImprovement.getImprovementPillage()));
		}
		else
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_FAIL_DESTROY_IMP", getWW2LogName().GetCString(), kImprovement.getTextKeyWide());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
		return;
	}

	if (pPlot->getRouteType() == NO_ROUTE)
	{
		return;
	}

	static int iRailroad = -2;
	if (iRailroad == -2)
	{
		iRailroad = GC.getInfoTypeForString("ROUTE_RAILROAD");
	}
	int iChance = (pPlot->getRouteType() == iRailroad) ? getWW2Define("WW2_ROUTE_BOMB_RAILROAD_PERCENT", 81) : getWW2Define("WW2_ROUTE_BOMB_ROAD_PERCENT", 41);
	const CvRouteInfo& kRoute = GC.getRouteInfo(pPlot->getRouteType());
	bool bWW2RouteHit = rollWW2Chance(iChance, "Route bombing success chance");
	ww2LogRouteHit(this, pPlot, true, bWW2RouteHit);
	if (bWW2RouteHit)
	{
		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_DESTROYED_IMP", getWW2LogName().GetCString(), kRoute.getTextKeyWide());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGE", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		if (pPlot->isOwned())
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_IMP_WAS_DESTROYED", kRoute.getTextKeyWide(), getWW2LogName().GetCString(), getVisualCivAdjective(pPlot->getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pPlot->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
		pPlot->setRouteType(NO_ROUTE, true);
	}
	else
	{
		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_FAIL_DESTROY_IMP", getWW2LogName().GetCString(), kRoute.getTextKeyWide());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	}
}

// WW2 build 30: a bomb destroyed the Fort or Radar Station on pPlot (call before the improvement changes): a green
// line for the bomber's owner (build 33; was yellow), a yellow one for the tile's owner (or, on an unowned tile, the owner of a unit there), and a
// line in WW2_BombardKills.log. A Fort leaves City Ruins (its ImprovementPillage); units there lose its protection.
void CvUnit::reportWW2ClaimImprovementBombed(CvPlot* pPlot, int iChance)
{
	ImprovementTypes eImprovement = pPlot->getImprovementType();
	const CvImprovementInfo& kImprovement = GC.getImprovementInfo(eImprovement);
	bool bFort = (eImprovement == getWW2FortImprovement());
	ColorTypes eYellow = (ColorTypes)GC.getInfoTypeForString("COLOR_YELLOW");

	PlayerTypes eVictim = pPlot->getOwnerINLINE();
	if (eVictim == NO_PLAYER)
	{
		CvUnit* pHeadUnit = pPlot->getUnitByIndex(0);
		if (pHeadUnit != NULL)
		{
			eVictim = pHeadUnit->getOwnerINLINE();
		}
	}

	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_AIRBOMB_IMP_GONE_YOU", getWW2LogName().GetCString(), kImprovement.getTextKeyWide());
	if (bFort)
	{
		szBuffer += L" ";
		szBuffer += gDLL->getText("TXT_KEY_WW2_AIRBOMB_FORT_RUINS");
	}
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGE", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

	if (eVictim != NO_PLAYER && eVictim != getOwnerINLINE())
	{
		szBuffer = gDLL->getText("TXT_KEY_WW2_AIRBOMB_IMP_GONE_THEM", kImprovement.getTextKeyWide(), getWW2LogName().GetCString(), getVisualCivAdjective(GET_PLAYER(eVictim).getTeam()));
		if (bFort)
		{
			szBuffer += L" ";
			szBuffer += gDLL->getText("TXT_KEY_WW2_AIRBOMB_FORT_RUINS");
		}
		gDLL->getInterfaceIFace()->addMessage(eVictim, false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGED", MESSAGE_TYPE_INFO, getButton(), eYellow, pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
	}

	CvWString szAttacker = getName();
	CvWString szImprovement = kImprovement.getDescription();
	CvString szLine;
	szLine.Format("turn %d: air bomb by player %d %S from (%d,%d) destroyed the %S of player %d at (%d,%d), %d units there, chance %d%%%s\n",
		GC.getGameINLINE().getGameTurn(), (int)getOwnerINLINE(), szAttacker.GetCString(), getX_INLINE(), getY_INLINE(),
		szImprovement.GetCString(), (int)pPlot->getOwnerINLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE(), pPlot->getNumUnits(), iChance,
		bFort ? ", City Ruins left" : "");
	gDLL->logMsg("WW2_BombardKills.log", szLine);
}

bool CvUnit::canAirBomb2(const CvPlot* pPlot) const
{
	//if (!GC.isDCM_AIR_BOMBING())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
	{
		return false;
	}

	if (!GC.getUnitInfo(getUnitType()).getDCMAirBomb2())
	{
		return false;
	}
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	for (int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		if (GC.getTechInfo((TechTypes)iI).getDCMAirBombTech2())
		{
            if (!GET_TEAM(GET_PLAYER(getOwnerINLINE()).getTeam()).isHasTech((TechTypes)iI))
			{
				return false;
			}
		}
	}
	if (airBombBaseRate() == 0)
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
	return true;
}

bool CvUnit::canAirBomb2At(const CvPlot* pPlot, int iX, int iY) const
{
	if (isWW2SurpriseHeldFor(this, GC.getMapINLINE().plotINLINE(iX, iY))) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}
	CvCity* pCity;
	CvPlot* pTargetPlot;
	if (!canAirBomb2(pPlot))
	{
		return false;
	}
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}

	if (!pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	if (pTargetPlot->isOwned())
	{
		if (!atWar(pTargetPlot->getTeam(), getTeam()))
		{
			return false;
		}
	}
	pCity = pTargetPlot->getPlotCity();
	if (pCity == NULL)
	{
		return false;
	}
	if (pCity != NULL)
	{
		CLinkList<int> buildingList;
		buildingList.clear();

		for (int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			if (GC.getBuildingInfo((BuildingTypes)iI).getDCMAirbombMission() == 2 && pCity->getNumRealBuilding((BuildingTypes)iI) > 0)
			{
				buildingList.insertAtEnd(iI);
			}
		}
		if (buildingList.getLength() == 0)
		{
			return false;
		}
	}
	return true;
}

bool CvUnit::airBomb2(int iX, int iY)
{
	CvCity* pCity;
	CvPlot* pPlot;
	CvWString szBuffer;
	int build, iI;
	CLinkList<int> buildingList;

	if (!canAirBomb2At(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		return true;
	}

	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		buildingList.clear();
		for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			if (pCity->getNumRealBuilding((BuildingTypes)iI) > 0)
			{
				if (GC.getBuildingInfo((BuildingTypes)iI).getDCMAirbombMission() == 2)
				{
					buildingList.insertAtEnd(iI);
				}
			}
		}
		if (buildingList.getLength() > 0)
		{
			iI = GC.getGameINLINE().getSorenRandNum(buildingList.getLength(), "Airbomb building");
			build = buildingList.nodeNum(iI)->m_data;

			// WWII in the Pacific+ (Tigranes): the raid only destroys the building WW2_AIRBOMB2_CHANCE percent of the time
			// (DCM 2.6 always destroyed it, so its "failed" messages could never show).
			if (pCity->getNumRealBuilding((BuildingTypes)build) > 0 && rollWW2Chance(getWW2Define("WW2_AIRBOMB2_CHANCE", 50), "Airbomb civil building hit"))
			{
				pCity->setNumRealBuilding((BuildingTypes)build, 0);
		
				szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB2SUCCESS", GC.getBuildingInfo((BuildingTypes)build).getTextKeyWide(), pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_DESTROY", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
					
				szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB2SUCCESS", GC.getBuildingInfo((BuildingTypes)build).getTextKeyWide(), pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_DESTROY", MESSAGE_TYPE_INFO, GC.getBuildingInfo((BuildingTypes)build).getArtInfo()->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
			} 
			else 
			{
				szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB2FAIL", pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
					
				szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB2FAIL", pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
			}
			if(pCity->getPopulation() > 1)
			{
				if (rollWW2Chance(getWW2PopLossChance(this, pCity), "Airbomb population"))
				{
					pCity->changePopulation(-getWW2PopLossAmount(this, pCity));
					szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
					gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
					
					szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
					gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
				}
			}
		}
	}

	setReconPlot(pPlot);
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	
	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}

bool CvUnit::canAirBomb3(const CvPlot* pPlot) const
{
	//if (!GC.isDCM_AIR_BOMBING())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
	{
		return false;
	}
	if (!GC.getUnitInfo(getUnitType()).getDCMAirBomb3())
	{
		return false;
	}
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	// WWII in the Pacific+ (Tigranes): Strategic Airbomb merges DCM's Airbomb 2, 3 and 5 and is open to every level
	// bomber from the start, so the DCM tech gate (bDCMAirBombTech1, Strategic Bombing) no longer applies.
	if (airBombBaseRate() == 0)
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
	return true;
}

// WWII in the Pacific+: any visible enemy city in range is a target (DCM 2.6 needed a factory in the city).
bool CvUnit::canAirBomb3At(const CvPlot* pPlot, int iX, int iY) const
{
	if (isWW2SurpriseHeldFor(this, GC.getMapINLINE().plotINLINE(iX, iY))) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}
	CvPlot* pTargetPlot;
	if (!canAirBomb3(pPlot))
	{
		return false;
	}
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}
	if (!pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	if (pTargetPlot->isOwned())
	{
		if (!atWar(pTargetPlot->getTeam(), getTeam()))
		{
			return false;
		}
	}
	if (pTargetPlot->getPlotCity() == NULL)
	{
		return false;
	}
	return true;
}

// Picks a random building in pCity whose iDCMAirbombMission equals iMission, or NO_BUILDING.
static BuildingTypes pickWW2BombableBuilding(const CvCity* pCity, int iMission)
{
	CLinkList<int> buildingList;
	for (int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (pCity->getNumRealBuilding((BuildingTypes)iI) > 0 && GC.getBuildingInfo((BuildingTypes)iI).getDCMAirbombMission() == iMission)
		{
			buildingList.insertAtEnd(iI);
		}
	}
	if (buildingList.getLength() == 0)
	{
		return NO_BUILDING;
	}
	return (BuildingTypes)buildingList.nodeNum(GC.getGameINLINE().getSorenRandNum(buildingList.getLength(), "Airbomb building"))->m_data;
}

// WWII in the Pacific+ (Tigranes): Strategic Airbomb. One weighted roll per raid replaces DCM's three city missions:
// WW2_CITYBOMB_FACTORY_CHANCE (30) destroys a factory-type building (iDCMAirbombMission 3), WW2_CITYBOMB_BUILDING_CHANCE
// (20) another bombable building (iDCMAirbombMission 2), WW2_CITYBOMB_PRODUCTION_CHANCE (35) destroys
// WW2_AIRBOMB5_PRODUCTION_LOSS percent of the hammers in the current build; the rest (15) miss. If the rolled target is
// missing the bombs fall on the next one down the list (factory -> building -> production).
bool CvUnit::airBomb3(int iX, int iY)
{
	CvCity* pCity;
	CvPlot* pPlot;
	CvWString szBuffer;

	if (!canAirBomb3At(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	logWW2DoolittleRun(this, pPlot);
	if (interceptTest(pPlot))
	{
		doWW2DoolittleIntercepted(this, pPlot); // build 31: four intercepted B-25s are a failed raid
		return true;
	}
	doWW2DoolittleStrike(this, pPlot); // build 30: a Doolittle B-25 over Tokyo or Osaka wins the raid, whatever the roll
	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		int iFactory = std::max(0, getWW2Define("WW2_CITYBOMB_FACTORY_CHANCE", 30));
		int iBuilding = std::max(0, getWW2Define("WW2_CITYBOMB_BUILDING_CHANCE", 20));
		int iProduction = std::max(0, getWW2Define("WW2_CITYBOMB_PRODUCTION_CHANCE", 35));
		int iRoll = GC.getGameINLINE().getSorenRandNum(100, "Strategic airbomb");
		int iStage = 3; // 0 factory, 1 building, 2 production, 3 miss
		if (iRoll < iFactory)
		{
			iStage = 0;
		}
		else if (iRoll < iFactory + iBuilding)
		{
			iStage = 1;
		}
		else if (iRoll < iFactory + iBuilding + iProduction)
		{
			iStage = 2;
		}

		bool bDone = false;
		BuildingTypes eBuilding = NO_BUILDING;
		if (iStage == 0)
		{
			eBuilding = pickWW2BombableBuilding(pCity, 3);
			if (eBuilding == NO_BUILDING)
			{
				iStage = 1;
			}
		}
		if (iStage == 1)
		{
			eBuilding = pickWW2BombableBuilding(pCity, 2);
			if (eBuilding == NO_BUILDING)
			{
				iStage = 2;
			}
		}
		if (eBuilding != NO_BUILDING)
		{
			pCity->setNumRealBuilding(eBuilding, 0);
			bDone = true;

			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB2SUCCESS", GC.getBuildingInfo(eBuilding).getTextKeyWide(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB2SUCCESS", GC.getBuildingInfo(eBuilding).getTextKeyWide(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, GC.getBuildingInfo(eBuilding).getArtInfo()->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
		}
		else if (iStage == 2 && pCity->getProduction() > 0)
		{
			int iLossPercent = range(getWW2Define("WW2_AIRBOMB5_PRODUCTION_LOSS", 25), 0, 100);
			pCity->setProduction((pCity->getProduction() * (100 - iLossPercent)) / 100);
			bDone = true;

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB5SUCCESS", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB5SUCCESS", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
		}
		if (!bDone)
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_CITYBOMB_MISS", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_CITYBOMB_MISS", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
		}

		if (pCity->getPopulation() > 1)
		{
			if (rollWW2Chance(getWW2PopLossChance(this, pCity), "Airbomb population"))
			{
				pCity->changePopulation(-getWW2PopLossAmount(this, pCity));
				szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

				szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
			}
		}
	}
	setReconPlot(pPlot);
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}

bool CvUnit::canAirBomb4(const CvPlot* pPlot) const
{
	//if (!GC.isDCM_AIR_BOMBING())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
	{
		return false;
	}
	if (!GC.getUnitInfo(getUnitType()).getDCMAirBomb4())
	{
		return false;
	}
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	if (airBombBaseRate() == 0)
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
	return true;
}


bool CvUnit::canAirBomb4At(const CvPlot* pPlot, int iX, int iY) const
{
	if (isWW2SurpriseHeldFor(this, GC.getMapINLINE().plotINLINE(iX, iY))) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}
	CvCity* pCity;
	CvPlot* pTargetPlot;
	CvUnit* pLoopUnit;
	int iI, iLoop;
	if (!canAirBomb4(pPlot))
	{
		return false;
	}
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}
	// WWII in the Pacific+ (Tigranes): the target port must be visible, i.e. scouted first. DCM 2.6 tested the
	// plane's own plot here, so planes could raid ports they could not see (Gaius Octavius fixed this in Beta 2).
	if (!pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	if (pTargetPlot->isOwned())
	{
		if (!atWar(pTargetPlot->getTeam(), getTeam()))
		{
			return false;
		}
	}
	pCity = pTargetPlot->getPlotCity();
	if (pCity != NULL)
	{
		for (iI = 0; iI < MAX_PLAYERS; ++iI)
		{
			if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
			{
				for(pLoopUnit = GET_PLAYER((PlayerTypes)iI).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iI).nextUnit(&iLoop))
				{
					if (pLoopUnit->plot() == pTargetPlot)
					{
						if (pLoopUnit->getDomainType() == DOMAIN_SEA && !pLoopUnit->isDead())
						{
							return true;
						}
					}
				}
			}
		}
	}
	if (pTargetPlot->getImprovementType() != NO_IMPROVEMENT)
	{
		if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).isActsAsCity() && pCity == NULL)
		{
			for (iI = 0; iI < MAX_PLAYERS; ++iI)
			{
				if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
				{
					for(pLoopUnit = GET_PLAYER((PlayerTypes)iI).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iI).nextUnit(&iLoop))
					{
						if (pLoopUnit->plot() == pTargetPlot)
						{
							if (pLoopUnit->getDomainType() == DOMAIN_SEA && !pLoopUnit->isDead())
							{
								return true;
							}
						}
					}
				}
			}
		}
	}
	return false;
}

bool CvUnit::airBomb4(int iX, int iY)
{
	CvCity* pCity;
	CvUnit* pUnit;
	CvPlot* pPlot;
	CvWString szBuffer;
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	int iDamage, iCount;
	int iUnitDamage;

	if (!canAirBomb4At(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		logWW2AirRaid(this, pPlot, "port", "intercepted", NULL, 0); // build 23
		return true;
	}

	pCity = pPlot->getPlotCity();

/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes): Port Airbomb                                               */
/* Picks one enemy ship on the target plot at random. Damage follows the same rule as an air  */
/* strike at sea (ships can be damaged to 100%). Then a roll sinks the ship                    */
/* outright (one-shot, any ship, damaged or not): WW2_PORT_ONE_SHOT_CHANCE (10%), or           */
/* WW2_PORT_ONE_SHOT_SURPRISE_CHANCE (20%) with Surprise (2011 DLL: 20/40%). A sunk ship gives */
/* the plane the kill and XP.                                                                  */
/* Also fixes two DCM 2.6 faults: the "no ship" branch read a null unit (crash), and the       */
/* messages passed their names in an order that did not match the mod's text.                 */
/************************************************************************************************/
	// A ship sunk earlier in the same stack attack stays on the plot until the mission ends (delayed death),
	// so dead ships are skipped below, or one could be picked and "sunk" again.
	iCount = 0;
	pUnit = NULL;
	pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit->getDomainType() == DOMAIN_SEA && isEnemy(pLoopUnit->getTeam()) && !pLoopUnit->isDead())
		{
			// Balance (Tigranes): pilots go for the biggest ships. Each ship's chance to be picked is
			// proportional to its strength (battleship 52, cruiser 40, destroyer 30, transport 16), unless
			// See getWW2PortTargetWeight: WW2_PORT_TARGET_BY_SIZE 0 = equal chance (DCM 2.6), 1 = strength, 2 = strength squared.
			iCount += getWW2PortTargetWeight(pLoopUnit);
		}
	}
	if (iCount > 0)
	{
		iCount = GC.getGameINLINE().getSorenRandNum(iCount, "Choose ship");
		pUnitNode = pPlot->headUnitNode();
		while (pUnitNode != NULL)
		{
			pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);
			if (pLoopUnit->getDomainType() == DOMAIN_SEA && isEnemy(pLoopUnit->getTeam()) && !pLoopUnit->isDead())
			{
				pUnit = pLoopUnit;
				iCount -= getWW2PortTargetWeight(pLoopUnit);
				if (iCount < 0)
				{
					break;
				}
			}
		}
	}

	if (pUnit != NULL)
	{
		// Same damage rule as an air strike at sea (Tigranes): normal air strike damage, and (build 35) every plane
		// can damage the ship all the way to 100%. DCM 2.6 dealt 2 to 4 times the damage but stopped at the plane's
		// limit, so ships in port never fell below 50%.
		bool bMissed = false;
		iDamage = rollWW2ShipDamage(airCombatDamage(pUnit), bMissed);
		int iPortAirLimit = pUnit->maxHitPoints(); // build 35 (Tigran): any plane can sink a ship in port (no air combat limit)
		iUnitDamage = std::max(pUnit->getDamage(), std::min((pUnit->getDamage() + iDamage), iPortAirLimit));

		int iSinkChance = hasWW2Surprise(this) ? getWW2Define("WW2_PORT_ONE_SHOT_SURPRISE_CHANCE", 20) : getWW2Define("WW2_PORT_ONE_SHOT_CHANCE", 10);
		bool bPortCritical = false; // build 35: the message says "Critical hit!"
		// Build 11 (Tigranes): fighters strafe ships in port but never sink one with a lucky hit.
		if (!bMissed && !isWW2Fighter(this) && rollWW2Chance(iSinkChance, "Port airbomb sink"))
		{
			iUnitDamage = pUnit->maxHitPoints();
			bPortCritical = true;
		}

		if (iUnitDamage >= pUnit->maxHitPoints())
		{
			// build 35: who sank it, and "Critical hit!" for the one-shot, as for an air strike at sea
			szBuffer = gDLL->getText(bPortCritical ? "TXT_KEY_WW2_LUCKY_HIT_ENEMY" : "TXT_KEY_WW2_AIRSTRIKE_SINK_ENEMY", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString(), getWW2SinkVerb(pUnit).GetCString());
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText(bPortCritical ? "TXT_KEY_WW2_LUCKY_HIT_YOU" : "TXT_KEY_WW2_AIRSTRIKE_SINK_YOU", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString(), getWW2SinkVerb(pUnit).GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			logWW2AirRaid(this, pPlot, "port", "", pUnit, iUnitDamage); // build 23
			pUnit->setDamage(iUnitDamage, getOwnerINLINE());
			giveWW2SinkExperience(this, pPlot);
		}
		else
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ARE_ATTACKED_BY_AIR", pUnit->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(((iUnitDamage - pUnit->getDamage()) * 100) / pUnit->maxHitPoints()));
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ATTACK_BY_AIR", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString(), -(((iUnitDamage - pUnit->getDamage()) * 100) / pUnit->maxHitPoints()));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACKED", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			logWW2AirRaid(this, pPlot, "port", "", pUnit, iUnitDamage); // build 23
			pUnit->setDamage(iUnitDamage, getOwnerINLINE());
		}
	}
	else if (pCity != NULL)
	{
		logWW2AirRaid(this, pPlot, "port", "no target", NULL, 0); // build 23
		// No ship left to hit (it sailed away or sank before the bombs fell).
		szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB4FAIL", pCity->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

		szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB4FAIL", pCity->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
	}

	// Stray bombs: a port raid on a city can kill civilians, whether or not a ship was hit.
	if (pCity != NULL && pCity->getPopulation() > 1)
	{
		if (rollWW2Chance(getWW2PopLossChance(this, pCity), "Airbomb population"))
		{
			pCity->changePopulation(-getWW2PopLossAmount(this, pCity));
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
	}
/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes): Port Airbomb                            END                 */
/************************************************************************************************/

	setReconPlot(pPlot);
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}
/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 14): Aerial Mining                                     */
/* Lay Mines: an air mission, after the Aerial Mining tech, by heavy bombers (5 mines), bombers */
/* (3) and torpedo bombers (2), on one Coast tile in range. Each mine is a dud with              */
/* WW2_MINE_DUD_CHANCE (20%). A tile holds at most 5 mines, and only the team that laid them can */
/* add more. Interceptors can stop the mission, as with bombing.                                */
/* Build 30: an empty Transport or Hilfskreuzer (not the Liberty Ship) lays 1 mine on its own   */
/* Coast tile, from the start, with the same dud chance; it is not intercepted and it ends the  */
/* ship's turn.                                                                                  */
/* Sweep Mines: a destroyer on a tile mined by another team removes 1 mine (2 once its team has */
/* Aerial Mining; before build 30 the 2 came from a Minesweeping promotion) and ends its turn.  */
/************************************************************************************************/
static TerrainTypes getWW2CoastTerrain()
{
	static TerrainTypes eCoast = NO_TERRAIN;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eCoast = (TerrainTypes)GC.getInfoTypeForString("TERRAIN_COAST", true);
		bLookedUp = true;
	}
	return eCoast;
}

// Build 35 (Tigran, 27 Dec 2026: "it bothers me that our current mine design allows for unlimited mine laying with no
// limits or price to pay except Transports ending their turn. Lets automatically reduce health by 10% (which signifies
// supply among other things) for mine laying planes or vessels across the board"): every mission that lays mines costs
// the plane or ship WW2_MINE_LAY_HEALTH_COST percent of its full health (10), and a unit needs more health than that to
// lay, so laying never kills it. An intercepted plane pays in combat instead. O(1).
int CvUnit::getWW2MineLayHealthCost() const
{
	int iPercent = std::max(0, std::min(100, getWW2Define("WW2_MINE_LAY_HEALTH_COST", 10)));
	return (maxHitPoints() * iPercent) / 100;
}

bool CvUnit::canWW2LayMines(const CvPlot* pPlot) const
{
	if (currHitPoints() <= getWW2MineLayHealthCost())
	{
		return false;
	}
	if (getDomainType() == DOMAIN_SEA)
	{
		// build 30: no tech needed; nothing aboard (a Hilfskreuzer with a civilian cannot lay)
		return (isWW2NavalMineLayer(getUnitType()) && !hasCargo() && canMove());
	}
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	if (getWW2MinesPerMission(getUnitType()) <= 0)
	{
		return false;
	}
	TechTypes eTech = getWW2AerialMiningTech();
	if (eTech == NO_TECH || !GET_TEAM(getTeam()).isHasTech(eTech))
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
	return true;
}

bool CvUnit::canWW2LayMinesAt(const CvPlot* pPlot, int iX, int iY) const
{
	if (!canWW2LayMines(pPlot))
	{
		return false;
	}
	CvPlot* pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (pTargetPlot == NULL)
	{
		return false;
	}
	// Planes reach any tile in range; a ship mines only the tile it is on (build 30)
	int iRange = (getDomainType() == DOMAIN_SEA) ? 0 : airRange();
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > iRange)
	{
		return false;
	}
	if (pTargetPlot->getTerrainType() != getWW2CoastTerrain() || pTargetPlot->isCity())
	{
		return false;
	}
	if (!pTargetPlot->isRevealed(getTeam(), false))
	{
		return false;
	}
	// Not in the waters of a team we are at peace with (our own waters are fine)
	if (pTargetPlot->isOwned() && pTargetPlot->getTeam() != getTeam() && !atWar(pTargetPlot->getTeam(), getTeam()))
	{
		return false;
	}
	// One feature per tile: an empty tile, or our own minefield that is not yet full
	if (pTargetPlot->getFeatureType() != NO_FEATURE)
	{
		int iCount = getWW2MineCount(pTargetPlot);
		if (iCount <= 0 || iCount >= WW2_MAX_MINES || getWW2MineTeam(pTargetPlot) != getTeam())
		{
			return false;
		}
	}
	return true;
}

bool CvUnit::layWW2Mines(int iX, int iY)
{
	if (!canWW2LayMinesAt(plot(), iX, iY))
	{
		return false;
	}
	CvPlot* pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	bool bShip = (getDomainType() == DOMAIN_SEA);
	CvString szMineLog = getWW2MineLogHead("lay", this, pPlot);	// build 30: WW2_Mines.log
	if (!bShip)
	{
		recordWW2RadarContact(this, pPlot);
		if (interceptTest(pPlot))
		{
			logWW2Mines(szMineLog, CvString("by aircraft | intercepted"));
			return true;
		}
	}

	int iDropped = getWW2MinesPerMission(getUnitType());
	int iDudChance = getWW2Define("WW2_MINE_DUD_CHANCE", 20);
	int iArmed = 0;
	for (int iI = 0; iI < iDropped; iI++)
	{
		if (!rollWW2Chance(iDudChance, "Mine dud"))
		{
			iArmed++;
		}
	}
	int iOldCount = getWW2MineCount(pPlot);
	int iNewCount = std::min(WW2_MAX_MINES, iOldCount + iArmed);
	if (iNewCount > iOldCount)
	{
		setWW2Mines(pPlot, iNewCount, getTeam());
	}
	{
		CvString szDetail;
		szDetail.Format("by %s | dropped %d armed %d | mines %d -> %d", bShip ? "ship" : "aircraft", iDropped, iArmed, iOldCount, iNewCount);
		logWW2Mines(szMineLog, szDetail);
		if (isWW2Raider(this)) // build 30: WW2_Raiders.log
		{
			logWW2Raider(this, CvString::format("laid mines in the waters of player %d: dropped %d armed %d, tile now %d", (int)pPlot->getOwnerINLINE(), iDropped, iArmed, iNewCount).GetCString());
		}
	}

	// Build 33 (Tigran, 25 Dec 2026: "Your Komet laid 0 of 1 mine; the minefield now holds 0"): the mines were duds, so say so, in yellow
	CvWString szBuffer = (iArmed > 0) ? gDLL->getText("TXT_KEY_WW2_MINES_LAID", getWW2LogName().GetCString(), iArmed, iDropped, iNewCount)
		: gDLL->getText("TXT_KEY_WW2_MINES_ALL_DUDS", getWW2LogName().GetCString(), iDropped, iNewCount);
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString((iArmed > 0) ? "COLOR_GREEN" : "COLOR_YELLOW"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
	if (pPlot->isOwned() && pPlot->getTeam() != getTeam() && iNewCount > iOldCount)
	{
		for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
		{
			if (GET_PLAYER((PlayerTypes)iPlayer).isAlive() && GET_PLAYER((PlayerTypes)iPlayer).getTeam() == pPlot->getTeam())
			{
				szBuffer = gDLL->getText("TXT_KEY_WW2_MINES_LAID_ENEMY");
				gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iPlayer, false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			}
		}
	}

	// build 35: the mission's price in supply and wear, 10% of full health, for planes and ships alike
	{
		int iCost = getWW2MineLayHealthCost();
		if (iCost > 0)
		{
			changeDamage(std::min(iCost, std::max(0, currHitPoints() - 1)), NO_PLAYER);
			logWW2Mines(getWW2MineLogHead("cost", this, plot()), CvString::format("health cost %d | health now %d of %d", iCost, currHitPoints(), maxHitPoints()));
		}
	}

	if (bShip)
	{
		finishMoves(); // build 30: one mine a turn
		return true;
	}

	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}

bool CvUnit::canWW2SweepMines(const CvPlot* pPlot, bool bTestVisible) const
{
	if (getDomainType() != DOMAIN_SEA || !isWW2MineSweeper(getUnitType()))
	{
		return false;
	}
	if (pPlot == NULL || getWW2MineCount(pPlot) <= 0)
	{
		return false;
	}
	// Shown only for mines laid by someone else; our own team's mines stay
	if (getWW2MineTeam(pPlot) == getTeam())
	{
		return false;
	}
	if (!bTestVisible && !canMove())
	{
		return false;
	}
	return true;
}

bool CvUnit::sweepWW2Mines()
{
	CvPlot* pPlot = plot();
	if (!canWW2SweepMines(pPlot, false))
	{
		return false;
	}
	// build 30: 1 mine from the start, 2 once the team has Aerial Mining (no more Minesweeping promotion)
	int iSwept = 1;
	TechTypes eTech = getWW2AerialMiningTech();
	if (eTech != NO_TECH && GET_TEAM(getTeam()).isHasTech(eTech))
	{
		iSwept = 2;
	}
	TeamTypes eLayer = getWW2MineTeam(pPlot);
	int iOldCount = getWW2MineCount(pPlot);
	int iNewCount = std::max(0, iOldCount - iSwept);
	setWW2Mines(pPlot, iNewCount, eLayer);
	{
		CvString szDetail;	// build 30: WW2_Mines.log
		szDetail.Format("removed %d | mines %d -> %d | laid by %s", iOldCount - iNewCount, iOldCount, iNewCount, getWW2MineLogTeam(eLayer).GetCString());
		logWW2Mines(getWW2MineLogHead("sweep", this, pPlot), szDetail);
	}

	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_MINES_SWEPT", getWW2LogName().GetCString(), iOldCount - iNewCount, iNewCount);
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

	finishMoves();
	return true;
}

/* WWII in the Pacific+ (Tigranes, build 15): Encourage Emigration. A Great Prophet is used up to spread */
/* its owner's manpower (the renamed religions) to the nearest cities of its team that lack it, at most  */
/* WW2_EMIGRATION_CITIES (4). Cost: one pass over the team's cities, only when a Great Prophet is         */
/* selected or the AI moves one.                                                                       */
/* Build 33 (Tigran, 25 Dec 2026: "Rather than add manpower, Great Leaders of France, Thailand, Tibet remove 1   */
/* manpower from 4 nearby cities"): France and Thailand take one manpower away from each of the 4 nearest     */
/* cities they own (build 36; before, cities of their enemies). Tibet is barbarian in this mod, so it has none. */
static ReligionTypes ww2CivManpower(int eCiv)
{
	// civilization -> manpower; looked up once (XML types never change during a session)
	static const char* aszMap[][2] = {
		{"CIVILIZATION_JAPAN", "RELIGION_JUDAISM"},				// Japanese Manpower
		{"CIVILIZATION_AMERICA", "RELIGION_CHRISTIANITY"},		// American Manpower
		{"CIVILIZATION_ENGLAND", "RELIGION_ISLAM"},				// British Manpower (never ANZAC)
		{"CIVILIZATION_CHINA", "RELIGION_HINDUISM"},				// Chinese Manpower
		{"CIVILIZATION_COMMUNIST_CHINA", "RELIGION_HINDUISM"},
		{"CIVILIZATION_RUSSIA", "RELIGION_BUDDHISM"},			// Soviet Manpower
		{"CIVILIZATION_INDIA", "RELIGION_TAOISM"},				// Indian Manpower
		{"CIVILIZATION_NETHERLANDS", "RELIGION_TAOISM"}			// Indonesia: Indian influence
		// not France (Tigran, 24 Dec 2026) nor Thailand (25 Dec 2026): they take manpower away from their own cities instead
	};
	static const int iNumMap = (int)(sizeof(aszMap) / sizeof(aszMap[0]));
	static int aiCiv[iNumMap];
	static int aiReligion[iNumMap];
	static bool bInit = false;
	if (!bInit)
	{
		if (GC.getNumReligionInfos() == 0 || GC.getNumCivilizationInfos() == 0)
		{
			return NO_RELIGION;
		}
		for (int iM = 0; iM < iNumMap; iM++)
		{
			aiCiv[iM] = GC.getInfoTypeForString(aszMap[iM][0], true);
			aiReligion[iM] = GC.getInfoTypeForString(aszMap[iM][1], true);
		}
		bInit = true;
	}
	for (int iM = 0; iM < iNumMap; iM++)
	{
		if (aiCiv[iM] == eCiv && eCiv != NO_CIVILIZATION)
		{
			return (ReligionTypes)aiReligion[iM];
		}
	}
	return NO_RELIGION;
}

ReligionTypes CvUnit::getWW2EmigrationReligion() const
{
	return ww2CivManpower(GET_PLAYER(getOwnerINLINE()).getCivilizationType());
}

bool CvUnit::isWW2EmigrationRemover() const
{
	static int iFrance = -2;
	static int iThailand = -2;
	if (iFrance == -2)
	{
		if (GC.getNumCivilizationInfos() == 0)
		{
			return false;
		}
		iFrance = GC.getInfoTypeForString("CIVILIZATION_FRANCE_VICHY", true);
		iThailand = GC.getInfoTypeForString("CIVILIZATION_KHMER", true);
	}
	int eCiv = GET_PLAYER(getOwnerINLINE()).getCivilizationType();
	return (eCiv != NO_CIVILIZATION && (eCiv == iFrance || eCiv == iThailand));
}

// The manpower this Great Leader would add to (or, for France and Thailand, take from) the city; NO_RELIGION if none.
// Taken away: only from a city this player owns itself (build 36; Tigran, 28 Dec 2026: "they can only remove religions from
// the cities they own"), never an enemy's, an ally's or a vassal's. France and Thailand have no manpower of their own, so any
// manpower there is foreign: the first one found goes, one per city and use; never in its founding (holy) city.
ReligionTypes CvUnit::getWW2EmigrationTarget(const CvCity* pCity) const
{
	if (!isWW2EmigrationRemover())
	{
		ReligionTypes eReligion = getWW2EmigrationReligion();
		return ((eReligion != NO_RELIGION && !pCity->isHasReligion(eReligion)) ? eReligion : NO_RELIGION);
	}
	if (pCity->getOwnerINLINE() != getOwnerINLINE())
	{
		return NO_RELIGION;
	}
	for (int iR = 0; iR < GC.getNumReligionInfos(); iR++)
	{
		if (pCity->isHasReligion((ReligionTypes)iR) && !pCity->isHolyCity((ReligionTypes)iR))
		{
			return (ReligionTypes)iR;
		}
	}
	return NO_RELIGION;
}

int CvUnit::findWW2EmigrationCities(const CvPlot* pPlot, CvCity** apCities) const
{
	bool bRemove = isWW2EmigrationRemover();
	if (pPlot == NULL || (!bRemove && getWW2EmigrationReligion() == NO_RELIGION))
	{
		return 0;
	}
	int iMax = range(GC.getDefineINT("WW2_EMIGRATION_CITIES"), 1, 8);
	int aiDist[8];
	int iFound = 0;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iP);
		if (!kPlayer.isAlive() || (bRemove ? (iP != getOwnerINLINE()) : (kPlayer.getTeam() != getTeam())))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (getWW2EmigrationTarget(pLoopCity) == NO_RELIGION)
			{
				continue;
			}
			int iDist = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
			// keep the nearest iMax, sorted
			int iPos = iFound;
			while (iPos > 0 && aiDist[iPos - 1] > iDist)
			{
				iPos--;
			}
			if (iPos >= iMax)
			{
				continue;
			}
			int iLast = std::min(iFound, iMax - 1);
			for (int iK = iLast; iK > iPos; iK--)
			{
				aiDist[iK] = aiDist[iK - 1];
				if (apCities != NULL)
				{
					apCities[iK] = apCities[iK - 1];
				}
			}
			aiDist[iPos] = iDist;
			if (apCities != NULL)
			{
				apCities[iPos] = pLoopCity;
			}
			if (iFound < iMax)
			{
				iFound++;
			}
		}
	}
	return iFound;
}

bool CvUnit::canWW2EncourageEmigration(const CvPlot* pPlot, bool bTestVisible) const
{
	static int iProphetClass = -2;
	if (iProphetClass == -2)
	{
		if (GC.getNumUnitClassInfos() == 0)
		{
			return false;
		}
		iProphetClass = GC.getInfoTypeForString("UNITCLASS_PROPHET", true);
	}
	if (iProphetClass < 0 || getUnitClassType() != (UnitClassTypes)iProphetClass)
	{
		return false;
	}
	// build 34 (Tigran, 26 Dec 2026: "if none is eligible encourage emigration button is grayed out"): every Great Leader
	// with something to spread or take away shows the button; it can be pressed only while a city qualifies.
	if (bTestVisible)
	{
		return (isWW2EmigrationRemover() || getWW2EmigrationReligion() != NO_RELIGION);
	}
	if (!canMove())
	{
		return false;
	}
	return findWW2EmigrationCities(pPlot, NULL) > 0;
}

bool CvUnit::encourageWW2Emigration()
{
	if (!canWW2EncourageEmigration(plot(), false))
	{
		return false;
	}
	CvCity* apCities[8];
	int iFound = findWW2EmigrationCities(plot(), apCities);
	bool bRemove = isWW2EmigrationRemover();
	ReligionTypes eReligion = NO_RELIGION;
	CvWString szCities;
	for (int iI = 0; iI < iFound; iI++)
	{
		CvCity* pCity = apCities[iI];
		eReligion = getWW2EmigrationTarget(pCity);
		if (eReligion == NO_RELIGION)
		{
			continue;
		}
		pCity->setHasReligion(eReligion, !bRemove, true, true);
		if (bRemove)
		{
			szCities.append((iI > 0) ? L", " : L"");
			szCities.append(pCity->getName());
		}
	}
	if (eReligion == NO_RELIGION)
	{
		return false;
	}
	CvWString szBuffer = bRemove ? gDLL->getText("TXT_KEY_WW2_EMIGRATION_REMOVED", getWW2LogName().GetCString(), szCities.GetCString())
		: gDLL->getText("TXT_KEY_WW2_EMIGRATION_DONE", getWW2LogName().GetCString(), GC.getReligionInfo(eReligion).getTextKeyWide(), iFound);
	// build 29 (Tigran: who will Encourage Emigration): one line per use in WW2_Emigration.log
	{
		CvWString szWW2Unit = getName();
		CvWString szWW2Manpower = GC.getReligionInfo(eReligion).getDescription();
		CvString szWW2Line;
		szWW2Line.Format("turn %d player %d %s %s %S at (%d,%d) manpower %S cities %d\n",
			GC.getGameINLINE().getGameTurn(), (int)getOwnerINLINE(), isHuman() ? "human" : "AI", bRemove ? "removal" : "emigration", szWW2Unit.GetCString(),
			getX_INLINE(), getY_INLINE(), szWW2Manpower.GetCString(), iFound);
		gDLL->logMsg("WW2_Emigration.log", szWW2Line);
	}
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_GOODY_SETTLER", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE(), true, true);
	kill(true);
	return true;
}

bool CvUnit::canAirBomb5(const CvPlot* pPlot) const
{
	//if (!GC.isDCM_AIR_BOMBING())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
	{
		return false;
	}
	if (!GC.getUnitInfo(getUnitType()).getDCMAirBomb5())
	{
		return false;
	}
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	if (airBombBaseRate() == 0)
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
	return true;
}
bool CvUnit::canAirBomb5At(const CvPlot* pPlot, int iX, int iY) const
{
	if (isWW2SurpriseHeldFor(this, GC.getMapINLINE().plotINLINE(iX, iY))) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}
	CvCity* pCity;
	CvPlot* pTargetPlot;
	if (!canAirBomb5(pPlot))
	{
		return false;
	}
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}
	if (!pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	if (pTargetPlot->isOwned())
	{
		if (!atWar(pTargetPlot->getTeam(), getTeam()))
		{
			return false;
		}
	}
	pCity = pTargetPlot->getPlotCity();
	if (pCity == NULL)
	{
		return false;
	}
	if (!(pCity->getProduction() > 0))
	{
		return false;
	}
	return true;
}
bool CvUnit::airBomb5(int iX, int iY)
{
	CvCity* pCity;
	CvPlot* pPlot;
	CvWString szBuffer;

	if (!canAirBomb5At(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		return true;
	}
	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		// WWII in the Pacific+ (Tigranes): a hit (WW2_AIRBOMB5_CHANCE, 50%) destroys WW2_AIRBOMB5_PRODUCTION_LOSS
		// percent (25%) of the hammers stored in the target city's current build: Gaius Octavius's 2011 DLL also left
		// three quarters. DCM 2.6 halved it. This only ever changes the one target city (CvCity::setProduction works
		// on that city's own build queue). The 2011 DLL's version could block building civ-wide; cause unknown.
		if (rollWW2Chance(getWW2Define("WW2_AIRBOMB5_CHANCE", 50), "Airbomb"))
		{
			int iLossPercent = range(getWW2Define("WW2_AIRBOMB5_PRODUCTION_LOSS", 25), 0, 100);
			pCity->setProduction((pCity->getProduction() * (100 - iLossPercent)) / 100);
				
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB5SUCCESS", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
				
			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB5SUCCESS", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
				
		} 
		else 
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB5FAIL", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
				
			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB5FAIL", pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
		}
		if(pCity->getPopulation() > 1)
		{
			if (rollWW2Chance(getWW2PopLossChance(this, pCity), "Airbomb population"))
			{
				pCity->changePopulation(-getWW2PopLossAmount(this, pCity));
						
				szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
						
				szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
				gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
			}
		}
	}

	setReconPlot(pPlot);
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}
//DCM Hangar Airbomb START//
// WWII in the Pacific+ (Tigranes): civilian-loss chance of a raid by this plane on pCity (Biohazard, Firebombing
// included), so the AI can prefer the targets where its red promotions count.
int CvUnit::getWW2CivilianLossChance(const CvCity* pCity) const
{
	return getWW2PopLossChance(this, pCity);
}

bool CvUnit::canAirBomb6(const CvPlot* pPlot) const
{
	//if (!GC.isDCM_AIR_BOMBING())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_AIR_BOMBING))
	{
		return false;
	}
	if (!GC.getUnitInfo(getUnitType()).getDCMAirBomb6())
	{
		return false;
	}
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	if (airBombBaseRate() == 0)
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
	return true;
}
bool CvUnit::canAirBomb6At(const CvPlot* pPlot, int iX, int iY) const
{
	if (isWW2SurpriseHeldFor(this, GC.getMapINLINE().plotINLINE(iX, iY))) // build 34: AI America keeps Magic's Surprise for carriers
	{
		return false;
	}
	CvCity* pCity;
	CvPlot* pTargetPlot;
	CvUnit* pLoopUnit;
	int iI, iLoop;
	if (!canAirBomb6(pPlot))
	{
		return false;
	}
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}
	if (!pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	if (pTargetPlot->isOwned())
	{
		if (!atWar(pTargetPlot->getTeam(), getTeam()))
		{
			return false;
		}
	}
	pCity = pTargetPlot->getPlotCity();
	if (pCity != NULL)
	{
		for (iI = 0; iI < MAX_PLAYERS; ++iI)
		{
			if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
			{
				for(pLoopUnit = GET_PLAYER((PlayerTypes)iI).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iI).nextUnit(&iLoop))
				{
					if (pLoopUnit->plot() == pTargetPlot)
					{
						if (pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
						{
							if (pLoopUnit->getDomainType() == DOMAIN_AIR)
							{
								return true;
							}
						}
					}
				}
			}
		}
	}
	if (pTargetPlot->getImprovementType() != NO_IMPROVEMENT)
	{
		if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).isActsAsCity() && pCity == NULL)
		{
			for (iI = 0; iI < MAX_PLAYERS; ++iI)
			{
				if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
				{
					for(pLoopUnit = GET_PLAYER((PlayerTypes)iI).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iI).nextUnit(&iLoop))
					{
						if (pLoopUnit->plot() == pTargetPlot)
						{
							if (pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
							{
								if (pLoopUnit->getDomainType() == DOMAIN_AIR)
								{
									return true;
								}
							}
						}
					}
				}
			}
		}
	}
	return false;
}
bool CvUnit::airBomb6(int iX, int iY)
{
	CvCity* pCity;
	CvUnit* pUnit;
	CvPlot* pPlot;
	CvWString szBuffer;
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	int iDamage, iCount;
	int iUnitDamage;

	if (!canAirBomb6At(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	// WWII in the Pacific+ (Tigranes, build 13): a raid on a tile near an enemy Radar Station is noted there
	recordWW2RadarContact(this, pPlot);
	
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		logWW2AirRaid(this, pPlot, "hangar", "intercepted", NULL, 0); // build 23
		return true;
	}
	pCity = pPlot->getPlotCity();
	// WWII in the Pacific+ (Tigranes): pick an enemy plane on the ground that is still alive (BtS keeps a destroyed
	// unit on its plot until the mission ends), not one on intercept duty.
	iCount = 0;
	pUnit = NULL;
	pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit->getDomainType() == DOMAIN_AIR && isEnemy(pLoopUnit->getTeam()) && !pLoopUnit->isDead() && pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
		{
			iCount++;
		}
	}
	if (iCount > 0)
	{
		iCount = GC.getGameINLINE().getSorenRandNum(iCount, "Choose plane");
		pUnitNode = pPlot->headUnitNode();
		while (pUnitNode != NULL)
		{
			pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);
			if (pLoopUnit->getDomainType() == DOMAIN_AIR && isEnemy(pLoopUnit->getTeam()) && !pLoopUnit->isDead() && pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
			{
				if (iCount == 0)
				{
					pUnit = pLoopUnit;
					break;
				}
				iCount--;
			}
		}
	}

	if (pUnit != NULL)
	{
		// WWII in the Pacific+ (Tigranes, build 10): hangar raids were far too deadly. After flak and interception,
		// WW2_HANGAR_MISS_CHANCE (20%) of raids are duds. A hit strikes one random parked plane: it is destroyed with
		// WW2_HANGAR_KILL_CHANCE (40%) scaled by bomber strength / target strength and clamped to
		// WW2_HANGAR_KILL_MIN..WW2_HANGAR_KILL_MAX (20..60%); otherwise it loses WW2_HANGAR_DAMAGE_MIN..MAX (25..60%)
		// of its health but survives. About one plane destroyed per three raids.
		// Build 18: the raider's strength is its bomb rate x WW2_HANGAR_BOMB_FACTOR (3), not its air combat, so
		// bombers are the plane killers and strafing fighters (bomb rate 2) mostly damage. Target strength is
		// still its air combat. Zero vs P-36: 30% (was 60%); Val vs P-36: 60% (was 45%); Betty: 60% (the cap).
		iUnitDamage = pUnit->getDamage();
		if (!rollWW2Chance(getWW2Define("WW2_HANGAR_MISS_CHANCE", 20), "Hangar airbomb: miss"))
		{
			int iKillChance = 0;
			if (getWW2Define("WW2_HANGAR_CAN_DESTROY", 1) != 0)
			{
				int iOurStr = std::max(1, GC.getUnitInfo(getUnitType()).getBombRate() * getWW2Define("WW2_HANGAR_BOMB_FACTOR", 3));
				int iTheirStr = std::max(1, GC.getUnitInfo(pUnit->getUnitType()).getAirCombat());
				iKillChance = (getWW2Define("WW2_HANGAR_KILL_CHANCE", 40) * iOurStr) / iTheirStr;
				iKillChance = range(iKillChance, getWW2Define("WW2_HANGAR_KILL_MIN", 20), getWW2Define("WW2_HANGAR_KILL_MAX", 60));
			}
			if (rollWW2Chance(iKillChance, "Hangar airbomb: destroyed"))
			{
				iUnitDamage = pUnit->maxHitPoints();
			}
			else
			{
				int iMin = std::max(0, getWW2Define("WW2_HANGAR_DAMAGE_MIN", 25));
				int iMax = std::max(iMin, getWW2Define("WW2_HANGAR_DAMAGE_MAX", 60));
				iDamage = ((iMin + GC.getGameINLINE().getSorenRandNum(iMax - iMin + 1, "Hangar airbomb: damage")) * pUnit->maxHitPoints()) / 100;
				iUnitDamage = std::min(pUnit->getDamage() + iDamage, pUnit->maxHitPoints() - 1);
				iUnitDamage = std::max(iUnitDamage, pUnit->getDamage());
			}
		}

		if (iUnitDamage >= pUnit->maxHitPoints())
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMYSINK_AIRBOMB6SUCCESS", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOUSINK_AIRBOMB6SUCCESS", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			giveWW2SinkExperience(this, pPlot);
		}
		else if (iUnitDamage > pUnit->getDamage())
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ARE_ATTACKED_BY_AIR", pUnit->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(((iUnitDamage - pUnit->getDamage()) * 100) / pUnit->maxHitPoints()));
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ATTACK_BY_AIR", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString(), -(((iUnitDamage - pUnit->getDamage()) * 100) / pUnit->maxHitPoints()));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACKED", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
		else
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB6FAIL", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB6FAIL", getWW2LogName().GetCString(), pUnit->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
		logWW2AirRaid(this, pPlot, "hangar", "", pUnit, iUnitDamage); // build 23
		pUnit->setDamage(iUnitDamage, getOwnerINLINE());
	}
	else
	{
		logWW2AirRaid(this, pPlot, "hangar", "no target", NULL, 0); // build 23
	}

	if (pCity != NULL && pCity->getPopulation() > 1)
	{
		if (rollWW2Chance(getWW2PopLossChance(this, pCity), "Airbomb population"))
		{
			pCity->changePopulation(-getWW2PopLossAmount(this, pCity));
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_AIRBOMB_POP", getWW2LogName().GetCString(), pCity->getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
	}

	setReconPlot(pPlot);
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}
//DCM Hangar Airbomb END//
// Dale - AB: Bombing END
// Dale - RB: Field Bombard START
bool CvUnit::canRBombard(const CvPlot* pPlot) const
{
	//if (!GC.isDCM_RANGE_BOMBARD())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD))
	{
		return false;
	}

	if(getDCMBombRange() < 1)
	{
        return false;
	}

	if (getDomainType() == DOMAIN_AIR)
	{
		return false;
	}
	// RevolutionDCM - end
	if (bombardRate() <= 0)
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
	if (isCargo())
	{
		return false;
	}
	return true;
}

// Dale - Field Bombard: added for ranged bombarding.  Works similar to canAirBombAt()
// WWII in the Pacific+ (Tigranes, build 11): the one real target of a range bombard, if there is exactly
// one. A real target holds visible enemy units, or belongs to a player we are at war with (a city's
// defenses or an improvement). Returns NULL when there is none or more than one.
CvPlot* CvUnit::getSingleRangedBombardTarget() const
{
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD) || !canRBombard(plot()))
	{
		return NULL;
	}

	CvPlot* pFound = NULL;
	int iRange = getDCMBombRange();
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || pLoopPlot == plot() || !pLoopPlot->isVisible(getTeam(), false))
			{
				continue;
			}
			if (!canBombardAtRanged(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
			{
				continue;
			}
			bool bReal = (pLoopPlot->getNumVisibleEnemyDefenders(this) > 0);
			if (!bReal && pLoopPlot->isOwned() && atWar(pLoopPlot->getTeam(), getTeam()))
			{
				bReal = true;
			}
			if (bReal)
			{
				if (pFound != NULL)
				{
					return NULL;
				}
				pFound = pLoopPlot;
			}
		}
	}
	return pFound;
}

bool CvUnit::canBombardAtRanged(const CvPlot* pPlot, int iX, int iY) const
{
	CvCity* pCity;
	CvPlot* pTargetPlot;
	if (!canRBombard(pPlot))
	{
		return false;
	}

	if (iX < 0 || iY < 0)
	{
		return false;
	}
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	// WWII in the Pacific+ (Tigranes, build 12): never the tile the unit stands on. DCM let a ship or gun
	// bombard the improvement under its own feet (friendly fire), which looked absurd.
	if (pTargetPlot == NULL || pTargetPlot == pPlot)
	{
		return false;
	}

	// Dale - Field Bombard: check distance
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > getDCMBombRange())
	{
		return false;
	}
	if (!pPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	// Dale - Field Bombard: check war status with owner
	// WWII in the Pacific+ (Tigranes, build 11): shore bombardment. DCM refused any target on a tile owned by
	// someone we are not at war with, so artillery on the Malayan coast could not fire at HMS Prince of Wales
	// in neutral Siamese waters. Enemy units on a neutral tile are now fair targets; the neutral owner's city
	// and improvements are still off limits.
	if (pTargetPlot->isOwned())
	{
		if(pTargetPlot->getTeam() != getTeam())
		{
			if (!atWar(pTargetPlot->getTeam(), getTeam()))
			{
				if (pTargetPlot->isCity() || pTargetPlot->getNumVisibleEnemyDefenders(this) == 0)
				{
					return false;
				}
			}
		}
	}
	pCity = pTargetPlot->getPlotCity();
	// Dale - Field Bombard: check city
	if (pCity != NULL)
	{
		if (!(pCity->isBombardable(this)))
		{
			if(pTargetPlot->getNumVisibleEnemyDefenders(this) == 0)
			{
                return false;
			}
		}
	} 
	else 
	{
		// Dale - Field Bombard: check improvements
		if(pTargetPlot->getNumVisibleEnemyDefenders(this) == 0)
		{
			if (pTargetPlot->getImprovementType() == NO_IMPROVEMENT)
			{
				return false;
			}
			if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).isPermanent())
			{
				return false;
			}
			if (GC.getImprovementInfo(pTargetPlot->getImprovementType()).getAirBombDefense() == -1)
			{
				return false;
			}
		}
	}
	// WWII in the Pacific+ (Tigranes, build 34): no bombard that cannot do anything, even with every roll in its favour
	return isWW2RangedBombardOfUse(pTargetPlot);
}

// WWII in the Pacific+ (Tigranes, build 34; Tigran, 27 Dec 2026: "range bombard button must get grayed out and inactive if
// bombardement cannot possibly achieve anything even with 100% luck, meaning no further damage is possible in given
// situation"). True if a range bombard of this tile (bombardRanged) could change anything with every roll at its best:
// - a city whose defense can still be lowered (CvCity::isBombardable: above its Fortifications floor);
// - the defender it would hit (the same getBestDefender call) can take more damage: the best damage roll,
//   bombardRate - 1 scaled by the firing unit's health, under the same caps (capWW2BombardDamage: the 75% floor, the
//   Fukkaku floor, kills only when open to fire; ships have no floor);
// - its collateral damage could still hurt another unit there, under the same limits as collateralCombat;
// - with no defenders on a tile without a city: the improvement (canBombardAtRanged already checked that one stands).
// The AI uses canBombardAtRanged too, so it skips these bombards the same way. Cost: one getBestDefender and one pass
// over the tile's units, only for a tile that passed the checks above.
bool CvUnit::isWW2RangedBombardOfUse(const CvPlot* pTargetPlot) const
{
	// build 36 (bug): this asks about a bombardment, so it needs the usual best defender. Without this line getBestDefender
	// used the counter-battery rule for field artillery and found only enemy guns: troops and ships next to a gun were "no
	// target", so since build 34 the button stayed gray and the AI's guns had the same orders refused.
	CvWW2BombardFire kWW2Fire;
	CvCity* pCity = pTargetPlot->getPlotCity();
	if (pCity != NULL && pCity->isBombardable(this))
	{
		return true;
	}
	if (pTargetPlot->getNumVisibleEnemyDefenders(this) <= GC.getDefineINT("RB_MIN_DEFENDERS"))
	{
		return (pCity == NULL); // an improvement, which bombardRanged may destroy
	}
	CvUnit* pDefender = pTargetPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
	if (pDefender == NULL)
	{
		return false;
	}
	int iBestRoll = ww2HealthScaled(std::max(0, bombardRate() - 1));
	if (iBestRoll > 0 && capWW2BombardDamageImpl(pDefender, pDefender->getDamage() + iBestRoll, this, false) > pDefender->getDamage())
	{
		return true;
	}
	// collateral damage, as in collateralCombat (with the bombardment's health scaling)
	int iCollateralStrength = ww2HealthScaled(baseCombatStr() * collateralDamage() / 100);
	if (iCollateralStrength <= 0 || collateralDamageMaxUnits() <= 0 || pTargetPlot->getNumVisibleEnemyDefenders(this) < 2)
	{
		return false;
	}
	CLLNode<IDInfo>* pNode = pTargetPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pTargetPlot->nextUnitNode(pNode);
		if (pLoopUnit == NULL || pLoopUnit == pDefender || (pLoopUnit->isWW2CounterBattery() && isWW2FieldArtillery())
			|| !isEnemy(pLoopUnit->getTeam(), pTargetPlot) || pLoopUnit->isInvisible(getTeam(), false) || !pLoopUnit->canDefend())
		{
			continue;
		}
		if (NO_UNITCOMBAT != getUnitCombatType() && pLoopUnit->getUnitInfo().getUnitCombatCollateralImmune(getUnitCombatType()))
		{
			continue;
		}
		if (pLoopUnit->getCollateralDamageProtection() >= 100)
		{
			continue;
		}
		int iTheirStrength = pLoopUnit->baseCombatStr();
		int iStrengthFactor = ((iCollateralStrength + iTheirStrength + 1) / 2);
		int iMaxDamage = std::min(collateralDamageLimit(), (collateralDamageLimit() * (iCollateralStrength + iStrengthFactor)) / std::max(1, iTheirStrength + iStrengthFactor));
		if (capWW2BombardDamageImpl(pLoopUnit, std::max(pLoopUnit->getDamage(), iMaxDamage), this, false) > pLoopUnit->getDamage())
		{
			return true;
		}
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 35; Tigran, 27 Dec 2026: "Can we show that rule in the lower left box, so people
// dont think airstrike mission is broken? Same for other cases"): why an air strike (bAir) or a range bombard of pPlot can
// do nothing, as WW2_STRIKE_BLOCK_* bits, 0 when it can do something or the reason is another (range, sight). It asks the
// same questions as the strike itself: canAirStrike and CvPlot::getBestDefender (the kill rule, the Fukkaku and 75% floors) or isWW2RangedBombardOfUse and CvCity::isBombardable, so the text and the rule agree.
// Cost: one pass over the tile's units, only while the mouse is over a tile in one of these two modes.
int CvUnit::getWW2StrikeBlockReasons(const CvPlot* pPlot, bool bAir) const
{
	if (pPlot == NULL || pPlot == plot() || !pPlot->isVisible(getTeam(), false))
	{
		return 0;
	}
	int iReasons = 0;
	if (bAir)
	{
		if (getDomainType() != DOMAIN_AIR || !canAirAttack() || plotDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > airRange()
			|| canAirStrike(pPlot))
		{
			return 0;
		}
	}
	else
	{
		if (plotDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > getDCMBombRange() || isWW2RangedBombardOfUse(pPlot))
		{
			return 0;
		}
		CvCity* pCity = pPlot->getPlotCity();
		if (pCity != NULL && isEnemy(pCity->getTeam()) && !pCity->isBombardable(this) && pCity->getDefenseModifier(false) > 0)
		{
			iReasons |= WW2_STRIKE_BLOCK_CITY_FLOOR;
		}
	}
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoopUnit == NULL || pLoopUnit->isDead() || pLoopUnit->isCargo() || !isEnemy(pLoopUnit->getTeam(), pPlot)
			|| pLoopUnit->isInvisible(getTeam(), false) || !pLoopUnit->canDefend())
		{
			continue;
		}
		if (isWW2FukkakuAtFloor(pLoopUnit, this))
		{
			iReasons |= hasWW2Fukkaku(pLoopUnit) ? WW2_STRIKE_BLOCK_FUKKAKU : (bAir ? WW2_STRIKE_BLOCK_AIR_FLOOR : WW2_STRIKE_BLOCK_LAND_FLOOR);
		}
	}
	return iReasons;
}

// WWII in the Pacific+ (Tigranes, build 34): is there a tile in range that a range bombard could do something to? The
// bombard button is grayed out without one (CvGame::canHandleAction). Stops at the first such tile; at most 24 tiles
// (range 2), each with the cheap checks of canBombardAtRanged first.
bool CvUnit::hasWW2RangedBombardTarget() const
{
	if (!canRBombard(plot()))
	{
		return false;
	}
	int iRange = getDCMBombRange();
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot != NULL && pLoopPlot != plot() && pLoopPlot->isVisible(getTeam(), false)
				&& canBombardAtRanged(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
			{
				return true;
			}
		}
	}
	return false;
}

// RevolutionDCM - significant changes to this function
// Dale - Field Bombard: remodelled for ranged bombard
bool CvUnit::bombardRanged(int iX, int iY, bool sAttack)
{
	CvCity* pCity;
	CvPlot* pPlot;
	CvWString szBuffer;
	CvUnit* pLoopUnit = NULL;
	int iDefenderNum, iUnitDamage, iMinDefenders;
	CvWW2BombardFire kWW2Fire;	// WW2 build 28: a bombardment, not a counter-battery attack
	// Dale - Field Bombard: check valid to bombard
	if (!canBombardAtRanged(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (pPlot == NULL)
	{
		return false;
	}
	int modified_accuracy = GC.getDefineINT("DCM_RB_CITY_INACCURACY");
	if (modified_accuracy <= 0)
	{
		modified_accuracy = 350; // default
	}

	int modified_miss = GC.getDefineINT("DCM_RB_CITYBOMBARD_CHANCE");
	if (modified_miss <= 0)
	{
		modified_miss = 5; // default
	}

	pCity = pPlot->getPlotCity();
	iDefenderNum = pPlot->getNumVisibleEnemyDefenders(this);
	iMinDefenders = GC.getDefineINT("RB_MIN_DEFENDERS");

	// Dale - Field Bombard: set damage to units
	if (iDefenderNum > iMinDefenders)
	{
		pLoopUnit = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
		iUnitDamage = GC.getGameINLINE().getSorenRandNum(bombardRate(), "Bombard damage");//(rand() % (bombardRate()));
		iUnitDamage = ww2HealthScaled(iUnitDamage);	// WW2 build 28: a damaged unit does less damage
	}
	// Dale - Field Bombard: bombard a city
	if (pCity != NULL)
	{
		int bombardCity = GC.getGameINLINE().getSorenRandNum(modified_miss, "Range Bombard City");
		// Introduce a slight chance that ranged bombardment hits city defenders rather than defenses
		if(pCity->isBombardable(this) && bombardCity > 0)
		{
			// RevolutionDCM - city bombard no different from vanilla in essense.
			// WWII in the Pacific+ (build 13): the city's bombard defense applies to every unit (see
			// bombard()), and the -50% for firing from more than one tile away now comes on top of it
			// instead of replacing it.
			int iBombardDamage = (ww2HealthScaled(bombardRate()) * std::max(0, 100 - pCity->getBuildingBombardDefense())) / 100;	// WW2 build 28: health
			// RevolutionDCM - only difference to standard city bombardment is to scale back 
			// bombard damage according to distance from the city.
			int distance = plotDistance(plot()->getX_INLINE(), plot()->getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			if (distance > 1)
			{
				iBombardDamage /= 2;
			}

			pCity->changeDefenseModifier(-iBombardDamage);

			setMadeAttack(true);
			changeMoves(GC.getMOVE_DENOMINATOR());

			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_DEFENSES_IN_CITY_REDUCED_TO", pCity->getNameKey(), pCity->getDefenseModifier(false), GET_PLAYER(getOwnerINLINE()).getNameKey());
			gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_REDUCE_CITY_DEFENSES", getWW2LogName().GetCString(), pCity->getNameKey(), pCity->getDefenseModifier(false));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE());
		// Dale - Field Bombard: units in the city
		} 
		else		
		{
			if (iDefenderNum > iMinDefenders)
			{
				// Give a reduced chance of range bombarding city defenders by default
				int odds = modified_accuracy;
				// Occasionally give city bombard a better chance at hitting city defenders if the city defenses
				// are still bombardable. This produces differentiation from standard bombard that seige also have
				// available to them as an option, and compensates range bombard for not lowering city defenses.
				if (pCity->isBombardable(this) && bombardCity == 0)
				{
					odds = 100; 
				}
				// standard odds made worse if greater than one tile out 
				int shotDistance = plotDistance(plot()->getX_INLINE(), plot()->getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE());
				odds += (shotDistance - 1) * 50;

				pLoopUnit = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
				if (pLoopUnit != NULL)
				{
				
					if (GC.getGameINLINE().getSorenRandNum(odds, "Bombard Accuracy") <= getDCMBombAccuracy())
					{
						int iWW2NewDamage = capWW2BombardDamage(pLoopUnit, pLoopUnit->getDamage() + iUnitDamage, this);	// WW2 build 29: a kill only in a city without Fortifications
						int iWW2Percent = ((iWW2NewDamage - pLoopUnit->getDamage()) * 100) / std::max(1, pLoopUnit->maxHitPoints());
						szBuffer = gDLL->getText("TXT_KEY_HAS_RANGED_BOMBARD_CITY_ATTACKED", getWW2LogName().GetCString(), pLoopUnit->getWW2LogName().GetCString(), -iWW2Percent, pCity->getNameKey());
						gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE());
						
						szBuffer = gDLL->getText("TXT_KEY_HAS_BEEN_RANGED_BOMBARD_CITY_ATTACKED", pLoopUnit->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -iWW2Percent, pCity->getNameKey());
						gDLL->getInterfaceIFace()->addMessage(pLoopUnit->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
						
						if (iWW2NewDamage >= pLoopUnit->maxHitPoints())
						{
							logWW2BombardKill(this, pLoopUnit, iWW2NewDamage, "range bombard (city)");
							reportWW2RangedKill(this, pLoopUnit, pPlot);	// WW2 build 29: a city without Fortifications is open
						}
						collateralCombat(pPlot, pLoopUnit);
						pLoopUnit->setDamage(iWW2NewDamage, getOwnerINLINE());	// WW2: Fukkaku positions, build 29 kill rule
					} 
					else
					{
						szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_BOMB_CITY_MISSED", getWW2LogName().GetCString(), pCity->getNameKey());
						gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE());
						
						szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_BOMB_CITY_MISSED", getWW2LogName().GetCString(), pCity->getNameKey());
						gDLL->getInterfaceIFace()->addMessage(pLoopUnit->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE(), true, true);
					}
				}
			}
		}
	}
	else
	{
		// Dale - Field Bombard: units in open
		if (iDefenderNum > iMinDefenders)
		{
			// Field bombard case. If bombarding from a city, odds of success are reduced
			// For the sake of game balance by default.
			int odds = 100;
			if (plot()->getPlotCity() != NULL)
			{
				odds = modified_accuracy;			
			}
			// standard odds made worse if greater than one tile out 
			int shotDistance = plotDistance(plot()->getX_INLINE(), plot()->getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			odds += (shotDistance - 1) * 50;

			pLoopUnit = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
			if (pLoopUnit != NULL)
			{
				//RevolutionDCM - change proposal to ranged bombardment. Only collateral damage can be issued.
				
				if (GC.getGameINLINE().getSorenRandNum(odds, "Bombard Accuracy") <= getDCMBombAccuracy())
				{		
					// WW2 build 29: DCM tested isDead() before the damage was set, so a unit killed here gave no message and
					// no war weariness or war success. Now the damage is worked out first (with the build 29 kill rule).
					int iWW2NewDamage = capWW2BombardDamage(pLoopUnit, pLoopUnit->getDamage() + iUnitDamage, this);
					int iWW2Percent = ((iWW2NewDamage - pLoopUnit->getDamage()) * 100) / std::max(1, pLoopUnit->maxHitPoints());
					//RevolutionDCM - Bombard fix - report killed units
					if (iWW2NewDamage >= pLoopUnit->maxHitPoints())
					{
						logWW2BombardKill(this, pLoopUnit, iWW2NewDamage, "range bombard");
						reportWW2RangedKill(this, pLoopUnit, pPlot);
						collateralCombat(pPlot, pLoopUnit);
						pLoopUnit->setDamage(iWW2NewDamage, getOwnerINLINE());
					}
					else
					{
						szBuffer = gDLL->getText("TXT_KEY_HAS_RANGED_BOMBARD_ATTACKED", getWW2LogName().GetCString(), pLoopUnit->getWW2LogName().GetCString(), -iWW2Percent);
						gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE());
					
						szBuffer = gDLL->getText("TXT_KEY_HAS_BEEN_RANGED_BOMBARD_ATTACKED", pLoopUnit->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -iWW2Percent);
						gDLL->getInterfaceIFace()->addMessage(pLoopUnit->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
					
						collateralCombat(pPlot, pLoopUnit);
						pLoopUnit->setDamage(iWW2NewDamage, getOwnerINLINE());	// WW2: Fukkaku positions, build 29 kill rule
					}
				} 
				else
				{
					szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_BOMB_MISSED", getWW2LogName().GetCString());
					gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE());
					
					szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_BOMB_MISSED", getWW2LogName().GetCString());
					gDLL->getInterfaceIFace()->addMessage(pLoopUnit->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE(), true, true);
				}
			}
		} 
		else
		{
			// Plot bombardment
			if (pPlot->getImprovementType() != NO_IMPROVEMENT) 
			{
				if (ww2HealthScaled(GC.getGameINLINE().getSorenRandNum(bombardRate(), "Bomb - Offense")) >=	// WW2 build 28: health
						GC.getGameINLINE().getSorenRandNum(GC.getImprovementInfo(pPlot->getImprovementType()).getAirBombDefense(), "Bomb - Defense"))
				{
					szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_DESTROYED_IMP", getWW2LogName().GetCString(), GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide());
					gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_PILLAGE", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
					if (pPlot->isOwned())
					{
						szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_IMP_WAS_DESTROYED", GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide(), getWW2LogName().GetCString(), GET_PLAYER(getOwnerINLINE()).getCivilizationAdjectiveKey());
						gDLL->getInterfaceIFace()->addMessage(pPlot->getOwnerINLINE(), false, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_PILLAGE", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
					}
					ww2LogImprovementLoss(this, pPlot, "bomb"); // build 37 patches
					pPlot->setImprovementType((ImprovementTypes)(GC.getImprovementInfo(pPlot->getImprovementType()).getImprovementPillage()));
				}
				else
				{
					szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_FAIL_DESTROY_IMP", getWW2LogName().GetCString(), GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide());
					gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getDefineINT("EVENT_MESSAGE_TIME"), szBuffer, "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
				}
			}
		}
	}
	if (!sAttack)
	{
		setMadeAttack(true);
		changeMoves(GC.getMOVE_DENOMINATOR());
	}
	if (pPlot->isActiveVisible(false))
	{
		// Bombard entity mission
		CvMissionDefinition kDefiniton;
		kDefiniton.setMissionTime(GC.getMissionInfo(MISSION_RBOMBARD).getTime() * gDLL->getSecsPerTurn());
		kDefiniton.setMissionType(MISSION_BOMBARD);
		kDefiniton.setPlot(pPlot);
		kDefiniton.setUnit(BATTLE_UNIT_ATTACKER, this);
		kDefiniton.setUnit(BATTLE_UNIT_DEFENDER, pLoopUnit);
		gDLL->getEntityIFace()->AddMission(&kDefiniton);
	}
	return true;
}

// RevolutionDCM - ranged bombard
// Estimate if a unit stack is worth range bombarding
bool CvUnit::isRbombardable(int iMinStack)
{
	int collateralCount = 0;
	int averageDamage = 0;
	int averageProtection = 0;
	int seigeCount = 0;
	
	CvUnit* nextUnit = NULL;
	int unitCount = plot()->getNumUnits();
	if (unitCount >= iMinStack)
	{
		for (int i = 0; i < unitCount; i++)
		{
			nextUnit = plot()->getUnitByIndex(i);
			if (nextUnit != NULL)
			{
				if (nextUnit->canRBombard(plot()))
				{
					seigeCount++;
				}
				averageDamage += nextUnit->getDamage();
				averageProtection += nextUnit->getCollateralDamageProtection();
			}
		}
		if (unitCount > 0)
		{
			collateralCount = unitCount - seigeCount;
			averageDamage /= unitCount;
			averageProtection /= unitCount;
			if (collateralCount > 0 && collateralCount < 8 && averageDamage < 40 && averageProtection < 10)
			{
				return true;
			}
		}
	}
	return false;
}

int CvUnit::getRbombardSeigeCount(CvPlot* pPlot)
{
	CvUnit* nextUnit = NULL;
	int seigeCount = 0;

	if (pPlot == NULL)
	{
		return 0;
	}

	int unitCount = pPlot->getNumUnits();
	for (int i = 0; i < unitCount; i++)
	{
		nextUnit = pPlot->getUnitByIndex(i);
		if (nextUnit != NULL)
		{
			if (nextUnit->canRBombard(pPlot))
			{
				seigeCount++;
			}
		}
	}
	return seigeCount;
}
// RevolutionDCM - end

int CvUnit::getDCMBombRange() const	// Dale - Field Bombard: new xml value
{
	return GC.getUnitInfo(getUnitType()).getDCMBombRange();
}

// Dale - RB: Field Bombard END

//Accuracy Promotion Start - Ninja2
/*Original code start
int CvUnit::getDCMBombAccuracy() const
{
	return GC.getUnitInfo(getUnitType()).getDCMBombAccuracy();
}
Original code end*/
int CvUnit::getDCMBombAccuracy() const
{
	return m_iDCMBombAccuracy;
}

void CvUnit::setDCMBombAccuracy(int iNewValue)
{
    m_iDCMBombAccuracy = iNewValue;
}

void CvUnit::changeDCMBombAccuracy(int iChange)
{
    setDCMBombAccuracy(getDCMBombAccuracy() + iChange);
}
//Accuracy Promotion End - Ninja2

// Dale - SA: Stack Attack START
void CvUnit::updateStackCombat(bool bQuick)
{
	CvWString szBuffer;

	bool bFinish = false;
	bool bVisible = false;

	if (getCombatTimer() > 0)
	{
		changeCombatTimer(-1);

		if (getCombatTimer() > 0)
		{
			return;
		}
		else
		{
			bFinish = true;
		}
	}

	CvPlot* pPlot = getAttackPlot();

	if (pPlot == NULL)
	{
		return;
	}

	if (getDomainType() == DOMAIN_AIR)
	{
		updateAirStrike(pPlot, bQuick, bFinish);
		return;
	}

	CvUnit* pDefender = NULL;
	if (bFinish)
	{
		pDefender = getCombatUnit();
	}
	else
	{
		pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
	}

	if (pDefender == NULL)
	{
		setAttackPlot(NULL, false);
		setCombatUnit(NULL);

		// WWII in the Pacific+ (Tigranes, build 26 patch): a Ko-hyoteki whose ship target is gone stays where it is.
		// WW2 build 28: so does field artillery whose target gun is gone while other defenders remain.
		if (isWW2KoHyoteki() || (isWW2CounterBattery() && pPlot->getNumVisibleEnemyDefenders(this) > 0))
		{
			getGroup()->clearMissionQueue();
			return;
		}

		getGroup()->groupMove(pPlot, true, ((canAdvance(pPlot, 0)) ? this : NULL));

		getGroup()->clearMissionQueue();

		return;
	}

	//check if quick combat
	if (!bQuick)
	{
		bVisible = isCombatVisible(pDefender);
	}

	//FAssertMsg((pPlot == pDefender->plot()), "There is not expected to be a defender or the defender's plot is expected to be pPlot (the attack plot)");

	//if not finished and not fighting yet, set up combat damage and mission
	if (!bFinish)
	{
		if (!isFighting())
		{
//			if (plot()->isFighting() || pPlot->isFighting())
//			{
//				return;
//			}

			setMadeAttack(true);

			//rotate to face plot
			DirectionTypes newDirection = estimateDirection(this->plot(), pDefender->plot());
			if (newDirection != NO_DIRECTION)
			{
				setFacingDirection(newDirection);
			}

			//rotate enemy to face us
			newDirection = estimateDirection(pDefender->plot(), this->plot());
			if (newDirection != NO_DIRECTION)
			{
				pDefender->setFacingDirection(newDirection);
			}

			setCombatUnit(pDefender, true);
			pDefender->setCombatUnit(this, false);

			pDefender->getGroup()->clearMissionQueue();

			bool bFocused = (bVisible && isCombatFocus() && gDLL->getInterfaceIFace()->isCombatFocus());

			if (bFocused)
			{
				DirectionTypes directionType = directionXY(plot(), pPlot);
				//								N			NE				E				SE					S				SW					W				NW
				NiPoint2 directions[8] = {NiPoint2(0, 1), NiPoint2(1, 1), NiPoint2(1, 0), NiPoint2(1, -1), NiPoint2(0, -1), NiPoint2(-1, -1), NiPoint2(-1, 0), NiPoint2(-1, 1)};
				NiPoint3 attackDirection = NiPoint3(directions[directionType].x, directions[directionType].y, 0);
				float plotSize = GC.getPLOT_SIZE();
				NiPoint3 lookAtPoint(plot()->getPoint().x + plotSize / 2 * attackDirection.x, plot()->getPoint().y + plotSize / 2 * attackDirection.y, (plot()->getPoint().z + pPlot->getPoint().z) / 2);
				attackDirection.Unitize();
				gDLL->getInterfaceIFace()->lookAt(lookAtPoint, (((getOwnerINLINE() != GC.getGameINLINE().getActivePlayer()) || gDLL->getGraphicOption(GRAPHICOPTION_NO_COMBAT_ZOOM)) ? CAMERALOOKAT_BATTLE : CAMERALOOKAT_BATTLE_ZOOM_IN), attackDirection);
			}
			else
			{
				PlayerTypes eAttacker = getVisualOwner(pDefender->getTeam());
				CvWString szMessage;
				if (BARBARIAN_PLAYER != eAttacker)
				{
					szMessage = gDLL->getText("TXT_KEY_MISC_YOU_UNITS_UNDER_ATTACK", GET_PLAYER(getOwnerINLINE()).getNameKey());
				}
				else
				{
					szMessage = gDLL->getText("TXT_KEY_MISC_YOU_UNITS_UNDER_ATTACK_UNKNOWN");
				}

				gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szMessage, "AS2D_COMBAT", MESSAGE_TYPE_DISPLAY_ONLY, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true);
			}
		}

		FAssertMsg(pDefender != NULL, "Defender is not assigned a valid value");

		FAssertMsg(plot()->isFighting(), "Current unit instance plot is not fighting as expected");
		FAssertMsg(pPlot->isFighting(), "pPlot is not fighting as expected");

		// WWII in the Pacific+ (Tigranes, build 29): a ship in port cannot defend against land units, so it used to
		// 'surrender' here and die at once when a Ko-hyoteki picked it: no battle, so the combat limit never applied
		// (USS Maryland sunk at Pearl Harbor every game). The midget now fights it normally.
		if (!pDefender->canDefend() && !(isWW2KoHyoteki() && pDefender->getDomainType() == DOMAIN_SEA && pDefender->canFight()))
		{
			if (!bVisible)
			{
				bFinish = true;
			}
			else
			{
				CvMissionDefinition kMission;
				kMission.setMissionTime(getCombatTimer() * gDLL->getSecsPerTurn());
				kMission.setMissionType(MISSION_SURRENDER);
				kMission.setUnit(BATTLE_UNIT_ATTACKER, this);
				kMission.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
				kMission.setPlot(pPlot);
				gDLL->getEntityIFace()->AddMission(&kMission);

				// Surrender mission
				setCombatTimer(GC.getMissionInfo(MISSION_SURRENDER).getTime());

				GC.getGameINLINE().incrementTurnTimer(getCombatTimer());
			}

			// Kill them!
			pDefender->setDamage(GC.getMAX_HIT_POINTS());
		}
		else
		{
			CvBattleDefinition kBattle;
			kBattle.setUnit(BATTLE_UNIT_ATTACKER, this);
			kBattle.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
			kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_BEGIN, getDamage());
			kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_BEGIN, pDefender->getDamage());

			resolveCombat(pDefender, pPlot, kBattle);

			if (!bVisible)
			{
				bFinish = true;
			}
			else
			{
				kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_END, getDamage());
				kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_END, pDefender->getDamage());
				kBattle.setAdvanceSquare(canAdvance(pPlot, 1));

				if (isRanged() && pDefender->isRanged())
				{
					kBattle.setDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_END));
					kBattle.setDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_END));
				}
				else
				{
					kBattle.addDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_ATTACKER, BATTLE_TIME_BEGIN));
					kBattle.addDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_RANGED, kBattle.getDamage(BATTLE_UNIT_DEFENDER, BATTLE_TIME_BEGIN));
				}

				int iTurns = planBattle( kBattle);
				kBattle.setMissionTime(iTurns * gDLL->getSecsPerTurn());
				setCombatTimer(iTurns);

				GC.getGameINLINE().incrementTurnTimer(getCombatTimer());

				if (pPlot->isActiveVisible(false))
				{
					ExecuteMove(0.5f, true);
					// RevolutionDCM - stack attack - this next line is one source of stack attack CTD's
					gDLL->getEntityIFace()->AddMission(&kBattle);
				}
			}
		}
	}

	if (bFinish)
	{
		if (bVisible)
		{
			if (isCombatFocus() && gDLL->getInterfaceIFace()->isCombatFocus())
			{
				if (getOwnerINLINE() == GC.getGameINLINE().getActivePlayer())
				{
					gDLL->getInterfaceIFace()->releaseLockedCamera();
				}
			}
		}

		//end the combat mission if this code executes first
		gDLL->getEntityIFace()->RemoveUnitFromBattle(this);
		gDLL->getEntityIFace()->RemoveUnitFromBattle(pDefender);
		setAttackPlot(NULL, false);
		setCombatUnit(NULL);
		pDefender->setCombatUnit(NULL);
		NotifyEntity(MISSION_DAMAGE);
		pDefender->NotifyEntity(MISSION_DAMAGE);

		if (isDead())
		{
			logWW2RaiderWin(pDefender, this, false); // build 30: WW2_Raiders.log
			if (isBarbarian())
			{
				GET_PLAYER(pDefender->getOwnerINLINE()).changeWinsVsBarbs(1);
			}

			if (!m_pUnitInfo->isHiddenNationality() && !pDefender->getUnitInfo().isHiddenNationality())
			{
				GET_TEAM(getTeam()).changeWarWeariness(pDefender->getTeam(), *pPlot, GC.getDefineINT("WW_UNIT_KILLED_ATTACKING"));
				GET_TEAM(pDefender->getTeam()).changeWarWeariness(getTeam(), *pPlot, GC.getDefineINT("WW_KILLED_UNIT_DEFENDING"));
				GET_TEAM(pDefender->getTeam()).AI_changeWarSuccess(getTeam(), GC.getDefineINT("WAR_SUCCESS_DEFENDING"));
			}

			szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_DIED_ATTACKING", this), getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), getWW2SinkVerb(this).GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_KILLED_ENEMY_UNIT", this), pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(pDefender->getTeam()), getWW2SinkVerb(this).GetCString());
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			// report event to Python, along with some other key state
			CvEventReporter::getInstance().combatResult(pDefender, this);
		}
		else if (pDefender->isDead())
		{
			logWW2RaiderWin(this, pDefender, true); // build 30: WW2_Raiders.log
			if (pDefender->isBarbarian())
			{
				GET_PLAYER(getOwnerINLINE()).changeWinsVsBarbs(1);
			}

			if (!m_pUnitInfo->isHiddenNationality() && !pDefender->getUnitInfo().isHiddenNationality())
			{
				GET_TEAM(pDefender->getTeam()).changeWarWeariness(getTeam(), *pPlot, GC.getDefineINT("WW_UNIT_KILLED_DEFENDING"));
				GET_TEAM(getTeam()).changeWarWeariness(pDefender->getTeam(), *pPlot, GC.getDefineINT("WW_KILLED_UNIT_ATTACKING"));
				GET_TEAM(getTeam()).AI_changeWarSuccess(pDefender->getTeam(), GC.getDefineINT("WAR_SUCCESS_ATTACKING"));
			}

			szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_DESTROYED_ENEMY", pDefender), getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), getWW2SinkVerb(pDefender).GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitVictoryScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			if (getVisualOwner(pDefender->getTeam()) != getOwnerINLINE())
			{
				szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED_UNKNOWN", pDefender), pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getWW2SinkVerb(pDefender).GetCString());
			}
			else
			{
				szBuffer = gDLL->getText(getWW2LossKey("TXT_KEY_MISC_YOU_UNIT_WAS_DESTROYED", pDefender), pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(pDefender->getTeam()), getWW2SinkVerb(pDefender).GetCString());
			}
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer,GC.getEraInfo(GC.getGameINLINE().getCurrentEra()).getAudioUnitDefeatScript(), MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			// report event to Python, along with some other key state
			CvEventReporter::getInstance().combatResult(this, pDefender);
			bool bAdvance = false;

			if (isSuicide())
			{
				kill(true);
				pDefender->kill(false);
				pDefender = NULL;
			}
			else
			{
				bAdvance = canAdvance(pPlot, ((pDefender->canDefend()) ? 1 : 0));

				if (bAdvance)
				{
					if (!isNoCapture())
					{
						pDefender->setCapturingPlayer(getOwnerINLINE());
					}
				}
				pDefender->kill(false);
				pDefender = NULL;
				if (!bAdvance)
				{
					changeMoves(std::max(GC.getMOVE_DENOMINATOR(), pPlot->movementCost(this, plot())));
					checkRemoveSelectionAfterAttack();
					if (!canMove() || !isBlitz())
					{
						if (IsSelected())
						{
							if (gDLL->getInterfaceIFace()->getLengthSelectionList() > 1)
							{
								gDLL->getInterfaceIFace()->removeFromSelectionList(this);
							}
						}
					}
				}
			}

			// WWII in the Pacific+ (Tigranes, build 26 patch): a Ko-hyoteki dies in its attack, win or lose, so it
			// never moves into the tile (a port with no land defenders left would otherwise be captured).
			if (!isWW2KoHyoteki() && pPlot->getNumVisibleEnemyDefenders(this) == 0)
			{
				getGroup()->groupMove(pPlot, true, ((bAdvance) ? this : NULL));
			}

			// This is is put before the plot advancement, the unit will always try to walk back
			// to the square that they came from, before advancing.
			getGroup()->clearMissionQueue();
		}
		else if (isWW2KoHyoteki())
		{
			// build 36: its torpedoes hit and the ship still floats; the midget is lost all the same
			loseWW2MidgetAfterHit(pDefender, pPlot);
			getGroup()->clearMissionQueue();
		}
		else
		{
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_WITHDRAW", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_OUR_WITHDRAWL", MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
			szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_UNIT_WITHDRAW", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_THEIR_WITHDRAWL", MESSAGE_TYPE_INFO, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());

			changeMoves(std::max(GC.getMOVE_DENOMINATOR(), pPlot->movementCost(this, plot())));
			checkRemoveSelectionAfterAttack();

			getGroup()->clearMissionQueue();
		}
	}
}
// Dale - SA: Stack Attack END
// Dale - SA: Opp Fire START
void CvUnit::doOpportunityFire()
{
	int iI, iUnitDamage;
	CvPlot* pLoopPlot;
	CvPlot* pAttackPlot = NULL;
	CvUnit* pDefender = NULL;
	CvWString szBuffer;
	CvWW2BombardFire kWW2Fire;	// WW2 build 28: a bombardment, not a counter-battery attack
	//if (!GC.isDCM_OPP_FIRE())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_OPP_FIRE))
	{
		return;
	}
	if (bombardRate() <= 0)
	{
		return;
	}
	if (getFortifyTurns() > 0)
	{
		for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			pLoopPlot = plotDirection(plot()->getX_INLINE(), plot()->getY_INLINE(), ((DirectionTypes)iI));
			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->getNumUnits() > 0)
				{
					pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
					if (pDefender != NULL)
					{

						iUnitDamage = ww2HealthScaled(GC.getGameINLINE().getSorenRandNum(bombardRate(), "Bombard damage") * 5);	// WW2 build 28: health
						logWW2BombardKill(this, pDefender, capWW2BombardDamage(pDefender, pDefender->getDamage() + iUnitDamage, this), "opportunity fire");	// WW2 build 29
						pDefender->changeDamage(capWW2BombardDamage(pDefender, pDefender->getDamage() + iUnitDamage, this) - pDefender->getDamage(), getOwner());	// WW2: Fukkaku positions, build 29 kill rule
		
						szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_OPP_FIRE", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
						gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_OUR_WITHDRAWL", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), plot()->getX_INLINE(), plot()->getY_INLINE(), true, true);				
						
						szBuffer = gDLL->getText("TXT_KEY_MISC_ENEMY_OPP_FIRE", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
						gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_THEIR_WITHDRAWL", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), plot()->getX_INLINE(), plot()->getY_INLINE(), true, true);
						if (pLoopPlot->isActiveVisible(false))
						{
							// Bombard entity mission
							CvMissionDefinition kDefiniton;
							kDefiniton.setMissionTime(GC.getMissionInfo(MISSION_BOMBARD).getTime() * gDLL->getSecsPerTurn());
							kDefiniton.setMissionType(MISSION_BOMBARD);
							kDefiniton.setPlot(pLoopPlot);
							kDefiniton.setUnit(BATTLE_UNIT_ATTACKER, this);
							kDefiniton.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
							gDLL->getEntityIFace()->AddMission(&kDefiniton);
						}
					}
				}
			}
		}
	}
}
// Dale - SA: Opp Fire END
// Dale - SA: Active Defense START
void CvUnit::doActiveDefense()
{
	int iDamage, iUnitDamage, iSearchRange, iDX, iDY;
	CvPlot* pLoopPlot;
	CvPlot* pAttackPlot = NULL;
	CvUnit* pDefender = NULL;
	CvWString szBuffer;
	//if (!GC.isDCM_ACTIVE_DEFENSE())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_ACTIVE_DEFENSE))
	{
		return;
	}
	if (getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
	{
		return;
	}
	iSearchRange = 2;
	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->getNumUnits() > 0)
				{
					pDefender = airStrikeTarget(pLoopPlot);
					if (pDefender != NULL)
					{
						iDamage = airCombatDamage(pDefender);
						iUnitDamage = std::max(pDefender->getDamage(), std::min((pDefender->getDamage() + iDamage), pDefender->maxHitPoints()));	// build 35: no air combat limit
						iUnitDamage = capWW2BombardDamage(pDefender, iUnitDamage, this);	// WW2: Fukkaku positions, build 29 kill rule
						logWW2BombardKill(this, pDefender, iUnitDamage, "active defense");
						
						szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ARE_ATTACKED_ACTIVE_DEFENSE", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
						gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACK", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), true, true);
						
						szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ATTACK_ACTIVE_DEFENSE", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), -(((iUnitDamage - pDefender->getDamage()) * 100) / pDefender->maxHitPoints()));
						gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_AIR_ATTACKED", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
						
						collateralCombat(pLoopPlot, pDefender);
						pDefender->setDamage(iUnitDamage, getOwnerINLINE());
						if (pLoopPlot->isActiveVisible(false))
						{
							CvAirMissionDefinition kAirMission;
							kAirMission.setMissionType(MISSION_AIRSTRIKE);
							kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
							kAirMission.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
							kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
							kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
							kAirMission.setPlot(pLoopPlot);
							setCombatTimer(GC.getMissionInfo(MISSION_AIRSTRIKE).getTime());
							GC.getGameINLINE().incrementTurnTimer(getCombatTimer());
							kAirMission.setMissionTime(getCombatTimer() * gDLL->getSecsPerTurn());
							gDLL->getEntityIFace()->AddMission(&kAirMission);
						}
					}
				}
			}
		}
	}
}
// Dale - SA: Active Defense END

// Dale - FE: Fighters START
bool CvUnit::canFEngage(const CvPlot* pPlot) const
{
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_FENGAGE))
	{
		return false;
	}

	if (!GC.getUnitInfo(getUnitType()).getDCMFighterEngage())
	{
		return false;
	}
	if (getDomainType() != DOMAIN_AIR)
	{
		return false;
	}
	if (isMadeAttack())
	{
		return false;
	}
//	if (isCargo())
//	{
//		return false;
//	}
	return true;
}

bool CvUnit::canFEngageAt(const CvPlot* pPlot, int iX, int iY) const
{
	CvPlot* pTargetPlot;
	int iI, iLoop;
	CvUnit* pLoopUnit;
	if (!canFEngage(pPlot))
	{
		return false;
	}

	if(iX < 0 || iY < 0)
	{
		return false;
	}
	pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);

	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()) > airRange())
	{
		return false;
	}
	if (!pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	if (pTargetPlot->isOwned())
	{
		if(pTargetPlot->getTeam() != getTeam())
		{
			if (!atWar(pTargetPlot->getTeam(), getTeam()))
			{
				return false;
			}
		}
	}
	for (iI = 0; iI < MAX_PLAYERS; ++iI)
	{
		if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
		{
			for(pLoopUnit = GET_PLAYER((PlayerTypes)iI).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iI).nextUnit(&iLoop))
			{
				if (pLoopUnit->plot() == pTargetPlot)
				{
					if (pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
					{
						if (pLoopUnit->getDomainType() == DOMAIN_AIR)
						{
							return true;
						}
					}
				}
			}
		}
	}
	return false;
}

bool CvUnit::fighterEngage(int iX, int iY)
{
	CvPlot* pPlot;
	CvWString szBuffer;
	CvUnit* pDefender = NULL;
	CvUnit* pLoopUnit;
	CLLNode<IDInfo>* pUnitNode;
	int iCount;
	bool bTarget = false;
	if (!canFEngageAt(plot(), iX, iY))
	{
		return false;
	}
	pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		return true;
	}
	iCount = 0;
	pDefender = NULL;
	pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
		{
			if (pLoopUnit->getDomainType() == DOMAIN_AIR)
			{
				iCount++;
			}
		}
	}
	iCount = (GC.getGameINLINE().getSorenRandNum(iCount, "Choose plane") + 1);
	pUnitNode = pPlot->headUnitNode();
	while (iCount > 0)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
		{
			if (pLoopUnit->getDomainType() == DOMAIN_AIR)
			{
				iCount--;
				pDefender = pLoopUnit;
			}
		}
	}
	if (pDefender != NULL)
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRSTRIKE);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, pDefender);
		resolveAirCombat(pDefender, pPlot, kAirMission);
		if (pPlot->isActiveVisible(false))
		{
			kAirMission.setPlot(pPlot);
			kAirMission.setMissionTime(GC.getMissionInfo(MISSION_AIRSTRIKE).getTime() * gDLL->getSecsPerTurn());
			setCombatTimer(GC.getMissionInfo(MISSION_AIRSTRIKE).getTime());
			GC.getGameINLINE().incrementTurnTimer(getCombatTimer());
			gDLL->getEntityIFace()->AddMission(&kAirMission);
		}
		if (isDead())
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_SHOT_DOWN_ENEMY", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(pDefender->getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_SHOT_DOWN", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
		else if (kAirMission.getDamage(BATTLE_UNIT_ATTACKER) > 0)
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_HURT_ENEMY_AIR", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_ATTACKER)), getVisualCivAdjective(pDefender->getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_AIR_UNIT_HURT", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_ATTACKER)));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
		if (pDefender->isDead())
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_SHOT_DOWN_ENEMY", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), pDefender->getVisualCivAdjective(getTeam()));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_UNIT_SHOT_DOWN", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
		else if (kAirMission.getDamage(BATTLE_UNIT_DEFENDER) > 0)
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_DAMAGED_ENEMY_AIR", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_DEFENDER)), pDefender->getVisualCivAdjective(getTeam()));
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_AIR_UNIT_DAMAGED", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), -(kAirMission.getDamage(BATTLE_UNIT_DEFENDER)));
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
		if (0 == kAirMission.getDamage(BATTLE_UNIT_ATTACKER) + kAirMission.getDamage(BATTLE_UNIT_DEFENDER))
		{
			CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_YOU_ABORTED_ENEMY_AIR", pDefender->getWW2LogName().GetCString(), getWW2LogName().GetCString(), getVisualCivAdjective(getTeam()));
			gDLL->getInterfaceIFace()->addMessage(pDefender->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPT", MESSAGE_TYPE_INFO, pDefender->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			
			szBuffer = gDLL->getText("TXT_KEY_MISC_YOUR_AIR_UNIT_ABORTED", getWW2LogName().GetCString(), pDefender->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_INTERCEPTED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		}
	}
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	return true;
}
// Dale - FE: Fighters END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/

// WWII in the Pacific+ (Tigranes, build 36; Tigran, 29 Dec 2026: "cancel disband rule, simply do not allow non-people
// beigerent units to cross border with neutral nation even with open border agreement"). True when eTeam's borders are closed
// to this unit: its own team is at war with somebody, eTeam is at war with nobody, and the unit is not one of the People
// (SPECIALUNIT_PEOPLE in the XML: spies, Great People, executives, American Caesar; what a submarine carries).
static bool isWW2TeamAtWar(TeamTypes eTeam) // same answer as getAtWarCount(true) > 0, but stops at the first war (path finding asks)
{
	CvTeam& kTeam = GET_TEAM(eTeam);
	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		if (kTeam.isAtWar((TeamTypes)iI) && GET_TEAM((TeamTypes)iI).isAlive() && !GET_TEAM((TeamTypes)iI).isMinorCiv())
		{
			return true;
		}
	}
	return false;
}

bool CvUnit::isWW2NeutralBorderClosed(TeamTypes eTeam) const
{
	static int s_iPeople = -2;
	if (s_iPeople == -2)
	{
		s_iPeople = GC.getInfoTypeForString("SPECIALUNIT_PEOPLE", true);
	}
	if (eTeam == NO_TEAM || eTeam == getTeam() || isBarbarian() || (s_iPeople >= 0 && getSpecialUnitType() == s_iPeople))
	{
		return false;
	}
	CvTeam& kNeutral = GET_TEAM(eTeam);
	if (!kNeutral.isAlive() || kNeutral.isBarbarian() || kNeutral.isMinorCiv() || isWW2TeamAtWar(eTeam))
	{
		return false;
	}
	return isWW2TeamAtWar(getTeam());
}

// true when ePlayer's team has room for this plane in the city on pPlot (the mod's airfield limit: 2 planes in a
// city without an Airport). Kamikazes take no airfield slot.
bool CvUnit::ww2AirSpaceFor(const CvPlot* pPlot, PlayerTypes ePlayer) const
{
	if (getDomainType() != DOMAIN_AIR)
	{
		return true;
	}
	int iCap = m_pUnitInfo->getAirUnitCap();
	if (iCap <= 0)
	{
		return true;
	}
	CvCity* pCity = pPlot->getPlotCity();
	if (pCity == NULL)
	{
		return false;
	}
	TeamTypes eTeam = GET_PLAYER(ePlayer).getTeam();
	return (pPlot->countNumAirUnits(eTeam) + iCap <= pCity->getAirUnitCapacity(eTeam));
}

// WWII in the Pacific+ (Tigranes, build 30): Biological Attack, his override (Dec 20). A raid by a Biohazard plane aimed
// only at people, on an enemy city in range: no population, defense or building damage. Open once the nation's
// PX Sakusen is armed; before that only to the human's Yozakura, launched from its own I-400 (both known by unit ID),
// against a city of the continental United States (that first strike arms it). The effect is in CvWW2Plague.cpp (doWW2BioAttackEffect).
bool CvUnit::canWW2BioAttack(const CvPlot* pPlot) const
{
	if (getDomainType() != DOMAIN_AIR || isMadeAttack() || getWW2BiohazardPromotion() == NO_PROMOTION || !isHasPromotion(getWW2BiohazardPromotion()))
	{
		return false;
	}
	return (hasWW2PlagueWeapon(getTeam()) || isWW2PxLaunchReady(this));
}

bool CvUnit::canWW2BioAttackAt(const CvPlot* pPlot, int iX, int iY) const
{
	if (!canWW2BioAttack(pPlot))
	{
		return false;
	}
	CvPlot* pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (pTargetPlot == NULL || pTargetPlot->getPlotCity() == NULL)
	{
		return false;
	}
	if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iX, iY) > airRange())
	{
		return false;
	}
	if (!pTargetPlot->isVisible(getTeam(), false) || !atWar(pTargetPlot->getTeam(), getTeam()))
	{
		return false;
	}
	if (!hasWW2PlagueWeapon(getTeam()) && !isWW2PxMainlandCity(pTargetPlot->getPlotCity(), false))
	{
		return false; // the Yozakura's first strike must hit the continental United States
	}
	return true;
}

// WWII in the Pacific+ (build 30; Tigran, 20 Dec: "build everything", the Cave Fire package). A Fukkaku Garrison in a
// city of its team with a Tunnel Complex fires from the caves at one adjacent tile, spending its turn: up to
// WW2_CAVE_FIRE_TARGETS (3) enemy land units there, troops aboard transports on a water tile included, each lose
// WW2_CAVE_FIRE_DAMAGE (20) percent of their health, scaled by the Fukkaku's own health (half health, half damage),
// but never below WW2_CAVE_FIRE_MIN_HEALTH (50) percent: it softens a landing, it never kills. Firing resets the
// Fukkaku's fortify bonus. One line per fire in WW2_Fukkaku.log. Cost: one tile's units per check.
static bool isWW2TunnelCity(const CvCity* pCity)
{
	static int iTunnel = -2;
	if (iTunnel == -2)
	{
		iTunnel = GC.getInfoTypeForString("BUILDING_TUNNEL_COMPLEX", true);
	}
	return (pCity != NULL && iTunnel >= 0 && pCity->getNumBuilding((BuildingTypes)iTunnel) > 0);
}

bool CvUnit::canWW2CaveFire(const CvPlot* pPlot) const
{
	if (!isWW2FukkakuUnit(getUnitType()) || pPlot == NULL || isCargo() || !canMove() || isMadeAttack())
	{
		return false;
	}
	CvCity* pCity = pPlot->getPlotCity();
	return (pCity != NULL && pCity->getTeam() == getTeam() && isWW2TunnelCity(pCity));
}

// How many units on pTargetPlot cave fire would hurt: visible enemy land units above the health floor, up to the cap.
int CvUnit::getWW2CaveFireTargets(const CvPlot* pTargetPlot) const
{
	if (pTargetPlot == NULL)
	{
		return 0;
	}
	const int iMinHealth = std::max(0, std::min(100, getWW2Define("WW2_CAVE_FIRE_MIN_HEALTH", 50)));
	const int iCap = std::max(0, getWW2Define("WW2_CAVE_FIRE_TARGETS", 3));
	int iCount = 0;
	CLLNode<IDInfo>* pNode = pTargetPlot->headUnitNode();
	while (pNode != NULL && iCount < iCap)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pTargetPlot->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_LAND && isEnemy(pLoopUnit->getTeam(), pTargetPlot)
			&& !pLoopUnit->isInvisible(getTeam(), false) && pLoopUnit->currHitPoints() * 100 > pLoopUnit->maxHitPoints() * iMinHealth)
		{
			iCount++;
		}
	}
	return iCount;
}

bool CvUnit::canWW2CaveFireAt(const CvPlot* pPlot, int iX, int iY) const
{
	if (!canWW2CaveFire(pPlot))
	{
		return false;
	}
	CvPlot* pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	if (pTargetPlot == NULL || plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iX, iY) != 1 || !pTargetPlot->isVisible(getTeam(), false))
	{
		return false;
	}
	return (getWW2CaveFireTargets(pTargetPlot) > 0);
}

bool CvUnit::ww2CaveFire(int iX, int iY)
{
	if (!canWW2CaveFireAt(plot(), iX, iY))
	{
		return false;
	}
	CvPlot* pTargetPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	const int iMinHealth = std::max(0, std::min(100, getWW2Define("WW2_CAVE_FIRE_MIN_HEALTH", 50)));
	const int iCap = std::max(0, getWW2Define("WW2_CAVE_FIRE_TARGETS", 3));
	const int iDamagePercent = std::max(0, getWW2Define("WW2_CAVE_FIRE_DAMAGE", 20));
	// scaled by the shooter's own health
	const int iScaledPercent = (iDamagePercent * currHitPoints()) / std::max(1, maxHitPoints());

	// the targets first (healthiest first), then the damage, so a unit's death or move cannot upset the list
	std::vector<CvUnit*> apTargets;
	CLLNode<IDInfo>* pNode = pTargetPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pTargetPlot->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_LAND && isEnemy(pLoopUnit->getTeam(), pTargetPlot)
			&& !pLoopUnit->isInvisible(getTeam(), false) && pLoopUnit->currHitPoints() * 100 > pLoopUnit->maxHitPoints() * iMinHealth)
		{
			apTargets.push_back(pLoopUnit);
		}
	}
	for (int i = 0; i < (int)apTargets.size(); i++)
	{
		for (int j = i + 1; j < (int)apTargets.size(); j++)
		{
			if (apTargets[j]->currHitPoints() > apTargets[i]->currHitPoints())
			{
				CvUnit* pSwap = apTargets[i];
				apTargets[i] = apTargets[j];
				apTargets[j] = pSwap;
			}
		}
	}
	int iHit = 0;
	int iTotal = 0;
	for (int i = 0; i < (int)apTargets.size() && iHit < iCap; i++)
	{
		CvUnit* pVictim = apTargets[i];
		int iMaxDamage = (pVictim->maxHitPoints() * (100 - iMinHealth)) / 100;
		int iNewDamage = std::min(iMaxDamage, pVictim->getDamage() + (pVictim->maxHitPoints() * iScaledPercent) / 100);
		if (iNewDamage > pVictim->getDamage())
		{
			iTotal += iNewDamage - pVictim->getDamage();
			pVictim->setDamage(iNewDamage, getOwnerINLINE());
			iHit++;
		}
	}

	setFortifyTurns(0);
	setMadeAttack(true);
	finishMoves();

	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_CAVE_FIRE_DONE", getWW2LogName().GetCString(), iHit);
	gDLL->getInterfaceIFace()->addMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), iX, iY);
	if (!apTargets.empty())
	{
		szBuffer = gDLL->getText("TXT_KEY_WW2_CAVE_FIRE_HIT", iHit);
		gDLL->getInterfaceIFace()->addMessage(apTargets[0]->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), iX, iY);
	}

	CvString szLine;
	szLine.Format("turn %d: player %d Fukkaku Garrison %d in %S (%d,%d) cave fire at %d,%d (%s): %d units hit, %d damage in all, shooter health %d pct, damage %d pct each\n",
		GC.getGameINLINE().getGameTurn(), (int)getOwnerINLINE(), getID(), plot()->getPlotCity()->getName().GetCString(), getX_INLINE(), getY_INLINE(),
		iX, iY, pTargetPlot->isWater() ? "ships' cargo" : "land", iHit, iTotal, (currHitPoints() * 100) / std::max(1, maxHitPoints()), iScaledPercent);
	gDLL->logMsg("WW2_Fukkaku.log", szLine);
	return true;
}

bool CvUnit::ww2BioAttack(int iX, int iY)
{
	if (!canWW2BioAttackAt(plot(), iX, iY))
	{
		return false;
	}
	CvPlot* pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	recordWW2RadarContact(this, pPlot);
	ww2NoteMidwayFight(pPlot); // build 30: an air attack at Midway counts as a fight for its quest
	if (interceptTest(pPlot))
	{
		return true;
	}
	doWW2BioAttackEffect(this, pPlot->getPlotCity());
	setReconPlot(pPlot);
	setMadeAttack(true);
	changeMoves(GC.getMOVE_DENOMINATOR());
	if (pPlot->isActiveVisible(false))
	{
		CvAirMissionDefinition kAirMission;
		kAirMission.setMissionType(MISSION_AIRBOMB);
		kAirMission.setUnit(BATTLE_UNIT_ATTACKER, this);
		kAirMission.setUnit(BATTLE_UNIT_DEFENDER, NULL);
		kAirMission.setDamage(BATTLE_UNIT_DEFENDER, 0);
		kAirMission.setDamage(BATTLE_UNIT_ATTACKER, 0);
		kAirMission.setPlot(pPlot);
		kAirMission.setMissionTime(GC.getMissionInfo((MissionTypes)MISSION_AIRBOMB).getTime() * gDLL->getSecsPerTurn());
		gDLL->getEntityIFace()->AddMission(&kAirMission);
	}
	if (isSuicide())
	{
		kill(true);
	}
	return true;
}
