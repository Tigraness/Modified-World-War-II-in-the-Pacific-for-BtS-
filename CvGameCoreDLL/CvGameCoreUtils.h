#pragma once

// utils.h

#ifndef CIV4_GAMECORE_UTILS_H
#define CIV4_GAMECORE_UTILS_H


//#include "CvStructs.h"
#include "CvGlobals.h"
#include "CvMap.h"

#ifndef _USRDLL
// use non inline functions when not in the dll
#define getMapINLINE	getMap
#define getGridHeightINLINE	getGridHeight
#define getGridWidthINLINE	getGridWidth
#define isWrapYINLINE	isWrapY
#define isWrapXINLINE	isWrapX
#define plotINLINE	plot
#define getX_INLINE	getX
#define getY_INLINE	getY

#endif

class CvPlot;
class CvCity;
class CvUnit;
class CvString;
class CvRandom;
class FAStarNode;
class FAStar;
class CvInfoBase;


#ifndef SQR
#define SQR(x) ( (x)*(x))
#endif

#undef max
#undef min

//sign function taken from FirePlace - JW
template<class T> __forceinline T getSign( T x ) { return (( x < 0 ) ? T(-1) : x > 0 ? T(1) : T(0)); };

inline int range(int iNum, int iLow, int iHigh)
{
	FAssertMsg(iHigh >= iLow, "High should be higher than low");

	if (iNum < iLow)
	{
		return iLow;
	}
	else if (iNum > iHigh)
	{
		return iHigh;
	}
	else
	{
		return iNum;
	}
}

inline float range(float fNum, float fLow, float fHigh)
{
	FAssertMsg(fHigh >= fLow, "High should be higher than low");

	if (fNum < fLow)
	{
		return fLow;
	}
	else if (fNum > fHigh)
	{
		return fHigh;
	}
	else
	{
		return fNum;
	}
}

inline int coordDistance(int iFrom, int iTo, int iRange, bool bWrap)
{
	if (bWrap && (abs(iFrom - iTo) > (iRange / 2)))
	{
		return (iRange - abs(iFrom - iTo));
	}

	return abs(iFrom - iTo);
}

inline int wrapCoordDifference(int iDiff, int iRange, bool bWrap)
{
	if (bWrap)
	{
		if (iDiff > (iRange / 2))
		{
			return (iDiff - iRange);
		}
		else if (iDiff < -(iRange / 2))
		{
			return (iDiff + iRange);
		}
	}

	return iDiff;
}

inline int xDistance(int iFromX, int iToX)
{
	return coordDistance(iFromX, iToX, GC.getMapINLINE().getGridWidthINLINE(), GC.getMapINLINE().isWrapXINLINE());
}

inline int yDistance(int iFromY, int iToY)
{
	return coordDistance(iFromY, iToY, GC.getMapINLINE().getGridHeightINLINE(), GC.getMapINLINE().isWrapYINLINE());
}

inline int dxWrap(int iDX)																													// Exposed to Python
{
	return wrapCoordDifference(iDX, GC.getMapINLINE().getGridWidthINLINE(), GC.getMapINLINE().isWrapXINLINE());
}

inline int dyWrap(int iDY)																													// Exposed to Python
{
	return wrapCoordDifference(iDY, GC.getMapINLINE().getGridHeightINLINE(), GC.getMapINLINE().isWrapYINLINE());
}

// 4 | 4 | 3 | 3 | 3 | 4 | 4
// -------------------------
// 4 | 3 | 2 | 2 | 2 | 3 | 4
// -------------------------
// 3 | 2 | 1 | 1 | 1 | 2 | 3
// -------------------------
// 3 | 2 | 1 | 0 | 1 | 2 | 3
// -------------------------
// 3 | 2 | 1 | 1 | 1 | 2 | 3
// -------------------------
// 4 | 3 | 2 | 2 | 2 | 3 | 4
// -------------------------
// 4 | 4 | 3 | 3 | 3 | 4 | 4
//
// Returns the distance between plots according to the pattern above...
inline int plotDistance(int iX1, int iY1, int iX2, int iY2)													// Exposed to Python
{
	int iDX;
	int iDY;

	iDX = xDistance(iX1, iX2);
	iDY = yDistance(iY1, iY2);

	return (std::max(iDX, iDY) + (std::min(iDX, iDY) / 2));
}

// 3 | 3 | 3 | 3 | 3 | 3 | 3
// -------------------------
// 3 | 2 | 2 | 2 | 2 | 2 | 3
// -------------------------
// 3 | 2 | 1 | 1 | 1 | 2 | 3
// -------------------------
// 3 | 2 | 1 | 0 | 1 | 2 | 3
// -------------------------
// 3 | 2 | 1 | 1 | 1 | 2 | 3
// -------------------------
// 3 | 2 | 2 | 2 | 2 | 2 | 3
// -------------------------
// 3 | 3 | 3 | 3 | 3 | 3 | 3
//
// Returns the distance between plots according to the pattern above...
inline int stepDistance(int iX1, int iY1, int iX2, int iY2)													// Exposed to Python
{
	return std::max(xDistance(iX1, iX2), yDistance(iY1, iY2));
}

inline CvPlot* plotDirection(int iX, int iY, DirectionTypes eDirection)							// Exposed to Python
{
	if(eDirection == NO_DIRECTION)
	{
		return GC.getMapINLINE().plotINLINE(iX, iY);
	}
	else
	{
		return GC.getMapINLINE().plotINLINE((iX + GC.getPlotDirectionX()[eDirection]), (iY + GC.getPlotDirectionY()[eDirection]));
	}
}

inline CvPlot* plotCardinalDirection(int iX, int iY, CardinalDirectionTypes eCardinalDirection)	// Exposed to Python
{
	return GC.getMapINLINE().plotINLINE((iX + GC.getPlotCardinalDirectionX()[eCardinalDirection]), (iY + GC.getPlotCardinalDirectionY()[eCardinalDirection]));
}

inline CvPlot* plotXY(int iX, int iY, int iDX, int iDY)																// Exposed to Python
{
	return GC.getMapINLINE().plotINLINE((iX + iDX), (iY + iDY));
}

inline DirectionTypes directionXY(int iDX, int iDY)																		// Exposed to Python
{
	if ((abs(iDX) > DIRECTION_RADIUS) || (abs(iDY) > DIRECTION_RADIUS))
	{
		return NO_DIRECTION;
	}
	else
	{
		return GC.getXYDirection((iDX + DIRECTION_RADIUS), (iDY + DIRECTION_RADIUS));
	}
}

inline DirectionTypes directionXY(const CvPlot* pFromPlot, const CvPlot* pToPlot)			// Exposed to Python
{
	return directionXY(dxWrap(pToPlot->getX_INLINE() - pFromPlot->getX_INLINE()), dyWrap(pToPlot->getY_INLINE() - pFromPlot->getY_INLINE()));
}

CvPlot* plotCity(int iX, int iY, int iIndex);																			// Exposed to Python
int plotCityXY(int iDX, int iDY);																									// Exposed to Python
int plotCityXY(const CvCity* pCity, const CvPlot* pPlot);													// Exposed to Python

CardinalDirectionTypes getOppositeCardinalDirection(CardinalDirectionTypes eDir);	// Exposed to Python 
DirectionTypes cardinalDirectionToDirection(CardinalDirectionTypes eCard);				// Exposed to Python
DllExport bool isCardinalDirection(DirectionTypes eDirection);															// Exposed to Python
DllExport DirectionTypes estimateDirection(int iDX, int iDY);																// Exposed to Python
DllExport DirectionTypes estimateDirection(const CvPlot* pFromPlot, const CvPlot* pToPlot);
DllExport float directionAngle(DirectionTypes eDirection);

DllExport bool atWar(TeamTypes eTeamA, TeamTypes eTeamB);												// Exposed to Python
bool isPotentialEnemy(TeamTypes eOurTeam, TeamTypes eTheirTeam);			// Exposed to Python

DllExport CvCity* getCity(IDInfo city);	// Exposed to Python
DllExport CvUnit* getUnit(IDInfo unit);	// Exposed to Python

bool isBeforeUnitCycle(const CvUnit* pFirstUnit, const CvUnit* pSecondUnit);
int getWW2FreeCivicsPlayer();	// build 37: the China taken over this turn, whose civics are free, or -1
bool isWW2JapanDefeated();	// WWII in the Pacific+ (build 36): Japan has surrendered or lost the war
bool isWW2DefeatedJapanTeam(TeamTypes eTeam); // build 36
bool isWW2Diplomacy1946(); // build 37 patches: the diplomacy of 1946 has been set after V-J Day (WW2Diplo1946.py)
int getWW2OccupationTurnsLeft(TeamTypes eVassal, TeamTypes eMaster); // build 36: turns that occupied Japan must still stay America's vassal, 0 for everybody else
bool isWW2NationalPromotionValid(PromotionTypes ePromotion, UnitTypes eUnit);	// WWII in the Pacific+
bool isPromotionValid(PromotionTypes ePromotion, UnitTypes eUnit, bool bLeader);	// Exposed to Python

int getPopulationAsset(int iPopulation);								// Exposed to Python
int getLandPlotsAsset(int iLandPlots);									// Exposed to Python
int getPopulationPower(int iPopulation);								// Exposed to Python
int getPopulationScore(int iPopulation);								// Exposed to Python
int getLandPlotsScore(int iLandPlots);									// Exposed to Python
int getTechScore(TechTypes eTech);											// Exposed to Python
int getWonderScore(BuildingClassTypes eWonderClass);		// Exposed to Python

ImprovementTypes finalImprovementUpgrade(ImprovementTypes eImprovement, int iCount = 0);		// Exposed to Python

int getWorldSizeMaxConscript(CivicTypes eCivic);								// Exposed to Python
int getWW2DraftTechBonus(TeamTypes eTeam);	// build 30
int getWW2DivineWindDraftBonus(PlayerTypes ePlayer);	// build 34: +1 draft for Japan with Divine Wind
TechTypes getWW2DraftTech();	// build 30
bool isWW2ParanoidPlayer(PlayerTypes ePlayer);	// build 30
bool isWW2InterventionCivic(CivicTypes eCivic);	// build 36
bool isWW2CommunismCivic(CivicTypes eCivic);	// build 36
int getWW2DraftAngerPercent(PlayerTypes ePlayer);	// build 36
bool isWW2InterventionistPlayer(PlayerTypes ePlayer);	// build 36
int getWW2InterventionLoot(PlayerTypes ePlayer, int iGold);	// build 36
bool isWW2ParanoidTeam(TeamTypes eTeam);	// build 30
int getWW2ParanoidYieldModifier(PlayerTypes ePlayer, YieldTypes eYield);	// build 30
TeamTypes getWW2LifelongEnemy(TeamTypes eTeam);	// build 30
bool isWW2LifelongEnemies(TeamTypes eTeam1, TeamTypes eTeam2);	// build 30
template <class tVARTYPE> class CLinkList;
struct TradeData;
void logWW2ParanoidTrade(const char* szWhat, PlayerTypes eParanoid, PlayerTypes eOther, const CLinkList<TradeData>* pParanoidGives, const CLinkList<TradeData>* pParanoidGets, int iPricePercent);	// build 30
void logWW2ParanoidSpy(PlayerTypes eSpy, PlayerTypes eTarget, int iTech, int iCost, const char* szResult);	// build 30
// build 30 (Tigran, 21 Dec 2026: "full logs about Stalin's international dealings"): Logs/WW2_Diplomacy.log
CvString ww2TradeListText(const CLinkList<TradeData>* pList, PlayerTypes eGiver = NO_PLAYER);
CvString ww2PlayerTag(PlayerTypes ePlayer);
CvString ww2TeamTag(TeamTypes eTeam);
void logWW2Diplomacy(const CvString& szBody, bool bStalin);
const char* getWW2DiploCause();
// Names the cause of the wars, peace and deal ends logged while it is in scope (restores the outer cause after).
class CvWW2DiploCause
{
public:
	CvWW2DiploCause(const char* szCause, bool bOnlyIfNone = false);	// bOnlyIfNone: keep an outer cause
	~CvWW2DiploCause();
private:
	const char* m_szOuter;
};
// build 30: Douglas MacArthur ("American Caesar"), see CvGameCoreUtils.cpp
UnitTypes getWW2MacArthurType();
bool isWW2YamamotoShip(const CvUnit* pUnit); // build 32: Admiral Yamamoto's flagship, see CvGameCoreUtils.cpp
bool isWW2Helicopter(UnitTypes eUnit);	// WW2 build 32
bool isWW2GarrisonCarrier(UnitTypes eUnit);	// WW2 build 36: a land unit that carries one Garrison or civilian (helicopters, Armored Truck)
bool isWW2SpecialCargoAllowed(UnitTypes eCarrier, SpecialUnitTypes eCargo);	// WW2 build 36: may this carrier take this kind of unit
CvUnit* getWW2MacArthur();
void setWW2MacArthurSeen(const CvUnit* pUnit);
PlayerTypes getWW2AmericaPlayer();
bool isWW2MacArthurOnPlot(const CvPlot* pPlot, TeamTypes eTeam);
CvUnit* getWW2MacArthurLeap(const CvUnit* pAttacker, const CvPlot* pAttackedPlot);
int getWW2MacArthurTrainingBonus(const CvCity* pCity, UnitTypes eUnit);
bool doWW2MacArthurSurvive(CvUnit* pMac, PlayerTypes eKiller);
void doWW2LeaderDisbanded(CvUnit* pUnit); // build 32: MacArthur or Yamamoto's flagship disbanded by a human player
void doWW2MacArthurManila(CvCity* pCity, PlayerTypes eOldOwner);
bool isWW2MacArthurWLTK(const CvCity* pCity);
// build 32: MacArthur goes to Tokyo and governs occupied Japan; the AI's joins task forces
bool isWW2MacArthurInTokyo(const CvUnit* pUnit);
bool isWW2MacArthurTokyoHolder(const CvCity* pTokyo);
bool isWW2MacArthurOccupier(const CvUnit* pUnit);
void doWW2MacArthurTokyo();
void doWW2MacArthurMoveTo(CvUnit* pMac, CvCity* pCity);
// build 30: the Doolittle raid, see CvGameCoreUtils.cpp
bool getWW2DefinePlot(const char* szDefine, int& iX, int& iY);
UnitTypes getWW2DoolittleType();
bool isWW2DoolittleBomber(const CvUnit* pUnit);
bool isWW2DoolittleTarget(const CvPlot* pPlot);
bool isWW2DoolittleWindow();
CvPlot* getWW2DoolittleLaunchPlot();
bool isWW2DoolittleWLTK(const CvCity* pCity);
int getWW2DoolittleChinaAnger(const CvCity* pCity);
void doWW2DoolittleStrike(CvUnit* pBomber, CvPlot* pPlot);
void logWW2DoolittleRun(CvUnit* pBomber, CvPlot* pPlot);	// build 31
void doWW2DoolittleIntercepted(CvUnit* pBomber, CvPlot* pPlot);	// build 31
void logWW2MacArthur(const CvString& szLine);

bool isReligionTech(TechTypes eTech);														// Exposed to Python

bool isTechRequiredForUnit(TechTypes eTech, UnitTypes eUnit, CivilizationTypes eCivilization = NO_CIVILIZATION);							// Exposed to Python
TechTypes getWW2UnitPrereqTech(UnitTypes eUnit, CivilizationTypes eCivilization);	// build 36: Mao's early Chinese Infantry '45. Exposed to Python
bool isTechRequiredForBuilding(TechTypes eTech, BuildingTypes eBuilding);	// Exposed to Python
bool isTechRequiredForProject(TechTypes eTech, ProjectTypes eProject);		// Exposed to Python

bool isWorldUnitClass(UnitClassTypes eUnitClass);											// Exposed to Python
bool isTeamUnitClass(UnitClassTypes eUnitClass);											// Exposed to Python
bool isNationalUnitClass(UnitClassTypes eUnitClass);									// Exposed to Python
bool isLimitedUnitClass(UnitClassTypes eUnitClass);										// Exposed to Python

bool isWorldWonderClass(BuildingClassTypes eBuildingClass);						// Exposed to Python
bool isTeamWonderClass(BuildingClassTypes eBuildingClass);						// Exposed to Python
bool isNationalWonderClass(BuildingClassTypes eBuildingClass);				// Exposed to Python
bool isLimitedWonderClass(BuildingClassTypes eBuildingClass);					// Exposed to Python
int limitedWonderClassLimit(BuildingClassTypes eBuildingClass);

bool isWorldProject(ProjectTypes eProject);														// Exposed to Python
bool isTeamProject(ProjectTypes eProject);														// Exposed to Python
bool isLimitedProject(ProjectTypes eProject);													// Exposed to Python

__int64 getBinomialCoefficient(int iN, int iK);
int getCombatOdds(CvUnit* pAttacker, CvUnit* pDefender);							// Exposed to Python

int getEspionageModifier(TeamTypes eOurTeam, TeamTypes eTargetTeam);							// Exposed to Python

DllExport void setTradeItem(TradeData* pItem, TradeableItems eItemType = TRADE_ITEM_NONE, int iData = 0);

bool isPlotEventTrigger(EventTriggerTypes eTrigger);

TechTypes getDiscoveryTech(UnitTypes eUnit, PlayerTypes ePlayer);

void setListHelp(wchar* szBuffer, const wchar* szStart, const wchar* szItem, const wchar* szSeparator, bool bFirst);
void setListHelp(CvWString& szBuffer, const wchar* szStart, const wchar* szItem, const wchar* szSeparator, bool bFirst);
void setListHelp(CvWStringBuffer& szBuffer, const wchar* szStart, const wchar* szItem, const wchar* szSeparator, bool bFirst);

// PlotUnitFunc's...
bool PUF_isGroupHead( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isPlayer( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isTeam( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isCombatTeam(const CvUnit* pUnit, int iData1, int iData2);
bool PUF_isOtherPlayer( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isOtherTeam( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isEnemy( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isVisible( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isVisibleDebug( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_canSiege( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isPotentialEnemy( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_canDeclareWar( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_canDefend( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_cannotDefend( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_canDefendGroupHead( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_canDefendEnemy( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_canDefendPotentialEnemy( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_canAirAttack( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_canAirDefend( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isFighting( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isAnimal( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isMilitaryHappiness( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isInvestigate( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isCounterSpy( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isSpy( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isUnitType( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isDomainType( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isUnitAIType( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isCityAIType( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isNotCityAIType( const CvUnit* pUnit, int iData1, int iData2 = -1);
bool PUF_isSelected( const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_makeInfoBarDirty(CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isNoMission(const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);
bool PUF_isFiniteRange(const CvUnit* pUnit, int iData1 = -1, int iData2 = -1);

// FAStarFunc...
int potentialIrrigation(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int checkFreshWater(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int changeIrrigated(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int pathDestValid(int iToX, int iToY, const void* pointer, FAStar* finder);
int pathHeuristic(int iFromX, int iFromY, int iToX, int iToY);
int pathCost(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int pathValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int pathAdd(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int stepDestValid(int iToX, int iToY, const void* pointer, FAStar* finder);
int stepHeuristic(int iFromX, int iFromY, int iToX, int iToY);
int stepValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int stepCost(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int stepAdd(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
bool isWW2JungleTamed(TeamTypes eTeam); // CvPlot.cpp: Future Tech, no more malaria
extern bool g_bWW2JungleRoadCounts; // build 36, see routeValid
int routeValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int borderValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int areaValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int joinArea(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int plotGroupValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);
int countPlotGroup(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder);

int baseYieldToSymbol(int iNumYieldTypes, int iYieldStack);

bool isPickableName(const TCHAR* szName);

DllExport int* shuffle(int iNum, CvRandom& rand);
void shuffleArray(int* piShuffle, int iNum, CvRandom& rand);

int getTurnMonthForGame(int iGameTurn, int iStartYear, CalendarTypes eCalendar, GameSpeedTypes eSpeed);
int getTurnYearForGame(int iGameTurn, int iStartYear, CalendarTypes eCalendar, GameSpeedTypes eSpeed);

void getDirectionTypeString(CvWString& szString, DirectionTypes eDirectionType);
void getCardinalDirectionTypeString(CvWString& szString, CardinalDirectionTypes eDirectionType);
void getActivityTypeString(CvWString& szString, ActivityTypes eActivityType);
void getMissionTypeString(CvWString& szString, MissionTypes eMissionType);
void getMissionAIString(CvWString& szString, MissionAITypes eMissionAI);
void getUnitAIString(CvWString& szString, UnitAITypes eUnitAI);

// WWII in the Pacific+ (Tigranes, build 13): the Radar Station improvement, or NO_IMPROVEMENT
ImprovementTypes getWW2RadarImprovement();
PromotionTypes getWW2MarchPromotion();
PromotionTypes getWW2BoxDefensePromotion();
CivilizationTypes getWW2EnglandCiv();
bool isWW2ClaimImprovement(ImprovementTypes eImprovement);
// WWII in the Pacific+ (Tigranes, build 36): Phosphate (still keyed BONUS_MARBLE), and what needs it besides buildings
BonusTypes getWW2PhosphateBonus();
bool isWW2PhosphateImprovement(ImprovementTypes eImprovement);
bool isWW2PhosphateCorporation(CorporationTypes eCorporation);
int getWW2AirBombDestroyChance(ImprovementTypes eImprovement);	// WW2 build 30
PlayerTypes getWW2ClaimHandover(const CvPlot* pPlot, PlayerTypes eHolder);	// WW2 build 17
void doWW2ClaimOwnerPass();	// WW2 build 17
void doWW2EnclosedClaims();	// WW2 build 36: empty Forts and Radar Stations enclosed by another nation go to it
void doWW2CityCaptureClaims(const CvPlot* pCityPlot, PlayerTypes eNewOwner, PlayerTypes eOldOwner);	// WW2 build 19
ImprovementTypes getWW2FortImprovement();
int getWW2RadarRange();
void recordWW2RadarContact(const CvUnit* pUnit, const CvPlot* pPlot);
void noteWW2RadarContact(PlayerTypes eRadarPlayer, int iPlotIndex, const CvUnit* pUnit);
void takeWW2RadarContacts(PlayerTypes eRadarPlayer, std::vector<int>& aiContacts, TeamTypes eSeenBy = NO_TEAM);
bool isWW2RadarBlind(const CvUnit* pUnit);
class FDataStreamBase;
void clearWW2RadarContacts();
void readWW2RadarContacts(FDataStreamBase* pStream);
void writeWW2RadarContacts(FDataStreamBase* pStream);
class CvPlayer;
void doWW2RadarSigns(const CvPlayer& kPlayer); // CvPlayer.cpp
void assignWW2RadarStartOwners();

// WWII in the Pacific+ (Tigranes, build 14): Aerial Mining (see CvGameCoreUtils.cpp)
#define WW2_MAX_MINES (5)
class FDataStreamBase;
FeatureTypes getWW2MineFeature(int iCount);
int getWW2MineCount(const CvPlot* pPlot);
TeamTypes getWW2MineTeam(const CvPlot* pPlot);
bool isWW2MinedAgainst(const CvPlot* pPlot, TeamTypes eTeam);
bool isWW2KnownMinedAgainst(const CvPlot* pPlot, TeamTypes eTeam); // build 30: an enemy minefield the team can see
class CvSelectionGroup;
int getWW2MinePathCost(const CvSelectionGroup* pGroup, const CvPlot* pToPlot); // build 30: extra path cost of entering it
void setWW2Mines(CvPlot* pPlot, int iCount, TeamTypes eTeam);
bool isWW2MineSweeper(UnitTypes eUnit);
TechTypes getWW2AerialMiningTech();
bool isWW2NavalMineLayer(UnitTypes eUnit); // build 30
int getWW2MinesPerMission(UnitTypes eUnit);
class CvUnit;
bool isWW2Raider(const CvUnit* pUnit); // build 30: a Hilfskreuzer or any Submarine I or II (not the I-400)
void logWW2Raider(const CvUnit* pUnit, const char* szWhat); // build 30: one line in Logs/WW2_Raiders.log
void logWW2Spy(const CvUnit* pSpy, const char* szWhat); // build 32: CvWW2Spies.cpp, Logs/WW2_Spies.log
void logWW2SpyCount(PlayerTypes ePlayer);
int ww2NeededSpies(const CvCity* pCity, int iCitiesInArea);
bool ww2ShareEnemy(TeamTypes eTeam, TeamTypes eOther);
void noteWW2MineStrike(const CvUnit* pUnit);
void applyWW2MineStrikes();
CvString getWW2MineLogHead(const char* szAction, const CvUnit* pUnit, const CvPlot* pPlot); // build 30: WW2_Mines.log
void logWW2Mines(const CvString& szHead, const CvString& szDetail);
CvString getWW2MineLogTeam(TeamTypes eTeam);
void clearWW2Mines();
void readWW2Mines(FDataStreamBase* pStream);
void writeWW2Mines(FDataStreamBase* pStream);

#endif
