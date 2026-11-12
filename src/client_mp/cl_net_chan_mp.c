#include "../qcommon/qcommon.h"
#include "cl_vm.h"
#include "cl_local.h"

#define MAX_STRING_CHARS_CMD    1024

#define PROFILE_LINE_SIZE       1024

void CL_Netchan_Encode( byte *data, int length ) {
	const char *string;
	int         index;
	int         i;
	byte        key;

	string = &clc.serverCommands[ MAX_STRING_CHARS_CMD *
								  ( clc.serverCommandSequence & ( MAX_RELIABLE_COMMANDS - 1 ) ) ];
	index = 0;
	key = (byte) ( clc.challenge ^ cl.serverId ^ clc.serverMessageSequence );

	for ( i = 0; i < length; i++, data++ ) {
		if ( !string[index] ) {
			index = 0;
		}
		key ^= (byte) ( string[index] << ( i & 1 ) );
		index++;
		*data ^= key;
	}
}

void CL_Netchan_Decode( byte *data, int length ) {
	const char *string;
	int         index;
	int         i;
	byte        key;

	string = &clc.reliableCommands[ MAX_STRING_CHARS_CMD *
							( clc.reliableAcknowledge & ( MAX_RELIABLE_COMMANDS - 1 ) ) ];
	index = 0;
	key = (byte) ( clc.challenge ^ clc.serverMessageSequence );

	for ( i = 0; i < length; i++, data++ ) {
		if ( !string[index] ) {
			index = 0;
		}
		key ^= (byte) ( string[index] << ( i & 1 ) );
		index++;
		*data ^= key;
	}
}

void CL_Netchan_TransmitNextFragment( netchan_t *chan ) {
	Netchan_TransmitNextFragment( chan );
}

void CL_Netchan_Transmit( byte *data, int length, netchan_t *chan ) {
	CL_Netchan_Encode( data + 9, length - 9 );
	Netchan_Transmit( chan, length, data );
}

void CL_Netchan_AddOOBProfilePacket( int iSize ) {
	if ( !net_profile->integer ) {
		return;
	}

	NetProf_PrepProfiling( &clc.pProf );
	NetProf_AddPacket( (netProfileStream_t *)clc.pProf, iSize, 0 );
}

void CL_Netchan_SendOOBPacket( int length, const void *data, netadr_t to ) {
	if ( *(const int *)data != -1 ) {
		Com_Printf( "CL_Netchan_SendOOBPacket used to send non-OOB packet.\n" );
	}

	NetProf_PrepProfiling( &clc.pProf );
	NET_SendPacket( NS_CLIENT, length, data, to );

	if ( net_profile->integer ) {
		NetProf_PrepProfiling( &clc.pProf );
		NetProf_AddPacket( (netProfileStream_t *)clc.pProf, length, 0 );
	}
}

void CL_Netchan_UpdateProfileStats( void ) {
	if ( clc.netchan.pProf ) {
		NetProf_UpdateStatistics( &clc.netchan.pProf->send );
		NetProf_UpdateStatistics( &clc.netchan.pProf->receive );
	}

	if ( clc.pProf ) {
		NetProf_UpdateStatistics( &clc.pProf->send );
		NetProf_UpdateStatistics( &clc.pProf->receive );
	}
}

void CL_ProfDraw( int y, const char *text ) {
	CL_DrawString( 32, y, text, 0, 8, 10, 0 );
}

void CL_Netchan_PrintProfileStats( qboolean bPrintToConsole ) {
	netProfileInfo_t    *oob;
	netProfileInfo_t    *prof;
	int y;
	int sendBps;
	int recvBps;
	char line[PROFILE_LINE_SIZE];

	sendBps = 0;
	recvBps = 0;
	y = 80;

	CL_Netchan_UpdateProfileStats();

	if ( bPrintToConsole ) {
		Com_Printf( "\n\n" );
	}

	Com_sprintf( line, PROFILE_LINE_SIZE, "====================" );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n", line );
	} else {
		y += 10;
		CL_ProfDraw( y, line );
	}

	Com_sprintf( line, PROFILE_LINE_SIZE, "Client Network Profile:" );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n\n", line );
	} else {
		y += 10;
		CL_ProfDraw( y, line );
		y += 10;
	}

	Com_sprintf( line, PROFILE_LINE_SIZE,
				 "      Source    bps   max   min frag%%" );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n", line );
	} else {
		y += 10;
		CL_ProfDraw( y, line );
	}

	if ( clc.pProf ) {
		oob = clc.pProf;
		sendBps = oob->send.iBytesPerSecond;
		recvBps = oob->receive.iBytesPerSecond;

		Com_sprintf( line, PROFILE_LINE_SIZE, "    OOB Sent: %5i %5i %5i    -",
					 oob->send.iBytesPerSecond,
					 oob->send.iLargestPacket,
					 oob->send.iSmallestPacket );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}

		Com_sprintf( line, PROFILE_LINE_SIZE, "OOB Recieved: %5i %5i %5i    -",
					 oob->receive.iBytesPerSecond,
					 oob->receive.iLargestPacket,
					 oob->receive.iSmallestPacket );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}
	} else {
		Com_sprintf( line, PROFILE_LINE_SIZE,
					 "    OOB Sent:     0     0     0    -" );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}

		Com_sprintf( line, PROFILE_LINE_SIZE,
					 "OOB Recieved:     0     0     0    -" );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}
	}

	if ( clc.netchan.pProf ) {
		prof = clc.netchan.pProf;
		sendBps += prof->send.iBytesPerSecond;
		recvBps += prof->receive.iBytesPerSecond;

		Com_sprintf( line, PROFILE_LINE_SIZE,
					 "        Sent: %5i %5i %5i  %3i%%",
					 prof->send.iBytesPerSecond,
					 prof->send.iLargestPacket,
					 prof->send.iSmallestPacket,
					 prof->send.iFragmentPercentage );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}

		Com_sprintf( line, PROFILE_LINE_SIZE,
					 "    Recieved: %5i %5i %5i  %3i%%",
					 prof->receive.iBytesPerSecond,
					 prof->receive.iLargestPacket,
					 prof->receive.iSmallestPacket,
					 prof->receive.iFragmentPercentage );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}
	} else {
		Com_sprintf( line, PROFILE_LINE_SIZE,
					 "        Sent:     0     0     0    0%" );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}

		Com_sprintf( line, PROFILE_LINE_SIZE,
					 "    Recieved:     0     0     0    0%" );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			CL_ProfDraw( y, line );
		}
	}

	Com_sprintf( line, PROFILE_LINE_SIZE, "       Total: %5i",
				 sendBps + recvBps );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n", line );
	} else {
		y += 10;
		CL_ProfDraw( y, line );
	}
}
