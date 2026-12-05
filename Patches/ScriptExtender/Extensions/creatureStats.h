#pragma once
#include "Common.h"
#include "VirtualFunctionCall.h"
#include "GameAPI/GameVersion.h"
#include "GameAPI/CVirtualMachine.h"
#include "GameAPI/CServerExoApp.h"
#include "GameAPI/CGameObjectArray.h"
#include "GameAPI/CSWSCreature.h"
#include "GameAPI/CSWSCreatureStats.h"

const int GetFeatAcquiredIndex = 780;
VirtualMachineReturnTypes __stdcall ExecuteCommandGetFeatAcquired(DWORD routine, int paramCount);

const int GetSpellAcquiredIndex = 781;
VirtualMachineReturnTypes __stdcall ExecuteCommandGetSpellAcquired(DWORD routine, int paramCount);

const int GrantFeatIndex = 782;
const int GrantSpellIndex = 783;
VirtualMachineReturnTypes __stdcall ExecuteCommandGrantAbility(DWORD routine, int paramCount);

const int AdjustCreatureAttributesIndex = 784;
VirtualMachineReturnTypes __stdcall ExecuteCommandAdjustCreatureAttributes(DWORD routine, int paramCount);

const int AdjustCreatureSkillsIndex = 785;
VirtualMachineReturnTypes __stdcall ExecuteCommandAdjustCreatureSkills(DWORD routine, int paramCount);

const int GetSkillRankBaseIndex = 786;
VirtualMachineReturnTypes __stdcall ExecuteCommandGetSkillRankBase(DWORD routine, int paramCount);

const int RespecCreatureIndex = 804;
VirtualMachineReturnTypes __stdcall ExecuteCommandRespecCreature(DWORD routine, int paramCount);
// Equipment slots a player can fill, INVENTORY_SLOT_HEAD (0) to INVENTORY_SLOT_LEFTWEAPON2 (13) in
// nwscript.nss; slots above them are the creature's own claws and hide. The engine names a slot by
// its bit, 1 << slot.
const int RespecWornSlots = 14;
// RespecCreature's result while anything is still worn: the creature is left as it was
const int RespecStillEquipped = -2;
// RespecCreature's result when nothing could be done
const int RespecFailed = -1;

inline void* getServerCreatureStats(void* serverCreature) {
	return *(void**)((char*)serverCreature + 0xa74);
}

enum Attributes {
	STR,
	DEX,
	CON,
	INTEL, // INT is a reserved term
	WIS,
	CHA
};