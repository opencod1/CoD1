#include "../qcommon/qcommon.h"
#include "cl_vm.h"
#include "keys.h"
#include "cl_local.h"
#include "../qcommon/pb_engine.h"
#include "../universal/com_sndalias.h"
int chat_playerNum;
qboolean chat_squad;

/* field completion state */
char shortestMatch[MAX_TOKEN_CHARS];
int anykeydown;
int matchCount;
char *completionString;

field_t         historyEditLines[32];
int nextHistoryLine;
int historyLine;
field_t         g_consoleField;
field_t         chatField;
int chat_team;
int key_overstrikeMode;
qkey_t keys[MAX_KEYS];

/* the length of a console or chat edit line, the size of field_t's buffer */
#define MAX_EDIT_LINE           256

typedef struct {
	const char *name;
	int keynum;
} keyname_t;

static keyname_t keynames[] = {
	{ "TAB", K_TAB }, { "ENTER", K_ENTER }, { "ESCAPE", K_ESCAPE }, { "SPACE", K_SPACE },
	{ "BACKSPACE", K_BACKSPACE }, { "UPARROW", K_UPARROW }, { "DOWNARROW", K_DOWNARROW },
	{ "LEFTARROW", K_LEFTARROW }, { "RIGHTARROW", K_RIGHTARROW },
	{ "ALT", K_ALT }, { "CTRL", K_CTRL }, { "SHIFT", K_SHIFT }, { "CAPSLOCK", K_CAPSLOCK },
	{ "F1", K_F1 }, { "F2", K_F2 }, { "F3", K_F3 }, { "F4", K_F4 }, { "F5", K_F5 },
	{ "F6", K_F6 }, { "F7", K_F7 }, { "F8", K_F8 }, { "F9", K_F9 }, { "F10", K_F10 },
	{ "F11", K_F11 }, { "F12", K_F12 },
	{ "INS", K_INS }, { "DEL", K_DEL }, { "PGDN", K_PGDN }, { "PGUP", K_PGUP },
	{ "HOME", K_HOME }, { "END", K_END },
	{ "MOUSE1", K_MOUSE1 }, { "MOUSE2", K_MOUSE2 }, { "MOUSE3", K_MOUSE3 }, { "MOUSE4", K_MOUSE4 },
	{ "MOUSE5", K_MOUSE5 }, { "MWHEELUP", K_MWHEELUP }, { "MWHEELDOWN", K_MWHEELDOWN },
	{ "JOY1", K_JOY1 }, { "JOY2", K_JOY2 }, { "JOY3", K_JOY3 }, { "JOY4", K_JOY4 },
	{ "JOY5", K_JOY5 }, { "JOY6", K_JOY6 }, { "JOY7", K_JOY7 }, { "JOY8", K_JOY8 },
	{ "JOY9", K_JOY9 }, { "JOY10", K_JOY10 }, { "JOY11", K_JOY11 }, { "JOY12", K_JOY12 },
	{ "JOY13", K_JOY13 }, { "JOY14", K_JOY14 }, { "JOY15", K_JOY15 }, { "JOY16", K_JOY16 },
	{ "JOY17", K_JOY17 }, { "JOY18", K_JOY18 }, { "JOY19", K_JOY19 }, { "JOY20", K_JOY20 },
	{ "JOY21", K_JOY21 }, { "JOY22", K_JOY22 }, { "JOY23", K_JOY23 }, { "JOY24", K_JOY24 },
	{ "JOY25", K_JOY25 }, { "JOY26", K_JOY26 }, { "JOY27", K_JOY27 }, { "JOY28", K_JOY28 },
	{ "JOY29", K_JOY29 }, { "JOY30", K_JOY30 }, { "JOY31", K_JOY31 }, { "JOY32", K_JOY32 },
	{ "AUX1", K_AUX1 }, { "AUX2", K_AUX2 }, { "AUX3", K_AUX3 }, { "AUX4", K_AUX4 },
	{ "AUX5", K_AUX5 }, { "AUX6", K_AUX6 }, { "AUX7", K_AUX7 }, { "AUX8", K_AUX8 },
	{ "AUX9", K_AUX9 }, { "AUX10", K_AUX10 }, { "AUX11", K_AUX11 }, { "AUX12", K_AUX12 },
	{ "AUX13", K_AUX13 }, { "AUX14", K_AUX14 }, { "AUX15", K_AUX15 }, { "AUX16", K_AUX16 },
	{ "KP_HOME", K_KP_HOME }, { "KP_UPARROW", K_KP_UPARROW }, { "KP_PGUP", K_KP_PGUP },
	{ "KP_LEFTARROW", K_KP_LEFTARROW }, { "KP_5", K_KP_5 }, { "KP_RIGHTARROW", K_KP_RIGHTARROW },
	{ "KP_END", K_KP_END }, { "KP_DOWNARROW", K_KP_DOWNARROW }, { "KP_PGDN", K_KP_PGDN },
	{ "KP_ENTER", K_KP_ENTER }, { "KP_INS", K_KP_INS }, { "KP_DEL", K_KP_DEL },
	{ "KP_SLASH", K_KP_SLASH }, { "KP_MINUS", K_KP_MINUS }, { "KP_PLUS", K_KP_PLUS },
	{ "KP_NUMLOCK", K_KP_NUMLOCK }, { "KP_STAR", K_KP_STAR }, { "KP_EQUALS", K_KP_EQUALS },
	{ "PAUSE", K_PAUSE },
	{ "SEMICOLON", 59 },
	{ "COMMAND", K_COMMAND },
	{ "181", 128 }, { "191", 129 }, { "223", 130 }, { "224", 131 },
	{ "225", 132 }, { "228", 133 }, { "229", 134 }, { "230", 135 },
	{ "231", 136 }, { "232", 137 }, { "233", 138 }, { "236", 139 },
	{ "241", 140 }, { "242", 141 }, { "243", 142 }, { "246", 143 },
	{ "248", 144 }, { "249", 145 }, { "250", 146 }, { "252", 147 },
	{ NULL, 0 }
};

/* the localized names of the keys: string references, in the same order as
 * keynames[] */
static keyname_t keynames_loc[] = {
	{ "KEY_TAB", K_TAB }, { "KEY_ENTER", K_ENTER }, { "KEY_ESCAPE", K_ESCAPE }, { "KEY_SPACE", K_SPACE },
	{ "KEY_BACKSPACE", K_BACKSPACE }, { "KEY_UPARROW", K_UPARROW }, { "KEY_DOWNARROW", K_DOWNARROW },
	{ "KEY_LEFTARROW", K_LEFTARROW }, { "KEY_RIGHTARROW", K_RIGHTARROW },
	{ "KEY_ALT", K_ALT }, { "KEY_CTRL", K_CTRL }, { "KEY_SHIFT", K_SHIFT }, { "KEY_CAPSLOCK", K_CAPSLOCK },
	{ "KEY_F1", K_F1 }, { "KEY_F2", K_F2 }, { "KEY_F3", K_F3 }, { "KEY_F4", K_F4 }, { "KEY_F5", K_F5 },
	{ "KEY_F6", K_F6 }, { "KEY_F7", K_F7 }, { "KEY_F8", K_F8 }, { "KEY_F9", K_F9 }, { "KEY_F10", K_F10 },
	{ "KEY_F11", K_F11 }, { "KEY_F12", K_F12 },
	{ "KEY_INS", K_INS }, { "KEY_DEL", K_DEL }, { "KEY_PGDN", K_PGDN }, { "KEY_PGUP", K_PGUP },
	{ "KEY_HOME", K_HOME }, { "KEY_END", K_END },
	{ "KEY_MOUSE1", K_MOUSE1 }, { "KEY_MOUSE2", K_MOUSE2 }, { "KEY_MOUSE3", K_MOUSE3 }, { "KEY_MOUSE4", K_MOUSE4 },
	{ "KEY_MOUSE5", K_MOUSE5 }, { "KEY_MWHEELUP", K_MWHEELUP }, { "KEY_MWHEELDOWN", K_MWHEELDOWN },
	{ "KEY_JOY1", K_JOY1 }, { "KEY_JOY2", K_JOY2 }, { "KEY_JOY3", K_JOY3 }, { "KEY_JOY4", K_JOY4 },
	{ "KEY_JOY5", K_JOY5 }, { "KEY_JOY6", K_JOY6 }, { "KEY_JOY7", K_JOY7 }, { "KEY_JOY8", K_JOY8 },
	{ "KEY_JOY9", K_JOY9 }, { "KEY_JOY10", K_JOY10 }, { "KEY_JOY11", K_JOY11 }, { "KEY_JOY12", K_JOY12 },
	{ "KEY_JOY13", K_JOY13 }, { "KEY_JOY14", K_JOY14 }, { "KEY_JOY15", K_JOY15 }, { "KEY_JOY16", K_JOY16 },
	{ "KEY_JOY17", K_JOY17 }, { "KEY_JOY18", K_JOY18 }, { "KEY_JOY19", K_JOY19 }, { "KEY_JOY20", K_JOY20 },
	{ "KEY_JOY21", K_JOY21 }, { "KEY_JOY22", K_JOY22 }, { "KEY_JOY23", K_JOY23 }, { "KEY_JOY24", K_JOY24 },
	{ "KEY_JOY25", K_JOY25 }, { "KEY_JOY26", K_JOY26 }, { "KEY_JOY27", K_JOY27 }, { "KEY_JOY28", K_JOY28 },
	{ "KEY_JOY29", K_JOY29 }, { "KEY_JOY30", K_JOY30 }, { "KEY_JOY31", K_JOY31 }, { "KEY_JOY32", K_JOY32 },
	{ "KEY_AUX1", K_AUX1 }, { "KEY_AUX2", K_AUX2 }, { "KEY_AUX3", K_AUX3 }, { "KEY_AUX4", K_AUX4 },
	{ "KEY_AUX5", K_AUX5 }, { "KEY_AUX6", K_AUX6 }, { "KEY_AUX7", K_AUX7 }, { "KEY_AUX8", K_AUX8 },
	{ "KEY_AUX9", K_AUX9 }, { "KEY_AUX10", K_AUX10 }, { "KEY_AUX11", K_AUX11 }, { "KEY_AUX12", K_AUX12 },
	{ "KEY_AUX13", K_AUX13 }, { "KEY_AUX14", K_AUX14 }, { "KEY_AUX15", K_AUX15 }, { "KEY_AUX16", K_AUX16 },
	{ "KEY_KP_HOME", K_KP_HOME }, { "KEY_KP_UPARROW", K_KP_UPARROW }, { "KEY_KP_PGUP", K_KP_PGUP },
	{ "KEY_KP_LEFTARROW", K_KP_LEFTARROW }, { "KEY_KP_5", K_KP_5 }, { "KEY_KP_RIGHTARROW", K_KP_RIGHTARROW },
	{ "KEY_KP_END", K_KP_END }, { "KEY_KP_DOWNARROW", K_KP_DOWNARROW }, { "KEY_KP_PGDN", K_KP_PGDN },
	{ "KEY_KP_ENTER", K_KP_ENTER }, { "KEY_KP_INS", K_KP_INS }, { "KEY_KP_DEL", K_KP_DEL },
	{ "KEY_KP_SLASH", K_KP_SLASH }, { "KEY_KP_MINUS", K_KP_MINUS }, { "KEY_KP_PLUS", K_KP_PLUS },
	{ "KEY_KP_NUMLOCK", K_KP_NUMLOCK }, { "KEY_KP_STAR", K_KP_STAR }, { "KEY_KP_EQUALS", K_KP_EQUALS },
	{ "KEY_PAUSE", K_PAUSE },
	{ "KEY_SEMICOLON", 59 },
	{ "KEY_COMMAND", K_COMMAND },
	{ "\xB5", 128 }, { "\xBF", 129 }, { "\xDF", 130 }, { "\xE0", 131 },
	{ "\xE1", 132 }, { "\xE4", 133 }, { "\xE5", 134 }, { "\xE6", 135 },
	{ "\xE7", 136 }, { "\xE8", 137 }, { "\xE9", 138 }, { "\xEC", 139 },
	{ "\xF1", 140 }, { "\xF2", 141 }, { "\xF3", 142 }, { "\xF6", 143 },
	{ "\xF8", 144 }, { "\xF9", 145 }, { "\xFA", 146 }, { "\xFC", 147 },
	{ NULL, 0 }
};

/* the digit keys of a French keyboard without shift */
static const char *keynames_digitsFR[10] = {
	"&", "\xE9", "\"", "'", "(", "-", "\xE8", "_", "\xE7", "\xE0"
};

void Field_CharEvent( field_t *field, int ch );

typedef void ( *TextPaintWithCursor_t )( float x, float y, int font, float scale, const float *color,
                                         const char *text, int cursorPos, char cursor, float charWidth,
                                         int limit, int style );

void Field_Draw( field_t *edit, int x, int y, int showCursor ) {
	char  text[1024];
	float color[4];
	float fx;
	float fy;
	float charWidth;
	float charHeightScale;
	int   style;
	int   charset;
	char  cursorChar;
	int   cursorPos;
	int   len;

	len = MAX_EDIT_LINE - edit->scroll;
	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 1.0f;
	strncpy( text, edit->buffer + edit->scroll, len - 1 );

	fx              = (float)x;
	charWidth       = edit->charWidth;
	cursorPos       = edit->cursor - edit->scroll;
	fy              = y + edit->charHeight;
	text[len - 1] = 0;
	charHeightScale = edit->charHeight / 48.0f;

	if ( edit->fixedWidth ) {
		float xadjust;
		float yadjust;

		charset         = 0;
		style           = 5;
		cursorChar      = ( key_overstrikeMode != 0 ) + 10;
		xadjust         = 640.0f / (float)cls.glconfig.vidWidth;
		fx              = fx * xadjust;
		yadjust         = 480.0f / (float)cls.glconfig.vidHeight;
		fy              = fy * yadjust;
		charHeightScale = yadjust * charHeightScale;
		charWidth       = xadjust * charWidth;
	} else {
		style      = 0;
		charset    = 3;
		cursorChar = key_overstrikeMode ? '_' : '|';
	}

	if ( !edit->widthInChars )
		edit->widthInChars = MAX_EDIT_LINE;

	( (TextPaintWithCursor_t)re.Text_PaintWithCursor )(
		fx,
		fy,
		style,
		charHeightScale,
		color,
		text,
		cursorPos,
		cursorChar,
		charWidth,
		edit->widthInChars,
		charset );
}

/* the pixel width of the string, or of its first maxChars characters */
typedef int ( *TextWidth_t )( const char *text, int fontHandle, float scale, float fixedWidth, int maxChars );

void Field_AdjustScroll( field_t *field ) {
	float  scale;
	float  charWidth;
	float  pixelWidth;
	int    charset;
	int    fullWidth;
	int    width;
	int    len;
	int    scrollWidth;

	charWidth   = field->charWidth;
	scale       = field->charHeight / 48.0f;
	pixelWidth  = (float)field->widthInPixels;

	if ( field->fixedWidth ) {
		SCR_AdjustTo640( 0, 0, &charWidth, &scale );
		SCR_AdjustTo640( 0, 0, &pixelWidth, 0 );
		charset = 5;
	} else {
		charset = 0;
	}

	fullWidth = ( (TextWidth_t)re.Text_Width )( field->buffer, charset,
	                           scale, charWidth, 0 );
	if ( (float)fullWidth < pixelWidth ) {
		/* the whole line fits, so no horizontal scroll is needed */
		field->scroll       = 0;
		field->widthInChars = SEH_PrintStrlen( field->buffer );
		return;
	}

	/* pull the scroll back while the tail still fits the visible box */
	width = 0;
	while ( (float)width < pixelWidth && field->scroll > 0 ) {
		width = ( (TextWidth_t)re.Text_Width )( field->buffer + field->scroll - 1, charset,
		                       scale, charWidth, 0 );
		if ( (float)width >= pixelWidth )
			break;
		--field->scroll;
	}

	/* nudge the scroll until the cursor lands inside the visible box */
	do {
		scrollWidth   = ( (TextWidth_t)re.Text_Width )( field->buffer + field->scroll, charset,
		                               scale, charWidth, 0 );
		width         = scrollWidth - ( (TextWidth_t)re.Text_Width )( field->buffer + field->cursor, charset,
		                                             scale, charWidth, 0 );

		if ( width < 0 || (float)width >= pixelWidth ) {
			if ( width < 0 ) {
				if ( !field->scroll )
					width = 0;
				else
					--field->scroll;
			} else {
				++field->scroll;
			}
		}
	} while ( width < 0 || (float)width >= pixelWidth );

	/* extend widthInChars to as many characters as fit from the scroll position */
	len = strlen( field->buffer + field->scroll );
	field->widthInChars = field->cursor - field->scroll;
	width = 0;
	while ( (float)width < pixelWidth && field->widthInChars < len ) {
		width = ( (TextWidth_t)re.Text_Width )( field->buffer + field->scroll, charset,
		                       scale, charWidth,
		                       field->widthInChars + 1 );
		if ( (float)width < pixelWidth )
			++field->widthInChars;
	}
}

void Field_Paste( field_t *field ) {
	char *cbd;
	int   pasteLen;
	int   i;

	cbd = Sys_GetClipboardData();
	if ( !cbd )
		return;

	pasteLen = strlen( cbd );
	for ( i = 0; i < pasteLen; i++ )
		Field_CharEvent( field, cbd[i] );

	Z_FreeInternal( cbd );
}

void Field_KeyDownEvent( field_t *field, int key ) {
	int len;

	len = strlen( field->buffer );

	/* shift + Ins / KP_Ins pastes the clipboard */
	if ( ( key == K_INS || key == K_KP_INS ) && keys_shiftDown ) {
		Field_Paste( field );
	} else if ( key == K_DEL ) {
		if ( field->cursor < len )
			memmove( field->buffer + field->cursor,
			         field->buffer + field->cursor + 1,
			         len - field->cursor );
	} else if ( key == K_RIGHTARROW ) {
		if ( field->cursor < len )
			++field->cursor;
		if ( keys_ctrlDown ) { /* ctrl: skip to the start of the next word */
			while ( field->cursor < len && isalnum( field->buffer[field->cursor] ) )
				++field->cursor;
			while ( field->cursor < len && !isalnum( field->buffer[field->cursor] ) )
				++field->cursor;
		}
	} else if ( key == K_LEFTARROW ) {
		if ( field->cursor > 0 )
			--field->cursor;
		if ( keys_ctrlDown ) { /* ctrl: skip to the start of the current word */
			while ( field->cursor > 0 && isalnum( field->buffer[field->cursor - 1] ) )
				--field->cursor;
		}
		if ( field->cursor < field->scroll )
			field->scroll = field->cursor;
	} else if ( key == K_HOME || ( tolower( key ) == 'a' && keys_ctrlDown ) ) {
		field->cursor = 0;
	} else if ( key == K_END || ( tolower( key ) == 'e' && keys_ctrlDown ) ) {
		field->cursor = len;
	} else if ( key == K_INS ) { // toggles overstrike
		key_overstrikeMode = !key_overstrikeMode;
	}

	if ( uivm )
		Field_AdjustScroll( field );
}

void Field_CharEvent( field_t *field, int ch ) {
	int len;

	len = strlen( field->buffer );

	if ( ch == 22 ) { /* Ctrl-V: paste */
		Field_Paste( field );
		Field_AdjustScroll( field );
		return;
	}

	if ( ch == 3 ) {  /* Ctrl-C: clear the line */
		Field_Clear( field );
		Field_AdjustScroll( field );
		return;
	}

	if ( ch == 8 ) {  /* Backspace */
		if ( field->cursor > 0 ) {
			memmove( field->buffer + field->cursor - 1,
			         field->buffer + field->cursor,
			         len - field->cursor + 1 );
			--field->cursor;
		}
		Field_AdjustScroll( field );
		return;
	}

	if ( ch == 1 ) {  /* Ctrl-A: home */
		field->cursor = 0;
		field->scroll = 0;
		return;
	}

	if ( ch == 5 ) {  /* Ctrl-E: end */
		field->cursor = len;
		Field_AdjustScroll( field );
		return;
	}

	if ( ch < 32 )
		return;

	if ( key_overstrikeMode ) { /* overstrike */
		if ( field->cursor == 255 )
			return;
		field->buffer[field->cursor] = ch;
		field->cursor++;
	} else {                 /* insert */
		if ( len == 255 )
			return;
		memmove( field->buffer + field->cursor + 1,
		         field->buffer + field->cursor,
		         len - field->cursor + 1 );
		field->buffer[field->cursor] = ch;
		field->cursor++;
	}

	if ( field->cursor == len + 1 )
		field->buffer[field->cursor] = 0;

	Field_AdjustScroll( field );
}

static void FindMatches( const char *s ) {
	int		i;

	if ( Q_stricmpn( s, completionString, strlen( completionString ) ) ) {
		return;
	}

	matchCount++;
	if ( matchCount == 1 ) {
		Q_strncpyz( shortestMatch, s, MAX_TOKEN_CHARS );
		return;
	}

	for ( i = 0 ; s[i] ; i++ ) {
		if ( tolower( shortestMatch[i] ) != tolower( s[i] ) ) {
			break;
		}
	}
	shortestMatch[i] = 0;
}

static void PrintMatches( const char *s ) {
	if ( !Q_stricmpn( s, shortestMatch, strlen( shortestMatch ) ) ) {
		Com_Printf( "    %s\n", s );
	}
}

static void keyConcatArgs( void ) {
	int		i;
	char	*arg;

	for ( i = 1 ; i < Cmd_Argc() ; i++ ) {
		Q_strcat( g_consoleField.buffer, 256, " " );

		arg = Cmd_Argv( i );
		while ( *arg ) {
			if ( *arg == ' ' ) {
				Q_strcat( g_consoleField.buffer, 256, "\"" );
				break;
			}
			arg++;
		}

		Q_strcat( g_consoleField.buffer, 256, Cmd_Argv( i ) );

		if ( *arg == ' ' ) {
			Q_strcat( g_consoleField.buffer, 256, "\"" );
		}
	}
}

static void ConcatRemaining( const char *src, const char *start ) {
	char	*str;

	str = strstr( src, start );
	if ( !str ) {
		keyConcatArgs();
		return;
	}

	str += strlen( start );
	Q_strcat( g_consoleField.buffer, 256, str );
}

void CompleteCommand( void ) {
	field_t	temp;
	char	*cmd;
	char	pbcmd[268];

	// PunkBuster completes its own commands
	cmd = g_consoleField.buffer + ( g_consoleField.buffer[0] == '/' || g_consoleField.buffer[0] == '\\' );
	if ( !_strnicmp( cmd, "pb_", 3 ) ) {
		strncpy( pbcmd, cmd, 255 );
		pbcmd[255] = 0;
		if ( !_strnicmp( pbcmd, "pb_sv_", 6 ) ) {
			PbServerCompleteCommand( pbcmd, 255 );
		} else {
			PbClientCompleteCommand( pbcmd, 255 );
		}
		Com_sprintf( g_consoleField.buffer, 256, "\\%s", pbcmd );
		g_consoleField.cursor = strlen( g_consoleField.buffer );
		Field_AdjustScroll( &g_consoleField );
		return;
	}

	Cmd_TokenizeString( g_consoleField.buffer );

	cmd = Cmd_Argv( 0 );
	completionString = cmd;
	if ( cmd[0] == '\\' || cmd[0] == '/' ) {
		completionString = ++cmd;
	}

	matchCount = 0;
	shortestMatch[0] = 0;

	if ( !strlen( cmd ) ) {
		return;
	}

	Cmd_CommandCompletion( FindMatches );
	Cvar_CommandCompletion( FindMatches );

	if ( matchCount == 0 ) {
		return;
	}

	Com_Memcpy( &temp, &g_consoleField, sizeof( temp ) );

	if ( matchCount == 1 ) {
		Com_sprintf( g_consoleField.buffer, 256, "\\%s", shortestMatch );
		if ( Cmd_Argc() == 1 ) {
			Q_strcat( g_consoleField.buffer, 256, " " );
		} else {
			ConcatRemaining( temp.buffer, completionString );
		}
		g_consoleField.cursor = strlen( g_consoleField.buffer );
		Field_AdjustScroll( &g_consoleField );
		return;
	}

	Com_sprintf( g_consoleField.buffer, 256, "\\%s", shortestMatch );
	g_consoleField.cursor = strlen( g_consoleField.buffer );
	ConcatRemaining( temp.buffer, completionString );
	Field_AdjustScroll( &g_consoleField );

	Com_Printf( "]%s\n", g_consoleField.buffer );

	Cmd_CommandCompletion( PrintMatches );
	Cvar_CommandCompletion( PrintMatches );
}

void Console_Key( int key ) {
	char temp[1024];

	/* Ctrl-L clears the console */
	if ( key == 'l' && keys_ctrlDown ) {
		Cbuf_AddText( "clear\n" );
		return;
	}

	if ( key != K_ENTER && key != K_KP_ENTER ) { // an editing or navigation key
		if ( key == 9 ) { /* TAB: command completion */
			CompleteCommand();
			return;
		}

		/* recall the previous (older) history line */
		if ( ( key == K_MWHEELUP && keys_shiftDown )
		     || key == K_UPARROW || key == K_KP_UPARROW
		     || ( tolower( key ) == 'p' && keys_ctrlDown ) ) { /* Ctrl-P */
			if ( nextHistoryLine - historyLine < COMMAND_HISTORY && historyLine > 0 )
				--historyLine;
			g_consoleField = historyEditLines[historyLine % COMMAND_HISTORY];
			Field_AdjustScroll( &g_consoleField );
		}
		/* recall the next (newer) history line */
		else if ( ( key == K_MWHEELDOWN && keys_shiftDown )
		     || key == K_DOWNARROW || key == K_KP_DOWNARROW
		     || ( tolower( key ) == 'n' && keys_ctrlDown ) ) { /* Ctrl-N */
			if ( historyLine == nextHistoryLine )
				return;
			++historyLine;
			g_consoleField = historyEditLines[historyLine % COMMAND_HISTORY];
			Field_AdjustScroll( &g_consoleField );
		}
		/* scrollback navigation */
		else if ( key == K_PGUP ) {
			Con_PageUp();
		} else if ( key == K_PGDN ) {
			Con_PageDown();
		} else if ( key == K_MWHEELUP ) { // ctrl scrolls a whole page
			Con_PageUp();
			if ( keys_ctrlDown ) {
				Con_PageUp();
				Con_PageUp();
			}
		} else if ( key == K_MWHEELDOWN ) { // ctrl scrolls a whole page
			Con_PageDown();
			if ( keys_ctrlDown ) {
				Con_PageDown();
				Con_PageDown();
			}
		} else if ( key == K_HOME && keys_ctrlDown ) { // the top
			Con_Top();
		} else if ( key == K_END && keys_ctrlDown ) { // the bottom
			Con_Bottom();
		} else {
			Field_KeyDownEvent( &g_consoleField, key );
		}
		return;
	}

	/* ENTER / KP_ENTER: dispatch the command line */
	if ( cls.state != CA_ACTIVE && g_consoleField.buffer[0] != '\\' && g_consoleField.buffer[0] != '/' ) {
		Q_strncpyz( temp, g_consoleField.buffer, 1024 );
		Com_sprintf( g_consoleField.buffer, MAX_EDIT_LINE, "\\%s", temp );
		++g_consoleField.cursor;
	}

	Com_Printf( "]%s\n", g_consoleField.buffer );

	if ( g_consoleField.buffer[0] != '\\' && g_consoleField.buffer[0] != '/' ) {
		if ( !g_consoleField.buffer[0] )
			return;
		Cbuf_AddText( "cmd say " );
		Cbuf_AddText( g_consoleField.buffer );
	} else {
		Cbuf_AddText( g_consoleField.buffer + 1 );
	}
	Cbuf_AddText( "\n" );

	historyEditLines[nextHistoryLine % COMMAND_HISTORY] = g_consoleField;
	++nextHistoryLine;
	historyLine = nextHistoryLine;
	Field_Clear( &g_consoleField );
	g_consoleField.widthInPixels = con_fieldWidthPixels;
	g_consoleField.charWidth  = con_fieldCharWidth;
	g_consoleField.charHeight = con_fieldCharHeight;
	g_consoleField.fixedWidth    = 1;

	if ( cls.state == CA_DISCONNECTED )
		SCR_UpdateScreen();
}

void Message_Key( int key ) {
	char	buffer[MAX_STRING_CHARS];

	if ( key == K_ESCAPE ) {
		cls.keyCatchers &= ~KEYCATCH_MESSAGE;
		Field_Clear( &chatField );
		return;
	}

	if ( key == K_ENTER || key == K_KP_ENTER ) {
		if ( chatField.buffer[0] && cls.state == CA_ACTIVE ) {
			if ( chat_playerNum != -1 ) {
				Com_sprintf( buffer, sizeof( buffer ), "tell %i \"" "\x15" "%s\"\n",
							 chat_playerNum, chatField.buffer );
			} else if ( chat_squad ) {
				Com_sprintf( buffer, sizeof( buffer ), "say_squad" "\"" "\x15" "%s\"\n",
							 chatField.buffer );
			} else if ( chat_team ) {
				Com_sprintf( buffer, sizeof( buffer ), "say_team \"" "\x15" "%s\"\n",
							 chatField.buffer );
			} else {
				Com_sprintf( buffer, sizeof( buffer ), "say \"" "\x15" "%s\"\n",
							 chatField.buffer );
			}
			CL_AddReliableCommand( buffer );
		}
		cls.keyCatchers &= ~KEYCATCH_MESSAGE;
		Field_Clear( &chatField );
		return;
	}

	Field_KeyDownEvent( &chatField, key );
}

qboolean Key_GetOverstrikeMode( void ) {
	return key_overstrikeMode;
}

void Key_SetOverstrikeMode( qboolean enabled ) {
	key_overstrikeMode = enabled;
}

qboolean Key_IsDown( int keynum ) {
	if ( keynum == -1 ) {
		return qfalse;
	}
	return keys[keynum].down;
}

/*
===================
PbMaxKeys
===================
*/
int PbMaxKeys( void ) {
	return MAX_KEYS;
}

int Key_GetKey( const char *binding ) {
	int		i;

	if ( binding ) {
		for ( i = 0 ; i < MAX_KEYS ; i++ ) {
			if ( keys[i].binding && !Q_stricmp( binding, keys[i].binding ) ) {
				return i;
			}
		}
	}

	return -1;
}

void CL_InitKeyCommands() {
	Cmd_AddCommand( "bind", Key_Bind_f );
	Cmd_AddCommand( "unbind", Key_Unbind_f );
	Cmd_AddCommand( "unbindall", Key_Unbindall_f );
	Cmd_AddCommand( "bindlist", Key_Bindlist_f );
}

void Key_ClearStates( void ) {
	int  i;

	anykeydown = 0;
	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( keys[i].down )
			CL_KeyEvent( i, qfalse, 0 );
		keys[i].down = qfalse;
		keys[i].repeats = 0;
	}
}

                    /* KEY BINDINGS */


int Key_StringToKeynum( const char *str ) {
	keyname_t *kn;

	if ( !str || !str[0] ) {
		return -1;
	}
	if ( !str[1] ) {
		return str[0];
	}

	if ( str[0] == '0' && str[1] == 'x' && strlen( str ) == 4 ) {
		int n1, n2;

		n1 = str[2];
		if ( Q_isnumeric( n1 ) ) {
			n1 -= '0';
		} else if ( n1 >= 'a' && n1 <= 'f' ) {
			n1 = n1 - 'a' + 10;
		} else {
			n1 = 0;
		}

		n2 = str[3];
		if ( Q_isnumeric( n2 ) ) {
			n2 -= '0';
		} else if ( n2 >= 'a' && n2 <= 'f' ) {
			n2 = n2 - 'a' + 10;
		} else {
			n2 = 0;
		}

		return n1 * 16 + n2;
	}

	for ( kn = keynames; kn->name; kn++ ) {
		if ( !Q_stricmp( str, kn->name ) ) {
			return kn->keynum;
		}
	}
	return -1;
}

/* translate asks for the localized name */
char *Key_KeynumToString( int keynum, qboolean translate ) {
	static char tinystr[5];
	keyname_t *kn;
	int i, j;

	if ( keynum == -1 ) {
		return "<KEY NOT FOUND>";
	}
	if ( keynum < 0 || keynum > 255 ) {
		return "<OUT OF RANGE>";
	}

	if ( translate && SEH_GetCurrentLanguage() == 1 && keynum >= '0' && keynum <= '9' ) {
		return (char *)keynames_digitsFR[keynum - '0'];
	}

	if ( keynum > 32 && keynum < 127 && keynum != '"' ) {
		tinystr[0] = (char)toupper( keynum );
		tinystr[1] = 0;
		/* only the untranslated ';' goes on to the keynames[] lookup
		 * ("SEMICOLON") */
		if ( keynum != ';' || translate ) {
			return tinystr;
		}
	}

	kn = translate ? keynames_loc : keynames;

	for ( ; kn->name; kn++ ) {
		if ( keynum == kn->keynum ) {
			return (char *)kn->name;
		}
	}

	i = keynum >> 4;
	j = keynum & 15;
	tinystr[0] = '0';
	tinystr[1] = 'x';
	tinystr[2] = (char)( i > 9 ? i + 'a' - 10 : i + '0' );
	tinystr[3] = (char)( j > 9 ? j + 'a' - 10 : j + '0' );
	tinystr[4] = 0;
	return tinystr;
}

void Key_SetBinding( int keynum, const char *binding ) {
	if ( keynum == -1 ) {
		return;
	}

	if ( keys[keynum].binding ) {
		Z_FreeInternal( keys[keynum].binding );
	}

	keys[keynum].binding = CopyStringInternal( binding );

	cvar_modifiedFlags |= CVAR_ARCHIVE;
}

char *Key_GetBinding( int keynum ) {
	if ( keynum == -1 ) {
		return "";
	}
	return keys[keynum].binding;
}

void Key_Unbind_f( void ) {
	int b;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "unbind <key> : remove commands from a key\n" );
		return;
	}

	b = Key_StringToKeynum( Cmd_Argv( 1 ) );
	if ( b == -1 ) {
		Com_Printf( "\"%s\" isn't a valid key\n", Cmd_Argv( 1 ) );
		return;
	}

	Key_SetBinding( b, "" );
}

void Key_Unbindall_f( void ) {
	int i;

	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( keys[i].binding ) {
			Key_SetBinding( i, "" );
		}
	}
}

void Key_Bind_f( void ) {
	int i, c, b;
	char cmd[MAX_STRING_CHARS];

	c = Cmd_Argc();
	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "bind <key> [command] : attach a command to a key\n" );
		return;
	}

	b = Key_StringToKeynum( Cmd_Argv( 1 ) );
	if ( b == -1 ) {
		Com_Printf( "\"%s\" isn't a valid key\n", Cmd_Argv( 1 ) );
		return;
	}

	b = tolower( b );

	if ( c == 2 ) {
		if ( keys[b].binding ) {
			Com_Printf( "\"%s\" = \"%s\"\n", Cmd_Argv( 1 ), keys[b].binding );
		} else {
			Com_Printf( "\"%s\" is not bound\n", Cmd_Argv( 1 ) );
		}
		return;
	}

	cmd[0] = 0;
	for ( i = 2; i < c; i++ ) {
		strcat( cmd, Cmd_Argv( i ) );
		if ( i != ( c - 1 ) ) {
			strcat( cmd, " " );
		}
	}

	Key_SetBinding( b, cmd );
}

void Key_WriteBindings( fileHandle_t f ) {
	int i;

	FS_Printf( f, "unbindall\n" );

	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( keys[i].binding && keys[i].binding[0] ) {
			FS_Printf( f, "bind %s \"%s\"\n", Key_KeynumToString( i, qfalse ), keys[i].binding );
		}
	}
}

void Key_Bindlist_f( void ) {
	int i;

	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( keys[i].binding && keys[i].binding[0] ) {
			Com_Printf( "%s \"%s\"\n", Key_KeynumToString( i, qfalse ), keys[i].binding );
		}
	}
}

void CL_KeyEvent( int key, int down, unsigned time ) {
	char *kb;
	char cmd[1024];
	qboolean bypassMenu = qfalse;
	qboolean allowConsole;

	keys[key].down = down;

	if ( down ) {
		keys[key].repeats++;
		if ( keys[key].repeats == 1 ) {
			anykeydown++;
		}
	} else {
		keys[key].repeats = 0;
		anykeydown--;
		if ( anykeydown < 0 ) {
			anykeydown = 0;
		}
	}

	if ( down ) {
		/* auto-repeats only reach a menu, which takes repeated arrow and page
		 * keys, or a text field (console or chat), where the toggle/escape
		 * keys never repeat */
		if ( keys[key].repeats > 1 ) {
			if ( !( cls.keyCatchers & ( KEYCATCH_CONSOLE | KEYCATCH_MESSAGE ) ) ) {
				if ( !( cls.keyCatchers & KEYCATCH_UI ) ) {
					return;
				}
				switch ( key ) {
				case K_UPARROW:
				case K_DOWNARROW:
				case K_PGDN:
				case K_PGUP:
					break;
				default:
					return;
				}
			}
			if ( key == '`' || key == '~' || key == K_ESCAPE ) {
				return;
			}
		}

		if ( cl_waitForFire && cl_waitForFire->integer ) {
			if ( cls.keyCatchers & KEYCATCH_CONSOLE ) {
				Con_ToggleConsole_f();
			}
			kb = keys[key].binding;
			CL_ClearKeys();
			if ( !Q_stricmp( kb, "+attack" ) ) {
				Cvar_Set( "cl_waitForFire", "0" );
			}
			return;
		}
	}

	if ( key == '`' || key == '~' ) {
		/* a server can lock its clients out of the console; it can always be closed */
		allowConsole = ( cls.keyCatchers & KEYCATCH_CONSOLE ) || com_sv_running->integer
		               || !sv_disableClientConsole->integer;
		if ( down && allowConsole ) {
			Con_ToggleConsole_f();
		}
		return;
	}

	if ( down && ( key < 128 || key == K_MOUSE1 )
	     && ( clc.demoplaying || cls.state == CA_CINEMATIC || cls.state == CA_LOGO  )
	     && !cls.keyCatchers ) {
		Cvar_Set( "nextdemo", "" );
		key = 27;
	}

	/* escape is always handled special */
	if ( key == K_ESCAPE && down ) {
		if ( cls.keyCatchers & KEYCATCH_MESSAGE ) {
			Message_Key( key );
			return;
		}
		if ( cls.keyCatchers & KEYCATCH_CGAME ) {
			cls.keyCatchers &= ~KEYCATCH_CGAME;
			VM_Call( cgvm, CG_EVENT_HANDLING, 0  );
			return;
		}
		if ( !( cls.keyCatchers & KEYCATCH_UI ) ) {
			switch ( cls.state ) {
			case CA_ACTIVE:
				if ( !clc.demoplaying ) {
					if ( !cl_serverloadwaiting->integer ) {
						VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_INGAME );
					} else {
						VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
					}
				} else {
					VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
				}
				break;
			case CA_CINEMATIC:
			case CA_LOGO:
				CL_Disconnect_f();
				MSS_StopSounds( 0 );
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
				break;
			case CA_CONNECTING:
			case CA_CHALLENGING:
			case CA_CONNECTED:
				/* escape cancels a connection attempt */
				CL_Disconnect( qtrue );
				if ( com_sv_running->integer ) {
					Cvar_Set( "sv_killserver", "1" );
				}
				break;
			default:
				if ( uivm ) {
					VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
				}
				break;
			}
			return;
		}

		VM_Call( uivm, UI_KEY_EVENT, key, down );
		return;
	}

	/* the cgame gets the first look at any other key */
	if ( cgvm && VM_Call( cgvm, CG_CHECK_EXEC_KEY, key, down ) ) {
		return;
	}

	if ( !down ) {
		kb = keys[key].binding;
		if ( kb && kb[0] == '+' ) {
			Com_sprintf( cmd, sizeof( cmd ), "-%s %i %i\n", kb + 1, key, time );
			Cbuf_AddText( cmd );
		}

		if ( ( cls.keyCatchers & KEYCATCH_UI ) && uivm ) {
			VM_Call( uivm, UI_KEY_EVENT, key, down );
		} else if ( ( cls.keyCatchers & KEYCATCH_CGAME ) && cgvm ) {
			VM_Call( cgvm, CG_KEY_EVENT, key, down );
		}
		return;
	}

	if ( cl_bypassMouseInput && cl_bypassMouseInput->integer ) {
		if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3 ) {
			if ( cl_bypassMouseInput->integer == 1 ) {
				bypassMenu = qtrue;
			}
		} else if ( !UI_checkKeyExec( key ) ) {
			bypassMenu = qtrue;
		}
	}

	if ( cls.keyCatchers & KEYCATCH_CONSOLE ) {
		Console_Key( key );
		return;
	}
	if ( ( cls.keyCatchers & KEYCATCH_UI ) && !bypassMenu ) {
		kb = keys[key].binding;
		if ( kb && !Q_stricmp( "help", kb ) && VM_Call( uivm, UI_GET_ACTIVE_MENU ) == UIMENU_HELP ) {
			key = 27;
		}
		VM_Call( uivm, UI_KEY_EVENT, key, down );
		return;
	}
	if ( cls.keyCatchers & KEYCATCH_CGAME ) {
		if ( cgvm ) {
			VM_Call( cgvm, CG_KEY_EVENT, key, down );
		}
		return;
	}
	if ( cls.keyCatchers & KEYCATCH_MESSAGE ) {
		Message_Key( key );
		return;
	}
	if ( cls.state == CA_DISCONNECTED ) {
		Console_Key( key );
		return;
	}

	/* send the bound action */
	kb = keys[key].binding;
	if ( !kb ) {
		if ( key >= K_MOUSE1 ) {
			Com_Printf( "%s is unbound, use controls menu to set.\n", Key_KeynumToString( key, qfalse ) );
		}
		return;
	}

	if ( kb[0] == '+' ) {
		Com_sprintf( cmd, sizeof( cmd ), "%s %i %i\n", kb, key, time );
		Cbuf_AddText( cmd );
	} else {
		Cbuf_AddText( kb );
		Cbuf_AddText( "\n" );
	}
}

void CL_CharEvent( int key ) {
	if ( key == '`' || key == '~' ) {
		return;
	}

	if ( cls.keyCatchers & KEYCATCH_CONSOLE ) {
		Field_CharEvent( &g_consoleField, key );
		return;
	}

	if ( cls.keyCatchers & KEYCATCH_UI ) {
		VM_Call( uivm, UI_KEY_EVENT, key | K_CHAR_FLAG, qtrue );
		return;
	}

	if ( cls.keyCatchers & KEYCATCH_MESSAGE ) {
		Field_CharEvent( &chatField, key );
		return;
	}

	if ( cls.state == CA_DISCONNECTED ) {
		Field_CharEvent( &g_consoleField, key );
	}
}


void Key_Shutdown( void ) {
	unsigned int i;

	for ( i = 0 ; i < MAX_KEYS ; i++ ) {
		if ( keys[i].binding ) {
			Z_FreeInternal( keys[i].binding );
			keys[i].binding = NULL;
		}
	}
}
