/*
 * files_local.h -- filesystem-private types
 *
 * Shared by universal/com_files.c and qcommon/files.c; nothing else should
 * include this.
 */

#ifndef __FILES_LOCAL_H__
#define __FILES_LOCAL_H__

#include "q_shared.h"

#include <stdio.h>

#define MAX_ZPATH           256
#define MAX_SEARCH_PATHS    4096
#define MAX_FILEHASH_SIZE   1024
#define MAX_FILE_HANDLES    64

/* rotating buffers for PakFileLanguage */
#define FS_LANGUAGE_BUFFERS 2
#define FS_LANGUAGE_BUFFER_SIZE  64

typedef void *unzFile;

/*
 * unz_file_info contain information about a file in the zipfile
 */
typedef struct {
	unsigned int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
} unz_tm_unz;

typedef struct {
	unsigned int version;
	unsigned int version_needed;
	unsigned int flag;
	unsigned int compression_method;
	unsigned int dosDate;
	unsigned int crc;
	unsigned int compressed_size;
	unsigned int uncompressed_size;
	unsigned int size_filename;
	unsigned int size_file_extra;
	unsigned int size_file_comment;
	unsigned int disk_num_start;
	unsigned int internal_fa;
	unsigned int external_fa;
	unz_tm_unz   tmu_date;
} unz_file_info;

typedef union qfile_gus {
	FILE        *o;
	unzFile z;
} qfile_gut;

typedef struct qfile_us {
	qfile_gut file;
	qboolean unique;
} qfile_ut;

typedef struct {
	qfile_ut handleFiles;
	qboolean handleSync;
	int baseOffset;
	int fileSize;
	int zipFilePos;
#ifdef SINGLEPLAYER
	qboolean zipFile;
#else
	struct pack_s *zipFile;             /* the pak the file was opened from, NULL for a directory file */
#endif
	qboolean streamed;
	char name[MAX_ZPATH];
} fileHandleData_t;

typedef struct fileInPack_s {
	int pos;                    /* file info position in the zip */
	char                    *basename;
	void                    *payload;
	void ( *clearCallback )( void * );
	char                    *name;      /* full name of the file */
	struct fileInPack_s     *next;      /* next file in the hash chain */
} fileInPack_t;

#ifdef SINGLEPLAYER
typedef struct {
	char pakFilename[MAX_OSPATH];       /* c:\quake3\baseq3\pak0.pk3 */
	char pakBasename[MAX_OSPATH];       /* pak0 */
	char pakGamename[MAX_OSPATH];       /* baseq3 */
	unzFile handle;                     /* handle to zip file */
	int checksum;
	int pure_checksum;
	int numfiles;                       /* number of files in pk3 */
	byte referenced[4];                 /* independent flags: [0] general, [1] ui, [2] cgame, [3] qagame */
	int hashSize;                       /* hash table size (power of 2) */
	fileInPack_t            **hashTable;
	fileInPack_t            *buildBuffer;
} pack_t;
#else
typedef struct pack_s {
	char pakFilename[MAX_OSPATH];       /* c:\quake3\baseq3\pak0.pk3 */
	char pakBasename[MAX_OSPATH];       /* pak0 */
	char pakGamename[MAX_OSPATH];       /* baseq3 */
	unzFile handle;                     /* handle to zip file */
	int checksum;
	int pure_checksum;
	int numfiles;                       /* number of files in pk3 */
	byte referenced[4];                 /* independent flags: [0] general, [1] ui, [2] cgame, [3] qagame */
	int hashSize;                       /* hash table size (power of 2) */
	fileInPack_t            **hashTable;
	fileInPack_t            *buildBuffer;
} pack_t;
#endif

typedef struct {
	char path[MAX_OSPATH];              /* c:\quake3 */
	char gamedir[MAX_OSPATH];           /* baseq3 */
} directory_t;

typedef struct searchpath_s {
	struct searchpath_s *next;
	pack_t              *pack;          /* only one of pack / dir will be non-NULL */
	directory_t         *dir;
	qboolean localized;                 /* a localized directory or pak */
	int language;                       /* and its language */
} searchpath_t;

extern searchpath_t     *fs_searchpaths;
extern fileHandleData_t fsh[MAX_FILE_HANDLES];

/*
 * A file in a directory.  FS_GetDataForFile returns a fileData_t, which has to
 * match name / data / clearCallback here and basename / payload / clearCallback
 * in fileInPack_t.
 */
typedef struct fs_dirFile_s {
	char    *name;
	void    *data;
	void  ( *clearCallback )( struct fileData_s * );
	struct fs_dirFile_s *next;              /* hash chain */
} fs_dirFile_t;

typedef struct fs_dirFileList_s {
	char    dir[256];
	int     numFiles;
	int     hashSize;
	fs_dirFile_t **hashTable;
	void    *buildBuffer;                   /* freed by FS_ShutdownFileLists */
	struct fs_dirFileList_s *next;
} fs_dirFileList_t;

extern int      fs_fakeChkSum;

extern int      fs_numServerPaks;
extern int      fs_serverPaks[MAX_SEARCH_PATHS];
extern char     *fs_serverPakNames[MAX_SEARCH_PATHS];

extern int      fs_numServerReferencedPaks;
extern int      fs_serverReferencedPaks[MAX_SEARCH_PATHS];
extern char     *fs_serverReferencedPakNames[MAX_SEARCH_PATHS];

void FS_Startup( const char *gameName );

extern cvar_t   *fs_debug;
extern cvar_t   *fs_homepath;
extern cvar_t   *fs_basepath;
extern cvar_t   *fs_basegame;
extern cvar_t   *fs_cdpath;
extern cvar_t   *fs_gamedirvar;
extern cvar_t   *fs_restrict;

long FS_HashFileName( const char *fname, int hashSize );

/* streamed files use the handles from 51 to 63, the others those from 1 to 50 */
fileHandle_t FS_HandleForFile( int streamed );

FILE *FS_FileForHandle( fileHandle_t f );
qboolean FS_PakIsPure( pack_t *pack );
qboolean FS_FilenameCompare( const char *s1, const char *s2 );

/* base '/' game '/' qpath; an empty or NULL game defaults to fs_gamedir */
void FS_BuildOSPath_Internal( const char *base, const char *game, const char *qpath,
					  char *fs_path, int allowOverflow );

/* com_files.c */
qboolean FS_UseSearchPath( searchpath_t *sp );

#endif  /* __FILES_LOCAL_H__ */
