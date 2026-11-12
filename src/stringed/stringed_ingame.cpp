#include "stringed_ingame.h"
#include <new>

extern "C" {
#include "../qcommon/qcommon.h"
}

using namespace std;

CStringEdPackage TheStringPackage;

/* empties the strings map; unless bChangingLanguages is set also the FLAGS names and masks */
void CStringEdPackage::Clear( int bChangingLanguages ) {
	m_StringEntries.clear();

	if ( !bChangingLanguages ) {
		/* if we're changing languages, then I'm going to leave these alone */
		m_vstrFlagNames.clear();
		m_mapFlagMasks.clear();
	}

	m_bEndMarkerFound_ParseOnly = 0;
	m_strCurrentEntryRef_ParseOnly = "";
	m_strCurrentEntryEnglish_ParseOnly = "";
}

static char se_szDirNameBuf[iSE_MAX_FILENAME_LENGTH];
static char se_szNoExtBuf[iSE_MAX_FILENAME_LENGTH];
static char se_szBaseNameBuf[iSE_MAX_FILENAME_LENGTH];

char *CStringEdPackage::Filename_PathOnly( const char *psFilename ) {
	char *p1;
	char *p2;

	strcpy( se_szDirNameBuf, psFilename );

	p1 = strrchr( se_szDirNameBuf, '\\' );
	p2 = strrchr( se_szDirNameBuf, '/' );
	if ( p1 > p2 )
		p2 = p1;
	if ( p2 )
		*p2 = '\0';

	return se_szDirNameBuf;
}

char *CStringEdPackage::Filename_WithoutExt( const char *psFilename ) {
	char *p;
	char *p2;
	char *p3;

	strcpy( se_szNoExtBuf, psFilename );

	p  = strrchr( se_szNoExtBuf, '.' );
	p2 = strrchr( se_szNoExtBuf, '\\' );
	p3 = strrchr( se_szNoExtBuf, '/' );

	/* make sure the suffix found wasn't a directory's (a path'd filename with no extension) */
	if ( p && ( !p2 || p > p2 ) && ( !p3 || p > p3 ) )
		*p = '\0';

	return se_szNoExtBuf;
}

char *CStringEdPackage::Filename_WithoutPath( const char *psFilename ) {
	const char *psCopyPos = psFilename;

	while ( *psFilename ) {
		if ( *psFilename == '/' || *psFilename == '\\' )
			psCopyPos = psFilename + 1;
		psFilename++;
	}

	strcpy( se_szBaseNameBuf, psCopyPos );

	return se_szBaseNameBuf;
}

/* the immediate parent directory (the language) of a .str path */
char *CStringEdPackage::ExtractLanguageFromPath( const char *psFileName ) {
	return Filename_WithoutPath( Filename_PathOnly( psFileName ) );
}

void CStringEdPackage::SetupNewFileParse( const char *psFileName, int bLoadDebug ) {
	char sString[iSE_MAX_FILENAME_LENGTH];

	strcpy( sString, Filename_WithoutPath( Filename_WithoutExt( psFileName ) ) );
	strupr( sString );

	m_strCurrentFileRef_ParseOnly = sString;	/* eg "OBJECTIVES" */
	m_strLoadingLanguage_ParseOnly = ExtractLanguageFromPath( psFileName );
	m_bLoadingEnglish_ParseOnly = stricmp( m_strLoadingLanguage_ParseOnly.c_str(), "english" ) == 0;
	m_bLoadDebug = bLoadDebug;
}

/* true if the keyword is at the line start (case-insensitive prefix); the line is advanced past it and any white space */
int CStringEdPackage::CheckLineForKeyword( const char *psKeyword, const char *&psLine ) {
	if ( !_strnicmp( psKeyword, psLine, strlen( psKeyword ) ) ) {
		psLine += strlen( psKeyword );

		/* skip whitespace to arrive at next item... */
		while ( *psLine == '\t' || *psLine == ' ' )
			psLine++;

		return 1;
	}

	return 0;
}

/* change "\n" to '\n' (i.e. 2-byte char-string to 1-byte ctrl-code)... */
const char *CStringEdPackage::ConvertCRLiterals_Read( const char *psString ) {
	static string str;
	int iLoc;

	str = psString;
	while ( ( iLoc = str.find( "\\n" ) ) != -1 ) {
		str[iLoc] = '\n';
		str.erase( iLoc + 1, 1 );
	}

	return str.c_str();
}

/* kills off any "//" comments, unless they're inside quotes (eg URLs), then strips trailing white space */
void CStringEdPackage::REMKill( char *psBuffer ) {
	char *psScanPos = psBuffer;
	char *p;
	int   iDoubleQuotesSoFar = 0;

	/* scan forwards in case there are more than one (and the first is inside quotes)... */
	while ( ( p = strstr( psScanPos, "//" ) ) != NULL ) {
		/* count the number of double quotes before this point, if odd number, then we're inside quotes... */
		int iDoubleQuoteCount = iDoubleQuotesSoFar;
		int i;

		for ( i = 0; i < p - psScanPos; i++ ) {
			if ( psScanPos[i] == '"' )
				iDoubleQuoteCount++;
		}
		if ( !( iDoubleQuoteCount & 1 ) ) {
			/* not inside quotes, so kill line here... */
			*p = '\0';

			/* and remove any trailing whitespace... */
			if ( psScanPos[0] ) {
				int iWhiteSpaceScanPos = strlen( psScanPos ) - 1;
				while ( iWhiteSpaceScanPos >= 0 && isspace( psScanPos[iWhiteSpaceScanPos] ) ) {
					psScanPos[iWhiteSpaceScanPos] = '\0';
					iWhiteSpaceScanPos--;
				}
			}
			return;
		} else {
			/* inside quotes (blast), oh well, skip past and keep scanning... */
			psScanPos = p + 1;
			iDoubleQuotesSoFar = iDoubleQuoteCount;
		}
	}
}

/* returns true while new lines available to be read... */
int CStringEdPackage::ReadLine( const char *&psParsePos, char *psDest ) {
	if ( psParsePos[0] ) {
		const char *psLineEnd = strchr( psParsePos, '\n' );
		size_t      iCharsToCopy;
		int         i;

		if ( psLineEnd ) {
			iCharsToCopy = psLineEnd - psParsePos;
			strncpy( psDest, psParsePos, iCharsToCopy );
			psDest[iCharsToCopy] = '\0';
			psParsePos += iCharsToCopy;
			while ( *psParsePos && strchr( "\r\n", *psParsePos ) )
				psParsePos++;	/* skip over CR or CR/LF pairs */
		} else {
			/* last line... */
			strcpy( psDest, psParsePos );
			psParsePos += strlen( psParsePos );
		}

		/* clean up the line... */
		if ( psDest[0] ) {
			for ( i = (int)strlen( psDest ) - 1; i >= 0; i-- ) {
				if ( !isspace( psDest[i] ) )
					break;
				psDest[i] = '\0';
			}

			REMKill( psDest );
		}
		return 1;
	}

	return 0;
}

/* skips leading white space and an opening quote, then drops trailing white space and a closing quote */
const char *CStringEdPackage::InsideQuotes( const char *psLine ) {
	static string str;
	str = "";	/* do NOT join to above line */

	/* skip any leading whitespace... */
	while ( *psLine == ' ' || *psLine == '\t' )
		psLine++;

	/* skip any leading quote... */
	if ( *psLine == '"' )
		psLine++;

	/* assign it... */
	str = psLine;

	if ( psLine[0] ) {
		/* lose any trailing whitespace... */
		while ( str.c_str()[ strlen( str.c_str() ) - 1 ] == ' ' ||
				str.c_str()[ strlen( str.c_str() ) - 1 ] == '\t' ) {
			str.erase( strlen( str.c_str() ) - 1, 1 );
		}

		/* lose any trailing quote... */
		if ( str.c_str()[ strlen( str.c_str() ) - 1 ] == '"' )
			str.erase( strlen( str.c_str() ) - 1, 1 );
	}

	/* and return it... */
	return str.c_str();
}

/* the bit of a FLAGS name, 0 when the flag has not been seen yet */
int CStringEdPackage::GetFlagMask( const char *psFlagName ) {
	mapFlagMasks_t::iterator itFlag = m_mapFlagMasks.find( psFlagName );
	if ( itFlag != m_mapFlagMasks.end() ) {
		int &iMask = ( *itFlag ).second;
		return iMask;
	}

	return 0;
}

/* one FLAGS token: a new flag gets the next bit, which is OR'd into the current reference's string */
void CStringEdPackage::AddFlagReference( const char *psLocalReference, const char *psFlagName ) {
	/* add the flag to the list of known ones... */
	int iMask = GetFlagMask( psFlagName );
	if ( iMask == 0 ) {
		m_vstrFlagNames.push_back( psFlagName );
		iMask = 1 << ( m_vstrFlagNames.size() - 1 );
		m_mapFlagMasks[ psFlagName ] = iMask;
	}

	/* ...then add the reference to this flag to the currently-parsed reference... */
	mapStringEntries_t::iterator itEntry = m_StringEntries.find( va( "%s_%s", m_strCurrentFileRef_ParseOnly.c_str(), psLocalReference ) );
	if ( itEntry != m_StringEntries.end() ) {
		SE_Entry_t &Entry = ( *itEntry ).second;
		Entry.m_iFlags |= iMask;
	}
}

/* returns error message else NULL for ok */
const char *CStringEdPackage::ParseLine( const char *psLine ) {
	const char *psErrorMessage = NULL;

	if ( psLine ) {
		if ( CheckLineForKeyword( sSE_KEYWORD_VERSION, psLine ) ) {
			/* VERSION	"1" */
			int iVersionNumber = Q_atoi( InsideQuotes( psLine ) );

			if ( iVersionNumber != iSE_VERSION )
				psErrorMessage = va( "Unexpected version number %d, expecting %d!\n", iVersionNumber, iSE_VERSION );
		} else
		if ( CheckLineForKeyword( sSE_KEYWORD_CONFIG, psLine )
			|| CheckLineForKeyword( sSE_KEYWORD_FILENOTES, psLine )
			|| CheckLineForKeyword( sSE_KEYWORD_NOTES, psLine ) ) {
			/* not used ingame, but need to absorb the token */
		} else
		if ( CheckLineForKeyword( sSE_KEYWORD_REFERENCE, psLine ) ) {
			/* REFERENCE	GUARD_GOOD_TO_SEE_YOU */
			AddEntry( InsideQuotes( psLine ) );
		} else
		if ( CheckLineForKeyword( sSE_KEYWORD_FLAGS, psLine ) ) {
			/* FLAGS	FLAG_CAPTION FLAG_TYPEMATIC */
			const char *psReference = GetCurrentReference_ParseOnly();
			if ( psReference[0] ) {
				char sFlags[1024] = { 0 };	/* 1024 chars should be enough to store 8 flag names */
				char *psToken;

				strncpy( sFlags, psLine, sizeof( sFlags ) - 1 );
				psToken = strtok( sFlags, " \t" );
				while ( psToken != NULL ) {
					/* psToken = flag name (in caps) */
					strupr( psToken );	/* jic */
					AddFlagReference( psReference, psToken );

					/* read next flag for this string... */
					psToken = strtok( NULL, " \t" );
				}
			} else {
				psErrorMessage = "Error parsing file: Unexpected \"" sSE_KEYWORD_FLAGS "\"\n";
			}
		} else
		if ( CheckLineForKeyword( sSE_KEYWORD_ENDMARKER, psLine ) ) {
			/* ENDMARKER */
			m_bEndMarkerFound_ParseOnly = 1;	/* the only major error checking I bother to do (for file truncation) */
		} else
		if ( !_strnicmp( sSE_KEYWORD_LANG, psLine, strlen( sSE_KEYWORD_LANG ) ) ) {
			/* LANG_ENGLISH	"GUARD:  Good to see you, sir." */
			const char *psReference = GetCurrentReference_ParseOnly();
			if ( psReference[0] ) {
				const char *psWordEnd;
				const char *_psSentence;

				psLine += strlen( sSE_KEYWORD_LANG );

				/* what language is this?... */
				for ( psWordEnd = psLine; *psWordEnd && *psWordEnd != ' ' && *psWordEnd != '\t'; psWordEnd++ )
					;
				char   sThisLanguage[1024] = { 0 };
				size_t iCharsToCopy = psWordEnd - psLine;
				if ( iCharsToCopy > sizeof( sThisLanguage ) - 1 )
					iCharsToCopy = sizeof( sThisLanguage ) - 1;
				strncpy( sThisLanguage, psLine, iCharsToCopy );	/* already declared as {0} so no need to zero-cap dest buffer */

				psLine += strlen( sThisLanguage );
				_psSentence = InsideQuotes( psLine );
				_psSentence = ConvertCRLiterals_Read( _psSentence );

				if ( m_bLoadingEnglish_ParseOnly ) {
					SetString( psReference, _psSentence, 0 );
				} else {
					/* if loading a foreign language, see whether this is the english master or not... */
					int bSentenceIsEnglish = stricmp( sThisLanguage, "english" ) == 0;

					if ( !bSentenceIsEnglish ) {
						/* an .STE file override must be the same language as the .STR... */
						if ( stricmp( m_strLoadingLanguage_ParseOnly.c_str(), sThisLanguage ) )
							psErrorMessage = va( "Language \"%s\" found when expecting \"%s\"!\n", sThisLanguage, m_strLoadingLanguage_ParseOnly.c_str() );
					}

					if ( !psErrorMessage )
						SetString( psReference, _psSentence, bSentenceIsEnglish );
				}
			} else {
				psErrorMessage = "Error parsing file: Unexpected \"" sSE_KEYWORD_LANG "\"\n";
			}
		} else {
			psErrorMessage = va( "Unknown keyword at linestart: \"%s\"\n", psLine );
		}
	}

	return psErrorMessage;
}

const char *CStringEdPackage::GetCurrentReference_ParseOnly( void ) {
	return m_strCurrentEntryRef_ParseOnly.c_str();
}

/* REFERENCE: make sure the strings map holds "<FILE>_<REFERENCE>" (an .STE override would wipe the .STR's flags), then remember the reference */
void CStringEdPackage::AddEntry( const char *psLocalReference ) {
	mapStringEntries_t::iterator itEntry = m_StringEntries.find( va( "%s_%s", m_strCurrentFileRef_ParseOnly.c_str(), psLocalReference ) );
	if ( itEntry == m_StringEntries.end() ) {
		SE_Entry_t SE_Entry;
		m_StringEntries[ va( "%s_%s", m_strCurrentFileRef_ParseOnly.c_str(), psLocalReference ) ] = SE_Entry;
	}
	m_strCurrentEntryRef_ParseOnly = psLocalReference;
}

/* the text of one LANG_ line into the current reference's entry; foreign "#same" means the last english text */
void CStringEdPackage::SetString( const char *psLocalReference, const char *psNewString, int bEnglishDebug ) {
	mapStringEntries_t::iterator itEntry = m_StringEntries.find( va( "%s_%s", m_strCurrentFileRef_ParseOnly.c_str(), psLocalReference ) );
	if ( itEntry != m_StringEntries.end() ) {
		SE_Entry_t &Entry = ( *itEntry ).second;

		if ( !bEnglishDebug && !m_bLoadingEnglish_ParseOnly ) {
			/* then this is foreign text (so check for "#same" resolving)... */
			if ( !stricmp( psNewString, sSE_EXPORT_SAME ) ) {
				Entry.m_strString = m_strCurrentEntryEnglish_ParseOnly;	/* foreign "#same" is now english */
				if ( m_bLoadDebug ) {
					Entry.m_strDebug = "[";
					Entry.m_strDebug += sSE_EXPORT_SAME;
					Entry.m_strDebug += "]";
				}
			} else {
				Entry.m_strString = psNewString;	/* foreign is just foreign */
			}
		} else {
			/* we're reading in the english master... */
			Entry.m_strString = psNewString;
			if ( m_bLoadDebug ) {
				Entry.m_strDebug = "[";
				Entry.m_strDebug += psNewString;
				Entry.m_strDebug += "]";
			}
			m_strCurrentEntryEnglish_ParseOnly = psNewString;	/* for possible "#same" resolving in foreign later */
		}
	}
}

char se_szTokenBuf[64];

/* returns error message else NULL for ok */
static const char *SE_Load_Actual( const char *psFileName, int bLoadDebug, int bSpeculativeLoad ) {
	const char *psErrorMessage = NULL;

	unsigned char *psLoadedData = SE_LoadFileData( psFileName );
	if ( psLoadedData ) {
		/* now parse the data... */
		const char *psParsePos = (const char *)psLoadedData;
		char        sLineBuffer[16384];	/* should be enough for one line of text (some of them can be BIG though) */

		TheStringPackage.SetupNewFileParse( psFileName, bLoadDebug );

		while ( !psErrorMessage && TheStringPackage.ReadLine( psParsePos, sLineBuffer ) ) {
			if ( strlen( sLineBuffer ) )
				psErrorMessage = TheStringPackage.ParseLine( sLineBuffer );
		}

		SE_FreeFileDataAfterLoad( psLoadedData );

		if ( !psErrorMessage && !TheStringPackage.EndMarkerFoundDuringParse() )
			psErrorMessage = va( "Truncated file, failed to find \"%s\" at file end!", sSE_KEYWORD_ENDMARKER );
	} else {
		if ( bSpeculativeLoad ) {
			/* then it's ok to not find the file, so do nothing... */
		} else {
			psErrorMessage = va( "Unable to load \"%s\"!", psFileName );
		}
	}

	return psErrorMessage;
}

/* pops the next ';'-separated entry off the list, NULL once it is empty */
static char *SE_GetFoundFile( string &strResult ) {
	char *psSemiColon;

	if ( !strlen( strResult.c_str() ) )
		return NULL;

	strncpy( se_szTokenBuf, strResult.c_str(), sizeof( se_szTokenBuf ) - 1 );
	se_szTokenBuf[ sizeof( se_szTokenBuf ) - 1 ] = '\0';

	psSemiColon = strchr( se_szTokenBuf, ';' );
	if ( psSemiColon ) {
		*psSemiColon = '\0';
		strResult.erase( 0, ( psSemiColon - se_szTokenBuf ) + 1 );
	} else {
		/* no semicolon found, probably last entry? */
		strResult.erase();
	}

	return se_szTokenBuf;
}

/* the .str file, then its optional .ste override */
static const char *SE_Load( const char *psFileName, int bLoadDebug ) {
	const char *psErrorMessage;
	char       *p;
	char        sFileName[iSE_MAX_FILENAME_LENGTH];

	psErrorMessage = SE_Load_Actual( psFileName, bLoadDebug, 0 );

	/* check for any corresponding / overriding .STE files and load them afterwards... */
	if ( !psErrorMessage ) {
		strncpy( sFileName, psFileName, sizeof( sFileName ) - 1 );
		sFileName[ sizeof( sFileName ) - 1 ] = '\0';
		p = strrchr( sFileName, '.' );
		if ( p && strlen( p ) == strlen( sSE_EXPORT_FILE_EXTENSION ) ) {
			strcpy( p, sSE_EXPORT_FILE_EXTENSION );
			return SE_Load_Actual( sFileName, bLoadDebug, 1 );
		}
	}

	return psErrorMessage;
}

char *SE_GetString( const char *psPackageName, const char *psStringReference, int wantReference ) {
	char sReference[256];	/* will always be enough, I've never seen one more than about 30 chars long */

	sprintf( sReference, "%s_%s", psPackageName, psStringReference );
	return SE_GetString( sReference, wantReference );
}

/* NULL for an unknown key; the "[...]" debug copy when both wantReference and the package's m_bLoadDebug are set */
char *SE_GetString( const char *key, int wantReference ) {
	mapStringEntries_t::iterator itEntry = TheStringPackage.m_StringEntries.find( key );
	if ( itEntry != TheStringPackage.m_StringEntries.end() ) {
		SE_Entry_t &Entry = ( *itEntry ).second;

		if ( wantReference && TheStringPackage.m_bLoadDebug )
			return (char *)Entry.m_strDebug.c_str();
		return (char *)Entry.m_strString.c_str();
	}

	return NULL;
}

int SE_GetFlags( const char *psPackageAndStringReference );

int SE_GetFlags( const char *psPackageName, const char *psStringReference ) {
	char sReference[256];	/* will always be enough, I've never seen one more than about 30 chars long */

	sprintf( sReference, "%s_%s", psPackageName, psStringReference );
	return SE_GetFlags( sReference );
}

/* the string's FLAGS word, 0 for an unknown key */
int SE_GetFlags( const char *psPackageAndStringReference ) {
	mapStringEntries_t::iterator itEntry = TheStringPackage.m_StringEntries.find( psPackageAndStringReference );
	if ( itEntry != TheStringPackage.m_StringEntries.end() ) {
		SE_Entry_t &Entry = ( *itEntry ).second;
		return Entry.m_iFlags;
	}

	return 0;
}

int SE_GetNumFlags( void ) {
	return TheStringPackage.m_vstrFlagNames.size();
}

/* returns "" when out of range */
char *SE_GetFlagName( int iFlagIndex ) {
	if ( iFlagIndex < TheStringPackage.m_vstrFlagNames.size() )
		return (char *)TheStringPackage.m_vstrFlagNames[ iFlagIndex ].c_str();

	return "";
}

int SE_GetFlagMask( const char *psFlagName ) {
	return TheStringPackage.GetFlagMask( psFlagName );
}

static vector<string> gvLanguagesAvailable;

/* how many languages have .str files under "localizedstrings" (english first), rescanned on every call */
int SE_GetNumLanguages( void ) {
	char *p;

	gvLanguagesAvailable.clear();	/* force a re-scan */

	string strResults;
	/*int iFilesFound = */SE_BuildFileList( sSE_STRINGS_DIR, strResults );

	set<string> strUniqueStrings;	/* laziness <g> */
	for ( p = SE_GetFoundFile( strResults ); p; p = SE_GetFoundFile( strResults ) ) {
		char *psLanguage = TheStringPackage.ExtractLanguageFromPath( p );

		if ( !strUniqueStrings.count( psLanguage ) ) {
			strUniqueStrings.insert( psLanguage );

			/* if english is available, it should always be first... ( I suppose ) */
			if ( !stricmp( psLanguage, "english" ) )
				gvLanguagesAvailable.insert( gvLanguagesAvailable.begin(), psLanguage );
			else
				gvLanguagesAvailable.push_back( psLanguage );
		}
	}

	return gvLanguagesAvailable.size();
}

char *SE_GetLanguageName( int iLangIndex ) {
	if ( iLangIndex < gvLanguagesAvailable.size() )
		return (char *)gvLanguagesAvailable[ iLangIndex ].c_str();

	return "";
}

/* "localizedstrings/<language>" */
char *SE_GetLanguageDir( int iLangIndex ) {
	if ( iLangIndex < gvLanguagesAvailable.size() )
		return va( "%s/%s", sSE_STRINGS_DIR, gvLanguagesAvailable[ iLangIndex ].c_str() );

	return "";
}

void SE_NewLanguage( void ) {
	TheStringPackage.Clear( 1 );
}

void SE_Init( void ) {
	TheStringPackage.Clear( 0 );
}

void SE_ShutDown( void ) {
	TheStringPackage.Clear( 0 );
}


/* loads every .str (and .ste) file of the language; returns the first error message else NULL for ok */
char *SE_LoadLanguage( const char *psLanguage, int bLoadDebug ) {
	const char *psErrorMessage = NULL;
	if ( psLanguage && psLanguage[0] ) {
		char *p;

		SE_NewLanguage();

		string strResults;
		/*int iFilesFound = */SE_BuildFileList( sSE_STRINGS_DIR, strResults );

		while ( ( p = SE_GetFoundFile( strResults ) ) != NULL && !psErrorMessage ) {
			if ( !stricmp( psLanguage, TheStringPackage.ExtractLanguageFromPath( p ) ) )
				psErrorMessage = SE_Load( p, bLoadDebug );
		}
	}

	return (char *)psErrorMessage;
}
