// bg_local.h -- local definitions for the bg (both games) files

#ifndef __BG_LOCAL_H__
#define __BG_LOCAL_H__

#include "bg_public.h"

#define STEPSIZE            18
#define OVERCLIP            1.001f
#define JUMP_HEIGHT         39.0f   // fJumpPeak holds the height the jump started from

// all of the locals will be zeroed before each
// pmove, just to make damn sure we don't have
// any differences when running on client or server
typedef struct pml_t {
	vec3_t forward, right, up;
	float frametime;

	int msec;

	qboolean walking;
	qboolean groundPlane;
	qboolean almostGroundPlane;     // the ground is just below, too far to stand on
	trace_t groundTrace;

	float impactSpeed;

	vec3_t previous_origin;
	vec3_t previous_velocity;
	int previous_waterlevel;

	const struct weaponFileInfo_t *weaponInfo;
} pml_t;

extern pmove_t  *pm;
extern pml_t pml;

extern int c_pmove;

//
// bg_pmove.c
//
float       PM_FloatAbs( float value );
int         PM_FloatIsNegative( float value );
int         PM_FloatSign( float value );

void        PM_trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs,
					  const vec3_t end, int passEntityNum, int contentMask );
void        PM_AddEvent( int newEvent );
void        PM_AddTouchEnt( int entityNum );
void        PM_ClipVelocity( const vec3_t in, const vec3_t normal, vec3_t out, float overbounce );
int         PM_GetEffectiveStance( const playerState_t *ps );
float       PM_GetSlowdownFriction( void );
float       PM_GetJumpFactor( void );
int         PM_GetViewHeightLerpTime( const playerState_t *ps, int viewheight,
									  int viewHeightLerpDown );
void        PM_FootstepEvent( int oldBobCycle, int newBobCycle, qboolean footstep );
qboolean    PM_ShouldMakeFootsteps( void );
void        PM_SetProneMovementOverride( void );
qboolean    BG_CheckProneTurned( playerState_t *ps, float newProneYaw,
								 void ( *trace )( trace_t *results, const vec3_t start, const vec3_t mins,
												  const vec3_t maxs, const vec3_t end, int passEntityNum,
												  int contentMask ) );

//
// bg_slidemove.c
//
qboolean    PM_SlideMove( qboolean gravity );
void        PM_StepSlideMove( qboolean gravity );

//
// bg_weapon.c
//
void        PM_AdjustAimSpreadScale( void );
void        PM_UpdateAimDownSightFlag( void );
qboolean    PM_InteruptWeaponWithProneMove( void );
void        PM_Weapon( void );

#endif /* __BG_LOCAL_H__ */
