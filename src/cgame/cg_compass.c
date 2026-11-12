// cg_compass.c -- draws the friendly and tank blips on the compass
// each table is refreshed from the next snapshot, then each recent
// entry is drawn around the compass rose

#include <math.h>

#include "cg_local.h"

Q_EXTERN_INLINE void SinCos( float radians, float *sinOut, float *cosOut ) {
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

// improve float consistency
#pragma optimize( "p", on )

/*
=================
CG_DrawCompassFriendlies

Ownerdraw for the friendly actor blips
=================
*/
void CG_DrawCompassFriendlies( float *rect, qhandle_t shader, const float *color ) {
	centity_t *cent;
	compassactor_t *actor;
	vec4_t drawColor;
	vec3_t pos, dir;
	float centerX, centerY;
	float x, y, w, h, radius, dist, angle;
	float s, c;
	int i, num, index;

	//
	// refresh every friendly the snapshot can see
	//
	for ( i = 0; i < cg.nextSnap->numEntities; i++ ) {
		num = cg.nextSnap->entities[i];
		cent = &cg_entities[num];
		if ( cent->nextState.eType != ET_ACTOR ) {
			continue;
		}
		index = trap_GetActorFriendlyIndex( num );
		if ( index < 0 ) {
			continue;
		}

		cg.compassActors[index].iLastUpdate = cg.time;
		cg.compassActors[index].origin[0] = cent->lerpOrigin[0];
		cg.compassActors[index].origin[1] = cent->lerpOrigin[1];
		cg.compassActors[index].origin[2] = cent->lerpAngles[YAW];
	}

	//
	// and the one the server packed into the local player state: friend index
	// in the low 6 bits, then two 9-bit coordinates, then a yaw byte
	//
	if ( cg.nextSnap->ps.iCompassFriendInfo ) {
		num = cg.nextSnap->ps.iCompassFriendInfo & 0x3F;
		cg.compassActors[num].iLastUpdate = cg.time;

		dir[0] = 4 * ( ( cg.nextSnap->ps.iCompassFriendInfo >> 6 ) & 0x1FF ) - 1020;
		dir[1] = 4 * ( ( cg.nextSnap->ps.iCompassFriendInfo >> 15 ) & 0x1FF ) - 1020;

		if ( dir[0] == 1024.0f || dir[0] == -1020.0f || dir[1] == 1024.0f || dir[1] == -1020.0f ) {
			// saturated: the pair is a direction, not an offset
			VectorNormalize2D( dir );
			VectorCopy( dir, cg.compassActors[num].origin );
		} else {
			VectorCopy( cg.nextSnap->ps.origin, pos );
			pos[2] += cg.nextSnap->ps.viewHeightCurrent;
			AddLeanToPosition( pos, cg.nextSnap->ps.viewangles[YAW], cg.nextSnap->ps.leanf, 16.0f, 20.0f );
			cg.compassActors[num].origin[0] = pos[0] + dir[0];
			cg.compassActors[num].origin[1] = pos[1] + dir[1];
		}

		cg.compassActors[num].origin[2] = (char)( cg.nextSnap->ps.iCompassFriendInfo >> 24 ) * ( 360.0f / 256.0f );
	}

	CG_UpdateCompPointerOrientation();

	centerX = cg_hudCompassSize.value * rect[2] * 0.5f + rect[0];
	centerY = ( cg_hudCompassSize.value * rect[3] * 0.5f ) + rect[1]
			  - ( cg_hudCompassSize.value - 1.0f ) * 160.0f;

	Vector4Copy( color, drawColor );

	for ( actor = cg.compassActors, i = 0; i < MAX_COMPASS_ACTORS; i++, actor++ ) {
		if ( actor->iLastUpdate > cg.time ) {
			actor->iLastUpdate = 0;
		}
		if ( actor->iLastUpdate < cg.time - 800 ) {
			continue;
		}

		if ( fabs( cg.compassActors[i].origin[0] ) <= 1.0 && fabs( cg.compassActors[i].origin[1] ) <= 1.0 ) {
			// a bare direction: pin it to the rim at half fade
			angle = AngleNormalize360( vectoyaw( cg.compassActors[i].origin ) - cg.compPointerYaw );
			dist = cg_hudCompassMaxRange.value;
			drawColor[3] = ( ( 1.0f - cg_hudObjectiveMinAlpha.value ) * 0.5f ) + cg_hudObjectiveMinAlpha.value;
		} else {
			// a world position: bearing and range from the view origin
			dir[0] = cg.compassActors[i].origin[0] - cg.refdef.vieworg[0];
			dir[1] = cg.compassActors[i].origin[1] - cg.refdef.vieworg[1];
			angle = AngleNormalize360( vectoyaw( dir ) - cg.compPointerYaw );

			dist = VectorLength2D( dir );

			// fade with distance
			drawColor[3] = dist;
			if ( dist > cg_hudObjectiveMaxRange.value ) {
				drawColor[3] = cg_hudObjectiveMaxRange.value;
			} else if ( dist < cg_hudCompassMaxRange.value ) {
				drawColor[3] = cg_hudCompassMaxRange.value;
			}
			drawColor[3] -= cg_hudCompassMaxRange.value;
			drawColor[3] /= cg_hudObjectiveMaxRange.value - cg_hudCompassMaxRange.value;
			drawColor[3] = ( cg_hudObjectiveMinAlpha.value - 1.0f ) * drawColor[3] + 1.0f;

			if ( dist > cg_hudCompassMaxRange.value ) {
				dist = cg_hudCompassMaxRange.value;
			} else if ( dist < cg_hudCompassMinRange.value ) {
				dist = cg_hudCompassMinRange.value;
			}
		}

		radius = ( ( dist - cg_hudCompassMinRange.value )
				   / ( cg_hudCompassMaxRange.value - cg_hudCompassMinRange.value )
				   * ( 1.0f - cg_hudCompassMinRadius.value )
				   + cg_hudCompassMinRadius.value )
				 * cg_hudCompassSize.value * 43.75f;

		SinCos( DEG2RAD( angle ), &s, &c );

		w = cg_hudCompassSize.value * 10.0f;
		h = cg_hudCompassSize.value * 10.0f;
		x = centerX - w * 0.5f - s * radius;
		y = centerY - h * 0.5f - c * radius;

		// the icon's own yaw
		angle = AngleNormalize360( cg.refdefViewAngles[YAW] - cg.compassActors[i].origin[2] );

		trap_R_SetColor( drawColor );
		CG_DrawRotatedPic( x, y, w, h, angle, shader );
	}

	trap_R_SetColor( NULL );
}

/*
=================
CG_DrawCompassTanks

Ownerdraw for the tank blips
=================
*/
void CG_DrawCompassTanks( float *rect, qhandle_t shader, const float *color ) {
	centity_t *cent;
	compassactor_t *actor;
	vec4_t drawColor;
	vec3_t pos, dir;
	float centerX, centerY;
	float x, y, w, h, radius, dist, angle;
	float s, c;
	int i, num, index;

	//
	// refresh every tank the snapshot can see
	//
	for ( i = 0; i < cg.nextSnap->numEntities; i++ ) {
		num = cg.nextSnap->entities[i];
		cent = &cg_entities[num];
		if ( cent->nextState.eType != ET_VEHICLE ) {
			continue;
		}
		index = trap_GetTankIndex( num );
		if ( index < 0 ) {
			continue;
		}

		cg.compassTanks[index].iLastUpdate = cg.time;
		cg.compassTanks[index].origin[0] = cent->lerpOrigin[0];
		cg.compassTanks[index].origin[1] = cent->lerpOrigin[1];
		cg.compassTanks[index].origin[2] = cent->lerpAngles[YAW];
	}

	//
	// and the one the server packed into the local player state
	//
	if ( cg.nextSnap->ps.iCompassTankInfo ) {
		num = cg.nextSnap->ps.iCompassTankInfo & 0x3F;
		cg.compassTanks[num].iLastUpdate = cg.time;

		dir[0] = 4 * ( ( cg.nextSnap->ps.iCompassTankInfo >> 6 ) & 0x1FF ) - 1020;
		dir[1] = 4 * ( ( cg.nextSnap->ps.iCompassTankInfo >> 15 ) & 0x1FF ) - 1020;

		if ( dir[0] == 1024.0f || dir[0] == -1020.0f || dir[1] == 1024.0f || dir[1] == -1020.0f ) {
			// saturated: the pair is a direction, not an offset
			VectorNormalize2D( dir );
			VectorCopy( dir, cg.compassTanks[num].origin );
		} else {
			VectorCopy( cg.nextSnap->ps.origin, pos );
			cg.compassTanks[num].origin[0] = pos[0] + dir[0];
			cg.compassTanks[num].origin[1] = pos[1] + dir[1];
		}

		cg.compassTanks[num].origin[2] = (char)( cg.nextSnap->ps.iCompassTankInfo >> 24 ) * ( 360.0f / 256.0f );
	}

	CG_UpdateCompPointerOrientation();

	centerX = cg_hudCompassSize.value * rect[2] * 0.5f + rect[0];
	centerY = ( cg_hudCompassSize.value * rect[3] * 0.5f ) + rect[1]
			  - ( cg_hudCompassSize.value - 1.0f ) * 160.0f;

	Vector4Copy( color, drawColor );

	for ( actor = cg.compassTanks, i = 0; i < MAX_COMPASS_TANKS; i++, actor++ ) {
		if ( actor->iLastUpdate > cg.time ) {
			actor->iLastUpdate = 0;
		}
		if ( actor->iLastUpdate < cg.time - 800 ) {
			continue;
		}

		if ( fabs( cg.compassTanks[i].origin[0] ) <= 1.0 && fabs( cg.compassTanks[i].origin[1] ) <= 1.0 ) {
			// a bare direction: pin it to the rim at half fade
			angle = AngleNormalize360( vectoyaw( cg.compassTanks[i].origin ) - cg.compPointerYaw );
			dist = cg_hudCompassMaxRange.value;
			drawColor[3] = ( ( 1.0f - cg_hudObjectiveMinAlpha.value ) * 0.5f ) + cg_hudObjectiveMinAlpha.value;
		} else {
			// a world position: bearing and range from the view origin
			dir[0] = cg.compassTanks[i].origin[0] - cg.refdef.vieworg[0];
			dir[1] = cg.compassTanks[i].origin[1] - cg.refdef.vieworg[1];
			angle = AngleNormalize360( vectoyaw( dir ) - cg.compPointerYaw );

			dist = VectorLength2D( dir );

			// fade with distance
			drawColor[3] = dist;
			if ( dist > cg_hudObjectiveMaxRange.value ) {
				drawColor[3] = cg_hudObjectiveMaxRange.value;
			} else if ( dist < cg_hudCompassMaxRange.value ) {
				drawColor[3] = cg_hudCompassMaxRange.value;
			}
			drawColor[3] -= cg_hudCompassMaxRange.value;
			drawColor[3] /= cg_hudObjectiveMaxRange.value - cg_hudCompassMaxRange.value;
			drawColor[3] = ( cg_hudObjectiveMinAlpha.value - 1.0f ) * drawColor[3] + 1.0f;

			if ( dist > cg_hudCompassMaxRange.value ) {
				dist = cg_hudCompassMaxRange.value;
			} else if ( dist < cg_hudCompassMinRange.value ) {
				dist = cg_hudCompassMinRange.value;
			}
		}

		radius = ( ( dist - cg_hudCompassMinRange.value )
				   / ( cg_hudCompassMaxRange.value - cg_hudCompassMinRange.value )
				   * ( 1.0f - cg_hudCompassMinRadius.value )
				   + cg_hudCompassMinRadius.value )
				 * cg_hudCompassSize.value * 43.75f;

		SinCos( DEG2RAD( angle ), &s, &c );

		w = cg_hudCompassSize.value * 16.0f;
		h = cg_hudCompassSize.value * 16.0f;
		x = centerX - w * 0.5f - s * radius;
		y = centerY - h * 0.5f - c * radius;

		// the icon's own yaw
		angle = AngleNormalize360( cg.refdefViewAngles[YAW] - cg.compassTanks[i].origin[2] );

		trap_R_SetColor( drawColor );
		CG_DrawRotatedPic( x, y, w, h, angle, shader );
	}

	trap_R_SetColor( NULL );
}

#pragma optimize( "p", off )
