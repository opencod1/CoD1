#ifndef __WIN_WGL_H__
#define __WIN_WGL_H__

/* the window and the GL context */
typedef struct {
	WNDPROC		wndproc;
	HDC			hDC;
	HGLRC		hGLRC;
	HMODULE		hinstOpenGL;        /* set by QCL_Init */
	qboolean	pixelFormatSet;
	int			desktopBitsPixel;
	int			desktopWidth, desktopHeight;
	qboolean	cdsFullscreen;

	FILE		*log_fp;
} glwstate_t;

extern glwstate_t glw_state;


#ifdef QGL_OWNER
#define QWGLDECL
#else
#define QWGLDECL extern
#endif

QWGLDECL BOOL  ( WINAPI * qwglCopyContext )( HGLRC, HGLRC, UINT );
QWGLDECL HGLRC ( WINAPI * qwglCreateContext )( HDC );
QWGLDECL HGLRC ( WINAPI * qwglCreateLayerContext )( HDC, int );
QWGLDECL BOOL  ( WINAPI * qwglDeleteContext )( HGLRC );
QWGLDECL HGLRC ( WINAPI * qwglGetCurrentContext )( VOID );
QWGLDECL HDC   ( WINAPI * qwglGetCurrentDC )( VOID );
QWGLDECL PROC  ( WINAPI * qwglGetProcAddress )( LPCSTR );
QWGLDECL BOOL  ( WINAPI * qwglMakeCurrent )( HDC, HGLRC );
QWGLDECL BOOL  ( WINAPI * qwglShareLists )( HGLRC, HGLRC );
QWGLDECL BOOL  ( WINAPI * qwglUseFontBitmaps )( HDC, DWORD, DWORD, DWORD );
QWGLDECL BOOL  ( WINAPI * qwglUseFontOutlines )( HDC, DWORD, DWORD, DWORD,
					FLOAT, FLOAT, int, LPGLYPHMETRICSFLOAT );
QWGLDECL BOOL  ( WINAPI * qwglDescribeLayerPlane )( HDC, int, int, UINT,
					LPLAYERPLANEDESCRIPTOR );
QWGLDECL int   ( WINAPI * qwglSetLayerPaletteEntries )( HDC, int, int, int,
					CONST COLORREF * );
QWGLDECL int   ( WINAPI * qwglGetLayerPaletteEntries )( HDC, int, int, int,
					COLORREF * );
QWGLDECL BOOL  ( WINAPI * qwglRealizeLayerPalette )( HDC, int, BOOL );
QWGLDECL BOOL  ( WINAPI * qwglSwapLayerBuffers )( HDC, UINT );

QWGLDECL void *( WINAPI * qwglAllocateMemoryNV )( int, float, float, float );
QWGLDECL void  ( WINAPI * qwglFreeMemoryNV )( void * );
QWGLDECL BOOL  ( WINAPI * qwglSwapIntervalEXT )( int );

/* the driver's own, see renderer/qgl.h */
#if defined( QGL_OWNER ) || defined( QGL_DRIVER_SLOTS )
QWGLDECL BOOL ( WINAPI * dllwglCopyContext )( HGLRC, HGLRC, UINT );
QWGLDECL HGLRC ( WINAPI * dllwglCreateContext )( HDC );
QWGLDECL HGLRC ( WINAPI * dllwglCreateLayerContext )( HDC, int );
QWGLDECL BOOL ( WINAPI * dllwglDeleteContext )( HGLRC );
QWGLDECL HGLRC ( WINAPI * dllwglGetCurrentContext )( VOID );
QWGLDECL HDC ( WINAPI * dllwglGetCurrentDC )( VOID );
QWGLDECL PROC ( WINAPI * dllwglGetProcAddress )( LPCSTR );
QWGLDECL BOOL ( WINAPI * dllwglMakeCurrent )( HDC, HGLRC );
QWGLDECL BOOL ( WINAPI * dllwglShareLists )( HGLRC, HGLRC );
QWGLDECL BOOL ( WINAPI * dllwglUseFontBitmaps )( HDC, DWORD, DWORD, DWORD );
QWGLDECL BOOL ( WINAPI * dllwglUseFontOutlines )( HDC, DWORD, DWORD, DWORD, FLOAT, FLOAT, int, LPGLYPHMETRICSFLOAT );
QWGLDECL BOOL ( WINAPI * dllwglDescribeLayerPlane )( HDC, int, int, UINT, LPLAYERPLANEDESCRIPTOR );
QWGLDECL int ( WINAPI * dllwglSetLayerPaletteEntries )( HDC, int, int, int, CONST COLORREF * );
QWGLDECL int ( WINAPI * dllwglGetLayerPaletteEntries )( HDC, int, int, int, COLORREF * );
QWGLDECL BOOL ( WINAPI * dllwglRealizeLayerPalette )( HDC, int, BOOL );
QWGLDECL BOOL ( WINAPI * dllwglSwapLayerBuffers )( HDC, UINT );
QWGLDECL void * ( WINAPI * dllwglAllocateMemoryNV )( int, float, float, float );
QWGLDECL void ( WINAPI * dllwglFreeMemoryNV )( void * );
QWGLDECL BOOL ( WINAPI * dllwglSwapIntervalEXT )( int );
QWGLDECL const char *( WINAPI * dllwglGetExtensionsStringEXT )( void );
#endif /* QGL_OWNER || QGL_DRIVER_SLOTS */

/* fetched by GLimp_Init */
QWGLDECL const char *( WINAPI * qwglGetExtensionsStringEXT )( void );

#endif
