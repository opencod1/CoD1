// cg_newDraw_mp.c -- ownerdraw handlers for the menu-driven hud

#include <math.h>
#include <string.h>

#include "cg_local.h"
#include "../ui_mp/ui_shared.h"

int         BG_GetTotalAmmoReserve( const playerState_t *ps, int weapon );

#define TEAM_MAXOVERLAY 8

#define SCORE_NOT_PRESENT   -9999

// menudef.h ownerdraw ids
#define CG_PLAYER_HEALTH                4
#define CG_PLAYER_AMMO_VALUE            5
#define CG_PLAYER_AMMO_BACKDROP         6
#define CG_SELECTEDPLAYER_NAME          8
#define CG_SELECTEDPLAYER_LOCATION      9
#define CG_PLAYER_STANCE                20
#define CG_PLAYER_SCORE                 21
#define CG_BLUE_SCORE                   27
#define CG_RED_SCORE                    28
#define CG_PLAYER_LOCATION              33
#define CG_TEAM_COLOR                   34
#define CG_GAME_TYPE                    39
#define CG_SELECTEDPLAYER_HEALTH        41
#define CG_AREA_SYSTEMCHAT              46
#define CG_AREA_TEAMCHAT                47
#define CG_AREA_CHAT                    48
#define CG_KILLER                       50
#define CG_VOICE_NAME                   63
#define CG_1STPLACE                     67
#define CG_2NDPLACE                     68
#define CG_PLAYER_AMMOCLIP_VALUE        70
#define CG_CURSORHINT                   72
#define CG_AREA_WEAPON                  78
#define CG_AREA_HOLDABLE                79
#define CG_PLAYER_WEAPON_NAME           81
#define CG_PLAYER_WEAPON_NAME_BACK      82
#define CG_PLAYER_WEAPON_MODE_ICON      83
#define CG_PLAYER_COMPASS               84
#define CG_PLAYER_COMPASS_BACK          85
#define CG_PLAYER_COMPASS_POINTERS      86
#define CG_PLAYER_COMPASS_FRIENDLIES    88
#define CG_PLAYER_BAR_HEALTH            89
#define CG_PLAYER_BAR_HEALTH_TITLE      90
#define CG_MENU_SHADER                  91

// menudef.h ownerdrawflags
#define CG_SHOW_HEALTHCRITICAL          0x00000080
#define CG_SHOW_HEALTHOK                0x00004000
#define CG_SHOW_TEAMINFO                0x00008000
#define CG_SHOW_NOTEAMINFO              0x00010000
#define CG_SHOW_2DONLY                  0x10000000

// CG_SetPrintString types
#define SYSTEM_PRINT        0

int         sortedTeamPlayers[TEAM_MAXOVERLAY];
static char teamChat1[256];
int         numSortedTeamPlayers;
static char systemChat[256];
static char teamChat2[256];

// CG_DrawPlayerStance state
static int  stanceFlashTime = -1;
static int  stanceHintTime = -1;
static int  stanceLast = -1;
static int  proneBlockedTime = -1;

// CG_DrawPlayerBarHealth's trailing damage bar
static int      barHoldTime = 1;
static int      barLagHoldTime = 1;
static int      barLastClient = -1;
static float    barLagFrac;

// CG_GetTranslatedLocationString's return buffer
static char locationString[MAX_STRING_CHARS];

/*
================
CG_InitTeamChat
================
*/
void CG_InitTeamChat( void ) {
}

/*
================
CG_SetPrintString
================
*/
void CG_SetPrintString( int type, const char *p ) {
	if ( type == SYSTEM_PRINT ) {
		strcpy( systemChat, p );
	} else {
		strcpy( teamChat2, teamChat1 );
		strcpy( teamChat1, p );
	}
}

/*
================
CG_CheckOrderPending
================
*/
void CG_CheckOrderPending( void ) {
}

/*
================
CG_SetSelectedPlayerName
================
*/
static void CG_SetSelectedPlayerName( void ) {
	if ( cg_currentSelectedPlayer.integer >= 0 && cg_currentSelectedPlayer.integer < numSortedTeamPlayers ) {
		trap_Cvar_Set( "cg_selectedPlayer", va( "%d", sortedTeamPlayers[cg_currentSelectedPlayer.integer] ) );
	}
}

/*
================
CG_GetSelectedPlayer
================
*/
int CG_GetSelectedPlayer( void ) {
	if ( cg_currentSelectedPlayer.integer < 0 || cg_currentSelectedPlayer.integer >= numSortedTeamPlayers ) {
		cg_currentSelectedPlayer.integer = 0;
	}
	return cg_currentSelectedPlayer.integer;
}

/*
================
CG_SelectNextPlayer
================
*/
void CG_SelectNextPlayer( void ) {
	if ( cg_currentSelectedPlayer.integer >= 0 && cg_currentSelectedPlayer.integer < numSortedTeamPlayers ) {
		cg_currentSelectedPlayer.integer++;
	} else {
		cg_currentSelectedPlayer.integer = 0;
	}
	CG_SetSelectedPlayerName();
}

/*
================
CG_SelectPrevPlayer
================
*/
void CG_SelectPrevPlayer( void ) {
	if ( cg_currentSelectedPlayer.integer > 0 && cg_currentSelectedPlayer.integer < numSortedTeamPlayers ) {
		cg_currentSelectedPlayer.integer--;
	} else {
		cg_currentSelectedPlayer.integer = numSortedTeamPlayers;
	}
	CG_SetSelectedPlayerName();
}

/*
================
CG_DrawPlayerAmmoBackdrop

The plate behind the ammo counter, drawn while a weapon is held
================
*/
static void CG_DrawPlayerAmmoBackdrop( rectDef_t *rect, vec4_t color, qhandle_t shader ) {
	if ( cg.predictedPlayerState.weapon ) {
		trap_R_SetColor( color );
		CG_DrawPic( rect->x, rect->y, rect->w, rect->h, shader );
		trap_R_SetColor( NULL );
	}
}

/*
================
CG_DrawPlayerWeaponName

The selected weapon's name, right-aligned in the item's rect
================
*/
static void CG_DrawPlayerWeaponName( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	float       *fade;
	vec4_t      drawColor;
	weaponFileInfo_t *weapDef;
	weaponInfo_t *cgWeap;
	const char  *text;
	int         width;
	int         weap;

	fade = CG_FadeColor( cg.weaponSelectTime, 1800 );
	if ( !fade ) {
		return;
	}

	VectorCopy( color, drawColor );
	drawColor[3] = fade[3];

	weap = cg_weaponSelect.integer;
	if ( weap >= 0 && weap < BG_GetNumWeapons()
		 && Com_BitCheck( cg.predictedPlayerState.weapons, weap ) ) {
		weapDef = BG_GetInfoForWeapon( weap );
	} else {
		weapDef = cg.weaponInfo;
	}
	if ( !BG_GetWeaponForInfo( weapDef ) ) {
		return;
	}

	cgWeap = &cg_weapons[BG_GetWeaponForInfo( weapDef )];
	if ( weapDef->modeName[0] ) {
		text = va( "%s / %s", cgWeap->pszTranslatedDisplayName, cgWeap->pszTranslatedModename );
	} else {
		text = va( "%s", cgWeap->pszTranslatedDisplayName );
	}

	width = trap_R_Text_Width( text, font, scale, 0 );
	trap_R_Text_Paint( rect->x + rect->w - width - 28.0f, rect->y, font, scale,
					   drawColor, text, 0, 0, textStyle );
}

/*
================
CG_DrawPlayerWeaponNameBack

The plate behind the weapon name, sized to the text
================
*/
static void CG_DrawPlayerWeaponNameBack( rectDef_t *rect, int font, float scale, vec4_t color, qhandle_t shader ) {
	float       *fade;
	vec4_t      drawColor;
	weaponFileInfo_t *weapDef;
	weaponInfo_t *cgWeap;
	const char  *text;
	float       width, x;
	int         weap;

	fade = CG_FadeColor( cg.weaponSelectTime, 1800 );
	if ( !fade ) {
		return;
	}

	VectorCopy( color, drawColor );
	drawColor[3] = fade[3];

	weap = cg_weaponSelect.integer;
	if ( weap >= 0 && weap < BG_GetNumWeapons()
		 && Com_BitCheck( cg.predictedPlayerState.weapons, weap ) ) {
		weapDef = BG_GetInfoForWeapon( weap );
	} else {
		weapDef = cg.weaponInfo;
	}
	if ( !BG_GetWeaponForInfo( weapDef ) ) {
		return;
	}

	cgWeap = &cg_weapons[BG_GetWeaponForInfo( weapDef )];
	if ( weapDef->modeName[0] ) {
		text = va( "%s / %s", cgWeap->pszTranslatedDisplayName, cgWeap->pszTranslatedModename );
	} else {
		text = va( "%s", cgWeap->pszTranslatedDisplayName );
	}

	width = trap_R_Text_Width( text, font, scale, 0 ) + 36.0f;
	x = rect->x + rect->w - width;

	trap_R_SetColor( drawColor );
	CG_DrawPic( x, rect->y, width, rect->h, shader );
	trap_R_SetColor( NULL );
}

/*
================
CG_DrawPlayerWeaponModeIcon

The fire mode icon of the selected weapon
================
*/
static void CG_DrawPlayerWeaponModeIcon( rectDef_t *rect, vec4_t color ) {
	weaponFileInfo_t *weapDef;
	weaponInfo_t *weapon;
	int         weap;

	if ( !cg.predictedPlayerState.weapon && !CG_FadeColor( cg.weaponSelectTime, 1800 ) ) {
		return;
	}

	weap = cg_weaponSelect.integer;
	if ( weap >= 0 && weap < BG_GetNumWeapons()
		 && Com_BitCheck( cg.predictedPlayerState.weapons, weap ) ) {
		weapDef = BG_GetInfoForWeapon( weap );
	} else {
		weapDef = cg.weaponInfo;
	}
	if ( !BG_GetWeaponForInfo( weapDef ) ) {
		return;
	}

	weapon = &cg_weapons[BG_GetWeaponForInfo( weapDef )];
	if ( !weapon->modeIcon ) {
		return;
	}

	trap_R_SetColor( color );
	CG_DrawPic( rect->x, rect->y, rect->w, rect->h, weapon->modeIcon );
	trap_R_SetColor( NULL );
}

/*
================
CG_DrawPlayerStance

The stance icon, which flashes after a stance change, the key hints for the
other stances beside it, and the "prone blocked" flash in the middle of the
screen.

In the command tables the row is the hint being offered (jump / stand /
crouch / prone); the first bound command in the row is the one whose key is shown.
================
*/
#define STANCE_CMD( i, j )  (char *)( ( stanceLast & PMF_PRONE ) ? proneCmds[i][j] \
								: ( stanceLast & PMF_DUCKED ) ? duckCmds[i][j] : standCmds[i][j] )

static void CG_DrawPlayerStance( rectDef_t *rect, vec4_t color, int font, float scale, int textStyle ) {
	const char  *bind[4];
	char        *keyString;
	const char  *text;
	vec4_t      drawColor;
	qhandle_t   shader;
	float       xBase, y;
	float       halfWidth, timeLeft;
	float       textHeight;
	int         count;
	int         i, j;

	if ( !cg_hudStanceHintPrints.integer ) {
		stanceHintTime = -1;
	} else if ( stanceHintTime > cg.time
				|| stanceLast != ( cg.predictedPlayerState.pm_flags & ( PMF_PRONE | PMF_DUCKED ) ) ) {
		stanceHintTime = cg.time;
	}

	xBase = ( cg_hudCompassSize.value - 1.0f ) * 160.0f * 0.7f + rect->x;
	stanceLast = cg.predictedPlayerState.pm_flags & ( PMF_PRONE | PMF_DUCKED );
	VectorCopy( color, drawColor );

	if ( cg.predictedPlayerState.pm_flags & PMF_PRONE_BLOCKED ) {
		if ( proneBlockedTime < cg.time ) {
			proneBlockedTime = cg.time + 1500;
		}
	}
	if ( proneBlockedTime > cg.time ) {
		text = CG_SafeTranslateString( "CGAME_PRONE_BLOCKED" );
		halfWidth = trap_R_Text_Width( text, font, scale, 0 ) * 0.5f;
		timeLeft = proneBlockedTime - cg.time;
		drawColor[3] = fabs( (float)sin( DEG2RAD( 540.0f * ( timeLeft / 1500.0f ) ) ) );
		y = 270.0f;
		trap_R_Text_Paint( 320.0f - halfWidth, y, font, scale,
						   drawColor, text, 0, 0, textStyle );
	}

	if ( stanceHintTime + 3000 > cg.time ) {
		const char *standCmds[4][6] = {
			{ "+gostand", "+moveup", NULL },
			{ NULL },
			{ "gocrouch", "togglecrouch", "lowerstance", "+movedown", NULL },
			{ "goprone", "+prone", NULL }
		};
		const char *duckCmds[4][6] = {
			{ NULL },
			{ "+gostand", "raisestance", "+moveup", NULL },
			{ NULL },
			{ "goprone", "lowerstance", "toggleprone", "+prone", NULL }
		};
		const char *proneCmds[4][6] = {
			{ NULL },
			{ "+gostand", "toggleprone", NULL },
			{ "gocrouch", "togglecrouch", "raisestance", "+movedown", "+moveup", NULL },
			{ NULL }
		};
		const char *hintNames[4] = {
			"CGAME_STANCEHINT_JUMP",
			"CGAME_STANCEHINT_STAND",
			"CGAME_STANCEHINT_CROUCH",
			"CGAME_STANCEHINT_PRONE"
		};

		Controls_GetConfig();

		if ( stanceHintTime + 2000 > cg.time ) {
			drawColor[3] = 1.0f;
		} else {
			drawColor[3] = ( stanceHintTime - cg.time + 3000 ) / 1000.0f;
		}

		textHeight = trap_R_Text_Height( font, scale );

		count = 0;
		for ( i = 0; i < 4; i++ ) {
			bind[i] = NULL;
			for ( j = 0, keyString = STANCE_CMD( i, j ); j < 6; j++, keyString = STANCE_CMD( i, j ) ) {
				if ( !keyString ) {
					break;
				}
				if ( GetCommandHasBinding( keyString ) ) {
					bind[i] = keyString;
					count++;
					break;
				}
			}
		}

		y = rect->y + rect->h * 0.5f - 1.5f;
		switch ( count ) {
		case 1:
			y += textHeight * 0.5f;
			break;
		case 3:
			y -= ( textHeight * 0.5f + 1.5f );
			break;
		}

		for ( i = 0; i < 4; i++ ) {
			if ( bind[i] ) {
				GetKeyBindingLocalizedString( bind[i], &keyString );
				text = va( CG_SafeTranslateString( hintNames[i] ), keyString );
				trap_R_Text_Paint( xBase + rect->w, y, font, scale,
								   drawColor, text, 0, 0, textStyle );
				y = y + textHeight + 1.5f;
			}
		}
	}

	if ( stanceLast & PMF_PRONE ) {
		shader = cgs.media.hudStanceProne;
	} else if ( stanceLast & PMF_DUCKED ) {
		shader = cgs.media.hudStanceCrouch;
	} else {
		shader = cgs.media.hudStanceStand;
	}

	drawColor[3] = color[3];
	trap_R_SetColor( drawColor );
	CG_DrawPic( xBase, rect->y, rect->w, rect->h, shader );

	if ( stanceHintTime + 1000 > cg.time ) {
		drawColor[0] = Com_Clamp( 0, 1, cg_hudStanceFlash_r.value );
		drawColor[1] = Com_Clamp( 0, 1, cg_hudStanceFlash_g.value );
		drawColor[2] = Com_Clamp( 0, 1, cg_hudStanceFlash_b.value );
		drawColor[3] = ( ( stanceHintTime - cg.time + 1000 ) / 1000.0f ) * 0.8f;

		trap_R_SetColor( drawColor );
		CG_DrawPic( xBase, rect->y, rect->w, rect->h, cgs.media.hudStanceFlash );
	}

	trap_R_SetColor( NULL );
}

/*
================
CG_DrawPlayerCompass

The compass rose, scaled and moved up by cg_hudCompassSize
================
*/
static void CG_DrawPlayerCompass( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	float x, y, w, h;

	x = ( rect->x - -25.0f ) * cg_hudCompassSize.value - 25.0f;
	y = ( rect->y - 345.0f ) * cg_hudCompassSize.value + 345.0f
		- ( cg_hudCompassSize.value - 1.0f ) * 160.0f;
	w = cg_hudCompassSize.value * rect->w;
	h = cg_hudCompassSize.value * rect->h;

	CG_UpdateCompassOrientation();

	trap_R_SetColor( color );
	CG_DrawRotatedPic( x, y, w, h, cg.compassYaw, shader );
	trap_R_SetColor( NULL );
}

/*
================
CG_DrawPlayerBarHealth

The health bar, tinted by how full it is, with a red trailing bar that
drains down after damage.  color is modified.
================
*/
static void CG_DrawPlayerBarHealth( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	playerState_t *ps;
	float frac;
	float fill;
	float x, y, w, h;

	ps = &cg.snap->ps;

	// missing or negative health gives an empty bar
	if ( !ps->stats[STAT_HEALTH] || !ps->stats[STAT_MAX_HEALTH] ) {
		frac = 0;
	} else {
		frac = (float)ps->stats[STAT_HEALTH] / ps->stats[STAT_MAX_HEALTH];
		if ( frac < 0 ) {
			frac = 0;
		} else if ( frac > 1 ) {
			frac = 1.0f;
		}
	}

	fill = frac;
	if ( fill > 0 ) {
		x = rect->x;
		y = rect->y;
		w = frac * rect->w;
		h = rect->h;
		CG_AdjustFrom640( &x, &y, &w, &h );
		if ( frac > 0.5f ) {
			color[0] = ( 1.0f - frac ) * color[0] * 2;
			color[2] = ( 1.0f - frac ) * color[2] * 2;
		} else {
			color[1] = ( frac + 0.2f ) * color[1] + 0.3f;
		}
		trap_R_SetColor( color );
		trap_R_DrawStretchPic( x, y, w, h, 0, 0, frac, 1.0f, shader );
	}

	// the trailing bar that drains down to the new value after damage
	if ( barLastClient != ps->clientNum ) {
		barLastClient = ps->clientNum;
		barLagFrac = frac;
		barLagHoldTime = barHoldTime;
	} else if ( frac < barLagFrac ) {
		if ( barLagHoldTime ) {
			barLagHoldTime -= cg.frametime;
			if ( barLagHoldTime < 0 ) {
				barLagHoldTime = 0;
			}
		} else {
			barLagFrac -= cg.frametime * 0.0012f;
			if ( barLagFrac <= frac ) {
				barLagFrac = frac;
				barLagHoldTime = barHoldTime;
			}
		}
	} else {
		barLagFrac = frac;
		barLagHoldTime = barHoldTime;
	}

	if ( barLagFrac > frac ) {
		x = frac * rect->w + rect->x;
		y = rect->y;
		w = ( barLagFrac - frac ) * rect->w;
		h = rect->h;
		CG_AdjustFrom640( &x, &y, &w, &h );
		color[0] = 1.0f;
		color[1] = 0;
		color[2] = 0;
		trap_R_SetColor( color );
		trap_R_DrawStretchPic( x, y, w, h, frac, 0, barLagFrac, 1.0f, shader );
	}

	trap_R_SetColor( NULL );
}

/*
================
CG_DrawPlayerBarHealthTitle
================
*/
static void CG_DrawPlayerBarHealthTitle( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	const char *text;

	text = CG_SafeTranslateString( "CGAME_HEALTH" );
	trap_R_Text_Paint( rect->x, rect->y, font, scale, color, text, 0, 0, textStyle );
}

/*
================
CG_ServerShaderName

Copy out the name of a shader the server registered in CS_SHADERS
================
*/
qboolean CG_ServerShaderName( int index, char *buffer, int bufferSize ) {
	const char *s;

	if ( index <= 0 || index >= 128 ) {
		return qfalse;
	}

	s = CG_ConfigString( CS_SHADERS + index );
	if ( !s[0] ) {
		return qfalse;
	}
	if ( strlen( s ) >= bufferSize ) {
		return qfalse;
	}

	strcpy( buffer, s );
	return qtrue;
}

/*
================
CG_ObjectiveIcon

dir is 0 for level, 1 for an objective above the player and 2 for one below;
the suffix is appended to the server-supplied shader name, and the three
cgs.media handles are the fallback.
================
*/
static qhandle_t CG_ObjectiveIcon( int dir, int shaderIndex ) {
	const char *suffix[3] = { "", "_up", "_down" };
	char name[MAX_QPATH];

	if ( shaderIndex ) {
		if ( CG_ServerShaderName( shaderIndex, name, sizeof( name ) ) ) {
			Com_StripExtension( name, name );
			strcat( name, suffix[dir] );
			return trap_R_RegisterShaderNoMip( name, 5 );
		}
	}

	return ( &cgs.media.hudObjective )[dir];
}

// improve float consistency
#pragma optimize( "p", on )

/*
================
CG_DrawPlayerCompassPointers

The objective markers around the compass; the icons come from CG_ObjectiveIcon.
================
*/
static void CG_DrawPlayerCompassPointers( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	objective_t *obj;
	centity_t   *cent;
	vec4_t      drawColor;
	vec3_t      pos, dir;
	qhandle_t   icon;
	float       centerX, centerY;
	float       x, y, w, h, radius, dist, angle, t, frac;
	float       s, c;
	int         i;

	CG_UpdateCompPointerOrientation();

	centerX = ( cg_hudCompassSize.value * rect->w * 0.5f ) + rect->x;
	centerY = cg_hudCompassSize.value * rect->h * 0.5f + rect->y
			  - ( cg_hudCompassSize.value - 1.0f ) * 160.0f;

	if ( !bgs.clientinfo[cg.snap->ps.clientNum].infoValid ) {
		return;
	}

	for ( i = 0; i < 16; i++ ) {
		obj = &cg.snap->ps.objective[i];
		if ( obj->state != 4 ) {
			continue;
		}

		if ( obj->entNum != ENTITYNUM_NONE ) {
			cent = &cg_entities[obj->entNum];
			VectorCopy( cent->lerpOrigin, pos );
		} else {
			VectorCopy( obj->origin, pos );
		}
		VectorSubtract( pos, cg.refdef.vieworg, dir );

		angle = AngleNormalize360( vectoyaw( dir ) - cg.compPointerYaw );
		dist = VectorLength2D( dir );

		VectorCopy( color, drawColor );

		if ( dist <= cg_hudCompassMaxRange.value ) {
			drawColor[3] = 1.0f;
		} else if ( dist >= cg_hudObjectiveMaxRange.value ) {
			drawColor[3] = cg_hudObjectiveMinAlpha.value;
		} else {
			t = 0;
			if ( cg_hudObjectiveMaxRange.value - cg_hudCompassMaxRange.value != 0 ) {
				t = ( dist - cg_hudCompassMaxRange.value )
					/ ( cg_hudObjectiveMaxRange.value - cg_hudCompassMaxRange.value );
			}
			drawColor[3] = 1.0f - ( 1.0f - cg_hudObjectiveMinAlpha.value ) * t;
		}

		if ( dist <= cg_hudCompassMinRange.value ) {
			radius = cg_hudCompassMinRadius.value;
		} else if ( dist >= cg_hudCompassMaxRange.value ) {
			radius = 1.0f;
		} else {
			frac = 0;
			if ( cg_hudCompassMaxRange.value - cg_hudCompassMinRange.value != 0 ) {
				frac = ( cg_hudCompassMaxRange.value - dist )
					/ ( cg_hudCompassMaxRange.value - cg_hudCompassMinRange.value );
			}
			radius = 1.0f - ( 1.0f - cg_hudCompassMinRadius.value ) * frac;
		}
		radius = cg_hudCompassSize.value * radius * 43.75;

		SinCos( DEG2RAD( angle ), &s, &c );

		w = cg_hudCompassSize.value * 20.0f;
		h = cg_hudCompassSize.value * 20.0f;
		x = centerX - w * 0.5f - s * radius;
		y = centerY - h * 0.5f - c * radius;

		if ( dir[2] > cg_hudObjectiveMaxHeight.value ) {
			icon = CG_ObjectiveIcon( 1, obj->icon );
		} else if ( dir[2] < cg_hudObjectiveMinHeight.value ) {
			icon = CG_ObjectiveIcon( 2, obj->icon );
		} else {
			icon = CG_ObjectiveIcon( 0, obj->icon );
		}

		trap_R_SetColor( drawColor );
		CG_DrawPic( x, y, w, h, icon );
	}

	trap_R_SetColor( NULL );
}

#pragma optimize( "p", off )

/*
================
CG_DrawPlayerCompassBack

The fixed plate behind the compass rose
================
*/
static void CG_DrawPlayerCompassBack( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	float x, y, w, h;

	x = ( rect->x - -25.0f ) * cg_hudCompassSize.value - 25.0f;
	y = ( rect->y - 345.0f ) * cg_hudCompassSize.value + 345.0f
		- ( cg_hudCompassSize.value - 1.0f ) * 160.0f;
	w = cg_hudCompassSize.value * rect->w;
	h = cg_hudCompassSize.value * rect->h;
	CG_AdjustFrom640( &x, &y, &w, &h );

	trap_R_SetColor( color );
	trap_R_DrawStretchPic( x, y, w, h, 0, 0, 1.0f, 1.0f, shader );
	trap_R_SetColor( NULL );
}

/*
==============
CG_DrawCursorHints

  cg_cursorHints.integer ==
	0:	no hints
	1:	sin size pulse
	2:	one way size pulse
	3:	alpha pulse
	4+:	static image

  cg.cursorHintIcon selects both the icon and the message: a weapon or ammo
  pickup, else cg.cursorHintString, else the health pickup.
==============
*/
static void CG_DrawCursorhint( rectDef_t *rect, int font, float scale, int textStyle ) {
	float       *fade;
	qhandle_t   shader;
	weaponFileInfo_t *weapDef;
	weaponInfo_t *wi;
	const char  *s;
	const char  *text;
	char        *keyString;
	char        buffer[MAX_STRING_CHARS];
	char        lower[MAX_STRING_CHARS];
	float       widthScale, heightScale, xOfs, yOfs, grow, halfGrow;
	float       w, h;
	int         weapon, slot;
	float       width, height;
	char        *p;
	int         n;

	widthScale = 1.0f;
	heightScale = 1.0f;
	xOfs = 0;
	yOfs = 0;

	if ( !cg_cursorHints.integer ) {
		return;
	}

	CG_CheckForCursorHints();

	shader = cgs.media.hintShaders[cg.cursorHintIcon];
	if ( cg.cursorHintIcon >= 0 && cg.cursorHintIcon <= 1 ) {
		return;
	}
	if ( !shader ) {
		return;
	}

	fade = CG_FadeColor( cg.cursorHintTime, cg.cursorHintFade );
	if ( !fade ) {
		trap_R_SetColor( NULL );
		cg.cursorHintIcon = 0;
		return;
	}

	if ( cg_cursorHints.integer == 3 ) {
		fade[3] = ( (float)sin( cg.time / 150.0f ) + 1.0f ) * fade[3] * 0.5f;
	}
	if ( cg_cursorHints.integer >= 3 ) {
		halfGrow = 0;
		grow = 0;
	} else {
		if ( cg_cursorHints.integer == 2 ) {
			grow = ( cg.cursorHintTime % 1000 ) / 100.0f;
		} else {
			grow = ( ( (float)sin( cg.time / 150.0f ) + 1.0f ) * 0.5f ) * 10.0f;
		}
		halfGrow = grow * 0.5f;
	}

	if ( cg.cursorHintIcon >= HINT_WEAPON_FIRST && cg.cursorHintIcon <= HINT_WEAPON_LAST ) {
		weapon = cg.cursorHintIcon - ( HINT_WEAPON_FIRST - 1 );
		weapDef = BG_GetInfoForWeapon( weapon );
		wi = &cg_weapons[weapon];

		if ( weapDef->wideListIcon ) {
			widthScale = 2.0f;
			xOfs = rect->w * -0.5f;
		}

		if ( !BG_GetEmptySlotForWeapon( &cg.predictedPlayerState, weapon ) ) {
			Controls_GetConfig();
			GetKeyBindingLocalizedString( "+activate", &keyString );

			slot = weapDef->weaponSlot;
			if ( BG_GetInfoForWeapon( cg.predictedPlayerState.weapon )->weaponSlot == slot ) {
				if ( cg.predictedPlayerState.weapon == weapon ) {
					return;
				}
				text = va( "%s %s %s %s",
						   va( CG_SafeTranslateString( "CGAME_SWAPWEAPONS" ), keyString ),
						   cg_weapons[ cg.predictedPlayerState.weapon ].pszTranslatedDisplayName,
						   CG_SafeTranslateString( "CGAME_FOR" ),
						   wi->pszTranslatedDisplayName );
			} else {
				if ( cg.predictedPlayerState.weaponslots[slot] == weapon ) {
					return;
				}
				text = va( "%s %s %s %s",
						   va( CG_SafeTranslateString( "CGAME_SWAPWEAPONS" ), keyString ),
						   cg_weapons[ cg.predictedPlayerState.weaponslots[weapDef->weaponSlot] ].pszTranslatedDisplayName,
						   CG_SafeTranslateString( "CGAME_FOR" ),
						   wi->pszTranslatedDisplayName );
			}
		} else {
			s = CG_SafeTranslateString( "CGAME_PICKUPNEWWEAPON" );
			p = strstr( s, "[%s]" );
			if ( p && *p ) {
				Controls_GetConfig();
				GetKeyBindingLocalizedString( "+activate", &keyString );
				p++;
				strncpy( buffer, s, p - s );
				buffer[p - s] = '\0';
				strcat( buffer, keyString );
				strcat( buffer, p + 2 );
			} else {
				strcpy( buffer, s );
			}
			text = va( buffer, wi->pszTranslatedDisplayName );
		}

		width = trap_R_Text_Width( text, font, scale, 0 );
		height = trap_R_Text_Height( font, scale );
		trap_R_Text_Paint( rect->x + ( rect->w - width ) * 0.5f, rect->y - height,
						   font, scale, fade, text, 0, 0, textStyle );

	} else if ( cg.cursorHintIcon >= HINT_AMMO_FIRST && cg.cursorHintIcon <= HINT_AMMO_LAST ) {
		wi = &cg_weapons[cg.cursorHintIcon - ( HINT_AMMO_FIRST - 1 )];

		s = CG_SafeTranslateString( "CGAME_PICKUPAMMO" );
		p = strstr( s, "[%s]" );
		if ( p && *p ) {
			Controls_GetConfig();
			GetKeyBindingLocalizedString( "+activate", &keyString );
			p++;
			strncpy( buffer, s, p - s );
			buffer[p - s] = '\0';
			strcat( buffer, keyString );
			strcat( buffer, p + 2 );
		} else {
			strcpy( buffer, s );
		}
		text = va( buffer, wi->pszTranslatedDisplayName );

		width = trap_R_Text_Width( text, font, scale, 0 );
		height = trap_R_Text_Height( font, scale );
		trap_R_Text_Paint( rect->x + ( rect->w - width ) * 0.5f, rect->y - height,
						   font, scale, fade, text, 0, 0, textStyle );

	} else if ( cg.cursorHintString >= 0 ) {
		s = CG_ConfigString( CS_HINTSTRINGS + cg.cursorHintString );
		if ( s && s[0] ) {
			// look for the "[%s]" in a lower case copy, so it is found in any case
			s = CG_TranslateMessage( s, "Hint String" );
			strcpy( lower, s );
			Q_strlwr( lower );

			p = strstr( lower, "[%s]" );
			if ( p ) {
				n = p - lower;
				strncpy( lower, s, n + 1 );
				lower[n + 1] = '\0';
				n += 3;
				Controls_GetConfig();
				if ( !GetKeyBindingLocalizedString( "+activate", &keyString ) ) {
					text = CG_SafeTranslateString( "KEY_USE" );
				} else {
					text = keyString;
				}
				strcat( lower, text );
				strcat( lower, s + n );
				text = lower;
			} else {
				text = s;
			}

			width = trap_R_Text_Width( text, font, scale, 0 );
			height = trap_R_Text_Height( font, scale );
			trap_R_Text_Paint( rect->x + ( rect->w - width ) * 0.5f, ( rect->y - height ),
							   font, scale, fade, text, 0, 0, textStyle );
		}

	} else if ( cg.cursorHintIcon == HINT_HEALTH ) {
		Controls_GetConfig();
		GetKeyBindingLocalizedString( "+activate", &keyString );
		text = va( CG_SafeTranslateString( "CGAME_PICKUPHEALTH" ), keyString );

		width = trap_R_Text_Width( text, font, scale, 0 );
		height = trap_R_Text_Height( font, scale );
		trap_R_Text_Paint( rect->x + ( rect->w - width ) * 0.5f, rect->y - height,
						   font, scale, fade, text, 0, 0, textStyle );
	}

	trap_R_SetColor( fade );
	w = rect->w * widthScale;
	h = rect->h * heightScale;
	CG_DrawPic( rect->x - halfGrow + xOfs, rect->y - halfGrow + yOfs,
				w + grow, h + grow, shader );
	trap_R_SetColor( NULL );

	if ( cg.cursorHintValue ) {
		fade[0] = 0;
		fade[1] = 0;
		fade[2] = 1.0f;
		fade[3] = 0.5f;
		CG_FilledBar( rect->x, rect->y + rect->h + 4.0f, rect->w, 8.0f,
					  fade, NULL, NULL, cg.cursorHintValue * ( 1.0f / 255 ), 0 );
	}
}

/*
==============
CG_DrawPlayerAmmoValue
	0 - ammo
	1 - clip

	both draw "clip | reserve", or whichever of the two the weapon has
==============
*/
static void CG_DrawPlayerAmmoValue( rectDef_t *rect, int font, float scale, vec4_t color,
									qhandle_t shader, int textStyle, int type ) {
	centity_t   *cent;
	weaponFileInfo_t *weapDef;
	const char  *clipText;
	const char  *ammoText;
	int         weapon, clip, reserve;
	qboolean    showClip, showAmmo;
	float       x;

	clipText = NULL;
	ammoText = NULL;

	if ( !cg.predictedPlayerState.weapon ) {
		return;
	}

	cent = &cg_entities[cg.snap->ps.clientNum];

	if ( ( cg.snap->ps.pm_flags & PMF_INWORLD )
		 && cg_weaponSelect.integer >= 0 && cg_weaponSelect.integer < BG_GetNumWeapons() ) {
		weapon = cg_weaponSelect.integer;
	} else {
		weapon = cent->currentState.weapon;
	}
	if ( !weapon ) {
		return;
	}

	showAmmo = qtrue;
	showClip = qtrue;

	reserve = BG_GetTotalAmmoReserve( &cg.predictedPlayerState, weapon );
	if ( BG_WeaponIsClipOnly( weapon ) ) {
		clip = -1;
	} else {
		clip = cg.predictedPlayerState.ammoclip[BG_ClipForWeapon( weapon )];
	}
	if ( clip < 0 ) {
		showClip = qfalse;
	}
	if ( clip > 999 ) {
		clip = 999;
	}
	if ( reserve < 0 ) {
		showAmmo = qfalse;
	}
	if ( reserve > 999 ) {
		reserve = 999;
	}

	if ( showClip ) {
		clipText = va( "%2i", clip );
	}
	if ( showAmmo ) {
		ammoText = va( "%i", reserve );
	}

	if ( showClip && showAmmo ) {
		trap_R_Text_Paint( rect->x, rect->y, font, scale,
						   color, clipText, 0, 0, textStyle );

		x = rect->x + rect->w - trap_R_Text_Width( ammoText, font, scale, 0 );
		trap_R_Text_Paint( x, rect->y, font, scale, color, ammoText, 0, 0, textStyle );

		x = rect->x + ( rect->w - trap_R_Text_Width( "|", font, scale, 0 ) ) * 0.5f;
		trap_R_Text_Paint( x, rect->y, font, scale, color, "|", 0, 0, textStyle );
	} else if ( showClip ) {
		x = rect->x + ( rect->w - trap_R_Text_Width( clipText, font, scale, 0 ) ) * 0.5f;
		trap_R_Text_Paint( x, rect->y, font, scale, color, clipText, 0, 0, textStyle );
	} else if ( showAmmo ) {
		x = rect->x + ( rect->w - trap_R_Text_Width( ammoText, font, scale, 0 ) ) * 0.5f;
		trap_R_Text_Paint( x, rect->y, font, scale, color, ammoText, 0, 0, textStyle );
	}
}

/*
================
CG_DrawSelectedPlayerHealth
================
*/
static void CG_DrawSelectedPlayerHealth( rectDef_t *rect, int font, float scale, vec4_t color,
										 qhandle_t shader, int textStyle ) {
	clientInfo_t *ci;
	char         num[16];
	int          width;

	ci = &bgs.clientinfo[sortedTeamPlayers[CG_GetSelectedPlayer()]];
	if ( !ci->infoValid ) {
		return;
	}

	if ( shader ) {
		trap_R_SetColor( color );
		CG_DrawPic( rect->x, rect->y, rect->w, rect->h, shader );
		trap_R_SetColor( NULL );
	} else {
		Com_sprintf( num, sizeof( num ), "%i", ci->health );
		width = trap_R_Text_Width( num, font, scale, 0 );
		trap_R_Text_Paint( rect->x + ( rect->w - width ) * 0.5f, rect->y + rect->h,
						   font, scale, color, num, 0, 0, textStyle );
	}
}

/*
================
CG_DrawSelectedPlayerName
================
*/
static void CG_DrawSelectedPlayerName( rectDef_t *rect, int font, float scale, vec4_t color,
									   qboolean voice, int textStyle ) {
	clientInfo_t *ci;

	ci = &bgs.clientinfo[sortedTeamPlayers[CG_GetSelectedPlayer()]];
	if ( !ci->infoValid ) {
		return;
	}

	trap_R_Text_Paint( rect->x, rect->y + rect->h, font, scale,
					   color, ci->name, 0, 0, textStyle );
}

/*
================
CG_GetTranslatedLocationString

Translate a location configstring, flagging it if there is no translation
================
*/
const char *CG_GetTranslatedLocationString( int location ) {
	const char *s;
	const char *t;

	s = CG_ConfigString( CS_LOCATIONS + location );
	if ( !s || !s[0] ) {
		s = "CGAME_UNKNOWN";
	}

	t = trap_SE_TranslateReference( s );
	if ( t ) {
		return t;
	}

	if ( cl_languagewarnings.integer ) {
		if ( cl_languagewarningsaserrors.integer ) {
			Com_Error( ERR_LOCALIZATION, "Could not translate map location string \"%s\"", s );
		} else {
			Com_Printf( "^3WARNING: Could not translate map location string \"%s\"\n", s );
		}
		strcpy( locationString, "^1UNLOCALIZED(^7" );
		strcat( locationString, s );
		strcat( locationString, "^1)^7" );
		return locationString;
	}

	strcpy( locationString, s );
	return locationString;
}

/*
================
CG_DrawSelectedPlayerLocation
================
*/
static void CG_DrawSelectedPlayerLocation( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	clientInfo_t *ci;
	const char   *s;

	ci = &bgs.clientinfo[sortedTeamPlayers[CG_GetSelectedPlayer()]];
	if ( !ci->infoValid ) {
		return;
	}

	s = CG_GetTranslatedLocationString( ci->location );
	trap_R_Text_Paint( rect->x, rect->y + rect->h, font, scale,
					   color, s, 0, 0, textStyle );
}

/*
================
CG_DrawPlayerLocation
================
*/
static void CG_DrawPlayerLocation( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	clientInfo_t *ci;
	const char   *s;

	ci = &bgs.clientinfo[cg.snap->ps.clientNum];
	if ( !ci->infoValid ) {
		return;
	}

	s = CG_GetTranslatedLocationString( ci->location );
	trap_R_Text_Paint( rect->x, rect->y + rect->h, font, scale,
					   color, s, 0, 0, textStyle );
}

/*
================
CG_DrawPlayerHealth

When following another player, show that player's health
================
*/
static void CG_DrawPlayerHealth( rectDef_t *rect, float scale, vec4_t color, qhandle_t shader, int textStyle ) {
	playerState_t *ps;
	int value;

	ps = &cg.snap->ps;

	if ( ps->clientNum != cg.clientNum ) {
		if ( !bgs.clientinfo[ps->clientNum].infoValid ) {
			return;
		}
		value = bgs.clientinfo[ps->clientNum].health;
	} else {
		value = ps->stats[STAT_HEALTH];
	}

	// DHM - Nerve :: Don't show negative health
	if ( value < 0 ) {
		value = 0;
	}

	if ( shader ) {
		trap_R_SetColor( color );
		CG_DrawPic( rect->x, rect->y, rect->w, rect->h, shader );
		trap_R_SetColor( NULL );
	} else {
		trap_R_SetColor( color );
		CG_DrawField( rect->x, rect->y, 3, value, 20 * scale, 32 * scale, qtrue, qtrue );           // NERVE - SMF
	}
}

/*
================
CG_DrawRedScore
================
*/
static void CG_DrawRedScore( rectDef_t *rect, int font, float scale, vec4_t color,
							 qhandle_t shader, int textStyle ) {
	char num[16];
	int  width;

	if ( cgs.scores1 == SCORE_NOT_PRESENT ) {
		Com_sprintf( num, sizeof( num ), "-" );
	} else {
		Com_sprintf( num, sizeof( num ), "%i", cgs.scores1 );
	}
	width = trap_R_Text_Width( num, font, scale, 0 );
	trap_R_Text_Paint( rect->x + rect->w - width, rect->y + rect->h, font, scale,
					   color, num, 0, 0, textStyle );
}

/*
================
CG_DrawBlueScore
================
*/
static void CG_DrawBlueScore( rectDef_t *rect, int font, float scale, vec4_t color,
							  qhandle_t shader, int textStyle ) {
	char num[16];
	int  width;

	if ( cgs.scores2 == SCORE_NOT_PRESENT ) {
		Com_sprintf( num, sizeof( num ), "-" );
	} else {
		Com_sprintf( num, sizeof( num ), "%i", cgs.scores2 );
	}
	width = trap_R_Text_Width( num, font, scale, 0 );
	trap_R_Text_Paint( rect->x + rect->w - width, rect->y + rect->h, font, scale,
					   color, num, 0, 0, textStyle );
}

/*
================
CG_DrawTeamColor
================
*/
static void CG_DrawTeamColor( rectDef_t *rect, vec4_t color ) {
	int client;

	client = cg.snap->ps.clientNum;
	if ( !bgs.clientinfo[client].infoValid ) {
		return;
	}

	CG_DrawTeamBackground( rect->x, rect->y, rect->w, rect->h,
						   color[3], bgs.clientinfo[client].team );
}

/*
================
CG_DrawAreaHoldable
CG_DrawAreaWeapons
================
*/
static void CG_DrawAreaHoldable( rectDef_t *rect, int align, float spacing, float scale, vec4_t color ) {
}

static void CG_DrawAreaWeapons( rectDef_t *rect, int align, float spacing, float scale, vec4_t color ) {
}

/*
================
CG_GetValue

cgDC.getValue
================
*/
float CG_GetValue( int ownerDraw, int type ) {
	centity_t     *cent;
	playerState_t *ps;
	int           client;
	int           weapon;
	clientInfo_t  *ci;

	ps = &cg.snap->ps;
	cent = &cg_entities[cg.snap->ps.clientNum];

	switch ( ownerDraw ) {
	case CG_SELECTEDPLAYER_HEALTH:
		ci = &bgs.clientinfo[sortedTeamPlayers[CG_GetSelectedPlayer()]];
		if ( !ci->infoValid ) {
			return ci->health;
		}
		break;

	case CG_PLAYER_AMMO_VALUE:
		if ( cent->currentState.weapon ) {
			if ( type == 1 ) {  // RANGETYPE_RELATIVE
				weapon = BG_AmmoForWeapon( cent->currentState.weapon );
				return (float)ps->ammo[weapon] / BG_GetAmmoTypeMax( weapon );
			}
			return ps->ammo[BG_AmmoForWeapon( cent->currentState.weapon )];
		}
		break;

	case CG_PLAYER_AMMOCLIP_VALUE:
		if ( cent->currentState.weapon ) {
			if ( type == 1 ) {  // RANGETYPE_RELATIVE
				weapon = BG_ClipForWeapon( cent->currentState.weapon );
				return (float)ps->ammoclip[weapon] / BG_GetAmmoClipSize( weapon );
			}
			return ps->ammoclip[BG_ClipForWeapon( cent->currentState.weapon )];
		}
		break;

	case CG_PLAYER_SCORE:
		client = ps->clientNum;
		if ( !bgs.clientinfo[client].infoValid ) {
			return 0;
		}
		return bgs.clientinfo[client].score;

	case CG_PLAYER_HEALTH:
		client = ps->clientNum;
		if ( !bgs.clientinfo[client].infoValid ) {
			return 0;
		}
		return bgs.clientinfo[client].health;

	case CG_RED_SCORE:
		return cgs.scores1;

	case CG_BLUE_SCORE:
		return cgs.scores2;
	}

	return -1;
}

/*
================
CG_OwnerDrawVisible

cgDC.ownerDrawVisible
================
*/
// THINKABOUTME: should these be exclusive or inclusive..
//
qboolean CG_OwnerDrawVisible( int flags ) {
	if ( flags & CG_SHOW_TEAMINFO ) {
		return ( cg_currentSelectedPlayer.integer == numSortedTeamPlayers );
	}

	if ( flags & CG_SHOW_NOTEAMINFO ) {
		return !( cg_currentSelectedPlayer.integer == numSortedTeamPlayers );
	}

	if ( flags & CG_SHOW_HEALTHCRITICAL ) {
		if ( cg.snap->ps.stats[STAT_HEALTH] < 25 ) {
			return qtrue;
		}
	}

	if ( flags & CG_SHOW_HEALTHOK ) {
		if ( cg.snap->ps.stats[STAT_HEALTH] > 25 ) {
			return qtrue;
		}
	}

	if ( flags & CG_SHOW_2DONLY ) {
		return qfalse;
	}

	return qfalse;
}

/*
================
CG_DrawAreaSystemChat
================
*/
static void CG_DrawAreaSystemChat( rectDef_t *rect, int font, float scale, vec4_t color, qhandle_t shader ) {
	trap_R_Text_Paint( rect->x, rect->y + rect->h, font, scale,
					   color, systemChat, 0, 0, 0 );
}

/*
================
CG_DrawAreaTeamChat
================
*/
static void CG_DrawAreaTeamChat( rectDef_t *rect, int font, float scale, vec4_t color, qhandle_t shader ) {
	trap_R_Text_Paint( rect->x, rect->y + rect->h, font, scale,
					   color, teamChat1, 0, 0, 0 );
}

/*
================
CG_DrawAreaChat
================
*/
static void CG_DrawAreaChat( rectDef_t *rect, int font, float scale, vec4_t color, qhandle_t shader ) {
	trap_R_Text_Paint( rect->x, rect->y + rect->h, font, scale,
					   color, teamChat2, 0, 0, 0 );
}

/*
================
CG_GetKillerText
================
*/
const char *CG_GetKillerText( void ) {
	const char *s = "";

	if ( cg.killerName[0] ) {
		s = va( "Fragged by %s", cg.killerName );
	}
	return s;
}

/*
================
CG_DrawKiller
================
*/
static void CG_DrawKiller( rectDef_t *rect, int font, float scale, vec4_t color,
						   qhandle_t shader, int textStyle ) {
	float x;

	// fragged by ... line
	if ( cg.killerName[0] ) {
		x = rect->x + rect->w * 0.5f;
		trap_R_Text_Paint( x - trap_R_Text_Width( CG_GetKillerText(), font, scale, 0 ) / 2,
						   rect->y + rect->h, font, scale,
						   color, CG_GetKillerText(), 0, 0, textStyle );
	}
}

/*
================
CG_Draw1stPlace
================
*/
static void CG_Draw1stPlace( rectDef_t *rect, int font, float scale, vec4_t color,
							 qhandle_t shader, int textStyle ) {
	if ( cgs.scores1 != SCORE_NOT_PRESENT ) {
		trap_R_Text_Paint( rect->x, rect->y, font, scale,
						   color, va( "%2i", cgs.scores1 ), 0, 0, textStyle );
	}
}

/*
================
CG_Draw2ndPlace
================
*/
static void CG_Draw2ndPlace( rectDef_t *rect, int font, float scale, vec4_t color,
							 qhandle_t shader, int textStyle ) {
	if ( cgs.scores2 != SCORE_NOT_PRESENT ) {
		trap_R_Text_Paint( rect->x, rect->y, font, scale,
						   color, va( "%2i", cgs.scores2 ), 0, 0, textStyle );
	}
}

/*
================
CG_GameTypeString
================
*/
const char *CG_GameTypeString( void ) {
	return cgs.gametype;
}

/*
================
CG_DrawGameType
================
*/
static void CG_DrawGameType( rectDef_t *rect, int font, float scale, vec4_t color,
							 qhandle_t shader, int textStyle ) {
	trap_R_Text_Paint( rect->x, rect->y + rect->h, font, scale,
					   color, CG_GameTypeString(), 0, 0, textStyle );
}

/*
================
CG_DrawMenuShader

The item's shader, stretched to its rect in screen space
================
*/
static void CG_DrawMenuShader( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	float x, y, w, h;

	x = rect->x;
	y = rect->y;
	w = rect->w;
	h = rect->h;
	CG_AdjustFrom640( &x, &y, &w, &h );
	trap_R_SetColor( color );
	trap_R_DrawStretchPic( x, y, w, h, 0, 0, 1.0f, 1.0f, shader );
	trap_R_SetColor( NULL );
}

/*
==============
CG_OwnerDraw

cgDC.ownerDrawItem
==============
*/
void CG_OwnerDraw( float x, float y, float w, float h, float text_x, float text_y,
				   int ownerDraw, int ownerDrawFlags, int align, float special,
				   int font, float scale, vec4_t color, qhandle_t shader, int textStyle ) {
	rectDef_t rect;

	if ( !cg_drawStatus.integer ) {
		return;
	}

	rect.x = x;
	rect.y = y;
	rect.w = w;
	rect.h = h;

	switch ( ownerDraw ) {
	case CG_PLAYER_AMMO_BACKDROP:
		CG_DrawPlayerAmmoBackdrop( &rect, color, shader );
		break;
	case CG_PLAYER_AMMO_VALUE:
		CG_DrawPlayerAmmoValue( &rect, font, scale, color, shader, textStyle, 0 );
		break;
	case CG_CURSORHINT:
		CG_DrawCursorhint( &rect, font, scale, textStyle );
		break;
	case CG_PLAYER_AMMOCLIP_VALUE:
		CG_DrawPlayerAmmoValue( &rect, font, scale, color, shader, textStyle, 1 );
		break;
	case CG_VOICE_NAME:
		CG_DrawSelectedPlayerName( &rect, font, scale, color, qtrue, textStyle );
		break;
	case CG_SELECTEDPLAYER_HEALTH:
		CG_DrawSelectedPlayerHealth( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_SELECTEDPLAYER_NAME:
		CG_DrawSelectedPlayerName( &rect, font, scale, color, qfalse, textStyle );
		break;
	case CG_SELECTEDPLAYER_LOCATION:
		CG_DrawSelectedPlayerLocation( &rect, font, scale, color, textStyle );
		break;
	case CG_PLAYER_STANCE:
		CG_DrawPlayerStance( &rect, color, font, scale, textStyle );
		break;
	case CG_PLAYER_HEALTH:
		CG_DrawPlayerHealth( &rect, scale, color, shader, textStyle );
		break;
	case CG_RED_SCORE:
		CG_DrawRedScore( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_BLUE_SCORE:
		CG_DrawBlueScore( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_PLAYER_LOCATION:
		CG_DrawPlayerLocation( &rect, font, scale, color, textStyle );
		break;
	case CG_TEAM_COLOR:
		CG_DrawTeamColor( &rect, color );
		break;
	case CG_AREA_SYSTEMCHAT:
		CG_DrawAreaSystemChat( &rect, font, scale, color, shader );
		break;
	case CG_AREA_TEAMCHAT:
		CG_DrawAreaTeamChat( &rect, font, scale, color, shader );
		break;
	case CG_AREA_CHAT:
		CG_DrawAreaChat( &rect, font, scale, color, shader );
		break;
	case CG_GAME_TYPE:
		CG_DrawGameType( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_KILLER:
		CG_DrawKiller( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_AREA_WEAPON:
		CG_DrawAreaWeapons( &rect, align, special, scale, color );
		break;
	case CG_AREA_HOLDABLE:
		CG_DrawAreaHoldable( &rect, align, special, scale, color );
		break;
	case CG_PLAYER_WEAPON_NAME:
		CG_DrawPlayerWeaponName( &rect, font, scale, color, textStyle );
		break;
	case CG_PLAYER_WEAPON_NAME_BACK:
		CG_DrawPlayerWeaponNameBack( &rect, font, scale, color, shader );
		break;
	case CG_PLAYER_WEAPON_MODE_ICON:
		CG_DrawPlayerWeaponModeIcon( &rect, color );
		break;
	case CG_PLAYER_COMPASS:
		CG_DrawPlayerCompass( &rect, shader, color );
		break;
	case CG_PLAYER_COMPASS_BACK:
		CG_DrawPlayerCompassBack( &rect, shader, color );
		break;
	case CG_PLAYER_COMPASS_POINTERS:
		CG_DrawPlayerCompassPointers( &rect, shader, color );
		break;
	case CG_PLAYER_BAR_HEALTH:
		CG_DrawPlayerBarHealth( &rect, shader, color );
		break;
	case CG_PLAYER_BAR_HEALTH_TITLE:
		CG_DrawPlayerBarHealthTitle( &rect, font, scale, color, textStyle );
		break;
	case CG_PLAYER_COMPASS_FRIENDLIES:
		CG_DrawCompassFriendlies( (float *)&rect, shader, color );
		break;
	case CG_1STPLACE:
		CG_Draw1stPlace( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_2NDPLACE:
		CG_Draw2ndPlace( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_MENU_SHADER:
		CG_DrawMenuShader( &rect, shader, color );
		break;
	default:
		break;
	}
}

/*
================
CG_MouseEvent
CG_EventHandling
CG_KeyEvent
================
*/
void CG_MouseEvent( int x, int y ) {
}

void CG_EventHandling( int type ) {
}

void CG_KeyEvent( int key, qboolean down ) {
}

/*
================
CG_KeyInterceptEvent

Scrolls the scoreboard, before the key reaches its binding
================
*/
qboolean CG_KeyInterceptEvent( int key, qboolean down ) {
	if ( down && CG_ScoreboardDisplayed() ) {
		if ( key == K_MWHEELUP || key == K_PGUP || key == K_KP_PGUP ) {
			CG_ScrollScoreboardUp();
			return qtrue;
		}

		if ( key == K_MWHEELDOWN || key == K_PGDN || key == K_KP_PGDN ) {
			CG_ScrollScoreboardDown();
			return qtrue;
		}
	}

	return qfalse;
}

/*
================
CG_ClientNumFromName
================
*/
int CG_ClientNumFromName( const char *p ) {
	int i;

	for ( i = 0; i < cgs.maxclients; i++ ) {
		if ( bgs.clientinfo[i].infoValid && Q_stricmp( bgs.clientinfo[i].name, p ) == 0 ) {
			return i;
		}
	}
	return -1;
}

/*
================
CG_ShowResponseHead
================
*/
void CG_ShowResponseHead( void ) {
	Menus_OpenByName( "voiceMenu" );
	trap_Cvar_Set( "cl_conXOffset", "72" );
	cg.voiceTime = cg.time;
}

/*
================
CG_RunMenuScript

cgDC.runScript
================
*/
void CG_RunMenuScript( char **args ) {
}

/*
================
CG_GetTeamColor

cgDC.getTeamColor
================
*/
void CG_GetTeamColor( vec4_t *color ) {
	int client;

	client = cg.snap->ps.clientNum;

	if ( bgs.clientinfo[client].infoValid ) {
		if ( bgs.clientinfo[client].team == TEAM_AXIS ) {
			( *color )[0] = 1.0f;
			( *color )[1] = 0;
			( *color )[2] = 0;
			( *color )[3] = .25f;
			return;
		}
		if ( bgs.clientinfo[client].team == TEAM_ALLIES ) {
			( *color )[0] = ( *color )[1] = 0;
			( *color )[2] = 1.0f;
			( *color )[3] = .25f;
			return;
		}
	}
	( *color )[0] = 0;
	( *color )[1] = .17f;
	( *color )[2] = 0;
	( *color )[3] = .25f;
}
