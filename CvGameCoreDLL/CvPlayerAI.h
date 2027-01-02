#pragma once

// playerAI.h

#ifndef CIV4_PLAYER_AI_H
#define CIV4_PLAYER_AI_H

#include "CvPlayer.h"
#include "AI_defines.h"

class CvEventTriggerInfo;

// WWII in the Pacific+ (Tigranes, build 24): an AI task force. A few warships of each class sail with assault
// transports as one stack, from a staging port to one target after another (see CvWW2TaskForce.cpp). Saved.
enum WW2TaskForceStates
{
	WW2TF_FORMING = 0,		// members gather in the staging port, transports load troops
	WW2TF_SAILING,			// the stack sails to the water tile next to the target
	WW2TF_SOFTENING,		// ships bombard and carrier planes strike; the troops stay aboard
	WW2TF_LANDING,			// troops land next to the target (Marines attack from the ships), ships keep firing
	WW2TF_RETURNING,		// back to the staging port, then forming again
};

// build 25: CvWW2TaskForce::iFlags
#define WW2TF_FLAG_PICKUP		1	// it already moved its staging port once to pick up troops
#define WW2TF_FLAG_KIDO_BUTAI	2	// AI Japan's first task force: Kido Butai and the fast transports, for Batavia
#define WW2TF_FLAG_COMBINED		4	// build 25b: the same task force for good (Combined Fleet): it never disbands by waiting
#define WW2TF_FLAG_RETARGETED	8	// build 26: the target's defenses held once, it took a nearer target
#define WW2TF_FLAG_COLLECTING	16	// build 26: the Kido Butai sails from port to port to collect its fast transports (build 27: no longer set)
#define WW2TF_FLAG_CRUISERS		32	// build 27: the Kido Butai has taken its cruisers at the rally
#define WW2TF_FLAG_MIDWAY_OUT	64	// build 27: the Kido Butai has sailed for Midway (back in port means Midway is over)
#define WW2TF_FLAG_GUARD		128	// build 35: the AI US's first task force, protects Midway (its target is its own city)
#define WW2TF_FLAG_GUARD_OUT	256	// build 35: the Midway force has left port (saved), a later stop there does not end its guard
#define WW2TF_FLAG_GUARD_HOME	512	// build 35: the Midway force after its guard, until it is back in port

struct CvWW2TaskForce
{
	int iID;
	int iState;
	int iTargetPlot;		// plot index of the target city, -1 none
	int iStagingPlot;		// plot index of the staging port
	int iBombardPlot;		// water tile next to the target the stack sails to
	int iLandingPlot;		// land tile next to the target and the bombard tile, -1 none
	int iFormTurn;			// turn the current forming (or the whole cycle) began
	int iStateTurn;			// turn the current state began
	int iLaunchTurn;		// turn it sailed
	int iSoftenTurns;		// turns of bombardment done at this target
	int iLastSoftenTurn;
	int iLaunchWarships;	// warships when it sailed (it turns back below half)
	int iFlagID;			// unit id of the flagship, -1 none
	int iIdleTurns;			// turns with no target or no path
	int iAttackTurn;		// turn of the attacks counted in iAttacks
	int iAttacks;
	int iFlags;				// build 25 (saved, uiFlag 2): WW2TF_FLAG_* below
	std::vector<int> aiMembers;	// unit ids of all its ships (submarines included, they sail ahead on their own)

	CvWW2TaskForce() : iID(-1), iState(WW2TF_FORMING), iTargetPlot(-1), iStagingPlot(-1), iBombardPlot(-1), iLandingPlot(-1),
		iFormTurn(0), iStateTurn(0), iLaunchTurn(-1), iSoftenTurns(0), iLastSoftenTurn(-1), iLaunchWarships(0), iFlagID(-1),
		iIdleTurns(0), iAttackTurn(-1), iAttacks(0), iFlags(0) {}
};

class CvPlayerAI : public CvPlayer
{

public:

	CvPlayerAI();
	virtual ~CvPlayerAI();

  // inlined for performance reasons
#ifdef _USRDLL
  static CvPlayerAI& getPlayer(PlayerTypes ePlayer) 
  {
	  FAssertMsg(ePlayer != NO_PLAYER, "Player is not assigned a valid value");
	  FAssertMsg(ePlayer < MAX_PLAYERS, "Player is not assigned a valid value");
	  return m_aPlayers[ePlayer]; 
  }
#endif
	DllExport static CvPlayerAI& getPlayerNonInl(PlayerTypes ePlayer);

	static void initStatics();
	static void freeStatics();
	DllExport static bool areStaticsInitialized();

	void AI_init();
	void AI_uninit();
	void AI_reset(bool bConstructor);

	int AI_getFlavorValue(FlavorTypes eFlavor) const;

	void AI_doTurnPre();
	void AI_doTurnPost();
	void AI_doTurnUnitsPre();
	void AI_doTurnUnitsPost();

	void AI_doPeace();

	void AI_updateFoundValues(bool bStartingLoc = false) const;
	void AI_updateAreaTargets();

	int AI_movementPriority(CvSelectionGroup* pGroup) const;
	void AI_unitUpdate();

	void AI_makeAssignWorkDirty();
	void AI_assignWorkingPlots();
	void AI_updateAssignWork();

	void AI_makeProductionDirty();

	void AI_conquerCity(CvCity* pCity);

	bool AI_acceptUnit(CvUnit* pUnit) const;
	bool AI_captureUnit(UnitTypes eUnit, CvPlot* pPlot) const;

	DomainTypes AI_unitAIDomainType(UnitAITypes eUnitAI) const;

	int AI_yieldWeight(YieldTypes eYield) const;
	int AI_commerceWeight(CommerceTypes eCommerce, CvCity* pCity = NULL) const;

	int AI_foundValue(int iX, int iY, int iMinRivalRange = -1, bool bStartingLoc = false) const;

	bool AI_isAreaAlone(CvArea* pArea) const;
	bool AI_isCapitalAreaAlone() const;
	bool AI_isPrimaryArea(CvArea* pArea) const;

	int AI_militaryWeight(CvArea* pArea) const;

	int AI_targetCityValue(CvCity* pCity, bool bRandomize, bool bIgnoreAttackers = false) const;
	CvCity* AI_findTargetCity(CvArea* pArea) const;

	bool AI_isCommercePlot(CvPlot* pPlot) const;
	int AI_getPlotDanger(CvPlot* pPlot, int iRange = -1, bool bTestMoves = true) const;
	int AI_getUnitDanger(CvUnit* pUnit, int iRange = -1, bool bTestMoves = true, bool bAnyDanger = true) const;
	int AI_getWaterDanger(CvPlot* pPlot, int iRange, bool bTestMoves = true) const;

	bool AI_avoidScience() const;
	bool AI_isFinancialTrouble() const;
	int AI_goldTarget() const;
	// WWII in the Pacific+ (Tigranes, build 18): this turn's invasion targets and the own port nearest each one
	void AI_ww2InvasionTargets(std::vector<CvCity*>& apTargets, std::vector<CvCity*>& apStaging) const;
	// WWII in the Pacific+ (Tigranes, build 21): the AI United States (the US invasion fixes apply to it only)
	bool AI_isWW2America() const;
	// WWII in the Pacific+ (Tigranes, build 21): the staging port of the best invasion target (NULL if none)
	CvCity* AI_ww2FrontStaging() const;
	CvCity* AI_ww2FrontTarget() const;	// WW2 build 22: the target in slot 0
	// WWII in the Pacific+ (build 27d): the AI US Pearl Harbor hub (CvWW2TaskForce.cpp)
	void AI_ww2FrenchLanding();	// WW2 build 36: Free France's reinforcements leave their Transports in port
	CvCity* AI_ww2USHub() const;	// Pearl Harbor while the AI US holds it, else NULL (hub rules off)
	bool AI_ww2IsUSMainland(const CvCity* pCity) const;	// an AI US city on the capital's landmass, hub on
	int AI_ww2USTransportRole(const CvUnit* pUnit) const;	// 0 none, 1 shuttle (mainland <-> hub), 2 front (based at the hub), 3 forward shuttle (hub <-> front port, build 28)
	bool AI_ww2USWaitsForFirst(const CvUnit* pUnit) const; // build 32
	bool AI_ww2USIsShuttle(const CvUnit* pUnit) const;
	bool AI_ww2IsFerryShip(const CvUnit* pUnit) const;	// build 34: a ship on ferry duty (Commonwealth: Australia - New Guinea; US: Pearl Harbor - Saipan)
	void AI_ww2UpdateFerries() const;	// build 34: once a turn, keeps the ferries manned
	bool AI_ww2IsBeachheadShip(const CvUnit* pUnit) const;	// build 30: one of the up to 3 transports on beachhead duty (AI, not the US or Japan)
	CvCity* AI_ww2BeachheadPort(const CvUnit* pShip, CvWString& szFront) const;	// build 30: best own port on a land front in reach, NULL if none	// build 28: role 1 or 3, never in a strike or a task force
	int AI_ww2TargetPowerTurn(const CvCity* pTarget) const;	// WW2 build 22: turn the target was last seen, -1 never
	// WWII in the Pacific+ (Tigranes, build 21): defensive power of a target city as last seen (-1 never seen)
	int AI_ww2TargetPower(const CvCity* pTarget) const;
	// WWII in the Pacific+ (Tigranes, build 21): warships an AI US invasion of iHulls loaded transports wants as escort
	int AI_ww2WantedEscorts(int iHulls) const;
	// WWII in the Pacific+ (Tigranes, build 18): an AI with no Oil starts the Synthetic Oil Plant as soon as it can
	void AI_ww2SyntheticFuel();
	// WWII in the Pacific+ (Tigranes, build 24): task forces (CvWW2TaskForce.cpp)
	bool AI_ww2UsesTaskForces() const;
	int AI_ww2TaskForceTransports() const;	// build 30: transports one task force takes (US 6, others 4)
	void AI_ww2DoTaskForces();
	// WWII in the Pacific+ (Tigranes, build 27): the US nuclear project (AI America from WW2_AI_NUCLEAR_TURN)
	bool AI_isWW2NuclearProgram() const;
	bool AI_isWW2BomberTechHelper() const; // build 31: the US's AI teammates research the B-29 while its nuclear program runs
	void AI_ww2NuclearTechs(std::vector<bool>& abNeeded) const;
	void AI_ww2NeededTechs(const char* szGoal1, const char* szGoal2, std::vector<bool>& abNeeded) const; // build 30
	int AI_ww2JapanUranium() const; // build 36: AI Japan: 1 has uranium, -1 has none, 0 the rule does not apply
	bool AI_isWW2BombBuilder() const; // build 36: the US nuclear program, or AI Japan with uranium: builds the bomb
	TechTypes AI_ww2NuclearGoal() const; // build 36: the next of Fission, Atomic Bomb Design, Strategic Bombing it lacks
	void AI_ww2JapanNuclearResearch(); // build 36: AI Japan's research follows its uranium
	bool AI_isWW2CatapultProgram() const; // build 30: AI Japan goes for Steam Catapults (the I-400's tech)
	TechTypes AI_ww2MissingFalloutTech() const; // build 32: the tech (Fission) this nation still lacks to clear fallout
	void AI_ww2FissionEmergency(); // build 32: a bombed computer nation drops its research for that tech
	int AI_ww2TaskForceIndex(const CvUnit* pUnit) const;	// index of the task force the ship belongs to, -1 none
	CvWW2TaskForce* AI_ww2TaskForceAt(int iIndex);
	const CvWW2TaskForce* AI_ww2TaskForceAt(int iIndex) const;
	int AI_ww2NumTaskForces() const;
	bool AI_ww2PortKeepsTroops(const CvPlot* pPlot) const;	// build 31: a task force forms here and has room for the troops here
	CvCity* AI_ww2TaskForceTroopPort(const CvArea* pWaterArea = NULL) const;	// staging port of a forming task force short of troops
	CvCity* AI_ww2FirstTargetHub() const;	// build 35: Pearl Harbor, while the AI US gathers troops there for Guadalcanal (NULL: no)
	CvCity* AI_ww2FirstTargetPort() const;	// build 35: the same, while it still lacks troops
	int AI_ww2FirstTargetTroops(bool bTraining) const;	// build 35: the landing troops for it that the US has
	int AI_ww2InfantryLeft(const CvUnit* pUnit) const;	// build 35: own defenders on its tile without it, artillery not counted
	bool AI_ww2FliesToFirstTarget(const CvUnit* pUnit) const;	// build 35: this one is flown there, no ship takes it
	CvCity* AI_ww2HomeFortress() const;	// build 36: SYDNEY, while an AI enemy of Japan holds it (NULL: not this nation)
	CvCity* AI_ww2KMTCapital() const;	// build 36: Nationalist China's capital while she is at war (NULL: not this nation)
	int AI_ww2KMTCapitalShort() const;	// build 36: land units still missing from its garrison
	CvCity* AI_ww2ThreatenedCity() const;	// build 36: its victory city with an enemy landing fleet nearby that gets the next airlift
	CvCity* AI_ww2HoldCity(const CvUnit* pFlyer = NULL) const;	// build 31: the victory city it just captured, which gets all its airlifts (NULL: none)
	CvCity* AI_ww2MagicMidway() const;	// build 31: Midway, while the AI US reinforces it after an early Magic event (NULL: no)
	bool AI_ww2MidwayTroopsFull(const CvUnit* pTransport) const;	// build 32: this transport's Midway force has all the troops it may take
	CvCity* AI_ww2MidwayTroopPort() const;	// build 31: AI Japan: the port where the Midway force still lacks landing troops (NULL: none)
	bool AI_ww2IsMidwayAttacker(const CvUnit* pUnit) const;	// build 31: a landing troop strong enough to be flown there
	bool AI_ww2WantedAtMidway(const CvUnit* pUnit) const;	// build 31: it waits for (or walks to) the airlift to Midway
	bool AI_ww2IsMidwayDefender(const CvUnit* pUnit) const;	// build 31: strong enough to be flown to Midway
	CvCity* AI_ww2AirliftCityFor(const CvUnit* pUnit) const;	// build 31: the Air Transport city this unit rallies at (NULL: none)
	// build 31: the Commonwealth's land campaigns, front 0 Burma, 1 New Guinea
	CvPlot* AI_ww2FrontTarget(int iFront) const;	// the city to take next ; NULL: no campaign
	CvCity* AI_ww2FrontHold(int iFront) const;	// front 2, all its cities Japanese: the one its army holds (Myitkyina); NULL: none
	CvCity* AI_ww2FrontBase(int iFront) const;	// the own city where its army gathers (NULL: no campaign)
	int AI_ww2FrontOfCity(const CvCity* pCity) const;	// the front an own city feeds, -1 none
	CvCity* AI_ww2FerryPort() const;	// Weipa, while it is an own city
	bool AI_ww2NoStagingPort(const CvCity* pCity) const;	// build 31: Singapore, for the AI Commonwealth
	CvCity* AI_ww2FerryDestination() const;	// the own New Guinea city the ferry sails to
	int AI_ww2FrontTroops(int iFront, int* piGuns, bool bFeeders) const;	// attack troops and guns in those cities and around, built or in production
	CvCity* AI_ww2TroopFront() const;	// where landing troops are flown (task force port, Japan's New Guinea front, US front port)
	void AI_ww2TaskForceLog(const CvWW2TaskForce& kTF, const char* szText) const;
	int AI_ww2KidoButaiState() const { return m_iWW2KidoButaiState; }	// build 25: 0 not yet, 1 TF1 on Batavia, 2 done
	void AI_ww2SetKidoButaiState(int iState) { m_iWW2KidoButaiState = iState; }
	// build 27: 0 = south (Saigon rally, Singapore and Batavia), 1 = Midway by way of Tokyo (Yamato joins there)
	int AI_ww2KidoButaiPhase() const { return m_iWW2KidoButaiPhase; }
	void AI_ww2SetKidoButaiPhase(int iPhase) { m_iWW2KidoButaiPhase = iPhase; }
	int AI_ww2KidoButaiSouthTurn() const { return m_iWW2KidoButaiSouthTurn; }	// build 27: first sailed from the rally, -1 not yet
	void AI_ww2SetKidoButaiSouthTurn(int iTurn) { m_iWW2KidoButaiSouthTurn = iTurn; }
	// build 27: fast transport id -> destroyer id escorting it to the Kido Butai's port, and fast transport id ->
	// turn it began to wait for an escort (not saved: after a load the escorts are given out again)
	std::map<int, int>& AI_ww2KidoButaiEscorts() { return m_mapWW2KidoButaiEscort; }
	std::map<int, int>& AI_ww2KidoButaiWaitTurns() { return m_mapWW2KidoButaiWait; }
	// build 27b: escorts on their way to Yamato (not saved: recruited again after a load)
	std::vector<int>& AI_ww2YamatoEscortsOnWay() { return m_aiWW2YamatoEscortWay; }
	const std::vector<int>& AI_ww2YamatoEscortsOnWay() const { return m_aiWW2YamatoEscortWay; }
	bool AI_ww2KidoButaiLanding(const CvPlot* pTarget) const;
	bool AI_ww2KidoButaiGoesSouth() const;							// build 31: it still has Batavia and Singapore to take
	bool AI_ww2MacArthurMayBoard(const CvUnit* pTransport);			// build 30: MacArthur may board this task force transport
	CvUnit* AI_ww2MacArthurTransportHere(const CvUnit* pMac);		// build 30: a task force transport he may board where he is
	CvPlot* AI_ww2MacArthurStagingNear(const CvUnit* pMac);		// build 30: a nearby staging port of such a task force
	int AI_ww2MacArthurAboard(const CvUnit* pMac, CvPlot*& pAshore);	// build 30: 1 stays aboard, 0 goes ashore	// build 25: TF1 is landing at this target
	int AI_ww2NewTaskForceID() { return ++m_iWW2NextTaskForceID; }
	// build 25: AI Japan's opening draft (turns 22-32): the newest draftee walks to Tokyo, the one before flies out
	void AI_ww2JapanOpeningDraft();
	bool AI_ww2IsJapanAI() const;
	void AI_ww2ForceTunnels();	// build 30
	int AI_ww2LastDraftee() const { return m_iWW2LastDraftee; }
	int AI_ww2DraftFlyer() const { return m_iWW2DraftFlyer; }
	void AI_ww2SetDraftFlyer(int iID) { m_iWW2DraftFlyer = iID; }
	void AI_ww2EndOpeningDraft() { m_iWW2DraftFlyer = -1; m_iWW2LastDraftee = -1; }	// build 31: the last one flew to Tarawa
	bool AI_ww2IsOpeningDraftee(const CvUnit* pUnit) const;	// build 31: no stack and no transport takes it
	void AI_ww2FreeOpeningDraftee(int iID);	// build 31
	bool AI_ww2DraftFlyerReserves(const CvUnit* pUnit) const;	// build 31: Tokyo's airlift is kept for the draftee
	bool AI_ww2IsEmptyCity(const CvCity* pCity, const CvUnit* pIgnore) const;
	CvCity* AI_ww2DraftFlyerTarget(const CvUnit* pUnit) const;
	// build 25: a far-off city-attack stack's nearby target (group id -> plot index, turn chosen); kept in memory only
	int AI_ww2NearbyTarget(int iGroup) const { std::map<int, std::pair<int, int> >::const_iterator it = m_mapWW2NearbyTarget.find(iGroup); return (it == m_mapWW2NearbyTarget.end()) ? -1 : it->second.first; }
	void AI_ww2SetNearbyTarget(int iGroup, int iPlot);
	// WW2 build 27: a land stack's Fort target (CvUnitAI::AI_ww2FortTarget), kept a few turns; in memory only
	int AI_ww2FortTarget(int iGroup) const;
	void AI_ww2SetFortTarget(int iGroup, int iPlot);
	// build 25: AI Japan's veterans going home to upgrade
	int AI_ww2VeteranTrip(int iUnitID) const { std::map<int, int>::const_iterator it = m_mapWW2VeteranHome.find(iUnitID); return (it == m_mapWW2VeteranHome.end()) ? -1 : it->second; }
	void AI_ww2SetVeteranTrip(int iUnitID, int iValue);
	int AI_ww2VeteranRetryTurn(int iUnitID) const { std::map<int, int>::const_iterator it = m_mapWW2VeteranRetry.find(iUnitID); return (it == m_mapWW2VeteranRetry.end()) ? -1 : it->second; }
	void AI_ww2SetVeteranRetryTurn(int iUnitID, int iTurn);
	void AI_ww2LogVeterans();
	void AI_ww2LogRaiders(); // build 30: one status line per raider per turn (in port or at sea)
	void AI_ww2LogManila();	// build 26: AI Japan's strength next to Manila against its defenders, turns 22-40
	void AI_ww2AddTaskForce(const CvWW2TaskForce& kTF) { m_aWW2TaskForces.push_back(kTF); }
	CvPlot* AI_ww2StrikePlanTarget();	// build 35: the one enemy city this AI softens before its troops attack, NULL none
	bool AI_ww2StrikePlanHolds(const CvUnit* pUnit);	// build 35: this land attacker waits next to the target this turn
	void AI_ww2SupplyCutPlots(const CvCity* pCity, std::vector<int>& aiPlots);	// build 36: road tiles whose loss cuts this enemy city off from its capital
	bool AI_ww2TakeCutBomber();	// build 36: one of this turn's few bombers sent against a road
	void AI_ww2StrikePlanLog(const char* szText) const;	// build 35: Logs/WW2_StrikePlan.log
	bool AI_ww2OpeningStrikesPending() const;	// build 35: AI Japan's Pearl Harbor and Force Z raids are still to fly this turn
	bool AI_ww2OpeningPlanesReady() const;	// build 35: a Kido Butai plane at 124,70 can still raid Pearl Harbor
	void AI_ww2OpeningStrikes();	// build 35: the raids and the Kido Butai's withdrawal, once
	int AI_ww2KnownStrength(const CvPlot* pPlot) const;	// build 31: the defenders seen in a city now, else when last met; 0 unknown
	void AI_ww2SetMetStrength(int iPlot, int iStrength);
	void AI_ww2AddMidwayGuard(int iMidwayPlot, int iHubPlot);	// build 35: the AI US's first task force
	int AI_ww2MetStrength(int iPlot) const;	// build 31: the stored number, 0 if none
	void AI_ww2NotePortShips();	// build 31: remembers Japan's carriers and battleships seen in port
	int AI_ww2KnownPortShips(const CvPlot* pPlot) const;	// build 31: how many are seen in that port now, else when last seen a few turns ago
	// WWII in the Pacific+ (Tigranes, build 24): AI Allied resource gifts and trade with the USSR
	void AI_ww2AlliedSupply();

	TechTypes AI_bestTech(int iMaxPathLength = 1, bool bIgnoreCost = false, bool bAsync = false, TechTypes eIgnoreTech = NO_TECH, AdvisorTypes eIgnoreAdvisor = NO_ADVISOR) const;
	void AI_chooseFreeTech();
	void AI_chooseResearch();

	DllExport DiploCommentTypes AI_getGreeting(PlayerTypes ePlayer) const;
	bool AI_isWillingToTalk(PlayerTypes ePlayer) const;
	bool AI_demandRebukedSneak(PlayerTypes ePlayer) const;
	bool AI_demandRebukedWar(PlayerTypes ePlayer) const;
	bool AI_hasTradedWithTeam(TeamTypes eTeam) const;

	AttitudeTypes AI_getAttitude(PlayerTypes ePlayer, bool bForced = true) const;
	int AI_getAttitudeVal(PlayerTypes ePlayer, bool bForced = true) const;
	static AttitudeTypes AI_getAttitudeFromValue(int iAttitudeVal);

	int AI_calculateStolenCityRadiusPlots(PlayerTypes ePlayer) const;
	int AI_getCloseBordersAttitude(PlayerTypes ePlayer) const;

	int AI_getWarAttitude(PlayerTypes ePlayer) const;
	int AI_getPeaceAttitude(PlayerTypes ePlayer) const;
	int AI_getSameReligionAttitude(PlayerTypes ePlayer) const;
	int AI_getDifferentReligionAttitude(PlayerTypes ePlayer) const;
	int AI_getBonusTradeAttitude(PlayerTypes ePlayer) const;
	int AI_getOpenBordersAttitude(PlayerTypes ePlayer) const;
	int AI_getDefensivePactAttitude(PlayerTypes ePlayer) const;
	int AI_getRivalDefensivePactAttitude(PlayerTypes ePlayer) const;
	int AI_getRivalVassalAttitude(PlayerTypes ePlayer) const;
	int AI_getShareWarAttitude(PlayerTypes ePlayer) const;
	int AI_getFavoriteCivicAttitude(PlayerTypes ePlayer) const;
	int AI_getTradeAttitude(PlayerTypes ePlayer) const;
	int AI_getRivalTradeAttitude(PlayerTypes ePlayer) const;
	int AI_getMemoryAttitude(PlayerTypes ePlayer, MemoryTypes eMemory) const;
	int AI_getColonyAttitude(PlayerTypes ePlayer) const;

	PlayerVoteTypes AI_diploVote(const VoteSelectionSubData& kVoteData, VoteSourceTypes eVoteSource, bool bPropose);

	int AI_dealVal(PlayerTypes ePlayer, const CLinkList<TradeData>* pList, bool bIgnoreAnnual = false, int iExtra = 1) const;
	bool AI_goldDeal(const CLinkList<TradeData>* pList) const;
	int AI_ww2ParanoidHumanPrice(PlayerTypes ePlayer, int iValue) const; // build 30
	int AI_ww2AttitudeValForLog(PlayerTypes ePlayer) const; // build 30: WW2_Diplomacy.log, leaves the AI's caches as they were
	CvString AI_ww2AttitudeBreakdown(PlayerTypes ePlayer) const; // build 30: the same, its parts as text
	int AI_ww2ForgetPlayer(PlayerTypes ePlayer); // build 37 patches: the diplomacy reset of 1946 (CvGame::ww2ForgetDiplomacy)
	int AI_ww2SetAttitudeTarget(PlayerTypes ePlayer, int iTarget); // build 37 patches: the extra attitude that gives iTarget; exposed to Python
	bool AI_ww2ConsiderOfferInner(PlayerTypes ePlayer, const CLinkList<TradeData>* pTheirList, const CLinkList<TradeData>* pOurList, int iChange, bool bIgnoreDenial = false) const; // build 30
	bool AI_considerOffer(PlayerTypes ePlayer, const CLinkList<TradeData>* pTheirList, const CLinkList<TradeData>* pOurList, int iChange = 1) const;
	bool AI_counterPropose(PlayerTypes ePlayer, const CLinkList<TradeData>* pTheirList, const CLinkList<TradeData>* pOurList, CLinkList<TradeData>* pTheirInventory, CLinkList<TradeData>* pOurInventory, CLinkList<TradeData>* pTheirCounter, CLinkList<TradeData>* pOurCounter) const;

	DllExport int AI_maxGoldTrade(PlayerTypes ePlayer) const;

	DllExport int AI_maxGoldPerTurnTrade(PlayerTypes ePlayer) const;
	int AI_goldPerTurnTradeVal(int iGoldPerTurn) const;

	int AI_bonusVal(BonusTypes eBonus, int iChange = 1) const;
	int AI_baseBonusVal(BonusTypes eBonus) const;
	int AI_bonusTradeVal(BonusTypes eBonus, PlayerTypes ePlayer, int iChange) const;
	int AI_ww2BonusBaseTradeVal(BonusTypes eBonus, PlayerTypes ePlayer, int iChange) const; // build 36
	bool AI_ww2IsCorporatePrice(BonusTypes eBonus, PlayerTypes eBuyer) const; // build 36
	bool AI_ww2IsFavoriteCivicPrice(PlayerTypes eBuyer) const; // build 36
	DenialTypes AI_bonusTrade(BonusTypes eBonus, PlayerTypes ePlayer) const;
	DenialTypes AI_ww2BonusTrade(BonusTypes eBonus, PlayerTypes ePlayer, bool bIgnoreCorporations) const; // build 33
	int AI_corporationBonusVal(BonusTypes eBonus) const;

	int AI_cityTradeVal(CvCity* pCity) const;
	DenialTypes AI_cityTrade(CvCity* pCity, PlayerTypes ePlayer) const;

	int AI_stopTradingTradeVal(TeamTypes eTradeTeam, PlayerTypes ePlayer) const;
	DenialTypes AI_stopTradingTrade(TeamTypes eTradeTeam, PlayerTypes ePlayer) const;

	int AI_civicTradeVal(CivicTypes eCivic, PlayerTypes ePlayer) const;
	DenialTypes AI_civicTrade(CivicTypes eCivic, PlayerTypes ePlayer) const;

	int AI_religionTradeVal(ReligionTypes eReligion, PlayerTypes ePlayer) const;
	DenialTypes AI_religionTrade(ReligionTypes eReligion, PlayerTypes ePlayer) const;

	int AI_unitImpassableCount(UnitTypes eUnit) const;
	int AI_unitValue(UnitTypes eUnit, UnitAITypes eUnitAI, CvArea* pArea) const;
	int AI_totalUnitAIs(UnitAITypes eUnitAI) const;
	int AI_totalAreaUnitAIs(CvArea* pArea, UnitAITypes eUnitAI) const;
	int AI_totalWaterAreaUnitAIs(CvArea* pArea, UnitAITypes eUnitAI) const;
	int AI_countCargoSpace(UnitAITypes eUnitAI) const;

	int AI_neededExplorers(CvArea* pArea) const;
	int AI_neededWorkers(CvArea* pArea) const;
	int AI_neededMissionaries(CvArea* pArea, ReligionTypes eReligion) const;
	int AI_neededExecutives(CvArea* pArea, CorporationTypes eCorporation) const;
	
	int AI_missionaryValue(CvArea* pArea, ReligionTypes eReligion, PlayerTypes* peBestPlayer = NULL) const;
	int AI_executiveValue(CvArea* pArea, CorporationTypes eCorporation, PlayerTypes* peBestPlayer = NULL) const;
	
	int AI_corporationValue(CorporationTypes eCorporation, CvCity* pCity = NULL) const;
	
	int AI_adjacentPotentialAttackers(CvPlot* pPlot, bool bTestCanMove = false) const;
	int AI_totalMissionAIs(MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_areaMissionAIs(CvArea* pArea, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_plotTargetMissionAIs(CvPlot* pPlot, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL, int iRange = 0) const;
	int AI_plotTargetMissionAIs(CvPlot* pPlot, MissionAITypes eMissionAI, int& iClosestTargetRange, CvSelectionGroup* pSkipSelectionGroup = NULL, int iRange = 0) const;
	int AI_plotTargetMissionAIs(CvPlot* pPlot, MissionAITypes* aeMissionAI, int iMissionAICount, int& iClosestTargetRange, CvSelectionGroup* pSkipSelectionGroup = NULL, int iRange = 0) const;
	int AI_unitTargetMissionAIs(CvUnit* pUnit, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_unitTargetMissionAIs(CvUnit* pUnit, MissionAITypes* aeMissionAI, int iMissionAICount, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_enemyTargetMissionAIs(MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_enemyTargetMissionAIs(MissionAITypes* aeMissionAI, int iMissionAICount, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_wakePlotTargetMissionAIs(CvPlot* pPlot, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	

	CivicTypes AI_bestCivic(CivicOptionTypes eCivicOption) const;
	int AI_civicValue(CivicTypes eCivic) const;

	ReligionTypes AI_bestReligion() const;
	int AI_religionValue(ReligionTypes eReligion) const;

	EspionageMissionTypes AI_bestPlotEspionage(CvPlot* pSpyPlot, PlayerTypes& eTargetPlayer, CvPlot*& pPlot, int& iData) const;
	int AI_espionageVal(PlayerTypes eTargetPlayer, EspionageMissionTypes eMission, CvPlot* pPlot, int iData) const;

	int AI_getPeaceWeight() const;
	void AI_setPeaceWeight(int iNewValue);

	int AI_getEspionageWeight() const;
	void AI_setEspionageWeight(int iNewValue);

	int AI_getAttackOddsChange() const;
	void AI_setAttackOddsChange(int iNewValue);

	int AI_getCivicTimer() const;
	void AI_setCivicTimer(int iNewValue);
	void AI_changeCivicTimer(int iChange);

	int AI_getReligionTimer() const;
	void AI_setReligionTimer(int iNewValue);
	void AI_changeReligionTimer(int iChange);

	int AI_getExtraGoldTarget() const;
	void AI_setExtraGoldTarget(int iNewValue);

	int AI_getNumTrainAIUnits(UnitAITypes eIndex) const;
	void AI_changeNumTrainAIUnits(UnitAITypes eIndex, int iChange);

	int AI_getNumAIUnits(UnitAITypes eIndex) const;
	void AI_changeNumAIUnits(UnitAITypes eIndex, int iChange);

	int AI_getSameReligionCounter(PlayerTypes eIndex) const;
	void AI_changeSameReligionCounter(PlayerTypes eIndex, int iChange);

	int AI_getDifferentReligionCounter(PlayerTypes eIndex) const;
	void AI_changeDifferentReligionCounter(PlayerTypes eIndex, int iChange);

	int AI_getFavoriteCivicCounter(PlayerTypes eIndex) const;
	void AI_changeFavoriteCivicCounter(PlayerTypes eIndex, int iChange);

	int AI_getBonusTradeCounter(PlayerTypes eIndex) const;
	void AI_changeBonusTradeCounter(PlayerTypes eIndex, int iChange);

	int AI_getPeacetimeTradeValue(PlayerTypes eIndex) const;
	void AI_changePeacetimeTradeValue(PlayerTypes eIndex, int iChange);

	int AI_getPeacetimeGrantValue(PlayerTypes eIndex) const;
	void AI_changePeacetimeGrantValue(PlayerTypes eIndex, int iChange);

	int AI_getGoldTradedTo(PlayerTypes eIndex) const;
	void AI_changeGoldTradedTo(PlayerTypes eIndex, int iChange);

	int AI_getAttitudeExtra(PlayerTypes eIndex) const;
	void AI_setAttitudeExtra(PlayerTypes eIndex, int iNewValue);
	void AI_changeAttitudeExtra(PlayerTypes eIndex, int iChange);

	bool AI_isFirstContact(PlayerTypes eIndex) const;
	void AI_setFirstContact(PlayerTypes eIndex, bool bNewValue);

	int AI_getContactTimer(PlayerTypes eIndex1, ContactTypes eIndex2) const;
	void AI_changeContactTimer(PlayerTypes eIndex1, ContactTypes eIndex2, int iChange);

	int AI_getMemoryCount(PlayerTypes eIndex1, MemoryTypes eIndex2) const;
	void AI_changeMemoryCount(PlayerTypes eIndex1, MemoryTypes eIndex2, int iChange);

	int AI_calculateGoldenAgeValue() const;

	void AI_doCommerce();

	EventTypes AI_chooseEvent(int iTriggeredId) const;
	virtual void AI_launch(VictoryTypes eVictory);

	int AI_getCultureVictoryStage() const;
	
	int AI_cultureVictoryTechValue(TechTypes eTech) const;
	
	bool AI_isDoStrategy(int iStrategy) const;
	void AI_forceUpdateStrategies();

	void AI_nowHasTech(TechTypes eTech);
	
    int AI_countDeadlockedBonuses(CvPlot* pPlot) const;
    
    int AI_getOurPlotStrength(CvPlot* pPlot, int iRange, bool bDefensiveBonuses, bool bTestMoves) const;
    int AI_getEnemyPlotStrength(CvPlot* pPlot, int iRange, bool bDefensiveBonuses, bool bTestMoves) const;

	int AI_goldToUpgradeAllUnits(int iExpThreshold = 0) const;

	int AI_goldTradeValuePercent() const;
	
	int AI_averageYieldMultiplier(YieldTypes eYield) const;
	int AI_averageCommerceMultiplier(CommerceTypes eCommerce) const;
	int AI_averageGreatPeopleMultiplier() const;
	int AI_averageCommerceExchange(CommerceTypes eCommerce) const;
	
	int AI_playerCloseness(PlayerTypes eIndex, int iMaxDistance) const;
	
	int AI_getTotalCityThreat() const;
	int AI_getTotalFloatingDefenseNeeded() const;
	
	
	int AI_getTotalAreaCityThreat(CvArea* pArea) const;
	int AI_countNumAreaHostileUnits(CvArea* pArea, bool bPlayer, bool bTeam, bool bNeutral, bool bHostile) const;
	int AI_getTotalFloatingDefendersNeeded(CvArea* pArea) const;
	int AI_getTotalFloatingDefenders(CvArea* pArea) const;
	bool AI_ww2EnoughArtillery(CvArea* pArea) const; // WWII in the Pacific+ (build 28): artillery cap per area

	RouteTypes AI_bestAdvancedStartRoute(CvPlot* pPlot, int* piYieldValue = NULL) const;
	UnitTypes AI_bestAdvancedStartUnitAI(CvPlot* pPlot, UnitAITypes eUnitAI) const;
	CvPlot* AI_advancedStartFindCapitalPlot() const;
	
	bool AI_advancedStartPlaceExploreUnits(bool bLand);
	void AI_advancedStartRevealRadius(CvPlot* pPlot, int iRadius);
	bool AI_advancedStartPlaceCity(CvPlot* pPlot);
	bool AI_advancedStartDoRoute(CvPlot* pFromPlot, CvPlot* pToPlot);
	void AI_advancedStartRouteTerritory();
	void AI_doAdvancedStart(bool bNoExit = false);
	
	int AI_getMinFoundValue() const;
	
	void AI_recalculateFoundValues(int iX, int iY, int iInnerRadius, int iOuterRadius) const;
	
	void AI_updateCitySites(int iMinFoundValueThreshold, int iMaxSites) const;
	void AI_invalidateCitySites(int iMinFoundValueThreshold) const;
	bool AI_isPlotCitySite(CvPlot* pPlot) const;
	int AI_getNumAreaCitySites(int iAreaID, int& iBestValue) const;
	int AI_getNumAdjacentAreaCitySites(int iWaterAreaID, int iExcludeArea, int& iBestValue) const;
	
	int AI_getNumCitySites() const;
	CvPlot* AI_getCitySite(int iIndex) const;
	
	int AI_bestAreaUnitAIValue(UnitAITypes eUnitAI, CvArea* pArea, UnitTypes* peBestUnitType = NULL) const;
	int AI_bestCityUnitAIValue(UnitAITypes eUnitAI, CvCity* pCity, UnitTypes* peBestUnitType = NULL) const;
	
	int AI_calculateTotalBombard(DomainTypes eDomain) const;
	
	int AI_getUnitClassWeight(UnitClassTypes eUnitClass) const;
	int AI_getUnitCombatWeight(UnitCombatTypes eUnitCombat) const;
	int AI_calculateUnitAIViability(UnitAITypes eUnitAI, DomainTypes eDomain) const;
	
	void AI_updateBonusValue();
	void AI_updateBonusValue(BonusTypes eBonus);
	
	int AI_getAttitudeWeight(PlayerTypes ePlayer) const;

	ReligionTypes AI_chooseReligion();
	
	int AI_getPlotAirbaseValue(CvPlot* pPlot) const;
	int AI_getPlotCanalValue(CvPlot* pPlot) const;

	bool AI_isPlotThreatened(CvPlot* pPlot, int iRange = -1, bool bTestMoves = true) const;

	bool AI_isFirstTech(TechTypes eTech) const;

	// for serialization
  virtual void read(FDataStreamBase* pStream);
  virtual void write(FDataStreamBase* pStream);

protected:

	static CvPlayerAI* m_aPlayers;

	int m_iPeaceWeight;
	int m_iEspionageWeight;
	int m_iAttackOddsChange;
	int m_iCivicTimer;
	int m_iReligionTimer;
	int m_iExtraGoldTarget;
	
	mutable int m_iStrategyHash;
	// build 18 invasion target cache, rebuilt once per turn, not saved
	mutable int m_iWW2InvasionTurn;
	mutable std::vector<IDInfo> m_aWW2InvasionTargets;
	mutable std::vector<IDInfo> m_aWW2InvasionStaging;
	// build 21: plot index -> (turn last computed, defensive power seen); in memory only, not saved
	mutable std::map<int, std::pair<int, int> > m_mapWW2TargetPower;
	mutable int m_iWW2NavalThreatTurn;	// build 21: enemy warships seen near the front target, once per turn
	mutable int m_iWW2NavalThreat;
	mutable int m_iWW2ShuttleTurn;	// build 27d: the Liberty ships on shuttle duty, recounted once a turn; not saved
	mutable std::vector<int> m_aiWW2ShuttleLiberty;
	mutable std::vector<int> m_aiWW2ForwardLiberty;
	mutable std::vector<int> m_aiWW2FirstLiberty;	// build 32: kept free for the first task force target; not saved
	// build 35: the strike plan (not saved; picked again after a load)
	int m_iWW2PlanTurn;		// turn the plan was last checked
	int m_iWW2PlanPlot;		// plot index of the target city, -1 none
	int m_iWW2PlanStart;	// turn the plan began
	int m_iWW2PlanHolds;	// turns the troops have waited at this target
	int m_iWW2PlanHoldTurn;	// last turn they waited
	int m_iWW2PlanAssets;	// planes and ships that can bring the city's defenses down, counted this turn
	int m_iWW2PlanNoTroops;	// turns in a row with too few troops next to the target
	std::map<int, std::pair<int, std::vector<int> > > m_mapWW2CutPlots;	// build 36: city plot -> (turn worked out, road tiles); not saved
	int m_iWW2CutBomberTurn;	// build 36: not saved
	int m_iWW2CutBombers;
	int m_iWW2OpeningTurn;	// build 35: turn AI Japan's opening raids were flown, -1 none (not saved; the planes' used attacks stop a repeat)
	mutable int m_iWW2FerryTurn;	// build 34: the turn the ferries were last counted; not saved (the mark is the ship's script data)
	mutable int m_iWW2ThreatTurn;	// build 36: the turn the threatened victory cities were last looked for; not saved
	mutable std::vector<int> m_aiWW2ThreatCities;
	mutable int m_iWW2BeachheadTurn;	// build 30: the transports on beachhead duty, recounted once a turn; not saved
	mutable std::vector<int> m_aiWW2BeachheadShips;	// build 28: the Liberty ships on the forward shuttle; not saved
	mutable int m_iStrategyHashCacheTurn;
	// build 24: task forces (saved, uiFlag 1)
	std::vector<CvWW2TaskForce> m_aWW2TaskForces;
	std::map<int, int> m_mapWW2PortShips;	// build 31 (saved, uiFlag 5): port plot -> turn * 100 + Japan's carriers and battleships seen there
	std::map<int, int> m_mapWW2MetStrength;	// build 31 (saved, uiFlag 4): target plot -> defenders' strength a task force last met there
	int m_iWW2NextTaskForceID;
	int m_iWW2TaskForceTryTurn;	// last turn a new task force was looked for (not saved)
	// build 25 (saved, uiFlag 2)
	std::map<int, int> m_mapWW2VeteranHome;		// unit id -> turn its trip home to upgrade began (AI Japan)
	std::map<int, int> m_mapWW2VeteranRetry;	// unit id -> first turn it may try again
	std::vector<int> m_aiWW2DraftedCities;		// city ids that drafted in this round of the opening (AI Japan)
	int m_iWW2LastDraftee;						// unit id of the last opening draftee, -1 none
	int m_iWW2DraftFlyer;						// unit id of the draftee to fly out of Tokyo, -1 none
	int m_iWW2KidoButaiState;					// 0 not yet, 1 TF1 formed, 2 done (released or failed)
	int m_iWW2KidoButaiPhase;					// build 27 (saved, uiFlag 3): 0 south, 1 Midway
	int m_iWW2KidoButaiSouthTurn;				// build 27 (saved, uiFlag 3): turn it first sailed from the Saigon rally, -1 not yet
	std::map<int, int> m_mapWW2KidoButaiEscort;	// build 27 (not saved)
	std::map<int, int> m_mapWW2KidoButaiWait;	// build 27 (not saved)
	std::vector<int> m_aiWW2YamatoEscortWay;	// build 27b (not saved)
	// build 25 (in memory only): sticky nearby target of a land stack, group id -> (target plot, turn set)
	std::map<int, std::pair<int, int> > m_mapWW2NearbyTarget;
	std::map<int, std::pair<int, int> > m_mapWW2FortTarget;	// build 27: group ID -> (Fort plot, turn chosen); not saved
	
	
	mutable int m_iAveragesCacheTurn;
	
	mutable int m_iAverageGreatPeopleMultiplier;
	
	mutable int *m_aiAverageYieldMultiplier;
	mutable int *m_aiAverageCommerceMultiplier;
	mutable int *m_aiAverageCommerceExchange;
	
	mutable int m_iUpgradeUnitsCacheTurn;
	mutable int m_iUpgradeUnitsCachedExpThreshold;
	mutable int m_iUpgradeUnitsCachedGold;
	
	
	int *m_aiNumTrainAIUnits;
	int *m_aiNumAIUnits;
	int* m_aiSameReligionCounter;
	int* m_aiDifferentReligionCounter;
	int* m_aiFavoriteCivicCounter;
	int* m_aiBonusTradeCounter;
	int* m_aiPeacetimeTradeValue;
	int* m_aiPeacetimeGrantValue;
	int* m_aiGoldTradedTo;
	int* m_aiAttitudeExtra;
	int* m_aiBonusValue;
	int* m_aiUnitClassWeights;
	int* m_aiUnitCombatWeights;

	mutable int* m_aiCloseBordersAttitudeCache;


	bool* m_abFirstContact;

	int** m_aaiContactTimer;
	int** m_aaiMemoryCount;
	
	mutable std::vector<int> m_aiAICitySites;
	
	bool m_bWasFinancialTrouble;
	int m_iTurnLastProductionDirty;

	void AI_doCounter();
	void AI_doMilitary();
	void AI_doResearch();
	void AI_doCivics();
	void AI_doReligion();
	void AI_doDiplo();
	void AI_doSplit();
	void AI_doCheckFinancialTrouble();
	
	bool AI_disbandUnit(int iExpThreshold, bool bObsolete);
	
	int AI_getStrategyHash() const;
	void AI_calculateAverages() const;
	
	int AI_getHappinessWeight(int iHappy, int iExtraPop) const;
	int AI_getHealthWeight(int iHealth, int iExtraPop) const;
	
	void AI_convertUnitAITypesForCrush();
	int AI_eventValue(EventTypes eEvent, const EventTriggeredData& kTriggeredData) const;
		
	void AI_doEnemyUnitData();
	void AI_invalidateCloseBordersAttitudeCache();
	
	friend class CvGameTextMgr;
};

// helper for accessing static functions
#ifdef _USRDLL
#define GET_PLAYER CvPlayerAI::getPlayer
#else
#define GET_PLAYER CvPlayerAI::getPlayerNonInl
#endif

#endif
