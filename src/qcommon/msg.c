#include "qcommon.h"

huffman_t msgHuff;

qboolean msgInit = qfalse;

// using the stringizing operator to save typing...
#define PSF( x ) # x,(int)&( (playerState_t*)0 )->x

const netField_t playerStateFields[] = {
	{ PSF( commandTime ), 32 },
	{ PSF( pm_type ), 8 },
	{ PSF( bobCycle ), 8 },
	{ PSF( pm_flags ), 24 },
	{ PSF( pm_time ), -16 },
	{ PSF( origin[0] ), 0 },
	{ PSF( origin[1] ), 0 },
	{ PSF( origin[2] ), 0 },
	{ PSF( velocity[0] ), 0 },
	{ PSF( velocity[1] ), 0 },
	{ PSF( velocity[2] ), 0 },
	{ PSF( weaponTime ), -16 },
	{ PSF( weaponDelay ), -16 },
	{ PSF( grenadeTimeLeft ), -16 },
	{ PSF( iFoliageSoundTime ), 32 },
	{ PSF( gravity ), 16 },
	{ PSF( leanf ), 0 },
	{ PSF( speed ), 16 },
	{ PSF( delta_angles[0] ), 16 },
	{ PSF( delta_angles[1] ), 16 },
	{ PSF( delta_angles[2] ), 16 },
	{ PSF( groundEntityNum ), GENTITYNUM_BITS },
	{ PSF( vLadderVec[0] ), 0 },
	{ PSF( vLadderVec[1] ), 0 },
	{ PSF( vLadderVec[2] ), 0 },
	{ PSF( jumpTime ), 32 },
	{ PSF( fJumpPeak ), 0 },
	{ PSF( movementDir ), 8 },
	{ PSF( eFlags ), 24 },
	{ PSF( eventSequence ), 32 },
	{ PSF( events[0] ), 8 },
	{ PSF( events[1] ), 8 },
	{ PSF( events[2] ), 8 },
	{ PSF( events[3] ), 8 },
	{ PSF( eventParms[0] ), 8 },
	{ PSF( eventParms[1] ), 8 },
	{ PSF( eventParms[2] ), 8 },
	{ PSF( eventParms[3] ), 8 },
	{ PSF( clientNum ), 8 },
	{ PSF( weapons[0] ), 32 },
	{ PSF( weapons[1] ), 32 },
	{ PSF( weaponslots[0] ), 32 },
	{ PSF( weaponslots[4] ), 32 },
	{ PSF( weaponrechamber[0] ), 32 },
	{ PSF( weaponrechamber[1] ), 32 },
	{ PSF( weapon ), 7 },
	{ PSF( weapAnim ), 10 },
	{ PSF( weaponstate ), 4 },
	{ PSF( fWeaponPosFrac ), 0 },
	{ PSF( viewangles[0] ), 0 },
	{ PSF( viewangles[1] ), 0 },
	{ PSF( viewangles[2] ), 0 },
	{ PSF( viewHeightTarget ), -8 },
	{ PSF( viewHeightCurrent ), 0 },
	{ PSF( viewHeightLerpTime ), 32 },
	{ PSF( viewHeightLerpTarget ), -8 },
	{ PSF( viewHeightLerpDown ), 1 },
	{ PSF( viewHeightLerpPosAdj ), 0 },
	{ PSF( damageEvent ), 8 },
	{ PSF( damageYaw ), 8 },
	{ PSF( damagePitch ), 8 },
	{ PSF( damageCount ), 7 },
	{ PSF( mins[0] ), 0 },
	{ PSF( mins[1] ), 0 },
	{ PSF( mins[2] ), 0 },
	{ PSF( maxs[0] ), 0 },
	{ PSF( maxs[1] ), 0 },
	{ PSF( maxs[2] ), 0 },
	{ PSF( proneViewHeight ), -8 },
	{ PSF( crouchViewHeight ), -8 },
	{ PSF( standViewHeight ), -8 },
	{ PSF( deadViewHeight ), -8 },
	{ PSF( walkSpeedScale ), 0 },
	{ PSF( runSpeedScale ), 0 },
	{ PSF( proneSpeedScale ), 0 },
	{ PSF( crouchSpeedScale ), 0 },
	{ PSF( strafeSpeedScale ), 0 },
	{ PSF( backSpeedScale ), 0 },
	{ PSF( leanSpeedScale ), 0 },
	{ PSF( proneDirection ), 0 },
	{ PSF( proneDirectionPitch ), 0 },
	{ PSF( proneTorsoPitch ), 0 },
	{ PSF( friction ), 0 },
	{ PSF( viewlocked ), 8 },
	{ PSF( viewlocked_entNum ), 16 },
	{ PSF( linkAngles[0] ), 0 },
	{ PSF( linkAngles[1] ), 0 },
	{ PSF( linkAngles[2] ), 0 },
	{ PSF( gunfx ), 8 },
	{ PSF( aimSpreadScale ), 0 },
	{ PSF( serverCursorHint ), 8 },
	{ PSF( serverCursorHintVal ), 8 },
	{ PSF( serverCursorHintString ), -8 },
	{ PSF( iCompassFriendInfo ), 32 },
	{ PSF( iCompassTankInfo ), 32 },
	{ PSF( viewmodelIndex ), 8 },
	{ PSF( shellshockIndex ), 4 },
	{ PSF( shellshockTime ), 32 },
	{ PSF( shellshockDuration ), 16 },
};

#define HEF( x ) # x,(int)&( (hudelem_t*)0 )->x

#define HUDELEM_COUNT_BITS      8
#define HUDELEM_FIELD_BITS      5

netField_t hudElemFields[] = {
	{ HEF( value ), 0 },
	{ HEF( text ), 9 },
	{ HEF( label ), 9 },
	{ HEF( time ), 32 },
	{ HEF( color.rgba ), 32 },
	{ HEF( fromColor.rgba ), 32 },
	{ HEF( fadeStartTime ), 32 },
	{ HEF( fadeTime ), 16 },
	{ HEF( shaderIndex ), 8 },
	{ HEF( width ), 10 },
	{ HEF( height ), 10 },
	{ HEF( scaleStartTime ), 32 },
	{ HEF( scaleTime ), 16 },
	{ HEF( fromWidth ), 10 },
	{ HEF( fromHeight ), 10 },
	{ HEF( moveStartTime ), 32 },
	{ HEF( moveTime ), 16 },
	{ HEF( fromX ), 10 },
	{ HEF( fromY ), 10 },
	{ HEF( x ), 10 },
	{ HEF( y ), 10 },
	{ HEF( alignX ), 2 },
	{ HEF( alignY ), 2 },
	{ HEF( fontScale ), 0 },
	{ HEF( font ), 4 },
	{ HEF( type ), 4 },
	{ HEF( sort ), 0 },
	{ HEF( duration ), 32 },
};

/*
==============================================================================

			MESSAGE IO FUNCTIONS

Handles byte ordering and avoids alignment errors
==============================================================================
*/

void MSG_Init( msg_t *buf, byte *data, int length ) {
	if ( !msgInit ) {
		MSG_initHuffman();
	}
	memset( buf, 0, sizeof( *buf ) );
	buf->data = data;
	buf->maxsize = length;
}

void MSG_InitOOB( msg_t *buf, byte *data, int length ) {
	if ( !msgInit ) {
		MSG_initHuffman();
	}
	memset( buf, 0, sizeof( *buf ) );
	buf->data = data;
	buf->maxsize = length;
	buf->oob = qtrue;
}

void MSG_Clear( msg_t *buf ) {
	buf->cursize = 0;
	buf->overflowed = qfalse;
	buf->bit = 0;                   //<- in bits
}


void MSG_Bitstream( msg_t *buf ) {
	buf->oob = qfalse;
}

void MSG_BeginReading( msg_t *msg ) {
	msg->readcount = 0;
	msg->bit = 0;
	msg->oob = qfalse;
}

void MSG_BeginReadingOOB( msg_t *msg ) {
	msg->readcount = 0;
	msg->bit = 0;
	msg->oob = qtrue;
}

/*
=============================================================================

bit functions

=============================================================================
*/

// negative bit values include signs
void MSG_WriteBits( msg_t *msg, int value, int bits ) {
	int i;

	// this isn't an exact overflow check, but close enough
	if ( msg->maxsize - msg->cursize < 4 ) {
		msg->overflowed = qtrue;
		return;
	}

	if ( bits == 0 || bits < -31 || bits > 32 ) {
		Com_Error( ERR_DROP, "\x15" "MSG_WriteBits: bad bits %i", bits );
	}

	if ( bits < 0 ) {
		bits = -bits;
	}
	if ( msg->oob ) {
		if ( bits == 8 ) {
			msg->data[msg->cursize] = value;
			msg->cursize += 1;
			msg->bit += 8;
		} else if ( bits == 16 ) {
			unsigned short *sp = (unsigned short *)&msg->data[msg->cursize];
			*sp = LittleShort( value );
			msg->cursize += 2;
			msg->bit += 16;
		} else if ( bits == 32 ) {
			unsigned int *ip = (unsigned int *)&msg->data[msg->cursize];
			*ip = LittleLong( value );
			msg->cursize += 4;
			msg->bit += 8;
		} else {
			Com_Error( ERR_DROP, "\x15" "can't read %d bits\n", bits );
		}
	} else {
		value &= ( 0xffffffff >> ( 32 - bits ) );
		if ( bits & 7 ) {
			int nbits;
			nbits = bits & 7;
			for ( i = 0; i < nbits; i++ ) {
				Huff_putBit( ( value & 1 ), msg->data, &msg->bit );
				value = ( value >> 1 );
			}
			bits = bits - nbits;
		}
		if ( bits ) {
			for ( i = 0; i < bits; i += 8 ) {
				Huff_offsetTransmit( &msgHuff.compressor, ( value & 0xff ), msg->data, &msg->bit );
				value = ( value >> 8 );
			}
		}
		msg->cursize = ( msg->bit >> 3 ) + 1;
	}
}

int MSG_ReadBits( msg_t *msg, int bits ) {
	int value;
	int get;
	qboolean sgn;
	int i, nbits;

	value = 0;

	if ( bits < 0 ) {
		bits = -bits;
		sgn = qtrue;
	} else {
		sgn = qfalse;
	}

	if ( msg->oob ) {
		if ( bits == 8 ) {
			value = msg->data[msg->readcount];
			msg->readcount += 1;
			msg->bit += 8;
		} else if ( bits == 16 ) {
			short *sp = (short *)&msg->data[msg->readcount];
			value = LittleShort( *sp );
			msg->readcount += 2;
			msg->bit += 16;
		} else if ( bits == 32 ) {
			int *ip = (int *)&msg->data[msg->readcount];
			value = LittleLong( *ip );
			msg->readcount += 4;
			msg->bit += 32;
		} else {
			Com_Error( ERR_DROP, "\x15" "can't read %d bits\n", bits );
		}
	} else {
		nbits = 0;
		if ( bits & 7 ) {
			nbits = bits & 7;
			for ( i = 0; i < nbits; i++ ) {
				value |= ( Huff_getBit( msg->data, &msg->bit ) << i );
			}
			bits = bits - nbits;
		}
		if ( bits ) {
			for ( i = 0; i < bits; i += 8 ) {
				Huff_offsetReceive( msgHuff.decompressor.tree, &get, msg->data, &msg->bit );
				value |= ( get << ( i + nbits ) );
			}
		}
		msg->readcount = ( msg->bit >> 3 ) + 1;
	}
	if ( sgn ) {
		if ( value & ( 1 << ( bits - 1 ) ) ) {
			value |= -1 ^ ( ( 1 << bits ) - 1 );
		}
	}

	return value;
}


//================================================================================

//
// writing functions
//

void MSG_WriteChar( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 8 );
}

void MSG_WriteByte( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 8 );
}

void MSG_WriteData( msg_t *buf, int length, const void *data ) {
	int i;
	for ( i = 0; i < length; i++ ) {
		MSG_WriteByte( buf, ( (byte *)data )[i] );
	}
}

void MSG_WriteShort( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 16 );
}

void MSG_WriteLong( msg_t *sb, int c ) {
	MSG_WriteBits( sb, c, 32 );
}

void MSG_WriteFloat( msg_t *sb, float f ) {
	union {
		float f;
		int l;
	} dat;

	dat.f = f;
	MSG_WriteBits( sb, dat.l, 32 );
}

void MSG_WriteString( msg_t *sb, const char *s ) {
	if ( !s ) {
		MSG_WriteData( sb, 1, "" );
	} else {
		int l,i;
		char string[MAX_STRING_CHARS];

		l = strlen( s );
		if ( l >= MAX_STRING_CHARS ) {
			Com_Printf( "MSG_WriteString: MAX_STRING_CHARS" );
			MSG_WriteData( sb, 1, "" );
			return;
		}
		for ( i = 0 ; i < l ; i++ ) {
			string[i] = Q_CleanCharacter( s[i] );
		}
		string[i] = 0;

		MSG_WriteData( sb, l + 1, string );
	}
}

void MSG_WriteBigString( msg_t *sb, const char *s ) {
	if ( !s ) {
		MSG_WriteData( sb, 1, "" );
	} else {
		int l, i;
		char string[BIG_INFO_STRING];

		l = strlen( s );
		if ( l >= BIG_INFO_STRING ) {
			Com_Printf( "MSG_WriteString: BIG_INFO_STRING" );
			MSG_WriteData( sb, 1, "" );
			return;
		}
		Q_strncpyz( string, s, sizeof( string ) );

		for ( i = 0 ; i < l ; i++ ) {
			string[i] = Q_CleanCharacter( string[i] );
		}

		MSG_WriteData( sb, l + 1, string );
	}
}

void MSG_WriteAngle( msg_t *sb, float f ) {
	MSG_WriteByte( sb, (int)( f * 256 / 360 ) & 255 );
}

void MSG_WriteAngle16( msg_t *sb, float f ) {
	MSG_WriteShort( sb, ANGLE2SHORT( f ) );
}


//============================================================

//
// reading functions
//

// returns -1 if no more characters are available
int MSG_ReadChar( msg_t *msg ) {
	int c;

	c = (signed char)MSG_ReadBits( msg, 8 );
	if ( msg->readcount > msg->cursize ) {
		c = -1;
	}

	return c;
}

int MSG_ReadByte( msg_t *msg ) {
	int c;

	c = (unsigned char)MSG_ReadBits( msg, 8 );
	if ( msg->readcount > msg->cursize ) {
		c = -1;
	}
	return c;
}

int MSG_ReadShort( msg_t *msg ) {
	int c;

	c = (short)MSG_ReadBits( msg, 16 );
	if ( msg->readcount > msg->cursize ) {
		c = -1;
	}

	return c;
}

int MSG_ReadLong( msg_t *msg ) {
	int c;

	c = MSG_ReadBits( msg, 32 );
	if ( msg->readcount > msg->cursize ) {
		c = -1;
	}

	return c;
}

float MSG_ReadFloat( msg_t *msg ) {
	union {
		byte b[4];
		float f;
		int l;
	} dat;

	dat.l = MSG_ReadBits( msg, 32 );
	if ( msg->readcount > msg->cursize ) {
		dat.f = -1;
	}

	return dat.f;
}

char *MSG_ReadString( msg_t *msg ) {
	static char string[MAX_STRING_CHARS];
	int l,c;

	l = 0;
	do {
		c = MSG_ReadByte( msg );      // use ReadByte so -1 is out of bounds
		if ( c == -1 || c == 0 ) {
			break;
		}
		// translate all fmt spec to avoid crash bugs
		if ( c == '%' ) {
			c = '.';
		}

		string[l] = c;
		l++;
	} while ( l < sizeof( string ) - 1 );

	string[l] = 0;

	return string;
}

char *MSG_ReadBigString( msg_t *msg ) {
	static char string[BIG_INFO_STRING];
	int l,c;

	l = 0;
	do {
		c = MSG_ReadByte( msg );      // use ReadByte so -1 is out of bounds
		if ( c == -1 || c == 0 ) {
			break;
		}
		// translate all fmt spec to avoid crash bugs
		if ( c == '%' ) {
			c = '.';
		}

		string[l] = c;
		l++;
	} while ( l < sizeof( string ) - 1 );

	string[l] = 0;

	return string;
}

char *MSG_ReadStringLine( msg_t *msg ) {
	static char string[MAX_STRING_CHARS];
	int l,c;

	l = 0;
	do {
		c = MSG_ReadByte( msg );      // use ReadByte so -1 is out of bounds
		if ( c == -1 || c == 0 || c == '\n' ) {
			break;
		}
		// translate all fmt spec to avoid crash bugs
		if ( c == '%' ) {
			c = '.';
		}
		string[l] = c;
		l++;
	} while ( l < sizeof( string ) - 1 );

	string[l] = 0;

	return string;
}

float MSG_ReadAngle16( msg_t *msg ) {
	return SHORT2ANGLE( MSG_ReadShort( msg ) );
}

void MSG_ReadData( msg_t *msg, void *data, int len ) {
	int i;

	for ( i = 0 ; i < len ; i++ ) {
		( (byte *)data )[i] = MSG_ReadByte( msg );
	}
}


/*
=============================================================================

delta functions

=============================================================================
*/

extern cvar_t *cl_shownet;

#define LOG( x ) if ( cl_shownet && cl_shownet->integer == 4 ) { Com_Printf( "%s ", x ); };

void MSG_WriteDelta( msg_t *msg, int oldV, int newV, int bits ) {
	if ( oldV == newV ) {
		MSG_WriteBits( msg, 0, 1 );
		return;
	}
	MSG_WriteBits( msg, 1, 1 );
	MSG_WriteBits( msg, newV, bits );
}

int MSG_ReadDelta( msg_t *msg, int oldV, int bits ) {
	if ( MSG_ReadBits( msg, 1 ) ) {
		return MSG_ReadBits( msg, bits );
	}
	return oldV;
}

void MSG_WriteDeltaFloat( msg_t *msg, float oldV, float newV ) {
	if ( oldV == newV ) {
		MSG_WriteBits( msg, 0, 1 );
		return;
	}
	MSG_WriteBits( msg, 1, 1 );
	MSG_WriteBits( msg, *(int *)&newV, 32 );
}

float MSG_ReadDeltaFloat( msg_t *msg, float oldV ) {
	if ( MSG_ReadBits( msg, 1 ) ) {
		float newV;

		*(int *)&newV = MSG_ReadBits( msg, 32 );
		return newV;
	}
	return oldV;
}

/*
============================================================================

usercmd_t communication

============================================================================
*/

/*
=====================
MSG_WriteDeltaUsercmd
=====================
*/
void MSG_WriteDeltaUsercmd( msg_t *msg, const usercmd_t *from, const usercmd_t *to ) {
	if ( to->serverTime - from->serverTime < 256 ) {
		MSG_WriteBits( msg, 1, 1 );
		MSG_WriteBits( msg, to->serverTime - from->serverTime, 8 );
	} else {
		MSG_WriteBits( msg, 0, 1 );
		MSG_WriteBits( msg, to->serverTime, 32 );
	}
	if ( from->angles[0] == to->angles[0] &&
		 from->angles[1] == to->angles[1] &&
		 from->angles[2] == to->angles[2] &&
		 from->forwardmove == to->forwardmove &&
		 from->rightmove == to->rightmove &&
		 from->upmove == to->upmove &&
		 from->buttons == to->buttons &&
		 from->wbuttons == to->wbuttons &&
		 from->weapon == to->weapon &&
		 from->gunAimValues[0] == to->gunAimValues[0] &&
		 from->gunAimValues[1] == to->gunAimValues[1] &&
		 from->gunAimValues[2] == to->gunAimValues[2] &&
		 from->gunAimValues[3] == to->gunAimValues[3] &&
		 from->gunAimValues[4] == to->gunAimValues[4] ) {
		MSG_WriteBits( msg, 0, 1 );               // no change
		return;
	}

	MSG_WriteBits( msg, 1, 1 );
	MSG_WriteDelta( msg, from->angles[0], to->angles[0], 16 );
	MSG_WriteDelta( msg, from->angles[1], to->angles[1], 16 );
	MSG_WriteDelta( msg, from->angles[2], to->angles[2], 16 );
	MSG_WriteDelta( msg, from->forwardmove, to->forwardmove, 8 );
	MSG_WriteDelta( msg, from->rightmove, to->rightmove, 8 );
	MSG_WriteDelta( msg, from->upmove, to->upmove, 8 );
	MSG_WriteDelta( msg, from->buttons, to->buttons, 8 );
	MSG_WriteDelta( msg, from->wbuttons, to->wbuttons, 8 );
	MSG_WriteDelta( msg, from->weapon, to->weapon, 8 );
	MSG_WriteDeltaFloat( msg, from->gunAimValues[0], to->gunAimValues[0] );
	MSG_WriteDeltaFloat( msg, from->gunAimValues[1], to->gunAimValues[1] );
	MSG_WriteDeltaFloat( msg, from->gunAimValues[2], to->gunAimValues[2] );
	MSG_WriteDeltaFloat( msg, from->gunAimValues[3], to->gunAimValues[3] );
	MSG_WriteDeltaFloat( msg, from->gunAimValues[4], to->gunAimValues[4] );
}


/*
=====================
MSG_ReadDeltaUsercmd
=====================
*/
void MSG_ReadDeltaUsercmd( msg_t *msg, const usercmd_t *from, usercmd_t *to ) {
	if ( MSG_ReadBits( msg, 1 ) ) {
		to->serverTime = from->serverTime + MSG_ReadBits( msg, 8 );
	} else {
		to->serverTime = MSG_ReadBits( msg, 32 );
	}
	if ( MSG_ReadBits( msg, 1 ) ) {
		to->angles[0] = MSG_ReadDelta( msg, from->angles[0], 16 );
		to->angles[1] = MSG_ReadDelta( msg, from->angles[1], 16 );
		to->angles[2] = MSG_ReadDelta( msg, from->angles[2], 16 );
		to->forwardmove = MSG_ReadDelta( msg, from->forwardmove, 8 );
		to->rightmove = MSG_ReadDelta( msg, from->rightmove, 8 );
		to->upmove = MSG_ReadDelta( msg, from->upmove, 8 );
		to->buttons = MSG_ReadDelta( msg, from->buttons, 8 );
		to->wbuttons = MSG_ReadDelta( msg, from->wbuttons, 8 );
		to->weapon = MSG_ReadDelta( msg, from->weapon, 8 );
		to->gunAimValues[0] = MSG_ReadDeltaFloat( msg, from->gunAimValues[0] );
		to->gunAimValues[1] = MSG_ReadDeltaFloat( msg, from->gunAimValues[1] );
		to->gunAimValues[2] = MSG_ReadDeltaFloat( msg, from->gunAimValues[2] );
		to->gunAimValues[3] = MSG_ReadDeltaFloat( msg, from->gunAimValues[3] );
		to->gunAimValues[4] = MSG_ReadDeltaFloat( msg, from->gunAimValues[4] );
	} else {
		to->angles[0] = from->angles[0];
		to->angles[1] = from->angles[1];
		to->angles[2] = from->angles[2];
		to->forwardmove = from->forwardmove;
		to->rightmove = from->rightmove;
		to->upmove = from->upmove;
		to->buttons = from->buttons;
		to->wbuttons = from->wbuttons;
		to->weapon = from->weapon;
		to->gunAimValues[0] = from->gunAimValues[0];
		to->gunAimValues[1] = from->gunAimValues[1];
		to->gunAimValues[2] = from->gunAimValues[2];
		to->gunAimValues[3] = from->gunAimValues[3];
		to->gunAimValues[4] = from->gunAimValues[4];
	}
}

/*
=============================================================================

netField_t communication

=============================================================================
*/

// if (int)f == f and (int)f + ( 1<<(FLOAT_INT_BITS-1) ) < ( 1 << FLOAT_INT_BITS )
// the float will be sent with FLOAT_INT_BITS, otherwise all 32 bits will be sent
#define FLOAT_INT_BITS  13
#define FLOAT_INT_BIAS  ( 1 << ( FLOAT_INT_BITS - 1 ) )

void MSG_WriteDeltaField( msg_t *msg, const byte *from, const byte *to, const netField_t *field ) {
	int trunc;
	float fullFloat;
	const int *fromF, *toF;

	fromF = (const int *)( from + field->offset );
	toF = (const int *)( to + field->offset );

	if ( *fromF == *toF ) {
		MSG_WriteBits( msg, 0, 1 );    // no change
		return;
	}

	MSG_WriteBits( msg, 1, 1 );    // changed

	if ( field->bits == 0 ) {
		// float
		fullFloat = *(const float *)toF;
		trunc = (int)fullFloat;

		if ( fullFloat == 0.0f ) {
			MSG_WriteBits( msg, 0, 1 );
		} else {
			MSG_WriteBits( msg, 1, 1 );

			if ( trunc == fullFloat && trunc + FLOAT_INT_BIAS >= 0 &&
				 trunc + FLOAT_INT_BIAS < ( 1 << FLOAT_INT_BITS ) ) {
				// send as small integer
				MSG_WriteBits( msg, 0, 1 );
				MSG_WriteBits( msg, trunc + FLOAT_INT_BIAS, FLOAT_INT_BITS );
			} else {
				// send as full floating point value
				MSG_WriteBits( msg, 1, 1 );
				MSG_WriteBits( msg, *toF, 32 );
			}
		}
	} else {
		if ( *toF == 0 ) {
			MSG_WriteBits( msg, 0, 1 );
		} else {
			MSG_WriteBits( msg, 1, 1 );
			// integer
			MSG_WriteBits( msg, *toF, field->bits );
		}
	}
}

void MSG_ReadDeltaField( msg_t *msg, const byte *from, byte *to, const netField_t *field, qboolean print ) {
	int trunc;
	const int *fromF;
	int *toF;

	fromF = (const int *)( from + field->offset );
	toF = (int *)( to + field->offset );

	if ( !MSG_ReadBits( msg, 1 ) ) {
		// no change
		*toF = *fromF;
	} else {
		if ( field->bits == 0 ) {
			// float
			if ( MSG_ReadBits( msg, 1 ) == 0 ) {
				*(float *)toF = 0.0f;
			} else {
				if ( MSG_ReadBits( msg, 1 ) == 0 ) {
					// integral float
					trunc = MSG_ReadBits( msg, FLOAT_INT_BITS );
					// bias to allow equal parts positive and negative
					trunc -= FLOAT_INT_BIAS;
					*(float *)toF = trunc;
					if ( print ) {
						Com_Printf( "%s:%i ", field->name, trunc );
					}
				} else {
					// full floating point value
					*toF = MSG_ReadBits( msg, 32 );
					if ( print ) {
						Com_Printf( "%s:%f ", field->name, *(float *)toF );
					}
				}
			}
		} else {
			if ( MSG_ReadBits( msg, 1 ) == 0 ) {
				*toF = 0;
			} else {
				// integer
				*toF = MSG_ReadBits( msg, field->bits );
				if ( print ) {
					Com_Printf( "%s:%i ", field->name, *toF );
				}
			}
		}
	}
}

/*
=============================================================================

hud elements

=============================================================================
*/


void MSG_WriteDeltaHudElems( msg_t *msg, const hudelem_t *from, const hudelem_t *to, int count ) {
	int inuse;
	int i, j;
	int lc;
	netField_t *field;

	for ( inuse = 0; inuse < count; inuse++ ) {
		if ( to[inuse].type == HE_TYPE_FREE ) {
			break;
		}
	}

	MSG_WriteBits( msg, inuse, HUDELEM_COUNT_BITS );

	for ( i = 0; i < inuse; i++ ) {
		lc = 0;
		for ( j = 0, field = hudElemFields; (unsigned int)j < sizeof( hudElemFields ) / sizeof( hudElemFields[0] );
			  j++, field++ ) {
			if ( *(int *)( (byte *)&from[i] + field->offset ) != *(int *)( (byte *)&to[i] + field->offset ) ) {
				lc = j;
			}
		}

		MSG_WriteBits( msg, lc, HUDELEM_FIELD_BITS );

		for ( j = 0; j <= lc; j++ ) {
			MSG_WriteDeltaField( msg, (const byte *)&from[i], (const byte *)&to[i], &hudElemFields[j] );
		}
	}
}

void MSG_ReadDeltaHudElems( msg_t *msg, const hudelem_t *from, hudelem_t *to, int count ) {
	int inuse;
	int i, j;
	int lc;

	inuse = MSG_ReadBits( msg, HUDELEM_COUNT_BITS );

	for ( i = 0; i < inuse; i++ ) {
		lc = MSG_ReadBits( msg, HUDELEM_FIELD_BITS );

		for ( j = 0; j <= lc; j++ ) {
			MSG_ReadDeltaField( msg, (const byte *)&from[i], (byte *)&to[i], &hudElemFields[j], qfalse );
		}
		for ( ; (unsigned int)j < sizeof( hudElemFields ) / sizeof( hudElemFields[0] ); j++ ) {
			*(int *)( (byte *)&to[i] + hudElemFields[j].offset ) = *(int *)( (byte *)&from[i] + hudElemFields[j].offset );
		}
	}

	memset( &to[inuse], 0, ( count - inuse ) * sizeof( hudelem_t ) );
}

/*
============================================================================

plyer_state_t communication

============================================================================
*/


/*
=============
MSG_WriteDeltaPlayerstate

=============
*/
void MSG_WriteDeltaPlayerstate( msg_t *msg, const playerState_t *from, const playerState_t *to ) {
	int i, j;
	playerState_t dummy;
	int statsbits;
	int ammobits[4];
	int clipbits;
	int numFields;
	const netField_t *field;
	const int *fromF, *toF;
	float fullFloat;
	int trunc;
	int startBit, endBit;
	int print;

	if ( !from ) {
		from = &dummy;
		memset( &dummy, 0, sizeof( dummy ) );
	}

	if ( msg->bit == 0 ) {
		startBit = msg->cursize * 8 - GENTITYNUM_BITS;
	} else {
		startBit = ( msg->cursize - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
	}

	// shownet 2/3 will interleave with other printed info, -2 will
	// just print the delta records
	if ( cl_shownet && ( cl_shownet->integer >= 2 || cl_shownet->integer == -2 ) ) {
		print = 1;
		Com_Printf( "W|%3i: playerstate ", msg->cursize );
	} else {
		print = 0;
	}

	numFields = sizeof( playerStateFields ) / sizeof( playerStateFields[0] );
	for ( i = 0, field = playerStateFields ; i < numFields ; i++, field++ ) {
		fromF = (const int *)( (const byte *)from + field->offset );
		toF = (const int *)( (const byte *)to + field->offset );

		if ( *fromF == *toF ) {
			MSG_WriteBits( msg, 0, 1 );   // no change
			continue;
		}

		MSG_WriteBits( msg, 1, 1 );   // changed

		if ( field->bits == 0 ) {
			// float
			fullFloat = *(const float *)toF;
			trunc = (int)fullFloat;

			if ( trunc == fullFloat && trunc + FLOAT_INT_BIAS >= 0 &&
				 trunc + FLOAT_INT_BIAS < ( 1 << FLOAT_INT_BITS ) ) {
				// send as small integer
				MSG_WriteBits( msg, 0, 1 );
				MSG_WriteBits( msg, trunc + FLOAT_INT_BIAS, FLOAT_INT_BITS );
				if ( print ) {
					Com_Printf( "%s:%i ", field->name, trunc );
				}
			} else {
				// send as full floating point value
				MSG_WriteBits( msg, 1, 1 );
				MSG_WriteBits( msg, *toF, 32 );
				if ( print ) {
					Com_Printf( "%s:%f ", field->name, *(const float *)toF );
				}
			}
		} else {
			// integer
			MSG_WriteBits( msg, *toF, field->bits );
			if ( print ) {
				Com_Printf( "%s:%i ", field->name, *toF );
			}
		}
	}

	//
	// send the arrays
	//

	statsbits = 0;
	for ( i = 0 ; i < 16 ; i++ ) {
		if ( to->stats[i] != from->stats[i] ) {
			statsbits |= 1 << i;
		}
	}
	if ( statsbits ) {
		MSG_WriteBits( msg, 1, 1 );   // changed
		MSG_WriteShort( msg, statsbits );
		for ( i = 0 ; i < 16 ; i++ ) {
			if ( statsbits & ( 1 << i ) ) {
				MSG_WriteShort( msg, to->stats[i] );
			}
		}
	} else {
		MSG_WriteBits( msg, 0, 1 );   // no change
	}

	// ammo
	for ( j = 0; j < 4; j++ ) {
		ammobits[j] = 0;
		for ( i = 0 ; i < 16 ; i++ ) {
			if ( to->ammo[i + ( j * 16 )] != from->ammo[i + ( j * 16 )] ) {
				ammobits[j] |= 1 << i;
			}
		}
	}

	if ( ammobits[0] || ammobits[1] || ammobits[2] || ammobits[3] ) {
		MSG_WriteBits( msg, 1, 1 );   // changed
		for ( j = 0; j < 4; j++ ) {
			if ( ammobits[j] ) {
				MSG_WriteBits( msg, 1, 1 );   // changed
				MSG_WriteShort( msg, ammobits[j] );
				for ( i = 0 ; i < 16 ; i++ ) {
					if ( ammobits[j] & ( 1 << i ) ) {
						MSG_WriteShort( msg, to->ammo[i + ( j * 16 )] );
					}
				}
			} else {
				MSG_WriteBits( msg, 0, 1 );   // no change
			}
		}
	} else {
		MSG_WriteBits( msg, 0, 1 );   // no change
	}

	// ammo in clip
	for ( j = 0; j < 4; j++ ) {
		clipbits = 0;
		for ( i = 0 ; i < 16 ; i++ ) {
			if ( to->ammoclip[i + ( j * 16 )] != from->ammoclip[i + ( j * 16 )] ) {
				clipbits |= 1 << i;
			}
		}
		if ( clipbits ) {
			MSG_WriteBits( msg, 1, 1 );   // changed
			MSG_WriteShort( msg, clipbits );
			for ( i = 0 ; i < 16 ; i++ ) {
				if ( clipbits & ( 1 << i ) ) {
					MSG_WriteShort( msg, to->ammoclip[i + ( j * 16 )] );
				}
			}
		} else {
			MSG_WriteBits( msg, 0, 1 );   // no change
		}
	}

	if ( !memcmp( from->hud, to->hud, sizeof( to->hud ) ) ) {
		MSG_WriteBits( msg, 0, 1 );   // no change
	} else {
		MSG_WriteBits( msg, 1, 1 );   // changed
		MSG_WriteDeltaHudElems( msg, from->hud, to->hud, MAX_HUDELEMENTS );
	}

	if ( print ) {
		if ( msg->bit == 0 ) {
			endBit = msg->cursize * 8 - GENTITYNUM_BITS;
		} else {
			endBit = ( msg->cursize - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
		}
		Com_Printf( " (%i bits)\n", endBit - startBit );
	}
}


/*
===================
MSG_ReadDeltaPlayerstate
===================
*/
void MSG_ReadDeltaPlayerstate( msg_t *msg, const playerState_t *from, playerState_t *to ) {
	int i, j;
	int bits;
	const netField_t *field;
	int numFields;
	int startBit, endBit;
	int print;
	const int *fromF;
	int *toF;
	int trunc;
	playerState_t dummy;

	if ( !from ) {
		from = &dummy;
		memset( &dummy, 0, sizeof( dummy ) );
	}
	*to = *from;

	if ( msg->bit == 0 ) {
		startBit = msg->readcount * 8 - GENTITYNUM_BITS;
	} else {
		startBit = ( msg->readcount - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
	}

	// shownet 2/3 will interleave with other printed info, -2 will
	// just print the delta records
	if ( cl_shownet && ( cl_shownet->integer >= 2 || cl_shownet->integer == -2 ) ) {
		print = 1;
		Com_Printf( "%3i: playerstate ", msg->readcount );
	} else {
		print = 0;
	}

	numFields = sizeof( playerStateFields ) / sizeof( playerStateFields[0] );
	for ( i = 0, field = playerStateFields ; i < numFields ; i++, field++ ) {
		fromF = (const int *)( (const byte *)from + field->offset );
		toF = (int *)( (byte *)to + field->offset );

		if ( !MSG_ReadBits( msg, 1 ) ) {
			// no change
			*toF = *fromF;
		} else {
			if ( field->bits == 0 ) {
				// float
				if ( MSG_ReadBits( msg, 1 ) == 0 ) {
					// integral float
					trunc = MSG_ReadBits( msg, FLOAT_INT_BITS );
					// bias to allow equal parts positive and negative
					trunc -= FLOAT_INT_BIAS;
					*(float *)toF = trunc;
					if ( print ) {
						Com_Printf( "%s:%i ", field->name, trunc );
					}
				} else {
					// full floating point value
					*toF = MSG_ReadBits( msg, 32 );
					if ( print ) {
						Com_Printf( "%s:%f ", field->name, *(float *)toF );
					}
				}
			} else {
				// integer
				*toF = MSG_ReadBits( msg, field->bits );
				if ( print ) {
					Com_Printf( "%s:%i ", field->name, *toF );
				}
			}
		}
	}

	// read the arrays

	// parse stats
	if ( MSG_ReadBits( msg, 1 ) ) {
		LOG( "PS_STATS" );
		bits = MSG_ReadShort( msg );
		for ( i = 0 ; i < 16 ; i++ ) {
			if ( bits & ( 1 << i ) ) {
				to->stats[i] = MSG_ReadShort( msg );
			}
		}
	}

	// parse ammo

	// ammo
	if ( MSG_ReadBits( msg, 1 ) ) {         // check for any ammo change (0-63)
		for ( j = 0; j < 4; j++ ) {
			if ( MSG_ReadBits( msg, 1 ) ) {
				LOG( "PS_AMMO" );
				bits = MSG_ReadShort( msg );
				for ( i = 0 ; i < 16 ; i++ ) {
					if ( bits & ( 1 << i ) ) {
						to->ammo[i + ( j * 16 )] = MSG_ReadShort( msg );
					}
				}
			}
		}
	}

	// ammo in clip
	for ( j = 0; j < 4; j++ ) {
		if ( MSG_ReadBits( msg, 1 ) ) {
			LOG( "PS_AMMOCLIP" );
			bits = MSG_ReadShort( msg );
			for ( i = 0 ; i < 16 ; i++ ) {
				if ( bits & ( 1 << i ) ) {
					to->ammoclip[i + ( j * 16 )] = MSG_ReadShort( msg );
				}
			}
		}
	}

	if ( MSG_ReadBits( msg, 1 ) ) {
		MSG_ReadDeltaHudElems( msg, from->hud, to->hud, MAX_HUDELEMENTS );
	}

	if ( print ) {
		if ( msg->bit == 0 ) {
			endBit = msg->readcount * 8 - GENTITYNUM_BITS;
		} else {
			endBit = ( msg->readcount - 1 ) * 8 + msg->bit - GENTITYNUM_BITS;
		}
		Com_Printf( " (%i bits)\n", endBit - startBit );
	}
}

int msg_hData[256] = {
	250315,  41193,   6292,   7106,   3730,   3750,   6110,  23283,
	 33317,   6950,   7838,   9714,   9257,  17259,   3949,   1778,
	  8288,   1604,   1590,   1663,   1100,   1213,   1238,   1134,
	  1749,   1059,   1246,   1149,   1273,   4486,   2805,   3472,
	 21819,   1159,   1670,   1066,   1043,   1012,   1053,   1070,
	  1726,    888,   1180,    850,    960,    780,   1752,   3296,
	 10630,   4514,   5881,   2685,   4650,   3837,   2093,   1867,
	  2584,   1949,   1972,    940,   1134,   1788,   1670,   1206,
	  5719,   6128,   7222,   6654,   3710,   3795,   1492,   1524,
	  2215,   1140,   1355,    971,   2180,   1248,   1328,   1195,
	  1770,   1078,   1264,   1266,   1168,    965,   1155,   1186,
	  1347,   1228,   1529,   1600,   2617,   2048,   2546,   3275,
	  2410,   3585,   2504,   2800,   2675,   6146,   3663,   2840,
	 14253,   3164,   2221,   1687,   3208,   2739,   3512,   4796,
	  4091,   3515,   5288,   4016,   7937,   6031,   5360,   3924,
	  4892,   3743,   4566,   4807,   5852,   6400,   6225,   8291,
	 23243,   7838,   7073,   8935,   5437,   4483,   3641,   5256,
	  5312,   5328,   5370,   3492,   2458,   1694,   1821,   2121,
	  1916,   1149,   1516,   1367,   1236,   1029,   1258,   1104,
	  1245,   1006,   1149,   1025,   1241,    952,   1287,    997,
	  1713,   1009,   1187,    879,   1099,    929,   1078,    951,
	  1656,    930,   1153,   1030,   1262,   1062,   1214,   1060,
	  1621,    930,   1106,    912,   1034,    892,   1158,    990,
	  1175,    850,   1121,    903,   1087,    920,   1144,   1056,
	  3462,   2240,   4397,  12136,   7758,   1345,   1307,   3278,
	  1950,    886,   1023,   1112,   1077,   1042,   1061,   1071,
	  1484,   1001,   1096,    915,   1052,    995,   1070,    876,
	  1111,    851,   1059,    805,   1112,    923,   1103,    817,
	  1899,   1872,    976,    841,   1127,    956,   1159,    950,
	  7791,    954,   1289,    933,   1127,   3207,   1020,    927,
	  1355,    768,   1040,    745,    952,    805,   1073,    740,
	  1013,    805,   1008,    796,    996,   1057,  11457,  13504
};

void MSG_initHuffman( void ) {
	int i,j;

	msgInit = qtrue;
	Huff_Init( &msgHuff );
	for ( i = 0; i < 256; i++ ) {
		for ( j = 0; j < msg_hData[i]; j++ ) {
			Huff_addRef( &msgHuff.compressor,    (byte)i );            // Do update
			Huff_addRef( &msgHuff.decompressor,  (byte)i );            // Do update
		}
	}
}
