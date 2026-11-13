/*
 * tr_font.c -- font registration and text drawing.
 *
 * Fonts are pre-rendered bitmaps (fontImage_%i.dat) plus a CJK ("asian") atlas.
 */

#include "../qcommon/qcommon.h"
#include "tr_local.h"

int registeredFontCount;
int asianLoaded;
char s_consoleTextBuffer[1024];
int rendererAsianFontLoadedLanguage = -1;
int asianNumShaders;
int g_asianFontPageDimension;
int asianShaders[4];
int asianLastShaderHalfHeight;
byte *fdFile;
int fdOffset;

unsigned int Japanese_CollapseShiftJISCode( int uiCode );
unsigned int Korean_CollapseKSC5601HangulCode( int uiCode );
int          Taiwanese_CollapseBig5Code( int uiCode );
#ifndef SINGLEPLAYER
unsigned int Chinese_CollapseGBCode( int uiCode );
#endif

#define asianFontLoaded           asianLoaded    /* CJK atlas is registered */
#define asianFontLoadedLanguage   rendererAsianFontLoadedLanguage

/* RE_RegisterFont's font cache */
static fontInfo_t registeredFont[8];

/* The CJK atlas glyph: R_LoadAsianFont sets up its metrics, R_GetCharacterGlyph
 * rewrites its atlas coordinates and page handle in place. */
glyphInfo_t asianGlyph;

/*
=================
R_LoadAsianFont

Register the CJK atlas pages for the current language and set up the metrics
of the shared asianGlyph.
=================
*/
void R_LoadAsianFont( int imageTrack ) {
	int         page;
	const char *prefix;
	int         pageCount;
	int         cellSize;
	char        shaderName[MAX_QPATH];

	if ( !g_currentAsian ) {
		asianFontLoaded = 0;
		return;
	}

	if ( asianFontLoaded && asianFontLoadedLanguage == cl_language->integer )
		return;

	switch ( cl_language->integer ) {
		case 8:                                        /* Korean */
			g_asianFontPageDimension = 32;
			prefix = "kor";
			pageCount = 3;
			break;
		case 9:                                        /* Taiwanese */
			g_asianFontPageDimension = 64;
			pageCount = 4;
			prefix = "tai";
			break;
		case 10:                                       /* Japanese */
			g_asianFontPageDimension = 64;
			prefix = "jap";
			pageCount = 3;
			break;
#ifndef SINGLEPLAYER
		case 11:                                       /* Chinese */
			g_asianFontPageDimension = 64;
			prefix = "chi";
			pageCount = 3;
			break;
#endif
		default:
			asianFontLoaded = 0;
			return;
	}

	asianNumShaders = pageCount;
	for ( page = 0; page < asianNumShaders; page++ ) {
		Com_sprintf( shaderName, sizeof( shaderName ), "font/%s_%d_1024_%d.tga",
		             prefix, 1024 / g_asianFontPageDimension, page );
		asianShaders[page] = RE_RegisterShaderNoMip( shaderName, imageTrack );
	}

	cellSize = 1024 / g_asianFontPageDimension;
	asianLastShaderHalfHeight = 1;
	asianGlyph.horzBearing = 0;
	asianFontLoaded = 1;
	asianGlyph.height      = cellSize;
	asianGlyph.top         = cellSize;
	asianGlyph.imageWidth  = cellSize;
	asianGlyph.vertBearing = (float)cellSize;
	asianGlyph.imageHeight = cellSize;
	asianGlyph.xSkip       = asianGlyph.vertBearing;
}

/*
=================
R_GetAsianCode

Collapse a CJK codepoint to its atlas index for the active language, or 0.
=================
*/
int R_GetAsianCode( int character ) {
	int code = 0;
	if ( asianFontLoaded ) {
		switch ( cl_language->integer ) {
			case 8:  code = Korean_CollapseKSC5601HangulCode( character ); break;
			case 9:  code = Taiwanese_CollapseBig5Code( character ); break;
			case 10: code = Japanese_CollapseShiftJISCode( character ); break;
#ifndef SINGLEPLAYER
			case 11: code = Chinese_CollapseGBCode( character ); break;
#endif
		}
	}
	return code;
}

/*
=====================
R_GetCharacterGlyph

The glyph of a character.  The CJK characters share asianGlyph, set up for the
one asked for.
=====================
*/
glyphInfo_t *R_GetCharacterGlyph( unsigned int c, fontInfo_t *font ) {
	int code;
	int page;
	int row;
	int column;
	int pageRows;
#ifdef SINGLEPLAYER
	int language;
#endif

	if ( asianFontLoaded ) {
#ifdef SINGLEPLAYER
		language = cl_language->integer;
#endif
		code = R_GetAsianCode( c );

		if ( code ) {
			page = code / ( g_asianFontPageDimension * g_asianFontPageDimension );
			if ( page > asianNumShaders )
				page = 0;
			code -= page * ( g_asianFontPageDimension * g_asianFontPageDimension );
			column = code % g_asianFontPageDimension;
			row    = code / g_asianFontPageDimension;
			if ( page == asianNumShaders - 1 && asianLastShaderHalfHeight )
				pageRows = g_asianFontPageDimension / 2;
			else
				pageRows = g_asianFontPageDimension;

#ifdef SINGLEPLAYER
			switch ( language )
#else
			switch ( cl_language->integer )
#endif
			{
				case 8:                                    /* Korean: normalized cell coords */
				default:
					asianGlyph.s  = (float)column         / (float)g_asianFontPageDimension;
					asianGlyph.t  = (float)row            / (float)pageRows;
					asianGlyph.s2 = (float)( column + 1 ) / (float)g_asianFontPageDimension;
					asianGlyph.t2 = (float)( row + 1 )    / (float)pageRows;
					break;
				case 9:                                    /* Taiwanese: inset one texel at the top left */
					asianGlyph.s  = (float)( ( 1024 / g_asianFontPageDimension ) * column + 1 ) / 1024.0f;
					asianGlyph.t  = (float)( ( 1024 / pageRows ) * row + 1 )                     / 1024.0f;
					asianGlyph.s2 = (float)( ( 1024 / g_asianFontPageDimension ) * ( column + 1 ) ) / 1024.0f;
					asianGlyph.t2 = (float)( ( 1024 / pageRows ) * ( row + 1 ) )                     / 1024.0f;
					break;
#ifdef SINGLEPLAYER
				case 10:                                   /* Japanese: full-texel inset */
#else
				case 10:                                   /* Japanese, Chinese: inset one texel at the bottom right */
				case 11:
#endif
					asianGlyph.s  = (float)( ( 1024 / g_asianFontPageDimension ) * column )           / 1024.0f;
					asianGlyph.t  = (float)( ( 1024 / pageRows ) * row )                               / 1024.0f;
					asianGlyph.s2 = (float)( ( 1024 / g_asianFontPageDimension ) * ( column + 1 ) - 1 ) / 1024.0f;
					asianGlyph.t2 = (float)( ( 1024 / pageRows ) * ( row + 1 ) - 1 )                     / 1024.0f;
					break;
			}

			asianGlyph.glyph = asianShaders[page];
			return &asianGlyph;
		}
	}

	return &font->glyphs[c & 0xFF];
}

/*
========================
R_GetGlyphHorizAdvance

Horizontal advance for a codepoint: the CJK atlas xSkip for a mapped CJK
code, else the glyph's own xSkip (falling back to '.' when it is zero).
========================
*/
double R_GetGlyphHorizAdvance( unsigned int c, fontInfo_t *font ) {
#ifdef SINGLEPLAYER
	unsigned int code;

	if ( asianFontLoaded ) {
		switch ( cl_language->integer ) {
			case 8:  code = Korean_CollapseKSC5601HangulCode( c ); break;
			case 9:  code = Taiwanese_CollapseBig5Code( c );        break;
			case 10: code = Japanese_CollapseShiftJISCode( c );     break;
			default: goto notAsian;
		}
		if ( code )
			return asianGlyph.xSkip;
	}
notAsian:
#else
	if ( R_GetAsianCode( c ) )
		return asianGlyph.xSkip;
#endif
	if ( font->glyphs[c & 0xFF].xSkip != 0.0f )
		return font->glyphs[c & 0xFF].xSkip;
	return font->glyphs['.'].xSkip;
}

/*
=================
R_GetAsianScale

Per-glyph scale for the CJK atlas relative to the font's 48-point base.
Single player keeps an adjusted glyph from rendering below 16 screen pixels.
=================
*/
double R_GetAsianScale( fontInfo_t *font, float scale ) {
	float asianScale;
	float adjustedHeight;

	asianScale = (float)48.0f / font->glyphScale / asianGlyph.height;
	if ( scale > 0.25f )
		asianScale = ( ( (float)scale - 0.25f ) * 0.4f + 0.25f ) / scale * asianScale;

	adjustedHeight = (float)asianGlyph.imageHeight * asianScale * scale * font->glyphScale;
	ri.SCR_AdjustFrom640( 0, 0, 0, &adjustedHeight );

#ifdef SINGLEPLAYER
	if ( adjustedHeight < 16.0f )
		return (float)( (float)16.0f / adjustedHeight ) * asianScale;
#endif
	return asianScale;
}

double R_GetAsianGlyphHeight( void ) {
	return (double)asianGlyph.height;
}

/*
=================
readInt

Little-endian 32-bit read from the font-data cursor; advances it by 4.
=================
*/
int readInt( void ) {
	int i = fdFile[fdOffset] + ( fdFile[fdOffset + 1] << 8 )
	      + ( fdFile[fdOffset + 2] << 16 ) + ( fdFile[fdOffset + 3] << 24 );
	fdOffset += 4;
	return i;
}

typedef union {
	byte  fred[4];
	float ffred;
} poor;

float readFloat( void ) {
	poor me;

	me.fred[0] = fdFile[fdOffset + 0];
	me.fred[1] = fdFile[fdOffset + 1];
	me.fred[2] = fdFile[fdOffset + 2];
	me.fred[3] = fdFile[fdOffset + 3];
	fdOffset += 4;
	return me.ffred;
}

#ifndef SINGLEPLAYER
/*
=================
RE_GetFontLanguageDAT

The language's copy of a font file, "<dir><language>/<file>", when one
exists; otherwise the file itself.
=================
*/
const char *RE_GetFontLanguageDAT( const char *fileName ) {
	int         language;
	char        path[MAX_OSPATH];
	const char *languageFileName;

	language = cl_language->integer;
	if ( language ) {
		Com_StripFilename( (char *)fileName, path );
		languageFileName = va( "%s%s/%s", path, SEH_GetLanguageName( language ), Com_SkipPath( (char *)fileName ) );
		if ( ri.FS_ReadFile( languageFileName, NULL ) >= 0 )
			return languageFileName;
	}
	return fileName;
}

/*
=================
RE_GetFontLanguageTGA

The language's copy of a glyph image, "<dir><language>/<name>.tga" or
".dds", when one exists; otherwise the image name itself.
=================
*/
const char *RE_GetFontLanguageTGA( const char *imageName ) {
	int         language;
	char        path[MAX_OSPATH];
	char        baseName[MAX_OSPATH];
	const char *languageImageName;

	language = cl_language->integer;
	if ( language ) {
		Com_StripFilename( (char *)imageName, path );
		Com_StripExtension( Com_SkipPath( (char *)imageName ), baseName );

		languageImageName = va( "%s%s/%s%s", path, SEH_GetLanguageName( language ), baseName, ".tga" );
		if ( ri.FS_ReadFile( languageImageName, NULL ) >= 0 )
			return languageImageName;

		languageImageName = va( "%s%s/%s%s", path, SEH_GetLanguageName( language ), baseName, ".dds" );
		if ( ri.FS_ReadFile( languageImageName, NULL ) >= 0 )
			return languageImageName;
	}
	return imageName;
}
#endif

/*
=================
RE_RegisterFont

Register a point-sized bitmap font, from the cache if its .dat has been read
before.
=================
*/
void RE_RegisterFont( const char *fontName, int pointSize, fontInfo_t *font, int imageTrack ) {
	int   i;
	void *faceData;
	char  name[1024];

	(void)fontName;

	if ( pointSize <= 0 )
		pointSize = 12;

	R_SyncRenderThread();
	R_LoadAsianFont( imageTrack );

	if ( registeredFontCount >= 8 ) {
		ri.Printf( PRINT_ALL, "RE_RegisterFont: Too many fonts registered already.\n" );
		return;
	}

	Com_sprintf( name, sizeof( name ), "fonts/fontImage_%i.dat", pointSize );
	for ( i = 0; i < registeredFontCount; i++ ) {
		if ( !Q_stricmp( name, registeredFont[i].name ) ) {
			memcpy( font, &registeredFont[i], sizeof( fontInfo_t ) );
			return;
		}
	}

#ifdef SINGLEPLAYER
	if ( ri.FS_ReadFile( name, 0 ) == (int)sizeof( fontInfo_t ) )

#else
	if ( ri.FS_ReadFile( RE_GetFontLanguageDAT( name ), 0 ) == (int)sizeof( fontInfo_t ) )

#endif
	{
#ifdef SINGLEPLAYER
		ri.FS_ReadFile( name, &faceData );
#else
		ri.FS_ReadFile( RE_GetFontLanguageDAT( name ), &faceData );
#endif
		fdOffset = 0;
		fdFile = (byte *)faceData;
		for ( i = 0; i < 256; i++ ) {
			font->glyphs[i].height      = readInt();
			font->glyphs[i].top         = readInt();
			font->glyphs[i].vertBearing = readFloat();
			font->glyphs[i].horzBearing = readFloat();
			font->glyphs[i].xSkip       = readFloat();
			font->glyphs[i].imageWidth  = readInt();
			font->glyphs[i].imageHeight = readInt();
			font->glyphs[i].s           = readFloat();
			font->glyphs[i].t           = readFloat();
			font->glyphs[i].s2          = readFloat();
			font->glyphs[i].t2          = readFloat();
			font->glyphs[i].glyph       = readInt();
			memcpy( font->glyphs[i].shaderName, &fdFile[fdOffset], sizeof( font->glyphs[i].shaderName ) );
			fdOffset += sizeof( font->glyphs[i].shaderName );
		}
		font->glyphScale = readFloat();
		font->fontHeight = readFloat();
		memcpy( font->name, &fdFile[fdOffset], sizeof( font->name ) );
		Q_strncpyz( font->name, name, sizeof( font->name ) );

		/* resolve a shader handle for glyphs 0..254 */
		for ( i = 0; i < 255; i++ )
#ifdef SINGLEPLAYER
			font->glyphs[i].glyph = RE_RegisterShaderNoMip( font->glyphs[i].shaderName, imageTrack );
#else
			font->glyphs[i].glyph = RE_RegisterShaderNoMip( RE_GetFontLanguageTGA( font->glyphs[i].shaderName ), imageTrack );
#endif

		memcpy( &registeredFont[registeredFontCount++], font, sizeof( fontInfo_t ) );
		ri.FS_FreeFile( faceData );
		return;
	}

	ri.Printf( PRINT_ALL, "RE_RegisterFont: Unable to load font data %s\n", name );
}

/*
=================
R_InitFreeType
=================
*/
void R_InitFreeType( void ) {
	registeredFontCount = 0;
	asianFontLoaded = 0;
}

/*
=================
R_DoneFreeType
=================
*/
void R_DoneFreeType( void ) {
	registeredFontCount = 0;
	asianFontLoaded = 0;
}

fontInfo_t *R_GetFontInfo( int fontHandle, float scale ) {
	return ri.GetFontInfo( fontHandle, scale );
}

/*
=================
RE_Text_Width

Width of the widest line in text, up to maxChars glyphs.  Color escapes are
skipped.  With a nonzero fixedWidth every glyph counts as one unit.
=================
*/
int RE_Text_Width( const char *text, int fontHandle, float scale, float fixedWidth, int maxChars ) {
	fontInfo_t   *font;
	const char   *s = text;
	unsigned int  code;
	float         advance;
	int           count;
	float         maxWidth;
	float         asianScale;
	float         scaleWidth;
	float         lineWidth;

	font = ri.GetFontInfo( fontHandle, scale );
	if ( fixedWidth != 0.0f )
		scaleWidth = fixedWidth;
	else
		scaleWidth = scale * font->glyphScale;

	asianScale = 1.0f;
	if ( g_currentAsian )
		asianScale = R_GetAsianScale( font, scale );

	lineWidth = 0.0f;
	maxWidth = 0.0f;
	if ( s ) {
		if ( maxChars <= 0 )
			maxChars = 0x7FFFFFFF;
		count = 0;
		while ( *s ) {
			if ( count >= maxChars )
				break;
			code = SEH_ReadCharFromString( (unsigned char **)&s, 0 );
			if ( code == 10 ) {                          /* '\n' */
				lineWidth = 0.0f;
			}
#ifdef SINGLEPLAYER
			else if ( code == 94 && s && *s != 94 && *s >= 48 && *s <= 55 ) {                                            /* '^' color escape ^0..^7 */
				s++;
			}
#else
			else if ( code == 94 && s && *s != 94 && *s >= 48 && *s <= 57 ) {                                            /* '^' color escape ^0..^9 */
				s++;
			}
#endif
			else {
				if ( fixedWidth != 0.0f ) {
					lineWidth = lineWidth + 1.0f;
				} else {
					advance = R_GetGlyphHorizAdvance( code, font );
					if ( code > 0xFF )
						advance = advance * asianScale;
					lineWidth = advance + lineWidth;
				}
				if ( lineWidth > maxWidth )
					maxWidth = lineWidth;
				count++;
			}
		}
	}
	return (int)( maxWidth * scaleWidth );
}

int RE_Text_Height( int fontHandle, float scale ) {
	fontInfo_t *font = ri.GetFontInfo( fontHandle, scale );
	return (int)( scale * font->fontHeight );
}

void RE_Text_Paint( float x, float y, int font, float scale, const float *color, const char *text, float charWidth, int limit, int style ) {
	RE_Text_PaintWithCursor( x, y, font, scale, color, text, -1, 0, charWidth, limit, style );
}

/*
=========================
R_Text_GetConsoleString

Unpack a run of console text (attribute and char words) into s_consoleTextBuffer,
with ^ escapes where the color changes.  Returns 1 if it stopped at an icon
control word.
=========================
*/
int R_Text_GetConsoleString( char **out, float *color, int srcWords, int *count, int *next ) {
	int            dst;
	int            spacePos;
	int            i;
	int            code;
	int            curColor;
	int            result;
	unsigned short word;
	char           ch;

	*out = s_consoleTextBuffer;
	if ( *count > 1023 )
		*count = 1023;
	s_consoleTextBuffer[0] = 0;
	dst = 0;
	spacePos = -1;
#ifdef SINGLEPLAYER
	curColor = 7;
#else
	curColor = ColorIndex( COLOR_WHITE );
#endif
	result = 0;

	for ( i = 0; i < *count; i++ ) {
		word = ( (const unsigned short *)srcWords )[i];
		code = word >> 8;
		if ( code != curColor ) {
			if ( code == 13 || code == 16 || code == 17 || code == 18 ) {
				*next = srcWords + 2 * i;
				spacePos = -1;
				result = 1;
				break;
			}
			if ( code == 10 ) {
				if ( color )
					color[0] = ( word & 0xFF ) / 255.0f;
				continue;
			}
			if ( code == 11 ) {
				if ( color )
					color[1] = ( word & 0xFF ) / 255.0f;
				continue;
			}
			if ( code == 12 ) {
				if ( color )
					color[2] = ( word & 0xFF ) / 255.0f;
				continue;
			}
			s_consoleTextBuffer[dst] = 94;               /* '^' */
			curColor = code;
			dst++;
			s_consoleTextBuffer[dst++] = code + 48;
		}

		ch = (char)( (const unsigned short *)srcWords )[i];
		s_consoleTextBuffer[dst] = ch;
		if ( ch == 32 ) {                              /* ' ' -- cut off at the end */
			if ( spacePos == -1 )
				spacePos = dst;
		} else {
			spacePos = -1;
		}
		++dst;
	}

	s_consoleTextBuffer[dst] = 0;
	if ( spacePos >= 0 )
		s_consoleTextBuffer[spacePos] = 0;
	if ( i == *count )
		*next = 0;
	else
		*next = srcWords + 2 * i;
	*count -= i;
	return result;
}

/*
=======================
R_Text_GetConsoleIcon

Read an icon out of the console text, with the color and size words in front of
it.  The size defaults to scale*48; *count is left as the number of words after
the icon.
=======================
*/
void R_Text_GetConsoleIcon( int *cursor, int srcWords, int *count, float scale,
                                    float *widthOut, float *heightOut, int *shaderOut, float *colorOut ) {
	const unsigned short *src = (const unsigned short *)srcWords;
	float defaultSize;
	int    i;
	short word;
	int    code;
	int    value;
	char  *namePtr;
	char   iconName[MAX_QPATH];

	defaultSize = scale * 48.0f;
	*widthOut = defaultSize;
	*heightOut = defaultSize;
	*shaderOut = 0;
	memset( iconName, 0, sizeof( iconName ) );

	for ( i = 0; i < *count; i++ ) {
		word  = src[i];
		code  = ( word >> 8 ) & 0xFF;
		value = word & 0xFF;
		switch ( code ) {
			case 13:                                     /* color */
				if ( colorOut )
					colorOut[0] = value / 255.0f;
				*cursor += 2;
				break;
			case 14:
				if ( colorOut )
					colorOut[1] = value / 255.0f;
				*cursor += 2;
				break;
			case 15:
				if ( colorOut )
					colorOut[2] = value / 255.0f;
				*cursor += 2;
				break;
			case 16:                                     /* scale icon width */
				*widthOut = (float)( value * 0.03125f ) * *widthOut;
				*cursor += 2;
				break;
			case 17:                                     /* scale icon height */
				*heightOut = (float)( value * 0.03125f ) * *heightOut;
				*cursor += 2;
				break;
			case 18:                                     /* icon shader name run */
				if ( code == 18 ) {
					namePtr = iconName;
					do {
						if ( !value )
							break;
						if ( i >= *count - 1 )
							break;
						*namePtr++ = (char)value;
						*cursor += 2;
						i++;
						word  = src[i];
						value = word & 0xFF;
					} while ( ( word & 0xFF00 ) == 0x1200 );
				}
				*shaderOut = RE_RegisterShaderNoMip( iconName, 5 );
				*count -= i;
				return;
		}
	}
}

/*
=================
R_DrawStrlen

Visible length of str, skipping color escapes (an escape also swallows
the following character).
=================
*/
int R_DrawStrlen( const char *str ) {
	const char *s = str;
	int count = 0;

	while ( *s ) {
#ifdef SINGLEPLAYER
		if ( s[0] == '^' && s[1] && s[1] != '^' && s[1] >= '0' && s[1] <= '7' )
#else
		if ( s[0] == '^' && s[1] && s[1] != '^' && s[1] >= '0' && s[1] <= '9' )
#endif
			s += 2;
		else
			count++;
		s++;
	}
	return count;
}

/*
======================
RE_Text_ConsoleWidth

Total width of a console line, summing each drawable run (RE_Text_Width, or
R_DrawStrlen*fixedWidth) plus embedded icon widths.
======================
*/
int RE_Text_ConsoleWidth( const void *text, int font, float scale, float fixedWidth, int count ) {
	int   next;
	int   hasIcon;
	char    *strPtr;
	float iconWidth;
	float iconHeight;
	int   iconShader;
	float total;

	total = 0.0f;
	next = (int)text;
	if ( next ) {
		do {
			hasIcon = R_Text_GetConsoleString( &strPtr, 0, next, &count, &next );
			if ( strPtr && *strPtr ) {
				if ( fixedWidth != 0.0f )
					total += (float)R_DrawStrlen( strPtr ) * fixedWidth;
				else
					total += RE_Text_Width( strPtr, font, scale, fixedWidth, count );
			}
			if ( hasIcon ) {
				R_Text_GetConsoleIcon( &next, next, &count, scale, &iconWidth, &iconHeight, &iconShader, 0 );
				total += iconWidth;
			}
		} while ( next );
	}

	return (int)total;
}

/*
=========================
R_Text_PaintConsoleIcon

Draw one embedded console icon after mapping its 640-relative rect to screen
space.
=========================
*/
void R_Text_PaintConsoleIcon( float x, float y, float w, float h, int shader ) {
	ri.SCR_AdjustFrom640( &x, &y, &w, &h );
	RE_StretchPic( x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, shader );
}

/*
======================
RE_Text_ConsolePaint

Paint a console line: for each run, draw the text, advance by its width, then
draw and advance past any embedded icon (centered on the baseline).
======================
*/
int RE_Text_ConsolePaint( float x, float y, int font, float scale, const float *colorIn, const void *text, float fixedWidth, int count, int style ) {
	float  color[4];
	char     *strPtr;
	int    hasIcon;
	char  *str;
	float  penX;
	float  iconWidth, iconHeight;
	int    iconShader;
	int    cursor;

	color[0] = colorIn[0];
	color[1] = colorIn[1];
	color[2] = colorIn[2];
	color[3] = colorIn[3];
	penX = 0.0f;
	cursor = (int)text;
	if ( cursor ) {
		do {
			hasIcon = R_Text_GetConsoleString( &strPtr, color, cursor, &count, &cursor );
			str = strPtr;

			if ( str && *str ) {
				RE_Text_PaintWithCursor( penX + x, y, font, scale, color, str, -1, 0, fixedWidth, 0, style );
				if ( hasIcon )
					penX += RE_Text_Width( str, font, scale, fixedWidth, count );
			}

			if ( hasIcon ) {
				R_Text_GetConsoleIcon( &cursor, cursor, &count, scale, &iconWidth, &iconHeight, &iconShader, color );
				RE_SetColor( color );
				R_Text_PaintConsoleIcon( penX + x, ( y - ( ( ( scale * 38.4f ) + iconHeight ) * 0.5f ) ),
				                         iconWidth, iconHeight, iconShader );
				penX += iconWidth;
			}
		} while ( cursor );
	}
	return cursor;
}

/*
=========================
RE_Text_PaintWithCursor

Queue a text command, up to limit characters.  cursorPos/cursorChar place an
optional cursor.
=========================
*/
void RE_Text_PaintWithCursor( float x, float y, int font, float scale, const float *color,
                                      const char *text, int cursorPos, char cursorChar, float fixedAdvance, int limit, int style ) {
	textPaintCommand_t *cmd;
	int                 len;

	if ( !text )
		return;

	len = strlen( text );
	if ( limit > 0 && len > limit )
		len = limit;

	cmd = R_GetCommandBuffer( ( len + 41 ) & ~3 );
	if ( !cmd )
		return;

	cmd->commandId    = 6;                           /* RC_TEXT_PAINT */
	cmd->x            = x;
	cmd->y            = y;
	cmd->font         = font;
	cmd->scale        = scale;
	cmd->color[0]     = (byte)( (float)*color   * 255.0f );
	cmd->color[1]     = (byte)( (float)color[1] * 255.0f );
	cmd->color[2]     = (byte)( (float)color[2] * 255.0f );
	cmd->color[3]     = (byte)( (float)color[3] * 255.0f );
	cmd->fixedWidth   = fixedAdvance;
	cmd->style        = style;
	cmd->cursorPos    = cursorPos;
	cmd->cursorChar   = cursorChar;
	memcpy( cmd->text, text, len );
	cmd->text[len]    = 0;
}
