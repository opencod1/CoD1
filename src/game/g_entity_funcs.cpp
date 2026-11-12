// g_entity_funcs.cpp -- the entity callback tables

#include <float.h>
#include "g_local.h"
#include "bg_local.h"

// the entity callback tables, indexed by gentity_t.think, .touch, ...
void ( *g_thinkFuncs[THINK_COUNT] )( gentity_t *self ) = {
	NULL,
	Actor_CorpseThink,
	Actor_Think,
	BodySink,
	Concussive_think,
	G_FinishSetupSpawnPoint,
	FinishSpawningItem,
	finishSpawningKeyedMover,
	G_ExplodeMissile,
	G_FreeEntity,
	GotoPos3,
	hurt_think,
	turret_think,
	turret_think_init,
	misc_spawner_think,
	multi_wait,
	RespawnItem,
	ReturnToPos1,
	ReturnToPos1Rotate,
	ReturnToPos2,
	Scr_Vehicle_Init,
	Scr_Vehicle_Think,
	Think_MatchTeam,
	Think_SpawnNewDoorTrigger,
	Think_SpawnNewAutoDoorTrigger,
	Think_GeneralLink,
};

void ( *g_reachedFuncs[REACHED_COUNT] )( gentity_t *self ) = {
	NULL,
	Reached_BinaryMover,
	Reached_ScriptMover,
};

void ( *g_blockedFuncs[BLOCKED_COUNT] )( gentity_t *self, gentity_t *other ) = {
	NULL,
	Blocked_Door,
	Blocked_DoorRotate,
};

void ( *g_touchFuncs[TOUCH_COUNT] )( gentity_t *self, gentity_t *other, int touched ) = {
	NULL,
	Actor_Touch,
	Client_Touch,
	hurt_touch,
	Scr_Vehicle_Touch,
	Touch_FriendlyChain,
	Touch_Item,
	Touch_Item_Auto,
	Touch_DoorTrigger,
	Touch_Multi,
};

void ( *g_useFuncs[USE_COUNT] )( gentity_t *self, gentity_t *other, gentity_t *activator ) = {
	NULL,
	hurt_use,
	misc_spawner_use,
	Scr_Vehicle_Use,
	turret_use,
	Use_BinaryMover,
	use_corona,
	Use_Func_Rotate,
	Use_Item,
	Use_Multi,
	Use_trigger_damage,
	Use_Static,
	use_trigger_use,
};

void ( *g_painFuncs[PAIN_COUNT] )( gentity_t *self, gentity_t *attacker, int damage,
								   const float *point, int mod, const float *dir, int hitLoc ) = {
	NULL,
	Actor_Pain,
	HeadHitEnt_Pain,
	Scr_Vehicle_Pain,
	Static_Pain,
	Pain_trigger_damage,
};

void ( *g_dieFuncs[DIE_COUNT] )( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
								 int damage, int mod, int weapon, const float *dir, int hitLoc ) = {
	NULL,
	Actor_Die,
	HeadHitEnt_Die,
	player_die,
	Scr_Vehicle_Die,
	Die_trigger_damage,
};

void ( *g_entInfoFuncs[ENTINFO_COUNT] )( gentity_t *self ) = {
	NULL,
	Actor_EntInfo,
	misc_EntInfo,
};

void ( *g_controllerFuncs[CONTROLLER_COUNT] )( gentity_t *self, int *partBits ) = {
	NULL,
	turret_controller,
	Scr_Vehicle_Controller,
	actor_controller,
};
