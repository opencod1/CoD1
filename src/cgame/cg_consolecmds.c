// cg_consolecmds.c -- text commands typed in at the local console, or executed by a key binding

#include "cg_local.h"
#include "../ui/ui_shared.h"

#include <stdlib.h>
#include <string.h>

#define MAX_CAMERAS             64

menuDef_t   *menuScoreboard;

/*
=================
CG_TargetCommand_f
=================
*/
static void CG_TargetCommand_f( void ) {
	int targetNum;
	char test[4];

	targetNum = CG_CrosshairPlayer();
	if ( !targetNum ) {
		return;
	}

	trap_Argv( 1, test, 4 );
	trap_SendConsoleCommand( va( "gc %i %i", targetNum, atoi( test ) ) );
}

/*
=================
CG_SizeUp_f

Keybinding command
=================
*/
static void CG_SizeUp_f( void ) {
	trap_Cvar_Set( "cg_viewsize", va( "%i", (int)( cg_viewsize.integer + 10 ) ) );
}

/*
=================
CG_SizeDown_f

Keybinding command
=================
*/
static void CG_SizeDown_f( void ) {
	trap_Cvar_Set( "cg_viewsize", va( "%i", (int)( cg_viewsize.integer - 10 ) ) );
}

/*
=============
CG_Viewpos_f

Debugging command to print the current position
=============
*/
static void CG_Viewpos_f( void ) {
	CG_Printf( "(%i %i %i) : %i\n", (int)cg.refdef.vieworg[0],
			   (int)cg.refdef.vieworg[1], (int)cg.refdef.vieworg[2],
			   (int)cg.refdefViewAngles[YAW] );
}

/*
=================
CG_ScoresUp_f
=================
*/
static void CG_ScoresUp_f( void ) {
	if ( cg.showScores ) {
		cg.showScores = qfalse;
		cg.scoreFadeTime = cg.time;
	}
}

/*
=================
CG_ScoresDown_f
=================
*/
static void CG_ScoresDown_f( void ) {
	if ( !cg.showScores ) {
		cg.showScores = qtrue;
		cg.scoreFadeTime = cg.time;
	}
}

static qboolean cg_cameraInUse[MAX_CAMERAS];

/*
=================
CG_LoadCamera

Loads a camera path into a free camera slot; slot 0 is the console camera
=================
*/
int CG_LoadCamera( const char *name ) {
	int i;

	for ( i = 1 ; cg_cameraInUse[i] || !trap_loadCamera( i, name ) ; ) {
		if ( ++i >= MAX_CAMERAS ) {
			return -1;
		}
	}
	cg_cameraInUse[i] = qtrue;
	return i;
}

/*
=================
CG_FreeCamera
=================
*/
void CG_FreeCamera( int camNum ) {
	cg_cameraInUse[camNum] = qfalse;
}

/*
=================
CG_StartCamera
=================
*/
void CG_StartCamera( const char *name, qboolean startBlack ) {
	char lname[MAX_QPATH];

	Com_StripExtension( name, lname );
	strcat( lname, ".camera" );

	if ( trap_loadCamera( 0, va( "cameras/%s", lname ) ) ) {
		cg.cameraMode = qtrue;
		if ( startBlack ) {
			CG_Fade( 0, 0, 0, 255, cg.time, 0 );    // go black
		}
		trap_Cvar_Set( "cg_letterbox", "1" );
		trap_SendClientCommand( "startCamera" );
		trap_startCamera( 0, cg.time );
	} else {
		cg.cameraMode = qfalse;
		trap_SendClientCommand( "stopCamera" );
		trap_stopCamera( 0 );
		CG_Fade( 0, 0, 0, 0, cg.time, 0 );          // ensure fadeup
		trap_Cvar_Set( "cg_letterbox", "0" );
		CG_Printf( "Unable to load camera %s\n", lname );
	}
}

/*
=================
CG_StopCamera
=================
*/
void CG_StopCamera( void ) {
	cg.cameraMode = qfalse;
	trap_SendClientCommand( "stopCamera" );
	trap_stopCamera( 0 );
	trap_Cvar_Set( "cg_letterbox", "0" );

	// fade back into the world
	CG_Fade( 0, 0, 0, 255, 0, 0 );
	CG_Fade( 0, 0, 0, 0, cg.time + 500, 2000 );
}

/*
=================
CG_Camera_f
=================
*/
static void CG_Camera_f( void ) {
	char name[MAX_QPATH];

	trap_Argv( 1, name, sizeof( name ) );
	CG_StartCamera( name, qfalse );
}

/*
=============
CG_LoadHud_f
=============
*/
static void CG_LoadHud_f( void ) {
	char buff[1024];
	const char *hudSet;

	memset( buff, 0, sizeof( buff ) );
	String_Init();
	Menu_Reset();
	trap_Cvar_VariableStringBuffer( "cg_hudFiles", buff, sizeof( buff ) );
	hudSet = buff;
	if ( !hudSet[0] ) {
		hudSet = "ui/hud.txt";
	}
	CG_LoadMenus( hudSet, 5 );
	menuScoreboard = NULL;
}

/*
=============
CG_Fade_f

"fade <r> <g> <b> <a> <seconds>"
=============
*/
static void CG_Fade_f( void ) {
	int r, g, b, a, time;

	if ( trap_Argc() < 6 ) {
		return;
	}

	r = atoi( CG_Argv( 1 ) );
	g = atoi( CG_Argv( 2 ) );
	b = atoi( CG_Argv( 3 ) );
	a = atoi( CG_Argv( 4 ) );
	time = atoi( CG_Argv( 5 ) ) * 1000;

	CG_Fade( r, g, b, a, cg.time, time );
}

/*
=============
CG_ShellShock_f

"cg_shellshock <duration> [filename]"
=============
*/
static void CG_ShellShock_f( void ) {
	char name[256];
	float duration;
	int msec;

	switch ( trap_Argc() ) {
	case 2:
		break;
	case 3:
		trap_Argv( 2, name, sizeof( name ) );
		if ( !CG_LoadShellShockCvars( name ) ) {
			return;
		}
		break;
	default:
		CG_Printf( "USAGE: cg_shellshock <duration> <filename?>\n" );
		return;
	}

	trap_Argv( 1, name, sizeof( name ) );
	duration = (float)( atof( name ) ) * 1000.0f;
	msec = Q_ftol( duration );

	CG_SetShellShockParmsFromCvars( &cgs.shellshockParms[0] );
	cg.testShock.time = cg.time;
	cg.testShock.duration = msec;
}

/*
=============
CG_ShellShock_Load_f
=============
*/
static void CG_ShellShock_Load_f( void ) {
	char name[MAX_QPATH];

	if ( trap_Argc() != 2 ) {
		CG_Printf( "USAGE: cg_shellshock_load <name>\n" );
		return;
	}

	trap_Argv( 1, name, sizeof( name ) );
	CG_LoadShellShockCvars( name );
}

/*
=============
CG_ShellShock_Save_f
=============
*/
static void CG_ShellShock_Save_f( void ) {
	char name[MAX_QPATH];

	if ( trap_Argc() != 2 ) {
		CG_Printf( "USAGE: cg_shellshock_save <name>\n" );
		return;
	}

	trap_Argv( 1, name, sizeof( name ) );
	CG_SaveShellShockCvars( name );
}

typedef struct {
	char    *cmd;
	void ( *function )( void );
} consoleCommand_t;

static const consoleCommand_t commands[] = {
	{ "testgun", CG_TestGun_f },
	{ "testmodel", CG_TestModel_f },
	{ "nextframe", CG_TestModelNextFrame_f },
	{ "prevframe", CG_TestModelPrevFrame_f },
	{ "viewpos", CG_Viewpos_f },
	{ "+scores", CG_ScoresDown_f },
	{ "-scores", CG_ScoresUp_f },
	{ "sizeup", CG_SizeUp_f },
	{ "sizedown", CG_SizeDown_f },
	{ "weapnext", CG_NextWeapon_f },
	{ "weapprev", CG_PrevWeapon_f },
	{ "weapalt", CG_AltWeapon_f },
	{ "weapon", CG_Weapon_f },
	{ "weaponslot", CG_WeaponSlot_f },
	{ "tcmd", CG_TargetCommand_f },
	{ "loadhud", CG_LoadHud_f },
	{ "fade", CG_Fade_f },
	{ "camera", CG_Camera_f },
	{ "fxSetTestPosition", CG_FxSetTestPosition },
	{ "fxTest", CG_FxTest },
	{ "fxRestart", CG_FxRestart },
	{ "cg_shellshock", CG_ShellShock_f },
	{ "cg_shellshock_load", CG_ShellShock_Load_f },
	{ "cg_shellshock_save", CG_ShellShock_Save_f },
	{ NULL, NULL }
};

/*
=================
CG_ConsoleCommand

The string has been tokenized and can be retrieved with
Cmd_Argc() / Cmd_Argv()
=================
*/
qboolean CG_ConsoleCommand( void ) {
	const char  *cmd;
	int i;

	cmd = CG_Argv( 0 );

	for ( i = 0 ; commands[i].cmd ; i++ ) {
		if ( !Q_stricmp( cmd, commands[i].cmd ) ) {
			commands[i].function();
			return qtrue;
		}
	}

	return qfalse;
}

/*
=================
CG_InitConsoleCommands

Let the client system know about all of our commands
so it can perform tab completion
=================
*/
void CG_InitConsoleCommands( void ) {
	int i;

	for ( i = 0 ; commands[i].cmd ; i++ ) {
		trap_AddCommand( commands[i].cmd );
	}

	//
	// the game server will interpret these commands, which will be automatically
	// forwarded to the server after they are not recognized locally
	//
	trap_AddCommand( "startCamera" );
	trap_AddCommand( "stopCamera" );
	trap_AddCommand( "setCameraOrigin" );
	trap_AddCommand( "kill" );
	trap_AddCommand( "give" );
	trap_AddCommand( "take" );
	trap_AddCommand( "god" );
	trap_AddCommand( "notarget" );
	trap_AddCommand( "noclip" );
	trap_AddCommand( "ufo" );
	trap_AddCommand( "levelshot" );
	trap_AddCommand( "setviewpos" );
	trap_AddCommand( "jumptonode" );
	trap_AddCommand( "stats" );
}
