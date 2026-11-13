/*
 * dl_public.h -- HTTP/FTP downloads (dl_main.c, on W3C libwww).
 */

#ifndef __DL_PUBLIC_H__
#define __DL_PUBLIC_H__

typedef enum {
	DL_CONTINUE,
	DL_DONE,
	DL_FAILED
} dlStatus_t;

void DL_InitDownload( void );
void DL_Shutdown( void );

// returns 1 if the download was started
int DL_BeginDownload( const char *localName, const char *remoteName, int debug );

// called every frame while a download is running
dlStatus_t DL_DownloadLoop( void );

#endif
