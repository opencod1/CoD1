// g_hud_mp.c -- server-side hud elements, created and driven by script and
// sent to each client that can see them through playerState_t.hud

#include <stdio.h>
#include <string.h>

#include "g_local.h"

int Q_ftol( float f );

#define MAX_HUDELEMS            1024


typedef struct game_hudelem_field_t game_hudelem_field_t;
typedef void ( *ScriptCallbackHudElem )( game_hudelem_t *elem, int fieldnum );

struct game_hudelem_field_t {
	const char          *name;
	int                 ofs;
	fieldtype_t         type;
	ScriptCallbackHudElem  setter;     // NULL uses Scr_SetGenericField
	ScriptCallbackHudElem  getter;     // NULL uses Scr_GetGenericField
};

#define HEOFS( x )      ( (int)&( ( (game_hudelem_t *)0 )->x ) )

#define HE_MAX( a, b )  ( ( a ) > ( b ) ? ( a ) : ( b ) )
#define HE_MIN( a, b )  ( ( a ) < ( b ) ? ( a ) : ( b ) )

static void HudElem_SetLocalizedString( game_hudelem_t *elem, int fieldnum );
static void HudElem_SetBoolean( game_hudelem_t *elem, int fieldnum );
static void HudElem_SetColor( game_hudelem_t *elem, int fieldnum );
static void HudElem_GetColor( game_hudelem_t *elem, int fieldnum );
static void HudElem_SetAlpha( game_hudelem_t *elem, int fieldnum );
static void HudElem_GetAlpha( game_hudelem_t *elem, int fieldnum );
static void HudElem_SetFontScale( game_hudelem_t *elem, int fieldnum );
static void HudElem_SetFont( game_hudelem_t *elem, int fieldnum );
static void HudElem_GetFont( game_hudelem_t *elem, int fieldnum );
static void HudElem_SetAlignX( game_hudelem_t *elem, int fieldnum );
static void HudElem_GetAlignX( game_hudelem_t *elem, int fieldnum );
static void HudElem_SetAlignY( game_hudelem_t *elem, int fieldnum );
static void HudElem_GetAlignY( game_hudelem_t *elem, int fieldnum );

game_hudelem_t g_hudelems[MAX_HUDELEMS];

static const game_hudelem_field_t hudelemFields[] = {
	{ "x",          HEOFS( elem.x ),         F_INT,      NULL,                       NULL },
	{ "y",          HEOFS( elem.y ),         F_INT,      NULL,                       NULL },
	{ "fontscale",  HEOFS( elem.fontScale ), F_FLOAT,    HudElem_SetFontScale,       NULL },
	{ "font",       HEOFS( elem.font ),      F_INT,      HudElem_SetFont,            HudElem_GetFont },
	{ "alignx",     HEOFS( elem.alignX ),    F_INT,      HudElem_SetAlignX,          HudElem_GetAlignX },
	{ "aligny",     HEOFS( elem.alignY ),    F_INT,      HudElem_SetAlignY,          HudElem_GetAlignY },
	{ "color",      HEOFS( elem.color ),     F_INT,      HudElem_SetColor,           HudElem_GetColor },
	{ "alpha",      HEOFS( elem.color ),     F_INT,      HudElem_SetAlpha,           HudElem_GetAlpha },
	{ "label",      HEOFS( elem.label ),     F_INT,      HudElem_SetLocalizedString, NULL },
	{ "sort",       HEOFS( elem.sort ),   F_FLOAT,    NULL,                       NULL },
	{ "archived",   HEOFS( archived ),  F_INT,      HudElem_SetBoolean,         NULL },

	{ NULL,         0,                  F_INT,      NULL,                       NULL }
};

static const char *hudelemFontNames[] = {
	"default",
	"bigfixed",
	"smallfixed"
};

static const char *hudelemAlignXNames[] = {
	"left",
	"center",
	"right"
};

static const char *hudelemAlignYNames[] = {
	"top",
	"middle",
	"bottom"
};

/*
==================
HudElem_ClearTypeSettings

Clears everything the element's type owns; every method that changes the type
starts here.  Leaves x/y, the color, the label, the sort key and the move
state alone.
==================
*/
static void HudElem_ClearTypeSettings( game_hudelem_t *elem ) {
	elem->elem.width = 0;
	elem->elem.height = 0;
	elem->elem.shaderIndex = 0;
	elem->elem.fromWidth = 0;
	elem->elem.fromHeight = 0;
	elem->elem.scaleStartTime = 0;
	elem->elem.scaleTime = 0;
	elem->elem.time = 0;
	elem->elem.duration = 0;
	elem->elem.value = 0;
	elem->elem.text = 0;
}

/*
==================
HudElem_SetDefaults

Everything back to a plain white text element.
==================
*/
static void HudElem_SetDefaults( game_hudelem_t *elem ) {
	elem->elem.type = HE_TYPE_TEXT;
	elem->elem.x = 0;
	elem->elem.y = 0;
	elem->elem.fontScale = 1.0f;
	elem->elem.font = 0;
	elem->elem.alignX = 0;
	elem->elem.alignY = 0;
	elem->elem.color.rgba = -1;
	elem->elem.fromColor.rgba = 0;
	elem->elem.fadeStartTime = 0;
	elem->elem.fadeTime = 0;
	elem->elem.label = 0;
	elem->elem.sort = 0;
	elem->archived = qtrue;

	HudElem_ClearTypeSettings( elem );
}

/*
==================
HudElem_Alloc
==================
*/
static game_hudelem_t *HudElem_Alloc( int clientNum, int team ) {
	unsigned int i;

	for ( i = 0; i < MAX_HUDELEMS; i++ ) {
		if ( !g_hudelems[i].elem.type ) {
			HudElem_SetDefaults( &g_hudelems[i] );
			g_hudelems[i].clientNum = clientNum;
			g_hudelems[i].team = team;
			return &g_hudelems[i];
		}
	}

	return NULL;
}

/*
==================
HudElem_Free
==================
*/
static void HudElem_Free( game_hudelem_t *elem ) {
	Scr_FreeHudElem( elem );
	elem->elem.type = HE_TYPE_FREE;
}

/*
==================
HudElem_ClientDisconnect
==================
*/
void HudElem_ClientDisconnect( gentity_t *ent ) {
	unsigned int i;

	for ( i = 0; i < MAX_HUDELEMS; i++ ) {
		if ( !g_hudelems[i].elem.type ) {
			continue;
		}
		if ( g_hudelems[i].clientNum == ent->s.number ) {
			HudElem_Free( &g_hudelems[i] );
		}
	}
}

/*
==================
HudElem_DestroyAll
==================
*/
void HudElem_DestroyAll( void ) {
	unsigned int i;

	for ( i = 0; i < MAX_HUDELEMS; i++ ) {
		if ( g_hudelems[i].elem.type ) {
			HudElem_Free( &g_hudelems[i] );
		}
	}

	memset( g_hudelems, 0, sizeof( g_hudelems ) );
}

/*
==================
HudElem_SetEnumString
==================
*/
static void HudElem_SetEnumString( game_hudelem_t *elem, const game_hudelem_field_t *field,
								   const char **names, int count ) {
	int         i;
	const char  *string;
	char        buffer[2048];

	string = Scr_GetString( 0 );

	for ( i = 0; i < count; i++ ) {
		if ( !Q_stricmp( string, names[i] ) ) {
			*(int *)( (byte *)elem + field->ofs ) = i;
			return;
		}
	}

	sprintf( buffer, "\"%s\" is not a valid value for hudelem field \"%s\"\nShould be one of:",
			 string, field->name );
	for ( i = 0; i < count; i++ ) {
		strncat( buffer, va( " %s", names[i] ), sizeof( buffer ) );
		buffer[sizeof( buffer ) - 1] = 0;
	}
	Scr_Error( buffer );
}

/*
==================
HudElem_GetEnumString

Returns the name for the field's value.
==================
*/
static void HudElem_GetEnumString( game_hudelem_t *elem, const game_hudelem_field_t *field,
								   const char **names, int count ) {
	Scr_AddString( names[ *(int *)( (byte *)elem + field->ofs ) ] );
}

/*
==================
HudElem_SetLocalizedString
==================
*/
static void HudElem_SetLocalizedString( game_hudelem_t *elem, int fieldnum ) {
	*(int *)( (byte *)elem + hudelemFields[fieldnum].ofs ) =
		G_LocalizedStringIndex( Scr_GetIString( 0 ) );
}

/*
==================
HudElem_SetBoolean
==================
*/
static void HudElem_SetBoolean( game_hudelem_t *elem, int fieldnum ) {
	*(int *)( (byte *)elem + hudelemFields[fieldnum].ofs ) = Scr_GetBool( 0 );
}

/*
==================
HudElem_SetColor

Each component is clamped to 0..1 and scaled to a byte.  Leaves alpha alone.
==================
*/
static void HudElem_SetColor( game_hudelem_t *elem, int fieldnum ) {
	vec3_t  color;

	Scr_GetVector( 0, color );

	elem->elem.color.r = Q_ftol( HE_MAX( 0.0f, HE_MIN( 1.0f, color[0] ) ) * 255.0f );
	elem->elem.color.g = Q_ftol( HE_MAX( 0.0f, HE_MIN( 1.0f, color[1] ) ) * 255.0f );
	elem->elem.color.b = Q_ftol( HE_MAX( 0.0f, HE_MIN( 1.0f, color[2] ) ) * 255.0f );
}

/*
==================
HudElem_GetColor
==================
*/
static void HudElem_GetColor( game_hudelem_t *elem, int fieldnum ) {
	const byte  *rgba;
	vec3_t      color;

	rgba = (const byte *)&elem->elem.color;
	VectorScale( rgba, 1.0f / 255.0f, color );

	Scr_AddVector( color );
}

/*
==================
HudElem_SetAlpha
==================
*/
static void HudElem_SetAlpha( game_hudelem_t *elem, int fieldnum ) {
	byte    *rgba;
	float   alpha;

	alpha = Scr_GetFloat( 0 );
	if ( !( 1.0f < alpha ) ) {
		if ( 0.0f > alpha ) {
			alpha = 0.0f;
		}
	} else {
		alpha = 1.0f;
	}
	alpha *= 255.0f;

	rgba = (byte *)&elem->elem.color;
	rgba[3] = Q_ftol( alpha );
}

/*
==================
HudElem_GetAlpha
==================
*/
static void HudElem_GetAlpha( game_hudelem_t *elem, int fieldnum ) {
	const byte *rgba;

	rgba = (const byte *)&elem->elem.color;
	Scr_AddFloat( rgba[3] * ( 1.0f / 255.0f ) );
}

/*
==================
HudElem_SetFontScale
==================
*/
static void HudElem_SetFontScale( game_hudelem_t *elem, int fieldnum ) {
	float scale;

	scale = Scr_GetFloat( 0 );
	if ( scale <= 0.0f ) {
		Scr_Error( va( "font scale was %g; should be > 0", scale ) );
	}

	elem->elem.fontScale = scale;
}

/*
==================
HudElem_SetFont
==================
*/
static void HudElem_SetFont( game_hudelem_t *elem, int fieldnum ) {
	HudElem_SetEnumString( elem, &hudelemFields[fieldnum], hudelemFontNames, 3 );
}

/*
==================
HudElem_GetFont
==================
*/
static void HudElem_GetFont( game_hudelem_t *elem, int fieldnum ) {
	HudElem_GetEnumString( elem, &hudelemFields[fieldnum], hudelemFontNames, 3 );
}

/*
==================
HudElem_SetAlignX
==================
*/
static void HudElem_SetAlignX( game_hudelem_t *elem, int fieldnum ) {
	HudElem_SetEnumString( elem, &hudelemFields[fieldnum], hudelemAlignXNames, 3 );
}

/*
==================
HudElem_GetAlignX
==================
*/
static void HudElem_GetAlignX( game_hudelem_t *elem, int fieldnum ) {
	HudElem_GetEnumString( elem, &hudelemFields[fieldnum], hudelemAlignXNames, 3 );
}

/*
==================
HudElem_SetAlignY
==================
*/
static void HudElem_SetAlignY( game_hudelem_t *elem, int fieldnum ) {
	HudElem_SetEnumString( elem, &hudelemFields[fieldnum], hudelemAlignYNames, 3 );
}

/*
==================
HudElem_GetAlignY
==================
*/
static void HudElem_GetAlignY( game_hudelem_t *elem, int fieldnum ) {
	HudElem_GetEnumString( elem, &hudelemFields[fieldnum], hudelemAlignYNames, 3 );
}

/*
==================
Scr_GetHudElemField
==================
*/
void Scr_GetHudElemField( int elemnum, int fieldnum ) {
	game_hudelem_t             *elem;
	const game_hudelem_field_t    *field;

	elem = &g_hudelems[elemnum];
	field = &hudelemFields[fieldnum];

	if ( field->getter ) {
		field->getter( elem, fieldnum );
	} else {
		Scr_GetGenericField( elem, field->type, field->ofs );
	}
}

/*
==================
Scr_SetHudElemField
==================
*/
void Scr_SetHudElemField( int elemnum, int fieldnum ) {
	game_hudelem_t             *elem;
	const game_hudelem_field_t    *field;

	field = &hudelemFields[fieldnum];
	elem = &g_hudelems[elemnum];

	if ( field->setter ) {
		field->setter( elem, fieldnum );
	} else {
		Scr_SetGenericField( elem, field->type, field->ofs );
	}
}

/*
==================
Scr_FreeHudElemConstStrings

Releases the script strings held by the element's fields.
==================
*/
void Scr_FreeHudElemConstStrings( game_hudelem_t *elem ) {
	const game_hudelem_field_t *field;

	for ( field = hudelemFields; field->name; field++ ) {
		if ( field->type == F_STRING ) {
			Scr_SetString( (unsigned short *)( (byte *)elem + field->ofs ), 0 );
		}
	}
}

/*
==================
GScr_NewHudElem
==================
*/
void GScr_NewHudElem( void ) {
	game_hudelem_t *elem;

	elem = HudElem_Alloc( ENTITYNUM_NONE, TEAM_FREE );
	if ( !elem ) {
		Scr_Error( "out of hudelems" );
	}

	Scr_AddHudElem( elem );
}

/*
==================
GScr_NewClientHudElem
==================
*/
void GScr_NewClientHudElem( void ) {
	gentity_t   *ent;
	game_hudelem_t *elem;

	ent = Scr_GetEntity( 0 );
	if ( !ent->client ) {
		Scr_ParamError( 0, "not a client" );
	}

	elem = HudElem_Alloc( ent->s.number, TEAM_FREE );
	if ( !elem ) {
		Scr_Error( "out of hudelems" );
	}

	Scr_AddHudElem( elem );
}

/*
==================
GScr_NewTeamHudElem
==================
*/
void GScr_NewTeamHudElem( void ) {
	unsigned short  string;
	team_t          team;
	game_hudelem_t     *elem;

	string = Scr_GetConstString( 0 );
	if ( string == scr_const.allies ) {
		team = TEAM_ALLIES;
	} else if ( string == scr_const.axis ) {
		team = TEAM_AXIS;
	} else if ( string == scr_const.spectator ) {
		team = TEAM_SPECTATOR;
	} else {
		Scr_ParamError( 0, va( "team \"%s\" should be \"allies\", \"axis\", or \"spectator\"",
							   Scr_GetString( 0 ) ) );
		team = TEAM_FREE;
	}

	elem = HudElem_Alloc( ENTITYNUM_NONE, team );
	if ( !elem ) {
		Scr_Error( "out of hudelems" );
	}

	Scr_AddHudElem( elem );
}

/*
==================
GScr_AddFieldsForHudElems
==================
*/
void GScr_AddFieldsForHudElems( void ) {
	const game_hudelem_field_t    *field;
	unsigned short          classnum;

	classnum = g_scr_data.classMap[SCR_CLASS_HUDELEM].id;

	for ( field = hudelemFields; field->name; field++ ) {
		switch ( field->type ) {
		case F_INT:
		case F_FLOAT:
		case F_CSTRING:
		case F_STRING:
		case F_VECTOR:
		case F_ENTITY:
		case F_OBJECT:
		case F_MODEL:
			Scr_AddClassField( classnum, field->name,
							   (unsigned short)( field - hudelemFields ) );
			break;
		default:
			break;
		}
	}
}

/*
==================
HECmd_SetText
==================
*/
static void HECmd_SetText( unsigned int elemnum ) {
	const char  *string;

	string = Scr_GetIString( 0 );

	HudElem_ClearTypeSettings( &g_hudelems[elemnum] );
	g_hudelems[elemnum].elem.type = HE_TYPE_TEXT;
	g_hudelems[elemnum].elem.text = G_LocalizedStringIndex( string );
}

/*
==================
HECmd_SetShader
==================
*/
static void HECmd_SetShader( unsigned int elemnum ) {
	game_hudelem_t *elem;
	int         numParam;
	int         shader;
	int         width;
	int         height;

	numParam = Scr_GetNumParam();
	if ( numParam != 1 && numParam != 3 ) {
		Scr_Error( "USAGE: <hudelem> setShader(\"shadername\"[, optional_width, optional_height]);" );
	}

	elem = &g_hudelems[elemnum];
	shader = G_ShaderIndex( Scr_GetString( 0 ) );

	if ( numParam == 1 ) {
		width = 0;
		height = 0;
	} else {
		width = Scr_GetInt( 1 );
		if ( width < 0 ) {
			Scr_ParamError( 1, va( "width %i < 0", width ) );
		}
		height = Scr_GetInt( 2 );
		if ( height < 0 ) {
			Scr_ParamError( 2, va( "height %i < 0", height ) );
		}
	}

	HudElem_ClearTypeSettings( elem );
	elem->elem.type = HE_TYPE_SHADER;
	elem->elem.width = width;
	elem->elem.height = height;
	elem->elem.shaderIndex = shader;
}

/*
==================
HECmd_SetTimer_Internal

Shared by the four timer methods.  Any fraction of a millisecond rounds the
time up.
==================
*/
static void HECmd_SetTimer_Internal( int elemnum, he_type_t type, const char *name ) {
	game_hudelem_t *elem;
	float       seconds;
	int         msec;

	if ( Scr_GetNumParam() != 1 ) {
		Scr_Error( va( "USAGE: <hudelem> %s(time_in_seconds);\n", name ) );
	}

	elem = &g_hudelems[elemnum];

	seconds = Scr_GetFloat( 0 ) * 1000.0f;
	msec = Q_rint( seconds );
	if ( msec <= 0 && type != HE_TYPE_TIMER_UP ) {
		Scr_ParamError( 0, va( "time %g should be > 0", msec * 0.001f ) );
	}

	HudElem_ClearTypeSettings( elem );
	elem->elem.type = type;
	elem->elem.time = level.time + msec;
}

/*
==================
HECmd_SetClock_Internal
==================
*/
static void HECmd_SetClock_Internal( int elemnum, he_type_t type, const char *name ) {
	game_hudelem_t *elem;
	int         numParam;
	int         msec;
	int         duration;
	int         shader;
	int         width;
	int         height;

	numParam = Scr_GetNumParam();
	if ( numParam != 3 && numParam != 5 ) {
		Scr_Error( va( "USAGE: <hudelem> %s(time_in_seconds, total_clock_time_in_seconds, shadername[, width, height]);\n",
					   name ) );
	}

	elem = &g_hudelems[elemnum];

	msec = Q_rint( Scr_GetFloat( 0 ) * 1000.0f );
	if ( msec <= 0 && type != HE_TYPE_CLOCK_UP ) {
		Scr_ParamError( 0, va( "time %g should be > 0", msec * 0.001f ) );
	}

	duration = Q_rint( Scr_GetFloat( 1 ) * 1000.0f );
	if ( duration <= 0 ) {
		Scr_ParamError( 1, va( "duration %g should be > 0", duration * 0.001f ) );
	}

	shader = G_ShaderIndex( Scr_GetString( 2 ) );

	if ( numParam == 3 ) {
		width = 0;
		height = 0;
	} else {
		width = Scr_GetInt( 3 );
		if ( width < 0 ) {
			Scr_ParamError( 3, va( "width %i < 0", width ) );
		}
		height = Scr_GetInt( 4 );
		if ( height < 0 ) {
			Scr_ParamError( 4, va( "height %i < 0", height ) );
		}
	}

	HudElem_ClearTypeSettings( elem );
	elem->elem.type = type;
	elem->elem.time = level.time + msec;
	elem->elem.width = width;
	elem->elem.height = height;
	elem->elem.duration = duration;
	elem->elem.shaderIndex = shader;
}

/*
==================
HECmd_SetTimer
==================
*/
static void HECmd_SetTimer( unsigned int elemnum ) {
	HECmd_SetTimer_Internal( elemnum, HE_TYPE_TIMER_DOWN, "setTimer" );
}

/*
==================
HECmd_SetTimerUp
==================
*/
static void HECmd_SetTimerUp( unsigned int elemnum ) {
	HECmd_SetTimer_Internal( elemnum, HE_TYPE_TIMER_UP, "setTimerUp" );
}

/*
==================
HECmd_SetTenthsTimer
==================
*/
static void HECmd_SetTenthsTimer( unsigned int elemnum ) {
	HECmd_SetTimer_Internal( elemnum, HE_TYPE_TENTHS_TIMER_DOWN, "setTenthsTimer" );
}

/*
==================
HECmd_SetTenthsTimerUp
==================
*/
static void HECmd_SetTenthsTimerUp( unsigned int elemnum ) {
	HECmd_SetTimer_Internal( elemnum, HE_TYPE_TENTHS_TIMER_UP, "setTenthsTimerUp" );
}

/*
==================
HECmd_SetClock
==================
*/
static void HECmd_SetClock( unsigned int elemnum ) {
	HECmd_SetClock_Internal( elemnum, HE_TYPE_CLOCK_DOWN, "setClock" );
}

/*
==================
HECmd_SetClockUp
==================
*/
static void HECmd_SetClockUp( unsigned int elemnum ) {
	HECmd_SetClock_Internal( elemnum, HE_TYPE_CLOCK_UP, "setClockUp" );
}

/*
==================
HECmd_SetValue
==================
*/
static void HECmd_SetValue( unsigned int elemnum ) {
	float       value;

	value = Scr_GetFloat( 0 );

	HudElem_ClearTypeSettings( &g_hudelems[elemnum] );
	g_hudelems[elemnum].elem.value = value;
	g_hudelems[elemnum].elem.type = HE_TYPE_VALUE;
}

/*
==================
HECmd_FadeOverTime
==================
*/
static void HECmd_FadeOverTime( unsigned int elemnum ) {
	game_hudelem_t *elem;
	float       seconds;

	elem = &g_hudelems[elemnum];

	seconds = Scr_GetFloat( 0 );
	if ( seconds <= 0.0f ) {
		Scr_ParamError( 0, va( "fade time %g <= 0", seconds ) );
	} else if ( seconds > 60.0f ) {
		Scr_ParamError( 0, va( "fade time %g > 60", seconds ) );
	}

	elem->elem.fadeStartTime = level.time;
	elem->elem.fadeTime = Q_ftol( seconds * 1000.0f );
	elem->elem.fromColor.rgba = elem->elem.color.rgba;
}

/*
==================
HECmd_ScaleOverTime
==================
*/
static void HECmd_ScaleOverTime( unsigned int elemnum ) {
	game_hudelem_t *elem;
	float       seconds;
	int         width;
	int         height;

	elem = &g_hudelems[elemnum];

	if ( Scr_GetNumParam() != 3 ) {
		Scr_Error( "hudelem scaleOverTime(time_in_seconds, new_width, new_height)" );
	}

	seconds = Scr_GetFloat( 0 );
	if ( seconds <= 0.0f ) {
		Scr_ParamError( 0, va( "scale time %g <= 0", seconds ) );
	} else if ( seconds > 60.0f ) {
		Scr_ParamError( 0, va( "scale time %g > 60", seconds ) );
	}

	width = Scr_GetInt( 1 );
	height = Scr_GetInt( 2 );

	elem->elem.scaleStartTime = level.time;
	elem->elem.scaleTime = Q_ftol( seconds * 1000.0f );
	elem->elem.fromWidth = elem->elem.width;
	elem->elem.fromHeight = elem->elem.height;
	elem->elem.width = width;
	elem->elem.height = height;
}

/*
==================
HECmd_MoveOverTime
==================
*/
static void HECmd_MoveOverTime( unsigned int elemnum ) {
	game_hudelem_t *elem;
	float       seconds;

	elem = &g_hudelems[elemnum];

	seconds = Scr_GetFloat( 0 );
	if ( seconds <= 0.0f ) {
		Scr_ParamError( 0, va( "move time %g <= 0", seconds ) );
	} else if ( seconds > 60.0f ) {
		Scr_ParamError( 0, va( "move time %g > 60", seconds ) );
	}

	elem->elem.moveStartTime = level.time;
	elem->elem.moveTime = Q_ftol( seconds * 1000.0f );
	elem->elem.fromX = elem->elem.x;
	elem->elem.fromY = elem->elem.y;
}

/*
==================
HECmd_Reset
==================
*/
static void HECmd_Reset( unsigned int elemnum ) {
	HudElem_SetDefaults( &g_hudelems[elemnum] );
}

/*
==================
HECmd_Destroy
==================
*/
static void HECmd_Destroy( unsigned int elemnum ) {
	HudElem_Free( &g_hudelems[elemnum] );
}

static const BuiltinMethodDef hudelemMethods[] = {
	{ "settext",            HECmd_SetText },
	{ "setshader",          HECmd_SetShader },
	{ "settimer",           HECmd_SetTimer },
	{ "settimerup",         HECmd_SetTimerUp },
	{ "settenthstimer",     HECmd_SetTenthsTimer },
	{ "settenthstimerup",   HECmd_SetTenthsTimerUp },
	{ "setclock",           HECmd_SetClock },
	{ "setclockup",         HECmd_SetClockUp },
	{ "setvalue",           HECmd_SetValue },
	{ "fadeovertime",       HECmd_FadeOverTime },
	{ "scaleovertime",      HECmd_ScaleOverTime },
	{ "moveovertime",       HECmd_MoveOverTime },
	{ "reset",              HECmd_Reset },
	{ "destroy",            HECmd_Destroy }
};

/*
==================
HudElem_GetMethod

Resolves a method name for Scr_GetMethod and points *pName at the
table's own copy of the string
==================
*/
BuiltinMethod HudElem_GetMethod( const char **pName ) {
	int i;

	for ( i = 0; i < sizeof( hudelemMethods ) / sizeof( hudelemMethods[0] ); i++ ) {
		if ( !strcmp( *pName, hudelemMethods[i].actionString ) ) {
			*pName = hudelemMethods[i].actionString;
			return hudelemMethods[i].actionFunc;
		}
	}

	return NULL;
}

/*
==================
HudElem_UpdateClient

Copies the elements the client can see into its archival and current lists.
Anything past MAX_CLIENT_HUDELEMS is dropped.
==================
*/
void HudElem_UpdateClient( gclient_t *client, int entNum, int flags ) {
	game_hudelem_t *elem;
	hudelem_t   *he;
	int         i;
	int         archivalCount;
	int         currentCount;

	if ( flags & HE_UPDATE_ARCHIVAL ) {
		memset( client->ps.hud.archival, 0, sizeof( client->ps.hud.archival ) );
	}
	if ( flags & HE_UPDATE_CURRENT ) {
		memset( client->ps.hud.current, 0, sizeof( client->ps.hud.current ) );
	}

	archivalCount = 0;
	currentCount = 0;

	for ( i = 0, elem = g_hudelems; i < MAX_HUDELEMS; i++, elem++ ) {
		if ( !elem->elem.type ) {
			continue;
		}
		if ( elem->team && elem->team != client->sess.cs.team ) {
			continue;
		}
		if ( elem->clientNum != ENTITYNUM_NONE && elem->clientNum != entNum ) {
			continue;
		}

		if ( elem->archived ) {
			if ( !( flags & HE_UPDATE_ARCHIVAL ) ) {
				continue;
			}
			he = &client->ps.hud.archival[archivalCount++];
			if ( archivalCount > MAX_CLIENT_HUDELEMS ) {
				continue;
			}
		} else {
			if ( !( flags & HE_UPDATE_CURRENT ) ) {
				continue;
			}
			he = &client->ps.hud.current[currentCount++];
			if ( currentCount > MAX_CLIENT_HUDELEMS ) {
				continue;
			}
		}

		memcpy( he, &elem->elem, sizeof( *he ) );
	}
}
