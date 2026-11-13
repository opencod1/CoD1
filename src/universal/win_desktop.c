// win_desktop.c -- puts the desktop back before a fatal error box is shown: the display mode
// is restored, our own windows are hidden and the gamma ramp is made linear

#include <windows.h>
#include <string.h>

#define MAX_HIDDEN_WINDOWS 4

HWND	sys_hiddenWindows[MAX_HIDDEN_WINDOWS];
int		sys_hiddenWindowCount;

/*
==================
Sys_HideWindowProc

Hides a visible top level window of the game thread
==================
*/
static BOOL CALLBACK Sys_HideWindowProc( HWND hwnd, LPARAM lParam ) {
	char	title[1024];
	LONG	style;
	LONG	exStyle;

	if ( GetWindowTextA( hwnd, title, sizeof( title ) ) && strcmp( title, "Call of Duty Multiplayer" ) ) {
		return TRUE;
	}

	style = GetWindowLongA( hwnd, GWL_STYLE );
	exStyle = GetWindowLongA( hwnd, GWL_EXSTYLE );
	if ( style & WS_VISIBLE ) {
		sys_hiddenWindows[sys_hiddenWindowCount++] = hwnd;
		SetWindowLongA( hwnd, GWL_STYLE, style & ~WS_VISIBLE );
		SetWindowLongA( hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_TOPMOST );
	}

	return TRUE;
}

/*
==================
Sys_RestoreDesktop
==================
*/
void Sys_RestoreDesktop( void ) {
	WORD	ramp[3][256];
	HWND	desktop;
	HDC		hDC;
	WORD	i;

	ChangeDisplaySettingsA( NULL, 0 );
	EnumThreadWindows( GetCurrentThreadId(), Sys_HideWindowProc, 0 );

	// linear gamma ramp
	desktop = GetDesktopWindow();
	hDC = GetDC( desktop );
	for ( i = 0; i < 256; i++ ) {
		ramp[0][i] = i * 0x101;
		ramp[1][i] = i * 0x101;
		ramp[2][i] = i * 0x101;
	}
	SetDeviceGammaRamp( hDC, ramp );
	ReleaseDC( desktop, hDC );
}
