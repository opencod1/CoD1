#include "stringed_ingame.h"

/* the client and the renderer reach these names from C */
extern "C" {
#include "../qcommon/qcommon.h"

#include <string.h>

extern cvar_t   *cl_languagesavailable;
extern cvar_t   *cl_languagetranslate;
extern cvar_t   *cl_languagewarnings;
extern cvar_t   *cl_languagewarningsaserrors;

int             g_currentAsian;

#define SE_GETSTRING    SE_GetString

int SEH_StringEd_SetLanguageStrings( int language );

#define NUM_LANGUAGES       14

#define LANGUAGE_FIRST_ASIAN    8
#define LANGUAGE_LAST_ASIAN     12

typedef struct {
	const char *pszName;
	int         bPresent;
} languageInfo_t;

static languageInfo_t seh_languages[NUM_LANGUAGES] = {
	{ "english" },   { "french" },     { "german" },   { "italian" },
	{ "spanish" },   { "british" },    { "russian" },  { "polish" },
	{ "korean" },    { "taiwanese" },  { "japanese" }, { "chinese" },
	{ "thai" },      { "leet" }
};

#define SEH_MARK_LOC_ON     0x14
#define SEH_MARK_LOC_OFF    0x15
#define SEH_MARK_NO_INSERT  0x16

#define LOCMSG_NOERR        1

#define ERR_LOCALIZATION    7

#define MAX_LOCALIZED_LEN   1024

static int  iCurrString;
static char szStrings[2][MAX_LOCALIZED_LEN];

static char szSafeTranslate[MAX_LOCALIZED_LEN];

int SEH_UpdateCurrentLanguage( void ) {
	int language;

	Cvar_Get( "cl_language", "0", CVAR_ARCHIVE | CVAR_LATCH );

	language = cl_language->integer;
	g_currentAsian = ( language >= LANGUAGE_FIRST_ASIAN && language <= LANGUAGE_LAST_ASIAN );

	return language;
}

int SEH_GetCurrentLanguage( void ) {
	return cl_language->integer;
}

const char *SEH_GetLanguageName( int language ) {
	if ( language >= 0 && language < NUM_LANGUAGES ) {
		return seh_languages[language].pszName;
	}
	return seh_languages[0].pszName;
}

qboolean SEH_GetLanguageIndexForName( const char *name, int *languageOut ) {
	int         i;

	for ( i = 0 ; i < NUM_LANGUAGES ; i++ ) {
		if ( !Q_stricmp( name, seh_languages[i].pszName ) ) {
			*languageOut = i;
			return qtrue;
		}
	}

	*languageOut = 0;
	return qfalse;
}

int SEH_InitLanguage( void ) {
	cl_language                 = Cvar_Get( "cl_language", "0", CVAR_ARCHIVE | CVAR_LATCH );
	cl_languagesavailable       = Cvar_Get( "cl_languagesavailable", "0", 0 );
	cl_languagetranslate        = Cvar_Get( "cl_languagetranslate", "1", CVAR_LATCH );
	cl_languagewarnings         = Cvar_Get( "cl_languagewarnings", "0", 0 );
	cl_languagewarningsaserrors = Cvar_Get( "cl_languagewarningsaserrors", "0", 0 );

	return SEH_UpdateCurrentLanguage();
}


void SEH_UpdateLanguageInfo( void ) {
	int i;
	int numLanguages;

	SEH_UpdateCurrentLanguage();

	numLanguages = 0;
	for ( i = 0 ; i < NUM_LANGUAGES ; i++ ) {
		if ( FS_LanguageHasAssets( i ) ) {
			seh_languages[i].bPresent = 1;
			numLanguages++;
		} else {
			seh_languages[i].bPresent = 0;
		}
	}

	if ( numLanguages < 1 ) {
		Com_Printf( "^1ERROR: No languages available because no localized assets were found\n" );
	}

	Cvar_Set( "cl_languagesavailable", va( "%i", numLanguages ) );

	if ( !SEH_StringEd_SetLanguageStrings( cl_language->integer ) ) {
		for ( i = 0 ; i < NUM_LANGUAGES ; i++ ) {
			if ( seh_languages[i].bPresent ) {
				Cvar_Set( "cl_language", va( "%i", i ) );
				SEH_UpdateCurrentLanguage();
				if ( SEH_StringEd_SetLanguageStrings( i ) ) {
					break;
				}
			}
		}

		if ( i == NUM_LANGUAGES ) {
			Cvar_Set( "cl_language", "0" );
			SEH_UpdateCurrentLanguage();
		}
	}
}

int SEH_VerifyLanguageSelection( int language ) {
	int i;

	if ( seh_languages[language].bPresent ) {
		return language;
	}

	for ( i = 0 ; i < NUM_LANGUAGES ; i++ ) {
		if ( seh_languages[( i + language ) % NUM_LANGUAGES].bPresent ) {
			return ( i + language ) % NUM_LANGUAGES;
		}
	}

	return 0;
}

void SEH_Init_StringEd( void ) {
	SE_Init();
}

void SEH_Shutdown_StringEd( void ) {
	SE_ShutDown();
}

void SEH_Restart_StringEd( void ) {
	TheStringPackage.Clear( 1 );
}

int SEH_StringEd_SetLanguageStrings( int language ) {
	char        *err;

	SE_NewLanguage();

	if ( !SE_GetNumLanguages() ) {
		if ( !fs_ignoreLozalized->integer && cl_languagewarnings->integer ) {
			if ( cl_languagewarningsaserrors->integer ) {
				Com_Error( ERR_LOCALIZATION,
						   "No language string information available for %s", SEH_GetLanguageName( language ) );
			} else {
				Com_Printf( "^3WARNING: No language string information available for %s\n", SEH_GetLanguageName( language ) );
			}
		}
		return qfalse;
	}

	err = SE_LoadLanguage( SEH_GetLanguageName( language ), 1 );
	if ( err ) {
		if ( !fs_ignoreLozalized->integer && cl_languagewarnings->integer ) {
			if ( cl_languagewarningsaserrors->integer ) {
				Com_Error( ERR_LOCALIZATION,
						   "Could not load localization strings for %s: %s", SEH_GetLanguageName( language ), err );
			} else {
				Com_Printf( "^3WARNING: Could not load localization strings for %s: %s\n", SEH_GetLanguageName( language ), err );
			}
		}
		return qfalse;
	}
	return qtrue;
}

char *SEH_StringEd_GetString( const char *key ) {
	if ( cl_languagetranslate && cl_languagetranslate->integer && key[0] && key[1] ) {
		return SE_GETSTRING( key, 0 );
	}
	return (char *)key;
}

char *SEH_SafeTranslateString( const char *key ) {
	char *translated;

	translated = SEH_StringEd_GetString( key );

	if ( translated ) {
		return translated;
	}

	if ( cl_languagewarnings->integer ) {
		if ( cl_languagewarningsaserrors->integer ) {
			Com_Error( ERR_LOCALIZATION, "Could not translate exe string \"%s\"", key );
		} else {
			Com_Printf( "^3WARNING: Could not translate exe string \"%s\"\n", key );
		}
		strcpy( szSafeTranslate, "^1UNLOCALIZED(^7" );
		strcat( szSafeTranslate, key );
		strcat( szSafeTranslate, "^1)^7" );
	} else {
		strcpy( szSafeTranslate, key );
	}

	return szSafeTranslate;
}

static qboolean SEH_GetLocalizedTokenReference( char *out, const char *token,
												const char *type, int flag ) {
	char *translated;

	if ( cl_languagetranslate && cl_languagetranslate->integer && token[0] && token[1] ) {
		translated = SE_GETSTRING( token, 0 );
	} else {
		translated = (char *)token;
	}

	if ( !translated ) {
		if ( cl_languagewarnings && cl_languagewarnings->integer ) {
			if ( cl_languagewarningsaserrors && cl_languagewarningsaserrors->integer
				 && flag != LOCMSG_NOERR ) {
				Com_Error( ERR_LOCALIZATION,
						   "Could not translate part of %s: \"%s\"", type, token );
			} else {
				Com_Printf( "^3WARNING: Could not translate part of %s: \"%s\"\n", type, token );
			}
			translated = va( "^1UNLOCALIZED(^7%s^1)^7", token );
		} else {
			translated = va( "%s", token );
		}

		if ( flag == LOCMSG_NOERR ) {
			return qfalse;
		}
	}

	strcpy( out, translated );
	return qtrue;
}

char *SEH_LocalizeTextMessage( const char *text, const char *type, int flag ) {
	char        szTokenBuf[MAX_LOCALIZED_LEN];
	char        szInsertBuf[MAX_LOCALIZED_LEN];
	char        *out;
	const char  *in;
	const char  *tokStart;
	int         outLen;
	int         tokLen;
	int         insertLevel;
	int         tokenHasInsert;
	int         locOn;
	int         insertEnabled;
	int         locSkipped;
	int         at;
	int         i;

	iCurrString = ( iCurrString + 1 ) % 2;
	memset( szStrings[iCurrString], 0, sizeof( szStrings[0] ) );
	out = szStrings[iCurrString];

	/* read when out holds no "%s" */
#if _MSC_VER > 1300
	szInsertBuf[0] = '\0';
#endif

	outLen         = 0;
	locOn          = 1;
	insertEnabled  = 1;
	insertLevel    = 0;
	tokenHasInsert = 0;
	locSkipped     = 0;
	tokStart       = text;
	in             = text;

	while ( *tokStart ) {
		if ( *in && *in != SEH_MARK_LOC_ON && *in != SEH_MARK_LOC_OFF
			 && *in != SEH_MARK_NO_INSERT ) {
			in++;
		} else {
			if ( in > tokStart ) {
				tokLen = in - tokStart;
				Q_strncpyz( szTokenBuf, tokStart, tokLen + 1 );

				if ( locOn ) {
					if ( !SEH_GetLocalizedTokenReference( szTokenBuf, szTokenBuf, type, flag ) ) {
						return NULL;
					}
					tokLen = strlen( szTokenBuf );
				}

				if ( tokLen + outLen >= sizeof( szTokenBuf ) ) {
					if ( cl_languagewarnings && cl_languagewarnings->integer
						 && cl_languagewarningsaserrors && cl_languagewarningsaserrors->integer
						 && flag != LOCMSG_NOERR ) {
						Com_Error( ERR_DROP, "%s too long when translated: \"%s\"", type, text );
					}
					Com_Printf( "%s too long when translated: \"%s\"\n", type, text );
				}

				for ( i = 0 ; i < tokLen - 1 ; i++ ) {
					if ( szTokenBuf[i] == '%' && szTokenBuf[i + 1] == 's' ) {
						if ( insertEnabled && !tokenHasInsert ) {
							insertLevel++;
							tokenHasInsert = 1;
						} else {
							szTokenBuf[i] = SEH_MARK_NO_INSERT;
							locSkipped = 1;
						}
					}
				}

				if ( insertLevel - tokenHasInsert ) {
					for ( at = 0 ; at < outLen - 1 ; at++ ) {
						if ( out[at] == '%' && out[at + 1] == 's' ) {
							strcpy( szInsertBuf, &out[at + 2] );
							out[at] = '\0';
							break;
						}
					}
					strcpy( &out[at], szTokenBuf );
					strcpy( &out[at + tokLen], szInsertBuf );
					outLen -= 2;
					insertLevel--;
				} else {
					strcpy( &out[outLen], szTokenBuf );
				}

				tokenHasInsert = 0;
				outLen += tokLen;
			}

			insertEnabled = 1;
			if ( *in == SEH_MARK_LOC_ON ) {
				locOn = 1;
				in++;
			} else if ( *in == SEH_MARK_LOC_OFF ) {
				locOn = 0;
				in++;
			}
			if ( *in == SEH_MARK_NO_INSERT ) {
				insertEnabled = 0;
				in++;
			}

			tokStart = in;
		}
	}

	if ( locSkipped ) {
		for ( i = 0 ; i < outLen ; i++ ) {
			if ( out[i] == SEH_MARK_NO_INSERT ) {
				out[i] = '%';
			}
		}
	}

	return out;
}

#ifdef SINGLEPLAYER
int Korean_ValidKSC5601HangulCode( unsigned char hi, unsigned char lo )
#else
bool Korean_ValidKSC5601HangulCode( unsigned char hi, unsigned char lo )
#endif
{
	return hi >= 0xB0u && hi <= 0xC8u && lo > 0xA0u && lo < 0xFFu;
}

#ifdef SINGLEPLAYER
int Korean_ValidKSC5601HangulCodeWord( unsigned int uiCode )
#else
bool Korean_ValidKSC5601HangulCodeWord( unsigned int uiCode )
#endif
{
	return Korean_ValidKSC5601HangulCode( (unsigned char)(uiCode >> 8), (unsigned char)(uiCode & 0xFF) );
}

unsigned int Korean_CollapseKSC5601HangulCode( int uiCode ) {
	if ( Korean_ValidKSC5601HangulCodeWord( uiCode ) ) {
		uiCode -= 0xB0A0;                              /* sneakily removes the hi-byte too */
		return (((unsigned int)uiCode >> 8) * 96) + (uiCode & 0xFF);
	}
	return 0;
}

unsigned char Taiwanese_ValidBig5Code( unsigned int uiCode ) {
	const unsigned char hi = (unsigned char)(uiCode >> 8);
	const unsigned char lo = (unsigned char)(uiCode & 0xFF);

	return (unsigned char)(((hi >= 0xA1 && hi <= 0xC6) || (hi >= 0xC9 && hi <= 0xF9))
	                   && ((lo >= 0x40 && lo <= 0x7E) || (lo >= 0xA1 && lo <= 0xFE)));
}

unsigned char Taiwanese_IsTrailingPunctuation( unsigned int code ) {
	return (unsigned char)(code >= 0xA140 && code < 0xA154);
}

int Taiwanese_CollapseBig5Code( int uiCode ) {
	if ( Taiwanese_ValidBig5Code( uiCode ) ) {
		uiCode -= 0xA140;                              /* sneakily removes the hi-byte too */
		if ( (unsigned int)(uiCode & 0xFF) >= 0x60u )
			uiCode -= 0x20;                              /* skip the gap between the two lo-byte ranges */
		return (((unsigned int)uiCode >> 8) * 160) + (uiCode & 0xFF);
	}
	return 0;
}

unsigned char Japanese_ValidShiftJISCode( unsigned char hi, unsigned char lo ) {
	return (unsigned char)(((hi >= 0x81 && hi <= 0x9F) || (hi >= 0xE0 && hi <= 0xEF))
	                   && ((lo >= 0x40 && lo <= 0x7E) || (lo >= 0x80 && lo <= 0xFC)));
}

unsigned char Japanese_ValidShiftJISCodeWord( unsigned int uiCode ) {
	return Japanese_ValidShiftJISCode( (unsigned char)(uiCode >> 8), (unsigned char)(uiCode & 0xFF) );
}

unsigned char Japanese_IsTrailingPunctuation( unsigned int uiCode ) {
	return (unsigned char)(uiCode >= 0x8140 && uiCode < 0x8152);
}

unsigned int Japanese_CollapseShiftJISCode( int uiCode ) {
	if ( Japanese_ValidShiftJISCodeWord( uiCode ) ) {
		uiCode -= 0x8140;                              /* sneakily removes the hi-byte offset too */
		if ( (unsigned int)(uiCode & 0xFF) >= 0x40u )
			uiCode--;                                    /* the gap at lo 0x7F */
		if ( (unsigned int)(uiCode & 0xFF00) >= 0x5F00u )
			uiCode -= 0x4000;                            /* the gap at hi 0xA0..0xDF */
		return (((unsigned int)uiCode >> 8) * 188) + (uiCode & 0xFF);
	}
	return 0;
}

#ifndef SINGLEPLAYER
bool Chinese_ValidGBCode( unsigned char hi, unsigned char lo ) {
	return hi >= 0xA1u && hi <= 0xF7u && lo > 0xA0u && lo < 0xFFu;
}

bool Chinese_ValidGBCodeWord( unsigned int uiCode ) {
	return Chinese_ValidGBCode( (unsigned char)(uiCode >> 8), (unsigned char)(uiCode & 0xFF) );
}

unsigned char Chinese_IsTrailingPunctuation( unsigned int uiCode ) {
	return (unsigned char)(uiCode > 0xA1A0 && uiCode < 0xA1AE);
}

unsigned int Chinese_CollapseGBCode( int uiCode ) {
	if ( Chinese_ValidGBCodeWord( uiCode ) ) {
		uiCode -= 0xA1A0;                              /* sneakily removes the hi-byte too */
		return (((unsigned int)uiCode >> 8) * 95) + (uiCode & 0xFF);
	}
	return 0;
}

#endif
int SEH_ReadCharFromString( unsigned char **pCursor, int *pIsPunct ) {
	unsigned char *s;
	int              c;

	s = *pCursor;

	if ( g_currentAsian ) {
		switch ( cl_language->integer ) {
			case 8:                                  /* Korean (KSC5601) */
				if ( Korean_ValidKSC5601HangulCode( s[0], s[1] ) ) {
					c = (s[0] * 256) + s[1];
					*pCursor = s + 2;
					if ( pIsPunct )
						*pIsPunct = 0;
					return c;
				}
				break;
			case 9:                                  /* Taiwanese (Big5) */
				if ( Taiwanese_ValidBig5Code( (s[0] * 256) + s[1] ) ) {
					c = (s[0] * 256) + s[1];
					*pCursor = s + 2;
					if ( pIsPunct )
						*pIsPunct = Taiwanese_IsTrailingPunctuation( c );
					return c;
				}
				break;
			case 10:                                 /* Japanese (Shift-JIS) */
				if ( Japanese_ValidShiftJISCode( s[0], s[1] ) ) {
					c = (s[0] * 256) + s[1];
					*pCursor = s + 2;
					if ( pIsPunct )
						*pIsPunct = Japanese_IsTrailingPunctuation( c );
					return c;
				}
				break;
#ifndef SINGLEPLAYER
			case 11:                                 /* Chinese (GB2312) */
				if ( Chinese_ValidGBCodeWord( (s[0] * 256) + s[1] ) ) {
					c = (s[0] * 256) + s[1];
					*pCursor = s + 2;
					if ( pIsPunct )
						*pIsPunct = Chinese_IsTrailingPunctuation( c ) != 0;
					return c;
				}
				break;
#endif
		}
	}

	/* Single byte: non-Asian text, or a multibyte sequence that did not decode. */
	c = s[0];
	*pCursor = s + 1;
	if ( pIsPunct )
		*pIsPunct = c == 33 || c == 63 || c == 44 || c == 46 || c == 59 || c == 58;
	return c;
}

int Language_IsAsian() {
	return g_currentAsian;
}

int Language_UsesSpaces() {
	int lang;

	lang = cl_language->integer;
#ifdef SINGLEPLAYER
	return lang < 9 || lang > 10;
#else
	return lang < 9 || lang > 11;
#endif
}

int SEH_PrintStrlen( char *string ) {
	char *p;
	int   len;

	if ( !string )
		return 0;

	len = 0;
	p = string;
	while ( *p ) {
		int code = SEH_ReadCharFromString( (unsigned char **)&p, NULL );
#ifdef SINGLEPLAYER
		if ( code == '^' && p && *p != '^' && *p >= '0' && *p <= '7' )
#else
		if ( code == '^' && p && *p != '^' && *p >= '0' && *p <= '9' )
#endif
			++p;
		else if ( code != '\n' && code != '\r' )
			++len;
	}
	return len;
}
}
