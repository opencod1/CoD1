// bg_pmove.c -- both games player movement code
// takes a playerstate and a usercmd as input and returns a modifed playerstate

#include "bg_local.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// float bit helpers
float PM_FloatAbs( float value ) {
	int bits;

	bits = *(int *)&value & 0x7FFFFFFF;
	return *(float *)&bits;
}

int PM_FloatIsNegative( float value ) {
	return *(int *)&value < 0;
}

int PM_FloatSign( float value ) {
	return 1 - PM_FloatIsNegative( value ) * 2;
}

float VectorNormalize2( const vec3_t v, vec3_t out );
float VectorNormalize2D( vec3_t v );
float vectoyaw( const vec3_t vec );
void vectoangles( const vec3_t value1, vec3_t angles );
float AngleNormalize180( float angle );
float AngleNormalize360Accurate( float angle );
float AngleNormalize180Accurate( float angle );
float AngleDelta( float angle1, float angle2 );
float PitchForYawOnNormal( float yaw, const vec3_t normal );
void ProjectPointOnPlane( const vec3_t vDir, vec3_t vProj, const vec3_t point );
void Com_Printf( const char *fmt, ... );
void trap_SnapVector( float *v );
extern const vec4_t colorWhite;
void trap_AddDebugLine( const vec3_t start, const vec3_t end, const vec3_t color,
						int depthTest, int duration );

// the prone view clamp can draw itself in both games
#ifdef CGAMEDLL
#define G_DebugArc          CG_DebugArc
#define g_debugProneCheck   cg_debugProneCheck
#endif

void G_DebugArc( const vec3_t origin, float radius, float startAngle, float endAngle,
				 const vec3_t color, int depthTest, int duration );

void BG_UpdateConditionValue( int client, int condition, int value, qboolean checkConversion );
void BG_AnimUpdatePlayerStateConditions( pmove_t *pmove );

extern vmCvar_t bg_viewheight_standing;
extern vmCvar_t bg_ladder_yawcap;
extern vmCvar_t bg_prone_yawcap;
extern vmCvar_t bg_foliagesnd_minspeed;
extern vmCvar_t bg_foliagesnd_maxspeed;
extern vmCvar_t bg_foliagesnd_slowinterval;
extern vmCvar_t bg_foliagesnd_fastinterval;
extern vmCvar_t bg_foliagesnd_resetinterval;
extern vmCvar_t bg_fallDamageMinHeight;
extern vmCvar_t bg_fallDamageMaxHeight;
extern vmCvar_t g_debugProneCheck;

// usercmd_t button bits used here
#define BUTTON_TALK         0x2
#define WBUTTON_STUNNED     0x4
#define WBUTTON_NOSTANCEEVENT   0x2 // held-stance repeat; suppresses the blocked-stance event

// PM_GetEffectiveStance results
#define PM_EFF_STANCE_DEFAULT   0
#define PM_EFF_STANCE_PRONE     1
#define PM_EFF_STANCE_DUCKED    2

#define MIN_WALK_NORMAL     0.7f    // can't walk on very steep slopes

// landing from a jump slows the player down for a while
#define JUMP_LAND_SLOWDOWN_TIME     1700
#define JUMP_LAND_FRICTION_TIME     1800

pmove_t     *pm;
pml_t pml;

// movement parameters
const float pm_stopspeed        = 100;
const float pm_ladderScale      = 0.5f;
const float pm_ladderPushOff    = 128;
const int pm_ladderJumpTime     = 300;
const float pm_waterSwimScale   = 0.5f;
const float pm_waterWadeScale   = 0.7f;
const float pm_prone_accelerate = 19;
const float pm_ducked_accelerate = 12;
const float pm_accelerate       = 9;
const float pm_airaccelerate    = 1;
const float pm_wateraccelerate  = 4;
const float pm_flyaccelerate    = 8;
const float pm_friction         = 5.5f;
const float pm_waterfriction    = 1;
const float pm_ladderfriction   = 16;
const float pm_spectatorfriction = 5.0f;
const float pm_shellshockScale  = 0.4f;

// the neighbors PM_CorrectAllSolid jitters through
const vec3_t pm_correctSolidOffsets[26] = {
	{  0,  0,  1 }, { -1,  0,  1 }, {  0, -1,  1 }, {  1,  0,  1 },
	{  0,  1,  1 }, { -1,  0,  0 }, {  0, -1,  0 }, {  1,  0,  0 },
	{  0,  1,  0 }, {  0,  0, -1 }, { -1,  0, -1 }, {  0, -1, -1 },
	{  1,  0, -1 }, {  0,  1, -1 }, { -1, -1,  1 }, {  1, -1,  1 },
	{  1,  1,  1 }, { -1,  1,  1 }, { -1, -1,  0 }, {  1, -1,  0 },
	{  1,  1,  0 }, { -1,  1,  0 }, { -1, -1, -1 }, {  1, -1, -1 },
	{  1,  1, -1 }, { -1,  1, -1 }
};

int c_pmove = 0;

// one row of a viewheight interpolation table
typedef struct viewLerpWaypoint_s {
	int iFrac;
	float fViewHeight;
	int iOffset;
} viewLerpWaypoint_t;

#define PM_LERP_TABLE_END   -1

static float PM_GetViewHeightLerp( int toViewheight, int fromViewheight );

/*
===============
PM_trace

A trace that starts inside another player touches that player and
then ignores bodies for the rest of the move
===============
*/
void PM_trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs,
			   const vec3_t end, int passEntityNum, int contentMask ) {
	pm->trace( results, start, mins, maxs, end, passEntityNum, contentMask );

	if ( results->startsolid && ( results->contents & CONTENTS_BODY ) ) {
		PM_AddTouchEnt( results->entityNum );
		pm->tracemask &= ~CONTENTS_BODY;
		pm->trace( results, start, mins, maxs, end, passEntityNum, contentMask & ~CONTENTS_BODY );
	}
}

/*
===============
PM_AddEvent
===============
*/
void PM_AddEvent( int newEvent ) {
	BG_AddPredictableEventToPlayerstate( newEvent, 0, pm->ps );
}

/*
===============
PM_AddTouchEnt
===============
*/
void PM_AddTouchEnt( int entityNum ) {
	int i;

	if ( entityNum == ENTITYNUM_WORLD ) {
		return;
	}
	if ( pm->numtouch == MAXTOUCH ) {
		return;
	}

	// see if it is already added
	for ( i = 0 ; i < pm->numtouch ; i++ ) {
		if ( pm->touchents[ i ] == entityNum ) {
			return;
		}
	}

	// add it
	pm->touchents[pm->numtouch] = entityNum;
	pm->numtouch++;
}

/*
==================
PM_ClipVelocity

Slide off of the impacting surface
==================
*/
void PM_ClipVelocity( const vec3_t in, const vec3_t normal, vec3_t out, float overbounce ) {
	float backoff;
	float change;
	int i;

	backoff = DotProduct( in, normal );

	if ( backoff < 0 ) {
		backoff *= overbounce;
	} else {
		backoff /= overbounce;
	}

	for ( i = 0 ; i < 3 ; i++ ) {
		change = normal[i] * backoff;
		out[i] = in[i] - change;
	}
}

/*
==============
PM_GetEffectiveStance

0 standing, 1 prone, 2 crouched, from the view height being moved to
==============
*/
int PM_GetEffectiveStance( const playerState_t *ps ) {
	if ( ps->viewHeightTarget == ps->crouchViewHeight ) {
		return PM_EFF_STANCE_DUCKED;
	}
	if ( ps->viewHeightTarget == ps->proneViewHeight ) {
		return PM_EFF_STANCE_PRONE;
	}
	return PM_EFF_STANCE_DEFAULT;
}

/*
==============
PM_GetSlowdownFriction

Extra ground friction while landing from a jump, fading out over pm_time
==============
*/
float PM_GetSlowdownFriction( void ) {
	if ( pm->ps->pm_time >= JUMP_LAND_SLOWDOWN_TIME ) {
		return 2.5f;
	}
	return 1.0f + pm->ps->pm_time * ( 1.5f / JUMP_LAND_SLOWDOWN_TIME );
}

/*
==============
PM_GetJumpFactor

Reduced jump height right after landing from a jump
==============
*/
float PM_GetJumpFactor( void ) {
	if ( pm->ps->pm_time >= JUMP_LAND_SLOWDOWN_TIME ) {
		return 2.5f;
	}
	return 1.0f + pm->ps->pm_time * ( 1.5f / JUMP_LAND_SLOWDOWN_TIME );
}

/*
==================
PM_Friction

Handles both ground friction and water friction
==================
*/
static void PM_Friction( void ) {
	vec3_t vec;
	float   *vel;
	float speed, newspeed, control;
	float drop;

	vel = pm->ps->velocity;

	VectorCopy( vel, vec );
	if ( pml.walking ) {
		vec[2] = 0; // ignore slope movement
	}

	speed = VectorLength( vec );
	if ( speed < 1 ) {
		VectorClear( vel );
		return;
	}

	drop = 0;

	// apply ground friction
	if ( pm->waterlevel <= 1 ) {
		if ( pml.walking && !( pml.groundTrace.surfaceFlags & SURF_SLICK ) ) {
			// if getting knocked back, no friction
			if ( !( pm->ps->pm_flags & PMF_TIME_KNOCKBACK ) ) {
				control = speed < pm_stopspeed ? pm_stopspeed : speed;
				if ( pm->ps->pm_flags & PMF_TIME_LAND ) {
					control *= 0.3f;
				} else if ( pm->ps->pm_flags & PMF_TIME_HARDLAND ) {
					if ( pm->ps->pm_time <= JUMP_LAND_FRICTION_TIME ) {
						control *= PM_GetSlowdownFriction();
					} else {
						pm->ps->pm_flags &= ~PMF_TIME_HARDLAND;
						pm->ps->fJumpPeak = 0;
					}
				}
				drop += control * pm_friction * pml.frametime;
			}
		}
	}

	// apply water friction even if just wading
	if ( pm->waterlevel ) {
		drop += speed * pm_waterfriction * pm->waterlevel * pml.frametime;
	}

	if ( pm->ps->pm_type == PM_SPECTATOR ) {
		drop += speed * pm_spectatorfriction * pml.frametime;
	}

	// scale the velocity
	newspeed = speed - drop;
	if ( newspeed < 0 ) {
		newspeed = 0;
	}
	newspeed /= speed;

	vel[0] *= newspeed;
	vel[1] *= newspeed;
	vel[2] *= newspeed;
}

/*
==============
PM_Accelerate

Handles user intended acceleration
==============
*/
static void PM_Accelerate( const vec3_t wishdir, float wishspeed, float accel ) {
	float addspeed, accelspeed, currentspeed, control;

	currentspeed = DotProduct( pm->ps->velocity, wishdir );
	addspeed = wishspeed - currentspeed;
	if ( addspeed <= 0 ) {
		return;
	}
	control = wishspeed < pm_stopspeed ? pm_stopspeed : wishspeed;
	accelspeed = control * pml.frametime * accel;
	if ( accelspeed > addspeed ) {
		accelspeed = addspeed;
	}
	if ( pm->ps->groundEntityNum != ENTITYNUM_NONE ) {
		float frictionScale;

		frictionScale = 1.0f / pm->ps->friction;
		accelspeed *= frictionScale;
	}
	if ( accelspeed > addspeed ) {
		accelspeed = addspeed;
	}

	VectorMA( pm->ps->velocity, accelspeed, wishdir, pm->ps->velocity );
}

/*
============
PM_CmdScale

Returns the scale factor to apply to cmd movements
This allows the clients to use axial -127 to 127 values for all directions
without getting a sqrt(2) distortion in speed.
============
*/
static float PM_CmdScale( const usercmd_t *cmd ) {
	int max;
	float scale;
	float total;

	max = abs( cmd->forwardmove );
	if ( abs( cmd->rightmove ) > max ) {
		max = abs( cmd->rightmove );
	}
	if ( abs( cmd->upmove ) > max ) {
		max = abs( cmd->upmove );
	}
	if ( !max ) {
		return 0;
	}

	total = sqrt( cmd->forwardmove * cmd->forwardmove
				  + cmd->rightmove * cmd->rightmove
				  + cmd->upmove * cmd->upmove );
	scale = (float)pm->ps->speed * max / ( total * 127.0f );

	// leaning slows the player to walking speed
	if ( ( pm->ps->pm_flags & PMF_WALKING ) || pm->ps->leanf != 0 ) {
		scale *= pm->ps->walkSpeedScale;
	} else {
		scale *= pm->ps->runSpeedScale;
	}

	if ( pm->ps->pm_type == PM_NOCLIP ) {
		scale *= 3;
	}
	if ( pm->ps->pm_type == PM_UFO ) {
		scale *= 6;
	}

	return scale;
}

/*
============
PM_CmdScale_Walk

PM_CmdScale for walking: there is no upmove, and moving backwards or sideways,
the stance and the weapon slow the player down.
============
*/
static float PM_CmdScale_Walk( const usercmd_t *cmd ) {
	int fmove, smove;
	float forwardTerm, moveMag;
	float strafeTerm;
	float base;
	float scale;
	float lerp;
	int effectiveStance;
	const weaponFileInfo_t *weaponInfo;

	fmove = cmd->forwardmove;
	if ( cmd->forwardmove < 0 ) {
		forwardTerm = fabs( fmove * pm->ps->backSpeedScale );
	} else {
		forwardTerm = fabs( fmove );
	}
	smove = cmd->rightmove;

	strafeTerm = fabs( smove * pm->ps->strafeSpeedScale );

	if ( forwardTerm > strafeTerm ) {
		moveMag = forwardTerm;
	} else {
		moveMag = strafeTerm;
	}
	if ( moveMag == 0 ) {
		return 0;
	}

	scale = pm->ps->speed * moveMag
			/ ( (float)( sqrt( fmove * fmove + smove * smove ) ) * 127.0f );

	if ( ( pm->ps->pm_flags & PMF_WALKING ) || pm->ps->leanf != 0 ) {
		base = scale * pm->ps->walkSpeedScale;
	} else {
		base = scale * pm->ps->runSpeedScale;
	}

	if ( pm->ps->pm_type == PM_NOCLIP ) {
		scale = base * 3;
	} else if ( pm->ps->pm_type == PM_UFO ) {
		scale = base * 6;
	} else {
		effectiveStance = PM_GetEffectiveStance( pm->ps );

		lerp = PM_GetViewHeightLerp( pm->ps->crouchViewHeight, pm->ps->proneViewHeight );
		if ( lerp != 0 ) {
			scale = ( ( 1.0f - lerp ) * pm->ps->crouchSpeedScale
					  + lerp * pm->ps->proneSpeedScale ) * base;
		} else {
			lerp = PM_GetViewHeightLerp( pm->ps->proneViewHeight, pm->ps->crouchViewHeight );
			if ( lerp != 0 ) {
				scale = ( ( 1.0f - lerp ) * pm->ps->proneSpeedScale
						  + lerp * pm->ps->crouchSpeedScale ) * base;
			} else if ( effectiveStance == PM_EFF_STANCE_PRONE ) {
				scale = base * pm->ps->proneSpeedScale;
			} else if ( effectiveStance == PM_EFF_STANCE_DUCKED ) {
				scale = base * pm->ps->crouchSpeedScale;
			} else {
				scale = base;
			}
		}

		if ( pm->waterlevel ) {
			scale *= 1.0f - ( pm->waterlevel / 3.0f ) * ( 1.0f - pm_waterSwimScale );
		}
	}

	if ( pm->ps->weapon ) {
		weaponInfo = BG_GetInfoForWeapon( pm->ps->weapon );
		if ( weaponInfo->moveSpeedScale > 0 ) {
			scale *= weaponInfo->moveSpeedScale;
		}
	}

	if ( cmd->wbuttons & WBUTTON_STUNNED ) {
		scale *= pm_shellshockScale;
	}

	return scale;
}

/*
================
PM_SetMovementDir

Determine the rotation of the legs reletive
to the facing dir
================
*/
static void PM_SetMovementDir( void ) {
	vec3_t moved;
	vec3_t dir;
	float len;
	int movementDir;

	if ( ( pm->ps->pm_flags & PMF_PRONE ) && !( pm->ps->eFlags & EF_TURRET_ACTIVE ) ) {
		movementDir = (int)AngleDelta( pm->ps->proneDirection, pm->ps->viewangles[YAW] );
		if ( abs( movementDir ) > 90 ) {
			movementDir = movementDir > 0 ? 90 : -90;
		}
		pm->ps->movementDir = (signed char)movementDir;
		return;
	}

	if ( pm->ps->pm_flags & PMF_LADDER ) {
		movementDir = (int)AngleDelta( vectoyaw( pm->ps->vLadderVec ) + 180.0f, pm->ps->viewangles[YAW] );
		if ( abs( movementDir ) > 90 ) {
			movementDir = movementDir > 0 ? 90 : -90;
		}
		pm->ps->movementDir = (signed char)movementDir;
		return;
	}

	VectorSubtract( pm->ps->origin, pml.previous_origin, moved );
	if ( ( pm->cmd.forwardmove || pm->cmd.rightmove )
		 && pm->ps->groundEntityNum != ENTITYNUM_NONE
		 && ( len = VectorLength( moved ) ) != 0
		 && pml.frametime * 5.0f < len ) {
		VectorNormalize2( moved, dir );
		vectoangles( dir, dir );

		movementDir = (int)AngleDelta( dir[YAW], pm->ps->viewangles[YAW] );
		if ( pm->cmd.forwardmove < 0 ) {
			movementDir = (int)AngleNormalize180( movementDir + 180.0f );
		}
		if ( abs( movementDir ) > 90 ) {
			movementDir = movementDir > 0 ? 90 : -90;
		}
		pm->ps->movementDir = (signed char)movementDir;
	} else {
		pm->ps->movementDir = 0;
	}
}

/*
=============
PM_GroundSurfaceType
=============
*/
static int PM_GroundSurfaceType( void ) {
	if ( pml.groundTrace.surfaceFlags & SURF_NOSTEPS ) {
		return 0;
	}
	return SURF_TYPE( pml.groundTrace.surfaceFlags );
}

/*
=============
PM_JumpForSurface
=============
*/
static int PM_JumpForSurface( void ) {
	int surftype;

	if ( pm->ps->pm_flags & PMF_LADDER ) {
		return EV_JUMP_METAL;
	}
	surftype = PM_GroundSurfaceType();
	if ( !surftype ) {
		return 0;
	}
	return EV_JUMP_DEFAULT + surftype;
}

/*
=============
PM_Jump

Leave the ground with enough speed to rise height units.  Jumping again
soon after landing from a jump goes less high.
=============
*/
static void PM_Jump( float height ) {
	float velocitySqrd;

	pml.groundPlane = qfalse;       // jumping away
	pml.almostGroundPlane = qfalse;
	pml.walking = qfalse;

	pm->ps->groundEntityNum = ENTITYNUM_NONE;

	velocitySqrd = pm->ps->gravity * ( height + height );
	if ( ( pm->ps->pm_flags & PMF_TIME_HARDLAND ) && pm->ps->pm_time <= JUMP_LAND_FRICTION_TIME ) {
		velocitySqrd /= PM_GetJumpFactor();
	}
	pm->ps->velocity[2] = sqrt( velocitySqrd );

	pm->ps->pm_flags |= PMF_TIME_HARDLAND | PMF_JUMP_HELD;
	pm->ps->pm_time = 0;
	pm->ps->fJumpPeak = pm->ps->origin[2];
}

/*
=============
PM_CheckJump
=============
*/
static qboolean PM_CheckJump( void ) {
	vec3_t flatforward;
	vec3_t pushoff;
	float dot;

	if ( pm->cmd.serverTime - pm->ps->jumpTime < 500 ) {
		return qfalse;
	}

	if ( pm->ps->pm_flags & PMF_RESPAWNED ) {
		return qfalse;
	}
	if ( PM_GetEffectiveStance( pm->ps ) != PM_EFF_STANCE_DEFAULT ) {
		return qfalse;
	}
	if ( pm->cmd.upmove < 10 ) {
		// not holding jump
		return qfalse;
	}

	// must wait for jump to be released
	if ( pm->ps->pm_flags & PMF_JUMP_HELD ) {
		// clear upmove so cmdscale doesn't lower running speed
		pm->cmd.upmove = 0;
		return qfalse;
	}

	PM_Jump( JUMP_HEIGHT );

	if ( pm->ps->pm_flags & PMF_LADDER ) {
		// push away from the ladder
		pm->ps->velocity[2] *= 0.75f;

		flatforward[0] = pml.forward[0];
		flatforward[1] = pml.forward[1];
		flatforward[2] = 0;
		VectorNormalize( flatforward );

		if ( DotProduct( pml.forward, pm->ps->vLadderVec ) < 0 ) {
			dot = DotProduct( flatforward, pm->ps->vLadderVec ) * -2.0f;
			VectorMA( flatforward, dot, pm->ps->vLadderVec, pushoff );
			VectorNormalize( pushoff );
		} else {
			VectorCopy( flatforward, pushoff );
		}

		pm->ps->velocity[0] = pm_ladderPushOff * pushoff[0];
		pm->ps->velocity[1] = pm_ladderPushOff * pushoff[1];
		pm->ps->pm_flags &= ~PMF_LADDER;
	}

	PM_AddEvent( PM_JumpForSurface() );

	pm->ps->aimSpreadScale += 64.0f;
	if ( pm->ps->aimSpreadScale > 255.0f ) {
		pm->ps->aimSpreadScale = 255.0f;
	}

	if ( pm->cmd.forwardmove >= 0 ) {
		BG_AnimScriptEvent( pm->ps, ANIM_ET_JUMP, qfalse, qtrue );
	} else {
		BG_AnimScriptEvent( pm->ps, ANIM_ET_JUMPBK, qfalse, qtrue );
	}

	return qtrue;
}

/*
===================
PM_FlyMove

Only with the flight powerup
===================
*/
static void PM_FlyMove( void ) {
	int i;
	vec3_t wishvel;
	float wishspeed;
	vec3_t wishdir;
	float scale;
	float up;

	// normal slowdown
	PM_Friction();

	scale = PM_CmdScale( &pm->cmd );

	//
	// user intentions
	//
	if ( !scale ) {
		wishvel[0] = 0;
		wishvel[1] = 0;
		up = 0;
	} else {
		for ( i = 0 ; i < 2 ; i++ ) {
			wishvel[i] = ( pm->cmd.forwardmove * pml.forward[i]
						   + pm->cmd.rightmove * pml.right[i] ) * scale;
		}
		up = ( pm->cmd.forwardmove * pml.forward[2]
			   + pm->cmd.rightmove * pml.right[2] ) * scale;
		up += pm->cmd.upmove * scale;
	}

	// the lean keys move up and down, unless the player is frozen
	if ( pm->ps->speed ) {
		up = up - ( ( pm->cmd.wbuttons & WBUTTON_LEANRIGHT ) << 4 )
			 + ( ( pm->cmd.wbuttons & WBUTTON_LEANLEFT ) << 4 );
	}
	wishvel[2] = up;

	VectorCopy( wishvel, wishdir );
	wishspeed = VectorNormalize( wishdir );

	PM_Accelerate( wishdir, wishspeed, pm_flyaccelerate );

	PM_StepSlideMove( qfalse );
}

/*
===================
PM_AirMove
===================
*/
static void PM_AirMove( void ) {
	int i;
	vec3_t wishvel;
	float fmove, smove;
	vec3_t wishdir;
	float wishspeed;
	float scale;
	usercmd_t cmd;

	PM_Friction();

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;

	cmd = pm->cmd;
	scale = PM_CmdScale( &cmd );

	// project moves down to flat plane
	pml.forward[2] = 0;
	pml.right[2] = 0;
	VectorNormalize( pml.forward );
	VectorNormalize( pml.right );

	for ( i = 0 ; i < 2 ; i++ ) {
		wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
	}
	wishvel[2] = 0;

	VectorCopy( wishvel, wishdir );
	wishspeed = VectorNormalize( wishdir );
	wishspeed *= scale;

	// not on ground, so little effect on velocity
	PM_Accelerate( wishdir, wishspeed, pm_airaccelerate );

	// we may have a ground plane that is very steep, even
	// though we don't have a groundentity
	// slide along the steep plane
	if ( pml.groundPlane ) {
		PM_ClipVelocity( pm->ps->velocity, pml.groundTrace.normal, pm->ps->velocity, OVERCLIP );
	}

	PM_StepSlideMove( qtrue );

	PM_SetMovementDir();
}

/*
===================
PM_WalkMove
===================
*/
static void PM_WalkMove( void ) {
	int i;
	vec3_t wishvel;
	float fmove, smove;
	vec3_t wishdir;
	float wishspeed;
	float scale;
	usercmd_t cmd;
	float accelerate;
	float vel;
	vec3_t oldVel;
	int effectiveStance;

	// slow down when landing from a jump, more after a fall
	if ( pm->ps->pm_flags & PMF_TIME_HARDLAND ) {
		if ( pm->ps->pm_time > JUMP_LAND_FRICTION_TIME ) {
			pm->ps->pm_flags &= ~PMF_TIME_HARDLAND;
			pm->ps->fJumpPeak = 0;
			VectorScale( pm->ps->velocity, 0.65f, pm->ps->velocity );
		} else if ( !pm->ps->pm_time ) {
			if ( pm->ps->fJumpPeak + 18 > pm->ps->origin[2] ) {
				pm->ps->pm_time = JUMP_LAND_FRICTION_TIME;
				VectorScale( pm->ps->velocity, 0.65f, pm->ps->velocity );
			} else {
				pm->ps->pm_time = 1200;
				VectorScale( pm->ps->velocity, 0.5f, pm->ps->velocity );
			}
		}
	}

	if ( PM_CheckJump() ) {
		// jumped away
		PM_AirMove();
		pm->ps->jumpTime = pm->cmd.serverTime;
		return;
	}

	PM_Friction();

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;

	cmd = pm->cmd;
	scale = PM_CmdScale_Walk( &cmd );

	// project moves down to flat plane
	pml.forward[2] = 0;
	pml.right[2] = 0;

	// project the forward and right directions onto the ground plane
	PM_ClipVelocity( pml.forward, pml.groundTrace.normal, pml.forward, OVERCLIP );
	PM_ClipVelocity( pml.right, pml.groundTrace.normal, pml.right, OVERCLIP );
	VectorNormalize( pml.forward );
	VectorNormalize( pml.right );

	for ( i = 0 ; i < 3 ; i++ ) {
		wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
	}

	VectorCopy( wishvel, wishdir );
	wishspeed = VectorNormalize( wishdir );
	wishspeed *= scale;

	effectiveStance = PM_GetEffectiveStance( pm->ps );

	// when a player gets hit, they temporarily lose
	// full control, which allows them to be moved a bit
	if ( ( pml.groundTrace.surfaceFlags & SURF_SLICK )
		 || ( pm->ps->pm_flags & PMF_TIME_KNOCKBACK ) ) {
		accelerate = pm_airaccelerate;
	} else if ( effectiveStance == PM_EFF_STANCE_PRONE ) {
		accelerate = pm_prone_accelerate;
	} else if ( effectiveStance == PM_EFF_STANCE_DUCKED ) {
		accelerate = pm_ducked_accelerate;
	} else {
		accelerate = pm_accelerate;
	}

	if ( pm->ps->pm_flags & PMF_TIME_LAND ) {
		accelerate *= 0.25f;
	}

	PM_Accelerate( wishdir, wishspeed, accelerate );

	if ( ( pml.groundTrace.surfaceFlags & SURF_SLICK )
		 || ( pm->ps->pm_flags & PMF_TIME_KNOCKBACK ) ) {
		pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
	}

	vel = VectorLength( pm->ps->velocity );

	VectorCopy( pm->ps->velocity, oldVel );

	// slide along the ground plane
	PM_ClipVelocity( pm->ps->velocity, pml.groundTrace.normal, pm->ps->velocity, OVERCLIP );

	// don't decrease velocity when going up or down a slope, but only if the
	// clip did not turn the move around
	if ( DotProduct( oldVel, pm->ps->velocity ) > 0 ) {
		VectorNormalize( pm->ps->velocity );
		VectorScale( pm->ps->velocity, vel, pm->ps->velocity );
	}

	// don't do anything if standing still
	if ( pm->ps->velocity[0] != 0 || pm->ps->velocity[1] != 0 ) {
		PM_StepSlideMove( qfalse );
	}

	PM_SetMovementDir();
}

/*
==============
PM_DeadMove
==============
*/
static void PM_DeadMove( void ) {
	float speed;
	float forward;

	if ( !pml.walking ) {
		return;
	}

	// extra friction
	speed = VectorLength( pm->ps->velocity );
	forward = speed - 20.0f;
	if ( forward <= 0 ) {
		VectorClear( pm->ps->velocity );
	} else {
		VectorNormalize( pm->ps->velocity );
		VectorScale( pm->ps->velocity, forward, pm->ps->velocity );
	}
}

/*
===============
PM_NoclipMove

===============
*/
static void PM_NoclipMove( void ) {
	float speed, drop, friction, control, newspeed;
	int i;
	vec3_t wishvel;
	float fmove, smove;
	vec3_t wishdir;
	float wishspeed;
	float scale;

	pm->ps->viewHeightTarget = bg_viewheight_standing.integer;
	pm->ps->standViewHeight = bg_viewheight_standing.integer;

	// friction
	speed = VectorLength( pm->ps->velocity );
	if ( speed < 1 ) {
		VectorCopy( vec3_origin, pm->ps->velocity );
	} else {
		friction = pm_friction * 1.5f;  // extra friction
		control = speed < pm_stopspeed ? pm_stopspeed : speed;
		drop = pml.frametime * control * friction;

		// scale the velocity
		newspeed = speed - drop;
		if ( newspeed < 0 ) {
			newspeed = 0;
		}
		newspeed /= speed;

		VectorScale( pm->ps->velocity, newspeed, pm->ps->velocity );
	}

	// accelerate
	scale = PM_CmdScale( &pm->cmd );

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;

	for ( i = 0 ; i < 3 ; i++ ) {
		wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
	}
	wishvel[2] += pm->cmd.upmove;

	VectorCopy( wishvel, wishdir );
	wishspeed = VectorNormalize( wishdir );
	wishspeed *= scale;

	PM_Accelerate( wishdir, wishspeed, pm_accelerate );

	// move
	VectorMA( pm->ps->origin, pml.frametime, pm->ps->velocity, pm->ps->origin );
}

/*
===============
PM_UFOMove

Noclip with the lean buttons bound to up/down and an absolute vertical mode when
neither forward nor strafe is held.
===============
*/
static void PM_UFOMove( void ) {
	float speed, drop, friction, control, newspeed;
	int i;
	vec3_t wishvel;
	float fmove, smove;
	vec3_t wishdir;
	vec3_t up;
	vec3_t forward;
	float wishspeed;
	float scale;

	pm->ps->viewHeightTarget = bg_viewheight_standing.integer;
	pm->ps->standViewHeight = bg_viewheight_standing.integer;

	pm->cmd.upmove = pm->cmd.upmove
									+ -127 * ( pm->cmd.wbuttons & WBUTTON_LEANRIGHT );
	pm->cmd.upmove = pm->cmd.upmove
									+ 127 * ( pm->cmd.wbuttons & WBUTTON_LEANLEFT );

	if ( !pm->cmd.forwardmove && !pm->cmd.rightmove ) {
		// straight up and down: the velocity is the command
		if ( (float)pm->cmd.upmove == 0 ) {
			speed = 0;
		} else {
			pm->ps->velocity[1] = 0;
			pm->ps->velocity[0] = 0;
			pm->ps->velocity[2] = pm->cmd.upmove;
			speed = 127.0f;
		}
	} else {
		speed = VectorLength( pm->ps->velocity );
	}

	if ( speed < 1 ) {
		VectorCopy( vec3_origin, pm->ps->velocity );
	} else {
		friction = pm_friction * 1.5f;
		control = speed < pm_stopspeed ? pm_stopspeed : speed;
		drop = pml.frametime * control * friction;

		newspeed = speed - drop;
		if ( newspeed < 0 ) {
			newspeed = 0;
		}
		newspeed /= speed;

		VectorScale( pm->ps->velocity, newspeed, pm->ps->velocity );
	}

	scale = PM_CmdScale( &pm->cmd );

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;

	// forward in UFO mode is world up crossed with the strafe axis, so the view
	// pitch does not drive the move
	VectorSet( up, 0, 0, 1 );
	CrossProduct( up, pml.right, forward );

	for ( i = 0 ; i < 3 ; i++ ) {
		wishvel[i] = pml.right[i] * smove + forward[i] * fmove;
	}
	wishvel[2] = pm->cmd.upmove + (float)pm->cmd.upmove + wishvel[2];

	VectorCopy( wishvel, wishdir );
	wishspeed = VectorNormalize( wishdir );
	wishspeed *= scale;

	PM_Accelerate( wishdir, wishspeed, pm_accelerate );

	VectorMA( pm->ps->origin, pml.frametime, pm->ps->velocity, pm->ps->origin );
}

/*
=================
PM_FootstepForSurface

Returns an event number appropriate for the groundtrace surface
=================
*/
static int PM_FootstepForSurface( int flags ) {
	int surftype;

	surftype = PM_GroundSurfaceType();
	if ( !surftype ) {
		return 0;
	}
	if ( flags & PMF_PRONE ) {
		return EV_FOOTSTEP_PRONE_DEFAULT + surftype;
	}
	if ( ( flags & PMF_WALKING ) || pm->ps->leanf != 0 ) {
		return EV_FOOTSTEP_WALK_DEFAULT + surftype;
	}
	return EV_FOOTSTEP_RUN_DEFAULT + surftype;
}

/*
=================
PM_LightLandingForSurface
=================
*/
static int PM_LightLandingForSurface( void ) {
	int surftype;

	surftype = PM_GroundSurfaceType();
	if ( !surftype ) {
		return 0;
	}
	return EV_FOOTSTEP_WALK_DEFAULT + surftype;
}

/*
=================
PM_MediumLandingForSurface
=================
*/
static int PM_MediumLandingForSurface( void ) {
	int surftype;

	surftype = PM_GroundSurfaceType();
	if ( !surftype ) {
		return 0;
	}
	return EV_FOOTSTEP_RUN_DEFAULT + surftype;
}

/*
=================
PM_HardLandingForSurface
=================
*/
static int PM_HardLandingForSurface( void ) {
	return EV_LANDING_DEFAULT + PM_GroundSurfaceType();
}

/*
=================
PM_DamageLandingForSurface
=================
*/
static int PM_DamageLandingForSurface( void ) {
	return EV_LANDING_PAIN_DEFAULT + PM_GroundSurfaceType();
}

/*
=================
PM_CrashLand

Check for hard landings that generate sound events
=================
*/
static void PM_CrashLand( void ) {
	float gravity;
	float height;
	float vel, acc;
	float t;
	float a, b, c, den;
	float delta;
	int damage;
	int viewKick;
	int stunTime;
	float stunFrac;
	float speedMult;

	if ( pm->waterlevel == 3 ) {
		return;
	}

	// calculate the exact velocity on landing
	vel = pml.previous_velocity[2];
	gravity = pm->ps->gravity;
	acc = -(float)pm->ps->gravity;

	a = acc / 2;
	b = vel;
	c = pml.previous_origin[2] - pm->ps->origin[2];

	den = b * b - 4 * a * c;
	if ( den < 0 ) {
		return;
	}
	t = ( -b - sqrt( den ) ) / ( 2 * a );

	delta = ( vel + t * acc ) * -1;
	height = delta * delta / ( 2 * gravity );

	if ( pm->debugLevel ) {
		Com_Printf( "landing vel: %.1f fall height: %.1f\n", delta, height );
	}

	if ( bg_fallDamageMaxHeight.value <= bg_fallDamageMinHeight.value
		 || bg_fallDamageMinHeight.value < 0 ) {
#ifndef CGAMEDLL
		Com_Printf( "bg_fallDamageMaxHeight and bg_fallDamageMinHeight have bad values\n" );
#endif
		damage = 0;
	} else if ( height <= bg_fallDamageMinHeight.value
				|| ( pml.groundTrace.surfaceFlags & SURF_NODAMAGE )
				|| pm->ps->pm_type >= PM_DEAD ) {
		damage = 0;
	} else if ( height >= bg_fallDamageMaxHeight.value ) {
		damage = 100;
	} else {
		damage = (int)( ( height - bg_fallDamageMinHeight.value )
						/ ( bg_fallDamageMaxHeight.value - bg_fallDamageMinHeight.value )
						* 100.0f );
		if ( damage < 0 ) {
			damage = 0;
		} else if ( damage > 100 ) {
			damage = 100;
		}
	}

	if ( pm->waterlevel == 2 ) {
		damage = (int)( damage * 0.5f );
	}

	if ( height <= 12.0f ) {
		viewKick = 0;
	} else {
		viewKick = (int)( ( ( height - 12.0f ) / 26.0f + 1.0f ) * 4.0f );
		if ( viewKick > 24 ) {
			viewKick = 24;
		}
	}

	if ( damage ) {
		if ( !pm->ps->legsTimer ) {
			BG_AnimScriptEvent( pm->ps, ANIM_ET_LAND, qfalse, qtrue );
		}
		if ( pm->debugLevel ) {
			Com_Printf( "falling damage: %i\n", damage );
		}
		if ( damage >= 100 || ( pml.groundTrace.surfaceFlags & SURF_SLICK ) ) {
			VectorScale( pm->ps->velocity, 0.67f, pm->ps->velocity );
		} else {
			stunTime = 35 * damage + 500;
			if ( stunTime > 2000 ) {
				stunTime = 2000;
			}
			if ( stunTime <= 500 ) {
				speedMult = 0.5f;
			} else if ( stunTime >= 1500 ) {
				speedMult = 0.2f;
			} else {
				stunFrac = ( stunTime - 500.0f ) * 0.001f;
				speedMult = 0.5f - stunFrac * 0.3f;
			}
			if ( pm->debugLevel > 1 ) {
				Com_Printf( "landing stun time: %i speed mult: %.2f\n", stunTime, speedMult );
			}
			pm->ps->pm_time = stunTime;
			pm->ps->pm_flags |= PMF_TIME_LAND;
			VectorScale( pm->ps->velocity, speedMult, pm->ps->velocity );
		}
		BG_AddPredictableEventToPlayerstate( PM_DamageLandingForSurface(), damage, pm->ps );
		return;
	}

	if ( height > 4.0f ) {
		if ( height < 8.0f ) {
			PM_AddEvent( PM_LightLandingForSurface() );
		} else if ( height < 12.0f ) {
			PM_AddEvent( PM_MediumLandingForSurface() );
		} else {
			VectorScale( pm->ps->velocity, 0.67f, pm->ps->velocity );
			BG_AddPredictableEventToPlayerstate( PM_HardLandingForSurface(), viewKick, pm->ps );
		}
	}
}

/*
=============
PM_CorrectAllSolid
=============
*/
static qboolean PM_CorrectAllSolid( trace_t *trace ) {
	unsigned int i;
	vec3_t point;

	// jitter around
	for ( i = 0 ; i < sizeof( pm_correctSolidOffsets ) / sizeof( pm_correctSolidOffsets[0] ) ; i++ ) {
		point[0] = pm->ps->origin[0] + pm_correctSolidOffsets[i][0];
		point[1] = pm->ps->origin[1] + pm_correctSolidOffsets[i][1];
		point[2] = pm->ps->origin[2] + pm_correctSolidOffsets[i][2];

		PM_trace( trace, point, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask );
		if ( !trace->startsolid ) {
			VectorCopy( point, pm->ps->origin );

			point[0] = pm->ps->origin[0];
			point[1] = pm->ps->origin[1];
			point[2] = pm->ps->origin[2] - 1.0f;

			PM_trace( trace, pm->ps->origin, pm->mins, pm->maxs, point,
					  pm->ps->clientNum, pm->tracemask );
			pml.groundTrace = *trace;

			VectorCopy( trace->endpos, pm->ps->origin );
			return qtrue;
		}
	}

	pm->ps->groundEntityNum = ENTITYNUM_NONE;
	pml.groundPlane = qfalse;
	pml.almostGroundPlane = qfalse;
	pml.walking = qfalse;
	pm->ps->pm_flags &= ~PMF_TIME_HARDLAND;
	pm->ps->fJumpPeak = 0;

	return qfalse;
}

/*
=============
PM_GroundTraceMissed

The ground trace didn't hit a surface, so we are in freefall
=============
*/
static void PM_GroundTraceMissed( void ) {
	trace_t trace;
	vec3_t point;

	if ( pm->ps->groundEntityNum != ENTITYNUM_NONE ) {
		// we just transitioned into freefall
		if ( pm->debugLevel ) {
			Com_Printf( "%i:lift\n", c_pmove );
		}

		// if they aren't in a jumping animation and the ground is a ways away, force into it
		// if we didn't do the trace, the player would be backflipping down staircases
		VectorCopy( pm->ps->origin, point );
		point[2] -= 64;

		pm->trace( &trace, pm->ps->origin, pm->mins, pm->maxs, point,
				   pm->ps->clientNum, pm->tracemask );
		if ( trace.fraction == 1.0 ) {
			if ( pm->cmd.forwardmove >= 0 ) {
				BG_AnimScriptEvent( pm->ps, ANIM_ET_JUMP, qfalse, qtrue );
			} else {
				BG_AnimScriptEvent( pm->ps, ANIM_ET_JUMPBK, qfalse, qtrue );
			}
			pml.almostGroundPlane = qfalse;
		} else if ( trace.fraction < 1.0f / 64 ) {
			pml.almostGroundPlane = qtrue;
		} else {
			pml.almostGroundPlane = qfalse;
		}
	} else {
		// see if the ground is just below
		VectorCopy( pm->ps->origin, point );
		point[2] -= 1;

		pm->trace( &trace, pm->ps->origin, pm->mins, pm->maxs, point,
				   pm->ps->clientNum, pm->tracemask );
		if ( trace.fraction != 1.0f ) {
			pml.almostGroundPlane = qtrue;
		} else {
			pml.almostGroundPlane = qfalse;
		}
	}

	pm->ps->groundEntityNum = ENTITYNUM_NONE;
	pml.groundPlane = qfalse;
	pml.walking = qfalse;
}

/*
=============
PM_GroundTrace
=============
*/
static void PM_GroundTrace( void ) {
	vec3_t start;
	vec3_t point;
	trace_t trace;

	start[0] = pm->ps->origin[0];
	start[1] = pm->ps->origin[1];
	point[0] = pm->ps->origin[0];
	point[1] = pm->ps->origin[1];
	if ( pm->ps->eFlags & EF_TURRET_ACTIVE ) {
		start[2] = pm->ps->origin[2];
		point[2] = pm->ps->origin[2] - 1.0f;
	} else {
		start[2] = pm->ps->origin[2] + 0.25f;
		point[2] = pm->ps->origin[2] - 0.25f;
	}

	PM_trace( &trace, start, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask );
	pml.groundTrace = trace;

	// do something corrective if the trace starts in a solid...
	if ( trace.allsolid ) {
		if ( !PM_CorrectAllSolid( &trace ) ) {
			return;
		}
	}

	if ( trace.startsolid ) {
		start[2] = pm->ps->origin[2] - 0.001f;
		PM_trace( &trace, start, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask );
		if ( trace.startsolid ) {
			pm->ps->groundEntityNum = ENTITYNUM_NONE;
			pml.groundPlane = qfalse;
			pml.almostGroundPlane = qfalse;
			pml.walking = qfalse;
			return;
		}
		pml.groundTrace = trace;
	}

	// if the trace didn't hit anything, we are in free fall
	if ( trace.fraction == 1.0 ) {
		PM_GroundTraceMissed();
		return;
	}

	// check if getting thrown off the ground
	if ( !( pm->ps->pm_flags & PMF_LADDER ) && pm->ps->velocity[2] > 0
		 && DotProduct( pm->ps->velocity, trace.normal ) > 10 ) {
		if ( pm->debugLevel ) {
			Com_Printf( "%i:kickoff\n", c_pmove );
		}
		if ( pm->cmd.forwardmove >= 0 ) {
			BG_AnimScriptEvent( pm->ps, ANIM_ET_JUMP, qfalse, qfalse );
		} else {
			BG_AnimScriptEvent( pm->ps, ANIM_ET_JUMPBK, qfalse, qfalse );
		}

		pml.almostGroundPlane = qfalse;
		pm->ps->groundEntityNum = ENTITYNUM_NONE;
		pml.groundPlane = qfalse;
		pml.walking = qfalse;
		return;
	}

	// slopes that are too steep will not be considered onground
	if ( trace.normal[2] < MIN_WALK_NORMAL ) {
		if ( pm->debugLevel ) {
			Com_Printf( "%i:steep\n", c_pmove );
		}
		pm->ps->groundEntityNum = ENTITYNUM_NONE;
		pml.walking = qfalse;
		pml.groundPlane = qtrue;
		pml.almostGroundPlane = qtrue;
		pm->ps->pm_flags &= ~PMF_TIME_HARDLAND;
		pm->ps->fJumpPeak = 0;
		return;
	}

	pml.groundPlane = qtrue;
	pml.almostGroundPlane = qtrue;
	pml.walking = qtrue;

	if ( pm->ps->groundEntityNum == ENTITYNUM_NONE ) {
		// just hit the ground
		if ( pm->debugLevel ) {
			Com_Printf( "%i:Land\n", c_pmove );
		}
		PM_CrashLand();
	}

	pm->ps->groundEntityNum = trace.entityNum;

	PM_AddTouchEnt( trace.entityNum );
}

/*
=============
PM_SetWaterLevel
=============
*/
static void PM_SetWaterLevel( void ) {
	vec3_t point;
	int cont;
	int sample1;
	int sample2;

	pm->waterlevel = 0;
	pm->watertype = 0;

	point[0] = pm->ps->origin[0];
	point[1] = pm->ps->origin[1];
	point[2] = pm->ps->origin[2] + pm->ps->mins[2] + 1;
	cont = pm->pointcontents( point, pm->ps->clientNum, CONTENTS_WATER );

	if ( cont ) {
		sample2 = (int)( pm->ps->viewHeightCurrent - pm->ps->mins[2] );
		sample1 = sample2 / 2;

		pm->watertype = cont;
		pm->waterlevel = 1;
		point[2] = pm->ps->origin[2] + pm->ps->mins[2] + sample1;
		cont = pm->pointcontents( point, pm->ps->clientNum, CONTENTS_WATER );
		if ( cont ) {
			pm->waterlevel = 2;
			point[2] = pm->ps->origin[2] + pm->ps->mins[2] + sample2;
			cont = pm->pointcontents( point, pm->ps->clientNum, CONTENTS_WATER );
			if ( cont ) {
				pm->waterlevel = 3;
			}
		}
	}
}

/*
=============
PM_GetViewHeightLerpTime

How long the lerp to viewheight takes, in msec.
=============
*/
int PM_GetViewHeightLerpTime( const playerState_t *ps, int viewheight, int viewHeightLerpDown ) {
	if ( viewheight == ps->proneViewHeight ) {
		return 400;
	}
	if ( viewheight == ps->crouchViewHeight ) {
		if ( viewHeightLerpDown ) {
			return 200;
		}
		return 400;
	}
	return 200;
}

/*
=============
PM_ViewHeightTableLerp
=============
*/
static float PM_ViewHeightTableLerp( int percent, float *originAdjust, const viewLerpWaypoint_t *table ) {
	int i;
	float frac;
	const viewLerpWaypoint_t *cur;
	const viewLerpWaypoint_t *prev;

	if ( percent ) {
		// every table has at least two entries
		i = 1;
		cur = &table[1];
		do {
			if ( cur->iFrac == percent ) {
				*originAdjust = cur->iOffset;
				return cur->fViewHeight;
			}
			if ( cur->iFrac > percent ) {
				prev = &table[i - 1];
				frac = ( percent - prev->iFrac ) / (float)( cur->iFrac - prev->iFrac );
				*originAdjust = ( cur->iOffset - prev->iOffset ) * frac + prev->iOffset;
				return frac * ( cur->fViewHeight - prev->fViewHeight ) + prev->fViewHeight;
			}
			cur = &table[++i];
		} while ( cur->iFrac != PM_LERP_TABLE_END );
	}

	*originAdjust = table[0].iOffset;
	return table[0].fViewHeight;
}

/*
=============
PM_GetViewHeightLerp

0..1 through the viewheight lerp that is currently running from fromViewheight to
toViewheight, or 0 if that is not the lerp in flight.  -1 for either end means
"whatever is running".
=============
*/
static float PM_GetViewHeightLerp( int toViewheight, int fromViewheight ) {
	playerState_t *ps;
	int duration;
	float frac;

	ps = pm->ps;

	if ( !ps->viewHeightLerpTime ) {
		return 0;
	}

	if ( toViewheight != -1 && fromViewheight != -1 ) {
		if ( fromViewheight != ps->viewHeightLerpTarget
			 || ( fromViewheight == ps->crouchViewHeight
				  && !( toViewheight == ps->proneViewHeight && !ps->viewHeightLerpDown )
				  && !( toViewheight == ps->standViewHeight && ps->viewHeightLerpDown ) ) ) {
			return 0;
		}
	}

	duration = PM_GetViewHeightLerpTime( ps, ps->viewHeightLerpTarget, ps->viewHeightLerpDown );

	frac = (float)( pm->cmd.serverTime - ps->viewHeightLerpTime ) / duration;
	if ( frac < 0 ) {
		frac = 0;
	} else if ( frac > 1 ) {
		frac = 1;
	}
	return frac;
}

// viewheight lerp tables
static viewLerpWaypoint_t pmViewHeightLerpCrouchedRising[9] = {
	{ 0, 60.0f, 0 },  { 1, 59.5f, 0 },  { 4, 58.5f, 0 },
	{ 30, 56.0f, 0 }, { 80, 44.0f, 0 }, { 90, 41.5f, 0 },
	{ 95, 40.5f, 0 }, { 100, 40.0f, 0 },
	{ PM_LERP_TABLE_END, 0.0f, 0 }
};

static viewLerpWaypoint_t pmViewHeightLerpStanding[9] = {
	{ 0, 40.0f, 0 },  { 5, 40.5f, 0 },  { 10, 41.5f, 0 },
	{ 20, 44.0f, 0 }, { 70, 56.0f, 0 }, { 96, 58.5f, 0 },
	{ 99, 59.5f, 0 }, { 100, 60.0f, 0 },
	{ PM_LERP_TABLE_END, 0.0f, 0 }
};

static viewLerpWaypoint_t pmViewHeightLerpProne[11] = {
	{ 0, 40.0f, 0 },  { 11, 38.0f, 0 }, { 22, 33.0f, 0 },
	{ 34, 25.0f, 0 }, { 45, 16.0f, 0 }, { 50, 15.0f, 0 },
	{ 55, 16.0f, 0 }, { 70, 18.0f, 0 }, { 90, 17.0f, 0 },
	{ 100, 11.0f, 0 },
	{ PM_LERP_TABLE_END, 0.0f, 0 }
};

static viewLerpWaypoint_t pmViewHeightLerpProneDive[3] = {
	{ 0, 40.0f, 0 }, { 100, 11.0f, 0 },
	{ PM_LERP_TABLE_END, 0.0f, 0 }
};

static viewLerpWaypoint_t pmViewHeightLerpCrouchedFalling[8] = {
	{ 0, 11.0f, 0 },  { 5, 10.0f, 0 },  { 30, 21.0f, 0 },
	{ 50, 25.0f, 0 }, { 67, 31.0f, 0 }, { 83, 34.0f, 0 },
	{ 100, 40.0f, 0 },
	{ PM_LERP_TABLE_END, 0.0f, 0 }
};

/*
=============
PM_ViewHeightAdjust

Drive viewHeightCurrent toward viewHeightTarget, through the stance tables when
the target is one of the three stance heights and linearly otherwise.
=============
*/
static void PM_ViewHeightAdjust( void ) {
	int target;
	int percent;
	int duration;
	int lerpTarget;
	float originAdjust;
	float delta;
	float speed;
	vec3_t saveVelocity;
	vec3_t dir;

	target = pm->ps->viewHeightTarget;

	if ( !target || pm->ps->viewHeightCurrent == 0 ) {
		if ( pm->ps->pm_type == PM_SPECTATOR ) {
			pm->ps->viewHeightCurrent = 0;
		} else {
			pm->ps->viewHeightCurrent = target;
		}
		return;
	}

	if ( target == pm->ps->viewHeightCurrent && !pm->ps->viewHeightLerpTime ) {
		return;
	}

	percent = 0;

	if ( target != pm->ps->proneViewHeight && target != pm->ps->crouchViewHeight
		 && target != pm->ps->standViewHeight ) {
		// not a stance height: move at a flat 180 units/sec
		pm->ps->viewHeightLerpTime = 0;
		if ( pm->ps->viewHeightTarget > pm->ps->viewHeightCurrent ) {
			pm->ps->viewHeightCurrent += pml.frametime * 180.0f;
			if ( pm->ps->viewHeightTarget <= pm->ps->viewHeightCurrent ) {
				pm->ps->viewHeightCurrent = pm->ps->viewHeightTarget;
			}
		} else {
			pm->ps->viewHeightCurrent -= pml.frametime * 180.0f;
			if ( pm->ps->viewHeightTarget >= pm->ps->viewHeightCurrent ) {
				pm->ps->viewHeightCurrent = pm->ps->viewHeightTarget;
			}
		}
		return;
	}

	if ( pm->ps->viewHeightLerpTime ) {
		lerpTarget = pm->ps->viewHeightLerpTarget;
		duration = PM_GetViewHeightLerpTime( pm->ps, lerpTarget, pm->ps->viewHeightLerpDown );
		percent = 100 * ( pm->cmd.serverTime - pm->ps->viewHeightLerpTime ) / duration;
		if ( percent < 0 ) {
			percent = 0;
		} else if ( percent > 100 ) {
			percent = 100;
		}

		if ( percent == 100 ) {
			pm->ps->viewHeightCurrent = lerpTarget;
			pm->ps->viewHeightLerpTime = 0;
			pm->ps->viewHeightLerpPosAdj = 0;
		} else {
			if ( lerpTarget == pm->ps->proneViewHeight ) {
				pm->ps->viewHeightCurrent = PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpProne );
			} else if ( lerpTarget == pm->ps->crouchViewHeight ) {
				if ( pm->ps->viewHeightLerpDown ) {
					pm->ps->viewHeightCurrent
						= PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpCrouchedRising );
				} else {
					pm->ps->viewHeightCurrent
						= PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpCrouchedFalling );
				}
			} else {
				pm->ps->viewHeightCurrent = PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpStanding );
			}

			if ( fabs( pm->ps->viewHeightLerpPosAdj - originAdjust ) > 0.05f ) {
				VectorCopy( pm->ps->velocity, saveVelocity );
				delta = originAdjust - pm->ps->viewHeightLerpPosAdj;
				if ( pm->ps->groundEntityNum == ENTITYNUM_NONE ) {
					delta *= 0.5f;
				}
				speed = delta / pml.frametime;
				dir[0] = pml.forward[0];
				dir[1] = pml.forward[1];
				dir[2] = 0;
				VectorNormalize( dir );
				VectorScale( dir, speed, pm->ps->velocity );
				PM_StepSlideMove( qtrue );
				VectorCopy( saveVelocity, pm->ps->velocity );
				pm->ps->viewHeightLerpPosAdj = originAdjust;
			}
		}
	}

	if ( pm->ps->viewHeightLerpTime ) {
		// the target moved the other way mid-lerp: turn the lerp around and pick up
		// at the mirrored percentage
		if ( pm->ps->viewHeightTarget != pm->ps->viewHeightLerpTarget
			 && ( ( pm->ps->viewHeightTarget < pm->ps->viewHeightLerpTarget
					&& !pm->ps->viewHeightLerpDown )
				  || ( pm->ps->viewHeightTarget > pm->ps->viewHeightLerpTarget
					   && pm->ps->viewHeightLerpDown ) ) ) {
			percent = 100 - percent;
			pm->ps->viewHeightLerpDown = pm->ps->viewHeightLerpDown ^ 1;

			if ( pm->ps->viewHeightLerpDown ) {
				if ( pm->ps->viewHeightLerpTarget == pm->ps->standViewHeight ) {
					pm->ps->viewHeightLerpTarget = pm->ps->crouchViewHeight;
				} else if ( pm->ps->viewHeightLerpTarget == pm->ps->crouchViewHeight ) {
					pm->ps->viewHeightLerpTarget = pm->ps->proneViewHeight;
				}
			} else {
				if ( pm->ps->viewHeightLerpTarget == pm->ps->proneViewHeight ) {
					pm->ps->viewHeightLerpTarget = pm->ps->crouchViewHeight;
				} else if ( pm->ps->viewHeightLerpTarget == pm->ps->crouchViewHeight ) {
					pm->ps->viewHeightLerpTarget = pm->ps->standViewHeight;
				}
			}

			if ( percent == 100 ) {
				pm->ps->viewHeightCurrent = pm->ps->viewHeightLerpTarget;
				pm->ps->viewHeightLerpTime = 0;
				pm->ps->viewHeightLerpPosAdj = 0;
				return;
			}

			duration = PM_GetViewHeightLerpTime( pm->ps, pm->ps->viewHeightLerpTarget,
												 pm->ps->viewHeightLerpDown );
			pm->ps->viewHeightLerpTime = pm->cmd.serverTime
										 - (int)( duration * (float)percent * 0.01f );

			if ( pm->ps->viewHeightLerpTarget == pm->ps->proneViewHeight ) {
				PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpProne );
			} else if ( pm->ps->viewHeightLerpTarget == pm->ps->crouchViewHeight ) {
				if ( pm->ps->viewHeightLerpDown ) {
					PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpCrouchedRising );
				} else {
					PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpCrouchedFalling );
				}
			} else {
				PM_ViewHeightTableLerp( percent, &originAdjust, pmViewHeightLerpStanding );
			}
			pm->ps->viewHeightLerpPosAdj = originAdjust;
		}
	} else {
		// start a new lerp
		if ( pm->ps->viewHeightTarget == pm->ps->viewHeightCurrent ) {
			return;
		}
		pm->ps->viewHeightLerpTime = pm->cmd.serverTime;
		target = pm->ps->viewHeightTarget;
		if ( target == pm->ps->proneViewHeight ) {
			pm->ps->viewHeightLerpDown = 1;
			if ( pm->ps->crouchViewHeight < pm->ps->viewHeightCurrent ) {
				pm->ps->viewHeightLerpTarget = pm->ps->crouchViewHeight;
			} else {
				pm->ps->viewHeightLerpTarget = pm->ps->proneViewHeight;
			}
		} else if ( target == pm->ps->crouchViewHeight ) {
			if ( target < pm->ps->viewHeightCurrent ) {
				pm->ps->viewHeightLerpDown = 1;
			} else {
				pm->ps->viewHeightLerpDown = 0;
			}
			pm->ps->viewHeightLerpTarget = pm->ps->crouchViewHeight;
		} else if ( target == pm->ps->standViewHeight ) {
			pm->ps->viewHeightLerpDown = 0;
			if ( pm->ps->crouchViewHeight > pm->ps->viewHeightCurrent ) {
				pm->ps->viewHeightLerpTarget = pm->ps->crouchViewHeight;
			} else {
				pm->ps->viewHeightLerpTarget = pm->ps->standViewHeight;
			}
		}
	}
}

#pragma optimize( "p", on )


/*
==============
PM_CheckDuck

Sets mins, maxs and viewHeightTarget
==============
*/
static void PM_CheckDuck( void ) {
	trace_t trace;
	vec3_t start;
	vec3_t end;
	int wasProne;
	int stance;
	float pitch;

	pm->proneChange = qfalse;

	if ( pm->ps->pm_type == PM_SPECTATOR ) {
		pm->mins[0] = -8;
		pm->mins[1] = -8;
		pm->mins[2] = -8;
		pm->maxs[0] = 8;
		pm->maxs[1] = 8;
		pm->maxs[2] = 16;
		pm->ps->pm_flags &= ~( PMF_PRONE | PMF_DUCKED );
		if ( pm->cmd.wbuttons & WBUTTON_PRONE ) {
			pm->cmd.wbuttons &= ~WBUTTON_PRONE;
			PM_AddEvent( EV_STANCE_FORCE_STAND );
		}
		pm->trace = pm->trace3;
		pm->ps->eFlags |= EF_CAPSULE;
		pm->ps->viewHeightTarget = 0;
		pm->ps->viewHeightCurrent = 0;
		return;
	}

	wasProne = pm->ps->pm_flags & PMF_PRONE;
	pm->mins[0] = pm->ps->mins[0];
	pm->mins[1] = pm->ps->mins[1];
	pm->maxs[0] = pm->ps->maxs[0];
	pm->maxs[1] = pm->ps->maxs[1];
	pm->mins[2] = pm->ps->mins[2];

	if ( pm->ps->pm_type >= PM_DEAD ) {
		pm->maxs[2] = pm->ps->maxs[2];
		pm->ps->viewHeightTarget = pm->ps->deadViewHeight;
		if ( pm->ps->pm_flags & PMF_PRONE ) {
			pm->trace = pm->trace2;
		} else {
			pm->trace = pm->trace3;
		}
		pm->ps->eFlags |= EF_CAPSULE;
		PM_ViewHeightAdjust();
		return;
	}

	if ( pm->ps->eFlags & EF_TURRET_ACTIVE ) {
		// a mounted weapon dictates the stance
		if ( ( pm->ps->eFlags & EF_TURRET_ACTIVE_PRONE )
			 && !( pm->ps->eFlags & EF_TURRET_ACTIVE_DUCK ) ) {
			pm->ps->pm_flags |= PMF_PRONE;
			pm->ps->pm_flags &= ~PMF_DUCKED;
		} else if ( ( pm->ps->eFlags & EF_TURRET_ACTIVE_DUCK )
					&& !( pm->ps->eFlags & EF_TURRET_ACTIVE_PRONE ) ) {
			pm->ps->pm_flags |= PMF_DUCKED;
			pm->ps->pm_flags &= ~PMF_PRONE;
		} else {
			pm->ps->pm_flags &= ~( PMF_PRONE | PMF_DUCKED );
		}
	} else if ( !( pm->ps->pm_flags & PMF_IGNORE_INPUT ) ) {
		if ( pm->ps->pm_flags & PMF_LADDER ) {
			// no stance changes on a ladder
			if ( pm->cmd.wbuttons & ( WBUTTON_PRONE | WBUTTON_CROUCH ) ) {
				pm->cmd.wbuttons &= ~( WBUTTON_PRONE | WBUTTON_CROUCH );
				PM_AddEvent( EV_STANCE_FORCE_STAND );
			}
		}

		if ( pm->cmd.wbuttons & WBUTTON_PRONE ) {
			// can only go prone on the ground
			if ( ( pm->ps->pm_flags & PMF_PRONE )
				 || ( pm->ps->groundEntityNum != ENTITYNUM_NONE
					  && BG_CheckProne( pm->ps->clientNum, pm->ps->origin, pm->maxs[0], 30.0f,
										pm->ps->viewangles[YAW],
										&pm->ps->fTorsoHeight, &pm->ps->fTorsoPitch,
										&pm->ps->fWaistPitch, qfalse,
										pm->ps->groundEntityNum != ENTITYNUM_NONE, NULL,
										pm->trace3, pm->trace2, qfalse, 60.0f ) ) ) {
				pm->ps->pm_flags |= PMF_PRONE;
				pm->ps->pm_flags &= ~PMF_DUCKED;
			} else if ( pm->ps->groundEntityNum != ENTITYNUM_NONE ) {
				pm->ps->pm_flags |= PMF_PRONE_BLOCKED;
				if ( !( pm->cmd.wbuttons & WBUTTON_NOSTANCEEVENT ) ) {
					if ( pm->ps->pm_flags & PMF_DUCKED ) {
						PM_AddEvent( EV_STANCE_FORCE_CROUCH );
					} else {
						PM_AddEvent( EV_STANCE_FORCE_STAND );
					}
				}
			}
		} else if ( pm->cmd.wbuttons & WBUTTON_CROUCH ) {
			if ( pm->ps->pm_flags & PMF_PRONE ) {
				pm->maxs[2] = 50;
				pm->trace3( &trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin,
							pm->ps->clientNum, pm->tracemask & ~CONTENTS_BODY );
				if ( !trace.allsolid ) {
					pm->ps->pm_flags &= ~PMF_PRONE;
					pm->ps->pm_flags |= PMF_DUCKED;
				} else if ( !( pm->cmd.wbuttons & WBUTTON_NOSTANCEEVENT ) ) {
					PM_AddEvent( EV_STANCE_FORCE_PRONE );
				}
			} else {
				pm->ps->pm_flags |= PMF_DUCKED;
			}
		} else {
			if ( pm->ps->pm_flags & PMF_PRONE ) {
				pm->maxs[2] = pm->ps->maxs[2];
				pm->trace3( &trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin,
							pm->ps->clientNum, pm->tracemask & ~CONTENTS_BODY );
				if ( !trace.allsolid ) {
					pm->ps->pm_flags &= ~( PMF_PRONE | PMF_DUCKED );
				} else {
					pm->maxs[2] = 50;
					pm->trace3( &trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin,
								pm->ps->clientNum, pm->tracemask & ~CONTENTS_BODY );
					if ( !trace.allsolid ) {
						pm->ps->pm_flags &= ~PMF_PRONE;
						pm->ps->pm_flags |= PMF_DUCKED;
					} else if ( !( pm->cmd.wbuttons & WBUTTON_NOSTANCEEVENT ) ) {
						PM_AddEvent( EV_STANCE_FORCE_PRONE );
					}
				}
			} else if ( pm->ps->pm_flags & PMF_DUCKED ) {
				pm->maxs[2] = pm->ps->maxs[2];
				pm->trace3( &trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin,
							pm->ps->clientNum, pm->tracemask & ~CONTENTS_BODY );
				if ( !trace.allsolid ) {
					pm->ps->pm_flags &= ~PMF_DUCKED;
				} else if ( !( pm->cmd.wbuttons & WBUTTON_NOSTANCEEVENT ) ) {
					PM_AddEvent( EV_STANCE_FORCE_CROUCH );
				}
			}
		}
	}

	// pick the view height to move to, one stance at a time
	if ( !pm->ps->viewHeightLerpTime ) {
		if ( pm->ps->pm_flags & PMF_PRONE ) {
			if ( pm->ps->viewHeightTarget == pm->ps->standViewHeight ) {
				pm->ps->viewHeightTarget = pm->ps->crouchViewHeight;
			} else {
#ifdef CGAMEDLL
				if ( g_debugProneCheck.integer >= 2 )
#else
				if ( g_debugProneCheck.integer == 2 )
#endif
				{
					BG_CheckProne( pm->ps->clientNum, pm->ps->origin, pm->maxs[0], 30.0f,
								   pm->ps->viewangles[YAW], NULL, NULL, NULL, qfalse,
								   pm->ps->groundEntityNum != ENTITYNUM_NONE, NULL,
								   pm->trace3, pm->trace2, qfalse, 60.0f );
				}
				if ( pm->ps->viewHeightTarget != pm->ps->proneViewHeight ) {
					pm->ps->viewHeightTarget = pm->ps->proneViewHeight;
					pm->proneChange = qtrue;
					if ( pm->ps->torsoAnim & ~ANIM_TOGGLEBIT ) {
						pm->ps->torsoAnim = ( pm->ps->torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT;
					}
					// slow down while going prone
					pm->ps->pm_flags |= PMF_TIME_HARDLAND;
					pm->ps->pm_time = JUMP_LAND_FRICTION_TIME;
				}
			}
		} else if ( pm->ps->viewHeightTarget == pm->ps->proneViewHeight ) {
			pm->ps->viewHeightTarget = pm->ps->crouchViewHeight;
			pm->proneChange = qtrue;
			if ( pm->ps->torsoAnim & ~ANIM_TOGGLEBIT ) {
				pm->ps->torsoAnim = ( pm->ps->torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT;
			}
		} else if ( pm->ps->pm_flags & PMF_DUCKED ) {
			pm->ps->viewHeightTarget = pm->ps->crouchViewHeight;
		} else {
			pm->ps->viewHeightTarget = pm->ps->standViewHeight;
		}
	}

	PM_ViewHeightAdjust();

	// the bounding box follows the view height
	stance = PM_GetEffectiveStance( pm->ps );
	if ( stance == PM_EFF_STANCE_PRONE ) {
		pm->maxs[2] = 30;
		pm->ps->eFlags |= EF_PRONE;
		pm->ps->eFlags &= ~EF_CROUCHING;
	} else if ( stance == PM_EFF_STANCE_DUCKED ) {
		pm->maxs[2] = 50;
		pm->ps->eFlags |= EF_CROUCHING;
		pm->ps->eFlags &= ~EF_PRONE;
	} else {
		pm->maxs[2] = pm->ps->maxs[2];
		pm->ps->eFlags &= ~( EF_CROUCHING | EF_PRONE );
	}

	if ( pm->ps->pm_flags & PMF_PRONE ) {
		pm->trace = pm->trace2;
		pm->ps->eFlags |= EF_CAPSULE;

		if ( wasProne ) {
			return;
		}

		// just went prone: slide the body to a clear spot and pick a
		// direction to lie in
		if ( pm->cmd.forwardmove || pm->cmd.rightmove ) {
			pm->ps->pm_flags &= ~PMF_PRONE_MOVEOVERRIDE;
			PM_ClearAimDownSightFlag();
		}

		VectorCopy( pm->ps->origin, start );
		start[2] += 10.0f;
		pm->trace2( &trace, pm->ps->origin, pm->mins, pm->maxs, start,
					pm->ps->clientNum, pm->tracemask & ~CONTENTS_BODY );
		VectorCopy( trace.endpos, start );
		pm->trace2( &trace, start, pm->mins, pm->maxs, pm->ps->origin,
					pm->ps->clientNum, pm->tracemask & ~CONTENTS_BODY );
		VectorCopy( trace.endpos, pm->ps->origin );

		pm->ps->proneDirection = pm->ps->viewangles[YAW];

		VectorCopy( pm->ps->origin, end );
		end[2] -= 0.25f;
		pm->trace2( &trace, pm->ps->origin, pm->mins, pm->maxs, end,
					pm->ps->clientNum, pm->tracemask & ~CONTENTS_BODY );
		if ( !trace.startsolid && trace.fraction < 1.0f ) {
			pm->ps->proneDirectionPitch = PitchForYawOnNormal( pm->ps->proneDirection,
															   trace.normal );
		} else {
			pm->ps->proneDirectionPitch = 0;
		}

		pitch = AngleDelta( pm->ps->proneDirectionPitch, pm->ps->viewangles[PITCH] );
		if ( pitch < -45.0f ) {
			pm->ps->proneTorsoPitch = pm->ps->viewangles[PITCH] - 45.0f;
		} else if ( pitch > 45.0f ) {
			pm->ps->proneTorsoPitch = pm->ps->viewangles[PITCH] + 45.0f;
		} else {
			pm->ps->proneTorsoPitch = pm->ps->proneDirectionPitch;
		}
	} else {
		pm->trace = pm->trace3;
		pm->ps->eFlags |= EF_CAPSULE;
	}
}

#pragma optimize( "p", off )

/*
================
PM_FootstepEvent

If we just crossed a cycle boundary, play an apropriate footstep event
================
*/
void PM_FootstepEvent( int oldBobCycle, int newBobCycle, qboolean footstep ) {
	trace_t trace;
	vec3_t mins, maxs, end;
	int surftype;
	int contents;

	if ( !( ( ( newBobCycle + 64 ) ^ ( oldBobCycle + 64 ) ) & 128 ) ) {
		return;
	}

	if ( !pm->waterlevel ) {
		if ( pm->ps->groundEntityNum == ENTITYNUM_NONE ) {
			if ( footstep && ( pm->ps->pm_flags & PMF_LADDER ) ) {
				// the ladder is behind us; find what it is made of
				VectorCopy( pm->mins, mins );
				mins[0] += 6.0f;
				mins[1] += 6.0f;
				mins[2] = 8.0f;
				VectorCopy( pm->maxs, maxs );
				maxs[0] -= 6.0f;
				maxs[1] -= 6.0f;
				if ( maxs[2] < 8.0f ) {
					maxs[2] = 8.0f;
				}
				contents = pm->tracemask & ~( CONTENTS_BODY | CONTENTS_PLAYERCLIP );
				end[0] = pm->ps->origin[0] - pm->ps->vLadderVec[0] * 31.0f;
				end[1] = pm->ps->origin[1] - pm->ps->vLadderVec[1] * 31.0f;
				end[2] = pm->ps->origin[2] - pm->ps->vLadderVec[2] * 31.0f;
				PM_trace( &trace, pm->ps->origin, mins, maxs, end, pm->ps->clientNum, contents );
				surftype = SURF_TYPE( trace.surfaceFlags );
				if ( trace.fraction == 1.0f || !surftype ) {
					surftype = SURF_TYPE_METAL;
				}
				PM_AddEvent( EV_FOOTSTEP_RUN_DEFAULT + surftype );
			}
		} else if ( footstep ) {
			PM_AddEvent( PM_FootstepForSurface( pm->ps->pm_flags ) );
		}
	} else if ( pm->waterlevel == 1 ) {
		if ( pm->ps->pm_flags & PMF_PRONE ) {
			PM_AddEvent( EV_FOOTSTEP_PRONE_WATER );
		} else if ( ( pm->ps->pm_flags & PMF_WALKING ) || pm->ps->leanf != 0 ) {
			PM_AddEvent( EV_FOOTSTEP_WALK_WATER );
		} else {
			PM_AddEvent( EV_FOOTSTEP_RUN_WATER );
		}
	} else if ( pm->waterlevel == 2 ) {
		if ( pm->ps->pm_flags & PMF_PRONE ) {
			PM_AddEvent( EV_FOOTSTEP_PRONE_WATER );
		} else if ( ( pm->ps->pm_flags & PMF_WALKING ) || pm->ps->leanf != 0 ) {
			PM_AddEvent( EV_FOOTSTEP_WALK_WATER );
		} else {
			PM_AddEvent( EV_FOOTSTEP_RUN_WATER );
		}
	}
}

/*
================
PM_ShouldMakeFootsteps
================
*/
qboolean PM_ShouldMakeFootsteps( void ) {
	int flags;
	int walking;
	int stance;
	flags = pm->ps->pm_flags;
	walking = flags & PMF_WALKING;
	stance = PM_GetEffectiveStance( pm->ps );
	if ( stance == PM_EFF_STANCE_PRONE || stance == PM_EFF_STANCE_DUCKED ) {
		return qfalse;
	}
	if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
		if ( !walking ) {
			return qtrue;
		}
	} else if ( !walking ) {
		return qtrue;
	}
	return qfalse;
}

/*
================
PM_Footsteps
================
*/
static void PM_Footsteps( void ) {
	float bobmove;
	int old;
	qboolean footstep;
	int effectiveStance;
	int walking;
	int anim;
	float speed;
	float climbSpeed;
	float rate;
	float lerp;

	anim = -1;

	if ( pm->ps->pm_type >= PM_DEAD ) {
		return;
	}

	//
	// calculate speed and cycle to be used for
	// all cyclic walking effects
	//
	pm->xyspeed = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0] + (float)( pm->ps->velocity[1] * pm->ps->velocity[1] ) );

	if ( pm->ps->eFlags & EF_TURRET_ACTIVE ) {
		if ( pm->ps->pm_flags & PMF_PRONE ) {
			BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLEPRONE, qtrue );
		} else if ( pm->ps->pm_flags & PMF_DUCKED ) {
			BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLECR, qtrue );
		} else {
			BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLE, qtrue );
		}
		return;
	}

	effectiveStance = PM_GetEffectiveStance( pm->ps );

	if ( pm->ps->groundEntityNum == ENTITYNUM_NONE && pm->ps->pm_type != PM_NORMAL_LINKED ) {
		if ( pm->ps->pm_flags & PMF_LADDER ) {
			if ( pm->cmd.serverTime - pm->ps->jumpTime < pm_ladderJumpTime ) {
				return;
			}

			// on a ladder: the bob cycle follows the climb speed
			speed = pm_ladderScale * 1.5f * 127.0f;
			climbSpeed = pm->ps->velocity[2];
			if ( ( pm->ps->pm_flags & PMF_WALKING ) || pm->ps->leanf != 0 ) {
				bobmove = climbSpeed / ( speed * pm->ps->walkSpeedScale ) * 0.35f;
			} else {
				bobmove = climbSpeed / ( speed * pm->ps->runSpeedScale ) * 0.45f;
			}

			if ( climbSpeed >= 0 ) {
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_CLIMBUP, qtrue );
			} else {
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_CLIMBDOWN, qtrue );
			}

			old = pm->ps->bobCycle;
			pm->ps->bobCycle = (int)( pml.msec * bobmove + old ) & 255;
			PM_FootstepEvent( old, pm->ps->bobCycle, qtrue );
		}

		// in the air, only a stance change still needs its animation
		if ( effectiveStance == ( pm->ps->pm_flags & ( PMF_PRONE | PMF_DUCKED ) ) ) {
			return;
		}
	}

	// leaning moves at walking speed
	walking = ( pm->ps->pm_flags & PMF_WALKING ) || pm->ps->leanf != 0;

	if ( pm->xyspeed < 10 || pm->ps->pm_type == PM_NORMAL_LINKED ) {
		// standing still
		if ( pm->xyspeed < 1 ) {
			pm->ps->bobCycle = 0;
		}
		if ( pm->ps->viewHeightTarget == pm->ps->proneViewHeight ) {
			anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLEPRONE, qtrue );
		} else if ( pm->ps->viewHeightTarget == pm->ps->crouchViewHeight ) {
			anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLECR, qtrue );
		}
		if ( anim < 0 ) {
			BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLE, qtrue );
		}
		return;
	}

	// the bob rate goes by how much of the speed the command asks for
	// we actually got
	rate = pm->ps->speed;
	if ( pm->cmd.forwardmove ) {
		if ( pm->cmd.rightmove ) {
			rate = rate * ( 1.0f + ( ( pm->ps->strafeSpeedScale - 1.0f ) * 0.75f + 1.0f ) ) * 0.5f;
			if ( pm->cmd.forwardmove < 0 ) {
				rate = rate * ( pm->ps->backSpeedScale + 1.0f ) * 0.5f;
			}
		} else if ( pm->cmd.forwardmove < 0 ) {
			rate = rate * pm->ps->backSpeedScale;
		}
		BG_UpdateConditionValue( pm->ps->clientNum, ANIM_COND_STRAFING, STRAFING_NOT, qtrue );
	} else if ( pm->cmd.rightmove ) {
		rate *= ( ( pm->ps->strafeSpeedScale - 1.0f ) * 0.75f + 1.0f );
		if ( pm->cmd.rightmove > 0 ) {
			BG_UpdateConditionValue( pm->ps->clientNum, ANIM_COND_STRAFING, STRAFING_RIGHT, qtrue );
		} else {
			BG_UpdateConditionValue( pm->ps->clientNum, ANIM_COND_STRAFING, STRAFING_LEFT, qtrue );
		}
	}

	if ( walking ) {
		rate *= pm->ps->walkSpeedScale;
	} else {
		rate *= pm->ps->runSpeedScale;
	}

	lerp = PM_GetViewHeightLerp( pm->ps->crouchViewHeight, pm->ps->proneViewHeight );
	if ( lerp != 0 ) {
		rate *= ( 1.0f - lerp ) * pm->ps->crouchSpeedScale + lerp * pm->ps->proneSpeedScale;
	} else {
		lerp = PM_GetViewHeightLerp( pm->ps->proneViewHeight, pm->ps->crouchViewHeight );
		if ( lerp != 0 ) {
			rate *= ( 1.0f - lerp ) * pm->ps->proneSpeedScale + lerp * pm->ps->crouchSpeedScale;
		} else if ( effectiveStance == PM_EFF_STANCE_PRONE ) {
			rate *= pm->ps->proneSpeedScale;
		} else if ( effectiveStance == PM_EFF_STANCE_DUCKED ) {
			rate *= pm->ps->crouchSpeedScale;
		}
	}

	if ( effectiveStance == PM_EFF_STANCE_PRONE ) {
		bobmove = ( pm->xyspeed / rate );
		if ( walking ) {
			bobmove *= 0.24f;
		} else {
			bobmove *= 0.25f;
		}
		if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
			anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_WALKPRONEBK, qtrue );
		} else {
			anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_WALKPRONE, qtrue );
		}
	} else if ( effectiveStance == PM_EFF_STANCE_DUCKED ) {
		bobmove = ( pm->xyspeed / rate );
		if ( walking ) {
			bobmove *= 0.315f;
		} else {
			bobmove *= 0.34f;
		}
		if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
			if ( walking ) {
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_WALKCRBK, qtrue );
			} else {
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_RUNCRBK, qtrue );
			}
		} else {
			if ( walking ) {
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_WALKCR, qtrue );
			} else {
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_RUNCR, qtrue );
			}
		}
	} else {
		bobmove = ( pm->xyspeed / rate );
		if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
			if ( walking ) {
				bobmove *= 0.325f;
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_WALKBK, qtrue );
			} else {
				bobmove *= 0.36f;
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_RUNBK, qtrue );
			}
		} else {
			if ( walking ) {
				bobmove *= 0.305f;
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_WALK, qtrue );
			} else {
				bobmove *= 0.335f;
				anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_RUN, qtrue );
			}
		}
	}

	footstep = PM_ShouldMakeFootsteps();

	old = pm->ps->bobCycle;
	pm->ps->bobCycle = (int)( pml.msec * bobmove + old ) & 255;

	if ( !pm->cmd.forwardmove && !pm->cmd.rightmove ) {
		// sliding to a stop: no footsteps
		if ( pm->xyspeed > 120 ) {
			return;
		}
		if ( pm->ps->viewHeightTarget == pm->ps->proneViewHeight ) {
			anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLEPRONE, qtrue );
		} else if ( pm->ps->viewHeightTarget == pm->ps->crouchViewHeight ) {
			anim = BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLECR, qtrue );
		}
		if ( anim < 0 ) {
			BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLE, qtrue );
		}
		return;
	}

	if ( anim < 0 ) {
		BG_AnimScriptAnimation( pm->ps, AISTATE_COMBAT, ANIM_MT_IDLE, qtrue );
	}

	PM_FootstepEvent( old, pm->ps->bobCycle, footstep );
}

/*
================
PM_FoliageSounds

Rustle when moving through foliage, more often the faster the player moves
================
*/
static void PM_FoliageSounds( void ) {
	trace_t trace;
	vec3_t mins, maxs;
	float frac;
	int interval;

	if ( bg_foliagesnd_minspeed.integer > pm->xyspeed ) {
		if ( bg_foliagesnd_resetinterval.integer + pm->ps->iFoliageSoundTime
			 < pm->cmd.serverTime ) {
			pm->ps->iFoliageSoundTime = 0;
		}
		return;
	}

	frac = ( pm->xyspeed - bg_foliagesnd_minspeed.integer )
		   / ( bg_foliagesnd_maxspeed.integer - bg_foliagesnd_minspeed.integer );
	if ( frac > 1.0f ) {
		frac = 1.0f;
	}

	interval = (int)( ( bg_foliagesnd_fastinterval.integer
							   - bg_foliagesnd_slowinterval.integer ) * frac
					  + bg_foliagesnd_slowinterval.integer );

	if ( pm->ps->iFoliageSoundTime + interval >= pm->cmd.serverTime ) {
		return;
	}

	VectorScale( pm->mins, 0.75f, mins );
	VectorScale( pm->maxs, 0.75f, maxs );
	maxs[2] = pm->maxs[2] * 0.9f;

	PM_trace( &trace, pm->ps->origin, mins, maxs, pm->ps->origin, pm->ps->clientNum, CONTENTS_FOLIAGE );
	if ( trace.startsolid ) {
		PM_AddEvent( EV_FOLIAGE_SOUND );
		pm->ps->iFoliageSoundTime = pm->cmd.serverTime;
	}
}

/*
==============
PM_WaterEvents

Generate sound events for entering and leaving water
==============
*/
static void PM_WaterEvents( void ) {
	//
	// if just entered a water volume, play a sound
	//
	if ( !pml.previous_waterlevel && pm->waterlevel ) {
		PM_AddEvent( EV_WATER_TOUCH );
	}

	//
	// if just completely exited a water volume, play a sound
	//
	if ( pml.previous_waterlevel && !pm->waterlevel ) {
		PM_AddEvent( EV_WATER_LEAVE );
	}
}

/*
================
PM_DropTimers
================
*/
static void PM_DropTimers( void ) {
	// drop misc timing counter
	if ( pm->ps->pm_time ) {
		if ( pml.msec >= pm->ps->pm_time ) {
			pm->ps->pm_flags &= ~( PMF_TIME_LAND | PMF_TIME_KNOCKBACK | PMF_TIME_HARDLAND );
			pm->ps->pm_time = 0;
		} else {
			pm->ps->pm_time -= pml.msec;
		}
	}

	// drop animation counter
	if ( pm->ps->legsTimer > 0 ) {
		pm->ps->legsTimer -= pml.msec;
		if ( pm->ps->legsTimer < 0 ) {
			pm->ps->legsTimer = 0;
		}
	}

	if ( pm->ps->torsoTimer > 0 ) {
		pm->ps->torsoTimer -= pml.msec;
		if ( pm->ps->torsoTimer < 0 ) {
			pm->ps->torsoTimer = 0;
		}
	}
}

/*
================
PM_UpdateLean
================
*/
void PM_UpdateLean( playerState_t *ps, const usercmd_t *cmd,
					void ( *trace )( trace_t *results, const vec3_t start, const vec3_t mins,
									 const vec3_t maxs, const vec3_t end, int passEntityNum,
									 int contentMask ) ) {
	trace_t leanTrace;
	vec3_t start, end;
	vec3_t mins, maxs;
	int leaning;
	float maxLean;
	float leanFrac;
	float blockedFrac;
	int effectiveStance;

	leaning = 0;
	if ( ( cmd->wbuttons & ( WBUTTON_LEANLEFT | WBUTTON_LEANRIGHT ) )
		 && !( ps->pm_flags & PMF_IGNORE_INPUT )
		 && ps->pm_type < PM_DEAD
		 && ( ps->groundEntityNum != ENTITYNUM_NONE || ps->pm_type == PM_NORMAL_LINKED ) ) {
		if ( cmd->wbuttons & WBUTTON_LEANLEFT ) {
			leaning = -1;
		}
		if ( cmd->wbuttons & WBUTTON_LEANRIGHT ) {
			leaning++;
		}
	}

	if ( ps->eFlags & EF_TURRET_ACTIVE ) {
		leaning = 0;
	}

	effectiveStance = PM_GetEffectiveStance( ps );
	if ( effectiveStance == PM_EFF_STANCE_PRONE ) {
		maxLean = 0.25f;
	} else {
		maxLean = 0.5f;
	}

	leanFrac = ps->leanf;

	if ( !leaning ) {
		if ( leanFrac > 0 ) {
			leanFrac -= ( pml.msec / 280.0f ) * maxLean;
			if ( leanFrac < 0 ) {
				leanFrac = 0;
			}
		} else if ( leanFrac < 0 ) {
			leanFrac += ( pml.msec / 280.0f ) * maxLean;
			if ( leanFrac > 0 ) {
				leanFrac = 0;
			}
		}
	} else if ( leaning > 0 ) {
		if ( leanFrac < maxLean ) {
			leanFrac += ( pml.msec / 350.0f ) * maxLean;
		}
		if ( leanFrac > maxLean ) {
			leanFrac = maxLean;
		}
	} else {
		if ( leanFrac > -maxLean ) {
			leanFrac -= ( pml.msec / 350.0f ) * maxLean;
		}
		if ( leanFrac < -maxLean ) {
			leanFrac = -maxLean;
		}
	}

	ps->leanf = leanFrac;

	if ( ps->leanf != 0 ) {
		// trace out to the fully leaned position and give back however much
		// clearance there was
		leaning = PM_FloatSign( ps->leanf );
		VectorCopy( ps->origin, start );
		start[2] += ps->viewHeightCurrent;
		VectorCopy( start, end );

		AddLeanToPosition( end, ps->viewangles[YAW], leaning, 16.0f, 20.0f );

		VectorSet( mins, -8, -8, -8 );
		VectorSet( maxs, 8, 8, 8 );

		trace( &leanTrace, start, mins, maxs, end, ps->clientNum, MASK_CLIENTSOLID );

		blockedFrac = UnGetLeanFraction( leanTrace.fraction );
		if ( fabs( ps->leanf ) > blockedFrac ) {
			ps->leanf = PM_FloatSign( ps->leanf ) * blockedFrac;
		}
	}
}

#pragma optimize( "p", on )

/*
================
BG_CheckProneTurned

Can a prone body turn to newProneYaw?  The further the body is turned from
the view, the more it is bent at the waist: test the legs along a yaw part
way between, with the feet pulled in.
================
*/
qboolean BG_CheckProneTurned( playerState_t *ps, float newProneYaw,
							  void ( *trace )( trace_t *results, const vec3_t start, const vec3_t mins,
											   const vec3_t maxs, const vec3_t end, int passEntityNum,
											   int contentMask ) ) {
	float delta;
	float absDelta;
	float fraction;
	float bodyFraction;
	float testYaw;
	float proneFeetDist;

	delta = AngleDelta( newProneYaw, ps->viewangles[YAW] );
	absDelta = fabs( delta );
	fraction = absDelta / 240.0f;
	bodyFraction = 1.0f - fraction;
	testYaw = AngleNormalize360Accurate( newProneYaw - bodyFraction * delta );
	proneFeetDist = bodyFraction * 60.0f + fraction * 45.0f;

	return BG_CheckProne( ps->clientNum, ps->origin, ps->maxs[0], 30.0f, testYaw,
						  &ps->fTorsoHeight, &ps->fTorsoPitch, &ps->fWaistPitch, qtrue,
						  ps->groundEntityNum != ENTITYNUM_NONE, NULL, trace, NULL, qfalse,
						  proneFeetDist );
}

/*
================
PM_UpdateViewAngles

This can be used as another entry point when only the viewangles are being
updated instead of a full move
================
*/
void PM_UpdateViewAngles( playerState_t *ps, const usercmd_t *cmd,
						  void ( *trace )( trace_t *results, const vec3_t start, const vec3_t mins,
										   const vec3_t maxs, const vec3_t end, int passEntityNum,
										   int contentMask ) ) {
	short temp;
	int i;
	float oldViewYaw;
	float newViewYaw;
	float ladderYaw;
	float diff;
	float delta;
	float oldDelta;
	float newDelta;
	float newProneYaw;
	float step;
	qboolean proneBlocked;
	qboolean retry;
	qboolean valid;

	if ( ps->pm_type == PM_INTERMISSION ) {
		return;     // no view changes at all
	}

	if ( ps->pm_type >= PM_DEAD ) {
		if ( ps->stats[STAT_DEAD_YAW] == 999 ) {
			ps->stats[STAT_DEAD_YAW] = (int)SHORT2ANGLE( (short)( cmd->angles[YAW] + ps->delta_angles[YAW] ) );
		}
		PM_UpdateLean( ps, cmd, trace );
		return;
	}

	oldViewYaw = ps->viewangles[YAW];

	// circularly clamp the angles with deltas
	for ( i = 0; i < 3; i++ ) {
		temp = (short)( cmd->angles[i] + ps->delta_angles[i] );
		if ( i == PITCH ) {
			// don't let the player look up or down more than 90 degrees
			if ( temp > 16000 ) {
				ps->delta_angles[i] = 16000 - cmd->angles[i];
				temp = 16000;
			} else if ( temp < -16000 ) {
				ps->delta_angles[i] = -16000 - cmd->angles[i];
				temp = -16000;
			}
		}
		ps->viewangles[i] = SHORT2ANGLE( temp );
	}

	newViewYaw = ps->viewangles[YAW];

	// on a ladder the view is capped around the ladder's facing
	if ( ( ps->pm_flags & PMF_LADDER ) && ps->groundEntityNum == ENTITYNUM_NONE ) {
		if ( bg_ladder_yawcap.integer ) {
			ladderYaw = vectoyaw( ps->vLadderVec ) + 180.0f;
			diff = AngleDelta( ladderYaw, ps->viewangles[YAW] );
			if ( diff > bg_ladder_yawcap.integer || diff < -bg_ladder_yawcap.integer ) {
				if ( diff > bg_ladder_yawcap.integer ) {
					diff -= bg_ladder_yawcap.integer;
				} else {
					diff += bg_ladder_yawcap.integer;
				}
				ps->delta_angles[YAW] += ANGLE2SHORT( diff );
				if ( diff > 0 ) {
					ps->viewangles[YAW] = AngleNormalize360Accurate( ladderYaw - bg_ladder_yawcap.integer );
				} else {
					ps->viewangles[YAW] = AngleNormalize360Accurate( bg_ladder_yawcap.integer + ladderYaw );
				}
			}
		}
	}

	// prone caps the view around the direction the body is lying in
	if ( ( ps->pm_flags & PMF_PRONE ) && !( ps->eFlags & EF_TURRET_ACTIVE ) ) {
		if ( g_debugProneCheck.integer ) {
			vec3_t debugStart, debugEnd, debugForward;
			float angle;
			float sr, sp, sy, cr, cp, cy;

			VectorCopy( ps->origin, debugStart );
			debugStart[2] += ps->proneViewHeight;
			angle = ps->viewangles[YAW] * ( M_PI * 2 / 360 );
			SinCos( angle, &sy, &cy );
			angle = ps->viewangles[PITCH] * ( M_PI * 2 / 360 );
			SinCos( angle, &sp, &cp );
			debugForward[0] = cp * cy;
			debugForward[1] = cp * sy;
			debugForward[2] = -sp;
			if ( !debugForward ) {
				angle = ps->viewangles[ROLL] * ( M_PI * 2 / 360 );
				SinCos( angle, &sr, &cr );
			}

			VectorMA( debugStart, 18.0f, debugForward, debugEnd );

			trap_AddDebugLine( debugStart, debugEnd, colorWhite, 1, 1 );
			G_DebugArc( debugStart, 16.0f,
						ps->proneDirection - bg_prone_yawcap.value,
						bg_prone_yawcap.value + ps->proneDirection,
						colorWhite, 1, 1 );
		}

		proneBlocked = qfalse;
		delta = AngleDelta( ps->proneDirection, ps->viewangles[YAW] );

		if ( delta > bg_prone_yawcap.integer - 5 || delta < 5 - bg_prone_yawcap.integer
			 || ( ( cmd->forwardmove || cmd->rightmove ) && delta != 0 ) ) {
			// turn the body toward the view if there is room for it
			step = pml.frametime * 55.0f;
			if ( fabs( delta ) < step ) {
				newProneYaw = ps->viewangles[YAW];
			} else if ( delta > 0 ) {
				newProneYaw = ps->proneDirection - step;
			} else {
				newProneYaw = step + ps->proneDirection;
			}

			// back off a degree at a time until the body fits
			retry = qtrue;
			for ( ;; ) {
				if ( BG_CheckProneTurned( ps, newProneYaw, trace ) ) {
					if ( BG_CheckProne( ps->clientNum, ps->origin, ps->maxs[0], 30.0f, ps->viewangles[YAW],
										NULL, NULL, NULL, qtrue, ps->groundEntityNum != ENTITYNUM_NONE, NULL,
										trace, NULL, qfalse, 45.0f )
						 && BG_CheckProne( ps->clientNum, ps->origin, ps->maxs[0], 30.0f, newProneYaw,
										   NULL, NULL, NULL, qtrue, ps->groundEntityNum != ENTITYNUM_NONE, NULL,
										   trace, NULL, qfalse, 45.0f ) ) {
						ps->proneDirection = newProneYaw;
					} else {
						proneBlocked = qtrue;
					}
					break;
				}
				if ( !retry ) {
					break;
				}
				delta = AngleDelta( ps->proneDirection, newProneYaw );
				retry = fabs( delta ) > 1.0;
				if ( retry ) {
					if ( delta > 0 ) {
						delta = 1.0f;
					} else {
						delta = -1.0f;
					}
				} else {
					proneBlocked = qtrue;
				}
				newProneYaw = AngleNormalize360Accurate( newProneYaw + delta );
			}
		}

		// the body could not follow: turn the view back toward the body
		// until the two agree
		delta = AngleDelta( ps->proneDirection, ps->viewangles[YAW] );
		if ( delta != 0 ) {
			newProneYaw = ps->proneDirection;
			retry = qtrue;
			for ( ;; ) {
				valid = BG_CheckProne( ps->clientNum, ps->origin, ps->maxs[0], 30.0f, newProneYaw,
									   NULL, NULL, NULL, qtrue, ps->groundEntityNum != ENTITYNUM_NONE,
									   NULL, trace, NULL, qfalse, 45.0f );
				if ( valid && BG_CheckProneTurned( ps, newProneYaw, trace ) ) {
					ps->proneDirection = newProneYaw;
					break;
				}
				if ( !retry ) {
					break;
				}
				retry = fabs( delta ) > 1.0;
				if ( retry ) {
					if ( delta > 0 ) {
						delta = 1.0f;
					} else {
						delta = -1.0f;
					}
				}
				proneBlocked = qtrue;
				ps->delta_angles[YAW] += ANGLE2SHORT( delta );
				ps->viewangles[YAW] = AngleNormalize360Accurate( delta + ps->viewangles[YAW] );
				delta = AngleDelta( ps->proneDirection, ps->viewangles[YAW] );
				if ( !valid ) {
					newProneYaw = AngleNormalize360Accurate( delta + newProneYaw );
				}
			}
		}

		if ( delta > bg_prone_yawcap.integer || delta < -bg_prone_yawcap.integer ) {
			if ( delta > bg_prone_yawcap.integer ) {
				delta -= bg_prone_yawcap.integer;
			} else {
				delta += bg_prone_yawcap.integer;
			}
			ps->delta_angles[YAW] += ANGLE2SHORT( delta );
			if ( delta > 0 ) {
				ps->viewangles[YAW] = AngleNormalize360Accurate( ps->proneDirection - bg_prone_yawcap.integer );
			} else {
				ps->viewangles[YAW] = AngleNormalize360Accurate( bg_prone_yawcap.integer + ps->proneDirection );
			}
		}

		if ( proneBlocked ) {
			ps->pm_flags |= PMF_PRONE_BLOCKED;

			// keep a slow turn going in the direction the player is turning
			oldDelta = AngleDelta( oldViewYaw, ps->viewangles[YAW] );
			if ( fabs( oldDelta ) <= 1.0 ) {
				newDelta = AngleDelta( newViewYaw, ps->viewangles[YAW] );
				if ( newDelta * oldDelta > 0 ) {
					oldDelta *= 0.98f;
					ps->viewangles[YAW] = AngleNormalize360Accurate( oldDelta + ps->viewangles[YAW] );
					ps->delta_angles[YAW] += ANGLE2SHORT( oldDelta );
				}
			}
		}

		diff = AngleDelta( ps->proneTorsoPitch, ps->viewangles[PITCH] );
		if ( diff > 45.0f || diff < -45.0f ) {
			if ( diff > 45.0f ) {
				diff -= 45.0f;
			} else {
				diff += 45.0f;
			}
			ps->delta_angles[PITCH] += ANGLE2SHORT( diff );
			if ( diff > 0 ) {
				ps->viewangles[PITCH] = AngleNormalize180Accurate( ps->proneTorsoPitch - 45.0f );
			} else {
				ps->viewangles[PITCH] = AngleNormalize180Accurate( ps->proneTorsoPitch + 45.0f );
			}
		}
	}

	if ( ps->pm_type != PM_UFO && ps->pm_type != PM_NOCLIP && ps->pm_type != PM_SPECTATOR ) {
		PM_UpdateLean( ps, cmd, trace );
	}
}

/*
================
PM_UpdatePronePitch

Track the ground under a prone body: the pitch it is lying at and the pitch the
torso should point down.
================
*/
static void PM_UpdatePronePitch( void ) {
	float target;
	float diff;
	float step;

	if ( !( pm->ps->pm_flags & PMF_PRONE ) ) {
		return;
	}

	if ( pm->ps->groundEntityNum == ENTITYNUM_NONE ) {
		if ( !BG_CheckProne( pm->ps->clientNum, pm->ps->origin, pm->ps->maxs[0], 30.0f,
							 pm->ps->proneDirection,
							 &pm->ps->fTorsoHeight, &pm->ps->fTorsoPitch,
							 &pm->ps->fWaistPitch, qtrue, qfalse,
							 pml.groundPlane ? pml.groundTrace.normal : NULL,
							 pm->trace3, pm->trace2, qfalse, 60.0f ) ) {
			PM_AddEvent( EV_STANCE_FORCE_CROUCH );
			pm->ps->pm_flags |= PMF_PRONE_BLOCKED;
		}
	} else if ( pml.groundPlane && pml.groundTrace.normal[2] < MIN_WALK_NORMAL ) {
		PM_AddEvent( EV_STANCE_FORCE_CROUCH );
	}

	if ( pml.groundPlane ) {
		target = PitchForYawOnNormal( pm->ps->proneDirection, pml.groundTrace.normal );
	} else {
		target = 0;
	}

	diff = AngleDelta( target, pm->ps->proneDirectionPitch );
	if ( diff != 0 ) {
		step = pml.frametime * 70.0f;
		if ( PM_FloatAbs( diff ) > step ) {
			pm->ps->proneDirectionPitch += PM_FloatSign( diff ) * step;
		} else {
			pm->ps->proneDirectionPitch += diff;
		}
		pm->ps->proneDirectionPitch = AngleNormalize180Accurate( pm->ps->proneDirectionPitch );
	}

	if ( pml.groundPlane ) {
		target = PitchForYawOnNormal( pm->ps->viewangles[YAW], pml.groundTrace.normal );
	} else {
		target = 0;
	}

	diff = AngleDelta( target, pm->ps->proneTorsoPitch );
	if ( diff != 0 ) {
		step = pml.frametime * 70.0f;
		if ( PM_FloatAbs( diff ) > step ) {
			pm->ps->proneTorsoPitch += PM_FloatSign( diff ) * step;
		} else {
			pm->ps->proneTorsoPitch += diff;
		}
		pm->ps->proneTorsoPitch = AngleNormalize180Accurate( pm->ps->proneTorsoPitch );
	}
}

#pragma optimize( "p", off )

/*
================
PM_SetProneMovementOverride
================
*/
void PM_SetProneMovementOverride( void ) {
	if ( pm->ps->pm_flags & PMF_PRONE ) {
		pm->ps->pm_flags |= PMF_PRONE_MOVEOVERRIDE;
	}
}

/*
================
PM_UpdatePlayerWalkingFlag

Holding the aim-down-sight button walks, unless prone or reloading.
================
*/
static void PM_UpdatePlayerWalkingFlag( void ) {
	pm->ps->pm_flags &= ~PMF_WALKING;

	if ( pm->ps->pm_type >= PM_DEAD ) {
		return;
	}
	if ( !( pm->cmd.buttons & BUTTON_ADS ) ) {
		return;
	}
	if ( pm->ps->pm_flags & PMF_PRONE ) {
		return;
	}
	if ( !( pm->ps->pm_flags & PMF_ADS ) ) {
		return;
	}
	if ( pm->ps->weaponstate == WEAPON_RELOADING
		 || pm->ps->weaponstate == WEAPON_RELOAD_START
		 || pm->ps->weaponstate == WEAPON_RELOAD_END
		 || pm->ps->weaponstate == WEAPON_RELOAD_START_INTERUPT
		 || pm->ps->weaponstate == WEAPON_RELOADING_INTERUPT ) {
		return;
	}

	pm->ps->pm_flags |= PMF_WALKING;
}

/*
==============
PM_CheckLadderMove

Checks to see if we are on a ladder
==============
*/
static void PM_CheckLadderMove( void ) {
	vec3_t spot;
	vec3_t flatforward;
	vec3_t mins, maxs;
	trace_t trace;
	float tracedist;
	qboolean wasOnLadder;
	qboolean climbing;

	if ( pm->ps->pm_time && ( pm->ps->pm_flags & ( PMF_TIME_LAND | PMF_TIME_KNOCKBACK ) ) ) {
		return;
	}

	if ( pml.walking ) {
		tracedist = 8.0f;
	} else {
		tracedist = 30.0f;
	}

	wasOnLadder = ( pm->ps->pm_flags & PMF_LADDER ) != 0;
	climbing = wasOnLadder && pm->ps->groundEntityNum == ENTITYNUM_NONE;
	if ( climbing ) {
		// keep looking at the ladder we are already on
		VectorNegate( pm->ps->vLadderVec, flatforward );
	} else {
		flatforward[0] = pml.forward[0];
		flatforward[1] = pml.forward[1];
		flatforward[2] = 0;
		VectorNormalize( flatforward );
	}

	pm->ps->pm_flags &= ~PMF_LADDER;

	if ( pm->ps->pm_type >= PM_DEAD ) {
		pm->ps->groundEntityNum = ENTITYNUM_NONE;
		pml.groundPlane = qfalse;
		pml.almostGroundPlane = qfalse;
		pml.walking = qfalse;
		return;
	}

	if ( PM_GetEffectiveStance( pm->ps ) == PM_EFF_STANCE_PRONE ) {
		return;
	}
	if ( pm->cmd.serverTime - pm->ps->jumpTime < pm_ladderJumpTime ) {
		return;
	}

	VectorCopy( pm->mins, mins );
	mins[0] += 6.0f;
	mins[1] += 6.0f;
	mins[2] = 8.0f;
	VectorCopy( pm->maxs, maxs );
	maxs[0] -= 6.0f;
	maxs[1] -= 6.0f;
	if ( maxs[2] < 8.0f ) {
		maxs[2] = 8.0f;
	}

	VectorMA( pm->ps->origin, tracedist, flatforward, spot );
	PM_trace( &trace, pm->ps->origin, mins, maxs, spot, pm->ps->clientNum, pm->tracemask );

	if ( trace.fraction < 1.0f && ( trace.surfaceFlags & SURF_LADDER ) ) {
		if ( !pml.walking || pm->cmd.forwardmove > 0 ) {
			VectorCopy( trace.normal, pm->ps->vLadderVec );
			if ( wasOnLadder ) {
				pm->ps->pm_flags |= PMF_LADDER;
				return;
			}

			// a new ladder must also be there when facing it squarely
			VectorNegate( pm->ps->vLadderVec, flatforward );
			VectorMA( pm->ps->origin, tracedist, flatforward, spot );
			PM_trace( &trace, pm->ps->origin, mins, maxs, spot, pm->ps->clientNum, pm->tracemask );
			if ( trace.fraction < 1.0f && ( trace.surfaceFlags & SURF_LADDER ) ) {
				pm->ps->pm_flags |= PMF_LADDER;
				return;
			}
		}
	}

	if ( climbing ) {
		// fell off the ladder
		BG_AnimScriptEvent( pm->ps, ANIM_ET_JUMP, qfalse, qtrue );
	}
}

#pragma optimize( "p", on )

/*
============
PM_LadderMove
============
*/
static void PM_LadderMove( void ) {
	float wishspeed, scale;
	vec3_t wishdir, wishvel;
	vec3_t ladder_right;
	float upscale;
	float dot, drop;
	float negDot;
	int movementDir;

	if ( PM_CheckJump() ) {
		PM_AirMove();
		pm->ps->jumpTime = pm->cmd.serverTime;
		return;
	}

	upscale = ( pml.forward[2] + 0.25f ) * 2.5f;
	if ( upscale > 1.0f ) {
		upscale = 1.0f;
	} else if ( upscale < -1.0f ) {
		upscale = -1.0f;
	}

	// forward/right should be horizontal only
	pml.forward[2] = 0;
	VectorNormalize( pml.forward );
	pml.right[2] = 0;
	VectorNormalize2( pml.right, ladder_right );

	// the strafe axis is the part of right that lies in the ladder plane
	ProjectPointOnPlane( pml.right, ladder_right, pm->ps->vLadderVec );

	scale = PM_CmdScale( &pm->cmd );

	VectorClear( wishvel );

	if ( pm->cmd.forwardmove ) {
		wishvel[2] = (float)pm->cmd.forwardmove * pm_ladderScale * scale * upscale;
	}

	if ( pm->cmd.rightmove ) {
		// strafe, so we can jump off the ladder
		VectorMA( wishvel, (float)pm->cmd.rightmove * scale * 0.2f, pml.right, wishvel );
	}

	wishspeed = VectorNormalize2( wishvel, wishdir );

	PM_Accelerate( wishdir, wishspeed, pm_accelerate );

	if ( !pm->cmd.forwardmove ) {
		if ( pm->ps->velocity[2] > 0 ) {
			pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
			if ( pm->ps->velocity[2] < 0 ) {
				pm->ps->velocity[2] = 0;
			}
		} else {
			pm->ps->velocity[2] += pm->ps->gravity * pml.frametime;
			if ( pm->ps->velocity[2] > 0 ) {
				pm->ps->velocity[2] = 0;
			}
		}
	}

	if ( !pm->cmd.rightmove ) {
		// sideways friction along the ladder
		wishdir[0] = pml.right[0];
		wishdir[1] = pml.right[1];
		VectorNormalize2D( wishdir );
		dot = wishdir[0] * pm->ps->velocity[0] + wishdir[1] * pm->ps->velocity[1];
		if ( dot != 0 ) {
			negDot = -dot;
			pm->ps->velocity[0] += negDot * wishdir[0];
			pm->ps->velocity[1] += negDot * wishdir[1];
			drop = pm_ladderfriction * pml.frametime * dot;
			if ( fabs( dot ) > fabs( drop ) ) {
				if ( fabs( drop ) < 1.0 ) {
					drop = PM_FloatSign( drop );
				}
				dot -= drop;
				pm->ps->velocity[0] += dot * wishdir[0];
				pm->ps->velocity[1] += dot * wishdir[1];
			}
		}
	}

	if ( !pml.walking ) {
		// hold on to the ladder
		dot = pm->ps->vLadderVec[0] * pm->ps->velocity[0]
			  + pm->ps->vLadderVec[1] * pm->ps->velocity[1];
		negDot = -dot;
		pm->ps->velocity[0] += negDot * pm->ps->vLadderVec[0];
		pm->ps->velocity[1] += negDot * pm->ps->vLadderVec[1];

		dot = wishvel[2] > 0 ? -500.0f : -250.0f;
		pm->ps->velocity[0] += dot * pm->ps->vLadderVec[0];
		pm->ps->velocity[1] += dot * pm->ps->vLadderVec[1];
	}

	PM_StepSlideMove( qfalse );     // no gravity while going up ladder

	// always point the legs at the ladder
	scale = vectoyaw( pm->ps->vLadderVec ) + 180.0f;
	movementDir = (int)AngleDelta( scale, pm->ps->viewangles[YAW] );
	if ( abs( movementDir ) > 75 ) {
		movementDir = movementDir > 0 ? 75 : -75;
	}
	pm->ps->movementDir = (signed char)movementDir;
}

#pragma optimize( "p", off )

/*
================
PmoveSingle
================
*/
void PmoveSingle( pmove_t *pmove ) {
	vec3_t delta;
	float deltaX;
	int stance;

	BG_AnimUpdatePlayerStateConditions( pmove );

	pmove->watertype = 0;
	pmove->waterlevel = 0;

	pm = pmove;

	// this counter lets us debug movement problems with a journal
	// by setting a conditional breakpoint for the previous frame
	c_pmove++;

	if ( pm->ps->pm_flags & PMF_IGNORE_INPUT ) {
		pmove->cmd.buttons = 0;
		pmove->cmd.wbuttons &= ( WBUTTON_CROUCH | WBUTTON_PRONE | WBUTTON_NOSTANCEEVENT );
		pmove->cmd.forwardmove = 0;
		pmove->cmd.rightmove = 0;
		pmove->cmd.upmove = 0;
	}

	// if talk button is down, dissallow all input
	// this is to prevent any possible intercept proxy from
	// adding fake talk balloons
	if ( pmove->cmd.buttons & BUTTON_TALK ) {
		pmove->cmd.buttons &= ( BUTTON_TALK | BUTTON_ADS );
		pmove->cmd.wbuttons &= ( WBUTTON_CROUCH | WBUTTON_PRONE | WBUTTON_NOSTANCEEVENT );
		pmove->cmd.forwardmove = 0;
		pmove->cmd.rightmove = 0;
		pmove->cmd.upmove = 0;
	}

	pm->ps->pm_flags &= ~PMF_PRONE_BLOCKED;

	if ( pm->ps->pm_type >= PM_DEAD ) {
		pm->tracemask &= ~CONTENTS_BODY;    // corpses can fly through bodies
	}

	// a prone player who pushes harder on the stick than last frame breaks out
	// of whatever the weapon was doing
	if ( pm->ps->pm_flags & PMF_PRONE ) {
		if ( ( pm->cmd.forwardmove != pm->oldcmd.forwardmove
			   && fabs( pm->cmd.forwardmove ) > fabs( pm->oldcmd.forwardmove ) )
			 || ( pm->cmd.rightmove != pm->oldcmd.rightmove
				  && fabs( pm->cmd.rightmove ) > fabs( pm->oldcmd.rightmove ) ) ) {
			if ( PM_InteruptWeaponWithProneMove() ) {
				pm->ps->pm_flags &= ~PMF_PRONE_MOVEOVERRIDE;
				PM_ClearAimDownSightFlag();
			}
		} else if ( !( pm->ps->pm_flags & PMF_ADS )
					&& ( pm->ps->weaponstate == WEAPON_READY
						 || pm->ps->weaponstate == WEAPON_RAISING
						 || pm->ps->weaponstate == WEAPON_DROPPING
						 || pm->ps->weaponstate == WEAPON_RELOADING ) ) {
			pm->ps->pm_flags &= ~PMF_PRONE_MOVEOVERRIDE;
		}
	} else {
		pm->ps->pm_flags &= ~PMF_PRONE_MOVEOVERRIDE;
	}

	pml.weaponInfo = BG_GetInfoForWeapon( pm->ps->weapon );

	stance = PM_GetEffectiveStance( pm->ps );

	if ( ( pm->ps->pm_flags & PMF_ADS ) && stance == PM_EFF_STANCE_PRONE ) {
		pm->cmd.forwardmove = 0;
		pm->cmd.rightmove = 0;
	}

	// set the talk balloon flag
	if ( pm->cmd.buttons & BUTTON_TALK ) {
		pm->ps->eFlags |= EF_TALK;
	} else {
		pm->ps->eFlags &= ~EF_TALK;
	}

	// set the firing flag for continuous beam weapons
	pm->ps->eFlags &= ~EF_FIRING;
	if ( pm->ps->pm_type != PM_INTERMISSION && !( pm->ps->pm_flags & PMF_RESPAWNED ) ) {
		if ( pm->ps->weaponstate == WEAPON_READY || pm->ps->weaponstate == WEAPON_FIRING ) {
			if ( PM_WeaponAmmoAvailable( pm->ps->weapon ) ) {
				if ( pm->cmd.buttons & BUTTON_ATTACK ) {
					pm->ps->eFlags |= EF_FIRING;
				}
			}
		}
	}

	// clear the respawned flag if attack is cleared
	if ( pm->ps->pm_type < PM_DEAD && !( pm->cmd.buttons & BUTTON_ATTACK ) ) {
		pm->ps->pm_flags &= ~PMF_RESPAWNED;
	}

	// clear all pmove local vars
	memset( &pml, 0, sizeof( pml ) );

	// determine the time
	pml.msec = pmove->cmd.serverTime - pm->ps->commandTime;
	if ( pml.msec < 1 ) {
		pml.msec = 1;
	} else if ( pml.msec > 200 ) {
		pml.msec = 200;
	}
	pmove->ps->commandTime = pmove->cmd.serverTime;

	// save old org in case we get stuck
	VectorCopy( pm->ps->origin, pml.previous_origin );

	// save old velocity for crashlanding
	VectorCopy( pm->ps->velocity, pml.previous_velocity );

	pml.frametime = pml.msec * 0.001f;

	pml.weaponInfo = BG_GetInfoForWeapon( pm->ps->weapon );

	PM_AdjustAimSpreadScale();

	// update the viewangles
	PM_UpdateViewAngles( pm->ps, &pm->cmd, pm->trace3 );

	AngleVectors( pm->ps->viewangles, pml.forward, pml.right, pml.up );

	if ( pm->cmd.upmove < 10 ) {
		// not holding jump
		pm->ps->pm_flags &= ~PMF_JUMP_HELD;
	}

	// decide if backpedaling animations should be used
	if ( pm->cmd.forwardmove < 0 ) {
		pm->ps->pm_flags |= PMF_BACKWARDS_RUN;
	} else if ( pm->cmd.forwardmove > 0 || ( pm->cmd.forwardmove == 0 && pm->cmd.rightmove ) ) {
		pm->ps->pm_flags &= ~PMF_BACKWARDS_RUN;
	}

	if ( pm->ps->pm_type >= PM_DEAD ) {
		pm->cmd.forwardmove = 0;
		pm->cmd.rightmove = 0;
		pm->cmd.upmove = 0;
	}

	if ( stance == PM_EFF_STANCE_PRONE && ( pm->ps->pm_flags & PMF_PRONE_MOVEOVERRIDE ) ) {
		pm->cmd.forwardmove = 0;
		pm->cmd.rightmove = 0;
	}

	switch ( pm->ps->pm_type ) {
	case PM_SPECTATOR:
		pm->ps->pm_flags &= ~PMF_LADDER;
		PM_UpdateAimDownSightFlag();
		PM_UpdatePlayerWalkingFlag();
		PM_CheckDuck();
		PM_FlyMove();
		PM_DropTimers();
		return;

	case PM_NOCLIP:
		pm->ps->pm_flags &= ~PMF_LADDER;
		PM_UpdateAimDownSightFlag();
		PM_UpdatePlayerWalkingFlag();
		PM_NoclipMove();
		PM_DropTimers();
		return;

	case PM_UFO:
		pm->ps->pm_flags &= ~PMF_LADDER;
		PM_UpdateAimDownSightFlag();
		PM_UpdatePlayerWalkingFlag();
		PM_UFOMove();
		PM_DropTimers();
		return;

	case PM_INTERMISSION:
		pm->ps->pm_flags &= ~PMF_LADDER;
		return;     // no movement at all

	case PM_NORMAL_LINKED:
	case PM_DEAD_LINKED:
		// the mover owns the origin
		pm->ps->pm_flags &= ~PMF_LADDER;
		pm->ps->groundEntityNum = ENTITYNUM_NONE;
		pml.groundPlane = qfalse;
		pml.almostGroundPlane = qfalse;
		pml.walking = qfalse;
		PM_UpdateAimDownSightFlag();
		PM_UpdatePlayerWalkingFlag();
		PM_CheckDuck();
		PM_DropTimers();
		PM_Footsteps();
		PM_Weapon();
		return;

	default:
		break;
	}

	if ( pm->ps->eFlags & EF_TURRET_ACTIVE ) {
		// a mounted weapon holds us in place
		pm->ps->pm_flags &= ~PMF_LADDER;
		pm->ps->groundEntityNum = ENTITYNUM_NONE;
		pml.groundPlane = qfalse;
		pml.almostGroundPlane = qfalse;
		pml.walking = qfalse;
		PM_UpdateAimDownSightFlag();
		PM_UpdatePlayerWalkingFlag();
		PM_CheckDuck();
		PM_DropTimers();
		PM_Footsteps();
		return;
	}

	PM_SetWaterLevel();
	pml.previous_waterlevel = pmove->waterlevel;

	PM_CheckDuck();

	// set groundentity
	PM_GroundTrace();

	PM_UpdateAimDownSightFlag();
	PM_UpdatePlayerWalkingFlag();
	PM_UpdatePronePitch();

	if ( pm->ps->pm_type == PM_DEAD ) {
		PM_DeadMove();
	}

	PM_CheckLadderMove();

	PM_DropTimers();

	if ( pm->ps->pm_flags & PMF_LADDER ) {
		PM_LadderMove();
	} else if ( pml.walking ) {
		// walking on ground
		PM_WalkMove();
	} else {
		// airborne
		PM_AirMove();
	}

	// set groundentity, watertype, and waterlevel
	PM_GroundTrace();
	PM_SetWaterLevel();

	// footstep events / legs animations
	PM_Footsteps();

	// weapons
	PM_Weapon();

	PM_FoliageSounds();

	// entering / leaving water splashes
	PM_WaterEvents();

	// if the move came out a lot shorter than the velocity asked for, take the
	// velocity from the move that actually happened
	deltaX = pm->ps->origin[0] - pml.previous_origin[0];
	delta[1] = pm->ps->origin[1] - pml.previous_origin[1];
	delta[2] = pm->ps->origin[2] - pml.previous_origin[2];
	if ( ( delta[2] * delta[2] + delta[1] * delta[1] + deltaX * deltaX )
		 / ( pml.frametime * pml.frametime )
		 < ( pm->ps->velocity[2] * pm->ps->velocity[2]
			 + pm->ps->velocity[1] * pm->ps->velocity[1]
			 + pm->ps->velocity[0] * pm->ps->velocity[0] ) * 0.25f ) {
		pm->ps->velocity[0] = deltaX * ( 1.0f / pml.frametime );
		pm->ps->velocity[1] = delta[1] * ( 1.0f / pml.frametime );
		pm->ps->velocity[2] = delta[2] * ( 1.0f / pml.frametime );
	}

	// snap some parts of playerstate to save network bandwidth
	trap_SnapVector( pm->ps->velocity );
}

/*
================
Pmove

Can be called by either the server or the client
================
*/
void Pmove( pmove_t *pmove ) {
	int finalTime;

	finalTime = pmove->cmd.serverTime;

	if ( finalTime < pmove->ps->commandTime ) {
		return;     // should not happen
	}

	if ( finalTime > pmove->ps->commandTime + 1000 ) {
		pmove->ps->commandTime = finalTime - 1000;
	}

	pm = pmove;
	pm->numtouch = 0;

	// chop the move up if it is too long, to prevent framerate
	// dependent behavior
	while ( pmove->ps->commandTime != finalTime ) {
		int msec;

		msec = finalTime - pmove->ps->commandTime;

		if ( pmove->pmove_fixed ) {
			if ( msec > pmove->pmove_msec ) {
				msec = pmove->pmove_msec;
			}
		} else {
			if ( msec > 66 ) {
				msec = 66;
			}
		}
		pmove->cmd.serverTime = pmove->ps->commandTime + msec;
		PmoveSingle( pmove );

		if ( pmove->ps->pm_flags & PMF_JUMP_HELD ) {
			pmove->cmd.upmove = 20;
		}
	}
}

/*
================
BG_GetSpeed

The climb rate on a ladder, the ground speed otherwise.
================
*/
float BG_GetSpeed( const playerState_t *ps, int time ) {
	if ( ps->pm_flags & PMF_LADDER ) {
		if ( time - ps->jumpTime < 500 ) {
			return 0;
		}
		return ps->velocity[2];
	}
	return sqrt( ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1] );
}
