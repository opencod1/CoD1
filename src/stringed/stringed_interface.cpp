#include "stringed_ingame.h"

extern "C" {
#include "../qcommon/qcommon.h"
}

using namespace std;


/* filename is local here, eg: "localizedstrings/german/obj.str"; NULL when it cannot be read */
unsigned char *SE_LoadFileData( const char *psFileName, int *piLoadedLength ) {
	int   iLen;
	void *pvLoadedData;
	void *psReturn = 0;

	if ( piLoadedLength )
		*piLoadedLength = 0;

	iLen = FS_ReadFile( psFileName, &pvLoadedData );
	if ( iLen > 0 ) {
		psReturn = pvLoadedData;
		if ( piLoadedLength )
			*piLoadedLength = iLen;
	}

	return (unsigned char *)psReturn;
}

/* called by StringEd system after it's done with a file... */
void SE_FreeFileDataAfterLoad( unsigned char *psLoadedFile ) {
	if ( psLoadedFile )
		FS_FreeFile( psLoadedFile );
}

int giFilesFound;

/*
 * appends every file with the extension under psDir to strResults as
 * "dir/file;" entries, the subdirectories first
 */
static void SE_R_ListFiles( const char *psExtension, const char *psDir, string &strResults ) {
	char  **sysFiles, **dirFiles;
	int     numSysFiles, i, numdirs;
	char    sFilename[MAX_QPATH];

	dirFiles = FS_ListFiles( psDir, "/", &numdirs );
	for ( i = 0; i < numdirs; i++ ) {
		if ( dirFiles[i][0] && dirFiles[i][0] != '.' ) {	/* skip blanks, plus ".", ".." etc */
			sprintf( sFilename, "%s/%s", psDir, dirFiles[i] );
			SE_R_ListFiles( psExtension, sFilename, strResults );
		}
	}

	sysFiles = FS_ListFiles( psDir, psExtension, &numSysFiles );
	for ( i = 0; i < numSysFiles; i++ ) {
		sprintf( sFilename, "%s/%s", psDir, sysFiles[i] );

		strResults += sFilename;
		strResults += ';';
		giFilesFound++;
	}

	FS_FreeFileList( sysFiles );
	FS_FreeFileList( dirFiles );
}

/* a ';'-delineated string (including the last one) of the .str files under psStartDir; returns their number */
int SE_BuildFileList( const char *psStartDir, string &strResults ) {
	giFilesFound = 0;
	strResults = "";

	SE_R_ListFiles( sSE_INGAME_FILE_EXTENSION, psStartDir, strResults );

	return giFilesFound;
}
