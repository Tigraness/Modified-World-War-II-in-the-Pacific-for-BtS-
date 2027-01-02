#pragma once

// unitAI.h

#ifndef CIV4_UNIT_AI_H
#define CIV4_UNIT_AI_H

#include "CvUnit.h"

class CvCity;
struct CvWW2TaskForce;

class CvUnitAI : public CvUnit
{

public:

  CvUnitAI();
  virtual ~CvUnitAI();

  void AI_init(UnitAITypes eUnitAI);
	void AI_uninit();
	void AI_reset(UnitAITypes eUnitAI = NO_UNITAI);

	bool AI_update();
	bool AI_follow();
	bool AI_ww2SovietSleep(); // build 29: autorun only, Soviet land units sleep until war with Japan

	void AI_upgrade();

	void AI_promote();

	int AI_groupFirstVal();
	int AI_groupSecondVal();

	int AI_attackOdds(const CvPlot* pPlot, bool bPotentialEnemy) const;

	bool AI_bestCityBuild(CvCity* pCity, CvPlot** ppBestPlot = NULL, BuildTypes* peBestBuild = NULL, CvPlot* pIgnorePlot = NULL, CvUnit* pUnit = NULL);

	bool AI_isCityAIType() const;

	int AI_getBirthmark() const;
	void AI_setBirthmark(int iNewValue);

	UnitAITypes AI_getUnitAIType() const;
	void AI_setUnitAIType(UnitAITypes eNewValue);

	int AI_sacrificeValue(const CvPlot* pPlot) const;

	void read(FDataStreamBase* pStream);
	void write(FDataStreamBase* pStream);

	bool AI_ww2NoTargetThisTurn() const; // build 27d
	int AI_ww2TraceStep() const; // build 29: loop trace
	void AI_ww2StopLoop(const char* szWhy); // build 29b

protected:

	int m_iBirthmark;

	UnitAITypes m_eUnitAIType;

	int m_iAutomatedAbortTurn;

	int m_iWW2GatherTurn; // WWII in the Pacific+ (build 18): turn a loaded transport began waiting in port, -1 if none
	int m_iWW2IdlePlot; // WWII in the Pacific+ (build 19): plot index of the own city a city-attack stack is idling in, -1 if none
	int m_iWW2IdleSince; // WWII in the Pacific+ (build 19): turn that stack began idling there
	int m_iWW2StuckPlot; // build 28: sea plot where a loaded transport began waiting (not saved)
	int m_iWW2StuckSince; // build 28: turn it began waiting there
	int m_iWW2StuckHome; // build 28: plot of the port it was sent to, to unload there (not saved)
	int m_iWW2BeachheadPlot; // build 30: plot of the beachhead port a loaded shuttle sails for, -1 if none (not saved)
	int m_iWW2BeachheadWait; // build 30: turn a beachhead ship began waiting loaded in port, -1 if none (not saved)
	// WWII in the Pacific+ (build 27d): not saved. Turn this AI transport found no landing target, -1 if none;
	// turn and count of this unit's AI updates as group head (hard guard against endless AI loops)
	int m_iWW2NoTargetTurn;
	int m_iWW2UpdateTurn;
	int m_iWW2PlanActTurn; // build 35: turn this unit last acted for the strike plan (not saved)
	int m_iWW2UpdateCount;
	int m_iWW2SameCount; // build 29b: no-progress stop
	int m_iWW2RaidTurn; // build 29: turn this submarine last looked for a midget raid target (not saved)
	int m_iWW2CarrierTryTurn; // build 30: turn and count of this carrier plane's tries to reach a carrier (not saved)
	int m_iWW2CarrierTries;
	int m_iWW2BurmaFlightTurn;	// build 36: last turn it was ordered to a base near Myitkyina (not saved)
	int m_iWW2KMTFlightTurn;	// build 36: last turn it was ordered to Nationalist China's capital (not saved)
	int m_iWW2StackHelpTurn;	// build 37: last turn this stack looked for a medic, Garrison or anti-tank troops in its city (not saved)
	int m_aiWW2LastState[6];

	void AI_animalMove();
	void AI_settleMove();
	void AI_workerMove();
	void AI_barbAttackMove();
	void AI_attackMove();
	void AI_attackCityMove();
	void AI_ww2FinishIdleStackLog();	// WW2 build 19
	void AI_attackCityLemmingMove();
	void AI_collateralMove();
	void AI_pillageMove();
	void AI_reserveMove();
	void AI_counterMove();
	void AI_paratrooperMove();
	void AI_cityDefenseMove();
	void AI_cityDefenseExtraMove();
	void AI_exploreMove();
	void AI_missionaryMove();
	void AI_prophetMove();
	void AI_artistMove();
	void AI_scientistMove();
	void AI_generalMove();
	void AI_merchantMove();
	void AI_engineerMove();
	void AI_spyMove();
	void AI_ICBMMove();
	void AI_workerSeaMove();
	void AI_barbAttackSeaMove();
	void AI_pirateSeaMove();
	void AI_attackSeaMove();
	void AI_reserveSeaMove();
	void AI_escortSeaMove();
	void AI_exploreSeaMove();
	void AI_assaultSeaMove();
	void AI_settlerSeaMove();
	void AI_missionarySeaMove();
	void AI_spySeaMove();
	void AI_carrierSeaMove();
	void AI_missileCarrierSeaMove();
	void AI_attackAirMove();
	void AI_defenseAirMove();
	void AI_carrierAirMove();
	void AI_missileAirMove();

	void AI_networkAutomated();
	void AI_cityAutomated();

	int AI_promotionValue(PromotionTypes ePromotion);

	bool AI_shadow(UnitAITypes eUnitAI, int iMax = -1, int iMaxRatio = -1, bool bWithCargoOnly = true);
	bool AI_group(UnitAITypes eUnitAI, int iMaxGroup = -1, int iMaxOwnUnitAI = -1, int iMinUnitAI = -1, bool bIgnoreFaster = false, bool bIgnoreOwnUnitType = false, bool bStackOfDoom = false, int iMaxPath = MAX_INT, bool bAllowRegrouping = false);
	bool AI_load(UnitAITypes eUnitAI, MissionAITypes eMissionAI, UnitAITypes eTransportedUnitAI = NO_UNITAI, int iMinCargo = -1, int iMinCargoSpace = -1, int iMaxCargoSpace = -1, int iMaxCargoOurUnitAI = -1, int iFlags = 0, int iMaxPath = MAX_INT);
	bool AI_guardCityBestDefender();
	bool AI_guardCityMinDefender(bool bSearch = true);
	bool AI_guardCity(bool bLeave = false, bool bSearch = false, int iMaxPath = MAX_INT);
	bool AI_guardCityAirlift();
	bool AI_guardBonus(int iMinValue = 0);
	int AI_getPlotDefendersNeeded(CvPlot* pPlot, int iExtra);
	bool AI_guardFort(bool bSearch = true);
	bool AI_guardCitySite();
	bool AI_guardSpy(int iRandomPercent);
	bool AI_destroySpy();
	bool AI_sabotageSpy();
	bool AI_pickupTargetSpy();
	bool AI_chokeDefend();
	bool AI_heal(int iDamagePercent = 0, int iMaxPath = MAX_INT);
	bool AI_ww2ShipToPort(int iDamagePercent, int iMaxPath);	// WW2 build 30
	bool AI_afterAttack();
	bool AI_ww2Airlift(); // WWII in the Pacific+ (build 12)
	bool AI_ww2CarryGarrison(); // build 36: helicopters and Armored Trucks take a spare Garrison to a city that needs one
	void AI_ww2HelicopterMove(); // build 32: AI helicopters carry Garrisons and nurse the wounded, never attack
	void AI_ww2MacArthurMove(); // build 30: AI MacArthur stays parked in a city of his team
	bool AI_ww2LayMines(); // WWII in the Pacific+ (build 14)
	bool AI_ww2NavalLayMines(); // build 30
	bool AI_ww2SpyHome(); // build 32: CvWW2Spies.cpp, the computer's spies
	bool AI_ww2SpyGuard(bool bMain);
	bool AI_ww2SpyFly();
	CvPlot* AI_ww2SpyLanding(const CvUnit* pSpy, CvPlot*& pWater);
	bool AI_ww2SpyFerry();
	void AI_ww2RaiderMove(); // build 30: Hilfskreuzers and every Submarine I and II raid alone (WW2_Raiders.log)
	bool AI_ww2RaiderAttack();
	bool AI_ww2RaiderEvade();
	bool AI_ww2RaiderPillage();
	bool AI_ww2RaiderPatrol();
	void AI_ww2RaiderLog(const char* szWhat, const CvPlot* pPlot) const;
	bool AI_ww2OpeningAssault(); // WWII in the Pacific+ (build 25): AI Japan attacks Manila and Batavia
	bool AI_ww2MidgetAttack(); // WWII in the Pacific+ (build 26 patch): an AI Ko-hyoteki attacks a ship next to it or waits
	bool AI_ww2MidgetCarrierRaid(); // WWII in the Pacific+ (build 29): an AI submarine with a Ko-hyoteki aboard raids within 4 tiles
	bool AI_ww2CounterBattery(); // WWII in the Pacific+ (build 28): AI guns in this group fire on enemy guns next to them
	bool AI_ww2NukeForwardBase(bool bHomeOnly); // WWII in the Pacific+ (build 29): an AI America atomic bomb with no target picks a forward base
	bool AI_ww2NukeBigStack(); // build 32: an AI atomic bomb goes for a stack of WW2_AI_NUKE_STACK_UNITS or more
	int AI_ww2NukeHomeIslands(); // build 30: 1 dropped on the home islands, 2 holds for them, 0 stock rules
	bool AI_ww2OpeningDraftee(); // WWII in the Pacific+ (build 25): AI Japan's opening draftees
	bool AI_ww2StormActive() const; // WWII in the Pacific+ (build 32): the AI USSR at war with Japan attacks without stopping
	bool AI_ww2StormMove();
	CvCity* AI_ww2NearbyTarget(); // WWII in the Pacific+ (build 25): a far-off stack's nearby target
	bool AI_ww2VeteranHome(); // WWII in the Pacific+ (build 25): AI Japan's veterans go home to upgrade
	bool AI_ww2SweepMines(); // WWII in the Pacific+ (build 14)
	bool AI_ww2LeaveOrSweepMinefield(); // build 34
	bool AI_ww2DetachSweeper(); // build 34
	bool AI_goldenAge();
	bool AI_spreadReligion();
	bool AI_spreadCorporation();
	bool AI_spreadReligionAirlift();
	bool AI_spreadCorporationAirlift();
	bool AI_discover(bool bThisTurnOnly = false, bool bFirstResearchOnly = false);
	bool AI_lead(std::vector<UnitAITypes>& aeAIUnitTypes);
	bool AI_join(int iMaxCount = MAX_INT);
	bool AI_ww2PowBarracks(); // WWII in the Pacific+ (Tigranes, build 29)
	bool AI_ww2GrabEmptyCity(); // WWII in the Pacific+ (Tigranes, build 29)
	bool AI_construct(int iMaxCount = MAX_INT, int iMaxSingleBuildingCount = MAX_INT, int iThreshold = 15);
	bool AI_switchHurry();
	bool AI_hurry();
	bool AI_greatWork();
	bool AI_offensiveAirlift();
	bool AI_paradrop(int iRange);
	bool AI_protect(int iOddsThreshold);
	bool AI_patrol();
	bool AI_defend();
	bool AI_safety();
	bool AI_hide();
	bool AI_goody(int iRange);
	bool AI_explore();
	bool AI_exploreRange(int iRange);
	bool AI_targetCity(int iFlags = 0);
	bool AI_targetBarbCity();
	bool AI_bombardCity();
	bool AI_cityAttack(int iRange, int iOddsThreshold, bool bFollow = false);
	bool AI_anyAttack(int iRange, int iOddsThreshold, int iMinStack = 0, bool bFollow = false);
/************************************************************************************************/
/* DCM									   START				04/19/09            Johny Smith */
/************************************************************************************************/
// Dale - RB: Field Bombard START
	bool AI_RbombardPlot(int iRange, int iBonusValueThreshold); // RevolutionDCM
	bool AI_RbombardUnit(int iRange, int iHighestOddsThreshold, int iMinStack, int iSeigeDiff, int iPowerThreshold);
	bool AI_RbombardCity(CvCity* pCity);
	bool CvUnitAI::AI_RbombardNaval();
// Dale - RB: Field Bombard END
	bool AI_factoryAirbomb();
	bool AI_ww2BioAttack();	// WW2 build 30: Biological Attack (PX Sakusen)
	bool AI_ww2DoolittleBomberMove();	// WW2 build 30: the Doolittle raid
	bool AI_ww2DoolittleCarrierMove();
	bool AI_ww2CaveFire();	// WW2 build 30: Cave Fire (Fukkaku Garrison in a Tunnel Complex city)
	bool AI_buildingAirbomb();
	bool AI_productionAirbomb();
	bool AI_portAirbomb(int iRange);
	bool AI_ww2CapitalShipStrike();	// WWII in the Pacific+ (build 31)
	bool AI_ww2StrikePlanMove();
	bool AI_ww2PillageSupplyRoad(CvCity* pTarget);	// build 36
	bool AI_ww2OpeningStrikeMove();	// WWII in the Pacific+ (build 35): AI Japan's Pearl Harbor and Force Z raids on the first turn	// WWII in the Pacific+ (build 35): its part in the owner's strike plan
	bool AI_ww2ScoutPorts();	// WWII in the Pacific+ (build 31)
	bool AI_hangarAirbomb(int iRange, int iMinPlanes = 0);
	int AI_ww2RaidSurvivalPercent(const CvPlot* pPlot) const;	// WWII in the Pacific+
	bool AI_ww2AirRaidLikely() const;	// WWII in the Pacific+ (build 11)
// Dale - FE: Fighters START
	bool AI_fighterEngage();
// Dale - FE: Fighters END
/************************************************************************************************/
/* DCM                                     END                                                  */
/************************************************************************************************/
	bool AI_rangeAttack(int iRange);
	bool AI_leaveAttack(int iRange, int iThreshold, int iStrengthThreshold);
	bool AI_blockade();
	bool AI_breakWW2Blockade(int iMaxPath, int iOddsThreshold); // WWII in the Pacific+ (Tigranes, build 13): supply rule
	bool AI_pirateBlockade();
	bool AI_seaBombardRange(int iMaxRange);
	bool AI_pillage(int iBonusValueThreshold = 0);
	bool AI_pillageRange(int iRange, int iBonusValueThreshold = 0);
	bool AI_found();
	bool AI_foundRange(int iRange, bool bFollow = false);
	bool AI_assaultSeaTransport(bool bBarbarian = false);
	bool AI_settlerSeaTransport();
	bool AI_settlerSeaFerry();
	bool AI_specialSeaTransportMissionary();
	bool AI_specialSeaTransportSpy();
	bool AI_carrierSeaTransport();
	bool AI_connectPlot(CvPlot* pPlot, int iRange = 0, bool bWW2TestOnly = false);
	bool AI_canWW2Build(const CvPlot* pPlot, BuildTypes eBuild) const; // build 32
	bool AI_canWW2SpendLife() const; // build 32
	bool AI_hasWW2RouteWork(const CvPlot* pFromPlot, const CvPlot* pToPlot, int iFlags, int* piJungleFlags = NULL, bool bUpgrade = false) const; // build 32
	bool AI_ww2BuildRadar(bool bJungle); // builds 32 and 33
	bool AI_ww2CleanCity(); // build 32
	bool AI_ww2LeaveFallout(); // build 32
	bool AI_ww2FortFighters(); // build 33
	bool AI_ww2MidwayBuffalos(); // build 35
	bool AI_ww2BurmaAirMove(); // build 36: Allied bombers and fighters for Myitkyina
	bool AI_ww2KMTCapitalFighters(); // build 36: Allied fighters guard Nationalist China's capital
	bool AI_ww2PatrolFallingCity(); // build 37: a fighter in a city that may fall goes on air patrol, so it can escape
	int AI_ww2GunEscort(); // build 37: guns leave a city only with troops; 0 not concerned, 1 done, 2 group changed
	void AI_ww2StackHelpers(); // build 37: a big stack in a city takes a medic, now and then a Garrison or anti-tank troops
	bool AI_ww2HoldIndochina(); // build 32: AI Japan's garrisons stay in Vichy France's cities
	bool AI_improveCity(CvCity* pCity);
	bool AI_improveLocalPlot(int iRange, CvCity* pIgnoreCity);
	bool AI_nextCityToImprove(CvCity* pCity);
	bool AI_nextCityToImproveAirlift();
	bool AI_irrigateTerritory();
	bool AI_fortTerritory(bool bCanal, bool bAirbase);
	bool AI_improveBonus(int iMinValue = 0, CvPlot** ppBestPlot = NULL, BuildTypes* peBestBuild = NULL, int* piBestValue = NULL);
	bool AI_improvePlot(CvPlot* pPlot, BuildTypes eBuild);
	BuildTypes AI_betterPlotBuild(CvPlot* pPlot, BuildTypes eBuild);
	bool AI_connectBonus(bool bTestTrade = true);
	bool AI_connectCity();
	bool AI_routeCity();
	bool AI_routeTerritory(bool bImprovementOnly = false);
	bool AI_travelToUpgradeCity();
	bool AI_retreatToCity(bool bPrimary = false, bool bAirlift = false, int iMaxPath = MAX_INT);
	bool AI_pickup(UnitAITypes eUnitAI);
	bool AI_airOffensiveCity();
	bool AI_airDefensiveCity();
	bool AI_airCarrier();
	bool AI_missileLoad(UnitAITypes eTargetUnitAI, int iMaxOwnUnitAI = -1, bool bStealthOnly = false);
	bool AI_airStrike();
	bool AI_airBombPlots();
	bool AI_airBombDefenses();	
	bool AI_exploreAir();
	bool AI_nuke();
	bool AI_nukeRange(int iRange);
	bool AI_trade(int iValueThreshold);
	bool AI_infiltrate();
	bool AI_reconSpy(int iRange);
	bool AI_bonusOffenseSpy(int iMaxPath);
	bool AI_cityOffenseSpy(int iRange);
	bool AI_espionageSpy();
	bool AI_moveToStagingCity();
	bool AI_seaRetreatFromCityDanger();
	bool AI_isWW2BoldFleet() const;
	bool AI_ww2FleetSortie();
	bool AI_ww2HuntBigShips(); // build 31
	bool AI_ww2FleetWithdraw(); // build 31
	void AI_ww2AssaultCandidates(bool bBarbarian, std::vector<CvPlot*>& apCandidates, std::vector<int>& aiWeights);	// WW2 build 17
	void AI_ww2JoinInvasionEscorts(std::vector<int>& aiJoined);	// WW2 build 17
	void AI_ww2ReleaseInvasionEscorts(const std::vector<int>& aiJoined);	// WW2 build 17
	bool AI_ww2CaptureClaim(int iMaxTurns);	// WW2 build 17
	bool AI_ww2FortTarget();	// WW2 build 27: an enemy Fort within 3 tiles as a target
	bool AI_ww2InvasionPlan(CvCity*& pTarget, CvCity*& pStaging);	// WW2 build 18
	int AI_ww2PortCargo() const;	// WW2 build 18
	void AI_ww2PortCargoMix(int& iMarines, int& iTanks, int& iArtillery, int& iPower) const;	// WW2 build 21
	bool AI_ww2BoardWaitingTransport();	// WW2 build 20
	bool AI_ww2BuildAcademy();	// WW2 build 20
	void AI_ww2JoinInvasionTransports(std::vector<int>& aiJoined);	// WW2 build 18
	bool AI_ww2MoveToStaging(CvCity* pTarget, CvCity* pStaging, bool bAtSea);	// WW2 build 18
	void AI_ww2LogDecision(const char* szWhat, const CvCity* pCity, int iA, int iB, int iC) const;	// WW2 build 21
	bool AI_ww2EscortToStaging();	// WW2 build 21
	int AI_ww2TaskForceUpdate();	// WW2 build 24: 0 not handled, 1 handled (go on), 2 handled (stop this group's loop)
	int AI_ww2YamatoHold();			// WW2 build 27b: AI Japan's Yamato sails only with her escorts, to the Saigon rally (same return values)
	int AI_ww2CapitalEscort(bool bAfterAttack);	// WW2 build 36: AI battleships and carriers seldom end a turn alone at sea (same return values)
	bool AI_ww2CapitalAttack(int iMaxSteps, int iMinOdds, bool bMustReturn);	// WW2 build 36
	int AI_ww2TaskForceShipMove(CvWW2TaskForce& kTF);	// WW2 build 24
	bool AI_ww2TaskForceLand(CvWW2TaskForce& kTF);	// WW2 build 24
	bool AI_ww2TaskForceAirMove(CvWW2TaskForce& kTF);	// WW2 build 24
	bool AI_ww2FerryToTaskForce();	// WW2 build 24
	bool AI_ww2USShuttleMove();	// WW2 build 27d: AI US shuttle transports, mainland <-> Pearl Harbor
	bool AI_ww2USFrontToHub();	// WW2 build 27d: an AI US front Liberty ship in a mainland port sails to Pearl Harbor
	bool AI_ww2USForwardShuttleMove();	// WW2 build 28: AI US forward shuttle, Pearl Harbor <-> the front staging port
	bool AI_ww2StuckTransportHome();
	bool AI_ww2MacArthurShipHome();	// WW2 build 36: a ship with MacArthur aboard and no task force around it goes to port
	bool AI_ww2FerryMove();	// WW2 build 34: ferries, Australia - New Guinea (Commonwealth) and Pearl Harbor - Saipan (US)
	bool AI_ww2BeachheadMove();	// WW2 build 30: beachhead ships carry surplus troops from crowded ports to a land front	// WW2 build 28: a loaded AI transport idle at sea for 5 turns goes home and unloads
	bool AI_ww2TaskForceTroopMove();	// WW2 build 24
	bool AI_ww2RallyToAirlift();	// WW2 build 31
	bool AI_ww2StayInGarrison(int iUnits);	// WW2 build 36: one of the first iUnits land units of its nation here: stays
	bool AI_ww2KMTCapitalDefense();	// WW2 build 36: Nationalist China's troops hold and fill her capital
	bool AI_ww2FortressStay();	// WW2 build 36: SYDNEY's garrison stays
	bool AI_ww2LandCampaignMove();	// WW2 build 31: the Commonwealth's land armies in Burma and New Guinea, and the Weipa ferry
	bool AI_ww2ScoutBurmaTown();	// WW2 build 36: a plane looks at Myitkyina before the armies march
	bool AI_ww2BurmaRosterStay();	// WW2 build 31: Nationalist China's named Burma divisions keep together
	bool AI_ww2StilwellMove();	// WW2 build 31: General Stilwell stays with them
	bool AI_ww2IsStilwell() const;
	bool AI_airRetreatFromCityDanger();
	bool AI_airAttackDamagedSkip();
	bool AI_ww2LeaveSickBase(); // build 32
	bool AI_ww2GreatSpyGoldenAge(); // build 36: a Great Spy and another Great Person start a Golden Age

	bool AI_followBombard();

	bool AI_potentialEnemy(TeamTypes eTeam, const CvPlot* pPlot = NULL);

	bool AI_defendPlot(CvPlot* pPlot);
	int AI_pillageValue(CvPlot* pPlot, int iBonusValueThreshold = 0);
	int AI_nukeValue(CvCity* pCity);
	bool AI_canPillage(CvPlot& kPlot) const;

	int AI_searchRange(int iRange);
	bool AI_plotValid(CvPlot* pPlot);

	int AI_finalOddsThreshold(CvPlot* pPlot, int iOddsThreshold);

	int AI_stackOfDoomExtra();

	bool AI_stackAttackCity(int iRange, int iPowerThreshold, bool bFollow = true);
	bool AI_moveIntoCity(int iRange);

	bool AI_groupMergeRange(UnitAITypes eUnitAI, int iRange, bool bBiggerOnly = true, bool bAllowRegrouping = false, bool bIgnoreFaster = false);
	
	bool AI_artistCultureVictoryMove();

	bool AI_poach();
	bool AI_choke(int iRange = 1);
	
	bool AI_solveBlockageProblem(CvPlot* pDestPlot, bool bDeclareWar);
	
	int AI_calculatePlotWorkersNeeded(CvPlot* pPlot, BuildTypes eBuild);

	int AI_getEspionageTargetValue(CvPlot* pPlot, int iMaxPath);

	bool AI_canGroupWithAIType(UnitAITypes eUnitAI) const;
	bool AI_allowGroup(const CvUnit* pUnit, UnitAITypes eUnitAI) const;

	// added so under cheat mode we can call protected functions for testing
	friend class CvGameTextMgr;

};

#endif
