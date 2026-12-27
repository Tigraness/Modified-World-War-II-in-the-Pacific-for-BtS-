// CvWW2Plague.cpp
// WWII in the Pacific+ (Tigranes, build 30): Plague, the bioweapon world project.
//
// The rules follow Leoreth's Dawn of Civilization (Assets/Python/Plague.py), which players of this mod already know,
// with the changes Tigran asked for (Dec 19-20 2026):
// - The project (PROJECT_PLAGUE, "PX Sakusen" in game since Dec 20) costs what the Manhattan Project costs, Horses
//   speed it up as Nuclear Fuel speeds the Manhattan Project (both in the XML), it needs Steam Catapults (the I-400's
//   tech; it was Divine Wind), Japan (checked here, the tech is open to all) and a city with Chinese Manpower (checked
//   here). One per world.
// - When it is built, the plague breaks out in San Diego (WW2_PLAGUE_START_X/Y) if an enemy holds it, otherwise in the
//   biggest city of the builder's most dangerous enemy (the AI is not trusted to start it). The builder also gets a
//   badly damaged I-400 carrying a Biohazard dive bomber off a random enemy city of the US West Coast.
// - Second round (Dec 20 13:06Z, his override for the mission): needs Steam Catapults and Divine Wind, Japan, a city
//   with Chinese Manpower and a Laboratory; nobody starts it after August Storm (a city building it then gets its
//   hammers back as gold, like a lost wonder race). The AI is armed on completion (free San Diego outbreak, damaged
//   I-400 off the West Coast); a human gets the I-400 and the Yozakura off Tokyo and arms the weapon with the
//   Yozakura's first Biological Attack on the continental United States (a certain outbreak). Once armed, every
//   Biohazard plane can fly Biological Attack (CvUnit::ww2BioAttack): 25% plague, else one soldier hit. Ordinary
//   raids no longer spread it, and the old +20% Biohazard civilian losses against China are gone.
// - An infected city has the hidden building BUILDING_PLAGUE (-6 health, DoC's skull over the city). Each turn of its
//   owner it may lose 1 population, the plague damages foot soldiers in it and within 2 tiles (any owner's; tanks,
//   ships and planes are spared), and it spreads to the owner's other cities: those within 2 tiles, and one city
//   connected to an infected one within 6 tiles. It never jumps to another nation, except that a captured infected
//   city brings it to the captor.
// - Unit damage is DoC's (42 in the city, 35 around it, less the unit's experience / 10 and half its base strength),
//   but units can die of it. The city owner's best defender in the city never drops below 25% health. A Hospital in
//   the infected city halves the damage.
// - An outbreak lasts 6 to 9 turns by the nation's health; then 20 turns of immunity. The cure is Future Tech.
// - Starting an outbreak costs the attacker what a nuke costs in diplomacy and war weariness.
//
// Cost: nothing at all until an outbreak runs. Then, once per turn of the nation that has it, a 5x5 scan of units
// around each infected city, a pass over its own cities for spreading (only those within 6 tiles of an infected
// city are compared), and a short look at the 21 city plots on each new infection. Spreading is one step a turn and
// a city is infected only once per outbreak; immunity follows every outbreak, so nothing can loop.

#include "CvGameCoreDLL.h"
#include "CvPlayerAI.h"
#include "CvTeamAI.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvCity.h"
#include "CvUnit.h"
#include "CvGlobals.h"
#include "CvGameAI.h"
#include "CvGameCoreUtils.h"
#include "CvInfos.h"
#include "CvDLLInterfaceIFaceBase.h"
#include "FVariableSystem.h"
#include "CvWW2Plague.h"

static bool hasWW2PlagueCure(TeamTypes eTeam);

static int getWW2PlagueDefine(const char* szName, int iDefault)
{
	int iValue = iDefault;
	GC.getDefinesVarSystem()->GetValue(szName, iValue);
	return iValue;
}

// XML types are looked up once they are loaded (a lookup before then would cache -1)
static int lookupWW2PlagueType(int& iCache, const char* szType)
{
	if (iCache == -2 && GC.getNumBuildingInfos() > 0 && GC.getNumProjectInfos() > 0 && GC.getNumReligionInfos() > 0)
	{
		iCache = GC.getInfoTypeForString(szType, true);
	}
	return (iCache == -2) ? -1 : iCache;
}

ProjectTypes getWW2PlagueProject()
{
	static int iProject = -2;
	return (ProjectTypes)lookupWW2PlagueType(iProject, "PROJECT_PLAGUE");
}

BuildingTypes getWW2PlagueBuilding()
{
	static int iBuilding = -2;
	return (BuildingTypes)lookupWW2PlagueType(iBuilding, "BUILDING_PLAGUE");
}

// Chinese Manpower is the religion slot RELIGION_HINDUISM (see CvUnit::getWW2EmigrationReligion)
ReligionTypes getWW2PlagueManpower()
{
	static int iReligion = -2;
	return (ReligionTypes)lookupWW2PlagueType(iReligion, "RELIGION_HINDUISM");
}

static BuildingTypes getWW2PlagueHospital()
{
	static int iHospital = -2;
	return (BuildingTypes)lookupWW2PlagueType(iHospital, "BUILDING_HOSPITAL");
}

static TechTypes getWW2PlagueCure()
{
	static int iTech = -2;
	return (TechTypes)lookupWW2PlagueType(iTech, "TECH_FUTURE_TECH");
}

// The cure, Future Tech, works like Microbiology in Leoreth's Dawn of Civilization (Tigran, Dec 20): a running outbreak
// ends on the nation's next turn (DoC sets the countdown to 1) and the nation can never catch the plague again (DoC's
// isVulnerable is false with Microbiology); here its troops also take no harm from Biohazard raids, and a captured
// infected city is cleared. Future Tech repeats, and the game never marks a repeating tech as known (isHasTech stays
// false), so its count is used, as in CvTeam::isHasTechForFeatureBuild (230e463).
static bool hasWW2PlagueCure(TeamTypes eTeam)
{
	TechTypes eCure = getWW2PlagueCure();
	return (eCure != NO_TECH && (GET_TEAM(eTeam).isHasTech(eCure) || GET_TEAM(eTeam).getTechCount(eCure) > 0));
}

bool isWW2PlagueCity(const CvCity* pCity)
{
	BuildingTypes eBuilding = getWW2PlagueBuilding();
	return (pCity != NULL && eBuilding != NO_BUILDING && pCity->getNumRealBuilding(eBuilding) > 0);
}

bool hasWW2PlagueManpowerCity(const CvCity* pCity)
{
	ReligionTypes eManpower = getWW2PlagueManpower();
	return (pCity != NULL && eManpower != NO_RELIGION && pCity->isHasReligion(eManpower));
}

// the city's own Laboratory (Tigran: "Hospitals and Red Cross are for real medicine")
bool hasWW2PlagueLab(const CvCity* pCity)
{
	static int iClass = -2;
	if (pCity == NULL || lookupWW2PlagueType(iClass, "BUILDINGCLASS_LABORATORY") < 0)
	{
		return false;
	}
	int iLab = GC.getCivilizationInfo(pCity->getCivilizationType()).getCivilizationBuildings(iClass);
	return (iLab != NO_BUILDING && pCity->getNumBuilding((BuildingTypes)iLab) > 0);
}

// a city may build PX Sakusen: Chinese Manpower and a Laboratory
bool canWW2PlagueProjectCity(const CvCity* pCity)
{
	return (hasWW2PlagueManpowerCity(pCity) && hasWW2PlagueLab(pCity));
}

TechTypes getWW2PlagueSecondTech()
{
	static int iTech = -2;
	return (TechTypes)lookupWW2PlagueType(iTech, "TECH_DIVINE_WIND");
}

// No PX Sakusen after August Storm (Tigran): the event fired for anyone, or the game is past its turn
bool isWW2PxSakusenClosed()
{
	static int iTrigger = -2;
	if (iTrigger == -2 && GC.getNumEventTriggerInfos() > 0)
	{
		iTrigger = GC.getInfoTypeForString("EVENTTRIGGER_AUGUST_STORM", true);
	}
	if (GC.getGameINLINE().getGameTurn() > getWW2PlagueDefine("WW2_PX_LAST_TURN", 109))
	{
		return true;
	}
	if (iTrigger >= 0)
	{
		for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
		{
			if (GET_PLAYER((PlayerTypes)iI).isEverAlive() && GET_PLAYER((PlayerTypes)iI).isTriggerFired((EventTriggerTypes)iTrigger))
			{
				return true;
			}
		}
	}
	return false;
}

// PX Sakusen is armed for the team: the AI's on completion, a human's after the Yozakura's first strike
bool hasWW2PlagueWeapon(TeamTypes eTeam)
{
	if (eTeam == NO_TEAM)
	{
		return false;
	}
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).getTeam() == eTeam && GET_PLAYER((PlayerTypes)iI).getWW2PxState() == WW2PX_ARMED)
		{
			return true;
		}
	}
	return false;
}

PromotionTypes getWW2BiohazardPromotion()
{
	static int iPromotion = -2;
	if (iPromotion == -2 && GC.getNumPromotionInfos() > 0)
	{
		iPromotion = GC.getInfoTypeForString("PROMOTION_BIOHAZARD", true);
	}
	return (PromotionTypes)((iPromotion == -2) ? -1 : iPromotion);
}

// The human's Yozakura before its first strike, and its I-400. Known by unit ID, never by name (Tigran: renaming does
// nothing). Upgrading either is allowed (Tigran: "let the smart player have some room"): an upgrade makes a new unit,
// and CvUnit::convert passes the ID on (noteWW2PlagueUnitConverted).
bool isWW2PxYozakura(const CvUnit* pUnit)
{
	if (pUnit == NULL)
	{
		return false;
	}
	const CvPlayer& kOwner = GET_PLAYER(pUnit->getOwnerINLINE());
	return (kOwner.getWW2PxState() == WW2PX_WAITING && kOwner.getWW2PxYozakura() == pUnit->getID());
}

bool isWW2PxSubmarine(const CvUnit* pUnit)
{
	if (pUnit == NULL)
	{
		return false;
	}
	const CvPlayer& kOwner = GET_PLAYER(pUnit->getOwnerINLINE());
	return (kOwner.getWW2PxState() == WW2PX_WAITING && kOwner.getWW2PxSub() == pUnit->getID());
}

// The arming strike counts only from THAT I-400 (Tigran): the Yozakura must be aboard it at launch
bool isWW2PxLaunchReady(const CvUnit* pUnit)
{
	return (isWW2PxYozakura(pUnit) && pUnit->isCargo() && isWW2PxSubmarine(pUnit->getTransportUnit()));
}

// A city of the continental United States on the scenario map: on San Diego's landmass, between map rows
// WW2_PX_COAST_MIN_Y and WW2_PX_COAST_MAX_Y (San Diego and Phoenix at 74 up to Seattle at 93; Vancouver at 96 and
// Alaska further north are out). bCoastal: on the coast as well (the West Coast, for the AI's gifted I-400).
bool isWW2PxMainlandCity(const CvCity* pCity, bool bCoastal)
{
	if (pCity == NULL)
	{
		return false;
	}
	CvPlot* pRef = GC.getMapINLINE().plot(getWW2PlagueDefine("WW2_PLAGUE_START_X", 164), getWW2PlagueDefine("WW2_PLAGUE_START_Y", 74));
	if (pRef == NULL || pRef->isWater() || pCity->getArea() != pRef->getArea())
	{
		return false;
	}
	if (pCity->getY_INLINE() < getWW2PlagueDefine("WW2_PX_COAST_MIN_Y", 70) || pCity->getY_INLINE() > getWW2PlagueDefine("WW2_PX_COAST_MAX_Y", 95))
	{
		return false;
	}
	return (!bCoastal || pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()));
}

bool isWW2PlagueVulnerable(PlayerTypes ePlayer)
{
	if (ePlayer == NO_PLAYER || ePlayer >= MAX_CIV_PLAYERS || !GET_PLAYER(ePlayer).isAlive())
	{
		return false;
	}
	if (GET_PLAYER(ePlayer).getWW2PlagueTurns() != 0)
	{
		return false; // an outbreak is running, or the nation is immune
	}
	return !hasWW2PlagueCure(GET_PLAYER(ePlayer).getTeam());
}

// the strongest nation (by power) at war with ePlayer
PlayerTypes getWW2PlagueMainEnemy(PlayerTypes ePlayer)
{
	if (ePlayer == NO_PLAYER)
	{
		return NO_PLAYER;
	}
	PlayerTypes eBest = NO_PLAYER;
	int iBestPower = -1;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (kLoop.isAlive() && kLoop.getNumCities() > 0 && GET_TEAM(GET_PLAYER(ePlayer).getTeam()).isAtWar(kLoop.getTeam()))
		{
			if (kLoop.getPower() > iBestPower)
			{
				iBestPower = kLoop.getPower();
				eBest = (PlayerTypes)iI;
			}
		}
	}
	return eBest;
}

// DoC calculateHealth: share of healthy points in the whole nation, -60..40 (-30 with no health at all)
static int getWW2PlagueNationHealth(PlayerTypes ePlayer)
{
	const CvPlayer& kPlayer = GET_PLAYER(ePlayer);
	int iGood = kPlayer.calculateTotalCityHealthiness();
	if (iGood <= 0)
	{
		return -30;
	}
	int iBad = std::max(0, kPlayer.calculateTotalCityUnhealthiness());
	return (iGood * 100) / (iGood + iBad) - 60;
}

static void logWW2Plague(const char* szText, const CvCity* pCity, PlayerTypes ePlayer = NO_PLAYER)
{
	CvString szLine;
	CvWString szCity = (pCity != NULL) ? pCity->getName() : CvWString(L"-");
	szLine.Format("turn %d: %s %S (player %d)\n", GC.getGameINLINE().getGameTurn(), szText, szCity.GetCString(),
		(pCity != NULL) ? (int)pCity->getOwnerINLINE() : (int)ePlayer);
	gDLL->logMsg("WW2_Plague.log", szLine);
}

static const TCHAR* getWW2PlagueButton()
{
	BuildingTypes eBuilding = getWW2PlagueBuilding();
	return (eBuilding != NO_BUILDING) ? GC.getBuildingInfo(eBuilding).getButton() : NULL;
}

// One DoC pass over the units of one plot: the first foot soldier whose roll fails takes the damage, then the pass
// ends (one unit per plot per pass, as in DoC). iBase raises the chance to be spared, iDamage is the damage before
// the unit's own reductions.
static void damageWW2PlagueUnits(CvCity* pCity, CvPlot* pPlot, int iBase, int iDamage)
{
	if (pPlot == NULL || pPlot->getNumUnits() == 0)
	{
		return;
	}
	bool bHospital = (getWW2PlagueHospital() != NO_BUILDING && pCity->getNumBuilding(getWW2PlagueHospital()) > 0);
	int iThreshold = iBase + 5 * pCity->healthRate(false, 0); // healthRate is 0 or less
	CvUnit* pBestDefender = (pPlot == pCity->plot()) ? pPlot->getBestDefender(pCity->getOwnerINLINE()) : NULL;
	int iFloor = range(getWW2PlagueDefine("WW2_PLAGUE_DEFENDER_MIN_HEALTH", 25), 0, 100);

	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit->isDead() || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->isMechUnit() || !pLoopUnit->canFight())
		{
			continue; // DoC isMortalUnit: no machines, no civilians (and here no ships or planes)
		}
		if (hasWW2PlagueCure(pLoopUnit->getTeam()))
		{
			continue; // cured (Future Tech), like DoC's Microbiology
		}
		if (GC.getGameINLINE().getSorenRandNum(100, "Plague unit") <= iThreshold)
		{
			continue;
		}
		int iHit = iDamage - pLoopUnit->getExperience() / 10 - pLoopUnit->baseCombatStr() / 2;
		if (bHospital)
		{
			iHit /= 2;
		}
		if (iHit > 0)
		{
			int iMaxHP = pLoopUnit->maxHitPoints();
			int iNewDamage = std::min(iMaxHP, pLoopUnit->getDamage() + (iHit * iMaxHP) / 100);
			if (pLoopUnit == pBestDefender)
			{
				iNewDamage = std::max(pLoopUnit->getDamage(), std::min(iNewDamage, (iMaxHP * (100 - iFloor)) / 100));
			}
			if (iNewDamage > pLoopUnit->getDamage())
			{
				if (iNewDamage >= iMaxHP)
				{
					CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_PLAGUE_UNIT_DIED", pLoopUnit->getWW2LogName().GetCString(), pCity->getNameKey());
					gDLL->getInterfaceIFace()->addMessage(pLoopUnit->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PLAGUE", MESSAGE_TYPE_INFO, pLoopUnit->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
					logWW2Plague("unit died of plague near", pCity);
				}
				pLoopUnit->setDamage(iNewDamage, NO_PLAYER); // kills the unit at full damage
			}
		}
		break;
	}
}

// DoC damageNearbyUnits: the city tile and every plot within 2 tiles that is not another city
static void damageWW2PlagueArea(CvCity* pCity)
{
	for (int iDX = -2; iDX <= 2; iDX++)
	{
		for (int iDY = -2; iDY <= 2; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pCity->getX_INLINE(), pCity->getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL)
			{
				continue;
			}
			if (iDX == 0 && iDY == 0)
			{
				damageWW2PlagueUnits(pCity, pLoopPlot, 0, 42);
			}
			else if (!pLoopPlot->isCity())
			{
				damageWW2PlagueUnits(pCity, pLoopPlot, pLoopPlot->isRoute() ? 10 : 30, 35);
			}
		}
	}
}

// diplomacy and war weariness, as for a nuke on pCity's owner (CvUnit::nuke)
static void doWW2PlagueDiplomacy(PlayerTypes eAttacker, PlayerTypes eVictim)
{
	if (eAttacker == NO_PLAYER || eVictim == NO_PLAYER || eAttacker == eVictim)
	{
		return;
	}
	TeamTypes eAttackerTeam = GET_PLAYER(eAttacker).getTeam();
	TeamTypes eVictimTeam = GET_PLAYER(eVictim).getTeam();
	if (eAttackerTeam == eVictimTeam)
	{
		return;
	}
	GET_TEAM(eVictimTeam).changeWarWeariness(eAttackerTeam, 100 * GC.getDefineINT("WW_HIT_BY_NUKE"));
	GET_TEAM(eAttackerTeam).changeWarWeariness(eVictimTeam, 100 * GC.getDefineINT("WW_ATTACKED_WITH_NUKE"));
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		CvPlayerAI& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (!kLoop.isAlive() || kLoop.getTeam() == eAttackerTeam)
		{
			continue;
		}
		if (kLoop.getTeam() == eVictimTeam)
		{
			kLoop.AI_changeMemoryCount(eAttacker, MEMORY_NUKED_US, 1);
		}
		else if (GET_TEAM(kLoop.getTeam()).isHasMet(eVictimTeam) && GET_TEAM(kLoop.getTeam()).AI_getAttitude(eVictimTeam) >= ATTITUDE_CAUTIOUS)
		{
			kLoop.AI_changeMemoryCount(eAttacker, MEMORY_NUKED_FRIEND, 1);
		}
	}
}

// DoC infectCity: the marker building, the message, improvements near the city lose upgrade progress or step down,
// and the troops in the city take one hit at once (DoC's first hit: 50).
static void infectWW2PlagueCity(CvCity* pCity, PlayerTypes eAttacker, bool bNewOutbreak)
{
	BuildingTypes eBuilding = getWW2PlagueBuilding();
	if (eBuilding == NO_BUILDING || isWW2PlagueCity(pCity))
	{
		return;
	}
	pCity->setNumRealBuilding(eBuilding, 1);
	logWW2Plague(bNewOutbreak ? "plague breaks out in" : "plague spreads to", pCity);

	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_PLAGUE_CITY", pCity->getNameKey());
	gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), bNewOutbreak, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PLAGUE", MESSAGE_TYPE_MAJOR_EVENT, getWW2PlagueButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
	if (bNewOutbreak)
	{
		// everyone who knows the city hears of a new outbreak; the attacker in green
		for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
		{
			PlayerTypes eLoop = (PlayerTypes)iI;
			if (eLoop == pCity->getOwnerINLINE() || !GET_PLAYER(eLoop).isAlive() || !pCity->isRevealed(GET_PLAYER(eLoop).getTeam(), false))
			{
				continue;
			}
			szBuffer = gDLL->getText("TXT_KEY_WW2_PLAGUE_CITY_FOREIGN", pCity->getNameKey(), GET_PLAYER(pCity->getOwnerINLINE()).getCivilizationAdjectiveKey());
			gDLL->getInterfaceIFace()->addMessage(eLoop, (eLoop == eAttacker), GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PLAGUE", MESSAGE_TYPE_MAJOR_EVENT, getWW2PlagueButton(), (ColorTypes)GC.getInfoTypeForString((eLoop == eAttacker) ? "COLOR_GREEN" : "COLOR_HIGHLIGHT_TEXT"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
		}
	}

	for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pLoopPlot = pCity->getCityIndexPlot(iI);
		if (pLoopPlot == NULL || pLoopPlot->getImprovementType() == NO_IMPROVEMENT)
		{
			continue;
		}
		ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
		if (GC.getImprovementInfo(eImprovement).getImprovementUpgrade() != NO_IMPROVEMENT && pLoopPlot->getUpgradeProgress() > GC.getImprovementInfo(eImprovement).getUpgradeTime() / 2)
		{
			pLoopPlot->setUpgradeProgress(0);
			continue;
		}
		for (int iJ = 0; iJ < GC.getNumImprovementInfos(); iJ++)
		{
			if (GC.getImprovementInfo((ImprovementTypes)iJ).getImprovementUpgrade() == eImprovement)
			{
				pLoopPlot->setImprovementType((ImprovementTypes)iJ); // cottage town back to village etc.
				break;
			}
		}
	}

	damageWW2PlagueUnits(pCity, pCity->plot(), 0, 50);
}

// build 30: a local outbreak (the Doolittle reprisal) stays in its first city. The tag <WW2_PLAGUE_LOCAL_n> in the
// game script data (n = the player) marks it, so it survives a save; it goes when the outbreak ends or a city joins.
static CvString getWW2PlagueLocalTag(PlayerTypes ePlayer)
{
	return CvString::format("<WW2_PLAGUE_LOCAL_%d>", (int)ePlayer);
}

static bool isWW2PlagueLocal(PlayerTypes ePlayer)
{
	return (GC.getGameINLINE().getScriptData().find(getWW2PlagueLocalTag(ePlayer).GetCString()) != std::string::npos);
}

static void setWW2PlagueLocal(PlayerTypes ePlayer, bool bLocal)
{
	std::string szData = GC.getGameINLINE().getScriptData();
	std::string szTag = getWW2PlagueLocalTag(ePlayer).GetCString();
	std::string::size_type iPos = szData.find(szTag);
	if (bLocal && iPos == std::string::npos)
	{
		GC.getGameINLINE().setScriptData(szData + szTag);
	}
	else if (!bLocal && iPos != std::string::npos)
	{
		szData.erase(iPos, szTag.size());
		GC.getGameINLINE().setScriptData(szData);
	}
}

// Starts the plague in pCity. If the owner already has an outbreak, the city joins it. Returns true if the city got it.
bool startWW2PlagueOutbreak(CvCity* pCity, PlayerTypes eAttacker)
{
	if (pCity == NULL || getWW2PlagueBuilding() == NO_BUILDING || isWW2PlagueCity(pCity))
	{
		return false;
	}
	PlayerTypes eOwner = pCity->getOwnerINLINE();
	if (eOwner == NO_PLAYER || eOwner >= MAX_CIV_PLAYERS)
	{
		return false;
	}
	CvPlayer& kOwner = GET_PLAYER(eOwner);
	if (kOwner.getWW2PlagueTurns() > 0)
	{
		setWW2PlagueLocal(eOwner, false); // build 30: a second city makes it an ordinary outbreak
		infectWW2PlagueCity(pCity, eAttacker, true);
		return true;
	}
	if (!isWW2PlagueVulnerable(eOwner))
	{
		return false;
	}
	// DoC spreadPlague: 6 turns, longer for an unhealthy nation; here never shorter than 6 and at most 9
	int iTurns = range(6 - getWW2PlagueNationHealth(eOwner) / 7, 6, 9);
	kOwner.setWW2PlagueTurns(iTurns);
	infectWW2PlagueCity(pCity, eAttacker, true);
	doWW2PlagueDiplomacy(eAttacker, eOwner);
	return true;
}

// build 30: the Doolittle reprisal. A new outbreak in pCity only, which never spreads to other cities (the tag
// above). Nothing happens if the owner already has the plague, is immune or cured.
bool startWW2LocalPlagueOutbreak(CvCity* pCity)
{
	if (pCity == NULL || pCity->getOwnerINLINE() >= MAX_CIV_PLAYERS || !isWW2PlagueVulnerable(pCity->getOwnerINLINE()))
	{
		return false;
	}
	if (!startWW2PlagueOutbreak(pCity, NO_PLAYER))
	{
		return false;
	}
	setWW2PlagueLocal(pCity->getOwnerINLINE(), true);
	logWW2Plague("local outbreak (no spreading) in", pCity);
	return true;
}

// Biological Attack (Tigran's override, Dec 20): a Biohazard plane's raid aimed only at people. It got past the
// interceptors over pCity. Before the human's PX Sakusen is armed only the Yozakura flies it, and only against the
// continental United States: that first strike starts the plague for certain and arms the weapon. Afterwards every
// Biohazard plane: WW2_PLAGUE_RAID_CHANCE percent to start the plague, otherwise one foot soldier in the city is hit
// (DoC's 42). No population, defense or building damage. A cured nation (Future Tech) is immune.
void doWW2BioAttackEffect(CvUnit* pPlane, CvCity* pCity)
{
	if (pPlane == NULL || pCity == NULL)
	{
		return;
	}
	PlayerTypes eAttacker = pPlane->getOwnerINLINE();
	bool bFirstStrike = isWW2PxYozakura(pPlane);
	CvWString szBuffer = gDLL->getText("TXT_KEY_WW2_BIO_ATTACK_ENEMY", pCity->getNameKey());
	gDLL->getInterfaceIFace()->addMessage(pCity->getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BOMBARDED", MESSAGE_TYPE_INFO, getWW2PlagueButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);

	bool bOutbreak = false;
	bool bImmune = hasWW2PlagueCure(pCity->getTeam());
	if (!bImmune)
	{
		int iChance = bFirstStrike ? 100 : range(getWW2PlagueDefine("WW2_PLAGUE_RAID_CHANCE", 25), 0, 100);
		if (GC.getGameINLINE().getSorenRandNum(100, "Biological attack") < iChance)
		{
			bOutbreak = startWW2PlagueOutbreak(pCity, eAttacker);
		}
		if (!bOutbreak)
		{
			damageWW2PlagueUnits(pCity, pCity->plot(), 0, 42);
		}
	}
	if (bFirstStrike)
	{
		GET_PLAYER(eAttacker).setWW2PxState(WW2PX_ARMED);
		GET_PLAYER(eAttacker).setWW2PxYozakura(-1);
		GET_PLAYER(eAttacker).setWW2PxSub(-1);
		szBuffer = gDLL->getText("TXT_KEY_WW2_PX_ARMED", pCity->getNameKey());
		gDLL->getInterfaceIFace()->addMessage(eAttacker, true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PLAGUE", MESSAGE_TYPE_MAJOR_EVENT, getWW2PlagueButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
		logWW2Plague("PX Sakusen armed by the Yozakura's strike on", pCity);
		return;
	}
	szBuffer = gDLL->getText(bImmune ? "TXT_KEY_WW2_BIO_ATTACK_IMMUNE" : (bOutbreak ? "TXT_KEY_WW2_BIO_ATTACK_OUTBREAK" : "TXT_KEY_WW2_BIO_ATTACK_HIT"), pPlane->getWW2LogName().GetCString(), pCity->getNameKey());
	gDLL->getInterfaceIFace()->addMessage(eAttacker, true, GC.getEVENT_MESSAGE_TIME(), szBuffer, bOutbreak ? "AS2D_PLAGUE" : "AS2D_BOMBARD", MESSAGE_TYPE_INFO, getWW2PlagueButton(), (ColorTypes)GC.getInfoTypeForString(bOutbreak ? "COLOR_GREEN" : "COLOR_WHITE"), pCity->getX_INLINE(), pCity->getY_INLINE(), true, true);
	logWW2Plague(bImmune ? "biological attack, target immune, on" : (bOutbreak ? "biological attack started the plague in" : "biological attack, no outbreak, on"), pCity);
}

// A free water tile next to pCity (within 2 tiles if none is next to it) for a gifted submarine: sea, not a lake,
// no units at all on it. NULL if there is none. Picked at random among the free tiles of the nearest ring.
static CvPlot* findWW2PxSakusenTile(const CvCity* pCity)
{
	for (int iRing = 1; iRing <= 2; iRing++)
	{
		std::vector<CvPlot*> apFree;
		for (int iDX = -iRing; iDX <= iRing; iDX++)
		{
			for (int iDY = -iRing; iDY <= iRing; iDY++)
			{
				if (std::max(abs(iDX), abs(iDY)) != iRing)
				{
					continue;
				}
				CvPlot* pLoopPlot = plotXY(pCity->getX_INLINE(), pCity->getY_INLINE(), iDX, iDY);
				if (pLoopPlot != NULL && pLoopPlot->isWater() && !pLoopPlot->isLake() && !pLoopPlot->isImpassable() && pLoopPlot->getNumUnits() == 0)
				{
					apFree.push_back(pLoopPlot);
				}
			}
		}
		if (!apFree.empty())
		{
			return apFree[GC.getGameINLINE().getSorenRandNum((int)apFree.size(), "PX Sakusen tile")];
		}
	}
	return NULL;
}

// PX Sakusen: the I-400 and its plane, the Yozakura (the operation's codename, Cherry Blossoms at Night), a dive
// bomber with Biohazard. The plane is the D4Y Judy class (Dive Bomber II): the I-400's own Seiran is not in the game,
// and the Seiran shared the Judy's Atsuta engine. If the nation has no unit of that class, Dive Bomber I.
// - AI builder (Tigran: the AI cannot be trusted to start it): the I-400 at WW2_PX_SUB_DAMAGE percent damage (red
//   health: the crews were to infect themselves and run ashore), on a free sea tile next to a random enemy-held West
//   Coast city (isWW2PxMainlandCity, coastal), else off the city that built the project, else off the capital.
// - Human builder: at full health next to the capital (Tokyo), else next to the city that built the project. Its
//   Yozakura has to reach the continental United States: its first Biological Attack there arms the weapon. Returns
//   the plane (NULL if none could be placed).
static CvUnit* giveWW2PxSakusenSubmarine(CvCity* pBuiltIn, bool bHuman)
{
	PlayerTypes eBuilder = pBuiltIn->getOwnerINLINE();
	CvPlayer& kBuilder = GET_PLAYER(eBuilder);
	UnitTypes eSub = (UnitTypes)GC.getInfoTypeForString("UNIT_I400", true);
	UnitTypes ePlane = NO_UNIT;
	const char* aszPlaneClass[2] = {"UNITCLASS_NAVAL_BOMBER_II", "UNITCLASS_NAVAL_BOMBER"};
	for (int iI = 0; iI < 2 && ePlane == NO_UNIT; iI++)
	{
		int iClass = GC.getInfoTypeForString(aszPlaneClass[iI], true);
		if (iClass >= 0)
		{
			ePlane = (UnitTypes)GC.getCivilizationInfo(kBuilder.getCivilizationType()).getCivilizationUnits(iClass);
		}
	}
	if (eSub == NO_UNIT || ePlane == NO_UNIT)
	{
		return NULL;
	}

	CvPlot* pTile = NULL;
	CvCity* pNear = NULL;
	if (!bHuman)
	{
		// a random enemy-held West Coast city with a free sea tile next to it
		std::vector<CvCity*> apCoast;
		for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
		{
			CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iP);
			if (!kLoop.isAlive() || !GET_TEAM(kBuilder.getTeam()).isAtWar(kLoop.getTeam()))
			{
				continue;
			}
			int iLoop;
			for (CvCity* pLoopCity = kLoop.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoop.nextCity(&iLoop))
			{
				if (isWW2PxMainlandCity(pLoopCity, true))
				{
					apCoast.push_back(pLoopCity);
				}
			}
		}
		// try them in random order until one has a free tile
		while (!apCoast.empty() && pTile == NULL)
		{
			int iPick = GC.getGameINLINE().getSorenRandNum((int)apCoast.size(), "PX Sakusen city");
			pTile = findWW2PxSakusenTile(apCoast[iPick]);
			pNear = apCoast[iPick];
			apCoast.erase(apCoast.begin() + iPick);
		}
	}
	if (pTile == NULL && bHuman && kBuilder.getCapitalCity() != NULL)
	{
		pNear = kBuilder.getCapitalCity();
		pTile = findWW2PxSakusenTile(pNear);
	}
	if (pTile == NULL)
	{
		pNear = pBuiltIn;
		pTile = findWW2PxSakusenTile(pBuiltIn);
	}
	if (pTile == NULL && kBuilder.getCapitalCity() != NULL)
	{
		pNear = kBuilder.getCapitalCity();
		pTile = findWW2PxSakusenTile(pNear);
	}
	if (pTile == NULL)
	{
		logWW2Plague("no free sea tile for the PX Sakusen submarine; none given, project built in", pBuiltIn);
		return NULL;
	}

	CvUnit* pSub = kBuilder.initUnit(eSub, pTile->getX_INLINE(), pTile->getY_INLINE(), UNITAI_RESERVE_SEA);
	if (pSub == NULL)
	{
		return NULL;
	}
	pSub->setName(L"I-400");
	if (!bHuman)
	{
		int iDamage = range(getWW2PlagueDefine("WW2_PX_SUB_DAMAGE", 75), 0, 90);
		pSub->setDamage((pSub->maxHitPoints() * iDamage) / 100, eBuilder);
	}
	CvUnit* pPlane = kBuilder.initUnit(ePlane, pTile->getX_INLINE(), pTile->getY_INLINE(), UNITAI_CARRIER_AIR);
	if (pPlane != NULL)
	{
		pPlane->setName(L"Yozakura");
		if (getWW2BiohazardPromotion() != NO_PROMOTION)
		{
			pPlane->setHasPromotion(getWW2BiohazardPromotion(), true);
		}
		pPlane->setTransportUnit(pSub);
	}
	CvWString szBuffer = gDLL->getText(bHuman ? "TXT_KEY_WW2_PX_HUMAN_START" : "TXT_KEY_WW2_PX_SAKUSEN_SUBMARINE", pNear->getNameKey());
	gDLL->getInterfaceIFace()->addMessage(eBuilder, true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PLAGUE", MESSAGE_TYPE_MAJOR_EVENT, pSub->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), pTile->getX_INLINE(), pTile->getY_INLINE(), true, true);
	logWW2Plague(bHuman ? "PX Sakusen: I-400 and Yozakura (human, not armed) given near" : "PX Sakusen: damaged I-400 and Yozakura (AI) given near", pNear);
	return pPlane;
}

// Only Japan builds PX Sakusen: its tech (Steam Catapults, the I-400's) is open to every nation, and the San Diego
// plan and the I-400 gift are Japan's.
bool isWW2PlagueNation(PlayerTypes ePlayer)
{
	static int iJapan = -2;
	if (iJapan == -2 && GC.getNumCivilizationInfos() > 0)
	{
		iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	return (ePlayer != NO_PLAYER && iJapan >= 0 && GET_PLAYER(ePlayer).getCivilizationType() == (CivilizationTypes)iJapan);
}

// The project is done.
// AI: armed at once; the plague breaks out in San Diego (or else in the biggest city of the main enemy) and the
// damaged I-400 surfaces off the West Coast. Human: not armed; the I-400 and the Yozakura wait off Tokyo.
void doWW2PlagueProjectBuilt(CvCity* pCity)
{
	if (pCity == NULL)
	{
		return;
	}
	PlayerTypes eBuilder = pCity->getOwnerINLINE();
	CvPlayer& kBuilder = GET_PLAYER(eBuilder);
	logWW2Plague("project built in", pCity);
	if (kBuilder.isHuman())
	{
		CvUnit* pPlane = giveWW2PxSakusenSubmarine(pCity, true);
		if (pPlane != NULL)
		{
			kBuilder.setWW2PxState(WW2PX_WAITING);
			kBuilder.setWW2PxYozakura(pPlane->getID());
			kBuilder.setWW2PxSub((pPlane->getTransportUnit() != NULL) ? pPlane->getTransportUnit()->getID() : -1);
		}
		else
		{
			kBuilder.setWW2PxState(WW2PX_ARMED); // nowhere to put the submarine: arm it rather than lose the project
		}
		return;
	}

	kBuilder.setWW2PxState(WW2PX_ARMED);
	CvCity* pTarget = NULL;
	CvPlot* pStart = GC.getMapINLINE().plot(getWW2PlagueDefine("WW2_PLAGUE_START_X", 164), getWW2PlagueDefine("WW2_PLAGUE_START_Y", 74));
	if (pStart != NULL && pStart->getPlotCity() != NULL && GET_TEAM(pCity->getTeam()).isAtWar(pStart->getTeam()))
	{
		pTarget = pStart->getPlotCity();
	}
	if (pTarget == NULL)
	{
		PlayerTypes eEnemy = getWW2PlagueMainEnemy(eBuilder);
		if (eEnemy != NO_PLAYER)
		{
			int iLoop;
			for (CvCity* pLoopCity = GET_PLAYER(eEnemy).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(eEnemy).nextCity(&iLoop))
			{
				if (pTarget == NULL || pLoopCity->getPopulation() > pTarget->getPopulation())
				{
					pTarget = pLoopCity;
				}
			}
		}
	}
	if (pTarget != NULL)
	{
		startWW2PlagueOutbreak(pTarget, eBuilder);
	}
	giveWW2PxSakusenSubmarine(pCity, false);
}

// An upgraded unit is a new unit (CvUnit::convert, same owner): the Yozakura or its I-400 keeps its PX Sakusen role
void noteWW2PlagueUnitConverted(const CvUnit* pOld, const CvUnit* pNew)
{
	if (pOld == NULL || pNew == NULL || pOld->getOwnerINLINE() != pNew->getOwnerINLINE())
	{
		return;
	}
	CvPlayer& kOwner = GET_PLAYER(pNew->getOwnerINLINE());
	if (isWW2PxYozakura(pOld))
	{
		kOwner.setWW2PxYozakura(pNew->getID());
	}
	else if (isWW2PxSubmarine(pOld))
	{
		kOwner.setWW2PxSub(pNew->getID());
	}
}

// After a city changes hands (CvPlayer::acquireCity): an infected city brings the plague to its new owner, unless
// the new owner is immune, which clears the city.
void doWW2PlagueCityAcquired(CvCity* pCity)
{
	if (!isWW2PlagueCity(pCity))
	{
		return;
	}
	CvPlayer& kOwner = GET_PLAYER(pCity->getOwnerINLINE());
	if (kOwner.getWW2PlagueTurns() > 0)
	{
		return; // joins the outbreak the new owner already has
	}
	if (isWW2PlagueVulnerable(pCity->getOwnerINLINE()))
	{
		pCity->setNumRealBuilding(getWW2PlagueBuilding(), 0); // started again below as a new outbreak
		startWW2PlagueOutbreak(pCity, NO_PLAYER);
	}
	else
	{
		pCity->setNumRealBuilding(getWW2PlagueBuilding(), 0);
		logWW2Plague("plague cleared on capture (immune owner) in", pCity);
	}
}

static void stopWW2Plague(PlayerTypes ePlayer)
{
	CvPlayer& kPlayer = GET_PLAYER(ePlayer);
	kPlayer.setWW2PlagueTurns(-std::max(0, getWW2PlagueDefine("WW2_PLAGUE_IMMUNITY_TURNS", 20)));
	setWW2PlagueLocal(ePlayer, false); // build 30
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (isWW2PlagueCity(pLoopCity))
		{
			pLoopCity->setNumRealBuilding(getWW2PlagueBuilding(), 0);
		}
	}
	gDLL->getInterfaceIFace()->addMessage(ePlayer, false, GC.getEVENT_MESSAGE_TIME(), gDLL->getText("TXT_KEY_WW2_PLAGUE_OVER"), NULL, MESSAGE_TYPE_INFO, getWW2PlagueButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"));
	logWW2Plague("plague over, immunity starts, for nation", NULL, ePlayer);
}

// Called at the start of each player's turn (CvPlayer::doTurn).
void doWW2PlagueTurn(PlayerTypes ePlayer)
{
	if (ePlayer == NO_PLAYER || ePlayer >= MAX_CIV_PLAYERS || getWW2PlagueBuilding() == NO_BUILDING)
	{
		return;
	}
	CvPlayer& kPlayer = GET_PLAYER(ePlayer);
	// the human's Yozakura or its I-400 lost before the first strike: the operation fails for good
	if (kPlayer.getWW2PxState() == WW2PX_WAITING && (kPlayer.getUnit(kPlayer.getWW2PxYozakura()) == NULL || kPlayer.getUnit(kPlayer.getWW2PxSub()) == NULL))
	{
		kPlayer.setWW2PxState(WW2PX_FAILED);
		kPlayer.setWW2PxYozakura(-1);
		kPlayer.setWW2PxSub(-1);
		gDLL->getInterfaceIFace()->addMessage(ePlayer, true, GC.getEVENT_MESSAGE_TIME(), gDLL->getText("TXT_KEY_WW2_PX_FAILED"), "AS2D_BOMB_FAILS", MESSAGE_TYPE_MAJOR_EVENT, getWW2PlagueButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"));
		logWW2Plague("PX Sakusen failed: the Yozakura was lost, nation", NULL, ePlayer);
	}
	int iTurns = kPlayer.getWW2PlagueTurns();
	if (iTurns < 0)
	{
		kPlayer.setWW2PlagueTurns(iTurns + 1); // immunity wears off
		return;
	}
	if (iTurns == 0)
	{
		return;
	}

	// the cure
	if (hasWW2PlagueCure(kPlayer.getTeam()) && iTurns > 1)
	{
		iTurns = 1;
	}

	// DoC progressPlagueCountdown
	iTurns--;
	kPlayer.setWW2PlagueTurns(iTurns);
	if (iTurns == 0)
	{
		stopWW2Plague(ePlayer);
		return;
	}
	int iLoop;
	CvCity* pLoopCity;
	if (iTurns == 2)
	{
		// DoC preStopPlague: healthy cities may clear early
		int iModifier = 0;
		for (pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (isWW2PlagueCity(pLoopCity) && GC.getGameINLINE().getSorenRandNum(100, "Plague clears") > 30 - 5 * pLoopCity->healthRate(false, 0) + iModifier)
			{
				pLoopCity->setNumRealBuilding(getWW2PlagueBuilding(), 0);
				iModifier += 5;
			}
		}
	}

	std::vector<CvCity*> apInfected;
	for (pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (isWW2PlagueCity(pLoopCity))
		{
			apInfected.push_back(pLoopCity);
		}
	}
	if (apInfected.empty())
	{
		stopWW2Plague(ePlayer); // DoC: razing or losing the last infected city ends the outbreak
		return;
	}

	bool bSpread = (iTurns > 2) && !isWW2PlagueLocal(ePlayer); // no spreading in the last 2 turns, nor ever from a local outbreak (build 30)
	for (int iI = 0; iI < (int)apInfected.size(); iI++)
	{
		CvCity* pCity = apInfected[iI];
		// DoC losePopulation
		if (pCity->getPopulation() > 1 && GC.getGameINLINE().getSorenRandNum(100, "Plague population") > 40 + 5 * pCity->healthRate(false, 0))
		{
			pCity->changePopulation(-1);
		}
		// DoC spreadToSurroundings, own cities only
		if (bSpread)
		{
			for (CvCity* pOther = kPlayer.firstCity(&iLoop); pOther != NULL; pOther = kPlayer.nextCity(&iLoop))
			{
				if (pOther != pCity && !isWW2PlagueCity(pOther) && plotDistance(pCity->getX_INLINE(), pCity->getY_INLINE(), pOther->getX_INLINE(), pOther->getY_INLINE()) <= 2)
				{
					infectWW2PlagueCity(pOther, NO_PLAYER, false);
				}
			}
		}
		damageWW2PlagueArea(pCity);
	}

	// DoC spreadBetweenCities: one random connected city within 6 tiles of an infected one
	if (bSpread)
	{
		std::vector<CvCity*> apTargets;
		for (pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (isWW2PlagueCity(pLoopCity))
			{
				continue;
			}
			for (int iI = 0; iI < (int)apInfected.size(); iI++)
			{
				CvCity* pSource = apInfected[iI];
				if (plotDistance(pSource->getX_INLINE(), pSource->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()) <= 6 && pSource->isConnectedTo(pLoopCity))
				{
					apTargets.push_back(pLoopCity);
					break;
				}
			}
		}
		if (!apTargets.empty())
		{
			infectWW2PlagueCity(apTargets[GC.getGameINLINE().getSorenRandNum((int)apTargets.size(), "Plague spread")], NO_PLAYER, false);
		}
	}
}

// AI: value of pCity as a Biological Attack target for pPlane (the caller checked the mission is possible). Nothing
// for a city that already has the plague or whose nation is immune or cured; otherwise crowded cities with many
// troops, doubled for the most dangerous enemy.
int getWW2PlagueTargetValue(const CvUnit* pPlane, const CvCity* pCity)
{
	if (pPlane == NULL || pCity == NULL || isWW2PlagueCity(pCity) || hasWW2PlagueCure(pCity->getTeam()))
	{
		return 0;
	}
	PlayerTypes eOwner = pCity->getOwnerINLINE();
	if (!isWW2PlagueVulnerable(eOwner) && GET_PLAYER(eOwner).getWW2PlagueTurns() <= 0)
	{
		return 0; // immune after an outbreak
	}
	int iValue = pCity->getPopulation() * 2 + std::min(10, pCity->plot()->getNumUnits());
	if (eOwner == getWW2PlagueMainEnemy(pPlane->getOwnerINLINE()))
	{
		iValue = iValue * 2 + 5;
	}
	return iValue;
}
