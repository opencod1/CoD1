#ifdef SINGLEPLAYER
#include "server.h"

#define MAX_CMD_BUFFER  16384
#else
#include "../server_mp/server.h"
#include "pb_engine.h"
#endif

static int cmd_wait;
cmd_t cmd_text;
static byte cmd_text_buf[MAX_CMD_BUFFER];

static int cmd_argc;
static char *cmd_argv[MAX_STRING_TOKENS];
static char cmd_tokenized[BIG_INFO_STRING + MAX_STRING_TOKENS];

typedef struct cmd_function_s {
	struct cmd_function_s   *next;
	char                    *name;
	xcommand_t function;
} cmd_function_t;

#ifdef SINGLEPLAYER
static const char      *cmd_cmd;            // the original command we received (no token processing)
static cmd_function_t  *sv_cmd_functions;   // server commands, run from the server command buffer
static cmd_function_t  *cmd_functions;

cmd_t sv_cmd_text;
static byte sv_cmd_text_buf[MAX_CMD_BUFFER];
#else
static cmd_function_t  *cmd_functions;
#endif

void Cmd_Wait_f( void ) {
	if ( Cmd_Argc() == 2 ) {
		cmd_wait = atoi( Cmd_Argv( 1 ) );
	} else {
		cmd_wait = 1;
	}
}

void Cbuf_Init( void ) {
	cmd_text.data = cmd_text_buf;
	cmd_text.maxsize = MAX_CMD_BUFFER;
	cmd_text.cursize = 0;
#ifdef SINGLEPLAYER
	sv_cmd_text.data = sv_cmd_text_buf;
	sv_cmd_text.maxsize = MAX_CMD_BUFFER;
	sv_cmd_text.cursize = 0;
#endif
}

void Cbuf_AddText( const char *text ) {
	int l;

	l = strlen( text );

	if ( cmd_text.cursize + l >= cmd_text.maxsize ) {
		Com_Printf( "Cbuf_AddText: overflow\n" );
		return;
	}
	memcpy( &cmd_text.data[cmd_text.cursize], text, l );
	cmd_text.cursize += l;
}

void Cbuf_InsertText( const char *text ) {
	int len;
	int i;

	len = strlen( text ) + 1;
	if ( len + cmd_text.cursize > cmd_text.maxsize ) {
		Com_Printf( "Cbuf_InsertText overflowed\n" );
		return;
	}

	for ( i = cmd_text.cursize - 1 ; i >= 0 ; i-- ) {
		cmd_text.data[ i + len ] = cmd_text.data[ i ];
	}

	memcpy( cmd_text.data, text, len - 1 );

	cmd_text.data[ len - 1 ] = '\n';

	cmd_text.cursize += len;
}

void Cbuf_ExecuteText( int exec_when, const char *text ) {
	switch ( exec_when ) {
	case EXEC_NOW:
		if ( text && strlen( text ) > 0 ) {
			Cmd_ExecuteString( text );
		} else {
			Cbuf_Execute();
		}
		break;
	case EXEC_INSERT:
		Cbuf_InsertText( text );
		break;
	case EXEC_APPEND:
		Cbuf_AddText( text );
		break;
	default:
		Com_Error( ERR_FATAL, "\x15" "Cbuf_ExecuteText: bad exec_when" );
	}
}

#ifdef SINGLEPLAYER
/*
============
Cbuf_AddServerText_f

The client side of a server command: the whole command line goes to the
server command buffer, which runs it between server frames
============
*/
static void Cbuf_AddServerText_f( void ) {
	const char *text;
	int l;

	text = cmd_cmd;
	l = strlen( text );

	if ( sv_cmd_text.cursize + l + 1 >= sv_cmd_text.maxsize ) {
		Com_Printf( "Cbuf_AddServerText_f: overflow\n" );
		return;
	}
	memcpy( &sv_cmd_text.data[sv_cmd_text.cursize], text, l );
	sv_cmd_text.cursize += l;
	sv_cmd_text.data[sv_cmd_text.cursize] = '\n';
	sv_cmd_text.cursize++;
}

void Cmd_ExecuteServerString( const char *text ) {
	cmd_function_t  *cmd, **prev;

	cmd_cmd = text;
	Cmd_TokenizeString( text );
	if ( !Cmd_Argc() ) {
		return;
	}

	for ( prev = &sv_cmd_functions ; *prev ; prev = &cmd->next ) {
		cmd = *prev;
		if ( !Q_stricmp( cmd_argv[0], cmd->name ) ) {
			// rearrange the links so that the command will be
			// near the head of the list next time it is used
			*prev = cmd->next;
			cmd->next = sv_cmd_functions;
			sv_cmd_functions = cmd;

			if ( cmd->function ) {
				cmd->function();
			}
			return;
		}
	}
}

/*
============
Cbuf_SV_Execute

Runs the server command buffer; held while a server frame is in progress
============
*/
void Cbuf_SV_Execute( void ) {
	int i;
	char    *text;
	char line[MAX_CMD_LINE];
	int quotes;

	if ( com_sv_running && com_sv_running->integer && sv_frameStarted ) {
		return;
	}

	while ( sv_cmd_text.cursize ) {
		text = (char *)sv_cmd_text.data;

		quotes = 0;
		for ( i = 0 ; i < sv_cmd_text.cursize ; i++ ) {
			if ( text[i] == '"' ) {
				quotes++;
			}
			if ( !( quotes & 1 ) &&  text[i] == ';' ) {
				break;
			}
			if ( text[i] == '\n' || text[i] == '\r' ) {
				break;
			}
		}

		if ( i >= ( MAX_CMD_LINE - 1 ) ) {
			i = MAX_CMD_LINE - 1;
		}

		memcpy( line, text, i );
		line[i] = 0;

		if ( i == sv_cmd_text.cursize ) {
			sv_cmd_text.cursize = 0;
		} else {
			i++;
			sv_cmd_text.cursize -= i;
			memmove( text, text + i, sv_cmd_text.cursize );
		}

		Cmd_ExecuteServerString( line );
	}
}

/*
============
Cmd_AddServerCommand

A command the client forwards to the server command buffer
============
*/
void    Cmd_AddServerCommand( const char *cmd_name, xcommand_t function ) {
	cmd_function_t  *cmd;

	Cmd_AddCommand( cmd_name, Cbuf_AddServerText_f );

	for ( cmd = sv_cmd_functions ; cmd ; cmd = cmd->next ) {
		if ( !strcmp( cmd_name, cmd->name ) ) {
			if ( function != NULL ) {
				Com_Printf( "Cmd_AddServerCommand: %s already defined\n", cmd_name );
			}
			return;
		}
	}

	cmd = Z_MallocInternal( sizeof( cmd_function_t ) );
	cmd->name = CopyStringInternal( cmd_name );
	cmd->function = function;
	cmd->next = sv_cmd_functions;
	sv_cmd_functions = cmd;
}
#endif
void Cbuf_Execute( void ) {
	int i;
	char    *text;
	char line[MAX_CMD_LINE];
	int quotes;

	while ( cmd_text.cursize ) {
		if ( cmd_wait ) {
			cmd_wait--;
			break;
		}

		text = (char *)cmd_text.data;

		quotes = 0;
		for ( i = 0 ; i < cmd_text.cursize ; i++ ) {
			if ( text[i] == '"' ) {
				quotes++;
			}
			if ( !( quotes & 1 ) &&  text[i] == ';' ) {
				break;
			}
			if ( text[i] == '\n' || text[i] == '\r' ) {
				break;
			}
		}

		if ( i >= ( MAX_CMD_LINE - 1 ) ) {
			i = MAX_CMD_LINE - 1;
		}

		memcpy( line, text, i );
		line[i] = 0;

		if ( i == cmd_text.cursize ) {
			cmd_text.cursize = 0;
		} else {
			i++;
			cmd_text.cursize -= i;
			memmove( text, text + i, cmd_text.cursize );
		}

		Cmd_ExecuteString( line );
	}
#ifdef SINGLEPLAYER
	Cbuf_SV_Execute();
#endif
}

void Cmd_Exec_f( void ) {
	char    *f;
#ifndef SINGLEPLAYER
	int len;
	cvar_t  *lockout;
#endif
	char filename[MAX_QPATH];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "exec <filename> : execute a script file\n" );
		return;
	}

	Q_strncpyz( filename, cmd_argv[1], sizeof( filename ) );
	Com_DefaultExtension( filename, sizeof( filename ), ".cfg" );
#ifdef SINGLEPLAYER
	FS_ReadFile( filename, (void **)&f );
#else
	len = FS_ReadFile( filename, (void **)&f );
#endif
	if ( !f ) {
		Com_Printf( "couldn't exec %s\n", Cmd_Argv( 1 ) );
		return;
	}
	Com_Printf( "execing %s\n", Cmd_Argv( 1 ) );

#ifndef SINGLEPLAYER
	// with the console locked out, announce every exec to the players
	lockout = Cvar_FindVar( "sv_console_lockout" );
	if ( lockout && lockout->integer ) {
		Cbuf_InsertText( va( "say Server exec: %s, size: %i, checksum: %i", filename, len, Com_BlockChecksum( f, len ) ) );
	}
#endif

	Cbuf_InsertText( f );

	FS_FreeFile( f );
}

#ifndef SINGLEPLAYER
void Cmd_ShowChecksum_f( void ) {
	char    *f;
	int len;
	char filename[MAX_QPATH];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "showchecksum <filename> : prints size and checksum of a file\n" );
		return;
	}

	Q_strncpyz( filename, cmd_argv[1], sizeof( filename ) );
	Com_DefaultExtension( filename, sizeof( filename ), ".cfg" );
	len = FS_ReadFile( filename, (void **)&f );
	if ( !f ) {
		Com_Printf( "couldn't find %s\n", Cmd_Argv( 1 ) );
		return;
	}
	Com_Printf( "ShowChecksum: %s, size: %i, checksum: %i", filename, len, Com_BlockChecksum( f, len ) );

	FS_FreeFile( f );
}
#endif

void Cmd_Vstr_f( void ) {
	char    *v;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "vstr <variablename> : execute a variable command\n" );
		return;
	}

	v = Cvar_VariableString( Cmd_Argv( 1 ) );
	Cbuf_InsertText( va( "%s\n", v ) );
}

void Cmd_Echo_f( void ) {
	int i;

	for ( i = 1 ; i < Cmd_Argc() ; i++ )
		Com_Printf( "%s ", Cmd_Argv( i ) );
	Com_Printf( "\n" );
}

int     Cmd_Argc( void ) {
	return cmd_argc;
}

char    *Cmd_Argv( int arg ) {
	if ( (unsigned)arg >= cmd_argc ) {
		return "";
	}
	return cmd_argv[arg];
}

void    Cmd_ArgvBuffer( int arg, char *buffer, int bufferLength ) {
	Q_strncpyz( buffer, Cmd_Argv( arg ), bufferLength );
}

#ifdef SINGLEPLAYER
char    *Cmd_Args( void )
#else
char    *Cmd_Args( int start )
#endif
{
	static char cmd_args[MAX_STRING_CHARS];
	int i;

	cmd_args[0] = 0;
#ifdef SINGLEPLAYER
	for ( i = 1 ; i < cmd_argc ; i++ )
#else
	for ( i = start ; i < cmd_argc ; i++ )
#endif
	{
		strcat( cmd_args, cmd_argv[i] );
		if ( i != cmd_argc - 1 ) {
			strcat( cmd_args, " " );
		}
	}

	return cmd_args;
}

void    Cmd_ArgsBuffer( char *buffer, int bufferLength ) {
#ifdef SINGLEPLAYER
	Q_strncpyz( buffer, Cmd_Args(), bufferLength );
#else
	Q_strncpyz( buffer, Cmd_Args( 1 ), bufferLength );
#endif
}

void Cmd_TokenizeString2( const char *text_in, int max_tokens ) {
	const char  *text;
	char    *textOut;

	cmd_argc = 0;

	if ( !text_in ) {
		return;
	}

	text = text_in;
	textOut = cmd_tokenized;

	while ( 1 ) {
		if ( cmd_argc == MAX_STRING_TOKENS ) {
			return;
		}
		if ( !--max_tokens ) {
			if ( !*text ) {
				return;
			}
			cmd_argv[cmd_argc] = textOut;
			cmd_argc++;
			while ( *text ) {
				*textOut++ = *text++;
			}
			*textOut = 0;
			return;
		}

		while ( 1 ) {
			while ( *text && *text <= ' ' ) {
				text++;
			}
			if ( !*text ) {
				return;
			}

			if ( text[0] == '/' && text[1] == '/' ) {
				return;
			}

			if ( text[0] == '/' && text[1] == '*' ) {
				while ( *text && ( text[0] != '*' || text[1] != '/' ) ) {
					text++;
				}
				if ( !*text ) {
					return;
				}
				text += 2;
			} else {
				break;
			}
		}

		if ( *text == '"' ) {
			cmd_argv[cmd_argc] = textOut;
			cmd_argc++;
			text++;
			while ( *text && *text != '"' ) {
				*textOut++ = *text++;
			}
			*textOut++ = 0;
			if ( !*text ) {
				return;
			}
			text++;
		} else {
			cmd_argv[cmd_argc] = textOut;
			cmd_argc++;

			while ( *text > ' ' ) {
				if ( text[0] == '"' ) {
					break;
				}
				if ( text[0] == '/' && ( text[1] == '/' || text[1] == '*' ) ) {
					break;
				}
				*textOut++ = *text++;
			}
			*textOut++ = 0;
		}

		if ( !*text ) {
			return;
		}
		if ( *text <= ' ' ) {
			text++;
		}
	}
}

void Cmd_TokenizeString( const char *text_in ) {
	Cmd_TokenizeString2( text_in, 0 );
}

void    Cmd_AddCommand( const char *cmd_name, xcommand_t function ) {
	cmd_function_t  *cmd;

	for ( cmd = cmd_functions ; cmd ; cmd = cmd->next ) {
		if ( !strcmp( cmd_name, cmd->name ) ) {
			if ( function != NULL ) {
				Com_Printf( "Cmd_AddCommand: %s already defined\n", cmd_name );
			}
			return;
		}
	}

	cmd = Z_MallocInternal( sizeof( cmd_function_t ) );
	cmd->name = CopyStringInternal( cmd_name );
	cmd->function = function;
	cmd->next = cmd_functions;
	cmd_functions = cmd;
}

void    Cmd_RemoveCommand( const char *cmd_name ) {
	cmd_function_t  *cmd, **back;

	back = &cmd_functions;
	while ( 1 ) {
		cmd = *back;
		if ( !cmd ) {
			return;
		}
		if ( !strcmp( cmd_name, cmd->name ) ) {
			*back = cmd->next;
			if ( cmd->name ) {
				Z_FreeInternal( cmd->name );
			}
			Z_FreeInternal( cmd );
			return;
		}
		back = &cmd->next;
	}
}

void    Cmd_Shutdown( void ) {
	cmd_function_t  *cmd;

	while ( cmd_functions ) {
		cmd = cmd_functions;
		cmd_functions = cmd_functions->next;
		free( cmd->name );
		free( cmd );
	}
#ifdef SINGLEPLAYER
	while ( sv_cmd_functions ) {
		cmd = sv_cmd_functions;
		sv_cmd_functions = sv_cmd_functions->next;
		free( cmd->name );
		free( cmd );
	}
#endif
}

void    Cmd_CommandCompletion( void ( *callback )( const char *s ) ) {
	cmd_function_t  *cmd;

	for ( cmd = cmd_functions ; cmd ; cmd = cmd->next ) {
		callback( cmd->name );
	}
}

void    Cmd_ExecuteString( const char *text ) {
	cmd_function_t  *cmd, **prev;

#ifdef SINGLEPLAYER
	cmd_cmd = text;
#else
	// PunkBuster may take the command
	if ( PbTrapPreExecCmd( (char *)text ) ) {
		return;
	}
#endif
	Cmd_TokenizeString( text );
	if ( !Cmd_Argc() ) {
		return;
	}

	for ( prev = &cmd_functions ; *prev ; prev = &cmd->next ) {
		cmd = *prev;
		if ( !Q_stricmp( cmd_argv[0], cmd->name ) ) {
			*prev = cmd->next;
			cmd->next = cmd_functions;
			cmd_functions = cmd;

			if ( !cmd->function ) {
				break;
			} else {
				cmd->function();
			}
			return;
		}
	}

#ifndef SINGLEPLAYER
	// PunkBuster commands
	if ( !Q_stricmpn( text, "pb_", 3 ) ) {
		if ( !Q_stricmpn( text + 3, "sv_", 3 ) ) {
			PbSvAddEvent( PB_EV_CMD, -1, strlen( text ) + 1, (char *)text );
		} else {
			PbClAddEvent( PB_EV_CMD, strlen( text ) + 1, (char *)text );
		}
		return;
	}
#endif

	if ( Cvar_Command() ) {
		return;
	}

	// check client game commands
	if ( com_cl_running && com_cl_running->integer && CL_GameCommand() ) {
		return;
	}

	// check server game commands
	if ( com_sv_running && com_sv_running->integer && SV_GameCommand() ) {
		return;
	}

	// check ui commands
	if ( com_cl_running && com_cl_running->integer && UI_GameCommand() ) {
		return;
	}

	CL_ForwardCommandToServer( text );
}

void Cmd_List_f( void ) {
	cmd_function_t  *cmd;
	int i;
	char            *match;

	if ( Cmd_Argc() > 1 ) {
		match = Cmd_Argv( 1 );
	} else {
		match = NULL;
	}

	i = 0;
	for ( cmd = cmd_functions ; cmd ; cmd = cmd->next ) {
		if ( match && !Com_Filter( match, cmd->name, qfalse ) ) {
			continue;
		}

		Com_Printf( "%s\n", cmd->name );
		i++;
	}
	Com_Printf( "%i commands\n", i );
}

void Cmd_Init( void ) {
	Cmd_AddCommand( "cmdlist", Cmd_List_f );
	Cmd_AddCommand( "exec", Cmd_Exec_f );
	Cmd_AddCommand( "vstr", Cmd_Vstr_f );
	Cmd_AddCommand( "echo", Cmd_Echo_f );
	Cmd_AddCommand( "wait", Cmd_Wait_f );
#ifndef SINGLEPLAYER
	Cmd_AddCommand( "showchecksum", Cmd_ShowChecksum_f );
#endif
}
