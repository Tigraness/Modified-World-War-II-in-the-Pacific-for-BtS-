#include "CvGameCoreDLL.h"
#include "CvGameCoreUtils.h"
#include <algorithm>
#include <set>
#include <map>
#include "FVariableSystem.h"
#include "CvUnit.h"
#include "CvGameAI.h"
#include "CvPlayerAI.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvRandom.h"
#include "FAStarNode.h"
#include "CvCity.h"
#include "CvTeamAI.h"
#include "CvInfos.h"
#include "CvGlobals.h"
#include "FProfiler.h"
#include "CvPopupInfo.h" // build 30: MacArthur lost-at-sea popup
#include "CvWW2Plague.h" // build 30: the Doolittle reprisal

#include "CvDLLInterfaceIFaceBase.h"
#include "CvDLLEntityIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CyArgsList.h"


#define PATH_MOVEMENT_WEIGHT									(1000)
#define PATH_RIVER_WEIGHT											(100)
#define PATH_CITY_WEIGHT											(100)
#define PATH_DEFENSE_WEIGHT										(10)
#define PATH_TERRITORY_WEIGHT									(3)
#define PATH_STEP_WEIGHT											(2)
#define PATH_STRAIGHT_WEIGHT									(1)

#define PATH_DAMAGE_WEIGHT										(500)
CvPlot* plotCity(int iX, int iY, int iIndex)
{
	return GC.getMapINLINE().plotINLINE((iX + GC.getCityPlotX()[iIndex]), (iY + GC.getCityPlotY()[iIndex]));
}

int plotCityXY(int iDX, int iDY)
{
	if ((abs(iDX) > CITY_PLOTS_RADIUS) || (abs(iDY) > CITY_PLOTS_RADIUS))
	{
		return -1;
	}
	else
	{
		return GC.getXYCityPlot((iDX + CITY_PLOTS_RADIUS), (iDY + CITY_PLOTS_RADIUS));
	}
}

int plotCityXY(const CvCity* pCity, const CvPlot* pPlot)
{
	return plotCityXY(dxWrap(pPlot->getX_INLINE() - pCity->getX_INLINE()), dyWrap(pPlot->getY_INLINE() - pCity->getY_INLINE()));
}

CardinalDirectionTypes getOppositeCardinalDirection(CardinalDirectionTypes eDir)
{
	return (CardinalDirectionTypes)((eDir + 2) % NUM_CARDINALDIRECTION_TYPES);
}

DirectionTypes cardinalDirectionToDirection(CardinalDirectionTypes eCard)
{
	switch (eCard)
	{
	case CARDINALDIRECTION_NORTH:
		return DIRECTION_NORTH;
	case CARDINALDIRECTION_EAST:
		return DIRECTION_EAST;
	case CARDINALDIRECTION_SOUTH:
		return DIRECTION_SOUTH;
	case CARDINALDIRECTION_WEST:
		return DIRECTION_WEST;
	}
	return NO_DIRECTION;
}

bool isCardinalDirection(DirectionTypes eDirection)
{
	switch( eDirection )
	{
	case DIRECTION_EAST:
	case DIRECTION_NORTH:
	case DIRECTION_SOUTH:
	case DIRECTION_WEST:
		return true;
	}
	return false;
}

DirectionTypes estimateDirection(int iDX, int iDY)
{
	const int displacementSize = 8;
	static float sqrt2 = 1 / sqrt(2.0f);
	//													N			NE			E			SE				S			SW				W			NW
	static float displacements[displacementSize][2] = {{0, 1}, {sqrt2, sqrt2}, {1, 0}, {sqrt2, -sqrt2}, {0, -1}, {-sqrt2, -sqrt2}, {-1, 0}, {-sqrt2, sqrt2}};
	float maximum = 0;
	int maximumIndex = -1;
	for(int i=0;i<displacementSize;i++)
	{
		float dotProduct = iDX * displacements[i][0] + iDY * displacements[i][1];
		if(dotProduct > maximum)
		{
			maximum = dotProduct;
			maximumIndex = i;
		}
	}

	return (DirectionTypes) maximumIndex;
}

DirectionTypes estimateDirection(const CvPlot* pFromPlot, const CvPlot* pToPlot)
{
	return estimateDirection(dxWrap(pToPlot->getX_INLINE() - pFromPlot->getX_INLINE()), dyWrap(pToPlot->getY_INLINE() - pFromPlot->getY_INLINE()));
}


float directionAngle( DirectionTypes eDirection )
{
	switch( eDirection )
	{
	case DIRECTION_NORTHEAST:	return fM_PI * 0.25f;
	case DIRECTION_EAST:			return fM_PI * 0.5f;
	case DIRECTION_SOUTHEAST:	return fM_PI * 0.75f;
	case DIRECTION_SOUTH:			return fM_PI * 1.0f;
	case DIRECTION_SOUTHWEST:	return fM_PI * 1.25f;
	case DIRECTION_WEST:			return fM_PI * 1.5f;
	case DIRECTION_NORTHWEST:	return fM_PI * 1.75f;
	default:
	case DIRECTION_NORTH:			return 0.0f;
	}
}

bool atWar(TeamTypes eTeamA, TeamTypes eTeamB)
{
	if ((eTeamA == NO_TEAM) || (eTeamB == NO_TEAM))
	{
		return false;
	}

	FAssert(GET_TEAM(eTeamA).isAtWar(eTeamB) == GET_TEAM(eTeamB).isAtWar(eTeamA));
	FAssert((eTeamA != eTeamB) || !(GET_TEAM(eTeamA).isAtWar(eTeamB)));

	return GET_TEAM(eTeamA).isAtWar(eTeamB);
}

bool isPotentialEnemy(TeamTypes eOurTeam, TeamTypes eTheirTeam)
{
	FAssert(eOurTeam != NO_TEAM);

	if (eTheirTeam == NO_TEAM)
	{
		return false;
	}

	return (atWar(eOurTeam, eTheirTeam) || GET_TEAM(eOurTeam).AI_isSneakAttackReady(eTheirTeam));
}

CvCity* getCity(IDInfo city)
{
	if ((city.eOwner >= 0) && city.eOwner < MAX_PLAYERS)
	{
		return (GET_PLAYER((PlayerTypes)city.eOwner).getCity(city.iID));
	}

	return NULL;
}

CvUnit* getUnit(IDInfo unit)
{
	if ((unit.eOwner >= 0) && unit.eOwner < MAX_PLAYERS)
	{
		return (GET_PLAYER((PlayerTypes)unit.eOwner).getUnit(unit.iID));
	}

	return NULL;
}

bool isBeforeUnitCycle(const CvUnit* pFirstUnit, const CvUnit* pSecondUnit)
{
	FAssert(pFirstUnit != NULL);
	FAssert(pSecondUnit != NULL);
	FAssert(pFirstUnit != pSecondUnit);

	if (pFirstUnit->getOwnerINLINE() != pSecondUnit->getOwnerINLINE())
	{
		return (pFirstUnit->getOwnerINLINE() < pSecondUnit->getOwnerINLINE());
	}

	if (pFirstUnit->getDomainType() != pSecondUnit->getDomainType())
	{
		return (pFirstUnit->getDomainType() < pSecondUnit->getDomainType());
	}

	if (pFirstUnit->baseCombatStr() != pSecondUnit->baseCombatStr())
	{
		return (pFirstUnit->baseCombatStr() > pSecondUnit->baseCombatStr());
	}

	if (pFirstUnit->getUnitType() != pSecondUnit->getUnitType())
	{
		return (pFirstUnit->getUnitType() > pSecondUnit->getUnitType());
	}

	if (pFirstUnit->getLevel() != pSecondUnit->getLevel())
	{
		return (pFirstUnit->getLevel() > pSecondUnit->getLevel());
	}

	if (pFirstUnit->getExperience() != pSecondUnit->getExperience())
	{
		return (pFirstUnit->getExperience() > pSecondUnit->getExperience());
	}

	return (pFirstUnit->getID() < pSecondUnit->getID());
}

// WWII in the Pacific+ (Tigranes): national red promotions are only valid for the unit types of their nation, so the
// Civilopedia and the promotion lists show them only where they can really be earned. A unit type belongs to a nation
// when it is that civilization's unit for its class (unique or default unit).
static bool isWW2NationUnit(UnitTypes eUnit, const char* szCiv)
{
	CivilizationTypes eCiv = (CivilizationTypes)GC.getInfoTypeForString(szCiv);
	if (eCiv == NO_CIVILIZATION)
	{
		return false;
	}
	return (GC.getCivilizationInfo(eCiv).getCivilizationUnits(GC.getUnitInfo(eUnit).getUnitClassType()) == eUnit);
}

static bool isWW2UnitClass(UnitTypes eUnit, const char* szClass)
{
	return (GC.getUnitInfo(eUnit).getUnitClassType() == (UnitClassTypes)GC.getInfoTypeForString(szClass));
}

bool isWW2NationalPromotionValid(PromotionTypes ePromotion, UnitTypes eUnit)
{
	const CvPromotionInfo& kPromotion = GC.getPromotionInfo(ePromotion);
	CvString szType = kPromotion.getType();
	if (szType == "PROMOTION_BIOHAZARD")
	{
		// Japanese level bombers (planes that can fly Strategic Airbomb)
		return (isWW2NationUnit(eUnit, "CIVILIZATION_JAPAN") && GC.getUnitInfo(eUnit).getDCMAirBomb3());
	}
	if (szType == "PROMOTION_FIREBOMBING")
	{
		// American Heavy Bomber class: the B-29 Superfortress
		return (isWW2NationUnit(eUnit, "CIVILIZATION_AMERICA") && isWW2UnitClass(eUnit, "UNITCLASS_HEAVY_BOMBER"));
	}
	if (szType == "PROMOTION_KAMIKAZE")
	{
		// Banzai: Japanese planes and Japanese infantry ('41, '43, '45), not artillery or other Gun units
		if (!isWW2NationUnit(eUnit, "CIVILIZATION_JAPAN"))
		{
			return false;
		}
		return (GC.getUnitInfo(eUnit).getDomainType() == DOMAIN_AIR ||
			isWW2UnitClass(eUnit, "UNITCLASS_INFANTRY") || isWW2UnitClass(eUnit, "UNITCLASS_INFANTRY_2") || isWW2UnitClass(eUnit, "UNITCLASS_INFANTRY_3"));
	}
	return true;
}

bool isPromotionValid(PromotionTypes ePromotion, UnitTypes eUnit, bool bLeader)
{
	CvUnitInfo& kUnit = GC.getUnitInfo(eUnit);
	CvPromotionInfo& kPromotion = GC.getPromotionInfo(ePromotion);

	if (kUnit.getFreePromotions(ePromotion))
	{
		return true;
	}

	if (kUnit.getUnitCombatType() == NO_UNITCOMBAT)
	{
		return false;
	}

	if (!bLeader && kPromotion.isLeader())
	{
		return false;
	}

	if (!(kPromotion.getUnitCombat(kUnit.getUnitCombatType())))
	{
		return false;
	}

	if (!isWW2NationalPromotionValid(ePromotion, eUnit))
	{
		return false;
	}

	if (kUnit.isOnlyDefensive())
	{
		if ((kPromotion.getCityAttackPercent() != 0) ||
			  (kPromotion.getWithdrawalChange() != 0) ||
			  (kPromotion.getCollateralDamageChange() != 0) ||
			  (kPromotion.isBlitz()) ||
			  (kPromotion.isAmphib()) ||
			  (kPromotion.isRiver()) ||
			  (kPromotion.getHillsAttackPercent() != 0))
		{
			return false;
		}
	}

	if (kUnit.isIgnoreTerrainCost())
	{
		if (kPromotion.getMoveDiscountChange() != 0)
		{
			return false;
		}
	}

	if (kUnit.getMoves() == 1)
	{
		if (kPromotion.isBlitz())
		{
			return false;
		}
	}

	if ((kUnit.getCollateralDamage() == 0) || (kUnit.getCollateralDamageLimit() == 0) || (kUnit.getCollateralDamageMaxUnits() == 0))
	{
		if (kPromotion.getCollateralDamageChange() != 0)
		{
			return false;
		}
	}

	if (kUnit.getInterceptionProbability() == 0)
	{
		if (kPromotion.getInterceptChange() != 0)
		{
			return false;
		}
	}

	if (NO_PROMOTION != kPromotion.getPrereqPromotion())
	{
		if (!isPromotionValid((PromotionTypes)kPromotion.getPrereqPromotion(), eUnit, bLeader))
		{
			return false;
		}
	}

	PromotionTypes ePrereq1 = (PromotionTypes)kPromotion.getPrereqOrPromotion1();
	PromotionTypes ePrereq2 = (PromotionTypes)kPromotion.getPrereqOrPromotion2();
	if (NO_PROMOTION != ePrereq1 || NO_PROMOTION != ePrereq2)
	{
		bool bValid = false;
		if (!bValid)
		{
			if (NO_PROMOTION != ePrereq1 && isPromotionValid(ePrereq1, eUnit, bLeader))
			{
				bValid = true;
			}
		}

		if (!bValid)
		{
			if (NO_PROMOTION != ePrereq2 && isPromotionValid(ePrereq2, eUnit, bLeader))
			{
				bValid = true;
			}
		}

		if (!bValid)
		{
			return false;
		}
	}

	return true;
}

int getPopulationAsset(int iPopulation)
{
	return (iPopulation * 2);
}

int getLandPlotsAsset(int iLandPlots)
{
	return iLandPlots;
}

int getPopulationPower(int iPopulation)
{
	return (iPopulation / 2);
}

int getPopulationScore(int iPopulation)
{
	return iPopulation;
}

int getLandPlotsScore(int iLandPlots)
{
	return iLandPlots;
}

int getTechScore(TechTypes eTech)
{
	return (GC.getTechInfo(eTech).getEra() + 1);
}

int getWonderScore(BuildingClassTypes eWonderClass)
{
	if (isLimitedWonderClass(eWonderClass))
	{
		return 5;
	}
	else
	{
		return 0;
	}
}

ImprovementTypes finalImprovementUpgrade(ImprovementTypes eImprovement, int iCount)
{
	FAssertMsg(eImprovement != NO_IMPROVEMENT, "Improvement is not assigned a valid value");

	if (iCount > GC.getNumImprovementInfos())
	{
		return NO_IMPROVEMENT;
	}

	if (GC.getImprovementInfo(eImprovement).getImprovementUpgrade() != NO_IMPROVEMENT)
	{
		return finalImprovementUpgrade(((ImprovementTypes)(GC.getImprovementInfo(eImprovement).getImprovementUpgrade())), (iCount + 1));
	}
	else
	{
		return eImprovement;
	}
}

int getWorldSizeMaxConscript(CivicTypes eCivic)
{
	int iMaxConscript;

	iMaxConscript = GC.getCivicInfo(eCivic).getMaxConscript();

	// WWII in the Pacific+ (build 30): the mod has one map, and the stock Huge world size (iMaxConscriptModifier 75)
	// turned Drafted Army's 4 drafts a turn into 7. The civic's own number now counts as it is.

	return iMaxConscript;
}

// WWII in the Pacific+ (build 30): extra drafts a turn for a team with TECH_WW2_TOTAL_MOBILIZATION
// (WW2_DRAFT_TECH_BONUS, 2); only counted while a civic allows drafting (CvPlayer::getMaxConscript).
int getWW2DraftTechBonus(TeamTypes eTeam)
{
	static int iTech = -2;
	static int iBonus = 0;
	if (iTech == -2)
	{
		iTech = GC.getInfoTypeForString("TECH_WW2_TOTAL_MOBILIZATION", true);
		iBonus = std::max(0, GC.getDefineINT("WW2_DRAFT_TECH_BONUS"));
	}
	if (iTech < 0 || eTeam == NO_TEAM || !GET_TEAM(eTeam).isHasTech((TechTypes)iTech))
	{
		return 0;
	}
	return iBonus;
}

// WWII in the Pacific+ (Tigranes, build 34; Tigran, 27 Dec 2026: "Enable one additional draft ability with Devine Wind
// (conscription of youth)"): extra drafts a turn for Japan (the civilization) once its team has TECH_DIVINE_WIND
// (WW2_DRAFT_DIVINE_WIND_BONUS, 1). Like Total Mobilization's, only counted while a civic allows drafting
// (CvPlayer::getMaxConscript), and each draft makes citizens unhappy as usual. No save change: worked out each time.
// Cost: two cached lookups and a tech check.
int getWW2DivineWindDraftBonus(PlayerTypes ePlayer)
{
	static int iTech = -2;
	static int iJapan = -2;
	static int iBonus = 0;
	if (iTech == -2)
	{
		iTech = GC.getInfoTypeForString("TECH_DIVINE_WIND", true);
		iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
		iBonus = std::max(0, GC.getDefineINT("WW2_DRAFT_DIVINE_WIND_BONUS"));
	}
	if (iTech < 0 || iJapan < 0 || ePlayer == NO_PLAYER || GET_PLAYER(ePlayer).getCivilizationType() != (CivilizationTypes)iJapan
		|| !GET_TEAM(GET_PLAYER(ePlayer).getTeam()).isHasTech((TechTypes)iTech))
	{
		return 0;
	}
	return iBonus;
}

// WWII in the Pacific+ (build 30): the Paranoid trait (the stock TRAIT_CREATIVE, reshaped; Stalin). Tigran, 20 Dec:
// "no resistance upon capturing a city and other civilizations value their techs 50% cheaper on base value for trade
// and espionage purposes". Keyed on the trait, so any leader with it gets these. Cost: a lookup in the leader's info.
bool isWW2ParanoidPlayer(PlayerTypes ePlayer)
{
	static int iTrait = -2;
	if (iTrait == -2)
	{
		iTrait = GC.getInfoTypeForString("TRAIT_CREATIVE", true);
	}
	if (iTrait < 0 || ePlayer == NO_PLAYER)
	{
		return false;
	}
	return GET_PLAYER(ePlayer).hasTrait((TraitTypes)iTrait);
}


// WWII in the Pacific+ (Tigranes, build 36): "make each copy of Rice add 1 health for Imperialistic trait". The health one copy of
// eBonus gives to every city of ePlayer connected to it, beside the ordinary health of the first copy; 0 for every other resource
// and every other leader. Nothing is stored: CvCity::goodHealth counts the copies each time, so saves and new leaders are right
int getWW2RiceHealthPerCopy(PlayerTypes ePlayer, BonusTypes eBonus)
{
	static int iRice = -2;
	static int iTrait = -2;
	if (iRice == -2)
	{
		iRice = GC.getInfoTypeForString("BONUS_RICE", true);
		iTrait = GC.getInfoTypeForString("TRAIT_IMPERIALIST", true);
	}
	if (iRice < 0 || iTrait < 0 || (int)eBonus != iRice || ePlayer == NO_PLAYER || !GET_PLAYER(ePlayer).hasTrait((TraitTypes)iTrait))
	{
		return 0;
	}
	return std::max(0, GC.getDefineINT("WW2_IMPERIALIST_RICE_HEALTH"));
}


// The health this city has from copies of Rice under an Imperialistic leader
int getWW2RiceHealth(const CvCity* pCity)
{
	static int iRice = -2;
	if (iRice == -2)
	{
		iRice = GC.getInfoTypeForString("BONUS_RICE", true);
	}
	if (iRice < 0)
	{
		return 0;
	}
	const int iPerCopy = getWW2RiceHealthPerCopy(pCity->getOwnerINLINE(), (BonusTypes)iRice);
	return (iPerCopy > 0) ? iPerCopy * pCity->getNumBonuses((BonusTypes)iRice) : 0;
}

// WWII in the Pacific+ (build 36; Tigran, 29 Dec 2026: "rework interventionalist civic ... Make it 50% more loot instead and
// something else"): a player running Interventionism (CIVIC_ORGANIZED_RELIGION) takes more gold from pillaging and captured
// cities, and gets one free building when a city it conquered stops resisting (CvCity::doWW2ResistanceOver). The percent is a
// setting in GlobalDefinesAlt.xml. The current civic is read when it happens, so this works in old saves too. Cost: only when a tile is pillaged or a city falls.
bool isWW2InterventionCivic(CivicTypes eCivic)
{
	static int iCivic = -2;
	if (iCivic == -2)
	{
		iCivic = GC.getInfoTypeForString("CIVIC_ORGANIZED_RELIGION", true);
	}
	return (iCivic >= 0 && eCivic == (CivicTypes)iCivic);
}

// WWII in the Pacific+ (Tigranes, build 36; Tigran, 30 Dec 2026: "Under Communism anger from drafting is halved both for the
// duration and number of angry faces from the base"): percent of the normal draft anger for this player, 100 = normal. Used
// by CvCity::flatConscriptAngerLength (turns) and CvCity::conscriptPopAnger (faces). Setting: WW2_COMMUNISM_DRAFT_ANGER_PERCENT.
// Read from the current civic each time, so nothing is saved and it works in old saves. Cost: one look at a few civics.
bool isWW2CommunismCivic(CivicTypes eCivic)
{
	static int iCivic = -2;
	if (iCivic == -2)
	{
		iCivic = GC.getInfoTypeForString("CIVIC_TRIBALISM", true);
	}
	return (iCivic >= 0 && eCivic == (CivicTypes)iCivic);
}

int getWW2DraftAngerPercent(PlayerTypes ePlayer)
{
	int iPercent = GC.getDefineINT("WW2_COMMUNISM_DRAFT_ANGER_PERCENT");
	if (ePlayer == NO_PLAYER || iPercent <= 0)
	{
		return 100;
	}
	for (int iI = 0; iI < GC.getNumCivicOptionInfos(); iI++)
	{
		if (isWW2CommunismCivic(GET_PLAYER(ePlayer).getCivics((CivicOptionTypes)iI)))
		{
			return iPercent;
		}
	}
	return 100;
}

bool isWW2InterventionistPlayer(PlayerTypes ePlayer)
{
	if (ePlayer == NO_PLAYER)
	{
		return false;
	}
	for (int iI = 0; iI < GC.getNumCivicOptionInfos(); iI++)
	{
		if (isWW2InterventionCivic(GET_PLAYER(ePlayer).getCivics((CivicOptionTypes)iI)))
		{
			return true;
		}
	}
	return false;
}

int getWW2InterventionLoot(PlayerTypes ePlayer, int iGold)
{
	if (iGold <= 0 || !isWW2InterventionistPlayer(ePlayer))
	{
		return iGold;
	}
	return iGold + (iGold * GC.getDefineINT("WW2_INTERVENTION_LOOT_PERCENT")) / 100;
}

// WWII in the Pacific+ (build 30; Tigran, 21 Dec: "change -25% of each yield to -25% commerce. BTS defines commerce with
// coin symbol and sliders direct those to actual gold beakers, espionage etc"): the Paranoid player's cities get
// WW2_PARANOID_COMMERCE_YIELD_PERCENT on their commerce yield, before the sliders. Used by CvCity::getBaseYieldRateModifier
// and the city's commerce help. Cost: a trait lookup; the define is read once.
int getWW2ParanoidYieldModifier(PlayerTypes ePlayer, YieldTypes eYield)
{
	if (eYield != YIELD_COMMERCE || !isWW2ParanoidPlayer(ePlayer))
	{
		return 0;
	}
	static int iPercent = -1000;
	if (iPercent == -1000)
	{
		iPercent = GC.getDefineINT("WW2_PARANOID_COMMERCE_YIELD_PERCENT");
	}
	return iPercent;
}

// WWII in the Pacific+ (build 30; Tigran, 21 Dec: "Both Japan and USSR must be locked as respective worst enemies for the
// entire game. Japanese hated communists more than west even"): the team of the living Japanese player and the team of
// the living Soviet player (CIVILIZATION_RUSSIA) are each other's worst enemy all game, and the AI side never trades with
// the other. getWW2LifelongEnemy gives the other team of the pair, or NO_TEAM. Cost: a pass over the 18 player slots.
static bool ww2TeamHasLivingCiv(TeamTypes eTeam, int iCiv)
{
	if (iCiv < 0 || eTeam == NO_TEAM)
	{
		return false;
	}
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kPlayer.isAlive() && kPlayer.getTeam() == eTeam && kPlayer.getCivilizationType() == (CivilizationTypes)iCiv)
		{
			return true;
		}
	}
	return false;
}

TeamTypes getWW2LifelongEnemy(TeamTypes eTeam)
{
	static int iJapan = -2;
	static int iRussia = -2;
	if (iJapan == -2)
	{
		iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
		iRussia = GC.getInfoTypeForString("CIVILIZATION_RUSSIA", true);
	}
	if (eTeam == NO_TEAM || iJapan < 0 || iRussia < 0)
	{
		return NO_TEAM;
	}
	int iEnemyCiv = -1;
	if (ww2TeamHasLivingCiv(eTeam, iJapan))
	{
		iEnemyCiv = iRussia;
	}
	else if (ww2TeamHasLivingCiv(eTeam, iRussia))
	{
		iEnemyCiv = iJapan;
	}
	// build 36 (Tigran, 29 Dec 2026: "Adjust relations between MacArthur and the rest, including worst enemies"): the hatred
	// ends with the war; occupied Japan under MacArthur is nobody's lifelong enemy
	if (iEnemyCiv < 0 || isWW2JapanDefeated())
	{
		return NO_TEAM;
	}
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kPlayer.isAlive() && kPlayer.getTeam() != eTeam && kPlayer.getCivilizationType() == (CivilizationTypes)iEnemyCiv)
		{
			return kPlayer.getTeam();
		}
	}
	return NO_TEAM;
}

bool isWW2LifelongEnemies(TeamTypes eTeam1, TeamTypes eTeam2)
{
	return (eTeam1 != NO_TEAM && eTeam2 != NO_TEAM && eTeam1 != eTeam2 && getWW2LifelongEnemy(eTeam1) == eTeam2);
}

// True when a living player of the team has the Paranoid trait (a pass over the 18 player slots).
bool isWW2ParanoidTeam(TeamTypes eTeam)
{
	if (eTeam == NO_TEAM)
	{
		return false;
	}
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kPlayer.isAlive() && kPlayer.getTeam() == eTeam && isWW2ParanoidPlayer((PlayerTypes)iI))
		{
			return true;
		}
	}
	return false;
}

// WWII in the Pacific+ (build 30; Tigran, 20 Dec: "Log Stalin's trades"): Logs/WW2_Paranoid.log, one line per trade a
// Paranoid player (trait) makes, per offer it refuses, and per tech its spies steal or try to steal. Only written when
// such a player is involved, so the cost is the line itself. CLinkList<TradeData> lists are described item by item.
CvString ww2TradeListText(const CLinkList<TradeData>* pList, PlayerTypes eGiver)
{
	CvString szOut;
	if (pList == NULL || pList->getLength() == 0)
	{
		return CvString("nothing");
	}
	for (CLLNode<TradeData>* pNode = pList->head(); pNode != NULL; pNode = pList->next(pNode))
	{
		CvString szItem;
		const int iData = pNode->m_data.m_iData;
		switch (pNode->m_data.m_eItemType)
		{
		case TRADE_GOLD: szItem.Format("%d gold", iData); break;
		case TRADE_GOLD_PER_TURN: szItem.Format("%d gold per turn", iData); break;
		case TRADE_MAPS: szItem = "world map"; break;
		case TRADE_OPEN_BORDERS: szItem = "open borders"; break;
		case TRADE_DEFENSIVE_PACT: szItem = "defensive pact"; break;
		case TRADE_PEACE_TREATY: szItem = "peace treaty"; break;
		case TRADE_TECHNOLOGIES: szItem = (iData >= 0 && iData < GC.getNumTechInfos()) ? CvString(GC.getTechInfo((TechTypes)iData).getType()) : CvString("a tech"); break;
		case TRADE_RESOURCES: szItem = (iData >= 0 && iData < GC.getNumBonusInfos()) ? CvString(GC.getBonusInfo((BonusTypes)iData).getType()) : CvString("a resource"); break;
		case TRADE_CITIES:
		{
			// build 30 (WW2_Diplomacy.log): the city's name when the giver is known
			CvCity* pCity = (eGiver != NO_PLAYER) ? GET_PLAYER(eGiver).getCity(iData) : NULL;
			if (pCity != NULL)
			{
				CvWString szCity(pCity->getName());
				szItem.Format("city %S (%d,%d)", szCity.GetCString(), pCity->getX_INLINE(), pCity->getY_INLINE());
			}
			else
			{
				szItem.Format("city id %d", iData);
			}
			break;
		}
		case TRADE_VASSAL: szItem = "vassal agreement"; break;
		case TRADE_SURRENDER: szItem = "capitulation"; break;
		case TRADE_PERMANENT_ALLIANCE: szItem = "permanent alliance"; break;
		case TRADE_RELIGION: szItem = (iData >= 0 && iData < GC.getNumReligionInfos()) ? CvString(GC.getReligionInfo((ReligionTypes)iData).getType()) : CvString("a religion"); break;
		case TRADE_PEACE: szItem.Format("peace with team %d", iData); break;
		case TRADE_WAR: szItem.Format("war on team %d", iData); break;
		case TRADE_EMBARGO: szItem.Format("embargo on team %d", iData); break;
		case TRADE_CIVIC: szItem = (iData >= 0 && iData < GC.getNumCivicInfos()) ? CvString(GC.getCivicInfo((CivicTypes)iData).getType()) : CvString("a civic"); break;
		default: szItem.Format("item %d (%d)", (int)pNode->m_data.m_eItemType, iData); break;
		}
		if (!szOut.empty())
		{
			szOut += ", ";
		}
		szOut += szItem;
	}
	return szOut;
}

void logWW2ParanoidTrade(const char* szWhat, PlayerTypes eParanoid, PlayerTypes eOther, const CLinkList<TradeData>* pParanoidGives, const CLinkList<TradeData>* pParanoidGets, int iPricePercent)
{
	if (eParanoid == NO_PLAYER || eOther == NO_PLAYER)
	{
		return;
	}
	// Build 30 fix (game 3: "Russia (5) trades with Russia (2)"): getCivilizationShortDescription returns the init
	// core's one shared text buffer for scenario names, so two calls in one Format both read the last name. Each
	// name is copied into its own string first, as the capture log does.
	CvWString szParanoidName(GET_PLAYER(eParanoid).getCivilizationShortDescription());
	CvWString szOtherName(GET_PLAYER(eOther).getCivilizationShortDescription());
	CvString szLine;
	szLine.Format("turn %d: %S (%d) %s %S (%d)%s | gives: %s | gets: %s", GC.getGameINLINE().getGameTurn(),
		szParanoidName.GetCString(), (int)eParanoid, szWhat,
		szOtherName.GetCString(), (int)eOther, GET_PLAYER(eOther).isHuman() ? " [human]" : "",
		ww2TradeListText(pParanoidGives).GetCString(), ww2TradeListText(pParanoidGets).GetCString());
	if (iPricePercent > 100)
	{
		CvString szPrice;
		szPrice.Format(" | human price %d pct", iPricePercent); // no percent sign: logMsg formats the line again
		szLine += szPrice;
	}
	szLine += "\n";
	gDLL->logMsg("WW2_Paranoid.log", szLine);
}

// WWII in the Pacific+ (build 30; Tigran, 21 Dec 2026: "This time i would need full logs about Stalin's international
// dealings. Any trades, demands, attitude changes"). Logs/WW2_Diplomacy.log, written by logMsg only when logging is on
// in the ini. Every line: "turn T (date) [Stalin] WHAT ...", with [Stalin] only when the Paranoid player (Stalin) is a
// party. Logging only: nothing here changes the game. Deals, wars, peace, vassals and contacts are logged for every
// nation (they are rare); the attitude pass covers only Stalin (CvGame::ww2LogStalinAttitudes).
CvString ww2PlayerTag(PlayerTypes ePlayer)
{
	if (ePlayer <= NO_PLAYER || ePlayer >= MAX_PLAYERS)
	{
		return CvString("nobody");
	}
	CvWString szName(GET_PLAYER(ePlayer).getCivilizationShortDescription()); // own copy, see logWW2ParanoidTrade
	CvString szOut;
	szOut.Format("%S (%d)%s", szName.GetCString(), (int)ePlayer, GET_PLAYER(ePlayer).isHuman() ? " [human]" : "");
	return szOut;
}

// "team 1 (America (1), Commonwealth (2), Netherlands (4))", or the one nation when the team has one
CvString ww2TeamTag(TeamTypes eTeam)
{
	if (eTeam <= NO_TEAM || eTeam >= MAX_TEAMS)
	{
		return CvString("no team");
	}
	CvString szMembers;
	int iCount = 0;
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isEverAlive() && GET_PLAYER((PlayerTypes)iI).getTeam() == eTeam)
		{
			if (iCount > 0)
			{
				szMembers += ", ";
			}
			szMembers += ww2PlayerTag((PlayerTypes)iI);
			iCount++;
		}
	}
	CvString szOut;
	if (iCount == 1)
	{
		szOut.Format("team %d %s", (int)eTeam, szMembers.GetCString());
	}
	else
	{
		szOut.Format("team %d (%s)", (int)eTeam, szMembers.GetCString());
	}
	return szOut;
}

void logWW2Diplomacy(const CvString& szBody, bool bStalin)
{
	const int iTurn = GC.getGameINLINE().getGameTurn();
	CvString szLine;
	szLine.Format("turn %d (%s) %s%s\n", iTurn, GC.getGameINLINE().ww2DateText(iTurn).GetCString(), bStalin ? "[Stalin] " : "", szBody.GetCString());
	gDLL->logMsg("WW2_Diplomacy.log", szLine);
}

static const char* s_szWW2DiploCause = NULL;

const char* getWW2DiploCause()
{
	return (s_szWW2DiploCause != NULL) ? s_szWW2DiploCause : "AI or game rule";
}

CvWW2DiploCause::CvWW2DiploCause(const char* szCause, bool bOnlyIfNone)
{
	m_szOuter = s_szWW2DiploCause;
	if (!bOnlyIfNone || s_szWW2DiploCause == NULL)
	{
		s_szWW2DiploCause = szCause;
	}
}

CvWW2DiploCause::~CvWW2DiploCause()
{
	s_szWW2DiploCause = m_szOuter;
}

void logWW2ParanoidSpy(PlayerTypes eSpy, PlayerTypes eTarget, int iTech, int iCost, const char* szResult)
{
	CvWString szSpyName(GET_PLAYER(eSpy).getCivilizationShortDescription()); // own copies, see logWW2ParanoidTrade
	CvWString szTargetName((eTarget != NO_PLAYER) ? GET_PLAYER(eTarget).getCivilizationShortDescription() : L"nobody");
	CvString szLine;
	szLine.Format("turn %d: %S (%d) steal-tech mission against %S (%d): %s, cost %d, %s\n", GC.getGameINLINE().getGameTurn(),
		szSpyName.GetCString(), (int)eSpy,
		szTargetName.GetCString(), (int)eTarget,
		(iTech >= 0 && iTech < GC.getNumTechInfos()) ? GC.getTechInfo((TechTypes)iTech).getType() : "a tech", iCost, szResult);
	gDLL->logMsg("WW2_Paranoid.log", szLine);
}

/* WWII in the Pacific+ (Tigranes, build 30; Tigran, 20 Dec 2026: override, "Build it now"). Douglas MacArthur,      */
/* "American Caesar": one American civilian unit, UNIT_MACARTHUR, made in Manila at the start of a new game (Python).  */
/* - Training: an Allied (his team) city with him on its tile gets WW2_MACARTHUR_TRAINING (25) percent more           */
/*   production for military units.                                                                                  */
/* - Leap: a land unit of his team that attacks from his tile, from a ship or across a river, has no penalty for it   */
/*   while he has a move left; each such attack takes 1 move from him (CvUnit::resolveCombat). Units on his tile      */
/*   earn no Great General points (CvUnit::changeExperience).                                                          */
/* - Killed on land (CvUnit::kill): he is moved to Brisbane (WW2_MACARTHUR_HAVEN), or the American capital, or the   */
/*   nearest city of his team. Killed at sea (his ship sunk): he dies; America gets WW2_MACARTHUR_ANARCHY (3) turns  */
/*   of anarchy and WW2_MACARTHUR_UNHAPPY (1) unhappiness in every city for the rest of the game.                     */
/* - Manila (WW2_MACARTHUR_MANILA) retaken from the enemy by his team: once a game he is moved there, every American  */
/*   city has We Love the King for WW2_MACARTHUR_WLTK_TURNS (3) turns, and America gets the old Philippines reward    */
/*   choice (EVENTTRIGGER_RETURN_TO_PHILIPPINES_DONE). If he is dead, only the reward choice.                         */
/* - Tokyo (build 32, WW2_MACARTHUR_TOKYO): once an Ally holds it, not the Soviets, or Japan surrenders, he is moved   */
/*   there from wherever he is, once a game, with a popup: Supreme Commander in occupied Japan (doWW2MacArthurTokyo). */
/* Every event goes to Logs/WW2_MacArthur.log. Game script data tags keep the once-only facts across saves.           */
/* Cost: one cached unit lookup per check (a scan of all units at most once a turn while he is gone); no path search  */
/* except his own AI's one path a turn when he is out of a city. No loops: each step runs once per event.            */
UnitTypes getWW2MacArthurType()
{
	static int s_iType = -2;
	if (s_iType == -2)
	{
		s_iType = GC.getInfoTypeForString("UNIT_MACARTHUR", true);
	}
	return (UnitTypes)s_iType;
}

/* WWII in the Pacific+ (Tigranes, build 32): the early helicopters (Ka-1, R-5, Early Helicopter) are one unit class,   */
/* UNITCLASS_HELICOPTER, looked up once. An integer compare after that.                                               */
bool isWW2Helicopter(UnitTypes eUnit)
{
	static int s_iClass = -2;
	if (eUnit == NO_UNIT)
	{
		return false;
	}
	if (s_iClass == -2)
	{
		s_iClass = GC.getInfoTypeForString("UNITCLASS_HELICOPTER", true);
	}
	return (s_iClass >= 0 && GC.getUnitInfo(eUnit).getUnitClassType() == s_iClass);
}

/* WWII in the Pacific+ (Tigranes, build 36; Tigran, 30 Dec 2026: "Let's add land transport infantry just like          */
/* Helicopter has ... Not just Garrisons but everything else helicopter can, like spies or executives, but of course no */
/* tanks or divisions"): a land unit whose cargo in CIV4UnitInfos.xml is SPECIALUNIT_GARRISON, so the three helicopters */
/* and Nationalist China's Armored Truck. All follow the same rules for the one passenger. No unit is named here.       */
bool isWW2GarrisonCarrier(UnitTypes eUnit)
{
	static int s_iGarrison = -2;
	if (eUnit == NO_UNIT)
	{
		return false;
	}
	if (s_iGarrison == -2)
	{
		s_iGarrison = GC.getInfoTypeForString("SPECIALUNIT_GARRISON", true);
	}
	CvUnitInfo& kUnit = GC.getUnitInfo(eUnit);
	return (s_iGarrison >= 0 && kUnit.getSpecialCargo() == s_iGarrison && kUnit.getDomainType() == DOMAIN_LAND);
}

/* WWII in the Pacific+ (Tigranes, build 36; Tigran, 28 Dec 2026: "American Caesar unit must be like any civilian such  */
/* as spy or great general to load into submarine as well as transport and helicopter"): the XML gives a carrier one    */
/* kind of cargo only. An early helicopter's and the Armored Truck's is Garrisons; it takes the civilians that submarines take (Spy, Great      */
/* General, American Caesar) as well. The Ko-hyoteki is of that kind too; canLoadUnit keeps it off them.      */
bool isWW2SpecialCargoAllowed(UnitTypes eCarrier, SpecialUnitTypes eCargo)
{
	static int s_iPeople = -2;
	int iCarries = GC.getUnitInfo(eCarrier).getSpecialCargo();
	if (iCarries == NO_SPECIALUNIT || iCarries == (int)eCargo)
	{
		return true;
	}
	if (s_iPeople == -2)
	{
		s_iPeople = GC.getInfoTypeForString("SPECIALUNIT_PEOPLE", true);
	}
	return (s_iPeople >= 0 && (int)eCargo == s_iPeople && isWW2GarrisonCarrier(eCarrier));
}

/* WWII in the Pacific+ (Tigranes, build 32; Tigran, 23 Dec 2026): Admiral Yamamoto is the Great General aboard one     */
/* Japanese battleship: IJN Nagato, IJN Yamato from turn 26, IJN Musashi from turn 50. Python (WW2Yamamoto.py) puts him */
/* aboard, moves him and brings the penalty when she is sunk; the ship carries a leader unit type and the mark below in */
/* her script data. Here: her name line, disbanding her is his death, a gift or conversion keeps him, and the AI (CvWW2TaskForce.cpp,  */
/* CvSelectionGroupAI). Cost: two integer compares for any other unit; only a ship with a Great General reads the text.  */
bool isWW2YamamotoShip(const CvUnit* pUnit)
{
	return (pUnit != NULL && pUnit->getLeaderUnitType() != NO_UNIT && pUnit->getDomainType() == DOMAIN_SEA
		&& pUnit->getScriptData().find("<WW2_YAMAMOTO>") != std::string::npos);
}

static PlayerTypes s_eWW2MacOwner = NO_PLAYER;
static int s_iWW2MacID = -1;
static int s_iWW2MacScanTurn = -1;

void setWW2MacArthurSeen(const CvUnit* pUnit)
{
	if (pUnit != NULL && pUnit->getUnitType() == getWW2MacArthurType())
	{
		s_eWW2MacOwner = pUnit->getOwnerINLINE();
		s_iWW2MacID = pUnit->getID();
	}
}

CvUnit* getWW2MacArthur()
{
	UnitTypes eMac = getWW2MacArthurType();
	if (eMac == NO_UNIT)
	{
		return NULL;
	}
	if (s_eWW2MacOwner != NO_PLAYER && s_iWW2MacID >= 0)
	{
		CvUnit* pUnit = ::getUnit(IDInfo(s_eWW2MacOwner, s_iWW2MacID));
		if (pUnit != NULL && pUnit->getUnitType() == eMac && !pUnit->isDelayedDeath())
		{
			return pUnit;
		}
		s_eWW2MacOwner = NO_PLAYER;
		s_iWW2MacID = -1;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (s_iWW2MacScanTurn == iTurn)
	{
		return NULL;
	}
	s_iWW2MacScanTurn = iTurn;
	for (int iP = 0; iP < MAX_PLAYERS; iP++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iP);
		if (!kPlayer.isAlive())
		{
			continue;
		}
		int iLoop;
		for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
		{
			if (pLoopUnit->getUnitType() == eMac && !pLoopUnit->isDelayedDeath())
			{
				setWW2MacArthurSeen(pLoopUnit);
				return pLoopUnit;
			}
		}
	}
	return NULL;
}

PlayerTypes getWW2AmericaPlayer()
{
	static int s_iUS = -2;
	if (s_iUS == -2)
	{
		s_iUS = NO_PLAYER;
		int iAmerica = GC.getInfoTypeForString("CIVILIZATION_AMERICA", true);
		for (int iP = 0; iP < MAX_CIV_PLAYERS && iAmerica >= 0; iP++)
		{
			if (GET_PLAYER((PlayerTypes)iP).getCivilizationType() == iAmerica)
			{
				s_iUS = iP;
				break;
			}
		}
	}
	return (PlayerTypes)s_iUS;
}

void logWW2MacArthur(const CvString& szLine)
{
	CvString szOut;
	szOut.Format("turn %d: ", GC.getGameINLINE().getGameTurn());
	szOut += szLine;
	szOut += "\n";
	gDLL->logMsg("WW2_MacArthur.log", szOut);
}

bool getWW2DefinePlot(const char* szDefine, int& iX, int& iY)
{
	const char* szPlot = NULL;
	if (GC.getDefinesVarSystem()->GetValue(szDefine, szPlot) && szPlot != NULL && sscanf(szPlot, "%d,%d", &iX, &iY) == 2)
	{
		return GC.getMapINLINE().isPlot(iX, iY);
	}
	return false;
}

// the number after szTag ("<WW2_MAC_WLTK=") in the game script data, or -1
static int getWW2GameTagValue(const char* szTag)
{
	std::string szData = GC.getGameINLINE().getScriptData();
	std::string::size_type iPos = szData.find(szTag);
	if (iPos == std::string::npos)
	{
		return -1;
	}
	return atoi(szData.c_str() + iPos + strlen(szTag));
}

// build 37: the China whose civics are free this turn (<WW2_FREE_CIVICS=player>, set by WW2CivilWarWait.py when the person
// takes over a China), or -1
int getWW2FreeCivicsPlayer()
{
	return getWW2GameTagValue("<WW2_FREE_CIVICS=");
}

bool isWW2MacArthurOnPlot(const CvPlot* pPlot, TeamTypes eTeam)
{
	if (pPlot == NULL)
	{
		return false;
	}
	CvUnit* pMac = getWW2MacArthur();
	return (pMac != NULL && pMac->plot() == pPlot && pMac->getTeam() == eTeam);
}

CvUnit* getWW2MacArthurLeap(const CvUnit* pAttacker, const CvPlot* pAttackedPlot)
{
	if (pAttacker == NULL || pAttackedPlot == NULL || pAttacker->getDomainType() != DOMAIN_LAND)
	{
		return NULL;
	}
	CvPlot* pFrom = pAttacker->plot();
	bool bRiver = !pAttacker->isRiver() && pFrom->isRiverCrossing(directionXY(pFrom, pAttackedPlot));
	bool bAmphib = !pAttacker->isAmphib() && !pAttackedPlot->isWater() && pFrom->isWater();
	if (!bRiver && !bAmphib)
	{
		return NULL;
	}
	CvUnit* pMac = getWW2MacArthur();
	if (pMac == NULL || pMac == pAttacker || pMac->plot() != pFrom || pMac->getTeam() != pAttacker->getTeam() || pMac->movesLeft() <= 0)
	{
		return NULL;
	}
	return pMac;
}

int getWW2MacArthurTrainingBonus(const CvCity* pCity, UnitTypes eUnit)
{
	if (pCity == NULL || eUnit == NO_UNIT || !GC.getUnitInfo(eUnit).isMilitaryProduction())
	{
		return 0;
	}
	if (!isWW2MacArthurOnPlot(pCity->plot(), pCity->getTeam()))
	{
		return 0;
	}
	static int s_iBonus = -1;
	if (s_iBonus < 0)
	{
		s_iBonus = std::max(0, GC.getDefineINT("WW2_MACARTHUR_TRAINING"));
	}
	return s_iBonus;
}

// moves him to pCity's tile, off any ship, in a group of his own, with full health and no moves left
void doWW2MacArthurMoveTo(CvUnit* pMac, CvCity* pCity)
{
	if (pMac->getTransportUnit() != NULL)
	{
		pMac->setTransportUnit(NULL);
	}
	pMac->joinGroup(NULL, true);
	pMac->setDamage(0, NO_PLAYER, false);
	pMac->setXY(pCity->getX_INLINE(), pCity->getY_INLINE(), false, true, false);
	pMac->finishMoves();
}

static void ww2MacArthurTellAll(const CvWString& szText, const char* szSound, int iX, int iY, bool bPopup)
{
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iP);
		if (!kPlayer.isAlive())
		{
			continue;
		}
		gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iP, false, GC.getEVENT_MESSAGE_TIME(), szText, szSound, MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), iX, iY, true, true);
		if (bPopup && kPlayer.isHuman())
		{
			CvPopupInfo* pInfo = new CvPopupInfo(BUTTONPOPUP_TEXT);
			if (pInfo != NULL)
			{
				pInfo->setText(szText);
				kPlayer.addPopup(pInfo);
			}
		}
	}
}

// the city he goes to when killed on land: Brisbane if his team holds it, else his capital, else the nearest city of his
// own, else the nearest of his team; never the tile he is on (that city is falling)
static CvCity* ww2MacArthurHaven(const CvUnit* pMac)
{
	const CvPlot* pHere = pMac->plot();
	int iX, iY;
	if (getWW2DefinePlot("WW2_MACARTHUR_HAVEN", iX, iY))
	{
		CvCity* pBrisbane = GC.getMapINLINE().plotINLINE(iX, iY)->getPlotCity();
		if (pBrisbane != NULL && pBrisbane->plot() != pHere && pBrisbane->getTeam() == pMac->getTeam())
		{
			return pBrisbane;
		}
	}
	CvPlayer& kOwner = GET_PLAYER(pMac->getOwnerINLINE());
	CvCity* pCapital = kOwner.getCapitalCity();
	if (pCapital != NULL && pCapital->plot() != pHere)
	{
		return pCapital;
	}
	CvCity* pBest = NULL;
	int iBest = MAX_INT;
	for (int iPass = 0; iPass < 2 && pBest == NULL; iPass++)
	{
		for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
		{
			CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iP);
			if (!kPlayer.isAlive() || (iPass == 0 ? (iP != pMac->getOwnerINLINE()) : (kPlayer.getTeam() != pMac->getTeam())))
			{
				continue;
			}
			int iLoop;
			for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
			{
				int iDist = plotDistance(pHere->getX_INLINE(), pHere->getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE());
				if (pCity->plot() != pHere && iDist < iBest)
				{
					iBest = iDist;
					pBest = pCity;
				}
			}
		}
	}
	return pBest;
}

static void ww2MacArthurLost(CvUnit* pMac, PlayerTypes eKiller, bool bDisbanded)
{
	PlayerTypes eOwner = pMac->getOwnerINLINE();
	CvPlayer& kOwner = GET_PLAYER(eOwner);
	int iAnarchy = std::max(0, GC.getDefineINT("WW2_MACARTHUR_ANARCHY"));
	int iUnhappy = std::max(0, GC.getDefineINT("WW2_MACARTHUR_UNHAPPY"));
	CvUnit* pShip = pMac->getTransportUnit();
	logWW2MacArthur(CvString::format("%s at (%d,%d) aboard %S, sunk by player %d: %d turns of anarchy and %d unhappiness in every city of player %d for the rest of the game",
		bDisbanded ? "DISBANDED" : "LOST AT SEA", pMac->getX_INLINE(), pMac->getY_INLINE(), (pShip != NULL) ? pShip->getName().GetCString() : (bDisbanded ? L"no ship" : L"a ship"), (int)eKiller, iAnarchy, iUnhappy, (int)eOwner));
	GC.getGameINLINE().setScriptData(GC.getGameINLINE().getScriptData() + CvString::format("<WW2_MAC_LOST=%d>", GC.getGameINLINE().getGameTurn()).GetCString());
	if (iAnarchy > 0)
	{
		kOwner.changeAnarchyTurns(iAnarchy);
	}
	if (iUnhappy > 0)
	{
		kOwner.changeExtraHappiness(-iUnhappy);
	}
	// build 32 (Tigran, 23 Dec 2026): a proper event with his photograph and the penalty for every human player, in place
	// of the plain popup; the message still goes to everyone
	EventTriggerTypes eTrigger = (EventTriggerTypes)GC.getInfoTypeForString("EVENTTRIGGER_MACARTHUR_DEAD", true);
	ww2MacArthurTellAll(gDLL->getText(bDisbanded ? "TXT_KEY_WW2_MACARTHUR_DISBANDED" : "TXT_KEY_WW2_MACARTHUR_LOST"), "AS2D_DEATH", pMac->getX_INLINE(), pMac->getY_INLINE(), eTrigger == NO_EVENTTRIGGER);
	for (int iP = 0; iP < MAX_CIV_PLAYERS && eTrigger != NO_EVENTTRIGGER; iP++)
	{
		if (GET_PLAYER((PlayerTypes)iP).isAlive() && GET_PLAYER((PlayerTypes)iP).isHuman())
		{
			GET_PLAYER((PlayerTypes)iP).trigger(eTrigger);
		}
	}
}

// Called first thing in CvUnit::kill for him. True: he was moved to safety and must not die.
bool doWW2MacArthurSurvive(CvUnit* pMac, PlayerTypes eKiller)
{
	static bool s_bBusy = false;
	if (s_bBusy || pMac == NULL || !GC.getGameINLINE().isFinalInitialized() || !GET_PLAYER(pMac->getOwnerINLINE()).isAlive())
	{
		return false;
	}
	if (GC.getGameINLINE().getScriptData().find("<WW2_MAC_LOST=") != std::string::npos)
	{
		// build 32: his death is already told and paid for (disbanding kills a unit in two steps, so this runs twice)
		s_eWW2MacOwner = NO_PLAYER;
		s_iWW2MacID = -1;
		return false;
	}
	if (pMac->plot()->isWater())
	{
		ww2MacArthurLost(pMac, eKiller, false);
		s_eWW2MacOwner = NO_PLAYER;
		s_iWW2MacID = -1;
		return false;
	}
	CvCity* pHaven = ww2MacArthurHaven(pMac);
	if (pHaven == NULL)
	{
		logWW2MacArthur(CvString::format("killed at (%d,%d) by player %d with no city of his team left to go to: he dies", pMac->getX_INLINE(), pMac->getY_INLINE(), (int)eKiller));
		return false;
	}
	s_bBusy = true;
	logWW2MacArthur(CvString::format("killed in the field at (%d,%d) by player %d: moves to %S (%d,%d)", pMac->getX_INLINE(), pMac->getY_INLINE(), (int)eKiller,
		pHaven->getName().GetCString(), pHaven->getX_INLINE(), pHaven->getY_INLINE()));
	doWW2MacArthurMoveTo(pMac, pHaven);
	ww2MacArthurTellAll(gDLL->getText("TXT_KEY_WW2_MACARTHUR_ESCAPES", pHaven->getNameKey()), "AS2D_POSITIVE_DINK", pHaven->getX_INLINE(), pHaven->getY_INLINE(), false);
	s_bBusy = false;
	return true;
}

// build 32: called from CvUnit::scrap just before the unit goes. MacArthur: marked dead here, so doWW2MacArthurSurvive
// lets him die instead of moving him to Brisbane. Yamamoto: Python (WW2Yamamoto.py) holds his death and penalty.
void doWW2LeaderDisbanded(CvUnit* pUnit)
{
	if (pUnit == NULL)
	{
		return;
	}
	if (pUnit->getUnitType() == getWW2MacArthurType())
	{
		if (GC.getGameINLINE().getScriptData().find("<WW2_MAC_LOST=") == std::string::npos)
		{
			ww2MacArthurLost(pUnit, NO_PLAYER, true);
		}
	}
	else if (isWW2YamamotoShip(pUnit))
	{
		long lResult = 0;
		CyArgsList argsList;
		argsList.add(pUnit->getOwnerINLINE());
		argsList.add(pUnit->getID());
		gDLL->getPythonIFace()->callFunction(PYRandomEventModule, "ww2YamamotoDisbanded", argsList.makeFunctionArgs(), &lResult);
	}
}

// Called from CvPlayer::acquireCity with the new city, before any raze. Manila retaken by MacArthur's team.
void doWW2MacArthurManila(CvCity* pCity, PlayerTypes eOldOwner)
{
	int iX, iY;
	if (pCity == NULL || !getWW2DefinePlot("WW2_MACARTHUR_MANILA", iX, iY) || pCity->getX_INLINE() != iX || pCity->getY_INLINE() != iY)
	{
		return;
	}
	PlayerTypes eUS = getWW2AmericaPlayer();
	if (eUS == NO_PLAYER || !GET_PLAYER(eUS).isAlive() || pCity->getTeam() != GET_PLAYER(eUS).getTeam())
	{
		return;
	}
	if (eOldOwner == NO_PLAYER || GET_PLAYER(eOldOwner).getTeam() == pCity->getTeam())
	{
		return;
	}
	if (GC.getGameINLINE().getScriptData().find("<WW2_MAC_RETURNED>") != std::string::npos)
	{
		return;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	GC.getGameINLINE().setScriptData(GC.getGameINLINE().getScriptData() + "<WW2_MAC_RETURNED>");
	CvUnit* pMac = getWW2MacArthur();
	if (isWW2MacArthurInTokyo(pMac)) // build 32: he governs Japan by now and stays there
	{
		logWW2MacArthur(CvString::format("Manila retaken by player %d from player %d: MacArthur stays in Tokyo, reward choice only", (int)pCity->getOwnerINLINE(), (int)eOldOwner));
		ww2MacArthurTellAll(gDLL->getText("TXT_KEY_WW2_MANILA_LIBERATED"), "AS2D_POSITIVE_DINK", iX, iY, false);
	}
	else if (pMac != NULL && pMac->getOwnerINLINE() == eUS)
	{
		int iTurns = std::max(1, GC.getDefineINT("WW2_MACARTHUR_WLTK_TURNS"));
		GC.getGameINLINE().setScriptData(GC.getGameINLINE().getScriptData() + CvString::format("<WW2_MAC_WLTK=%d>", iTurn + iTurns - 1).GetCString());
		logWW2MacArthur(CvString::format("Manila retaken by player %d from player %d: MacArthur returns from (%d,%d); We Love the King in every American city to turn %d",
			(int)pCity->getOwnerINLINE(), (int)eOldOwner, pMac->getX_INLINE(), pMac->getY_INLINE(), iTurn + iTurns - 1));
		if (!pMac->atPlot(pCity->plot()))
		{
			doWW2MacArthurMoveTo(pMac, pCity);
		}
		int iLoop;
		for (CvCity* pLoopCity = GET_PLAYER(eUS).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(eUS).nextCity(&iLoop))
		{
			pLoopCity->setWeLoveTheKingDay(true);
		}
		ww2MacArthurTellAll(gDLL->getText("TXT_KEY_WW2_MACARTHUR_RETURNED"), "AS2D_MACARTHUR_RETURN", iX, iY, false);
	}
	else
	{
		logWW2MacArthur(CvString::format("Manila retaken by player %d from player %d: MacArthur is dead, reward choice only", (int)pCity->getOwnerINLINE(), (int)eOldOwner));
		ww2MacArthurTellAll(gDLL->getText("TXT_KEY_WW2_MANILA_LIBERATED"), "AS2D_POSITIVE_DINK", iX, iY, false);
	}
	EventTriggerTypes eDone = (EventTriggerTypes)GC.getInfoTypeForString("EVENTTRIGGER_RETURN_TO_PHILIPPINES_DONE", true);
	// build 35: the reward choice is a global event, so when Japan won it on turn 95 every player was marked as having had it
	// (CvPlayer::setTriggerFired and setEventOccured copy a global one to all), and a later retake gave America nothing
	// (autoruns of 25 to 27 Dec 2026: Manila retaken on turns 98 to 110, no reward). If the choice that was made belongs
	// to someone else, America's copy is cleared first. <WW2_MAC_RETURNED> above keeps this to one reward for America.
	if (eDone != NO_EVENTTRIGGER && GET_PLAYER(eUS).isTriggerFired(eDone))
	{
		bool bOthers = false;
		const char* aszDone[2] = { "EVENT_RETURN_TO_PHILIPPINES_DONE_1", "EVENT_RETURN_TO_PHILIPPINES_DONE_2" };
		for (int i = 0; i < 2; i++)
		{
			EventTypes eEvent = (EventTypes)GC.getInfoTypeForString(aszDone[i], true);
			const EventTriggeredData* pData = (eEvent != NO_EVENT) ? GET_PLAYER(eUS).getEventOccured(eEvent) : NULL;
			if (pData != NULL && pData->m_ePlayer != eUS)
			{
				GET_PLAYER(eUS).resetEventOccured(eEvent, false);
				bOthers = true;
			}
		}
		if (bOthers)
		{
			GET_PLAYER(eUS).resetTriggerFired(eDone);
			logWW2MacArthur(CvString::format("Philippines reward was won by another player before; America's copy cleared for its own choice"));
		}
	}
	if (eDone != NO_EVENTTRIGGER && !GET_PLAYER(eUS).isTriggerFired(eDone))
	{
		GET_PLAYER(eUS).trigger(eDone);
		logWW2MacArthur(CvString::format("Philippines reward choice offered to player %d (%s)", (int)eUS, GET_PLAYER(eUS).isTriggerFired(eDone) ? "fired" : "not fired"));
	}
}

// WWII in the Pacific+ (Tigranes, build 32; Tigran, 23 Dec 2026: "Relocate him to Tokyo from wherever and add a message
// about him practically ruling Japan for next 5 years"). <WW2_MAC_TOKYO=turn> in the game script data: he went to Tokyo.
// <WW2_JAPAN_SURRENDERED=turn>, written by applyJapaneseSurrender (Python): Japan accepted the surrender.
static bool ww2IsTokyoPlot(const CvPlot* pPlot)
{
	int iX, iY;
	return (pPlot != NULL && getWW2DefinePlot("WW2_MACARTHUR_TOKYO", iX, iY) && pPlot->getX_INLINE() == iX && pPlot->getY_INLINE() == iY);
}

// he has taken up his post in Tokyo and is still there (the AI's does not leave)
bool isWW2MacArthurInTokyo(const CvUnit* pUnit)
{
	return (pUnit != NULL && pUnit->getUnitType() == getWW2MacArthurType() && ww2IsTokyoPlot(pUnit->plot()) && getWW2GameTagValue("<WW2_MAC_TOKYO=") >= 0);
}

// Tigran, 23 Dec 2026, when the Commonwealth had taken it: "Still his victory! Other than Soviets there, its an American
// victory. Send him there to claim it as supreme Allied commander". So any nation but Japan, the Soviet Union and those
// at war with America (Siam, the barbarians); the city stays with whoever took it.
bool isWW2MacArthurTokyoHolder(const CvCity* pTokyo)
{
	PlayerTypes eUS = getWW2AmericaPlayer();
	if (pTokyo == NULL || eUS == NO_PLAYER || pTokyo->getOwnerINLINE() == (PlayerTypes)0)
	{
		return false;
	}
	static int s_iSoviets = -2;
	if (s_iSoviets == -2)
	{
		s_iSoviets = GC.getInfoTypeForString("CIVILIZATION_RUSSIA", true);
	}
	return ((int)GET_PLAYER(pTokyo->getOwnerINLINE()).getCivilizationType() != s_iSoviets && !atWar(pTokyo->getTeam(), GET_PLAYER(eUS).getTeam()));
}

bool isWW2JapanDefeated()
{
	return (getWW2GameTagValue("<WW2_JAPAN_SURRENDERED=") >= 0);
}

// build 37 patches (Tigran, 2 Jan 2027: "make a complete diplo reset if game continues after VJ"): WW2Diplo1946.py has wiped the
// war's grudges and set the attitudes of 1946. Cost: one script data lookup.
bool isWW2Diplomacy1946()
{
	return (getWW2GameTagValue("<WW2_DIPLO_1946=") >= 0);
}

// build 36: the team of Japan after its defeat (occupied Japan), false for every other team and before the defeat
bool isWW2DefeatedJapanTeam(TeamTypes eTeam)
{
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	return (eTeam != NO_TEAM && s_iJapan >= 0 && ww2TeamHasLivingCiv(eTeam, s_iJapan) && isWW2JapanDefeated());
}

// build 36 (Tigran, 30 Dec 2026: "MaCArthur always breaks free the very first turn after V-J"; 23 Dec: he rules Japan "for next 5
// years"): for WW2_JAPAN_OCCUPATION_TURNS turns after its defeat Japan cannot leave America, whatever the stock rules for a
// vassal say (CvTeam::canVassalRevolt). Returns the turns left, 0 when nothing holds eVassal to eMaster.
int getWW2OccupationTurnsLeft(TeamTypes eVassal, TeamTypes eMaster)
{
	PlayerTypes eUS = getWW2AmericaPlayer();
	if (eVassal == NO_TEAM || eMaster == NO_TEAM || eUS == NO_PLAYER || GET_PLAYER(eUS).getTeam() != eMaster
		|| !GET_TEAM(eVassal).isVassal(eMaster) || !isWW2DefeatedJapanTeam(eVassal))
	{
		return 0;
	}
	int iEnd = getWW2GameTagValue("<WW2_JAPAN_SURRENDERED=") + GC.getDefineINT("WW2_JAPAN_OCCUPATION_TURNS");
	return std::max(0, iEnd - GC.getGameINLINE().getGameTurn());
}

// after the surrender Tokyo is still a Japanese city and, for a player who goes on with "one more turn", the nations are
// still at war. He lives there among the Japanese units, like a spy does: neither side pushes the other out of the city.
bool isWW2MacArthurOccupier(const CvUnit* pUnit)
{
	return (pUnit != NULL && pUnit->getUnitType() == getWW2MacArthurType() && isWW2MacArthurInTokyo(pUnit) && getWW2GameTagValue("<WW2_JAPAN_SURRENDERED=") >= 0);
}

// Called once a turn (CvGame::doTurn) and when a nation wins (CvGame::setWinner). Once a game: when an Ally other
// than the Soviets holds Tokyo, or Japan surrendered and still has it, he is moved there with a popup.
// Not when he is dead. Cost: one tile and one script data lookup a turn, no loop.
void doWW2MacArthurTokyo()
{
	int iX, iY;
	if (!getWW2DefinePlot("WW2_MACARTHUR_TOKYO", iX, iY))
	{
		return;
	}
	CvCity* pTokyo = GC.getMapINLINE().plotINLINE(iX, iY)->getPlotCity();
	PlayerTypes eUS = getWW2AmericaPlayer();
	if (pTokyo == NULL || eUS == NO_PLAYER || !GET_PLAYER(eUS).isAlive())
	{
		return;
	}
	bool bHeld = isWW2MacArthurTokyoHolder(pTokyo);
	if (!bHeld && (pTokyo->getOwnerINLINE() != (PlayerTypes)0 || getWW2GameTagValue("<WW2_JAPAN_SURRENDERED=") < 0))
	{
		return;
	}
	if (getWW2GameTagValue("<WW2_MAC_TOKYO=") >= 0)
	{
		return;
	}
	CvUnit* pMac = getWW2MacArthur();
	if (pMac == NULL || pMac->getOwnerINLINE() != eUS || pMac->isCombat())
	{
		return;
	}
	// the tag first: it is what lets him share the city with Japanese units
	GC.getGameINLINE().setScriptData(GC.getGameINLINE().getScriptData() + CvString::format("<WW2_MAC_TOKYO=%d>", GC.getGameINLINE().getGameTurn()).GetCString());
	logWW2MacArthur(CvString::format("TOKYO: MacArthur moves from (%d,%d) to Tokyo (%d,%d), %s", pMac->getX_INLINE(), pMac->getY_INLINE(), iX, iY,
		bHeld ? CvString::format("held by player %d", (int)pTokyo->getOwnerINLINE()).GetCString() : "Japan has surrendered"));
	if (!pMac->atPlot(pTokyo->plot()))
	{
		doWW2MacArthurMoveTo(pMac, pTokyo);
	}
	CvWString szText = gDLL->getText("TXT_KEY_WW2_MACARTHUR_TOKYO");
	ww2MacArthurTellAll(szText, "AS2D_POSITIVE_DINK", iX, iY, true);
	GC.getGameINLINE().addReplayMessage(REPLAY_MESSAGE_MAJOR_EVENT, eUS, szText, iX, iY, (ColorTypes)GC.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT"));
}

bool isWW2MacArthurWLTK(const CvCity* pCity)
{
	if (pCity == NULL || pCity->getOwnerINLINE() != getWW2AmericaPlayer())
	{
		return false;
	}
	int iLast = getWW2GameTagValue("<WW2_MAC_WLTK=");
	return (iLast >= 0 && GC.getGameINLINE().getGameTurn() <= iLast);
}

// build 30: the Doolittle raid. applyUSCV1 (CvRandomEventInterface.py) gives America the Hornet with four
// B-25s and writes <WW2_DOO_START=turn> into the game script data. The raid succeeds when one of them flies a
// strategic bombing mission on Tokyo or Osaka within 6 turns (that turn and 5 more), whatever the bombs hit.
// build 31: it has to get past the interceptors first. If every B-25 is intercepted the raid has failed
// (<WW2_DOO_FAIL=turn>): no rewards, no reprisals.
UnitTypes getWW2DoolittleType()
{
	static int s_iType = -2;
	if (s_iType == -2)
	{
		s_iType = GC.getInfoTypeForString("UNIT_B25_SPECIAL", true);
	}
	return (UnitTypes)s_iType;
}

bool isWW2DoolittleBomber(const CvUnit* pUnit)
{
	return (pUnit != NULL && getWW2DoolittleType() != NO_UNIT && pUnit->getUnitType() == getWW2DoolittleType());
}

bool isWW2DoolittleTarget(const CvPlot* pPlot)
{
	int iX, iY;
	if (pPlot == NULL)
	{
		return false;
	}
	if (getWW2DefinePlot("WW2_DOOLITTLE_TOKYO", iX, iY) && pPlot->getX_INLINE() == iX && pPlot->getY_INLINE() == iY)
	{
		return true;
	}
	return (getWW2DefinePlot("WW2_DOOLITTLE_OSAKA", iX, iY) && pPlot->getX_INLINE() == iX && pPlot->getY_INLINE() == iY);
}

// the raid has started, has not struck yet and its 6 turns are not over
bool isWW2DoolittleWindow()
{
	int iStart = getWW2GameTagValue("<WW2_DOO_START=");
	return (iStart >= 0 && getWW2GameTagValue("<WW2_DOO_DONE=") < 0 && getWW2GameTagValue("<WW2_DOO_FAIL=") < 0 && GC.getGameINLINE().getGameTurn() <= iStart + 5);
}

// the launch point east of Honshu where AI America's carrier waits (WW2_DOOLITTLE_LAUNCH)
CvPlot* getWW2DoolittleLaunchPlot()
{
	int iX, iY;
	return getWW2DefinePlot("WW2_DOOLITTLE_LAUNCH", iX, iY) ? GC.getMapINLINE().plotINLINE(iX, iY) : NULL;
}

// We Love the King Day in the 3 biggest US cities on the turn of the raid and the next one: <WW2_DOO_WLTK=turn,id,id,id>
bool isWW2DoolittleWLTK(const CvCity* pCity)
{
	if (pCity == NULL || pCity->getOwnerINLINE() != getWW2AmericaPlayer())
	{
		return false;
	}
	std::string szData = GC.getGameINLINE().getScriptData();
	std::string::size_type iPos = szData.find("<WW2_DOO_WLTK=");
	if (iPos == std::string::npos)
	{
		return false;
	}
	int iTurn = -1;
	int aiID[3] = {-1, -1, -1};
	if (sscanf(szData.c_str() + iPos + strlen("<WW2_DOO_WLTK="), "%d,%d,%d,%d", &iTurn, &aiID[0], &aiID[1], &aiID[2]) < 2 || GC.getGameINLINE().getGameTurn() > iTurn)
	{
		return false;
	}
	for (int iI = 0; iI < 3; iI++)
	{
		if (aiID[iI] == pCity->getID())
		{
			return true;
		}
	}
	return false;
}

// Japanese reprisals: +1 unhappy in every Nationalist Chinese city for the 10 turns from the raid
int getWW2DoolittleChinaAnger(const CvCity* pCity)
{
	static int s_iChina = -2;
	if (s_iChina == -2)
	{
		s_iChina = GC.getInfoTypeForString("CIVILIZATION_CHINA", true);
	}
	if (pCity == NULL || s_iChina < 0 || GET_PLAYER(pCity->getOwnerINLINE()).getCivilizationType() != s_iChina)
	{
		return 0;
	}
	int iDone = getWW2GameTagValue("<WW2_DOO_DONE=");
	return (iDone >= 0 && GC.getGameINLINE().getGameTurn() <= iDone + 9) ? 1 : 0;
}

static void logWW2Doolittle(const CvString& szLine)
{
	CvString szOut;
	szOut.Format("turn %d: ", GC.getGameINLINE().getGameTurn());
	szOut += szLine;
	szOut += "\n";
	gDLL->logMsg("WW2_Doolittle.log", szOut);
}

// build 31: called from CvUnit::airBomb3 before the interceptors: the odds this B-25 faces (log only)
void logWW2DoolittleRun(CvUnit* pBomber, CvPlot* pPlot)
{
	if (!isWW2DoolittleBomber(pBomber) || !isWW2DoolittleTarget(pPlot) || !pPlot->isCity() || !isWW2DoolittleWindow())
	{
		return;
	}
	int iPlanes = 0;
	int iOthers = 0;
	int iLoop;
	for (int iP = 0; iP < MAX_PLAYERS; iP++)
	{
		if (!GET_PLAYER((PlayerTypes)iP).isAlive() || !atWar(GET_PLAYER((PlayerTypes)iP).getTeam(), pBomber->getTeam()))
		{
			continue;
		}
		for (CvUnit* pLoopUnit = GET_PLAYER((PlayerTypes)iP).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER((PlayerTypes)iP).nextUnit(&iLoop))
		{
			if (!pLoopUnit->canAirDefend() || pLoopUnit->isMadeInterception() || plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > pLoopUnit->airRange())
			{
				continue;
			}
			if (pLoopUnit->getDomainType() != DOMAIN_AIR)
			{
				iOthers++;
			}
			else if (!pLoopUnit->hasMoved() && pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
			{
				iPlanes++;
			}
		}
	}
	CvUnit* pBest = pBomber->bestInterceptor(pPlot);
	logWW2Doolittle(CvString::format("B-25 %d heads for %s: evasion %d, %d fighters and %d other interceptors in range, best %s at %d%%", pBomber->getID(), CvString(pPlot->getPlotCity()->getName()).GetCString(), pBomber->evasionProbability(), iPlanes, iOthers, (pBest != NULL) ? pBest->getUnitInfo().getType() : "none", (pBest != NULL) ? pBest->currInterceptionProbability() : 0));
}

// build 31: called from CvUnit::airBomb3 when the B-25 was intercepted. Its strike is lost, shot down or turned back;
// once no other B-25 is left to fly, the raid has failed.
void doWW2DoolittleIntercepted(CvUnit* pBomber, CvPlot* pPlot)
{
	if (!isWW2DoolittleBomber(pBomber) || !isWW2DoolittleTarget(pPlot) || !pPlot->isCity() || !isWW2DoolittleWindow())
	{
		return;
	}
	PlayerTypes eUS = pBomber->getOwnerINLINE();
	int iLeft = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = GET_PLAYER(eUS).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(eUS).nextUnit(&iLoop))
	{
		if (pLoopUnit != pBomber && isWW2DoolittleBomber(pLoopUnit) && !pLoopUnit->isDead() && !pLoopUnit->isDelayedDeath() && !pLoopUnit->isMadeAttack())
		{
			iLeft++;
		}
	}
	logWW2Doolittle(CvString::format("B-25 %d intercepted, %d left", pBomber->getID(), iLeft));
	if (iLeft > 0)
	{
		return;
	}
	CvGame& kGame = GC.getGameINLINE();
	kGame.setScriptData(kGame.getScriptData() + CvString::format("<WW2_DOO_FAIL=%d>", kGame.getGameTurn()).GetCString());
	CvWString szText = gDLL->getText("TXT_KEY_WW2_DOOLITTLE_FAILED", pPlot->getPlotCity()->getNameKey());
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		if (GET_PLAYER((PlayerTypes)iP).isAlive())
		{
			gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iP, (iP == eUS), GC.getEVENT_MESSAGE_TIME(), szText, "AS2D_INTERCEPTED", MESSAGE_TYPE_MAJOR_EVENT, pBomber->getButton(), (ColorTypes)GC.getInfoTypeForString((iP == eUS) ? "COLOR_RED" : "COLOR_HIGHLIGHT_TEXT"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}
	}
	logWW2Doolittle("raid failed: every B-25 was intercepted");
}

// called from CvUnit::airBomb3 once the B-25 is over the city, past the interceptors (build 31), before the roll
void doWW2DoolittleStrike(CvUnit* pBomber, CvPlot* pPlot)
{
	if (!isWW2DoolittleBomber(pBomber) || !isWW2DoolittleTarget(pPlot) || !pPlot->isCity() || !isWW2DoolittleWindow())
	{
		return;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	CvGame& kGame = GC.getGameINLINE();
	kGame.setScriptData(kGame.getScriptData() + CvString::format("<WW2_DOO_DONE=%d>", iTurn).GetCString());
	CvCity* pTarget = pPlot->getPlotCity();
	PlayerTypes eUS = pBomber->getOwnerINLINE();
	CvPlayer& kUS = GET_PLAYER(eUS);

	// America: We Love the King Day in its 3 biggest cities, +1 happy (TEMP_HAPPY) in every city for 10 turns
	int aiID[3] = {-1, -1, -1};
	int aiPop[3] = {-1, -1, -1};
	int iLoop;
	CvCity* pLoopCity;
	for (pLoopCity = kUS.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kUS.nextCity(&iLoop))
	{
		if (pLoopCity->getHappinessTimer() < 10)
		{
			pLoopCity->changeHappinessTimer(10 - pLoopCity->getHappinessTimer());
		}
		int iPop = pLoopCity->getPopulation();
		int iID = pLoopCity->getID();
		for (int iI = 0; iI < 3; iI++)
		{
			if (iPop > aiPop[iI])
			{
				std::swap(iPop, aiPop[iI]);
				std::swap(iID, aiID[iI]);
			}
		}
	}
	for (int iI = 0; iI < 3; iI++)
	{
		pLoopCity = (aiID[iI] >= 0) ? kUS.getCity(aiID[iI]) : NULL;
		if (pLoopCity != NULL)
		{
			pLoopCity->setWeLoveTheKingDay(true);
		}
	}
	kGame.setScriptData(kGame.getScriptData() + CvString::format("<WW2_DOO_WLTK=%d,%d,%d,%d>", iTurn, aiID[0], aiID[1], aiID[2]).GetCString());

	// China: the reprisal. The anger above, and a plague that stays in the Nationalist city nearest the landing fields.
	CvCity* pPlagueCity = NULL;
	int iChina = GC.getInfoTypeForString("CIVILIZATION_CHINA", true);
	int iX, iY;
	for (int iP = 0; iP < MAX_CIV_PLAYERS && iChina >= 0; iP++)
	{
		if (GET_PLAYER((PlayerTypes)iP).isAlive() && GET_PLAYER((PlayerTypes)iP).getCivilizationType() == iChina && getWW2DefinePlot("WW2_DOOLITTLE_LANDING_FIELDS", iX, iY))
		{
			CvCity* pCity = GC.getMapINLINE().findCity(iX, iY, (PlayerTypes)iP, NO_TEAM, false);
			if (pCity != NULL && startWW2LocalPlagueOutbreak(pCity))
			{
				pPlagueCity = pCity;
			}
			break;
		}
	}

	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		if (!GET_PLAYER((PlayerTypes)iP).isAlive())
		{
			continue;
		}
		CvWString szText = gDLL->getText((iP == eUS) ? "TXT_KEY_WW2_DOOLITTLE_US" : "TXT_KEY_WW2_DOOLITTLE_RAID", pTarget->getNameKey());
		gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iP, (iP == eUS), GC.getEVENT_MESSAGE_TIME(), szText, "AS2D_BOMBARD", MESSAGE_TYPE_MAJOR_EVENT, pBomber->getButton(), (ColorTypes)GC.getInfoTypeForString((iP == eUS) ? "COLOR_GREEN" : "COLOR_HIGHLIGHT_TEXT"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		if (pPlagueCity != NULL)
		{
			szText = gDLL->getText("TXT_KEY_WW2_DOOLITTLE_REPRISAL", pPlagueCity->getNameKey());
		}
		else
		{
			szText = gDLL->getText("TXT_KEY_WW2_DOOLITTLE_REPRISAL_NO_PLAGUE");
		}
		gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iP, false, GC.getEVENT_MESSAGE_TIME(), szText, NULL, MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), (pPlagueCity != NULL) ? pPlagueCity->getX_INLINE() : -1, (pPlagueCity != NULL) ? pPlagueCity->getY_INLINE() : -1, pPlagueCity != NULL, pPlagueCity != NULL);
	}
	logWW2Doolittle(CvString::format("raid succeeded: B-25 over %s (player %d), WLTK city ids %d %d %d, plague in %s", CvString(pTarget->getName()).GetCString(), (int)pPlot->getOwnerINLINE(), aiID[0], aiID[1], aiID[2], (pPlagueCity != NULL) ? CvString(pPlagueCity->getName()).GetCString() : "none"));
}

TechTypes getWW2DraftTech()
{
	return (TechTypes)GC.getInfoTypeForString("TECH_WW2_TOTAL_MOBILIZATION", true);
}

bool isReligionTech(TechTypes eTech)
{
	int iI;

	for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		if (GC.getReligionInfo((ReligionTypes)iI).getTechPrereq() == eTech)
		{
			return true;
		}
	}

	return false;
}

bool isCorporationTech(TechTypes eTech)
{
	int iI;

	for (iI = 0; iI < GC.getNumCorporationInfos(); iI++)
	{
		if (GC.getCorporationInfo((CorporationTypes)iI).getTechPrereq() == eTech)
		{
			return true;
		}
	}

	return false;
}

// build 36 (Tigran, 30 Dec 2026: "the only way for Mao to have a fighting chance is to have his '45 Chinese Infantry to unlock
// before KMT's"): the main technology a unit needs, for one nation. It is the unit's PrereqTech from the XML, except that Chinese
// Infantry '45 needs WW2_MAO_INFANTRY_45_TECH (GlobalDefinesAlt.xml) for Communist China. Both Chinas build the same unit. If the
// define is missing or misspelt, Self-Propelled Artillery counts, Tigran's choice. (To switch the rule off, put
// TECH_MECHANIZED_WAVE in the define.) The names are looked up until all three are found, so a call that comes before the XML
// is read can't switch the rule off for the whole session; Logs/WW2_Research.log gets one line with what was found. Cost: one
// compare for every other unit.
TechTypes getWW2UnitPrereqTech(UnitTypes eUnit, CivilizationTypes eCivilization)
{
	static int s_iUnit = -1;
	static int s_iMaoCiv = -1;
	static int s_iMaoTech = -1;
	if (s_iUnit < 0 || ((int)eUnit == s_iUnit && (s_iMaoCiv < 0 || s_iMaoTech < 0)))
	{
		s_iMaoCiv = GC.getInfoTypeForString("CIVILIZATION_COMMUNIST_CHINA", true);
		const char* szTech = GC.getDefineSTRING("WW2_MAO_INFANTRY_45_TECH");
		s_iMaoTech = (szTech != NULL && szTech[0] != 0) ? GC.getInfoTypeForString(szTech, true) : -1;
		if (s_iMaoTech < 0)
		{
			s_iMaoTech = GC.getInfoTypeForString("TECH_SELF_PROPELLED_ARTILLERY", true);
		}
		s_iUnit = GC.getInfoTypeForString("UNIT_CHINESE_INFANTRY_3", true);
		if (s_iUnit >= 0 && s_iMaoCiv >= 0 && s_iMaoTech >= 0)
		{
			CvString szLine;
			szLine.Format("Mao's Chinese Infantry '45: unit %d, nation %d, technology %d (%s; define: %s)\n", s_iUnit, s_iMaoCiv, s_iMaoTech,
				GC.getTechInfo((TechTypes)s_iMaoTech).getType(), (szTech != NULL) ? szTech : "missing");
			gDLL->logMsg("WW2_Research.log", szLine);
		}
	}
	if ((int)eUnit == s_iUnit && s_iMaoTech != -1 && s_iMaoCiv != -1 && (int)eCivilization == s_iMaoCiv)
	{
		return (TechTypes)s_iMaoTech;
	}
	return (TechTypes)GC.getUnitInfo(eUnit).getPrereqAndTech();
}

bool isTechRequiredForUnit(TechTypes eTech, UnitTypes eUnit, CivilizationTypes eCivilization)
{
	int iI;
	CvUnitInfo& info = GC.getUnitInfo(eUnit);

	if (getWW2UnitPrereqTech(eUnit, eCivilization) == eTech)
	{
		return true;
	}

	for (iI = 0; iI < GC.getNUM_UNIT_AND_TECH_PREREQS(); iI++)
	{
		if (info.getPrereqAndTechs(iI) == eTech)
		{
			return true;
		}
	}

	return false;
}

bool isTechRequiredForBuilding(TechTypes eTech, BuildingTypes eBuilding)
{
	int iI;
	CvBuildingInfo& info = GC.getBuildingInfo(eBuilding);

	if (info.getPrereqAndTech() == eTech)
	{
		return true;
	}

	for (iI = 0; iI < GC.getNUM_BUILDING_AND_TECH_PREREQS(); iI++)
	{
		if (info.getPrereqAndTechs(iI) == eTech)
		{
			return true;
		}
	}

	SpecialBuildingTypes eSpecial = (SpecialBuildingTypes)info.getSpecialBuildingType();
	if (NO_SPECIALBUILDING != eSpecial && GC.getSpecialBuildingInfo(eSpecial).getTechPrereq() == eTech)
	{
		return true;
	}

	return false;
}

bool isTechRequiredForProject(TechTypes eTech, ProjectTypes eProject)
{
	if (GC.getProjectInfo(eProject).getTechPrereq() == eTech)
	{
		return true;
	}

	return false;
}

bool isWorldUnitClass(UnitClassTypes eUnitClass)
{
	return (GC.getUnitClassInfo(eUnitClass).getMaxGlobalInstances() != -1);
}

bool isTeamUnitClass(UnitClassTypes eUnitClass)
{
	return (GC.getUnitClassInfo(eUnitClass).getMaxTeamInstances() != -1);
}

bool isNationalUnitClass(UnitClassTypes eUnitClass)
{
	return (GC.getUnitClassInfo(eUnitClass).getMaxPlayerInstances() != -1);
}

bool isLimitedUnitClass(UnitClassTypes eUnitClass)
{
	return (isWorldUnitClass(eUnitClass) || isTeamUnitClass(eUnitClass) || isNationalUnitClass(eUnitClass));
}

bool isWorldWonderClass(BuildingClassTypes eBuildingClass)
{
	return (GC.getBuildingClassInfo(eBuildingClass).getMaxGlobalInstances() != -1);
}

bool isTeamWonderClass(BuildingClassTypes eBuildingClass)
{
	return (GC.getBuildingClassInfo(eBuildingClass).getMaxTeamInstances() != -1);
}

bool isNationalWonderClass(BuildingClassTypes eBuildingClass)
{
	return (GC.getBuildingClassInfo(eBuildingClass).getMaxPlayerInstances() != -1);
}

bool isLimitedWonderClass(BuildingClassTypes eBuildingClass)
{
	return (isWorldWonderClass(eBuildingClass) || isTeamWonderClass(eBuildingClass) || isNationalWonderClass(eBuildingClass));
}

int limitedWonderClassLimit(BuildingClassTypes eBuildingClass)
{
	int iMax;
	int iCount = 0;
	bool bIsLimited = false;

	iMax = GC.getBuildingClassInfo(eBuildingClass).getMaxGlobalInstances();
	if (iMax != -1)
	{
		iCount += iMax;
		bIsLimited = true;
	}

	iMax = GC.getBuildingClassInfo(eBuildingClass).getMaxTeamInstances();
	if (iMax != -1)
	{
		iCount += iMax;
		bIsLimited = true;
	}

	iMax = GC.getBuildingClassInfo(eBuildingClass).getMaxPlayerInstances();
	if (iMax != -1)
	{
		iCount += iMax;
		bIsLimited = true;
	}

	return bIsLimited ? iCount : -1;
}

bool isWorldProject(ProjectTypes eProject)
{
	return (GC.getProjectInfo(eProject).getMaxGlobalInstances() != -1);
}

bool isTeamProject(ProjectTypes eProject)
{
	return (GC.getProjectInfo(eProject).getMaxTeamInstances() != -1);
}

bool isLimitedProject(ProjectTypes eProject)
{
	return (isWorldProject(eProject) || isTeamProject(eProject));
}

// FUNCTION: getBinomialCoefficient
// Needed for getCombatOdds
// Returns int value, being the possible number of combinations 
// of k draws out of a population of n
// Written by DeepO 
// Modified by Jason Winokur to keep the intermediate factorials small
__int64 getBinomialCoefficient(int iN, int iK)
{
	__int64 iTemp = 1;
	//take advantage of symmetry in combination, eg. 15C12 = 15C3
	iK = std::min(iK, iN - iK);
	
	//eg. 15C3 = (15 * 14 * 13) / (1 * 2 * 3) = 15 / 1 * 14 / 2 * 13 / 3 = 455
	for(int i=1;i<=iK;i++)
		iTemp = (iTemp * (iN - i + 1)) / i;

	// Make sure iTemp fits in an integer (and thus doesn't overflow)
	FAssert(iTemp < MAX_INT);

	return iTemp;
}

// FUNCTION: getCombatOdds
// Calculates combat odds, given two units
// Returns value from 0-1000
// Written by DeepO
int getCombatOdds(CvUnit* pAttacker, CvUnit* pDefender)
{
	float fOddsEvent;
	float fOddsAfterEvent;
	int iAttackerStrength;
	int iAttackerFirepower;
	int iDefenderStrength;
	int iDefenderFirepower;
	int iDefenderOdds;
	int iAttackerOdds;
	int iStrengthFactor;
	int iDamageToAttacker;
	int iDamageToDefender;
	int iNeededRoundsAttacker;
	int iNeededRoundsDefender;
	int iMaxRounds;
	int iAttackerLowFS;
	int iAttackerHighFS;
	int iDefenderLowFS;
	int iDefenderHighFS;
	int iFirstStrikes;
	int iDefenderHitLimit;
	int iI;
	int iJ;
	int iI3;
	int iI4;
	int iOdds = 0;

	// WW2 build 36: a midget against a destroyer has a fixed chance (CvUnit::resolveCombat)
	const int iWW2MidgetWinPercent = pAttacker->getWW2MidgetWinPercentVs(pDefender);
	if (iWW2MidgetWinPercent >= 0)
	{
		return 10 * iWW2MidgetWinPercent;
	}

	// setup battle, calculate strengths and odds
	//////

	//Added ST
	iAttackerStrength = pAttacker->currCombatStr(NULL, NULL);
	iAttackerFirepower = pAttacker->currFirepower(NULL, NULL);

	iDefenderStrength = pDefender->currCombatStr(pDefender->plot(), pAttacker);
	iDefenderFirepower = pDefender->currFirepower(pDefender->plot(), pAttacker);

	FAssert((iAttackerStrength + iDefenderStrength) > 0);
	FAssert((iAttackerFirepower + iDefenderFirepower) > 0);

	iDefenderOdds = ((GC.getDefineINT("COMBAT_DIE_SIDES") * iDefenderStrength) / (iAttackerStrength + iDefenderStrength));
	if (iDefenderOdds == 0)
	{
		return 1000;
	}
	iAttackerOdds = GC.getDefineINT("COMBAT_DIE_SIDES") - iDefenderOdds;	
	if (iAttackerOdds == 0)
	{
		return 0;
	}

	iStrengthFactor = ((iAttackerFirepower + iDefenderFirepower + 1) / 2);

	// calculate damage done in one round
	//////

	iDamageToAttacker = std::max(1,((GC.getDefineINT("COMBAT_DAMAGE") * (iDefenderFirepower + iStrengthFactor)) / (iAttackerFirepower + iStrengthFactor)));
	iDamageToDefender = std::max(1,((GC.getDefineINT("COMBAT_DAMAGE") * (iAttackerFirepower + iStrengthFactor)) / (iDefenderFirepower + iStrengthFactor)));

	// calculate needed rounds.
	// Needed rounds = round_up(health/damage)
	//////

	iDefenderHitLimit = pDefender->maxHitPoints() - pAttacker->ww2CombatLimitVs(pDefender);

	iNeededRoundsAttacker = (std::max(0, pDefender->currHitPoints() - iDefenderHitLimit) + iDamageToDefender - 1 ) / iDamageToDefender;
	iNeededRoundsDefender = (pAttacker->currHitPoints() + iDamageToAttacker - 1 ) / iDamageToAttacker;
	iMaxRounds = iNeededRoundsAttacker + iNeededRoundsDefender - 1;

	// calculate possible first strikes distribution.
	// We can't use the getCombatFirstStrikes() function (only one result,
	// no distribution), so we need to mimic it.
	//////

	iAttackerLowFS = (pDefender->immuneToFirstStrikes()) ? 0 : pAttacker->firstStrikes();
	iAttackerHighFS = (pDefender->immuneToFirstStrikes()) ? 0 : (pAttacker->firstStrikes() + pAttacker->chanceFirstStrikes());

	iDefenderLowFS = (pAttacker->immuneToFirstStrikes()) ? 0 : pDefender->firstStrikes();
	iDefenderHighFS = (pAttacker->immuneToFirstStrikes()) ? 0 : (pDefender->firstStrikes() + pDefender->chanceFirstStrikes());

	// For every possible first strike event, calculate the odds of combat.
	// Then, add these to the total, weighted to the chance of that first 
	// strike event occurring
	//////

	for (iI = iAttackerLowFS; iI < iAttackerHighFS + 1; iI++)
	{
		for (iJ = iDefenderLowFS; iJ < iDefenderHighFS + 1; iJ++)
		{
			// for every possible combination of fs results, calculate the chance

			if (iI >= iJ)
			{
				// Attacker gets more or equal first strikes than defender

				iFirstStrikes = iI - iJ;

				// For every possible first strike getting hit, calculate both
				// the chance of that event happening, as well as the rest of 
				// the chance assuming the event has happened. Multiply these 
				// together to get the total chance (Bayes rule). 
				// iI3 counts the number of successful first strikes
				//////

				for (iI3 = 0; iI3 < (iFirstStrikes + 1); iI3++)
				{
					// event: iI3 first strikes hit the defender

					// calculate chance of iI3 first strikes hitting: fOddsEvent
					// f(k;n,p)=C(n,k)*(p^k)*((1-p)^(n-k)) 
					// this needs to be in floating point math
					//////

					fOddsEvent = ((float)getBinomialCoefficient(iFirstStrikes, iI3)) * pow((((float)iAttackerOdds) / GC.getDefineINT("COMBAT_DIE_SIDES")), iI3) * pow((1.0f - (((float)iAttackerOdds) / GC.getDefineINT("COMBAT_DIE_SIDES"))), (iFirstStrikes - iI3));

					// calculate chance assuming iI3 first strike hits: fOddsAfterEvent
					//////

					if (iI3 >= iNeededRoundsAttacker)
					{
						fOddsAfterEvent = 1;
					}
					else
					{
						fOddsAfterEvent = 0;

						// odds for _at_least_ (iNeededRoundsAttacker - iI3) (the remaining hits 
						// the attacker needs to make) out of (iMaxRounds - iI3) (the left over 
						// rounds) is the sum of each _exact_ draw
						//////

						for (iI4 = (iNeededRoundsAttacker - iI3); iI4 < (iMaxRounds - iI3 + 1); iI4++)
						{
							// odds of exactly iI4 out of (iMaxRounds - iI3) draws.
							// f(k;n,p)=C(n,k)*(p^k)*((1-p)^(n-k)) 
							// this needs to be in floating point math
							//////

							fOddsAfterEvent += ((float)getBinomialCoefficient((iMaxRounds - iI3), iI4)) * pow((((float)iAttackerOdds) / GC.getDefineINT("COMBAT_DIE_SIDES")), iI4) * pow((1.0f - (((float)iAttackerOdds) / GC.getDefineINT("COMBAT_DIE_SIDES"))), ((iMaxRounds - iI3) - iI4));
						}
					}

					// Multiply these together, round them properly, and add 
					// the result to the total iOdds
					//////

					iOdds += ((int)(1000.0 * (fOddsEvent*fOddsAfterEvent + 0.0005)));
				}
			}
			else // (iI < iJ)
			{
				// Attacker gets less first strikes than defender

				iFirstStrikes = iJ - iI;

				// For every possible first strike getting hit, calculate both
				// the chance of that event happening, as well as the rest of 
				// the chance assuming the event has happened. Multiply these 
				// together to get the total chance (Bayes rule). 
				// iI3 counts the number of successful first strikes
				//////

				for (iI3 = 0; iI3 < (iFirstStrikes + 1); iI3++)
				{
					// event: iI3 first strikes hit the defender

					// First of all, check if the attacker is still alive.
					// Otherwise, no further calculations need to occur 
					/////

					if (iI3 < iNeededRoundsDefender)
					{
						// calculate chance of iI3 first strikes hitting: fOddsEvent
						// f(k;n,p)=C(n,k)*(p^k)*((1-p)^(n-k)) 
						// this needs to be in floating point math
						//////

						fOddsEvent = ((float)getBinomialCoefficient(iFirstStrikes, iI3)) * pow((((float)iDefenderOdds) / GC.getDefineINT("COMBAT_DIE_SIDES")), iI3) * pow((1.0f - (((float)iDefenderOdds) / GC.getDefineINT("COMBAT_DIE_SIDES"))), (iFirstStrikes - iI3));

						// calculate chance assuming iI3 first strike hits: fOddsAfterEvent
						//////

						fOddsAfterEvent = 0;

						// odds for _at_least_ iNeededRoundsAttacker (the remaining hits 
						// the attacker needs to make) out of (iMaxRounds - iI3) (the left over 
						// rounds) is the sum of each _exact_ draw
						//////

						for (iI4 = iNeededRoundsAttacker; iI4 < (iMaxRounds - iI3 + 1); iI4++)
						{

							// odds of exactly iI4 out of (iMaxRounds - iI3) draws.
							// f(k;n,p)=C(n,k)*(p^k)*((1-p)^(n-k)) 
							// this needs to be in floating point math
							//////

							fOddsAfterEvent += ((float)getBinomialCoefficient((iMaxRounds - iI3), iI4)) * pow((((float)iAttackerOdds) / GC.getDefineINT("COMBAT_DIE_SIDES")), iI4) * pow((1.0f - (((float)iAttackerOdds) / GC.getDefineINT("COMBAT_DIE_SIDES"))), ((iMaxRounds - iI3) - iI4));
						}

						// Multiply these together, round them properly, and add 
						// the result to the total iOdds
						//////

						iOdds += ((int)(1000.0 * (fOddsEvent*fOddsAfterEvent + 0.0005)));
					}
				}				
			}
		}
	}

	// Weigh the total to the number of possible combinations of first strikes events
	// note: the integer math breaks down when #FS > 656 (with a die size of 1000)
	//////

	iOdds /= (((pDefender->immuneToFirstStrikes()) ? 0 : pAttacker->chanceFirstStrikes()) + 1) * (((pAttacker->immuneToFirstStrikes()) ? 0 : pDefender->chanceFirstStrikes()) + 1); 

	// finished!
	//////

	return iOdds;
}

int getEspionageModifier(TeamTypes eOurTeam, TeamTypes eTargetTeam)
{
	FAssert(eOurTeam != eTargetTeam);
	FAssert(eOurTeam != BARBARIAN_TEAM);
	FAssert(eTargetTeam != BARBARIAN_TEAM);

	int iTargetPoints = GET_TEAM(eTargetTeam).getEspionagePointsEver();
	int iOurPoints = GET_TEAM(eOurTeam).getEspionagePointsEver();

	int iModifier = GC.getDefineINT("ESPIONAGE_SPENDING_MULTIPLIER") * (2 * iTargetPoints + iOurPoints);
	iModifier /= std::max(1, iTargetPoints + 2 * iOurPoints);
	return iModifier;
}

void setTradeItem(TradeData* pItem, TradeableItems eItemType, int iData)
{
	pItem->m_eItemType = eItemType;
	pItem->m_iData = iData;
	pItem->m_bOffering = false;
	pItem->m_bHidden = false;
}

bool isPlotEventTrigger(EventTriggerTypes eTrigger)
{
	CvEventTriggerInfo& kTrigger = GC.getEventTriggerInfo(eTrigger);

	if (kTrigger.getNumPlotsRequired() > 0)
	{
		if (kTrigger.getPlotType() != NO_PLOT)
		{
			return true;
		}

		if (kTrigger.getNumFeaturesRequired() > 0)
		{
			return true;
		}

		if (kTrigger.getNumTerrainsRequired() > 0)
		{
			return true;
		}

		if (kTrigger.getNumImprovementsRequired() > 0)
		{
			return true;
		}

		if (kTrigger.getNumBonusesRequired() > 0)
		{
			return true;
		}

		if (kTrigger.getNumRoutesRequired() > 0)
		{
			return true;
		}

		if (kTrigger.isUnitsOnPlot() && kTrigger.getNumUnitsRequired() > 0)
		{
			return true;
		}

		if (kTrigger.isPrereqEventCity() && !kTrigger.isPickCity())
		{
			return true;
		}
	}

	return false;
}

TechTypes getDiscoveryTech(UnitTypes eUnit, PlayerTypes ePlayer)
{
	TechTypes eBestTech = NO_TECH;
	int iBestValue = 0;

	for (int iI = 0; iI < GC.getNumTechInfos(); iI++)
	{
		if (GET_PLAYER(ePlayer).canResearch((TechTypes)iI))
		{
			int iValue = 0;

			for (int iJ = 0; iJ < GC.getNumFlavorTypes(); iJ++)
			{
				iValue += (GC.getTechInfo((TechTypes) iI).getFlavorValue(iJ) * GC.getUnitInfo(eUnit).getFlavorValue(iJ));
			}

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				eBestTech = ((TechTypes)iI);
			}
		}
	}

	return eBestTech;
}


void setListHelp(wchar* szBuffer, const wchar* szStart, const wchar* szItem, const wchar* szSeparator, bool bFirst)
{
	if (bFirst)
	{
		wcscat(szBuffer, szStart);
	}
	else
	{
		wcscat(szBuffer, szSeparator);
	}

	wcscat(szBuffer, szItem);
}

void setListHelp(CvWString& szBuffer, const wchar* szStart, const wchar* szItem, const wchar* szSeparator, bool bFirst)
{
	if (bFirst)
	{
		szBuffer += szStart;
	}
	else
	{
		szBuffer += szSeparator;
	}

	szBuffer += szItem;
}

void setListHelp(CvWStringBuffer& szBuffer, const wchar* szStart, const wchar* szItem, const wchar* szSeparator, bool bFirst)
{
	if (bFirst)
	{
		szBuffer.append(szStart);
	}
	else
	{
		szBuffer.append(szSeparator);
	}

	szBuffer.append(szItem);
}

bool PUF_isGroupHead(const CvUnit* pUnit, int iData1, int iData2)
{
	return (pUnit->isGroupHead());
}

bool PUF_isPlayer(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return (pUnit->getOwnerINLINE() == iData1);
}

bool PUF_isTeam(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return (pUnit->getTeam() == iData1);
}

bool PUF_isCombatTeam(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	FAssertMsg(iData2 != -1, "Invalid data argument, should be >= 0");

	return (GET_PLAYER(pUnit->getCombatOwner((TeamTypes)iData2, pUnit->plot())).getTeam() == iData1 && !pUnit->isInvisible((TeamTypes)iData2, false, false));
}

bool PUF_isOtherPlayer(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return (pUnit->getOwnerINLINE() != iData1);
}

bool PUF_isOtherTeam(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	TeamTypes eTeam = GET_PLAYER((PlayerTypes)iData1).getTeam();
	if (pUnit->canCoexistWithEnemyUnit(eTeam))
	{
		return false;
	}

	return (pUnit->getTeam() != eTeam);
}

bool PUF_isEnemy(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	FAssertMsg(iData2 != -1, "Invalid data argument, should be >= 0");

	TeamTypes eOtherTeam = GET_PLAYER((PlayerTypes)iData1).getTeam();
	TeamTypes eOurTeam = GET_PLAYER(pUnit->getCombatOwner(eOtherTeam, pUnit->plot())).getTeam();

	if (pUnit->canCoexistWithEnemyUnit(eOtherTeam))
	{
		return false;
	}

	return (iData2 ? eOtherTeam != eOurTeam : atWar(eOtherTeam, eOurTeam));
}

bool PUF_isVisible(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return !(pUnit->isInvisible(GET_PLAYER((PlayerTypes)iData1).getTeam(), false));
}

bool PUF_isVisibleDebug(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return !(pUnit->isInvisible(GET_PLAYER((PlayerTypes)iData1).getTeam(), true));
}

bool PUF_canSiege(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return pUnit->canSiege(GET_PLAYER((PlayerTypes)iData1).getTeam());
}

bool PUF_isPotentialEnemy(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	FAssertMsg(iData2 != -1, "Invalid data argument, should be >= 0");

	TeamTypes eOtherTeam = GET_PLAYER((PlayerTypes)iData1).getTeam();
	TeamTypes eOurTeam = GET_PLAYER(pUnit->getCombatOwner(eOtherTeam, pUnit->plot())).getTeam();

	if (pUnit->canCoexistWithEnemyUnit(eOtherTeam))
	{
		return false;
	}
	return (iData2 ? eOtherTeam != eOurTeam : isPotentialEnemy(eOtherTeam, eOurTeam));
}

bool PUF_canDeclareWar( const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	FAssertMsg(iData2 != -1, "Invalid data argument, should be >= 0");

	TeamTypes eOtherTeam = GET_PLAYER((PlayerTypes)iData1).getTeam();
	TeamTypes eOurTeam = GET_PLAYER(pUnit->getCombatOwner(eOtherTeam, pUnit->plot())).getTeam();

	if (pUnit->canCoexistWithEnemyUnit(eOtherTeam))
	{
		return false;
	}

	return (iData2 ? false : GET_TEAM(eOtherTeam).canDeclareWar(eOurTeam));
}

bool PUF_canDefend(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->canDefend();
}

bool PUF_cannotDefend(const CvUnit* pUnit, int iData1, int iData2)
{
	return !(pUnit->canDefend());
}

bool PUF_canDefendGroupHead(const CvUnit* pUnit, int iData1, int iData2)
{
	return (PUF_canDefend(pUnit, iData1, iData2) && PUF_isGroupHead(pUnit, iData1, iData2));
}

bool PUF_canDefendEnemy(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	FAssertMsg(iData2 != -1, "Invalid data argument, should be >= 0");
	return (PUF_canDefend(pUnit, iData1, iData2) && PUF_isEnemy(pUnit, iData1, iData2));
}

bool PUF_canDefendPotentialEnemy(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return (PUF_canDefend(pUnit, iData1, iData2) && PUF_isPotentialEnemy(pUnit, iData1, iData2));
}

bool PUF_canAirAttack(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->canAirAttack();
}

bool PUF_canAirDefend(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->canAirDefend();
}

bool PUF_isFighting(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->isFighting();
}

bool PUF_isAnimal( const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->isAnimal();
}

bool PUF_isMilitaryHappiness(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->isMilitaryHappiness();
}

bool PUF_isInvestigate(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->isInvestigate();
}

bool PUF_isCounterSpy(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->isCounterSpy();
}

bool PUF_isSpy(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->isSpy();
}

bool PUF_isDomainType(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return (pUnit->getDomainType() == iData1);
}

bool PUF_isUnitType(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return (pUnit->getUnitType() == iData1);
}

bool PUF_isUnitAIType(const CvUnit* pUnit, int iData1, int iData2)
{
	FAssertMsg(iData1 != -1, "Invalid data argument, should be >= 0");
	return (pUnit->AI_getUnitAIType() == iData1);
}

bool PUF_isCityAIType(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->AI_isCityAIType();
}

bool PUF_isNotCityAIType(const CvUnit* pUnit, int iData1, int iData2)
{
	return !(PUF_isCityAIType(pUnit, iData1, iData2));
}

bool PUF_isSelected(const CvUnit* pUnit, int iData1, int iData2)
{
	return pUnit->IsSelected();
}

bool PUF_makeInfoBarDirty(CvUnit* pUnit, int iData1, int iData2)
{
	pUnit->setInfoBarDirty(true);
	return true;
}

bool PUF_isNoMission(const CvUnit* pUnit, int iData1, int iData2)
{
	return (pUnit->getGroup()->getActivityType() != ACTIVITY_MISSION);
}

bool PUF_isFiniteRange(const CvUnit* pUnit, int iData1, int iData2)
{
	return ((pUnit->getDomainType() != DOMAIN_AIR) || (pUnit->getUnitInfo().getAirRange() > 0));
}

int potentialIrrigation(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	if (parent == NULL)
	{
		return TRUE;
	}

	return ((GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY)->isPotentialIrrigation()) ? TRUE : FALSE);
}


int checkFreshWater(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	if (data == ASNL_ADDCLOSED)
	{
		if (GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY)->isFreshWater())
		{
			*((bool *)pointer) = true;
		}
	}

	return 1;
}


int changeIrrigated(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder) 
{
	if (data == ASNL_ADDCLOSED)
	{
		GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY)->setIrrigated(*((bool *)pointer));
	}

	return 1;
}


int pathDestValid(int iToX, int iToY, const void* pointer, FAStar* finder)
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode1;
	CLLNode<IDInfo>* pUnitNode2;
	CvSelectionGroup* pSelectionGroup;
	CvUnit* pLoopUnit1;
	CvUnit* pLoopUnit2;
	CvPlot* pToPlot;
	bool bAIControl;
	bool bValid;

	pToPlot = GC.getMapINLINE().plotSorenINLINE(iToX, iToY);
	FAssert(pToPlot != NULL);

	pSelectionGroup = ((CvSelectionGroup *)pointer);

	if (pSelectionGroup->atPlot(pToPlot))
	{
		return TRUE;
	}

	if (pSelectionGroup->getDomainType() == DOMAIN_IMMOBILE)
	{
		return FALSE;
	}

	bAIControl = pSelectionGroup->AI_isControlled();

	if (bAIControl)
	{
		if (!(gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_IGNORE_DANGER))
		{
			if (!(pSelectionGroup->canFight()) && !(pSelectionGroup->alwaysInvisible()))
			{
				if (GET_PLAYER(pSelectionGroup->getHeadOwner()).AI_getPlotDanger(pToPlot) > 0)
				{
					return FALSE;
				}
			}
		}

		if (pSelectionGroup->getDomainType() == DOMAIN_LAND)
		{
			int iGroupAreaID = pSelectionGroup->getArea();
			if (pToPlot->getArea() != iGroupAreaID)
			{
				if (!(pToPlot->isAdjacentToArea(iGroupAreaID)))
				{
					return FALSE;
				}
			}
		}
	}

	if (bAIControl || pToPlot->isRevealed(pSelectionGroup->getHeadTeam(), false))
	{
		if (pSelectionGroup->isAmphibPlot(pToPlot))
		{
			pUnitNode1 = pSelectionGroup->headUnitNode();

			while (pUnitNode1 != NULL)
			{
				pLoopUnit1 = ::getUnit(pUnitNode1->m_data);
				pUnitNode1 = pSelectionGroup->nextUnitNode(pUnitNode1);

				if ((pLoopUnit1->getCargo() > 0) && (pLoopUnit1->domainCargo() == DOMAIN_LAND))
				{
					bValid = false;

					pUnitNode2 = pLoopUnit1->plot()->headUnitNode();

					while (pUnitNode2 != NULL)
					{
						pLoopUnit2 = ::getUnit(pUnitNode2->m_data);
						pUnitNode2 = pLoopUnit1->plot()->nextUnitNode(pUnitNode2);

						if (pLoopUnit2->getTransportUnit() == pLoopUnit1)
						{
							if (pLoopUnit2->isGroupHead())
							{
								if (pLoopUnit2->getGroup()->canMoveOrAttackInto(pToPlot, (pSelectionGroup->AI_isDeclareWar(pToPlot) || (gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_DECLARE_WAR))))
								{
									bValid = true;
									break;
								}
							}
						}
					}

					if (bValid)
					{
						return TRUE;
					}
				}
			}

			return FALSE;
		}
		else
		{
			if (!(pSelectionGroup->canMoveOrAttackInto(pToPlot, (pSelectionGroup->AI_isDeclareWar(pToPlot) || (gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_DECLARE_WAR)))))
			{
				return FALSE;
			}
		}
	}

	return TRUE;
}


int pathHeuristic(int iFromX, int iFromY, int iToX, int iToY)
{
	return (stepDistance(iFromX, iFromY, iToX, iToY) * PATH_MOVEMENT_WEIGHT);
}


int pathCost(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	CLLNode<IDInfo>* pUnitNode;
	CvSelectionGroup* pSelectionGroup;
	CvUnit* pLoopUnit;
	CvPlot* pFromPlot;
	CvPlot* pToPlot;
	int iWorstCost;
	int iCost;
	int iWorstMovesLeft;
	int iMovesLeft;
	int iWorstMax;
	int iMax;

	pFromPlot = GC.getMapINLINE().plotSorenINLINE(parent->m_iX, parent->m_iY);
	FAssert(pFromPlot != NULL);
	pToPlot = GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY);
	FAssert(pToPlot != NULL);

	pSelectionGroup = ((CvSelectionGroup *)pointer);

	iWorstCost = MAX_INT;
	iWorstMovesLeft = MAX_INT;
	iWorstMax = MAX_INT;

	pUnitNode = pSelectionGroup->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pSelectionGroup->nextUnitNode(pUnitNode);
		FAssertMsg(pLoopUnit->getDomainType() != DOMAIN_AIR, "pLoopUnit->getDomainType() is not expected to be equal with DOMAIN_AIR");

		if (parent->m_iData1 > 0)
		{
			iMax = parent->m_iData1;
		}
		else
		{
			iMax = pLoopUnit->maxMoves();
		}

		iCost = pToPlot->movementCost(pLoopUnit, pFromPlot);

		iMovesLeft = std::max(0, (iMax - iCost));

		if (iMovesLeft <= iWorstMovesLeft)
		{
			if ((iMovesLeft < iWorstMovesLeft) || (iMax <= iWorstMax))
			{
				if (iMovesLeft == 0)
				{
					iCost = (PATH_MOVEMENT_WEIGHT * iMax);

					if (pToPlot->getTeam() != pLoopUnit->getTeam())
					{
						iCost += PATH_TERRITORY_WEIGHT;
					}

					// Damage caused by features (mods)
					if (0 != GC.getPATH_DAMAGE_WEIGHT())
					{
						if (pToPlot->getFeatureType() != NO_FEATURE)
						{
							iCost += (GC.getPATH_DAMAGE_WEIGHT() * std::max(0, GC.getFeatureInfo(pToPlot->getFeatureType()).getTurnDamage())) / GC.getMAX_HIT_POINTS();
						}

						if (pToPlot->getExtraMovePathCost() > 0)
						{
							iCost += (PATH_MOVEMENT_WEIGHT * pToPlot->getExtraMovePathCost());
						}
					}
				}
				else
				{
					iCost = (PATH_MOVEMENT_WEIGHT * iCost);
				}

				if (pLoopUnit->canFight())
				{
					if (iMovesLeft == 0)
					{
						iCost += (PATH_DEFENSE_WEIGHT * std::max(0, (200 - ((pLoopUnit->noDefensiveBonus()) ? 0 : pToPlot->defenseModifier(pLoopUnit->getTeam(), false)))));
					}

					if (pSelectionGroup->AI_isControlled())
					{
						if (pLoopUnit->canAttack())
						{
							if (gDLL->getFAStarIFace()->IsPathDest(finder, pToPlot->getX_INLINE(), pToPlot->getY_INLINE()))
							{
								if (pToPlot->isVisibleEnemyDefender(pLoopUnit))
								{
									iCost += (PATH_DEFENSE_WEIGHT * std::max(0, (200 - ((pLoopUnit->noDefensiveBonus()) ? 0 : pFromPlot->defenseModifier(pLoopUnit->getTeam(), false)))));

									if (!(pFromPlot->isCity()))
									{
										iCost += PATH_CITY_WEIGHT;
									}

									if (pFromPlot->isRiverCrossing(directionXY(pFromPlot, pToPlot)))
									{
										if (!(pLoopUnit->isRiver()))
										{
											iCost += (PATH_RIVER_WEIGHT * -(GC.getRIVER_ATTACK_MODIFIER()));
											iCost += (PATH_MOVEMENT_WEIGHT * iMovesLeft);
										}
									}
								}
							}
						}
					}
				}

				if (iCost < iWorstCost)
				{
					iWorstCost = iCost;
					iWorstMovesLeft = iMovesLeft;
					iWorstMax = iMax;
				}
			}
		}
	}

	FAssert(iWorstCost != MAX_INT);

	// WWII in the Pacific+ (Tigranes, build 30): ships go around enemy minefields they can see (see getWW2MinePathCost)
	iWorstCost += getWW2MinePathCost(pSelectionGroup, pToPlot);

	iWorstCost += PATH_STEP_WEIGHT;

	if ((pFromPlot->getX_INLINE() != pToPlot->getX_INLINE()) && (pFromPlot->getY_INLINE() != pToPlot->getY_INLINE()))
	{
		iWorstCost += PATH_STRAIGHT_WEIGHT;
	}

	FAssert(iWorstCost > 0);

	return iWorstCost;
}


int pathValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	CvSelectionGroup* pSelectionGroup;
	CvPlot* pFromPlot;
	CvPlot* pToPlot;
	bool bAIControl;

	if (parent == NULL)
	{
		return TRUE;
	}

	pFromPlot = GC.getMapINLINE().plotSorenINLINE(parent->m_iX, parent->m_iY);
	FAssert(pFromPlot != NULL);
	pToPlot = GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY);
	FAssert(pToPlot != NULL);

	pSelectionGroup = ((CvSelectionGroup *)pointer);

	// XXX might want to take this out...
	if (pSelectionGroup->getDomainType() == DOMAIN_SEA)
	{
		if (pFromPlot->isWater() && pToPlot->isWater())
		{
			if (!(GC.getMapINLINE().plotINLINE(parent->m_iX, node->m_iY)->isWater()) && !(GC.getMapINLINE().plotINLINE(node->m_iX, parent->m_iY)->isWater()))
			{
				return FALSE;
			}
		}
	}

	if (pSelectionGroup->atPlot(pFromPlot))
	{
		return TRUE;
	}

	if (gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_SAFE_TERRITORY)
	{
		if (!(pFromPlot->isRevealed(pSelectionGroup->getHeadTeam(), false)))
		{
			return FALSE;
		}

		if (pFromPlot->isOwned())
		{
			if (pFromPlot->getTeam() != pSelectionGroup->getHeadTeam())
			{
				return FALSE;
			}
		}
	}

	if (gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_NO_ENEMY_TERRITORY)
	{
		if (pFromPlot->isOwned())
		{
			if (atWar(pFromPlot->getTeam(), pSelectionGroup->getHeadTeam()))
			{
				return FALSE;
			}
		}
	}

	bAIControl = pSelectionGroup->AI_isControlled();

	// WWII in the Pacific+ (Tigranes, build 14): AI ships keep out of enemy minefields; a group made only of
	// destroyers may pass through (they sweep). The feature test comes first, so unmined tiles cost almost nothing.
	// Build 30: only minefields the AI can see (on tiles it has explored), as a human would.
	if (bAIControl && pSelectionGroup->getDomainType() == DOMAIN_SEA && isWW2KnownMinedAgainst(pFromPlot, pSelectionGroup->getHeadTeam()))
	{
		CLLNode<IDInfo>* pMineNode = pSelectionGroup->headUnitNode();
		while (pMineNode != NULL)
		{
			CvUnit* pMineUnit = ::getUnit(pMineNode->m_data);
			pMineNode = pSelectionGroup->nextUnitNode(pMineNode);
			if (pMineUnit != NULL && !isWW2MineSweeper(pMineUnit->getUnitType()))
			{
				return FALSE;
			}
		}
	}

	if (bAIControl)
	{
		if ((parent->m_iData2 > 1) || (parent->m_iData1 == 0))
		{
			if (!(gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_IGNORE_DANGER))
			{
				if (!(pSelectionGroup->canFight()) && !(pSelectionGroup->alwaysInvisible()))
				{
					if (GET_PLAYER(pSelectionGroup->getHeadOwner()).AI_getPlotDanger(pFromPlot) > 0)
					{
						return FALSE;
					}
				}
			}
		}
	}

	if (bAIControl || pFromPlot->isRevealed(pSelectionGroup->getHeadTeam(), false))
	{
		if (gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_THROUGH_ENEMY)
		{
			if (!(pSelectionGroup->canMoveOrAttackInto(pFromPlot)))
			{
				return FALSE;
			}
		}
		else
		{
			if (!(pSelectionGroup->canMoveThrough(pFromPlot)))
			{
				return FALSE;
			}
		}
	}

	return TRUE;
}


int pathAdd(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	PROFILE_FUNC();

	CvSelectionGroup* pSelectionGroup = ((CvSelectionGroup *)pointer);
	FAssert(pSelectionGroup->getNumUnits() > 0);

	int iTurns = 1;
	int iMoves = MAX_INT;

	if (data == ASNC_INITIALADD)
	{
		bool bMaxMoves = (gDLL->getFAStarIFace()->GetInfo(finder) & MOVE_MAX_MOVES);
		if (bMaxMoves)
		{
			iMoves = 0;
		}

		for (CLLNode<IDInfo>* pUnitNode = pSelectionGroup->headUnitNode(); pUnitNode != NULL; pUnitNode = pSelectionGroup->nextUnitNode(pUnitNode))
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			if (bMaxMoves)
			{
				iMoves = std::max(iMoves, pLoopUnit->maxMoves());
			}
			else
			{
				iMoves = std::min(iMoves, pLoopUnit->movesLeft());
			}
		}
	}
	else
	{
		CvPlot* pFromPlot = GC.getMapINLINE().plotSorenINLINE(parent->m_iX, parent->m_iY);
		FAssertMsg(pFromPlot != NULL, "FromPlot is not assigned a valid value");
		CvPlot* pToPlot = GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY);
		FAssertMsg(pToPlot != NULL, "ToPlot is not assigned a valid value");

		int iStartMoves = parent->m_iData1;
		iTurns = parent->m_iData2;
		if (iStartMoves == 0)
		{
			iTurns++;
		}

		for (CLLNode<IDInfo>* pUnitNode = pSelectionGroup->headUnitNode(); pUnitNode != NULL; pUnitNode = pSelectionGroup->nextUnitNode(pUnitNode))
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);

			int iUnitMoves = (iStartMoves == 0 ? pLoopUnit->maxMoves() : iStartMoves);
			iUnitMoves -= pToPlot->movementCost(pLoopUnit, pFromPlot);
			iUnitMoves = std::max(iUnitMoves, 0);
			
			iMoves = std::min(iMoves, iUnitMoves);
		}
	}

	FAssertMsg(iMoves >= 0, "iMoves is expected to be non-negative (invalid Index)");

	node->m_iData1 = iMoves;
	node->m_iData2 = iTurns;

	return 1;
}


int stepDestValid(int iToX, int iToY, const void* pointer, FAStar* finder)
{
	PROFILE_FUNC();

	CvPlot* pFromPlot;
	CvPlot* pToPlot;

	pFromPlot = GC.getMapINLINE().plotSorenINLINE(gDLL->getFAStarIFace()->GetStartX(finder), gDLL->getFAStarIFace()->GetStartY(finder));
	FAssert(pFromPlot != NULL);
	pToPlot = GC.getMapINLINE().plotSorenINLINE(iToX, iToY);
	FAssert(pToPlot != NULL);

	if (pFromPlot->area() != pToPlot->area())
	{
		return FALSE;
	}

	return TRUE;
}


int stepHeuristic(int iFromX, int iFromY, int iToX, int iToY)
{
	return stepDistance(iFromX, iFromY, iToX, iToY);
}


int stepCost(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	return 1;
}


int stepValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	CvPlot* pNewPlot;

	if (parent == NULL)
	{
		return TRUE;
	}

	pNewPlot = GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY);

	if (pNewPlot->isImpassable())
	{
		return FALSE;
	}

	if (GC.getMapINLINE().plotSorenINLINE(parent->m_iX, parent->m_iY)->area() != pNewPlot->area())
	{
		return FALSE;
	}

	return TRUE;
}


int stepAdd(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	if (data == ASNC_INITIALADD)
	{
		node->m_iData1 = 0;
	}
	else
	{
		node->m_iData1 = (parent->m_iData1 + 1);
	}

	FAssertMsg(node->m_iData1 >= 0, "node->m_iData1 is expected to be non-negative (invalid Index)");

	return 1;
}


// WWII in the Pacific+ (Tigranes, build 36): railroads may be built on jungle again, but at a worker's life for each tile
// before Future Tech. While this is true, a jungle tile with a road counts as finished for the route finder, so a city whose
// line crosses jungle still goes on to link its other neighbours (CvCityAI::AI_updateRouteToCity).
bool g_bWW2JungleRoadCounts = true;

int routeValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	CvPlot* pNewPlot;
	PlayerTypes ePlayer;

	if (parent == NULL)
	{
		return TRUE;
	}

	pNewPlot = GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY);

	ePlayer = ((PlayerTypes)(gDLL->getFAStarIFace()->GetInfo(finder)));

	if (!(pNewPlot->isOwned()) || (pNewPlot->getTeam() == GET_PLAYER(ePlayer).getTeam()))
	{
		if (g_bWW2JungleRoadCounts && pNewPlot->getRouteType() != NO_ROUTE && pNewPlot->isWW2Jungle() && !isWW2JungleTamed(GET_PLAYER(ePlayer).getTeam()))
		{
			return TRUE;
		}

		if (pNewPlot->getRouteType() == GET_PLAYER(ePlayer).getBestRoute(pNewPlot))
		{
			return TRUE;
		}
	}

	return FALSE;
}


int borderValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	CvPlot* pNewPlot;
	PlayerTypes ePlayer;

	if (parent == NULL)
	{
		return TRUE;
	}

	pNewPlot = GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY);

	ePlayer = ((PlayerTypes)(gDLL->getFAStarIFace()->GetInfo(finder)));

	if (pNewPlot->getTeam() == GET_PLAYER(ePlayer).getTeam())
	{
		return TRUE;
	}

	return FALSE;
}


int areaValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	if (parent == NULL)
	{
		return TRUE;
	}

	return ((GC.getMapINLINE().plotSorenINLINE(parent->m_iX, parent->m_iY)->isWater() == GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY)->isWater()) ? TRUE : FALSE);
}


int joinArea(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder) 
{
	if (data == ASNL_ADDCLOSED)
	{
		GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY)->setArea(gDLL->getFAStarIFace()->GetInfo(finder));
	}

	return 1;
}


int plotGroupValid(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	CvPlot* pOldPlot;
	CvPlot* pNewPlot;
	PlayerTypes ePlayer;

	if (parent == NULL)
	{
		return TRUE;
	}

	pOldPlot = GC.getMapINLINE().plotSorenINLINE(parent->m_iX, parent->m_iY);
	pNewPlot = GC.getMapINLINE().plotSorenINLINE(node->m_iX, node->m_iY);

	ePlayer = ((PlayerTypes)(gDLL->getFAStarIFace()->GetInfo(finder)));
	TeamTypes eTeam = GET_PLAYER(ePlayer).getTeam();

	if (pOldPlot->getPlotGroup(ePlayer) == pNewPlot->getPlotGroup(ePlayer))
	{
		if (pNewPlot->isTradeNetwork(eTeam))
		{
			if (pNewPlot->isTradeNetworkConnected(pOldPlot, eTeam))
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}


int countPlotGroup(FAStarNode* parent, FAStarNode* node, int data, const void* pointer, FAStar* finder)
{
	if (data == ASNL_ADDCLOSED)
	{
		(*((int*)pointer))++;
	}

	return 1;
}


int baseYieldToSymbol(int iNumYieldTypes, int iYieldStack)
{
	int iReturn;	// holds the return value we will be calculating

	// get the base value for the iReturn value
	iReturn = iNumYieldTypes * GC.getDefineINT("MAX_YIELD_STACK");
	// then add the offset to the return value
	iReturn += iYieldStack;

	// return the value we have calculated
	return iReturn;
}


bool isPickableName(const TCHAR* szName)
{
	if (szName)
	{
		int iLen = _tcslen(szName);

		if (!_tcsicmp(&szName[iLen-6], "NOPICK"))
		{
			return false;
		}
	}

	return true;
}


// create an array of shuffled numbers
int* shuffle(int iNum, CvRandom& rand)
{
	int* piShuffle = new int[iNum];
	shuffleArray(piShuffle, iNum, rand);
	return piShuffle;
}


void shuffleArray(int* piShuffle, int iNum, CvRandom& rand)
{
	int iI, iJ;

	for (iI = 0; iI < iNum; iI++)
	{
		piShuffle[iI] = iI;
	}

	for (iI = 0; iI < iNum; iI++)
	{
		iJ = (rand.get(iNum - iI, NULL) + iI);

		if (iI != iJ)
		{
			int iTemp = piShuffle[iI];
			piShuffle[iI] = piShuffle[iJ];
			piShuffle[iJ] = iTemp;
		}
	}
}

int getTurnYearForGame(int iGameTurn, int iStartYear, CalendarTypes eCalendar, GameSpeedTypes eSpeed)
{
	return (getTurnMonthForGame(iGameTurn, iStartYear, eCalendar, eSpeed) / GC.getNumMonthInfos());
}


int getTurnMonthForGame(int iGameTurn, int iStartYear, CalendarTypes eCalendar, GameSpeedTypes eSpeed)
{
	int iTurnMonth;
	int iTurnCount;
	int iI;

	iTurnMonth = iStartYear * GC.getNumMonthInfos();

	switch (eCalendar)
	{
	case CALENDAR_DEFAULT:
		iTurnCount = 0;

		for (iI = 0; iI < GC.getGameSpeedInfo(eSpeed).getNumTurnIncrements(); iI++)
		{
			if (iGameTurn > (iTurnCount + GC.getGameSpeedInfo(eSpeed).getGameTurnInfo(iI).iNumGameTurnsPerIncrement))
			{
				iTurnMonth += (GC.getGameSpeedInfo(eSpeed).getGameTurnInfo(iI).iMonthIncrement * GC.getGameSpeedInfo(eSpeed).getGameTurnInfo(iI).iNumGameTurnsPerIncrement);
				iTurnCount += GC.getGameSpeedInfo(eSpeed).getGameTurnInfo(iI).iNumGameTurnsPerIncrement;
			}
			else
			{
				iTurnMonth += (GC.getGameSpeedInfo(eSpeed).getGameTurnInfo(iI).iMonthIncrement * (iGameTurn - iTurnCount));
				iTurnCount += (iGameTurn - iTurnCount);
				break;
			}
		}

		if (iGameTurn > iTurnCount)
		{
			iTurnMonth += (GC.getGameSpeedInfo(eSpeed).getGameTurnInfo(GC.getGameSpeedInfo(eSpeed).getNumTurnIncrements() - 1).iMonthIncrement * (iGameTurn - iTurnCount));
		}
		break;

	case CALENDAR_BI_YEARLY:
		iTurnMonth += (2 * iGameTurn * GC.getNumMonthInfos());
		break;

	case CALENDAR_YEARS:
	case CALENDAR_TURNS:
		iTurnMonth += iGameTurn * GC.getNumMonthInfos();
		break;

	case CALENDAR_SEASONS:
		iTurnMonth += (iGameTurn * GC.getNumMonthInfos()) / GC.getNumSeasonInfos();
		break;

	case CALENDAR_MONTHS:
		iTurnMonth += iGameTurn;
		break;

	case CALENDAR_WEEKS:
		iTurnMonth += iGameTurn / GC.getDefineINT("WEEKS_PER_MONTHS");
		break;

	default:
		FAssert(false);
	}

	return iTurnMonth;
}

// these string functions should only be used under chipotle cheat code (not internationalized)

void getDirectionTypeString(CvWString& szString, DirectionTypes eDirectionType)
{
	switch (eDirectionType)
	{
	case NO_DIRECTION: szString = L"NO_DIRECTION"; break;

	case DIRECTION_NORTH: szString = L"north"; break;
	case DIRECTION_NORTHEAST: szString = L"northeast"; break;
	case DIRECTION_EAST: szString = L"east"; break;
	case DIRECTION_SOUTHEAST: szString = L"southeast"; break;
	case DIRECTION_SOUTH: szString = L"south"; break;
	case DIRECTION_SOUTHWEST: szString = L"southwest"; break;
	case DIRECTION_WEST: szString = L"west"; break;
	case DIRECTION_NORTHWEST: szString = L"northwest"; break;

	default: szString = CvWString::format(L"UNKNOWN_DIRECTION(%d)", eDirectionType); break;
	}
}

void getCardinalDirectionTypeString(CvWString& szString, CardinalDirectionTypes eDirectionType)
{
	getDirectionTypeString(szString, cardinalDirectionToDirection(eDirectionType));
}

void getActivityTypeString(CvWString& szString, ActivityTypes eActivityType)
{
	switch (eActivityType)
	{
	case NO_ACTIVITY: szString = L"NO_ACTIVITY"; break;

	case ACTIVITY_AWAKE: szString = L"ACTIVITY_AWAKE"; break;
	case ACTIVITY_HOLD: szString = L"ACTIVITY_HOLD"; break;
	case ACTIVITY_SLEEP: szString = L"ACTIVITY_SLEEP"; break;
	case ACTIVITY_HEAL: szString = L"ACTIVITY_HEAL"; break;
	case ACTIVITY_SENTRY: szString = L"ACTIVITY_SENTRY"; break;
	case ACTIVITY_INTERCEPT: szString = L"ACTIVITY_SENTRY"; break;
	case ACTIVITY_MISSION: szString = L"ACTIVITY_MISSION"; break;

	default: szString = CvWString::format(L"UNKNOWN_ACTIVITY(%d)", eActivityType); break;
	}
}

void getMissionTypeString(CvWString& szString, MissionTypes eMissionType)
{
	switch (eMissionType)
	{
	case NO_MISSION: szString = L"NO_MISSION"; break;

	case MISSION_MOVE_TO: szString = L"MISSION_MOVE_TO"; break;
	case MISSION_ROUTE_TO: szString = L"MISSION_ROUTE_TO"; break;
	case MISSION_MOVE_TO_UNIT: szString = L"MISSION_MOVE_TO_UNIT"; break;
	case MISSION_SKIP: szString = L"MISSION_SKIP"; break;
	case MISSION_SLEEP: szString = L"MISSION_SLEEP"; break;
	case MISSION_FORTIFY: szString = L"MISSION_FORTIFY"; break;
	case MISSION_PLUNDER: szString = L"MISSION_PLUNDER"; break;
	case MISSION_AIRPATROL: szString = L"MISSION_AIRPATROL"; break;
	case MISSION_SEAPATROL: szString = L"MISSION_SEAPATROL"; break;
	case MISSION_HEAL: szString = L"MISSION_HEAL"; break;
	case MISSION_SENTRY: szString = L"MISSION_SENTRY"; break;
	case MISSION_AIRLIFT: szString = L"MISSION_AIRLIFT"; break;
	case MISSION_NUKE: szString = L"MISSION_NUKE"; break;
	case MISSION_RECON: szString = L"MISSION_RECON"; break;
	case MISSION_PARADROP: szString = L"MISSION_PARADROP"; break;
	case MISSION_AIRBOMB: szString = L"MISSION_AIRBOMB"; break;
	case MISSION_BOMBARD: szString = L"MISSION_BOMBARD"; break;
	case MISSION_PILLAGE: szString = L"MISSION_PILLAGE"; break;
	case MISSION_SABOTAGE: szString = L"MISSION_SABOTAGE"; break;
	case MISSION_DESTROY: szString = L"MISSION_DESTROY"; break;
	case MISSION_STEAL_PLANS: szString = L"MISSION_STEAL_PLANS"; break;
	case MISSION_FOUND: szString = L"MISSION_FOUND"; break;
	case MISSION_SPREAD: szString = L"MISSION_SPREAD"; break;
	case MISSION_SPREAD_CORPORATION: szString = L"MISSION_SPREAD_CORPORATION"; break;
	case MISSION_JOIN: szString = L"MISSION_JOIN"; break;
	case MISSION_CONSTRUCT: szString = L"MISSION_CONSTRUCT"; break;
	case MISSION_DISCOVER: szString = L"MISSION_DISCOVER"; break;
	case MISSION_HURRY: szString = L"MISSION_HURRY"; break;
	case MISSION_TRADE: szString = L"MISSION_TRADE"; break;
	case MISSION_GREAT_WORK: szString = L"MISSION_GREAT_WORK"; break;
	case MISSION_INFILTRATE: szString = L"MISSION_INFILTRATE"; break;
	case MISSION_GOLDEN_AGE: szString = L"MISSION_GOLDEN_AGE"; break;
	case MISSION_BUILD: szString = L"MISSION_BUILD"; break;
	case MISSION_LEAD: szString = L"MISSION_LEAD"; break;
	case MISSION_ESPIONAGE: szString = L"MISSION_ESPIONAGE"; break;
	case MISSION_DIE_ANIMATION: szString = L"MISSION_DIE_ANIMATION"; break;

	case MISSION_BEGIN_COMBAT: szString = L"MISSION_BEGIN_COMBAT"; break;
	case MISSION_END_COMBAT: szString = L"MISSION_END_COMBAT"; break;
	case MISSION_AIRSTRIKE: szString = L"MISSION_AIRSTRIKE"; break;
	case MISSION_SURRENDER: szString = L"MISSION_SURRENDER"; break;
	case MISSION_CAPTURED: szString = L"MISSION_CAPTURED"; break;
	case MISSION_IDLE: szString = L"MISSION_IDLE"; break;
	case MISSION_DIE: szString = L"MISSION_DIE"; break;
	case MISSION_DAMAGE: szString = L"MISSION_DAMAGE"; break;
	case MISSION_MULTI_SELECT: szString = L"MISSION_MULTI_SELECT"; break;
	case MISSION_MULTI_DESELECT: szString = L"MISSION_MULTI_DESELECT"; break;

	default: szString = CvWString::format(L"UNKOWN_MISSION(%d)", eMissionType); break;
	}
}

void getMissionAIString(CvWString& szString, MissionAITypes eMissionAI)
{
	switch (eMissionAI)
	{
	case NO_MISSIONAI: szString = L"NO_MISSIONAI"; break;

	case MISSIONAI_SHADOW: szString = L"MISSIONAI_SHADOW"; break;
	case MISSIONAI_GROUP: szString = L"MISSIONAI_GROUP"; break;
	case MISSIONAI_LOAD_ASSAULT: szString = L"MISSIONAI_LOAD_ASSAULT"; break;
	case MISSIONAI_LOAD_SETTLER: szString = L"MISSIONAI_LOAD_SETTLER"; break;
	case MISSIONAI_LOAD_SPECIAL: szString = L"MISSIONAI_LOAD_SPECIAL"; break;
	case MISSIONAI_GUARD_CITY: szString = L"MISSIONAI_GUARD_CITY"; break;
	case MISSIONAI_GUARD_BONUS: szString = L"MISSIONAI_GUARD_BONUS"; break;
	case MISSIONAI_GUARD_SPY: szString = L"MISSIONAI_GUARD_SPY"; break;
	case MISSIONAI_ATTACK_SPY: szString = L"MISSIONAI_ATTACK_SPY"; break;
	case MISSIONAI_SPREAD: szString = L"MISSIONAI_SPREAD"; break;
	case MISSIONAI_CONSTRUCT: szString = L"MISSIONAI_CONSTRUCT"; break;
	case MISSIONAI_HURRY: szString = L"MISSIONAI_HURRY"; break;
	case MISSIONAI_GREAT_WORK: szString = L"MISSIONAI_GREAT_WORK"; break;
	case MISSIONAI_EXPLORE: szString = L"MISSIONAI_EXPLORE"; break;
	case MISSIONAI_BLOCKADE: szString = L"MISSIONAI_BLOCKADE"; break;
	case MISSIONAI_PILLAGE: szString = L"MISSIONAI_PILLAGE"; break;
	case MISSIONAI_FOUND: szString = L"MISSIONAI_FOUND"; break;
	case MISSIONAI_BUILD: szString = L"MISSIONAI_BUILD"; break;
	case MISSIONAI_ASSAULT: szString = L"MISSIONAI_ASSAULT"; break;
	case MISSIONAI_CARRIER: szString = L"MISSIONAI_CARRIER"; break;
	case MISSIONAI_PICKUP: szString = L"MISSIONAI_PICKUP"; break;

	default: szString = CvWString::format(L"UNKOWN_MISSION_AI(%d)", eMissionAI); break;
	}
}

void getUnitAIString(CvWString& szString, UnitAITypes eUnitAI)
{
	// note, GC.getUnitAIInfo(eUnitAI).getDescription() is a international friendly way to get string (but it will be longer)
	
	switch (eUnitAI)
	{
	case NO_UNITAI: szString = L"no unitAI"; break;

	case UNITAI_UNKNOWN: szString = L"unknown"; break;
	case UNITAI_ANIMAL: szString = L"animal"; break;
	case UNITAI_SETTLE: szString = L"settle"; break;
	case UNITAI_WORKER: szString = L"worker"; break;
	case UNITAI_ATTACK: szString = L"attack"; break;
	case UNITAI_ATTACK_CITY: szString = L"attack city"; break;
	case UNITAI_COLLATERAL: szString = L"collateral"; break;
	case UNITAI_PILLAGE: szString = L"pillage"; break;
	case UNITAI_RESERVE: szString = L"reserve"; break;
	case UNITAI_COUNTER: szString = L"counter"; break;
	case UNITAI_CITY_DEFENSE: szString = L"city defense"; break;
	case UNITAI_CITY_COUNTER: szString = L"city counter"; break;
	case UNITAI_CITY_SPECIAL: szString = L"city special"; break;
	case UNITAI_EXPLORE: szString = L"explore"; break;
	case UNITAI_MISSIONARY: szString = L"missionary"; break;
	case UNITAI_PROPHET: szString = L"prophet"; break;
	case UNITAI_ARTIST: szString = L"artist"; break;
	case UNITAI_SCIENTIST: szString = L"scientist"; break;
	case UNITAI_GENERAL: szString = L"general"; break;
	case UNITAI_MERCHANT: szString = L"merchant"; break;
	case UNITAI_ENGINEER: szString = L"engineer"; break;
	case UNITAI_SPY: szString = L"spy"; break;
	case UNITAI_ICBM: szString = L"icbm"; break;
	case UNITAI_WORKER_SEA: szString = L"worker sea"; break;
	case UNITAI_ATTACK_SEA: szString = L"attack sea"; break;
	case UNITAI_RESERVE_SEA: szString = L"reserve sea"; break;
	case UNITAI_ESCORT_SEA: szString = L"escort sea"; break;
	case UNITAI_EXPLORE_SEA: szString = L"explore sea"; break;
	case UNITAI_ASSAULT_SEA: szString = L"assault sea"; break;
	case UNITAI_SETTLER_SEA: szString = L"settler sea"; break;
	case UNITAI_MISSIONARY_SEA: szString = L"missionary sea"; break;
	case UNITAI_SPY_SEA: szString = L"spy sea"; break;
	case UNITAI_CARRIER_SEA: szString = L"carrier sea"; break;
	case UNITAI_MISSILE_CARRIER_SEA: szString = L"missile carrier"; break;
	case UNITAI_PIRATE_SEA: szString = L"pirate sea"; break;
	case UNITAI_ATTACK_AIR: szString = L"attack air"; break;
	case UNITAI_DEFENSE_AIR: szString = L"defense air"; break;
	case UNITAI_CARRIER_AIR: szString = L"carrier air"; break;
	case UNITAI_PARADROP: szString = L"paradrop"; break;
	case UNITAI_ATTACK_CITY_LEMMING: szString = L"attack city lemming"; break;

	default: szString = CvWString::format(L"unknown(%d)", eUnitAI); break;
	}
}

/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 13): looks up IMPROVEMENT_RADAR_STATION once and keeps  */
/* it, so the radar rules cost a single number comparison wherever they are checked.             */
/************************************************************************************************/
ImprovementTypes getWW2RadarImprovement()
{
	static int iRadar = -2;
	if (iRadar == -2)
	{
		if (GC.getNumImprovementInfos() == 0)
		{
			return NO_IMPROVEMENT; // XML not loaded yet: look again next time
		}
		iRadar = GC.getInfoTypeForString("IMPROVEMENT_RADAR_STATION", true);
	}
	return (ImprovementTypes)iRadar;
}

/* WWII in the Pacific+ (Tigranes, build 15): PROMOTION_MARCH and PROMOTION_WW2_BOX_DEFENSE, looked */
/* up once (the supply rule asks for them every turn for every unit in a cut-off city).           */
static PromotionTypes lookUpWW2Promotion(int& iCache, const char* szType)
{
	if (iCache == -2)
	{
		if (GC.getNumPromotionInfos() == 0)
		{
			return NO_PROMOTION; // XML not loaded yet: look again next time
		}
		iCache = GC.getInfoTypeForString(szType, true);
	}
	return (PromotionTypes)iCache;
}

PromotionTypes getWW2MarchPromotion()
{
	static int iMarch = -2;
	return lookUpWW2Promotion(iMarch, "PROMOTION_MARCH");
}

PromotionTypes getWW2BoxDefensePromotion()
{
	static int iBox = -2;
	return lookUpWW2Promotion(iBox, "PROMOTION_WW2_BOX_DEFENSE");
}

/* WWII in the Pacific+ (Tigranes, build 15): CIVILIZATION_ENGLAND (the Commonwealth), looked up once. */
CivilizationTypes getWW2EnglandCiv()
{
	static int iEngland = -2;
	if (iEngland == -2)
	{
		if (GC.getNumCivilizationInfos() == 0)
		{
			return NO_CIVILIZATION;
		}
		iEngland = GC.getInfoTypeForString("CIVILIZATION_ENGLAND", true);
	}
	return (CivilizationTypes)iEngland;
}

/* WWII in the Pacific+ (Tigranes, build 13): the same for IMPROVEMENT_FORT. */
ImprovementTypes getWW2FortImprovement()
{
	static int iFort = -2;
	if (iFort == -2)
	{
		if (GC.getNumImprovementInfos() == 0)
		{
			return NO_IMPROVEMENT; // XML not loaded yet: look again next time
		}
		iFort = GC.getInfoTypeForString("IMPROVEMENT_FORT", true);
	}
	return (ImprovementTypes)iFort;
}

/* WWII in the Pacific+ (Tigranes, build 14): Radar Stations and Forts both claim their own tile:  */
/* built on a neutral tile it becomes the builder's, the tile stays with its owner whatever the    */
/* culture around it, a land combat unit that enters it captures it, and culture decides again    */
/* once it is pillaged or destroyed. Two integer compares, no loop.                               */
bool isWW2ClaimImprovement(ImprovementTypes eImprovement)
{
	return (eImprovement != NO_IMPROVEMENT && (eImprovement == getWW2RadarImprovement() || eImprovement == getWW2FortImprovement()));
}

/* WWII in the Pacific+ (Tigranes, build 36; Tigran, 2 Jan 2027: "add requirement for granary, grocer, farm    */
/* improvement and spread of corporation dependent on cereals, like Rice"): Marble is now Phosphate. The key     */
/* BONUS_MARBLE stays, so maps and saves keep working. Granary and Grocer ask for it in the XML.                 */
BonusTypes getWW2PhosphateBonus()
{
	static int iPhosphate = -2;
	if (iPhosphate == -2)
	{
		if (GC.getNumBonusInfos() == 0)
		{
			return NO_BONUS; // XML not loaded yet: look again next time
		}
		iPhosphate = GC.getInfoTypeForString("BONUS_MARBLE", true);
	}
	return (BonusTypes)iPhosphate;
}

/* Farms are fertilized with phosphate: no new Farm without it (CvPlot::canBuild). */
bool isWW2PhosphateImprovement(ImprovementTypes eImprovement)
{
	static int iFarm = -2;
	if (iFarm == -2)
	{
		if (GC.getNumImprovementInfos() == 0)
		{
			return false;
		}
		iFarm = GC.getInfoTypeForString("IMPROVEMENT_FARM", true);
	}
	return (eImprovement != NO_IMPROVEMENT && eImprovement == iFarm);
}

/* A corporation that uses Wheat, Corn or Rice spreads only to a city with phosphate (CvUnit::canSpreadCorporation). */
bool isWW2PhosphateCorporation(CorporationTypes eCorporation)
{
	if (eCorporation == NO_CORPORATION)
	{
		return false;
	}
	static int aiCereal[3] = { -2, -2, -2 };
	if (aiCereal[0] == -2)
	{
		if (GC.getNumBonusInfos() == 0)
		{
			return false;
		}
		aiCereal[0] = GC.getInfoTypeForString("BONUS_WHEAT", true);
		aiCereal[1] = GC.getInfoTypeForString("BONUS_CORN", true);
		aiCereal[2] = GC.getInfoTypeForString("BONUS_RICE", true);
	}
	for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
	{
		int iBonus = GC.getCorporationInfo(eCorporation).getPrereqBonus(i);
		if (iBonus != NO_BONUS && (iBonus == aiCereal[0] || iBonus == aiCereal[1] || iBonus == aiCereal[2]))
		{
			return true;
		}
	}
	return false;
}

/* WWII in the Pacific+ (build 30; Tigran, 20 Dec: "5 % and 10% each"): the percent chance that one air bomb   */
/* destroys a Fort (WW2_FORT_DESTROY_CHANCE, 5) or a Radar Station (WW2_RADAR_DESTROY_CHANCE, 10), whatever the */
/* bomb rate; -1 for any other improvement, which keeps the bomb rate against air bomb defense roll.             */
int getWW2AirBombDestroyChance(ImprovementTypes eImprovement)
{
	if (eImprovement == NO_IMPROVEMENT)
	{
		return -1;
	}
	int iChance = -1;
	if (eImprovement == getWW2FortImprovement())
	{
		iChance = 5;
		GC.getDefinesVarSystem()->GetValue("WW2_FORT_DESTROY_CHANCE", iChance);
	}
	else if (eImprovement == getWW2RadarImprovement())
	{
		iChance = 10;
		GC.getDefinesVarSystem()->GetValue("WW2_RADAR_DESTROY_CHANCE", iChance);
	}
	else
	{
		return -1;
	}
	return std::max(0, std::min(100, iChance));
}

/* WWII in the Pacific+ (Tigranes, build 17): a Fort or Radar Station held by eHolder goes to the      */
/* nearest city of eHolder, a teammate or eHolder's master among the 21 tiles of the fat cross around */
/* it (eHolder's own city wins a tie). No such city: eHolder keeps it. 21 tiles, no other loop.       */
PlayerTypes getWW2ClaimHandover(const CvPlot* pPlot, PlayerTypes eHolder)
{
	if (pPlot == NULL || eHolder == NO_PLAYER)
	{
		return eHolder;
	}
	TeamTypes eHolderTeam = GET_PLAYER(eHolder).getTeam();
	PlayerTypes eBest = eHolder;
	int iBestPriority = MAX_INT;
	for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
	{
		CvPlot* pLoopPlot = plotCity(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iI);
		if (pLoopPlot == NULL)
		{
			continue;
		}
		CvCity* pLoopCity = pLoopPlot->getPlotCity();
		if (pLoopCity == NULL)
		{
			continue;
		}
		PlayerTypes eCityOwner = pLoopCity->getOwnerINLINE();
		TeamTypes eCityTeam = pLoopCity->getTeam();
		if (eCityOwner != eHolder && eCityTeam != eHolderTeam && !GET_TEAM(eHolderTeam).isVassal(eCityTeam))
		{
			continue;
		}
		int iPriority = GC.getCityPlotPriority()[iI];
		if (iPriority < iBestPriority || (iPriority == iBestPriority && eCityOwner == eHolder))
		{
			iBestPriority = iPriority;
			eBest = eCityOwner;
		}
	}
	return eBest;
}

/* WWII in the Pacific+ (Tigranes, build 19): when eNewOwner conquers a city from eOldOwner, every   */
/* EMPTY Fort and Radar Station in that city's fat cross goes to eNewOwner, whether its holder is an  */
/* enemy of eNewOwner or an ally against eOldOwner who is not on eNewOwner's team (the Soviets taking */
/* a Japanese city get the American Forts around it). A Fort or Radar Station with a unit of its      */
/* holder's team on it stays (Bataan). Teammates, masters and vassals of eNewOwner keep theirs.        */
/* 21 tiles, once per captured city.                                                                  */
void doWW2CityCaptureClaims(const CvPlot* pCityPlot, PlayerTypes eNewOwner, PlayerTypes eOldOwner)
{
	if (pCityPlot == NULL || eNewOwner == NO_PLAYER)
	{
		return;
	}
	TeamTypes eNewTeam = GET_PLAYER(eNewOwner).getTeam();
	TeamTypes eOldTeam = (eOldOwner != NO_PLAYER) ? GET_PLAYER(eOldOwner).getTeam() : NO_TEAM;
	for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
	{
		CvPlot* pLoopPlot = plotCity(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), iI);
		if (pLoopPlot == NULL || pLoopPlot->isCity() || !pLoopPlot->isOwned() || !isWW2ClaimImprovement(pLoopPlot->getImprovementType()))
		{
			continue;
		}
		PlayerTypes eHolder = pLoopPlot->getOwnerINLINE();
		TeamTypes eHolderTeam = pLoopPlot->getTeam();
		if (eHolder == eNewOwner || eHolderTeam == eNewTeam || GET_TEAM(eHolderTeam).isVassal(eNewTeam) || GET_TEAM(eNewTeam).isVassal(eHolderTeam))
		{
			continue;
		}
		bool bEnemyOfNew = GET_TEAM(eHolderTeam).isAtWar(eNewTeam);
		bool bAllyAgainstOld = (eOldTeam != NO_TEAM && GET_TEAM(eHolderTeam).isAtWar(eOldTeam));
		if (!bEnemyOfNew && !bAllyAgainstOld)
		{
			continue; // a neutral's Fort stays where it is
		}
		bool bOccupied = false;
		CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit->getTeam() == eHolderTeam)
			{
				bOccupied = true;
				break;
			}
		}
		if (bOccupied)
		{
			continue;
		}
		pLoopPlot->setOwner(eNewOwner, false, true);
		gDLL->getInterfaceIFace()->addMessage(eHolder, false, GC.getEVENT_MESSAGE_TIME(), gDLL->getText(pLoopPlot->getImprovementType() == getWW2RadarImprovement() ? "TXT_KEY_WW2_RADAR_LOST" : "TXT_KEY_WW2_FORT_LOST"), "AS2D_CULTUREFLIP", MESSAGE_TYPE_INFO, GC.getImprovementInfo(pLoopPlot->getImprovementType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), true, true);
	}
}

/* WWII in the Pacific+ (Tigranes, build 36; Tigran, 29 Dec 2026: "empty forts and radar stations of   */
/* one civ surrounded by culture of another civ on all sides must change hands. But keeping military   */
/* bases looks cool"): once a turn an EMPTY Fort or Radar Station goes to the nation whose land         */
/* encloses it. Enclosed: every tile around it belongs to one other team, at least 5 of them; neutral   */
/* water and the holder's own Forts and Radar Stations next door don't count. Any unit of the holder's  */
/* team on the tile, a plane too, keeps it. Masters and vassals keep theirs among each other. One pass  */
/* over the map, only Fort and Radar tiles do any work.                                                 */
void doWW2EnclosedClaims()
{
	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); ++iI)
	{
		CvPlot* pPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
		if (!isWW2ClaimImprovement(pPlot->getImprovementType()) || !pPlot->isOwned() || pPlot->isCity())
		{
			continue;
		}
		PlayerTypes eHolder = pPlot->getOwnerINLINE();
		TeamTypes eHolderTeam = pPlot->getTeam();
		TeamTypes eAround = NO_TEAM;
		int aiTiles[MAX_PLAYERS];
		for (int iP = 0; iP < MAX_PLAYERS; ++iP)
		{
			aiTiles[iP] = 0;
		}
		int iAround = 0;
		bool bEnclosed = true;
		for (int iD = 0; iD < NUM_DIRECTION_TYPES && bEnclosed; ++iD)
		{
			CvPlot* pNext = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iD);
			if (pNext == NULL)
			{
				continue;
			}
			if (!pNext->isOwned())
			{
				bEnclosed = pNext->isWater();
				continue;
			}
			TeamTypes eNextTeam = pNext->getTeam();
			if (eNextTeam == eHolderTeam)
			{
				bEnclosed = (!pNext->isCity() && isWW2ClaimImprovement(pNext->getImprovementType()));
				continue;
			}
			if (eAround == NO_TEAM)
			{
				eAround = eNextTeam;
			}
			if (eNextTeam != eAround)
			{
				bEnclosed = false;
				continue;
			}
			++aiTiles[pNext->getOwnerINLINE()];
			++iAround;
		}
		if (!bEnclosed || eAround == NO_TEAM || iAround < 5 || GET_TEAM(eAround).isBarbarian()
			|| GET_TEAM(eHolderTeam).isVassal(eAround) || GET_TEAM(eAround).isVassal(eHolderTeam))
		{
			continue;
		}
		bool bOccupied = false;
		CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit->getTeam() == eHolderTeam)
			{
				bOccupied = true;
				break;
			}
		}
		if (bOccupied)
		{
			continue;
		}
		PlayerTypes eNew = NO_PLAYER;
		for (int iP = 0; iP < MAX_PLAYERS; ++iP)
		{
			if (aiTiles[iP] > 0 && (eNew == NO_PLAYER || aiTiles[iP] > aiTiles[eNew]))
			{
				eNew = (PlayerTypes)iP;
			}
		}
		if (eNew == NO_PLAYER || !GET_PLAYER(eNew).isAlive())
		{
			continue;
		}
		pPlot->setOwner(eNew, false, true);
		CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_CLAIM_ENCLOSED", GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide(), GET_PLAYER(eHolder).getCivilizationShortDescriptionKey(), GET_PLAYER(eNew).getCivilizationShortDescriptionKey());
		gDLL->getInterfaceIFace()->addMessage(eHolder, false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_CULTUREFLIP", MESSAGE_TYPE_INFO, GC.getImprovementInfo(pPlot->getImprovementType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		gDLL->getInterfaceIFace()->addMessage(eNew, false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_CULTUREEXPANDS", MESSAGE_TYPE_INFO, GC.getImprovementInfo(pPlot->getImprovementType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		CvString szLine;
		szLine.Format("Turn %d: empty %S at (%d,%d) enclosed by %d tiles: %S gives it to %S\n", GC.getGameINLINE().getGameTurn(), GC.getImprovementInfo(pPlot->getImprovementType()).getDescription(),
			pPlot->getX_INLINE(), pPlot->getY_INLINE(), iAround, GET_PLAYER(eHolder).getCivilizationShortDescription(), GET_PLAYER(eNew).getCivilizationShortDescription());
		gDLL->logMsg("WW2_Forts.log", szLine);
	}
}

/* WWII in the Pacific+ (Tigranes, build 17): run once at the first turn after a load, so saves made   */
/* before build 17 lose their patchwork of vassal and teammate Forts and Radar Stations. One pass over */
/* the map; only Fort and Radar tiles do any work.                                                    */
void doWW2ClaimOwnerPass()
{
	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); ++iI)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
		if (pLoopPlot->isOwned() && !pLoopPlot->isCity() && isWW2ClaimImprovement(pLoopPlot->getImprovementType()))
		{
			pLoopPlot->updateCulture(true, true);
		}
	}
}

/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 13): radar contacts seen during the enemy's turn.        */
/* Each time a ship or plane enters a tile, the tiles within WW2_RADAR_RANGE of it are checked    */
/* for any nation's Radar Station at war with the unit's nation (9 tiles at range 1). If one     */
/* is found and the unit is not hidden from that nation, the contact is remembered: station      */
/* owner, tile, ship or plane, and the unit itself, so a unit passing the same tile twice counts */
/* once. When that nation's turn begins its contacts are turned into signs (human nations) or    */
/* simply forgotten (AI nations). Taking control of a nation with the debug player switch shows  */
/* its contacts at once, so a test can watch an AI nation's stations.                           */
/* Land units leave at the first check. Nothing here loops over the whole map.                   */
/* Build 14: the record is saved with the game (CvGame save flag 3), so a PBEM turn file or a    */
/* hotseat save made during another nation's turn keeps it.                                      */
/************************************************************************************************/
typedef std::pair<int, std::pair<int, int> > WW2RadarKey;	// ((player, tile, ship?), (unit owner, unit id))
static std::set<WW2RadarKey> s_aWW2RadarContacts;
static const int WW2_RADAR_PLAYER_SPAN = 0x200000;	// tiles (under 2^20) * 2 for ship or plane

int getWW2RadarRange()
{
	static int iRange = -1;
	if (iRange < 0)
	{
		int iValue = 1;
		GC.getDefinesVarSystem()->GetValue("WW2_RADAR_RANGE", iValue);
		iRange = std::max(0, std::min(3, iValue));
	}
	return iRange;
}

// Build 14 fix: radar never sees a unit with an invisibility type (submarines, even when a destroyer has
// found them) or one that is always invisible. It does see planes that took off from a carrier: the old
// test (CvUnit::isInvisible) treated every plane aboard a carrier as hidden cargo, so carrier raids left no dots.
bool isWW2RadarBlind(const CvUnit* pUnit)
{
	return (pUnit->alwaysInvisible() || pUnit->getInvisibleType() != NO_INVISIBLE);
}

void noteWW2RadarContact(PlayerTypes eRadarPlayer, int iPlotIndex, const CvUnit* pUnit)
{
	bool bShip = (pUnit->getDomainType() == DOMAIN_SEA && !pUnit->isCargo());
	if (!bShip && pUnit->getDomainType() != DOMAIN_AIR)
	{
		return;
	}
	int iKey = eRadarPlayer * WW2_RADAR_PLAYER_SPAN + iPlotIndex * 2 + (bShip ? 1 : 0);
	s_aWW2RadarContacts.insert(WW2RadarKey(iKey, std::pair<int, int>(pUnit->getOwnerINLINE(), pUnit->getID())));
}

void recordWW2RadarContact(const CvUnit* pUnit, const CvPlot* pPlot)
{
	if (pUnit == NULL || pPlot == NULL)
	{
		return;
	}
	DomainTypes eDomain = pUnit->getDomainType();
	if (eDomain != DOMAIN_AIR && (eDomain != DOMAIN_SEA || pUnit->isCargo()))
	{
		return;
	}
	ImprovementTypes eRadar = getWW2RadarImprovement();
	if (eRadar == NO_IMPROVEMENT)
	{
		return;
	}

	int iRange = getWW2RadarRange();
	int iPlotIndex = GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());
	for (int iDX = -iRange; iDX <= iRange; ++iDX)
	{
		for (int iDY = -iRange; iDY <= iRange; ++iDY)
		{
			CvPlot* pStation = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
			if (pStation == NULL || pStation->getImprovementType() != eRadar || !pStation->isOwned())
			{
				continue;
			}
			PlayerTypes eRadarPlayer = pStation->getOwnerINLINE();
			TeamTypes eRadarTeam = pStation->getTeam();
			if (!GET_TEAM(eRadarTeam).isAtWar(pUnit->getTeam()) || isWW2RadarBlind(pUnit))
			{
				continue;
			}
			noteWW2RadarContact(eRadarPlayer, iPlotIndex, pUnit);
		}
	}
}

// eSeenBy: a contact whose ship or plane still stands on that tile, in plain sight of that team, is left out:
// the player sees it already, so a sign there would tell nothing. Contacts that moved on, or stand in fog, stay.
void takeWW2RadarContacts(PlayerTypes eRadarPlayer, std::vector<int>& aiContacts, TeamTypes eSeenBy)
{
	std::set<WW2RadarKey>::iterator itBegin = s_aWW2RadarContacts.lower_bound(WW2RadarKey(eRadarPlayer * WW2_RADAR_PLAYER_SPAN, std::pair<int, int>(-1, -1)));
	std::set<WW2RadarKey>::iterator itEnd = s_aWW2RadarContacts.lower_bound(WW2RadarKey((eRadarPlayer + 1) * WW2_RADAR_PLAYER_SPAN, std::pair<int, int>(-1, -1)));

	int iCurrentPlot = -1;
	int iShips = 0;
	int iPlanes = 0;
	for (std::set<WW2RadarKey>::iterator it = itBegin; it != itEnd; ++it)
	{
		int iLocal = it->first - eRadarPlayer * WW2_RADAR_PLAYER_SPAN;
		int iPlot = iLocal / 2;
		if (iPlot != iCurrentPlot)
		{
			if (iCurrentPlot >= 0 && iShips + iPlanes > 0)
			{
				aiContacts.push_back(iCurrentPlot * 16 + iShips * 4 + iPlanes);
			}
			iCurrentPlot = iPlot;
			iShips = 0;
			iPlanes = 0;
		}
		if (eSeenBy != NO_TEAM && it->second.first >= 0 && it->second.first < MAX_PLAYERS)
		{
			CvUnit* pSeen = GET_PLAYER((PlayerTypes)it->second.first).getUnit(it->second.second);
			if (pSeen != NULL && pSeen->plot() != NULL && GC.getMapINLINE().plotNumINLINE(pSeen->getX_INLINE(), pSeen->getY_INLINE()) == iPlot
				&& pSeen->plot()->isVisible(eSeenBy, false))
			{
				continue;
			}
		}
		if (iLocal % 2 == 1)
		{
			iShips = std::min(3, iShips + 1);
		}
		else
		{
			iPlanes = std::min(3, iPlanes + 1);
		}
	}
	if (iCurrentPlot >= 0 && iShips + iPlanes > 0)
	{
		aiContacts.push_back(iCurrentPlot * 16 + iShips * 4 + iPlanes);
	}
	s_aWW2RadarContacts.erase(itBegin, itEnd);
}

void clearWW2RadarContacts()
{
	s_aWW2RadarContacts.clear();
}

// WWII in the Pacific+ (Tigranes, build 14): the contacts noted but not yet shown are saved with the game.
// Three numbers per contact; the list only holds what passed the stations since their owners' last turn.
void readWW2RadarContacts(FDataStreamBase* pStream)
{
	s_aWW2RadarContacts.clear();
	int iSize = 0;
	pStream->Read(&iSize);
	for (int iI = 0; iI < iSize; iI++)
	{
		int iKey = 0;
		int iOwner = 0;
		int iID = 0;
		pStream->Read(&iKey);
		pStream->Read(&iOwner);
		pStream->Read(&iID);
		s_aWW2RadarContacts.insert(WW2RadarKey(iKey, std::pair<int, int>(iOwner, iID)));
	}
}

void writeWW2RadarContacts(FDataStreamBase* pStream)
{
	int iSize = (int)s_aWW2RadarContacts.size();
	pStream->Write(iSize);
	for (std::set<WW2RadarKey>::const_iterator it = s_aWW2RadarContacts.begin(); it != s_aWW2RadarContacts.end(); ++it)
	{
		pStream->Write(it->first);
		pStream->Write(it->second.first);
		pStream->Write(it->second.second);
	}
}

// WWII in the Pacific+ (Tigranes, build 13; Forts too since build 14): a Radar Station or Fort placed
// on the scenario map on a tile that no culture reaches belongs to the owner of the nearest city within 3 tiles.
// Runs once when a new game starts: one pass over the map, 49 tiles checked per station or Fort.
void assignWW2RadarStartOwners()
{
	CvMap& kMap = GC.getMapINLINE();
	for (int iI = 0; iI < kMap.numPlotsINLINE(); iI++)
	{
		CvPlot* pPlot = kMap.plotByIndexINLINE(iI);
		if (!isWW2ClaimImprovement(pPlot->getImprovementType()) || pPlot->isOwned())
		{
			continue;
		}

		PlayerTypes eBestOwner = NO_PLAYER;
		int iBestDistance = MAX_INT;
		for (int iDX = -3; iDX <= 3; iDX++)
		{
			for (int iDY = -3; iDY <= 3; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
				if (pLoopPlot != NULL && pLoopPlot->isCity())
				{
					int iDistance = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
					if (iDistance < iBestDistance)
					{
						iBestDistance = iDistance;
						eBestOwner = pLoopPlot->getOwnerINLINE();
					}
				}
			}
		}

		if (eBestOwner != NO_PLAYER)
		{
			pPlot->setOwner(eBestOwner, false, false);
		}
	}
}

/************************************************************************************************/
/* WWII in the Pacific+ (Tigranes, build 14): Aerial Mining                                     */
/* A minefield is one of five sea features, FEATURE_WW2_MINES_1 to FEATURE_WW2_MINES_5; the     */
/* feature's number is the number of mines left on the tile, so the art changes as mines are    */
/* laid or swept. The team that laid them is kept per tile here and saved with the game.        */
/* Mines only harm teams at war with that team: their ships take damage on entering the tile and */
/* at the start of each of their turns there, and their cities cannot work the tile or trade    */
/* across it (blockade). Damage is applied after the move that caused it, never in the middle   */
/* of one (killing a unit while its group is still moving is not safe).                         */
/* Performance: every check starts with a feature test (a few integer compares); the per-tile   */
/* map is only read on mined tiles. Plot groups are rebuilt only when a tile becomes mined or   */
/* is swept clear, not on every mine.                                                           */
/************************************************************************************************/
static bool isWW2MerchantShip(UnitTypes eUnit);
static std::map<int, int> g_aiWW2MineTeam;		// plot index -> team that laid the mines
static std::vector<std::pair<IDInfo, int> > g_aWW2MineStrikes;	// ships to hit, with the plot index they were hit on

static int getWW2MineDefine(const char* szName, int iDefault)
{
	int iValue = iDefault;
	GC.getDefinesVarSystem()->GetValue(szName, iValue);
	return iValue;
}

FeatureTypes getWW2MineFeature(int iCount)
{
	static FeatureTypes aeFeature[WW2_MAX_MINES + 1];
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		aeFeature[0] = NO_FEATURE;
		for (int iI = 1; iI <= WW2_MAX_MINES; iI++)
		{
			CvString szType;
			szType.Format("FEATURE_WW2_MINES_%d", iI);
			aeFeature[iI] = (FeatureTypes)GC.getInfoTypeForString(szType.GetCString(), true);
		}
		bLookedUp = true;
	}
	if (iCount < 0 || iCount > WW2_MAX_MINES)
	{
		return NO_FEATURE;
	}
	return aeFeature[iCount];
}

int getWW2MineCount(const CvPlot* pPlot)
{
	FeatureTypes eFeature = pPlot->getFeatureType();
	if (eFeature == NO_FEATURE)
	{
		return 0;
	}
	for (int iI = 1; iI <= WW2_MAX_MINES; iI++)
	{
		if (eFeature == getWW2MineFeature(iI))
		{
			return iI;
		}
	}
	return 0;
}

TeamTypes getWW2MineTeam(const CvPlot* pPlot)
{
	if (getWW2MineCount(pPlot) <= 0)
	{
		return NO_TEAM;
	}
	std::map<int, int>::const_iterator it = g_aiWW2MineTeam.find(GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE()));
	if (it == g_aiWW2MineTeam.end())
	{
		return NO_TEAM;		// placed in the World Builder: harmless, but can be swept
	}
	return (TeamTypes)it->second;
}

bool isWW2MinedAgainst(const CvPlot* pPlot, TeamTypes eTeam)
{
	if (eTeam == NO_TEAM || getWW2MineCount(pPlot) <= 0)
	{
		return false;
	}
	TeamTypes eLayer = getWW2MineTeam(pPlot);
	return (eLayer != NO_TEAM && eLayer != eTeam && atWar(eLayer, eTeam));
}

// WWII in the Pacific+ (Tigranes, build 30): an enemy minefield the team knows about. A minefield is a feature, and the
// game draws a tile's current features on every tile the team has explored (it keeps no "last seen" feature, as it does
// for improvements), so a human player sees the minefield there too; the AI is told nothing more than that.
// Cheapest test first: almost every tile fails the feature test and is never looked up further.
bool isWW2KnownMinedAgainst(const CvPlot* pPlot, TeamTypes eTeam)
{
	if (eTeam == NO_TEAM || getWW2MineCount(pPlot) <= 0 || !pPlot->isRevealed(eTeam, false))
	{
		return false;
	}
	return isWW2MinedAgainst(pPlot, eTeam);
}

// WWII in the Pacific+ (Tigranes, build 30, Tigran 21 Dec 2026: "teach them to wisen up"): the extra path cost of a
// ship group entering a known enemy minefield, for every player's go-to paths, human or AI. It is a cost and never a
// ban: a path through the minefield is still found when no way around it exists, so no unit can be left without a path
// or loop over it. The cost is worth a detour of WW2_MINE_PATH_COST_* moves, by the most vulnerable ship in the group:
// a merchant ship (Work Boat) sinks, so it goes far around; a group of destroyers only takes 10% and can sweep.
// Build 34: other ships take 10% for each mine on the tile, so their cost is WW2_MINE_PATH_COST (4) moves for each mine,
// at most the merchant ship's (1 mine 4, 3 mines 12, 5 mines 20; was 6 for any count). Cost: on a tile without a
// minefield, one domain test and one feature test.
int getWW2MinePathCost(const CvSelectionGroup* pGroup, const CvPlot* pToPlot)
{
	if (pGroup == NULL || pGroup->getDomainType() != DOMAIN_SEA || getWW2MineCount(pToPlot) <= 0)
	{
		return 0;
	}
	if (!isWW2KnownMinedAgainst(pToPlot, pGroup->getHeadTeam()))
	{
		return 0;
	}
	static int iMerchantMoves = -1, iShipMoves = -1, iSweeperMoves = -1;
	if (iMerchantMoves < 0)
	{
		iMerchantMoves = std::max(0, getWW2MineDefine("WW2_MINE_PATH_COST_MERCHANT", 20));
		iShipMoves = std::max(0, getWW2MineDefine("WW2_MINE_PATH_COST", 6));
		iSweeperMoves = std::max(0, getWW2MineDefine("WW2_MINE_PATH_COST_DESTROYER", 2));
	}
	int iMoves = 0;
	int iShipCost = std::min(iMerchantMoves, iShipMoves * getWW2MineCount(pToPlot)); // build 34: per mine
	CLLNode<IDInfo>* pUnitNode = pGroup->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pGroup->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL)
		{
			continue;
		}
		if (isWW2MerchantShip(pLoopUnit->getUnitType()))
		{
			iMoves = std::max(iMoves, iMerchantMoves);
			break;
		}
		iMoves = std::max(iMoves, isWW2MineSweeper(pLoopUnit->getUnitType()) ? iSweeperMoves : iShipCost);
	}
	return PATH_MOVEMENT_WEIGHT * GC.getMOVE_DENOMINATOR() * iMoves;
}

void setWW2Mines(CvPlot* pPlot, int iCount, TeamTypes eTeam)
{
	iCount = range(iCount, 0, WW2_MAX_MINES);
	int iOldCount = getWW2MineCount(pPlot);
	int iIndex = GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE());

	if (iCount > 0)
	{
		g_aiWW2MineTeam[iIndex] = (int)eTeam;
	}
	else
	{
		g_aiWW2MineTeam.erase(iIndex);
	}

	if (iCount != iOldCount)
	{
		pPlot->setFeatureType(getWW2MineFeature(iCount));
	}

	// A city working a tile its team may no longer work drops it at once.
	CvCity* pWorkingCity = pPlot->getWorkingCity();
	if (pWorkingCity != NULL)
	{
		int iCityPlot = pWorkingCity->getCityPlotIndex(pPlot);
		if (iCityPlot != -1)
		{
			pWorkingCity->verifyWorkingPlot(iCityPlot);
		}
		pWorkingCity->AI_setAssignWorkDirty(true);
	}

	// The blockade only starts or ends when the tile becomes mined or is swept clear.
	if ((iOldCount > 0) != (iCount > 0))
	{
		gDLL->getInterfaceIFace()->setDirty(BlockadedPlots_DIRTY_BIT, true);
		GC.getGameINLINE().updatePlotGroups();
	}
}

bool isWW2MineSweeper(UnitTypes eUnit)
{
	static UnitClassTypes eDestroyer = NO_UNITCLASS;
	static UnitClassTypes eDestroyer2 = NO_UNITCLASS;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eDestroyer = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_DESTROYER", true);
		eDestroyer2 = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_DESTROYER_2", true);
		bLookedUp = true;
	}
	if (eUnit == NO_UNIT)
	{
		return false;
	}
	UnitClassTypes eClass = (UnitClassTypes)GC.getUnitInfo(eUnit).getUnitClassType();
	return (eClass != NO_UNITCLASS && (eClass == eDestroyer || eClass == eDestroyer2));
}

static bool isWW2MerchantShip(UnitTypes eUnit)
{
	static UnitClassTypes eMerchant = NO_UNITCLASS;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eMerchant = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_WORKBOAT", true);
		bLookedUp = true;
	}
	return (eMerchant != NO_UNITCLASS && GC.getUnitInfo(eUnit).getUnitClassType() == eMerchant);
}

TechTypes getWW2AerialMiningTech()
{
	static TechTypes eTech = NO_TECH;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eTech = (TechTypes)GC.getInfoTypeForString("TECH_WW2_AERIAL_MINING", true);
		bLookedUp = true;
	}
	return eTech;
}

// WWII in the Pacific+ (Tigranes, build 30): the Transport and the German transport (Hilfskreuzer) lay mines
// from the start, one a turn on their own tile while carrying nothing. The Liberty Ship shares the Transport's
// unit class, so the test is by unit type.
bool isWW2NavalMineLayer(UnitTypes eUnit)
{
	static UnitTypes eTransport = NO_UNIT;
	static UnitTypes eGermanTransport = NO_UNIT;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eTransport = (UnitTypes)GC.getInfoTypeForString("UNIT_TRANSPORT", true);
		eGermanTransport = (UnitTypes)GC.getInfoTypeForString("UNIT_GERMAN_TRANSPORT", true);
		bLookedUp = true;
	}
	return (eUnit != NO_UNIT && (eUnit == eTransport || eUnit == eGermanTransport));
}

// WWII in the Pacific+ (Tigranes, build 30): the raiders. Every Hilfskreuzer (UNIT_GERMAN_TRANSPORT) and every
// Submarine I or II of any nation (Tigran, 21 Dec 2026: "Submarines I and II must be pirates across the board"), the
// Monsun U-boats included; not the I-400 (its own class, it sails with fleets and flies PX Sakusen) and not the
// Ko-hyoteki. An AI raider raids alone (CvUnitAI::AI_ww2RaiderMove), stays out of task forces, and every raider is
// logged in Logs/WW2_Raiders.log. Integer checks only.
bool isWW2Raider(const CvUnit* pUnit)
{
	static UnitTypes eHilfskreuzer = NO_UNIT;
	static UnitClassTypes eSub1 = NO_UNITCLASS;
	static UnitClassTypes eSub2 = NO_UNITCLASS;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eHilfskreuzer = (UnitTypes)GC.getInfoTypeForString("UNIT_GERMAN_TRANSPORT", true);
		eSub1 = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_SUBMARINE", true);
		eSub2 = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_SUBMARINE_2", true);
		bLookedUp = true;
	}
	if (pUnit == NULL || pUnit->getDomainType() != DOMAIN_SEA)
	{
		return false;
	}
	if (eHilfskreuzer != NO_UNIT && pUnit->getUnitType() == eHilfskreuzer)
	{
		return true;
	}
	UnitClassTypes eClass = pUnit->getUnitClassType();
	return (eClass != NO_UNITCLASS && (eClass == eSub1 || eClass == eSub2));
}

// "turn 45 | Komet (Hilfskreuzer) | player 0 Japan | at 12,57 | <what>"
void logWW2Raider(const CvUnit* pUnit, const char* szWhat)
{
	if (pUnit == NULL || szWhat == NULL)
	{
		return;
	}
	CvWString szName = pUnit->getName();
	CvString szLine;
	szLine.Format("turn %d | %S | player %d %S | at %d,%d | %s\n", GC.getGameINLINE().getGameTurn(), szName.GetCString(),
		(int)pUnit->getOwnerINLINE(), GET_PLAYER(pUnit->getOwnerINLINE()).getCivilizationShortDescription(),
		pUnit->getX_INLINE(), pUnit->getY_INLINE(), szWhat);
	gDLL->logMsg("WW2_Raiders.log", szLine);
}

// Mines one mission drops: heavy bombers 5, bombers 3, torpedo bombers 2, every other plane 0;
// a naval mine layer (build 30) 1.
int getWW2MinesPerMission(UnitTypes eUnit)
{
	static UnitClassTypes eHeavy = NO_UNITCLASS, eBomber = NO_UNITCLASS, eTorpedo = NO_UNITCLASS, eTorpedo2 = NO_UNITCLASS;
	static bool bLookedUp = false;
	if (!bLookedUp)
	{
		eHeavy = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_HEAVY_BOMBER", true);
		eBomber = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_BOMBER", true);
		eTorpedo = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_TORPEDO_BOMBER", true);
		eTorpedo2 = (UnitClassTypes)GC.getInfoTypeForString("UNITCLASS_TORPEDO_BOMBER_II", true);
		bLookedUp = true;
	}
	if (eUnit == NO_UNIT)
	{
		return 0;
	}
	if (isWW2NavalMineLayer(eUnit))
	{
		return getWW2MineDefine("WW2_MINES_SHIP", 1);
	}
	UnitClassTypes eClass = (UnitClassTypes)GC.getUnitInfo(eUnit).getUnitClassType();
	if (eClass == NO_UNITCLASS)
	{
		return 0;
	}
	if (eClass == eHeavy)
	{
		return getWW2MineDefine("WW2_MINES_HEAVY_BOMBER", 5);
	}
	if (eClass == eBomber)
	{
		return getWW2MineDefine("WW2_MINES_BOMBER", 3);
	}
	if (eClass == eTorpedo || eClass == eTorpedo2)
	{
		return getWW2MineDefine("WW2_MINES_TORPEDO_BOMBER", 2);
	}
	return 0;
}

// Called when a ship enters a mined tile (bEntering) or starts its turn on one; the hit is applied later.
void noteWW2MineStrike(const CvUnit* pUnit)
{
	if (pUnit == NULL || pUnit->getDomainType() != DOMAIN_SEA || pUnit->isDead())
	{
		return;
	}
	CvPlot* pPlot = pUnit->plot();
	if (pPlot == NULL || !isWW2MinedAgainst(pPlot, pUnit->getTeam()))
	{
		return;
	}
	g_aWW2MineStrikes.push_back(std::make_pair(pUnit->getIDInfo(), GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE())));
}

// Applies the noted hits. Each hit is used once (the list is emptied first), so this cannot loop.
void applyWW2MineStrikes()
{
	if (g_aWW2MineStrikes.empty())
	{
		return;
	}
	std::vector<std::pair<IDInfo, int> > aStrikes;
	aStrikes.swap(g_aWW2MineStrikes);

	CvWString szBuffer;
	for (uint iI = 0; iI < aStrikes.size(); iI++)
	{
		CvUnit* pUnit = ::getUnit(aStrikes[iI].first);
		if (pUnit == NULL || pUnit->isDead())
		{
			continue;
		}
		CvPlot* pPlot = pUnit->plot();
		if (pPlot == NULL || GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE()) != aStrikes[iI].second)
		{
			continue;
		}
		if (!isWW2MinedAgainst(pPlot, pUnit->getTeam()))
		{
			continue;
		}
		TeamTypes eLayer = getWW2MineTeam(pPlot);
		PlayerTypes eLayerPlayer = GET_TEAM(eLayer).getLeaderID();

		int iDamage;
		if (isWW2MerchantShip(pUnit->getUnitType()))
		{
			// build 30 (Tigran 21 Dec 2026): a Merchant Ship (Work Boat) has a WW2_MINE_MERCHANT_LUCK percent chance to
			// slip through untouched; otherwise it sinks. One synced roll per hit, so PBEM and hotseat games stay in step.
			int iLuck = getWW2MineDefine("WW2_MINE_MERCHANT_LUCK", 20);
			if (iLuck > 0 && GC.getGameINLINE().getSorenRandNum(100, "WW2 merchant mine luck") < iLuck)
			{
				CvString szDetail;
				szDetail.Format("damage 0 | health %d of %d | luck %d%% | laid by %s", pUnit->currHitPoints(), pUnit->maxHitPoints(),
					iLuck, getWW2MineLogTeam(eLayer).GetCString());
				logWW2Mines(getWW2MineLogHead("lucky", pUnit, pPlot), szDetail);
				szBuffer = gDLL->getText("TXT_KEY_WW2_MINE_LUCKY", pUnit->getWW2LogName().GetCString());
				gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_YELLOW"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
				continue;
			}
			iDamage = pUnit->maxHitPoints();	// otherwise a Merchant Ship never survives a minefield
		}
		else
		{
			// build 34 (Tigran, 27 Dec 2026: "Add 20% luck to all across the board, even destroyers. For all ships except both
			// destroyer classes and merchant ships, If unlucky ,One mine now gives 10% flat damage from full health numbers,
			// 2 -- 20% , 3-30%, etc. ... Destroyers follow same old rules of taking 10% regardless of of number of mines but
			// now with 80%."): every other ship has a WW2_MINE_LUCK percent chance to slip through each hit (one synced roll,
			// as for Merchant Ships). Unlucky, a destroyer (both classes) loses WW2_MINE_DAMAGE_DESTROYER (10) points of its
			// 100 whatever the mines on the tile; any other ship WW2_MINE_DAMAGE (10) for each mine on the tile (1 to 5, the
			// minefield's number; hits use no mines up). So a ship with 10 points left sinks 80% of the time.
			int iLuck = getWW2MineDefine("WW2_MINE_LUCK", 20);
			if (iLuck > 0 && GC.getGameINLINE().getSorenRandNum(100, "WW2 mine luck") < iLuck)
			{
				CvString szDetail;
				szDetail.Format("damage 0 | health %d of %d | luck %d%% | laid by %s", pUnit->currHitPoints(), pUnit->maxHitPoints(),
					iLuck, getWW2MineLogTeam(eLayer).GetCString());
				logWW2Mines(getWW2MineLogHead("lucky", pUnit, pPlot), szDetail);
				szBuffer = gDLL->getText("TXT_KEY_WW2_MINE_LUCKY", pUnit->getWW2LogName().GetCString());
				gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_YELLOW"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
				continue;
			}
			if (isWW2MineSweeper(pUnit->getUnitType()))
			{
				iDamage = getWW2MineDefine("WW2_MINE_DAMAGE_DESTROYER", 10);
			}
			else
			{
				iDamage = getWW2MineDefine("WW2_MINE_DAMAGE", 10) * std::max(1, getWW2MineCount(pPlot));
			}
		}
		int iNewDamage = std::min(pUnit->maxHitPoints(), pUnit->getDamage() + std::max(0, iDamage));
		if (iNewDamage <= pUnit->getDamage())
		{
			continue;
		}

		{
			CvString szDetail;
			szDetail.Format("damage %d | health %d of %d | sunk %d | laid by %s", iNewDamage - pUnit->getDamage(),
				pUnit->maxHitPoints() - iNewDamage, pUnit->maxHitPoints(), (iNewDamage >= pUnit->maxHitPoints()) ? 1 : 0,
				getWW2MineLogTeam(eLayer).GetCString());
			logWW2Mines(getWW2MineLogHead("hit", pUnit, pPlot), szDetail);
		}

		if (iNewDamage >= pUnit->maxHitPoints())
		{
			szBuffer = gDLL->getText("TXT_KEY_WW2_MINE_SUNK", pUnit->getWW2LogName().GetCString());
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
			for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
			{
				if (GET_PLAYER((PlayerTypes)iPlayer).isAlive() && GET_PLAYER((PlayerTypes)iPlayer).getTeam() == eLayer)
				{
					szBuffer = gDLL->getText("TXT_KEY_WW2_MINE_SUNK_ENEMY", pUnit->getWW2LogName().GetCString());
					gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iPlayer, false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARD", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
				}
			}
		}
		else
		{
			szBuffer = gDLL->getText("TXT_KEY_WW2_MINE_HIT", pUnit->getWW2LogName().GetCString(), iNewDamage - pUnit->getDamage());
			gDLL->getInterfaceIFace()->addMessage(pUnit->getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, pUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
		}

		pUnit->setDamage(iNewDamage, eLayerPlayer);	// at full damage this sinks the ship (delayed death, safe here)
	}
}

// WWII in the Pacific+ (Tigranes, build 30): Logs/WW2_Mines.log (only when logging is on in the ini), one line
// each time mines are laid (or the plane is intercepted on the way), swept, or hit a ship. Nothing is scanned:
// the line is written where the event happens. Tigran (19 Dec 2026): "we need to know who when and how laid down
// mines, sweped them and mine damage".
static CvString getWW2MineLogPlayer(PlayerTypes ePlayer)
{
	CvString szText;
	if (ePlayer == NO_PLAYER)
	{
		szText = "none";
	}
	else
	{
		const char* szCiv = GC.getCivilizationInfo(GET_PLAYER(ePlayer).getCivilizationType()).getType();
		if (strncmp(szCiv, "CIVILIZATION_", 13) == 0)
		{
			szCiv += 13;
		}
		szText.Format("player %d %s", (int)ePlayer, szCiv);
	}
	return szText;
}

CvString getWW2MineLogTeam(TeamTypes eTeam)
{
	if (eTeam == NO_TEAM)
	{
		return CvString("World Builder");
	}
	// mines remember the team, not the nation (England's mines are on the Allied team with America's), so the line
	// names the team and every nation in it: "team 1: player 1 AMERICA, player 2 ENGLAND, ..."
	CvString szText;
	szText.Format("team %d:", (int)eTeam);
	bool bFirst = true;
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isEverAlive() && GET_PLAYER((PlayerTypes)iI).getTeam() == eTeam)
		{
			szText += bFirst ? " " : ", ";
			szText += getWW2MineLogPlayer((PlayerTypes)iI);
			bFirst = false;
		}
	}
	return szText;
}

CvString getWW2MineLogHead(const char* szAction, const CvUnit* pUnit, const CvPlot* pPlot)
{
	CvString szHead;
	szHead.Format("turn %d %s %s: %s \"%S\" at %d,%d waters %s", GC.getGameINLINE().getGameTurn(), szAction,
		getWW2MineLogPlayer(pUnit->getOwnerINLINE()).GetCString(), GC.getUnitInfo(pUnit->getUnitType()).getType(),
		pUnit->getName().GetCString(), pPlot->getX_INLINE(), pPlot->getY_INLINE(),
		getWW2MineLogPlayer(pPlot->getOwnerINLINE()).GetCString());
	return szHead;
}

void logWW2Mines(const CvString& szHead, const CvString& szDetail)
{
	CvString szLine;
	szLine.Format("%s | %s\n", szHead.GetCString(), szDetail.GetCString());
	gDLL->logMsg("WW2_Mines.log", szLine);
}

void clearWW2Mines()
{
	g_aiWW2MineTeam.clear();
	g_aWW2MineStrikes.clear();
}

void readWW2Mines(FDataStreamBase* pStream)
{
	g_aiWW2MineTeam.clear();
	g_aWW2MineStrikes.clear();
	int iSize = 0;
	pStream->Read(&iSize);
	for (int iI = 0; iI < iSize; iI++)
	{
		int iPlot = -1;
		int iTeam = NO_TEAM;
		pStream->Read(&iPlot);
		pStream->Read(&iTeam);
		g_aiWW2MineTeam[iPlot] = iTeam;
	}
}

void writeWW2Mines(FDataStreamBase* pStream)
{
	int iSize = (int)g_aiWW2MineTeam.size();
	pStream->Write(iSize);
	for (std::map<int, int>::const_iterator it = g_aiWW2MineTeam.begin(); it != g_aiWW2MineTeam.end(); ++it)
	{
		pStream->Write(it->first);
		pStream->Write(it->second);
	}
}
