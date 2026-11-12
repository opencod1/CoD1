// cg_view.c -- setup all the parameters (position, angle, etc)
// for a 3D rendering

#include <string.h>
#include <stdlib.h>
#include <math.h>

#include "cg_local.h"

#define FOCUS_DISTANCE          512


#define LAND_DEFLECT_TIME       150
#define LAND_RETURN_TIME        300

#define DAMAGE_DEFLECT_TIME     100
#define DAMAGE_RETURN_TIME      400

// playerState_t->eFlags of a player riding a vehicle
#define EF_VEHICLE_VIEW         0x00020000  // the view turns with the vehicle
#define EF_VEHICLE_YAW          0x00040000  // ... its yaw as well as its pitch

// the skybox portal description
#define CS_SKYBOXORG            10

#define FOG_PORTALVIEW          2

void        MatrixTranspose( const float in[9], float out[9] );


static int skyPortalFogSet;     // only set the portal fog values once

/*
=================
CG_FxSetTestPosition

Places the FX test position 100 units in front of the view
=================
*/
void CG_FxSetTestPosition( void ) {
	float z;

	cg.testFxPos[0] = cg.refdef.viewaxis[0][0] * 100.0f + cg.refdef.vieworg[0];
	cg.testFxPos[1] = cg.refdef.viewaxis[0][1] * 100.0f + cg.refdef.vieworg[1];
	z = cg.refdef.viewaxis[0][2] * 100.0f + cg.refdef.vieworg[2];
	cg.testFxPos[2] = z;

	Com_Printf( "\n\nFX Testing position set to: (%f, %f, %f)\n\n",
				cg.testFxPos[0], cg.testFxPos[1], z );
}

/*
=================
CG_FxRestart
=================
*/
void CG_FxRestart( void ) {
	Com_Printf( "FX Restarting so off-line changes are loaded.\n" );
	trap_FX_FreeSystem();
	trap_FX_InitSystem();
}

/*
=================
CG_FxTest
=================
*/
void CG_FxTest( void ) {
	int effect;

	if ( trap_Argc() < 2 ) {
		Com_Printf( "Must supply filename from base path.  Optional restart time.\n" );
	}

	Q_strncpyz( cg.testFxName, CG_Argv( 1 ), sizeof( cg.testFxName ) );

	effect = trap_FX_RegisterEffect( cg.testFxName );
	Com_Printf( "Spawning Fx %s with ID: %d\n", cg.testFxName, effect );
	trap_FX_PlaySimpleEffectID( effect, cg.testFxPos );

	cg.testFxTime = cg.time;

	if ( trap_Argc() == 3 ) {
		cg.testFxRespawnTime = (int)( atof( CG_Argv( 2 ) ) * 1000.0 );
	} else {
		cg.testFxRespawnTime = 0;
	}
}

/*
=============================================================================

  MODEL TESTING

The viewthing and gun positioning tools from Q2 have been integrated and
enhanced into a single model testing facility.

Model viewing can begin with either "testmodel <modelname>" or "testgun <modelname>".

The names must be the full pathname after the basedir, like
"models/weapons/v_launch/tris.md3" or "players/male/tris.md3"

Testmodel will create a fake entity 100 units in front of the current view
position, directly facing the viewer.  It will remain immobile, so you can
move around it to view it from different angles.

Testgun will cause the model to follow the player around and supress the real
view weapon model.  The default frame 0 of most guns is completely off screen,
so you will probably have to cycle a couple frames to see it.

"nextframe", "prevframe", "nextskin", and "prevskin" commands will change the
frame or skin of the testmodel.  These are bound to F5, F6, F7, and F8 in
q3default.cfg.

If a gun is being tested, the "gun_x", "gun_y", and "gun_z" variables will let
you adjust the positioning.

Note that none of the model testing features update while the game is paused, so
it may be convenient to test with deathmatch set to 1 so that bringing down the
console doesn't pause the game.

=============================================================================
*/

/*
=================
CG_TestModel_f

Creates an entity in front of the current position, which
can then be moved around
=================
*/
void CG_TestModel_f( void ) {
	vec3_t angles;

	memset( &cg.testModelEntity, 0, sizeof( cg.testModelEntity ) );
	if ( trap_Argc() < 2 ) {
		return;
	}

	strcpy( cg.testModelName, "xmodel/" );
	strncpy( cg.testModelName + 7, CG_Argv( 1 ), MAX_QPATH - 8 );
	cg.testModelName[MAX_QPATH - 1] = 0;

	if ( trap_Argc() == 3 ) {
		cg.testModelEntity.backlerp = atof( CG_Argv( 2 ) );
		cg.testModelEntity.frame = 1;
		cg.testModelEntity.oldframe = 0;
	}

	VectorMA( cg.refdef.vieworg, 100, cg.refdef.viewaxis[0], cg.testModelEntity.origin );

	angles[PITCH] = 0;
	angles[YAW] = 180 + cg.refdefViewAngles[1];
	angles[ROLL] = 0;

	AnglesToAxis( angles, cg.testModelEntity.axis );
	cg.testGun = qfalse;

	trap_R_SetIgnorePrecacheErrors( qtrue );
	trap_R_RegisterModel( cg.testModelName, 1 );
	trap_R_SetIgnorePrecacheErrors( qfalse );

	cg.testModelEntity.shaderRGBA[0] = 255;
	cg.testModelEntity.shaderRGBA[1] = 255;
	cg.testModelEntity.shaderRGBA[2] = 255;
	cg.testModelEntity.shaderRGBA[3] = 255;
}

/*
=================
CG_TestGun_f

Replaces the current view weapon with the given model
=================
*/
void CG_TestGun_f( void ) {
	CG_TestModel_f();
	cg.testGun = qtrue;
	cg.testModelEntity.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON;
}

/*
=================
CG_TestModelNextFrame_f
=================
*/
void CG_TestModelNextFrame_f( void ) {
	cg.testModelEntity.frame++;
	CG_Printf( "frame %i\n", cg.testModelEntity.frame );
}

/*
=================
CG_TestModelPrevFrame_f
=================
*/
void CG_TestModelPrevFrame_f( void ) {
	cg.testModelEntity.frame--;
	if ( cg.testModelEntity.frame < 0 ) {
		cg.testModelEntity.frame = 0;
	}
	CG_Printf( "frame %i\n", cg.testModelEntity.frame );
}

/*
=================
CG_AddTestModel

The test model is a DObj of its own, built again every frame
=================
*/
static void CG_AddTestModel( void ) {
	static int  testModelDObj[22];      // DObj storage
	DObjModel   model;
	int         partBits[4];
	int         i;

	if ( !cg.testModelName[0] ) {
		return;
	}

	// if testing a gun, set the origin relative to the view origin
	if ( cg.testGun ) {
		VectorCopy( cg.refdef.vieworg, cg.testModelEntity.origin );
		VectorCopy( cg.refdef.viewaxis[0], cg.testModelEntity.axis[0] );
		VectorCopy( cg.refdef.viewaxis[1], cg.testModelEntity.axis[1] );
		VectorCopy( cg.refdef.viewaxis[2], cg.testModelEntity.axis[2] );

		// allow the position to be adjusted
		for ( i = 0 ; i < 3 ; i++ ) {
			cg.testModelEntity.origin[i] += cg.refdef.viewaxis[0][i] * cg_gunX.value;
			cg.testModelEntity.origin[i] += cg.refdef.viewaxis[1][i] * cg_gunY.value;
			cg.testModelEntity.origin[i] += cg.refdef.viewaxis[2][i] * cg_gunZ.value;
		}
	}

	model.tagName = NULL;
	model.negativeModelIndex = trap_R_RegisterModel( cg.testModelName, 1 );
	model.model = trap_R_GetXModelByHandle( model.negativeModelIndex );
	trap_DObjCreateBuf( &model, 1, NULL, testModelDObj );

	cg.testModelEntity.reType = RT_DOBJ;
	cg.testModelEntity.dobj = (DObj *)testModelDObj;

	trap_DObjGetAllocSkelSize( (DObj *)testModelDObj );

	memset( partBits, 255, sizeof( partBits ) );
	if ( !trap_DObjCreateSkelForBones( cg.testModelEntity.dobj, partBits ) ) {
		trap_DObjCalcAnim( cg.testModelEntity.dobj, partBits );
		trap_DObjCalcSkel( cg.testModelEntity.dobj, partBits );
	}

	trap_R_AddRefEntityToScene( &cg.testModelEntity );
}

/*
=================
CG_CalcVrect

Sets the coordinates of the rendered window
=================
*/
static void CG_CalcVrect( void ) {
	int size;
	int xsize, ysize;

	size = cg_viewsize.integer;
	if ( size < 30 ) {
		trap_Cvar_SetVar( &cg_viewsize, "30" );
		xsize = 30;
		ysize = 30;
	} else if ( size > 100 ) {
		trap_Cvar_SetVar( &cg_viewsize, "100" );
		xsize = 100;
		ysize = 100;
	} else {
		xsize = size;
		ysize = size;
	}

	if ( cg_letterbox.integer ) {
		xsize = (int)( xsize * 0.85f );
	}

	cg.refdef.width = cgs.glconfig.vidWidth * ysize / 100;
	cg.refdef.width &= ~1;

	cg.refdef.height = cgs.glconfig.vidHeight * xsize / 100;
	cg.refdef.height &= ~1;

	cg.refdef.x = ( cgs.glconfig.vidWidth - cg.refdef.width ) / 2;
	cg.refdef.y = ( cgs.glconfig.vidHeight - cg.refdef.height ) / 2;
}

/*
===============
CG_OffsetThirdPersonView
===============
*/
static void CG_OffsetThirdPersonView( void ) {
	vec3_t          forward, right, up;
	vec3_t          view;
	vec3_t          focusAngles;
	trace_t         trace;
	static vec3_t   mins = { -4, -4, -4 };
	static vec3_t   maxs = { 4, 4, 4 };
	vec3_t          focusPoint;
	float           focusDist;
	float           forwardScale, sideScale;

	cg.refdef.vieworg[2] += cg.predictedPlayerState.viewHeightCurrent;

	VectorCopy( cg.refdefViewAngles, focusAngles );

	// if dead, look at killer
	if ( cg.predictedPlayerState.pm_type >= PM_DEAD ) {
		focusAngles[YAW] = cg.predictedPlayerState.stats[STAT_DEAD_YAW];
		cg.refdefViewAngles[YAW] = cg.predictedPlayerState.stats[STAT_DEAD_YAW];
	}

	if ( focusAngles[PITCH] > 45 ) {
		focusAngles[PITCH] = 45;        // don't go too far overhead
	}
	AngleVectors( focusAngles, forward, NULL, NULL );

	VectorMA( cg.refdef.vieworg, FOCUS_DISTANCE, forward, focusPoint );

	VectorCopy( cg.refdef.vieworg, view );

	view[2] += 8;

	cg.refdefViewAngles[PITCH] *= 0.5;

	AngleVectors( cg.refdefViewAngles, forward, right, up );

	SinCos( cg_thirdPersonAngle.value / 180 * M_PI, &sideScale, &forwardScale );
	VectorMA( view, -cg_thirdPersonRange.value * forwardScale, forward, view );
	VectorMA( view, -cg_thirdPersonRange.value * sideScale, right, view );

	// trace a ray from the origin to the viewpoint to make sure the view isn't
	// in a solid block.  Use an 8 by 8 block to prevent the view from near clipping anything
	CG_Trace( &trace, cg.refdef.vieworg, mins, maxs, view, cg.predictedPlayerState.clientNum, MASK_SOLID );

	if ( trace.fraction != 1.0 ) {
		VectorCopy( trace.endpos, view );
		view[2] += ( 1.0f - trace.fraction ) * 32;
		// try another trace to this position, because a tunnel may have the ceiling
		// close enogh that this is poking out
		CG_Trace( &trace, cg.refdef.vieworg, mins, maxs, view, cg.predictedPlayerState.clientNum, MASK_SOLID );
		VectorCopy( trace.endpos, view );
	}

	VectorCopy( view, cg.refdef.vieworg );

	// select pitch to look at focus point from vieword
	VectorSubtract( focusPoint, cg.refdef.vieworg, focusPoint );
	focusDist = sqrt( focusPoint[0] * focusPoint[0] + focusPoint[1] * focusPoint[1] );
	if ( focusDist < 1 ) {
		focusDist = 1;  // should never happen
	}
	cg.refdefViewAngles[PITCH] = -180 / M_PI * (float)atan2( focusPoint[2], focusDist );
	cg.refdefViewAngles[YAW] -= cg_thirdPersonAngle.value;
}

/*
===============
CG_StepOffset

Smooth out stair climbing
===============
*/
static void CG_StepOffset( void ) {
	int timeDelta;

	timeDelta = cg.time - cg.stepTime;
	if ( timeDelta < 0 ) {
		cg.stepTime = cg.time;
	}
	if ( timeDelta < STEP_TIME ) {
		cg.refdef.vieworg[2] -= cg.stepChange * ( STEP_TIME - timeDelta ) * 0.01f;
	}
}

/*
===============
CG_KickAngles

Integrates the weapon view kick in 5 ms steps.  cg.kick_angles is the
velocity and cg.kick_origin the angle it drives.
===============
*/
static void CG_KickAngles( void ) {
	int     msec;
	int     i;
	float   step;
	float   dir;
	float   accel;
	float   delta;
	double  sum;
	float   v;

	for ( msec = cg.frametime ; msec > 0 ; msec -= 5 ) {
		step = ( msec > 5 ? 5 : msec ) * 0.001f;

		for ( i = 0 ; i < 3 ; i++ ) {
			if ( cg.kick_angles[i] == 0.0f && cg.kick_origin[i] == 0.0f ) {
				continue;
			}

			if ( cg.kick_origin[i] != 0.0f ) {
				if ( cg.kick_origin[i] > 0.0f ) {
					dir = -1.0f;
				} else {
					dir = 1.0f;
				}

				if ( cg.predictedPlayerState.weapon ) {
					if ( cg.predictedPlayerState.fWeaponPosFrac > 0.5f ) {
						accel = dir * cg.weaponInfo->adsViewKickCenterSpeed;
					} else {
						accel = dir * cg.weaponInfo->hipViewKickCenterSpeed;
					}
				} else {
					accel = dir * 2400.0f;
				}

				cg.kick_angles[i] += accel * step;
			}

			delta = step * cg.kick_angles[i];
			if ( delta * cg.kick_origin[i] < 0.0f ) {
				delta *= 0.06f;
			}

			sum = delta + cg.kick_origin[i];
			if ( (float)( sum ) * cg.kick_origin[i] >= 0.0f ) {
				v = sum;
				cg.kick_origin[i] = sum;
				if ( v == 0.0f ) {
					cg.kick_angles[i] = 0.0f;
				} else if ( fabs( v ) > 10.0 ) {
					if ( v > 0.0f ) {
						v = 10.0f;
					} else {
						v = -10.0f;
					}
					cg.kick_origin[i] = v;
					cg.kick_angles[i] = 0.0f;
				}
			} else {
				cg.kick_origin[i] = 0.0f;
				cg.kick_angles[i] = 0.0f;
			}
		}
	}
}

/*
===============
CG_CalcVerticalBob

The vertical view bob
===============
*/
float CG_CalcVerticalBob( float bobCycle, float speed, float bobMax ) {
	float amount;

	if ( cg.predictedPlayerState.viewHeightTarget == cg.predictedPlayerState.proneViewHeight ) {
		amount = cg_bobAmplitudeProne.value * speed;
	} else if ( cg.predictedPlayerState.viewHeightTarget == cg.predictedPlayerState.crouchViewHeight ) {
		amount = cg_bobAmplitudeDucked.value * speed;
	} else {
		amount = cg_bobAmplitudeStanding.value * speed;
	}

	if ( amount > bobMax ) {
		amount = bobMax;
	}

	return ( (float)( sin( bobCycle * 4.0f + M_PI * 0.5f ) ) * 0.2f + (float)sin( bobCycle * 2 ) )
					* amount * 0.75f;
}

/*
===============
CG_CalcHorizontalBob

The horizontal view bob
===============
*/
float CG_CalcHorizontalBob( float bobCycle, float speed, float bobMax ) {
	float amount;

	if ( cg.predictedPlayerState.viewHeightTarget == cg.predictedPlayerState.proneViewHeight ) {
		amount = cg_bobAmplitudeProne.value * speed;
	} else if ( cg.predictedPlayerState.viewHeightTarget == cg.predictedPlayerState.crouchViewHeight ) {
		amount = cg_bobAmplitudeDucked.value * speed;
	} else {
		amount = cg_bobAmplitudeStanding.value * speed;
	}

	if ( amount > bobMax ) {
		amount = bobMax;
	}

	return amount * (float)sin( bobCycle );
}

/*
===============
CG_OffsetFirstPersonView
===============
*/
static void CG_OffsetFirstPersonView( void ) {
	float           *origin;
	float           *angles;
	weaponFileInfo_t    *weapon;
	float           bob;
	float           ratio;
	float           delta;
	float           scale;
	float           f;
	float           fall;
	float           height;
	vec3_t          right;

	origin = cg.refdef.vieworg;
	angles = cg.refdefViewAngles;

	// if dead, fix the angle and don't add any kick
	if ( cg.nextSnap->ps.pm_type >= PM_DEAD ) {
		angles[ROLL] = 40;
		angles[PITCH] = -15;
		angles[YAW] = cg.nextSnap->ps.stats[STAT_DEAD_YAW];
		origin[2] += cg.predictedPlayerState.viewHeightCurrent;
		return;
	}

	// add angles based on weapon kick
	CG_KickAngles();
	weapon = cg.weaponInfo;
	VectorAdd( angles, cg.kick_origin, angles );

	// add angles based on damage kick, less of it down the sights
	if ( cg.damageTime ) {
		f = cg.predictedPlayerState.fWeaponPosFrac * 0.5f;
		scale = 1.0f - f;
		if ( cg.predictedPlayerState.fWeaponPosFrac != 0 && weapon->adsOverlayReticle ) {
			scale = ( f + 1.0f ) * scale;
		}

		ratio = cg.time - cg.damageTime;
		if ( ratio < DAMAGE_DEFLECT_TIME ) {
			ratio /= DAMAGE_DEFLECT_TIME;
			ratio = GetLeanFraction( ratio );
			ratio *= scale;
			angles[PITCH] += cg.v_dmg_pitch * ratio;
			angles[ROLL] += cg.v_dmg_roll * ratio;
		} else {
			ratio = 1.0f - ( ratio - DAMAGE_DEFLECT_TIME ) / DAMAGE_RETURN_TIME;
			if ( ratio > 0 ) {
				ratio = 1.0f - GetLeanFraction( 1.0f - ratio );
				ratio *= scale;
				angles[PITCH] += cg.v_dmg_pitch * ratio;
				angles[ROLL] += cg.v_dmg_roll * ratio;
			}
		}
	}

	// add view height
	origin[2] += cg.predictedPlayerState.viewHeightCurrent;

	// a mounted weapon owns the eye entirely
	if ( cg.predictedPlayerState.eFlags & EF_TURRET_ACTIVE ) {
		return;
	}

	// the sights sway with the bob
	if ( cg.predictedPlayerState.fWeaponPosFrac != 0 && weapon->adsViewBobMult != 0 ) {
		delta = CG_CalcVerticalBob( cg.fBobCycle, cg.xyspeed, 45 );
		delta = ( cg.predictedPlayerState.fWeaponPosFrac * weapon->adsViewBobMult ) * delta;
		angles[PITCH] -= delta;
		bob = CG_CalcHorizontalBob( cg.fBobCycle, cg.xyspeed, 45 );
		bob = ( cg.predictedPlayerState.fWeaponPosFrac * weapon->adsViewBobMult ) * bob;
		angles[YAW] -= bob;
	}

	// add bob height
	ratio = CG_CalcVerticalBob( cg.fBobCycle, cg.xyspeed, cg_bobMax.value );
	origin[2] += ratio;

	// and the sideways half of it, along the view right
	bob = CG_CalcHorizontalBob( cg.fBobCycle, cg.xyspeed, cg_bobMax.value );
	AngleVectors( angles, NULL, right, NULL );
	VectorMA( origin, bob, right, origin );

	// add fall height
	delta = cg.time - cg.landTime;
	if ( delta < 0 ) {
		cg.landTime = cg.time - ( LAND_DEFLECT_TIME + LAND_RETURN_TIME );
	}
	if ( delta < LAND_DEFLECT_TIME ) {
		fall = delta / LAND_DEFLECT_TIME;
		origin[2] += cg.landChange * fall;
	} else if ( delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME ) {
		delta -= LAND_DEFLECT_TIME;
		fall = 1.0f - ( delta / LAND_RETURN_TIME );
		origin[2] += cg.landChange * fall;
	}

	// add step offset
	CG_StepOffset();

	// lean the eye out sideways
	AddLeanToPosition( origin, angles[YAW], cg.predictedPlayerState.leanf, 16.0f, 20.0f );

	// never let the eye sink into the floor
	height = cg.predictedPlayerState.origin[2] + 8.0f;
	if ( origin[2] < height ) {
		origin[2] = height;
	}
}

/*
====================
CG_GetViewFov

The unzoomed fov, lerped towards the weapon's ADS fov by ps.fWeaponPosFrac.
====================
*/
static float CG_GetViewFov( void ) {
	float fov;
	float frac;
	float posFrac;

	fov = cg_fov.value;
	if ( fov < 1.0f ) {
		fov = 1.0f;
	} else if ( fov > 160.0f ) {
		fov = 160.0f;
	}

	if ( BG_IsAimDownSightWeapon( cg.predictedPlayerState.weapon ) ) {
		posFrac = cg.predictedPlayerState.fWeaponPosFrac;
		if ( posFrac == 1.0f ) {
			fov = cg.weaponInfo->adsZoomFov;
		} else if ( posFrac != 0.0f ) {
			if ( cg.playerEntity.bPositionToADS ) {
				frac = posFrac - ( 1.0f - cg.weaponInfo->adsZoomInFrac );
				if ( frac > 0.0f ) {
					frac /= cg.weaponInfo->adsZoomInFrac;
				}
			} else {
				frac = posFrac - ( 1.0f - cg.weaponInfo->adsZoomOutFrac );
				if ( frac > 0.0f ) {
					frac /= cg.weaponInfo->adsZoomOutFrac;
				}
			}
			if ( frac > 0.0f ) {
				fov -= ( fov - cg.weaponInfo->adsZoomFov ) * frac;
			}
		}
	}

	if ( cg.predictedPlayerState.eFlags & EF_TURRET_ACTIVE ) {
		return 55.0f;
	}
	return fov;
}

#define WAVE_AMPLITUDE  1
#define WAVE_FREQUENCY  0.4f

/*
====================
CG_CalcFov

Fixed fov at intermissions, otherwise account for fov variable and zooms.
Returns qtrue if the view is underwater.
====================
*/
static int CG_CalcFov( void ) {
	static float lastfov = 90;  // for transitions back from zoomed in modes
	float   fov_x, fov_y;
	float   phase;
	float   v;
	int     inwater;

	inwater = qfalse;

	// no zooming while dead
	if ( cg.predictedPlayerState.pm_type >= PM_DEAD ) {
		cg.zoomTime = 0;
		cg.zoomval = 0;
	}

	fov_x = CG_GetViewFov();

	fov_y = (float)( atan2( cg.refdef.height, cg.refdef.width / tan( fov_x * ( M_PI / 360.0f ) ) ) )
			* ( 360.0f / M_PI );

	// warp if underwater
	if ( CG_PointContents( cg.refdef.vieworg, -1, CONTENTS_WATER ) ) {
		phase = cg.time / 1000.0f * WAVE_FREQUENCY * M_PI * 2;
		v = WAVE_AMPLITUDE * sin( phase );
		fov_x += v;
		fov_y -= v;
		inwater = qtrue;
		cg.refdef.rdflags |= RDF_UNDERWATER;
	} else {
		cg.refdef.rdflags &= ~RDF_UNDERWATER;
	}

	if ( CG_PointContents( cg.refdef.vieworg, -1, CONTENTS_WATER ) ) {
		cg.refdef.rdflags |= RDF_UNDERWATER;
	} else {
		cg.refdef.rdflags &= ~RDF_UNDERWATER;
	}

	// set it
	cg.refdef.fov_x = fov_x;
	cg.refdef.fov_y = fov_y;

	cg.zoomSensitivity = fov_x / cg_fov.value;

	return inwater;
}

/*
===============
CG_CalcCubemapViewValues

Sets up one of the six axis-aligned cubemap faces.  cg.cubemapShot is the face
number and cg.cubemapSize the edge length.
===============
*/
static void CG_CalcCubemapViewValues( void ) {
	playerState_t *ps;

	ps = &cg.predictedPlayerState;
	cg.refdef.x = 0;
	cg.refdef.y = 0;
	cg.refdef.width = cg.cubemapSize + 2;
	cg.refdef.height = cg.cubemapSize + 2;

	cg.refdef.fov_x = atan2( cg.cubemapSize + 2, cg.cubemapSize )
							   * ( 360.0 / 3.14159265358979323846 );
	cg.refdef.fov_y = cg.refdef.fov_x;

	VectorCopy( ps->origin, cg.refdef.vieworg );
	cg.refdef.vieworg[2] += ps->viewHeightCurrent;

	switch ( cg.cubemapShot ) {
	case 1:
		cg.refdef.viewaxis[0][0] = 0;   cg.refdef.viewaxis[0][1] = 0;   cg.refdef.viewaxis[0][2] = 1;
		cg.refdef.viewaxis[1][0] = 0;   cg.refdef.viewaxis[1][1] = 1;   cg.refdef.viewaxis[1][2] = 0;
		cg.refdef.viewaxis[2][0] = -1;  cg.refdef.viewaxis[2][1] = 0;   cg.refdef.viewaxis[2][2] = 0;
		break;
	case 2:
		cg.refdef.viewaxis[0][0] = 0;   cg.refdef.viewaxis[0][1] = 0;   cg.refdef.viewaxis[0][2] = -1;
		cg.refdef.viewaxis[1][0] = 0;   cg.refdef.viewaxis[1][1] = 1;   cg.refdef.viewaxis[1][2] = 0;
		cg.refdef.viewaxis[2][0] = 1;   cg.refdef.viewaxis[2][1] = 0;   cg.refdef.viewaxis[2][2] = 0;
		break;
	case 3:
		cg.refdef.viewaxis[0][0] = -1;  cg.refdef.viewaxis[0][1] = 0;   cg.refdef.viewaxis[0][2] = 0;
		cg.refdef.viewaxis[1][0] = 0;   cg.refdef.viewaxis[1][1] = -1;  cg.refdef.viewaxis[1][2] = 0;
		cg.refdef.viewaxis[2][0] = 0;   cg.refdef.viewaxis[2][1] = 0;   cg.refdef.viewaxis[2][2] = 1;
		break;
	case 4:
		cg.refdef.viewaxis[0][0] = 1;   cg.refdef.viewaxis[0][1] = 0;   cg.refdef.viewaxis[0][2] = 0;
		cg.refdef.viewaxis[1][0] = 0;   cg.refdef.viewaxis[1][1] = 1;   cg.refdef.viewaxis[1][2] = 0;
		cg.refdef.viewaxis[2][0] = 0;   cg.refdef.viewaxis[2][1] = 0;   cg.refdef.viewaxis[2][2] = 1;
		break;
	case 5:
		cg.refdef.viewaxis[0][0] = 0;   cg.refdef.viewaxis[0][1] = -1;  cg.refdef.viewaxis[0][2] = 0;
		cg.refdef.viewaxis[1][0] = 1;   cg.refdef.viewaxis[1][1] = 0;   cg.refdef.viewaxis[1][2] = 0;
		cg.refdef.viewaxis[2][0] = 0;   cg.refdef.viewaxis[2][1] = 0;   cg.refdef.viewaxis[2][2] = 1;
		break;
	case 6:
		cg.refdef.viewaxis[0][0] = 0;   cg.refdef.viewaxis[0][1] = 1;   cg.refdef.viewaxis[0][2] = 0;
		cg.refdef.viewaxis[1][0] = -1;  cg.refdef.viewaxis[1][1] = 0;   cg.refdef.viewaxis[1][2] = 0;
		cg.refdef.viewaxis[2][0] = 0;   cg.refdef.viewaxis[2][1] = 0;   cg.refdef.viewaxis[2][2] = 1;
		break;
	default:
		break;
	}
}

/*
===============
CG_CalcVehicleViewValues

A rider's view turns with the vehicle: the change of tag_player's axis since
the last frame is applied to the view angles and handed back to the client.
===============
*/
static void CG_CalcVehicleViewValues( void ) {
	centity_t   *cent;
	DObj        *obj;
	float       tagMatrix[16];
	vec3_t      axis[3];
	vec3_t      delta[3];
	vec3_t      viewAxis[3];
	vec3_t      angles;

	cent = &cg_entities[ cg.predictedPlayerState.viewlocked_entNum ];
	obj = trap_GetDObj( cent->currentState.number );
	if ( !obj ) {
		return;
	}

	CG_CalcEntityLerpPositions( cent );
	if ( !CG_DObjGetWorldTagMatrix( obj, "tag_player", cent, tagMatrix ) ) {
		return;
	}

	axis[0][0] = tagMatrix[0];
	axis[0][1] = tagMatrix[1];
	axis[0][2] = tagMatrix[2];
	axis[1][0] = tagMatrix[4];
	axis[1][1] = tagMatrix[5];
	axis[1][2] = tagMatrix[6];
	axis[2][0] = tagMatrix[8];
	axis[2][1] = tagMatrix[9];
	axis[2][2] = tagMatrix[10];

	if ( !( cg.predictedPlayerState.eFlags & EF_VEHICLE_VIEW ) || cg.predictedPlayerState.viewlocked_entNum == ENTITYNUM_NONE ) {
		MatrixTranspose( axis[0], cg.vehicleInvAxis[0] );
		return;
	}

	if ( cg.vehicleViewReset ) {
		MatrixTranspose( axis[0], cg.vehicleInvAxis[0] );
		cg.vehicleViewReset = qfalse;
	}

	MatrixMultiply( cg.vehicleInvAxis, axis, delta );
	MatrixTranspose( axis[0], cg.vehicleInvAxis[0] );

	AnglesToAxis( cg.predictedPlayerState.viewangles, viewAxis );
	MatrixMultiply( viewAxis, delta, axis );
	AxisToAngles( axis, angles );

	cg.predictedPlayerState.viewangles[PITCH] = angles[PITCH];
	if ( cg.predictedPlayerState.eFlags & EF_VEHICLE_YAW ) {
		cg.predictedPlayerState.viewangles[YAW] = angles[YAW];
	}

	angles[0] = SHORT2ANGLE( cg.predictedPlayerState.delta_angles[0] );
	angles[1] = SHORT2ANGLE( cg.predictedPlayerState.delta_angles[1] );
	angles[2] = SHORT2ANGLE( cg.predictedPlayerState.delta_angles[2] );
	VectorSubtract( cg.predictedPlayerState.viewangles, angles, angles );
	trap_SetViewAngles( angles );

	MatrixMultiply( viewAxis, cg.vehicleInvAxis, axis );
	AxisToAngles( axis, angles );
	cg.predictedPlayerState.viewangles[ROLL] = -angles[ROLL];
}

/*
===============
CG_CalcTurretViewValues
===============
*/
static void CG_CalcTurretViewValues( void ) {
	centity_t   *cent;
	float       matrix[16];     // CG_DObjGetWorldTagMatrix writes a full 4x4
	float       angles[2];
	DObj        *obj;

	if ( !( cg.predictedPlayerState.eFlags & EF_TURRET_ACTIVE ) ) {
		return;
	}
	if ( cg.predictedPlayerState.viewlocked_entNum == ENTITYNUM_NONE ) {
		return;
	}
	if ( !cg.predictedPlayerState.viewlocked ) {
		return;
	}

	BG_EvaluateTrajectory( &cg_entities[ cg.predictedPlayerState.viewlocked_entNum ].currentState.apos,
						   cg.time, cg.refdefViewAngles );

	cent = &cg_entities[ cg.predictedPlayerState.viewlocked_entNum ];

	obj = trap_GetDObj( cent->currentState.number );
	if ( !obj ) {
		return;
	}

	CG_CalcEntityLerpPositions( cent );

	if ( !CG_DObjGetWorldTagMatrix( obj, "tag_player", cent, matrix ) ) {
		Com_Error( ERR_DROP, "\x15" "Turret has no bone: tag_player\n" );
	}

	angles[PITCH] = LerpAngle( cent->currentState.angles2[0], cent->nextState.angles2[0],
							   cg.frameInterpolation );
	angles[YAW] = LerpAngle( cent->currentState.angles2[1], cent->nextState.angles2[1],
							 cg.frameInterpolation );

	cg.refdefViewAngles[PITCH] += angles[PITCH];
	cg.refdefViewAngles[YAW] += angles[YAW];

	if ( cg.predictedPlayerState.viewlocked == 2 ) {
		cg.refdefViewAngles[PITCH] += crandom();
		cg.refdefViewAngles[YAW] += crandom();
	}

	// the eye origin is row 3 of the 4x4
	cg.refdef.vieworg[0] = matrix[12];
	cg.refdef.vieworg[1] = matrix[13];
	cg.refdef.vieworg[2] = matrix[14] - cg.predictedPlayerState.viewHeightCurrent;
}

/*
===============
CG_CalcLinkedViewValues

A player linked to a moving entity turns with it, the same way as on a vehicle;
linkInvAxis is the transposed link axis of the last frame
===============
*/
static void CG_CalcLinkedViewValues( void ) {
	static vec3_t   linkInvAxis[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	static qboolean resetLinkInvAxis = qtrue;
	vec3_t          axis[3];
	vec3_t          delta[3];
	vec3_t          viewAxis[3];
	vec3_t          angles;

	AnglesToAxis( cg.predictedPlayerState.linkAngles, axis );

	if ( cg.predictedPlayerState.pm_type != PM_NORMAL_LINKED
		 || ( cg.predictedPlayerState.eFlags & ( EF_TURRET_ACTIVE | EF_VEHICLE_VIEW ) ) ) {
		MatrixTranspose( axis[0], linkInvAxis[0] );
		return;
	}

	if ( resetLinkInvAxis ) {
		MatrixTranspose( axis[0], linkInvAxis[0] );
		resetLinkInvAxis = qfalse;
	}

	if ( cg.predictedPlayerState.pm_type == PM_NORMAL_LINKED ) {
		MatrixMultiply( linkInvAxis, axis, delta );
		MatrixTranspose( axis[0], linkInvAxis[0] );

		AnglesToAxis( cg.predictedPlayerState.viewangles, viewAxis );
		MatrixMultiply( viewAxis, delta, axis );
		AxisToAngles( axis, angles );

		cg.predictedPlayerState.viewangles[PITCH] = angles[PITCH];
		cg.predictedPlayerState.viewangles[YAW] = angles[YAW];

		angles[0] = SHORT2ANGLE( cg.predictedPlayerState.delta_angles[0] );
		angles[1] = SHORT2ANGLE( cg.predictedPlayerState.delta_angles[1] );
		angles[2] = SHORT2ANGLE( cg.predictedPlayerState.delta_angles[2] );
		VectorSubtract( cg.predictedPlayerState.viewangles, angles, angles );
		trap_SetViewAngles( angles );

		MatrixMultiply( viewAxis, linkInvAxis, axis );
		AxisToAngles( axis, angles );
		cg.predictedPlayerState.viewangles[ROLL] = -angles[ROLL];
	}
}

#pragma optimize( "p", on )

/*
===============
CG_CalcViewValues

Sets cg.refdef view values
===============
*/
static int CG_CalcViewValues( void ) {
	static vec3_t   cameraOrigin;
	playerState_t   *ps;

	memset( &cg.refdef, 0, sizeof( cg.refdef ) );

	if ( cg.cubemapShot ) {
		CG_CalcCubemapViewValues();
		return 0;
	}

	// calculate size of 3D view
	CG_CalcVrect();

	if ( cg.cameraMode ) {
		vec3_t  origin, angles;
		float   fov;
		float   x;

		fov = 90;
		if ( trap_getCameraInfo( 0, cg.time, origin, angles, &fov ) ) {
			VectorCopy( origin, cg.refdef.vieworg );
			angles[ROLL] = 0;
			angles[PITCH] = -angles[PITCH];
			VectorCopy( angles, cg.refdefViewAngles );
			AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );

			x = cg.refdef.width / (float)tan( fov / 360 * M_PI );
			cg.refdef.fov_y = atan2( cg.refdef.height, x );
			cg.refdef.fov_x = fov;
			VectorCopy( origin, cameraOrigin );
			cg.refdef.fov_y = cg.refdef.fov_y * 360 / M_PI;

			trap_SendClientCommand( va( "setCameraOrigin %f %f %f", origin[0], origin[1], origin[2] ) );
			return 0;
		}

		// the camera path ended: back to the player
		cg.cameraMode = qfalse;
		trap_Cvar_SetVar( &cg_letterbox, "0" );
		trap_SendClientCommand( "stopCamera" );
		trap_stopCamera( 0 );
		CG_Fade( 0, 0, 0, 255, 0, 0 );
		CG_Fade( 0, 0, 0, 0, cg.time + 200, 1500 );
	}

	ps = &cg.predictedPlayerState;

	// mask: the interpolated bobCycle can wrap past 255
	cg.fBobCycle = ( ( ps->bobCycle & 255 ) / 255.0f * ( 2 * M_PI ) ) + ( 2 * M_PI );

	if ( ps->pm_flags & PMF_LADDER ) {
		if ( cg.time - ps->jumpTime < 500 ) {
			cg.xyspeed = 0;
		} else {
			cg.xyspeed = ps->velocity[2];
		}
	} else {
		cg.xyspeed = sqrt( ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1] );
	}

	CG_CalcVehicleViewValues();
	CG_CalcLinkedViewValues();

	VectorCopy( ps->origin, cg.refdef.vieworg );
	VectorCopy( ps->viewangles, cg.refdefViewAngles );

	// add error decay
	if ( ps->pm_type != PM_NORMAL_LINKED && ps->pm_type != PM_DEAD_LINKED && cg_errordecay.value > 0 ) {
		int     t;
		float   f;

		t = cg.time - cg.predictedErrorTime;
		f = ( cg_errordecay.value - t ) / cg_errordecay.value;
		if ( f > 0 && f < 1 ) {
			VectorMA( cg.refdef.vieworg, f, cg.predictedError, cg.refdef.vieworg );
		} else {
			cg.predictedErrorTime = 0;
		}
	}

	CG_CalcTurretViewValues();

	if ( cg.renderingThirdPerson ) {
		// back away from character
		CG_OffsetThirdPersonView();
	} else {
		// offset for local bobbing and kicks
		CG_OffsetFirstPersonView();
	}

	// position eye relative to origin
	AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );

	// field of view
	return CG_CalcFov();
}

#pragma optimize( "p", off )

/*
===============
CG_DrawSkyBoxPortal

CS_SKYBOXORG is the skybox portal description:
"x y z fov fogstate [fog0 fog1 fog2 fognear fogfar]".
===============
*/
static void CG_DrawSkyBoxPortal( void ) {
	char        *cstr;
	char        *token;
	float       fov;
	refdef_t    backupRefdef;

	cstr = (char *)CG_ConfigString( CS_SKYBOXORG );
	if ( !cstr || !strlen( cstr ) ) {
		return;
	}

	backupRefdef = cg.refdef;

	if ( cg_skybox.integer ) {
		token = Com_ParseOnLine( &cstr );
		if ( !token || !token[0] ) {
			CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring\n" );
		}
		cg.refdef.vieworg[0] = atof( token );

		token = Com_ParseOnLine( &cstr );
		if ( !token || !token[0] ) {
			CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring\n" );
		}
		cg.refdef.vieworg[1] = atof( token );

		token = Com_ParseOnLine( &cstr );
		if ( !token || !token[0] ) {
			CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring\n" );
		}
		cg.refdef.vieworg[2] = atof( token );

		token = Com_ParseOnLine( &cstr );
		if ( !token || !token[0] ) {
			CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring\n" );
		}
		atoi( token );          // the portal fov

		token = Com_ParseOnLine( &cstr );
		if ( !token || !token[0] ) {
			CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring.  No fog state\n" );
		} else if ( atoi( token ) ) {
			vec4_t fogColor;
			int fogStart, fogEnd;

			token = Com_ParseOnLine( &cstr );
			if ( !token || !token[0] ) {
				CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring.  No fog[0]\n" );
			}
			fogColor[0] = atof( token );

			token = Com_ParseOnLine( &cstr );
			if ( !token || !token[0] ) {
				CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring.  No fog[1]\n" );
			}
			fogColor[1] = atof( token );

			token = Com_ParseOnLine( &cstr );
			if ( !token || !token[0] ) {
				CG_Error( "CG_DrawSkyBoxPortal: error parsing skybox configstring.  No fog[2]\n" );
			}
			fogColor[2] = atof( token );

			token = Com_ParseOnLine( &cstr );
			if ( !token || !token[0] ) {
				fogStart = 0;
			} else {
				fogStart = atoi( token );
			}

			token = Com_ParseOnLine( &cstr );
			if ( !token || !token[0] ) {
				fogEnd = 0;
			} else {
				fogEnd = atoi( token );
			}

			trap_R_SetFog( FOG_PORTALVIEW, fogStart, fogEnd, fogColor[0], fogColor[1], fogColor[2], 1.1f );
			skyPortalFogSet = 1;
		} else if ( !skyPortalFogSet ) {
			trap_R_SetFog( FOG_PORTALVIEW, 0, 0, 0, 0, 0, 0 );
			skyPortalFogSet = 1;
		}

		fov = CG_GetViewFov();
		cg.refdef.fov_x = fov;
		cg.refdef.rdflags |= ( RDF_SKYBOXPORTAL | RDF_DRAWSKYBOX );
		cg.refdef.fov_y = (float)( atan2( cg.refdef.height,
												 cg.refdef.width / tan( fov * ( M_PI / 360.0f ) ) ) )
								   * ( 360.0f / M_PI );
	} else {
		cg.refdef.rdflags &= ~RDF_DRAWSKYBOX;
		cg.refdef.rdflags |= RDF_SKYBOXPORTAL;
	}

	cg.refdef.time = cg.time;
	trap_R_RenderScene( &cg.refdef );
	cg.refdef = backupRefdef;
}

/*
=================
CG_AddDXFFileStuff

While the renderer dumps a DXF, every script node is drawn as a scriptorigin
model so it shows up in the dump
=================
*/
static void CG_AddDXFFileStuff( void ) {
	static qboolean dxfModelCreated;
	static int      dxfModelDObj[22];       // DObj storage
	int             partBits[4];
	refEntity_t     ent;
	vec3_t          origin;
	vec3_t          angles;
	int             node;

	if ( com_dumpingdxf.integer ) {
		if ( !cgs.localServer ) {
			return;
		}

		if ( !dxfModelCreated ) {
			DObjModel model;

			memset( &model, 0, sizeof( model ) );
			model.negativeModelIndex = trap_R_RegisterModel( "xmodel/scriptorigin", 7 );
			model.model = trap_R_GetXModelByHandle( model.negativeModelIndex );
			model.tagName = NULL;
			if ( !model.model ) {
				Com_Printf( "Couldn't load model xmodel/scriptorigin for displaying the script nodes in the DXF\n" );
				return;
			}
			trap_DObjCreateBuf( &model, 1, NULL, dxfModelDObj );
			dxfModelCreated = qtrue;
		}

		memset( partBits, 255, sizeof( partBits ) );
		if ( !trap_DObjCreateSkelForBones( (DObj *)dxfModelDObj, partBits ) ) {
			trap_DObjCalcAnim( (DObj *)dxfModelDObj, partBits );
			trap_DObjCalcSkel( (DObj *)dxfModelDObj, partBits );
		}

		memset( &ent, 0, sizeof( ent ) );
		ent.dobj = (DObj *)dxfModelDObj;
		ent.reType = RT_DOBJ;

		node = trap_Path_NextNodeOfType( 0, (int)"Scripted" );
		while ( node != -1 ) {
			trap_Path_NodePosition( node, origin );
			if ( VectorLength( origin ) != 0 ) {
				VectorCopy( origin, ent.origin );
				VectorCopy( origin, ent.lightingOrigin );
				trap_Path_NodeAngles( node, angles );
				AnglesToAxis( angles, ent.axis );
				trap_R_AddRefEntityToScene( &ent );
			}
			node = trap_Path_NextNodeOfType( node + 1, (int)"Scripted" );
		}
	} else if ( dxfModelCreated ) {
		trap_DObjFree( (DObj *)dxfModelDObj );
		dxfModelCreated = qfalse;
	}
}

/*
=================
updateTestFX

Respawns the /fxTest effect every cg.testFxRespawnTime milliseconds.
=================
*/
static void updateTestFX( void ) {
	if ( cg.testFxRespawnTime < 1 ) {
		return;
	}
	if ( cg.time <= cg.testFxRespawnTime + cg.testFxTime ) {
		return;
	}

	trap_FX_PlaySimpleEffectID( trap_FX_RegisterEffect( cg.testFxName ), cg.testFxPos );
	cg.testFxTime = cg.time;
}

/*
=================
MatrixMove

The free-flying view: the user commands move the eye from where the frame put it
=================
*/
static void MatrixMove( void ) {
	static vec3_t   viewAngles;
	static vec3_t   offset;
	static int      lastTime;
	static int      moveTime;
	static int      lastFrameTime;
	usercmd_t       cmd;
	vec3_t          up = { 0, 0, 1 };
	vec3_t          right, forward;
	float           scale;
	int             time;

	trap_GetUserCmd( trap_GetCurrentCmdNumber(), &cmd );
	viewAngles[0] = SHORT2ANGLE( cmd.angles[0] );
	viewAngles[1] = SHORT2ANGLE( cmd.angles[1] );
	viewAngles[2] = SHORT2ANGLE( cmd.angles[2] );

	if ( lastFrameTime != cg.time ) {
		lastFrameTime = cg.time;
		VectorCopy( vec3_origin, offset );
		lastTime = trap_Milliseconds();
		moveTime = 0;
		return;
	}

	time = trap_Milliseconds();
	scale = ( time - lastTime ) * 0.05f;
	lastTime = time;

	VectorCopy( viewAngles, cg.refdefViewAngles );
	AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
	VectorCopy( cg.refdef.viewaxis[0], forward );
	CrossProduct( up, forward, right );
	CrossProduct( right, up, forward );

	if ( cmd.rightmove || cmd.forwardmove || ( cmd.wbuttons & ( WBUTTON_LEANLEFT | WBUTTON_LEANRIGHT ) ) ) {
		if ( !moveTime ) {
			moveTime = time;
		}
		if ( time - moveTime < 250 ) {
			scale *= 0.25f;
		}
		if ( cmd.rightmove ) {
			VectorMA( offset, -cmd.rightmove / 5.0f * scale, right, offset );
		}
		if ( cmd.forwardmove ) {
			VectorMA( offset, cmd.forwardmove / 5.0f * scale, forward, offset );
		}
		if ( cmd.wbuttons & WBUTTON_LEANRIGHT ) {
			VectorMA( offset, scale * 20, up, offset );
		}
		if ( cmd.wbuttons & WBUTTON_LEANLEFT ) {
			VectorMA( offset, scale * -20, up, offset );
		}
	} else {
		moveTime = 0;
	}

	VectorCopy( viewAngles, cg.refdefViewAngles );
	VectorAdd( cg.refdef.vieworg, offset, cg.refdef.vieworg );
	AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
}

/*
=================
CG_DrawActiveFrame

Generates and draws a game scene and status information at the given time.
=================
*/
void CG_DrawActiveFrame( int serverTime, int stereoView, int demoPlayback,
						 int cubemapShot, int cubemapSize, int animFrametime ) {
	float       sensitivityScale;

	if ( stereoView != 2 ) {
		cg.oldTime = cg.time;
	}

	cg.time = serverTime;
	cg.cubemapShot = cubemapShot;
	cg.cubemapSize = cubemapSize;

	// make sure the frame timing isn't done twice when in stereo
	if ( stereoView != 2 ) {
		cg.frametime = cg.time - cg.oldTime;
		if ( cg.frametime < 0 ) {
			cg.frametime = 0;
			cg.oldTime = cg.time;
		}
	}
	cg.animFrametime = animFrametime;

	// update cvars
	CG_UpdateCvars();

	// clear all the render lists
	trap_R_ClearScene();

	// set up cg.snap and possibly cg.nextSnap
	CG_ProcessSnapshots();

	if ( cg.snap != cg.nextSnap ) {
		trap_SV_SmoothFrame();
	}

	// if we have been told not to render, don't
	if ( cg_norender.integer ) {
		return;
	}

	// this counter will be bumped for every valid scene we generate
	cg.clientFrame++;

	// update cg.predictedPlayerState
	CG_PredictPlayerState();

	// pull the shellshock the server picked for us into cg.shellshock
	if ( !cg.snap->ps.shellshockIndex ) {
		cg.shellshock.parms = &cgs.shellshockParms[0];
		cg.shellshock.startTime = cg.testShock.time;
		cg.shellshock.duration = cg.testShock.duration;
	} else {
		cg.shellshock.parms = &cgs.shellshockParms[ cg.snap->ps.shellshockIndex ];
		cg.shellshock.startTime = cg.snap->ps.shellshockTime;
		cg.shellshock.duration = cg.snap->ps.shellshockDuration;
	}
	CG_UpdateShellShock( cg.shellshock.startTime, cg.shellshock.parms, cg.shellshock.duration );

	// decide on third person view
	cg.renderingThirdPerson = cg_thirdPerson.integer;

	// build cg.refdef
	CG_CalcViewValues();

	if ( !cg.cubemapShot ) {
		CG_ShakeCamera();
		AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
		if ( cl_paused.integer == 2 ) {
			MatrixMove();
		}
		CG_PerturbCamera();
	}

	// build the render lists
	CG_DrawSkyBoxPortal();

	trap_FX_AdjustTime( cg.time );
	trap_FX_AdjustCamera( &cg.refdef );

	updateTestFX();

	CG_AddPacketEntities();         // adter calcViewValues, so predicted player state is correct
	CG_AddMarks();                  // add wall marks
	CG_AddLocalEntities();
	CG_AddViewWeapon( &cg.predictedPlayerState );

	trap_FX_AddScheduledEffects();

	CG_AddTestModel();

	// finish up the rest of the refdef
	cg.refdef.time = cg.time;

	// let the client system know what our weapon and zoom settings are
	sensitivityScale = cg.zoomSensitivity;
	if ( cg.shellshock.sensitivity != 0.0f ) {
		sensitivityScale *= cg.shellshock.sensitivity;
	}
	trap_SetUserCmdValue( cg_weaponSelect.integer, 0, sensitivityScale );
	trap_SetUserCmdAimValues( cg.gunPitch, cg.gunYaw, cg.gunXOfs, cg.gunYOfs, cg.gunZOfs );

	CG_AddDXFFileStuff();

	// actually issue the rendering calls
	CG_DrawActive( stereoView );

	// update audio positions
	trap_MSS_SetListener( cg.snap->ps.clientNum, cg.refdef.vieworg, cg.refdef.viewaxis );
	trap_MSS_UpdateLoopingSounds();

	if ( cg_stats.integer ) {
		CG_Printf( "cg.clientFrame:%i\n", cg.clientFrame );
	}
}
