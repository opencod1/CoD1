#include "../qcommon/qcommon.h"
#include "cl_vm.h"
#include "cl_local.h"
cvar_t *cl_viewYawCompensate;
cvar_t *cl_viewPitchCompensate;
cvar_t *cl_goStandJumpTime;

cvar_t *cl_upspeed;
cvar_t *cl_forwardspeed;
cvar_t *cl_sidespeed;

/* cvars registered in CL_Init */
cvar_t *cl_bypassMouseInput;
cvar_t *cl_run;
cvar_t *cl_stance;
cvar_t *cl_stanceTemp;
cvar_t *cl_anglespeedkey;
cvar_t *cl_pitchspeed;
cvar_t *cl_yawspeed;

/* input state */
kbutton_t kb[NUM_BUTTONS];
int cl_lastStandTime;
int old_com_frameTime;
unsigned int frame_msec;

#define clc_reliableCommand( i )	( &clc.reliableCommands[ MAX_STRING_CHARS_CMD * ( (i) & 0x3F ) ] )
#define clc_serverCommand( i )		( &clc.serverCommands[ MAX_STRING_CHARS_CMD * ( (i) & 0x3F ) ] )
#define MAX_STRING_CHARS_CMD		1024


#define BUTTON_ATTACK			0x01
#define BUTTON_TALK				0x02
#define BUTTON_WALKING			0x10
#define WBUTTON_STANCEHELD		0x02
#define WBUTTON_SHELLSHOCK		0x04
#define WBUTTON_PRONE			0x40
#define WBUTTON_CROUCH			0x80
#define WBUTTON_STANCE_MASK		0xC0

#define MAX_PACKET_USERCMDS		32
#define CL_ENCODE_START			9

#define ANGLE2SHORT_SCALE		( 65536 / 360.0f )
#define SHORT2ANGLE_SCALE		( 360.0f / 65536 )

#define cl_debugMove_cvar		( (cvar_t *)cl_debugMove )

void IN_CenterView( void );

void IN_MLookDown( void ) {
	kb[KB_MLOOK].active = qtrue;
}

void IN_MLookUp( void ) {
	kb[KB_MLOOK].active = qfalse;
	if ( !cl_freelook->integer ) {
		IN_CenterView();
	}
}

void IN_KeyDown( void *button ) {
	kbutton_t	*b = (kbutton_t *)button;
	int			k;
	char		*c;

	c = Cmd_Argv( 1 );
	if ( c[0] ) {
		k = atoi( c );
	} else {
		k = -1;
	}

	if ( k == b->down[0] || k == b->down[1] ) {
		return;
	}

	if ( !b->down[0] ) {
		b->down[0] = k;
	} else if ( !b->down[1] ) {
		b->down[1] = k;
	} else {
		Com_Printf( "Three keys down for a button!\n" );
		return;
	}

	if ( b->active ) {
		return;
	}

	c = Cmd_Argv( 2 );
	b->downtime = atoi( c );

	b->active = qtrue;
	b->wasPressed = qtrue;
}

void IN_KeyUp( void *button ) {
	kbutton_t		*b = (kbutton_t *)button;
	int				k;
	char			*c;
	unsigned int	uptime;

	c = Cmd_Argv( 1 );
	if ( c[0] ) {
		k = atoi( c );
	} else {
		b->down[0] = b->down[1] = 0;
		b->active = qfalse;
		return;
	}

	if ( b->down[0] == k ) {
		b->down[0] = 0;
	} else if ( b->down[1] == k ) {
		b->down[1] = 0;
	} else {
		return;
	}
	if ( b->down[0] || b->down[1] ) {
		return;
	}

	b->active = qfalse;

	c = Cmd_Argv( 2 );
	uptime = atoi( c );
	if ( uptime ) {
		b->msec += uptime - b->downtime;
	} else {
		b->msec += frame_msec / 2;
	}

	b->active = qfalse;
}

float CL_KeyState( void *button ) {
	kbutton_t	*key = (kbutton_t *)button;
	float		val;
	int			msec;

	msec = key->msec;
	key->msec = 0;

	if ( key->active ) {
		if ( !key->downtime ) {
			msec = com_frameTime;
		} else {
			msec += com_frameTime - key->downtime;
		}
		key->downtime = com_frameTime;
	}

	val = (float)msec / (float)frame_msec;
	if ( val < 0 ) {
		val = 0;
	}
	if ( val > 1 ) {
		val = 1;
	}

	return val;
}

void CL_SetTempStanceStatus( void ) {
	if ( kb[KB_WBUTTONS6].active || kb[KB_DOWN].active )
		Cvar_Set( "cl_stanceTemp", "1" );
	else
		Cvar_Set( "cl_stanceTemp", "0" );
}

void IN_UpDown( void ) {
	int		stance;

	IN_KeyDown( &kb[KB_MOVEUP] );

	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active ) {
		stance = cl_stance->integer;
		if ( stance > 1 ) {
			Cvar_Set( "cl_stance", "1" );
		} else if ( stance > 0 ) {
			Cvar_Set( "cl_stance", "0" );
		} else {
			IN_KeyDown( &kb[KB_UP] );
		}
	}
}

void IN_UpUp( void ) {
	IN_KeyUp( &kb[KB_MOVEUP] );
	IN_KeyUp( &kb[KB_UP] );
}

void IN_DownDown( void ) {
	IN_KeyDown( &kb[KB_DOWN] );
	CL_SetTempStanceStatus();
}

void IN_DownUp( void ) {
	IN_KeyUp( &kb[KB_DOWN] );
	CL_SetTempStanceStatus();
}

void IN_LeftDown( void ) {
	IN_KeyDown( &kb[KB_LEFT] );
}

void IN_LeftUp( void ) {
	IN_KeyUp( &kb[KB_LEFT] );
}

void IN_RightDown( void ) {
	IN_KeyDown( &kb[KB_RIGHT] );
}

void IN_RightUp( void ) {
	IN_KeyUp( &kb[KB_RIGHT] );
}

void IN_ForwardDown( void ) {
	IN_KeyDown( &kb[KB_FORWARD] );
}

void IN_ForwardUp( void ) {
	IN_KeyUp( &kb[KB_FORWARD] );
}

void IN_BackDown( void ) {
	IN_KeyDown( &kb[KB_BACK] );
}

void IN_BackUp( void ) {
	IN_KeyUp( &kb[KB_BACK] );
}

void IN_LookupDown( void ) {
	IN_KeyDown( &kb[KB_LOOKUP] );
}

void IN_LookupUp( void ) {
	IN_KeyUp( &kb[KB_LOOKUP] );
}

void IN_LookdownDown( void ) {
	IN_KeyDown( &kb[KB_LOOKDOWN] );
}

void IN_LookdownUp( void ) {
	IN_KeyUp( &kb[KB_LOOKDOWN] );
}

void IN_MoveleftDown( void ) {
	IN_KeyDown( &kb[KB_MOVELEFT] );
}

void IN_MoveleftUp( void ) {
	IN_KeyUp( &kb[KB_MOVELEFT] );
}

void IN_MoverightDown( void ) {
	IN_KeyDown( &kb[KB_MOVERIGHT] );
}

void IN_MoverightUp( void ) {
	IN_KeyUp( &kb[KB_MOVERIGHT] );
}

void IN_SpeedDown( void ) {
	IN_KeyDown( &kb[KB_SPEED] );
}

void IN_SpeedUp( void ) {
	IN_KeyUp( &kb[KB_SPEED] );
}

void IN_StrafeDown( void ) {
	IN_KeyDown( &kb[KB_STRAFE] );
}

void IN_StrafeUp( void ) {
	IN_KeyUp( &kb[KB_STRAFE] );
}

void IN_Button0Down( void ) {
	IN_KeyDown( &kb[KB_BUTTONS0] );
}

void IN_Button0Up( void ) {
	IN_KeyUp( &kb[KB_BUTTONS0] );
}

void IN_Button1Down( void ) {
	IN_KeyDown( &kb[KB_BUTTONS1] );
}

void IN_Button1Up( void ) {
	IN_KeyUp( &kb[KB_BUTTONS1] );
}

void IN_UseItemDown( void ) {
	IN_KeyDown( &kb[KB_BUTTONS2] );
}

void IN_UseItemUp( void ) {
	IN_KeyUp( &kb[KB_BUTTONS2] );
}

void IN_Button3Down( void ) {
	IN_KeyDown( &kb[KB_BUTTONS3] );
}

void IN_Button3Up( void ) {
	IN_KeyUp( &kb[KB_BUTTONS3] );
}

void IN_Button4Down( void ) {
	IN_KeyDown( &kb[KB_BUTTONS4] );
}

void IN_Button4Up( void ) {
	IN_KeyUp( &kb[KB_BUTTONS4] );
}

void IN_Button5Down( void ) {
	IN_KeyDown( &kb[KB_BUTTONS5] );
}

void IN_Button5Up( void ) {
	IN_KeyUp( &kb[KB_BUTTONS5] );
}

void IN_ActivateDown( void ) {
	IN_KeyDown( &kb[KB_BUTTONS6] );
}

void IN_ActivateUp( void ) {
	IN_KeyUp( &kb[KB_BUTTONS6] );
}

void IN_Wbutton0Down( void ) {
	IN_KeyDown( &kb[KB_WBUTTONS0] );
}

void IN_Wbutton0Up( void ) {
	IN_KeyUp( &kb[KB_WBUTTONS0] );
}

void IN_Wbutton2Down( void ) {
	IN_KeyDown( &kb[KB_WBUTTONS2] );
}

void IN_Wbutton2Up( void ) {
	IN_KeyUp( &kb[KB_WBUTTONS2] );
}

void IN_ReloadDown( void ) {
	IN_KeyDown( &kb[KB_WBUTTONS3] );
}

void IN_ReloadUp( void ) {
	IN_KeyUp( &kb[KB_WBUTTONS3] );
}

void IN_LeanLeftDown( void ) {
	IN_KeyDown( &kb[KB_WBUTTONS4] );
}

void IN_LeanLeftUp( void ) {
	IN_KeyUp( &kb[KB_WBUTTONS4] );
}

void IN_LeanRightDown( void ) {
	IN_KeyDown( &kb[KB_WBUTTONS5] );
}

void IN_LeanRightUp( void ) {
	IN_KeyUp( &kb[KB_WBUTTONS5] );
}

void IN_Wbutton6Down( void ) {
	IN_KeyDown( &kb[KB_WBUTTONS6] );
	CL_SetTempStanceStatus();
}

void IN_Wbutton6Up( void ) {
	IN_KeyUp( &kb[KB_WBUTTONS6] );
	CL_SetTempStanceStatus();
}

void IN_MP_DropWeaponDown( void ) {
	IN_KeyDown( &kb[KB_BUTTONS2] );
}

void IN_MP_DropWeaponUp( void ) {
	IN_KeyUp( &kb[KB_BUTTONS2] );
}

void IN_Wbutton7Down( void ) {
	IN_KeyDown( &kb[KB_WBUTTONS7] );
}

void IN_Wbutton7Up( void ) {
	IN_KeyUp( &kb[KB_WBUTTONS7] );
}

void IN_ButtonDown( void ) {
	IN_KeyDown( &kb[KB_BUTTONS1] );
}

void IN_ButtonUp( void ) {
	IN_KeyUp( &kb[KB_BUTTONS1] );
}

void IN_CenterView( void ) {
	cl.viewangles[PITCH] = -( (float)cl.snap.ps.delta_angles[PITCH] * SHORT2ANGLE_SCALE );
}

void IN_LowerStance( void ) {
	int		stance;

	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active ) {
		stance = cl_stance->integer;
		if ( stance < 1 ) {
			Cvar_Set( "cl_stance", "1" );
		} else if ( stance < 2 ) {
			Cvar_Set( "cl_stance", "2" );
		}
	}
}

void IN_RaiseStance( void ) {
	int		stance;

	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active ) {
		stance = cl_stance->integer;
		if ( stance > 1 ) {
			Cvar_Set( "cl_stance", "1" );
		} else if ( stance > 0 ) {
			Cvar_Set( "cl_stance", "0" );
		}
	}
}

void IN_ToggleCrouch( void ) {
	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active ) {
		if ( cl_stance->integer != 1 ) {
			Cvar_Set( "cl_stance", "1" );
		} else {
			Cvar_Set( "cl_stance", "0" );
		}
	}
}

void IN_ToggleProne( void ) {
	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active ) {
		if ( cl_stance->integer != 2 ) {
			Cvar_Set( "cl_stance", "2" );
		} else {
			Cvar_Set( "cl_stance", "0" );
		}
	}
}

void IN_GoProne( void ) {
	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active )
		Cvar_Set( "cl_stance", "2" );
}

void IN_GoCrouch( void ) {
	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active )
		Cvar_Set( "cl_stance", "1" );
}

void IN_GoStandDown( void ) {
	int		jumpTime;

	IN_KeyDown( &kb[KB_MOVEUP] );

	jumpTime = cl_goStandJumpTime->integer;
	if ( jumpTime <= 0 ) {
		if ( !cl_stance->integer ) {
			IN_KeyDown( &kb[KB_UP] );
			cl_lastStandTime = 0;
			return;
		}
	} else if ( com_frameTime - cl_lastStandTime < jumpTime ) {
		IN_KeyDown( &kb[KB_UP] );
		cl_lastStandTime = 0;
		return;
	}

	cl_lastStandTime = com_frameTime;
	if ( !kb[KB_WBUTTONS6].active && !kb[KB_DOWN].active ) {
		Cvar_Set( "cl_stance", "0" );
	}
}

void IN_GoStandUp( void ) {
	IN_KeyUp( &kb[KB_MOVEUP] );
	IN_KeyUp( &kb[KB_UP] );
}

void CL_AdjustAngles( void ) {
	float	speed;

	speed = (float)cls.frametime;
	if ( kb[KB_SPEED].active )
		speed *= cl_anglespeedkey->value;
	speed *= 0.001f;

	if ( !kb[KB_STRAFE].active ) {
		cl.viewangles[YAW] -= speed * ( cl_yawspeed->value * CL_KeyState( &kb[KB_RIGHT] ) );
		cl.viewangles[YAW] += speed * ( cl_yawspeed->value * CL_KeyState( &kb[KB_LEFT] ) );
	}

	cl.viewangles[PITCH] -= speed * cl_pitchspeed->value * CL_KeyState( &kb[KB_LOOKUP] );
	cl.viewangles[PITCH] += speed * cl_pitchspeed->value * CL_KeyState( &kb[KB_LOOKDOWN] );
}

void CL_KeyMove( void *cmd ) {
	usercmd_t	*c = (usercmd_t *)cmd;
	int			forward, side, up;

	if ( kb[KB_WBUTTONS6].active || kb[KB_DOWN].active ) {
		if ( kb[KB_WBUTTONS6].active ) {
			c->wbuttons = (byte)((c->wbuttons & ~WBUTTON_STANCE_MASK) | WBUTTON_PRONE);
		} else {
			c->wbuttons = (byte)((c->wbuttons & ~WBUTTON_STANCE_MASK) | WBUTTON_CROUCH);
		}
		c->wbuttons |= WBUTTON_STANCEHELD;
	} else {
		switch ( cl_stance->integer ) {
		case 1: c->wbuttons = (byte)((c->wbuttons & ~WBUTTON_STANCE_MASK) | WBUTTON_CROUCH); break;
		case 2: c->wbuttons = (byte)((c->wbuttons & ~WBUTTON_STANCE_MASK) | WBUTTON_PRONE); break;
		default: c->wbuttons &= (byte)~0xC0; break;
		}
		c->wbuttons &= (byte)~0x02;
	}

	if ( cl_run->integer ^ kb[KB_SPEED].active ) {
		c->buttons &= (byte)~0x10;
	} else {
		c->buttons |= BUTTON_WALKING;
	}

	side = 0;
	up = 0;

	if ( kb[KB_STRAFE].active ) {
		side  = (int)( CL_KeyState( &kb[KB_RIGHT] ) * 127.0f );
		side += (int)( CL_KeyState( &kb[KB_LEFT] ) * -127.0f );
	}
	side += (int)( CL_KeyState( &kb[KB_MOVERIGHT] ) * 127.0f );
	side += (int)( CL_KeyState( &kb[KB_MOVELEFT] ) * -127.0f );

	if ( cl.snap.ps.pm_type == PM_NOCLIP || cl.snap.ps.pm_type == PM_UFO || cl.snap.ps.pm_type == PM_SPECTATOR ) {
		up = (int)( CL_KeyState( &kb[KB_MOVEUP] ) * 127.0f );
	}
	up += (int)( CL_KeyState( &kb[KB_UP] ) * 127.0f );

	if ( c->wbuttons & WBUTTON_CROUCH ) {
		if ( kb[KB_DOWN].active ) {
			up += (int)( CL_KeyState( &kb[KB_DOWN] ) * -127.0f );
		} else {
			up -= 127;
		}
	} else if ( c->wbuttons & WBUTTON_PRONE ) {
		up -= 127;
	}

	forward  = (int)( CL_KeyState( &kb[KB_FORWARD] ) * 127.0f );
	forward += (int)( CL_KeyState( &kb[KB_BACK] ) * -127.0f );

	if ( ( cl.snap.ps.eFlags & 0xC000 ) == 0 ) {
		c->forwardmove = ClampChar( forward );
		c->rightmove   = ClampChar( side );
		c->upmove      = ClampChar( up );
	}
}

void CL_JoystickMove( void *cmd ) {
	usercmd_t	*c = (usercmd_t *)cmd;
	float		anglespeed;

	if ( !( cl_run->integer ^ kb[KB_SPEED].active ) ) {
		c->buttons |= BUTTON_WALKING;
	}

	if ( kb[KB_SPEED].active ) {
		anglespeed = (float)cls.frametime * cl_anglespeedkey->value * 0.001f;
	} else {
		anglespeed = (float)cls.frametime * 0.001f;
	}

	if ( !kb[KB_STRAFE].active ) {
		cl.viewangles[YAW] += (float)cl.joystickAxis[0] * cl_yawspeed->value * anglespeed;
	} else {
		c->rightmove = ClampChar( c->rightmove + cl.joystickAxis[0] );
	}

	if ( kb[KB_MLOOK].active ) {
		cl.viewangles[PITCH] += (float)cl.joystickAxis[1] * cl_pitchspeed->value * anglespeed;
	} else {
		c->forwardmove = ClampChar( c->forwardmove + cl.joystickAxis[1] );
	}

	c->upmove = ClampChar( c->upmove + cl.joystickAxis[2] );
}

/*
=================
CL_IsInMatchTimeout

No client frame time passes while the match is paused
=================
*/
qboolean CL_IsInMatchTimeout( void ) {
	return !cls.frametime;
}

void CL_MouseMove( void *cmd ) {
	usercmd_t	*c = (usercmd_t *)cmd;
	float		mx, my;
	float		accelSensitivity;
	float		rate;
	float		maxDelta;
	float		yawDelta;
	float		pitchDelta;

	if ( m_filter->integer ) {
		mx = (float)( cl.mouseDx[0] + cl.mouseDx[1] ) * 0.5f;
		my = (float)( cl.mouseDy[0] + cl.mouseDy[1] ) * 0.5f;
	} else {
		mx = (float)cl.mouseDx[cl.mouseIndex];
		my = (float)cl.mouseDy[cl.mouseIndex];
	}
	cl.mouseIndex ^= 1;
	cl.mouseDx[cl.mouseIndex] = 0;
	cl.mouseDy[cl.mouseIndex] = 0;

	rate = (float)sqrt( (double)( my * my + mx * mx ) ) / (float)frame_msec;
	accelSensitivity = rate * cl_mouseAccel->value + cl_sensitivity->value;

	accelSensitivity = cl.cgameSensitivity * accelSensitivity;

	if ( rate != 0.0f && cl_showMouseRate->integer ) {
		Com_Printf( "%f : %f\n", rate, accelSensitivity );
	}

	if ( cl.snap.ps.pm_flags & 0x4000 ) {
		return;
	}

	if ( CL_IsInMatchTimeout() ) {
		return;
	}

	if ( cl.snap.ps.eFlags & 0xC000 ) {
		mx = mx * 2.5;
		my = my + my;
	} else {
		mx = accelSensitivity * mx;
		my = accelSensitivity * my;
	}

	if ( mx == 0.0f && my == 0.0f ) {
		return;
	}

	if ( kb[KB_STRAFE].active ) {
		c->rightmove = ClampChar( (int)( mx * m_side->value ) + c->rightmove );
	} else {
		yawDelta = mx * m_yaw->value;
		if ( cl.cgameMaxYawSpeed != 0.0f ) {
			maxDelta = (float)frame_msec * cl.cgameMaxYawSpeed * 0.001f;
			yawDelta = __max( -maxDelta, __min( maxDelta, yawDelta ) );
		}
		cl.viewangles[YAW] -= yawDelta;
	}

	if ( ( kb[KB_MLOOK].active || cl_freelook->integer ) && !kb[KB_STRAFE].active ) {
		pitchDelta = my * m_pitch->value;
		if ( cl.cgameMaxPitchSpeed != 0.0f ) {
			maxDelta = (float)frame_msec * cl.cgameMaxPitchSpeed * 0.001f;
			pitchDelta = __max( -maxDelta, __min( maxDelta, pitchDelta ) );
		}
		cl.viewangles[PITCH] += pitchDelta;
		return;
	}

	c->forwardmove = ClampChar( c->forwardmove - (int)( my * m_forward->value ) );
}

void CL_CmdButtons( usercmd_t *cmd ) {
	int i;

	for ( i = 0 ; i < 7 ; i++ ) {
		if ( kb[KB_BUTTONS0 + i].active || kb[KB_BUTTONS0 + i].wasPressed ) {
			cmd->buttons |= 1 << i;
		}
		kb[KB_BUTTONS0 + i].wasPressed = qfalse;
	}

	for ( i = 0 ; i < 7 ; i++ ) {
		if ( kb[KB_WBUTTONS0 + i].active || kb[KB_WBUTTONS0 + i].wasPressed ) {
			cmd->wbuttons |= 1 << i;
		}
		kb[KB_WBUTTONS0 + i].wasPressed = qfalse;
	}

	if ( cls.keyCatchers && !cl_bypassMouseInput->integer ) {
		cmd->buttons |= BUTTON_TALK;
	}

	if ( cl.cgameUserCmdInShellshock ) {
		cmd->wbuttons |= WBUTTON_SHELLSHOCK;
	}
}

void CL_FinishMove( void *cmd ) {
	usercmd_t	*c = (usercmd_t *)cmd;
	int			serverTime;

	c->weapon = (byte)cl.cgameUserCmdValue;

	serverTime = cl.serverTime;
	if ( serverTime - cl.snap.serverTime > 5000 ) {
		serverTime = cl.snap.serverTime + 5000;
	}
	c->serverTime = serverTime;

	c->angles[0] = (int)( ( cl.cgameUserAim[PITCH] + cl.viewangles[PITCH] ) * ANGLE2SHORT_SCALE ) & 0xFFFF;
	c->angles[1] = (int)( ( cl.viewangles[YAW] + cl.cgameUserAim[YAW] ) * ANGLE2SHORT_SCALE ) & 0xFFFF;
	c->angles[2] = (int)( ( cl.viewangles[ROLL] + cl.cgameUserAim[ROLL] ) * ANGLE2SHORT_SCALE ) & 0xFFFF;
}

usercmd_t CL_CreateCmd( void ) {
	usercmd_t	cmd;
	vec3_t		oldAngles;

	oldAngles[0] = cl.viewangles[PITCH];
	oldAngles[1]   = cl.viewangles[YAW];
	oldAngles[2]  = cl.viewangles[ROLL];

	CL_AdjustAngles();

	memset( &cmd, 0, sizeof( cmd ) );

	CL_CmdButtons( &cmd );

	CL_KeyMove( &cmd );

	CL_MouseMove( &cmd );

	CL_JoystickMove( &cmd );

	if ( cl_viewPitchCompensate->value != 0.0f ) {
		cl.viewangles[PITCH] += cl_viewPitchCompensate->value;
		Cvar_Set( "cl_viewPitchCompensate", "0" );
	}
	if ( cl_viewYawCompensate->value != 0.0f ) {
		cl.viewangles[YAW] += cl_viewYawCompensate->value;
		Cvar_Set( "cl_viewYawCompensate", "0" );
	}

	if ( cl.viewangles[PITCH] - oldAngles[0] > 90.0f ) {
		cl.viewangles[PITCH] = oldAngles[0] + 90.0f;
	} else if ( oldAngles[0] - cl.viewangles[PITCH] > 90.0f ) {
		cl.viewangles[PITCH] = oldAngles[0] - 90.0f;
	}

	CL_FinishMove( &cmd );

	if ( cl_debugMove_cvar->integer ) {
		if ( cl_debugMove_cvar->integer == 1 ) {
			SCR_DebugGraph( (float)fabs( cl.viewangles[YAW] - oldAngles[1] ), 0 );
		}
		if ( cl_debugMove_cvar->integer == 2 ) {
			SCR_DebugGraph( (float)fabs( cl.viewangles[PITCH] - oldAngles[0] ), 0 );
		}
	}

	return cmd;
}

void CL_CreateNewCommands( void ) {
	int		cmdNum;

	if ( cls.state < CA_PRIMED ) {
		return;
	}

	frame_msec = com_frameTime - old_com_frameTime;

	if ( frame_msec > 200 ) {
		frame_msec = 200;
	}
	old_com_frameTime = com_frameTime;

	cl.cmdNumber++;
	cmdNum = cl.cmdNumber & CMD_MASK;
	cl.cmds[cmdNum] = CL_CreateCmd();
}

qboolean CL_ReadyToSendPacket( void ) {
	int		oldPacketNum;
	int		delta;

	if ( clc.demoplaying || cls.state == CA_CINEMATIC || cls.state == CA_LOGO ) {
		return qfalse;
	}

	if ( cls.downloadTempName[0] ) {
		delta = clc.lastPacketSentTime;
		delta = cls.realRealtime - delta;
		if ( delta < 50 ) return qfalse;
	}

	if ( cls.state != CA_ACTIVE
		 && cls.state != CA_PRIMED
		 && !cls.downloadTempName[0]
		 && cls.realRealtime - clc.lastPacketSentTime < 1000 ) {
		return qfalse;
	}

	if ( clc.netchan.remoteAddress.type == NA_LOOPBACK ) {
		return qtrue;
	}
	if ( Sys_IsLANAddress( clc.netchan.remoteAddress ) ) {
		return qtrue;
	}

	if ( cl_maxpackets->integer < 15 ) {
		Cvar_Set( "cl_maxpackets", "15" );
	} else if ( cl_maxpackets->integer > 100 ) {
		Cvar_Set( "cl_maxpackets", "100" );
	}

	oldPacketNum = ( clc.netchan.outgoingSequence - 1 ) & PACKET_MASK;
	delta = cls.realRealtime - cl.outPackets[ oldPacketNum ].p_realtime;
	if ( delta < 1000 / cl_maxpackets->integer ) {
		return qfalse;
	}

	return qtrue;
}

void CL_WritePacket( void ) {
	msg_t		msg;
	byte		data[MAX_MSGLEN];
	byte		packet[MAX_MSGLEN];
	usercmd_t	nullcmd;
	usercmd_t	*cmd, *oldcmd;
	int			i, j;
	int			packetNum, oldPacketNum;
	int			count, key, size;

	if ( clc.demoplaying || cls.state == CA_CINEMATIC || cls.state == CA_LOGO ) {
		return;
	}

	MSG_SetDefaultUserCmd( &cl.snap.ps, &nullcmd );
	oldcmd = &nullcmd;

	MSG_Init( &msg, data, sizeof( data ) );

	MSG_WriteByte( &msg, (byte)cl.serverId );

	MSG_WriteLong( &msg, clc.serverMessageSequence );

	MSG_WriteLong( &msg, clc.serverCommandSequence );

	for ( i = clc.reliableAcknowledge + 1 ; i <= clc.reliableSequence ; i++ ) {
		MSG_WriteBits( &msg, clc_clientCommand, 2 );
		MSG_WriteLong( &msg, i );
		MSG_WriteString( &msg, clc_reliableCommand( i ) );
	}

	if ( cl_packetdup->integer < 0 ) {
		Cvar_Set( "cl_packetdup", "0" );
	} else if ( cl_packetdup->integer > 5 ) {
		Cvar_Set( "cl_packetdup", "5" );
	}

	oldPacketNum = ( clc.netchan.outgoingSequence - cl_packetdup->integer - 1 ) & PACKET_MASK;
	count = cl.cmdNumber - cl.outPackets[ oldPacketNum ].p_cmdNumber;
	if ( count > MAX_PACKET_USERCMDS ) {
		count = MAX_PACKET_USERCMDS;
		Com_Printf( "MAX_PACKET_USERCMDS\n" );
	}

	if ( count >= 1 ) {
		if ( cl_showSend->integer ) {
			Com_Printf( "(%i)", count );
		}

		if ( cl_nodelta->integer
			 || !cl.snap.valid
			 || clc.demowaiting
			 || clc.serverMessageSequence != cl.snap.messageNum ) {
			MSG_WriteBits( &msg, clc_moveNoDelta, 2 );
		} else {
			MSG_WriteBits( &msg, clc_move, 2 );
		}

		MSG_WriteByte( &msg, count );

		key = clc.checksumFeed;
		key ^= clc.serverMessageSequence;
		key ^= Com_HashKey( clc_serverCommand( clc.serverCommandSequence ), 32 );

		for ( i = 0 ; i < count ; i++ ) {
			j = ( cl.cmdNumber - count + i + 1 ) & CMD_MASK;
			cmd = &cl.cmds[j];
			MSG_WriteDeltaUsercmdKey( &msg, key, oldcmd, cmd );
			oldcmd = cmd;
		}
	}

	MSG_WriteBits( &msg, clc_EOF, 2 );

	memcpy( packet, msg.data, CL_ENCODE_START );
	size = MSG_WriteBitsCompress( msg.data + CL_ENCODE_START,
								  msg.cursize - CL_ENCODE_START,
								  packet + CL_ENCODE_START );

	packetNum = clc.netchan.outgoingSequence & PACKET_MASK;
	cl.outPackets[ packetNum ].p_realtime = cls.realRealtime;
	cl.outPackets[ packetNum ].p_serverTime = oldcmd->serverTime;
	cl.outPackets[ packetNum ].p_cmdNumber = cl.cmdNumber;
	clc.lastPacketSentTime = cls.realRealtime;

	size += CL_ENCODE_START;
	if ( cl_showSend->integer ) {
		Com_Printf( "%i ", size );
	}

	CL_Netchan_Transmit( packet, size, &clc.netchan );

	while ( clc.netchan.unsentFragments ) {
		CL_Netchan_TransmitNextFragment( &clc.netchan );
	}
}

void CL_SendCmd( void ) {
	if ( cls.state < CA_CONNECTED ) {
		return;
	}

	if ( com_sv_running->integer && sv_paused->integer == 1 && cl_paused->integer == 1 ) {
		return;
	}

	CL_CreateNewCommands();

	if ( !CL_ReadyToSendPacket() ) {
		if ( cl_showSend->integer ) {
			Com_Printf( ". " );
		}
		return;
	}

	CL_WritePacket();
}

void CL_InitInput( void ) {
	Cmd_AddCommand( "centerview", IN_CenterView );
	Cmd_AddCommand( "+moveup", IN_UpDown );
	Cmd_AddCommand( "-moveup", IN_UpUp );
	Cmd_AddCommand( "+movedown", IN_DownDown );
	Cmd_AddCommand( "-movedown", IN_DownUp );
	Cmd_AddCommand( "+left", IN_LeftDown );
	Cmd_AddCommand( "-left", IN_LeftUp );
	Cmd_AddCommand( "+right", IN_RightDown );
	Cmd_AddCommand( "-right", IN_RightUp );
	Cmd_AddCommand( "+forward", IN_ForwardDown );
	Cmd_AddCommand( "-forward", IN_ForwardUp );
	Cmd_AddCommand( "+back", IN_BackDown );
	Cmd_AddCommand( "-back", IN_BackUp );
	Cmd_AddCommand( "+lookup", IN_LookupDown );
	Cmd_AddCommand( "-lookup", IN_LookupUp );
	Cmd_AddCommand( "+lookdown", IN_LookdownDown );
	Cmd_AddCommand( "-lookdown", IN_LookdownUp );
	Cmd_AddCommand( "+strafe", IN_StrafeDown );
	Cmd_AddCommand( "-strafe", IN_StrafeUp );
	Cmd_AddCommand( "+moveleft", IN_MoveleftDown );
	Cmd_AddCommand( "-moveleft", IN_MoveleftUp );
	Cmd_AddCommand( "+moveright", IN_MoverightDown );
	Cmd_AddCommand( "-moveright", IN_MoverightUp );
	Cmd_AddCommand( "+speed", IN_SpeedDown );
	Cmd_AddCommand( "-speed", IN_SpeedUp );
	Cmd_AddCommand( "+attack", IN_Button0Down );
	Cmd_AddCommand( "-attack", IN_Button0Up );
	Cmd_AddCommand( "+melee", IN_Button5Down );
	Cmd_AddCommand( "-melee", IN_Button5Up );
	Cmd_AddCommand( "+activate", IN_ActivateDown );
	Cmd_AddCommand( "-activate", IN_ActivateUp );
	Cmd_AddCommand( "+reload", IN_ReloadDown );
	Cmd_AddCommand( "-reload", IN_ReloadUp );
	Cmd_AddCommand( "+leanleft", IN_LeanLeftDown );
	Cmd_AddCommand( "-leanleft", IN_LeanLeftUp );
	Cmd_AddCommand( "+leanright", IN_LeanRightDown );
	Cmd_AddCommand( "-leanright", IN_LeanRightUp );
	Cmd_AddCommand( "+dropweapon", IN_MP_DropWeaponDown );
	Cmd_AddCommand( "-dropweapon", IN_MP_DropWeaponUp );
	Cmd_AddCommand( "+prone", IN_Wbutton6Down );
	Cmd_AddCommand( "-prone", IN_Wbutton6Up );
	Cmd_AddCommand( "+mlook", IN_MLookDown );
	Cmd_AddCommand( "-mlook", IN_MLookUp );
	Cmd_AddCommand( "lowerstance", IN_LowerStance );
	Cmd_AddCommand( "raisestance", IN_RaiseStance );
	Cmd_AddCommand( "togglecrouch", IN_ToggleCrouch );
	Cmd_AddCommand( "toggleprone", IN_ToggleProne );
	Cmd_AddCommand( "goprone", IN_GoProne );
	Cmd_AddCommand( "gocrouch", IN_GoCrouch );
	Cmd_AddCommand( "+gostand", IN_GoStandDown );
	Cmd_AddCommand( "-gostand", IN_GoStandUp );
	cl_nodelta = Cvar_Get( "cl_nodelta", "0", 0 );
	cl_debugMove = Cvar_Get( "cl_debugMove", "0", 0 );
}

void CL_ShutdownInput( void ) {
	Cmd_RemoveCommand( "centerview" );
	Cmd_RemoveCommand( "+moveup" );
	Cmd_RemoveCommand( "-moveup" );
	Cmd_RemoveCommand( "+movedown" );
	Cmd_RemoveCommand( "-movedown" );
	Cmd_RemoveCommand( "+left" );
	Cmd_RemoveCommand( "-left" );
	Cmd_RemoveCommand( "+right" );
	Cmd_RemoveCommand( "-right" );
	Cmd_RemoveCommand( "+forward" );
	Cmd_RemoveCommand( "-forward" );
	Cmd_RemoveCommand( "+back" );
	Cmd_RemoveCommand( "-back" );
	Cmd_RemoveCommand( "+lookup" );
	Cmd_RemoveCommand( "-lookup" );
	Cmd_RemoveCommand( "+lookdown" );
	Cmd_RemoveCommand( "-lookdown" );
	Cmd_RemoveCommand( "+strafe" );
	Cmd_RemoveCommand( "-strafe" );
	Cmd_RemoveCommand( "+moveleft" );
	Cmd_RemoveCommand( "-moveleft" );
	Cmd_RemoveCommand( "+moveright" );
	Cmd_RemoveCommand( "-moveright" );
	Cmd_RemoveCommand( "+speed" );
	Cmd_RemoveCommand( "-speed" );
	Cmd_RemoveCommand( "+attack" );
	Cmd_RemoveCommand( "-attack" );
	Cmd_RemoveCommand( "+melee" );
	Cmd_RemoveCommand( "-melee" );
	Cmd_RemoveCommand( "+activate" );
	Cmd_RemoveCommand( "-activate" );
	Cmd_RemoveCommand( "+reload" );
	Cmd_RemoveCommand( "-reload" );
	Cmd_RemoveCommand( "+leanleft" );
	Cmd_RemoveCommand( "-leanleft" );
	Cmd_RemoveCommand( "+leanright" );
	Cmd_RemoveCommand( "-leanright" );
	Cmd_RemoveCommand( "+dropweapon" );
	Cmd_RemoveCommand( "-dropweapon" );
	Cmd_RemoveCommand( "+prone" );
	Cmd_RemoveCommand( "-prone" );
	Cmd_RemoveCommand( "+mlook" );
	Cmd_RemoveCommand( "-mlook" );
	Cmd_RemoveCommand( "lowerstance" );
	Cmd_RemoveCommand( "raisestance" );
	Cmd_RemoveCommand( "togglecrouch" );
	Cmd_RemoveCommand( "toggleprone" );
	Cmd_RemoveCommand( "goprone" );
	Cmd_RemoveCommand( "gocrouch" );
	Cmd_RemoveCommand( "+gostand" );
	Cmd_RemoveCommand( "-gostand" );
}

void CL_ClearKeys( void ) {
	memset( kb, 0, sizeof( kb ) );
}


void CL_MouseEvent( int dx, int dy, int time ) {
	(void)time;

	if ( cls.keyCatchers & KEYCATCH_UI ) {
		if ( cl_bypassMouseInput->integer == 1 ) {
			cl.mouseDx[cl.mouseIndex] += dx;
			cl.mouseDy[cl.mouseIndex] += dy;
		} else {
			VM_Call( uivm, UI_MOUSE_EVENT, dx, dy );
		}
	} else if ( cls.keyCatchers & KEYCATCH_CGAME ) {
		VM_Call( cgvm, CG_MOUSE_EVENT, dx, dy );
	} else {
		cl.mouseDx[cl.mouseIndex] += dx;
		cl.mouseDy[cl.mouseIndex] += dy;
	}
}

void CL_JoystickEvent( int axis, int value, int time ) {
	(void)time;

	if ( axis < 0 || axis >= 6 ) {
		Com_Error( ERR_DROP, "\x15" "CL_JoystickEvent: bad axis %i", axis );
	}
	cl.joystickAxis[axis] = value;
}
