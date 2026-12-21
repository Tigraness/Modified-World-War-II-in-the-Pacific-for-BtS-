#pragma once
// CvWW2Plague.h
// WWII in the Pacific+ (Tigranes, build 30): Plague, the bioweapon world project. See CvWW2Plague.cpp.

#ifndef CVWW2PLAGUE_H
#define CVWW2PLAGUE_H

class CvCity;
class CvUnit;

// CvPlayer::getWW2PxState: where a nation's PX Sakusen stands (saved)
enum WW2PxStates
{
	WW2PX_NONE = 0,		// not built
	WW2PX_WAITING = 1,	// built by a human: the Yozakura has not struck the continental US yet
	WW2PX_ARMED = 2,	// Biological Attack open to every Biohazard plane of the nation
	WW2PX_FAILED = 3	// the Yozakura was lost first: never armed
};

ProjectTypes getWW2PlagueProject();					// PROJECT_PLAGUE (NO_PROJECT if the XML has none)
BuildingTypes getWW2PlagueBuilding();				// BUILDING_PLAGUE, the hidden marker of an infected city
ReligionTypes getWW2PlagueManpower();				// Chinese Manpower, which a city needs to build the project
bool isWW2PlagueCity(const CvCity* pCity);			// the city has the plague now
bool hasWW2PlagueManpowerCity(const CvCity* pCity);	// the city has Chinese Manpower
bool hasWW2PlagueLab(const CvCity* pCity);			// the city has a Laboratory
bool canWW2PlagueProjectCity(const CvCity* pCity);	// both: the city may build PX Sakusen
TechTypes getWW2PlagueSecondTech();					// Divine Wind (Steam Catapults is the XML TechPrereq)
bool isWW2PxSakusenClosed();						// August Storm has come: nobody starts PX Sakusen
bool isWW2PlagueNation(PlayerTypes ePlayer);		// only Japan builds PX Sakusen
bool hasWW2PlagueWeapon(TeamTypes eTeam);			// PX Sakusen is armed for the team
PromotionTypes getWW2BiohazardPromotion();
bool isWW2PxYozakura(const CvUnit* pUnit);			// the human's Yozakura before its first strike
bool isWW2PxMainlandCity(const CvCity* pCity, bool bCoastal);	// continental US (bCoastal: West Coast)
void doWW2BioAttackEffect(CvUnit* pPlane, CvCity* pCity);	// a Biological Attack that got through
bool isWW2PxSubmarine(const CvUnit* pUnit);			// the I-400 the Yozakura must launch from
bool isWW2PxLaunchReady(const CvUnit* pUnit);		// the Yozakura is aboard that I-400
void noteWW2PlagueUnitConverted(const CvUnit* pOld, const CvUnit* pNew);	// upgrades keep the IDs
bool isWW2PlagueVulnerable(PlayerTypes ePlayer);	// no outbreak running, no immunity, no cure
PlayerTypes getWW2PlagueMainEnemy(PlayerTypes ePlayer);	// the most dangerous nation at war with ePlayer

bool startWW2PlagueOutbreak(CvCity* pCity, PlayerTypes eAttacker);
bool startWW2LocalPlagueOutbreak(CvCity* pCity);	// build 30: Doolittle reprisal, one city, no spreading
void doWW2PlagueProjectBuilt(CvCity* pCity);
void doWW2PlagueCityAcquired(CvCity* pCity);
void doWW2PlagueTurn(PlayerTypes ePlayer);
int getWW2PlagueTargetValue(const CvUnit* pPlane, const CvCity* pCity);	// AI Biological Attack target value

#endif
