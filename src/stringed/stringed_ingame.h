/*
 * StringEd ingame package: the .str database TheStringPackage and the SE_*
 * entry points over it
 */

#ifndef __STRINGED_INGAME_H__
#define __STRINGED_INGAME_H__

#include <map>
#include <set>
#include <vector>
#include <string>

/* alter these to suit your own game... */
#define iSE_MAX_FILENAME_LENGTH		MAX_QPATH
#define sSE_STRINGS_DIR				"localizedstrings"

/* some needed text-equates, do not alter these under any circumstances */
#define iSE_VERSION					1
#define sSE_KEYWORD_VERSION			"VERSION"
#define sSE_KEYWORD_CONFIG			"CONFIG"
#define sSE_KEYWORD_FILENOTES		"FILENOTES"
#define sSE_KEYWORD_REFERENCE		"REFERENCE"
#define sSE_KEYWORD_FLAGS			"FLAGS"
#define sSE_KEYWORD_NOTES			"NOTES"
#define sSE_KEYWORD_LANG			"LANG_"
#define sSE_KEYWORD_ENDMARKER		"ENDMARKER"
#define sSE_FILE_EXTENSION			".st"	/* editor-only, never used ingame */
#define sSE_EXPORT_FILE_EXTENSION	".ste"
#define sSE_INGAME_FILE_EXTENSION	".str"
#define sSE_EXPORT_SAME				"#same"

/* one localized string */
typedef struct SE_Entry_s {
	std::string	m_strString;
	std::string	m_strDebug;		/* "[" + the english text + "]", when loading with bLoadDebug */
	int			m_iFlags;

	SE_Entry_s() {
		m_iFlags = 0;
	}
} SE_Entry_t;

typedef std::map<std::string, SE_Entry_t>	mapStringEntries_t;
typedef std::map<std::string, int>		mapFlagMasks_t;

class CStringEdPackage {
private:
	int				m_bEndMarkerFound_ParseOnly;
	std::string		m_strCurrentEntryRef_ParseOnly;
	std::string		m_strCurrentEntryEnglish_ParseOnly;
	std::string		m_strCurrentFileRef_ParseOnly;
	std::string		m_strLoadingLanguage_ParseOnly;		/* eg "german" */
	int				m_bLoadingEnglish_ParseOnly;

public:
	CStringEdPackage() {
		Clear( 0 );
	}

	~CStringEdPackage() {
		Clear( 0 );
	}

	mapStringEntries_t			m_StringEntries;
	int							m_bLoadDebug;
	/* flag stuff... */
	std::vector<std::string>	m_vstrFlagNames;
	mapFlagMasks_t				m_mapFlagMasks;

	void		Clear( int bChangingLanguages );
	void		SetupNewFileParse( const char *psFileName, int bLoadDebug );
	int			ReadLine( const char *&psParsePos, char *psDest );
	const char	*ParseLine( const char *psLine );
	int			GetFlagMask( const char *psFlagName );
	char		*ExtractLanguageFromPath( const char *psFileName );
	int			EndMarkerFoundDuringParse( void ) {
		return m_bEndMarkerFound_ParseOnly;
	}

private:
	void		AddEntry( const char *psLocalReference );
	void		SetString( const char *psLocalReference, const char *psNewString, int bEnglishDebug );
	void		AddFlagReference( const char *psLocalReference, const char *psFlagName );
	const char	*GetCurrentReference_ParseOnly( void );
	int			CheckLineForKeyword( const char *psKeyword, const char *&psLine );
	const char	*InsideQuotes( const char *psLine );
	const char	*ConvertCRLiterals_Read( const char *psString );
	void		REMKill( char *psBuffer );
	char		*Filename_PathOnly( const char *psFilename );
	char		*Filename_WithoutPath( const char *psFilename );
	char		*Filename_WithoutExt( const char *psFilename );
};

extern CStringEdPackage TheStringPackage;

/* stringed_interface.cpp */
unsigned char *SE_LoadFileData( const char *psFileName, int *piLoadedLength = 0 );
void		SE_FreeFileDataAfterLoad( unsigned char *psLoadedFile );
int			SE_BuildFileList( const char *psStartDir, std::string &strResults );

/* stringed_ingame.cpp */
char		*SE_GetString( const char *key, int wantReference );
int			SE_GetNumLanguages( void );
void		SE_Init( void );
void		SE_ShutDown( void );
void		SE_NewLanguage( void );
char		*SE_LoadLanguage( const char *languageName, int force );

#endif	/* __STRINGED_INGAME_H__ */
