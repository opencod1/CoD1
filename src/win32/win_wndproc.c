#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "../qcommon/qcommon.h"
#include "../qcommon/win_vars.h"
#include "../ui_mp/keycodes.h"
#include "../universal/com_sndalias.h"

int s_altTabDisabled;

void WIN_DisableAltTab( void ) {
	if ( s_altTabDisabled ) {
		return;
	}

	if ( !Q_stricmp( Cvar_VariableString( "arch" ), "winnt" ) ) {
		RegisterHotKey( NULL, 0, MOD_ALT, VK_TAB );
	} else {
		BOOL old;

		SystemParametersInfoA( SPI_SETSCREENSAVERRUNNING, 1, &old, 0 );
	}
	s_altTabDisabled = 1;
}

void WIN_EnableAltTab( void ) {
	if ( !s_altTabDisabled ) {
		return;
	}

	if ( !Q_stricmp( Cvar_VariableString( "arch" ), "winnt" ) ) {
		UnregisterHotKey( NULL, 0 );
	} else {
		BOOL old;

		SystemParametersInfoA( SPI_SETSCREENSAVERRUNNING, 0, &old, 0 );
	}
	s_altTabDisabled = 0;
}

int VID_AppActivate( int fActive, int minimized ) {
	int result;

	g_wv.isMinimized = minimized;
	Key_ClearStates();
	result = 0;
	if ( !fActive || g_wv.isMinimized ) {
		g_wv.activeApp = 0;
		in_appactive = 0;
		if ( s_wmv.mouseInitialized ) {
			if ( s_wmv.mouseActive ) {
				s_wmv.mouseActive = 0;
				return IN_DeactivateWin32Mouse();
			}
		}
	} else {
		result = 1;
		g_wv.activeApp = 1;
		in_appactive = 1;
	}
	return result;
}

/* the keys for a virtual key without and with the extended bit */
static unsigned char s_vkToKey[0x92 * 2] = {
	0x00,0x00, K_MOUSE1,K_MOUSE1, K_MOUSE2,K_MOUSE2, 0x00,0x00, K_MOUSE3,K_MOUSE3, K_MOUSE4,K_MOUSE4, K_MOUSE5,K_MOUSE5, 0x00,0x00,
	K_BACKSPACE,K_BACKSPACE, 0x09,0x09, 0x00,0x00, 0x00,0x00, K_KP_5,0x00, 0x0D,K_KP_ENTER, 0x00,0x00, 0x00,0x00,
	K_SHIFT,K_SHIFT, K_CTRL,K_CTRL, K_ALT,K_ALT, K_PAUSE,K_PAUSE, K_CAPSLOCK,K_CAPSLOCK, 0x00,0x00, 0x00,0x00, 0x00,0x00,
	0x00,0x00, 0x00,0x00, 0x00,0x00, 0x1B,0x1B, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
	0x20,0x20, K_KP_PGUP,K_PGUP, K_KP_PGDN,K_PGDN, K_KP_END,K_END, K_KP_HOME,K_HOME, K_KP_LEFTARROW,K_LEFTARROW, K_KP_UPARROW,K_UPARROW, K_KP_RIGHTARROW,K_RIGHTARROW,
	K_KP_DOWNARROW,K_DOWNARROW, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, K_KP_INS,K_INS, K_KP_DEL,K_DEL, 0x00,0x00,
	0x30,0x30, 0x31,0x31, 0x32,0x32, 0x33,0x33, 0x34,0x34, 0x35,0x35, 0x36,0x36, 0x37,0x37,
	0x38,0x38, 0x39,0x39, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
	0x00,0x00, 0x61,0x41, 0x62,0x42, 0x63,0x43, 0x64,0x44, 0x65,0x45, 0x66,0x46, 0x67,0x47,
	0x68,0x48, 0x69,0x49, 0x6A,0x4A, 0x6B,0x4B, 0x6C,0x4C, 0x6D,0x4D, 0x6E,0x4E, 0x6F,0x4F,
	0x70,0x50, 0x71,0x51, 0x72,0x52, 0x73,0x53, 0x74,0x54, 0x75,0x55, 0x76,0x56, 0x77,0x57,
	0x78,0x58, 0x79,0x59, 0x7A,0x5A, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
	K_KP_INS,K_KP_INS, K_KP_END,K_KP_END, K_KP_DOWNARROW,K_KP_DOWNARROW, K_KP_PGDN,K_KP_PGDN, K_KP_LEFTARROW,K_KP_LEFTARROW, K_KP_5,K_KP_5, K_KP_RIGHTARROW,K_KP_RIGHTARROW, K_KP_HOME,K_KP_HOME,
	K_KP_UPARROW,K_KP_UPARROW, K_KP_PGUP,K_KP_PGUP, K_KP_STAR,K_KP_STAR, K_KP_PLUS,K_KP_PLUS, 0x00,0x00, K_KP_MINUS,K_KP_MINUS, K_KP_DEL,K_KP_DEL, K_KP_SLASH,K_KP_SLASH,
	K_F1,K_F1, K_F2,K_F2, K_F3,K_F3, K_F4,K_F4, K_F5,K_F5, K_F6,K_F6, K_F7,K_F7, K_F8,K_F8,
	K_F9,K_F9, K_F10,K_F10, K_F11,K_F11, K_F12,K_F12, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
	0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
	0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00,
	K_KP_NUMLOCK,K_KP_NUMLOCK, 0x00,0x00
};

/* the characters above 0x7F that are keys, and their key numbers */
static unsigned char s_charFixup[] = {
	0xB5,0x80, 0xBF,0x81, 0xDF,0x82, 0xE0,0x83, 0xE1,0x84, 0xE4,0x85, 0xE5,0x86,
	0xE6,0x87, 0xE7,0x88, 0xE8,0x89, 0xE9,0x8A, 0xEC,0x8B, 0xF1,0x8C, 0xF2,0x8D,
	0xF3,0x8E, 0xF6,0x8F, 0xF8,0x90, 0xF9,0x91, 0xFA,0x92, 0xFC,0x93, 0x00,0x00
};

/*
=================
MapKey

Map from windows to quake keynums
=================
*/
byte MapKey( unsigned int uCode, int lParam ) {
	unsigned int key;
	int i;

	if ( ( lParam & 0x00FF0000 ) == 0x00290000 ) {
		return 126;
	}

	if ( uCode > 0 && uCode <= 0x91 ) {
		key = s_vkToKey[2 * uCode + ( ( lParam >> 24 ) & 1 )];
		if ( key ) {
			return (byte) key;
		}
	}

	key = MapVirtualKeyA( uCode, 2 ) & 0xFF;
	if ( key > 0x7F ) {
		for ( i = 0; s_charFixup[2 * i]; ++i ) {
			if ( key == s_charFixup[2 * i] ) {
				key = s_charFixup[2 * i + 1];
				break;
			}
		}
	}
	return (byte) key;
}

cvar_t *r_fullscreen;
WinVars_t g_wv;
int s_mswheelRollMsg;
cvar_t *vid_xpos;
cvar_t *vid_ypos;

#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL   0x020A
#endif

LRESULT CALLBACK MainWndProc( HWND hWnd, UINT Msg, WPARAM wParam,
                              LPARAM lParam ) {
	SetThreadExecutionState( ES_DISPLAY_REQUIRED );

	if ( Msg == (UINT) s_mswheelRollMsg ) {
		if ( (int) wParam > 0 ) {
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELUP, 1, 0, 0 );
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELUP, 0, 0, 0 );
		} else {
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELDOWN, 1, 0, 0 );
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELDOWN, 0, 0, 0 );
		}
		return DefWindowProc( hWnd, Msg, wParam, lParam );
	}

	switch ( Msg ) {
	case WM_MOUSEWHEEL:
		if ( (short) HIWORD( wParam ) > 0 ) {
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELUP, 1, 0, 0 );
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELUP, 0, 0, 0 );
		} else {
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELDOWN, 1, 0, 0 );
			Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, K_MWHEELDOWN, 0, 0, 0 );
		}
		break;

	case WM_CREATE:
		g_wv.hWnd = (void *) hWnd;
		MSS_SetDirectSoundHWND( (void *) hWnd );
		vid_xpos     = Cvar_Get( "vid_xpos", "3", CVAR_ARCHIVE );
		vid_ypos     = Cvar_Get( "vid_ypos", "22", CVAR_ARCHIVE );
		r_fullscreen = Cvar_Get( "r_fullscreen", "1",
		                         CVAR_ARCHIVE | CVAR_LATCH );
		s_mswheelRollMsg = (int) RegisterWindowMessage( "MSWHEEL_ROLLMSG" );
		if ( r_fullscreen->integer ) {
			WIN_DisableAltTab();
		} else {
			WIN_EnableAltTab();
		}
		break;

	case WM_DESTROY:
		g_wv.hWnd = NULL;
		if ( r_fullscreen->integer ) {
			WIN_EnableAltTab();
		}
		break;

	case WM_CLOSE:
		Cbuf_AddText( "quit" );
		break;

	case WM_ACTIVATE:
		{
			int fActive, fMinimized;

			fActive = LOWORD( wParam );
			fMinimized = (BOOL) HIWORD( wParam );

			VID_AppActivate( fActive != WA_INACTIVE, fMinimized );
		}
		break;

	case WM_MOVE:
		{
			int  xPos, yPos;
			RECT r;
			LONG style;

			if ( !r_fullscreen->integer ) {
				xPos = (short) LOWORD( lParam );
				yPos = (short) HIWORD( lParam );

				r.left   = 0;
				r.top    = 0;
				r.right  = 1;
				r.bottom = 1;

				style = GetWindowLong( hWnd, GWL_STYLE );
				AdjustWindowRect( &r, style, FALSE );

				Cvar_SetValue( "vid_xpos", (float) ( xPos + r.left ) );
				Cvar_SetValue( "vid_ypos", (float) ( yPos + r.top ) );
				vid_xpos->modified = qfalse;
				vid_ypos->modified = qfalse;
				if ( g_wv.activeApp ) {
					in_appactive = 1;
				}
			}
		}
		break;

	case WM_POWERBROADCAST:
		if ( wParam == 0 || wParam == 1 ) {
			return 0x424D5144;
		}
		break;

	case WM_LBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_RBUTTONDOWN:
	case WM_RBUTTONUP:
	case WM_MBUTTONDOWN:
	case WM_MBUTTONUP:
	case WM_MOUSEMOVE:
		{
			int temp;

			temp = 0;

			if ( wParam & MK_LBUTTON ) {
				temp |= 1;
			}
			if ( wParam & MK_RBUTTON ) {
				temp |= 2;
			}
			if ( wParam & MK_MBUTTON ) {
				temp |= 4;
			}

			IN_MouseEvent( temp );
		}
		break;

	case WM_SYSCOMMAND:
		if ( wParam == SC_SCREENSAVE ) {
			return 0;
		}
		break;

	case WM_SYSKEYDOWN:
		if ( wParam == 13 ) {
			if ( cls.state != CA_LOADING && r_fullscreen ) {
				Cvar_SetValue( "r_fullscreen", !r_fullscreen->integer );
				Cbuf_AddText( "vid_restart\n" );
			}
			return 0;
		}
		/* fall through */
	case WM_KEYDOWN:
		{
			byte key = MapKey( (UINT) wParam, (int) lParam );
			if ( key ) {
				Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, key, 1, 0, 0 );
			}
		}
		break;

	case WM_SYSKEYUP:
	case WM_KEYUP:
		{
			byte key = MapKey( (UINT) wParam, (int) lParam );
			if ( key ) {
				Sys_QueEvent( g_wv.sysMsgTime, SE_KEY, key, 0, 0, 0 );
			}
		}
		break;

	case WM_CHAR:
		Sys_QueEvent( g_wv.sysMsgTime, SE_CHAR, (int) wParam, 0, 0, 0 );
		break;

	default:
		break;
	}

	return DefWindowProc( hWnd, Msg, wParam, lParam );
}
