#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "../botlib/l_script.h"
#include <string.h>
#include "cl_vm.h"
#include "../universal/com_sndalias.h"
#include "../xanim/xanim_local.h"
#include "../script/scr_local.h"
#include "../EffectsCore/Fxexport.h"

char bigConfigString[8192];


void CL_GetGameState( gameState_t *gs );
static void CL_GetGlconfig( glconfig_t *config );
void CL_FirstSnapshot( void );

qboolean CL_GetUserCmd( int cmdNumber, usercmd_t *ucmd ) {
	if ( cmdNumber > cl.cmdNumber ) {
		Com_Error( ERR_DROP, "\x15" "CL_GetUserCmd: %i >= %i",
		           cmdNumber, cl.cmdNumber );
	}

	if ( cmdNumber <= cl.cmdNumber - CMD_BACKUP ) {
		return qfalse;
	}

	*ucmd = cl.cmds[ cmdNumber & CMD_MASK ];

	return qtrue;
}

int CL_GetCurrentCmdNumber() {
	return cl.cmdNumber;
}

void CL_GetCurrentSnapshotNumber( int *snapshotNumber, int *serverTime ) {
	*snapshotNumber = cl.snap.messageNum;
	*serverTime = cl.snap.serverTime;
}

qboolean CL_GetSnapshot( int snapshotNumber, snapshot_t *snapshot ) {
	const clSnapshot_t *clSnap;
	int   count;
	int   i;

	if ( snapshotNumber > cl.snap.messageNum ) {
		Com_Error( ERR_DROP,
		           "\x15" "CL_GetSnapshot: snapshotNumber > cl.snapshot.messageNum" );
	}

	if ( cl.snap.messageNum - snapshotNumber >= 32 ) {
		return qfalse;
	}

	clSnap = &cl.snapshots[ snapshotNumber & 31 ];

	if ( !clSnap->valid ) {
		return qfalse;
	}

	if ( cl.parseEntitiesNum - clSnap->parseEntitiesNum >= 0x800 ) {
		return qfalse;
	}
	if ( cl.parseClientsNum - clSnap->parseClientsNum >= 0x800 ) {
		return qfalse;
	}

	snapshot->snapFlags             = clSnap->snapFlags;
	snapshot->serverCommandSequence = clSnap->serverCommandNum;
	snapshot->ping                  = clSnap->ping;
	snapshot->serverTime            = clSnap->serverTime;

	memcpy( &snapshot->ps, &clSnap->ps, sizeof( snapshot->ps ) );

	count = clSnap->numEntities;
	if ( count > MAX_ENTITIES_IN_SNAPSHOT ) {
		if ( com_statmon->integer ) {
			StatMon_Warning( 8, 3000, "gfx/2d/warning@snapshotents.jpg" );
		} else {
			Com_DPrintf( "CL_GetSnapshot: truncated %i entities to %i\n",
			             count, MAX_ENTITIES_IN_SNAPSHOT );
		}
		count = MAX_ENTITIES_IN_SNAPSHOT;
	}
	snapshot->numEntities = count;

	for ( i = 0; i < count; i++ ) {
		snapshot->entities[i] =
		    cl.parseEntities[ ( clSnap->parseEntitiesNum + i ) & 0x7FF ];
	}

	count = clSnap->numClients;
	if ( count > MAX_CLIENTS_IN_SNAPSHOT ) {
		count = MAX_CLIENTS_IN_SNAPSHOT;
	}
	snapshot->numClients = count;

	for ( i = 0; i < count; i++ ) {
		snapshot->clients[i] =
		    cl.parseClients[ ( clSnap->parseClientsNum + i ) & 0x7FF ];
	}

	return qtrue;
}

void CL_SetUserCmdValue( int userCmdValue, float sensitivityScale ) {
	cl.cgameUserCmdValue = userCmdValue;
	cl.cgameSensitivity = sensitivityScale;
}

void CL_SetUserCmdAimValues( const float *aim ) {
	cl.cgameUserAim[0] = aim[0];
	cl.cgameUserAim[1] = aim[1];
	cl.cgameUserAim[2] = aim[2];
}

void CL_SetUserCmdInShellshock( int value ) {
	cl.cgameUserCmdInShellshock = value;
}

void CL_SetClientLerpOrigin( float x, float y, float z ) {
	cl.cgameClientLerpOrigin[0] = x;
	cl.cgameClientLerpOrigin[1] = y;
	cl.cgameClientLerpOrigin[2] = z;
}

void CL_AddCgameCommand( const char *cmdName ) {
	Cmd_AddCommand( cmdName, 0 );
}

void CL_ConfigstringModified( void ) {
	const char  *old;
	const char  *s;
	const char  *dup;
	int         index;
	int         i;
	int         len;
	gameState_t oldGs;

	index = atoi( Cmd_Argv( 1 ) );
	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		Com_Error( ERR_DROP, "\x15" "configstring > MAX_CONFIGSTRINGS" );
	}

	s = Cmd_Argv( 2 );

	old = &cl.gameState.stringData[ cl.gameState.stringOffsets[ index ] ];
	if ( !strcmp( old, s ) ) {
		return;
	}

	oldGs = cl.gameState;
	memset( &cl.gameState, 0, sizeof( cl.gameState ) );

	cl.gameState.dataCount = 1;

	for ( i = 0; i < MAX_CONFIGSTRINGS; i++ ) {
		if ( i == index ) {
			dup = s;
		} else {
			dup = oldGs.stringData + oldGs.stringOffsets[ i ];
		}

		if ( !dup[0] ) {
			continue;
		}

		len = strlen( dup );

		if ( len + 1 + cl.gameState.dataCount > MAX_GAMESTATE_CHARS ) {
			Com_Error( ERR_DROP, "\x15" "MAX_GAMESTATE_CHARS exceeded" );
		}

		cl.gameState.stringOffsets[ i ] = cl.gameState.dataCount;
		memcpy( &cl.gameState.stringData[ cl.gameState.dataCount ], dup, len + 1 );
		cl.gameState.dataCount += len + 1;
	}

	if ( index == CS_SYSTEMINFO ) {
		CL_SystemInfoChanged();
	}
}

qboolean CL_GetServerCommand( int serverCommandNumber ) {
	const char *s;
	const char *cmd;
	const char *arg;
	int         i;

	if ( serverCommandNumber <= clc.serverCommandSequence - 64 ) {
		if ( clc.demoplaying ) {
			return qfalse;
		}
		Com_Printf( "===== CL_GetServerCommand =====\n" );
		Com_Printf( "serverCommandNumber: %d\n", serverCommandNumber & 63 );
		for ( i = 0; i < 64; i++ ) {
			Com_Printf( "cmd %5d: %s\n", i,
			            &clc.serverCommands[ 1024 * ( i & 63 ) ] );
		}
		Com_Error( ERR_DROP,
		           "\x15" "CL_GetServerCommand: " "\x14" "EXE_ERR_RELIABLE_CYCLED_OUT" );
	}

	if ( serverCommandNumber > clc.serverCommandSequence ) {
		Com_Error( ERR_DROP,
		           "\x15" "CL_GetServerCommand: " "\x14" "EXE_ERR_NOT_RECEIVED" );
	}

	s = &clc.serverCommands[ 1024 * ( serverCommandNumber & 63 ) ];
	clc.lastExecutedServerCommand = serverCommandNumber;

	if ( cl_showServerCommands->integer ) {
		Com_DPrintf( "serverCommand: %i : %s\n", serverCommandNumber, s );
	}

rescan:
	Cmd_TokenizeString( s );
	cmd = Cmd_Argv( 0 );

	switch ( cmd[0] ) {
	case 'w':
		if ( Cmd_Argc() >= 2 ) {
			Com_Error( ERR_SERVERDISCONNECT,
			           va( SEH_SafeTranslateString( "EXE_SERVERDISCONNECTREASON" ),
			               SEH_SafeTranslateString( Cmd_Argv( 1 ) ) ) );
		} else {
			Com_Error( ERR_SERVERDISCONNECT, "EXE_SERVER_DISCONNECTED" );
		}
	case 'x':
		Cmd_TokenizeString2( s, 3 );
		Com_sprintf( bigConfigString, 0x2000, "d %s %s",
		             Cmd_Argv( 1 ), Cmd_Argv( 2 ) );
		return qfalse;

	case 'y':
		Cmd_TokenizeString2( s, 3 );
		arg = Cmd_Argv( 2 );
		if ( strlen( bigConfigString ) + strlen( arg ) >= 0x2000 ) {
			Com_Error( ERR_DROP, "\x15" "bcs exceeded BIG_INFO_STRING" );
		}
		strcat( bigConfigString, arg );
		break;

	case 'z':
		Cmd_TokenizeString2( s, 3 );
		arg = Cmd_Argv( 2 );
		if ( strlen( bigConfigString ) + strlen( arg ) + 1 >= 0x2000 ) {
			Com_Error( ERR_DROP, "\x15" "bcs exceeded BIG_INFO_STRING" );
		}
		strcat( bigConfigString, arg );
		s = bigConfigString;
		goto rescan;

	case 'd':
		Cmd_TokenizeString2( s, 3 );
		CL_ConfigstringModified();
		Cmd_TokenizeString2( s, 3 );
		return qtrue;

	case 'B':
	case 'n':
		Con_ClearNotify();
		Con_ClearSubtitles();
		memset( cl.cmds, 0, sizeof( cl.cmds ) );
		re.ClearFlares();
		return qtrue;

	default:
		return qtrue;
	}

	return qfalse;
}

void CL_SetExpectedHunkUsage( const char *mapname ) {
	fileHandle_t f;
	char        *buf;
	char        *buftrav;
	char        *token;
	int         len;

	len = FS_FOpenFileByMode( "hunkusage.dat", &f, FS_READ );
	if ( len >= 0 ) {
		buf = (char *)Z_MallocInternal( len + 1 );
		memset( buf, 0, len + 1 );

		FS_Read( buf, len, f );
		FS_FCloseFile( f );

		buftrav = buf;
		while ( ( token = Com_Parse( &buftrav ) ) != 0 && token[0] ) {
			if ( !Q_strcasecmp( token, (char *)mapname ) ) {
				token = Com_Parse( &buftrav );
				if ( token && token[0] ) {
					Cvar_Set( "com_expectedhunkusage", token );
					Z_FreeInternal( buf );
					return;
				}
			}
		}

		Z_FreeInternal( buf );
	}

	Cvar_Set( "com_expectedhunkusage", "-1" );
}

void CL_CM_LoadMap( const char *mapname ) {
	int checksum;

	if ( !com_sv_running->integer ) {
		CL_SetExpectedHunkUsage( mapname );
	}

	CM_LoadMap( mapname, qtrue, &checksum );
}

void CL_DObjInvalidateSkels( void ) {
	if ( !++com_skelTimeStamp )
		com_skelTimeStamp = 1;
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
	DSkel *skel;
	int               size;

	if ( DObjSkelExists( dobj, com_skelTimeStamp ) )
		return DObjSkelIsBoneUpToDate( dobj, boneIndex );

	size = DObjGetAllocSkelSize( dobj );
	skel = (DSkel *)Hunk_AllocateTempMemoryInternal( size );
	DObjCreateSkel( skel, dobj );

	return qfalse;
}

qboolean CL_DObjCreateSkelForBones( DObj *dobj, const int *partBits ) {
	DSkel *skel;

	if ( DObjSkelExists( dobj, com_skelTimeStamp ) )
		return DObjSkelAreBonesUpToDate( dobj, partBits );

	skel = (DSkel *)Hunk_AllocateTempMemoryInternal( DObjGetAllocSkelSize( dobj ) );
	DObjCreateSkel( skel, dobj );

	return qfalse;
}

void CL_DObjCalcSkel( DObj *dobj, const unsigned int *partBits ) {
	DObjCalcSkel( partBits, dobj );
}

/* indexed by surface type: type 1 (bark) is infoParms[0] */
#define cl_surfaceParmsByType ( infoParms - 1 )

#define CL_SURFACETYPE_FIRST    1       /* "bark" */
#define CL_SURFACETYPE_LIMIT    23

int CL_SurfaceTypeFromName( const char *name ) {
	int i;

	if ( !_stricmp( name, "default" ) ) {
		return 0;
	}

	for ( i = 0 ; i < CL_SURFACETYPE_LIMIT - CL_SURFACETYPE_FIRST ; i++ ) {
		if ( !_stricmp( name, cl_surfaceParmsByType[CL_SURFACETYPE_FIRST + i].name ) ) {
			return ( cl_surfaceParmsByType[CL_SURFACETYPE_FIRST + i].surfaceFlags >> 20 ) & 0x1F;
		}
	}

	return -1;
}

const char *CL_SurfaceTypeToName( int type ) {
	if ( type <= 0 || type >= CL_SURFACETYPE_LIMIT ) {
		return "default";
	}

	return cl_surfaceParmsByType[type].name;
}

void *Hunk_AllocXAnimClientCreate( int size ) {
	return Hunk_AllocInternal( size );
}

void *Hunk_AllocXAnimClientCreateTree( int size ) {
	return Hunk_AllocInternal( size );
}


void CL_SubtitlePrint( const char *text, int duration, int pixelWidth ) {
	const char *out;

	out = SEH_StringEd_GetString( text );
	if ( !out ) {
		if ( cl_languagewarnings->integer ) {
			if ( cl_languagewarningsaserrors->integer ) {
				Com_Error( ERR_LOCALIZATION, "Could not translate subtitle text: \"%s\"", text );
			} else {
				Com_Printf( "^3WARNING: Could not translate subtitle text: \"%s\"\n",
							text );
			}
			out = va( "^1UNLOCALIZED(^7%s^1)^7", text );
		} else {
			out = text;
		}
	}

	CL_ConsolePrint( 3, out, duration, pixelWidth );
}

#define VMF( x )    ( (float *)args )[x]

int CL_CgameSystemCalls( int *args ) {
	int   numfiles;
	int   source;
	char  filename[64];

	switch ( *args ) {
		case CG_PRINT:
			Com_Printf( "%s", (const char *)args[1] );
			return 0;
		case CG_ERROR:
			Com_Error( ERR_DROP, "\x15%s", (const char *)args[1] );
		case CG_GAMEMESSAGE:
			CL_ConsolePrint( 1, (const char *)args[1], 0, args[2] );
			return 0;
		case CG_BOLDGAMEMESSAGE:
			CL_ConsolePrint( 2, (const char *)args[1], 0, args[2] );
			return 0;
		case CG_DEATHMESSAGE:
			CL_DeathMessagePrint( (const char *)args[1], 1, (const float *)args[2],
			                      (const char *)args[3], (const float *)args[4],
			                      (const char *)args[5], VMF( 6 ),
			                      VMF( 7 ), (const float *)args[8], 0 );
			return 0;
		case CG_SUBTITLE:
			CL_SubtitlePrint( (const char *)args[1], args[2], args[3] );
			return 0;
		case CG_MILLISECONDS:
			return Sys_Milliseconds();
		case CG_DATETIMESTAMP:
			return (int)Sys_DateTimeStamp();
		case CG_CVAR_REGISTER:
			Cvar_Register( (vmCvar_t *)args[1], (const char *)args[2], (const char *)args[3], args[4] );
			return 0;
		case CG_CVAR_UPDATE:
			Cvar_Update( (vmCvar_t *)args[1] );
			return 0;
		case CG_CVAR_SET:
			Cvar_Set( (const char *)args[1], (const char *)args[2] );
			return 0;
		case CG_CVAR_SETVAR:
			Cvar_VMSet( (vmCvar_t *)args[1], (const char *)args[2] );
			return 0;
		case CG_CVAR_VARIABLESTRINGBUFFER:
			Cvar_VariableStringBuffer( (const char *)args[1], (char *)args[2], args[3] );
			return 0;
		case CG_ARGC:
			return Cmd_Argc();
		case CG_ARGV:
			Cmd_ArgvBuffer( args[1], (char *)args[2], args[3] );
			return 0;
		case CG_ARGS:
			Cmd_ArgsBuffer( (char *)args[1], args[2] );
			return 0;
		case CG_FS_FOPENFILE:
			return FS_FOpenFileByMode( (const char *)args[1], (fileHandle_t *)args[2], (fsMode_t)args[3] );
		case CG_FS_READ:
			return FS_Read( (void *)args[1], args[2], args[3] );
		case CG_FS_WRITE:
			return FS_Write( (const void *)args[1], args[2], args[3] );
		case CG_FS_FCLOSEFILE:
			FS_FCloseFile( args[1] );
			return 0;
		case CG_FS_GETFILELIST:
			return FS_GetFileList( (const char *)args[1], (const char *)args[2],
			                       (char *)args[3], args[4] );
		case CG_COM_SAVECVARSTOBUFFER:
			return Com_SaveCvarsToBuffer( (const char **)args[1], args[2],
			                              (char *)args[3], args[4] );
		case CG_COM_LOADCVARSFROMBUFFER:
			return Com_LoadCvarsFromBuffer( (const char **)args[1], args[2],
			                                (char *)args[3], (const char *)args[4] );
		case CG_SENDCONSOLECOMMAND:
			Cbuf_AddText( (const char *)args[1] );
			return 0;
		case CG_ADDCOMMAND:
			CL_AddCgameCommand( (const char *)args[1] );
			return 0;
		case CG_REMOVECOMMAND:
			Cmd_RemoveCommand( (const char *)args[1] );
			return 0;
		case CG_SENDCLIENTCOMMAND:
			CL_AddReliableCommand( (const char *)args[1] );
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
		case CG_DRAWSAY:
			Con_DrawSay( args[1] );
			return 0;
		case CG_CM_LOADMAP:
			CL_CM_LoadMap( (const char *)args[1] );
			return 0;
		case CG_CM_NUMINLINEMODELS:
			return CM_NumInlineModels();
		case CG_CM_INLINEMODEL:
			return CM_InlineModel( args[1] );
		case CG_CM_TEMPBOXMODEL:
			return CM_TempBoxModel( (const float *)args[1], (const float *)args[2],
			                        args[3], qfalse );
		case CG_CM_TEMPCAPSULEMODEL:
			return CM_TempBoxModel( (const float *)args[1], (const float *)args[2],
			                        args[3], qtrue );
		case CG_CM_POINTCONTENTS:
			return CM_PointContents( (const float *)args[1], args[2] );
		case CG_CM_TRANSFORMEDPOINTCONTENTS:
			return CM_TransformedPointContents( (const float *)args[1], args[2],
			                                    (const float *)args[3],
			                                    (const float *)args[4] );
		case CG_CM_BOXTRACE:
			CM_BoxTrace(
				(trace_t *)args[1],
				(const float *)args[2],
				(const float *)args[3],
				(const float *)args[4],
				(const float *)args[5],
				args[6],
				args[7],
				qfalse );
			return 0;
		case CG_CM_TRANSFORMEDBOXTRACE:
			CM_TransformedBoxTraceExternal(
				(trace_t *)args[1],
				(const float *)args[2],
				(const float *)args[3],
				(const float *)args[4],
				(const float *)args[5],
				args[6],
				args[7],
				(const float *)args[8],
				(const float *)args[9],
				qfalse );
			return 0;
		case CG_CM_CAPSULETRACE:
			CM_BoxTrace(
				(trace_t *)args[1],
				(const float *)args[2],
				(const float *)args[3],
				(const float *)args[4],
				(const float *)args[5],
				args[6],
				args[7],
				qtrue );
			return 0;
		case CG_CM_TRANSFORMEDCAPSULETRACE:
			CM_TransformedBoxTraceExternal(
				(trace_t *)args[1],
				(const float *)args[2],
				(const float *)args[3],
				(const float *)args[4],
				(const float *)args[5],
				args[6],
				args[7],
				(const float *)args[8],
				(const float *)args[9],
				qtrue );
			return 0;
		case CG_R_MARKFRAGMENTS:
			return re.MarkFragments( args[1], (const float (*)[3])args[2], (const float *)args[3], (const float (*)[3])args[4], VMF( 5 ), args[6], (void *)args[7], args[8], (void *)args[9], args[10] );
		case CG_MSS_SETLISTENER:
			MSS_SetListener( args[1], (const float *)args[2], (const float *)args[3] );
			return 0;
		case CG_MSS_UPDATELOOPINGSOUNDS:
			MSS_UpdateLoopingSounds();
			return 0;
		case CG_MSS_STOPSOUNDS:
			MSS_StopSounds( args[1] );
			return 0;
		case CG_MSS_PLAYMUSICALIAS:
			MSS_PlayMusicAlias( (snd_alias_t *)args[1] );
			return 0;
		case CG_MSS_STOPMUSIC:
			MSS_StopMusic( args[1] );
			return 0;
		case CG_MSS_PLAYAMBIENTALIAS:
			MSS_PlayAmbientAlias( (snd_alias_t *)args[1], args[2] );
			return 0;
		case CG_MSS_FADEALLSOUNDS:
			MSS_FadeAllSounds( VMF( 1 ), args[2] );
			return 0;
		case CG_MSS_FADESELECTSOUNDS:
			MSS_FadeSelectSounds( (float *)args[1], args[2] );
			return 0;
		case CG_MSS_SETENVIRONMENTEFFECTS:
			MSS_SetEnvironmentEffects( (const char *)args[1], VMF( 2 ), args[3] );
			return 0;
		case CG_MSS_GETSOUNDOVERLAY:
			return MSS_GetSoundOverlay( args[1], (void *)args[2], args[3], (int *)args[4] );
		case CG_COM_LOADSOUNDALIASES:
			Com_LoadSoundAliases( (const char *)args[1], 1 );
			return 0;
		case CG_COM_SOUNDALIASSTRING:
			return (int)Com_SoundAliasString( (const char *)args[1], 1 );
		case CG_COM_PICKSOUNDALIAS:
			return (int)Com_PickSoundAlias( (const char *)args[1], 1 );
		case CG_COM_GETSOUNDALIAS:
			return (int)Com_GetSoundAlias( 1, args[1] );
		case CG_MSS_PLAYSOUNDALIAS:
			return MSS_PlaySoundAlias( (snd_alias_t *)args[1], args[2], (float *)args[3], args[4] );
		case CG_MSS_PLAYBLENDEDSOUNDALIASES:
			MSS_PlayBlendedSoundAliases( (snd_alias_t *)args[1], (snd_alias_t *)args[2], VMF( 3 ), args[4], (float *)args[5], args[6] );
			return 0;
		case CG_SURFACETYPEFROMNAME:
			return CL_SurfaceTypeFromName( (const char *)args[1] );
		case CG_SURFACETYPETONAME:
			return (int)CL_SurfaceTypeToName( args[1] );
		case CG_R_LOADWORLDMAP:
			re.LoadWorldMap( (const char *)args[1], 0 );
			return 0;
		case CG_R_REGISTERMODEL:
			return re_RegisterModel( (const char *)args[1], args[2] );
		case CG_R_FINISHLOADINGMODELS:
			re.FinishLoadingModels();
			return 0;
		case CG_R_SETIGNOREPRECACHEERRORS:
			re_SetIgnorePrecacheErrors( args[1] );
			return 0;
		case CG_R_GETSHADERFROMMODEL:
			return re.GetShaderFromModel( args[1], args[2] );
		case CG_R_GETXMODELBYHANDLE:
			return (int)re.GetXModelByHandle( args[1] );
		case CG_R_REGISTERSHADER:
			return re_RegisterShader( (const char *)args[1], args[2] );
		case CG_R_REGISTERFONT:
			re.RegisterFont( (const char *)args[1], args[2], (void *)args[3], args[4] );
			/* fall through */
		case CG_R_REGISTERSHADERNOMIP:
			return re.RegisterShaderNoMip( (const char *)args[1], args[2] );
		case CG_R_TEXT_WIDTH:
			return re.Text_Width( (const char *)args[1], args[2], VMF( 3 ), 0.0f, args[4] );
		case CG_R_TEXT_HEIGHT:
			return re.Text_Height( args[1], VMF( 2 ) );
		case CG_R_TEXT_PAINT:
			re_Text_Paint( VMF( 1 ), VMF( 2 ), args[3], VMF( 4 ), (const float *)args[5], (const char *)args[6], VMF( 7 ), args[8], args[9] );
			return 0;
		case CG_R_TEXT_PAINTWITHCURSOR:
			( (void (*)( int, int, int, int, int, int, int, char, int, int, int ))re.Text_PaintWithCursor )(
				args[1],
				args[2],
				args[3],
				args[4],
				args[5],
				args[6],
				args[7],
				(char) args[8],
				0,
				args[9],
				args[10] );
			return 0;
		case CG_SE_TRANSLATEREFERENCE:
			return (int)SEH_StringEd_GetString( (const char *)args[1] );
		case CG_SE_LOCALIZEMESSAGE:
			return (int)SEH_LocalizeTextMessage( (char *)args[1], (const char *)args[2], 0 );
		case CG_SE_PRINTSTRLEN:
			return SEH_PrintStrlen( (char *)args[1] );
		case CG_SE_READCHARFROMSTRING:
			return SEH_ReadCharFromString( (unsigned char **)args[1], (int *)args[2] );
		case CG_R_CLEARSCENE:
			re.ClearScene();
			return 0;
		case CG_R_ADDREFENTITYTOSCENE:
			re_AddRefEntityToScene( (const void *)args[1], 0 );
			return 0;
		case CG_R_ADDPOLYTOSCENE:
			re_AddPolyToScene( args[1], args[2], (const void *)args[3] );
			return 0;
		case CG_R_ADDPOLYSTOSCENE:
			re.AddPolysToScene( args[1], args[2], (const void *)args[3], args[4] );
			return 0;
		case CG_R_ADDLIGHTTOSCENE:
			re.AddLightToScene( (const float *)args[1], VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ) );
			return 0;
		case CG_R_ADDCORONATOSCENE:
			re.AddCoronaToScene( (const float *)args[1], VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), args[6], args[7] );
			return 0;
		case CG_R_SETFOG:
			re.SetFog( args[1], args[2], args[3], VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ) );
			return 0;
		case CG_R_RENDERSCENE:
			re.RenderScene( (const void *)args[1] );
			return 0;
		case CG_R_SAVESCREEN:
			re.SaveScreen();
			return 0;
		case CG_R_BLENDSAVEDSCREEN:
			re.BlendSavedScreen( args[1] );
			return 0;
		case CG_R_SETCOLOR:
			re.SetColor( (const float *)args[1] );
			return 0;
		case CG_R_DRAWSTRETCHPIC:
			re.StretchPic( VMF( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ), VMF( 8 ), args[9] );
			return 0;
		case CG_R_DRAWSTRETCHPICGRADIENT:
			re.StretchPicGradient( VMF( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ), VMF( 8 ), args[9], (const float *)args[10], args[11] );
			return 0;
		case CG_R_DRAWSTRETCHPICROTATE:
			re.StretchPicRotate( VMF( 1 ), VMF( 2 ), VMF( 3 ), VMF( 4 ), VMF( 5 ), VMF( 6 ), VMF( 7 ), VMF( 8 ), VMF( 9 ), args[10] );
			return 0;
		case CG_R_DRAWQUADPIC:
			re.DrawQuadPic( (const float (*)[2])args[1], (const float (*)[2])args[2], args[3] );
			return 0;
		case CG_R_MODELBOUNDS:
			re.ModelBounds( args[1], (float *)args[2], (float *)args[3] );
			return 0;
		case CG_GETGLCONFIG:
			CL_GetGlconfig( (glconfig_t *)args[1] );
			return 0;
		case CG_GETGAMESTATE:
			CL_GetGameState( (void *)args[1] );
			return 0;
		case CG_GETCURRENTSNAPSHOTNUMBER:
			CL_GetCurrentSnapshotNumber( (int *)args[1], (int *)args[2] );
			return 0;
		case CG_GETSNAPSHOT:
			return CL_GetSnapshot( args[1], (snapshot_t *)args[2] );
		case CG_GETSERVERCOMMAND:
			return CL_GetServerCommand( args[1] );
		case CG_GETCURRENTCMDNUMBER:
			return CL_GetCurrentCmdNumber();
		case CG_GETUSERCMD:
			return CL_GetUserCmd( args[1], (usercmd_t *)args[2] );
		case CG_SETUSERCMDVALUE:
			CL_SetUserCmdValue( args[1], VMF( 2 ) );
			return 0;
		case CG_SETUSERCMDAIMVALUES:
			CL_SetUserCmdAimValues( (const float *)args[1] );
			return 0;
		case CG_SETUSERCMDINSHELLSHOCK:
			CL_SetUserCmdInShellshock( args[1] );
			return 0;
		case CG_SETCLIENTLERPORIGIN:
			CL_SetClientLerpOrigin( VMF( 1 ), VMF( 2 ), VMF( 3 ) );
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
			return Key_GetKey( (const char *)args[1] );
		case CG_CL_LOOKUPCOLOR:
			CL_LookupColor( (byte)args[1], (float *)args[2] );
			return 0;
		case CG_MEMSET:
			return (int)memset( (void *)args[1], args[2], args[3] );
		case CG_MEMCPY:
			return (int)memcpy( (void *)args[1], (const void *)args[2], args[3] );
		case CG_STRNCPY:
			return (int)strncpy( (char *)args[1], (const char *)args[2], args[3] );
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
			return PC_AddGlobalDefine( (const char *)args[1] );
		case CG_PC_LOADSOURCE:
			return PC_LoadSourceHandle( (const char *)args[1] );
		case CG_PC_FREESOURCE:
			return PC_FreeSourceHandle( args[1] );
		case CG_PC_READTOKEN:
			return PC_ReadTokenHandle( args[1], (pc_token_t *)args[2] );
		case CG_PC_SOURCEFILEANDLINE:
			return PC_SourceFileAndLine( args[1], (char *)args[2], (int *)args[3] );
		case CG_REALTIME:
			return Com_RealTime( (qtime_t *)args[1] );
		case CG_SNAPVECTOR:
			Sys_SnapVector( (float *)args[1] );
			return 0;
		case CG_CIN_PLAYCINEMATIC:
			return CIN_PlayCinematic( (const char *)args[1], args[2], args[3], args[4], args[5], args[6] );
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
			re.TrackStatistics( (void *)args[1] );
			return 0;
		case CG_R_PICKSHADER:
			return re.PickShader( (float *)args[1], (float *)args[2], (char *)args[3], (char *)args[4], (char *)args[5], args[6] );
		case CG_PRINT_INT:
			Com_Printf( "%s%i\n", (const char *)args[1], args[2] );
			return 0;
		case CG_PRINT_FLOAT:
			Com_Printf( "%s%f\n", (const char *)args[1], VMF( 2 ) );
			return 0;
		case CG_R_GETENTITYTOKEN:
			return re.GetEntityToken( (char *)args[1], args[2] );
		case CG_HUNKUSED:
			return com_hunkMeminfoRunningTotal;
		case CG_UI_LOADMENU:
			return VM_Call( uivm, UI_LOAD_SCRIPT_MENU, args[1], 5 );
		case CG_UI_POPUP:
		{
			const char *menu;

			if ( cls.state == CA_ACTIVE && !clc.demoplaying ) {
				/* no popups over a full screen menu */
				if ( VM_Call( uivm, UI_IS_FULLSCREEN ) )
					return 0;
				menu = (const char *)args[1];
				if ( !Q_stricmp( menu, "UIMENU_WM_QUICKMESSAGE" ) ) {
					VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_WM_QUICKMESSAGE );
				} else if ( !Q_stricmp( menu, "UIMENU_WM_AUTOUPDATE" ) ) {
					VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_WM_AUTOUPDATE );
				} else if ( !Q_stricmpn( menu, "UIMENU_SCRIPT_POPUP", 19 ) ) {
					if ( !Q_stricmp( menu, "UIMENU_SCRIPT_POPUP_NO_MOUSE" ) )
						return VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_SCRIPT_POPUP_NO_MOUSE );
					return VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_SCRIPT_POPUP );
				}
				return 1;
			}
			return 0;
		}
		case CG_UI_CLOSEPOPUP:
			if ( VM_Call( uivm, UI_IS_FULLSCREEN ) )
				return 0;
			if ( ( !Q_stricmp( (const char *)args[1], "UIMENU_SCRIPT_POPUP_NO_MOUSE" ) && VM_Call( uivm, UI_GET_ACTIVE_MENU ) == UIMENU_SCRIPT_POPUP )
				|| ( !Q_stricmp( (const char *)args[1], "UIMENU_SCRIPT_POPUP" ) && VM_Call( uivm, UI_GET_ACTIVE_MENU ) == UIMENU_SCRIPT_POPUP ) ) {
				VM_Call( uivm, UI_KEY_EVENT, 27, 1 );
			}
			return 0;
		case CG_UI_CLOSEALLMENUS:
			if ( VM_Call( uivm, UI_IS_FULLSCREEN ) )
				return 0;
			VM_Call( uivm, UI_KEY_EVENT, 27, 1 );
			VM_Call( uivm, UI_KEY_EVENT, 27, 1 );
			VM_Call( uivm, UI_KEY_EVENT, 27, 1 );
			return 0;
		case CG_UI_GETMAPDISPLAYNAME:
			return VM_Call( uivm, UI_GET_MAP_DISPLAY_NAME, args[1] );
		case CG_UI_GETGAMETYPEDISPLAYNAME:
			return VM_Call( uivm, UI_GET_GAME_TYPE_DISPLAY_NAME, args[1] );
		case CG_CL_GETSERVERIPADDRESS:
			return (int)CL_GetServerIPAddress();
		case CG_KEY_GETBINDINGBUF:
			Key_GetBindingBuf( args[1], (char *)args[2], args[3] );
			return 0;
		case CG_KEY_SETBINDING:
			Key_SetBinding( args[1], (const char *)args[2] );
			return 0;
		case CG_KEY_KEYNUMTOSTRINGBUF:
			Key_KeynumToStringBuf( args[1], (char *)args[2], args[3] );
			return 0;
		case CG_XANIMPRECACHE:
			XAnimPrecache( (const char *)args[1], Hunk_AllocXAnimPrecache );
			return 0;
		case CG_XANIMCREATEANIMS:
			return (int)XAnimCreateAnims( args[2], (const char *)args[1], Hunk_AllocXAnimClientCreate );
		case CG_XANIMCREATE:
			XAnimCreate( (const char *)args[3], (XAnim *)args[1], (unsigned short)args[2] );
			return 0;
		case CG_XANIMCREATETREE:
			return (int)XAnimCreateTree( (XAnim *)args[1], Hunk_AllocXAnimClientCreateTree );
		case CG_XANIMBLEND:
			XAnimBlend(
				(XAnim *)args[1],
				(unsigned short)args[2],
				args[3],
				(unsigned short)args[4],
				(unsigned short)args[5],
				(unsigned short)args[6] );
			return 0;
		case CG_DOBJFREE:
			DObjFree( (DObj *)args[1], 1 );
			return 0;
		case CG_XANIMCLEARGOALWEIGHT:
			XAnimClearGoalWeight( (XAnimTree *)args[1], args[2], VMF( 3 ) );
			return 0;
		case CG_XANIMCLEARTREEGOALWEIGHTS:
			XAnimClearTreeGoalWeights( args[2], (XAnimTree *)args[1], VMF( 3 ) );
			return 0;
		case CG_XANIMCLEARTREEGOALWEIGHTSSTRICT:
			XAnimClearTreeGoalWeightsStrict( (XAnimTree *)args[1], args[2], VMF( 3 ) );
			return 0;
		case CG_XANIMSETCOMPLETEGOALWEIGHTKNOB:
			XAnimSetCompleteGoalWeightKnob(
				(XAnimTree *)args[1],
				args[2],
				VMF( 3 ),
				VMF( 4 ),
				VMF( 5 ),
				(unsigned short)args[6],
				0,
				args[7] );
			return 0;
		case CG_XANIMSETCOMPLETEGOALWEIGHTKNOBALL:
			return XAnimSetCompleteGoalWeightKnobAll(
			         args[2],
			         (XAnimTree *)args[1],
			         args[3],
			         VMF( 4 ),
			         VMF( 5 ),
			         VMF( 6 ),
			         (unsigned short)args[7],
			         0,
			         args[8] );
		case CG_XANIMCLEARANIMCHILDREN:
			XAnimClearChildGoalWeights( (XAnimTree *)args[1], args[2], VMF( 3 ) );
			return 0;
		case CG_XANIMSETGOALWEIGHT:
			XAnimSetGoalWeight(
				(unsigned short)args[6],
				0,
				(XAnimTree *)args[1],
				args[2],
				VMF( 3 ),
				VMF( 4 ),
				VMF( 5 ),
				args[7] );
			return 0;
		case CG_XANIMSETCOMPLETEGOALWEIGHT:
			XAnimSetCompleteGoalWeight(
				(XAnimTree *)args[1],
				args[2],
				VMF( 3 ),
				VMF( 4 ),
				VMF( 5 ),
				0,
				(unsigned short)args[6],
				args[7] );
			return 0;
		case CG_XANIMSETANIMRATE:
			XAnimSetAnimRate( (XAnimTree *)args[1], args[2], VMF( 3 ) );
			return 0;
		case CG_XANIMISLOOPED:
			return XAnimIsLooped( Scr_GetAnims( args[1] ), args[2] );
		case CG_XANIMISLOOPING:
			return XAnimIsLooped( (const XAnim *)args[1], args[2] );
		case CG_XANIMSETTIME:
			XAnimSetTime( (XAnimTree *)args[1], args[2], VMF( 3 ) );
			return 0;
		case CG_XANIMGETTIME:
		{
			return FloatAsInt( XAnimGetTime( (XAnimTree *)args[1], args[2] ) );
		}
		case CG_XANIMGETWEIGHT:
		{
			return FloatAsInt( XAnimGetWeight( (XAnimTree *)args[1], args[2] ) );
		}
		case CG_DOBJINVALIDATESKELS:
			CL_DObjInvalidateSkels();
			return 0;
		case CG_DOBJUPDATEINFO:
			DObjUpdateClientInfo( (DObj *)args[1], VMF( 2 ) );
			return 0;
		case CG_DOBJGETCLIENTNOTIFYLIST:
			return DObjGetClientNotifyList( (XAnimNotify_t **)args[1] );
		case CG_DOBJCALCANIM:
			CL_DObjCalcAnim( (DObj *)args[1], (unsigned int *)args[2] );
			return 0;
		case CG_DOBJDISPLAYANIM:
			DObjDisplayAnim( (DObj *)args[1] );
			return 0;
		case CG_XANIMCALCDELTA:
			XAnimCalcDelta( (XAnimTree *)args[1], args[2], (float *)args[3], (float *)args[4], args[5] );
			return 0;
		case CG_XANIMCALCABSDELTA:
			XAnimCalcAbsDelta( (XAnimTree *)args[1], args[2], (float *)args[3], (float *)args[4] );
			return 0;
		case CG_XANIMGETRELDELTA:
			XAnimGetRelDelta(
				Scr_GetAnims( args[1] ),
				args[2],
				(float *)args[4],
				(float *)args[3],
				VMF( 5 ),
				VMF( 6 ) );
			return 0;
		case CG_XANIMGETABSDELTA:
			XAnimGetAbsDelta( Scr_GetAnims( args[1] ), args[2], (float *)args[4], (float *)args[3],
				VMF( 5 ) );
			return 0;
		case CG_DOBJGETMATRIXARRAY:
			return (int)DObjGetMatrixArray( (DObj *)args[1], args[2] );
		case CG_DOBJGETROTTRANSARRAY:
			return (int)DObjGetRotTransArray( (DObj *)args[1] );
		case CG_DOBJSETROTTRANSINDEX:
			return DObjSetRotTransIndex( (DObj *)args[1], (const unsigned char *)args[2], args[3] );
		case CG_DOBJSETCONTROLROTTRANSINDEX:
			return DObjSetControlRotTransIndex( (DObj *)args[1], (const unsigned char *)args[2], args[3] );
		case CG_XANIMGETANIMNAME:
			return (int)XAnimGetAnimName( Scr_GetAnims( args[1] ), args[2] );
		case CG_GETDOBJ:
			return (int)Com_GetClientDObj( args[1] );
		case CG_DOBJCREATEDIRECT:
			DObjCreate( (const DObjModel *)args[1], (unsigned short)args[2], (XAnimTree *)args[3], (DObj *)args[4], 0 );
			return 0;
		case CG_DOBJCREATE:
			Com_ClientDObjCreate( (const DObjModel *)args[1], (unsigned short)args[2],
			                      (XAnimTree *)args[3], args[4], 0 );
			return 0;
		case CG_SAFEDOBJFREE:
			Com_SafeClientDObjFree( args[1], args[2] );
			return 0;
		case CG_XANIMGETANIMS:
			return *(int *)args[1];
		case CG_DOBJGETSKELSIZE:
			return DObjGetAllocSkelSize( (DObj *)args[1] );
		case CG_DOBJCREATESKELFORBONE:
			return CL_DObjCreateSkelForBone( (DObj *)args[1], args[2] );
		case CG_DOBJCREATESKELFORBONES:
			return CL_DObjCreateSkelForBones( (DObj *)args[1], (const int *)args[2] );
		case CG_DOBJGETHIERARCHYBITS:
			DObjGetHierarchyBits( args[2], (DObj *)args[1], (unsigned int *)args[3] );
			return 0;
		case CG_DOBJCALCSKEL:
			CL_DObjCalcSkel( (DObj *)args[1], (const unsigned int *)args[2] );
			return 0;
		case CG_XMODELEXISTS:
			return XModelExists( (const char *)args[1] );
		case CG_DOBJNUMBONES:
			return DObjNumBones( (DObj *)args[1] );
		case CG_DOBJGETBONEINDEX:
			return DObjGetBoneIndex( (const char *)args[2], (DObj *)args[1] );
		case CG_DOBJGETBONENAME:
			return (int)DObjGetBoneName( (DObj *)args[1], args[2] );
		case CG_DOBJBUILDPARTCOLLISIONTABLE:
			DObjGetBoneInfo( (XBoneInfo **)args[2], (DObj *)args[1] );
			return 0;
		case CG_DOBJGETTREE:
			return (int)DObjGetTree( (DObj *)args[1] );
		case CG_XANIMISPRIMITIVE:
			return XAnimIsPrimitive( Scr_GetAnims( args[1] ), args[2] );
		case CG_XANIMGETLENGTH:
		{
			const XAnimParts *parts = (const XAnimParts *)( (const XAnim *)args[1] )->entries[args[2]].u.parts->data;
			return (int)( ( (float)parts->numframes / parts->framerate ) * 1000.0f );
		}
		case CG_XANIMHASFINISHED:
			return XAnimHasFinished( (XAnimTree *)args[1], args[2] );
		case CG_XANIMGETNUMCHILDREN:
			return XAnimGetNumChildren( Scr_GetAnims( args[1] ), args[2] );
		case CG_XANIMGETCHILDAT:
			return XAnimGetChildAt( Scr_GetAnims( args[1] ), args[2], args[3] );
		case CG_XANIMGETANIMTREESIZE:
			return XAnimGetAnimTreeSize( (const XAnim *)args[1] );
		case CG_XANIMCLONEANIMTREE:
			XAnimCloneAnimTree( (const XAnimTree *)args[1], (XAnimTree *)args[2] );
			return 0;
		case CG_DOBJDUMPINFO:
			if ( com_developer->integer )
				DObjDumpInfo( (DObj *)args[1] );
			return 0;
		case CG_STATMON_WARNING:
			StatMon_Warning( args[1], args[2], (const char *)args[3] );
			return 0;
		case CG_GETSTATSARRAY:
			StatMon_GetStatsArray( (const statmonitor_t **)args[1], (int *)args[2] );
			return 0;
		case CG_Z_MALLOCINTERNAL:
			return (int)Z_MallocInternal( args[1] );
		case CG_Z_FREEINTERNAL:
			Z_FreeInternal( (void *)args[1] );
			return 0;
		case CG_ADD_DEBUG_LINE:
			CL_AddDebugLine(
				(const float *)args[1], (const float *)args[2], (const float *)args[3],
				args[4], args[5], 0 );
			return 0;
		case CG_GETWEAPONINFOMEMORY:
			return (int)Com_GetWeaponInfoMemory( args[1], (int *)args[2], 2 );
		case CG_FREEWEAPONINFOMEMORY:
			Com_FreeWeaponInfoMemory( 2, args[1] );
			return 0;
		case CG_HUNK_ALLOCINTERNAL:
			return (int)Hunk_AllocInternal( args[1] );
		case CG_HUNKALLOCLOWINTERNAL:
			return (int)Hunk_AllocLowInternal( args[1] );
		case CG_HUNK_ALLOCALIGNINTERNAL:
			return (int)Hunk_AllocAlignInternal( args[1], args[2] );
		case CG_HUNKALLOCLOWALIGNINTERNAL:
			return (int)Hunk_AllocLowAlignInternal( args[1], args[2] );
		case CG_GETNUMSCRIPTVARS:
			return Scr_GetNumScriptVars();
		case CG_GETNUMSCRIPTTHREADS:
			return Scr_GetNumScriptThreads();
		case CG_GETSTRINGUSAGE:
			return Scr_GetStringUsage();
		case CG_FX_REGISTEREFFECT:
			return FX_RegisterEffect( (char *)args[1] );
		case CG_FX_GETBONEINDEX:
			return FX_GetBoneIndex( args[1], (const char *)args[2] );
		case CG_FX_PLAYSIMPLEEFFECT:
			FX_PlaySimpleEffect( (char *)args[1], (float *)args[2] );
			return 0;
		case CG_FX_PLAYEFFECT:
			FX_PlayEffect( (char *)args[1], (float *)args[2], (const float *)args[3] );
			return 0;
		case CG_FX_PLAYBOLTEDEFFECT:
			FX_PlayEntityEffect( (char *)args[1], (float *)args[2], (float (*)[3])args[3], (const struct SFxBoltInfo *)args[4] );
			return 0;
		case CG_FX_PLAYSIMPLEEFFECTID:
			FX_PlaySimpleEffectID( args[1], (float *)args[2] );
			return 0;
		case CG_FX_PLAYEFFECTID:
			FX_PlayEffectID( args[1], (float *)args[2], (const float *)args[3] );
			return 0;
		case CG_FX_PLAYENTITYEFFECTID:
			FX_PlayEntityEffectID( args[1], (float *)args[2], (float (*)[3])args[3], (const struct SFxBoltInfo *)args[4] );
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
		{
			float zfar = ( (double (*)())re.GetFarPlaneDist )();
			FX_AdjustCamera( (refdef_t *)args[1], zfar );
			return 0;
		}
		case CG_CAPTURNRATE:
			cl.cgameMaxPitchSpeed = VMF( 1 );
			cl.cgameMaxYawSpeed = VMF( 2 );
			return 0;
		case CG_SETVIEWANGLES:
			VectorCopy( (const float *)args[1], cl.viewangles );
			return 0;
		case CG_SYNCTIMES:
			if ( cls.state == CA_ACTIVE )
				CL_FirstSnapshot();
			return 0;
		case CG_EXECUTESTRING:
			Cmd_ExecuteString( (const char *)args[1] );
			return 0;
		default:
			Com_Error( ERR_DROP, "\x15" "Bad cgame system trap: %i", *args );
	}

	return 0;
}

#undef VMF

void CL_UpdateLevelHunkUsage( void ) {
	const char      *memlistfile = "hunkusage.dat";
	fileHandle_t    handle;
	char            *buf;
	char            *outbuf;
	char            *buftrav;
	char            *token;
	char            outstr[256];
	int             len;
	int             memusage;

	memusage = com_hunkMeminfoRunningTotal;

	len = FS_FOpenFileByMode( memlistfile, &handle, FS_READ );
	if ( len >= 0 ) {
		buf = (char *)Z_MallocInternal( len + 1 );
		memset( buf, 0, len + 1 );
		outbuf = (char *)Z_MallocInternal( len + 1 );
		memset( outbuf, 0, len + 1 );

		FS_Read( buf, len, handle );
		FS_FCloseFile( handle );

		buftrav = buf;
		outbuf[0] = '\0';

		while ( ( token = Com_Parse( &buftrav ) ) != 0 && token[0] ) {
			if ( !Q_strcasecmp( token, cl.mapname ) ) {
				token = Com_Parse( &buftrav );
				if ( token && token[0] ) {
					if ( atoi( token ) == memusage ) {
						Z_FreeInternal( buf );
						Z_FreeInternal( outbuf );
						return;
					}
				}
			} else {
				Q_strcat( outbuf, len + 1, token );
				Q_strcat( outbuf, len + 1, " " );
				token = Com_Parse( &buftrav );
				if ( token && token[0] ) {
					Q_strcat( outbuf, len + 1, token );
					Q_strcat( outbuf, len + 1, "\n" );
				} else {
					Com_Error( ERR_DROP, "EXE_ERR_HUNGUSAGE_CORRUPT" );
				}
			}
		}

		handle = FS_FOpenFileWrite( memlistfile );
		if ( handle < 0 ) {
			Com_Error( ERR_DROP,
					   va( "EXE_ERR_CANT_CREATE" "\x15" "%s", memlistfile ) );
		}

		len = strlen( outbuf );
		if ( FS_Write( outbuf, len, handle ) != len ) {
			Com_Error( ERR_DROP,
					   va( "EXE_ERR_CANT_WRITE" "\x15" "%s", memlistfile ) );
		}
		FS_FCloseFile( handle );

		Z_FreeInternal( buf );
		Z_FreeInternal( outbuf );
	}

	FS_FOpenFileByMode( memlistfile, &handle, FS_APPEND );
	if ( handle < 0 ) {
		Com_Error( ERR_DROP, "EXE_ERR_HUNKUSAGE_CANT_WRITE" );
	}
	Com_sprintf( outstr, sizeof( outstr ), "%s %i\n", cl.mapname, memusage );
	FS_Write( outstr, strlen( outstr ), handle );
	FS_FCloseFile( handle );

	if ( FS_FOpenFileByMode( memlistfile, &handle, FS_READ ) >= 0 ) {
		FS_FCloseFile( handle );
	}
}


void CL_InitCGame( void ) {
	int start;
	int msec;
	const char *info;
	const char *mapname;
	int apiVersion;

	start = Sys_Milliseconds();

	if ( !com_sv_running->integer ) {
		Com_InitDObj();
	}

	XAnimSetUser( 0 );

	Con_Close();

	info = &cl.gameState.stringData[cl.gameState.stringOffsets[0]];
	mapname = Info_ValueForKey( info, "mapname" );
	Com_sprintf( cl.mapname, sizeof( cl.mapname ), "maps/mp/%s.bsp", mapname );

	cgvm = VM_Create( "cgame", CL_CgameSystemCalls );
	if ( !cgvm ) {
		Com_Error( ERR_DROP, "\x15VM_Create on cgame failed" );
	}

	apiVersion = VM_Call( cgvm, CG_GETAPIVERSION );
	if ( apiVersion != CG_API_VERSION ) {
		Com_Error( ERR_FATAL, "\x15" "cgame is version %d, expected %d", apiVersion, CG_API_VERSION );
	}

	cls.state = CA_LOADING;

	VM_Call( cgvm, CG_SCRIPT_HOOK, Scr_NearHook( 0 ) );
	VM_Call( cgvm, CG_INIT, clc.serverMessageSequence, clc.lastExecutedServerCommand, clc.clientNum );

	cls.state = CA_PRIMED;

	msec = Sys_Milliseconds() - start;
	Com_Printf( "CL_InitCGame: %5.2f seconds\n", (double)msec * 0.001 );

	re.EndRegistration();

	if ( sys_info.sysMB > 100663296 ) {   /* 96 MB */
		Com_TouchMemory();
	}

	Con_ClearNotify();
	Con_ClearSubtitles();

	CL_UpdateLevelHunkUsage();
}

qboolean CL_GameCommand( void ) {
	if ( !cgvm ) {
		return qfalse;
	}

	return VM_Call( cgvm, CG_CONSOLE_COMMAND );
}

void CL_CGameRendering( int stereoFrame, qboolean draw ) {
	VM_Call( cgvm, CG_DRAW_ACTIVE_FRAME, cl.serverTime, stereoFrame, clc.demoplaying, 0, 0, draw );
}

#define RESET_TIME              500

#define SNAPFLAG_NOT_ACTIVE     2

void CL_AdjustTimeDelta( void ) {
	int newDelta;
	int deltaDelta;
	int frameTime;

	cl.newSnapshots = qfalse;

	if ( clc.demoplaying ) {
		return;
	}

	newDelta = cl.snap.serverTime - cls.realtime;
	deltaDelta = newDelta - cl.serverTimeDelta;

	if ( deltaDelta > 0 ) {
		// a late snapshot only counts for the time it was late by
		frameTime = cl.snap.serverTime - cl.oldSnapServerTime;
		if ( (unsigned)frameTime <= RESET_TIME ) {
			deltaDelta -= frameTime;
			if ( deltaDelta < 0 ) {
				deltaDelta = 0;
			}
			if ( !frameTime ) {
				cl.serverTimeDelta = newDelta;
				cl.oldServerTime = cl.snap.serverTime;
				cl.serverTime = cl.snap.serverTime;
			}
		}
	} else {
		deltaDelta = -deltaDelta;
	}

	if ( deltaDelta > RESET_TIME ) {
		cl.serverTimeDelta = newDelta;
		cl.oldServerTime = cl.snap.serverTime;
		cl.serverTime = cl.snap.serverTime;
		if ( cl_showTimeDelta->integer ) {
			Com_Printf( "<RESET> " );
		}
	} else if ( deltaDelta > 100 ) {
		if ( cl_showTimeDelta->integer ) {
			Com_Printf( "<FAST> " );
		}
		cl.serverTimeDelta = ( cl.serverTimeDelta + newDelta ) >> 1;
	} else {
		if ( com_timescale->value == 0 || com_timescale->value == 1 ) {
			if ( cl.extrapolatedSnapshot ) {
				cl.extrapolatedSnapshot = qfalse;
				cl.serverTimeDelta -= 2;
			} else {
				cl.serverTimeDelta++;
			}
		}
	}

	if ( cl_showTimeDelta->integer ) {
		Com_Printf( "%i ", cl.serverTimeDelta );
	}
}

void CL_FirstSnapshot( void ) {
	if ( cl.snap.snapFlags & SNAPFLAG_NOT_ACTIVE ) {
		return;
	}

	cls.state = CA_ACTIVE;

	cl.serverTimeDelta = cl.snap.serverTime - cls.realtime;
	cl.oldServerTime = cl.snap.serverTime;

	clc.timeDemoBaseTime = cl.snap.serverTime;

	if ( *cl_activeAction->string ) {
		Cbuf_AddText( cl_activeAction->string );
		Cbuf_AddText( "\n" );
		Cvar_Set( "activeAction", "" );
	}
}

/*
==================
CL_TimeDemoLogBaseName

The map name without its path and extension
==================
*/
static const char *CL_TimeDemoLogBaseName( void ) {
	const char *walk;
	const char *basename;
	const char *ext;
	char *result;

	ext = NULL;
	basename = cl.mapname;
	for ( walk = cl.mapname; *walk; walk++ ) {
		if ( *walk == '/' || *walk == '\\' ) {
			basename = walk + 1;
			ext = NULL;
		} else if ( *walk == '.' ) {
			ext = walk;
		}
	}
	if ( !ext ) {
		return basename;
	}
	result = va( "%s", basename );
	result[ext - basename] = 0;
	return result;
}

/*
==================
CL_UpdateTimeDemo

Logs the time of every timedemo frame to demos/timedemo_<map>_mode_<mode>.csv
==================
*/
void CL_UpdateTimeDemo( void ) {
	int now;

	if ( !clc.timeDemoLog ) {
		clc.timeDemoLog = FS_FOpenFileWrite( va( "demos/timedemo_%s_mode_%i.csv",
			CL_TimeDemoLogBaseName(), Cvar_VariableIntegerValue( "r_mode" ) ) );
	}

	now = Sys_Milliseconds();
	if ( !clc.timeDemoStart ) {
		clc.timeDemoStart = now;
	} else {
		FS_Printf( clc.timeDemoLog, "%i,%i\n", clc.timeDemoFrames, now - clc.timeDemoPrev );
	}
	clc.timeDemoPrev = now;
	clc.timeDemoFrames++;
	cl.serverTime = clc.timeDemoBaseTime + clc.timeDemoFrames * 50;
}

void CL_SetCGameTime( void ) {
	int tn;

	if ( cls.state != CA_ACTIVE ) {
		if ( cls.state != CA_PRIMED ) {
			return;
		}
		if ( clc.demoplaying ) {
			if ( !clc.firstDemoFrameSkipped ) {
				clc.firstDemoFrameSkipped = qtrue;
				return;
			}
			CL_ReadDemoMessage();
		}
		if ( cl.newSnapshots ) {
			cl.newSnapshots = qfalse;
			CL_FirstSnapshot();
		}
		if ( cls.state != CA_ACTIVE ) {
			return;
		}
	}

	if ( !cl.snap.valid ) {
		Com_Error( ERR_DROP, "\x15" "CL_SetCGameTime: !cl.snap.valid" );
	}

	if ( sv_paused->integer && cl_paused->integer && com_sv_running->integer ) {
		return;
	}

	if ( cl.snap.serverTime < cl.oldFrameServerTime ) {
		if ( !Q_stricmp( cls.servername, "localhost" ) ) {
			CL_FirstSnapshot();
		} else {
			Com_Error( ERR_DROP,
					   "\x15" "cl.snap.serverTime < cl.oldFrameServerTime" );
		}
	}
	cl.oldFrameServerTime = cl.snap.serverTime;

	if ( clc.demoplaying && cl_freezeDemo->integer ) {
	} else {
		tn = cl_timeNudge->integer;
		if ( tn < -30 ) {
			tn = -30;
		} else if ( tn > 30 ) {
			tn = 30;
		}

		cl.serverTime = cls.realtime + cl.serverTimeDelta - tn;

		if ( cl.serverTime < cl.oldServerTime ) {
			cl.serverTime = cl.oldServerTime;
		}
		cl.oldServerTime = cl.serverTime;

		if ( cls.realtime + cl.serverTimeDelta >= cl.snap.serverTime - 5 ) {
			cl.extrapolatedSnapshot = qtrue;
		}
	}

	if ( cl.newSnapshots ) {
		CL_AdjustTimeDelta();
	}

	if ( !clc.demoplaying ) {
		return;
	}

	if ( cl_timedemo->integer ) {
		CL_UpdateTimeDemo();
	}

	while ( cl.serverTime >= cl.snap.serverTime ) {
		CL_ReadDemoMessage();
		if ( cls.state != CA_ACTIVE ) {
			return;
		}
	}
}


/*
=================
CL_DrawString

Draws a string through the cgame, for the profile displays
=================
*/
int CL_DrawString( int x, int y, const char *text, int shadow, int charWidth, int charHeight, int maxChars ) {
	int result;

	result = (int)cgvm;
	if ( cgvm )
		return VM_Call( cgvm, CG_PROFILE_DRAW_TRAP, x, y, text, shadow, charWidth, charHeight, maxChars );
	return result;
}

int CL_SaveCgameState( void *buffer, int size ) {
	int used;

	used = re.SaveFogState( buffer, size );
	return used + VM_Call( cgvm, CG_SAVE_STATE, (char *)buffer + used, size - used );
}

int CL_RestoreCgameState( void *buffer, int size ) {
	int used;

	used = re.RestoreFogState( buffer, size );
	return used + VM_Call( cgvm, CG_RESTORE_STATE, (char *)buffer + used, size - used );
}

/*
====================
CL_LookupColor

Color codes 0 to 7 come from the color table; 8 and 9 are the team colors
====================
*/
void CL_LookupColor( byte c, vec4_t color ) {
	unsigned int index;

	index = (byte)ColorIndex( c );
	if ( index < 8 ) {
		Vector4Copy( g_color_table[index], color );
		return;
	}

	switch ( c ) {
		case COLOR_ALLIES:
			Vector4Copy( cl.color_allies, color );
			break;
		case COLOR_AXIS:
			Vector4Copy( cl.color_axis, color );
			break;
		default:
			color[0] = 1.0f;
			color[1] = 1.0f;
			color[2] = 1.0f;
			color[3] = 1.0f;
			break;
	}
}

static void CL_UpdateColorInternal( const char *cvarName, float *color ) {
	char buffer[MAX_STRING_CHARS];
	int  i;

	Cvar_VariableStringBuffer( cvarName, buffer, sizeof( buffer ) );
	if ( buffer[0] ) {
		sscanf( buffer, "%f %f %f", &color[0], &color[1], &color[2] );
	} else {
		color[0] = 1.0f;
		color[1] = 1.0f;
		color[2] = 1.0f;
	}
	color[3] = 1.0f;

	for ( i = 0; i < 3; i++ ) {
		color[i] = color[i] < 0.0f ? 0.0f : ( color[i] > 1.0f ? 1.0f : color[i] );
	}
}

/*
====================
CL_UpdateColor

Reads the team colors the game sets in g_TeamColor_Allies and g_TeamColor_Axis
====================
*/
void CL_UpdateColor( void ) {
	CL_UpdateColorInternal( "g_TeamColor_Allies", cl.color_allies );
	CL_UpdateColorInternal( "g_TeamColor_Axis", cl.color_axis );
	RB_UpdateColor( cl.color_allies, cl.color_axis );
}

void CL_GetGameState( gameState_t *gs ) {
	*gs = cl.gameState;
}

static void CL_GetGlconfig( glconfig_t *config ) {
	*config = cls.glconfig;
}

void CL_ShutdownCGame( void ) {
	Com_UnloadSoundAliases( SND_LOCALE_INGAME );

	cls.keyCatchers &= ~KEYCATCH_CGAME;

	if ( !cgvm ) {
		return;
	}

	VM_Call( cgvm, CG_SHUTDOWN );
	VM_Free( cgvm );
	cgvm = NULL;
}
