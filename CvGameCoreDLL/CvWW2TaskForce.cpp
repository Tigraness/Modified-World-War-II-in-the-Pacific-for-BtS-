// CvWW2TaskForce.cpp
// WWII in the Pacific+ (Tigranes, build 24): AI task forces.
//
// A task force is a fixed group of ships of one AI nation: a few of each warship class (carrier, battleship,
// cruiser, destroyer), submarines sailing ahead, and up to four assault transports with troops. It forms in a
// staging port, sails as one stack to the water tile next to its target, bombards for two or three turns while
// its carrier planes strike (the troops stay aboard), then lands: Marines (Amphibious promotion) attack from the
// ships, the other troops land on the tile next to the target and attack from the shore. When the target falls
// it picks the next one; when the troops are spent, the turn limit passes or half its warships are gone, it goes
// back to the staging port and forms again. Badly damaged ships leave it to repair and join again later.
//
// Targets: enemy coastal cities in the same sea, scored by victory city, Japan's oil cities, distance, the
// defenders seen there (an easy target close by is never passed by), the target of the US task force for its
// Allies, and air cover (a carrier fighter aboard, or an own land-based fighter in range). Chosen by weighted
// chance among the best three. Unseen targets are allowed (sailing blind).
//
// Cost: the nation's update loops its units once a turn per forming task force (recruiting and loading), and
// scores the enemy cities only when a task force needs a target. Every ship move pushes a mission or a skip, so
// the group loop cannot spin; the engine's 100-step guard stays as the last net.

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
#include "CvDLLInterfaceIFaceBase.h"
#include "FProfiler.h"
#include "FVariableSystem.h"
#include "FAStarNode.h"

enum WW2ShipClass
{
	WW2SHIP_NONE = 0,
	WW2SHIP_CARRIER,
	WW2SHIP_BATTLESHIP,
	WW2SHIP_CRUISER,
	WW2SHIP_DESTROYER,
	WW2SHIP_SUB,
	WW2SHIP_TRANSPORT,
	NUM_WW2SHIP_CLASSES
};

static const char* s_aszWW2ShipClass[NUM_WW2SHIP_CLASSES] = { "none", "CV", "BB", "CA", "DD", "SS", "AP" };

static int ww2Define(const char* szName, int iDefault)
{
	int iValue = GC.getDefineINT(szName);
	return (iValue > 0) ? iValue : iDefault;
}

// build 31: a listed city of Japan or a vassal, seen by an enemy of Japan, while they own too many victory cities for a
// surrender (build 36)
static bool ww2IsSurrenderTarget(const CvPlayer& kPlayer, const CvCity* pCity)
{
	static int iJapanCiv = -2;
	if (iJapanCiv == -2)
	{
		iJapanCiv = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	return iJapanCiv >= 0 && kPlayer.getCivilizationType() != iJapanCiv && pCity->isWW2SurrenderTarget();
}

static bool ww2IsBigShip(const CvUnit* pUnit);

// build 31: true for AI America from turn WW2_AI_CAPITAL_STRIKE_TURN when Japan and its vassals own few enough victory cities and only its
// carriers and battleships still keep it from surrendering. In game 13 that was so on turn 120: 16 of them were afloat, 7 US
// warships hunted ("too weak"), and about 29 sailed with two task forces against cities the surrender does not need.
static bool ww2OnlyShipsLeft(const CvPlayerAI& kPlayer)
{
	int iFirstTurn = GC.getDefineINT("WW2_AI_CAPITAL_STRIKE_TURN");
	if (!kPlayer.AI_isWW2America() || kPlayer.isHuman() || iFirstTurn <= 0 || GC.getDefineINT("WW2_AI_HUNT_TURNS") <= 0
		|| GC.getGameINLINE().getGameTurn() < iFirstTurn
		|| CvCity::getWW2JapanVictoryCities() > GC.getDefineINT("WW2_AI_SURRENDER_MAX_CITIES"))
	{
		return false;
	}
	int iBig = 0;
	int iJapanCiv = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (iJapanCiv < 0 || !kEnemy.isAlive() || kEnemy.getCivilizationType() != iJapanCiv || !atWar(kEnemy.getTeam(), kPlayer.getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvUnit* pUnit = kEnemy.firstUnit(&iLoop); pUnit != NULL; pUnit = kEnemy.nextUnit(&iLoop))
		{
			if (!pUnit->isDead() && ww2IsBigShip(pUnit))
			{
				iBig++;
			}
		}
	}
	return iBig > GC.getDefineINT("WW2_AI_SURRENDER_MAX_SHIPS");
}

// the class of a ship for task force purposes (NONE for work boats, mine ships, air stations and anything else)
static int ww2ShipClass(const CvUnit* pUnit)
{
	if (pUnit == NULL || pUnit->getDomainType() != DOMAIN_SEA)
	{
		return WW2SHIP_NONE;
	}
	// build 30: the raiders (Hilfskreuzers, every Submarine I and II) raid alone and never join a task force. In the long
	// build 30 run Thor sailed in Japan's TF4 and U-188 in TF1. Every Submarine I and II is a raider now; the I-400 still joins.
	if (isWW2Raider(pUnit))
	{
		return WW2SHIP_NONE;
	}
	// build 32: a Naval Air Station (0 moves) is a base, not a ship. The two in Pearl Harbor counted as carriers and joined
	// America's first task force; a stack moves only when every unit in it can, so it never left port (game of 23 Dec).
	if (pUnit->baseMoves() <= 0)
	{
		return WW2SHIP_NONE;
	}
	switch (pUnit->getUnitInfo().getDefaultUnitAIType())
	{
	case UNITAI_ATTACK_SEA:
	case UNITAI_RESERVE_SEA:
	case UNITAI_ESCORT_SEA:
	case UNITAI_CARRIER_SEA:
	case UNITAI_ASSAULT_SEA:
		break;
	default:
		return WW2SHIP_NONE;
	}
	bool bInvisible = (pUnit->getInvisibleType() != NO_INVISIBLE);
	if (pUnit->cargoSpace() > 0 && pUnit->domainCargo() == DOMAIN_LAND && !bInvisible)
	{
		return WW2SHIP_TRANSPORT;
	}
	if (!pUnit->canFight())
	{
		return WW2SHIP_NONE;
	}
	if (bInvisible)
	{
		return WW2SHIP_SUB;
	}
	if (pUnit->cargoSpace() > 0 && pUnit->domainCargo() == DOMAIN_AIR)
	{
		return WW2SHIP_CARRIER;
	}
	int iBombard = pUnit->getUnitInfo().getBombardRate();
	if (iBombard >= 14)
	{
		return WW2SHIP_BATTLESHIP;
	}
	if (iBombard >= 8)
	{
		return WW2SHIP_CRUISER;
	}
	return WW2SHIP_DESTROYER;
}

static bool ww2IsWarship(int iClass)
{
	return iClass == WW2SHIP_CARRIER || iClass == WW2SHIP_BATTLESHIP || iClass == WW2SHIP_CRUISER || iClass == WW2SHIP_DESTROYER;
}

static bool ww2IsInterceptor(const CvUnit* pUnit)
{
	return pUnit->getDomainType() == DOMAIN_AIR && pUnit->getUnitInfo().getInterceptionProbability() > 0;
}

// the land units a task force carries: attack, city attack and counter units (no artillery, no garrison)
// build 31: and no Flak. Its AI role is "counter", so in seven 22 Dec 2026 games Truk's Flak took the Kido Butai's only
// place aboard, sailed against Midway as its landing troop and never got ashore.
static bool ww2IsLandingTroop(const CvUnit* pUnit)
{
	if (pUnit->getDomainType() != DOMAIN_LAND || !pUnit->canFight() || pUnit->getUnitInfo().getInterceptionProbability() >= 10)
	{
		return false;
	}
	if (GET_PLAYER(pUnit->getOwnerINLINE()).AI_ww2IsOpeningDraftee(pUnit))
	{
		return false; // build 31: it flies from Tokyo, no ship takes it before
	}
	switch (pUnit->AI_getUnitAIType())
	{
	case UNITAI_ATTACK:
	case UNITAI_ATTACK_CITY:
	case UNITAI_COUNTER:
		return true;
	default:
		return false;
	}
}

static CvPlot* ww2Plot(int iIndex)
{
	return (iIndex >= 0) ? GC.getMapINLINE().plotByIndexINLINE(iIndex) : NULL;
}

static int ww2PlotIndex(const CvPlot* pPlot)
{
	return (pPlot != NULL) ? GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE()) : -1;
}

static const char* ww2StateName(int iState)
{
	switch (iState)
	{
	case WW2TF_FORMING: return "forming";
	case WW2TF_SAILING: return "sailing";
	case WW2TF_SOFTENING: return "softening";
	case WW2TF_LANDING: return "landing";
	case WW2TF_RETURNING: return "returning";
	default: return "?";
	}
}

// "CIVILIZATION_JAPAN:32;CIVILIZATION_AMERICA:0" -> the turn this civilization starts using task forces, -1 never
static int ww2TaskForceStartTurn(CivilizationTypes eCiv)
{
	static bool bInit = false;
	static std::vector<std::pair<int, int> > s_aCivTurns;
	if (!bInit)
	{
		bInit = true;
		const char* szList = GC.getDefineSTRING("WW2_AI_TASKFORCE_CIVS");
		if (szList != NULL)
		{
			CvString szAll(szList);
			std::string sAll(szAll.GetCString());
			size_t iPos = 0;
			while (iPos < sAll.size())
			{
				size_t iEnd = sAll.find(';', iPos);
				if (iEnd == std::string::npos)
				{
					iEnd = sAll.size();
				}
				std::string sItem = sAll.substr(iPos, iEnd - iPos);
				size_t iColon = sItem.find(':');
				std::string sCiv = (iColon == std::string::npos) ? sItem : sItem.substr(0, iColon);
				int iTurn = (iColon == std::string::npos) ? 0 : atoi(sItem.substr(iColon + 1).c_str());
				int iCiv = GC.getInfoTypeForString(sCiv.c_str());
				if (iCiv >= 0)
				{
					s_aCivTurns.push_back(std::make_pair(iCiv, iTurn));
				}
				iPos = iEnd + 1;
			}
		}
	}
	for (size_t i = 0; i < s_aCivTurns.size(); i++)
	{
		if (s_aCivTurns[i].first == (int)eCiv)
		{
			return s_aCivTurns[i].second;
		}
	}
	return -1;
}

// "74,33" -> plot index, -1 if not set
static int ww2DefinePlot(const char* szName)
{
	const char* szText = GC.getDefineSTRING(szName);
	if (szText == NULL)
	{
		return -1;
	}
	int iX = -1, iY = -1;
	if (sscanf(szText, "%d,%d", &iX, &iY) != 2)
	{
		return -1;
	}
	CvPlot* pPlot = GC.getMapINLINE().plot(iX, iY);
	return (pPlot != NULL) ? ww2PlotIndex(pPlot) : -1;
}

// build 31: a setting of the Commonwealth's land front 0 (Burma) or 1 (New Guinea), or of Japan's front 2 or China's front 3 (north Burma)
static const char* ww2FrontName(int iFront)
{
	return (iFront == 0) ? "BURMA" : ((iFront == 1) ? "GUINEA" : ((iFront == 2) ? "JAPAN_BURMA" : "CHINA_BURMA"));
}

static int ww2FrontDefine(int iFront, const char* szName, int iDefault)
{
	CvString szDefine;
	szDefine.Format("WW2_AI_%s_%s", ww2FrontName(iFront), szName);
	return ww2Define(szDefine.GetCString(), iDefault);
}

// build 31: city number iCity of the front's chain, in the order they are taken; NULL after the last
static CvPlot* ww2FrontPlot(int iFront, int iCity)
{
	CvString szDefine;
	szDefine.Format("WW2_AI_%s_CITY_%d", ww2FrontName(iFront), iCity + 1);
	int iPlot = ww2DefinePlot(szDefine.GetCString());
	return (iPlot >= 0) ? GC.getMapINLINE().plotByIndexINLINE(iPlot) : NULL;
}

// counts of a task force's ships in one place (pAt NULL: anywhere)
struct WW2TaskForceCount
{
	int aiClass[NUM_WW2SHIP_CLASSES];
	int iTroops;		// land units aboard its transports
	int iGuns;			// build 35: of iTroops, those that do not land (artillery, garrison) and go ashore again (ww2LoadTroops)
	int iCapacity;		// land cargo room of its transports
	int iFighters;		// interceptors aboard its carriers
	int iPlanes;		// all planes aboard its carriers
	int iMacArthur;		// build 32: 1 with MacArthur aboard (his place is not in iCapacity)
	std::vector<std::pair<int, int> > aiPlaneTypes; // build 26: (unit type, number) of the planes aboard, for the log
	WW2TaskForceCount() : iTroops(0), iGuns(0), iCapacity(0), iFighters(0), iPlanes(0), iMacArthur(0)

	{
		for (int i = 0; i < NUM_WW2SHIP_CLASSES; i++)
		{
			aiClass[i] = 0;
		}
	}
	int warships() const
	{
		return aiClass[WW2SHIP_CARRIER] + aiClass[WW2SHIP_BATTLESHIP] + aiClass[WW2SHIP_CRUISER] + aiClass[WW2SHIP_DESTROYER];
	}
};

static void ww2CountTaskForce(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF, const CvSelectionGroup* pOnlyGroup, WW2TaskForceCount& kCount)
{
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit == NULL)
		{
			continue;
		}
		int iClass = ww2ShipClass(pUnit);
		if (pOnlyGroup != NULL && pUnit->getGroup() != pOnlyGroup && iClass != WW2SHIP_SUB)
		{
			continue;
		}
		kCount.aiClass[iClass]++;
		if (iClass == WW2SHIP_TRANSPORT)
		{
			kCount.iCapacity += pUnit->cargoSpace();
			kCount.iTroops += pUnit->getCargo();
			if (pUnit->hasCargo())
			{
				std::vector<CvUnit*> aAboard;
				pUnit->getCargoUnits(aAboard);
				for (size_t j = 0; j < aAboard.size(); j++)
				{
					if (!ww2IsLandingTroop(aAboard[j]) && aAboard[j]->getUnitType() != getWW2MacArthurType())
					{
						kCount.iGuns++;
					}
				}
			}
			// build 30: MacArthur aboard is no troop and his place is no room for one
			CvUnit* pWW2Mac = (pUnit->hasCargo()) ? getWW2MacArthur() : NULL;
			if (pWW2Mac != NULL && pWW2Mac->getTransportUnit() == pUnit)
			{
				kCount.iCapacity--;
				kCount.iTroops--;
				kCount.iMacArthur = 1;
			}
		}
		else if (iClass == WW2SHIP_CARRIER && pUnit->hasCargo())
		{
			std::vector<CvUnit*> aCargo;
			pUnit->getCargoUnits(aCargo);
			for (size_t j = 0; j < aCargo.size(); j++)
			{
				kCount.iPlanes++;
				if (ww2IsInterceptor(aCargo[j]))
				{
					kCount.iFighters++;
				}
				bool bFound = false;
				for (size_t k = 0; k < kCount.aiPlaneTypes.size() && !bFound; k++)
				{
					if (kCount.aiPlaneTypes[k].first == (int)aCargo[j]->getUnitType())
					{
						kCount.aiPlaneTypes[k].second++;
						bFound = true;
					}
				}
				if (!bFound)
				{
					kCount.aiPlaneTypes.push_back(std::make_pair((int)aCargo[j]->getUnitType(), 1));
				}
			}
		}
	}
}

static CvString ww2CountText(const WW2TaskForceCount& kCount)
{
	CvString szText;
	szText.Format("%d warships (%d CV, %d BB, %d CA, %d DD), %d SS, %d transports with %d of %d troops, %d planes (%d fighters)",
		kCount.warships(), kCount.aiClass[WW2SHIP_CARRIER], kCount.aiClass[WW2SHIP_BATTLESHIP], kCount.aiClass[WW2SHIP_CRUISER],
		kCount.aiClass[WW2SHIP_DESTROYER], kCount.aiClass[WW2SHIP_SUB], kCount.aiClass[WW2SHIP_TRANSPORT], kCount.iTroops,
		kCount.iCapacity, kCount.iPlanes, kCount.iFighters);
	// build 26 (Tigran: the Kido Butai line said "0 fighters" with 18 planes): name the planes aboard, the
	// fighters being those with an interception chance (the A6M Zeros), so the count can be checked
	for (size_t k = 0; k < kCount.aiPlaneTypes.size(); k++)
	{
		const CvUnitInfo& kInfo = GC.getUnitInfo((UnitTypes)kCount.aiPlaneTypes[k].first);
		CvString szType;
		szType.Format("%s%d %S%s", (k == 0) ? ": " : ", ", kCount.aiPlaneTypes[k].second, kInfo.getDescription(),
			(kInfo.getInterceptionProbability() > 0) ? " (fighter)" : "");
		szText += szType;
	}
	return szText;

}

static CvString ww2CityText(const CvPlot* pPlot)
{
	CvString szText;
	if (pPlot == NULL)
	{
		szText = "none";
	}
	else if (pPlot->getPlotCity() != NULL)
	{
		szText.Format("%S (%d,%d)", CvWString(pPlot->getPlotCity()->getName()).GetCString(), pPlot->getX_INLINE(), pPlot->getY_INLINE());
	}
	else
	{
		szText.Format("(%d,%d)", pPlot->getX_INLINE(), pPlot->getY_INLINE());
	}
	return szText;
}

// visible enemy defenders in a plot, -1 if the plot is not visible to this team
static int ww2SeenDefenders(const CvPlot* pPlot, TeamTypes eTeam)
{
	if (!pPlot->isVisible(eTeam, false))
	{
		return -1;
	}
	int iCount = 0;
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canDefend()
			&& atWar(pLoopUnit->getTeam(), eTeam) && !pLoopUnit->isInvisible(eTeam, false))
		{
			iCount++;
		}
	}
	return iCount;
}

// build 35 (Tigran, Guadalcanal: "they killed defender from naval bombardement but landed next to city, not inside"): a
// task force's target with no land unit left that could defend it (ww2SeenDefenders 0) is open, and a troop takes it at
// once instead of going ashore beside it. With nothing enemy there, a plain move takes it. With only ships in port (or
// workers), the plain move is refused (the game still sees enemy units there) and an attack order finds no defender to
// fight, so the troop moves in the way the game moves an attacker into a tile whose last defender just died
// (CvUnit::updateCombat): the city is taken and the ships in port are lost. Returns true only once the troop is in the
// city. Cost: one or two canMoveInto checks; no path search when it fails, and nothing is retried, so no loop.
static bool ww2EnterOpenCity(CvUnit* pTroop, CvPlot* pTarget)
{
	if (pTroop == NULL || pTarget == NULL || !pTroop->canMove() || pTroop->isNoCapture() || pTroop->getDomainType() != DOMAIN_LAND)
	{
		return false;
	}
	if (pTroop->getGroup()->getNumUnits() > 1)
	{
		pTroop->joinGroup(NULL);
	}
	if (pTroop->canMoveInto(pTarget, false))
	{
		pTroop->getGroup()->pushMission(MISSION_MOVE_TO, pTarget->getX_INLINE(), pTarget->getY_INLINE());
	}
	else if (pTroop->canMoveInto(pTarget, true))
	{
		pTroop->getGroup()->groupMove(pTarget, true, NULL);
	}
	else
	{
		return false;
	}
	if (!pTroop->atPlot(pTarget))
	{
		pTroop->getGroup()->clearMissionQueue(); // it did not get in: the caller lands it or holds it as before
		return false;
	}
	return true;
}

// build 26: the strength of the troops aboard the task force's transports, and of the defenders the team sees in
// the target (with the city's and the tile's defense bonuses, so the bombardment counts); -1 when not seen
static int ww2TroopStrength(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF)
{
	int iStrength = 0;
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit == NULL || ww2ShipClass(pUnit) != WW2SHIP_TRANSPORT || !pUnit->hasCargo())
		{
			continue;
		}
		std::vector<CvUnit*> aCargo;
		pUnit->getCargoUnits(aCargo);
		for (size_t j = 0; j < aCargo.size(); j++)
		{
			if (aCargo[j]->getDomainType() == DOMAIN_LAND && aCargo[j]->canAttack())
			{
				iStrength += aCargo[j]->currCombatStr(NULL, NULL);
			}
		}
	}
	return iStrength;
}

static int ww2DefenderStrength(const CvPlot* pPlot, TeamTypes eTeam)
{
	if (!pPlot->isVisible(eTeam, false))
	{
		return -1;
	}
	int iStrength = 0;
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canDefend()
			&& atWar(pLoopUnit->getTeam(), eTeam) && !pLoopUnit->isInvisible(eTeam, false))
		{
			iStrength += pLoopUnit->currCombatStr(pPlot, NULL);
		}
	}
	return iStrength;
}

// build 31: the troops of the other task forces of this nation and its team (USA, Commonwealth and Dutch are one) on
// their way to or at a target. bThere: only those that have bombarded it long enough to land as well.
// pbSailing (may be NULL): one of them is still on its way.
static int ww2PartnerStrength(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF, int iTargetPlot, bool bThere, bool* pbSailing)
{
	int iStrength = 0;
	if (pbSailing != NULL)
	{
		*pbSailing = false;
	}
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		const CvPlayerAI& kAlly = GET_PLAYER((PlayerTypes)iP);
		if (!kAlly.isAlive() || kAlly.getTeam() != kPlayer.getTeam())
		{
			continue;
		}
		for (int i = 0; i < kAlly.AI_ww2NumTaskForces(); i++)
		{
			const CvWW2TaskForce* pOther = kAlly.AI_ww2TaskForceAt(i);
			if (pOther == NULL || pOther == &kTF || pOther->iTargetPlot < 0 || pOther->iTargetPlot != iTargetPlot || pOther->iState == WW2TF_RETURNING)
			{
				continue;
			}
			if (pOther->iState == WW2TF_SAILING && pbSailing != NULL)
			{
				*pbSailing = true;
			}
			if (bThere && ((pOther->iState != WW2TF_SOFTENING && pOther->iState != WW2TF_LANDING) || pOther->iSoftenTurns < ww2Define("WW2_AI_TF_SOFTEN_TURNS", 2)))
			{
				continue;
			}
			iStrength += ww2TroopStrength(kAlly, *pOther);
		}
	}
	return iStrength;
}

int CvPlayerAI::AI_ww2KnownStrength(const CvPlot* pPlot) const
{
	int iStrength = ww2DefenderStrength(pPlot, getTeam());
	if (iStrength >= 0)
	{
		return iStrength;
	}
	std::map<int, int>::const_iterator it = m_mapWW2MetStrength.find(ww2PlotIndex(pPlot));
	return (it != m_mapWW2MetStrength.end()) ? it->second : 0;
}

int CvPlayerAI::AI_ww2MetStrength(int iPlot) const
{
	std::map<int, int>::const_iterator it = m_mapWW2MetStrength.find(iPlot);
	return (it != m_mapWW2MetStrength.end()) ? it->second : 0;
}

void CvPlayerAI::AI_ww2SetMetStrength(int iPlot, int iStrength)
{
	if (iStrength > 0)
	{
		m_mapWW2MetStrength[iPlot] = iStrength;
	}
	else
	{
		m_mapWW2MetStrength.erase(iPlot);
	}
}

// build 31: a surrender city whose known defenders are too many for one full task force: two may go there together
static bool ww2NeedsTwoTaskForces(const CvPlayerAI& kPlayer, const CvCity* pCity)
{
	if (!ww2IsSurrenderTarget(kPlayer, pCity))
	{
		return false;
	}
	int iFull = kPlayer.AI_ww2TaskForceTransports() * (kPlayer.AI_isWW2America() ? 2 : 1) * ww2Define("WW2_AI_TF_TROOP_STRENGTH", 3000);
	return kPlayer.AI_ww2KnownStrength(pCity->plot()) * 100 > iFull * 80;
}

// build 31: Japanese carriers and battleships seen in a city's port (they are lost when the city falls)
static int ww2CapitalShipsInPort(const CvPlot* pPlot, TeamTypes eTeam)
{
	if (!pPlot->isVisible(eTeam, false))
	{
		return 0;
	}
	int iCount = 0;
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && atWar(pLoopUnit->getTeam(), eTeam) && !pLoopUnit->isInvisible(eTeam, false))
		{
			int iClass = ww2ShipClass(pLoopUnit);
			if (iClass == WW2SHIP_CARRIER || iClass == WW2SHIP_BATTLESHIP)
			{
				iCount++;
			}
		}
	}
	return iCount;
}

void CvPlayerAI::AI_ww2NotePortShips()
{
	int iFirstTurn = GC.getDefineINT("WW2_AI_CAPITAL_STRIKE_TURN");
	CvPlayer& kJapan = GET_PLAYER((PlayerTypes)0);
	if (iFirstTurn <= 0 || GC.getGameINLINE().getGameTurn() < iFirstTurn || !kJapan.isAlive() || !atWar(kJapan.getTeam(), getTeam()))
	{
		m_mapWW2PortShips.clear();
		return;
	}
	int iLoop;
	for (CvCity* pCity = kJapan.firstCity(&iLoop); pCity != NULL; pCity = kJapan.nextCity(&iLoop))
	{
		CvPlot* pPlot = pCity->plot();
		if (pPlot->isVisible(getTeam(), false))
		{
			int iShips = ww2CapitalShipsInPort(pPlot, getTeam());
			int iPlot = ww2PlotIndex(pPlot);
			if (iShips > 0)
			{
				m_mapWW2PortShips[iPlot] = GC.getGameINLINE().getGameTurn() * 100 + std::min(99, iShips);
			}
			else
			{
				m_mapWW2PortShips.erase(iPlot);
			}
		}
	}
}

int CvPlayerAI::AI_ww2KnownPortShips(const CvPlot* pPlot) const
{
	if (pPlot->isVisible(getTeam(), false))
	{
		return ww2CapitalShipsInPort(pPlot, getTeam());
	}
	std::map<int, int>::const_iterator it = m_mapWW2PortShips.find(ww2PlotIndex(pPlot));
	if (it == m_mapWW2PortShips.end() || GC.getGameINLINE().getGameTurn() - it->second / 100 > ww2Define("WW2_AI_PORT_SHIPS_MEMORY", 6))
	{
		return 0;
	}
	return it->second % 100;
}

static bool ww2HasEnemyUnit(const CvPlot* pPlot, PlayerTypes ePlayer)

{
	return pPlot->isVisibleEnemyUnit(ePlayer);
}

// the best water tile next to the target for the stack, and the land tile next to both for the troops
static bool ww2PickApproach(const CvPlayerAI& kPlayer, const CvPlot* pTarget, int iWaterArea, const CvPlot* pFrom, int& iBombardPlot, int& iLandingPlot)
{
	iBombardPlot = -1;
	iLandingPlot = -1;
	int iBestValue = MIN_INT;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pWater = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iI);
		if (pWater == NULL || !pWater->isWater() || pWater->getArea() != iWaterArea || pWater->isImpassable())
		{
			continue;
		}
		if (ww2HasEnemyUnit(pWater, kPlayer.getID()))
		{
			continue;
		}
		int iValue = 0;
		CvPlot* pBestLand = NULL;
		int iBestLand = MIN_INT;
		for (int iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
		{
			CvPlot* pLand = plotDirection(pWater->getX_INLINE(), pWater->getY_INLINE(), (DirectionTypes)iJ);
			if (pLand == NULL || pLand->isWater() || pLand->isCity() || pLand->isImpassable() || pLand == pTarget)
			{
				continue;
			}
			if (stepDistance(pLand->getX_INLINE(), pLand->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) != 1)
			{
				continue;
			}
			if (ww2HasEnemyUnit(pLand, kPlayer.getID()))
			{
				continue;
			}
			int iLand = pLand->defenseModifier(kPlayer.getTeam(), false);
			if (iLand > iBestLand)
			{
				iBestLand = iLand;
				pBestLand = pLand;
			}
		}
		if (pBestLand != NULL)
		{
			iValue += 1000 + iBestLand;
		}
		if (pFrom != NULL)
		{
			iValue -= 10 * plotDistance(pFrom->getX_INLINE(), pFrom->getY_INLINE(), pWater->getX_INLINE(), pWater->getY_INLINE());
		}
		if (iValue > iBestValue)
		{
			iBestValue = iValue;
			iBombardPlot = ww2PlotIndex(pWater);
			iLandingPlot = ww2PlotIndex(pBestLand);
		}
	}
	return iBombardPlot >= 0;
}

// does the city touch this water area?
static bool ww2CityOnWater(const CvCity* pCity, int iWaterArea)
{
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pAdjacent = plotDirection(pCity->getX_INLINE(), pCity->getY_INLINE(), (DirectionTypes)iI);
		if (pAdjacent != NULL && pAdjacent->isWater() && pAdjacent->getArea() == iWaterArea)
		{
			return true;
		}
	}
	return false;
}

// build 27: the sea a ship is on. A ship in port (or in a fort) stands on a land tile, whose area is the island or
// continent, not the sea. Build 24-26 compared such areas with seas in a few places, so ships in port were left out:
// the Kido Butai never collected its waiting fast transports (build 26, 5 of 5 games), and ships in port were not
// counted or recruited for a task force. For a land tile this is its largest neighbouring sea (a city's waterArea).
static int ww2SeaArea(const CvPlot* pPlot)
{
	if (pPlot == NULL)
	{
		return -1;
	}
	if (pPlot->isWater())
	{
		return pPlot->getArea();
	}
	CvCity* pCity = pPlot->getPlotCity();
	if (pCity != NULL)
	{
		return (pCity->waterArea() != NULL) ? pCity->waterArea()->getID() : -1;
	}
	int iBest = -1;
	int iBestSize = 0;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pAdjacent = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iI);
		if (pAdjacent != NULL && pAdjacent->isWater() && pAdjacent->area() != NULL && pAdjacent->area()->getNumTiles() > iBestSize)
		{
			iBestSize = pAdjacent->area()->getNumTiles();
			iBest = pAdjacent->getArea();
		}
	}
	return iBest;
}

// build 27: is a ship on this plot on that sea (at sea in it, or in a port or fort touching it)?
static bool ww2PlotOnSea(const CvPlot* pPlot, int iWaterArea)
{
	if (pPlot == NULL || iWaterArea < 0)
	{
		return false;
	}
	if (pPlot->isWater())
	{
		return pPlot->getArea() == iWaterArea;
	}
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pAdjacent = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iI);
		if (pAdjacent != NULL && pAdjacent->isWater() && pAdjacent->getArea() == iWaterArea)
		{
			return true;
		}
	}
	return false;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// player side
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CvPlayerAI::AI_ww2UsesTaskForces() const
{
	if (isHuman() || isBarbarian() || !isAlive())
	{
		return false;
	}
	int iStart = ww2TaskForceStartTurn(getCivilizationType());
	return iStart >= 0 && GC.getGameINLINE().getGameTurn() >= iStart;
}

// build 30 (Tigran, 21 Dec: "the rest is a go"): the transports one task force takes. The AI US takes
// WW2_AI_TF_TRANSPORTS_US (6, so 12 troops a sortie) because its West Coast and Hawaii held 20 to 40 idle troops in
// the long runs; everyone else keeps WW2_AI_TF_TRANSPORTS (4).
int CvPlayerAI::AI_ww2TaskForceTransports() const
{
	if (AI_isWW2America())
	{
		return ww2Define("WW2_AI_TF_TRANSPORTS_US", 6);
	}
	if (getID() == 2)
	{
		// build 31: the Commonwealth's transports carry one unit each, so 4 of them brought 4 troops to Rangoon (22 Dec
		// 2026 game) and bombarded it for 10 turns without ever being strong enough to land
		return ww2Define("WW2_AI_TF_TRANSPORTS_UK", 6);
	}
	return ww2Define("WW2_AI_TF_TRANSPORTS", 4);
}

int CvPlayerAI::AI_ww2NumTaskForces() const
{
	return (int)m_aWW2TaskForces.size();
}

CvWW2TaskForce* CvPlayerAI::AI_ww2TaskForceAt(int iIndex)
{
	return (iIndex >= 0 && iIndex < (int)m_aWW2TaskForces.size()) ? &m_aWW2TaskForces[iIndex] : NULL;
}

const CvWW2TaskForce* CvPlayerAI::AI_ww2TaskForceAt(int iIndex) const
{
	return (iIndex >= 0 && iIndex < (int)m_aWW2TaskForces.size()) ? &m_aWW2TaskForces[iIndex] : NULL;
}

int CvPlayerAI::AI_ww2TaskForceIndex(const CvUnit* pUnit) const
{
	if (pUnit == NULL || pUnit->getOwnerINLINE() != getID() || m_aWW2TaskForces.empty())
	{
		return -1;
	}
	int iID = pUnit->getID();
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		const std::vector<int>& aiMembers = m_aWW2TaskForces[i].aiMembers;
		for (size_t j = 0; j < aiMembers.size(); j++)
		{
			if (aiMembers[j] == iID)
			{
				return (int)i;
			}
		}
	}
	return -1;
}

void CvPlayerAI::AI_ww2TaskForceLog(const CvWW2TaskForce& kTF, const char* szText) const
{
	CvString szLine;
	szLine.Format("Turn %d (%s) %S TF%d [%s]: %s\n", GC.getGameINLINE().getGameTurn(),
		GC.getGameINLINE().ww2DateText(GC.getGameINLINE().getGameTurn()).GetCString(),
		getCivilizationShortDescription(), kTF.iID, ww2StateName(kTF.iState), szText);
	gDLL->logMsg("WW2_TaskForce.log", szLine);
}

// a forming task force short of troops: its staging port (in this sea, if given)
// Build 35: guns aboard no longer fill the seats. The old AI orders put the port's artillery aboard every turn and
// ww2LoadTroops puts it ashore at the start of the next one. In between, the force for Guadalcanal showed "4 of 4 troops"
// with no landing troop aboard (27 Dec 2026, all five games). While that is so, nothing is flown or shipped to it.
CvCity* CvPlayerAI::AI_ww2TaskForceTroopPort(const CvArea* pWaterArea) const
{
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		const CvWW2TaskForce& kTF = m_aWW2TaskForces[i];
		if (kTF.iState != WW2TF_FORMING || kTF.iTargetPlot < 0)
		{
			continue;
		}
		CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
		CvCity* pPort = (pStaging != NULL) ? pStaging->getPlotCity() : NULL;
		if (pPort == NULL || pPort->getOwnerINLINE() != getID())
		{
			continue;
		}
		if (pWaterArea != NULL && !ww2CityOnWater(pPort, pWaterArea->getID()))
		{
			continue;
		}
		WW2TaskForceCount kCount;
		ww2CountTaskForce(*this, kTF, NULL, kCount);
		int iWaiting = 0;
		CLLNode<IDInfo>* pUnitNode = pStaging->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pStaging->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getID() && !pLoopUnit->isCargo() && ww2IsLandingTroop(pLoopUnit))
			{
				iWaiting++;
			}
		}
		int iWanted = (kCount.iCapacity > 0) ? kCount.iCapacity : 2 * AI_ww2TaskForceTransports();
		if (kCount.iTroops - kCount.iGuns + iWaiting < iWanted)
		{
			return pPort;
		}
	}
	return NULL;
}

// WWII in the Pacific+ (Tigranes, build 31): true if one of our task forces is forming in this port and the landing troops
// here are no more than it can carry. In the 22 Dec 2026 game the Commonwealth's ships waited in Akyab, Onslow and Port
// Blair for up to 30 turns with 0 troops aboard: troops flown in left again for the armies in Burma and New Guinea, and
// only the first task force on the list kept any. Not for Japan.
bool CvPlayerAI::AI_ww2PortKeepsTroops(const CvPlot* pPlot) const
{
	if (pPlot == NULL || getID() == (PlayerTypes)0 || isHuman())
	{
		return false;
	}
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		const CvWW2TaskForce& kTF = m_aWW2TaskForces[i];
		if (kTF.iState != WW2TF_FORMING || ww2Plot(kTF.iStagingPlot) != pPlot)
		{
			continue;
		}
		WW2TaskForceCount kCount;
		ww2CountTaskForce(*this, kTF, NULL, kCount);
		int iWaiting = 0;
		CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getID() && !pLoopUnit->isCargo() && ww2IsLandingTroop(pLoopUnit))
			{
				iWaiting++;
			}
		}
		int iWanted = (kCount.iCapacity > 0) ? kCount.iCapacity : 2 * AI_ww2TaskForceTransports();
		return kCount.iTroops - kCount.iGuns + iWaiting <= iWanted;
	}
	// build 35: the troops for Guadalcanal wait in Pearl Harbor for a task force that is still to form
	CvCity* pHub = AI_ww2FirstTargetHub();
	return pHub != NULL && pHub->plot() == pPlot;
}

// WWII in the Pacific+ (Tigranes, build 31): the land defenders a captured city keeps when ships load troops there. In
// the 22 Dec 2026 game the US took Saipan, Kwajalein and Iwo Jima, sailed on with all but 1 to 3 units and lost all three
// again. A victory or surrender city taken by an enemy of Japan now keeps WW2_AI_VC_GARRISON; any other iDefault.
// Build 36: SYDNEY keeps WW2_AI_HOME_FORTRESS_UNITS, captured or not.
static int ww2PortGarrison(const CvCity* pCity, int iDefault)
{
	if (pCity != NULL && GET_PLAYER(pCity->getOwnerINLINE()).AI_ww2HomeFortress() == pCity)
	{
		iDefault = std::max(iDefault, GC.getDefineINT("WW2_AI_HOME_FORTRESS_UNITS"));
	}
	if (pCity == NULL || pCity->getOwnerINLINE() == (PlayerTypes)0 || pCity->getPreviousOwner() == NO_PLAYER
		|| pCity->getGameTurnAcquired() <= GC.getGameINLINE().getStartTurn() || !(pCity->isWW2Objective() || pCity->isWW2SurrenderCity()))
	{
		return iDefault;
	}
	return std::max(iDefault, ww2Define("WW2_AI_VC_GARRISON", 5));
}

// WWII in the Pacific+ (Tigranes, build 31; Tigran, on Midway: "even the odds"). Truk, where the Kido Butai forms for
// Midway, has one Marine unit, often gone by then, and Tokyo's one airlift a turn went to the newly taken cities in the
// south. From turn WW2_AI_MIDWAY_JAPAN_TROOPS_TURN until that force sails, Tokyo flies its Marines and infantry there
// (ordinary airlifts of units it has) until WW2_AI_MIDWAY_JAPAN_TROOPS landing troops stand there or are aboard.
// The port (NULL: no more needed).
static CvPlot* ww2KidoButaiMidwayPort(const CvPlayerAI& kPlayer);
static CvPlot* ww2KidoButaiRally(const CvPlayerAI& kPlayer);

// WWII in the Pacific+ (Tigranes, build 31; Tigran: "Change Saigon to a place it can join with Yamato and fast
// transports", "Ok Truk it is"): with the rally at the Midway port (Truk) the Kido Butai leaves Tokyo with Yamato, waits
// in Truk for the fast transports, which go there straight from their opening landings, and sails for Midway. No trip south.
static bool ww2KidoButaiToTruk(const CvPlayerAI& kPlayer)
{
	CvPlot* pRally = ww2KidoButaiRally(kPlayer);
	return pRally != NULL && pRally == ww2KidoButaiMidwayPort(kPlayer);
}

// the port the fast transports sail to: Truk from the start, while the fleet still gathers in Tokyo
static CvPlot* ww2FastTransportPort(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF)
{
	if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && kPlayer.AI_ww2KidoButaiPhase() == 0 && ww2KidoButaiToTruk(kPlayer))
	{
		return ww2KidoButaiRally(kPlayer);
	}
	return ww2Plot(kTF.iStagingPlot);
}

bool CvPlayerAI::AI_ww2KidoButaiGoesSouth() const
{
	return AI_ww2KidoButaiState() == 1 && AI_ww2KidoButaiPhase() == 0 && !ww2KidoButaiToTruk(*this);
}

// WWII in the Pacific+ (Tigranes, build 32; Tigran, on Midway: "needs to be 50-50"): the AI Kido Butai takes at most
// WW2_AI_MIDWAY_JAPAN_TROOPS landing troops to Midway. In the 22 Dec 2026 games Japan never took it with 0 or 1, took it in 4
// of 5 games with 2 and in all with 3, and every troop in Truk boarded. -1: no limit (another force, target or 0 troops).
static int ww2MidwayTroopLimit(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF)
{
	int iLimit = GC.getDefineINT("WW2_AI_MIDWAY_JAPAN_TROOPS");
	return ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && kPlayer.AI_ww2KidoButaiPhase() == 1 && iLimit > 0) ? iLimit : -1;
}

// the landing troops aboard this force's transports on this plot
static void ww2TroopsAboardAt(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF, const CvPlot* pPlot, std::vector<CvUnit*>& apTroops)
{
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit == NULL || !pUnit->hasCargo() || pUnit->plot() != pPlot || ww2ShipClass(pUnit) != WW2SHIP_TRANSPORT)
		{
			continue;
		}
		std::vector<CvUnit*> aCargo;
		pUnit->getCargoUnits(aCargo);
		for (size_t j = 0; j < aCargo.size(); j++)
		{
			if (ww2IsLandingTroop(aCargo[j]))
			{
				apTroops.push_back(aCargo[j]);
			}
		}
	}
}

// asked whenever an AI unit wants to board, so that no unit goes aboard on its own either
bool CvPlayerAI::AI_ww2MidwayTroopsFull(const CvUnit* pTransport) const
{
	int iIndex = (pTransport != NULL && !isHuman()) ? AI_ww2TaskForceIndex(pTransport) : -1;
	int iLimit = (iIndex >= 0) ? ww2MidwayTroopLimit(*this, m_aWW2TaskForces[iIndex]) : -1;
	if (iLimit < 0 || ww2ShipClass(pTransport) != WW2SHIP_TRANSPORT)
	{
		return false;
	}
	std::vector<CvUnit*> apTroops;
	ww2TroopsAboardAt(*this, m_aWW2TaskForces[iIndex], pTransport->plot(), apTroops);
	return (int)apTroops.size() >= iLimit;
}

CvCity* CvPlayerAI::AI_ww2MidwayTroopPort() const
{
	int iWanted = GC.getDefineINT("WW2_AI_MIDWAY_JAPAN_TROOPS");
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iPhase = AI_ww2KidoButaiPhase();
	if (iWanted <= 0 || !AI_ww2IsJapanAI() || iPhase > 1 || iTurn > ww2Define("WW2_AI_MIDWAY_MAGIC_UNTIL", 40)
		|| iTurn < ww2Define("WW2_AI_MIDWAY_JAPAN_TROOPS_TURN", 28))
	{
		return NULL;
	}
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		const CvWW2TaskForce& kTF = m_aWW2TaskForces[i];
		if (!(kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) || (iPhase == 1 && kTF.iState != WW2TF_FORMING))
		{
			continue;
		}
		CvPlot* pStaging = (iPhase == 1) ? ww2Plot(kTF.iStagingPlot) : ww2KidoButaiMidwayPort(*this);
		CvCity* pPort = (pStaging != NULL) ? pStaging->getPlotCity() : NULL;
		if (pPort == NULL || pPort->getOwnerINLINE() != getID() || pPort->getMaxAirlift() > 0)
		{
			return NULL;
		}
		int iTroops = 0;
		if (iPhase == 1) // before that, the troops aboard are for Singapore or Batavia
		{
			WW2TaskForceCount kCount;
			ww2CountTaskForce(*this, kTF, NULL, kCount);
			iTroops = kCount.iTroops;
		}
		CLLNode<IDInfo>* pUnitNode = pStaging->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pStaging->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getID() && !pLoopUnit->isCargo() && ww2IsLandingTroop(pLoopUnit))
			{
				iTroops++;
			}
		}
		return (iTroops < iWanted) ? pPort : NULL;
	}
	return NULL;
}

bool CvPlayerAI::AI_ww2IsMidwayAttacker(const CvUnit* pUnit) const
{
	// any landing troop: Japan's infantry has strength 14, and asking for 20 kept every unit from flying
	return pUnit != NULL && ww2IsLandingTroop(pUnit) && !pUnit->isCargo();
}

// WWII in the Pacific+ (Tigranes, build 31; Tigran: "USA must act on intelligence and reinforce the island with airlift
// if Magic event fires early"). In 17 games Japan held Midway at the quest's deadline 15 times: one Marine division stood
// there and nothing was ever flown in. When Magic came by WW2_AI_MIDWAY_MAGIC_TURN, the AI US flies its next strong units
// from San Francisco to Midway (ordinary airlifts of units it has), up to WW2_AI_MIDWAY_MAGIC_UNITS there, and they stay
// until WW2_AI_MIDWAY_MAGIC_UNTIL. The game forgets an event after 2 turns, so its turn is kept (and saved) in the
// table of met defenders under a number that is no tile.
static const int WW2_MAGIC_TURN_KEY = -100;

static void ww2RememberMagic(CvPlayerAI& kPlayer)
{
	if (!kPlayer.AI_isWW2America() || kPlayer.AI_ww2MetStrength(WW2_MAGIC_TURN_KEY) > 0)
	{
		return;
	}
	EventTypes eMagic = (EventTypes)GC.getInfoTypeForString("EVENT_MAGIC_1", true);
	const EventTriggeredData* pMagic = (eMagic != NO_EVENT) ? kPlayer.getEventOccured(eMagic) : NULL;
	if (pMagic == NULL)
	{
		return;
	}
	kPlayer.AI_ww2SetMetStrength(WW2_MAGIC_TURN_KEY, pMagic->m_iTurn);
	CvString szLine;
	szLine.Format("Turn %d: Magic came on turn %d: %s\n", GC.getGameINLINE().getGameTurn(), pMagic->m_iTurn,
		(kPlayer.AI_ww2MagicMidway() != NULL) ? "the US flies reinforcements to Midway" : "too late to reinforce Midway");
	gDLL->logMsg("WW2_TaskForce.log", szLine);
}

CvCity* CvPlayerAI::AI_ww2MagicMidway() const
{
	if (!AI_isWW2America() || GC.getGameINLINE().getGameTurn() > ww2Define("WW2_AI_MIDWAY_MAGIC_UNTIL", 40))
	{
		return NULL;
	}
	int iMagicTurn = AI_ww2MetStrength(WW2_MAGIC_TURN_KEY);
	if (iMagicTurn <= 0 || iMagicTurn > GC.getDefineINT("WW2_AI_MIDWAY_MAGIC_TURN"))
	{
		return NULL;
	}
	CvPlot* pPlot = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
	CvCity* pCity = (pPlot != NULL) ? pPlot->getPlotCity() : NULL;
	return (pCity != NULL && pCity->getOwnerINLINE() == getID()) ? pCity : NULL;
}

// infantry, Marines and tanks; not artillery or flak, which would use up the one airlift a turn and hardly count
// against a landing
bool CvPlayerAI::AI_ww2IsMidwayDefender(const CvUnit* pUnit) const
{
	return pUnit != NULL && pUnit->getDomainType() == DOMAIN_LAND && pUnit->canFight() && !pUnit->isCargo()
		&& pUnit->baseCombatStr() >= ww2Define("WW2_AI_MIDWAY_MAGIC_STRENGTH", 20);
}

// While Midway is short of defenders after an early Magic, the strong US units on the mainland go to San Francisco's
// airlift and no ship takes them. In only 4 of the 14 test games of 22 Dec 2026 with an early Magic was a unit flown in
// before turn 36: the other cities' troops did not walk to San Francisco before turn 34, and the shuttles to Pearl
// Harbor could take those that were there.
bool CvPlayerAI::AI_ww2WantedAtMidway(const CvUnit* pUnit) const
{
	CvCity* pMidway = AI_ww2MagicMidway();
	return pMidway != NULL && AI_ww2IsMidwayDefender(pUnit) && AI_ww2IsUSMainland(pUnit->plot()->getPlotCity())
		&& AI_ww2HoldCity(pUnit) == pMidway && AI_ww2AirliftCityFor(pUnit) != NULL;
}

// the nation's land combat units on a plot, not those aboard ships
static int ww2LandUnits(const CvPlot* pPlot, PlayerTypes ePlayer)
{
	int iCount = 0;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == ePlayer && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canFight() && !pLoopUnit->isCargo())
		{
			iCount++;
		}
	}
	return iCount;
}

// WWII in the Pacific+ (Tigranes, build 36; Tigran, on a game where Japan took SYDNEY in August 1945: "look into British AI
// to see why they leave financial "capital" unprotected"). SYDNEY (WW2_AI_HOME_FORTRESS), when it belongs to this computer
// nation and the nation fights Japan; else NULL. It had 4 defenders: divisions flown there walked off to Horn Island's
// airlift, and nothing told the AI that the city matters more than another. It now keeps WW2_AI_HOME_FORTRESS_UNITS.
CvCity* CvPlayerAI::AI_ww2HomeFortress() const
{
	if (isHuman() || isBarbarian() || getID() == (PlayerTypes)0 || GC.getDefineINT("WW2_AI_HOME_FORTRESS_UNITS") <= 0
		|| !atWar(getTeam(), GET_PLAYER((PlayerTypes)0).getTeam()))
	{
		return NULL;
	}
	CvPlot* pPlot = ww2Plot(ww2DefinePlot("WW2_AI_HOME_FORTRESS"));
	CvCity* pCity = (pPlot != NULL) ? pPlot->getPlotCity() : NULL;
	return (pCity != NULL && pCity->getOwnerINLINE() == getID()) ? pCity : NULL;
}

// WWII in the Pacific+ (Tigranes, build 36; Tigran: "Teach KMT AI to fight better ... Focus on holding capital on all costs").
// Nationalist China's capital (CHUNGKING, or the city that took over from it) while she is at war; NULL for other nations.
CvCity* CvPlayerAI::AI_ww2KMTCapital() const
{
	static const int iChina = GC.getInfoTypeForString("CIVILIZATION_CHINA", true);
	if (iChina < 0 || getCivilizationType() != (CivilizationTypes)iChina || GET_TEAM(getTeam()).getAtWarCount(true) <= 0)
	{
		return NULL;
	}
	return getCapitalCity();
}

// build 36: how many land combat units her capital still needs for WW2_KMT_CAPITAL_UNITS; 0 for other nations
int CvPlayerAI::AI_ww2KMTCapitalShort() const
{
	int iUnits = GC.getDefineINT("WW2_KMT_CAPITAL_UNITS");
	CvCity* pCapital = (iUnits > 0) ? AI_ww2KMTCapital() : NULL;
	return (pCapital != NULL) ? std::max(0, iUnits - ww2LandUnits(pCapital->plot(), getID())) : 0;
}

// build 36: the units that must stay in SYDNEY: the first WW2_AI_HOME_FORTRESS_UNITS there, Garrisons and other city
// defenders before attack troops. A unit that must stay leaves its group, may strike an enemy next to the city and ends its
// turn, so no other rule can send it away; the rest of the group is free. True: this unit's turn is over.
bool CvUnitAI::AI_ww2FortressStay()
{
	if (getDomainType() != DOMAIN_LAND || !canFight() || isCargo() || !plot()->isCity())
	{
		return false;
	}
	CvCity* pCity = plot()->getPlotCity();
	if (GET_PLAYER(getOwnerINLINE()).AI_ww2HomeFortress() != pCity)
	{
		return false;
	}
	return AI_ww2StayInGarrison(GC.getDefineINT("WW2_AI_HOME_FORTRESS_UNITS"));
}

bool CvUnitAI::AI_ww2StayInGarrison(int iUnits)
{
	std::vector<CvUnit*> apFirst;
	std::vector<CvUnit*> apOthers;
	CLLNode<IDInfo>* pNode = plot()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = plot()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canFight() && !pLoopUnit->isCargo())
		{
			UnitAITypes eAI = pLoopUnit->AI_getUnitAIType();
			bool bCity = (eAI == UNITAI_CITY_DEFENSE || eAI == UNITAI_CITY_COUNTER || eAI == UNITAI_CITY_SPECIAL || eAI == UNITAI_RESERVE);
			(bCity ? apFirst : apOthers).push_back(pLoopUnit);
		}
	}
	apFirst.insert(apFirst.end(), apOthers.begin(), apOthers.end());
	size_t iKeep = std::min(apFirst.size(), (size_t)std::max(0, iUnits));
	bool bStay = false;
	for (size_t i = 0; i < iKeep; i++)
	{
		if (apFirst[i] == this)
		{
			bStay = true;
		}
		else if (apFirst[i]->getGroup() == getGroup())
		{
			apFirst[i]->joinGroup(NULL);
		}
	}
	if (!bStay)
	{
		return false;
	}
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	if (AI_leaveAttack(1, 70, 175))
	{
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

// WWII in the Pacific+ (Tigranes, build 36; Tigran: "Focus on holding capital on all costs"). On turn 62 of the 29 Dec 2026
// game Nationalist China had 103 units and only 8 in CHUNGKING, which fell on turn 88. Now the first WW2_KMT_CAPITAL_UNITS
// land units in her capital never leave it (they still strike an enemy next to it at good odds), and while it has fewer the
// others march there, the Burma army too. A city keeps WW2_KMT_OTHER_CITY_UNITS; guns and badly hurt units stay where they
// are. At most twice the missing number is on the road, and none leaves once the missing number is within 8 tiles.
// Cost: only while the capital is short, one pass over the nation's groups and one path per unit that marches.
bool CvUnitAI::AI_ww2KMTCapitalDefense()
{
	int iUnits = GC.getDefineINT("WW2_KMT_CAPITAL_UNITS");
	if (iUnits <= 0 || isHuman() || getDomainType() != DOMAIN_LAND || !canFight() || isCargo())
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pCapital = kOwner.AI_ww2KMTCapital();
	if (pCapital == NULL)
	{
		return false;
	}
	if (atPlot(pCapital->plot()))
	{
		return AI_ww2StayInGarrison(iUnits);
	}
	int iShort = kOwner.AI_ww2KMTCapitalShort();
	if (iShort <= 0 || !canMove() || bombardRate() > 0 || getDamage() * 100 >= maxHitPoints() * 40)
	{
		return false;
	}
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() == getOwnerINLINE()
		&& ww2LandUnits(plot(), getOwnerINLINE()) <= GC.getDefineINT("WW2_KMT_OTHER_CITY_UNITS"))
	{
		return false;
	}
	bool bUnderWay = (getGroup()->AI_getMissionAIType() == MISSIONAI_GROUP && getGroup()->AI_getMissionAIPlot() == pCapital->plot());
	int iComing = 0;
	int iNear = 0;
	int iLoop;
	for (CvSelectionGroup* pLoopGroup = kOwner.firstSelectionGroup(&iLoop); pLoopGroup != NULL; pLoopGroup = kOwner.nextSelectionGroup(&iLoop))
	{
		if (pLoopGroup != getGroup() && pLoopGroup->getNumUnits() > 0 && pLoopGroup->AI_getMissionAIType() == MISSIONAI_GROUP
			&& pLoopGroup->AI_getMissionAIPlot() == pCapital->plot() && pLoopGroup->plot() != pCapital->plot())
		{
			iComing += pLoopGroup->getNumUnits();
			if (stepDistance(pLoopGroup->getX(), pLoopGroup->getY(), pCapital->getX_INLINE(), pCapital->getY_INLINE()) <= 8)
			{
				iNear += pLoopGroup->getNumUnits();
			}
		}
	}
	if (iNear >= iShort || (!bUnderWay && iComing >= iShort * 2))
	{
		return false;
	}
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	int iPathTurns = 0;
	if (!generatePath(pCapital->plot(), 0, true, &iPathTurns) || iPathTurns > GC.getDefineINT("WW2_KMT_CAPITAL_MARCH_TURNS"))
	{
		return false;
	}
	if (!bUnderWay)
	{
		CvString szLine;
		szLine.Format("turn %d: %S: %S (%d,%d) marches to the capital %S, %d turns, %d units missing there\n", GC.getGameINLINE().getGameTurn(),
			kOwner.getCivilizationShortDescription(), getName().GetCString(), getX_INLINE(), getY_INLINE(), pCapital->getName().GetCString(), iPathTurns, iShort);
		gDLL->logMsg("WW2_LandCampaign.log", szLine);
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pCapital->getX_INLINE(), pCapital->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pCapital->plot());
	return true;
}

// WWII in the Pacific+ (Tigranes, build 36). In that game the Japanese fleet lay off SYDNEY for two turns before it landed,
// but the AI sees danger only on the city's own land, and every airlift went to cities captured earlier. Now, for computer
// enemies of Japan: a victory city of this nation is threatened while at least 2 enemy land units it can see are aboard
// ships within WW2_AI_VC_THREAT_RANGE tiles, or have landed within 2 tiles on land where the enemy has no city. The one with
// the fewest land units, below WW2_AI_VC_THREAT_UNITS, gets the next airlift; one that got its airlift this turn is passed
// over. Cost: once a turn, the tiles around its victory cities.
CvCity* CvPlayerAI::AI_ww2ThreatenedCity() const
{
	int iRange = GC.getDefineINT("WW2_AI_VC_THREAT_RANGE");
	if (isHuman() || isBarbarian() || getID() == (PlayerTypes)0 || iRange <= 0 || !atWar(getTeam(), GET_PLAYER((PlayerTypes)0).getTeam()))
	{
		return NULL;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2ThreatTurn != iTurn)
	{
		m_iWW2ThreatTurn = iTurn;
		m_aiWW2ThreatCities.clear();
		// build 37 (Tigran, 2 Jan 2027: America should hold MIDWAY in about 60% of games; Japan took it in 0 of 16 build 36
		// games): this rule was made for SYDNEY, but it also flew a unit a turn into MIDWAY while the Kido Butai lay off it
		// (its 2 troops aboard are enough to count), so the 8 to 10 defenders it met were replaced as fast as its bombardment
		// and planes wore them down, and the troops never reached the defenders' strength. Through the quest's deadline
		// (WW2_AI_MIDWAY_MAGIC_UNTIL) MIDWAY is reinforced only by its own rules (Magic airlift, the protection fleet's
		// troops), as in build 35, while Japan is a computer player. WW2_AI_MIDWAY_THREAT_AIRLIFTS 1 brings back build 36.
		const CvPlot* pNoThreatPlot = NULL;
		if (GC.getDefineINT("WW2_AI_MIDWAY_THREAT_AIRLIFTS") <= 0 && iTurn <= ww2Define("WW2_AI_MIDWAY_MAGIC_UNTIL", 40)
			&& GET_PLAYER((PlayerTypes)0).AI_ww2IsJapanAI())
		{
			pNoThreatPlot = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
		}
		int iLoop;
		for (CvCity* pLoopCity = firstCity(&iLoop); pLoopCity != NULL; pLoopCity = nextCity(&iLoop))
		{
			if (!pLoopCity->isWW2Objective() || (pNoThreatPlot != NULL && pLoopCity->plot() == pNoThreatPlot))
			{
				continue;
			}
			int iTroops = 0;
			for (int iDX = -iRange; iDX <= iRange; iDX++)
			{
				for (int iDY = -iRange; iDY <= iRange; iDY++)
				{
					CvPlot* pLoopPlot = plotXY(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), iDX, iDY);
					if (pLoopPlot == NULL || pLoopPlot->getNumUnits() == 0 || !pLoopPlot->isVisible(getTeam(), false))
					{
						continue;
					}
					bool bClose = (std::max(abs(iDX), abs(iDY)) <= 2 && !pLoopPlot->isWater() && !pLoopPlot->isCity());
					CLLNode<IDInfo>* pNode = pLoopPlot->headUnitNode();
					while (pNode != NULL)
					{
						CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
						pNode = pLoopPlot->nextUnitNode(pNode);
						if (pLoopUnit == NULL || pLoopUnit->getDomainType() != DOMAIN_LAND || !pLoopUnit->canFight() || !atWar(getTeam(), pLoopUnit->getTeam()))
						{
							continue;
						}
						const CvUnit* pShip = pLoopUnit->getTransportUnit();
						if (pShip != NULL)
						{
							if (pShip->getDomainType() == DOMAIN_SEA && !pShip->isInvisible(getTeam(), false))
							{
								iTroops++;
							}
						}
						else if (bClose && pLoopPlot->area()->getCitiesPerPlayer(pLoopUnit->getOwnerINLINE()) == 0)
						{
							iTroops++;
						}
					}
				}
			}
			if (iTroops >= 2)
			{
				m_aiWW2ThreatCities.push_back(pLoopCity->getID());
				CvString szLine;
				szLine.Format("turn %d: %S: %d enemy troops at sea or landed near %S, %d land units there\n", iTurn, getCivilizationShortDescription(),
					iTroops, pLoopCity->getName().GetCString(), ww2LandUnits(pLoopCity->plot(), getID()));
				gDLL->logMsg("WW2_Threats.log", szLine);
			}
		}
	}
	CvCity* pBest = NULL;
	int iBest = ww2Define("WW2_AI_VC_THREAT_UNITS", 10);
	for (size_t i = 0; i < m_aiWW2ThreatCities.size(); i++)
	{
		CvCity* pLoopCity = getCity(m_aiWW2ThreatCities[i]);
		if (pLoopCity == NULL || pLoopCity->isAirliftTargeted())
		{
			continue;
		}
		int iHere = ww2LandUnits(pLoopCity->plot(), getID());
		if (iHere < iBest)
		{
			iBest = iHere;
			pBest = pLoopCity;
		}
	}
	return pBest;
}

// WWII in the Pacific+ (Tigranes, build 31; Tigran: "capturing VC should redirect airlifts there exclusively"). In the
// 21 Dec long game the US took Tokyo with 5 troops left, flew nothing in and lost it again. The victory city this AI
// nation captured last, while that was at most WW2_AI_VC_HOLD_TURNS turns ago and it holds fewer than
// WW2_AI_VC_HOLD_UNITS of its land combat units; NULL if there is none. Cost: one pass over its own cities.
// First come captured victory or surrender cities with fewer than WW2_AI_VC_GARRISON units, however long ago they fell
// (Japan's enemies only), newest first; a city that got its airlift this turn is passed over for the next one.
// The AI US holds Midway the same way after an early Magic event (AI_ww2MagicMidway). pFlyer: a unit that may be flown
// out; for it Midway no longer counts once enough defenders are there, so that the airlifts go back to normal.
// Build 36: before the captured cities come a victory city with an enemy landing fleet nearby (AI_ww2ThreatenedCity) and
// SYDNEY while it is short of its garrison (AI_ww2HomeFortress).
CvCity* CvPlayerAI::AI_ww2HoldCity(const CvUnit* pFlyer) const
{
	if (isHuman() || isBarbarian())
	{
		return NULL;
	}
	CvCity* pMidway = AI_ww2MagicMidway();
	if (pMidway != NULL)
	{
		int iStrong = 0;
		CLLNode<IDInfo>* pStrongNode = pMidway->plot()->headUnitNode();
		while (pStrongNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pStrongNode->m_data);
			pStrongNode = pMidway->plot()->nextUnitNode(pStrongNode);
			if (AI_ww2IsMidwayDefender(pLoopUnit) && pLoopUnit->getOwnerINLINE() == getID())
			{
				iStrong++;
			}
		}
		if (pFlyer == NULL || iStrong < ww2Define("WW2_AI_MIDWAY_MAGIC_UNITS", 3))
		{
			return pMidway;
		}
	}
	CvCity* pThreatened = AI_ww2ThreatenedCity();
	if (pThreatened != NULL)
	{
		return pThreatened;
	}
	if (AI_ww2KMTCapitalShort() > 0 && !AI_ww2KMTCapital()->isAirliftTargeted()) // build 36
	{
		return AI_ww2KMTCapital();
	}
	CvCity* pFortress = AI_ww2HomeFortress();
	if (pFortress != NULL && !pFortress->isAirliftTargeted() && ww2LandUnits(pFortress->plot(), getID()) < GC.getDefineINT("WW2_AI_HOME_FORTRESS_UNITS"))
	{
		return pFortress;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iTurns = ww2Define("WW2_AI_VC_HOLD_TURNS", 10);
	int iUnits = ww2Define("WW2_AI_VC_HOLD_UNITS", 12);
	if (AI_ww2IsJapanAI())
	{
		// at 12 AI Japan flew a unit a turn to Midway: 8 to 13 defenders in the build 31 games, 1 to 4 before the rule,
		// and US landings of 10 troops turned back
		iUnits = std::min(iUnits, ww2Define("WW2_JAPAN_VC_HOLD_UNITS", 4));
	}
	CvCity* pBest = NULL;
	int iBestAcquired = GC.getGameINLINE().getStartTurn(); // later than the start: a capture, not a map city
	CvCity* pThin = NULL;
	int iThinAcquired = iBestAcquired;
	int iLoop;
	for (CvCity* pLoopCity = firstCity(&iLoop); pLoopCity != NULL; pLoopCity = nextCity(&iLoop))
	{
		int iAcquired = pLoopCity->getGameTurnAcquired();
		int iGarrison = ww2PortGarrison(pLoopCity, 0);
		bool bThin = (iGarrison > 0 && iAcquired > iThinAcquired && !pLoopCity->isAirliftTargeted());
		bool bNew = (iAcquired > iBestAcquired && iTurn - iAcquired <= iTurns && pLoopCity->getPreviousOwner() != NO_PLAYER && pLoopCity->isWW2Objective());
		if (!bThin && !bNew)
		{
			continue;
		}
		int iHere = 0;
		CLLNode<IDInfo>* pNode = pLoopCity->plot()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pLoopCity->plot()->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getID() && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canFight() && !pLoopUnit->isCargo())
			{
				iHere++;
			}
		}
		if (bThin && iHere < iGarrison)
		{
			iThinAcquired = iAcquired;
			pThin = pLoopCity;
		}
		if (bNew && iHere < iUnits)
		{
			iBestAcquired = iAcquired;
			pBest = pLoopCity;
		}
	}
	return (pThin != NULL) ? pThin : pBest;
}

// tiles from a plot to the nearest city on the same land held by a nation this team fights, or by Japan (the Soviet
// Union masses against Japan before it declares war); MAX_INT if there is none
static int ww2LandFrontDistance(const CvPlot* pPlot, TeamTypes eTeam)
{
	int iBest = MAX_INT;
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kPlayer.isAlive() || kPlayer.getTeam() == eTeam || (iPlayer != 0 && !atWar(kPlayer.getTeam(), eTeam)))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (pLoopCity->getArea() == pPlot->getArea())
			{
				iBest = std::min(iBest, plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()));
			}
		}
	}
	return iBest;
}

// WWII in the Pacific+ (Tigranes, build 31; Tigran: "rally points for units must be the airlift city of course. One
// time I saw Tokyo with 3 units and Sapporo with like 30"). The nearest Air Transport city of its team on the unit's
// land, where idle troops gather. NULL while a land war is on there, and where the walk would lead away from the enemy
// (Vladivostok to Omsk, Kunming to Dinjan). Its own city first, else a teammate's, not a
// human teammate's.
CvCity* CvPlayerAI::AI_ww2AirliftCityFor(const CvUnit* pUnit) const
{
	AreaAITypes eAreaAI = pUnit->area()->getAreaAIType(getTeam());
	if (eAreaAI == AREAAI_OFFENSIVE || eAreaAI == AREAAI_DEFENSIVE || eAreaAI == AREAAI_MASSING)
	{
		return NULL;
	}
	CvCity* pBest = NULL;
	int iBestDistance = MAX_INT;
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kPlayer.isAlive() || kPlayer.getTeam() != getTeam() || (kPlayer.isHuman() && iPlayer != getID()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (pLoopCity->getMaxAirlift() <= 0 || pLoopCity->getArea() != pUnit->getArea())
			{
				continue;
			}
			int iDistance = plotDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
			if (iPlayer != getID())
			{
				iDistance += 1000; // its own airlift first
			}
			if (iDistance < iBestDistance)
			{
				iBestDistance = iDistance;
				pBest = pLoopCity;
			}
		}
	}
	if (pBest != NULL && ww2LandFrontDistance(pBest->plot(), getTeam()) > ww2LandFrontDistance(pUnit->plot(), getTeam()))
	{
		return NULL;
	}
	return pBest;
}

// where AI landing troops are flown: a forming task force's port, then (Japan) the city nearest the army focus
// (Port Moresby), then (US) the build 21 front port
CvCity* CvPlayerAI::AI_ww2TroopFront() const
{
	// build 31: the Commonwealth's armies in Burma, then New Guinea, first, until they are complete
	for (int iFront = 0; iFront < 2; iFront++)
	{
		CvCity* pBase = AI_ww2FrontBase(iFront);
		if (pBase != NULL && !pBase->isAirliftTargeted() && AI_ww2FrontTroops(iFront, NULL, false) < ww2FrontDefine(iFront, "ARMY", 16))
		{
			return pBase;
		}
	}
	CvCity* pPort = AI_ww2TaskForceTroopPort();
	if (pPort == NULL)
	{
		pPort = AI_ww2FirstTargetPort(); // build 35: the US, before its force for Guadalcanal forms
	}
	if (pPort != NULL)
	{
		return pPort;
	}
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN");
	}
	if (s_iJapan >= 0 && getCivilizationType() == (CivilizationTypes)s_iJapan && AI_ww2UsesTaskForces())
	{
		CvPlot* pFocus = ww2Plot(ww2DefinePlot("WW2_AI_JAPAN_ARMY_FOCUS"));
		if (pFocus != NULL && pFocus->getPlotCity() != NULL && atWar(pFocus->getTeam(), getTeam()))
		{
			int iRange = ww2Define("WW2_AI_JAPAN_ARMY_FOCUS_RANGE", 8);
			CvCity* pBest = NULL;
			int iBestDistance = MAX_INT;
			int iLoop;
			for (CvCity* pLoopCity = firstCity(&iLoop); pLoopCity != NULL; pLoopCity = nextCity(&iLoop))
			{
				int iDistance = plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pFocus->getX_INLINE(), pFocus->getY_INLINE());
				if (iDistance <= iRange && iDistance < iBestDistance)
				{
					iBestDistance = iDistance;
					pBest = pLoopCity;
				}
			}
			if (pBest != NULL)
			{
				return pBest;
			}
		}
	}
	if (AI_isWW2America())
	{
		return AI_ww2FrontStaging();
	}
	return NULL;
}

namespace
{
	struct WW2TargetChoice
	{
		int iScore;
		int iTarget;
		int iStaging;
		int iWaterArea;
	};
	bool operator<(const WW2TargetChoice& a, const WW2TargetChoice& b)
	{
		return a.iScore > b.iScore; // best first
	}
}

static int ww2IdleLandingTroops(const CvPlot* pPlot, PlayerTypes ePlayer); // below

// build 35: the units of its nation that can defend its tile once this one has left, artillery not counted
int CvPlayerAI::AI_ww2InfantryLeft(const CvUnit* pUnit) const
{
	int iLeft = 0;
	CLLNode<IDInfo>* pNode = pUnit->plot()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pUnit->plot()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit != pUnit && pLoopUnit->getOwnerINLINE() == pUnit->getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_LAND
			&& pLoopUnit->canDefend() && !pLoopUnit->isCargo() && pLoopUnit->AI_getUnitAIType() != UNITAI_COLLATERAL)
		{
			iLeft++;
		}
	}
	return iLeft;
}

// WWII in the Pacific+ (Tigranes, build 31): bigger landings at Tokyo. In the 21 Dec long game the US went there with 8,
// 5 and 2 troops against 5 to 9 defenders: beaten off, taken and lost again, beaten off. Tokyo's plot index, for
// everyone but Japan (player 0), which may retake it with anything; -1 for Japan.
static int ww2TokyoPlot(const CvPlayerAI& kPlayer)
{
	return (kPlayer.getID() == 0) ? -1 : ww2PlotIndex(GC.getMapINLINE().plot(66, 78));
}

// the troops a task force needs for Tokyo: WW2_AI_TF_TOKYO_TROOPS, or a full load where transports carry fewer
static int ww2TokyoTroops(const CvPlayerAI& kPlayer, const WW2TaskForceCount& kCount)
{
	int iTransports = kCount.aiClass[WW2SHIP_TRANSPORT];
	int iPerShip = (iTransports > 0) ? std::max(1, (kCount.iCapacity + kCount.iMacArthur) / iTransports) : 1; // build 32: MacArthur takes one place
	return std::min(ww2Define("WW2_AI_TF_TOKYO_TROOPS", 10), kPlayer.AI_ww2TaskForceTransports() * iPerShip - kCount.iMacArthur);
}

// build 32 (Tigran, 23 Dec 2026: "Guadalcanal must be actually the very first Task Force target"): the place of a city in
// WW2_AI_US_FIRST_TARGETS ("x,y;x,y", only Guadalcanal now) for the AI US, 0 is first; -1 for any other city or nation.
// Before this only the older invasion plan read that list. Task forces went by score, where the surrender cities get
// 900 more, so in the long game of 23 Dec the first US one took Kwajalein and none tried Guadalcanal before turn 165.
static int ww2USFirstTarget(const CvPlayerAI& kPlayer, int iPlot)
{
	if (iPlot < 0 || !kPlayer.AI_isWW2America() || kPlayer.isHuman())
	{
		return -1;
	}
	static bool s_bRead = false;
	static std::vector<int> s_aiFirst;
	if (!s_bRead)
	{
		s_bRead = true;
		const char* szP = NULL;
		if (!GC.getDefinesVarSystem()->GetValue("WW2_AI_US_FIRST_TARGETS", szP))
		{
			szP = NULL; // define missing: no first targets
		}
		while (szP != NULL && *szP != '\0')
		{
			int iX = -1;
			int iY = -1;
			if (sscanf(szP, "%d,%d", &iX, &iY) == 2 && GC.getMapINLINE().plot(iX, iY) != NULL)
			{
				s_aiFirst.push_back(ww2PlotIndex(GC.getMapINLINE().plot(iX, iY)));
			}
			szP = strchr(szP, ';');
			if (szP != NULL)
			{
				szP++;
			}
		}
	}
	for (size_t i = 0; i < s_aiFirst.size(); i++)
	{
		if (s_aiFirst[i] == iPlot)
		{
			return (int)i;
		}
	}
	return -1;
}

// WWII in the Pacific+ (Tigranes, build 37 patches; Tigran, 2 Jan 2027: "after Guadalcanal -- USA must be laser focused on MIdway
// if it was lost. number one priority for any existing Task force (change goal if nessesary, America would never go anywhere if
// MIdway is not secured)"): on for the AI US (WW2_AI_US_MIDWAY_FIRST 1) while an enemy holds Midway (WW2_AI_KIDO_BUTAI_MIDWAY) and
// Guadalcanal (the first of WW2_AI_US_FIRST_TARGETS) is in friendly hands. Then every US task force that can reach Midway takes it
// as its target: new ones whatever the scores (and from any distance in the same sea), forming and sailing ones change their goal
// (not during a landing). When Midway's defenses hold, the force goes back to port to form again for Midway instead of taking a
// nearer target, so it never bounces between Midway and another city. A force that cannot reach Midway keeps its own goal.
// Cost: one look at two cities per check; a sailing or forming force with another target scores the targets every second turn.
static bool ww2MidwayFirstOn(const CvPlayerAI& kPlayer)
{
	if (GC.getDefineINT("WW2_AI_US_MIDWAY_FIRST") <= 0 || !kPlayer.AI_isWW2America() || kPlayer.isHuman())
	{
		return false;
	}
	CvPlot* pMidway = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
	CvPlot* pGuadalcanal = ww2Plot(ww2DefinePlot("WW2_AI_US_FIRST_TARGETS"));
	if (pMidway == NULL || pGuadalcanal == NULL || pMidway->getPlotCity() == NULL || pGuadalcanal->getPlotCity() == NULL)
	{
		return false;
	}
	return atWar(pMidway->getTeam(), kPlayer.getTeam()) && !atWar(pGuadalcanal->getTeam(), kPlayer.getTeam());
}

static bool ww2IsMidwayFirst(const CvPlayerAI& kPlayer, int iPlot)
{
	return iPlot >= 0 && iPlot == ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY") && ww2MidwayFirstOn(kPlayer);
}

// build 35 (Tigran, 28 Dec 2026: "help AI America by giving them Leyte for free when quest fires, making it staging ground for
// Manila task force"): once Python has handed Leyte to a computer America (<WW2_LEYTE_STAGING>, applyReturnToManila), and
// until MacArthur's return (<WW2_MAC_RETURNED>), Leyte (WW2_AI_US_LEYTE) is a staging port even with enemies near, Manila
// (WW2_MACARTHUR_MANILA) is the target a US task force takes first when it picks in port, and ships are called to it from
// twice as far, as for a first target. Cost: two looks into the game script data per target pick.
static bool ww2LeyteStagingOn(const CvPlayerAI& kPlayer)
{
	if (!kPlayer.AI_isWW2America() || kPlayer.isHuman())
	{
		return false;
	}
	const std::string& szData = GC.getGameINLINE().getScriptData();
	return szData.find("<WW2_LEYTE_STAGING>") != std::string::npos && szData.find("<WW2_MAC_RETURNED>") == std::string::npos;
}

static bool ww2IsLeyteManila(const CvPlayerAI& kPlayer, int iPlot)
{
	return iPlot >= 0 && iPlot == ww2DefinePlot("WW2_MACARTHUR_MANILA") && ww2LeyteStagingOn(kPlayer);
}

static bool ww2IsLeytePort(const CvPlayerAI& kPlayer, const CvCity* pCity)
{
	return pCity != NULL && ww2PlotIndex(pCity->plot()) == ww2DefinePlot("WW2_AI_US_LEYTE") && ww2LeyteStagingOn(kPlayer);
}

// true while an enemy holds a US first target that America has seen
static bool ww2EnemyHoldsUSFirstTarget(const CvPlayerAI& kPlayer)
{
	if (!kPlayer.AI_isWW2America() || kPlayer.isHuman())
	{
		return false;
	}
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), kPlayer.getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pCity = kEnemy.firstCity(&iLoop); pCity != NULL; pCity = kEnemy.nextCity(&iLoop))
		{
			if (pCity->plot()->isRevealed(kPlayer.getTeam(), false) && ww2USFirstTarget(kPlayer, ww2PlotIndex(pCity->plot())) >= 0)
			{
				return true;
			}
		}
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 35; Tigran, 28 Dec 2026: "teach AI to take advantage of airlifts to Pearl Harbor
// from San Francisco"): the hub (Pearl Harbor) from WW2_AI_US_FIRST_TROOPS_TURN on, while an enemy holds a US first target
// (Guadalcanal) and no task force has sailed for it yet; else NULL. In the last five games of 27 Dec the US had almost no
// landing troop on the mainland before turn 36, San Francisco flew none to Pearl Harbor before turn 38, and the force waited 10 turns.
// While this holds, its mainland cities train WW2_AI_US_FIRST_TROOPS landing troops (CvCityAI), those walk to San Francisco
// and are flown to the hub, and the hub keeps them for the ships. Ordinary units and airlifts, nothing is given.
// Cost: AI US only, for some 20 turns; one pass over the enemy cities, stopped at the first hit.
CvCity* CvPlayerAI::AI_ww2FirstTargetHub() const
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (GC.getDefineINT("WW2_AI_US_FIRST_TROOPS") <= 0 || iTurn < ww2Define("WW2_AI_US_FIRST_TROOPS_TURN", 23)
		|| iTurn >= ww2Define("WW2_AI_TF_SECOND_TURN", 48))
	{
		return NULL;
	}
	CvCity* pHub = AI_ww2USHub(); // NULL for a human and for other nations
	if (pHub == NULL)
	{
		return NULL;
	}
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		const CvWW2TaskForce& kTF = m_aWW2TaskForces[i];
		if (ww2USFirstTarget(*this, kTF.iTargetPlot) >= 0 && (kTF.iState != WW2TF_FORMING || ww2Plot(kTF.iStagingPlot) != pHub->plot()))
		{
			return NULL; // on its way, or it loads in another port
		}
	}
	return ww2EnemyHoldsUSFirstTarget(*this) ? pHub : NULL;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 36; Tigran, 29 Dec 2026: "The key is to push for this last quest ... and perhaps
// directing MacArthur's Task Force to Philippines even before quest fires"): from WW2_AI_PHILIPPINES_TURN on, while an
// enemy holds Manila and MacArthur has not returned, one task force of a computer America is meant for the Philippines.
// Not before Guadalcanal (the US first targets) is out of enemy hands, and never the force that protects Midway.
// ------------------------------------------------------------------------------------------------------------------
static bool ww2PhilippinesPush(const CvPlayerAI& kPlayer)
{
	int iFirstTurn = GC.getDefineINT("WW2_AI_PHILIPPINES_TURN");
	if (iFirstTurn <= 0 || GC.getGameINLINE().getGameTurn() < iFirstTurn || !kPlayer.AI_isWW2America() || kPlayer.isHuman())
	{
		return false;
	}
	CvPlot* pManila = ww2Plot(ww2DefinePlot("WW2_MACARTHUR_MANILA"));
	if (pManila == NULL || !pManila->isCity() || !atWar(pManila->getTeam(), kPlayer.getTeam()))
	{
		return false;
	}
	return GC.getGameINLINE().getScriptData().find("<WW2_MAC_RETURNED>") == std::string::npos && !ww2EnemyHoldsUSFirstTarget(kPlayer);
}

// an enemy city from which Manila is in a task force's reach (Saipan, Guam, Truk, Hollandia ...)
static bool ww2IsPhilippinesStep(const CvPlot* pPlot)
{
	CvPlot* pManila = ww2Plot(ww2DefinePlot("WW2_MACARTHUR_MANILA"));
	return pPlot != NULL && pManila != NULL && plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pManila->getX_INLINE(), pManila->getY_INLINE())
		<= ww2Define("WW2_AI_TF_MAX_RANGE", 40);
}

// is this the force for the Philippines? The one with MacArthur aboard; with him ashore, any force while no other is bound for
// Manila (or, with bStep, for a city on the way there)
static bool ww2IsPhilippinesForce(CvPlayerAI& kPlayer, int iIndex, bool bStep)
{
	CvWW2TaskForce* pTF = kPlayer.AI_ww2TaskForceAt(iIndex);
	if (pTF == NULL || (pTF->iFlags & WW2TF_FLAG_GUARD))
	{
		return false;
	}
	CvUnit* pMac = getWW2MacArthur();
	if (pMac != NULL && pMac->getOwnerINLINE() == kPlayer.getID() && pMac->isCargo())
	{
		int iHis = kPlayer.AI_ww2TaskForceIndex(pMac->getTransportUnit());
		if (iHis >= 0)
		{
			return iHis == iIndex;
		}
	}
	int iManila = ww2DefinePlot("WW2_MACARTHUR_MANILA");
	for (int i = 0; i < kPlayer.AI_ww2NumTaskForces(); i++)
	{
		CvWW2TaskForce* pOther = kPlayer.AI_ww2TaskForceAt(i);
		if (i == iIndex || pOther->iTargetPlot < 0 || pOther->iState == WW2TF_RETURNING || (pOther->iFlags & WW2TF_FLAG_GUARD))
		{
			continue;
		}
		if (pOther->iTargetPlot == iManila || (bStep && ww2IsPhilippinesStep(ww2Plot(pOther->iTargetPlot))))
		{
			return false;
		}
	}
	return true;
}

// build 35: the landing troops for that target: on the mainland, in the hub or on ships that are not in another task
// force. bTraining: with those in training.
int CvPlayerAI::AI_ww2FirstTargetTroops(bool bTraining) const
{
	CvCity* pHub = AI_ww2USHub();
	CvCity* pCapital = getCapitalCity();
	if (pHub == NULL || pCapital == NULL)
	{
		return 0;
	}
	int iTroops = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() != DOMAIN_LAND || !ww2IsLandingTroop(pLoopUnit))
		{
			continue;
		}
		if (pLoopUnit->isCargo())
		{
			int iTF = AI_ww2TaskForceIndex(pLoopUnit->getTransportUnit());
			if (iTF < 0 || ww2USFirstTarget(*this, m_aWW2TaskForces[iTF].iTargetPlot) >= 0)
			{
				iTroops++;
			}
		}
		else if (pLoopUnit->atPlot(pHub->plot()) || pLoopUnit->area() == pCapital->area())
		{
			iTroops++;
		}
	}
	if (bTraining)
	{
		for (CvCity* pLoopCity = firstCity(&iLoop); pLoopCity != NULL; pLoopCity = nextCity(&iLoop))
		{
			if (pLoopCity->getProductionUnit() != NO_UNIT && GC.getUnitInfo(pLoopCity->getProductionUnit()).getInterceptionProbability() < 10)
			{
				UnitAITypes eAI = pLoopCity->getProductionUnitAI();
				if (eAI == UNITAI_ATTACK || eAI == UNITAI_ATTACK_CITY || eAI == UNITAI_COUNTER)
				{
					iTroops++;
				}
			}
		}
	}
	return iTroops;
}

// build 35: the hub while it still lacks landing troops for that target (waiting there or aboard its task force)
CvCity* CvPlayerAI::AI_ww2FirstTargetPort() const
{
	CvCity* pHub = AI_ww2FirstTargetHub();
	if (pHub == NULL)
	{
		return NULL;
	}
	int iTroops = ww2IdleLandingTroops(pHub->plot(), getID());
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		if (ww2USFirstTarget(*this, m_aWW2TaskForces[i].iTargetPlot) >= 0)
		{
			WW2TaskForceCount kCount;
			ww2CountTaskForce(*this, m_aWW2TaskForces[i], NULL, kCount);
			iTroops += kCount.iTroops - kCount.iGuns;
		}
	}
	return (iTroops < GC.getDefineINT("WW2_AI_US_FIRST_TROOPS")) ? pHub : NULL;
}

// build 35: is this landing troop to be flown to the hub, from a city whose airlift is still free this turn? Then no ship
// takes it: a flight is there at once, the shuttle needs three turns.
bool CvPlayerAI::AI_ww2FliesToFirstTarget(const CvUnit* pUnit) const
{
	CvCity* pCity = (pUnit != NULL) ? pUnit->plot()->getPlotCity() : NULL;
	return pCity != NULL && pCity->getOwnerINLINE() == getID() && pCity->getMaxAirlift() > pCity->getCurrAirlift()
		&& ww2IsLandingTroop(pUnit) && AI_ww2IsUSMainland(pCity) && AI_ww2InfantryLeft(pUnit) > 0 && AI_ww2FirstTargetPort() != NULL;
}

// build 32: how far from the staging port ships are called to a task force. Twice as far for a US first target: in the
// 22 Dec game the first US one went to Midway because too few ships lay within 40 tiles of Samoa.
static int ww2RecruitRange(const CvPlayerAI& kPlayer, int iTargetPlot)
{
	int iRange = ww2Define("WW2_AI_TF_RECRUIT_RANGE", 40);
	return (ww2USFirstTarget(kPlayer, iTargetPlot) >= 0 || ww2IsLeyteManila(kPlayer, iTargetPlot)) ? 2 * iRange : iRange; // build 35: Manila from Leyte
}

// build 32: the hub (Pearl Harbor), when a task force against this US first target gathers there and not in the port nearest
// to it. In the game of 23 Dec it gathered in Samoa: ships and loaded transports sailed there one by one, and it lost 12 of them
// on turns 27 to 36, among them both starting Liberty ships, and no troops came for 20 turns. The hub has the troops, and
// the fleet leaves it as one stack. Guadalcanal is 52 tiles from it, inside WW2_AI_US_FIRST_HUB_RANGE (0 = off).
static CvCity* ww2USFirstTargetHub(const CvPlayerAI& kPlayer, const CvPlot* pTarget)
{
	if (pTarget == NULL || ww2USFirstTarget(kPlayer, ww2PlotIndex(pTarget)) < 0)
	{
		return NULL;
	}
	CvCity* pHub = kPlayer.AI_ww2USHub();
	if (pHub == NULL || pTarget->getPlotCity() == NULL || pHub->waterArea() == NULL || !ww2CityOnWater(pTarget->getPlotCity(), pHub->waterArea()->getID())
		|| kPlayer.AI_getPlotDanger(pHub->plot(), 2, false) > 0
		|| plotDistance(pHub->getX_INLINE(), pHub->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) > GC.getDefineINT("WW2_AI_US_FIRST_HUB_RANGE"))
	{
		return NULL;
	}
	return pHub;
}

// picks a target for task force iIndex. pFrom: the stack's position when it picks from sea (keeps its staging
// port), NULL when it picks from port (the staging port is chosen with the target). Returns false if none.
// Build 26: iExclude, a target plot it must not pick (the one whose defenses held); iMaxRange, a shorter reach
// than WW2_AI_TF_MAX_RANGE (a nearer target); bLogOnly, only the line on why no new task force could form
// (the AI US's every turn, the task force itself is not changed).
static bool ww2ChooseTarget(CvPlayerAI& kPlayer, int iIndex, const CvPlot* pFrom, bool bNeedPool, int iExclude = -1, int iRangeLimit = -1, bool bLogOnly = false)
{
	PROFILE_FUNC();

	CvWW2TaskForce& kTF = *kPlayer.AI_ww2TaskForceAt(iIndex);
	TeamTypes eTeam = kPlayer.getTeam();
	int iMaxRange = ww2Define("WW2_AI_TF_MAX_RANGE", 40);
	if (iRangeLimit > 0)
	{
		iMaxRange = std::min(iMaxRange, iRangeLimit);
	}
	bool bOnlyShipsLeft = ww2OnlyShipsLeft(kPlayer); // build 31

	// build 31: with troops already aboard, no going on to Tokyo with leftovers
	int iTokyoSkip = -1;
	if (pFrom != NULL && ww2TokyoPlot(kPlayer) >= 0)
	{
		WW2TaskForceCount kAboard;
		ww2CountTaskForce(kPlayer, kTF, NULL, kAboard);
		if (kAboard.iTroops < ww2TokyoTroops(kPlayer, kAboard))
		{
			iTokyoSkip = ww2TokyoPlot(kPlayer);
		}
	}

	// build 37 patches (Tigran, 2 Jan 2027, "Fix it"): a computer US task force that already has ships and no fighter on its carriers
	// takes MIDWAY as its target (by Midway first or by the scores) only when a land-based fighter covers MIDWAY, or, while it forms,
	// when it has a carrier and a land-based fighter can fly to the staging port to board it. In the first build 37 game (T51-T71) such
	// a force chose MIDWAY, waited for air cover, dropped the target every 5 turns and chose MIDWAY again. Without a target in reach of
	// its fighters it takes another one or, after 5 turns with none, disbands as before. One count of its members per call.
	bool bMidwayCoverRule = false;
	bool bOwnCarrier = false;
	int iMidwayPlot = ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY");
	if (!bNeedPool && !kTF.aiMembers.empty() && iMidwayPlot >= 0 && kPlayer.AI_isWW2America() && !kPlayer.isHuman())
	{
		WW2TaskForceCount kOwn;
		ww2CountTaskForce(kPlayer, kTF, NULL, kOwn);
		bMidwayCoverRule = (kOwn.iFighters <= 0);
		bOwnCarrier = (kOwn.aiClass[WW2SHIP_CARRIER] > 0);
	}

	// own staging ports: coastal cities on a real sea, not threatened
	std::vector<CvCity*> apPorts;
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		CvArea* pWater = pLoopCity->waterArea();
		if (pWater != NULL && pWater->getNumTiles() >= 40
			&& (kPlayer.AI_getPlotDanger(pLoopCity->plot(), 2, false) == 0 || ww2IsLeytePort(kPlayer, pLoopCity)) // build 35: Leyte, enemies near or not
			&& !kPlayer.AI_ww2IsUSMainland(pLoopCity) // build 27d: AI US task forces form at the hub or further west
			&& !kPlayer.AI_ww2NoStagingPort(pLoopCity)) // build 31: Commonwealth ones never in Singapore
		{
			apPorts.push_back(pLoopCity);
		}
	}
	// build 30: a port without a task force's worth of landing troops counts as WW2_AI_TF_NO_TROOPS_TILES further away.
	// Nothing brings troops to a Commonwealth staging port, and it was simply the port nearest the target: in the long
	// runs its fleets waited in Akyab and Port Blair with 1 of 4 troops while 130 stood in Weipa. Not the AI US (hub
	// and shuttles feed its ports) nor Japan (scripted opening, Kido Butai rally).
	std::vector<int> aiNoTroops(apPorts.size(), 0);
	if (pFrom == NULL && !kPlayer.AI_isWW2America() && !kPlayer.AI_ww2IsJapanAI())
	{
		int iPenalty = std::max(0, GC.getDefineINT("WW2_AI_TF_NO_TROOPS_TILES"));
		for (size_t k = 0; k < apPorts.size(); k++)
		{
			if (ww2IdleLandingTroops(apPorts[k]->plot(), kPlayer.getID()) < kPlayer.AI_ww2TaskForceTransports())
			{
				aiNoTroops[k] = iPenalty;
			}
		}
	}
	// build 31: Ceylon is the Commonwealth's rally port. It counts as WW2_AI_UK_RALLY_TILES nearer to a target in its reach;
	// short of troops there, the task force then sails to the port where they wait (ww2PickupPort).
	if (pFrom == NULL && kPlayer.getID() == 2)
	{
		int iRally = ww2DefinePlot("WW2_AI_UK_RALLY");
		for (size_t k = 0; k < apPorts.size(); k++)
		{
			if (iRally >= 0 && ww2PlotIndex(apPorts[k]->plot()) == iRally)
			{
				aiNoTroops[k] = -std::max(0, GC.getDefineINT("WW2_AI_UK_RALLY_TILES"));
			}
		}
	}
	CvPlot* pOldStaging = ww2Plot(kTF.iStagingPlot);
	if (pFrom != NULL && (pOldStaging == NULL || pOldStaging->getPlotCity() == NULL || pOldStaging->getOwnerINLINE() != kPlayer.getID()))
	{
		return false;
	}

	// own planes that give air cover: interceptors in cities (land based), and fighters aboard carriers
	std::vector<std::pair<CvPlot*, int> > aCover; // (base, range)
	std::vector<int> aiCarrierAreas; // water areas with a carrier that carries a fighter
	std::vector<std::pair<CvPlot*, int> > aPool; // (plot, class) ships free to join
	// build 25: a free carrier near the port counts as air cover when one of our land-based fighters can fly
	// to the port in one move (ww2BringFighters puts it aboard while the task force forms). In build 24 the
	// Allied carriers sat in port with no fighter aboard, so no Allied task force formed before turn 86.
	std::vector<CvPlot*> apPoolCarriers;
	CvUnit* pLoopUnit;
	for (pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (ww2IsInterceptor(pLoopUnit))
		{
			CvUnit* pCarrier = pLoopUnit->getTransportUnit();
			if (pCarrier != NULL)
			{
				int iArea = ww2SeaArea(pCarrier->plot()); // build 27: its sea, also in port
				if (std::find(aiCarrierAreas.begin(), aiCarrierAreas.end(), iArea) == aiCarrierAreas.end())
				{
					aiCarrierAreas.push_back(iArea);
				}
			}
			else if (pLoopUnit->plot()->isCity())
			{
				aCover.push_back(std::make_pair(pLoopUnit->plot(), pLoopUnit->airRange()));
			}
			continue;
		}
		if (bNeedPool && pLoopUnit->getDomainType() == DOMAIN_SEA && !pLoopUnit->isCargo())
		{
			int iClass = ww2ShipClass(pLoopUnit);
			if (iClass != WW2SHIP_NONE && iClass != WW2SHIP_SUB && kPlayer.AI_ww2TaskForceIndex(pLoopUnit) < 0)
			{
				if (iClass != WW2SHIP_TRANSPORT || (pLoopUnit->AI_getUnitAIType() == UNITAI_ASSAULT_SEA && !kPlayer.AI_ww2USIsShuttle(pLoopUnit))) // build 27d: no shuttles (build 28: nor forward shuttles)
				{
					aPool.push_back(std::make_pair(pLoopUnit->plot(), iClass));
				}
				if (iClass == WW2SHIP_CARRIER)
				{
					apPoolCarriers.push_back(pLoopUnit->plot());
				}
			}
		}
	}

	// targets the other task forces of this nation and its team's US task force are after
	std::vector<int> aiOwnTargets;
	for (int i = 0; i < kPlayer.AI_ww2NumTaskForces(); i++)
	{
		if (i != iIndex && kPlayer.AI_ww2TaskForceAt(i)->iTargetPlot >= 0)
		{
			aiOwnTargets.push_back(kPlayer.AI_ww2TaskForceAt(i)->iTargetPlot);
		}
	}
	std::vector<int> aiLeaderTargets;
	if (!kPlayer.AI_isWW2America())
	{
		for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
		{
			CvPlayerAI& kAlly = GET_PLAYER((PlayerTypes)iP);
			if (kAlly.isAlive() && kAlly.getTeam() == eTeam && kAlly.getID() != kPlayer.getID() && kAlly.AI_isWW2America())
			{
				for (int i = 0; i < kAlly.AI_ww2NumTaskForces(); i++)
				{
					if (kAlly.AI_ww2TaskForceAt(i)->iTargetPlot >= 0 && kAlly.AI_ww2TaskForceAt(i)->iState != WW2TF_RETURNING)
					{
						aiLeaderTargets.push_back(kAlly.AI_ww2TaskForceAt(i)->iTargetPlot);
					}
				}
			}
		}
	}

	// build 36: the force meant for the Philippines: Manila scores more, and while Manila is out of reach of every port (or of
	// the stack at sea), the cities on the way there do. A score, no order: strong defenders still count against them.
	int iManilaBonus = 0;
	int iStepBonus = 0;
	if (!bLogOnly && ww2PhilippinesPush(kPlayer))
	{
		CvPlot* pManila = ww2Plot(ww2DefinePlot("WW2_MACARTHUR_MANILA"));
		bool bReach = false;
		if (pFrom != NULL)
		{
			bReach = (plotDistance(pFrom->getX_INLINE(), pFrom->getY_INLINE(), pManila->getX_INLINE(), pManila->getY_INLINE()) <= iMaxRange);
		}
		for (size_t k = 0; k < apPorts.size() && pFrom == NULL && !bReach; k++)
		{
			bReach = (ww2CityOnWater(pManila->getPlotCity(), apPorts[k]->waterArea()->getID())
				&& plotDistance(apPorts[k]->getX_INLINE(), apPorts[k]->getY_INLINE(), pManila->getX_INLINE(), pManila->getY_INLINE()) <= iMaxRange);
		}
		if (ww2IsPhilippinesForce(kPlayer, iIndex, !bReach))
		{
			iManilaBonus = std::max(0, GC.getDefineINT("WW2_AI_TF_PHILIPPINES_SCORE"));
			iStepBonus = bReach ? 0 : std::max(0, GC.getDefineINT("WW2_AI_TF_PHILIPPINES_STEP_SCORE"));
		}
	}

	int iMinWarships = ww2Define("WW2_AI_TF_MIN_WARSHIPS", 4);
	std::vector<WW2TargetChoice> aChoices;
	int iEnemyCities = 0, iNoPort = 0, iTooFar = 0, iNoPool = 0, iNoCover = 0; // build 25: why no new task force
	int iBestPoolWarships = 0, iBestPoolTransports = 0; // build 26: the most free ships found near one port
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), eTeam))
		{
			continue;
		}
		int iCityLoop;
		for (CvCity* pCity = kEnemy.firstCity(&iCityLoop); pCity != NULL; pCity = kEnemy.nextCity(&iCityLoop))
		{
			CvPlot* pCityPlot = pCity->plot();
			if (!pCityPlot->isRevealed(eTeam, false) || !pCityPlot->isCoastalLand())
			{
				continue;
			}
			iEnemyCities++;
			// nearest port in the same sea (from sea: the stack's position and its own port's sea)
			CvCity* pBestPort = NULL;
			int iBestDistance = MAX_INT;
			int iBestNoTroops = 0; // build 30
			int iBestArea = -1;
			if (pFrom != NULL)
			{
				int iArea = ww2SeaArea(pFrom); // build 27: its sea, also in port
				if (ww2CityOnWater(pCity, iArea))
				{
					pBestPort = pOldStaging->getPlotCity();
					iBestDistance = plotDistance(pFrom->getX_INLINE(), pFrom->getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE());
					iBestArea = iArea;
				}
			}
			else
			{
				for (size_t k = 0; k < apPorts.size(); k++)
				{
					int iArea = apPorts[k]->waterArea()->getID();
					if (!ww2CityOnWater(pCity, iArea))
					{
						continue;
					}
					int iDistance = plotDistance(apPorts[k]->getX_INLINE(), apPorts[k]->getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE());
					if (iDistance > iMaxRange && pBestPort != NULL)
					{
						continue; // build 30: a port with troops but out of reach never replaces one in reach
					}
					if (iBestDistance > iMaxRange || iDistance + aiNoTroops[k] < iBestDistance + iBestNoTroops)
					{
						iBestDistance = iDistance;
						iBestNoTroops = aiNoTroops[k];
						pBestPort = apPorts[k];
						iBestArea = iArea;
					}
				}
			}
			// build 32: against a US first target the fleet gathers at the hub, also when that is further than iMaxRange
			CvCity* pFirstHub = (pFrom == NULL && iRangeLimit <= 0) ? ww2USFirstTargetHub(kPlayer, pCityPlot) : NULL;
			if (pFirstHub != NULL)
			{
				pBestPort = pFirstHub;
				iBestArea = pFirstHub->waterArea()->getID();
				iBestNoTroops = 0;
				iBestDistance = plotDistance(pFirstHub->getX_INLINE(), pFirstHub->getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE());
			}
			bool bMidwayFirst = ww2IsMidwayFirst(kPlayer, ww2PlotIndex(pCityPlot)); // build 37 patches: from any distance in the same sea
			if (pBestPort == NULL || (iBestDistance > iMaxRange && pFirstHub == NULL && !bMidwayFirst))
			{
				if (pBestPort == NULL)
				{
					iNoPort++;
				}
				else
				{
					iTooFar++;
				}
				continue;
			}
			int iTargetIndex = ww2PlotIndex(pCityPlot);
			int iRecruitRange = ww2RecruitRange(kPlayer, iTargetIndex); // build 32: further for a US first target
			if ((std::find(aiOwnTargets.begin(), aiOwnTargets.end(), iTargetIndex) != aiOwnTargets.end() && !ww2NeedsTwoTaskForces(kPlayer, pCity) && !bMidwayFirst) // build 31: two together (build 37 patches: all for Midway)
				|| iTargetIndex == iExclude || iTargetIndex == iTokyoSkip)
			{
				continue; // another task force of ours is on it (build 26: or its defenses just held)
			}
			// build 31: from sea, no going on with leftovers to a surrender city known to be too strong for them
			if (pFrom != NULL && ww2IsSurrenderTarget(kPlayer, pCity)
				&& (ww2TroopStrength(kPlayer, kTF) + ww2PartnerStrength(kPlayer, kTF, iTargetIndex, false, NULL)) * 100
					< kPlayer.AI_ww2KnownStrength(pCityPlot) * ww2Define("WW2_AI_TF_NEAR_RATIO", 70))
			{
				continue;
			}

			// enough free ships near this port to form (new task forces only)
			if (bNeedPool)
			{
				int iWarships = 0;
				int iTransports = 0;
				for (size_t k = 0; k < aPool.size(); k++)
				{
					if (ww2PlotOnSea(aPool[k].first, iBestArea)	// build 27: ships in port count too
						&& plotDistance(aPool[k].first->getX_INLINE(), aPool[k].first->getY_INLINE(), pBestPort->getX_INLINE(), pBestPort->getY_INLINE()) <= iRecruitRange)
					{
						if (aPool[k].second == WW2SHIP_TRANSPORT)
						{
							iTransports++;
						}
						else
						{
							iWarships++;
						}
					}
				}
				if (iWarships + iTransports > iBestPoolWarships + iBestPoolTransports)
				{
					iBestPoolWarships = iWarships;
					iBestPoolTransports = iTransports;
				}
				if (iWarships < iMinWarships || iTransports < 2)
				{
					iNoPool++;
					continue;
				}

			}
			// air cover: a fighter on a carrier in this sea, or an own land-based fighter in range of the target
			bool bLandCover = false;
			for (size_t k = 0; k < aCover.size() && !bLandCover; k++)
			{
				if (plotDistance(aCover[k].first->getX_INLINE(), aCover[k].first->getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()) <= aCover[k].second)
				{
					bLandCover = true;
				}
			}
			bool bCarrierCover = (std::find(aiCarrierAreas.begin(), aiCarrierAreas.end(), iBestArea) != aiCarrierAreas.end());
			if (!bCarrierCover && bNeedPool)
			{
				// build 25: a free carrier near the port, and a land-based fighter that can fly to the port
				bool bPoolCarrier = false;
				for (size_t k = 0; k < apPoolCarriers.size() && !bPoolCarrier; k++)
				{
					bPoolCarrier = (ww2PlotOnSea(apPoolCarriers[k], iBestArea)
						&& plotDistance(apPoolCarriers[k]->getX_INLINE(), apPoolCarriers[k]->getY_INLINE(), pBestPort->getX_INLINE(), pBestPort->getY_INLINE()) <= iRecruitRange);
				}
				for (size_t k = 0; k < aCover.size() && bPoolCarrier && !bCarrierCover; k++)
				{
					bCarrierCover = (plotDistance(aCover[k].first->getX_INLINE(), aCover[k].first->getY_INLINE(), pBestPort->getX_INLINE(), pBestPort->getY_INLINE()) <= aCover[k].second);
				}
			}
			if (bMidwayCoverRule && !bLandCover && iTargetIndex == iMidwayPlot)
			{
				// build 37 patches: MIDWAY needs air cover of this force's own (see bMidwayCoverRule)
				bCarrierCover = false;
				for (size_t k = 0; k < aCover.size() && bOwnCarrier && pFrom == NULL && !bCarrierCover; k++)
				{
					bCarrierCover = (plotDistance(aCover[k].first->getX_INLINE(), aCover[k].first->getY_INLINE(), pBestPort->getX_INLINE(), pBestPort->getY_INLINE()) <= aCover[k].second);
				}
			}
			if (!bLandCover && !bCarrierCover)
			{
				iNoCover++;
				continue;
			}
			int iScore = 1000;
			if (ww2IsLeyteManila(kPlayer, iTargetIndex))
			{
				iScore += ww2Define("WW2_AI_TF_MANILA_SCORE", 1000); // build 35: when it is too strong for the first-target rule
			}
			else if (iManilaBonus > 0 && iTargetIndex == ww2DefinePlot("WW2_MACARTHUR_MANILA"))
			{
				iScore += iManilaBonus; // build 36
			}
			else if (iStepBonus > 0 && ww2IsPhilippinesStep(pCityPlot))
			{
				iScore += iStepBonus; // build 36
			}
			if (pCity->isWW2Objective())
			{
				iScore += 600;
			}
			else if (pCity->isWW2InvasionObjective(kPlayer.getID()))
			{
				iScore += 300;
			}
			// build 31: Japan does not surrender while it and its vassals own too many victory cities, so the Allies go there before Shanghai,
			// Formosa or Tokyo (21 Dec 2026 full game: Saipan was left alone from turn 77 to 139)
			if (ww2IsSurrenderTarget(kPlayer, pCity))
			{
				iScore += ww2Define("WW2_AI_TF_SURRENDER_SCORE", 900);
			}
			// build 31 (Tigran: "New Guinea and Burma must be the main Commonwealth preoccupation"): its fleets go there first
			if (kPlayer.getID() == 2)
			{
				bool bFrontCity = false;
				for (int iCity = 0; iCity < 8 && !bFrontCity; iCity++)
				{
					// build 34: Rabaul (New Guinea's 5th, WW2_AI_GUINEA_CITY_5) only once it is the target, after New Guinea
					bFrontCity = (ww2FrontPlot(0, iCity) == pCityPlot
						|| (ww2FrontPlot(1, iCity) == pCityPlot && (iCity < 4 || kPlayer.AI_ww2FrontTarget(1) == pCityPlot)));
				}
				if (bFrontCity)
				{
					iScore += ww2Define("WW2_AI_TF_UK_FRONT_SCORE", 800);
				}
			}
			// build 31: Japan's last carriers and battleships often sit in port; taking the city takes them too
			if (kEnemy.getID() == 0 && GC.getDefineINT("WW2_AI_CAPITAL_STRIKE_TURN") > 0
				&& GC.getGameINLINE().getGameTurn() >= GC.getDefineINT("WW2_AI_CAPITAL_STRIKE_TURN"))
			{
				iScore += std::min(bOnlyShipsLeft ? 6 : 3, kPlayer.AI_ww2KnownPortShips(pCityPlot)) * std::max(0, GC.getDefineINT("WW2_AI_TF_PORT_SHIPS_SCORE"));
			}
			iScore -= 12 * (iBestDistance + std::max(0, iBestNoTroops)); // build 30: targets within reach of waiting troops first
			int iSeen = ww2SeenDefenders(pCityPlot, eTeam);
			if (iSeen < 0)
			{
				iScore -= 100; // unseen: sailing blind is allowed
			}
			else
			{
				iScore -= 80 * iSeen;
				if (iSeen <= 1)
				{
					iScore += 250; // an easy target is never passed by
				}
			}
			if (bLandCover)
			{
				iScore += 150;
			}
			if (std::find(aiLeaderTargets.begin(), aiLeaderTargets.end(), iTargetIndex) != aiLeaderTargets.end())
			{
				iScore += 700; // the US leads the Allies: join its target
			}
			if (bMidwayFirst)
			{
				iScore = std::max(1, iScore); // build 37 patches: never dropped for its defenders
			}
			if (iScore <= 0)
			{
				continue;
			}
			WW2TargetChoice kChoice;
			kChoice.iScore = iScore;
			kChoice.iTarget = iTargetIndex;
			kChoice.iStaging = ww2PlotIndex(pBestPort->plot());
			kChoice.iWaterArea = iBestArea;
			aChoices.push_back(kChoice);
		}
	}
	if (bLogOnly)
	{
		// build 26 (Tigran: the US task force forms late or never): the AI US's reasons every turn, nothing changed
		int iFreeWarships = 0, iFreeTransports = 0;
		for (size_t k = 0; k < aPool.size(); k++)
		{
			if (aPool[k].second == WW2SHIP_TRANSPORT)
			{
				iFreeTransports++;
			}
			else
			{
				iFreeWarships++;
			}
		}
		CvString szLine;
		szLine.Format("Turn %d (%s) %S: US task force check: %d targets possible; %d ports, %d enemy coastal cities seen; %d in no port's sea, %d too far (over %d tiles), %d short of free ships near the port (needs %d warships and 2 assault transports; best port had %d and %d), %d without air cover (carrier fighters in %d seas, %d land fighters in cities, %d free carriers); free ships anywhere: %d warships, %d assault transports\n",
			GC.getGameINLINE().getGameTurn(), GC.getGameINLINE().ww2DateText(GC.getGameINLINE().getGameTurn()).GetCString(),
			kPlayer.getCivilizationShortDescription(), (int)aChoices.size(), (int)apPorts.size(), iEnemyCities, iNoPort, iTooFar, iMaxRange,
			iNoPool, iMinWarships, iBestPoolWarships, iBestPoolTransports, iNoCover, (int)aiCarrierAreas.size(), (int)aCover.size(),
			(int)apPoolCarriers.size(), iFreeWarships, iFreeTransports);
		gDLL->logMsg("WW2_TaskForce.log", szLine);
		return false;
	}
	if (aChoices.empty())
	{
		if (bNeedPool)
		{

			// build 25: one line each try (every 3 turns) on why no new task force formed
			CvString szLine;
			szLine.Format("Turn %d (%s) %S: no new task force: %d ports, %d enemy coastal cities seen; %d in no port's sea, %d too far, %d short of free ships near the port (%d warships, 2 assault transports), %d without air cover\n",
				GC.getGameINLINE().getGameTurn(), GC.getGameINLINE().ww2DateText(GC.getGameINLINE().getGameTurn()).GetCString(),
				kPlayer.getCivilizationShortDescription(), (int)apPorts.size(), iEnemyCities, iNoPort, iTooFar, iNoPool, iMinWarships, iNoCover);
			gDLL->logMsg("WW2_TaskForce.log", szLine);
		}
		return false;
	}
	std::sort(aChoices.begin(), aChoices.end());
	int iTop = std::min(3, (int)aChoices.size());
	// build 31: with a surrender city on top of the list, only surrender cities are drawn from
	CvCity* pTopCity = ww2Plot(aChoices[0].iTarget)->getPlotCity();
	if (pTopCity != NULL && ww2IsSurrenderTarget(kPlayer, pTopCity))
	{
		int iSurrender = 1;
		while (iSurrender < iTop && ww2Plot(aChoices[iSurrender].iTarget)->getPlotCity() != NULL
			&& ww2IsSurrenderTarget(kPlayer, ww2Plot(aChoices[iSurrender].iTarget)->getPlotCity()))
		{
			iSurrender++;
		}
		iTop = iSurrender;
	}
	// build 31: with only Japan's big ships left, a port with two or more of them is not left to chance
	if (bOnlyShipsLeft && kPlayer.AI_ww2KnownPortShips(ww2Plot(aChoices[0].iTarget)) >= 2)
	{
		iTop = 1;
	}
	int iFloor = aChoices[iTop - 1].iScore;
	int iTotal = 0;
	for (int i = 0; i < iTop; i++)
	{
		iTotal += aChoices[i].iScore - iFloor + 100;
	}
	int iRoll = GC.getGameINLINE().getSorenRandNum(iTotal, "WW2 task force target");
	int iPick = 0;
	for (int i = 0; i < iTop; i++)
	{
		iRoll -= aChoices[i].iScore - iFloor + 100;
		if (iRoll < 0)
		{
			iPick = i;
			break;
		}
	}
	int iBombard, iLanding;
	// build 32: a US task force choosing in port takes the first city of WW2_AI_US_FIRST_TARGETS that an enemy holds and
	// that it can reach, whatever the scores. Not after WW2_AI_TF_SURRENDER_WAIT turns without sailing, not when the
	// defenders known there are too many for a full task force, and not without a tile to attack from: then the scores decide.
	bool bFirstTarget = false;
	if (pFrom == NULL && !bOnlyShipsLeft
		&& GC.getGameINLINE().getGameTurn() - kTF.iFormTurn < ww2Define("WW2_AI_TF_SURRENDER_WAIT", 20))
	{
		int iFull = kPlayer.AI_ww2TaskForceTransports() * 2 * ww2Define("WW2_AI_TF_TROOP_STRENGTH", 3000);
		int iBestPlace = MAX_INT;
		for (int i = 0; i < (int)aChoices.size(); i++)
		{
			int iPlace = ww2USFirstTarget(kPlayer, aChoices[i].iTarget);
			if (ww2IsLeyteManila(kPlayer, aChoices[i].iTarget))
			{
				iPlace = -2; // build 35: Manila from Leyte before any other
			}
			if (iPlace != -1 && iPlace < iBestPlace
				&& kPlayer.AI_ww2KnownStrength(ww2Plot(aChoices[i].iTarget)) * 100 <= iFull * 80
				&& ww2PickApproach(kPlayer, ww2Plot(aChoices[i].iTarget), aChoices[i].iWaterArea, ww2Plot(aChoices[i].iStaging), iBombard, iLanding))
			{
				iBestPlace = iPlace;
				iPick = i;
				bFirstTarget = true;
			}
		}
	}
	// build 37 patches: Midway first (ww2MidwayFirstOn), in port or at sea, whatever the scores, when there is a tile to attack from
	bool bMidwayPick = false;
	for (int i = 0; i < (int)aChoices.size() && !bMidwayPick; i++)
	{
		if (ww2IsMidwayFirst(kPlayer, aChoices[i].iTarget)
			&& ww2PickApproach(kPlayer, ww2Plot(aChoices[i].iTarget), aChoices[i].iWaterArea, (pFrom != NULL) ? pFrom : ww2Plot(aChoices[i].iStaging), iBombard, iLanding))
		{
			iPick = i;
			bMidwayPick = true;
			bFirstTarget = false;
		}
	}
	const WW2TargetChoice& kPick = aChoices[iPick];
	CvPlot* pTargetPlot = ww2Plot(kPick.iTarget);
	CvPlot* pStagingPlot = ww2Plot(kPick.iStaging);
	if (!ww2PickApproach(kPlayer, pTargetPlot, kPick.iWaterArea, (pFrom != NULL) ? pFrom : pStagingPlot, iBombard, iLanding))
	{
		return false;
	}
	kTF.iTargetPlot = kPick.iTarget;
	kTF.iStagingPlot = kPick.iStaging;
	kTF.iBombardPlot = iBombard;
	kTF.iLandingPlot = iLanding;
	kTF.iSoftenTurns = 0;
	kTF.iLastSoftenTurn = -1;
	kTF.iIdleTurns = 0;

	CvString szText;
	szText.Format("target %s%s (score %d of %d choices, defenders seen %d), staging port %s, landing tile %s",
		bMidwayPick ? "(Midway first) " : (bFirstTarget ? "(first US target) " : ""), ww2CityText(pTargetPlot).GetCString(), kPick.iScore, (int)aChoices.size(), ww2SeenDefenders(pTargetPlot, eTeam),
		ww2CityText(pStagingPlot).GetCString(), (iLanding >= 0) ? ww2CityText(ww2Plot(iLanding)).GetCString() : "none (all attack from the ships)");
	kPlayer.AI_ww2TaskForceLog(kTF, szText);
	return true;
}

// ships of this nation near the staging port join until each class is full
static bool ww2IsYamato(const CvUnit* pUnit); // build 27
static bool ww2IsYamatoEscort(const CvPlayerAI& kPlayer, const CvUnit* pUnit); // build 27b
static int ww2YamatoEscortCount(const CvPlayerAI& kPlayer, const CvUnit* pYamato); // build 27b
static void ww2YamatoJoinTaskForce(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, CvUnit* pYamato, const char* szWhere); // build 27b

static bool ww2YamatoReady(); // build 32

// build 35: a ship in the stack that carries the Doolittle B-25s while the raid is on. No task force takes it. In 4 of the 5
// games of 27 Dec 2026 America's first one took the Hornet, whose orders come after a task force's, and the raid never flew.
static bool ww2IsDoolittleShip(const CvUnit* pUnit)
{
	if (!isWW2DoolittleWindow())
	{
		return false;
	}
	CLLNode<IDInfo>* pNode = pUnit->plot()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pUnit->plot()->nextUnitNode(pNode);
		if (isWW2DoolittleBomber(pLoopUnit) && pLoopUnit->getTransportUnit() != NULL && pLoopUnit->getTransportUnit()->getGroup() == pUnit->getGroup())
		{
			return true;
		}
	}
	return false;
}

static void ww2Recruit(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	if (pStaging == NULL || pStaging->getPlotCity() == NULL)
	{
		return;
	}
	CvArea* pWater = pStaging->getPlotCity()->waterArea();
	if (pWater == NULL)
	{
		return;
	}
	int aiCap[NUM_WW2SHIP_CLASSES];
	aiCap[WW2SHIP_NONE] = 0;
	aiCap[WW2SHIP_CARRIER] = ww2Define("WW2_AI_TF_MAX_CARRIERS", 4);
	aiCap[WW2SHIP_BATTLESHIP] = ww2Define("WW2_AI_TF_MAX_BATTLESHIPS", 3);
	aiCap[WW2SHIP_CRUISER] = ww2Define("WW2_AI_TF_MAX_CRUISERS", 4);
	aiCap[WW2SHIP_DESTROYER] = ww2Define("WW2_AI_TF_MAX_DESTROYERS", 5);
	aiCap[WW2SHIP_SUB] = ww2Define("WW2_AI_TF_MAX_SUBS", 2);
	aiCap[WW2SHIP_TRANSPORT] = kPlayer.AI_ww2TaskForceTransports();
	bool bGuard = (kTF.iFlags & WW2TF_FLAG_GUARD) != 0;
	if (bGuard)
	{
		aiCap[WW2SHIP_TRANSPORT] = ww2Define("WW2_AI_US_GUARD_TRANSPORTS", 2); // build 35
	}

	WW2TaskForceCount kCount;
	ww2CountTaskForce(kPlayer, kTF, NULL, kCount);
	bool bFull = true;
	for (int i = 1; i < NUM_WW2SHIP_CLASSES; i++)
	{
		if (kCount.aiClass[i] < aiCap[i])
		{
			bFull = false;
		}
	}
	if (bFull)
	{
		return;
	}
	int iRange = ww2RecruitRange(kPlayer, kTF.iTargetPlot); // build 32: further for a US first target
	if (bGuard)
	{
		iRange = 2 * ww2Define("WW2_AI_TF_RECRUIT_RANGE", 40); // build 35: and for the Midway guard
	}
	// candidates, nearest first
	std::vector<std::pair<int, int> > aCandidates; // (distance, unit id)
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo() || !ww2PlotOnSea(pLoopUnit->plot(), pWater->getID()))
		{
			continue;
		}
		int iClass = ww2ShipClass(pLoopUnit);
		if (iClass == WW2SHIP_NONE || kCount.aiClass[iClass] >= aiCap[iClass])
		{
			continue;
		}
		if (iClass == WW2SHIP_TRANSPORT && pLoopUnit->AI_getUnitAIType() != UNITAI_ASSAULT_SEA)
		{
			continue;
		}
		if (iClass == WW2SHIP_TRANSPORT && kPlayer.AI_ww2USIsShuttle(pLoopUnit))
		{
			continue; // build 27d: AI US shuttles stay on shuttle duty (build 28: forward shuttles too)
		}
		if (pLoopUnit->getDamage() * 2 > pLoopUnit->maxHitPoints())
		{
			continue; // repairs first, joins later
		}
		if (!ww2YamatoReady() && (ww2IsYamato(pLoopUnit) || isWW2YamamotoShip(pLoopUnit)))
		{
			continue; // build 32: Yamato still fits out, and Yamamoto's Nagato waits for her in Hiroshima
		}
		if (ww2IsYamato(pLoopUnit) && (kPlayer.AI_ww2KidoButaiState() == 1 || !pLoopUnit->atPlot(pStaging)
			|| ww2YamatoEscortCount(kPlayer, pLoopUnit) < ww2Define("WW2_AI_YAMATO_ESCORTS", 3)))
		{
			// build 27: Yamato waits for the Kido Butai. Build 27b: a normal task force takes her only in its own
			// port and only with her escorts (they join with her below), so she never sails to it alone.
			continue;
		}
		if (ww2IsYamatoEscort(kPlayer, pLoopUnit))
		{
			continue; // build 27b: Yamato's escorts stay with her
		}
		if (ww2IsDoolittleShip(pLoopUnit))
		{
			continue; // build 35: the raid comes first, she joins later
		}
		int iDistance = plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE());
		if (iDistance > iRange || kPlayer.AI_ww2TaskForceIndex(pLoopUnit) >= 0)
		{
			continue;
		}
		aCandidates.push_back(std::make_pair(iDistance, pLoopUnit->getID()));
	}
	std::sort(aCandidates.begin(), aCandidates.end());
	int iJoined = 0;
	for (size_t i = 0; i < aCandidates.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(aCandidates[i].second);
		int iClass = ww2ShipClass(pUnit);
		if (kCount.aiClass[iClass] >= aiCap[iClass])
		{
			continue;
		}
		kCount.aiClass[iClass]++;
		iJoined++;
		if (ww2IsYamato(pUnit))
		{
			ww2YamatoJoinTaskForce(kPlayer, kTF, pUnit, "its port"); // build 27b: with her escorts, as one stack
			continue;
		}
		kTF.aiMembers.push_back(pUnit->getID());
		// a ship leaving another job: drop any escort or gathering orders it had
		if (pUnit->getGroup()->getNumUnits() > 1)
		{
			pUnit->joinGroup(NULL);
		}
	}
	if (iJoined > 0)
	{
		WW2TaskForceCount kNow;
		ww2CountTaskForce(kPlayer, kTF, NULL, kNow);
		CvString szText;
		szText.Format("%d ships join; now %s", iJoined, ww2CountText(kNow).GetCString());
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
}

// the flagship: a member in the staging port (forming) or the member whose group holds the most members
static CvUnit* ww2Flagship(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	CvUnit* pFlag = (kTF.iFlagID >= 0) ? kPlayer.getUnit(kTF.iFlagID) : NULL;
	if (pFlag != NULL && ww2ShipClass(pFlag) != WW2SHIP_SUB)
	{
		if (kTF.iState != WW2TF_FORMING || pFlag->plot() == ww2Plot(kTF.iStagingPlot))
		{
			return pFlag;
		}
	}
	CvUnit* pBest = NULL;
	int iBest = 0;
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit == NULL || ww2ShipClass(pUnit) == WW2SHIP_SUB)
		{
			continue;
		}
		if (kTF.iState == WW2TF_FORMING && pUnit->plot() != ww2Plot(kTF.iStagingPlot))
		{
			continue;
		}
		int iInGroup = 0;
		CLLNode<IDInfo>* pNode = pUnit->getGroup()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pGroupUnit = ::getUnit(pNode->m_data);
			pNode = pUnit->getGroup()->nextUnitNode(pNode);
			if (pGroupUnit != NULL && kPlayer.AI_ww2TaskForceIndex(pGroupUnit) >= 0)
			{
				iInGroup++;
			}
		}
		if (iInGroup > iBest)
		{
			iBest = iInGroup;
			pBest = pUnit;
		}
	}
	kTF.iFlagID = (pBest != NULL) ? pBest->getID() : -1;
	return pBest;
}

// who boards first: Marines (Amphibious), then the strongest
static int ww2BoardingValue(const CvUnit* pUnit)
{
	return pUnit->baseCombatStr() * 10 + (pUnit->isAmphib() ? 10000 : 0) - pUnit->getDamage();
}

// load landing troops standing in the staging port onto the task force's transports there: Marines first
static void ww2MacArthurJoins(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF);	// build 32, both further down
static void ww2MacArthurAshore(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, CvCity* pCity);
static void ww2LoadTroops(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	if (pStaging == NULL)
	{
		return;
	}
	std::vector<CvUnit*> apTransports;
	int iGunsAshore = 0;
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit != NULL && pUnit->plot() == pStaging && ww2ShipClass(pUnit) == WW2SHIP_TRANSPORT)
		{
			// troops that are not landing troops (artillery, garrison) go ashore to make room
			if (pUnit->hasCargo())
			{
				std::vector<CvUnit*> aCargo;
				pUnit->getCargoUnits(aCargo);
				for (size_t j = 0; j < aCargo.size(); j++)
				{
					if (!ww2IsLandingTroop(aCargo[j]) && aCargo[j]->getUnitType() != getWW2MacArthurType()) // build 30: MacArthur stays aboard
					{
						aCargo[j]->setTransportUnit(NULL);
						iGunsAshore++;
					}
				}
			}
			if (pUnit->cargoSpaceAvailable(NO_SPECIALUNIT, DOMAIN_LAND) > 0)
			{
				apTransports.push_back(pUnit);
			}
		}
	}
	if (iGunsAshore > 0 && ww2USFirstTarget(kPlayer, kTF.iTargetPlot) >= 0)
	{
		CvString szText;
		szText.Format("%d guns or garrison units go ashore in %s to make room for landing troops", iGunsAshore, ww2CityText(pStaging).GetCString());
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
	// build 32: transports that arrive with troops of their own may bring more than the limit for Midway: the weakest go
	// ashore, Marines stay aboard longest
	int iLimit = ww2MidwayTroopLimit(kPlayer, kTF);
	if (iLimit >= 0)
	{
		std::vector<CvUnit*> apAboard;
		ww2TroopsAboardAt(kPlayer, kTF, pStaging, apAboard);
		std::vector<std::pair<int, int> > aAboard; // (value, unit id)
		for (size_t i = 0; i < apAboard.size(); i++)
		{
			aAboard.push_back(std::make_pair(ww2BoardingValue(apAboard[i]), apAboard[i]->getID()));
		}
		std::sort(aAboard.begin(), aAboard.end());
		for (int i = 0; i < (int)aAboard.size() - iLimit; i++)
		{
			CvUnit* pTroop = kPlayer.getUnit(aAboard[i].second);
			pTroop->setTransportUnit(NULL);
			CvString szText;
			szText.Format("%S goes ashore in %s: at most %d troops for Midway", pTroop->getName().GetCString(), ww2CityText(pStaging).GetCString(), iLimit);
			kPlayer.AI_ww2TaskForceLog(kTF, szText);
		}
		if ((int)aAboard.size() >= iLimit)
		{
			return;
		}
	}
	if (apTransports.empty())
	{
		return;
	}
	bool bLogTurn = (GC.getGameINLINE().getGameTurn() % 5 == 0); // build 31: say why nothing boards
	if (kPlayer.AI_getPlotDanger(pStaging, 2, false) > 0)
	{
		if (bLogTurn)
		{
			kPlayer.AI_ww2TaskForceLog(kTF, "no troops board: enemies within 2 tiles of the port");
		}
		return; // the port needs every unit while the enemy is next to it
	}
	// candidates: Marines (Amphibious) first, then the strongest
	std::vector<std::pair<int, int> > aCandidates; // (-value, unit id)
	CLLNode<IDInfo>* pUnitNode = pStaging->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pStaging->nextUnitNode(pUnitNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != kPlayer.getID() || pLoopUnit->isCargo() || !ww2IsLandingTroop(pLoopUnit))
		{
			continue;
		}
		aCandidates.push_back(std::make_pair(-ww2BoardingValue(pLoopUnit), pLoopUnit->getID()));
	}
	if (aCandidates.empty())
	{
		return;
	}
	// keep one defender in a port that would be left without one
	CvCity* pPort = pStaging->getPlotCity();
	std::sort(aCandidates.begin(), aCandidates.end());
	int iLoaded = 0;
	CvWString szNames; // build 31: the log names them
	// build 31: AI_isDefended counts only units with a city defence AI, so a port full of attack infantry with no Garrison
	// never let anyone board (Onslow, 22 Dec 2026 game: 8 ANZAC Infantry). No enemy is within 2 tiles here: except for
	// Japan, such a port now keeps 1 defender of any kind and the rest board.
	bool bDefended = (pPort == NULL || pPort->AI_isDefended(-1));
	int iKeep = ww2PortGarrison(pPort, bDefended ? 0 : 1);
	bool bMayLoad = (bDefended || kPlayer.getID() != (PlayerTypes)0);
	for (size_t i = 0; i < aCandidates.size(); i++)
	{
		CvUnit* pTroop = kPlayer.getUnit(aCandidates[i].second);
		if (pTroop == NULL)
		{
			continue;
		}
		if (pPort != NULL && (!bMayLoad || pStaging->getNumDefenders(kPlayer.getID()) - iLoaded <= iKeep))
		{
			if (iLoaded == 0 && bLogTurn)
			{
				CvString szWhy;
				szWhy.Format("no troops board: %d landing troops in %s, %d defenders, %d must stay", (int)aCandidates.size(),
					ww2CityText(pStaging).GetCString(), pStaging->getNumDefenders(kPlayer.getID()), iKeep);
				kPlayer.AI_ww2TaskForceLog(kTF, szWhy);
			}
			break;
		}
		for (size_t t = 0; t < apTransports.size(); t++)
		{
			CvUnit* pTransport = apTransports[t];
			if (pTransport->cargoSpaceAvailable(pTroop->getSpecialUnitType(), DOMAIN_LAND) > 0 && pTroop->canLoadUnit(pTransport, pStaging))
			{
				if (pTroop->getGroup()->getNumUnits() > 1)
				{
					pTroop->joinGroup(NULL);
				}
				pTroop->getGroup()->clearMissionQueue();
				pTroop->setTransportUnit(pTransport);
				iLoaded++;
				if (!szNames.empty())
				{
					szNames += L", ";
				}
				szNames += pTroop->getName();
				break;
			}
		}
	}
	if (iLoaded > 0)
	{
		CvString szText;
		szText.Format("%d troops board in %s: %S", iLoaded, ww2CityText(pStaging).GetCString(), szNames.GetCString());
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
}

// build 25b: can this plane fly from this carrier? (Nate and Oscar are land-based fighters; carriers take Zeros)
static bool ww2FitsCarrier(const CvUnit* pPlane, const CvUnit* pCarrier)
{
	SpecialUnitTypes eCargo = (SpecialUnitTypes)pCarrier->getUnitInfo().getSpecialCargo();
	return pPlane->getDomainType() == pCarrier->domainCargo() && (eCargo == NO_SPECIALUNIT || pPlane->getSpecialUnitType() == eCargo);
}

// put an idle fighter of the staging port aboard a carrier of the task force that has no fighter. Build 25b: a full
// carrier with no fighter puts one of its other planes ashore in the port to make room for one (in build 25 the
// Kido Butai sat in Tokyo with its carriers full of bombers and 0 fighters while a Zero waited ashore).
static void ww2LoadFighters(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	if (pStaging == NULL)
	{
		return;
	}
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pCarrier = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pCarrier == NULL || pCarrier->plot() != pStaging || ww2ShipClass(pCarrier) != WW2SHIP_CARRIER)
		{
			continue;
		}
		int iFighters = 0;
		std::vector<CvUnit*> aCargo;
		pCarrier->getCargoUnits(aCargo);
		for (size_t j = 0; j < aCargo.size(); j++)
		{
			if (ww2IsInterceptor(aCargo[j]))
			{
				iFighters++;
			}
		}
		CLLNode<IDInfo>* pUnitNode = pStaging->headUnitNode();
		while (pUnitNode != NULL && iFighters < 2)
		{
			CvUnit* pPlane = ::getUnit(pUnitNode->m_data);
			pUnitNode = pStaging->nextUnitNode(pUnitNode);
			if (pPlane == NULL || pPlane->getOwnerINLINE() != kPlayer.getID() || pPlane->isCargo() || !ww2IsInterceptor(pPlane))
			{
				continue;
			}
			if (iFighters == 0 && pStaging->isCity() && ww2FitsCarrier(pPlane, pCarrier)
				&& pCarrier->cargoSpaceAvailable(pPlane->getSpecialUnitType(), pPlane->getDomainType()) <= 0)
			{
				// full with no fighter: one bomber goes ashore (it stays in the port city)
				for (size_t j = 0; j < aCargo.size(); j++)
				{
					if (!ww2IsInterceptor(aCargo[j]))
					{
						aCargo[j]->setTransportUnit(NULL);
						CvString szText;
						szText.Format("%S goes ashore in %s to make room for a fighter", aCargo[j]->getName().GetCString(), ww2CityText(pStaging).GetCString());
						kPlayer.AI_ww2TaskForceLog(kTF, szText);
						break;
					}
				}
			}
			if (pPlane->canLoadUnit(pCarrier, pStaging))
			{
				if (pPlane->getGroup()->getNumUnits() > 1)
				{
					pPlane->joinGroup(NULL);
				}
				pPlane->getGroup()->clearMissionQueue();
				pPlane->setTransportUnit(pCarrier);
				iFighters++;
			}
		}
	}
}

// build 25: a forming task force with a carrier in its staging port calls up to two land-based fighters per
// carrier from own cities within one flight of the port (they land there and ww2LoadFighters puts them aboard).
// A city under threat keeps its last fighter. Cost: one pass over the nation's units per forming task force
// with a carrier short of fighters in port.
static bool ww2GuardKeeps(const CvPlayerAI& kPlayer, const CvPlot* pPlot); // build 35, below
static void ww2BringFighters(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	if (pStaging == NULL || pStaging->getPlotCity() == NULL)
	{
		return;
	}
	int iWanted = 0;
	CvUnit* pAnyCarrier = NULL;
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pCarrier = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pCarrier == NULL || pCarrier->plot() != pStaging || ww2ShipClass(pCarrier) != WW2SHIP_CARRIER)
		{
			continue;
		}
		pAnyCarrier = pCarrier;
		int iAboard = 0;
		std::vector<CvUnit*> aCargo;
		pCarrier->getCargoUnits(aCargo);
		for (size_t j = 0; j < aCargo.size(); j++)
		{
			if (ww2IsInterceptor(aCargo[j]))
			{
				iAboard++;
			}
		}
		// build 25b: a full carrier makes room for one fighter only (ww2LoadFighters)
		int iCap = (pCarrier->getCargo() < pCarrier->cargoSpace()) ? 2 : 1;
		iWanted += std::max(0, iCap - iAboard);
	}
	if (iWanted <= 0)
	{
		return;
	}
	CLLNode<IDInfo>* pNode = pStaging->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pPlane = ::getUnit(pNode->m_data);
		pNode = pStaging->nextUnitNode(pNode);
		if (pPlane != NULL && pPlane->getOwnerINLINE() == kPlayer.getID() && !pPlane->isCargo() && ww2IsInterceptor(pPlane)
			&& pAnyCarrier != NULL && ww2FitsCarrier(pPlane, pAnyCarrier))
		{
			iWanted--; // already in port: ww2LoadFighters takes it
		}
	}
	int iLoop;
	for (CvUnit* pPlane = kPlayer.firstUnit(&iLoop); pPlane != NULL && iWanted > 0; pPlane = kPlayer.nextUnit(&iLoop))
	{
		if (!ww2IsInterceptor(pPlane) || pPlane->isCargo() || pPlane->plot() == pStaging || !pPlane->plot()->isCity()
			|| pAnyCarrier == NULL || !ww2FitsCarrier(pPlane, pAnyCarrier))
		{
			continue; // build 25b: land-based fighters (Nate, Oscar) cannot fly from a carrier
		}
		CLLNode<MissionData>* pMission = pPlane->getGroup()->headMissionQueueNode();
		if (pMission != NULL)
		{
			if (pMission->m_data.eMissionType == MISSION_MOVE_TO && pMission->m_data.iData1 == pStaging->getX_INLINE() && pMission->m_data.iData2 == pStaging->getY_INLINE())
			{
				iWanted--; // already called, on its way
			}
			continue;
		}
		if (plotDistance(pPlane->getX_INLINE(), pPlane->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE()) > pPlane->airRange())
		{
			continue;
		}
		CvCity* pBase = pPlane->plot()->getPlotCity();
		if (ww2GuardKeeps(kPlayer, pPlane->plot()))
		{
			continue; // build 35: Midway's fighters stay there until the battle is over
		}
		if (pBase->AI_isDanger())
		{
			int iOthers = 0;
			CLLNode<IDInfo>* pBaseNode = pPlane->plot()->headUnitNode();
			while (pBaseNode != NULL)
			{
				CvUnit* pOther = ::getUnit(pBaseNode->m_data);
				pBaseNode = pPlane->plot()->nextUnitNode(pBaseNode);
				if (pOther != NULL && pOther != pPlane && pOther->getOwnerINLINE() == kPlayer.getID() && ww2IsInterceptor(pOther))
				{
					iOthers++;
				}
			}
			if (iOthers == 0)
			{
				continue; // a threatened city keeps its last fighter
			}
		}
		if (!pPlane->canMoveInto(pStaging))
		{
			continue;
		}
		if (pPlane->getGroup()->getNumUnits() > 1)
		{
			pPlane->joinGroup(NULL);
		}
		pPlane->getGroup()->clearMissionQueue();
		// the turn's moves are spent when this runs (end of the nation's turn): the plane flies at the start of
		// the next turn, and ww2LoadFighters puts it aboard the turn after
		pPlane->getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE());
		iWanted--;
		CvString szText;
		szText.Format("%S called to %s for the carriers", pPlane->getName().GetCString(), ww2CityText(pStaging).GetCString());
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
}

// build 25: a forming task force short of troops after WW2_AI_TF_FORM_TURNS may move its staging port once, to
// an own port in the same sea where at least two landing troops wait (more than here), no more than ten tiles
// (build 31: 15, so Saipan's idle troops can go to Kwajalein, 11 tiles more than from Wake) further from the target, within recruit range. In build 24 a Japanese task force waited 31 turns for troops
// that never came while other ports held some. Cost: one pass over the nation's cities, once per task force.
// The AI US (22 Dec 2026): bFar, any port within WW2_AI_US_PICKUP_RANGE of the ships. Its fleet waited at Iwo Jima for
// Okinawa with 1 of 12 troops while 12 stood in Midway, 13 in Pearl Harbor and 14 in Samoa, two to four turns away.
static CvCity* ww2PickupPort(CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF, const CvPlot* pFrom, bool bFar, int iRoom)
{
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
	if (pStaging == NULL || pTarget == NULL || pFrom == NULL)
	{
		return NULL;
	}
	int iArea = ww2SeaArea(pFrom); // build 27: its sea, also in port
	int iRecruitRange = bFar ? ww2Define("WW2_AI_US_PICKUP_RANGE", 62) : ww2Define("WW2_AI_TF_RECRUIT_RANGE", 40);
	int iStagingDistance = plotDistance(pStaging->getX_INLINE(), pStaging->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
	int iHereTroops = 0;
	CLLNode<IDInfo>* pNode = pStaging->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pStaging->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == kPlayer.getID() && !pLoopUnit->isCargo() && ww2IsLandingTroop(pLoopUnit))
		{
			iHereTroops++;
		}
	}
	CvCity* pBest = NULL;
	int iBestValue = 0;
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		CvPlot* pPlot = pLoopCity->plot();
		if (pPlot == pStaging || kPlayer.AI_ww2NoStagingPort(pLoopCity) || !ww2CityOnWater(pLoopCity, iArea) || kPlayer.AI_getPlotDanger(pPlot, 2, false) > 0)
		{
			continue;
		}
		int iToTarget = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
		int iFromStaging = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE());
		if ((!bFar && iToTarget > iStagingDistance + 15) || iFromStaging > iRecruitRange || (bFar && kPlayer.AI_ww2IsUSMainland(pLoopCity)))
		{
			continue;
		}
		int iTroops = 0;
		pNode = pPlot->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pPlot->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == kPlayer.getID() && !pLoopUnit->isCargo() && ww2IsLandingTroop(pLoopUnit))
			{
				iTroops++;
			}
		}
		// ww2LoadTroops leaves one where the port would have no other defender, more in a captured victory city (build 31)
		iTroops -= std::max(1, ww2PortGarrison(pLoopCity, 0));
		if (iTroops < 2 || iTroops <= iHereTroops)
		{
			continue;
		}
		// far away: ten tiles of sailing are worth one more unit, and more than the ships can carry is worth nothing
		int iValue = bFar ? 1000 + std::min(iTroops, iRoom) * 10 - iFromStaging : iTroops * 100 - iToTarget;
		if (iValue > iBestValue)
		{
			iBestValue = iValue;
			pBest = pLoopCity;
		}
	}
	return pBest;
}

static void ww2SetState(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, int iState, const char* szWhy)
{
	kTF.iState = iState;
	kTF.iStateTurn = GC.getGameINLINE().getGameTurn();
	if (iState == WW2TF_FORMING)
	{
		kTF.iFormTurn = kTF.iStateTurn;
		kTF.iTargetPlot = -1;
		kTF.iBombardPlot = -1;
		kTF.iLandingPlot = -1;
	}
	if (szWhy != NULL)
	{
		kPlayer.AI_ww2TaskForceLog(kTF, szWhy);
	}
}

// the nearest own port in the stack's sea (when the staging port is lost)
static int ww2NearestPort(CvPlayerAI& kPlayer, const CvPlot* pFrom)
{
	int iBest = -1;
	int iBestDistance = MAX_INT;
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (!ww2CityOnWater(pLoopCity, ww2SeaArea(pFrom)) || kPlayer.AI_ww2NoStagingPort(pLoopCity)) // build 27: its sea, also in port
		{
			continue;
		}
		int iDistance = plotDistance(pFrom->getX_INLINE(), pFrom->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
		if (iDistance < iBestDistance)
		{
			iBestDistance = iDistance;
			iBest = ww2PlotIndex(pLoopCity->plot());
		}
	}
	return iBest;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// build 25: Kido Butai, AI Japan's first task force (Tigran: "Historically Combined Fleet was a single big task
// force, unlike multiple Americans"). From turn 22 (the opening has sent the Kido Butai home) the ships named in
// WW2_AI_KIDO_BUTAI_SHIPS form one task force in the home port WW2_AI_KIDO_BUTAI_PORT (Tokyo), aimed at Batavia
// (WW2_AI_KIDO_BUTAI_TARGET). Build 25b (Tigran: "They only join during Batavia event"): the fast transports
// (Navigation 1, up to WW2_AI_KIDO_BUTAI_TRANSPORTS) first do their opening landings; each joins once it is
// empty and sails to the port, where troops board. The task force waits for every fast transport still afloat
// (a lost one is not waited for), at most WW2_AI_KIDO_BUTAI_MAX_WAIT turns. In build 25 it took three loaded
// transports off their opening landings at once; all three were sunk and it never sailed (game 1).
// It takes no other ships. It sails as one stack at the slowest ship's speed, keeps
// four fighters on patrol at the target, bombards until the defenses are down, then lands; Japanese troops
// next to Batavia attack the same turn (CvUnitAI::AI_ww2OpeningAssault). Once Batavia falls, or by turn
// WW2_AI_KIDO_BUTAI_LAST_TURN, it becomes a normal task force. AI Japan only.
// Cost: one pass over Japan's units on the turn it forms, then one per turn while it waits in port.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
static bool ww2IsKidoButaiShip(const CvUnit* pUnit)
{
	static std::vector<CvWString> s_aszNames;
	static bool bInit = false;
	if (!bInit)
	{
		bInit = true;
		const char* szList = GC.getDefineSTRING("WW2_AI_KIDO_BUTAI_SHIPS");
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
				if (iEnd > iPos)
				{
					s_aszNames.push_back(CvWString(sAll.substr(iPos, iEnd - iPos).c_str()));
				}
				iPos = iEnd + 1;
			}
		}
	}
	CvWString szName(pUnit->getNameKey());
	for (size_t i = 0; i < s_aszNames.size(); i++)
	{
		if (szName == s_aszNames[i])
		{
			return true;
		}
	}
	return false;
}

bool CvPlayerAI::AI_ww2KidoButaiLanding(const CvPlot* pTarget) const
{
	if (m_iWW2KidoButaiState != 1 || pTarget == NULL)
	{
		return false;
	}
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		const CvWW2TaskForce& kTF = m_aWW2TaskForces[i];
		if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && kTF.iState == WW2TF_LANDING && ww2Plot(kTF.iTargetPlot) == pTarget)
		{
			return true;
		}
	}
	return false;
}

// build 25b: the fast transports are Japan's transports with the Navigation 1 promotion
static bool ww2IsFastTransport(const CvUnit* pUnit)
{
	static int s_iNav = -2;
	if (s_iNav == -2)
	{
		const char* szNav = GC.getDefineSTRING("WW2_AI_KIDO_BUTAI_TRANSPORT_PROMOTION");
		s_iNav = (szNav != NULL) ? GC.getInfoTypeForString(szNav, true) : -1;
	}
	return s_iNav >= 0 && ww2ShipClass(pUnit) == WW2SHIP_TRANSPORT && pUnit->isHasPromotion((PromotionTypes)s_iNav);
}

// build 31: a landing troop is aboard this transport
static bool ww2CarriesLandingTroop(const CvUnit* pTransport)
{
	CLLNode<IDInfo>* pUnitNode = pTransport->plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pTransport->plot()->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->getTransportUnit() == pTransport && ww2IsLandingTroop(pLoopUnit))
		{
			return true;
		}
	}
	return false;
}

// build 25b: every empty fast transport in the port's sea that is in no task force joins the Kido Butai (it sails to
// the port on its own); one still carrying its opening troops is left to land them. Returns how many fast
// transports the Kido Butai still expects: its members and the ones still busy, at most WW2_AI_KIDO_BUTAI_TRANSPORTS.
static int ww2KidoButaiGather(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, int iWaterArea)
{
	int iMax = ww2Define("WW2_AI_KIDO_BUTAI_TRANSPORTS", 5);
	int iMembers = 0;
	int iOrdinary = 0; // build 27c: ordinary transports taken at Saigon
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit != NULL && ww2IsFastTransport(pUnit))
		{
			iMembers++;
		}
		else if (pUnit != NULL && ww2ShipClass(pUnit) == WW2SHIP_TRANSPORT)
		{
			iOrdinary++;
		}
	}
	CvPlot* pStaging = ww2FastTransportPort(kPlayer, kTF);
	std::vector<std::pair<int, CvUnit*> > aFree;
	int iBusy = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() != DOMAIN_SEA || !ww2IsFastTransport(pLoopUnit) || kPlayer.AI_ww2TaskForceIndex(pLoopUnit) >= 0
			|| std::find(kTF.aiMembers.begin(), kTF.aiMembers.end(), pLoopUnit->getID()) != kTF.aiMembers.end()
			|| (iWaterArea >= 0 && !ww2PlotOnSea(pLoopUnit->plot(), iWaterArea))) // build 27: also in port
		{
			continue;
		}
		// build 31 (Tigran: "Kido Butai should really call all fast transports"): for Midway one still carrying landing
		// troops is called too and brings them along; before that it lands them where it was going
		// (nor in the opening: its first landing comes first, then Truk)
		if (pLoopUnit->hasCargo() && !(kPlayer.AI_ww2KidoButaiPhase() == 1 && ww2CarriesLandingTroop(pLoopUnit)
			&& GC.getGameINLINE().getGameTurn() >= ww2Define("WW2_AI_MIDWAY_JAPAN_TROOPS_TURN", 28)))
		{
			iBusy++;
		}
		else
		{
			int iDistance = (pStaging != NULL) ? plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE()) : 0;
			aFree.push_back(std::make_pair(iDistance, pLoopUnit));
		}
	}
	std::sort(aFree.begin(), aFree.end());
	for (size_t i = 0; i < aFree.size() && iMembers < iMax; i++)
	{
		CvUnit* pUnit = aFree[i].second;
		kTF.aiMembers.push_back(pUnit->getID());
		iMembers++;
		if (pUnit->getGroup()->getNumUnits() > 1)
		{
			pUnit->joinGroup(NULL);
		}
		CvString szText;
		szText.Format("fast transport %S joins, %d tiles from port", pUnit->getName().GetCString(), aFree[i].first);
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
	return std::min(iMax, iMembers + iBusy) + iOrdinary;
}

// build 25: the Kido Butai task force becomes a normal one
static void ww2KidoButaiRelease(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, const char* szWhy)
{
	if (!(kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI))
	{
		return;
	}
	kTF.iFlags &= ~(WW2TF_FLAG_KIDO_BUTAI | WW2TF_FLAG_COLLECTING);
	kPlayer.AI_ww2SetKidoButaiState(2);
	kPlayer.AI_ww2KidoButaiEscorts().clear(); // build 27
	kPlayer.AI_ww2KidoButaiWaitTurns().clear();
	CvString szText;
	szText.Format("Kido Butai: %s; now a normal task force", szWhy);
	kPlayer.AI_ww2TaskForceLog(kTF, szText);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// build 27 (Tigran: "Instead of waiting for transports in Tokyo let them wait near Batavia pameling both Batavia and
// Singapore. Tell 5 transports find Kido Butai near Batavia Singapore region. Some cruisers can join them there.
// Once Batavia and Singapore are captured Midway becomes target. Then another Victory city. Yamato can join them for
// Midway."). The Kido Butai forms in Tokyo on turn 22 as before; from turn WW2_AI_KIDO_BUTAI_RALLY_TURN (23) its
// port is the rally WW2_AI_KIDO_BUTAI_RALLY (Saigon) and it sails there as one stack. The fast transports come to the
// rally too: one far from the port waits in a safe own port for a destroyer of the Kido Butai to escort it, and after
// WW2_AI_KIDO_BUTAI_ESCORT_WAIT turns without one it sails only through Japanese or unowned waters. At the rally up
// to WW2_AI_KIDO_BUTAI_RALLY_CRUISERS free cruisers join. Targets: Singapore and Batavia, the nearer enemy one first;
// its usual rules bombard until the defenses are down, then land. When one falls it goes for the other. When both
// are Japanese, or WW2_AI_KIDO_BUTAI_SOUTH_TURNS turns after it first sailed from the rally, or at turn
// WW2_AI_KIDO_BUTAI_LAST_TURN, it goes back to the rally (build 27b: Saigon, not Tokyo; Tokyo only if Saigon is lost),
// where Yamato joins with her escorts (she sails to the rally with them, ww2YamatoEscorts), and sails for Midway (WW2_AI_KIDO_BUTAI_MIDWAY). After Midway it is a normal task force and
// picks the next victory city by the usual weighted choice. AI Japan only.
// Cost: a pass over the Kido Butai's own members each turn (about 20 ships), and a pass over Japan's ships once
// when it reaches the rally (cruisers). No pathfinding on the player side.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// build 32 (Tigran, 23 Dec 2026: "ready be join by early February, make sure he doesnt join task force until then"): from
// this turn AI Japan's Yamato, and Yamamoto's flagship, sail. Before it they wait in port and join no task force.
static bool ww2YamatoReady()
{
	return GC.getGameINLINE().getGameTurn() >= ww2Define("WW2_AI_YAMATO_READY_TURN", 26);
}

// Build 32: these rules follow Yamamoto's flag. IJN Yamato has them from the start (she carries him from turn 26), IJN
// Musashi once he has moved there, and IJN Nagato if Yamato was sunk before he could board her. At most one ship at a time.
static bool ww2IsYamato(const CvUnit* pUnit)
{
	static int s_iYamato = -2;
	if (s_iYamato == -2)
	{
		s_iYamato = GC.getInfoTypeForString("UNIT_YAMATO", true);
	}
	if (isWW2YamamotoShip(pUnit) && (pUnit->getUnitType() == (UnitTypes)s_iYamato || ww2YamatoReady()))
	{
		return true;
	}
	if (s_iYamato < 0 || pUnit == NULL || pUnit->getUnitType() != (UnitTypes)s_iYamato)
	{
		return false;
	}
	// build 27b: the one ship named WW2_AI_YAMATO_NAME. Build 27 held every Yamato-class battleship AI Japan built
	// (5 to 8 a game) in Tokyo, which is why the log showed "YAMATO joins" up to 5 times in one turn.
	static CvWString s_szName;
	static bool bInit = false;
	if (!bInit)
	{
		bInit = true;
		const char* szName = GC.getDefineSTRING("WW2_AI_YAMATO_NAME");
		s_szName = CvWString((szName != NULL) ? szName : "IJN Yamato");
	}
	return CvWString(pUnit->getNameKey()) == s_szName
		&& pUnit->getScriptData().find("<WW2_YAMAMOTO_LEFT>") == std::string::npos; // build 32: he has moved to Musashi
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// build 27b (Tigran: "keep at least 3 escorts with Yamato at all time. I would prefer cruiser, destroyer and escort
// carrier ... It is world biggest batteship and cannot die in early 1942"). AI Japan's Yamato, while she is in no task
// force, keeps WW2_AI_YAMATO_ESCORTS (3) escorts in her stack: a destroyer, a cruiser and a light carrier if there are
// any (WW2_AI_YAMATO_ESCORT_SHIPS by name first: Hosho sailed with her at Midway), else other destroyers, cruisers and
// light carriers, else an older battleship. Fleet carriers are never taken. She leaves port only with all of them.
// Escorts are recruited only while she is in an own port, from Japan's free ships within WW2_AI_YAMATO_ESCORT_RANGE
// tiles in her sea; those not in her tile sail to her and join her stack. If an escort is sunk or badly damaged at
// sea, she goes to the nearest safe own port with the rest and waits there for a new escort. Her port is the Kido
// Butai's rally (Saigon), else Tokyo, else the nearest own port. A task force takes her with her escorts, as members.
// Cost: one pass over Japan's units a turn (as build 27), a second only on a turn she is short of escorts in port;
// one path a turn for her stack while it sails. Waiting in port is a skip, so there is no loop.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
static bool ww2IsYamatoEscortClass(const CvUnit* pUnit)
{
	int iClass = ww2ShipClass(pUnit);
	if (iClass == WW2SHIP_DESTROYER || iClass == WW2SHIP_CRUISER || iClass == WW2SHIP_BATTLESHIP)
	{
		return true;
	}
	if (iClass == WW2SHIP_CARRIER)
	{
		static int s_iLight = -2;
		if (s_iLight == -2)
		{
			s_iLight = GC.getInfoTypeForString("UNIT_LIGHT_CARRIER", true);
		}
		return s_iLight >= 0 && pUnit->getUnitType() == (UnitTypes)s_iLight; // light (escort) carriers only
	}
	return false;
}

// Yamato in this unit's stack (AI Japan's, in no task force), NULL if none
static CvUnit* ww2YamatoInGroup(const CvPlayerAI& kPlayer, const CvUnit* pUnit)
{
	if (pUnit == NULL || pUnit->getDomainType() != DOMAIN_SEA)
	{
		return NULL;
	}
	CLLNode<IDInfo>* pNode = pUnit->getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = pUnit->getGroup()->nextUnitNode(pNode);
		if (pLoop != NULL && ww2IsYamato(pLoop) && kPlayer.AI_ww2TaskForceIndex(pLoop) < 0)
		{
			return pLoop;
		}
	}
	return NULL;
}

// her escorts: the other warships in her stack
static int ww2YamatoEscortCount(const CvPlayerAI& kPlayer, const CvUnit* pYamato)
{
	int iCount = 0;
	CLLNode<IDInfo>* pNode = pYamato->getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = pYamato->getGroup()->nextUnitNode(pNode);
		if (pLoop != NULL && pLoop != pYamato && ww2IsYamatoEscortClass(pLoop))
		{
			iCount++;
		}
	}
	return iCount;
}

static bool ww2IsYamatoEscort(const CvPlayerAI& kPlayer, const CvUnit* pUnit)
{
	if (pUnit == NULL || ww2IsYamato(pUnit) || kPlayer.isHuman())
	{
		return false;
	}
	const std::vector<int>& aiWay = kPlayer.AI_ww2YamatoEscortsOnWay();
	if (std::find(aiWay.begin(), aiWay.end(), pUnit->getID()) != aiWay.end())
	{
		return true;
	}
	return ww2YamatoInGroup(kPlayer, pUnit) != NULL;
}

// Yamato's port: the Kido Butai's rally (build 31: Truk, before Saigon), else Tokyo, else the nearest own port in her sea
static CvPlot* ww2YamatoPort(CvPlayerAI& kPlayer, const CvUnit* pYamato)
{
	int iSea = ww2SeaArea(pYamato->plot());
	const char* aszPorts[2] = { "WW2_AI_KIDO_BUTAI_RALLY", "WW2_AI_KIDO_BUTAI_PORT" };
	for (int i = 0; i < 2; i++)
	{
		CvPlot* pPort = ww2Plot(ww2DefinePlot(aszPorts[i]));
		if (pPort != NULL && pPort->getPlotCity() != NULL && pPort->getOwnerINLINE() == kPlayer.getID() && ww2CityOnWater(pPort->getPlotCity(), iSea))
		{
			return pPort;
		}
	}
	return ww2Plot(ww2NearestPort(kPlayer, pYamato->plot()));
}

static void ww2YamatoLog(const char* szText)
{
	CvString szLine;
	szLine.Format("Turn %d: Yamato: %s\n", GC.getGameINLINE().getGameTurn(), szText);
	gDLL->logMsg("WW2_TaskForce.log", szLine);
}

// Yamato and the escorts in her stack join a task force as members (they keep sailing as one stack)
static void ww2YamatoJoinTaskForce(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, CvUnit* pYamato, const char* szWhere)
{
	std::vector<CvUnit*> apStack;
	CLLNode<IDInfo>* pNode = pYamato->getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = pYamato->getGroup()->nextUnitNode(pNode);
		if (pLoop != NULL && (pLoop == pYamato || ww2IsYamatoEscortClass(pLoop)) && kPlayer.AI_ww2TaskForceIndex(pLoop) < 0)
		{
			apStack.push_back(pLoop);
		}
	}
	CvWString szNames;
	for (size_t i = 0; i < apStack.size(); i++)
	{
		kTF.aiMembers.push_back(apStack[i]->getID());
		if (apStack[i] != pYamato)
		{
			if (!szNames.empty())
			{
				szNames += L", ";
			}
			szNames += apStack[i]->getName();
		}
	}
	std::vector<int>& aiWay = kPlayer.AI_ww2YamatoEscortsOnWay();
	aiWay.clear(); // escorts still on their way go back to their own jobs
	CvString szText;
	szText.Format("YAMATO joins in %s with her escorts (%S)%s", szWhere, szNames.GetCString(),
		isWW2YamamotoShip(pYamato) ? CvString::format(", Yamamoto aboard %S", CvWString(pYamato->getNameKey()).GetCString()).GetCString() : ""); // build 32
	kPlayer.AI_ww2TaskForceLog(kTF, szText);
}

// once a turn, before the units move: Yamato's stack holds only her escorts (up to WW2_AI_YAMATO_ESCORTS), and in
// port she recruits the missing ones
static void ww2YamatoEscorts(CvPlayerAI& kPlayer)
{
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	std::vector<int>& aiWay = kPlayer.AI_ww2YamatoEscortsOnWay();
	if (kPlayer.isHuman() || s_iJapan < 0 || kPlayer.getCivilizationType() != (CivilizationTypes)s_iJapan)
	{
		aiWay.clear();
		return;
	}
	CvUnit* pYamato = NULL;
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (ww2IsYamato(pLoopUnit))
		{
			pYamato = pLoopUnit;
			break;
		}
	}
	if (pYamato == NULL || pYamato->isCargo() || kPlayer.AI_ww2TaskForceIndex(pYamato) >= 0)
	{
		aiWay.clear(); // gone, or in a task force (whose stack is her escort)
		return;
	}
	int iWanted = ww2Define("WW2_AI_YAMATO_ESCORTS", 3);
	int iRange = ww2Define("WW2_AI_YAMATO_ESCORT_RANGE", 6);
	bool bInPort = pYamato->plot()->isCity() && pYamato->plot()->getOwnerINLINE() == kPlayer.getID();

	// her stack: up to iWanted escorts stay (badly damaged ones leave in port to repair); anything else leaves
	std::vector<CvUnit*> apLeave;
	int iEscorts = 0;
	bool abHave[NUM_WW2SHIP_CLASSES];
	for (int i = 0; i < NUM_WW2SHIP_CLASSES; i++)
	{
		abHave[i] = false;
	}
	CLLNode<IDInfo>* pNode = pYamato->getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = pYamato->getGroup()->nextUnitNode(pNode);
		if (pLoop == NULL || pLoop == pYamato)
		{
			continue;
		}
		bool bKeep = ww2IsYamatoEscortClass(pLoop) && kPlayer.AI_ww2TaskForceIndex(pLoop) < 0 && iEscorts < iWanted
			&& (!bInPort || pLoop->getDamage() * 2 <= pLoop->maxHitPoints());
		if (bKeep)
		{
			iEscorts++;
			abHave[ww2ShipClass(pLoop)] = true;
		}
		else
		{
			apLeave.push_back(pLoop);
		}
	}
	for (size_t i = 0; i < apLeave.size(); i++)
	{
		if (ww2IsYamatoEscortClass(apLeave[i]))
		{
			CvString szText;
			szText.Format("%S leaves her stack%s", apLeave[i]->getName().GetCString(), bInPort ? " (to repair, or one too many)" : "");
			ww2YamatoLog(szText);
		}
		apLeave[i]->joinGroup(NULL);
	}

	// escorts on their way: still free, afloat and not too far
	for (int i = (int)aiWay.size() - 1; i >= 0; i--)
	{
		CvUnit* pWay = kPlayer.getUnit(aiWay[i]);
		if (pWay == NULL || pWay->isCargo() || kPlayer.AI_ww2TaskForceIndex(pWay) >= 0 || pWay->getGroup() == pYamato->getGroup()
			|| pWay->getDamage() * 2 > pWay->maxHitPoints()
			|| plotDistance(pWay->getX_INLINE(), pWay->getY_INLINE(), pYamato->getX_INLINE(), pYamato->getY_INLINE()) > 2 * iRange)
		{
			aiWay.erase(aiWay.begin() + i);
		}
		else
		{
			abHave[ww2ShipClass(pWay)] = true;
		}
	}

	if (!bInPort)
	{
		if (iEscorts < iWanted || pYamato->getDamage() * 100 > pYamato->maxHitPoints() * 30)
		{
			// an escort was lost (or she is hit) at sea: her stack drops its orders and makes for the nearest safe port
			pYamato->getGroup()->setForceUpdate(true);
		}
		return;
	}
	if (iEscorts + (int)aiWay.size() >= iWanted)
	{
		return;
	}

	// recruit: the nearest free ships in range, a destroyer, a cruiser and a light carrier first (named ones first),
	// then any of them, then an older battleship
	static std::vector<CvWString> s_aszNames;
	static bool bInit = false;
	if (!bInit)
	{
		bInit = true;
		const char* szList = GC.getDefineSTRING("WW2_AI_YAMATO_ESCORT_SHIPS");
		std::string sAll((szList != NULL) ? szList : "");
		size_t iPos = 0;
		while (iPos < sAll.size())
		{
			size_t iEnd = sAll.find(';', iPos);
			if (iEnd == std::string::npos)
			{
				iEnd = sAll.size();
			}
			if (iEnd > iPos)
			{
				s_aszNames.push_back(CvWString(sAll.substr(iPos, iEnd - iPos).c_str()));
			}
			iPos = iEnd + 1;
		}
	}
	int iSea = ww2SeaArea(pYamato->plot());
	std::vector<std::pair<int, CvUnit*> > aCandidates; // (score, unit): lower is better
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit == pYamato || pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo() || !ww2IsYamatoEscortClass(pLoopUnit)
			|| pLoopUnit->getGroup() == pYamato->getGroup() || kPlayer.AI_ww2TaskForceIndex(pLoopUnit) >= 0 || ww2IsKidoButaiShip(pLoopUnit)
			|| ww2IsYamato(pLoopUnit) || isWW2YamamotoShip(pLoopUnit) || pLoopUnit->getDamage() * 3 > pLoopUnit->maxHitPoints()
			|| std::find(aiWay.begin(), aiWay.end(), pLoopUnit->getID()) != aiWay.end()
			|| !ww2PlotOnSea(pLoopUnit->plot(), iSea))
		{
			continue;
		}
		int iDistance = plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pYamato->getX_INLINE(), pYamato->getY_INLINE());
		if (iDistance > iRange)
		{
			continue;
		}
		int iScore = iDistance;
		if (ww2ShipClass(pLoopUnit) == WW2SHIP_BATTLESHIP)
		{
			iScore += 1000; // last resort
		}
		bool bNamed = false;
		CvWString szName(pLoopUnit->getNameKey());
		for (size_t i = 0; i < s_aszNames.size(); i++)
		{
			if (szName == s_aszNames[i])
			{
				bNamed = true;
			}
		}
		if (!bNamed)
		{
			iScore += 100;
		}
		aCandidates.push_back(std::make_pair(iScore, pLoopUnit));
	}
	std::sort(aCandidates.begin(), aCandidates.end());
	int iMissing = iWanted - iEscorts - (int)aiWay.size();
	std::vector<CvUnit*> apPicked;
	// first pass: a class she lacks; second pass: any
	for (int iPass = 0; iPass < 2 && (int)apPicked.size() < iMissing; iPass++)
	{
		for (size_t i = 0; i < aCandidates.size() && (int)apPicked.size() < iMissing; i++)
		{
			CvUnit* pUnit = aCandidates[i].second;
			int iClass = ww2ShipClass(pUnit);
			if (std::find(apPicked.begin(), apPicked.end(), pUnit) != apPicked.end())
			{
				continue;
			}
			if (iPass == 0 && (abHave[iClass] || iClass == WW2SHIP_BATTLESHIP))
			{
				continue;
			}
			abHave[iClass] = true;
			apPicked.push_back(pUnit);
		}
	}
	for (size_t i = 0; i < apPicked.size(); i++)
	{
		CvUnit* pUnit = apPicked[i];
		CvString szText;
		if (pUnit->atPlot(pYamato->plot()))
		{
			pUnit->joinGroup(pYamato->getGroup());
			szText.Format("%S joins her escort in %s", pUnit->getName().GetCString(), ww2CityText(pYamato->plot()).GetCString());
		}
		else
		{
			if (pUnit->getGroup()->getNumUnits() > 1)
			{
				pUnit->joinGroup(NULL);
			}
			aiWay.push_back(pUnit->getID());
			szText.Format("%S at (%d,%d) sails to join her escort in %s", pUnit->getName().GetCString(), pUnit->getX_INLINE(), pUnit->getY_INLINE(),
				ww2CityText(pYamato->plot()).GetCString());
		}
		ww2YamatoLog(szText);
	}
	if (apPicked.empty() && GC.getGameINLINE().getGameTurn() % 10 == 0)
	{
		CvString szText;
		szText.Format("waits in %s for escorts (%d of %d), no free ship within %d tiles", ww2CityText(pYamato->plot()).GetCString(), iEscorts, iWanted, iRange);
		ww2YamatoLog(szText);
	}
}

static bool ww2IsEnemyCity(const CvPlayerAI& kPlayer, const CvPlot* pPlot)
{
	return pPlot != NULL && pPlot->getPlotCity() != NULL && atWar(pPlot->getTeam(), kPlayer.getTeam());
}

// the rally port (build 31: Truk, before Saigon), NULL if it is not Japan's
static CvPlot* ww2KidoButaiRally(const CvPlayerAI& kPlayer)
{
	CvPlot* pRally = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_RALLY"));
	if (pRally == NULL || pRally->getPlotCity() == NULL || pRally->getOwnerINLINE() != kPlayer.getID() || pRally->getPlotCity()->waterArea() == NULL)
	{
		return NULL;
	}
	return pRally;
}

// the home port (Tokyo), NULL if it is not Japan's
static CvPlot* ww2KidoButaiHome(const CvPlayerAI& kPlayer)
{
	CvPlot* pHome = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_PORT"));
	if (pHome == NULL || pHome->getPlotCity() == NULL || pHome->getOwnerINLINE() != kPlayer.getID() || pHome->getPlotCity()->waterArea() == NULL)
	{
		return NULL;
	}
	return pHome;
}

// the nearer of Singapore and Batavia that is still an enemy city (not iExclude), NULL if neither
static CvPlot* ww2KidoButaiSouthTarget(const CvPlayerAI& kPlayer, const CvPlot* pFrom, int iExclude)
{
	CvPlot* apTargets[2];
	apTargets[0] = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_TARGET"));		// Batavia
	apTargets[1] = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_TARGET2"));	// Singapore
	CvPlot* pBest = NULL;
	int iBestDistance = MAX_INT;
	for (int i = 0; i < 2; i++)
	{
		if (!ww2IsEnemyCity(kPlayer, apTargets[i]) || ww2PlotIndex(apTargets[i]) == iExclude)
		{
			continue;
		}
		int iDistance = (pFrom != NULL) ? plotDistance(pFrom->getX_INLINE(), pFrom->getY_INLINE(), apTargets[i]->getX_INLINE(), apTargets[i]->getY_INLINE()) : i;
		if (iDistance < iBestDistance)
		{
			iBestDistance = iDistance;
			pBest = apTargets[i];
		}
	}
	return pBest;
}

// a new target and its approach from the port; false if there is no way to it
static bool ww2KidoButaiSetTarget(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, CvPlot* pTarget, const CvPlot* pPort)
{
	if (pTarget == NULL || pPort == NULL)
	{
		return false;
	}
	int iBombard, iLanding;
	if (!ww2PickApproach(kPlayer, pTarget, ww2SeaArea(pPort), pPort, iBombard, iLanding))
	{
		return false;
	}
	kTF.iTargetPlot = ww2PlotIndex(pTarget);
	kTF.iBombardPlot = iBombard;
	kTF.iLandingPlot = iLanding;
	kTF.iSoftenTurns = 0;
	kTF.iFlags &= ~WW2TF_FLAG_RETARGETED;
	return true;
}

// the Midway phase. Build 27b (Tigran: "the rally point must be Saigon not Tokyo"): it stays at the Saigon rally,
// where Yamato and her escorts join, then Midway; Tokyo only if Saigon is lost.
// Build 30 (Tigran, 21 Dec 2026: "hardcode Midway as the first target for task force after Batavia attack"): first the
// ports of WW2_AI_KIDO_BUTAI_MIDWAY_PORTS (Truk, then Kwajalein), in that order, the first one that is Japan's: it lies on
// the way from Saigon to Midway (Saigon-Truk-Midway is as many steps as Saigon-Midway) and Truk has a landing troop.
static CvPlot* ww2KidoButaiMidwayPort(const CvPlayerAI& kPlayer)
{
	const char* szPorts = GC.getDefineSTRING("WW2_AI_KIDO_BUTAI_MIDWAY_PORTS");
	if (szPorts != NULL)
	{
		const char* p = szPorts;
		while (*p != '\0')
		{
			int iX = -1, iY = -1;
			if (sscanf(p, "%d,%d", &iX, &iY) == 2)
			{
				CvPlot* pPort = GC.getMapINLINE().plot(iX, iY);
				if (pPort != NULL && pPort->getPlotCity() != NULL && pPort->getOwnerINLINE() == kPlayer.getID() && pPort->getPlotCity()->waterArea() != NULL)
				{
					return pPort;
				}
			}
			while (*p != '\0' && *p != ';')
			{
				p++;
			}
			if (*p == ';')
			{
				p++;
			}
		}
	}
	CvPlot* pRally = ww2KidoButaiRally(kPlayer);
	return (pRally != NULL) ? pRally : ww2KidoButaiHome(kPlayer);
}

static void ww2KidoButaiToMidway(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, const char* szWhy)
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	kPlayer.AI_ww2SetKidoButaiPhase(1);
	kTF.iFormTurn = iTurn;
	kTF.iStateTurn = iTurn;
	kTF.iIdleTurns = 0;
	kTF.iFlags &= ~WW2TF_FLAG_PICKUP;
	CvPlot* pHome = ww2KidoButaiMidwayPort(kPlayer); // build 30: Truk (build 27b: the Saigon rally)
	if (pHome != NULL)
	{
		kTF.iStagingPlot = ww2PlotIndex(pHome);
	}
	CvPlot* pMidway = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
	CvString szText;
	if (ww2IsEnemyCity(kPlayer, pMidway) && ww2KidoButaiSetTarget(kPlayer, kTF, pMidway, ww2Plot(kTF.iStagingPlot)))
	{
		szText.Format("Kido Butai: %s; forms at %s, where Yamato joins, then MIDWAY", szWhy, ww2CityText(ww2Plot(kTF.iStagingPlot)).GetCString());
	}
	else
	{
		kTF.iTargetPlot = -1;
		szText.Format("Kido Butai: %s; Midway is not an enemy city", szWhy);
	}
	kPlayer.AI_ww2TaskForceLog(kTF, szText);
}

// build 27: one line a turn on every fast transport of the Kido Butai: where it is and what it waits for. Gives out
// the escorts: each waiting fast transport gets the nearest destroyer of the Kido Butai that escorts no other.
static void ww2KidoButaiTransports(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	CvPlot* pStaging = ww2FastTransportPort(kPlayer, kTF);
	bool bTruk = ww2KidoButaiToTruk(kPlayer); // build 31: they sail to Truk on their own, no destroyer fetches them
	if (pStaging == NULL)
	{
		return;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iEscortRange = ww2Define("WW2_AI_KIDO_BUTAI_ESCORT_RANGE", 4);
	std::map<int, int>& kEscorts = kPlayer.AI_ww2KidoButaiEscorts();
	std::map<int, int>& kWaits = kPlayer.AI_ww2KidoButaiWaitTurns();
	// escorts of transports that are no longer members, or of escorts that are gone
	for (std::map<int, int>::iterator it = kEscorts.begin(); it != kEscorts.end(); )
	{
		CvUnit* pTransport = kPlayer.getUnit(it->first);
		CvUnit* pEscort = kPlayer.getUnit(it->second);
		bool bKeep = pTransport != NULL && pEscort != NULL
			&& std::find(kTF.aiMembers.begin(), kTF.aiMembers.end(), it->first) != kTF.aiMembers.end()
			&& std::find(kTF.aiMembers.begin(), kTF.aiMembers.end(), it->second) != kTF.aiMembers.end()
			&& plotDistance(pTransport->getX_INLINE(), pTransport->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE()) > iEscortRange;
		if (!bKeep)
		{
			kEscorts.erase(it++);
		}
		else
		{
			++it;
		}
	}
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit == NULL || !ww2IsFastTransport(pUnit))
		{
			continue;
		}
		int iDistance = plotDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE());
		CvString szWhere;
		szWhere.Format("(%d,%d)%s", pUnit->getX_INLINE(), pUnit->getY_INLINE(), pUnit->plot()->isCity() ? " in port" : " at sea");
		if (pUnit->plot()->getPlotCity() != NULL)
		{
			szWhere = ww2CityText(pUnit->plot());
		}
		CvString szState;
		if (pUnit->atPlot(pStaging))
		{
			kWaits.erase(pUnit->getID());
			szState.Format("in port, %d of %d troops aboard", pUnit->getCargo(), pUnit->cargoSpace());
		}
		else if (iDistance <= iEscortRange)
		{
			kWaits.erase(pUnit->getID());
			szState.Format("%d tiles from port, sails in", iDistance);
		}
		else
		{
			std::map<int, int>::iterator itEscort = kEscorts.find(pUnit->getID());
			if (itEscort == kEscorts.end() && !bTruk)
			{
				// the nearest destroyer of the Kido Butai that escorts no other fast transport
				CvUnit* pBest = NULL;
				int iBestDistance = MAX_INT;
				for (size_t j = 0; j < kTF.aiMembers.size(); j++)
				{
					CvUnit* pLoop = kPlayer.getUnit(kTF.aiMembers[j]);
					if (pLoop == NULL || ww2ShipClass(pLoop) != WW2SHIP_DESTROYER || pLoop->getDamage() * 3 > pLoop->maxHitPoints())
					{
						continue;
					}
					bool bBusy = false;
					for (std::map<int, int>::const_iterator itBusy = kEscorts.begin(); itBusy != kEscorts.end(); ++itBusy)
					{
						if (itBusy->second == pLoop->getID())
						{
							bBusy = true;
						}
					}
					int iLoopDistance = plotDistance(pLoop->getX_INLINE(), pLoop->getY_INLINE(), pUnit->getX_INLINE(), pUnit->getY_INLINE());
					if (!bBusy && iLoopDistance < iBestDistance)
					{
						iBestDistance = iLoopDistance;
						pBest = pLoop;
					}
				}
				if (pBest != NULL)
				{
					kEscorts[pUnit->getID()] = pBest->getID();
					if (pBest->getGroup()->getNumUnits() > 1 && !pBest->atPlot(pUnit->plot()))
					{
						pBest->joinGroup(NULL); // leaves the stack to fetch the transport
					}
					CvString szText;
					szText.Format("destroyer %S leaves (%d,%d) to escort fast transport %S from %s", pBest->getName().GetCString(),
						pBest->getX_INLINE(), pBest->getY_INLINE(), pUnit->getName().GetCString(), szWhere.GetCString());
					kPlayer.AI_ww2TaskForceLog(kTF, szText);
					itEscort = kEscorts.find(pUnit->getID());
				}
			}
			if (kWaits.find(pUnit->getID()) == kWaits.end())
			{
				kWaits[pUnit->getID()] = iTurn;
			}
			if (itEscort != kEscorts.end())
			{
				CvUnit* pEscort = kPlayer.getUnit(itEscort->second);
				szState.Format("%d tiles from port, escort %S %s", iDistance, pEscort->getName().GetCString(),
					pEscort->getGroup() == pUnit->getGroup() ? "with it, sailing in" : "on its way to it");
			}
			else if (bTruk)
			{
				szState.Format("%d tiles from port, sails there on its own through safe waters", iDistance);
			}
			else
			{
				int iWaited = iTurn - kWaits[pUnit->getID()];
				szState.Format("%d tiles from port, no destroyer free to escort it, waited %d turns%s", iDistance, iWaited,
					(iWaited >= ww2Define("WW2_AI_KIDO_BUTAI_ESCORT_WAIT", 4)) ? ", sails through Japanese or unowned waters if it can" : "");
			}
		}
		CvString szText;
		szText.Format("fast transport %S: %s, %s", pUnit->getName().GetCString(), szWhere.GetCString(), szState.GetCString());
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
}

// build 27: up to WW2_AI_KIDO_BUTAI_RALLY_CRUISERS free cruisers near the rally join (once)
// build 27c (Tigran: "the easiest way is Tokyo rondeau. Script already sends Kido Butai there, some HOme Water ships
// can join them there and no more waiting for transports -- the entire task force goes to Saigon where the action and
// transports are"): Yamato and the Home Waters ships named in WW2_AI_KIDO_BUTAI_HOME_SHIPS join the Kido Butai in
// Tokyo as members, so the task force is her escort. Japan's older battleships and the other light carriers stay home.
static bool ww2IsKidoButaiHomeShip(const CvUnit* pUnit)
{
	if (ww2IsYamato(pUnit))
	{
		return ww2YamatoReady(); // build 32: not in Tokyo in December 1941; she joins in Truk (ww2KidoButaiPlan)
	}
	static std::vector<CvWString> s_aszNames;
	static bool bInit = false;
	if (!bInit)
	{
		bInit = true;
		const char* szList = GC.getDefineSTRING("WW2_AI_KIDO_BUTAI_HOME_SHIPS");
		std::string sAll((szList != NULL) ? szList : "");
		size_t iPos = 0;
		while (iPos < sAll.size())
		{
			size_t iEnd = sAll.find(';', iPos);
			if (iEnd == std::string::npos)
			{
				iEnd = sAll.size();
			}
			if (iEnd > iPos)
			{
				s_aszNames.push_back(CvWString(sAll.substr(iPos, iEnd - iPos).c_str()));
			}
			iPos = iEnd + 1;
		}
	}
	CvWString szName(pUnit->getNameKey());
	for (size_t i = 0; i < s_aszNames.size(); i++)
	{
		if (szName == s_aszNames[i])
		{
			return true;
		}
	}
	return false;
}

// build 27c (Tigran: "yes it can pick up"): at its Saigon port the Kido Butai also takes Japan's ordinary transports,
// so it has enough troops to land. Each turn it forms there with fewer than WW2_AI_KIDO_BUTAI_RALLY_TRANSPORTS of
// them, the nearest free ones within WW2_AI_KIDO_BUTAI_RALLY_TRANSPORT_RANGE tiles join: empty ones, or any already
// in the port (a loaded one elsewhere may be on its own landing). Troops board in the port and are ferried and flown
// there as for any forming task force. Cost: one pass over Japan's units on a turn it is short of them.
static void ww2KidoButaiRallyTransports(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, const CvPlot* pPort)
{
	int iWanted = ww2Define("WW2_AI_KIDO_BUTAI_RALLY_TRANSPORTS", 3);
	int iHave = 0;
	int iFast = 0;
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit != NULL && ww2ShipClass(pUnit) == WW2SHIP_TRANSPORT)
		{
			if (ww2IsFastTransport(pUnit))
			{
				iFast++;
			}
			else
			{
				iHave++;
			}
		}
	}
	if (kPlayer.AI_ww2KidoButaiPhase() == 1)
	{
		if (GC.getGameINLINE().getGameTurn() < ww2Define("WW2_AI_MIDWAY_JAPAN_TROOPS_TURN", 28))
		{
			return; // in Truk early: the ordinary transports are still busy with the opening landings
		}
		// build 31: for Midway ordinary transports take the places of the fast ones that were sunk
		iWanted = std::max(iWanted, ww2Define("WW2_AI_KIDO_BUTAI_TRANSPORTS", 5) - iFast);
	}
	if (pPort == NULL || iHave >= iWanted)
	{
		return;
	}
	int iRange = ww2Define("WW2_AI_KIDO_BUTAI_RALLY_TRANSPORT_RANGE", 10);
	if (kPlayer.AI_ww2KidoButaiPhase() == 1)
	{
		iRange = ww2Define("WW2_AI_KIDO_BUTAI_MIDWAY_TRANSPORT_RANGE", 45); // build 31: no free transport is ever near Truk
	}
	int iArea = ww2SeaArea(pPort);
	std::vector<std::pair<int, CvUnit*> > aFree;
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo() || ww2ShipClass(pLoopUnit) != WW2SHIP_TRANSPORT
			|| ww2IsFastTransport(pLoopUnit) || pLoopUnit->AI_getUnitAIType() != UNITAI_ASSAULT_SEA
			|| kPlayer.AI_ww2TaskForceIndex(pLoopUnit) >= 0 || pLoopUnit->getDamage() * 2 > pLoopUnit->maxHitPoints()
			|| (pLoopUnit->hasCargo() && !pLoopUnit->atPlot(pPort)) || !ww2PlotOnSea(pLoopUnit->plot(), iArea))
		{
			continue;
		}
		int iDistance = plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pPort->getX_INLINE(), pPort->getY_INLINE());
		if (iDistance <= iRange)
		{
			aFree.push_back(std::make_pair(iDistance, pLoopUnit));
		}
	}
	std::sort(aFree.begin(), aFree.end());
	for (size_t i = 0; i < aFree.size() && iHave < iWanted; i++)
	{
		CvUnit* pUnit = aFree[i].second;
		kTF.aiMembers.push_back(pUnit->getID());
		iHave++;
		if (pUnit->getGroup()->getNumUnits() > 1)
		{
			pUnit->joinGroup(NULL);
		}
		CvString szText;
		szText.Format("transport joins at %s, %d tiles away (%d of %d)", ww2CityText(pPort).GetCString(), aFree[i].first, iHave, iWanted);
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
}

static void ww2KidoButaiCruisers(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, const CvPlot* pRally)
{
	if (kTF.iFlags & WW2TF_FLAG_CRUISERS)
	{
		return;
	}
	kTF.iFlags |= WW2TF_FLAG_CRUISERS;
	int iWanted = ww2Define("WW2_AI_KIDO_BUTAI_RALLY_CRUISERS", 2);
	int iRange = ww2Define("WW2_AI_KIDO_BUTAI_CRUISER_RANGE", 8);
	int iArea = ww2SeaArea(pRally);
	std::vector<std::pair<int, CvUnit*> > aFree;
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo() || ww2ShipClass(pLoopUnit) != WW2SHIP_CRUISER
			|| kPlayer.AI_ww2TaskForceIndex(pLoopUnit) >= 0 || pLoopUnit->getDamage() * 2 > pLoopUnit->maxHitPoints()
			|| !ww2PlotOnSea(pLoopUnit->plot(), iArea) || ww2IsYamatoEscort(kPlayer, pLoopUnit)) // build 27b
		{
			continue;
		}
		int iDistance = plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pRally->getX_INLINE(), pRally->getY_INLINE());
		if (iDistance <= iRange)
		{
			aFree.push_back(std::make_pair(iDistance, pLoopUnit));
		}
	}
	std::sort(aFree.begin(), aFree.end());
	for (size_t i = 0; i < aFree.size() && (int)i < iWanted; i++)
	{
		CvUnit* pUnit = aFree[i].second;
		kTF.aiMembers.push_back(pUnit->getID());
		if (pUnit->getGroup()->getNumUnits() > 1)
		{
			pUnit->joinGroup(NULL);
		}
		CvString szText;
		szText.Format("cruiser %S joins at the rally, %d tiles away", pUnit->getName().GetCString(), aFree[i].first);
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
	if (aFree.empty())
	{
		kPlayer.AI_ww2TaskForceLog(kTF, "no free cruiser near the rally to join");
	}
}

// build 27: the Kido Butai's port and target for its phase, each turn while it forms. Returns false once it is a
// normal task force (released).
static bool ww2KidoButaiPlan(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, CvUnit* pFlag)
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	if (kPlayer.AI_ww2KidoButaiPhase() == 0)
	{
		CvPlot* pRally = ww2KidoButaiRally(kPlayer);
		CvPlot* pPort = (pRally != NULL) ? pRally : pStaging;
		int iSouth = kPlayer.AI_ww2KidoButaiSouthTurn();
		bool bTruk = ww2KidoButaiToTruk(kPlayer);
		CvPlot* pMidwayPlot = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
		CvPlot* pSouth = bTruk ? pMidwayPlot : ww2KidoButaiSouthTarget(kPlayer, pPort, -1);
		if (bTruk && (pStaging == pRally || !ww2IsEnemyCity(kPlayer, pMidwayPlot)))
		{
			ww2KidoButaiToMidway(kPlayer, kTF, "no trip south"); // build 31
		}
		else if (pSouth == NULL)
		{
			ww2KidoButaiToMidway(kPlayer, kTF, "Singapore and Batavia are Japanese");
		}
		else if (iTurn >= ww2Define("WW2_AI_KIDO_BUTAI_MIDWAY_TURN", 30))
		{
			// build 30: Midway in time for its quest (Singapore and Java fall to the surrender scripts from turns 27-28)
			ww2KidoButaiToMidway(kPlayer, kTF, "Midway's turn has come");
		}
		else if (iSouth >= 0 && iTurn - iSouth > ww2Define("WW2_AI_KIDO_BUTAI_SOUTH_TURNS", 20))
		{
			ww2KidoButaiToMidway(kPlayer, kTF, "time is up for Singapore and Batavia");
		}
		else if (iTurn > ww2Define("WW2_AI_KIDO_BUTAI_LAST_TURN", 60))
		{
			ww2KidoButaiToMidway(kPlayer, kTF, "still in port at the last turn for Singapore and Batavia");
		}
		else
		{
			// to the rally, as one stack, from turn WW2_AI_KIDO_BUTAI_RALLY_TURN
			// build 27c: it leaves Tokyo once Yamato and the Home Waters ships are there, or after
			// WW2_AI_KIDO_BUTAI_HOME_WAIT turns; one not there by then stays home (Yamato then keeps her own escorts)
			bool bLeave = (pRally != NULL && pStaging != pRally && iTurn >= ww2Define("WW2_AI_KIDO_BUTAI_RALLY_TURN", 23));
			if (bLeave)
			{
				bool bLate = iTurn >= ww2Define("WW2_AI_KIDO_BUTAI_RALLY_TURN", 23) + ww2Define("WW2_AI_KIDO_BUTAI_HOME_WAIT", 3);
				std::vector<int> aiKeep;
				CvWString szAway;
				for (size_t i = 0; i < kTF.aiMembers.size(); i++)
				{
					CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
					if (pUnit != NULL && pStaging != NULL && ww2IsKidoButaiHomeShip(pUnit) && !pUnit->atPlot(pStaging))
					{
						if (!szAway.empty())
						{
							szAway += L", ";
						}
						szAway += pUnit->getName();
						if (bLate)
						{
							if (pUnit->getGroup()->getNumUnits() > 1)
							{
								pUnit->joinGroup(NULL);
							}
							continue; // stays home
						}
					}
					aiKeep.push_back(kTF.aiMembers[i]);
				}
				if (!szAway.empty())
				{
					CvString szText;
					if (bLate)
					{
						kTF.aiMembers.swap(aiKeep);
						szText.Format("Kido Butai leaves %s without %S (not there in time, they stay home)", ww2CityText(pStaging).GetCString(), szAway.GetCString());
					}
					else
					{
						szText.Format("Kido Butai waits in %s for %S", ww2CityText(pStaging).GetCString(), szAway.GetCString());
						bLeave = false;
					}
					kPlayer.AI_ww2TaskForceLog(kTF, szText);
				}
			}
			if (bLeave)
			{
				if (pFlag != NULL && pFlag->atPlot(pStaging))
				{
					for (size_t i = 0; i < kTF.aiMembers.size(); i++)
					{
						CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
						if (pUnit != NULL && pUnit != pFlag && pUnit->atPlot(pStaging) && pUnit->getGroup() != pFlag->getGroup() && ww2ShipClass(pUnit) != WW2SHIP_SUB)
						{
							pUnit->joinGroup(pFlag->getGroup());
						}
					}
				}
				WW2TaskForceCount kCount;
				ww2CountTaskForce(kPlayer, kTF, (pFlag != NULL) ? pFlag->getGroup() : NULL, kCount);
				CvString szText;
				szText.Format("Kido Butai sails from %s to the rally at %s as one stack: %s", ww2CityText(pStaging).GetCString(),
					ww2CityText(pRally).GetCString(), ww2CountText(kCount).GetCString());
				kPlayer.AI_ww2TaskForceLog(kTF, szText);
				kTF.iStagingPlot = ww2PlotIndex(pRally);
				kTF.iFormTurn = iTurn; // its waits count from here
				pStaging = pRally;
				if (bTruk)
				{
					ww2KidoButaiToMidway(kPlayer, kTF, "left Tokyo for Truk, no trip south"); // build 31
				}
			}
			if (kPlayer.AI_ww2KidoButaiPhase() == 0 && pRally != NULL && pFlag != NULL && pFlag->atPlot(pRally))
			{
				ww2KidoButaiCruisers(kPlayer, kTF, pRally);
				ww2KidoButaiRallyTransports(kPlayer, kTF, pRally); // build 27c
			}
			if (kPlayer.AI_ww2KidoButaiPhase() == 0 && (kTF.iTargetPlot != ww2PlotIndex(pSouth) || kTF.iBombardPlot < 0))
			{
				if (ww2KidoButaiSetTarget(kPlayer, kTF, pSouth, pStaging))
				{
					CvString szText;
					szText.Format("Kido Butai target: %s", ww2CityText(pSouth).GetCString());
					kPlayer.AI_ww2TaskForceLog(kTF, szText);
				}
				else if (!bTruk) // from Tokyo to Truk it needs no approach to Midway yet
				{
					CvPlot* pOther = ww2KidoButaiSouthTarget(kPlayer, pPort, ww2PlotIndex(pSouth));
					if (!ww2KidoButaiSetTarget(kPlayer, kTF, pOther, pStaging))
					{
						ww2KidoButaiToMidway(kPlayer, kTF, "no way to Singapore or Batavia");
					}
				}
			}
		}
	}
	if (kPlayer.AI_ww2KidoButaiPhase() == 1)
	{
		CvPlot* pMidway = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
		if (!ww2IsEnemyCity(kPlayer, pMidway))
		{
			ww2KidoButaiRelease(kPlayer, kTF, "Midway is not an enemy city");
			kTF.iTargetPlot = -1;
			return false;
		}
		// build 30: counted from the switch to Midway (or the arrival in port after a return), not from the wait in port
		if (iTurn - kTF.iStateTurn > 3 * ww2Define("WW2_AI_TF_FORM_TURNS", 10))
		{
			ww2KidoButaiRelease(kPlayer, kTF, "not ready for Midway in time");
			return false;
		}
		CvPlot* pHome = ww2KidoButaiMidwayPort(kPlayer); // build 30: Truk (build 27b: the Saigon rally, Tokyo only if Saigon is lost)
		if (pHome != NULL && kTF.iStagingPlot != ww2PlotIndex(pHome))
		{
			kTF.iStagingPlot = ww2PlotIndex(pHome);
			pStaging = pHome;
		}
		if (pStaging != NULL && (pFlag == NULL || !pFlag->atPlot(pStaging)))
		{
			kTF.iFormTurn = iTurn; // build 30: still on its way to the Midway port; its short wait there counts from arrival
		}
		if (kTF.iTargetPlot != ww2PlotIndex(pMidway) || kTF.iBombardPlot < 0)
		{
			if (!ww2KidoButaiSetTarget(kPlayer, kTF, pMidway, pStaging))
			{
				ww2KidoButaiRelease(kPlayer, kTF, "no way to Midway");
				kTF.iTargetPlot = -1;
				return false;
			}
		}
		if (pStaging != NULL && pFlag != NULL && pFlag->atPlot(pStaging) && ww2KidoButaiToTruk(kPlayer))
		{
			ww2KidoButaiCruisers(kPlayer, kTF, pStaging); // build 31: it joined them at the southern rally before
		}
		if (pStaging != NULL)
		{
			// build 27c: troops for Midway too; build 31: called while the fleet is still on its way, so they arrive with it
			ww2KidoButaiRallyTransports(kPlayer, kTF, pStaging);
		}
		// build 27b: Yamato joins at the rally with her escorts (they sail to Saigon together, ww2YamatoEscorts); build 27c:
		// only if she was not in the Kido Butai from Tokyo
		if (pStaging != NULL)
		{
			CLLNode<IDInfo>* pNode = pStaging->headUnitNode();
			CvUnit* pYamato = NULL;
			while (pNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = pStaging->nextUnitNode(pNode);
				if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == kPlayer.getID() && ww2IsYamato(pLoopUnit) && ww2YamatoReady() && kPlayer.AI_ww2TaskForceIndex(pLoopUnit) < 0
					&& pLoopUnit->getDamage() * 2 <= pLoopUnit->maxHitPoints())
				{
					pYamato = pLoopUnit;
				}
			}
			if (pYamato != NULL)
			{
				ww2YamatoJoinTaskForce(kPlayer, kTF, pYamato, CvString(ww2CityText(pStaging) + " for Midway").GetCString());
			}
		}
	}
	return true;
}

// build 27b: AI Japan's Yamato stack (her and her escorts, in no task force), run by whichever ship leads the stack,
// and an escort on its way to her. Waits in an own port until she has WW2_AI_YAMATO_ESCORTS escorts, then sails to her
// port (the Saigon rally, else Tokyo) and stays there; at sea short of escorts, or hit, it makes for the nearest safe
// own port. 0 not concerned, 1 done, 2 group changed.
int CvUnitAI::AI_ww2YamatoHold()
{
	if (isHuman() || getDomainType() != DOMAIN_SEA || isCargo())
	{
		return 0;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	if (s_iJapan < 0 || kOwner.getCivilizationType() != (CivilizationTypes)s_iJapan || kOwner.AI_ww2TaskForceIndex(this) >= 0)
	{
		return 0;
	}
	// build 32: until WW2_AI_YAMATO_READY_TURN Yamamoto's flagship Nagato, and whoever shares her stack, waits in port
	if (!ww2YamatoReady() && plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		CLLNode<IDInfo>* pFlagNode = getGroup()->headUnitNode();
		while (pFlagNode != NULL)
		{
			CvUnit* pLoop = ::getUnit(pFlagNode->m_data);
			pFlagNode = getGroup()->nextUnitNode(pFlagNode);
			if (isWW2YamamotoShip(pLoop) && !ww2IsYamato(pLoop))
			{
				getGroup()->pushMission(MISSION_SKIP);
				return 1;
			}
		}
	}
	std::vector<int>& aiWay = kOwner.AI_ww2YamatoEscortsOnWay();
	std::vector<int>::iterator itWay = std::find(aiWay.begin(), aiWay.end(), getID());
	CvUnit* pYamato = ww2YamatoInGroup(kOwner, this);
	if (itWay != aiWay.end() && pYamato == NULL)
	{
		// an escort on its way to her
		pYamato = NULL;
		int iLoop;
		for (CvUnit* pLoopUnit = kOwner.firstUnit(&iLoop); pLoopUnit != NULL && pYamato == NULL; pLoopUnit = kOwner.nextUnit(&iLoop))
		{
			if (ww2IsYamato(pLoopUnit))
			{
				pYamato = pLoopUnit;
			}
		}
		if (pYamato == NULL || kOwner.AI_ww2TaskForceIndex(pYamato) >= 0 || pYamato->isCargo())
		{
			aiWay.erase(itWay);
			return 0;
		}
		if (getGroup()->getNumUnits() > 1)
		{
			joinGroup(NULL);
			return 2;
		}
		if (atPlot(pYamato->plot()))
		{
			aiWay.erase(itWay);
			joinGroup(pYamato->getGroup());
			return 2;
		}
		if (generatePath(pYamato->plot(), 0, true))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pYamato->getX_INLINE(), pYamato->getY_INLINE());
			return 1;
		}
		aiWay.erase(itWay); // no way to her: another escort next turn
		return 0;
	}
	if (pYamato == NULL)
	{
		return 0;
	}
	int iEscorts = ww2YamatoEscortCount(kOwner, pYamato);
	int iWanted = ww2Define("WW2_AI_YAMATO_ESCORTS", 3);
	bool bHit = false;
	CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = getGroup()->nextUnitNode(pNode);
		if (pLoop != NULL && pLoop->getDamage() * 100 > pLoop->maxHitPoints() * 30)
		{
			bHit = (pLoop == pYamato) || bHit;
		}
	}
	bool bInPort = plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE();
	CvPlot* pPort = ww2YamatoPort(kOwner, pYamato);
	if (bInPort)
	{
		if (bHit)
		{
			getGroup()->pushMission(MISSION_HEAL);
			return 1;
		}
		if (iEscorts < iWanted || pPort == NULL || atPlot(pPort) || !ww2YamatoReady()) // build 32: fitting out until then
		{
			getGroup()->pushMission(MISSION_SKIP); // waits for her escorts (ww2YamatoEscorts recruits them), or is home
			return 1;
		}
		if (generatePath(pPort, 0, true))
		{
			CvString szText;
			szText.Format("sails from %s to %s with %d escorts", ww2CityText(plot()).GetCString(), ww2CityText(pPort).GetCString(), iEscorts);
			ww2YamatoLog(szText);
			getGroup()->pushMission(MISSION_MOVE_TO, pPort->getX_INLINE(), pPort->getY_INLINE());
			return 1;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return 1;
	}
	// at sea
	if (iEscorts < iWanted || bHit || pPort == NULL)
	{
		// the nearest safe own port in her sea; a path is looked for to the three nearest at most
		std::vector<std::pair<int, CvCity*> > aPorts;
		int iCityLoop;
		for (CvCity* pLoopCity = kOwner.firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iCityLoop))
		{
			if (ww2CityOnWater(pLoopCity, ww2SeaArea(plot())) && kOwner.AI_getPlotDanger(pLoopCity->plot(), 2, false) == 0)
			{
				aPorts.push_back(std::make_pair(plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()), pLoopCity));
			}
		}
		std::sort(aPorts.begin(), aPorts.end());
		for (size_t k = 0; k < aPorts.size() && k < 3; k++)
		{
			CvPlot* pSafe = aPorts[k].second->plot();
			if (generatePath(pSafe, 0, true))
			{
				CvString szText;
				szText.Format("at (%d,%d) with %d of %d escorts%s: to the nearest safe port, %s", getX_INLINE(), getY_INLINE(), iEscorts, iWanted,
					bHit ? ", hit" : "", ww2CityText(pSafe).GetCString());
				ww2YamatoLog(szText);
				getGroup()->pushMission(MISSION_MOVE_TO, pSafe->getX_INLINE(), pSafe->getY_INLINE());
				return 1;
			}
		}
		if (pPort == NULL)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return 1;
		}
	}
	if (generatePath(pPort, 0, true))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pPort->getX_INLINE(), pPort->getY_INLINE());
		return 1;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return 1;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// build 36 (Tigran: the AI "is often sailing BBs and CVs solo, and they become easy prey"; "sometimes it is historical to
// take risks, just reduce these cases"; "its ok to leave the port solo attack and go back to protected port. staying alone
// in open sea is bad most of the time"). The normal sea orders never asked whether a battleship or carrier had a destroyer
// or cruiser with it, and counted a battleship as a carrier's escort. Now one or two of them without an escort, in no task
// force, wait in a protected port, sortie only when they can be back the same turn, and make for port when caught at sea.
// WW2_AI_LONE_CAPITAL_CHANCE percent of the time a ship takes its usual orders all the same.
// Cost: a few integer checks per ship; at most 3 paths for a lone ship at sea and 1 for a free destroyer or cruiser.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

// one or two battleships or carriers short of escorts, with no transports, and no other rule in charge of them?
static bool ww2CapitalsAlone(const CvPlayerAI& kPlayer, const CvSelectionGroup* pGroup)
{
	int iCapitals = 0;
	int iEscorts = 0;
	bool bGathering = (kPlayer.AI_ww2KidoButaiState() == 0); // the Kido Butai's ships go home to Tokyo to form it
	CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = pGroup->nextUnitNode(pNode);
		if (pLoop == NULL || pLoop->getDomainType() != DOMAIN_SEA)
		{
			continue;
		}
		int iClass = ww2ShipClass(pLoop);
		if (iClass == WW2SHIP_TRANSPORT || pLoop->isCargo() || kPlayer.AI_ww2TaskForceIndex(pLoop) >= 0 || ww2IsYamato(pLoop))
		{
			return false;
		}
		if (iClass == WW2SHIP_CARRIER || iClass == WW2SHIP_BATTLESHIP)
		{
			if ((bGathering && ww2IsKidoButaiShip(pLoop)) || ww2IsDoolittleShip(pLoop))
			{
				return false;
			}
			iCapitals++;
		}
		else if (iClass == WW2SHIP_CRUISER || iClass == WW2SHIP_DESTROYER)
		{
			iEscorts++;
		}
	}
	return iCapitals > 0 && iCapitals < 3 && iEscorts < GC.getDefineINT("WW2_AI_CAPITAL_ESCORTS"); // three together are a fleet
}

// a destroyer or cruiser with no other duty, fit to escort
static bool ww2IsFreeEscort(const CvPlayerAI& kPlayer, const CvUnit* pUnit)
{
	int iClass = ww2ShipClass(pUnit);
	if ((iClass != WW2SHIP_DESTROYER && iClass != WW2SHIP_CRUISER) || pUnit->getOwnerINLINE() != kPlayer.getID() || pUnit->isCargo()
		|| pUnit->hasCargo() || pUnit->getGroup()->getNumUnits() > 1 || pUnit->getDamage() * 2 > pUnit->maxHitPoints())
	{
		return false;
	}
	UnitAITypes eAI = pUnit->AI_getUnitAIType();
	return (eAI == UNITAI_ATTACK_SEA || eAI == UNITAI_RESERVE_SEA || eAI == UNITAI_ESCORT_SEA)
		&& kPlayer.AI_ww2TaskForceIndex(pUnit) < 0 && !ww2IsYamatoEscort(kPlayer, pUnit)
		&& !(kPlayer.AI_ww2KidoButaiState() == 0 && ww2IsKidoButaiShip(pUnit));
}

static int ww2LandDefenders(const CvPlot* pPlot)
{
	int iCount = 0;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoop != NULL && pLoop->getDomainType() == DOMAIN_LAND && pLoop->canDefend())
		{
			iCount++;
		}
	}
	return iCount;
}

// our ships on this tile make it a fleet: a destroyer or cruiser, or three battleships or carriers
static bool ww2IsFleetTile(const CvPlot* pPlot, PlayerTypes ePlayer)
{
	int iCapitals = 0;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoop == NULL || pLoop->getOwnerINLINE() != ePlayer)
		{
			continue;
		}
		int iClass = ww2ShipClass(pLoop);
		if (iClass == WW2SHIP_CRUISER || iClass == WW2SHIP_DESTROYER)
		{
			return true;
		}
		if (iClass == WW2SHIP_CARRIER || iClass == WW2SHIP_BATTLESHIP)
		{
			iCapitals++;
		}
	}
	return iCapitals >= 3;
}

static void ww2CapitalLog(const CvUnit* pUnit, const char* szText, const CvPlot* pTo)
{
	CvString szLine;
	szLine.Format("Turn %d: %S's %S at (%d,%d) %s (%d,%d)\n", GC.getGameINLINE().getGameTurn(),
		GET_PLAYER(pUnit->getOwnerINLINE()).getCivilizationShortDescription(), pUnit->getName().GetCString(),
		pUnit->getX_INLINE(), pUnit->getY_INLINE(), szText, pTo->getX_INLINE(), pTo->getY_INLINE());
	gDLL->logMsg("WW2_CapitalShips.log", szLine);
}

// attacks the enemy ships at sea with the best odds, at most iMaxSteps tiles away and this turn; bMustReturn: only if
// the moves left after it are enough for the way back
bool CvUnitAI::AI_ww2CapitalAttack(int iMaxSteps, int iMinOdds, bool bMustReturn)
{
	if (isMadeAttack() || !canAttack())
	{
		return false;
	}
	int iMoves = MAX_INT;
	CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoop = ::getUnit(pNode->m_data);
		pNode = getGroup()->nextUnitNode(pNode);
		iMoves = std::min(iMoves, pLoop->movesLeft());
	}
	int iRange = std::min(iMaxSteps, iMoves / (GC.getMOVE_DENOMINATOR() * (bMustReturn ? 2 : 1)));
	CvPlot* pBest = NULL;
	int iBestOdds = iMinOdds - 1;
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isWater() || atPlot(pLoopPlot) || !AI_plotValid(pLoopPlot) || !pLoopPlot->isVisibleEnemyUnit(this))
			{
				continue;
			}
			int iOdds = getGroup()->AI_attackOdds(pLoopPlot, true);
			int iPathTurns;
			if (iOdds <= iBestOdds || !generatePath(pLoopPlot, 0, true, &iPathTurns) || iPathTurns > 1)
			{
				continue;
			}
			int iLeft = getPathLastNode()->m_iData1;
			if (bMustReturn && iLeft < iMoves - iLeft)
			{
				continue;
			}
			iBestOdds = iOdds;
			pBest = pLoopPlot;
		}
	}
	if (pBest == NULL)
	{
		return false;
	}
	ww2CapitalLog(this, bMustReturn ? "sorties from port against" : "attacks next to it", pBest);
	m_iWW2GatherTurn = GC.getGameINLINE().getGameTurn(); // build 36: the turn of its last lone attack (saved)
	getGroup()->pushMission(MISSION_MOVE_TO, pBest->getX_INLINE(), pBest->getY_INLINE());
	return true;
}

// 0 not concerned (usual orders), 1 done, 2 group changed
int CvUnitAI::AI_ww2CapitalEscort(bool bAfterAttack)
{
	int iWanted = GC.getDefineINT("WW2_AI_CAPITAL_ESCORTS"); // 0 = off
	if (iWanted <= 0 || isHuman() || isBarbarian() || getDomainType() != DOMAIN_SEA || isCargo())
	{
		return 0;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iLoop;

	if (!ww2CapitalsAlone(kOwner, getGroup()))
	{
		// a free destroyer or cruiser: is a battleship or carrier waiting in port for one?
		if (bAfterAttack || !ww2IsFreeEscort(kOwner, this) || kOwner.AI_getPlotDanger(plot(), 1, false) > 0)
		{
			return 0;
		}
		int iSea = ww2SeaArea(plot());
		int iBest = ww2Define("WW2_AI_CAPITAL_ESCORT_RANGE", 25) + 1;
		CvUnit* pBest = NULL;
		for (CvUnit* pLoop = kOwner.firstUnit(&iLoop); pLoop != NULL; pLoop = kOwner.nextUnit(&iLoop))
		{
			if (pLoop->getDomainType() != DOMAIN_SEA || pLoop->getGroup()->getHeadUnit() != pLoop)
			{
				continue;
			}
			int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pLoop->getX_INLINE(), pLoop->getY_INLINE());
			if (iDistance >= iBest || pLoop->getDamage() * 100 > pLoop->maxHitPoints() * 30 || !pLoop->plot()->isCity()
				|| ww2SeaArea(pLoop->plot()) != iSea || !ww2CapitalsAlone(kOwner, pLoop->getGroup())
				|| kOwner.AI_unitTargetMissionAIs(pLoop, MISSIONAI_GROUP, getGroup()) >= iWanted)
			{
				continue;
			}
			iBest = iDistance;
			pBest = pLoop;
		}
		if (pBest == NULL)
		{
			return 0;
		}
		if (atPlot(pBest->plot()))
		{
			ww2CapitalLog(this, "joins as escort the ship at", pBest->plot());
			joinGroup(pBest->getGroup());
			return 2;
		}
		if (!generatePath(pBest->plot(), 0, true))
		{
			return 0;
		}
		ww2CapitalLog(this, "sails to escort the ship at", pBest->plot());
		getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBest->getOwnerINLINE(), pBest->getID(), 0, false, false, MISSIONAI_GROUP, NULL, pBest);
		return 1;
	}

	// the last act: only Japan's big ships still keep it from surrendering, so America's free ships hunt them as before
	if (ww2OnlyShipsLeft(kOwner))
	{
		return 0;
	}

	// a neutral port is no refuge: its borders are closed to a nation at war (29 Dec 2026: this rule had sent the New Jersey
	// into a Soviet port on turn 95, 14 turns before the USSR joined the war)
	bool bNeutral = plot()->isWW2NeutralFor(getTeam());
	bool bInPort = !bNeutral && plot()->isCity() && plot()->isFriendlyCity(*this, false);
	bool bBattleship = (ww2ShipClass(this) == WW2SHIP_BATTLESHIP);
	bool bHit = getDamage() * 100 > maxHitPoints() * 30;

	// next to the enemy with our fleet on this tile: the ships of one stack attack one after another
	if (!bAfterAttack && ww2IsFleetTile(plot(), getOwnerINLINE()))
	{
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot* pAdjacent = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)iI);
			if (pAdjacent != NULL && pAdjacent->isWater() && pAdjacent->isVisibleEnemyUnit(this))
			{
				return 0;
			}
		}
	}

	// a free destroyer or cruiser on this tile comes along (a damaged ship in port repairs first)
	if (!bInPort || !bHit)
	{
		CLLNode<IDInfo>* pNode = plot()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoop = ::getUnit(pNode->m_data);
			pNode = plot()->nextUnitNode(pNode);
			if (pLoop != NULL && pLoop->getGroup() != getGroup() && ww2IsFreeEscort(kOwner, pLoop))
			{
				ww2CapitalLog(pLoop, "joins as escort the ship at", plot());
				pLoop->joinGroup(getGroup());
				return 2;
			}
		}
	}

	// build 36: no two lone attacks in a row. A ship that attacked alone within the last WW2_AI_CAPITAL_SORTIE_REST turns stays
	// in its port (shelling from port is still allowed). In the game of 28 Dec 2026 Illinois made two lone attacks in a row
	// at Hanoi. The field is the transports' waiting turn, which a battleship or carrier never uses.
	int iNow = GC.getGameINLINE().getGameTurn();
	if (bAfterAttack && !bInPort && isMadeAttack())
	{
		m_iWW2GatherTurn = iNow;
	}
	bool bRests = bInPort && m_iWW2GatherTurn >= 0 && iNow - m_iWW2GatherTurn <= GC.getDefineINT("WW2_AI_CAPITAL_SORTIE_REST");

	// now and then it takes the risk and gets its usual orders. No dice here: the answer must stay the same for some turns,
	// or a ship that sailed would be called home the next turn. It comes from the ship's saved birthmark and the date.
	if (!bAfterAttack && !bHit && !bRests)
	{
		int iPeriod = ww2Define("WW2_AI_LONE_CAPITAL_TURNS", 8);
		unsigned int uiRoll = (unsigned int)AI_getBirthmark() * 7919u + (unsigned int)getID() * 104729u
			+ (unsigned int)((GC.getGameINLINE().getGameTurn() + getID() % iPeriod) / iPeriod) * 1299709u;
		uiRoll ^= uiRoll >> 15;
		uiRoll *= 2246822519u;
		uiRoll ^= uiRoll >> 13;
		if ((int)(uiRoll % 100) < GC.getDefineINT("WW2_AI_LONE_CAPITAL_CHANCE"))
		{
			return 0;
		}
	}

	if (bInPort)
	{
		if (bBattleship && !isMadeAttack() && AI_RbombardNaval())
		{
			return 1;
		}
		if (!bHit && !bRests && AI_ww2CapitalAttack(MAX_INT, ww2Define("WW2_AI_CAPITAL_SORTIE_ODDS", 60), true))
		{
			return 1;
		}
		if (ww2LandDefenders(plot()) < 2 && kOwner.AI_getPlotDanger(plot(), 2, false) > 0)
		{
			return 0; // the port may fall: the usual orders take it out
		}
		getGroup()->pushMission((bHit && getGroup()->canStartMission(MISSION_HEAL, -1, -1)) ? MISSION_HEAL : MISSION_SKIP);
		return 1;
	}

	// at sea
	if (bBattleship && !bHit && AI_ww2CapitalAttack(1, 70, false))
	{
		return 1;
	}
	int iSea = ww2SeaArea(plot());
	std::vector<std::pair<int, int> > aPorts; // distance, map index
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iP);
		if (!kLoop.isAlive() || atWar(kLoop.getTeam(), getTeam()))
		{
			continue;
		}
		for (CvCity* pCity = kLoop.firstCity(&iLoop); pCity != NULL; pCity = kLoop.nextCity(&iLoop))
		{
			if (pCity->plot()->isFriendlyCity(*this, false) && !pCity->plot()->isWW2NeutralFor(getTeam()) && ww2CityOnWater(pCity, iSea))
			{
				aPorts.push_back(std::make_pair(plotDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()),
					GC.getMapINLINE().plotNumINLINE(pCity->getX_INLINE(), pCity->getY_INLINE())));
			}
		}
	}
	std::sort(aPorts.begin(), aPorts.end());
	CvPlot* pHome = NULL;
	int iHomeTurns = MAX_INT;
	int iPaths = 0;
	for (size_t k = 0; k < aPorts.size() && iPaths < 3 && iHomeTurns > 1; k++)
	{
		CvPlot* pPort = GC.getMapINLINE().plotByIndexINLINE(aPorts[k].second);
		int iDefenders = ww2LandDefenders(pPort);
		if (iDefenders <= 0 || (iDefenders < 2 && kOwner.AI_getPlotDanger(pPort, 2, false) > 0))
		{
			continue;
		}
		iPaths++;
		int iPathTurns;
		if (generatePath(pPort, 0, true, &iPathTurns) && iPathTurns < iHomeTurns)
		{
			iHomeTurns = iPathTurns;
			pHome = pPort;
		}
	}
	if (iHomeTurns > 1)
	{
		// no port this turn: spend the night with a fleet of ours, if one is near enough
		if (!bNeutral && ww2IsFleetTile(plot(), getOwnerINLINE()))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return 1;
		}
		int iRange = movesLeft() / GC.getMOVE_DENOMINATOR();
		int iTries = 0;
		for (int iDX = -iRange; iDX <= iRange && iTries < 2; iDX++)
		{
			for (int iDY = -iRange; iDY <= iRange && iTries < 2; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
				int iPathTurns;
				if (pLoopPlot == NULL || !pLoopPlot->isWater() || atPlot(pLoopPlot) || pLoopPlot->isWW2NeutralFor(getTeam())
					|| !ww2IsFleetTile(pLoopPlot, getOwnerINLINE()))
				{
					continue;
				}
				iTries++;
				if (generatePath(pLoopPlot, 0, true, &iPathTurns) && iPathTurns <= 1)
				{
					ww2CapitalLog(this, "alone at sea, to our fleet at", pLoopPlot);
					getGroup()->pushMission(MISSION_MOVE_TO, pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
					return 1;
				}
			}
		}
	}
	if (pHome != NULL)
	{
		ww2CapitalLog(this, "alone at sea, to port at", pHome);
		getGroup()->pushMission(MISSION_MOVE_TO, pHome->getX_INLINE(), pHome->getY_INLINE());
		return 1;
	}
	return 0; // no port it can reach: the usual orders
}

static void ww2KidoButaiStart(CvPlayerAI& kPlayer)
{
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	if (kPlayer.AI_ww2KidoButaiState() != 0 || kPlayer.isHuman() || s_iJapan < 0 || kPlayer.getCivilizationType() != (CivilizationTypes)s_iJapan)
	{
		return;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (iTurn < 22)
	{
		return;
	}
	// build 27: the nearer of Singapore and Batavia (from the Saigon rally) that is still an enemy city
	CvPlot* pRally = ww2KidoButaiRally(kPlayer);
	// build 31: with the rally at Truk its first target is Midway
	CvPlot* pMidway = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
	CvPlot* pTarget = (ww2KidoButaiToTruk(kPlayer) && ww2IsEnemyCity(kPlayer, pMidway)) ? pMidway
		: ww2KidoButaiSouthTarget(kPlayer, (pRally != NULL) ? pRally : ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_PORT")), -1);
	CvCity* pTargetCity = (pTarget != NULL) ? pTarget->getPlotCity() : NULL;
	if (iTurn > ww2Define("WW2_AI_KIDO_BUTAI_START_LAST", 30) || pTargetCity == NULL || !atWar(pTargetCity->getTeam(), kPlayer.getTeam()))
	{
		kPlayer.AI_ww2SetKidoButaiState(2); // too late, or Singapore and Batavia already Japanese: the normal task forces only
		return;
	}
	// the ships
	std::vector<CvUnit*> apShips;
	int iCarriers = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo() || kPlayer.AI_ww2TaskForceIndex(pLoopUnit) >= 0)
		{
			continue;
		}
		int iClass = ww2ShipClass(pLoopUnit);
		if (iClass != WW2SHIP_NONE && iClass != WW2SHIP_TRANSPORT && ww2IsKidoButaiShip(pLoopUnit))
		{
			apShips.push_back(pLoopUnit);
			if (iClass == WW2SHIP_CARRIER)
			{
				iCarriers++;
			}
		}
	}
	if (iCarriers < 2)
	{
		kPlayer.AI_ww2SetKidoButaiState(2);
		CvString szLine;
		szLine.Format("Turn %d: Kido Butai task force not formed: %d of its carriers found\n", iTurn, iCarriers);
		gDLL->logMsg("WW2_TaskForce.log", szLine);
		return;
	}
	// the home port: WW2_AI_KIDO_BUTAI_PORT, else the own city nearest the carriers on a sea that reaches Batavia
	CvCity* pPort = NULL;
	CvPlot* pPortPlot = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_PORT"));
	if (pPortPlot != NULL && pPortPlot->getPlotCity() != NULL && pPortPlot->getOwnerINLINE() == kPlayer.getID()
		&& pPortPlot->getPlotCity()->waterArea() != NULL && ww2CityOnWater(pTargetCity, pPortPlot->getPlotCity()->waterArea()->getID()))
	{
		pPort = pPortPlot->getPlotCity();
	}
	if (pPort == NULL)
	{
		int iBest = MAX_INT;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			if (pLoopCity->waterArea() == NULL || !ww2CityOnWater(pTargetCity, pLoopCity->waterArea()->getID()))
			{
				continue;
			}
			int iDistance = plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), apShips[0]->getX_INLINE(), apShips[0]->getY_INLINE());
			if (iDistance < iBest)
			{
				iBest = iDistance;
				pPort = pLoopCity;
			}
		}
	}
	if (pPort == NULL)
	{
		kPlayer.AI_ww2SetKidoButaiState(2);
		return;
	}
	int iBombard, iLanding;
	if (!ww2PickApproach(kPlayer, pTarget, pPort->waterArea()->getID(), pPort->plot(), iBombard, iLanding))
	{
		kPlayer.AI_ww2SetKidoButaiState(2);
		return;
	}
	CvWW2TaskForce kNew;
	kNew.iID = kPlayer.AI_ww2NewTaskForceID();
	kNew.iFormTurn = iTurn;
	kNew.iStateTurn = iTurn;
	kNew.iFlags = WW2TF_FLAG_KIDO_BUTAI | WW2TF_FLAG_COMBINED;
	kNew.iTargetPlot = ww2PlotIndex(pTarget);
	kNew.iStagingPlot = ww2PlotIndex(pPort->plot());
	kNew.iBombardPlot = iBombard;
	kNew.iLandingPlot = iLanding;
	for (size_t i = 0; i < apShips.size(); i++)
	{
		kNew.aiMembers.push_back(apShips[i]->getID());
	}
	// every member leaves its old stack (the task force joins them again in port)
	for (size_t i = 0; i < kNew.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kNew.aiMembers[i]);
		if (pUnit != NULL && pUnit->getGroup()->getNumUnits() > 1)
		{
			pUnit->joinGroup(NULL);
		}
	}
	// build 27c: Yamato and the Home Waters ships join in Tokyo; those in Yamato's port sail to Tokyo in her stack
	{
		int iHomeRange = ww2Define("WW2_AI_KIDO_BUTAI_HOME_RANGE", 12);
		int iPortSea = ww2SeaArea(pPort->plot());
		CvUnit* pYamato = NULL;
		std::vector<CvUnit*> apHome;
		for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
		{
			if (pLoopUnit->getDomainType() != DOMAIN_SEA || pLoopUnit->isCargo() || kPlayer.AI_ww2TaskForceIndex(pLoopUnit) >= 0
				|| std::find(kNew.aiMembers.begin(), kNew.aiMembers.end(), pLoopUnit->getID()) != kNew.aiMembers.end()
				|| ww2ShipClass(pLoopUnit) == WW2SHIP_NONE || ww2ShipClass(pLoopUnit) == WW2SHIP_TRANSPORT
				|| !ww2IsKidoButaiHomeShip(pLoopUnit) || pLoopUnit->getDamage() * 2 > pLoopUnit->maxHitPoints()
				|| !ww2PlotOnSea(pLoopUnit->plot(), iPortSea)
				|| plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pPort->getX_INLINE(), pPort->getY_INLINE()) > iHomeRange)
			{
				continue;
			}
			apHome.push_back(pLoopUnit);
			if (ww2IsYamato(pLoopUnit))
			{
				pYamato = pLoopUnit;
			}
		}
		CvWString szNames;
		for (size_t i = 0; i < apHome.size(); i++)
		{
			kNew.aiMembers.push_back(apHome[i]->getID());
			if (apHome[i]->getGroup()->getNumUnits() > 1)
			{
				apHome[i]->joinGroup(NULL);
			}
			if (!szNames.empty())
			{
				szNames += L", ";
			}
			szNames += apHome[i]->getName();
		}
		if (pYamato != NULL)
		{
			kPlayer.AI_ww2YamatoEscortsOnWay().clear();
			for (size_t i = 0; i < apHome.size(); i++)
			{
				if (apHome[i] != pYamato && apHome[i]->atPlot(pYamato->plot()))
				{
					apHome[i]->joinGroup(pYamato->getGroup());
				}
			}
		}
		CvString szHome;
		szHome.Format("Home Waters ships join in %s: %S", ww2CityText(pPort->plot()).GetCString(), szNames.empty() ? L"none found" : szNames.GetCString());
		kPlayer.AI_ww2TaskForceLog(kNew, szHome);
	}
	WW2TaskForceCount kCount;
	ww2CountTaskForce(kPlayer, kNew, NULL, kCount);
	CvString szText;
	szText.Format("KIDO BUTAI task force for %s, home port %s: %s", ww2CityText(pTarget).GetCString(), ww2CityText(pPort->plot()).GetCString(), ww2CountText(kCount).GetCString());
	kPlayer.AI_ww2TaskForceLog(kNew, szText);
	// build 25b: the empty fast transports join now, the others once their opening troops are ashore
	int iExpected = ww2KidoButaiGather(kPlayer, kNew, pPort->waterArea()->getID());
	szText.Format("Kido Butai waits in port for %d fast transports", iExpected);
	kPlayer.AI_ww2TaskForceLog(kNew, szText);
	kPlayer.AI_ww2AddTaskForce(kNew);
	kPlayer.AI_ww2SetKidoButaiState(1);
	kPlayer.AI_ww2SetKidoButaiPhase(0); // build 27: Singapore and Batavia from the Saigon rally first
	kPlayer.AI_ww2SetKidoButaiSouthTurn(-1);
}

// build 27c: Yamato left a task force to repair this turn (she is alone in her stack at sea, in no task force): up
// to WW2_AI_YAMATO_ESCORTS of its escort ships on her tile leave with her, destroyers, cruisers and light carriers
// before battleships, so she never sails to port alone. Fleet carriers stay with the task force.
static void ww2YamatoLeavesWithEscorts(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, CvUnit* pYamato)
{
	if (pYamato == NULL || pYamato->plot()->isCity())
	{
		return; // in port she waits for escorts there (ww2YamatoEscorts)
	}
	std::vector<std::pair<int, int> > aEscorts; // (battleship last, unit id)
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit != NULL && pUnit->atPlot(pYamato->plot()) && ww2IsYamatoEscortClass(pUnit))
		{
			aEscorts.push_back(std::make_pair((ww2ShipClass(pUnit) == WW2SHIP_BATTLESHIP) ? 1 : 0, pUnit->getID()));
		}
	}
	std::sort(aEscorts.begin(), aEscorts.end());
	int iWanted = ww2Define("WW2_AI_YAMATO_ESCORTS", 3);
	CvWString szNames;
	for (size_t i = 0; i < aEscorts.size() && (int)i < iWanted; i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(aEscorts[i].second);
		kTF.aiMembers.erase(std::find(kTF.aiMembers.begin(), kTF.aiMembers.end(), pUnit->getID()));
		pUnit->joinGroup(pYamato->getGroup());
		if (!szNames.empty())
		{
			szNames += L", ";
		}
		szNames += pUnit->getName();
	}
	CvString szText;
	szText.Format("YAMATO leaves to repair with %S", szNames.empty() ? L"no escort on her tile" : szNames.GetCString());
	kPlayer.AI_ww2TaskForceLog(kTF, szText);
}

// build 32: a Naval Air Station that shares a stack with ships leaves it, so that they can move again (saves from before
// CvUnit::canJoinGroup kept them apart). One pass over the units a turn.
static void ww2ReleaseAirStations(CvPlayerAI& kPlayer)
{
	int iLoop;
	for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->baseMoves() <= 0 && pLoopUnit->getGroup()->getNumUnits() > 1)
		{
			CvString szLine;
			szLine.Format("Turn %d %S: %S (cannot move) leaves a stack of %d at %s\n", GC.getGameINLINE().getGameTurn(),
				kPlayer.getCivilizationShortDescription(), pLoopUnit->getName().GetCString(), pLoopUnit->getGroup()->getNumUnits(),
				ww2CityText(pLoopUnit->plot()).GetCString());
			gDLL->logMsg("WW2_TaskForce.log", szLine);
			pLoopUnit->joinGroup(NULL);
		}
	}
}

// build 32: why a task force that has sailed still stands in port (log only)
static CvString ww2WhyInPort(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF, CvUnit* pFlag)
{
	CvString szText;
	CLLNode<IDInfo>* pNode = pFlag->getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pFlag->getGroup()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && (pLoopUnit->baseMoves() <= 0 || pLoopUnit->getImmobileTimer() > 0))
		{
			szText.Format("%S cannot move and holds the stack of %d", pLoopUnit->getName().GetCString(), pFlag->getGroup()->getNumUnits());
			return szText;
		}
	}
	CvPlot* pBombard = ww2Plot(kTF.iBombardPlot);
	if (pBombard == NULL)
	{
		return "no tile to attack from";
	}
	szText.Format("tile to attack from %s, %s enemy seen there, %s sea route, stack of %d", ww2CityText(pBombard).GetCString(),
		ww2HasEnemyUnit(pBombard, kPlayer.getID()) ? "an" : "no", pFlag->generatePath(pBombard, 0, false) ? "there is a" : "NO",
		pFlag->getGroup()->getNumUnits());
	return szText;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// WWII in the Pacific+ (Tigranes, build 35; Tigran, 27 Dec 2026: "Spur first Task Force into action as Midway protection
// force not landing force. Sail towards enemy with every ship in task force but transports will now try to reinforce Midway
// while carriers and surface ships attack"). In the five games of 27 Dec the first US task force never left port: in four it
// formed at Wake with no transport left, in the fifth it lay loaded in Pearl Harbor for 15 turns, and Japan took Midway in 4.
// The computer US's first task force now gathers in Pearl Harbor (WW2_AI_US_HUB) with every free warship up to the usual
// numbers and WW2_AI_US_GUARD_TRANSPORTS transports. It waits for nothing else: it sails when the Magic event has come, when
// an enemy fleet is seen near Midway, or on turn WW2_AI_US_GUARD_SAIL_TURN. (The Kido Butai leaves Truk on turn 32 and reached
// Midway on turn 34 in all five games.) Close to Midway, or with the enemy in sight, the transports leave the stack, run into
// Midway, put their troops ashore and go back to other work. Carriers, battleships, cruisers and destroyers stay one stack:
// next to the biggest enemy fleet seen within WW2_AI_US_GUARD_RANGE tiles of Midway the planes strike first, then the ships
// attack; with none in sight they wait on the water on Pearl Harbor's side of the island. Troops and fighters on Midway stay
// there meanwhile. It is over after turn WW2_AI_US_GUARD_UNTIL (the quest's deadline) with no enemy fleet left there, at half
// strength, or when Midway falls (with 2 troops still in the stack it tries to land them). Then it is a normal task force and
// forms for Guadalcanal. Once a game; 0 for the sail turn switches it off.
// Cost: a look at the tiles within WW2_AI_US_GUARD_RANGE (10) of Midway once per turn, per carrier plane and per order of the
// one stack, and up to 8 path searches when it closes in. Too little to notice.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
static const int WW2_GUARD_TURN_KEY = -101; // no tile: the turn it sailed or gave up, kept (and saved) with the Magic turn

static int ww2SeenEnemyWarships(const CvPlot* pPlot, TeamTypes eTeam, int& iHealth); // below
static CvString ww2WhyInPort(const CvPlayerAI& kPlayer, const CvWW2TaskForce& kTF, CvUnit* pFlag); // below
static int ww2UnloadLandCargo(CvUnit* pShip); // below
static bool ww2GroupHasTaskForceWarship(const CvUnit* pUnit); // below

// Midway while this nation holds it, else NULL
static CvCity* ww2GuardCity(const CvPlayerAI& kPlayer)
{
	CvPlot* pPlot = ww2Plot(ww2DefinePlot("WW2_AI_KIDO_BUTAI_MIDWAY"));
	CvCity* pCity = (pPlot != NULL) ? pPlot->getPlotCity() : NULL;
	return (pCity != NULL && pCity->getOwnerINLINE() == kPlayer.getID()) ? pCity : NULL;
}

// true for Midway while the guard is on: its troops and fighters stay
static bool ww2GuardKeeps(const CvPlayerAI& kPlayer, const CvPlot* pPlot)
{
	if (pPlot == NULL || !pPlot->isCity() || !kPlayer.AI_isWW2America() || kPlayer.isHuman() || GC.getDefineINT("WW2_AI_US_GUARD_SAIL_TURN") <= 0
		|| GC.getGameINLINE().getGameTurn() > ww2Define("WW2_AI_US_GUARD_UNTIL", 40))
	{
		return false;
	}
	CvCity* pMidway = ww2GuardCity(kPlayer);
	return pMidway != NULL && pMidway->plot() == pPlot;
}

// the biggest enemy fleet seen at sea near Midway, for ships at pFrom (a nearer one counts more); NULL if there is none
static CvPlot* ww2GuardEnemy(const CvPlayerAI& kPlayer, const CvPlot* pFrom)
{
	CvCity* pMidway = ww2GuardCity(kPlayer);
	if (pMidway == NULL || pFrom == NULL)
	{
		return NULL;
	}
	int iRange = ww2Define("WW2_AI_US_GUARD_RANGE", 10);
	int iSea = ww2SeaArea(pFrom);
	CvPlot* pBest = NULL;
	int iBestValue = 0;
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pMidway->getX_INLINE(), pMidway->getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isWater() || pLoopPlot->getNumUnits() == 0 || !pLoopPlot->isVisible(kPlayer.getTeam(), false)
				|| !ww2PlotOnSea(pLoopPlot, iSea))
			{
				continue;
			}
			int iHealth = 0;
			if (ww2SeenEnemyWarships(pLoopPlot, kPlayer.getTeam(), iHealth) <= 0)
			{
				continue;
			}
			int iValue = iHealth * 100 / (10 + plotDistance(pFrom->getX_INLINE(), pFrom->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()));
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBest = pLoopPlot;
			}
		}
	}
	return pBest;
}

// where the fleet waits: a free water tile 2 tiles from Midway (else 1 or 3), the one nearest to its port
static int ww2GuardStation(const CvPlayerAI& kPlayer, const CvCity* pMidway, const CvPlot* pStaging)
{
	int iSea = ww2SeaArea(pStaging);
	int iBest = -1;
	int iBestValue = MAX_INT;
	for (int iDX = -3; iDX <= 3; iDX++)
	{
		for (int iDY = -3; iDY <= 3; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pMidway->getX_INLINE(), pMidway->getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !pLoopPlot->isWater() || pLoopPlot->isImpassable() || pLoopPlot->getArea() != iSea || ww2HasEnemyUnit(pLoopPlot, kPlayer.getID()))
			{
				continue;
			}
			int iValue = plotDistance(pStaging->getX_INLINE(), pStaging->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
			if (stepDistance(pMidway->getX_INLINE(), pMidway->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()) != 2)
			{
				iValue += 100;
			}
			if (iValue < iBestValue)
			{
				iBestValue = iValue;
				iBest = ww2PlotIndex(pLoopPlot);
			}
		}
	}
	return iBest;
}

// one plane strikes the enemy fleet, if it is in range and fit to fly
static bool ww2GuardStrike(CvUnit* pPlane, CvPlot* pEnemy)
{
	if (pEnemy == NULL || !pPlane->canMove() || pPlane->getDamage() * 2 >= pPlane->maxHitPoints() || !pPlane->canMoveInto(pEnemy, true))
	{
		return false;
	}
	pPlane->getGroup()->pushMission(MISSION_MOVE_TO, pEnemy->getX_INLINE(), pEnemy->getY_INLINE());
	return true;
}

// the task force itself, formed once a game before any other US one
static void ww2StartMidwayGuard(CvPlayerAI& kPlayer)
{
	if (!kPlayer.AI_isWW2America() || kPlayer.isHuman() || GC.getDefineINT("WW2_AI_US_GUARD_SAIL_TURN") <= 0 || kPlayer.AI_ww2NumTaskForces() > 0
		|| GC.getGameINLINE().getGameTurn() > ww2Define("WW2_AI_US_GUARD_UNTIL", 40) - 5 || kPlayer.AI_ww2MetStrength(WW2_GUARD_TURN_KEY) > 0)
	{
		return;
	}
	CvCity* pMidway = ww2GuardCity(kPlayer);
	CvCity* pHub = kPlayer.AI_ww2USHub();
	if (pMidway == NULL || pHub == NULL || pHub->waterArea() == NULL || !ww2CityOnWater(pMidway, pHub->waterArea()->getID()))
	{
		return;
	}
	kPlayer.AI_ww2AddMidwayGuard(ww2PlotIndex(pMidway->plot()), ww2PlotIndex(pHub->plot()));
}

void CvPlayerAI::AI_ww2AddMidwayGuard(int iMidwayPlot, int iHubPlot)
{
	CvWW2TaskForce kNew;
	kNew.iID = ++m_iWW2NextTaskForceID;
	kNew.iFormTurn = GC.getGameINLINE().getGameTurn();
	kNew.iStateTurn = kNew.iFormTurn;
	kNew.iTargetPlot = iMidwayPlot;
	kNew.iStagingPlot = iHubPlot;
	kNew.iFlags = WW2TF_FLAG_GUARD;
	m_aWW2TaskForces.push_back(kNew);
	CvWW2TaskForce& kTF = m_aWW2TaskForces.back();
	ww2Recruit(*this, kTF);
	if (kTF.aiMembers.empty())
	{
		m_aWW2TaskForces.pop_back(); // no free ship: it tries again next turn
		m_iWW2NextTaskForceID--;
		return;
	}
	AI_ww2TaskForceLog(kTF, "new task force to protect MIDWAY, gathers in PEARL HARBOR");
	ww2LoadTroops(*this, kTF);
}

// its state once a turn. False: the guard is over, the task force goes on as a normal one (this turn already).
static bool ww2DoMidwayGuard(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iUntil = ww2Define("WW2_AI_US_GUARD_UNTIL", 40);
	CvCity* pMidway = ww2GuardCity(kPlayer);
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	CvUnit* pFlag = ww2Flagship(kPlayer, kTF);
	CvString szText;

	if (kTF.iState == WW2TF_FORMING)
	{
		if (pMidway == NULL || pStaging == NULL || iTurn > iUntil)
		{
			kTF.iFlags &= ~(WW2TF_FLAG_GUARD | WW2TF_FLAG_GUARD_OUT);
			kPlayer.AI_ww2SetMetStrength(WW2_GUARD_TURN_KEY, iTurn);
			ww2SetState(kPlayer, kTF, WW2TF_FORMING, (pMidway == NULL) ? "MIDWAY fell before it sailed: a normal task force now" : "never ready to protect MIDWAY: a normal task force now");
			return false;
		}
		kTF.iTargetPlot = ww2PlotIndex(pMidway->plot());
		ww2Recruit(kPlayer, kTF);
		ww2LoadTroops(kPlayer, kTF);
		ww2BringFighters(kPlayer, kTF);
		ww2LoadFighters(kPlayer, kTF);

		CvPlot* pEnemy = ww2GuardEnemy(kPlayer, pStaging);
		bool bMagic = (kPlayer.AI_ww2MetStrength(WW2_MAGIC_TURN_KEY) > 0);
		if (pEnemy == NULL && !bMagic && iTurn < GC.getDefineINT("WW2_AI_US_GUARD_SAIL_TURN"))
		{
			if ((iTurn - kTF.iFormTurn) % 5 == 4)
			{
				WW2TaskForceCount kAll;
				ww2CountTaskForce(kPlayer, kTF, NULL, kAll);
				szText.Format("gathers in %s to protect MIDWAY: %s", ww2CityText(pStaging).GetCString(), ww2CountText(kAll).GetCString());
				kPlayer.AI_ww2TaskForceLog(kTF, szText);
			}
			return true;
		}
		// the ships in port that are fit to fight, and the transports with troops; the strongest warship leads
		std::vector<CvUnit*> apSail;
		std::vector<int> aiSubs;
		int iWarships = 0;
		pFlag = NULL;
		for (size_t i = 0; i < kTF.aiMembers.size(); i++)
		{
			CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
			if (pUnit == NULL)
			{
				continue;
			}
			int iClass = ww2ShipClass(pUnit);
			if (iClass == WW2SHIP_SUB)
			{
				aiSubs.push_back(pUnit->getID()); // submarines sail ahead from wherever they are
				continue;
			}
			if (!pUnit->atPlot(pStaging) || pUnit->getDamage() * 2 > pUnit->maxHitPoints() || (iClass == WW2SHIP_TRANSPORT && !pUnit->hasCargo()))
			{
				continue;
			}
			apSail.push_back(pUnit);
			if (ww2IsWarship(iClass))
			{
				iWarships++;
				if (pFlag == NULL || pUnit->baseCombatStr() > pFlag->baseCombatStr())
				{
					pFlag = pUnit;
				}
			}
		}
		int iStation = ww2GuardStation(kPlayer, pMidway, pStaging);
		if (pFlag == NULL || iStation < 0 || iWarships < ww2Define("WW2_AI_TF_MIN_WARSHIPS", 4))
		{
			szText.Format("must sail to protect MIDWAY, but only %d warships are fit in %s", iWarships, ww2CityText(pStaging).GetCString());
			kPlayer.AI_ww2TaskForceLog(kTF, szText);
			return true;
		}
		if (pFlag->getGroup()->getNumUnits() > 1)
		{
			pFlag->joinGroup(NULL); // a clean stack: nobody unfit or empty comes along
		}
		// First the stack, then the new list of members. The list used to be emptied first: a task force ship may only join
		// ships of the same task force (CvUnit::canJoinGroup), so after the first one all others were refused. In the five games of
		// 27 Dec (evening) one battleship sailed to Midway alone, and a released transport led the rest to Samoa and back.
		for (size_t i = 0; i < apSail.size(); i++)
		{
			if (apSail[i] != pFlag)
			{
				apSail[i]->joinGroup(pFlag->getGroup());
			}
		}
		kTF.aiMembers.swap(aiSubs);
		for (size_t i = 0; i < apSail.size(); i++)
		{
			kTF.aiMembers.push_back(apSail[i]->getID());
		}
		kTF.iFlagID = pFlag->getID();
		kTF.iBombardPlot = iStation;
		kTF.iLaunchTurn = iTurn;
		kTF.iLaunchWarships = iWarships;
		kPlayer.AI_ww2SetMetStrength(WW2_GUARD_TURN_KEY, iTurn);
		WW2TaskForceCount kSail;
		ww2CountTaskForce(kPlayer, kTF, NULL, kSail);
		szText.Format("SAILS to protect MIDWAY after %d turns (%s), %d of %d ships in one stack: %s", iTurn - kTF.iFormTurn,
			(pEnemy != NULL) ? "enemy fleet seen there" : (bMagic ? "Magic" : "its turn has come"), pFlag->getGroup()->getNumUnits(),
			(int)apSail.size(), ww2CountText(kSail).GetCString());
		ww2SetState(kPlayer, kTF, WW2TF_SAILING, szText);
		return true;
	}

	// at sea
	WW2TaskForceCount kAll;
	ww2CountTaskForce(kPlayer, kTF, NULL, kAll);
	CvPlot* pEnemy = (pFlag != NULL) ? ww2GuardEnemy(kPlayer, pFlag->plot()) : NULL;
	const char* szOver = NULL;
	if (pFlag == NULL || kAll.warships() == 0)
	{
		szOver = "no warship left to protect MIDWAY, back to port";
	}
	else if (pMidway == NULL)
	{
		// the troops still in the stack try to take it back, by the rules of a normal landing
		WW2TaskForceCount kStack;
		ww2CountTaskForce(kPlayer, kTF, pFlag->getGroup(), kStack);
		CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
		int iBombard, iLanding;
		if (kStack.iTroops >= 2 && kAll.warships() * 2 >= kTF.iLaunchWarships && pTarget != NULL && pTarget->getPlotCity() != NULL
			&& atWar(pTarget->getTeam(), kPlayer.getTeam()) && ww2PickApproach(kPlayer, pTarget, ww2SeaArea(pFlag->plot()), pFlag->plot(), iBombard, iLanding))
		{
			kTF.iFlags &= ~(WW2TF_FLAG_GUARD | WW2TF_FLAG_GUARD_OUT);
			kTF.iFlags |= WW2TF_FLAG_GUARD_HOME;
			kTF.iBombardPlot = iBombard;
			kTF.iLandingPlot = iLanding;
			kTF.iSoftenTurns = 0;
			kTF.iIdleTurns = 0;
			kTF.iLaunchTurn = iTurn;
			ww2SetState(kPlayer, kTF, WW2TF_SAILING, "MIDWAY has fallen: it tries to take it back");
			return false;
		}
		szOver = "MIDWAY has fallen, back to port";
	}
	else if (kAll.warships() * 2 < kTF.iLaunchWarships)
	{
		szOver = "half of its warships are gone, back to port";
	}
	else if (iTurn > iUntil && (pEnemy == NULL || iTurn > iUntil + 5))
	{
		szOver = "the battle for MIDWAY is over, back to port";
	}
	else if (pStaging == NULL || !pFlag->atPlot(pStaging))
	{
		kTF.iFlags |= WW2TF_FLAG_GUARD_OUT; // it did leave port: a later stop there is no reason to end the guard, it sails again
	}
	else if (!(kTF.iFlags & WW2TF_FLAG_GUARD_OUT) && iTurn - kTF.iStateTurn >= 2)
	{
		szText.Format("still in port %d turns after sailing: %s", iTurn - kTF.iStateTurn, ww2WhyInPort(kPlayer, kTF, pFlag).GetCString());
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
		if (iTurn - kTF.iStateTurn >= 4)
		{
			szOver = "never left port, forms again";
		}
	}
	if (szOver != NULL)
	{
		kTF.iFlags &= ~(WW2TF_FLAG_GUARD | WW2TF_FLAG_GUARD_OUT);
		kTF.iFlags |= WW2TF_FLAG_GUARD_HOME;
		ww2SetState(kPlayer, kTF, WW2TF_RETURNING, szOver);
		return false;
	}

	// another warship leads when a transport does (after a load, or when the flagship was lost)
	if (!ww2IsWarship(ww2ShipClass(pFlag)))
	{
		for (size_t i = 0; i < kTF.aiMembers.size(); i++)
		{
			CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
			if (pUnit != NULL && ww2IsWarship(ww2ShipClass(pUnit)))
			{
				pFlag = pUnit;
				kTF.iFlagID = pUnit->getID();
				break;
			}
		}
	}
	// the transports leave the stack once Midway is one turn away, or the enemy fleet is in sight. Here, before anything
	// moves, so that no ship loses its turn by it.
	std::vector<CvUnit*> apTransports;
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit != NULL && ww2ShipClass(pUnit) == WW2SHIP_TRANSPORT && pUnit->getGroup() == pFlag->getGroup()
			&& (pEnemy != NULL || plotDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pMidway->getX_INLINE(), pMidway->getY_INLINE()) <= pUnit->baseMoves()))
		{
			apTransports.push_back(pUnit);
		}
	}
	for (size_t i = 0; i < apTransports.size(); i++)
	{
		apTransports[i]->joinGroup(NULL);
	}
	if (!apTransports.empty())
	{
		szText.Format("%d transports leave the fleet for MIDWAY", (int)apTransports.size());
		kPlayer.AI_ww2TaskForceLog(kTF, szText);
	}
	CvString szEnemy("no enemy fleet in sight");
	if (pEnemy != NULL)
	{
		int iHealth = 0;
		int iTheirs = ww2SeenEnemyWarships(pEnemy, kPlayer.getTeam(), iHealth);
		szEnemy.Format("%d enemy warships (health %d) at %d,%d, %d tiles away", iTheirs, iHealth, pEnemy->getX_INLINE(), pEnemy->getY_INLINE(),
			plotDistance(pFlag->getX_INLINE(), pFlag->getY_INLINE(), pEnemy->getX_INLINE(), pEnemy->getY_INLINE()));
	}
	szText.Format("protects MIDWAY, at %d,%d with a stack of %d: %s; in all %s", pFlag->getX_INLINE(), pFlag->getY_INLINE(),
		pFlag->getGroup()->getNumUnits(), szEnemy.GetCString(), ww2CountText(kAll).GetCString());
	kPlayer.AI_ww2TaskForceLog(kTF, szText);
	return true;
}

// orders at sea; returns as AI_ww2TaskForceShipMove. Every branch pushes a mission or lets the ship go, so it cannot loop.
static int ww2GuardShipMove(CvUnit* pUnit, CvWW2TaskForce& kTF)
{
	CvPlayerAI& kOwner = GET_PLAYER(pUnit->getOwnerINLINE());
	CvCity* pMidway = ww2GuardCity(kOwner);
	int iClass = ww2ShipClass(pUnit);

	// a transport on its own: into Midway, troops ashore, then it is free for other work
	if (iClass == WW2SHIP_TRANSPORT && !ww2GroupHasTaskForceWarship(pUnit))
	{
		if (pMidway != NULL && pUnit->atPlot(pMidway->plot()))
		{
			CvString szText;
			int iTroops = ww2UnloadLandCargo(pUnit);
			szText.Format("%S reached MIDWAY: %d troops ashore", pUnit->getName().GetCString(), iTroops);
			kOwner.AI_ww2TaskForceLog(kTF, szText);
			std::vector<int>::iterator it = std::find(kTF.aiMembers.begin(), kTF.aiMembers.end(), pUnit->getID());
			if (it != kTF.aiMembers.end())
			{
				kTF.aiMembers.erase(it);
			}
		}
		else if (pMidway != NULL && pUnit->generatePath(pMidway->plot(), 0, true))
		{
			pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pMidway->getX_INLINE(), pMidway->getY_INLINE());
			return 1;
		}
		pUnit->getGroup()->pushMission(MISSION_SKIP);
		return 1;
	}

	// a ship cut off from the stack: it rejoins in the same tile, else it sails after the flagship. With no way there it leaves
	// the task force, and always alone: a transport that was let go here while it led a stack took all the warships with it.
	CvUnit* pFlag = (kTF.iFlagID >= 0) ? kOwner.getUnit(kTF.iFlagID) : NULL;
	if (pFlag != NULL && pFlag->getGroup() != pUnit->getGroup())
	{
		if (pFlag->atPlot(pUnit->plot()))
		{
			CvSelectionGroup* pOldGroup = pUnit->getGroup();
			pUnit->joinGroup(pFlag->getGroup());
			if (pUnit->getGroup() != pOldGroup)
			{
				return 2;
			}
			pUnit->getGroup()->pushMission(MISSION_SKIP); // refused: it stays beside the flagship and tries again next turn
			return 1;
		}
		if (pUnit->generatePath(pFlag->plot(), 0, true))
		{
			pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pFlag->getX_INLINE(), pFlag->getY_INLINE());
			return 1;
		}
		std::vector<int>::iterator it = std::find(kTF.aiMembers.begin(), kTF.aiMembers.end(), pUnit->getID());
		if (it != kTF.aiMembers.end())
		{
			kTF.aiMembers.erase(it);
		}
		CvString szText;
		szText.Format("%S is cut off at %d,%d and leaves", pUnit->getName().GetCString(), pUnit->getX_INLINE(), pUnit->getY_INLINE());
		kOwner.AI_ww2TaskForceLog(kTF, szText);
		if (pUnit->getGroup()->getNumUnits() > 1)
		{
			pUnit->joinGroup(NULL);
			return 2;
		}
		return 0;
	}

	CvPlot* pEnemy = ww2GuardEnemy(kOwner, pUnit->plot());
	if (pEnemy == NULL)
	{
		CvPlot* pStation = ww2Plot(kTF.iBombardPlot);
		if (pStation != NULL && !pUnit->atPlot(pStation) && pUnit->generatePath(pStation, 0, true))
		{
			pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pStation->getX_INLINE(), pStation->getY_INLINE());
			return 1;
		}
		pUnit->getGroup()->pushMission(MISSION_SKIP);
		return 1;
	}

	if (stepDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pEnemy->getX_INLINE(), pEnemy->getY_INLINE()) > 1)
	{
		// sail next to them, by the shortest way
		CvPlot* pBestTile = NULL;
		int iBestTurns = MAX_INT;
		int iBestDistance = MAX_INT;
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot* pTile = plotDirection(pEnemy->getX_INLINE(), pEnemy->getY_INLINE(), (DirectionTypes)iI);
			int iPathTurns;
			if (pTile == NULL || !pTile->isWater() || ww2HasEnemyUnit(pTile, kOwner.getID()) || !pUnit->generatePath(pTile, 0, true, &iPathTurns))
			{
				continue;
			}
			int iDistance = plotDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pTile->getX_INLINE(), pTile->getY_INLINE());
			if (iPathTurns < iBestTurns || (iPathTurns == iBestTurns && iDistance < iBestDistance))
			{
				iBestTurns = iPathTurns;
				iBestDistance = iDistance;
				pBestTile = pTile;
			}
		}
		if (pBestTile != NULL && pUnit->generatePath(pBestTile, 0, true))
		{
			pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pBestTile->getX_INLINE(), pBestTile->getY_INLINE());
			return 1;
		}
	}

	// the planes first: those of the stack's carriers that have not flown this turn and do not patrol
	int iFlown = 0;
	std::vector<CvUnit*> apPlanes;
	CLLNode<IDInfo>* pNode = pUnit->getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pGroupUnit = ::getUnit(pNode->m_data);
		pNode = pUnit->getGroup()->nextUnitNode(pNode);
		if (pGroupUnit != NULL && pGroupUnit->hasCargo() && ww2ShipClass(pGroupUnit) == WW2SHIP_CARRIER)
		{
			std::vector<CvUnit*> aCargo;
			pGroupUnit->getCargoUnits(aCargo);
			apPlanes.insert(apPlanes.end(), aCargo.begin(), aCargo.end());
		}
	}
	for (size_t i = 0; i < apPlanes.size(); i++)
	{
		if (apPlanes[i]->getDomainType() == DOMAIN_AIR && apPlanes[i]->getGroup()->getActivityType() != ACTIVITY_INTERCEPT && ww2GuardStrike(apPlanes[i], pEnemy))
		{
			iFlown++;
		}
	}

	// then the ships, one after another, while the odds are fair
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (kTF.iAttackTurn != iTurn)
	{
		kTF.iAttackTurn = iTurn;
		kTF.iAttacks = 0;
	}
	int iOdds = -1;
	if (kTF.iAttacks < ww2Define("WW2_AI_US_GUARD_ATTACKS", 4) && pEnemy->isVisibleEnemyUnit(pUnit)
		&& stepDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pEnemy->getX_INLINE(), pEnemy->getY_INLINE()) == 1)
	{
		iOdds = pUnit->getGroup()->AI_attackOdds(pEnemy, true);
	}
	bool bAttack = (iOdds >= ww2Define("WW2_AI_US_GUARD_ODDS", 45));
	if (iFlown > 0 || iOdds >= 0)
	{
		CvString szText;
		szText.Format("at the enemy fleet at %d,%d: %d planes fly, ship attack %d at %d pc odds%s", pEnemy->getX_INLINE(), pEnemy->getY_INLINE(), iFlown,
			kTF.iAttacks + 1, iOdds, bAttack ? "" : " (none)");
		kOwner.AI_ww2TaskForceLog(kTF, szText);
	}
	if (bAttack)
	{
		kTF.iAttacks++;
		pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pEnemy->getX_INLINE(), pEnemy->getY_INLINE(), MOVE_DIRECT_ATTACK);
		return 1;
	}
	pUnit->getGroup()->pushMission(MISSION_SKIP);
	return 1;
}

void CvPlayerAI::AI_ww2DoTaskForces()
{
	PROFILE_FUNC();

	if (!isHuman())
	{
		ww2ReleaseAirStations(*this); // build 32
	}
	ww2RememberMagic(*this); // build 31
	ww2KidoButaiStart(*this); // build 25: AI Japan's Kido Butai task force forms before the others start (turn 32)
	ww2YamatoEscorts(*this); // build 27b: Yamato keeps her escorts and sails only with them (CvUnitAI::AI_ww2YamatoHold)
	if (AI_ww2KidoButaiState() == 1)
	{
		bool bFound = false;
		for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
		{
			if (m_aWW2TaskForces[i].iFlags & WW2TF_FLAG_KIDO_BUTAI)
			{
				bFound = true;
			}
		}
		if (!bFound)
		{
			AI_ww2SetKidoButaiState(2); // it was disbanded
		}
	}
	bool bUses = AI_ww2UsesTaskForces();
	if (!bUses && !isHuman() && isAlive() && AI_isWW2America())
	{
		// build 26: the AI US's task force check line every turn (log only)
		CvString szLine;
		szLine.Format("Turn %d (%s) %S: US task force check: not started yet (start turn %d)\n",
			GC.getGameINLINE().getGameTurn(), GC.getGameINLINE().ww2DateText(GC.getGameINLINE().getGameTurn()).GetCString(),
			getCivilizationShortDescription(), ww2TaskForceStartTurn(getCivilizationType()));
		gDLL->logMsg("WW2_TaskForce.log", szLine);
	}
	if (!bUses)
	{

		// before its start turn a nation keeps only the Kido Butai task force, also once it is a normal one (none for a human player)
		for (int i = (int)m_aWW2TaskForces.size() - 1; i >= 0; i--)
		{
			if (isHuman() || !(m_aWW2TaskForces[i].iFlags & (WW2TF_FLAG_KIDO_BUTAI | WW2TF_FLAG_COMBINED)))
			{
				m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + i);
			}
		}
		if (m_aWW2TaskForces.empty())
		{
			return;
		}
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	bool bOnlyShipsLeft = ww2OnlyShipsLeft(*this);

	for (int iIndex = 0; iIndex < (int)m_aWW2TaskForces.size(); iIndex++)
	{
		CvWW2TaskForce& kTF = m_aWW2TaskForces[iIndex];

		// members: the dead are gone, badly damaged ships at sea leave to repair (they join again later)
		std::vector<int> aiKeep;
		CvUnit* pYamatoOut = NULL; // build 27c
		for (size_t i = 0; i < kTF.aiMembers.size(); i++)
		{
			CvUnit* pUnit = getUnit(kTF.aiMembers[i]);
			if (pUnit == NULL)
			{
				CvString szText;
				szText.Format("ship %d lost", kTF.aiMembers[i]);
				AI_ww2TaskForceLog(kTF, szText);
				continue;
			}
			if (pUnit->baseMoves() <= 0)
			{
				// build 32: a Naval Air Station on the roster of an older save
				CvString szText;
				szText.Format("%S leaves: it cannot move", pUnit->getName().GetCString());
				AI_ww2TaskForceLog(kTF, szText);
				if (kTF.iFlagID == pUnit->getID())
				{
					kTF.iFlagID = -1;
				}
				if (kTF.iLaunchWarships > 0)
				{
					kTF.iLaunchWarships--; // it was counted as a warship when they sailed
				}
				continue;
			}
			if (kTF.iState != WW2TF_FORMING && pUnit->getDamage() * 2 > pUnit->maxHitPoints())
			{
				CvString szText;
				szText.Format("%S (%s) leaves to repair", pUnit->getName().GetCString(), s_aszWW2ShipClass[ww2ShipClass(pUnit)]);
				AI_ww2TaskForceLog(kTF, szText);
				if (pUnit->getGroup()->getNumUnits() > 1)
				{
					pUnit->joinGroup(NULL);
				}
				if (ww2IsYamato(pUnit))
				{
					pYamatoOut = pUnit;
				}
				continue;
			}
			aiKeep.push_back(kTF.aiMembers[i]);
		}
		kTF.aiMembers.swap(aiKeep);
		ww2YamatoLeavesWithEscorts(*this, kTF, pYamatoOut); // build 27c

		CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
		CvCity* pTargetCity = (pTarget != NULL) ? pTarget->getPlotCity() : NULL;
		bool bTargetValid = (pTargetCity != NULL && atWar(pTargetCity->getTeam(), getTeam()));
		CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
		CvUnit* pFlag = ww2Flagship(*this, kTF);

		if (kTF.aiMembers.empty())
		{
			AI_ww2TaskForceLog(kTF, "no ships left, disbanded");
			m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
			iIndex--;
			continue;
		}

		// the staging port fell: the nearest own port in the stack's sea instead
		if (pStaging == NULL || pStaging->getPlotCity() == NULL || pStaging->getOwnerINLINE() != getID())
		{
			int iPort = (pFlag != NULL) ? ww2NearestPort(*this, pFlag->plot()) : -1;
			if (iPort < 0)
			{
				AI_ww2TaskForceLog(kTF, "no port left in its sea, disbanded");
				m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
				iIndex--;
				continue;
			}
			kTF.iStagingPlot = iPort;
			pStaging = ww2Plot(iPort);
			if (kTF.iState == WW2TF_FORMING)
			{
				kTF.iTargetPlot = -1;
				bTargetValid = false;
			}
		}

		// build 31: with only Japan's big ships left to deal with, the US keeps one task force; another one in port ends and its
		// warships join the hunting fleet (CvUnitAI::AI_ww2HuntBigShips)
		if (bOnlyShipsLeft && kTF.iState == WW2TF_FORMING && m_aWW2TaskForces.size() > 1)
		{
			AI_ww2TaskForceLog(kTF, "only Japan's big ships are left: disbanded, its warships go hunting");
			m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
			iIndex--;
			continue;
		}

		// build 35: the first US task force guards Midway. Once that is over the rules below take it as any other one.
		if (kTF.iFlags & WW2TF_FLAG_GUARD)
		{
			if (ww2DoMidwayGuard(*this, kTF))
			{
				continue;
			}
			pTarget = ww2Plot(kTF.iTargetPlot);
			pTargetCity = (pTarget != NULL) ? pTarget->getPlotCity() : NULL;
			bTargetValid = (pTargetCity != NULL && atWar(pTargetCity->getTeam(), getTeam()));
			pFlag = ww2Flagship(*this, kTF);
		}

		WW2TaskForceCount kAll;
		ww2CountTaskForce(*this, kTF, NULL, kAll);

		if (kTF.iState != WW2TF_FORMING && kTF.iState != WW2TF_RETURNING)
		{
			int iTurnsOut = iTurn - kTF.iLaunchTurn;
			if (kAll.warships() * 2 < kTF.iLaunchWarships)
			{
				ww2SetState(*this, kTF, WW2TF_RETURNING, "half of its warships are gone, back to port");
			}
			else if (iTurnsOut > ww2Define("WW2_AI_TF_GOAL_TURNS", 20))
			{
				ww2SetState(*this, kTF, WW2TF_RETURNING, "turn limit reached, back to port");
			}
			else if (pFlag == NULL)
			{
				ww2SetState(*this, kTF, WW2TF_RETURNING, "the stack broke up, back to port");
			}
		}

		// build 37 patches: Midway first (ww2MidwayFirstOn). A forming force with another target, or one sailing or bombarding elsewhere,
		// looks every second turn whether it can go for Midway instead, and changes its goal if so. Not during a landing, not the Kido
		// Butai or the Midway guard, not a force that already changed its target because defenses held. One try per look, no loop.
		if (((iTurn + iIndex) % 2) == 0 && !(kTF.iFlags & (WW2TF_FLAG_KIDO_BUTAI | WW2TF_FLAG_GUARD | WW2TF_FLAG_RETARGETED))
			&& kTF.iTargetPlot >= 0 && !ww2IsMidwayFirst(*this, kTF.iTargetPlot) && ww2MidwayFirstOn(*this)
			&& ((kTF.iState == WW2TF_FORMING && bTargetValid) || ((kTF.iState == WW2TF_SAILING || kTF.iState == WW2TF_SOFTENING) && pFlag != NULL)))
		{
			bool bAtSea = (kTF.iState != WW2TF_FORMING);
			CvWW2TaskForce kOld = kTF;
			if (ww2ChooseTarget(*this, iIndex, bAtSea ? pFlag->plot() : NULL, false) && ww2IsMidwayFirst(*this, kTF.iTargetPlot))
			{
				if (bAtSea)
				{
					kTF.iLaunchTurn = iTurn;
					ww2SetState(*this, kTF, WW2TF_SAILING, "Midway first: changes its goal for Midway");
				}
				else
				{
					AI_ww2TaskForceLog(kTF, "Midway first: forms for Midway instead");
				}
				pTarget = ww2Plot(kTF.iTargetPlot);
				pTargetCity = (pTarget != NULL) ? pTarget->getPlotCity() : NULL;
				bTargetValid = (pTargetCity != NULL && atWar(pTargetCity->getTeam(), getTeam()));
				pStaging = ww2Plot(kTF.iStagingPlot);
			}
			else
			{
				kTF = kOld; // Midway out of its reach: it keeps its goal
			}
		}

		switch (kTF.iState)
		{
		case WW2TF_FORMING:
			{
				if (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI)
				{
					// build 27: the rally at Saigon, Singapore and Batavia, then Midway; build 27b: from Saigon, not Tokyo
					ww2KidoButaiPlan(*this, kTF, pFlag);
					pStaging = ww2Plot(kTF.iStagingPlot);
					pTarget = ww2Plot(kTF.iTargetPlot);
					pTargetCity = (pTarget != NULL) ? pTarget->getPlotCity() : NULL;
					bTargetValid = (pTargetCity != NULL && atWar(pTargetCity->getTeam(), getTeam()));
					pFlag = ww2Flagship(*this, kTF);
				}
				if (!bTargetValid)
				{
					ww2KidoButaiRelease(*this, kTF, "its target is no longer an enemy city");
					kTF.iTargetPlot = -1;
					if (!ww2ChooseTarget(*this, iIndex, NULL, false))
					{
						kTF.iIdleTurns++;
						if (kTF.iIdleTurns >= 5 && (kTF.iFlags & WW2TF_FLAG_COMBINED))
						{
							// build 25b (Tigran: "Ships in taskforce should stay together as much as possible"): the
							// Combined Fleet waits in port as one stack instead of breaking up
							AI_ww2TaskForceLog(kTF, "Combined Fleet: no target in reach for 5 turns, stays together in port");
							kTF.iIdleTurns = 0;
						}
						else if (kTF.iIdleTurns >= 5)
						{
							AI_ww2TaskForceLog(kTF, "no target in reach for 5 turns, disbanded");
							m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
							iIndex--;
						}
						continue;
					}
					pStaging = ww2Plot(kTF.iStagingPlot);
					pTarget = ww2Plot(kTF.iTargetPlot);
				}
				// build 31: with only Japan's big ships left, a task force in port changes its target for a port where two or
				// more were seen (from the same staging port, looked at every 3 turns)
				if (bOnlyShipsLeft && !(kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && (iTurn - kTF.iFormTurn) % 3 == 0
					&& pTarget != NULL && AI_ww2KnownPortShips(pTarget) == 0)
				{
					bool bPortKnown = false;
					int iPortLoop;
					CvPlayer& kJapan = GET_PLAYER((PlayerTypes)0);
					for (CvCity* pPort = kJapan.firstCity(&iPortLoop); pPort != NULL && !bPortKnown; pPort = kJapan.nextCity(&iPortLoop))
					{
						bPortKnown = (AI_ww2KnownPortShips(pPort->plot()) >= 2);
					}
					if (bPortKnown)
					{
						CvWW2TaskForce kOld = kTF;
						if (ww2ChooseTarget(*this, iIndex, pStaging, false) && AI_ww2KnownPortShips(ww2Plot(kTF.iTargetPlot)) > 0)
						{
							pTarget = ww2Plot(kTF.iTargetPlot);
							pStaging = ww2Plot(kTF.iStagingPlot);
							AI_ww2TaskForceLog(kTF, "Japanese carriers or battleships were seen in that port: new target");
						}
						else
						{
							kTF = kOld;
							AI_ww2TaskForceLog(kTF, "no port with big ships in reach, keeps its target");
						}
					}
				}
				int iKBExpected = 0;
				if (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI)
				{
					// build 25b: fast transports join once their opening troops are ashore
					iKBExpected = ww2KidoButaiGather(*this, kTF, ww2SeaArea(pStaging)); // build 27: the port's sea
					// build 31: for Midway ordinary transports can take their place, from the turn they are called
					if (iKBExpected == 0 && (AI_ww2KidoButaiGoesSouth() || GC.getGameINLINE().getGameTurn() >= ww2Define("WW2_AI_MIDWAY_JAPAN_TROOPS_TURN", 28)))
					{
						ww2KidoButaiRelease(*this, kTF, "all its fast transports are lost");
					}
					else
					{
						ww2KidoButaiTransports(*this, kTF); // build 27: escorts, and a log line on each fast transport
					}
				}
				if (!(kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI))
				{
					ww2Recruit(*this, kTF); // build 25: the Kido Butai takes no other ships
				}
				ww2MacArthurJoins(*this, kTF); // build 32: before the troops, so that he finds a place
				ww2LoadTroops(*this, kTF);
				ww2BringFighters(*this, kTF);
				ww2LoadFighters(*this, kTF);
				pFlag = ww2Flagship(*this, kTF);
				if (pFlag == NULL)
				{
					// build 26: the Combined Fleet is never disbanded for this (its wait is no longer restarted, and it
					// may be at sea between ports collecting its fast transports)
					if (iTurn - kTF.iFormTurn > 3 * ww2Define("WW2_AI_TF_FORM_TURNS", 10) && !(kTF.iFlags & WW2TF_FLAG_COMBINED))
					{

						AI_ww2TaskForceLog(kTF, "no ship reached the staging port in time, disbanded");
						m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
						iIndex--;
						continue;
					}
					break;
				}
				WW2TaskForceCount kHere;
				ww2CountTaskForce(*this, kTF, pFlag->getGroup(), kHere);
				int iWaited = iTurn - kTF.iFormTurn;
				int iFormTurns = ww2Define("WW2_AI_TF_FORM_TURNS", 10);
				// build 27: the build 26 trips to collect fast transports from other ports are gone: they come to the rally
				// with an escort instead (ww2KidoButaiTransports)
				// build 26 (Tigran: in build 25b the Combined Fleet sat 45-50 turns in Tokyo with 1 of 4 troops): after
				// 3 * WW2_AI_TF_FORM_TURNS turns it no longer restarts its wait. It sails with what it has (one loaded
				// transport is enough), for a nearer target if one is within WW2_AI_TF_LATE_RANGE tiles, and with no
				// troops at all it may move its port to pick some up again.
				bool bCombinedLate = false;
				if (iWaited > 3 * iFormTurns && (kTF.iFlags & WW2TF_FLAG_COMBINED) && !(kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI)) // build 27: the Kido Butai has its own limits
				{
					bCombinedLate = true;
					if ((iWaited - 3 * iFormTurns) % 10 == 1)
					{
						CvString szText;
						szText.Format("Combined Fleet: not ready after %d turns (%s), stays together in port and sails once one transport is loaded",
							iWaited, ww2CountText(kHere).GetCString());
						AI_ww2TaskForceLog(kTF, szText);
					}
					if (kHere.iTroops == 0 && (kTF.iFlags & WW2TF_FLAG_PICKUP) && iWaited % iFormTurns == 0)
					{
						kTF.iFlags &= ~WW2TF_FLAG_PICKUP; // it may move its port once more for troops
					}
				}

				// build 31: a force with no transport at all, not even one on its way, cannot land anywhere. It used to sit
				// 31 turns in port; now it lets its ships go after WW2_AI_TF_MAX_WAIT turns.
				if (iWaited >= ww2Define("WW2_AI_TF_MAX_WAIT", 15) && !(kTF.iFlags & (WW2TF_FLAG_COMBINED | WW2TF_FLAG_KIDO_BUTAI)))
				{
					WW2TaskForceCount kAll;
					ww2CountTaskForce(*this, kTF, NULL, kAll);
					if (kAll.aiClass[WW2SHIP_TRANSPORT] == 0)
					{
						CvString szText;
						szText.Format("no transport after %d turns (%s), disbanded", iWaited, ww2CountText(kAll).GetCString());
						AI_ww2TaskForceLog(kTF, szText);
						m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
						iIndex--;
						continue;
					}
				}

				// build 27: not the Combined Fleet. Build 26 disbanded it here on turn 54 in 5 of 5 games, which the
				// "stays together" rules above were meant to prevent.
				if (iWaited > 3 * iFormTurns && !(kTF.iFlags & WW2TF_FLAG_COMBINED))
				{
					// never got ready: let go of its ships and troops, a new one forms where the ships are
					CvString szText;
					szText.Format("not ready after %d turns (%s), disbanded", iWaited, ww2CountText(kHere).GetCString());
					AI_ww2TaskForceLog(kTF, szText);
					m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
					iIndex--;
					continue;
				}
				bool bIdeal = kHere.warships() >= ww2Define("WW2_AI_TF_IDEAL_WARSHIPS", 10)
					&& kHere.aiClass[WW2SHIP_CARRIER] >= 1 && kHere.aiClass[WW2SHIP_BATTLESHIP] >= 1
					&& kHere.aiClass[WW2SHIP_CRUISER] >= 1 && kHere.aiClass[WW2SHIP_DESTROYER] >= 1
					&& kHere.aiClass[WW2SHIP_TRANSPORT] >= AI_ww2TaskForceTransports()
					&& kHere.iTroops >= kHere.iCapacity;
				// build 31: in the 22 Dec 2026 games US task forces with 8 to 11 warships and every transport loaded sat in
				// port until turn WW2_AI_TF_FORM_TURNS (10), only because they had no destroyer or fewer transports than
				// wanted. One like that now sails after WW2_AI_TF_LOADED_TURNS turns. The checks below still apply.
				// build 35: against a US first target (Guadalcanal, one or two defenders) 3 troops are enough, as in builds 32 and 33.
				// Since build 34 it is a surrender city too, and full forces of 2 transports (3 or 4 troops) waited 20 turns for 6.
				bool bFirstTarget = (ww2USFirstTarget(*this, kTF.iTargetPlot) >= 0);
				bool bLoaded = iWaited >= ww2Define("WW2_AI_TF_LOADED_TURNS", 5)
					&& kHere.warships() >= ww2Define("WW2_AI_TF_LOADED_WARSHIPS", 8)
					&& kHere.aiClass[WW2SHIP_CARRIER] >= 1
					&& kHere.iTroops >= (bFirstTarget ? 3 : ww2Define("WW2_AI_TF_SURRENDER_TROOPS", 6)) && kHere.iTroops >= kHere.iCapacity;
				bool bMinimum = (iWaited >= iFormTurns || bLoaded)
					&& kHere.warships() >= ww2Define("WW2_AI_TF_MIN_WARSHIPS", 4)
					&& (kHere.aiClass[WW2SHIP_BATTLESHIP] + kHere.aiClass[WW2SHIP_CRUISER]) >= 1
					&& kHere.aiClass[WW2SHIP_TRANSPORT] >= 2 && kHere.iTroops >= 3;
				// build 25: after WW2_AI_TF_MAX_WAIT turns it sails with what it has (one transport, two troops)
				bool bWaitLimit = !bIdeal && !bMinimum && iWaited >= ww2Define("WW2_AI_TF_MAX_WAIT", 15)
					&& kHere.warships() >= ww2Define("WW2_AI_TF_MIN_WARSHIPS", 4)
					&& kHere.aiClass[WW2SHIP_TRANSPORT] >= 1 && kHere.iTroops >= 2;
				// build 31: Tokyo needs a full landing (WW2_AI_TF_TOKYO_TROOPS). Short of that it waits for more; after
				// WW2_AI_TF_MAX_WAIT turns it takes another target, or goes anyway when Tokyo is the only one in reach.
				if ((bIdeal || bMinimum || bWaitLimit) && kTF.iTargetPlot >= 0 && kTF.iTargetPlot == ww2TokyoPlot(*this)
					&& kHere.iTroops < ww2TokyoTroops(*this, kHere))
				{
					CvString szText;
					if (iWaited < ww2Define("WW2_AI_TF_MAX_WAIT", 15))
					{
						if (iWaited % 5 == 0)
						{
							szText.Format("Tokyo needs %d troops, only %d here: waits for more", ww2TokyoTroops(*this, kHere), kHere.iTroops);
							AI_ww2TaskForceLog(kTF, szText);
						}
						bIdeal = false;
						bMinimum = false;
						bWaitLimit = false;
					}
					else if (ww2ChooseTarget(*this, iIndex, pFlag->plot(), false, ww2TokyoPlot(*this)))
					{
						pTarget = ww2Plot(kTF.iTargetPlot);
						szText.Format("too few troops for Tokyo (%d) after %d turns: takes %s instead", kHere.iTroops, iWaited, ww2CityText(pTarget).GetCString());
						AI_ww2TaskForceLog(kTF, szText);
					}
					else
					{
						szText.Format("too few troops for Tokyo (%d) after %d turns, but no other target in reach: goes anyway", kHere.iTroops, iWaited);
						AI_ww2TaskForceLog(kTF, szText);
					}
				}
				// build 31: the first US landing on Saipan (21 Dec 2026 game) sailed with 4 troops and failed. For a city Japan
				// must lose before it surrenders, a small force waits a few turns more (to turn WW2_AI_TF_SURRENDER_WAIT)
				// for WW2_AI_TF_SURRENDER_TROOPS troops, then goes with what it has.
				if ((bMinimum || bWaitLimit) && !bIdeal && !bFirstTarget && pTarget != NULL && pTarget->getPlotCity() != NULL
					&& ww2IsSurrenderTarget(*this, pTarget->getPlotCity())
					&& kHere.iTroops < std::min(ww2Define("WW2_AI_TF_SURRENDER_TROOPS", 6), ww2TokyoTroops(*this, kHere)) && iWaited < ww2Define("WW2_AI_TF_SURRENDER_WAIT", 20))
				{
					bMinimum = false;
					bWaitLimit = false;
				}
				// build 31: at Midway (22 Dec 2026 game) 12 to 13 defenders of strength 41840 stood; a US task force came with 6
				// troops and turned back, a second one sailed there with 4. With the defenders known, it sails only
				// when its troops, with those of its other task force going there, reach WW2_AI_TF_NEAR_RATIO percent of them;
				// after WW2_AI_TF_SURRENDER_WAIT turns it takes another target, or lets its ships go to a bigger force.
				if ((bIdeal || bMinimum || bWaitLimit) && pTarget != NULL && pTarget->getPlotCity() != NULL
					&& ww2IsSurrenderTarget(*this, pTarget->getPlotCity()))
				{
					int iKnown = AI_ww2KnownStrength(pTarget);
					int iOurs = ww2TroopStrength(*this, kTF) + ww2PartnerStrength(*this, kTF, kTF.iTargetPlot, false, NULL);
					if (iOurs * 100 < iKnown * ww2Define("WW2_AI_TF_NEAR_RATIO", 70))
					{
						CvString szText;
						szText.Format("too weak for %s (troops %d with its partner's, defenders %d)", ww2CityText(pTarget).GetCString(), iOurs, iKnown);
						if (iWaited >= ww2Define("WW2_AI_TF_SURRENDER_WAIT", 20)
							&& ww2ChooseTarget(*this, iIndex, pFlag->plot(), false, kTF.iTargetPlot))
						{
							pTarget = ww2Plot(kTF.iTargetPlot);
							szText += ": takes another target";
							AI_ww2TaskForceLog(kTF, szText);
						}
						else
						{
							if (iWaited % 5 == 0)
							{
								szText += ": waits for more";
								AI_ww2TaskForceLog(kTF, szText);
							}
							bIdeal = false;
							bMinimum = false;
							bWaitLimit = false;
						}
					}
				}
				if (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI)
				{
					// build 25b: the Kido Butai sails when every fast transport still afloat is in port and loaded, or
					// after WW2_AI_KIDO_BUTAI_MAX_WAIT turns with what is here (one loaded transport at least)
					int iFull = ww2MidwayTroopLimit(*this, kTF); // build 32: full with the troops it may take to Midway
					iFull = (iFull < 0) ? kHere.iCapacity : std::min(iFull, kHere.iCapacity);
					bIdeal = iKBExpected > 0 && kHere.aiClass[WW2SHIP_TRANSPORT] >= iKBExpected && kHere.iTroops >= iFull
						&& kHere.aiClass[WW2SHIP_CARRIER] >= 2;
					bMinimum = false;
					bWaitLimit = !bIdeal && iWaited >= ww2Define("WW2_AI_KIDO_BUTAI_MAX_WAIT", 12) && kHere.aiClass[WW2SHIP_TRANSPORT] >= 1
						&& kHere.iTroops >= 1 && kHere.aiClass[WW2SHIP_CARRIER] >= 2;
					if (AI_ww2KidoButaiPhase() == 1)
					{
						// build 30: in the Midway port (Truk) troops board the turn it arrives; it waits at most
						// WW2_AI_KIDO_BUTAI_MIDWAY_WAIT turns for more, then sails with what it has
						// build 31: up to WW2_AI_KIDO_BUTAI_MIDWAY_WAIT_TROOPS turns more while no troops are aboard (it sailed
						// empty in 4 of 5 games), one turn more for a called fast transport close to the port
						int iWaitLimit = ww2Define("WW2_AI_KIDO_BUTAI_MIDWAY_WAIT", 2);
						if (kHere.iTroops == 0)
						{
							iWaitLimit += ww2Define("WW2_AI_KIDO_BUTAI_MIDWAY_WAIT_TROOPS", 2);
						}
						else
						{
							for (size_t i = 0; i < kTF.aiMembers.size(); i++)
							{
								CvUnit* pMember = getUnit(kTF.aiMembers[i]);
								if (pMember != NULL && ww2ShipClass(pMember) == WW2SHIP_TRANSPORT && !pMember->atPlot(pStaging)
									&& plotDistance(pMember->getX_INLINE(), pMember->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE()) <= 8)
								{
									iWaitLimit++;
									break;
								}
							}
						}
						bWaitLimit = !bIdeal && iWaited >= iWaitLimit && kHere.aiClass[WW2SHIP_CARRIER] >= 2;
						// build 31: in Truk weeks before the battle: it waits there for its transports and Tokyo's troops
						if (ww2KidoButaiToTruk(*this) && iTurn < ww2Define("WW2_AI_KIDO_BUTAI_MIDWAY_SAIL_TURN", 32))
						{
							bIdeal = false;
							bWaitLimit = false;
						}
					}
				}
				if (bCombinedLate && !bIdeal && !bMinimum && !bWaitLimit && kHere.warships() >= ww2Define("WW2_AI_TF_MIN_WARSHIPS", 4)
					&& kHere.aiClass[WW2SHIP_TRANSPORT] >= 1 && kHere.iTroops >= 1)
				{
					bWaitLimit = true;
					int iNear = ww2Define("WW2_AI_TF_LATE_RANGE", 20);
					if (pTarget != NULL && plotDistance(pFlag->getX_INLINE(), pFlag->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) > iNear
						&& ww2ChooseTarget(*this, iIndex, pFlag->plot(), false, -1, iNear))
					{
						AI_ww2TaskForceLog(kTF, "Combined Fleet: waited too long, takes a nearer target");
						pTarget = ww2Plot(kTF.iTargetPlot);
					}
				}
				bool bFarPickup = AI_isWW2America() && AI_ww2USHub() != NULL && kHere.aiClass[WW2SHIP_TRANSPORT] >= 2 && kHere.iTroops * 2 < kHere.iCapacity;
				if (bFarPickup && ww2USFirstTargetHub(*this, pTarget) != NULL && pStaging == AI_ww2USHub()->plot())
				{
					bFarPickup = false; // build 32: the shuttles bring the troops to the hub, it does not leave early to look for them
				}
				if (!bIdeal && !bMinimum && !bWaitLimit && iWaited >= (bFarPickup ? ww2Define("WW2_AI_US_PICKUP_TURNS", 3) : iFormTurns) && kHere.iTroops < kHere.iCapacity
					&& !(kTF.iFlags & (WW2TF_FLAG_PICKUP | WW2TF_FLAG_KIDO_BUTAI))) // build 27: the Kido Butai keeps its rally port
				{
					CvCity* pPickup = ww2PickupPort(*this, kTF, pFlag->plot(), bFarPickup, kHere.iCapacity - kHere.iTroops);
					if (pPickup != NULL)
					{
						kTF.iFlags |= WW2TF_FLAG_PICKUP;
						CvString szText;
						szText.Format("short of troops (%d of %d) after %d turns: moves its staging port from %s to %s to pick up troops waiting there",
							kHere.iTroops, kHere.iCapacity, iWaited, ww2CityText(pStaging).GetCString(), ww2CityText(pPickup->plot()).GetCString());
						AI_ww2TaskForceLog(kTF, szText);
						kTF.iStagingPlot = ww2PlotIndex(pPickup->plot());
						break;
					}
				}
				if (!bIdeal && !bMinimum && !bWaitLimit)
				{
					if (iWaited > 0 && iWaited % 5 == 0)
					{
						CvString szText;
						if (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI)
						{
							szText.Format("waiting %d turns in %s for its fast transports (%d of %d here): %s", iWaited, ww2CityText(pStaging).GetCString(),
								kHere.aiClass[WW2SHIP_TRANSPORT], iKBExpected, ww2CountText(kHere).GetCString());
						}
						else
						{
							szText.Format("waiting %d turns in %s: %s", iWaited, ww2CityText(pStaging).GetCString(), ww2CountText(kHere).GetCString());
						}
						AI_ww2TaskForceLog(kTF, szText);
					}
					break;
				}
				// air cover is required: a fighter aboard, or an own land-based fighter in range of the target
				bool bCover = (kHere.iFighters > 0);
				if (!bCover && (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 1 && iWaited >= ww2Define("WW2_AI_KIDO_BUTAI_MIDWAY_WAIT", 2))
				{
					bCover = true; // build 30: no waiting for a Zero for Midway beyond the short wait in port
				}
				if (!bCover)
				{
					int iLoop;
					for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL && !bCover; pLoopUnit = nextUnit(&iLoop))
					{
						if (ww2IsInterceptor(pLoopUnit) && !pLoopUnit->isCargo() && pLoopUnit->plot()->isCity()
							&& plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) <= pLoopUnit->airRange())
						{
							bCover = true;
						}
					}
				}
				if (!bCover)
				{
					if (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI)
					{
						// build 26: the Kido Butai keeps Batavia as its target and waits for a fighter aboard. In build 25b it
						// dropped the target here and was released as "Batavia is no longer an enemy city", which was not so.
						if (iWaited % 5 == 0)
						{
							AI_ww2TaskForceLog(kTF, "Kido Butai ready but no fighter aboard and none in range of the target, waiting for one");
						}
					}
					else if (iWaited % 5 == 0)
					{
						AI_ww2TaskForceLog(kTF, "ready but no air cover for the target, waiting (looks again for a target)");
						kTF.iTargetPlot = -1; // next turn: a target in reach of its fighters
					}
					break;
				}

				// sail: every member in the port joins the flagship's stack; the others stay behind
				std::vector<int> aiSailing;
				for (size_t i = 0; i < kTF.aiMembers.size(); i++)
				{
					CvUnit* pUnit = getUnit(kTF.aiMembers[i]);
					if (pUnit == NULL)
					{
						continue;
					}
					int iClass = ww2ShipClass(pUnit);
					if (iClass == WW2SHIP_SUB)
					{
						aiSailing.push_back(pUnit->getID()); // submarines sail ahead from wherever they are
						continue;
					}
					if (pUnit->plot() != pFlag->plot())
					{
						bool bEscort = false;
						for (std::map<int, int>::const_iterator itEscort = AI_ww2KidoButaiEscorts().begin(); itEscort != AI_ww2KidoButaiEscorts().end(); ++itEscort)
						{
							if (itEscort->second == pUnit->getID())
							{
								bEscort = true;
							}
						}
						if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && (ww2IsFastTransport(pUnit) || bEscort))
						{
							// build 27: a fast transport (or its escort) still on its way to the rally stays a member and waits there
							aiSailing.push_back(pUnit->getID());
						}
						continue;
					}
					if (pUnit->getGroup() != pFlag->getGroup())
					{
						pUnit->joinGroup(pFlag->getGroup());
					}
					aiSailing.push_back(pUnit->getID());
				}
				kTF.aiMembers.swap(aiSailing);
				kTF.iLaunchTurn = iTurn;
				if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 0 && AI_ww2KidoButaiSouthTurn() < 0)
				{
					AI_ww2SetKidoButaiSouthTurn(iTurn); // build 27: Singapore and Batavia's WW2_AI_KIDO_BUTAI_SOUTH_TURNS count from here
				}
				if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 1)
				{
					kTF.iFlags |= WW2TF_FLAG_MIDWAY_OUT;
				}
				WW2TaskForceCount kSail;
				ww2CountTaskForce(*this, kTF, NULL, kSail);
				kTF.iLaunchWarships = kSail.warships();
				CvString szText;
				szText.Format("SAILS for %s after %d turns (%s): %s", ww2CityText(pTarget).GetCString(), iWaited,
					bIdeal ? "full strength" : (bMinimum ? (iWaited < ww2Define("WW2_AI_TF_FORM_TURNS", 10) ? "strong and fully loaded" : "waited long enough") : "wait limit reached, sails with what it has"), ww2CountText(kSail).GetCString());
				ww2SetState(*this, kTF, WW2TF_SAILING, szText);
			}
			break;

		case WW2TF_SAILING:
		case WW2TF_SOFTENING:
		case WW2TF_LANDING:
			{
				if (!bTargetValid)
				{
					if (pTargetCity != NULL && pTargetCity->getTeam() == getTeam())
					{
						// build 30: "TAKEN" only after this task force's own landing; a city that changed hands another way
						// (the Singapore surrender event, a trade, another stack) says so, with its defenders, since in the
						// build 30 long run Singapore went to Japan by the surrender on turn 35 while these troops were
						// still aboard, the log said TAKEN, and the Commonwealth retook the empty city on turn 36.
						CvString szText;
						int iDefenders = pTarget->plotCount(PUF_canDefend, -1, -1, NO_PLAYER, getTeam());
						if (kTF.iState == WW2TF_LANDING)
						{
							szText.Format("%s TAKEN by %S, %d defenders in it", ww2CityText(pTarget).GetCString(), GET_PLAYER(pTargetCity->getOwnerINLINE()).getCivilizationShortDescription(), iDefenders);
						}
						else
						{
							szText.Format("%s now held by %S without a landing by this task force (surrender, trade or another stack), %d defenders in it", ww2CityText(pTarget).GetCString(), GET_PLAYER(pTargetCity->getOwnerINLINE()).getCivilizationShortDescription(), iDefenders);
						}
						AI_ww2TaskForceLog(kTF, szText);
						ww2MacArthurAshore(*this, kTF, pTargetCity); // build 32: before it takes its next target
					}
					else
					{
						AI_ww2TaskForceLog(kTF, "target no longer an enemy city");
					}
					if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 0)
					{
						// build 27: Singapore or Batavia is done: the other next if troops are left aboard, else back to
						// the rally; with both Japanese, Midway from the rally (build 27b: Saigon, not Tokyo)
						CvPlot* pOther = (pFlag != NULL) ? ww2KidoButaiSouthTarget(*this, pFlag->plot(), -1) : NULL;
						bool bMidwayTurn = (iTurn >= ww2Define("WW2_AI_KIDO_BUTAI_MIDWAY_TURN", 30)); // build 30
						if (pOther == NULL || bMidwayTurn)
						{
							ww2KidoButaiToMidway(*this, kTF, (pOther == NULL) ? "Singapore and Batavia are Japanese" : "Midway's turn has come");
							CvString szText;
							szText.Format("to %s for Midway", ww2CityText(ww2Plot(kTF.iStagingPlot)).GetCString());
							ww2SetState(*this, kTF, WW2TF_RETURNING, szText);
						}
						else if (kAll.iTroops >= 2 && ww2KidoButaiSetTarget(*this, kTF, pOther, pFlag->plot()))
						{
							kTF.iLaunchTurn = iTurn;
							CvString szText;
							szText.Format("on to %s", ww2CityText(pOther).GetCString());
							ww2SetState(*this, kTF, WW2TF_SAILING, szText);
						}
						else
						{
							ww2SetState(*this, kTF, WW2TF_RETURNING, "too few troops left for the other one, back to the rally for more");
						}
						break;
					}
					ww2KidoButaiRelease(*this, kTF, "its first target is done");
					// on to the next target if troops are left aboard, else home
					if (pFlag != NULL && kAll.iTroops >= 2 && ww2ChooseTarget(*this, iIndex, pFlag->plot(), false))
					{
						kTF.iLaunchTurn = iTurn;
						ww2SetState(*this, kTF, WW2TF_SAILING, "on to the next target");
					}
					else
					{
						ww2SetState(*this, kTF, WW2TF_RETURNING, "no troops left for another target, back to port");
					}
					break;
				}
				if (kTF.iState == WW2TF_SAILING && pFlag != NULL && pStaging != NULL && pFlag->atPlot(pStaging) && iTurn > kTF.iStateTurn)
				{
					// build 32: it sailed on an earlier turn and is still in port. In the game of 23 Dec that lasted from turn 52 to
					// 73 without a word in the log. Now it says why, and after 3 turns it forms again instead of waiting 20.
					CvString szText;
					szText.Format("still in port %d turns after sailing: %s", iTurn - kTF.iStateTurn, ww2WhyInPort(*this, kTF, pFlag).GetCString());
					AI_ww2TaskForceLog(kTF, szText);
					if (iTurn - kTF.iStateTurn >= 3)
					{
						ww2SetState(*this, kTF, WW2TF_RETURNING, "never left port, forms again");
						break;
					}
				}
				if (kTF.iState == WW2TF_SAILING)
				{
					if (kTF.iIdleTurns >= 2)
					{
						// no way to the approach tile: another tile, else another target, else home
						int iBombard, iLanding;
						if (pFlag != NULL && ww2PickApproach(*this, pTarget, ww2SeaArea(pFlag->plot()), pFlag->plot(), iBombard, iLanding) && iBombard != kTF.iBombardPlot)
						{
							kTF.iBombardPlot = iBombard;
							kTF.iLandingPlot = iLanding;
							kTF.iIdleTurns = 0;
						}
						else if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 0)
						{
							// build 27: the Kido Butai keeps to Singapore and Batavia
							CvPlot* pOther = (pFlag != NULL) ? ww2KidoButaiSouthTarget(*this, pFlag->plot(), kTF.iTargetPlot) : NULL;
							if (pOther != NULL && ww2KidoButaiSetTarget(*this, kTF, pOther, pFlag->plot()))
							{
								kTF.iIdleTurns = 0;
								AI_ww2TaskForceLog(kTF, "no way to the old target, the other of Singapore and Batavia instead");
							}
							else
							{
								ww2SetState(*this, kTF, WW2TF_RETURNING, "no way to the target, back to the rally");
							}
						}
						else if (pFlag != NULL && ww2ChooseTarget(*this, iIndex, pFlag->plot(), false))
						{
							ww2KidoButaiRelease(*this, kTF, "no way to Midway"); // build 27: a new target is not Midway
							AI_ww2TaskForceLog(kTF, "no way to the old target, new target picked");
						}
						else
						{
							ww2SetState(*this, kTF, WW2TF_RETURNING, "no way to the target, back to port");
						}
					}
				}
				else if (kTF.iState == WW2TF_SOFTENING)
				{
					if (kAll.iTroops == 0)
					{
						ww2SetState(*this, kTF, WW2TF_RETURNING, "no troops aboard to land, back to port");
						break;
					}
					// build 26 (Tigran: build 25 task forces landed at Palembang, Calcutta and Singapore while the
					// defenses still stood, and lost the troops): the troops land only once the bombardment has
					// brought the city's defense down to 0 and they are strong enough for the defenders seen
					// (WW2_AI_TF_LANDING_RATIO percent). If the defenses hold for WW2_AI_TF_SOFTEN_MAX turns, the
					// task force picks a nearer target (within WW2_AI_TF_RETARGET_RANGE tiles, not this one); a
					// second time, it goes home.
					int iDefense = pTargetCity->getDefenseModifier(false);
					int iMin = ww2Define("WW2_AI_TF_SOFTEN_TURNS", 2);
					int iTroopStr = ww2TroopStrength(*this, kTF);
					int iDefenderStr = ww2DefenderStrength(pTarget, getTeam());
					// build 31: remembered for the next sortie; the other task force at the same city counts with this one
					bool bPartnerComing = false;
					iTroopStr += ww2PartnerStrength(*this, kTF, kTF.iTargetPlot, true, &bPartnerComing);
					if (iDefenderStr >= 0)
					{
						AI_ww2SetMetStrength(kTF.iTargetPlot, iDefenderStr);
					}
					int iRatio = ww2Define("WW2_AI_TF_LANDING_RATIO", 100);
					bool bStrongEnough = (iDefenderStr < 0 || iTroopStr * 100 >= iDefenderStr * iRatio);
					// build 30: "brought down" means down to the Fortifications floor (build 13: bombardment cannot take the
					// building defense below WW2_BUILDING_DEFENSE_FLOOR_PERCENT of it), within WW2_AI_TF_FLOOR_MARGIN (5)
					// points for what is left of the culture and all-city parts. Waiting for 0 meant that no task force
					// could ever land on a fortified city: the build 30 long run logged "defenses hold" 26 times for the
					// US (Saipan its target for 88 turns at defense 25-27, floor 25), 12 for the Commonwealth, 12 for Japan.
					int iFloor = pTargetCity->isOccupation() ? 0 : pTargetCity->getBuildingDefenseFloor();
					int iFloorMargin = std::max(0, GC.getDefineINT("WW2_AI_TF_FLOOR_MARGIN"));
					bool bDefenseDown = (iDefense <= iFloor + iFloorMargin);
					if (kTF.iSoftenTurns >= iMin && bDefenseDown && bStrongEnough)
					{
						CvString szText;
						szText.Format("bombarded %d turns, defense now %d (floor %d), defenders seen %d (strength %d, troops %d): LANDING", kTF.iSoftenTurns, iDefense, iFloor,
							ww2SeenDefenders(pTarget, getTeam()), iDefenderStr, iTroopStr);
						ww2SetState(*this, kTF, WW2TF_LANDING, szText);
					}
					// build 31: the same when the defense is down and the troops are nearly strong enough
					// (WW2_AI_TF_NEAR_RATIO percent): a full US task force left Kwajalein after 5 turns with
					// troops 41720 against 47140, while its bombardment and planes were still wearing the defenders down.
					else if (kTF.iSoftenTurns >= ww2Define("WW2_AI_TF_SOFTEN_MAX", 5)
						&& (bPartnerComing || (bStrongEnough ? !bDefenseDown : iTroopStr * 100 >= iDefenderStr * ww2Define("WW2_AI_TF_NEAR_RATIO", 70)))
						&& kTF.iSoftenTurns < ww2Define("WW2_AI_TF_SOFTEN_LONG", 10) * (bPartnerComing ? 2 : 1) // build 31: the other one is on its way
						&& !((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 0))
					{
						// build 30: troops strong enough and only the defense still up: keep bombarding, up to
						// WW2_AI_TF_SOFTEN_LONG turns. Tokyo (defense 125, floor 50) stood at 59 to 106 after 5 turns in every
						// long run, so each task force left it half beaten and it was never landed on. The opening Kido Butai
						// keeps its switch between Singapore and Batavia after WW2_AI_TF_SOFTEN_MAX turns.
						CvString szText;
						szText.Format("bombarded %d turns, defense %d (floor %d), troops %d against %d: keeps bombarding", kTF.iSoftenTurns,
							iDefense, iFloor, iTroopStr, iDefenderStr);
						AI_ww2TaskForceLog(kTF, szText);
					}
					else if (kTF.iSoftenTurns >= ww2Define("WW2_AI_TF_SOFTEN_MAX", 5))
					{
						CvString szText;
						szText.Format("bombarded %d turns, defenses hold (defense %d, floor %d, defenders' strength %d, troops %d, needs %d pc)", kTF.iSoftenTurns, iDefense,
							iFloor, iDefenderStr, iTroopStr, iRatio);
						AI_ww2TaskForceLog(kTF, szText);
						int iOldTarget = kTF.iTargetPlot;
						CvPlot* pOther = ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 0 && pFlag != NULL)
							? ww2KidoButaiSouthTarget(*this, pFlag->plot(), iOldTarget) : NULL;
						if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && AI_ww2KidoButaiPhase() == 0)
						{
							// build 27: the Kido Butai switches between Singapore and Batavia (whichever breaks first)
							if (!(kTF.iFlags & WW2TF_FLAG_RETARGETED) && pOther != NULL && ww2KidoButaiSetTarget(*this, kTF, pOther, pFlag->plot()))
							{
								kTF.iFlags |= WW2TF_FLAG_RETARGETED;
								kTF.iLaunchTurn = iTurn;
								ww2SetState(*this, kTF, WW2TF_SAILING, "the other of Singapore and Batavia instead");
							}
							else
							{
								ww2SetState(*this, kTF, WW2TF_RETURNING, "back to the rally");
							}
						}
						else if (ww2IsMidwayFirst(*this, iOldTarget))
						{
							// build 37 patches: no nearer target while Midway comes first (it would be changed back next turn): more troops instead
							ww2SetState(*this, kTF, WW2TF_RETURNING, "Midway first: its defenses hold, back to port to form again for Midway");
						}
						else if (!(kTF.iFlags & WW2TF_FLAG_RETARGETED) && pFlag != NULL
							&& ww2ChooseTarget(*this, iIndex, pFlag->plot(), false, iOldTarget, ww2Define("WW2_AI_TF_RETARGET_RANGE", 12)))
						{
							kTF.iFlags |= WW2TF_FLAG_RETARGETED;
							kTF.iLaunchTurn = iTurn;
							ww2KidoButaiRelease(*this, kTF, "Midway's defenses held"); // build 27: the nearer target is not Midway
							ww2SetState(*this, kTF, WW2TF_SAILING, "a nearer target instead");
						}
						else
						{
							ww2SetState(*this, kTF, WW2TF_RETURNING, "no nearer target, back to port");
						}
					}
				}
				else if (kTF.iState == WW2TF_LANDING)
				{
					if (iTurn - kTF.iStateTurn > ww2Define("WW2_AI_TF_LANDING_TURNS", 6))
					{
						ww2SetState(*this, kTF, WW2TF_RETURNING, "the landing did not take the target in time, back to port (landed troops stay)");
					}
				}
			}
			break;

		case WW2TF_RETURNING:
			// build 27: the Kido Butai goes back to the rally between Singapore and Batavia, and for Midway (build 27b);
			// back from Midway it is a normal task force
			if (!(kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) || (kTF.iFlags & WW2TF_FLAG_MIDWAY_OUT))
			{
				ww2KidoButaiRelease(*this, kTF, "back from Midway");
			}
			if (pFlag == NULL || pFlag->plot() == pStaging)
			{
				if (kTF.iFlags & WW2TF_FLAG_GUARD_HOME)
				{
					// build 35: back from Midway with the Guadalcanal force already formed: before 1943 the US has one landing force,
					// so this one ends and its ships are free (the other one takes them while it still forms)
					kTF.iFlags &= ~WW2TF_FLAG_GUARD_HOME;
					bool bOther = false;
					for (int i = 0; i < (int)m_aWW2TaskForces.size(); i++)
					{
						bOther = bOther || i != iIndex;
					}
					if (bOther && iTurn < ww2Define("WW2_AI_TF_SECOND_TURN", 48))
					{
						AI_ww2TaskForceLog(kTF, "back from MIDWAY, disbanded: its ships are free for the other task force");
						m_aWW2TaskForces.erase(m_aWW2TaskForces.begin() + iIndex);
						iIndex--;
						continue;
					}
				}
				ww2SetState(*this, kTF, WW2TF_FORMING, "in port, forming again");
				kTF.iIdleTurns = 0;
				kTF.iFlags &= ~WW2TF_FLAG_RETARGETED;
			}
			break;

		default:
			break;
		}
	}

	// a new task force: one before the second year of the war, two after (turn WW2_AI_TF_SECOND_TURN)
	int iMax = (iTurn >= ww2Define("WW2_AI_TF_SECOND_TURN", 48)) ? ww2Define("WW2_AI_TF_MAX", 2) : 1;
	if (bOnlyShipsLeft)
	{
		iMax = 1;
	}
	if (bUses)
	{
		ww2StartMidwayGuard(*this); // build 35: before any other US task force
	}
	int iNormal = 0; // build 25b: the Combined Fleet does not take a place of the normal AI task forces
	for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
	{
		if (!(m_aWW2TaskForces[i].iFlags & WW2TF_FLAG_COMBINED))
		{
			iNormal++;
		}
	}
	// build 35 (Tigran, 28 Dec 2026: "ok i think this is reasonable change lets do it"): while the first US task force is out at
	// Midway or on its way home, a second one may form, for a first target (Guadalcanal) only. In five games of 27 Dec the
	// quest was lost because Guadalcanal had to wait for the Midway fleet, which came home on turns 38 to 45, or not at all.
	bool bSecondForce = false;
	if (bUses && iNormal == iMax && iTurn < ww2Define("WW2_AI_TF_SECOND_TURN", 48) && GC.getDefineINT("WW2_AI_US_SECOND_FORCE") > 0 && ww2EnemyHoldsUSFirstTarget(*this))
	{
		for (size_t i = 0; i < m_aWW2TaskForces.size(); i++)
		{
			if ((m_aWW2TaskForces[i].iFlags & (WW2TF_FLAG_GUARD | WW2TF_FLAG_GUARD_HOME)) && m_aWW2TaskForces[i].iState != WW2TF_FORMING)
			{
				bSecondForce = true;
			}
			else if (ww2USFirstTarget(*this, m_aWW2TaskForces[i].iTargetPlot) >= 0)
			{
				bSecondForce = false; // one is after it already
				break;
			}
		}
	}
	if (bUses && AI_isWW2America())
	{
		// build 26 (Tigran: the first US task force came on turn 80, 110 or never): every turn one line on why
		// no new US task force could form. Log only: a throwaway task force slot, nothing is changed.
		if (iNormal >= iMax)
		{
			CvString szLine;
			szLine.Format("Turn %d (%s) %S: US task force check: %d of %d task forces already out\n",
				iTurn, GC.getGameINLINE().ww2DateText(iTurn).GetCString(), getCivilizationShortDescription(), iNormal, iMax);
			gDLL->logMsg("WW2_TaskForce.log", szLine);
		}
		else
		{
			CvWW2TaskForce kCheck;
			m_aWW2TaskForces.push_back(kCheck);
			ww2ChooseTarget(*this, (int)m_aWW2TaskForces.size() - 1, NULL, true, -1, -1, true);
			m_aWW2TaskForces.pop_back();
		}
	}
	// build 31: the AI Commonwealth forms none while its starting fleet waits at Addu. In game 13 a task force for Kuala Lumpur
	// gathered in Singapore on turn 23 and Japan sank five of its six Transports by turn 27.
	static int s_iEnglandTF = -2;
	if (s_iEnglandTF == -2)
	{
		s_iEnglandTF = GC.getInfoTypeForString("CIVILIZATION_ENGLAND", true);
	}
	bool bWithdrawn = (s_iEnglandTF >= 0 && getCivilizationType() == (CivilizationTypes)s_iEnglandTF && iTurn < ww2Define("WW2_AI_UK_WITHDRAW_UNTIL", 46));
	if (bUses && !bWithdrawn && (iNormal < iMax || bSecondForce) && iTurn - m_iWW2TaskForceTryTurn >= 3)
	{

		m_iWW2TaskForceTryTurn = iTurn;
		CvWW2TaskForce kNew;
		kNew.iID = ++m_iWW2NextTaskForceID;
		kNew.iFormTurn = iTurn;
		kNew.iStateTurn = iTurn;
		m_aWW2TaskForces.push_back(kNew);
		int iNew = (int)m_aWW2TaskForces.size() - 1;
		bool bFormed = ww2ChooseTarget(*this, iNew, NULL, true);
		if (bFormed && bSecondForce && ww2USFirstTarget(*this, m_aWW2TaskForces[iNew].iTargetPlot) < 0)
		{
			AI_ww2TaskForceLog(m_aWW2TaskForces[iNew], "not formed: a second task force is only for GUADALCANAL, which is out of reach now");
			bFormed = false;
		}
		if (bFormed)
		{
			AI_ww2TaskForceLog(m_aWW2TaskForces[iNew], bSecondForce ? "new task force, the second one beside the MIDWAY fleet" : "new task force");
			ww2Recruit(*this, m_aWW2TaskForces[iNew]);
			ww2LoadTroops(*this, m_aWW2TaskForces[iNew]);
		}
		else
		{
			m_aWW2TaskForces.pop_back();
			m_iWW2NextTaskForceID--;
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// unit side
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

// called first in CvUnitAI::AI_update for every AI group head
int CvUnitAI::AI_ww2TaskForceUpdate()
{
	if (isHuman())
	{
		return 0;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (kOwner.AI_ww2NumTaskForces() == 0)
	{
		return 0;
	}
	DomainTypes eDomain = getDomainType();

	if (eDomain == DOMAIN_LAND)
	{
		CvUnit* pTransport = getTransportUnit();
		if (pTransport != NULL)
		{
			// troops aboard a task force transport wait for the landing order (given by the task force itself)
			if (kOwner.AI_ww2TaskForceIndex(pTransport) >= 0)
			{
				getGroup()->pushMission(MISSION_SKIP);
				return 1;
			}
			return 0;
		}
		return AI_ww2TaskForceTroopMove() ? 1 : 0;
	}

	if (eDomain == DOMAIN_AIR)
	{
		CvUnit* pCarrier = getTransportUnit();
		int iIndex = (pCarrier != NULL) ? kOwner.AI_ww2TaskForceIndex(pCarrier) : -1;
		if (iIndex < 0)
		{
			return 0;
		}
		return AI_ww2TaskForceAirMove(*kOwner.AI_ww2TaskForceAt(iIndex)) ? 1 : 0;
	}

	if (eDomain != DOMAIN_SEA)
	{
		return 0;
	}
	int iIndex = kOwner.AI_ww2TaskForceIndex(this);
	if (iIndex >= 0 && isWW2Raider(this))
	{
		// build 30: a German raider still on a task force roster (a save from before raiders kept out) leaves it
		CvWW2TaskForce* pRaiderTF = kOwner.AI_ww2TaskForceAt(iIndex);
		std::vector<int>::iterator it = std::find(pRaiderTF->aiMembers.begin(), pRaiderTF->aiMembers.end(), getID());
		if (it != pRaiderTF->aiMembers.end())
		{
			pRaiderTF->aiMembers.erase(it);
		}
		CvString szText;
		szText.Format("%S (raider) leaves to raid alone", getName().GetCString());
		kOwner.AI_ww2TaskForceLog(*pRaiderTF, szText);
		logWW2Raider(this, "left a task force to raid alone");
		joinGroup(NULL);
		return 2;
	}
	if (iIndex < 0)
	{
		// a ship that is not a member leading a group of members (another job merged with the stack): it leaves
		CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pGroupUnit = ::getUnit(pNode->m_data);
			pNode = getGroup()->nextUnitNode(pNode);
			if (pGroupUnit != NULL && pGroupUnit != this && kOwner.AI_ww2TaskForceIndex(pGroupUnit) >= 0)
			{
				joinGroup(NULL);
				return 2;
			}
		}
		return AI_ww2FerryToTaskForce() ? 1 : 0;
	}
	return AI_ww2TaskForceShipMove(*kOwner.AI_ww2TaskForceAt(iIndex));
}

// build 27b: true if a warship of a task force sails in this unit's stack. A fast transport in such a stack goes with
// it: in build 27 the loaded Brasil Maru led the whole Kido Butai stack (a transport always leads its stack) and
// waited in Saigon "for an escort" for 30 turns with the carriers beside it, while the port was Tokyo.
static bool ww2GroupHasTaskForceWarship(const CvUnit* pUnit)
{
	const CvPlayerAI& kOwner = GET_PLAYER(pUnit->getOwnerINLINE());
	CLLNode<IDInfo>* pNode = pUnit->getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pGroupUnit = ::getUnit(pNode->m_data);
		pNode = pUnit->getGroup()->nextUnitNode(pNode);
		if (pGroupUnit != NULL && pGroupUnit != pUnit && ww2ShipClass(pGroupUnit) != WW2SHIP_TRANSPORT
			&& kOwner.AI_ww2TaskForceIndex(pGroupUnit) >= 0)
		{
			return true;
		}
	}
	return false;
}

// build 27: a destroyer of the Kido Butai escorting a fast transport to its port, and a fast transport far from the
// port (waits for its escort, sails in with it, or after WW2_AI_KIDO_BUTAI_ESCORT_WAIT turns without one sails only
// through Japanese or unowned waters). Returns -1 if not concerned (the usual orders), else as AI_ww2TaskForceShipMove.
static int ww2KidoButaiEscortMove(CvUnit* pUnit, CvWW2TaskForce& kTF)
{
	CvPlayerAI& kOwner = GET_PLAYER(pUnit->getOwnerINLINE());
	CvPlot* pStaging = ww2IsFastTransport(pUnit) ? ww2FastTransportPort(kOwner, kTF) : ww2Plot(kTF.iStagingPlot);
	if (pStaging == NULL)
	{
		return -1;
	}
	std::map<int, int>& kEscorts = kOwner.AI_ww2KidoButaiEscorts();
	for (std::map<int, int>::iterator it = kEscorts.begin(); it != kEscorts.end(); ++it)
	{
		if (it->second != pUnit->getID())
		{
			continue;
		}
		CvUnit* pTransport = kOwner.getUnit(it->first);
		if (pTransport == NULL)
		{
			kEscorts.erase(it);
			return -1;
		}
		if (pTransport->atPlot(pStaging))
		{
			kEscorts.erase(it); // brought in
			return -1;
		}
		if (pTransport->atPlot(pUnit->plot()))
		{
			if (pTransport->getGroup() != pUnit->getGroup())
			{
				pTransport->joinGroup(pUnit->getGroup());
			}
			if (!pUnit->atPlot(pStaging) && pUnit->generatePath(pStaging, 0, true))
			{
				pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE());
				return 1;
			}
			return -1;
		}
		if (pUnit->generatePath(pTransport->plot(), 0, true))
		{
			pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pTransport->getX_INLINE(), pTransport->getY_INLINE());
			return 1;
		}
		kEscorts.erase(it); // no way to it: another destroyer may be given next turn
		return -1;
	}
	// build 27b: loaded ones too (a loaded one far away used to wait in port with no escort sent to it), but not one
	// that sails in a stack with warships of the task force
	if (!ww2IsFastTransport(pUnit) || pUnit->atPlot(pStaging) || ww2GroupHasTaskForceWarship(pUnit)
		|| plotDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE()) <= ww2Define("WW2_AI_KIDO_BUTAI_ESCORT_RANGE", 4))
	{
		return -1;
	}
	// build 31 (Tigran: "Ok Truk it is. Tell Brasil Maru going there right after initial task"): by Japanese waters at once,
	// without waiting for a destroyer, when such a way to Truk exists
	if (ww2KidoButaiToTruk(kOwner) && pUnit->generatePath(pStaging, MOVE_SAFE_TERRITORY, true))
	{
		pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE(), MOVE_SAFE_TERRITORY);
		return 1;
	}
	std::map<int, int>::iterator itMine = kEscorts.find(pUnit->getID());
	if (itMine != kEscorts.end())
	{
		CvUnit* pEscort = kOwner.getUnit(itMine->second);
		if (pEscort == NULL || kOwner.AI_ww2TaskForceIndex(pEscort) < 0)
		{
			kEscorts.erase(itMine);
			return -1;
		}
		if (pEscort->atPlot(pUnit->plot()))
		{
			if (pEscort->getGroup() != pUnit->getGroup())
			{
				pUnit->joinGroup(pEscort->getGroup());
				return 2;
			}
			if (pUnit->generatePath(pStaging, 0, true))
			{
				pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE());
				return 1;
			}
			return -1;
		}
		if (pUnit->plot()->isCity() && pUnit->plot()->getOwnerINLINE() == pUnit->getOwnerINLINE())
		{
			pUnit->getGroup()->pushMission(MISSION_SKIP); // in port: the escort comes for it
			return 1;
		}
		return -1; // at sea: to the nearest safe port first (the usual orders)
	}
	std::map<int, int>& kWaits = kOwner.AI_ww2KidoButaiWaitTurns();
	std::map<int, int>::iterator itWait = kWaits.find(pUnit->getID());
	if (itWait != kWaits.end() && GC.getGameINLINE().getGameTurn() - itWait->second >= ww2Define("WW2_AI_KIDO_BUTAI_ESCORT_WAIT", 4)
		&& pUnit->generatePath(pStaging, MOVE_SAFE_TERRITORY, true))
	{
		pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE(), MOVE_SAFE_TERRITORY);
		return 1;
	}
	return -1;
}

int CvUnitAI::AI_ww2TaskForceShipMove(CvWW2TaskForce& kTF)
{
	PROFILE_FUNC();

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvPlot* pStaging = (ww2IsFastTransport(this) && !ww2GroupHasTaskForceWarship(this)) ? ww2FastTransportPort(kOwner, kTF) : ww2Plot(kTF.iStagingPlot);
	CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
	CvPlot* pBombard = ww2Plot(kTF.iBombardPlot);
	int iTurn = GC.getGameINLINE().getGameTurn();
	bool bSub = (ww2ShipClass(this) == WW2SHIP_SUB);

	// non-members in the stack leave it
	if (getGroup()->getNumUnits() > 1)
	{
		std::vector<CvUnit*> apLeave;
		CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pGroupUnit = ::getUnit(pNode->m_data);
			pNode = getGroup()->nextUnitNode(pNode);
			if (pGroupUnit != NULL && pGroupUnit != this && kOwner.AI_ww2TaskForceIndex(pGroupUnit) < 0)
			{
				apLeave.push_back(pGroupUnit);
			}
		}
		for (size_t i = 0; i < apLeave.size(); i++)
		{
			apLeave[i]->joinGroup(NULL);
		}
	}

	if (bSub)
	{
		// submarines: the vanguard. They sail ahead to the target and attack what they can beat there.
		if (kTF.iState == WW2TF_FORMING || kTF.iState == WW2TF_RETURNING || pTarget == NULL)
		{
			if (pStaging != NULL && !atPlot(pStaging) && generatePath(pStaging, 0, true))
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE());
				return 1;
			}
			getGroup()->pushMission(MISSION_SKIP);
			return 1;
		}
		if (plotDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) <= 2)
		{
			if (AI_anyAttack(1, 60))
			{
				return 1;
			}
			getGroup()->pushMission(MISSION_SKIP);
			return 1;
		}
		if (pBombard != NULL && generatePath(pBombard, 0, true))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBombard->getX_INLINE(), pBombard->getY_INLINE());
			return 1;
		}
		return 0; // no way there: its own orders this turn
	}

	CvUnit* pFlag = (kTF.iFlagID >= 0) ? kOwner.getUnit(kTF.iFlagID) : NULL;

	if ((kTF.iFlags & WW2TF_FLAG_GUARD) && kTF.iState == WW2TF_SAILING)
	{
		return ww2GuardShipMove(this, kTF); // build 35: forming, it gathers in port as below
	}

	// build 27: the Kido Butai's escorts, and its fast transports on their way to its port
	int iState = kTF.iState;
	if (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI)
	{
		int iEscortMove = ww2KidoButaiEscortMove(this, kTF);
		if (iEscortMove >= 0)
		{
			return iEscortMove;
		}
		if ((ww2IsFastTransport(this) || (pStaging != NULL && atPlot(pStaging))) && iState != WW2TF_FORMING && iState != WW2TF_RETURNING
			&& (pFlag == NULL || pFlag->getGroup() != getGroup()))
		{
			iState = WW2TF_FORMING; // left behind when the stack sailed (or an escort back in port): to the port, it waits there
		}
	}

	switch (iState)
	{
	case WW2TF_FORMING:
		{
			if (pStaging == NULL)
			{
				break;
			}
			if (!atPlot(pStaging))
			{
				if (getDamage() * 100 > maxHitPoints() * 30 && plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
				{
					getGroup()->pushMission(MISSION_HEAL);
					return 1;
				}
				// build 26: a fast transport of the Kido Butai far from the port does not sail alone: it waits in the
				// nearest safe own port until the Kido Butai comes for it (ww2KidoButaiWaitingPort)
				if ((kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) && ww2IsFastTransport(this) && !ww2GroupHasTaskForceWarship(this) // build 27b
					&& plotDistance(getX_INLINE(), getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE()) > ww2Define("WW2_AI_KIDO_BUTAI_ESCORT_RANGE", 4))
				{
					if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() && kOwner.AI_getPlotDanger(plot(), 2, false) == 0)
					{
						getGroup()->pushMission(MISSION_SKIP);
						return 1;
					}
					// the nearest safe own port in its sea; a path is looked for to the three nearest at most
					std::vector<std::pair<int, CvCity*> > aPorts;
					int iCityLoop;
					for (CvCity* pLoopCity = kOwner.firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iCityLoop))
					{
						if (ww2CityOnWater(pLoopCity, ww2SeaArea(plot())) && kOwner.AI_getPlotDanger(pLoopCity->plot(), 2, false) == 0)
						{
							aPorts.push_back(std::make_pair(plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()), pLoopCity));
						}
					}
					std::sort(aPorts.begin(), aPorts.end());
					for (size_t k = 0; k < aPorts.size() && k < 3; k++)
					{
						CvPlot* pPort = aPorts[k].second->plot();
						if (generatePath(pPort, 0, true))
						{
							getGroup()->pushMission(MISSION_MOVE_TO, pPort->getX_INLINE(), pPort->getY_INLINE());
							return 1;
						}
					}
					// no safe port reachable: on to the staging port as before
				}
				if (generatePath(pStaging, 0, true))
				{
					getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE());
					return 1;
				}
				break;
			}
			if (pFlag != NULL && pFlag != this && pFlag->atPlot(pStaging) && pFlag->getGroup() != getGroup())
			{
				joinGroup(pFlag->getGroup());
				return 2;
			}
			getGroup()->pushMission(MISSION_SKIP);
			return 1;
		}

	case WW2TF_RETURNING:
		{
			if (pFlag != NULL && pFlag->getGroup() != getGroup())
			{
				// a straggler: on its own way home
			}
			if (pStaging != NULL && !atPlot(pStaging) && generatePath(pStaging, 0, true))
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pStaging->getX_INLINE(), pStaging->getY_INLINE());
				return 1;
			}
			getGroup()->pushMission(MISSION_SKIP);
			return 1;
		}

	case WW2TF_SAILING:
	case WW2TF_SOFTENING:
	case WW2TF_LANDING:
		{
			if (pTarget == NULL || pBombard == NULL)
			{
				break;
			}
			if (pFlag != NULL && pFlag->getGroup() != getGroup())
			{
				// a ship cut off from the stack: it rejoins if it is in the same tile, else it leaves the task force
				if (pFlag->atPlot(plot()))
				{
					joinGroup(pFlag->getGroup());
					return 2;
				}
				std::vector<int>::iterator it = std::find(kTF.aiMembers.begin(), kTF.aiMembers.end(), getID());
				if (it != kTF.aiMembers.end())
				{
					kTF.aiMembers.erase(it);
				}
				return 0;
			}
			bool bAtTarget = (stepDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) == 1);

			// an enemy ship next to the stack that it can surely beat (two attacks a turn at most)
			if (kTF.iAttackTurn != iTurn)
			{
				kTF.iAttackTurn = iTurn;
				kTF.iAttacks = 0;
			}
			if (kTF.iAttacks < 2)
			{
				for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
				{
					CvPlot* pAdjacent = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)iI);
					if (pAdjacent == NULL || !pAdjacent->isWater() || !pAdjacent->isVisibleEnemyUnit(getOwnerINLINE()))
					{
						continue;
					}
					if (getGroup()->AI_attackOdds(pAdjacent, true) >= ww2Define("WW2_AI_TF_ATTACK_ODDS", 70))
					{
						kTF.iAttacks++;
						getGroup()->pushMission(MISSION_MOVE_TO, pAdjacent->getX_INLINE(), pAdjacent->getY_INLINE(), MOVE_DIRECT_ATTACK);
						return 1;
					}
				}
			}

			if (!bAtTarget)
			{
				if (kTF.iState != WW2TF_SAILING)
				{
					kTF.iState = WW2TF_SAILING; // pushed away: sail back
				}
				if (ww2HasEnemyUnit(pBombard, getOwnerINLINE()))
				{
					int iBombard, iLanding;
					if (ww2PickApproach(kOwner, pTarget, getArea(), plot(), iBombard, iLanding))
					{
						kTF.iBombardPlot = iBombard;
						kTF.iLandingPlot = iLanding;
						pBombard = ww2Plot(iBombard);
					}
				}
				if (!atPlot(pBombard) && generatePath(pBombard, 0, true))
				{
					getGroup()->pushMission(MISSION_MOVE_TO, pBombard->getX_INLINE(), pBombard->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pTarget);
					return 1;
				}
				kTF.iIdleTurns++;
				getGroup()->pushMission(MISSION_SKIP);
				return 1;
			}

			// next to the target
			if (kTF.iState == WW2TF_SAILING)
			{
				kTF.iState = WW2TF_SOFTENING;
				kTF.iStateTurn = iTurn;
				kTF.iIdleTurns = 0;
				CvString szText;
				szText.Format("arrived at %s, %d defenders seen, defense %d: bombardment starts, troops wait aboard",
					ww2CityText(pTarget).GetCString(), ww2SeenDefenders(pTarget, getTeam()), pTarget->getPlotCity()->getDefenseModifier(false));
				kOwner.AI_ww2TaskForceLog(kTF, szText);
				if (kTF.iLandingPlot >= 0)
				{
					CvPlot* pLanding = ww2Plot(kTF.iLandingPlot);
					if (pLanding == NULL || stepDistance(getX_INLINE(), getY_INLINE(), pLanding->getX_INLINE(), pLanding->getY_INLINE()) != 1)
					{
						kTF.iLandingPlot = -1;
					}
				}
				if (kTF.iLandingPlot < 0)
				{
					int iBombard, iLanding;
					if (ww2PickApproach(kOwner, pTarget, getArea(), plot(), iBombard, iLanding) && iBombard == ww2PlotIndex(plot()))
					{
						kTF.iLandingPlot = iLanding;
					}
				}
			}

			// every ship that can fires at the target (city defense first, then the defenders)
			CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
			while (pNode != NULL)
			{
				CvUnit* pGroupUnit = ::getUnit(pNode->m_data);
				pNode = getGroup()->nextUnitNode(pNode);
				if (pGroupUnit != NULL && pGroupUnit->canMove() && pGroupUnit->canBombardAtRanged(pGroupUnit->plot(), pTarget->getX_INLINE(), pTarget->getY_INLINE()))
				{
					if (kTF.iLastSoftenTurn != iTurn)
					{
						kTF.iLastSoftenTurn = iTurn;
						kTF.iSoftenTurns++;
					}
					getGroup()->pushMission(MISSION_RBOMBARD, pTarget->getX_INLINE(), pTarget->getY_INLINE());
					if (getGroup()->readyToMove() && pGroupUnit->canMove() && pGroupUnit->canBombardAtRanged(pGroupUnit->plot(), pTarget->getX_INLINE(), pTarget->getY_INLINE()))
					{
						break; // the mission fired nothing: fall through, no loop
					}
					return 1;
				}
			}
			if (kTF.iState == WW2TF_SOFTENING && kTF.iLastSoftenTurn != iTurn)
			{
				// nothing could fire (no bombard ships left): the planes still count as softening
				kTF.iLastSoftenTurn = iTurn;
				kTF.iSoftenTurns++;
			}

			if (kTF.iState == WW2TF_LANDING)
			{
				AI_ww2TaskForceLand(kTF);
			}
			getGroup()->pushMission(MISSION_SKIP);
			return 1;
		}

	default:
		break;
	}
	return 0;
}

// the landing: Marines attack from the ships, the other troops go ashore next to the target. Run by the stack.
bool CvUnitAI::AI_ww2TaskForceLand(CvWW2TaskForce& kTF)
{
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
	CvPlot* pLanding = ww2Plot(kTF.iLandingPlot);
	if (pTarget == NULL || pTarget->getPlotCity() == NULL)
	{
		return false;
	}
	if (pLanding != NULL && (ww2HasEnemyUnit(pLanding, getOwnerINLINE()) || stepDistance(getX_INLINE(), getY_INLINE(), pLanding->getX_INLINE(), pLanding->getY_INLINE()) != 1))
	{
		pLanding = NULL;
	}
	int iDefenders = std::max(0, ww2SeenDefenders(pTarget, getTeam()));
	std::vector<CvUnit*> apCargo;
	CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pGroupUnit = ::getUnit(pNode->m_data);
		pNode = getGroup()->nextUnitNode(pNode);
		if (pGroupUnit != NULL && pGroupUnit->hasCargo() && ww2ShipClass(pGroupUnit) == WW2SHIP_TRANSPORT)
		{
			std::vector<CvUnit*> aCargo;
			pGroupUnit->getCargoUnits(aCargo);
			apCargo.insert(apCargo.end(), aCargo.begin(), aCargo.end());
		}
	}
	int iAttacked = 0;
	int iLanded = 0;
	int iEntered = 0; // build 35: troops that walked into the emptied city from the ships
	int iAboard = (int)apCargo.size();
	// build 30 (Tigran, 21 Dec 2026: "can we encourage MacArthur joining task force on board of transport?"): with him
	// aboard this stack, as many non-Amphibious troops as he has moves left attack straight from the ships too (his leap:
	// no landing penalty, 1 of his moves each, CvUnit::resolveCombat), instead of going ashore next to the target first
	int iWW2MacMoves = 0;
	CvUnit* pWW2Mac = getWW2MacArthur();
	if (pWW2Mac != NULL && pWW2Mac->isCargo() && pWW2Mac->plot() == plot() && pWW2Mac->getTeam() == getTeam())
	{
		iWW2MacMoves = pWW2Mac->movesLeft() / GC.getMOVE_DENOMINATOR();
		iAboard--;
	}
	for (size_t i = 0; i < apCargo.size(); i++)
	{
		CvUnit* pTroop = apCargo[i];
		if (pTroop == NULL || pTroop->getDomainType() != DOMAIN_LAND || !pTroop->canMove() || !pTroop->isCargo())
		{
			continue;
		}
		if (pTroop->getUnitType() == getWW2MacArthurType())
		{
			continue; // build 30: he does not land with the troops (CvUnitAI::AI_ww2MacArthurMove takes him ashore once the city is taken)
		}
		if (pTarget->getPlotCity() == NULL || !atWar(pTarget->getTeam(), getTeam()))
		{
			break; // taken
		}
		if (pTroop->getGroup()->getNumUnits() > 1)
		{
			pTroop->joinGroup(NULL);
		}
		// build 35 (Guadalcanal): the bombardment left no defender in the city, so the troops walk in from the ships and
		// do not use the landing tile beside it (before, all of them went ashore there and took the city a turn later,
		// in 2 of 5 autorun games, a turn in which a player can put a new defender in)
		if (ww2SeenDefenders(pTarget, getTeam()) == 0 && ww2EnterOpenCity(pTroop, pTarget))
		{
			iEntered++;
			continue;
		}
		bool bFromShip = pTroop->isAmphib() || pLanding == NULL;
		bool bWW2Leap = false;
		if (!bFromShip && iWW2MacMoves > 0)
		{
			bFromShip = true; // build 30: MacArthur's leap
			bWW2Leap = true;
		}
		if (bFromShip)
		{
			int iOdds = pTroop->AI_attackOdds(pTarget, true);
			int iNeeded = (iDefenders <= 1) ? 25 : 50;
			// build 35 (Ulithi, then Guadalcanal): an empty city is entered above (ww2EnterOpenCity), here only a defended one is attacked
			if (iOdds >= iNeeded && pTroop->canMoveInto(pTarget, true))
			{
				pTroop->getGroup()->pushMission(MISSION_MOVE_TO, pTarget->getX_INLINE(), pTarget->getY_INLINE(), MOVE_DIRECT_ATTACK);
				iAttacked++;
				if (bWW2Leap)
				{
					iWW2MacMoves--;
				}
			}
			else if (bWW2Leap && pLanding != NULL && pTroop->canMoveInto(pLanding))
			{
				pTroop->getGroup()->pushMission(MISSION_MOVE_TO, pLanding->getX_INLINE(), pLanding->getY_INLINE()); // odds too low: ashore as before
				iLanded++;
			}
		}
		else if (pTroop->canMoveInto(pLanding))
		{
			pTroop->getGroup()->pushMission(MISSION_MOVE_TO, pLanding->getX_INLINE(), pLanding->getY_INLINE());
			iLanded++;
		}
	}
	if (iAttacked + iLanded + iEntered > 0)
	{
		CvString szText;
		szText.Format("%d of %d troops land at %s, %d attack %s from the ships, %d walk in from the ships (no defender left) (defenders seen before: %d, defense %d)",
			iLanded, iAboard, (pLanding != NULL) ? ww2CityText(pLanding).GetCString() : "-", iAttacked, ww2CityText(pTarget).GetCString(),
			iEntered, iDefenders, (pTarget->getPlotCity() != NULL) ? pTarget->getPlotCity()->getDefenseModifier(false) : 0);
		kOwner.AI_ww2TaskForceLog(kTF, szText);
	}
	return iAttacked + iLanded + iEntered > 0;
}

// carrier planes of a task force: 1-2 fighters patrol over the stack, the rest strike the target
// build 25: fighters on patrol over a task force's stack
static int ww2CountPatrolling(const CvUnit* pUnit)
{
	int iPatrolling = 0;
	CLLNode<IDInfo>* pNode = pUnit->plot()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pUnit->plot()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == pUnit->getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_AIR
			&& pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
		{
			iPatrolling++;
		}
	}
	return iPatrolling;
}

bool CvUnitAI::AI_ww2TaskForceAirMove(CvWW2TaskForce& kTF)
{
	// build 25 (Tigran: "always keeping at least 4 zeros on intercept"): the Kido Butai keeps four fighters on
	// patrol at the target and within 6 tiles of it; other task forces two
	bool bKidoButai = (kTF.iFlags & WW2TF_FLAG_KIDO_BUTAI) != 0;
	int iPatrolWanted = bKidoButai ? 4 : 2;
	if ((kTF.iFlags & WW2TF_FLAG_GUARD) && kTF.iState == WW2TF_SAILING)
	{
		// build 35: two fighters patrol over the fleet, the other planes strike the enemy fleet near Midway once in range
		if (ww2IsInterceptor(this) && canAirPatrol(plot()) && getDamage() * 2 < maxHitPoints() && ww2CountPatrolling(this) < iPatrolWanted)
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return true;
		}
		if (!ww2GuardStrike(this, ww2GuardEnemy(GET_PLAYER(getOwnerINLINE()), plot())))
		{
			getGroup()->pushMission(MISSION_SKIP); // the ships launch it again once they are closer (ww2GuardShipMove)
		}
		return true;
	}
	if (kTF.iState != WW2TF_SOFTENING && kTF.iState != WW2TF_LANDING)
	{
		CvPlot* pGoal = ww2Plot(kTF.iTargetPlot);
		if (bKidoButai && kTF.iState == WW2TF_SAILING && pGoal != NULL && ww2IsInterceptor(this) && canAirPatrol(plot())
			&& getDamage() * 2 < maxHitPoints() && plotDistance(getX_INLINE(), getY_INLINE(), pGoal->getX_INLINE(), pGoal->getY_INLINE()) <= 6
			&& ww2CountPatrolling(this) < iPatrolWanted)
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return true;
		}
		// at sea or in port: stay aboard, unless an enemy is in the air nearby (a fighter patrols)
		if (kTF.iState == WW2TF_SAILING && ww2IsInterceptor(this) && canAirPatrol(plot()) && getDamage() * 2 < maxHitPoints()
			&& GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3, false) > 0)
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
	CvUnit* pCarrier = getTransportUnit();
	if (pTarget == NULL || pCarrier == NULL || stepDistance(pCarrier->getX_INLINE(), pCarrier->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) > 1)
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	if (getDamage() * 2 >= maxHitPoints())
	{
		getGroup()->pushMission(MISSION_SKIP); // repairs aboard
		return true;
	}
	if (ww2IsInterceptor(this))
	{
		// two fighters per stack on patrol (build 25: four for the Kido Butai)
		if (ww2CountPatrolling(this) < iPatrolWanted && canAirPatrol(plot()))
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return true;
		}
	}
	if (canMoveInto(pTarget, true))
	{
		CvUnit* pDefender = pTarget->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
		if (pDefender != NULL) // build 35: getBestDefender already passes over units this plane cannot hurt (no air combat limit)
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pTarget->getX_INLINE(), pTarget->getY_INLINE());
			return true;
		}
	}
	if (getWW2DefenseRaidCut(pTarget) > 0) // build 35: Airbomb Defenses; the general airbomb only rolls for population
	{
		getGroup()->pushMission(MISSION_AIRBOMB1, pTarget->getX_INLINE(), pTarget->getY_INLINE());
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

// a transport outside the task forces with troops aboard takes them to a forming task force that is short of troops
bool CvUnitAI::AI_ww2FerryToTaskForce()
{
	if (AI_getUnitAIType() != UNITAI_ASSAULT_SEA || !hasCargo() || ww2ShipClass(this) != WW2SHIP_TRANSPORT)
	{
		return false;
	}
	CvCity* pPort = GET_PLAYER(getOwnerINLINE()).AI_ww2TaskForceTroopPort(area());
	if (pPort == NULL)
	{
		return false;
	}
	// only landing troops are ferried
	std::vector<CvUnit*> aCargo;
	getCargoUnits(aCargo);
	int iTroops = 0;
	for (size_t i = 0; i < aCargo.size(); i++)
	{
		if (ww2IsLandingTroop(aCargo[i]))
		{
			iTroops++;
		}
	}
	if (iTroops == 0)
	{
		return false;
	}
	if (atPlot(pPort->plot()))
	{
		for (size_t i = 0; i < aCargo.size(); i++)
		{
			if (ww2IsLandingTroop(aCargo[i]))
			{
				aCargo[i]->setTransportUnit(NULL);
				aCargo[i]->getGroup()->pushMission(MISSION_SKIP);
			}
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	int iPathTurns;
	if (generatePath(pPort->plot(), 0, true, &iPathTurns) && iPathTurns <= 12)
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pPort->getX_INLINE(), pPort->getY_INLINE());
		return true;
	}
	return false;
}

// land troops: those ashore next to a task force's target attack when the odds allow; idle landing troops near a
// forming task force's port walk there
bool CvUnitAI::AI_ww2TaskForceTroopMove()
{
	if (!ww2IsLandingTroop(this) || isCargo())
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (ww2GuardKeeps(kOwner, plot()))
	{
		getGroup()->pushMission(isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP); // build 35: they board no ship until the battle is over
		return true;
	}
	for (int i = 0; i < kOwner.AI_ww2NumTaskForces(); i++)
	{
		const CvWW2TaskForce& kTF = *kOwner.AI_ww2TaskForceAt(i);
		if (kTF.iState != WW2TF_LANDING && kTF.iState != WW2TF_SOFTENING)
		{
			continue;
		}
		CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
		if (pTarget == NULL || pTarget->getPlotCity() == NULL || !atWar(pTarget->getTeam(), getTeam()))
		{
			continue;
		}
		if (stepDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) != 1)
		{
			continue;
		}
		// build 35 (Guadalcanal): ashore next to a city with no defender left, walk in (an attack order needs a defender,
		// so before, troops beside an emptied city held the beach)
		if (ww2SeenDefenders(pTarget, getTeam()) == 0 && ww2EnterOpenCity(this, pTarget))
		{
			return true;
		}
		// ashore next to the target: attack with fair odds, or with lower odds when the landed troops outnumber
		// the defenders two to one; else hold the beach
		int iDefenders = std::max(1, ww2SeenDefenders(pTarget, getTeam()));
		int iOurs = 0;
		CLLNode<IDInfo>* pNode = plot()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = plot()->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canFight())
			{
				iOurs++;
			}
		}
		int iOdds = AI_attackOdds(pTarget, true);
		int iNeeded = (iOurs >= 2 * iDefenders) ? 25 : 45;
		if (iOdds >= iNeeded && canMoveInto(pTarget, true))
		{
			if (getGroup()->getNumUnits() > 1)
			{
				joinGroup(NULL);
			}
			getGroup()->pushMission(MISSION_MOVE_TO, pTarget->getX_INLINE(), pTarget->getY_INLINE(), MOVE_DIRECT_ATTACK);
			return true;
		}
		getGroup()->pushMission(isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP);
		return true;
	}

	// walk to a forming task force's port on the same land, if it is short of troops and close
	CvCity* pPort = kOwner.AI_ww2TaskForceTroopPort();
	if (((pPort != NULL && atPlot(pPort->plot())) || kOwner.AI_ww2PortKeepsTroops(plot())) && kOwner.AI_getPlotDanger(plot(), 2, false) == 0)
	{
		// in the port: wait there to board the task force (it loads troops at the start of each turn)
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	if (pPort == NULL || pPort->getArea() != getArea() || atPlot(pPort->plot()))
	{
		return false;
	}
	if (plotDistance(getX_INLINE(), getY_INLINE(), pPort->getX_INLINE(), pPort->getY_INLINE()) > 10 || getGroup()->headMissionQueueNode() != NULL)
	{
		return false;
	}
	AreaAITypes eAreaAI = area()->getAreaAIType(getTeam());
	if (eAreaAI == AREAAI_OFFENSIVE || eAreaAI == AREAAI_DEFENSIVE || eAreaAI == AREAAI_MASSING)
	{
		return false; // a land war here: the troops are needed here
	}
	if (plot()->isCity() && (kOwner.AI_getPlotDanger(plot(), 2, false) > 0 || !plot()->getPlotCity()->AI_isDefended(-1)))
	{
		return false;
	}
	// only a group made of landing troops goes
	CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = getGroup()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && !ww2IsLandingTroop(pLoopUnit))
		{
			return false;
		}
	}
	int iPathTurns;
	if (generatePath(pPort->plot(), 0, true, &iPathTurns) && iPathTurns <= 4)
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pPort->getX_INLINE(), pPort->getY_INLINE());
		return true;
	}
	return false;
}

// build 31: the troops that rally at an Air Transport city: landing troops and artillery
static bool ww2IsRallyTroop(const CvUnit* pUnit)
{
	return ww2IsLandingTroop(pUnit) || (pUnit->getDomainType() == DOMAIN_LAND && pUnit->canFight() && pUnit->AI_getUnitAIType() == UNITAI_COLLATERAL);
}

// WWII in the Pacific+ (Tigranes, build 31): idle attack troops and guns in a quiet own city walk to the Air Transport
// city on their land (AI_ww2AirliftCityFor), until WW2_AI_RALLY_CAP of them are there or on the way. The city they leave
// keeps at least 2 defenders and what the AI wants there. A group goes together when it fits under the cap, else its
// first unit goes alone. Cost: only for such units standing in a city, one pass over the nation's groups.
bool CvUnitAI::AI_ww2RallyToAirlift()
{
	if (isHuman() || isBarbarian() || isCargo() || !ww2IsRallyTroop(this)
		|| (GC.getGameINLINE().getGameTurn() < ww2Define("WW2_AI_RALLY_FIRST_TURN", 34) && !GET_PLAYER(getOwnerINLINE()).AI_ww2WantedAtMidway(this)
			&& (!ww2IsLandingTroop(this) || GET_PLAYER(getOwnerINLINE()).AI_ww2FirstTargetHub() == NULL)))
	{
		return false;
	}
	CvCity* pHere = plot()->getPlotCity();
	if (pHere == NULL || pHere->getOwnerINLINE() != getOwnerINLINE() || pHere->getMaxAirlift() > 0 || getGroup()->headMissionQueueNode() != NULL)
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pAirliftCity = kOwner.AI_ww2AirliftCityFor(this);
	if (pAirliftCity == NULL || kOwner.AI_ww2HoldCity() == pHere)
	{
		return false;
	}
	// a task force loads here, or wants troops in a port on this land: that comes first
	for (int i = 0; i < kOwner.AI_ww2NumTaskForces(); i++)
	{
		if (kOwner.AI_ww2TaskForceAt(i)->iStagingPlot == ww2PlotIndex(plot()))
		{
			return false;
		}
	}
	CvCity* pPort = kOwner.AI_ww2TaskForceTroopPort();
	if (pPort != NULL && pPort != pAirliftCity && pPort->getArea() == getArea())
	{
		return false;
	}
	if (!pHere->AI_isDefended(0) || kOwner.AI_getPlotDanger(plot(), 2, false) > 0)
	{
		return false;
	}

	// troops there and on the way
	int iThere = kOwner.AI_plotTargetMissionAIs(pAirliftCity->plot(), MISSIONAI_GROUP, getGroup());
	CLLNode<IDInfo>* pNode = pAirliftCity->plot()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pAirliftCity->plot()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getOwnerINLINE() && !pLoopUnit->isCargo() && ww2IsRallyTroop(pLoopUnit))
		{
			iThere++;
		}
	}
	int iRoom = ww2Define("WW2_AI_RALLY_CAP", 16) - iThere;
	// build 35: a quiet US mainland city keeps 1 while troops are wanted for Guadalcanal; with 2 a new tank beside the city's
	// one infantry unit never left
	bool bFirstTarget = (ww2IsLandingTroop(this) && kOwner.AI_ww2IsUSMainland(pHere) && kOwner.AI_ww2FirstTargetHub() != NULL);
	int iSpare = plot()->getNumDefenders(getOwnerINLINE()) - (bFirstTarget ? 1 : 2);
	if (iRoom <= 0 || iSpare <= 0)
	{
		return false;
	}
	int iMoving = getGroup()->getNumUnits();
	bool bWhole = (iMoving <= iRoom && iMoving <= iSpare);
	pNode = getGroup()->headUnitNode();
	while (pNode != NULL && bWhole)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = getGroup()->nextUnitNode(pNode);
		if (pLoopUnit != NULL && !ww2IsRallyTroop(pLoopUnit))
		{
			bWhole = false;
		}
	}
	int iPathTurns;
	if (!generatePath(pAirliftCity->plot(), 0, true, &iPathTurns))
	{
		return false;
	}
	if (!bWhole && iMoving > 1)
	{
		joinGroup(NULL);
		iMoving = 1;
	}
	CvString szLine;
	szLine.Format("turn %d player %d: %d unit(s), first %S, walk from %s to %s, %d turns; %d there or on the way before\n",
		GC.getGameINLINE().getGameTurn(), (int)getOwnerINLINE(), iMoving, CvWString(getName()).GetCString(),
		ww2CityText(plot()).GetCString(), ww2CityText(pAirliftCity->plot()).GetCString(), iPathTurns, iThere);
	gDLL->logMsg("WW2_Rally.log", szLine);
	getGroup()->pushMission(MISSION_MOVE_TO, pAirliftCity->getX_INLINE(), pAirliftCity->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pAirliftCity->plot());
	return true;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 27d): the AI US Pearl Harbor hub. Tigran: "Pacific is very big. We need to
// somehow put in the mind of AI to clearly distinguish the space between Pearl Harbor and San Francisco and Pearl
// Harbor and the rest ... some troops should never go from the Pearl Harbor all the way to Tokyo. They should only be
// on the shuttle duty"; "Pearl Harbor is a good midpoint ... let's just settle on that"; "dedicate the transports to
// the shuttle duty, and Liberty ships can be maybe a couple of them can be on the shuttle duty, but the rest need to be
// kept in a task group"; "just keep those transports ... east of the Pearl Harbor".
// While the AI US holds the hub WW2_AI_US_HUB (Pearl Harbor):
// - shuttles: every UNIT_TRANSPORT (the older ships America starts with) and the WW2_AI_US_SHUTTLE_LIBERTY (2) Liberty
//   ships with the lowest unit ids that are in no task force. A shuttle loads landing troops in a mainland port
//   (the capital's landmass), leaving the city one land defender, sails to the hub when full or after
//   WW2_AI_US_SHUTTLE_WAIT (2) turns with troops aboard, unloads them there and sails back to the mainland port with
//   the most landing troops waiting. It never sails west of the hub, never joins a strike or a task force.
// - front ships: every other Liberty ship. One in a mainland port (a new ship) sails to the hub; invasion staging
//   ports, task force ports and pick-ups never use a mainland port, so they are based at the hub and further west.
// If the hub is lost, all of this is off and the build 27 rules apply. Cost: one pass over the US units a turn to
// count the Liberty ships; a shuttle looks at the units of the few mainland ports when it chooses one. Every
// shuttle decision pushes a move or a skip, so it cannot loop (and the build 27d loop guard stays as the net).
// ------------------------------------------------------------------------------------------------------------------

static int ww2IdleLandingTroops(const CvPlot* pPlot, PlayerTypes ePlayer); // below
static void ww2BeachheadLog(const CvUnit* pUnit, const CvCity* pFrom, const CvCity* pTo, int iTroops, const CvWString& szFront); // build 30, below

CvCity* CvPlayerAI::AI_ww2USHub() const
{
	if (isHuman() || !AI_isWW2America())
	{
		return NULL;
	}
	static int s_iHubPlot = -2; // read once: the define does not change during a game
	if (s_iHubPlot == -2)
	{
		s_iHubPlot = ww2DefinePlot("WW2_AI_US_HUB");
	}
	CvPlot* pHub = ww2Plot(s_iHubPlot);
	CvCity* pCity = (pHub != NULL) ? pHub->getPlotCity() : NULL;
	if (pCity == NULL || pCity->getOwnerINLINE() != getID())
	{
		return NULL;
	}
	return pCity;
}

bool CvPlayerAI::AI_ww2IsUSMainland(const CvCity* pCity) const
{
	if (pCity == NULL || pCity->getOwnerINLINE() != getID())
	{
		return false;
	}
	CvCity* pHub = AI_ww2USHub();
	CvCity* pCapital = getCapitalCity();
	if (pHub == NULL || pCapital == NULL || pCity == pHub || pCapital->area() == pHub->area())
	{
		return false;
	}
	return (pCity->area() == pCapital->area());
}

// build 31: true while Japan holds a surrender city that no US task force is after (or one still forms for it) and the
// US may have a second task force. In the 22 Dec 2026 game Midway stayed Japanese from turn 38 on: 34 US warships were
// free, but every Liberty ship outside the first task force was a shuttle, so no second one could form.
static bool ww2USNeedsAssaultShips(const CvPlayerAI& kPlayer)
{
	if (GC.getGameINLINE().getGameTurn() < ww2Define("WW2_AI_TF_SECOND_TURN", 48))
	{
		return false;
	}
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iP);
		if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), kPlayer.getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pCity = kEnemy.firstCity(&iLoop); pCity != NULL; pCity = kEnemy.nextCity(&iLoop))
		{
			if (!ww2IsSurrenderTarget(kPlayer, pCity) || !pCity->plot()->isRevealed(kPlayer.getTeam(), false) || !pCity->plot()->isCoastalLand())
			{
				continue;
			}
			bool bTaken = false;
			for (int i = 0; i < kPlayer.AI_ww2NumTaskForces() && !bTaken; i++)
			{
				const CvWW2TaskForce* pTF = kPlayer.AI_ww2TaskForceAt(i);
				bTaken = (pTF->iTargetPlot == ww2PlotIndex(pCity->plot()) && pTF->iState != WW2TF_FORMING);
			}
			if (!bTaken)
			{
				return true;
			}
		}
	}
	return false;
}

// build 32 (Tigran, 23 Dec 2026): how many Liberty ships the AI US still keeps free of shuttle runs for its task force
// against a first target (Guadalcanal). In the game of 23 Dec every US check from turn 23 to at least 41 found 8 to 29
// free warships but no free transport, because the first five Liberty ships all became shuttles. The rule holds while an enemy
// has the city, less the transports already in the task force formed for it, and ends when that force has sailed or on
// turn WW2_AI_US_FIRST_LIBERTY_UNTIL.
// The ships are also kept before that, from the first turn to WW2_AI_US_FIRST_LIBERTY_BEFORE, while no enemy has ever held
// the city: Japan took Guadalcanal on turn 23, a turn after both had left for San Francisco empty (game of 23 Dec).
static int ww2USFirstTargetShips(const CvPlayerAI& kPlayer)
{
	int iWanted = GC.getDefineINT("WW2_AI_US_FIRST_LIBERTY");
	if (iWanted <= 0 || GC.getGameINLINE().getGameTurn() >= GC.getDefineINT("WW2_AI_US_FIRST_LIBERTY_UNTIL"))
	{
		return 0;
	}
	bool bEnemyHolds = ww2EnemyHoldsUSFirstTarget(kPlayer);
	bool bNotYetTaken = false;
	if (!bEnemyHolds && GC.getGameINLINE().getGameTurn() < GC.getDefineINT("WW2_AI_US_FIRST_LIBERTY_BEFORE"))
	{
		for (int iP = 0; iP < MAX_CIV_PLAYERS && !bNotYetTaken; iP++)
		{
			CvPlayer& kHolder = GET_PLAYER((PlayerTypes)iP);
			if (!kHolder.isAlive() || atWar(kHolder.getTeam(), kPlayer.getTeam()))
			{
				continue;
			}
			int iLoop;
			for (CvCity* pCity = kHolder.firstCity(&iLoop); pCity != NULL && !bNotYetTaken; pCity = kHolder.nextCity(&iLoop))
			{
				if (ww2USFirstTarget(kPlayer, ww2PlotIndex(pCity->plot())) < 0)
				{
					continue;
				}
				bNotYetTaken = true;
				for (int iE = 0; iE < MAX_CIV_PLAYERS; iE++)
				{
					if (pCity->isEverOwned((PlayerTypes)iE) && atWar(GET_PLAYER((PlayerTypes)iE).getTeam(), kPlayer.getTeam()))
					{
						bNotYetTaken = false; // taken and won back: done
					}
				}
			}
		}
	}
	if (!bEnemyHolds && !bNotYetTaken)
	{
		return 0;
	}
	for (int i = 0; i < kPlayer.AI_ww2NumTaskForces(); i++)
	{
		const CvWW2TaskForce* pTF = kPlayer.AI_ww2TaskForceAt(i);
		bool bGuard = (pTF->iFlags & WW2TF_FLAG_GUARD) != 0; // build 35: it borrows them, no other ships are kept back meanwhile
		if (!bGuard && ww2USFirstTarget(kPlayer, pTF->iTargetPlot) < 0)
		{
			continue;
		}
		if (!bGuard && pTF->iState != WW2TF_FORMING)
		{
			return 0;
		}
		for (size_t k = 0; k < pTF->aiMembers.size(); k++)
		{
			const CvUnit* pMember = kPlayer.getUnit(pTF->aiMembers[k]);
			if (pMember != NULL && ww2ShipClass(pMember) == WW2SHIP_TRANSPORT)
			{
				iWanted--;
			}
		}
	}
	return std::max(0, iWanted);
}

int CvPlayerAI::AI_ww2USTransportRole(const CvUnit* pUnit) const
{
	if (pUnit == NULL || pUnit->getOwnerINLINE() != getID() || pUnit->getDomainType() != DOMAIN_SEA
		|| pUnit->AI_getUnitAIType() != UNITAI_ASSAULT_SEA || ww2ShipClass(pUnit) != WW2SHIP_TRANSPORT)
	{
		return 0;
	}
	if (AI_ww2USHub() == NULL || AI_ww2TaskForceIndex(pUnit) >= 0 || AI_ww2IsFerryShip(pUnit)) // build 34: the Saipan ferry is in no pool
	{
		return 0;
	}
	static int s_iTransport = -2;
	static int s_iLiberty = -2;
	if (s_iTransport == -2)
	{
		s_iTransport = GC.getInfoTypeForString("UNIT_TRANSPORT", true);
		s_iLiberty = GC.getInfoTypeForString("UNIT_LIBERTY_SHIP", true);
	}
	if (pUnit->getUnitType() == (UnitTypes)s_iTransport)
	{
		return 1;
	}
	if (pUnit->getUnitType() != (UnitTypes)s_iLiberty)
	{
		return 0;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2ShuttleTurn != iTurn)
	{
		m_iWW2ShuttleTurn = iTurn;
		std::vector<int> aiLiberty;
		int iLoop;
		for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
		{
			if (pLoopUnit->getUnitType() == (UnitTypes)s_iLiberty && pLoopUnit->AI_getUnitAIType() == UNITAI_ASSAULT_SEA
				&& AI_ww2TaskForceIndex(pLoopUnit) < 0 && !AI_ww2IsFerryShip(pLoopUnit))
			{
				aiLiberty.push_back(pLoopUnit->getID());
			}
		}
		std::sort(aiLiberty.begin(), aiLiberty.end());
		// build 32: the oldest ones (the two that start at Pearl Harbor) stay free for Guadalcanal, so a new ship never
		// takes their place; the shuttle counts below see only the rest
		int iFirst = std::min((int)aiLiberty.size(), ww2USFirstTargetShips(*this));
		m_aiWW2FirstLiberty.assign(aiLiberty.begin(), aiLiberty.begin() + iFirst); // they wait at the hub (AI_ww2USShuttleMove)
		if (iFirst > 0)
		{
			CvString szLine;
			szLine.Format("turn %d shuttles: %d of %d Liberty ships kept free for the first task force target\n", iTurn, iFirst, (int)aiLiberty.size());
			gDLL->logMsg("WW2_Transports.log", szLine);
			aiLiberty.erase(aiLiberty.begin(), aiLiberty.begin() + iFirst);
		}
		int iShuttles = std::max(0, GC.getDefineINT("WW2_AI_US_SHUTTLE_LIBERTY")); // 0 allowed: no Liberty ship shuttles
		// build 28: the next WW2_AI_US_FORWARD_LIBERTY (3) ids run the forward shuttle, hub <-> front staging port
		int iForward = std::max(0, GC.getDefineINT("WW2_AI_US_FORWARD_LIBERTY"));
		// build 31: the last WW2_AI_US_ASSAULT_LIBERTY (3) ids stay free for a task force against a surrender city; one
		// forward shuttle always runs
		int iReserve = ww2USNeedsAssaultShips(*this) ? std::max(0, GC.getDefineINT("WW2_AI_US_ASSAULT_LIBERTY")) : 0;
		if (iReserve > 0)
		{
			iForward = std::min(iForward, std::max(1, (int)aiLiberty.size() - iShuttles - iReserve));
		}
		// build 30: more mainland shuttles while landing troops pile up on the West Coast. Build 30 game 2: 103 US units
		// waited in San Francisco for 52 turns while the 2 Liberty shuttles made 26 trips in 100 turns and front Liberty
		// ships sat empty. One more shuttle for every WW2_AI_US_SHUTTLE_TROOPS_PER_SHIP (8) landing troops waiting in
		// mainland ports beyond the first 16, up to WW2_AI_US_SHUTTLE_LIBERTY_MAX (6), and always leaving the forward
		// shuttles (build 31: no longer 2 front ships too; they waited empty while San Francisco held 59 units). Cost: once a turn, a count of the units on the mainland ports' tiles.
		CvCity* pHubCity = AI_ww2USHub();
		int iMaxShuttles = std::max(iShuttles, GC.getDefineINT("WW2_AI_US_SHUTTLE_LIBERTY_MAX"));
		int iExtra = 0;
		if (pHubCity != NULL && iMaxShuttles > iShuttles)
		{
			int iMainlandTroops = 0;
			int iCityLoop;
			for (CvCity* pLoopCity = firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = nextCity(&iCityLoop))
			{
				if (AI_ww2IsUSMainland(pLoopCity) && pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
				{
					iMainlandTroops += ww2IdleLandingTroops(pLoopCity->plot(), getID());
				}
			}
			int iPerShip = std::max(1, GC.getDefineINT("WW2_AI_US_SHUTTLE_TROOPS_PER_SHIP"));
			iExtra = std::max(0, (iMainlandTroops - 16) / iPerShip);
			int iRoom = std::max(0, (int)aiLiberty.size() - iShuttles - iForward - iReserve);
			iExtra = std::min(iExtra, std::min(iRoom, iMaxShuttles - iShuttles));
			if (iExtra > 0)
			{
				CvString szLine;
				szLine.Format("turn %d shuttles: %d Liberty ships on mainland shuttle duty (%d landing troops wait in mainland ports)\n", iTurn, iShuttles + iExtra, iMainlandTroops);
				gDLL->logMsg("WW2_Transports.log", szLine);
			}
		}
		// build 36: the hub is the bottleneck, not the mainland. In the game of 28 Dec 2026 28 to 46 US units sat in PEARL
		// HARBOR from T102 on: the mainland shuttles kept filling it while nine forward trips in 56 turns took two units each.
		// From WW2_AI_US_HUB_TROOPS (24) landing troops waiting at the hub, the Liberty ships stop bringing more (the old
		// Transports still do), the regular mainland shuttles run forward too, and so does one more free Liberty ship for
		// every WW2_AI_US_SHUTTLE_TROOPS_PER_SHIP (8) troops beyond that. The assault reserve is never touched.
		int iHubLimit = GC.getDefineINT("WW2_AI_US_HUB_TROOPS");
		int iHubTroops = (pHubCity != NULL && iHubLimit > 0 && iForward > 0) ? ww2IdleLandingTroops(pHubCity->plot(), getID()) : 0;
		bool bHubCrowded = (iHubLimit > 0 && iHubTroops >= iHubLimit);
		int iMoreForward = 0;
		if (bHubCrowded)
		{
			iExtra = 0;
			iMoreForward = 1 + (iHubTroops - iHubLimit) / std::max(1, GC.getDefineINT("WW2_AI_US_SHUTTLE_TROOPS_PER_SHIP"));
			iMoreForward = std::min(iMoreForward, std::max(0, (int)aiLiberty.size() - iShuttles - iForward - iReserve));
			CvString szLine;
			szLine.Format("turn %d shuttles: %d landing troops wait at the hub, so all %d shuttle Liberty ships carry them to the front\n", iTurn, iHubTroops, std::min((int)aiLiberty.size(), iShuttles + iForward + iMoreForward));
			gDLL->logMsg("WW2_Transports.log", szLine);
		}
		// the extra shuttles are the ids after the forward shuttles, so the regular and the forward shuttles keep their
		// jobs when the number changes (no ship switches between the two shuttle runs with troops aboard)
		m_aiWW2ShuttleLiberty.clear();
		m_aiWW2ForwardLiberty.clear();
		for (size_t i = 0; i < aiLiberty.size(); i++)
		{
			if (bHubCrowded)
			{
				if ((int)i < iShuttles + iForward + iMoreForward)
				{
					m_aiWW2ForwardLiberty.push_back(aiLiberty[i]);
				}
			}
			else if ((int)i < iShuttles)
			{
				m_aiWW2ShuttleLiberty.push_back(aiLiberty[i]);
			}
			else if ((int)i < iShuttles + iForward)
			{
				m_aiWW2ForwardLiberty.push_back(aiLiberty[i]);
			}
			else if ((int)i < iShuttles + iForward + iExtra)
			{
				m_aiWW2ShuttleLiberty.push_back(aiLiberty[i]);
			}
		}
	}
	for (size_t i = 0; i < m_aiWW2ShuttleLiberty.size(); i++)
	{
		if (m_aiWW2ShuttleLiberty[i] == pUnit->getID())
		{
			return 1;
		}
	}
	for (size_t i = 0; i < m_aiWW2ForwardLiberty.size(); i++)
	{
		if (m_aiWW2ForwardLiberty[i] == pUnit->getID())
		{
			return 3;
		}
	}
	return 2;
}

// build 32: a Liberty ship kept free for the first task force target; it waits at the hub until that task force takes it
bool CvPlayerAI::AI_ww2USWaitsForFirst(const CvUnit* pUnit) const
{
	return AI_ww2USTransportRole(pUnit) == 2
		&& std::find(m_aiWW2FirstLiberty.begin(), m_aiWW2FirstLiberty.end(), pUnit->getID()) != m_aiWW2FirstLiberty.end();
}

bool CvPlayerAI::AI_ww2USIsShuttle(const CvUnit* pUnit) const
{
	int iRole = AI_ww2USTransportRole(pUnit);
	// build 30: beachhead ships too (other AI nations), so they never join a strike or a task force either
	// build 34: and the ferries (Commonwealth: Australia - New Guinea; US: Pearl Harbor - Saipan)
	return (iRole == 1 || iRole == 3 || AI_ww2IsBeachheadShip(pUnit) || AI_ww2IsFerryShip(pUnit));
}

// landing troops on a tile that are not aboard a ship
static int ww2IdleLandingTroops(const CvPlot* pPlot, PlayerTypes ePlayer)
{
	int iCount = 0;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == ePlayer && !pLoopUnit->isCargo() && ww2IsLandingTroop(pLoopUnit))
		{
			iCount++;
		}
	}
	return iCount;
}

// the mainland port on the hub's sea with the most landing troops waiting (ties: nearest to the hub)
static CvCity* ww2ShuttleHomePort(const CvPlayerAI& kPlayer, const CvCity* pHub, const CvCity* pExclude, int& iTroops)
{
	iTroops = -1;
	CvCity* pBest = NULL;
	int iBestDistance = MAX_INT;
	int iSea = (pHub->waterArea() != NULL) ? pHub->waterArea()->getID() : -1;
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (pLoopCity == pExclude || !kPlayer.AI_ww2IsUSMainland(pLoopCity) || !ww2CityOnWater(pLoopCity, iSea))
		{
			continue;
		}
		int iHere = ww2IdleLandingTroops(pLoopCity->plot(), kPlayer.getID());
		int iDistance = plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pHub->getX_INLINE(), pHub->getY_INLINE());
		if (iHere > iTroops || (iHere == iTroops && iDistance < iBestDistance))
		{
			iTroops = iHere;
			iBestDistance = iDistance;
			pBest = pLoopCity;
		}
	}
	return pBest;
}

static void ww2ShuttleLog(const CvUnit* pUnit, const char* szWhat, const CvCity* pCity, int iCargo)
{
	CvString szLine;
	szLine.Format("turn %d shuttle %d (%S) at %d,%d %s %S, troops aboard %d\n", GC.getGameINLINE().getGameTurn(), pUnit->getID(),
		pUnit->getName().GetCString(), pUnit->getX_INLINE(), pUnit->getY_INLINE(), szWhat,
		(pCity != NULL) ? CvWString(pCity->getName()).GetCString() : L"none", iCargo);
	gDLL->logMsg("WW2_Transports.log", szLine);
}

bool CvUnitAI::AI_ww2USShuttleMove()
{
	if (isHuman() || getDomainType() != DOMAIN_SEA || isCargo())
	{
		return false;
	}
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	int iRole = kPlayer.AI_ww2USTransportRole(this);
	if (iRole == 3)
	{
		return AI_ww2USForwardShuttleMove(); // build 28
	}
	if (iRole == 2 && kPlayer.AI_ww2USWaitsForFirst(this))
	{
		// build 32: kept free for Guadalcanal, it waits at the hub instead of sailing off alone on other work
		CvCity* pWaitPort = kPlayer.AI_ww2USHub();
		if (!atPlot(pWaitPort->plot()) && generatePath(pWaitPort->plot(), 0, true))
		{
			ww2ShuttleLog(this, "kept for the first target, heads for", pWaitPort, getCargo());
			getGroup()->pushMission(MISSION_MOVE_TO, pWaitPort->getX_INLINE(), pWaitPort->getY_INLINE());
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	if (iRole != 1)
	{
		return false;
	}
	CvCity* pHub = kPlayer.AI_ww2USHub();
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() != getOwnerINLINE())
	{
		pHere = NULL;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();

	// repairs in port first
	if (pHere != NULL && getDamage() * 4 >= maxHitPoints())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	if (pHere == pHub)
	{
		// unload the troops at the hub and sail straight back (so nobody boards the shuttle again at the hub)
		std::vector<CvUnit*> aCargo;
		getCargoUnits(aCargo);
		int iUnloaded = 0;
		for (size_t i = 0; i < aCargo.size(); i++)
		{
			if (aCargo[i]->getDomainType() == DOMAIN_LAND)
			{
				aCargo[i]->setTransportUnit(NULL);
				aCargo[i]->getGroup()->pushMission(MISSION_SKIP);
				iUnloaded++;
			}
		}
		m_iWW2GatherTurn = -1;
		int iTroops;
		CvCity* pHome = ww2ShuttleHomePort(kPlayer, pHub, NULL, iTroops);
		if (pHome != NULL && generatePath(pHome->plot(), 0, true))
		{
			ww2ShuttleLog(this, (iUnloaded > 0) ? "unloaded, back to" : "back to", pHome, iUnloaded);
			getGroup()->pushMission(MISSION_MOVE_TO, pHome->getX_INLINE(), pHome->getY_INLINE());
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	if (pHere != NULL && kPlayer.AI_ww2IsUSMainland(pHere))
	{
		// load landing troops here, leaving the city one land defender
		int iDefenders = 0;
		std::vector<CvUnit*> apTroops;
		CLLNode<IDInfo>* pNode = plot()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = plot()->nextUnitNode(pNode);
			if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->isCargo())
			{
				continue;
			}
			if (pLoopUnit->canDefend())
			{
				iDefenders++;
			}
			if (ww2IsLandingTroop(pLoopUnit) && !kPlayer.AI_ww2WantedAtMidway(pLoopUnit)) // build 31: those are flown
			{
				apTroops.push_back(pLoopUnit);
			}
		}
		// build 35: one of them flies to the hub this turn
		if (!apTroops.empty() && kPlayer.AI_ww2FliesToFirstTarget(apTroops.back()))
		{
			apTroops.pop_back();
		}
		for (size_t i = 0; i < apTroops.size() && iDefenders > ww2PortGarrison(plot()->getPlotCity(), 1); i++)
		{
			CvUnit* pTroop = apTroops[i];
			if (cargoSpaceAvailable(pTroop->getSpecialUnitType(), DOMAIN_LAND) <= 0)
			{
				break;
			}
			if (!pTroop->canLoadUnit(this, plot()))
			{
				continue;
			}
			if (pTroop->getGroup()->getNumUnits() > 1)
			{
				pTroop->joinGroup(NULL);
			}
			pTroop->getGroup()->clearMissionQueue();
			pTroop->setTransportUnit(this);
			if (pTroop->canDefend())
			{
				iDefenders--;
			}
		}
		if (m_iWW2GatherTurn < 0)
		{
			m_iWW2GatherTurn = iTurn;
		}
		int iAboard = getCargo();
		bool bFull = (cargoSpaceAvailable(NO_SPECIALUNIT, DOMAIN_LAND) <= 0);
		int iWait = std::max(1, GC.getDefineINT("WW2_AI_US_SHUTTLE_WAIT"));
		if (iAboard > 0 && (bFull || iTurn - m_iWW2GatherTurn >= iWait))
		{
			if (generatePath(pHub->plot(), 0, true))
			{
				m_iWW2GatherTurn = -1;
				ww2ShuttleLog(this, "sails to", pHub, iAboard);
				getGroup()->pushMission(MISSION_MOVE_TO, pHub->getX_INLINE(), pHub->getY_INLINE());
				return true;
			}
		}
		else if (iAboard == 0)
		{
			// nothing here: another mainland port with at least two more troops waiting
			int iTroops;
			CvCity* pOther = ww2ShuttleHomePort(kPlayer, pHub, pHere, iTroops);
			if (pOther != NULL && iTroops >= ww2IdleLandingTroops(plot(), getOwnerINLINE()) + 2 && generatePath(pOther->plot(), 0, true))
			{
				m_iWW2GatherTurn = -1;
				ww2ShuttleLog(this, "to pick up in", pOther, 0);
				getGroup()->pushMission(MISSION_MOVE_TO, pOther->getX_INLINE(), pOther->getY_INLINE());
				return true;
			}
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// at sea, or in a port that is neither the hub nor the mainland (also the two that start west of the hub):
	// with troops to the hub, empty to the mainland
	m_iWW2GatherTurn = -1;
	CvCity* pGoal = NULL;
	if (hasCargo())
	{
		pGoal = pHub;
	}
	else
	{
		int iTroops;
		pGoal = ww2ShuttleHomePort(kPlayer, pHub, NULL, iTroops);
	}
	if (pGoal != NULL && generatePath(pGoal->plot(), 0, true))
	{
		ww2ShuttleLog(this, "heads for", pGoal, getCargo());
		getGroup()->pushMission(MISSION_MOVE_TO, pGoal->getX_INLINE(), pGoal->getY_INLINE());
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

bool CvUnitAI::AI_ww2USFrontToHub()
{
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	if (isHuman() || !plot()->isCity() || kPlayer.AI_ww2USTransportRole(this) != 2 || !kPlayer.AI_ww2IsUSMainland(plot()->getPlotCity()))
	{
		return false;
	}
	CvCity* pHub = kPlayer.AI_ww2USHub();
	if (!generatePath(pHub->plot(), 0, true))
	{
		return false;
	}
	m_iWW2GatherTurn = -1;
	ww2ShuttleLog(this, "front Liberty ship sails to", pHub, getCargo());
	getGroup()->pushMission(MISSION_MOVE_TO, pHub->getX_INLINE(), pHub->getY_INLINE());
	return true;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 28): the AI US forward shuttle. In the build 27d seed 6 game the shuttles
// brought troops to Pearl Harbor, but nothing took them on: up to 61 units waited there for 82 turns while the front
// Liberty ships sat at Ulithi. Tigran chose "a second shuttle". The WW2_AI_US_FORWARD_LIBERTY (3) Liberty ships with
// the next lowest ids (after the mainland shuttles, none in a task force) load landing troops at the hub, leaving it
// two land defenders, sail when full or WW2_AI_US_SHUTTLE_WAIT turns after the first troops boarded to the front
// staging port (AI_ww2FrontStaging: the staging port of the best-ranked invasion target, a US port on the same sea),
// unload there and sail back to the hub. They never join a strike or a task force. No front port: they wait at the
// hub. Every decision pushes a move or a skip, so it cannot loop; the cost is the cached front port and a path check.
// ------------------------------------------------------------------------------------------------------------------

static int ww2UnloadLandCargo(CvUnit* pShip)
{
	std::vector<CvUnit*> aCargo;
	pShip->getCargoUnits(aCargo);
	int iUnloaded = 0;
	for (size_t i = 0; i < aCargo.size(); i++)
	{
		if (aCargo[i]->getDomainType() == DOMAIN_LAND)
		{
			aCargo[i]->setTransportUnit(NULL);
			aCargo[i]->getGroup()->pushMission(MISSION_SKIP);
			iUnloaded++;
		}
	}
	return iUnloaded;
}

bool CvUnitAI::AI_ww2USForwardShuttleMove()
{
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvCity* pHub = kPlayer.AI_ww2USHub();
	if (pHub == NULL)
	{
		return false;
	}
	CvCity* pFront = kPlayer.AI_ww2FrontStaging();
	// build 30: the sea this ship is on (ww2SeaArea). With area() the ship in Pearl Harbor asked whether the front port is
	// next to Oahu, so it never had a front port: in the build 30 long run the 3 forward shuttles sat loaded in Pearl
	// Harbor from turn 39-45 to 215 and "forward sails to" was never logged.
	if (pFront != NULL && (pFront == pHub || pFront->getOwnerINLINE() != getOwnerINLINE() || kPlayer.AI_ww2IsUSMainland(pFront)
		|| !pFront->plot()->isAdjacentToArea(ww2SeaArea(plot()))))
	{
		pFront = NULL;
	}
	// build 31: a task force that waits for troops comes before the front port. In the 22 Dec 2026 game two US task forces
	// waited at Wake from turn 75 to 90 with 1 to 4 troops while these ships carried every load to Saipan.
	CvCity* pForcePort = kPlayer.AI_ww2TaskForceTroopPort(GC.getMapINLINE().getArea(ww2SeaArea(plot())));
	if (pForcePort == pHub || kPlayer.AI_ww2IsUSMainland(pForcePort))
	{
		pForcePort = NULL;
	}
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() != getOwnerINLINE())
	{
		pHere = NULL;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();

	// repairs in port first
	if (pHere != NULL && getDamage() * 4 >= maxHitPoints())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	int iPlot = GC.getMapINLINE().plotNumINLINE(getX_INLINE(), getY_INLINE());
	if (pHere != NULL && pHere != pHub && (pHere == pFront || (m_iWW2BeachheadPlot >= 0 && iPlot == m_iWW2BeachheadPlot)))
	{
		// unload at the front port (build 30: or the beachhead port) and sail straight back to the hub
		int iUnloaded = ww2UnloadLandCargo(this);
		m_iWW2GatherTurn = -1;
		m_iWW2BeachheadPlot = -1;
		if (generatePath(pHub->plot(), 0, true))
		{
			ww2ShuttleLog(this, (iUnloaded > 0) ? "forward unloaded, back to" : "forward back to", pHub, iUnloaded);
			getGroup()->pushMission(MISSION_MOVE_TO, pHub->getX_INLINE(), pHub->getY_INLINE());
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// build 30: troops board a forward shuttle in the hub by themselves (AI_ww2BoardWaitingTransport). If it cannot sail
	// (no front port, or no way there) for WW2_AI_STUCK_TRANSPORT_TURNS (5) turns, it puts them ashore again, so they are
	// free for other ships; the stuck-transport rule leaves shuttles alone and works only at sea. Bounded: at most one
	// unload per 5 turns per ship, and the unloaded troops end their turn.
	int iStuckTurns = std::max(1, GC.getDefineINT("WW2_AI_STUCK_TRANSPORT_TURNS"));
	if (pHere == pHub)
	{
		// build 30: the beachhead shuttle. The front staging port first, while it holds fewer troops than two task forces
		// take (2 x WW2_AI_TF_TRANSPORTS_US); then, or with no front port, the best US port on a land front in reach.
		CvCity* pDest = (pForcePort != NULL) ? pForcePort : pFront;
		bool bBeachhead = false;
		CvWString szFrontCities;
		if (pForcePort != NULL)
		{
			// straight to the waiting task force
		}
		else if (pFront == NULL || ww2IdleLandingTroops(pFront->plot(), getOwnerINLINE()) >= 2 * kPlayer.AI_ww2TaskForceTransports())
		{
			CvCity* pBeach = kPlayer.AI_ww2BeachheadPort(this, szFrontCities);
			if (pBeach != NULL)
			{
				pDest = pBeach;
				bBeachhead = true;
			}
		}
		if (pDest == NULL)
		{
			if (hasCargo())
			{
				if (m_iWW2GatherTurn < 0)
				{
					m_iWW2GatherTurn = iTurn;
				}
				else if (iTurn - m_iWW2GatherTurn >= iStuckTurns)
				{
					int iUnloaded = ww2UnloadLandCargo(this);
					m_iWW2GatherTurn = -1;
					ww2ShuttleLog(this, "forward has no front port, unloaded in", pHub, iUnloaded);
				}
			}
			else
			{
				m_iWW2GatherTurn = -1;
			}
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		// load landing troops here, leaving the hub two land defenders
		int iDefenders = 0;
		std::vector<CvUnit*> apTroops;
		CLLNode<IDInfo>* pNode = plot()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = plot()->nextUnitNode(pNode);
			if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->isCargo())
			{
				continue;
			}
			if (pLoopUnit->canDefend())
			{
				iDefenders++;
			}
			if (ww2IsLandingTroop(pLoopUnit))
			{
				apTroops.push_back(pLoopUnit);
			}
		}
		for (size_t i = 0; i < apTroops.size() && iDefenders > ww2PortGarrison(plot()->getPlotCity(), 2); i++)
		{
			CvUnit* pTroop = apTroops[i];
			if (cargoSpaceAvailable(pTroop->getSpecialUnitType(), DOMAIN_LAND) <= 0)
			{
				break;
			}
			if (!pTroop->canLoadUnit(this, plot()))
			{
				continue;
			}
			if (pTroop->getGroup()->getNumUnits() > 1)
			{
				pTroop->joinGroup(NULL);
			}
			pTroop->getGroup()->clearMissionQueue();
			pTroop->setTransportUnit(this);
			if (pTroop->canDefend())
			{
				iDefenders--;
			}
		}
		int iAboard = getCargo();
		if (iAboard > 0 && m_iWW2GatherTurn < 0)
		{
			m_iWW2GatherTurn = iTurn;
		}
		bool bFull = (cargoSpaceAvailable(NO_SPECIALUNIT, DOMAIN_LAND) <= 0);
		int iWait = std::max(1, GC.getDefineINT("WW2_AI_US_SHUTTLE_WAIT"));
		if (iAboard > 0 && (bFull || iTurn - m_iWW2GatherTurn >= iWait) && generatePath(pDest->plot(), 0, true))
		{
			m_iWW2GatherTurn = -1;
			if (bBeachhead)
			{
				m_iWW2BeachheadPlot = GC.getMapINLINE().plotNumINLINE(pDest->getX_INLINE(), pDest->getY_INLINE());
				ww2BeachheadLog(this, pHub, pDest, iAboard, szFrontCities);
			}
			else
			{
				// a task force's port is kept as the goal like a beachhead, so the ship does not turn around at sea when
				// the task force fills up or another one starts to wait
				m_iWW2BeachheadPlot = (pForcePort != NULL) ? GC.getMapINLINE().plotNumINLINE(pDest->getX_INLINE(), pDest->getY_INLINE()) : -1;
				ww2ShuttleLog(this, (pForcePort != NULL) ? "forward sails to the waiting task force at" : "forward sails to", pDest, iAboard);
			}
			getGroup()->pushMission(MISSION_MOVE_TO, pDest->getX_INLINE(), pDest->getY_INLINE());
			return true;
		}
		if (iAboard > 0 && iTurn - m_iWW2GatherTurn >= iStuckTurns)
		{
			// build 30: loaded and ready, but no way to the front port for 5 turns
			int iUnloaded = ww2UnloadLandCargo(this);
			m_iWW2GatherTurn = -1;
			ww2ShuttleLog(this, "forward has no way to the front port, unloaded in", pHub, iUnloaded);
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// at sea or in another port: with troops to the front port, otherwise to the hub
	m_iWW2GatherTurn = -1;
	CvCity* pGoal = pHub;
	if (hasCargo())
	{
		// build 30: on to the beachhead port it sailed for, while the US still holds it; else the front port
		CvPlot* pBeach = (m_iWW2BeachheadPlot >= 0) ? GC.getMapINLINE().plotByIndexINLINE(m_iWW2BeachheadPlot) : NULL;
		if (pBeach != NULL && pBeach->isCity() && pBeach->getOwnerINLINE() == getOwnerINLINE())
		{
			pGoal = pBeach->getPlotCity();
		}
		else
		{
			m_iWW2BeachheadPlot = -1;
			if (pFront != NULL)
			{
				pGoal = pFront;
			}
		}
	}
	if (pGoal->plot() != plot() && generatePath(pGoal->plot(), 0, true))
	{
		ww2ShuttleLog(this, "forward heads for", pGoal, getCargo());
		getGroup()->pushMission(MISSION_MOVE_TO, pGoal->getX_INLINE(), pGoal->getY_INLINE());
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 28): stuck loaded transports. In the build 27d seed 6 game three loaded US
// Liberty ships sat on one sea tile next to Japanese Kwajalein from turn 141 to 174 and never landed. Tigran chose
// "return after 5 turns": an AI transport (UNITAI_ASSAULT_SEA, any AI nation, not a shuttle, not in a task force)
// that has stayed loaded on the same sea tile for WW2_AI_STUCK_TRANSPORT_TURNS (5) turns sails to the nearest own
// port on its sea (path checked for the 3 nearest) and unloads its land units there. It then waits at least that
// many turns again before it can be sent home again, so it cannot loop. Nothing is saved: after a load the count
// starts again. Cost: a few integer checks a turn; the port search only after 5 idle turns.
// ------------------------------------------------------------------------------------------------------------------

// WWII in the Pacific+ (Tigranes, build 36; Tigran, 28 Dec 2026: "this time ground troops arrive in Transports"): the
// Transports that bring Free France's reinforcements (WW2Vichy.py, reinforce) appear in port with the troops aboard and
// carry the mark <WW2_FR_LANDING> in their script data. A computer France lands them at the start of its next turn, before
// its ships are planned; otherwise the invasion code would take them for a loaded invasion and sail off with them. The mark
// is cleared, so afterwards these are ordinary Transports. Cost: one look at each French unit a turn, no other nation.
void CvPlayerAI::AI_ww2FrenchLanding()
{
	static int s_iFrance = -2;
	if (s_iFrance == -2)
	{
		s_iFrance = GC.getInfoTypeForString("CIVILIZATION_FRANCE_VICHY", true);
	}
	if (isHuman() || s_iFrance < 0 || (int)getCivilizationType() != s_iFrance)
	{
		return;
	}
	int iLoop;
	for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->getScriptData() == "<WW2_FR_LANDING>")
		{
			pLoopUnit->setScriptData("");
			CvCity* pPort = pLoopUnit->plot()->getPlotCity();
			if (pPort != NULL && pLoopUnit->hasCargo())
			{
				int iUnloaded = ww2UnloadLandCargo(pLoopUnit);
				ww2ShuttleLog(pLoopUnit, "French reinforcements landed in", pPort, iUnloaded);
			}
		}
	}
}

bool CvUnitAI::AI_ww2StuckTransportHome()
{
	if (isHuman() || getDomainType() != DOMAIN_SEA || isCargo() || AI_getUnitAIType() != UNITAI_ASSAULT_SEA)
	{
		return false;
	}
	int iWait = GC.getDefineINT("WW2_AI_STUCK_TRANSPORT_TURNS");
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	if (iWait <= 0 || kPlayer.AI_ww2USIsShuttle(this) || kPlayer.AI_ww2TaskForceIndex(this) >= 0)
	{
		m_iWW2StuckPlot = -1;
		m_iWW2StuckHome = -1;
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iPlot = GC.getMapINLINE().plotNumINLINE(getX_INLINE(), getY_INLINE());

	// sent home earlier: unload on arrival, or keep going
	if (m_iWW2StuckHome >= 0)
	{
		CvPlot* pHome = GC.getMapINLINE().plotByIndexINLINE(m_iWW2StuckHome);
		if (pHome != NULL && iPlot == m_iWW2StuckHome && pHome->isCity() && pHome->getOwnerINLINE() == getOwnerINLINE())
		{
			int iUnloaded = 0; // the whole group came home with it
			CLLNode<IDInfo>* pGroupNode = getGroup()->headUnitNode();
			while (pGroupNode != NULL)
			{
				CvUnit* pShip = ::getUnit(pGroupNode->m_data);
				pGroupNode = getGroup()->nextUnitNode(pGroupNode);
				if (pShip != NULL && pShip->getDomainType() == DOMAIN_SEA)
				{
					iUnloaded += ww2UnloadLandCargo(pShip);
				}
			}
			ww2ShuttleLog(this, "stuck transport unloaded in", pHome->getPlotCity(), iUnloaded);
			m_iWW2StuckHome = -1;
			m_iWW2StuckPlot = -1;
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		if (pHome != NULL && hasCargo() && pHome->isCity() && pHome->getOwnerINLINE() == getOwnerINLINE() && generatePath(pHome, 0, true))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pHome->getX_INLINE(), pHome->getY_INLINE());
			return true;
		}
		m_iWW2StuckHome = -1; // port lost, no path or nothing aboard: back to the normal rules
	}

	if (plot()->isCity() || !hasCargo())
	{
		m_iWW2StuckPlot = -1;
		return false;
	}
	if (m_iWW2StuckPlot != iPlot || m_iWW2StuckSince < 0 || m_iWW2StuckSince > iTurn)
	{
		m_iWW2StuckPlot = iPlot;
		m_iWW2StuckSince = iTurn;
		return false;
	}
	if (iTurn - m_iWW2StuckSince < iWait)
	{
		return false;
	}

	// the nearest own ports on this sea, by distance; a path check for the 3 nearest
	std::vector<std::pair<int, int> > aPorts; // (distance, plot index)
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (pLoopCity->plot()->isAdjacentToArea(area()))
		{
			aPorts.push_back(std::make_pair(stepDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()),
				GC.getMapINLINE().plotNumINLINE(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE())));
		}
	}
	std::sort(aPorts.begin(), aPorts.end());
	for (size_t i = 0; i < aPorts.size() && i < 3; i++)
	{
		CvPlot* pPort = GC.getMapINLINE().plotByIndexINLINE(aPorts[i].second);
		if (pPort != NULL && generatePath(pPort, 0, true))
		{
			ww2ShuttleLog(this, "stuck transport (5 turns loaded on one tile) sails home to", pPort->getPlotCity(), getCargo());
			m_iWW2StuckHome = aPorts[i].second;
			m_iWW2StuckPlot = -1;
			getGroup()->pushMission(MISSION_MOVE_TO, pPort->getX_INLINE(), pPort->getY_INLINE());
			return true;
		}
	}
	m_iWW2StuckSince = iTurn; // no port found: look again after another wait
	return false;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 30; Tigran, 21 Dec: "drop 3 airlifts from the plan. the rest is a go"): the
// beachhead shuttle, step 3 of the idle-stacks plan. In the long runs troops piled up in ports on land with no enemy
// city (Weipa, Samoa, Hawaii, the West Coast) while the land fronts (New Guinea, Burma, China, Luzon) were next door.
// A land front is a landmass that holds a city of a nation we are at war with. Each AI nation with troop ships (not
// Japan, whose opening is scripted) keeps up to WW2_AI_BEACHHEAD_SHIPS (3) transports on beachhead duty, the ones with
// the lowest ids outside task forces, one for every 3 such transports (the Dutch with 1 to 3 get one). A beachhead
// ship loads the landing troops a crowded port holds above its capacity (CvCity::getWW2CrowdCapacity), only in a port
// with no land front and not the front staging port, keeping 2 defenders there, and carries them to the best own port
// on a land front it can reach: short trips and enemy victory cities first. With no land front in reach it takes them
// to the front staging port, as the shuttles do now. It unloads there, at once, and sails back to the most crowded
// port. Troops put ashore on a land front never board again (it never loads there). The AI US uses its 3 forward
// shuttles for this: they still load at Pearl Harbor and still feed the front staging port first, but once 2 task
// forces' worth of troops wait there (2 x WW2_AI_TF_TRANSPORTS_US) or there is none, they sail to a beachhead port.
// Beachhead ships never join a strike or a task force, and the stuck-transport rule leaves them alone. Every decision
// pushes a move or a skip, so a ship cannot loop; loaded and unable to sail for WW2_AI_STUCK_TRANSPORT_TURNS (5)
// turns, it puts its troops ashore. Logged in WW2_Transports.log as "beachhead: Weipa to Port Moresby, 2 troops
// (front: Lae, Wewak)". Nothing is saved. Cost: once a turn a pass over the nation's units; a pass over the enemy
// cities and a path check for at most 3 ports each time a beachhead ship looks for a port.
// ------------------------------------------------------------------------------------------------------------------

bool CvPlayerAI::AI_ww2IsBeachheadShip(const CvUnit* pUnit) const
{
	if (pUnit == NULL || pUnit->getOwnerINLINE() != getID() || isHuman() || isBarbarian() || !isAlive()
		|| AI_isWW2America() || AI_ww2IsJapanAI() || pUnit->getDomainType() != DOMAIN_SEA
		|| pUnit->AI_getUnitAIType() != UNITAI_ASSAULT_SEA || ww2ShipClass(pUnit) != WW2SHIP_TRANSPORT)
	{
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2BeachheadTurn != iTurn)
	{
		m_iWW2BeachheadTurn = iTurn;
		std::vector<int> aiFree;
		int iLoop;
		for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
		{
			if (pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->AI_getUnitAIType() == UNITAI_ASSAULT_SEA
				&& ww2ShipClass(pLoopUnit) == WW2SHIP_TRANSPORT && !pLoopUnit->isCargo() && AI_ww2TaskForceIndex(pLoopUnit) < 0
				&& !AI_ww2IsFerryShip(pLoopUnit)) // build 34: not the ferries
			{
				aiFree.push_back(pLoopUnit->getID());
			}
		}
		std::sort(aiFree.begin(), aiFree.end());
		int iWant = std::min(std::max(0, GC.getDefineINT("WW2_AI_BEACHHEAD_SHIPS")), ((int)aiFree.size() + 2) / 3);
		// the ships on duty last turn keep it (none drops its troops halfway), then the lowest ids
		std::vector<int> aiNew;
		for (size_t i = 0; i < m_aiWW2BeachheadShips.size() && (int)aiNew.size() < iWant; i++)
		{
			if (std::find(aiFree.begin(), aiFree.end(), m_aiWW2BeachheadShips[i]) != aiFree.end())
			{
				aiNew.push_back(m_aiWW2BeachheadShips[i]);
			}
		}
		for (size_t i = 0; i < aiFree.size() && (int)aiNew.size() < iWant; i++)
		{
			if (std::find(aiNew.begin(), aiNew.end(), aiFree[i]) == aiNew.end())
			{
				aiNew.push_back(aiFree[i]);
			}
		}
		m_aiWW2BeachheadShips = aiNew;
	}
	return std::find(m_aiWW2BeachheadShips.begin(), m_aiWW2BeachheadShips.end(), pUnit->getID()) != m_aiWW2BeachheadShips.end();
}

// does a city of a nation at war with this team stand on this landmass?
static bool ww2IsLandFront(const CvArea* pArea, TeamTypes eTeam)
{
	if (pArea == NULL)
	{
		return false;
	}
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		const CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iP);
		if (kLoop.isAlive() && GET_TEAM(eTeam).isAtWar(kLoop.getTeam()) && pArea->getCitiesPerPlayer((PlayerTypes)iP) > 0)
		{
			return true;
		}
	}
	return false;
}

// the best own port on a land front that this ship can reach on its sea (NULL if none); szFront gets the names of up
// to 3 enemy cities on that landmass, victory cities first
CvCity* CvPlayerAI::AI_ww2BeachheadPort(const CvUnit* pShip, CvWString& szFront) const
{
	szFront.clear();
	int iSea = ww2SeaArea(pShip->plot());
	if (iSea < 0)
	{
		return NULL;
	}
	// enemy cities by landmass: (count, victory cities)
	std::map<int, std::pair<int, int> > mapFront;
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		const CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iP);
		if (!kLoop.isAlive() || !GET_TEAM(getTeam()).isAtWar(kLoop.getTeam()))
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kLoop.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoop.nextCity(&iLoop))
		{
			std::pair<int, int>& kFront = mapFront[pLoopCity->getArea()];
			kFront.first++;
			if (pLoopCity->isWW2Objective())
			{
				kFront.second++;
			}
		}
	}
	if (mapFront.empty())
	{
		return NULL;
	}
	CvCity* pHere = pShip->plot()->getPlotCity();
	std::vector<std::pair<int, CvCity*> > aPorts; // (score, port)
	int iLoop;
	for (CvCity* pLoopCity = firstCity(&iLoop); pLoopCity != NULL; pLoopCity = nextCity(&iLoop))
	{
		if (pLoopCity == pHere || !ww2CityOnWater(pLoopCity, iSea))
		{
			continue;
		}
		std::map<int, std::pair<int, int> >::const_iterator it = mapFront.find(pLoopCity->getArea());
		if (it == mapFront.end() || it->second.first <= 0)
		{
			continue;
		}
		int iScore = 1000 - 10 * stepDistance(pShip->getX_INLINE(), pShip->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE())
			+ 300 * it->second.second + 30 * std::min(4, it->second.first);
		aPorts.push_back(std::make_pair(-iScore, pLoopCity));
	}
	std::sort(aPorts.begin(), aPorts.end());
	for (size_t i = 0; i < aPorts.size() && i < 3; i++)
	{
		CvCity* pPort = aPorts[i].second;
		if (!pShip->generatePath(pPort->plot(), 0, true))
		{
			continue;
		}
		// the enemy cities there, for the log: victory cities first
		int iNames = 0;
		for (int iPass = 0; iPass < 2 && iNames < 3; iPass++)
		{
			for (int iP = 0; iP < MAX_CIV_PLAYERS && iNames < 3; iP++)
			{
				const CvPlayer& kLoop = GET_PLAYER((PlayerTypes)iP);
				if (!kLoop.isAlive() || !GET_TEAM(getTeam()).isAtWar(kLoop.getTeam()) || pPort->area()->getCitiesPerPlayer((PlayerTypes)iP) <= 0)
				{
					continue;
				}
				int iCityLoop;
				for (CvCity* pLoopCity = kLoop.firstCity(&iCityLoop); pLoopCity != NULL && iNames < 3; pLoopCity = kLoop.nextCity(&iCityLoop))
				{
					if (pLoopCity->getArea() == pPort->getArea() && (pLoopCity->isWW2Objective() == (iPass == 0)))
					{
						if (iNames > 0)
						{
							szFront += L", ";
						}
						szFront += pLoopCity->getName();
						iNames++;
					}
				}
			}
		}
		return pPort;
	}
	return NULL;
}

static void ww2BeachheadLog(const CvUnit* pUnit, const CvCity* pFrom, const CvCity* pTo, int iTroops, const CvWString& szFront)
{
	CvString szLine;
	szLine.Format("turn %d shuttle %d (%S) beachhead: %S to %S, %d troop%s (front: %S)\n", GC.getGameINLINE().getGameTurn(), pUnit->getID(),
		pUnit->getName().GetCString(), (pFrom != NULL) ? CvWString(pFrom->getName()).GetCString() : L"sea",
		(pTo != NULL) ? CvWString(pTo->getName()).GetCString() : L"none", iTroops, (iTroops == 1) ? "" : "s",
		szFront.empty() ? L"none in reach, front staging port" : szFront.GetCString());
	gDLL->logMsg("WW2_Transports.log", szLine);
}

// where an empty beachhead ship goes: the own port on its sea with no land front (not the front staging port) holding
// the most landing troops above its capacity; with none, the nearest such port (NULL if there is no such port)
static CvCity* ww2BeachheadPickup(const CvPlayerAI& kPlayer, const CvUnit* pShip)
{
	int iSea = ww2SeaArea(pShip->plot());
	CvCity* pStaging = kPlayer.AI_ww2FrontStaging();
	CvCity* pBest = NULL;
	int iBestSurplus = 0;
	int iBestDistance = MAX_INT;
	CvCity* pNearest = NULL;
	int iNearest = MAX_INT;
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (pLoopCity == pStaging || !ww2CityOnWater(pLoopCity, iSea) || ww2IsLandFront(pLoopCity->area(), kPlayer.getTeam()))
		{
			continue;
		}
		int iDistance = stepDistance(pShip->getX_INLINE(), pShip->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
		if (iDistance < iNearest)
		{
			iNearest = iDistance;
			pNearest = pLoopCity;
		}
		if (pLoopCity->isWW2CrowdExempt())
		{
			continue;
		}
		int iSurplus = std::min(pLoopCity->countWW2CrowdUnits(false) - pLoopCity->getWW2CrowdCapacity(), ww2IdleLandingTroops(pLoopCity->plot(), kPlayer.getID()));
		if (iSurplus > iBestSurplus || (iSurplus == iBestSurplus && iSurplus > 0 && iDistance < iBestDistance))
		{
			iBestSurplus = iSurplus;
			iBestDistance = iDistance;
			pBest = pLoopCity;
		}
	}
	return (pBest != NULL) ? pBest : pNearest;
}

bool CvUnitAI::AI_ww2BeachheadMove()
{
	if (isHuman() || getDomainType() != DOMAIN_SEA || isCargo())
	{
		return false;
	}
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	if (!kPlayer.AI_ww2IsBeachheadShip(this))
	{
		m_iWW2BeachheadPlot = -1;
		m_iWW2BeachheadWait = -1;
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iPlot = GC.getMapINLINE().plotNumINLINE(getX_INLINE(), getY_INLINE());
	int iStuckTurns = std::max(1, GC.getDefineINT("WW2_AI_STUCK_TRANSPORT_TURNS"));
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() != getOwnerINLINE())
	{
		pHere = NULL;
	}
	if (pHere != NULL && getDamage() * 4 >= maxHitPoints())
	{
		getGroup()->pushMission(MISSION_SKIP); // repairs in port first
		return true;
	}
	CvCity* pStaging = kPlayer.AI_ww2FrontStaging();
	int iSea = ww2SeaArea(plot());
	if (pStaging != NULL && (pStaging->getOwnerINLINE() != getOwnerINLINE() || !ww2CityOnWater(pStaging, iSea)))
	{
		pStaging = NULL;
	}

	if (pHere != NULL)
	{
		bool bFront = ww2IsLandFront(pHere->area(), getTeam());
		if (hasCargo() && (bFront || iPlot == m_iWW2BeachheadPlot))
		{
			// arrived: put the troops ashore and sail back for more
			int iUnloaded = ww2UnloadLandCargo(this);
			m_iWW2BeachheadPlot = -1;
			m_iWW2BeachheadWait = -1;
			ww2ShuttleLog(this, "beachhead unloaded in", pHere, iUnloaded);
			CvCity* pBack = ww2BeachheadPickup(kPlayer, this);
			if (pBack != NULL && pBack != pHere && generatePath(pBack->plot(), 0, true))
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBack->getX_INLINE(), pBack->getY_INLINE());
				return true;
			}
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		if (!bFront && pHere != pStaging)
		{
			// a crowded port: load the landing troops above its capacity, keeping it 2 defenders
			if (!pHere->isWW2CrowdExempt())
			{
				int iSurplus = pHere->countWW2CrowdUnits(false) - pHere->getWW2CrowdCapacity();
				int iDefenders = 0;
				std::vector<CvUnit*> apTroops;
				CLLNode<IDInfo>* pNode = plot()->headUnitNode();
				while (pNode != NULL)
				{
					CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
					pNode = plot()->nextUnitNode(pNode);
					if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->isCargo())
					{
						continue;
					}
					if (pLoopUnit->canDefend())
					{
						iDefenders++;
					}
					if (ww2IsLandingTroop(pLoopUnit))
					{
						apTroops.push_back(pLoopUnit);
					}
				}
				for (size_t i = 0; i < apTroops.size() && iSurplus > 0 && iDefenders > 2; i++)
				{
					CvUnit* pTroop = apTroops[i];
					if (cargoSpaceAvailable(pTroop->getSpecialUnitType(), DOMAIN_LAND) <= 0)
					{
						break;
					}
					if (!pTroop->canLoadUnit(this, plot()))
					{
						continue;
					}
					if (pTroop->getGroup()->getNumUnits() > 1)
					{
						pTroop->joinGroup(NULL);
					}
					pTroop->getGroup()->clearMissionQueue();
					pTroop->setTransportUnit(this);
					iSurplus--;
					if (pTroop->canDefend())
					{
						iDefenders--;
					}
				}
			}
			int iAboard = getCargo();
			if (iAboard > 0)
			{
				if (m_iWW2BeachheadWait < 0 || m_iWW2BeachheadWait > iTurn)
				{
					m_iWW2BeachheadWait = iTurn;
				}
				bool bFull = (cargoSpaceAvailable(NO_SPECIALUNIT, DOMAIN_LAND) <= 0);
				int iWait = std::max(1, GC.getDefineINT("WW2_AI_US_SHUTTLE_WAIT"));
				if (bFull || iTurn - m_iWW2BeachheadWait >= iWait)
				{
					CvWString szFront;
					CvCity* pTo = kPlayer.AI_ww2BeachheadPort(this, szFront);
					if (pTo == NULL && pStaging != NULL && pStaging != pHere && generatePath(pStaging->plot(), 0, true))
					{
						pTo = pStaging; // no land front in reach: the front staging port, as the shuttles do
					}
					if (pTo != NULL)
					{
						m_iWW2BeachheadPlot = GC.getMapINLINE().plotNumINLINE(pTo->getX_INLINE(), pTo->getY_INLINE());
						m_iWW2BeachheadWait = -1;
						ww2BeachheadLog(this, pHere, pTo, iAboard, szFront);
						getGroup()->pushMission(MISSION_MOVE_TO, pTo->getX_INLINE(), pTo->getY_INLINE());
						return true;
					}
					if (iTurn - m_iWW2BeachheadWait >= iStuckTurns)
					{
						int iUnloaded = ww2UnloadLandCargo(this);
						m_iWW2BeachheadWait = -1;
						ww2ShuttleLog(this, "beachhead has no land front or staging port in reach, unloaded in", pHere, iUnloaded);
					}
				}
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
			m_iWW2BeachheadWait = -1;
		}
	}

	// at sea, in a land-front port with nothing aboard, or empty in a port with nothing to load
	if (hasCargo())
	{
		CvPlot* pDest = (m_iWW2BeachheadPlot >= 0) ? GC.getMapINLINE().plotByIndexINLINE(m_iWW2BeachheadPlot) : NULL;
		if (pDest == NULL || !pDest->isCity() || pDest->getOwnerINLINE() != getOwnerINLINE() || !generatePath(pDest, 0, true))
		{
			pDest = NULL;
			CvWString szFront;
			CvCity* pTo = kPlayer.AI_ww2BeachheadPort(this, szFront);
			if (pTo == NULL && pStaging != NULL && pStaging != pHere && generatePath(pStaging->plot(), 0, true))
			{
				pTo = pStaging;
			}
			if (pTo != NULL)
			{
				pDest = pTo->plot();
				m_iWW2BeachheadPlot = GC.getMapINLINE().plotNumINLINE(pTo->getX_INLINE(), pTo->getY_INLINE());
				ww2BeachheadLog(this, pHere, pTo, getCargo(), szFront);
			}
			else
			{
				m_iWW2BeachheadPlot = -1;
			}
		}
		if (pDest == NULL)
		{
			// nowhere to take them: home to the nearest port with no land front, which unloads them after the wait
			CvCity* pHome = ww2BeachheadPickup(kPlayer, this);
			if (pHome != NULL && pHome != pHere && generatePath(pHome->plot(), 0, true))
			{
				pDest = pHome->plot();
			}
		}
		if (pDest != NULL && pDest != plot())
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pDest->getX_INLINE(), pDest->getY_INLINE());
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	m_iWW2BeachheadPlot = -1;
	CvCity* pPickup = ww2BeachheadPickup(kPlayer, this);
	if (pPickup == NULL)
	{
		return false; // no own port on this sea without a land front: the normal transport rules
	}
	if (pPickup != pHere && generatePath(pPickup->plot(), 0, true))
	{
		if (pHere != NULL) // log departures from a port, not every new order at sea
		{
			ww2ShuttleLog(this, "beachhead to pick up in", pPickup, 0);
		}
		getGroup()->pushMission(MISSION_MOVE_TO, pPickup->getX_INLINE(), pPickup->getY_INLINE());
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 34; Tigran, 27 Dec 2026: "2 transports start in Port Morsbey for Commonwealth and
// for AI lock them into ferry duty between Australia and New Guinea. If one gets sunk another one joins ferry. Once Saipan
// is captured create the same ferry with one liberty ship with Pearl."). Two ferries for computer nations:
// - Commonwealth: WW2_AI_CW_FERRY_SHIPS (2) Transports, the two that start in Port Moresby. They load landing troops and
//   guns in the Commonwealth's Australian ports (on the landmass of WW2_AI_FERRY_FROM, Horn Island, within WW2_AI_CW_FERRY_RANGE
//   (12) tiles of Port Moresby: Horn Island, Townsville, Burketown), the port with the most waiting first, leaving it 2
//   defenders, and carry them to the New Guinea army's base (AI_ww2FrontBase(1), Lae once it is ours), else Port Moresby
//   or the next own New Guinea city (AI_ww2FerryDestination). They sail while the New Guinea campaign is on (an enemy
//   city in the chain Port Moresby - Lae - Wewak - Hollandia) and that army has fewer than 2 x WW2_AI_GUINEA_ARMY troops,
//   or while a forming task force waits for troops in a New Guinea port; otherwise they wait in port, still on duty.
//   A sunk ferry is replaced at the next turn by the free Commonwealth Transport nearest Port Moresby (empty, not in a
//   task force, on that sea).
// - USA, while it holds WW2_AI_US_FERRY_TO (Saipan): WW2_AI_US_FERRY_SHIPS (1) Liberty ship from the free ones (empty,
//   not in a task force), the one with the highest id, so no mainland or forward shuttle changes its job and the ships
//   kept for the first target stay kept. It loads at the hub (Pearl Harbor), leaving it 2 defenders, and carries them to
//   Saipan. If Saipan is lost, its duty ends and it goes back to the Liberty pool.
// The mark is the ship's script data <WW2_FERRY> (saved with the unit; no change to saves). Ferry ships never join a
// task force, a strike, the beachhead or the shuttles (AI_ww2USIsShuttle), and the stuck-transport rule leaves them
// alone. They sail loaded to the far end and empty back; every decision pushes a move or a skip, so a ship cannot
// loop, with at most one path search per decision. Loaded with nowhere to go for WW2_AI_STUCK_TRANSPORT_TURNS (5) turns,
// or in a port with no reason to sail, it puts its troops ashore. Logged in WW2_Transports.log as "ferry ...".
// Cost: once a turn a pass over the nation's units; a pass over its cities when a ferry looks for an Australian port.
// ------------------------------------------------------------------------------------------------------------------
static const char* WW2_FERRY_MARK = "<WW2_FERRY>";

// the ship type of this nation's ferry, -1 for a nation with none (human, or not the Commonwealth or the USA)
static int ww2FerryUnitType(const CvPlayerAI& kPlayer)
{
	static int s_iTransport = -2;
	static int s_iLiberty = -2;
	if (s_iTransport == -2)
	{
		s_iTransport = GC.getInfoTypeForString("UNIT_TRANSPORT", true);
		s_iLiberty = GC.getInfoTypeForString("UNIT_LIBERTY_SHIP", true);
	}
	if (kPlayer.isHuman() || !kPlayer.isAlive())
	{
		return -1;
	}
	if (kPlayer.getID() == (PlayerTypes)2)
	{
		return s_iTransport;
	}
	return kPlayer.AI_isWW2America() ? s_iLiberty : -1;
}

// the US ferry's far end: Saipan while the US holds it and the hub (NULL otherwise)
static CvCity* ww2USFerryEnd(const CvPlayerAI& kPlayer)
{
	static int s_iPlot = -2; // read once: the define does not change during a game
	if (s_iPlot == -2)
	{
		s_iPlot = ww2DefinePlot("WW2_AI_US_FERRY_TO");
	}
	CvPlot* pPlot = ww2Plot(s_iPlot);
	CvCity* pCity = (pPlot != NULL) ? pPlot->getPlotCity() : NULL;
	CvCity* pHub = kPlayer.AI_ww2USHub();
	return (pCity != NULL && pCity->getOwnerINLINE() == kPlayer.getID() && pHub != NULL && pHub != pCity) ? pCity : NULL;
}

// the Commonwealth ferry's far end: the New Guinea army's base, else Port Moresby or the next own New Guinea city
static CvCity* ww2CWFerryEnd(const CvPlayerAI& kPlayer)
{
	CvCity* pTo = kPlayer.AI_ww2FrontBase(1);
	if (pTo == NULL || !pTo->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
	{
		pTo = kPlayer.AI_ww2FerryDestination();
	}
	return pTo;
}

// does New Guinea want troops now? (the campaign is on and its army is short, or a task force waits for troops there)
static bool ww2CWFerryNeeded(const CvPlayerAI& kPlayer, const CvCity* pTo)
{
	if (pTo == NULL)
	{
		return false;
	}
	if (kPlayer.AI_ww2FrontTarget(1) != NULL && kPlayer.AI_ww2FrontTroops(1, NULL, false) < 2 * ww2FrontDefine(1, "ARMY", 16))
	{
		return true;
	}
	CvCity* pForce = kPlayer.AI_ww2TaskForceTroopPort();
	return (pForce != NULL && pForce->getArea() == pTo->getArea());
}

// is this own city one of the Commonwealth ferry's Australian ports on this sea?
static bool ww2IsCWFerryPickup(const CvPlayerAI& kPlayer, const CvCity* pCity, int iSea)
{
	static int s_iFrom = -2;
	static int s_iMoresby = -2;
	if (s_iFrom == -2)
	{
		s_iFrom = ww2DefinePlot("WW2_AI_FERRY_FROM");
		s_iMoresby = ww2DefinePlot("WW2_AI_GUINEA_CITY_1");
	}
	CvPlot* pFrom = ww2Plot(s_iFrom);
	CvPlot* pMoresby = ww2Plot(s_iMoresby);
	if (pCity == NULL || pFrom == NULL || pMoresby == NULL || pCity->getOwnerINLINE() != kPlayer.getID() || pCity->getArea() != pFrom->getArea()
		|| stepDistance(pCity->getX_INLINE(), pCity->getY_INLINE(), pMoresby->getX_INLINE(), pMoresby->getY_INLINE()) > ww2Define("WW2_AI_CW_FERRY_RANGE", 12))
	{
		return false;
	}
	return ww2CityOnWater(pCity, iSea);
}

// the Australian port with the most landing troops waiting (ties: nearest to the far end); NULL if none
static CvCity* ww2CWFerryPickup(const CvPlayerAI& kPlayer, int iSea, const CvCity* pTo, const CvCity* pExclude, int& iTroops)
{
	iTroops = -1;
	CvCity* pBest = NULL;
	int iBestDistance = MAX_INT;
	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (pLoopCity == pExclude || !ww2IsCWFerryPickup(kPlayer, pLoopCity, iSea))
		{
			continue;
		}
		int iHere = ww2IdleLandingTroops(pLoopCity->plot(), kPlayer.getID());
		int iDistance = (pTo != NULL) ? stepDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pTo->getX_INLINE(), pTo->getY_INLINE()) : 0;
		if (iHere > iTroops || (iHere == iTroops && iDistance < iBestDistance))
		{
			iTroops = iHere;
			iBestDistance = iDistance;
			pBest = pLoopCity;
		}
	}
	return pBest;
}

bool CvPlayerAI::AI_ww2IsFerryShip(const CvUnit* pUnit) const
{
	if (pUnit == NULL || pUnit->getOwnerINLINE() != getID() || pUnit->getDomainType() != DOMAIN_SEA)
	{
		return false;
	}
	int iType = ww2FerryUnitType(*this);
	if (iType < 0 || pUnit->getUnitType() != (UnitTypes)iType)
	{
		return false;
	}
	AI_ww2UpdateFerries();
	return pUnit->getScriptData() == WW2_FERRY_MARK;
}

// once a turn: count the ferry ships, end the US ferry when Saipan is not ours, fill an empty place
void CvPlayerAI::AI_ww2UpdateFerries() const
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2FerryTurn == iTurn)
	{
		return;
	}
	m_iWW2FerryTurn = iTurn;
	int iType = ww2FerryUnitType(*this);
	if (iType < 0)
	{
		return;
	}
	bool bUS = AI_isWW2America();
	CvCity* pHome = NULL; // a new ferry ship is the free one nearest this city (US: the hub, where it loads)
	int iWant = 0;
	if (bUS)
	{
		if (ww2USFerryEnd(*this) != NULL)
		{
			iWant = std::max(0, GC.getDefineINT("WW2_AI_US_FERRY_SHIPS"));
			pHome = AI_ww2USHub();
		}
	}
	else
	{
		iWant = std::max(0, GC.getDefineINT("WW2_AI_CW_FERRY_SHIPS"));
		pHome = AI_ww2FerryDestination();
		if (pHome == NULL)
		{
			pHome = AI_ww2FerryPort();
		}
	}
	int iHave = 0;
	std::vector<int> aiFree; // US: the free Liberty ships, to keep the ones held for the first target
	int iLoop;
	for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
	{
		if (pLoopUnit->getUnitType() != (UnitTypes)iType)
		{
			continue;
		}
		if (pLoopUnit->getScriptData() == WW2_FERRY_MARK)
		{
			if (iHave >= iWant)
			{
				// Saipan lost (or fewer wanted): back to the pool
				pLoopUnit->setScriptData("");
				ww2ShuttleLog(pLoopUnit, "ferry duty ends, back to the pool:", NULL, pLoopUnit->getCargo());
				continue;
			}
			iHave++;
		}
		else if (bUS && pLoopUnit->AI_getUnitAIType() == UNITAI_ASSAULT_SEA && AI_ww2TaskForceIndex(pLoopUnit) < 0)
		{
			aiFree.push_back(pLoopUnit->getID());
		}
	}
	if (iHave >= iWant || pHome == NULL)
	{
		return;
	}
	// build 36: no new Commonwealth ferry ship while New Guinea needs nobody (AI_ww2FerryMove lets idle ones go)
	if (!bUS && !ww2CWFerryNeeded(*this, ww2CWFerryEnd(*this)))
	{
		return;
	}
	std::sort(aiFree.begin(), aiFree.end());
	int iFirst = bUS ? std::min((int)aiFree.size(), ww2USFirstTargetShips(*this)) : 0; // the oldest stay kept for the first target
	while (iHave < iWant)
	{
		CvUnit* pBest = NULL;
		int iBestValue = MAX_INT;
		for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
		{
			if (pLoopUnit->getUnitType() != (UnitTypes)iType || pLoopUnit->AI_getUnitAIType() != UNITAI_ASSAULT_SEA || pLoopUnit->isCargo()
				|| pLoopUnit->hasCargo() || !pLoopUnit->getScriptData().empty() || AI_ww2TaskForceIndex(pLoopUnit) >= 0
				|| !ww2CityOnWater(pHome, ww2SeaArea(pLoopUnit->plot())))
			{
				continue;
			}
			if (iFirst > 0 && std::find(aiFree.begin(), aiFree.begin() + iFirst, pLoopUnit->getID()) != aiFree.begin() + iFirst)
			{
				continue;
			}
			int iValue = bUS ? -pLoopUnit->getID() : stepDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pHome->getX_INLINE(), pHome->getY_INLINE());
			if (iValue < iBestValue)
			{
				iBestValue = iValue;
				pBest = pLoopUnit;
			}
		}
		if (pBest == NULL)
		{
			return; // none free now: looked for again next turn
		}
		pBest->setScriptData(WW2_FERRY_MARK);
		ww2ShuttleLog(pBest, "joins ferry duty, base", pHome, 0);
		iHave++;
	}
}

// load the landing troops (bGuns: and the artillery) on the ship's tile, leaving the city iKeep land defenders (not those
// flown to Midway)
static void ww2FerryLoad(CvUnit* pShip, int iKeep, bool bGuns)
{
	CvPlayerAI& kPlayer = GET_PLAYER(pShip->getOwnerINLINE());
	int iDefenders = 0;
	std::vector<CvUnit*> apTroops;
	CLLNode<IDInfo>* pNode = pShip->plot()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pShip->plot()->nextUnitNode(pNode);
		if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != pShip->getOwnerINLINE() || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->isCargo())
		{
			continue;
		}
		if (pLoopUnit->canDefend())
		{
			iDefenders++;
		}
		if ((bGuns ? ww2IsRallyTroop(pLoopUnit) : ww2IsLandingTroop(pLoopUnit)) && !kPlayer.AI_ww2WantedAtMidway(pLoopUnit))
		{
			apTroops.push_back(pLoopUnit);
		}
	}
	for (size_t i = 0; i < apTroops.size() && iDefenders > iKeep; i++)
	{
		CvUnit* pTroop = apTroops[i];
		if (pShip->cargoSpaceAvailable(pTroop->getSpecialUnitType(), DOMAIN_LAND) <= 0)
		{
			break;
		}
		if (!pTroop->canLoadUnit(pShip, pShip->plot()))
		{
			continue;
		}
		if (pTroop->getGroup()->getNumUnits() > 1)
		{
			pTroop->joinGroup(NULL);
		}
		pTroop->getGroup()->clearMissionQueue();
		pTroop->setTransportUnit(pShip);
		if (pTroop->canDefend())
		{
			iDefenders--;
		}
	}
}

bool CvUnitAI::AI_ww2FerryMove()
{
	if (isHuman() || getDomainType() != DOMAIN_SEA || isCargo())
	{
		return false;
	}
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	if (!kPlayer.AI_ww2IsFerryShip(this))
	{
		return false;
	}
	bool bUS = kPlayer.AI_isWW2America();
	int iSea = ww2SeaArea(plot());
	CvCity* pTo = bUS ? ww2USFerryEnd(kPlayer) : ww2CWFerryEnd(kPlayer);
	if (pTo != NULL && !ww2CityOnWater(pTo, iSea))
	{
		pTo = NULL;
	}
	CvCity* pHub = bUS ? kPlayer.AI_ww2USHub() : NULL;
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() != getOwnerINLINE())
	{
		pHere = NULL;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iStuckTurns = std::max(1, GC.getDefineINT("WW2_AI_STUCK_TRANSPORT_TURNS"));
	int iTroops;

	// repairs in port first
	if (pHere != NULL && getDamage() * 4 >= maxHitPoints())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// at the far end: put the troops ashore and sail back empty
	if (pHere != NULL && pHere == pTo)
	{
		int iUnloaded = ww2UnloadLandCargo(this);
		m_iWW2GatherTurn = -1;
		CvCity* pBack = bUS ? pHub : ww2CWFerryPickup(kPlayer, iSea, pTo, NULL, iTroops);
		if (pBack != NULL && pBack != pHere && generatePath(pBack->plot(), 0, true))
		{
			ww2ShuttleLog(this, (iUnloaded > 0) ? "ferry unloaded, back to" : "ferry back to", pBack, iUnloaded);
			getGroup()->pushMission(MISSION_MOVE_TO, pBack->getX_INLINE(), pBack->getY_INLINE());
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// in a port where it loads (US: the hub; Commonwealth: an Australian port)
	if (pHere != NULL && (bUS ? (pHere == pHub) : ww2IsCWFerryPickup(kPlayer, pHere, iSea)))
	{
		if (pTo == NULL || (!bUS && !ww2CWFerryNeeded(kPlayer, pTo)))
		{
			// nowhere to go, or New Guinea needs nobody now: wait here, on duty, with nobody aboard
			if (hasCargo())
			{
				int iUnloaded = ww2UnloadLandCargo(this);
				ww2ShuttleLog(this, "ferry waits, unloaded in", pHere, iUnloaded);
			}
			// build 36: after WW2_AI_STUCK_TRANSPORT_TURNS (5) idle turns a Commonwealth ship leaves ferry duty and sails to
			// the port with the most troops waiting. In the game of 28 Dec 2026 two Transports waited in Horn Island for 56
			// turns. When New Guinea needs troops again, AI_ww2UpdateFerries takes the nearest free ones back.
			if (!bUS)
			{
				if (m_iWW2GatherTurn < 0)
				{
					m_iWW2GatherTurn = iTurn;
				}
				else if (iTurn - m_iWW2GatherTurn >= iStuckTurns)
				{
					m_iWW2GatherTurn = -1;
					setScriptData("");
					CvCity* pBusy = NULL;
					int iMost = 0;
					int iCityLoop;
					for (CvCity* pLoopCity = kPlayer.firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iCityLoop))
					{
						if (pLoopCity == pHere || !ww2CityOnWater(pLoopCity, iSea))
						{
							continue;
						}
						int iWaiting = ww2IdleLandingTroops(pLoopCity->plot(), getOwnerINLINE()) - ww2PortGarrison(pLoopCity, 2);
						if (iWaiting > iMost && generatePath(pLoopCity->plot(), 0, true))
						{
							iMost = iWaiting;
							pBusy = pLoopCity;
						}
					}
					ww2ShuttleLog(this, "ferry idle too long, off duty, to", pBusy, 0);
					if (pBusy != NULL && generatePath(pBusy->plot(), 0, true))
					{
						getGroup()->pushMission(MISSION_MOVE_TO, pBusy->getX_INLINE(), pBusy->getY_INLINE());
						return true;
					}
					return false; // the usual orders for a transport
				}
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
			m_iWW2GatherTurn = -1;
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		if (!hasCargo())
		{
			m_iWW2GatherTurn = -1; // build 36: it may still hold the first idle turn
		}
		ww2FerryLoad(this, ww2PortGarrison(pHere, 2), !bUS); // the New Guinea army takes its guns along; US artillery stays (build 24)
		int iAboard = getCargo();
		if (iAboard > 0 && m_iWW2GatherTurn < 0)
		{
			m_iWW2GatherTurn = iTurn;
		}
		bool bFull = (cargoSpaceAvailable(NO_SPECIALUNIT, DOMAIN_LAND) <= 0);
		int iWait = std::max(1, GC.getDefineINT("WW2_AI_US_SHUTTLE_WAIT"));
		if (iAboard > 0 && (bFull || iTurn - m_iWW2GatherTurn >= iWait))
		{
			if (generatePath(pTo->plot(), 0, true))
			{
				m_iWW2GatherTurn = -1;
				ww2ShuttleLog(this, "ferry sails to", pTo, iAboard);
				getGroup()->pushMission(MISSION_MOVE_TO, pTo->getX_INLINE(), pTo->getY_INLINE());
				return true;
			}
			if (iTurn - m_iWW2GatherTurn >= iStuckTurns)
			{
				int iUnloaded = ww2UnloadLandCargo(this);
				m_iWW2GatherTurn = -1;
				ww2ShuttleLog(this, "ferry has no way there, unloaded in", pHere, iUnloaded);
			}
		}
		else if (iAboard == 0 && !bUS)
		{
			// nothing here: another Australian port with at least two more troops waiting
			CvCity* pOther = ww2CWFerryPickup(kPlayer, iSea, pTo, pHere, iTroops);
			if (pOther != NULL && iTroops >= ww2IdleLandingTroops(plot(), getOwnerINLINE()) + 2 && generatePath(pOther->plot(), 0, true))
			{
				m_iWW2GatherTurn = -1;
				ww2ShuttleLog(this, "ferry to pick up in", pOther, 0);
				getGroup()->pushMission(MISSION_MOVE_TO, pOther->getX_INLINE(), pOther->getY_INLINE());
				return true;
			}
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// at sea or in another port: loaded to the far end, otherwise to a port where it loads
	m_iWW2GatherTurn = -1;
	CvCity* pGoal = (hasCargo() && pTo != NULL) ? pTo : (bUS ? pHub : ww2CWFerryPickup(kPlayer, iSea, pTo, NULL, iTroops));
	if (pGoal != NULL && pGoal != pHere && generatePath(pGoal->plot(), 0, true))
	{
		if (pHere != NULL) // log departures from a port, not every new order at sea
		{
			ww2ShuttleLog(this, "ferry heads for", pGoal, getCargo());
		}
		getGroup()->pushMission(MISSION_MOVE_TO, pGoal->getX_INLINE(), pGoal->getY_INLINE());
		return true;
	}
	if (pHere != NULL && hasCargo())
	{
		int iUnloaded = ww2UnloadLandCargo(this); // no way on from this port
		ww2ShuttleLog(this, "ferry cannot sail on, unloaded in", pHere, iUnloaded);
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// build 30 (Tigran, 21 Dec 2026: "can we encourage MacArthur joining task force on board of transport?"). The AI US's
// MacArthur may sail with a task force: one that is forming in a port of his team, has a target, and has at least
// WW2_AI_MACARTHUR_TF_WARSHIPS warships with a carrier among them. He boards one of its transports in port, after its
// troops (he takes only room left over), stays aboard while it forms and sails, and goes ashore into the target city
// once his side holds it (CvUnitAI::AI_ww2MacArthurMove). A ship sunk under him still kills him for good (CvGameCoreUtils).
// Cost: a pass over the AI US task forces (at most 3, about 20 ships each) when his AI moves or he is loaded.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// build 36: the landing troops aboard a transport (not MacArthur, guns or garrisons), 0 for any other ship
static int ww2LandingTroopsAboard(const CvUnit* pShip)
{
	int iTroops = 0;
	if (ww2ShipClass(pShip) == WW2SHIP_TRANSPORT && pShip->hasCargo())
	{
		std::vector<CvUnit*> aAboard;
		pShip->getCargoUnits(aAboard);
		for (size_t j = 0; j < aAboard.size(); j++)
		{
			if (aAboard[j]->getUnitType() != getWW2MacArthurType() && ww2IsLandingTroop(aAboard[j]))
			{
				iTroops++;
			}
		}
	}
	return iTroops;
}

static bool ww2MacArthurTaskForceOK(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	if (!kPlayer.AI_isWW2America() || kPlayer.isHuman() || kTF.iState != WW2TF_FORMING || kTF.iTargetPlot < 0
		|| (kTF.iFlags & WW2TF_FLAG_GUARD)) // build 35: not on the transports to Midway
	{
		return false;
	}
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
	if (pStaging == NULL || !pStaging->isCity() || pStaging->getTeam() != kPlayer.getTeam())
	{
		return false;
	}
	WW2TaskForceCount kAll;
	ww2CountTaskForce(kPlayer, kTF, NULL, kAll);
	if (kAll.warships() < ww2Define("WW2_AI_MACARTHUR_TF_WARSHIPS", 6) || kAll.aiClass[WW2SHIP_CARRIER] < 1)
	{
		return false;
	}
	// build 36: with troops aboard its transports in that port, not only on the way there
	int iTroops = 0;
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit != NULL && pUnit->plot() == pStaging)
		{
			iTroops += ww2LandingTroopsAboard(pUnit);
		}
	}
	return iTroops >= ww2Define("WW2_AI_MACARTHUR_TF_TROOPS", 2);
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 36; Tigran, 29 Dec 2026: "He can be in sea but only with Task Force with Liberty Ships
// and GIs. Never alone."): is his ship in proper company? On its tile are at least
// WW2_AI_MACARTHUR_ESCORTS warships of its task force, and WW2_AI_MACARTHUR_TF_TROOPS landing troops aboard; the troops are not asked
// for while they land or once the stack is on its way home.
// ------------------------------------------------------------------------------------------------------------------
static bool ww2MacArthurCompany(CvPlayerAI& kPlayer, const CvUnit* pShip)
{
	CvWW2TaskForce* pTF = (pShip != NULL) ? kPlayer.AI_ww2TaskForceAt(kPlayer.AI_ww2TaskForceIndex(pShip)) : NULL;
	if (pTF == NULL)
	{
		return false;
	}
	int iWarships = 0;
	int iTroops = 0;
	for (size_t i = 0; i < pTF->aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(pTF->aiMembers[i]);
		if (pUnit != NULL && pUnit->plot() == pShip->plot())
		{
			int iClass = ww2ShipClass(pUnit);
			if (iClass == WW2SHIP_CARRIER || iClass == WW2SHIP_BATTLESHIP || iClass == WW2SHIP_CRUISER || iClass == WW2SHIP_DESTROYER)
			{
				iWarships++;
			}
			iTroops += ww2LandingTroopsAboard(pUnit);
		}
	}
	return iWarships >= ww2Define("WW2_AI_MACARTHUR_ESCORTS", 2)
		&& (pTF->iState == WW2TF_SOFTENING || pTF->iState == WW2TF_LANDING || pTF->iState == WW2TF_RETURNING
			|| iTroops >= ww2Define("WW2_AI_MACARTHUR_TF_TROOPS", 2));
}

// The stack that carries him without that company (its escorts sunk, its troops lost, a ship cut off, a task force given up at
// sea) sails to the nearest port of his team, and he goes ashore there; in port he goes ashore before it sails. Computer
// America only. Cost: one comparison for every other ship; a path to three ports at most, only while he is stranded.
bool CvUnitAI::AI_ww2MacArthurShipHome()
{
	if (isHuman() || getDomainType() != DOMAIN_SEA)
	{
		return false;
	}
	CvUnit* pMac = getWW2MacArthur();
	if (pMac == NULL || pMac->getOwnerINLINE() != getOwnerINLINE())
	{
		return false;
	}
	CvUnit* pShip = pMac->getTransportUnit();
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (pShip == NULL || pShip->getGroup() != getGroup() || pMac->isCombat() || ww2MacArthurCompany(kOwner, pShip))
	{
		return false;
	}
	if (plot()->isCity() && plot()->getTeam() == getTeam())
	{
		CvWW2TaskForce* pTF = kOwner.AI_ww2TaskForceAt(kOwner.AI_ww2TaskForceIndex(pShip));
		if (pTF != NULL && pTF->iState == WW2TF_FORMING && ww2Plot(pTF->iStagingPlot) == plot())
		{
			return false; // it forms here and stays in port; AI_ww2MacArthurAboard decides
		}
		pMac->setTransportUnit(NULL);
		logWW2MacArthur(CvString::format("AI: MacArthur goes ashore in %s: his ship has no task force with escorts and troops around it", ww2CityText(plot()).GetCString()));
		return false;
	}
	std::vector<std::pair<int, int> > aPorts; // (distance, plot index) of his team's ports on this sea
	for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
	{
		CvPlayer& kAlly = GET_PLAYER((PlayerTypes)iP);
		if (!kAlly.isAlive() || kAlly.getTeam() != getTeam())
		{
			continue;
		}
		int iLoop;
		for (CvCity* pCity = kAlly.firstCity(&iLoop); pCity != NULL; pCity = kAlly.nextCity(&iLoop))
		{
			if (ww2CityOnWater(pCity, ww2SeaArea(plot())))
			{
				aPorts.push_back(std::make_pair(plotDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()), ww2PlotIndex(pCity->plot())));
			}
		}
	}
	std::sort(aPorts.begin(), aPorts.end());
	for (size_t i = 0; i < aPorts.size() && i < 3; i++)
	{
		CvPlot* pPort = ww2Plot(aPorts[i].second);
		if (pPort == NULL || !generatePath(pPort, 0, true))
		{
			continue;
		}
		CvPlot* pBefore = plot();
		logWW2MacArthur(CvString::format("AI: MacArthur's ship is without a task force with escorts and troops at (%d,%d) and sails to %s", getX_INLINE(), getY_INLINE(), ww2CityText(pPort).GetCString()));
		getGroup()->pushMission(MISSION_MOVE_TO, pPort->getX_INLINE(), pPort->getY_INLINE());
		if (plot() == pBefore && getGroup()->readyToMove())
		{
			getGroup()->pushMission(MISSION_SKIP); // the move was refused: not asked again this turn
		}
		return true;
	}
	return false; // no port in reach: its usual orders
}

bool CvPlayerAI::AI_ww2MacArthurMayBoard(const CvUnit* pTransport)
{
	if (pTransport == NULL || ww2ShipClass(pTransport) != WW2SHIP_TRANSPORT)
	{
		return false;
	}
	CvWW2TaskForce* pTF = AI_ww2TaskForceAt(AI_ww2TaskForceIndex(pTransport));
	return pTF != NULL && pTransport->plot() == ww2Plot(pTF->iStagingPlot) && ww2MacArthurTaskForceOK(*this, *pTF);
}

// a transport of a task force he may join, in port where he stands and with room left, NULL if none
CvUnit* CvPlayerAI::AI_ww2MacArthurTransportHere(const CvUnit* pMac)
{
	for (size_t t = 0; t < m_aWW2TaskForces.size(); t++)
	{
		CvWW2TaskForce& kTF = m_aWW2TaskForces[t];
		if (ww2Plot(kTF.iStagingPlot) != pMac->plot() || !ww2MacArthurTaskForceOK(*this, kTF))
		{
			continue;
		}
		for (size_t i = 0; i < kTF.aiMembers.size(); i++)
		{
			CvUnit* pUnit = getUnit(kTF.aiMembers[i]);
			if (pUnit != NULL && pUnit->plot() == pMac->plot() && ww2ShipClass(pUnit) == WW2SHIP_TRANSPORT
				&& pUnit->cargoSpaceAvailable(pMac->getSpecialUnitType(), DOMAIN_LAND) > 0 && pMac->canLoadUnit(pUnit, pMac->plot()))
			{
				return pUnit;
			}
		}
	}
	return NULL;
}

// the nearest staging port, on his own land and within WW2_AI_MACARTHUR_TF_RANGE tiles, of a task force he may join
CvPlot* CvPlayerAI::AI_ww2MacArthurStagingNear(const CvUnit* pMac)
{
	CvPlot* pBest = NULL;
	int iBest = ww2Define("WW2_AI_MACARTHUR_TF_RANGE", 12) + 1;
	for (size_t t = 0; t < m_aWW2TaskForces.size(); t++)
	{
		CvWW2TaskForce& kTF = m_aWW2TaskForces[t];
		CvPlot* pStaging = ww2Plot(kTF.iStagingPlot);
		if (pStaging == NULL || pStaging == pMac->plot() || pStaging->area() != pMac->area() || !ww2MacArthurTaskForceOK(*this, kTF))
		{
			continue;
		}
		int iDist = plotDistance(pMac->getX_INLINE(), pMac->getY_INLINE(), pStaging->getX_INLINE(), pStaging->getY_INLINE());
		if (iDist < iBest)
		{
			iBest = iDist;
			pBest = pStaging;
		}
	}
	return pBest;
}

// while he is aboard: 1 stay aboard (his ship's task force is forming in port, or he is at sea), 0 go ashore in port;
// pAshore is the task force's target city when his side holds it and it is next to his ship
int CvPlayerAI::AI_ww2MacArthurAboard(const CvUnit* pMac, CvPlot*& pAshore)
{
	pAshore = NULL;
	CvUnit* pShip = pMac->getTransportUnit();
	CvWW2TaskForce* pTF = (pShip != NULL) ? AI_ww2TaskForceAt(AI_ww2TaskForceIndex(pShip)) : NULL;
	if (pTF != NULL)
	{
		CvPlot* pTarget = ww2Plot(pTF->iTargetPlot);
		if (pTarget != NULL && pTarget->isCity() && pTarget->getTeam() == getTeam()
			&& stepDistance(pMac->getX_INLINE(), pMac->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) == 1)
		{
			pAshore = pTarget;
		}
	}
	if (pMac->plot()->isWater())
	{
		return 1; // build 36: AI_ww2MacArthurShipHome takes a ship without company to port
	}
	// build 36: its stack has its orders to sail and leaves this turn, with escorts and troops
	if (pTF != NULL && pTF->iState == WW2TF_SAILING && ww2MacArthurCompany(*this, pShip))
	{
		return 1;
	}
	// build 32: he also stays aboard for the turn or two in which it looks for a new target
	return (pTF != NULL && pTF->iState == WW2TF_FORMING && (pTF->iTargetPlot < 0 || ww2MacArthurTaskForceOK(*this, *pTF))) ? 1 : 0;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 32; Tigran, 23 Dec 2026: "make him occasionally load into transports and be part of
// task forces. Even with risk of death"). In the logged games of builds 30 to 32 he never boarded once: US task forces
// form at Wake, Johnston, Tarawa or Kwajalein, islands he could not walk to from Brisbane, San Francisco or Manila,
// and their transports were full of troops. Now, each turn a strong task force forms (ww2MacArthurTaskForceOK), he
// has a WW2_AI_MACARTHUR_TF_CHANCE percent chance to fly out to its port and go aboard; with no place free the
// weakest troop stays behind in the port. Not once he governs Japan, and not to a port with enemies within 2 tiles.
// Computer America only. Cost: a die roll and the task force's transports, on a turn it forms; no path search.
// ------------------------------------------------------------------------------------------------------------------
static void ww2MacArthurJoins(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF)
{
	if (!ww2MacArthurTaskForceOK(kPlayer, kTF))
	{
		return;
	}
	CvUnit* pMac = getWW2MacArthur();
	if (pMac == NULL || pMac->getOwnerINLINE() != kPlayer.getID() || pMac->isCargo() || pMac->isCombat() || isWW2MacArthurInTokyo(pMac))
	{
		return;
	}
	CvPlot* pStaging = ww2Plot(kTF.iStagingPlot); // a city of his team (ww2MacArthurTaskForceOK)
	CvUnit* pShip = NULL;
	CvUnit* pStays = NULL; // the weakest troop, and its ship, when every transport is full
	CvUnit* pFullShip = NULL;
	int iTroops = 0; // build 36
	for (size_t i = 0; i < kTF.aiMembers.size(); i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit != NULL && pUnit->plot() == pStaging)
		{
			iTroops += ww2LandingTroopsAboard(pUnit);
		}
	}
	for (size_t i = 0; i < kTF.aiMembers.size() && pShip == NULL; i++)
	{
		CvUnit* pUnit = kPlayer.getUnit(kTF.aiMembers[i]);
		if (pUnit == NULL || pUnit->plot() != pStaging || ww2ShipClass(pUnit) != WW2SHIP_TRANSPORT)
		{
			continue;
		}
		if (pUnit->cargoSpaceAvailable(pMac->getSpecialUnitType(), DOMAIN_LAND) > 0)
		{
			pShip = pUnit;
			continue;
		}
		std::vector<CvUnit*> aCargo;
		pUnit->getCargoUnits(aCargo);
		for (size_t j = 0; j < aCargo.size(); j++)
		{
			if (aCargo[j]->getDomainType() == DOMAIN_LAND && (!ww2IsLandingTroop(aCargo[j]) || iTroops > ww2Define("WW2_AI_MACARTHUR_TF_TROOPS", 2)) // build 36: enough troops stay aboard with him
				&& (pStays == NULL || ww2BoardingValue(aCargo[j]) < ww2BoardingValue(pStays)))
			{
				pStays = aCargo[j];
				pFullShip = pUnit;
			}
		}
	}
	if (pShip == NULL && pStays == NULL)
	{
		return;
	}
	if (kPlayer.AI_getPlotDanger(pStaging, 2, false) > 0)
	{
		return;
	}
	// build 36: more likely to a force bound for Manila, or for a city within a task force's reach of it
	int iChance = ww2Define("WW2_AI_MACARTHUR_TF_CHANCE", 10);
	if (ww2PhilippinesPush(kPlayer) && ww2IsPhilippinesStep(ww2Plot(kTF.iTargetPlot)))
	{
		iChance = std::max(iChance, GC.getDefineINT("WW2_AI_MACARTHUR_PHILIPPINES_CHANCE"));
	}
	if (GC.getGameINLINE().getSorenRandNum(100, "WW2 MacArthur joins a task force") >= iChance)
	{
		return;
	}
	CvString szFrom = ww2CityText(pMac->plot());
	CvString szStays;
	if (pShip == NULL)
	{
		pShip = pFullShip;
		szStays.Format(", %S stays behind", pStays->getName().GetCString());
		pStays->setTransportUnit(NULL);
	}
	if (pMac->plot() != pStaging)
	{
		doWW2MacArthurMoveTo(pMac, pStaging->getPlotCity());
	}
	pMac->setTransportUnit(pShip);
	if (pMac->getTransportUnit() == pShip)
	{
		CvPlot* pTarget = ww2Plot(kTF.iTargetPlot);
		logWW2MacArthur(CvString::format("AI: MacArthur from %s boards %S in %s to sail with its task force for %s%s", szFrom.GetCString(),
			pShip->getName().GetCString(), ww2CityText(pStaging).GetCString(), ww2CityText(pTarget).GetCString(), szStays.GetCString()));
		kPlayer.AI_ww2TaskForceLog(kTF, "MacArthur is aboard");
	}
}

// his task force's target is in his side's hands: he goes ashore into it, if his ship is next to it and it has a
// defender. Done here because the task force picks its next target now and may sail on before he moves.
static void ww2MacArthurAshore(CvPlayerAI& kPlayer, CvWW2TaskForce& kTF, CvCity* pCity)
{
	CvUnit* pMac = getWW2MacArthur();
	if (pMac == NULL || kPlayer.isHuman() || pMac->getOwnerINLINE() != kPlayer.getID() || !pMac->isCargo() || pMac->isCombat()
		|| kPlayer.AI_ww2TaskForceAt(kPlayer.AI_ww2TaskForceIndex(pMac->getTransportUnit())) != &kTF
		|| stepDistance(pMac->getX_INLINE(), pMac->getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()) != 1
		|| pCity->plot()->getNumDefenders(pCity->getOwnerINLINE()) <= 0)
	{
		return;
	}
	logWW2MacArthur(CvString::format("AI: MacArthur goes ashore from his task force into %s", ww2CityText(pCity->plot()).GetCString()));
	doWW2MacArthurMoveTo(pMac, pCity);
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 31): the Commonwealth's land campaigns, task forces on land. Tigran: "One simple thing about
// Rangoon will be to take it by land, given Indian resources of Commonwealth ... you could create a land "Task Force"
// and simulate Burma campaign." In five AI-only games Rangoon fell between turns 122 and 148, always from the sea: the
// Commonwealth's objective was Rangoon all game, but it never had an army in India.
// AI Commonwealth (player 2) only, from WW2_AI_BURMA_FIRST_TURN, while Japan or another enemy holds a city of the chain
// Calcutta - Akyab - Rangoon (WW2_AI_BURMA_CITY_1 to 3):
// - the same rules serve New Guinea (front 1: Port Moresby - Lae - Wewak - Hollandia; Tigran: "New Guinea and Burma must
//   be the main Commonwealth preoccupation"), fed from Australia by the Air Transport of Horn Island (ww2FlyToCity).
// - target: the first enemy city of the chain; base: the own city nearest to it on the same land.
// - attack troops, guns and reserves in own cities within WW2_AI_BURMA_RANGE of the base walk to the base; every city
//   keeps 2 defenders. Its airlifts go there too (AI_ww2TroopFront), and its cities there train for it (CvCityAI).
// - at the base they wait until WW2_AI_BURMA_TROOPS are there with WW2_AI_BURMA_RATIO % of the known defenders'
//   strength (WW2_AI_BURMA_ALWAYS troops always go), then march as one stack to the best tile next to the target.
// - next to it they bombard, then attack; too weak, they walk back to the base.
// Every decision pushes a mission or leaves the unit to the old rules, so the group loop cannot spin.
// Cost: nothing for other nations; for the Commonwealth a pass over its cities per land attack unit.
// ------------------------------------------------------------------------------------------------------------------

// build 31 (Tigran: "designate historically named KMT decisions with couple of artillery to follow ... vinegar Joe"): the
// divisions and guns of Nationalist China's Burma army, known by name (CvWWIIEventManager.ww2BurmaRoster names them)
static bool ww2IsBurmaRoster(const CvUnit* pUnit)
{
	static const wchar* s_aszName[9] = {L"New 38th Division", L"New 22nd Division", L"New 30th Division", L"14th Division", L"50th Division",
		L"200th Division", L"4th Artillery Regiment", L"5th Artillery Regiment", L"12th Artillery Regiment"};
	if (pUnit->getOwnerINLINE() != (PlayerTypes)3 || pUnit->getDomainType() != DOMAIN_LAND)
	{
		return false;
	}
	CvWString szName = pUnit->getNameNoDesc();
	for (int iI = 0; iI < 9; iI++)
	{
		if (wcscmp(szName.GetCString(), s_aszName[iI]) == 0)
		{
			return true;
		}
	}
	return false;
}

static bool ww2IsFrontTroop(const CvUnit* pUnit)
{
	if (isWW2Helicopter(pUnit->getUnitType()))
	{
		return false; // build 32: a medevac and Garrison transport, not a front troop (CvUnitAI::AI_ww2HelicopterMove)
	}
	if (pUnit->getOwnerINLINE() == (PlayerTypes)3)
	{
		return ww2IsBurmaRoster(pUnit);
	}
	return ww2IsRallyTroop(pUnit) || (pUnit->getDomainType() == DOMAIN_LAND && pUnit->canFight() && pUnit->AI_getUnitAIType() == UNITAI_RESERVE);
}

CvPlot* CvPlayerAI::AI_ww2FrontTarget(int iFront) const
{
	if (getID() != ((iFront == 3) ? 3 : ((iFront == 2) ? 0 : 2)) || isHuman() || !isAlive() || GC.getGameINLINE().getGameTurn() < ww2FrontDefine(iFront, "FIRST_TURN", 34))
	{
		return NULL;
	}
	// WWII in the Pacific+ (Tigranes, build 31; Tigran: "15th army needs artillery reinforcements"): front 2 is computer
	// Japan's road from Mandalay to Myitkyina. The Allies won 30 of 33 quests there because Japan never marched north.
	// Same rules as the Commonwealth's armies, until the quest's last turn; its guns and infantry come by Tokyo's one
	// airlift a turn (AI_ww2Airlift). No city trains for it and no unit is given.
	// Front 3: Nationalist China's named divisions, from Kunming to Myitkyina, with the same last turn.
	if (iFront >= 2 && GC.getGameINLINE().getGameTurn() > ww2FrontDefine(iFront, "LAST_TURN", 86))
	{
		return NULL;
	}
	for (int i = 0; i < 8; i++)
	{
		// after Rangoon the Commonwealth goes on to Mandalay and Myitkyina, until the last turn of the Myitkyina quest
		if (iFront == 0 && i >= 3 && GC.getGameINLINE().getGameTurn() > ww2FrontDefine(iFront, "NORTH_UNTIL", 86))
		{
			break;
		}
		// build 32 (Tigran said yes to computer Britain and China attacking Myitkyina with the Marauders): from
		// WW2_AI_BURMA_NORTH_FIRST until the quest ends, with Calcutta and Akyab safe, Myitkyina comes before Rangoon
		if (iFront == 0 && i == 2 && GC.getGameINLINE().getGameTurn() >= ww2FrontDefine(iFront, "NORTH_FIRST", 70)
			&& GC.getGameINLINE().getGameTurn() <= ww2FrontDefine(iFront, "NORTH_UNTIL", 86))
		{
			CvPlot* pNorth = ww2FrontPlot(iFront, 4);
			if (pNorth != NULL && pNorth->getPlotCity() != NULL && atWar(pNorth->getTeam(), getTeam()))
			{
				return pNorth;
			}
		}
		CvPlot* pPlot = ww2FrontPlot(iFront, i);
		if (pPlot != NULL && pPlot->getPlotCity() != NULL && atWar(pPlot->getTeam(), getTeam()))
		{
			return pPlot;
		}
	}
	return NULL;
}

// WWII in the Pacific+ (Tigranes, build 31; Tigran: "hand the entire Burma to Japanese AI from start and let them fight"):
// Myitkyina surrenders with Mandalay (CvWWIIEventManager.ww2MyitkyinaSurrender). While computer Japan holds both, its
// guns and infantry are flown to Myitkyina and stay there until the quest's last turn.
CvCity* CvPlayerAI::AI_ww2FrontHold(int iFront) const
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (iFront != 2 || getID() != 0 || isHuman() || !isAlive() || iTurn < ww2FrontDefine(iFront, "FIRST_TURN", 34) || iTurn > ww2FrontDefine(iFront, "LAST_TURN", 86))
	{
		return NULL;
	}
	CvCity* pLast = NULL;
	for (int i = 0; i < 8; i++)
	{
		CvPlot* pPlot = ww2FrontPlot(iFront, i);
		if (pPlot == NULL)
		{
			continue;
		}
		if (pPlot->getPlotCity() == NULL || pPlot->getOwnerINLINE() != getID())
		{
			return NULL;
		}
		pLast = pPlot->getPlotCity();
	}
	return pLast;
}

CvCity* CvPlayerAI::AI_ww2FrontBase(int iFront) const
{
	CvPlot* pTarget = AI_ww2FrontTarget(iFront);
	if (pTarget == NULL)
	{
		return AI_ww2FrontHold(iFront);
	}
	if (iFront == 3)
	{
		// China's army gathers in Kunming, where the road to Burma starts
		CvPlot* pKunming = ww2Plot(ww2DefinePlot("WW2_AI_CHINA_BURMA_BASE"));
		CvCity* pGather = (pKunming != NULL) ? pKunming->getPlotCity() : NULL;
		return (pGather != NULL && pGather->getOwnerINLINE() == getID()) ? pGather : NULL;
	}
	CvPlot* pFirst = ww2FrontPlot(iFront, 0);
	CvCity* pBest = NULL;
	int iBest = MAX_INT;
	int iLoop;
	for (CvCity* pLoopCity = firstCity(&iLoop); pLoopCity != NULL; pLoopCity = nextCity(&iLoop))
	{
		if (pLoopCity->getArea() != pTarget->getArea())
		{
			continue;
		}
		// Calcutta (railroads, factories) or Port Moresby before another city at the same distance
		int iDistance = 2 * plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
		if (pLoopCity->plot() == pFirst)
		{
			iDistance -= 3;
		}
		if (iDistance < iBest)
		{
			iBest = iDistance;
			pBest = pLoopCity;
		}
	}
	return pBest;
}

static bool ww2InFrontRange(const CvPlot* pPlot, const CvCity* pBase, int iFront)
{
	return pBase != NULL && pPlot->getArea() == pBase->getArea()
		&& plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pBase->getX_INLINE(), pBase->getY_INLINE()) <= ww2FrontDefine(iFront, "RANGE", 24);
}

// build 31 (Tigran: "Singapore should not be task force forming spot. British must surrender it, remember? You can make
// Ceylon rally point"): true for the port where no AI Commonwealth task force or invasion gathers (WW2_AI_UK_NO_STAGING)
bool CvPlayerAI::AI_ww2NoStagingPort(const CvCity* pCity) const
{
	if (getID() != 2 || isHuman() || pCity == NULL)
	{
		return false;
	}
	return ww2PlotIndex(pCity->plot()) == ww2DefinePlot("WW2_AI_UK_NO_STAGING");
}

CvCity* CvPlayerAI::AI_ww2FerryPort() const
{
	if (getID() != 2 || isHuman())
	{
		return NULL;
	}
	CvPlot* pPlot = ww2Plot(ww2DefinePlot("WW2_AI_FERRY_FROM"));
	CvCity* pCity = (pPlot != NULL) ? pPlot->getPlotCity() : NULL;
	return (pCity != NULL && pCity->getOwnerINLINE() == getID()) ? pCity : NULL;
}

// Port Moresby, or the next own city of New Guinea when it is lost; NULL when all are lost
CvCity* CvPlayerAI::AI_ww2FerryDestination() const
{
	for (int i = 0; i < 8; i++)
	{
		CvPlot* pPlot = ww2FrontPlot(1, i);
		if (pPlot != NULL && pPlot->getPlotCity() != NULL && pPlot->getOwnerINLINE() == getID())
		{
			return pPlot->getPlotCity();
		}
	}
	return NULL;
}

int CvPlayerAI::AI_ww2FrontOfCity(const CvCity* pCity) const
{
	if (getID() != 2 || isHuman())
	{
		return -1;
	}
	for (int iFront = 0; iFront < 2; iFront++)
	{
		if (ww2InFrontRange(pCity->plot(), AI_ww2FrontBase(iFront), iFront))
		{
			return iFront;
		}
	}
	// Australia feeds New Guinea through the ferry, or the fleet at Weipa when New Guinea is lost
	CvCity* pFerry = AI_ww2FerryPort();
	return (pFerry != NULL && pFerry->getArea() == pCity->getArea() && AI_ww2FrontTarget(1) != NULL) ? 1 : -1;
}

// bFeeders: New Guinea's troops waiting in Australia count too
int CvPlayerAI::AI_ww2FrontTroops(int iFront, int* piGuns, bool bFeeders) const
{
	int iTroops = 0;
	int iGuns = 0;
	CvCity* pBase = AI_ww2FrontBase(iFront);
	if (pBase == NULL && iFront == 1 && AI_ww2FrontTarget(1) != NULL)
	{
		// build 34: Rabaul, on an island with no own city, is taken from the sea: its army is the troops around Port
		// Moresby (or the next own New Guinea city), so the ferry and the airlift stop once enough are there
		pBase = AI_ww2FerryDestination();
	}
	CvCity* pHold = AI_ww2FrontHold(iFront); // only the units in the city that is held count
	CvCity* pFerry = (bFeeders && iFront == 1) ? AI_ww2FerryPort() : NULL;
	if (pBase != NULL || pFerry != NULL)
	{
		int iLoop;
		for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
		{
			if (!pLoopUnit->isCargo() && ww2IsFrontTroop(pLoopUnit) && (pHold == NULL || pLoopUnit->plot() == pHold->plot())
				&& (ww2InFrontRange(pLoopUnit->plot(), pBase, iFront) || (pFerry != NULL && pLoopUnit->getArea() == pFerry->getArea())))
			{
				iTroops++;
				if (pLoopUnit->AI_getUnitAIType() == UNITAI_COLLATERAL)
				{
					iGuns++;
				}
			}
		}
		for (CvCity* pLoopCity = firstCity(&iLoop); pLoopCity != NULL; pLoopCity = nextCity(&iLoop))
		{
			UnitAITypes eAI = pLoopCity->isProductionUnit() ? pLoopCity->getProductionUnitAI() : NO_UNITAI;
			if ((eAI == UNITAI_ATTACK || eAI == UNITAI_ATTACK_CITY || eAI == UNITAI_COUNTER || eAI == UNITAI_COLLATERAL)
				&& (pHold == NULL || pLoopCity == pHold) && (ww2InFrontRange(pLoopCity->plot(), pBase, iFront) || (pFerry != NULL && pLoopCity->getArea() == pFerry->getArea())))
			{
				iTroops++;
				if (eAI == UNITAI_COLLATERAL)
				{
					iGuns++;
				}
			}
		}
	}
	if (piGuns != NULL)
	{
		*piGuns = iGuns;
	}
	return iTroops;
}

// WWII in the Pacific+ (Tigranes, build 33): the computer Commonwealth flies its New Guinea army over from Horn Island by the
// ordinary airlift, one unit a turn, while the army there is short. Until build 32 land units could paradrop from a city with
// an Air Transport; Tigran, 25 Dec 2026: "remove paradrop completely". The city keeps 2 defenders.
static bool ww2FlyToCity(CvUnitAI* pUnit, CvCity* pTo)
{
	if (pUnit->plot()->getNumDefenders(pUnit->getOwnerINLINE()) <= 2 || !pUnit->canAirliftAt(pUnit->plot(), pTo->getX_INLINE(), pTo->getY_INLINE()))
	{
		return false;
	}
	CvString szLine;
	szLine.Format("turn %d: %S flies from %s to %s\n", GC.getGameINLINE().getGameTurn(), CvWString(pUnit->getName()).GetCString(),
		ww2CityText(pUnit->plot()).GetCString(), ww2CityText(pTo->plot()).GetCString());
	gDLL->logMsg("WW2_LandCampaign.log", szLine);
	pUnit->joinGroup(NULL);
	return pUnit->airlift(pTo->getX_INLINE(), pTo->getY_INLINE());
}

// this nation's troops already on the tiles next to the target
static int ww2FrontSiege(const CvPlot* pTarget, PlayerTypes ePlayer, const CvPlot* pNotHere, int* piStrength, int* piGuns)
{
	*piGuns = 0;
	int iCount = 0;
	*piStrength = 0;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iI);
		if (pLoopPlot == NULL || pLoopPlot == pNotHere || pLoopPlot->isWater())
		{
			continue;
		}
		CLLNode<IDInfo>* pNode = pLoopPlot->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pLoopPlot->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == ePlayer && ww2IsFrontTroop(pLoopUnit))
			{
				iCount++;
				*piGuns += (pLoopUnit->getUnitInfo().getBombardRate() > 0) ? 1 : 0;
				*piStrength += pLoopUnit->currCombatStr(NULL, NULL);
			}
		}
	}
	return iCount;
}

// build 32: the strength of this group and of every other nation's troops next to the target that fight its owner, in percent
// of the group's own (100: alone; at most 200, so an army half as strong as it should be never storms). Lets the
// Commonwealth, China and America count on each other before Myitkyina. Cost: 8 tiles, once per group next to its target.
static int ww2JointSiegePercent(const CvPlot* pTarget, const CvSelectionGroup* pGroup)
{
	int iOwn = 0;
	int iOthers = 0;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iI);
		if (pLoopPlot == NULL || pLoopPlot->isWater())
		{
			continue;
		}
		CLLNode<IDInfo>* pNode = pLoopPlot->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pLoopPlot->nextUnitNode(pNode);
			if (pLoopUnit == NULL || pLoopUnit->getDomainType() != DOMAIN_LAND || !pLoopUnit->canFight())
			{
				continue;
			}
			if (pLoopUnit->getGroup() == pGroup)
			{
				iOwn += pLoopUnit->currCombatStr(NULL, NULL);
			}
			else if (pLoopUnit->getOwnerINLINE() != pGroup->getOwnerINLINE() && atWar(pLoopUnit->getTeam(), pTarget->getTeam()))
			{
				iOthers += pLoopUnit->currCombatStr(NULL, NULL);
			}
		}
	}
	return (iOwn > 0) ? std::min(200, 100 + (iOthers * 100) / iOwn) : 100;
}

// build 32: the strength of all other nations' troops next to the target that fight its owner
static int ww2OtherSiegeStrength(const CvPlot* pTarget, PlayerTypes ePlayer)
{
	int iStrength = 0;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iI);
		if (pLoopPlot == NULL || pLoopPlot->isWater())
		{
			continue;
		}
		CLLNode<IDInfo>* pNode = pLoopPlot->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pLoopPlot->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->canFight()
				&& pLoopUnit->getOwnerINLINE() != ePlayer && atWar(pLoopUnit->getTeam(), pTarget->getTeam()))
			{
				iStrength += pLoopUnit->currCombatStr(NULL, NULL);
			}
		}
	}
	return iStrength;
}

// build 32 (Tigran said yes to China waiting in Kunming until Britain is ready): how many of its own turns, each with full
// moves, a group needs to a tile next to the target. 0: it is there; -1: no way.
static int ww2SiegeTurns(const CvUnit* pUnit, const CvPlot* pTarget)
{
	if (plotDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) <= 1)
	{
		return 0;
	}
	int iBest = -1;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iI);
		int iPathTurns = 0;
		if (pLoopPlot == NULL || pLoopPlot->isWater() || pLoopPlot->isImpassable() || pLoopPlot->isCity()
			|| pLoopPlot->getArea() != pUnit->getArea() || pLoopPlot->isVisibleEnemyUnit(pUnit)
			|| !pUnit->generatePath(pLoopPlot, MOVE_MAX_MOVES, false, &iPathTurns))
		{
			continue;
		}
		if (iBest == -1 || iPathTurns < iBest)
		{
			iBest = iPathTurns;
		}
	}
	return iBest;
}

// an army marches as fast as its slowest unit
static const CvUnit* ww2SlowestUnit(const std::vector<CvUnit*>& apArmy)
{
	const CvUnit* pSlowest = NULL;
	for (size_t i = 0; i < apArmy.size(); i++)
	{
		if (pSlowest == NULL || apArmy[i]->baseMoves() < pSlowest->baseMoves())
		{
			pSlowest = apArmy[i];
		}
	}
	return pSlowest;
}

enum WW2PartnerState
{
	WW2PARTNER_NONE = 0,	// a human player, another target, no base or no way: it cannot come
	WW2PARTNER_GATHERS,		// at its base, too few units or guns
	WW2PARTNER_READY,		// at its base, enough units and guns to march
	WW2PARTNER_COMING		// on the road, or next to the target
};

// WWII in the Pacific+ (Tigranes, build 36): has an army of the joint attack the guns it needs, and the infantry to guard them
// on the road? On turn 73 of a build 36 game the Commonwealth left with 4 guns; one reached Myitkyina, and the walls stayed
// up. Now it takes WW2_AI_BURMA_GUNS, with two other units for each, and only after WW2_AI_CHINA_BURMA_WAIT_UNTIL does the
// old number (WW2_AI_LAND_GUNS) do. China needs WW2_AI_CHINA_BURMA_GUNS as before.
static bool ww2JointGunsReady(int iFront, int iGuns, int iUnits)
{
	if (iFront == 3)
	{
		return iGuns >= ww2FrontDefine(3, "GUNS", 2);
	}
	int iNeeded = ww2Define("WW2_AI_LAND_GUNS", 3);
	if (GC.getGameINLINE().getGameTurn() <= ww2FrontDefine(3, "WAIT_UNTIL", 80))
	{
		iNeeded = std::max(iNeeded, ww2FrontDefine(0, "GUNS", 6));
	}
	return iGuns >= iNeeded && iUnits - iGuns >= 2 * iNeeded;
}

// build 32: what the other army of the joint attack on Myitkyina does: the computer Commonwealth's (front 0) for China, and
// China's (front 3) for the Commonwealth. Everything is read from the map, so nothing has to be saved. Cost: one pass over
// that nation's units and up to 8 short paths, only while both nations want the same town (turns 70 to 86).
static int ww2JointPartner(PlayerTypes ePartner, const CvPlot* pTarget, int& iStrength, int& iTurns)
{
	iStrength = 0;
	iTurns = -1;
	CvPlayerAI& kPartner = GET_PLAYER(ePartner);
	int iFront = (ePartner == (PlayerTypes)3) ? 3 : 0;
	if (kPartner.AI_ww2FrontTarget(iFront) != pTarget)
	{
		return WW2PARTNER_NONE;
	}
	CvCity* pBase = kPartner.AI_ww2FrontBase(iFront);
	if (pBase == NULL)
	{
		return WW2PARTNER_NONE;
	}
	int iBaseDistance = plotDistance(pBase->getX_INLINE(), pBase->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
	std::vector<CvUnit*> apHome;
	CvUnit* pField = NULL;
	int iHome = 0;
	int iFieldStrength = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = kPartner.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPartner.nextUnit(&iLoop))
	{
		if (pLoopUnit->isCargo() || !ww2IsFrontTroop(pLoopUnit))
		{
			continue;
		}
		if (pLoopUnit->plot() == pBase->plot())
		{
			iHome++;
			if (pLoopUnit->getDamage() < 40)
			{
				apHome.push_back(pLoopUnit);
			}
			continue;
		}
		CvSelectionGroup* pGroup = pLoopUnit->getGroup();
		int iDistance = plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
		// an army that walks back to its base has the mission AI "group"
		if (pLoopUnit->plot()->isCity() || iDistance > iBaseDistance || pGroup->getNumUnits() < 3 || pGroup->AI_getMissionAIType() == MISSIONAI_GROUP)
		{
			continue;
		}
		iFieldStrength += pLoopUnit->currCombatStr(NULL, NULL);
		if (pField == NULL || pGroup->getNumUnits() > pField->getGroup()->getNumUnits())
		{
			pField = pLoopUnit;
		}
	}
	if (pField != NULL)
	{
		iTurns = ww2SiegeTurns(pField, pTarget);
		if (iTurns >= 0)
		{
			iStrength = iFieldStrength;
			return WW2PARTNER_COMING;
		}
	}
	const CvUnit* pSlowest = ww2SlowestUnit(apHome);
	// the garrison stays in the city, as in AI_ww2LandCampaignMove
	int iStay = std::max(0, ww2FrontDefine(iFront, "KEEP", 2) - (pBase->plot()->getNumDefenders(ePartner) - iHome)) - (iHome - (int)apHome.size());
	while (iStay > 0 && !apHome.empty())
	{
		apHome.pop_back();
		iStay--;
	}
	int iGuns = 0;
	for (size_t i = 0; i < apHome.size(); i++)
	{
		iGuns += (apHome[i]->getUnitInfo().getBombardRate() > 0) ? 1 : 0;
		iStrength += apHome[i]->currCombatStr(NULL, NULL);
	}
	if (pSlowest == NULL || (int)apHome.size() < ww2FrontDefine(iFront, "TROOPS", 6) || GC.getGameINLINE().getGameTurn() < ww2FrontDefine(iFront, "MARCH_TURN", 0)
		|| !ww2JointGunsReady(iFront, iGuns, (int)apHome.size()))
	{
		iStrength = 0;
		return WW2PARTNER_GATHERS;
	}
	iTurns = ww2SiegeTurns(pSlowest, pTarget);
	if (iTurns <= 0)
	{
		iStrength = 0;
		return WW2PARTNER_NONE;
	}
	return WW2PARTNER_READY;
}

// WWII in the Pacific+ (Tigranes, build 36): the garrison of Myitkyina as the two armies of the joint attack know it. Each
// used to go by its own knowledge: on turn 73 of a build 36 game China and the Commonwealth both set out against a guess of
// 12000 and met 35153. Now what one of them sees or remembers, the other knows too. bSeen false: nobody has seen it, and
// the guess counts double, because Tokyo keeps up to 12 units there.
static int ww2JointKnownStrength(const CvPlot* pTarget, bool& bSeen)
{
	int iKnown = 0;
	int iMet = 0;
	for (int iI = 2; iI <= 3; iI++)
	{
		const CvPlayerAI& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (kLoop.isAlive())
		{
			iKnown = std::max(iKnown, ww2DefenderStrength(pTarget, kLoop.getTeam()));
			iMet = std::max(iMet, kLoop.AI_ww2MetStrength(ww2PlotIndex(pTarget)));
		}
	}
	if (iKnown <= 0)
	{
		iKnown = iMet;
	}
	bSeen = (iKnown > 0);
	return bSeen ? iKnown : 2 * ww2Define("WW2_AI_LAND_UNSEEN_STRENGTH", 12000);
}

// neither army sets out against a garrison nobody has seen, until WW2_AI_CHINA_BURMA_WAIT_UNTIL: then the guess has to do
static bool ww2JointMayMarch(bool bSeen)
{
	return bSeen || GC.getGameINLINE().getGameTurn() > ww2FrontDefine(3, "WAIT_UNTIL", 80);
}

// build 32: are both armies together strong enough? By the Commonwealth's own bar and what it knows of the garrison, for
// both nations, so that one never sets out on a sum the other does not accept.
static bool ww2JointStrongEnough(int iBothStrength, const CvPlot* pTarget)
{
	bool bSeen = false;
	int iKnown = ww2JointKnownStrength(pTarget, bSeen);
	return ww2JointMayMarch(bSeen) && iBothStrength * 100 >= iKnown * ww2FrontDefine(0, "RATIO", 130);
}

// WWII in the Pacific+ (Tigranes, build 36): one plane a turn scouts Myitkyina for the joint attack, from the turns before the
// march until the quest ends, as long as neither army sees the town. What it sees is noted for both. The first plane of
// computer America, the Commonwealth or China in range that is healthy and can still move flies. Cost: integer checks.
bool CvUnitAI::AI_ww2ScoutBurmaTown()
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iPlayer = getOwnerINLINE();
	if (getDomainType() != DOMAIN_AIR || iPlayer < 1 || iPlayer > 3 || isHuman() || isCargo() || hasMoved() || !canMove() || getDamage() >= 40
		|| iTurn < ww2FrontDefine(0, "NORTH_FIRST", 70) - 5 || iTurn > ww2FrontDefine(3, "LAST_TURN", 86)
		|| ww2Define("WW2_AI_BURMA_SCOUT", 1) <= 0)
	{
		return false;
	}
	CvPlot* pTown = ww2FrontPlot(3, 0);
	if (pTown == NULL || pTown->getPlotCity() == NULL || !atWar(getTeam(), pTown->getTeam()) || !canReconAt(plot(), pTown->getX_INLINE(), pTown->getY_INLINE()))
	{
		return false;
	}
	for (int iI = 1; iI <= 3; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive() && pTown->isVisible(GET_PLAYER((PlayerTypes)iI).getTeam(), false))
		{
			return false;
		}
	}
	TeamTypes eTeam = getTeam();
	CvWString szName = getName();
	int iX = getX_INLINE();
	int iY = getY_INLINE();
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	getGroup()->pushMission(MISSION_RECON, pTown->getX_INLINE(), pTown->getY_INLINE());
	// the plane may be lost on the way: only local values from here on
	int iSeen = ww2DefenderStrength(pTown, eTeam);
	if (iSeen > 0)
	{
		GET_PLAYER((PlayerTypes)2).AI_ww2SetMetStrength(ww2PlotIndex(pTown), iSeen);
		GET_PLAYER((PlayerTypes)3).AI_ww2SetMetStrength(ww2PlotIndex(pTown), iSeen);
	}
	CvString szLine;
	szLine.Format("turn %d: %S from (%d,%d) scouts %s: garrison strength %d\n", iTurn, szName.GetCString(), iX, iY, ww2CityText(pTown).GetCString(), iSeen);
	gDLL->logMsg("WW2_LandCampaign.log", szLine);
	return true;
}

bool CvUnitAI::AI_ww2LandCampaignMove()
{
	bool bJapan = (getOwnerINLINE() == (PlayerTypes)0);
	bool bChina = (getOwnerINLINE() == (PlayerTypes)3);
	if ((getOwnerINLINE() != (PlayerTypes)2 && !bJapan && !bChina) || isHuman() || isCargo() || !ww2IsFrontTroop(this))
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iPathTurns = 0;
	CvCity* pHere = plot()->getPlotCity();
	bool bOwnCity = (pHere != NULL && pHere->getOwnerINLINE() == getOwnerINLINE());
	CvPlot* pTarget = NULL;
	CvCity* pBase = NULL;
	// Myitkyina's garrison: strikes at good odds, else stays; a unit too many in Mandalay joins it while it is short
	CvCity* pHold = bJapan ? kOwner.AI_ww2FrontHold(2) : NULL;
	if (pHold != NULL)
	{
		int iArmy = ww2FrontDefine(2, "HOLD", 8);
		if (pHere == pHold)
		{
			// a surplus above the army (counted without this unit's order) follows the old rules
			if (kOwner.AI_ww2FrontTroops(2, NULL, false) > iArmy + 2)
			{
				return false;
			}
			if (plot()->getNumDefenders(getOwnerINLINE()) > ww2FrontDefine(2, "KEEP", 2) && AI_anyAttack(1, 75))
			{
				return true;
			}
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP, plot());
			return true;
		}
		if (!bOwnCity || pHere->getArea() != pHold->getArea() || plotDistance(getX_INLINE(), getY_INLINE(), pHold->getX_INLINE(), pHold->getY_INLINE()) > 4
			|| plot()->getNumDefenders(getOwnerINLINE()) <= ww2FrontDefine(2, "KEEP", 2) || kOwner.AI_getPlotDanger(plot(), 2, false) > 0
			|| kOwner.AI_ww2FrontTroops(2, NULL, false) >= iArmy || !generatePath(pHold->plot(), 0, true, &iPathTurns) || iPathTurns > 6)
		{
			return false;
		}
		if (getGroup()->getNumUnits() > 1)
		{
			joinGroup(NULL);
		}
		CvString szHold;
		szHold.Format("turn %d: %S walks from %s to hold %s\n", iTurn, CvWString(getName()).GetCString(), ww2CityText(plot()).GetCString(), ww2CityText(pHold->plot()).GetCString());
		gDLL->logMsg("WW2_LandCampaign.log", szHold);
		getGroup()->pushMission(MISSION_MOVE_TO, pHold->getX_INLINE(), pHold->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pHold->plot());
		return true;
	}
	int iFront = bChina ? 3 : (bJapan ? 2 : 0);
	int iFrontEnd = bChina ? 4 : (bJapan ? 3 : 2);
	for (; iFront < iFrontEnd; iFront++)
	{
		pTarget = kOwner.AI_ww2FrontTarget(iFront);
		pBase = (pTarget != NULL) ? kOwner.AI_ww2FrontBase(iFront) : NULL;
		if (ww2InFrontRange(plot(), pBase, iFront))
		{
			break;
		}
		pBase = NULL;
	}
	if (pBase == NULL && (bJapan || bChina))
	{
		return false;
	}
	if (pBase == NULL)
	{
		// Australia: to Weipa, and over to New Guinea while the army there is short
		CvCity* pFerry = kOwner.AI_ww2FerryPort();
		if (!bOwnCity && pTarget != NULL && pTarget->getArea() == getArea() && getGroup()->getNumUnits() >= 3
			&& plotDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) <= 1)
		{
			iFront = 1; // landed next to the target with no city left on the island: attack below
		}
		else if (!bOwnCity || pFerry == NULL || pFerry->getArea() != getArea() || kOwner.AI_ww2FrontTarget(1) == NULL)
		{
			return false;
		}
		else
		{
		// the base next to the fighting first (Lae once it is ours, "major staging ground as in real life"), else Port Moresby
		CvCity* pTo = kOwner.AI_ww2FrontBase(1);
		if (pTo == NULL)
		{
			pTo = kOwner.AI_ww2FerryDestination();
		}
		if (pHere == pFerry)
		{
			if (pTo == NULL)
			{
				return false; // all of New Guinea is lost: the fleet takes them
			}
			if (kOwner.AI_ww2FrontTroops(1, NULL, false) >= ww2FrontDefine(1, "ARMY", 16))
			{
				return false; // for the fleet
			}
			if (!hasMoved() && ww2FlyToCity(this, pTo))
			{
				return true;
			}
			if (plot()->getNumDefenders(getOwnerINLINE()) > 2 && !hasMoved()
				&& (pHere->getMaxAirlift() <= 0 || ww2IdleLandingTroops(plot(), getOwnerINLINE()) > 4))
			{
				return false; // no airlift here, or more than the next few flights need: the fleet and the old rules
			}
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP, plot());
			return true;
		}
		if (kOwner.AI_ww2TaskForceTroopPort() == pHere || kOwner.AI_ww2PortKeepsTroops(plot()) || kOwner.AI_ww2HoldCity() == pHere
			|| ww2IdleLandingTroops(pFerry->plot(), getOwnerINLINE()) >= ww2FrontDefine(1, "ARMY", 16)
			|| plot()->getNumDefenders(getOwnerINLINE()) <= 2 || kOwner.AI_getPlotDanger(plot(), 2, false) > 0
			|| !generatePath(pFerry->plot(), 0, true, &iPathTurns) || iPathTurns > 20)
		{
			return false;
		}
		if (getGroup()->getNumUnits() > 1)
		{
			joinGroup(NULL);
		}
		getGroup()->pushMission(MISSION_MOVE_TO, pFerry->getX_INLINE(), pFerry->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pFerry->plot());
		return true;
		}
	}
	int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
	int iGroup = getGroup()->getNumUnits();
	int iKnown = kOwner.AI_ww2KnownStrength(pTarget);
	int iRatio = ww2FrontDefine(iFront, "RATIO", 110);
	int iKeep = ww2FrontDefine(iFront, "KEEP", 2); // defenders that stay in each city
	CvString szLine;

	// 1. in another own city: walk to the base
	if (bOwnCity && pHere != pBase)
	{
		if (kOwner.AI_ww2HoldCity() == pHere || kOwner.AI_ww2PortKeepsTroops(plot()) || !pHere->AI_isDefended(0) || kOwner.AI_getPlotDanger(plot(), 2, false) > 0)
		{
			return false;
		}
		int iSpare = plot()->getNumDefenders(getOwnerINLINE()) - iKeep;
		if (iSpare <= 0 && iFront == 1)
		{
			// New Guinea's garrison stays off the ships (Port Moresby fell in every game)
			if (AI_anyAttack(1, 75))
			{
				return true;
			}
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP, plot());
			return true;
		}
		if (iSpare <= 0 || !generatePath(pBase->plot(), 0, true, &iPathTurns) || iPathTurns > 15)
		{
			return false;
		}
		bool bWhole = (iGroup <= iSpare);
		CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
		while (pNode != NULL && bWhole)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = getGroup()->nextUnitNode(pNode);
			bWhole = (pLoopUnit != NULL && ww2IsFrontTroop(pLoopUnit));
		}
		if (!bWhole && iGroup > 1)
		{
			joinGroup(NULL);
			iGroup = 1;
		}
		szLine.Format("turn %d: %d unit(s), first %S, walk from %s to %s, %d turns\n", iTurn, iGroup, CvWString(getName()).GetCString(),
			ww2CityText(plot()).GetCString(), ww2CityText(pBase->plot()).GetCString(), iPathTurns);
		gDLL->logMsg("WW2_LandCampaign.log", szLine);
		getGroup()->pushMission(MISSION_MOVE_TO, pBase->getX_INLINE(), pBase->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pBase->plot());
		return true;
	}

	// build 32: Myitkyina is attacked by the Commonwealth and China together
	bool bJoint = ((bChina || (iFront == 0 && getOwnerINLINE() == (PlayerTypes)2)) && pTarget == ww2FrontPlot(3, 0));
	int iPartner = WW2PARTNER_NONE;
	int iPartnerStrength = 0;
	int iPartnerTurns = -1;

	// 2. next to the target: bombard, attack, wait for the guns, or go back
	if (!bOwnCity && iDistance <= 1)
	{
		if (iGroup < 3)
		{
			return false;
		}
		if (bJoint)
		{
			iPartner = ww2JointPartner(bChina ? (PlayerTypes)2 : (PlayerTypes)3, pTarget, iPartnerStrength, iPartnerTurns);
		}
		bool bPartnerNear = (iPartner >= WW2PARTNER_READY && iPartnerTurns <= 2);
		if (pTarget->isVisible(getTeam(), false))
		{
			kOwner.AI_ww2SetMetStrength(ww2PlotIndex(pTarget), iKnown);
		}
		int iJoint = ww2JointSiegePercent(pTarget, getGroup());
		int iCompare = (getGroup()->AI_compareStacks(pTarget, true) * iJoint) / 100; // build 32: with the allies next to it
		int iOdds = getGroup()->AI_attackOdds(pTarget, true);
		int iDefense = pTarget->getPlotCity()->getDefenseModifier(false);
		int iGuns = 0;
		for (CLLNode<IDInfo>* pGunNode = getGroup()->headUnitNode(); pGunNode != NULL; pGunNode = getGroup()->nextUnitNode(pGunNode))
		{
			CvUnit* pGun = ::getUnit(pGunNode->m_data);
			iGuns += (pGun != NULL && pGun->getUnitInfo().getBombardRate() > 0) ? 1 : 0;
		}
		szLine.Format("turn %d: %d units (%d guns) next to %s, defenses %d, our strength %d percent of theirs (allies make it %d percent of our own), best odds %d\n", iTurn, iGroup, iGuns,
			ww2CityText(pTarget).GetCString(), iDefense, iCompare, iJoint, iOdds);
		gDLL->logMsg("WW2_LandCampaign.log", szLine);
		// build 32: in the second build 32 game China's army shelled the town alone for three turns, at a quarter of its
		// strength, and was destroyed. With no ally there or near it goes home before it is caught.
		if (bChina && iCompare < 60 && iJoint <= 100 && !bPartnerNear && pBase != NULL && generatePath(pBase->plot(), 0, true, &iPathTurns) && iPathTurns <= 12)
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBase->getX_INLINE(), pBase->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pBase->plot());
			return true;
		}
		// AI_bombardCity asks only the unit that leads the group, and infantry led: in the next game five guns stood beside
		// Rangoon for seven turns without a shot. Any gun that can still lower the defenses fires now; the rest of the
		// army keeps its moves and may storm in the same turn.
		CvCity* pWalls = pTarget->getPlotCity();
		if (iOdds < 95 && pWalls->isBombardable(this))
		{
			for (CLLNode<IDInfo>* pGunNode = getGroup()->headUnitNode(); pGunNode != NULL; pGunNode = getGroup()->nextUnitNode(pGunNode))
			{
				CvUnit* pGun = ::getUnit(pGunNode->m_data);
				if (pGun != NULL && pGun->canMove() && pGun->canBombard(plot()) && pGun->bombardTarget(plot()) == pWalls)
				{
					getGroup()->pushMission(MISSION_BOMBARD);
					return true;
				}
			}
		}
		// In the 22 Dec 2026 game three armies (12, 9 and 18 units) were thrown away on Rangoon's walls: AI_bombardCity returns
		// false after a ranged bombardment, so they stormed in the same turn, at 65% defenses. Now the guns first bring the
		// defenses down to WW2_AI_LAND_STORM_DEFENSE, and an army without guns storms only a city it clearly outmatches.
		int iAttack = ww2FrontDefine(iFront, "ATTACK", 150);
		// Fortifications keep half their defense however long the guns fire: waiting longer only lets Japan reinforce, so
		// with the walls that low the army storms at the odds it marched with (WW2_AI_LAND_STORM_RATIO).
		bool bWallsDown = (iDefense <= std::max(ww2Define("WW2_AI_LAND_STORM_DEFENSE", 30), pWalls->getBuildingDefenseFloor() + ww2Define("WW2_AI_TF_FLOOR_MARGIN", 5)));
		if (bWallsDown && iGuns > 0)
		{
			iAttack = std::min(iAttack, ww2Define("WW2_AI_LAND_STORM_RATIO", 110));
		}
		if ((bWallsDown || iGuns == 0 || iOdds >= 90) && AI_stackAttackCity(1, (iAttack * 100) / iJoint, true))
		{
			return true;
		}
		if (AI_anyAttack(1, 75))
		{
			return true;
		}
		if ((iCompare < 60 || (iGuns == 0 && iCompare < iAttack)) && !bPartnerNear && pBase != NULL && generatePath(pBase->plot(), 0, true, &iPathTurns) && iPathTurns <= 6)
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBase->getX_INLINE(), pBase->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pBase->plot());
			return true;
		}
		AI_ww2PillageSupplyRoad(pTarget->getPlotCity()); // build 36
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	// 3. in the field, or at the base: how many can march
	int iSiegeStrength = 0;
	int iGuns = 0;
	int iSiege = ww2FrontSiege(pTarget, getOwnerINLINE(), plot(), &iSiegeStrength, &iGuns);
	int iStrength = iSiegeStrength;
	std::vector<CvUnit*> apArmy;
	const CvUnit* pSlowest = NULL;
	if (bOwnCity)
	{
		if (AI_anyAttack(1, 75))
		{
			return true;
		}
		int iTroops = 0;
		apArmy.push_back(this);
		CLLNode<IDInfo>* pNode = plot()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = plot()->nextUnitNode(pNode);
			if (pLoopUnit == NULL || pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->isCargo() || !ww2IsFrontTroop(pLoopUnit))
			{
				continue;
			}
			iTroops++;
			if (pLoopUnit != this && pLoopUnit->canMove() && pLoopUnit->getDamage() < 40)
			{
				apArmy.push_back(pLoopUnit);
			}
		}
		pSlowest = ww2SlowestUnit(apArmy);
		// the garrison stays in the city
		int iStay = std::max(0, iKeep - (plot()->getNumDefenders(getOwnerINLINE()) - iTroops)) - (iTroops - (int)apArmy.size());
		while (iStay > 0 && apArmy.size() > 1)
		{
			apArmy.pop_back();
			iStay--;
		}
		for (size_t i = 0; i < apArmy.size(); i++)
		{
			iStrength += apArmy[i]->currCombatStr(NULL, NULL);
		}
	}
	else
	{
		if (iGroup < 4)
		{
			// landed from ships, a fort garrison or stragglers: the old rules near the target, else back to the army
			if (iDistance <= 2 || AI_getUnitAIType() == UNITAI_RESERVE || pBase == NULL || plotDistance(getX_INLINE(), getY_INLINE(), pBase->getX_INLINE(), pBase->getY_INLINE()) > 8)
			{
				return false;
			}
			if (AI_anyAttack(1, 75))
			{
				return true;
			}
			if (!generatePath(pBase->plot(), 0, true, &iPathTurns) || iPathTurns > 8)
			{
				return false;
			}
			getGroup()->pushMission(MISSION_MOVE_TO, pBase->getX_INLINE(), pBase->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pBase->plot());
			return true;
		}
		CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = getGroup()->nextUnitNode(pNode);
			if (pLoopUnit != NULL)
			{
				apArmy.push_back(pLoopUnit);
				iStrength += pLoopUnit->currCombatStr(NULL, NULL);
			}
		}
	}

	int iMarch = (int)apArmy.size();
	int iAll = iMarch + iSiege;
	for (size_t i = 0; i < apArmy.size(); i++)
	{
		iGuns += (apArmy[i]->getUnitInfo().getBombardRate() > 0) ? 1 : 0;
	}
	bool bSeen = (iKnown > 0);
	if (iKnown <= 0)
	{
		iKnown = ww2Define("WW2_AI_LAND_UNSEEN_STRENGTH", 12000); // nobody has seen the garrison: it is not empty
	}
	if (bJoint)
	{
		iKnown = ww2JointKnownStrength(pTarget, bSeen);
		iPartner = ww2JointPartner(bChina ? (PlayerTypes)2 : (PlayerTypes)3, pTarget, iPartnerStrength, iPartnerTurns);
	}
	bool bWait = false; // for the other army
	bool bGo;
	if (bOwnCity)
	{
		int iGunsNeeded = bChina ? ww2FrontDefine(iFront, "GUNS", 2) : ww2Define("WW2_AI_LAND_GUNS", 3);
		bool bReady = iTurn >= ww2FrontDefine(iFront, "MARCH_TURN", 0) && getDamage() < 40 && iMarch >= 2
			&& ((bJoint ? ww2JointGunsReady(iFront, iGuns, iAll) : (iGuns >= iGunsNeeded)) || iStrength >= iKnown * 3);
		bool bEnough = (iAll >= ww2FrontDefine(iFront, "TROOPS", 8));
		// build 36: no "always" for the joint attack. 16 units went against twice their strength and died there
		bGo = bReady && ((!bJoint && iAll >= ww2FrontDefine(iFront, "ALWAYS", 16)) || (bEnough && iStrength * 100 >= iKnown * iRatio))
			&& (!bJoint || ww2JointMayMarch(bSeen));
		if (bJoint)
		{
			// build 32: in the second build 32 game China stood before Myitkyina alone from turn 72 and was destroyed; the
			// Commonwealth came on turn 78. Now the army with the longer road leaves first and the other when it needs as
			// many turns as the first still does, so both arrive in the same turn. The Commonwealth moves before China.
			int iMyTurns = (pSlowest != NULL) ? ww2SiegeTurns(pSlowest, pTarget) : -1;
			bool bTogether = (bReady && bEnough && iPartner >= WW2PARTNER_READY && ww2JointStrongEnough(iStrength + iPartnerStrength, pTarget));
			if (bChina)
			{
				// Alone (a human Commonwealth, or one that cannot come) it goes only when it, with whoever is there already,
				// can win
				bGo = (bReady && bEnough && ww2JointMayMarch(bSeen) && (iStrength + ww2OtherSiegeStrength(pTarget, getOwnerINLINE())) * 100 >= iKnown * iRatio);
				if (!bGo && bTogether)
				{
					bGo = (iMyTurns > iPartnerTurns);
					bWait = !bGo;
				}
			}
			else
			{
				bGo = bGo || bTogether;
				// it waits for China until WW2_AI_CHINA_BURMA_WAIT_UNTIL, longer only for an army already on the road
				if (bGo && (bTogether || iPartner == WW2PARTNER_COMING) && iPartnerTurns > iMyTurns
					&& (iPartner == WW2PARTNER_COMING || iTurn <= ww2FrontDefine(3, "WAIT_UNTIL", 80)))
				{
					bGo = false;
					bWait = true;
				}
			}
		}
	}
	else
	{
		// already on the road: it turns back only when much too weak; the other army of the joint attack counts
		bGo = (iStrength + iPartnerStrength) * 100 >= iKnown * iRatio * 7 / 10;
		// China's army goes all the way ("let them try at least") while the Commonwealth's comes too
		bGo = bGo || (bChina && iMarch >= 4 && iPartner >= WW2PARTNER_READY);
	}

	// the tile next to the target: reachable, no enemy on it, soonest, best cover, no river in between
	CvPlot* pBestPlot = NULL;
	int iBestScore = MAX_INT;
	if (bGo)
	{
		if (bOwnCity)
		{
			// units of this group that stay behind leave it, the others join it
			std::vector<CvUnit*> apLeave;
			CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
			while (pNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = getGroup()->nextUnitNode(pNode);
				if (pLoopUnit != NULL && std::find(apArmy.begin(), apArmy.end(), pLoopUnit) == apArmy.end())
				{
					apLeave.push_back(pLoopUnit);
				}
			}
			for (size_t i = 0; i < apLeave.size(); i++)
			{
				apLeave[i]->joinGroup(NULL);
			}
			for (size_t i = 0; i < apArmy.size(); i++)
			{
				if (apArmy[i]->getGroup() != getGroup())
				{
					apArmy[i]->joinGroup(getGroup());
				}
			}
		}
		std::vector<int> aiCut; // build 36: from this road tile the army also cuts the city off
		kOwner.AI_ww2SupplyCutPlots(pTarget->getPlotCity(), aiCut);
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot* pLoopPlot = plotDirection(pTarget->getX_INLINE(), pTarget->getY_INLINE(), (DirectionTypes)iI);
			if (pLoopPlot == NULL || pLoopPlot->isWater() || pLoopPlot->isImpassable() || pLoopPlot->isCity()
				|| pLoopPlot->getArea() != getArea() || pLoopPlot->isVisibleEnemyUnit(this) || !generatePath(pLoopPlot, 0, true, &iPathTurns))
			{
				continue;
			}
			int iScore = 100 * iPathTurns - pLoopPlot->defenseModifier(getTeam(), false);
			if (pLoopPlot->isRiverCrossing(directionXY(pLoopPlot, pTarget)))
			{
				iScore += 40;
			}
			if (std::find(aiCut.begin(), aiCut.end(), ww2PlotIndex(pLoopPlot)) != aiCut.end())
			{
				iScore -= 60;
			}
			if (iScore < iBestScore)
			{
				iBestScore = iScore;
				pBestPlot = pLoopPlot;
			}
		}
	}
	if (bJoint && (pBestPlot != NULL || bWait || iTurn % 5 == 0))
	{
		static const char* s_aszPartner[4] = {"cannot come", "gathers", "is ready", "is on its way"};
		szLine.Format("turn %d: joint attack on %s: the army of %s %s, strength %d, %d turns away%s\n", iTurn, ww2CityText(pTarget).GetCString(),
			bChina ? "the Commonwealth" : "China", s_aszPartner[iPartner], iPartnerStrength, iPartnerTurns, bWait ? ": WAIT for it" : "");
		gDLL->logMsg("WW2_LandCampaign.log", szLine);
	}
	if (pBestPlot != NULL || iTurn % 5 == 0)
	{
		szLine.Format("turn %d: %s, target %s: %d can march of %d there, %d besieging, %d guns, strength %d against %d known%s\n", iTurn, bOwnCity ? "at the base" : "on the road",
			ww2CityText(pTarget).GetCString(), iMarch, plot()->getNumDefenders(getOwnerINLINE()), iSiege, iGuns, iStrength, iKnown,
			(pBestPlot != NULL) ? ": MARCH" : (bGo ? ": no way there" : ""));
		gDLL->logMsg("WW2_LandCampaign.log", szLine);
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pTarget);
		return true;
	}
	if (!bOwnCity)
	{
		// build 34: pBase is NULL for troops landed next to an island target with no own city there (Rabaul)
		if (pBase != NULL && generatePath(pBase->plot(), 0, true, &iPathTurns))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBase->getX_INLINE(), pBase->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pBase->plot());
			return true;
		}
		return false;
	}
	getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP, plot());
	return true;
}

// WWII in the Pacific+ (Tigranes, build 31): China's Burma army when the campaign above has no order for it. It holds the
// city it is in, walks back to Kunming from the field, and sends men to Myitkyina once China holds it. This also keeps the
// other rules (airlift, rally) from scattering it. Every way out pushes a mission or leaves the unit to the old rules.
bool CvUnitAI::AI_ww2BurmaRosterStay()
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (getOwnerINLINE() != (PlayerTypes)3 || isHuman() || isCargo() || !ww2IsBurmaRoster(this)
		|| iTurn < ww2FrontDefine(3, "FIRST_TURN", 23) || iTurn > ww2FrontDefine(3, "LAST_TURN", 86))
	{
		return false;
	}
	CvPlot* pKunming = ww2Plot(ww2DefinePlot("WW2_AI_CHINA_BURMA_BASE"));
	if (pKunming == NULL || pKunming->getPlotCity() == NULL || pKunming->getOwnerINLINE() != getOwnerINLINE())
	{
		return false;
	}
	int iPathTurns = 0;
	CvCity* pHere = plot()->getPlotCity();
	if (pHere != NULL && pHere->getOwnerINLINE() == getOwnerINLINE())
	{
		CvPlot* pTown = ww2FrontPlot(3, 0);
		if (plot() == pKunming && pTown != NULL && pTown->getPlotCity() != NULL && pTown->getOwnerINLINE() == getOwnerINLINE()
			&& plot()->getNumDefenders(getOwnerINLINE()) > ww2FrontDefine(3, "KEEP", 4) && pTown->getNumDefenders(getOwnerINLINE()) < 8
			&& generatePath(pTown, 0, true, &iPathTurns) && iPathTurns <= 12)
		{
			if (getGroup()->getNumUnits() > 1)
			{
				joinGroup(NULL);
			}
			getGroup()->pushMission(MISSION_MOVE_TO, pTown->getX_INLINE(), pTown->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pTown);
			return true;
		}
		if (plot()->getNumDefenders(getOwnerINLINE()) > 2 && AI_anyAttack(1, 75))
		{
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP, plot());
		return true;
	}
	if (generatePath(pKunming, 0, true, &iPathTurns))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pKunming->getX_INLINE(), pKunming->getY_INLINE(), 0, false, false, MISSIONAI_GROUP, pKunming);
		return true;
	}
	return false;
}

// WWII in the Pacific+ (Tigranes, build 31; Tigran: "follow starting American unit of vinegar Joe at all times. Prevent him
// from leaving to India", "He has no business creating Military Academy"): AI America's General Stilwell stays with China's
// Burma army: with the stack in the field, or in Myitkyina once it holds the town, else in Kunming, else in Chungking.
// He joins no unit and builds nothing. ww2StilwellFollows (Python) moves him along after China's turn.
bool CvUnitAI::AI_ww2StilwellMove()
{
	if (isHuman() || !AI_ww2IsStilwell())
	{
		return false;
	}
	if (isCargo())
	{
		return false;
	}
	CvPlayerAI& kChina = GET_PLAYER((PlayerTypes)3);
	CvPlot* pTo = NULL;
	int iLoop;
	if (kChina.isAlive() && GC.getGameINLINE().getGameTurn() <= ww2FrontDefine(3, "LAST_TURN", 86))
	{
		CvPlot* pTown = ww2FrontPlot(3, 0);
		int iBest = 2; // 3 units or more are a stack
		for (CvUnit* pLoopUnit = kChina.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kChina.nextUnit(&iLoop))
		{
			if (!ww2IsBurmaRoster(pLoopUnit) || (pLoopUnit->plot()->isCity() && pLoopUnit->plot() != pTown))
			{
				continue;
			}
			int iCount = 0;
			CLLNode<IDInfo>* pNode = pLoopUnit->plot()->headUnitNode();
			while (pNode != NULL)
			{
				CvUnit* pOther = ::getUnit(pNode->m_data);
				pNode = pLoopUnit->plot()->nextUnitNode(pNode);
				iCount += (pOther != NULL && ww2IsBurmaRoster(pOther)) ? 1 : 0;
			}
			if (iCount > iBest)
			{
				iBest = iCount;
				pTo = pLoopUnit->plot();
			}
		}
	}
	if (pTo == NULL)
	{
		pTo = ww2Plot(ww2DefinePlot("WW2_AI_CHINA_BURMA_BASE"));
		if (pTo == NULL || pTo->getPlotCity() == NULL || pTo->getOwnerINLINE() != kChina.getID())
		{
			pTo = GC.getMapINLINE().plotINLINE(34, 72); // Chungking
		}
	}
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	if (pTo != NULL && !atPlot(pTo) && generatePath(pTo, 0, true))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pTo->getX_INLINE(), pTo->getY_INLINE());
		return true;
	}
	getGroup()->pushMission(MISSION_SKIP);
	return true;
}

bool CvUnitAI::AI_ww2IsStilwell() const
{
	static int s_iGeneral = -2;
	if (s_iGeneral == -2)
	{
		s_iGeneral = GC.getInfoTypeForString("UNIT_GREAT_GENERAL");
	}
	if (getOwnerINLINE() != (PlayerTypes)1 || (int)getUnitType() != s_iGeneral)
	{
		return false;
	}
	CvWString szName = getNameNoDesc();
	return wcsstr(szName.GetCString(), L"Stilwell") != NULL;
}

// ------------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 31): the hunting fleet. Japan surrenders only with 5 or fewer carriers and
// battleships. In the 22 Dec 2026 game it kept 16 from turn 90 to 120, while 34 US warships lay idle in rear ports and
// Japanese fleets stood for 8 turns off Iwo Jima and Rangoon, in full view. From turn WW2_AI_CAPITAL_STRIKE_TURN, while
// Japan has more than WW2_AI_SURRENDER_MAX_SHIPS of them, the battleships, cruisers and destroyers of its AI enemies that
// are in no task force
// - sail as one stack next to a Japanese carrier or battleship they can see at sea, at most WW2_AI_HUNT_TURNS turns away,
//   if they are at least WW2_AI_HUNT_PERCENT percent of the warships seen there, and attack it at WW2_AI_HUNT_ODDS or better;
//   both sides are counted by health, two half-sunk ships as one (22 Dec 2026: on turn 115 US planes crippled 7 of them in
//   one stack 15 tiles from Iwo Jima, and the warships there stayed in port because they counted hulls);
// - (US only) otherwise gather in the port nearest Tokyo that is at least WW2_AI_HUNT_BASE_DISTANCE tiles from it. Ten
//   warships stay near Pearl Harbor while a surrender city is waiting for a task force.
// Same rules as for a human: only ships they see, normal movement and normal combat. No loop: next to the target a ship
// attacks or skips, and elsewhere it moves or leaves the decision to the normal AI. Cost: one pass over Japan's units per ship.
// ------------------------------------------------------------------------------------------------------------------
static bool ww2IsBigShip(const CvUnit* pUnit)
{
	static bool s_bRead = false;
	static int s_aiClass[6];
	if (!s_bRead)
	{
		// the same classes as SURRENDER_SHIP_CLASSES in WW2Surrender.py
		const char* aszClass[6] = {"UNITCLASS_CARRIER", "UNITCLASS_CARRIER_2", "UNITCLASS_MODERN_CARRIER",
			"UNITCLASS_BATTLESHIP", "UNITCLASS_BATTLESHIP_2", "UNITCLASS_BATTLESHIP_3"};
		for (int iI = 0; iI < 6; iI++)
		{
			s_aiClass[iI] = GC.getInfoTypeForString(aszClass[iI], true);
		}
		s_bRead = true;
	}
	// a Naval Air Station (UNIT_CARRIER) shares the class of the first carriers but is a base, not a ship (Tigran, 22 Dec 2026)
	static int s_iStation = GC.getInfoTypeForString("UNIT_CARRIER", true);
	if (pUnit->getUnitType() == s_iStation)
	{
		return false;
	}
	for (int iI = 0; iI < 6; iI++)
	{
		if (s_aiClass[iI] >= 0 && pUnit->getUnitClassType() == s_aiClass[iI])
		{
			return true;
		}
	}
	return false;
}

// build 31: what the Japanese carriers and battleships seen in a port add to its size when AI America picks a home-island
// city for an atomic bomb (AI_ww2NukeHomeIslands). A bomb does 50 to 148 damage: a ship with 50 health or less always sinks,
// a sound one half the time, so the damaged ship counts double.
int ww2NukeShipValue(const CvPlot* pPlot, TeamTypes eTeam)
{
	if (!pPlot->isVisible(eTeam, false))
	{
		return 0;
	}
	int iSize = std::max(0, ww2Define("WW2_AI_NUKE_SHIP_SIZE", 5));
	int iValue = 0;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == 0 && atWar(pLoopUnit->getTeam(), eTeam) && ww2IsBigShip(pLoopUnit)
			&& !pLoopUnit->isInvisible(eTeam, false))
		{
			iValue += (pLoopUnit->currHitPoints() * 2 <= pLoopUnit->maxHitPoints()) ? iSize * 2 : iSize;
		}
	}
	return iValue;
}

static bool ww2IsHunter(const CvPlayerAI& kPlayer, const CvUnit* pUnit)
{
	if (pUnit == NULL || pUnit->getOwnerINLINE() != kPlayer.getID() || pUnit->getDomainType() != DOMAIN_SEA || !pUnit->canAttack())
	{
		return false;
	}
	int iClass = ww2ShipClass(pUnit);
	return (iClass == WW2SHIP_BATTLESHIP || iClass == WW2SHIP_CRUISER || iClass == WW2SHIP_DESTROYER)
		&& (pUnit->AI_getUnitAIType() == UNITAI_ATTACK_SEA || pUnit->AI_getUnitAIType() == UNITAI_RESERVE_SEA)
		&& pUnit->getDamage() * 5 <= pUnit->maxHitPoints() * 2 && kPlayer.AI_ww2TaskForceIndex(pUnit) < 0;
}

// iHealth: their health added up, 100 for an undamaged ship
static int ww2SeenEnemyWarships(const CvPlot* pPlot, TeamTypes eTeam, int& iHealth)
{
	int iCount = 0;
	iHealth = 0;
	CLLNode<IDInfo>* pNode = pPlot->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pPlot->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->canFight() && atWar(pLoopUnit->getTeam(), eTeam)
			&& !pLoopUnit->isInvisible(eTeam, false) && ww2ShipClass(pLoopUnit) != WW2SHIP_NONE && ww2ShipClass(pLoopUnit) != WW2SHIP_TRANSPORT)
		{
			iCount++;
			iHealth += pLoopUnit->currHitPoints() * 100 / std::max(1, pLoopUnit->maxHitPoints());
		}
	}
	return iCount;
}

static void ww2HuntLog(const CvUnit* pUnit, const char* szWhat, const CvPlot* pTarget, int iOurs, int iTheirs)
{
	CvString szLine;
	szLine.Format("turn %d %S %S %d at %d,%d %s %d,%d (warships ours %d, theirs %d)\n", GC.getGameINLINE().getGameTurn(),
		GET_PLAYER(pUnit->getOwnerINLINE()).getCivilizationShortDescription(), pUnit->getName().GetCString(), pUnit->getID(),
		pUnit->getX_INLINE(), pUnit->getY_INLINE(), szWhat, pTarget->getX_INLINE(), pTarget->getY_INLINE(), iOurs, iTheirs);
	gDLL->logMsg("WW2_Hunt.log", szLine);
}

// WWII in the Pacific+ (Tigranes, build 31; Tigran: "all those Cruisers would suicide into fray ... Maybe script strategic
// withdrawal all the way to atol?"). In 12 full games the Commonwealth lost 16 to 20 cruisers, nearly its whole starting
// fleet, in turns 22 to 26: they left port in ones and twos. As Somerville did in April 1942, the AI Commonwealth's
// battleships, cruisers and destroyers within WW2_AI_UK_WITHDRAW_RANGE tiles of Addu now sail there and stay until turn
// WW2_AI_UK_WITHDRAW_UNTIL (0 = off) or until a task force takes them. There they only attack a ship next to them at 70%
// odds. Carriers go too, and Transports with nobody aboard: those wait in any own port within 20 tiles of Addu (Bombay), so
// that the first task force finds them. Cost: one path search per ship on its way. Ends in a move, an attack or a skip, so it
// cannot loop.
bool CvUnitAI::AI_ww2FleetWithdraw()
{
	if (getDomainType() != DOMAIN_SEA || isHuman() || isCargo()
		|| GC.getGameINLINE().getGameTurn() >= ww2Define("WW2_AI_UK_WITHDRAW_UNTIL", 46))
	{
		return false;
	}
	static int s_iEngland = -2;
	if (s_iEngland == -2)
	{
		s_iEngland = GC.getInfoTypeForString("CIVILIZATION_ENGLAND", true);
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (s_iEngland < 0 || kOwner.getCivilizationType() != (CivilizationTypes)s_iEngland || isWW2Raider(this))
	{
		return false;
	}
	CvPlot* pAddu = GC.getMapINLINE().plot(2, 42);
	CvCity* pCity = (pAddu != NULL) ? pAddu->getPlotCity() : NULL;
	if (pCity == NULL || pCity->getTeam() != getTeam()
		|| plotDistance(getX_INLINE(), getY_INLINE(), 2, 42) > ww2Define("WW2_AI_UK_WITHDRAW_RANGE", 40))
	{
		return false;
	}
	// every ship of the stack must be a free warship or an empty Transport
	bool bTransports = true;
	CLLNode<IDInfo>* pNode = getGroup()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = getGroup()->nextUnitNode(pNode);
		if (pLoopUnit == NULL)
		{
			continue;
		}
		int iClass = ww2ShipClass(pLoopUnit);
		if ((!ww2IsWarship(iClass) && iClass != WW2SHIP_TRANSPORT) || kOwner.AI_ww2TaskForceIndex(pLoopUnit) >= 0)
		{
			return false;
		}
		if (iClass != WW2SHIP_TRANSPORT)
		{
			bTransports = false;
		}
		else if (pLoopUnit->hasCargo())
		{
			return false;
		}
	}
	if (bTransports && plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() && plotDistance(getX_INLINE(), getY_INLINE(), 2, 42) <= 20)
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	if (atPlot(pAddu))
	{
		if (AI_anyAttack(1, 70))
		{
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	int iPathTurns;
	if (!generatePath(pAddu, 0, true, &iPathTurns))
	{
		return false;
	}
	CvString szLine;
	szLine.Format("Turn %d Commonwealth fleet withdraws to Addu: %S and %d more from %d,%d, %d turns\n", GC.getGameINLINE().getGameTurn(),
		getName().GetCString(), getGroup()->getNumUnits() - 1, getX_INLINE(), getY_INLINE(), iPathTurns);
	gDLL->logMsg("WW2_TaskForce.log", szLine);
	getGroup()->pushMission(MISSION_MOVE_TO, 2, 42);
	return true;
}

bool CvUnitAI::AI_ww2HuntBigShips()
{
	int iFirstTurn = GC.getDefineINT("WW2_AI_CAPITAL_STRIKE_TURN");
	int iMaxTurns = GC.getDefineINT("WW2_AI_HUNT_TURNS"); // 0 = off
	if (isHuman() || iFirstTurn <= 0 || iMaxTurns <= 0 || GC.getGameINLINE().getGameTurn() < iFirstTurn || isCargo())
	{
		return false;
	}
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	if (!ww2IsHunter(kPlayer, this))
	{
		return false;
	}
	int iJapanCiv = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	CvPlayerAI* pJapan = NULL;
	for (int iI = 0; iI < MAX_CIV_PLAYERS && pJapan == NULL; iI++)
	{
		CvPlayerAI& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (iJapanCiv >= 0 && kLoop.isAlive() && kLoop.getCivilizationType() == iJapanCiv && atWar(kLoop.getTeam(), getTeam()))
		{
			pJapan = &kLoop;
		}
	}
	if (pJapan == NULL)
	{
		return false;
	}

	// every 5 turns: where Japan's big ships are (log only; no AI decision reads this)
	static int s_iListTurn = -1;
	int iNow = GC.getGameINLINE().getGameTurn();
	if (iNow % 5 == 0 && iNow != s_iListTurn)
	{
		s_iListTurn = iNow;
		int iListLoop;
		for (CvUnit* pShip = pJapan->firstUnit(&iListLoop); pShip != NULL; pShip = pJapan->nextUnit(&iListLoop))
		{
			if (!pShip->isDead() && ww2IsBigShip(pShip))
			{
				CvString szLine;
				szLine.Format("turn %d Japan's big ship %S at %d,%d %s, damage %d, %s by %S\n", iNow, pShip->getName().GetCString(),
					pShip->getX_INLINE(), pShip->getY_INLINE(), pShip->plot()->isCity() ? "in port" : "at sea", pShip->getDamage(),
					(pShip->plot()->isVisible(getTeam(), false) && !pShip->isInvisible(getTeam(), false)) ? "seen" : "not seen",
					kPlayer.getCivilizationShortDescription());
				gDLL->logMsg("WW2_Hunt.log", szLine);
			}
		}
	}

	// our free warships on this tile
	int iOurs = 0;
	int iOurHealth = 0;
	CLLNode<IDInfo>* pNode = plot()->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = plot()->nextUnitNode(pNode);
		if (ww2IsHunter(kPlayer, pLoopUnit))
		{
			iOurs++;
			iOurHealth += pLoopUnit->currHitPoints() * 100 / std::max(1, pLoopUnit->maxHitPoints());
		}
	}

	int iSea = ww2SeaArea(plot());
	int iPercent = std::max(1, GC.getDefineINT("WW2_AI_HUNT_PERCENT"));
	int iBig = 0;
	int iBestDistance = MAX_INT;
	int iBestTheirs = 0;
	CvPlot* pBestTarget = NULL;
	int iLoop;
	for (CvUnit* pShip = pJapan->firstUnit(&iLoop); pShip != NULL; pShip = pJapan->nextUnit(&iLoop))
	{
		if (pShip->isDead() || !ww2IsBigShip(pShip))
		{
			continue;
		}
		iBig++;
		CvPlot* pPlot = pShip->plot();
		if (pPlot == NULL || pPlot == pBestTarget || !pPlot->isWater() || !pPlot->isVisible(getTeam(), false) || pShip->isInvisible(getTeam(), false) || !ww2PlotOnSea(pPlot, iSea))
		{
			continue;
		}
		int iDistance = plotDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE());
		if (iDistance >= iBestDistance || iDistance > iMaxTurns * std::max(1, baseMoves()))
		{
			continue;
		}
		int iTheirHealth = 0;
		int iTheirs = ww2SeenEnemyWarships(pPlot, getTeam(), iTheirHealth);
		// next to it already: the ships that sailed together go on, even after losses
		if (iDistance > 1 && iOurHealth * 100 < iTheirHealth * iPercent)
		{
			// log only: at most one line a turn for each place we are too weak for
			static int s_iWeakTurn = -1;
			static const CvPlot* s_pWeakPlot = NULL;
			if (iOurs > 1 && (iNow != s_iWeakTurn || pPlot != s_pWeakPlot))
			{
				s_iWeakTurn = iNow;
				s_pWeakPlot = pPlot;
				CvString szLine;
				szLine.Format("turn %d %S: %d warships at %d,%d (health %d) too weak for %d at %d,%d (health %d)\n", iNow,
					kPlayer.getCivilizationShortDescription(), iOurs, getX_INLINE(), getY_INLINE(), iOurHealth, iTheirs,
					pPlot->getX_INLINE(), pPlot->getY_INLINE(), iTheirHealth);
				gDLL->logMsg("WW2_Hunt.log", szLine);
			}
			continue;
		}
		iBestDistance = iDistance;
		iBestTheirs = iTheirs;
		pBestTarget = pPlot;
	}
	if (iBig <= GC.getDefineINT("WW2_AI_SURRENDER_MAX_SHIPS"))
	{
		return false;
	}

	if (pBestTarget != NULL && iBestDistance <= 1)
	{
		if (getGroup()->getNumUnits() > 1)
		{
			getGroup()->AI_separate(); // each ship attacks on its own; this changes our group
		}
		// not AI_anyAttack: that one wants 60% odds against two or more ships; here many ships attack one after another
		if (getGroup()->AI_attackOdds(pBestTarget, true) >= std::max(1, GC.getDefineINT("WW2_AI_HUNT_ODDS")) && generatePath(pBestTarget, 0, true))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestTarget->getX_INLINE(), pBestTarget->getY_INLINE());
			ww2HuntLog(this, "attacks near", pBestTarget, iOurs, iBestTheirs);
			return true;
		}
		getGroup()->pushMission(MISSION_SKIP); // keep the stack together for the next turn
		return true;
	}

	if (pBestTarget != NULL)
	{
		CvPlot* pBestTile = NULL;
		int iBestTurns = iMaxTurns + 1;
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot* pTile = plotDirection(pBestTarget->getX_INLINE(), pBestTarget->getY_INLINE(), (DirectionTypes)iI);
			int iPathTurns;
			if (pTile != NULL && pTile->isWater() && !atPlot(pTile) && !pTile->isVisibleEnemyUnit(this)
				&& generatePath(pTile, 0, true, &iPathTurns) && iPathTurns < iBestTurns)
			{
				iBestTurns = iPathTurns;
				pBestTile = pTile;
			}
		}
		if (pBestTile != NULL)
		{
			// every free warship here comes along
			pNode = plot()->headUnitNode();
			std::vector<CvUnit*> apJoin;
			while (pNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				pNode = plot()->nextUnitNode(pNode);
				if (pLoopUnit != this && ww2IsHunter(kPlayer, pLoopUnit) && pLoopUnit->canMove() && pLoopUnit->getGroup() != getGroup())
				{
					apJoin.push_back(pLoopUnit);
				}
			}
			for (size_t i = 0; i < apJoin.size(); i++)
			{
				apJoin[i]->joinGroup(getGroup());
			}
			ww2HuntLog(this, "sails for big ships at", pBestTarget, iOurs, iBestTheirs);
			getGroup()->pushMission(MISSION_MOVE_TO, pBestTile->getX_INLINE(), pBestTile->getY_INLINE());
			return true;
		}
	}

	// nothing to hunt: the US ships gather in the forward port
	if (!kPlayer.AI_isWW2America() || kPlayer.AI_getPlotDanger(plot(), 3) > 0)
	{
		return false;
	}
	CvCity* pHub = kPlayer.AI_ww2USHub();
	if (pHub != NULL && ww2USNeedsAssaultShips(kPlayer))
	{
		int iRange = ww2Define("WW2_AI_TF_RECRUIT_RANGE", 40);
		if (plotDistance(getX_INLINE(), getY_INLINE(), pHub->getX_INLINE(), pHub->getY_INLINE()) <= iRange)
		{
			int iNear = 0;
			for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
			{
				if (ww2IsHunter(kPlayer, pLoopUnit) && plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pHub->getX_INLINE(), pHub->getY_INLINE()) <= iRange)
				{
					iNear++;
				}
			}
			if (iNear <= 10)
			{
				return false;
			}
		}
	}
	CvPlot* pTokyo = ww2Plot(ww2TokyoPlot(kPlayer));
	if (pTokyo == NULL)
	{
		return false;
	}
	int iMinDistance = std::max(0, GC.getDefineINT("WW2_AI_HUNT_BASE_DISTANCE"));
	CvCity* pBase = NULL;
	int iBaseDistance = MAX_INT;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		int iDistance = plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pTokyo->getX_INLINE(), pTokyo->getY_INLINE());
		if (iDistance >= iMinDistance && iDistance < iBaseDistance && ww2CityOnWater(pLoopCity, iSea))
		{
			iBaseDistance = iDistance;
			pBase = pLoopCity;
		}
	}
	if (pBase == NULL)
	{
		return false;
	}
	if (atPlot(pBase->plot()))
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	if (generatePath(pBase->plot(), 0, true))
	{
		ww2HuntLog(this, "goes to the forward port", pBase->plot(), iOurs, 0);
		getGroup()->pushMission(MISSION_MOVE_TO, pBase->getX_INLINE(), pBase->getY_INLINE());
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 35; Tigran, 27 Dec 2026: "teach AI to airbomb one target in methodical way, like
// smart AI combined arms plan similar to task force logic. once target is picked AI must first remove defensive bonus by
// one mission and then go to air strike mission and possibly ships range bombard before moving any troops"): the strike
// plan. Each AI nation keeps one target: the enemy city with the most of its land attackers next to it (at least
// WW2_AI_STRIKE_PLAN_TROOPS, 2; a victory city counts extra). Every turn of the plan its bombers in range first bomb the
// city's defenses while any are left, then fly air strikes on the defenders; its warships in range (not in a task force,
// not raiders) fire range bombardment; and only then do its troops next to the city attack. The bombers and ships move
// before the troops in every AI turn (stock movement order: planes, then units with a bombard rate, then the rest), so
// within a turn the order is always defenses, strikes, ships, troops. While the city still has defenses and there are
// bombers or ships that can bring them down, the troops wait, for at most WW2_AI_STRIKE_PLAN_WAIT turns (2) per target, so
// a plan can never hold an army for long. The plan ends when the city changes hands, peace is made, or there have been too
// few troops next to it for 2 turns. Logs/WW2_StrikePlan.log. Not saved: after a load the plan is picked again.
// Cost, once per AI nation per turn: the 8 tiles around each enemy city (a few hundred cities at most) and one pass over
// its own units to count the bombers and ships in range. Per unit: a distance test and, for a plane or ship in range, the
// mission's own checks. No loops: a unit acts for the plan once a turn (CvUnitAI::m_iWW2PlanActTurn), every action uses
// up its attack or its turn, and the waiting troops end their turn.
// ---------------------------------------------------------------------------------------------------------------
void CvPlayerAI::AI_ww2StrikePlanLog(const char* szText) const
{
	CvString szLine;
	szLine.Format("turn %d player %d %S: %s\n", GC.getGameINLINE().getGameTurn(), (int)getID(), getName(), szText);
	gDLL->logMsg("WW2_StrikePlan.log", szLine);
}

// ---------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 36; Tigran: "make a general rule forbidding airlifts to cut off cities and teach AI
// to pillage or bombs to target"): which road tiles, once bare, cut an enemy city off from its capital. A city can also be
// supplied by river or along the coast, which nobody can pillage: then no tile is returned and the AI leaves the roads alone.
// Only the 48 tiles within 3 of the city are looked at. Cost, once per AI nation, target city and turn: one flood over the
// owner's network outside that box, then at most 50 floods inside it (49 tiles each). Cached in the player, not saved.
// ---------------------------------------------------------------------------------------------------------------
static bool ww2CutInNetwork(const CvPlot* pPlot, TeamTypes eTeam, bool bBare)
{
	return bBare ? (pPlot->isTradeNetwork(eTeam) && (pPlot->isRiverNetwork(eTeam) || pPlot->isNetworkTerrain(eTeam))) : pPlot->isTradeNetwork(eTeam);
}

// CvPlot::isTradeNetworkConnected, with the road of bare tiles gone
static bool ww2CutLinked(const CvPlot* pA, bool bBareA, const CvPlot* pB, bool bBareB, TeamTypes eTeam)
{
	if ((!bBareA && !bBareB) || !pA->isRoute() || !pB->isRoute())
	{
		return pA->isTradeNetworkConnected(pB, eTeam);
	}
	if (atWar(eTeam, pA->getTeam()) || atWar(eTeam, pB->getTeam()))
	{
		return false;
	}
	bool bSeaA = pA->isNetworkTerrain(eTeam);
	bool bSeaB = pB->isNetworkTerrain(eTeam);
	if ((bSeaA && (bSeaB || pB->isCity(true, eTeam))) || (bSeaB && pA->isCity(true, eTeam)))
	{
		return true;
	}
	bool bRiverA = pA->isRiverNetwork(eTeam);
	bool bRiverB = pB->isRiverNetwork(eTeam);
	bool bAB = pA->isRiverConnection(directionXY(pA, pB));
	bool bBA = pB->isRiverConnection(directionXY(pB, pA));
	return (bSeaA && bRiverB && bBA) || (bRiverA && bSeaB && bAB) || (bRiverA && bRiverB && (bAB || bBA));
}

#define WW2_CUT_RADIUS 3
#define WW2_CUT_SIDE (2 * WW2_CUT_RADIUS + 1)

static int ww2CutBoxIndex(const CvPlot* pCenter, const CvPlot* pPlot)
{
	if (plotDistance(pCenter->getX_INLINE(), pCenter->getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > WW2_CUT_RADIUS)
	{
		// plotDistance is not a square: corners of the box count as outside, which the flood below treats the same way
		return -1;
	}
	int iDX = dxWrap(pPlot->getX_INLINE() - pCenter->getX_INLINE());
	int iDY = dyWrap(pPlot->getY_INLINE() - pCenter->getY_INLINE());
	return (iDY + WW2_CUT_RADIUS) * WW2_CUT_SIDE + iDX + WW2_CUT_RADIUS;
}

// is the city still linked to the capital with these box tiles bare?
static bool ww2CutStillLinked(const CvPlot* pCenter, const CvPlot* pCapital, TeamTypes eTeam, const std::vector<char>& abOutside, const std::vector<char>& abBare)
{
	std::vector<char> abSeen(WW2_CUT_SIDE * WW2_CUT_SIDE, 0);
	std::vector<const CvPlot*> apOpen;
	apOpen.push_back(pCenter);
	abSeen[ww2CutBoxIndex(pCenter, pCenter)] = 1;
	while (!apOpen.empty())
	{
		const CvPlot* pPlot = apOpen.back();
		apOpen.pop_back();
		if (pPlot == pCapital)
		{
			return true;
		}
		bool bBare = (abBare[ww2CutBoxIndex(pCenter, pPlot)] != 0);
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			const CvPlot* pNext = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iI);
			if (pNext == NULL)
			{
				continue;
			}
			int iNext = ww2CutBoxIndex(pCenter, pNext);
			if (iNext < 0)
			{
				if (abOutside[ww2PlotIndex(pNext)] != 0 && ww2CutLinked(pPlot, bBare, pNext, false, eTeam))
				{
					return true;
				}
				continue;
			}
			if (abSeen[iNext] == 0 && ww2CutInNetwork(pNext, eTeam, abBare[iNext] != 0) && ww2CutLinked(pPlot, bBare, pNext, abBare[iNext] != 0, eTeam))
			{
				abSeen[iNext] = 1;
				apOpen.push_back(pNext);
			}
		}
	}
	return false;
}

void CvPlayerAI::AI_ww2SupplyCutPlots(const CvCity* pCity, std::vector<int>& aiPlots)
{
	aiPlots.clear();
	if (pCity == NULL || isHuman() || ww2Define("WW2_AI_CUT_ROADS", 1) <= 0 || !atWar(pCity->getTeam(), getTeam()) || !pCity->isWW2Supplied())
	{
		return;
	}
	CvCity* pCapitalCity = GET_PLAYER(pCity->getOwnerINLINE()).getCapitalCity();
	if (pCapitalCity == NULL || pCapitalCity == pCity || !pCity->isConnectedToCapital())
	{
		return; // its capital, or supplied by its Air Transport
	}
	const CvPlot* pCenter = pCity->plot();
	const CvPlot* pCapital = pCapitalCity->plot();
	TeamTypes eTeam = pCity->getTeam();
	int iTurn = GC.getGameINLINE().getGameTurn();
	std::pair<int, std::vector<int> >& kCache = m_mapWW2CutPlots[ww2PlotIndex(pCenter)];
	if (kCache.first != iTurn + 1) // a new entry holds 0
	{
		kCache.first = iTurn + 1;
		kCache.second.clear();

		// 1. everything linked to the capital outside the box around the city
		std::vector<char> abOutside(GC.getMapINLINE().numPlotsINLINE(), 0);
		std::vector<const CvPlot*> apOpen;
		if (ww2CutBoxIndex(pCenter, pCapital) < 0)
		{
			abOutside[ww2PlotIndex(pCapital)] = 1;
			apOpen.push_back(pCapital);
		}
		while (!apOpen.empty())
		{
			const CvPlot* pPlot = apOpen.back();
			apOpen.pop_back();
			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				const CvPlot* pNext = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iI);
				if (pNext != NULL && abOutside[ww2PlotIndex(pNext)] == 0 && ww2CutBoxIndex(pCenter, pNext) < 0
					&& pNext->isTradeNetwork(eTeam) && pPlot->isTradeNetworkConnected(pNext, eTeam))
				{
					abOutside[ww2PlotIndex(pNext)] = 1;
					apOpen.push_back(pNext);
				}
			}
		}

		// 2. the road tiles we may pillage or bomb
		std::vector<char> abNone(WW2_CUT_SIDE * WW2_CUT_SIDE, 0);
		std::vector<char> abAll(abNone);
		std::vector<char> abNear(abNone);
		std::vector<int> aiRoads;
		std::vector<int> aiNear;
		int iWell = GC.getInfoTypeForString("IMPROVEMENT_WELL", true);
		for (int iDX = -WW2_CUT_RADIUS; iDX <= WW2_CUT_RADIUS; iDX++)
		{
			for (int iDY = -WW2_CUT_RADIUS; iDY <= WW2_CUT_RADIUS; iDY++)
			{
				const CvPlot* pPlot = plotXY(pCenter->getX_INLINE(), pCenter->getY_INLINE(), iDX, iDY);
				int iBox = (pPlot != NULL) ? ww2CutBoxIndex(pCenter, pPlot) : -1;
				if (iBox < 0 || pPlot->isCity() || !pPlot->isRoute() || !pPlot->isRevealed(getTeam(), false)
					|| (pPlot->isOwned() && !atWar(pPlot->getTeam(), getTeam())))
				{
					continue;
				}
				ImprovementTypes eImprovement = pPlot->getImprovementType();
				if (eImprovement != NO_IMPROVEMENT && ((int)eImprovement == iWell || GC.getImprovementInfo(eImprovement).isPermanent()))
				{
					continue; // the AI never touches an Oil Well
				}
				abAll[iBox] = 1;
				aiRoads.push_back(ww2PlotIndex(pPlot));
				if (plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pCenter->getX_INLINE(), pCenter->getY_INLINE()) == 1)
				{
					abNear[iBox] = 1;
					aiNear.push_back(ww2PlotIndex(pPlot));
				}
			}
		}

		// 3. a river or the sea supplies it whatever happens to the roads; else each road that is enough alone; else, with
		// 3 or fewer roads into the city, those
		bool bLinked = ww2CutStillLinked(pCenter, pCapital, eTeam, abOutside, abNone);
		bool bRoadsMatter = bLinked && !aiRoads.empty() && !ww2CutStillLinked(pCenter, pCapital, eTeam, abOutside, abAll);
		if (bRoadsMatter)
		{
			for (size_t i = 0; i < aiRoads.size(); i++)
			{
				std::vector<char> abOne(abNone);
				abOne[ww2CutBoxIndex(pCenter, ww2Plot(aiRoads[i]))] = 1;
				if (!ww2CutStillLinked(pCenter, pCapital, eTeam, abOutside, abOne))
				{
					kCache.second.push_back(aiRoads[i]);
				}
			}
			if (kCache.second.empty() && aiNear.size() <= 3 && !ww2CutStillLinked(pCenter, pCapital, eTeam, abOutside, abNear))
			{
				kCache.second = aiNear;
			}
		}
		CvString szLine;
		szLine.Format("supply of %s: %s (%d roads within %d tiles, %d worth cutting)", ww2CityText(pCenter).GetCString(),
			!bLinked ? "no way found" : (bRoadsMatter ? "by road" : "by river or sea, roads do not matter"), (int)aiRoads.size(), WW2_CUT_RADIUS, (int)kCache.second.size());
		AI_ww2StrikePlanLog(szLine.GetCString());
	}
	for (size_t i = 0; i < kCache.second.size(); i++)
	{
		if (ww2Plot(kCache.second[i])->isRoute())
		{
			aiPlots.push_back(kCache.second[i]);
		}
	}
}

bool CvPlayerAI::AI_ww2TakeCutBomber()
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2CutBomberTurn != iTurn)
	{
		m_iWW2CutBomberTurn = iTurn;
		m_iWW2CutBombers = 0;
	}
	if (m_iWW2CutBombers >= ww2Define("WW2_AI_CUT_BOMBERS", 2))
	{
		return false;
	}
	m_iWW2CutBombers++;
	return true;
}

static bool ww2PlanCityValid(const CvPlayerAI& kPlayer, const CvPlot* pPlot)
{
	if (pPlot == NULL || !pPlot->isCity())
	{
		return false;
	}
	return atWar(pPlot->getTeam(), kPlayer.getTeam());
}

// WWII in the Pacific+ (Tigranes, build 36): Myitkyina, while Japan's side holds it and the air campaign for it is on, from
// WW2_AI_BURMA_AIR_FIRST until the quest ends; NULL otherwise, and for nations other than America, the Commonwealth and
// Nationalist China
static CvPlot* ww2BurmaAirTarget(const CvPlayerAI& kPlayer)
{
	int iTurn = GC.getGameINLINE().getGameTurn();
	int iFirst = ww2Define("WW2_AI_BURMA_AIR_FIRST", 68);
	if (kPlayer.getID() < 1 || kPlayer.getID() > 3 || iFirst <= 0 || iTurn < iFirst || iTurn > ww2FrontDefine(3, "LAST_TURN", 86))
	{
		return NULL;
	}
	CvPlot* pTown = ww2FrontPlot(3, 0);
	return ww2PlanCityValid(kPlayer, pTown) ? pTown : NULL;
}

// WWII in the Pacific+ (Tigranes, build 36; Tigran: "apply the rest"): in four build 36 games the first Allied raid on
// Myitkyina came after the quest was lost. While ww2BurmaAirTarget is on, up to WW2_AI_BURMA_BOMBERS bombers and
// WW2_AI_BURMA_FIGHTERS fighters of each of the three nations (America half as many: the Philippines need hers) fly to the
// friendly base nearest to the town within their range. The bombers follow the strike plan, the fighters patrol. A plane
// that came for this stays until the end; fighters in China's capital are not taken. One flight order a plane and turn.
// Cost: integer checks; a pass over the nation's planes and the friendly cities per plane, on these turns only.
bool CvUnitAI::AI_ww2BurmaAirMove()
{
	if (getDomainType() != DOMAIN_AIR || isHuman() || isBarbarian() || isCargo() || getUnitInfo().isSuicide())
	{
		return false;
	}
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvPlot* pTown = ww2BurmaAirTarget(kOwner);
	if (pTown == NULL)
	{
		return false;
	}
	bool bBomber = (AI_getUnitAIType() == UNITAI_ATTACK_AIR);
	if (!bBomber && (!canAirDefend() || AI_getUnitAIType() == UNITAI_CARRIER_AIR))
	{
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	bool bHurt = (getDamage() * 100 >= maxHitPoints() * 40);
	if (plotDistance(getX_INLINE(), getY_INLINE(), pTown->getX_INLINE(), pTown->getY_INLINE()) <= airRange())
	{
		if (m_iWW2BurmaFlightTurn < 0 || !plot()->isCity())
		{
			return false; // it did not come for this: its usual orders, the strike plan among them
		}
		if (bBomber && !bHurt && AI_ww2StrikePlanMove())
		{
			return true;
		}
		getGroup()->pushMission((bBomber || bHurt || !canAirPatrol(plot())) ? MISSION_SKIP : MISSION_AIRPATROL);
		return true;
	}
	CvCity* pHere = plot()->getPlotCity();
	if (bHurt || hasMoved() || !canMove() || m_iWW2BurmaFlightTurn == iTurn || (pHere != NULL && pHere == GET_PLAYER((PlayerTypes)3).AI_ww2KMTCapital()))
	{
		return false;
	}
	int iMax = bBomber ? ww2Define("WW2_AI_BURMA_BOMBERS", 4) : ww2Define("WW2_AI_BURMA_FIGHTERS", 4);
	if (getOwnerINLINE() == (PlayerTypes)1)
	{
		iMax /= 2;
	}
	int iThere = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = kOwner.firstUnit(&iLoop); pLoopUnit != NULL && iThere < iMax; pLoopUnit = kOwner.nextUnit(&iLoop))
	{
		if (pLoopUnit->getDomainType() == DOMAIN_AIR && !pLoopUnit->isCargo() && !pLoopUnit->getUnitInfo().isSuicide()
			&& (bBomber ? (pLoopUnit->AI_getUnitAIType() == UNITAI_ATTACK_AIR)
				: (pLoopUnit->AI_getUnitAIType() != UNITAI_ATTACK_AIR && pLoopUnit->AI_getUnitAIType() != UNITAI_CARRIER_AIR && pLoopUnit->canAirDefend()))
			&& plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pTown->getX_INLINE(), pTown->getY_INLINE()) <= pLoopUnit->airRange())
		{
			iThere++;
		}
	}
	if (iThere >= iMax)
	{
		return false;
	}
	CvPlot* pBase = NULL;
	int iBest = MAX_INT;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayerAI& kLoop = GET_PLAYER((PlayerTypes)iI);
		if (!kLoop.isAlive() || atWar(kLoop.getTeam(), getTeam()))
		{
			continue;
		}
		for (CvCity* pLoopCity = kLoop.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoop.nextCity(&iLoop))
		{
			int iDistance = plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pTown->getX_INLINE(), pTown->getY_INLINE());
			if (iDistance < iBest && iDistance <= airRange() && pLoopCity->plot()->airUnitSpaceAvailable(getTeam()) > 0 && canMoveInto(pLoopCity->plot()))
			{
				iBest = iDistance;
				pBase = pLoopCity->plot();
			}
		}
	}
	if (pBase == NULL)
	{
		return false;
	}
	m_iWW2BurmaFlightTurn = iTurn;
	if (getGroup()->getNumUnits() > 1)
	{
		joinGroup(NULL);
	}
	CvString szLine;
	szLine.Format("turn %d: %S: %S flies from (%d,%d) to %s for the %s over %s\n", iTurn, kOwner.getCivilizationShortDescription(), getName().GetCString(),
		getX_INLINE(), getY_INLINE(), ww2CityText(pBase).GetCString(), bBomber ? "raids" : "patrols", ww2CityText(pTown).GetCString());
	gDLL->logMsg("WW2_LandCampaign.log", szLine);
	getGroup()->pushMission(MISSION_MOVE_TO, pBase->getX_INLINE(), pBase->getY_INLINE());
	return true;
}

CvPlot* CvPlayerAI::AI_ww2StrikePlanTarget()
{
	if (isHuman() || isBarbarian() || GC.getDefineINT("WW2_AI_STRIKE_PLAN_OFF") > 0)
	{
		return NULL;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2PlanTurn == iTurn)
	{
		return (m_iWW2PlanPlot >= 0) ? ww2Plot(m_iWW2PlanPlot) : NULL;
	}
	m_iWW2PlanTurn = iTurn;
	int iMinTroops = ww2Define("WW2_AI_STRIKE_PLAN_TROOPS", 2);
	// build 36: Myitkyina needs no troops next to it to be a plan
	CvPlot* pBurma = ww2BurmaAirTarget(*this);
	if (pBurma != NULL && getID() == 1 && m_iWW2PlanPlot == ww2PlotIndex(pBurma) && AI_adjacentPotentialAttackers(pBurma, false) < iMinTroops)
	{
		m_iWW2PlanPlot = -1; // America looks every turn for a city her own troops stand before
	}

	// 1. the plan we have: does it still stand?
	if (m_iWW2PlanPlot >= 0)
	{
		CvPlot* pOld = ww2Plot(m_iWW2PlanPlot);
		CvString szEnd;
		if (!ww2PlanCityValid(*this, pOld))
		{
			if (pOld != NULL && pOld->isCity())
			{
				szEnd.Format("plan on %s ends: the city is now held by player %d (%d turns, troops waited %d)", ww2CityText(pOld).GetCString(),
					(int)pOld->getOwnerINLINE(), iTurn - m_iWW2PlanStart, m_iWW2PlanHolds);
			}
			else
			{
				szEnd.Format("plan on %s ends: no enemy city there any more", ww2CityText(pOld).GetCString());
			}
		}
		else if (pOld != pBurma && AI_adjacentPotentialAttackers(pOld, false) < iMinTroops)
		{
			m_iWW2PlanNoTroops++;
			if (m_iWW2PlanNoTroops >= 2)
			{
				szEnd.Format("plan on %s ends: too few troops next to it for 2 turns (%d turns, troops waited %d)", ww2CityText(pOld).GetCString(),
					iTurn - m_iWW2PlanStart, m_iWW2PlanHolds);
			}
		}
		else
		{
			m_iWW2PlanNoTroops = 0;
		}
		if (!szEnd.empty())
		{
			AI_ww2StrikePlanLog(szEnd.GetCString());
			m_iWW2PlanPlot = -1;
		}
	}

	// 2. no plan: the enemy city with the most of our attackers next to it
	if (m_iWW2PlanPlot < 0)
	{
		CvPlot* pBest = NULL;
		int iBestValue = 0;
		int iBestTroops = 0;
		bool bBurmaFirst = (pBurma != NULL && getID() != 1);
		for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS && !bBurmaFirst; iPlayer++)
		{
			CvPlayer& kEnemy = GET_PLAYER((PlayerTypes)iPlayer);
			if (!kEnemy.isAlive() || !atWar(kEnemy.getTeam(), getTeam()))
			{
				continue;
			}
			int iLoop;
			for (CvCity* pLoopCity = kEnemy.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kEnemy.nextCity(&iLoop))
			{
				int iTroops = AI_adjacentPotentialAttackers(pLoopCity->plot(), false);
				if (iTroops < iMinTroops)
				{
					continue;
				}
				int iValue = iTroops * 100 + (pLoopCity->isWW2Objective() ? 300 : 0) + pLoopCity->getDefenseModifier(false);
				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBest = pLoopCity->plot();
					iBestTroops = iTroops;
				}
			}
		}
		if (pBest == NULL && pBurma != NULL)
		{
			pBest = pBurma;
			iBestTroops = AI_adjacentPotentialAttackers(pBurma, false);
		}
		if (pBest == NULL)
		{
			return NULL;
		}
		m_iWW2PlanPlot = ww2PlotIndex(pBest);
		m_iWW2PlanStart = iTurn;
		m_iWW2PlanHolds = 0;
		m_iWW2PlanHoldTurn = -1;
		m_iWW2PlanNoTroops = 0;
		CvString szNew;
		szNew.Format("new plan on %s, owner player %d: %d troops next to it, defenses %d%%", ww2CityText(pBest).GetCString(),
			(int)pBest->getOwnerINLINE(), iBestTroops, pBest->getPlotCity()->getDefenseModifier(false));
		AI_ww2StrikePlanLog(szNew.GetCString());
	}

	// 3. this turn's bombers and ships that can bring the defenses down
	CvPlot* pTarget = ww2Plot(m_iWW2PlanPlot);
	int iPlanes = 0;
	int iShips = 0;
	int iLoop;
	for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
	{
		if (pLoopUnit->isCargo() || pLoopUnit->isDelayedDeath())
		{
			continue;
		}
		int iDist = plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE());
		if (pLoopUnit->getDomainType() == DOMAIN_AIR)
		{
			// only bombers whose Airbomb Defenses raid from where they are would lower this city's defenses
			if (pLoopUnit->AI_getUnitAIType() == UNITAI_ATTACK_AIR && !pLoopUnit->isSuicide() && iDist <= pLoopUnit->airRange()
				&& pLoopUnit->getWW2DefenseRaidCut(pTarget) > 0)
			{
				iPlanes++;
			}
		}
		else if (pLoopUnit->getDomainType() == DOMAIN_SEA)
		{
			if (pLoopUnit->bombardRate() > 0 && iDist <= pLoopUnit->getDCMBombRange() && !isWW2Raider(pLoopUnit) && AI_ww2TaskForceIndex(pLoopUnit) < 0
				&& pLoopUnit->canBombardAtRanged(pLoopUnit->plot(), pTarget->getX_INLINE(), pTarget->getY_INLINE()))
			{
				iShips++;
			}
		}
	}
	m_iWW2PlanAssets = iPlanes + iShips;
	CvString szTurn;
	szTurn.Format("plan on %s, turn %d of it: defenses %d%%, %d troops next to it, %d bombers and %d ships in range", ww2CityText(pTarget).GetCString(),
		iTurn - m_iWW2PlanStart + 1, pTarget->getPlotCity()->getDefenseModifier(false), AI_adjacentPotentialAttackers(pTarget, false), iPlanes, iShips);
	AI_ww2StrikePlanLog(szTurn.GetCString());
	return pTarget;
}

bool CvPlayerAI::AI_ww2StrikePlanHolds(const CvUnit* pUnit)
{
	if (pUnit == NULL || pUnit->getDomainType() != DOMAIN_LAND || pUnit->isCargo() || !pUnit->canAttack() || pUnit->AI_isCityAIType())
	{
		return false;
	}
	CvPlot* pTarget = AI_ww2StrikePlanTarget();
	if (pTarget == NULL || plotDistance(pUnit->getX_INLINE(), pUnit->getY_INLINE(), pTarget->getX_INLINE(), pTarget->getY_INLINE()) != 1)
	{
		return false;
	}
	// no wait once bombardment can lower nothing more (0, or the Fortifications floor)
	if (m_iWW2PlanAssets <= 0 || pTarget->getPlotCity() == NULL || !pTarget->getPlotCity()->isBombardable(pUnit))
	{
		return false;
	}
	int iTurn = GC.getGameINLINE().getGameTurn();
	if (m_iWW2PlanHoldTurn != iTurn)
	{
		if (m_iWW2PlanHolds >= ww2Define("WW2_AI_STRIKE_PLAN_WAIT", 2))
		{
			return false;
		}
		m_iWW2PlanHolds++;
		m_iWW2PlanHoldTurn = iTurn;
		CvString szWait;
		szWait.Format("troops wait at %s: defenses still %d%% (wait %d of %d)", ww2CityText(pTarget).GetCString(),
			pTarget->getPlotCity()->getDefenseModifier(false), m_iWW2PlanHolds, ww2Define("WW2_AI_STRIKE_PLAN_WAIT", 2));
		AI_ww2StrikePlanLog(szWait.GetCString());
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// WWII in the Pacific+ (Tigranes, build 35; Tigran, 27 Dec 2026: "remove scripted death of Z force and Pearl Harbor
// battleships. instead teach AI proper Pearl Harbor attack according to the document that was produced for the best
// human plan to attack pearl harbour. for Z force direct Betties to port airbomb ... each time things could go
// differently but odds must favor Japanese"): AI Japan's opening strikes, on the scenario's first turn only.
// The plan (27 Dec 2026 strike-plan task): the two midgets attack Pearl Harbor first (their submarines move before the
// planes in the stock AI order, and the midget AI already strikes a ship next to it), then every Kido Butai plane at
// 124,70 flies Port Airbomb on Pearl Harbor (125,63), Kates, then Vals, then Zeros, then the whole Kido Butai withdraws
// to 88,73 (the scripted withdrawal, now after the raid). The Kido Butai's ships wait at 124,70 until the planes have
// flown (CvUnitAI::AI_ww2OpeningStrikeMove). Force Z, in Singapore's port (34,43): Japan's Bettys, Kates and (WW2_AI_FORCE_Z_PLANES 2)
// Sallys in range fly Port Airbomb on it (Air Strike if it is at sea near Singapore), with its tile seen for the raid only and, with
// WW2_AI_FORCE_Z_SURPRISE 1, the Surprise promotion (Python takes it away again at the start of turn 23).
// Cost: once a game, one plot and one pass over Japan's units. No loops: done once (m_iWW2OpeningTurn), and every raid
// is one direct call that uses up the plane's attack.
// ---------------------------------------------------------------------------------------------------------------
static bool ww2IsOpeningJapan(const CvPlayerAI& kPlayer)
{
	static int s_iJapan = -2;
	if (s_iJapan == -2)
	{
		s_iJapan = GC.getInfoTypeForString("CIVILIZATION_JAPAN", true);
	}
	return (!kPlayer.isHuman() && kPlayer.getCivilizationType() == s_iJapan && GC.getGameINLINE().getGameTurn() == GC.getGameINLINE().getStartTurn()
		&& GC.getDefineINT("WW2_AI_OPENING_STRIKES_OFF") <= 0);
}

static void ww2OpeningLog(const char* szText)
{
	CvString szLine;
	szLine.Format("Turn %d: %s\n", GC.getGameINLINE().getGameTurn(), szText);
	gDLL->logMsg("WW2_JapanOpening.log", szLine);
}

bool CvPlayerAI::AI_ww2OpeningStrikesPending() const
{
	return (ww2IsOpeningJapan(*this) && m_iWW2OpeningTurn != GC.getGameINLINE().getGameTurn());
}

// a Kido Butai plane at 124,70 that can still raid Pearl Harbor
bool CvPlayerAI::AI_ww2OpeningPlanesReady() const
{
	CvPlot* pKB = GC.getMapINLINE().plotINLINE(124, 70);
	if (pKB == NULL)
	{
		return false;
	}
	CLLNode<IDInfo>* pNode = pKB->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		pNode = pKB->nextUnitNode(pNode);
		if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getID() && pLoopUnit->getDomainType() == DOMAIN_AIR && pLoopUnit->canAirBomb4At(pKB, 125, 63))
		{
			return true;
		}
	}
	return false;
}

static int ww2OpeningPlaneOrder(const CvUnit* pUnit)
{
	// Kates first, then Vals, then fighters (fighters never sink a ship outright, they finish off damaged ones)
	if (pUnit->getUnitInfo().getInterceptionProbability() > 0) // a fighter (as isWW2Fighter in CvUnit.cpp)
	{
		return 2;
	}
	return (pUnit->getUnitInfo().getDomainModifier(DOMAIN_SEA) >= 100) ? 0 : 1;
}

void CvPlayerAI::AI_ww2OpeningStrikes()
{
	if (!AI_ww2OpeningStrikesPending())
	{
		return;
	}
	m_iWW2OpeningTurn = GC.getGameINLINE().getGameTurn();
	CvString szLine;

	// 1. Pearl Harbor: every Kido Butai plane at 124,70, Kates, Vals, then Zeros
	CvPlot* pKB = GC.getMapINLINE().plotINLINE(124, 70);
	CvPlot* pPearl = GC.getMapINLINE().plotINLINE(125, 63);
	if (pKB != NULL && pPearl != NULL)
	{
		std::vector<CvUnit*> aPlanes[3];
		CLLNode<IDInfo>* pNode = pKB->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pKB->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getID() && pLoopUnit->getDomainType() == DOMAIN_AIR)
			{
				aPlanes[ww2OpeningPlaneOrder(pLoopUnit)].push_back(pLoopUnit);
			}
		}
		// build 35 (Tigran, 28 Dec 2026: "Script the last 3 Zeros to perform Hangar Bombing, I want to see some plane loss,
		// it was not all about ships on Dec 7"): the last WW2_AI_PEARL_HANGAR_ZEROS (3) A6M2 Zeros of the list bomb the planes
		// parked at Pearl Harbor (Hangar Airbomb) instead of the ships; with no plane to hit they fly Port Airbomb as before.
		static int s_iZero = -2;
		if (s_iZero == -2)
		{
			s_iZero = GC.getInfoTypeForString("UNIT_A6M2_ZERO", true);
		}
		int iHangarZeros = std::max(0, ww2Define("WW2_AI_PEARL_HANGAR_ZEROS", 3));
		int iZerosLeft = 0;
		for (size_t i = 0; i < aPlanes[2].size(); i++)
		{
			if (aPlanes[2][i]->getUnitType() == s_iZero)
			{
				iZerosLeft++;
			}
		}
		int iRaids = 0;
		int iHangarRaids = 0;
		for (int iOrder = 0; iOrder < 3; iOrder++)
		{
			for (size_t i = 0; i < aPlanes[iOrder].size(); i++)
			{
				CvUnit* pPlane = aPlanes[iOrder][i];
				if (iOrder == 2 && pPlane->getUnitType() == s_iZero)
				{
					iZerosLeft--; // Zeros still to come after this one
					if (iZerosLeft < iHangarZeros && pPlane->canAirBomb6At(pKB, 125, 63) && pPlane->airBomb6(125, 63))
					{
						iHangarRaids++;
						continue;
					}
				}
				if (pPlane->canAirBomb4At(pKB, 125, 63) && pPlane->airBomb4(125, 63))
				{
					iRaids++;
				}
			}
		}
		szLine.Format("Pearl Harbor strike: %d Port Airbomb and %d Hangar Airbomb raids from the Kido Butai at (124,70)", iRaids, iHangarRaids);
		ww2OpeningLog(szLine.GetCString());

		// 2. the Kido Butai withdraws (the old scripted move, now after the raid): every ship at 124,70, with its planes aboard
		std::vector<CvUnit*> aShips;
		pNode = pKB->headUnitNode();
		while (pNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
			pNode = pKB->nextUnitNode(pNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == getID() && !pLoopUnit->isCargo())
			{
				aShips.push_back(pLoopUnit);
			}
		}
		for (size_t i = 0; i < aShips.size(); i++)
		{
			aShips[i]->setXY(88, 73, false, true, true);
			aShips[i]->finishMoves();
		}
		szLine.Format("the Kido Butai withdraws from (124,70) to (88,73): %d ships", (int)aShips.size());
		ww2OpeningLog(szLine.GetCString());
	}

	// 3. Force Z: build 35 (Tigran, 27 Dec 2026: "return Z force back to Singapore and rededicate it as target"): the map starts
	// Force Z in Singapore's port (34,43), and the bombers fly Port Airbomb on it. Singapore comes first whenever enemy ships
	// are in its port; only with none there is it the tile within 2 with the strongest enemy fleet, struck at sea with Air
	// Strike (the map had Force Z at 35,44 for a few hours that day). The bombers are Japan's Bettys, Kates (Genzan's torpedo bombers) and,
	// with WW2_AI_FORCE_Z_PLANES 2, Sallys in range of that tile, torpedo bombers first; the tile is seen for the raid only.
	CvPlot* pForceZ = NULL;
	int iBestFleet = 0;
	for (int iDX = -2; iDX <= 2; iDX++)
	{
		for (int iDY = -2; iDY <= 2; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(34, 43, iDX, iDY);
			if (pLoopPlot == NULL)
			{
				continue;
			}
			int iFleet = 0;
			CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
				if (pLoopUnit != NULL && pLoopUnit->getDomainType() == DOMAIN_SEA && atWar(pLoopUnit->getTeam(), getTeam()))
				{
					iFleet += pLoopUnit->baseCombatStr();
				}
			}
			if (iFleet > 0 && iDX == 0 && iDY == 0)
			{
				iFleet = MAX_INT; // Singapore's own port is the target
			}
			if (iFleet > iBestFleet)
			{
				iBestFleet = iFleet;
				pForceZ = pLoopPlot;
			}
		}
	}
	if (pForceZ != NULL)
	{
		int iTX = pForceZ->getX_INLINE();
		int iTY = pForceZ->getY_INLINE();
		bool bPort = pForceZ->isCity();
		UnitTypes eBetty = (UnitTypes)GC.getInfoTypeForString("UNIT_BETTY", true);
		UnitTypes eKate = (UnitTypes)GC.getInfoTypeForString("UNIT_KATE", true);
		UnitTypes eSally = (UnitTypes)GC.getInfoTypeForString("UNIT_SALLY", true);
		bool bSallys = (GC.getDefineINT("WW2_AI_FORCE_Z_PLANES") >= 2);
		bool bSurprise = (GC.getDefineINT("WW2_AI_FORCE_Z_SURPRISE") > 0);
		PromotionTypes eSurprise = (PromotionTypes)GC.getInfoTypeForString("PROMOTION_SURPRISE", true);
		pForceZ->changeVisibilityCount(getTeam(), 1, NO_INVISIBLE, false); // reconnaissance over Force Z, for the raid only
		std::vector<CvUnit*> aBombers[2];	// torpedo bombers (+100% or more against ships) first, then the others
		int iLoop;
		for (CvUnit* pLoopUnit = firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = nextUnit(&iLoop))
		{
			if (pLoopUnit->getDomainType() != DOMAIN_AIR)
			{
				continue;
			}
			UnitTypes eType = pLoopUnit->getUnitType();
			if (eType != eBetty && eType != eKate && (!bSallys || eType != eSally))
			{
				continue;
			}
			if (plotDistance(pLoopUnit->getX_INLINE(), pLoopUnit->getY_INLINE(), iTX, iTY) <= pLoopUnit->airRange())
			{
				aBombers[(pLoopUnit->getUnitInfo().getDomainModifier(DOMAIN_SEA) >= 100) ? 0 : 1].push_back(pLoopUnit);
			}
		}
		int iRaids = 0;
		int iBombers = 0;
		for (int iGroup = 0; iGroup < 2; iGroup++)
		{
			for (size_t i = 0; i < aBombers[iGroup].size(); i++)
			{
				CvUnit* pBomber = aBombers[iGroup][i];
				iBombers++;
				if (bSurprise && eSurprise != NO_PROMOTION)
				{
					pBomber->setHasPromotion(eSurprise, true);
				}
				if (bPort)
				{
					if (pBomber->canAirBomb4At(pBomber->plot(), iTX, iTY) && pBomber->airBomb4(iTX, iTY))
					{
						iRaids++;
					}
				}
				else if (pBomber->canAirStrike(pForceZ) && pBomber->airStrike(pForceZ))
				{
					iRaids++;
				}
			}
		}
		pForceZ->changeVisibilityCount(getTeam(), -1, NO_INVISIBLE, false);
		szLine.Format("Force Z strike: %d %s raids on %d,%d by %d bombers in range", iRaids, bPort ? "Port Airbomb" : "Air Strike", iTX, iTY, iBombers);
		ww2OpeningLog(szLine.GetCString());
	}
}
