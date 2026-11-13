#include "qcommon.h"
#include "../universal/com_sndalias.h"
#include "../universal/files_local.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int FS_Read2( void *buffer, int len, fileHandle_t f ) {
	if ( !f ) {
		return 0;
	}
	if ( fsh[f].streamed ) {
		int r;
		fsh[f].streamed = qfalse;
		r = FS_Read( buffer, len, f );
		fsh[f].streamed = qtrue;
		return r;
	} else {
		return FS_Read( buffer, len, f );
	}
}

void FS_RemoveCommands( void ) {
	Cmd_RemoveCommand( "path" );
	Cmd_RemoveCommand( "dir" );
	Cmd_RemoveCommand( "fdir" );
	Cmd_RemoveCommand( "touchFile" );
}

void FS_AddCommands( void ) {
	Cmd_AddCommand( "path", FS_Path_f );
	Cmd_AddCommand( "fullpath", FS_FullPath_f );
	Cmd_AddCommand( "dir", FS_Dir_f );
	Cmd_AddCommand( "fdir", FS_NewDir_f );
	Cmd_AddCommand( "touchFile", FS_TouchFile_f );
}


void FS_Dir_f( void ) {
	char	*path;
	char	*extension;
	char	**dirnames;
	int		ndirs;
	int		i;

	if ( Cmd_Argc() < 2 || Cmd_Argc() > 3 ) {
		Com_Printf( "usage: dir <directory> [extension]\n" );
		return;
	}

	if ( Cmd_Argc() == 2 ) {
		path = Cmd_Argv( 1 );
		extension = "";
	} else {
		path = Cmd_Argv( 1 );
		extension = Cmd_Argv( 2 );
	}

	Com_Printf( "Directory of %s %s\n", path, extension );
	Com_Printf( "---------------\n" );

	dirnames = FS_ListFiles( path, extension, &ndirs );

	for ( i = 0 ; i < ndirs ; i++ ) {
		Com_Printf( "%s\n", dirnames[i] );
	}

	FS_FreeFileList( dirnames );
}

void FS_NewDir_f( void ) {
	char	*filter;
	char	**dirnames;
	int		ndirs;
	int		i;

	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "usage: fdir <filter>\n" );
		Com_Printf( "example: fdir *q3dm*.bsp\n" );
		return;
	}

	filter = Cmd_Argv( 1 );

	Com_Printf( "---------------\n" );

	dirnames = FS_ListFilteredFiles( "", "", filter, &ndirs );

	FS_SortFileList( dirnames, ndirs );

	for ( i = 0 ; i < ndirs ; i++ ) {
		FS_ConvertPath( dirnames[i] );
		Com_Printf( "%s\n", dirnames[i] );
	}

	Com_Printf( "%d files listed\n", ndirs );

	FS_FreeFileList( dirnames );
}

void FS_TouchFile_f( void ) {
	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: touchFile <file>\n" );
		return;
	}

	FS_TouchFile( Cmd_Argv( 1 ) );
}


static char fs_referencedPakChecksums[BIG_INFO_STRING];
static char fs_referencedPakNames[BIG_INFO_STRING];
static char fs_referencedPakPureChecksums[BIG_INFO_STRING];
static char fs_loadedPakPureChecksums[BIG_INFO_STRING];
static char fs_loadedPakNames[BIG_INFO_STRING];
static char fs_loadedPakChecksums[BIG_INFO_STRING];
static char fs_buf[1024];

#ifdef SINGLEPLAYER
#define NUM_ID_PAKS     9
#else
#define NUM_ID_PAKS     16
#endif

qboolean FS_SV_FileExists( const char *file ) {
	char testpath[MAX_OSPATH];
	FILE *f;

	FS_BuildOSPath( fs_homepath->string, file, "", testpath );
	testpath[strlen( testpath ) - 1] = '\0';

	f = fopen( testpath, "rb" );
	if ( f ) {
		fclose( f );
		return qtrue;
	}
	return qfalse;
}

fileHandle_t FS_SV_FOpenFileWrite( const char *filename ) {
	char ospath[MAX_OSPATH];
	fileHandle_t f;

	FS_BuildOSPath( fs_homepath->string, filename, "", ospath );
	ospath[strlen( ospath ) - 1] = '\0';

	f = FS_HandleForFile( 0 );
	fsh[f].zipFile = qfalse;

	if ( fs_debug->integer ) {
		Com_Printf( "FS_SV_FOpenFileWrite: %s\n", ospath );
	}

	if ( FS_CreatePath( ospath ) ) {
		return 0;
	}

	Com_DPrintf( "writing to: %s\n", ospath );
	fsh[f].handleFiles.file.o = fopen( ospath, "wb" );

	Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );

	fsh[f].handleSync = qfalse;

	if ( !fsh[f].handleFiles.file.o ) {
		f = 0;
	}
	return f;
}

int FS_SV_FOpenFileRead( const char *filename, fileHandle_t *fp ) {
	char ospath[MAX_OSPATH];
	fileHandle_t f;

	f = FS_HandleForFile( 0 );
	fsh[f].zipFile = qfalse;

	Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );

	FS_BuildOSPath( fs_homepath->string, filename, "", ospath );
	ospath[strlen( ospath ) - 1] = '\0';

	if ( fs_debug->integer ) {
		Com_Printf( "FS_SV_FOpenFileRead (fs_homepath): %s\n", ospath );
	}

	fsh[f].handleFiles.file.o = fopen( ospath, "rb" );
	fsh[f].handleSync = qfalse;

	if ( !fsh[f].handleFiles.file.o ) {
		if ( Q_stricmp( fs_homepath->string, fs_basepath->string ) ) {
			FS_BuildOSPath( fs_basepath->string, filename, "", ospath );
			ospath[strlen( ospath ) - 1] = '\0';

			if ( fs_debug->integer ) {
				Com_Printf( "FS_SV_FOpenFileRead (fs_basepath): %s\n", ospath );
			}

			fsh[f].handleFiles.file.o = fopen( ospath, "rb" );
			fsh[f].handleSync = qfalse;

			if ( !fsh[f].handleFiles.file.o ) {
				f = 0;
			}
		}
	}

	if ( !fsh[f].handleFiles.file.o ) {
		FS_BuildOSPath( fs_cdpath->string, filename, "", ospath );
		ospath[strlen( ospath ) - 1] = '\0';

		if ( fs_debug->integer ) {
			Com_Printf( "FS_SV_FOpenFileRead (fs_cdpath) : %s\n", ospath );
		}

		fsh[f].handleFiles.file.o = fopen( ospath, "rb" );
		fsh[f].handleSync = qfalse;

		if ( !fsh[f].handleFiles.file.o ) {
			f = 0;
		}
	}

	*fp = f;
	if ( f ) {
		return FS_filelength( f );
	}
	return 0;
}

void FS_SV_Rename( const char *from, const char *to ) {
	char from_ospath[MAX_OSPATH];
	char to_ospath[MAX_OSPATH];

	FS_BuildOSPath( fs_homepath->string, from, "", from_ospath );
	FS_BuildOSPath( fs_homepath->string, to, "", to_ospath );
	from_ospath[strlen( from_ospath ) - 1] = '\0';
	to_ospath[strlen( to_ospath ) - 1] = '\0';

	if ( fs_debug->integer ) {
		Com_Printf( "FS_SV_Rename: %s --> %s\n", from_ospath, to_ospath );
	}

	if ( rename( from_ospath, to_ospath ) ) {
		FS_CopyFile( from_ospath, to_ospath );
		FS_Remove( from_ospath );
	}
}

char *FS_ShiftStr( const char *string, int shift ) {
	int i, l;

	l = strlen( string );
	for ( i = 0 ; i < l ; i++ ) {
		fs_buf[i] = (char) ( string[i] + shift );
	}
	fs_buf[i] = '\0';

	return fs_buf;
}

int FS_CL_ExtractFromPakFile( char *ospath, int game, char *qpath, int unused ) {
	void *fsData;
	int fsLen;
	FILE *f;
	int diskLen;
	byte *diskData;
	int i;
	qboolean different;
#ifdef SINGLEPLAYER
	fileHandle_t out;
#endif

	(void) game;
#ifdef SINGLEPLAYER
	different = qtrue;
#endif

	fsLen = FS_ReadFile( qpath, &fsData );
	if ( fsLen == -1 ) {
		return 0;
	}

	f = fopen( ospath, "rb" );
#ifndef SINGLEPLAYER
	different = qtrue;
#endif
	if ( f ) {
		fseek( f, 0, SEEK_END );
		diskLen = ftell( f );
		fseek( f, 0, SEEK_SET );

		if ( diskLen > 0 ) {
			diskData = Z_MallocInternal( diskLen );
			fread( diskData, 1, diskLen, f );

			if ( diskLen == fsLen ) {
				for ( i = 0 ; i < diskLen ; i++ ) {
					if ( diskData[i] != ( (byte *) fsData )[i] ) {
						break;
					}
				}
				if ( i == diskLen ) {
					different = qfalse;
				}
			}
			free( diskData );
		}
		fclose( f );
	}

	if ( different ) {
#ifdef SINGLEPLAYER
		out = FS_FOpenFileWrite( qpath );
		if ( !out ) {
			Com_Printf( "Failed to open %s\n", qpath );
			return 0;
		}
		FS_Write( fsData, fsLen, out );
		FS_FCloseFile( out );
#else
		FS_FreeFile( fsData );
		return 0;
#endif
	}

	FS_FreeFile( fsData );
	return 1;
}

int FS_FileIsInPAK( const char *filename, int *pChecksum ) {
	searchpath_t *search;
	pack_t *pak;
	fileInPack_t *pakFile;
	long hash = 0;

	if ( !filename ) {
		Com_Error( ERR_FATAL, "\x15" "FS_FOpenFileRead: NULL 'filename' parameter passed\n" );
	}

	if ( filename[0] == '/' || filename[0] == '\\' ) {
		filename++;
	}

	if ( strstr( filename, ".." ) || strstr( filename, "::" ) ) {
		return -1;
	}

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( search->pack ) {
			hash = FS_HashFileName( filename, search->pack->hashSize );
		}

		if ( search->pack && search->pack->hashTable[hash] ) {
#ifdef SINGLEPLAYER
			if ( !FS_PakIsPure( search->pack ) )
#else
			// localized paks are not checked for purity
			if ( !search->localized && !FS_PakIsPure( search->pack ) )
#endif
			{
				continue;
			}

			pak = search->pack;
			pakFile = pak->hashTable[hash];
			do {
				if ( !FS_FilenameCompare( pakFile->name, filename ) ) {
					if ( pChecksum ) {
						*pChecksum = pak->pure_checksum;
					}
					return 1;
				}
				pakFile = pakFile->next;
			} while ( pakFile );
		}
	}

	return -1;
}

int Sys_CountFileList( char **list ) {
	int i = 0;

	if ( list ) {
		while ( *list ) {
			list++;
			i++;
		}
	}
	return i;
}

char **Sys_ConcatenateFileLists( char **list0, char **list1, char **list2 ) {
	int totalLength;
	char **cat;
	char **dst;
	char **src;

	totalLength = 0;
	totalLength += Sys_CountFileList( list0 );
	totalLength += Sys_CountFileList( list1 );
	totalLength += Sys_CountFileList( list2 );

	dst = cat = (char **) Z_MallocInternal( ( totalLength + 1 ) * sizeof( char * ) );

	if ( list0 ) {
		for ( src = list0 ; *src ; src++, dst++ ) {
			*dst = *src;
		}
	}
	if ( list1 ) {
		for ( src = list1 ; *src ; src++, dst++ ) {
			*dst = *src;
		}
	}
	if ( list2 ) {
		for ( src = list2 ; *src ; src++, dst++ ) {
			*dst = *src;
		}
	}

	*dst = NULL;

	if ( list0 ) {
		Z_FreeInternal( list0 );
	}
	if ( list1 ) {
		Z_FreeInternal( list1 );
	}
	if ( list2 ) {
		Z_FreeInternal( list2 );
	}

	return cat;
}

int FS_GetModList( char *listbuf, int bufsize ) {
	int nMods, i, j, nTotal, nLen, nPaks, nPotential, nDescLen;
	char **pFiles = NULL;
	char **pPaks = NULL;
	char *name;
	char descPath[MAX_OSPATH];
	char fs_path[MAX_OSPATH];
	fileHandle_t descHandle;
	int dummy;
	char **pFiles0 = NULL;
	char **pFiles1 = NULL;
	char **pFiles2 = NULL;
	qboolean bDrop = qfalse;

	*listbuf = '\0';
	nMods = nPotential = nTotal = 0;

	pFiles0 = Sys_ListFiles( fs_homepath->string, NULL, NULL, &dummy, qtrue );
	pFiles1 = Sys_ListFiles( fs_basepath->string, NULL, NULL, &dummy, qtrue );
	if ( fs_cdpath->string && strlen( fs_cdpath->string ) ) {
		pFiles2 = Sys_ListFiles( fs_cdpath->string, NULL, NULL, &dummy, qtrue );
	}

	pFiles = Sys_ConcatenateFileLists( pFiles0, pFiles1, pFiles2 );
	nPotential = Sys_CountFileList( pFiles );

	for ( i = 0 ; i < nPotential ; i++ ) {
		name = pFiles[i];

		if ( i != 0 ) {
			bDrop = qfalse;
			for ( j = 0 ; j < i ; j++ ) {
				if ( Q_stricmp( pFiles[j], name ) == 0 ) {
					bDrop = qtrue;
					break;
				}
			}
		}
		if ( bDrop ) {
			continue;
		}

#ifdef SINGLEPLAYER
		if ( !Q_stricmp( name, "main" ) ) {
			continue;
		}
#endif
		if ( !Q_stricmpn( name, ".", 1 ) ) {
			continue;
		}

		FS_BuildOSPath( fs_basepath->string, name, "", fs_path );
		nPaks = 0;
		pPaks = Sys_ListFiles( fs_path, ".pk3", NULL, &nPaks, qfalse );
		Sys_FreeFileList( pPaks );

		if ( nPaks <= 0 ) {
			FS_BuildOSPath( fs_cdpath->string, name, "", fs_path );
			nPaks = 0;
			pPaks = Sys_ListFiles( fs_path, ".pk3", NULL, &nPaks, qfalse );
			Sys_FreeFileList( pPaks );
		}
		if ( nPaks <= 0 ) {
			FS_BuildOSPath( fs_homepath->string, name, "", fs_path );
			nPaks = 0;
			pPaks = Sys_ListFiles( fs_path, ".pk3", NULL, &nPaks, qfalse );
			Sys_FreeFileList( pPaks );
		}
		if ( nPaks <= 0 ) {
			continue;
		}

		nLen = strlen( name ) + 1;

		descPath[0] = '\0';
		strcpy( descPath, name );
		strcat( descPath, "/description.txt" );

		nDescLen = FS_SV_FOpenFileRead( descPath, &descHandle );
#ifdef SINGLEPLAYER
		if ( nDescLen > 0 && descHandle ) {
			FILE *file = (FILE *) fsh[descHandle].handleFiles.file.o;

			Com_Memset( descPath, 0, sizeof( descPath ) );
			nDescLen = fread( descPath, 1, 48, file );
			if ( nDescLen >= 0 ) {
				descPath[nDescLen] = '\0';
			}
			FS_FCloseFile( descHandle );
		} else {
			strcpy( descPath, name );
		}
#else
		if ( nDescLen > 0 && descHandle ) {
			FILE *file = (FILE *) fsh[descHandle].handleFiles.file.o;

			Com_Memset( descPath, 0, sizeof( descPath ) );
			nDescLen = fread( descPath, 1, 48, file );
			if ( nDescLen >= 0 ) {
				descPath[nDescLen] = '\0';
			}
			FS_FCloseFile( descHandle );
		} else if ( !Q_stricmp( name, "main" ) ) {
			strcpy( descPath, "Call of Duty Multiplayer" );
		} else {
			strcpy( descPath, name );
		}
#endif
		nDescLen = strlen( descPath ) + 1;

		if ( nTotal + nLen + 1 + nDescLen + 1 < bufsize ) {
			strcpy( listbuf, name );
			listbuf += nLen;
			strcpy( listbuf, descPath );
			listbuf += nDescLen;
			nTotal += nLen + nDescLen;
			nMods++;
		} else {
			break;
		}
	}

	Sys_FreeFileList( pFiles );

	return nMods;
}

#ifdef SINGLEPLAYER
qboolean FS_idPak( const char *pak, const char *base ) {
	int i;

	if ( !FS_FilenameCompare( pak, va( "%s/mp_bin", base ) ) ) {
		return qtrue;
	}

	for ( i = 0 ; i < NUM_ID_PAKS ; i++ ) {
		if ( !FS_FilenameCompare( pak, va( "%s/pak%d", base, i ) ) ) {
			break;
		}
		if ( !FS_FilenameCompare( pak, va( "%s/mp_pak%d", base, i ) ) ) {
			break;
		}
		if ( !FS_FilenameCompare( pak, va( "%s/sp_pak%d", base, i ) ) ) {
			break;
		}
	}
	if ( i < NUM_ID_PAKS ) {
		return qtrue;
	}
	return qfalse;
}
#else
qboolean FS_idPak( const char *pak, const char *base ) {
	int i;
	char *p;
	char teststr[64];

	if ( !FS_FilenameCompare( pak, va( "%s/mp_bin", base ) ) ) {
		return qtrue;
	}

	for ( i = 0 ; i < NUM_ID_PAKS ; i++ ) {
		if ( !FS_FilenameCompare( pak, va( "%s/pak%x", base, i ) ) ) {
			return qtrue;
		}
		if ( !FS_FilenameCompare( pak, va( "%s/mp_pak%x", base, i ) ) ) {
			return qtrue;
		}
		if ( !FS_FilenameCompare( pak, va( "%s/sp_pak%x", base, i ) ) ) {
			return qtrue;
		}
	}

	p = strstr( pak, "localized_" );
	if ( !p ) {
		return qfalse;
	}

	strcpy( teststr, pak );
	teststr[( p - pak ) + 10] = '\0';
	if ( FS_FilenameCompare( teststr, va( "%s/localized_", base ) ) ) {
		return qfalse;
	}

	strcpy( teststr, p + 10 );
	Q_strlwr( teststr );

	for ( i = 0 ; i < NUM_ID_PAKS ; i++ ) {
		if ( strstr( teststr, va( "_pak%x", i ) ) ) {
			return qtrue;
		}
	}

	return qfalse;
}
#endif

#ifndef SINGLEPLAYER
/*
================
FS_serverPak

A pak whose name holds "_svr_" stays on the server and is never downloaded
================
*/
qboolean FS_serverPak( const char *pak ) {
	char teststr[MAX_QPATH];

	strcpy( teststr, pak );
	Q_strlwr( teststr );

	return strstr( teststr, "_svr_" ) != NULL;
}
#endif

qboolean FS_ComparePaks( char *neededpaks, int len, qboolean dlstring ) {
	searchpath_t *sp;
	qboolean havepak;
	char dest[MAX_OSPATH];
#ifndef SINGLEPLAYER
	char rmv[MAX_OSPATH];
#endif
	int i;

	if ( !fs_numServerReferencedPaks ) {
		return qfalse;
	}

	*neededpaks = '\0';

	for ( i = 0 ; i < fs_numServerReferencedPaks ; i++ ) {
		if ( FS_idPak( fs_serverReferencedPakNames[i], "main" ) ) {
			continue;
		}
#ifndef SINGLEPLAYER
		if ( FS_serverPak( fs_serverReferencedPakNames[i] ) ) {
			continue;
		}
#endif

		havepak = qfalse;
		for ( sp = fs_searchpaths ; sp ; sp = sp->next ) {
			if ( sp->pack && sp->pack->checksum == fs_serverReferencedPaks[i] ) {
				havepak = qtrue;
				break;
			}
		}
		if ( havepak ) {
			continue;
		}

		if ( !fs_serverReferencedPakNames[i] || !*fs_serverReferencedPakNames[i] ) {
			continue;
		}

		if ( dlstring ) {
			Q_strcat( neededpaks, len, "@" );
			Q_strcat( neededpaks, len, fs_serverReferencedPakNames[i] );
			Q_strcat( neededpaks, len, ".pk3" );
			Q_strcat( neededpaks, len, "@" );

			if ( FS_SV_FileExists( va( "%s.pk3", fs_serverReferencedPakNames[i] ) ) ) {
				Com_sprintf( dest, sizeof( dest ), "%s.%08x.pk3",
							 fs_serverReferencedPakNames[i], fs_serverReferencedPaks[i] );
				Q_strcat( neededpaks, len, dest );
			} else {
				Q_strcat( neededpaks, len, fs_serverReferencedPakNames[i] );
				Q_strcat( neededpaks, len, ".pk3" );
			}
		} else {
			Q_strcat( neededpaks, len, fs_serverReferencedPakNames[i] );
			Q_strcat( neededpaks, len, ".pk3" );
			if ( FS_SV_FileExists( va( "%s.pk3", fs_serverReferencedPakNames[i] ) ) ) {
				Q_strcat( neededpaks, len, " (local file exists with wrong checksum)" );
#ifndef SINGLEPLAYER
				if ( CL_WWWBadChecksum( va( "%s.pk3", fs_serverReferencedPakNames[i] ) ) ) {
					// remove a potentially malicious download file
					FS_BuildOSPath( fs_homepath->string, va( "%s.pk3", fs_serverReferencedPakNames[i] ), "", rmv );
					rmv[strlen( rmv ) - 1] = '\0';
					FS_Remove( rmv );
				}
#endif
			}
			Q_strcat( neededpaks, len, "\n" );
		}
	}

	if ( *neededpaks ) {
		Com_Printf( "Need paks: %s\n", neededpaks );
		return qtrue;
	}

	return qfalse;
}

#ifndef SINGLEPLAYER
/* the scrambled text of the product id file */
unsigned char fs_scrambledProductId[152] = {
	220, 129, 255, 108, 244, 163, 171, 55, 133, 65, 199, 36, 140, 222, 53, 99,
	65, 171, 175, 232, 236, 193, 210, 250, 169, 104, 231, 231, 21, 201, 170, 208,
	135, 175, 130, 136, 85, 215, 71, 23, 96, 32, 96, 83, 44, 240, 219, 138,
	184, 215, 73, 27, 196, 247, 55, 139, 148, 68, 78, 203, 213, 238, 139, 23,
	45, 205, 118, 186, 236, 230, 231, 107, 212, 1, 10, 98, 30, 20, 116, 180,
	216, 248, 166, 35, 45, 22, 215, 229, 35, 116, 250, 167, 117, 3, 57, 55,
	201, 229, 218, 222, 128, 12, 141, 149, 32, 110, 168, 215, 184, 53, 31, 147,
	62, 12, 138, 67, 132, 54, 125, 6, 221, 148, 140, 4, 21, 44, 198, 3,
	126, 12, 100, 236, 61, 42, 44, 251, 15, 135, 14, 134, 89, 92, 177, 246,
	152, 106, 124, 78, 118, 80, 28, 42
};
#endif

void FS_SetRestrictions( void ) {
#ifdef SINGLEPLAYER
	char *productId;
#else
	searchpath_t *sp;
	int checksum;
#endif

	if ( !fs_restrict->integer ) {
#ifdef SINGLEPLAYER
		FS_ReadFile( "productid.txt", (void **)&productId );
		if ( productId ) {
			FS_FreeFile( productId );
		}
#endif
		return;
	}

	Cvar_Set( "fs_restrict", "1" );
	Com_Printf( "\nRunning in restricted demo mode.\n\n" );

	FS_Shutdown( qfalse );
	FS_Startup( "demomain" );
#ifndef SINGLEPLAYER
	for ( sp = fs_searchpaths ; sp ; sp = sp->next ) {
		if ( !FS_UseSearchPath( sp ) ) {
			continue;
		}
		if ( sp->pack ) {
			checksum = sp->pack->checksum;
			if ( ( checksum ^ 0x2261994 ) != (int) 0xB3D38C61 ) {
				Com_Error( ERR_FATAL, "Corrupted pak0.pk3: %u", checksum );
			}
		}
	}
#endif
}

const char *FS_LoadedPakChecksums( void ) {
	searchpath_t *search;

	fs_loadedPakChecksums[0] = '\0';

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !search->pack ) {
			continue;
		}
		if ( search->localized ) {
			continue;
		}
		Q_strcat( fs_loadedPakChecksums, sizeof( fs_loadedPakChecksums ),
				  va( "%i ", search->pack->checksum ) );
	}

	return fs_loadedPakChecksums;
}

const char *FS_LoadedPakNames( void ) {
	searchpath_t *search;

	fs_loadedPakNames[0] = '\0';

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !search->pack ) {
			continue;
		}
		if ( search->localized ) {
			continue;
		}
		if ( fs_loadedPakNames[0] ) {
			Q_strcat( fs_loadedPakNames, sizeof( fs_loadedPakNames ), " " );
		}
		Q_strcat( fs_loadedPakNames, sizeof( fs_loadedPakNames ),
				  search->pack->pakBasename );
	}

	return fs_loadedPakNames;
}

const char *FS_LoadedPakPureChecksums( void ) {
	searchpath_t *search;

	fs_loadedPakPureChecksums[0] = '\0';

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !search->pack ) {
			continue;
		}
		if ( search->localized ) {
			continue;
		}
		Q_strcat( fs_loadedPakPureChecksums, sizeof( fs_loadedPakPureChecksums ),
				  va( "%i ", search->pack->pure_checksum ) );
	}

	return fs_loadedPakPureChecksums;
}

const char *FS_ReferencedPakChecksums( void ) {
	searchpath_t *search;

	fs_referencedPakChecksums[0] = '\0';

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !search->pack ) {
			continue;
		}
#ifdef SINGLEPLAYER
		if ( search->localized ) {
			continue;
		}
		if ( search->pack->referenced || Q_stricmpn( search->pack->pakGamename, "main", 4 ) ) {
			Q_strcat( fs_referencedPakChecksums, sizeof( fs_referencedPakChecksums ),
					  va( "%i ", search->pack->checksum ) );
		}
#else
		// any of the reference flags
		if ( *(int *)search->pack->referenced || Q_stricmpn( search->pack->pakGamename, "main", 4 ) ) {
			Q_strcat( fs_referencedPakChecksums, sizeof( fs_referencedPakChecksums ),
					  va( "%i ", search->pack->checksum ) );
		}
#endif
	}

	return fs_referencedPakChecksums;
}

const char *FS_ReferencedPakNames( void ) {
	searchpath_t *search;

	fs_referencedPakNames[0] = '\0';

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( !search->pack ) {
			continue;
		}
#ifdef SINGLEPLAYER
		if ( search->localized ) {
			continue;
		}
		if ( search->pack->referenced || Q_stricmpn( search->pack->pakGamename, "main", 4 ) ) {
			if ( fs_referencedPakNames[0] ) {
				Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ), " " );
			}
			Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ),
					  search->pack->pakGamename );
			Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ), "/" );
			Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ),
					  search->pack->pakBasename );
		}
#else
		// any of the reference flags
		if ( *(int *)search->pack->referenced || Q_stricmpn( search->pack->pakGamename, "main", 4 ) ) {
			if ( fs_referencedPakNames[0] ) {
				Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ), " " );
			}
			Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ),
					  search->pack->pakGamename );
			Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ), "/" );
			Q_strcat( fs_referencedPakNames, sizeof( fs_referencedPakNames ),
					  search->pack->pakBasename );
		}
#endif
	}

	return fs_referencedPakNames;
}

const char *FS_ReferencedPakPureChecksums( void ) {
	searchpath_t *search;
	int nFlags, numPaks, checksum;
	size_t l;

	fs_referencedPakPureChecksums[0] = '\0';

	checksum = fs_checksumFeed;
	numPaks = 0;

	for ( nFlags = 2 ; nFlags >= 0 ; nFlags-- ) {
		if ( nFlags == 0 ) {
			l = strlen( fs_referencedPakPureChecksums );
			fs_referencedPakPureChecksums[l + 1] = '\0';
			l = strlen( fs_referencedPakPureChecksums );
			fs_referencedPakPureChecksums[l + 2] = '\0';
			fs_referencedPakPureChecksums[strlen( fs_referencedPakPureChecksums )] = '@';
			fs_referencedPakPureChecksums[strlen( fs_referencedPakPureChecksums )] = ' ';
		}

		for ( search = fs_searchpaths ; search ; search = search->next ) {
			if ( !search->pack || search->localized ) {
				continue;
			}
			if ( !search->pack->referenced[nFlags] ) {
				continue;
			}

			Q_strcat( fs_referencedPakPureChecksums,
					  sizeof( fs_referencedPakPureChecksums ),
					  va( "%i ", search->pack->pure_checksum ) );

			if ( nFlags == 2 || nFlags == 1 ) {
				break;
			}
			checksum ^= search->pack->pure_checksum;
			numPaks++;
		}

		if ( fs_fakeChkSum ) {
			Q_strcat( fs_referencedPakPureChecksums,
					  sizeof( fs_referencedPakPureChecksums ),
					  va( "%i ", fs_fakeChkSum ) );
		}
	}

	checksum ^= numPaks;
	Q_strcat( fs_referencedPakPureChecksums, sizeof( fs_referencedPakPureChecksums ),
			  va( "%i ", checksum ) );

	return fs_referencedPakPureChecksums;
}

void FS_PureServerSetLoadedPaks( const char *pakSums, const char *pakNames ) {
	int i, j, c, d;
	int newPaks[MAX_SEARCH_PATHS];
	char *newPakNames[MAX_SEARCH_PATHS];

	Cmd_TokenizeString( pakSums );
	c = Cmd_Argc();
	if ( c > MAX_SEARCH_PATHS ) {
		c = MAX_SEARCH_PATHS;
	}
	for ( i = 0 ; i < c ; i++ ) {
		newPaks[i] = atoi( Cmd_Argv( i ) );
	}

	Cmd_TokenizeString( pakNames );
	d = Cmd_Argc();
	if ( Cmd_Argc() > MAX_SEARCH_PATHS ) {
		d = MAX_SEARCH_PATHS;
	}
	for ( i = 0 ; i < d ; i++ ) {
		newPakNames[i] = CopyStringInternal( Cmd_Argv( i ) );
	}

	if ( c != d ) {
		Com_Error( ERR_DROP, "pak sum/name mismatch" );
	}

	if ( c == fs_numServerPaks ) {
		for ( i = 0 ; i < c ; i++ ) {
			for ( j = 0 ; ; j++ ) {
				if ( j >= fs_numServerPaks ) {
#ifdef SINGLEPLAYER
					MSS_StopSounds( 8 );

					for ( j = 0 ; j < fs_numServerPaks ; j++ ) {
						if ( fs_serverPakNames[j] ) {
							Z_FreeInternal( fs_serverPakNames[j] );
						}
						fs_serverPakNames[j] = NULL;
					}

					fs_numServerPaks = c;
					if ( fs_numServerPaks ) {
						Com_DPrintf( "Connected to a pure server.\n" );
						Com_Memcpy( fs_serverPaks, newPaks, fs_numServerPaks * sizeof( fs_serverPaks[0] ) );
						Com_Memcpy( fs_serverPakNames, newPakNames, fs_numServerPaks * sizeof( fs_serverPakNames[0] ) );
					}
					return;
#else
					goto changed;
#endif
				}
				if ( newPaks[i] == fs_serverPaks[j] && !Q_stricmp( newPakNames[i], fs_serverPakNames[j] ) ) {
					break;
				}
			}
		}

#ifndef SINGLEPLAYER
		// the same paks: keep the current list
		for ( j = 0 ; j < d ; j++ ) {
			Z_FreeInternal( newPakNames[j] );
		}
		return;
#endif
	}

#ifdef SINGLEPLAYER
	for ( j = 0 ; j < d ; j++ ) {
		Z_FreeInternal( newPakNames[j] );
	}
#else
changed:
	MSS_StopSounds( 8 );

	for ( j = 0 ; j < fs_numServerPaks ; j++ ) {
		if ( fs_serverPakNames[j] ) {
			Z_FreeInternal( fs_serverPakNames[j] );
		}
		fs_serverPakNames[j] = NULL;
	}

	fs_numServerPaks = c;
	if ( fs_numServerPaks ) {
		Com_DPrintf( "Connected to a pure server.\n" );
		Com_Memcpy( fs_serverPaks, newPaks, fs_numServerPaks * sizeof( fs_serverPaks[0] ) );
		Com_Memcpy( fs_serverPakNames, newPakNames, fs_numServerPaks * sizeof( fs_serverPakNames[0] ) );
		// a pure server sends the real checksums, so drop the fake one
		fs_fakeChkSum = 0;
	}
#endif
}

void FS_PureServerSetReferencedPaks( const char *pakSums, const char *pakNames ) {
	int i, c, d;

	Cmd_TokenizeString( pakSums );
	c = Cmd_Argc();
	if ( c > MAX_SEARCH_PATHS ) {
		c = MAX_SEARCH_PATHS;
	}

	FS_ShutdownServerReferencedPaks();

	for ( i = 0 ; i < c ; i++ ) {
		fs_serverReferencedPaks[i] = atoi( Cmd_Argv( i ) );
	}

	if ( pakNames && *pakNames ) {
		Cmd_TokenizeString( pakNames );
		d = Cmd_Argc();
		if ( d > MAX_SEARCH_PATHS ) {
			d = MAX_SEARCH_PATHS;
		}

		if ( c != d ) {
			Com_Error( ERR_DROP, "pak sum/name mismatch" );
		}

		for ( i = 0 ; i < d ; i++ ) {
			fs_serverReferencedPakNames[i] = CopyStringInternal( Cmd_Argv( i ) );
		}
	} else if ( c ) {
		Com_Error( ERR_DROP, "pak sum/name mismatch" );
	}

	fs_numServerReferencedPaks = c;
}
