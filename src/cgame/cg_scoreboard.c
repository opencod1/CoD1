// cg_scoreboard.c -- draw the mission objectives on top of the game screen

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cg_local.h"

extern vec4_t colorWhite;

/*
=================
CG_DrawObjectives

The mission objective list: a checkbox and a line of text for every objective
in use, colored by its state
=================
*/
static void CG_DrawObjectives( const float *color, float alpha ) {
	int i;
	cg_objective_t *obj;
	const char *title;
	const char *text;
	qhandle_t checkbox;
	float *boxColor;
	float lineHeight;
	float x, y = 0, w, h;
	float textY;
	vec4_t shadowColor;
	vec4_t activeColor;
	vec4_t doneColor;
	vec4_t currentColor;
	vec4_t failedColor;

	VectorSet( shadowColor, 0, 0, 0 );
	VectorSet( activeColor, 0.6f, 0.6f, 0.6f );
	VectorSet( currentColor, 0.5f, 1.0f, 0.5f );
	VectorSet( doneColor, 0.35f, 0.35f, 0.35f );
	VectorSet( failedColor, 0.4f, 0.3f, 0.3f );
	shadowColor[3] = alpha;
	activeColor[3] = alpha;
	currentColor[3] = alpha;
	doneColor[3] = alpha;
	failedColor[3] = alpha;

	lineHeight = trap_R_Text_Height( 0, 0.28f );

	title = CG_SafeTranslateString( "CGAME_MISSIONOBJECTIVES" );
	w = trap_R_Text_Width( title, 0, 0.45f, 0 );
	CG_FillRect( 21.0f, 151.0f, w, 1.0f, shadowColor );
	CG_FillRect( 20.0f, 150.0f, w, 1.0f, color );
	trap_R_Text_Paint( 20.0f, 149.0f, 0, 0.45f, color, title, 0, 0, 3 );

	y = trap_R_Text_Height( 0, 0.45f ) + 154.0f;

	for ( i = 0; i < CS_OBJECTIVES_COUNT; i++ ) {
		obj = &cg.objectives[i];
		switch ( obj->state ) {
		case 1:
			checkbox = cgs.media.checkbox_clear;
			boxColor = activeColor;
			break;
		case 2:
			y += lineHeight + 4.0f;
			continue;
		case 3:
			checkbox = cgs.media.checkbox_checked;
			boxColor = doneColor;
			break;
		case 4:
			checkbox = cgs.media.checkbox_clear;
			boxColor = currentColor;
			break;
		case 5:
			checkbox = cgs.media.checkbox_fail;
			boxColor = failedColor;
			break;
		default:
			continue;
		}

		if ( checkbox ) {
			x = cgs.screenXScale * 6.0f;
			textY = ( y - 12.0f - 1.0f ) * cgs.screenYScale;
			w = cgs.screenXScale * 12.0f;
			h = cgs.screenYScale * 12.0f;
			trap_R_SetColor( boxColor );
			trap_R_DrawStretchPic( cg.refdef.x + x, cg.refdef.y + textY, w, h, 0, 0, 1, 1, checkbox );
			trap_R_SetColor( NULL );
		}

		text = trap_SE_LocalizeMessage( obj->string, "objective text" );
		textY = y - 2.0f;
		trap_R_Text_Paint( 20.0f, textY, 0, 0.28f, boxColor, text, 0, 0, 3 );
		y += lineHeight + 4.0f;
	}
}

/*
=================
CG_DrawScoreboard

Draw the objectives while the scores button is held; returns qfalse if nothing was drawn
=================
*/
qboolean CG_DrawScoreboard( void ) {
	float *fadeColor;
	float alpha;

	if ( cl_paused.integer && cg_drawpaused.integer ) {
		return qfalse;
	}
	if ( cg.predictedPlayerState.pm_type >= PM_DEAD ) {
		return qfalse;
	}
	if ( !cg.showScores ) {
		return qfalse;
	}

	fadeColor = CG_FadeColor( cg.scoreFadeTime, 100 );
	if ( !fadeColor ) {
		fadeColor = colorWhite;
		alpha = 1.0f;
	} else {
		alpha = 1.0f - fadeColor[3];
		fadeColor[3] = alpha;
	}
	CG_DrawObjectives( fadeColor, alpha );
	return qtrue;
}

/*
=================
CG_ParseObjectiveChange

A CS_OBJECTIVES configstring changed: "state", "str", "org" and "ring" keys
=================
*/
void CG_ParseObjectiveChange( int num ) {
	const char      *info;
	const char      *s;
	cg_objective_t  *obj;
	int oldState;
	int oldRing;

	info = CG_ConfigString( num );
	obj = &cg.objectives[ num - CS_OBJECTIVES ];

	if ( !info[0] ) {
		obj->state = 0;
	} else {
		oldState = obj->state;
		s = Info_ValueForKey( info, "state" );
		if ( !s[0] ) {
			obj->state = 0;
		} else {
			obj->state = atoi( s );
		}
		if ( oldState != 4 && obj->state == 4 ) {
			obj->changeTime = cg.time;
		}
	}

	if ( !obj->state ) {
		VectorClear( obj->origin );
		obj->string[0] = 0;
		obj->ring = 0;
		obj->changeTime = -1;
		return;
	}

	s = Info_ValueForKey( info, "str" );
	if ( !s[0] ) {
		obj->string[0] = 0;
	} else {
		Q_strncpyz( obj->string, s, sizeof( obj->string ) );
	}

	s = Info_ValueForKey( info, "org" );
	if ( !s[0] ) {
		VectorClear( obj->origin );
	} else {
		sscanf( s, "%f %f %f", &obj->origin[0], &obj->origin[1], &obj->origin[2] );
	}

	oldRing = obj->ring;
	s = Info_ValueForKey( info, "ring" );
	obj->ring = !s[0] ? 0 : atoi( s );
	if ( oldRing != obj->ring ) {
		obj->changeTime = cg.time;
	}
}
