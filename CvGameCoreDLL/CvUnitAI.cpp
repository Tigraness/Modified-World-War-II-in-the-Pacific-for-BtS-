// unitAI.cpp

#include "CvGameCoreDLL.h"
#include "FVariableSystem.h" // build 30: text defines (WW2_AI_NUKE_HOME)
#include "CvUnitAI.h"
#include "CvMap.h"
#include "CvArea.h"
#include "CvPlot.h"
#include "CvGlobals.h"
#include "CvGameAI.h"
#include "CvTeamAI.h"
#include "CvPlayerAI.h"
#include "CvGameCoreUtils.h"
#include "CvRandom.h"
#include "CyUnit.h"
#include "CyArgsList.h"
#include "CvDLLPythonIFaceBase.h"
#include "CvInfos.h"
#include "FProfiler.h"
#include "FAStarNode.h"

// interface uses
#include "CvDLLInterfaceIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CvWW2Plague.h"	// WWII in the Pacific+ (build 30)

#define FOUND_RANGE				(7)

// build 30 log slimming: the turn's air raid totals (CvUnit.cpp)
void ww2AirRaidCount(PlayerTypes ePlayer, int iSlot);

// WWII in the Pacific+ (Tigranes, build 19): the AI never pillages or bombs an Oil Well (anyone's), so a
// lost oil tile can be won back intact. Human players still can. One cached type lookup, no loops.
static bool isWW2AIKeepImprovement(ImprovementTypes eImprovement)
{
	static int iWW2Well = -2;
	if (iWW2Well == -2)
	{
		iWW2Well = GC.getInfoTypeForString("IMPROVEMENT_WELL", true);
	}
	return (eImprovement != NO_IMPROVEMENT && (int)eImprovement == iWW2Well);
}

// WWII in the Pacific+ (Tigranes, build 37 patches; Tigran, 2 Jan 2027, yes to the Three Alls plan's "Japanese air raids"
// and "Japanese land pillage", after "very often i open vj save and see devasted Manchuria for Mao but Chiangs land shows
// little scars of war"): Japan's Three Alls (Sanko Sakusen). Computer Japan only; a person playing Japan is never touched.
// Helpers: whose land is Chinese, whose unit is Japan's (cached type lookups).
static bool isWW2ChinaPlayer(PlayerTypes ePlayer)
{
	static int s_iKMT = -2;
	static int s_iCCP = -2;
	if (s_iKMT == -2)
	{
		s_iKMT = GC.getInfoTypeForString("CIVILIZATION_CHINA", true);
		s_iCCP = GC.getInfoTypeForString("CIVILIZATION_COMMUNIST_CHINA", true);
	}
	if (ePlayer == NO_PLAYER)
	{
		return false;
	}
	int iCiv = (int)GET_PLAYER(ePlayer).getCivilizationType();
	return (iCiv >= 0 && (iCiv == s_iKMT || iCiv == s_iCCP));
}

static bool isWW2JapanAIPlayer(PlayerTypes ePlayer)
{
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	return (ePlayer != NO_PLAYER && s_iJapan >= 0 && !GET_PLAYER(ePlayer).isHuman() && (int)GET_PLAYER(ePlayer).getCivilizationType() == s_iJapan);
}

// An improvement the Three Alls may destroy: on a Chinese (KMT or PRC) tile, not a city, not an Oil Well (kept for whoever
// wins it back) and not a Fort or Radar Station (those are taken, not burned).
static bool isWW2ThreeAllsTarget(const CvPlot* pPlot)
{
	ImprovementTypes eImprovement = pPlot->getImprovementType();
	return (eImprovement != NO_IMPROVEMENT && !pPlot->isCity() && !isWW2AIKeepImprovement(eImprovement) && getWW2AirBombDestroyChance(eImprovement) < 0
		&& isWW2ChinaPlayer(pPlot->getOwnerINLINE()));
}

// Land pillage (WW2_AI_THREE_ALLS_PILLAGE 1): a computer Japanese land fighting unit that stands, with moves left, on an
// enemy Chinese tile inside north China (WW2_AI_THREE_ALLS_MIN_X/MAX_X/MIN_Y/MAX_Y: 33-53, 75-90, from Sian and Yenan to the
// Great Wall and Shandong) pillages its improvement as it passes, then goes on with its orders. Roads are left alone
// (Japan needs them). Cost: a few compares per unit update; each pillage uses a move, so it ends.
static bool ww2ThreeAllsPillage(CvUnit* pUnit)
{
	if (GC.getDefineINT("WW2_AI_THREE_ALLS_PILLAGE") <= 0 || pUnit->getDomainType() != DOMAIN_LAND || !pUnit->canFight()
		|| pUnit->isCargo() || pUnit->movesLeft() <= 0 || !isWW2JapanAIPlayer(pUnit->getOwnerINLINE()))
	{
		return false;
	}
	CvPlot* pPlot = pUnit->plot();
	int iX = pPlot->getX_INLINE();
	int iY = pPlot->getY_INLINE();
	if (iX < GC.getDefineINT("WW2_AI_THREE_ALLS_MIN_X") || iX > GC.getDefineINT("WW2_AI_THREE_ALLS_MAX_X")
		|| iY < GC.getDefineINT("WW2_AI_THREE_ALLS_MIN_Y") || iY > GC.getDefineINT("WW2_AI_THREE_ALLS_MAX_Y"))
	{
		return false;
	}
	if (!isWW2ThreeAllsTarget(pPlot) || !pUnit->isEnemy(pPlot->getTeam(), pPlot) || !pUnit->canPillage(pPlot))
	{
		return false;
	}
	return pUnit->pillage();
}

// Air raids (WW2_AI_THREE_ALLS_RAIDS, 3 a turn): a computer Japanese strike plane (attack air AI) based in China (x 25-56,
// y 58-95) that has found no better target bombs an improvement on an enemy Chinese tile within its range, a tile with a
// Chinese worker first (the build 37 rule may then kill the worker). It weighs interceptors like the stock raid. At most
// that many raids a turn for Japan, so the search is made only a few times. Cost: one scan of the plane's range per try.
static int s_iWW2ThreeAllsRaidTurn = -1;
static int s_iWW2ThreeAllsRaids = 0;

static bool ww2ThreeAllsRaid(CvUnit* pUnit)
{
	int iCap = GC.getDefineINT("WW2_AI_THREE_ALLS_RAIDS");
	if (iCap <= 0 || pUnit->getDomainType() != DOMAIN_AIR || !isWW2JapanAIPlayer(pUnit->getOwnerINLINE()))
	{
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (s_iWW2ThreeAllsRaidTurn != iTurn)
	{
		s_iWW2ThreeAllsRaidTurn = iTurn;
		s_iWW2ThreeAllsRaids = 0;
	}
	if (s_iWW2ThreeAllsRaids >= iCap)
	{
		return false;
	}
	int iBaseX = pUnit->getX_INLINE();
	int iBaseY = pUnit->getY_INLINE();
	if (iBaseX < 25 || iBaseX > 56 || iBaseY < 58 || iBaseY > 95)
	{
		return false;
	}
	int iRange = pUnit->airRange();
	CvPlot* pBest = NULL;
	int iBestValue = 0;
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(iBaseX, iBaseY, iDX, iDY);
			if (pLoopPlot == NULL || pLoopPlot->isWater() || !isWW2ThreeAllsTarget(pLoopPlot) || !pUnit->isEnemy(pLoopPlot->getTeam(), pLoopPlot))
			{
				continue;
			}
			if (!pUnit->canAirBombAt(pUnit->plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
			{
				continue;
			}
			int iValue = 10 + GC.getGameINLINE().getSorenRandNum(10, "WW2 Three Alls raid");
			CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
				if (pLoopUnit != NULL && !pLoopUnit->isCargo() && pLoopUnit->getUnitInfo().getWorkRate() > 0 && pLoopUnit->getDomainType() == DOMAIN_LAND
					&& pUnit->isEnemy(pLoopUnit->getTeam(), pLoopPlot))
				{
					iValue += 100; // a worker there
					break;
				}
			}
			CvUnit* pInterceptor = pUnit->bestInterceptor(pLoopPlot);
			if (pInterceptor != NULL)
			{
				int iInterceptProb = (pInterceptor->currInterceptionProbability() * std::max(0, 100 - pUnit->evasionProbability())) / 100;
				iValue = (iValue * std::max(0, 100 - iInterceptProb)) / 100;
			}
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBest = pLoopPlot;
			}
		}
	}
	if (pBest == NULL)
	{
		return false;
	}
	s_iWW2ThreeAllsRaids++;
	CvWString szName = pUnit->getName();
	CvString szLine;
	szLine.Format("turn %d | Three Alls raid | by %S from (%d,%d) on (%d,%d), tile of player %d, value %d (%d of %d this turn)",
		iTurn, szName.GetCString(), iBaseX, iBaseY, pBest->getX_INLINE(), pBest->getY_INLINE(), (int)pBest->getOwnerINLINE(),
		iBestValue, s_iWW2ThreeAllsRaids, iCap);
	gDLL->logMsg("WW2_Pillage.log", szLine);
	pUnit->getGroup()->pushMission(MISSION_AIRBOMB, pBest->getX_INLINE(), pBest->getY_INLINE());
	return true;
}

// Public Functions...

CvUnitAI::CvUnitAI()
{
	AI_reset();
}


CvUnitAI::~CvUnitAI()
{
	AI_uninit();
}


void CvUnitAI::AI_init(UnitAITypes eUnitAI)
{
	// WW2 build 19: scripts and the scenario file still create Artillery with the city-attack AI, which the
	// unit's XML no longer allows. Such a unit takes its default AI instead (one check per new unit).
	if (eUnitAI == UNITAI_ATTACK_CITY && !m_pUnitInfo->getUnitAIType(UNITAI_ATTACK_CITY))
	{
		eUnitAI = (UnitAITypes)m_pUnitInfo->getDefaultUnitAIType();
	}

	AI_reset(eUnitAI);

	//--------------------------------
	// Init other game data
	AI_setBirthmark(GC.getGameINLINE().getSorenRandNum(10000, "AI Unit Birthmark"));

	FAssertMsg(AI_getUnitAIType() != NO_UNITAI, "AI_getUnitAIType() is not expected to be equal with NO_UNITAI");
	area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), 1);
	GET_PLAYER(getOwnerINLINE()).AI_changeNumAIUnits(AI_getUnitAIType(), 1);
}


void CvUnitAI::AI_uninit()
{
}


void CvUnitAI::AI_reset(UnitAITypes eUnitAI)
{
	AI_uninit();

	m_iBirthmark = 0;

	m_eUnitAIType = eUnitAI;
	
	m_iAutomatedAbortTurn = -1;

	m_iWW2GatherTurn = -1;
	m_iWW2IdlePlot = -1; // build 19
	m_iWW2IdleSince = -1;
	m_iWW2StuckPlot = -1; // build 28
	m_iWW2StuckSince = -1;
	m_iWW2StuckHome = -1;
	m_iWW2BeachheadPlot = -1; // build 30, not saved
	m_iWW2BeachheadWait = -1;
	m_iWW2NoTargetTurn = -1; // build 27d, not saved
	m_iWW2UpdateTurn = -1;
	m_iWW2PlanActTurn = -1; // build 35, not saved
	m_iWW2UpdateCount = 0;
	m_iWW2SameCount = 0; // build 29b, not saved
	m_iWW2RaidTurn = -1; // build 29, not saved
	m_iWW2CarrierTryTurn = -1; // build 30, not saved
	m_iWW2BurmaFlightTurn = -1;
	m_iWW2KMTFlightTurn = -1;
	m_iWW2StackHelpTurn = -1; // build 37
	m_iWW2CarrierTries = 0;
	for (int iI = 0; iI < 6; iI++)
	{
		m_aiWW2LastState[iI] = -1;
	}
}

// WWII in the Pacific+ (build 30): the sea a ship is on. A ship in port stands on the city's land tile, so its
// area() is the island or continent, not the sea, and "is that port on my sea?" asked with isAdjacentToArea(area())
// said no for every other port (the build 30 long run: the Pearl Harbor forward shuttle never sailed, its 3 Liberty
// ships sat loaded in port from turn 39 to 215, and "empty hull sent" never fired). At sea it is the tile's own area,
// in port the largest sea next to the city (the same rule as ww2SeaArea in CvWW2TaskForce.cpp). Cost: a few reads.
static int ww2ShipSea(const CvUnit* pUnit)
{
	CvPlot* pPlot = pUnit->plot();
	if (pPlot == NULL)
	{
		return -1;
	}
	if (pPlot->isWater())
	{
		return pPlot->getArea();
	}
	CvArea* pWater = pPlot->waterArea();
	return (pWater != NULL) ? pWater->getID() : -1;
}

// WWII in the Pacific+ (build 27d): this AI transport found no landing target this turn
bool CvUnitAI::AI_ww2NoTargetThisTurn() const
{
	return (m_iWW2NoTargetTurn == GC.getGameINLINE().getGameTurn());
}

// WWII in the Pacific+ (build 29, loop protocol step 2): this unit's AI update number this turn when it is one of the
// last WW2_AI_LOOP_TRACE (default 5) updates before the loop guard stops it, else 0. While it is non-zero, the AI
// update and every mission the group is given are written to Logs/WW2_Loops.log, so a loop shows what it repeats.
int CvUnitAI::AI_ww2TraceStep() const
{
	// build 30 (Tigran Dec 20 2026, log slimming item 4): the trace is off unless WW2_LOOPS_TRACE is 1, so
	// WW2_Loops.log holds only the real loop-guard stops ("no progress", "loop stopped") and wrong-domain AI fixes.
	// The trace only writes lines; nothing in the game depends on it.
	if (GC.getDefineINT("WW2_LOOPS_TRACE") <= 0)
	{
		return 0;
	}
	if (m_iWW2UpdateTurn != GC.getGameINLINE().getGameTurn())
	{
		return 0;
	}
	int iCap = GC.getDefineINT("WW2_AI_UNIT_UPDATE_CAP");
	if (iCap <= 0)
	{
		iCap = 100;
	}
	int iTrace = GC.getDefineINT("WW2_AI_LOOP_TRACE");
	if (iTrace <= 0)
	{
		iTrace = 5;
	}
	// build 29b: also while an update has changed nothing, so a "no progress" stop shows what was repeated
	return (m_iWW2UpdateCount > iCap - iTrace || m_iWW2SameCount > 0) ? m_iWW2UpdateCount : 0;
}

// WWII in the Pacific+ (build 29b): end this unit's turn with its whole group, one line in Logs/WW2_Loops.log
void CvUnitAI::AI_ww2StopLoop(const char* szWhy)
{
	CvWString szUnitAI;
	getUnitAIString(szUnitAI, AI_getUnitAIType());
	CvString szLine;
	szLine.Format("turn %d %s: %S (%S, id %d) of %S at %d,%d, group of %d, %d AI updates this turn\n",
		GC.getGameINLINE().getGameTurn(), szWhy, getName().GetCString(), szUnitAI.GetCString(), getID(),
		GET_PLAYER(getOwnerINLINE()).getName(), getX_INLINE(), getY_INLINE(), getGroup()->getNumUnits(), m_iWW2UpdateCount);
	gDLL->logMsg("WW2_Loops.log", szLine);
	CLLNode<IDInfo>* pLoopNode = getGroup()->headUnitNode();
	while (pLoopNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pLoopNode->m_data);
		pLoopNode = getGroup()->nextUnitNode(pLoopNode);
		if (pLoopUnit != NULL)
		{
			pLoopUnit->finishMoves();
		}
	}
}

// AI_update returns true when we should abort the loop and wait until next slice
bool CvUnitAI::AI_update()
{
	PROFILE_FUNC();

	CvUnit* pTransportUnit;

	FAssertMsg(canMove(), "canMove is expected to be true");
	FAssertMsg(isGroupHead(), "isGroupHead is expected to be true"); // XXX is this a good idea???

	// build 30 (Tigran: "we can't trust AI with moving this unit intelligently"): the AI's MacArthur only stays put
	if (getUnitType() == getWW2MacArthurType())
	{
		AI_ww2MacArthurMove();
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 27d): hard guard against endless AI loops. The build 27 long game hung
	// at turn 169: two AI US transports joined and released each other about 2,700 times in one turn, each time as
	// a new group, so the stock 100-step guard in CvSelectionGroupAI::AI_update (one group only) never fired. Now a
	// unit that leads its group into the AI more than WW2_AI_UNIT_UPDATE_CAP times in one turn ends its turn with
	// its whole group, and one line goes to Logs/WW2_Loops.log. One counter per unit: no cost worth measuring.
	{
		int iTurnNow = GC.getGameINLINE().getGameTurn();
		if (m_iWW2UpdateTurn != iTurnNow)
		{
			m_iWW2UpdateTurn = iTurnNow;
			m_iWW2UpdateCount = 0;
		}
		m_iWW2UpdateCount++;
		int iCap = GC.getDefineINT("WW2_AI_UNIT_UPDATE_CAP");
		if (iCap <= 0)
		{
			iCap = 100;
		}
		if (AI_ww2TraceStep() > 0 && m_iWW2UpdateCount <= iCap)
		{
			CvWString szTraceAI;
			getUnitAIString(szTraceAI, AI_getUnitAIType());
			CvString szTrace;
			szTrace.Format("turn %d trace id %d update %d: %S (%S) of %S at %d,%d, moves %d/%d, hp %d, group of %d, attacked %d, mission AI %d\n",
				iTurnNow, getID(), m_iWW2UpdateCount, getName().GetCString(), szTraceAI.GetCString(), GET_PLAYER(getOwnerINLINE()).getName(),
				getX_INLINE(), getY_INLINE(), movesLeft(), maxMoves(), currHitPoints(), getGroup()->getNumUnits(), isMadeAttack() ? 1 : 0,
				(int)getGroup()->AI_getMissionAIType());
			gDLL->logMsg("WW2_Loops.log", szTrace);
		}
		// WWII in the Pacific+ (build 29b): no-progress stop. Every loop of the first build 29 test game repeated one
		// order that changed nothing (same plot, same moves, same health, no attack, same group and cargo).
		// After WW2_AI_NO_PROGRESS (default 3) such updates in a row the unit's turn ends, whatever the cause.
		// Units that do move (a destroyer crossing 25 tiles one tile per update) are not stopped by it.
		// build 29c: cargo counts for the whole group, not the head unit only. In the second build 29 test game (turn 95)
		// a Japanese task force forming in Palembang, led by the light carrier Hiyo, was stopped as "no progress":
		// troops boarding its transports woke the group each time (CvUnit::setTransportUnit), but the Hiyo's own cargo
		// did not change, so three boardings looked like three useless updates. One loop over the group per update.
		int iGroupCargo = 0;
		CLLNode<IDInfo>* pCargoNode = getGroup()->headUnitNode();
		while (pCargoNode != NULL)
		{
			CvUnit* pCargoLoopUnit = ::getUnit(pCargoNode->m_data);
			pCargoNode = getGroup()->nextUnitNode(pCargoNode);
			if (pCargoLoopUnit != NULL)
			{
				iGroupCargo += pCargoLoopUnit->getCargo();
			}
		}
		int iState[6] = { getX_INLINE() * 1000 + getY_INLINE(), movesLeft(), getDamage(),
			isMadeAttack() ? 1 : 0, getGroup()->getNumUnits(), iGroupCargo };
		bool bSame = (m_iWW2UpdateCount > 1);
		for (int iI = 0; iI < 6; iI++)
		{
			if (m_aiWW2LastState[iI] != iState[iI])
			{
				bSame = false;
			}
			m_aiWW2LastState[iI] = iState[iI];
		}
		m_iWW2SameCount = bSame ? m_iWW2SameCount + 1 : 0;
		int iNoProgress = GC.getDefineINT("WW2_AI_NO_PROGRESS");
		if (iNoProgress <= 0)
		{
			iNoProgress = 3;
		}
		if (m_iWW2SameCount >= iNoProgress)
		{
			AI_ww2StopLoop("no progress");
			return false;
		}
		if (m_iWW2UpdateCount > iCap)
		{
			AI_ww2StopLoop("loop stopped");
			return false;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 30): a ship or plane with a land unit's AI gets its own AI back. In the
	// build 29 test games two carriers (IJN Hiyo, game 2 turn 95; HMS Indefatigable, game 4 turn 94) had the land
	// AI "attack", which has nothing to do at sea: the carrier got no order, the loop guard stopped it, and it sat
	// idle for the rest of the game. The unit returns to its XML default AI (carrier sea for carriers) and one line
	// goes to Logs/WW2_Loops.log, with the AI it had, so the source can still be found. Plain integer checks.
	if (getDomainType() != DOMAIN_LAND && AI_getUnitAIType() != UNITAI_ICBM && !m_pUnitInfo->getUnitAIType(AI_getUnitAIType()) &&
		GET_PLAYER(getOwnerINLINE()).AI_unitAIDomainType(AI_getUnitAIType()) != getDomainType())
	{
		UnitAITypes eWW2DefaultAI = (UnitAITypes)m_pUnitInfo->getDefaultUnitAIType();
		if (eWW2DefaultAI != NO_UNITAI && eWW2DefaultAI != AI_getUnitAIType())
		{
			CvWString szOldAI;
			CvWString szNewAI;
			getUnitAIString(szOldAI, AI_getUnitAIType());
			getUnitAIString(szNewAI, eWW2DefaultAI);
			CvString szLine;
			szLine.Format("turn %d wrong-domain AI fixed: %S (%S -> %S, id %d) of %S at %d,%d, group of %d\n",
				GC.getGameINLINE().getGameTurn(), getName().GetCString(), szOldAI.GetCString(), szNewAI.GetCString(), getID(),
				GET_PLAYER(getOwnerINLINE()).getName(), getX_INLINE(), getY_INLINE(), getGroup()->getNumUnits());
			gDLL->logMsg("WW2_Loops.log", szLine);
			AI_setUnitAIType(eWW2DefaultAI);
			return false;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 29): Soviet sleep in autoruns. The Soviet army (the biggest of the game,
	// 160+ units near Hsinking) sits at peace until the USSR goes to war with Japan, yet its AI searched for targets and
	// paths every turn, which made autorun turns slow. Only in a light autorun (WW2_AUTORUN_ACTIVE, set by the autorun
	// Python for Start-Autorun.ps1 -Light; never in normal autoruns, human games or Ctrl+A) and only while WW2_AUTORUN_SOVIET_SLEEP is 1, a Soviet
	// land unit with no enemy within 2 tiles ends its turn here until the USSR is at war with Japan. Cities still build
	// and research. Plain integer checks per group; it ends by itself on the war declaration (logged once).
	if (AI_ww2SovietSleep())
	{
		return false;
	}

	// build 37 patches: the Three Alls, computer Japan's troops pillage Chinese land in north China as they pass
	if (ww2ThreeAllsPillage(this) && movesLeft() <= 0)
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): an Armored Truck with a passenger delivers it before any other order. The
	// passenger waits; the truck decides where it gets off.
	if (hasCargo() && isWW2GarrisonCarrier(getUnitType()) && !isWW2Helicopter(getUnitType()))
	{
		if (!AI_ww2CarryGarrison())
		{
			getGroup()->pushMission(MISSION_SKIP);
		}
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): SYDNEY's garrison does not leave
	if (AI_ww2FortressStay())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): Nationalist China's troops hold her capital and march to it while it is short
	if (AI_ww2KMTCapitalDefense())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 35): AI Japan's opening raids on Pearl Harbor and Force Z, first turn only
	if (AI_ww2OpeningStrikeMove())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 32): early helicopters and the Garrison aboard one have their own orders
	if (isWW2Helicopter(getUnitType()))
	{
		AI_ww2HelicopterMove();
		return false;
	}
	if (getTransportUnit() != NULL && isWW2GarrisonCarrier(getTransportUnit()->getUnitType()))
	{
		getGroup()->pushMission(MISSION_SKIP); // the helicopter or truck decides where it gets off
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): a lone Armored Truck resting in an own city takes a Garrison that city can
	// spare to one that lacks defenders; with nothing to carry it fights on as before
	if (isWW2GarrisonCarrier(getUnitType()) && plot()->isCity() && getGroup()->getNumUnits() == 1 && !hasMoved() && AI_ww2CarryGarrison())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 37): a fighter in a city that may fall this turn goes on air patrol, so it can
	// escape when the city falls (CvPlayer::doWW2PlaneFromCapturedCity); parked planes are lost with the city
	if (AI_ww2PatrolFallingCity())
	{
		return false;
	}

	// build 31: the British starting fleet withdraws to Addu
	if (AI_ww2FleetWithdraw())
	{
		return false;
	}

	// build 32: badly hurt units get out of a radioactive city
	if (AI_ww2LeaveFallout())
	{
		return false;
	}

	// build 32: Japan's garrisons in French Indochina stay there
	if (AI_ww2HoldIndochina())
	{
		return false;
	}

	// build 33: AI fighters based in a Fort (Munda) guard it from the air
	if (AI_ww2FortFighters())
	{
		return false;
	}

	// build 35: AI America's Buffalos on Midway stay there on air patrol until the battle is over
	if (AI_ww2MidwayBuffalos())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): a plane scouts Myitkyina for the joint attack
	if (AI_ww2ScoutBurmaTown())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): Allied bombers and fighters go to bases near Myitkyina while the quest runs
	if (AI_ww2BurmaAirMove())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): Allied fighters fly to Nationalist China's capital and guard it
	if (AI_ww2KMTCapitalFighters())
	{
		return false;
	}

	// allow python to handle it (build 31: not a ship of a task force; the script would pull it out of a port near Addu)
	if (getDomainType() != DOMAIN_SEA || GET_PLAYER(getOwnerINLINE()).AI_ww2TaskForceIndex(this) < 0)
	{
	CyUnit* pyUnit = new CyUnit(this);
	CyArgsList argsList;
	argsList.add(gDLL->getPythonIFace()->makePythonObject(pyUnit));	// pass in unit class
	long lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "AI_unitUpdate", argsList.makeFunctionArgs(), &lResult);
	delete pyUnit;	// python fxn must not hold on to this pointer
	if (lResult == 1)
	{
		return false;
	}
	}

	// WWII in the Pacific+ (Tigranes, build 29): AI Ko-hyoteki midget submarines come first, before any other AI
	// code can take them (the three midgets of the Tokyo event never attacked): a midget strikes a ship next to it,
	// boards a submarine in port, or waits. A submarine with a midget aboard takes it to a ship or port near by.
	if (AI_ww2MidgetAttack())
	{
		return false;
	}
	if (AI_ww2MidgetCarrierRaid())
	{
		return true;
	}

	// WWII in the Pacific+ (Tigranes, build 29): any AI land unit takes an empty enemy city it can reach in 3 turns
	if (AI_ww2GrabEmptyCity())
	{
		return false;
	}

	// WWII in the Pacific+ (build 25): AI Japan's opening draftees walk to Tokyo and fly to cities without a defender
	if (AI_ww2OpeningDraftee())
	{
		return false;
	}

	// WWII in the Pacific+ (build 25): AI Japan's veterans go home to upgrade
	if (AI_ww2VeteranHome())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): AI MacArthur is never at sea without a task force around his ship
	if (AI_ww2MacArthurShipHome())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 34): ferries, Australia - New Guinea and Pearl Harbor - Saipan
	if (AI_ww2FerryMove())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 27d): AI US shuttle transports, mainland ports <-> Pearl Harbor
	if (AI_ww2USShuttleMove())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 30): beachhead ships, surplus troops from crowded ports to a land front
	if (AI_ww2BeachheadMove())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 28): a loaded AI transport idle at sea goes home and unloads
	if (AI_ww2StuckTransportHome())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 24): AI task forces (CvWW2TaskForce.cpp). Members, their cargo and
	// planes, ferries and troops for them get their orders there; 0 = not concerned, 1 = done, 2 = group changed.
	{
		int iTaskForce = AI_ww2TaskForceUpdate();
		if (iTaskForce == 2)
		{
			return true;
		}
		if (iTaskForce == 1)
		{
			return false;
		}
	}

	// WWII in the Pacific+ (build 27b): AI Japan's Yamato and her escorts, and an escort on its way to her (CvWW2TaskForce.cpp)
	{
		int iYamato = AI_ww2YamatoHold();
		if (iYamato == 2)
		{
			return true;
		}
		if (iYamato == 1)
		{
			return false;
		}
	}

	// WWII in the Pacific+ (build 25): AI Japan's land stacks next to Manila or Batavia attack when strong enough
	if (AI_ww2OpeningAssault())
	{
		return false;
	}

	// WWII in the Pacific+ (build 28): guns in this group fire counter-battery at enemy guns next to them
	if (AI_ww2CounterBattery())
	{
		return true;
	}

	if (getDomainType() == DOMAIN_LAND)
	{
		if (plot()->isWater() && !canMoveAllTerrain())
		{
			getGroup()->pushMission(MISSION_SKIP);
			return false;
		}
		else
		{
			pTransportUnit = getTransportUnit();

			if (pTransportUnit != NULL)
			{
				if (pTransportUnit->getGroup()->hasMoved() || (pTransportUnit->getGroup()->headMissionQueueNode() != NULL))
				{
					getGroup()->pushMission(MISSION_SKIP);
					return false;
				}
			}
		}
	}

	// WWII in the Pacific+ (Tigranes, build 37): guns leave a city only with troops; big stacks take a medic along
	{
		int iGunEscort = AI_ww2GunEscort();
		if (iGunEscort == 2)
		{
			return true;
		}
		if (iGunEscort == 1)
		{
			return false;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 32): the AI USSR at war with Japan storms city after city
	if (AI_ww2StormMove())
	{
		return false;
	}

	// WWII in the Pacific+ (Tigranes, build 36): a lone battleship or carrier that has just attacked goes back to port
	if (isMadeAttack())
	{
		int iEscort = AI_ww2CapitalEscort(true);
		if (iEscort != 0)
		{
			return (iEscort == 2);
		}
	}

	if (AI_afterAttack())
	{
		return false;
	}

	if (getGroup()->isAutomated())
	{
		switch (getGroup()->getAutomateType())
		{
		case AUTOMATE_BUILD:
			if (AI_getUnitAIType() == UNITAI_WORKER)
			{
				AI_workerMove();
			}
			else if (AI_getUnitAIType() == UNITAI_WORKER_SEA)
			{
				AI_workerSeaMove();
			}
			else
			{
				FAssert(false);
			}
			break;

		case AUTOMATE_NETWORK:
			AI_networkAutomated();
			// XXX else wake up???
			break;

		case AUTOMATE_CITY:
			AI_cityAutomated();
			// XXX else wake up???
			break;

		case AUTOMATE_EXPLORE:
			switch (getDomainType())
			{
			case DOMAIN_SEA:
				AI_exploreSeaMove();
				break;

			case DOMAIN_AIR:
				// if we are cargo (on a carrier), hold if the carrier is not done moving yet
				pTransportUnit = getTransportUnit();
				if (pTransportUnit != NULL)
				{
					if (pTransportUnit->isAutomated() && pTransportUnit->canMove() && pTransportUnit->getGroup()->getActivityType() != ACTIVITY_HOLD)
					{
						getGroup()->pushMission(MISSION_SKIP);
						break;
					}
				}
				break;

			case DOMAIN_LAND:
				AI_exploreMove();
				break;

			default:
				FAssert(false);
				break;
			}
			
			// if we have air cargo (we are a carrier), and we done moving, explore with the aircraft as well
			if (hasCargo() && domainCargo() == DOMAIN_AIR && (!canMove() || getGroup()->getActivityType() == ACTIVITY_HOLD))
			{
				std::vector<CvUnit*> aCargoUnits;
				getCargoUnits(aCargoUnits);
				for (uint i = 0; i < aCargoUnits.size() && isAutomated(); ++i)
				{
					CvUnit* pCargoUnit = aCargoUnits[i];
					if (pCargoUnit->getDomainType() == DOMAIN_AIR)
					{
						if (pCargoUnit->canMove())
						{
							pCargoUnit->getGroup()->setAutomateType(AUTOMATE_EXPLORE);
							pCargoUnit->getGroup()->setActivityType(ACTIVITY_AWAKE);
						}
					}
				}
			}
			break;

		case AUTOMATE_RELIGION:
			if (AI_getUnitAIType() == UNITAI_MISSIONARY)
			{
				AI_missionaryMove();
			}
			break;

		default:
			FAssert(false);
			break;
		}
	
		// if no longer automated, then we want to bail
		return !getGroup()->isAutomated();
	}
	else
	{
		// WWII in the Pacific+ (build 30): the carrier with the Doolittle B-25s sails to the launch point east of Honshu and waits there
		if (AI_ww2DoolittleCarrierMove())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 35): the strike plan. Bombers and ships in range soften the one target city,
		// troops next to it wait while its defenses can still be brought down (AI_ww2StrikePlanMove).
		if (AI_ww2StrikePlanMove())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 31): the Commonwealth's troops gather and march in Burma and New Guinea.
		// China's named divisions march from Kunming, with General Stilwell.
		if (AI_ww2StilwellMove() || AI_ww2LandCampaignMove() || AI_ww2BurmaRosterStay())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 20): idle landing troops board a transport waiting in their city.
		if (AI_ww2BoardWaitingTransport())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 12): fly units out of an Air Transport city to where they are needed.
		if (AI_ww2Airlift())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 31): idle attack troops walk to the Air Transport city on their land.
		if (AI_ww2RallyToAirlift())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 14): destroyers sweep enemy mines, bombers lay them
		if (AI_ww2SweepMines())
		{
			return false;
		}
		if (AI_ww2LayMines())
		{
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 30): raiders (Hilfskreuzers, every Submarine I and II) raid alone,
		// whatever AI type they carry (see AI_ww2RaiderMove). A Hilfskreuzer from an older save or the map gets the
		// pirate AI; submarines keep theirs, so the AI's count of reserve ships and what its ports build do not change.
		if (getDomainType() == DOMAIN_SEA && isWW2Raider(this))
		{
			if (AI_getUnitAIType() != UNITAI_PIRATE_SEA && getUnitInfo().getDefaultUnitAIType() == UNITAI_PIRATE_SEA)
			{
				AI_setUnitAIType(UNITAI_PIRATE_SEA);
			}
			if (AI_ww2SpyFerry()) // build 32: a submarine on spy ferry duty
			{
				return false;
			}
			AI_ww2RaiderMove();
			return false;
		}

		// WWII in the Pacific+ (Tigranes, build 36): battleships and carriers outside a task force wait in port for an
		// escort, make short sorties, and seldom end a turn alone at sea; free destroyers and cruisers go to them.
		{
			int iEscort = AI_ww2CapitalEscort(false);
			if (iEscort != 0)
			{
				return (iEscort == 2);
			}
		}

		// WWII in the Pacific+ (Tigranes, build 36): a Great Spy waits for another Great Person, for a Golden Age
		if (AI_ww2GreatSpyGoldenAge())
		{
			return false;
		}

		switch (AI_getUnitAIType())
		{
		case UNITAI_UNKNOWN:
			getGroup()->pushMission(MISSION_SKIP);
			break;

		case UNITAI_ANIMAL:
			AI_animalMove();
			break;

		case UNITAI_SETTLE:
			AI_settleMove();
			break;

		case UNITAI_WORKER:
			AI_workerMove();
			break;

		case UNITAI_ATTACK:
			if (isBarbarian())
			{
				AI_barbAttackMove();
			}
			else
			{
				AI_attackMove();
			}
			break;

		case UNITAI_ATTACK_CITY:
			AI_attackCityMove();
			AI_ww2FinishIdleStackLog(); // WW2 build 19: adds what the stack did to its WW2_IdleStacks.log line
			break;

		case UNITAI_COLLATERAL:
			AI_collateralMove();
			break;

		case UNITAI_PILLAGE:
			AI_pillageMove();
			break;

		case UNITAI_RESERVE:
			AI_reserveMove();
			break;

		case UNITAI_COUNTER:
			AI_counterMove();
			break;

		case UNITAI_PARADROP:
			AI_paratrooperMove();
			break;

		case UNITAI_CITY_DEFENSE:
			AI_cityDefenseMove();
			break;

		case UNITAI_CITY_COUNTER:
		case UNITAI_CITY_SPECIAL:
			AI_cityDefenseExtraMove();
			break;

		case UNITAI_EXPLORE:
			AI_exploreMove();
			break;

		case UNITAI_MISSIONARY:
			AI_missionaryMove();
			break;

		case UNITAI_PROPHET:
			AI_prophetMove();
			break;

		case UNITAI_ARTIST:
			AI_artistMove();
			break;

		case UNITAI_SCIENTIST:
			AI_scientistMove();
			break;

		case UNITAI_GENERAL:
			AI_generalMove();
			break;

		case UNITAI_MERCHANT:
			AI_merchantMove();
			break;

		case UNITAI_ENGINEER:
			AI_engineerMove();
			break;

		case UNITAI_SPY:
			AI_spyMove();
			break;

		case UNITAI_ICBM:
			AI_ICBMMove();
			break;

		case UNITAI_WORKER_SEA:
			AI_workerSeaMove();
			break;

		case UNITAI_ATTACK_SEA:
			if (isBarbarian())
			{
				AI_barbAttackSeaMove();
			}
			else
			{
				AI_attackSeaMove();
			}
			break;

		case UNITAI_RESERVE_SEA:
			AI_reserveSeaMove();
			break;

		case UNITAI_ESCORT_SEA:
			AI_escortSeaMove();
			break;

		case UNITAI_EXPLORE_SEA:
			AI_exploreSeaMove();
			break;

		case UNITAI_ASSAULT_SEA:
			AI_assaultSeaMove();
			break;

		case UNITAI_SETTLER_SEA:
			AI_settlerSeaMove();
			break;

		case UNITAI_MISSIONARY_SEA:
			AI_missionarySeaMove();
			break;

		case UNITAI_SPY_SEA:
			AI_spySeaMove();
			break;

		case UNITAI_CARRIER_SEA:
			AI_carrierSeaMove();
			break;

		case UNITAI_MISSILE_CARRIER_SEA:
			AI_missileCarrierSeaMove();
			break;

		case UNITAI_PIRATE_SEA:
			AI_pirateSeaMove();
			break;

		case UNITAI_ATTACK_AIR:
			AI_attackAirMove();
			break;

		case UNITAI_DEFENSE_AIR:
			AI_defenseAirMove();
			break;

		case UNITAI_CARRIER_AIR:
			AI_carrierAirMove();
			break;

		case UNITAI_MISSILE_AIR:
			AI_missileAirMove();
			break;

		case UNITAI_ATTACK_CITY_LEMMING:
			AI_attackCityLemmingMove();
			break;

		default:
			FAssert(false);
			break;
		}
	}

	return false;
}


// Returns true if took an action or should wait to move later...
// WWII in the Pacific+ (Tigranes, build 29): see the Soviet sleep note in AI_update. True when the unit's group ends its turn.
bool CvUnitAI::AI_ww2SovietSleep()
{
	if (GC.getDefineINT("WW2_AUTORUN_ACTIVE") <= 0 || GC.getDefineINT("WW2_AUTORUN_SOVIET_SLEEP") <= 0)
	{
		return false;
	}
	if (getDomainType() != DOMAIN_LAND || isCargo())
	{
		return false;
	}
	static int s_iRussia = -2, s_iJapan = -2;
	if (s_iRussia == -2)
	{
		s_iRussia = GC.getInfoTypeForString("CIVILIZATION_RUSSIA", true);
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	if (s_iRussia < 0 || s_iJapan < 0 || GET_PLAYER(getOwnerINLINE()).getCivilizationType() != (CivilizationTypes)s_iRussia)
	{
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	bool bJapanAlive = false;
	bool bAtWar = false;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (kLoop.isAlive() && kLoop.getCivilizationType() == (CivilizationTypes)s_iJapan)
		{
			bJapanAlive = true;
			if (atWar(getTeam(), kLoop.getTeam()))
			{
				bAtWar = true;
			}
		}
	}
	// one log line per turn with the number of groups put to sleep, and one when the army wakes
	static int s_iLogTurn = -1, s_iAsleep = 0;
	static bool s_bWokeLogged = false;
	if (s_iLogTurn != iTurn)
	{
		if (s_iLogTurn >= 0 && s_iAsleep > 0)
		{
			CvString szLine;
			szLine.Format("turn %d: %d Soviet groups slept (autorun Soviet sleep, at peace with Japan)\n", s_iLogTurn, s_iAsleep);
			gDLL->logMsg("WW2_SovietSleep.log", szLine);
		}
		s_iLogTurn = iTurn;
		s_iAsleep = 0;
	}
	if (!bJapanAlive || bAtWar)
	{
		if (!s_bWokeLogged)
		{
			s_bWokeLogged = true;
			CvString szLine;
			szLine.Format("turn %d: the Soviet army wakes: %s\n", iTurn, bAtWar ? "the USSR is at war with Japan" : "Japan is gone");
			gDLL->logMsg("WW2_SovietSleep.log", szLine);
		}
		return false;
	}
	if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0)
	{
		return false;
	}
	s_iAsleep++;
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}


bool CvUnitAI::AI_follow()
{
	if (AI_followBombard())
	{
		return true;
	}

	if (AI_cityAttack(1, 65, true))
	{
		return true;
	}

	if (isEnemy(plot()->getTeam()))
	{
		if (canPillage(plot()) && !isWW2AIKeepImprovement(plot()->getImprovementType())) // WW2 build 19: keep Oil Wells
		{
			getGroup()->pushMission(MISSION_PILLAGE);
			return true;
		}
	}

	if (AI_anyAttack(1, 70, 2, true))
	{
		return true;
	}

	if (isFound())
	{
		if (area()->getBestFoundValue(getOwnerINLINE()) > 0)
		{
			if (AI_foundRange(FOUND_RANGE, true))
			{
				return true;
			}
		}
	}

	return false;
}


// XXX what if a unit gets stuck b/c of it's UnitAIType???
// XXX is this function costing us a lot? (it's recursive...)
void CvUnitAI::AI_upgrade()
{
	PROFILE_FUNC();

	FAssertMsg(!isHuman(), "isHuman did not return false as expected");
	FAssertMsg(AI_getUnitAIType() != NO_UNITAI, "AI_getUnitAIType() is not expected to be equal with NO_UNITAI");

	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	UnitAITypes eUnitAI = AI_getUnitAIType();
	CvArea* pArea = area();

	int iCurrentValue = kPlayer.AI_unitValue(getUnitType(), eUnitAI, pArea);
	
	for (int iPass = 0; iPass < 2; iPass++)
	{
		int iBestValue = 0;
		UnitTypes eBestUnit = NO_UNIT;

		for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			if ((iPass > 0) || GC.getUnitInfo((UnitTypes)iI).getUnitAIType(AI_getUnitAIType()))
			{
				int iNewValue = kPlayer.AI_unitValue(((UnitTypes)iI), eUnitAI, pArea);
				if ((iPass == 0 || iNewValue > 0) && iNewValue > iCurrentValue)
				{
					if (canUpgrade((UnitTypes)iI))
					{
						int iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Upgrade"));

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							eBestUnit = ((UnitTypes)iI);
						}
					}
				}
			}
		}

		if (eBestUnit != NO_UNIT)
		{
			upgrade(eBestUnit);
			doDelayedDeath();
			return;
		}
	}
}


void CvUnitAI::AI_promote()
{
	PROFILE_FUNC();

	PromotionTypes eBestPromotion;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	eBestPromotion = NO_PROMOTION;

	for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
	{
		if (canPromote((PromotionTypes)iI, -1))
		{
			iValue = AI_promotionValue((PromotionTypes)iI);

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				eBestPromotion = ((PromotionTypes)iI);
			}
		}
	}

	if (eBestPromotion != NO_PROMOTION)
	{
		promote(eBestPromotion, -1);
		AI_promote();
	}
}


int CvUnitAI::AI_groupFirstVal()
{
	switch (AI_getUnitAIType())
	{
	case UNITAI_UNKNOWN:
	case UNITAI_ANIMAL:
		FAssert(false);
		break;

	case UNITAI_SETTLE:
		return 21;
		break;

	case UNITAI_WORKER:
		return 20;
		break;

	case UNITAI_ATTACK:
		if (collateralDamage() > 0)
		{
			return 17;
		}
		else if (withdrawalProbability() > 0)
		{
			return 15;
		}
		else
		{
			return 13;
		}
		break;

	case UNITAI_ATTACK_CITY:
		if (bombardRate() > 0)
		{
			return 19;
		}
		else if (collateralDamage() > 0)
		{
			return 18;
		}
		else if (withdrawalProbability() > 0)
		{
			return 16;
		}
		else
		{
			return 14;
		}
		break;

	case UNITAI_COLLATERAL:
		return 7;
		break;

	case UNITAI_PILLAGE:
		return 12;
		break;

	case UNITAI_RESERVE:
		return 6;
		break;

	case UNITAI_COUNTER:
		return 5;
		break;

	case UNITAI_CITY_DEFENSE:
		return 3;
		break;

	case UNITAI_CITY_COUNTER:
		return 2;
		break;

	case UNITAI_CITY_SPECIAL:
		return 1;
		break;

	case UNITAI_PARADROP:
		return 4;
		break;

	case UNITAI_EXPLORE:
		return 8;
		break;

	case UNITAI_MISSIONARY:
		return 10;
		break;

	case UNITAI_PROPHET:
	case UNITAI_ARTIST:
	case UNITAI_SCIENTIST:
	case UNITAI_GENERAL:
	case UNITAI_MERCHANT:
	case UNITAI_ENGINEER:
		return 11;
		break;

	case UNITAI_SPY:
		return 9;
		break;

	case UNITAI_ICBM:
		break;

	case UNITAI_WORKER_SEA:
		return 8;
		break;

	case UNITAI_ATTACK_SEA:
		return 3;
		break;

	case UNITAI_RESERVE_SEA:
		return 2;
		break;

	case UNITAI_ESCORT_SEA:
		return 1;
		break;

	case UNITAI_EXPLORE_SEA:
		return 5;
		break;

	case UNITAI_ASSAULT_SEA:
		return 11;
		break;

	case UNITAI_SETTLER_SEA:
		return 9;
		break;

	case UNITAI_MISSIONARY_SEA:
		return 9;
		break;

	case UNITAI_SPY_SEA:
		return 10;
		break;

	case UNITAI_CARRIER_SEA:
		return 7;
		break;

	case UNITAI_MISSILE_CARRIER_SEA:
		return 6;
		break;

	case UNITAI_PIRATE_SEA:
		return 4;
		break;

	case UNITAI_ATTACK_AIR:
	case UNITAI_DEFENSE_AIR:
	case UNITAI_CARRIER_AIR:
	case UNITAI_MISSILE_AIR:
		break;

	case UNITAI_ATTACK_CITY_LEMMING:
		return 1;
		break;

	default:
		FAssert(false);
		break;
	}

	return 0;
}


int CvUnitAI::AI_groupSecondVal()
{
	return ((getDomainType() == DOMAIN_AIR) ? airBaseCombatStr() : baseCombatStr());
}


// Returns attack odds out of 100 (the higher, the better...)
// Withdrawal odds included in returned value
int CvUnitAI::AI_attackOdds(const CvPlot* pPlot, bool bPotentialEnemy) const
{
	CvUnit* pDefender;
	int iOurStrength;
	int iTheirStrength;
	int iOurFirepower;
	int iTheirFirepower;
	int iBaseOdds;
	int iStrengthFactor;
	int iDamageToUs;
	int iDamageToThem;
	int iNeededRoundsUs;
	int iNeededRoundsThem;
	int iHitLimitThem;

	pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, !bPotentialEnemy, bPotentialEnemy);

	if (pDefender == NULL)
	{
		// WW2 build 28: field artillery may not attack a defended tile with no enemy gun on it
		if (isWW2CounterBattery() && pPlot->getNumVisibleEnemyDefenders(this) > 0)
		{
			return 0;
		}
		return 100;
	}

	// WW2 build 36: a midget against a destroyer has a fixed chance (CvUnit::resolveCombat)
	const int iWW2MidgetWinPercent = getWW2MidgetWinPercentVs(pDefender);
	if (iWW2MidgetWinPercent >= 0)
	{
		return std::max(1, std::min(iWW2MidgetWinPercent, 99));
	}

	iOurStrength = ((getDomainType() == DOMAIN_AIR) ? airCurrCombatStr(NULL) : currCombatStr(NULL, NULL));
	iOurFirepower = ((getDomainType() == DOMAIN_AIR) ? iOurStrength : currFirepower(NULL, NULL));

	if (iOurStrength == 0)
	{
		return 1;
	}

	iTheirStrength = pDefender->currCombatStr(pPlot, this);
	iTheirFirepower = pDefender->currFirepower(pPlot, this);


	FAssert((iOurStrength + iTheirStrength) > 0);
	FAssert((iOurFirepower + iTheirFirepower) > 0);

	iBaseOdds = (100 * iOurStrength) / (iOurStrength + iTheirStrength);
	if (iBaseOdds == 0)
	{
		return 1;
	}

	iStrengthFactor = ((iOurFirepower + iTheirFirepower + 1) / 2);

	iDamageToUs = std::max(1,((GC.getDefineINT("COMBAT_DAMAGE") * (iTheirFirepower + iStrengthFactor)) / (iOurFirepower + iStrengthFactor)));
	iDamageToThem = std::max(1,((GC.getDefineINT("COMBAT_DAMAGE") * (iOurFirepower + iStrengthFactor)) / (iTheirFirepower + iStrengthFactor)));

	iHitLimitThem = pDefender->maxHitPoints() - ww2CombatLimitVs(pDefender);

	iNeededRoundsUs = (std::max(0, pDefender->currHitPoints() - iHitLimitThem) + iDamageToThem - 1 ) / iDamageToThem;
	iNeededRoundsThem = (std::max(0, currHitPoints()) + iDamageToUs - 1 ) / iDamageToUs;

	if (getDomainType() != DOMAIN_AIR)
	{
		iNeededRoundsUs = std::max(1, iNeededRoundsUs - (iBaseOdds * ((pDefender->immuneToFirstStrikes() ? 0 : (firstStrikes() + chanceFirstStrikes()/2))) / 100));
		iNeededRoundsThem = std::max(1, iNeededRoundsThem - ((100 - iBaseOdds) * ((immuneToFirstStrikes() ? 0 : (pDefender->firstStrikes() + pDefender->chanceFirstStrikes()/2))) / 100));
	}

	int iRoundsDiff = iNeededRoundsUs - iNeededRoundsThem;
	if (iRoundsDiff > 0)
	{
		iTheirStrength *= (1 + iRoundsDiff);
	}
	else
	{
		iOurStrength *= (1 - iRoundsDiff);
	}

	int iOdds = (((iOurStrength * 100) / (iOurStrength + iTheirStrength)));
	iOdds += ((100 - iOdds) * withdrawalProbability()) / 100;
	iOdds += GET_PLAYER(getOwnerINLINE()).AI_getAttackOddsChange();

	return std::max(1, std::min(iOdds, 99));
}


// Returns true if the unit found a build for this city...
bool CvUnitAI::AI_bestCityBuild(CvCity* pCity, CvPlot** ppBestPlot, BuildTypes* peBestBuild, CvPlot* pIgnorePlot, CvUnit* pUnit)
{
	PROFILE_FUNC();

	BuildTypes eBuild;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	BuildTypes eBestBuild = NO_BUILD;
	CvPlot* pBestPlot = NULL;

	
	for (int iPass = 0; iPass < 2; iPass++)
	{
		for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pLoopPlot = plotCity(pCity->getX_INLINE(), pCity->getY_INLINE(), iI);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot != pIgnorePlot)
					{
						if ((pLoopPlot->getImprovementType() == NO_IMPROVEMENT) || !(GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_SAFE_AUTOMATION) && !(pLoopPlot->getImprovementType() == (GC.getDefineINT("RUINS_IMPROVEMENT")))))
						{
							iValue = pCity->AI_getBestBuildValue(iI);
							// WW2 build 32: jobs on jungle, desert and tundra take longer, so they come later
							if (iValue > 0)
							{
								iValue = std::max(1, iValue * 100 / pLoopPlot->getWW2BuildTimePercent());
							}

							if (iValue > iBestValue)
							{
								eBuild = pCity->AI_getBestBuild(iI);
								FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

								if (eBuild != NO_BUILD)
								{
									if (0 == iPass)
									{
										iBestValue = iValue;
										pBestPlot = pLoopPlot;
										eBestBuild = eBuild;
									}
									else if (AI_canWW2Build(pLoopPlot, eBuild))
									{
										if (!(pLoopPlot->isVisibleEnemyUnit(this)))
										{
											int iPathTurns;
											if (generatePath(pLoopPlot, 0, true, &iPathTurns))
											{
												// XXX take advantage of range (warning... this could lead to some units doing nothing...)
												int iMaxWorkers = 1;
												if (getPathLastNode()->m_iData1 == 0)
												{
													iPathTurns++;
												}
												else if (iPathTurns <= 1)
												{
													iMaxWorkers = AI_calculatePlotWorkersNeeded(pLoopPlot, eBuild);										
												}
												if (pUnit != NULL)
												{
													if (pUnit->plot()->isCity() && iPathTurns == 1 && getPathLastNode()->m_iData1 > 0)
													{
														iMaxWorkers += 10;
													}
												}	
												if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) < iMaxWorkers)
												{
													//XXX this could be improved greatly by
													//looking at the real build time and other factors
													//when deciding whether to stack.
													iValue /= iPathTurns;

													iBestValue = iValue;
													pBestPlot = pLoopPlot;
													eBestBuild = eBuild;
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
		
		if (0 == iPass)
		{
			if (eBestBuild != NO_BUILD)
			{
				FAssert(pBestPlot != NULL);
				int iPathTurns;
				if ((generatePath(pBestPlot, 0, true, &iPathTurns)) && AI_canWW2Build(pBestPlot, eBestBuild)
					&& !(pBestPlot->isVisibleEnemyUnit(this)))
				{
					int iMaxWorkers = 1;
					if (pUnit != NULL)
					{
						if (pUnit->plot()->isCity())
						{
							iMaxWorkers += 10;
						}
					}	
					if (getPathLastNode()->m_iData1 == 0)
					{
						iPathTurns++;
					}
					else if (iPathTurns <= 1)
					{
						iMaxWorkers = AI_calculatePlotWorkersNeeded(pBestPlot, eBestBuild);										
					}
					int iWorkerCount = GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pBestPlot, MISSIONAI_BUILD, getGroup());
					if (iWorkerCount < iMaxWorkers)
					{
						//Good to go.
						break;
					}
				}
				eBestBuild = NO_BUILD;
				iBestValue = 0;
			}			
		}
	}
	
	if (NO_BUILD != eBestBuild)
	{
		FAssert(NULL != pBestPlot);
		if (ppBestPlot != NULL)
		{
			*ppBestPlot = pBestPlot;
		}
		if (peBestBuild != NULL)
		{
			*peBestBuild = eBestBuild;
		}
	}


	return (NO_BUILD != eBestBuild);
}


bool CvUnitAI::AI_isCityAIType() const
{
	return ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		      (AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
					(AI_getUnitAIType() == UNITAI_CITY_SPECIAL) ||
						(AI_getUnitAIType() == UNITAI_RESERVE));
}


int CvUnitAI::AI_getBirthmark() const
{
	return m_iBirthmark;
}


void CvUnitAI::AI_setBirthmark(int iNewValue)
{
	m_iBirthmark = iNewValue;
	if (AI_getUnitAIType() == UNITAI_EXPLORE_SEA)
	{
		if (GC.getGame().circumnavigationAvailable())
		{
			m_iBirthmark -= m_iBirthmark % 4;
			int iExplorerCount = GET_PLAYER(getOwnerINLINE()).AI_getNumAIUnits(UNITAI_EXPLORE_SEA);
			iExplorerCount += getOwnerINLINE() % 4;
			if (GC.getMap().isWrapX())
			{
				if ((iExplorerCount % 2) == 1)
				{
					m_iBirthmark += 1;
				}
			}
			if (GC.getMap().isWrapY())
			{
				if (!GC.getMap().isWrapX())
				{
					iExplorerCount *= 2;
				}
					
				if (((iExplorerCount >> 1) % 2) == 1)
				{
					m_iBirthmark += 2;
				}
			}
		}
	}
}


UnitAITypes CvUnitAI::AI_getUnitAIType() const
{
	return m_eUnitAIType;
}


// XXX make sure this gets called...
void CvUnitAI::AI_setUnitAIType(UnitAITypes eNewValue)
{
	FAssertMsg(eNewValue != NO_UNITAI, "NewValue is not assigned a valid value");

	if (AI_getUnitAIType() != eNewValue)
	{
		area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), -1);
		GET_PLAYER(getOwnerINLINE()).AI_changeNumAIUnits(AI_getUnitAIType(), -1);

		m_eUnitAIType = eNewValue;

		area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), 1);
		GET_PLAYER(getOwnerINLINE()).AI_changeNumAIUnits(AI_getUnitAIType(), 1);

		joinGroup(NULL);
	}
}

int CvUnitAI::AI_sacrificeValue(const CvPlot* pPlot) const
{
    int iValue;
    int iCollateralDamageValue = 0;
    if (pPlot != NULL)
    {
        int iPossibleTargets = std::min((pPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits());

        if (iPossibleTargets > 0)
        {
            iCollateralDamageValue = collateralDamage();
            iCollateralDamageValue += std::max(0, iCollateralDamageValue - 100);
            iCollateralDamageValue *= iPossibleTargets;
            iCollateralDamageValue /= 5;
        }
    }

	if (getDomainType() == DOMAIN_AIR) 
	{
		iValue = 128 * (100 + currInterceptionProbability());
		if (m_pUnitInfo->getNukeRange() != -1)
		{
			iValue += 25000;
		}
		iValue /= std::max(1, (1 + m_pUnitInfo->getProductionCost()));
		iValue *= (maxHitPoints() - getDamage());
		iValue /= 100;
	} 
	else 
	{
		iValue  = 128 * (currEffectiveStr(pPlot, ((pPlot == NULL) ? NULL : this)));
		iValue *= (100 + iCollateralDamageValue);
		iValue /= (100 + cityDefenseModifier());
		iValue *= (100 + withdrawalProbability());		
		iValue /= std::max(1, (1 + m_pUnitInfo->getProductionCost()));
		iValue /= (10 + getExperience());

		if (m_pUnitInfo->getCombatLimit() < 100)
		{
			iValue *= 150;
			iValue /= 100;
		}
	}

    return iValue;
}

// Protected Functions...

void CvUnitAI::AI_animalMove()
{
	PROFILE_FUNC();

	if (GC.getGameINLINE().getSorenRandNum(100, "Animal Attack") < GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAnimalAttackProb())
	{
		if (AI_anyAttack(1, 0))
		{
			return;
		}
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_settleMove()
{
	PROFILE_FUNC();

	if (GET_PLAYER(getOwnerINLINE()).getNumCities() == 0)
	{
		if (canFound(plot()))
		{
			getGroup()->pushMission(MISSION_FOUND);
			return;
		}
	}
	
	int iDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3);
	
	if (iDanger > 0)
	{
		if ((plot()->getOwnerINLINE() == getOwnerINLINE()) || (iDanger > 2))
		{
			joinGroup(NULL);
			if (AI_retreatToCity())
			{
				return;
			}
			if (AI_safety())
			{
				return;
			}
			getGroup()->pushMission(MISSION_SKIP);
		}
	}

	int iAreaBestFoundValue = 0;
	int iOtherBestFoundValue = 0;

	for (int iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
		if (pCitySitePlot->getArea() == getArea())
		{
			if (plot() == pCitySitePlot)
			{
				if (canFound(plot()))
				{
					getGroup()->pushMission(MISSION_FOUND);
					return;					
				}
			}
			iAreaBestFoundValue = std::max(iAreaBestFoundValue, pCitySitePlot->getFoundValue(getOwnerINLINE()));

		}
		else
		{
			iOtherBestFoundValue = std::max(iOtherBestFoundValue, pCitySitePlot->getFoundValue(getOwnerINLINE()));
		}
	}
	
	if ((iAreaBestFoundValue == 0) && (iOtherBestFoundValue == 0))
	{
		if ((GC.getGame().getGameTurn() - getGameTurnCreated()) > 20)
		{
			if (NULL != getTransportUnit())
			{
				getTransportUnit()->unloadAll();
			}

			if (NULL == getTransportUnit())
			{
				//may seem wasteful, but settlers confuse the AI.
				scrap();
				return;
			}
		}
	}
	
	if ((iOtherBestFoundValue * 100) > (iAreaBestFoundValue * 110))
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, NO_UNITAI, -1, -1, -1, 0, MOVE_SAFE_TERRITORY))
			{
				return;
			}
		}
	}
	
	if ((iAreaBestFoundValue > 0) && plot()->isBestAdjacentFound(getOwnerINLINE()))
	{
		if (canFound(plot()))
		{
			getGroup()->pushMission(MISSION_FOUND);
			return;
		}
	}

	if (!GC.getGameINLINE().isOption(GAMEOPTION_ALWAYS_PEACE) && !GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) && !getGroup()->canDefend())
	{
		if (AI_retreatToCity())
		{
			return;
		}
	}

	if (plot()->isCity() && (plot()->getOwnerINLINE() == getOwnerINLINE()))
	{
		if ((GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()) > 0) 
			&& (GC.getGameINLINE().getMaxCityElimination() > 0))
		{
			if (getGroup()->getNumUnits() < 3)
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}
	}

	if (iAreaBestFoundValue > 0)
	{
		if (AI_found())
		{
			return;
		}
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, NO_UNITAI, -1, -1, -1, 0, MOVE_NO_ENEMY_TERRITORY))
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_workerMove()
{
	PROFILE_FUNC();
	
	CvCity* pCity;
	bool bCanRoute;
	bool bNextCity;

	bCanRoute = canBuildRoute();
	bNextCity = false;

	// XXX could be trouble...
	if (plot()->getOwnerINLINE() != getOwnerINLINE())
	{
		if (AI_retreatToCity())
		{
			return;
		}
	}

	if (AI_ww2CleanCity()) // build 32: before the danger check, since a threatened worker only waits in the city
	{
		return;
	}

	if (AI_ww2PowBarracks())
	{
		return;
	}

	if (!isHuman())
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, 2, -1, -1, 0, MOVE_SAFE_TERRITORY))
			{
				return;
			}
		}
	}

	// WWII in the Pacific+ (Tigranes, build 18): armed workers (Seabees, strength 8) can defend, but they still
	// retreat from a threat unless a real (non-worker) defender escorts them. Unarmed workers behave as before.
	bool bWW2Escorted = false;
	{
		CLLNode<IDInfo>* pWW2Node = getGroup()->headUnitNode();
		while (pWW2Node != NULL)
		{
			CvUnit* pWW2Unit = ::getUnit(pWW2Node->m_data);
			pWW2Node = getGroup()->nextUnitNode(pWW2Node);
			if (pWW2Unit != NULL && pWW2Unit->canDefend() && pWW2Unit->AI_getUnitAIType() != UNITAI_WORKER)
			{
				bWW2Escorted = true;
				break;
			}
		}
	}
    if (!bWW2Escorted)
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_isPlotThreatened(plot(), 2))
		{
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	if (bCanRoute)
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
		{
			BonusTypes eNonObsoleteBonus = plot()->getNonObsoleteBonusType(getTeam());
			if (NO_BONUS != eNonObsoleteBonus)
			{
				if (!(plot()->isConnectedToCapital()))
				{
					ImprovementTypes eImprovement = plot()->getImprovementType();
					if (NO_IMPROVEMENT != eImprovement && GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
					{
						if (AI_connectPlot(plot()))
						{
							return;
						}
					}
				}
			}
		}
	}
	
	CvPlot* pBestBonusPlot = NULL;
	BuildTypes eBestBonusBuild = NO_BUILD;
	int iBestBonusValue = 0; 

    if (AI_improveBonus(25, &pBestBonusPlot, &eBestBonusBuild, &iBestBonusValue))
	{
		return;
	}

	if (bCanRoute && !isBarbarian())
	{
		if (AI_connectCity())
		{
			return;
		}
	}

	pCity = NULL;

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		pCity = plot()->getPlotCity();
		if (pCity == NULL)
		{
			pCity = plot()->getWorkingCity();
		}
	}
	
	
//	if (pCity != NULL)
//	{
//		bool bMoreBuilds = false;
//		for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
//		{
//			CvPlot* pLoopPlot = plotCity(getX_INLINE(), getY_INLINE(), iI);
//			if ((iI != CITY_HOME_PLOT) && (pLoopPlot != NULL))
//			{
//				if (pLoopPlot->getWorkingCity() == pCity)
//				{
//					if (pLoopPlot->isBeingWorked())
//					{
//						if (pLoopPlot->getImprovementType() == NO_IMPROVEMENT)
//						{
//							if (pCity->AI_getBestBuildValue(iI) > 0)
//							{
//								ImprovementTypes eImprovement;
//								eImprovement = (ImprovementTypes)GC.getBuildInfo((BuildTypes)pCity->AI_getBestBuild(iI)).getImprovement();
//								if (eImprovement != NO_IMPROVEMENT)
//								{
//									bMoreBuilds = true;
//									break;
//								}
//							}
//						}
//					}
//				}
//			}
//		}
//		
//		if (bMoreBuilds)
//		{
//			if (AI_improveCity(pCity))
//			{
//				return;
//			}
//		}
//	}
	if (pCity != NULL)
	{
		if ((pCity->AI_getWorkersNeeded() > 0) && (plot()->isCity() || (pCity->AI_getWorkersNeeded() < ((1 + pCity->AI_getWorkersHave() * 2) / 3))))
		{
			if (AI_improveCity(pCity))
			{
				return;
			}
		}
	}
	
	if (AI_improveLocalPlot(2, pCity))
	{
		return;		
	}
	
	bool bBuildFort = false;
	
	if (GC.getGame().getSorenRandNum(5, "AI Worker build Fort with Priority"))
	{
		bool bCanal = ((100 * area()->getNumCities()) / std::max(1, GC.getGame().getNumCities()) < 85);
		CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
		bool bAirbase = false;
		bAirbase = (kPlayer.AI_totalUnitAIs(UNITAI_PARADROP) || kPlayer.AI_totalUnitAIs(UNITAI_ATTACK_AIR) || kPlayer.AI_totalUnitAIs(UNITAI_MISSILE_AIR));
		
		if (bCanal || bAirbase)
		{
			if (AI_fortTerritory(bCanal, bAirbase))
			{
				return;
			}
		}
		bBuildFort = true;
	}

	
	if (bCanRoute && isBarbarian())
	{
		if (AI_connectCity())
		{
			return;
		}
	}

	if (AI_ww2BuildRadar(false)) // WW2 build 33: a front-line city gets its Radar Station before more Farms and Mines
	{
		return;
	}

	if ((pCity == NULL) || (pCity->AI_getWorkersNeeded() == 0) || ((pCity->AI_getWorkersHave() > (pCity->AI_getWorkersNeeded() + 1))))
	{
		if ((pBestBonusPlot != NULL) && (iBestBonusValue >= 15))
		{
			if (AI_improvePlot(pBestBonusPlot, eBestBonusBuild))
			{
				return;
			}
		}

//		if (pCity == NULL)
//		{
//			pCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), getOwnerINLINE()); // XXX do team???
//		}

		if (AI_nextCityToImprove(pCity))
		{
			return;
		}

		bNextCity = true;
	}

	if (pBestBonusPlot != NULL)
	{
		if (AI_improvePlot(pBestBonusPlot, eBestBonusBuild))
		{
			return;
		}
	}
		
	if (pCity != NULL)
	{
		if (AI_improveCity(pCity))
		{
			return;
		}
	}

	if (!bNextCity)
	{
		if (AI_nextCityToImprove(pCity))
		{
			return;
		}
	}

	if (bCanRoute)
	{
		if (AI_routeTerritory(true))
		{
			return;
		}

		if (AI_connectBonus(false))
		{
			return;
		}

		if (AI_routeCity())
		{
			return;
		}
	}

	if (AI_irrigateTerritory())
	{
		return;
	}
	
	if (!bBuildFort)
	{
		bool bCanal = ((100 * area()->getNumCities()) / std::max(1, GC.getGame().getNumCities()) < 85);
		CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
		bool bAirbase = false;
		bAirbase = (kPlayer.AI_totalUnitAIs(UNITAI_PARADROP) || kPlayer.AI_totalUnitAIs(UNITAI_ATTACK_AIR) || kPlayer.AI_totalUnitAIs(UNITAI_MISSILE_AIR));
		
		if (bCanal || bAirbase)
		{
			if (AI_fortTerritory(bCanal, bAirbase))
			{
				return;
			}
		}
	}

	if (AI_ww2BuildRadar(true)) // WW2 build 32
	{
		return;
	}

	if (bCanRoute)
	{
		if (AI_routeTerritory())
		{
			return;
		}
	}

	if (!isHuman() || (isAutomated() && GET_TEAM(getTeam()).getAtWarCount(true) == 0))
	{
		if (!isHuman() || (getGameTurnCreated() < GC.getGame().getGameTurn()))
		{
			if (AI_nextCityToImproveAirlift())
			{
				return;
			}
		}
		if (!isHuman())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, NO_UNITAI, -1, -1, -1, -1, MOVE_SAFE_TERRITORY))
			{
				return;
			}
		}
	}
	
	if (AI_improveLocalPlot(3, NULL))
	{
		return;		
	}

	// build 36: a freed Allied POW (a Laborer with the name Repats) is never disbanded for want of work
	if (!(isHuman()) && (AI_getUnitAIType() == UNITAI_WORKER) && getNameNoDesc().empty())
	{			
		if (GC.getGameINLINE().getElapsedGameTurns() > 10)
		{
			if (GET_PLAYER(getOwnerINLINE()).AI_totalUnitAIs(UNITAI_WORKER) > GET_PLAYER(getOwnerINLINE()).getNumCities())
			{
				if (GET_PLAYER(getOwnerINLINE()).calculateUnitCost() > 0)
				{
					scrap();
					return;
				}
			}
		}
	}

	if (AI_retreatToCity(false, true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_barbAttackMove()
{
	PROFILE_FUNC();

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (plot()->isGoody())
	{
		if (plot()->plotCount(PUF_isUnitAIType, UNITAI_ATTACK, -1, getOwnerINLINE()) == 1)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	if (GC.getGameINLINE().getSorenRandNum(2, "AI Barb") == 0)
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}

	if (AI_anyAttack(1, 20))
	{
		return;
	}	

	if (GC.getGameINLINE().isOption(GAMEOPTION_RAGING_BARBARIANS))
	{
		if (AI_pillageRange(4))
		{
			return;
		}

		if (AI_cityAttack(3, 10))
		{
			return;
		}

		if (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE)
		{
			if (AI_targetCity())
			{
				return;
			}
		}
	}
	else if (GC.getGameINLINE().getNumCivCities() > (GC.getGameINLINE().countCivPlayersAlive() * 3))
	{
		if (AI_cityAttack(1, 15))
		{
			return;
		}

		if (AI_pillageRange(3))
		{
			return;
		}

		if (AI_cityAttack(2, 10))
		{
			return;
		}

		if (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE)
		{
			if (AI_targetCity())
			{
				return;
			}
		}
	}
	else if (GC.getGameINLINE().getNumCivCities() > (GC.getGameINLINE().countCivPlayersAlive() * 2))
	{
		if (AI_pillageRange(2))
		{
			return;
		}

		if (AI_cityAttack(1, 10))
		{
			return;
		}
	}
	
	if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 1))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_guardCity(false, true, 2))
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_attackMove()
{
	PROFILE_FUNC();
	bool bDanger = (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3) > 0);
	{
		PROFILE("CvUnitAI::AI_attackMove() 1");

		if (AI_guardCity(true))
		{
			return;
		}

		if (AI_heal(30, 1))
		{
			return;
		}
		
		if (!bDanger)
		{
			if (AI_group(UNITAI_SETTLE, 1, -1, -1, false, false, false, 3, true))
			{
				return;
			}

			if (AI_group(UNITAI_SETTLE, 2, -1, -1, false, false, false, 3, true))
			{
				return;
			}
		}

		if (AI_guardCityAirlift())
		{
			return;
		}

		if (AI_guardCity(false, true, 1))
		{
			return;
		}

		//join any city attacks in progress
		if (plot()->getOwnerINLINE() != getOwnerINLINE())
		{
			if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 1, true, true))
			{
				return;
			}
		}
		
		AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
        if (plot()->isCity())
        {
            if (plot()->getOwnerINLINE() == getOwnerINLINE())
            {
                if ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST))
                {
                    if (AI_offensiveAirlift())
                    {
                        return;
                    }
                }
            }
        }
		
		if (bDanger)
		{
			if (AI_cityAttack(1, 55))
			{
				return;
			}

			if (AI_anyAttack(1, 65))
			{
				return;
			}

			if (collateralDamage() > 0)
			{
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
				// RevolutionDCM - ranged bombardment AI
				// In theory trebs can be set to UNITAI_ATTACK
				// Dale - RB: Field Bombard START
				if (AI_RbombardUnit(1, 50, 3, 1, 120))
				{
					return;
				}
				// RevolutionDCM - end
/************************************************************************************************/
/*  DCM											END												*/
/************************************************************************************************/

				if (AI_anyAttack(1, 45, 3))
				{
					return;
				}
			}
		}

		if (!noDefensiveBonus())
		{
			if (AI_guardCity(false, false))
			{
				return;
			}
		}

		// WWII in the Pacific+ (Tigranes, build 27): an enemy Fort within 3 tiles, empty or on good odds
		if (AI_ww2FortTarget())
		{
			return;
		}

		// WWII in the Pacific+ (Tigranes, build 17): take an empty enemy Fort or Radar Station nearby
		if (AI_ww2CaptureClaim(2))
		{
			return;
		}
		
		if (!bDanger)
		{
			if (plot()->getOwnerINLINE() == getOwnerINLINE())
			{
				if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, 3, -1, -1, -1, MOVE_SAFE_TERRITORY, 3))
				{
					return;
				}

				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, 2, -1, -1, MOVE_SAFE_TERRITORY, 4))
				{
					return;
				}

				if (GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_GROUP) > 0)
				{
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
		}
		
		if (bDanger)
		{
			if (AI_pillageRange(1, 20))
			{
				return;
			}

			if (AI_cityAttack(1, 35))
			{
				return;
			}

			if (AI_anyAttack(1, 45))
			{
				return;
			}

			if (AI_pillageRange(3, 20))
			{
				return;
			}
			
			if (AI_choke(1))
			{
				return;
			}
		}

		if (AI_goody(3))
		{
			return;
		}

		if (AI_anyAttack(1, 70))
		{
			return;
		}
	}

	{
		PROFILE("CvUnitAI::AI_attackMove() 2");

		if (bDanger)
		{
			if (AI_cityAttack(4, 30))
			{
				return;
			}

			if (AI_anyAttack(2, 40))
			{
				return;
			}
		}

		if (!isEnemy(plot()->getTeam()))
		{
			if (AI_heal())
			{
				return;
			}
		}

		if ((GET_PLAYER(getOwnerINLINE()).AI_getNumAIUnits(UNITAI_CITY_DEFENSE) > 0) || (GET_TEAM(getTeam()).getAtWarCount(true) > 0))
		{
				if (AI_group(UNITAI_ATTACK_CITY, /*iMaxGroup*/ 1, /*iMaxOwnUnitAI*/ 1, -1, true, true, true, /*iMaxPath*/ 5))
				{
					return;
				}

			if (AI_group(UNITAI_ATTACK, /*iMaxGroup*/ 1, /*iMaxOwnUnitAI*/ 1, -1, true, true, false, /*iMaxPath*/ 4))
			{
				return;
			}
			
			if ((getMoves() > 1) && GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_FASTMOVERS))
			{
				if (AI_group(UNITAI_ATTACK, /*iMaxGroup*/ 4, /*iMaxOwnUnitAI*/ 1, -1, true, false, false, /*iMaxPath*/ 3))
				{
					return;
				}
			}
		}

		if (area()->getAreaAIType(getTeam()) != AREAAI_OFFENSIVE)
		{
			if (area()->getCitiesPerPlayer(BARBARIAN_PLAYER) > 0)
			{
				if (AI_targetBarbCity())
				{
					return;
				}
			}
		}
		else
		{
			if (getGroup()->getNumUnits() > 1)
			{
				if (AI_targetCity())
				{
					return;
				}
			}
		}

		if (AI_guardCity(false, true, 3))
		{
			return;
		}

		if ((GET_PLAYER(getOwnerINLINE()).getNumCities() > 1) && (getGroup()->getNumUnits() == 1))
		{
			if (area()->getAreaAIType(getTeam()) != AREAAI_DEFENSIVE)
			{
				if (area()->getNumUnrevealedTiles(getTeam()) > 0)
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_areaMissionAIs(area(), MISSIONAI_EXPLORE, getGroup()) < (GET_PLAYER(getOwnerINLINE()).AI_neededExplorers(area()) + 1))
					{
						if (AI_exploreRange(3))
						{
							return;
						}

						if (AI_explore())
						{
							return;
						}
					}
				}
			}
		}

		if (AI_protect(35))
		{
			return;
		}

		if (AI_offensiveAirlift())
		{
			return;
		}

		if (AI_defend())
		{
			return;
		}

		if (AI_travelToUpgradeCity())
		{
			return;
		}

		if (AI_patrol())
		{
			return;
		}

		if (AI_retreatToCity())
		{
			return;
		}

		if (AI_safety())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_paratrooperMove()
{
	PROFILE_FUNC();

	{
		PROFILE("CvUnitAI::AI_paratrooperMove()");
		bool bHostile = (plot()->isOwned() && isPotentialEnemy(plot()->getTeam()));
		if (!bHostile)
		{
			if (AI_guardCity(true))
			{
				return;
			}
			
			if (plot()->getTeam() == getTeam())
			{
				if (plot()->isCity())
				{
					if (AI_heal(30, 1))
					{
						return;
					}
				}
				
				AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
				bool bLandWar = ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));		
				if (!bLandWar)
				{
					if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, 0, MOVE_SAFE_TERRITORY, 4))
					{
						return;
					}
				}
			}

			if (AI_guardCity(false, true, 1))
			{
				return;
			}
		}

		if (AI_cityAttack(1, 45))
		{
			return;
		}
		
		if (AI_anyAttack(1, 55))
		{
			return;
		}
		
		if (!bHostile)
		{
			if (AI_paradrop(getDropRange()))
			{
				return;
			}
		
			if (AI_offensiveAirlift())
			{
				return;
			}
		
			if (AI_moveToStagingCity())
			{
				return;
			}
			
			if (AI_guardFort(true))
			{
				return;
			}
	
			if (AI_guardCityAirlift())
			{
				return;
			}
		}

		if (collateralDamage() > 0)
		{
			if (AI_anyAttack(1, 45, 3))
			{
				return;
			}
		}

		if (AI_pillageRange(1, 15))
		{
			return;
		}
		
		if (bHostile)
		{
			if (AI_choke(1))
			{
				return;
			}
		}
		
		if (AI_heal())
		{
			return;
		}

		if (AI_retreatToCity())
		{
			return;
		}

		if (AI_protect(35))
		{
			return;
		}

		if (AI_safety())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


// WW2 build 19: the idle-stack log line (build 18) is held here and finished after the move, so it also says
// what the stack did that turn: moved (and where to), split (units left the group, e.g. to heal), or stayed,
// with the group's next mission and activity. Strings and a few integers; no search, nothing decided from it.
static CvString s_szWW2IdleLine;
static int s_iWW2IdleUnits = 0;
static int s_iWW2IdleX = -1;
static int s_iWW2IdleY = -1;
static bool s_bWW2IdlePending = false;
static bool s_bWW2IdleRest = false; // build 19: the stack rested this turn (phase 3)

void CvUnitAI::AI_ww2FinishIdleStackLog()
{
	bool bRested = s_bWW2IdleRest;
	s_bWW2IdleRest = false;
	if (!s_bWW2IdlePending)
	{
		return;
	}
	s_bWW2IdlePending = false;
	CvSelectionGroup* pGroup = getGroup();
	int iUnitsNow = (pGroup != NULL) ? pGroup->getNumUnits() : 0;
	bool bMoved = (getX_INLINE() != s_iWW2IdleX || getY_INLINE() != s_iWW2IdleY);
	const char* szDid = bMoved ? "moved" : ((iUnitsNow < s_iWW2IdleUnits) ? "split" : (bRested ? "rested" : "stayed"));
	int iMission = -1;
	int iMissionX = -1;
	int iMissionY = -1;
	if (pGroup != NULL && pGroup->getLengthMissionQueue() > 0)
	{
		iMission = pGroup->getMissionType(0);
		iMissionX = pGroup->getMissionData1(0);
		iMissionY = pGroup->getMissionData2(0);
	}
	CvString szEnd;
	szEnd.Format(" | did %s now %d,%d groupUnits %d mission %d (%d,%d) activity %d\n", szDid, getX_INLINE(), getY_INLINE(), iUnitsNow,
		iMission, iMissionX, iMissionY, (pGroup != NULL) ? (int)pGroup->getActivityType() : -1);
	CvString szLine = s_szWW2IdleLine;
	if (!szLine.empty() && szLine[szLine.length() - 1] == '\n')
	{
		szLine.erase(szLine.length() - 1);
	}
	szLine += szEnd;
	gDLL->logMsg("WW2_IdleStacks.log", szLine);
}

// WW2 build 25: set only around one AI_targetCity call in AI_attackCityMove
static CvCity* s_pWW2TargetOverride = NULL;

/* WWII in the Pacific+ (build 25), all AI players: a city-attack stack ready to attack that is more than      */
/* WW2_AI_NEARBY_TARGET_RANGE (8) tiles from its area's target city attacks an enemy city within 8 tiles of    */
/* itself first: one of the 20 objectives (WW2_GIFT_NEVER_CITIES) first, then the one with fewest defenders    */
/* seen. Only when the stack has at least twice as many units as the defenders seen. The choice is kept until  */
/* the city is taken, lost from sight of the rule (too far, another area) or the stack shrinks below 4 units,  */
/* so the stack does not turn back and forth. (Build 19: a Soviet stack of 163 walked past Harbin.)          */
/* One line in WW2_NearbyTarget.log for each new choice. Cost: one pass over the enemy cities per such stack  */
/* per turn; the path search that follows replaces the one to the far target, it is not an extra one.        */
CvCity* CvUnitAI::AI_ww2NearbyTarget()
{
	if (isHuman() || getDomainType() != DOMAIN_LAND || isCargo() || getGroup()->getNumUnits() < 4)
	{
		return NULL;
	}
	CvCity* pAreaTarget = area()->getTargetCity(getOwnerINLINE());
	int iRange = GC.getDefineINT("WW2_AI_NEARBY_TARGET_RANGE");
	if (iRange <= 0)
	{
		iRange = 8;
	}
	if (pAreaTarget == NULL || stepDistance(getX_INLINE(), getY_INLINE(), pAreaTarget->getX_INLINE(), pAreaTarget->getY_INLINE()) <= iRange)
	{
		return NULL;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iGroup = getGroup()->getID();
	int iUnits = getGroup()->getNumUnits();
	// the target chosen earlier, while it still holds
	int iKept = kOwner.AI_ww2NearbyTarget(iGroup);
	if (iKept >= 0)
	{
		CvPlot* pKept = GC.getMapINLINE().plotByIndexINLINE(iKept);
		CvCity* pKeptCity = (pKept != NULL) ? pKept->getPlotCity() : NULL;
		if (pKeptCity != NULL && pKeptCity->area() == area() && atWar(pKeptCity->getTeam(), getTeam())
			&& plotDistance(getX_INLINE(), getY_INLINE(), pKeptCity->getX_INLINE(), pKeptCity->getY_INLINE()) <= iRange + 4)
		{
			return pKeptCity;
		}
		kOwner.AI_ww2SetNearbyTarget(iGroup, -1);
	}
	static std::vector<int> s_aiObjectives;
	static bool s_bObjectivesRead = false;
	if (!s_bObjectivesRead)
	{
		s_bObjectivesRead = true;
		const char* szList = GC.getDefineSTRING("WW2_GIFT_NEVER_CITIES");
		while (szList != NULL && *szList != 0)
		{
			int iX = -1, iY = -1;
			if (sscanf(szList, "%d,%d", &iX, &iY) == 2 && GC.getMapINLINE().plot(iX, iY) != NULL)
			{
				s_aiObjectives.push_back(GC.getMapINLINE().plotNumINLINE(iX, iY));
			}
			szList = strchr(szList, ';');
			if (szList != NULL)
			{
				szList++;
			}
		}
	}
	CvCity* pBest = NULL;
	int iBestValue = MIN_INT;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pCity = kEnemy.firstCity(&iLoop); pCity != NULL; pCity = kEnemy.nextCity(&iLoop))
		{
			int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE());
			if (iDistance > iRange || pCity == pAreaTarget || pCity->area() != area() || !pCity->isRevealed(getTeam(), false))
			{
				continue;
			}
			int iDefenders = pCity->plot()->getNumVisibleEnemyDefenders(this);
			if (iUnits < 2 * iDefenders)
			{
				continue;
			}
			int iValue = -100 * iDefenders - iDistance;
			if (std::find(s_aiObjectives.begin(), s_aiObjectives.end(), GC.getMapINLINE().plotNumINLINE(pCity->getX_INLINE(), pCity->getY_INLINE())) != s_aiObjectives.end())
			{
				iValue += 100000;
			}
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBest = pCity;
			}
		}
	}
	if (pBest != NULL)
	{
		kOwner.AI_ww2SetNearbyTarget(iGroup, GC.getMapINLINE().plotNumINLINE(pBest->getX_INLINE(), pBest->getY_INLINE()));
		CvWString szOwner = kOwner.getCivilizationShortDescription();
		CvString szLine;
		szLine.Format("Turn %d (%S): stack of %d at (%d,%d) turns to %S, %d tiles away (area target %S is %d tiles away)\n",
			GC.getGameINLINE().getGameTurn(), szOwner.GetCString(), iUnits, getX_INLINE(), getY_INLINE(), CvWString(pBest->getName()).GetCString(),
			plotDistance(getX_INLINE(), getY_INLINE(), pBest->getX_INLINE(), pBest->getY_INLINE()), CvWString(pAreaTarget->getName()).GetCString(),
			stepDistance(getX_INLINE(), getY_INLINE(), pAreaTarget->getX_INLINE(), pAreaTarget->getY_INLINE()));
		gDLL->logMsg("WW2_NearbyTarget.log", szLine);
	}
	return pBest;
}

/* WWII in the Pacific+ (Tigranes, build 32), AI USSR only: the reckless offensive of August Storm. In the last  */
/* build 32 test game the Red Army took one city by October 1945: on turn 112 about 17 single units left the     */
/* road to Rehe and Mukden for one empty Fort, and others stopped to heal. While the USSR is at war with Japan   */
/* its land attack units now have one plan: go to the nearest enemy city and storm it, whatever the odds.        */
/* No Forts on the way, no healing stops (only a lone unit with WW2_AI_STORM_HEAL_DAMAGE or more damage), one    */
/* unit left behind in each city. Units of the same kind and speed on one tile go as one stack.                  */
bool CvUnitAI::AI_ww2StormActive() const
{
	if (isHuman() || isBarbarian() || getDomainType() != DOMAIN_LAND || GC.getDefineINT("WW2_AI_STORM") <= 0)
	{
		return false;
	}
	static int s_iRussia = -2, s_iJapan = -2;
	if (s_iRussia == -2)
	{
		s_iRussia = GC.getInfoTypeForString("CIVILIZATION_RUSSIA", true);
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	if (s_iRussia < 0 || s_iJapan < 0 || GET_PLAYER(getOwnerINLINE()).getCivilizationType() != (CivilizationTypes)s_iRussia)
	{
		return false;
	}
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (kLoop.isAlive() && kLoop.getCivilizationType() == (CivilizationTypes)s_iJapan && atWar(getTeam(), kLoop.getTeam()))
		{
			return true;
		}
	}
	return false;
}

// Returns true if the group has its orders. Called from AI_update. No loop: every branch moves, attacks, joins a
// larger number of units into one group (never the other way) or ends the turn.
bool CvUnitAI::AI_ww2StormMove()
{
	if (!AI_ww2StormActive() || isCargo() || !canAttack())
	{
		return false;
	}
	switch (AI_getUnitAIType())
	{
	case UNITAI_ATTACK:
	case UNITAI_ATTACK_CITY:
	case UNITAI_ATTACK_CITY_LEMMING:
	case UNITAI_COLLATERAL:
	case UNITAI_PILLAGE:
	case UNITAI_COUNTER:
	case UNITAI_RESERVE:
		break;
	default:
		return false;
	}
	int iHeal = GC.getDefineINT("WW2_AI_STORM_HEAL_DAMAGE");
	if (iHeal > 0 && getGroup()->getNumUnits() == 1 && getDamage() >= iHeal)
	{
		return false; // nearly dead and alone: the usual AI lets it heal
	}

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iEnemyCities = 0;

	// 1. the three best enemy cities of this land mass: the nearest first, the USSR's own targets count as 3 tiles nearer
	const int iMaxPick = 3;
	CvCity* apPick[iMaxPick] = {NULL, NULL, NULL};
	int aiPick[iMaxPick] = {MAX_INT, MAX_INT, MAX_INT};
	CvCity* pAdjacent = NULL;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pCity = kEnemy.firstCity(&iLoop); pCity != NULL; pCity = kEnemy.nextCity(&iLoop))
		{
			if (pCity->area() != area())
			{
				continue;
			}
			iEnemyCities++;
			int iDistance = stepDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE());
			if (iDistance <= 1)
			{
				pAdjacent = pCity;
			}
			int iValue = iDistance - ((pCity->getWW2TargetTier(getOwnerINLINE()) == 2) ? 3 : pCity->getWW2TargetTier(getOwnerINLINE())); // build 35: listed cities second
			for (int iI = 0; iI < iMaxPick; iI++)
			{
				if (iValue < aiPick[iI])
				{
					for (int iJ = iMaxPick - 1; iJ > iI; iJ--)
					{
						aiPick[iJ] = aiPick[iJ - 1];
						apPick[iJ] = apPick[iJ - 1];
					}
					aiPick[iI] = iValue;
					apPick[iI] = pCity;
					break;
				}
			}
		}
	}
	if (iEnemyCities == 0)
	{
		return false;
	}

	// 2. one unit stays in each own city, the rest goes on
	bool bOwnCity = (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE());
	if (bOwnCity)
	{
		bool bGuarded = false;
		CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
		while (pUnitNode != NULL && !bGuarded)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = plot()->nextUnitNode(pUnitNode);
			bGuarded = (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getGroup() != getGroup()
				&& pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canDefend() && !pLoopUnit->isCargo());
		}
		if (!bGuarded)
		{
			CvUnit* pGuard = (getGroup()->getNumUnits() > 1) ? getGroup()->AI_ejectBestDefender(plot()) : this;
			if (pGuard == NULL)
			{
				pGuard = this;
			}
			pGuard->getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, NULL);
			if (pGuard == this)
			{
				return true;
			}
		}
	}

	// 3. join the units of the same kind and speed on this tile (not in a city just taken, where the city AI splits groups)
	if (!bOwnCity || GC.getGameINLINE().getGameTurn() - plot()->getPlotCity()->getGameTurnAcquired() > 1)
	{
		CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = plot()->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->isGroupHead() && pLoopUnit->getGroup() != getGroup()
				&& pLoopUnit->getDomainType() == DOMAIN_LAND && !pLoopUnit->isCargo() && pLoopUnit->canAttack() && pLoopUnit->canMove()
				&& pLoopUnit->AI_getUnitAIType() == AI_getUnitAIType() && pLoopUnit->baseMoves() == baseMoves() && pLoopUnit->movesLeft() == movesLeft()
				&& pLoopUnit->getGroup()->getActivityType() == ACTIVITY_AWAKE && pLoopUnit->getGroup()->getLengthMissionQueue() == 0)
			{
				getGroup()->mergeIntoGroup(pLoopUnit->getGroup());
				return true;
			}
		}
	}

	// 4. next to an enemy city: shell it, then storm it; if that is hopeless even for this plan, wait there for the others
	if (pAdjacent != NULL)
	{
		if (AI_bombardCity())
		{
			return true;
		}
		// the first form needs a leader that can still attack; the second lets the rest of the stack go in after it has
		if (AI_stackAttackCity(1, std::max(1, GC.getDefineINT("WW2_AI_STORM_POWER")), true) ||
			AI_stackAttackCity(1, std::max(1, GC.getDefineINT("WW2_AI_STORM_POWER"))))
		{
			return true;
		}
		if (AI_cityAttack(1, std::max(1, GC.getDefineINT("WW2_AI_STORM_ODDS")), true) ||
			AI_cityAttack(1, std::max(1, GC.getDefineINT("WW2_AI_STORM_ODDS"))))
		{
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// 5. march. The city chosen earlier is kept while it is still enemy and in reach.
	int iGroup = getGroup()->getID();
	int iKept = kOwner.AI_ww2NearbyTarget(iGroup);
	CvCity* pKept = (iKept >= 0) ? GC.getMapINLINE().plotByIndexINLINE(iKept)->getPlotCity() : NULL;
	if (pKept != NULL && (pKept->area() != area() || !atWar(pKept->getTeam(), getTeam())))
	{
		pKept = NULL;
	}
	for (int iI = (pKept != NULL) ? -1 : 0; iI < iMaxPick; iI++)
	{
		CvCity* pTarget = (iI < 0) ? pKept : apPick[iI];
		if (pTarget == NULL || !generatePath(pTarget->plot(), 0, true))
		{
			continue;
		}
		int iFromX = getX_INLINE();
		int iFromY = getY_INLINE();
		int iUnits = getGroup()->getNumUnits();
		int iDistance = stepDistance(iFromX, iFromY, pTarget->getX_INLINE(), pTarget->getY_INLINE());
		CvWString szCity = pTarget->getName();
		int iTargetPlot = GC.getMapINLINE().plotNumINLINE(pTarget->getX_INLINE(), pTarget->getY_INLINE());
		s_pWW2TargetOverride = pTarget;
		bool bMoved = AI_targetCity();
		s_pWW2TargetOverride = NULL;
		if (bMoved)
		{
			if (iKept != iTargetPlot)
			{
				kOwner.AI_ww2SetNearbyTarget(iGroup, iTargetPlot);
				CvString szLine;
				szLine.Format("Turn %d: %d Soviet unit(s) at (%d,%d) march on %S, %d tiles away\n",
					GC.getGameINLINE().getGameTurn(), iUnits, iFromX, iFromY, szCity.GetCString(), iDistance);
				gDLL->logMsg("WW2_SovietStorm.log", szLine);
			}
			return true;
		}
	}

	// 6. the road is blocked: attack what stands in the way
	if (AI_anyAttack(1, std::max(1, GC.getDefineINT("WW2_AI_STORM_ODDS"))))
	{
		return true;
	}
	return false;
}

void CvUnitAI::AI_attackCityMove()
{
	PROFILE_FUNC();

	bool bIgnoreFaster = false;
	if (GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_FASTMOVERS))
	{
		if (area()->getAreaAIType(getTeam()) != AREAAI_ASSAULT)
		{
			bIgnoreFaster = true;
		}
	}

	// force heal if we in our own city and damaged
	// can we remove this or call AI_heal here?
	if ((getGroup()->getNumUnits() == 1) && (getDamage() > 0) &&
        plot()->getOwnerINLINE() == getOwnerINLINE() && plot()->isCity())
    {
        getGroup()->pushMission(MISSION_HEAL);
		return;
    }

    AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
    bool bLandWar = !isBarbarian() && ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));

	if (plot()->isCity())
	{
		if ((GC.getGame().getGameTurn() - plot()->getPlotCity()->getGameTurnAcquired()) <= 1)
		{
			CvSelectionGroup* pOldGroup = getGroup();

			pOldGroup->AI_seperateNonAI(UNITAI_ATTACK_CITY);

			if (pOldGroup != getGroup())
			{
				return;
			}
		}

		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
		    if ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST))
		    {
		        if (AI_offensiveAirlift())
		        {
		            return;
		        }
		    }
		}
	}

	if (AI_guardCity(false, false, 1))
	{
		return;
	}

	if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 0, true, true, bIgnoreFaster))
	{
		return;
	}

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// RevolutionDCM - new field bombard AI
	// Dale - RB: Field Bombard START
	//if (AI_RbombardCity())
	//{
	//	return;
	//}
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	bool bCity = plot()->isCity();

	if (!bCity)
	{
		if (AI_bombardCity())
		{
			return;
		}

		//stack attack
		if (getGroup()->getNumUnits() > 1)
		{
			if (AI_stackAttackCity(1, 250, true))
			{
				return;
			}
		}

		//stack attack
		if (getGroup()->getNumUnits() > 1)
		{
			if (AI_stackAttackCity(1, 110, true))
			{
				return;
			}
		}
	}

	if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 2, true, true, bIgnoreFaster))
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	bool bHuntBarbs = false;
	if (area()->getCitiesPerPlayer(BARBARIAN_PLAYER) > 0)
	{
		if ((area()->getAreaAIType(getTeam()) != AREAAI_OFFENSIVE) && (area()->getAreaAIType(getTeam()) != AREAAI_DEFENSIVE))
		{
			bHuntBarbs = true;
		}
	}
	bool bReadyToAttack = ((getGroup()->getNumUnits() >= (bHuntBarbs ? 3 : AI_stackOfDoomExtra())));

	// WWII in the Pacific+ (Tigranes, build 18): diagnosis of idle stacks (81 British units sat in Delhi in
	// the build 17 autorun). A city-attack stack of 12 or more units in its own city writes one line per turn
	// to Logs/WW2_IdleStacks.log (only when logging is on in CivilizationIV.ini): the area plan, whether it
	// is ready to attack, and the area's target city with its distance. No path search, so it costs nothing
	// noticeable; nothing is decided from it.
	if (!isHuman() && plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() && getGroup()->getNumUnits() >= 12)
	{
		CvCity* pLogTarget = area()->getTargetCity(getOwnerINLINE());
		CvWString szCity = plot()->getPlotCity()->getName();
		CvWString szTarget = (pLogTarget != NULL) ? pLogTarget->getName() : CvWString(L"none");
		CvString szLine;
		szLine.Format("turn %d player %d city %S units %d areaAI %d landWar %d ready %d (need %d) target %S dist %d warPlans %d\n",
			GC.getGameINLINE().getGameTurn(), getOwnerINLINE(), szCity.GetCString(), getGroup()->getNumUnits(), (int)eAreaAIType,
			bLandWar ? 1 : 0, bReadyToAttack ? 1 : 0, AI_stackOfDoomExtra(), szTarget.GetCString(),
			(pLogTarget != NULL) ? stepDistance(getX_INLINE(), getY_INLINE(), pLogTarget->getX_INLINE(), pLogTarget->getY_INLINE()) : -1,
			GET_TEAM(getTeam()).getAnyWarPlanCount(true));
		// WW2 build 19: the line is written after the move, with what the stack did (see AI_ww2FinishIdleStackLog)
		s_szWW2IdleLine = szLine;
		s_iWW2IdleUnits = getGroup()->getNumUnits();
		s_iWW2IdleX = getX_INLINE();
		s_iWW2IdleY = getY_INLINE();
		s_bWW2IdlePending = true;
	}

	// WW2 build 19 (island hopping phase 3): an AI city-attack stack that has sat in the same own city for
	// WW2_AI_IDLE_STACK_TURNS (8) turns rests for WW2_AI_IDLE_STACK_REST (4) turns at a time, then tries once
	// more. Resting skips the target and path searches below, which were the most expensive part of each late
	// turn (Delhi 52, Vancouver 41, Weipa 46, the Soviet stacks of 100+). It does not rest while enemies are
	// within 2 tiles or while one of its own transports is in port to load. Plain integer checks; the rest is
	// bounded (it always tries again after the rest), so it cannot wait forever.
	if (!isHuman() && plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() && getGroup()->getNumUnits() >= 4)
	{
		int iTurnNow = GC.getGameINLINE().getGameTurn();
		int iPlotIndex = GC.getMapINLINE().plotNumINLINE(getX_INLINE(), getY_INLINE());
		if (m_iWW2IdlePlot != iPlotIndex || m_iWW2IdleSince < 0 || m_iWW2IdleSince > iTurnNow)
		{
			m_iWW2IdlePlot = iPlotIndex;
			m_iWW2IdleSince = iTurnNow;
		}
		else
		{
			int iIdleWait = std::max(1, GC.getDefineINT("WW2_AI_IDLE_STACK_TURNS"));
			int iIdleRest = std::max(0, GC.getDefineINT("WW2_AI_IDLE_STACK_REST"));
			int iIdle = iTurnNow - m_iWW2IdleSince;
			if (iIdleRest > 0 && iIdle >= iIdleWait && ((iIdle - iIdleWait) % (iIdleRest + 1)) < iIdleRest)
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) == 0
					&& plot()->plotCount(PUF_isUnitAIType, UNITAI_ASSAULT_SEA, -1, getOwnerINLINE()) == 0)
				{
					s_bWW2IdleRest = true;
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
		}
	}
	else
	{
		m_iWW2IdlePlot = -1;
		m_iWW2IdleSince = -1;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (!bLandWar)
		{
			if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
			{
				return;
			}
		}

		if (!bReadyToAttack)
		{
			int iTargetCount = GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_GROUP);
			if ((iTargetCount * 5) > getGroup()->getNumUnits())
			{
/************************************************************************************************/
/* DCM                       				START                                               */
/************************************************************************************************/

				// RevolutionDCM - ranged bombardment AI
				// Dale - RB: Field Bombard START
				if (AI_RbombardUnit(getDCMBombRange(), 30, 5, 2, 110))
				{
					return;
				}
				// RevolutionDCM - end
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
				if (AI_moveToStagingCity())
				{
					return;
				}
			}
		}
	}

	if (collateralDamage() > 0)
	{
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
		// RevolutionDCM - ranged bombardment AI
		// Dale - RB: Field Bombard START
		if (AI_RbombardUnit(1, 50, 3, 2, 130))
		{
			return;
		}
		// RevolutionDCM - end
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
		if (AI_anyAttack(1, 45, 3))
		{
			return;
		}
	}

	if (AI_anyAttack(1, 60))
	{
		return;
	}

	bool bAtWar = isEnemy(plot()->getTeam());

	if (bAtWar && (getGroup()->getNumUnits() <= 2))
	{
		if (AI_pillageRange(3, 11))
		{
			return;
		}

		if (AI_pillageRange(1))
		{
			return;
		}
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (!isEnemy(plot()->getTeam()))
	{
		if (AI_heal())
		{
			return;
		}

		if ((getGroup()->getNumUnits() == 1) && (getTeam() != plot()->getTeam()))
		{
			if (AI_retreatToCity())
			{
				return;
			}
		}
	}

	if (!bReadyToAttack && !noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}

	//XXX more sophisticated logic for attacking is long overdue here
//	if ((area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE) ||
//		  (atWar(getTeam(), plot()->getTeam())) ||
//			((area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE) && (getGroup()->getNumUnits() >= AI_stackOfDoomExtra())))
	if (bReadyToAttack)
	{
		if (bHuntBarbs && AI_targetBarbCity())
		{
			return;
		}
		else if (bLandWar && AI_ww2FortTarget()) // WW2 build 27: an enemy Fort nearer than any enemy city
		{
			return;
		}
		else if (bLandWar)
		{
			// WW2 build 25: a stack far from its area target takes an enemy city close by first
			s_pWW2TargetOverride = AI_ww2NearbyTarget();
			bool bTargeted = AI_targetCity();
			s_pWW2TargetOverride = NULL;
			if (bTargeted)
			{
				return;
			}
			CvTeamAI& kTeam = GET_TEAM(getTeam());
			if (kTeam.getAnyWarPlanCount(true) > 0)
			{
				CvCity* pTargetCity = area()->getTargetCity(getOwnerINLINE());

				if (pTargetCity != NULL)
				{
					if (AI_solveBlockageProblem(pTargetCity->plot(), (kTeam.getAtWarCount(true) == 0)))
					{
						return;
					}
				}
			}
		}
	}
	else
	{
		if ((bombardRate() > 0) && noDefensiveBonus())
		{
			if (AI_group(UNITAI_ATTACK_CITY, -1, -1, -1, bIgnoreFaster, true, true, /*iMaxPath*/ 10, /*bAllowRegrouping*/ true))
			{
				return;
			}
		}
		else
		{
			if (AI_group(UNITAI_ATTACK_CITY, AI_stackOfDoomExtra() * 2, -1, -1, bIgnoreFaster, true, true, /*iMaxPath*/ 10, /*bAllowRegrouping*/ false))
			{
				return;
			}
		}
	}

	if (AI_moveToStagingCity())
	{
		return;
	}

	if (AI_offensiveAirlift())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_attackCityLemmingMove()
{
	if (AI_cityAttack(1, 80)) 
	{ 
		return; 
	} 

	if (AI_bombardCity())
	{ 
		return; 
	} 

	if (AI_cityAttack(1, 40)) 
	{ 
		return; 
	} 

	if (AI_targetCity(MOVE_THROUGH_ENEMY)) 
	{ 
		return; 
	} 

	if (AI_anyAttack(1, 70)) 
	{ 
		return; 
	} 

	if (AI_anyAttack(1, 0)) 
	{ 
		return; 
	} 

	getGroup()->pushMission(MISSION_SKIP);
}


void CvUnitAI::AI_collateralMove()
{
	PROFILE_FUNC();
	
	if (AI_leaveAttack(1, 20, 100))
	{
		return;
	}

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	if (AI_cityAttack(1, 35))
	{
		return;
	}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - ranged bombardment AI
	// Dale - RB: Field Bombard START
	if (AI_RbombardUnit(1, 50, 3, 1, 100))
	{
		return;
	}
	// RevolutionDCM - end	
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/

	if (AI_anyAttack(1, 45, 3))
	{
		return;
	}

	if (AI_anyAttack(1, 55, 2))
	{
		return;
	}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - ranged bombardment AI
	// Dale - RB: Field Bombard START
	if (AI_RbombardUnit(1, 40, 3, 0, 100))
	{
		return;
	}
	// RevolutionDCM - end
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	if (AI_anyAttack(1, 35, 3))
	{
		return;
	}

	if (AI_anyAttack(1, 30, 4))
	{
		return;
	}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - ranged bombardment AI
	// Dale - RB: Field Bombard START
	if (AI_RbombardUnit(1, 25, 5, 0, 80))
	{
		return;
	}
	// RevolutionDCM - end
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	if (AI_anyAttack(1, 20, 5))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - ranged bombardment AI
	// Dale - RB: Field Bombard START
	if (AI_RbombardUnit(getDCMBombRange(), 40, 3, 0, 100))
	{
		return;
	}
	// RevolutionDCM - end
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	if (AI_anyAttack(2, 55, 3))
	{
		return;
	}

	if (AI_cityAttack(2, 50))
	{
		return;
	}

	if (AI_anyAttack(2, 60))
	{
		return;
	}

	if (AI_protect(50))
	{
		return;
	}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - ranged bombardment plot AI
	// Dale - RB: Field Bombard START
	if (AI_RbombardPlot(getDCMBombRange(), 20))
	{
		return;
	}
	// RevolutionDCM - end
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/


	if (AI_guardCity(false, true, 3))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_pillageMove()
{
	PROFILE_FUNC();

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	//join any city attacks in progress
	if (plot()->getOwnerINLINE() != getOwnerINLINE())
	{
		if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 1, true, true))
		{
			return;
		}
	}
	
	if (AI_cityAttack(1, 55))
	{
		return;
	}

	if (AI_anyAttack(1, 65))
	{
		return;
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}
	
	// WWII in the Pacific+ (Tigranes, build 27): an enemy Fort within 3 tiles, empty or on good odds
	if (AI_ww2FortTarget())
	{
		return;
	}

	// WWII in the Pacific+ (Tigranes, build 17): take an empty enemy Fort or Radar Station nearby
	if (AI_ww2CaptureClaim(2))
	{
		return;
	}

	if (AI_pillageRange(3, 11))
	{
		return;
	}
	
	if (AI_choke(1))
	{
		return;
	}

	if (AI_pillageRange(1))
	{
		return;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
		{
			return;
		}
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (!isEnemy(plot()->getTeam()))
	{
		if (AI_heal())
		{
			return;
		}
	}

	if (AI_group(UNITAI_PILLAGE, /*iMaxGroup*/ 1, /*iMaxOwnUnitAI*/ 1, -1, /*bIgnoreFaster*/ true, false, false, /*iMaxPath*/ 3))
	{
		return;
	}

	if ((area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE) || isEnemy(plot()->getTeam()))
	{
		if (AI_pillage(20))
		{
			return;
		}
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_guardCity(false, true, 3))
	{
		return;
	}

	if (AI_offensiveAirlift())
	{
		return;
	}

	if (AI_travelToUpgradeCity())
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_reserveMove()
{
	PROFILE_FUNC();
	
	bool bDanger = (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3) > 0);


	if (bDanger && AI_leaveAttack(2, 55, 130))
	{
		return;
	}
	
	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, 1, -1, MOVE_SAFE_TERRITORY))
		{
			return;
		}
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_WORKER, -1, -1, 1, -1, MOVE_SAFE_TERRITORY))
		{
			return;
		}
	}
	
	if (!bDanger)
	{
		if (AI_group(UNITAI_SETTLE, 2, -1, -1, false, false, false, 3, true))
		{
			return;
		}
	}
	
	if (AI_guardCity(true))
	{
		return;
	}
	
	if (!noDefensiveBonus())
	{
		if (AI_guardFort(false))
		{
			return;
		}
	}
		
	if (AI_guardCityAirlift())
	{
		return;
	}

	if (AI_guardCity(false, true, 1))
	{
		return;
	}
	
	if (AI_guardCitySite())
	{
		return;
	}
	
	if (!noDefensiveBonus())
	{
		if (AI_guardFort(true))
		{
			return;
		}
		
		if (AI_guardBonus(15))
		{
			return;
		}
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	if (bDanger)
	{
		if (AI_cityAttack(1, 55))
		{
			return;
		}

		if (AI_anyAttack(1, 60))
		{
			return;
		}
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}
	
	if (bDanger)
	{
		if (AI_cityAttack(3, 45))
		{
			return;
		}

		if (AI_anyAttack(3, 50))
		{
			return;
		}
	}

	if (AI_protect(45))
	{
		return;
	}

	if (AI_guardCity(false, true, 3))
	{
		return;
	}

	if (AI_defend())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_counterMove()
{
	PROFILE_FUNC();

	if (AI_guardCity(false, true, 1))
	{
		return;
	}
	
	if (getSameTileHeal() > 0)
	{
		if (!canAttack())
		{
			if (AI_shadow(UNITAI_ATTACK_CITY))
			{
				return;
			}
		}
	}
	
    AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
    if (plot()->isCity())
    {
        if (plot()->getOwnerINLINE() == getOwnerINLINE())
        {
            if ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST))
            {
                if (AI_offensiveAirlift())
                {
                    return;
                }
            }
        }
    }
    
	bool bDanger = (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3) > 0);

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
		{
			return;
		}

		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
		{
			return;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 27): an enemy Fort within 3 tiles, empty or on good odds
	if (AI_ww2FortTarget())
	{
		return;
	}

	// WWII in the Pacific+ (Tigranes, build 17): take an empty enemy Fort or Radar Station nearby
	if (AI_ww2CaptureClaim(2))
	{
		return;
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}

	if (bDanger)
	{
		if (AI_cityAttack(1, 30))
		{
			return;
		}

		if (AI_anyAttack(1, 40))
		{
			return;
		}
	}

			if (AI_group(UNITAI_ATTACK_CITY, /*iMaxGroup*/ -1, 2, -1, false, /*bIgnoreOwnUnitType*/ true, /*bStackOfDoom*/ true, /*iMaxPath*/ 6))
			{
				return;
			}
	
	bool bFastMovers = (GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_FASTMOVERS));

	if (AI_group(UNITAI_ATTACK, /*iMaxGroup*/ 2, -1, -1, bFastMovers, /*bIgnoreOwnUnitType*/ true, /*bStackOfDoom*/ true, /*iMaxPath*/ 5))
	{
		return;
	}
	
	if (AI_group(UNITAI_ATTACK_CITY, /*iMaxGroup*/ -1, 2, -1, false, /*bIgnoreOwnUnitType*/ true, /*bStackOfDoom*/ true, /*iMaxPath*/ 6))
	{
		return;
	}
	
	if (AI_guardCity(false, true, 3))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_offensiveAirlift())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_cityDefenseMove()
{
	PROFILE_FUNC();
	
	bool bDanger = (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3) > 0);
	
	if (bDanger)
	{
		if (AI_leaveAttack(1, 70, 175))
		{
			return;
		}

		if (AI_chokeDefend())
		{
			return;
		}
	}

/************************************************************************************************/
/* DCM                                     04/19/09                                Johny Smith  */
/************************************************************************************************/
	// RevolutionDCM - new field bombard AI
	// Dale - RB: Field Bombard START
	//if (AI_RbombardCity())
	//{
	//	return;
	//}
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	if (AI_guardCityBestDefender())
	{
		return;
	}
	
	if (!bDanger)
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, 1, -1, MOVE_SAFE_TERRITORY, 1))
			{
				return;
			}
		}
	}
	
	if (AI_guardCityMinDefender(true))
	{
		return;
	}

	if (AI_guardCity(true))
	{
		return;
	}
	
	if (!bDanger)
	{
		if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 1, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
		{
			return;
		}

		if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 2, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
		{
			return;
		}

		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, 1, -1, MOVE_SAFE_TERRITORY))
			{
				return;
			}
		}
	}
	
	AreaAITypes eAreaAI = area()->getAreaAIType(getTeam());
	if ((eAreaAI == AREAAI_ASSAULT) || (eAreaAI == AREAAI_ASSAULT_MASSING) || (eAreaAI == AREAAI_ASSAULT_ASSIST))
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, -1, -1, -1, 0, MOVE_SAFE_TERRITORY))
		{
			return;
		}		
	}
	
	if ((AI_getBirthmark() % 4) == 0)
	{
		if (AI_guardFort())
		{
			return;
		}
	}

	if (AI_guardCityAirlift())
	{
		return;
	}

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, 3, -1, -1, -1, MOVE_SAFE_TERRITORY))
		{
			// will enter here if in danger
			return;
		}
	}

	if (AI_guardCity(false, true))
	{
		return;
	}
	if (!isBarbarian() && ((area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE) || (area()->getAreaAIType(getTeam()) == AREAAI_MASSING)))
	{
			if (AI_group(UNITAI_ATTACK_CITY, -1, 2, 4, /*bIgnoreFaster*/ true))
			{
				return;
			}
		}
	
	if (area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT)
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, 1, 2, -1, 1, MOVE_SAFE_TERRITORY))
		{
			// does this ever occur? the previous settler check is less strict, this one should never be true (I think)
			FAssertMsg(false, "unexpected settler load (non-fatal)");
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


// WWII in the Pacific+ (build 30): Cave Fire for an AI Fukkaku Garrison in a Tunnel Complex city. Looks at the 8 tiles
// around, fires at the one where it would hurt the most enemy land units (cargo offshore included). Returns true when
// it fired (the turn is spent). Cost: 8 tiles' unit lists, only for a Fukkaku in such a city.
bool CvUnitAI::AI_ww2CaveFire()
{
	if (!canWW2CaveFire(plot()))
	{
		return false;
	}
	CvPlot* pBestPlot = NULL;
	int iBest = 0;
	for (int iDX = -1; iDX <= 1; iDX++)
	{
		for (int iDY = -1; iDY <= 1; iDY++)
		{
			if (iDX == 0 && iDY == 0)
			{
				continue;
			}
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isVisible(getTeam(), false))
			{
				continue;
			}
			int iCount = getWW2CaveFireTargets(pLoopPlot);
			if (iCount > iBest)
			{
				iBest = iCount;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_WW2_CAVE_FIRE, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}

void CvUnitAI::AI_cityDefenseExtraMove()
{
	PROFILE_FUNC();

	CvCity* pCity;

	// build 30: a Fukkaku Garrison in a Tunnel Complex city fires on the biggest adjacent enemy stack first
	if (AI_ww2CaveFire())
	{
		return;
	}

	if (AI_leaveAttack(2, 55, 150))
	{
		return;
	}
	
	if (AI_chokeDefend())
	{
		return;
	}
/************************************************************************************************/
/* DCM                                     04/19/09                                Johny Smith  */
/************************************************************************************************/
	// RevolutionDCM - new field bombard ai
	// Dale - RB: Field Bombard START
	//if (AI_RbombardCity())
	//{
	//	return;
	//}
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	if (AI_guardCityBestDefender())
	{
		return;
	}

	if (AI_guardCity(true))
	{
		return;
	}

	if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 1, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
	{
		return;
	}

	if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 2, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
	{
		return;
	}

	pCity = plot()->getPlotCity();

	if ((pCity != NULL) && (pCity->getOwnerINLINE() == getOwnerINLINE())) // XXX check for other team?
	{
		if (plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isUnitAIType, AI_getUnitAIType()) == 1)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	// build 36: Sparrow Force, a British Garrison in Dutch Koepang: the last defender of a teammate's city stays there. Without this the
	// computer flew it out of the airport to guard a city of its own.
	if ((pCity != NULL) && (pCity->getOwnerINLINE() != getOwnerINLINE()) && (pCity->getTeam() == getTeam()))
	{
		if (plot()->plotCount(PUF_canDefendGroupHead, -1, -1, NO_PLAYER, getTeam()) <= 1)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	if (AI_guardCityAirlift())
	{
		return;
	}

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, 3, -1, -1, -1, MOVE_SAFE_TERRITORY, 3))
		{
			return;
		}
	}

	if (AI_guardCity(false, true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_exploreMove()
{
	PROFILE_FUNC();

	if (!isHuman() && canAttack())
	{
		if (AI_cityAttack(1, 60))
		{
			return;
		}

		if (AI_anyAttack(1, 70))
		{
			return;
		}
	}

	if (getDamage() > 0)
	{
		if ((plot()->getFeatureType() == NO_FEATURE) || (GC.getFeatureInfo(plot()->getFeatureType()).getTurnDamage() == 0))
		{
			getGroup()->pushMission(MISSION_HEAL);
			return;
		}
	}

	if (!isHuman())
	{
		if (AI_pillageRange(1))
		{
			return;
		}

		if (AI_cityAttack(3, 80))
		{
			return;
		}
	}

	if (AI_goody(4))
	{
		return;
	}

	if (AI_exploreRange(3))
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillageRange(3))
		{
			return;
		}
	}

	if (AI_explore())
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillage())
		{
			return;
		}
	}

	if (!isHuman())
	{
		if (AI_travelToUpgradeCity())
		{
			return;
		}
	}

	if (!isHuman() && (AI_getUnitAIType() == UNITAI_EXPLORE))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(area(), UNITAI_EXPLORE) > GET_PLAYER(getOwnerINLINE()).AI_neededExplorers(area()))
		{
			if (GET_PLAYER(getOwnerINLINE()).calculateUnitCost() > 0)
			{
				scrap();
				return;
			}
		}
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missionaryMove()
{
	PROFILE_FUNC();

	if (AI_spreadReligion())
	{
		return;
	}

	if (AI_spreadCorporation())
	{
		return;
	}
	
	if (!isHuman() || (isAutomated() && GET_TEAM(getTeam()).getAtWarCount(true) == 0))
	{
		if (!isHuman() || (getGameTurnCreated() < GC.getGame().getGameTurn()))
		{
			if (AI_spreadReligionAirlift())
			{
				return;
			}
			if (AI_spreadCorporationAirlift())
			{
				return;
			}
		}
		
		if (!isHuman())
		{
			if (AI_load(UNITAI_MISSIONARY_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, MOVE_SAFE_TERRITORY))
			{
				return;
			}

			if (AI_load(UNITAI_MISSIONARY_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, MOVE_NO_ENEMY_TERRITORY))
			{
				return;
			}
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_prophetMove()
{
	PROFILE_FUNC();

	// WWII in the Pacific+ (build 15): spread our manpower when it reaches at least 2 cities
	// (build 36: not France or Thailand. They can only take manpower away from their own cities, which would only cost them
	// the infantry they could train there, so their Great Leaders go on to a building, a technology, a Golden Age or a city)
	if (!isWW2EmigrationRemover() && findWW2EmigrationCities(plot(), NULL) >= 2 && canWW2EncourageEmigration(plot(), false))
	{
		getGroup()->pushMission(MISSION_WW2_ENCOURAGE_EMIGRATION);
		return;
	}

	if (AI_construct(1))
	{
		return;
	}

	if (AI_discover(true, true))
	{
		return;
	}

	if (AI_construct(3))
	{
		return;
	}
	
	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	}

	if ((GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0) ||
		  (getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25)))
	{
		if (AI_discover())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_artistMove()
{
	PROFILE_FUNC();
	
	if (AI_artistCultureVictoryMove())
	{
	    return;
	}

	if (AI_construct())
	{
		return;
	}

	if (AI_discover(true, true))
	{
		return;
	}

	if (AI_greatWork())
	{
		return;
	}

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	}

	if ((GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0) ||
		  (getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25)))
	{
		if (AI_discover())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_scientistMove()
{
	PROFILE_FUNC();

	if (AI_discover(true, true))
	{
		return;
	}

	if (AI_construct(MAX_INT, 1))
	{
		return;
	}
	if (GET_PLAYER(getOwnerINLINE()).getCurrentEra() < 3)
	{
		if (AI_join(2))
		{
			return;
		}		
	}
	
	if (GET_PLAYER(getOwnerINLINE()).getCurrentEra() <= (GC.getNumEraInfos() / 2))
	{
		if (AI_construct())
		{
			return;
		}
	}

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	}

	if ((GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0) ||
		  (getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25)))
	{
		if (AI_discover())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_generalMove()
{
	PROFILE_FUNC();

	std::vector<UnitAITypes> aeUnitAITypes;
	int iDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2);
	
	bool bOffenseWar = (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE);
	
	
	if (iDanger > 0)
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK);
		aeUnitAITypes.push_back(UNITAI_COUNTER);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 20): Marines need a Military Academy
	if (AI_ww2BuildAcademy())
	{
		return;
	}
	
	if (AI_construct(1))
	{
		return;
	}
	if (AI_join(1))
	{
		return;
	}
	
	if (bOffenseWar && (GC.getGameINLINE().getSorenRandNum(2, "AI General Lead") == 0))
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK_CITY);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}
	
	
	if (AI_join(2))
	{
		return;
	}
	
	if (AI_construct(2))
	{
		return;
	}
	if (AI_join(4))
	{
		return;
	}
	
	if (GC.getGameINLINE().getSorenRandNum(3, "AI General Construct") == 0)
	{
		if (AI_construct())
		{
			return;
		}
	}

	if (AI_join())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_merchantMove()
{
	PROFILE_FUNC();

	if (AI_construct())
	{
		return;
	}

	if (AI_discover(true, true))
	{
		return;
	}

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (AI_trade(iGoldenAgeValue * 2))
	{
	    return;
	}

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (AI_trade(iGoldenAgeValue))
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	}

	if ((GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0) ||
		  (getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25)))
	{
		if (AI_discover())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_engineerMove()
{
	PROFILE_FUNC();

	if (AI_construct())
	{
		return;
	}

	if (AI_switchHurry())
	{
		return;
	}

	if (AI_hurry())
	{
		return;
	}

	if (AI_discover(true, true))
	{
		return;
	}

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	}

	if ((GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0) ||
		  (getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25)))
	{
		if (AI_discover())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_spyMove()
{
	// WWII in the Pacific+ (Tigranes, build 32): guard posts, Air Transport flights, submarines (CvWW2Spies.cpp)
	if (!isHuman())
	{
		if (isCargo())
		{
			getGroup()->pushMission(MISSION_SKIP); // the submarine puts it ashore
			return;
		}
		if (plot()->getTeam() == getTeam() && AI_ww2SpyHome())
		{
			return;
		}
	}

	CvTeamAI& kTeam = GET_TEAM(getTeam());
	int iEspionageChance = 0;
	if (plot()->isOwned() && (plot()->getTeam() != getTeam()))
	{
		switch (kTeam.AI_getAttitude(plot()->getTeam()))
		{
		case ATTITUDE_FURIOUS:
			iEspionageChance = 100;
			break;

		case ATTITUDE_ANNOYED:
			iEspionageChance = 50;
			break;

		case ATTITUDE_CAUTIOUS:
			iEspionageChance = 0;
			break;

		case ATTITUDE_PLEASED:
			iEspionageChance = 0;
			break;

		case ATTITUDE_FRIENDLY:
			iEspionageChance = 0;
			break;

		default:
			FAssert(false);
			break;
		}
		
		WarPlanTypes eWarPlan = kTeam.AI_getWarPlan(plot()->getTeam());
		if (eWarPlan != NO_WARPLAN)
		{
			if (eWarPlan == WARPLAN_LIMITED)
			{
				iEspionageChance += 50;
			}
			else
			{
				iEspionageChance += 10;
			}
		}
		
		if (plot()->isCity() && plot()->getTeam() != getTeam())
		{
			if (getFortifyTurns() >= GC.getDefineINT("MAX_FORTIFY_TURNS"))
			{
				if (AI_espionageSpy())
				{
					return;
				}
			}
			if (GC.getGame().getSorenRandNum(100, "AI Spy Skip Turn") > 5)
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}
		
		if (GC.getGameINLINE().getSorenRandNum(100, "AI Spy Espionage") < iEspionageChance)
		{
			if (AI_espionageSpy())
			{
				return;
			}
		}
	}
	
	if (plot()->getTeam() == getTeam())
	{
		if (kTeam.getAnyWarPlanCount(true) == 0)
		{
			if (AI_guardSpy(0))
			{
				return;			
			}
		}
		
		if (GC.getGame().getSorenRandNum(100, "AI Spy pillage improvement") < 25)
		{
			if (AI_bonusOffenseSpy(3))
			{
				return;
			}
		}
		else
		{
			if (AI_cityOffenseSpy(10))
			{
				return;
			}
		}
	}
	
	if (iEspionageChance > 0 && (plot()->isCity() || (plot()->getNonObsoleteBonusType(getTeam()) != NO_BONUS)))
	{
		if (GC.getGame().getSorenRandNum(7, "AI Spy Skip Turn") > 0)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
	

	if (GC.getGame().getSorenRandNum(4, "AI Spy Choose Movement"))
	{
		if (AI_reconSpy(3))
		{
			return;
		}
	}
	else
	{
		if (AI_cityOffenseSpy(10))
		{
			return;
		}
	}
	
//	int iInfiltrateChance = 25;
//	if (plot()->getPlotCity() != NULL)
//	{
//		if (plot()->getTeam() != getTeam())
//		{
//			iInfiltrateChance += 50;
//		}
//	}

//	if (GC.getGameINLINE().getSorenRandNum(100, "AI Spy Infiltrate") < iInfiltrateChance)
//	{
//		if (AI_infiltrate())
//		{
//			return;
//		}
//	}
	


	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_ICBMMove()
{
//	CvCity* pCity = plot()->getPlotCity();

//	if (pCity != NULL)
//	{
//		if (pCity->AI_isDanger())
//		{
//			if (!(pCity->AI_isDefended()))
//			{
//				if (AI_airCarrier())
//				{
//					return;
//				}
//			}
//		}
//	}
	
	// build 32 (Tigran, 23 Dec 2026: tactical strikes on "stacks 25+ wherever they are"): before any city, and also while
	// the bomb is held for the home islands
	if (airRange() > 0 && AI_ww2NukeBigStack())
	{
		return;
	}

	// build 30 (Tigran: "Weight home islands"): an AI America bomb goes for Japan's home islands first, and is held
	// for them (no drop elsewhere) for its first WW2_AI_NUKE_HOLD_TURNS turns
	int iWW2Home = (airRange() > 0) ? AI_ww2NukeHomeIslands() : 0;
	if (iWW2Home == 1)
	{
		return;
	}

	if (airRange() > 0)
	{
		if (iWW2Home == 0 && AI_nukeRange(airRange()))
		{
			return;
		}
	}
	else if (AI_nuke())
	{
		return;
	}

	if (isCargo())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	// WWII in the Pacific+ (build 29): AI America's atomic bomb with nothing to hit picks a forward base. Build 36: so does
	// AI Japan's, also after she has lost her uranium (AI_ww2JapanUranium is 0 only when the rule does not apply).
	// Any nation's bomb that is held for the home islands (build 36) looks for a base that reaches them.
	if (airRange() > 0 && (iWW2Home == 2 || GET_PLAYER(getOwnerINLINE()).AI_isWW2NuclearProgram() || GET_PLAYER(getOwnerINLINE()).AI_ww2JapanUranium() != 0))
	{
		if (AI_ww2NukeForwardBase(iWW2Home == 2))
		{
			return;
		}
	}
	if (iWW2Home == 2) // held for the home islands: no other use of the bomb
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	
	if (airRange() > 0)
	{
		if (AI_missileLoad(UNITAI_MISSILE_CARRIER_SEA, 2, true))
		{
			return;
		}
		
		if (AI_missileLoad(UNITAI_MISSILE_CARRIER_SEA, 1, false))
		{
			return;
		}
		
		if (AI_getBirthmark() % 3 == 0)
		{
			if (AI_missileLoad(UNITAI_ATTACK_SEA, 0, false))
			{
				return;
			}
		}
		
		if (AI_airOffensiveCity())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
}


// WWII in the Pacific+ (Tigranes, build 29; Tigran: "Do both"). In the 18 Dec 2026 autorun the US bombs were used
// a turn after they were built until turn 188; after that one sat at Guam for four turns until a Japanese bomber
// raid destroyed it on the ground, and another sat for five turns. The stock choice (AI_airOffensiveCity) only
// looks for the base closest to an enemy city. Now an AI America atomic bomb that found no target (AI_nukeRange
// came first) goes to the team city, with 2 or more defenders, whose range reaches the most enemy cities worth a
// bomb: a city is worth one where AI_nukeRange itself would drop it (size 8 or more; its value -99 + 15 x size
// - 20, more with a resource). Each enemy city within WW2_AI_NUKE_DANGER_RANGE tiles of a base makes that base
// count as riskier (value x 100 / (100 + 50 per city)), so a base a little farther back that reaches the same
// targets wins over the front line. The bomb stays put if its own base scores at least 90 percent of the best.
// Returns false when no base reaches any target; the stock moves then run. Cost: one pass over the cities of
// the team and the enemy, only for a bomb that had nothing to hit (a few units), no path search (build 30), and
// one log line. It ends every time in one MISSION_MOVE_TO (to a city canMoveInto accepts, the same test the move
// itself makes) or MISSION_SKIP, so it cannot loop.
// Build 30: one line in WW2_Nuclear.log for each turn an AI atomic bomb does not drop or move, with the reason.
static void ww2LogNukeSkip(const CvUnit* pUnit, const char* szWhy)
{
	CvString szLine;
	szLine.Format("turn %d: atomic bomb %d at %d,%d: %s\n", GC.getGameINLINE().getGameTurn(), pUnit->getID(),
		pUnit->getX_INLINE(), pUnit->getY_INLINE(), szWhy);
	gDLL->logMsg("WW2_Nuclear.log", szLine);
}

// build 30: the home islands are the land area of WW2_AI_NUKE_HOME (Tokyo, 66,78): Kyushu, Honshu and Hokkaido
CvArea* ww2NukeHomeArea() // build 36: CvUnit::nuke uses it too
{
	const char* szPlot = NULL;
	int iX = -1, iY = -1;
	if (GC.getDefinesVarSystem()->GetValue("WW2_AI_NUKE_HOME", szPlot) && szPlot != NULL && sscanf(szPlot, "%d,%d", &iX, &iY) == 2 && GC.getMapINLINE().isPlot(iX, iY))
	{
		return GC.getMapINLINE().plotINLINE(iX, iY)->area();
	}
	return NULL;
}

// build 31: the big Japanese ships seen in a port, as city size (CvWW2TaskForce.cpp)
extern int ww2NukeShipValue(const CvPlot* pPlot, TeamTypes eTeam);

// WWII in the Pacific+ (Tigranes, build 32). In the 22 Dec 2026 night game four of the 18 US bombs fell on Hakodate and
// Kushiro when both were already down to size 1: a bomb never takes the last citizen, so they did next to nothing. A city
// smaller than WW2_AI_NUKE_MIN_CITY_SIZE (2) is no longer a target for the AI, unless eTeam sees Japanese carriers or
// battleships in its port on the home islands (build 31 rule), or it holds a big stack (AI_ww2NukeBigStack).
static bool ww2NukeCityTooSmall(const CvCity* pCity, TeamTypes eTeam)
{
	static int s_iMinSize = -1;
	if (s_iMinSize < 0)
	{
		s_iMinSize = std::max(0, GC.getDefineINT("WW2_AI_NUKE_MIN_CITY_SIZE"));
	}
	if (pCity->getPopulation() >= s_iMinSize)
	{
		return false;
	}
	return (pCity->area() != ww2NukeHomeArea() || ww2NukeShipValue(pCity->plot(), eTeam) <= 0);
}

// WWII in the Pacific+ (Tigranes, build 36; Tigran, 29 Dec 2026: "ensure first few bombs targeting home islands only, in
// normal games Japan must surrender sooner, in fanatics game everything is a fair game"). True while computer nations may
// drop atomic bombs only on Japan's home islands: fewer than WW2_AI_NUKE_HOME_FIRST (3) bombs have fallen there (counted in
// CvUnit::nuke, whoever dropped them), Japan has not refused to surrender (the tag of WW2Surrender.py), and eTeam is at war
// with a Japan that still has a home-island city worth a bomb. Before, three things broke this: the strike on a stack of 25
// units came first, a bomb was held for 15 turns only, and only America's bombs were held.
static bool ww2NukeHomeFirst(TeamTypes eTeam)
{
	static int s_iFirst = -1;
	static int s_iJapan = -1;
	if (s_iFirst < 0)
	{
		s_iFirst = std::max(0, GC.getDefineINT("WW2_AI_NUKE_HOME_FIRST"));
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	CvArea* pHome = ww2NukeHomeArea();
	if (s_iFirst == 0 || s_iJapan < 0 || pHome == NULL)
	{
		return false;
	}
	const std::string szData = GC.getGameINLINE().getScriptData();
	if (szData.find("<WW2_FANATIC_REGIME>") != std::string::npos)
	{
		return false;
	}
	const std::string szTag = "<WW2_HOME_BOMBS=";
	const std::string::size_type iPos = szData.find(szTag);
	if (iPos != std::string::npos && atoi(szData.c_str() + iPos + szTag.size()) >= s_iFirst)
	{
		return false;
	}
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kJapan = GET_PLAYER((PlayerTypes)iP);
		if (!kJapan.isAlive() || kJapan.getCivilizationType() != s_iJapan || !GET_TEAM(eTeam).isAtWar(kJapan.getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pCity = kJapan.firstCity(&iLoop); pCity != NULL; pCity = kJapan.nextCity(&iLoop))
		{
			if (pCity->area() == pHome && !ww2NukeCityTooSmall(pCity, eTeam))
			{
				return true;
			}
		}
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 32; Tigran, 23 Dec 2026: "authorize strikes against stacks 25+ wherever they are,
// as tactical nuke strike"). Any AI atomic bomb drops on the biggest enemy stack in range with WW2_AI_NUKE_STACK_UNITS (25)
// or more units: in a city of any size, in the open or at sea (so a fleet that big is a target too, the one exception to
// "no bombs on fleets outside the home islands"). It comes before every city, because a stack moves on and a city does not.
// Counted: land units, ships and planes with a strength that the team sees on a tile it sees now. Not counted: workers and
// other unarmed units, and cargo aboard ships, which nobody can see. The bomb hits one tile, so its own troops next to the
// stack are safe. canNukeAt still refuses a tile that belongs to, or holds units of, a nation it is not at war with.
// Cost: one pass over the tiles in range, only for a bomb; almost all of them fail the first two tests. One mission, no loop.
bool CvUnitAI::AI_ww2NukeBigStack()
{
	static int s_iMinUnits = -1;
	if (s_iMinUnits < 0)
	{
		s_iMinUnits = std::max(0, GC.getDefineINT("WW2_AI_NUKE_STACK_UNITS"));
	}
	if (s_iMinUnits == 0)
	{
		return false;
	}
	CvArea* pOnlyArea = ww2NukeHomeFirst(getTeam()) ? ww2NukeHomeArea() : NULL; // build 36: the first bombs, home islands only
	CvPlot* pBestPlot = NULL;
	int iBestCount = s_iMinUnits - 1;
	const int iRange = airRange();
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || pLoopPlot->getNumUnits() <= iBestCount || !pLoopPlot->isVisible(getTeam(), false)
				|| (pOnlyArea != NULL && pLoopPlot->area() != pOnlyArea))
			{
				continue;
			}
			int iCount = 0;
			CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
				if (pLoopUnit != NULL && isEnemy(pLoopUnit->getTeam()) && (pLoopUnit->canFight() || pLoopUnit->airBaseCombatStr() > 0)
					&& !pLoopUnit->isNukeImmune() && !pLoopUnit->isInvisible(getTeam(), false))
				{
					iCount++;
				}
			}
			if (iCount > iBestCount && canNukeAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
			{
				iBestCount = iCount;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	CvString szLine;
	szLine.Format("turn %d: atomic bomb %d at %d,%d tactical strike on a stack of %d units at %d,%d (%s)\n", GC.getGameINLINE().getGameTurn(), getID(),
		getX_INLINE(), getY_INLINE(), iBestCount, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(),
		pBestPlot->isCity() ? "city" : (pBestPlot->isWater() ? "sea" : "open land"));
	gDLL->logMsg("WW2_Nuclear.log", szLine);
	getGroup()->pushMission(MISSION_NUKE, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}

// WWII in the Pacific+ (build 30; Tigran, 20 Dec 2026: "Weight home islands"). In game 3 the four US bombs went to
// Addu, the safe base in reach of the big conquered cities of Southeast Asia, and fell on Palembang, Rangoon and
// Phuket. Now, for AI America's bombs (the nuclear program player) while an enemy city stands on the home islands:
// 1. a home-island city in range (canNukeAt) is bombed first, the biggest one: returns 1; build 31: carriers and
//    battleships seen in its port count as size (on turn 140 of a 22 Dec 2026 game 4 crippled ones lay in Osaka, in
//    view, and the bomb fell on Hakodate);
// 2. otherwise the bomb is held for them during its first WW2_AI_NUKE_HOLD_TURNS (15) turns: returns 2, and the
//    caller drops nothing elsewhere and sends it to a base that reaches the home islands (AI_ww2NukeForwardBase(true));
// 3. after that, or with no home-island city left, the old rules: returns 0 (home-island cities still count
//    WW2_AI_NUKE_HOME_WEIGHT times in the base choice).
// Cost: one pass over the enemy cities for one bomb a turn; no path search. Ends in one mission, no loop.
int CvUnitAI::AI_ww2NukeHomeIslands()
{
	const bool bHomeFirst = ww2NukeHomeFirst(getTeam()); // build 36: every computer nation, also from a ship, no time limit
	if (!bHomeFirst && (!GET_PLAYER(getOwnerINLINE()).AI_isWW2NuclearProgram() || isCargo()))
	{
		return 0;
	}
	CvArea* pHome = ww2NukeHomeArea();
	if (pHome == NULL)
	{
		return 0;
	}
	CvCity* pBest = NULL;
	int iBestPop = 0;
	bool bAnyHome = false;
	int iLoop;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (!kEnemy.isAlive() || !isEnemy(kEnemy.getTeam()))
		{
			continue;
		}
		for (CvCity* pCity = kEnemy.firstCity(&iLoop); pCity != NULL; pCity = kEnemy.nextCity(&iLoop))
		{
			if (pCity->area() != pHome || ww2NukeCityTooSmall(pCity, getTeam())) // build 32: nor hold a bomb for a size 1 city
			{
				continue;
			}
			bAnyHome = true;
			int iSize = pCity->getPopulation() + ww2NukeShipValue(pCity->plot(), getTeam());
			if (iSize > iBestPop && canNukeAt(plot(), pCity->getX_INLINE(), pCity->getY_INLINE()))
			{
				iBestPop = iSize;
				pBest = pCity;
			}
		}
	}
	if (!bAnyHome)
	{
		return 0;
	}
	if (pBest != NULL)
	{
		CvString szLine;
		szLine.Format("turn %d: atomic bomb %d at %d,%d goes for the home islands: %S (%d,%d), size %d, big ships count %d\n", GC.getGameINLINE().getGameTurn(), getID(),
			getX_INLINE(), getY_INLINE(), pBest->getName().GetCString(), pBest->getX_INLINE(), pBest->getY_INLINE(), pBest->getPopulation(), iBestPop - pBest->getPopulation());
		gDLL->logMsg("WW2_Nuclear.log", szLine);
		getGroup()->pushMission(MISSION_NUKE, pBest->getX_INLINE(), pBest->getY_INLINE());
		return 1;
	}
	static int s_iHold = -1;
	if (s_iHold < 0)
	{
		s_iHold = std::max(0, GC.getDefineINT("WW2_AI_NUKE_HOLD_TURNS"));
	}
	int iAge = GC.getGameINLINE().getGameTurn() - getGameTurnCreated();
	if (iAge < s_iHold || bHomeFirst)
	{
		CvString szWhy;
		if (bHomeFirst)
		{
			szWhy.Format("held for the home islands (turn %d, one of the first bombs, no time limit): no home-island city in range here", iAge + 1);
		}
		else
		{
			szWhy.Format("held for the home islands (turn %d of %d): no home-island city in range here", iAge + 1, s_iHold);
		}
		ww2LogNukeSkip(this, szWhy);
		return 2;
	}
	return 0;
}

bool CvUnitAI::AI_ww2NukeForwardBase(bool bHomeOnly)
{
	static int iDanger = -1;
	if (iDanger < 0)
	{
		iDanger = std::max(0, GC.getDefineINT("WW2_AI_NUKE_DANGER_RANGE"));
	}
	static int iHomeWeight = -1;
	if (iHomeWeight < 0)
	{
		iHomeWeight = std::max(1, GC.getDefineINT("WW2_AI_NUKE_HOME_WEIGHT"));
	}
	CvArea* pHomeArea = ww2NukeHomeArea();
	std::vector<CvCity*> apEnemy;
	std::vector<int> aiValue;
	bool bAnyTarget = false;
	int iLoop;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (!kEnemy.isAlive() || !isEnemy(kEnemy.getTeam()))
		{
			continue;
		}
		for (CvCity* pCity = kEnemy.firstCity(&iLoop); pCity != NULL; pCity = kEnemy.nextCity(&iLoop))
		{
			bool bHome = (pHomeArea != NULL && pCity->area() == pHomeArea);
			if ((bHomeOnly && !bHome) || ww2NukeCityTooSmall(pCity, getTeam())) // build 32: no base is chosen for a size 1 city
			{
				continue;
			}
			int iValue = -99 + std::max(0, 15 * pCity->getPopulation() - 20);
			if (pCity->plot()->getBonusType() != NO_BONUS)
			{
				iValue += 20;
			}
			if (bHome) // build 30: the home islands count WW2_AI_NUKE_HOME_WEIGHT times (any size)
			{
				iValue = std::max(iValue, 1) * iHomeWeight;
			}
			apEnemy.push_back(pCity);
			aiValue.push_back(std::max(0, iValue));
			if (iValue > 0)
			{
				bAnyTarget = true;
			}
		}
	}
	if (!bAnyTarget)
	{
		ww2LogNukeSkip(this, "no enemy city is worth a bomb (size 8 or more), stock moves");
		return false;
	}

	int iRange = airRange();
	CvPlot* pBestPlot = NULL;
	int iBestScore = 0;
	int iHereScore = 0;
	CvPlot* pNearestPlot = NULL; // build 30, home mode: the base closest to the home islands, if none reaches them
	int iNearest = MAX_INT;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kFriend = GET_PLAYER((PlayerTypes)iP);
		if (!kFriend.isAlive() || kFriend.getTeam() != getTeam())
		{
			continue;
		}
		for (CvCity* pCity = kFriend.firstCity(&iLoop); pCity != NULL; pCity = kFriend.nextCity(&iLoop))
		{
			CvPlot* pPlot = pCity->plot();
			bool bHere = atPlot(pPlot);
			if (!bHere && !canMoveInto(pPlot))
			{
				continue;
			}
			if (pPlot->plotCount(PUF_canDefend, -1, -1, NO_PLAYER, getTeam()) < 2)
			{
				continue;
			}
			int iReach = 0;
			int iRisk = 0;
			for (int iE = 0; iE < (int)apEnemy.size(); iE++)
			{
				int iDist = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), apEnemy[iE]->getX_INLINE(), apEnemy[iE]->getY_INLINE());
				if (bHomeOnly && iDist < iNearest)
				{
					iNearest = iDist;
					pNearestPlot = pPlot;
				}
				if (iDist <= iRange)
				{
					iReach += aiValue[iE];
				}
				if (iDist <= iDanger)
				{
					iRisk++;
				}
			}
			if (iReach <= 0)
			{
				continue;
			}
			// build 30: a base that reaches the home islands may stand closer to danger (half the risk penalty)
			int iScore = (int)(((__int64)iReach * 100) / (100 + (bHomeOnly ? 25 : 50) * iRisk));
			if (bHere)
			{
				iHereScore = iScore;
			}
			if (iScore > iBestScore)
			{
				iBestScore = iScore;
				pBestPlot = pPlot;
			}
		}
	}
	if (pBestPlot == NULL && bHomeOnly && pNearestPlot != NULL)
	{
		// build 36: it waits where it is, safe at home, and flies out once a base reaches the home islands. Before, it hopped
		// to the closest base first (Attu in the game of 28 Dec 2026) and lost about three turns there and back. Only a bomb
		// in a city with fewer than two defenders or with enemies next to it still moves to the closest base.
		CvCity* pWaitCity = plot()->getPlotCity();
		if (pWaitCity != NULL && pWaitCity->getTeam() == getTeam() && !atPlot(pNearestPlot)
			&& plot()->plotCount(PUF_canDefend, -1, -1, NO_PLAYER, getTeam()) >= 2
			&& GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2, false) == 0)
		{
			CvString szWhy;
			szWhy.Format("waits here, no base reaches the home islands yet (closest %S, %d tiles, range %d)", pNearestPlot->getPlotCity()->getName().GetCString(), iNearest, iRange);
			ww2LogNukeSkip(this, szWhy);
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		// build 30: no base reaches the home islands yet; the bomb waits at the one closest to them
		if (atPlot(pNearestPlot))
		{
			CvString szWhy;
			szWhy.Format("waits at the base closest to the home islands (%d tiles, range %d)", iNearest, iRange);
			ww2LogNukeSkip(this, szWhy);
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		CvString szLine;
		szLine.Format("turn %d: atomic bomb %d at %d,%d rebases to %S (%d,%d), the base closest to the home islands (%d tiles, range %d)\n", GC.getGameINLINE().getGameTurn(), getID(),
			getX_INLINE(), getY_INLINE(), pNearestPlot->getPlotCity()->getName().GetCString(), pNearestPlot->getX_INLINE(), pNearestPlot->getY_INLINE(), iNearest, iRange);
		gDLL->logMsg("WW2_Nuclear.log", szLine);
		getGroup()->pushMission(MISSION_MOVE_TO, pNearestPlot->getX_INLINE(), pNearestPlot->getY_INLINE());
		return true;
	}
	if (pBestPlot == NULL)
	{
		ww2LogNukeSkip(this, "no team city with 2 or more defenders reaches a target, stock moves");
		return false;
	}
	// Build 30 fix: an air move needs no path. CvSelectionGroup::groupPathTo moves an air group straight to any
	// city it canMoveInto (checked above); the path finder tests every tile on the way with canMoveThrough, which
	// an air unit fails on any tile that is not a friendly city, so the old generatePath test here failed for every
	// base more than one tile away and the bombs waited in Sacramento for the rest of the game.
	if (atPlot(pBestPlot))
	{
		CvString szWhy;
		szWhy.Format("waits at its best base (score %d), no target there right now", iBestScore);
		ww2LogNukeSkip(this, szWhy);
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	if (iHereScore * 10 >= iBestScore * 9)
	{
		CvString szWhy;
		szWhy.Format("stays: here scores %d, best base %S scores %d", iHereScore, pBestPlot->getPlotCity()->getName().GetCString(), iBestScore);
		ww2LogNukeSkip(this, szWhy);
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	CvString szLine;
	szLine.Format("turn %d: atomic bomb %d at %d,%d rebases to %S (%d,%d), score %d (here %d)\n", GC.getGameINLINE().getGameTurn(), getID(),
		getX_INLINE(), getY_INLINE(), pBestPlot->getPlotCity()->getName().GetCString(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iBestScore, iHereScore);
	gDLL->logMsg("WW2_Nuclear.log", szLine);
	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}


// WWII in the Pacific+ (build 30): the AI's MacArthur. He keeps a group of his own and stays in the city of his team he
// is in (Manila at the start; Brisbane or the capital after he is killed in the field; Manila again when it is retaken).
// Build 30 (Tigran, 21 Dec 2026: "can we encourage MacArthur joining task force on board of transport?"): he sails with a
// strong US task force (CvPlayerAI::AI_ww2MacArthurMayBoard): forming in his port, he boards one of its transports; one
// forming within WW2_AI_MACARTHUR_TF_RANGE tiles on his land, he walks there. Aboard he stays while it forms and sails,
// and goes ashore into its target city once his side holds it; back in port with no such task force he steps off.
// Outside a city he walks to the nearest one of his team. Cost: a pass over the US task forces and at most one path
// search a turn. Every turn ends in MISSION_SKIP, one load or one MISSION_MOVE_TO, so it cannot loop.
/* WWII in the Pacific+ (Tigranes, build 32; Tigran, 22 Dec: "med evac and land transports, not assault machines"):    */
/* an AI early helicopter, in this order: with a Garrison aboard it flies to the own city within 3 turns that lacks    */
/* defenders (threatened and close ones first) and sets it down there; in a city with a Garrison to spare it picks one  */
/* up for such a city; otherwise it goes to the own city with the most wounded land units (Medic) and stays there as a */
/* defender; outside a city it flies home. It never attacks, pillages or looks for Forts. Cost: at most 4 helicopters  */
/* a nation, one pass over its cities each, and a path only for cities that qualify and can beat the best so far.      */
/* Build 36: the Garrison part is a function of its own, because Nationalist China's Armored Trucks use it as well.    */
/* It returns true when the unit has its order for now, false when there is nothing to carry.                          */
bool CvUnitAI::AI_ww2CarryGarrison()
{
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() != getOwnerINLINE())
	{
		pHere = NULL;
	}

	// this helicopter (reserve AI) and the Garrison aboard both count as defenders of the tile, so 2 are taken off
	if (hasCargo() && pHere != NULL && !pHere->AI_isDefended(-2))
	{
		unloadAll();
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// a Garrison this city can spare: whole, not dug in (Immobile Garrison), not moved this turn. Nationalist China's
	// capital spares none: AI_ww2KMTCapitalDefense would call another unit there in its place.
	CvUnit* pGarrison = NULL;
	if (!hasCargo() && pHere != NULL && !isHurt() && pHere != kOwner.AI_ww2KMTCapital() && pHere->AI_isDefended(-2) && kOwner.AI_getPlotDanger(plot(), 2, false) == 0)
	{
		CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
		while (pUnitNode != NULL && pGarrison == NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = plot()->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit != this && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && !pLoopUnit->isCargo()
				&& pLoopUnit->getSpecialUnitType() == specialCargo() // build 36: a Garrison, not a Spy or a general
				&& !pLoopUnit->isHurt() && pLoopUnit->maxMoves() > 0 && !pLoopUnit->hasMoved() && pLoopUnit->canLoadUnit(this, plot()))
			{
				pGarrison = pLoopUnit;
			}
		}
	}

	CvCity* pBest = NULL;
	int iBestValue = 0;
	int iLoop;
	int iRange = std::max(12, 3 * baseMoves()); // 12 tiles, also for the truck (2 moves): roads take it that far in 3 turns
	if (hasCargo() || pGarrison != NULL)
	{
		for (CvCity* pCity = kOwner.firstCity(&iLoop); pCity != NULL; pCity = kOwner.nextCity(&iLoop))
		{
			if (pCity == pHere || pCity->area() != area() || plotDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()) > iRange)
			{
				continue;
			}
			if (pCity->AI_isDefended() || kOwner.AI_plotTargetMissionAIs(pCity->plot(), MISSIONAI_GUARD_CITY, getGroup()) > 0)
			{
				continue; // enough defenders, or another unit is on its way to guard it
			}
			// the best this city could score is with a path of 0 turns: skip the path when that is not enough
			int iValue = 10 + ((kOwner.AI_getPlotDanger(pCity->plot(), 2, false) > 0) ? 10 : 0);
			if (iValue <= iBestValue)
			{
				continue;
			}
			int iPathTurns;
			if (!generatePath(pCity->plot(), 0, true, &iPathTurns) || iPathTurns > 3)
			{
				continue;
			}
			iValue -= 2 * iPathTurns;
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBest = pCity;
			}
		}
	}
	if (pBest != NULL)
	{
		if (pGarrison != NULL)
		{
			pGarrison->setTransportUnit(this);
		}
		if (hasCargo())
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBest->getX_INLINE(), pBest->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, pBest->plot());
			return true;
		}
	}
	if (hasCargo())
	{
		// no city needs the Garrison any more: down in the nearest own city, or wait for a way home
		if (pHere != NULL)
		{
			unloadAll();
		}
		else if (AI_retreatToCity())
		{
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	return false;
}


void CvUnitAI::AI_ww2HelicopterMove()
{
	if (AI_ww2CarryGarrison())
	{
		return;
	}
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() != getOwnerINLINE())
	{
		pHere = NULL;
	}
	CvCity* pBest = NULL;
	int iBestValue = 0;
	int iLoop;

	// medevac: the own city with the most wounded land units; the one it stands in wins unless another has 2 more
	if (!isHurt())
	{
		pBest = NULL;
		iBestValue = 0;
		for (int iPass = 0; iPass < 2; iPass++)
		{
			for (CvCity* pCity = kOwner.firstCity(&iLoop); pCity != NULL; pCity = kOwner.nextCity(&iLoop))
			{
				if ((iPass == 0) != (pCity == pHere) || pCity->area() != area()
					|| plotDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()) > 3 * baseMoves())
				{
					continue;
				}
				int iWounded = 0;
				bool bHelicopter = false;
				CLLNode<IDInfo>* pUnitNode = pCity->plot()->headUnitNode();
				while (pUnitNode != NULL)
				{
					CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pCity->plot()->nextUnitNode(pUnitNode);
					if (pLoopUnit == NULL || pLoopUnit == this || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->getTeam() != getTeam())
					{
						continue;
					}
					if (isWW2Helicopter(pLoopUnit->getUnitType()))
					{
						bHelicopter = true;
					}
					else if (pLoopUnit->isHurt())
					{
						iWounded++;
					}
				}
				if (iPass == 0)
				{
					iBestValue = iWounded + 1;
					continue;
				}
				if (bHelicopter || iWounded <= iBestValue || kOwner.AI_plotTargetMissionAIs(pCity->plot(), MISSIONAI_GROUP, getGroup()) > 0)
				{
					continue; // one ambulance per city is enough
				}
				int iPathTurns;
				if (generatePath(pCity->plot(), 0, true, &iPathTurns) && iPathTurns <= 3)
				{
					iBestValue = iWounded;
					pBest = pCity;
				}
			}
		}
		if (pBest != NULL)
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBest->getX_INLINE(), pBest->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pBest->plot());
			return;
		}
	}
	if (pHere == NULL && AI_retreatToCity())
	{
		return;
	}
	getGroup()->pushMission(MISSION_SKIP);
}


void CvUnitAI::AI_ww2MacArthurMove()
{
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	if (isWW2MacArthurInTokyo(this)) // build 32: he governs occupied Japan
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (isCargo())
	{
		CvPlot* pAshore = NULL;
		int iStay = kOwner.AI_ww2MacArthurAboard(this, pAshore);
		if (pAshore != NULL && canMove() && canMoveInto(pAshore))
		{
			bool bPath = generatePath(pAshore, 0, false);
			getGroup()->pushMission(MISSION_MOVE_TO, pAshore->getX_INLINE(), pAshore->getY_INLINE());
			// build 36: on turn 69 of the 28 Dec 2026 game the move to Saipan was refused and he was asked again 100 times,
			// until the stuck-unit guard stopped him. A refused move now means that he waits aboard this turn; the log says why.
			if (plot() != pAshore && getGroup()->readyToMove())
			{
				logWW2MacArthur(CvString::format("AI: MacArthur cannot go ashore into %S (%d,%d) yet and waits aboard (path %s, enemies in reach of it %d)",
					pAshore->getPlotCity()->getName().GetCString(), pAshore->getX_INLINE(), pAshore->getY_INLINE(), bPath ? "found" : "refused", kOwner.AI_getPlotDanger(pAshore)));
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
			logWW2MacArthur(CvString::format("AI: MacArthur goes ashore from his task force into %S (%d,%d)", pAshore->getPlotCity()->getName().GetCString(),
				pAshore->getX_INLINE(), pAshore->getY_INLINE()));
			return;
		}
		if (iStay == 1)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
		unload();
		logWW2MacArthur(CvString::format("AI: MacArthur steps ashore in port at (%d,%d)", getX_INLINE(), getY_INLINE()));
	}
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getTeam() == getTeam())
	{
		CvUnit* pShip = kOwner.AI_ww2MacArthurTransportHere(this);
		if (pShip != NULL)
		{
			setTransportUnit(pShip);
			if (getTransportUnit() == pShip)
			{
				logWW2MacArthur(CvString::format("AI: MacArthur boards %S in %S (%d,%d) to sail with its task force", pShip->getName().GetCString(),
					pHere->getName().GetCString(), getX_INLINE(), getY_INLINE()));
			}
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
	CvPlot* pStaging = kOwner.AI_ww2MacArthurStagingNear(this);
	if (pStaging != NULL && generatePath(pStaging, 0, true))
	{
		logWW2MacArthur(CvString::format("AI: MacArthur at (%d,%d) walks to %S (%d,%d) to join a task force", getX_INLINE(), getY_INLINE(),
			pStaging->getPlotCity()->getName().GetCString(), pStaging->getX_INLINE(), pStaging->getY_INLINE()));
		getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE());
		return;
	}
	if (pHere != NULL && pHere->getTeam() == getTeam())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	CvCity* pBest = NULL;
	int iBest = MAX_INT;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iP);
		if (!kPlayer.isAlive() || kPlayer.getTeam() != getTeam())
		{
			continue;
		}
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			int iDist = plotDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE());
			if (pCity->area() == area() && iDist < iBest)
			{
				iBest = iDist;
				pBest = pCity;
			}
		}
	}
	if (pBest != NULL && generatePath(pBest->plot(), 0, true))
	{
		logWW2MacArthur(CvString::format("AI: MacArthur at (%d,%d) is outside a city and walks to %S (%d,%d)", getX_INLINE(), getY_INLINE(),
			pBest->getName().GetCString(), pBest->getX_INLINE(), pBest->getY_INLINE()));
		getGroup()->pushMission(MISSION_MOVE_TO, pBest->getX_INLINE(), pBest->getY_INLINE());
		return;
	}
	getGroup()->pushMission(MISSION_SKIP);
}


void CvUnitAI::AI_workerSeaMove()
{
	PROFILE_FUNC();

	CvCity* pCity;
	
	int iI;

	if (!(getGroup()->canDefend()))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()) > 0)
		{
			if (AI_retreatToCity())
			{
				return;
			}
		}
	}

	if (AI_improveBonus(20))
	{
		return;
	}

	if (AI_improveBonus(10))
	{
		return;
	}

	if (AI_improveBonus())
	{
		return;
	}
	
	if (isHuman())
	{
		FAssert(isAutomated());
		if (plot()->getBonusType() != NO_BONUS)
		{
			if ((plot()->getOwnerINLINE() == getOwnerINLINE()) || (!plot()->isOwned()))
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}
		
		for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot* pLoopPlot = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)iI);
			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->getBonusType() != NO_BONUS)
				{
					if (pLoopPlot->isValidDomainForLocation(*this))
					{
						getGroup()->pushMission(MISSION_SKIP);
						return;						
					}					
				}
			}
		}
	}
	
	if (!(isHuman()) && (AI_getUnitAIType() == UNITAI_WORKER_SEA))
	{
		pCity = plot()->getPlotCity();

		if (pCity != NULL)
		{
			if (pCity->getOwnerINLINE() == getOwnerINLINE())
			{
				if (pCity->AI_neededSeaWorkers() == 0)
				{
					if (GC.getGameINLINE().getElapsedGameTurns() > 10)
					{
						if (GET_PLAYER(getOwnerINLINE()).calculateUnitCost() > 0)
						{
							scrap();
							return;
						}
					}
				}
				else
				{
					// WW2 build 19: this used to scrap the ship ("probably icelocked"). In this mod the usual cause is a
					// resource it may not reach right now (enemy warships near, or another ship already on it), so the
					// city built a new ship next turn and scrapped it again: the build-and-scrap loop. Now only a ship
					// beyond the number still needed in this sea is scrapped; the others wait in port for the way to clear.
					CvArea* pWaterArea = pCity->waterArea();
					if (pWaterArea != NULL && GET_PLAYER(getOwnerINLINE()).AI_totalWaterAreaUnitAIs(pWaterArea, UNITAI_WORKER_SEA) > pCity->AI_neededSeaWorkers())
					{
						scrap();
						return;
					}
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}	
			}
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_barbAttackSeaMove()
{
	PROFILE_FUNC();

	if (GC.getGameINLINE().getSorenRandNum(2, "AI Barb") == 0)
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}

	if (AI_anyAttack(2, 25))
	{
		return;
	}

	if (AI_pillageRange(4))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_pirateSeaMove()
{
	PROFILE_FUNC();

	CvArea* pWaterArea;

	if (plot()->isCity())
	{
		if (AI_heal())
		{
			return;
		}
	}
	if (plot()->isOwned() && (plot()->getTeam() == getTeam()))
	{
		if (AI_anyAttack(2, 30))
		{
			return;			
		}
		
		if (AI_protect(30))
		{
			return;
		}
		
		if (((AI_getBirthmark() / 8) % 2) == 0)
		{
			if (AI_group(UNITAI_PIRATE_SEA, 1, 0))
			{
				return;
			}
		}
	}
	else
	{
		if (AI_anyAttack(2, 51))
		{
			return;
		}
	}

	
	if (GC.getGame().getSorenRandNum(10, "AI Pirate Explore") == 0)
	{
		pWaterArea = plot()->waterArea();

		if (pWaterArea != NULL)
		{
			if (pWaterArea->getNumUnrevealedTiles(getTeam()) > 0)
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_areaMissionAIs(pWaterArea, MISSIONAI_EXPLORE, getGroup()) < (GET_PLAYER(getOwnerINLINE()).AI_neededExplorers(pWaterArea)))
				{
					if (AI_exploreRange(2))
					{
						return;
					}
				}
			}
		}
	}

	if (GC.getGame().getSorenRandNum(11, "AI Pirate Pillage") == 0)
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}
	
	//Includes heal and retreat to sea routines.
	if (AI_pirateBlockade())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_attackSeaMove()
{
	PROFILE_FUNC();

	if (AI_seaRetreatFromCityDanger())
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - sea bombard AI formally DCM 1.7 AI_RbombardCity()
	// Dale - RB: Field Bombard START
	//if (AI_RbombardCity())
	//{
	//	return;
	//}
	if (AI_RbombardNaval())
	{
		return;
	}
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/

	// WW2 build 31: free warships look for Japan's carriers and battleships at sea
	if (AI_ww2HuntBigShips())
	{
		return;
	}

	if (AI_anyAttack(1, 35))
	{
		return;
	}

	// WW2 build 21 (US assist 4): a lone AI US warship joins the loaded Liberty ships at the front port
	if (AI_ww2EscortToStaging())
	{
		return;
	}
	
	if (AI_anyAttack(2, 40))
	{
		return;
	}

	// WW2 supply rule: sink enemy ships that cut off our cities
	if (AI_breakWW2Blockade(4, 40))
	{
		return;
	}
	
	if (AI_seaBombardRange(6))
	{
		return;
	}
	
	if (AI_heal(50, 3))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, /*iMaxGroup*/ 4, 1, -1, true, false, false, /*iMaxPath*/ 5))
	{
		return;
	}
	
	if (AI_group(UNITAI_ATTACK_SEA, /*iMaxGroup*/ 1, -1, -1, true, false, false, /*iMaxPath*/ 3))
	{
		return;
	}
	
	if (!plot()->isOwned() || !isEnemy(plot()->getTeam()))
	{
		if (AI_shadow(UNITAI_ASSAULT_SEA, 4, 34))
		{
			return;
		}
		
		if (AI_shadow(UNITAI_CARRIER_SEA, 4, 51))
		{
			return;
		}
		if (AI_group(UNITAI_ASSAULT_SEA, -1, 4, -1, false, false, false))
		{
			return;
		}
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, 1, -1, false, false, false))
	{
		return;
	}
	
	if (plot()->isOwned() && (isEnemy(plot()->getTeam())))
	{
		if (AI_blockade())
		{
			return;
		}
	}

	if (AI_pillageRange(4))
	{
		return;
	}
	
	if (AI_protect(35))
	{
		return;
	}

	// WW2 (build 15): a strong British fleet sails out instead of idling in a far port
	if (AI_ww2FleetSortie())
	{
		return;
	}

	if (AI_travelToUpgradeCity())
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_reserveSeaMove()
{
	PROFILE_FUNC();

	if (AI_seaRetreatFromCityDanger())
	{
		return;
	}

	if (AI_guardBonus(30))
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	// WW2 build 31: free warships look for Japan's carriers and battleships at sea
	if (AI_ww2HuntBigShips())
	{
		return;
	}

	if (AI_anyAttack(1, 55))
	{
		return;
	}

	// WW2 build 21 (US assist 4): a lone AI US warship joins the loaded Liberty ships at the front port
	if (AI_ww2EscortToStaging())
	{
		return;
	}
	
	if (AI_seaBombardRange(6))
	{
		return;
	}
	
	if (AI_protect(40))
	{
		return;
	}
	
	if (AI_shadow(UNITAI_SETTLER_SEA, 1, -1, true))
	{
		return;
	}
	
	if (AI_group(UNITAI_RESERVE_SEA, 1))
	{
		return;
	}
	
	if (bombardRate() > 0)
	{
		if (AI_shadow(UNITAI_ASSAULT_SEA, 2, 30, true))
		{
			return;
		}
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (AI_anyAttack(3, 45))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

	if (!isNeverInvisible())
	{
		if (AI_anyAttack(5, 35))
		{
			return;
		}
	}

	if (AI_travelToUpgradeCity())
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_escortSeaMove()
{
	PROFILE_FUNC();

//	// if we have cargo, possibly convert to UNITAI_ASSAULT_SEA (this will most often happen with galleons)
//	// note, this should not happen when we are not the group head, so escort galleons are fine joining a group, just not as head
//	if (hasCargo() && (getUnitAICargo(UNITAI_ATTACK_CITY) > 0 || getUnitAICargo(UNITAI_ATTACK) > 0))
//	{
//		// non-zero AI_unitValue means that UNITAI_ASSAULT_SEA is valid for this unit (that is the check used everywhere)
//		if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_ASSAULT_SEA, NULL) > 0)
//		{
//			// save old group, so we can merge it back in
//			CvSelectionGroup* pOldGroup = getGroup();
//
//			// this will remove this unit from the current group
//			AI_setUnitAIType(UNITAI_ASSAULT_SEA);
//
//			// merge back the rest of the group into the new group
//			CvSelectionGroup* pNewGroup = getGroup();
//			if (pOldGroup != pNewGroup)
//			{
//				pOldGroup->mergeIntoGroup(pNewGroup);
//			}
//
//			// perform assault sea action
//			AI_assaultSeaMove();
//			return;
//		}
//	}

	if (AI_seaRetreatFromCityDanger())
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	if (AI_anyAttack(1, 55))
	{
		return;
	}

	// WW2 build 21 (US assist 4): a lone AI US warship joins the loaded Liberty ships at the front port
	if (AI_ww2EscortToStaging())
	{
		return;
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, /*iMaxOwnUnitAI*/ 0, -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
		
	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 0, -1, /*bIgnoreFaster*/ true, false, false, /*iMaxPath*/ 3))
	{
		return;
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (AI_pillageRange(2))
	{
		return;
	}
	
	if (AI_group(UNITAI_MISSILE_CARRIER_SEA, 1, 1, true))
	{
		return;
	}

	if (AI_group(UNITAI_ASSAULT_SEA, 1, /*iMaxOwnUnitAI*/ 0, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
	
	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 2, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, /*iMaxOwnUnitAI*/ 2, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
	
	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 4, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ true))
	{
		return;
	}	

	if (AI_heal())
	{
		return;
	}

	if (AI_travelToUpgradeCity())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_exploreSeaMove()
{
	PROFILE_FUNC();

	if (AI_seaRetreatFromCityDanger())
	{
		return;
	}

	CvArea* pWaterArea = plot()->waterArea();

	if (!isHuman())
	{
		if (AI_anyAttack(1, 60))
		{
			return;
		}
	}
	
	if (!isHuman() && !isBarbarian()) //XXX move some of this into a function? maybe useful elsewhere
	{
		//Obsolete?
		int iValue = GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), AI_getUnitAIType(), area());
		int iBestValue = GET_PLAYER(getOwnerINLINE()).AI_bestAreaUnitAIValue(AI_getUnitAIType(), area());
		
		if (iValue < iBestValue)
		{
			//Transform
			if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_WORKER_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_WORKER_SEA);
				return;
			}
			
			if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_PIRATE_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_PIRATE_SEA);
				return;
			}
			
			if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_MISSIONARY_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_MISSIONARY_SEA);
				return;
			}
			
			if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_RESERVE_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_RESERVE_SEA);
				return;
			}
			scrap();
		}		
	}

	if (getDamage() > 0)
	{
		// WW2 build 30: a ship heals only in port (a heal order at sea would fail and repeat up to 100 times a turn)
		if (AI_ww2ShipToPort(0, 12))
		{
			return;
		}
	}

	if (!isHuman())
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}

	if (AI_exploreRange(4))
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillageRange(4))
		{
			return;
		}
	}

	if (AI_explore())
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillage())
		{
			return;
		}
	}
	
	if (!isHuman())
	{
		if (AI_travelToUpgradeCity())
		{
			return;
		}
	}

	if (!(isHuman()) && (AI_getUnitAIType() == UNITAI_EXPLORE_SEA))
	{
		pWaterArea = plot()->waterArea();

		if (pWaterArea != NULL)
		{
			if (GET_PLAYER(getOwnerINLINE()).AI_totalWaterAreaUnitAIs(pWaterArea, UNITAI_EXPLORE_SEA) > GET_PLAYER(getOwnerINLINE()).AI_neededExplorers(pWaterArea))
			{
				if (GET_PLAYER(getOwnerINLINE()).calculateUnitCost() > 0)
				{
					scrap();
					return;
				}
			}
		}
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


static CvCity* ww2CityOnOrNextTo(const CvPlot* pPlot);	// WW2 build 21, defined near AI_ww2Airlift

void CvUnitAI::AI_assaultSeaMove()
{
	PROFILE_FUNC();

	FAssert(AI_getUnitAIType() == UNITAI_ASSAULT_SEA);

	// WWII in the Pacific+ (build 27d): an AI US front Liberty ship in a mainland port sails to the Pearl Harbor hub
	if (AI_ww2USFrontToHub())
	{
		return;
	}

	bool bEmpty = !getGroup()->hasCargo();
	if (bEmpty)
	{
		if (AI_anyAttack(1, 65))
		{
			return;
		}
		if (AI_anyAttack(1, 40))
		{
			return;
		}
	}
	bool bAttack = false;
	bool bLandWar = false;
	bool bIsCity = plot()->isCity();
	int iTargetStackSize = std::max(4, 1 + (AI_stackOfDoomExtra()));
	int iCargo = getGroup()->getCargo();
	bool bFull = getGroup()->AI_isFull();
	
	AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
	bLandWar = !isBarbarian() && ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));
	
	// WWII in the Pacific+ (Tigranes, build 17): a port on an island where the team has cities but not its
	// main land (Johnston, Australia for the Commonwealth) is AREAAI_ASSAULT_ASSIST. Troops loaded there
	// (AI_load accepts it) but the transports only sailed from AREAAI_ASSAULT, so they waited forever.
	bool bAssaultArea = (eAreaAIType == AREAAI_ASSAULT || eAreaAIType == AREAAI_ASSAULT_ASSIST);

	// WWII in the Pacific+ (Tigranes, build 18): naval phases 3-4. An AI invasion sails with
	// WW2_AI_INVASION_SIZE (4) loaded land units instead of 5 to 10. Loaded transports gather in the port
	// nearest the team's invasion target (CvPlayerAI::AI_ww2InvasionTargets) and strike together once the
	// port holds 4 loaded units and twice the defenders seen in the target, or after
	// WW2_AI_INVASION_GATHER_TURNS (10) turns with at least 3. A transport at sea with fewer than 4 units
	// no longer lands alone (one Transport carries one unit, so it always counted as full): it goes back to
	// the staging port. Once a stack has sailed for a target it keeps going (no gather/strike bouncing).
	bool bWW2 = !isBarbarian() && !isHuman();
	// WW2 build 21 (US assist 3): the AI US gathers WW2_AI_INVASION_SIZE_US (6) troops in WW2_AI_INVASION_GATHER_TURNS_US
	// (6) turns instead of 4 in 10; see the gather block below. Other nations keep the build 18 numbers.
	bool bWW2US = bWW2 && GET_PLAYER(getOwnerINLINE()).AI_isWW2America();
	if (bWW2US && !bLandWar)
	{
		// build 21 (US assist 2): a US port on an island with no land war gathers and sails like an assault port,
		// so troops picked up on a small island such as Bora Bora (maybe a neutral area) are taken to the front
		bAssaultArea = true;
	}
	int iWW2Size = 0;
	CvCity* pWW2Target = NULL;
	CvCity* pWW2Staging = NULL;
	bool bWW2JoinTransports = false;
	if (bWW2)
	{
		iWW2Size = std::max(2, GC.getDefineINT(bWW2US ? "WW2_AI_INVASION_SIZE_US" : "WW2_AI_INVASION_SIZE"));
		iTargetStackSize = iWW2Size;
		if (iCargo == 0)
		{
			m_iWW2GatherTurn = -1;
		}
		else
		{
			if (bIsCity && m_iWW2GatherTurn < 0)
			{
				m_iWW2GatherTurn = GC.getGameINLINE().getGameTurn();
			}
			AI_ww2InvasionPlan(pWW2Target, pWW2Staging);
		}

		// WW2 build 19 (island hopping phase 2): an empty transport that has waited WW2_AI_EMPTY_HULL_TURNS
		// (5) turns in a port where no troops wait for it sails to the own port on the same sea where the
		// most landing troops wait without hulls (13 empty Dutch Transports sat in Medan while British stacks
		// waited in Vancouver and Weipa with none). One city loop and one path check, only for such a hull,
		// and the wait counter starts again after each move, so it cannot shuttle every turn.
		if (iCargo == 0 && bIsCity && plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			int iTurnNow = GC.getGameINLINE().getGameTurn();
			int iPlotIndex = GC.getMapINLINE().plotNumINLINE(getX_INLINE(), getY_INLINE());
			if (m_iWW2IdlePlot != iPlotIndex || m_iWW2IdleSince < 0 || m_iWW2IdleSince > iTurnNow)
			{
				m_iWW2IdlePlot = iPlotIndex;
				m_iWW2IdleSince = iTurnNow;
			}
			else if (iTurnNow - m_iWW2IdleSince >= std::max(1, GC.getDefineINT("WW2_AI_EMPTY_HULL_TURNS")))
			{
				CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
				int iTroopsHere = plot()->plotCount(PUF_isUnitAIType, UNITAI_ATTACK_CITY, -1, getOwnerINLINE()) + plot()->plotCount(PUF_isUnitAIType, UNITAI_ATTACK, -1, getOwnerINLINE());
				if (bWW2US)
				{
					// build 21 (US assist 2): counter units and artillery wait for hulls too (artillery at half weight)
					iTroopsHere += plot()->plotCount(PUF_isUnitAIType, UNITAI_COUNTER, -1, getOwnerINLINE()) + plot()->plotCount(PUF_isUnitAIType, UNITAI_COLLATERAL, -1, getOwnerINLINE()) / 2;
				}
				int iHullsHere = plot()->plotCount(PUF_isUnitAIType, UNITAI_ASSAULT_SEA, -1, getOwnerINLINE());
				// build 22: an AI US hull also looks for work when troops here have not boarded it for three
				// waits (one Liberty Ship sat empty from turn 38 to 68 in the build 21 run)
				bool bWW2Stuck = bWW2US && (iTurnNow - m_iWW2IdleSince >= 3 * std::max(1, GC.getDefineINT("WW2_AI_EMPTY_HULL_TURNS")));
				if (iTroopsHere < iHullsHere || bWW2Stuck)
				{
					CvCity* pBestPort = NULL;
					int iBestValue = 0;
					int iLoopCity;
					for (CvCity* pLoopCity = kOwner.firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoopCity))
					{
						if (pLoopCity->plot() == plot() || !pLoopCity->plot()->isAdjacentToArea(ww2ShipSea(this))) // build 30: the sea, not the port's island
						{
							continue;
						}
						if (bWW2US && kOwner.AI_ww2IsUSMainland(pLoopCity))
						{
							continue; // build 30: front Liberty ships stay west of the hub (build 27d); the shuttles serve the mainland
						}
						CvPlot* pPortPlot = pLoopCity->plot();
						int iWaiting = pPortPlot->plotCount(PUF_isUnitAIType, UNITAI_ATTACK_CITY, -1, getOwnerINLINE()) + pPortPlot->plotCount(PUF_isUnitAIType, UNITAI_ATTACK, -1, getOwnerINLINE());
						if (bWW2US)
						{
							iWaiting += pPortPlot->plotCount(PUF_isUnitAIType, UNITAI_COUNTER, -1, getOwnerINLINE()) + pPortPlot->plotCount(PUF_isUnitAIType, UNITAI_COLLATERAL, -1, getOwnerINLINE()) / 2;
						}
						int iSurplus = iWaiting - pPortPlot->plotCount(PUF_isUnitAIType, UNITAI_ASSAULT_SEA, -1, getOwnerINLINE()) - kOwner.AI_plotTargetMissionAIs(pPortPlot, MISSIONAI_ASSAULT);
						if (iSurplus < 2)
						{
							continue;
						}
						int iValue = (iSurplus * 1000) / (stepDistance(getX_INLINE(), getY_INLINE(), pPortPlot->getX_INLINE(), pPortPlot->getY_INLINE()) + 5);
						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPort = pLoopCity;
						}
					}
					m_iWW2IdleSince = iTurnNow; // look again only after another wait, found or not
					if (pBestPort == NULL && bWW2US)
					{
						// build 22: no port with troops short of hulls: the AI US hull goes to the front port, where
						// landing troops are airlifted to and the invasion gathers (unless it is there already)
						CvCity* pFront = kOwner.AI_ww2FrontStaging();
						if (pFront != NULL && pFront->plot() != plot() && pFront->plot()->isAdjacentToArea(ww2ShipSea(this))) // build 30: the sea
						{
							pBestPort = pFront;
							iBestValue = -1; // -1 in the log: sent to the front port
						}
					}
					if (pBestPort != NULL && generatePath(pBestPort->plot(), 0, true))
					{
						if (bWW2US)
						{
							AI_ww2LogDecision("empty hull sent", pBestPort, iTroopsHere, iHullsHere, iBestValue);
						}
						else
						{
							// build 30: the other nations too, so an autorun shows hulls going to waiting troops (Weipa)
							CvString szWhat;
							szWhat.Format("empty hull sent (player %d)", getOwnerINLINE());
							AI_ww2LogDecision(szWhat.c_str(), pBestPort, iTroopsHere, iHullsHere, iBestValue);
						}
						m_iWW2IdlePlot = -1;
						getGroup()->pushMission(MISSION_MOVE_TO, pBestPort->getX_INLINE(), pBestPort->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pBestPort->plot());
						return;
					}
				}
			}
		}
		else if (iCargo > 0 || !bIsCity)
		{
			m_iWW2IdlePlot = -1;
			m_iWW2IdleSince = -1;
		}
	}

	if (bIsCity)
	{
		if (bAssaultArea)
		{
			if (bWW2)
			{
				int iPortCargo = AI_ww2PortCargo();
				int iWaited = (m_iWW2GatherTurn < 0) ? 0 : (GC.getGameINLINE().getGameTurn() - m_iWW2GatherTurn);
				int iGatherTurns = std::max(1, GC.getDefineINT(bWW2US ? "WW2_AI_INVASION_GATHER_TURNS_US" : "WW2_AI_INVASION_GATHER_TURNS"));
				int iNeed = iWW2Size;
				if (pWW2Target != NULL && pWW2Target->plot()->isVisible(getTeam(), false))
				{
					int iRatio = std::max(1, GC.getDefineINT("WW2_AI_INVASION_DEFENDER_RATIO"));
					iNeed = std::max(iNeed, std::min(16, iRatio * pWW2Target->plot()->getNumDefenders(pWW2Target->getOwnerINLINE())));
				}
				// after the gather time a smaller group sails: 3 of 4 for most nations; for the AI US (build 21)
				// size - 2 (4 of 6), or half of what the target needs if that is more
				int iLate = bWW2US ? std::max(iWW2Size - 2, (iNeed + 1) / 2) : (iWW2Size - 1);
				// build 21 (Tigran: "Scouting the island each game will determine the stack ... needed"): the AI US
				// sizes the group from what it has seen in the target. Once it has seen the defenders, the group sails
				// when the attack power aboard in this port reaches WW2_AI_INVASION_DEFENDER_RATIO (2) times their
				// defensive power, with at least WW2_AI_INVASION_SIZE_US - 2 (4) units; after the gather time it sails
				// once it at least matches their power. Never seen: the build 18 rule with 6 units (4 after the
				// gather time). The target's power is computed once per turn per target (CvPlayerAI::AI_ww2TargetPower).
				int iMixMarines = 0, iMixTanks = 0, iMixArtillery = 0, iMixPower = 0;
				int iTargetPower = -1;
				bool bEarly = (iPortCargo >= iNeed);
				bool bLate = (iWaited >= iGatherTurns && iPortCargo >= iLate);
				CvString szMix;
				if (bWW2US && iCargo > 0)
				{
					AI_ww2PortCargoMix(iMixMarines, iMixTanks, iMixArtillery, iMixPower);
					iTargetPower = GET_PLAYER(getOwnerINLINE()).AI_ww2TargetPower(pWW2Target);
					if (iTargetPower >= 0)
					{
						int iRatio = std::max(1, GC.getDefineINT("WW2_AI_INVASION_DEFENDER_RATIO"));
						int iMinUnits = std::max(2, iWW2Size - 2);
						bEarly = (iPortCargo >= iMinUnits && iMixPower >= iRatio * iTargetPower);
						bLate = (iWaited >= iGatherTurns && iPortCargo >= iMinUnits && iMixPower >= iTargetPower);
					}
					szMix.Format(" (marines %d tanks %d artillery %d | power aboard %d target power %d)", iMixMarines, iMixTanks, iMixArtillery, iMixPower / 100, (iTargetPower < 0) ? -1 : iTargetPower / 100);
					if (pWW2Target == NULL)
					{
						// build 22: no invasion target in reach (the build 21 run had a lone loaded ship sail with
						// target "none" and find nothing). Do not sail blind: wait like a gathering transport, and
						// after twice the gather time unload the troops below, so they can be used elsewhere.
						bEarly = false;
						bLate = false;
					}
				}
				if (iCargo > 0 && (bEarly || bLate) && m_iWW2NoTargetTurn != GC.getGameINLINE().getGameTurn()) // build 27d
				{
					bAttack = true;
					bWW2JoinTransports = true;
					if (bWW2US)
					{
						std::string szWhat(bEarly ? "strike, strong enough" : "strike, gather time up");
						szWhat += szMix;
						AI_ww2LogDecision(szWhat.c_str(), pWW2Target, iPortCargo, iNeed, iWaited);
					}
				}
				else if (iCargo > 0 && iWaited >= 2 * iGatherTurns)
				{
					// too few troops came in twice the gather time: free them and start over (the hard cap: a
					// transport never waits longer than this, so the gather cannot loop)
					if (bWW2US)
					{
						std::string szWhat("give up, unload");
						szWhat += szMix;
						AI_ww2LogDecision(szWhat.c_str(), pWW2Target, iPortCargo, iNeed, iWaited);
					}
					m_iWW2GatherTurn = -1;
					getGroup()->unloadAll();
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
				else if (iCargo > 0 && AI_ww2MoveToStaging(pWW2Target, pWW2Staging, false))
				{
					if (bWW2US)
					{
						AI_ww2LogDecision("to staging", pWW2Target, iPortCargo, iNeed, iWaited);
					}
					return;
				}
				else if (iCargo > 0 && bWW2US)
				{
					std::string szWhat("gather");
					szWhat += szMix;
					AI_ww2LogDecision(szWhat.c_str(), pWW2Target, iPortCargo, iNeed, iWaited);
				}
			}
			else if (iCargo >= iTargetStackSize)
			{
				bAttack = true;
			}
		}
		if (!bAttack)
		{
			if (bAssaultArea && iCargo > 0 && !bWW2) // build 18: WW2 AI transports gather above instead of joining alone
			{
				int iAttackers = GET_PLAYER(getOwnerINLINE()).AI_enemyTargetMissionAIs(MISSIONAI_ASSAULT, getGroup());
				if (iAttackers >= iTargetStackSize)
				{
					if (bFull)
					{
						//Join the attack
						bAttack = true;
					}
				}
			}
			else if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2))
			{		
				if (getGroup()->hasCargo())
				{
					getGroup()->unloadAll();
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
			else if (bLandWar)
			{
				if (bFull && (eAreaAIType != AREAAI_DEFENSIVE))
				{
					if (AI_assaultSeaTransport(false))
					{
						return;
					}
				}
				else if (iCargo > 0)
				{
					getGroup()->unloadAll();
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
			else if (GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_ASSAULT) > 0)
			{
				if (!bFull)
				{
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
			else
			{
				if (!bLandWar && iCargo > 0)
				{
					if (AI_group(UNITAI_ASSAULT_SEA))
					{
						return;
					}
				}
			}
		}
	}
	
	if (plot()->getTeam() == getTeam())
	{
		if ((iCargo == 0) && getGroup()->getNumUnits() > 1)
		{
			getGroup()->AI_makeForceSeparate();
		}
	}
	
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - sea bombard AI formally DCM 1.7 AI_RbombardCity()
	// Dale - RB: Field Bombard START
	//if (AI_RbombardCity())
	//{
	//	return;
	//}
	if (AI_RbombardNaval())
	{
		return;
	}
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	if (!bIsCity)
	{
	 	if (plot()->isOwned() && isEnemy(plot()->getTeam()))
		{
			if (iCargo == 0)
			{
				// if we just made a dropoff, bombard the city if we can
				if ((getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA) + getGroup()->countNumUnitAIType(UNITAI_RESERVE_SEA)) > 0)
				{
					bool bMissionPushed = false;
					
					if (AI_seaBombardRange(1))
					{
						bMissionPushed = true;
					}

					CvSelectionGroup* pOldGroup = getGroup();

						//Release any Warships to finish the job.
						getGroup()->AI_seperateAI(UNITAI_ATTACK_SEA);
						getGroup()->AI_seperateAI(UNITAI_RESERVE_SEA);

					if (pOldGroup == getGroup() && getUnitType() == UNITAI_ASSAULT_SEA)
					{
						if (AI_retreatToCity(true))
						{
							bMissionPushed = true;
						}
					}

					if (bMissionPushed)
					{
						return;
					}
				}
			}	
		}
	
		if (bWW2)
		{
			if (iCargo > 0)
			{
				// committed: this stack already sailed for an enemy target, keep going
				CvPlot* pMissionPlot = getGroup()->AI_getMissionAIPlot();
				bool bCommitted = (getGroup()->AI_getMissionAIType() == MISSIONAI_ASSAULT && pMissionPlot != NULL && pMissionPlot->isOwned() && isEnemy(pMissionPlot->getTeam()));
				if (bCommitted || iCargo >= iWW2Size - 1)
				{
					bAttack = true;
				}
			}
		}
		else if ((iCargo > iTargetStackSize) || bFull)
		{
			bAttack = true;		
		}
	}
	
	if (isBarbarian())
	{
		if (getGroup()->isFull())
		{
			if (AI_assaultSeaTransport(false))
			{
				return;
			}
		}
		else
		{
			if (AI_pickup(UNITAI_ATTACK_CITY))
			{
				return;
			}

			if (AI_pickup(UNITAI_ATTACK))
			{
				return;
			}
		}
	}
	else
	{
		bool bAttackBarbarian = false;

		if (GET_TEAM(getTeam()).getAtWarCount(true) == 0)
		{
			bAttackBarbarian = true;
		}
		
		if (bAttack)
		{
			FAssert(getGroup()->hasCargo());
			// WWII in the Pacific+ (Tigranes, build 17): idle warships in the same port sail in one stack
			// with the transports. If no target is found they leave the stack again at once.
			std::vector<int> aiJoinedEscorts;
			if (bWW2JoinTransports)
			{
				AI_ww2JoinInvasionTransports(aiJoinedEscorts); // build 18: the loaded transports in port sail as one stack
			}
			AI_ww2JoinInvasionEscorts(aiJoinedEscorts);
			if (AI_assaultSeaTransport(bAttackBarbarian))
			{
				if (bWW2US)
				{
					CvPlot* pAssaultPlot = getGroup()->AI_getMissionAIPlot();
					AI_ww2LogDecision("assault sails", ww2CityOnOrNextTo(pAssaultPlot), iCargo, getGroup()->getNumUnits(), getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA) + getGroup()->countNumUnitAIType(UNITAI_RESERVE_SEA) + getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA));
				}
				return;
			}
			if (bWW2US)
			{
				AI_ww2LogDecision("no assault target", pWW2Target, iCargo, getGroup()->getNumUnits(), (int)aiJoinedEscorts.size());
			}
			AI_ww2ReleaseInvasionEscorts(aiJoinedEscorts);
			// WWII in the Pacific+ (Tigranes, build 27d): the strike check measures power against the target city
			// anywhere on the map, but the landing search only looks WW2_AI_ASSAULT_MAX_TURNS (12) turns of sailing
			// ahead. Tokyo from San Francisco passed the first and failed the second, and the transport went on with
			// its moves unspent, so it struck again at once (the build 27 turn 169 hang). Now it remembers the miss for
			// this turn (no new strike, other transports do not pull it in), sails towards the staging port if it can,
			// and otherwise ends its turn in port. At sea nothing changes.
			if (bWW2 && bIsCity)
			{
				m_iWW2NoTargetTurn = GC.getGameINLINE().getGameTurn();
				if (AI_ww2MoveToStaging(pWW2Target, pWW2Staging, false))
				{
					if (bWW2US)
					{
						AI_ww2LogDecision("no assault target, to staging", pWW2Target, iCargo, getGroup()->getNumUnits(), 0);
					}
					return;
				}
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}
	}
	
	if (bFull)
	{
		if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ -1, -1, true))
		{
			return;
		}
	}
	else
	{
		if (AI_pickup(UNITAI_ATTACK_CITY))
		{
			return;
		}

		if (AI_pickup(UNITAI_ATTACK))
		{
			return;
		}
		
		if (AI_pickup(UNITAI_COUNTER))
		{
			return;
		}
	}
		
	// if we are in a city, and at/preparing land war, and we have cargo, unload, even if full, since AI_assaultSeaTransport already had its chance
	if (bIsCity && bLandWar && getGroup()->hasCargo())
	{
		getGroup()->unloadAll();
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	// build 18: a part-loaded transport at sea goes back to the staging port to gather
	if (bWW2 && !bIsCity && iCargo > 0)
	{
		if (AI_ww2MoveToStaging(pWW2Target, pWW2Staging, true))
		{
			if (bWW2US)
			{
				AI_ww2LogDecision("back to staging", pWW2Target, iCargo, iWW2Size, -1);
			}
			return;
		}
	}

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


// WWII in the Pacific+ (build 30): true if any unit in the game can found a city. In this mod none can, so a
// settler ship has nothing to carry. Worked out once per game session (a pass over the unit types).
static bool ww2AnyFounderUnit()
{
	static int s_iAny = -1;
	if (s_iAny < 0)
	{
		s_iAny = 0;
		for (int iU = 0; iU < GC.getNumUnitInfos(); iU++)
		{
			if (GC.getUnitInfo((UnitTypes)iU).isFound())
			{
				s_iAny = 1;
				break;
			}
		}
	}
	return (s_iAny == 1);
}

void CvUnitAI::AI_settlerSeaMove()
{
	PROFILE_FUNC();

	// WWII in the Pacific+ (build 30): no unit can found a city here, so a settler ship becomes a troop ship. The stock
	// early-game rule "every sea needs a settler ship" (CvCityAI) kept firing all game: in the build 30 long run the US
	// trained 23 of its 45 Liberty ships as settler ships, the Commonwealth 39 of 73 Transports, the Dutch 20 of 23,
	// and none of them ever carried troops. One line in WW2_Transports.log per ship. Cost: one cached check.
	if (!ww2AnyFounderUnit() && getUnitAICargo(UNITAI_SETTLE) == 0 && cargoSpace() > 0 && domainCargo() == DOMAIN_LAND)
	{
		CvString szLine;
		szLine.Format("turn %d player %d settler ship %d (%S) at %d,%d becomes a troop ship, cargo %d of %d\n", GC.getGameINLINE().getGameTurn(),
			getOwnerINLINE(), getID(), getName().GetCString(), getX_INLINE(), getY_INLINE(), getCargo(), cargoSpace());
		gDLL->logMsg("WW2_Transports.log", szLine);
		AI_setUnitAIType(UNITAI_ASSAULT_SEA);
		AI_assaultSeaMove();
		return;
	}
	
	bool bEmpty = !getGroup()->hasCargo();
	if (bEmpty)
	{
		if (AI_anyAttack(1, 65))
		{
			return;
		}
		if (AI_anyAttack(1, 40))
		{
			return;
		}		
	}
	
	int iSettlerCount = getUnitAICargo(UNITAI_SETTLE);
	int iWorkerCount = getUnitAICargo(UNITAI_WORKER);

	if ((iSettlerCount > 0) && (isFull() ||
			((getUnitAICargo(UNITAI_CITY_DEFENSE) > 0) &&
			 (getUnitAICargo(UNITAI_WORKER) > 0) &&
			 (GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SETTLER) == 0))))
	{
		if (AI_settlerSeaTransport())
		{
			return;
		}
	}
	else if ((getTeam() != plot()->getTeam()) && bEmpty)
	{
		if (AI_pillageRange(3))
		{
			return;
		}
	}
	
	if (plot()->isCity() && !hasCargo())
	{
		AreaAITypes eAreaAI = area()->getAreaAIType(getTeam());
		if ((eAreaAI == AREAAI_ASSAULT) || (eAreaAI == AREAAI_ASSAULT_MASSING))
		{
			CvArea* pWaterArea = plot()->waterArea();
			FAssert(pWaterArea != NULL);
			if (pWaterArea != NULL)
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_totalWaterAreaUnitAIs(pWaterArea, UNITAI_SETTLER_SEA) > 1)
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_ASSAULT_SEA, pWaterArea) > 0)
					{
						AI_setUnitAIType(UNITAI_ASSAULT_SEA);
						AI_assaultSeaMove();
						return;
					}
				}
			}
		}
	}
	
	if ((iWorkerCount > 0)
		&& GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SETTLER) == 0)
	{
		if (isFull() || (iSettlerCount == 0))
		{
			if (AI_settlerSeaFerry())
			{
				return;
			}
		}
	}
	
	if (AI_pickup(UNITAI_SETTLE))
	{
		return;
	}
	
	if ((GC.getGame().getGameTurn() - getGameTurnCreated()) < 8)
	{
		if ((plot()->getPlotCity() == NULL) || GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(plot()->area(), UNITAI_SETTLE) == 0)
		{
			if (AI_explore())
			{
				return;
			}
		}
	}
	

	if (AI_pickup(UNITAI_WORKER))
	{
		return;
	}
		
	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missionarySeaMove()
{
	PROFILE_FUNC();

	if (getUnitAICargo(UNITAI_MISSIONARY) > 0)
	{
		if (AI_specialSeaTransportMissionary())
		{
			return;
		}
	}
	else if (!(getGroup()->hasCargo()))
	{
		if (AI_pillageRange(4))
		{
			return;
		}
	}

	if (AI_pickup(UNITAI_MISSIONARY))
	{
		return;
	}
	
	if (AI_explore())
	{
		return;
	}

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_spySeaMove()
{
	PROFILE_FUNC();

	CvCity* pCity;

	if (getUnitAICargo(UNITAI_SPY) > 0)
	{
		if (AI_specialSeaTransportSpy())
		{
			return;
		}

		pCity = plot()->getPlotCity();

		if (pCity != NULL)
		{
			if (pCity->getOwnerINLINE() == getOwnerINLINE())
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, pCity->plot());
				return;
			}
		}
	}
	else if (!(getGroup()->hasCargo()))
	{
		if (AI_pillageRange(5))
		{
			return;
		}
	}

	if (AI_pickup(UNITAI_SPY))
	{
		return;
	}

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_carrierSeaMove()
{
	if (AI_seaRetreatFromCityDanger())
	{
		return;
	}

	if (AI_heal(50))
	{
		return;
	}

	if (!isEnemy(plot()->getTeam()))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_GROUP) > 0)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
	else
	{
		if (AI_seaBombardRange(1))
		{
			return;
		}
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, /*iMaxOwnUnitAI*/ 1))
	{
		return;
	}

	if (getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA) + getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA) == 0)
	{
		if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
		if (AI_retreatToCity())
		{
			return;
		}
	}
		
	if (getCargo() > 0)
	{
		if (AI_carrierSeaTransport())
		{
			return;
		}

		if (AI_blockade())
		{
			return;
		}

		if (AI_shadow(UNITAI_ASSAULT_SEA))
		{
			return;
		}
	}
	
	if (AI_travelToUpgradeCity())
	{
		return;
	}

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missileCarrierSeaMove()
{
	bool bIsStealth = (getInvisibleType() != NO_INVISIBLE);

	if (AI_seaRetreatFromCityDanger())
	{
		return;
	}

	if (plot()->isCity() && plot()->getTeam() == getTeam())
	{
		if (AI_heal())
		{
			return;
		}
	}
	
	if (((plot()->getTeam() != getTeam()) && getGroup()->hasCargo()) || getGroup()->AI_isFull())
	{
		if (bIsStealth)
		{
			if (AI_carrierSeaTransport())
			{
				return;
			}
		}
		else
		{
			if (AI_shadow(UNITAI_ASSAULT_SEA, 1, 50))
			{
				return;
			}
			
			if (AI_carrierSeaTransport())
			{
				return;
			}
		}
	}
//	if (AI_pickup(UNITAI_ICBM))
//	{
//		return;
//	}
//	
//	if (AI_pickup(UNITAI_MISSILE_AIR))
//	{
//		return;
//	}
	if (AI_retreatToCity())
	{
		return;
	}
	
	getGroup()->pushMission(MISSION_SKIP);
}


void CvUnitAI::AI_attackAirMove()
{
	int iRange = 0;
	// WWII in the Pacific+ (build 30): the Doolittle B-25s bomb Tokyo or Osaka as soon as they can and wait aboard till then
	if (AI_ww2DoolittleBomberMove())
	{
		return;
	}

	if (AI_airRetreatFromCityDanger())
	{
		return;
	}

	// WWII in the Pacific+ (build 30): Biohazard planes fly Biological Attack once PX Sakusen is armed
	if (AI_ww2BioAttack())
	{
		return;
	}

	if (AI_airAttackDamagedSkip())
	{
		return;
	}

	if (getDamage() > 0)
	{
		if (AI_airBombPlots())
		{
			return;
		}
		if (AI_factoryAirbomb())
		{
			return;
		}
		if (AI_buildingAirbomb())
		{
			return;
		}
		if (AI_productionAirbomb())
		{
			return;
		}
		if (AI_portAirbomb(iRange))
		{
			return;
		}
		
		if (AI_airStrike())
		{
			return;
		}
	}

	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvArea* pArea = area();
	int iAttackValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_ATTACK_AIR, pArea);
	int iCarrierValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_CARRIER_AIR, pArea);
	if (iCarrierValue > 0)
	{
		int iCarriers = kPlayer.AI_totalUnitAIs(UNITAI_CARRIER_SEA);
		if (iCarriers > 0)
		{
			UnitTypes eBestCarrierUnit = NO_UNIT;  
			kPlayer.AI_bestAreaUnitAIValue(UNITAI_CARRIER_SEA, NULL, &eBestCarrierUnit);
			if (eBestCarrierUnit != NO_UNIT)
			{
				int iCarrierAirNeeded = iCarriers * GC.getUnitInfo(eBestCarrierUnit).getCargoSpace();
				if (kPlayer.AI_totalUnitAIs(UNITAI_CARRIER_AIR) < iCarrierAirNeeded)
				{
					AI_setUnitAIType(UNITAI_CARRIER_AIR);
					getGroup()->pushMission(MISSION_SKIP);
					return;		
				}
			}
		}
	}

	// WWII in the Pacific+ (build 31): Japan's carriers and battleships first, while it has too many to surrender
	if (AI_ww2CapitalShipStrike())
	{
		return;
	}

	// WWII in the Pacific+ (build 23): this raid comes before bombing city defenses, so here only a busy airfield
	// counts; the call further down takes any airfield after the defenses and fighter sweeps.
	if (AI_hangarAirbomb(iRange, GC.getDefineINT("WW2_AI_HANGAR_FIRST_PLANES")))
	{
		return;
	}

	
	int iDefenseValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_DEFENSE_AIR, pArea);
	if (iDefenseValue > iAttackValue)
	{
		if (kPlayer.AI_bestAreaUnitAIValue(UNITAI_ATTACK_AIR, pArea) > iAttackValue)
		{
			AI_setUnitAIType(UNITAI_DEFENSE_AIR);
			getGroup()->pushMission(MISSION_SKIP);
			return;	
		}
	}


	if (AI_airBombDefenses())
	{
		return;
	}

	if (GC.getGameINLINE().getSorenRandNum(4, "AI Air Attack Move") == 0)
	{
		if (AI_airBombPlots())
		{
			return;
		}
		if (AI_factoryAirbomb())
		{
			return;
		}
		if (AI_buildingAirbomb())
		{
			return;
		}
		if (AI_productionAirbomb())
		{
			return;
		}
	}

	// Dale - FE: Fighters START
	if (AI_fighterEngage())
	{
		return;
	}
	// Dale - FE: Fighters END
	
	if (AI_hangarAirbomb(iRange))
	{
		return;
	}	
		
	if (AI_portAirbomb(iRange))
	{
		return;
	}
		
	if (AI_airStrike())
	{
		return;
	}

	// build 37 patches: the Three Alls, computer Japan's planes in China raid Chinese improvements and workers (a few a turn)
	if (ww2ThreeAllsRaid(this))
	{
		return;
	}
	
	if (canAirAttack())
	{
		if (AI_airOffensiveCity())
		{
			return;
		}
	}
	
	if (canRecon(plot()))
	{
		if (AI_exploreAir())
		{
			return;
		}
	}

	if (canAirDefend())
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_defenseAirMove()
{
	int iRange = 0;
	// WWII in the Pacific+ (build 30): build 30 game 2 had 25 no-progress stops, all fighters: a rebase order to a city
	// (San Francisco, Midway) that the move did not carry out, given again at each update. A fighter that is updated a
	// third time in one turn now patrols (or waits) where it is. Same counter as the carrier planes (not saved).
	if (!isHuman())
	{
		int iTurnNow = GC.getGameINLINE().getGameTurn();
		if (m_iWW2CarrierTryTurn != iTurnNow)
		{
			m_iWW2CarrierTryTurn = iTurnNow;
			m_iWW2CarrierTries = 0;
		}
		m_iWW2CarrierTries++;
		if (m_iWW2CarrierTries > 2)
		{
			getGroup()->pushMission(canAirDefend() ? MISSION_AIRPATROL : MISSION_SKIP);
			return;
		}
	}
	if (AI_airRetreatFromCityDanger())
	{
		return;
	}

	if (AI_airAttackDamagedSkip())
	{
		return;
	}

	// WWII in the Pacific+ (Tigranes, build 11): fighters parked on the ground can be strafed or bombed in
	// a hangar raid, and only fighters on Intercept defend the airfield. When enemy raiders can reach this
	// airfield, keep at least half of our fighters here on Intercept before any of them flies off.
	if (canAirDefend() && plot()->isCity() && AI_ww2AirRaidLikely())
	{
		int iFighters = 0;
		int iOnIntercept = 0;
		CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = plot()->nextUnitNode(pUnitNode);
			if (pLoopUnit != this && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_AIR && pLoopUnit->canAirDefend())
			{
				iFighters++;
				if (pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
				{
					iOnIntercept++;
				}
			}
		}
		if (iOnIntercept * 2 <= iFighters)
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return;
		}
	}
	
	if ((GC.getGameINLINE().getSorenRandNum(2, "AI Air Defense Move") == 0))
	{
		CvCity* pCity = plot()->getPlotCity();

		if ((pCity != NULL) && pCity->AI_isDanger())
		{
			// Dale - FE: Fighters START
			if (AI_fighterEngage())
			{
				return;
			}
			// Dale - FE: Fighters END
			
			if (AI_hangarAirbomb(iRange))
			{
				return;
			}
			
			if (AI_portAirbomb(iRange))
			{
				return;
			}	
			
			if (AI_airStrike())
			{
				return;
			}
		}
		else
		{
			if (AI_airBombDefenses())
			{
				return;
			}
			
			// Dale - FE: Fighters START
			if (AI_fighterEngage())
			{
				return;
			}
			// Dale - FE: Fighters END

			// WWII in the Pacific+ (build 11): all fighters can strafe parked planes (Hangar Airbomb).
			if (AI_hangarAirbomb(iRange))
			{
				return;
			}
					
			if (AI_airStrike())
			{
				return;
			}
			if (AI_getBirthmark() % 2 == 0)
			{
				if (AI_airBombPlots())
				{
					return;
				}
			}
		}

		if (AI_travelToUpgradeCity())
		{
			return;
		}
	}

	bool bNoWar = (GET_TEAM(getTeam()).getAtWarCount(false) == 0);
	
	if (canRecon(plot()))
	{
		if (GC.getGame().getSorenRandNum(bNoWar ? 2 : 4, "AI defensive air recon") == 0)
		{
			if (AI_exploreAir())
			{
				return;
			}
		}
	}
	
	if (AI_airDefensiveCity())
	{
		return;
	}

	if (canAirDefend())
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_carrierAirMove()
{
	int iRange = 0;
	// XXX maybe protect land troops?

	if (AI_ww2LeaveSickBase()) // build 32
	{
		return;
	}

	if (getDamage() > 0)
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	// WWII in the Pacific+ (build 30): Biohazard planes (the I-400's Yozakura) fly Biological Attack (PX Sakusen)
	if (AI_ww2BioAttack())
	{
		return;
	}

	if (isCargo())
	{
		int iRand = GC.getGameINLINE().getSorenRandNum(3, "AI Air Carrier Move");
		
		if (iRand == 2 && canAirDefend())
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return;
		}
		// WWII in the Pacific+ (build 31): Japan's carriers and battleships first, while it has too many to surrender
		if (AI_ww2CapitalShipStrike())
		{
			return;
		}
		
		if (AI_hangarAirbomb(iRange))
		{
			return;
		}
		
		else if (AI_airBombDefenses())
		{
			return;
		}
		else if (iRand == 1)
		{
			if (AI_airBombPlots())
			{
				return;
			}
			if (AI_factoryAirbomb())
			{
				return;
			}
			if (AI_buildingAirbomb())
			{
				return;
			}
			if (AI_productionAirbomb())
			{
				return;
			}		
			// Dale - FE: Fighters START
			if (AI_fighterEngage())
			{
				return;
			}
			// Dale - FE: Fighters END
	
			if (AI_hangarAirbomb(iRange))
			{
				return;
			}	
				
			if (AI_portAirbomb(iRange))
			{
				return;
			}
			
			if (AI_airStrike())
			{
				return;
			}
		}
		else
		{
			// Dale - FE: Fighters START
			if (AI_fighterEngage())
			{
				return;
			}
			// Dale - FE: Fighters END
					
			if (AI_hangarAirbomb(iRange))
			{
				return;
			}	
			
			if (AI_portAirbomb(iRange))
			{
				return;
			}
			
			if (AI_airStrike())
			{
				return;
			}
			if (AI_airBombPlots())
			{
				return;
			}
			if (AI_factoryAirbomb())
			{
				return;
			}
			if (AI_buildingAirbomb())
			{
				return;
			}
			if (AI_productionAirbomb())
			{
				return;
			}
		}

		if (AI_travelToUpgradeCity())
		{
			return;
		}

		if (canAirDefend())
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	// WWII in the Pacific+ (build 30): a carrier plane on land. The build 30 long run stopped US carrier planes 306 times
	// with the no-progress guard (231 at Guam, turns 118-171): each update sent the plane towards a carrier it could not
	// reach, the move did not happen, and the plane was updated again. Now it tries a carrier once a turn (only carriers
	// within its air range, see AI_airCarrier); if that did not take it aboard, it flies as a land-based plane from where
	// it is: air strike, then bombing city defenses, then the usual defense or patrol. A third update in the same turn
	// ends its turn. One line in WW2_AirRaids.log when it flies from land. Cost: one counter; the strike searches cover
	// its air range only. Loop risk: lower than before (at most 2 tries a turn before the skip).
	if (!isHuman())
	{
		int iTurnNow = GC.getGameINLINE().getGameTurn();
		if (m_iWW2CarrierTryTurn != iTurnNow)
		{
			m_iWW2CarrierTryTurn = iTurnNow;
			m_iWW2CarrierTries = 0;
		}
		m_iWW2CarrierTries++;
		if (m_iWW2CarrierTries == 1 && AI_airCarrier())
		{
			return;
		}
		if (m_iWW2CarrierTries == 1 || (m_iWW2CarrierTries == 2 && !isCargo())) // build 30: at most one line a turn
		{
			if (m_iWW2CarrierTries == 1)
			{
				// build 30 log slimming: counted into the turn's "raid totals" line, no line of its own
				ww2AirRaidCount(getOwnerINLINE(), 7);
			}
			if (canAirAttack())
			{
				if (AI_airStrike())
				{
					return;
				}
				if (AI_airBombDefenses())
				{
					return;
				}
			}
		}
		if (m_iWW2CarrierTries > 2)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
	else if (AI_airCarrier())
	{
		return;
	}

	if (AI_airDefensiveCity())
	{
		return;
	}

	if (canAirDefend())
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missileAirMove()
{
	CvCity* pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->AI_isDanger())
		{
			if (!(pCity->AI_isDefended()))
			{
				if (AI_airOffensiveCity())
				{
					return;
				}
			}
		}
	}
	
	if (isCargo())
	{
		int iRand = GC.getGameINLINE().getSorenRandNum(3, "AI Air Missile plot bombing");
		if (iRand != 0)
		{
			if (AI_airBombPlots())
			{
				return;
			}
			if (AI_factoryAirbomb())
			{
				return;
			}
			if (AI_buildingAirbomb())
			{
				return;
			}
			if (AI_productionAirbomb())
			{
				return;
			}
		}

		iRand = GC.getGameINLINE().getSorenRandNum(3, "AI Air Missile Carrier Move");
		if (iRand == 0)
		{
			int iRange = 0;
			if (AI_airBombDefenses())
			{
				return;
			}
			
			// Dale - FE: Fighters START
			if (AI_fighterEngage())
			{
				return;
			}
			// Dale - FE: Fighters END
	
			if (AI_hangarAirbomb(iRange))
			{
				return;
			}	
				
			if (AI_portAirbomb(iRange))
			{
				return;
			}
			
			if (AI_airStrike())
			{
				return;
			}
		}
		else
		{	
			int iRange = 0;
			// Dale - FE: Fighters START
			if (AI_fighterEngage())
			{
				return;
			}
			// Dale - FE: Fighters END
	
			if (AI_hangarAirbomb(iRange))
			{
				return;
			}	
	
			if (AI_airStrike())
			{
				return;
			}
			
			if (AI_airBombDefenses())
			{
				return;
			}
		}
		
		if (AI_airBombPlots())
		{
			return;
		}
		if (AI_factoryAirbomb())
		{
			return;
		}
		if (AI_buildingAirbomb())
		{
			return;
		}
		if (AI_productionAirbomb())
		{
			return;
		}		
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	
	// Dale - FE: Fighters START
	if (AI_fighterEngage())
	{
		return;
	}
	// Dale - FE: Fighters END
	int iRange = 0;
	if (AI_hangarAirbomb(iRange))
	{
		return;
	}	
		
	if (AI_portAirbomb(iRange))
	{
		return;
	}
	
	if (AI_airStrike())
	{
		return;
	}
	
	if (AI_missileLoad(UNITAI_MISSILE_CARRIER_SEA))
	{
		return;
	}
	
	if (AI_missileLoad(UNITAI_RESERVE_SEA, 1))
	{
		return;
	}
	
	if (AI_missileLoad(UNITAI_ATTACK_SEA, 1))
	{
		return;
	}

	if (AI_airBombDefenses())
	{
		return;
	}

	if (!isCargo())
	{
		if (AI_airOffensiveCity())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_networkAutomated()
{
	FAssertMsg(canBuildRoute(), "canBuildRoute is expected to be true");

	if (!(getGroup()->canDefend()))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()) > 0)
		{
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	if (AI_improveBonus(20))
	{
		return;
	}

	if (AI_improveBonus(10))
	{
		return;
	}

	if (AI_connectBonus())
	{
		return;
	}

	if (AI_connectCity())
	{
		return;
	}

	if (AI_improveBonus())
	{
		return;
	}

	if (AI_routeTerritory(true))
	{
		return;
	}

	if (AI_connectBonus(false))
	{
		return;
	}

	if (AI_routeCity())
	{
		return;
	}

	if (AI_routeTerritory())
	{
		return;
	}
	
	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_cityAutomated()
{
	CvCity* pCity;

	if (!(getGroup()->canDefend()))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()) > 0)
		{
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	pCity = NULL;

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		pCity = plot()->getWorkingCity();
	}

	if (pCity == NULL)
	{
		pCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), getOwnerINLINE()); // XXX do team???
	}

	if (pCity != NULL)
	{
		if (AI_improveCity(pCity))
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


// XXX make sure we include any new UnitAITypes...
int CvUnitAI::AI_promotionValue(PromotionTypes ePromotion)
{
	int iValue;
	int iTemp;
	int iExtra;
	int iI;

	iValue = 0;

	if (GC.getPromotionInfo(ePromotion).isLeader())
	{
		// Don't consume the leader as a regular promotion
		return 0;
	}

	// WWII in the Pacific+ (Tigranes): the national red promotions have no stat fields the code below would see.
	// Banzai (+50% attack, the unit dies after attacking): only for Japanese attack infantry, never planes (it would
	// turn a reusable plane into a one-shot one). Biohazard and Firebombing: worth about a Combat promotion to bombers.
	{
		CvString szType = GC.getPromotionInfo(ePromotion).getType();
		if (szType == "PROMOTION_KAMIKAZE")
		{
			if (getDomainType() == DOMAIN_LAND && (AI_getUnitAIType() == UNITAI_ATTACK || AI_getUnitAIType() == UNITAI_ATTACK_CITY))
			{
				return 6;
			}
			return 0;
		}
		if (szType == "PROMOTION_BIOHAZARD")
		{
			return 10;
		}
		if (szType == "PROMOTION_FIREBOMBING")
		{
			return 15;
		}
	}

	if (GC.getPromotionInfo(ePromotion).isBlitz())
	{
		if ((AI_getUnitAIType() == UNITAI_RESERVE  && baseMoves() > 1) || 
			AI_getUnitAIType() == UNITAI_PARADROP)
		{
			iValue += 10;
		}
		else
		{
			iValue += 2;
		}
	}

	if (GC.getPromotionInfo(ePromotion).isAmphib())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			  (AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 5;
		}
		else
		{
			iValue++;
		}
	}

	if (GC.getPromotionInfo(ePromotion).isRiver())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			  (AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 5;
		}
		else
		{
			iValue++;
		}
	}

	if (GC.getPromotionInfo(ePromotion).isEnemyRoute())
	{
		if (AI_getUnitAIType() == UNITAI_PILLAGE)
		{
			iValue += 40;
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			       (AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 20;
		}
		else if (AI_getUnitAIType() == UNITAI_PARADROP)
		{
			iValue += 10;
		}
		else
		{
			iValue += 4;
		}
	}

	if (GC.getPromotionInfo(ePromotion).isAlwaysHeal())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			  (AI_getUnitAIType() == UNITAI_ATTACK_CITY) ||
				(AI_getUnitAIType() == UNITAI_PILLAGE) ||
				(AI_getUnitAIType() == UNITAI_COUNTER) ||
				(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
				(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
				(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
				(AI_getUnitAIType() == UNITAI_PARADROP))
		{
			iValue += 10;
		}
		else
		{
			iValue += 8;
		}
	}

	if (GC.getPromotionInfo(ePromotion).isHillsDoubleMove())
	{
		if (AI_getUnitAIType() == UNITAI_EXPLORE)
		{
			iValue += 20;
		}
		else
		{
			iValue += 10;
		}
	}

	if (GC.getPromotionInfo(ePromotion).isImmuneToFirstStrikes() 
		&& !immuneToFirstStrikes())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 12;			
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK))
		{
			iValue += 8;
		}
		else
		{
			iValue += 4;
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getVisibilityChange();
	if ((AI_getUnitAIType() == UNITAI_EXPLORE_SEA) || 
		(AI_getUnitAIType() == UNITAI_EXPLORE))
	{
		iValue += (iTemp * 40);
	}
	else if (AI_getUnitAIType() == UNITAI_PIRATE_SEA) 
	{
		iValue += (iTemp * 20);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getMovesChange();
	if ((AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
		(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
		  (AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
		  (AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
			(AI_getUnitAIType() == UNITAI_EXPLORE_SEA) ||
			(AI_getUnitAIType() == UNITAI_ASSAULT_SEA) ||
			(AI_getUnitAIType() == UNITAI_SETTLER_SEA) ||
			(AI_getUnitAIType() == UNITAI_PILLAGE) ||
			(AI_getUnitAIType() == UNITAI_ATTACK) ||
			(AI_getUnitAIType() == UNITAI_PARADROP))
	{
		iValue += (iTemp * 20);
	}
	else
	{
		iValue += (iTemp * 4);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getMoveDiscountChange();
	if (AI_getUnitAIType() == UNITAI_PILLAGE)
	{
		iValue += (iTemp * 10);
	}
	else
	{
		iValue += (iTemp * 2);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getAirRangeChange();
	if (AI_getUnitAIType() == UNITAI_ATTACK_AIR ||
		AI_getUnitAIType() == UNITAI_CARRIER_AIR)
	{
		iValue += (iTemp * 20);
	}
	else if (AI_getUnitAIType() == UNITAI_DEFENSE_AIR)
	{
		iValue += (iTemp * 10);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getInterceptChange();
	if (AI_getUnitAIType() == UNITAI_DEFENSE_AIR)
	{
		iValue += (iTemp * 3);
	}
	else if (AI_getUnitAIType() == UNITAI_CITY_SPECIAL || AI_getUnitAIType() == UNITAI_CARRIER_AIR)
	{
		iValue += (iTemp * 2);
	}
	else
	{
		iValue += (iTemp / 10);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getEvasionChange();
	if (AI_getUnitAIType() == UNITAI_ATTACK_AIR || AI_getUnitAIType() == UNITAI_CARRIER_AIR)
	{
		iValue += (iTemp * 3);
	}
	else
	{
		iValue += (iTemp / 10);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getFirstStrikesChange() * 2;
	iTemp += GC.getPromotionInfo(ePromotion).getChanceFirstStrikesChange();
	if ((AI_getUnitAIType() == UNITAI_RESERVE) ||
		  (AI_getUnitAIType() == UNITAI_COUNTER) ||
			(AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
			(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
			(AI_getUnitAIType() == UNITAI_CITY_SPECIAL) ||
			(AI_getUnitAIType() == UNITAI_ATTACK))
	{
		iTemp *= 8;
		iExtra = getExtraChanceFirstStrikes() + getExtraFirstStrikes() * 2;
		iTemp *= 100 + iExtra * 15;
		iTemp /= 100;
		iValue += iTemp;
	}
	else
	{
		iValue += (iTemp * 5);
	}


	iTemp = GC.getPromotionInfo(ePromotion).getWithdrawalChange();
	if (iTemp != 0)
	{
		iExtra = (m_pUnitInfo->getWithdrawalProbability() + (getExtraWithdrawal() * 4));
		iTemp *= (100 + iExtra);
		iTemp /= 100;
		if ((AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += (iTemp * 4) / 3;
		}
		else if ((AI_getUnitAIType() == UNITAI_COLLATERAL) ||
			  (AI_getUnitAIType() == UNITAI_RESERVE) ||
			  (AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
			  getLeaderUnitType() != NO_UNIT)
		{
			iValue += iTemp * 1;
		}
		else
		{
			iValue += (iTemp / 4);
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getCollateralDamageChange();
	if (iTemp != 0)
	{
		iExtra = (getExtraCollateralDamage());//collateral has no strong synergy (not like retreat)
		iTemp *= (100 + iExtra);
		iTemp /= 100;
		
		if (AI_getUnitAIType() == UNITAI_COLLATERAL)
		{
			iValue += (iTemp * 1);
		}
		else if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
		{
			iValue += ((iTemp * 2) / 3);
		}
		else
		{
			iValue += (iTemp / 8);
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getBombardRateChange();
	if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
	{
		iValue += (iTemp * 2);
	}
	else
	{
		iValue += (iTemp / 8);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getEnemyHealChange();	
	if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
		(AI_getUnitAIType() == UNITAI_PARADROP) ||
		(AI_getUnitAIType() == UNITAI_PIRATE_SEA))
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 8);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getNeutralHealChange();
	iValue += (iTemp / 8);

	iTemp = GC.getPromotionInfo(ePromotion).getFriendlyHealChange();
	if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		  (AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		  (AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 8);
	}


    if (getDamage() > 0)
    {
        iTemp = GC.getPromotionInfo(ePromotion).getSameTileHealChange() + getSameTileHeal();
        iExtra = getSameTileHeal();
        
        iTemp *= (100 + iExtra * 5);
        iTemp /= 100;
        
        if (iTemp > 0)
        {
            if (healRate(plot()) < iTemp)
            {
                iValue += iTemp * ((getGroup()->getNumUnits() > 4) ? 4 : 2);
            }
            else
            {
                iValue += (iTemp / 8);
            }
        }

        iTemp = GC.getPromotionInfo(ePromotion).getAdjacentTileHealChange();
        iExtra = getAdjacentTileHeal();
        iTemp *= (100 + iExtra * 5);
        iTemp /= 100;
        if (getSameTileHeal() >= iTemp)
        {
            iValue += (iTemp * ((getGroup()->getNumUnits() > 9) ? 4 : 2));
        }
        else
        {
            iValue += (iTemp / 4);
        }
    }

	// try to use Warlords to create super-medic units
	if (GC.getPromotionInfo(ePromotion).getAdjacentTileHealChange() > 0 || GC.getPromotionInfo(ePromotion).getSameTileHealChange() > 0)
	{
		PromotionTypes eLeader = NO_PROMOTION;
		for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
		{
			if (GC.getPromotionInfo((PromotionTypes)iI).isLeader())
			{
				eLeader = (PromotionTypes)iI;
			}
		}
		
		if (isHasPromotion(eLeader) && eLeader != NO_PROMOTION)
		{
			iValue += GC.getPromotionInfo(ePromotion).getAdjacentTileHealChange() + GC.getPromotionInfo(ePromotion).getSameTileHealChange();
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getCombatPercent();
	if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_COUNTER) ||
		(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		  (AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
		  (AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
			(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
			(AI_getUnitAIType() == UNITAI_PARADROP) ||
			(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
			(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
			(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
			(AI_getUnitAIType() == UNITAI_CARRIER_SEA) ||
			(AI_getUnitAIType() == UNITAI_ATTACK_AIR) ||
			(AI_getUnitAIType() == UNITAI_CARRIER_AIR))
	{
		iValue += (iTemp * 2);
	}
	else
	{
		iValue += (iTemp * 1);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getCityAttackPercent();
	if (iTemp != 0)
	{
		if (m_pUnitInfo->getUnitAIType(UNITAI_ATTACK) || m_pUnitInfo->getUnitAIType(UNITAI_ATTACK_CITY) || m_pUnitInfo->getUnitAIType(UNITAI_ATTACK_CITY_LEMMING))
		{
			iExtra = (m_pUnitInfo->getCityAttackModifier() + (getExtraCityAttackPercent() * 2));
			iTemp *= (100 + iExtra);
			iTemp /= 100;
			if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
			{
				iValue += (iTemp * 1);
			}
			else 
			{
				iValue -= iTemp / 4;
			}
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getCityDefensePercent();
	if (iTemp != 0)
	{
		if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
			  (AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
		{
			iExtra = m_pUnitInfo->getCityDefenseModifier() + (getExtraCityDefensePercent() * 2);
			iValue += ((iTemp * (100 + iExtra)) / 100);
		}
		else
		{
			iValue += (iTemp / 4);
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getHillsAttackPercent();
	if (iTemp != 0)
	{
		iExtra = getExtraHillsAttackPercent();
		iTemp *= (100 + iExtra * 2);
		iTemp /= 100;
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			(AI_getUnitAIType() == UNITAI_COUNTER))
		{
			iValue += (iTemp / 4);
		}
		else
		{
			iValue += (iTemp / 16);
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getHillsDefensePercent();
	if (iTemp != 0)
	{
		iExtra = (m_pUnitInfo->getHillsDefenseModifier() + (getExtraHillsDefensePercent() * 2)); 
		iTemp *= (100 + iExtra);
		iTemp /= 100;
		if (AI_getUnitAIType() == UNITAI_CITY_DEFENSE)
		{
			if (plot()->isCity() && plot()->isHills())
			{
				iValue += (iTemp * 4) / 3;
			}
		}
		else if (AI_getUnitAIType() == UNITAI_COUNTER)
		{
			if (plot()->isHills())
			{
				iValue += (iTemp / 4);
			}
			else
			{
				iValue++;
			}
		}
		else
		{
			iValue += (iTemp / 16);
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getRevoltProtection();
	if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		(AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
	{
		if (iTemp > 0)
		{
			PlayerTypes eOwner = plot()->calculateCulturalOwner();
			if (eOwner != NO_PLAYER && GET_PLAYER(eOwner).getTeam() != GET_PLAYER(getOwnerINLINE()).getTeam())
			{
				iValue += (iTemp / 2);
			}
		}
	}

	iTemp = GC.getPromotionInfo(ePromotion).getCollateralDamageProtection();
	if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		(AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
	{
		iValue += (iTemp / 3);
	}
	else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_COUNTER))
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 8);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getPillageChange();
	if (AI_getUnitAIType() == UNITAI_PILLAGE ||
		AI_getUnitAIType() == UNITAI_ATTACK_SEA ||
		AI_getUnitAIType() == UNITAI_PIRATE_SEA)
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 16);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getUpgradeDiscount();
	iValue += (iTemp / 16);

	iTemp = GC.getPromotionInfo(ePromotion).getExperiencePercent();
	if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
		(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
		(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
		(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
		(AI_getUnitAIType() == UNITAI_CARRIER_SEA) ||
		(AI_getUnitAIType() == UNITAI_MISSILE_CARRIER_SEA))
	{
		iValue += (iTemp * 1);
	}
	else
	{
		iValue += (iTemp / 2);
	}

	iTemp = GC.getPromotionInfo(ePromotion).getKamikazePercent();
	if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
	{
		iValue += (iTemp / 16);
	}
	else
	{
		iValue += (iTemp / 64);
	}

	for (iI = 0; iI < GC.getNumTerrainInfos(); iI++)
	{
		iTemp = GC.getPromotionInfo(ePromotion).getTerrainAttackPercent(iI);
		if (iTemp != 0)
		{
			iExtra = getExtraTerrainAttackPercent((TerrainTypes)iI);
			iTemp *= (100 + iExtra * 2);
			iTemp /= 100;
			if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
				(AI_getUnitAIType() == UNITAI_COUNTER))
			{
				iValue += (iTemp / 4);
			}
			else
			{
				iValue += (iTemp / 16);
			}
		}

		iTemp = GC.getPromotionInfo(ePromotion).getTerrainDefensePercent(iI);
		if (iTemp != 0)
		{
			iExtra =  getExtraTerrainDefensePercent((TerrainTypes)iI);
			iTemp *= (100 + iExtra);
			iTemp /= 100;
			if (AI_getUnitAIType() == UNITAI_COUNTER)
			{
				if (plot()->getTerrainType() == (TerrainTypes)iI)
				{
					iValue += (iTemp / 4);
				}
				else
				{
					iValue++;
				}
			}
			else
			{
				iValue += (iTemp / 16);
			}
		}

		if (GC.getPromotionInfo(ePromotion).getTerrainDoubleMove(iI))
		{
			if (AI_getUnitAIType() == UNITAI_EXPLORE)
			{
				iValue += 20;
			}
			else if ((AI_getUnitAIType() == UNITAI_ATTACK) || (AI_getUnitAIType() == UNITAI_PILLAGE))
			{
				iValue += 10;
			}
			else
			{
			    iValue += 1;
			}
		}
	}

	for (iI = 0; iI < GC.getNumFeatureInfos(); iI++)
	{
		iTemp = GC.getPromotionInfo(ePromotion).getFeatureAttackPercent(iI);
		if (iTemp != 0)
		{
			iExtra = getExtraFeatureAttackPercent((FeatureTypes)iI);
			iTemp *= (100 + iExtra * 2);
			iTemp /= 100;
			if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
				(AI_getUnitAIType() == UNITAI_COUNTER))
			{
				iValue += (iTemp / 4);
			}
			else
			{
				iValue += (iTemp / 16);
			}
		}

		iTemp = GC.getPromotionInfo(ePromotion).getFeatureDefensePercent(iI);;
		if (iTemp != 0)
		{
			iExtra = getExtraFeatureDefensePercent((FeatureTypes)iI);
			iTemp *= (100 + iExtra * 2);
			iTemp /= 100;
			
			if (!noDefensiveBonus())
			{
				if (AI_getUnitAIType() == UNITAI_COUNTER)
				{
					if (plot()->getFeatureType() == (FeatureTypes)iI)
					{
						iValue += (iTemp / 4);
					}
					else
					{
						iValue++;
					}
				}
				else
				{
					iValue += (iTemp / 16);
				}
			}
		}

		if (GC.getPromotionInfo(ePromotion).getFeatureDoubleMove(iI))
		{
			if (AI_getUnitAIType() == UNITAI_EXPLORE)
			{
				iValue += 20;
			}
			else if ((AI_getUnitAIType() == UNITAI_ATTACK) || (AI_getUnitAIType() == UNITAI_PILLAGE))
			{
				iValue += 10;
			}
			else
			{
			    iValue += 1;
			}
		}
	}

    int iOtherCombat = 0; 
    int iSameCombat = 0;
    
    for (iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
    {
        if ((UnitCombatTypes)iI == getUnitCombatType())
        {
            iSameCombat += unitCombatModifier((UnitCombatTypes)iI);
        }
        else
        {
            iOtherCombat += unitCombatModifier((UnitCombatTypes)iI);
        }
    }

	for (iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
	{
		iTemp = GC.getPromotionInfo(ePromotion).getUnitCombatModifierPercent(iI);
		int iCombatWeight = 0;
        //Fighting their own kind
        if ((UnitCombatTypes)iI == getUnitCombatType())
        {
            if (iSameCombat >= iOtherCombat)
            {
                iCombatWeight = 70;//"axeman takes formation"
            }
            else
            {
                iCombatWeight = 30;
            }
        }
        else
        {
            //fighting other kinds
            if (unitCombatModifier((UnitCombatTypes)iI) > 10)
            {
                iCombatWeight = 70;//"spearman takes formation"
            }
            else
            {
                iCombatWeight = 30;
            }
        }

		iCombatWeight *= GET_PLAYER(getOwnerINLINE()).AI_getUnitCombatWeight((UnitCombatTypes)iI);
		iCombatWeight /= 100;		
		
		if ((AI_getUnitAIType() == UNITAI_COUNTER) || (AI_getUnitAIType() == UNITAI_CITY_COUNTER))
		{
		    iValue += (iTemp * iCombatWeight) / 50;
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			       (AI_getUnitAIType() == UNITAI_RESERVE))
		{
			iValue += (iTemp * iCombatWeight) / 100;
		}
		else
		{
			iValue += (iTemp * iCombatWeight) / 200;
		}
	}

	for (iI = 0; iI < NUM_DOMAIN_TYPES; iI++)
	{
		//WTF? why float and cast to int?
		//iTemp = ((int)((GC.getPromotionInfo(ePromotion).getDomainModifierPercent(iI) + getExtraDomainModifier((DomainTypes)iI)) * 100.0f));
		iTemp = GC.getPromotionInfo(ePromotion).getDomainModifierPercent(iI);
		if (AI_getUnitAIType() == UNITAI_COUNTER)
		{
			iValue += (iTemp * 1);
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			       (AI_getUnitAIType() == UNITAI_RESERVE))
		{
			iValue += (iTemp / 2);
		}
		else
		{
			iValue += (iTemp / 8);
		}
	}

	if (iValue > 0)
	{
		iValue += GC.getGameINLINE().getSorenRandNum(15, "AI Promote");
	}

	return iValue;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_shadow(UnitAITypes eUnitAI, int iMax, int iMaxRatio, bool bWithCargoOnly)
{
	PROFILE_FUNC();

	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestUnit = NULL;

	for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		if (pLoopUnit != this)
		{
			if (AI_plotValid(pLoopUnit->plot()))
			{
				if (pLoopUnit->isGroupHead())
				{
					if (!(pLoopUnit->isCargo()))
					{
						if (pLoopUnit->AI_getUnitAIType() == eUnitAI)
						{
							if (pLoopUnit->getGroup()->baseMoves() <= getGroup()->baseMoves())
							{
								if (!bWithCargoOnly || pLoopUnit->getGroup()->hasCargo())
								{
									int iShadowerCount = GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(pLoopUnit, MISSIONAI_SHADOW, getGroup());
									if (((-1 == iMax) || (iShadowerCount < iMax)) &&
										 ((-1 == iMaxRatio) || (iShadowerCount == 0) || (((100 * iShadowerCount) / std::max(1, pLoopUnit->getGroup()->countNumUnitAIType(eUnitAI))) <= iMaxRatio)))
									{
										if (!(pLoopUnit->plot()->isVisibleEnemyUnit(this)))
										{
											if (generatePath(pLoopUnit->plot(), 0, true, &iPathTurns))
											{
												//if (iPathTurns <= iMaxPath) XXX
												{
													iValue = 1 + pLoopUnit->getGroup()->getCargo();
													iValue *= 1000;
													iValue /= 1 + iPathTurns;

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
			}
		}
	}

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_SHADOW, NULL, pBestUnit);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), 0, false, false, MISSIONAI_SHADOW, NULL, pBestUnit);
			return true;
		}
	}

	return false;
}


// Returns true if a group was joined or a mission was pushed...
bool CvUnitAI::AI_group(UnitAITypes eUnitAI, int iMaxGroup, int iMaxOwnUnitAI, int iMinUnitAI, bool bIgnoreFaster, bool bIgnoreOwnUnitType, bool bStackOfDoom, int iMaxPath, bool bAllowRegrouping)
{
	PROFILE_FUNC();

	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	// if we are on a transport, then do not regroup
	if (isCargo())
	{
		return false;
	}

	if (!bAllowRegrouping)
	{
		if (getGroup()->getNumUnits() > 1)
		{
			return false;
		}
	}
	
	if ((getDomainType() == DOMAIN_LAND) && !canMoveAllTerrain())
	{
		if (area()->getNumAIUnits(getOwnerINLINE(), eUnitAI) == 0)
		{
			return false;
		}
	}

	if (!AI_canGroupWithAIType(eUnitAI))
	{
		return false;
	}

	iBestValue = MAX_INT;
	pBestUnit = NULL;

	for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		CvSelectionGroup* pLoopGroup = pLoopUnit->getGroup();
		CvPlot* pPlot = pLoopUnit->plot();
		if (AI_plotValid(pPlot))
		{
			if (iMaxPath > 0 || pPlot == plot())
			{
				if (!isEnemy(pPlot->getTeam()))
				{
					if (AI_allowGroup(pLoopUnit, eUnitAI))
					{
						if ((iMaxGroup == -1) || ((pLoopGroup->getNumUnits() + GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(pLoopUnit, MISSIONAI_GROUP, getGroup())) <= (iMaxGroup + ((bStackOfDoom) ? AI_stackOfDoomExtra() : 0))))
						{
							if ((iMaxOwnUnitAI == -1) || (pLoopGroup->countNumUnitAIType(AI_getUnitAIType()) <= (iMaxOwnUnitAI + ((bStackOfDoom) ? AI_stackOfDoomExtra() : 0))))
							{
								if ((iMinUnitAI == -1) || (pLoopGroup->countNumUnitAIType(eUnitAI) >= iMinUnitAI))
								{
									if (!bIgnoreFaster || (pLoopUnit->getGroup()->baseMoves() <= baseMoves()))
									{
										if (!bIgnoreOwnUnitType || (pLoopUnit->getUnitType() != getUnitType()))
										{
											if (!(pPlot->isVisibleEnemyUnit(this)))
											{
												if (generatePath(pPlot, 0, true, &iPathTurns))
												{
													if (iPathTurns <= iMaxPath)
													{
														iValue = 1000 * (iPathTurns + 1);
														iValue *= 4 + pLoopGroup->getCargo();
														iValue /= pLoopGroup->getNumUnits();


														if (iValue < iBestValue)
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
				}
			}
		}
	}

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			joinGroup(pBestUnit->getGroup());
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), 0, false, false, MISSIONAI_GROUP, NULL, pBestUnit);
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_groupMergeRange(UnitAITypes eUnitAI, int iMaxRange, bool bBiggerOnly, bool bAllowRegrouping, bool bIgnoreFaster)
{
	PROFILE_FUNC();


 	// if we are on a transport, then do not regroup
	if (isCargo())
	{
		return false;
	}

   if (!bAllowRegrouping)
	{
		if (getGroup()->getNumUnits() > 1)
		{
			return false;
		}
	}
	
	if ((getDomainType() == DOMAIN_LAND) && !canMoveAllTerrain())
	{
		if (area()->getNumAIUnits(getOwnerINLINE(), eUnitAI) == 0)
		{
			return false;
		}
	}
	
	if (!AI_canGroupWithAIType(eUnitAI))
	{
		return false;
	}
	
	// cached values
	CvPlot* pPlot = plot();
	CvSelectionGroup* pGroup = getGroup();
	
	// best match
	CvUnit* pBestUnit = NULL;
	int iBestValue = MAX_INT;
	// iterate over plots at each range
	for (int iDX = -(iMaxRange); iDX <= iMaxRange; iDX++)
	{
		for (int iDY = -(iMaxRange); iDY <= iMaxRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
			
			if (pLoopPlot != NULL && pLoopPlot->getArea() == pPlot->getArea())
			{
				CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
				while (pUnitNode != NULL)
				{
					CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
					
					CvSelectionGroup* pLoopGroup = pLoopUnit->getGroup();

					if (AI_allowGroup(pLoopUnit, eUnitAI))
					{
						if (!bIgnoreFaster || (pLoopUnit->getGroup()->baseMoves() <= baseMoves()))
						{
							if (!bBiggerOnly || (pLoopGroup->getNumUnits() >= pGroup->getNumUnits()))
							{
								int iPathTurns;
								if (generatePath(pLoopPlot, 0, true, &iPathTurns))
								{
									if (iPathTurns <= (iMaxRange + 2))
									{
										int iValue = 1000 * (iPathTurns + 1);
										iValue /= pLoopGroup->getNumUnits();

										if (iValue < iBestValue)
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

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			pGroup->mergeIntoGroup(pBestUnit->getGroup()); 
			return true;
		}
		else
		{
			pGroup->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), 0, false, false, MISSIONAI_GROUP, NULL, pBestUnit);
			return true;
		}
	}

	return false;
}

// Returns true if we loaded onto a transport or a mission was pushed...
bool CvUnitAI::AI_load(UnitAITypes eUnitAI, MissionAITypes eMissionAI, UnitAITypes eTransportedUnitAI, int iMinCargo, int iMinCargoSpace, int iMaxCargoSpace, int iMaxCargoOurUnitAI, int iFlags, int iMaxPath)
{
	PROFILE_FUNC();

	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	// XXX what to do about groups???
	/*if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}*/

	if (getCargo() > 0)
	{
		return false;
	}

	if (isCargo())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	
	if ((getDomainType() == DOMAIN_LAND) && !canMoveAllTerrain())
	{
		if (area()->getNumAIUnits(getOwnerINLINE(), eUnitAI) == 0)
		{
			return false;
		}
	}

	// do not load transports if we are already in a land war
	AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
	bool bLandWar = ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));
	if (!isBarbarian() && bLandWar && (eMissionAI != MISSIONAI_LOAD_SETTLER))
	{
		return false;
	}

	iBestValue = MAX_INT;
	pBestUnit = NULL;
	
	const int iLoadMissionAICount = 4;
	MissionAITypes aeLoadMissionAI[iLoadMissionAICount] = {MISSIONAI_LOAD_ASSAULT, MISSIONAI_LOAD_SETTLER, MISSIONAI_LOAD_SPECIAL, MISSIONAI_ATTACK_SPY};

	int iCurrentGroupSize = getGroup()->getNumUnits();

	for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		if (pLoopUnit != this)
		{
			if (AI_plotValid(pLoopUnit->plot()))
			{
				if (canLoadUnit(pLoopUnit, pLoopUnit->plot()))
				{
					// special case ASSAULT_SEA UnitAI, so that, if a unit is marked escort, but can load units, it will load them
					// transport units might have been built as escort, this most commonly happens with galleons
					UnitAITypes eLoopUnitAI = pLoopUnit->AI_getUnitAIType();
					if (eLoopUnitAI == eUnitAI)// || (eUnitAI == UNITAI_ASSAULT_SEA && eLoopUnitAI == UNITAI_ESCORT_SEA))
					{
						int iCargoSpaceAvailable = pLoopUnit->cargoSpaceAvailable(getSpecialUnitType(), getDomainType());
						iCargoSpaceAvailable -= GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(pLoopUnit, aeLoadMissionAI, iLoadMissionAICount, getGroup());
						if (iCargoSpaceAvailable > 0)
						{
							if ((eTransportedUnitAI == NO_UNITAI) || (pLoopUnit->getUnitAICargo(eTransportedUnitAI) > 0))
							{
								if ((iMinCargo == -1) || (pLoopUnit->getCargo() >= iMinCargo))
								{
									if ((iMinCargoSpace == -1) || (pLoopUnit->cargoSpaceAvailable() >= iMinCargoSpace))
									{
										if ((iMaxCargoSpace == -1) || (pLoopUnit->cargoSpaceAvailable() <= iMaxCargoSpace))
										{
											if ((iMaxCargoOurUnitAI == -1) || (pLoopUnit->getUnitAICargo(AI_getUnitAIType()) <= iMaxCargoOurUnitAI))
											{
												if (getGroup()->getHeadUnitAI() != UNITAI_CITY_DEFENSE || !plot()->isCity() || (plot()->getTeam() != getTeam()))
												{
													if (!(pLoopUnit->plot()->isVisibleEnemyUnit(this)))
													{
														CvPlot* pUnitTargetPlot = pLoopUnit->getGroup()->AI_getMissionAIPlot();
														if ((pUnitTargetPlot == NULL) || (pUnitTargetPlot->getTeam() == getTeam()) || (!pUnitTargetPlot->isOwned() || !isPotentialEnemy(pUnitTargetPlot->getTeam(), pUnitTargetPlot)))
														{
															if (generatePath(pLoopUnit->plot(), iFlags, true, &iPathTurns))
															{
																if (iPathTurns <= iMaxPath)
																{
																	// prefer a transport that can hold as much of our group as possible 
																	iValue = (std::max(0, iCurrentGroupSize - iCargoSpaceAvailable) * 5) + iPathTurns;

																	if (iValue < iBestValue)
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
							}
						}
					}
				}
			}
		}
	}

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			getGroup()->setTransportUnit(pBestUnit); // XXX is this dangerous (not pushing a mission...) XXX air units?
			return true;
		}
		else
		{
			int iCargoSpaceAvailable = pBestUnit->cargoSpaceAvailable(getSpecialUnitType(), getDomainType());
			FAssertMsg(iCargoSpaceAvailable > 0, "best unit has no space");

			// split our group to fit on the transport
			CvSelectionGroup* pOtherGroup = NULL;
			CvSelectionGroup* pSplitGroup = getGroup()->splitGroup(iCargoSpaceAvailable, this, &pOtherGroup);			
			FAssertMsg(pSplitGroup != NULL, "splitGroup failed");
			FAssertMsg(m_iGroupID == pSplitGroup->getID(), "splitGroup failed to put unit in the new group");

			if (pSplitGroup != NULL)
			{
				CvPlot* pOldPlot = pSplitGroup->plot();
				pSplitGroup->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), iFlags, false, false, eMissionAI, NULL, pBestUnit);
				bool bMoved = (pSplitGroup->plot() != pOldPlot);
				if (!bMoved && pOtherGroup != NULL)
				{
					joinGroup(pOtherGroup);
				}
				return bMoved;
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardCityBestDefender()
{
	CvCity* pCity;
	CvPlot* pPlot;

	pPlot = plot();
	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pPlot->getBestDefender(getOwnerINLINE()) == this)
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				return true;
			}
		}
	}

	return false;
}

bool CvUnitAI::AI_guardCityMinDefender(bool bSearch)
{
	PROFILE_FUNC();
	
	CvCity* pPlotCity = plot()->getPlotCity();
	if ((pPlotCity != NULL) && (pPlotCity->getOwnerINLINE() == getOwnerINLINE()))
	{
		int iCityDefenderCount = pPlotCity->plot()->plotCount(PUF_isUnitAIType, UNITAI_CITY_DEFENSE, -1, getOwnerINLINE());
		if ((iCityDefenderCount - 1) < pPlotCity->AI_minDefenders())
		{
			if ((iCityDefenderCount <= 2) || (GC.getGame().getSorenRandNum(5, "AI shuffle defender") != 0))
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				return true;
			}
		}
	}
	
	if (bSearch)
	{
		int iBestValue = 0;
		CvPlot* pBestPlot = NULL;
		CvPlot* pBestGuardPlot = NULL;
		
		CvCity* pLoopCity;
		int iLoop;

		int iCurrentTurn = GC.getGame().getGameTurn();
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (AI_plotValid(pLoopCity->plot()))
			{
				int iDefendersHave = pLoopCity->plot()->plotCount(PUF_isUnitAIType, UNITAI_CITY_DEFENSE, -1, getOwnerINLINE());
				int iDefendersNeed = pLoopCity->AI_minDefenders();
				if (iDefendersHave < iDefendersNeed)
				{
					if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
					{
						iDefendersHave += GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GUARD_CITY, getGroup());
						if (iDefendersHave < iDefendersNeed + 1)
						{
							int iPathTurns;
							if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
							{
								if (iPathTurns <= 10)
								{
									int iValue = (iDefendersNeed - iDefendersHave) * 20;
									iValue += 2 * std::min(15, iCurrentTurn - pLoopCity->getGameTurnAcquired());
									if (pLoopCity->isOccupation())
									{
										iValue += 5;
									}
									iValue -= iPathTurns;

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestGuardPlot = pLoopCity->plot();
									}
								}
							}
						}
					}
				}
			}
		}
		if (pBestPlot != NULL)
		{
			if (atPlot(pBestGuardPlot))
			{
				FAssert(pBestGuardPlot == pBestPlot);
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				return true;
			}
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, pBestGuardPlot);
			return true;
		}
	}
	
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardCity(bool bLeave, bool bSearch, int iMaxPath)
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvCity* pCity;
	CvCity* pLoopCity;
	CvUnit* pLoopUnit;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestGuardPlot;
	bool bDefend;
	int iExtra;
	int iCount;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	FAssert(getDomainType() == DOMAIN_LAND);
	FAssert(canDefend());

	pPlot = plot();
	pCity = pPlot->getPlotCity();

	if ((pCity != NULL) && (pCity->getOwnerINLINE() == getOwnerINLINE())) // XXX check for other team?
	{
		if (bLeave && !(pCity->AI_isDanger()))
		{
			iExtra = 1;
		}
		else
		{
			iExtra = (bSearch ? 0 : -GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pPlot, 2));
		}

		bDefend = false;

		if (pPlot->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE()) == 1) // XXX check for other team's units?
		{
			bDefend = true;
		}
		else if (!(pCity->AI_isDefended(((AI_isCityAIType()) ? -1 : 0) + iExtra))) // XXX check for other team's units?
		{
			if (AI_isCityAIType())
			{
				bDefend = true;
			}
			else
			{
				iCount = 0;

				pUnitNode = pPlot->headUnitNode();

				while (pUnitNode != NULL)
				{
					pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pPlot->nextUnitNode(pUnitNode);

					if (pLoopUnit->getOwnerINLINE() == getOwnerINLINE())
					{
						if (pLoopUnit->isGroupHead())
						{
							if (!(pLoopUnit->isCargo()))
							{
								if (pLoopUnit->canDefend())
								{
									if (!(pLoopUnit->AI_isCityAIType()))
									{
										if (!(pLoopUnit->isHurt()))
										{
											if (pLoopUnit->isWaiting())
											{
												FAssert(pLoopUnit != this);
												iCount++;
											}
										}
									}
									else
									{
										if (pLoopUnit->getGroup()->getMissionType(0) != MISSION_SKIP)
										{
											iCount++;											
										}
									}
								}
							}
						}
					}
				}

				if (!(pCity->AI_isDefended(iCount + iExtra))) // XXX check for other team's units?
				{
					bDefend = true;
				}
			}
		}

		if (bDefend)
		{			
			CvSelectionGroup* pOldGroup = getGroup();
			CvUnit* pEjectedUnit = getGroup()->AI_ejectBestDefender(pPlot);
			
			if (pEjectedUnit != NULL)
			{
				if (pPlot->plotCount(PUF_isCityAIType, -1, -1, getOwnerINLINE()) == 0)
				{
					if (pEjectedUnit->cityDefenseModifier() > 0)
					{
						pEjectedUnit->AI_setUnitAIType(UNITAI_CITY_DEFENSE);
					}
				}
				pEjectedUnit->getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				if (pEjectedUnit->getGroup() == pOldGroup || pEjectedUnit == this)
				{
					return true;
				}
				else
				{
					return false;
				}
			}
			else
			{
				//This unit is not suited for defense, skip the mission
				//to protect this city but encourage others to defend instead.
				getGroup()->pushMission(MISSION_SKIP);
				if (!isHurt())
				{
					finishMoves();
				}
			}
			return true;
		}
	}

	if (bSearch)
	{
		iBestValue = MAX_INT;
		pBestPlot = NULL;
		pBestGuardPlot = NULL;

		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (AI_plotValid(pLoopCity->plot()))
			{
				if (!(pLoopCity->AI_isDefended((!AI_isCityAIType()) ? pLoopCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isNotCityAIType) : 0)))	// XXX check for other team's units?
				{
					// WW2 supply rule (Tigranes, build 13): don't send defenders into a starving city unless it is an objective
					if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)) && (!pLoopCity->isWW2Starving() || pLoopCity->isWW2Objective()))
					{
						if ((GC.getGame().getGameTurn() - pLoopCity->getGameTurnAcquired() < 10) || GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GUARD_CITY, getGroup()) < 2)
						{
							if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
							{
								if (iPathTurns <= iMaxPath)
								{
									iValue = iPathTurns;

									if (iValue < iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestGuardPlot = pLoopCity->plot();
										FAssert(!atPlot(pBestPlot));
									}
								}
							}
						}
					}
				}

				if (pBestPlot != NULL)
				{
					break;
				}
			}
		}

		if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
		{
			FAssert(!atPlot(pBestPlot));
			// split up group if we are going to defend, so rest of group has opportunity to do something else
//			if (getGroup()->getNumUnits() > 1)
//			{
//				getGroup()->AI_separate();	// will change group
//			}
//
//			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, pBestGuardPlot);
//			return true;

			CvSelectionGroup* pOldGroup = getGroup();
			CvUnit* pEjectedUnit = getGroup()->AI_ejectBestDefender(pPlot);
			
			if (pEjectedUnit != NULL)
			{
				pEjectedUnit->getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				if (pEjectedUnit->getGroup() == pOldGroup || pEjectedUnit == this)
				{
					return true;
				}
				else
				{
					return false;
				}
			}
			else
			{
				//This unit is not suited for defense, skip the mission
				//to protect this city but encourage others to defend instead.
				if (atPlot(pBestGuardPlot))
				{
					getGroup()->pushMission(MISSION_SKIP);
				}
				else
				{
					getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				}
				return true;				
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardCityAirlift()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity != pCity)
		{
			if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
			{
				if (!(pLoopCity->AI_isDefended((!AI_isCityAIType()) ? pLoopCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isNotCityAIType) : 0)))	// XXX check for other team's units?
				{
					iValue = pLoopCity->getPopulation();

					if (pLoopCity->AI_isDanger())
					{
						iValue *= 2;
					}

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopCity->plot();
						FAssert(pLoopCity != pCity);
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardBonus(int iMinValue)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestGuardPlot;
	ImprovementTypes eImprovement;
	BonusTypes eNonObsoleteBonus;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGuardPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());

				if (eNonObsoleteBonus != NO_BONUS)
				{
					eImprovement = pLoopPlot->getImprovementType();

					if ((eImprovement != NO_IMPROVEMENT) && GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
					{
						iValue = GET_PLAYER(getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus);

						iValue += std::max(0, 200 * GC.getBonusInfo(eNonObsoleteBonus).getAIObjective());

						if (pLoopPlot->getPlotGroupConnectedBonus(getOwnerINLINE(), eNonObsoleteBonus) == 1)
						{
							iValue *= 2;
						}

						if (iValue > iMinValue)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_GUARD_BONUS, getGroup()) == 0)
								{
									if (generatePath(pLoopPlot, 0, true, &iPathTurns))
									{
										iValue *= 1000;

										iValue /= (iPathTurns + 1);

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestGuardPlot = pLoopPlot;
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

	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			return true;
		}
	}

	return false;
}

int CvUnitAI::AI_getPlotDefendersNeeded(CvPlot* pPlot, int iExtra)
{
	int iNeeded = iExtra;
	BonusTypes eNonObsoleteBonus = pPlot->getNonObsoleteBonusType(getTeam());
	if (eNonObsoleteBonus != NO_BONUS)
	{
		iNeeded += (GET_PLAYER(getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus) + 10) / 19;
	}

	int iDefense = pPlot->defenseModifier(getTeam(), true);

	iNeeded += (iDefense + 25) / 50;

	if (iNeeded == 0)
	{
		return 0;
	}

	iNeeded += GET_PLAYER(getOwnerINLINE()).AI_getPlotAirbaseValue(pPlot) / 50;

	int iNumHostiles = 0;
	int iNumPlots = 0;

	int iRange = 2;
	for (int iX = -iRange; iX <= iRange; iX++)
	{
		for (int iY = -iRange; iY <= iRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iX, iY);
			if (pLoopPlot != NULL)
			{
				iNumHostiles += pLoopPlot->getNumVisibleEnemyDefenders(this);
				if ((pLoopPlot->getTeam() != getTeam()) || pLoopPlot->isCoastalLand())
				{
				    iNumPlots++;
                    if (isEnemy(pLoopPlot->getTeam()))
                    {
                        iNumPlots += 4;
                    }
				}
			}
		}
	}

	if ((iNumHostiles == 0) && (iNumPlots < 4))
	{
		if (iNeeded > 1)
		{
			iNeeded = 1;
		}
		else
		{
			iNeeded = 0;
		}
	}

	// WWII in the Pacific+ (Tigranes, build 33): guards beyond what a Fort holds free would cost supply gold, unless the stack
	// there is exempt. AI_guardFort keeps one unit more than the number returned, so this stops one short.
	int iFree = std::max(1, GC.getDefineINT("WW2_CROWD_FREE_BASE") - 1);
	if (iNeeded > iFree && !pPlot->isCity() && pPlot->getImprovementType() != NO_IMPROVEMENT && pPlot->getImprovementType() == getWW2FortImprovement()
		&& !GET_PLAYER(getOwnerINLINE()).isWW2CrowdExemptPlot(pPlot))
	{
		iNeeded = iFree;
	}

	return iNeeded;
}

bool CvUnitAI::AI_guardFort(bool bSearch)
{
	PROFILE_FUNC();
	
	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		ImprovementTypes eImprovement = plot()->getImprovementType();
		if (eImprovement != NO_IMPROVEMENT)
		{
			if (GC.getImprovementInfo(eImprovement).isActsAsCity())
			{
				if (plot()->plotCount(PUF_isCityAIType, -1, -1, getOwnerINLINE()) <= AI_getPlotDefendersNeeded(plot(), 0))
				{
					getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_BONUS, plot());
					return true;
				}
			}
		}
	}
	
	if (!bSearch)
	{
		return false;
	}

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestGuardPlot = NULL;

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot) && !atPlot(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
				if (eImprovement != NO_IMPROVEMENT)
				{
					if (GC.getImprovementInfo(eImprovement).isActsAsCity())
					{
						int iValue = AI_getPlotDefendersNeeded(pLoopPlot, 0);

						if (iValue > 0)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_GUARD_BONUS, getGroup()) < iValue)
								{
									int iPathTurns;
									if (generatePath(pLoopPlot, 0, true, &iPathTurns))
									{
										iValue *= 1000;

										iValue /= (iPathTurns + 2);

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestGuardPlot = pLoopPlot;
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

	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			return true;
		}
	}

	return false;
}
// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardCitySite()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestGuardPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGuardPlot = NULL;

	for (iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		pLoopPlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
		if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_GUARD_CITY, getGroup()) == 0)
		{
			if (generatePath(pLoopPlot, 0, true, &iPathTurns))
			{
				iValue = pLoopPlot->getFoundValue(getOwnerINLINE());
				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = getPathEndTurnPlot();
					pBestGuardPlot = pLoopPlot;
				}
			}
		}
	}
	
	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, pBestGuardPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, pBestGuardPlot);
			return true;
		}
	}

	return false;
}



// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardSpy(int iRandomPercent)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestGuardPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGuardPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
			{
				iValue = 0;
				if (pLoopCity->isProductionUnit())
				{
					if (isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo(pLoopCity->getProductionUnit()).getUnitClassType())))
					{
						iValue = 4;
					}
				}
				else if (pLoopCity->isProductionBuilding())
				{
					if (isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pLoopCity->getProductionBuilding()).getBuildingClassType())))
					{
						iValue = 5;
					}
				}
				else if (pLoopCity->isProductionProject())
				{
					if (isLimitedProject(pLoopCity->getProductionProject()))
					{
						iValue = 6;
					}
				}
				if (iValue > 0)
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GUARD_SPY, getGroup()) == 0)
					{
						int iPathTurns;
						if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
						{
							iValue *= 100 + GC.getGameINLINE().getSorenRandNum(iRandomPercent, "AI Guard Spy");
							//iValue /= 100;
							iValue /= iPathTurns + 1;

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								pBestGuardPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_SPY, pBestGuardPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_SPY, pBestGuardPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_destroySpy()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvCity* pBestCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestCity = NULL;

	for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_getAttitude((PlayerTypes)iI) <= ATTITUDE_ANNOYED)
				{
					for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
					{
						if (AI_plotValid(pLoopCity->plot()))
						{
							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_ATTACK_SPY, getGroup()) == 0)
							{
								if (generatePath(pLoopCity->plot(), 0, true))
								{
									iValue = (pLoopCity->getPopulation() * 2);

									iValue += pLoopCity->getYieldRate(YIELD_PRODUCTION);

									if (atPlot(pLoopCity->plot()))
									{
										iValue *= 4;
										iValue /= 3;
									}

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestCity = pLoopCity;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestCity != NULL))
	{
		if (atPlot(pBestCity->plot()))
		{
			if (canDestroy(pBestCity->plot()))
			{
				if (pBestCity->getProduction() > ((pBestCity->getProductionNeeded() * 2) / 3))
				{
					if (pBestCity->isProductionUnit())
					{
						if (isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo(pBestCity->getProductionUnit()).getUnitClassType())))
						{
							getGroup()->pushMission(MISSION_DESTROY);
							return true;
						}
					}
					else if (pBestCity->isProductionBuilding())
					{
						if (isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pBestCity->getProductionBuilding()).getBuildingClassType())))
						{
							getGroup()->pushMission(MISSION_DESTROY);
							return true;
						}
					}
					else if (pBestCity->isProductionProject())
					{
						if (isLimitedProject(pBestCity->getProductionProject()))
						{
							getGroup()->pushMission(MISSION_DESTROY);
							return true;
						}
					}
				}
			}

			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, pBestCity->plot());
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestCity->plot());
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_sabotageSpy()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestSabotagePlot;
	bool abPlayerAngry[MAX_PLAYERS];
	ImprovementTypes eImprovement;
	BonusTypes eNonObsoleteBonus;
	int iValue;
	int iBestValue;
	int iI;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		abPlayerAngry[iI] = false;

		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_getAttitude((PlayerTypes)iI) <= ATTITUDE_ANNOYED)
				{
					abPlayerAngry[iI] = true;
				}
			}
		}
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestSabotagePlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->isOwned())
			{
				if (pLoopPlot->getTeam() != getTeam())
				{
					if (abPlayerAngry[pLoopPlot->getOwnerINLINE()])
					{
						eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(pLoopPlot->getTeam());

						if (eNonObsoleteBonus != NO_BONUS)
						{
							eImprovement = pLoopPlot->getImprovementType();

							if ((eImprovement != NO_IMPROVEMENT) && GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
							{
								if (canSabotage(pLoopPlot))
								{
									iValue = GET_PLAYER(pLoopPlot->getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus);

									if (pLoopPlot->isConnectedToCapital() && (pLoopPlot->getPlotGroupConnectedBonus(pLoopPlot->getOwnerINLINE(), eNonObsoleteBonus) == 1))
									{
										iValue *= 3;
									}

									if (iValue > 25)
									{
										if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ATTACK_SPY, getGroup()) == 0)
										{
											if (generatePath(pLoopPlot, 0, true))
											{
												if (iValue > iBestValue)
												{
													iBestValue = iValue;
													pBestPlot = getPathEndTurnPlot();
													pBestSabotagePlot = pLoopPlot;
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

	if ((pBestPlot != NULL) && (pBestSabotagePlot != NULL))
	{
		if (atPlot(pBestSabotagePlot))
		{
			getGroup()->pushMission(MISSION_SABOTAGE);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestSabotagePlot);
			return true;
		}
	}

	return false;
}


bool CvUnitAI::AI_pickupTargetSpy()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestPickupPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, pCity->plot());
				return true;
			}
		}
	}

	iBestValue = MAX_INT;
	pBestPlot = NULL;
	pBestPickupPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
					{
						iValue = iPathTurns;

						if (iValue < iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = getPathEndTurnPlot();
							pBestPickupPlot = pLoopCity->plot();
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestPickupPlot != NULL))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestPickupPlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_chokeDefend()
{
	CvCity* pCity;
	int iPlotDanger;

	FAssert(AI_isCityAIType());

	// XXX what about amphib invasions?

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pCity->AI_neededDefenders() > 1)
			{
				if (pCity->AI_isDefended(pCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isNotCityAIType)))
				{
					iPlotDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3);

					if (iPlotDanger <= 4)
					{
						if (AI_anyAttack(1, 65, std::max(0, (iPlotDanger - 1))))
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


// Returns true if a mission was pushed...
bool CvUnitAI::AI_heal(int iDamagePercent, int iMaxPath)
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pEntityNode;
	std::vector<CvUnit*> aeDamagedUnits;
	CvSelectionGroup* pGroup;
	CvUnit* pLoopUnit;
	int iTotalDamage;
	int iTotalHitpoints;
	int iHurtUnitCount;
	bool bRetreat;

	// WW2 build 30: a ship heals only in port, so a damaged one heals there or sails to the nearest one
	if (getDomainType() == DOMAIN_SEA)
	{
		return AI_ww2ShipToPort((iDamagePercent == 0) ? 10 : iDamagePercent, std::min(iMaxPath, 12));
	}
	
	if (plot()->getWW2Radiation() > 0) // build 32: nothing heals here
	{
		return false;
	}

	if (plot()->getFeatureType() != NO_FEATURE)
	{
		if (GC.getFeatureInfo(plot()->getFeatureType()).getTurnDamage() != 0)
		{
			//Pass through
			//(actively seeking a safe spot may result in unit getting stuck)
			return false;
		}
	}
	
	pGroup = getGroup();
	
	if (iDamagePercent == 0)
	{
	    iDamagePercent = 10;	    
	}	

	bRetreat = false;
	
    if (getGroup()->getNumUnits() == 1)
	{
	    if (getDamage() > 0)
        {
        	
            if (plot()->isCity() || (healTurns(plot()) == 1))
            {
                if (!(isAlwaysHeal()))
                {
                    getGroup()->pushMission(MISSION_HEAL);
                    return true;
                }
            }
        }
        return false;
	}
	
	iMaxPath = std::min(iMaxPath, 2);

	pEntityNode = getGroup()->headUnitNode();

    iTotalDamage = 0;
    iTotalHitpoints = 0;
    iHurtUnitCount = 0;
	while (pEntityNode != NULL)
	{
		pLoopUnit = ::getUnit(pEntityNode->m_data);
		FAssert(pLoopUnit != NULL);
		pEntityNode = pGroup->nextUnitNode(pEntityNode);

		int iDamageThreshold = (pLoopUnit->maxHitPoints() * iDamagePercent) / 100;

		if (NO_UNIT != getLeaderUnitType())
		{
			iDamageThreshold /= 2;
		}
		
		if (pLoopUnit->getDamage() > 0)
		{
		    iHurtUnitCount++;
		}
		iTotalDamage += pLoopUnit->getDamage();
		iTotalHitpoints += pLoopUnit->maxHitPoints();
		

		if (pLoopUnit->getDamage() > iDamageThreshold)
		{
			bRetreat = true;

			if (!(pLoopUnit->hasMoved()))
			{
				if (!(pLoopUnit->isAlwaysHeal()))
				{
					if (pLoopUnit->healTurns(pLoopUnit->plot()) <= iMaxPath)
					{
					    aeDamagedUnits.push_back(pLoopUnit);
					}
				}
			}
		}
	}
	if (iHurtUnitCount == 0)
	{
	    return false;
	}
	
	bool bPushedMission = false;
    if (plot()->isCity() && (plot()->getOwnerINLINE() == getOwnerINLINE()))
	{
		FAssertMsg(((int) aeDamagedUnits.size()) <= iHurtUnitCount, "damaged units array is larger than our hurt unit count");

		for (unsigned int iI = 0; iI < aeDamagedUnits.size(); iI++)
		{
			CvUnit* pUnitToHeal = aeDamagedUnits[iI];
			pUnitToHeal->joinGroup(NULL);
			pUnitToHeal->getGroup()->pushMission(MISSION_HEAL);

			// note, removing the head unit from a group will force the group to be completely split if non-human
			if (pUnitToHeal == this)
			{
				bPushedMission = true;
			}

			iHurtUnitCount--;
		}
	}
	
	if ((iHurtUnitCount * 2) > pGroup->getNumUnits())
	{
		FAssertMsg(pGroup->getNumUnits() > 0, "group now has zero units");
	
	    if (AI_moveIntoCity(2))
		{
			return true;
		}
		else if (healRate(plot()) > 10)
	    {
            pGroup->pushMission(MISSION_HEAL);
            return true;
	    }
	}
	
	return bPushedMission;
}


// WWII in the Pacific+ (build 30): ships heal only in a friendly port. If a ship in this group (not cargo) has lost
// more than iDamagePercent of its health: in port, the hurt ships split off and heal (the rest go on, as AI_heal does);
// at sea, the group sails to the nearest port of its own team (any Allied city for the Allies) that it can reach
// within iMaxPath turns. Cost: one pass over the team's cities, then at most 3 path searches, nearest ports first,
// and only ports close enough to be reached in time by straight distance. Returns true if a mission was pushed.
bool CvUnitAI::AI_ww2ShipToPort(int iDamagePercent, int iMaxPath)
{
	if (getDomainType() != DOMAIN_SEA || isCargo())
	{
		return false;
	}

	CvSelectionGroup* pGroup = getGroup();
	std::vector<CvUnit*> aHurt;
	CLLNode<IDInfo>* pEntityNode = pGroup->headUnitNode();
	while (pEntityNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pEntityNode->m_data);
		pEntityNode = pGroup->nextUnitNode(pEntityNode);
		if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->getDamage() * 100 > pLoopUnit->maxHitPoints() * iDamagePercent)
		{
			aHurt.push_back(pLoopUnit);
		}
	}
	if (aHurt.empty())
	{
		return false;
	}

	if (!isWW2ShipAwayFromPort(plot()))
	{
		if (pGroup->getNumUnits() == 1)
		{
			if (canHeal(plot()))
			{
				pGroup->pushMission(MISSION_HEAL);
				return true;
			}
			return false;
		}
		bool bPushed = false;
		for (unsigned int iI = 0; iI < aHurt.size(); iI++)
		{
			CvUnit* pUnitToHeal = aHurt[iI];
			if (!pUnitToHeal->hasMoved() && pUnitToHeal->canHeal(plot()))
			{
				pUnitToHeal->joinGroup(NULL);
				pUnitToHeal->getGroup()->pushMission(MISSION_HEAL);
				// removing the head unit splits a computer player's group completely
				if (pUnitToHeal == this)
				{
					bPushed = true;
				}
			}
		}
		return bPushed;
	}

	if (iMaxPath <= 0)
	{
		return false;
	}
	int iMaxDistance = iMaxPath * std::max(1, baseMoves()) + 1;
	CvPlot* apNear[3] = {NULL, NULL, NULL};
	int aiNear[3] = {MAX_INT, MAX_INT, MAX_INT};
	for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kPlayer.isAlive() || kPlayer.getTeam() != getTeam())
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			CvPlot* pCityPlot = pLoopCity->plot();
			int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE());
			if (iDistance > iMaxDistance || iDistance >= aiNear[2] || !pCityPlot->isAdjacentToArea(area()) || pCityPlot->isVisibleEnemyUnit(this)
				|| pCityPlot->getWW2Radiation() > 0) // build 32: no healing in a radioactive port
			{
				continue;
			}
			int iSlot = 2;
			while (iSlot > 0 && iDistance < aiNear[iSlot - 1])
			{
				aiNear[iSlot] = aiNear[iSlot - 1];
				apNear[iSlot] = apNear[iSlot - 1];
				iSlot--;
			}
			aiNear[iSlot] = iDistance;
			apNear[iSlot] = pCityPlot;
		}
	}

	CvPlot* pBestPlot = NULL;
	int iBestTurns = MAX_INT;
	for (int iI = 0; iI < 3; iI++)
	{
		int iPathTurns;
		if (apNear[iI] != NULL && generatePath(apNear[iI], 0, true, &iPathTurns) && iPathTurns <= iMaxPath && iPathTurns < iBestTurns)
		{
			iBestTurns = iPathTurns;
			pBestPlot = apNear[iI];
		}
	}
	if (pBestPlot != NULL)
	{
		pGroup->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_afterAttack()
{
	if (!isMadeAttack())
	{
		return false;
	}
	
	if (!canFight())
	{
		return false;
	}

	if (isBlitz())
	{
		return false;
	}

	if (getDomainType() == DOMAIN_LAND)
	{
		if (AI_guardCity(false, true, 1))
		{
			return true;
		}
	}

	if (AI_pillageRange(1))
	{
		return true;
	}

	if (AI_retreatToCity(false, false, 1))
	{
		return true;
	}

	if (AI_hide())
	{
		return true;
	}

	if (AI_goody(1))
	{
		return true;
	}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - ranged bombardment plot AI
	// Dale - RB: Field Bombard START
	if (AI_RbombardPlot(getDCMBombRange(), 0))
	{
		return true;
	}
	// RevolutionDCM - end
/************************************************************************************************/
/* DCM										END												    */
/************************************************************************************************/

	if (AI_pillageRange(2))
	{
		return true;
	}

	if (AI_defend())
	{
		return true;
	}

	if (AI_safety())
	{
		return true;
	}

	return false;
}


// WWII in the Pacific+ (Tigranes, build 36): "USA never knows what to do with their free Great Spy, encourage him to join
// another Great Person to start early golden age". America's free Great Spy (the MAGIC event) had the AI of an attacking
// soldier and stood on Oahu's Radar Station from turn 29 to the end; and a new Great Leader spent himself on Encourage
// Emigration before he looked at a Golden Age. Now a computer nation that owns a Great Spy starts its Golden Age as soon
// as it has the second Great Person, and the spy waits in a city until then (CvPlayer::isWW2GreatSpyWaiting; its best city
// works for that second one, CvCityAI::AI_specialistValue). After the first Golden Age, which needs only 2 of them, a
// Great Spy does what he did in the original game. Returns true if a mission was pushed.
bool CvUnitAI::AI_ww2GreatSpyGoldenAge()
{
	if (!isGoldenAge() || isHuman() || isBarbarian())
	{
		return false;
	}

	static UnitClassTypes eGreatSpy = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_GREAT_SPY");
	const bool bSpy = (getUnitClassType() == eGreatSpy);

	if (bSpy && AI_getUnitAIType() != getUnitInfo().getDefaultUnitAIType())
	{
		AI_setUnitAIType((UnitAITypes)getUnitInfo().getDefaultUnitAIType());
	}

	if (!GET_PLAYER(getOwnerINLINE()).isWW2GreatSpyWaiting())
	{
		return false;
	}

	if (AI_goldenAge())
	{
		CvWString szName = getName();
		gDLL->logMsg("WW2_GreatPeople.log", CvString::format("turn %d player %d: %S starts a Golden Age together with the Great Spy", GC.getGameINLINE().getGameTurn(), getOwnerINLINE(), szName.GetCString()).c_str());
		return true;
	}

	if (!bSpy)
	{
		return false;
	}

	if (AI_retreatToCity())
	{
		return true;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return true;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_goldenAge()
{
	if (canGoldenAge(plot()))
	{
		getGroup()->pushMission(MISSION_GOLDEN_AGE);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_spreadReligion()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestSpreadPlot;
	ReligionTypes eReligion;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iPlayerMultiplierPercent;
	int iLoop;
	int iI;


    bool bCultureVictory = GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_CULTURE2);
	eReligion = NO_RELIGION;

	if (eReligion == NO_RELIGION)
	{
		if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
		{
			if (m_pUnitInfo->getReligionSpreads(GET_PLAYER(getOwnerINLINE()).getStateReligion()) > 0)
			{
				eReligion = GET_PLAYER(getOwnerINLINE()).getStateReligion();
			}
		}
	}

	if (eReligion == NO_RELIGION)
	{
		for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
		{
			//if (bCultureVictory || GET_TEAM(getTeam()).hasHolyCity((ReligionTypes)iI))
			{
				if (m_pUnitInfo->getReligionSpreads((ReligionTypes)iI) > 0)
				{
					eReligion = ((ReligionTypes)iI);
					break;
				}
			}
		}
	}

	if (eReligion == NO_RELIGION)
	{
		return false;
	}

	bool bHasHolyCity = GET_TEAM(getTeam()).hasHolyCity(eReligion);
	bool bHasAnyHolyCity = bHasHolyCity;
	if (!bHasAnyHolyCity)
	{
		for (iI = 0; !bHasAnyHolyCity && iI < GC.getNumReligionInfos(); iI++)
		{
			bHasAnyHolyCity = GET_TEAM(getTeam()).hasHolyCity((ReligionTypes)iI);
		}
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestSpreadPlot = NULL;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
		    iPlayerMultiplierPercent = 0;

			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				if (bHasHolyCity)
				{
					iPlayerMultiplierPercent = 100;
					if (!bCultureVictory || ((eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion()) && bHasHolyCity))
					{
						if (GET_PLAYER((PlayerTypes)iI).getStateReligion() == NO_RELIGION)
						{
							if (0 == (GET_PLAYER((PlayerTypes)iI).getNonStateReligionHappiness()))
							{
								iPlayerMultiplierPercent += 600;
							}
						}
						else if (GET_PLAYER((PlayerTypes)iI).getStateReligion() == eReligion)
						{
							iPlayerMultiplierPercent += 300;
						}
						else
						{
							if (GET_PLAYER((PlayerTypes)iI).hasHolyCity(GET_PLAYER((PlayerTypes)iI).getStateReligion()))
							{
								iPlayerMultiplierPercent += 50;
							}
							else
							{
								iPlayerMultiplierPercent += 300;
							}
						}
						
						int iReligionCount = GET_PLAYER((PlayerTypes)iI).countTotalHasReligion();
						int iCityCount = GET_PLAYER(getOwnerINLINE()).getNumCities();
						//magic formula to produce normalized adjustment factor based on religious infusion
						int iAdjustment = (100 * (iCityCount + 1));
						iAdjustment /= ((iCityCount + 1) + iReligionCount);
						iAdjustment = (((iAdjustment - 25) * 4) / 3);
						
						iAdjustment = (std::max(10, iAdjustment));
						
						iPlayerMultiplierPercent *= iAdjustment;
						iPlayerMultiplierPercent /= 100;

						// if we have a holy city, but not this holy city, then we will likely switch
						// religions soon, so try to spread this religion internally, not externally
						if (bHasAnyHolyCity && !bHasHolyCity)
						{
							iPlayerMultiplierPercent /= 10;
						}
					}
				}
			}
			else if (iI == getOwnerINLINE())
			{
				iPlayerMultiplierPercent = 100;
			}
			else if (bHasHolyCity)
			{
				iPlayerMultiplierPercent = 80;
			}
			
			if (iPlayerMultiplierPercent > 0)
			{
				for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
				{

					if (AI_plotValid(pLoopCity->plot()) && pLoopCity->area() == area())
					{
						if (canSpread(pLoopCity->plot(), eReligion))
						{
							if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD, getGroup()) == 0)
								{
									if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
									{
										iValue = (7 + (pLoopCity->getPopulation() * 4));

										bool bOurCity = false;
										if (pLoopCity->getOwnerINLINE() == getOwnerINLINE())
										{
											iValue *= (bCultureVictory ? 16 : 4);
											bOurCity = true;
										}
										else if (pLoopCity->getTeam() == getTeam())
										{
											iValue *= 3;
											bOurCity = true;
										}
										else
										{
											iValue *= iPlayerMultiplierPercent;
											iValue /= 100;
										}
										
										int iCityReligionCount = pLoopCity->getReligionCount();
										int iReligionCountFactor = iCityReligionCount;

										if (bOurCity)
										{
											// count cities with no religion the same as cities with 2 religions
											// prefer a city with exactly 1 religion already
											if (iCityReligionCount == 0)
											{
												iReligionCountFactor = 2;
											}
											else if (iCityReligionCount == 1)
											{
												iValue *= 2;
											}
										}
										else
										{
											// absolutely prefer cities with zero religions
											if (iCityReligionCount == 0)
											{
												iValue *= 2;
											}

											// not our city, so prefer the lowest number of religions (increment so no divide by zero)
											iReligionCountFactor++;
										}

										iValue /= iReligionCountFactor;

										FAssert(iPathTurns > 0);
										
										bool bForceMove = false;
										if (isHuman())
										{
											//If human, prefer to spread to the player where automated from.
											if (plot()->getOwnerINLINE() == pLoopCity->getOwnerINLINE())
											{
												iValue *= 10;
												if (pLoopCity->isRevealed(getTeam(), false))
												{
													bForceMove = true;
												}
											}
										}

										iValue *= 1000;

										iValue /= (iPathTurns + 2);

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = bForceMove ? pLoopCity->plot() : getPathEndTurnPlot();
											pBestSpreadPlot = pLoopCity->plot();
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

	if ((pBestPlot != NULL) && (pBestSpreadPlot != NULL))
	{
		if (atPlot(pBestSpreadPlot))
		{
			getGroup()->pushMission(MISSION_SPREAD, eReligion);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_SPREAD, pBestSpreadPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_spreadCorporation()
{
	PROFILE_FUNC();

	CorporationTypes eCorporation = NO_CORPORATION;	

	for (int iI = 0; iI < GC.getNumCorporationInfos(); ++iI)
	{
		if (m_pUnitInfo->getCorporationSpreads((CorporationTypes)iI) > 0)
		{
			eCorporation = ((CorporationTypes)iI);
			break;
		}
	}

	if (NO_CORPORATION == eCorporation)
	{
		return false;
	}
	bool bHasHQ = (GET_TEAM(getTeam()).hasHeadquarters((CorporationTypes)iI));

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestSpreadPlot = NULL;

	CvTeam& kTeam = GET_TEAM(getTeam());
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kLoopPlayer.isAlive() && (bHasHQ || (getTeam() == kLoopPlayer.getTeam())))
		{
			int iLoopPlayerCorpCount = kLoopPlayer.countCorporations(eCorporation);
			CvTeam& kLoopTeam = GET_TEAM(kLoopPlayer.getTeam());
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); NULL != pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (AI_plotValid(pLoopCity->plot()))
				{
					if (canSpreadCorporation(pLoopCity->plot(), eCorporation))
					{
						if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
						{
							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD_CORPORATION, getGroup()) == 0)
							{
								int iPathTurns;
								if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
								{
									int iValue = (10 + pLoopCity->getPopulation() * 2);

									if (pLoopCity->getOwnerINLINE() == getOwnerINLINE())
									{
										iValue *= 4;
									}
									else if (kLoopTeam.isVassal(getTeam()))
									{
										iValue *= 3;
									}
									else if (kTeam.isVassal(kLoopTeam.getID()))
									{
										if (iLoopPlayerCorpCount == 0)
										{
											iValue *= 10;
										}
										else
										{
											iValue *= 3;
											iValue /= 2;
										}
									}
									else if (pLoopCity->getTeam() == getTeam())
									{
										iValue *= 2;
									}

									if (iLoopPlayerCorpCount == 0)
									{
										//Generally prefer to heavily target one player
										iValue /= 2;
									}

									bool bForceMove = false;
									if (isHuman())
									{
										//If human, prefer to spread to the player where automated from.
										if (plot()->getOwnerINLINE() == pLoopCity->getOwnerINLINE())
										{
											iValue *= 10;
											if (pLoopCity->isRevealed(getTeam(), false))
											{
												bForceMove = true;
											}
										}
									}

									FAssert(iPathTurns > 0);

									iValue *= 1000;

									iValue /= (iPathTurns + 1);

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = bForceMove ? pLoopCity->plot() : getPathEndTurnPlot();
										pBestSpreadPlot = pLoopCity->plot();
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestSpreadPlot != NULL))
	{
		if (atPlot(pBestSpreadPlot))
		{
			if (canSpreadCorporation(pBestSpreadPlot, eCorporation))
			{
				getGroup()->pushMission(MISSION_SPREAD_CORPORATION, eCorporation);
			}
			else
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_SPREAD_CORPORATION, pBestSpreadPlot);
			}
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_SPREAD_CORPORATION, pBestSpreadPlot);
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_spreadReligionAirlift()
{
	PROFILE_FUNC();

	CvPlot* pBestPlot;
	ReligionTypes eReligion;
	int iValue;
	int iBestValue;
	int iI;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	//bool bCultureVictory = GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_CULTURE2);
	eReligion = NO_RELIGION;

	if (eReligion == NO_RELIGION)
	{
		if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
		{
			if (m_pUnitInfo->getReligionSpreads(GET_PLAYER(getOwnerINLINE()).getStateReligion()) > 0)
			{
				eReligion = GET_PLAYER(getOwnerINLINE()).getStateReligion();
			}
		}
	}

	if (eReligion == NO_RELIGION)
	{
		for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
		{
			//if (bCultureVictory || GET_TEAM(getTeam()).hasHolyCity((ReligionTypes)iI))
			{
				if (m_pUnitInfo->getReligionSpreads((ReligionTypes)iI) > 0)
				{
					eReligion = ((ReligionTypes)iI);
					break;
				}
			}
		}
	}

	if (eReligion == NO_RELIGION)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kLoopPlayer.isAlive() && (getTeam() == kLoopPlayer.getTeam()))
		{
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); NULL != pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
				{
					if (canSpread(pLoopCity->plot(), eReligion))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD, getGroup()) == 0)
						{
							iValue = (7 + (pLoopCity->getPopulation() * 4));
							
							int iCityReligionCount = pLoopCity->getReligionCount();
							int iReligionCountFactor = iCityReligionCount;

							// count cities with no religion the same as cities with 2 religions
							// prefer a city with exactly 1 religion already
							if (iCityReligionCount == 0)
							{
								iReligionCountFactor = 2;
							}
							else if (iCityReligionCount == 1)
							{
								iValue *= 2;
							}
							
							iValue /= iReligionCountFactor;
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_SPREAD, pBestPlot);
		return true;
	}

	return false;	
}

bool CvUnitAI::AI_spreadCorporationAirlift()
{
	PROFILE_FUNC();
	
	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}
	
	CorporationTypes eCorporation = NO_CORPORATION;	

	for (int iI = 0; iI < GC.getNumCorporationInfos(); ++iI)
	{
		if (m_pUnitInfo->getCorporationSpreads((CorporationTypes)iI) > 0)
		{
			eCorporation = ((CorporationTypes)iI);
			break;
		}
	}

	if (NO_CORPORATION == eCorporation)
	{
		return false;
	}

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kLoopPlayer.isAlive() && (getTeam() == kLoopPlayer.getTeam()))
		{
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); NULL != pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
				{
					if (canSpreadCorporation(pLoopCity->plot(), eCorporation))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD_CORPORATION, getGroup()) == 0)
						{
							int iValue = (pLoopCity->getPopulation() * 4);

							if (pLoopCity->getOwnerINLINE() == getOwnerINLINE())
							{
								iValue *= 4;
							}
							else
							{
								iValue *= 3;
							}
							
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_SPREAD, pBestPlot);
		return true;
	}

	return false;	
}
	
// Returns true if a mission was pushed...
bool CvUnitAI::AI_discover(bool bThisTurnOnly, bool bFirstResearchOnly)
{
	TechTypes eDiscoverTech;
	bool bIsFirstTech;
	int iPercentWasted = 0;

	if (canDiscover(plot()))
	{
		eDiscoverTech = getDiscoveryTech();
		bIsFirstTech = (GET_PLAYER(getOwnerINLINE()).AI_isFirstTech(eDiscoverTech));

        if (bFirstResearchOnly && !bIsFirstTech)
        {
            return false;
        }

		iPercentWasted = (100 - ((getDiscoverResearch(eDiscoverTech) * 100) / getDiscoverResearch(NO_TECH)));
		FAssert(((iPercentWasted >= 0) && (iPercentWasted <= 100)));


        if (getDiscoverResearch(eDiscoverTech) >= GET_TEAM(getTeam()).getResearchLeft(eDiscoverTech))
        {
            if ((iPercentWasted < 51) && bFirstResearchOnly && bIsFirstTech)
            {
                getGroup()->pushMission(MISSION_DISCOVER);
                return true;
            }

            if (iPercentWasted < (bIsFirstTech ? 31 : 11))
            {
                //I need a good way to assess if the tech is actually valuable...
                //but don't have one.
                getGroup()->pushMission(MISSION_DISCOVER);
                return true;
            }
        }
        else if (bThisTurnOnly)
        {
            return false;
        }

        if (iPercentWasted <= 11)
        {
            if (GET_PLAYER(getOwnerINLINE()).getCurrentResearch() == eDiscoverTech)
            {
                getGroup()->pushMission(MISSION_DISCOVER);
                return true;
            }
        }
    }
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_lead(std::vector<UnitAITypes>& aeUnitAITypes)
{
	PROFILE_FUNC();

	FAssertMsg(!isHuman(), "isHuman did not return false as expected");
	FAssertMsg(AI_getUnitAIType() != NO_UNITAI, "AI_getUnitAIType() is not expected to be equal with NO_UNITAI");
	FAssert(NO_PLAYER != getOwnerINLINE());

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	bool bNeedLeader = false;
	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		CvTeamAI& kLoopTeam = GET_TEAM((TeamTypes)iI);
		if (isEnemy((TeamTypes)iI))
		{
			if (kLoopTeam.countNumUnitsByArea(area()) > 0)
			{
				bNeedLeader = true;
				break;
			}
		}
	}

	CvUnit* pBestUnit = NULL;
	CvPlot* pBestPlot = NULL;

	// AI may use Warlords to create super-medic units
	CvUnit* pBestStrUnit = NULL;
	CvPlot* pBestStrPlot = NULL;

	CvUnit* pBestHealUnit = NULL;
	CvPlot* pBestHealPlot = NULL;

	if (bNeedLeader)
	{
		int iBestStrength = 0;
		int iBestHealing = 0;
		int iLoop;
		for (CvUnit* pLoopUnit = kOwner.firstUnit(&iLoop); pLoopUnit; pLoopUnit = kOwner.nextUnit(&iLoop))
		{
			for (uint iI = 0; iI < aeUnitAITypes.size(); iI++)
			{
				if (pLoopUnit->AI_getUnitAIType() == aeUnitAITypes[iI] || NO_UNITAI == aeUnitAITypes[iI])
				{
					if (canLead(pLoopUnit->plot(), pLoopUnit->getID()))
					{
						if (AI_plotValid(pLoopUnit->plot()))
						{
							if (!(pLoopUnit->plot()->isVisibleEnemyUnit(this)))
							{
								if (generatePath(pLoopUnit->plot(), 0, true))
								{
									// pick the unit with the highest current strength
									int iCombatStrength = pLoopUnit->currCombatStr(NULL, NULL);
									if (iCombatStrength > iBestStrength)
									{
										iBestStrength = iCombatStrength;
										pBestStrUnit = pLoopUnit;
										pBestStrPlot = getPathEndTurnPlot();
									}
									
									// or the unit with the best healing ability
									int iHealing = pLoopUnit->getSameTileHeal() + pLoopUnit->getAdjacentTileHeal();
									if (iHealing > iBestHealing)
									{
										iBestHealing = iHealing;
										pBestHealUnit = pLoopUnit;
										pBestHealPlot = getPathEndTurnPlot();
									}
									
									if (GC.getGame().getSorenRandNum(3, "AI Warlord mash unit") != 0)
									{
										pBestPlot = pBestStrPlot;
										pBestUnit = pBestStrUnit;
									}
									else
									{
										pBestPlot = pBestHealPlot;
										pBestUnit = pBestHealUnit;
									}
								}
							}
						}
					}
					break;
				}
			}
		}
	}

	if (pBestPlot)
	{
		if (atPlot(pBestPlot) && pBestUnit)
		{
			getGroup()->pushMission(MISSION_LEAD, pBestUnit->getID());
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}

// Returns true if a mission was pushed... 
// iMaxCounts = 1 would mean join a city if there's no existing joined GP of that type.
bool CvUnitAI::AI_join(int iMaxCount)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	SpecialistTypes eBestSpecialist;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;
	int iCount;

	iBestValue = 0;
	pBestPlot = NULL;
	eBestSpecialist = NO_SPECIALIST;
	iCount = 0;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
			{
				if (generatePath(pLoopCity->plot(), 0, true))
				{
					for (iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
					{
						bool bDoesJoin = false;
						SpecialistTypes eSpecialist = (SpecialistTypes)iI;
						if (m_pUnitInfo->getGreatPeoples(eSpecialist))
						{
							bDoesJoin = true;
						}
						if (bDoesJoin)
						{
							iCount += pLoopCity->getSpecialistCount(eSpecialist);
							if (iCount >= iMaxCount)
							{
								return false;
							}
						}
						
						if (canJoin(pLoopCity->plot(), ((SpecialistTypes)iI)))
						{
							if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopCity->plot(), 2) == 0)
							{
								iValue = pLoopCity->AI_specialistValue(((SpecialistTypes)iI), pLoopCity->AI_avoidGrowth(), false);
								// WWII in the Pacific+ (Tigranes, build 29): Great Generals spread out (Japan had settled 6 in Tokyo by
								// 1946): a city is worth more the more it produces (+2% per hammer, up to +100%) and half, a third...
								// as much for each general already settled there. A nudge: the AI still picks the best city by value.
								if (m_pUnitInfo->getLeaderPromotion() != NO_PROMOTION && !isHuman())
								{
									iValue = (iValue * (100 + 2 * std::min(50, pLoopCity->getYieldRate(YIELD_PRODUCTION)))) / 100;
									iValue /= (1 + pLoopCity->getSpecialistCount((SpecialistTypes)iI) + pLoopCity->getFreeSpecialistCount((SpecialistTypes)iI));
								}
								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									eBestSpecialist = ((SpecialistTypes)iI);
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (eBestSpecialist != NO_SPECIALIST))
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_JOIN, eBestSpecialist);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}

// Returns true if a mission was pushed... 
// iMaxCount = 1 would mean construct only if there are no existing buildings 
//   constructed by this GP type.
bool CvUnitAI::AI_construct(int iMaxCount, int iMaxSingleBuildingCount, int iThreshold)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestConstructPlot;
	BuildingTypes eBestBuilding;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;
	int iCount;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestConstructPlot = NULL;
	eBestBuilding = NO_BUILDING;
	iCount = 0;
	
	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()) && pLoopCity->area() == area())
		{
			if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_CONSTRUCT, getGroup()) == 0)
				{
					if (generatePath(pLoopCity->plot(), 0, true))
					{
						for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
						{
							BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI);

							if (NO_BUILDING != eBuilding)
						{
							bool bDoesBuild = false;
							if ((m_pUnitInfo->getForceBuildings(eBuilding))
								|| (m_pUnitInfo->getBuildings(eBuilding)))
							{
								bDoesBuild = true;
							}
							
							if (bDoesBuild && (pLoopCity->getNumBuilding(eBuilding) > 0))
							{
								iCount++;
								if (iCount >= iMaxCount)
								{
									return false;
								}
							}
							
							if (bDoesBuild && GET_PLAYER(getOwnerINLINE()).getBuildingClassCount((BuildingClassTypes)GC.getBuildingInfo(eBuilding).getBuildingClassType()) < iMaxSingleBuildingCount)
							{
								if (canConstruct(pLoopCity->plot(), eBuilding))
								{
									iValue = pLoopCity->AI_buildingValue(eBuilding);

									if ((iValue > iThreshold) && (iValue > iBestValue))
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestConstructPlot = pLoopCity->plot();
											eBestBuilding = eBuilding;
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

	if ((pBestPlot != NULL) && (pBestConstructPlot != NULL) && (eBestBuilding != NO_BUILDING))
	{
		if (atPlot(pBestConstructPlot))
		{
			getGroup()->pushMission(MISSION_CONSTRUCT, eBestBuilding);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_CONSTRUCT, pBestConstructPlot);
			return true;
		}
	}

	return false;
}


// WWII in the Pacific+ (Tigranes, build 29): an AI POW builds a Detention Camp (and is used up) in the nearest city of
// its own, at most 8 turns away, that is in resistance or has 4 or more forest/jungle tiles. One POW per city.
// Returns true if a mission was pushed...
// WWII in the Pacific+ (Tigranes, build 29, his words: "teach AI that ALL cities on the map are targets. some
// cities sit empty and never captured"). The stock AI only sends attackers to the cities its area plan picks, and
// most unit roles (city defense, reserve, counter, explore) never look at an enemy city next door. Now any AI land
// unit that can capture (not barbarian, not defensive-only, not in a boat) looks for a visible enemy city with no
// visible defender within 6 tiles on its own landmass, reachable in 3 turns, and goes to take it, unless it is the
// last defender of its own city. Cost: a look at the 13x13 tiles around each such unit, a path only to cities.
// WWII in the Pacific+ (Tigranes, build 37): when an enemy takes a city, only planes on air patrol escape; parked planes are
// destroyed (CvPlayer::doWW2PlaneFromCapturedCity). So a computer fighter that can patrol goes on patrol in its city when
// enemy troops stand next to the city and it has no more defenders than there are such enemies. Other planes keep their
// orders (bombers strike the attackers). Cost: one danger count of the 9 tiles around the city per fighter in a city.
bool CvUnitAI::AI_ww2PatrolFallingCity()
{
	if (isHuman() || getDomainType() != DOMAIN_AIR || isCargo() || !plot()->isCity() || !canAirPatrol(plot()))
	{
		return false;
	}
	if (getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
	{
		return false;
	}
	int iDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 1, false);
	if (iDanger <= 0 || plot()->getNumDefenders(getOwnerINLINE()) > iDanger)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_AIRPATROL);
	return (getGroup()->getActivityType() == ACTIVITY_INTERCEPT); // else the usual orders follow
}

// WWII in the Pacific+ (Tigranes, build 37; Tigran, 2 Jan 2027: "Teach AI to walk Artillery and Infantry together. I see a
// lot of large artillery stacks unprotected. If they venture out of the city -- At least one division with every artillery
// in stack. Encourage to keep a medic in stacks more than 10, and an occasional Garrison or anti tank.")
// A gun is a land unit that can bombard (Artillery, Self-Propelled Artillery, Flying Thunder); an escort is any other land
// unit that can defend its tile (infantry, marines, tanks, Garrisons, anti-tank troops), helicopters aside.
static bool isWW2FieldGun(const CvUnit* pUnit)
{
	return pUnit->getDomainType() == DOMAIN_LAND && pUnit->canFight() && pUnit->getUnitInfo().getBombardRate() > 0;
}

static bool isWW2GunEscort(const CvUnit* pUnit)
{
	return pUnit->getDomainType() == DOMAIN_LAND && pUnit->canDefend() && !isWW2FieldGun(pUnit) && !isWW2Helicopter(pUnit->getUnitType());
}

// guns and escorts in one group
static void countWW2GunsAndEscorts(const CvSelectionGroup* pGroup, int& iGuns, int& iEscorts)
{
	iGuns = 0;
	iEscorts = 0;
	CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pGroup->nextUnitNode(pNode);
		if (pLoopUnit == NULL)
		{
			continue;
		}
		if (isWW2FieldGun(pLoopUnit))
		{
			iGuns++;
		}
		else if (isWW2GunEscort(pLoopUnit))
		{
			iEscorts++;
		}
	}
}

// A computer group with guns, in a city or Fort that is not an enemy's:
// - has fewer escorts than WW2_AI_GUN_ESCORTS (1) per gun: the guns beyond that leave the group and stay behind, so what
//   marches out has at least one division with every gun;
// - is made of guns only: they join a stack of attack troops here that has an escort to spare for each of them, or board
//   a transport waiting here, or fly (airlift); else they fire from where they are (ranged bombard, attacks on the next
//   tile, which guns never follow up) and wait. With WW2_AI_GUN_SAFE_RANGE above 0 they may still walk alone while no enemy
//   is within that many tiles of the city (0, the default: never).
// Guns alone in the field with no escort on their tile and an enemy within 2 tiles go back to a city within 3 turns.
// Computer players only. Cost: a count over the group each update; a pass over the units on the tile only for guns with
// no escort; no map-wide search. No loop: guns that left a group join only a stack with room for them, a stack whose
// head has not moved yet, and the count is redone each time.
int CvUnitAI::AI_ww2GunEscort()
{
	if (isHuman() || getDomainType() != DOMAIN_LAND || isCargo() || plot()->isWater())
	{
		return 0;
	}
	int iPerGun = GC.getDefineINT("WW2_AI_GUN_ESCORTS");
	if (iPerGun < 0)
	{
		return 0;
	}
	iPerGun = std::max(1, iPerGun);

	CvSelectionGroup* pGroup = getGroup();
	bool bBase = plot()->isCity(true, getTeam()) && (plot()->getTeam() == NO_TEAM || !isEnemy(plot()->getTeam(), plot()));
	if (bBase)
	{
		AI_ww2StackHelpers();
	}

	int iGuns = 0;
	int iEscorts = 0;
	countWW2GunsAndEscorts(pGroup, iGuns, iEscorts);
	if (iGuns == 0 || iEscorts >= iGuns * iPerGun)
	{
		return 0;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	if (!bBase)
	{
		// in the field: nobody of ours stands before the guns on this tile
		if (iEscorts == 0 && kOwner.AI_getPlotDanger(plot(), 2, false) > 0)
		{
			CLLNode<IDInfo>* pNode = plot()->headUnitNode();
			while (pNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = plot()->nextUnitNode(pNode);
				if (pLoopUnit != NULL && pLoopUnit->getTeam() == getTeam() && isWW2GunEscort(pLoopUnit))
				{
					return 0;
				}
			}
			if (AI_retreatToCity(false, false, 3))
			{
				return 1;
			}
		}
		return 0;
	}

	if (iEscorts > 0)
	{
		// the guns beyond one per escort stay behind; this unit leads the group, so it goes last
		int iSurplus = iGuns - (iEscorts / iPerGun);
		std::vector<CvUnit*> aSurplus;
		CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
		while (pNode != NULL && (int)aSurplus.size() < iSurplus)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pGroup->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit != this && isWW2FieldGun(pLoopUnit))
			{
				aSurplus.push_back(pLoopUnit);
			}
		}
		if ((int)aSurplus.size() < iSurplus && isWW2FieldGun(this))
		{
			aSurplus.push_back(this);
		}
		for (uint iI = 0; iI < aSurplus.size(); iI++)
		{
			aSurplus[iI]->joinGroup(NULL);
		}
		return aSurplus.empty() ? 0 : 2;
	}

	// guns only
	int iSafeRange = GC.getDefineINT("WW2_AI_GUN_SAFE_RANGE");
	if (iSafeRange > 0 && kOwner.AI_getPlotDanger(plot(), iSafeRange, false) == 0)
	{
		return 0;
	}

	// 1) a stack of attack troops here, whose head has not moved yet, with an escort to spare for each gun
	CvSelectionGroup* pBestGroup = NULL;
	int iBestSpare = 0;
	std::vector<int> aiSeen;
	CLLNode<IDInfo>* pPlotNode = plot()->headUnitNode();
	while (pPlotNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pPlotNode->m_data);
		pPlotNode = plot()->nextUnitNode(pPlotNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getGroup() == pGroup || !pLoopUnit->isGroupHead()
			|| pLoopUnit->isCargo() || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->hasMoved() || !pLoopUnit->canMove())
		{
			continue;
		}
		UnitAITypes eAI = pLoopUnit->AI_getUnitAIType();
		if (eAI != UNITAI_ATTACK && eAI != UNITAI_ATTACK_CITY && eAI != UNITAI_COUNTER)
		{
			continue;
		}
		int iGroupID = pLoopUnit->getGroupID();
		if (std::find(aiSeen.begin(), aiSeen.end(), iGroupID) != aiSeen.end())
		{
			continue;
		}
		aiSeen.push_back(iGroupID);
		int iTheirGuns = 0;
		int iTheirEscorts = 0;
		countWW2GunsAndEscorts(pLoopUnit->getGroup(), iTheirGuns, iTheirEscorts);
		int iSpare = iTheirEscorts - iTheirGuns * iPerGun;
		if (iSpare >= iGuns * iPerGun && iSpare > iBestSpare)
		{
			iBestSpare = iSpare;
			pBestGroup = pLoopUnit->getGroup();
		}
	}
	if (pBestGroup != NULL)
	{
		std::vector<CvUnit*> aGuns;
		CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pGroup->nextUnitNode(pNode);
			if (pLoopUnit != NULL)
			{
				aGuns.push_back(pLoopUnit);
			}
		}
		for (uint iI = 0; iI < aGuns.size(); iI++)
		{
			aGuns[iI]->joinGroup(pBestGroup);
		}
		return 2;
	}

	// 2) a transport waiting here, or a flight
	if (AI_ww2BoardWaitingTransport() || AI_ww2Airlift())
	{
		return 1;
	}

	// 3) fire from the city; guns never follow up an attack
	if (AI_getUnitAIType() == UNITAI_COLLATERAL)
	{
		if (AI_RbombardUnit(std::max(1, getDCMBombRange()), 40, 3, 0, 100) || AI_cityAttack(1, 35) || AI_anyAttack(1, 45, 3)
			|| AI_RbombardPlot(std::max(1, getDCMBombRange()), 20))
		{
			return 1;
		}
	}

	// 4) wait for troops
	pGroup->pushMission(MISSION_SKIP);
	return 1;
}

// A computer stack of more than WW2_AI_STACK_MEDIC_SIZE (10) units led by attack troops, in a city or Fort: once a turn,
// if nobody in it heals the others, it takes one unit with a Medic promotion from the tile; if it has neither a Garrison
// ('41 or '44) nor anti-tank troops, then with WW2_AI_STACK_HELPER_CHANCE (33) percent it takes one of them. Only units
// that can move and have not moved, alone in their group, never the last WW2_AI_STACK_HELPER_KEEP (2) other defenders of
// the tile, never from SYDNEY's garrison or Nationalist China's capital while they must hold. -1 turns a part off.
// Cost: at most two passes over the units on the tile, once a turn per big stack.
void CvUnitAI::AI_ww2StackHelpers()
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2StackHelpTurn == iTurn)
	{
		return;
	}
	int iSize = GC.getDefineINT("WW2_AI_STACK_MEDIC_SIZE");
	if (iSize < 0)
	{
		return;
	}
	if (iSize == 0)
	{
		iSize = 10;
	}
	CvSelectionGroup* pGroup = getGroup();
	if (pGroup->getNumUnits() <= iSize)
	{
		return;
	}
	UnitAITypes eLeadAI = AI_getUnitAIType();
	if (eLeadAI != UNITAI_ATTACK && eLeadAI != UNITAI_ATTACK_CITY && eLeadAI != UNITAI_COUNTER)
	{
		return;
	}
	m_iWW2StackHelpTurn = iTurn;

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pCity = plot()->getPlotCity();
	if (pCity != NULL && (pCity == kOwner.AI_ww2HomeFortress() || pCity == kOwner.AI_ww2KMTCapital()))
	{
		return;
	}
	static int s_iGarrison = -2, s_iGarrison44 = -2, s_iAntiTank = -2;
	if (s_iGarrison == -2)
	{
		s_iGarrison = GC.getInfoTypeForString("UNITCLASS_MACHINE_GUN", true);
		s_iGarrison44 = GC.getInfoTypeForString("UNITCLASS_MACHINE_GUN_44", true);
		s_iAntiTank = GC.getInfoTypeForString("UNITCLASS_AT_INFANTRY", true);
	}

	bool bMedic = false;
	bool bHelper = false;
	CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pGroup->nextUnitNode(pNode);
		if (pLoopUnit == NULL)
		{
			continue;
		}
		if (pLoopUnit->getSameTileHeal() > 0 || pLoopUnit->getAdjacentTileHeal() > 0)
		{
			bMedic = true;
		}
		int iClass = (int)pLoopUnit->getUnitClassType();
		if (iClass >= 0 && (iClass == s_iGarrison || iClass == s_iGarrison44 || iClass == s_iAntiTank))
		{
			bHelper = true;
		}
	}
	bool bWantHelper = false;
	if (!bHelper)
	{
		int iChance = GC.getDefineINT("WW2_AI_STACK_HELPER_CHANCE");
		if (iChance == 0)
		{
			iChance = 33;
		}
		bWantHelper = (iChance > 0 && GC.getGameINLINE().getSorenRandNum(100, "WW2 stack helper") < iChance);
	}
	if (bMedic && !bWantHelper)
	{
		return;
	}
	int iKeep = GC.getDefineINT("WW2_AI_STACK_HELPER_KEEP");
	if (iKeep <= 0)
	{
		iKeep = 2;
	}

	for (int iPass = 0; iPass < 2; iPass++)
	{
		if ((iPass == 0 && bMedic) || (iPass == 1 && !bWantHelper))
		{
			continue;
		}
		int iOtherDefenders = 0;
		CvUnit* pPick = NULL;
		pNode = plot()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = plot()->nextUnitNode(pNode);
			if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getGroup() == pGroup || pLoopUnit->isCargo()
				|| pLoopUnit->getDomainType() != DOMAIN_LAND)
			{
				continue;
			}
			if (pLoopUnit->canDefend())
			{
				iOtherDefenders++;
			}
			if (pPick != NULL || pLoopUnit->getGroup()->getNumUnits() != 1 || pLoopUnit->maxMoves() <= 0 || pLoopUnit->getImmobileTimer() > 0
				|| pLoopUnit->hasMoved() || !pLoopUnit->canMove() || isWW2Helicopter(pLoopUnit->getUnitType()))
			{
				continue;
			}
			if (iPass == 0)
			{
				if (pLoopUnit->getSameTileHeal() > 0 && pLoopUnit->canDefend())
				{
					pPick = pLoopUnit;
				}
			}
			else
			{
				int iClass = (int)pLoopUnit->getUnitClassType();
				if (iClass >= 0 && (iClass == s_iGarrison || iClass == s_iGarrison44 || iClass == s_iAntiTank))
				{
					pPick = pLoopUnit;
				}
			}
		}
		if (pPick != NULL && iOtherDefenders - 1 >= iKeep)
		{
			pPick->joinGroup(pGroup);
		}
	}
}

bool CvUnitAI::AI_ww2GrabEmptyCity()
{
	if (isHuman() || isBarbarian() || getDomainType() != DOMAIN_LAND || isCargo() || !canMove() || !canAttack() || isOnlyDefensive())
	{
		return false;
	}
	if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() && plot()->getNumDefenders(getOwnerINLINE()) <= 1)
	{
		return false;
	}
	CvPlot* pBest = NULL;
	int iBestTurns = MAX_INT;
	for (int iDX = -6; iDX <= 6; iDX++)
	{
		for (int iDY = -6; iDY <= 6; iDY++)
		{
			CvPlot* pLoop = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoop == NULL || !pLoop->isCity() || pLoop->area() != area() || !pLoop->isVisible(getTeam(), false))
			{
				continue;
			}
			if (!isEnemy(pLoop->getTeam(), pLoop) || pLoop->getNumVisibleEnemyDefenders(this) > 0)
			{
				continue;
			}
			int iTurns;
			if (generatePath(pLoop, 0, true, &iTurns) && iTurns <= 3 && iTurns < iBestTurns)
			{
				iBestTurns = iTurns;
				pBest = pLoop;
			}
		}
	}
	if (pBest == NULL)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pBest->getX_INLINE(), pBest->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pBest);
	return true;
}

bool CvUnitAI::AI_ww2PowBarracks()
{
	BuildingTypes eBarracks = CvCity::getWW2PowBarracksType();
	if (isHuman() || eBarracks == NO_BUILDING || !m_pUnitInfo->getBuildings(eBarracks))
	{
		return false;
	}

	CvPlot* pBestPlot = NULL;
	CvPlot* pBestCityPlot = NULL;
	int iBestTurns = MAX_INT;
	int iLoop;

	for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity->area() != area() || !canConstruct(pLoopCity->plot(), eBarracks))
		{
			continue;
		}

		if (!pLoopCity->isOccupation())
		{
			int iWoods = 0;
			for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
			{
				CvPlot* pLoopPlot = pLoopCity->getCityIndexPlot(iI);
				if (pLoopPlot != NULL && pLoopPlot->getOwnerINLINE() == getOwnerINLINE() && pLoopPlot->isWW2ForestOrJungle())
				{
					iWoods++;
				}
			}
			// build 36: each corporation working here gains one more resource from the camp, worth about one such tile
			for (int iCorp = 0; iCorp < GC.getNumCorporationInfos(); iCorp++)
			{
				if (pLoopCity->isHasCorporation((CorporationTypes)iCorp) && GET_PLAYER(getOwnerINLINE()).isActiveCorporation((CorporationTypes)iCorp))
				{
					iWoods++;
				}
			}
			if (iWoods < 4)
			{
				continue;
			}
		}

		if (pLoopCity->plot()->isVisibleEnemyUnit(this))
		{
			continue;
		}

		if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_CONSTRUCT, getGroup()) > 0)
		{
			continue;
		}

		int iPathTurns;
		if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns) && iPathTurns <= 8 && iPathTurns < iBestTurns)
		{
			iBestTurns = iPathTurns;
			pBestPlot = getPathEndTurnPlot();
			pBestCityPlot = pLoopCity->plot();
		}
	}

	if (pBestCityPlot == NULL)
	{
		return false;
	}

	if (atPlot(pBestCityPlot))
	{
		getGroup()->pushMission(MISSION_CONSTRUCT, eBarracks);
	}
	else
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_CONSTRUCT, pBestCityPlot);
	}
	return true;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_switchHurry()
{
	CvCity* pCity;
	BuildingTypes eBestBuilding;
	int iValue;
	int iBestValue;
	int iI;

	pCity = plot()->getPlotCity();

	if ((pCity == NULL) || (pCity->getOwnerINLINE() != getOwnerINLINE()))
	{
		return false;
	}

	iBestValue = 0;
	eBestBuilding = NO_BUILDING;

	for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
	{
		if (isWorldWonderClass((BuildingClassTypes)iI))
		{
			BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI);

			if (NO_BUILDING != eBuilding)
		{
				if (pCity->canConstruct(eBuilding))
			{
					if (pCity->getBuildingProduction(eBuilding) == 0)
				{
						if (getMaxHurryProduction(pCity) >= pCity->getProductionNeeded(eBuilding))
					{
							iValue = pCity->AI_buildingValue(eBuilding);

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
								eBestBuilding = eBuilding;
							}
						}
					}
				}
			}
		}
	}

	if (eBestBuilding != NO_BUILDING)
	{
		pCity->pushOrder(ORDER_CONSTRUCT, eBestBuilding, -1, false, false, false);

		if (pCity->getProductionBuilding() == eBestBuilding)
		{
			if (canHurry(plot()))
			{
				getGroup()->pushMission(MISSION_HURRY);
				return true;
			}
		}

		FAssert(false);
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_hurry()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestHurryPlot;
	bool bHurry;
	int iTurnsLeft;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestHurryPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (canHurry(pLoopCity->plot()))
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_HURRY, getGroup()) == 0)
					{
						if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
						{
							bHurry = false;

							if (pLoopCity->isProductionBuilding())
							{
								if (isWorldWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pLoopCity->getProductionBuilding()).getBuildingClassType())))
								{
									bHurry = true;
								}
							}

							if (bHurry)
							{
								iTurnsLeft = pLoopCity->getProductionTurnsLeft();

								iTurnsLeft -= iPathTurns;

								if (iTurnsLeft > 8)
								{
									iValue = iTurnsLeft;

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestHurryPlot = pLoopCity->plot();
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestHurryPlot != NULL))
	{
		if (atPlot(pBestHurryPlot))
		{
			getGroup()->pushMission(MISSION_HURRY);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_HURRY, pBestHurryPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_greatWork()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestGreatWorkPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGreatWorkPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (canGreatWork(pLoopCity->plot()))
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GREAT_WORK, getGroup()) == 0)
					{
						if (generatePath(pLoopCity->plot(), 0, true))
						{
							iValue = pLoopCity->AI_calculateCulturePressure(true);
							iValue -= ((100 * pLoopCity->getCulture(pLoopCity->getOwnerINLINE())) / std::max(1, getGreatWorkCulture(pLoopCity->plot())));
							if (iValue > 0)
							{
								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestGreatWorkPlot = pLoopCity->plot();
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestGreatWorkPlot != NULL))
	{
		if (atPlot(pBestGreatWorkPlot))
		{
			getGroup()->pushMission(MISSION_GREAT_WORK);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GREAT_WORK, pBestGreatWorkPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_offensiveAirlift()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pTargetCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	if (area()->getTargetCity(getOwnerINLINE()) != NULL)
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity->area() != pCity->area())
		{
			if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
			{
				pTargetCity = pLoopCity->area()->getTargetCity(getOwnerINLINE());

				if (pTargetCity != NULL)
				{
					AreaAITypes eAreaAIType = pTargetCity->area()->getAreaAIType(getTeam());
					if (((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING))
						|| pTargetCity->AI_isDanger())
					{
						iValue = 10000;

						iValue *= (GET_PLAYER(getOwnerINLINE()).AI_militaryWeight(pLoopCity->area()) + 10);
						iValue /= (GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(pLoopCity->area(), AI_getUnitAIType()) + 10);

						iValue += std::max(1, ((GC.getMapINLINE().maxStepDistance() * 2) - GC.getMapINLINE().calculatePathDistance(pLoopCity->plot(), pTargetCity->plot())));
						
						if (AI_getUnitAIType() == UNITAI_PARADROP)
						{
							CvCity* pNearestEnemyCity = GC.getMapINLINE().findCity(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), NO_PLAYER, NO_TEAM, false, false, getTeam());

							if (pNearestEnemyCity != NULL)
							{
								int iDistance = plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pNearestEnemyCity->getX_INLINE(), pNearestEnemyCity->getY_INLINE());
								if (iDistance <= getDropRange())
								{
									iValue *= 5;
								}
							}
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopCity->plot();
							FAssert(pLoopCity != pCity);
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_paradrop(int iRange)
{
	PROFILE_FUNC();

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}
	int iParatrooperCount = plot()->plotCount(PUF_isUnitAIType, UNITAI_PARADROP, -1, getOwnerINLINE());
	FAssert(iParatrooperCount > 0);

	CvPlot* pPlot = plot();

	if (!canParadrop(pPlot))
	{
		return false;
	}

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	int iSearchRange = AI_searchRange(iRange);

	for (int iDX = -iSearchRange; iDX <= iSearchRange; ++iDX)
	{
		for (int iDY = -iSearchRange; iDY <= iSearchRange; ++iDY)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (isPotentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
				{
					if (canParadropAt(pPlot, pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						int iValue = 0;

						PlayerTypes eTargetPlayer = pLoopPlot->getOwnerINLINE();
						FAssert(NO_PLAYER != eTargetPlayer);

						if (NO_BONUS != pLoopPlot->getBonusType())
						{
							iValue += GET_PLAYER(eTargetPlayer).AI_bonusVal(pLoopPlot->getBonusType()) - 10;
						}

						for (int i = -1; i <= 1; ++i)
						{
							for (int j = -1; j <= 1; ++j)
							{
								CvPlot* pAdjacentPlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), i, j);
								if (NULL != pAdjacentPlot)
								{
									CvCity* pAdjacentCity = pAdjacentPlot->getPlotCity();

									if (NULL != pAdjacentCity)
									{
										if (pAdjacentCity->getOwnerINLINE() == eTargetPlayer)
										{
											int iAttackerCount = GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pAdjacentPlot, true);
											int iDefenderCount = pAdjacentPlot->getNumVisibleEnemyDefenders(this);
											iValue += 20 * (AI_attackOdds(pAdjacentPlot, true) - ((50 * iDefenderCount) / (iParatrooperCount + iAttackerCount)));
										}
									}
								}
							}
						}

						// WWII in the Pacific+ (Tigranes, build 27): an enemy Fort that is empty or holds only planes is a
						// prize: the drop takes it (and destroys or captures the planes). Worth more if, once held, it
						// brings an enemy city within the paratroopers' next drop. Cost: a square of drop range around
						// each such Fort, only for Forts in reach; Forts are few.
						if (!pLoopPlot->isCity() && pLoopPlot->getImprovementType() != NO_IMPROVEMENT
							&& pLoopPlot->getImprovementType() == getWW2FortImprovement() && !pLoopPlot->isVisibleEnemyDefender(this))
						{
							int iFortValue = GC.getDefineINT("WW2_AI_PARADROP_FORT_VALUE");
							if (iFortValue <= 0)
							{
								iFortValue = 200;
							}
							iFortValue += 50 * pLoopPlot->plotCount(PUF_isEnemy, getOwnerINLINE(), isAlwaysHostile(pLoopPlot), NO_PLAYER, NO_TEAM, PUF_isVisible, getOwnerINLINE());
							int iDrop = getDropRange();
							bool bNewCity = false;
							for (int iFX = -iDrop; iFX <= iDrop && !bNewCity; iFX++)
							{
								for (int iFY = -iDrop; iFY <= iDrop && !bNewCity; iFY++)
								{
									CvPlot* pCityPlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iFX, iFY);
									CvCity* pFortCity = (pCityPlot != NULL) ? pCityPlot->getPlotCity() : NULL;
									if (pFortCity != NULL && pCityPlot->isRevealed(getTeam(), false) && GET_TEAM(getTeam()).isAtWar(pFortCity->getTeam())
										&& plotDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE()) > iDrop)
									{
										bNewCity = true;
									}
								}
							}
							if (bNewCity)
							{
								iFortValue *= 2;
							}
							iValue += iFortValue;
						}

						if (iValue > 0)
						{
							iValue += pLoopPlot->defenseModifier(getTeam(), ignoreBuildingDefense());

							CvUnit* pInterceptor = bestInterceptor(pLoopPlot);
							if (NULL != pInterceptor)
							{
								int iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

								iInterceptProb *= std::max(0, (100 - evasionProbability()));
								iInterceptProb /= 100;

								iValue *= std::max(0, 100 - iInterceptProb / 2);
								iValue /= 100;
							}
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;

							FAssert(pBestPlot != pPlot);
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_PARADROP, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_protect(int iOddsThreshold)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				if (pLoopPlot->isVisibleEnemyUnit(this))
				{
					if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, 0, true))
					{
						iValue = getGroup()->AI_attackOdds(pLoopPlot, true);

						if (iValue >= AI_finalOddsThreshold(pLoopPlot, iOddsThreshold))
						{
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								FAssert(!atPlot(pBestPlot));
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_patrol()
{
	PROFILE_FUNC();

	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

		if (pAdjacentPlot != NULL)
		{
			if (AI_plotValid(pAdjacentPlot))
			{
				if (!(pAdjacentPlot->isVisibleEnemyUnit(this)))
				{
					if (generatePath(pAdjacentPlot, 0, true))
					{
						iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Patrol"));

						if (isBarbarian())
						{
							if (!(pAdjacentPlot->isOwned()))
							{
								iValue += 20000;
							}

							if (!(pAdjacentPlot->isAdjacentOwned()))
							{
								iValue += 10000;
							}
						}
						else
						{
							if (pAdjacentPlot->isRevealedGoody(getTeam()))
							{
								iValue += 100000;
							}

							if (pAdjacentPlot->getOwnerINLINE() == getOwnerINLINE())
							{
								iValue += 10000;
							}
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = getPathEndTurnPlot();
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_defend()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	if (AI_defendPlot(plot()))
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	iSearchRange = AI_searchRange(1);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (AI_defendPlot(pLoopPlot))
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								if (iPathTurns <= 1)
								{
									iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Defend"));

									if (iValue > iBestValue)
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
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_safety()
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvUnit* pHeadUnit;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iCount;
	int iPass;
	int iDX, iDY;

	iSearchRange = AI_searchRange(1);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iPass = 0; iPass < 2; iPass++)
	{
		for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
		{
			for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
			{
				pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

				if (pLoopPlot != NULL)
				{
					if (AI_plotValid(pLoopPlot))
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							if (generatePath(pLoopPlot, ((iPass > 0) ? MOVE_IGNORE_DANGER : 0), true, &iPathTurns))
							{
								if (iPathTurns <= 1)
								{
									iCount = 0;

									pUnitNode = pLoopPlot->headUnitNode();

									while (pUnitNode != NULL)
									{
										pLoopUnit = ::getUnit(pUnitNode->m_data);
										pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

										if (pLoopUnit->getOwnerINLINE() == getOwnerINLINE())
										{
											if (pLoopUnit->canDefend())
											{
												pHeadUnit = pLoopUnit->getGroup()->getHeadUnit();
												FAssert(pHeadUnit != NULL);
												FAssert(getGroup()->getHeadUnit() == this);

												if (pHeadUnit != this)
												{
													if (pHeadUnit->isWaiting() || !(pHeadUnit->canMove()))
													{
														FAssert(pLoopUnit != this);
														FAssert(pHeadUnit != getGroup()->getHeadUnit());
														iCount++;
													}
												}
											}
										}
									}

									iValue = (iCount * 100);

									iValue += pLoopPlot->defenseModifier(getTeam(), false);

									if (atPlot(pLoopPlot))
									{
										iValue += 50;
									}
									else
									{
										iValue += GC.getGameINLINE().getSorenRandNum(50, "AI Safety");
									}

									if (iValue > iBestValue)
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
		}
	}

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), ((iPass > 0) ? MOVE_IGNORE_DANGER : 0));
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_hide()
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvUnit* pHeadUnit;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	bool bValid;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iCount;
	int iDX, iDY;
	int iI;

	if (getInvisibleType() == NO_INVISIBLE)
	{
		return false;
	}

	iSearchRange = AI_searchRange(1);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					bValid = true;

					for (iI = 0; iI < MAX_TEAMS; iI++)
					{
						if (GET_TEAM((TeamTypes)iI).isAlive())
						{
							if (pLoopPlot->isInvisibleVisible(((TeamTypes)iI), getInvisibleType()))
							{
								bValid = false;
								break;
							}
						}
					}

					if (bValid)
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								if (iPathTurns <= 1)
								{
									iCount = 1;

									pUnitNode = pLoopPlot->headUnitNode();

									while (pUnitNode != NULL)
									{
										pLoopUnit = ::getUnit(pUnitNode->m_data);
										pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

										if (pLoopUnit->getOwnerINLINE() == getOwnerINLINE())
										{
											if (pLoopUnit->canDefend())
											{
												pHeadUnit = pLoopUnit->getGroup()->getHeadUnit();
												FAssert(pHeadUnit != NULL);
												FAssert(getGroup()->getHeadUnit() == this);

												if (pHeadUnit != this)
												{
													if (pHeadUnit->isWaiting() || !(pHeadUnit->canMove()))
													{
														FAssert(pLoopUnit != this);
														FAssert(pHeadUnit != getGroup()->getHeadUnit());
														iCount++;
													}
												}
											}
										}
									}

									iValue = (iCount * 100);

									iValue += pLoopPlot->defenseModifier(getTeam(), false);

									if (atPlot(pLoopPlot))
									{
										iValue += 50;
									}
									else
									{
										iValue += GC.getGameINLINE().getSorenRandNum(50, "AI Hide");
									}

									if (iValue > iBestValue)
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
		}
	}

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_goody(int iRange)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
//	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;
//	int iI;

	if (isBarbarian())
	{
		return false;
	}

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot->isRevealedGoody(getTeam()))
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								if (iPathTurns <= iRange)
								{
									iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Goody"));

									iValue /= (iPathTurns + 1);

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_explore()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestExplorePlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI, iJ;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestExplorePlot = NULL;
	
	bool bNoContact = (GC.getGameINLINE().countCivTeamsAlive() > GET_TEAM(getTeam()).getHasMetCivCount(true));

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		PROFILE("AI_explore 1");

		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			iValue = 0;

			if (pLoopPlot->isRevealedGoody(getTeam()))
			{
				iValue += 100000;
			}

			if (iValue > 0 || GC.getGameINLINE().getSorenRandNum(4, "AI make explore faster ;)") == 0)
			{
				if (!(pLoopPlot->isRevealed(getTeam(), false)))
				{
					iValue += 10000;
				}
				// XXX is this too slow?
				for (iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
				{
					PROFILE("AI_explore 2");

					pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), ((DirectionTypes)iJ));

					if (pAdjacentPlot != NULL)
					{
						if (!(pAdjacentPlot->isRevealed(getTeam(), false)))
						{
							iValue += 1000;
						}
						else if (bNoContact)
						{
							if (pAdjacentPlot->getRevealedTeam(getTeam(), false) != pAdjacentPlot->getTeam())
							{
								iValue += 100;
							}
						}
					}
				}

				if (iValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_EXPLORE, getGroup(), 3) == 0)
						{
							if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
							{
								iValue += GC.getGameINLINE().getSorenRandNum(250 * abs(xDistance(getX_INLINE(), pLoopPlot->getX_INLINE())) + abs(yDistance(getY_INLINE(), pLoopPlot->getY_INLINE())), "AI explore");

								if (pLoopPlot->isAdjacentToLand())
								{
									iValue += 10000;
								}

								if (pLoopPlot->isOwned())
								{
									iValue += 5000;
								}

								iValue /= 3 + std::max(1, iPathTurns);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = pLoopPlot->isRevealedGoody(getTeam()) ? getPathEndTurnPlot() : pLoopPlot;
									pBestExplorePlot = pLoopPlot;
								}
							}
						}
					}
				}
			}		
		}
	}

	if ((pBestPlot != NULL) && (pBestExplorePlot != NULL))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_EXPLORE, pBestExplorePlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_exploreRange(int iRange)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestExplorePlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;
	int iI;

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;
	pBestExplorePlot = NULL;

	int iImpassableCount = GET_PLAYER(getOwnerINLINE()).AI_unitImpassableCount(getUnitType());

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			PROFILE("AI_exploreRange 1");

			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					iValue = 0;

					if (pLoopPlot->isRevealedGoody(getTeam()))
					{
						iValue += 100000;
					}

					if (!(pLoopPlot->isRevealed(getTeam(), false)))
					{
						iValue += 10000;
					}

					for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
					{
						PROFILE("AI_exploreRange 2");

						pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), ((DirectionTypes)iI));

						if (pAdjacentPlot != NULL)
						{
							if (!(pAdjacentPlot->isRevealed(getTeam(), false)))
							{
								iValue += 1000;
							}
						}
					}

					if (iValue > 0)
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							PROFILE("AI_exploreRange 3");

							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_EXPLORE, getGroup(), 3) == 0)
							{
								PROFILE("AI_exploreRange 4");

								if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
								{
									if (iPathTurns <= iRange)
									{
										iValue += GC.getGameINLINE().getSorenRandNum(10000, "AI Explore");

										if (pLoopPlot->isAdjacentToLand())
										{
											iValue += 10000;
										}

										if (pLoopPlot->isOwned())
										{
											iValue += 5000;
										}
										
										if (!isHuman())
										{
											int iDirectionModifier = 100;

											if (AI_getUnitAIType() == UNITAI_EXPLORE_SEA && iImpassableCount == 0)
											{
												iDirectionModifier += (50 * (abs(iDX) + abs(iDY))) / iSearchRange;
												if (GC.getGame().circumnavigationAvailable())
												{
													if (GC.getMap().isWrapX())
													{
														if ((iDX * ((AI_getBirthmark() % 2 == 0) ? 1 : -1)) > 0)
														{
															iDirectionModifier *= 150 + ((iDX * 100) / iSearchRange);
														}
														else
														{
															iDirectionModifier /= 2;
														}
													}
													if (GC.getMap().isWrapY())
													{
														if ((iDY * (((AI_getBirthmark() >> 1) % 2 == 0) ? 1 : -1)) > 0)
														{
															iDirectionModifier *= 150 + ((iDY * 100) / iSearchRange);
														}
														else
														{
															iDirectionModifier /= 2;
														}
													}
												}
												iValue *= iDirectionModifier;
												iValue /= 100;
											}
										}

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											if (getDomainType() == DOMAIN_LAND)
											{
												pBestPlot = getPathEndTurnPlot();
											}
											else
											{
												pBestPlot = pLoopPlot;
											}
											pBestExplorePlot = pLoopPlot;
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

	if ((pBestPlot != NULL) && (pBestExplorePlot != NULL))
	{
		PROFILE("AI_exploreRange 5");

		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_EXPLORE, pBestExplorePlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_targetCity(int iFlags)
{
	PROFILE_FUNC();

	CvCity* pTargetCity;
	CvCity* pLoopCity;
	CvCity* pBestCity;
	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	iBestValue = 0;
	pBestCity = NULL;

	pTargetCity = area()->getTargetCity(getOwnerINLINE());
	if (s_pWW2TargetOverride != NULL) // WW2 build 25: the nearby target of AI_ww2NearbyTarget
	{
		pTargetCity = s_pWW2TargetOverride;
	}

	if (pTargetCity != NULL)
	{
		if (AI_potentialEnemy(pTargetCity->getTeam(), pTargetCity->plot()))
		{
			if (!atPlot(pTargetCity->plot()) && generatePath(pTargetCity->plot(), iFlags, true))
			{
				pBestCity = pTargetCity;
			}
		}
	}

	if (pBestCity == NULL)
	{
		for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
		{
			if (GET_PLAYER((PlayerTypes)iI).isAlive())
			{
				for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
				{
					if (AI_plotValid(pLoopCity->plot()) && AI_potentialEnemy(GET_PLAYER((PlayerTypes)iI).getTeam(), pLoopCity->plot()))
					{
						if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), iFlags, true, &iPathTurns))
						{
							iValue = 0;
							if (AI_getUnitAIType() == UNITAI_ATTACK_CITY) //lemming?
							{
								iValue = GET_PLAYER(getOwnerINLINE()).AI_targetCityValue(pLoopCity, false, false);
							}
							else
							{
								iValue = GET_PLAYER(getOwnerINLINE()).AI_targetCityValue(pLoopCity, true, true);
							}

							iValue *= 1000;
							
							if ((area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE))
							{
								if (pLoopCity->calculateCulturePercent(getOwnerINLINE()) < 75)
								{
									iValue /= 2;
								}
							}

							iValue /= (4 + iPathTurns*iPathTurns);

							if (iValue > iBestValue)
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

	if (pBestCity != NULL)
	{
		iBestValue = 0;
		pBestPlot = NULL;

		if (0 == (iFlags & MOVE_THROUGH_ENEMY))
		{
			for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				pAdjacentPlot = plotDirection(pBestCity->getX_INLINE(), pBestCity->getY_INLINE(), ((DirectionTypes)iI));

				if (pAdjacentPlot != NULL)
				{
					if (AI_plotValid(pAdjacentPlot))
					{
						if (!(pAdjacentPlot->isVisibleEnemyUnit(this)))
						{
							if (generatePath(pAdjacentPlot, iFlags, true, &iPathTurns))
							{
								iValue = std::max(0, (pAdjacentPlot->defenseModifier(getTeam(), false) + 100));

								if (!(pAdjacentPlot->isRiverCrossing(directionXY(pAdjacentPlot, pBestCity->plot()))))
								{
									iValue += (12 * -(GC.getRIVER_ATTACK_MODIFIER()));
								}

								if (!isEnemy(pAdjacentPlot->getTeam(), pAdjacentPlot))
								{
									iValue += 100;                                
								}

								iValue = std::max(1, iValue);

								iValue *= 1000;

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
								}
							}
						}
					}
				}
			}
		}


		else
		{
			pBestPlot =  pBestCity->plot();
		}

		if (pBestPlot != NULL)
		{
			FAssert(!(pBestCity->at(pBestPlot)) || 0 != (iFlags & MOVE_THROUGH_ENEMY)); // no suicide missions...
			if (!atPlot(pBestPlot))
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags);
				return true;
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_targetBarbCity()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvCity* pBestCity;
	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	if (isBarbarian())
	{
		return false;
	}

	iBestValue = 0;
	pBestCity = NULL;

	for (pLoopCity = GET_PLAYER(BARBARIAN_PLAYER).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(BARBARIAN_PLAYER).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (pLoopCity->isRevealed(getTeam(), false))
			{
				if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
				{
					if (iPathTurns < 10)
					{
						iValue = GET_PLAYER(getOwnerINLINE()).AI_targetCityValue(pLoopCity, false);

						iValue *= 1000;

						iValue /= (iPathTurns + 1);

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestCity = pLoopCity;
						}
					}
				}
			}
		}
	}

	if (pBestCity != NULL)
	{
		iBestValue = 0;
		pBestPlot = NULL;

		for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			pAdjacentPlot = plotDirection(pBestCity->getX_INLINE(), pBestCity->getY_INLINE(), ((DirectionTypes)iI));

			if (pAdjacentPlot != NULL)
			{
				if (AI_plotValid(pAdjacentPlot))
				{
					if (!(pAdjacentPlot->isVisibleEnemyUnit(this)))
					{
						if (generatePath(pAdjacentPlot, 0, true, &iPathTurns))
						{
							iValue = std::max(0, (pAdjacentPlot->defenseModifier(getTeam(), false) + 100));

							if (!(pAdjacentPlot->isRiverCrossing(directionXY(pAdjacentPlot, pBestCity->plot()))))
							{
								iValue += (10 * -(GC.getRIVER_ATTACK_MODIFIER()));
							}

							iValue = std::max(1, iValue);

							iValue *= 1000;

							iValue /= (iPathTurns + 1);

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
							}
						}
					}
				}
			}
		}

		if (pBestPlot != NULL)
		{
			FAssert(!(pBestCity->at(pBestPlot))); // no suicide missions...
			if (atPlot(pBestPlot))
			{
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
				return true;
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_bombardCity()
{
	CvCity* pBombardCity;

	if (canBombard(plot()))
	{
		pBombardCity = bombardTarget(plot());
		FAssertMsg(pBombardCity != NULL, "BombardCity is not assigned a valid value");

		// do not bombard cities with no defenders
		int iDefenderStrength = pBombardCity->plot()->AI_sumStrength(NO_PLAYER, getOwnerINLINE(), DOMAIN_LAND, /*bDefensiveBonuses*/ true, /*bTestAtWar*/ true, false);
		if (iDefenderStrength == 0)
		{
			return false;
		}
		
		// do not bombard cities if we have overwelming odds
		int iAttackOdds = getGroup()->AI_attackOdds(pBombardCity->plot(), /*bPotentialEnemy*/ true);
		if (iAttackOdds > 95)
		{
			return false;
		}
		
		// could also do a compare stacks call here if we wanted, the downside of that is that we may just have a lot more units
		// we may not want to suffer high casualties just to save a turn
		//getGroup()->AI_compareStacks(pBombardCity->plot(), /*bPotentialEnemy*/ true, /*bCheckCanAttack*/ true, /*bCheckCanMove*/ true);
		//int iOurStrength = pBombardCity->plot()->AI_sumStrength(getOwnerINLINE(), NO_PLAYER, DOMAIN_LAND, false, false, false)
		
		if (pBombardCity->getDefenseDamage() < ((GC.getMAX_CITY_DEFENSE_DAMAGE() * 3) / 4))
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
		// RevolutionDCM - ranged bombard AI wraps standard bombard
		if (!AI_RbombardCity(pBombardCity))
		{
			// vanilla behaviour
			getGroup()->pushMission(MISSION_BOMBARD);
			return true;
		}
		// RevolutionDCM - end
/************************************************************************************************/
/* DCM										END												    */
/************************************************************************************************/
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_cityAttack(int iRange, int iOddsThreshold, bool bFollow)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	FAssert(canMove());

	if (bFollow)
	{
		iSearchRange = 1;
	}
	else
	{
		iSearchRange = AI_searchRange(iRange);
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot->isCity() || (pLoopPlot->isCity(true, getTeam()) && pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (AI_potentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
						{
							if (!atPlot(pLoopPlot) && ((bFollow) ? canMoveInto(pLoopPlot, true) : (generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= iRange))))
							{
								iValue = getGroup()->AI_attackOdds(pLoopPlot, true);

								if (iValue >= AI_finalOddsThreshold(pLoopPlot, iOddsThreshold))
								{
									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = ((bFollow) ? pLoopPlot : getPathEndTurnPlot());
										FAssert(!atPlot(pBestPlot));
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), ((bFollow) ? MOVE_DIRECT_ATTACK : 0));
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_anyAttack(int iRange, int iOddsThreshold, int iMinStack, bool bFollow)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	FAssert(canMove());

/************************************************************************************************/
/* DCM									   START				04/19/09           Johny Smith  */
/************************************************************************************************/
	// RevolutionDCM - return this function to vanilla except 
	if (AI_rangeAttack(iRange))
	{
		return true;
	}

	if (AI_hangarAirbomb(iRange))
	{
		return true;
	}
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/

	if (bFollow)
	{
		iSearchRange = 1;
	}
	else
	{
		iSearchRange = AI_searchRange(iRange);
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot->isVisibleEnemyUnit(this) || (pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam())))
					{
						if (!atPlot(pLoopPlot) && ((bFollow) ? canMoveInto(pLoopPlot, true) : (generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= iRange))))
						{
							if (pLoopPlot->getNumVisibleEnemyDefenders(this) >= iMinStack)
							{
								iValue = getGroup()->AI_attackOdds(pLoopPlot, true);

								// WWII in the Pacific+ (Tigranes, build 24): no suicide attacks on a fleet. In the opening the
								// Commonwealth cruisers threw themselves one by one at Japanese stacks at low odds, counting on
								// the damage. An AI ship now attacks two or more enemy ships only with 60% odds or better.
								if (getDomainType() == DOMAIN_SEA && pLoopPlot->isWater() && iValue < 60 && !isHuman()
									&& pLoopPlot->getNumVisibleEnemyDefenders(this) >= 2)
								{
									continue;
								}

								if (iValue >= AI_finalOddsThreshold(pLoopPlot, iOddsThreshold))
								{
									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = ((bFollow) ? pLoopPlot : getPathEndTurnPlot());
										FAssert(!atPlot(pBestPlot));
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), ((bFollow) ? MOVE_DIRECT_ATTACK : 0));
		return true;
	}

	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_rangeAttack(int iRange)
{
	PROFILE_FUNC();

	FAssert(canMove());

	if (!canRangeStrike())
	{
		return false;
	}

	int iSearchRange = AI_searchRange(iRange);

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->isVisibleEnemyUnit(this) || (pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam())))
				{
					if (!atPlot(pLoopPlot) && canRangeStrikeAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						int iValue = getGroup()->AI_attackOdds(pLoopPlot, true);

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_RANGE_ATTACK, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0);
		return true;
	}

	return false;
}

bool CvUnitAI::AI_leaveAttack(int iRange, int iOddsThreshold, int iStrengthThreshold)
{
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvCity* pCity;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	FAssert(canMove());

	iSearchRange = iRange;
	
	iBestValue = 0;
	pBestPlot = NULL;
	
	
	pCity = plot()->getPlotCity();
	
	if ((pCity != NULL) && (pCity->getOwnerINLINE() == getOwnerINLINE()))
	{
		int iOurStrength = GET_PLAYER(getOwnerINLINE()).AI_getOurPlotStrength(plot(), 0, false, false);
    	int iEnemyStrength = GET_PLAYER(getOwnerINLINE()).AI_getEnemyPlotStrength(plot(), 2, false, false);
		if (iEnemyStrength > 0)
		{
    		if (((iOurStrength * 100) / iEnemyStrength) < iStrengthThreshold)
    		{
    			return false;    		    		
    		}
    		if (plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE()) <= getGroup()->getNumUnits())
    		{
    			return false;    		
    		}
		}
	}

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot->isVisibleEnemyUnit(this) || (pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam(), pLoopPlot)))
					{
						if (!atPlot(pLoopPlot) && (generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= iRange)))
						{
							if (pLoopPlot->getNumVisibleEnemyDefenders(this) > 0)
							{
								iValue = getGroup()->AI_attackOdds(pLoopPlot, true);

								if (iValue >= AI_finalOddsThreshold(pLoopPlot, iOddsThreshold))
								{
									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										FAssert(!atPlot(pBestPlot));
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0);
		return true;
	}

	return false;
	
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_blockade()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestBlockadePlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestBlockadePlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (potentialWarAction(pLoopPlot))
			{
				pCity = pLoopPlot->getWorkingCity();

				if (pCity != NULL)
				{
					if (pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
					{
						if (!(pCity->isBarbarian()))
						{
							FAssert(isEnemy(pCity->getTeam()) || GET_TEAM(getTeam()).AI_getWarPlan(pCity->getTeam()) != NO_WARPLAN);

							if (!(pLoopPlot->isVisibleEnemyUnit(this)) && canPlunder(pLoopPlot))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BLOCKADE, getGroup(), 2) == 0)
								{
									if (generatePath(pLoopPlot, 0, true, &iPathTurns))
									{
										iValue = 1;

										iValue += std::min(pCity->getPopulation(), pCity->countNumWaterPlots());

										iValue += GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pCity->plot());

										iValue += (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCity->plot(), MISSIONAI_ASSAULT, getGroup(), 2) * 3);

										// WW2 supply rule (Tigranes, build 13): a blockade can cut a city off from its capital and
										// starve its land garrison, softening it before a landing. Garrisoned cities and objectives
										// are worth more; a capital never starves.
										if (!pCity->isCapital())
										{
											iValue += 2 * std::min(6, pCity->plot()->getNumDefenders(pCity->getOwnerINLINE()));
											iValue += 2 * pCity->getWW2TargetTier(getOwnerINLINE()); // build 35: victory city 4, listed city 2
										}

										if (canBombard(pLoopPlot))
										{
											iValue *= 2;
										}

										iValue *= 1000;

										iValue /= (iPathTurns + 1);
										
										if (iPathTurns == 1)
										{
											//Prefer to have movement remaining to Bombard + Plunder
											iValue *= 1 + std::min(2, getPathLastNode()->m_iData1);
										}

										// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
										// (because declaring war will pop us some unknown distance away)
										if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
										{
											iValue /= 10;
										}

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestBlockadePlot = pLoopPlot;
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

	if ((pBestPlot != NULL) && (pBestBlockadePlot != NULL))
	{
		FAssert(canPlunder(pBestBlockadePlot));
		if (atPlot(pBestBlockadePlot) && !isEnemy(pBestBlockadePlot->getTeam(), pBestBlockadePlot))
		{
			getGroup()->groupDeclareWar(pBestBlockadePlot, true);
		}
		
		if (atPlot(pBestBlockadePlot))
		{
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
			// RevolutionDCM - new field bombard ai
			// Dale - RB: Field Bombard START
			//if (canRBombard(plot()))
			//{
			//	getGroup()->pushMission(MISSION_RBOMBARD, pBestBlockadePlot->getX_INLINE(), pBestBlockadePlot->getY_INLINE(), 0, false, false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			//}
			// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
			if (canBombard(plot()))
			{
				getGroup()->pushMission(MISSION_BOMBARD, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			}

			getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
// WWII in the Pacific+ (Tigranes, build 13): supply rule. Attack enemy ships near one of our cities that is cut
// off from the capital, since a blockade there starves the garrison. Returns true if a mission was pushed.
bool CvUnitAI::AI_breakWW2Blockade(int iMaxPath, int iOddsThreshold)
{
	PROFILE_FUNC();

	if (getDomainType() != DOMAIN_SEA || !canAttack())
	{
		return false;
	}

	int iRange = std::max(1, GC.getDefineINT("SHIP_BLOCKADE_RANGE"));
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	int iLoop;

	for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity->getWW2TurnsCutOff() <= 0)
		{
			continue;
		}
		if (plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()) > iRange + 2 * iMaxPath * std::max(1, baseMoves()))
		{
			continue;
		}

		for (int iDX = -iRange; iDX <= iRange; iDX++)
		{
			for (int iDY = -iRange; iDY <= iRange; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), iDX, iDY);
				if (pLoopPlot == NULL || !pLoopPlot->isWater() || atPlot(pLoopPlot) || !AI_plotValid(pLoopPlot))
				{
					continue;
				}
				if (!pLoopPlot->isVisibleEnemyUnit(this))
				{
					continue;
				}
				int iPathTurns;
				if (!generatePath(pLoopPlot, 0, true, &iPathTurns) || iPathTurns > iMaxPath)
				{
					continue;
				}
				int iOdds = getGroup()->AI_attackOdds(pLoopPlot, true);
				if (iOdds < AI_finalOddsThreshold(pLoopPlot, iOddsThreshold))
				{
					continue;
				}
				int iValue = (iOdds * (4 + pLoopCity->getWW2TargetTier(getOwnerINLINE()))) / (2 * (iPathTurns + 1)); // build 35: x3 victory city, x2.5 listed, x2 other
				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = getPathEndTurnPlot();
				}
			}
		}
	}

	if (pBestPlot != NULL && !atPlot(pBestPlot))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

bool CvUnitAI::AI_pirateBlockade()
{
	PROFILE_FUNC();
	
	int iPathTurns;
	int iValue;
	int iI;
	
	std::vector<int> aiDeathZone(GC.getMapINLINE().numPlotsINLINE(), 0);
	
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
		if (AI_plotValid(pLoopPlot) || (pLoopPlot->isCity() && pLoopPlot->isAdjacentToArea(area())))
		{
			if (pLoopPlot->isOwned() && (pLoopPlot->getTeam() != getTeam()))
			{
				int iBestHostileMoves = 0;
				CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
				while (pUnitNode != NULL)
				{
					CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
					if (isEnemy(pLoopUnit->getTeam(), pLoopUnit->plot()))
					{
						if (pLoopUnit->getDomainType() == DOMAIN_SEA && !pLoopUnit->isInvisible(getTeam(), false))
						{
							if (pLoopUnit->canAttack())
							{
								if (pLoopUnit->currEffectiveStr(NULL, NULL, NULL) > currEffectiveStr(pLoopPlot, pLoopUnit, NULL))
								{
									iBestHostileMoves = std::max(iBestHostileMoves, pLoopUnit->getMoves());									
								}
							}
						}
					}
				}
				if (iBestHostileMoves > 0)
				{
					for (int iX = -iBestHostileMoves; iX <= iBestHostileMoves; iX++)
					{
						for (int iY = -iBestHostileMoves; iY <= iBestHostileMoves; iY++)
						{
							CvPlot * pRangePlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iX, iY);
							if (pRangePlot != NULL)
							{
								aiDeathZone[GC.getMap().plotNumINLINE(pRangePlot->getX_INLINE(), pRangePlot->getY_INLINE())]++;
							}
						}
					}
				}
			}
		}
	}
	
	bool bIsInDanger = aiDeathZone[GC.getMap().plotNumINLINE(getX_INLINE(), getY_INLINE())] > 0;
	
	if (!bIsInDanger)
	{
		if (getDamage() > 0)
		{
			if (!plot()->isOwned() && !plot()->isAdjacentOwned())
			{
				if (AI_retreatToCity(false, false, 1 + getDamage() / 20))
				{
					return true;
				}
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
		}
	}
	
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestBlockadePlot = NULL;
	bool bBestIsForceMove = false;
	bool bBestIsMove = false;
	
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (!(pLoopPlot->isVisibleEnemyUnit(this)) && canPlunder(pLoopPlot))
			{
				if (GC.getGame().getSorenRandNum(4, "AI Pirate Blockade") == 0)
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BLOCKADE, getGroup(), 3) == 0)
					{
						if (generatePath(pLoopPlot, 0, true, &iPathTurns))
						{
							int iBlockadedCount = 0;
							int iPopulationValue = 0;
							int iRange = GC.getDefineINT("SHIP_BLOCKADE_RANGE") - 1;
							for (int iX = -iRange; iX <= iRange; iX++)
							{
								for (int iY = -iRange; iY <= iRange; iY++)
								{
									CvPlot* pRangePlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iX, iY);
									if (pRangePlot != NULL)
									{
										bool bPlotBlockaded = false;
										if (pRangePlot->isWater() && pRangePlot->isOwned() && isEnemy(pRangePlot->getTeam(), pLoopPlot))
										{
											bPlotBlockaded = true;
											iBlockadedCount += pRangePlot->getBlockadedCount(pRangePlot->getTeam());
										}
										
										if (!bPlotBlockaded)
										{
											CvCity* pPlotCity = pRangePlot->getPlotCity();
											if (pPlotCity != NULL)
											{
												if (isEnemy(pPlotCity->getTeam(), pLoopPlot))															
												{
													int iCityValue = 3 + pPlotCity->getPopulation();
													iCityValue *= (atWar(getTeam(), pPlotCity->getTeam()) ? 1 : 3);
													if (GET_PLAYER(pPlotCity->getOwnerINLINE()).isNoForeignTrade())
													{
														iCityValue /= 2;
													}
													iPopulationValue += iCityValue;
													
												}
											}
										}
									}
								}
							}
							iValue = iPopulationValue;
							
							iValue *= 1000;
							
							iValue /= 16 + iBlockadedCount;
							
							bool bMove = ((getPathLastNode()->m_iData2 == 1) && getPathLastNode()->m_iData1 > 0);
							if (atPlot(pLoopPlot))
							{
								iValue *= 3;
							}
							else if (bMove)
							{
								iValue *= 2;
							}
							
							int iDeath = aiDeathZone[GC.getMap().plotNumINLINE(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE())];
							
							bool bForceMove = false;
							if (iDeath)
							{
								iValue /= 10;
							}
							else if (bIsInDanger && (iPathTurns <= 2) && (0 == iPopulationValue))
							{
								if (getPathLastNode()->m_iData1 == 0)
								{
									if (!pLoopPlot->isAdjacentOwned())
									{
										int iRand = GC.getGame().getSorenRandNum(2500, "AI Pirate Retreat");
										iValue += iRand;
										if (iRand > 1000)
										{
											iValue += GC.getGame().getSorenRandNum(2500, "AI Pirate Retreat");
											bForceMove = true;
										}
									}
								}
							}
							
							if (!bForceMove)
							{
								iValue /= iPathTurns + 1;
							}
							
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = bForceMove ? pLoopPlot : getPathEndTurnPlot();
								pBestBlockadePlot = pLoopPlot;
								bBestIsForceMove = bForceMove;
								bBestIsMove = bMove;
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestBlockadePlot != NULL))
	{
		FAssert(canPlunder(pBestBlockadePlot));

		if (atPlot(pBestBlockadePlot))
		{
			getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			if (bBestIsForceMove)
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
				if (bBestIsMove)
				{
					getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
				}
				return true;
			}
		}
	}

	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_seaBombardRange(int iMaxRange)
{
	PROFILE_FUNC();
	
	// cached values
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvPlot* pPlot = plot();
	CvSelectionGroup* pGroup = getGroup();
	
	// can any unit in this group bombard?
	bool bHasBombardUnit = false;
	bool bBombardUnitCanBombardNow = false;
	CLLNode<IDInfo>* pUnitNode = pGroup->headUnitNode();
	while (pUnitNode != NULL && !bBombardUnitCanBombardNow)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pGroup->nextUnitNode(pUnitNode);

		if (pLoopUnit->bombardRate() > 0)
		{
			bHasBombardUnit = true;

			if (pLoopUnit->canMove() && !pLoopUnit->isMadeAttack())
			{
				bBombardUnitCanBombardNow = true;
			}
		}
	}

	if (!bHasBombardUnit)
	{
		return false;
	}

	// best match
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestBombardPlot = NULL;
	int iBestValue = 0;
	
	// iterate over plots at each range
	for (int iDX = -(iMaxRange); iDX <= iMaxRange; iDX++)
	{
		for (int iDY = -(iMaxRange); iDY <= iMaxRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
			
			if (pLoopPlot != NULL && AI_plotValid(pLoopPlot))
			{
				CvCity* pBombardCity = bombardTarget(pLoopPlot);

				if (pBombardCity != NULL && isEnemy(pBombardCity->getTeam(), pLoopPlot) && pBombardCity->getDefenseDamage() < GC.getMAX_CITY_DEFENSE_DAMAGE())
				{
					int iPathTurns;
					if (generatePath(pLoopPlot, 0, true, &iPathTurns))
					{
						int iValue = (AI_getUnitAIType() == UNITAI_ASSAULT_SEA) ? 0 : 1; 
						
						iValue += (kPlayer.AI_plotTargetMissionAIs(pBombardCity->plot(), MISSIONAI_ASSAULT, NULL, 2) * 3);
						iValue += (kPlayer.AI_adjacentPotentialAttackers(pBombardCity->plot(), true));
						
						if (iValue > 0)
						{
							iValue *= 1000;

							iValue /= (iPathTurns + 1);
							
							if (iPathTurns == 1)
							{
								//Prefer to have movement remaining to Bombard + Plunder
								iValue *= 1 + std::min(2, getPathLastNode()->m_iData1);
							}

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								pBestBombardPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}
	
	if ((pBestPlot != NULL) && (pBestBombardPlot != NULL))
	{
		if (atPlot(pBestBombardPlot))
		{
			// if we are at the plot from which to bombard, and we have a unit that can bombard this turn, do it
			if (bBombardUnitCanBombardNow && pGroup->canBombard(pBestBombardPlot))
			{
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
				// RevolutionDCM - sea bombard AI formally DCM 1.7 AI_RbombardCity()
				// Dale - RB: Field Bombard START
				//if (AI_RbombardCity())
				//{
				//	return;
				//}
				if (AI_RbombardNaval())
				{
					return true;
				}
				// Dale - RB: Field Bombard END

				// RevolutionDCM - bug fix 04/07/2009 DCM 1.7 accidently omits this line - thanks Arian for reporting
				getGroup()->pushMission(MISSION_BOMBARD, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pBestBombardPlot);
/************************************************************************************************/
/* DCM										END												    */
/************************************************************************************************/
				// if city bombarded enough, wake up any units that were waiting to bombard this city
				CvCity* pBombardCity = bombardTarget(pBestBombardPlot); // is NULL if city cannot be bombarded any more
				if (pBombardCity == NULL || pBombardCity->getDefenseDamage() < ((GC.getMAX_CITY_DEFENSE_DAMAGE()*5)/6))
				{
					kPlayer.AI_wakePlotTargetMissionAIs(pBestBombardPlot, MISSIONAI_BLOCKADE, getGroup());
				}
			}
			// otherwise, skip until next turn, when we will surely bombard
			else if (canPlunder(pBestBombardPlot))
			{
				getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pBestBombardPlot);
			}
			else
			{
				getGroup()->pushMission(MISSION_SKIP);
			}

			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BLOCKADE, pBestBombardPlot);
			return true;
		}
	}

	return false;
}



// Returns true if a mission was pushed...
bool CvUnitAI::AI_pillage(int iBonusValueThreshold)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestPillagePlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestPillagePlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot) && !(pLoopPlot->isBarbarian()))
		{
			if (potentialWarAction(pLoopPlot))
			{
			    CvCity * pWorkingCity = pLoopPlot->getWorkingCity();

			    if (pWorkingCity != NULL)
			    {
                    if (!(pWorkingCity == area()->getTargetCity(getOwnerINLINE())) && canPillage(pLoopPlot))
                    {
                        if (!(pLoopPlot->isVisibleEnemyUnit(this)))
                        {
                            if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_PILLAGE, getGroup(), 1) == 0)
                            {
                                if (generatePath(pLoopPlot, 0, true, &iPathTurns))
                                {
                                    iValue = AI_pillageValue(pLoopPlot, iBonusValueThreshold);

                                    iValue *= 1000;

                                    iValue /= (iPathTurns + 1);

									// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
									// (because declaring war will pop us some unknown distance away)
									if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
									{
										iValue /= 10;
									}

                                    if (iValue > iBestValue)
                                    {
                                        iBestValue = iValue;
                                        pBestPlot = getPathEndTurnPlot();
                                        pBestPillagePlot = pLoopPlot;
                                    }
                                }
                            }
                        }
                    }
			    }
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestPillagePlot != NULL))
	{
		if (atPlot(pBestPillagePlot) && !isEnemy(pBestPillagePlot->getTeam()))
		{
			//getGroup()->groupDeclareWar(pBestPillagePlot, true);
			// rather than declare war, just find something else to do, since we may already be deep in enemy territory
			return false;
		}
		
		if (atPlot(pBestPillagePlot))
		{
			if (isEnemy(pBestPillagePlot->getTeam()))
			{
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_canPillage(CvPlot& kPlot) const
{
	if (isEnemy(kPlot.getTeam(), &kPlot))
	{
		return true;
	}

	if (!kPlot.isOwned())
	{
		bool bPillageUnowned = true;

		for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS && bPillageUnowned; ++iPlayer)
		{
			int iIndx;
			CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iPlayer);
			if (!isEnemy(kLoopPlayer.getTeam(), &kPlot))
			{
				for (CvCity* pCity = kLoopPlayer.firstCity(&iIndx); NULL != pCity; pCity = kLoopPlayer.nextCity(&iIndx))
				{
					if (kPlot.getPlotGroup((PlayerTypes)iPlayer) == pCity->plot()->getPlotGroup((PlayerTypes)iPlayer))
					{
						bPillageUnowned = false;
						break;
					}

				}
			}
		}

		if (bPillageUnowned)
		{
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_pillageRange(int iRange, int iBonusValueThreshold)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestPillagePlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;
	pBestPillagePlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot) && !(pLoopPlot->isBarbarian()))
				{
					if (potentialWarAction(pLoopPlot))
					{
                        CvCity * pWorkingCity = pLoopPlot->getWorkingCity();

                        if (pWorkingCity != NULL)
                        {
                            if (!(pWorkingCity == area()->getTargetCity(getOwnerINLINE())) && canPillage(pLoopPlot))
                            {
                                if (!(pLoopPlot->isVisibleEnemyUnit(this)))
                                {
                                    if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_PILLAGE, getGroup()) == 0)
                                    {
                                        if (generatePath(pLoopPlot, 0, true, &iPathTurns))
                                        {
                                            if (getPathLastNode()->m_iData1 == 0)
                                            {
                                                iPathTurns++;
                                            }

                                            if (iPathTurns <= iRange)
                                            {
                                                iValue = AI_pillageValue(pLoopPlot, iBonusValueThreshold);

                                                iValue *= 1000;

                                                iValue /= (iPathTurns + 1);

												// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
												// (because declaring war will pop us some unknown distance away)
												if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
												{
													iValue /= 10;
												}

                                                if (iValue > iBestValue)
                                                {
                                                    iBestValue = iValue;
                                                    pBestPlot = getPathEndTurnPlot();
                                                    pBestPillagePlot = pLoopPlot;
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

	if ((pBestPlot != NULL) && (pBestPillagePlot != NULL))
	{
		if (atPlot(pBestPillagePlot) && !isEnemy(pBestPillagePlot->getTeam()))
		{
			//getGroup()->groupDeclareWar(pBestPillagePlot, true);
			// rather than declare war, just find something else to do, since we may already be deep in enemy territory
			return false;
		}
		
		if (atPlot(pBestPillagePlot))
		{
			if (isEnemy(pBestPillagePlot->getTeam()))
			{
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_found()
{
	PROFILE_FUNC();
//
//	CvPlot* pLoopPlot;
//	CvPlot* pBestPlot;
//	CvPlot* pBestFoundPlot;
//	int iPathTurns;
//	int iValue;
//	int iBestValue;
//	int iI;
//
//	iBestValue = 0;
//	pBestPlot = NULL;
//	pBestFoundPlot = NULL;
//
//	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
//	{
//		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
//
//		if (AI_plotValid(pLoopPlot) && (pLoopPlot != plot() || GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopPlot, 1) <= pLoopPlot->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE())))
//		{
//			if (canFound(pLoopPlot))
//			{
//				iValue = pLoopPlot->getFoundValue(getOwnerINLINE());
//
//				if (iValue > 0)
//				{
//					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
//					{
//						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_FOUND, getGroup(), 3) == 0)
//						{
//							if (generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns))
//							{
//								iValue *= 1000;
//
//								iValue /= (iPathTurns + 1);
//
//								if (iValue > iBestValue)
//								{
//									iBestValue = iValue;
//									pBestPlot = getPathEndTurnPlot();
//									pBestFoundPlot = pLoopPlot;
//								}
//							}
//						}
//					}
//				}
//			}
//		}
//	}

	int iPathTurns;
	int iValue;
	int iBestFoundValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestFoundPlot = NULL;

	for (int iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
		if (pCitySitePlot->getArea() == getArea())
		{
			if (canFound(pCitySitePlot))
			{
				if (!(pCitySitePlot->isVisibleEnemyUnit(this)))
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_FOUND, getGroup()) == 0)
					{
						if (getGroup()->canDefend() || GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_GUARD_CITY) > 0)
						{
							if (generatePath(pCitySitePlot, MOVE_SAFE_TERRITORY, true, &iPathTurns))
							{
								iValue = pCitySitePlot->getFoundValue(getOwnerINLINE());
								iValue *= 1000;
								iValue /= (iPathTurns + 1);
								if (iValue > iBestFoundValue)
								{
									iBestFoundValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestFoundPlot = pCitySitePlot;
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		if (atPlot(pBestFoundPlot))
		{
			getGroup()->pushMission(MISSION_FOUND, -1, -1, 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_foundRange(int iRange, bool bFollow)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestFoundPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;
	pBestFoundPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot) && (pLoopPlot != plot() || GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopPlot, 1) <= pLoopPlot->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE())))
				{
					if (canFound(pLoopPlot))
					{
						iValue = pLoopPlot->getFoundValue(getOwnerINLINE());

						if (iValue > iBestValue)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_FOUND, getGroup(), 3) == 0)
								{
									if (generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns))
									{
										if (iPathTurns <= iRange)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestFoundPlot = pLoopPlot;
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

	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		if (atPlot(pBestFoundPlot))
		{
			getGroup()->pushMission(MISSION_FOUND, -1, -1, 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
		else if (!bFollow)
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_assaultSeaTransport(bool bBarbarian)
{
	PROFILE_FUNC();

	bool bIsAttackCity = (getUnitAICargo(UNITAI_ATTACK_CITY) > 0);
	
	FAssert(getGroup()->hasCargo());
	//FAssert(bIsAttackCity || getGroup()->getUnitAICargo(UNITAI_ATTACK) > 0);

	if (!canCargoAllMove())
	{
		return false;
	}

	std::vector<CvUnit*> aGroupCargo;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		CvUnit* pTransport = pLoopUnit->getTransportUnit();
		if (pTransport != NULL && pTransport->getGroup() == getGroup())
		{
			aGroupCargo.push_back(pLoopUnit);
		}
	}

	int iCargo = getGroup()->getCargo();
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestAssaultPlot = NULL;

	// WWII in the Pacific+ (build 30; Tigran, 21 Dec 2026: "How can we teach AI not to unload Marines on the tile next
	// door?"): when every land unit aboard is Amphibious (Marines, SNLF, Naval Landing Force, ANZAC), only the enemy
	// cities themselves are assault tiles, so the troops attack straight from the ships (CvSelectionGroup::groupAmphibMove)
	// and never go ashore on the tile next to the city first. Other stacks are unchanged. Cost: one pass over the cargo.
	bool bWW2AllAmphib = false;
	for (uint iW = 0; iW < aGroupCargo.size(); ++iW)
	{
		if (aGroupCargo[iW]->getDomainType() != DOMAIN_LAND)
		{
			continue;
		}
		if (!aGroupCargo[iW]->isAmphib())
		{
			bWW2AllAmphib = false;
			break;
		}
		bWW2AllAmphib = true;
	}

	// WWII in the Pacific+ (Tigranes, build 17): stock BtS tried a path to every enemy coastal tile on the
	// map (about 20,000 tiles on this map), which is too taxing once transports really sail. Now only the
	// tiles at and next to enemy coastal cities within WW2_AI_ASSAULT_MAX_TURNS are tried: victory cities
	// first, other cities only as stepping stones that bring the stack closer to an enemy victory city.
	std::vector<CvPlot*> apCandidates;
	std::vector<int> aiCandidateWeight;
	AI_ww2AssaultCandidates(bBarbarian, apCandidates, aiCandidateWeight);
	for (int iI = 0; iI < (int)apCandidates.size(); iI++)
	{
		CvPlot* pLoopPlot = apCandidates[iI];

		if (bWW2AllAmphib && !pLoopPlot->isCity())
		{
			continue; // build 30: Amphibious troops attack the city from the ships
		}

		if (pLoopPlot->isCoastalLand())
		{
			if (pLoopPlot->isOwned())
			{
				if (((bBarbarian || !pLoopPlot->isBarbarian())) || GET_PLAYER(getOwnerINLINE()).isMinorCiv())
				{
					if (isPotentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
					{
						int iTargetCities = pLoopPlot->area()->getCitiesPerPlayer(pLoopPlot->getOwnerINLINE());
						if (iTargetCities > 0)
						{
							bool bCanCargoAllUnload = true;
							int iVisibleEnemyDefenders = pLoopPlot->getNumVisibleEnemyDefenders(this);
							if (iVisibleEnemyDefenders > 0)
							{
								for (uint i = 0; i < aGroupCargo.size(); ++i)
								{
									CvUnit* pAttacker = aGroupCargo[i];
									CvUnit* pDefender = pLoopPlot->getBestDefender(NO_PLAYER, pAttacker->getOwnerINLINE(), pAttacker, true);
									if (pDefender == NULL || !pAttacker->canAttack(*pDefender))
									{
										bCanCargoAllUnload = false;
										break;
									}
								}
							}

							if (bCanCargoAllUnload)
							{
								int iPathTurns;
								if (generatePath(pLoopPlot, 0, true, &iPathTurns))
								{
									int iValue = 1;

									if (!bIsAttackCity)
									{
										iValue += (AI_pillageValue(pLoopPlot, 15) * 10);
									}

									int iAssaultsHere = GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ASSAULT, getGroup());

									iValue += (iAssaultsHere * 100);

									CvCity* pCity = pLoopPlot->getPlotCity();

									if (pCity == NULL)
									{
										for (int iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
										{
											CvPlot* pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), ((DirectionTypes)iJ));

											if (pAdjacentPlot != NULL)
											{
												pCity = pAdjacentPlot->getPlotCity();

												if (pCity != NULL)
												{
													if (pCity->getOwnerINLINE() == pLoopPlot->getOwnerINLINE())
													{
														break;
													}
													else
													{
														pCity = NULL;
													}
												}
											}
										}
									}

									if (pCity != NULL)
									{
										FAssert(isPotentialEnemy(pCity->getTeam(), pLoopPlot));

										if (!(pLoopPlot->isRiverCrossing(directionXY(pLoopPlot, pCity->plot()))))
										{
											iValue += (50 * -(GC.getRIVER_ATTACK_MODIFIER()));
										}

										iValue += 15 * (pLoopPlot->defenseModifier(getTeam(), false));
										iValue += 1000;
										iValue += (GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pCity->plot()) * 200);

										if (iPathTurns == 1)
										{
											iValue += GC.getGameINLINE().getSorenRandNum(50, "AI Assault");
										}
									}

									FAssert(iPathTurns > 0);

									if (iPathTurns == 1)
									{
										if (pCity != NULL)
										{
											if (pCity->area()->getNumCities() > 1)
											{
												iValue *= 2;
											}
										}
									}

									iValue *= 1000;

									if (iTargetCities <= iAssaultsHere)
									{
										iValue /= 2;
									}

									if (iTargetCities == 1)
									{
										if (iCargo > 7)
										{
											iValue *= 3;
											iValue /= iCargo - 4;
										}
									}

									if (pLoopPlot->isCity())
									{
										if (iVisibleEnemyDefenders * 3 > iCargo)
										{
											iValue /= 10;
										}
										else
										{
											iValue *= iCargo;
											iValue /= std::max(1, (iVisibleEnemyDefenders * 3));
										}
									}
									else
									{
										if (0 == iVisibleEnemyDefenders)
										{
											iValue *= 4;
											iValue /= 3;
										}
										else
										{
											iValue /= iVisibleEnemyDefenders;
										}
									}

									// if more than 3 turns to get there, then put some randomness into our preference of distance
									// +/- 33%
									if (iPathTurns > 3)
									{
										int iPathAdjustment = GC.getGameINLINE().getSorenRandNum(67, "AI Assault Target");

										iPathTurns *= 66 + iPathAdjustment;
										iPathTurns /= 100;
									}

									iValue /= (iPathTurns + 1);

									// WW2 build 17: victory city first (weight 4), stepping stone 1; capped so it cannot overflow
									iValue = (iValue > MAX_INT / std::max(1, aiCandidateWeight[iI])) ? MAX_INT : iValue * aiCandidateWeight[iI];

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestAssaultPlot = pLoopPlot;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestAssaultPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()));

		if ((pBestPlot == pBestAssaultPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestAssaultPlot->getX_INLINE(), pBestAssaultPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestAssaultPlot))
			{
				getGroup()->unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestAssaultPlot->getX_INLINE(), pBestAssaultPlot->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pBestAssaultPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pBestAssaultPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_settlerSeaTransport()
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvPlot* pLoopPlot;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestFoundPlot;
	CvArea* pWaterArea;
	bool bValid;
	int iValue;
	int iBestValue;
	int iI;

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_SETTLE) > 0);

	if (!canCargoAllMove())
	{
		return false;
	}

	//New logic should allow some new tricks like 
	//unloading settlers when a better site opens up locally
	//and delivering settlers
	//to inland sites

	pWaterArea = plot()->waterArea();
	FAssertMsg(pWaterArea != NULL, "Ship out of water?");

	CvUnit* pSettlerUnit = NULL;
	pPlot = plot();
	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (pLoopUnit->AI_getUnitAIType() == UNITAI_SETTLE)
			{
				pSettlerUnit = pLoopUnit;
				break;
			}
		}
	}
	
	FAssert(pSettlerUnit != NULL);
	
	int iAreaBestFoundValue = 0;
	CvPlot* pAreaBestPlot = NULL;

	int iOtherAreaBestFoundValue = 0;
	CvPlot* pOtherAreaBestPlot = NULL;

	for (iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
		if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_FOUND, getGroup()) == 0)
		{
			iValue = pCitySitePlot->getFoundValue(getOwnerINLINE());
			if (pCitySitePlot->getArea() == getArea())
			{
				if (iValue > iAreaBestFoundValue)
				{
					iAreaBestFoundValue = iValue;
					pAreaBestPlot = pCitySitePlot;
				}
			}
			else
			{
				if (iValue > iOtherAreaBestFoundValue)
				{
					iOtherAreaBestFoundValue = iValue;
					pOtherAreaBestPlot = pCitySitePlot;
				}
			}
		}
	}
	if ((0 == iAreaBestFoundValue) && (0 == iOtherAreaBestFoundValue))
	{
		return false;
	}
	
	if (iAreaBestFoundValue > iOtherAreaBestFoundValue)
	{
		//let the settler walk.
		unloadAll();
		return true;
	}
	
	iBestValue = 0;
	pBestPlot = NULL;
	pBestFoundPlot = NULL;

	for (iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
		if (!(pCitySitePlot->isVisibleEnemyUnit(this)))
		{
			if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_FOUND, getGroup(), 4) == 0)
			{
				int iPathTurns;
				if (generatePath(pCitySitePlot, 0, true, &iPathTurns))
				{
					iValue = pCitySitePlot->getFoundValue(getOwnerINLINE());
					iValue *= 1000;
					iValue /= (2 + iPathTurns);
					
					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = getPathEndTurnPlot();
						pBestFoundPlot = pCitySitePlot;
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()));

		if ((pBestPlot == pBestFoundPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestFoundPlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}

	//Try original logic
	//(sometimes new logic breaks)
	pPlot = plot();

	iBestValue = 0;
	pBestPlot = NULL;
	pBestFoundPlot = NULL;
	
	int iMinFoundValue = GET_PLAYER(getOwnerINLINE()).AI_getMinFoundValue();

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->isCoastalLand())
		{
			iValue = pLoopPlot->getFoundValue(getOwnerINLINE());

			if ((iValue > iBestValue) && (iValue >= iMinFoundValue))
			{
				bValid = false;

				pUnitNode = pPlot->headUnitNode();

				while (pUnitNode != NULL)
				{
					pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pPlot->nextUnitNode(pUnitNode);

					if (pLoopUnit->getTransportUnit() == this)
					{
						if (pLoopUnit->canFound(pLoopPlot))
						{
							bValid = true;
							break;
						}
					}
				}

				if (bValid)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_FOUND, getGroup(), 4) == 0)
						{
							if (generatePath(pLoopPlot, 0, true))
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								pBestFoundPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}
	
	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()));

		if ((pBestPlot == pBestFoundPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestFoundPlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}
	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_settlerSeaFerry()
{
	PROFILE_FUNC();

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_WORKER) > 0);

	if (!canCargoAllMove())
	{
		return false;
	}

	CvArea* pWaterArea = plot()->waterArea();
	FAssertMsg(pWaterArea != NULL, "Ship out of water?");

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	
	CvCity* pLoopCity;
	int iLoop;
	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		int iValue = pLoopCity->AI_getWorkersNeeded();
		if (iValue > 0)
		{
			iValue -= GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_FOUND, getGroup());
			if (iValue > 0)
			{
				int iPathTurns;
				if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
				{
					iValue += std::max(0, (GET_PLAYER(getOwnerINLINE()).AI_neededWorkers(pLoopCity->area()) - GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(pLoopCity->area(), UNITAI_WORKER)));
					iValue *= 1000;
					iValue /= 4 + iPathTurns;
					if (atPlot(pLoopCity->plot()))
					{
						iValue += 100;
					}
					else
					{
						iValue += GC.getGame().getSorenRandNum(100, "AI settler sea ferry");
					}
					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopCity->plot();							
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestPlot);
			return true;
		}
	}
	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_specialSeaTransportMissionary()
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvCity* pCity;
	CvUnit* pMissionaryUnit;
	CvUnit* pLoopUnit;
	CvPlot* pLoopPlot;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestSpreadPlot;
	int iPathTurns;
	int iValue;
	int iCorpValue;
	int iBestValue;
	int iI, iJ;
	bool bExecutive = false;

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_MISSIONARY) > 0);

	if (!canCargoAllMove())
	{
		return false;
	}

	pPlot = plot();

	pMissionaryUnit = NULL;

	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (pLoopUnit->AI_getUnitAIType() == UNITAI_MISSIONARY)
			{
				pMissionaryUnit = pLoopUnit;
				break;
			}
		}
	}

	if (pMissionaryUnit == NULL)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestSpreadPlot = NULL;

	// XXX what about non-coastal cities?
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->isCoastalLand())
		{
			pCity = pLoopPlot->getPlotCity();

			if (pCity != NULL)
			{
				iValue = 0;
				iCorpValue = 0;

				for (iJ = 0; iJ < GC.getNumReligionInfos(); iJ++)
				{
					if (pMissionaryUnit->canSpread(pLoopPlot, ((ReligionTypes)iJ)))
					{
						if (GET_PLAYER(getOwnerINLINE()).getStateReligion() == ((ReligionTypes)iJ))
						{
							iValue += 3;
						}

						if (GET_PLAYER(getOwnerINLINE()).hasHolyCity((ReligionTypes)iJ))
						{
							iValue++;
						}
					}
				}

				for (iJ = 0; iJ < GC.getNumCorporationInfos(); iJ++)
				{
					if (pMissionaryUnit->canSpreadCorporation(pLoopPlot, ((CorporationTypes)iJ)))
					{
						if (GET_PLAYER(getOwnerINLINE()).hasHeadquarters((CorporationTypes)iJ))
						{
							iCorpValue += 3;
						}
					}
				}

				if (iValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_SPREAD, getGroup()) == 0)
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								iValue *= pCity->getPopulation();

								if (pCity->getOwnerINLINE() == getOwnerINLINE())
								{
									iValue *= 4;
								}
								else if (pCity->getTeam() == getTeam())
								{
									iValue *= 3;
								}

								if (pCity->getReligionCount() == 0)
								{
									iValue *= 2;
								}

								iValue /= (pCity->getReligionCount() + 1);

								FAssert(iPathTurns > 0);

								if (iPathTurns == 1)
								{
									iValue *= 2;
								}

								iValue *= 1000;

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestSpreadPlot = pLoopPlot;
									bExecutive = false;
								}
							}
						}
					}
				}

				if (iCorpValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_SPREAD_CORPORATION, getGroup()) == 0)
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								iCorpValue *= pCity->getPopulation();

								FAssert(iPathTurns > 0);

								if (iPathTurns == 1)
								{
									iValue *= 2;
								}

								iCorpValue *= 1000;

								iCorpValue /= (iPathTurns + 1);

								if (iCorpValue > iBestValue)
								{
									iBestValue = iCorpValue;
									pBestPlot = getPathEndTurnPlot();
									pBestSpreadPlot = pLoopPlot;
									bExecutive = true;
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestSpreadPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()) || canMoveImpassable());

		if ((pBestPlot == pBestSpreadPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestSpreadPlot->getX_INLINE(), pBestSpreadPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestSpreadPlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestSpreadPlot->getX_INLINE(), pBestSpreadPlot->getY_INLINE(), 0, false, false, bExecutive ? MISSIONAI_SPREAD_CORPORATION : MISSIONAI_SPREAD, pBestSpreadPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, bExecutive ? MISSIONAI_SPREAD_CORPORATION : MISSIONAI_SPREAD, pBestSpreadPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_specialSeaTransportSpy()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestSpyPlot;
	PlayerTypes eBestPlayer;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_SPY) > 0);

	if (!canCargoAllMove())
	{
		return false;
	}

	iBestValue = 0;
	eBestPlayer = NO_PLAYER;

	for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_getAttitude((PlayerTypes)iI) <= ATTITUDE_ANNOYED)
				{
					iValue = GET_PLAYER((PlayerTypes)iI).getTotalPopulation();

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						eBestPlayer = ((PlayerTypes)iI);
					}
				}
			}
		}
	}

	if (eBestPlayer == NO_PLAYER)
	{
		return false;
	}

	pBestPlot = NULL;
	pBestSpyPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->isCoastalLand())
		{
			if (pLoopPlot->getOwnerINLINE() == eBestPlayer)
			{
				iValue = pLoopPlot->area()->getCitiesPerPlayer(eBestPlayer);

				if (iValue > 0)
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ATTACK_SPY, getGroup(), 4) == 0)
					{
						if (generatePath(pLoopPlot, 0, true, &iPathTurns))
						{
							iValue *= 1000;

							iValue /= (iPathTurns + 1);

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								pBestSpyPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestSpyPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()));

		if ((pBestPlot == pBestSpyPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestSpyPlot->getX_INLINE(), pBestSpyPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestSpyPlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestSpyPlot->getX_INLINE(), pBestSpyPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestSpyPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestSpyPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_carrierSeaTransport()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pLoopPlotAir;
	CvPlot* pBestPlot;
	CvPlot* pBestCarrierPlot;
	int iMaxAirRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;
	int iI;

	// XXX maybe protect land troops?

	iMaxAirRange = 0;

	std::vector<CvUnit*> aCargoUnits;
	getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		iMaxAirRange = std::max(iMaxAirRange, aCargoUnits[i]->airRange());
	}

	if (iMaxAirRange == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestCarrierPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->isAdjacentToLand())
			{
				iValue = 0;

				for (iDX = -(iMaxAirRange); iDX <= iMaxAirRange; iDX++)
				{
					for (iDY = -(iMaxAirRange); iDY <= iMaxAirRange; iDY++)
					{
						pLoopPlotAir = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iDX, iDY);

						if (pLoopPlotAir != NULL)
						{
							if (plotDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), pLoopPlotAir->getX_INLINE(), pLoopPlotAir->getY_INLINE()) <= iMaxAirRange)
							{
								if (!(pLoopPlotAir->isBarbarian()))
								{
									if (potentialWarAction(pLoopPlotAir))
									{
										if (pLoopPlotAir->isCity())
										{
											iValue++;
										}

										if (pLoopPlotAir->getImprovementType() != NO_IMPROVEMENT)
										{
											iValue ++;
										}
									}
								}
							}
						}
					}
				}

				if (iValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						bool bStealth = (getInvisibleType() != NO_INVISIBLE);
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_CARRIER, getGroup(), bStealth ? 5 : 3) <= (bStealth ? 0 : 3))
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								iValue *= 1000;
								
								for (int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
								{
									CvPlot* pDirectionPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), (DirectionTypes)iDirection);
									if (pDirectionPlot != NULL)
									{
										if (pDirectionPlot->isCity() && isEnemy(pDirectionPlot->getTeam(), pLoopPlot))
										{
											iValue /= 2;
											break;
										}
									}
								}

								iValue += (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ASSAULT, getGroup(), 2) * 2000);

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestCarrierPlot = pLoopPlot;
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestCarrierPlot != NULL))
	{
		if (atPlot(pBestCarrierPlot))
		{
			if (getGroup()->hasCargo())
			{
				CvPlot* pPlot = plot();

				int iNumUnits = pPlot->getNumUnits();

				for (int i = 0; i < iNumUnits; ++i)
				{
					bool bDone = true;
					CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						CvUnit* pCargoUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = pPlot->nextUnitNode(pUnitNode);
					
						if (pCargoUnit->isCargo())
						{
							FAssert(pCargoUnit->getTransportUnit() != NULL);
							if (pCargoUnit->getOwnerINLINE() == getOwnerINLINE() && (pCargoUnit->getTransportUnit()->getGroup() == getGroup()) && (pCargoUnit->getDomainType() == DOMAIN_AIR))
							{
								if (pCargoUnit->canMove() && pCargoUnit->isGroupHead())
								{
									// careful, this might kill the cargo group
									if (pCargoUnit->getGroup()->AI_update())
									{
										bDone = false;
										break;
									}
								}
							}
						}
					}

					if (bDone)
					{
						break;
					}
				}
			}

			if (canPlunder(pBestCarrierPlot))
			{
				getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, false, false, MISSIONAI_CARRIER, pBestCarrierPlot);
			}
			else
			{
				getGroup()->pushMission(MISSION_SKIP);
			}
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_CARRIER, pBestCarrierPlot);
			return true;
		}
	}

	return false;
}


static int getWW2JungleDefine(const char* szName, int iDefault)
{
	int iValue = iDefault;
	GC.getDefinesVarSystem()->GetValue(szName, iValue);
	return iValue;
}

// WWII in the Pacific+ (Tigranes, build 32): may this worker take a jungle job that will kill it? Only for a computer
// nation with at least WW2_AI_JUNGLE_MIN_WORKERS workers, and only while fewer than WW2_AI_JUNGLE_MAX_JOBS of its other
// groups are on such a job. A human's automated workers never do.
bool CvUnitAI::AI_canWW2SpendLife() const
{
	if (isHuman() || isBarbarian())
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (kOwner.AI_getNumAIUnits(UNITAI_WORKER) < getWW2JungleDefine("WW2_AI_JUNGLE_MIN_WORKERS", 4))
	{
		return false;
	}
	int iFree = getWW2JungleDefine("WW2_AI_JUNGLE_MAX_JOBS", 1);
	int iLoop;
	for (CvSelectionGroup* pLoopGroup = kOwner.firstSelectionGroup(&iLoop); pLoopGroup != NULL && iFree > 0; pLoopGroup = kOwner.nextSelectionGroup(&iLoop))
	{
		if (pLoopGroup == getGroup() || pLoopGroup->AI_getMissionAIType() != MISSIONAI_BUILD)
		{
			continue;
		}
		CvPlot* pJobPlot = pLoopGroup->AI_getMissionAIPlot();
		for (CLLNode<MissionData>* pNode = pLoopGroup->headMissionQueueNode(); pNode != NULL; pNode = pLoopGroup->nextMissionQueueNode(pNode))
		{
			if ((pNode->m_data.eMissionType == MISSION_ROUTE_TO && (pNode->m_data.iFlags & (MOVE_WW2_JUNGLE_ROAD | MOVE_WW2_JUNGLE_RAIL)) != 0)
				|| (pNode->m_data.eMissionType == MISSION_BUILD && pJobPlot != NULL && pJobPlot->isWW2MalariaBuild((BuildTypes)pNode->m_data.iData1, getTeam())))
			{
				iFree--;
				break;
			}
		}
	}
	return (iFree > 0);
}

// WWII in the Pacific+ (Tigranes, build 32): what a worker run by the computer may build. A jungle job that kills it needs
// AI_canWW2SpendLife. Jungle roads are never single jobs: they are built only on a road order that closes a gap.
bool CvUnitAI::AI_canWW2Build(const CvPlot* pPlot, BuildTypes eBuild) const
{
	if (!canBuild(pPlot, eBuild))
	{
		return false;
	}
	if (!pPlot->isWW2MalariaBuild(eBuild, getTeam()))
	{
		return true;
	}
	return (GC.getBuildInfo(eBuild).getRoute() == NO_ROUTE && AI_canWW2SpendLife());
}

// WWII in the Pacific+ (Tigranes, build 32): a Radar Station on a jungle coast tile that one of our cities can work, for a
// computer nation at war, where no station of our team stands within 3 tiles. True if a mission was pushed.
// Build 33 (bJungle false; Tigran: "teach AI their strategic military value, not be seen replacement of mines"): the same on
// open coast, for a city with an enemy city within WW2_AI_RADAR_ENEMY_RANGE tiles. Cheap: only own cities near the worker.
bool CvUnitAI::AI_ww2BuildRadar(bool bJungle)
{
	if (isHuman())
	{
		return false;
	}
	ImprovementTypes eRadar = getWW2RadarImprovement();
	if (eRadar == NO_IMPROVEMENT || GET_TEAM(getTeam()).getAtWarCount(true) == 0)
	{
		return false;
	}
	BuildTypes eRadarBuild = NO_BUILD;
	for (int iI = 0; iI < GC.getNumBuildInfos(); iI++)
	{
		if (GC.getBuildInfo((BuildTypes)iI).getImprovement() == eRadar && m_pUnitInfo->getBuilds(iI))
		{
			eRadarBuild = (BuildTypes)iI;
			break;
		}
	}
	if (eRadarBuild == NO_BUILD || (bJungle && !AI_canWW2SpendLife()))
	{
		return false;
	}

	CvPlot* pBestPlot = NULL;
	int iBestTurns = MAX_INT;
	int iLoop;
	for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity->area() != area())
		{
			continue;
		}
		if (!bJungle)
		{
			if (!pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN())
				|| stepDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()) > 14)
			{
				continue;
			}
			int iRange = GC.getDefineINT("WW2_AI_RADAR_ENEMY_RANGE");
			bool bEnemyNear = false;
			for (int iP = 0; iP < MAX_CIV_PLAYERS && !bEnemyNear; iP++)
			{
				CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
				if (!kEnemy.isAlive() || !atWar(getTeam(), kEnemy.getTeam()))
				{
					continue;
				}
				int iEnemyLoop;
				for (CvCity* pEnemyCity = kEnemy.firstCity(&iEnemyLoop); pEnemyCity != NULL && !bEnemyNear; pEnemyCity = kEnemy.nextCity(&iEnemyLoop))
				{
					bEnemyNear = (plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pEnemyCity->getX_INLINE(), pEnemyCity->getY_INLINE()) <= iRange);
				}
			}
			if (!bEnemyNear)
			{
				continue;
			}
		}
		for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pLoopPlot = plotCity(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), iI);
			if (pLoopPlot == NULL || pLoopPlot->isWW2Jungle() != bJungle || pLoopPlot->getOwnerINLINE() != getOwnerINLINE()
				|| pLoopPlot->getImprovementType() != NO_IMPROVEMENT || pLoopPlot->getNonObsoleteBonusType(getTeam()) != NO_BONUS
				|| pLoopPlot->isWW2MalariaBuild(eRadarBuild, getTeam()) != bJungle || !AI_plotValid(pLoopPlot) || !canBuild(pLoopPlot, eRadarBuild)
				|| stepDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()) > 12 // keeps the turn fast
				|| pLoopPlot->isVisibleEnemyUnit(this)
				|| GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 3) > 0)
			{
				continue;
			}
			bool bCovered = false;
			for (int iDX = -3; iDX <= 3 && !bCovered; iDX++)
			{
				for (int iDY = -3; iDY <= 3 && !bCovered; iDY++)
				{
					CvPlot* pNearPlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iDX, iDY);
					bCovered = (pNearPlot != NULL && pNearPlot->getImprovementType() == eRadar && pNearPlot->getTeam() == getTeam());
				}
			}
			int iPathTurns;
			if (!bCovered && generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns) && iPathTurns < iBestTurns)
			{
				iBestTurns = iPathTurns;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	if (!atPlot(pBestPlot))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pBestPlot);
	}
	getGroup()->pushMission(MISSION_BUILD, eRadarBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
	return true;
}

// WWII in the Pacific+ (Tigranes, build 32): workers run by the computer (a human's automated ones too) clear the fallout
// of the nearest own radioactive city before any other job, at most WW2_AI_RADIATION_WORKERS units per city. An armed
// worker (Seabees) at half health or less stays away. Costs nothing until the first atomic bomb. True if a mission was pushed.
bool CvUnitAI::AI_ww2CleanCity()
{
	if (GC.getGameINLINE().getNukesExploded() <= 0 || (canFight() && getDamage() * 2 >= maxHitPoints()))
	{
		return false;
	}
	FeatureTypes eFallout = (FeatureTypes)GC.getInfoTypeForString("FEATURE_FALLOUT", true);
	BuildTypes eCleanBuild = NO_BUILD;
	for (int iI = 0; iI < GC.getNumBuildInfos() && eFallout != NO_FEATURE; iI++)
	{
		if (m_pUnitInfo->getBuilds(iI) && GC.getBuildInfo((BuildTypes)iI).isFeatureRemove(eFallout))
		{
			eCleanBuild = (BuildTypes)iI;
			break;
		}
	}
	if (eCleanBuild == NO_BUILD)
	{
		return false;
	}

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iMaxWorkers = std::max(1, getWW2JungleDefine("WW2_AI_RADIATION_WORKERS", 3));
	CvPlot* pBestPlot = NULL;
	int iBestTurns = 13; // a city further away than 12 turns is left to others
	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		CvPlot* pLoopPlot = pLoopCity->plot();
		if (pLoopPlot->getWW2Radiation() <= 0 || pLoopCity->area() != area() || pLoopPlot->isVisibleEnemyUnit(this)
			|| !canBuild(pLoopPlot, eCleanBuild) || kOwner.AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) >= iMaxWorkers)
		{
			continue;
		}
		int iPathTurns = 0;
		if ((atPlot(pLoopPlot) || generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns)) && iPathTurns < iBestTurns)
		{
			iBestTurns = iPathTurns;
			pBestPlot = pLoopPlot;
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	if (!atPlot(pBestPlot))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pBestPlot);
	}
	getGroup()->pushMission(MISSION_BUILD, eCleanBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
	return true;
}

// build 32 (Tigran, 23 Dec 2026: "Keep Japanese starting units as is"): the computer's city defenders only guard cities of
// their own nation, so once Saigon, Hanoi, Hue and Phnom-Penh are French the Japanese garrisons there would all walk away.
// Up to WW2_VICHY_HOLD (4) of AI Japan's city defenders and flak in each city of its vassal Vichy France stay where they
// are. They end their turn here; when France breaks away in March 1945 they are the ones who attack the city.
bool CvUnitAI::AI_ww2HoldIndochina()
{
	if (isHuman() || isCargo() || getDomainType() != DOMAIN_LAND || !canDefend())
	{
		return false;
	}
	CvCity* pCity = plot()->getPlotCity();
	if (pCity == NULL || pCity->getTeam() == getTeam() || !GET_PLAYER(pCity->getOwnerINLINE()).isWW2VichyVassal()
		|| !GET_TEAM(pCity->getTeam()).isVassal(getTeam()) || !GET_PLAYER(getOwnerINLINE()).AI_ww2IsJapanAI())
	{
		return false;
	}
	UnitAITypes eAI = AI_getUnitAIType();
	if (eAI != UNITAI_CITY_DEFENSE && eAI != UNITAI_CITY_SPECIAL && eAI != UNITAI_CITY_COUNTER
		&& !(eAI == UNITAI_COUNTER && getUnitInfo().getInterceptionProbability() > 0))
	{
		return false;
	}
	// the longest there (lowest ids) stay, the rest are free to go
	int iBefore = 0;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit == this || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->isCargo()
			|| pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->getID() > getID())
		{
			continue;
		}
		UnitAITypes eLoopAI = pLoopUnit->AI_getUnitAIType();
		if (eLoopAI == UNITAI_CITY_DEFENSE || eLoopAI == UNITAI_CITY_SPECIAL || eLoopAI == UNITAI_CITY_COUNTER
			|| (eLoopAI == UNITAI_COUNTER && pLoopUnit->getUnitInfo().getInterceptionProbability() > 0))
		{
			iBefore++;
		}
	}
	static int s_iHold = -1;
	if (s_iHold < 0)
	{
		s_iHold = std::max(0, GC.getDefineINT("WW2_VICHY_HOLD"));
	}
	if (iBefore >= s_iHold)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

// build 33 (Tigran, 25 Dec 2026, on Munda: "ensure AI Japan presence both ground and air"): the computer's air code only
// knows cities, so a fighter based in a Fort flew off to a city the next turn. Now a computer nation's fighter in a Fort
// that one of its own land units holds stays there: on air patrol, or resting while it has lost 40% or more. Without a land unit, or
// in a jungle Fort (malaria), it is free to leave. No other AI code sends planes to a Fort, so in practice this is Munda, where
// ww2MundaBase in CvWWIIEventManager.py puts two fighters. Cost: integer checks for AI planes; one tile's units in a Fort.
bool CvUnitAI::AI_ww2FortFighters()
{
	if (getDomainType() != DOMAIN_AIR || isHuman() || isCargo() || plot()->isCity() || !plot()->isCity(true, getTeam())
		|| plot()->getFeatureType() != NO_FEATURE || !canAirDefend())
	{
		return false;
	}
	bool bHeld = false;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canDefend())
		{
			bHeld = true;
			break;
		}
	}
	if (!bHeld)
	{
		return false;
	}
	getGroup()->pushMission((getDamage() * 100 >= maxHitPoints() * 40 || !canAirPatrol(plot())) ? MISSION_SKIP : MISSION_AIRPATROL);
	return true;
}

// WWII in the Pacific+ (Tigranes, build 35): the Magic event brings the 221st Marine Fighting Squadron to its detachment on
// Midway (107,70; Python, ww2MagicBuffaloToMidway). The computer's fighter code sends fighters on to other cities, so the
// computer America's Buffalos based on Midway stay there through turn WW2_AI_MIDWAY_MAGIC_UNTIL (the quest's deadline): on
// air patrol, or resting while they have lost 40% or more. Other fighters there keep their own orders. Cost: integer checks.
bool CvUnitAI::AI_ww2MidwayBuffalos()
{
	if (getDomainType() != DOMAIN_AIR || getX_INLINE() != 107 || getY_INLINE() != 70 || isHuman() || isCargo())
	{
		return false;
	}
	static const int iBuffalo = GC.getInfoTypeForString("UNIT_F2A");
	CvCity* pCity = plot()->getPlotCity();
	if (getUnitType() != iBuffalo || pCity == NULL || pCity->getOwnerINLINE() != getOwnerINLINE() || !GET_PLAYER(getOwnerINLINE()).AI_isWW2America()
		|| GC.getGameINLINE().getGameTurn() > GC.getDefineINT("WW2_AI_MIDWAY_MAGIC_UNTIL"))
	{
		return false;
	}
	getGroup()->pushMission((getDamage() * 100 >= maxHitPoints() * 40 || !canAirPatrol(plot())) ? MISSION_SKIP : MISSION_AIRPATROL);
	return true;
}

// WWII in the Pacific+ (Tigranes, build 36; Tigran: "Teach Allies to send fighters to KMT capital until there is no room and
// keep them on intercept"). While Nationalist China and this nation both fight Japan, land-based fighters of computer America
// and her team, and China's own, fly to her capital as long as it has air room for their team, and stay there on Intercept,
// or rest while they have lost 40% or more. One order a turn, so a refused flight is not repeated. Cost: integer checks.
bool CvUnitAI::AI_ww2KMTCapitalFighters()
{
	if (getDomainType() != DOMAIN_AIR || isHuman() || isBarbarian() || isCargo() || !canAirDefend() || getUnitInfo().isSuicide()
		|| AI_getUnitAIType() == UNITAI_CARRIER_AIR || GC.getDefineINT("WW2_AI_KMT_CAPITAL_FIGHTERS") <= 0
		|| !atWar(getTeam(), GET_PLAYER((PlayerTypes)0).getTeam()))
	{
		return false;
	}
	CvCity* pCapital = NULL;
	bool bAlly = false;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayerAI& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (!kLoop.isAlive())
		{
			continue;
		}
		if (kLoop.getTeam() == getTeam() && kLoop.AI_isWW2America())
		{
			bAlly = true;
		}
		if (pCapital == NULL && atWar(kLoop.getTeam(), GET_PLAYER((PlayerTypes)0).getTeam()))
		{
			pCapital = kLoop.AI_ww2KMTCapital();
		}
	}
	if (pCapital == NULL || (!bAlly && pCapital->getTeam() != getTeam()))
	{
		return false;
	}
	bool bHurt = (getDamage() * 100 >= maxHitPoints() * 40);
	if (atPlot(pCapital->plot()))
	{
		getGroup()->pushMission((bHurt || !canAirPatrol(plot())) ? MISSION_SKIP : MISSION_AIRPATROL);
		return true;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (bHurt || hasMoved() || !canMove() || m_iWW2KMTFlightTurn == iTurn || pCapital->plot()->airUnitSpaceAvailable(getTeam()) <= 0
		|| !canMoveInto(pCapital->plot()))
	{
		return false;
	}
	m_iWW2KMTFlightTurn = iTurn;
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	CvString szLine;
	szLine.Format("turn %d: %S: %S flies from (%d,%d) to guard %S\n", iTurn, GET_PLAYER(getOwnerINLINE()).getCivilizationShortDescription(),
		getName().GetCString(), getX_INLINE(), getY_INLINE(), pCapital->getName().GetCString());
	gDLL->logMsg("WW2_LandCampaign.log", szLine);
	getGroup()->pushMission(MISSION_MOVE_TO, pCapital->getX_INLINE(), pCapital->getY_INLINE());
	return true;
}

// WWII in the Pacific+ (Tigranes, build 32): a computer nation's unit that has lost WW2_AI_RADIATION_LEAVE_DAMAGE percent of
// its health in a radioactive city goes to the nearest clean city of its own to heal. Land units stay while an enemy is
// near, and the WW2_AI_RADIATION_KEEP_DEFENDERS healthiest always stay, so the city is never given away. Ships of a task
// force follow the task force's own plan. Only units standing in a radioactive city get past the first check.
bool CvUnitAI::AI_ww2LeaveFallout()
{
	if (plot()->getWW2Radiation() <= 0 || isHuman() || isCargo())
	{
		return false;
	}

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	DomainTypes eDomain = getDomainType();
	int iLeaveDamage = getWW2JungleDefine("WW2_AI_RADIATION_LEAVE_DAMAGE", 30);
	if (eDomain == DOMAIN_LAND && kOwner.AI_getPlotDanger(plot(), 2) > 0)
	{
		return false;
	}

	// hurt members of a group led by a healthier unit get their own orders (a computer player's group order comes from its head)
	if (eDomain != DOMAIN_SEA && getGroup()->getNumUnits() > 1)
	{
		std::vector<CvUnit*> aHurt;
		CLLNode<IDInfo>* pEntityNode = getGroup()->headUnitNode();
		while (pEntityNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pEntityNode->m_data);
			pEntityNode = getGroup()->nextUnitNode(pEntityNode);
			if (pLoopUnit != NULL && pLoopUnit != this && pLoopUnit->getDamage() * 100 >= pLoopUnit->maxHitPoints() * iLeaveDamage)
			{
				aHurt.push_back(pLoopUnit);
			}
		}
		for (unsigned int iI = 0; iI < aHurt.size(); iI++)
		{
			aHurt[iI]->joinGroup(NULL);
		}
	}

	if (!(canFight() || airBaseCombatStr() > 0) || getDamage() * 100 < maxHitPoints() * iLeaveDamage
		|| (AI_getUnitAIType() == UNITAI_WORKER && getDamage() * 2 < maxHitPoints())) // Seabees clear it until half health
	{
		return false;
	}

	if (eDomain == DOMAIN_SEA && kOwner.AI_ww2TaskForceIndex(this) >= 0)
	{
		return false;
	}
	if (eDomain == DOMAIN_LAND)
	{
		int iStaying = 0;
		CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = plot()->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit != this && pLoopUnit->getTeam() == getTeam() && pLoopUnit->getDomainType() == DOMAIN_LAND
				&& !pLoopUnit->isCargo() && !pLoopUnit->isDelayedDeath() && pLoopUnit->canDefend() && pLoopUnit->getDamage() <= getDamage())
			{
				iStaying++;
			}
		}
		if (iStaying < getWW2JungleDefine("WW2_AI_RADIATION_KEEP_DEFENDERS", 2))
		{
			return false;
		}
	}

	// the 3 nearest clean cities, then the one reached first
	CvPlot* apNear[3] = {NULL, NULL, NULL};
	int aiNear[3] = {MAX_INT, MAX_INT, MAX_INT};
	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		CvPlot* pCityPlot = pLoopCity->plot();
		int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE());
		if (iDistance >= aiNear[2] || pCityPlot == plot() || pCityPlot->getWW2Radiation() > 0 || pCityPlot->isVisibleEnemyUnit(this)
			|| (eDomain == DOMAIN_LAND && pLoopCity->area() != area()) || (eDomain == DOMAIN_SEA && !pCityPlot->isCoastalLand())
			|| (eDomain == DOMAIN_AIR && (pCityPlot->getNumDefenders(getOwnerINLINE()) == 0 || !canMoveInto(pCityPlot))))
		{
			continue;
		}
		int iSlot = 2;
		while (iSlot > 0 && iDistance < aiNear[iSlot - 1])
		{
			aiNear[iSlot] = aiNear[iSlot - 1];
			apNear[iSlot] = apNear[iSlot - 1];
			iSlot--;
		}
		aiNear[iSlot] = iDistance;
		apNear[iSlot] = pCityPlot;
	}

	CvPlot* pBestPlot = NULL;
	int iBestTurns = 7; // further than 6 turns is no rescue
	if (eDomain == DOMAIN_AIR)
	{
		pBestPlot = apNear[0];
	}
	else
	{
		for (int iI = 0; iI < 3; iI++)
		{
			int iPathTurns;
			if (apNear[iI] != NULL && generatePath(apNear[iI], 0, true, &iPathTurns) && iPathTurns < iBestTurns)
			{
				iBestTurns = iPathTurns;
				pBestPlot = apNear[iI];
			}
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}

	// a land unit or plane leaves its group (as in AI_heal), so that the healthy ones are not dragged along
	if (eDomain != DOMAIN_SEA && getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}

// WWII in the Pacific+ (Tigranes, build 32): is there any tile on the way where this group can still build a route? Since
// jungle tiles are skipped before Future Tech, a city behind jungle never gets connected, and without this check a
// worker would walk to it and back for the rest of the game.
// With piJungleFlags, a computer nation may also close the jungle gap on the way, one worker per tile, if the gap is no
// longer than WW2_AI_JUNGLE_MAX_GAP tiles; *piJungleFlags then holds MOVE_WW2_JUNGLE_ROAD, to be added to the order.
// Build 36, with bUpgrade (between two cities): it may also turn jungle roads into railroads, if the tiles without a road
// and the ones with a road together are no more than that; MOVE_WW2_JUNGLE_RAIL is added then.
bool CvUnitAI::AI_hasWW2RouteWork(const CvPlot* pFromPlot, const CvPlot* pToPlot, int iFlags, int* piJungleFlags, bool bUpgrade) const
{
	int iJungleGap = 0;
	int iJungleRoads = 0;
	bool bFromHere = (pFromPlot == plot());
	bool bFound = false;
	if (getGroup()->generatePath(pFromPlot, pToPlot, iFlags, bFromHere))
	{
		for (FAStarNode* pNode = getGroup()->getPathLastNode(); pNode != NULL && (!bFound || piJungleFlags != NULL); pNode = pNode->m_pParent)
		{
			CvPlot* pLoopPlot = GC.getMapINLINE().plotSorenINLINE(pNode->m_iX, pNode->m_iY);
			if (pLoopPlot == NULL)
			{
				continue;
			}
			if (getGroup()->getBestBuildRoute(pLoopPlot) != NO_ROUTE)
			{
				bFound = true;
			}
			else if (piJungleFlags != NULL && pLoopPlot->isWW2Jungle() && getGroup()->getBestBuildRoute(pLoopPlot, NULL, true) != NO_ROUTE)
			{
				if (pLoopPlot->getRouteType() == NO_ROUTE)
				{
					iJungleGap++;
				}
				else
				{
					iJungleRoads++;
				}
			}
		}
	}
	if (!bFromHere)
	{
		getGroup()->resetPath(); // the next search starts from this worker again and must not reuse this one
	}
	if (piJungleFlags != NULL)
	{
		*piJungleFlags = 0;
		int iMaxGap = getWW2JungleDefine("WW2_AI_JUNGLE_MAX_GAP", 3);
		bool bGap = (iJungleGap > 0 && iJungleGap <= iMaxGap);
		bool bRail = (bUpgrade && iJungleRoads > 0 && iJungleGap + iJungleRoads <= iMaxGap);
		if ((bGap || bRail) && AI_canWW2SpendLife())
		{
			*piJungleFlags = ((bGap ? MOVE_WW2_JUNGLE_ROAD : 0) | (bRail ? MOVE_WW2_JUNGLE_RAIL : 0));
			bFound = true;
		}
	}
	return bFound;
}

// Returns true if a mission was pushed...
// bWW2TestOnly (build 32): only answers whether there is route work to do, and gives no order
bool CvUnitAI::AI_connectPlot(CvPlot* pPlot, int iRange, bool bWW2TestOnly)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	int iLoop;

	FAssert(canBuildRoute());

	if (!(pPlot->isVisibleEnemyUnit(this)))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pPlot, MISSIONAI_BUILD, getGroup(), iRange) == 0)
		{
			if (generatePath(pPlot, MOVE_SAFE_TERRITORY, true))
			{
				for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
				{
					if (!(pPlot->isConnectedTo(pLoopCity)))
					{
						FAssertMsg(pPlot->getPlotCity() != pLoopCity, "pPlot->getPlotCity() is not expected to be equal with pLoopCity");

						if (plot()->getPlotGroup(getOwnerINLINE()) == pLoopCity->plot()->getPlotGroup(getOwnerINLINE()))
						{
							// WW2 build 32: the way is the same whichever city it is, so look at it once
							int iWW2Jungle = 0;
							if (!AI_hasWW2RouteWork(plot(), pPlot, MOVE_SAFE_TERRITORY, &iWW2Jungle))
							{
								break;
							}
							if (bWW2TestOnly)
							{
								return true;
							}
							getGroup()->pushMission(MISSION_ROUTE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), MOVE_SAFE_TERRITORY | iWW2Jungle, false, false, MISSIONAI_BUILD, pPlot);
							return true;
						}
					}
				}

				int iWW2Tried = 0; // build 32: at most 3 cities, to keep the turn fast
				for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL && iWW2Tried < 3; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
				{
					if (!(pPlot->isConnectedTo(pLoopCity)))
					{
						FAssertMsg(pPlot->getPlotCity() != pLoopCity, "pPlot->getPlotCity() is not expected to be equal with pLoopCity");

						if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
						{
							if (generatePath(pLoopCity->plot(), MOVE_SAFE_TERRITORY, true))
							{
								// WW2 build 32: both legs of the walk, here to the city and the city to the plot. Jungle roads
								// only on the leg that joins the two, not on the walk to its start
								int iWW2Jungle = 0;
								bool bWW2Work = AI_hasWW2RouteWork(plot(), pLoopCity->plot(), MOVE_SAFE_TERRITORY, (atPlot(pPlot) ? &iWW2Jungle : NULL));
								if (!atPlot(pPlot) && AI_hasWW2RouteWork(pLoopCity->plot(), pPlot, MOVE_SAFE_TERRITORY, &iWW2Jungle))
								{
									bWW2Work = true;
								}
								int iWW2Flags = MOVE_SAFE_TERRITORY | iWW2Jungle;
								if (!bWW2Work)
								{
									iWW2Tried++;
									continue;
								}
								if (bWW2TestOnly)
								{
									return true;
								}
								if (atPlot(pPlot)) // need to test before moving...
								{
									getGroup()->pushMission(MISSION_ROUTE_TO, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), iWW2Flags, false, false, MISSIONAI_BUILD, pPlot);
								}
								else
								{
									getGroup()->pushMission(MISSION_ROUTE_TO, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pPlot);
									getGroup()->pushMission(MISSION_ROUTE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), iWW2Flags, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pPlot);
								}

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


// Returns true if a mission was pushed...
bool CvUnitAI::AI_improveCity(CvCity* pCity)
{
	PROFILE_FUNC();

	CvPlot* pBestPlot;
	BuildTypes eBestBuild;
	MissionTypes eMission;

	if (AI_bestCityBuild(pCity, &pBestPlot, &eBestBuild, NULL, this))
	{
		FAssertMsg(pBestPlot != NULL, "BestPlot is not assigned a valid value");
		FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
		FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");
		if ((plot()->getWorkingCity() != pCity) || (GC.getBuildInfo(eBestBuild).getRoute() != NO_ROUTE))
		{
			eMission = MISSION_ROUTE_TO;
		}
		else
		{
			eMission = MISSION_MOVE_TO;
			if (NULL != pBestPlot && generatePath(pBestPlot) && (getPathLastNode()->m_iData2 == 1) && (getPathLastNode()->m_iData1 == 0))
			{
				if (pBestPlot->getRouteType() != NO_ROUTE)
				{
					eMission = MISSION_ROUTE_TO;
				}
			}
			else if (plot()->getRouteType() == NO_ROUTE)
			{
				int iPlotMoveCost = 0;
				iPlotMoveCost = ((plot()->getFeatureType() == NO_FEATURE) ? GC.getTerrainInfo(plot()->getTerrainType()).getMovementCost() : GC.getFeatureInfo(plot()->getFeatureType()).getMovementCost());

				if (plot()->isHills())
				{
					iPlotMoveCost += GC.getHILLS_EXTRA_MOVEMENT();
				}
				if (iPlotMoveCost > 1)
				{
					eMission = MISSION_ROUTE_TO;
				}
			}
		}
		
		eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);

		getGroup()->pushMission(eMission, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);

		return true;
	}

	return false;
}

bool CvUnitAI::AI_improveLocalPlot(int iRange, CvCity* pIgnoreCity)
{
	
	int iX, iY;
	
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	BuildTypes eBestBuild = NO_BUILD;
	
	for (iX = -iRange; iX <= iRange; iX++)
	{
		for (iY = -iRange; iY <= iRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
			if ((pLoopPlot != NULL) && (pLoopPlot->isCityRadius()))
			{
				CvCity* pCity = pLoopPlot->getWorkingCity();
				if ((NULL != pCity) && (pCity->getOwnerINLINE() == getOwnerINLINE()))
				{
					if ((NULL == pIgnoreCity) || (pCity != pIgnoreCity))
					{
						if (AI_plotValid(pLoopPlot))
						{
							int iIndex = pCity->getCityPlotIndex(pLoopPlot);
							if (iIndex != CITY_HOME_PLOT)
							{
								if (((NULL == pIgnoreCity) || ((pCity->AI_getWorkersNeeded() > 0) && (pCity->AI_getWorkersHave() < (1 + pCity->AI_getWorkersNeeded() * 2 / 3)))) && (pCity->AI_getBestBuild(iIndex) != NO_BUILD))
								{
									if (AI_canWW2Build(pLoopPlot, pCity->AI_getBestBuild(iIndex)))
									{
										bool bAllowed = true;

										if (GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_SAFE_AUTOMATION))
										{
											if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT && pLoopPlot->getImprovementType() != GC.getDefineINT("RUINS_IMPROVEMENT"))
											{
												bAllowed = false;
											}
										}

										if (bAllowed)
										{
											if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT && GC.getBuildInfo(pCity->AI_getBestBuild(iIndex)).getImprovement() != NO_IMPROVEMENT)
											{
												bAllowed = false;
											}
										}

										if (bAllowed)
										{
											int iValue = pCity->AI_getBestBuildValue(iIndex) * 100 / pLoopPlot->getWW2BuildTimePercent(); // WW2 build 32: slow ground later
											int iPathTurns;
											if (generatePath(pLoopPlot, 0, true, &iPathTurns))
											{
												int iMaxWorkers = 1;
												if (plot() == pLoopPlot)
												{
													iValue *= 3;
													iValue /= 2;
												}
												else if (getPathLastNode()->m_iData1 == 0)
												{
													iPathTurns++;
												}
												else if (iPathTurns <= 1)
												{
													iMaxWorkers = AI_calculatePlotWorkersNeeded(pLoopPlot, pCity->AI_getBestBuild(iIndex));											
												}

												if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) < iMaxWorkers)
												{
													iValue *= 1000;
													iValue /= 1 + iPathTurns;

													if (iValue > iBestValue)
													{
														iBestValue = iValue;
														pBestPlot = pLoopPlot;
														eBestBuild = pCity->AI_getBestBuild(iIndex);											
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
	}
	
	if (pBestPlot != NULL)
	{
	    FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
	    FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		FAssert(pBestPlot->getWorkingCity() != NULL);
		if (NULL != pBestPlot->getWorkingCity())
		{
			pBestPlot->getWorkingCity()->AI_changeWorkersHave(+1);

			if (plot()->getWorkingCity() != NULL)
			{
				plot()->getWorkingCity()->AI_changeWorkersHave(-1);
			}
		}
		MissionTypes eMission = MISSION_MOVE_TO;

		int iPathTurns;
		if (generatePath(pBestPlot, 0, true, &iPathTurns) && (getPathLastNode()->m_iData2 == 1) && (getPathLastNode()->m_iData1 == 0))
		{
			if (pBestPlot->getRouteType() != NO_ROUTE)
			{
				eMission = MISSION_ROUTE_TO;
			}				
		}
		else if (plot()->getRouteType() == NO_ROUTE)
		{
			int iPlotMoveCost = 0;
			iPlotMoveCost = ((plot()->getFeatureType() == NO_FEATURE) ? GC.getTerrainInfo(plot()->getTerrainType()).getMovementCost() : GC.getFeatureInfo(plot()->getFeatureType()).getMovementCost());

			if (plot()->isHills())
			{
				iPlotMoveCost += GC.getHILLS_EXTRA_MOVEMENT();
			}
			if (iPlotMoveCost > 1)
			{
				eMission = MISSION_ROUTE_TO;
			}
		}
		
		eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);

		getGroup()->pushMission(eMission, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
		return true;
	}
	
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_nextCityToImprove(CvCity* pCity)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	BuildTypes eBuild;
	BuildTypes eBestBuild;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	eBestBuild = NO_BUILD;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity != pCity)
		{
			//iValue = pLoopCity->AI_totalBestBuildValue(area());
			int iWorkersNeeded = pLoopCity->AI_getWorkersNeeded();
			int iWorkersHave = pLoopCity->AI_getWorkersHave();
			
			iValue = std::max(0, iWorkersNeeded - iWorkersHave) * 100;
			iValue += iWorkersNeeded * 10;
			iValue *= (iWorkersNeeded + 1);
			iValue /= (iWorkersHave + 1);

			if (iValue > 0)
			{
				if (AI_bestCityBuild(pLoopCity, &pPlot, &eBuild, NULL, this))
				{
					FAssert(pPlot != NULL);
					FAssert(eBuild != NO_BUILD);

					iValue *= 1000;

					if (pLoopCity->isCapital())
					{
					    iValue *= 2;
					}

					generatePath(pPlot, 0, true, &iPathTurns);
					iValue /= (iPathTurns + 1);

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						eBestBuild = eBuild;
						pBestPlot = pPlot;
						FAssert(!atPlot(pBestPlot) || NULL == pCity || pCity->AI_getWorkersNeeded() == 0 || pCity->AI_getWorkersHave() > pCity->AI_getWorkersNeeded() + 1);
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
	    FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
	    FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");
	    if (plot()->getWorkingCity() != NULL)
	    {
			plot()->getWorkingCity()->AI_changeWorkersHave(-1);
	    }

		FAssert(pBestPlot->getWorkingCity() != NULL || GC.getBuildInfo(eBestBuild).getImprovement() == NO_IMPROVEMENT);
		if (NULL != pBestPlot->getWorkingCity())
		{
			pBestPlot->getWorkingCity()->AI_changeWorkersHave(+1);
		}
		
		eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);

		getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_nextCityToImproveAirlift()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity != pCity)
		{
			if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
			{
				iValue = pLoopCity->AI_totalBestBuildValue(pLoopCity->area());

				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = pLoopCity->plot();
					FAssert(pLoopCity != pCity);
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_irrigateTerritory()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	ImprovementTypes eImprovement;
	BuildTypes eBuild;
	BuildTypes eBestBuild;
	BuildTypes eBestTempBuild;
	BonusTypes eNonObsoleteBonus;
	bool bValid;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iBestTempBuildValue;
	int iI, iJ;

	iBestValue = 0;
	eBestBuild = NO_BUILD;
	pBestPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				if (pLoopPlot->getWorkingCity() == NULL)
				{
					eImprovement = pLoopPlot->getImprovementType();

					if ((eImprovement == NO_IMPROVEMENT) || !(GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_SAFE_AUTOMATION) && !(eImprovement == (GC.getDefineINT("RUINS_IMPROVEMENT")))))
					{
						if ((eImprovement == NO_IMPROVEMENT) || !(GC.getImprovementInfo(eImprovement).isCarriesIrrigation()))
						{
							eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());

							if ((eImprovement == NO_IMPROVEMENT) || (eNonObsoleteBonus == NO_BONUS) || !(GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus)))
							{
								if (pLoopPlot->isIrrigationAvailable(true))
								{
									iBestTempBuildValue = MAX_INT;
									eBestTempBuild = NO_BUILD;

									for (iJ = 0; iJ < GC.getNumBuildInfos(); iJ++)
									{
										eBuild = ((BuildTypes)iJ);
										FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

										if (GC.getBuildInfo(eBuild).getImprovement() != NO_IMPROVEMENT)
										{
											if (GC.getImprovementInfo((ImprovementTypes)(GC.getBuildInfo(eBuild).getImprovement())).isCarriesIrrigation())
											{
												if (AI_canWW2Build(pLoopPlot, eBuild))
												{
													iValue = 10000;

													iValue /= (GC.getBuildInfo(eBuild).getTime() + 1);

													// XXX feature production???

													if (iValue < iBestTempBuildValue)
													{
														iBestTempBuildValue = iValue;
														eBestTempBuild = eBuild;
													}
												}
											}
										}
									}

									if (eBestTempBuild != NO_BUILD)
									{
										bValid = true;

										if (GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_LEAVE_FORESTS))
										{
											if (pLoopPlot->getFeatureType() != NO_FEATURE)
											{
												if (GC.getBuildInfo(eBestTempBuild).isFeatureRemove(pLoopPlot->getFeatureType()))
												{
													if (GC.getFeatureInfo(pLoopPlot->getFeatureType()).getYieldChange(YIELD_PRODUCTION) > 0)
													{
														bValid = false;
													}
												}
											}
										}

										if (bValid)
										{
											if (!(pLoopPlot->isVisibleEnemyUnit(this)))
											{
												if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 1) == 0)
												{
													if (generatePath(pLoopPlot, 0, true, &iPathTurns)) // XXX should this actually be at the top of the loop? (with saved paths and all...)
													{
														iValue = 10000;

														iValue /= (iPathTurns + 1);

														if (iValue > iBestValue)
														{
															iBestValue = iValue;
															eBestBuild = eBestTempBuild;
															pBestPlot = pLoopPlot;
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
		}
	}

	if (pBestPlot != NULL)
	{
		FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
		FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);

		return true;
	}

	return false;
}

bool CvUnitAI::AI_fortTerritory(bool bCanal, bool bAirbase)
{
	int iBestValue = 0;
	BuildTypes eBestBuild = NO_BUILD;
	CvPlot* pBestPlot = NULL;

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				if (pLoopPlot->getImprovementType() == NO_IMPROVEMENT)
				{
					int iValue = 0;
					iValue += bCanal ? kOwner.AI_getPlotCanalValue(pLoopPlot) : 0;
					iValue += bAirbase ? kOwner.AI_getPlotAirbaseValue(pLoopPlot) : 0;

					if (iValue > 0)
					{
						int iBestTempBuildValue = MAX_INT;
						BuildTypes eBestTempBuild = NO_BUILD;

						for (int iJ = 0; iJ < GC.getNumBuildInfos(); iJ++)
						{
							BuildTypes eBuild = ((BuildTypes)iJ);
							FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

							if (GC.getBuildInfo(eBuild).getImprovement() != NO_IMPROVEMENT)
							{
								if (GC.getImprovementInfo((ImprovementTypes)(GC.getBuildInfo(eBuild).getImprovement())).isActsAsCity())
								{
								    if (GC.getImprovementInfo((ImprovementTypes)(GC.getBuildInfo(eBuild).getImprovement())).getDefenseModifier() > 0)
								    {
                                        if (AI_canWW2Build(pLoopPlot, eBuild))
                                        {
                                            // WWII in the Pacific+ (Tigranes, build 33): kept apart from iValue. The stock code wrote it
                                            // over the military value of the place, so the nearest place always won.
                                            int iTempBuildValue = 10000 / (GC.getBuildInfo(eBuild).getTime() + 1);

                                            if (iTempBuildValue < iBestTempBuildValue)
                                            {
                                                iBestTempBuildValue = iTempBuildValue;
                                                eBestTempBuild = eBuild;
                                            }
                                        }
                                    }
								}
							}
						}

						if (eBestTempBuild != NO_BUILD)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								bool bValid = true;

								if (GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_LEAVE_FORESTS))
								{
									if (pLoopPlot->getFeatureType() != NO_FEATURE)
									{
										if (GC.getBuildInfo(eBestTempBuild).isFeatureRemove(pLoopPlot->getFeatureType()))
										{
											if (GC.getFeatureInfo(pLoopPlot->getFeatureType()).getYieldChange(YIELD_PRODUCTION) > 0)
											{
												bValid = false;
											}
										}
									}
								}

								if (bValid)
								{
									if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 3) == 0)
									{
										int iPathTurns;
										if (generatePath(pLoopPlot, 0, true, &iPathTurns))
										{
											iValue *= 1000;
											iValue /= (iPathTurns + 1);

											// WW2 build 32: a Fort that costs a worker its life only when no other place is nearly as good
											if (pLoopPlot->isWW2MalariaBuild(eBestTempBuild, getTeam()))
											{
												iValue /= 3;
											}

											if (iValue > iBestValue)
											{
												iBestValue = iValue;
												eBestBuild = eBestTempBuild;
												pBestPlot = pLoopPlot;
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

	if (pBestPlot != NULL)
	{
		FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
		FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);

		return true;
	}
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_improveBonus(int iMinValue, CvPlot** ppBestPlot, BuildTypes* peBestBuild, int* piBestValue)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	ImprovementTypes eImprovement;
	BuildTypes eBuild;
	BuildTypes eBestBuild;
	BuildTypes eBestTempBuild;
	BonusTypes eNonObsoleteBonus;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iBestTempBuildValue;
	int iBestResourceValue;
	int iI, iJ;
	bool bBestBuildIsRoute = false;

	bool bCanRoute;
	bool bIsConnected;

	iBestValue = 0;
	iBestResourceValue = 0;
	eBestBuild = NO_BUILD;
	pBestPlot = NULL;

	bCanRoute = canBuildRoute();

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE() && AI_plotValid(pLoopPlot))
		{
			bool bCanImprove = (pLoopPlot->area() == area());
			if (!bCanImprove)
			{
				if (DOMAIN_SEA == getDomainType() && pLoopPlot->isWater() && plot()->isAdjacentToArea(pLoopPlot->area()))
				{
					bCanImprove = true;
				}
			}

			// WWII in the Pacific+ (Tigranes, build 30): a Work Boat never sails to a resource in an enemy minefield it
			// can see. The long build 30 run lost 70 Work Boats this way: the boat sank on arrival and the port built
			// another for the same Fish, turn after turn.
			if (bCanImprove && getDomainType() == DOMAIN_SEA && isWW2KnownMinedAgainst(pLoopPlot, getTeam()))
			{
				bCanImprove = false;
			}

			if (bCanImprove)
			{
				eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());

				if (eNonObsoleteBonus != NO_BONUS)
				{
				    bIsConnected = pLoopPlot->isConnectedToCapital(getOwnerINLINE());
                    if ((pLoopPlot->getWorkingCity() != NULL) || (bIsConnected || bCanRoute))
                    {
                        eImprovement = pLoopPlot->getImprovementType();

                        bool bDoImprove = false;
                        
                        if (eImprovement == NO_IMPROVEMENT)
                        {
                            bDoImprove = true;
                        }
                        else if (GC.getImprovementInfo(eImprovement).isActsAsCity() || GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
                        {
                        	bDoImprove = false;
                        }
                        else if (eImprovement == (ImprovementTypes)(GC.getDefineINT("RUINS_IMPROVEMENT")))
                        {
                            bDoImprove = true;
                        }
                        else if (!GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_SAFE_AUTOMATION))
                        {
                        	bDoImprove = true;
                        }

                        iBestTempBuildValue = MAX_INT;
                        eBestTempBuild = NO_BUILD;

                        if (bDoImprove)
                        {
                            for (iJ = 0; iJ < GC.getNumBuildInfos(); iJ++)
                            {
                                eBuild = ((BuildTypes)iJ);

                                if (GC.getBuildInfo(eBuild).getImprovement() != NO_IMPROVEMENT)
                                {
                                    if (GC.getImprovementInfo((ImprovementTypes) GC.getBuildInfo(eBuild).getImprovement()).isImprovementBonusTrade(eNonObsoleteBonus) || (!pLoopPlot->isCityRadius() && GC.getImprovementInfo((ImprovementTypes) GC.getBuildInfo(eBuild).getImprovement()).isActsAsCity()))
                                    {
                                        if (AI_canWW2Build(pLoopPlot, eBuild))
                                        {
                                        	if ((pLoopPlot->getFeatureType() == NO_FEATURE) || !GC.getBuildInfo(eBuild).isFeatureRemove(pLoopPlot->getFeatureType()) || !GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_LEAVE_FORESTS))
                                        	{
												iValue = 10000;

												iValue /= (GC.getBuildInfo(eBuild).getTime() + 1);

												// XXX feature production???

												if (iValue < iBestTempBuildValue)
												{
													iBestTempBuildValue = iValue;
													eBestTempBuild = eBuild;
												}
                                        	}
                                        }
                                    }
                                }
                            }
                        }
                        if (eBestTempBuild == NO_BUILD)
                        {
                        	bDoImprove = false;
                        }

                        if ((eBestTempBuild != NO_BUILD) || (bCanRoute && !bIsConnected))
                        {
                        	if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								iValue = GET_PLAYER(getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus);
											
								if (bDoImprove)
								{
									eImprovement = (ImprovementTypes)GC.getBuildInfo(eBestTempBuild).getImprovement();
									FAssert(eImprovement != NO_IMPROVEMENT);
									//iValue += (GC.getImprovementInfo((ImprovementTypes) GC.getBuildInfo(eBestTempBuild).getImprovement()))
									iValue += 5 * pLoopPlot->calculateImprovementYieldChange(eImprovement, YIELD_FOOD, getOwnerINLINE(), false);
									iValue += 5 * pLoopPlot->calculateNatureYield(YIELD_FOOD, getTeam(), (pLoopPlot->getFeatureType() == NO_FEATURE) ? true : GC.getBuildInfo(eBestTempBuild).isFeatureRemove(pLoopPlot->getFeatureType()));
								}

								iValue += std::max(0, 100 * GC.getBonusInfo(eNonObsoleteBonus).getAIObjective());

								// WWII in the Pacific+ (Tigranes, build 36): uranium gives nothing before the reactor stands, so
								// the stock value is low and the mine would wait. Computer Japan mines and connects it first.
								static int iWW2Uranium = GC.getInfoTypeForString("BONUS_URANIUM", true);
								if (eNonObsoleteBonus == iWW2Uranium && GET_PLAYER(getOwnerINLINE()).AI_ww2JapanUranium() > 0)
								{
									iValue += 1000;
								}

								if (GET_PLAYER(getOwnerINLINE()).getNumTradeableBonuses(eNonObsoleteBonus) == 0)
								{
									iValue *= 2;
								}
								
								int iMaxWorkers = 1;
								if ((eBestTempBuild != NO_BUILD) && (!GC.getBuildInfo(eBestTempBuild).isKill()))
								{
									//allow teaming.
									iMaxWorkers = AI_calculatePlotWorkersNeeded(pLoopPlot, eBestTempBuild);
									if (getPathLastNode()->m_iData1 == 0)
									{
										iMaxWorkers = std::min((iMaxWorkers + 1) / 2, 1 + GET_PLAYER(getOwnerINLINE()).AI_baseBonusVal(eNonObsoleteBonus) / 20);
									}
								}
								
								if ((GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) < iMaxWorkers)
									&& (!bDoImprove || (pLoopPlot->getBuildTurnsLeft(eBestTempBuild, 0, 0) > (iPathTurns * 2 - 1))))
								{
									if (bDoImprove)
									{
										iValue *= 1000;
										
										if (atPlot(pLoopPlot))
										{
											iValue *= 3;
										}

										iValue /= (iPathTurns + 1);

										if (pLoopPlot->isCityRadius())
										{
											iValue *= 2;
										}

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											eBestBuild = eBestTempBuild;
											pBestPlot = pLoopPlot;
											bBestBuildIsRoute = false;
											iBestResourceValue = iValue;
										}
									}
									else
									{
										FAssert(bCanRoute && !bIsConnected);
										eImprovement = pLoopPlot->getImprovementType();
										if ((eImprovement != NO_IMPROVEMENT) && (GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus)))
										{
											iValue *= 1000;
											iValue /= (iPathTurns + 1);
											
											// WW2 build 32: a resource cut off by jungle must not hide the other jobs
											if (iValue > iBestValue && AI_connectPlot(pLoopPlot, 0, true))
											{
												iBestValue = iValue;
												eBestBuild = NO_BUILD;
												pBestPlot = pLoopPlot;
												bBestBuildIsRoute = true;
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
	
	if ((iBestValue < iMinValue) && (NULL != ppBestPlot))
	{
		FAssert(NULL != peBestBuild);
		FAssert(NULL != piBestValue);
		
		*ppBestPlot = pBestPlot;
		*peBestBuild = eBestBuild;
		*piBestValue = iBestResourceValue;
	}

	if (pBestPlot != NULL)
	{
		if (eBestBuild != NO_BUILD)
		{
			FAssertMsg(!bBestBuildIsRoute, "BestBuild should not be a route");
			FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");
			

			MissionTypes eBestMission = MISSION_MOVE_TO;
			
			if ((pBestPlot->getWorkingCity() == NULL) || !pBestPlot->getWorkingCity()->isConnectedToCapital())
			{
				eBestMission = MISSION_ROUTE_TO;
			}
			else
			{
				int iDistance = stepDistance(getX_INLINE(), getY_INLINE(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
				int iPathTurns;
				if (generatePath(pBestPlot, 0, false, &iPathTurns))
				{
					if (iPathTurns >= iDistance)
					{
						eBestMission = MISSION_ROUTE_TO;
					}
				}
			}

			eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);
			getGroup()->pushMission(eBestMission, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
			getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);

			return true;
		}
		else if (bBestBuildIsRoute)
		{
			if (AI_connectPlot(pBestPlot))
			{
				return true;
			}
			/*else
			{
				// the plot may be connected, but not connected to capital, if capital is not on same area, or if civ has no capital (like barbarians)
				FAssertMsg(false, "Expected that a route could be built to eBestPlot");
			}*/
		}
		else
		{
			FAssert(false);
		}
	}

	return false;
}

//returns true if a mission is pushed
//if eBuild is NO_BUILD, assumes a route is desired.
bool CvUnitAI::AI_improvePlot(CvPlot* pPlot, BuildTypes eBuild)
{
	FAssert(pPlot != NULL);
	
	if (eBuild != NO_BUILD)
	{
		FAssertMsg(eBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");
		
		eBuild = AI_betterPlotBuild(pPlot, eBuild);
		if (!atPlot(pPlot))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pPlot);
		}
		getGroup()->pushMission(MISSION_BUILD, eBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pPlot);

		return true;
	}
	else if (canBuildRoute())
	{
		if (AI_connectPlot(pPlot))
		{
			return true;
		}
	}
	
	return false;
	
}

BuildTypes CvUnitAI::AI_betterPlotBuild(CvPlot* pPlot, BuildTypes eBuild)
{
	FAssert(pPlot != NULL);
	FAssert(eBuild != NO_BUILD);
	bool bBuildRoute = false;
	bool bClearFeature = false;
	
	FeatureTypes eFeature = pPlot->getFeatureType();
	
	CvBuildInfo& kOriginalBuildInfo = GC.getBuildInfo(eBuild);
	
	if (kOriginalBuildInfo.getRoute() != NO_ROUTE)
	{
		return eBuild;
	}
	
	int iWorkersNeeded = AI_calculatePlotWorkersNeeded(pPlot, eBuild);
	
	if ((pPlot->getBonusType() == NO_BONUS) && (pPlot->getWorkingCity() != NULL))
	{
		iWorkersNeeded = std::max(1, std::min(iWorkersNeeded, pPlot->getWorkingCity()->AI_getWorkersHave()));
	}
	
	if (eFeature != NO_FEATURE)
	{
		CvFeatureInfo& kFeatureInfo = GC.getFeatureInfo(eFeature);
		if (kOriginalBuildInfo.isFeatureRemove(eFeature))
		{
			if ((kOriginalBuildInfo.getImprovement() == NO_IMPROVEMENT) || (!pPlot->isBeingWorked() || (kFeatureInfo.getYieldChange(YIELD_FOOD) + kFeatureInfo.getYieldChange(YIELD_PRODUCTION)) <= 0))
			{
				bClearFeature = true;
			}
		}
		
		if ((kFeatureInfo.getMovementCost() > 1) && (iWorkersNeeded > 1))
		{
			bBuildRoute = true;
		}
	}
	
	if (pPlot->getBonusType() != NO_BONUS)
	{
		bBuildRoute = true;
	}
	else if (pPlot->isHills())
	{
		if ((GC.getHILLS_EXTRA_MOVEMENT() > 0) && (iWorkersNeeded > 1))
		{
			bBuildRoute = true;
		}
	}
	
	if (pPlot->getRouteType() != NO_ROUTE)
	{
		bBuildRoute = false;
	}
	
	BuildTypes eBestBuild = NO_BUILD;
	int iBestValue = 0;
	for (int iBuild = 0; iBuild < GC.getNumBuildInfos(); iBuild++)
	{
		BuildTypes eBuild = ((BuildTypes)iBuild);
		CvBuildInfo& kBuildInfo = GC.getBuildInfo(eBuild);
		
		
		RouteTypes eRoute = (RouteTypes)kBuildInfo.getRoute();
		if ((bBuildRoute && (eRoute != NO_ROUTE)) || (bClearFeature && kBuildInfo.isFeatureRemove(eFeature)))
		{
			if (AI_canWW2Build(pPlot, eBuild))
			{
				int iValue = 10000;
				
				if (bBuildRoute && (eRoute != NO_ROUTE))
				{
					iValue *= (1 + GC.getRouteInfo(eRoute).getValue());
					iValue /= 2;
					
					if (pPlot->getBonusType() != NO_BONUS)
					{
						iValue *= 2;
					}
					
					if (pPlot->getWorkingCity() != NULL)
					{
						iValue *= 2 + iWorkersNeeded + ((pPlot->isHills() && (iWorkersNeeded > 1)) ? 2 * GC.getHILLS_EXTRA_MOVEMENT() : 0);
						iValue /= 3;
					}
					ImprovementTypes eImprovement = (ImprovementTypes)kOriginalBuildInfo.getImprovement();
					if (eImprovement != NO_IMPROVEMENT)
					{
						int iRouteMultiplier = ((GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eRoute, YIELD_FOOD)) * 100);
						iRouteMultiplier += ((GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eRoute, YIELD_PRODUCTION)) * 100);
						iRouteMultiplier += ((GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eRoute, YIELD_COMMERCE)) * 60);
						iValue *= 100 + iRouteMultiplier;
						iValue /= 100;
					}
					
					int iPlotGroupId = -1;
					for (int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
					{
						CvPlot* pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iDirection);
						if (pLoopPlot != NULL)
						{
							if (pPlot->isRiver() || (pLoopPlot->getRouteType() != NO_ROUTE))
							{
								CvPlotGroup* pLoopGroup = pLoopPlot->getPlotGroup(getOwnerINLINE());
								if (pLoopGroup != NULL)
								{
									if (pLoopGroup->getID() != -1)
									{
										if (pLoopGroup->getID() != iPlotGroupId)
										{
											//This plot bridges plot groups, so route it.
											iValue *= 4;
											break;
										}
										else
										{
											iPlotGroupId = pLoopGroup->getID();
										}
									}
								}
							}
						}
					}	
				}

				iValue /= (kBuildInfo.getTime() + 1);

				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					eBestBuild = eBuild;
				}
			}
		}
	}
	
	if (eBestBuild == NO_BUILD)
	{
		return eBuild;
	}
	return eBestBuild;	
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_connectBonus(bool bTestTrade)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	BonusTypes eNonObsoleteBonus;
	int iI;

	// XXX how do we make sure that we can build roads???

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());

				if (eNonObsoleteBonus != NO_BONUS)
				{
					if (!(pLoopPlot->isConnectedToCapital()))
					{
						if (!bTestTrade || ((pLoopPlot->getImprovementType() != NO_IMPROVEMENT) && (GC.getImprovementInfo(pLoopPlot->getImprovementType()).isImprovementBonusTrade(eNonObsoleteBonus))))
						{
							if (AI_connectPlot(pLoopPlot))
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


// Returns true if a mission was pushed...
bool CvUnitAI::AI_connectCity()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	int iLoop;

	// XXX how do we make sure that we can build roads???

    pLoopCity = plot()->getWorkingCity();
    if (pLoopCity != NULL)
    {
        if (AI_plotValid(pLoopCity->plot()))
        {
            if (!(pLoopCity->isConnectedToCapital()))
            {
                if (AI_connectPlot(pLoopCity->plot(), 1))
                {
                    return true;
                }
            }
        }
    }

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (!(pLoopCity->isConnectedToCapital()))
			{
				if (AI_connectPlot(pLoopCity->plot(), 1))
				{
					return true;
				}
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_routeCity()
{
	PROFILE_FUNC();

	CvCity* pRouteToCity;
	CvCity* pLoopCity;
	int iLoop;

	FAssert(canBuildRoute());

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			pRouteToCity = pLoopCity->AI_getRouteToCity();

			if (pRouteToCity != NULL)
			{
				// WW2 build 32: look first whether there is a road to build between the two cities, a short jungle gap included
				int iWW2Jungle = 0;
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)) && pLoopCity->area() == area() && AI_hasWW2RouteWork(pLoopCity->plot(), pRouteToCity->plot(), MOVE_SAFE_TERRITORY, &iWW2Jungle, true))
				{
					if (generatePath(pLoopCity->plot(), MOVE_SAFE_TERRITORY, true))
					{
						if (!(pRouteToCity->plot()->isVisibleEnemyUnit(this)))
						{
							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pRouteToCity->plot(), MISSIONAI_BUILD, getGroup()) == 0)
							{
								if (generatePath(pRouteToCity->plot(), MOVE_SAFE_TERRITORY, true))
								{
									getGroup()->pushMission(MISSION_ROUTE_TO, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pRouteToCity->plot());
									getGroup()->pushMission(MISSION_ROUTE_TO, pRouteToCity->getX_INLINE(), pRouteToCity->getY_INLINE(), MOVE_SAFE_TERRITORY | iWW2Jungle, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pRouteToCity->plot());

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


// Returns true if a mission was pushed...
bool CvUnitAI::AI_routeTerritory(bool bImprovementOnly)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	ImprovementTypes eImprovement;
	RouteTypes eBestRoute;
	bool bValid;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI, iJ;

	// XXX how do we make sure that we can build roads???

	FAssert(canBuildRoute());

	iBestValue = 0;
	pBestPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				eBestRoute = GET_PLAYER(getOwnerINLINE()).getBestRoute(pLoopPlot);

				if (eBestRoute != NO_ROUTE)
				{
					if (eBestRoute != pLoopPlot->getRouteType())
					{
						if (bImprovementOnly)
						{
							bValid = false;

							eImprovement = pLoopPlot->getImprovementType();

							if (eImprovement != NO_IMPROVEMENT)
							{
								for (iJ = 0; iJ < NUM_YIELD_TYPES; iJ++)
								{
									if (GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eBestRoute, iJ) > 0)
									{
										bValid = true;
										break;
									}
								}
							}
						}
						else
						{
							bValid = true;
						}

						// WW2 build 32: automated workers skip jungle roads
						if (bValid && getGroup()->getBestBuildRoute(pLoopPlot) == NO_ROUTE)
						{
							bValid = false;
						}

						if (bValid)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 1) == 0)
								{
									if (generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns))
									{
										iValue = 10000;

										iValue /= (iPathTurns + 1);

										if (iValue > iBestValue)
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
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pBestPlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_travelToUpgradeCity()
{
	// is there a city which can upgrade us?
	CvCity* pUpgradeCity = getUpgradeCity(/*bSearch*/ true);
	if (pUpgradeCity != NULL)
	{
		// cache some stuff
		CvPlot* pPlot = plot();
		bool bSeaUnit = (getDomainType() == DOMAIN_SEA);
		bool bCanAirliftUnit = (getDomainType() == DOMAIN_LAND);
		bool bShouldSkipToUpgrade = (getDomainType() != DOMAIN_AIR);

		// if we at the upgrade city, stop, wait to get upgraded
		if (pUpgradeCity->plot() == pPlot)
		{
			if (!bShouldSkipToUpgrade)
			{
				return false;
			}
			
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}

		if (DOMAIN_AIR == getDomainType())
		{
			FAssert(!atPlot(pUpgradeCity->plot()));
			getGroup()->pushMission(MISSION_MOVE_TO, pUpgradeCity->getX_INLINE(), pUpgradeCity->getY_INLINE());
			return true;
		}

		// find the closest city
		CvCity* pClosestCity = pPlot->getPlotCity();
		bool bAtClosestCity = (pClosestCity != NULL);
		if (pClosestCity == NULL)
		{
			pClosestCity = pPlot->getWorkingCity();
		}
		if (pClosestCity == NULL)
		{
			pClosestCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), NO_PLAYER, getTeam(), true, bSeaUnit);
		}

		// can we path to the upgrade city?
		int iUpgradeCityPathTurns;
		CvPlot* pThisTurnPlot = NULL;
		bool bCanPathToUpgradeCity = generatePath(pUpgradeCity->plot(), 0, true, &iUpgradeCityPathTurns);
		if (bCanPathToUpgradeCity)
		{
			pThisTurnPlot = getPathEndTurnPlot();
		}
		
		// if we close to upgrade city, head there 
		if (NULL != pThisTurnPlot && NULL != pClosestCity && (pClosestCity == pUpgradeCity || iUpgradeCityPathTurns < 4))
		{
			FAssert(!atPlot(pThisTurnPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pThisTurnPlot->getX_INLINE(), pThisTurnPlot->getY_INLINE());
			return true;
		}
		
		// check for better airlift choice
		if (bCanAirliftUnit && NULL != pClosestCity && pClosestCity->getMaxAirlift() > 0)
		{
			// if we at the closest city, then do the airlift, or wait
			if (bAtClosestCity)
			{
				// can we do the airlift this turn?
				if (canAirliftAt(pClosestCity->plot(), pUpgradeCity->getX_INLINE(), pUpgradeCity->getY_INLINE()))
				{
					getGroup()->pushMission(MISSION_AIRLIFT, pUpgradeCity->getX_INLINE(), pUpgradeCity->getY_INLINE());
					return true;
				}
				// wait to do it next turn
				else
				{
					getGroup()->pushMission(MISSION_SKIP);
					return true;
				}
			}
			
			int iClosestCityPathTurns;
			CvPlot* pThisTurnPlotForAirlift = NULL;
			bool bCanPathToClosestCity = generatePath(pClosestCity->plot(), 0, true, &iClosestCityPathTurns);
			if (bCanPathToClosestCity)
			{
				pThisTurnPlotForAirlift = getPathEndTurnPlot();
			}
			
			// is the closest city closer pathing? If so, move toward closest city
			if (NULL != pThisTurnPlotForAirlift && (!bCanPathToUpgradeCity || iClosestCityPathTurns < iUpgradeCityPathTurns))
			{
				FAssert(!atPlot(pThisTurnPlotForAirlift));
				getGroup()->pushMission(MISSION_MOVE_TO, pThisTurnPlotForAirlift->getX_INLINE(), pThisTurnPlotForAirlift->getY_INLINE());
				return true;
			}
		}
		
		// did not have better airlift choice, go ahead and path to the upgrade city
		if (NULL != pThisTurnPlot)
		{
			FAssert(!atPlot(pThisTurnPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pThisTurnPlot->getX_INLINE(), pThisTurnPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_retreatToCity(bool bPrimary, bool bAirlift, int iMaxPath)
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot = NULL;
	int iPathTurns;
	int iValue;
	int iBestValue = MAX_INT;
	int iPass;
	int iLoop;
	int iCurrentDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot());

	pCity = plot()->getPlotCity();


	if (0 == iCurrentDanger)
	{
		if (pCity != NULL)
		{
			if (pCity->getOwnerINLINE() == getOwnerINLINE())
			{
				if (!bPrimary || GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pCity->area()))
				{
					if (!bAirlift || (pCity->getMaxAirlift() > 0))
					{
						if (!(pCity->plot()->isVisibleEnemyUnit(this)))
						{
							getGroup()->pushMission(MISSION_SKIP);
							return true;
						}
					}
				}
			}
		}
	}

	for (iPass = 0; iPass < 4; iPass++)
	{
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (AI_plotValid(pLoopCity->plot()))
			{
				if (!bPrimary || GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pLoopCity->area()))
				{
					if (!bAirlift || (pLoopCity->getMaxAirlift() > 0))
					{
						if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
						{
							if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), ((iPass > 1) ? MOVE_IGNORE_DANGER : 0), true, &iPathTurns))
							{
								if (iPathTurns <= ((iPass == 2) ? 1 : iMaxPath))
								{
									if ((iPass > 0) || (getGroup()->canFight() || GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopCity->plot()) < iCurrentDanger))
									{
										iValue = iPathTurns;
										
										if (AI_getUnitAIType() == UNITAI_SETTLER_SEA)
										{
											iValue *= 1 + std::max(0, GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(pLoopCity->area(), UNITAI_SETTLE) - GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(pLoopCity->area(), UNITAI_SETTLER_SEA));
										}

										if (iValue < iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											FAssert(!atPlot(pBestPlot));
										}
									}
								}
							}
						}
					}
				}
			}
		}

		if (pBestPlot != NULL)
		{
			break;
		}
		else if (iPass == 0)
		{
			if (pCity != NULL)
			{
				if (pCity->getOwnerINLINE() == getOwnerINLINE())
				{
					if (!bPrimary || GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pCity->area()))
					{
						if (!bAirlift || (pCity->getMaxAirlift() > 0))
						{
							if (!(pCity->plot()->isVisibleEnemyUnit(this)))
							{
								getGroup()->pushMission(MISSION_SKIP);
								return true;
							}
						}
					}
				}
			}
		}

		if (getGroup()->alwaysInvisible())
		{
			break;
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), ((iPass > 0) ? MOVE_IGNORE_DANGER : 0));
		return true;
	}

	if (pCity != NULL)
	{
		if (pCity->getTeam() == getTeam())
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_pickup(UnitAITypes eUnitAI)
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestPickupPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	FAssert(cargoSpace() > 0);
	if (0 == cargoSpace())
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	// WW2 build 21 (US assist 2): a transport took troops only from a city that keeps enough defenders without
	// them. Bora Bora had no Garrison, so no US transport ever came for the 24 units flown there. An AI US
	// transport now also picks up in an undefended city that sees no enemy within 2 tiles.
	bool bUSPickup = (AI_getUnitAIType() == UNITAI_ASSAULT_SEA && GET_PLAYER(getOwnerINLINE()).AI_isWW2America());

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pCity->plot()->plotCount(PUF_isUnitAIType, eUnitAI, -1, getOwnerINLINE()) > 0)
			{
				if ((AI_getUnitAIType() != UNITAI_ASSAULT_SEA) || pCity->AI_isDefended(-1) || (bUSPickup && GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pCity->plot(), 2) == 0))
				{
					getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_PICKUP, pCity->plot());
					return true;
				}
			}
		}
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestPickupPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (bUSPickup && GET_PLAYER(getOwnerINLINE()).AI_ww2IsUSMainland(pLoopCity) && GET_PLAYER(getOwnerINLINE()).AI_ww2USTransportRole(this) == 2)
			{
				continue; // build 27d: AI US front Liberty ships never sail back to the mainland; shuttles bring the troops
			}
			if ((AI_getUnitAIType() != UNITAI_ASSAULT_SEA) || pLoopCity->AI_isDefended(-1) || (bUSPickup && pLoopCity->plot()->plotCount(PUF_isUnitAIType, eUnitAI, -1, getOwnerINLINE()) > 0 && GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopCity->plot(), 2) == 0))
			{
				int iCount = pLoopCity->plot()->plotCount(PUF_isUnitAIType, eUnitAI, -1, getOwnerINLINE(), NO_TEAM, PUF_isFiniteRange);
				iValue = iCount * 10;
				
				if (pLoopCity->getProductionUnitAI() == eUnitAI)
				{
					CvUnitInfo& kUnitInfo = GC.getUnitInfo(pLoopCity->getProductionUnit());
					if ((kUnitInfo.getDomainType() != DOMAIN_AIR) || kUnitInfo.getAirRange() > 0)
					{
						iValue++;
						iCount++;
					}
				}

				if (iValue > 0)
				{
					iValue += pLoopCity->getPopulation();

					if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_PICKUP, getGroup()) < ((iCount + (cargoSpace() - 1)) / cargoSpace()))
						{
							if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
							{
								iValue *= 1000;

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = pLoopCity->plot();
									pBestPickupPlot = pLoopCity->plot();
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestPickupPlot != NULL))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_PICKUP, pBestPickupPlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_airOffensiveCity()
{
	PROFILE_FUNC();

	CvCity* pNearestEnemyCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iI;

	FAssert(canAirAttack() || nukeRange() >= 0);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->isCity(true, getTeam()))
		{
			// build 32: the cities of Vichy France are bases for its master too (Saigon's bombers)
			bool bWW2Indochina = (pLoopPlot->getPlotCity() != NULL && GET_PLAYER(pLoopPlot->getOwnerINLINE()).isWW2VichyVassal()
				&& GET_TEAM(pLoopPlot->getTeam()).isVassal(getTeam()));
			if (pLoopPlot->getTeam() == getTeam() || bWW2Indochina) // XXX team???
			{
				CvCity* pLoopCity = pLoopPlot->getPlotCity();
				bool bValid = false;
				
				int iAirBaseValue = (pLoopCity != NULL) ? 0 : GET_PLAYER(getOwnerINLINE()).AI_getPlotAirbaseValue(pLoopPlot);
				iAirBaseValue /= 6;
				// build 32: planes catch malaria in a jungle Fort, so it counts for less as a base (build 33: a quarter, was half)
				if (pLoopCity == NULL && pLoopPlot->getFeatureType() != NO_FEATURE && GC.getFeatureInfo(pLoopPlot->getFeatureType()).getTurnDamage() > 0)
				{
					iAirBaseValue /= 4;
				}
				
				int iDefenders = pLoopPlot->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE());
				if (bWW2Indochina) // the French garrison counts too
				{
					iDefenders += pLoopPlot->plotCount(PUF_canDefend, -1, -1, pLoopPlot->getOwnerINLINE());
				}
				
				if (pLoopCity != NULL)
				{
					if (iDefenders > 2)
					{
						bValid = true;
						if (!pLoopCity->AI_isDanger())
						{
							iDefenders += 2;
						}
					}				
				}
				else if (iAirBaseValue > 0)
				{
					bValid = true;
				}
				

				
				if (bValid)
				{
					if (atPlot(pLoopPlot) || canMoveInto(pLoopPlot))
					{
						// XXX is in danger?
						iValue = iAirBaseValue;
						if (pLoopCity != NULL)
						{
							iValue = (pLoopCity->getPopulation() + 20);
							iValue += pLoopCity->AI_cityThreat();
						}

						if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
						{
							iValue *= 3;
							iValue /= 2;
						}
					
						iValue *= 1000;

						if (pLoopPlot->getWW2Radiation() > 0) // build 36: planes sicken here and never heal
						{
							iValue /= 4;
						}

						pNearestEnemyCity = GC.getMapINLINE().findCity(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), NO_PLAYER, NO_TEAM, false, false, getTeam());

						if (pNearestEnemyCity != NULL)
						{
							int iDistance = plotDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), pNearestEnemyCity->getX_INLINE(), pNearestEnemyCity->getY_INLINE());
							if (iDistance > airRange())
							{
								iValue /= 10 * (2 + airRange());
							}
							else
							{
								iValue /= 2 + iDistance;
							}
						}
						
						int iAttackAirCount = pLoopPlot->plotCount(PUF_canAirAttack, -1, -1, NO_PLAYER, getTeam());
						iAttackAirCount += 2 * pLoopPlot->plotCount(PUF_isUnitAIType, UNITAI_ICBM, -1, NO_PLAYER, getTeam());
						if (atPlot(pLoopPlot))
						{
							iAttackAirCount += canAirAttack() ? -1 : 0;
							iAttackAirCount += (nukeRange() >= 0) ? -2 : 0;
						}
						
						
						if (iAttackAirCount <= iDefenders)
						{
							if (iValue > iBestValue)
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

	if (pBestPlot != NULL)
	{
		if (!atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_airDefensiveCity()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	FAssert(getDomainType() == DOMAIN_AIR);
	FAssert(canAirDefend());

	if (canAirDefend())
	{
		pCity = plot()->getPlotCity();

		if (pCity != NULL)
		{
			if (pCity->getOwnerINLINE() == getOwnerINLINE())
			{
				if (!(pCity->AI_isAirDefended(-1)))
				{
					getGroup()->pushMission(MISSION_AIRPATROL);
					return true;
				}
			}
			// build 32: up to 2 of Japan's fighters fly patrol over each city of Vichy France
			else if (GET_PLAYER(pCity->getOwnerINLINE()).isWW2VichyVassal() && GET_TEAM(pCity->getTeam()).isVassal(getTeam())
				&& plot()->plotCount(PUF_canAirDefend, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isDomainType, DOMAIN_AIR) <= 2)
			{
				getGroup()->pushMission(MISSION_AIRPATROL);
				return true;
			}
		}
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (canAirDefend(pLoopCity->plot()))
		{
			if (!(pLoopCity->AI_isAirDefended()))
			{
				if (!atPlot(pLoopCity->plot()) && canMoveInto(pLoopCity->plot()))
				{
					iValue = pLoopCity->getPopulation() + pLoopCity->AI_cityThreat();
					if (pLoopCity->plot()->getWW2Radiation() > 0) // build 36: pilots get sick there
					{
						iValue = (iValue + 3) / 4;
					}

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopCity->plot();
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_airCarrier()
{
	PROFILE_FUNC();

	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getCargo() > 0)
	{
		return false;
	}

	if (isCargo())
	{
		if (canAirDefend())
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
	}

	iBestValue = 0;
	pBestUnit = NULL;

	for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		// WWII in the Pacific+ (build 30): a plane flies at most its air range in one move, so a carrier beyond it cannot
		// be reached this turn (the order failed and the plane was updated again and again: 306 loop-guard stops)
		if (!isHuman() && getDomainType() == DOMAIN_AIR && airRange() > 0
			&& plotDistance(getX_INLINE(), getY_INLINE(), pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE()) > airRange())
		{
			continue;
		}
		if (canLoadUnit(pLoopUnit, pLoopUnit->plot()))
		{
			iValue = 10;

			if (!(pLoopUnit->plot()->isCity()))
			{
				iValue += 20;
			}

			if (pLoopUnit->plot()->isOwned())
			{
				if (isEnemy(pLoopUnit->plot()->getTeam(), pLoopUnit->plot()))
				{
					iValue += 20;
				}
			}
			else
			{
				iValue += 10;
			}

			iValue /= (pLoopUnit->getCargo() + 1);

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestUnit = pLoopUnit;
			}
		}
	}

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			setTransportUnit(pBestUnit); // XXX is this dangerous (not pushing a mission...) XXX air units?
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestUnit->getX_INLINE(), pBestUnit->getY_INLINE());
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_missileLoad(UnitAITypes eTargetUnitAI, int iMaxOwnUnitAI, bool bStealthOnly)
{
	PROFILE_FUNC();

	CvUnit* pBestUnit = NULL;
	int iBestValue = 0;
	int iLoop;
	CvUnit* pLoopUnit;
	for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		if (!bStealthOnly || pLoopUnit->getInvisibleType() != NO_INVISIBLE)
		{
			if (pLoopUnit->AI_getUnitAIType() == eTargetUnitAI)
			{
				if ((iMaxOwnUnitAI == -1) || (pLoopUnit->getUnitAICargo(AI_getUnitAIType()) <= iMaxOwnUnitAI))
				{
					if (canLoadUnit(pLoopUnit, pLoopUnit->plot()))
					{
						int iValue = 100;
						
						iValue += GC.getGame().getSorenRandNum(100, "AI missile load");

						iValue *= 1 + pLoopUnit->getCargo();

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

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			setTransportUnit(pBestUnit); // XXX is this dangerous (not pushing a mission...) XXX air units?
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestUnit->getX_INLINE(), pBestUnit->getY_INLINE());
			setTransportUnit(pBestUnit);
			return true;
		}
	}

	return false;	
	
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_airStrike()
{
	PROFILE_FUNC();

	CvUnit* pDefender;
	CvUnit* pInterceptor;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iDamage;
	int iPotentialAttackers;
	int iInterceptProb;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = airRange();

	iBestValue = (isSuicide() && m_pUnitInfo->getProductionCost() > 0) ? (5 * m_pUnitInfo->getProductionCost()) / 6 : 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (canMoveInto(pLoopPlot, true))
				{
					iValue = 0;
					iPotentialAttackers = GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pLoopPlot);
					if (pLoopPlot->isCity())
					{
						iPotentialAttackers += GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ASSAULT, getGroup(), 1) * 2;							
					}
					if (pLoopPlot->isWater() || (iPotentialAttackers > 0) || pLoopPlot->isAdjacentTeam(getTeam()))
					{
						pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);

						FAssert(pDefender != NULL);
						FAssert(pDefender->canDefend());

						// XXX factor in air defenses...

						iDamage = airCombatDamage(pDefender);

						// WW2 build 29: value a kill like a full hit plus a bonus, so the AI finishes units off. Build 35: the damage
						// under airStrike's own rules (no air combat limit, the floors), so a kill counts for ships and troops alike
						{
							int iNewDamage = getWW2AirStrikeNewDamage(pDefender, iDamage, this);
							iValue = std::max(0, iNewDamage - pDefender->getDamage());
							if (iNewDamage >= pDefender->maxHitPoints())
							{
								iValue += 50;
							}
						}

						iValue += ((((iDamage * collateralDamage()) / 100) * std::min((pLoopPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits())) / 2);

						iValue *= (3 + iPotentialAttackers);
						iValue /= 4;

						pInterceptor = bestInterceptor(pLoopPlot);

						if (pInterceptor != NULL)
						{
							iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

							iInterceptProb *= std::max(0, (100 - evasionProbability()));
							iInterceptProb /= 100;

							iValue *= std::max(0, 100 - iInterceptProb / 2);
							iValue /= 100;
						}
						
						if (pLoopPlot->isWater())
						{
							iValue *= 3;
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

bool CvUnitAI::AI_airBombPlots()
{
	PROFILE_FUNC();

	CvUnit* pInterceptor;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iInterceptProb;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = airRange();

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (!pLoopPlot->isCity() && pLoopPlot->isOwned() && pLoopPlot != plot() && !isWW2AIKeepImprovement(pLoopPlot->getImprovementType())) // WW2 build 19: keep Oil Wells
				{
					if (canAirBombAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						iValue = 0;

						if (pLoopPlot->getBonusType(pLoopPlot->getTeam()) != NO_BONUS)
						{
							iValue += AI_pillageValue(pLoopPlot, 15);
							
/*************************************************************************************************/
/**AI route bombing value                     12/01/10                            NotSoGood      */
/**                                                                                              */
/**                                                                                              */
/*************************************************************************************************/
							iValue += GC.getGameINLINE().getSorenRandNum(5, "AI Air Bomb");

							if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT && GC.getDefineINT("ROUTE_BOMBING_ENABLE"))
							{
								iValue += AI_pillageValue(pLoopPlot, 0);

								if (!pLoopPlot->isRiverNetwork(pLoopPlot->getTeam()) && pLoopPlot->getRouteType() != NO_ROUTE)
								{
									iValue += GC.getGameINLINE().getSorenRandNum(10, "AI Air Bomb");
								}
							}
						}
						else if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT && GC.getDefineINT("ROUTE_BOMBING_ENABLE"))
						{
							iValue += AI_pillageValue(pLoopPlot, 0);
						}
						else if (pLoopPlot->getRouteType() != NO_ROUTE)
						{
							//Loops the nearby plots to calculate if you should bomb the plot
							for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
							{
								CvPlot* pCheckPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), (DirectionTypes)iI);
								
								if (pCheckPlot != NULL && !pCheckPlot->isWater())
								{
									// WWII in the Pacific+: DCM 2.6 used the neighbouring tile's own team here, which is "no team" for a tile
									// outside every border; the game then read team data at position -1 and could crash. Use the
									// bombed tile's owner instead (always a real team here), whose road network is being judged.
									if(pCheckPlot->isTradeNetworkConnected(pCheckPlot, pLoopPlot->getTeam()))
									{
										if (!pCheckPlot->isRiverNetwork(pLoopPlot->getTeam()))
										{
											if (pCheckPlot->getBonusType() != NO_BONUS)
											{
												iValue += 1;
												if(pCheckPlot->getImprovementType() != NO_IMPROVEMENT)
												{
													iValue += 1;
												}
											}
										}
									}
								}
							}
						}
						if (isSuicide())
/*************************************************************************************************/
/**AI route bombing value                    END                                                 */
/*************************************************************************************************/
						{
							//This should only be reached when the unit is desperate to die
							iValue += AI_pillageValue(pLoopPlot);
							// Guided missiles lean towards destroying resource-producing tiles as opposed to improvements like Towns
							if (pLoopPlot->getBonusType(pLoopPlot->getTeam()) != NO_BONUS)
							{
								//and even more so if it's a resource
								iValue += GET_PLAYER(pLoopPlot->getOwnerINLINE()).AI_bonusVal(pLoopPlot->getBonusType(pLoopPlot->getTeam()));
							}
						}

						// WW2 build 30: a bomb only touches a Fort or Radar Station (not its road) and destroys it 5 or 10 times
						// in 100, so such a tile is worth that share of its value: the AI goes for better targets first
						int iWW2Chance = getWW2AirBombDestroyChance(pLoopPlot->getImprovementType());
						if (iWW2Chance >= 0)
						{
							iValue = (iValue * iWW2Chance) / 100;
						}

						if (iValue > 0)
						{

							pInterceptor = bestInterceptor(pLoopPlot);

							if (pInterceptor != NULL)
							{
								iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

								iInterceptProb *= std::max(0, (100 - evasionProbability()));
								iInterceptProb /= 100;

								iValue *= std::max(0, 100 - iInterceptProb / 2);
								iValue /= 100;
							}

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
								FAssert(!atPlot(pBestPlot));
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}	


bool CvUnitAI::AI_airBombDefenses()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvUnit* pInterceptor;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPotentialAttackers;
	int iInterceptProb;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = airRange();

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				pCity = pLoopPlot->getPlotCity();
				if (pCity != NULL)
				{
					iValue = 0;

					// WWII in the Pacific+ (Tigranes, build 35): the AI flew the general airbomb here, which under DCM only rolls
					// for population; Airbomb Defenses (MISSION_AIRBOMB1) is the mission that lowers a city's defenses
					int iWW2Cut = getWW2DefenseRaidCut(pLoopPlot);
					if (iWW2Cut > 0)
					{
						iPotentialAttackers = GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pLoopPlot);
						iPotentialAttackers += std::max(0, GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCity->plot(), NO_MISSIONAI, getGroup(), 2) - 4);

						if (iPotentialAttackers > 1)
						{
							iValue += iWW2Cut;

							iValue *= 4 + iPotentialAttackers;

							if (pCity->AI_isDanger())
							{
								iValue *= 2;
							}

							if (pCity == pCity->area()->getTargetCity(getOwnerINLINE()))
							{
								iValue *= 2;
							}
						}
						
						if (iValue > 0)
						{
							pInterceptor = bestInterceptor(pLoopPlot);

							if (pInterceptor != NULL)
							{
								iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

								iInterceptProb *= std::max(0, (100 - evasionProbability()));
								iInterceptProb /= 100;

								iValue *= std::max(0, 100 - iInterceptProb / 2);
								iValue /= 100;
							}

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
								FAssert(!atPlot(pBestPlot));
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRBOMB1, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;	
	
}

bool CvUnitAI::AI_exploreAir()
{
	PROFILE_FUNC();
	
	CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());
	int iLoop;
	CvCity* pLoopCity;
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive() && !GET_PLAYER((PlayerTypes)iI).isBarbarian())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
				{
					if (!pLoopCity->isVisible(getTeam(), false))
					{
						if (canReconAt(plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
						{
							int iValue = 1 + GC.getGame().getSorenRandNum(15, "AI explore air");
							if (isEnemy(GET_PLAYER((PlayerTypes)iI).getTeam()))
							{
								iValue += 10;
								iValue += std::min(10,  pLoopCity->area()->getNumAIUnits(getOwnerINLINE(), UNITAI_ATTACK_CITY));
								iValue += 10 * kPlayer.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_ASSAULT);
							}
							
							iValue *= plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
							
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();								
							}
						}
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_RECON, pBestPlot->getX(), pBestPlot->getY());
		return true;
	}
	
	return false;	
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_nuke()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvCity* pBestCity;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	pBestCity = NULL;

	iBestValue = 0;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive() && !GET_PLAYER((PlayerTypes)iI).isBarbarian())
		{
			if (isEnemy(GET_PLAYER((PlayerTypes)iI).getTeam()))
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_getAttitude((PlayerTypes)iI) == ATTITUDE_FURIOUS)
				{
					for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
					{
						if (canNukeAt(plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
						{
							iValue = AI_nukeValue(pLoopCity);

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestCity = pLoopCity;
								FAssert(pBestCity->getTeam() != getTeam());
							}
						}
					}
				}
			}
		}
	}

	if (pBestCity != NULL)
	{
		getGroup()->pushMission(MISSION_NUKE, pBestCity->getX_INLINE(), pBestCity->getY_INLINE());
		return true;
	}

	return false;
}

bool CvUnitAI::AI_nukeRange(int iRange)
{
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	// Tigran, 22 Dec 2026: no atomic bombs on fleets outside the home islands. Enemy ships add nothing to a target's value
	// unless they lie in a port of the home islands.
	CvArea* pWW2Home = ww2NukeHomeArea();
	for (int iDX = -(iRange); iDX <= iRange; iDX++)
	{
		for (int iDY = -(iRange); iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			
			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->isCity() && ww2NukeCityTooSmall(pLoopPlot->getPlotCity(), getTeam())) // build 32
				{
					continue;
				}
				if (canNukeAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
				{
					int iValue = -99;
					
					for (int iDX2 = -(nukeRange()); iDX2 <= nukeRange(); iDX2++)
					{
						for (int iDY2 = -(nukeRange()); iDY2 <= nukeRange(); iDY2++)
						{
							CvPlot* pLoopPlot2 = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iDX2, iDY2);

							if (pLoopPlot2 != NULL)
							{
								int iEnemyCount = 0;
								int iTeamCount = 0;
								int iNeutralCount = 0;
								int iDamagedEnemyCount = 0;
								
								CLLNode<IDInfo>* pUnitNode;
								CvUnit* pLoopUnit;
								pUnitNode = pLoopPlot2->headUnitNode();
								while (pUnitNode != NULL)
								{
									pLoopUnit = ::getUnit(pUnitNode->m_data);
									pUnitNode = pLoopPlot2->nextUnitNode(pUnitNode);
									
									if (!pLoopUnit->isNukeImmune())
									{
										if (pLoopUnit->getTeam() == getTeam())
										{
											iTeamCount++;
										}
										else if (!pLoopUnit->isInvisible(getTeam(), false))
										{
											if (isEnemy(pLoopUnit->getTeam()))
											{
												if (pWW2Home != NULL && pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopPlot2->area() != pWW2Home)
												{
													continue;
												}
												iEnemyCount++;
												if (pLoopUnit->getDamage() * 2 > pLoopUnit->maxHitPoints())
												{
													iDamagedEnemyCount++;
												}
											}
											else
											{
												iNeutralCount++;
											}
										}
									}
								}
								
								iValue += (iEnemyCount + iDamagedEnemyCount) * (pLoopPlot2->isWater() ? 25 : 12);
								iValue -= iTeamCount * 15;
								iValue -= iNeutralCount * 20;
								
								
								int iMultiplier = 1;
								if (pLoopPlot2->getTeam() == getTeam())
								{
									iMultiplier = -2;
								}
								else if (isEnemy(pLoopPlot2->getTeam()))
								{
									iMultiplier = 1;
								}
								else if (!pLoopPlot2->isOwned())
								{
									iMultiplier = 0;
								}
								else
								{
									iMultiplier = -10;
								}
								
								if (pLoopPlot2->getImprovementType() != NO_IMPROVEMENT)
								{
									iValue += iMultiplier * 10;
								}

								if (pLoopPlot2->getBonusType() != NO_BONUS)
								{
									iValue += iMultiplier * 20;
								}
								
								if (pLoopPlot2->isCity())
								{
									iValue += std::max(0, iMultiplier * (-20 + 15 * pLoopPlot2->getPlotCity()->getPopulation()));
								}
							}
						}
					}
					
					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_NUKE, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	
	return false;
}

bool CvUnitAI::AI_trade(int iValueThreshold)
{
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestTradePlot;

	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;


	iBestValue = 0;
	pBestPlot = NULL;
	pBestTradePlot = NULL;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
			{
				if (AI_plotValid(pLoopCity->plot()))
				{
                    if (getTeam() != pLoopCity->getTeam())
				    {
                        iValue = getTradeGold(pLoopCity->plot());

                        if ((iValue >= iValueThreshold) && canTrade(pLoopCity->plot(), true))
                        {
                            if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
                            {
                                if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
                                {
                                    FAssert(iPathTurns > 0);

                                    iValue /= (4 + iPathTurns);

                                    if (iValue > iBestValue)
                                    {
                                        iBestValue = iValue;
                                        pBestPlot = getPathEndTurnPlot();
                                        pBestTradePlot = pLoopCity->plot();
                                    }
                                }

                            }
                        }
				    }
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestTradePlot != NULL))
	{
		if (atPlot(pBestTradePlot))
		{
			getGroup()->pushMission(MISSION_TRADE);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_infiltrate()
{
	CvCity* pLoopCity;
	CvPlot* pBestPlot;

	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	
	if (canInfiltrate(plot()))
	{
		getGroup()->pushMission(MISSION_INFILTRATE);
		return true;
	}
	
	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if ((GET_PLAYER((PlayerTypes)iI).isAlive()) && GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
		{
			for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
			{
				if (canInfiltrate(pLoopCity->plot()))
				{
					iValue = getEspionagePoints(pLoopCity->plot());
					
					if (iValue > 0)
					{
						if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
						{
							FAssert(iPathTurns > 0);
							
							if (getPathLastNode()->m_iData1 == 0)
							{
								iPathTurns++;
							}

							iValue /= 1 + iPathTurns;

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL))
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_INFILTRATE);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			getGroup()->pushMission(MISSION_INFILTRATE, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0));
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_reconSpy(int iRange)
{
	PROFILE_FUNC();
	CvPlot* pLoopPlot;
	int iX, iY;
	
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestTargetPlot = NULL;
	int iBestValue = 0;
	
	int iSearchRange = AI_searchRange(iRange);

	for (iX = -iSearchRange; iX <= iSearchRange; iX++)
	{
		for (iY = -iSearchRange; iY <= iSearchRange; iY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
			int iDistance = stepDistance(0, 0, iX, iY);
			if ((iDistance > 0) && (pLoopPlot != NULL) && AI_plotValid(pLoopPlot))
			{
				int iValue = 0;
				if (pLoopPlot->getPlotCity() != NULL)
				{
					iValue += GC.getGameINLINE().getSorenRandNum(4000, "AI Spy Scout City");
				}
				
				if (pLoopPlot->getBonusType(getTeam()) != NO_BONUS)
				{
					iValue += GC.getGameINLINE().getSorenRandNum(1000, "AI Spy Recon Bonus");
				}
				
				for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
				{
					CvPlot* pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), ((DirectionTypes)iI));

					if (pAdjacentPlot != NULL)
					{
						if (!pAdjacentPlot->isRevealed(getTeam(), false))
						{
							iValue += 500;
						}
						else if (!pAdjacentPlot->isVisible(getTeam(), false))
						{
							iValue += 200;
						}
					}
				}


				if (iValue > 0)
				{
					int iPathTurns;
					if (generatePath(pLoopPlot, 0, true, &iPathTurns))
					{
						if (iPathTurns <= iRange)
						{
							// don't give each and every plot in range a value before generating the patch (performance hit)
							iValue += GC.getGameINLINE().getSorenRandNum(250, "AI Spy Scout Best Plot");

							iValue *= iDistance;

							/* Can no longer perform missions after having moved
							if (getPathLastNode()->m_iData2 == 1)
							{
								if (getPathLastNode()->m_iData1 > 0)
								{
									//Prefer to move and have movement remaining to perform a kill action.
									iValue *= 2;
								}
							} */

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestTargetPlot = getPathEndTurnPlot();
								pBestPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}
	
	if ((pBestPlot != NULL) && (pBestTargetPlot != NULL))
	{
		if (atPlot(pBestTargetPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestTargetPlot->getX_INLINE(), pBestTargetPlot->getY_INLINE());			
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
	}
	
	return false;
}

int CvUnitAI::AI_getEspionageTargetValue(CvPlot* pPlot, int iMaxPath)
{
	CvTeamAI& kTeam = GET_TEAM(getTeam());
	int iValue = 0;

	// build 32: a computer nation's spies leave nations fighting the same enemy alone, instead of walking into their cities
	if (!isHuman() && ww2ShareEnemy(getTeam(), pPlot->getTeam()))
	{
		return 0;
	}

	if (pPlot->isOwned() && pPlot->getTeam() != getTeam() && !GET_TEAM(getTeam()).isVassal(pPlot->getTeam()))
	{
		if (AI_plotValid(pPlot))
		{
			if (pPlot->isCity())
			{
				iValue += 10;
				int iRand = GC.getGame().getSorenRandNum(8, "AI spy choose city");
				iValue += iRand * iRand;
			}
			else
			{
				BonusTypes eBonus = pPlot->getNonObsoleteBonusType(getTeam());
				if (eBonus != NO_BONUS)
				{
					iValue += GET_PLAYER(pPlot->getOwnerINLINE()).AI_baseBonusVal(eBonus) - 10;
				}
			}

			int iPathTurns;
			if (generatePath(pPlot, 0, true, &iPathTurns))
			{
				if (iPathTurns <= iMaxPath)
				{
					if (kTeam.AI_getWarPlan(pPlot->getTeam()) == NO_WARPLAN)
					{
						iValue *= 1;
					}
					else if (kTeam.AI_isSneakAttackPreparing(pPlot->getTeam()))
					{
						iValue *= (pPlot->isCity()) ? 15 : 10;						
					}
					else
					{
						iValue *= 3;
					}
				}
			}
		}
	}

	return iValue;
}


bool CvUnitAI::AI_cityOffenseSpy(int iMaxPath)
{
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (kLoopPlayer.isAlive() && kLoopPlayer.getTeam() != getTeam() && !GET_TEAM(getTeam()).isVassal(kLoopPlayer.getTeam()))
		{
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); NULL != pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (pLoopCity->area() == area())
				{
					CvPlot* pLoopPlot = pLoopCity->plot();
					if (AI_plotValid(pLoopPlot))
					{
						int iValue = AI_getEspionageTargetValue(pLoopPlot, iMaxPath);
						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;								
						}
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());			
			getGroup()->pushMission(MISSION_SKIP);
		}
		return true;
	}
	
	return false;
}

bool CvUnitAI::AI_bonusOffenseSpy(int iRange)
{
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;

	int iSearchRange = AI_searchRange(iRange);

	for (int iX = -iSearchRange; iX <= iSearchRange; iX++)
	{
		for (int iY = -iSearchRange; iY <= iSearchRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);

			if (NULL != pLoopPlot && pLoopPlot->getBonusType(getTeam()) != NO_BONUS)
			{
				int iValue = AI_getEspionageTargetValue(pLoopPlot, iRange);
				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = pLoopPlot;								
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());			
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
	}

	return false;
}

//Returns true if the spy performs espionage.
bool CvUnitAI::AI_espionageSpy()
{
	if (!canEspionage(plot()))
	{
		return false;
	}
	
	EspionageMissionTypes eBestMission = NO_ESPIONAGEMISSION;
	CvPlot* pTargetPlot = NULL;
	PlayerTypes eTargetPlayer = NO_PLAYER;
	int iExtraData = -1;
	
	eBestMission = GET_PLAYER(getOwnerINLINE()).AI_bestPlotEspionage(plot(), eTargetPlayer, pTargetPlot, iExtraData);
	if (NO_ESPIONAGEMISSION == eBestMission)
	{
		return false;
	}

	if (!GET_PLAYER(getOwnerINLINE()).canDoEspionageMission(eBestMission, eTargetPlayer, pTargetPlot, iExtraData, this))
	{
		return false;
	}
	
	if (!espionage(eBestMission, iExtraData))
	{
		return false;
	}
	
	return true;
}

bool CvUnitAI::AI_moveToStagingCity()
{
	// WWII in the Pacific+ (Tigranes, build 31): troops waiting in their Air Transport city stay there to be flown or
	// shipped out; this function would walk them back to the city with the highest threat value.
	if (!isHuman() && getDomainType() == DOMAIN_LAND && plot()->isCity() && plot()->getPlotCity()->getMaxAirlift() > 0
		&& GET_PLAYER(getOwnerINLINE()).AI_ww2AirliftCityFor(this) == plot()->getPlotCity())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	CvCity* pLoopCity;
	CvPlot* pBestPlot;

	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestPlot = NULL;
	
	int iWarCount = 0;
	TeamTypes eTargetTeam = NO_TEAM;
	CvTeam& kTeam = GET_TEAM(getTeam());
	for (int iI = 0; iI < MAX_TEAMS; iI++)
	{
		if ((iI != getTeam()) && GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (kTeam.AI_isSneakAttackPreparing((TeamTypes)iI))
			{
				eTargetTeam = (TeamTypes)iI;
				iWarCount++;
			}			
		}		
	}
	if (iWarCount > 1)
	{
		eTargetTeam = NO_TEAM;
	}
	

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			iValue = pLoopCity->AI_cityThreat();
			if (iValue > 0)
			{
				if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
				{
					iValue *= 1000;
					iValue /= (5 + iPathTurns);
					if ((pLoopCity->plot() != plot()) && pLoopCity->isVisible(eTargetTeam, false))
					{
						iValue /= 2;
					}

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = getPathEndTurnPlot();
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}

/* Build 17: any AI nation, and only while its warships on the tile outnumber the enemy warships it   */
/* can see within 3 tiles.                                                                            */
/* WWII in the Pacific+ (Tigranes, build 15): the British naval AI used to run from every threat to   */
/* the safest port (Addu Atoll, far west and out of Japanese range) and then never came back, because */
/* attack ships only look 1-6 tiles for targets and patrol inside their own waters. When the British */
/* AI has enough warships together (WW2_AI_BOLD_FLEET_SHIPS on one tile, 0 = off), its attack and     */
/* reserve ships stay to fight instead of retreating, and an idle fleet sails out to guard the most    */
/* threatened Allied port, or to raid the nearest enemy port when no Allied port is threatened.        */
bool CvUnitAI::AI_isWW2BoldFleet() const
{
	if (getDomainType() != DOMAIN_SEA || isHuman())
	{
		return false;
	}
	if (AI_getUnitAIType() != UNITAI_ATTACK_SEA && AI_getUnitAIType() != UNITAI_RESERVE_SEA)
	{
		return false;
	}
	// Build 17: any AI nation, not only the British (the England-only test is gone).
	int iNeeded = GC.getDefineINT("WW2_AI_BOLD_FLEET_SHIPS");
	if (iNeeded <= 0)
	{
		return false;
	}
	int iCount = 0;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->canAttack())
		{
			iCount++;
		}
	}
	if (iCount < iNeeded)
	{
		return false;
	}
	// Build 17: and more warships here than the enemy warships it can see within 3 tiles (49 tiles).
	int iEnemy = 0;
	for (int iDX = -3; iDX <= 3; iDX++)
	{
		for (int iDY = -3; iDY <= 3; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isWater() || !pLoopPlot->isVisible(getTeam(), false))
			{
				continue;
			}
			pUnitNode = pLoopPlot->headUnitNode();
			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
				if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->canAttack() && isEnemy(pLoopUnit->getTeam()) && !pLoopUnit->isInvisible(getTeam(), false))
				{
					iEnemy++;
				}
			}
		}
	}
	return (iCount > iEnemy);
}

bool CvUnitAI::AI_ww2FleetSortie()
{
	if (!AI_isWW2BoldFleet())
	{
		return false;
	}

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// Something is near: if we sit in an Allied port, stay and guard it.
	if (kOwner.AI_getPlotDanger(plot(), 3) > 0)
	{
		if (plot()->isCity(true) && plot()->getTeam() == getTeam())
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		return false;
	}

	int iMaxTurns = std::max(1, GC.getDefineINT("WW2_AI_FLEET_SORTIE_TURNS"));
	CvPlot* pTarget = NULL;

	// 1. The most threatened Allied port on this ocean.
	int iBestDanger = 0;
	int iBestDist = MAX_INT;
	int iI;
	for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (!kLoopPlayer.isAlive() || kLoopPlayer.getTeam() != getTeam())
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
		{
			CvPlot* pCityPlot = pLoopCity->plot();
			if (atPlot(pCityPlot) || !pCityPlot->isAdjacentToArea(ww2ShipSea(this))) // build 30: the sea, also from a port
			{
				continue;
			}
			int iDist = stepDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE());
			if (iDist > iMaxTurns * std::max(1, baseMoves()))
			{
				continue;
			}
			int iDanger = kOwner.AI_getPlotDanger(pCityPlot, 3);
			if (iDanger > iBestDanger || (iDanger == iBestDanger && iDanger > 0 && iDist < iBestDist))
			{
				iBestDanger = iDanger;
				iBestDist = iDist;
				pTarget = pCityPlot;
			}
		}
	}

	// 2. No Allied port is threatened: raid the nearest enemy port (a water tile next to it).
	if (pTarget == NULL)
	{
		iBestDist = MAX_INT;
		for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
		{
			CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
			if (!kLoopPlayer.isAlive() || !isEnemy(kLoopPlayer.getTeam()))
			{
				continue;
			}
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				CvPlot* pCityPlot = pLoopCity->plot();
				if (!pCityPlot->isAdjacentToArea(ww2ShipSea(this)) || !pCityPlot->isRevealed(getTeam(), false)) // build 30: the sea
				{
					continue;
				}
				int iDist = stepDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE());
				if (iDist >= iBestDist || iDist > iMaxTurns * std::max(1, baseMoves()))
				{
					continue;
				}
				for (int iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
				{
					CvPlot* pAdjacent = plotDirection(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), (DirectionTypes)iJ);
					if (pAdjacent != NULL && pAdjacent->isWater() && pAdjacent->area() == area() && !atPlot(pAdjacent) && !pAdjacent->isVisibleEnemyUnit(this))
					{
						iBestDist = iDist;
						pTarget = pAdjacent;
						break;
					}
				}
			}
		}
	}

	if (pTarget == NULL)
	{
		return false;
	}

	int iPathTurns;
	if (generatePath(pTarget, 0, true, &iPathTurns) && iPathTurns <= iMaxTurns)
	{
		CvPlot* pEndTurnPlot = getPathEndTurnPlot();
		if (pEndTurnPlot != NULL && !atPlot(pEndTurnPlot))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE());
			return true;
		}
	}
	return false;
}

bool CvUnitAI::AI_seaRetreatFromCityDanger()
{
	if (plot()->isCity(true) && GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0) //prioritize getting outta there
	{
		// WW2 (build 15): a strong British fleet stays and fights
		if (AI_isWW2BoldFleet())
		{
			return AI_anyAttack(2, 30);
		}

		if (AI_anyAttack(2, 40))
		{
			return true;
		}

		if (AI_anyAttack(4, 50))
		{
			return true;
		}

		if (AI_retreatToCity())
		{
			return true;
		}

		if (AI_safety())
		{
			return true;
		}
	}
	return false;
}

bool CvUnitAI::AI_airRetreatFromCityDanger()
{
	if (plot()->isCity(true))
	{
		CvCity* pCity = plot()->getPlotCity();
		if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0 || (pCity != NULL && !pCity->AI_isDefended()))
		{
			if (AI_airOffensiveCity())
			{
				return true;
			}

			if (canAirDefend() && AI_airDefensiveCity())
			{
				return true;
			}
		}
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 32): planes based in a jungle Fort catch malaria like ground units (CvUnit::doTurn),
// and since build 33 they do not heal there, so they lose 10% every turn and die in ten. An AI plane that is down
// WW2_AI_SICK_PLANE_DAMAGE percent there flies to the nearest city of its team in range that has room and is in no danger,
// and rests there at the full rate. Cost: one pass over the team's cities, only for a damaged plane on such a tile. No path
// search. Loop risk: low, the flight stays within air range (as in AI_airCarrier) and ends the plane's turn.
bool CvUnitAI::AI_ww2LeaveSickBase()
{
	if (isHuman() || isCargo() || hasMoved() || !isWW2PlaneInSickBase(plot())
		|| getDamage() < std::max(1, GC.getDefineINT("WW2_AI_SICK_PLANE_DAMAGE")))
	{
		return false;
	}
	CvPlot* pBestPlot = NULL;
	int iBestDist = airRange() + 1;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kFriend = GET_PLAYER((PlayerTypes)iP);
		if (!kFriend.isAlive() || kFriend.getTeam() != getTeam())
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kFriend.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kFriend.nextCity(&iLoop))
		{
			int iDist = plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
			if (iDist < iBestDist && pLoopCity->plot()->getWW2Radiation() == 0 && canMoveInto(pLoopCity->plot())
				&& pLoopCity->AI_isDefended() && !pLoopCity->AI_isDanger())
			{
				iBestDist = iDist;
				pBestPlot = pLoopCity->plot();
			}
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}

bool CvUnitAI::AI_airAttackDamagedSkip()
{
	if (getDamage() == 0)
	{
		return false;
	}

	if (AI_ww2LeaveSickBase()) // build 32
	{
		return true;
	}

	bool bSkip = (currHitPoints() * 100 / maxHitPoints() < 40);
	if (!bSkip)
	{
		int iSearchRange = airRange();
		bool bSkiesClear = true;
		for (int iDX = -iSearchRange; iDX <= iSearchRange && bSkiesClear; iDX++)
		{
			for (int iDY = -iSearchRange; iDY <= iSearchRange && bSkiesClear; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);	
				if (pLoopPlot != NULL)
				{
					if (bestInterceptor(pLoopPlot) != NULL)
					{
						bSkiesClear = false;
						break;
					}
				}
			}
		}
		bSkip = !bSkiesClear;
	}

	if (bSkip)
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed or we should wait for another unit to bombard...
bool CvUnitAI::AI_followBombard()
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvPlot* pAdjacentPlot1;
	CvPlot* pAdjacentPlot2;
	int iI, iJ;
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/

	if(canBombard(plot())) 
	{
		// RevolutionDCM - ranged bombard AI wraps standard bombard
		if (!AI_RbombardCity(bombardTarget(plot())))
		{
			// vanilla behaviour
			getGroup()->pushMission(MISSION_BOMBARD);
			return true;
		}
		// RevolutionDCM - end
	}
/************************************************************************************************/
/* DCM										END												    */
/************************************************************************************************/
	if (getDomainType() == DOMAIN_LAND)
	{
		for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			pAdjacentPlot1 = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

			if (pAdjacentPlot1 != NULL)
			{
				if (pAdjacentPlot1->isCity())
				{
					if (AI_potentialEnemy(pAdjacentPlot1->getTeam(), pAdjacentPlot1))
					{
						for (iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
						{
							pAdjacentPlot2 = plotDirection(pAdjacentPlot1->getX_INLINE(), pAdjacentPlot1->getY_INLINE(), ((DirectionTypes)iJ));

							if (pAdjacentPlot2 != NULL)
							{
								pUnitNode = pAdjacentPlot2->headUnitNode();

								while (pUnitNode != NULL)
								{
									pLoopUnit = ::getUnit(pUnitNode->m_data);
									pUnitNode = pAdjacentPlot2->nextUnitNode(pUnitNode);

									if (pLoopUnit->getOwnerINLINE() == getOwnerINLINE())
									{
										if (pLoopUnit->canBombard(pAdjacentPlot2))
										{
											if (pLoopUnit->isGroupHead())
											{
												if (pLoopUnit->getGroup() != getGroup())
												{
													if (pLoopUnit->getGroup()->readyToMove())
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
					}
				}
			}
		}
	}

	return false;
}


// Returns true if the unit has found a potential enemy...
bool CvUnitAI::AI_potentialEnemy(TeamTypes eTeam, const CvPlot* pPlot)
{
	if (getGroup()->AI_isDeclareWar(pPlot))
	{
		return isPotentialEnemy(eTeam, pPlot);
	}
	else
	{
		return isEnemy(eTeam, pPlot);
	}
}


// Returns true if this plot needs some defense...
bool CvUnitAI::AI_defendPlot(CvPlot* pPlot)
{
	CvCity* pCity;

	if (!canDefend(pPlot))
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pCity->AI_isDanger())
			{
				return true;
			}
		}
	}
	else
	{
		if (pPlot->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE()) <= ((atPlot(pPlot)) ? 1 : 0))
		{
			if (pPlot->plotCount(PUF_cannotDefend, -1, -1, getOwnerINLINE()) > 0)
			{
				return true;
			}

//			if (pPlot->defenseModifier(getTeam(), false) >= 50 && pPlot->isRoute() && pPlot->getTeam() == getTeam())
//			{
//				return true;
//			}
		}
	}

	return false;
}


int CvUnitAI::AI_pillageValue(CvPlot* pPlot, int iBonusValueThreshold)
{
	CvPlot* pAdjacentPlot;
	ImprovementTypes eImprovement;
	BonusTypes eNonObsoleteBonus;
	int iValue;
	int iTempValue;
	int iBonusValue;
	int iI;

	FAssert(canPillage(pPlot) || canAirBombAt(plot(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) || (getGroup()->getCargo() > 0));

	if (!(pPlot->isOwned()))
	{
		return 0;
	}

	// WWII in the Pacific+ (Tigranes, build 17): land units capture enemy Forts and Radar Stations
	// (AI_ww2CaptureClaim) instead of pillaging them.
	if (getDomainType() == DOMAIN_LAND && isWW2ClaimImprovement(pPlot->getImprovementType()))
	{
		return 0;
	}

	// WW2 build 19: the AI never pillages or bombs an Oil Well.
	if (isWW2AIKeepImprovement(pPlot->getImprovementType()))
	{
		return 0;
	}
	
	iBonusValue = 0;
	eNonObsoleteBonus = pPlot->getNonObsoleteBonusType(pPlot->getTeam());
	if (eNonObsoleteBonus != NO_BONUS)
	{
		iBonusValue = (GET_PLAYER(pPlot->getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus));
	}
	
	if (iBonusValueThreshold > 0)
	{
		if (eNonObsoleteBonus == NO_BONUS)
		{
			return 0;
		}
		else if (iBonusValue < iBonusValueThreshold)
		{
			return 0;
		}
	}

	iValue = 0;
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
	// RevolutionDCM - ranged bombardment plot
	// Dale - RB: Field Bombard START
	//if (getDomainType() != DOMAIN_AIR && getDCMBombRange() < 1)
	// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	{
		if (pPlot->isRoute())
		{
			iValue++;
			if (eNonObsoleteBonus != NO_BONUS)
			{
				iValue += iBonusValue * 4;
			}

			for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

				if (pAdjacentPlot != NULL && pAdjacentPlot->getTeam() == pPlot->getTeam())
				{
					if (pAdjacentPlot->isCity())
					{
						iValue += 10;
					}

					if (!(pAdjacentPlot->isRoute()))
					{
						if (!(pAdjacentPlot->isWater()) && !(pAdjacentPlot->isImpassable()))
						{
							iValue += 2;
						}
					}
				}
			}
		}
	}

	if (pPlot->getImprovementDuration() > ((pPlot->isWater()) ? 20 : 5))
	{
		eImprovement = pPlot->getImprovementType();
	}
	else
	{
		eImprovement = pPlot->getRevealedImprovementType(getTeam(), false);
	}

	if (eImprovement != NO_IMPROVEMENT)
	{
		if (pPlot->getWorkingCity() != NULL)
		{
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_FOOD, pPlot->getOwnerINLINE()) * 5);
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_PRODUCTION, pPlot->getOwnerINLINE()) * 4);
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_COMMERCE, pPlot->getOwnerINLINE()) * 3);
		}
/************************************************************************************************/
/* REVOLUTIONDCM                            05/24/08                                Glider1     */
/* DCM                       				START                                               */
/************************************************************************************************/
		// RevolutionDCM - ranged bombardment plot
		// Dale - RB: Field Bombard START
		//if (getDomainType() != DOMAIN_AIR && getDCMBombRange() < 1)
		// Dale - RB: Field Bombard END
/************************************************************************************************/
/* DCM										END												    */
/************************************************************************************************/
		{
			iValue += GC.getImprovementInfo(eImprovement).getPillageGold();
		}

		if (eNonObsoleteBonus != NO_BONUS)
		{
			if (GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
			{
				iTempValue = iBonusValue * 4;

				if (pPlot->isConnectedToCapital() && (pPlot->getPlotGroupConnectedBonus(pPlot->getOwnerINLINE(), eNonObsoleteBonus) == 1))
				{
					iTempValue *= 2;
				}

				iValue += iTempValue;
			}
		}
	}

	return iValue;
}


int CvUnitAI::AI_nukeValue(CvCity* pCity)
{
	PROFILE_FUNC();
	FAssertMsg(pCity != NULL, "City is not assigned a valid value");

	for (int iI = 0; iI < MAX_TEAMS; iI++)
	{
		CvTeam& kLoopTeam = GET_TEAM((TeamTypes)iI);
		if (kLoopTeam.isAlive() && !isEnemy((TeamTypes)iI))
		{
			if (isNukeVictim(pCity->plot(), ((TeamTypes)iI)))
			{
				// Don't start wars with neutrals
				return 0;
			}
		}
	}

	int iValue = 1;

	iValue += GC.getGameINLINE().getSorenRandNum((pCity->getPopulation() + 1), "AI Nuke City Value");
	iValue += std::max(0, pCity->getPopulation() - 10);

	iValue += ((pCity->getPopulation() * (100 + pCity->calculateCulturePercent(pCity->getOwnerINLINE()))) / 100);

	iValue += -(GET_PLAYER(getOwnerINLINE()).AI_getAttitudeVal(pCity->getOwnerINLINE()) / 3);

	for (int iDX = -(nukeRange()); iDX <= nukeRange(); iDX++)
	{
		for (int iDY = -(nukeRange()); iDY <= nukeRange(); iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pCity->getX_INLINE(), pCity->getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT)
				{
					iValue++;
				}

				if (pLoopPlot->getBonusType() != NO_BONUS)
				{
					iValue++;
				}
			}
		}
	}
	
	if (!(pCity->isEverOwned(getOwnerINLINE())))
	{
		iValue *= 3;
		iValue /= 2;
	}
	
	if (!GET_TEAM(pCity->getTeam()).isAVassal())
	{
		iValue *= 2;
	}
	
	if (pCity->plot()->isVisible(getTeam(), false))
	{
		iValue += 2 * pCity->plot()->getNumVisibleEnemyDefenders(this);
	}
	else
	{
		iValue += 6;
	}

	return iValue;
}


int CvUnitAI::AI_searchRange(int iRange)
{
	if (iRange == 0)
	{
		return 0;
	}

	if (flatMovementCost() || (getDomainType() == DOMAIN_SEA))
	{
		return (iRange * baseMoves());
	}
	else
	{
		return ((iRange + 1) * (baseMoves() + 1));
	}
}


// XXX at some point test the game with and without this function...
bool CvUnitAI::AI_plotValid(CvPlot* pPlot)
{
	PROFILE_FUNC();

	if (m_pUnitInfo->isNoRevealMap() && willRevealByMove(pPlot))
	{
		return false;
	}

	switch (getDomainType())
	{
	case DOMAIN_SEA:
		if (pPlot->isWater() || canMoveAllTerrain())
		{
			return true;
		}
		else if (pPlot->isFriendlyCity(*this, true) && pPlot->isCoastalLand())
		{
			return true;
		}
		break;

	case DOMAIN_AIR:
		FAssert(false);
		break;

	case DOMAIN_LAND:
		if (pPlot->getArea() == getArea() || canMoveAllTerrain())
		{
			return true;
		}
		break;

	case DOMAIN_IMMOBILE:
		FAssert(false);
		break;

	default:
		FAssert(false);
		break;
	}

	return false;
}


int CvUnitAI::AI_finalOddsThreshold(CvPlot* pPlot, int iOddsThreshold)
{
	PROFILE_FUNC();

	CvCity* pCity;

	int iFinalOddsThreshold;

	iFinalOddsThreshold = iOddsThreshold;

	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getDefenseDamage() < ((GC.getMAX_CITY_DEFENSE_DAMAGE() * 3) / 4))
		{
			iFinalOddsThreshold += std::max(0, (pCity->getDefenseDamage() - pCity->getLastDefenseDamage() - (GC.getDefineINT("CITY_DEFENSE_DAMAGE_HEAL_RATE") * 2)));
		}
	}

	if (pPlot->getNumVisiblePotentialEnemyDefenders(this) == 1)
	{
		if (pCity != NULL)
		{
			iFinalOddsThreshold *= 2;
			iFinalOddsThreshold /= 3;
		}
		else
		{
			iFinalOddsThreshold *= 7;
			iFinalOddsThreshold /= 8;
		}
	}
	
	if ((getDomainType() == DOMAIN_SEA) && !getGroup()->hasCargo())
	{
		iFinalOddsThreshold *= 3;
		iFinalOddsThreshold /= 2 + getGroup()->getNumUnits();
	}
	else
	{
		iFinalOddsThreshold *= 6;
		iFinalOddsThreshold /= (3 + GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pPlot, true) + ((stepDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > 1) ? 1 : 0) + ((AI_isCityAIType()) ? 2 : 0));
	}

	return range(iFinalOddsThreshold, 1, 99);
}


int CvUnitAI::AI_stackOfDoomExtra()
{
	return ((AI_getBirthmark() % (1 + GET_PLAYER(getOwnerINLINE()).getCurrentEra())) + 4);
}

bool CvUnitAI::AI_stackAttackCity(int iRange, int iPowerThreshold, bool bFollow)
{
    PROFILE_FUNC();
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	FAssert(canMove());

	if (bFollow)
	{
		iSearchRange = 1;
	}
	else
	{
		iSearchRange = AI_searchRange(iRange);
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot->isCity() || (pLoopPlot->isCity(true) && pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (AI_potentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
						{
							if (!atPlot(pLoopPlot) && ((bFollow) ? canMoveInto(pLoopPlot, /*bAttack*/ true, /*bDeclareWar*/ true) : (generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= iRange))))
							{
								iValue = getGroup()->AI_compareStacks(pLoopPlot, /*bPotentialEnemy*/ true, /*bCheckCanAttack*/ true, /*bCheckCanMove*/ true);

								if (iValue >= iPowerThreshold)
								{
									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = ((bFollow) ? pLoopPlot : getPathEndTurnPlot());
										FAssert(!atPlot(pBestPlot));
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), ((bFollow) ? MOVE_DIRECT_ATTACK : 0));
		return true;
	}

	return false;
}

bool CvUnitAI::AI_moveIntoCity(int iRange)
{
    PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange = iRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	FAssert(canMove());

	iBestValue = 0;
	pBestPlot = NULL;
	
	if (plot()->isCity())
	{
	    return false;
	}

	iSearchRange = AI_searchRange(iRange);

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			
			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot) && (!isEnemy(pLoopPlot->getTeam(), pLoopPlot)))
				{
					if (pLoopPlot->isCity() || (pLoopPlot->isCity(true)))
					{
                        // build 32: not into a radioactive city, units come here to heal
                        if (pLoopPlot->getWW2Radiation() == 0 && canMoveInto(pLoopPlot, false) && (generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= 1)))
                        {
                            iValue = 1;
                            if (pLoopPlot->getPlotCity() != NULL)
                            {
                                 iValue += pLoopPlot->getPlotCity()->getPopulation();                                
                            }
                            
                            if (iValue > iBestValue)
                            {
                                iBestValue = iValue;
                                pBestPlot = getPathEndTurnPlot();
                                FAssert(!atPlot(pBestPlot));
                            }
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

//bolsters the culture of the weakest city.
//returns true if a mission is pushed.
bool CvUnitAI::AI_artistCultureVictoryMove()
{
    bool bGreatWork = false;
    bool bJoin = true;

    if (!GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_CULTURE1))
    {
        return false;        
    }
    
    if (GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_CULTURE3))
    {
        //Great Work
        bGreatWork = true;
    }
    
	int iCultureCitiesNeeded = GC.getGameINLINE().culturalVictoryNumCultureCities();
	FAssertMsg(iCultureCitiesNeeded > 0, "CultureVictory Strategy should not be true");

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvCity* pBestCity;
	SpecialistTypes eBestSpecialist;
	int iLoop, iValue, iBestValue;

	pBestPlot = NULL;
	eBestSpecialist = NO_SPECIALIST;

	pBestCity = NULL;
	
	iBestValue = 0;
	iLoop = 0;
	
	int iTargetCultureRank = iCultureCitiesNeeded;
	while (iTargetCultureRank > 0 && pBestCity == NULL)
	{
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (AI_plotValid(pLoopCity->plot()))
			{
				// instead of commerce rate rank should use the culture on tile...
				if (pLoopCity->findCommerceRateRank(COMMERCE_CULTURE) == iTargetCultureRank)
				{
					// if the city is a fledgling, probably building culture, try next higher city
					if (pLoopCity->getCultureLevel() < 2)
					{
						break;
					}
					
					// if we cannot path there, try the next higher culture city
					if (!generatePath(pLoopCity->plot(), 0, true))
					{
						break;
					}

					pBestCity = pLoopCity;
					pBestPlot = pLoopCity->plot();
					if (bGreatWork)
					{
						if (canGreatWork(pBestPlot))
						{
							break;
						}
					}

					for (int iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
					{
						if (canJoin(pBestPlot, ((SpecialistTypes)iI)))
						{
							iValue = pLoopCity->AI_specialistValue(((SpecialistTypes)iI), pLoopCity->AI_avoidGrowth(), false);

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								eBestSpecialist = ((SpecialistTypes)iI);
							}
						}
					}

					if (eBestSpecialist == NO_SPECIALIST)
					{
						bJoin = false;
						if (canGreatWork(pBestPlot))
						{
							bGreatWork = true; 
							break;                        
						}
						bGreatWork = false;
					}
					break;
				}
			}
		}
	
		iTargetCultureRank--;
	}


	FAssertMsg(bGreatWork || bJoin, "This wasn't a Great Artist");
	
	if (pBestCity == NULL)
	{
	    //should try to airlift there...
	    return false;
	}


    if (atPlot(pBestPlot))
    {
        if (bGreatWork)
        {
            getGroup()->pushMission(MISSION_GREAT_WORK);
            return true;
        }
        if (bJoin)
        {
            getGroup()->pushMission(MISSION_JOIN, eBestSpecialist);
            return true;
        }
        FAssert(false);
        return false;		    
    }
    else
    {
        FAssert(!atPlot(pBestPlot));
        getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
        return true;
    }
}    

bool CvUnitAI::AI_poach()
{
	CvPlot* pLoopPlot;
	int iX, iY;
	
	int iBestPoachValue = 0;
	CvPlot* pBestPoachPlot = NULL;
	TeamTypes eBestPoachTeam = NO_TEAM;
	
	if (!GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI))
	{
		return false;
	}
	
	if (GET_TEAM(getTeam()).getNumMembers() > 1)
	{
		return false;
	}
	
	int iNoPoachRoll = GET_PLAYER(getOwnerINLINE()).AI_totalUnitAIs(UNITAI_WORKER);
	iNoPoachRoll += GET_PLAYER(getOwnerINLINE()).getNumCities();
	iNoPoachRoll = std::max(0, (iNoPoachRoll - 1) / 2);
	if (GC.getGameINLINE().getSorenRandNum(iNoPoachRoll, "AI Poach") > 0)
	{
		return false;
	}

	if (GET_TEAM(getTeam()).getAnyWarPlanCount(true) > 0)
	{
		return false;
	}
	
	FAssert(canAttack());
	
	
	
	int iRange = 1;
	//Look for a unit which is non-combat
	//and has a capture unit type
	for (iX = -iRange; iX <= iRange; iX++)
	{
		for (iY = -iRange; iY <= iRange; iY++)
		{
			if (iX != 0 && iY != 0)
			{
				pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
				if ((pLoopPlot != NULL) && (pLoopPlot->getTeam() != getTeam()) && pLoopPlot->isVisible(getTeam(), false))
				{
					int iPoachCount = 0;
					int iDefenderCount = 0;
					CvUnit* pPoachUnit = NULL;
					CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
						if ((pLoopUnit->getTeam() != getTeam())
							&& GET_TEAM(getTeam()).canDeclareWar(pLoopUnit->getTeam()))
						{
							if (!pLoopUnit->canDefend())
							{
								if (pLoopUnit->getCaptureUnitType(getCivilizationType()) != NO_UNIT)
								{
									iPoachCount++;
									pPoachUnit = pLoopUnit;						
								}
							}
							else
							{
								iDefenderCount++;
							}
						}
					}
					
					if (pPoachUnit != NULL)
					{
						if (iDefenderCount == 0)
						{
							int iValue = iPoachCount * 100;
							iValue -= iNoPoachRoll * 25;
							if (iValue > iBestPoachValue)
							{
								iBestPoachValue = iValue;
								pBestPoachPlot = pLoopPlot;
								eBestPoachTeam = pPoachUnit->getTeam();
							}
						}
					}
				}
			}
		}
	}
	
	if (pBestPoachPlot != NULL)
	{
		//No war roll.
		if (!GET_TEAM(getTeam()).AI_performNoWarRolls(eBestPoachTeam))
		{
			CvWW2DiploCause kWW2Cause("AI unit poaching a weak target"); // build 30: WW2_Diplomacy.log
			GET_TEAM(getTeam()).declareWar(eBestPoachTeam, true, WARPLAN_LIMITED);
			
			FAssert(!atPlot(pBestPoachPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPoachPlot->getX_INLINE(), pBestPoachPlot->getY_INLINE(), MOVE_DIRECT_ATTACK);
			return true;
		}
		
	}
	
	return false;
}

bool CvUnitAI::AI_choke(int iRange)
{
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	for (int iX = -iRange; iX <= iRange; iX++)
	{
		for (int iY = -iRange; iY <= iRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
			if (pLoopPlot != NULL)
			{
				if (isEnemy(pLoopPlot->getTeam()))
				{
					CvCity* pWorkingCity = pLoopPlot->getWorkingCity();
					if ((pWorkingCity != NULL) && (pWorkingCity->getTeam() == pLoopPlot->getTeam()))
					{
						int iValue = -15;
						if (pLoopPlot->getBonusType(getTeam()) != NO_BONUS)
						{
							iValue += GET_PLAYER(pLoopPlot->getOwnerINLINE()).AI_bonusVal(pLoopPlot->getBonusType(), 0);
						}
						
						iValue += pLoopPlot->getYield(YIELD_PRODUCTION) * 10;
						iValue += pLoopPlot->getYield(YIELD_FOOD) * 10;
						iValue += pLoopPlot->getYield(YIELD_COMMERCE) * 5;
						
						if (noDefensiveBonus())
						{
							iValue *= std::max(0, ((baseCombatStr() * 120) - GC.getGame().getBestLandUnitCombat()));
						}
						else
						{
							iValue *= pLoopPlot->defenseModifier(getTeam(), false);
						}
						
						if (iValue > 0)
						{
							iValue *= 10;
							
							iValue /= std::max(1, (pLoopPlot->getNumDefenders(getOwnerINLINE()) + ((pLoopPlot == plot()) ? 0 : 1)));
							
							if (generatePath(pLoopPlot))
							{
								pBestPlot = getPathEndTurnPlot();
								iBestValue = iValue;
							}
						}
					}
				}
			}
		}
	}
	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX(), pBestPlot->getY());
			return true;
		}
	}
	
		
	
	return false;
}

bool CvUnitAI::AI_solveBlockageProblem(CvPlot* pDestPlot, bool bDeclareWar)
{
	FAssert(pDestPlot != NULL);
	

	if (pDestPlot != NULL)
	{
		FAStarNode* pStepNode;
		
		CvPlot* pSourcePlot = plot();

		if (gDLL->getFAStarIFace()->GeneratePath(&GC.getStepFinder(), pSourcePlot->getX_INLINE(), pSourcePlot->getY_INLINE(), pDestPlot->getX_INLINE(), pDestPlot->getY_INLINE(), false, 0, true))
		{
			pStepNode = gDLL->getFAStarIFace()->GetLastNode(&GC.getStepFinder());

			while (pStepNode != NULL)
			{
				CvPlot* pStepPlot = GC.getMapINLINE().plotSorenINLINE(pStepNode->m_iX, pStepNode->m_iY);
				if (canMoveOrAttackInto(pStepPlot) && generatePath(pStepPlot, 0, true))
				{
					if (bDeclareWar && pStepNode->m_pPrev != NULL)
					{
						CvPlot* pPlot = GC.getMapINLINE().plotSorenINLINE(pStepNode->m_pPrev->m_iX, pStepNode->m_pPrev->m_iY);
						if (pPlot->getTeam() != NO_TEAM)
						{
							if (!canMoveInto(pPlot, true, true))
							{
								if (!isPotentialEnemy(pPlot->getTeam(), pPlot))
								{									
									CvTeamAI& kTeam = GET_TEAM(getTeam());
									if (kTeam.canDeclareWar(pPlot->getTeam()))
									{
										WarPlanTypes eWarPlan = WARPLAN_LIMITED;
										WarPlanTypes eExistingWarPlan = kTeam.AI_getWarPlan(pDestPlot->getTeam());
										if (eExistingWarPlan != NO_WARPLAN)
										{
											if ((eExistingWarPlan == WARPLAN_TOTAL) || (eExistingWarPlan == WARPLAN_PREPARING_TOTAL))
											{
												eWarPlan = WARPLAN_TOTAL;
											}
											
											if (!kTeam.isAtWar(pDestPlot->getTeam()))
											{
												kTeam.AI_setWarPlan(pDestPlot->getTeam(), NO_WARPLAN);
											}
										}
										kTeam.AI_setWarPlan(pPlot->getTeam(), eWarPlan, true);
										return (AI_targetCity());
									}
								}
							}
						}
					}
					if (pStepPlot->isVisibleEnemyUnit(this))
					{
						FAssert(canAttack());
						CvPlot* pBestPlot = pStepPlot;
						//To prevent puppeteering attempt to barge through
						//if quite close
						if (getPathLastNode()->m_iData2 > 3)
						{
							pBestPlot = getPathEndTurnPlot();
						}

						FAssert(!atPlot(pBestPlot));
						getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_DIRECT_ATTACK);
						return true;						
					}
				}
				pStepNode = pStepNode->m_pParent;
			}
		}
	}
	
	return false;
}

int CvUnitAI::AI_calculatePlotWorkersNeeded(CvPlot* pPlot, BuildTypes eBuild)
{
	int iBuildTime = pPlot->getBuildTime(eBuild) - pPlot->getBuildProgress(eBuild);
	int iWorkRate = workRate(true);
	
	if (iWorkRate <= 0)
	{
		FAssert(false);
		return 1;
	}
	int iTurns = iBuildTime / iWorkRate;
	
	if (iBuildTime > (iTurns * iWorkRate))
	{
		iTurns++;
	}
	
	int iNeeded = std::max(1, (iTurns + 2) / 3);
	
	if (pPlot->getBonusType() != NO_BONUS)
	{
		iNeeded *= 2;		
	}
	return iNeeded;
	
}

bool CvUnitAI::AI_canGroupWithAIType(UnitAITypes eUnitAI) const
{
	if (eUnitAI != AI_getUnitAIType())
	{
		switch (eUnitAI)
		{
		case (UNITAI_ATTACK_CITY):
			if (plot()->isCity() && (GC.getGame().getGameTurn() - plot()->getPlotCity()->getGameTurnAcquired()) <= 1)
			{
				return false;
			}
			break;
		default:
			break;
		}
	}

	return true;
}



bool CvUnitAI::AI_allowGroup(const CvUnit* pUnit, UnitAITypes eUnitAI) const
{
	CvSelectionGroup* pGroup = pUnit->getGroup();
	CvPlot* pPlot = pUnit->plot();

	if (pUnit == this)
	{
		return false;
	}

	if (!pUnit->isGroupHead())
	{
		return false;
	}

	if (pGroup == getGroup())
	{
		return false;
	}

	if (pUnit->isCargo())
	{
		return false;
	}

	// build 36: nobody joins an Armored Truck on its way with a passenger, or the stack would take the Garrison to the front
	if (pUnit->hasCargo() && isWW2GarrisonCarrier(pUnit->getUnitType()))
	{
		return false;
	}

	if (pUnit->AI_getUnitAIType() != eUnitAI)
	{
		return false;
	}

	// build 31: AI Japan's opening draftees go to Tokyo alone (CvPlayerAI::AI_ww2FreeOpeningDraftee)
	if (GET_PLAYER(getOwnerINLINE()).AI_ww2IsOpeningDraftee(pUnit) || GET_PLAYER(getOwnerINLINE()).AI_ww2IsOpeningDraftee(this))
	{
		return false;
	}

	switch (pGroup->AI_getMissionAIType())
	{
	case MISSIONAI_GUARD_CITY:
		// do not join groups that are guarding cities
		// intentional fallthrough
	case MISSIONAI_LOAD_SETTLER:
	case MISSIONAI_LOAD_ASSAULT:
	case MISSIONAI_LOAD_SPECIAL:
		// do not join groups that are loading into transports (we might not fit and get stuck in loop forever)
		return false;
		break;
	default:
		break;
	}

	if (pGroup->getActivityType() == ACTIVITY_HEAL)
	{
		// do not attempt to join groups which are healing this turn
		// (healing is cleared every turn for automated groups, so we know we pushed a heal this turn)
		return false;
	}

	if (!canJoinGroup(pPlot, pGroup))
	{
		return false;
	}

	if (eUnitAI == UNITAI_SETTLE)
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pPlot, 3) > 0)
		{
			return false;
		}
	}
	else if (eUnitAI == UNITAI_ASSAULT_SEA)
	{
		if (!pGroup->hasCargo())
		{
			return false;
		}
	}

	if ((getGroup()->getHeadUnitAI() == UNITAI_CITY_DEFENSE))
	{
		if (plot()->isCity() && (plot()->getTeam() == getTeam()) && plot()->getBestDefender(getOwnerINLINE())->getGroup() == getGroup())
		{
			return false;
		}
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		CvPlot* pTargetPlot = pGroup->AI_getMissionAIPlot();

		if (pTargetPlot != NULL)
		{
			if (pTargetPlot->isOwned())
			{
				if (isPotentialEnemy(pTargetPlot->getTeam(), pTargetPlot))
				{
					//Do not join groups which have debarked on an offensive mission
					return false;
				}
			}
		}
	}

	if (pUnit->getInvisibleType() != NO_INVISIBLE)
	{
		if (getInvisibleType() == NO_INVISIBLE)
		{
			return false;
		}
	}

	return true;
}


void CvUnitAI::read(FDataStreamBase* pStream)
{
	CvUnit::read(pStream);

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(&m_iBirthmark);

	pStream->Read((int*)&m_eUnitAIType);
	pStream->Read(&m_iAutomatedAbortTurn);
	m_iWW2GatherTurn = -1;
	if (uiFlag & 1)
	{
		pStream->Read(&m_iWW2GatherTurn); // build 18
	}
	m_iWW2IdlePlot = -1;
	m_iWW2IdleSince = -1;
	if (uiFlag & 2)
	{
		pStream->Read(&m_iWW2IdlePlot); // build 19 (build 18 saves have no bit 2 and still load)
		pStream->Read(&m_iWW2IdleSince);
	}
}


void CvUnitAI::write(FDataStreamBase* pStream)
{
	CvUnit::write(pStream);

	uint uiFlag=3;	// build 18: bit 1 = m_iWW2GatherTurn follows; build 19: bit 2 = the idle-stack pair follows
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(m_iBirthmark);

	pStream->Write(m_eUnitAIType);
	pStream->Write(m_iAutomatedAbortTurn);
	pStream->Write(m_iWW2GatherTurn);
	pStream->Write(m_iWW2IdlePlot);
	pStream->Write(m_iWW2IdleSince);
}

// Private Functions...
/************************************************************************************************/
/* DCM                       				START                                               */
/************************************************************************************************/
// Dale - RB: Field Bombard START
// RevolutionDCM - ranged bombardment
// returns true if a mission was pushed...
bool CvUnitAI::AI_RbombardPlot(int iRange, int iBonusValueThreshold)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns = 0;
	int iValue = 0;
	int iBestValue = 0;
	int iDX = 0, iDY = 0;
	pBestPlot = NULL;

	//if(!GC.isDCM_RANGE_BOMBARD())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD))
	{
		return false;
	}

	iSearchRange = AI_searchRange(iRange);

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot)	&& !pLoopPlot->isCity() && pLoopPlot->getImprovementType() != NO_IMPROVEMENT && pLoopPlot->getTeam() != getTeam() && !isWW2AIKeepImprovement(pLoopPlot->getImprovementType())) // WW2 build 19: keep Oil Wells
				{	
					if (canBombardAtRanged(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						if (iBonusValueThreshold > 0)
						{
							ImprovementTypes eImprovement;
							if (pLoopPlot->getImprovementDuration() > ((pLoopPlot->isWater()) ? 20 : 5))
							{
								eImprovement = pLoopPlot->getImprovementType();
							}
							else
							{
								eImprovement = pLoopPlot->getRevealedImprovementType(getTeam(), false);
							}
							if (eImprovement != NO_IMPROVEMENT)
							{
								iValue = std::max(0, GC.getImprovementInfo(eImprovement).getPillageGold() - 10); // cottages = 0, hamlets = 5, villages = 10, towns = 15
								iValue *= 100;
								iValue /= 15; // cottages = 0, hamlets = 33, villages = 67, towns = 100
								if (pLoopPlot->getWorkingCity() == NULL)
								{
									iValue *= 50;
									iValue /= 100;
								}
								if (iValue < iBonusValueThreshold) iValue = 0;
							}
						} else
						{
							iValue = AI_pillageValue(pLoopPlot, 0); // returns any improvement with highest pillage value
						}
						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
						}
					}
				}
			}
		}
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_RBOMBARD, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_RbombardUnit(int iRange, int iHighestOddsThreshold, int iMinStack, int iSeigeDiff, int iPowerThreshold)
{
	// iRange = bombard range to consider
	// iHighestOddsThreshold = the highest chance of successful attack
	// iMinStack = the minimum stack size to bombard
	// iSeigeDiff = the difference in range bombard capable seige, us to them
	// iPowerThreshold = comparison of stack strengths as a percent ration with 100 being equality

	PROFILE_FUNC();
	CvWW2BombardFire kWW2Fire;	// WW2 build 28: weighing a bombardment, so the usual best defender

	CvUnit* pDefender;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	//if(!GC.isDCM_RANGE_BOMBARD())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD))
	{
		return false;
	}

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 999; // looking for the odds at or below iHighestOddsThreshold
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot) && !pLoopPlot->isCity())
				{
					if (canBombardAtRanged(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						if (pLoopPlot->isVisibleEnemyUnit(this) || AI_potentialEnemy(pLoopPlot->getTeam()))
						{
							if (pLoopPlot->getNumVisibleEnemyDefenders(this) >= iMinStack)
							{
								pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
								if (pDefender->isRbombardable(iMinStack))
								{
									iValue = AI_attackOdds(pLoopPlot, true);
									if (iValue <= iHighestOddsThreshold)
									{
										int ourSeige = getRbombardSeigeCount(plot());
										int theirSeige = pDefender->getRbombardSeigeCount(pLoopPlot);
										if ((ourSeige - theirSeige) >= iSeigeDiff)
										{
											int ourStrength = GET_PLAYER(getOwner()).AI_getOurPlotStrength(plot(), iRange, false, false) * 100;
											int theirStrength = GET_PLAYER(getOwner()).AI_getEnemyPlotStrength(plot(), iRange, false, false);
											if (theirStrength <= 0) theirStrength = 1;
											int strengthRatio = (ourStrength / theirStrength);
											if ((strengthRatio >= iPowerThreshold) && (theirStrength > 1))
											{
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
					}
				}
			}
		}
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_RBOMBARD, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_RbombardCity(CvCity* pCity)
{
	PROFILE_FUNC();
	CvWW2BombardFire kWW2Fire;	// WW2 build 28: weighing a bombardment, so the usual best defender

	CvUnit* pDefender;
	CvPlot* pPlot;

	//if(!GC.isDCM_RANGE_BOMBARD())
	if (!GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD))
	{
		return false;
	}

	if (pCity == NULL)
	{
		return false;
	}

	pPlot = pCity->plot();
	if (pPlot == NULL)
	{
		return false; // ok will never happen but anyway...
	}

	if(!canBombardAtRanged(plot(), pPlot->getX_INLINE(),pPlot->getY_INLINE()))
	{
		return false;
	}

	pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
	if (pDefender != NULL)
	{
		if (collateralDamageMaxUnits() > pPlot->getNumUnits())
		{
			if (pDefender->isRbombardable(3) && getGroup()->getBombardTurns(pCity) < 3)//From BBAI
			{
				getGroup()->pushMission(MISSION_RBOMBARD, pPlot->getX_INLINE(),pPlot->getY_INLINE());
				return true;
			}
		}
	}
	return false;
}
// RevolutionDCM - sea bombard AI identical to DCM 1.7 AI_RbombardCity() AI
// Returns true if a mission was pushed...
bool CvUnitAI::AI_RbombardNaval()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvUnit* pDefender;
	int iSearchRange;
	int iPotentialAttackers;
	int iValue;
	int iDamage;
	int iBestValue;
	int iDX, iDY;

	if(!canRBombard(plot()))
	{
		return false;
	}

	iSearchRange = getDCMBombRange();
	iBestValue = 0;
	pBestPlot = NULL;
	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot != NULL)
			{
				if (canBombardAtRanged(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
				{
					iValue = 0;
					pCity = pLoopPlot->getPlotCity();
					if (pCity != NULL)
					{
						iValue += std::max(0, (std::min((pCity->getDefenseDamage() + airBombCurrRate()), GC.getMAX_CITY_DEFENSE_DAMAGE()) - pCity->getDefenseDamage()));
						iValue *= 5;
						if (pCity->AI_isDanger())
						{
							iValue *= 2;
						}
						if (pCity == pCity->area()->getTargetCity(getOwnerINLINE()))
						{
							iValue *= 3;
						}
					}
					iPotentialAttackers = GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pLoopPlot);//pLoopPlot->getNumVisibleEnemyDefenders(NO_PLAYER);
					if (iPotentialAttackers > 0 || pLoopPlot->isAdjacentTeam(getTeam()))
					{
						pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);

						if(pDefender != NULL && pDefender->canDefend())
						{
							iDamage = GC.getGameINLINE().getSorenRandNum(bombardRate(), "AI Bombard");
//							iValue = max(0, (min((pDefender->getDamage() + iDamage), bombardRate()) - pDefender->getDamage()));
							iValue += ((((iDamage * collateralDamage()) / 100) * std::min((pLoopPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits())) / 2);
							iValue *= (3 + iPotentialAttackers);
							iValue /= 4;
						}
					}
					iValue *= GC.getGameINLINE().getSorenRandNum(20, "AI Bombard");
					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
						FAssert(!atPlot(pBestPlot));
					}
				}
			}
		}
	}
	// WW2 build 29: choose only after every tile in range was scored. DCM pushed the mission inside the
	// column loop, so a ship fired at the first (westernmost) column holding any target, not the best one.
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_RBOMBARD, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}
// Dale - RB: Field Bombard END
// RevolutionDCM - end
// Dale - FE: Fighters START
bool CvUnitAI::AI_fighterEngage()
{
	PROFILE_FUNC();
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvUnit* pDefender;
	CvUnit* pLoopUnit;
	int iSearchRange;
	int iPotentialAttackers;
	int iValue;
	int iDamage;
	int iBestValue;
	int iDX, iDY;
	CLLNode<IDInfo>* pUnitNode;
	int iCount;

	if (!canFEngage(plot()))
	{
		return false;
	}
	if (currFirepower(NULL, NULL) <= 0)
	{
		return false;
	}
	if (GC.getGameINLINE().getSorenRandNum(10, "Randomness") < 5)
	{
		return false;
	}

	if (GC.getGameINLINE().isOption(GAMEOPTION_DCM_FENGAGE))
	{
		iSearchRange = airRange();
		iBestValue = 0;
		pBestPlot = NULL;
		for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
		{
			for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
			{
				pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
				if (pLoopPlot != NULL)
				{
					if (canFEngageAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						iValue = 0;
						iCount = 0;
						pUnitNode = pLoopPlot->headUnitNode();
						while (pUnitNode != NULL)
						{
							pDefender = ::getUnit(pUnitNode->m_data);
							pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
							// WWII in the Pacific+: DCM 2.6 read the next node here, which is NULL after the last unit (crash).
							pLoopUnit = pDefender;
							if (pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
							{
								if (pDefender->getDomainType() == DOMAIN_AIR)
								{
									iCount++;
								}
							}
						}
						iPotentialAttackers = iCount;
						iValue += iCount;
						if (iPotentialAttackers > 0 || pLoopPlot->isAdjacentTeam(getTeam()))
						{
							pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
							if (pDefender == NULL)
							{
								continue;
							}
							iDamage = std::max(1, ((GC.getDefineINT("COMBAT_DAMAGE") * (currFirepower(NULL, NULL) + ((currFirepower(NULL, NULL) + pDefender->currFirepower(NULL, NULL) + 1) / 2))) / (pDefender->currFirepower(pLoopPlot, this) + ((currFirepower(NULL, NULL) + pDefender->currFirepower(NULL, NULL) + 1) / 2))));
							iValue += (iDamage * pLoopPlot->getNumVisibleEnemyDefenders(this));
						}
						iValue *= GC.getGameINLINE().getSorenRandNum(5, "AI FEngage");
						if (iValue > iBestValue)
						{
//							for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
//							{
//								gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iPlayer, true, GC.getDefineINT("EVENT_MESSAGE_TIME"), "Got here!", "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), plot()->getX_INLINE(), plot()->getY_INLINE());
//							}
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
		if (pBestPlot != NULL)
		{
			getGroup()->pushMission(MISSION_FENGAGE, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}
	return false;
}
// Dale - FE: Fighters START
// Returns true if a mission was pushed...
bool CvUnitAI::AI_productionAirbomb()
{
	PROFILE_FUNC();
	CvCity* pCity;
	int iBestValue;
	iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	if (!canAirBomb5(plot()))
	{
		return false;
	}
	int iSearchRange = airRange();

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if ((pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam())))
				{
					if (!atPlot(pLoopPlot) && canAirBomb5At(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						int iValue = 0;
						int iCount = 0;
							
						pCity = pLoopPlot->getPlotCity();
						iValue = (pCity->getPopulation() * 2);
						iValue += pCity->getYieldRate(YIELD_PRODUCTION);

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL))
	{
		if (pCity->getProduction() > ((pCity->getProductionNeeded() * 2) / 3))
		{
			if (pCity->isProductionUnit())
			{
				if (isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo(pCity->getProductionUnit()).getUnitClassType())))
				{
					getGroup()->pushMission(MISSION_PRODUCTION_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
					return true;
				}
			}
			else if (pCity->isProductionBuilding())
			{
				if (isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pCity->getProductionBuilding()).getBuildingClassType())))
				{
					getGroup()->pushMission(MISSION_PRODUCTION_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
					return true;
				}
			}
			else if (pCity->isProductionProject())
			{
				if (isLimitedProject(pCity->getProductionProject()))
				{
					getGroup()->pushMission(MISSION_PRODUCTION_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
					return true;
				}
			}
		}
	}

	return false;
}
// WWII in the Pacific+ (Tigranes, build 30): Biological Attack (PX Sakusen, CvWW2Plague.cpp). Picks the enemy city in
// range where the plague would do the most (getWW2PlagueTargetValue: no infected, immune or cured cities; crowded
// ones, the most dangerous enemy first), times the chance to get past the interceptors. Before a human's weapon is
// armed only the Yozakura flies it, against the continental United States (canWW2BioAttackAt). Cost: one scan of the
// plane's range per Biohazard plane and turn, and only once the mission is open; nothing for any other plane.
// WWII in the Pacific+ (build 30): a Doolittle B-25 flies strategic bombing on Tokyo, else Osaka, once one is in range and
// visible. Until then, during the raid's 6 turns, it stays where it is (aboard the Hornet). After them it is an
// ordinary bomber that can only fly strategic bombing.
bool CvUnitAI::AI_ww2DoolittleBomberMove()
{
	if (!isWW2DoolittleBomber(this) || !canMove())
	{
		return false;
	}
	// build 31: Tokyo first, Osaka only when Tokyo cannot be bombed (the old search always met Osaka first)
	const char* aszTargets[2] = {"WW2_DOOLITTLE_TOKYO", "WW2_DOOLITTLE_OSAKA"};
	for (int iI = 0; iI < 2; iI++)
	{
		int iX, iY;
		if (getWW2DefinePlot(aszTargets[iI], iX, iY) && canAirBomb3At(plot(), iX, iY))
		{
			getGroup()->pushMission(MISSION_BUILDING_AIRBOMB, iX, iY);
			return true;
		}
	}
	if (isWW2DoolittleWindow())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	return false;
}

// WWII in the Pacific+ (build 30): during the raid's 6 turns a ship group that carries a Doolittle B-25 sails to
// WW2_DOOLITTLE_LAUNCH (open sea about 20 tiles east of Tokyo and Osaka, within the B-25s' range 28) and waits there.
bool CvUnitAI::AI_ww2DoolittleCarrierMove()
{
	if (getDomainType() != DOMAIN_SEA || isHuman() || !isWW2DoolittleWindow())
	{
		return false;
	}
	bool bCarrier = false;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL && !bCarrier)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && isWW2DoolittleBomber(pLoopUnit) && pLoopUnit->getTransportUnit() != NULL && pLoopUnit->getTransportUnit()->getGroup() == getGroup())
		{
			bCarrier = true;
		}
	}
	CvPlot* pLaunch = getWW2DoolittleLaunchPlot();
	if (!bCarrier || pLaunch == NULL)
	{
		return false;
	}
	if (atPlot(pLaunch))
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	if (generatePath(pLaunch, 0, true))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pLaunch->getX_INLINE(), pLaunch->getY_INLINE());
		return true;
	}
	return false;
}

bool CvUnitAI::AI_ww2BioAttack()
{
	PROFILE_FUNC();

	if (!canMove() || !canWW2BioAttack(plot()))
	{
		return false;
	}
	int iSearchRange = airRange();
	int iBestValue = std::max(0, GC.getDefineINT("WW2_AI_BIO_ATTACK_MIN_VALUE")) - 1;
	CvPlot* pBestPlot = NULL;
	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isCity() || !canWW2BioAttackAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
			{
				continue;
			}
			int iValue = getWW2PlagueTargetValue(this, pLoopPlot->getPlotCity());
			if (isWW2PxYozakura(this))
			{
				iValue += 100; // the arming strike: any reachable target will do
			}
			iValue = (iValue * AI_ww2RaidSurvivalPercent(pLoopPlot)) / 100;
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_WW2_BIO_ATTACK, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}

// Stolenrays - PA: Factory Airbomb START
bool CvUnitAI::AI_factoryAirbomb()
{
	PROFILE_FUNC();

	CvCity* pCity;
	int iI;
	FAssert(canMove());
	CvPlot* pBestPlot = NULL;

	if (!canAirBomb3(plot()))
	{
		return false;
	}

	int iSearchRange = airRange();
	int iBestValue = 0;

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if ((pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam())))
				{
					if (!atPlot(pLoopPlot) && canAirBomb3At(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						// WWII in the Pacific+ (Tigranes): Strategic Airbomb hits a factory (30%), another building (20%) or the
						// current build (35%). Value big, productive cities with factories, plus the expected civilian losses
						// (so Firebombing B-29s and Biohazard bombers over China pick crowded cities), times the chance to get
						// past the interceptors.
						pCity = pLoopPlot->getPlotCity();
						int iValue = pCity->getPopulation() * 2 + pCity->getYieldRate(YIELD_PRODUCTION);
						for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
						{
							if (pCity->getNumRealBuilding((BuildingTypes)iI) > 0 && GC.getBuildingInfo((BuildingTypes)iI).getDCMAirbombMission() == 3)
							{
								iValue += 10;
								break;
							}
						}
						iValue += (pCity->getPopulation() * getWW2CivilianLossChance(pCity)) / 10;
						iValue = (iValue * AI_ww2RaidSurvivalPercent(pLoopPlot)) / 100;

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_FACTORY_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}

// Stolenrays - PA: Factory Airbomb END


// Stolenrays - BA: Building Airbomb START
bool CvUnitAI::AI_buildingAirbomb()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvWString szBuffer;
	int build, iI;
	CLinkList<int> buildingList;
	FAssert(canMove());
	CvPlot* pBestPlot = NULL;

	if (!canAirBomb2(plot()))
	{
		return false;
	}

	int iSearchRange = airRange();
	int iBestValue = 0;

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if ((pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam())))
				{
					if (!atPlot(pLoopPlot) && canAirBomb2At(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						int iValue = 0;
						int iCount = 0;
						buildingList.clear();
						pCity = pLoopPlot->getPlotCity();	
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
							{
								iI = GC.getGameINLINE().getSorenRandNum(buildingList.getLength(), "Airbomb building");
								build = buildingList.nodeNum(iI)->m_data;
								iCount++;
							}
						}										
						iValue += iCount;
						iValue += (pCity->getPopulation() * 2);

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_BUILDING_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}

// Stolenrays - PA: Building Airbomb END
// Stolenrays - PA: Port Airbomb START
// Returns true if a mission was pushed...
// WWII in the Pacific+ (Tigranes): percent chance that a bombing raid on pPlot gets through the best enemy interceptor
// (its interception chance, reduced by our evasion). Bombing missions weight their targets by it.
// WWII in the Pacific+ (Tigranes, build 11): true when an enemy plane that can fly a Hangar Airbomb has this
// unit's tile within its range, so planes parked here could be hit on the ground.
bool CvUnitAI::AI_ww2AirRaidLikely() const
{
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iI);
		if (!kPlayer.isAlive() || !isEnemy(kPlayer.getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
		{
			if (pLoopUnit->getDomainType() == DOMAIN_AIR && GC.getUnitInfo(pLoopUnit->getUnitType()).getDCMAirBomb6())
			{
				if (plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), getX_INLINE(), getY_INLINE()) <= pLoopUnit->airRange())
				{
					return true;
				}
			}
		}
	}
	return false;
}

int CvUnitAI::AI_ww2RaidSurvivalPercent(const CvPlot* pPlot) const
{
	CvUnit* pInterceptor = bestInterceptor(pPlot);
	if (pInterceptor == NULL)
	{
		return 100;
	}
	int iIntercept = (pInterceptor->currInterceptionProbability() * (100 - evasionProbability())) / 100;
	return range(100 - iIntercept, 0, 100);
}

// build 35: the strike plan flies only into skies where at least this percent of raids get through (WW2_AI_STRIKE_PLAN_SURVIVAL)
static int ww2PlanSurvival()
{
	int iValue = GC.getDefineINT("WW2_AI_STRIKE_PLAN_SURVIVAL");
	return (iValue > 0) ? iValue : 60;
}

// WWII in the Pacific+ (Tigranes, build 35): AI Japan's opening raids (CvPlayerAI::AI_ww2OpeningStrikes). On the
// scenario's first turn the Kido Butai's ships at 124,70 wait until their planes have raided Pearl Harbor; the first
// Japanese plane to move flies all the raids (Pearl Harbor and Force Z), which also withdraws the Kido Butai. Cheap:
// integer checks on that one turn only; nothing repeats (the raids run once).
bool CvUnitAI::AI_ww2OpeningStrikeMove()
{
	if (isHuman())
	{
		return false;
	}
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	if (!kPlayer.AI_ww2OpeningStrikesPending())
	{
		return false;
	}
	if (getDomainType() == DOMAIN_AIR)
	{
		kPlayer.AI_ww2OpeningStrikes();
		return isMadeAttack(); // this plane flew one of the raids: its turn is over
	}
	if (getDomainType() == DOMAIN_SEA && !isCargo() && getX_INLINE() == 124 && getY_INLINE() == 70)
	{
		if (kPlayer.AI_ww2OpeningPlanesReady())
		{
			getGroup()->pushMission(MISSION_SKIP); // wait for the planes; the raid then moves the whole Kido Butai
			return true;
		}
		kPlayer.AI_ww2OpeningStrikes(); // no plane can fly (none left, or Pearl Harbor not seen): just withdraw
		return true;
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 36): troops that wait beside an enemy city pillage the road they stand on when that
// helps to cut the city off (CvPlayerAI::AI_ww2SupplyCutPlots): then nothing can be airlifted in, and it starves. The
// improvement goes first, then the road, so at most two units give a move each; never a gun, the most damaged first.
// They keep their group. No loop: called just before the group skips its turn.
bool CvUnitAI::AI_ww2PillageSupplyRoad(CvCity* pTarget)
{
	if (isHuman() || pTarget == NULL || !plot()->isRoute() || getGroup()->getNumUnits() < 3)
	{
		return false;
	}
	// the list of roads is made once a turn: a tile that has become ours or a friend's since then is left alone
	if (plot()->isOwned() && !isEnemy(plot()->getTeam(), plot()))
	{
		return false;
	}
	std::vector<int> aiCut;
	GET_PLAYER(getOwnerINLINE()).AI_ww2SupplyCutPlots(pTarget, aiCut);
	if (std::find(aiCut.begin(), aiCut.end(), GC.getMapINLINE().plotNumINLINE(getX_INLINE(), getY_INLINE())) == aiCut.end())
	{
		return false;
	}
	bool bAny = false;
	for (int iTry = 0; iTry < 2 && plot()->isRoute(); iTry++)
	{
		CvUnit* pBest = NULL;
		for (CLLNode<IDInfo>* pNode = getGroup()->headUnitNode(); pNode != NULL; pNode = getGroup()->nextUnitNode(pNode))
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			if (pLoopUnit != NULL && pLoopUnit->canMove() && pLoopUnit->bombardRate() <= 0 && pLoopUnit->canPillage(plot())
				&& (pBest == NULL || pLoopUnit->getDamage() > pBest->getDamage()))
			{
				pBest = pLoopUnit;
			}
		}
		if (pBest == NULL || !pBest->pillage())
		{
			break;
		}
		bAny = true;
		CvString szLine;
		szLine.Format("%S pillages (%d,%d) to cut off %S: %s", pBest->getName().GetCString(), getX_INLINE(), getY_INLINE(), pTarget->getName().GetCString(),
			plot()->isRoute() ? "the road is still there" : (pTarget->isWW2Supplied() ? "the road is gone, still supplied" : "CUT OFF"));
		GET_PLAYER(getOwnerINLINE()).AI_ww2StrikePlanLog(szLine.GetCString());
	}
	return bAny;
}

// WWII in the Pacific+ (Tigranes, build 35): this unit's part in its owner's strike plan (see CvPlayerAI::
// AI_ww2StrikePlanTarget in CvWW2TaskForce.cpp). A bomber in range bombs the target city's defenses while any are left,
// then flies an air strike on its defenders; a warship in range (not in a task force, not a raider) fires range
// bombardment; a land attacker next to the city waits while the plan says so. Once a turn per unit, so it cannot loop.
// Cost: one cached plan lookup and a distance test; the mission checks only for a unit in range.
bool CvUnitAI::AI_ww2StrikePlanMove()
{
	if (isCargo() || isHuman())
	{
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2PlanActTurn == iTurn)
	{
		return false;
	}
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvPlot* pTarget = kPlayer.AI_ww2StrikePlanTarget();
	if (pTarget == NULL)
	{
		return false;
	}
	CvCity* pCity = pTarget->getPlotCity();
	if (pCity == NULL)
	{
		return false;
	}
	int iDist = plotDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
	CvString szLine;

	if (getDomainType() == DOMAIN_AIR)
	{
		if (AI_getUnitAIType() != UNITAI_ATTACK_AIR || isSuicide() || iDist > airRange() || isMadeAttack() || !canMove())
		{
			return false;
		}
		if (getDamage() * 2 > maxHitPoints() || AI_ww2RaidSurvivalPercent(pTarget) < ww2PlanSurvival())
		{
			return false;
		}
		// build 36: WW2_AI_CUT_BOMBERS bombers a turn go for a road whose loss cuts the city off
		std::vector<int> aiCut;
		kPlayer.AI_ww2SupplyCutPlots(pCity, aiCut);
		for (size_t iCut = 0; iCut < aiCut.size(); iCut++)
		{
			CvPlot* pRoad = GC.getMapINLINE().plotByIndexINLINE(aiCut[iCut]);
			if (canAirBombAt(plot(), pRoad->getX_INLINE(), pRoad->getY_INLINE()) && kPlayer.AI_ww2TakeCutBomber())
			{
				m_iWW2PlanActTurn = iTurn;
				szLine.Format("%S from (%d,%d) bombs the road at (%d,%d) to cut off %S", getName().GetCString(), getX_INLINE(), getY_INLINE(),
					pRoad->getX_INLINE(), pRoad->getY_INLINE(), pCity->getName().GetCString());
				kPlayer.AI_ww2StrikePlanLog(szLine.GetCString());
				getGroup()->pushMission(MISSION_AIRBOMB, pRoad->getX_INLINE(), pRoad->getY_INLINE());
				return true;
			}
		}
		int iDefense = pCity->getDefenseModifier(false);
		// Airbomb Defenses (MISSION_AIRBOMB1): the general airbomb used at first only rolls for population, so 251 raids in
		// five games lowered nothing. At the Fortifications floor the planes go on to strike the defenders
		if (getWW2DefenseRaidCut(pTarget) > 0)
		{
			m_iWW2PlanActTurn = iTurn;
			szLine.Format("%S from (%d,%d) bombs the defenses of %S (%d%% before)", getName().GetCString(), getX_INLINE(), getY_INLINE(),
				pCity->getName().GetCString(), iDefense);
			kPlayer.AI_ww2StrikePlanLog(szLine.GetCString());
			getGroup()->pushMission(MISSION_AIRBOMB1, pTarget->getX_INLINE(), pTarget->getY_INLINE());
			return true;
		}
		if (canMoveInto(pTarget, true))
		{
			m_iWW2PlanActTurn = iTurn;
			szLine.Format("%S from (%d,%d) flies an air strike on %S (defenses %d%%)", getName().GetCString(), getX_INLINE(), getY_INLINE(),
				pCity->getName().GetCString(), iDefense);
			kPlayer.AI_ww2StrikePlanLog(szLine.GetCString());
			getGroup()->pushMission(MISSION_MOVE_TO, pTarget->getX_INLINE(), pTarget->getY_INLINE());
			return true;
		}
		return false;
	}

	if (getDomainType() == DOMAIN_SEA)
	{
		if (bombardRate() <= 0 || iDist > getDCMBombRange() || hasCargo() || isWW2Raider(this) || kPlayer.AI_ww2TaskForceIndex(this) >= 0)
		{
			return false;
		}
		if (canBombardAtRanged(plot(), pTarget->getX_INLINE(), pTarget->getY_INLINE()))
		{
			m_iWW2PlanActTurn = iTurn;
			szLine.Format("%S from (%d,%d) fires on %S (defenses %d%%)", getName().GetCString(), getX_INLINE(), getY_INLINE(),
				pCity->getName().GetCString(), pCity->getDefenseModifier(false));
			kPlayer.AI_ww2StrikePlanLog(szLine.GetCString());
			getGroup()->pushMission(MISSION_RBOMBARD, pTarget->getX_INLINE(), pTarget->getY_INLINE());
			return true;
		}
		return false;
	}

	if (iDist == 1 && kPlayer.AI_ww2StrikePlanHolds(this))
	{
		m_iWW2PlanActTurn = iTurn;
		AI_ww2PillageSupplyRoad(pCity); // build 36
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 31): Japan surrenders only with WW2_AI_SURRENDER_MAX_SHIPS (5) or fewer carriers and
// battleships, and in the 21 Dec 2026 full game that very likely held the surrender up for years. From turn
// WW2_AI_CAPITAL_STRIKE_TURN, while Japan has more, bombers of its AI enemies go first for a carrier or battleship they can
// see within their range, in port or at sea, and prefer a damaged one so that it does not get away to repair. Only planes
// that can sink a ship (build 35: every plane can), and not into a sky where most would be shot down. Same planes, same damage, same odds; only the
// choice of target. Cost: a few class counts, then one pass over Japan's units per plane.
bool CvUnitAI::AI_ww2CapitalShipStrike()
{
	int iFirstTurn = GC.getDefineINT("WW2_AI_CAPITAL_STRIKE_TURN");
	if (isHuman() || iFirstTurn <= 0 || GC.getGameINLINE().getGameTurn() < iFirstTurn || isSuicide() || !canAirAttack())
	{
		return false;
	}
	if (airRange() <= 0)
	{
		return false;
	}
	static int iJapanCiv = -2;
	static int aiClass[6];
	if (iJapanCiv == -2)
	{
		// the same classes as SURRENDER_SHIP_CLASSES in WW2Surrender.py
		const char* aszClass[6] = {"UNITCLASS_CARRIER", "UNITCLASS_CARRIER_2", "UNITCLASS_MODERN_CARRIER",
			"UNITCLASS_BATTLESHIP", "UNITCLASS_BATTLESHIP_2", "UNITCLASS_BATTLESHIP_3"};
		for (int iI = 0; iI < 6; iI++)
		{
			aiClass[iI] = GC.getInfoTypeForString(aszClass[iI], true);
		}
		iJapanCiv = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayer& kJapan = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kJapan.isAlive() || iJapanCiv < 0 || kJapan.getCivilizationType() != iJapanCiv || !atWar(kJapan.getTeam(), getTeam()))
		{
			continue;
		}
		int iShips = 0;
		for (int iI = 0; iI < 6; iI++)
		{
			if (aiClass[iI] >= 0)
			{
				iShips += kJapan.getUnitClassCount((UnitClassTypes)aiClass[iI]);
			}
		}
		if (iShips <= GC.getDefineINT("WW2_AI_SURRENDER_MAX_SHIPS"))
		{
			return false;
		}
		int iMinSurvival = GC.getDefineINT("WW2_AI_CAPITAL_STRIKE_MIN_SURVIVAL");
		int iBestValue = 0;
		CvPlot* pBestPlot = NULL;
		int iLoop;
		for (CvUnit* pShip = kJapan.firstUnit(&iLoop); pShip != NULL; pShip = kJapan.nextUnit(&iLoop))
		{
			if (pShip->getDomainType() != DOMAIN_SEA || pShip->isDead())
			{
				continue;
			}
			bool bCapital = false;
			for (int iI = 0; iI < 6 && !bCapital; iI++)
			{
				bCapital = (aiClass[iI] >= 0 && pShip->getUnitClassType() == aiClass[iI]);
			}
			CvPlot* pPlot = pShip->plot();
			if (!bCapital || pPlot == NULL || atPlot(pPlot) || plotDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > airRange()
				|| !pPlot->isVisible(getTeam(), false))
			{
				continue;
			}
			int iValue = 100 + (100 * pShip->getDamage()) / std::max(1, pShip->maxHitPoints());
			if (iValue <= iBestValue)
			{
				continue;
			}
			int iSurvival = AI_ww2RaidSurvivalPercent(pPlot);
			iValue = (iValue * iSurvival) / 100;
			if (iSurvival < iMinSurvival || iValue <= iBestValue)
			{
				continue;
			}
			if (pPlot->isCity())
			{
				if (!canAirBomb4(plot()) || !canAirBomb4At(plot(), pPlot->getX_INLINE(), pPlot->getY_INLINE()))
				{
					continue;
				}
			}
			else if (!pPlot->isWater() || !canMoveInto(pPlot, true))
			{
				continue;
			}
			iBestValue = iValue;
			pBestPlot = pPlot;
		}
		if (pBestPlot == NULL)
		{
			return AI_ww2ScoutPorts();
		}
		CvString szLine;
		szLine.Format("Turn %d: %S %S at (%d,%d) goes for a Japanese carrier or battleship %s (%d,%d); Japan has %d\n", GC.getGameINLINE().getGameTurn(),
			GET_PLAYER(getOwnerINLINE()).getCivilizationShortDescription(), getName().GetCString(), getX_INLINE(), getY_INLINE(),
			pBestPlot->isCity() ? "in port at" : "at sea at", pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iShips);
		gDLL->logMsg("WW2_AirRaids.log", szLine);
		getGroup()->pushMission(pBestPlot->isCity() ? MISSION_PORT_AIRBOMB : MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 31): on turn 140 of game 13 seven of Japan's last ten big ships lay in Marcus and
// Tsingtao for more than ten turns. No Allied unit saw them, so no bomber, warship or task force went there. A bomber with no
// big ship in sight now flies an ordinary recon mission over a Japanese port it cannot see, at most WW2_AI_PORT_SCOUTS planes
// of a nation at a time; the planes after it attack what it finds. A port where big ships were seen lately comes first, the
// others by chance. Same recon rules and losses as for everybody.
static int ww2RaiderDefine(const char* szName, int iDefault);

bool CvUnitAI::AI_ww2ScoutPorts()
{
	if (isHuman() || !canRecon(plot()))
	{
		return false;
	}
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	int iScouts = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() == DOMAIN_AIR && pLoopUnit->getReconPlot() != NULL)
		{
			iScouts++;
		}
	}
	if (iScouts >= ww2RaiderDefine("WW2_AI_PORT_SCOUTS", 5))
	{
		return false;
	}
	CvPlayer& kJapan = GET_PLAYER((PlayerTypes)0);
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	for (CvCity* pCity = kJapan.firstCity(&iLoop); pCity != NULL; pCity = kJapan.nextCity(&iLoop))
	{
		CvPlot* pPlot = pCity->plot();
		if (pPlot->isVisible(getTeam(), false) || !pPlot->isRevealed(getTeam(), false) || pCity->waterArea() == NULL
			|| pCity->waterArea()->getNumTiles() < 40 || !canReconAt(plot(), pPlot->getX_INLINE(), pPlot->getY_INLINE()))
		{
			continue;
		}
		int iValue = 1 + GC.getGameINLINE().getSorenRandNum(100, "WW2 port scout") + 100 * std::min(9, kPlayer.AI_ww2KnownPortShips(pPlot));
		if (iValue > iBestValue)
		{
			iBestValue = iValue;
			pBestPlot = pPlot;
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	CvString szLine;
	szLine.Format("Turn %d: %S %S at (%d,%d) scouts the Japanese port at (%d,%d) for carriers and battleships\n", GC.getGameINLINE().getGameTurn(),
		kPlayer.getCivilizationShortDescription(), getName().GetCString(), getX_INLINE(), getY_INLINE(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	gDLL->logMsg("WW2_AirRaids.log", szLine);
	getGroup()->pushMission(MISSION_RECON, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}

bool CvUnitAI::AI_portAirbomb(int iRange)
{
	PROFILE_FUNC();

	FAssert(canMove());
	if (!canAirBomb4(plot()))
	{
		return false;
	}

	// WWII in the Pacific+ (build 23): every caller passes range 0, which AI_searchRange turns into a search
	// radius of 0, so the AI never found a port to raid. Look at the enemy cities within the plane's air range
	// instead (a few hundred cities at most, cheaper than a square of map tiles). The interception odds are
	// worked out only for a port that could beat the best one so far, and canAirBomb4At (which walks every
	// enemy unit) only for the final pick.
	(void)iRange;
	int iAirRange = airRange();
	if (iAirRange <= 0)
	{
		return false;
	}
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;

	for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kEnemy.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kEnemy.nextCity(&iLoop))
		{
			CvPlot* pLoopPlot = pLoopCity->plot();
			if (atPlot(pLoopPlot) || plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()) > iAirRange)
			{
				continue;
			}
			if (!pLoopPlot->isVisible(getTeam(), false))
			{
				continue;
			}
			// WWII in the Pacific+ (Tigran): the raid hits one ship picked with weight strength squared, so value
			// a port by the strength-squared-weighted mean strength of its healthy ships (big ships attract the
			// bombs), times the chance to get past the interceptors.
			int iWeightSum = 0;
			int iWeightedStr = 0;
			int iCount = 0;
			CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
				if (pLoopUnit->getDomainType() == DOMAIN_SEA && !pLoopUnit->isDead() && isEnemy(pLoopUnit->getTeam()))
				{
					int iStr = std::max(1, GC.getUnitInfo(pLoopUnit->getUnitType()).getCombat());
					iWeightSum += iStr * iStr;
					iWeightedStr += iStr * iStr * iStr * (100 - (pLoopUnit->getDamage() * 100) / std::max(1, pLoopUnit->maxHitPoints())) / 100;
					iCount++;
				}
			}
			if (iCount == 0)
			{
				continue;
			}
			int iValue = (10 * iWeightedStr) / std::max(1, iWeightSum) + iCount;
			if (iValue <= iBestValue)
			{
				continue; // the interception odds can only lower it
			}
			iValue = (iValue * AI_ww2RaidSurvivalPercent(pLoopPlot)) / 100;
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (pBestPlot != NULL && canAirBomb4At(plot(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE()))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_PORT_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}
// Stolenrays - PA: Port Airbomb END
// Stolenrays - HA: Hangar Airbomb START
bool CvUnitAI::AI_hangarAirbomb(int iRange, int iMinPlanes)
{
	PROFILE_FUNC();

	FAssert(canMove());
	if (!canAirBomb6(plot()))
	{
		return false;
	}

	// WWII in the Pacific+ (build 23): every caller passes range 0, which AI_searchRange turns into a search
	// radius of 0, so the AI never found an airfield to raid. Look at the enemy cities within the plane's air
	// range instead, as AI_portAirbomb does. iMinPlanes: the airfield must hold at least this many parked enemy
	// planes (the early call in AI_attackAirMove asks for WW2_AI_HANGAR_FIRST_PLANES, so bombers still hit city
	// defenses before a landing unless an airfield is busy).
	(void)iRange;
	iMinPlanes = std::max(1, iMinPlanes);
	int iAirRange = airRange();
	if (iAirRange <= 0)
	{
		return false;
	}
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;

	for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kEnemy.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kEnemy.nextCity(&iLoop))
		{
			CvPlot* pLoopPlot = pLoopCity->plot();
			if (atPlot(pLoopPlot) || plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()) > iAirRange)
			{
				continue;
			}
			if (!pLoopPlot->isVisible(getTeam(), false))
			{
				continue;
			}
			// WWII in the Pacific+ (Tigran): a hit destroys or damages one random parked plane (not those on
			// intercept duty), so value an airfield by the mean cost of its parked planes plus their number, times
			// the chance to get past the interceptors.
			int iCostSum = 0;
			int iCount = 0;
			CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
				if (pLoopUnit->getDomainType() == DOMAIN_AIR && !pLoopUnit->isDead() && isEnemy(pLoopUnit->getTeam()) && pLoopUnit->getGroup()->getActivityType() != ACTIVITY_INTERCEPT)
				{
					iCostSum += std::max(10, GC.getUnitInfo(pLoopUnit->getUnitType()).getProductionCost());
					iCount++;
				}
			}
			if (iCount < iMinPlanes)
			{
				continue;
			}
			int iValue = iCostSum / (10 * iCount) + iCount;
			if (iValue <= iBestValue)
			{
				continue; // the interception odds can only lower it
			}
			iValue = (iValue * AI_ww2RaidSurvivalPercent(pLoopPlot)) / 100;
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (pBestPlot != NULL && canAirBomb6At(plot(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE()))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_HANGAR_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}
// Stolenrays - HA: Hangar Airbomb END
/************************************************************************************************/
/* DCM                            END                                               Glider1     */
/************************************************************************************************/

// WWII in the Pacific+ (Tigranes, build 12): AI airlift. Only the four Air Transport cities (Omsk, Dinjan, Tokyo,
// San Francisco) can airlift, so this costs nothing for every other unit: the first test fails unless the unit
// stands in a city with an unused airlift this turn. Typical case: British reinforcement events drop Chinese
// artillery and garrisons at Dinjan (Assam); the AI used to walk them through the jungle to Yunnan, while
// historically they flew over the Hump. Any own city that needs troops can be the destination.
/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 14): Aerial Mining, AI                                 */
/* Bombers (not carrier planes) mine the Coast tiles next to enemy cities about one turn in      */
/* three, when interceptors are unlikely to stop them. Destroyers sweep enemy mines on their     */
/* tile, or sail to one within 4 tiles when healthy and alone. Other AI ships do not path        */
/* through enemy minefields (see pathValid).                                                    */
/* Cost: the bomber search looks at the 8 tiles around each enemy city in range; the destroyer   */
/* search reads 81 tiles and only plans a path to tiles that hold mines.                        */
/************************************************************************************************/
bool CvUnitAI::AI_ww2LayMines()
{
	if (getDomainType() == DOMAIN_SEA)
	{
		return AI_ww2NavalLayMines();
	}
	if (getDomainType() != DOMAIN_AIR || isCargo() || !canMove() || !canWW2LayMines(plot()))
	{
		return false;
	}
	if (getDamage() * 3 > maxHitPoints())
	{
		return false;
	}
	if (GC.getGameINLINE().getSorenRandNum(3, "AI lay mines") != 0)
	{
		return false;
	}

	int iRange = airRange();
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kEnemy.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kEnemy.nextCity(&iLoop))
		{
			if (!pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			{
				continue;
			}
			if (plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()) > iRange + 1)
			{
				continue;
			}
			for (int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
			{
				CvPlot* pLoopPlot = plotDirection(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), (DirectionTypes)iDir);
				if (pLoopPlot == NULL || !canWW2LayMinesAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
				{
					continue;
				}
				int iValue = 10 + pLoopCity->getPopulation();
				if (pLoopCity->isWorkingPlot(pLoopPlot))
				{
					iValue += 10;
				}
				iValue *= (WW2_MAX_MINES - getWW2MineCount(pLoopPlot));
				iValue += GC.getGameINLINE().getSorenRandNum(5, "AI mine tile");
				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = pLoopPlot;
				}
			}
		}
	}

	if (pBestPlot == NULL || AI_ww2RaidSurvivalPercent(pBestPlot) < 70)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_WW2_LAY_MINES, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}

// WWII in the Pacific+ (Tigranes, build 30): an empty Transport or the Hilfskreuzer lays one mine when it
// already stands on an empty Coast tile in an enemy's waters, sailing alone, not badly hurt, with no enemy
// unit in sight next to it. It never sails anywhere to mine, and it never adds to a minefield (each tile gets
// one AI ship mine, then the ship carries on with its normal orders next turn), so it cannot stay on one tile
// or loop. Half the time it skips the chance. Cost: one tile test, plus 9 tiles only when that passes.
bool CvUnitAI::AI_ww2NavalLayMines()
{
	if (!isWW2NavalMineLayer(getUnitType()) || !canMove() || hasCargo())
	{
		return false;
	}
	CvPlot* pPlot = plot();
	if (!pPlot->isOwned() || !atWar(pPlot->getTeam(), getTeam()) || getWW2MineCount(pPlot) > 0)
	{
		return false;
	}
	if (getGroup()->getNumUnits() != 1 || getDamage() * 3 > maxHitPoints())
	{
		return false;
	}
	if (!canWW2LayMinesAt(pPlot, getX_INLINE(), getY_INLINE()))
	{
		return false;
	}
	for (int iDX = -1; iDX <= 1; iDX++)
	{
		for (int iDY = -1; iDY <= 1; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot != NULL && pLoopPlot->isVisibleEnemyUnit(this))
			{
				return false;
			}
		}
	}
	if (GC.getGameINLINE().getSorenRandNum(2, "AI ship lay mine") != 0)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_WW2_LAY_MINES, getX_INLINE(), getY_INLINE());
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 30; Tigran, 21 Dec 2026: "Do they even understand what is their purpose?" and
// "Submarines I and II must be pirates across the board"): the raiders (isWW2Raider: the Hilfskreuzers and every
// Submarine I and II of every nation, the Monsun U-boats included; not the I-400). In the long build 30 run they had the
// submarines' "reserve" AI: the Hilfskreuzers sat in port at Sibu under bombing, Thor and U-188 sailed in Japan's task
// forces, and no raider kill or pillage was logged. Now an AI raider works alone: it repairs in port, slips away from
// enemy warships that can see it, sinks lone Merchant Ships, troop ships and weak warships it can beat, pillages enemy
// sea improvements near it, and otherwise cruises to a station off an enemy coastal city and loiters there a few turns.
// Stock BtS "pirate" AI was not used: its blockade search tries a path to about a quarter of all water tiles for every
// pirate every turn (thousands of path searches on this map).
// Cost per raider per update: one look at the tiles within 12 of it, at most 3 path searches to attack, 3 to pillage,
// 3 to evade and 1 to keep a station (a new station, about one turn in four: one pass over enemy cities and 3 more path
// searches). No loops: every branch pushes one mission or returns false, and AI_update's loop guard still applies.
// ---------------------------------------------------------------------------------------------------------------

static int ww2RaiderDefine(const char* szName, int iDefault)
{
	int iValue = GC.getDefineINT(szName);
	return (iValue > 0) ? iValue : iDefault;
}

static bool ww2IsMerchantShip(const CvUnit* pUnit)
{
	static UnitClassTypes eMerchant = NO_UNITCLASS;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eMerchant = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_WORKBOAT", true);
		bLookedUp = true;
	}
	return (eMerchant != NO_UNITCLASS && pUnit->getUnitClassType() == eMerchant);
}

// what a raider wants on this tile: Merchant Ships 100 each, troop ships 80 (+20 a unit aboard), other unarmed
// ships 40, warships 30; 0 for a tile with two or more enemy warships (a fleet) or nothing it can see
static int ww2RaiderTargetValue(const CvUnit* pRaider, const CvPlot* pPlot)
{
	int iValue = 0;
	int iWarships = 0;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoopUnit == NULL || pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo()
			|| !pRaider->isEnemy(pLoopUnit->getTeam(), pPlot) || pLoopUnit->isInvisible(pRaider->getTeam(), false))
		{
			continue;
		}
		if (ww2IsMerchantShip(pLoopUnit))
		{
			iValue += 100;
		}
		else if (pLoopUnit->cargoSpace() > 0 && pLoopUnit->domainCargo() == DOMAIN_LAND && pLoopUnit->getInvisibleType() == NO_INVISIBLE)
		{
			iValue += 80 + 20 * pLoopUnit->getCargo();
		}
		else if (pLoopUnit->canAttack())
		{
			iWarships++;
			iValue += 30;
		}
		else
		{
			iValue += 40;
		}
	}
	return (iWarships >= 2) ? 0 : iValue;
}

// enemy warships within iRange that the raider can see and that can see it: 1 each, 2 for one stronger than the raider.
// iSumX/iSumY add up their offsets from the raider (to sail the other way).
static int ww2RaiderThreat(const CvUnit* pRaider, int iRange, int& iSumX, int& iSumY)
{
	int iThreat = 0;
	iSumX = 0;
	iSumY = 0;
	int iOwnStrength = pRaider->currEffectiveStr(NULL, NULL);
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pRaider->getX_INLINE(), pRaider->getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isVisible(pRaider->getTeam(), false))
			{
				continue;
			}
			CLLNode<IDInfo>* pNode = pLoopPlot->headUnitNode();
			while (pNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = pLoopPlot->nextUnitNode(pNode);
				if (pLoopUnit == NULL || pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo() || !pLoopUnit->canAttack()
					|| ww2IsMerchantShip(pLoopUnit) || !pRaider->isEnemy(pLoopUnit->getTeam(), pLoopPlot)
					|| pLoopUnit->isInvisible(pRaider->getTeam(), false) || pRaider->isInvisible(pLoopUnit->getTeam(), false))
				{
					continue;
				}
				int iWeight = (pLoopUnit->currEffectiveStr(NULL, NULL) > iOwnStrength) ? 2 : 1;
				iThreat += iWeight;
				iSumX += iDX * iWeight;
				iSumY += iDY * iWeight;
			}
		}
	}
	return iThreat;
}

// WWII in the Pacific+ (Tigranes, build 36): a Hilfskreuzer strikes hard but is as weak as a Transport when attacked.
// True if it would fight a warship on pTarget where another enemy warship within 3 tiles could hit it back: one the
// raider's team sees, whose own team sees hidden ships on pTarget. Merchant Ships and troop ships are worth the risk.
// Cost: 49 tiles, only for a target already within reach at good odds.
static bool ww2RaiderHitBackAt(const CvUnit* pRaider, const CvPlot* pTarget)
{
	bool bPrey = false;
	CvUnit* pFoe = NULL;
	int iOthers = 0;
	for (int iDX = -3; iDX <= 3; iDX++)
	{
		for (int iDY = -3; iDY <= 3; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pTarget->getX_INLINE(), pTarget->getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isVisible(pRaider->getTeam(), false))
			{
				continue;
			}
			CLLNode<IDInfo>* pNode = pLoopPlot->headUnitNode();
			while (pNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = pLoopPlot->nextUnitNode(pNode);
				if (pLoopUnit == NULL || pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo()
					|| !pRaider->isEnemy(pLoopUnit->getTeam(), pLoopPlot) || pLoopUnit->isInvisible(pRaider->getTeam(), false))
				{
					continue;
				}
				const bool bWarship = (pLoopUnit->canAttack() && !pLoopUnit->isWW2CargoShip());
				if (pLoopPlot == pTarget)
				{
					if (bWarship)
					{
						pFoe = pLoopUnit;
					}
					else
					{
						bPrey = true;
					}
				}
				else if (bWarship && (pRaider->getInvisibleType() == NO_INVISIBLE || pTarget->isInvisibleVisible(pLoopUnit->getTeam(), pRaider->getInvisibleType())))
				{
					iOthers++;
				}
			}
		}
	}
	return (pFoe != NULL && !bPrey && iOthers > 0);
}

void CvUnitAI::AI_ww2RaiderLog(const char* szWhat, const CvPlot* pPlot) const
{
	CvString szLine;
	if (pPlot != NULL)
	{
		szLine.Format("%s %d,%d", szWhat, pPlot->getX_INLINE(), pPlot->getY_INLINE());
		CvCity* pCity = GC.getMapINLINE().findCity(pPlot->getX_INLINE(), pPlot->getY_INLINE(), NO_PLAYER, NO_TEAM, false);
		if (pCity != NULL && plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()) <= 4)
		{
			CvString szCity;
			szCity.Format(" (near %S)", pCity->getName().GetCString());
			szLine += szCity;
		}
	}
	else
	{
		szLine = szWhat;
	}
	logWW2Raider(this, szLine.GetCString());
}

// the whole turn of an AI raider; always pushes a mission
void CvUnitAI::AI_ww2RaiderMove()
{
	// a raider sails alone: anything that joined its group leaves it
	if (getGroup()->getNumUnits() > 1)
	{
		std::vector<CvUnit*> aOthers;
		CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = getGroup()->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit != this)
			{
				aOthers.push_back(pLoopUnit);
			}
		}
		for (size_t i = 0; i < aOthers.size(); i++)
		{
			aOthers[i]->joinGroup(NULL);
		}
	}

	int iRepairPercent = ww2RaiderDefine("WW2_RAIDER_REPAIR_PERCENT", 40);
	CvPlot* pHere = plot();
	bool bInPort = (pHere->isCity() && pHere->getTeam() == getTeam());

	// 1. repairs: in port until nearly whole (more than 10% damage), at sea once badly hurt.
	// Build 35: a Hilfskreuzer heals at sea (isWW2HealsAtSea), so a badly hurt one stops and heals where it is when no
	// enemy can reach it within 2 tiles, and sails to port only when one can. Cost: one danger count of 25 tiles.
	if (!bInPort && isWW2HealsAtSea() && getDamage() * 100 > maxHitPoints() * iRepairPercent && canHeal(pHere)
		&& GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pHere, 2, false) == 0)
	{
		AI_ww2RaiderLog("heals at sea, at", pHere);
		getGroup()->pushMission(MISSION_HEAL);
		return;
	}
	if (AI_ww2ShipToPort(bInPort ? 10 : iRepairPercent, 12))
	{
		if (!bInPort) // repairing in port shows in the start-of-turn status lines
		{
			AI_ww2RaiderLog("sails to port to repair, from", plot());
		}
		return;
	}

	// 2. a target it can reach and beat this turn
	if (AI_ww2RaiderAttack())
	{
		return;
	}

	// 3. enemy warships close by that can see it: sail away
	if (!bInPort && AI_ww2RaiderEvade())
	{
		return;
	}

	// 4. an enemy sea improvement next to it
	if (!bInPort && AI_ww2RaiderPillage())
	{
		return;
	}

	// 5. cruise to, or keep, a station off an enemy coastal city
	if (AI_ww2RaiderPatrol())
	{
		return;
	}

	// 6. nowhere to go: home, else wait
	if (!bInPort && AI_retreatToCity())
	{
		AI_ww2RaiderLog("no target, sails home", NULL);
		return;
	}
	getGroup()->pushMission(MISSION_SKIP);
}

bool CvUnitAI::AI_ww2RaiderAttack()
{
	if (isMadeAttack() || !canAttack() || !canMove())
	{
		return false;
	}
	int iOdds = ww2RaiderDefine("WW2_RAIDER_ATTACK_ODDS", 65);
	int iRange = std::max(1, std::min(baseMoves(), 12));
	// best three by value x odds / distance, then a path check for each (one turn at most)
	CvPlot* apBest[3] = {NULL, NULL, NULL};
	int aiBest[3] = {0, 0, 0};
	int aiOdds[3] = {0, 0, 0};
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isWater() || pLoopPlot->isCity() || atPlot(pLoopPlot) || !AI_plotValid(pLoopPlot)
				|| !pLoopPlot->isVisibleEnemyUnit(this) || isWW2KnownMinedAgainst(pLoopPlot, getTeam()))
			{
				continue;
			}
			int iValue = ww2RaiderTargetValue(this, pLoopPlot);
			if (iValue <= 0)
			{
				continue;
			}
			int iPlotOdds = getGroup()->AI_attackOdds(pLoopPlot, true);
			if (iPlotOdds < iOdds)
			{
				continue;
			}
			// build 36: no fight with a warship when another one can hit the weak Hilfskreuzer back (submarines as before)
			if (isWW2HealsAtSea() && ww2RaiderHitBackAt(this, pLoopPlot))
			{
				continue;
			}
			iValue = iValue * iPlotOdds / (2 + plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()));
			int iSlot = 3;
			while (iSlot > 0 && iValue > aiBest[iSlot - 1])
			{
				iSlot--;
			}
			if (iSlot < 3)
			{
				for (int iI = 2; iI > iSlot; iI--)
				{
					aiBest[iI] = aiBest[iI - 1];
					apBest[iI] = apBest[iI - 1];
					aiOdds[iI] = aiOdds[iI - 1];
				}
				aiBest[iSlot] = iValue;
				apBest[iSlot] = pLoopPlot;
				aiOdds[iSlot] = iPlotOdds;
			}
		}
	}
	for (int iI = 0; iI < 3; iI++)
	{
		int iPathTurns;
		if (apBest[iI] != NULL && generatePath(apBest[iI], 0, true, &iPathTurns) && iPathTurns <= 1)
		{
			CvString szWhat;
			szWhat.Format("attacks (odds %d%%) at", aiOdds[iI]);
			AI_ww2RaiderLog(szWhat.GetCString(), apBest[iI]);
			getGroup()->pushMission(MISSION_MOVE_TO, apBest[iI]->getX_INLINE(), apBest[iI]->getY_INLINE());
			return true;
		}
	}
	return false;
}

bool CvUnitAI::AI_ww2RaiderEvade()
{
	int iSumX, iSumY;
	int iThreat = ww2RaiderThreat(this, 3, iSumX, iSumY);
	if (iThreat < 2 || !canMove())
	{
		return false;
	}
	// straight away from the threats, then 45 degrees to either side; the first tile on the way out, from far to near
	int iDirX = (iSumX > 0) ? -1 : ((iSumX < 0) ? 1 : 0);
	int iDirY = (iSumY > 0) ? -1 : ((iSumY < 0) ? 1 : 0);
	if (iDirX == 0 && iDirY == 0)
	{
		iDirX = (GC.getGameINLINE().getSorenRandNum(2, "WW2 raider evade") == 0) ? 1 : -1;
	}
	int aiTryX[3] = {iDirX, iDirX, iDirX};
	int aiTryY[3] = {iDirY, iDirY, iDirY};
	if (iDirX == 0)
	{
		aiTryX[1] = 1; aiTryX[2] = -1;
	}
	else if (iDirY == 0)
	{
		aiTryY[1] = 1; aiTryY[2] = -1;
	}
	else
	{
		aiTryX[1] = 0; aiTryY[2] = 0;
	}
	int iDistance = std::max(2, std::min(baseMoves(), 8));
	int iPaths = 0;
	for (int iTry = 0; iTry < 3 && iPaths < 3; iTry++)
	{
		for (int iStep = iDistance; iStep >= 2; iStep--)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), aiTryX[iTry] * iStep, aiTryY[iTry] * iStep);
			if (pLoopPlot == NULL || !pLoopPlot->isWater() || pLoopPlot->isCity() || !AI_plotValid(pLoopPlot)
				|| pLoopPlot->isVisibleEnemyUnit(this) || isWW2KnownMinedAgainst(pLoopPlot, getTeam()))
			{
				continue;
			}
			iPaths++;
			int iPathTurns;
			if (generatePath(pLoopPlot, 0, true, &iPathTurns) && iPathTurns <= 1)
			{
				CvString szWhat;
				szWhat.Format("evades %d enemy warship(s) that can see it, to", iThreat);
				AI_ww2RaiderLog(szWhat.GetCString(), pLoopPlot);
				getGroup()->pushMission(MISSION_MOVE_TO, pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
				return true;
			}
			break; // one path search per direction
		}
	}
	return false;
}

bool CvUnitAI::AI_ww2RaiderPillage()
{
	if (!m_pUnitInfo->isPillage() || isMadeAttack() || !canMove())
	{
		return false;
	}
	CvPlot* apNear[3] = {NULL, NULL, NULL};
	int aiNear[3] = {MAX_INT, MAX_INT, MAX_INT};
	for (int iDX = -2; iDX <= 2; iDX++)
	{
		for (int iDY = -2; iDY <= 2; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isWater() || !pLoopPlot->isOwned() || pLoopPlot->getImprovementType() == NO_IMPROVEMENT
				|| !isEnemy(pLoopPlot->getTeam(), pLoopPlot) || !canPillage(pLoopPlot) || pLoopPlot->isVisibleEnemyUnit(this)
				|| isWW2KnownMinedAgainst(pLoopPlot, getTeam()) || (!atPlot(pLoopPlot) && !AI_plotValid(pLoopPlot)))
			{
				continue;
			}
			int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
			int iSlot = 3;
			while (iSlot > 0 && iDistance < aiNear[iSlot - 1])
			{
				iSlot--;
			}
			if (iSlot < 3)
			{
				for (int iI = 2; iI > iSlot; iI--)
				{
					aiNear[iI] = aiNear[iI - 1];
					apNear[iI] = apNear[iI - 1];
				}
				aiNear[iSlot] = iDistance;
				apNear[iSlot] = pLoopPlot;
			}
		}
	}
	for (int iI = 0; iI < 3; iI++)
	{
		if (apNear[iI] == NULL)
		{
			break;
		}
		if (atPlot(apNear[iI]))
		{
			AI_ww2RaiderLog("pillages at", apNear[iI]);
			getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, apNear[iI]);
			return true;
		}
		int iPathTurns;
		if (generatePath(apNear[iI], 0, true, &iPathTurns) && iPathTurns <= 1)
		{
			AI_ww2RaiderLog("sails to pillage at", apNear[iI]);
			getGroup()->pushMission(MISSION_MOVE_TO, apNear[iI]->getX_INLINE(), apNear[iI]->getY_INLINE(), 0, false, false, MISSIONAI_PILLAGE, apNear[iI]);
			return true;
		}
	}
	return false;
}

// a station: a water tile 2 tiles from an enemy coastal city on the raider's sea, free of seen enemy units and minefields
// the sea a raider sails: in port its own tile is land, so take the water next to the city
static CvArea* ww2RaiderSea(const CvUnitAI* pRaider)
{
	return pRaider->plot()->isWater() ? pRaider->area() : pRaider->plot()->waterArea();
}

static bool ww2RaiderStationOK(const CvUnitAI* pRaider, const CvPlot* pPlot)
{
	if (pPlot == NULL || !pPlot->isWater() || pPlot->isCity() || pPlot->area() != ww2RaiderSea(pRaider)
		|| pPlot->isVisibleEnemyUnit(pRaider) || isWW2KnownMinedAgainst(pPlot, pRaider->getTeam()))
	{
		return false;
	}
	for (int iDX = -2; iDX <= 2; iDX++)
	{
		for (int iDY = -2; iDY <= 2; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
			if (pLoopPlot != NULL && pLoopPlot->isCity() && pRaider->isEnemy(pLoopPlot->getTeam(), pLoopPlot))
			{
				return true;
			}
		}
	}
	return false;
}

bool CvUnitAI::AI_ww2RaiderPatrol()
{
	if (!canMove())
	{
		return false;
	}
	CvSelectionGroup* pGroup = getGroup();
	int iPathTurns;

	// the station from last turn: sail on to it, or loiter there (a new station one turn in four)
	CvPlot* pStation = (pGroup->AI_getMissionAIType() == MISSIONAI_BLOCKADE) ? pGroup->AI_getMissionAIPlot() : NULL;
	if (pStation != NULL && ww2RaiderStationOK(this, pStation))
	{
		if (atPlot(pStation))
		{
			if (GC.getGameINLINE().getSorenRandNum(4, "WW2 raider loiter") != 0)
			{
				pGroup->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pStation);
				return true;
			}
		}
		else if (generatePath(pStation, 0, true, &iPathTurns))
		{
			CvPlot* pEndTurn = getPathEndTurnPlot();
			if (pEndTurn != NULL && !atPlot(pEndTurn))
			{
				pGroup->pushMission(MISSION_MOVE_TO, pEndTurn->getX_INLINE(), pEndTurn->getY_INLINE(), 0, false, false, MISSIONAI_BLOCKADE, pStation);
				return true;
			}
		}
	}

	// a new station: enemy coastal cities on this sea within WW2_RAIDER_PATROL_RANGE tiles, bigger and nearer first,
	// fewer where another raider already cruises and none guarded by two or more seen enemy warships
	// (build 31: a raider in port never found one, because its tile's area is the land; and one with nothing in range,
	// like those on the US West Coast, now looks twice as far, up to 12 turns away)
	CvArea* pSea = ww2RaiderSea(this);
	if (pSea == NULL)
	{
		return false;
	}
	for (int iPass = 1; iPass <= 2; iPass++)
	{
	int iMaxRange = iPass * ww2RaiderDefine("WW2_RAIDER_PATROL_RANGE", 60);
	CvCity* apBest[3] = {NULL, NULL, NULL};
	int aiBest[3] = {0, 0, 0};
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kEnemy.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kEnemy.nextCity(&iLoop))
		{
			CvPlot* pCityPlot = pLoopCity->plot();
			int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE());
			if (iDistance > iMaxRange || !pCityPlot->isRevealed(getTeam(), false) || !pCityPlot->isAdjacentToArea(pSea))
			{
				continue;
			}
			int iWarships = 0;
			for (int iDX = -2; iDX <= 2 && iWarships < 2; iDX++)
			{
				for (int iDY = -2; iDY <= 2 && iWarships < 2; iDY++)
				{
					CvPlot* pLoopPlot = plotXY(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), iDX, iDY);
					if (pLoopPlot != NULL && pLoopPlot->isWater() && pLoopPlot->isVisible(getTeam(), false))
					{
						iWarships += pLoopPlot->getNumVisibleEnemyDefenders(this);
					}
				}
			}
			if (iWarships >= 2)
			{
				continue;
			}
			int iValue = (pLoopCity->getPopulation() + 4) * 1000 / (iDistance + 15);
			if (kOwner.AI_plotTargetMissionAIs(pCityPlot, MISSIONAI_BLOCKADE, pGroup, 3) > 0)
			{
				iValue /= 4;
			}
			iValue = iValue * (80 + GC.getGameINLINE().getSorenRandNum(41, "WW2 raider station")) / 100;
			int iSlot = 3;
			while (iSlot > 0 && iValue > aiBest[iSlot - 1])
			{
				iSlot--;
			}
			if (iSlot < 3)
			{
				for (int iI = 2; iI > iSlot; iI--)
				{
					aiBest[iI] = aiBest[iI - 1];
					apBest[iI] = apBest[iI - 1];
				}
				aiBest[iSlot] = iValue;
				apBest[iSlot] = pLoopCity;
			}
		}
	}
	int iPaths = 0;
	for (int iI = 0; iI < 3 && iPaths < 3; iI++)
	{
		if (apBest[iI] == NULL)
		{
			break;
		}
		// the 16 tiles 2 away from the city, from a random start
		CvPlot* pCityPlot = apBest[iI]->plot();
		int iStart = GC.getGameINLINE().getSorenRandNum(16, "WW2 raider station tile");
		for (int iK = 0; iK < 16; iK++)
		{
			static const int aiRingX[16] = {-2, -1, 0, 1, 2, 2, 2, 2, 2, 1, 0, -1, -2, -2, -2, -2};
			static const int aiRingY[16] = {2, 2, 2, 2, 2, 1, 0, -1, -2, -2, -2, -2, -2, -1, 0, 1};
			int iRing = (iStart + iK) % 16;
			CvPlot* pLoopPlot = plotXY(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), aiRingX[iRing], aiRingY[iRing]);
			if (!ww2RaiderStationOK(this, pLoopPlot))
			{
				continue;
			}
			iPaths++;
			if (generatePath(pLoopPlot, 0, true, &iPathTurns) && iPathTurns <= 6 * iPass)
			{
				AI_ww2RaiderLog(CvString::format("new station off %S, tile", apBest[iI]->getName().GetCString()).GetCString(), pLoopPlot);
				CvPlot* pEndTurn = getPathEndTurnPlot();
				if (pEndTurn == NULL || atPlot(pEndTurn))
				{
					pGroup->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pLoopPlot);
				}
				else
				{
					pGroup->pushMission(MISSION_MOVE_TO, pEndTurn->getX_INLINE(), pEndTurn->getY_INLINE(), 0, false, false, MISSIONAI_BLOCKADE, pLoopPlot);
				}
				return true;
			}
			break; // one path search per city
		}
	}
	}

	// keep loitering at the old station if no new one was found
	if (pStation != NULL && atPlot(pStation) && ww2RaiderStationOK(this, pStation))
	{
		pGroup->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pStation);
		return true;
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 34; Tigran, 26 Dec 2026, "Add both as fixes"): in the 25 Dec 2026 game a British
// fleet lay off Trincomalee on one Japanese mine from turn 78 to 97 and took 35 hits, 8 ships on turn 96, because only a
// lone destroyer at the head of its own group ever swept, and a fleet that stays on a tile never looks at the mines under
// it. Now, on a tile with an enemy minefield, every destroyer of the group is split off and sweeps there, and the rest of
// the group sails to a free water tile next to it (an own port first). AI paths already keep out of minefields they know
// (pathValid), so the fleet does not come back through it. Cost: on an unmined tile, one feature test; on a mined one, a
// look at the group and the 8 tiles around. Each unit moves or sweeps once, so it cannot loop.
bool CvUnitAI::AI_ww2LeaveOrSweepMinefield()
{
	CvPlot* pPlot = plot();
	if (getDomainType() != DOMAIN_SEA || isCargo() || !isWW2KnownMinedAgainst(pPlot, getTeam()))
	{
		return false;
	}
	CvSelectionGroup* pGroup = getGroup();
	std::vector<CvUnit*> aSweepers;
	std::vector<CvUnit*> aOthers;
	CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pGroup->nextUnitNode(pNode);
		if (pLoopUnit == NULL)
		{
			continue;
		}
		if (pLoopUnit->canWW2SweepMines(pPlot, false))
		{
			aSweepers.push_back(pLoopUnit);
		}
		else
		{
			aOthers.push_back(pLoopUnit);
		}
	}
	if (aOthers.empty())
	{
		if (aSweepers.empty())
		{
			return false;
		}
		pGroup->pushMission(MISSION_WW2_SWEEP_MINES);
		return true;
	}

	// The rest of the group leaves: the best free water tile next to this one, an own city first
	CvUnit* pLeader = aOthers[0];
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	if (pLeader->canMove())
	{
		for (int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			CvPlot* pLoopPlot = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)iDir);
			if (pLoopPlot == NULL || isWW2KnownMinedAgainst(pLoopPlot, getTeam()) || pLoopPlot->isVisibleEnemyUnit(pLeader))
			{
				continue;
			}
			if (!pLoopPlot->isWater() && !(pLoopPlot->isCity() && pLoopPlot->getTeam() == getTeam()))
			{
				continue;
			}
			if (!pLeader->canMoveInto(pLoopPlot))
			{
				continue;
			}
			int iValue = 10;
			if (pLoopPlot->isCity())
			{
				iValue = 100;
			}
			else if (pLoopPlot->getTeam() == getTeam())
			{
				iValue = 20;
			}
			iValue += GC.getGameINLINE().getSorenRandNum(5, "AI leave minefield");
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (aSweepers.empty() && pBestPlot == NULL)
	{
		return false; // nothing to do here; the normal AI goes on
	}

	// Destroyers stay and sweep, each on its own
	for (uint iI = 0; iI < aSweepers.size(); iI++)
	{
		aSweepers[iI]->joinGroup(NULL);
		aSweepers[iI]->getGroup()->pushMission(MISSION_WW2_SWEEP_MINES);
	}
	if (pBestPlot != NULL && pLeader->getGroup() != NULL)
	{
		CvString szLine;
		szLine.Format("turn %d leave player %d: %d ship(s) led by %S at %d,%d sail out of the minefield to %d,%d, %d destroyer(s) sweep\n",
			GC.getGameINLINE().getGameTurn(), getOwnerINLINE(), (int)aOthers.size(), pLeader->getName().GetCString(),
			getX_INLINE(), getY_INLINE(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), (int)aSweepers.size());
		gDLL->logMsg("WW2_Mines.log", szLine);
		pLeader->getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	}
	return true;
}

// Build 34: a destroyer that sails with a fleet (no cargo aboard, at least 2 other ships) leaves it to sweep an enemy
// minefield in its own team's waters within 4 tiles, so mines next to a home port no longer lie there for 20 turns.
// The destroyer's own search (AI_ww2SweepMines) then takes it there. Cost: only for a group with a destroyer.
bool CvUnitAI::AI_ww2DetachSweeper()
{
	CvSelectionGroup* pGroup = getGroup();
	if (getDomainType() != DOMAIN_SEA || isCargo() || pGroup->getNumUnits() < 3 || pGroup->hasCargo())
	{
		return false;
	}
	CvUnit* pSweeper = NULL;
	CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pGroup->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit != this && isWW2MineSweeper(pLoopUnit->getUnitType()) && pLoopUnit->canMove()
			&& pLoopUnit->getDamage() * 2 <= pLoopUnit->maxHitPoints())
		{
			pSweeper = pLoopUnit;
			break;
		}
	}
	if (pSweeper == NULL)
	{
		return false;
	}
	const int iSearch = 4;
	for (int iDX = -iSearch; iDX <= iSearch; iDX++)
	{
		for (int iDY = -iSearch; iDY <= iSearch; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || pLoopPlot->getTeam() != getTeam() || !isWW2KnownMinedAgainst(pLoopPlot, getTeam())
				|| pLoopPlot->area() != area() || pLoopPlot->isVisibleEnemyUnit(this))
			{
				continue;
			}
			if (!pSweeper->generatePath(pLoopPlot, 0, false))
			{
				continue;
			}
			pSweeper->joinGroup(NULL);
			pSweeper->getGroup()->pushMission(MISSION_MOVE_TO, pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
			CvString szLine;
			szLine.Format("turn %d detach player %d: %S leaves its fleet at %d,%d to sweep %d,%d\n", GC.getGameINLINE().getGameTurn(),
				getOwnerINLINE(), pSweeper->getName().GetCString(), getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
			gDLL->logMsg("WW2_Mines.log", szLine);
			return false; // the fleet itself goes on with its own orders
		}
	}
	return false;
}

bool CvUnitAI::AI_ww2SweepMines()
{
	if (AI_ww2LeaveOrSweepMinefield())
	{
		return true;
	}
	if (getDomainType() == DOMAIN_SEA && !isWW2MineSweeper(getUnitType()))
	{
		AI_ww2DetachSweeper();
	}
	if (getDomainType() != DOMAIN_SEA || !isWW2MineSweeper(getUnitType()) || !canMove())
	{
		return false;
	}
	if (canWW2SweepMines(plot(), false))
	{
		getGroup()->pushMission(MISSION_WW2_SWEEP_MINES);
		return true;
	}
	if (getDamage() * 2 > maxHitPoints() || getGroup()->getNumUnits() > 1 || hasCargo())
	{
		return false;
	}

	const int iSearch = 4;
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	for (int iDX = -iSearch; iDX <= iSearch; iDX++)
	{
		for (int iDY = -iSearch; iDY <= iSearch; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || pLoopPlot == plot() || !pLoopPlot->isWater() || pLoopPlot->area() != area())
			{
				continue;
			}
			if (getWW2MineCount(pLoopPlot) <= 0 || getWW2MineTeam(pLoopPlot) == getTeam())
			{
				continue;
			}
			// Mines that hurt us, or any foreign mines in our own waters
			if (!isWW2MinedAgainst(pLoopPlot, getTeam()) && pLoopPlot->getTeam() != getTeam())
			{
				continue;
			}
			if (!pLoopPlot->isRevealed(getTeam(), false) || pLoopPlot->isVisibleEnemyUnit(this))
			{
				continue;
			}
			int iPathTurns;
			if (!generatePath(pLoopPlot, 0, true, &iPathTurns))
			{
				continue;
			}
			int iValue = 1000 / (iPathTurns + 1);
			if (pLoopPlot->getTeam() == getTeam())
			{
				iValue *= 2;
			}
			if (pLoopPlot->getWorkingCity() != NULL && pLoopPlot->getWorkingCity()->getTeam() == getTeam())
			{
				iValue *= 2;
			}
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestPlot = pLoopPlot;
			}
		}
	}

	if (pBestPlot == NULL)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
	return true;
}

// WWII in the Pacific+ (Tigranes, build 21): own land units of the landing types on a tile (cargo included).
// Collateral units (artillery) are counted apart: they only land paired with assault troops.
static void countWW2LandingTroops(const CvPlot* pPlot, PlayerTypes eOwner, int& iAssault, int& iCollateral)
{
	iAssault = 0;
	iCollateral = 0;
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != eOwner || pLoopUnit->getDomainType() != DOMAIN_LAND
			|| pLoopUnit->getUnitInfo().getInterceptionProbability() >= 10) // build 31: not Flak
		{
			continue;
		}
		switch (pLoopUnit->AI_getUnitAIType())
		{
		case UNITAI_ATTACK:
		case UNITAI_ATTACK_CITY:
		case UNITAI_COUNTER:
			iAssault++;
			break;
		case UNITAI_COLLATERAL:
			iCollateral++;
			break;
		default:
			break;
		}
	}
}

/* WWII in the Pacific+ (build 25): AI Japan's veterans go home to upgrade. A land unit of level 2 or more in */
/* an own city, where no upgrade is possible but a better type exists that some Japanese city can train, goes  */
/* to that city when Japan has at least twice the upgrade's price in gold, another defender stays behind and  */
/* no enemy is within 3 tiles: by airlift when it can, else on foot on the same land; overseas it stays. The  */
/* usual end-of-turn AI upgrade does the upgrade there. At most 3 leave per turn; a trip that takes more than */
/* 10 turns ends, and the unit waits 20 turns before it tries again (also after a failed check). Lines in    */
/* WW2_Veterans.log. Cost: cheap checks for level 2+ units in cities; one city search and one path search    */
/* when a unit qualifies, then once per turn per traveling unit.                                             */
bool CvUnitAI::AI_ww2VeteranHome()
{
	if (getDomainType() != DOMAIN_LAND || isCargo() || getLevel() < 2 || !canFight())
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (!kOwner.AI_ww2IsJapanAI())
	{
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iTrip = kOwner.AI_ww2VeteranTrip(getID());
	CvString szLine;
	if (iTrip >= 0)
	{
		int iStart = iTrip / 65536;
		CvPlot* pHome = GC.getMapINLINE().plotByIndexINLINE(iTrip % 65536);
		CvCity* pHomeCity = (pHome != NULL) ? pHome->getPlotCity() : NULL;
		bool bStop = (pHomeCity == NULL || pHomeCity->getOwnerINLINE() != getOwnerINLINE());
		if (!bStop && iTurn - iStart > 10)
		{
			bStop = true;
			szLine.Format("Turn %d: veteran %S did not reach %S in 10 turns, tries again in 20 turns\n", iTurn, getName().GetCString(),
				CvWString(pHomeCity->getName()).GetCString());
			gDLL->logMsg("WW2_Veterans.log", szLine);
		}
		if (!bStop && atPlot(pHome))
		{
			getGroup()->pushMission(MISSION_SKIP); // the end-of-turn AI upgrade happens here
			return true;
		}
		if (!bStop && plot()->isCity() && canAirliftAt(plot(), pHome->getX_INLINE(), pHome->getY_INLINE()))
		{
			if (getGroup()->getNumUnits() > 1)
			{
				joinGroup(NULL);
			}
			getGroup()->pushMission(MISSION_AIRLIFT, pHome->getX_INLINE(), pHome->getY_INLINE());
			return true;
		}
		if (!bStop && pHome->area() == area() && generatePath(pHome, 0, true))
		{
			if (getGroup()->getNumUnits() > 1)
			{
				joinGroup(NULL);
			}
			getGroup()->pushMission(MISSION_MOVE_TO, pHome->getX_INLINE(), pHome->getY_INLINE());
			return true;
		}
		kOwner.AI_ww2SetVeteranTrip(getID(), -1);
		kOwner.AI_ww2SetVeteranRetryTurn(getID(), iTurn + 20);
		return false;
	}
	// a new trip?
	CvCity* pCity = plot()->getPlotCity();
	if (pCity == NULL || pCity->getOwnerINLINE() != getOwnerINLINE() || kOwner.AI_ww2VeteranRetryTurn(getID()) > iTurn)
	{
		return false;
	}
	static int s_iTurn = -1;
	static int s_iLeft = 0;
	if (s_iTurn != iTurn)
	{
		s_iTurn = iTurn;
		s_iLeft = 0;
	}
	if (s_iLeft >= 3)
	{
		return false;
	}
	UnitTypes eUp = NO_UNIT;
	int iCurrentValue = kOwner.AI_unitValue(getUnitType(), AI_getUnitAIType(), area());
	for (int iClass = 0; iClass < GC.getNumUnitClassInfos() && eUp == NO_UNIT; iClass++)
	{
		if (!GC.getUnitInfo(getUnitType()).getUpgradeUnitClass(iClass))
		{
			continue;
		}
		UnitTypes eLoop = (UnitTypes)GC.getCivilizationInfo(kOwner.getCivilizationType()).getCivilizationUnits(iClass);
		if (eLoop != NO_UNIT && kOwner.canTrain(eLoop) && kOwner.AI_unitValue(eLoop, AI_getUnitAIType(), area()) > iCurrentValue
			&& kOwner.getGold() >= 2 * upgradePrice(eLoop))
		{
			eUp = eLoop;
		}
	}
	if (eUp == NO_UNIT || hasUpgrade(eUp, false))
	{
		return false; // nothing better, no spare gold, or it can upgrade where it stands
	}
	// another defender stays, and no enemy close by
	int iOtherDefenders = 0;
	CLLNode<IDInfo>* pNode = plot()->headUnitNode();
	while (pNode != NULL && iOtherDefenders == 0)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = plot()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit != this && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_LAND
			&& !pLoopUnit->isCargo() && pLoopUnit->canDefend(plot()) && kOwner.AI_ww2VeteranTrip(pLoopUnit->getID()) < 0)
		{
			iOtherDefenders++;
		}
	}
	if (iOtherDefenders == 0 || kOwner.AI_getPlotDanger(plot(), 3, false) > 0)
	{
		return false;
	}
	kOwner.AI_ww2SetVeteranRetryTurn(getID(), iTurn + 20); // whatever happens next, one search per 20 turns
	CvCity* pHomeCity = getUpgradeCity(eUp, true);
	if (pHomeCity == NULL || pHomeCity == pCity)
	{
		return false;
	}
	bool bAirlift = canAirliftAt(plot(), pHomeCity->getX_INLINE(), pHomeCity->getY_INLINE());
	if (!bAirlift && (pHomeCity->area() != area() || !generatePath(pHomeCity->plot(), 0, true)))
	{
		return false; // overseas without an airlift: it stays
	}
	s_iLeft++;
	kOwner.AI_ww2SetVeteranRetryTurn(getID(), -1);
	kOwner.AI_ww2SetVeteranTrip(getID(), iTurn * 65536 + GC.getMapINLINE().plotNumINLINE(pHomeCity->getX_INLINE(), pHomeCity->getY_INLINE()));
	szLine.Format("Turn %d: veteran %S (level %d) leaves %S for %S to become %S (%d gold), %s\n", iTurn, getName().GetCString(), getLevel(),
		CvWString(pCity->getName()).GetCString(), CvWString(pHomeCity->getName()).GetCString(),
		CvWString(GC.getUnitInfo(eUp).getDescription()).GetCString(), upgradePrice(eUp), bAirlift ? "by airlift" : "on foot");
	gDLL->logMsg("WW2_Veterans.log", szLine);
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	if (bAirlift)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pHomeCity->getX_INLINE(), pHomeCity->getY_INLINE());
	}
	else
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pHomeCity->getX_INLINE(), pHomeCity->getY_INLINE());
	}
	return true;
}

/* WWII in the Pacific+ (build 25): AI Japan's opening draftees (CvPlayerAI::AI_ww2JapanOpeningDraft). The */
/* newest draftee walks to Tokyo and waits there; the one before it flies from Tokyo to the Japanese city   */
/* without a defender (Palembang first, then the old Dutch cities, then the city nearest the enemy).       */
/* Build 31: the draftee of turn 33 flies to Tarawa and stays there as its garrison.                       */
/* Cost: two id compares per AI Japanese unit update, turns 22-38.                                         */
bool CvUnitAI::AI_ww2OpeningDraftee()
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (iTurn < 22 || iTurn > 38 || getDomainType() != DOMAIN_LAND || isCargo())
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	bool bWaiting = (getID() == kOwner.AI_ww2LastDraftee());
	bool bFlyer = (getID() == kOwner.AI_ww2DraftFlyer());
	if ((!bWaiting && !bFlyer) || !kOwner.AI_ww2IsJapanAI())
	{
		return false;
	}
	CvPlot* pTokyoPlot = GC.getMapINLINE().plot(66, 78);
	if (pTokyoPlot == NULL || !pTokyoPlot->isCity() || pTokyoPlot->getOwnerINLINE() != getOwnerINLINE() || pTokyoPlot->area() != area())
	{
		if (bFlyer)
		{
			kOwner.AI_ww2SetDraftFlyer(-1);
		}
		return false;
	}
	if (plot() != pTokyoPlot)
	{
		if (!generatePath(pTokyoPlot, 0, true))
		{
			if (bFlyer)
			{
				CvString szNoPath;
				szNoPath.Format("Turn %d: draftee %S at %d,%d finds no way to Tokyo, it does not fly\n", iTurn, getName().GetCString(), getX_INLINE(), getY_INLINE());
				gDLL->logMsg("WW2_JapanOpening.log", szNoPath);
				kOwner.AI_ww2SetDraftFlyer(-1); // no way to Tokyo: an ordinary unit again
			}
			return false;
		}
		if (getGroup()->getNumUnits() > 1)
		{
			joinGroup(NULL);
		}
		getGroup()->pushMission(MISSION_MOVE_TO, pTokyoPlot->getX_INLINE(), pTokyoPlot->getY_INLINE());
		return true;
	}
	if (bFlyer)
	{
		if (canAirlift(plot()))
		{
			CvCity* pTarget = kOwner.AI_ww2DraftFlyerTarget(this);
			if (pTarget == NULL)
			{
				CvString szNoTarget;
				szNoTarget.Format("Turn %d: draftee %S in Tokyo has no city to fly to\n", iTurn, getName().GetCString());
				gDLL->logMsg("WW2_JapanOpening.log", szNoTarget);
				kOwner.AI_ww2SetDraftFlyer(-1); // nowhere to go: an ordinary unit again
				return false;
			}
			if (getGroup()->getNumUnits() > 1)
			{
				joinGroup(NULL);
			}
			CvString szLine;
			bool bTarawa = (iTurn >= 33);
			szLine.Format("Turn %d: draftee %S flies from Tokyo to %S, %s\n", iTurn, getName().GetCString(),
				CvWString(pTarget->getName()).GetCString(), bTarawa ? "to hold it" : ((pTarget == kOwner.AI_ww2MidwayTroopPort()) ? "for the landing on Midway" : "which had no defender"));
			gDLL->logMsg("WW2_JapanOpening.log", szLine);
			if (bTarawa)
			{
				AI_setUnitAIType(UNITAI_CITY_DEFENSE); // it stays there
			}
			// build 31: it stays the flyer until it has flown, for CvUnit::canAirliftAt
			getGroup()->pushMission(MISSION_AIRLIFT, pTarget->getX_INLINE(), pTarget->getY_INLINE());
			if (bTarawa)
			{
				kOwner.AI_ww2EndOpeningDraft();
			}
			else
			{
				kOwner.AI_ww2SetDraftFlyer(-1);
			}
			return true;
		}
		// no airlift left in Tokyo this turn: try next turn
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

/* WWII in the Pacific+ (build 25): AI Japan's opening assaults.                                            */
/* Manila (49,55), turns 22-40 (Tigran: Manila should fall in 4 games of 5): the Japanese land units next to  */
/* Manila attack once their attack strength is at least WW2_AI_JAPAN_ASSAULT_RATIO percent (150) of the      */
/* defenders' strength (Python bombs Manila's defenses to 0 each turn while they are there). In build 24     */
/* they stood two tiles away and never attacked.                                                            */
/* Wake (WW2_AI_WAKE_TARGET, build 30): turns 23 to WW2_AI_WAKE_LAST_TURN, ratio WW2_AI_WAKE_ASSAULT_RATIO     */
/* (100), after the Python landing on the island tile next to it; the dice decide, Wake can hold.         */
/* Batavia (WW2_AI_KIDO_BUTAI_TARGET): while the Kido Butai task force is on it, the troops next to Batavia  */
/* (the Java landing) wait for its bombardment and attack the turn it lands (ratio 100); with no Kido Butai  */
/* task force, the Manila rule applies until turn 60.                                                       */
/* A unit attacks with its whole group when its odds are at least 20% or it does collateral damage. One     */
/* line each in WW2_JapanOpening.log. Cost: AI Japanese land units only, before turn 61: a look at the 8     */
/* tiles around the two cities when the unit stands next to one of them.                                    */
bool CvUnitAI::AI_ww2OpeningAssault()
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (getOwnerINLINE() != 0 || isHuman() || iTurn > 60 || getDomainType() != DOMAIN_LAND || isCargo() || !canAttack() || !canMove())
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	if (s_iJapan < 0 || kOwner.getCivilizationType() != (CivilizationTypes)s_iJapan)
	{
		return false;
	}
	CvPlot* apTargets[3];
	apTargets[0] = (iTurn <= std::max(40, GC.getDefineINT("WW2_AI_MANILA_LAST_TURN"))) ? GC.getMapINLINE().plot(49, 55) : NULL;
	apTargets[1] = NULL;
	apTargets[2] = NULL;
	{
		const char* szBatavia = GC.getDefineSTRING("WW2_AI_KIDO_BUTAI_TARGET");
		int iX = -1, iY = -1;
		if (szBatavia != NULL && sscanf(szBatavia, "%d,%d", &iX, &iY) == 2)
		{
			apTargets[1] = GC.getMapINLINE().plot(iX, iY);
		}
	}
	// build 30: Wake (WW2_AI_WAKE_TARGET), turns 23 to WW2_AI_WAKE_LAST_TURN, after the Python landing of the
	// Wake Invasion Force (ww2WakeLanding)
	if (iTurn >= 23 && iTurn <= GC.getDefineINT("WW2_AI_WAKE_LAST_TURN"))
	{
		const char* szWake = GC.getDefineSTRING("WW2_AI_WAKE_TARGET");
		int iX = -1, iY = -1;
		if (szWake != NULL && sscanf(szWake, "%d,%d", &iX, &iY) == 2)
		{
			apTargets[2] = GC.getMapINLINE().plot(iX, iY);
		}
	}
	for (int iT = 0; iT < 3; iT++)
	{
		CvPlot* pTarget = apTargets[iT];
		if (pTarget == NULL || !pTarget->isCity() || !atWar(pTarget->getTeam(), getTeam())
			|| stepDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) != 1)
		{
			continue;
		}
		int iRatio = std::max(100, GC.getDefineINT("WW2_AI_JAPAN_ASSAULT_RATIO"));
		if (iT == 1)
		{
			if (kOwner.AI_ww2KidoButaiGoesSouth()) // build 31: not when it goes straight to Truk
			{
				if (!kOwner.AI_ww2KidoButaiLanding(pTarget))
				{
					continue; // wait for the Kido Butai's bombardment
				}
				iRatio = 100;
			}
		}
		if (iT == 2)
		{
			iRatio = std::max(50, GC.getDefineINT("WW2_AI_WAKE_ASSAULT_RATIO"));
		}
		// strength next to the city against the defenders' strength in it
		int iOurs = 0;
		for (int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			CvPlot* pAdjacent = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iDir);
			if (pAdjacent == NULL || pAdjacent->isWater())
			{
				continue;
			}
			CLLNode<IDInfo>* pNode = pAdjacent->headUnitNode();
			while (pNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = pAdjacent->nextUnitNode(pNode);
				if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_LAND
					&& pLoopUnit->canAttack() && pLoopUnit->canMove())
				{
					iOurs += pLoopUnit->currCombatStr(NULL, NULL);
				}
			}
		}
		int iTheirs = 0;
		CLLNode<IDInfo>* pNode = pTarget->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pTarget->nextUnitNode(pNode);
			if (pLoopUnit != NULL && atWar(pLoopUnit->getTeam(), getTeam()) && pLoopUnit->canDefend(pTarget))
			{
				iTheirs += pLoopUnit->currCombatStr(pTarget, this);
			}
		}
		// build 36: next to MANILA the troops that cannot attack yet stay together and wait for the next landing.
		// They used to fall through to the normal AI, which sent them off or into the city one at a time.
		if (iOurs * 100 < iTheirs * iRatio || !canMoveInto(pTarget, true))
		{
			if (iT == 0)
			{
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
			continue;
		}
		int iOdds = AI_attackOdds(pTarget, true);
		if (iOdds < 20 && collateralDamage() <= 0 && iTheirs > 0)
		{
			if (iT == 0)
			{
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
			continue;
		}
		CvString szLine;
		szLine.Format("Turn %d: %S (%d units) attacks %S from (%d,%d), odds %d pct, Japanese strength %d against %d (needs %d pct)\n",
			iTurn, getName().GetCString(), getGroup()->getNumUnits(), CvWString(pTarget->getPlotCity()->getName()).GetCString(),
			getX_INLINE(), getY_INLINE(), iOdds, iOurs / 100, iTheirs / 100, iRatio);
		gDLL->logMsg("WW2_JapanOpening.log", szLine);
		getGroup()->pushMission(MISSION_MOVE_TO, pTarget->getX_INLINE(), pTarget->getY_INLINE(), MOVE_DIRECT_ATTACK);
		return true;
	}
	return false;
}

// WW2 build 21: the city on this tile or next to it (the target of a landing), for the log
static CvCity* ww2CityOnOrNextTo(const CvPlot* pPlot)
{
	if (pPlot == NULL)
	{
		return NULL;
	}
	if (pPlot->getPlotCity() != NULL)
	{
		return pPlot->getPlotCity();
	}
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pAdjacent = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iI);
		if (pAdjacent != NULL && pAdjacent->getPlotCity() != NULL)
		{
			return pAdjacent->getPlotCity();
		}
	}
	return NULL;
}

// WW2 build 21: one line in Logs/WW2_Transports.log for a decision of an AI US transport (logging on in the ini
// only). The three numbers depend on the decision; the summary script and the build 21 notes explain them.
void CvUnitAI::AI_ww2LogDecision(const char* szWhat, const CvCity* pCity, int iA, int iB, int iC) const
{
	CvString szLine;
	szLine.Format("turn %d transport %d at %d,%d decision %s | city %S (%d,%d) | %d %d %d\n",
		GC.getGameINLINE().getGameTurn(), getID(), getX_INLINE(), getY_INLINE(), szWhat,
		(pCity != NULL) ? CvWString(pCity->getName()).GetCString() : L"none",
		(pCity != NULL) ? pCity->getX_INLINE() : -1, (pCity != NULL) ? pCity->getY_INLINE() : -1,
		iA, iB, iC);
	gDLL->logMsg("WW2_Transports.log", szLine);
}

bool CvUnitAI::AI_ww2Airlift()
{
	PROFILE_FUNC();

	if (isHuman() || getDomainType() != DOMAIN_LAND || !canFight() || isCargo())
	{
		return false;
	}
	CvCity* pSource = plot()->getPlotCity();
	if (pSource == NULL || pSource->getMaxAirlift() <= 0 || !canAirlift(plot()))
	{
		return false;
	}
	// WWII in the Pacific+ (Tigranes, build 31): Weipa's troops are for New Guinea. In the 22 Dec 2026 game every unit there
	// was flown to Rangoon once that city was taken, while Port Moresby waited for troops and Townsville fell.
	// Build 36: a victory city with an enemy landing fleet nearby comes before New Guinea.
	if (GET_PLAYER(getOwnerINLINE()).AI_ww2ThreatenedCity() == NULL && GET_PLAYER(getOwnerINLINE()).AI_ww2FerryPort() == pSource && GET_PLAYER(getOwnerINLINE()).AI_ww2FrontTarget(1) != NULL
		&& GET_PLAYER(getOwnerINLINE()).AI_ww2FrontTroops(1, NULL, false) < GC.getDefineINT("WW2_AI_GUINEA_ARMY"))
	{
		return false;
	}
	switch (AI_getUnitAIType())
	{
	case UNITAI_ATTACK:
	case UNITAI_ATTACK_CITY:
	case UNITAI_COLLATERAL:
	case UNITAI_RESERVE:
	case UNITAI_COUNTER:
	case UNITAI_CITY_DEFENSE:
	case UNITAI_CITY_COUNTER:
	case UNITAI_CITY_SPECIAL:
	case UNITAI_PILLAGE:
		break;
	default:
		return false;
	}
	// keep the source city safe: never fly out one of its needed garrison units, and nothing at all while the
	// city is threatened and short of defenders
	if (!pSource->AI_isDefended(1))
	{
		UnitAITypes eAI = AI_getUnitAIType();
		if (pSource->AI_isDanger() || eAI == UNITAI_CITY_DEFENSE || eAI == UNITAI_CITY_COUNTER || eAI == UNITAI_CITY_SPECIAL)
		{
			return false;
		}
	}

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// WWII in the Pacific+ (Tigranes, build 31): an Air Transport city flies one unit a turn for its whole team. In the
	// 22 Dec 2026 game Commonwealth troops from Canada, moving after the US, took San Francisco's airlift nearly every
	// turn, so the US flew almost nothing while 40 to 64 of its units waited there. A unit in a teammate's city now
	// leaves the airlift to the city's AI owner while that owner has a captured city to hold or a front short of troops.
	if (pSource->getOwnerINLINE() != getOwnerINLINE() && !GET_PLAYER(pSource->getOwnerINLINE()).isHuman())
	{
		const CvPlayerAI& kCityOwner = GET_PLAYER(pSource->getOwnerINLINE());
		CvCity* pOwnerHold = kCityOwner.AI_ww2HoldCity();
		if (pOwnerHold != NULL && pOwnerHold->isWW2AirliftOpen())
		{
			return false;
		}
		CvCity* pOwnerFront = kCityOwner.AI_ww2TroopFront();
		if (pOwnerFront != NULL && pOwnerFront != pSource)
		{
			int iAssault, iCollateral;
			countWW2LandingTroops(pOwnerFront->plot(), pSource->getOwnerINLINE(), iAssault, iCollateral);
			if (iAssault < std::max(1, GC.getDefineINT("WW2_AI_AIRLIFT_FRONT_CAP")))
			{
				return false;
			}
		}
	}

	// build 31: a victory city just captured gets every airlift; units already in it stay (see AI_ww2HoldCity)
	// Before that, AI Japan's Midway force gets its landing troops (AI_ww2MidwayTroopPort).
	// build 36: a city that is cut off takes no airlift, so it doesn't hold up the flights to the other cities
	CvCity* pHoldCity = kOwner.AI_ww2MidwayTroopPort();
	if (pHoldCity == NULL || !pHoldCity->isWW2AirliftOpen())
	{
		pHoldCity = kOwner.AI_ww2HoldCity(this);
		if (pHoldCity != NULL && !pHoldCity->isWW2AirliftOpen())
		{
			pHoldCity = NULL;
		}
	}
	if (pHoldCity != NULL)
	{
		if (pHoldCity == pSource || !canAirliftAt(plot(), pHoldCity->getX_INLINE(), pHoldCity->getY_INLINE()))
		{
			return false;
		}
		if (getGroup()->getNumUnits() > 1)
		{
			joinGroup(NULL);
		}
		if (!airlift(pHoldCity->getX_INLINE(), pHoldCity->getY_INLINE()))
		{
			return false;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// WWII in the Pacific+ (Tigranes, build 31; Tigran: "let's connect it with airlift. 15th army needs artillery
	// reinforcements"): in 48 games only 33 guns were flown to Burma. While computer Japan's army before Myitkyina is short
	// of guns (WW2_AI_JAPAN_BURMA_GUNS), Tokyo's guns go there and infantry leaves them the airlift; then infantry, until
	// the army is complete (WW2_AI_JAPAN_BURMA_ARMY). Cost: one pass over Japan's units per unit that could be flown.
	CvCity* pBurma = kOwner.AI_ww2FrontBase(2);
	if (pBurma != NULL && pBurma != pSource && canAirliftAt(plot(), pBurma->getX_INLINE(), pBurma->getY_INLINE()))
	{
		int iGuns = 0;
		int iTroops = kOwner.AI_ww2FrontTroops(2, &iGuns, false);
		UnitAITypes eAI = AI_getUnitAIType();
		bool bGun = (eAI == UNITAI_COLLATERAL);
		bool bInfantry = (eAI == UNITAI_ATTACK || eAI == UNITAI_ATTACK_CITY || eAI == UNITAI_COUNTER) && getUnitInfo().getInterceptionProbability() < 10;
		bool bGo = false;
		if (iGuns < GC.getDefineINT("WW2_AI_JAPAN_BURMA_GUNS"))
		{
			bGo = bGun;
			CLLNode<IDInfo>* pNode = plot()->headUnitNode();
			while (pNode != NULL && !bGun)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = plot()->nextUnitNode(pNode);
				if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->AI_getUnitAIType() == UNITAI_COLLATERAL
					&& !pLoopUnit->isCargo() && pLoopUnit->canAirlift(plot()))
				{
					return false; // the gun flies this turn
				}
			}
		}
		if (!bGo && bInfantry)
		{
			bGo = (iTroops < GC.getDefineINT((kOwner.AI_ww2FrontHold(2) != NULL) ? "WW2_AI_JAPAN_BURMA_HOLD" : "WW2_AI_JAPAN_BURMA_ARMY"));
		}
		if (bGo)
		{
			if (getGroup()->getNumUnits() > 1)
			{
				joinGroup(NULL);
			}
			if (airlift(pBurma->getX_INLINE(), pBurma->getY_INLINE()))
			{
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
			return false;
		}
	}

	// WW2 build 21 (US assist 1): in the build 20 autorun the AI US flew 24 attack units and artillery to Bora
	// Bora, the one US island with no Garrison (+40 for an undefended city), where no transport ever came. The
	// AI US now flies its landing troops (attack, city attack, counter, artillery) to the front port, the staging
	// port of its best invasion target, where the Liberty ships gather, until that port holds
	// WW2_AI_AIRLIFT_FRONT_CAP (16) of them. Artillery goes there only while it is no more than the assault
	// troops there, so it can land paired with them. These units no longer get the undefended-city bonus;
	// a threatened city still draws them. Other nations and the other unit types keep the old rule.
	// Cost: one count of the units on the front port tile per unit that can be airlifted, about one per turn.
	// build 24: artillery no longer flies to the front (island warfare: ships and planes are the artillery), and
	// every nation with task forces (Japan from turn 32, the US, the Commonwealth) flies its landing troops to
	// AI_ww2TroopFront: a forming task force's port short of troops, Japan's New Guinea front, the US front port.
	CvCity* pFront = NULL;
	bool bUSLander = false;
	if (kOwner.AI_isWW2America() || kOwner.AI_ww2UsesTaskForces())
	{
		UnitAITypes eAI = AI_getUnitAIType();
		// build 31: Flak has the "counter" role but does not land
		bUSLander = (eAI == UNITAI_ATTACK || eAI == UNITAI_ATTACK_CITY || eAI == UNITAI_COUNTER) && getUnitInfo().getInterceptionProbability() < 10;
		if (bUSLander)
		{
			pFront = kOwner.AI_ww2TroopFront();
			// build 35: the troops for Guadalcanal fly to Pearl Harbor only while San Francisco keeps a defender besides its artillery
			if (pFront != NULL && kOwner.AI_ww2FirstTargetHub() == pFront && kOwner.AI_ww2InfantryLeft(this) <= 0)
			{
				return false;
			}
			if (pFront != NULL)
			{
				int iAssault, iCollateral;
				countWW2LandingTroops(pFront->plot(), getOwnerINLINE(), iAssault, iCollateral);
				int iCap = std::max(1, GC.getDefineINT("WW2_AI_AIRLIFT_FRONT_CAP"));
				if (iAssault >= iCap)
				{
					pFront = NULL; // full
				}
			}
			if (pFront == NULL && !kOwner.AI_isWW2America())
			{
				bUSLander = false; // Japan and the Commonwealth with no front to fill: the old rule (threatened cities)
			}
			// build 23: AI US landing troops fly only to the front port. In the build 22 runs a threatened city drew
			// them (Manila: 3 to 16 airlifts a game, against 9 to 18 to Samoa), and the convoys at Samoa never filled.
			// With the front port full or no target, they stay where they are and go by sea or walk.
			if (bUSLander && (pFront == NULL || pFront == pSource || !canAirliftAt(plot(), pFront->getX_INLINE(), pFront->getY_INLINE())))
			{
				return false;
			}
		}
	}

	CvCity* pBestCity = NULL;
	int iBestValue = 0;
	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		if (pLoopCity == pSource || (pLoopCity->getMaxAirlift() > 0 && pLoopCity != pFront))
		{
			continue;
		}
		int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
		if (iDistance <= 3 && pLoopCity->area() == area())
		{
			continue; // close enough to walk
		}
		// build 32: in the first build 32 game Tokyo's airlift, with the army of Myitkyina complete, went on flying Flak and
		// others there as a threatened city: 20 units on turn 74, against 8 wanted. It stops at WW2_AI_JAPAN_BURMA_MAX defenders.
		if (pLoopCity == pBurma && kOwner.AI_ww2FrontHold(2) == pBurma && GC.getDefineINT("WW2_AI_JAPAN_BURMA_MAX") > 0
			&& pLoopCity->plot()->getNumDefenders(getOwnerINLINE()) >= GC.getDefineINT("WW2_AI_JAPAN_BURMA_MAX"))
		{
			continue;
		}
		int iValue = 0;
		int iDanger = kOwner.AI_getPlotDanger(pLoopCity->plot(), 3);
		if (iDanger > 0)
		{
			iValue += 20 + 10 * std::min(iDanger, 6);
		}
		if (bUSLander)
		{
			if (pLoopCity != pFront)
			{
				continue; // build 23: the front port only (see above)
			}
			iValue += 60;
		}
		// build 31: only a unit that counts as a city defender answers a call for defenders. In the 22 Dec 2026 game San
		// Francisco flew artillery to Seattle every turn from 104 on (artillery never made Seattle count as
		// defended), while the task force at Wake waited there for troops.
		else if (!pLoopCity->AI_isDefended() && AI_isCityAIType())
		{
			iValue += 40;
		}
		if (pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE)
		{
			iValue += 15;
		}
		if (iValue <= 0)
		{
			continue;
		}
		// bigger cities matter more, and so does a long walk saved
		iValue *= (10 + pLoopCity->getPopulation());
		iValue *= (10 + std::min(iDistance, 30));
		if (iValue > iBestValue && canAirliftAt(plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
		{
			iBestValue = iValue;
			pBestCity = pLoopCity;
		}
	}
	if (pBestCity == NULL)
	{
		return false;
	}
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	if (!airlift(pBestCity->getX_INLINE(), pBestCity->getY_INLINE()))
	{
		return false;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

/* WWII in the Pacific+ (Tigranes, build 17): invasion targets. Stock AI_assaultSeaTransport tried a  */
/* path to every enemy coastal tile of the map. Now it gets this short list: the city tile and its   */
/* coastal neighbours for each enemy coastal city within WW2_AI_ASSAULT_MAX_TURNS of the stack.      */
/* Victory cities (isWW2Objective) get weight 4. Another city gets weight 1, and only when it is    */
/* closer to an enemy victory city than the stack is now (a stepping stone), so the AI hops from    */
/* island to island toward the objectives instead of sweeping every island. When the enemy holds no */
/* victory city any more, every city in range counts with weight 1. One pass over enemy cities.     */
void CvUnitAI::AI_ww2AssaultCandidates(bool bBarbarian, std::vector<CvPlot*>& apCandidates, std::vector<int>& aiWeights)
{
	int iMaxDist = std::max(1, GC.getDefineINT("WW2_AI_ASSAULT_MAX_TURNS")) * std::max(1, getGroup()->baseMoves());
	int iVictoryWeight = std::max(1, GC.getDefineINT("WW2_AI_ASSAULT_VICTORY_WEIGHT"));
	int iI, iJ, iLoop;
	CvCity* pLoopCity;

	// Build 18: the team's invasion targets in range come first, at twice the victory weight. The other
	// candidates below stay as fallbacks in case a target cannot be reached or unloaded on.
	if (!bBarbarian && !isHuman())
	{
		std::vector<CvCity*> apTargets;
		std::vector<CvCity*> apStaging;
		GET_PLAYER(getOwnerINLINE()).AI_ww2InvasionTargets(apTargets, apStaging);
		for (iI = 0; iI < (int)apTargets.size(); iI++)
		{
			CvPlot* pCityPlot = apTargets[iI]->plot();
			if (stepDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE()) > iMaxDist)
			{
				continue;
			}
			for (iJ = -1; iJ < NUM_DIRECTION_TYPES; iJ++)
			{
				CvPlot* pLoopPlot = (iJ < 0) ? pCityPlot : plotDirection(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), (DirectionTypes)iJ);
				if (pLoopPlot == NULL || !pLoopPlot->isCoastalLand())
				{
					continue;
				}
				if (std::find(apCandidates.begin(), apCandidates.end(), pLoopPlot) != apCandidates.end())
				{
					continue;
				}
				apCandidates.push_back(pLoopPlot);
				// build 21: the AI US weighs its first target (Guadalcanal while Japan holds it) twice as much again
				aiWeights.push_back((iI == 0 && GET_PLAYER(getOwnerINLINE()).AI_isWW2America()) ? iVictoryWeight * 4 : iVictoryWeight * 2);
			}
		}
	}

	// enemy victory cities, for the stepping-stone test
	std::vector<CvPlot*> apObjectives;
	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iI);
		if (!kPlayer.isAlive() || (kPlayer.isBarbarian() && !bBarbarian))
		{
			continue;
		}
		for (pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (pLoopCity->isWW2InvasionObjective(getOwnerINLINE()) && isPotentialEnemy(pLoopCity->getTeam(), pLoopCity->plot()))
			{
				apObjectives.push_back(pLoopCity->plot());
			}
		}
	}
	int iHereToObjective = MAX_INT;
	for (iJ = 0; iJ < (int)apObjectives.size(); iJ++)
	{
		iHereToObjective = std::min(iHereToObjective, stepDistance(getX_INLINE(), getY_INLINE(), apObjectives[iJ]->getX_INLINE(), apObjectives[iJ]->getY_INLINE()));
	}

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iI);
		if (!kPlayer.isAlive() || (kPlayer.isBarbarian() && !bBarbarian))
		{
			continue;
		}
		for (pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			CvPlot* pCityPlot = pLoopCity->plot();
			if (!pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) || !isPotentialEnemy(pLoopCity->getTeam(), pCityPlot))
			{
				continue;
			}
			if (stepDistance(getX_INLINE(), getY_INLINE(), pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE()) > iMaxDist)
			{
				continue;
			}
			int iWeight = 1;
			if (pLoopCity->isWW2InvasionObjective(getOwnerINLINE()))
			{
				iWeight = (pLoopCity->getWW2TargetTier(getOwnerINLINE()) == 2) ? iVictoryWeight : std::max(1, iVictoryWeight / 2); // build 35: listed cities second
			}
			else if (!apObjectives.empty())
			{
				int iCityToObjective = MAX_INT;
				for (iJ = 0; iJ < (int)apObjectives.size(); iJ++)
				{
					iCityToObjective = std::min(iCityToObjective, stepDistance(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), apObjectives[iJ]->getX_INLINE(), apObjectives[iJ]->getY_INLINE()));
				}
				if (iCityToObjective >= iHereToObjective)
				{
					continue; // not on the way to a victory city
				}
			}
			for (iJ = -1; iJ < NUM_DIRECTION_TYPES; iJ++)
			{
				CvPlot* pLoopPlot = (iJ < 0) ? pCityPlot : plotDirection(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), (DirectionTypes)iJ);
				if (pLoopPlot == NULL || !pLoopPlot->isCoastalLand())
				{
					continue;
				}
				if (std::find(apCandidates.begin(), apCandidates.end(), pLoopPlot) != apCandidates.end())
				{
					continue;
				}
				apCandidates.push_back(pLoopPlot);
				aiWeights.push_back(iWeight);
			}
		}
	}
}

/* WWII in the Pacific+ (Tigranes, build 17): when loaded transports sail, idle warships in the same */
/* port join their stack (escorts, attack and reserve ships), at least 2, or 1 for every 2           */
/* transports. Only ships with full moves and at least 70% health; never a carrier group's ship or a */
/* ship with cargo. The ships joined are noted so they can leave again if no target is found. After  */
/* a landing the stock code already releases attack and reserve ships to bombard, and an empty stack */
/* back in its own waters splits up, so a stack joins only at a launch: no join-split loop.          */
void CvUnitAI::AI_ww2JoinInvasionEscorts(std::vector<int>& aiJoined)
{
	if (isHuman() || isBarbarian() || !plot()->isCity())
	{
		return;
	}
	CvSelectionGroup* pGroup = getGroup();
	int iTransports = pGroup->countNumUnitAIType(UNITAI_ASSAULT_SEA);
	int iHave = pGroup->countNumUnitAIType(UNITAI_ATTACK_SEA) + pGroup->countNumUnitAIType(UNITAI_RESERVE_SEA) + pGroup->countNumUnitAIType(UNITAI_ESCORT_SEA);
	int iWant = std::max(2, (iTransports + 1) / 2) - iHave;
	if (GET_PLAYER(getOwnerINLINE()).AI_isWW2America())
	{
		iWant = GET_PLAYER(getOwnerINLINE()).AI_ww2WantedEscorts(iTransports) - iHave; // build 21: sized from enemy ships seen
	}
	if (iWant <= 0)
	{
		return;
	}
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL && iWant > 0)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getGroup() == pGroup)
		{
			continue;
		}
		if (pLoopUnit->getDomainType() != DOMAIN_SEA || !pLoopUnit->canAttack() || pLoopUnit->isCargo() || pLoopUnit->hasCargo())
		{
			continue;
		}
		UnitAITypes eAI = pLoopUnit->AI_getUnitAIType();
		if (eAI != UNITAI_ATTACK_SEA && eAI != UNITAI_RESERVE_SEA && eAI != UNITAI_ESCORT_SEA)
		{
			continue;
		}
		if (pLoopUnit->getGroup()->getHeadUnitAI() == UNITAI_CARRIER_SEA || pLoopUnit->getGroup()->getHeadUnitAI() == UNITAI_ASSAULT_SEA)
		{
			continue;
		}
		if (pLoopUnit->hasMoved() || !pLoopUnit->canMove() || pLoopUnit->getDamage() * 100 > pLoopUnit->maxHitPoints() * 30)
		{
			continue;
		}
		pLoopUnit->joinGroup(pGroup);
		if (pLoopUnit->getGroup() == pGroup)
		{
			aiJoined.push_back(pLoopUnit->getID());
			iWant--;
		}
	}
}

/* WWII in the Pacific+ (Tigranes, build 21): US assist 4, escorts. In the build 20 autorun loaded US */
/* transports sailed alone in 137 of 196 ship-turns at sea and 9 were sunk while loaded, because the */
/* warships that join an invasion (AI_ww2JoinInvasionEscorts) must already be in the same port. Now a */
/* lone, healthy AI US destroyer or cruiser in an own port on the same sea sails to the front port   */
/* while loaded transports wait there with fewer warships than they want: (transports + 1) / 2, at   */
/* least 2 and at most 4, counting warships already on their way. A warship that is there stays     */
/* (skips its turn) while it is needed, so it is in port when the invasion sails and joins it. The    */
/* stay ends when the transports leave, and they never wait longer than twice the gather time (12   */
/* turns), so it cannot hold a warship for good. Cost: one count of the front port tile per lone     */
/* warship turn; the scan of all groups for ships on their way runs only when one more is wanted.     */
/* How many are wanted comes from CvPlayerAI::AI_ww2WantedEscorts (more when enemy ships are seen).  */
bool CvUnitAI::AI_ww2EscortToStaging()
{
	if (isHuman() || isBarbarian() || getDomainType() != DOMAIN_SEA || !canAttack() || isCargo() || hasCargo())
	{
		return false;
	}
	if (getGroup()->getNumUnits() > 1 || getDamage() * 100 > maxHitPoints() * 30)
	{
		return false;
	}
	UnitAITypes eAI = AI_getUnitAIType();
	if (eAI != UNITAI_ATTACK_SEA && eAI != UNITAI_RESERVE_SEA && eAI != UNITAI_ESCORT_SEA)
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (!kOwner.AI_isWW2America())
	{
		return false;
	}
	CvCity* pFront = kOwner.AI_ww2FrontStaging();
	if (pFront == NULL)
	{
		return false;
	}
	CvPlot* pFrontPlot = pFront->plot();

	// build 22: scouting (Tigran: "Scouting the island each game will determine the stack"). The build 21 run
	// never saw Guadalcanal's defenders, so every convoy was sized blind. A ship sent to look ends next to the
	// target, reads its defenders (AI_ww2TargetPower keeps what it saw) and goes back to the front port.
	CvCity* pTarget = kOwner.AI_ww2FrontTarget();
	if (pTarget != NULL && getGroup()->AI_getMissionAIType() == MISSIONAI_EXPLORE && getGroup()->AI_getMissionAIPlot() == pTarget->plot())
	{
		if (plotDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) <= 1)
		{
			int iSeen = kOwner.AI_ww2TargetPower(pTarget);
			AI_ww2LogDecision("scout sees target", pTarget, iSeen, 0, 0);
			if (iSeen >= 0 && generatePath(pFrontPlot, 0, true))
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pFrontPlot->getX_INLINE(), pFrontPlot->getY_INLINE(), 0, false, false, MISSIONAI_SHADOW, pFrontPlot);
				return true;
			}
		}
		// stopped short (a fight, a blocked tile) or no way back: drop the scouting job (a skip clears the
		// mission AI, so the ship no longer counts as a scout) and let the ship's own AI decide next turn
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	int iHulls = 0;
	int iWarships = 0;
	CLLNode<IDInfo>* pUnitNode = pFrontPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pFrontPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit == this || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo())
		{
			continue;
		}
		UnitAITypes eLoopAI = pLoopUnit->AI_getUnitAIType();
		if (eLoopAI == UNITAI_ASSAULT_SEA)
		{
			if (pLoopUnit->hasCargo())
			{
				iHulls++;
			}
		}
		else if ((eLoopAI == UNITAI_ATTACK_SEA || eLoopAI == UNITAI_RESERVE_SEA || eLoopAI == UNITAI_ESCORT_SEA) && pLoopUnit->canAttack())
		{
			iWarships++;
		}
	}
	if (iHulls == 0)
	{
		return false;
	}
	int iWant = kOwner.AI_ww2WantedEscorts(iHulls);
	if (atPlot(pFrontPlot))
	{
		// build 22: one ship looks at the target when its defenders were never seen or were last seen more than
		// WW2_AI_SCOUT_AGE turns ago, while transports wait and another warship stays with them. At most one
		// scout at a time; the look for a sea tile next to the target (8 tiles, a path each) runs only then.
		if (pTarget != NULL && iWarships >= 1)
		{
			int iSeenTurn = kOwner.AI_ww2TargetPowerTurn(pTarget);
			int iMaxAge = std::max(1, GC.getDefineINT("WW2_AI_SCOUT_AGE"));
			if ((iSeenTurn < 0 || GC.getGameINLINE().getGameTurn() - iSeenTurn > iMaxAge)
				&& kOwner.AI_plotTargetMissionAIs(pTarget->plot(), MISSIONAI_EXPLORE, getGroup()) == 0)
			{
				CvPlot* pBestLook = NULL;
				int iBestTurns = MAX_INT;
				for (int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
				{
					CvPlot* pLook = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iDir);
					// build 23: the ship sits in the front port, a land tile, so area() is the island; build 22 compared
					// the sea tile with it, never matched, and no scout ever sailed. Now: a sea the front port touches.
					if (pLook == NULL || !pLook->isWater() || !pFrontPlot->isAdjacentToArea(pLook->area()) || pLook->isVisibleEnemyUnit(this))
					{
						continue;
					}
					int iPathTurns;
					if (generatePath(pLook, 0, true, &iPathTurns) && iPathTurns < iBestTurns)
					{
						iBestTurns = iPathTurns;
						pBestLook = pLook;
					}
				}
				if (pBestLook != NULL && iBestTurns <= 6)
				{
					AI_ww2LogDecision("scout sent", pTarget, iSeenTurn, iBestTurns, iWarships);
					getGroup()->pushMission(MISSION_MOVE_TO, pBestLook->getX_INLINE(), pBestLook->getY_INLINE(), 0, false, false, MISSIONAI_EXPLORE, pTarget->plot());
					return true;
				}
			}
		}
		if (iWarships < iWant) // this ship is not counted above: it is one of the wanted ones
		{
			getGroup()->pushMission(MISSION_SKIP); // no mission plot: only ships still on their way count as en route
			return true;
		}
		return false;
	}
	if (!plot()->isCity() || plot()->getOwnerINLINE() != getOwnerINLINE() || !pFrontPlot->isAdjacentToArea(ww2ShipSea(this))) // build 30: in port, the sea
	{
		return false;
	}
	if (iWarships >= iWant)
	{
		return false;
	}
	if (iWarships + kOwner.AI_plotTargetMissionAIs(pFrontPlot, MISSIONAI_SHADOW, getGroup()) >= iWant)
	{
		return false;
	}
	if (!generatePath(pFrontPlot, 0, true))
	{
		return false;
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pFrontPlot->getX_INLINE(), pFrontPlot->getY_INLINE(), 0, false, false, MISSIONAI_SHADOW, pFrontPlot);
	return true;
}

/* WWII in the Pacific+ (Tigranes, build 18): the team invasion target this transport works for: the  */
/* best-ranked one whose staging port is within WW2_AI_ASSAULT_MAX_TURNS of sailing of the target.   */
bool CvUnitAI::AI_ww2InvasionPlan(CvCity*& pTarget, CvCity*& pStaging)
{
	pTarget = NULL;
	pStaging = NULL;
	if (isHuman() || isBarbarian())
	{
		return false;
	}
	std::vector<CvCity*> apTargets;
	std::vector<CvCity*> apStaging;
	GET_PLAYER(getOwnerINLINE()).AI_ww2InvasionTargets(apTargets, apStaging);
	int iMaxDist = std::max(1, GC.getDefineINT("WW2_AI_ASSAULT_MAX_TURNS")) * std::max(1, getGroup()->baseMoves());
	for (uint i = 0; i < apTargets.size(); ++i)
	{
		if (stepDistance(apStaging[i]->getX_INLINE(), apStaging[i]->getY_INLINE(), apTargets[i]->getX_INLINE(), apTargets[i]->getY_INLINE()) <= iMaxDist)
		{
			pTarget = apTargets[i];
			pStaging = apStaging[i];
			return true;
		}
	}
	return false;
}

/* build 18: own land units loaded on own transports (UNITAI_ASSAULT_SEA) on this tile */
int CvUnitAI::AI_ww2PortCargo() const
{
	int iCount = 0;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getDomainType() != DOMAIN_LAND)
		{
			continue;
		}
		CvUnit* pTransport = pLoopUnit->getTransportUnit();
		if (pTransport != NULL && pTransport->AI_getUnitAIType() == UNITAI_ASSAULT_SEA)
		{
			iCount++;
		}
	}
	return iCount;
}

/* build 21: what the loaded transports on this tile carry: Marines (amphibious), tanks (armor) and */
/* artillery (collateral units), and their summed attack power (same scale as AI_ww2TargetPower).   */
/* One pass over the tile.                                                                          */
void CvUnitAI::AI_ww2PortCargoMix(int& iMarines, int& iTanks, int& iArtillery, int& iPower) const
{
	static int s_iArmor = -2;
	if (s_iArmor == -2)
	{
		s_iArmor = GC.getInfoTypeForString("UNITCOMBAT_ARMOR", true);
	}
	iMarines = 0;
	iTanks = 0;
	iArtillery = 0;
	iPower = 0;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getDomainType() != DOMAIN_LAND)
		{
			continue;
		}
		CvUnit* pTransport = pLoopUnit->getTransportUnit();
		if (pTransport == NULL || pTransport->AI_getUnitAIType() != UNITAI_ASSAULT_SEA)
		{
			continue;
		}
		if (pLoopUnit->canAttack())
		{
			iPower += pLoopUnit->currEffectiveStr(NULL, NULL);
		}
		if (pLoopUnit->AI_getUnitAIType() == UNITAI_COLLATERAL)
		{
			iArtillery++;
		}
		else if (pLoopUnit->isAmphib())
		{
			iMarines++;
		}
		else if (s_iArmor >= 0 && pLoopUnit->getUnitCombatType() == (UnitCombatTypes)s_iArmor)
		{
			iTanks++;
		}
	}
}

/* build 18: when a gathered invasion strikes, the other loaded transports in the port (full moves, */
/* not yet moved) join this stack so all of them sail together. Released again if no target found.  */
void CvUnitAI::AI_ww2JoinInvasionTransports(std::vector<int>& aiJoined)
{
	if (isHuman() || isBarbarian() || !plot()->isCity())
	{
		return;
	}
	CvSelectionGroup* pGroup = getGroup();
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit == this || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getGroup() == pGroup)
		{
			continue;
		}
		if (pLoopUnit->AI_getUnitAIType() != UNITAI_ASSAULT_SEA || !pLoopUnit->hasCargo() || pLoopUnit->isCargo())
		{
			continue;
		}
		if (pLoopUnit->hasMoved() || !pLoopUnit->canMove())
		{
			continue;
		}
		if (static_cast<CvUnitAI*>(pLoopUnit)->AI_ww2NoTargetThisTurn()) // build 27d: it found no landing target this turn (every unit is a CvUnitAI)
		{
			continue;
		}
		if (GET_PLAYER(getOwnerINLINE()).AI_ww2USIsShuttle(pLoopUnit))
		{
			continue; // build 27d: AI US shuttles never join a strike (build 28: nor forward shuttles)
		}
		pLoopUnit->joinGroup(pGroup);
		if (pLoopUnit->getGroup() == pGroup)
		{
			aiJoined.push_back(pLoopUnit->getID());
		}
	}
}

/* build 18: sail a loaded transport to the staging port. From another port only when the staging   */
/* port is at least 3 tiles closer to the target (so two ports cannot pass a transport back and      */
/* forth) and no troops are still walking to board it; from sea always. One path, only when moving.  */
bool CvUnitAI::AI_ww2MoveToStaging(CvCity* pTarget, CvCity* pStaging, bool bAtSea)
{
	if (pTarget == NULL || pStaging == NULL || atPlot(pStaging->plot()))
	{
		return false;
	}
	if (!bAtSea)
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_ASSAULT) > 0)
		{
			return false;
		}
		int iHere = stepDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
		int iThere = stepDistance(pStaging->getX_INLINE(), pStaging->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
		if (iThere + 3 > iHere)
		{
			return false;
		}
	}
	if (!generatePath(pStaging->plot(), 0, true))
	{
		return false;
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE(), 0, false, false, NO_MISSIONAI, pStaging->plot());
	return true;
}

void CvUnitAI::AI_ww2ReleaseInvasionEscorts(const std::vector<int>& aiJoined)
{
	for (int iI = 0; iI < (int)aiJoined.size(); iI++)
	{
		CvUnit* pLoopUnit = GET_PLAYER(getOwnerINLINE()).getUnit(aiJoined[iI]);
		if (pLoopUnit != NULL && pLoopUnit->getGroup() == getGroup() && pLoopUnit != this)
		{
			pLoopUnit->joinGroup(NULL);
		}
	}
}

/* WWII in the Pacific+ (Tigranes, build 17): the AI never walked a unit onto an empty enemy or      */
/* unowned Fort or Radar Station to capture it, and pillaged them instead. A lone attack, counter or */
/* pillage unit now looks within iMaxTurns for such a tile with no visible enemy on it and little    */
/* danger around, not already picked by another of its units, and goes there. The tile search is a  */
/* square of about 13x13 tiles of plain compares; a path is generated only for Fort/Radar tiles.     */
bool CvUnitAI::AI_ww2CaptureClaim(int iMaxTurns)
{
	if (AI_ww2StormActive())
	{
		return false; // build 32: the Red Army does not stop for Forts
	}
	if (isHuman() || isBarbarian() || getDomainType() != DOMAIN_LAND || !canFight() || isNoCapture())
	{
		return false;
	}
	if (getGroup()->getNumUnits() > 1)
	{
		return false; // one unit per tile; stacks keep their own plans
	}
	int iSearchRange = AI_searchRange(iMaxTurns);
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvPlot* pBestPlot = NULL;
	int iBestTurns = MAX_INT;
	for (int iDX = -iSearchRange; iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -iSearchRange; iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !isWW2ClaimImprovement(pLoopPlot->getImprovementType()) || pLoopPlot->isCity())
			{
				continue;
			}
			if (pLoopPlot->area() != area() || pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				continue;
			}
			if (pLoopPlot->isOwned() && !GET_TEAM(getTeam()).isAtWar(pLoopPlot->getTeam()))
			{
				continue;
			}
			if (!pLoopPlot->isRevealed(getTeam(), false) || pLoopPlot->isVisibleEnemyUnit(this))
			{
				continue;
			}
			if (kOwner.AI_getPlotDanger(pLoopPlot, 1, false) > 1)
			{
				continue;
			}
			if (kOwner.AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_PILLAGE, getGroup()) > 0)
			{
				continue; // another of our units is already on its way
			}
			int iPathTurns;
			if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, 0, true, &iPathTurns) && iPathTurns <= iMaxTurns && iPathTurns < iBestTurns)
			{
				iBestTurns = iPathTurns;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_PILLAGE, pBestPlot);
	return true;
}


/* WWII in the Pacific+ (Tigranes, build 27): Forts as military targets. An AI land unit or stack (attack,  */
/* city attack, counter or pillage AI) looks at enemy Forts within WW2_AI_FORT_TARGET_RANGE tiles (3):       */
/* an empty one (no enemy unit that can defend; planes alone do not) it walks into and captures; a defended  */
/* one it attacks only on good odds, judged like a city (best attacker's odds at least                       */
/* WW2_AI_FORT_ATTACK_ODDS percent, or a stack at least 1.5 times as strong as the defenders). It picks a    */
/* Fort only when no enemy city is as close, and keeps it WW2_AI_FORT_TARGET_TURNS turns (4) so it does not  */
/* turn back and forth. Player-built and map Forts count the same. Cost: a 7x7 square of plain compares per  */
/* unit or stack; a path is searched only for enemy Fort tiles in it (Forts are few). No loop.              */
bool CvUnitAI::AI_ww2FortTarget()
{
	if (AI_ww2StormActive())
	{
		return false; // build 32: the Red Army does not stop for Forts
	}
	if (isHuman() || isBarbarian() || getDomainType() != DOMAIN_LAND || isCargo() || !canAttack() || isNoCapture())
	{
		return false;
	}
	ImprovementTypes eFort = getWW2FortImprovement();
	if (eFort == NO_IMPROVEMENT)
	{
		return false;
	}
	int iRange = GC.getDefineINT("WW2_AI_FORT_TARGET_RANGE");
	if (iRange <= 0)
	{
		iRange = 3;
	}
	int iOddsNeeded = GC.getDefineINT("WW2_AI_FORT_ATTACK_ODDS");
	if (iOddsNeeded <= 0)
	{
		iOddsNeeded = 60;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iGroup = getGroup()->getID();
	int iUnits = getGroup()->getNumUnits();

	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	bool bKept = false;
	int iKept = kOwner.AI_ww2FortTarget(iGroup);
	CvPlot* pKept = (iKept >= 0) ? GC.getMapINLINE().plotByIndexINLINE(iKept) : NULL;
	if (pKept != NULL)
	{
		if (pKept->getImprovementType() == eFort && !pKept->isCity() && pKept->isOwned() && atWar(pKept->getTeam(), getTeam())
			&& pKept->area() == area() && !atPlot(pKept) && stepDistance(getX_INLINE(), getY_INLINE(), pKept->getX_INLINE(), pKept->getY_INLINE()) <= iRange + 1)
		{
			pBestPlot = pKept;
			bKept = true;
		}
		else
		{
			kOwner.AI_ww2SetFortTarget(iGroup, -1);
		}
	}

	if (pBestPlot == NULL)
	{
		// the nearest enemy city in range: a Fort is chosen only if it is nearer
		int iCityDistance = MAX_INT;
		for (int iDX = -iRange; iDX <= iRange; iDX++)
		{
			for (int iDY = -iRange; iDY <= iRange; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
				if (pLoopPlot != NULL && pLoopPlot->isCity() && pLoopPlot->area() == area() && pLoopPlot->isRevealed(getTeam(), false)
					&& atWar(pLoopPlot->getTeam(), getTeam()))
				{
					iCityDistance = std::min(iCityDistance, stepDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()));
				}
			}
		}
		for (int iDX = -iRange; iDX <= iRange; iDX++)
		{
			for (int iDY = -iRange; iDY <= iRange; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
				if (pLoopPlot == NULL || pLoopPlot->getImprovementType() != eFort || pLoopPlot->isCity() || !pLoopPlot->isOwned()
					|| pLoopPlot->area() != area() || atPlot(pLoopPlot) || !pLoopPlot->isRevealed(getTeam(), false) || !atWar(pLoopPlot->getTeam(), getTeam()))
				{
					continue;
				}
				int iDistance = stepDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
				if (iDistance >= iCityDistance)
				{
					continue; // a city as close or closer: the city code decides
				}
				int iValue = 0;
				if (!pLoopPlot->isVisibleEnemyDefender(this))
				{
					iValue = 1000; // empty, or planes only: walk in
				}
				else
				{
					int iOdds = getGroup()->AI_attackOdds(pLoopPlot, true);
					int iPower = (iUnits > 1) ? getGroup()->AI_compareStacks(pLoopPlot, true, true, true) : 0;
					if (iOdds < iOddsNeeded && iPower < 150)
					{
						continue;
					}
					iValue = 500 + iOdds;
				}
				iValue -= 50 * iDistance;
				if (iValue <= iBestValue)
				{
					continue;
				}
				int iPathTurns;
				if (generatePath(pLoopPlot, 0, true, &iPathTurns) && iPathTurns <= iRange)
				{
					iBestValue = iValue;
					pBestPlot = pLoopPlot;
				}
			}
		}
	}
	if (pBestPlot == NULL)
	{
		return false;
	}
	// a kept target that is defended is attacked only while the odds still hold
	if (bKept && pBestPlot->isVisibleEnemyDefender(this))
	{
		int iOdds = getGroup()->AI_attackOdds(pBestPlot, true);
		int iPower = (iUnits > 1) ? getGroup()->AI_compareStacks(pBestPlot, true, true, true) : 0;
		if (iOdds < iOddsNeeded && iPower < 150)
		{
			kOwner.AI_ww2SetFortTarget(iGroup, -1);
			return false;
		}
	}
	int iPathTurns;
	if (!generatePath(pBestPlot, 0, true, &iPathTurns))
	{
		kOwner.AI_ww2SetFortTarget(iGroup, -1);
		return false;
	}
	if (!bKept)
	{
		kOwner.AI_ww2SetFortTarget(iGroup, GC.getMapINLINE().plotNumINLINE(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE()));
		CvString szLine;
		szLine.Format("Turn %d (%S): %d unit(s) at (%d,%d) target the %s enemy Fort at (%d,%d), %d tiles away\n", GC.getGameINLINE().getGameTurn(),
			kOwner.getCivilizationShortDescription(), iUnits, getX_INLINE(), getY_INLINE(), pBestPlot->isVisibleEnemyDefender(this) ? "defended" : "empty",
			pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), stepDistance(getX_INLINE(), getY_INLINE(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE()));
		gDLL->logMsg("WW2_Forts.log", szLine);
	}
	if (iPathTurns <= 1)
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_PILLAGE, pBestPlot);
	}
	else
	{
		CvPlot* pEndTurnPlot = getPathEndTurnPlot();
		if (pEndTurnPlot == NULL || atPlot(pEndTurnPlot))
		{
			return false;
		}
		getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), 0, false, false, MISSIONAI_PILLAGE, pBestPlot);
	}
	return true;
}


// WWII in the Pacific+ (Tigranes, build 20): ships and troops meet, part 1. In the build 19 patch autorun the
// US West Coast held about 22 landing troops and the city build code counted them as cargo, but they never
// boarded: their own orders kept them in place. Now an AI landing unit (city attack, attack or counter) in its
// own coastal city, in an area planned for a sea assault, with no orders yet this turn, boards an own transport
// in the same city that has room for its whole group, then ends its turn. Each unit boards at most once per
// turn (a short list kept in memory, not in saves), so a transport that unloads it cannot start a load/unload
// loop. Cost: one pass over the units on the city tile, only for idle landing units standing in a city.
bool CvUnitAI::AI_ww2BoardWaitingTransport()
{
	if (isHuman() || isBarbarian() || getDomainType() != DOMAIN_LAND || isCargo())
	{
		return false;
	}
	// WW2 build 21 (US assist 2): the AI US also boards its artillery (collateral units), but only paired: the
	// artillery aboard transports in this port stays no more than the assault troops aboard them. The build 20
	// autorun left 9 Artillery idle in Pearl Harbor from turn 22, and 19 artillery in Bora Bora, because
	// collateral units never boarded. US troops also board in a port whose island has no land war going on
	// (a small island like Bora Bora may not count as an assault area).
	// build 24: artillery boards no more (Tigran: ships and planes are the artillery in island warfare). The
	// pairing code below stays for reference but never runs (bBoardArtillery is false).
	bool bUS = GET_PLAYER(getOwnerINLINE()).AI_isWW2America();
	const bool bBoardArtillery = false;
	UnitAITypes eAI = AI_getUnitAIType();
	if (eAI != UNITAI_ATTACK_CITY && eAI != UNITAI_ATTACK && eAI != UNITAI_COUNTER && !(bBoardArtillery && eAI == UNITAI_COLLATERAL))
	{
		return false;
	}
	if (GET_PLAYER(getOwnerINLINE()).AI_ww2WantedAtMidway(this))
	{
		return false; // build 31: it is flown to Midway
	}
	if (GET_PLAYER(getOwnerINLINE()).AI_ww2FliesToFirstTarget(this))
	{
		return false; // build 35: it is flown to Pearl Harbor
	}
	CvPlot* pPlot = plot();
	if (!pPlot->isCity() || pPlot->getOwnerINLINE() != getOwnerINLINE() || !pPlot->isCoastalLand())
	{
		return false;
	}
	AreaAITypes eAreaAI = area()->getAreaAIType(getTeam());
	if (bUS)
	{
		if (eAreaAI == AREAAI_OFFENSIVE || eAreaAI == AREAAI_DEFENSIVE || eAreaAI == AREAAI_MASSING)
		{
			return false; // a land war on this island: the troops are needed here
		}
	}
	else if (eAreaAI != AREAAI_ASSAULT && eAreaAI != AREAAI_ASSAULT_MASSING && eAreaAI != AREAAI_ASSAULT_ASSIST)
	{
		return false;
	}
	if (getGroup()->headMissionQueueNode() != NULL || !canMove())
	{
		return false;
	}
	if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pPlot, 2) > 0)
	{
		return false;
	}

	static int s_iTurn = -1;
	static std::vector<std::pair<int, int> > s_aBoarded; // (owner, unit id) that boarded this turn
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (iTurn != s_iTurn)
	{
		s_iTurn = iTurn;
		s_aBoarded.clear();
	}
	std::pair<int, int> kKey((int)getOwnerINLINE(), getID());
	for (size_t i = 0; i < s_aBoarded.size(); i++)
	{
		if (s_aBoarded[i] == kKey)
		{
			return false;
		}
	}

	int iGroupSize = getGroup()->getNumUnits();
	int iGroupCollateral = 0;
	{
		// only landing troops board: never take a city defender or a worker along
		CLLNode<IDInfo>* pCheckNode = getGroup()->headUnitNode();
		while (pCheckNode != NULL)
		{
			CvUnit* pCheckUnit = ::getUnit(pCheckNode->m_data);
			pCheckNode = getGroup()->nextUnitNode(pCheckNode);
			if (pCheckUnit == NULL)
			{
				continue;
			}
			UnitAITypes eCheckAI = pCheckUnit->AI_getUnitAIType();
			if (bBoardArtillery && eCheckAI == UNITAI_COLLATERAL)
			{
				iGroupCollateral++;
				continue;
			}
			if (eCheckAI != UNITAI_ATTACK_CITY && eCheckAI != UNITAI_ATTACK && eCheckAI != UNITAI_COUNTER)
			{
				return false;
			}
		}
	}
	if (iGroupCollateral > 0)
	{
		// artillery boards only while the artillery aboard in this port stays no more than the assault troops aboard
		int iAboardAssault = 0;
		int iAboardCollateral = 0;
		CLLNode<IDInfo>* pAboardNode = pPlot->headUnitNode();
		while (pAboardNode != NULL)
		{
			CvUnit* pAboard = ::getUnit(pAboardNode->m_data);
			pAboardNode = pPlot->nextUnitNode(pAboardNode);
			if (pAboard == NULL || pAboard->getOwnerINLINE() != getOwnerINLINE() || pAboard->getDomainType() != DOMAIN_LAND)
			{
				continue;
			}
			CvUnit* pHull = pAboard->getTransportUnit();
			if (pHull == NULL || pHull->AI_getUnitAIType() != UNITAI_ASSAULT_SEA)
			{
				continue;
			}
			if (pAboard->AI_getUnitAIType() == UNITAI_COLLATERAL)
			{
				iAboardCollateral++;
			}
			else
			{
				iAboardAssault++;
			}
		}
		if (iAboardCollateral + iGroupCollateral > iAboardAssault + (iGroupSize - iGroupCollateral))
		{
			return false;
		}
	}
	CvUnit* pBestTransport = NULL;
	int iBestSpace = MAX_INT;
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->AI_getUnitAIType() != UNITAI_ASSAULT_SEA)
		{
			continue;
		}
		if (pLoopUnit->getGroup()->headMissionQueueNode() != NULL)
		{
			continue; // already sailing somewhere
		}
		int iSpace = pLoopUnit->cargoSpaceAvailable(getSpecialUnitType(), getDomainType());
		if (iSpace < iGroupSize || !canLoadUnit(pLoopUnit, pPlot))
		{
			continue;
		}
		if (iSpace < iBestSpace) // fill the fullest transport first, so stacks are ready to sail sooner
		{
			iBestSpace = iSpace;
			pBestTransport = pLoopUnit;
		}
	}
	if (pBestTransport == NULL)
	{
		return false;
	}

	CLLNode<IDInfo>* pGroupNode = getGroup()->headUnitNode();
	while (pGroupNode != NULL)
	{
		CvUnit* pGroupUnit = ::getUnit(pGroupNode->m_data);
		pGroupNode = getGroup()->nextUnitNode(pGroupNode);
		if (pGroupUnit != NULL)
		{
			s_aBoarded.push_back(std::make_pair((int)pGroupUnit->getOwnerINLINE(), pGroupUnit->getID()));
		}
	}
	getGroup()->setTransportUnit(pBestTransport);
	if (isCargo())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	return false;
}


// WWII in the Pacific+ (Tigranes, build 20): ships and troops meet, part 4. Marines (and any other amphibious
// land unit) need a Military Academy, which only a Great General can build. The AI US had one (San Francisco),
// human US players build four. While an AI player has fewer than 3 Academies and its civilization has an
// amphibious unit that needs one, its Great General settles one in its most productive coastal city on the same
// landmass that has the manpower (state religion prerequisite) for that unit. One city loop, Great Generals only.
bool CvUnitAI::AI_ww2BuildAcademy()
{
	// build 31: never General Stilwell (Tigran: "he should be excluded from original count")
	if (isHuman() || isBarbarian() || AI_ww2IsStilwell())
	{
		return false;
	}
	static int s_iAcademy = -2;
	if (s_iAcademy == -2)
	{
		s_iAcademy = GC.getInfoTypeForString("BUILDING_MILITARY_ACADEMY");
	}
	if (s_iAcademy < 0)
	{
		return false;
	}
	BuildingTypes eAcademy = (BuildingTypes)s_iAcademy;
	if (!m_pUnitInfo->getBuildings(eAcademy) && !m_pUnitInfo->getForceBuildings(eAcademy))
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	// build 24 (Tigran: "insure at least first 3 great generals of any nations build Military Academy. Too many
	// units depend on that building to leave it to chance"): each of a nation's first 3 Great Generals settles
	// an Academy, whatever the nation already has, and with or without amphibious units. AI players only.
	bool bFirstGenerals = (kOwner.getGreatGeneralsCreated() <= 3);
	if (!bFirstGenerals && kOwner.getBuildingClassCount((BuildingClassTypes)GC.getBuildingInfo(eAcademy).getBuildingClassType()) >= 3)
	{
		return false;
	}

	// religions (manpower) the civilization's amphibious units need; -1 means one needs none
	std::vector<int> aiNeedReligion;
	CvCivilizationInfo& kCiv = GC.getCivilizationInfo(getCivilizationType());
	for (int iC = 0; iC < GC.getNumUnitClassInfos(); iC++)
	{
		UnitTypes eUnit = (UnitTypes)kCiv.getCivilizationUnits(iC);
		if (eUnit == NO_UNIT)
		{
			continue;
		}
		CvUnitInfo& kInfo = GC.getUnitInfo(eUnit);
		if (kInfo.getDomainType() != DOMAIN_LAND || kInfo.getPrereqBuilding() != s_iAcademy)
		{
			continue;
		}
		bool bAmphib = false;
		for (int iP = 0; iP < GC.getNumPromotionInfos(); iP++)
		{
			if (kInfo.getFreePromotions(iP) && GC.getPromotionInfo((PromotionTypes)iP).isAmphib())
			{
				bAmphib = true;
				break;
			}
		}
		if (bAmphib)
		{
			aiNeedReligion.push_back(kInfo.getPrereqReligion());
		}
	}
	bool bAnyCity = false;
	if (aiNeedReligion.empty())
	{
		if (!bFirstGenerals)
		{
			return false;
		}
		bAnyCity = true; // no amphibious unit needs it: any city, coastal or not
	}

	CvCity* pBestCity = NULL;
	int iBestValue = 0;
	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		if (pLoopCity->area() != area() || (!bAnyCity && !pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN())))
		{
			continue;
		}
		if (pLoopCity->getNumBuilding(eAcademy) > 0 || !canConstruct(pLoopCity->plot(), eAcademy))
		{
			continue;
		}
		bool bManpower = bAnyCity;
		for (size_t i = 0; i < aiNeedReligion.size(); i++)
		{
			if (aiNeedReligion[i] < 0 || pLoopCity->isHasReligion((ReligionTypes)aiNeedReligion[i]))
			{
				bManpower = true;
				break;
			}
		}
		if (!bManpower || pLoopCity->plot()->isVisibleEnemyUnit(this) || !AI_plotValid(pLoopCity->plot()))
		{
			continue;
		}
		if (kOwner.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_CONSTRUCT, getGroup()) > 0)
		{
			continue;
		}
		int iValue = 1 + pLoopCity->getYieldRate(YIELD_PRODUCTION);
		if (iValue > iBestValue && generatePath(pLoopCity->plot(), 0, true))
		{
			iBestValue = iValue;
			pBestCity = pLoopCity;
		}
	}
	if (pBestCity == NULL)
	{
		return false;
	}
	if (atPlot(pBestCity->plot()))
	{
		getGroup()->pushMission(MISSION_CONSTRUCT, eAcademy);
		return true;
	}
	generatePath(pBestCity->plot(), 0, true);
	CvPlot* pEndTurnPlot = getPathEndTurnPlot();
	if (pEndTurnPlot == NULL || atPlot(pEndTurnPlot))
	{
		return false;
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), 0, false, false, MISSIONAI_CONSTRUCT, pBestCity->plot());
	return true;
}

/************************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 26 patch): AI Ko-hyoteki midget submarines.                        */
/* The usual AI moves land units only within their own land area, so it would never send a midget at a      */
/* ship and would walk it off inland, where it beaches. Here a midget attacks the most valuable enemy ship   */
/* it may attack on the 8 tiles around it (canMoveInto with bAttack: coast tiles and ports, ships only);     */
/* with none it stays where it is (in a port or aboard its submarine). AI Japan never builds midgets; it     */
/* gets them only from events (Tokyo). Cost: a look at the 8 tiles around each AI midget, once a turn.      */
/************************************************************************************************************/
/************************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 28): AI counter-battery fire.                                      */
/* Field artillery may attack only enemy field artillery now (see CvPlot::getBestDefender). Each AI gun in   */
/* this group that can still attack looks at the 8 tiles around it; where canMoveInto allows an attack and   */
/* its odds against the gun it would meet are at least WW2_AI_COUNTER_BATTERY_ODDS (default 60), it leaves  */
/* the group and attacks the tile with the best odds. Returns true when at least one gun fired: the group   */
/* has changed, so its AI waits for the next slice. Cost: 8 tiles per gun, only for groups that hold a gun. */
/************************************************************************************************************/
bool CvUnitAI::AI_ww2CounterBattery()
{
	if (getDomainType() != DOMAIN_LAND || !GC.getGameINLINE().isOption(GAMEOPTION_DCM_RANGE_BOMBARD))
	{
		return false;
	}

	int iMinOdds = GC.getDefineINT("WW2_AI_COUNTER_BATTERY_ODDS");
	if (iMinOdds <= 0)
	{
		iMinOdds = 60;
	}

	std::vector<CvUnit*> aGuns;
	CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = getGroup()->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->isWW2CounterBattery() && pLoopUnit->canMove() && pLoopUnit->canAttack() && !pLoopUnit->isMadeAttack() && !pLoopUnit->isCargo())
		{
			aGuns.push_back(pLoopUnit);
		}
	}

	bool bFired = false;
	for (unsigned int iGun = 0; iGun < aGuns.size(); iGun++)
	{
		CvUnit* pGun = aGuns[iGun];
		CvPlot* pBestPlot = NULL;
		int iBestOdds = iMinOdds - 1;
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot* pLoopPlot = plotDirection(pGun->getX_INLINE(), pGun->getY_INLINE(), ((DirectionTypes)iI));
			if (pLoopPlot == NULL || !pLoopPlot->isVisibleEnemyUnit(pGun) || !pGun->canMoveInto(pLoopPlot, true))
			{
				continue;
			}
			if (pLoopPlot->getBestDefender(NO_PLAYER, pGun->getOwnerINLINE(), pGun, true) == NULL)
			{
				continue;
			}
			int iOdds = pGun->AI_attackOdds(pLoopPlot, false);
			if (iOdds > iBestOdds)
			{
				iBestOdds = iOdds;
				pBestPlot = pLoopPlot;
			}
		}
		if (pBestPlot != NULL)
		{
			if (pGun->getGroup()->getNumUnits() > 1)
			{
				pGun->joinGroup(NULL);
			}
			pGun->getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_DIRECT_ATTACK);
			// only a shot that really started counts: a refused attack must not hold the group's AI every slice
			if (pGun->isMadeAttack() || pGun->isFighting())
			{
				bFired = true;
			}
		}
	}
	if (bFired)
	{
		return true;
	}

	// build 36: with no enemy gun to fight, the guns range-bombard enemy ships next to them. The ranged bombardment AI
	// (AI_RbombardUnit) looks only at tiles of the gun's own land area, so AI guns never fired out to sea. City defenses
	// and stacks of 3 or more troops in reach come first: then the guns are left to the AI that handles those.
	for (unsigned int iShore = 0; iShore < aGuns.size(); iShore++)
	{
		CvUnit* pShoreGun = aGuns[iShore];
		if (pShoreGun->isMadeAttack() || !pShoreGun->canMove())
		{
			continue;
		}
		CvPlot* pShipPlot = NULL;
		int iMostShips = 0;
		bool bLandTarget = false;
		for (int iDir = 0; iDir < NUM_DIRECTION_TYPES; iDir++)
		{
			CvPlot* pNextPlot = plotDirection(pShoreGun->getX_INLINE(), pShoreGun->getY_INLINE(), ((DirectionTypes)iDir));
			if (pNextPlot == NULL || !pNextPlot->isVisible(getTeam(), false)
				|| !pShoreGun->canBombardAtRanged(pShoreGun->plot(), pNextPlot->getX_INLINE(), pNextPlot->getY_INLINE()))
			{
				continue;
			}
			int iDefenders = pNextPlot->getNumVisibleEnemyDefenders(pShoreGun);
			if (!pNextPlot->isWater())
			{
				if (pNextPlot->isCity() || iDefenders >= 3)
				{
					bLandTarget = true;
					break;
				}
			}
			else if (iDefenders > iMostShips)
			{
				iMostShips = iDefenders;
				pShipPlot = pNextPlot;
			}
		}
		if (bLandTarget || pShipPlot == NULL)
		{
			continue;
		}
		// the whole group gets the order, as in AI_RbombardUnit: every gun in it fires, the other units do nothing
		pShoreGun->getGroup()->pushMission(MISSION_RBOMBARD, pShipPlot->getX_INLINE(), pShipPlot->getY_INLINE());
		// as above, only a shot that was really fired counts
		if (pShoreGun->isMadeAttack())
		{
			return true;
		}
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 29): AI Ko-hyoteki midget submarines. Tigran: "lets make it a proper unit".
// One line per decision in Logs/WW2_Midget.log. Nothing here loops: a midget strikes at most once (it is always
// lost), a refused strike ends its turn, and a submarine looks for a raid target at most once a turn, with at
// most 3 path searches of at most 2 turns, and only when it sails alone.
static void ww2MidgetLog(const char* szWhat, const CvUnit* pUnit, const CvPlot* pPlot)
{
	CvString szLine;
	szLine.Format("turn %d %s: %S of %S at %d,%d -> %d,%d\n", GC.getGameINLINE().getGameTurn(), szWhat,
		pUnit->getName().GetCString(), GET_PLAYER(pUnit->getOwnerINLINE()).getName(), pUnit->getX_INLINE(), pUnit->getY_INLINE(),
		pPlot != NULL ? pPlot->getX_INLINE() : -1, pPlot != NULL ? pPlot->getY_INLINE() : -1);
	gDLL->logMsg("WW2_Midget.log", szLine);
}

// build 35 (bug): a ship's worth to a midget. It was 1 + the production cost, but ships nobody can build (every
// Battleship I class: the US battleships at Pearl Harbor, Queen Elizabeth, Kongo) cost -1 and so were worth 0, below any
// cruiser: in every logged autorun of builds 30-34 both AI midgets struck the heavy cruisers at 126,62 on turn 22 and
// never Pearl Harbor itself. Such a ship now counts as 40 per point of strength (a Battleship I, 50: 2000, between a
// Cruiser II, 1200, and a Battleship II, 2200). Cost: one lookup per ship looked at.
// build 36: a destroyer is worth 0 (no target): it sinks the midget 99 times in 100.
static int ww2MidgetShipValue(const CvUnit* pShip)
{
	if (pShip->isWW2Destroyer())
	{
		return 0;
	}
	int iCost = pShip->getUnitInfo().getProductionCost();
	if (iCost <= 0)
	{
		iCost = 40 * pShip->getUnitInfo().getCombat();
	}
	return 1 + std::max(0, iCost);
}

// the best ship a midget at pCenter could strike on a tile next to it (a battleship or carrier first: production cost)
static CvPlot* ww2MidgetTarget(const CvUnit* pMidget, const CvPlot* pCenter, int* piValue)
{
	CvPlot* pBest = NULL;
	int iBest = 0;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(pCenter->getX_INLINE(), pCenter->getY_INLINE(), ((DirectionTypes)iI));
		if (pLoopPlot == NULL || !pLoopPlot->isVisibleEnemyUnit(pMidget) || !pMidget->canMoveInto(pLoopPlot, true))
		{
			continue;
		}
		CvUnit* pDefender = pLoopPlot->getBestDefender(NO_PLAYER, pMidget->getOwnerINLINE(), pMidget, true);
		if (pDefender == NULL || pDefender->getDomainType() != DOMAIN_SEA)
		{
			continue;
		}
		int iValue = ww2MidgetShipValue(pDefender); // build 35: unbuildable battleships count too
		if (iValue > iBest)
		{
			iBest = iValue;
			pBest = pLoopPlot;
		}
	}
	if (piValue != NULL)
	{
		*piValue = iBest;
	}
	return pBest;
}

// the midget strikes the best ship next to it; true if it had a target (struck, or refused and its turn ended)
static bool ww2MidgetStrike(CvUnit* pMidget)
{
	if (!pMidget->canMove() || pMidget->isMadeAttack() || !pMidget->canAttack())
	{
		return false;
	}
	CvPlot* pTarget = ww2MidgetTarget(pMidget, pMidget->plot(), NULL);
	if (pTarget == NULL)
	{
		return false;
	}
	pMidget->getGroup()->pushMission(MISSION_MOVE_TO, pTarget->getX_INLINE(), pTarget->getY_INLINE(), MOVE_DIRECT_ATTACK);
	if (pMidget->isMadeAttack() || pMidget->isFighting())
	{
		ww2MidgetLog("midget strikes", pMidget, pTarget);
		return true;
	}
	// refused: no second try this turn
	pMidget->getGroup()->clearMissionQueue();
	pMidget->finishMoves();
	ww2MidgetLog("midget strike refused", pMidget, pTarget);
	return true;
}

// an AI midget: strikes a ship next to it, else boards one of our submarines in port, else waits
bool CvUnitAI::AI_ww2MidgetAttack()
{
	if (!isWW2KoHyoteki() || isHuman())
	{
		return false;
	}

	if (ww2MidgetStrike(this))
	{
		return true;
	}

	if (!isCargo() && plot()->isCity())
	{
		CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = plot()->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit != this && pLoopUnit->getOwnerINLINE() == getOwnerINLINE()
				&& pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->getInvisibleType() != NO_INVISIBLE && canLoadUnit(pLoopUnit, plot()))
			{
				setTransportUnit(pLoopUnit); // the midget sleeps aboard; its submarine takes it to a target
				ww2MidgetLog("midget boards", pLoopUnit, plot());
				return true;
			}
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

// an AI submarine (any ship) with a midget aboard: the midget strikes a ship next to us, or once a turn the ship
// sails, alone, to a water tile next to the best ship or port the midget could strike within 4 tiles, at most
// 2 turns away. Ships of a task force take no detour. false: nothing done here, the ship's own AI goes on.
bool CvUnitAI::AI_ww2MidgetCarrierRaid()
{
	if (getDomainType() != DOMAIN_SEA || getCargo() <= 0 || isHuman())
	{
		return false;
	}

	CvUnit* pMidget = NULL;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->getTransportUnit() == this && pLoopUnit->isWW2KoHyoteki()
			&& pLoopUnit->canMove() && !pLoopUnit->isMadeAttack())
		{
			pMidget = pLoopUnit;
			break;
		}
	}
	if (pMidget == NULL)
	{
		return false;
	}

	if (ww2MidgetStrike(pMidget))
	{
		return true;
	}

	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2RaidTurn == iTurn || !canMove() || getGroup()->getNumUnits() > 1)
	{
		return false;
	}
	m_iWW2RaidTurn = iTurn;
	if (GET_PLAYER(getOwnerINLINE()).AI_ww2TaskForceIndex(this) >= 0)
	{
		return false;
	}

	const int iRange = 4;
	CvPlot* pBestTarget = NULL;
	int iBestValue = 0;
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || pLoopPlot == plot() || !pLoopPlot->isVisibleEnemyUnit(pMidget) || !pMidget->canMoveInto(pLoopPlot, true))
			{
				continue;
			}
			CvUnit* pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), pMidget, true);
			if (pDefender == NULL || pDefender->getDomainType() != DOMAIN_SEA)
			{
				continue;
			}
			int iDist = plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
			int iValue = ww2MidgetShipValue(pDefender) * 10 / (1 + iDist); // build 35: unbuildable battleships count too
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestTarget = pLoopPlot;
			}
		}
	}
	if (pBestTarget == NULL)
	{
		return false;
	}

	// the water tiles next to the target, nearest first; at most 3 path searches
	CvPlot* apNext[NUM_DIRECTION_TYPES];
	int aiDist[NUM_DIRECTION_TYPES];
	int iNumNext = 0;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(pBestTarget->getX_INLINE(), pBestTarget->getY_INLINE(), ((DirectionTypes)iI));
		if (pLoopPlot == NULL || pLoopPlot == plot() || !pLoopPlot->isWater() || pLoopPlot->isVisibleEnemyUnit(this) || !canMoveInto(pLoopPlot))
		{
			continue;
		}
		int iDist = plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
		int iPos = iNumNext;
		while (iPos > 0 && aiDist[iPos - 1] > iDist)
		{
			apNext[iPos] = apNext[iPos - 1];
			aiDist[iPos] = aiDist[iPos - 1];
			iPos--;
		}
		apNext[iPos] = pLoopPlot;
		aiDist[iPos] = iDist;
		iNumNext++;
	}
	for (int iI = 0; iI < iNumNext && iI < 3; iI++)
	{
		int iPathTurns = MAX_INT;
		if (generatePath(apNext[iI], 0, false, &iPathTurns) && iPathTurns <= 2)
		{
			ww2MidgetLog("midget raid", this, pBestTarget);
			getGroup()->pushMission(MISSION_MOVE_TO, apNext[iI]->getX_INLINE(), apNext[iI]->getY_INLINE());
			return true;
		}
	}
	return false;
}
