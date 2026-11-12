// g_scr_vehicle.cpp -- script_vehicle: the tanks, trucks and guns a level script drives
// along vehicle node paths, or that the player climbs into and drives

#include "g_local.h"

#define VectorCompare( a,b )        ( (a)[0]==(b)[0] && (a)[1]==(b)[1] && (a)[2]==(b)[2] )

#define UPS_TO_MPH                  ( 1.0f / MPH_TO_UPS )

#define ET_VEHICLE_COLLMAP          16

#define VEH_CONTENTS                0x00002080
#define VEH_CONTENTS_USABLE         0x00202080      // spawnflag 1: the player can use it
#define VEH_COLLMAP_CONTENTS        0x00800000
#define VEH_COLLMAP_CONTENTS_USABLE 0x00a00000
#define VEH_USABLE_CONTENTS         0x00200000
#define VEH_CLIPMASK                0x00810211
#define VEH_WHEEL_MASK              0x00000211
#define VEH_PLAYER_WHEEL_MASK       0x00010211
#define VEH_SHOT_MASK               0x0280e091

// ps.eFlags of the driver
#define EF_VEHICLE_STEER_VIEW       0x00040000      // the vehicle doesn't turn with the view
#define EF_VEHICLE_POPOUT           0x00080000      // standing up out of the hatch

// the level fields the compass uses
#define level_drawCompassFriendlies ( level.bDrawCompassFriendlies )
#define level_compassIndex          ( level.actorInfoIndex )
#define level_compassTankValid      ( level.compassTankValid )

// vehicles/ file field types
#define VFT_STRING                  0               // copied by VEH_Strcpy
#define VFT_QBOOLEAN                5
#define VFT_FLOAT                   6
#define VFT_TYPE                    8               // vehicleType_t, VEH_ParseSpecificField
#define VFT_NUM                     9

#define VIOFS( x )                  ( (int)&( ( (vehicle_info_t *)0 )->x ) )

void        CMD_VEH_AttachPath( unsigned int entref );
void        CMD_VEH_StartPath( unsigned int entref );
void        CMD_VEH_SetSwitchNode( unsigned int entref );
void        CMD_VEH_SetWaitNode( unsigned int entref );
void        CMD_VEH_SetWaitSpeed( unsigned int entref );
void        CMD_VEH_SetSpeed( unsigned int entref );
void        CMD_VEH_ResumeSpeed( unsigned int entref );
void        CMD_VEH_JoltBody( unsigned int entref );
void        CMD_VEH_FreeVehicle( unsigned int entref );
void        CMD_VEH_GetWheelSurface( unsigned int entref );
void        CMD_VEH_GetSpeedMPH( unsigned int entref );
void        CMD_VEH_GetVehicleOwner( unsigned int entref );
void        CMD_VEH_StartEngineSound( unsigned int entref );
void        CMD_VEH_StopEngineSound( unsigned int entref );
void        CMD_VEH_MakeVehicleUsable( unsigned int entref );
void        CMD_VEH_MakeVehicleUnusable( unsigned int entref );
void        CMD_VEH_AddVehicleToCompass( unsigned int entref );
void        CMD_VEH_RemoveVehicleFromCompass( unsigned int entref );
void        CMD_VEH_SetTurretTargetVec( unsigned int entref );
void        CMD_VEH_SetTurretTargetEnt( unsigned int entref );
void        CMD_VEH_ClearTurretTarget( unsigned int entref );
void        CMD_VEH_FireTurret( unsigned int entref );
void        CMD_VEH_IsTurretReady( unsigned int entref );

static const char *s_vehicleTypeNames[VEH_NUM_TYPES] = {
	"4 wheel",
	"tank",
	"plane",
	"boat",
	"artillery"
};

static const char *s_wheelTags[VEH_MAX_WHEELS] = {
	"tag_wheel_front_left",
	"tag_wheel_front_right",
	"tag_wheel_back_left",
	"tag_wheel_back_right",
	"tag_wheel_middle_left",
	"tag_wheel_middle_right"
};

static const char *s_flashTags[VEH_MAX_FLASH_TAGS] = {
	"tag_flash",
	"tag_flash_11",
	"tag_flash_2",
	"tag_flash_22"
};

static const BuiltinMethodDef scriptVehicleMethods[] = {
	{ "attachpath",                 CMD_VEH_AttachPath },
	{ "startpath",                  CMD_VEH_StartPath },
	{ "setswitchnode",              CMD_VEH_SetSwitchNode },
	{ "setwaitnode",                CMD_VEH_SetWaitNode },
	{ "setwaitspeed",               CMD_VEH_SetWaitSpeed },
	{ "setspeed",                   CMD_VEH_SetSpeed },
	{ "resumespeed",                CMD_VEH_ResumeSpeed },
	{ "joltbody",                   CMD_VEH_JoltBody },
	{ "freevehicle",                CMD_VEH_FreeVehicle },
	{ "getwheelsurface",            CMD_VEH_GetWheelSurface },
	{ "getspeedmph",                CMD_VEH_GetSpeedMPH },
	{ "getvehicleowner",            CMD_VEH_GetVehicleOwner },
	{ "startenginesound",           CMD_VEH_StartEngineSound },
	{ "stopenginesound",            CMD_VEH_StopEngineSound },
	{ "makevehicleusable",          CMD_VEH_MakeVehicleUsable },
	{ "makevehicleunusable",        CMD_VEH_MakeVehicleUnusable },
	{ "addvehicletocompass",        CMD_VEH_AddVehicleToCompass },
	{ "removevehiclefromcompass",   CMD_VEH_RemoveVehicleFromCompass },
	{ "setturrettargetvec",         CMD_VEH_SetTurretTargetVec },
	{ "setturrettargetent",         CMD_VEH_SetTurretTargetEnt },
	{ "clearturrettarget",          CMD_VEH_ClearTurretTarget },
	{ "fireturret",                 CMD_VEH_FireTurret },
	{ "isturretready",              CMD_VEH_IsTurretReady }
};

static cspField_t s_vehicleFields[] = {
	{ "type",                   VIOFS( type ),                  VFT_TYPE },
	{ "steerWheels",            VIOFS( steerWheels ),           VFT_QBOOLEAN },
	{ "texureScroll",           VIOFS( texureScroll ),          VFT_QBOOLEAN },
	{ "quadBarrel",             VIOFS( quadBarrel ),            VFT_QBOOLEAN },
	{ "bulletDamage",           VIOFS( bulletDamage ),          VFT_QBOOLEAN },
	{ "grenadeDamage",          VIOFS( grenadeDamage ),         VFT_QBOOLEAN },
	{ "projectileDamage",       VIOFS( projectileDamage ),      VFT_QBOOLEAN },
	{ "texureScrollScale",      VIOFS( texureScrollScale ),     VFT_FLOAT },
	{ "maxSpeed",               VIOFS( maxSpeed ),              VFT_FLOAT },
	{ "accel",                  VIOFS( accel ),                 VFT_FLOAT },
	{ "rotRate",                VIOFS( rotRate ),               VFT_FLOAT },
	{ "rotAccel",               VIOFS( rotAccel ),              VFT_FLOAT },
	{ "collisionDamage",        VIOFS( collisionDamage ),       VFT_FLOAT },
	{ "collisionSpeed",         VIOFS( collisionSpeed ),        VFT_FLOAT },
	{ "suspensionTravel",       VIOFS( suspensionTravel ),      VFT_FLOAT },
	{ "maxBodyPitch",           VIOFS( maxBodyPitch ),          VFT_FLOAT },
	{ "maxBodyRoll",            VIOFS( maxBodyRoll ),           VFT_FLOAT },
	{ "turretWeapon",           VIOFS( turretWeapon ),          VFT_STRING },
	{ "turretHorizSpanLeft",    VIOFS( turretHorizSpanLeft ),   VFT_FLOAT },
	{ "turretHorizSpanRight",   VIOFS( turretHorizSpanRight ),  VFT_FLOAT },
	{ "turretVertSpanUp",       VIOFS( turretVertSpanUp ),      VFT_FLOAT },
	{ "turretVertSpanDown",     VIOFS( turretVertSpanDown ),    VFT_FLOAT },
	{ "turretRotRate",          VIOFS( turretRotRate ),         VFT_FLOAT },
	{ "lowIdleSnd",             VIOFS( sndNames[0] ),           VFT_STRING },
	{ "highIdleSnd",            VIOFS( sndNames[1] ),           VFT_STRING },
	{ "lowEngineSnd",           VIOFS( sndNames[2] ),           VFT_STRING },
	{ "highEngineSnd",          VIOFS( sndNames[3] ),           VFT_STRING },
	{ "turretSpinSnd",          VIOFS( sndNames[4] ),           VFT_STRING },
	{ "turretStopSnd",          VIOFS( sndNames[5] ),           VFT_STRING },
	{ "engineSndSpeed",         VIOFS( engineSndSpeed ),        VFT_FLOAT }
};

// the box a driven vehicle moves as
extern const int vehicleStepHeight;
const int vehicleStepHeight = 30;
static const vec3_t s_vehicleMins = { -75, -75, 0 };
static const vec3_t s_vehicleMaxs = { 75, 75, 150 };

// a path vehicle backs up out of this box around a driven one
static const vec3_t s_vehicleVerifyMins = { -125, -125, -25 };
static const vec3_t s_vehicleVerifyMaxs = { 125, 125, 175 };

// the nudges VEH_CorrectAllSolid tries
static const vec3_t s_correctSolidOffsets[26] = {
	{ 0, 0, 1 }, { -1, 0, 1 }, { 0, -1, 1 }, { 1, 0, 1 }, { 0, 1, 1 },
	{ -1, 0, 0 }, { 0, -1, 0 }, { 1, 0, 0 }, { 0, 1, 0 },
	{ 0, 0, -1 }, { -1, 0, -1 }, { 0, -1, -1 }, { 1, 0, -1 }, { 0, 1, -1 },
	{ -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 },
	{ -1, -1, 0 }, { 1, -1, 0 }, { 1, 1, 0 }, { -1, 1, 0 },
	{ -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 }
};

// the move a driven vehicle is making, like pml for the player
typedef struct {
	trace_t groundTrace;
	qboolean groundPlane;
	qboolean walking;
} vehiclePml_t;

static vehiclePml_t s_vehPml;

// where a path vehicle was before this frame, for VEH_VerifyPosition
static vehicle_pathpos_t s_backupPathPos;
static vehicle_physic_t s_backupPhys;

static vehicle_info_t s_vehicleInfo[MAX_VEHICLE_INFO];
static scr_vehicle_t s_vehicles[MAX_VEHICLES];
static short s_numVehicleInfo;

// G_VehicleClientThink is running the driven vehicles
static qboolean s_inClientThink;

void VEH_Strcpy( void *dest, const char *src ) {
	strcpy( (char *)dest, src );
}

void VEH_DebugLine( const vec3_t start, const vec3_t end, float r, float g, float b ) {
	vec4_t color;

	color[0] = r;
	color[1] = g;
	color[2] = b;
	color[3] = 1.0f;
	G_DebugLine( start, end, color, 1, 0 );
}

void VEH_DebugBox( const vec3_t origin, float size, float r, float g, float b ) {
	float half;
	vec4_t color;
	vec3_t maxs;
	vec3_t mins;

	half = size * 0.5f;
	color[0] = r;
	color[1] = g;
	color[2] = b;
	color[3] = 1.0f;
	maxs[0] = origin[0] + half;
	maxs[1] = origin[1] + half;
	maxs[2] = origin[2] + half;
	mins[0] = origin[0] - half;
	mins[1] = origin[1] - half;
	mins[2] = origin[2] - half;
	G_DebugBox( maxs, mins, color, 1, 0 );
}

void VEH_DebugCapsule( const vec3_t origin, float radius, float height, float r, float g, float b ) {
	vec3_t top;
	vec4_t color;

	color[0] = r;
	color[1] = g;
	color[2] = b;
	color[3] = 1.0f;
	VectorCopy( origin, top );
	top[2] += height;
	G_DebugCircle( origin, qtrue, radius, color, 1, 0 );
	G_DebugCircle( top, qtrue, radius, color, 1, 0 );
}

qboolean VEH_ParseSpecificField( void *base, const char *value, int type ) {
	int i;

	switch ( type ) {
	case VFT_TYPE:
		for ( i = 0 ; i < VEH_NUM_TYPES ; i++ ) {
			if ( !stricmp( value, s_vehicleTypeNames[i] ) ) {
				( (vehicle_info_t *)base )->type = i;
				break;
			}
		}

		if ( i == VEH_NUM_TYPES ) {
			Com_Error( ERR_DROP, "\x15" "Unknown vehicle type [s]\n", value );
		}
		return qtrue;

	default:
		Com_Error( ERR_DROP, "\x15" "Bad vehicle field type %i\n", type );
		return qfalse;
	}
}

gentity_t *VEH_GetEntity( int entnum ) {
	gentity_t *ent;

	ent = NULL;
	if ( entnum < MAX_GENTITIES ) {
		ent = &g_entities[entnum];
		if ( ent->classname != scr_const.script_vehicle ) {
			Scr_Error( va( "entity %i is not a script_vehicle\n", entnum ) );
		}
		if ( !ent->scr_vehicle ) {
			Scr_Error( va( "entity %i doesn't have a script_vehicle\n", entnum ) );
		}
	} else {
		Scr_Error( va( "i is not a valid entity number\n", entnum ) );
	}

	return ent;
}

short VEH_GetVehicleInfo( const char *name ) {
	short i;

	if ( !name || !name[0] ) {
		return -1;
	}

	for ( i = 0 ; i < s_numVehicleInfo ; i++ ) {
		if ( !stricmp( name, s_vehicleInfo[i].name ) ) {
			return i;
		}
	}

	return -1;
}

gentity_t *VEH_GetCollMap( const char *modelName ) {
	gentity_t *ent;
	int i;

	for ( i = 0 ; i < level.num_entities ; i++ ) {
		ent = &g_entities[i];
		if ( !ent->inuse ) {
			continue;
		}
		if ( ent->classname != scr_const.script_vehicle_collmap ) {
			continue;
		}
		if ( !stricmp( SL_ConvertToString( ent->targetname ), modelName ) ) {
			return ent;
		}
	}

	return NULL;
}

void VEH_GetWheelOrigin( gentity_t *ent, int wheel, vec3_t origin ) {
	float *mat;

	mat = G_DObjGetLocalTagMatrix( ent, s_wheelTags[wheel] );
	if ( !mat ) {
		Com_Error( ERR_DROP, "\x15" "Script vehicle [%s] needs [%s]\n",
				   SL_ConvertToString( ent->targetname ), s_wheelTags[wheel] );
	}

	VectorCopy( mat + 12, origin );

	// keep the wheels of a driven vehicle inside its box
	if ( ent->active == 2 ) {
		if ( origin[0] * origin[0] + origin[1] * origin[1] + origin[2] * origin[2]
			 > s_vehicleMaxs[0] * s_vehicleMaxs[0] ) {
			VectorNormalize( origin );
			VectorScale( origin, s_vehicleMaxs[0] - 2.0f, origin );
		}
	}
}

/*
================
VEH_LerpValue

Moves current toward target at rate per second.
================
*/
float VEH_LerpValue( float target, float current, float rate ) {
	float diff;
	float step;

	diff = target - current;
	if ( diff > 0 ) {
		step = rate * 0.05f;
	} else {
		step = rate * -0.05f;
	}

	if ( fabs( diff ) > 0.001f ) {
		if ( fabs( diff ) < fabs( step ) ) {
			return target;
		}
		return current + step;
	}

	return target;
}

/*
================
VEH_TrackValue

Moves current toward target, rate times the distance left per second.
================
*/
float VEH_TrackValue( float target, float current, float rate ) {
	float diff;
	float step;

	diff = target - current;
	step = rate * diff * 0.05f;

	if ( fabs( diff ) > 0.001f ) {
		if ( fabs( diff ) < fabs( step ) ) {
			return target;
		}
		return current + step;
	}

	return target;
}

float VEH_LerpAngle( float target, float current, float rate ) {
	float value;

	while ( target - current > 180 ) {
		target -= 360;
	}
	while ( target - current < -180 ) {
		target += 360;
	}

	value = VEH_LerpValue( target, current, rate );
	return AngleNormalize180( value );
}

float VEH_TrackAngle( float target, float current, float rate ) {
	while ( target - current > 180 ) {
		target -= 360;
	}
	while ( target - current < -180 ) {
		target += 360;
	}

	return AngleNormalize180( VEH_TrackValue( target, current, rate ) );
}

/*
================
VEH_SetPosition

Moves the entity and its sound blend entities.
================
*/
void VEH_SetPosition( gentity_t *ent, const vec3_t origin, const vec3_t vel, const vec3_t angles ) {
	scr_vehicle_t *vehicle;
	gentity_t *sndEnt;

	vehicle = ent->scr_vehicle;

	if ( VectorCompare( ent->r.currentOrigin, origin ) && VectorCompare( ent->s.pos.trBase, origin )
		 && VectorCompare( ent->r.currentAngles, angles ) && VectorCompare( ent->s.apos.trBase, angles ) ) {
		return;
	}

	G_SetOrigin( ent, origin );
	G_SetAngle( ent, angles );
	ent->s.pos.trType = TR_INTERPOLATE;
	ent->s.apos.trType = TR_INTERPOLATE;
	trap_LinkEntity( ent );

	if ( vehicle->idleSndEnt != ENTITYNUM_NONE ) {
		sndEnt = &g_entities[vehicle->idleSndEnt];
		G_SetOrigin( sndEnt, origin );
		G_SetAngle( sndEnt, angles );
		sndEnt->s.pos.trType = TR_INTERPOLATE;
		sndEnt->s.apos.trType = TR_INTERPOLATE;
		trap_LinkEntity( sndEnt );
	}

	if ( vehicle->engineSndEnt != ENTITYNUM_NONE ) {
		sndEnt = &g_entities[vehicle->engineSndEnt];
		G_SetOrigin( sndEnt, origin );
		G_SetAngle( sndEnt, angles );
		sndEnt->s.pos.trType = TR_INTERPOLATE;
		sndEnt->s.apos.trType = TR_INTERPOLATE;
		trap_LinkEntity( sndEnt );
	}
}

void VEH_InitEntity( gentity_t *ent, scr_vehicle_t *vehicle, short infoIdx ) {
	vehicle_info_t *info;

	info = &s_vehicleInfo[infoIdx];

	ent->think = THINK_SCR_VEHICLE_INIT;
	ent->pain = PAIN_SCR_VEHICLE;
	ent->die = DIE_SCR_VEHICLE;
	ent->touch = TOUCH_SCR_VEHICLE;
	ent->use = USE_SCR_VEHICLE;
	ent->controller = CONTROLLER_SCR_VEHICLE;
	ent->entinfo = ENTINFO_MISC;
	ent->r.svFlags = SVF_USE_MODEL_BOUNDS;
	ent->r.contents = VEH_CONTENTS;
	if ( ent->spawnflags & 1 ) {
		ent->r.contents = VEH_CONTENTS_USABLE;
	}
	ent->s.eType = ET_VEHICLE;
	ent->s.eFlags = 0;
	ent->s.pos.trType = TR_INTERPOLATE;
	ent->s.apos.trType = TR_INTERPOLATE;
	ent->s.time = 0;
	ent->s.time2 = 0;
	ent->s.loopSound = 0;
	ent->s.weapon = BG_GetWeaponIndexForName( info->turretWeapon );
	ent->scr_vehicle = vehicle;
	ent->s.leanf = 0;
	VectorClear( ent->s.origin2 );
	VectorClear( ent->s.angles2 );
	ent->nextthink = level.time + 50;
	ent->takedamage = qtrue;
	ent->speed = 0;
	ent->active = 0;
	ent->clipmask = VEH_CLIPMASK;
	ent->flags |= FL_DYNAMICPATH;

	G_DObjUpdate( ent );
	trap_DObjGetBounds( ent, ent->r.mins, ent->r.maxs );
	trap_LinkEntity( ent );

	if ( !level.initializing && !itemRegistered[ent->s.weapon] ) {
		Scr_Error( va( "vehicle '%s' not precached", info->name ) );
	}
	RegisterItem( ent->s.weapon, qtrue );
}

void VEH_InitPhysics( gentity_t *ent ) {
	vehicle_physic_t *phys;
	int i;

	phys = &ent->scr_vehicle->phys;
	VectorCopy( ent->r.currentOrigin, phys->origin );
	VectorCopy( ent->r.currentOrigin, phys->prevOrigin );
	VectorCopy( ent->r.currentAngles, phys->angles );
	VectorCopy( ent->r.currentAngles, phys->prevAngles );
	VectorClear( phys->vel );
	VectorClear( phys->localVel );
	VectorClear( phys->rotVel );

	for ( i = 0 ; i < VEH_MAX_WHEELS ; i++ ) {
		phys->wheelZVel[i] = 0;
		phys->wheelZPos[i] = 0;
		phys->wheelSurfType[i] = 0;
	}
}

void VEH_InitVehicle( scr_vehicle_t *vehicle, gentity_t *ent, short infoIdx ) {
	vehicle_info_t *info;

	info = &s_vehicleInfo[infoIdx];

	G_VehInitPathPos( &vehicle->pathPos );
	VEH_InitPhysics( ent );

	vehicle->entNum = ent->s.number;
	vehicle->infoIdx = infoIdx;
	vehicle->waitNode = -1;
	vehicle->waitSpeed = -1;
	vehicle->fireTime = 0;
	vehicle->altBarrel = qfalse;
	vehicle->turretState = VEH_TURRET_STILL;
	vehicle->onCompass = qfalse;
	vehicle->barrelLength = 0;
	vehicle->turretBlocked = qfalse;
	vehicle->speedMode = VEH_SPEED_PATH;
	vehicle->targetSpeed = 0;
	vehicle->speedAccel = 0;
	vehicle->pathTime = 0;
	vehicle->hasTarget = qfalse;
	vehicle->targetEnt = ENTITYNUM_NONE;
	vehicle->targetOrigin[0] = 0;
	vehicle->targetOrigin[1] = 0;
	vehicle->targetOrigin[2] = 0;
	vehicle->targetOffset[0] = 0;
	vehicle->targetOffset[1] = 0;
	vehicle->targetOffset[2] = 0;
	vehicle->joltDir[0] = 0;
	vehicle->joltDir[1] = 0;
	vehicle->joltTime = 0;
	vehicle->joltWave = 0;
	vehicle->joltSpeed = 0;
	vehicle->joltDecel = 0;
	vehicle->engineSndOn = qtrue;
	vehicle->idleSndEnt = ENTITYNUM_NONE;
	vehicle->engineSndEnt = ENTITYNUM_NONE;
	vehicle->idleSndLerp = 0;
	vehicle->engineSndLerp = 0;
	vehicle->targetBlocked = qfalse;

	if ( info->sndIndices[0] && info->sndIndices[1] ) {
		vehicle->idleSndEnt = G_SpawnSoundBlend()->s.number;
	}
	if ( info->sndIndices[2] && info->sndIndices[3] ) {
		vehicle->engineSndEnt = G_SpawnSoundBlend()->s.number;
	}

	VEH_SetPosition( ent, ent->r.currentOrigin, vec3_origin, ent->r.currentAngles );
}

/*
================
VEH_SetupCollmap

The vehicle collides with the brush model of the script_vehicle_collmap
targetnamed after its model.
================
*/
void VEH_SetupCollmap( gentity_t *ent ) {
	gentity_t *collmap;

	collmap = VEH_GetCollMap( G_ModelName( ent->model ) );
	if ( !collmap ) {
		return;
	}

	if ( !collmap->s.index ) {
		Com_Printf( "WARNING: Cannot use empty vehicle collmap for [%s]\n", G_ModelName( ent->model ) );
		return;
	}

	ent->s.index = collmap->s.index;
	trap_SetBrushModel( ent );
	ent->r.contents = VEH_COLLMAP_CONTENTS;
	if ( ent->spawnflags & 1 ) {
		ent->r.contents = VEH_COLLMAP_CONTENTS_USABLE;
	}
}

/*
================
VEH_JoltBody

Rocks the body away from dir; speedFrac and decel limit the speed while it rocks.
================
*/
void VEH_JoltBody( gentity_t *ent, const vec3_t dir, float intensity, float speedFrac, float decel ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	vec3_t axis[3];

	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];

	intensity = ( intensity < 0 ) ? 0 : ( ( intensity > 1.0f ) ? 1.0f : intensity );

	AnglesToAxis( vehicle->phys.angles, axis );

	vehicle->joltDir[0] = ( ( dir[0] * axis[0][0] ) + dir[2] * axis[0][2] ) + dir[1] * axis[0][1];
	vehicle->joltDir[1] = -( ( ( dir[0] * axis[1][0] ) + dir[2] * axis[1][2] ) + dir[1] * axis[1][1] );
	vehicle->joltTime = 1.0f;
	vehicle->joltWave = 0;
	VectorNormalize2D( vehicle->joltDir );
	vehicle->joltDir[0] *= info->maxBodyPitch * intensity;
	vehicle->joltDir[1] *= info->maxBodyRoll * intensity;
	vehicle->joltSpeed = ent->speed * speedFrac;
	vehicle->joltDecel = decel;
}

/*
================
VEH_CalcAccel

The acceleration the driver's move asks for, in the vehicle frame.
================
*/
void VEH_CalcAccel( gentity_t *ent, const signed char *move, vec3_t accel, vec3_t rotAccel ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	vehicle_physic_t *phys;
	vec3_t targetVel;
	float maxSpeed;
	float maxAccel;
	float rot;
	int i;

	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	phys = &vehicle->phys;

	if ( vehicle->joltTime > 0.0 ) {
		maxSpeed = vehicle->joltSpeed;
		maxAccel = vehicle->joltDecel;
	} else {
		maxSpeed = info->maxSpeed;
		maxAccel = info->accel;
	}

	if ( move[0] > 0 ) {
		targetVel[0] = phys->localVel[0] + maxAccel * 0.05f;
	} else if ( move[0] < 0 ) {
		targetVel[0] = phys->localVel[0] - maxAccel * 0.05f;
	} else {
		targetVel[0] = 0;
	}
	targetVel[1] = 0;
	targetVel[2] = phys->localVel[2];

	for ( i = 0 ; i < 3 ; i++ ) {
		targetVel[i] = ( targetVel[i] < -maxSpeed ) ? -maxSpeed : ( ( targetVel[i] > maxSpeed ) ? maxSpeed : targetVel[i] );
		accel[i] = ( targetVel[i] - phys->localVel[i] ) * 20.0f;
		accel[i] = ( accel[i] < -maxAccel ) ? -maxAccel : ( ( accel[i] > maxAccel ) ? maxAccel : accel[i] );
	}

	if ( move[2] > 0 ) {
		// turn toward where the driver looks
		rot = AngleSubtract( g_entities[ent->r.ownerNum].client->ps.viewangles[YAW],
							 phys->prevAngles[YAW] ) * 20.0f;
		rot = ( rot < -info->rotRate ) ? -info->rotRate : ( ( rot > info->rotRate ) ? info->rotRate : rot );
		rotAccel[YAW] = ( rot - phys->rotVel[YAW] ) * 20.0f;
	} else {
		if ( move[1] < 0 ) {
			rot = phys->rotVel[YAW] + info->rotAccel * 0.05f;
		} else if ( move[1] > 0 ) {
			rot = phys->rotVel[YAW] - info->rotAccel * 0.05f;
		} else {
			rot = 0;
		}
		rot = ( rot < -info->rotRate ) ? -info->rotRate : ( ( rot > info->rotRate ) ? info->rotRate : rot );
		rotAccel[YAW] = ( rot - phys->rotVel[YAW] ) * 20.0f;
		rotAccel[YAW] = ( rotAccel[YAW] < -info->rotAccel ) ? -info->rotAccel
						: ( ( rotAccel[YAW] > info->rotAccel ) ? info->rotAccel : rotAccel[YAW] );
	}

	rotAccel[PITCH] = ( 0 - phys->rotVel[PITCH] ) * 20.0f;
	rotAccel[PITCH] = ( rotAccel[PITCH] < -info->rotAccel ) ? -info->rotAccel
					  : ( ( rotAccel[PITCH] > info->rotAccel ) ? info->rotAccel : rotAccel[PITCH] );
	rotAccel[ROLL] = ( 0 - phys->rotVel[ROLL] ) * 20.0f;
	rotAccel[ROLL] = ( rotAccel[ROLL] < -info->rotAccel ) ? -info->rotAccel
					 : ( ( rotAccel[ROLL] > info->rotAccel ) ? info->rotAccel : rotAccel[ROLL] );
}

/*
================
VEH_ClipVelocity

Slide off of the impacting surface.  On walkable ground a mostly level move
keeps its horizontal speed.
================
*/
void VEH_ClipVelocity( const vec3_t in, const vec3_t normal, vec3_t out ) {
	float backoff;

	if ( normal[2] >= 0.7f && in[0] * in[0] + in[1] * in[1] >= in[2] * in[2] ) {
		out[2] = -( in[0] * normal[0] ) - normal[1] * in[1];
		out[0] = in[0] * normal[2];
		out[1] = in[1] * normal[2];
		return;
	}

	backoff = DotProduct( in, normal );

	if ( backoff < 0 ) {
		backoff *= 1.01f;
	} else {
		backoff /= 1.01f;
	}

	out[0] = in[0] - normal[0] * backoff;
	out[1] = in[1] - normal[1] * backoff;
	out[2] = in[2] - normal[2] * backoff;
}

qboolean VEH_CorrectAllSolid( gentity_t *ent, trace_t *trace ) {
	vehicle_physic_t *phys;
	vec3_t point;
	unsigned int i;

	phys = &ent->scr_vehicle->phys;

	// jitter around
	for ( i = 0 ; i < 26 ; i++ ) {
		VectorAdd( s_correctSolidOffsets[i], phys->origin, point );
		trap_TraceCapsule( trace, point, s_vehicleMins, s_vehicleMaxs, point, ent->s.number, ent->clipmask );
		if ( !trace->startsolid ) {
			VectorCopy( point, phys->origin );
			point[0] = phys->origin[0];
			point[1] = phys->origin[1];
			point[2] = phys->origin[2] - 1.0f;
			trap_TraceCapsule( trace, phys->origin, s_vehicleMins, s_vehicleMaxs, point,
							   ent->s.number, ent->clipmask );
			s_vehPml.groundTrace = *trace;
			VectorCopy( trace->endpos, phys->origin );
			return qtrue;
		}
	}

	return qfalse;
}

void VEH_GroundTrace( gentity_t *ent ) {
	vehicle_physic_t *phys;
	vec3_t start;
	vec3_t end;
	trace_t trace;

	phys = &ent->scr_vehicle->phys;

	start[0] = phys->origin[0];
	start[1] = phys->origin[1];
	start[2] = phys->origin[2] + 0.25f;
	end[0] = phys->origin[0];
	end[1] = phys->origin[1];
	end[2] = phys->origin[2] - 0.25f;
	trap_TraceCapsule( &trace, start, s_vehicleMins, s_vehicleMaxs, end, ent->s.number, ent->clipmask );
	s_vehPml.groundTrace = trace;
	s_vehPml.groundPlane = qfalse;
	s_vehPml.walking = qfalse;

	// do something corrective if the trace starts in a solid
	if ( trace.allsolid ) {
		if ( !VEH_CorrectAllSolid( ent, &trace ) ) {
			return;
		}
	}

	// if the trace didn't hit anything, we are in free fall
	if ( trace.fraction == 1.0f ) {
		return;
	}

	// check if getting thrown off the ground
	if ( phys->vel[2] > 0 && DotProduct( phys->vel, trace.normal ) > 10 ) {
		return;
	}

	// slopes that are too steep will not be considered onground
	if ( trace.normal[2] < 0.7f ) {
		s_vehPml.groundPlane = qtrue;
		return;
	}

	s_vehPml.groundPlane = qtrue;
	s_vehPml.walking = qtrue;
}

/*
================
VEH_SlideMove

Returns qtrue if the velocity was clipped in some way
================
*/
#define MAX_CLIP_PLANES 5
qboolean VEH_SlideMove( gentity_t *ent, qboolean gravity ) {
	vehicle_physic_t *phys;
	int bumpcount, numbumps;
	vec3_t dir;
	float d;
	int numplanes;
	vec3_t planes[MAX_CLIP_PLANES];
	vec3_t clipVelocity;
	int i, j, k;
	trace_t trace;
	vec3_t end;
	float time_left;
	vec3_t endVelocity;
	vec3_t endClipVelocity;

	phys = &ent->scr_vehicle->phys;
	numbumps = 4;
	time_left = 0.05f;

	if ( gravity ) {
		VectorCopy( phys->vel, endVelocity );
		endVelocity[2] -= 40.0f;
		phys->vel[2] = ( endVelocity[2] + phys->vel[2] ) * 0.5f;
		if ( s_vehPml.groundPlane ) {
			// slide along the ground plane
			VEH_ClipVelocity( phys->vel, s_vehPml.groundTrace.normal, phys->vel );
		}
	}

	// never turn against the ground plane
	if ( s_vehPml.groundPlane ) {
		numplanes = 1;
		VectorCopy( s_vehPml.groundTrace.normal, planes[0] );
	} else {
		numplanes = 0;
	}

	// never turn against original velocity
	VectorNormalize2( phys->vel, planes[numplanes] );
	numplanes++;

	for ( bumpcount = 0 ; bumpcount < numbumps ; bumpcount++ ) {

		// calculate position we are trying to move to
		VectorMA( phys->origin, time_left, phys->vel, end );

		// see if we can make it there
		trap_TraceCapsule( &trace, phys->origin, s_vehicleMins, s_vehicleMaxs, end, ent->s.number, ent->clipmask );

		if ( trace.startsolid ) {
			// entity is completely trapped in another solid
			phys->vel[2] = 0;
			return qtrue;
		}

		if ( trace.fraction > 0 ) {
			// actually covered some distance
			VectorCopy( trace.endpos, phys->origin );
		}

		if ( trace.fraction == 1 ) {
			break;      // moved the entire distance
		}

		time_left -= time_left * trace.fraction;

		if ( numplanes >= MAX_CLIP_PLANES ) {
			// this shouldn't really happen
			VectorClear( phys->vel );
			return qtrue;
		}

		//
		// if this is the same plane we hit before, nudge velocity
		// out along it, which fixes some epsilon issues with
		// non-axial planes
		//
		for ( i = 0 ; i < numplanes ; i++ ) {
			if ( ( DotProduct( trace.normal, planes[i] ) ) > 0.99f ) {
				VectorAdd( trace.normal, phys->vel, phys->vel );
				break;
			}
		}
		if ( i < numplanes ) {
			continue;
		}
		VectorCopy( trace.normal, planes[numplanes] );
		numplanes++;

		//
		// modify velocity so it parallels all of the clip planes
		//

		// find a plane that it enters
		for ( i = 0 ; i < numplanes ; i++ ) {
			if ( DotProduct( phys->vel, planes[i] ) >= 0.1f ) {
				continue;       // move doesn't interact with the plane
			}

			// slide along the plane
			VEH_ClipVelocity( phys->vel, planes[i], clipVelocity );

			// slide along the plane
			VEH_ClipVelocity( endVelocity, planes[i], endClipVelocity );

			// see if there is a second plane that the new move enters
			for ( j = 0 ; j < numplanes ; j++ ) {
				if ( j == i ) {
					continue;
				}
				if ( DotProduct( clipVelocity, planes[j] ) >= 0.1f ) {
					continue;       // move doesn't interact with the plane
				}

				// try clipping the move to the plane
				VEH_ClipVelocity( clipVelocity, planes[j], clipVelocity );
				VEH_ClipVelocity( endClipVelocity, planes[j], endClipVelocity );

				// see if it goes back into the first clip plane
				if ( DotProduct( clipVelocity, planes[i] ) >= 0 ) {
					continue;
				}

				// slide the original velocity along the crease
				CrossProduct( planes[i], planes[j], dir );
				VectorNormalize( dir );
				d = DotProduct( dir, phys->vel );
				VectorScale( dir, d, clipVelocity );

				CrossProduct( planes[i], planes[j], dir );
				VectorNormalize( dir );
				d = DotProduct( dir, endVelocity );
				VectorScale( dir, d, endClipVelocity );

				// see if there is a third plane the new move enters
				for ( k = 0 ; k < numplanes ; k++ ) {
					if ( k == i || k == j ) {
						continue;
					}
					if ( DotProduct( clipVelocity, planes[k] ) >= 0.1f ) {
						continue;       // move doesn't interact with the plane
					}

					// stop dead at a tripple plane interaction
					VectorClear( phys->vel );
					return qtrue;
				}
			}

			// if we have fixed all interactions, try another move
			VectorCopy( clipVelocity, phys->vel );
			VectorCopy( endClipVelocity, endVelocity );
			break;
		}
	}

	if ( gravity ) {
		VectorCopy( endVelocity, phys->vel );
	}

	return ( bumpcount != 0 );
}

#define STEPSIZE        18
void VEH_StepSlideMove( gentity_t *ent, qboolean gravity ) {
	vehicle_physic_t *phys;
	vec3_t start_o, start_v;
	vec3_t up, down;
	trace_t trace;

	phys = &ent->scr_vehicle->phys;

	VectorCopy( phys->origin, start_o );
	VectorCopy( phys->vel, start_v );

	if ( !VEH_SlideMove( ent, gravity ) ) {
		return;     // we got exactly where we wanted to go first try
	}

	VectorCopy( start_o, down );
	down[2] = start_o[2] - STEPSIZE;
	trap_TraceCapsule( &trace, start_o, s_vehicleMins, s_vehicleMaxs, down, ent->s.number, ent->clipmask );

	// never step up when you still have up velocity
	if ( phys->vel[2] > 0 && ( trace.fraction == 1.0f || trace.normal[2] < 0.7f ) ) {
		return;
	}

	VectorCopy( start_o, up );
	up[2] = start_o[2] + STEPSIZE;

	// test the player position if they were a stepheight higher
	trap_TraceCapsule( &trace, start_o, s_vehicleMins, s_vehicleMaxs, up, ent->s.number, ent->clipmask );
	if ( trace.startsolid ) {
		return;     // can't step up
	}

	// try slidemove from this position
	VectorCopy( trace.endpos, phys->origin );
	VectorCopy( start_v, phys->vel );

	VEH_SlideMove( ent, gravity );

	// push down the final amount
	VectorCopy( phys->origin, down );
	down[2] += ( start_o[2] - trace.endpos[2] );
	trap_TraceCapsule( &trace, phys->origin, s_vehicleMins, s_vehicleMaxs, down, ent->s.number, ent->clipmask );
	if ( !trace.startsolid ) {
		VectorCopy( trace.endpos, phys->origin );
	}
	if ( trace.fraction < 1.0f ) {
		VEH_ClipVelocity( phys->vel, trace.normal, phys->vel );
	}
}

void VEH_GroundMove( gentity_t *ent ) {
	vehicle_physic_t *phys;
	vec3_t oldVel;
	float speed;

	phys = &ent->scr_vehicle->phys;

	speed = VectorLength( phys->vel );
	VectorCopy( phys->vel, oldVel );

	// slide along the ground plane
	VEH_ClipVelocity( phys->vel, s_vehPml.groundTrace.normal, phys->vel );

	// don't decrease velocity when going up or down a slope
	if ( DotProduct( oldVel, phys->vel ) > 0 ) {
		VectorNormalize( phys->vel );
		VectorScale( phys->vel, speed, phys->vel );
	}

	// don't do anything if standing still
	if ( !phys->vel[0] && !phys->vel[1] ) {
		return;
	}

	VEH_StepSlideMove( ent, qfalse );
}

void VEH_AirMove( gentity_t *ent ) {
	vehicle_physic_t *phys;

	phys = &ent->scr_vehicle->phys;

	if ( s_vehPml.groundPlane ) {
		VEH_ClipVelocity( phys->vel, s_vehPml.groundTrace.normal, phys->vel );
	}

	VEH_StepSlideMove( ent, qtrue );
}

/*
================
VEH_GroundPlant

Drops each wheel onto the ground under it and tilts the body to the plane
through the wheels.
================
*/
void VEH_GroundPlant( gentity_t *ent, qboolean gravity ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	vehicle_physic_t *phys;
	int numWheels;
	vec3_t axis[4];
	vec3_t localPos;
	vec3_t worldPos;
	vec3_t start, end;
	vec3_t wheelPos[VEH_MAX_WHEELS];
	vec3_t right, forward;
	vec4_t plane;
	vec3_t angles;
	vec3_t p0, p1;
	trace_t trace;
	float diff;
	int i, j;

	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	phys = &vehicle->phys;

	numWheels = ( info->type != VEH_4WHEEL ) ? 6 : 4;

	// the body frame, at the last frame's height
	VectorSet( axis[3], phys->origin[0], phys->origin[1], phys->prevOrigin[2] );
	AnglesToAxis( phys->angles, axis );

	for ( i = 0 ; i < numWheels ; i++ ) {
		VEH_GetWheelOrigin( ent, i, localPos );
		MatrixTransformVector43( localPos, axis[0], worldPos );

		if ( g_vehicleDebug.integer ) {
			VEH_DebugBox( worldPos, 4.0f, 1.0f, 0, 0 );
		}

		start[0] = worldPos[0];
		start[1] = worldPos[1];
		start[2] = worldPos[2] + 64.0f;
		end[0] = worldPos[0];
		end[1] = worldPos[1];
		end[2] = worldPos[2] - 256.0f;

		if ( g_vehicleDebug.integer ) {
			VEH_DebugLine( start, end, 0, 0, 1.0f );
		}

		if ( ent->active == 2 ) {
			trap_Trace( &trace, start, NULL, NULL, end, ent->s.number, VEH_PLAYER_WHEEL_MASK );
		} else {
			trap_Trace( &trace, start, NULL, NULL, end, ent->s.number, VEH_WHEEL_MASK );
		}

		if ( trace.fraction < 1.0f ) {
			VectorCopy( trace.endpos, worldPos );
			phys->wheelSurfType[i] = SURF_TYPE( trace.surfaceFlags );
		} else {
			VectorCopy( end, worldPos );
			phys->wheelSurfType[i] = 0;
		}

		if ( gravity ) {
			phys->wheelZVel[i] -= 40.0f;
			phys->wheelZPos[i] += phys->wheelZVel[i] * 0.05f;
			if ( phys->wheelZPos[i] < worldPos[2] ) {
				phys->wheelZPos[i] = worldPos[2];
				phys->wheelZVel[i] = 0;
			}
		} else {
			phys->wheelZPos[i] = worldPos[2];
			phys->wheelZVel[i] = 0;
		}

		wheelPos[i][0] = worldPos[0];
		wheelPos[i][1] = worldPos[1];
		wheelPos[i][2] = phys->wheelZPos[i];

		if ( g_vehicleDebug.integer ) {
			VEH_DebugBox( wheelPos[i], 4.0f, 0, 1.0f, 0 );
		}
	}

	// the plane through the wheels
	VectorAdd( wheelPos[1], wheelPos[3], p0 );
	VectorAdd( wheelPos[0], wheelPos[2], p1 );
	VectorScale( p0, 0.5f, p0 );
	VectorScale( p1, 0.5f, p1 );
	VectorSubtract( p0, p1, right );
	VectorNormalize( right );

	VectorAdd( wheelPos[0], wheelPos[1], p0 );
	VectorAdd( wheelPos[2], wheelPos[3], p1 );
	VectorScale( p0, 0.5f, p0 );
	VectorScale( p1, 0.5f, p1 );
	VectorSubtract( p0, p1, forward );
	VectorNormalize( forward );

	CrossProduct( right, forward, plane );
	plane[3] = DotProduct( plane, wheelPos[0] );

	// no wheel gets further above the plane than the suspension travels
	for ( i = 1 ; i < numWheels ; i++ ) {
		diff = DotProduct( plane, wheelPos[i] ) - plane[3];
		if ( diff > info->suspensionTravel ) {
			plane[3] = DotProduct( plane, wheelPos[i] ) - info->suspensionTravel;
		}
	}

	CrossProduct( plane, axis[0], axis[1] );
	VectorNormalize( axis[1] );
	CrossProduct( axis[1], plane, axis[0] );
	VectorNormalize( axis[0] );
	AxisToAngles( axis, angles );

	phys->angles[PITCH] = VEH_TrackAngle( angles[PITCH], phys->prevAngles[PITCH], 6.0f );
	phys->angles[ROLL] = VEH_TrackAngle( angles[ROLL], phys->prevAngles[ROLL], 6.0f );

	phys->angles[PITCH] = ( phys->angles[PITCH] < -60 ) ? -60 : ( ( phys->angles[PITCH] > 60 ) ? 60 : phys->angles[PITCH] );
	phys->angles[ROLL] = ( phys->angles[ROLL] < -60 ) ? -60 : ( ( phys->angles[ROLL] > 60 ) ? 60 : phys->angles[ROLL] );

	// a driven vehicle keeps its own height
	if ( ent->active != 2 ) {
		phys->origin[2] = -( plane[0] * phys->origin[0] + plane[1] * phys->origin[1] - plane[3] ) / plane[2];
	}

	AnglesSubtract( phys->angles, phys->prevAngles, phys->rotVel );
	VectorScale( phys->rotVel, 20.0f, phys->rotVel );

	if ( g_vehicleDebug.integer ) {
		vec3_t corners[4];

		for ( j = 0 ; j < 4 ; j++ ) {
			corners[j][0] = wheelPos[j][0];
			corners[j][1] = wheelPos[j][1];
			corners[j][2] = -( ( plane[0] * wheelPos[j][0] ) + ( plane[1] * wheelPos[j][1] ) - plane[3] ) / plane[2];
		}
		VEH_DebugLine( corners[0], corners[1], 1.0f, 1.0f, 0 );
		VEH_DebugLine( corners[1], corners[3], 1.0f, 1.0f, 0 );
		VEH_DebugLine( corners[3], corners[2], 1.0f, 1.0f, 0 );
		VEH_DebugLine( corners[2], corners[0], 1.0f, 1.0f, 0 );
	}
}

void VEH_Backup( gentity_t *ent ) {
	scr_vehicle_t *vehicle;

	vehicle = ent->scr_vehicle;
	VectorCopy( ent->r.currentOrigin, vehicle->phys.prevOrigin );
	VectorCopy( ent->r.currentAngles, vehicle->phys.prevAngles );
	memcpy( &s_backupPathPos, &vehicle->pathPos, sizeof( s_backupPathPos ) );
	memcpy( &s_backupPhys, &vehicle->phys, sizeof( s_backupPhys ) );
}

/*
================
VEH_VerifyPosition

A path vehicle that ran into a driven one goes back to where it was.
================
*/
void VEH_VerifyPosition( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	gentity_t *other;
	vec3_t mins, maxs;
	int i;

	vehicle = ent->scr_vehicle;
	if ( !ent->r.bmodel ) {
		return;
	}

	for ( i = 0 ; i < MAX_VEHICLES ; i++ ) {
		if ( s_vehicles[i].entNum == ENTITYNUM_NONE ) {
			continue;
		}
		if ( s_vehicles[i].entNum == ent->s.number ) {
			continue;
		}
		other = &g_entities[s_vehicles[i].entNum];
		if ( other->active != 2 ) {
			continue;
		}
		VectorAdd( s_vehicleVerifyMins, other->r.currentOrigin, mins );
		VectorAdd( s_vehicleVerifyMaxs, other->r.currentOrigin, maxs );
		if ( trap_EntityContactCapsule( mins, maxs, ent ) ) {
			vehicle->pathPos = s_backupPathPos;
			vehicle->phys = s_backupPhys;
			ent->speed = 0;
			return;
		}
	}
}

/*
================
VEH_UpdateAim

Turns the turret toward the target.
================
*/
void VEH_UpdateAim( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	gentity_t *target;
	gentity_t *player;
	vec3_t targetPos;
	vec3_t dir;
	vec3_t aimAngles;
	vec3_t bodyAngles;
	vec3_t aimAxis[3];
	vec3_t bodyAxis[3];
	vec3_t invBodyAxis[3];
	float barrelMat[4][4];
	vec3_t curAngles;
	vec3_t delta;
	vec3_t clampDelta;

	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];

	if ( !vehicle->hasTarget || ent->health <= 0 ) {
		if ( vehicle->turretState == VEH_TURRET_MOVING ) {
			vehicle->turretState = VEH_TURRET_STOPPED;
		} else if ( vehicle->turretState == VEH_TURRET_STOPPED ) {
			vehicle->turretState = VEH_TURRET_STILL;
		}
		return;
	}

	if ( vehicle->targetEnt == ENTITYNUM_NONE ) {
		target = NULL;
		VectorCopy( vehicle->targetOrigin, targetPos );
	} else {
		target = &g_entities[vehicle->targetEnt];
		VectorAdd( vehicle->targetOffset, target->r.currentOrigin, targetPos );
	}

	if ( vehicle->barrelBone < 0 ) {
		return;
	}

	G_DObjGetWorldBoneIndexMatrix( ent, vehicle->barrelBone, barrelMat[0] );
	VectorCopy( vehicle->phys.angles, bodyAngles );

	if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
		player = &g_entities[ent->r.ownerNum];
		if ( !( player->client->ps.eFlags & EF_VEHICLE_STEER_VIEW ) ) {
			bodyAngles[YAW] = player->client->ps.viewangles[YAW];
		}
		VectorSubtract( vehicle->targetOrigin, barrelMat[3], dir );
		VectorNormalize( dir );
		vectoangles( dir, aimAngles );
		aimAngles[YAW] = player->client->ps.viewangles[YAW];
		aimAngles[ROLL] = 0;
	} else {
		VectorSubtract( targetPos, barrelMat[3], dir );
		VectorNormalize( dir );
		vectoangles( dir, aimAngles );
	}

	// the aim relative to the body
	AnglesToAxis( aimAngles, aimAxis );
	AnglesToAxis( bodyAngles, bodyAxis );
	MatrixTranspose( (float *)bodyAxis, (float *)invBodyAxis );
	MatrixMultiply( aimAxis, invBodyAxis, bodyAxis );
	AxisToAngles( bodyAxis, aimAngles );

	VectorSet( curAngles, ent->s.angles2[PITCH], ent->s.angles2[YAW], 0 );
	AnglesSubtract( aimAngles, curAngles, delta );
	delta[PITCH] = fabs( delta[PITCH] );
	delta[YAW] = fabs( delta[YAW] );

	ent->s.angles2[PITCH] = VEH_LerpAngle( aimAngles[PITCH], curAngles[PITCH], info->turretRotRate );
	ent->s.angles2[YAW] = VEH_LerpAngle( aimAngles[YAW], curAngles[YAW], info->turretRotRate );

	VectorSet( clampDelta, ent->s.angles2[PITCH], ent->s.angles2[YAW], 0 );
	ent->s.angles2[PITCH] = ( ent->s.angles2[PITCH] < -info->turretVertSpanUp ) ? -info->turretVertSpanUp
							: ( ( ent->s.angles2[PITCH] > info->turretVertSpanDown ) ? info->turretVertSpanDown : ent->s.angles2[PITCH] );
	ent->s.angles2[YAW] = ( ent->s.angles2[YAW] < -info->turretHorizSpanRight ) ? -info->turretHorizSpanRight
						  : ( ( ent->s.angles2[YAW] > info->turretHorizSpanLeft ) ? info->turretHorizSpanLeft : ent->s.angles2[YAW] );
	AnglesSubtract( clampDelta, ent->s.angles2, clampDelta );

	if ( ( !( delta[PITCH] < 2.0f ) && clampDelta[PITCH] == 0 ) || ( !( delta[YAW] < 2.0f ) && clampDelta[YAW] == 0 ) ) {
		vehicle->turretState = VEH_TURRET_MOVING;
	} else if ( vehicle->turretState == VEH_TURRET_MOVING ) {
		vehicle->turretState = VEH_TURRET_STOPPED;
	} else if ( vehicle->turretState == VEH_TURRET_STOPPED ) {
		vehicle->turretState = VEH_TURRET_STILL;
	}

	if ( delta[PITCH] < 1.0f && delta[YAW] < 1.0f ) {
		Scr_Notify( ent, scr_const.turret_on_target, 0 );
		if ( target ) {
			trap_SightTrace( &vehicle->targetBlocked, barrelMat[3], NULL, NULL, targetPos,
							 ent->s.number, target->s.number, CONTENTS_SOLID );
			if ( !vehicle->targetBlocked ) {
				Scr_Notify( ent, scr_const.turret_on_vistarget, 0 );
			}
		}
	}
}

/*
================
VEH_UpdateBody

The body rocks after a jolt.
================
*/
void VEH_UpdateBody( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	float s;

	vehicle = ent->scr_vehicle;
	if ( vehicle->joltTime > 0 ) {
		s = sin( DEG2RAD( vehicle->joltWave ) ) * vehicle->joltTime;
		ent->s.origin2[PITCH] = s * vehicle->joltDir[0];
		ent->s.origin2[ROLL] = s * vehicle->joltDir[1];
		vehicle->joltTime -= 0.05f;
		vehicle->joltWave += 36.0f;
	}
}

void VEH_UpdateSteering( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	float steer;

	vehicle = ent->scr_vehicle;
	if ( !s_vehicleInfo[vehicle->infoIdx].steerWheels ) {
		ent->s.leanf = 0;
		return;
	}

	steer = AngleSubtract( vehicle->phys.angles[YAW], vehicle->phys.prevAngles[YAW] ) * 10.0f;
	if ( steer < -45.0f ) {
		steer = -45.0f;
	} else if ( steer > 45.0f ) {
		steer = 45.0f;
	}
	ent->s.leanf = steer;
}

/*
================
VEH_UpdateShaderTime

Scrolls the tread texture with the speed.
================
*/
void VEH_UpdateShaderTime( gentity_t *ent ) {
	vehicle_info_t *info;
	float scroll;

	info = &s_vehicleInfo[ent->scr_vehicle->infoIdx];
	if ( !info->texureScroll ) {
		ent->s.time = -1;
		return;
	}

	if ( g_vehicleTexScrollScale.value > 0 ) {
		scroll = ent->speed / ( MPH_TO_UPS * 10.0f );
		scroll *= g_vehicleTexScrollScale.value;
	} else {
		scroll = ent->speed / ( MPH_TO_UPS * 10.0f );
		scroll *= info->texureScrollScale;
	}
	scroll *= 0.05f;

	ent->s.time += (int)( scroll * 1000.0f );
}

/*
================
VEH_UpdateWeapon

The driver aims the turret with the view.
================
*/
void VEH_UpdateWeapon( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	gentity_t *player;
	gclient_t *client;
	float flashMat[4][4];
	float barrelMat[4][4];
	vec3_t forward;
	vec3_t muzzle;
	vec3_t end;
	trace_t trace;

	vehicle = ent->scr_vehicle;
	vehicle->hasTarget = qfalse;
	vehicle->targetEnt = ENTITYNUM_NONE;
	VectorClear( vehicle->targetOffset );

	if ( ent->r.ownerNum == ENTITYNUM_NONE ) {
		return;
	}
	if ( !ent->s.weapon ) {
		return;
	}

	player = &g_entities[ent->r.ownerNum];
	client = player->client;
	if ( client->ps.eFlags & EF_VEHICLE_POPOUT ) {
		return;
	}

	if ( vehicle->fireTime <= 0 ) {
		if ( client->sess.cmd.buttons & BUTTON_ATTACK ) {
			Scr_Notify( ent, scr_const.turret_fire, 0 );
		}
	} else {
		vehicle->fireTime -= 50;
	}

	vehicle->hasTarget = qtrue;

	if ( vehicle->flashBones[0] < 0 ) {
		Com_Error( ERR_DROP, "\x15" "Player vehicle has no %s\n", s_flashTags[0] );
	}
	G_DObjGetWorldBoneIndexMatrix( ent, vehicle->flashBones[0], flashMat[0] );

	if ( vehicle->barrelBone < 0 ) {
		Com_Error( ERR_DROP, "\x15" "Player vehicle has no tag_barrel\n" );
	}
	G_DObjGetWorldBoneIndexMatrix( ent, vehicle->barrelBone, barrelMat[0] );

	AngleVectors( client->ps.viewangles, forward, NULL, NULL );
	CalcMuzzlePoint( player, muzzle );
	VectorMA( muzzle, 10240, forward, end );
	VectorCopy( end, vehicle->targetOrigin );

	trap_Trace( &trace, barrelMat[3], NULL, NULL, flashMat[3], ent->s.number, ent->clipmask );
	if ( trace.fraction == 1.0f ) {
		trap_LocationalTrace( &trace, muzzle, end, ent->r.ownerNum, VEH_SHOT_MASK, bulletPriorityMap );
		if ( trace.fraction < 1.0f ) {
			VectorCopy( trace.endpos, vehicle->targetOrigin );
		}
	} else {
		// the barrel is in something
		vehicle->turretBlocked = qtrue;
	}
}

void VEH_UpdateSounds( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	byte *sndIndices;
	qboolean dead;
	gentity_t *sndEnt;

	vehicle = ent->scr_vehicle;
	sndIndices = s_vehicleInfo[vehicle->infoIdx].sndIndices;
	dead = ent->health <= 0;
	ent->s.loopSound = 0;

	if ( vehicle->idleSndEnt != ENTITYNUM_NONE ) {
		sndEnt = &g_entities[vehicle->idleSndEnt];
		if ( !dead && vehicle->engineSndOn ) {
			G_SetSoundBlend( sndEnt, sndIndices[0], sndIndices[1], vehicle->idleSndLerp );
		} else {
			G_SetSoundBlend( sndEnt, 0, 0, 0 );
		}
	}

	if ( vehicle->engineSndEnt != ENTITYNUM_NONE ) {
		sndEnt = &g_entities[vehicle->engineSndEnt];
		if ( !dead && vehicle->engineSndOn ) {
			G_SetSoundBlend( sndEnt, sndIndices[2], sndIndices[3], vehicle->engineSndLerp );
		} else {
			G_SetSoundBlend( sndEnt, 0, 0, 0 );
		}
	}

	if ( dead ) {
		return;
	}

	if ( vehicle->turretState == VEH_TURRET_MOVING && sndIndices[4] ) {
		ent->s.loopSound = sndIndices[4];
	} else if ( vehicle->turretState == VEH_TURRET_STOPPED && sndIndices[5] ) {
		G_AddEvent( ent, EV_SOUND_ALIAS, sndIndices[5] );
	}
}

/*
================
VEH_UpdateClient

Drives the vehicle with the owner's usercmd.
================
*/
void VEH_UpdateClient( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	vehicle_physic_t *phys;
	gentity_t *player;
	signed char move[3];
	vec3_t accel;
	vec3_t rotAccel;
	vec3_t worldAccel;
	vec3_t axis[4];

	vehicle = ent->scr_vehicle;
	phys = &vehicle->phys;

	move[0] = 0;
	move[1] = 0;
	move[2] = 0;

	if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
		player = &g_entities[ent->r.ownerNum];
		player->client->ps.eFlags |= EF_VEHICLE_STEER_VIEW;
		if ( !( player->client->ps.eFlags & EF_VEHICLE_POPOUT ) ) {
			move[0] = player->client->sess.cmd.forwardmove;
			move[1] = player->client->sess.cmd.rightmove;
			move[2] = player->client->sess.cmd.upmove;
			if ( move[2] > 0 ) {
				player->client->ps.eFlags &= ~EF_VEHICLE_STEER_VIEW;
			}
		}
	}

	VEH_CalcAccel( ent, move, accel, rotAccel );

	phys->rotVel[0] += rotAccel[0] * 0.05f;
	phys->rotVel[1] += rotAccel[1] * 0.05f;
	phys->rotVel[2] += rotAccel[2] * 0.05f;
	phys->angles[YAW] = AngleNormalize180( ( phys->rotVel[YAW] * 0.05f ) + phys->prevAngles[YAW] );
	phys->angles[PITCH] = 0;
	phys->angles[ROLL] = 0;

	AnglesToAxis( phys->angles, axis );
	VectorClear( axis[3] );
	MatrixTransformVector( accel, (float *)axis, worldAccel );
	VectorMA( phys->vel, 0.05f, worldAccel, phys->vel );

	if ( !VectorCompare( phys->vel, vec3_origin ) ) {
		VEH_GroundTrace( ent );
		if ( s_vehPml.walking ) {
			VEH_GroundMove( ent );
		} else {
			VEH_AirMove( ent );
		}
	}

	MatrixTransposeTransformVector( phys->vel, (float *)axis, phys->localVel );
	ent->speed = fabs( phys->localVel[0] );

	if ( !move[0] ) {
		vehicle->idleSndLerp = VEH_TrackValue( 1.0f, vehicle->idleSndLerp, 4.0f );
		vehicle->engineSndLerp = VEH_TrackValue( 0, vehicle->engineSndLerp, 4.0f );
	} else {
		vehicle->idleSndLerp = VEH_TrackValue( 0, vehicle->idleSndLerp, 4.0f );
		vehicle->engineSndLerp = VEH_TrackValue( 1.0f, vehicle->engineSndLerp, 4.0f );
	}

	if ( g_vehicleDebug.integer ) {
		VEH_DebugCapsule( phys->origin, s_vehicleMaxs[0], s_vehicleMaxs[2], 1.0f, 1.0f, 0 );
	}
}

/*
================
VEH_UpdatePath

Moves a path vehicle along its path.
================
*/
void VEH_UpdatePath( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	vehicle_physic_t *phys;
	vehicle_pathpos_t nextPos;
	qboolean reachedNode;
	float oldSpeed;
	float targetSpeed;
	float frac;

	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	phys = &vehicle->phys;

	nextPos = vehicle->pathPos;
	reachedNode = qfalse;
	oldSpeed = ent->speed;

	if ( nextPos.nodeIdx < 0 ) {
		return;
	}

	if ( vehicle->speedMode != VEH_SPEED_PATH ) {
		if ( vehicle->speedMode == VEH_SPEED_RESUME ) {
			targetSpeed = vehicle->pathPos.speed;
		} else {
			targetSpeed = vehicle->targetSpeed;
		}

		if ( ent->speed < targetSpeed ) {
			ent->speed += vehicle->speedAccel * 0.05f;
			if ( ent->speed > targetSpeed ) {
				ent->speed = targetSpeed;
			}
		} else {
			ent->speed -= vehicle->speedAccel * 0.05f;
			if ( ent->speed < targetSpeed ) {
				ent->speed = targetSpeed;
			}
		}

		if ( vehicle->speedMode == VEH_SPEED_RESUME && ent->speed == targetSpeed ) {
			vehicle->speedMode = VEH_SPEED_PATH;
		}
	} else {
		ent->speed = vehicle->pathPos.speed;
	}

	if ( vehicle->pathPos.speed > 0 ) {
		vehicle->pathTime += ent->speed / vehicle->pathPos.speed;
	}

	G_VehUpdatePathPos( &nextPos, vehicle->waitNode );
	while ( vehicle->pathTime > 1.0f ) {
		vehicle->pathTime -= 1.0f;
		vehicle->pathPos = nextPos;
		if ( G_VehUpdatePathPos( &nextPos, vehicle->waitNode ) ) {
			reachedNode = qtrue;
		}
	}

	if ( vehicle->pathPos.endOfPath ) {
		ent->speed = 0;
	}

	phys->origin[0] = ( nextPos.origin[0] - vehicle->pathPos.origin[0] ) * vehicle->pathTime + vehicle->pathPos.origin[0];
	phys->origin[1] = ( nextPos.origin[1] - vehicle->pathPos.origin[1] ) * vehicle->pathTime + vehicle->pathPos.origin[1];
	phys->origin[2] = ( nextPos.origin[2] - vehicle->pathPos.origin[2] ) * vehicle->pathTime + vehicle->pathPos.origin[2];
	phys->angles[0] = LerpAngle( vehicle->pathPos.angles[0], nextPos.angles[0], vehicle->pathTime );
	phys->angles[1] = LerpAngle( vehicle->pathPos.angles[1], nextPos.angles[1], vehicle->pathTime );
	phys->angles[2] = LerpAngle( vehicle->pathPos.angles[2], nextPos.angles[2], vehicle->pathTime );
	phys->angles[PITCH] = VEH_TrackAngle( phys->angles[PITCH], phys->prevAngles[PITCH], 6.0f );
	phys->angles[YAW] = VEH_TrackAngle( phys->angles[YAW], phys->prevAngles[YAW], 4.0f );
	phys->angles[ROLL] = VEH_TrackAngle( phys->angles[ROLL], phys->prevAngles[ROLL], 6.0f );

	if ( g_vehicleDebug.integer ) {
		VEH_DebugBox( vehicle->pathPos.lookPos, 8.0f, 0, 1.0f, 1.0f );
	}

	VectorSubtract( phys->origin, phys->prevOrigin, phys->vel );
	VectorScale( phys->vel, 20.0f, phys->vel );
	VectorClear( phys->localVel );
	phys->localVel[0] = ent->speed;
	AnglesSubtract( phys->angles, phys->prevAngles, phys->rotVel );
	VectorScale( phys->rotVel, 20.0f, phys->rotVel );

	if ( reachedNode && vehicle->waitNode > -1 ) {
		Scr_Notify( ent, scr_const.reached_wait_node, 0 );
	}
	if ( vehicle->pathPos.endOfPath ) {
		Scr_Notify( ent, scr_const.reached_end_node, 0 );
	}

	frac = ent->speed / info->engineSndSpeed;
	vehicle->engineSndLerp = ( frac < 0 ) ? 0 : ( ( frac > 1.0f ) ? 1.0f : frac );
	vehicle->idleSndLerp = 1.0f - vehicle->engineSndLerp;

	if ( vehicle->waitSpeed >= 0 ) {
		if ( oldSpeed <= vehicle->waitSpeed && ent->speed >= vehicle->waitSpeed ) {
			Scr_Notify( ent, scr_const.reached_wait_speed, 0 );
		} else if ( oldSpeed >= vehicle->waitSpeed && ent->speed <= vehicle->waitSpeed ) {
			Scr_Notify( ent, scr_const.reached_wait_speed, 0 );
		}
	}
}

void VEH_LinkPlayer( gentity_t *ent, gentity_t *player ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	gclient_t *client;
	float playerMat[4][4];
	float barrelMat[4][4];
	vec3_t angles;

	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	client = player->client;

	if ( client->ps.eFlags & EF_VEHICLE_ACTIVE ) {
		Com_Error( ERR_DROP, "\x15" "VEH_LinkPlayer: Player is already using a vehicle\n" );
	}
	if ( player->r.ownerNum != ENTITYNUM_NONE ) {
		Com_Error( ERR_DROP, "\x15" "VEH_LinkPlayer: Player already has an owner\n" );
	}
	if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
		Com_Error( ERR_DROP, "\x15" "VEH_LinkPlayer: Vehicle already has an owner\n" );
	}

	if ( vehicle->playerBone < 0 ) {
		Com_Error( ERR_DROP, "\x15" "VEH_LinkPlayer: Trying to use vehicle without a bone [tag_player]\n" );
	}
	G_DObjGetWorldBoneIndexMatrix( ent, vehicle->playerBone, playerMat[0] );

	if ( vehicle->barrelBone < 0 ) {
		Com_Error( ERR_DROP, "\x15" "VEH_LinkPlayer: Trying to use vehicle without a bone [tag_barrel]\n" );
	}
	G_DObjGetWorldBoneIndexMatrix( ent, vehicle->barrelBone, barrelMat[0] );

	Axis4ToAngles( barrelMat, angles );
	angles[ROLL] = 0;
	SetClientOrigin( player, playerMat[3] );
	SetClientViewAngle( player, angles );

	if ( !G_EntLinkToWithOffset( player, ent, "tag_player", vec3_origin, vec3_origin ) ) {
		Com_Error( ERR_DROP, "\x15" "VEH_LinkPlayer: Cannot link to vehicle bone [tag_player]\n" );
	}

	if ( vehicle->targetEnt == player->s.number ) {
		vehicle->hasTarget = qfalse;
		vehicle->targetEnt = ENTITYNUM_NONE;
	}

	ent->active = 2;
	ent->s.eFlags |= EF_VEHICLE_ACTIVE;
	ent->r.ownerNum = player->s.number;
	player->r.ownerNum = ent->s.number;
	client->ps.eFlags = ( client->ps.eFlags & ~EF_VEHICLE_POPOUT ) | ( EF_VEHICLE_ACTIVE | EF_VEHICLE_STEER_VIEW );

	if ( info->type == VEH_ARTILLERY ) {
		client->ps.viewlocked_entNum = ENTITYNUM_NONE;
	} else {
		client->ps.viewlocked_entNum = ent->s.number;
	}
}

void VEH_UnlinkPlayer( gentity_t *player ) {
	gclient_t *client;
	gentity_t *ent;
	float mat[4][4];
	vec3_t origin;

	client = player->client;

	if ( !( client->ps.eFlags & EF_VEHICLE_ACTIVE ) ) {
		Com_Error( ERR_DROP, "\x15" "VEH_UnlinkPlayer: Player is not using a vehicle\n" );
	}
	if ( player->r.ownerNum == ENTITYNUM_NONE ) {
		Com_Error( ERR_DROP, "\x15" "VEH_UnlinkPlayer: Player doesn't has an owner\n" );
	}

	ent = &g_entities[player->r.ownerNum];
	G_EntUnlink( player );

	if ( ent->scr_vehicle->detachBone < 0 ) {
		Com_Printf( "VEH_UnlinkPlayer: Warning - no [tag_detach] on vehicle\n" );
		VectorCopy( ent->r.currentOrigin, origin );
		origin[2] += s_vehicleMaxs[2];
	} else {
		G_DObjGetWorldBoneIndexMatrix( ent, ent->scr_vehicle->detachBone, mat[0] );
		VectorCopy( mat[3], origin );
	}

	SetClientOrigin( player, origin );
	ent->r.ownerNum = ENTITYNUM_NONE;
	ent->s.eFlags &= ~EF_VEHICLE_ACTIVE;
	player->r.ownerNum = ENTITYNUM_NONE;
	client->ps.viewlocked_entNum = ENTITYNUM_NONE;
	client->ps.eFlags &= ~( EF_VEHICLE_ACTIVE | EF_VEHICLE_STEER_VIEW | EF_VEHICLE_POPOUT );
}

/*
================
G_ParseScrVehicleInfo

Reads every vehicles/ file.
================
*/
void G_ParseScrVehicleInfo( void ) {
	char path[64];
	char *fileNames[MAX_VEHICLE_INFO];
	char fileList[4096];
	char buffer[8192];
	vehicle_info_t *info;
	fileHandle_t f;
	char *name;
	int numFiles;
	const char *magic = "VEHICLEFILE";
	int magicLen;
	int len;
	int i, j;

	magicLen = strlen( magic );
	s_numVehicleInfo = 0;

	numFiles = trap_FS_GetFileList( "vehicles", "", fileList, sizeof( fileList ) );
	if ( numFiles > MAX_VEHICLE_INFO ) {
		Com_Error( ERR_DROP, "\x15" "Max vehicle files allowed is %i, found %i.\n", MAX_VEHICLE_INFO, numFiles );
	}

	name = fileList;
	for ( i = 0 ; i < numFiles ; i++ ) {
		len = strlen( name );
		fileNames[i] = name;
		name += len + 1;
	}

	for ( i = 0 ; i < numFiles ; i++ ) {
		sprintf( path, "%s/%s", "vehicles", fileNames[i] );
		len = trap_FS_FOpenFile( path, &f, FS_READ );
		if ( len <= 0 ) {
			Com_Error( ERR_DROP, "\x15" "Could not load vehicle file [%s]\n", path );
			continue;
		}

		trap_FS_Read( buffer, magicLen, f );
		buffer[magicLen] = 0;
		if ( strncmp( buffer, magic, magicLen ) ) {
			Com_Error( ERR_DROP, "\x15" "File [%s] is not a vehicle file\n", path );
			continue;
		}

		len -= magicLen;
		if ( len >= 8192 ) {
			Com_Error( ERR_DROP, "\x15" "Vehicle file [%s] is to big\n", path );
			continue;
		}

		trap_FS_Read( buffer, len, f );
		buffer[len] = 0;
		trap_FS_FCloseFile( f );

		if ( !Info_Validate( buffer ) ) {
			Com_Error( ERR_DROP, "\x15" "Vehicle file [%s] is not valid\n", path );
			continue;
		}

		strcpy( s_vehicleInfo[s_numVehicleInfo].name, fileNames[i] );
		if ( !ParseConfigStringToStruct( s_vehicleFields, &s_vehicleInfo[s_numVehicleInfo],
										 sizeof( s_vehicleFields ) / sizeof( s_vehicleFields[0] ), buffer,
										 VFT_NUM, VEH_ParseSpecificField, VEH_Strcpy ) ) {
			continue;
		}

		s_numVehicleInfo++;
	}

	for ( i = 0 ; i < s_numVehicleInfo ; i++ ) {
		info = &s_vehicleInfo[i];
		info->accel *= MPH_TO_UPS;
		info->collisionSpeed *= MPH_TO_UPS;
		info->maxSpeed *= MPH_TO_UPS;
		info->engineSndSpeed *= MPH_TO_UPS;

		for ( j = 0 ; j < 6 ; j++ ) {
			if ( info->sndNames[j][0] ) {
				info->sndIndices[j] = G_SoundAliasIndex( info->sndNames[j] );
			} else {
				info->sndIndices[j] = 0;
			}
		}
	}
}

void G_InitScrVehicles( void ) {
	scr_vehicle_t *vehicle;
	int i;

	for ( i = 0, vehicle = s_vehicles ; i < MAX_VEHICLES ; i++, vehicle++ ) {
		G_VehInitPathPos( &vehicle->pathPos );
		vehicle->entNum = ENTITYNUM_NONE;
	}

	level.vehicles = s_vehicles;
}

void G_SetupScrVehicles( void ) {
	scr_vehicle_t *vehicle;
	gentity_t *ent;
	int i;

	for ( i = 0, vehicle = s_vehicles ; i < MAX_VEHICLES ; i++, vehicle++ ) {
		if ( vehicle->entNum != ENTITYNUM_NONE ) {
			ent = VEH_GetEntity( vehicle->entNum );
			VEH_SetupCollmap( ent );
		}
	}
}

void G_FreeScrVehicles( void ) {
	scr_vehicle_t *vehicle;
	int i;

	for ( i = 0, vehicle = s_vehicles ; i < MAX_VEHICLES ; i++, vehicle++ ) {
		G_VehFreePathPos( &vehicle->pathPos );
	}
}

void G_SpawnVehicle( gentity_t *ent, const char *vehicleType, qboolean levelSpawn ) {
	scr_vehicle_t *vehicle;
	short infoIdx;
	short i;

	for ( i = 0 ; i < MAX_VEHICLES ; i++ ) {
		vehicle = &s_vehicles[i];
		if ( vehicle->entNum == ENTITYNUM_NONE ) {
			break;
		}
	}

	if ( i == MAX_VEHICLES ) {
		Com_Error( ERR_DROP, "\x15" "Hit max vehicle count [%d]\n", MAX_VEHICLES );
	}

	memset( vehicle, 0, sizeof( *vehicle ) );
	vehicle->targetEnt = ENTITYNUM_NONE;
	vehicle->idleSndEnt = ENTITYNUM_NONE;
	vehicle->engineSndEnt = ENTITYNUM_NONE;

	infoIdx = VEH_GetVehicleInfo( vehicleType );
	if ( infoIdx < 0 ) {
		Com_Error( ERR_DROP, "\x15" "Can't find info for script vehicle [%s]\n", SL_ConvertToString( ent->targetname ) );
	}

	VEH_InitEntity( ent, vehicle, infoIdx );
	VEH_InitVehicle( vehicle, ent, infoIdx );

	// level vehicles get their collmaps once everything has spawned
	if ( !levelSpawn ) {
		VEH_SetupCollmap( ent );
	}
}

void G_FreeVehicle( gentity_t *ent ) {
	ent->health = 0;
	VEH_UpdateSounds( ent );

	if ( ent->scr_vehicle->idleSndEnt != ENTITYNUM_NONE ) {
		G_FreeEntity( &g_entities[ent->scr_vehicle->idleSndEnt] );
	}
	if ( ent->scr_vehicle->engineSndEnt != ENTITYNUM_NONE ) {
		G_FreeEntity( &g_entities[ent->scr_vehicle->engineSndEnt] );
	}

	ent->think = 0;
	ent->pain = 0;
	ent->die = 0;
	ent->touch = 0;
	ent->use = 0;
	ent->controller = 0;
	ent->entinfo = ENTINFO_MISC;
	ent->nextthink = 0;
	ent->takedamage = qfalse;
	ent->speed = 0;
	ent->active = 0;
	ent->s.eFlags = 0;
	ent->s.pos.trType = TR_STATIONARY;
	ent->s.apos.trType = TR_STATIONARY;

	Scr_SetString( &ent->scr_vehicle->pathPos.switchNode[0].name, 0 );
	Scr_SetString( &ent->scr_vehicle->pathPos.switchNode[1].name, 0 );
	Scr_SetString( &ent->scr_vehicle->pathPos.switchNode[0].target, 0 );
	Scr_SetString( &ent->scr_vehicle->pathPos.switchNode[1].target, 0 );

	ent->scr_vehicle->entNum = ENTITYNUM_NONE;
	ent->scr_vehicle = NULL;
}

void G_FreeVehicleRefs( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	int i;

	for ( i = 0 ; i < MAX_VEHICLES ; i++ ) {
		vehicle = &s_vehicles[i];
		if ( vehicle->entNum == ENTITYNUM_NONE ) {
			continue;
		}
		if ( vehicle->idleSndEnt == ent->s.number ) {
			vehicle->idleSndEnt = ENTITYNUM_NONE;
		}
		if ( vehicle->engineSndEnt == ent->s.number ) {
			vehicle->engineSndEnt = ENTITYNUM_NONE;
		}
		if ( vehicle->targetEnt == ent->s.number ) {
			vehicle->targetEnt = ENTITYNUM_NONE;
		}
	}
}

/*
================
G_VehicleClientThink

Runs the driven vehicles right after their driver's usercmd.
================
*/
void G_VehicleClientThink( void ) {
	gentity_t *ent;
	int i;

	s_inClientThink = qtrue;

	for ( i = 0 ; i < MAX_VEHICLES ; i++ ) {
		if ( s_vehicles[i].entNum == ENTITYNUM_NONE ) {
			continue;
		}
		ent = &g_entities[s_vehicles[i].entNum];
		if ( ent->active != 2 ) {
			continue;
		}
		if ( ent->nextthink <= 0 ) {
			continue;
		}
		if ( ent->nextthink > level.time ) {
			continue;
		}
		ent->nextthink = 0;
		if ( !ent->think ) {
			G_Error( "NULL ent->think" );
		}
		g_thinkFuncs[ent->think]( ent );
	}

	s_inClientThink = qfalse;
}

void G_UpdateVehicleTags( gentity_t *ent ) {
	scr_vehicle_t *vehicle;
	int i;

	vehicle = ent->scr_vehicle;
	vehicle->playerBone = trap_DObjGetBoneIndex( ent, "tag_player" );
	vehicle->detachBone = trap_DObjGetBoneIndex( ent, "tag_detach" );
	vehicle->popoutBone = trap_DObjGetBoneIndex( ent, "tag_popout" );
	vehicle->bodyBone = trap_DObjGetBoneIndex( ent, "tag_body" );
	vehicle->turretBone = trap_DObjGetBoneIndex( ent, "tag_turret" );
	vehicle->barrelBone = trap_DObjGetBoneIndex( ent, "tag_barrel" );

	for ( i = 0 ; i < VEH_MAX_FLASH_TAGS ; i++ ) {
		vehicle->flashBones[i] = trap_DObjGetBoneIndex( ent, s_flashTags[i] );
	}

	for ( i = 0 ; i < VEH_MAX_WHEELS ; i++ ) {
		vehicle->wheelBones[i] = trap_DObjGetBoneIndex( ent, s_wheelTags[i] );
	}
}

short G_GetVehicleInfoIndex( const char *name ) {
	return VEH_GetVehicleInfo( name );
}

const char *G_GetVehicleInfoName( short index ) {
	return s_vehicleInfo[index].name;
}

void GScr_GetNumVehicles( void ) {
	int count;
	int i;

	count = 0;
	for ( i = 0 ; i < MAX_VEHICLES ; i++ ) {
		if ( s_vehicles[i].entNum != ENTITYNUM_NONE ) {
			count++;
		}
	}

	Scr_AddInt( count );
}

void GScr_PrecacheVehicle( void ) {
	const char *name;
	short infoIdx;
	int weapon;

	name = Scr_GetString( 0 );
	if ( !level.initializing ) {
		Scr_Error( "precacheVehicle must be called before any wait statements in the level script\n" );
	}

	infoIdx = VEH_GetVehicleInfo( name );
	if ( infoIdx < 0 ) {
		Scr_Error( va( "Cannot find vehicle info for [%s]\n", name ) );
	}

	weapon = BG_GetWeaponIndexForName( s_vehicleInfo[infoIdx].turretWeapon );
	if ( weapon ) {
		RegisterItem( weapon, qtrue );
	}
}

qboolean G_IsVehicleUsable( gentity_t *vehicle, gentity_t *player ) {
	if ( !player->client ) {
		return qfalse;
	}

	if ( !( player->client->ps.eFlags & EF_VEHICLE_ACTIVE ) && player->r.ownerNum == ENTITYNUM_NONE
		 && vehicle->r.ownerNum == ENTITYNUM_NONE && !( vehicle->speed > 1.0f ) && vehicle->health > 0 ) {
		return ( vehicle->r.contents & VEH_USABLE_CONTENTS ) != 0;
	}

	return qfalse;
}

gentity_t *G_IsVehicleUnusable( gentity_t *player ) {
	gentity_t *vehicle;

	if ( !player->client ) {
		return NULL;
	}
	if ( !( player->client->ps.eFlags & EF_VEHICLE_ACTIVE ) ) {
		return NULL;
	}
	if ( player->r.ownerNum == ENTITYNUM_NONE ) {
		return NULL;
	}

	vehicle = &g_entities[player->r.ownerNum];
	if ( !( vehicle->r.contents & VEH_USABLE_CONTENTS ) ) {
		return NULL;
	}

	return vehicle;
}

qboolean G_IsVehicleImmune( gentity_t *ent, int mod ) {
	vehicle_info_t *info;

	info = &s_vehicleInfo[ent->scr_vehicle->infoIdx];

	switch ( mod ) {
	case MOD_PISTOL_BULLET:
	case MOD_RIFLE_BULLET:
		return !info->bulletDamage;
	case MOD_GRENADE:
	case MOD_GRENADE_SPLASH:
		return !info->grenadeDamage;
	case MOD_PROJECTILE:
	case MOD_PROJECTILE_SPLASH:
		return !info->projectileDamage;
	case MOD_EXPLOSIVE:
		return qfalse;
	default:
		return qtrue;
	}
}

qboolean G_IsPlayerDrivingVehicle( gentity_t *player ) {
	scr_vehicle_t *vehicle;

	if ( player->client && ( player->client->ps.eFlags & EF_VEHICLE_ACTIVE )
		 && !( player->client->ps.eFlags & EF_VEHICLE_POPOUT ) && player->r.ownerNum != ENTITYNUM_NONE ) {
		vehicle = g_entities[player->r.ownerNum].scr_vehicle;
		if ( vehicle ) {
			return s_vehicleInfo[vehicle->infoIdx].type != VEH_ARTILLERY;
		}
	}

	return qfalse;
}

/*
================
G_VehiclePopOut

Stands the driver up out of the hatch, or back down.
================
*/
void G_VehiclePopOut( gentity_t *player ) {
	gclient_t *client;
	gentity_t *ent;
	const char *tagName;
	int boneIndex;
	float mat[4][4];

	client = player->client;
	Com_Error( ERR_DROP, "\x15" "G_VehiclePopOut: Popout disabled\n" );

	if ( !( client->ps.eFlags & EF_VEHICLE_ACTIVE ) ) {
		return;
	}
	if ( player->r.ownerNum == ENTITYNUM_NONE ) {
		return;
	}

	ent = &g_entities[player->r.ownerNum];
	if ( ent->r.ownerNum == ENTITYNUM_NONE ) {
		return;
	}
	if ( ent->r.contents & VEH_USABLE_CONTENTS ) {
		return;
	}

	if ( client->ps.eFlags & EF_VEHICLE_POPOUT ) {
		client->ps.eFlags &= ~EF_VEHICLE_POPOUT;
		boneIndex = ent->scr_vehicle->playerBone;
		tagName = "tag_player";
	} else {
		client->ps.eFlags |= EF_VEHICLE_POPOUT;
		boneIndex = ent->scr_vehicle->popoutBone;
		tagName = "tag_popout";
	}

	if ( boneIndex < 0 ) {
		Com_Error( ERR_DROP, "\x15" "G_VehiclePopOut: Trying to use vehicle without a bone [%s]\n", tagName );
	}

	G_EntUnlink( player );
	G_DObjGetWorldBoneIndexMatrix( ent, boneIndex, mat[0] );
	SetClientOrigin( player, mat[3] );

	if ( !G_EntLinkToWithOffset( player, ent, tagName, vec3_origin, vec3_origin ) ) {
		Com_Error( ERR_DROP, "\x15" "G_VehiclePopOut: Cannot link to vehicle bone [%s]\n", tagName );
	}
}

/*
================
G_GetTankIndex

The compass slot of a tank, -1 when it isn't shown.
================
*/
int G_GetTankIndex( int entnum ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;

	if ( level_drawCompassFriendlies ) {
		ent = &g_entities[entnum];
		vehicle = ent->scr_vehicle;
		if ( vehicle && ent->health > 0 && ent->r.ownerNum == ENTITYNUM_NONE
			 && vehicle->entNum != ENTITYNUM_NONE && s_vehicleInfo[vehicle->infoIdx].type == VEH_TANK
			 && vehicle->onCompass ) {
			return vehicle - level.vehicles;
		}
	}

	return -1;
}

int G_GetClientTankIndex( int entnum ) {
	int index;

	index = level_compassIndex[entnum];
	if ( !level_compassTankValid[index] ) {
		return -1;
	}

	return index;
}

int G_GetTankEntNum( int tankIndex ) {
	scr_vehicle_t *vehicle;
	gentity_t *ent;

	vehicle = &level.vehicles[tankIndex];
	if ( vehicle->entNum != ENTITYNUM_NONE && s_vehicleInfo[vehicle->infoIdx].type == VEH_TANK
		 && vehicle->onCompass ) {
		ent = &g_entities[vehicle->entNum];
		if ( ent->scr_vehicle && ent->health > 0 && ent->r.ownerNum == ENTITYNUM_NONE ) {
			return ent->s.number;
		}
	}

	return ENTITYNUM_NONE;
}

/*
================
G_GetNonPVSTankInfo

The next tank after lastEntnum that isn't in the snapshot of origin, packed
for the compass: tank index, position relative to origin and yaw.
================
*/
int G_GetNonPVSTankInfo( const vec3_t origin, int lastEntnum ) {
	gentity_t *ent;
	int start;
	int tankIndex;
	float yaw;
	int packed;
	int ofs[2];
	float delta[2];
	float scale[2];
	int i;

	if ( !level_drawCompassFriendlies ) {
		return 0;
	}

	if ( lastEntnum == ENTITYNUM_NONE ) {
		start = 0;
	} else {
		start = lastEntnum + 1;
	}

	for ( i = 0 ; i < level.num_entities ; i++ ) {
		ent = &g_entities[( start + i ) % level.num_entities];
		if ( !ent->inuse ) {
			continue;
		}
		if ( G_GetTankIndex( ent->s.number ) == -1 ) {
			continue;
		}
		if ( trap_InSnapshot( origin, ent->s.number ) ) {
			continue;
		}

		tankIndex = G_GetTankIndex( ent->s.number );
		delta[0] = ent->r.currentOrigin[0] - origin[0];
		delta[1] = ent->r.currentOrigin[1] - origin[1];
		ofs[0] = (int)( delta[0] + 0.5f );
		ofs[1] = (int)( delta[1] + 0.5f );

		// pull a far tank in to the compass edge along its direction
		scale[0] = 1.0f;
		scale[1] = 1.0f;
		if ( ofs[0] > 1024 ) {
			scale[0] = 1024.0f / ofs[0];
		} else if ( ofs[0] < -1022 ) {
			scale[0] = -1022.0f / ofs[0];
		}
		if ( ofs[1] > 1024 ) {
			scale[1] = 1024.0f / ofs[1];
		} else if ( ofs[1] < -1022 ) {
			scale[1] = -1022.0f / ofs[1];
		}

		if ( scale[0] < 1.0f || scale[1] < 1.0f ) {
			if ( scale[0] < scale[1] ) {
				ofs[1] = (int)( ofs[1] * scale[0] );
			} else if ( scale[1] < scale[0] ) {
				ofs[0] = (int)( ofs[0] * scale[1] );
			}
		}

		if ( ofs[0] > 1024 ) {
			ofs[0] = 1024;
		} else if ( ofs[0] < -1022 ) {
			ofs[0] = -1022;
		}
		if ( ofs[1] > 1024 ) {
			ofs[1] = 1024;
		} else if ( ofs[1] < -1022 ) {
			ofs[1] = -1022;
		}

		yaw = ent->r.currentAngles[YAW];
		packed = ( ( ( ( ofs[1] + 2 ) / 4 + 255 ) << 15 ) & 0xff8000 ) | ( ( ( ( ofs[0] + 2 ) / 4 + 255 ) << 6 ) & 0x7fc0 );
		return packed | ( (int)( yaw * ( 256.0f / 360.0f ) ) << 24 ) | ( tankIndex & 0x3f );
	}

	return 0;
}

void Scr_Vehicle_Controller( gentity_t *self, int *partBits ) {
	scr_vehicle_t *vehicle;
	vec3_t bodyAngles;
	vec3_t turretAngles;
	vec3_t barrelAngles;

	vehicle = self->scr_vehicle;

	VectorSet( bodyAngles, self->s.origin2[PITCH], 0, self->s.origin2[ROLL] );
	if ( vehicle->bodyBone >= 0 ) {
		G_DObjSetLocalBoneIndex( self, partBits, vehicle->bodyBone, vec3_origin, bodyAngles );
	}

	VectorSet( turretAngles, 0, self->s.angles2[YAW], 0 );
	VectorSet( barrelAngles, self->s.angles2[PITCH], 0, 0 );
	if ( vehicle->turretBone >= 0 ) {
		G_DObjSetLocalBoneIndex( self, partBits, vehicle->turretBone, vec3_origin, turretAngles );
	}

	if ( vehicle->barrelBone >= 0 ) {
		G_DObjSetLocalBoneIndex( self, partBits, vehicle->barrelBone, vec3_origin, barrelAngles );
	}
}

void Scr_Vehicle_Init( gentity_t *self ) {
	scr_vehicle_t *vehicle;
	vehicle_physic_t *phys;
	vehicle_info_t *info;
	float mat[4][4];
	vec3_t flashOrigin;
	int boneIndex;
	int i;

	vehicle = self->scr_vehicle;
	phys = &vehicle->phys;
	info = &s_vehicleInfo[vehicle->infoIdx];

	if ( self->active == 2 && !s_inClientThink ) {
		self->nextthink = level.time;
		return;
	}

	for ( i = 0 ; i < VEH_MAX_WHEELS ; i++ ) {
		boneIndex = trap_DObjGetBoneIndex( self, s_wheelTags[i] );
		if ( boneIndex < 0 ) {
			continue;
		}
		G_DObjGetWorldBoneIndexMatrix( self, boneIndex, mat[0] );
		phys->wheelZPos[i] = mat[3][2];
	}

	if ( vehicle->flashBones[0] >= 0 ) {
		G_DObjGetWorldBoneIndexMatrix( self, vehicle->flashBones[0], mat[0] );
		VectorCopy( mat[3], flashOrigin );
		if ( vehicle->barrelBone >= 0 ) {
			G_DObjGetWorldBoneIndexMatrix( self, vehicle->barrelBone, mat[0] );
			vehicle->barrelLength = ( VectorDistance( mat[3], flashOrigin ) );
		}
	}

	if ( info->type == VEH_4WHEEL || info->type == VEH_TANK ) {
		VEH_GroundPlant( self, qfalse );
	}

	VEH_SetPosition( self, phys->origin, vec3_origin, phys->angles );
	VectorCopy( phys->origin, phys->prevOrigin );
	VectorCopy( phys->angles, phys->prevAngles );
	G_DoTouchTriggers( self, self->r.currentOrigin );

	self->think = THINK_SCR_VEHICLE;
	self->nextthink = level.time + 50;
}

void Scr_Vehicle_Think( gentity_t *self ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	vehicle_physic_t *phys;

	vehicle = self->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	phys = &vehicle->phys;

	if ( self->active == 2 && !s_inClientThink ) {
		self->nextthink = level.time;
		return;
	}

	VEH_Backup( self );
	memset( &s_vehPml, 0, sizeof( s_vehPml ) );

	if ( self->r.ownerNum != ENTITYNUM_NONE && g_entities[self->r.ownerNum].health <= 0 ) {
		VEH_UnlinkPlayer( &g_entities[self->r.ownerNum] );
	}

	if ( info->type != VEH_ARTILLERY ) {
		switch ( self->active ) {
		case 1:
			VEH_UpdatePath( self );
			break;
		case 2:
			VEH_UpdateClient( self );
			break;
		}
	}

	if ( info->type == VEH_4WHEEL || info->type == VEH_TANK ) {
		VEH_GroundPlant( self, qtrue );
	}

	if ( info->type != VEH_ARTILLERY && self->active == 1 ) {
		VEH_VerifyPosition( self );
	}

	VEH_SetPosition( self, phys->origin, phys->vel, phys->angles );
	G_DoTouchTriggers( self, self->r.currentOrigin );

	if ( g_vehicleDebug.integer ) {
		VEH_DebugBox( phys->origin, 4.0f, 1.0f, 1.0f, 0 );
	}

	vehicle->turretBlocked = qfalse;
	if ( self->active == 2 ) {
		VEH_UpdateWeapon( self );
	}

	VEH_UpdateAim( self );
	VEH_UpdateBody( self );
	VEH_UpdateSteering( self );
	VEH_UpdateShaderTime( self );
	VEH_UpdateSounds( self );

	self->s.time2 = (int)( info->suspensionTravel * 1000.0f );
	self->nextthink = level.time + 50;
}

void Scr_Vehicle_Pain( gentity_t *self, gentity_t *attacker, int damage, const float *point,
					   int mod, const float *dir, int hitLoc ) {
	weaponFileInfo_t *weaponInfo;

	if ( !attacker || !attacker->s.weapon ) {
		return;
	}

	weaponInfo = BG_GetInfoForWeapon( attacker->s.weapon );
	if ( weaponInfo->weaponType == WEAPTYPE_PROJECTILE || weaponInfo->weaponType == WEAPTYPE_GRENADE ) {
		VEH_JoltBody( self, dir, 1.0f, 0, 0 );
	}
}

/*
================
Scr_Vehicle_Touch

Pushes a player or actor out of the way, or runs them over.
================
*/
void Scr_Vehicle_Touch( gentity_t *self, gentity_t *other, int touched ) {
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	vehicle_physic_t *phys;
	vec3_t move, amove;
	vec3_t dir;
	vec3_t toOther;
	float speed;
	float dot;
	float frac;
	int damage;

	vehicle = self->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	phys = &vehicle->phys;

	if ( other->s.eType != ET_PLAYER && other->s.eType != ET_ACTOR ) {
		return;
	}
	if ( other->tagInfo ) {
		return;
	}
	if ( info->collisionDamage <= 0 ) {
		return;
	}

	VectorSubtract( phys->origin, phys->prevOrigin, move );
	AnglesSubtract( phys->angles, phys->prevAngles, amove );

	speed = VectorNormalize2( move, dir );
	if ( speed < 0.001f ) {
		return;
	}

	if ( !G_TryPushingEntity( other, self, move, amove ) ) {
		G_Damage( other, self, self, dir, other->r.currentOrigin, 999999, 0, MOD_CRUSH, 0 );
		return;
	}

	VectorSubtract( other->r.currentOrigin, self->r.currentOrigin, toOther );
	toOther[3] = 0;
	VectorNormalize( toOther );
	dot = DotProduct( dir, toOther );
	if ( dot < 0.8f ) {
		return;
	}

	// run over a prone player
	if ( other->client && ( other->client->ps.pm_flags & PMF_PRONE ) ) {
		G_Damage( other, self, self, dir, other->r.currentOrigin, 999999, 0, MOD_CRUSH, 0 );
		return;
	}

	frac = self->speed / info->collisionSpeed;
	if ( frac > 1.0f ) {
		frac = 1.0f;
	}
	frac = ( dot - 0.8f ) / ( 1.0f - 0.8f ) * frac;
	damage = (int)( frac * info->collisionDamage );
	if ( damage > 0 ) {
		G_Damage( other, self, self, dir, other->r.currentOrigin, damage, 0, MOD_CRUSH, 0 );
	}
}

void Scr_Vehicle_Use( gentity_t *self, gentity_t *other, gentity_t *activator ) {
	if ( !other->client ) {
		return;
	}

	if ( other->client->ps.eFlags & EF_VEHICLE_ACTIVE ) {
		VEH_UnlinkPlayer( other );
	} else {
		VEH_LinkPlayer( self, other );
	}
}

void Scr_Vehicle_Die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
					  int mod, int weapon, const float *dir, int hitLoc ) {
	weaponFileInfo_t *weaponInfo;

	if ( self->r.ownerNum != ENTITYNUM_NONE ) {
		VEH_UnlinkPlayer( &g_entities[self->r.ownerNum] );
	}

	if ( !attacker || !attacker->s.weapon ) {
		return;
	}

	weaponInfo = BG_GetInfoForWeapon( attacker->s.weapon );
	if ( weaponInfo->weaponType == WEAPTYPE_PROJECTILE || weaponInfo->weaponType == WEAPTYPE_GRENADE ) {
		VEH_JoltBody( self, dir, 1.0f, 0, 0 );
	}
}

/*QUAKED script_vehicle (1 0 0) ? USABLE
"vehicletype" the vehicles/ file
*/
void SP_script_vehicle( gentity_t *ent ) {
	char *vehicleType;

	G_SpawnString( "vehicletype", NULL, &vehicleType );
	G_SpawnVehicle( ent, vehicleType, qtrue );
}

/*QUAKED script_vehicle_collmap (1 0 0) ?
The brush model a script_vehicle with this targetname as its model collides with.
*/
void SP_script_vehicle_collmap( gentity_t *ent ) {
	ent->r.contents = 0;
	ent->s.eType = ET_VEHICLE_COLLMAP;
}

BuiltinMethod ScriptVehicle_GetMethod( const char **pName ) {
	int i;

	for ( i = 0; i < sizeof( scriptVehicleMethods ) / sizeof( scriptVehicleMethods[0] ); i++ ) {
		if ( !strcmp( *pName, scriptVehicleMethods[i].actionString ) ) {
			*pName = scriptVehicleMethods[i].actionString;
			return scriptVehicleMethods[i].actionFunc;
		}
	}

	return NULL;
}

/*
===============================================================================

VEHICLE SCRIPT METHODS

===============================================================================
*/

void CMD_VEH_AttachPath( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	vehicle_physic_t *phys;
	float mat[4][4];
	short nodeIdx;
	int i;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	phys = &vehicle->phys;

	nodeIdx = GScr_GetVehicleNodeIndex( 0 );
	if ( ent->active == 2 ) {
		Scr_Error( va( "Vehicle is invalid on path after it's been used" ) );
	}

	G_VehSetUpPathPos( &vehicle->pathPos, nodeIdx );
	VectorCopy( vehicle->pathPos.origin, phys->origin );
	VectorCopy( vehicle->pathPos.angles, phys->angles );
	VEH_SetPosition( ent, phys->origin, vec3_origin, phys->angles );
	VectorCopy( phys->origin, phys->prevOrigin );
	VectorCopy( phys->angles, phys->prevAngles );

	for ( i = 0 ; i < VEH_MAX_WHEELS ; i++ ) {
		if ( G_DObjGetWorldTagMatrix( ent, s_wheelTags[i], mat[0] ) ) {
			phys->wheelZPos[i] = mat[3][2];
		}
	}

	if ( info->type == VEH_4WHEEL || info->type == VEH_TANK ) {
		VEH_GroundPlant( ent, qfalse );
	}

	VEH_SetPosition( ent, phys->origin, vec3_origin, phys->angles );
	VectorCopy( phys->origin, phys->prevOrigin );
	VectorCopy( phys->angles, phys->prevAngles );
}

void CMD_VEH_StartPath( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->active == 2 ) {
		Scr_Error( va( "Vehicle is invalid on path after it's been used" ) );
	}
	if ( vehicle->pathPos.nodeIdx < 0 ) {
		Scr_Error( va( "Can't start path on a vehicle that hasn't been attached" ) );
	}

	ent->active = 1;
}

void CMD_VEH_SetSwitchNode( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;
	short srcNodeIdx;
	short dstNodeIdx;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	srcNodeIdx = GScr_GetVehicleNodeIndex( 0 );
	dstNodeIdx = GScr_GetVehicleNodeIndex( 1 );
	if ( ent->active == 2 ) {
		Scr_Error( va( "Vehicle is invalid on path after it's been used" ) );
	}

	G_VehSetSwitchNode( &vehicle->pathPos, srcNodeIdx, dstNodeIdx );
}

void CMD_VEH_SetWaitNode( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->active == 2 ) {
		Scr_Error( va( "Vehicle is invalid on path after it's been used" ) );
	}

	vehicle->waitNode = GScr_GetVehicleNodeIndex( 0 );
}

void CMD_VEH_SetWaitSpeed( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->active == 2 ) {
		Scr_Error( va( "Vehicle is invalid on path after it's been used" ) );
	}

	vehicle->waitSpeed = Scr_GetFloat( 0 ) * MPH_TO_UPS;
	if ( vehicle->waitSpeed < 0 ) {
		Scr_ParamError( 0, "Cannot have a negative wait speed on a vehicle" );
	}
}

void CMD_VEH_SetSpeed( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->active == 2 ) {
		Scr_Error( va( "Vehicle is invalid on path after it's been used" ) );
	}

	vehicle->speedMode = VEH_SPEED_SET;
	vehicle->targetSpeed = Scr_GetFloat( 0 ) * MPH_TO_UPS;
	vehicle->speedAccel = Scr_GetFloat( 1 ) * MPH_TO_UPS;

	if ( vehicle->targetSpeed < 0 ) {
		Scr_ParamError( 0, "Cannot set negative speed on vehicle" );
	}
	if ( vehicle->speedAccel < 0 ) {
		Scr_ParamError( 1, "Cannot set negative acceleration on vehicle" );
	}
}

void CMD_VEH_ResumeSpeed( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->active == 2 ) {
		Scr_Error( va( "Vehicle is invalid on path after it's been used" ) );
	}

	vehicle->speedMode = VEH_SPEED_RESUME;
	vehicle->speedAccel = Scr_GetFloat( 0 ) * MPH_TO_UPS;
	if ( vehicle->speedAccel < 0 ) {
		Scr_ParamError( 0, "Cannot set negative acceleration on vehicle" );
	}
}

void CMD_VEH_JoltBody( unsigned int entref ) {
	gentity_t *ent;
	int numParam;
	vec3_t pos;
	vec3_t dir;
	float intensity;
	float speedFrac;
	float decel;

	ent = VEH_GetEntity( entref );
	numParam = Scr_GetNumParam();
	Scr_GetVector( 0, pos );
	intensity = Scr_GetFloat( 1 );

	if ( numParam > 2 ) {
		speedFrac = Scr_GetFloat( 2 );
		if ( speedFrac < 0 || speedFrac > 1.0f ) {
			Scr_ParamError( 2, "Speed fraction must be between [0,1]" );
		}
		decel = Scr_GetFloat( 3 ) * MPH_TO_UPS;
		if ( decel < 0 ) {
			Scr_ParamError( 3, "Deceleration can't be negative" );
		}
	} else {
		speedFrac = 0;
		decel = 0;
	}

	VectorSubtract( ent->r.currentOrigin, pos, dir );
	VectorNormalize( dir );
	VEH_JoltBody( ent, dir, intensity, speedFrac, decel );
}

void CMD_VEH_FreeVehicle( unsigned int entref ) {
	gentity_t *ent;

	ent = VEH_GetEntity( entref );
	G_FreeVehicle( ent );
	ent->s.eType = ET_VEHICLE_CORPSE;
	Scr_SetString( &ent->classname, scr_const.script_vehicle_corpse );
	Scr_Notify( ent, scr_const.death, 0 );
	Scr_FreeEntityNum( ent->s.number, 0 );
}

void CMD_VEH_GetWheelSurface( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	unsigned short wheelName;
	int wheel;
	int surfType;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];
	wheelName = Scr_GetConstString( 0 );
	wheel = 0;

	if ( info->type != VEH_TANK && info->type != VEH_4WHEEL ) {
		Scr_Error( va( "Vehicle type [%s] has no wheels\n", info->name ) );
	}

	if ( wheelName == scr_const.front_left ) {
		wheel = 0;
	} else if ( wheelName == scr_const.front_right ) {
		wheel = 1;
	} else if ( wheelName == scr_const.back_left ) {
		wheel = 2;
	} else if ( wheelName == scr_const.back_right ) {
		wheel = 3;
	} else if ( wheelName == scr_const.middle_left ) {
		wheel = 4;
	} else if ( wheelName == scr_const.middle_right ) {
		wheel = 5;
	} else {
		Scr_ParamError( 0, "Valid wheel names are: [front_left, front_right, back_left, back_right, middle_left, middle_right]\n" );
	}

	if ( info->type == VEH_4WHEEL && wheel > 3 ) {
		Scr_ParamError( 0, "Vehicle has no middle wheels\n" );
	}

	surfType = vehicle->phys.wheelSurfType[wheel];
	if ( surfType ) {
		Scr_AddString( trap_SurfaceTypeToName( surfType ) );
	} else {
		Scr_AddString( "none" );
	}
}

void CMD_VEH_GetSpeedMPH( unsigned int entref ) {
	gentity_t *ent;

	ent = VEH_GetEntity( entref );
	Scr_AddFloat( ent->speed * UPS_TO_MPH );
}

void CMD_VEH_GetVehicleOwner( unsigned int entref ) {
	gentity_t *ent;

	ent = VEH_GetEntity( entref );
	if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
		Scr_AddEntity( &g_entities[ent->r.ownerNum] );
	}
}

void CMD_VEH_MakeVehicleUsable( unsigned int entref ) {
	gentity_t *ent;

	ent = VEH_GetEntity( entref );
	ent->spawnflags |= 1;
	ent->r.contents |= VEH_USABLE_CONTENTS;
}

void CMD_VEH_MakeVehicleUnusable( unsigned int entref ) {
	gentity_t *ent;

	ent = VEH_GetEntity( entref );
	if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
		Scr_Error( va( "Vehicle is already in use" ) );
	}

	ent->spawnflags &= ~1;
	ent->r.contents &= ~VEH_USABLE_CONTENTS;
}

void CMD_VEH_AddVehicleToCompass( unsigned int entref ) {
	VEH_GetEntity( entref )->scr_vehicle->onCompass = qtrue;
}

void CMD_VEH_RemoveVehicleFromCompass( unsigned int entref ) {
	VEH_GetEntity( entref )->scr_vehicle->onCompass = qfalse;
}

void CMD_VEH_StartEngineSound( unsigned int entref ) {
	VEH_GetEntity( entref )->scr_vehicle->engineSndOn = qtrue;
}

void CMD_VEH_StopEngineSound( unsigned int entref ) {
	VEH_GetEntity( entref )->scr_vehicle->engineSndOn = qfalse;
}

void CMD_VEH_SetTurretTargetVec( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;
	vec3_t target;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->health <= 0.0f ) {
		Scr_Error( va( "Vehicle must have health to control the turret" ) );
	}

	vehicle->hasTarget = qtrue;
	vehicle->targetEnt = ENTITYNUM_NONE;
	Scr_GetVector( 0, target );
	VectorCopy( target, vehicle->targetOrigin );
	vehicle->targetOffset[0] = 0;
	vehicle->targetOffset[1] = 0;
	vehicle->targetOffset[2] = 0;
}

void CMD_VEH_SetTurretTargetEnt( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;
	gentity_t *target;
	vec3_t offset;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->health <= 0.0f ) {
		Scr_Error( va( "Vehicle must have health to control the turret" ) );
	}

	target = Scr_GetEntity( 0 );
	vehicle->hasTarget = qtrue;
	vehicle->targetEnt = target ? target->s.number : ENTITYNUM_NONE;
	Scr_GetVector( 1, offset );
	vehicle->targetOrigin[0] = 0;
	vehicle->targetOrigin[1] = 0;
	vehicle->targetOrigin[2] = 0;
	VectorCopy( offset, vehicle->targetOffset );
}

void CMD_VEH_ClearTurretTarget( unsigned int entref ) {
	scr_vehicle_t *vehicle;

	vehicle = VEH_GetEntity( entref )->scr_vehicle;
	vehicle->hasTarget = qfalse;
	vehicle->targetEnt = ENTITYNUM_NONE;
	vehicle->targetOrigin[0] = 0;
	vehicle->targetOrigin[1] = 0;
	vehicle->targetOrigin[2] = 0;
	vehicle->targetOffset[0] = 0;
	vehicle->targetOffset[1] = 0;
	vehicle->targetOffset[2] = 0;
}

/*
================
CMD_VEH_FireTurret

Fires the turret weapon from each flash tag.  A driver's shot goes where the
view points, within 10 degrees of the barrel.
================
*/
void CMD_VEH_FireTurret( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;
	vehicle_info_t *info;
	weaponParms wp;
	float barrelMat[4][4];
	float flashMat[4][4];
	vec3_t flashAngles;
	vec3_t dirAngles;
	vec3_t delta;
	vec3_t recoil;
	int numFlashes;
	int flashIdx;
	int event;
	int i;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	info = &s_vehicleInfo[vehicle->infoIdx];

	if ( ent->health <= 0.0f ) {
		Scr_Error( va( "Vehicle must have health to control the turret" ) );
	}

	if ( !ent->s.weapon ) {
		Scr_Error( va( "No weapon specified for [%s]\n", SL_ConvertToString( ent->targetname ) ) );
	}

	wp.weapInfo = BG_GetInfoForWeapon( ent->s.weapon );
	if ( wp.weapInfo->weaponType != WEAPTYPE_BULLET && wp.weapInfo->weaponType != WEAPTYPE_PROJECTILE ) {
		Scr_Error( va( "Vehicles only support bullet and projectile weapons\n" ) );
	}

	if ( vehicle->barrelBone < 0 ) {
		Scr_Error( va( "No tag_barrel for [%s]\n", SL_ConvertToString( ent->targetname ) ) );
	}
	G_DObjGetWorldBoneIndexMatrix( ent, vehicle->barrelBone, barrelMat[0] );

	if ( info->quadBarrel ) {
		numFlashes = 2;
		flashIdx = vehicle->altBarrel ? 2 : 0;
		event = vehicle->altBarrel ? EV_FIRE_QUADBARREL_2 : EV_FIRE_QUADBARREL_1;
	} else {
		numFlashes = 1;
		flashIdx = 0;
		event = EV_FIRE_WEAPON;
	}

	for ( i = 0 ; i < numFlashes ; i++ ) {
		if ( !G_DObjGetWorldTagMatrix( ent, s_flashTags[flashIdx + i], flashMat[0] ) ) {
			Scr_Error( va( "No %s for [%s]\n", s_flashTags[flashIdx + i], SL_ConvertToString( ent->targetname ) ) );
		}

		if ( ent->r.ownerNum != ENTITYNUM_NONE && numFlashes == 1 && !vehicle->turretBlocked ) {
			VectorSubtract( vehicle->targetOrigin, flashMat[3], wp.gunForward );
			VectorNormalize( wp.gunForward );
			vectoangles( flashMat[0], flashAngles );
			vectoangles( wp.gunForward, dirAngles );

			AnglesSubtract( flashAngles, dirAngles, delta );
			delta[PITCH] = ( delta[PITCH] < -10.0f ) ? -10.0f : ( ( delta[PITCH] > 10.0f ) ? 10.0f : delta[PITCH] );
			delta[YAW] = ( delta[YAW] < -10.0f ) ? -10.0f : ( ( delta[YAW] > 10.0f ) ? 10.0f : delta[YAW] );
			delta[ROLL] = 0;
			AnglesSubtract( flashAngles, delta, flashAngles );
			AngleVectors( flashAngles, wp.gunForward, NULL, NULL );
		} else {
			VectorCopy( flashMat[0], wp.gunForward );
		}

		VectorCopy( wp.gunForward, wp.forward );
		VectorCopy( flashMat[1], wp.right );
		VectorCopy( flashMat[2], wp.up );
		if ( vehicle->turretBlocked ) {
			// fire from inside the barrel
			VectorMA( flashMat[3], -vehicle->barrelLength, wp.gunForward, wp.muzzleTrace );
		} else {
			VectorCopy( flashMat[3], wp.muzzleTrace );
		}

		if ( wp.weapInfo->weaponType == WEAPTYPE_BULLET ) {
			Bullet_Fire( &wp, ent, ent, 0, wp.weapInfo->damage );
		} else {
			Weapon_RocketLauncher_Fire( ent, &wp, 0 );
		}
	}

	G_AddEvent( ent, event, 0 );

	// recoil
	VectorNegate( barrelMat[0], recoil );
	VEH_JoltBody( ent, recoil, 1.0f, 0, 0 );

	vehicle->fireTime = wp.weapInfo->fireTime;
	vehicle->altBarrel = !vehicle->altBarrel;
}

void CMD_VEH_IsTurretReady( unsigned int entref ) {
	gentity_t *ent;
	scr_vehicle_t *vehicle;

	ent = VEH_GetEntity( entref );
	vehicle = ent->scr_vehicle;
	if ( ent->active != 2 ) {
		Scr_Error( va( "Must be called on a player controlled vehicle" ) );
	}

	if ( vehicle->fireTime <= 0 ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}
