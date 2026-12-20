#pragma once
// CvWW2Plague.h
// WWII in the Pacific+ (Tigranes, build 30): Plague, the bioweapon world project. See CvWW2Plague.cpp.

#ifndef CVWW2PLAGUE_H
#define CVWW2PLAGUE_H

class CvCity;
class CvUnit;

ProjectTypes getWW2PlagueProject();					// PROJECT_PLAGUE (NO_PROJECT if the XML has none)
BuildingTypes getWW2PlagueBuilding();				// BUILDING_PLAGUE, the hidden marker of an infected city
ReligionTypes getWW2PlagueManpower();				// Chinese Manpower, which a city needs to build the project
bool isWW2PlagueCity(const CvCity* pCity);			// the city has the plague now
bool canWW2PlagueProjectCity(const CvCity* pCity);	// the city has Chinese Manpower
bool isWW2PlagueNation(PlayerTypes ePlayer);		// only Japan builds PX Sakusen
void giveWW2PxSakusenSubmarine(CvCity* pBuiltIn);	// the damaged I-400 with a Biohazard dive bomber
bool hasWW2PlagueWeapon(TeamTypes eTeam);			// the team has built the project
bool isWW2PlagueVulnerable(PlayerTypes ePlayer);	// no outbreak running, no immunity, no cure
PlayerTypes getWW2PlagueMainEnemy(PlayerTypes ePlayer);	// the most dangerous nation at war with ePlayer

bool startWW2PlagueOutbreak(CvCity* pCity, PlayerTypes eAttacker);
void doWW2PlagueBiohazardRaid(CvUnit* pPlane, CvCity* pCity);
void doWW2PlagueProjectBuilt(CvCity* pCity);
void doWW2PlagueCityAcquired(CvCity* pCity);
void doWW2PlagueTurn(PlayerTypes ePlayer);
int getWW2PlagueTargetValue(const CvUnit* pPlane, const CvCity* pCity);	// AI bomber target bonus

#endif
