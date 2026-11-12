#include "../qcommon/qcommon.h"
#include "cl_vm.h"
#include "cl_local.h"

/* an empty console cell is a space in color 7 */
#define CON_TEXTSIZE            65536
#define DEFAULT_CONSOLE_WIDTH   78
#define CON_EMPTY_TEXT_CELL     0x0720
#define CON_EMPTY_TEXT_PAIR     ( ( CON_EMPTY_TEXT_CELL << 16 ) | CON_EMPTY_TEXT_CELL )

/* text drawing */
#undef  re_Text_Paint
#define re_Text_Paint ( *(void (**)( float x, float y, int font, float scale, const float *color, const char *text, float charWidth, int limit, int style ))&re.Text_Paint )
#undef  re_Text_ConsolePaint
#define re_Text_ConsolePaint ( *(int (**)( float x, float y, int font, float scale, const float *color, const void *text, float charWidth, int limit, int style ))&re.Text_ConsolePaint )

cvar_t *con_boldgamemessagetime;
cvar_t *con_gamemessagetime;
cvar_t *con_minicontime;

cvar_t *con_conspeed;
cvar_t *con_debug;
cvar_t *con_minicon;
cvar_t *con_miniconlines;
cvar_t *monkeytoy;

console_t con;

/*
=================
FastRound

Rounds to the nearest integer, unlike the truncating (int) cast
=================
*/

int FastRound( float f ) {
	double bias = 1.0 / ( 1 << 30 );
	int    i;

	__asm fld   f
	__asm fadd  bias
	__asm fistp i

	return i;
}

int con_fieldWidthPixels = 620;
float con_fieldCharWidth = 8.0f;
float con_fieldCharHeight = 16.0f;

vec4_t console_color = {1.0, 1.0, 1.0, 1.0};

void Con_ToggleConsole_f( void ) {
	Field_Clear( &g_consoleField );
	g_consoleField.widthInPixels = con_fieldWidthPixels;
	g_consoleField.charWidth  = con_fieldCharWidth;
	g_consoleField.charHeight = con_fieldCharHeight;
	g_consoleField.fixedWidth    = 1;

	cls.keyCatchers ^= KEYCATCH_CONSOLE;
}

void Con_Clear_f( void ) {
	unsigned int i;
	for ( i = 0; i < CON_TEXTSIZE / 2; ++i )
		((unsigned int *)con.text)[i] = CON_EMPTY_TEXT_PAIR;
	Con_Bottom();
}

void Con_Dump_f( void ) {
	int          l;
	int          x;
	int          i;
	short     *line;
	fileHandle_t f;
	char         buffer[1024];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "usage: condump <filename>\n" );
		return;
	}

	Com_Printf( "Dumped console text to %s.\n", Cmd_Argv( 1 ) );

	f = FS_FOpenFileWrite( Cmd_Argv( 1 ) );
	if ( !f ) {
		Com_Printf( "ERROR: couldn't open.\n" );
		return;
	}

	/* skip the leading empty lines */
	for ( l = con.current - con.totallines + 1; l <= con.current; l++ ) {
		line = con.text + ( l % con.totallines ) * con.linewidth;
		for ( x = 0; x < con.linewidth; x++ ) {
			if ( ( line[x] & 0xff ) != ' ' )
				break;
		}
		if ( x != con.linewidth )
			break;
	}

	buffer[con.linewidth] = 0;
	for ( ; l <= con.current; l++ ) {
		line = con.text + ( l % con.totallines ) * con.linewidth;
		for ( i = 0; i < con.linewidth; i++ )
			buffer[i] = (char)line[i];
		for ( x = con.linewidth - 1; x >= 0; x-- ) {
			if ( buffer[x] == ' ' )
				buffer[x] = 0;
			else
				break;
		}
		strcat( buffer, "\n" );
		FS_Write( buffer, strlen( buffer ), f );
	}

	FS_FCloseFile( f );
}

void Con_ClearMessageWindow( MessageWindow *window ) {
	memset( window->times, 0, window->count * sizeof( window->times[0] ) );
	memset( window->endTimes, 0, window->count * sizeof( window->endTimes[0] ) );
	window->current_line = 0;
}

void Con_ClearNotify( void ) {
	Con_ClearMessageWindow( &con.notifyWindow );
	Con_ClearMessageWindow( &con.boldWindow );
}

void Con_ClearMiniConsole( void ) {
	Con_ClearMessageWindow( &con.miniconWindow );
}

void Con_ClearSubtitles( void ) {
	Con_ClearMessageWindow( &con.subtitleWindow );
}

void Con_CheckResize( void ) {
	int     i, j, width, oldwidth, oldtotallines, numlines, numchars;
	short tbuf[CON_TEXTSIZE];
	int     vidWidth;

	vidWidth = cls.glconfig.vidWidth;
	if ( vidWidth < 640 )
		vidWidth = 640;

	width = vidWidth / 8 - 2;

	if ( width == con.linewidth )
		return;

	if ( width < 1 ) {
		con.linewidth  = DEFAULT_CONSOLE_WIDTH;
		con.totallines = CON_TEXTSIZE / DEFAULT_CONSOLE_WIDTH;
		{ unsigned int clearIndex; for ( clearIndex = 0; clearIndex < CON_TEXTSIZE / 2; ++clearIndex ) ((unsigned int *)con.text)[clearIndex] = CON_EMPTY_TEXT_PAIR; }
	} else {
		oldwidth       = con.linewidth;
		con.linewidth  = width;
		oldtotallines  = con.totallines;
		con.totallines = CON_TEXTSIZE / con.linewidth;

		numlines = oldtotallines;
		if ( con.totallines < numlines )
			numlines = con.totallines;

		numchars = oldwidth;
		if ( con.linewidth < numchars )
			numchars = con.linewidth;

		memcpy( tbuf, con.text, sizeof( tbuf ) );
		{ unsigned int clearIndex; for ( clearIndex = 0; clearIndex < CON_TEXTSIZE / 2; ++clearIndex ) ((unsigned int *)con.text)[clearIndex] = CON_EMPTY_TEXT_PAIR; }

		for ( i = 0; i < numlines; i++ ) {
			for ( j = 0; j < numchars; j++ ) {
				con.text[( con.totallines - 1 - i ) * con.linewidth + j] =
						tbuf[( ( con.current - i + oldtotallines ) % oldtotallines ) * oldwidth + j];
			}
		}

		Con_ClearNotify();
		Con_ClearMiniConsole();
		Con_ClearSubtitles();
	}

	con.current     = con.totallines - 1;
	con.displayLine = con.current;
}

void Con_InitMessageWindow(
		MessageWindow *window,
		int                *times,
		int                *endTimes,
		int                *lines,
		int                 size,
		int                 activeLines,
		int                 scrollTime,
		int                 fadeIn,
		int                 fadeOut ) {
	window->times       = times;
	window->endTimes    = endTimes;
	window->lines       = lines;
	window->current_line       = 0;
	window->count        = size;
	window->activeLines = activeLines;
	window->scrolltime  = scrollTime;
	window->fadein      = fadeIn;
	window->fadeout     = fadeOut;
}

void Con_Init( void ) {
	int fieldWidthPixels;
	int i;

	con_conspeed = Cvar_Get( "scr_conspeed", "3", 0 );
	con_debug    = Cvar_Get( "con_debug", "0", 1 );
	monkeytoy    = Cvar_Get( "monkeytoy", "1", 1 );

	fieldWidthPixels = con_fieldWidthPixels;

	Field_Clear( &g_consoleField );
	g_consoleField.widthInPixels = con_fieldWidthPixels;
	g_consoleField.charWidth     = con_fieldCharWidth;
	g_consoleField.charHeight    = con_fieldCharHeight;
	g_consoleField.fixedWidth    = 1;

	for ( i = 0; i < COMMAND_HISTORY; i++ ) {
		field_t *f = &historyEditLines[i];

		Field_Clear( f );
		f->widthInPixels = fieldWidthPixels;
		f->charWidth     = con_fieldCharWidth;
		f->charHeight    = con_fieldCharHeight;
		f->fixedWidth    = 1;
	}

	Cmd_AddCommand( "clear", Con_Clear_f );
	Cmd_AddCommand( "condump", Con_Dump_f );
}

void Con_UpdateMessageWindowLine( MessageWindow *window, int extra, int duration ) {
	int i;
	int j;

	window->times[window->current_line]    = cl.serverTime;
	window->endTimes[window->current_line] = cl.serverTime + duration;
	window->lines[window->current_line]    = con.current;

	if ( !extra )
		return;
	if ( window->count <= 0 )
		return;

	window->current_line = ( window->current_line + 1 ) % window->count;

	for ( i = 0; i < window->activeLines; i++ ) {
		j = ( window->current_line + i ) % window->count;
		if ( window->endTimes[j] - window->fadeout > cl.serverTime ) {
			window->times[j]    += cl.serverTime + window->fadeout - window->endTimes[j];
			window->endTimes[j]  = cl.serverTime + window->fadeout;
		}
	}
}

void Con_UpdateNotifyLine( int channel, int extra, int duration ) {
	if ( con.current < 0 )
		return;

	switch ( channel ) {
		case 0: Con_UpdateMessageWindowLine( &con.miniconWindow, extra, duration ); break;
		case 1: Con_UpdateMessageWindowLine( &con.notifyWindow, extra, duration ); break;
		case 2: Con_UpdateMessageWindowLine( &con.boldWindow, extra, duration ); break;
		case 3: Con_UpdateMessageWindowLine( &con.subtitleWindow, extra, duration ); break;
		default: return;
	}
}

void Con_Linefeed( int channel, int duration ) {
	int i;

	Con_UpdateNotifyLine( channel, 1, duration );

	con.display = 0;
	if ( con.displayLine == con.current )
		con.displayLine++;
	con.current++;

	for ( i = 0; i < con.linewidth; i++ )
		con.text[( con.current % con.totallines ) * con.linewidth + i] = CON_EMPTY_TEXT_CELL;
}

void Con_OneTimeInit( void ) {
	cvar_t *miniconLinesCvar;
	int     lines;
	char   *clamped;

	con_gamemessagetime     = Cvar_Get( "con_gamemessagetime", "5", 0 );
	con_boldgamemessagetime = Cvar_Get( "con_boldgamemessagetime", "8", 0 );
	con_minicontime         = Cvar_Get( "con_minicontime", "4", 1 );
	con_minicon             = Cvar_Get( "con_minicon", "0", 1 );
	miniconLinesCvar        = Cvar_Get( "con_miniconlines", "5", 1 );

	Con_InitMessageWindow( &con.notifyWindow, con.notifyTimes, con.notifyEndTimes, con.notifyLines, 8, 3, 250, 250, 500 );
	Con_InitMessageWindow( &con.boldWindow, con.boldTimes, con.boldEndTimes, con.boldLines, 8, 3, 250, 250, 500 );
	Con_InitMessageWindow( &con.subtitleWindow, con.subtitleTimes, con.subtitleEndTimes, con.subtitleLines, 8, 3, 250, 250, 500 );

	lines            = miniconLinesCvar->integer;
	con_miniconlines = miniconLinesCvar;
	if ( lines > 100 ) {
		clamped = va( "%d", 100 );
		Cvar_Set( "con_miniconlines", clamped );
		miniconLinesCvar = con_miniconlines;
	}

	lines = miniconLinesCvar->integer;
	Con_InitMessageWindow( &con.miniconWindow, con.miniconTimes, con.miniconEndTimes, con.miniconLines, lines, 0, 0, 0, 0 );

	con.color[3] = 1.0f;
	con.color[2] = 1.0f;
	con.color[1] = 1.0f;
	con.color[0] = 1.0f;

	con.linewidth = -1;
	Con_CheckResize();
	con.initialized = qtrue;
}

int CL_ConsolePrint_AddLine(
		byte *txt,
		int   channel,
		int   duration,
		int   width,
		int   color ) {
	const byte *s;
	int         l;
	int         softWidth;
	int         len;
	int         lines;
	int         wrapped;
	int         c;

	if ( width <= 0 || width > con.linewidth )
		width = con.linewidth;

	softWidth = width;

	if ( channel == 1 || channel == 2 ) {
		len = SEH_PrintStrlen( (char *)txt );
		if ( len > width ) {
			lines     = (int)ceil( (float)len / width );
			softWidth = (int)( (float)len / lines );
		}
	}

	if ( channel != con.prevChannel && con.display > 0 )
		Con_Linefeed( con.prevChannel, duration );

	wrapped = 0;
	s       = txt;

	while ( ( c = *s ) != 0 ) {
		if ( *s == '^' && s[1] != 0 && s[1] != '^' && s[1] >= '0' && s[1] <= '7' ) {
			color = s[1] & 7;
			s += 2;
			continue;
		}

		for ( l = 0; l < width; l++ ) {
			if ( s[l] <= ' ' )
				break;
		}

		if ( l != width && con.display + l > width ) {
			Con_Linefeed( channel, duration );
			wrapped = 1;
		}

		s++;

		switch ( c ) {
		case '\n':
			Con_Linefeed( channel, duration );
			break;
		case '\r':
			con.display = 0;
			break;
		default:
			if ( con.display != 0 || c != ' ' || !wrapped ) {
				con.text[( con.current % con.totallines ) * con.linewidth + con.display] =
						(short)( ( color << 8 ) | c );
				con.display++;
				if ( con.display >= width || ( con.display >= softWidth && c == ' ' ) ) {
					Con_Linefeed( channel, duration );
					wrapped = 1;
				}
			}
			break;
		}
	}

	if ( con.display > 0 ) {
		if ( channel )
			Con_Linefeed( channel, duration );
		else
			Con_UpdateNotifyLine( channel, 0, duration );
	}
	con.prevChannel = channel;

	return color;
}

void CL_ConsolePrint( int channel, const char *txt, int msgtime, int width ) {
	char        line[0x1000];
	const char *nl;
	int         defaultColor;
	int         len;

	if ( cl_noprint && cl_noprint->integer )
		return;
	if ( channel == CON_CHANNEL_DROP )
		return;
	if ( !con.initialized )
		Con_OneTimeInit();

	if ( !msgtime ) {
		switch ( channel ) {
			case 0:
				msgtime = FastRound( con_minicontime->value * 1000.0f );
				break;
			case 1:
				msgtime = FastRound( con_gamemessagetime->value * 1000.0f );
				break;
			case 2:
				msgtime = FastRound( con_boldgamemessagetime->value * 1000.0f );
				break;
			case 3:
				msgtime = 5000;
				break;
		}
	}
	if ( msgtime < 0 )
		msgtime = 0;

	defaultColor = 7;

	if ( channel != 1 && channel != 2 ) {
		CL_ConsolePrint_AddLine( (byte *)txt, channel, msgtime, width, 7 );
		return;
	}

	if ( strstr( txt, "\n" ) ) {
		nl = strstr( txt, "\n" );
		do {
			if ( *txt == '\n' ) {
				Con_Linefeed( channel, msgtime );
				txt++;
			} else {
				len = (int)( nl - txt ) + 1;
				if ( (unsigned int)len >= sizeof( line ) ) {
					Com_Printf( "Text line too long. Clipping to fit\n" );
					len = sizeof( line );
				}
				strncpy( line, txt, len - 1 );
				line[len - 1] = 0;

				defaultColor = CL_ConsolePrint_AddLine( (byte *)line, channel, msgtime, width, defaultColor );
				txt = nl;
				if ( *nl == '\n' && channel )
					txt = nl + 1;
			}

			if ( !strstr( txt, "\n" ) ) {
				CL_ConsolePrint_AddLine( (byte *)txt, channel, msgtime, width, defaultColor );
				return;
			}
			if ( !txt || !*txt )
				return;
			nl = strstr( txt, "\n" );
		} while ( nl );
		return;
	}

	CL_ConsolePrint_AddLine( (byte *)txt, channel, msgtime, width, 7 );
}

/*
==============================================================================

SAVEGAMES

The notify, bold and subtitle windows go into the savegame: per line the end
time (0 once it has expired), and for a live line its start time and text.

==============================================================================
*/

static int CL_WriteData( byte *buffer, int offset, const void *data, int len, int size ) {
	if ( offset + len > size )
		Com_Error( ERR_DROP, "\x15" "buffer overflow while saving game messages; more than %i bytes used", size );

	memcpy( buffer + offset, data, len );
	return offset + len;
}

static int CL_ReadData( const byte *buffer, int offset, void *data, int len, int size ) {
	if ( offset + len > size )
		Com_Error( ERR_DROP, "\x15" "buffer overflow while restoring game messages; probably due to old or corrupt savegame\n" );

	memcpy( data, buffer + offset, len );
	return offset + len;
}

static int CL_SaveMessageType( byte *buffer, int offset, int size, MessageWindow *window ) {
	int i;
	int line;
	int time;
	short *text;

	for ( i = 0; i < window->count; i++ ) {
		line = ( window->current_line + i ) % window->count;

		time = window->endTimes[line] < cl.serverTime ? 0 : window->endTimes[line];
		offset = CL_WriteData( buffer, offset, &time, sizeof( time ), size );
		if ( time <= 0 )
			continue;

		time = window->times[line];
		offset = CL_WriteData( buffer, offset, &time, sizeof( time ), size );
		text = &con.text[( window->lines[line] % con.totallines ) * con.linewidth];
		offset = CL_WriteData( buffer, offset, text, con.linewidth * sizeof( short ), size );
	}

	return offset;
}

static int CL_RestoreMessageType( const byte *buffer, int offset, int size, MessageWindow *window, int channel, int linewidth ) {
	short *text;
	int    copySize;
	int    i;

	text = Z_MallocInternal( linewidth * sizeof( short ) );

	copySize = ( linewidth < con.linewidth ? linewidth : con.linewidth ) * sizeof( short );

	window->current_line = 0;
	for ( i = 0; i < window->count; i++ ) {
		offset = CL_ReadData( buffer, offset, &window->endTimes[i], sizeof( int ), size );
		if ( window->endTimes[i] <= 0 )
			continue;

		offset = CL_ReadData( buffer, offset, &window->times[i], sizeof( int ), size );
		offset = CL_ReadData( buffer, offset, text, linewidth * sizeof( short ), size );
		Com_Memcpy( &con.text[( con.current % con.totallines ) * con.linewidth], text, copySize );
		window->lines[i] = con.current;
		con.current++;
	}

	Z_FreeInternal( text );
	return offset;
}

int CL_SaveMessages( byte *buffer, int size ) {
	int offset;

	offset = CL_WriteData( buffer, 0, &con.linewidth, sizeof( con.linewidth ), size );
	offset = CL_SaveMessageType( buffer, offset, size, &con.notifyWindow );
	offset = CL_SaveMessageType( buffer, offset, size, &con.boldWindow );
	offset = CL_SaveMessageType( buffer, offset, size, &con.subtitleWindow );
	return offset;
}

int CL_RestoreMessages( const byte *buffer, int size ) {
	qboolean atBottom;
	int      linewidth;
	int      offset;
	int      i;

	atBottom = ( con.displayLine == con.current );

	if ( con.display > 0 )
		Con_Linefeed( con.prevChannel, 0 );

	offset = CL_ReadData( buffer, 0, &linewidth, sizeof( linewidth ), size );
	offset = CL_RestoreMessageType( buffer, offset, size, &con.notifyWindow, 1, linewidth );
	offset = CL_RestoreMessageType( buffer, offset, size, &con.boldWindow, 2, linewidth );
	offset = CL_RestoreMessageType( buffer, offset, size, &con.subtitleWindow, 3, linewidth );

	for ( i = 0; i < con.linewidth; i++ )
		con.text[( con.current % con.totallines ) * con.linewidth + i] = CON_EMPTY_TEXT_CELL;

	if ( atBottom )
		con.displayLine = con.current;

	return offset;
}

/*
=================
CL_ConsoleFixPosition

Scrolls back down to the last message, so an error is not left out of view
=================
*/
void CL_ConsoleFixPosition( void ) {
	CL_ConsolePrint( 0, "\n", 0, 0 );
	con.displayLine = con.current - 1;
}

void Con_DrawInput( void ) {
	int y;

	if ( !cls.state || ( cls.keyCatchers & KEYCATCH_CONSOLE ) != 0 ) {
		y = con.vislines - 32;
		re.SetColor( con.color );
		SCR_DrawSmallChar( ']', (int)con.xadjust, y );
		Field_Draw( &g_consoleField, (int)con.xadjust + 8, y, 1 );
	}
}

int Con_DrawStringOnHUD( int x, int y, const short *text, int cellCount, float alpha, int center ) {
	int   flags;
	float scale;
	float colorVec[4];

	flags = 0;
	colorVec[0] = 1.0f;
	colorVec[1] = 1.0f;
	colorVec[2] = 1.0f;
	scale = 0.25f;
	colorVec[3] = alpha;
	if ( center ) {
		flags = 4;
		scale = 1.0f / 3.0f;
		x += re.Text_ConsoleWidth( text, 4, 1.0f / 3.0f, 0.0f, cellCount ) / -2;
	}
	return re_Text_ConsolePaint( (float)x, (float)( y + 12 ), flags, scale, colorVec, text, 0, cellCount, 3 );
}

void Con_DrawMessageWindowBottomUp( MessageWindow *window, int charset,
                                            int yStart, float alpha, int isSubtitle ) {
	int    slot;
	int    line;
	int    idx;
	int    startTime;
	int    endTime;
	int    lineHeight;
	float  alphaOut;
	int    elapsed;

	lineHeight = isSubtitle ? 16 : 12;

	/* age out expired lines and accumulate the scroll-in offset */
	for ( slot = window->current_line; slot < window->current_line + window->count; slot++ ) {
		idx       = slot % window->count;
		startTime = window->times[idx];
		if ( !startTime )
			continue;

		if ( startTime > cl.serverTime )
			window->times[idx] = 0;
		else {
			elapsed = cl.serverTime - startTime;
			if ( elapsed < window->scrolltime )
				yStart += FastRound( (float)( ( 1.0f - (float)elapsed / window->scrolltime ) * lineHeight ) );
		}
	}

	/* draw the surviving lines from the bottom up */
	for ( line = window->current_line + window->count - 1; line >= window->current_line; line-- ) {
		idx       = line % window->count;
		startTime = window->times[idx];
		if ( !startTime )
			continue;

		endTime = window->endTimes[idx];
		if ( cl.serverTime - endTime >= 0 ) {
			window->times[idx] = 0;
			continue;
		}

		elapsed = cl.serverTime - startTime;
		if ( elapsed < window->fadein )
			alphaOut = (float)( (double)elapsed * alpha / window->fadein );
		else if ( endTime - cl.serverTime < window->fadeout )
			alphaOut = (float)( (double)( endTime - cl.serverTime ) * alpha / window->fadeout );
		else
			alphaOut = alpha;

		yStart -= lineHeight;
		Con_DrawStringOnHUD( charset, yStart,
		                     &con.text[con.linewidth * ( window->lines[idx] % con.totallines )],
		                     con.linewidth, alphaOut, isSubtitle );
	}
}

void Con_DrawMessageWindow(
		int                 yStart,
		MessageWindow *window,
		int                 orientation,
		int                 charset,
		float               alpha ) {
	int   upward;
	int   groupCount;
	int   slot;
	int   slotIdx;
	int   y;
	int   savedY;
	int   startTime;
	int   endTime;
	short *textPtr;
	int   scanIdx;
	int   scanTime;
	int   scrollDelta;
	float colorAlpha;

	savedY = 0;


	if ( cls.keyCatchers & ( KEYCATCH_UI | KEYCATCH_CGAME ) )
		return;

	switch ( orientation ) {
		case 0:
			upward = 0;
			break;
		case 1:
			upward = 1;
			break;
		case 2:
		case 3:
			Con_DrawMessageWindowBottomUp( window, charset, yStart, alpha, orientation == 3 );
			return;
		default:
			return;
	}

	groupCount = 0;
	y = yStart;
	if ( upward )
		y = yStart - 12;

	for ( slot = window->current_line; slot < window->current_line + window->count; slot++ ) {
		slotIdx   = slot % window->count;
		startTime = window->times[slotIdx];
		if ( !startTime )
			continue;

		if ( startTime > cl.serverTime ) {
			window->times[slotIdx] = 0;
			continue;
		}

		endTime = window->endTimes[slotIdx];
		if ( cl.serverTime > endTime ) {
			scrollDelta = endTime + window->scrolltime - cl.serverTime;
			if ( scrollDelta > 0 ) {
				if ( upward )
					y -= FastRound( (float)( scrollDelta ) / window->scrolltime * 12.0f );
				else
					y += FastRound( (float)( scrollDelta ) / window->scrolltime * 12.0f );
			}
			continue;
		}


		colorAlpha = alpha;
		if ( cl.serverTime - startTime < window->fadein )
			colorAlpha = (float)( cl.serverTime - startTime ) / window->fadein * alpha;
		else if ( endTime - cl.serverTime < window->fadeout )
			colorAlpha = (float)( endTime - cl.serverTime ) / window->fadeout * alpha;

		textPtr = &con.text[con.linewidth * ( window->lines[slotIdx] % con.totallines )];

		if ( upward ) {
			if ( !groupCount ) {
				scanTime = window->times[slot % window->count];
				for ( scanIdx = slot + 1; scanIdx < window->current_line + window->count; scanIdx++ ) {
					if ( window->times[scanIdx % window->count] != scanTime )
						break;
					groupCount++;
				}
				if ( groupCount ) {
					y = y - 12 * groupCount;
					savedY = y;
					groupCount++;
				}
			} else {
				y = y + 24;
			}
		}

		Con_DrawStringOnHUD( charset, y, textPtr, con.linewidth, colorAlpha, 0 );

		if ( upward ) {
			if ( groupCount ) {
				if ( --groupCount == 0 )
					y = savedY;
			}
			y = y - 12;
		} else {
			y = y + 12;
		}
	}
}

void Con_DrawNotify( int charset, float alpha, int orientation, int yStart ) {
	Con_DrawMessageWindow( charset, &con.notifyWindow, orientation, yStart, alpha );
}

void Con_DrawBoldMessages( int charset, float alpha, int orientation, int yStart ) {
	Con_DrawMessageWindow( charset, &con.boldWindow, orientation, yStart, alpha );
}

void Con_DrawMiniConsole( int yStart, int charset, float alpha ) {
	char *clamped;

	if ( con_miniconlines->integer > 100 ) {
		clamped = va( "%d", 100 );
		Cvar_Set( "con_miniconlines", clamped );
	}
	con.miniconWindow.count = con_miniconlines->integer;
	Con_DrawMessageWindow( charset, &con.miniconWindow, 0, yStart, alpha );
}

void Con_DrawSubtitles( int charset, float alpha, int orientation, int yStart ) {
	Con_DrawMessageWindow( charset, &con.subtitleWindow, orientation, yStart, alpha );
}

void Con_DrawSolidConsole( float frac ) {
	int         i, x, y;
	int         rows;
	int         row;
	int         lines;
	vec4_t      color;
	const char *version;

	lines = (int)( (double)cls.glconfig.vidHeight * frac );
	if ( lines <= 0 )
		return;
	if ( lines > cls.glconfig.vidHeight )
		lines = cls.glconfig.vidHeight;

	con.xadjust = (float)( cls.glconfig.vidWidth / 640.0f ) * 8.0f;

	/* draw the background */
	y = (int)( (float)frac * 480.0f - 2.0f );
	if ( y < 1 )
		y = 0;
	else
		SCR_DrawPic( 0, 0, 640, (float)y, cls.consoleShader );

	color[0] = 0.0f;
	color[1] = 0.0f;
	color[2] = 0.0f;
	color[3] = 0.6f;
	SCR_FillRect( color, 0, (float)y, 640, 2 );

	/* draw the version number */
	version = com_version->string;
	SCR_DrawSmallStringExt( version, g_color_table[7],
	                        cls.glconfig.vidWidth - 8 * (int)strlen( version ), lines - 18 );

	/* draw the text */
	con.vislines = lines;
	rows = ( lines - 8 ) / 8;
	y    = lines - 48;

	/* draw from the bottom up */
	if ( con.displayLine != con.current ) {
		/* draw arrows to show the buffer is backscrolled */
		re.SetColor( g_color_table[7] );
		for ( x = 0; x < con.linewidth; x += 4 )
			SCR_DrawSmallChar( '^', (int)con.xadjust + ( x + 1 ) * 8, y );
		y -= 16;
		rows--;
	}

	row = con.displayLine;
	if ( con.display == 0 )
		row--;

	for ( i = 0; i < rows; i++, y -= 16, row-- ) {
		if ( row < 0 )
			break;
		if ( con.current - row >= con.totallines )
			continue;   /* past scrollback wrap point */

		SCR_DrawConsoleString( (int)con.xadjust, y,
		                       &con.text[( row % con.totallines ) * con.linewidth],
		                       g_color_table[7], con.linewidth );
	}

	/* draw the input prompt, user text, and cursor if desired */
	Con_DrawInput();

	re.SetColor( 0 );
}

void Con_DrawConsole( void ) {
	Con_CheckResize();

	switch ( cls.state ) {
		case CA_DISCONNECTED:
			if ( !( cls.keyCatchers & KEYCATCH_UI ) ) {
				Con_DrawSolidConsole( 1.0 );
				return;
			}
			break;
		case CA_LOADING:
			if ( con_debug->integer && !( cls.keyCatchers & KEYCATCH_UI ) )
				Con_DrawSolidConsole( 1.0 );
			return;
		case CA_ACTIVE:
			if ( con.displayFrac == 0.0f )
				return;
			if ( con_debug->integer == 2 ) {
				Con_DrawSolidConsole( con.displayFrac + con.displayFrac );
				return;
			}
			break;
	}

	if ( con.displayFrac != 0.0f )
		Con_DrawSolidConsole( con.displayFrac );
}

/*
=================
Con_RunConsole

Scroll it up or down
=================
*/
void Con_RunConsole( void ) {
	con.finalFrac = 0.5f;
	if ( ( cls.keyCatchers & KEYCATCH_CONSOLE ) == 0 )
		con.finalFrac = 0.0f;

	if ( con.finalFrac < con.displayFrac ) {
		con.displayFrac -= (float)cls.realFrametime * con_conspeed->value * 0.001f;
		if ( con.finalFrac > con.displayFrac )
			con.displayFrac = con.finalFrac;
	} else if ( con.finalFrac > con.displayFrac ) {
		con.displayFrac += (float)cls.realFrametime * con_conspeed->value * 0.001f;
		if ( con.finalFrac < con.displayFrac )
			con.displayFrac = con.finalFrac;
	}
}

void Con_PageUp( void ) {
	con.displayLine -= 2;
	if ( con.current - con.displayLine >= con.totallines )
		con.displayLine = con.current - con.totallines + 1;
}

void Con_PageDown( void ) {
	con.displayLine += 2;
	if ( con.displayLine > con.current )
		con.displayLine = con.current;
}

void Con_Top( void ) {
	con.displayLine = con.totallines;
	if ( con.current - con.totallines >= con.totallines )
		con.displayLine = con.current - con.totallines + 1;
}

void Con_Bottom( void ) {
	con.displayLine = con.current;
}

void Con_Close( void ) {
	if ( com_cl_running->integer ) {
		Field_Clear( &g_consoleField );
		Con_ClearNotify();
		Con_ClearMiniConsole();
		Con_ClearSubtitles();
		cls.keyCatchers &= ~KEYCATCH_CONSOLE;
		con.finalFrac   = 0.0f;
		con.displayFrac = 0.0f;
	}
}
