/*
 * win_vars.h -- the state of the window and the mouse
 *
 * Include windows.h first.
 */
#ifndef __WIN_VARS_H__
#define __WIN_VARS_H__

typedef struct {
	HINSTANCE       reflib_library;
	int             reflib_active;
	HWND            hWnd;
	HINSTANCE       hInstance;
	int             activeApp;
	int             isMinimized;
	OSVERSIONINFOA  osversion;
	unsigned int    sysMsgTime;
} WinVars_t;

extern WinVars_t g_wv;


extern int in_appactive;
extern int networkingEnabled;
extern void *g_splashWnd;   /* the splash window (HWND) */

typedef struct {
	int             oldButtonState;
	int             mouseActive;        /* qboolean */
	int             mouseInitialized;   /* qboolean */
} WinMouseVars_t;
extern WinMouseVars_t s_wmv;

#endif /* __WIN_VARS_H__ */
