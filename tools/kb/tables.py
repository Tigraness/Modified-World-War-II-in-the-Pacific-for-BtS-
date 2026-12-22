import os
REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"..",".."))
import sys,re,glob; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from xmlutil import load
A=REPO+'/Assets/XML/'
T={}
for f in glob.glob(A+'Text/*.xml'):
    for e in load(f).iter('TEXT'):
        en=e.find('English')
        if en is None: continue
        s=en.text if len(en)==0 else (en.findtext('Text') or '')
        T[e.findtext('Tag')]=(s or '').split(':')[0] if False else (s or '')
def tx(k):
    if not k: return ''
    v=T.get(k)
    return v.split('[')[0].strip() if v else '~'+k.replace('TXT_KEY_','')
def g(e,k): return (e.findtext(k) or '').strip()
def lst(e,k): 
    x=e.find(k)
    return [] if x is None else [ ' '.join(t.strip() for t in c.itertext() if t.strip()) for c in x]
what=sys.argv[1]
if what=='religion':
    for r in load(A+'GameInfo/CIV4ReligionInfo.xml').iter('ReligionInfo'):
        print(g(r,'Type'),'=',tx(g(r,'Description')),'| tech',g(r,'TechPrereq'))
if what=='civ':
    for r in load(A+'Civilizations/CIV4CivilizationInfos.xml').iter('CivilizationInfo'):
        if g(r,'bPlayable')!='1' and g(r,'bAIPlayable')!='1': pass
        ub=[ ' '.join(t.strip() for t in c.itertext() if t.strip()) for c in list(r.find('Buildings') if r.find('Buildings') is not None else [])]
        uu=[ ' '.join(t.strip() for t in c.itertext() if t.strip()) for c in list(r.find('Units') if r.find('Units') is not None else [])]
        print(g(r,'Type'),'=',tx(g(r,'ShortDescription')),'/',tx(g(r,'Adjective')),'| leaders',lst(r,'Leaders'),'| UB',ub,'| UU',uu,'| freeUnits',lst(r,'FreeUnitClasses'),'| freeBld',lst(r,'FreeBuildingClasses'),'| techs',lst(r,'FreeTechs'))
if what=='units':
    cls={}
    for c in load(A+'Units/CIV4UnitClassInfos.xml').iter('UnitClassInfo'):
        cls[g(c,'Type')]=(g(c,'DefaultUnit'),g(c,'iMaxGlobalInstances'),g(c,'iMaxTeamInstances'),g(c,'iMaxPlayerInstances'))
    for u in load(A+'Units/CIV4UnitInfos.xml').iter('UnitInfo'):
        f=[]
        def add(k,lab=None,skip=('','0','NONE','-1')):
            v=g(u,k)
            if v not in skip: f.append(f"{lab or k}={v}")
        name=tx(g(u,'Description'))
        c=g(u,'Class'); dom=g(u,'Domain').replace('DOMAIN_','')
        cmb=g(u,'Combat').replace('UNITCOMBAT_','')
        st=g(u,'iCombat'); 
        line=f"{g(u,'Type')} \"{name}\" [{c.replace('UNITCLASS_','')}] {dom}/{cmb} str{st}"
        if dom=='AIR': line+=f" air{g(u,'iAirCombat')} lim{g(u,'iAirCombatLimit')} rng{g(u,'iAirRange')}"
        line+=f" mv{g(u,'iMoves')} cost{g(u,'iCost')}"
        add('PrereqTech','tech'); 
        t2=[x for x in lst(u,'TechTypes')]; 
        if t2: f.append('tech+='+','.join(t2))
        add('PrereqBuilding','bld'); add('PrereqReligion','mp'); add('PrereqCorporation','corp'); add('BonusType','bonus')
        pb=lst(u,'PrereqBonuses'); 
        if pb: f.append('orBonus='+','.join(pb))
        for k in ('iCargo','SpecialCargo','DomainCargo','iBombRate','iBombardRate','iDCMBombRange','iDCMBombAccuracy','iCombatLimit','iCollateralDamageMaxUnits','iCollateralDamage','iCollateralDamageLimit','iEvasionProbability','iInterceptionProbability','iWithdrawalProb','iFirstStrikes','iChanceFirstStrikes','iNukeRange','iDropRange','iAirUnitCap','iXPValueAttack','bOnlyDefensive','bAmphib','bNoCapture','bInvisible','Invisible','SeeInvisible','bFirstStrikeImmune','bNoDefensiveBonus','bIgnoreBuildingDefense','bCanMoveImpassable','bCanMoveAllTerrain','bMilitaryHappiness','bSuicide','bAlwaysHostile','iLeaderExperience','bMechanized','bRivalTerritory','iProductionCost','iMinAreaSize','iCityAttack','iCityDefense','iHillsAttack','iHillsDefense','bNukeImmune','bPrereqBonuses','bFound','iWorkRate','bHiddenNationality'):
            add(k)
        for k in ('bDCMAirBomb1','bDCMAirBomb2','bDCMAirBomb3','bDCMAirBomb4','bDCMAirBomb5','bDCMAirBomb6'):
            if g(u,k)=='1': f.append(k[-5:])
        for k in ('UnitClassTargets','UnitCombatTargets','UnitClassDefenders','UnitCombatDefenders','UnitClassUpgrades','FreePromotions','UnitCombatMods','UnitClassAttackMods','UnitClassDefenseMods','TerrainImpassables','FeatureImpassables','DomainMods','TerrainDefenses','FeatureDefenses','PrereqOrBuildings','PrereqBuildingClass'):
            v=lst(u,k)
            if v: f.append(k+'=['+'; '.join(x.replace('UNITCLASS_','').replace('UNITCOMBAT_','').replace('PROMOTION_','') for x in v)+']')
        mx=cls.get(c,('', '', '', ''))
        if mx[1] not in ('-1',''): f.append('maxGlobal='+mx[1])
        if mx[3] not in ('-1',''): f.append('maxPlayer='+mx[3])
        if mx[2] not in ('-1',''): f.append('maxTeam='+mx[2])
        print(line,' '.join(f))
if what=='bld':
    bc={}
    for c in load(A+'Buildings/CIV4BuildingClassInfos.xml').iter('BuildingClassInfo'):
        bc[g(c,'Type')]=(g(c,'iMaxGlobalInstances'),g(c,'iMaxTeamInstances'),g(c,'iMaxPlayerInstances'),g(c,'DefaultBuilding'))
    for b in load(A+'Buildings/CIV4BuildingInfos.xml').iter('BuildingInfo'):
        f=[]
        def add(k,skip=('','0','NONE','-1')):
            v=g(b,k)
            if v not in skip: f.append(f"{k}={v}")
        c=g(b,'BuildingClass'); mx=bc.get(c,('','','',''))
        kind='WW' if mx[0] not in('-1','') else 'NW' if mx[2] not in ('-1','') else 'TW' if mx[1] not in('-1','') else ''
        for k in ('iCost','PrereqTech','iCitySizePrereq','PrereqReligion','PrereqBonus','Bonus','PowerBonus','iDCMAirbombMission','bWater','bRiver','bPower','bProvidesPower','bDirtyPower','bCapital','iHappiness','iHealth','iDefense','iBombardDefense','iAirlift','iAirModifier','iNukeModifier','iMilitaryProductionModifier','iSpaceProductionModifier','iGlobalSpaceProductionModifier','iFreeExperience','iGlobalFreeExperience','iFoodKept','iGreatPeopleRateChange','iEspionageDefense','iAllCityDefense','iWorkerSpeedModifier','iMaintenanceModifier','iConscriptionChange','iAreaHappiness','iGlobalHappiness','iAreaHealth','iGlobalHealth','iTradeRoutes','iCitiesPrereq','iAirUnitCapacity','iHealRateChange','bAreaCleanPower','bGovernmentCenter','iHurryAngerModifier','iAnarchyModifier','iWarWearinessModifier','iGlobalWarWearinessModifier','iFreeSpecialist','iAreaFreeSpecialist','iGlobalFreeSpecialist','iNoBonus','FreeBonus','iNumFreeBonuses','NoBonus','FreePromotion','iDomesticGreatGeneralRateModifier','iGlobalPopulationChange','iFreeTechs','bNeverCapture','bNukeImmune','bAllowsNukes','bCenterInCity','iStateReligionHappiness','iMinAreaSize','iConquestProb','VictoryPrereq','SpecialBuildingType','ObsoleteTech','iProductionTraded'):
            add(k)
        for k in ('PrereqBonuses','PrereqBuildingClasses','BuildingClassNeededs','YieldModifiers','CommerceModifiers','SeaPlotYieldChanges','YieldChanges','CommerceChanges','BonusYieldModifiers','UnitCombatFreeExperiences','DomainFreeExperiences','DomainProductionModifiers','BonusHealthChanges','BonusHappinessChanges','UnitCombatProdModifiers','PowerYieldModifiers','TechTypes','ProductionTraits','SpecialistCounts','FreeSpecialistCounts','PrereqAndTechs'):
            v=[x for x in lst(b,k) if x and not x.endswith(' 0') and x!='0']
            if v and any(ch!='0' and ch!=' ' for ch in ''.join(v)): f.append(k+'=['+'; '.join(v)+']')
        print(f"{g(b,'Type')} \"{tx(g(b,'Description'))}\" [{c.replace('BUILDINGCLASS_','')}] {kind}",' '.join(f))
def generic(path,tag,keys,lists,namekey='Description'):
    for b in load(A+path).iter(tag):
        f=[]
        for k in keys:
            v=g(b,k)
            if v not in ('','0','NONE','-1'): f.append(f"{k}={v}")
        for k in lists:
            v=[x for x in lst(b,k) if x and x!='0' and not x.endswith(' 0') and x.strip('0 ;')]
            if v: f.append(k+'=['+'; '.join(v)+']')
        print(f"{g(b,'Type')} \"{tx(g(b,namekey))}\"",' '.join(f))
if what=='tech':
    generic('Technologies/CIV4TechInfos.xml','TechInfo',['Era','iCost','iGridX','iGridY','bDisable','FirstFreeUnitClass','iFeatureProductionModifier','iWorkerSpeedModifier','bBridgeBuilding','bWaterWork','bExtraWaterSeeFrom','bMapCentering','bMapVisible','bMapTrading','bTechTrading','bGoldTrading','bOpenBordersTrading','bDefensivePactTrading','bPermanentAllianceTrading','bVassalTrading','bIgnoreIrrigation','iTradeRoutes','iHealth','iHappiness','iFirstFreeTechs','iAsset','iPower','bRepeat','bTrade'],['OrPreReqs','AndPreReqs','DomainExtraMoves','Flavors'])
if what=='civic':
    generic('GameInfo/CIV4CivicInfos.xml','CivicInfo',['CivicOptionType','TechPrereq','iAnarchyLength','Upkeep','iAIWeight','iGreatPeopleRateModifier','iGreatGeneralRateModifier','iDomesticGreatGeneralRateModifier','iStateReligionGreatPeopleRateModifier','iDistanceMaintenanceModifier','iNumCitiesMaintenanceModifier','iCorporationMaintenanceModifier','iExtraHealth','iFreeExperience','iWorkerSpeedModifier','iImprovementUpgradeRateModifier','iMilitaryProductionModifier','iBaseFreeUnits','iBaseFreeMilitaryUnits','iFreeUnitsPopulationPercent','iFreeMilitaryUnitsPopulationPercent','iGoldPerUnit','iGoldPerMilitaryUnit','iHappyPerMilitaryUnit','bMilitaryFoodProduction','iMaxConscript','bNoUnhealthyPopulation','bBuildingOnlyHealthy','iLargestCityHappiness','iWarWearinessModifier','iFreeSpecialist','iTradeRoutes','bNoForeignTrade','bNoCorporations','bNoForeignCorporations','iCivicPercentAnger','bStateReligion','iStateReligionHappiness','iNonStateReligionHappiness','iStateReligionUnitProductionModifier','iStateReligionBuildingProductionModifier','iStateReligionFreeExperience','iExpInBorderModifier','iHurryAngerModifier','iUnitUpkeepModifier' if False else 'iCityDefenseModifier'],['YieldModifiers','CapitalYieldModifiers','TradeYieldModifiers','CommerceModifiers','CapitalCommerceModifiers','SpecialistExtraCommerces','Hurrys','SpecialBuildingNotRequireds','SpecialistValids','BuildingHappinessChanges','BuildingHealthChanges','FeatureHappinessChanges','ImprovementYieldChanges'])
if what=='promo':
    generic('Units/CIV4PromotionInfos.xml','PromotionInfo',['PromotionPrereq','PromotionPrereqOr1','PromotionPrereqOr2','TechPrereq','StateReligionPrereq','bLeader','bBlitz','bAmphib','bRiver','bEnemyRoute','bAlwaysHeal','bHillsDoubleMove','bImmuneToFirstStrikes','iVisibilityChange','iMovesChange','iMoveDiscountChange','iAirRangeChange','iInterceptChange','iEvasionChange','iWithdrawalChange','iCargoChange','iCollateralDamageChange','iBombardRateChange','iFirstStrikesChange','iChanceFirstStrikesChange','iEnemyHealChange','iNeutralHealChange','iFriendlyHealChange','iSameTileHealChange','iAdjacentTileHealChange','iCombatPercent','iCityAttack','iCityDefense','iHillsAttack','iHillsDefense','iKamikazePercent','iRevoltProtection','iCollateralDamageProtection','iPillageChange','iUpgradeDiscount','iExperiencePercent'],['TerrainAttacks','TerrainDefenses','FeatureAttacks','FeatureDefenses','UnitCombatMods','DomainMods','UnitCombats','TerrainDoubleMoves','FeatureDoubleMoves'])
if what=='bonus':
    generic('Terrain/CIV4BonusInfos.xml','BonusInfo',['BonusClassType','TechReveal','TechCityTrade','TechObsolete','iHealth','iHappiness','iAIObjective','iPlacementOrder','iConstAppearance'],['YieldChanges'])
if what=='corp':
    generic('GameInfo/CIV4CorporationInfo.xml','CorporationInfo',['TechPrereq','iSpreadCost','iMaintenance','BonusProduced','FreeUnitClass','iSpreadFactor'],['PrereqBonuses','HeadquarterCommerces','CommercesProduced','YieldsProduced'])
if what=='proj':
    generic('GameInfo/CIV4ProjectInfo.xml','ProjectInfo',['TechPrereq','iCost','iMaxGlobalInstances','iMaxTeamInstances','bSpaceship','bAllowsNukes','AnyonePrereqProject','iNukeInterception','iTechShare','EveryoneSpecialUnit','EveryoneSpecialBuilding','VictoryPrereq','CreateSound'],['PrereqProjects','BonusProductionModifiers'])
if what=='trait':
    generic('Civilizations/CIV4TraitInfos.xml','TraitInfo',['iHealth','iHappiness','iMaxAnarchy','iUpkeepModifier','iLevelExperienceModifier','iGreatPeopleRateModifier','iGreatGeneralRateModifier','iDomesticGreatGeneralRateModifier','iMaxGlobalBuildingProductionModifier','iMaxTeamBuildingProductionModifier','iMaxPlayerBuildingProductionModifier'],['ExtraYieldThresholds','TradeYieldModifiers','CommerceChanges','CommerceModifiers','FreePromotions','FreePromotionUnitCombats'])
if what=='speed':
    generic('GameInfo/CIV4GameSpeedInfo.xml','GameSpeedInfo',['iGrowthPercent','iTrainPercent','iConstructPercent','iCreatePercent','iResearchPercent','iBuildPercent','iImprovementPercent','iGreatPeoplePercent','iAnarchyPercent','iBarbPercent','iFeatureProductionPercent','iUnitDiscoverPercent','iUnitHurryPercent','iUnitTradePercent','iUnitGreatWorkPercent','iGoldenAgePercent','iHurryPercent','iHurryConscriptAngerPercent','iInflationOffset','iInflationPercent','iVictoryDelayPercent'],['GameTurnInfos'])
