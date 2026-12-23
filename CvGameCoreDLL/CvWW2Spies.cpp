// CvWW2Spies.cpp
// WWII in the Pacific+ (Tigranes, build 32): the computer's spies stop piling up on islands.
//
// Before, every landmass trained a spy per three cities even with no enemy city to walk to, nothing ever carried
// spies over the sea, and they guarded cities only in peacetime. Now, for computer players only:
//  1. attack spies are trained only where an enemy city can be reached on foot or from an Air Transport city, plus
//     WW2_AI_SPY_GUARDS guards per nation and one passenger per ferry submarine (ww2NeededSpies, for CvCityAI);
//  2. two guards stay in the nation's most valuable cities, and spies with nowhere to go guard the other Factory cities;
//  3. one submarine (two from four submarines up) carries stranded spies to the land next to an enemy port;
//  4. a spy in a city with an Air Transport jumps at once to any enemy city on the map (Tigran's rule, 23 Dec 2026).
//
// Cost: each idle spy loops over the cities once a turn and makes a few path searches; a ferry makes at most four.
// Everything is written to Logs/WW2_Spies.log.

#include "CvGameCoreDLL.h"
#include "CvPlayerAI.h"
#include "CvUnitAI.h"
#include "CvTeamAI.h"
#include "CvMap.h"
#include "CvArea.h"
#include "CvPlot.h"
#include "CvCity.h"
#include "CvGlobals.h"
#include "CvGameAI.h"
#include "CvGameCoreUtils.h"
#include "CvInfos.h"
#include "CvSelectionGroup.h"
#include "FProfiler.h"

// "turn 45 | player 0 Japan | spy 123 | at 66,78 TOKYO | <what>"
void logWW2Spy(const CvUnit* pSpy, const char* szWhat)
{
	if (pSpy == NULL || pSpy->isHuman() || pSpy->plot() == NULL)
	{
		return;
	}
	CvWString szCity;
	if (pSpy->plot()->getPlotCity() != NULL)
	{
		szCity = pSpy->plot()->getPlotCity()->getName();
	}
	CvString szLine;
	szLine.Format("turn %d | player %d %S | spy %d | at %d,%d %S | %s\n", GC.getGameINLINE().getGameTurn(),
		(int)pSpy->getOwnerINLINE(), GET_PLAYER(pSpy->getOwnerINLINE()).getCivilizationShortDescription(), pSpy->getID(),
		pSpy->getX_INLINE(), pSpy->getY_INLINE(), szCity.GetCString(), szWhat);
	gDLL->logMsg("WW2_Spies.log", szLine);
}

// a city of a nation at war with eTeam, in pArea or (NULL) anywhere
static bool ww2HasEnemyCity(TeamTypes eTeam, const CvArea* pArea)
{
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (kPlayer.isAlive() && GET_TEAM(eTeam).isAtWar(kPlayer.getTeam())
			&& ((pArea != NULL) ? pArea->getCitiesPerPlayer((PlayerTypes)iPlayer) : kPlayer.getNumCities()) > 0)
		{
			return true;
		}
	}
	return false;
}

// the team's Air Transport city in pArea nearest to a tile
static CvCity* ww2SpyAirport(TeamTypes eTeam, const CvArea* pArea, int iX, int iY)
{
	CvCity* pBest = NULL;
	int iBest = MAX_INT;
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kPlayer.isAlive() || kPlayer.getTeam() != eTeam)
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (pLoopCity->getMaxAirlift() > 0 && pLoopCity->area() == pArea)
			{
				int iDistance = plotDistance(iX, iY, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
				if (iDistance < iBest)
				{
					iBest = iDistance;
					pBest = pLoopCity;
				}
			}
		}
	}
	return pBest;
}

// two teams at war with the same nation: their spies leave each other alone
bool ww2ShareEnemy(TeamTypes eTeam, TeamTypes eOther)
{
	if (eTeam == NO_TEAM || eOther == NO_TEAM || GET_TEAM(eTeam).isAtWar(eOther))
	{
		return false;
	}
	for (int iTeam = 0; iTeam < MAX_CIV_TEAMS; iTeam++)
	{
		if (GET_TEAM((TeamTypes)iTeam).isAlive() && GET_TEAM(eTeam).isAtWar((TeamTypes)iTeam) && GET_TEAM(eOther).isAtWar((TeamTypes)iTeam))
		{
			return true;
		}
	}
	return false;
}

static bool ww2HasBuildingClass(const CvCity* pCity, const char* szClass)
{
	BuildingClassTypes eClass = (BuildingClassTypes)GC.getInfoTypeForString(szClass, true);
	if (eClass == NO_BUILDINGCLASS)
	{
		return false;
	}
	// a captured city keeps the building of the nation that built it, so the default one counts too
	BuildingTypes eOwn = (BuildingTypes)GC.getCivilizationInfo(pCity->getCivilizationType()).getCivilizationBuildings(eClass);
	BuildingTypes eDefault = (BuildingTypes)GC.getBuildingClassInfo(eClass).getDefaultBuildingIndex();
	return ((eOwn != NO_BUILDING && pCity->getNumBuilding(eOwn) > 0) || (eDefault != NO_BUILDING && pCity->getNumBuilding(eDefault) > 0));
}

// what a spy finds worth guarding, or worth visiting: the capital, the atomic bomb city, Factory cities; 0 for the rest
static int ww2SpyCityValue(const CvCity* pCity)
{
	int iValue = 0;
	if (pCity->isCapital())
	{
		iValue += 200;
	}
	if (ww2HasBuildingClass(pCity, "BUILDINGCLASS_ATOMIC_RESEARCH"))
	{
		iValue += 150;
	}
	if (ww2HasBuildingClass(pCity, "BUILDINGCLASS_FACTORY"))
	{
		iValue += 50;
	}
	return (iValue > 0) ? iValue + pCity->getPopulation() : 0;
}

// the post a spy guards or walks to, NULL if none
static CvPlot* ww2SpyPost(const CvUnit* pSpy)
{
	CvSelectionGroup* pGroup = pSpy->getGroup();
	return (pGroup != NULL && pGroup->AI_getMissionAIType() == MISSIONAI_GUARD_SPY) ? pGroup->AI_getMissionAIPlot() : NULL;
}

// the nation's own spy on guard on a tile (not aboard a ship), -1 if none: the one posted there, else the lowest number
static int ww2FirstSpyAt(const CvPlot* pPlot, PlayerTypes ePlayer)
{
	int iFirst = -1;
	bool bFirstPosted = false;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != ePlayer || !pLoopUnit->isSpy() || pLoopUnit->isCargo())
		{
			continue;
		}
		// a spy passing through does not push the guard out of its post
		bool bPosted = (ww2SpyPost(pLoopUnit) == pPlot);
		if (iFirst == -1 || (bPosted && !bFirstPosted) || (bPosted == bFirstPosted && pLoopUnit->getID() < iFirst))
		{
			iFirst = pLoopUnit->getID();
			bFirstPosted = bPosted;
		}
	}
	return iFirst;
}

// The WW2_AI_SPY_GUARDS most valuable cities of a nation: each keeps one spy for good. A city that already has its main
// guard, or one on the way, ranks higher: Factory cities differ only by their population, so the ranking changed every
// few turns and the guard with it (23 Dec 2026 game: Peking, Kaifeng, Nanking, five moves in 16 turns). The bonus is
// more than any population and less than the capital or the atomic bomb city, so a guard still moves up to those. The
// main guards are the spies whose guard mission names themselves (AI_ww2SpyGuard); stranded spies get no bonus.
static const int WW2_SPY_POST_KEEP = 60;

static void ww2MainPosts(PlayerTypes ePlayer, std::vector<CvCity*>& aPosts)
{
	aPosts.clear();
	std::vector<int> aiValues;
	int iPosts = std::max(0, GC.getDefineINT("WW2_AI_SPY_GUARDS"));
	std::vector<CvPlot*> aKept;
	int iUnitLoop;
	for (CvUnit* pLoopUnit = GET_PLAYER(ePlayer).firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(ePlayer).nextUnit(&iUnitLoop))
	{
		if (pLoopUnit->isSpy() && ww2SpyPost(pLoopUnit) != NULL && pLoopUnit->getGroup()->AI_getMissionAIUnit() == pLoopUnit)
		{
			aKept.push_back(ww2SpyPost(pLoopUnit));
		}
	}
	int iLoop;
	for (CvCity* pLoopCity = GET_PLAYER(ePlayer).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(ePlayer).nextCity(&iLoop))
	{
		int iValue = ww2SpyCityValue(pLoopCity);
		if (iValue <= 0)
		{
			continue;
		}
		if (std::find(aKept.begin(), aKept.end(), pLoopCity->plot()) != aKept.end())
		{
			iValue += WW2_SPY_POST_KEEP;
		}
		int iSlot = (int)aPosts.size();
		while (iSlot > 0 && iValue > aiValues[iSlot - 1])
		{
			iSlot--;
		}
		aPosts.insert(aPosts.begin() + iSlot, pLoopCity);
		aiValues.insert(aiValues.begin() + iSlot, iValue);
		if ((int)aPosts.size() > iPosts)
		{
			aPosts.pop_back();
			aiValues.pop_back();
		}
	}
}

static bool ww2IsMainGuard(const CvUnit* pSpy)
{
	CvCity* pCity = pSpy->plot()->getPlotCity();
	if (pCity == NULL || pCity->getOwnerINLINE() != pSpy->getOwnerINLINE() || ww2FirstSpyAt(pSpy->plot(), pSpy->getOwnerINLINE()) != pSpy->getID())
	{
		return false;
	}
	std::vector<CvCity*> aPosts;
	ww2MainPosts(pSpy->getOwnerINLINE(), aPosts);
	return (std::find(aPosts.begin(), aPosts.end(), pCity) != aPosts.end());
}

// submarines that may carry spies: none without submarines, one, or two from four submarines up
static int ww2SpyFerries(PlayerTypes ePlayer)
{
	int iSubs = 0;
	UnitClassTypes eSub1 = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_SUBMARINE", true);
	UnitClassTypes eSub2 = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_SUBMARINE_2", true);
	if (eSub1 != NO_UNITCLASS)
	{
		iSubs += GET_PLAYER(ePlayer).getUnitClassCount(eSub1);
	}
	if (eSub2 != NO_UNITCLASS)
	{
		iSubs += GET_PLAYER(ePlayer).getUnitClassCount(eSub2);
	}
	int iWanted = (iSubs >= 4) ? 2 : ((iSubs > 0) ? 1 : 0);
	return std::min(iWanted, std::max(0, GC.getDefineINT("WW2_AI_SPY_FERRIES")));
}

// how many spies the city's landmass should have (CvCityAI trains one while it has fewer); 0 = train none
int ww2NeededSpies(const CvCity* pCity, int iCitiesInArea)
{
	CvPlayerAI& kPlayer = GET_PLAYER(pCity->getOwnerINLINE());
	int iTotal = kPlayer.AI_totalUnitAIs(UNITAI_SPY);
	int iGuards = std::max(0, GC.getDefineINT("WW2_AI_SPY_GUARDS"));
	CvCity* pCapital = kPlayer.getCapitalCity();
	bool bHome = (pCapital != NULL && pCapital->area() == pCity->area());

	bool bReach = ww2HasEnemyCity(pCity->getTeam(), pCity->area());
	if (!bReach && ww2HasEnemyCity(pCity->getTeam(), NULL))
	{
		bReach = (ww2SpyAirport(pCity->getTeam(), pCity->area(), pCity->getX_INLINE(), pCity->getY_INLINE()) != NULL);
	}
	if (bReach)
	{
		if (iTotal >= GC.getDefineINT("WW2_AI_SPY_MAX"))
		{
			return 0;
		}
		return std::max(1, iCitiesInArea / 3) + (bHome ? iGuards : 0);
	}

	// no way to an enemy on foot or by air: the guards, and a passenger for each ferry submarine, in the capital's land
	if (!bHome)
	{
		return 0;
	}
	int iWanted = iGuards;
	if (ww2HasEnemyCity(pCity->getTeam(), NULL))
	{
		iWanted += ww2SpyFerries(pCity->getOwnerINLINE());
	}
	return (iTotal < iWanted) ? iWanted : 0;
}

// one line per computer nation every 5 turns
void logWW2SpyCount(PlayerTypes ePlayer)
{
	CvPlayerAI& kPlayer = GET_PLAYER(ePlayer);
	if (kPlayer.isHuman() || kPlayer.isBarbarian() || GC.getGameINLINE().getGameTurn() % 5 != 0)
	{
		return;
	}
	int iTotal = 0, iGuards = 0, iIdle = 0, iAbroad = 0, iAboard = 0, iFerries = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->AI_getUnitAIType() == UNITAI_SPY_SEA)
		{
			iFerries++;
		}
		if (!pLoopUnit->isSpy() || pLoopUnit->plot() == NULL)
		{
			continue;
		}
		iTotal++;
		CvCity* pCity = pLoopUnit->plot()->getPlotCity();
		if (pLoopUnit->isCargo())
		{
			iAboard++;
		}
		else if (pLoopUnit->plot()->getTeam() != kPlayer.getTeam())
		{
			iAbroad++;
		}
		else if (pCity != NULL && pCity->getOwnerINLINE() == ePlayer && ww2SpyCityValue(pCity) > 0 && ww2FirstSpyAt(pLoopUnit->plot(), ePlayer) == pLoopUnit->getID())
		{
			iGuards++;
		}
		else
		{
			iIdle++;
		}
	}
	if (iTotal == 0)
	{
		return;
	}
	CvString szLine;
	szLine.Format("turn %d | player %d %S | count: %d spies, %d on guard, %d abroad, %d aboard, %d other at home, %d ferry submarines\n",
		GC.getGameINLINE().getGameTurn(), (int)ePlayer, kPlayer.getCivilizationShortDescription(), iTotal, iGuards, iAbroad, iAboard, iIdle, iFerries);
	gDLL->logMsg("WW2_Spies.log", szLine);
}

// an AI spy in its own team's land; false leaves it to the stock spy AI (walk to an enemy city, scout)
bool CvUnitAI::AI_ww2SpyHome()
{
	PROFILE_FUNC();

	if (AI_ww2SpyGuard(true))
	{
		return true;
	}
	if (!ww2HasEnemyCity(getTeam(), NULL))
	{
		return false;
	}
	if (AI_ww2SpyFly())
	{
		return true;
	}
	if (ww2HasEnemyCity(getTeam(), area()))
	{
		return false;
	}

	// no enemy on this landmass: walk to its Air Transport
	CvCity* pAirport = ww2SpyAirport(getTeam(), area(), getX_INLINE(), getY_INLINE());
	if (pAirport != NULL && !atPlot(pAirport->plot()) && generatePath(pAirport->plot(), 0, true))
	{
		CvPlot* pStep = getPathEndTurnPlot();
		getGroup()->pushMission(MISSION_MOVE_TO, pStep->getX_INLINE(), pStep->getY_INLINE());
		return true;
	}

	if (AI_ww2SpyGuard(false))
	{
		return true;
	}
	// wait in a port for a submarine
	if (ww2SpyFerries(getOwnerINLINE()) > 0 && AI_pickupTargetSpy())
	{
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

// bMain: only the nation's main posts; otherwise every city worth guarding on this landmass. One spy to a city.
bool CvUnitAI::AI_ww2SpyGuard(bool bMain)
{
	std::vector<CvCity*> aPosts;
	if (bMain)
	{
		ww2MainPosts(getOwnerINLINE(), aPosts);
	}
	else
	{
		int iLoop;
		for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (pLoopCity->area() == area() && ww2SpyCityValue(pLoopCity) > 0)
			{
				aPosts.push_back(pLoopCity);
			}
		}
	}

	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && std::find(aPosts.begin(), aPosts.end(), pHere) != aPosts.end() && ww2FirstSpyAt(plot(), getOwnerINLINE()) == getID())
	{
		getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_SPY, plot(), bMain ? this : NULL);
		return true;
	}

	CvPlot* pOldPost = ww2SpyPost(this);
	CvCity* pBest = NULL;
	CvPlot* pBestStep = NULL;
	int iBest = 0;
	for (size_t iPost = 0; iPost < aPosts.size(); iPost++)
	{
		CvCity* pPost = aPosts[iPost];
		int iPathTurns;
		if (pPost == pHere || pPost->area() != area() || (pPost->plot() != pOldPost && ww2FirstSpyAt(pPost->plot(), getOwnerINLINE()) != -1)
			|| GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pPost->plot(), MISSIONAI_GUARD_SPY, getGroup()) > 0
			|| !generatePath(pPost->plot(), 0, true, &iPathTurns))
		{
			continue;
		}
		int iValue = 100 * ww2SpyCityValue(pPost) / (3 + iPathTurns);
		if (pPost->plot() == pOldPost)
		{
			iValue *= 2; // keep walking to the same post
		}
		if (iValue > iBest)
		{
			iBest = iValue;
			pBest = pPost;
			pBestStep = getPathEndTurnPlot();
		}
	}
	if (pBest == NULL || pBestStep == NULL)
	{
		return false;
	}
	if (pOldPost != pBest->plot())
	{
		logWW2Spy(this, CvString::format("goes to guard %S", pBest->getName().GetCString()).GetCString());
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pBestStep->getX_INLINE(), pBestStep->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_SPY, pBest->plot(), bMain ? this : NULL);
	return true;
}

// Tigran's rule (23 Dec 2026, computer only): "Air Transport wonder allows AI to pick ANY city on the map to instantly
// travel to". It ends the spy's turn and does not use up the city's airlift. One spy of a nation to a city.
bool CvUnitAI::AI_ww2SpyFly()
{
	if (GC.getDefineINT("WW2_AI_SPY_FLIGHTS") <= 0)
	{
		return false;
	}
	CvCity* pHere = plot()->getPlotCity();
	if (pHere == NULL || pHere->getTeam() != getTeam() || pHere->getMaxAirlift() <= 0)
	{
		return false;
	}
	CvCity* pBest = NULL;
	int iBest = 0;
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kPlayer.isAlive() || !GET_TEAM(getTeam()).isAtWar(kPlayer.getTeam()))
		{
			continue;
		}
		int iPoints = GET_TEAM(getTeam()).getEspionagePointsAgainstTeam(kPlayer.getTeam());
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (pLoopCity->plot()->plotCount(PUF_isSpy, -1, -1, getOwnerINLINE()) > 0)
			{
				continue;
			}
			int iValue = 50 + 10 * pLoopCity->getPopulation() + ww2SpyCityValue(pLoopCity) + GC.getGameINLINE().getSorenRandNum(150, "WW2 AI spy flight");
			if (iPoints <= 0) // no espionage points against them: no mission there yet
			{
				iValue /= 4;
			}
			if (iValue > iBest)
			{
				iBest = iValue;
				pBest = pLoopCity;
			}
		}
	}
	if (pBest == NULL)
	{
		return false;
	}
	logWW2Spy(this, CvString::format("flies to %S (%d,%d) of player %d", pBest->getName().GetCString(), pBest->getX_INLINE(), pBest->getY_INLINE(), (int)pBest->getOwnerINLINE()).GetCString());
	finishMoves();
	setXY(pBest->getX_INLINE(), pBest->getY_INLINE(), false, false, false);
	return true;
}

// Where a submarine with a spy aboard goes: the best enemy port it can reach. pWater is where the submarine stops,
// the returned tile is where the spy steps ashore: next to the port, or the port itself on a one-tile island.
CvPlot* CvUnitAI::AI_ww2SpyLanding(const CvUnit* pSpy, CvPlot*& pWater)
{
	pWater = NULL;
	CvCity* apBest[4] = {NULL, NULL, NULL, NULL};
	int aiBest[4] = {0, 0, 0, 0};
	int iI;
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kPlayer.isAlive() || !GET_TEAM(getTeam()).isAtWar(kPlayer.getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (!pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) || pLoopCity->plot()->plotCount(PUF_isSpy, -1, -1, getOwnerINLINE()) > 0)
			{
				continue;
			}
			int iValue = 1000 * (50 + 10 * pLoopCity->getPopulation() + ww2SpyCityValue(pLoopCity))
				/ (10 + plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()));
			int iSlot = 4;
			while (iSlot > 0 && iValue > aiBest[iSlot - 1])
			{
				iSlot--;
			}
			if (iSlot < 4)
			{
				for (iI = 3; iI > iSlot; iI--)
				{
					aiBest[iI] = aiBest[iI - 1];
					apBest[iI] = apBest[iI - 1];
				}
				aiBest[iSlot] = iValue;
				apBest[iSlot] = pLoopCity;
			}
		}
	}

	for (iI = 0; iI < 4; iI++)
	{
		// another ferry is on its way there
		if (apBest[iI] == NULL || GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(apBest[iI]->plot(), MISSIONAI_ATTACK_SPY, getGroup(), 1) > 0)
		{
			continue;
		}
		CvPlot* pBestLand = NULL;
		CvPlot* pBestWater = NULL;
		int iBest = MAX_INT;
		for (int iDir = 0; iDir <= NUM_DIRECTION_TYPES; iDir++)
		{
			bool bCity = (iDir == NUM_DIRECTION_TYPES);
			if (bCity && pBestLand != NULL)
			{
				break; // the city itself only when there is no land beside it
			}
			CvPlot* pLand = bCity ? apBest[iI]->plot() : plotDirection(apBest[iI]->getX_INLINE(), apBest[iI]->getY_INLINE(), (DirectionTypes)iDir);
			if (pLand == NULL || pLand->isWater() || pLand->area() != apBest[iI]->area() || (!bCity && pLand->isCity())
				|| !pSpy->canMoveInto(pLand, false, false, true))
			{
				continue;
			}
			for (int iSide = 0; iSide < NUM_DIRECTION_TYPES; iSide++)
			{
				CvPlot* pSea = plotDirection(pLand->getX_INLINE(), pLand->getY_INLINE(), (DirectionTypes)iSide);
				if (pSea == NULL || !pSea->isWater() || !AI_plotValid(pSea) || pSea->isVisibleEnemyUnit(this) || isWW2KnownMinedAgainst(pSea, getTeam()))
				{
					continue;
				}
				int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pSea->getX_INLINE(), pSea->getY_INLINE());
				if (iDistance < iBest)
				{
					iBest = iDistance;
					pBestLand = pLand;
					pBestWater = pSea;
				}
			}
		}
		if (pBestLand != NULL && (atPlot(pBestWater) || generatePath(pBestWater, 0, true)))
		{
			pWater = pBestWater;
			return pBestLand;
		}
	}
	return NULL;
}

// An AI submarine on ferry duty (UNITAI_SPY_SEA while it lasts); false sends it raiding as usual.
bool CvUnitAI::AI_ww2SpyFerry()
{
	PROFILE_FUNC();

	if (isHuman() || getUnitInfo().getDefaultUnitAIType() == UNITAI_PIRATE_SEA) // not the Hilfskreuzers
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	bool bOnDuty = (AI_getUnitAIType() == UNITAI_SPY_SEA);
	bool bInPort = (plot()->isCity() && plot()->getTeam() == getTeam());

	CvUnit* pSpy = NULL;
	if (hasCargo())
	{
		std::vector<CvUnit*> aCargo;
		getCargoUnits(aCargo);
		for (size_t iCargo = 0; iCargo < aCargo.size(); iCargo++)
		{
			if (aCargo[iCargo] != NULL && aCargo[iCargo]->isSpy())
			{
				pSpy = aCargo[iCargo];
			}
		}
	}

	// 1. no spy aboard: look for a stranded one
	if (pSpy == NULL)
	{
		CvUnit* pPassenger = NULL;
		if (!hasCargo() && cargoSpaceAvailable((SpecialUnitTypes)GC.getInfoTypeForString("SPECIALUNIT_PEOPLE", true), DOMAIN_LAND) > 0
			&& getDamage() * 100 <= maxHitPoints() * 40 && kOwner.AI_totalUnitAIs(UNITAI_SPY) > 0
			&& (bOnDuty || kOwner.AI_totalUnitAIs(UNITAI_SPY_SEA) < ww2SpyFerries(getOwnerINLINE())) && ww2HasEnemyCity(getTeam(), NULL))
		{
			int iBest = MAX_INT;
			int iLoop;
			for (CvUnit* pLoopUnit = kOwner.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kOwner.nextUnit(&iLoop))
			{
				if (!pLoopUnit->isSpy() || pLoopUnit->isCargo() || pLoopUnit->isDelayedDeath())
				{
					continue;
				}
				CvCity* pPort = pLoopUnit->plot()->getPlotCity();
				if (pPort == NULL || pPort->getOwnerINLINE() != getOwnerINLINE() || !pPort->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
				{
					continue;
				}
				int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pPort->getX_INLINE(), pPort->getY_INLINE());
				if (iDistance >= iBest || ww2HasEnemyCity(getTeam(), pPort->area())
					|| (GC.getDefineINT("WW2_AI_SPY_FLIGHTS") > 0 && ww2SpyAirport(getTeam(), pPort->area(), pPort->getX_INLINE(), pPort->getY_INLINE()) != NULL)
					|| ww2IsMainGuard(pLoopUnit)
					|| kOwner.AI_plotTargetMissionAIs(pPort->plot(), MISSIONAI_PICKUP, getGroup()) > 0)
				{
					continue;
				}
				if (!atPlot(pPort->plot()) && !generatePath(pPort->plot(), 0, true))
				{
					continue;
				}
				iBest = iDistance;
				pPassenger = pLoopUnit;
			}
		}
		if (pPassenger == NULL)
		{
			if (bOnDuty)
			{
				AI_setUnitAIType((UnitAITypes)getUnitInfo().getDefaultUnitAIType());
			}
			return false;
		}
		if (!bOnDuty)
		{
			AI_setUnitAIType(UNITAI_SPY_SEA);
		}
		if (!atPlot(pPassenger->plot()))
		{
			CvPlot* pPortPlot = pPassenger->plot();
			getGroup()->pushMission(MISSION_MOVE_TO, pPortPlot->getX_INLINE(), pPortPlot->getY_INLINE(), 0, false, false, MISSIONAI_PICKUP, pPortPlot);
			return true;
		}
		CvPlot* pTestWater = NULL;
		if (AI_ww2SpyLanding(pPassenger, pTestWater) == NULL || !pPassenger->canLoadUnit(this, plot()))
		{
			AI_setUnitAIType((UnitAITypes)getUnitInfo().getDefaultUnitAIType());
			return false; // nowhere to land it now: go raiding
		}
		pPassenger->setTransportUnit(this);
		logWW2Spy(pPassenger, CvString::format("boards submarine %d", getID()).GetCString());
		pSpy = pPassenger;
	}

	// 2. a spy aboard: land it, or sail on
	CvPlot* pWater = NULL;
	CvPlot* pLand = AI_ww2SpyLanding(pSpy, pWater);
	if (pLand != NULL && atPlot(pWater))
	{
		if (pSpy->canMove())
		{
			int iSpy = pSpy->getID();
			pSpy->getGroup()->pushMission(MISSION_MOVE_TO, pLand->getX_INLINE(), pLand->getY_INLINE(), MOVE_IGNORE_DANGER);
			pSpy = kOwner.getUnit(iSpy);
			if (pSpy != NULL && !pSpy->isCargo())
			{
				logWW2Spy(pSpy, CvString::format("landed by submarine %d", getID()).GetCString());
			}
		}
		if (canMove())
		{
			getGroup()->pushMission(MISSION_SKIP);
		}
		return true;
	}
	if (AI_ww2ShipToPort(bInPort ? 10 : 60, 12))
	{
		return true;
	}
	if (!bInPort && AI_ww2RaiderEvade())
	{
		return true;
	}
	if (pLand != NULL)
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pWater->getX_INLINE(), pWater->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pLand);
		return true;
	}
	if (bInPort)
	{
		pSpy->setTransportUnit(NULL);
		AI_setUnitAIType((UnitAITypes)getUnitInfo().getDefaultUnitAIType());
		return false;
	}
	if (AI_retreatToCity())
	{
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}
