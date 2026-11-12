// cl_cgame.c  -- client system interaction with client game

#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "../botlib/l_script.h"
#include <string.h>
#include "cl_vm.h"
#include "../universal/com_sndalias.h"
#include "../xanim/xanim_local.h"
#include "../script/scr_local.h"
#include "../EffectsCore/Fxexport.h"

/* game exports the cgame reaches through the client */
#define GAME_PATH_NEXT_NODE_OF_TYPE     14
#define GAME_PATH_NODE_POSITION         15
#define GAME_PATH_NODE_ANGLES           16
#define GAME_GET_ACTOR_PRONE_INFO       17
#define GAME_GET_ACTOR_FRIENDLY_INDEX   18
#define GAME_GET_SERVER_SNAP_TIME       19
#define GAME_GET_TANK_INDEX             20
#define GAME_LOAD_READ                  23

/* the camera paths */
qboolean loadCamera( int camNum, const char *name );
void startCamera( int camNum, int time );
qboolean getCameraInfo( int camNum, int time, float *origin, float *angles, float *fov );

/* the local server */
extern int sv_gameTime;
void SV_SetCheckSum( int checksum );
entityState_t *GetEntityState( int num );
void SV_SmoothFrame( void );

char bigConfigString[BIG_INFO_STRING];


/*
====================
CL_GetGlconfig
====================
*/
static void CL_GetGlconfig( glconfig_t *glconfig ) {
	*glconfig = cls.glconfig;
}

/*
====================
CL_GetUserCmd
====================
*/
qboolean CL_GetUserCmd( int cmdNumber, usercmd_t *ucmd ) {
	// cmds[cmdNumber] is the last properly generated command

	// can't return anything that we haven't created yet
	if ( cmdNumber > cl.cmdNumber ) {
		Com_Error( ERR_DROP, "\x15" "CL_GetUserCmd: %i >= %i", cmdNumber, cl.cmdNumber );
	}

	// the usercmd has been overwritten in the wrapping
	// buffer because it is too far out of date
	if ( cmdNumber <= cl.cmdNumber - CMD_BACKUP ) {
		return qfalse;
	}
	if ( cmdNumber <= 0 ) {
		return qfalse;
	}

	*ucmd = cl.cmds[ cmdNumber & CMD_MASK ];

	return qtrue;
}

int CL_GetCurrentCmdNumber( void ) {
	return cl.cmdNumber;
}

/*
====================
CL_SaveWrite

The cgame's part of a savegame goes after the server's in temp memory
====================
*/
void CL_SaveWrite( const void *buffer, int len ) {
	memcpy( TempMalloc( len ), buffer, len );
}

/*
====================
CL_LoadRead

The game holds the savegame being loaded
====================
*/
void CL_LoadRead( void *buffer, int len ) {
	VM_Call( vm, GAME_LOAD_READ, buffer, len );
}

/*
====================
CL_GetCurrentSnapshotNumber
====================
*/
void CL_GetCurrentSnapshotNumber( int *snapshotNumber, int *serverTime ) {
	*snapshotNumber = cl.snap.messageNum;
	*serverTime = cl.snap.serverTime;
}

/*
====================
CL_GetSnapshot
====================
*/
qboolean CL_GetSnapshot( int snapshotNumber, snapshot_t *snapshot ) {
	clSnapshot_t    *clSnap;
	int i, count;

	if ( snapshotNumber > cl.snap.messageNum ) {
		Com_Error( ERR_DROP, "\x15" "CL_GetSnapshot: snapshotNumber > cl.snapshot.messageNum" );
	}

	// if the frame has fallen out of the circular buffer, we can't return it
	if ( cl.snap.messageNum - snapshotNumber >= CL_PACKET_BACKUP ) {
		return qfalse;
	}

	// if the frame is not valid, we can't return it
	clSnap = &cl.snapshots[snapshotNumber & CL_PACKET_MASK];
	if ( !clSnap->valid ) {
		return qfalse;
	}

	// if the entities in the frame have fallen out of their
	// circular buffer, we can't return it
	if ( cl.parseEntitiesNum - clSnap->parseEntitiesNum >= MAX_PARSE_ENTITIES ) {
		return qfalse;
	}

	// write the snapshot
	snapshot->snapFlags = clSnap->snapFlags;
	snapshot->serverCommandSequence = clSnap->serverCommandNum;
	snapshot->serverTime = clSnap->serverTime;
	memcpy( &snapshot->ps, &clSnap->ps, sizeof( snapshot->ps ) );
	count = clSnap->numEntities;
	if ( count > MAX_ENTITIES_IN_SNAPSHOT ) {
		if ( com_statmon->integer ) {
			StatMon_Warning( 8, 3000, "gfx/2d/warning@snapshotents.jpg" );
		} else {
			Com_DPrintf( "CL_GetSnapshot: truncated %i entities to %i\n", count, MAX_ENTITIES_IN_SNAPSHOT );
		}
		count = MAX_ENTITIES_IN_SNAPSHOT;
	}
	snapshot->numEntities = count;
	for ( i = 0 ; i < count ; i++ ) {
		snapshot->entities[i] =
			cl.parseEntities[ ( clSnap->parseEntitiesNum + i ) & ( MAX_PARSE_ENTITIES - 1 ) ];
	}

	// FIXME: configstring changes and server commands!!!

	return qtrue;
}

/*
==============
CL_SetUserCmdValue
==============
*/
void CL_SetUserCmdValue( int userCmdValue, int holdableValue, float sensitivityScale ) {
	cl.cgameUserCmdValue = userCmdValue;
	cl.cgameUserHoldableValue = holdableValue;
	cl.cgameSensitivity = sensitivityScale;
}

/*
==============
CL_SetUserCmdAimValues
==============
*/
void CL_SetUserCmdAimValues( float aim0, float aim1, float aim2, float aim3, float aim4 ) {
	cl.cgameUserCmdAimValues[0] = aim0;
	cl.cgameUserCmdAimValues[1] = aim1;
	cl.cgameUserCmdAimValues[2] = aim2;
	cl.cgameUserCmdAimValues[3] = aim3;
	cl.cgameUserCmdAimValues[4] = aim4;
}

/*
==============
CL_SetUserCmdInShellshock
==============
*/
void CL_SetUserCmdInShellshock( int value ) {
	cl.cgameUserCmdInShellshock = value;
}

/*
==============
CL_AddCgameCommand
==============
*/
void CL_AddCgameCommand( const char *cmdName ) {
	Cmd_AddCommand( cmdName, NULL );
}

/*
=====================
CL_ConfigstringModified
=====================
*/
void CL_ConfigstringModified( void ) {
	const char  *old, *s;
	int index;

	index = atoi( Cmd_Argv( 1 ) );
	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		Com_Error( ERR_DROP, "\x15" "configstring > MAX_CONFIGSTRINGS" );
	}
	s = Cmd_Argv( 2 );

	old = SL_ConvertToString( cl.configstrings[ index ] );
	if ( !strcmp( old, s ) ) {
		return;     // unchanged
	}

	SL_RemoveRefToString( cl.configstrings[ index ] );
	cl.configstrings[ index ] = SL_GetString_( s, 0, 18 );

	if ( index == CS_SYSTEMINFO ) {
		// parse serverId and other cvars
		CL_SystemInfoChanged();
	}
}

/*
=====================
CL_Restart

The map restarts: the configstrings start over empty
=====================
*/
void CL_Restart( void ) {
	int i;

	XAnimSetUser( 0 );

	for ( i = 0 ; i < MAX_CONFIGSTRINGS ; i++ ) {
		cl.configstrings[i] = SL_GetString_( "", 0, 18 );
	}

	VM_Call( cgvm, CG_RESTART );
}

/*
===================
CL_GetServerCommand

Set up argc/argv for the given command
===================
*/
qboolean CL_GetServerCommand( int serverCommandNumber ) {
	char    *s;
	char    *cmd;

	// if we have irretrievably lost a reliable command, drop the connection
	if ( serverCommandNumber <= clc.serverCommandSequence - MAX_RELIABLE_COMMANDS_SP ) {
		Com_Error( ERR_DROP, "\x15" "CL_GetServerCommand: a reliable command was cycled out" );
	}

	if ( serverCommandNumber > clc.serverCommandSequence ) {
		Com_Error( ERR_DROP, "\x15" "CL_GetServerCommand: requested a command not received" );
	}

	s = clc.serverCommands[ serverCommandNumber & ( MAX_RELIABLE_COMMANDS_SP - 1 ) ];
	clc.lastExecutedServerCommand = serverCommandNumber;

rescan:
	Cmd_TokenizeString( s );
	cmd = Cmd_Argv( 0 );

	if ( !strcmp( cmd, "disconnect" ) ) {
		Com_Error( ERR_SERVERDISCONNECT, "EXE_SERVER_DISCONNECTED" );
	}

	if ( !strcmp( cmd, "bcs0" ) ) {
		Com_sprintf( bigConfigString, BIG_INFO_STRING, "cs %s \"%s", Cmd_Argv( 1 ), Cmd_Argv( 2 ) );
		return qfalse;
	}

	if ( !strcmp( cmd, "bcs1" ) ) {
		Cmd_TokenizeString2( s, 3 );
		s = Cmd_Argv( 2 );
		if ( strlen( bigConfigString ) + strlen( s ) >= BIG_INFO_STRING ) {
			Com_Error( ERR_DROP, "\x15" "bcs exceeded BIG_INFO_STRING" );
		}
		strcat( bigConfigString, s );
		return qfalse;
	}

	if ( !strcmp( cmd, "bcs2" ) ) {
		Cmd_TokenizeString2( s, 3 );
		s = Cmd_Argv( 2 );
		if ( strlen( bigConfigString ) + strlen( s ) + 1 >= BIG_INFO_STRING ) {
			Com_Error( ERR_DROP, "\x15" "bcs exceeded BIG_INFO_STRING" );
		}
		strcat( bigConfigString, s );
		strcat( bigConfigString, "\"" );
		s = bigConfigString;
		goto rescan;
	}

	if ( !strcmp( cmd, "cs" ) ) {
		Cmd_TokenizeString2( s, 3 );
		CL_ConfigstringModified();
		// reparse the string, because CL_ConfigstringModified may have done another Cmd_TokenizeString()
		Cmd_TokenizeString2( s, 3 );
		return qtrue;
	}

	// the clientLevelShot command is used during development
	// to generate 128*128 screenshots from the intermission
	// point of levels for the menu system to use
	if ( !strcmp( cmd, "clientLevelShot" ) ) {
		// don't do it if we aren't running the server locally
		if ( !com_sv_running->integer ) {
			return qfalse;
		}
		// close the console
		Con_Close();
		// take a special screenshot next frame
		Cbuf_AddText( "wait ; wait ; wait ; wait ; screenshot levelshot\n" );
		return qtrue;
	}

	return qtrue;
}

/*
====================
CL_CM_LoadMap

Just adds default parameters that cgame doesn't need to know about
====================
*/
void CL_CM_LoadMap( const char *mapname ) {
	int checksum;

	CM_LoadMap( mapname, qtrue, &checksum );
}

/*
====================
CL_ShutdownCGame
====================
*/
void CL_ShutdownCGame( void ) {
	cls.keyCatchers &= ~KEYCATCH_CGAME;

	if ( !cgvm ) {
		return;
	}
	VM_Call( cgvm, CG_SHUTDOWN );
	VM_Free( cgvm );
	cgvm = NULL;

	Com_UnloadSoundAliases( SND_LOCALE_INGAME );
}

static void CL_DObjInvalidateSkels( void ) {
	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	Hunk_ClearTempMemory();
}

void CL_DObjCalcAnim( DObj *dobj, unsigned int *partBits ) {
	DObjCalcAnim( dobj, partBits );
}

static int FloatAsInt( float f ) {
	int temp;

	*(float *)&temp = f;

	return temp;
}

qboolean CL_DObjCreateSkelForBone( DObj *dobj, int boneIndex ) {
	DSkel   *skel;
	int     size;

	if ( DObjSkelExists( dobj, com_skelTimeStamp ) ) {
		return DObjSkelIsBoneUpToDate( dobj, boneIndex );
	}

	size = DObjGetAllocSkelSize( dobj );
	skel = (DSkel *)Hunk_AllocateTempMemoryInternal( size );
	DObjCreateSkel( skel, dobj );

	return qfalse;
}

qboolean CL_DObjCreateSkelForBones( DObj *dobj, const int *partBits ) {
	DSkel   *skel;

	if ( DObjSkelExists( dobj, com_skelTimeStamp ) ) {
		return DObjSkelAreBonesUpToDate( dobj, partBits );
	}

	skel = (DSkel *)Hunk_AllocateTempMemoryInternal( DObjGetAllocSkelSize( dobj ) );
	DObjCreateSkel( skel, dobj );

	return qfalse;
}

void CL_DObjCalcSkel( DObj *dobj, const unsigned int *partBits ) {
	DObjCalcSkel( partBits, dobj );
}

void *Hunk_AllocXAnimClientCreate( int size ) {
	return Hunk_AllocInternal( size );
}

void *Hunk_AllocXAnimClientCreateTree( int size ) {
	return Hunk_AllocInternal( size );
}

static void LoadWorld( const char *name ) {
	int checksum;

	re.LoadWorldMap( name, &checksum );
	SV_SetCheckSum( checksum );
}

static void CL_SubtitlePrint( const char *text, int duration, int pixelWidth ) {
	const char *out;

	out = SEH_StringEd_GetString( text );
	if ( !out ) {
		if ( cl_languagewarnings->integer ) {
			if ( cl_languagewarningsaserrors->integer ) {
				Com_Error( ERR_LOCALIZATION, "Could not translate subtitle text: \"%s\"", text );
			} else {
				Com_Printf( "^3WARNING: Could not translate subtitle text: \"%s\"\n", text );
			}
			out = va( "^1UNLOCALIZED(^7%s^1)^7", text );
		} else {
			out = text;
		}
	}

	CL_ConsolePrint( 3, out, duration, pixelWidth );
}

static const char *CL_GetConfigString( int index ) {
	return SL_ConvertToString( cl.configstrings[ index ] );
}

#define VMA( x ) ( (void *)args[x] )
#define VMF( x ) ( (float *)args )[x]

/*
====================
CL_CgameSystemCalls

The cgame module is making a system call
====================
*/
int CL_CgameSystemCalls( int *args ) {
	switch ( args[0] ) {
	case CG_PRINT:
		Com_Printf( "%s", (const char *)VMA( 1 ) );
		return 0;
	case CG_ERROR:
		Com_Error( ERR_DROP, "\x15%s", (const char *)VMA( 1 ) );
	case CG_GAMEMESSAGE:
		CL_ConsolePrint( 1, VMA( 1 ), 0, args[2] );
		return 0;
	case CG_BOLDGAMEMESSAGE:
		CL_ConsolePrint( 2, VMA( 1 ), 0, args[2] );
		return 0;
	case CG_SUBTITLE:
		CL_SubtitlePrint( VMA( 1 ), args[2], args[3] );
		return 0;
	case CG_MILLISECONDS:
		return Sys_Milliseconds();
	case CG_CVAR_REGISTER:
		Cvar_Register( VMA( 1 ), VMA( 2 ), VMA( 3 ), args[4] );
		return 0;
	case CG_CVAR_UPDATE:
		Cvar_Update( VMA( 1 ) );
		return 0;
	case CG_CVAR_SET:
		Cvar_Set( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_CVAR_SETVAR:
		Cvar_VMSet( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_CVAR_VARIABLESTRINGBUFFER:
		Cvar_VariableStringBuffer( VMA( 1 ), VMA( 2 ), args[3] );
		return 0;
	case CG_ARGC:
		return Cmd_Argc();
	case CG_ARGV:
		Cmd_ArgvBuffer( args[1], VMA( 2 ), args[3] );
		return 0;
	case CG_ARGS:
		Cmd_ArgsBuffer( VMA( 1 ), args[2] );
		return 0;
	case CG_FS_FOPENFILE:
		return FS_FOpenFileByMode( VMA( 1 ), VMA( 2 ), args[3] );
	case CG_FS_READ:
		return FS_Read( VMA( 1 ), args[2], args[3] );
	case CG_FS_WRITE:
		return FS_Write( VMA( 1 ), args[2], args[3] );
	case CG_FS_FCLOSEFILE:
		FS_FCloseFile( args[1] );
		return 0;
	case CG_FS_COPYFILE:
		FS_Copyfiles( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_FS_GETFILELIST:
		return FS_GetFileList( VMA( 1 ), VMA( 2 ), VMA( 3 ), args[4] );
	case CG_SAVEWRITE:
		CL_SaveWrite( VMA( 1 ), args[2] );
		return 0;
	case CG_LOADREAD:
		CL_LoadRead( VMA( 1 ), args[2] );
		return 0;
	case CG_COM_SAVECVARSTOBUFFER:
		return Com_SaveCvarsToBuffer( VMA( 1 ), args[2], VMA( 3 ), args[4] );
	case CG_COM_LOADCVARSFROMBUFFER:
		return Com_LoadCvarsFromBuffer( VMA( 1 ), args[2], VMA( 3 ), VMA( 4 ) );
	case CG_SENDCONSOLECOMMAND:
		Cbuf_AddText( VMA( 1 ) );
		return 0;
	case CG_ADDCOMMAND:
		CL_AddCgameCommand( VMA( 1 ) );
		return 0;
	case CG_REMOVECOMMAND:
		Cmd_RemoveCommand( VMA( 1 ) );
		return 0;
	case CG_SENDCLIENTCOMMAND:
		CL_AddReliableCommand( VMA( 1 ) );
		return 0;
	case CG_UPDATESCREEN:
		SCR_UpdateScreen();
		return 0;
	case CG_DRAWNOTIFYLINES:
		Con_DrawNotify( args[2], VMF( 3 ), args[4], args[1] );
		return 0;
	case CG_DRAWBOLDMESSAGES:
		Con_DrawBoldMessages( args[2], VMF( 3 ), args[4], args[1] );
		return 0;
	case CG_DRAWMINICONSOLE:
		Con_DrawMiniConsole( args[1], args[2], VMF( 3 ) );
		return 0;
	case CG_DRAWSUBTITLES:
		Con_DrawSubtitles( args[2], VMF( 3 ), args[4], args[1] );
		return 0;
	case CG_CM_LOADMAP:
		CL_CM_LoadMap( VMA( 1 ) );
		return 0;
	case CG_CM_NUMINLINEMODELS:
		return CM_NumInlineModels();
	case CG_CM_INLINEMODEL:
		return CM_InlineModel( args[1] );
	case CG_CM_TEMPBOXMODEL:
		return CM_TempBoxModel( VMA( 1 ), VMA( 2 ), args[3], qfalse );
	case CG_CM_TEMPCAPSULEMODEL:
		return CM_TempBoxModel( VMA( 1 ), VMA( 2 ), args[3], qtrue );
	case CG_CM_POINTCONTENTS:
		return CM_PointContents( VMA( 1 ), args[2] );
	case CG_CM_TRANSFORMEDPOINTCONTENTS:
		return CM_TransformedPointContents( VMA( 1 ), args[2], VMA( 3 ), VMA( 4 ) );
	case CG_CM_BOXTRACE:
		CM_BoxTrace( VMA( 1 ), VMA( 2 ), VMA( 3 ), VMA( 4 ), VMA( 5 ), args[6], args[7], /*int capsule*/ qfalse );
		return 0;
	case CG_CM_TRANSFORMEDBOXTRACE:
		CM_TransformedBoxTraceExternal( VMA( 1 ), VMA( 2 ), VMA( 3 ), VMA( 4 ), VMA( 5 ), args[6], args[7], VMA( 8 ), VMA( 9 ), /*int capsule*/ qfalse );
		return 0;
	case CG_CM_CAPSULETRACE:
		CM_BoxTrace( VMA( 1 ), VMA( 2 ), VMA( 3 ), VMA( 4 ), VMA( 5 ), args[6], args[7], /*int capsule*/ qtrue );
		return 0;
	case CG_CM_TRANSFORMEDCAPSULETRACE:
		CM_TransformedBoxTraceExternal( VMA( 1 ), VMA( 2 ), VMA( 3 ), VMA( 4 ), VMA( 5 ), args[6], args[7], VMA( 8 ), VMA( 9 ), /*int capsule*/ qtrue );
		return 0;
	case CG_R_MARKFRAGMENTS:
		return re.MarkFragments( args[1], VMA( 2 ), VMA( 3 ), VMA( 4 ), VMF( 5 ), args[6], VMA( 7 ), args[8], VMA( 9 ), args[10] );
	case CG_MSS_SETLISTENER:
		MSS_SetListener( VMA( 2 ), VMA( 3 ), args[1] );
		return 0;
	case CG_MSS_UPDATELOOPINGSOUNDS:
		MSS_UpdateLoopingSounds();
		return 0;
	case CG_MSS_STOPSOUNDS:
		MSS_StopSounds( args[1] );
		return 0;
	case CG_MSS_PLAYMUSICALIAS:
		MSS_PlayMusicAlias( VMA( 1 ) );
		return 0;
	case CG_MSS_STOPMUSIC:
		MSS_StopMusic( args[1] );
		return 0;
	case CG_MSS_PLAYAMBIENTALIAS:
		MSS_PlayAmbientAlias( VMA( 1 ), args[2] );
		return 0;
	case CG_MSS_FADEALLSOUNDS:
		MSS_FadeAllSounds( VMF( 1 ), args[2] );
		return 0;
	case CG_MSS_FADESELECTSOUNDS:
		MSS_FadeSelectSounds( VMA( 1 ), args[2] );
		return 0;
	case CG_MSS_SETENVIRONMENTEFFECTS:
		MSS_SetEnvironmentEffects( VMA( 1 ), VMF( 2 ), args[3] );
		return 0;
	case CG_MSS_GETSOUNDOVERLAY:
		return MSS_GetSoundOverlay( args[1], VMA( 2 ), args[3], VMA( 4 ) );
	case CG_COM_LOADSOUNDALIASES:
		Com_LoadSoundAliases( VMA( 1 ), SND_LOCALE_INGAME );
		return 0;
	case CG_COM_SOUNDALIASSTRING:
		return (int)Com_SoundAliasString( VMA( 1 ), SND_LOCALE_INGAME );
	case CG_COM_PICKSOUNDALIAS:
		return (int)Com_PickSoundAlias( VMA( 1 ), SND_LOCALE_INGAME );
	case CG_COM_GETSOUNDALIAS:
		return (int)Com_GetSoundAlias( SND_LOCALE_INGAME, args[1] );
	case CG_MSS_PLAYSOUNDALIAS:
		return MSS_PlaySoundAlias( VMA( 1 ), args[2], VMA( 3 ), args[4] );
	case CG_MSS_PLAYBLENDEDSOUNDALIASES:
		MSS_PlayBlendedSoundAliases( VMA( 1 ), VMA( 2 ), VMF( 3 ), args[4], VMA( 5 ), args[6] );
		return 0;
	case CG_SURFACETYPEFROMNAME:
		return Com_SurfaceTypeFromName( VMA( 1 ) );
	case CG_SURFACETYPETONAME:
		return (int)Com_SurfaceTypeToName( args[1] );
	case CG_R_LOADWORLDMAP:
		LoadWorld( VMA( 1 ) );
		return 0;
	case CG_R_REGISTERMODEL:
		return re.RegisterModel( VMA( 1 ), args[2] );
	case CG_R_FINISHLOADINGMODELS:
		re.FinishLoadingModels();
		return 0;
	case CG_R_SETIGNOREPRECACHEERRORS:
		re.SetIgnorePrecacheErrors( args[1] );
		return 0;
	case CG_R_GETSHADERFROMMODEL:
		return re.GetShaderFromModel( args[1], args[2] );
	case CG_R_GETXMODELBYHANDLE:
		return (int)re.GetXModelByHandle( args[1] );
	case CG_R_REGISTERSHADER:
		return re.RegisterShader( VMA( 1 ), args[2] );
	case CG_R_REGISTERFONT:
		re.RegisterFont( VMA( 1 ), args[2], VMA( 3 ), args[4] );
	case CG_R_REGISTERSHADERNOMIP:
		return re.RegisterShaderNoMip( VMA( 1 ), args[2] );
	case CG_R_TEXT_WIDTH:
		return re.Text_Width( VMA( 1 ), args[2], VMF( 3 ), 0.0f, args[4] );
	case CG_R_TEXT_HEIGHT:
		return re.Text_Height( args[1], VMF( 2 ) );
	case CG_R_TEXT_PAINT:
		re.Text_Paint( VMF( 1 ), VMF( 2 ), args[3], VMF( 4 ), VMA( 5 ), VMA( 6 ), VMF( 7 ), args[8], args[9] );
		return 0;
	case CG_R_TEXT_PAINTWITHCURSOR:
		( (void (*)( int, int, int, int, int, int, int, char, int, int, int ))re.Text_PaintWithCursor )(
			args[1], args[2], args[3], args[4], args[5], args[6], args[7], (char)args[8], 0, args[9], args[10] );
		return 0;
	case CG_SE_TRANSLATEREFERENCE:
		return (int)SEH_StringEd_GetString( VMA( 1 ) );
	case CG_SE_LOCALIZEMESSAGE:
		return (int)SEH_LocalizeTextMessage( VMA( 1 ), VMA( 2 ), 0 );
	case CG_SE_PRINTSTRLEN:
		return SEH_PrintStrlen( VMA( 1 ) );
	case CG_SE_READCHARFROMSTRING:
		return SEH_ReadCharFromString( VMA( 1 ), VMA( 2 ) );
	case CG_R_CLEARSCENE:
		re.ClearScene();
		return 0;
	case CG_R_ADDREFENTITYTOSCENE:
		re.AddRefEntityToScene( VMA( 1 ), NULL );
		return 0;
	case CG_R_ADDPOLYTOSCENE:
		re.AddPolyToScene( args[1], args[2], VMA( 3 ) );
		return 0;
	case CG_R_ADDPOLYSTOSCENE:
		re.AddPolysToScene( args[1], args[2], VMA( 3 ), args[4] );
		return 0;
	case CG_R_ADDLIGHTTOSCENE:
		re.AddLightToScene( VMA( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ) );
		return 0;
	case CG_R_ADDCORONATOSCENE:
		re.AddCoronaToScene( VMA( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), args[6], args[7] );
		return 0;
	case CG_R_SETCULLDIST:
		re.SetFarPlaneDist( VMF( 1 ) );
		return 0;
	case CG_R_SETFOG:
		re.SetFog( args[1], args[2], args[3], VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ) );
		return 0;
	case CG_R_RENDERSCENE:
		re.RenderScene( VMA( 1 ) );
		return 0;
	case CG_R_SAVESCREEN:
		re.SaveScreen();
		return 0;
	case CG_R_BLENDSAVEDSCREEN:
		re.BlendSavedScreen( args[1] );
		return 0;
	case CG_R_SETCOLOR:
		re.SetColor( VMA( 1 ) );
		return 0;
	case CG_R_DRAWSTRETCHPIC:
		re.StretchPic( VMF( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ), VMF( 8 ), args[9] );
		return 0;
	case CG_R_DRAWSTRETCHPICGRADIENT:
		re.StretchPicGradient( VMF( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ), VMF( 8 ), args[9], VMA( 10 ), args[11] );
		return 0;
	case CG_R_DRAWSTRETCHPICROTATE:
		re.StretchPicRotate( VMF( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ), VMF( 8 ), VMF( 9 ), args[10] );
		return 0;
	case CG_R_DRAWQUADPIC:
		re.DrawQuadPic( VMA( 1 ), VMA( 2 ), args[3] );
		return 0;
	case CG_R_MODELBOUNDS:
		re.ModelBounds( args[1], VMA( 2 ), VMA( 3 ) );
		return 0;
	case CG_GETGLCONFIG:
		CL_GetGlconfig( VMA( 1 ) );
		return 0;
	case CG_GETCONFIGSTRING:
		return (int)CL_GetConfigString( args[1] );
	case CG_GETCURRENTSNAPSHOTNUMBER:
		CL_GetCurrentSnapshotNumber( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_GETSNAPSHOT:
		return CL_GetSnapshot( args[1], VMA( 2 ) );
	case CG_GETSERVERCOMMAND:
		return CL_GetServerCommand( args[1] );
	case CG_GETCURRENTCMDNUMBER:
		return CL_GetCurrentCmdNumber();
	case CG_GETUSERCMD:
		return CL_GetUserCmd( args[1], VMA( 2 ) );
	case CG_SETUSERCMDVALUE:
		CL_SetUserCmdValue( args[1], args[2], VMF( 3 ) );
		return 0;
	case CG_SETUSERCMDAIMVALUES:
		CL_SetUserCmdAimValues( VMF( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ) );
		return 0;
	case CG_SETUSERCMDINSHELLSHOCK:
		CL_SetUserCmdInShellshock( args[1] );
		return 0;
	case CG_MEMORYREMAINING:
		return Hunk_MemoryRemaining();
	case CG_KEY_ISDOWN:
		return Key_IsDown( args[1] );
	case CG_KEY_GETCATCHER:
		return Key_GetCatcher();
	case CG_KEY_SETCATCHER:
		Key_SetCatcher( args[1] );
		return 0;
	case CG_KEY_GETKEY:
		return Key_GetKey( VMA( 1 ) );
	case CG_MEMSET:
		return (int)memset( VMA( 1 ), args[2], args[3] );
	case CG_MEMCPY:
		return (int)memcpy( VMA( 1 ), VMA( 2 ), args[3] );
	case CG_STRNCPY:
		return (int)strncpy( VMA( 1 ), VMA( 2 ), args[3] );
	case CG_SIN:
		return FloatAsInt( sin( VMF( 1 ) ) );
	case CG_COS:
		return FloatAsInt( cos( VMF( 1 ) ) );
	case CG_ATAN2:
		return FloatAsInt( atan2( VMF( 1 ), VMF( 2 ) ) );
	case CG_SQRT:
		return FloatAsInt( sqrt( VMF( 1 ) ) );
	case CG_FLOOR:
		return FloatAsInt( floor( VMF( 1 ) ) );
	case CG_CEIL:
		return FloatAsInt( ceil( VMF( 1 ) ) );
	case CG_ACOS:
		return FloatAsInt( Q_acos( VMF( 1 ) ) );
	case CG_PC_ADDGLOBALDEFINE:
		return PC_AddGlobalDefine( VMA( 1 ) );
	case CG_PC_LOADSOURCE:
		return PC_LoadSourceHandle( VMA( 1 ) );
	case CG_PC_FREESOURCE:
		return PC_FreeSourceHandle( args[1] );
	case CG_PC_READTOKEN:
		return PC_ReadTokenHandle( args[1], VMA( 2 ) );
	case CG_PC_SOURCEFILEANDLINE:
		return PC_SourceFileAndLine( args[1], VMA( 2 ), VMA( 3 ) );
	case CG_REALTIME:
		return Com_RealTime( VMA( 1 ) );
	case CG_SNAPVECTOR:
		Sys_SnapVector( VMA( 1 ) );
		return 0;
	case CG_CIN_PLAYCINEMATIC:
		return CIN_PlayCinematic( VMA( 1 ), args[2], args[3], args[4], args[5], args[6] );
	case CG_CIN_STOPCINEMATIC:
		return CIN_StopCinematic( args[1] );
	case CG_CIN_RUNCINEMATIC:
		return CIN_RunCinematic( args[1] );
	case CG_CIN_DRAWCINEMATIC:
		CIN_DrawCinematic( args[1] );
		return 0;
	case CG_CIN_SETEXTENTS:
		CIN_SetExtents( args[1], args[2], args[3], args[4], args[5] );
		return 0;
	case CG_R_TRACKSTATISTICS:
		re.TrackStatistics( VMA( 1 ) );
		return 0;
	case CG_R_PICKSHADER:
		return re.PickShader( VMA( 1 ), VMA( 2 ), VMA( 3 ), VMA( 4 ), VMA( 5 ), args[6] );
	case CG_PRINT_INT:
		Com_Printf( "%s%i\n", (const char *)VMA( 1 ), args[2] );
		return 0;
	case CG_PRINT_FLOAT:
		Com_Printf( "%s%f\n", (const char *)VMA( 1 ), VMF( 2 ) );
		return 0;
	case CG_LOADCAMERA:
		return loadCamera( args[1], VMA( 2 ) );
	case CG_STARTCAMERA:
		if ( args[1] == 0 ) {  // CAM_PRIMARY
			cl.cameraMode = qtrue;
		}
		startCamera( args[1], args[2] );
		return 0;
	case CG_STOPCAMERA:
		if ( args[1] == 0 ) {  // CAM_PRIMARY
			cl.cameraMode = qfalse;
		}
		return 0;
	case CG_GETCAMERAINFO:
		return getCameraInfo( args[1], args[2], VMA( 3 ), VMA( 4 ), VMA( 5 ) );
	case CG_R_GETENTITYTOKEN:
		return re.GetEntityToken( VMA( 1 ), args[2] );
	case CG_HUNKUSED:
		return com_hunkMeminfoRunningTotal;
	case CG_UI_LOADMENU:
		return VM_Call( uivm, UI_LOAD_SCRIPT_MENU, args[1], 5 );
	case CG_UI_POPUP:
	{
		const char *menu;

		menu = VMA( 1 );
		if ( menu && !Q_stricmp( menu, "briefing" ) ) {
			return VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_BRIEFING );
		}
		if ( cls.state == CA_ACTIVE && menu ) {
			if ( !Q_stricmp( menu, "pregame" ) ) {
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_PREGAME );
			} else if ( !Q_stricmp( menu, "deadscreen" ) ) {
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_DEADSCREEN );
			} else if ( !Q_stricmp( menu, "victoryscreen" ) ) {
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_VICTORYSCREEN );
			} else if ( !Q_stricmpn( menu, "UIMENU_SCRIPT_POPUP", 19 ) ) {
				if ( !Q_stricmp( menu, "UIMENU_SCRIPT_POPUP_NO_MOUSE" ) ) {
					return VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_SCRIPT_POPUP_NO_MOUSE );
				}
				return VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_SCRIPT_POPUP );
			}
		}
		return 1;
	}
	case CG_UI_CLOSEPOPUP:
		if ( VMA( 1 )
			 && ( ( !Q_stricmp( VMA( 1 ), "UIMENU_SCRIPT_POPUP_NO_MOUSE" ) && VM_Call( uivm, UI_GET_ACTIVE_MENU ) == UIMENU_SCRIPT_POPUP )
				  || ( !Q_stricmp( VMA( 1 ), "UIMENU_SCRIPT_POPUP" ) && VM_Call( uivm, UI_GET_ACTIVE_MENU ) == UIMENU_SCRIPT_POPUP ) ) ) {
			VM_Call( uivm, UI_KEY_EVENT, 27, 1 );
		}
		return 0;
	case CG_KEY_GETBINDINGBUF:
		Key_GetBindingBuf( args[1], VMA( 2 ), args[3] );
		return 0;
	case CG_KEY_SETBINDING:
		Key_SetBinding( args[1], VMA( 2 ) );
		return 0;
	case CG_KEY_KEYNUMTOSTRINGBUF:
		Key_KeynumToStringBuf( args[1], VMA( 2 ), args[3] );
		return 0;
	case CG_XANIMPRECACHE:
		XAnimPrecache( VMA( 1 ), Hunk_AllocXAnimPrecache );
		return 0;
	case CG_XANIMCREATEANIMS:
		return (int)XAnimCreateAnims( args[2], VMA( 1 ), Hunk_AllocXAnimClientCreate );
	case CG_XANIMCREATE:
		XAnimCreate( VMA( 3 ), VMA( 1 ), (unsigned short)args[2] );
		return 0;
	case CG_XANIMCREATETREE:
		return (int)XAnimCreateTree( VMA( 1 ), Hunk_AllocXAnimClientCreateTree );
	case CG_XANIMBLEND:
		XAnimBlend( VMA( 1 ), (unsigned short)args[2], args[3], (unsigned short)args[4], (unsigned short)args[5], (unsigned short)args[6] );
		return 0;
	case CG_DOBJFREE:
		DObjFree( VMA( 1 ), 1 );
		return 0;
	case CG_XANIMCLEARTREE:
		XAnimClearTree( VMA( 1 ) );
		return 0;
	case CG_XANIMCLEARGOALWEIGHT:
		XAnimClearGoalWeight( VMA( 1 ), args[2], VMF( 3 ) );
		return 0;
	case CG_XANIMCLEARTREEGOALWEIGHTS:
		XAnimClearTreeGoalWeights( args[2], VMA( 1 ), VMF( 3 ) );
		return 0;
	case CG_XANIMSETCOMPLETEGOALWEIGHTKNOB:
		XAnimSetCompleteGoalWeightKnob( VMA( 1 ), args[2], VMF( 3 ), VMF( 4 ), VMF( 5 ), (unsigned short)args[6], 0, args[7] );
		return 0;
	case CG_XANIMSETCOMPLETEGOALWEIGHTKNOBALL:
		return XAnimSetCompleteGoalWeightKnobAll( args[2], VMA( 1 ), args[3], VMF( 4 ), VMF( 5 ), VMF( 6 ), (unsigned short)args[7], 0, args[8] );
	case CG_XANIMCLEARCHILDGOALWEIGHTS:
		XAnimClearChildGoalWeights( VMA( 1 ), args[2], VMF( 3 ) );
		return 0;
	case CG_XANIMSETGOALWEIGHT:
		XAnimSetGoalWeight( (unsigned short)args[6], 0, VMA( 1 ), args[2], VMF( 3 ), VMF( 4 ), VMF( 5 ), args[7] );
		return 0;
	case CG_XANIMSETCOMPLETEGOALWEIGHT:
		XAnimSetCompleteGoalWeight( VMA( 1 ), args[2], VMF( 3 ), VMF( 4 ), VMF( 5 ), 0, (unsigned short)args[6], args[7] );
		return 0;
	case CG_XANIMSETANIMRATE:
		XAnimSetAnimRate( VMA( 1 ), args[2], VMF( 3 ) );
		return 0;
	case CG_XANIMISLOOPED:
		return XAnimIsLooped( Scr_GetAnims( args[1] ), args[2] );
	case CG_XANIMISLOOPING:
		return XAnimIsLooped( VMA( 1 ), args[2] );
	case CG_XANIMSETTIME:
		XAnimSetTime( VMA( 1 ), args[2], VMF( 3 ) );
		return 0;
	case CG_XANIMGETTIME:
		return FloatAsInt( XAnimGetTime( VMA( 1 ), args[2] ) );
	case CG_XANIMGETWEIGHT:
		return FloatAsInt( XAnimGetWeight( VMA( 1 ), args[2] ) );
	case CG_DOBJINVALIDATESKELS:
		CL_DObjInvalidateSkels();
		return 0;
	case CG_DOBJUPDATEINFO:
		DObjUpdateClientInfo( VMA( 1 ), VMF( 2 ) );
		return 0;
	case CG_DOBJGETCLIENTNOTIFYLIST:
		return DObjGetClientNotifyList( VMA( 1 ) );
	case CG_DOBJCALCANIM:
		CL_DObjCalcAnim( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_DOBJDISPLAYANIM:
		DObjDisplayAnim( VMA( 1 ) );
		return 0;
	case CG_XANIMCALCDELTA:
		XAnimCalcDelta( VMA( 1 ), args[2], VMA( 3 ), VMA( 4 ), args[5] );
		return 0;
	case CG_XANIMCALCABSDELTA:
		XAnimCalcAbsDelta( VMA( 1 ), args[2], VMA( 3 ), VMA( 4 ) );
		return 0;
	case CG_XANIMLOADANIMTREE:
		XAnimLoadAnimTree( VMA( 1 ) );
		return 0;
	case CG_XANIMSAVEANIMTREE:
		XAnimSaveAnimTree( VMA( 1 ) );
		return 0;
	case CG_DOBJGETMATRIXARRAY:
		return (int)DObjGetMatrixArray( VMA( 1 ), args[2] );
	case CG_DOBJGETROTTRANSARRAY:
		return (int)DObjGetRotTransArray( VMA( 1 ) );
	case CG_DOBJSETROTTRANSINDEX:
		return DObjSetRotTransIndex( VMA( 1 ), VMA( 2 ), args[3] );
	case CG_DOBJSETCONTROLROTTRANSINDEX:
		return DObjSetControlRotTransIndex( VMA( 1 ), VMA( 2 ), args[3] );
	case CG_XANIMGETANIMNAME:
		return (int)XAnimGetAnimName( Scr_GetAnims( args[1] ), args[2] );
	case CG_GETDOBJ:
		return (int)Com_GetClientDObj( args[1] );
	case CG_DOBJCREATEBUF:
		DObjCreate( VMA( 1 ), (unsigned short)args[2], VMA( 3 ), VMA( 4 ), 0 );
		return 0;
	case CG_DOBJCREATE:
		Com_ClientDObjCreate( VMA( 1 ), (unsigned short)args[2], VMA( 3 ), args[4], 0 );
		return 0;
	case CG_SAFEDOBJFREE:
		Com_SafeClientDObjFree( args[1], args[2] );
		return 0;
	case CG_XANIMGETANIMS:
		return (int)XAnimGetAnims( VMA( 1 ) );
	case CG_DOBJGETALLOCSKELSIZE:
		return DObjGetAllocSkelSize( VMA( 1 ) );
	case CG_DOBJCREATESKELFORBONE:
		return CL_DObjCreateSkelForBone( VMA( 1 ), args[2] );
	case CG_DOBJCREATESKELFORBONES:
		return CL_DObjCreateSkelForBones( VMA( 1 ), VMA( 2 ) );
	case CG_DOBJGETHIERARCHYBITS:
		DObjGetHierarchyBits( args[2], VMA( 1 ), VMA( 3 ) );
		return 0;
	case CG_DOBJCALCSKEL:
		CL_DObjCalcSkel( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_XMODELGETBASEPOSE:
		XModelGetBasePose( DObjGetModel( VMA( 1 ), args[2] ), VMA( 3 ) );
		return 0;
	case CG_DOBJNUMBONES:
		return DObjNumBones( VMA( 1 ) );
	case CG_DOBJGETBONEINDEX:
		return DObjGetBoneIndex( VMA( 2 ), VMA( 1 ) );
	case CG_DOBJGETBONENAME:
		return (int)DObjGetBoneName( VMA( 1 ), args[2] );
	case CG_DOBJGETBONEINFO:
		DObjGetBoneInfo( VMA( 2 ), VMA( 1 ) );
		return 0;
	case CG_DOBJGETTREE:
		return (int)DObjGetTree( VMA( 1 ) );
	case CG_XANIMGETLENGTH:
		return (int)( XAnimGetLength( VMA( 1 ), args[2] ) * 1000.0f );
	case CG_XANIMHASFINISHED:
		return XAnimHasFinished( VMA( 1 ), args[2] );
	case CG_XANIMGETANIMTREESIZE:
		return XAnimGetAnimTreeSize( VMA( 1 ) );
	case CG_XANIMCLONEANIMTREE:
		XAnimCloneAnimTree( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_DOBJDUMPINFO:
		if ( com_developer->integer ) {
			DObjDumpInfo( VMA( 1 ) );
		}
		return 0;
	case CG_GETACTORPRONEINFO:
		if ( !vm ) {
			return 0;
		}
		return VM_Call( vm, GAME_GET_ACTOR_PRONE_INFO, args[1] );
	case CG_GETACTORFRIENDLYINDEX:
		if ( !vm ) {
			return 0;
		}
		return VM_Call( vm, GAME_GET_ACTOR_FRIENDLY_INDEX, args[1] );
	case CG_GETSERVERSNAPTIME:
		if ( !vm ) {
			return 0;
		}
		return VM_Call( vm, GAME_GET_SERVER_SNAP_TIME );
	case CG_GETTANKINDEX:
		if ( !vm ) {
			return 0;
		}
		return VM_Call( vm, GAME_GET_TANK_INDEX, args[1] );
	case CG_PATH_NEXTNODEOFTYPE:
		if ( !vm ) {
			return -1;
		}
		return VM_Call( vm, GAME_PATH_NEXT_NODE_OF_TYPE, args[1], args[2] );
	case CG_PATH_NODEPOSITION:
		if ( !vm ) {
			VectorClear( (float *)VMA( 2 ) );
			return 0;
		}
		return VM_Call( vm, GAME_PATH_NODE_POSITION, args[1], args[2] );
	case CG_PATH_NODEANGLES:
		if ( !vm ) {
			VectorClear( (float *)VMA( 2 ) );
			return 0;
		}
		return VM_Call( vm, GAME_PATH_NODE_ANGLES, args[1], args[2] );
	case CG_STATMON_WARNING:
		StatMon_Warning( args[1], args[2], VMA( 3 ) );
		return 0;
	case CG_GETSTATSARRAY:
		StatMon_GetStatsArray( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_Z_MALLOCINTERNAL:
		return (int)Z_MallocInternal( args[1] );
	case CG_Z_FREEINTERNAL:
		Z_FreeInternal( VMA( 1 ) );
		return 0;
	case CG_ADDDEBUGLINE:
		CL_AddDebugLine( VMA( 1 ), VMA( 2 ), VMA( 3 ), args[4], args[5], 0 );
		return 0;
	case CG_GETWEAPONINFOMEMORY:
		return (int)Com_GetWeaponInfoMemory( args[1], VMA( 2 ), 2 );
	case CG_FREEWEAPONINFOMEMORY:
		Com_FreeWeaponInfoMemory( 2, args[1] );
		return 0;
	case CG_HUNK_ALLOCINTERNAL:
		return (int)Hunk_AllocInternal( args[1] );
	case CG_HUNK_ALLOCLOWINTERNAL:
		return (int)Hunk_AllocLowInternal( args[1] );
	case CG_HUNK_ALLOCALIGNINTERNAL:
		return (int)Hunk_AllocAlignInternal( args[1], args[2] );
	case CG_HUNK_ALLOCLOWALIGNINTERNAL:
		return (int)Hunk_AllocLowAlignInternal( args[1], args[2] );
	case CG_GETNUMSCRIPTVARS:
		return Scr_GetNumScriptVars();
	case CG_GETNUMSCRIPTTHREADS:
		return Scr_GetNumScriptThreads();
	case CG_GETSTRINGUSAGE:
		return Scr_GetStringUsage();
	case CG_FX_REGISTEREFFECT:
		return FX_RegisterEffect( VMA( 1 ) );
	case CG_FX_GETBONEINDEX:
		return FX_GetBoneIndex( args[1], VMA( 2 ) );
	case CG_FX_PLAYSIMPLEEFFECT:
		FX_PlaySimpleEffect( VMA( 1 ), VMA( 2 ) );
		return 0;
	case CG_FX_PLAYEFFECT:
		FX_PlayEffect( VMA( 1 ), VMA( 2 ), VMA( 3 ) );
		return 0;
	case CG_FX_PLAYENTITYEFFECT:
		FX_PlayEntityEffect( VMA( 1 ), VMA( 2 ), VMA( 3 ), VMA( 4 ) );
		return 0;
	case CG_FX_PLAYSIMPLEEFFECTID:
		FX_PlaySimpleEffectID( args[1], VMA( 2 ) );
		return 0;
	case CG_FX_PLAYEFFECTID:
		FX_PlayEffectID( args[1], VMA( 2 ), VMA( 3 ) );
		return 0;
	case CG_FX_PLAYENTITYEFFECTID:
		FX_PlayEntityEffectID( args[1], VMA( 2 ), VMA( 3 ), VMA( 4 ) );
		return 0;
	case CG_FX_ADDSCHEDULEDEFFECTS:
		FX_AddScheduledEffects();
		return 0;
	case CG_FX_INITSYSTEM:
		return FX_InitSystem();
	case CG_FX_FREESYSTEM:
		return FX_FreeSystem();
	case CG_FX_FREEACTIVE:
		return FX_FreeActive();
	case CG_FX_ADJUSTTIME:
		FX_AdjustTime( args[1] );
		return 0;
	case CG_FX_ADJUSTCAMERA:
		FX_AdjustCamera( VMA( 1 ), re.GetFarPlaneDist() );
		return 0;
	case CG_GETENTITYSTATE:
		return (int)GetEntityState( args[1] );
	case CG_CMD_EXECUTETEXT:
		Cbuf_ExecuteText( args[1], VMA( 2 ) );
		return 0;
	case CG_CAPTURNRATE:
		cl.cgameMaxPitchSpeed = VMF( 1 );
		cl.cgameMaxYawSpeed = VMF( 2 );
		return 0;
	case CG_SETVIEWANGLES:
		VectorCopy( (float *)VMA( 1 ), cl.viewangles );
		return 0;
	case CG_SV_SMOOTHFRAME:
		SV_SmoothFrame();
		return 0;
	default:
		Com_Error( ERR_DROP, "\x15" "Bad cgame system trap: %i", args[0] );
	}
	return 0;
}

/*
====================
CL_UpdateLevelHunkUsage

  This updates the "hunkusage.dat" file with the current map and it's hunk usage count

  This is used for level loading, so we can show a percentage bar dependant on the amount
  of hunk memory allocated so far

  This will be slightly inaccurate if some settings like sound quality are changed, but these
  things should only account for a small variation (hopefully)
====================
*/
void CL_UpdateLevelHunkUsage( void ) {
	int handle;
	const char *memlistfile = "hunkusage.dat";
	char *buf, *outbuf;
	char *buftrav, *outbuftrav;
	char *token;
	char outstr[256];
	int len, memusage;

	memusage = com_hunkMeminfoRunningTotal;

	len = FS_FOpenFileByMode( memlistfile, &handle, FS_READ );
	if ( len >= 0 ) { // the file exists, so read it in, strip out the current entry for this map, and save it out, so we can append the new value

		buf = (char *)Z_MallocInternal( len + 1 );
		memset( buf, 0, len + 1 );
		outbuf = (char *)Z_MallocInternal( len + 1 );
		memset( outbuf, 0, len + 1 );

		FS_Read( (void *)buf, len, handle );
		FS_FCloseFile( handle );

		// now parse the file, filtering out the current map
		buftrav = buf;
		outbuftrav = outbuf;
		outbuftrav[0] = '\0';
		while ( ( token = Com_Parse( &buftrav ) ) && token[0] ) {
			if ( !Q_strcasecmp( token, cl.mapname ) ) {
				// found a match
				token = Com_Parse( &buftrav );  // read the size
				if ( token && token[0] ) {
					if ( atoi( token ) == memusage ) {  // if it is the same, abort this process
						Z_FreeInternal( buf );
						Z_FreeInternal( outbuf );
						return;
					}
				}
			} else {    // send it to the outbuf
				Q_strcat( outbuftrav, len + 1, token );
				Q_strcat( outbuftrav, len + 1, " " );
				token = Com_Parse( &buftrav );  // read the size
				if ( token && token[0] ) {
					Q_strcat( outbuftrav, len + 1, token );
					Q_strcat( outbuftrav, len + 1, "\n" );
				} else {
					Com_Error( ERR_DROP, "EXE_ERR_HUNGUSAGE_CORRUPT" );
				}
			}
		}

		handle = FS_FOpenFileWrite( memlistfile );
		if ( handle < 0 ) {
			Com_Error( ERR_DROP, va( "EXE_ERR_CANT_CREATE" "\x15" "%s", memlistfile ) );
		}
		// input file is parsed, now output to the new file
		len = strlen( outbuf );
		if ( FS_Write( (void *)outbuf, len, handle ) != len ) {
			Com_Error( ERR_DROP, "EXE_ERR_CANT_WRITE" "\x15" "%s", memlistfile );
		}
		FS_FCloseFile( handle );

		Z_FreeInternal( buf );
		Z_FreeInternal( outbuf );
	}
	// now append the current map to the current file
	FS_FOpenFileByMode( memlistfile, &handle, FS_APPEND );
	if ( handle < 0 ) {
		Com_Error( ERR_DROP, "EXE_ERR_HUNKUSAGE_CANT_WRITE" );
	}
	Com_sprintf( outstr, sizeof( outstr ), "%s %i\n", cl.mapname, memusage );
	FS_Write( outstr, strlen( outstr ), handle );
	FS_FCloseFile( handle );

	// now just open it and close it, so it gets copied to the pak dir
	len = FS_FOpenFileByMode( memlistfile, &handle, FS_READ );
	if ( len >= 0 ) {
		FS_FCloseFile( handle );
	}
}

/*
====================
CL_StartLoading
====================
*/
void CL_StartLoading( void ) {
	CL_StartHunkUsers();

	Cvar_Set( "r_uiFullScreen", "0" );
	VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_BRIEFING );
	SCR_UpdateScreen();
	Cvar_Set( "cl_paused", "1" );
}

/*
====================
CL_InitCGame

Should only be called by CL_StartHunkUsers
====================
*/
void CL_InitCGame( void ) {
	const char          *info;
	const char          *mapname;
	int t1, t2;

	t1 = Sys_Milliseconds();

	XAnimSetUser( 0 );

	// find the current mapname
	info = CL_GetConfigString( CS_SERVERINFO );
	mapname = Info_ValueForKey( info, "mapname" );
	Com_sprintf( cl.mapname, sizeof( cl.mapname ), "maps/%s.bsp", mapname );

	// load the dll
	cgvm = VM_Create( "cgame", CL_CgameSystemCalls );
	if ( !cgvm ) {
		Com_Error( ERR_DROP, "\x15" "VM_Create on cgame failed" );
	}

	// init for this gamestate
	VM_Call( cgvm, CG_INIT );

	t2 = Sys_Milliseconds();

	Com_Printf( "CL_InitCGame: %5.2f seconds\n", ( t2 - t1 ) / 1000.0 );

	// have the renderer touch all its images, so they are present
	// on the card even if the driver does deferred loading
	re.EndRegistration();

	// make sure everything is paged in
	if ( !Sys_LowPhysicalMemory() ) {
		Com_TouchMemory();
	}

	// clear anything that got printed
	Con_ClearNotify();
	Con_ClearSubtitles();

	// Ridah, update the memory usage file
	CL_UpdateLevelHunkUsage();
}

/*
====================
CL_GameCommand

See if the current console command is claimed by the cgame
====================
*/
qboolean CL_GameCommand( void ) {
	if ( !cgvm ) {
		return qfalse;
	}

	return VM_Call( cgvm, CG_CONSOLE_COMMAND );
}

/*
=====================
CL_CGameRendering
=====================
*/
void CL_CGameRendering( int stereo ) {
	VM_Call( cgvm, CG_DRAW_ACTIVE_FRAME, cl.serverTime, stereo, qfalse, 0, 0, cls.timeResidual );
}

/*
==================
CL_FirstSnapshot
==================
*/
void CL_FirstSnapshot( void ) {
	cls.state = CA_ACTIVE;

	// the cgame runs at the local server's time
	cl.serverTime = sv_gameTime;
	cl.oldServerTime = sv_gameTime;
}

/*
==================
CL_SetCGameTime
==================
*/
void CL_SetCGameTime( void ) {
	if ( cls.state != CA_ACTIVE ) {
		return;
	}

	if ( !cl.snap.valid ) {
		Com_Error( ERR_DROP, "\x15" "CL_SetCGameTime: !cl.snap.valid" );
	}

	cl.serverTime = sv_gameTime;
	cl.oldServerTime = sv_gameTime;
}

/*
==================
CL_SaveViewModelAnimTrees

The savegame calls into the cgame: the game writes and reads the cgame's
state through these
==================
*/
void CL_SaveViewModelAnimTrees( void ) {
	VM_Call( cgvm, CG_SAVE_VIEWMODEL_ANIMTREES );
}

void CL_LoadViewModelAnimTrees( void ) {
	VM_Call( cgvm, CG_LOAD_VIEWMODEL_ANIMTREES );
}

void CL_SaveWeaponInfo( void ) {
	VM_Call( cgvm, CG_SAVE_WEAPONINFO );
}

void CL_LoadWeaponInfo( void ) {
	VM_Call( cgvm, CG_LOAD_WEAPONINFO );
}

int CL_SaveCgameState( void *buffer, int size ) {
	int len;

	len = re.SaveFogState( buffer, size );
	return len + VM_Call( cgvm, CG_SAVE_STATE, (byte *)buffer + len, size - len );
}

int CL_RestoreCgameState( void *buffer, int size ) {
	int len;

	len = re.RestoreFogState( buffer, size );
	return len + VM_Call( cgvm, CG_RESTORE_STATE, (byte *)buffer + len, size - len );
}

void CL_SaveCEntity( int entnum ) {
	VM_Call( cgvm, CG_SAVE_CENTITY, entnum );
}

void CL_LoadCEntity( int entnum ) {
	VM_Call( cgvm, CG_LOAD_CENTITY, entnum );
}
