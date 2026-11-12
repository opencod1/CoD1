#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "../botlib/l_script.h"
#include "cl_vm.h"
#include "../universal/com_sndalias.h"
#include "../script/scr_local.h"

vm_t    *uivm = NULL;

void SV_GetRestartSaveGame( char *filename );

static void CL_GetGlconfigUI( glconfig_t *config ) {
	*config = cls.glconfig;
}

static void GetClipboardDataUI( char *buf, int buflen ) {
	char *cbd;

	cbd = Sys_GetClipboardData();
	if ( !cbd ) {
		*buf = 0;
		return;
	}
	Q_strncpyz( buf, cbd, buflen );
	Z_FreeInternal( cbd );
}

void Key_KeynumToStringBuf( int keynum, char *buf, int buflen ) {
	char *value;

	value = Key_KeynumToString( keynum, qtrue );
	Q_strncpyz( buf, value, buflen );
}

void Key_GetBindingBuf( int keynum, char *buf, int buflen ) {
	char *value;

	if ( keynum == -1 )
		value = "";
	else
		value = Key_GetBinding( keynum );

	if ( value ) {
		Q_strncpyz( buf, value, buflen );
	} else {
		*buf = 0;
	}
}

int Key_GetCatcher( void ) {
	return cls.keyCatchers;
}

void Key_SetCatcher( int catcher ) {
	cls.keyCatchers = catcher;
}

static int GetConfigString( int index, char *buf, int size ) {
	const char *s;

	if ( index < 0 || index >= MAX_CONFIGSTRINGS )
		return 0;

	s = SL_ConvertToString( cl.configstrings[index] );
	if ( !s[0] ) {
		if ( size )
			*buf = 0;
		return 0;
	}

	Q_strncpyz( buf, s, size );
	return 1;
}

static int FloatAsInt( float f ) {
	int temp;

	*(float *)&temp = f;
	return temp;
}

/* reads the float straight out of args[] */
#define VMF( x )    ( (float *)args )[x]

int CL_UISystemCalls( int *args ) {
	switch ( args[0] ) {
	case UI_ERROR:
		Com_Error( ERR_DROP, "\x15%s", (const char *) args[1] );
	case UI_PRINT:
		Com_Printf( "%s", (const char *) args[1] );
		return 0;
	case UI_GETLANGUAGENAME:
		return (int)SEH_GetLanguageName( args[1] );
	case UI_VERIFYLANGUAGESELECTION:
		return SEH_VerifyLanguageSelection( args[1] );
	case UI_MILLISECONDS:
		return Sys_Milliseconds();

	case UI_CVAR_REGISTER:
		Cvar_Register( (vmCvar_t *) args[1], (const char *) args[2],
		               (const char *) args[3], args[4] );
		return 0;
	case UI_CVAR_UPDATE:
		Cvar_Update( (vmCvar_t *) args[1] );
		return 0;
	case UI_CVAR_SET:
		Cvar_Set( (const char *) args[1], (const char *) args[2] );
		return 0;
	case UI_CVAR_VARIABLEVALUE:
		return FloatAsInt( Cvar_VariableValue( (const char *) args[1] ) );
	case UI_CVAR_VARIABLESTRINGBUFFER:
		Cvar_VariableStringBuffer( (const char *) args[1], (char *) args[2], args[3] );
		return 0;
	case UI_CVAR_SETVALUE:
		Cvar_SetValue( (const char *) args[1], VMF( 2 ) );
		return 0;
	case UI_CVAR_RESET:
		Cvar_Reset( (const char *) args[1] );
		return 0;
	case UI_CVAR_CREATE:
		Cvar_Get( (const char *) args[1], (const char *) args[2], args[3] );
		return 0;
	case UI_CVAR_INFOSTRINGBUFFER:
		Cvar_InfoStringBuffer( args[1], (char *) args[2], args[3] );
		return 0;

	case UI_ARGC:
		return Cmd_Argc();
	case UI_ARGV:
		Cmd_ArgvBuffer( args[1], (char *) args[2], args[3] );
		return 0;
	case UI_CMD_EXECUTETEXT:
		Cbuf_ExecuteText( args[1], (const char *) args[2] );
		return 0;

	case UI_FS_FOPENFILE:
		return FS_FOpenFileByMode( (const char *) args[1], (int *) args[2], args[3] );
	case UI_FS_READ:
		FS_Read( (void *) args[1], args[2], args[3] );
		return 0;
	case UI_FS_SEEK:
		FS_Seek( args[1], args[2], args[3] );
		return 0;
	case UI_FS_WRITE:
		FS_Write( (const void *) args[1], args[2], args[3] );
		return 0;
	case UI_FS_FCLOSEFILE:
		FS_FCloseFile( args[1] );
		return 0;
	case UI_FS_GETFILELIST:
		return FS_GetFileList( (const char *) args[1], (const char *) args[2],
		                       (char *) args[3], args[4] );
	case UI_FS_DELETE:
		return FS_Delete( (const char *) args[1] );
	case UI_FS_COPYFILE:
		FS_Copyfiles( (const char *) args[1], (const char *) args[2] );
		return 0;

	case UI_R_REGISTERMODEL:
		return re.RegisterModel( (const char *) args[1], args[2] );
	case UI_R_REGISTERSHADERNOMIP:
		return re.RegisterShaderNoMip( (const char *) args[1], args[2] );
	case UI_R_CLEARSCENE:
		re.ClearScene();
		return 0;
	case UI_R_ADDREFENTITYTOSCENE:
		re.AddRefEntityToScene( (const void *) args[1], 0 );
		return 0;
	case UI_R_ADDPOLYTOSCENE:
		re.AddPolyToScene( args[1], args[2], (const void *) args[3] );
		return 0;
	case UI_R_ADDPOLYSTOSCENE:
		re.AddPolysToScene( args[1], args[2], (const void *) args[3], args[4] );
		return 0;
	case UI_R_ADDLIGHTTOSCENE:
		re.AddLightToScene( (const float *) args[1], VMF( 2 ),
		                    VMF( 3 ), VMF( 4 ), VMF( 5 ) );
		return 0;
	case UI_R_ADDCORONATOSCENE:
		re.AddCoronaToScene( (const float *) args[1], VMF( 2 ),
		                     VMF( 3 ), VMF( 4 ), VMF( 5 ),
		                     args[6], args[7] );
		return 0;
	case UI_R_RENDERSCENE:
		re.RenderScene( (const void *) args[1] );
		return 0;
	case UI_R_SETCOLOR:
		re.SetColor( (const float *) args[1] );
		return 0;
	case UI_R_DRAWSTRETCHPIC:
		re.StretchPic( VMF( 1 ), VMF( 2 ), VMF( 3 ),
		               VMF( 4 ), VMF( 5 ), VMF( 6 ),
		               VMF( 7 ), VMF( 8 ), args[9] );
		return 0;
	case UI_R_MODELBOUNDS:
		re.ModelBounds( args[1], (float *) args[2], (float *) args[3] );
		return 0;

	case UI_UPDATESCREEN:
		SCR_UpdateScreen();
		return 0;
	case UI_COM_SOUNDALIASSTRING:
		return (int)Com_SoundAliasString( (const char *) args[1], 0 );
	case UI_MSS_PLAYLOCALSOUNDALIAS:
		MSS_PlayLocalSoundAlias( 0, args[1] );
		return 0;
	case UI_MSS_FADEALLSOUNDS:
		MSS_FadeAllSounds( VMF( 1 ), args[2] );
		return 0;

	case UI_KEY_KEYNUMTOSTRINGBUF:
		Key_KeynumToStringBuf( args[1], (char *) args[2], args[3] );
		return 0;
	case UI_KEY_GETBINDINGBUF:
		Key_GetBindingBuf( args[1], (char *) args[2], args[3] );
		return 0;
	case UI_KEY_SETBINDING:
		Key_SetBinding( args[1], (const char *) args[2] );
		return 0;
	case UI_KEY_ISDOWN:
		return Key_IsDown( args[1] );
	case UI_KEY_GETOVERSTRIKEMODE:
		return Key_GetOverstrikeMode();
	case UI_KEY_SETOVERSTRIKEMODE:
		Key_SetOverstrikeMode( args[1] );
		return 0;
	case UI_KEY_CLEARSTATES:
		Key_ClearStates();
		return 0;
	case UI_KEY_GETCATCHER:
		return Key_GetCatcher();
	case UI_KEY_SETCATCHER:
		Key_SetCatcher( args[1] );
		return 0;

	case UI_GETCLIPBOARDDATA:
		GetClipboardDataUI( (char *) args[1], args[2] );
		return 0;
	case UI_GETGLCONFIG:
		CL_GetGlconfigUI( (glconfig_t *) args[1] );
		return 0;
	case UI_GETCONFIGSTRING:
		return GetConfigString( args[1], (char *) args[2], args[3] );

	case UI_MEMORY_REMAINING:
		return Hunk_MemoryRemaining();

	case UI_R_REGISTERFONT:
		re.RegisterFont( (const char *)args[1], args[2], (void *)args[3], args[4] );
		return 0;
	case UI_R_TEXT_WIDTH:
		return re.Text_Width( (const char *)args[1], args[2], VMF( 3 ), 0.0f, args[4] );
	case UI_R_TEXT_HEIGHT:
		return re.Text_Height( args[1], VMF( 2 ) );
	case UI_R_TEXT_PAINT:
		re.Text_Paint( VMF( 1 ), VMF( 2 ), args[3], VMF( 4 ), (const float *)args[5], (const char *)args[6], VMF( 7 ), args[8], args[9] );
		return 0;
	case UI_R_TEXT_PAINTWITHCURSOR:
		( (void (*)( int, int, int, int, int, int, int, char, int, int, int ))re.Text_PaintWithCursor )(
		                         args[1], args[2], args[3], args[4],
		                         args[5], args[6], args[7],
		                         (char) args[8], 0,
		                         args[9], args[10] );
		return 0;

	case UI_SE_TRANSLATEREFERENCE:
		return (int)SEH_StringEd_GetString( (const char *) args[1] );
	case UI_SE_LOCALIZEMESSAGE:
		return (int) SEH_LocalizeTextMessage( (char *) args[1], (const char *) args[2], 0 );

	case UI_MEMSET:
		return (int) memset( (void *) args[1], args[2], (size_t) args[3] );
	case UI_MEMCPY:
		return (int) memcpy( (void *) args[1], (const void *) args[2], (size_t) args[3] );
	case UI_STRNCPY:
		return (int) strncpy( (char *) args[1], (const char *) args[2], (size_t) args[3] );

	case UI_SIN:
		return FloatAsInt( (float) sin( VMF( 1 ) ) );
	case UI_COS:
		return FloatAsInt( (float) cos( VMF( 1 ) ) );
	case UI_ATAN2:
		return FloatAsInt( (float) atan2( VMF( 1 ), VMF( 2 ) ) );
	case UI_SQRT:
		return FloatAsInt( (float) sqrt( VMF( 1 ) ) );
	case UI_FLOOR:
		return FloatAsInt( (float) floor( VMF( 1 ) ) );
	case UI_CEIL:
		return FloatAsInt( (float) ceil( VMF( 1 ) ) );

	case UI_PC_ADD_GLOBAL_DEFINE:
		return PC_AddGlobalDefine( (const char *) args[1] );
	case UI_PC_LOADSOURCE:
		return PC_LoadSourceHandle( (const char *) args[1] );
	case UI_PC_FREESOURCE:
		return PC_FreeSourceHandle( args[1] );
	case UI_PC_READTOKEN:
		return PC_ReadTokenHandle( args[1], (pc_token_t *) args[2] );
	case UI_PC_SOURCEFILEANDLINE:
		return PC_SourceFileAndLine( args[1], (char *) args[2], (int *) args[3] );
	case UI_REALTIME:
		return Com_RealTime( (qtime_t *)args[1] );

	case UI_CIN_PLAYCINEMATIC:
		Com_DPrintf( "UI_CIN_PlayCinematic\n" );
		return CIN_PlayCinematic( (const char *) args[1], args[2], args[3],
		                          args[4], args[5], args[6] );
	case UI_CIN_STOPCINEMATIC:
		return CIN_StopCinematic( args[1] );
	case UI_CIN_RUNCINEMATIC:
		return CIN_RunCinematic( args[1] );
	case UI_CIN_DRAWCINEMATIC:
		CIN_DrawCinematic( args[1] );
		return 0;
	case UI_CIN_SETEXTENTS:
		CIN_SetExtents( args[1], args[2], args[3], args[4], args[5] );
		return 0;

	case UI_Z_MALLOCINTERNAL:
		return (int) Z_MallocInternal( args[1] );
	case UI_Z_FREEINTERNAL:
		Z_FreeInternal( (void *) args[1] );
		return 0;

	case UI_HUNK_USED:
		return com_hunkMeminfoRunningTotal;
	case UI_GET_RESTART_SAVEGAME:
		SV_GetRestartSaveGame( (char *) args[1] );
		return 0;

	default:
		Com_Error( ERR_DROP, "\x15" "Bad UI system trap: %i", args[0] );
		return 0;
	}
}

void CL_ShutdownUI( void ) {
	cls.keyCatchers &= ~KEYCATCH_UI;
	cls.uiStarted = 0;

	if ( !uivm ) {
		return;
	}

	VM_Call( uivm, UI_SHUTDOWN );
	VM_Free( uivm );
	uivm = NULL;

	Com_UnloadSoundAliases( SND_LOCALE_MENU );
}

void CL_InitUI( void ) {
	int version;

	Com_LoadSoundAliases( "menu", 0 );

	uivm = VM_Create( "ui", CL_UISystemCalls );
	if ( !uivm ) {
		Com_Error( ERR_FATAL, "\x15VM_Create on UI failed" );
	}

	version = VM_Call( uivm, UI_GETAPIVERSION );
	if ( version != UI_API_VERSION ) {
		Com_Error( ERR_FATAL, "\x15User Interface is version %d, expected %d",
		           version, UI_API_VERSION );
	}

	VM_Call( uivm, UI_INIT );
}

/*
====================
UI_GameCommand

See if the current console command is claimed by the ui
====================
*/
int UI_GameCommand( void ) {
	if ( !uivm ) {
		return qfalse;
	}

	return VM_Call( uivm, UI_CONSOLE_COMMAND, cls.realtime );
}
