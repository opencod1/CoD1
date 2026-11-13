/*
 * dl_main.c -- HTTP/FTP downloads through W3C libwww.
 *
 * The client starts a request with DL_BeginDownload and then calls
 * DL_DownloadLoop every frame, which pumps one libwww event at a time
 * until the request has terminated.
 */

// libwww is built for Win32 with asynchronous sockets
#define _WINDOWS
#define WWW_WIN_ASYNC

// libwww's error severity ERR_FATAL would clash with errorParm_t
#define ERR_FATAL       HT_ERR_FATAL
#include "../libwww/Library/src/WWWLib.h"
#include "../libwww/Library/src/WWWInit.h"
#include "../libwww/Library/src/HTReqMan.h"
#undef ERR_FATAL

#include "qcommon.h"
#include "dl_public.h"

#define APP_NAME        "ID_DOWNLOAD"
#define APP_VERSION     "1.0"

// libwww has no status for a request that has not terminated yet
#define HT_UNDEF        -1000

// HTTP Basic authentication credentials (HTAABrow.c)
typedef struct _HTBasic {
	char    *uid;
	char    *pw;
	BOOL retry;
	BOOL proxy;
} HTBasic;

extern HTBasic *HTBasic_new( void );
extern BOOL basic_credentials( HTRequest *request, HTBasic *basic );
extern int HTBasic_delete( void *context );

static int dl_initialized;
static int dl_running;
static int dl_is_ftp;
static HTRequest *dl_request;
static int terminate_status = HT_UNDEF;

/*
** libwww calls this after a request has terminated
*/
static int terminate_handler( HTRequest *request, HTResponse *response, void *param, int status ) {
	terminate_status = status;
	HTEventList_stopLoop();
	return HT_OK;
}

/*
** progress reports: keep cl_downloadCount up to date
*/
static BOOL HTAlertCallback_progress( HTRequest *request, HTAlertOpcode op, int msgnum, const char *dfault,
									  void *input, HTAlertPar *reply ) {
	if ( op == HT_PROG_READ ) {
		if ( !dl_is_ftp ) {
			Cvar_SetValue( "cl_downloadCount", (float)HTRequest_bytesRead( request ) );
		} else {
			// the FTP data connection does not count raw bytes by default
			if ( !HTNet_rawBytesCount( request->net ) ) {
				Com_DPrintf( "Force raw byte count on request->net %p\n", request->net );
				HTFTP_setRawBytesCount( request );
			}
			Cvar_SetValue( "cl_downloadCount", (float)HTFTP_getDNetRawBytesCount( request ) );
		}
	}
	return YES;
}

static BOOL HTAlertCallback_confirm( HTRequest *request, HTAlertOpcode op, int msgnum, const char *dfault,
									 void *input, HTAlertPar *reply ) {
	if ( msgnum == HT_MSG_FILE_REPLACE ) {
		Com_Printf( "Replace existing download target file\n" );
		return YES;
	}
	Com_Printf( "Aborting, unknown libwww confirm message id: %d\n", msgnum );
	HTEventList_stopLoop();
	return NO;
}

static BOOL HTAlertCallback_prompt( HTRequest *request, HTAlertOpcode op, int msgnum, const char *dfault,
									void *input, HTAlertPar *reply ) {
	Com_Printf( "Aborting, libwww prompt message id: %d (prompted for a login/password?)\n", msgnum );
	HTEventList_stopLoop();
	return NO;
}

/*
===============
DL_InitDownload
===============
*/
void DL_InitDownload( void ) {
	if ( dl_initialized ) {
		return;
	}

	// a client profile without the persistent cache
	HTProfile_newNoCacheClient( APP_NAME, APP_VERSION );

	HTAlertInit();
	HTAlert_setInteractive( YES );

	HTPrint_setCallback( Com_VPrintf );
	HTTrace_setCallback( Com_VPrintf );

	// our own filter to catch the end of a request
	HTNet_addAfter( terminate_handler, NULL, NULL, HT_ALL, HT_FILTER_LAST );

	HTAlert_add( HTAlertCallback_progress, HT_A_PROGRESS );
	HTAlert_add( HTAlertCallback_confirm, HT_A_CONFIRM );
	HTAlert_add( HTAlertCallback_prompt, HT_A_PROMPT | HT_A_SECRET | HT_A_USER_PW );

	Com_Printf( "Client download subsystem initialized\n" );
	dl_initialized = 1;
}

/*
===============
DL_Shutdown
===============
*/
void DL_Shutdown( void ) {
	if ( !dl_initialized ) {
		return;
	}

	dl_initialized = 0;
}

/*
===============
DL_BeginDownload

inspired from http://www.w3.org/Library/Examples/LoadToFile.c
===============
*/
int DL_BeginDownload( const char *localName, const char *remoteName, int debug ) {
	char *access = NULL;
	char *url = NULL;
	char *login = NULL;
	char *path = NULL;
	char *ptr = NULL;
	char *passwd = NULL;
	HTBasic *basic;

	if ( dl_running ) {
		Com_Printf( "ERROR: DL_BeginDownload called with a download request already active\n" );
		return 0;
	}

	terminate_status = HT_UNDEF;

	if ( !localName || !remoteName ) {
		Com_DPrintf( "Empty download URL or empty local file name\n" );
		return 0;
	}

	DL_InitDownload();

	// FTP servers may be slow to answer, don't time out on them
	access = HTParse( remoteName, "", PARSE_ACCESS );
	if ( !_stricmp( access, "ftp" ) ) {
		dl_is_ftp = 1;
		HTHost_setEventTimeout( -1 );
	} else {
		dl_is_ftp = 0;
		HTHost_setEventTimeout( 30000 );
	}

	dl_request = HTRequest_new();

	// HTTP Basic Auth: send the credentials from a http://login:passwd@host/ URL up front
	if ( !_stricmp( access, "http" ) ) {
		login = HTParse( remoteName, "", PARSE_HOST );
		path = HTParse( remoteName, "", PARSE_PATH + PARSE_PUNCTUATION );
		ptr = strchr( login, '@' );
		if ( ptr ) {
			*ptr = '\0';
			passwd = strchr( login, ':' );
			if ( passwd ) {
				*passwd = '\0';
				passwd++;
				HTUnEscape( passwd );
			}
			HTUnEscape( login );

			basic = HTBasic_new();
			StrAllocCopy( basic->uid, login );
			StrAllocCopy( basic->pw, passwd );
			basic_credentials( dl_request, basic );
			HTBasic_delete( basic );

			// the URL without the credentials
			url = (char *)HT_MALLOC( 7 + strlen( ptr + 1 ) + strlen( path ) + 1 );
			sprintf( url, "http://%s%s", ptr + 1, path );
			Com_DPrintf( "HTTP Basic Auth - %s %s %s\n", login, passwd, url );
			HT_FREE( login );
			HT_FREE( path );
		} else {
			StrAllocCopy( url, remoteName );
		}
	} else {
		StrAllocCopy( url, remoteName );
	}
	HT_FREE( access );

	FS_CreatePath( (char *)localName );

	// start the load
	if ( HTLoadToFile( url, dl_request, localName ) != YES ) {
		Com_DPrintf( "HTLoadToFile failed\n" );
		HT_FREE( url );
		HTProfile_delete();
		return 0;
	}
	HT_FREE( url );

	// the UI shows the URL with the login and password masked
	access = HTParse( remoteName, "", PARSE_ACCESS );
	login = HTParse( remoteName, "", PARSE_HOST );
	path = HTParse( remoteName, "", PARSE_PATH + PARSE_PUNCTUATION );
	ptr = strchr( login, '@' );
	if ( ptr ) {
		Cvar_Set( "cl_downloadName", va( "%s://*:*%s%s", access, ptr, path ) );
	} else {
		Cvar_Set( "cl_downloadName", remoteName );
	}
	HT_FREE( path );
	HT_FREE( login );
	HT_FREE( access );

	if ( dl_is_ftp ) {
		HTHost_setEventTimeout( 30000 );
	}

	HTEventList_init( dl_request );

	dl_running = 1;

	return 1;
}

/*
===============
DL_DownloadLoop

maintain a download in progress
===============
*/
dlStatus_t DL_DownloadLoop( void ) {
	if ( !dl_running ) {
		Com_DPrintf( "DL_DownloadLoop: unexpected call with dl_running == qfalse\n" );
		return DL_DONE;
	}

	if ( HTEventList_pump() ) {
		return DL_CONTINUE;
	}

	// the request has terminated
	HTEventList_unregisterAll();
	HTHost_setEventTimeout( -1 );
	HTRequest_delete( dl_request );
	dl_request = NULL;
	dl_running = 0;
	Cvar_Set( "ui_dl_running", "0" );

	if ( terminate_status < 0 ) {
		Com_DPrintf( "DL_DownloadLoop: request terminated with failure status %d\n", terminate_status );
		return DL_FAILED;
	}

	return DL_DONE;
}
