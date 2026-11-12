#include <windows.h>

#include "../qcommon/qcommon.h"
#include "../qcommon/win_vars.h"

/* DirectInput mouse GUIDs (DEFINE_GUID) */
const unsigned char GUID_SysMouse[16] = { 0x60, 0x2B, 0x1D, 0x6F, 0xA0, 0xD5, 0xCF, 0x11, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 };
const unsigned char GUID_XAxis[16]    = { 0xE0, 0x02, 0x6D, 0xA3, 0xF3, 0xC9, 0xCF, 0x11, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 };
const unsigned char GUID_YAxis[16]    = { 0xE1, 0x02, 0x6D, 0xA3, 0xF3, 0xC9, 0xCF, 0x11, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 };
const unsigned char GUID_ZAxis[16]    = { 0xE2, 0x02, 0x6D, 0xA3, 0xF3, 0xC9, 0xCF, 0x11, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 };

/* MIDI and joystick state */
typedef struct {
	int           numDevices;
	MIDIINCAPS  caps[8];
	HMIDIIN       hMidiIn;
} MidiInfo_t;

MidiInfo_t s_midiInfo;

struct {
	qboolean      avail;
	int           id;
	JOYCAPS     jc;
	int           oldbuttonstate;
	int           oldpovstate;
	JOYINFOEX   ji;
} joy;

cvar_t *in_debugjoystick;
cvar_t *in_mouse;
cvar_t *in_joystick;
cvar_t *joy_threshold;
cvar_t *in_midichannel;
WinMouseVars_t s_wmv;
cvar_t *in_joyBallScale;
cvar_t *in_mididevice;
cvar_t *in_midiport;
cvar_t *in_midi;
int window_center_x;
int window_center_y;
int in_appactive;
cvar_t *in_logitechbug;

void IN_JoyMove( void );
void IN_StartupJoystick( void );
void IN_StartupMIDI( void );
void IN_ShutdownMIDI( void );
void MidiInfo_f( void );

void IN_InitWin32Mouse() {
	;
}

void IN_ShutdownWin32Mouse() {
	;
}

int IN_ActivateWin32Mouse( void ) {
	int width;
	int height;
	int result;
	RECT Rect;

	width  = GetSystemMetrics( 0 );
	height = GetSystemMetrics( 1 );
	GetWindowRect( g_wv.hWnd, &Rect );
	if ( Rect.left < 0 )
		Rect.left = 0;
	if ( Rect.top < 0 )
		Rect.top = 0;
	if ( Rect.right >= width )
		Rect.right = width - 1;
	if ( Rect.bottom >= height - 1 )
		Rect.bottom = height - 1;
	window_center_x = ( Rect.left + Rect.right ) / 2;
	window_center_y = ( Rect.bottom + Rect.top ) / 2;
	SetCursorPos( window_center_x, window_center_y );
	SetCapture( g_wv.hWnd );
	if ( !com_developer->integer )
		ClipCursor( &Rect );
	do
		result = ShowCursor( 0 );
	while ( result >= 0 );
	return result;
}

int IN_DeactivateWin32Mouse() {
	int result;

	if ( !com_developer->integer )
		ClipCursor( 0 );
	ReleaseCapture();
	do
		result = ShowCursor( 1 );
	while ( result < 0 );
	return result;
}

void IN_Win32Mouse( int *mx, int *my ) {
	POINT Point;

	GetCursorPos( &Point );
	SetCursorPos( window_center_x, window_center_y );
	*mx = (int) Point.x - window_center_x;
	*my = (int) Point.y - window_center_y;
}

void IN_ActivateMouse( void ) {
	if ( !s_wmv.mouseInitialized )
		return;

	if ( !in_mouse->integer ) {
		s_wmv.mouseActive = 0;
		return;
	}

	if ( s_wmv.mouseActive )
		return;

	s_wmv.mouseActive = 1;
	IN_ActivateWin32Mouse();
}

int IN_DeactivateMouse() {
	int result;

	result = s_wmv.mouseInitialized;
	if ( s_wmv.mouseInitialized ) {
		result = s_wmv.mouseActive;
		if ( s_wmv.mouseActive ) {
			s_wmv.mouseActive = 0;
			return IN_DeactivateWin32Mouse();
		}
	}
	return result;
}

void IN_StartupMouse( void ) {
	s_wmv.mouseInitialized = 0;

	if ( in_mouse->integer == 0 ) {
		Com_Printf( "Mouse control not active.\n" );
		return;
	}

	s_wmv.mouseInitialized = 1;
}

void IN_MouseEvent( int mstate ) {
	int i;

	if ( s_wmv.mouseInitialized ) {
		for ( i = 0; i < 3; ++i ) {
			if ( ( mstate & ( 1 << i ) ) != 0 && ( s_wmv.oldButtonState & ( 1 << i ) ) == 0 )
				Sys_QueEvent( g_wv.sysMsgTime, 1 , i + 200 , 1, 0, 0 );
			if ( ( mstate & ( 1 << i ) ) == 0 && ( s_wmv.oldButtonState & ( 1 << i ) ) != 0 )
				Sys_QueEvent( g_wv.sysMsgTime, 1 , i + 200 , 0, 0, 0 );
		}
		s_wmv.oldButtonState = mstate;
	}
}

void IN_MouseMove( void ) {
	int mx, my;

	IN_Win32Mouse( &mx, &my );

	if ( !mx && !my )
		return;

	Sys_QueEvent( 0, 3 , mx, my, 0, 0 );
}

void IN_Startup( void ) {
	IN_StartupMouse();
	IN_StartupJoystick();
	IN_StartupMIDI();
	in_mouse->modified = qfalse;
	in_joystick->modified = qfalse;
}

void IN_Shutdown() {
	IN_DeactivateMouse();
	IN_ShutdownMIDI();
	Cmd_RemoveCommand( "midiinfo" );
}

void IN_Init( void ) {
	in_midi          = Cvar_Get( "in_midi",          "0",    CVAR_ARCHIVE );
	in_midiport      = Cvar_Get( "in_midiport",      "1",    CVAR_ARCHIVE );
	in_midichannel   = Cvar_Get( "in_midichannel",   "1",    CVAR_ARCHIVE );
	in_mididevice    = Cvar_Get( "in_mididevice",    "0",    CVAR_ARCHIVE );
	Cmd_AddCommand( "midiinfo", (xcommand_t) MidiInfo_f );
	in_mouse         = Cvar_Get( "in_mouse",         "1",    CVAR_ARCHIVE | CVAR_LATCH );
	in_joystick      = Cvar_Get( "in_joystick",      "0",    CVAR_ARCHIVE | CVAR_LATCH );
	in_joyBallScale  = Cvar_Get( "in_joyBallScale",  "0.02", CVAR_ARCHIVE );
	in_debugjoystick = Cvar_Get( "in_debugjoystick", "0",    CVAR_TEMP );
	joy_threshold    = Cvar_Get( "joy_threshold",    "0.15", CVAR_ARCHIVE );

	IN_Startup();
}

int IN_Activate( int result ) {
	in_appactive = result;
	if ( !result ) {
		result = s_wmv.mouseInitialized;
		if ( s_wmv.mouseInitialized ) {
			result = s_wmv.mouseActive;
			if ( s_wmv.mouseActive ) {
				s_wmv.mouseActive = 0;
				return IN_DeactivateWin32Mouse();
			}
		}
	}
	return result;
}

void IN_Frame( void ) {
	IN_JoyMove();

	if ( !s_wmv.mouseInitialized )
		return;

	if ( cls.keyCatchers & 1 ) {
		if ( Cvar_VariableValue( "r_fullscreen" ) == 0 ) {
			IN_DeactivateMouse();
			return;
		}
	}

	if ( !in_appactive ) {
		IN_DeactivateMouse();
		return;
	}

	IN_ActivateMouse();
	IN_MouseMove();
}

void IN_ClearStates() {
	s_wmv.oldButtonState = 0;
}


static int joyDirectionKeys[16] = {
	156, 157,
	154, 155,
	222, 223, 224, 225, 226, 227,
	228, 229, 230, 231, 232, 233
};

void IN_StartupJoystick( void ) {
	int  numdevs;
	unsigned int mmr;

	joy.avail = 0;

	if ( !in_joystick->integer )
		return;

	if ( ( numdevs = joyGetNumDevs() ) == 0 ) {
		Com_DPrintf( "joystick not found -- driver not present\n" );
		return;
	}

	mmr = 0;
	for ( joy.id = 0; joy.id < numdevs; joy.id++ ) {
		memset( &joy.ji, 0, sizeof( JOYINFOEX ) );
		joy.ji.dwSize  = sizeof( JOYINFOEX );
		joy.ji.dwFlags = 0x400;

		if ( ( mmr = joyGetPosEx( joy.id, &joy.ji ) ) == 0 )
			break;
	}

	if ( mmr != 0 ) {
		Com_Printf( "joystick not found -- no valid joysticks (%x)\n", mmr );
		return;
	}

	memset( &joy.jc, 0, sizeof( JOYCAPS ) );
	if ( ( mmr = joyGetDevCapsA( joy.id, &joy.jc, sizeof( JOYCAPS ) ) ) != 0 ) {
		Com_Printf( "joystick not found -- invalid joystick capabilities (%x)\n", mmr );
		return;
	}

	Com_DPrintf( "Joystick found.\n" );
	Com_DPrintf( "Pname: %s\n", joy.jc.szPname );
	Com_DPrintf( "OemVxD: %s\n", joy.jc.szOEMVxD );
	Com_DPrintf( "RegKey: %s\n", joy.jc.szRegKey );
	Com_DPrintf( "Numbuttons: %i / %i\n", joy.jc.wNumButtons, joy.jc.wMaxButtons );
	Com_DPrintf( "Axis: %i / %i\n", joy.jc.wNumAxes, joy.jc.wMaxAxes );
	Com_DPrintf( "Caps: 0x%x\n", joy.jc.wCaps );
	if ( joy.jc.wCaps & 0x10 )
		Com_DPrintf( "HASPOV\n" );
	else
		Com_DPrintf( "no POV\n" );

	joy.oldbuttonstate = 0;
	joy.oldpovstate = 0;

	joy.avail = 1;
}

float JoyToF( int value ) {
	float result;

	result = (float)(value - 0x8000) * ( 1.0f / 32768.0f );
	if ( result < -1.0f )
		return -1.0f;
	if ( result > 1.0f )
		return 1.0f;
	return result;
}

int JoyToI( int value ) {
	return value - 0x8000;
}

void IN_JoyMove( void ) {
	float        fAxisValue;
	int          i;
	unsigned int buttonstate, povstate;
	int          x, y;

	if ( !joy.avail )
		return;

	memset( &joy.ji, 0, sizeof( JOYINFOEX ) );
	joy.ji.dwSize  = sizeof( JOYINFOEX );
	joy.ji.dwFlags = 0xFF;

	if ( joyGetPosEx( joy.id, &joy.ji ) != 0 )
		return;

	if ( in_debugjoystick->integer ) {
		Com_Printf( "%8x %5i %5.2f %5.2f %5.2f %5.2f %6i %6i\n",
		            joy.ji.dwButtons,
		            joy.ji.dwPOV,
		            JoyToF( joy.ji.dwXpos ), JoyToF( joy.ji.dwYpos ),
		            JoyToF( joy.ji.dwZpos ), JoyToF( joy.ji.dwRpos ),
		            JoyToI( joy.ji.dwUpos ), JoyToI( joy.ji.dwVpos ) );
	}

	buttonstate = joy.ji.dwButtons;
	for ( i = 0; (unsigned int) i < joy.jc.wNumButtons; i++ ) {
		if ( ( buttonstate & ( 1 << i ) ) && !( joy.oldbuttonstate & ( 1 << i ) ) )
			Sys_QueEvent( g_wv.sysMsgTime, 1 , 207  + i, 1, 0, 0 );
		if ( !( buttonstate & ( 1 << i ) ) && ( joy.oldbuttonstate & ( 1 << i ) ) )
			Sys_QueEvent( g_wv.sysMsgTime, 1 , 207  + i, 0, 0, 0 );
	}
	joy.oldbuttonstate = buttonstate;

	povstate = 0;

	for ( i = 0; (unsigned int) i < joy.jc.wNumAxes && i < 4; i++ ) {
		fAxisValue = (float) JoyToF( ( &joy.ji.dwXpos )[i] );

		if ( fAxisValue < -joy_threshold->value )
			povstate |= ( 1 << ( i * 2 ) );
		else if ( fAxisValue > joy_threshold->value )
			povstate |= ( 1 << ( i * 2 + 1 ) );
	}

	if ( joy.jc.wCaps & 0x10 ) {
		if ( joy.ji.dwPOV != 0xFFFF ) {
			if ( joy.ji.dwPOV == 0 )
				povstate |= 1 << 12;
			if ( joy.ji.dwPOV == 0x4650 )
				povstate |= 1 << 13;
			if ( joy.ji.dwPOV == 0x2328 )
				povstate |= 1 << 14;
			if ( joy.ji.dwPOV == 0x6978 )
				povstate |= 1 << 15;
		}
	}

	for ( i = 0; i < 16; i++ ) {
		if ( ( povstate & ( 1 << i ) ) && !( joy.oldpovstate & ( 1 << i ) ) )
			Sys_QueEvent( g_wv.sysMsgTime, 1 , joyDirectionKeys[i], 1, 0, 0 );
		if ( !( povstate & ( 1 << i ) ) && ( joy.oldpovstate & ( 1 << i ) ) )
			Sys_QueEvent( g_wv.sysMsgTime, 1 , joyDirectionKeys[i], 0, 0, 0 );
	}
	joy.oldpovstate = povstate;

	if ( joy.jc.wNumAxes >= 6 ) {
		x = (int) ( (double) JoyToI( joy.ji.dwUpos ) * in_joyBallScale->value );
		y = (int) ( (double) JoyToI( joy.ji.dwVpos ) * in_joyBallScale->value );
		if ( x || y )
			Sys_QueEvent( g_wv.sysMsgTime, 3 , x, y, 0, 0 );
	}
}


void MIDI_NoteOff( int note ) {
	int qkey;

	qkey = note + 179;

	if ( qkey > 255 || qkey < 239 )
		return;

	Sys_QueEvent( g_wv.sysMsgTime, 1 , qkey, 0 , 0, 0 );
}

void MIDI_NoteOn( int note, int velocity ) {
	int qkey;

	if ( velocity == 0 )
		MIDI_NoteOff( note );

	qkey = note + 179;

	if ( qkey > 255 || qkey < 239 )
		return;

	Sys_QueEvent( g_wv.sysMsgTime, 1 , qkey, 1 , 0, 0 );
}

void CALLBACK MidiInProc( HMIDIIN hMidiIn, unsigned int uMsg, unsigned long dwInstance,
                           unsigned long dwParam1, unsigned long dwParam2 ) {
	int message;

	(void) hMidiIn;
	(void) dwInstance;
	(void) dwParam2;

	if ( uMsg != 0x3C3  )
		return;

	message = dwParam1 & 0xFF;

	if ( ( message & 0xF0 ) == 0x90 ) {
		if ( ( ( message & 0x0F ) + 1 ) == in_midichannel->integer )
			MIDI_NoteOn( ( dwParam1 & 0xFF00 ) >> 8, ( dwParam1 & 0xFF0000 ) >> 16 );
	} else if ( ( message & 0xF0 ) == 0x80 ) {
		if ( ( ( message & 0x0F ) + 1 ) == in_midichannel->integer )
			MIDI_NoteOff( ( dwParam1 & 0xFF00 ) >> 8 );
	}
}

void MidiInfo_f( void ) {
	int i;
	const char *enabled[2];

	enabled[0] = "disabled";
	enabled[1] = "enabled";

	Com_Printf( "\nMIDI control:       %s\n", enabled[ in_midi->integer != 0 ] );
	Com_Printf( "port:               %d\n", in_midiport->integer );
	Com_Printf( "channel:            %d\n", in_midichannel->integer );
	Com_Printf( "current device:     %d\n", in_mididevice->integer );
	Com_Printf( "number of devices:  %d\n", s_midiInfo.numDevices );

	for ( i = 0; i < s_midiInfo.numDevices; i++ ) {
		if ( i == Cvar_VariableValue( "in_mididevice" ) )
			Com_Printf( "***" );
		else
			Com_Printf( "..." );

		Com_Printf( "device %2d:       %s\n", i, s_midiInfo.caps[i].szPname );
		Com_Printf( "...manufacturer ID: 0x%hx\n", s_midiInfo.caps[i].wMid );
		Com_Printf( "...product ID:      0x%hx\n", s_midiInfo.caps[i].wPid );
		Com_Printf( "\n" );
	}
}

void IN_StartupMIDI( void ) {
	int i;

	if ( !Cvar_VariableValue( "in_midi" ) )
		return;

	s_midiInfo.numDevices = midiInGetNumDevs();

	for ( i = 0; i < s_midiInfo.numDevices; i++ )
		midiInGetDevCapsA( i, &s_midiInfo.caps[i], sizeof( MIDIINCAPS ) );

	if ( midiInOpen( &s_midiInfo.hMidiIn, in_mididevice->integer,
	                 (unsigned long) MidiInProc, 0, 0x30000  ) ) {
		Com_Printf( "WARNING: could not open MIDI device %d: '%s'\n",
		            in_mididevice->integer,
		            s_midiInfo.caps[ (int) in_mididevice->value ] );
		return;
	}

	midiInStart( s_midiInfo.hMidiIn );
}

void IN_ShutdownMIDI( void ) {
	if ( s_midiInfo.hMidiIn )
		midiInClose( s_midiInfo.hMidiIn );
	memset( &s_midiInfo, 0, sizeof( s_midiInfo ) );
}
