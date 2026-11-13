#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "../qcommon/qcommon.h"
#include "../qcommon/win_vars.h"

#define CVAR_INTEGER( p )   ( (p) ? (p)->integer : 0 )

#ifdef SINGLEPLAYER
#define SYSCON_DEFAULT_WIDTH    540
#else
#define SYSCON_WIDTH            620     /* also the layout ConWndProc scales from */
#endif
#define SYSCON_DEFAULT_HEIGHT   450

#define COPY_ID                 1
#define QUIT_ID                 2
#define CLEAR_ID                3
#define ERRORBOX_ID             10
#define EDIT_ID                 100
#define INPUT_ID                101

#define CONSOLE_BG_COLOR        0x00647556
#define ERRORBOX_BG_COLOR       0x00808080

#define CONSOLE_WINDOW_STYLE    ( WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX )

typedef struct {
	HWND        hWnd;
	HWND        hwndBuffer;
	HWND        hwndButtonClear;
	HWND        hwndButtonCopy;
	HWND        hwndButtonQuit;
	HWND        hwndErrorBox;
	HWND        hwndErrorText;

	HBITMAP     hbmLogo;
	HBITMAP     hbmClearBitmap;

	HBRUSH      hbrEditBackground;
	HBRUSH      hbrErrorBackground;

	HFONT       hfBufferFont;
	HFONT       hfButtonFont;

	HWND        hwndInputLine;

	char        errorString[512];
	char        consoleText[512];
	char        returnedText[512];

	int         visLevel;
	int         quitOnClose;
	int         windowWidth;
	int         windowHeight;

	WNDPROC     SysInputLineWndProc;

	int         timePolarity;
} WinConData;

void               *g_splashWnd;   /* the splash window (HWND) */

static WinConData   s_wcd;

static int          s_totalChars;

static LRESULT CALLBACK ConWndProc( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam ) {
	char    *cmdString;
	int     cx, cy;
	float   sx;
	int     x, y, w, h;

	switch ( uMsg ) {

	case WM_SIZE:
		cx = (int) LOWORD( lParam );
		cy = (int) HIWORD( lParam );

		x = 5;
		y = 40;
		w = cx - 15;
		h = cy - 100;
		SetWindowPos( s_wcd.hwndBuffer, NULL, x, y, w, h, 0 );

		y = y + h + 8;
		h = 20;
		SetWindowPos( s_wcd.hwndInputLine, NULL, x, y, w, h, 0 );

		y = y + h + 4;
#ifdef SINGLEPLAYER
		sx = (float) cx / SYSCON_DEFAULT_WIDTH;
#else
		sx = (float) cx / SYSCON_WIDTH;
#endif
		w = (int) ( 72 * sx );
		h = 24;
		SetWindowPos( s_wcd.hwndButtonCopy, NULL, x, y, w, h, 0 );

		x = x + w + 2;
		SetWindowPos( s_wcd.hwndButtonClear, NULL, x, y, w, h, 0 );

		x = cx - 15 - w;
		SetWindowPos( s_wcd.hwndButtonQuit, NULL, x, y, w, h, 0 );

		s_wcd.windowWidth  = cx;
		s_wcd.windowHeight = cy;
		break;

	case WM_ACTIVATE:
		if ( LOWORD( wParam ) != WA_INACTIVE ) {
			SetFocus( s_wcd.hwndInputLine );
		}
#ifdef SINGLEPLAYER
		if ( !com_viewlog )
#else
		if ( !com_dedicated || CVAR_INTEGER( com_dedicated ) || !com_viewlog )
#endif
		{
			break;
		}
		if ( CVAR_INTEGER( com_viewlog ) == 1 ) {
			if ( HIWORD( wParam ) ) {
				Cvar_Set( "viewlog", "2" );
			}
		} else if ( CVAR_INTEGER( com_viewlog ) == 2 ) {
			if ( !HIWORD( wParam ) ) {
				Cvar_Set( "viewlog", "1" );
			}
		}
		break;

	case WM_CLOSE:
#ifndef SINGLEPLAYER
		if ( com_dedicated && CVAR_INTEGER( com_dedicated ) ) {
			cmdString = CopyStringInternal( "quit" );
			Sys_QueEvent( 0, SE_CONSOLE, 0, 0, (int) strlen( cmdString ) + 1, cmdString );
			return 0;
		}
#endif
		if ( s_wcd.quitOnClose ) {
			PostQuitMessage( 0 );
			return 0;
		}
		s_wcd.quitOnClose = 0;
		if ( s_wcd.visLevel ) {
			s_wcd.visLevel = 0;
			if ( s_wcd.hWnd ) {
				ShowWindow( s_wcd.hWnd, SW_HIDE );
			}
		}
		Cvar_Set( "viewlog", "0" );
		return 0;

	case WM_CTLCOLORSTATIC:
		if ( (HWND) lParam == s_wcd.hwndBuffer ) {
			SetBkColor( (HDC) wParam, CONSOLE_BG_COLOR );
			SetTextColor( (HDC) wParam, 0x00FFFFFF );
			return (LRESULT) s_wcd.hbrEditBackground;
		} else if ( (HWND) lParam == s_wcd.hwndErrorBox ) {
			if ( s_wcd.timePolarity & 1 ) {
				SetBkColor( (HDC) wParam, ERRORBOX_BG_COLOR );
				SetTextColor( (HDC) wParam, 0x000000FF );
			} else {
				SetBkColor( (HDC) wParam, ERRORBOX_BG_COLOR );
				SetTextColor( (HDC) wParam, 0x00000000 );
			}
			return (LRESULT) s_wcd.hbrErrorBackground;
		}
		break;

	case WM_COMMAND:
		if ( wParam == COPY_ID ) {
			SendMessage( s_wcd.hwndBuffer, EM_SETSEL, 0, (LPARAM) -1 );
			SendMessage( s_wcd.hwndBuffer, WM_COPY, 0, 0 );
		} else if ( wParam == QUIT_ID ) {
			if ( s_wcd.quitOnClose ) {
				PostQuitMessage( 0 );
			} else {
				cmdString = CopyStringInternal( "quit" );
				Sys_QueEvent( 0, SE_CONSOLE, 0, 0, (int) strlen( cmdString ) + 1, cmdString );
			}
		} else if ( wParam == CLEAR_ID ) {
			SendMessage( s_wcd.hwndBuffer, EM_SETSEL, 0, (LPARAM) -1 );
			SendMessage( s_wcd.hwndBuffer, EM_REPLACESEL, 0, (LPARAM) "" );
			UpdateWindow( s_wcd.hwndBuffer );
		}
		break;

	case WM_CREATE:
		s_wcd.hbrEditBackground  = CreateSolidBrush( CONSOLE_BG_COLOR );
		s_wcd.hbrErrorBackground = CreateSolidBrush( ERRORBOX_BG_COLOR );
		SetTimer( hWnd, 1, 1000, NULL );
		break;

	case WM_ERASEBKGND:
		return DefWindowProc( hWnd, uMsg, wParam, lParam );

	case WM_TIMER:
		if ( wParam == 1 ) {
			s_wcd.timePolarity = !s_wcd.timePolarity;
			if ( s_wcd.hwndErrorBox ) {
				InvalidateRect( s_wcd.hwndErrorBox, NULL, FALSE );
			}
		}
		break;
	}

	return DefWindowProc( hWnd, uMsg, wParam, lParam );
}

static LRESULT CALLBACK InputLineWndProc( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam ) {
	char    inputBuffer[1024];

	switch ( uMsg ) {

	case WM_KILLFOCUS:
		if ( (HWND) wParam == s_wcd.hWnd || (HWND) wParam == s_wcd.hwndErrorBox ) {
			SetFocus( hWnd );
			return 0;
		}
		break;

	case WM_CHAR:
		if ( wParam == VK_RETURN ) {
			GetWindowText( s_wcd.hwndInputLine, inputBuffer, sizeof( inputBuffer ) );
			strncat( s_wcd.consoleText, inputBuffer,
			         507 - strlen( s_wcd.consoleText ) );
			strcat( s_wcd.consoleText, "\n" );
			SetWindowText( s_wcd.hwndInputLine, "" );
			Conbuf_AppendText( va( "]%s\n", inputBuffer ) );
			return 0;
		}
		break;
	}

	return CallWindowProc( s_wcd.SysInputLineWndProc, hWnd, uMsg, wParam, lParam );
}

void Sys_CreateConsole( void ) {
	WNDCLASS    wc;
	RECT        rect;
	HDC         hDC;
	int         swidth, sheight;
	int         nHeight;

	memset( &wc, 0, sizeof( wc ) );
	wc.style         = 0;
	wc.lpfnWndProc   = (WNDPROC) ConWndProc;
	wc.cbClsExtra    = 0;
	wc.cbWndExtra    = 0;
	wc.hInstance     = (HINSTANCE) g_wv.hInstance;
	wc.hIcon         = LoadIcon( (HINSTANCE) g_wv.hInstance, MAKEINTRESOURCE( 1 ) );
	wc.hCursor       = LoadCursor( NULL, IDC_ARROW );
	wc.hbrBackground = (HBRUSH) COLOR_WINDOW;
	wc.lpszMenuName  = NULL;
	wc.lpszClassName = CONSOLE_WINDOW_CLASS;

	if ( !RegisterClass( &wc ) ) {
		return;
	}

	rect.left   = 0;
#ifdef SINGLEPLAYER
	rect.right  = SYSCON_DEFAULT_WIDTH;
#else
	rect.right  = SYSCON_WIDTH;
#endif
	rect.top    = 0;
	rect.bottom = SYSCON_DEFAULT_HEIGHT;
	AdjustWindowRect( &rect, CONSOLE_WINDOW_STYLE, FALSE );

	hDC     = GetDC( GetDesktopWindow() );
	swidth  = GetDeviceCaps( hDC, HORZRES );
	sheight = GetDeviceCaps( hDC, VERTRES );
	ReleaseDC( GetDesktopWindow(), hDC );

	s_wcd.windowWidth  = rect.right - rect.left + 1;
	s_wcd.windowHeight = rect.bottom - rect.top + 1;

	s_wcd.hWnd = CreateWindowEx( 0,
	                             CONSOLE_WINDOW_CLASS,
	                             CONSOLE_WINDOW_TITLE,
	                             CONSOLE_WINDOW_STYLE,
	                             ( swidth - 600 ) / 2,
	                             ( sheight - SYSCON_DEFAULT_HEIGHT ) / 2,
	                             rect.right - rect.left + 1,
	                             rect.bottom - rect.top + 1,
	                             NULL, NULL,
	                             (HINSTANCE) g_wv.hInstance, NULL );
	if ( s_wcd.hWnd == NULL ) {
		return;
	}

	hDC     = GetDC( s_wcd.hWnd );
	nHeight = -MulDiv( 8, GetDeviceCaps( hDC, LOGPIXELSY ), 72 );
	s_wcd.hfBufferFont = CreateFont( nHeight, 0, 0, 0, FW_LIGHT, 0, 0, 0,
	                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
	                                 CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
	                                 FF_MODERN | FIXED_PITCH, "Courier New" );
	ReleaseDC( s_wcd.hWnd, hDC );

	s_wcd.hwndInputLine = CreateWindowEx( 0, "edit", NULL,
	                                      WS_CHILD | WS_VISIBLE | WS_BORDER |
	                                      ES_LEFT | ES_AUTOHSCROLL,
#ifdef SINGLEPLAYER
	                                      6, 400, 528, 20,
#else
	                                      6, 400, 608, 20,
#endif
	                                      s_wcd.hWnd, (HMENU) INPUT_ID,
	                                      (HINSTANCE) g_wv.hInstance, NULL );

	s_wcd.hwndButtonCopy = CreateWindowEx( 0, "button", NULL,
	                                       WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
	                                       5, 425, 72, 24,
	                                       s_wcd.hWnd, (HMENU) COPY_ID,
	                                       (HINSTANCE) g_wv.hInstance, NULL );
	SendMessage( s_wcd.hwndButtonCopy, WM_SETTEXT, 0, (LPARAM) "copy" );

	s_wcd.hwndButtonClear = CreateWindowEx( 0, "button", NULL,
	                                        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
	                                        82, 425, 72, 24,
	                                        s_wcd.hWnd, (HMENU) CLEAR_ID,
	                                        (HINSTANCE) g_wv.hInstance, NULL );
	SendMessage( s_wcd.hwndButtonClear, WM_SETTEXT, 0, (LPARAM) "clear" );

	s_wcd.hwndButtonQuit = CreateWindowEx( 0, "button", NULL,
	                                       WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
#ifdef SINGLEPLAYER
	                                       462, 425, 72, 24,
#else
	                                       542, 425, 72, 24,
#endif
	                                       s_wcd.hWnd, (HMENU) QUIT_ID,
	                                       (HINSTANCE) g_wv.hInstance, NULL );
	SendMessage( s_wcd.hwndButtonQuit, WM_SETTEXT, 0, (LPARAM) "quit" );

	s_wcd.hwndBuffer = CreateWindowEx( 0, "edit", NULL,
	                                   WS_CHILD | WS_VISIBLE | WS_BORDER |
	                                   WS_VSCROLL | ES_MULTILINE |
	                                   ES_AUTOVSCROLL | ES_READONLY,
#ifdef SINGLEPLAYER
	                                   6, 70, 526, 324,
#else
	                                   6, 70, 606, 324,
#endif
	                                   s_wcd.hWnd, (HMENU) EDIT_ID,
	                                   (HINSTANCE) g_wv.hInstance, NULL );
	SendMessage( s_wcd.hwndBuffer, WM_SETFONT, (WPARAM) s_wcd.hfBufferFont, 0 );

	s_wcd.SysInputLineWndProc =
	        (WNDPROC) SetWindowLong( s_wcd.hwndInputLine, GWL_WNDPROC,
	                                 (LONG) InputLineWndProc );
	SendMessage( s_wcd.hwndInputLine, WM_SETFONT, (WPARAM) s_wcd.hfBufferFont, 0 );

	SetFocus( s_wcd.hwndInputLine );

	s_wcd.visLevel = 0;
}

void Sys_DestroyConsole( void ) {
	if ( s_wcd.hWnd ) {
		ShowWindow( s_wcd.hWnd, SW_HIDE );
		CloseWindow( s_wcd.hWnd );
		DestroyWindow( s_wcd.hWnd );
		s_wcd.hWnd = NULL;
	}
}

void Sys_ShowConsole( int visLevel, int quitOnClose ) {
	s_wcd.quitOnClose = quitOnClose;

	if ( visLevel == s_wcd.visLevel ) {
		return;
	}
	s_wcd.visLevel = visLevel;

	if ( !s_wcd.hWnd ) {
		return;
	}

	switch ( visLevel ) {
	case 0:
		ShowWindow( s_wcd.hWnd, SW_HIDE );
		break;
	case 1:
		ShowWindow( s_wcd.hWnd, SW_SHOWNORMAL );
		SendMessage( s_wcd.hwndBuffer, EM_LINESCROLL, 0, 0xffff );
		break;
	case 2:
		ShowWindow( s_wcd.hWnd, SW_MINIMIZE );
		break;
	default:
		Sys_Error( "Invalid visLevel %d sent to Sys_ShowConsole\n", visLevel );
		break;
	}
}

char *Sys_ConsoleInput( void ) {
	if ( !s_wcd.consoleText[0] ) {
		return NULL;
	}

	strcpy( s_wcd.returnedText, s_wcd.consoleText );
	s_wcd.consoleText[0] = 0;
	return s_wcd.returnedText;
}

void Conbuf_AppendText( const char *msg ) {
	char        buffer[0x8000];
	char        *b = buffer;
	const char  *p;
	int         i = 0;
	int         n;

	if ( strlen( msg ) > 0x3fff ) {
		p = msg + strlen( msg ) - 0x3fff;
	} else {
		p = msg;
	}

	while ( p[i] && (unsigned int) ( b - buffer ) < sizeof( buffer ) - 1 ) {
#ifdef SINGLEPLAYER
		if ( p[i] == '\n' && p[i + 1] == '\r' ) {
			b[0] = '\r';
			b[1] = '\n';
			b += 2;
			i++;
		} else if ( p[i] == '\r' ) {
			b[0] = '\r';
			b[1] = '\n';
			b += 2;
		} else if ( p[i] == '\n' ) {
			b[0] = '\r';
			b[1] = '\n';
			b += 2;
		} else if ( &p[i] && p[i] == '^' && p[i + 1] && p[i + 1] != '^' &&
		            p[i + 1] >= '0' && p[i + 1] <= '7' ) {
			i++;
		} else {
			*b = p[i];
			b++;
		}
#else
		if ( p[i] == '\n' && p[i + 1] == '\r' ) {
			b[0] = '\r';
			b[1] = '\n';
			b += 2;
			i++;
		} else if ( p[i] == '\r' ) {
			b[0] = '\r';
			b[1] = '\n';
			b += 2;
		} else if ( p[i] == '\n' ) {
			b[0] = '\r';
			b[1] = '\n';
			b += 2;
		} else if ( &p[i] && p[i] == '^' && p[i + 1] && p[i + 1] != '^' &&
		            p[i + 1] >= '0' && p[i + 1] <= '9' ) {
			i++;
		} else {
			*b = p[i];
			b++;
		}
#endif
		i++;
	}
	*b = 0;

	n = b - buffer;
	s_totalChars += n;

	if ( (unsigned int) s_totalChars > 0x4000 ) {
		SendMessage( s_wcd.hwndBuffer, EM_SETSEL, 0, (LPARAM) -1 );
		s_totalChars = n;
	} else {
		SendMessage( s_wcd.hwndBuffer, EM_SETSEL, 0xffff, 0xffff );
	}

	SendMessage( s_wcd.hwndBuffer, EM_LINESCROLL, 0, 0xffff );
	SendMessage( s_wcd.hwndBuffer, EM_SCROLLCARET, 0, 0 );
	SendMessage( s_wcd.hwndBuffer, EM_REPLACESEL, 0, (LPARAM) buffer );
}

void Sys_SetErrorText( const char *text ) {
	strncpy( s_wcd.errorString, text, sizeof( s_wcd.errorString ) - 1 );
	s_wcd.errorString[sizeof( s_wcd.errorString ) - 1] = 0;

	if ( s_wcd.hwndErrorBox ) {
		return;
	}

	s_wcd.hwndErrorBox = CreateWindowEx( 0, "static", NULL,
	                                     WS_CHILD | WS_VISIBLE | SS_SUNKEN,
#ifdef SINGLEPLAYER
	                                     6, 5, 526, 60,
#else
	                                     6, 5, 606, 60,
#endif
	                                     s_wcd.hWnd, (HMENU) ERRORBOX_ID,
	                                     (HINSTANCE) g_wv.hInstance, NULL );
	SendMessage( s_wcd.hwndErrorBox, WM_SETFONT, (WPARAM) s_wcd.hfBufferFont, 0 );
	SetWindowText( s_wcd.hwndErrorBox, s_wcd.errorString );

	DestroyWindow( s_wcd.hwndInputLine );
	s_wcd.hwndInputLine = NULL;

	MessageBox( NULL, text, Win_LocalizeRef( "WIN_ERROR" ), MB_ICONERROR );
}

void Sys_CreateSplashWindow( void ) {
	WNDCLASS    wc;
	RECT        rect;
	HBITMAP     bm;
	HWND        image;
	int         swidth, sheight;
	int         w, h;

	memset( &wc, 0, sizeof( wc ) );
	wc.lpfnWndProc   = (WNDPROC) DefWindowProc;
	wc.hInstance     = (HINSTANCE) g_wv.hInstance;
	wc.hIcon         = LoadIcon( (HINSTANCE) g_wv.hInstance, MAKEINTRESOURCE( 1 ) );
	wc.hCursor       = LoadCursor( NULL, IDC_ARROW );
	wc.hbrBackground = (HBRUSH) COLOR_WINDOWFRAME;
	wc.lpszClassName = "CoD Splash Screen";

	if ( !RegisterClass( &wc ) ) {
		return;
	}

	swidth  = GetSystemMetrics( SM_CXFULLSCREEN );
	sheight = GetSystemMetrics( SM_CYFULLSCREEN );

	bm = (HBITMAP) LoadImage( NULL, "cod.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE );
	if ( !bm ) {
		return;
	}

	g_splashWnd = CreateWindowEx( WS_EX_APPWINDOW,
	                              "CoD Splash Screen",
	                              GAME_WINDOW_NAME,
	                              WS_POPUP | WS_BORDER | WS_SYSMENU,
	                              ( swidth - 320 ) / 2,
	                              ( sheight - 100 ) / 2,
	                              320, 100,
	                              NULL, NULL,
	                              (HINSTANCE) g_wv.hInstance, NULL );
	if ( !g_splashWnd ) {
		return;
	}

	image = CreateWindowEx( 0, "Static", NULL,
	                        WS_CHILD | WS_VISIBLE | SS_BITMAP,
	                        0, 0, 320, 100,
	                        (HWND) g_splashWnd, NULL,
	                        (HINSTANCE) g_wv.hInstance, NULL );
	if ( !image ) {
		return;
	}

	SendMessage( image, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM) bm );

	GetWindowRect( image, &rect );
	w = rect.right - rect.left;
	h = rect.bottom - rect.top;
	SetWindowPos( (HWND) g_splashWnd, NULL,
	              ( swidth - w ) / 2,
	              ( sheight - h ) / 2,
	              w, h,
	              SWP_NOZORDER );
}

void Sys_DestroySplashWindow( void ) {
	if ( g_splashWnd ) {
		ShowWindow( (HWND) g_splashWnd, SW_HIDE );
		DestroyWindow( (HWND) g_splashWnd );
		g_splashWnd = NULL;
	}
}

void Sys_ShowSplashWindow( void ) {
	if ( g_splashWnd ) {
		ShowWindow( (HWND) g_splashWnd, SW_SHOW );
		UpdateWindow( (HWND) g_splashWnd );
	}
}

void Sys_HideSplashWindow( void ) {
	if ( g_splashWnd ) {
		ShowWindow( (HWND) g_splashWnd, SW_HIDE );
	}
}
