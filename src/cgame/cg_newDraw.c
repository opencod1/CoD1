// cg_newDraw.c -- ownerdraw handlers for the menu-driven hud

#include <math.h>
#include <string.h>

#include "cg_local.h"
#include "../ui/ui_shared.h"

int         BG_GetTotalAmmoReserve( const playerState_t *ps, int weapon );

// menudef.h ownerdraw ids
#define CG_PLAYER_HEALTH                4
#define CG_PLAYER_AMMO_VALUE            5
#define CG_PLAYER_AMMO_BACKDROP         6
#define CG_PLAYER_STANCE                20
#define CG_KILLER                       50
#define CG_PLAYER_AMMOCLIP_VALUE        70
#define CG_CURSORHINT                   72
#define CG_PLAYER_BAR_HEALTH            79
#define CG_PLAYER_BAR_HEALTH_TITLE      80
#define CG_PLAYER_WEAPON_NAME           81
#define CG_PLAYER_WEAPON_NAME_BACK      82
#define CG_PLAYER_WEAPON_MODE_ICON      83
#define CG_PLAYER_COMPASS               84
#define CG_PLAYER_COMPASS_BACK          85
#define CG_PLAYER_COMPASS_POINTERS      86
#define CG_PLAYER_COMPASS_FRIENDLIES    88
#define CG_PLAYER_COMPASS_TANKS         89
#define CG_TANK_BODY                    90
#define CG_TANK_BARREL                  91
#define CG_MENU_SHADER                  92
#define CG_PLAYER_BAR_HEALTH_BACK       93

// menudef.h ownerdrawflags
#define CG_SHOW_HEALTHCRITICAL          0x00000080
#define CG_SHOW_HEALTHOK                0x00004000
#define CG_SHOW_2DONLY                  0x10000000

// CG_SetPrintString types
#define SYSTEM_PRINT        0

static char teamChat1[256];
static char systemChat[256];
static char teamChat2[256];

// CG_DrawPlayerStance state
static int  stanceHintTime = -1;
static int  stanceLast = -1;

// CG_DrawPlayerBarHealth's trailing damage bar
static int      barHoldTime = 1;
static int      barLagHoldTime = 1;
static float    barLagFrac;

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
CG_DrawPlayerAmmoBackdrop

The plate behind the ammo counter, drawn while a weapon is held
================
*/
static void CG_DrawPlayerAmmoBackdrop( rectDef_t *rect, vec4_t color, qhandle_t shader ) {
	weaponFileInfo_t *weapDef;
	int         weap;

	if ( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE ) {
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

	trap_R_SetColor( color );
	CG_DrawPic( rect->x, rect->y, rect->w, rect->h, shader );
	trap_R_SetColor( NULL );
}

/*
================
CG_DrawPlayerAmmoValue

"clip | reserve", or whichever of the two the weapon has
================
*/
static void CG_DrawPlayerAmmoValue( rectDef_t *rect, int font, float scale, vec4_t color,
									qhandle_t shader, int textStyle, int type ) {
	centity_t   *cent;
	const char  *clipText;
	const char  *ammoText;
	int         weapon, clip, reserve;
	qboolean    showClip, showAmmo;
	float       x;

	clipText = NULL;
	ammoText = NULL;

	if ( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE ) {
		return;
	}

	cent = &cg_entities[cg.snap->ps.clientNum];

	weapon = cg_weaponSelect.integer;
	if ( weapon < 0 || weapon >= BG_GetNumWeapons()
		 || !Com_BitCheck( cg.predictedPlayerState.weapons, weapon ) ) {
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

	if ( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE ) {
		return;
	}

	fade = CG_FadeColor( cg_weaponSelectTime.integer, 1800 );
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

	if ( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE ) {
		return;
	}

	fade = CG_FadeColor( cg_weaponSelectTime.integer, 1800 );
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

	if ( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE ) {
		return;
	}

	weap = cg_weaponSelect.integer;
	if ( weap >= 0 && weap < BG_GetNumWeapons()
		 && Com_BitCheck( cg.predictedPlayerState.weapons, weap ) ) {
		weapDef = BG_GetInfoForWeapon( weap );
	} else {
		weapDef = cg.weaponInfo;
	}
	if ( !BG_GetWeaponForInfo( weapDef ) && !CG_FadeColor( cg_weaponSelectTime.integer, 1800 ) ) {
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

#define STANCE_CMD( i, j )  (char *)( ( stanceLast & PMF_PRONE ) ? proneCmds[i][j] \
								: ( stanceLast & PMF_DUCKED ) ? duckCmds[i][j] : standCmds[i][j] )

static void CG_DrawPlayerStance( rectDef_t *rect, vec4_t color, int font, float scale, int textStyle ) {
	const char  *bind[4];
	char        *keyString;
	const char  *text;
	vec4_t      drawColor;
	qhandle_t   shader;
	float       xBase, y = 0;
	float       textHeight;
	int         count;
	int         i, j;

	if ( ( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE )
		 && !( cg.predictedPlayerState.eFlags & EF_VEHICLE_WEAPON ) ) {
		return;
	}

	if ( !cg_hudStanceHintPrints.integer ) {
		stanceHintTime = -1;
	} else if ( stanceHintTime > cg.time
				|| stanceLast != ( cg.predictedPlayerState.pm_flags & ( PMF_PRONE | PMF_DUCKED ) ) ) {
		stanceHintTime = cg.time;
	}

	xBase = ( cg_hudCompassSize.value - 1.0f ) * 160.0f * 0.7f + rect->x;
	stanceLast = cg.predictedPlayerState.pm_flags & ( PMF_PRONE | PMF_DUCKED );
	VectorCopy( color, drawColor );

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
	if ( frac < barLagFrac ) {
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
CG_DrawPlayerBarHealthBack

The plate behind the health bar
================
*/
static void CG_DrawPlayerBarHealthBack( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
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
CG_DrawPlayerCompassPointers

The current objectives around the compass: above, below or level with the
player, faded with distance, with rings pulsing out after an objective changes
================
*/
static void CG_DrawPlayerCompassPointers( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	cg_objective_t *obj;
	vec4_t      drawColor;
	vec3_t      dir;
	qhandle_t   icon;
	float       centerX, centerY;
	float       x, y, w, h, radius, dist, angle, height;
	float       s, c;
	float       t, period, frac, size;
	int         i, rings;

	CG_UpdateCompPointerOrientation();

	centerX = cg_hudCompassSize.value * rect->w * 0.5f + rect->x;
	centerY = ( cg_hudCompassSize.value * rect->h * 0.5f ) + rect->y
			  - ( cg_hudCompassSize.value - 1.0f ) * 160.0f;

	for ( i = 0; i < CS_OBJECTIVES_COUNT; i++ ) {
		obj = &cg.objectives[i];
		if ( obj->state != 4 ) {
			continue;
		}
		if ( obj->origin[0] == 0 && obj->origin[1] == 0 && obj->origin[2] == 0 ) {
			continue;
		}

		dir[0] = obj->origin[0] - cg.refdef.vieworg[0];
		dir[1] = obj->origin[1] - cg.refdef.vieworg[1];
		dir[2] = 0;
		height = obj->origin[2] - cg.refdef.vieworg[2];

		angle = AngleNormalize360( vectoyaw( dir ) - cg.compPointerYaw );
		dist = VectorLength2D( dir );

		// fade with distance
		VectorCopy( color, drawColor );
		drawColor[3] = dist;
		if ( dist > cg_hudObjectiveMaxRange.value ) {
			drawColor[3] = cg_hudObjectiveMaxRange.value;
		} else if ( dist < cg_hudCompassMaxRange.value ) {
			drawColor[3] = cg_hudCompassMaxRange.value;
		}
		if ( cg_hudObjectiveMaxRange.value - cg_hudCompassMaxRange.value != 0 ) {
			drawColor[3] -= cg_hudCompassMaxRange.value;
			drawColor[3] /= cg_hudObjectiveMaxRange.value - cg_hudCompassMaxRange.value;
			drawColor[3] = ( cg_hudObjectiveMinAlpha.value - 1.0f ) * drawColor[3] + 1.0f;
		} else {
			drawColor[3] = 0;
		}

		if ( dist > cg_hudCompassMaxRange.value ) {
			dist = cg_hudCompassMaxRange.value;
		} else if ( dist < cg_hudCompassMinRange.value ) {
			dist = cg_hudCompassMinRange.value;
		}
		if ( cg_hudCompassMaxRange.value - cg_hudCompassMinRange.value != 0 ) {
			radius = ( ( dist - cg_hudCompassMinRange.value ) / ( cg_hudCompassMaxRange.value - cg_hudCompassMinRange.value )
					   * ( 1.0f - cg_hudCompassMinRadius.value ) + cg_hudCompassMinRadius.value )
					 * cg_hudCompassSize.value * 43.75f;
		} else {
			radius = 0;
		}

		SinCos( DEG2RAD( angle ), &s, &c );

		w = cg_hudCompassSize.value * 32.0f;
		h = cg_hudCompassSize.value * 32.0f;
		x = centerX - ( w * 0.5f ) - s * radius;
		y = centerY - ( h * 0.5f ) - c * radius;

		if ( height > cg_hudObjectiveMaxHeight.value ) {
			icon = cgs.media.hudObjectiveUp;
		} else if ( height < cg_hudObjectiveMinHeight.value ) {
			icon = cgs.media.hudObjectiveDown;
		} else {
			icon = cgs.media.hudObjective;
		}

		trap_R_SetColor( drawColor );
		CG_DrawPic( x, y, w, h, icon );

		// rings pulse out from a changed objective
		if ( cg_hudObjectiveNumRings.integer <= 0 || cg_hudObjectiveRingTime.integer <= 0 ) {
			continue;
		}
		if ( obj->changeTime <= -1 || obj->changeTime + cg_hudObjectiveRingTime.integer <= cg.time ) {
			continue;
		}

		period = (float)cg_hudObjectiveRingTime.integer / (float)cg_hudObjectiveNumRings.integer;
		t = (float)( cg.time - obj->changeTime );
		rings = 0;
		while ( t > period ) {
			t -= period;
			rings++;
		}
		frac = t / period;
		drawColor[3] = frac > 0.5f ? 1.0f - ( frac - 0.5f ) * 2 : frac * 2;

		size = (float)cg_hudObjectiveRingSize.integer * frac;
		if ( rings ) {
			size *= 0.5f;
		}
		w = size * cg_hudCompassSize.value;
		h = size * cg_hudCompassSize.value;
		x = centerX - ( w * 0.5f ) - s * radius;
		y = centerY - ( h * 0.5f ) - c * radius;

		trap_R_SetColor( drawColor );
		CG_DrawPic( x, y, w, h, cgs.media.hudObjectiveRing );
	}

	trap_R_SetColor( NULL );
}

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
	if ( cg.cursorHintIcon >= 0 ) {
		if ( cg.cursorHintIcon <= 1 ) {
			return;
		}
		if ( cg.cursorHintIcon == HINT_EXIT ) {
			cg.exitStatsFade = 250;
			if ( !cg.exitStatsTime ) {
				cg.exitStatsTime = cg.time;
			}
		}
	}
	if ( !shader ) {
		return;
	}

	fade = CG_FadeColor( cg.cursorHintTime, cg.cursorHintFade );
	if ( !fade ) {
		trap_R_SetColor( NULL );
		cg.exitStatsTime = 0;
		cg.cursorHintIcon = 0;
		return;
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
		trap_R_Text_Paint( ( rect->x + ( rect->w - width ) * 0.5f ), ( rect->y - height ),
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
		trap_R_Text_Paint( ( rect->x + ( rect->w - width ) * 0.5f ), ( rect->y - height ),
						   font, scale, fade, text, 0, 0, textStyle );

	} else if ( cg.cursorHintString >= 0 ) {
		s = CG_ConfigString( CS_HINTSTRINGS + cg.cursorHintString );
		if ( s && s[0] ) {
			// look for the "[%s]" in a lower case copy, so it is found in any case
			s = trap_SE_LocalizeMessage( s, "Hint String" );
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
			trap_R_Text_Paint( ( rect->x + ( rect->w - width ) * 0.5f ), ( rect->y - height ),
							   font, scale, fade, text, 0, 0, textStyle );
		}

	} else if ( cg.cursorHintIcon == HINT_HEALTH ) {
		Controls_GetConfig();
		GetKeyBindingLocalizedString( "+activate", &keyString );
		text = va( CG_SafeTranslateString( "CGAME_PICKUPHEALTH" ), keyString );

		width = trap_R_Text_Width( text, font, scale, 0 );
		height = trap_R_Text_Height( font, scale );
		trap_R_Text_Paint( ( rect->x + ( rect->w - width ) * 0.5f ), ( rect->y - height ),
						   font, scale, fade, text, 0, 0, textStyle );
	}

	trap_R_SetColor( fade );
	w = rect->w * widthScale;
	h = rect->h * heightScale;
	CG_DrawPic( rect->x - halfGrow + xOfs, rect->y - halfGrow + yOfs,
				w + grow, h + grow, shader );
	trap_R_SetColor( NULL );

	if ( cg.cursorHintValue && !( cg.time - cg.cursorHintTime ) ) {
		fade[0] = 0;
		fade[1] = 0;
		fade[2] = 1.0f;
		fade[3] = 0.5f;
		CG_FilledBar( rect->x, rect->y + rect->h + 4.0f, rect->w, 8.0f,
					  fade, NULL, NULL, cg.cursorHintValue * ( 1.0f / 255 ), 0 );
	}
}

/*
================
CG_DrawPlayerHealth

The health percentage, or the shader when the item has one
================
*/
static void CG_DrawPlayerHealth( rectDef_t *rect, int font, float scale, vec4_t color, qhandle_t shader,
								 int textStyle ) {
	playerState_t *ps;
	int value;
	char num[16];

	ps = &cg.snap->ps;

	if ( ps->stats[STAT_HEALTH] && ps->stats[STAT_MAX_HEALTH] ) {
		value = 100 * ps->stats[STAT_HEALTH] / (float)ps->stats[STAT_MAX_HEALTH];
		if ( value < 1 ) {
			value = 1;
		} else if ( value > 100 ) {
			value = 100;
		}
	} else {
		value = 0;
	}

	if ( shader ) {
		trap_R_SetColor( color );
		CG_DrawPic( rect->x, rect->y, rect->w, rect->h, shader );
		trap_R_SetColor( NULL );
	} else {
		Com_sprintf( num, sizeof( num ), "%i", value );
		trap_R_Text_Paint( rect->x + ( rect->w - trap_R_Text_Width( num, font, scale, 0 ) ) * 0.5f,
						   rect->y + rect->h, font, scale, color, num, 0, 0, textStyle );
	}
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
	int           weapon;

	ps = &cg.snap->ps;
	cent = &cg_entities[cg.snap->ps.clientNum];

	switch ( ownerDraw ) {
	case CG_PLAYER_HEALTH:
		return ps->stats[STAT_HEALTH];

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
	}

	return -1;
}

/*
================
CG_OwnerDrawVisible

cgDC.ownerDrawVisible
================
*/
qboolean CG_OwnerDrawVisible( int flags ) {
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
CG_DrawTankBody

The hull of the tank the player drives, turned against the view
================
*/
static void CG_DrawTankBody( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	centity_t *cent;
	float angle;
	float x;

	if ( !( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE )
		 || ( cg.predictedPlayerState.eFlags & EF_VEHICLE_WEAPON ) ) {
		return;
	}

	cent = &cg_entities[ cg.predictedPlayerState.viewlocked_entNum ];
	if ( cent->currentState.eType != ET_VEHICLE ) {
		return;
	}

	CG_CalcEntityLerpPositions( cent );
	angle = AngleSubtract( cg.refdefViewAngles[YAW], cent->lerpAngles[YAW] );
	x = ( cg_hudCompassSize.value - 1.0f ) * 112.0f + rect->x;

	trap_R_SetColor( color );
	CG_DrawRotatedPic( x, rect->y, rect->w, rect->h, angle, shader );
	trap_R_SetColor( NULL );
}

/*
================
CG_DrawTankBarrel

The turret of the tank the player drives, pivoting a quarter of the way down
================
*/
static void CG_DrawTankBarrel( rectDef_t *rect, qhandle_t shader, vec4_t color ) {
	static const float texCoords[8] = { 1, 1,  1, 0,  0, 0,  0, 1 };
	centity_t *cent;
	DObj *obj;
	float matrix[16];     // CG_DObjGetWorldTagMatrix writes a full 4x4
	vec3_t angles;
	float verts[4][2];
	float angle;
	float x;

	if ( !( cg.predictedPlayerState.eFlags & EF_VEHICLE_ACTIVE )
		 || ( cg.predictedPlayerState.eFlags & EF_VEHICLE_WEAPON ) ) {
		return;
	}

	cent = &cg_entities[ cg.predictedPlayerState.viewlocked_entNum ];
	if ( cent->currentState.eType != ET_VEHICLE ) {
		return;
	}

	obj = trap_GetDObj( cent->currentState.number );
	if ( !obj ) {
		return;
	}

	CG_CalcEntityLerpPositions( cent );
	if ( !CG_DObjGetWorldTagMatrix( obj, "tag_turret", cent, matrix ) ) {
		return;
	}

	Axis4ToAngles( (const float (*)[4])matrix, angles );
	angle = AngleSubtract( cg.refdefViewAngles[YAW], angles[YAW] );
	x = ( cg_hudCompassSize.value - 1.0f ) * 112.0f + rect->x;

	verts[0][0] = -( rect->w * 0.5f );
	verts[0][1] = rect->h * 0.25f;
	verts[1][0] = -( rect->w * 0.5f );
	verts[1][1] = -( rect->h * 0.75f );
	verts[2][0] = rect->w * 0.5f;
	verts[2][1] = -( rect->h * 0.75f );
	verts[3][0] = rect->w * 0.5f;
	verts[3][1] = rect->h * 0.25f;

	trap_R_SetColor( color );
	CG_DrawRotatedQuadPic( x, rect->y, (float *)verts, texCoords, angle, shader );
	trap_R_SetColor( NULL );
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
	case CG_PLAYER_STANCE:
		CG_DrawPlayerStance( &rect, color, font, scale, textStyle );
		break;
	case CG_PLAYER_HEALTH:
		CG_DrawPlayerHealth( &rect, font, scale, color, shader, textStyle );
		break;
	case CG_KILLER:
		CG_DrawKiller( &rect, font, scale, color, shader, textStyle );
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
	case CG_PLAYER_BAR_HEALTH_BACK:
		CG_DrawPlayerBarHealthBack( &rect, shader, color );
		break;
	case CG_PLAYER_BAR_HEALTH_TITLE:
		CG_DrawPlayerBarHealthTitle( &rect, font, scale, color, textStyle );
		break;
	case CG_PLAYER_COMPASS_FRIENDLIES:
		CG_DrawCompassFriendlies( (float *)&rect, shader, color );
		break;
	case CG_PLAYER_COMPASS_TANKS:
		CG_DrawCompassTanks( (float *)&rect, shader, color );
		break;
	case CG_TANK_BODY:
		CG_DrawTankBody( &rect, shader, color );
		break;
	case CG_TANK_BARREL:
		CG_DrawTankBarrel( &rect, shader, color );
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
