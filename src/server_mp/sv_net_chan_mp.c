#include "server.h"

#include <string.h>

void SV_Netchan_Encode( client_t *client, byte *data, int length ) {
	const char  *string;
	int i;
	int index;
	byte key;

	string = client->lastClientCommandString;
	index = 0;
	key = (byte)client->challenge ^ (byte)client->netchan.outgoingSequence;

	for ( i = 0 ; i < length ; i++, data++ ) {
		if ( !string[index] ) {
			index = 0;
		}
		key ^= (byte)( string[index] << ( i & 1 ) );
		index++;
		*data ^= key;
	}
}

void SV_Netchan_Decode( client_t *client, byte *data, int length ) {
	const char  *string;
	int i;
	int index;
	byte key;

	string = client->reliableCommands[client->reliableAcknowledge
									  & ( MAX_RELIABLE_COMMANDS - 1 )].command;

	index = 0;
	key = (byte)client->serverId
		  ^ (byte)client->challenge
		  ^ (byte)client->messageAcknowledge;

	for ( i = 0 ; i < length ; i++, data++ ) {
		if ( !string[index] ) {
			index = 0;
		}
		key ^= (byte)( string[index] << ( i & 1 ) );
		index++;
		*data ^= key;
	}
}

void SV_Netchan_TransmitNextFragment( netchan_t *chan ) {
	Netchan_TransmitNextFragment( chan );
}

void SV_Netchan_Transmit( client_t *client, byte *data, int length ) {
	SV_Netchan_Encode( client, data + 4, length - 4 );
	Netchan_Transmit( &client->netchan, length, data );
}

void SV_Netchan_AddOOBProfilePacket( int iSize ) {
	if ( !net_profile->integer ) {
		return;
	}

	NetProf_PrepProfiling( &svs.pOOBProf );
	NetProf_AddPacket( &svs.pOOBProf->send, iSize, 0 );
}

void SV_Netchan_SendOOBPacket( int length, const void *data, netadr_t to ) {
	if ( *(const int *)data != -1 ) {
		Com_Printf( "SV_Netchan_SendOOBPacket used to send non-OOB packet.\n" );
	}

	NetProf_PrepProfiling( &svs.pOOBProf );
	NET_SendPacket( NS_SERVER, length, data, to );

	if ( net_profile->integer ) {
		NetProf_PrepProfiling( &svs.pOOBProf );
		NetProf_AddPacket( &svs.pOOBProf->send, length, 0 );
	}
}

void SV_Netchan_UpdateProfileStats( void ) {
	client_t    *cl;
	int i;

	if ( !svs.clients ) {
		return;
	}

	if ( svs.pOOBProf ) {
		NetProf_UpdateStatistics( &svs.pOOBProf->send );
		NetProf_UpdateStatistics( &svs.pOOBProf->receive );
	}

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( !cl->state ) {
			continue;
		}
		if ( !cl->netchan.pProf ) {
			continue;
		}
		NetProf_UpdateStatistics( &cl->netchan.pProf->send );
		NetProf_UpdateStatistics( &cl->netchan.pProf->receive );
	}
}

void SV_ProfDraw( int y, const char *text ) {
	CL_DrawString( 32, y, text, 0, 6, 8, 0 );
}

void SV_Netchan_PrintProfileStats( qboolean bPrintToConsole ) {
	netProfileInfo_t    *prof;
	client_t            *cl;
	int i;
	int y;
	int sendBps, sendPackets, sendFragments;
	int recvBps, recvPackets, recvFragments;
	int sendLargest, sendSmallest;
	int recvLargest, recvSmallest;
	int totalLargest, totalSmallest, totalFragPct;
	int sendFragPct, recvFragPct;
	char name[32];
	char line[1024];

	sendSmallest = 9999;
	recvSmallest = 9999;
	sendBps = 0;
	recvBps = 0;
	sendPackets = 0;
	recvPackets = sendFragments = 0;
	recvFragments = 0;
	sendLargest = 0;
	recvLargest = 0;
	y = 80;

	if ( !svs.clients ) {
		return;
	}

	SV_Netchan_UpdateProfileStats();

	if ( bPrintToConsole ) {
		Com_Printf( "\n\n" );
	}

	Com_sprintf( line, sizeof( line ), "====================" );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n", line );
	} else {
		y += 10;
		SV_ProfDraw( y, line );
	}

	Com_sprintf( line, sizeof( line ), "Server Network Profile:" );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n\n", line );
	} else {
		/* leave a blank row after the title */
		y += 10;
		SV_ProfDraw( y, line );
		y += 10;
	}

	Com_sprintf( line, sizeof( line ),
				 "                    | Sent To                "
				 "| Recieved From          | Total Source Traffic   |" );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n", line );
	} else {
		y += 10;
		SV_ProfDraw( y, line );
	}

	Com_sprintf( line, sizeof( line ),
				 "              Source|   bps|  max|  min|frag%%"
				 "|   bps|  max|  min|frag%%|   bps|  max|  min|frag%%|" );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n", line );
	} else {
		y += 10;
		SV_ProfDraw( y, line );
	}

	prof = svs.pOOBProf;
	if ( prof ) {
		sendBps = prof->send.iBytesPerSecond;
		sendPackets = prof->send.iCountedPackets;
		sendFragments = prof->send.iCountedFragments;
		recvBps = prof->receive.iBytesPerSecond;
		recvPackets = prof->receive.iCountedPackets;
		recvFragments = prof->receive.iCountedFragments;

		if ( prof->send.iLargestPacket > 0 ) {
			sendLargest = prof->send.iLargestPacket;
		}
		if ( prof->send.iSmallestPacket < 9999 ) {
			sendSmallest = prof->send.iSmallestPacket;
		}
		if ( prof->receive.iLargestPacket > 0 ) {
			recvLargest = prof->receive.iLargestPacket;
		}
		if ( prof->receive.iSmallestPacket < 9999 ) {
			recvSmallest = prof->receive.iSmallestPacket;
		}
	}

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( !cl->state ) {
			continue;
		}
		prof = cl->netchan.pProf;
		if ( !prof ) {
			continue;
		}

		sendBps += prof->send.iBytesPerSecond;
		sendPackets += prof->send.iCountedPackets;
		sendFragments += prof->send.iCountedFragments;
		recvBps += prof->receive.iBytesPerSecond;
		recvPackets += prof->receive.iCountedPackets;
		recvFragments += prof->receive.iCountedFragments;

		if ( prof->send.iLargestPacket > sendLargest ) {
			sendLargest = prof->send.iLargestPacket;
		}
		if ( prof->send.iSmallestPacket < sendSmallest ) {
			sendSmallest = prof->send.iSmallestPacket;
		}
		if ( prof->receive.iLargestPacket > recvLargest ) {
			recvLargest = prof->receive.iLargestPacket;
		}
		if ( prof->receive.iSmallestPacket < recvSmallest ) {
			recvSmallest = prof->receive.iSmallestPacket;
		}
	}

	if ( recvPackets + sendPackets <= 0 || recvFragments + sendFragments <= 0 ) {
		totalFragPct = 0;
	} else {
		totalFragPct = 100 * ( recvFragments + sendFragments )
					   / ( recvPackets + sendPackets );
	}

	totalSmallest = ( sendSmallest < recvSmallest ) ? sendSmallest : recvSmallest;
	totalLargest = ( sendLargest > recvLargest ) ? sendLargest : recvLargest;

	recvFragPct = recvPackets ? ( 100 * recvFragments / recvPackets ) : 0;
	sendFragPct = sendPackets ? ( 100 * sendFragments / sendPackets ) : 0;

	Com_sprintf( line, sizeof( line ),
				 "              Totals:%6i|%5i|%5i| %3i%%"
				 "|%6i|%5i|%5i| %3i%%|%6i|%5i|%5i| %3i%%|",
				 sendBps, sendLargest, sendSmallest, sendFragPct,
				 recvBps, recvLargest, recvSmallest, recvFragPct,
				 recvBps + sendBps, totalLargest, totalSmallest, totalFragPct );
	if ( bPrintToConsole ) {
		Com_Printf( "%s\n", line );
	} else {
		y += 10;
		SV_ProfDraw( y, line );
	}

	prof = svs.pOOBProf;
	if ( prof ) {
		int oobFragPct;
		int oobSmallest;
		int oobLargest;

		if ( prof->receive.iCountedPackets + prof->send.iCountedPackets <= 0
			 || prof->receive.iCountedFragments
			 + prof->send.iCountedFragments <= 0 ) {
			oobFragPct = 0;
		} else {
			oobFragPct = 100 * ( prof->receive.iCountedFragments
								 + prof->send.iCountedFragments )
						 / ( prof->receive.iCountedPackets
							 + prof->send.iCountedPackets );
		}

		oobSmallest = ( prof->send.iSmallestPacket < prof->receive.iSmallestPacket )
					  ? prof->send.iSmallestPacket : prof->receive.iSmallestPacket;
		oobLargest = ( prof->send.iLargestPacket > prof->receive.iLargestPacket )
					 ? prof->send.iLargestPacket : prof->receive.iLargestPacket;

		Com_sprintf( line, sizeof( line ),
					 "  OutOfBand Messages: %5i|%5i|%5i| %3i%%"
					 "| %5i|%5i|%5i| %3i%%| %5i|%5i|%5i| %3i%%|",
					 prof->send.iBytesPerSecond, prof->send.iLargestPacket,
					 prof->send.iSmallestPacket, prof->send.iFragmentPercentage,
					 prof->receive.iBytesPerSecond, prof->receive.iLargestPacket,
					 prof->receive.iSmallestPacket,
					 prof->receive.iFragmentPercentage,
					 prof->receive.iBytesPerSecond + prof->send.iBytesPerSecond,
					 oobLargest, oobSmallest, oobFragPct );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			SV_ProfDraw( y, line );
		}
	} else {
		Com_sprintf( line, sizeof( line ),
					 "  OutOfBand Messages:     0|    0|    0|   - "
					 "|     0|    0|    0|   - |     0|    0|    0|   - |" );
		if ( bPrintToConsole ) {
			Com_Printf( "%s\n", line );
		} else {
			y += 10;
			SV_ProfDraw( y, line );
		}
	}

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( !cl->state ) {
			continue;
		}

		strncpy( name, cl->name, 17 );
		name[16] = 0;

		prof = cl->netchan.pProf;
		if ( prof ) {
			int fragPct;
			int smallest;
			int largest;

			if ( prof->receive.iCountedPackets + prof->send.iCountedPackets <= 0
				 || prof->receive.iCountedFragments
				 + prof->send.iCountedFragments <= 0 ) {
				fragPct = 0;
			} else {
				fragPct = 100 * ( prof->receive.iCountedFragments
								  + prof->send.iCountedFragments )
						  / ( prof->receive.iCountedPackets
							  + prof->send.iCountedPackets );
			}

			smallest = ( prof->send.iSmallestPacket
						 < prof->receive.iSmallestPacket )
					   ? prof->send.iSmallestPacket
					   : prof->receive.iSmallestPacket;
			largest = ( prof->send.iLargestPacket > prof->receive.iLargestPacket )
					  ? prof->send.iLargestPacket : prof->receive.iLargestPacket;

			Com_sprintf( line, sizeof( line ),
						 "#%2i-%16s: %5i|%5i|%5i| %3i%%"
						 "| %5i|%5i|%5i| %3i%%| %5i|%5i|%5i| %3i%%|",
						 i, name,
						 prof->send.iBytesPerSecond, prof->send.iLargestPacket,
						 prof->send.iSmallestPacket,
						 prof->send.iFragmentPercentage,
						 prof->receive.iBytesPerSecond,
						 prof->receive.iLargestPacket,
						 prof->receive.iSmallestPacket,
						 prof->receive.iFragmentPercentage,
						 prof->receive.iBytesPerSecond
						 + prof->send.iBytesPerSecond,
						 largest, smallest, fragPct );
			if ( bPrintToConsole ) {
				Com_Printf( "%s\n", line );
			} else {
				y += 10;
				SV_ProfDraw( y, line );
			}
		} else {
			Com_sprintf( line, sizeof( line ),
						 "#%2i-%16s:     0|    0|    0|   0%%"
						 "|     0|    0|    0|   0%%|     0|    0|    0|   0%%|",
						 i, name );
			if ( bPrintToConsole ) {
				Com_Printf( "%s\n", line );
			} else {
				y += 10;
				SV_ProfDraw( y, line );
			}
		}
	}
}
