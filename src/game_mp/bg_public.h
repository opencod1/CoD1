/*
 * name:		bg_public.h
 *
 * desc:		definitions shared by both the server game and client game modules
 *
*/

#ifndef __BG_PUBLIC_H__
#define __BG_PUBLIC_H__

#include "../universal/q_shared.h"

/*
** float __fsqrt( float number )
*/
__inline float __fsqrt( float number ) {
	long i;
	float x2, y;

	x2 = number * 0.5f;
	y  = number;
	i  = *(long *)&y;                        // evil floating point bit level hacking
	i  = 0x5f3759df - ( i >> 1 );            // what the fuck?
	y  = *(float *)&i;
	y  = y * ( 1.5f - ( x2 * y * y ) );      // 1st iteration

	return y;
}

// sine and cosine in one go
__inline void SinCos( float radians, float *sinOut, float *cosOut ) {
	__asm {
		push    eax
		push    ecx
		fld     radians
		fsincos
		mov     ecx, cosOut
		mov     eax, sinOut
		fstp    dword ptr [ecx]
		fstp    dword ptr [eax]
		pop     ecx
		pop     eax
	}
}

#define DEG2RAD( a ) ( ( ( a ) * M_PI ) / 180.0F )

// opaque to the game modules: a model, a script anim tree's animations, an
// instance of an anim tree, and an animated model instance
typedef struct XModel_s XModel;
typedef struct XAnim_s XAnim;
typedef struct XAnimTree_s XAnimTree;
typedef struct DObj_s DObj;

// cursor hints, sent in entityState_t.dmgFlags of a usable entity and the
// index into cgs.media.hintShaders[]; past the named hints come one weapon
// and one ammo pickup hint per weapon
#define HINT_INHERIT            ( -1 )  // "cursorhint" "HINT_INHERIT"
#define HINT_ACTIVATE           2
#define HINT_NOACTIVATE         3
#define HINT_DOOR               4
#define HINT_DOOR_LOCKED        5
#define HINT_MG42               6
#define HINT_HEALTH             7
#define HINT_LADDER             8
#define HINT_FRIENDLY           9
#define HINT_WEAPON_FIRST       10      // + weapon - 1
#define HINT_NUM_HINTS          11      // number of named hints
#define HINT_WEAPON_LAST        73
#define HINT_AMMO_FIRST         74      // + weapon - 1
#define HINT_AMMO_LAST          137
#define HINT_ICON_COUNT         138
#define HINT_STRING_NONE        255     // entityState_t.scale with no hint string

// entityState_t->eFlags
#define EF_DEAD                 0x00000001  // don't draw a foe marker over players with EF_DEAD
#define EF_NONSOLID_BMODEL      0x00000002  // bmodel is visible, but not solid
#define EF_TELEPORT_BIT         0x00000008  // toggled every time the origin abruptly changes
#define EF_CAPSULE              0x00000010  // use capsule for collisions
#define EF_CROUCHING            0x00000020  // player is crouching
#define EF_PRONE                0x00000040  // player is prone
#define EF_NODRAW               0x00000100  // may have an event, but no model (unspawned items)
#define EF_AIMING_DOWN_SIGHT    0x00000200  // mirrors PMF_ADS
#define EF_FIRING               0x00000400
#define EF_CONNECTION           0x00001000  // draw a connection trouble sprite
#define EF_TURRET_ACTIVE_PRONE  0x00004000
#define EF_TURRET_ACTIVE_DUCK   0x00008000
#define EF_TURRET_ACTIVE        ( EF_TURRET_ACTIVE_PRONE | EF_TURRET_ACTIVE_DUCK )
#define EF_VOTED                0x00020000  // already cast a vote
#define EF_TALK                 0x00040000  // draw a talk balloon
#define EF_COMPASS_MARK         0x00080000  // pinged: show on team mates' compasses
#define EF_COMPASS_MARK_FRIEND  0x00100000  // ps.eFlags: the friend in iCompassFriendInfo is marked

// contents flags are seperate bits
// a given brush can contribute multiple content bits

#define CONTENTS_SOLID          0x00000001  // an eye is never valid in a solid
#define CONTENTS_FOLIAGE        0x00000002
#define CONTENTS_GLASS          0x00000010
#define CONTENTS_WATER          0x00000020
#define CONTENTS_CANSHOOTCLIP   0x00000040
#define CONTENTS_MISSILECLIP    0x00000080
#define CONTENTS_VEHICLECLIP    0x00000200
#define CONTENTS_ITEMCLIP       0x00000400
#define CONTENTS_SKY            0x00000800
#define CONTENTS_AI_NOSIGHT     0x00001000
#define CONTENTS_CLIPSHOT       0x00002000
#define CONTENTS_PLAYERCLIP     0x00010000
#define CONTENTS_MONSTERCLIP    0x00020000
#define CONTENTS_ORIGIN         0x01000000  // removed before bsping an entity
#define CONTENTS_BODY           0x02000000  // should never be on a brush, only in game
#define CONTENTS_CORPSE         0x04000000
#define CONTENTS_DETAIL         0x08000000  // brushes not used for the bsp
#define CONTENTS_STRUCTURAL     0x10000000  // brushes used for the bsp
#define CONTENTS_TRIGGER        0x40000000
#define CONTENTS_NODROP         0x80000000  // don't leave bodies or items (death fog, lava)

#define MASK_SOLID              ( CONTENTS_SOLID | CONTENTS_GLASS )

#define MASK_PLAYERSOLID        0x02810191
#define MASK_CLIENTSOLID        0x02810011

#define SURF_NODAMAGE           0x00000001  // never give falling damage
#define SURF_SLICK              0x00000002  // effects game physics
#define SURF_SKY                0x00000004  // lighting from environment map
#define SURF_LADDER             0x00000008
#define SURF_NOIMPACT           0x00000010  // don't make missile explosions
#define SURF_NOMARKS            0x00000020  // don't leave missile marks
#define SURF_NODRAW             0x00000080  // don't generate a drawsurface at all
#define SURF_HINT               0x00000100  // make a primary bsp splitter
#define SURF_NOLIGHTMAP         0x00000400  // surface doesn't need a lightmap
#define SURF_POINTLIGHT         0x00000800  // generate lighting info at vertexes
#define SURF_NOSTEPS            0x00002000  // no footstep sounds
#define SURF_NONSOLID           0x00004000  // don't collide against curves with this set
#define SURF_LIGHTFILTER        0x00008000  // act as a light filter during q3map -light
#define SURF_ALPHASHADOW        0x00010000  // do per-pixel light shadow casting in q3map
#define SURF_NODLIGHT           0x00020000  // don't dlight even if solid (solid lava, skies)
#define SURF_CASTSHADOW         0x00040000
#define SURF_PORTAL             0x80000000

// the surface type is a five-bit field at bit 20 of the surface flags
#define SURF_TYPE_SHIFT         20
#define SURF_TYPE_MASK          0x1F
#define SURF_TYPE( flags )      ( ( ( flags ) >> SURF_TYPE_SHIFT ) & SURF_TYPE_MASK )

typedef enum surfaceType_e {
	SURF_TYPE_DEFAULT,
	SURF_TYPE_BARK,
	SURF_TYPE_BRICK,
	SURF_TYPE_CARPET,
	SURF_TYPE_CLOTH,
	SURF_TYPE_CONCRETE,
	SURF_TYPE_DIRT,
	SURF_TYPE_FLESH,
	SURF_TYPE_FOLIAGE,
	SURF_TYPE_GLASS,
	SURF_TYPE_GRASS,
	SURF_TYPE_GRAVEL,
	SURF_TYPE_ICE,
	SURF_TYPE_METAL,
	SURF_TYPE_MUD,
	SURF_TYPE_PAPER,
	SURF_TYPE_PLASTER,
	SURF_TYPE_ROCK,
	SURF_TYPE_SAND,
	SURF_TYPE_SNOW,
	SURF_TYPE_WATER,
	SURF_TYPE_WOOD,
	SURF_TYPE_ASPHALT,

	SURF_TYPE_NUM
} surfaceType_t;

// pmove->pm_flags
#define PMF_PRONE               0x00000001
#define PMF_DUCKED              0x00000002
#define PMF_PRONE_DIVE          0x00000004  // shortens the duck->prone transition
#define PMF_JUMP_HELD           0x00000008
#define PMF_LADDER              0x00000010  // player is on a ladder
#define PMF_ADS                 0x00000020  // aiming down the sight
#define PMF_BACKWARDS_RUN       0x00000040  // coast down to backwards run
#define PMF_WALKING             0x00000080
#define PMF_TIME_LAND           0x00000100  // pm_time is time before rejump
#define PMF_TIME_KNOCKBACK      0x00000200  // pm_time is an air-accelerate only time
#define PMF_PRONE_MOVEOVERRIDE  0x00000400
#define PMF_RESPAWNED           0x00000800  // clear after attack button comes up
#define PMF_MELEE_LATCH         0x00001000  // one melee swing per press
#define PMF_TIME_HARDLAND       0x00002000
#define PMF_IGNORE_INPUT        0x00004000  // also blocks weapon changes
#define PMF_PRONE_BLOCKED       0x00008000  // cleared every frame
#define PMF_FOLLOW              0x00010000  // spectate following another player
#define PMF_INWORLD             0x00020000  // client is actually in the world
#define PMF_SPECTATOR_FOLLOW    0x00040000  // spectator may cycle through the players to follow
#define PMF_SPECTATOR_FREE      0x00080000  // spectator may stop following and move freely
#define PMF_DISABLEWEAPON       0x00100000  // set by the disableWeapon script command
#define PMF_FIRSTPERSON         ( PMF_FOLLOW | PMF_INWORLD )    // the view is a player's eye

#define VectorLength( v ) ( (float)sqrt( DotProduct( v, v ) ) )

//
// usercmd_t->button bits, many of which are generated by the client system,
// so they aren't game/cgame only definitions
//
#define BUTTON_ATTACK           0x00000001
#define BUTTON_ADS              0x00000010
#define BUTTON_MELEE            0x00000020
#define BUTTON_ACTIVATE         0x00000040

#define WBUTTON_LEANLEFT        0x10
#define WBUTTON_LEANRIGHT       0x20
#define WBUTTON_PRONE           0x40
#define WBUTTON_CROUCH          0x80

#define MAX_SAY_TEXT            150

#define MAX_CLIENT_HUDELEMS     31      // size of each hudElemState_t array

// config strings
#define CS_SERVERINFO           0
#define CS_GAME_VERSION         2
#define CS_MUSIC                3
#define CS_MESSAGE              4
#define CS_TEAMSCORE_AXIS       5
#define CS_TEAMSCORE_ALLIES     6
#define CS_ITEMS                8       // hex string of bits that tell which items are present
#define CS_NORTHYAW             11
#define CS_FOGVARS              12
#define CS_LEVEL_START_TIME     13
#define CS_MOTD                 14
#define CS_VOTE_TIME            15
#define CS_VOTE_STRING          16
#define CS_VOTE_YES             17
#define CS_VOTE_NO              18
#define CS_SCORES               20      // the "winner" info string
#define CS_STATUSICONS          21
#define CS_STATUSICONS_COUNT    8
#define CS_HEADICONS            29
#define CS_HEADICONS_COUNT      15
#define CS_LOCATIONS            44
#define CS_TAGS                 108
#define CS_TAGS_COUNT           32
#define CS_MODELS               268
#define CS_MODELS_COUNT         256
#define CS_SOUNDS               524
#define CS_SOUNDS_COUNT         256
#define CS_EFFECTS              780
#define CS_EFFECTS_COUNT        64
#define CS_FX                   844
#define CS_FX_COUNT             256
#define CS_SHELLSHOCKS          1100
#define CS_SHELLSHOCKS_COUNT    16
#define CS_MENUS                1180
#define CS_MENUS_COUNT          32
#define CS_HINTSTRINGS          1212
#define CS_HINTSTRINGS_COUNT    32
#define CS_LOCALIZED_STRINGS    1244
#define CS_LOCALIZED_STRINGS_COUNT 256
#define CS_SHADERS              1500
#define CS_SHADERS_COUNT        128
#define CS_MATCHTIMEOUT_TIME    1628    // msec left in the match timeout, 0 = none
#define CS_MATCHTIMEOUT_STRING  1629

// G_Say modes
#define SAY_ALL                 0
#define SAY_TEAM                1
#define SAY_TELL                2
#define SAY_SQUAD               3

typedef enum team_e {
	TEAM_FREE,
	TEAM_AXIS,
	TEAM_ALLIES,
	TEAM_SPECTATOR,

	TEAM_NUM_TEAMS,
} team_t;

// means of death
typedef enum meansOfDeath_e {
	MOD_UNKNOWN,
	MOD_PISTOL_BULLET,
	MOD_RIFLE_BULLET,
	MOD_GRENADE,
	MOD_GRENADE_SPLASH,
	MOD_PROJECTILE,
	MOD_PROJECTILE_SPLASH,
	MOD_MELEE,
	MOD_HEAD_SHOT,
	MOD_MORTAR,
	MOD_MORTAR_SPLASH,
	MOD_KICKED,
	MOD_GRABBER,
	MOD_DYNAMITE,
	MOD_DYNAMITE_SPLASH,
	MOD_AIRSTRIKE,
	MOD_WATER,
	MOD_SLIME,
	MOD_LAVA,
	MOD_CRUSH,
	MOD_TELEFRAG,
	MOD_FALLING,
	MOD_SUICIDE,
	MOD_TRIGGER_HURT,
	MOD_EXPLOSIVE,

	MOD_NUM_MODS,
} meansOfDeath_t;

// obituary eventParm flag: the low bits are a meansOfDeath_t, not a weapon
#define MOD_FLAG                0x80

/*
=============================================================================

						ENTITY STATE

=============================================================================
*/

// angle indexes
#define PITCH                   0       // up / down
#define YAW                     1       // left / right
#define ROLL                    2       // fall over


#define DEFAULT_GRAVITY         800

//
// entityState_t->eType
//
typedef enum entityType_e {
	ET_GENERAL,
	ET_PLAYER,
	ET_PLAYER_CORPSE,
	ET_ITEM,
	ET_MISSILE,
	ET_MOVER,
	ET_PORTAL,
	ET_INVISIBLE,
	ET_SCRIPTMOVER,
	ET_SOUND_BLEND,     // crossfades between two sound aliases
	ET_LOOP_FX,         // looping effect
	ET_TURRET,
	ET_EVENTS           // any of the EV_* events can be added freestanding
	                    // by setting eType to ET_EVENTS + eventNum
} entityType_t;

// player_state->stats[] indexes
typedef enum statIndex_e {
	STAT_HEALTH,
	STAT_DEAD_YAW,              // look this direction when dead
	STAT_MAX_HEALTH,            // health limit
	STAT_IDENT_CLIENT_NUM,      // client under the crosshair
	STAT_IDENT_CLIENT_HEALTH,
	STAT_SPAWN_COUNT            // bumped on every respawn
} statIndex_t;

// entityState_t->event values
// entity events are for effects that take place reletive
// to an existing entities origin.  Very network efficient.

// NOTE: this must be synched with eventnames[] in bg_misc.c
// the per-surface events are in SURF_TYPE order
typedef enum entity_event_e {
	EV_NONE,
	EV_FOOTSTEP_RUN_DEFAULT,
	EV_FOOTSTEP_RUN_BARK,
	EV_FOOTSTEP_RUN_BRICK,
	EV_FOOTSTEP_RUN_CARPET,
	EV_FOOTSTEP_RUN_CLOTH,
	EV_FOOTSTEP_RUN_CONCRETE,
	EV_FOOTSTEP_RUN_DIRT,
	EV_FOOTSTEP_RUN_FLESH,
	EV_FOOTSTEP_RUN_FOLIAGE,
	EV_FOOTSTEP_RUN_GLASS,
	EV_FOOTSTEP_RUN_GRASS,
	EV_FOOTSTEP_RUN_GRAVEL,
	EV_FOOTSTEP_RUN_ICE,
	EV_FOOTSTEP_RUN_METAL,
	EV_FOOTSTEP_RUN_MUD,
	EV_FOOTSTEP_RUN_PAPER,
	EV_FOOTSTEP_RUN_PLASTER,
	EV_FOOTSTEP_RUN_ROCK,
	EV_FOOTSTEP_RUN_SAND,
	EV_FOOTSTEP_RUN_SNOW,
	EV_FOOTSTEP_RUN_WATER,
	EV_FOOTSTEP_RUN_WOOD,
	EV_FOOTSTEP_RUN_ASPHALT,
	EV_FOOTSTEP_WALK_DEFAULT,
	EV_FOOTSTEP_WALK_BARK,
	EV_FOOTSTEP_WALK_BRICK,
	EV_FOOTSTEP_WALK_CARPET,
	EV_FOOTSTEP_WALK_CLOTH,
	EV_FOOTSTEP_WALK_CONCRETE,
	EV_FOOTSTEP_WALK_DIRT,
	EV_FOOTSTEP_WALK_FLESH,
	EV_FOOTSTEP_WALK_FOLIAGE,
	EV_FOOTSTEP_WALK_GLASS,
	EV_FOOTSTEP_WALK_GRASS,
	EV_FOOTSTEP_WALK_GRAVEL,
	EV_FOOTSTEP_WALK_ICE,
	EV_FOOTSTEP_WALK_METAL,
	EV_FOOTSTEP_WALK_MUD,
	EV_FOOTSTEP_WALK_PAPER,
	EV_FOOTSTEP_WALK_PLASTER,
	EV_FOOTSTEP_WALK_ROCK,
	EV_FOOTSTEP_WALK_SAND,
	EV_FOOTSTEP_WALK_SNOW,
	EV_FOOTSTEP_WALK_WATER,
	EV_FOOTSTEP_WALK_WOOD,
	EV_FOOTSTEP_WALK_ASPHALT,
	EV_FOOTSTEP_PRONE_DEFAULT,
	EV_FOOTSTEP_PRONE_BARK,
	EV_FOOTSTEP_PRONE_BRICK,
	EV_FOOTSTEP_PRONE_CARPET,
	EV_FOOTSTEP_PRONE_CLOTH,
	EV_FOOTSTEP_PRONE_CONCRETE,
	EV_FOOTSTEP_PRONE_DIRT,
	EV_FOOTSTEP_PRONE_FLESH,
	EV_FOOTSTEP_PRONE_FOLIAGE,
	EV_FOOTSTEP_PRONE_GLASS,
	EV_FOOTSTEP_PRONE_GRASS,
	EV_FOOTSTEP_PRONE_GRAVEL,
	EV_FOOTSTEP_PRONE_ICE,
	EV_FOOTSTEP_PRONE_METAL,
	EV_FOOTSTEP_PRONE_MUD,
	EV_FOOTSTEP_PRONE_PAPER,
	EV_FOOTSTEP_PRONE_PLASTER,
	EV_FOOTSTEP_PRONE_ROCK,
	EV_FOOTSTEP_PRONE_SAND,
	EV_FOOTSTEP_PRONE_SNOW,
	EV_FOOTSTEP_PRONE_WATER,
	EV_FOOTSTEP_PRONE_WOOD,
	EV_FOOTSTEP_PRONE_ASPHALT,
	EV_JUMP_DEFAULT,
	EV_JUMP_BARK,
	EV_JUMP_BRICK,
	EV_JUMP_CARPET,
	EV_JUMP_CLOTH,
	EV_JUMP_CONCRETE,
	EV_JUMP_DIRT,
	EV_JUMP_FLESH,
	EV_JUMP_FOLIAGE,
	EV_JUMP_GLASS,
	EV_JUMP_GRASS,
	EV_JUMP_GRAVEL,
	EV_JUMP_ICE,
	EV_JUMP_METAL,
	EV_JUMP_MUD,
	EV_JUMP_PAPER,
	EV_JUMP_PLASTER,
	EV_JUMP_ROCK,
	EV_JUMP_SAND,
	EV_JUMP_SNOW,
	EV_JUMP_WATER,
	EV_JUMP_WOOD,
	EV_JUMP_ASPHALT,
	EV_LANDING_DEFAULT,
	EV_LANDING_BARK,
	EV_LANDING_BRICK,
	EV_LANDING_CARPET,
	EV_LANDING_CLOTH,
	EV_LANDING_CONCRETE,
	EV_LANDING_DIRT,
	EV_LANDING_FLESH,
	EV_LANDING_FOLIAGE,
	EV_LANDING_GLASS,
	EV_LANDING_GRASS,
	EV_LANDING_GRAVEL,
	EV_LANDING_ICE,
	EV_LANDING_METAL,
	EV_LANDING_MUD,
	EV_LANDING_PAPER,
	EV_LANDING_PLASTER,
	EV_LANDING_ROCK,
	EV_LANDING_SAND,
	EV_LANDING_SNOW,
	EV_LANDING_WATER,
	EV_LANDING_WOOD,
	EV_LANDING_ASPHALT,
	EV_LANDING_PAIN_DEFAULT,
	EV_LANDING_PAIN_BARK,
	EV_LANDING_PAIN_BRICK,
	EV_LANDING_PAIN_CARPET,
	EV_LANDING_PAIN_CLOTH,
	EV_LANDING_PAIN_CONCRETE,
	EV_LANDING_PAIN_DIRT,
	EV_LANDING_PAIN_FLESH,
	EV_LANDING_PAIN_FOLIAGE,
	EV_LANDING_PAIN_GLASS,
	EV_LANDING_PAIN_GRASS,
	EV_LANDING_PAIN_GRAVEL,
	EV_LANDING_PAIN_ICE,
	EV_LANDING_PAIN_METAL,
	EV_LANDING_PAIN_MUD,
	EV_LANDING_PAIN_PAPER,
	EV_LANDING_PAIN_PLASTER,
	EV_LANDING_PAIN_ROCK,
	EV_LANDING_PAIN_SAND,
	EV_LANDING_PAIN_SNOW,
	EV_LANDING_PAIN_WATER,
	EV_LANDING_PAIN_WOOD,
	EV_LANDING_PAIN_ASPHALT,
	EV_FOLIAGE_SOUND,
	EV_STANCE_FORCE_STAND,
	EV_STANCE_FORCE_CROUCH,
	EV_STANCE_FORCE_PRONE,
	EV_STEP_VIEW,
	EV_WATER_TOUCH,
	EV_WATER_LEAVE,
	EV_ITEM_PICKUP,
	EV_ITEM_PICKUP_QUIET,
	EV_AMMO_PICKUP,
	EV_NOAMMO,
	EV_EMPTYCLIP,
	EV_RELOAD,
	EV_RELOAD_FROM_EMPTY,
	EV_RELOAD_START,
	EV_RELOAD_END,
	EV_RAISE_WEAPON,
	EV_PUTAWAY_WEAPON,
	EV_WEAPON_ALT,
	EV_PULLBACK_WEAPON,
	EV_FIRE_WEAPON,
	EV_FIRE_WEAPONB,
	EV_FIRE_WEAPON_LASTSHOT,
	EV_RECHAMBER_WEAPON,
	EV_EJECT_BRASS,
	EV_MELEE_SWIPE,
	EV_FIRE_MELEE,
	EV_MELEE_HIT,
	EV_MELEE_MISS,
	EV_FIRE_WEAPON_MG42,
	EV_FIRE_QUADBARREL_1,
	EV_FIRE_QUADBARREL_2,
	EV_BULLET_TRACER,
	EV_SOUND_ALIAS,
	EV_BULLET_HIT_SMALL,
	EV_BULLET_HIT_LARGE,
	EV_BULLET_HIT_CLIENT_SMALL,
	EV_BULLET_HIT_CLIENT_LARGE,
	EV_GRENADE_BOUNCE,
	EV_GRENADE_EXPLODE,
	EV_ROCKET_EXPLODE,
	EV_ROCKET_EXPLODE_NOMARKS,
	EV_MOLOTOV_EXPLODE,
	EV_MOLOTOV_EXPLODE_NOMARKS,
	EV_CUSTOM_EXPLODE,
	EV_CUSTOM_EXPLODE_NOMARKS,
	EV_RAILTRAIL,
	EV_BULLET,
	EV_PAIN,
	EV_CROUCH_PAIN,
	EV_DEATH,
	EV_DEBUG_LINE,
	EV_PLAY_FX,
	EV_PLAY_FX_DIR,
	EV_PLAY_FX_ON_TAG,
	EV_FLAMEBARREL_BOUNCE,
	EV_EARTHQUAKE,
	EV_DROPWEAPON,
	EV_ITEM_RESPAWN,
	EV_ITEM_POP,
	EV_PLAYER_TELEPORT_IN,
	EV_PLAYER_TELEPORT_OUT,
	EV_OBITUARY,

	EV_MAX_EVENTS
} entity_event_t;


/*
===================================================================================

PMOVE MODULE

The pmove code takes a player_state_t and a usercmd_t and generates a new player_state_t
and some other output data.  Used for local prediction on the client game and true
movement on the server game.
===================================================================================
*/

#define MAXTOUCH 32

typedef struct pmove_t {
	// state (in / out)
	playerState_t *ps;

	// command (in)
	usercmd_t cmd, oldcmd;
	int tracemask;                  // collide against these types of surfaces
	int debugLevel;                 // if set, diagnostic output will be printed

	// results (out)
	int numtouch;
	int touchents[MAXTOUCH];

	vec3_t mins, maxs;              // bounding box size

	byte watertype;
	byte waterlevel;

	float xyspeed;

	// for fixed msec Pmove
	qboolean pmove_fixed;
	int pmove_msec;

	int proneChange;                // set when PM_CheckDuck changes the view height target

	// callbacks to test the world
	// these will be different functions during game and cgame
	void ( *trace )( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentMask );
	void ( *trace2 )( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentMask );
	void ( *trace3 )( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentMask );
	int ( *pointcontents )( const vec3_t point, int passEntityNum, int contentMask );
} pmove_t;

void Pmove( pmove_t *pmove );
void PmoveSingle( pmove_t *pmove );

/*
=============================================================================

						WEAPONS

=============================================================================
*/

#define MAX_WEAPONS 64

// weapon file values
// NOTE: these must all be in sync with the name tables in bg_weapon.c

typedef enum weapType_t {
	WEAPTYPE_BULLET,
	WEAPTYPE_GRENADE,
	WEAPTYPE_PROJECTILE,
	WEAPTYPE_NUM,
} weapType_t;

typedef enum weapClass_t {
	WEAPCLASS_RIFLE,
	WEAPCLASS_MG,
	WEAPCLASS_SMG,
	WEAPCLASS_PISTOL,
	WEAPCLASS_GRENADE,
	WEAPCLASS_ROCKETLAUNCHER,
	WEAPCLASS_TURRET,
	WEAPCLASS_NON_PLAYER,       // "non-player"
	WEAPCLASS_NUM,
} weapClass_t;

typedef enum weapSlot_t {
	WEAPSLOT_NONE,
	WEAPSLOT_PRIMARY,
	WEAPSLOT_PRIMARYB,
	WEAPSLOT_PISTOL,
	WEAPSLOT_GRENADE,
	WEAPSLOT_SMOKEGRENADE,
	WEAPSLOT_NUM,
} weapSlot_t;

typedef enum weapStance_t {
	WEAPSTANCE_STAND,
	WEAPSTANCE_DUCK,
	WEAPSTANCE_PRONE,
	WEAPSTANCE_NUM,
} weapStance_t;

typedef enum weapOverlayReticle_t {
	WEAPOVERLAYRETICLE_NONE,
	WEAPOVERLAYRETICLE_CROSSHAIR,
	WEAPOVERLAYRETICLE_FG42,
	WEAPOVERLAYRETICLE_SPRINGFIELD,
	WEAPOVERLAYRETICLE_GEWEHR43,
	WEAPOVERLAYRETICLE_NUM,
} weapOverlayReticle_t;

typedef enum weapProjExposion_t {
	WEAPPROJEXP_GRENADE,
	WEAPPROJEXP_ROCKET,
	WEAPPROJEXP_MOLOTOV,
	WEAPPROJEXP_NONE,
	WEAPPROJEXP_NUM,
} weapProjExposion_t;

// weapon definition, parsed from the files in weapons/mp
typedef struct weaponFileInfo_t {
	int weapIndex;
	const char *szInternalName;
	const char *displayName;
	const char *AIOverlayDescription;
	const char *gunModel;
	const char *handModel;
	// viewmodel animations; slot 0 is the root and is never parsed
	const char *szXAnims[21];
	const char *modeName;
	weapType_t weaponType;
	weapClass_t weaponClass;
	weapSlot_t weaponSlot;
	qboolean slotStackable;
	weapStance_t stance;
	const char *viewFlashEffect;
	const char *worldFlashEffect;
	const char *pickupSound;
	const char *ammoPickupSound;
	const char *projectileSound;
	const char *pullbackSound;
	const char *fireSound;
	const char *loopFireSound;
	const char *stopFireSound;
	const char *fireEchoSound;
	const char *lastShotSound;
	const char *rechamberSound;
	const char *reloadSound;
	const char *reloadEmptySound;
	const char *reloadStartSound;
	const char *reloadEndSound;
	const char *raiseSound;
	const char *altSwitchSound;
	const char *putawaySound;
	const char *noteTrackSoundA;
	const char *noteTrackSoundB;
	const char *noteTrackSoundC;
	const char *noteTrackSoundD;
	const char *shellEjectEffect;
	const char *lastShotEjectEffect;
	const char *reticleCenter;
	const char *reticleSide;
	int reticleCenterSize;
	int reticleSideSize;
	int reticleMinOfs;
	float standMoveF;
	float standMoveR;
	float standMoveU;
	float standRotP;
	float standRotY;
	float standRotR;
	float duckedOfsF;
	float duckedOfsR;
	float duckedOfsU;
	float duckedMoveF;
	float duckedMoveR;
	float duckedMoveU;
	float duckedRotP;
	float duckedRotY;
	float duckedRotR;
	float proneOfsF;
	float proneOfsR;
	float proneOfsU;
	float proneMoveF;
	float proneMoveR;
	float proneMoveU;
	float proneRotP;
	float proneRotY;
	float proneRotR;
	float posMoveRate;
	float posProneMoveRate;
	float standMoveMinSpeed;
	float duckedMoveMinSpeed;
	float proneMoveMinSpeed;
	float posRotRate;
	float posProneRotRate;
	float standRotMinSpeed;
	float duckedRotMinSpeed;
	float proneRotMinSpeed;
	const char *radiantName;
	const char *worldModel;
	const char *hudIcon;
	const char *modeIcon;
	const char *ammoIcon;
	int startAmmo;
	const char *ammoName;
	int ammoIndex;
	const char *clipName;
	int clipIndex;
	int maxAmmo;
	int clipSize;
	const char *sharedAmmoCapName;
	int iSharedAmmoCapIndex;
	int sharedAmmoCap;
	int damage;
	int meleeDamage;
	int iDamageType;
	int fireDelay;
	int meleeDelay;
	int fireTime;
	int rechamberTime;
	int rechamberBoltTime;
	int holdFireTime;
	int meleeTime;
	int reloadTime;
	int reloadEmptyTime;
	int reloadAddTime;
	int reloadStartTime;
	int reloadStartAddTime;
	int reloadEndTime;
	int dropTime;
	int raiseTime;
	int altDropTime;
	int altRaiseTime;
	int fuseTime;
	float moveSpeedScale;
	float adsZoomFov;
	float adsZoomInFrac;
	float adsZoomOutFrac;
	const char *adsOverlayShader;
	weapOverlayReticle_t adsOverlayReticle;
	float adsOverlayWidth;
	float adsOverlayHeight;
	float adsBobFactor;
	float adsViewBobMult;
	float hipSpreadStandMin;
	float hipSpreadDuckedMin;
	float hipSpreadProneMin;
	float hipSpreadMax;
	float hipSpreadDecayRate;
	float hipSpreadFireAdd;
	float hipSpreadTurnAdd;
	float hipSpreadMoveAdd;
	float hipSpreadDuckedDecay;
	float hipSpreadProneDecay;
	float hipReticleSidePos;
	int adsTransInTime;
	int adsTransOutTime;
	float adsIdleAmount;
	float hipIdleAmount;
	float idleCrouchFactor;
	float idleProneFactor;
	float gunMaxPitch;
	float gunMaxYaw;
	float swayMaxAngle;
	float swayLerpSpeed;
	float swayPitchScale;
	float swayYawScale;
	float swayHorizScale;
	float swayVertScale;
	float swayShellShockScale;
	float adsSwayMaxAngle;
	float adsSwayLerpSpeed;
	float adsSwayPitchScale;
	float adsSwayYawScale;
	float adsSwayHorizScale;
	float adsSwayVertScale;
	qboolean twoHanded;
	qboolean rifleBullet;
	qboolean semiAuto;
	qboolean boltAction;
	qboolean aimDownSight;
	qboolean rechamberWhileAds;
	float adsViewErrorMin;
	float adsViewErrorMax;
	qboolean cookOffHold;
	qboolean clipOnly;
	qboolean wideListIcon;
	qboolean adsFire;
	const char *killIcon;
	qboolean wideKillIcon;
	qboolean noPartialReload;
	qboolean segmentedReload;
	int reloadAmmoAdd;
	int reloadStartAdd;
	const char *altWeapon;
	int altWeaponIndex;
	int dropAmmoMin;
	int dropAmmoMax;
	int explosionRadius;
	int explosionInnerDamage;
	int explosionOuterDamage;
	int projectileSpeed;
	int projectileSpeedUp;
	const char *projectileModel;
	weapProjExposion_t projExplosionType;
	const char *projExplosionEffect;
	const char *projExplosionSound;
	qboolean projImpactExplode;
	const char *projTrailEffect;
	int projectileDLight;
	float projectileRed;
	float projectileGreen;
	float projectileBlue;
	float adsAimPitch;
	float adsCrosshairInFrac;
	float adsCrosshairOutFrac;
	float adsGunKickPitchMin;
	float adsGunKickPitchMax;
	float adsGunKickYawMin;
	float adsGunKickYawMax;
	float adsGunKickAccel;
	float adsGunKickSpeedMax;
	float adsGunKickSpeedDecay;
	float adsGunKickStaticDecay;
	float adsViewKickPitchMin;
	float adsViewKickPitchMax;
	float adsViewKickYawMin;
	float adsViewKickYawMax;
	float adsViewKickCenterSpeed;
	float fAdsViewScatterMin;
	float fAdsViewScatterMax;
	float adsSpread;
	float hipGunKickPitchMin;
	float hipGunKickPitchMax;
	float hipGunKickYawMin;
	float hipGunKickYawMax;
	float hipGunKickAccel;
	float hipGunKickSpeedMax;
	float hipGunKickSpeedDecay;
	float hipGunKickStaticDecay;
	float hipViewKickPitchMin;
	float hipViewKickPitchMax;
	float hipViewKickYawMin;
	float hipViewKickYawMax;
	float hipViewKickCenterSpeed;
	float fHipViewScatterMin;
	float fHipViewScatterMax;
	float aiEffectiveRange;
	float aiMissRange;
	int adsReloadTransTime;
	int adsTransBlendTime;
	float leftArc;
	float rightArc;
	float topArc;
	float bottomArc;
	float accuracy;
	float vertTurnSpeed;
	float horTurnSpeed;
	float convergenceTime;
	float maxRange;
	float animHorRotateInc;
	float playerPositionDist;
	const char *useHintString;
	int iUseHintStringIndex;
	float horizViewJitter;
	float vertViewJitter;
	const char *script;
	// derived from adsTransInTime / adsTransOutTime
	float fOOPosAnimLength[2];
} weaponFileInfo_t;

extern weaponFileInfo_t **bg_weaponInfo;
extern int bg_numWeapons;

weaponFileInfo_t *BG_GetInfoForWeapon( int weaponIndex );
int BG_GetNumWeapons( void );
int BG_GetNumAmmoTypes( void );
int BG_GetAmmoTypeMax( int ammoIndex );
int BG_GetNumAmmoClips( void );
int BG_GetAmmoClipSize( int clipIndex );
int BG_GetSharedAmmoCapSize( int iSharedAmmoCapIndex );
const char *BG_GetAmmoTypeName( int ammoIndex );
const char *BG_GetAmmoClipName( int clipIndex );
const char *BG_GetWeaponTypeName( weapType_t weaponType );
const char *BG_GetWeaponSlotNameForIndex( weapSlot_t weaponSlot );
int BG_AmmoForWeapon( int weaponIndex );
int BG_ClipForWeapon( int weaponIndex );
int BG_WeaponIsClipOnly( int weaponIndex );
qboolean BG_IsAimDownSightWeapon( int weaponIndex );
float BG_GetSpeed( const playerState_t *ps, int time );

/*
=============================================================================

						ITEMS

=============================================================================
*/

#define MAX_ITEMS 256

#define MAX_ITEM_MODELS 2
#define MAX_ITEM_ICONS 4

// gitem_t->type
typedef enum itemType_t {
	IT_BAD,
	IT_WEAPON,
	IT_AMMO,
	IT_HEALTH,
} itemType_t;

typedef struct gitem_s {
	const char *classname;          // spawning name
	const char *pickup_sound;
	const char *world_model[MAX_ITEM_MODELS];
	const char *icon;
	const char *ammoicon;
	const char *pickup_name;        // for printing on pickup
	int quantity;                   // for ammo how much, or duration of powerup
	itemType_t giType;              // IT_* flags
	int giTag;
	int giAmmoIndex;                // type of weapon ammo this uses
	int giClipIndex;                // which clip this weapon uses
} gitem_t;

// included in both the game dll and the client
extern gitem_t bg_itemlist[];
extern const int bg_numItems;

#define BG_NUM_ITEMS            70      // not counting the terminator

gitem_t *BG_FindItem( const char *pickupName );
gitem_t *BG_FindItemForWeapon( int weaponIndex );

/*
=============================================================================

						ANIMATION SCRIPT SYSTEM

=============================================================================
*/

#define MAX_MODEL_ANIMATIONS 512     // animations per model
#define MAX_ANIMSCRIPT_ANIMCOMMANDS 8
#define MAX_ANIMSCRIPT_ITEMS 128
#define MAX_ANIMSCRIPT_ITEMS_PER_MODEL 2048

// NOTE: these must all be in sync with string tables in bg_animation.c

typedef enum aistateEnum_t {
	AISTATE_RELAXED,
	AISTATE_QUERY,
	AISTATE_ALERT,
	AISTATE_COMBAT,
	MAX_AISTATES,
} aistateEnum_t;

typedef enum scriptAnimMoveTypes_t {
	ANIM_MT_UNUSED,
	ANIM_MT_IDLE,
	ANIM_MT_IDLECR,
	ANIM_MT_IDLEPRONE,
	ANIM_MT_WALK,
	ANIM_MT_WALKBK,
	ANIM_MT_WALKCR,
	ANIM_MT_WALKCRBK,
	ANIM_MT_WALKPRONE,
	ANIM_MT_WALKPRONEBK,
	ANIM_MT_RUN,
	ANIM_MT_RUNBK,
	ANIM_MT_RUNCR,
	ANIM_MT_RUNCRBK,
	ANIM_MT_TURNRIGHT,
	ANIM_MT_TURNLEFT,
	ANIM_MT_CLIMBUP,
	ANIM_MT_CLIMBDOWN,
	NUM_ANIM_MOVETYPES,
} scriptAnimMoveTypes_t;

typedef enum scriptAnimEventTypes_t {
	ANIM_ET_PAIN,
	ANIM_ET_DEATH,
	ANIM_ET_FIREWEAPON,
	ANIM_ET_JUMP,
	ANIM_ET_JUMPBK,
	ANIM_ET_LAND,
	ANIM_ET_DROPWEAPON,
	ANIM_ET_RAISEWEAPON,
	ANIM_ET_CLIMBMOUNT,
	ANIM_ET_CLIMBDISMOUNT,
	ANIM_ET_RELOAD,
	ANIM_ET_CROUCH_TO_PRONE,
	ANIM_ET_PRONE_TO_CROUCH,
	ANIM_ET_MELEEATTACK,
	NUM_ANIM_EVENTTYPES,
} scriptAnimEventTypes_t;

typedef enum animBodyPart_t {
	ANIM_BP_UNUSED,
	ANIM_BP_LEGS,
	ANIM_BP_TORSO,
	ANIM_BP_BOTH,
	NUM_ANIM_BODYPARTS,
} animBodyPart_t;

typedef enum scriptAnimConditions_t {
	ANIM_COND_WEAPONS,
	ANIM_COND_WEAPONCLASS,
	ANIM_COND_MOUNTED,
	ANIM_COND_MOVETYPE,
	ANIM_COND_UNDERHAND,
	ANIM_COND_CROUCHING,
	ANIM_COND_FIRING,
	ANIM_COND_WEAPON_POSITION,
	ANIM_COND_STRAFING,
	NUM_ANIM_CONDITIONS,
} scriptAnimConditions_t;

typedef enum animScriptConditionTypes_t {
	ANIM_CONDTYPE_BITFLAGS,
	ANIM_CONDTYPE_VALUE,
	NUM_ANIM_CONDTYPES,
} animScriptConditionTypes_t;

typedef enum animScriptMountedType_t {
	MOUNTED_UNUSED,
	MOUNTED_MG42,
} animScriptMountedType_t;

typedef enum animScriptWeaponPosition_t {
	WEAPON_POSITION_HIP,
	WEAPON_POSITION_ADS,
} animScriptWeaponPosition_t;

typedef enum animScriptStrafing_t {
	STRAFING_NOT,
	STRAFING_LEFT,
	STRAFING_RIGHT,
} animScriptStrafing_t;

typedef struct animStringItem_t {
	const char *string;
	int hash;
} animStringItem_t;

typedef struct animation_s {
	char name[64];
	int initialLerp;                // msec to get to first frame
	int moveSpeed;
	//
	// derived
	//
	int duration;
	int nameHash;
	int flags;
	int movetype;                   // bit set of scriptAnimMoveTypes_t
	int noteType;
} animation_t;

// animation_t->flags
#define ANIMFL_LADDER           0x002
#define ANIMFL_TURRET           0x004
#define ANIMFL_FIRING           0x008
#define ANIMFL_STRAFELEFT       0x010
#define ANIMFL_STRAFERIGHT      0x020
#define ANIMFL_DEATH            0x040
#define ANIMFL_LOOPED           0x080

// flip the togglebit every time an animation
// changes so a restart of the same anim can be detected
#define ANIM_TOGGLEBIT          0x200

typedef struct animScriptCondition_t {
	int index;      // reference into the table of possible conditionals
	int value[2];       // can store anything from weapon bits, to position enums, etc
} animScriptCondition_t;

typedef struct animScriptCommand_t {
	short bodyPart[2];      // play this animation on legs/torso/both
	short animIndex[2];     // animation index in our list of animations
	short animDuration[2];
	int soundIndex;
} animScriptCommand_t;

typedef struct animScriptItem_t {
	int numConditions;
	animScriptCondition_t conditions[NUM_ANIM_CONDITIONS];
	int numCommands;
	animScriptCommand_t commands[MAX_ANIMSCRIPT_ANIMCOMMANDS];
} animScriptItem_t;

typedef struct animScript_t {
	int numItems;
	animScriptItem_t *items[MAX_ANIMSCRIPT_ITEMS];   // pointers into a global list of items
} animScript_t;

// an animation the animation script names
typedef struct loadAnim_t {
	scr_anim_t anim;
	int iNameHash;
	char szAnimName[64];
} loadAnim_t;

// this is the main structure that is duplicated on the client and server
typedef struct animScriptData_t {
	animation_t animations[MAX_MODEL_ANIMATIONS];           // anim names, etc
	int numAnimations;

	// parsed from script file
	animScript_t scriptAnims[MAX_AISTATES][NUM_ANIM_MOVETYPES];             // locomotive anims, etc
	animScript_t scriptCannedAnims[MAX_AISTATES][NUM_ANIM_MOVETYPES];       // played randomly
	animScript_t scriptStateChange[MAX_AISTATES][MAX_AISTATES];             // state change events
	animScript_t scriptEvents[NUM_ANIM_EVENTTYPES];                         // events that trigger special anims

	// global list of script items for this model
	animScriptItem_t scriptItems[MAX_ANIMSCRIPT_ITEMS_PER_MODEL];
	int numScriptItems;

	XAnim *animTree;
	scr_anim_t torsoAnim;
	scr_anim_t legsAnim;
	scr_anim_t turningAnim;
	//
	// pointers to functions from the owning module
	//
	int ( *soundIndex )( const char *name );
	void ( *playSound )( int clientNum, const char *name );
} animScriptData_t;

// one animation slot (legs or torso) of a clientInfo_t
typedef struct lerpFrame_t {
	float yawAngle;
	qboolean yawing;
	float pitchAngle;
	qboolean pitching;
	int animationNumber;            // may include ANIM_TOGGLEBIT
	animation_t *animation;
	int animationTime;              // blend time in msec
	vec3_t oldFramePos;
	float animSpeedScale;
	int oldFrameSnapshotTime;
} lerpFrame_t;

// bone controller angles, set by BG_Player_DoControllers
typedef struct clientControllers_t {
	vec3_t angles[6];
	vec3_t tag_origin_angles;
	vec3_t tag_origin_offset;
} clientControllers_t;

// per-client animation and model info, shared by the game and cgame
typedef struct clientInfo_t {
	qboolean infoValid;
	qboolean nextValid;                             // present in the newest snapshot
	int clientNum;
	char name[32];
	team_t team;
	team_t oldteam;                                 // team before the latest snapshot
	int score;
	int location;
	int health;
	char model[64];
	char attachModelNames[MAX_ATTACHED_MODELS][64];
	char attachTagNames[MAX_ATTACHED_MODELS][64];
	lerpFrame_t legs;
	lerpFrame_t torso;
	float lerpMoveDir;
	float lerpLean;
	vec3_t playerAngles;
	int leftHandGun;
	int dobjDirty;                                  // rebuild the DObj
	clientControllers_t control;
	int clientConditions[NUM_ANIM_CONDITIONS][2];
	int stanceTransitionTime;                       // blend out of a crouch/prone change until then
	XAnimTree *pXAnimTree;                          // kept across ClientConnect
	int iDObjWeapon;                                // weapon the DObj was built for
} clientInfo_t;

// animation data shared by the bg code
typedef struct {
	animScriptData_t animScriptData;
	XAnim *animTree;
	scr_anim_t rootAnim, torsoAnim, legsAnim, turningAnim;
	clientInfo_t clientinfo[MAX_CLIENTS];
} bgs_t;
extern bgs_t bgs;

// animation clock
typedef struct {
	int time;
	int latestSnapshotTime;
	int frametime;
} bgGameClock_t;
extern bgGameClock_t bg;

// what BG_CalculateWeaponAngles and BG_CalculateViewAngles work from
typedef struct weaponState_t {
	playerState_t *ps;
	float xyspeed;
	float frametime;
	vec3_t vLastMoveAng;
	float fLastIdleFactor;
	int time;
	int damageTime;
	float v_dmg_pitch;
	float v_dmg_roll;
	vec3_t vGunOffset;
	vec3_t vGunSpeed;
	vec3_t swayAngles;
} weaponState_t;

typedef struct viewState_t {
	playerState_t *ps;
	int damageTime;
	int time;
	float v_dmg_pitch;
	float v_dmg_roll;
	float xyspeed;
} viewState_t;

//
// bg_animation.c
//
#ifdef CGAMEDLL
void        BG_Player_DoControllers( DObj *obj, const entityState_t *es, int *partBits,
									 clientInfo_t *ci );
void        BG_UpdatePlayerDObj( DObj *obj, entityState_t *es, clientInfo_t *ci );
void        BG_PlayerAnimation( DObj *obj, entityState_t *es,
                                clientInfo_t *ci );
#else
struct gentity_s;
void        BG_Player_DoControllers( struct gentity_s *ent, const entityState_t *es,
									 int *partBits, clientInfo_t *ci );
void        BG_UpdatePlayerDObj( struct gentity_s *ent, entityState_t *es,
								 clientInfo_t *ci );
void        BG_PlayerAnimation( struct gentity_s *ent, entityState_t *es,
                                clientInfo_t *ci );
#endif

// anims is the animation list to fill in, NULL when parsing the script again
void        BG_AnimParseAnimScript( animScriptData_t *scriptData, loadAnim_t *anims, int *numAnims );
int         BG_AnimScriptAnimation( playerState_t *ps, aistateEnum_t state,
                                    scriptAnimMoveTypes_t movetype, qboolean isContinue );
int         BG_AnimScriptEvent( playerState_t *ps, scriptAnimEventTypes_t event,
                                qboolean isContinue, qboolean force );

//
// q_shared.c
//
qboolean    ParseConfigStringToStruct( const cspField_t *fields, void *structBase, int numFields,
									   const char *s, int numCustomTypes,
									   qboolean ( *customHandler )( void *base, const char *value, int type ),
									   void ( *vectorHandler )( void *dest, const char *value ) );

//
// bg_misc.c
//
void        BG_AddPredictableEventToPlayerstate( int newEvent, int eventParm,
                                                 playerState_t *ps );
void        BG_EvaluateTrajectory( const trajectory_t *tr, int atTime, vec3_t result );
void        BG_EvaluateTrajectoryDelta( const trajectory_t *tr, int atTime, vec3_t result );
void        BG_PlayerStateToEntityState( playerState_t *ps, entityState_t *s,
                                         qboolean snap );
void        BG_PlayerStateToEntityStateExtrapolate( playerState_t *ps, entityState_t *s,
                                                    int time, qboolean snap );
int         BG_CheckProneValid( int clientNum, const vec3_t origin, float radius, float height,
                                float yaw, float *groundOffset, float *pitchDown, float *pitchUp,
                                qboolean skipInitialTrace, qboolean allowFallback,
                                const vec3_t groundNormal,
                                void ( *traceFunc )( trace_t *, const vec3_t, const vec3_t, const vec3_t, const vec3_t, int, int ),
                                void ( *traceDownFunc )( trace_t *, const vec3_t, const vec3_t, const vec3_t, const vec3_t, int, int ),
                                qboolean useAltContentMask, float proneFeetDist );
int         BG_CheckProne( int clientNum, const vec3_t origin, float radius, float height,
                           float yaw, float *groundOffset, float *pitchDown, float *pitchUp,
                           qboolean skipInitialTrace, qboolean allowFallback,
                           const vec3_t groundNormal,
                           void ( *traceFunc )( trace_t *, const vec3_t, const vec3_t, const vec3_t, const vec3_t, int, int ),
                           void ( *traceDownFunc )( trace_t *, const vec3_t, const vec3_t, const vec3_t, const vec3_t, int, int ),
                           qboolean useAltContentMask, float proneFeetDist );

//
// bg_weapon.c
//
extern int bg_ammoTypeMax[MAX_WEAPONS];
extern int bg_ammoClipSizes[MAX_WEAPONS];
extern const char *bg_weaponSlotNames[WEAPSLOT_NUM];

qboolean    BG_GivePlayerWeapon( playerState_t *ps, int weapon );
int         BG_TakePlayerWeapon( playerState_t *ps, int weapon );
int         BG_IsPlayerWeaponInSlot( const playerState_t *ps, int weapon, qboolean includeAltWeapons );
int         BG_GetEmptySlotForWeapon( const playerState_t *ps, int weapon );
int         BG_GetStackSlotForWeapon( const playerState_t *ps, int weapon, int preferredSlot );
int         BG_GetMaxPickupableAmmo( const playerState_t *ps, int weapon );
double      BG_GetMinSpreadForWeapon( const playerState_t *ps, int weaponIndex, int time );
void        BG_WeaponFireRecoil( const playerState_t *ps, vec3_t vGunSpeed, vec3_t kickAVel );
float       BG_GetVerticalBobFactor( const playerState_t *ps, float phase, float amplitude, float maxAmplitude );
float       BG_GetHorizontalBobFactor( const playerState_t *ps, float phase, float amplitude, float maxAmplitude );

#endif /* __BG_PUBLIC_H__ */
