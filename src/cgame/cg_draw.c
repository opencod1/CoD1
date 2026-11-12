// cg_draw.c -- draw all of the graphical elements during
// active (after loading) gameplay
// The crosshair, scope overlay, center print, fades and debug overlays;
// the status bar is drawn by the hudelems and menus.

#include <math.h>
#include <string.h>
#include <stdlib.h>

#include "cg_local.h"

extern vec4_t colorWhite;

void        Menus_CloseByName( const char *p );
void        Menu_PaintAll( void );

#define STEREO_CENTER   0
#define STEREO_LEFT     1
#define STEREO_RIGHT    2

static void CG_DrawGameScreenFade( void );

/*
=================
CG_DrawScriptUsage

cg_drawScriptUsage: script variable, thread and string counts
=================
*/
void CG_DrawScriptUsage( void ) {
	CG_DrawStringExt( 480, 80, va( "num vars:    %d", trap_GetNumScriptVars() ), colorWhite,
					  qfalse, qtrue, 8, 16, 0, qtrue );
	CG_DrawStringExt( 480, 96, va( "num threads: %d", trap_GetNumScriptThreads() ), colorWhite,
					  qfalse, qtrue, 8, 16, 0, qtrue );
	CG_DrawStringExt( 480, 112, va( "string usage: %d", trap_GetStringUsage() ), colorWhite,
					  qfalse, qtrue, 8, 16, 0, qtrue );
}

/*
===========================================================================================

  UPPER RIGHT CORNER

===========================================================================================
*/

static const int UPPERRIGHT_X = 620;

/*
==================
CG_DrawSnapshot
==================
*/
static float CG_DrawSnapshot( float y ) {
	char        *s;
	float w;

	s = va( "time:%i snap:%i cmd:%i", cg.snap->serverTime,
			cg.latestSnapshotNum, cg.serverCommandSequence );
	w = (float)Q_DrawStrlen( s ) * BIGCHAR_WIDTH;

	CG_DrawBigString( UPPERRIGHT_X - w, y + 2, s, 1.0F );
	y += BIGCHAR_HEIGHT + 4;

	return y;
}

/*
==================
CG_DrawFPS

Prints the average, min/max and deviation over FPS_FRAMES frames;
cg_drawFPS 2 adds the renderer's statistics underneath.
==================
*/
#define FPS_FRAMES  32

static int previousTimes[FPS_FRAMES];
static int fadeLastTime;                // real time of the last flash fade step
static int index;
static int previous;
static trStatistics_t r_stats;

static float CG_DrawFPS( float y ) {
	char        *s;
	float w;
	int i, total;
	int minTime, maxTime;
	int fps, lowFps, highFps;
	float mean, variance;
	int t, frameTime;

	// don't use serverTime, because that will be drifting to
	// correct for internet lag changes, timescales, timedemos, etc
	t = trap_Milliseconds();
	frameTime = t - previous;
	previous = t;
	minTime = 0x7FFFFFFF;
	maxTime = 0;

	previousTimes[index % FPS_FRAMES] = frameTime;
	index++;
	if ( index < FPS_FRAMES ) {
		return y;
	}

	// average multiple frames together to smooth changes out a bit
	total = 0;
	for ( i = 0 ; i < FPS_FRAMES ; i++ ) {
		total += previousTimes[i];
		if ( minTime > previousTimes[i] ) {
			minTime = previousTimes[i];
		}
		if ( maxTime < previousTimes[i] ) {
			maxTime = previousTimes[i];
		}
	}

	mean = total * ( 1.0f / FPS_FRAMES );
	variance = 0;
	for ( i = 0 ; i < FPS_FRAMES ; i++ ) {
		variance += fabs( previousTimes[i] - mean );
	}
	variance *= ( 1.0f / FPS_FRAMES );

	if ( !total ) {
		total = 1;
	}
	if ( minTime <= 0 ) {
		minTime = 1;
	}
	fps = Q_ftol( 1000 * FPS_FRAMES / (float)total );
	lowFps = Q_ftol( 1000 / (float)maxTime );
	highFps = Q_ftol( 1000 / (float)minTime );

	s = va( "%ifps(%i-%i,%i)", fps, lowFps, highFps, Q_ftol( variance ) );
	w = (float)Q_DrawStrlen( s ) * BIGCHAR_WIDTH;

	CG_DrawBigString( UPPERRIGHT_X - w, y + 2, s, 1.0F );
	y += BIGCHAR_HEIGHT + 4;

	if ( cg_drawFPS.integer <= 1 ) {
		return y;
	}

	trap_R_TrackStatistics( &r_stats );

	s = va( "%i/%i tris", r_stats.c_indexes / 3, r_stats.c_totalIndexes / 3 );
	w = (float)Q_DrawStrlen( s ) * SMALLCHAR_WIDTH;
	CG_DrawSmallString( UPPERRIGHT_X - w, y + 1, s, 1.0F );
	y += SMALLCHAR_HEIGHT;

	s = va( "%i vert", r_stats.c_vertexes );
	w = (float)Q_DrawStrlen( s ) * SMALLCHAR_WIDTH;
	CG_DrawSmallString( UPPERRIGHT_X - w, y + 1, s, 1.0F );
	y += SMALLCHAR_HEIGHT;

	s = va( "%i prim", r_stats.c_drawCalls );
	w = (float)Q_DrawStrlen( s ) * SMALLCHAR_WIDTH;
	CG_DrawSmallString( UPPERRIGHT_X - w, y + 1, s, 1.0F );
	y += SMALLCHAR_HEIGHT;

	s = va( "%i ents", r_stats.c_refents );
	w = (float)Q_DrawStrlen( s ) * SMALLCHAR_WIDTH;
	CG_DrawSmallString( UPPERRIGHT_X - w, y + 1, s, 1.0F );
	y += SMALLCHAR_HEIGHT;

	s = va( "%.2f/%.2f/%.2f mb  ", r_stats.c_textureMemory * ( 1.0f / ( 1024 * 1024 ) ),
			( r_stats.c_imageMemory - r_stats.c_lightmapMemory ) * ( 1.0f / ( 1024 * 1024 ) ),
			r_stats.c_imageMemory * ( 1.0f / ( 1024 * 1024 ) ) );
	w = (float)Q_DrawStrlen( s ) * SMALLCHAR_WIDTH;
	CG_DrawSmallString( UPPERRIGHT_X - w, y + 1, s, 1.0F );
	y += SMALLCHAR_HEIGHT;

	if ( r_stats.dc != 0 ) {
		s = va( "%.2f dc  ", r_stats.dc );
		w = (float)Q_DrawStrlen( s ) * SMALLCHAR_WIDTH;
		CG_DrawSmallString( UPPERRIGHT_X - w, y + 1, s, 1.0F );
		y += SMALLCHAR_HEIGHT;
		return y;
	}

	return y;
}

/*
=================
CG_DrawTimer
=================
*/
static float CG_DrawTimer( float y ) {
	char        *s;
	float w;
	int mins, seconds, tens;
	int msec;
	vec4_t color = { 1, 1, 1, 1 };

	msec = cg.time;

	seconds = msec / 1000;
	mins = seconds / 60;
	seconds -= mins * 60;
	tens = seconds / 10;
	seconds -= tens * 10;

	s = va( "%i:%i%i", mins, tens, seconds );
	w = trap_R_Text_Width( s, 0, 1.0f / 3.0f, 0 );

	trap_R_Text_Paint( UPPERRIGHT_X - w, y + 18, 0, 1.0f / 3.0f, color, s, 0, 0, 3 );

	return y + 20;
}

/*
=====================
CG_DrawUpperRight

=====================
*/
static void CG_DrawUpperRight( void ) {
	float y;

	y = 0;

	if ( cg_drawSnapshot.integer ) {
		y = CG_DrawSnapshot( y );
	}
	if ( cg_drawFPS.integer ) {
		y = CG_DrawFPS( y );
	}
	if ( cg_drawTimer.integer ) {
		y = CG_DrawTimer( y );
	}
}

/*
===============================================================================

CENTER PRINTING

===============================================================================
*/

#define CP_LINEWIDTH 40

/*
==============
CG_CenterPrint

Called for important messages that should stay in the center of the screen
for a few moments
==============
*/
void CG_CenterPrint( const char *str, int y, int charWidth ) {
	char    *s;
	int c;

	Q_strncpyz( cg.centerPrint, trap_SE_LocalizeMessage( str, "Center Print" ), sizeof( cg.centerPrint ) );

	cg.centerPrintTime = cg.time;
	cg.centerPrintY = y;
	cg.centerPrintCharWidth = charWidth;

	// count the number of lines for centering
	cg.centerPrintLines = 1;
	s = cg.centerPrint;
	while ( *s ) {
		c = trap_SE_ReadCharFromString( (const unsigned char **)&s, NULL );
		if ( c == '\n' ) {
			cg.centerPrintLines++;
		} else if ( c == '\\' && *s == 'n' ) {
			cg.centerPrintLines++;
			s++;
		}
	}
}

/*
===================
CG_DrawCenterString
===================
*/
static void CG_DrawCenterString( void ) {
	char    *start;
	int l;
	int h;
	float x, y, lineHeight;
	float w;
	float scale;
	float   *color;
	char linebuffer[1024];

	if ( !cg.centerPrintTime ) {
		return;
	}

	color = CG_FadeColor( cg.centerPrintTime, (int)( cg_centertime.value * 1000 ) );
	if ( !color ) {
		return;
	}

	trap_R_SetColor( color );

	start = cg.centerPrint;

	scale = cg.centerPrintCharWidth / 32.0f;
	h = trap_R_Text_Height( 0, scale );

	y = (float)( cg.centerPrintY - ( h * 0.5f ) * cg.centerPrintLines ) - h;
	lineHeight = h * 1.2f;

	while ( 1 ) {
		for ( l = 0; l < CP_LINEWIDTH; l++ ) {
			if ( !start[l] || start[l] == '\n' || !Q_strncmp( &start[l], "\\n", 1 ) ) {
				break;
			}
			linebuffer[l] = start[l];
		}
		linebuffer[l] = 0;

		w = trap_R_Text_Width( linebuffer, 0, scale, 0 );
		x = ( 640.0f - w ) * 0.5f;
		trap_R_Text_Paint( x, y, 0, scale, color, linebuffer, 0, 0, 3 );

		y += lineHeight;

		while ( *start && ( *start != '\n' ) ) {
			if ( !Q_strncmp( start, "\\n", 1 ) ) {
				start++;
				break;
			}
			start++;
		}
		if ( !*start ) {
			break;
		}
		start++;
	}

	trap_R_SetColor( NULL );
}


/*
================================================================================

CROSSHAIRS

================================================================================
*/

/*
=================
CG_CalcCrosshairPosition

Project the gun's aim direction onto the 640x480 virtual screen, relative to
its center
=================
*/
static void CG_CalcCrosshairPosition( float *x, float *y ) {
	vec3_t angles;
	vec3_t forward;
	float dot;

	angles[PITCH] = cg.gunPitch;
	angles[YAW] = cg.gunYaw;
	angles[ROLL] = 0;
	AngleVectors( angles, forward, NULL, NULL );

	dot = DotProduct( cg.refdef.viewaxis[0], forward );

	if ( dot <= 0 || cg.refdef.fov_x <= 0 || cg.refdef.fov_y <= 0 ) {
		*x = 0;
		*y = 0;
		return;
	}

	*x = ( DotProduct( cg.refdef.viewaxis[1], forward ) )
		 / ( (float)tan( cg.refdef.fov_x * ( M_PI / 360.0f ) ) * dot ) * -320.0f;

	*y = ( DotProduct( cg.refdef.viewaxis[2], forward ) )
		 / ( (float)tan( cg.refdef.fov_y * ( M_PI / 360.0f ) ) * dot ) * -240.0f;
}

/*
=================
CG_GetWeapReticleZoom

How far into the ADS overlay we are, 0..1
=================
*/
qboolean CG_GetWeapReticleZoom( float *zoom ) {
	float frac;

	frac = cg.predictedPlayerState.fWeaponPosFrac;
	*zoom = 0;

	if ( ( !cg.weaponInfo->adsOverlayShader[0] && !cg.weaponInfo->adsOverlayReticle )
		 || frac == 0 ) {
		return qfalse;
	}

	if ( cg.playerEntity.bPositionToADS ) {
		*zoom = frac - ( 1.0f - cg.weaponInfo->adsZoomInFrac );
		if ( *zoom > 0 ) {
			*zoom = *zoom / cg.weaponInfo->adsZoomInFrac;
		}
	} else {
		*zoom = frac - ( 1.0f - cg.weaponInfo->adsZoomOutFrac );
		if ( *zoom > 0 ) {
			*zoom = *zoom / cg.weaponInfo->adsZoomOutFrac;
		}
	}

	if ( *zoom <= 0.01f ) {
		return qfalse;
	}
	return qtrue;
}

/*
=================
CG_DrawWeapReticle

Draw the scope overlay: four mirrored quadrants of the overlay shader, the
fill outside them, and then whichever center reticle the weapon asked for.
Returns how much of the world is still visible, which is what the crosshair
fades itself by.
=================
*/
static float CG_DrawWeapReticle( void ) {
	vec4_t color = { 1, 1, 1, 1 };
	float zoom;
	int weapnum;
	float crossX, crossY;
	float halfW, halfH;
	float cx = 0, cy = 0;
	float x0, y0, x1, y1;
	float w, h;
	qhandle_t shader;

	if ( !CG_GetWeapReticleZoom( &zoom ) ) {
		return 1.0f;
	}
	color[3] = zoom;

	weapnum = BG_GetWeaponForInfo( cg.weaponInfo );

	CG_CalcCrosshairPosition( &crossX, &crossY );

	halfW = cg.weaponInfo->adsOverlayWidth;
	halfW *= cgs.screenXScale;
	halfH = cg.weaponInfo->adsOverlayHeight;
	halfH *= cgs.screenYScale;
	cx = cgs.screenXScale * crossX + cg.refdef.width * 0.5f + cg.refdef.x;
	cy = cgs.screenYScale * crossY + cg.refdef.height * 0.5f + cg.refdef.y;

	trap_R_SetColor( color );

	if ( cg.weaponInfo->adsOverlayShader[0] ) {
		shader = cg_weapons[ weapnum ].adsOverlayShader;

		y0 = cy - halfH;
		x0 = cx - halfW;

		// the overlay is one quadrant, mirrored into the other three
		trap_R_DrawStretchPic( x0, y0, halfW, halfH, 0, 0, 1, 1, shader );
		trap_R_DrawStretchPic( cx, y0, halfW, halfH, 1, 0, 0, 1, shader );
		trap_R_DrawStretchPic( x0, cy, halfW, halfH, 0, 1, 1, 0, shader );
		trap_R_DrawStretchPic( cx, cy, halfW, halfH, 1, 1, 0, 0, shader );

		// and everything outside it is filled with the overlay's edge texel
		if ( x0 > 0 ) {
			trap_R_DrawStretchPic( 0, 0, x0, cg.refdef.height, 0, 0, 0, 1, shader );
		}
		x1 = halfW + cx;
		if ( x1 < cg.refdef.width ) {
			trap_R_DrawStretchPic( x1, 0, cg.refdef.width - x1, cg.refdef.height,
								   0, 0, 0, 1, shader );
		}
		if ( y0 > 0 ) {
			trap_R_DrawStretchPic( x0, 0, halfW * 2, y0, 0, 0, 1, 0, shader );
		}
		y1 = halfH + cy;
		if ( y1 < cg.refdef.height ) {
			trap_R_DrawStretchPic( x0, y1, halfW * 2, cg.refdef.height - y1,
								   0, 0, 1, 0, shader );
		}
	}

	if ( cg.weaponInfo->adsOverlayReticle ) {
		if ( cg.weaponInfo->adsOverlayReticle == 1 ) {
			// the weapon's own center reticle, at its natural size
			w = cg.weaponInfo->reticleCenterSize;
			h = w;
			w *= cgs.screenXScale;
			h *= cgs.screenYScale;
			trap_R_DrawStretchPic(
				( cg.refdef.width - w ) * 0.5f + cgs.screenXScale * crossX + cg.refdef.x,
				( cg.refdef.height - h ) * 0.5f + cgs.screenYScale * crossY + cg.refdef.y,
				w, h, 0, 0, 1, 1, cg_weapons[ weapnum ].reticleCenter );
		} else if ( cg.weaponInfo->adsOverlayReticle == 2 ) {
			// a short crosshair with a gap
			color[0] = color[1] = color[2] = 0;
			trap_R_SetColor( color );
			trap_R_DrawStretchPic( cx - 1, cy, 3, halfH * 0.9f, 0, 0, 1, 1,
								   cgs.media.hudSoftLineShader );
			trap_R_DrawStretchPic( cx - halfW * 0.9f, cy - 1, halfW * 0.75f, 3, 0, 0, 1, 1,
								   cgs.media.hudSoftLineHShader );
			trap_R_DrawStretchPic( cx + ( halfW * 0.15f ), cy - 1, halfW * 0.75f, 3, 0, 0, 1, 1,
								   cgs.media.hudSoftLineHShader );
		} else if ( cg.weaponInfo->adsOverlayReticle == 3 ) {
			// one long cross through the middle
			color[0] = color[1] = color[2] = 0;
			trap_R_SetColor( color );
			trap_R_DrawStretchPic( cx - 1, cy - halfH * 0.9f, 3, halfH * 1.8f, 0, 0, 1, 1,
								   cgs.media.hudSoftLineShader );
			trap_R_DrawStretchPic( cx - halfW * 0.9f, cy - 1, halfW * 1.8f, 3, 0, 0, 1, 1,
								   cgs.media.hudSoftLineHShader );
		} else if ( cg.weaponInfo->adsOverlayReticle == 4 ) {
			// same as 2
			color[0] = color[1] = color[2] = 0;
			trap_R_SetColor( color );
			trap_R_DrawStretchPic( cx - 1, cy, 3, halfH * 0.9f, 0, 0, 1, 1,
								   cgs.media.hudSoftLineShader );
			trap_R_DrawStretchPic( cx - halfW * 0.9f, cy - 1, halfW * 0.75f, 3, 0, 0, 1, 1,
								   cgs.media.hudSoftLineHShader );
			trap_R_DrawStretchPic( cx + ( halfW * 0.15f ), cy - 1, halfW * 0.75f, 3, 0, 0, 1, 1,
								   cgs.media.hudSoftLineHShader );
		}
	}

	trap_R_SetColor( NULL );

	return 1.0f - zoom;
}

/*
=================
CG_DrawTurretCrossHair

The crosshair of the turret the player is locked to
=================
*/
static void CG_DrawTurretCrossHair( void ) {
	vec4_t color = { 1, 1, 1, 0 };
	centity_t *cent;
	int weapnum;
	weaponFileInfo_t *weapon;
	float w, h;

	if ( !cg_drawCrosshair.integer ) {
		return;
	}
	if ( cl_paused.integer && cg_drawpaused.integer ) {
		return;
	}
	if ( cg.renderingThirdPerson ) {
		return;
	}

	cent = &cg_entities[ cg.predictedPlayerState.viewlocked_entNum ];
	weapnum = cent->currentState.weapon;
	if ( !weapnum ) {
		return;
	}
	weapon = BG_GetInfoForWeapon( cent->currentState.weapon );
	if ( !weapon->reticleCenter[0] ) {
		return;
	}

	color[3] = cg_crosshairAlpha.value;
	if ( color[3] < 0.01f ) {
		return;
	}

	trap_R_SetColor( color );

	w = weapon->reticleCenterSize * cgs.screenXScale;
	h = weapon->reticleCenterSize * cgs.screenYScale;

	trap_R_DrawStretchPic(
		cg.refdef.x + ( cg.refdef.width - w ) * 0.5f + cgs.screenXScale * 0.0f,
		cg.refdef.y + ( cg.refdef.height - h ) * 0.5f + cgs.screenYScale * 0.0f,
		w, h, 0, 0, 1, 1, cg_weapons[ weapnum ].reticleCenter );
}

/*
=================
CG_DrawCrosshair
=================
*/
static void CG_DrawCrosshair( void ) {
	vec4_t color = { 1, 1, 1, 0 };
	float frac;
	float scale;
	float offsetY;
	float crossX, crossY;
	int weapnum;
	float f;
	float size, barSize;
	float hx, hy;
	qhandle_t shader;
	float minSpread, spread, spreadY;
	float spreadX, minOfs;
	int i;
	float dir[4][2], ofs[4][2], add[4][2];

	frac = cg.predictedPlayerState.fWeaponPosFrac;
	scale = 1.0f;
	offsetY = 0;

	if ( cg.renderingThirdPerson ) {
		return;
	}

	color[3] = cg_crosshairAlpha.value;

	if ( cg.predictedPlayerState.eFlags & EF_TURRET_ACTIVE ) {
		if ( cg.predictedPlayerState.viewlocked_entNum != ENTITYNUM_NONE ) {
			CG_DrawTurretCrossHair();
		}
		return;
	}

	if ( ( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE )
		 && !( cg.predictedPlayerState.eFlags & EF_VEHICLE_WEAPON ) ) {
		// the vehicle's sight
		color[0] = color[1] = color[2] = 0;
		color[3] = 0.6f;
		CG_FillRect( 300, 240, 40, 2, color );
		CG_FillRect( 319, 242, 2, 16, color );
		return;
	}

	if ( cg.predictedPlayerState.pm_flags & PMF_FRIENDLY_IN_SIGHT ) {
		color[1] = color[2] = 0.25f;
	}

	weapnum = BG_GetWeaponForInfo( cg.weaponInfo );
	if ( !weapnum ) {
		return;
	}

	color[3] = CG_DrawWeapReticle() * cg_crosshairAlpha.value;
	if ( color[3] < 0.01f ) {
		return;
	}
	if ( !cg_drawCrosshair.integer ) {
		return;
	}
	if ( cg.predictedPlayerState.serverCursorHint == HINT_EXIT ) {
		return;
	}
	if ( cl_paused.integer && cg_drawpaused.integer ) {
		return;
	}
	if ( frac == 1.0f && cg_drawGun.integer ) {
		return;
	}
	if ( cg.predictedPlayerState.weaponstate == WEAPON_MELEE_INIT
		 || cg.predictedPlayerState.weaponstate == WEAPON_MELEE_FIRE
		 || cg.predictedPlayerState.weaponstate == WEAPON_RELOADING
		 || cg.predictedPlayerState.weaponstate == WEAPON_RAISING
		 || cg.predictedPlayerState.weaponstate == WEAPON_DROPPING ) {
		return;
	}

	CG_CalcCrosshairPosition( &crossX, &crossY );
	trap_R_SetColor( color );

	if ( frac != 0 ) {
		if ( cg.playerEntity.bPositionToADS ) {
			f = frac - ( 1.0f - cg.weaponInfo->adsCrosshairInFrac );
			if ( f > 0 ) {
				f = f / cg.weaponInfo->adsCrosshairInFrac;
			}
		} else {
			f = frac - ( 1.0f - cg.weaponInfo->adsCrosshairOutFrac );
			if ( f > 0 ) {
				f = f / cg.weaponInfo->adsCrosshairOutFrac;
			}
		}
		if ( f > 0 ) {
			scale = 1.0f - 0.5f * f;
			offsetY = ( 480.0f / cg.refdef.fov_y ) * cg.weaponInfo->adsAimPitch * f;
		}

		if ( !cg_drawGun.integer ) {
			// the shrinking hip crosshair, drawn only when the gun is hidden
			if ( scale < 1.0f ) {
				shader = cg_weapons[ weapnum ].reticleCenter;
				if ( !shader ) {
					shader = trap_R_RegisterShader( cg_crosshairNoGun.string, 5 );
				}
				if ( shader ) {
					size = cg.weaponInfo->reticleCenterSize;
					size *= 1.5f - scale;
					trap_R_DrawStretchPic(
						( cg.refdef.width - size ) * 0.5f + cgs.screenXScale * crossX + cg.refdef.x,
						( cg.refdef.height - size ) * 0.5f + cgs.screenYScale * crossY + cg.refdef.y,
						size, size, 0, 0, 1, 1, shader );
				}
			}
			if ( frac == 1.0f ) {
				trap_R_SetColor( NULL );
				return;
			}
		}
	}

	if ( !cg_crosshairDynamic.integer ) {
		crossX = 0;
		crossY = offsetY;
	}

	if ( cg.weaponInfo->reticleCenter[0] ) {
		hx = cgs.screenXScale * crossX;
		hy = cgs.screenYScale * crossY;
		size = cg.weaponInfo->reticleCenterSize;

		// a cooking grenade grows its reticle and ticks once a second
		if ( cg.weaponInfo->weaponType == WEAPTYPE_GRENADE && cg.predictedPlayerState.grenadeTimeLeft
			 && cg.weaponInfo->cookOffHold ) {
			if ( cg.grenLastTime % 1000 < cg.predictedPlayerState.grenadeTimeLeft % 1000
				 && (unsigned)( cg.predictedPlayerState.grenadeTimeLeft / 1000 ) < 4 ) {
				CG_PlayClientSoundAliasByName(
					cgs.media.grenadePulse[cg.predictedPlayerState.grenadeTimeLeft / 1000] );
			}
			cg.grenLastTime = cg.predictedPlayerState.grenadeTimeLeft;
			size += ( cg.predictedPlayerState.grenadeTimeLeft % 1000 ) * 0.01f;
		}

		size *= scale;
		trap_R_DrawStretchPic(
			( cg.refdef.width - size ) * 0.5f + cg.refdef.x + hx,
			( cg.refdef.height - size ) * 0.5f + cg.refdef.y + hy,
			size, size, 0, 0, 1, 1, cg_weapons[ weapnum ].reticleCenter );
	}

	if ( !cg.weaponInfo->reticleSide[0] ) {
		trap_R_SetColor( NULL );
		return;
	}

	// the four spread bars
	color[3] = ( 1.0f - cg.predictedPlayerState.aimSpreadScale * ( 1.0f / 255.0f ) ) * color[3];
	if ( color[3] < cg_crosshairAlphaMin.value ) {
		color[3] = cg_crosshairAlphaMin.value;
	}
	trap_R_SetColor( color );

	minSpread = BG_GetMinSpreadForWeapon( cg.snap->serverTime, &cg.predictedPlayerState, weapnum );
	spread = ( minSpread + ( cg.weaponInfo->hipSpreadMax - minSpread )
			   * ( cg.predictedPlayerState.aimSpreadScale * ( 1.0f / 255.0f ) ) ) * scale;

	spreadX = ( 640.0f / cg.refdef.fov_x ) * spread;
	spreadY = spread * ( 480.0f / cg.refdef.fov_y );
	minOfs = cg.weaponInfo->reticleMinOfs;
	if ( spreadX < minOfs ) {
		spreadX = minOfs;
	}
	if ( spreadY < minOfs ) {
		spreadY = minOfs;
	}

	shader = cg_weapons[ weapnum ].reticleSide;

	i = 0;
	ofs[0][0] = -0.5f;  ofs[0][1] = -1;
	ofs[1][0] = 0;      ofs[1][1] = -0.5f;
	ofs[2][0] = -0.5f;  ofs[2][1] = 0;
	ofs[3][0] = -1;     ofs[3][1] = -0.5f;

	dir[0][0] = 0;      dir[0][1] = -1;
	dir[1][0] = 1;      dir[1][1] = 0;
	dir[2][0] = 0;      dir[2][1] = 1;
	dir[3][0] = -1;     dir[3][1] = 0;

	add[0][0] = 0;      add[0][1] = -1;
	add[1][0] = 0;      add[1][1] = 0;
	add[2][0] = 0;      add[2][1] = 0;
	add[3][0] = -1;     add[3][1] = 0;

	for ( ; i < 4; i++ ) {
		barSize = cg.weaponInfo->reticleSideSize * scale;
		trap_R_DrawStretchPicRotate(
			( spreadX * dir[i][0] + crossX ) * cgs.screenXScale
				+ barSize * ofs[i][0] + add[i][0]
				- ( dir[i][0] * barSize ) * cg.weaponInfo->hipReticleSidePos
				+ cg.refdef.width * 0.5f + cg.refdef.x,
			( spreadY * dir[i][1] + crossY ) * cgs.screenYScale
				+ barSize * ofs[i][1] + add[i][1]
				- ( dir[i][1] * barSize ) * cg.weaponInfo->hipReticleSidePos
				+ cg.refdef.height * 0.5f + cg.refdef.y,
			barSize, barSize,
			0, ( i >> 1 ) & 1, 1, ( ( i - 2 ) >> 1 ) & 1,
			( i & 1 ) * 90.0f, shader );
	}

	trap_R_SetColor( NULL );
}

/*
=================
CG_DrawFriendlyFire

The friendly fire warning over the crosshair while a friend is in the line of fire
=================
*/
static void CG_DrawFriendlyFire( void ) {
	float x, y, w, h;
	float frac;

	frac = cg.predictedPlayerState.fWeaponPosFrac;

	if ( !( cg.predictedPlayerState.pm_flags & PMF_FRIENDLY_IN_SIGHT )
		 || ( cg.predictedPlayerState.pm_flags & PMF_NO_FRIENDLY_WARNING ) ) {
		return;
	}

	CG_CalcCrosshairPosition( &x, &y );
	x = ( frac * x ) * cgs.screenXScale;
	y = ( frac * y ) * cgs.screenYScale;

	w = 40.0f * cgs.screenXScale;
	h = 40.0f * cgs.screenYScale;

	trap_R_SetColor( NULL );
	trap_R_DrawStretchPic( ( cg.refdef.width - w ) * 0.5f + cg.refdef.x + x,
						   ( cg.refdef.height - h ) * 0.5f + cg.refdef.y + y,
						   w, h, 0, 0, 1, 1, cgs.media.hudFriendlyFire );
}

/*
==============
CG_CheckForCursorHints
==============
*/
void CG_CheckForCursorHints( void ) {
	if ( cg.renderingThirdPerson ) {
		return;
	}
	if ( !cg.snap->ps.serverCursorHint ) {
		return;
	}

	cg.cursorHintTime = cg.time;
	cg.cursorHintFade = cg_hintFadeTime.integer;
	cg.cursorHintIcon = cg.snap->ps.serverCursorHint;
	cg.cursorHintValue = cg.snap->ps.serverCursorHintVal;
	cg.cursorHintString = cg.snap->ps.serverCursorHintString;
}

//==================================================================================

/*
==============
CG_DrawFlashFade

The script fade: cg.fadeAlpha is the target alpha, fadeAlphaCurrent the current one
==============
*/
static void CG_DrawFlashFade( void ) {
	int t, msec;
	vec4_t col;

	if ( cg.fadeStartTime + cg.fadeDuration < cg.time ) {
		cg.fadeAlphaCurrent = cg.fadeAlpha;
	} else if ( cg.fadeAlphaCurrent != cg.fadeAlpha ) {
		t = trap_Milliseconds();    // we need to use trap_Milliseconds() here since the cg.time gets modified upon reloading
		msec = t - fadeLastTime;
		fadeLastTime = t;
		if ( msec < 500 && msec > 0 ) {
			if ( cg.fadeAlphaCurrent > cg.fadeAlpha ) {
				cg.fadeAlphaCurrent -= msec / (float)cg.fadeDuration;
				if ( cg.fadeAlphaCurrent < cg.fadeAlpha ) {
					cg.fadeAlphaCurrent = cg.fadeAlpha;
				}
			} else {
				cg.fadeAlphaCurrent += msec / (float)cg.fadeDuration;
				if ( cg.fadeAlphaCurrent > cg.fadeAlpha ) {
					cg.fadeAlphaCurrent = cg.fadeAlpha;
				}
			}
		}
	}

	// now draw the fade
	if ( cg.fadeAlphaCurrent > 0.0 ) {
		VectorClear( col );
		col[3] = cg.fadeAlphaCurrent;
		CG_FillRect( 0, 0, 640, 480, col );
	}
}

/*
==============
CG_DrawFlashDamage
==============
*/

static void CG_DrawFlashDamage( void ) {
	float redFlash;
	vec4_t col;

	if ( !cg.snap ) {
		return;
	}
	if ( cg.v_dmg_time <= cg.time ) {
		return;
	}

	redFlash = fabs( cg.v_dmg_pitch * ( ( cg.v_dmg_time - cg.time ) * ( 1.0f / DAMAGE_TIME ) ) );

	// blend the entire screen red
	if ( redFlash > 5 ) {
		redFlash = 5;
	}

	col[0] = 0.2f;
	col[1] = 0;
	col[2] = 0;
	col[3] = 0.7f * ( redFlash * 0.2f );
	CG_FillRect( -10, -10, 650, 490, col );
}

static const float cg_damageIconTexCoords[8] = { 1, 1,  0, 1,  0, 0,  1, 0 };

/*
==============
CG_DrawDamageDirectionIndicators
==============
*/
static void CG_DrawDamageDirectionIndicators( void ) {
	float zoom;
	float x, y;
	float w;
	float verts[8];
	vec4_t color = { 1, 1, 1, 0 };
	int i;
	int t, duration;
	float alpha;

	if ( !cg.snap ) {
		return;
	}

	if ( CG_GetWeapReticleZoom( &zoom ) ) {
		if ( !cg_hudDamageIconInScope.integer ) {
			return;
		}
		CG_CalcCrosshairPosition( &x, &y );
		x += 320;
		y += 240;
	} else {
		x = 320;
		y = 240;
	}

	w = cg_hudDamageIconWidth.value * 0.5f;
	verts[0] = verts[6] = -w;
	verts[2] = verts[4] = w;
	verts[1] = verts[3] = cg_hudDamageIconOffset.value;
	verts[5] = verts[7] = cg_hudDamageIconHeight.value + cg_hudDamageIconOffset.value;

	for ( i = 0; i < 8; i++ ) {
		duration = cg.viewDamage[i].duration;
		t = cg.time - cg.viewDamage[i].time;
		if ( t <= 0 || t >= duration ) {
			continue;
		}

		zoom = vectoyaw( cg.refdef.viewaxis[0] ) - cg.viewDamage[i].yaw;

		alpha = 2.0f - t * 2.0f / duration;
		if ( 1.0f < alpha ) {
			color[3] = 1.0f;
		} else {
			color[3] = alpha;
		}

		trap_R_SetColor( color );
		CG_DrawRotatedQuadPic( x, y, verts, cg_damageIconTexCoords, zoom,
							   cgs.media.hudHitDirection );
	}
}

/*
==============
CG_DrawTimedMenus
==============
*/
static void CG_DrawTimedMenus( void ) {
	if ( cg.voiceTime && cg.time - cg.voiceTime > 2500 ) {
		Menus_CloseByName( "voiceMenu" );
		trap_Cvar_Set( "cl_conXOffset", "0" );
		cg.voiceTime = 0;
	}
}

/*
==============
CG_Fade

The script fade is alpha only
==============
*/
void CG_Fade( int r, int g, int b, int a, int startTime, int duration ) {
	// incorporate this into the current fade scheme
	cg.fadeAlpha = a * ( 1.0f / 255.0f );
	cg.fadeStartTime = startTime;
	cg.fadeDuration = duration;

	if ( cg.fadeStartTime + cg.fadeDuration <= cg.time ) {
		cg.fadeAlphaCurrent = cg.fadeAlpha;
	}
}

/*
==============
CG_ScreenFade
==============
*/
static void CG_ScreenFade( void ) {
	int msec;
	int i;
	float t, invt;
	vec4_t color;

	CG_DrawGameScreenFade();

	if ( !cg.fadeRate ) {
		return;
	}

	msec = cg.fadeTime - cg.time;
	if ( msec <= 0 ) {
		Vector4Copy( cg.fadeColor2, cg.fadeColor1 );

		if ( !cg.fadeColor2[3] ) {
			cg.fadeRate = 0;
			return;
		}

		CG_FillRect( 0, 0, 640, 480, cg.fadeColor1 );
	} else {
		t = (float)msec * cg.fadeRate;
		invt = 1.0f - t;

		for ( i = 0; i < 4; i++ ) {
			color[i] = cg.fadeColor2[i] * invt + cg.fadeColor1[i] * t;
		}

		if ( color[3] ) {
			CG_FillRect( 0, 0, 640, 480, color );
		}
	}
}

/*
==============
CG_DrawSoundOverlay

cg_drawSoundOverlay: one line per mixer channel
==============
*/
void CG_DrawSoundOverlay( void ) {
	mssOverlay_t chans[64];
	int cpu;
	int count;
	int i;
	float y;
	char provider[1024];
	char buf[1024];
	int bits, khz, stereo;
	char *s;

	count = trap_MSS_GetSoundOverlay( cg_drawSoundOverlay.integer, chans, 64, &cpu );
	if ( count <= 0 ) {
		return;
	}

	trap_Cvar_VariableStringBuffer( "mss_3d_provider", provider, sizeof( provider ) );
	trap_Cvar_VariableStringBuffer( "mss_bits", buf, sizeof( buf ) );
	bits = atoi( buf );
	trap_Cvar_VariableStringBuffer( "mss_khz", buf, sizeof( buf ) );
	khz = atoi( buf );
	trap_Cvar_VariableStringBuffer( "mss_stereo", buf, sizeof( buf ) );
	stereo = atoi( buf );

	s = va( "CPU: ^3%%%i ^73D provider: ^3%s ^7bits: ^3%i ^7kHz: ^3%i ^7chan: ^3%i",
			cpu, provider, bits, khz, ( stereo != 0 ) + 1 );
	CG_DrawStringExt( 2, 82, s, colorWhite, qfalse, qtrue, 8, 16, 0, qfalse );

	y = 98;
	for ( i = 0; i < count; i++ ) {
		if ( !chans[i].name ) {
			s = va( "%2i", i );
		} else {
			s = va( "%2i %-50s vol:^3%04.2f ^7rvol:^3%04.2f ^7pit:^3%04.2f ^7hz:^3%5i",
					i, chans[i].name, chans[i].vol, chans[i].rvol, chans[i].pit, chans[i].hz );
		}
		CG_DrawStringExt( 2, y, s, colorWhite, qfalse, qtrue, 8, 16, 0, qfalse );
		y += 16;
	}
}

/*
==============
CG_DrawGameMessages

The console's notify lines, under the compass
==============
*/
static void CG_DrawGameMessages( void ) {
	float x, y;
	float alpha;
	float   *color;

	x = 6;
	y = 345.0f - ( cg_hudCompassSize.value - 1.0f ) * 160.0f + 12.0f;

	if ( cg.showScores ) {
		color = CG_FadeColor( cg.scoreFadeTime, 100 );
		if ( !color ) {
			return;
		}
		alpha = cg_hudAlpha.value * color[3];
	} else {
		alpha = cg_hudAlpha.value;
	}

	trap_DrawNotifyLines( Q_ftol( x ), Q_ftol( y ), alpha, 2 );
}

/*
==============
CG_DrawBoldGameMessages
==============
*/
static void CG_DrawBoldGameMessages( void ) {
	float x, y;
	float alpha;
	float   *color;

	x = 320;
	y = 180;

	if ( cg.showScores ) {
		color = CG_FadeColor( cg.scoreFadeTime, 100 );
		if ( !color ) {
			return;
		}
		alpha = cg_hudAlpha.value * color[3];
	} else {
		alpha = cg_hudAlpha.value;
	}

	trap_DrawBoldMessages( Q_ftol( x ), Q_ftol( y ), alpha, 3 );
}

/*
==============
CG_DrawMiniConsole
==============
*/
static void CG_DrawMiniConsole( void ) {
	float x, y;
	float alpha;

	if ( con_minicon.integer < 0 ) {
		return;
	}
	if ( !cg_developer.integer && !con_minicon.integer ) {
		return;
	}

	x = 2;
	y = 4;
	alpha = cg_hudAlpha.value;
	trap_DrawMiniConsole( Q_ftol( x ), Q_ftol( y ), alpha );
}

/*
==============
CG_DrawSubtitles
==============
*/
static void CG_DrawSubtitles( void ) {
	float x, y;

	if ( !cg_subtitles.integer ) {
		return;
	}

	x = 135;
	y = 425;
	trap_DrawSubtitles( Q_ftol( x ), Q_ftol( y ), cg_hudAlpha.value, 2 );
}

/*
==============
CG_DrawPerformanceWarnings

StatMon's warning icons, two per row down the left side
==============
*/
static void CG_DrawPerformanceWarnings( void ) {
	int now;
	const statmonitor_t *warnings;
	int count;
	int i;
	float x, y;

	now = trap_Milliseconds();
	trap_GetStatsArray( &warnings, &count );

	x = 2;
	y = 200;

	for ( i = 0; i < count; i++ ) {
		if ( warnings[i].endtime >= now ) {
			CG_DrawPic( x, y, 32, 32, warnings[i].material );
		}
		x += 34;
		if ( x + 32 > 68 ) {
			x = 2;
			y += 34;
		}
	}
}

/*
==============
CG_DrawShader

cg_drawShader: describe the shader under the crosshair
==============
*/
static void CG_DrawShader( void ) {
	char header[64];
	char line1[0x1000];
	char line2[0x1000];

	if ( !trap_R_PickShader( cg.refdef.vieworg, cg.refdef.viewaxis[0],
								  header, line1, line2, sizeof( line1 ) ) ) {
		return;
	}

	CG_DrawSmallString( 8, 240, header, 1.0f );
	CG_DrawSmallString( 8, 256, line1, 1.0f );
	CG_DrawSmallString( 8, 272, line2, 1.0f );
}

/*
==============
CG_DrawDebugOverlays

Three mutually exclusive debug pages
==============
*/
static void CG_DrawDebugOverlays( void ) {
	if ( cg_drawSoundOverlay.integer ) {
		CG_DrawSoundOverlay();
	} else if ( cg_drawScriptUsage.integer ) {
		CG_DrawScriptUsage();
	} else if ( cg_drawShader.integer ) {
		CG_DrawShader();
	}
}

/*
==============
CG_UpdateCameraShake

Recompute one shake's weight for this frame
==============
*/
static qboolean CG_UpdateCameraShake( cameraShake_t *shake ) {
	int msec;
	float scale;
	float amplitude;

	msec = cg.time - shake->time;
	if ( msec < 0 || msec >= shake->length ) {
		return qfalse;
	}

	scale = 1.0f - (float)( VectorDistance( shake->src, cg.refdef.vieworg ) ) / shake->radius;
	amplitude = ( 1.0f - msec / shake->length ) * shake->scale;

	if ( scale >= 0 ) {
		shake->size = scale * amplitude;
	} else {
		shake->size = scale / amplitude;
	}
	shake->rumbleScale = amplitude;

	return qtrue;
}

/*
==============
CG_StartShakeCamera

Take the first free or expired slot; if all four are busy, replace the
weakest, and if this one is weaker than all of them, drop it
==============
*/
void CG_StartShakeCamera( float amplitude, int duration, const vec3_t origin, float radius ) {
	cameraShake_t shake;
	int i;
	float weakest;
	int time;

	if ( amplitude <= 0 ) {
		return;
	}

	time = cg.time;
	shake.time = time;
	shake.scale = amplitude;
	shake.length = duration;
	VectorCopy( origin, shake.src );
	shake.radius = radius;

	CG_UpdateCameraShake( &shake );

	for ( i = 0; i < 4; i++ ) {
		if ( cg.cameraShake[i].time > time
			 || cg.cameraShake[i].time + cg.cameraShake[i].length
			 <= cg.time ) {
			memcpy( &cg.cameraShake[i], &shake, sizeof( shake ) );
			return;
		}
	}

	weakest = shake.size;
	if ( cg.cameraShake[0].size < weakest ) {
		i = 0;
		weakest = cg.cameraShake[0].size;
	}
	if ( cg.cameraShake[1].size < weakest ) {
		i = 1;
		weakest = cg.cameraShake[1].size;
	}
	if ( cg.cameraShake[2].size < weakest ) {
		i = 2;
		weakest = cg.cameraShake[2].size;
	}
	if ( cg.cameraShake[3].size < weakest ) {
		i = 3;
	} else if ( i == 4 ) {
		return;
	}

	memcpy( &cg.cameraShake[i], &shake, sizeof( shake ) );
}

/*
==============
CG_ShakeCamera

cg.cameraShakePhase is the sine phase and cg.rumbleScale an always-on floor
==============
*/
void CG_ShakeCamera( void ) {
	float weight, amplitude;
	float t;
	int i;

	amplitude = 0;
	weight = 0;
	t = cg.time / 600.0f;

	for ( i = 0; i < 4; i++ ) {
		if ( CG_UpdateCameraShake( &cg.cameraShake[i] )
			 && cg.cameraShake[i].size > weight ) {
			weight = cg.cameraShake[i].size;
			amplitude = cg.cameraShake[i].rumbleScale;
		}
	}

	if ( cg.rumbleScale > weight ) {
		weight = cg.rumbleScale;
		amplitude = cg.rumbleScale;
	}

	if ( weight <= 0 ) {
		cg.cameraShakePhase = crandom() * M_PI;
		return;
	}

	if ( weight > 1.0f ) {
		weight = 1.0f;
	}

	// up/down, left/right, roll
	cg.refdefViewAngles[PITCH] += (float)( sin( t * ( M_PI * 8 ) + cg.cameraShakePhase ) ) * weight * amplitude * 18.0f;
	cg.refdefViewAngles[YAW] += (float)( sin( t * ( M_PI * 15 ) + cg.cameraShakePhase ) ) * weight * amplitude * 16.0f;
	cg.refdefViewAngles[ROLL] += (float)( sin( t * ( M_PI * 12 ) + cg.cameraShakePhase ) ) * weight * amplitude * 10.0f;
}

/*
=================
CG_DrawGameScreenFade

Blacks out the view by cg.viewFade
=================
*/
static void CG_DrawGameScreenFade( void ) {
	vec4_t color;

	if ( cg.viewFade <= 0.0 ) {
		return;
	}
	if ( !cg.snap ) {
		return;
	}

	VectorClear( color );
	color[3] = cg.viewFade;
	CG_FillRect( 0, 0, 640, 480, color );
}

/*
=================
CG_DrawFriendOverlay

The two line message the game puts up over the scene; the fade value tints
the first line from red through yellow to green
=================
*/
static void CG_DrawFriendOverlay( void ) {
	const char *text;
	float fade;
	vec4_t color;

	text = CG_ConfigString( CS_FRIENDOVERLAY_TEXT );
	if ( !text || !text[0] || !stricmp( text, "none" ) ) {
		return;
	}

	fade = atof( CG_ConfigString( CS_FRIENDOVERLAY_FADE ) );
	color[3] = 1.0f;
	color[2] = 0;
	if ( fade > 0.5 ) {
		color[1] = 1.0f;
		color[0] = ( 1.0f - fade ) * 2;
	} else {
		color[0] = 1.0f;
		color[1] = fade * 2;
	}
	trap_R_Text_Paint( 345, 217, 0, 1.0f / 3.0f, color, text, 0, 0, 3 );

	text = CG_SafeTranslateString( CG_ConfigString( CS_FRIENDOVERLAY_STRING ) );
	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 0.7f;
	trap_R_Text_Paint( 345, 235, 0, 1.0f / 3.0f, color, text, 0, 0, 3 );
}

/*
=================
CG_DrawPaused
=================
*/
static void CG_DrawPaused( void ) {
	const char *text;
	vec4_t color;
	float x, y;

	if ( !cl_paused.integer || !cg_drawpaused.integer ) {
		return;
	}

	text = CG_SafeTranslateString( "CGAME_PAUSED" );
	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 1.0f;
	x = ( 640.0f - trap_R_Text_Width( text, 0, 0.5f, 0 ) ) * 0.5f;
	y = ( 480.0f - trap_R_Text_Height( 0, 0.5f ) ) * 0.5f;
	trap_R_Text_Paint( x, y, 0, 0.5f, color, text, 0, 0, 6 );
}

/*
=================
CG_Draw2D
=================
*/
static void CG_Draw2D( void ) {
	// if we are taking a levelshot for the menu, don't draw anything
	if ( cg.levelShot ) {
		return;
	}
	if ( cg.cubemapShot ) {
		return;
	}
	if ( cg.cameraMode ) {
		CG_DrawFlashFade();
		return;
	}
	if ( !cg_draw2D.integer ) {
		CG_DrawFlashFade();
		return;
	}
	CG_DrawFriendOverlay();
	CG_ScreenFade();
	CG_DrawFlashDamage();
	CG_DrawDamageDirectionIndicators();

	if ( cg.snap->ps.pm_type < PM_DEAD ) {
		CG_DrawCrosshair();
		CG_DrawFriendlyFire();
	}

	Menu_PaintAll();

	if ( cg.snap->ps.pm_type < PM_DEAD && cg_drawStatus.integer ) {
		CG_DrawTimedMenus();
		CG_DrawWeaponSelect();
		CG_DrawHudElems();
	}

	CG_DrawPerformanceWarnings();
	CG_DrawDebugOverlays();
	CG_DrawUpperRight();

	if ( !CG_DrawScoreboard() ) {
		CG_DrawCenterString();
	}

	CG_DrawGameMessages();
	CG_DrawBoldGameMessages();
	CG_DrawMiniConsole();
	CG_DrawSubtitles();
	CG_DrawFlashFade();
	CG_DrawPaused();
}

/*
=====================
CG_DrawSavedScreenBlend
=====================
*/
void CG_DrawSavedScreenBlend( void ) {
	CG_DrawShellShockSavedScreenBlend( cg.shellshock.parms, cg.shellshock.startTime,
									   cg.shellshock.duration );
}

/*
=====================
CG_DrawActive

Perform all drawing needed to completely fill the screen
=====================
*/
void CG_DrawActive( int stereoView ) {
	float separation;
	vec3_t baseOrg;

	// optionally draw the info screen instead
	if ( !cg.snap ) {
		CG_DrawInformation();
		return;
	}

	switch ( stereoView ) {
	case STEREO_CENTER:
		separation = 0;
		break;
	case STEREO_LEFT:
		separation = -cg_stereoSeparation.value * 0.5f;
		break;
	case STEREO_RIGHT:
		separation = cg_stereoSeparation.value * 0.5f;
		break;
	default:
		separation = 0;
		CG_Error( "CG_DrawActive: Undefined stereoView" );
		break;
	}

	// offset vieworg appropriately if we're doing stereo separation
	VectorCopy( cg.refdef.vieworg, baseOrg );
	if ( separation != 0 ) {
		VectorMA( cg.refdef.vieworg, -separation, cg.refdef.viewaxis[1], cg.refdef.vieworg );
	}

	cg.refdef.rdflags |= RDF_DRAWSKYBOX;
	if ( !cg_skybox.integer ) {
		cg.refdef.rdflags &= ~RDF_DRAWSKYBOX;
	}

	// draw 3D view
	trap_R_RenderScene( &cg.refdef );

	// restore original viewpoint if running stereo
	if ( separation != 0 ) {
		VectorCopy( baseOrg, cg.refdef.vieworg );
	}

	CG_DrawSavedScreenBlend();

	// clear around the rendered view if sized down
	CG_TileClear();

	// draw status bar and other floating elements
	CG_Draw2D();
}
