#include "../qcommon/qcommon.h"
#include "cl_vm.h"
#include "cl_local.h"
#include "../qcommon/pb_engine.h"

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
cvar_t *con_restricted;

cvar_t *con_conspeed;
cvar_t *con_debug;
cvar_t *con_minicon;
cvar_t *con_miniconlines;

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

void Con_MessageMode_f( void ) {
	chat_playerNum = -1;
	chat_team      = qfalse;
	chat_squad     = qfalse;
	Field_Clear( &chatField );
	chatField.widthInPixels = 588;
	chatField.charWidth     = 0.0f;
	chatField.charHeight    = 16.0f;
	chatField.fixedWidth    = 0;
	cls.keyCatchers ^= KEYCATCH_MESSAGE;
}

void Con_MessageMode2_f( void ) {
	chat_playerNum = -1;
	chat_team      = qtrue;
	chat_squad     = qfalse;
	Field_Clear( &chatField );
	chatField.widthInPixels = 543;
	chatField.charWidth     = 0.0f;
	chatField.charHeight    = 16.0f;
	chatField.fixedWidth    = 0;
	cls.keyCatchers ^= KEYCATCH_MESSAGE;
}

void Con_MessageMode3_f( void ) {
	chat_playerNum = VM_Call( cgvm, CG_CROSSHAIR_PLAYER );
	if ( chat_playerNum < 0 || chat_playerNum >= MAX_CLIENTS ) {
		chat_playerNum = -1;
		return;
	}
	chat_team  = qfalse;
	chat_squad = qfalse;
	Field_Clear( &chatField );
	chatField.widthInPixels = 588;
	chatField.charWidth     = 0.0f;
	chatField.charHeight    = 16.0f;
	chatField.fixedWidth    = 0;
	cls.keyCatchers ^= KEYCATCH_MESSAGE;
}

void Con_MessageSquad_f( void ) {
	chat_playerNum = -1;
	chat_team      = qfalse;
	chat_squad     = qtrue;
	Field_Clear( &chatField );
	chatField.widthInPixels = 543;
	chatField.charWidth     = 0.0f;
	chatField.charHeight    = 16.0f;
	chatField.fixedWidth    = 0;
	cls.keyCatchers ^= KEYCATCH_MESSAGE;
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

/*
================
Con_JumpToDemoEnd_f

Plays the demo through to the given number of bytes before its end
================
*/
void Con_JumpToDemoEnd_f( void ) {
	int bytesFromEnd;
	int pos;

	if ( !clc.demoplaying || !clc.demofile )
		return;

	if ( Cmd_Argc() >= 2 )
		bytesFromEnd = atoi( Cmd_Argv( 1 ) );
	else
		bytesFromEnd = 0;

	pos = FS_FTell( clc.demofile );
	if ( FS_filelength( clc.demofile ) - bytesFromEnd < pos )
		FS_Seek( clc.demofile, 0, FS_SEEK_SET );

	while ( clc.demofile ) {
		pos = FS_FTell( clc.demofile );
		if ( FS_filelength( clc.demofile ) - pos < bytesFromEnd )
			break;
		CL_ReadDemoMessage();
		cl.serverTime = cl.snap.serverTime;
		cls.realtime  = cl.snap.serverTime - cl.serverTimeDelta;
	}
}

void Con_Init( void ) {
	int fieldWidthPixels;
	int i;

	con_conspeed   = Cvar_Get( "scr_conspeed", "3", 0 );
	con_debug      = Cvar_Get( "con_debug", "0", 1 );
	con_restricted = Cvar_Get( "con_restricted", "0", 16 );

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

	Cmd_AddCommand( "toggleconsole", Con_ToggleConsole_f );
	Cmd_AddCommand( "messagemode", Con_MessageMode_f );
	Cmd_AddCommand( "messagemode2", Con_MessageMode2_f );
	Cmd_AddCommand( "messagemode3", Con_MessageMode3_f );
	Cmd_AddCommand( "messagesquad", Con_MessageSquad_f );
	Cmd_AddCommand( "clear", Con_Clear_f );
	Cmd_AddCommand( "condump", Con_Dump_f );
	Cmd_AddCommand( "jumptodemoend", Con_JumpToDemoEnd_f );
}

void Con_UpdateMessageWindowLine( MessageWindow *window, int extra, int duration ) {
	int i;
	int j;
	int lineTime;

	window->times[window->current_line]    = Sys_Milliseconds();
	window->endTimes[window->current_line] = Sys_Milliseconds() + duration;
	window->lines[window->current_line]    = con.current;

	if ( !extra )
		return;
	if ( window->count <= 0 )
		return;

	window->current_line = ( window->current_line + 1 ) % window->count;

	for ( i = 0; i < window->activeLines; i++ ) {
		j = ( window->current_line + i ) % window->count;
		if ( window->endTimes[j] - window->fadeout > Sys_Milliseconds() ) {
			lineTime = window->endTimes[j] - window->times[j];
			window->times[j]    = window->fadeout - lineTime + Sys_Milliseconds();
			window->endTimes[j] = window->fadeout + Sys_Milliseconds();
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
		if ( *s == '^' && s[1] != 0 && s[1] != '^' && s[1] >= '0' && s[1] <= '9' ) {
			color = (byte)ColorIndex( s[1] );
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

void CL_AddConsoleInfoChar( int ch, int color ) {
	con.text[( con.current % con.totallines ) * con.linewidth + con.display] =
			(short)( ( color << 8 ) | ch );
	con.display++;
}

void CL_AddConsoleInfoColor( int base, const float *rgb ) {
	int v;
	v = (int)( rgb[0] * 255.0f );
	if ( v < 0 ) v = 0; else if ( v > 255 ) v = 255;
	CL_AddConsoleInfoChar( v, base );
	v = (int)( rgb[1] * 255.0f );
	if ( v < 0 ) v = 0; else if ( v > 255 ) v = 255;
	CL_AddConsoleInfoChar( v, base + 1 );
	v = (int)( rgb[2] * 255.0f );
	if ( v < 0 ) v = 0; else if ( v > 255 ) v = 255;
	CL_AddConsoleInfoChar( v, base + 2 );
}

void CL_AddDeathMessageText( const char *txt, int color ) {
	int  row;
	int  c;
	int col;


	col = color;
	if ( color < 0 )
		col = 7;

	row = con.current % con.totallines;

	while ( ( c = *txt ) != 0 ) {
		if ( *txt == '^' && txt[1] != 0 && txt[1] != '^' && txt[1] >= '0' && txt[1] <= '9' ) {
			if ( color < 0 )
				col = (byte)ColorIndex( txt[1] );
			txt += 2;
		} else {
			txt++;
			if ( c != '\n' && c != '\r' ) {
				con.text[row * con.linewidth + con.display] = (short)( ( col << 8 ) | c );
				con.display++;
			}
		}
	}
}

void CL_DeathMessagePrint(
		const char  *attacker,
		int          channel,
		const float *attackerColor,
		const char  *victim,
		const float *victimColor,
		const char  *iconName,
		float        iconWidth,
		float        iconHeight,
		const float *iconColor,
		int          duration ) {
	int color;

	if ( cl_noprint && cl_noprint->integer )
		return;
	if ( channel == 4 )
		return;

	if ( con.initialized == qfalse )
		Con_OneTimeInit();

	if ( !duration ) {
		switch ( channel ) {
			case 0:
				duration = FastRound( con_minicontime->value * 1000.0f );
				break;
			case 1:
				duration = FastRound( con_gamemessagetime->value * 1000.0f );
				break;
			case 2:
				duration = FastRound( con_boldgamemessagetime->value * 1000.0f );
				break;
			case 3:
				duration = 5000;
				break;
			default:
				break;
		}
	}
	if ( duration < 0 )
		duration = 0;

	if ( con.display > 0 )
		Con_Linefeed( con.prevChannel, duration );

	color = ColorIndex( COLOR_WHITE );
	if ( *attacker ) {
		CL_AddConsoleInfoColor( 10, attackerColor );
		CL_AddDeathMessageText( attacker, color );
		CL_AddDeathMessageText( " ", color );
	}

	CL_AddConsoleInfoColor( 13, iconColor );

	CL_AddConsoleInfoChar( (int)( iconWidth * 32.0f ), 16 );
	CL_AddConsoleInfoChar( (int)( iconHeight * 32.0f ), 17 );

	CL_AddDeathMessageText( iconName, 18 );
	CL_AddDeathMessageText( " ", color );

	CL_AddConsoleInfoColor( 10, victimColor );
	CL_AddDeathMessageText( victim, color );

	if ( channel )
		Con_Linefeed( channel, duration );
	else
		Con_UpdateNotifyLine( channel, 0, duration );
	con.prevChannel = channel;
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
	int    lineHeight;
	float  alphaOut;
	int    elapsed;

	lineHeight = isSubtitle ? 16 : 12;

	/* age out expired lines and accumulate the scroll-in offset */
	for ( slot = window->current_line; slot < window->current_line + window->count; slot++ ) {
		idx = slot % window->count;
		if ( !window->times[idx] )
			continue;

		if ( window->times[idx] > Sys_Milliseconds() )
			window->times[idx] = 0;
		else {
			elapsed = Sys_Milliseconds() - window->times[idx];
			if ( elapsed < window->scrolltime )
				yStart += FastRound( (float)( ( 1.0f - (float)elapsed / window->scrolltime ) * lineHeight ) );
		}
	}

	/* draw the surviving lines from the bottom up */
	for ( line = window->current_line + window->count - 1; line >= window->current_line; line-- ) {
		idx = line % window->count;
		if ( !window->times[idx] )
			continue;

		if ( Sys_Milliseconds() - window->endTimes[idx] >= 0 ) {
			window->times[idx] = 0;
			continue;
		}

		elapsed = Sys_Milliseconds() - window->times[idx];
		if ( elapsed < window->fadein )
			alphaOut = (float)( (double)elapsed * alpha / window->fadein );
		else if ( window->endTimes[idx] - Sys_Milliseconds() < window->fadeout )
			alphaOut = (float)( (double)( window->endTimes[idx] - Sys_Milliseconds() ) * alpha / window->fadeout );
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
	short *textPtr;
	int   scanIdx;
	int   msec;
	float colorAlpha;

	savedY = 0;


	if ( cl.snap.ps.pm_type != PM_INTERMISSION && ( cls.keyCatchers & ( KEYCATCH_UI | KEYCATCH_CGAME ) ) != 0 )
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
		slotIdx = slot % window->count;
		if ( !window->times[slotIdx] )
			continue;

		if ( window->times[slotIdx] > Sys_Milliseconds() ) {
			window->times[slotIdx] = 0;
			continue;
		}

		if ( Sys_Milliseconds() > window->endTimes[slotIdx] ) {
			msec = window->endTimes[slotIdx] + window->scrolltime - Sys_Milliseconds();
			if ( msec > 0 ) {
				if ( upward )
					y -= FastRound( (float)( msec ) / window->scrolltime * 12.0f );
				else
					y += FastRound( (float)( msec ) / window->scrolltime * 12.0f );
			}
			continue;
		}


		colorAlpha = alpha;
		if ( Sys_Milliseconds() - window->times[slotIdx] < window->fadein )
			colorAlpha = (float)( Sys_Milliseconds() - window->times[slotIdx] ) / window->fadein * alpha;
		else if ( window->endTimes[slotIdx] - Sys_Milliseconds() < window->fadeout )
			colorAlpha = (float)( window->endTimes[slotIdx] - Sys_Milliseconds() ) / window->fadeout * alpha;

		textPtr = &con.text[con.linewidth * ( window->lines[slot % window->count] % con.totallines )];

		if ( upward ) {
			if ( !groupCount ) {
				msec = window->times[slot % window->count];
				for ( scanIdx = slot + 1; scanIdx < window->current_line + window->count; scanIdx++ ) {
					if ( window->times[scanIdx % window->count] != msec )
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

void Con_DrawSay( int y ) {
	char *text;
	int   textWidth;
	float textColor[4];

	textColor[0] = 1.0f;
	textColor[1] = 1.0f;
	textColor[2] = 1.0f;
	textColor[3] = 1.0f;

	if ( ( cls.keyCatchers & KEYCATCH_MESSAGE ) != 0 ) {
		if ( chat_team ) {
			text = va( "%s:", SEH_SafeTranslateString( "EXE_SAYTEAM" ) );
			re_Text_Paint( 8.0f, (float)( y + 16 ), 0, 1.0f / 3.0f, textColor, text, 0, 0, 3 );
			textWidth = re.Text_Width( text, 0, 1.0f / 3.0f, 0.0f, 0 ) + 8;
		} else if ( chat_squad ) {
			text = va( "%s:", SEH_SafeTranslateString( "PATCH_1_5_SAYSQUAD" ) );
			re_Text_Paint( 8.0f, (float)( y + 16 ), 0, 1.0f / 3.0f, textColor, text, 0, 0, 3 );
			textWidth = re.Text_Width( text, 0, 1.0f / 3.0f, 0.0f, 0 ) + 8;
		} else {
			text = va( "%s:", SEH_SafeTranslateString( "EXE_SAY" ) );
			re_Text_Paint( 8.0f, (float)( y + 16 ), 0, 1.0f / 3.0f, textColor, text, 0, 0, 3 );
			textWidth = re.Text_Width( text, 0, 1.0f / 3.0f, 0.0f, 0 ) + 8;
		}
		Field_Draw( &chatField, textWidth, y, 1 );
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
	i = strlen( com_version->string );
	CL_LookupColor( COLOR_WHITE, color );
	SCR_DrawSmallStringExt( com_version->string, color, cls.glconfig.vidWidth - 8 * i, lines - 18 );

	/* draw the text */
	con.vislines = lines;
	rows = ( lines - 8 ) / 8;
	y    = lines - 48;

	/* draw from the bottom up */
	if ( con.displayLine != con.current ) {
		/* draw arrows to show the buffer is backscrolled */
		CL_LookupColor( COLOR_WHITE, color );
		re.SetColor( color );
		for ( x = 0; x < con.linewidth; x += 4 )
			SCR_DrawSmallChar( '^', (int)con.xadjust + ( x + 1 ) * 8, y );
		y -= 16;
		rows--;
	}

	row = con.displayLine;
	if ( con.display == 0 )
		row--;

	CL_LookupColor( COLOR_WHITE, color );

	for ( i = 0; i < rows; i++, y -= 16, row-- ) {
		if ( row < 0 )
			break;
		if ( con.current - row >= con.totallines )
			continue;   /* past scrollback wrap point */

		SCR_DrawConsoleString( (int)con.xadjust, y,
		                       &con.text[( row % con.totallines ) * con.linewidth],
		                       color, con.linewidth );
	}

	/* draw the input prompt, user text, and cursor if desired */
	Con_DrawInput();

	re.SetColor( 0 );
}

void Con_DrawConsole( void ) {
	Con_CheckResize();

	if ( cls.state ) {
		if ( cls.state == CA_ACTIVE ) {
			if ( con.displayFrac == 0.0f )
				return;
			if ( con_debug->integer == 2 ) {
				Con_DrawSolidConsole( con.displayFrac + con.displayFrac );
				return;
			}
		}
	} else if ( ( cls.keyCatchers & ( KEYCATCH_UI | KEYCATCH_CGAME ) ) == 0 ) {
		Con_DrawSolidConsole( 1.0 );
		return;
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

int con_fieldWidthPixels = 620;
float con_fieldCharWidth = 8.0f;
float con_fieldCharHeight = 16.0f;

vec4_t console_color = {1.0, 1.0, 1.0, 1.0};

void Con_ToggleConsole_f( void ) {
	if ( cls.state == CA_DISCONNECTED && cls.keyCatchers == KEYCATCH_CONSOLE ) {
		CL_StartDemoLoop();
		return;
	}

	if ( con_restricted->integer && !keys_shiftDown
	     && !( cls.keyCatchers & KEYCATCH_CONSOLE ) ) {
		return;
	}

	Field_Clear( &g_consoleField );
	g_consoleField.widthInPixels = con_fieldWidthPixels;
	g_consoleField.charWidth  = con_fieldCharWidth;
	g_consoleField.charHeight = con_fieldCharHeight;
	g_consoleField.fixedWidth    = 1;

	cls.keyCatchers ^= KEYCATCH_CONSOLE;
}

void CL_ConsolePrint( int channel, const char *txt, int msgtime, int width ) {
	char        line[0x1000];
	const char *nl;
	int         defaultColor;
	unsigned int len;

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

	if ( channel == 1 || channel == 2 ) {
		/* the message windows take one line at a time, the newline included */
		for ( nl = strchr( txt, '\n' ); nl; nl = strchr( txt, '\n' ) ) {
			len = nl - txt + 1;
			if ( len > sizeof( line ) - 1 )
				len = sizeof( line ) - 1;
			memcpy( line, txt, len );
			line[len] = 0;
			defaultColor = CL_ConsolePrint_AddLine( (byte *)line, channel, msgtime, width, defaultColor );
			txt = nl + 1;
		}
	}

	CL_ConsolePrint_AddLine( (byte *)txt, channel, msgtime, width, defaultColor );
}

/*
=================
PbMsgToScreen

A PunkBuster message: the console of a dedicated server, the game message
window of a client
=================
*/
void PbMsgToScreen( char *prefix, char *msg ) {
	if ( com_dedicated && com_dedicated->integer ) {
		Com_Printf( "%s: %s\n", prefix, msg );
		return;
	}
	CL_ConsolePrint( 1, va( "%s: %s", prefix, msg ), 0, 0 );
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
