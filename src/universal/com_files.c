#include "../qcommon/qcommon.h"
#include "files_local.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <io.h>
#include <direct.h>
#include <windows.h>

#define BASEGAME            "main"
#define DEMOGAME            "demomain"
#define MAX_ZIPPED_FILES    16384

searchpath_t        *fs_searchpaths;
fileHandleData_t fsh[MAX_FILE_HANDLES];

/* a handle on a file inside a pak */
#ifdef SINGLEPLAYER
#define FS_HandleInPak( f )     fsh[f].zipFile == qtrue
#else
#define FS_HandleInPak( f )     fsh[f].zipFile
#endif

fs_dirFileList_t    *fs_nonpackfilelist;
searchpath_t        *fs_memorysearchpaths;
fs_dirFileList_t    *fs_memorynonpackfilelist;

cvar_t  *fs_debug;
#define NUM_LANGUAGES  14

cvar_t  *fs_homepath;
cvar_t  *fs_basepath;
cvar_t  *fs_basegame;
cvar_t  *fs_cdpath;
cvar_t  *fs_gamedirvar;
cvar_t  *fs_restrict;
cvar_t  *fs_ignoreLozalized;
cvar_t  *fs_copyfiles;

static int fs_loadStack;
static int fs_readCount;
static int fs_loadCount;
static int fs_packFiles;

int fs_checksumFeed;
int fs_fakeChkSum;
int fs_loadingMode;

int fs_numServerPaks;
int fs_serverPaks[MAX_SEARCH_PATHS];
char        *fs_serverPakNames[MAX_SEARCH_PATHS];

int fs_numServerReferencedPaks;
int fs_serverReferencedPaks[MAX_SEARCH_PATHS];
char        *fs_serverReferencedPakNames[MAX_SEARCH_PATHS];

char fs_gamedir[MAX_OSPATH];

static char lastValidBase[MAX_OSPATH];
static char lastValidGame[MAX_OSPATH];


/* zlib/unzip.c */
int      unzReadCurrentFile( unzFile file, unsigned len, void *buf );

int      unztell( unzFile file );
int      unzSetCurrentFileInfoPosition( unzFile file, unsigned long pos );
int      unzOpenCurrentFile( unzFile file );
int      unzCloseCurrentFile( unzFile file );
int      unzClose( unzFile file );
unzFile  unzReOpen( const char *path, unzFile file );
int      unzGetCurrentFileInfo( char *szComment, unsigned extraFieldBufferSize,
								unsigned commentBufferSize, unzFile file,
								void *pfile_info, char *szFileName,
								unsigned fileNameBufferSize, void *extraField );

qboolean FS_Initialized( void ) {
	return ( fs_searchpaths != NULL );
}

void FS_CheckFileSystemStarted( void ) {
}

qboolean FS_PakIsPure( pack_t *pack ) {
	int i;

	if ( fs_numServerPaks ) {
		for ( i = 0 ; i < fs_numServerPaks ; i++ ) {
			if ( pack->checksum == fs_serverPaks[i] ) {
				return qtrue;
			}
		}
		return qfalse;
	}
	return qtrue;
}

int FS_LoadStack( void ) {
	return fs_loadStack;
}

qboolean FS_UseSearchPath( searchpath_t *sp ) {
	if ( sp->localized && fs_ignoreLozalized->integer ) {
		return qfalse;
	}
	if ( sp->localized && sp->language != SEH_GetCurrentLanguage() ) {
		return qfalse;
	}
	return qtrue;
}

qboolean FS_LanguageHasAssets( int language ) {
	searchpath_t *sp;

	for ( sp = fs_searchpaths ; sp ; sp = sp->next ) {
		if ( sp->localized && sp->language == language ) {
			return qtrue;
		}
	}
	return qfalse;
}

long FS_HashFileName( const char *fname, int hashSize ) {
	int i;
	long hash;
	int letter;

	hash = 0;
	i = 0;
	while ( fname[i] != '\0' ) {
		letter = tolower( fname[i] );
		if ( letter == '.' ) {
			break;
		}
		if ( letter == '\\' ) {
			letter = '/';
		}
		hash += (long)( letter ) * ( i + 119 );
		i++;
	}
	hash = hash ^ ( ( hash ^ ( hash >> 10 ) ) >> 10 );
	hash &= ( hashSize - 1 );
	return hash;
}

fileHandle_t FS_HandleForFile( int streamed ) {
	int i;
	int start, count;

	if ( streamed ) {
		start = 51;
		count = 13;
	} else {
		start = 1;
		count = 50;
	}

	for ( i = 0 ; i < count ; i++ ) {
		if ( fsh[start + i].handleFiles.file.o == NULL ) {
			return start + i;
		}
	}

	for ( i = 1 ; i < MAX_FILE_HANDLES ; i++ ) {
		Com_Printf( "FILE %2i: '%s'\n", i, fsh[i].name );
	}
	Com_Error( ERR_DROP, "\x15" "FS_HandleForFile: none free" );
	return -1;
}

FILE *FS_FileForHandle( fileHandle_t f ) {
	return fsh[f].handleFiles.file.o;
}

void FS_ForceFlush( fileHandle_t f ) {
	FILE *file;

	file = FS_FileForHandle( f );
	setvbuf( file, NULL, _IONBF, 0 );
}

int FS_filelength( fileHandle_t f ) {
	FILE *h;
	int pos;
	int end;

	if ( FS_HandleInPak( f ) ) {
		/* cur_file_info.uncompressed_size */
		return ( (int *) fsh[f].handleFiles.file.z )[17];
	}

	h = FS_FileForHandle( f );
	pos = ftell( h );
	fseek( h, 0, SEEK_END );
	end = ftell( h );
	fseek( h, pos, SEEK_SET );

	return end;
}

void FS_ReplaceSeparators( char *path ) {
	char *s;

	for ( s = path ; *s ; s++ ) {
		if ( *s == '/' || *s == '\\' ) {
			*s = '\\';
		}
	}
}

void FS_BuildOSPath_Internal( const char *base, const char *game, const char *qpath,
					  char *fs_path, int allowOverflow ) {
	int baseLen, gameLen, qLen;

	if ( !game || !*game ) {
		game = fs_gamedir;
	}

	baseLen = strlen( base );
	gameLen = strlen( game );
	qLen = strlen( qpath );

	if ( baseLen + gameLen + qLen + 2 >= MAX_OSPATH ) {
		if ( allowOverflow ) {
			*fs_path = 0;
			return;
		}
		Com_Error( ERR_FATAL, "\x15" "FS_BuildOSPath: os path length exceeded\n" );
	}
	memcpy( fs_path, base, baseLen );
	fs_path[baseLen] = '/';
	memcpy( fs_path + baseLen + 1, game, gameLen );
	fs_path[baseLen + gameLen + 1] = '/';
	memcpy( fs_path + baseLen + gameLen + 2, qpath, qLen + 1 );
	FS_ReplaceSeparators( fs_path + baseLen );
}

void FS_BuildOSPath( const char *base, const char *game, const char *qpath, char *fs_path ) {
	FS_BuildOSPath_Internal( base, game, qpath, fs_path, 0 );
}

qboolean FS_CreatePath( char *OSPath ) {
	char *ofs;

	if ( strstr( OSPath, ".." ) || strstr( OSPath, "::" ) ) {
		Com_Printf( "WARNING: refusing to create relative path \"%s\"\n", OSPath );
		return qtrue;
	}

	for ( ofs = OSPath + 1 ; *ofs ; ofs++ ) {
		if ( *ofs == '\\' ) {
			*ofs = 0;
			Sys_Mkdir( OSPath );
			*ofs = '\\';
		}
	}
	return qfalse;
}

void FS_CopyFile( char *fromOSPath, char *toOSPath ) {
	FILE *f;
	int len;
	byte *buf;

	if ( strstr( fromOSPath, "journal.dat" ) || strstr( fromOSPath, "journaldata.dat" ) ) {
		return;
	}

	f = fopen( fromOSPath, "rb" );
	if ( !f ) {
		return;
	}
	fseek( f, 0, SEEK_END );
	len = ftell( f );
	fseek( f, 0, SEEK_SET );

	buf = malloc( len );
	if ( fread( buf, 1, len, f ) != (size_t)len ) {
		Com_Error( ERR_FATAL, "\x15" "Short read in FS_Copyfiles()\n" );
	}
	fclose( f );

	if ( FS_CreatePath( toOSPath ) ) {
		free( buf );
		return;
	}

	f = fopen( toOSPath, "wb" );
	if ( !f ) {
		free( buf );
		return;
	}
	if ( fwrite( buf, 1, len, f ) != (size_t)len ) {
		Com_Error( ERR_FATAL, "\x15" "Short write in FS_Copyfiles()\n" );
	}
	fclose( f );
	free( buf );
}

#ifdef SINGLEPLAYER
void FS_Copyfiles( const char *fromDir, const char *toDir )
#else
void FS_Copyfiles( const char *fromDir, const char *toDir, const char *ext )
#endif
{
	char fromOSPath[MAX_OSPATH];
	char toOSPath[MAX_OSPATH];
	FILE *f;
	int len;
	byte *buf;

	FS_BuildOSPath( fs_homepath->string, fs_gamedir, fromDir, fromOSPath );
	FS_BuildOSPath( fs_homepath->string, fs_gamedir, toDir, toOSPath );

	if ( strstr( fromOSPath, "journal.dat" ) || strstr( fromOSPath, "journaldata.dat" ) ) {
		Com_Printf( "Ignoring journal files\n" );
		return;
	}

	f = fopen( fromOSPath, "rb" );
	if ( !f ) {
		return;
	}
	fseek( f, 0, SEEK_END );
	len = ftell( f );
	fseek( f, 0, SEEK_SET );
	buf = malloc( len );
	if ( fread( buf, 1, len, f ) != (size_t)len ) {
		Com_Error( ERR_FATAL, "\x15" "Short read in FS_Copyfiles()\n" );
	}
	fclose( f );

	if ( FS_CreatePath( toOSPath ) ) {
		free( buf );
		return;
	}

	f = fopen( toOSPath, "wb" );
	if ( !f ) {
		free( buf );
		return;
	}
	if ( fwrite( buf, 1, len, f ) != (size_t)len ) {
		Com_Error( ERR_FATAL, "\x15" "Short write in FS_Copyfiles()\n" );
	}
	fclose( f );
	free( buf );
}

void FS_Remove( const char *osPath ) {
	remove( osPath );
}

qboolean FS_FileExists( const char *file ) {
	FILE *f;
	char testpath[MAX_OSPATH];

	FS_BuildOSPath( fs_homepath->string, fs_gamedir, file, testpath );

	f = fopen( testpath, "rb" );
	if ( f ) {
		fclose( f );
		return qtrue;
	}
	return qfalse;
}

void FS_Rename( const char *from, const char *to ) {
	char fromOSPath[MAX_OSPATH];
	char toOSPath[MAX_OSPATH];

	FS_BuildOSPath( fs_homepath->string, fs_gamedir, from, fromOSPath );
	FS_BuildOSPath( fs_homepath->string, fs_gamedir, to, toOSPath );

	if ( fs_debug->integer ) {
		Com_Printf( "FS_Rename: %s --> %s\n", fromOSPath, toOSPath );
	}

	if ( rename( fromOSPath, toOSPath ) ) {
		FS_Remove( toOSPath );
		if ( rename( fromOSPath, toOSPath ) ) {
			FS_CopyFile( fromOSPath, toOSPath );
			FS_Remove( fromOSPath );
		}
	}
}

void FS_FCloseFile( fileHandle_t f ) {
	if ( FS_HandleInPak( f ) ) {
		unzCloseCurrentFile( fsh[f].handleFiles.file.z );
		if ( fsh[f].handleFiles.unique ) {
			unzClose( fsh[f].handleFiles.file.z );
		}
		Com_Memset( &fsh[f], 0, sizeof( fsh[f] ) );
		return;
	}

	if ( fsh[f].handleFiles.file.o ) {
		fclose( fsh[f].handleFiles.file.o );
	}
	Com_Memset( &fsh[f], 0, sizeof( fsh[f] ) );
}

fileHandle_t FS_FOpenFileWrite( const char *filename ) {
	fileHandle_t f;
	char ospath[MAX_OSPATH];

	f = FS_HandleForFile( 0 );
#ifdef SINGLEPLAYER
	fsh[f].zipFile = qfalse;
#else
	fsh[f].zipFile = NULL;
#endif

	FS_BuildOSPath( fs_homepath->string, fs_gamedir, filename, ospath );

	if ( fs_debug->integer ) {
		Com_Printf( "FS_FOpenFileWrite: %s\n", ospath );
	}

	if ( FS_CreatePath( ospath ) ) {
		return 0;
	}

	fsh[f].handleFiles.file.o = fopen( ospath, "wb" );
	Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );

	fsh[f].handleSync = qfalse;
	if ( !fsh[f].handleFiles.file.o ) {
		f = 0;
	}
	return f;
}

fileHandle_t FS_FOpenTextFileWrite( const char *filename ) {
	fileHandle_t f;
	char ospath[MAX_OSPATH];

	f = FS_HandleForFile( 0 );
#ifdef SINGLEPLAYER
	fsh[f].zipFile = qfalse;
#else
	fsh[f].zipFile = NULL;
#endif

	FS_BuildOSPath( fs_homepath->string, fs_gamedir, filename, ospath );

	if ( fs_debug->integer ) {
		Com_Printf( "FS_FOpenFileWrite: %s\n", ospath );
	}

	if ( FS_CreatePath( ospath ) ) {
		return 0;
	}

	fsh[f].handleFiles.file.o = fopen( ospath, "wt" );
	Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );

	fsh[f].handleSync = qfalse;
	if ( !fsh[f].handleFiles.file.o ) {
		f = 0;
	}
	return f;
}

fileHandle_t FS_FOpenFileAppend( const char *filename ) {
	fileHandle_t f;
	char ospath[MAX_OSPATH];

	f = FS_HandleForFile( 0 );
#ifdef SINGLEPLAYER
	fsh[f].zipFile = qfalse;
#else
	fsh[f].zipFile = NULL;
#endif

	Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );

	FS_BuildOSPath( fs_homepath->string, fs_gamedir, filename, ospath );

	if ( fs_debug->integer ) {
		Com_Printf( "FS_FOpenFileAppend: %s\n", ospath );
	}

	if ( FS_CreatePath( ospath ) ) {
		return 0;
	}

	fsh[f].handleFiles.file.o = fopen( ospath, "ab" );
	fsh[f].handleSync = qfalse;
	if ( !fsh[f].handleFiles.file.o ) {
		f = 0;
	}
	return f;
}

qboolean FS_FilenameCompare( const char *s1, const char *s2 ) {
	int c1, c2;

	do {
		c1 = *s1++;
		c2 = *s2++;

		if ( Q_islower( c1 ) ) {
			c1 -= ( 'a' - 'A' );
		}
		if ( Q_islower( c2 ) ) {
			c2 -= ( 'a' - 'A' );
		}

		if ( c1 == '\\' || c1 == ':' ) {
			c1 = '/';
		}
		if ( c2 == '\\' || c2 == ':' ) {
			c2 = '/';
		}

		if ( c1 != c2 ) {
			return -1;
		}
	} while ( c1 );

	return 0;
}

qboolean FS_FileCompare( const char *s1, const char *s2 ) {
	FILE *f1, *f2;
	int len1, len2, pos;
	byte *buf1, *buf2, *p1, *p2;

	f1 = fopen( s2, "rb" );
	if ( !f1 ) {
		Com_Error( ERR_FATAL, "\x15" "FS_FileCompare: %s does not exist\n", s2 );
	}
	f2 = fopen( s1, "rb" );
	if ( !f2 ) {
		fclose( f1 );
		return qfalse;
	}

	pos = ftell( f1 );
	fseek( f1, 0, SEEK_END );
	len1 = ftell( f1 );
	fseek( f1, pos, SEEK_SET );

	pos = ftell( f2 );
	fseek( f2, 0, SEEK_END );
	len2 = ftell( f2 );
	fseek( f2, pos, SEEK_SET );

	if ( len1 != len2 ) {
		fclose( f1 );
		fclose( f2 );
		return qfalse;
	}

	buf1 = Z_MallocInternal( len1 );
	if ( fread( buf1, 1, len1, f1 ) != (size_t)len1 ) {
		Com_Error( ERR_FATAL, "\x15" "Short read in FS_FileCompare()\n" );
	}
	fclose( f1 );

	buf2 = Z_MallocInternal( len2 );
	if ( fread( buf2, 1, len2, f2 ) != (size_t)len2 ) {
		Com_Error( ERR_FATAL, "\x15" "Short read in FS_FileCompare()\n" );
	}
	fclose( f2 );

	p1 = buf1;
	p2 = buf2;
	for ( pos = 0 ; pos < len1 ; pos++, p1++, p2++ ) {
		if ( *p1 != *p2 ) {
			free( buf1 );
			free( buf2 );
			return qfalse;
		}
	}

	free( buf1 );
	free( buf2 );
	return qtrue;
}

char *FS_ShiftedStrStr( const char *string, const char *substring, int shift ) {
	char buf[MAX_OSPATH];
	int i;

	for ( i = 0 ; substring[i] ; i++ ) {
		buf[i] = substring[i] + shift;
	}
	buf[i] = '\0';
	return strstr( string, buf );
}

#ifdef SINGLEPLAYER
int FS_FOpenFileRead_Internal( const char *qpath, fileHandle_t *file, qboolean uniqueFILE, int filter_flag ) {
	searchpath_t *search;
	pack_t *pak;
	fileInPack_t *pakFile;
	directory_t *dir;
	long hash;
	char netpath[MAX_OSPATH];
	int len;
	unzFile z;

	hash = 0;

	/* just wants to see if file is there */
	if ( !file ) {
		for ( search = fs_searchpaths ; search ; search = search->next ) {
			if ( !FS_UseSearchPath( search ) ) {
				continue;
			}
			if ( search->pack ) {
				hash = FS_HashFileName( qpath, search->pack->hashSize );
			}
			if ( search->pack && search->pack->hashTable[hash] ) {
				for ( pakFile = search->pack->hashTable[hash] ; pakFile ; pakFile = pakFile->next ) {
					if ( !FS_FilenameCompare( pakFile->name, qpath ) ) {
						return 1;
					}
				}
			} else if ( search->dir ) {
				FILE *temp;

				FS_BuildOSPath_Internal( search->dir->path, search->dir->gamedir, qpath, netpath, filter_flag );
				temp = fopen( netpath, "rb" );
				if ( temp ) {
					fclose( temp );
					return 1;
				}
			}
		}
		return 0;
	}

	while ( *qpath == '/' || *qpath == '\\' ) {
		qpath++;
	}

	if ( strstr( qpath, ".." ) || strstr( qpath, "::" )
		 || ( com_fullyInitialized && strstr( qpath, "codkey" ) ) ) {
		*file = 0;
		return -1;
	}

	*file = FS_HandleForFile( filter_flag );
	fsh[*file].handleFiles.unique = uniqueFILE;

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !FS_UseSearchPath( search ) ) {
			continue;
		}

		if ( search->pack ) {
			hash = FS_HashFileName( qpath, search->pack->hashSize );
		}
		if ( search->pack && search->pack->hashTable[hash] ) {
			pak = search->pack;
			if ( FS_PakIsPure( pak ) ) {
				pakFile = pak->hashTable[hash];
				do {
					if ( !FS_FilenameCompare( pakFile->name, qpath ) ) {
						len = strlen( qpath );

						/* mark the pak as having been referenced
						 * shaders, txt, arena files by themselves do not count as a
						 * reference as these are loaded from all pk3s */
						{
							byte *ref = (byte *) &pak->referenced;

							if ( !ref[0]
								 && Q_stricmp( &qpath[len - 7], ".shader" )
								 && Q_stricmp( &qpath[len - 4], ".txt" )
								 && Q_stricmp( &qpath[len - 4], ".cfg" )
								 && Q_stricmp( &qpath[len - 7], ".config" )
								 && !strstr( qpath, "levelshots" )
								 && Q_stricmp( &qpath[len - 4], ".bot" )
								 && Q_stricmp( &qpath[len - 6], ".arena" )
								 && Q_stricmp( &qpath[len - 5], ".menu" ) ) {
								ref[0] = 1;
							}
						}

						if ( uniqueFILE ) {
							fsh[*file].handleFiles.file.z = unzReOpen( pak->pakFilename, pak->handle );
							if ( !fsh[*file].handleFiles.file.z ) {
								if ( filter_flag ) {
									FS_FCloseFile( *file );
									*file = 0;
									return -1;
								}
								Com_Error( ERR_FATAL, "\x15" "Couldn't reopen %s", pak->pakFilename );
							}
						} else {
							fsh[*file].handleFiles.file.z = pak->handle;
						}

						Q_strncpyz( fsh[*file].name, qpath, sizeof( fsh[*file].name ) );
						fsh[*file].zipFile = qtrue;

						/* copy the file info into the unzip structure */
						z = fsh[*file].handleFiles.file.z;
						{
							void *savedFile = *(void **) z;         /* in case the file was new */

							unzSetCurrentFileInfoPosition( pak->handle, pakFile->pos );
							Com_Memcpy( z, pak->handle, 128 );      /* sizeof(unz_s) */
							*(void **) z = savedFile;
							unzOpenCurrentFile( fsh[*file].handleFiles.file.z );
						}
						fsh[*file].zipFilePos = pakFile->pos;

						if ( fs_debug->integer && !filter_flag ) {
							Com_Printf( "FS_FOpenFileRead: %s (found in '%s')\n", qpath, pak->pakFilename );
						}
						return (int) ( (unsigned long *) z )[17];   /* cur_file_info.uncompressed_size */
					}
					pakFile = pakFile->next;
				} while ( pakFile );
			}
		} else if ( search->dir ) {
			dir = search->dir;
			len = strlen( qpath );

			/* if we are running restricted or pure, only config files and the
			 * like are allowed to come from the directory */
			if ( fs_restrict->integer || fs_numServerPaks ) {
				if ( Q_stricmp( &qpath[len - 4], ".cfg" )
					 && Q_stricmp( &qpath[len - 5], ".menu" )
					 && Q_stricmp( &qpath[len - 4], ".svg" )
					 && Q_stricmp( &qpath[len - 5], ".game" )
					 && Q_stricmp( &qpath[len - 4], ".dat" ) ) {
					continue;
				}
			}
			FS_BuildOSPath_Internal( dir->path, dir->gamedir, qpath, netpath, filter_flag );
			fsh[*file].handleFiles.file.o = fopen( netpath, "rb" );
			if ( fsh[*file].handleFiles.file.o ) {
				/* any other file from the directory spoils the pure checksum */
				if ( Q_stricmp( &qpath[len - 4], ".cfg" )
					 && Q_stricmp( &qpath[len - 5], ".menu" )
					 && Q_stricmp( &qpath[len - 5], ".game" )
					 && Q_stricmp( &qpath[len - 4], ".dat" ) ) {
					fs_fakeChkSum = rand();
				}
				Q_strncpyz( fsh[*file].name, qpath, sizeof( fsh[*file].name ) );
				fsh[*file].zipFile = qfalse;
				if ( fs_debug->integer && !filter_flag ) {
					Com_Printf( "FS_FOpenFileRead: %s (found in '%s/%s')\n",
								qpath, dir->path, dir->gamedir );
				}
				/* if we are getting it from the cdpath, optionally copy it
				 * to the basepath */
				if ( fs_copyfiles->integer && !Q_stricmp( dir->path, fs_cdpath->string ) ) {
					char copypath[MAX_OSPATH];

					FS_BuildOSPath_Internal( fs_basepath->string, dir->gamedir, qpath, copypath, filter_flag );
					FS_CopyFile( netpath, copypath );
				}
				return FS_filelength( *file );
			}
		}
	}

	if ( fs_debug->integer && !filter_flag ) {
		Com_Printf( "Can't find %s\n", qpath );
	}
	*file = 0;
	return -1;
}
#else
const char *FS_GetExtensionSubString( const char *filename ) {
	const char *substr;

	substr = "";
	for ( ; *filename ; filename++ ) {
		if ( *filename == '.' ) {
			substr = filename + 1;
		} else if ( *filename == '/' || *filename == '\\' ) {
			substr = "";
		}
	}
	return substr;
}

qboolean FS_PureIgnoresExtension( const char *extension ) {
	if ( extension[0] == '.' ) {
		extension++;
	}
	if ( !_stricmp( extension, "cfg" ) ) {
		return qtrue;
	}
	if ( !Q_stricmp( extension, "menu" ) ) {
		return qtrue;
	}
	if ( !Q_stricmp( extension, ".dm_NETWORK_PROTOCOL_VERSION" ) ) {
		return qtrue;
	}
	if ( !Q_stricmp( extension, "dat" ) ) {
		return qtrue;
	}
	return qfalse;
}

int FS_FOpenFileRead_Internal( const char *qpath, fileHandle_t *file, qboolean uniqueFILE, int filter_flag ) {
	searchpath_t *search;
	pack_t *pak;
	fileInPack_t *pakFile;
	directory_t *dir;
	long hash;
	char netpath[MAX_OSPATH];
	int len;
	unzFile z;
	pack_t *impurePak;
	const char *extension;

	hash = 0;

	/* just wants to see if file is there */
	if ( !file ) {
		for ( search = fs_searchpaths ; search ; search = search->next ) {
			if ( !FS_UseSearchPath( search ) ) {
				continue;
			}
			if ( search->pack ) {
				hash = FS_HashFileName( qpath, search->pack->hashSize );
			}
			if ( search->pack && search->pack->hashTable[hash] ) {
				for ( pakFile = search->pack->hashTable[hash] ; pakFile ; pakFile = pakFile->next ) {
					if ( !FS_FilenameCompare( pakFile->name, qpath ) ) {
						return 1;
					}
				}
			} else if ( search->dir ) {
				FILE *temp;

				FS_BuildOSPath_Internal( search->dir->path, search->dir->gamedir, qpath, netpath, filter_flag );
				temp = fopen( netpath, "rb" );
				if ( temp ) {
					fclose( temp );
					return 1;
				}
			}
		}
		return 0;
	}

	while ( *qpath == '/' || *qpath == '\\' ) {
		qpath++;
	}

	if ( strstr( qpath, ".." ) || strstr( qpath, "::" ) ) {
		*file = 0;
		return -1;
	}

	*file = FS_HandleForFile( filter_flag );
	fsh[*file].handleFiles.unique = uniqueFILE;

	impurePak = NULL;
	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !FS_UseSearchPath( search ) ) {
			continue;
		}

		pak = search->pack;
		if ( pak ) {
			hash = FS_HashFileName( qpath, pak->hashSize );
		}
		if ( pak && pak->hashTable[hash] ) {
			pakFile = pak->hashTable[hash];
			do {
				if ( !FS_FilenameCompare( pakFile->name, qpath ) ) {
					if ( !search->localized && !FS_PakIsPure( pak ) ) {
						/* the file is in an unpure pak: remembered for the error below */
						impurePak = pak;
						break;
					}
					len = strlen( qpath );

					/* mark the pak as having been referenced and mark specifics on game,
					 * cgame and ui
					 * shaders, txt, arena files by themselves do not count as a
					 * reference as these are loaded from all pk3s */
					{
						byte *ref = (byte *) &pak->referenced;

						if ( !ref[0]
							 && Q_stricmp( &qpath[len - 7], ".shader" )
							 && Q_stricmp( &qpath[len - 4], ".txt" )
							 && Q_stricmp( &qpath[len - 4], ".cfg" )
							 && Q_stricmp( &qpath[len - 7], ".config" )
							 && !strstr( qpath, "levelshots" )
							 && Q_stricmp( &qpath[len - 4], ".bot" )
							 && Q_stricmp( &qpath[len - 6], ".arena" )
							 && Q_stricmp( &qpath[len - 5], ".menu" ) ) {
							ref[0] = 1;
						}

						if ( !ref[3] && FS_ShiftedStrStr( qpath, "wgmgskesve~><4jrr", -6 ) ) {
							ref[3] = 1;
						}
						if ( !ref[2] && FS_ShiftedStrStr( qpath, "eicogaoraz:80fnn", -2 ) ) {
							ref[2] = 1;
						}
						if ( !ref[1] && FS_ShiftedStrStr( qpath, "zndrud}=;3iqq", -5 ) ) {
							ref[1] = 1;
						}
					}

					if ( uniqueFILE ) {
						fsh[*file].handleFiles.file.z = unzReOpen( pak->pakFilename, pak->handle );
						if ( !fsh[*file].handleFiles.file.z ) {
							if ( filter_flag ) {
								FS_FCloseFile( *file );
								*file = 0;
								return -1;
							}
							Com_Error( ERR_FATAL, "\x15" "Couldn't reopen %s", pak->pakFilename );
						}
					} else {
						fsh[*file].handleFiles.file.z = pak->handle;
					}

					Q_strncpyz( fsh[*file].name, qpath, sizeof( fsh[*file].name ) );
					fsh[*file].zipFile = pak;

					/* copy the file info into the unzip structure */
					z = fsh[*file].handleFiles.file.z;
					{
						void *savedFile = *(void **) z;         /* in case the file was new */

						unzSetCurrentFileInfoPosition( pak->handle, pakFile->pos );
						Com_Memcpy( z, pak->handle, 128 );      /* sizeof(unz_s) */
						*(void **) z = savedFile;
						unzOpenCurrentFile( fsh[*file].handleFiles.file.z );
					}
					fsh[*file].zipFilePos = pakFile->pos;

					if ( fs_debug->integer && !filter_flag ) {
						Com_Printf( "FS_FOpenFileRead: %s (found in '%s')\n", qpath, pak->pakFilename );
					}
					return (int) ( (unsigned long *) z )[17];   /* cur_file_info.uncompressed_size */
				}
				pakFile = pakFile->next;
			} while ( pakFile );
		} else if ( search->dir ) {
			extension = FS_GetExtensionSubString( qpath );

			/* if we are running restricted or pure, only config files and the
			 * like are allowed to come from the directory */
			if ( ( fs_restrict->integer || fs_numServerPaks )
				 && !search->localized && !FS_PureIgnoresExtension( extension ) ) {
				continue;
			}
			dir = search->dir;
			FS_BuildOSPath_Internal( dir->path, dir->gamedir, qpath, netpath, filter_flag );
			fsh[*file].handleFiles.file.o = fopen( netpath, "rb" );
			if ( fsh[*file].handleFiles.file.o ) {
				/* any other file from the directory spoils the pure checksum */
				if ( !search->localized && !FS_PureIgnoresExtension( extension ) ) {
					fs_fakeChkSum = rand() + 1;
				}
				Q_strncpyz( fsh[*file].name, qpath, sizeof( fsh[*file].name ) );
				fsh[*file].zipFile = NULL;
				if ( fs_debug->integer && !filter_flag ) {
					Com_Printf( "FS_FOpenFileRead: %s (found in '%s/%s')\n",
								qpath, dir->path, dir->gamedir );
				}
				/* if we are getting it from the cdpath, optionally copy it
				 * to the basepath */
				if ( fs_copyfiles->integer && !Q_stricmp( dir->path, fs_cdpath->string ) ) {
					char copypath[MAX_OSPATH];

					FS_BuildOSPath_Internal( fs_basepath->string, dir->gamedir, qpath, copypath, filter_flag );
					FS_CopyFile( netpath, copypath );
				}
				return FS_filelength( *file );
			}
		}
	}

	if ( fs_debug->integer && !filter_flag ) {
		Com_Printf( "Can't find %s\n", qpath );
	}
	*file = 0;
	if ( impurePak ) {
		Com_Error( ERR_DROP, va( "EXE_UNPURECLIENTDETECTED\x15\n%s", impurePak->pakFilename ) );
	}
	return -1;
}
#endif

int FS_FOpenFileReadStream( const char *qpath, fileHandle_t *file, qboolean uniqueFILE ) {
	return FS_FOpenFileRead_Internal( qpath, file, uniqueFILE, 1 );
}

int FS_FOpenFileRead( const char *qpath, fileHandle_t *file, qboolean uniqueFILE ) {
	fs_loadingMode = 1;
	return FS_FOpenFileRead_Internal( qpath, file, uniqueFILE, 0 );
}

qboolean FS_TouchFile( const char *qpath ) {
	fileHandle_t f;

	FS_FOpenFileRead( qpath, &f, qfalse );
	if ( !f ) {
		return qfalse;
	}
	FS_FCloseFile( f );
	return qtrue;
}

char *FS_ShortOSFilePath( const char *fullpath ) {
	searchpath_t *search;
	directory_t *dir;
	FILE *f;
	char netpath[MAX_OSPATH];

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !FS_UseSearchPath( search ) ) {
			continue;
		}
		dir = search->dir;
		if ( dir ) {
			FS_BuildOSPath( dir->path, dir->gamedir, fullpath, netpath );
			f = fopen( netpath, "rb" );
			if ( f ) {
				fclose( f );
				return va( "%s/%s", dir->gamedir, fullpath );
			}
		}
	}
	return NULL;
}

int FS_Delete( const char *filename ) {
	char osPath[MAX_OSPATH];
	char c;

	if ( filename && filename[0] && !Q_strncmp( filename, "save", 4 ) ) {
		c = filename[4];
		if ( c == '/' || c == '\\' ) {
			FS_BuildOSPath( fs_homepath->string, fs_gamedir, filename, osPath );
			if ( remove( osPath ) != -1 ) {
				return 1;
			}
		}
	}
	return 0;
}

qboolean FS_MakeReadOnly( const char *filename, qboolean readOnly ) {
	char osPath[MAX_OSPATH];
	DWORD attr, newAttr;

	/* the same path FS_FOpenFileWrite writes */
	FS_BuildOSPath( fs_homepath->string, fs_gamedir, filename, osPath );
	attr = GetFileAttributesA( osPath );

	if ( !readOnly ) {
		newAttr = attr & ~FILE_ATTRIBUTE_READONLY;
	} else {
		newAttr = attr | FILE_ATTRIBUTE_READONLY;
	}

	if ( newAttr == attr ) {
		return qfalse;
	}
	SetFileAttributesA( osPath, newAttr );
	return qtrue;
}

int FS_Read( void *buffer, int len, fileHandle_t f ) {
	int block, remaining;
	int read;
	byte *buf;
	int tries;

	if ( !f ) {
		return 0;
	}

	buf = (byte *)buffer;

	if ( !fsh[f].zipFile ) {
		remaining = len;
		tries = 0;
		while ( remaining ) {
			block = remaining;
			read = fread( buf, 1, block, fsh[f].handleFiles.file.o );
			if ( read == 0 ) {
				if ( !tries ) {
					tries = 1;
				} else {
					return len - remaining;
				}
			}

			if ( read == -1 ) {
				if ( f >= 51 && f < MAX_FILE_HANDLES ) {
					return -1;
				}
				Com_Error( ERR_FATAL, "\x15" "FS_Read: -1 bytes read" );
			}

			remaining -= read;
			buf += read;
		}
		return len;
	}
	return unzReadCurrentFile( fsh[f].handleFiles.file.z, len, buffer );
}

int FS_Write( const void *buffer, int len, fileHandle_t f ) {
	int block, remaining;
	int written;
	byte *buf;
	int tries;
	FILE *file;

	if ( !f ) {
		return 0;
	}

	file = FS_FileForHandle( f );
	buf = (byte *)buffer;
	remaining = len;
	tries = 0;
	while ( remaining ) {
		block = remaining;
		written = fwrite( buf, 1, block, file );
		if ( written == 0 ) {
			if ( tries ) {
				Com_Printf( "FS_Write: 0 bytes written\n" );
				return 0;
			}
			tries = 1;
		} else if ( written == -1 ) {
			Com_Printf( "FS_Write: -1 bytes written\n" );
			return 0;
		}
		remaining -= written;
		buf += written;
	}

	if ( fsh[f].handleSync ) {
		fflush( file );
	}
	return len;
}

void QDECL FS_Printf( fileHandle_t f, const char *fmt, ... ) {
	va_list argptr;
	char msg[4096];

	va_start( argptr, fmt );
	vsprintf( msg, fmt, argptr );
	va_end( argptr );

	FS_Write( msg, strlen( msg ), f );
}

/*
=================
FS_Seek

Zip files are seekable too: the position comes from minizip's unztell.
=================
*/
int FS_Seek( fileHandle_t f, int offset, int origin ) {
	int _origin;
	int remaining, read;
	int pos;
	byte buffer[65536];

	if ( fsh[f].streamed ) {
		fsh[f].streamed = qfalse;
		FS_Seek( f, offset, origin );
		fsh[f].streamed = qtrue;
	}

	if ( FS_HandleInPak( f ) ) {
		if ( offset == 0 && origin == FS_SEEK_SET ) {
			unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
			return unzOpenCurrentFile( fsh[f].handleFiles.file.z );
		}
		if ( offset == 0 && origin == FS_SEEK_CUR ) {
			return 0;
		}

		pos = unztell( fsh[f].handleFiles.file.z );

		if ( origin == FS_SEEK_CUR ) {
			if ( offset < 0 ) {
				unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
				unzOpenCurrentFile( fsh[f].handleFiles.file.z );
				remaining = pos + offset;
			} else {
				remaining = offset;
			}
		} else if ( origin == FS_SEEK_END ) {
			if ( FS_filelength( f ) + offset < pos ) {
				unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
				unzOpenCurrentFile( fsh[f].handleFiles.file.z );
				remaining = FS_filelength( f ) + offset;
			} else {
				remaining = FS_filelength( f ) + offset - pos;
			}
		} else if ( origin == FS_SEEK_SET ) {
			if ( offset < pos ) {
				unzSetCurrentFileInfoPosition( fsh[f].handleFiles.file.z, fsh[f].zipFilePos );
				unzOpenCurrentFile( fsh[f].handleFiles.file.z );
				remaining = offset;
			} else {
				remaining = offset - pos;
			}
		} else {
			return -1;
		}

		while ( remaining ) {
			if ( remaining < (int)sizeof( buffer ) ) {
				read = FS_Read( buffer, remaining, f );
				remaining = 0;
			} else {
				read = FS_Read( buffer, sizeof( buffer ), f );
				remaining -= sizeof( buffer );
			}
			if ( !read ) {
				return -1;
			}
		}
		return 0;
	} else {
		FILE *file;

		file = FS_FileForHandle( f );
		switch ( origin ) {
		case FS_SEEK_CUR:
			_origin = SEEK_CUR;
			break;
		case FS_SEEK_END:
			_origin = SEEK_END;
			break;
		case FS_SEEK_SET:
			_origin = SEEK_SET;
			break;
		default:
			return 0;
		}
		return fseek( file, offset, _origin );
	}
}

int FS_ReadFile( const char *qpath, void **buffer ) {
	extern fileHandle_t com_journalFile;
	fileHandle_t h;
	byte *buf;
	int len;
	qboolean isConfig;

	if ( !qpath || !qpath[0] ) {
		Com_Error( ERR_FATAL, "\x15" "FS_ReadFile with empty name\n" );
	}

	buf = NULL;

	if ( strstr( qpath, ".cfg" ) ) {
		isConfig = qtrue;
		if ( com_journal && com_journal->integer == 2 ) {
			Com_DPrintf( "Loading %s from journal file.\n", qpath );
			if ( FS_Read( &len, sizeof( len ), com_journalFile ) != sizeof( len ) ) {
				if ( buffer ) {
					*buffer = NULL;
				}
				return -1;
			}
			if ( !len ) {
				if ( buffer == NULL ) {
					return 1;
				}
				*buffer = NULL;
				return -1;
			}
			if ( buffer == NULL ) {
				return len;
			}
			buf = Hunk_AllocateTempMemoryInternal( len + 1 );
			*buffer = buf;
			if ( FS_Read( buf, len, com_journalFile ) != len ) {
				Com_Error( ERR_FATAL, "EXE_ERR_JOURNAL_FILE_READ" );
			}
			fs_loadStack++;
			buf[len] = 0;
			return len;
		}
	} else {
		isConfig = qfalse;
	}

	len = FS_FOpenFileRead( qpath, &h, qfalse );
	if ( !h ) {
		if ( buffer ) {
			*buffer = NULL;
		}
		if ( isConfig && com_journal && com_journal->integer == 1 ) {
			Com_DPrintf( "Writing zero for %s to journal file.\n", qpath );
			len = 0;
			FS_Write( &len, sizeof( len ), com_journalFile );
			fflush( fsh[com_journalFile].handleFiles.file.o );
		}
		return -1;
	}

	if ( !buffer ) {
		if ( isConfig && com_journal && com_journal->integer == 1 ) {
			Com_DPrintf( "Writing len for %s to journal file.\n", qpath );
			FS_Write( &len, sizeof( len ), com_journalFile );
			FS_Flush( com_journalFile );
		}
		FS_FCloseFile( h );
		return len;
	}

	fs_loadStack++;
	buf = Hunk_AllocateTempMemoryInternal( len + 1 );
	*buffer = buf;
	FS_Read( buf, len, h );
	buf[len] = 0;
	FS_FCloseFile( h );

	if ( isConfig && com_journal && com_journal->integer == 1 ) {
		Com_DPrintf( "Writing %s to journal file.\n", qpath );
		FS_Write( &len, sizeof( len ), com_journalFile );
		FS_Write( buf, len, com_journalFile );
		FS_Flush( com_journalFile );
	}
	return len;
}

void FS_ResetFiles( void ) {
	fs_loadStack = 0;
}

void FS_FreeFile( void *buffer ) {
	if ( !buffer ) {
		Com_Error( ERR_FATAL, "\x15" "FS_FreeFile( NULL )" );
	}
	fs_loadStack--;

	Hunk_FreeTempMemory( buffer );
}

void FS_WriteFile( const char *qpath, const void *buffer, int size ) {
	fileHandle_t f;

	if ( !qpath || !buffer ) {
		Com_Error( ERR_FATAL, "\x15" "FS_WriteFile: NULL parameter" );
	}

	f = FS_FOpenFileWrite( qpath );
	if ( !f ) {
		Com_Printf( "Failed to open %s\n", qpath );
		return;
	}

	FS_Write( buffer, size, f );
	FS_FCloseFile( f );
}

typedef struct {
	unsigned long number_entry;
	unsigned long size_comment;
} unz_global_info;

unzFile  unzOpen( const char *path );
int      unzGetGlobalInfo( unzFile file, unz_global_info *pglobal_info );
int      unzGoToFirstFile( unzFile file );
int      unzGoToNextFile( unzFile file );
int      unzGetCurrentFileInfoPosition( unzFile file, unsigned long *pos );

pack_t *FS_LoadZipFile( char *zipfile, const char *basename ) {
	fileInPack_t    *buildBuffer;
	pack_t          *pack;
	unzFile         uf;
	int             err;
	unz_global_info gi;
	char            filename_inzip[MAX_ZPATH];
	unz_file_info   file_info;
	int             i, len;
	long            hash;
	int             fs_numHeaderLongs;
	int             *fs_headerLongs;
	char            *namePtr;

	fs_numHeaderLongs = 0;

	uf = unzOpen( zipfile );
	err = unzGetGlobalInfo( uf, &gi );

	if ( err != 0 ) {
		return NULL;
	}

	fs_packFiles += gi.number_entry;

	len = 0;
	unzGoToFirstFile( uf );
	for ( i = 0; i < gi.number_entry; i++ ) {
		err = unzGetCurrentFileInfo( NULL, 0, 0, uf, &file_info, filename_inzip, sizeof( filename_inzip ), NULL );
		if ( err != 0 ) {
			break;
		}
		len += strlen( filename_inzip ) + 1;
		unzGoToNextFile( uf );
	}

	buildBuffer = Z_MallocInternal( ( gi.number_entry * sizeof( fileInPack_t ) ) + len );
	namePtr = ( (char *) buildBuffer ) + gi.number_entry * sizeof( fileInPack_t );
	fs_headerLongs = Z_MallocInternal( gi.number_entry * sizeof( int ) );

	// get the hash table size from the number of files in the zip
	// because lots of custom pk3 files have less than 32 or 64 files
	for ( i = 1; i <= MAX_FILEHASH_SIZE; i <<= 1 ) {
		if ( i > gi.number_entry ) {
			break;
		}
	}

	pack = Z_MallocInternal( sizeof( pack_t ) + i * sizeof( fileInPack_t * ) );
	pack->hashSize = i;
	pack->hashTable = ( fileInPack_t ** )( ( (char *) pack ) + sizeof( pack_t ) );
	for ( i = 0; i < pack->hashSize; i++ ) {
		pack->hashTable[i] = NULL;
	}

	Q_strncpyz( pack->pakFilename, zipfile, sizeof( pack->pakFilename ) );
	Q_strncpyz( pack->pakBasename, basename, sizeof( pack->pakBasename ) );

	// strip .pk3 if needed
	if ( strlen( pack->pakBasename ) > 4 && !Q_stricmp( pack->pakBasename + strlen( pack->pakBasename ) - 4, ".pk3" ) ) {
		pack->pakBasename[strlen( pack->pakBasename ) - 4] = 0;
	}

	pack->handle = uf;
	pack->numfiles = gi.number_entry;
	unzGoToFirstFile( uf );

	for ( i = 0; i < gi.number_entry; i++ ) {
		int k;

		err = unzGetCurrentFileInfo( NULL, 0, 0, uf, &file_info, filename_inzip, sizeof( filename_inzip ), NULL );
		if ( err != 0 ) {
			break;
		}
		if ( file_info.uncompressed_size > 0 ) {
			fs_headerLongs[fs_numHeaderLongs++] = LittleLong( file_info.crc );
		}
		Q_strlwr( filename_inzip );
		hash = FS_HashFileName( filename_inzip, pack->hashSize );
		buildBuffer[i].name = namePtr;
		strcpy( namePtr, filename_inzip );
		for ( k = strlen( namePtr ) - 1; k >= 0; k-- ) {
			if ( namePtr[k] == '/' || namePtr[k] == '\\' ) {
				break;
			}
		}
		buildBuffer[i].basename = namePtr + k + 1;
		namePtr += strlen( filename_inzip ) + 1;
		// store the file position in the zip
		unzGetCurrentFileInfoPosition( uf, (unsigned long *) &buildBuffer[i].pos );
		//
		buildBuffer[i].next = pack->hashTable[hash];
		pack->hashTable[hash] = &buildBuffer[i];
		unzGoToNextFile( uf );
	}

	pack->checksum = Com_BlockChecksum( fs_headerLongs, 4 * fs_numHeaderLongs );
	pack->pure_checksum = Com_BlockChecksumKey( fs_headerLongs, 4 * fs_numHeaderLongs, LittleLong( fs_checksumFeed ) );
	pack->checksum = LittleLong( pack->checksum );
	pack->pure_checksum = LittleLong( pack->pure_checksum );

	Z_FreeInternal( fs_headerLongs );

	pack->buildBuffer = buildBuffer;
	return pack;
}

int FS_ReturnPath( const char *zname, char *zpath, int *depth ) {
	int len, at, newdep;

	newdep = 0;
	zpath[0] = 0;
	len = 0;
	at = 0;

	while ( zname[at] != 0 ) {
		if ( zname[at] == '/' || zname[at] == '\\' ) {
			len = at;
			newdep++;
		}
		at++;
	}
	strcpy( zpath, zname );
	zpath[len] = 0;
	if ( len + 1 == at ) {
		newdep--;
	}
	*depth = newdep;

	return len;
}

static int FS_AddFileToList( char *name, char *list[MAX_FOUND_FILES], int nfiles ) {
	int i;

	if ( nfiles == MAX_FOUND_FILES - 1 ) {
		return nfiles;
	}
	for ( i = 0 ; i < nfiles ; i++ ) {
		if ( !Q_stricmp( name, list[i] ) ) {
			return nfiles;
		}
	}
	list[nfiles] = CopyStringInternal( name );
	nfiles++;
	return nfiles;
}

char **FS_ListFilteredFiles( const char *path, const char *extension, char *filter, int *numfiles ) {
	int nfiles;
	char        **listCopy;
	char        *list[MAX_FOUND_FILES];
	searchpath_t *search;
	int i;
	int pathLength;
	int extensionLength;
	int length, pathDepth, temp;
	qboolean wantSubs;
	pack_t      *pak;
	fileInPack_t *buildBuffer;
	char zpath[MAX_ZPATH];
	/* 64 bytes, filled by an unbounded strcpy that runs on into the buffer
	 * beside it; newer compilers lay the frame out differently, so they get
	 * room for any pak name */
#if _MSC_VER > 1300
	char dirName[MAX_ZPATH];
#else
	char dirName[64];
#endif

	if ( !path ) {
		*numfiles = 0;
		return NULL;
	}
	if ( !extension ) {
		extension = "";
	}
	if ( *path == '/' || *path == '\\' ) {
		path++;
	}

	wantSubs = Q_stricmp( extension, "/" ) == 0;

	pathLength = strlen( path );
	if ( pathLength ) {
		if ( path[pathLength - 1] == '\\' || path[pathLength - 1] == '/' ) {
			pathLength--;
		}
	}
	extensionLength = strlen( extension );
	nfiles = 0;
	FS_ReturnPath( path, zpath, &pathDepth );
	if ( *path ) {
		pathDepth++;
	}

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !FS_UseSearchPath( search ) ) {
			continue;
		}

		if ( search->pack ) {
			pak = search->pack;
#ifdef SINGLEPLAYER
			if ( !FS_PakIsPure( pak ) )
#else
			if ( !search->localized && !FS_PakIsPure( pak ) )
#endif
			{
				continue;
			}
			buildBuffer = pak->buildBuffer;
			for ( i = 0 ; i < pak->numfiles ; i++ ) {
				char    *name;
				int zpathLen, depth;

				name = buildBuffer[i].name;

				if ( filter ) {
					if ( !Com_FilterPath( filter, name, qfalse ) ) {
						continue;
					}
					nfiles = FS_AddFileToList( name, list, nfiles );
				} else {
					zpathLen = FS_ReturnPath( name, zpath, &depth );

					if ( depth != pathDepth || pathLength > zpathLen ) {
						continue;
					}
					if ( pathLength > 0 && name[pathLength] != '/' ) {
						continue;
					}
					if ( Q_stricmpn( name, path, pathLength ) ) {
						continue;
					}

					length = strlen( name );
					if ( length < extensionLength ) {
						continue;
					}
					if ( Q_stricmp( &name[length - extensionLength], extension ) ) {
						continue;
					}
					temp = pathLength;
					if ( pathLength ) {
						temp++;
					}
					if ( wantSubs ) {
						strcpy( dirName, &name[temp] );
						/* an empty name would store to dirName[-1] */
#if _MSC_VER > 1300
						if ( dirName[0] )
#endif
						dirName[strlen( dirName ) - 1] = 0;
						nfiles = FS_AddFileToList( dirName, list, nfiles );
					} else {
						nfiles = FS_AddFileToList( &name[temp], list, nfiles );
					}
				}
			}
		} else if ( search->dir ) {
			char netpath[MAX_OSPATH];
			int numSysFiles;
			char    **sysFiles;
			char    *name;

			if ( ( fs_restrict->integer || fs_numServerPaks )
				 && Q_stricmp( extension, "svg" ) ) {
				continue;
			}

			FS_BuildOSPath( search->dir->path, search->dir->gamedir, path, netpath );
			sysFiles = Sys_ListFiles( netpath, extension, filter, &numSysFiles, wantSubs );
			for ( i = 0 ; i < numSysFiles ; i++ ) {
				name = sysFiles[i];
				nfiles = FS_AddFileToList( name, list, nfiles );
			}
			Sys_FreeFileList( sysFiles );
		}
	}

	*numfiles = nfiles;

	if ( !nfiles ) {
		return NULL;
	}

	listCopy = Z_MallocInternal( ( nfiles + 1 ) * sizeof( *listCopy ) );
	for ( i = 0 ; i < nfiles ; i++ ) {
		listCopy[i] = list[i];
	}
	listCopy[i] = NULL;

	return listCopy;
}

char **FS_ListFiles( const char *path, const char *extension, int *numfiles ) {
	return FS_ListFilteredFiles( path, extension, NULL, numfiles );
}

void FS_FreeFileList( char **list ) {
	int i;

	if ( !list ) {
		return;
	}

	for ( i = 0 ; list[i] ; i++ ) {
		Z_FreeInternal( list[i] );
	}
	Z_FreeInternal( list );
}

int FS_GetFileList( const char *path, const char *extension, char *listbuf, int bufsize ) {
	int nFiles, i, nTotal, nLen;
	char        **pFiles;

	*listbuf = 0;
	nFiles = 0;
	nTotal = 0;

	if ( Q_stricmp( path, "$modlist" ) == 0 ) {
		return FS_GetModList( listbuf, bufsize );
	}

	pFiles = FS_ListFiles( path, extension, &nFiles );

	for ( i = 0 ; i < nFiles ; i++ ) {
		nLen = strlen( pFiles[i] ) + 1;
		if ( nTotal + nLen + 1 < bufsize ) {
			strcpy( listbuf, pFiles[i] );
			listbuf += nLen;
			nTotal += nLen;
		} else {
			nFiles = i;
			break;
		}
	}

	FS_FreeFileList( pFiles );

	return nFiles;
}

void FS_ConvertPath( char *s ) {
	while ( *s ) {
		if ( *s == '\\' || *s == ':' ) {
			*s = '/';
		}
		s++;
	}
}

int FS_PathCmp( const char *s1, const char *s2 ) {
	int c1, c2;

	do {
		c1 = *s1++;
		c2 = *s2++;

		if ( Q_islower( c1 ) ) {
			c1 -= ( 'a' - 'A' );
		}
		if ( Q_islower( c2 ) ) {
			c2 -= ( 'a' - 'A' );
		}

		if ( c1 == '\\' || c1 == ':' ) {
			c1 = '/';
		}
		if ( c2 == '\\' || c2 == ':' ) {
			c2 = '/';
		}

		if ( c1 < c2 ) {
			return -1;
		}
		if ( c1 > c2 ) {
			return 1;
		}
	} while ( c1 );

	return 0;
}

void FS_SortFileList( char **filelist, int numfiles ) {
	char **sortedlist;
	int i, j;

	sortedlist = Z_MallocInternal( ( numfiles + 1 ) * sizeof( *sortedlist ) );
	sortedlist[0] = NULL;

	for ( i = 0 ; i < numfiles ; i++ ) {
		for ( j = 0 ; j < i ; j++ ) {
			if ( FS_PathCmp( filelist[i], sortedlist[j] ) < 0 ) {
				break;
			}
		}
		{
			int k;
			for ( k = i ; k > j ; k-- ) {
				sortedlist[k] = sortedlist[k - 1];
			}
		}
		sortedlist[j] = filelist[i];
	}

	Com_Memcpy( filelist, sortedlist, numfiles * sizeof( *filelist ) );
	Z_FreeInternal( sortedlist );
}

void FS_DisplayPath( qboolean showAll ) {
	searchpath_t *s;
	int i;

	Com_Printf( "Current language: %s\n", SEH_GetLanguageName( SEH_GetCurrentLanguage() ) );
	if ( fs_ignoreLozalized->integer ) {
		Com_Printf( "    localized assets are being ignored\n" );
	}

	Com_Printf( "Current search path:\n" );
	for ( s = fs_searchpaths ; s ; s = s->next ) {
		if ( showAll && !FS_UseSearchPath( s ) ) {
			continue;
		}

		if ( s->pack ) {
			Com_Printf( "%s (%i files)\n", s->pack->pakFilename, s->pack->numfiles );
			if ( s->localized ) {
				Com_Printf( "    localized assets pak file for %s\n", SEH_GetLanguageName( s->language ) );
			}
			if ( fs_numServerPaks ) {
				if ( !FS_PakIsPure( s->pack ) ) {
					Com_Printf( "    not on the pure list\n" );
				} else {
					Com_Printf( "    on the pure list\n" );
				}
			}
		} else {
			Com_Printf( "%s/%s\n", s->dir->path, s->dir->gamedir );
			if ( s->localized ) {
				Com_Printf( "    localized assets game folder for %s\n", SEH_GetLanguageName( s->language ) );
			}
		}
	}

	Com_Printf( "\nFile Handles:\n" );
	for ( i = 1 ; i < MAX_FILE_HANDLES ; i++ ) {
		if ( fsh[i].handleFiles.file.o ) {
			Com_Printf( "handle %i: %s\n", i, fsh[i].name );
		}
	}
}

void FS_FullPath_f( void ) {
	FS_DisplayPath( qfalse );
}

void FS_Path_f( void ) {
	FS_DisplayPath( qtrue );
}

char *PakFileLanguage( const char *pakName ) {
	static char buffers[FS_LANGUAGE_BUFFERS][FS_LANGUAGE_BUFFER_SIZE];
	static int index;
	int i;

	index ^= 1;

	if ( strlen( pakName ) < 10 ) {
		buffers[index][0] = 0;
	} else {
		memset( buffers[index], 0, FS_LANGUAGE_BUFFER_SIZE );
		for ( i = 10 ; i < FS_LANGUAGE_BUFFER_SIZE ; i++ ) {
			if ( !pakName[i] ) {
				break;
			}
			if ( !isalpha( pakName[i] ) ) {
				break;
			}
			buffers[index][i - 10] = pakName[i];
		}
	}
	return buffers[index];
}

int paksort( const void *a, const void *b ) {
	char        *aa, *bb;
	char        *langA, *langB;

	aa = *(char **)a;
	bb = *(char **)b;

	if ( Q_strncmp( aa, "          ", 10 ) ) {
		return FS_PathCmp( aa, bb );
	}
	if ( Q_strncmp( bb, "          ", 10 ) ) {
		return FS_PathCmp( aa, bb );
	}

	langA = PakFileLanguage( aa );
	langB = PakFileLanguage( bb );

	if ( !Q_stricmp( langA, "english" ) ) {
		if ( !Q_stricmp( langB, "english" ) ) {
			return FS_PathCmp( aa, bb );
		}
		return -1;
	}

	if ( !Q_stricmp( langB, "english" ) ) {
		return 1;
	}

	return FS_PathCmp( aa, bb );
}

void FS_AddSearchPath( searchpath_t *sp ) {
	searchpath_t *s;

	if ( sp->localized && fs_searchpaths ) {
		s = fs_searchpaths;
		while ( s->next ) {
			if ( s->next->localized ) {
				break;
			}
			s = s->next;
		}
		sp->next = s->next;
		s->next = sp;
	} else {
		sp->next = fs_searchpaths;
		fs_searchpaths = sp;
	}
}

/* set once the "Supported languages are:" list has been printed for a
 * localized pak with a bad language name */
static int fs_listedLanguages;

#ifdef SINGLEPLAYER
void FS_AddPakFilesForGameDirectory( const char *path, const char *dir, qboolean localized, int language )
#else
void FS_AddPakFilesForGameDirectory( const char *path, const char *dir )
#endif
{
	char pakfile[MAX_OSPATH];
	char        **pakfiles;
	char        *sorted[1024];
	int numfiles;
	int i, j;
	searchpath_t *search;
	pack_t      *pak;

	FS_BuildOSPath( path, dir, "", pakfile );
	/* strip the trailing slash */
	pakfile[strlen( pakfile ) - 1] = 0;

	pakfiles = Sys_ListFiles( pakfile, ".pk3", NULL, &numfiles, qfalse );

	if ( numfiles > 1024 ) {
		Com_Printf( "WARNING: Exceeded max number of pak files in %s/%s (%1/%1)\n", path, dir, numfiles, 1024 );
		numfiles = 1024;
	}

	/* the prefixes are changed for the sort, and put back below */
	for ( i = 0 ; i < numfiles ; i++ ) {
		sorted[i] = pakfiles[i];
#ifdef SINGLEPLAYER
		if ( !Q_strncmp( sorted[i], GAME_PAK_PREFIX, 3 ) ) {
			memcpy( sorted[i], "zz", 2 );
		}
#endif
		if ( !Q_strncmp( sorted[i], "localized_", 10 ) ) {
			memcpy( sorted[i], "          ", 10 );
		}
	}

	qsort( sorted, numfiles, sizeof( char * ), paksort );

	for ( i = 0 ; i < numfiles ; i++ ) {
		int localized;
		int language;
		char        *lang;
#ifdef SINGLEPLAYER
		if ( !Q_strncmp( sorted[i], OTHER_PAK_PREFIX, 3 ) ) {
			continue;
		}
		if ( !Q_strncmp( sorted[i], "zz_", 3 ) ) {
			char *s = sorted[i];
			strncpy( s, GAME_PAK_PREFIX, 1 );
			s[1] = 0;
			sorted[i][2] = '_';
		}
#endif

		if ( !Q_strncmp( sorted[i], "          ", 10 ) ) {
			memcpy( sorted[i], "localized_", 10 );
			localized = 1;
			lang = PakFileLanguage( sorted[i] );
			if ( !lang[0] ) {
				/* no language: the pak is not loaded */
				Com_Printf( "WARNING: Localized assets pak file %s/%s/%s has invalid name "
							"(no language specified). Proper naming convention is: "
							"localized_[language]_pak#.pk3\n", path, dir, sorted[i] );
				continue;
			}
			if ( !SEH_GetLanguageIndexForName( lang, &language ) ) {
				/* unknown language: the pak is not loaded; the first time,
				 * the supported names are listed too */
				Com_Printf( "WARNING: Localized assets pak file %s/%s/%s has invalid name "
							"(bad language name specified). Proper naming convention is: "
							"localized_[language]_pak#.pk3\n", path, dir, sorted[i] );
				if ( !fs_listedLanguages ) {
					Com_Printf( "Supported languages are:\n" );
					for ( j = 0 ; j < NUM_LANGUAGES ; j++ ) {
						Com_Printf( "    %s\n", SEH_GetLanguageName( j ) );
					}
					fs_listedLanguages = 1;
				}
				continue;
			}
		} else {
			localized = 0;
			language = 0;
		}

		FS_BuildOSPath( path, dir, sorted[i], pakfile );
		pak = FS_LoadZipFile( pakfile, sorted[i] );
		if ( !pak ) {
			continue;
		}
		strcpy( pak->pakGamename, dir );

		search = Z_MallocInternal( sizeof( searchpath_t ) );
		search->pack = pak;
		search->localized = localized;
		search->language = language;
		FS_AddSearchPath( search );
	}

	Sys_FreeFileList( pakfiles );
}

void FS_AddGameDirectory( const char *path, const char *gameName, qboolean localized, int language ) {
	searchpath_t *sp;
	searchpath_t *search;
	directory_t *d;
	char folder[64];
	char fs_path[MAX_OSPATH];

	if ( localized ) {
		Com_sprintf( folder, sizeof( folder ), "%s_%s",
					 gameName, SEH_GetLanguageName( language ) );
	} else {
		Q_strncpyz( folder, gameName, sizeof( folder ) );
	}

	for ( sp = fs_searchpaths ; sp ; sp = sp->next ) {
		if ( sp->dir && !Q_stricmp( sp->dir->path, path ) && !Q_stricmp( sp->dir->gamedir, folder ) ) {
			if ( sp->localized != localized ) {
				Com_Printf( "WARNING: game folder %s/%s added as both localized & non-localized. "
							"Using folder as %s\n",
							path, folder, sp->localized ? "localized" : "non-localized" );
			}
			if ( sp->localized && sp->language != language ) {
				Com_Printf( "WARNING: game golder %s/%s re-added as localized folder with "
							"different language\n" );
			}
			return;
		}
	}

	if ( localized ) {
		FS_BuildOSPath( path, folder, "", fs_path );
		/* strip the trailing slash */
		fs_path[strlen( fs_path ) - 1] = 0;
		if ( !Sys_DirectoryHasContents( fs_path ) ) {
			return;
		}
	} else {
		Q_strncpyz( fs_gamedir, folder, sizeof( fs_gamedir ) );
	}

	search = Z_MallocInternal( sizeof( searchpath_t ) );
	d = Z_MallocInternal( sizeof( directory_t ) );
	search->dir = d;
	Q_strncpyz( search->dir->path, path, sizeof( search->dir->path ) );
	Q_strncpyz( search->dir->gamedir, folder, sizeof( search->dir->gamedir ) );

	search->localized = localized;
	search->language = language;

	FS_AddSearchPath( search );

#ifdef SINGLEPLAYER
	FS_AddPakFilesForGameDirectory( path, folder, localized, language );
#else
	FS_AddPakFilesForGameDirectory( path, folder );
#endif
}

void FS_AddLocalizedGameDirectory( const char *path, const char *gameName ) {
	int i;

#ifdef SINGLEPLAYER
	FS_AddGameDirectory( path, gameName, qfalse, 0 );
#endif
	for ( i = NUM_LANGUAGES - 1 ; i >= 0 ; i-- ) {
		FS_AddGameDirectory( path, gameName, qtrue, i );
	}
#ifndef SINGLEPLAYER
	FS_AddGameDirectory( path, gameName, qfalse, 0 );
#endif
}

/*
=================
FS_AddNonPackFileDirectory_Internal

Builds the list of the files in <path>/<gamedir>/<dir>, for FS_GetDataForFile
=================
*/
void FS_AddNonPackFileDirectory_Internal( const char *path, const char *gamedir,
										  const char *dir, const char *ext ) {
	char              gamePath[MAX_OSPATH];
	char              fs_path[MAX_OSPATH];
	char            **files;
	char             *names;
	char             *p;
	char             *name;
	int               numFiles;
	int               namesLen;
	int               hashSize;
	int               i;
	long              hash;
	fs_dirFileList_t *list;
	fs_dirFile_t     *buf;
	fs_dirFile_t     *e;
	MSG               msg;

	sprintf( gamePath, "%s/%s", gamedir, dir );
	FS_BuildOSPath( path, gamePath, "", fs_path );
	/* strip the trailing slash */
	fs_path[strlen( fs_path ) - 1] = 0;

	files = Sys_ListFiles( fs_path, ext, NULL, &numFiles, qfalse );

	namesLen = 0;
	for ( i = 0 ; i < numFiles ; i++ ) {
		namesLen += strlen( files[i] ) + 1;
	}

	for ( i = 1 ; i <= 1024 ; i <<= 1 ) {
		if ( i > numFiles ) {
			break;
		}
	}

	list = Z_MallocInternal( sizeof( fs_dirFileList_t ) + i * sizeof( fs_dirFile_t * ) );
	list->hashTable = (fs_dirFile_t **)( list + 1 );
	list->hashSize = i;
	for ( i = 0 ; i < list->hashSize ; i++ ) {
		list->hashTable[i] = NULL;
	}

	Q_strncpyz( list->dir, dir, sizeof( list->dir ) );
	list->next = fs_nonpackfilelist;
	fs_nonpackfilelist = list;
	list->numFiles = numFiles;

	/* the files, then their names */
	buf = Z_MallocInternal( numFiles * sizeof( fs_dirFile_t ) + namesLen );

	names = (char *)( buf + numFiles );
	e = buf;
	for ( i = 0 ; i < numFiles ; i++, e++ ) {
		name = files[i];
		for ( p = name ; *p ; p++ ) {
			*p = tolower( *p );
		}

		hash = FS_HashFileName( name, list->hashSize );
		e->name = names;
		strcpy( names, name );
		names += strlen( name ) + 1;
		e->next = list->hashTable[hash];
		e->data = NULL;
		e->clearCallback = NULL;
		list->hashTable[hash] = e;
	}
	list->buildBuffer = buf;

	Sys_FreeFileList( files );

	if ( PeekMessageA( &msg, NULL, WM_POWERBROADCAST, WM_POWERBROADCAST, PM_NOREMOVE ) ) {
		if ( GetMessageA( &msg, NULL, WM_POWERBROADCAST, WM_POWERBROADCAST ) > 0 ) {
			TranslateMessage( &msg );
			DispatchMessageA( &msg );
		}
	}
	SetThreadExecutionState( ES_DISPLAY_REQUIRED );
}

void FS_AddNonPackFileDirectory( const char *dir, const char *ext ) {
	searchpath_t *search;

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( search->pack ) {
			continue;
		}
		FS_AddNonPackFileDirectory_Internal( search->dir->path, search->dir->gamedir,
											 dir, ext );
	}
}

fileData_t *FS_GetDataForFile( const char *dir, const char *name, const char *ext ) {
	char              filename[1024];
	searchpath_t     *search;
	fileInPack_t     *pakFile;
	fs_dirFileList_t *list;
	fs_dirFile_t     *entry;
	long              hash;

	sprintf( filename, "%s/%s%s", dir, name, ext );

	for ( search = fs_memorysearchpaths ; search ; search = search->next ) {
		if ( !FS_UseSearchPath( search ) ) {
			continue;
		}
		if ( !search->pack ) {
			continue;
		}

		hash = FS_HashFileName( filename, search->pack->hashSize );
		for ( pakFile = search->pack->hashTable[hash] ; pakFile ; pakFile = pakFile->next ) {
			if ( !FS_FilenameCompare( pakFile->name, filename ) ) {
				return (fileData_t *)&pakFile->basename;
			}
		}
	}

	sprintf( filename, "%s%s", name, ext );

	for ( list = fs_memorynonpackfilelist ; list ; list = list->next ) {
		if ( _stricmp( list->dir, dir ) ) {
			continue;
		}

		hash = FS_HashFileName( filename, list->hashSize );
		for ( entry = list->hashTable[hash] ; entry ; entry = entry->next ) {
			if ( !FS_FilenameCompare( entry->name, filename ) ) {
				return (fileData_t *)entry;
			}
		}
	}

	return NULL;
}

void FS_ClearDataForFiles( void *lowEnd, void *highEnd ) {
	searchpath_t     *search;
	fileInPack_t     *pakFile;
	fs_dirFileList_t *list;
	fs_dirFile_t     *entry;
	fileData_t       *fd;
	int i;

	for ( search = fs_memorysearchpaths ; search ; search = search->next ) {
		if ( !search->pack ) {
			continue;
		}
		for ( i = 0 ; i < search->pack->hashSize ; i++ ) {
			for ( pakFile = search->pack->hashTable[i] ; pakFile ; pakFile = pakFile->next ) {
				if ( (unsigned char *)pakFile->payload < (unsigned char *)lowEnd ||
					 (unsigned char *)pakFile->payload >= (unsigned char *)highEnd ) {
					continue;
				}
				/* basename, payload and clearCallback are a fileData_t */
				fd = (fileData_t *)&pakFile->basename;
				if ( pakFile->clearCallback ) {
					pakFile->clearCallback( fd );
					pakFile->clearCallback = NULL;
				}
				pakFile->payload = NULL;
			}
		}
	}

	for ( list = fs_memorynonpackfilelist ; list ; list = list->next ) {
		for ( i = 0 ; i < list->hashSize ; i++ ) {
			for ( entry = list->hashTable[i] ; entry ; entry = entry->next ) {
				if ( (unsigned char *)entry->data < (unsigned char *)lowEnd ||
					 (unsigned char *)entry->data >= (unsigned char *)highEnd ) {
					continue;
				}
				if ( entry->clearCallback ) {
					entry->clearCallback( (fileData_t *)entry );
					entry->clearCallback = NULL;
				}
				entry->data = NULL;
			}
		}
	}
}

static void FS_ShutdownSearchPaths( searchpath_t *paths ) {
	searchpath_t *p, *next;

	for ( p = paths ; p ; p = next ) {
		next = p->next;

		if ( p->pack ) {
			unzClose( p->pack->handle );
			Z_FreeInternal( p->pack->buildBuffer );
			Z_FreeInternal( p->pack );
		}
		if ( p->dir ) {
			Z_FreeInternal( p->dir );
		}
		Z_FreeInternal( p );
	}
}

static void FS_ShutdownFileLists( fs_dirFileList_t *lists ) {
	fs_dirFileList_t *next;

	while ( lists ) {
		next = lists->next;
		Z_FreeInternal( lists->buildBuffer );
		Z_FreeInternal( lists );
		lists = next;
	}
}

void FS_ClearMemory( void ) {
	if ( fs_memorysearchpaths != fs_searchpaths ) {
		FS_ShutdownSearchPaths( fs_memorysearchpaths );
		fs_memorysearchpaths = fs_searchpaths;
	}
	if ( fs_memorynonpackfilelist != fs_nonpackfilelist ) {
		FS_ShutdownFileLists( fs_memorynonpackfilelist );
		fs_memorynonpackfilelist = fs_nonpackfilelist;
	}
}

void FS_ShutdownServerPakNames( void ) {
	int i;

	for ( i = 0 ; i < fs_numServerPaks ; i++ ) {
		if ( fs_serverPakNames[i] ) {
			Z_FreeInternal( fs_serverPakNames[i] );
		}
		fs_serverPakNames[i] = NULL;
	}
	fs_numServerPaks = 0;
}

void FS_ShutdownServerReferencedPaks( void ) {
	int i;

	for ( i = 0 ; i < fs_numServerReferencedPaks ; i++ ) {
		if ( fs_serverReferencedPakNames[i] ) {
			Z_FreeInternal( fs_serverReferencedPakNames[i] );
		}
		fs_serverReferencedPakNames[i] = NULL;
	}
	fs_numServerReferencedPaks = 0;
}

void FS_Shutdown( qboolean closemfp ) {
	extern void MSS_StopSounds( int flags );
	int i;

	MSS_StopSounds( 8 );
	SEH_Shutdown_StringEd();

	for ( i = 1 ; i < MAX_FILE_HANDLES ; i++ ) {
		if ( fsh[i].fileSize ) {
			FS_FCloseFile( i );
		}
	}

	if ( closemfp ) {
		FS_ShutdownSearchPaths( fs_searchpaths );
		FS_ShutdownFileLists( fs_nonpackfilelist );
		fs_memorysearchpaths = NULL;
		fs_memorynonpackfilelist = NULL;
	} else {
		if ( fs_memorysearchpaths != fs_searchpaths ) {
			FS_ShutdownSearchPaths( fs_searchpaths );
		}
		if ( fs_memorynonpackfilelist != fs_nonpackfilelist ) {
			FS_ShutdownFileLists( fs_nonpackfilelist );
		}
	}

	fs_searchpaths  = NULL;
	fs_nonpackfilelist = NULL;

	Cmd_RemoveCommand( "path" );
	Cmd_RemoveCommand( "fullpath" );
	Cmd_RemoveCommand( "dir" );
	Cmd_RemoveCommand( "fdir" );
	Cmd_RemoveCommand( "touchFile" );
}

void FS_Startup( const char *gameName ) {
	Com_Printf( "----- FS_Startup -----\n" );

	fs_debug = Cvar_Get( "fs_debug", "0", 0 );
	fs_copyfiles = Cvar_Get( "fs_copyfiles", "0", CVAR_INIT );
	fs_cdpath = Cvar_Get( "fs_cdpath", Sys_DefaultCDPath(), CVAR_INIT );
	fs_basepath = Cvar_Get( "fs_basepath", Sys_DefaultInstallPath(), CVAR_INIT );
	fs_basegame = Cvar_Get( "fs_basegame", "", CVAR_INIT );
	{
		const char *homePath = Sys_DefaultHomePath();
		if ( !homePath || !homePath[0] ) {
			homePath = fs_basepath->string;
		}
		fs_homepath = Cvar_Get( "fs_homepath", (char *) homePath, CVAR_INIT );
	}
	fs_gamedirvar = Cvar_Get( "fs_game", "", CVAR_INIT | CVAR_SYSTEMINFO );
	fs_restrict = Cvar_Get( "fs_restrict", "", CVAR_INIT );

	fs_ignoreLozalized = Cvar_Get( "fs_ignoreLozalized", "0", CVAR_CHEAT | CVAR_LATCH );

	if ( fs_cdpath->string[0] ) {
		FS_AddLocalizedGameDirectory( fs_cdpath->string, gameName );
	}
	if ( fs_basepath->string[0] ) {
		FS_AddLocalizedGameDirectory( fs_basepath->string, gameName );
	}
	/* fs_homepath is somewhat particular to *nix systems, only add if relevant */
	if ( fs_basepath->string[0] && Q_stricmp( fs_homepath->string, fs_basepath->string ) ) {
		FS_AddLocalizedGameDirectory( fs_homepath->string, gameName );
	}

	if ( fs_basegame->string[0] && !Q_stricmp( gameName, BASEGAME )
		 && Q_stricmp( fs_basegame->string, gameName ) ) {
		if ( fs_cdpath->string[0] ) {
			FS_AddLocalizedGameDirectory( fs_cdpath->string, fs_basegame->string );
		}
		if ( fs_basepath->string[0] ) {
			FS_AddLocalizedGameDirectory( fs_basepath->string, fs_basegame->string );
		}
		if ( fs_homepath->string[0] && Q_stricmp( fs_homepath->string, fs_basepath->string ) ) {
			FS_AddLocalizedGameDirectory( fs_homepath->string, fs_basegame->string );
		}
	}

	if ( fs_gamedirvar->string[0] && !Q_stricmp( gameName, BASEGAME )
		 && Q_stricmp( fs_gamedirvar->string, gameName ) ) {
		if ( fs_cdpath->string[0] ) {
			FS_AddLocalizedGameDirectory( fs_cdpath->string, fs_gamedirvar->string );
		}
		if ( fs_basepath->string[0] ) {
			FS_AddLocalizedGameDirectory( fs_basepath->string, fs_gamedirvar->string );
		}
		if ( fs_homepath->string[0] && Q_stricmp( fs_homepath->string, fs_basepath->string ) ) {
			FS_AddLocalizedGameDirectory( fs_homepath->string, fs_gamedirvar->string );
		}
	}

	FS_AddNonPackFileDirectory( "xanim", "" );
	FS_AddNonPackFileDirectory( "xmodel", "" );
	FS_AddNonPackFileDirectory( "xmodelparts", "" );
	FS_AddNonPackFileDirectory( "xmodelsurfs", "" );
#ifdef SINGLEPLAYER
	FS_AddNonPackFileDirectory( "aitype", "" );
	FS_AddNonPackFileDirectory( "animscripts/traverse", "" );
#endif
	FS_AddNonPackFileDirectory( "weapons", "" );
	FS_AddNonPackFileDirectory( "animtrees", ".atr" );
#ifndef SINGLEPLAYER
	Com_ReadCDKey();
#endif

	FS_AddCommands();

	FS_Path_f();

	fs_gamedirvar->modified = qfalse;

	Com_Printf( "----------------------\n" );
	Com_Printf( "%d files in pk3 files\n", fs_packFiles );
}

void FS_ClearPakReferences( int flags ) {
	searchpath_t *search;

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !search->pack ) {
			continue;
		}
		( (unsigned char *)&search->pack->referenced )[2] = 0;
		( (unsigned char *)&search->pack->referenced )[1] = 0;

		if ( !flags ) {
			( (unsigned char *)&search->pack->referenced )[0] = 0;
			( (unsigned char *)&search->pack->referenced )[3] = 0;
		}
	}
}

void FS_InitFilesystem( void ) {
	Com_StartupVariable( "fs_cdpath" );
	Com_StartupVariable( "fs_basepath" );
	Com_StartupVariable( "fs_homepath" );
	Com_StartupVariable( "fs_game" );
	Com_StartupVariable( "fs_copyfiles" );
	Com_StartupVariable( "fs_restrict" );
	Com_StartupVariable( "fs_usewolf" );
	Com_StartupVariable( "cl_language" );

	SEH_InitLanguage();

	FS_Startup( BASEGAME );

	SEH_Init_StringEd();
	SEH_UpdateLanguageInfo();
	FS_SetRestrictions();

	if ( FS_ReadFile( DEFAULT_CONFIG, NULL ) <= 0 ) {
		Com_Error( ERR_FATAL, "Couldn't load %s.  Make sure Call of Duty is run from "
							  "the correct folder.", DEFAULT_CONFIG );
	}

	Q_strncpyz( lastValidBase, fs_basepath->string, sizeof( lastValidBase ) );
	Q_strncpyz( lastValidGame, fs_gamedirvar->string, sizeof( lastValidGame ) );
}

void FS_Restart( int checksumFeed ) {
	FS_Shutdown( qfalse );

	fs_checksumFeed = checksumFeed;
	FS_ClearPakReferences( 0 );

	FS_Startup( BASEGAME );

	SEH_Init_StringEd();
	SEH_UpdateLanguageInfo();
	FS_SetRestrictions();

	if ( FS_ReadFile( DEFAULT_CONFIG, NULL ) <= 0 ) {
		if ( lastValidBase[0] ) {
			FS_PureServerSetLoadedPaks( "", "" );
			Cvar_Set( "fs_basepath", lastValidBase );
			Cvar_Set( "fs_gamedirvar", lastValidGame );
			lastValidBase[0] = 0;
			lastValidGame[0] = 0;
			Cvar_Set( "fs_restrict", "0" );
			FS_Restart( checksumFeed );
			Com_Error( ERR_DROP, "Invalid game folder\n" );
		}
		Com_Error( ERR_FATAL, "Couldn't load %s.  Make sure Call of Duty is run from "
							  "the correct folder.", DEFAULT_CONFIG );
	}

	if ( Q_stricmp( fs_gamedirvar->string, lastValidGame ) ) {
		if ( !Com_SafeMode() ) {
			Cbuf_AddText( va( "exec %s\n", CONFIG_NAME ) );
		}
	}

	Q_strncpyz( lastValidBase, fs_basepath->string, sizeof( lastValidBase ) );
	Q_strncpyz( lastValidGame, fs_gamedirvar->string, sizeof( lastValidGame ) );
}

qboolean FS_ConditionalRestart( int checksumFeed ) {
	if ( com_sv_running->integer ) {
		return qfalse;
	}
	if ( !fs_gamedirvar->modified && checksumFeed == fs_checksumFeed ) {
		return qfalse;
	}
	FS_Restart( checksumFeed );
	return qtrue;
}

int FS_FOpenFileByMode( const char *qpath, fileHandle_t *f, fsMode_t mode ) {
	int r;
	qboolean sync;

	r = 6969;
	sync = qfalse;

	switch ( mode ) {
	case FS_READ:
		r = FS_FOpenFileRead( qpath, f, qtrue );
		break;
	case FS_WRITE:
		*f = FS_FOpenFileWrite( qpath );
		r = 0;
		if ( *f == 0 ) {
			r = -1;
		}
		break;
	case FS_APPEND_SYNC:
		sync = qtrue;
	case FS_APPEND:
		*f = FS_FOpenFileAppend( qpath );
		r = 0;
		if ( *f == 0 ) {
			r = -1;
		}
		break;
	default:
		Com_Error( ERR_FATAL, "\x15" "FSH_FOpenFile: bad mode" );
		break;
	}

	if ( !f ) {
		return r;
	}

	if ( *f ) {
		if ( FS_HandleInPak( *f ) ) {
			fsh[*f].baseOffset = unztell( fsh[*f].handleFiles.file.z );
		} else {
			fsh[*f].baseOffset = ftell( fsh[*f].handleFiles.file.o );
		}
		fsh[*f].fileSize = r;
		fsh[*f].streamed = qfalse;
	}

	fsh[*f].handleSync = sync;

	return r;
}

int FS_FTell( fileHandle_t f ) {
	int pos;

	if ( FS_HandleInPak( f ) ) {
		pos = unztell( fsh[f].handleFiles.file.z );
	} else {
		pos = ftell( fsh[f].handleFiles.file.o );
	}
	return pos;
}

void FS_Flush( fileHandle_t f ) {
	fflush( fsh[f].handleFiles.file.o );
}
#ifndef SINGLEPLAYER

/*
====================
FS_SwapLong
====================
*/
void FS_SwapLong( void ) {
}
#endif
