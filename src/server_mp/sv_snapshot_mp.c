#include "server.h"

#include <string.h>
#include <float.h>

#define SNAPFLAG_RATE_DELAYED   1
#define SNAPFLAG_NOT_ACTIVE     2

#define MAX_SNAPSHOT_ENTITIES   1024

#define SVF_PORTAL              0x00000010

/* the largest archived snapshot */
#define SV_ARCHIVE_MSG_BYTES    0x20000

#define MSG_CLIENT_NUM_BITS     6

#define MAX_TOTAL_ENT_LEAFS     128

#define SV_NO_MORE_CLIENTS      99999

#define PMF_ARCHIVE_HIDE_VIEWENTITY 0x00010000


/*
=================
SV_SvEntityNum
=================
*/
#define SV_SvEntityNum( num )   ( &sv.svEntities[num] )

void SV_EmitPacketEntities( int from_num_entities, int from_first_entity,
							int to_num_entities, int to_first_entity,
							msg_t *msg ) {
	entityState_t   *oldent, *newent;
	int oldindex, newindex;
	int oldnum, newnum;

	newent = NULL;
	oldent = NULL;
	newindex = 0;
	oldindex = 0;

	while ( 1 ) {
		if ( newindex >= to_num_entities ) {
			if ( oldindex >= from_num_entities ) {
				break;
			}
			newnum = 9999;
		} else {
			newent = &svs.snapshotEntities[( to_first_entity + newindex )
										   % svs.numSnapshotEntities];
			newnum = newent->number;
		}

		if ( oldindex >= from_num_entities ) {
			oldnum = 9999;
		} else {
			oldent = &svs.snapshotEntities[( from_first_entity + oldindex )
										   % svs.numSnapshotEntities];
			oldnum = oldent->number;
		}

		if ( newnum == oldnum ) {
			MSG_WriteDeltaEntity( msg, oldent, newent, qfalse );
			oldindex++;
			newindex++;
			continue;
		}

		if ( newnum < oldnum ) {
			MSG_WriteDeltaEntity( msg, &SV_SvEntityNum( newnum )->baseline, newent, qtrue );
			newindex++;
			continue;
		}

		if ( newnum > oldnum ) {
			MSG_WriteDeltaEntity( msg, oldent, NULL, qtrue );
			oldindex++;
			continue;
		}
	}

	MSG_WriteBits( msg, ENTITYNUM_NONE, 10 );
}

void SV_EmitPacketClients( int from_num_clients, int from_first_client,
						   int to_num_clients, int to_first_client,
						   msg_t *msg ) {
	const clientState_t *oldclient;
	const clientState_t *newclient;
	int oldindex, newindex;
	int oldnum, newnum;

	newclient = NULL;
	oldclient = NULL;
	newindex = 0;
	oldindex = 0;

	while ( 1 ) {
		if ( newindex >= to_num_clients ) {
			if ( oldindex >= from_num_clients ) {
				break;
			}
			newnum = 9999;
		} else {
			newclient = &svs.snapshotClients[( to_first_client + newindex ) % svs.numSnapshotClients];
			newnum = newclient->clientNum;
		}

		if ( oldindex >= from_num_clients ) {
			oldnum = 9999;
		} else {
			oldclient = &svs.snapshotClients[( from_first_client + oldindex ) % svs.numSnapshotClients];
			oldnum = oldclient->clientNum;
		}

		if ( newnum == oldnum ) {
			MSG_WriteDeltaClient( msg, oldclient, newclient, qfalse );
			oldindex++;
			newindex++;
			continue;
		}

		if ( newnum < oldnum ) {
			MSG_WriteDeltaClient( msg, NULL, newclient, qtrue );
			newindex++;
			continue;
		}

		if ( newnum > oldnum ) {
			MSG_WriteDeltaClient( msg, oldclient, NULL, qtrue );
			oldindex++;
			continue;
		}
	}

	MSG_WriteBit0( msg );
}

void SV_WriteSnapshotToClient( client_t *client, msg_t *msg ) {
	clientSnapshot_t    *frame;
	clientSnapshot_t    *oldframe;
	int lastframe;
	int snapFlags;
	int from_num_entities, from_first_entity;
	int from_num_clients, from_first_client;
	int i;

	frame = &client->frames[client->netchan.outgoingSequence & PACKET_MASK];

	if ( client->deltaMessage <= 0 || client->state != CS_ACTIVE ) {
		oldframe = NULL;
		lastframe = 0;
	} else if ( client->netchan.outgoingSequence - client->deltaMessage
				>= PACKET_BACKUP - 3 ) {
		Com_DPrintf( "%s: Delta request from out of date packet.\n",
					 client->name );
		oldframe = NULL;
		lastframe = 0;
	} else {
		oldframe = &client->frames[client->deltaMessage & PACKET_MASK];
		lastframe = client->netchan.outgoingSequence - client->deltaMessage;

		if ( oldframe->first_entity
			 < svs.nextSnapshotEntities - svs.numSnapshotEntities ) {
			Com_DPrintf( "%s: Delta request from out of date entities.\n",
						 client->name );
			oldframe = NULL;
			lastframe = 0;
		}
	}

	MSG_WriteByte( msg, svc_snapshot );

	MSG_WriteLong( msg, svs.gameTime );

	MSG_WriteByte( msg, lastframe );

	snapFlags = svs.snapFlagServerBit;
	if ( client->rateDelayed ) {
		snapFlags |= SNAPFLAG_RATE_DELAYED;
	}
	if ( client->state == CS_ACTIVE ) {
		client->sendAsActive = qtrue;
	} else if ( client->state != CS_ZOMBIE ) {
		client->sendAsActive = qfalse;
	}
	if ( !client->sendAsActive ) {
		snapFlags |= SNAPFLAG_NOT_ACTIVE;
	}
	MSG_WriteByte( msg, snapFlags );

	if ( oldframe ) {
		MSG_WriteDeltaPlayerstate( msg, &oldframe->ps, &frame->ps );
		from_num_entities = oldframe->num_entities;
		from_first_entity = oldframe->first_entity;
		from_num_clients = oldframe->num_clients;
		from_first_client = oldframe->first_client;
	} else {
		MSG_WriteDeltaPlayerstate( msg, NULL, &frame->ps );
		from_num_entities = 0;
		from_first_entity = 0;
		from_num_clients = 0;
		from_first_client = 0;
	}

	SV_EmitPacketEntities( from_num_entities, from_first_entity,
						   frame->num_entities, frame->first_entity, msg );
	SV_EmitPacketClients( from_num_clients, from_first_client,
						  frame->num_clients, frame->first_client, msg );

	if ( sv_padPackets->integer ) {
		for ( i = 0 ; i < sv_padPackets->integer ; i++ ) {
			MSG_WriteByte( msg, svc_nop );
		}
	}
}

void SV_UpdateServerCommandsToClient( client_t *client, msg_t *msg ) {
	int i;

	for ( i = client->reliableAcknowledge + 1 ; i <= client->reliableSequence ; i++ ) {
		MSG_WriteByte( msg, svc_serverCommand );
		MSG_WriteLong( msg, i );
		MSG_WriteString( msg, client->reliableCommands[i & ( MAX_RELIABLE_COMMANDS - 1 )].command );
	}
	client->reliableSent = client->reliableSequence;
}

void SV_UpdateServerCommandsToClient_PreventOverflow( msg_t *msg, client_t *client,
													  int maxSize ) {
	int i;
	const char  *cmd;

	for ( i = client->reliableAcknowledge + 1 ; i <= client->reliableSequence ; i++ ) {
		cmd = client->reliableCommands[i & ( MAX_RELIABLE_COMMANDS - 1 )].command;

		if ( msg->cursize + (int)strlen( cmd ) + 6 >= maxSize ) {
			break;
		}

		MSG_WriteByte( msg, svc_serverCommand );
		MSG_WriteLong( msg, i );
		MSG_WriteString( msg, cmd );
	}

	i--;
	if ( i > client->reliableSent ) {
		client->reliableSent = i;
	}
}

void SV_PrintServerCommandsForClient( client_t *client ) {
	int i;

	Com_Printf( "-- Unacknowledged Server Commands for client %i:%s --\n",
				(int)( client - svs.clients ), client->name );

	for ( i = client->reliableAcknowledge + 1 ; i <= client->reliableSequence ; i++ ) {
		Com_Printf( "cmd %5d: %8d: %s\n", i,
					client->reliableCommands[i & ( MAX_RELIABLE_COMMANDS - 1 )].cmdTime,
					client->reliableCommands[i & ( MAX_RELIABLE_COMMANDS - 1 )].command );
	}

	Com_Printf( "----------" );
}

void SV_AddEntToSnapshot( int *eNums, int gEntNum ) {
	if ( eNums[0] == MAX_SNAPSHOT_ENTITIES ) {
		return;
	}
	eNums[eNums[0] + 1] = gEntNum;
	eNums[0]++;
}

void SV_AddArchivedEntToSnapshot( int *eNums, int gEntNum ) {
	if ( eNums[0] == MAX_SNAPSHOT_ENTITIES ) {
		return;
	}
	eNums[eNums[0] + 1] = gEntNum;
	eNums[0]++;
}

void SV_AddEntitiesVisibleFromPoint( const vec3_t origin, int clientNum, int *eNums ) {
	int e, i;
	sharedEntity_t   *ent;
	svEntity_t     *svEnt;
	int svFlags;
	int leafnum;
	int area;
	int cluster;
	const byte  *bitvector;
	int l;
	float fogOpaqueDistSqrd;

	leafnum = CM_PointLeafnum( origin );
	area = CM_LeafArea( leafnum );
	if ( area < 0 ) {
		return;
	}
	cluster = CM_LeafCluster( leafnum );
	bitvector = CM_ClusterPVS( cluster );

	/* nothing beyond the fog's opaque distance is sent */
	*(int *)&fogOpaqueDistSqrd = VM_Call( vm, GAME_GET_FOG_OPAQUE_DISTSQRD );
	if ( fogOpaqueDistSqrd == FLT_MAX ) {
		fogOpaqueDistSqrd = 0;
	}

	svEnt = NULL;
	for ( e = 0 ; e < sv.num_entities ; e++ ) {
		ent = SV_GentityNum( e );

		if ( !ent->r.linked ) {
			continue;
		}

		svFlags = ent->r.svFlags;

		if ( svFlags & SVF_NOCLIENT ) {
			continue;
		}
		if ( ( svFlags & SVF_SINGLECLIENT ) && ent->r.singleClient != clientNum ) {
			continue;
		}
		if ( ( svFlags & SVF_NOTSINGLECLIENT ) && ent->r.singleClient == clientNum ) {
			continue;
		}

		if ( e == clientNum ) {
			continue;
		}

		if ( svFlags & ( SVF_BROADCAST | SVF_PORTAL ) ) {
			SV_AddEntToSnapshot( eNums, e );
			continue;
		}

		/* a sound is sent to everyone until its broadcast time runs out */
		if ( ent->r.broadcastTime ) {
			if ( ent->r.broadcastTime < 0 || ent->r.broadcastTime - svs.gameTime >= 0 ) {
				SV_AddEntToSnapshot( eNums, e );
				continue;
			}
			ent->r.broadcastTime = 0;
		}

		svEnt = SV_SvEntityForGentity( ent );

		if ( !CM_AreasConnected( area, svEnt->areanum ) ) {
			if ( !CM_AreasConnected( area, svEnt->areanum2 ) ) {
				continue;
			}
		}

		if ( !svEnt->numClusters ) {
			continue;
		}

		l = 0;
		for ( i = 0 ; i < svEnt->numClusters ; i++ ) {
			l = svEnt->clusternums[i];
			if ( bitvector[l >> 3] & ( 1 << ( l & 7 ) ) ) {
				break;
			}
		}

		if ( i == svEnt->numClusters ) {
			if ( !svEnt->lastCluster ) {
				continue;
			}
			for ( ; l <= svEnt->lastCluster ; l++ ) {
				if ( bitvector[l >> 3] & ( 1 << ( l & 7 ) ) ) {
					break;
				}
			}
			if ( l == svEnt->lastCluster ) {
				continue;
			}
		}

		if ( fogOpaqueDistSqrd != 0 && BoxDistSqrdExceeds( ent->r.absmin, ent->r.absmax, origin, fogOpaqueDistSqrd ) ) {
			continue;
		}

		SV_AddEntToSnapshot( eNums, e );
	}
}

int SV_GetClientArchiveTime( int clientNum ) {
	return VM_Call( vm, GAME_GET_ARCHIVE_TIME, clientNum );
}

void SV_AddCachedEntitiesVisibleFromPoint( int count, int firstEnt, const vec3_t origin,
										   int clientNum, int *eNums,
										   const playerState_t *ps ) {
	const archivedEntity_t  *ae;
	const byte  *bitvector;
	int leafs[MAX_TOTAL_ENT_LEAFS];
	int lastLeaf;
	int leafnum;
	int area;
	int i, j, num;
	int svFlags;
	int leafCluster;
	float fogOpaqueDistSqrd;

	leafnum = CM_PointLeafnum( origin );
	area = CM_LeafArea( leafnum );
	if ( area < 0 ) {
		return;
	}
	bitvector = CM_ClusterPVS( CM_LeafCluster( leafnum ) );

	*(int *)&fogOpaqueDistSqrd = VM_Call( vm, GAME_GET_FOG_OPAQUE_DISTSQRD );
	if ( fogOpaqueDistSqrd == FLT_MAX ) {
		fogOpaqueDistSqrd = 0;
	}

	for ( i = 0 ; i < count ; i++ ) {
		ae = &svs.cachedSnapshotEntities[ ( firstEnt + i )
								   % SV_NUM_CACHED_SNAPSHOT_ENTITIES ];
		svFlags = ae->svFlags;

		if ( ( svFlags & SVF_SINGLECLIENT ) && ae->singleClient != clientNum ) {
			continue;
		}
		if ( ( svFlags & SVF_NOTSINGLECLIENT ) && ae->singleClient == clientNum ) {
			continue;
		}

		if ( ae->s.number == clientNum
			 && ( ps->pm_flags & PMF_ARCHIVE_HIDE_VIEWENTITY ) ) {
			continue;
		}

		if ( svFlags & ( SVF_BROADCAST | SVF_PORTAL ) ) {
			SV_AddArchivedEntToSnapshot( eNums, i );
			continue;
		}

		num = CM_BoxLeafnums( ae->absmin, ae->absmax, leafs,
							  MAX_TOTAL_ENT_LEAFS, &lastLeaf );
		if ( !num ) {
			continue;
		}

		for ( j = 0 ; j < num ; j++ ) {
			if ( CM_AreasConnected( area, CM_LeafArea( leafs[j] ) ) ) {
				break;
			}
		}
		if ( j == num ) {
			continue;
		}

		for ( j = 0 ; j < num ; j++ ) {
			leafCluster = CM_LeafCluster( leafs[j] );
			if ( leafCluster == -1 ) {
				continue;
			}
			if ( bitvector[leafCluster >> 3] & ( 1 << ( leafCluster & 7 ) ) ) {
				break;
			}
		}
		if ( j == num ) {
			continue;
		}

		if ( fogOpaqueDistSqrd != 0 && BoxDistSqrdExceeds( ae->absmin, ae->absmax, origin, fogOpaqueDistSqrd ) ) {
			continue;
		}

		SV_AddArchivedEntToSnapshot( eNums, i );
	}
}

clientState_t *SV_GetClientState( int clientNum ) {
	return (clientState_t *)VM_Call( vm, GAME_GET_CLIENT_STATE, clientNum );
}

void SV_SetClientArchiveTime( int clientNum, int time ) {
	VM_Call( vm, GAME_SET_ARCHIVE_TIME, clientNum, time );
}

cachedSnapshot_t *SV_GetCachedSnapshotInternal( int frameNum ) {
	msg_t msg;
	const archivedSnapshot_t    *archived;
	cachedSnapshot_t    *cache;
	cachedSnapshot_t    *base;
	const cachedClient_t    *oldcc;
	cachedClient_t      *cc;
	int oldestFrame, frameIndex;
	int baseFrame;
	int number, cachedNum, cachedIndex;
	int offset, room;
	byte buf[SV_ARCHIVE_MSG_BYTES];

	archived = &svs.archivedSnapshotFrames[ frameNum
											% SV_NUM_ARCHIVED_SNAPSHOT_FRAMES ];
	if ( archived->start
		 < svs.nextArchivedSnapshotBuffer - SV_ARCHIVED_SNAPSHOT_BUFFER_BYTES ) {
		return NULL;
	}

	oldestFrame = svs.nextCachedSnapshotFrames - SV_NUM_CACHED_SNAPSHOT_FRAMES;
	if ( oldestFrame < 0 ) {
		oldestFrame = 0;
	}
	for ( frameIndex = svs.nextCachedSnapshotFrames - 1
		; frameIndex >= oldestFrame
		; frameIndex-- ) {
		cache = &svs.cachedSnapshotFrames[ frameIndex % SV_NUM_CACHED_SNAPSHOT_FRAMES ];
		if ( cache->archivedFrame != frameNum ) {
			continue;
		}
		if ( cache->first_entity
			 >= svs.nextCachedSnapshotEntities - SV_NUM_CACHED_SNAPSHOT_ENTITIES
			 && cache->first_client
				>= svs.nextCachedSnapshotClients - SV_NUM_CACHED_SNAPSHOT_CLIENTS ) {
			return cache;
		}
		break;
	}

	MSG_Init( &msg, buf, SV_ARCHIVE_MSG_BYTES );
	msg.cursize = archived->len;

	offset = archived->start % SV_ARCHIVED_SNAPSHOT_BUFFER_BYTES;
	room = SV_ARCHIVED_SNAPSHOT_BUFFER_BYTES - offset;
	if ( msg.cursize <= room ) {
		memcpy( msg.data, svs.archivedSnapshotBuffer + offset, (size_t)msg.cursize );
	} else {
		memcpy( msg.data, svs.archivedSnapshotBuffer + offset, (size_t)room );
		memcpy( msg.data + room, svs.archivedSnapshotBuffer,
				(size_t)( msg.cursize - room ) );
	}

	if ( !MSG_ReadBit( &msg ) ) {
		baseFrame = MSG_ReadLong( &msg );
		if ( baseFrame < svs.nextArchivedSnapshotFrames
						 - SV_NUM_ARCHIVED_SNAPSHOT_FRAMES ) {
			return NULL;
		}
		if ( svs.archivedSnapshotFrames[ baseFrame % SV_NUM_ARCHIVED_SNAPSHOT_FRAMES ].start
			 < svs.nextArchivedSnapshotBuffer - SV_ARCHIVED_SNAPSHOT_BUFFER_BYTES ) {
			return NULL;
		}
		base = SV_GetCachedSnapshotInternal( baseFrame );
		if ( !base ) {
			return NULL;
		}

		cache = &svs.cachedSnapshotFrames[ svs.nextCachedSnapshotFrames
									% SV_NUM_CACHED_SNAPSHOT_FRAMES ];
		cache->archivedFrame = frameNum;
		cache->num_entities  = 0;
		cache->first_entity  = svs.nextCachedSnapshotEntities;
		cache->num_clients   = 0;
		cache->first_client  = svs.nextCachedSnapshotClients;
		cache->usesDelta     = 1;
		cache->time          = MSG_ReadLong( &msg );

		cachedIndex = 0;
		oldcc = NULL;
		if ( cachedIndex >= base->num_clients ) {
			cachedNum = SV_NO_MORE_CLIENTS;
		} else {
			oldcc = &svs.cachedSnapshotClients[ ( base->first_client + cachedIndex )
										 % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
			cachedNum = oldcc->cs.clientNum;
		}

		while ( MSG_ReadBit( &msg ) ) {
			number = MSG_ReadBits( &msg, MSG_CLIENT_NUM_BITS );
			if ( msg.readcount > msg.cursize ) {
				Com_Error( ERR_DROP, "\x15SV_GetCachedSnapshot: end of message" );
			}

			while ( cachedNum < number ) {
				cachedIndex++;
				if ( cachedIndex >= base->num_clients ) {
					cachedNum = SV_NO_MORE_CLIENTS;
				} else {
					oldcc = &svs.cachedSnapshotClients[ ( base->first_client + cachedIndex )
												 % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
					cachedNum = oldcc->cs.clientNum;
				}
			}

			if ( cachedNum == number ) {
				cc = &svs.cachedSnapshotClients[ svs.nextCachedSnapshotClients
										  % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
				MSG_ReadDeltaClient( &msg, &oldcc->cs, &cc->cs, number );
				cc->havePlayerState = MSG_ReadBit( &msg );
				if ( cc->havePlayerState ) {
					MSG_ReadDeltaPlayerstate( &msg, &oldcc->ps, &cc->ps );
				}

				svs.nextCachedSnapshotClients++;
				if ( svs.nextCachedSnapshotClients >= SV_SNAPSHOT_COUNTER_LIMIT ) {
					Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotClients wrapped" );
				}
				cache->num_clients++;

				cachedIndex++;
				if ( cachedIndex >= base->num_clients ) {
					cachedNum = SV_NO_MORE_CLIENTS;
				} else {
					oldcc = &svs.cachedSnapshotClients[ ( base->first_client + cachedIndex )
												 % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
					cachedNum = oldcc->cs.clientNum;
				}
			} else {
				cc = &svs.cachedSnapshotClients[ svs.nextCachedSnapshotClients
										  % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
				MSG_ReadDeltaClient( &msg, NULL, &cc->cs, number );
				cc->havePlayerState = MSG_ReadBit( &msg );
				if ( cc->havePlayerState ) {
					MSG_ReadDeltaPlayerstate( &msg, NULL, &cc->ps );
				}

				svs.nextCachedSnapshotClients++;
				if ( svs.nextCachedSnapshotClients >= SV_SNAPSHOT_COUNTER_LIMIT ) {
					Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotClients wrapped" );
				}
				cache->num_clients++;
			}
		}

		while ( ( number = MSG_ReadBits( &msg, 10 ) ) != ENTITYNUM_NONE ) {
			if ( msg.readcount > msg.cursize ) {
				Com_Error( ERR_DROP, "\x15SV_GetCachedSnapshot: end of message" );
			}

			MSG_ReadDeltaArchivedEntity( &msg,
				(const byte *)&SV_SvEntityNum( number )->baseline,
				(byte *)&svs.cachedSnapshotEntities[ svs.nextCachedSnapshotEntities
											  % SV_NUM_CACHED_SNAPSHOT_ENTITIES ],
				number );

			svs.nextCachedSnapshotEntities++;
			if ( svs.nextCachedSnapshotEntities >= SV_SNAPSHOT_COUNTER_LIMIT ) {
				Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotEntities wrapped" );
			}
			cache->num_entities++;
		}
	} else {
		cache = &svs.cachedSnapshotFrames[ svs.nextCachedSnapshotFrames
									% SV_NUM_CACHED_SNAPSHOT_FRAMES ];
		cache->archivedFrame = frameNum;
		cache->num_entities  = 0;
		cache->first_entity  = svs.nextCachedSnapshotEntities;
		cache->num_clients   = 0;
		cache->first_client  = svs.nextCachedSnapshotClients;
		cache->usesDelta     = 0;
		cache->time          = MSG_ReadLong( &msg );

		while ( MSG_ReadBit( &msg ) ) {
			number = MSG_ReadBits( &msg, MSG_CLIENT_NUM_BITS );
			if ( msg.readcount > msg.cursize ) {
				Com_Error( ERR_DROP, "\x15SV_GetCachedSnapshot: end of message" );
			}

			cc = &svs.cachedSnapshotClients[ svs.nextCachedSnapshotClients
									  % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
			MSG_ReadDeltaClient( &msg, NULL, &cc->cs, number );
			cc->havePlayerState = MSG_ReadBit( &msg );
			if ( cc->havePlayerState ) {
				MSG_ReadDeltaPlayerstate( &msg, NULL, &cc->ps );
			}

			svs.nextCachedSnapshotClients++;
			if ( svs.nextCachedSnapshotClients >= SV_SNAPSHOT_COUNTER_LIMIT ) {
				Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotClients wrapped" );
			}
			cache->num_clients++;
		}

		while ( ( number = MSG_ReadBits( &msg, 10 ) ) != ENTITYNUM_NONE ) {
			if ( msg.readcount > msg.cursize ) {
				Com_Error( ERR_DROP, "\x15SV_GetCachedSnapshot: end of message" );
			}

			MSG_ReadDeltaArchivedEntity( &msg,
				(const byte *)&SV_SvEntityNum( number )->baseline,
				(byte *)&svs.cachedSnapshotEntities[ svs.nextCachedSnapshotEntities
											  % SV_NUM_CACHED_SNAPSHOT_ENTITIES ],
				number );

			svs.nextCachedSnapshotEntities++;
			if ( svs.nextCachedSnapshotEntities >= SV_SNAPSHOT_COUNTER_LIMIT ) {
				Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotEntities wrapped" );
			}
			cache->num_entities++;
		}
	}

	svs.nextCachedSnapshotFrames++;
	if ( svs.nextCachedSnapshotFrames >= SV_SNAPSHOT_COUNTER_LIMIT ) {
		Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotFrames wrapped" );
	}

	return cache;
}

cachedSnapshot_t *SV_GetCachedSnapshot( int *frameTime ) {
	cachedSnapshot_t    *cache;
	int frameNum;

	if ( !svs.archiveEnabled ) {
		return NULL;
	}
	if ( *frameTime <= 0 ) {
		return NULL;
	}

	frameNum = svs.nextArchivedSnapshotFrames - ( *frameTime * sv_fps->integer ) / 1000;

	if ( frameNum < svs.nextArchivedSnapshotFrames - SV_NUM_ARCHIVED_SNAPSHOT_FRAMES ) {
		frameNum = svs.nextArchivedSnapshotFrames - SV_NUM_ARCHIVED_SNAPSHOT_FRAMES;
		*frameTime = ( svs.nextArchivedSnapshotFrames - frameNum ) * 1000 / sv_fps->integer;
	}
	if ( frameNum < 0 ) {
		frameNum = 0;
		*frameTime = ( svs.nextArchivedSnapshotFrames - frameNum ) * 1000 / sv_fps->integer;
	}

	for ( ; frameNum < svs.nextArchivedSnapshotFrames ; frameNum++ ) {
		cache = SV_GetCachedSnapshotInternal( frameNum );
		if ( cache ) {
			return cache;
		}
	}

	*frameTime = 0;
	return NULL;
}

void *SV_GetFollowPlayerState( int clientNum, void *playerState ) {
	return (void *)VM_Call( vm, GAME_GET_CLIENT_INFO, clientNum, playerState );
}

qboolean SV_GetCurrentClientInfo( int clientNum, playerState_t *ps, clientState_t *cs ) {
	if ( svs.clients[clientNum].state != CS_ACTIVE ) {
		return qfalse;
	}
	if ( !VM_Call( vm, GAME_GET_CLIENT_INFO, clientNum, ps ) ) {
		return qfalse;
	}
	*cs = *SV_GetClientState( clientNum );
	return qtrue;
}

#define SV_PS_HUD_ELEMS             31

/*
=================
SV_RebaseTime

Moves a time by timeDelta, if it is set
=================
*/
#define SV_RebaseTime( t, timeDelta ) \
	do { \
		if ( *( t ) ) { \
			*( t ) += ( timeDelta ); \
		} \
	} while ( 0 )

qboolean SV_GetArchivedClientInfo( int clientNum, int *pArchiveTime, playerState_t *ps, clientState_t *cs ) {
	const cachedSnapshot_t  *cache;
	const cachedClient_t    *cc;
	hudelem_t       *he;
	int timeDelta;
	int i;

	cache = SV_GetCachedSnapshot( pArchiveTime );
	if ( !cache ) {
		if ( *pArchiveTime <= 0 ) {
			return SV_GetCurrentClientInfo( clientNum, ps, cs );
		}
		return qfalse;
	}

	timeDelta = svs.gameTime - cache->time;

	for ( i = 0 ; i < cache->num_clients ; i++ ) {
		cc = &svs.cachedSnapshotClients[ ( cache->first_client + i )
								  % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
		if ( cc->cs.clientNum != clientNum ) {
			continue;
		}
		if ( !cc->havePlayerState ) {
			return qfalse;
		}
		*ps = cc->ps;
		*cs = cc->cs;

		if ( ps->commandTime ) {
			ps->commandTime += timeDelta;
		}
		if ( ps->pm_time ) {
			ps->pm_time += timeDelta;
		}
		if ( ps->iFoliageSoundTime ) {
			ps->iFoliageSoundTime += timeDelta;
		}
		if ( ps->jumpTime ) {
			ps->jumpTime += timeDelta;
		}
		if ( ps->viewHeightLerpTime ) {
			ps->viewHeightLerpTime += timeDelta;
		}
		if ( ps->shellshockTime ) {
			ps->shellshockTime += timeDelta;
		}

		for ( i = 0 ; i < SV_PS_HUD_ELEMS ; i++ ) {
			he = &ps->hud.archival[i];
			if ( he->time ) {
				he->time += timeDelta;
			}
			if ( he->fadeStartTime ) {
				he->fadeStartTime += timeDelta;
			}
			if ( he->scaleStartTime ) {
				he->scaleStartTime += timeDelta;
			}
			if ( he->moveStartTime ) {
				he->moveStartTime += timeDelta;
			}
		}

		ps->deltaTime += timeDelta;
		return qtrue;
	}
	return qfalse;
}

void SV_BuildClientSnapshot( client_t *cl ) {
	clientSnapshot_t    *frame;
	const cachedSnapshot_t  *cache;
	const cachedClient_t    *cc;
	const archivedEntity_t  *ae;
	entityState_t       *es;
	playerState_t       *ps;
	clientState_t       *snapClient;
	int clientNum;
	int viewEnt;
	int frameTime;
	int timeDelta;
	int i;
	vec3_t org;
	int eNums[MAX_SNAPSHOT_ENTITIES + 1];

	frame = &cl->frames[cl->netchan.outgoingSequence & PACKET_MASK];
	frame->num_entities = 0;
	frame->num_clients = 0;

	if ( !cl->gentity ) {
		return;
	}
	if ( cl->state == CS_ZOMBIE ) {
		return;
	}

	frame->first_entity = svs.nextSnapshotEntities;
	frame->first_client = svs.nextSnapshotClients;

	if ( sv.state != SS_GAME ) {
		return;
	}

	clientNum = (int)( cl - svs.clients );
	eNums[0] = 0;

	frameTime = SV_GetClientArchiveTime( clientNum );
	cache = SV_GetCachedSnapshot( &frameTime );
	SV_SetClientArchiveTime( clientNum, frameTime );

	if ( cache ) {
		timeDelta = svs.gameTime - cache->time;
	} else {
		timeDelta = 0;
	}

	ps = SV_GameClientNum( clientNum );
	frame->ps = *ps;

	viewEnt = frame->ps.clientNum;
	if ( viewEnt < 0 || viewEnt >= MAX_GENTITIES ) {
		Com_Error( ERR_DROP, "\x15SV_BuildClientSnapshot: bad gEnt" );
	}

	VectorCopy( frame->ps.origin, org );
	org[2] += frame->ps.viewHeightCurrent;
	AddLeanToPosition( org, frame->ps.viewangles[1], frame->ps.leanf,
					   16.0f, 20.0f );

	if ( !cache ) {
		SV_AddEntitiesVisibleFromPoint( org, viewEnt, eNums );

		for ( i = 0 ; i < eNums[0] ; i++ ) {
			svs.snapshotEntities[svs.nextSnapshotEntities % svs.numSnapshotEntities] =
				*(const entityState_t *)SV_GentityNum( eNums[i + 1] );

			svs.nextSnapshotEntities++;
			if ( svs.nextSnapshotEntities >= SV_SNAPSHOT_COUNTER_LIMIT ) {
				Com_Error( ERR_FATAL, "\x15svs.nextSnapshotEntities wrapped" );
			}
			frame->num_entities++;
		}

		for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
			if ( cl->state < CS_CONNECTED ) {
				continue;
			}
			snapClient = &svs.snapshotClients[svs.nextSnapshotClients % svs.numSnapshotClients];
			*snapClient = *SV_GetClientState( i );

			svs.nextSnapshotClients++;
			if ( svs.nextSnapshotClients >= SV_SNAPSHOT_COUNTER_LIMIT ) {
				Com_Error( ERR_FATAL, "\x15svs.nextSnapshotClients wrapped" );
			}
			frame->num_clients++;
		}
		return;
	}

	SV_AddCachedEntitiesVisibleFromPoint( cache->num_entities, cache->first_entity,
										  org, viewEnt, eNums, &frame->ps );

	for ( i = 0 ; i < eNums[0] ; i++ ) {
		ae = &svs.cachedSnapshotEntities[ ( eNums[i + 1] + cache->first_entity )
								   % SV_NUM_CACHED_SNAPSHOT_ENTITIES ];

		es = &svs.snapshotEntities[ svs.nextSnapshotEntities
									% svs.numSnapshotEntities ];
		*es = ae->s;

		SV_RebaseTime( &es->pos.trTime, timeDelta );
		SV_RebaseTime( &es->apos.trTime, timeDelta );
		SV_RebaseTime( &es->time, timeDelta );
		SV_RebaseTime( &es->time2, timeDelta );

		svs.nextSnapshotEntities++;
		if ( svs.nextSnapshotEntities >= SV_SNAPSHOT_COUNTER_LIMIT ) {
			Com_Error( ERR_FATAL, "\x15svs.nextSnapshotEntities wrapped" );
		}
		frame->num_entities++;
	}

	for ( i = 0 ; i < cache->num_clients ; i++ ) {
		cc = &svs.cachedSnapshotClients[ ( cache->first_client + i )
								  % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
		memcpy( &svs.snapshotClients[svs.nextSnapshotClients % svs.numSnapshotClients],
				&cc->cs, sizeof( clientState_t ) );

		svs.nextSnapshotClients++;
		if ( svs.nextSnapshotClients >= SV_SNAPSHOT_COUNTER_LIMIT ) {
			Com_Error( ERR_FATAL, "\x15svs.nextSnapshotClients wrapped" );
		}
		frame->num_clients++;
	}
}

int SV_RateMsec( client_t *client, int messageSize ) {
	int rate;

	if ( messageSize > 1500 ) {
		messageSize = 1500;
	}

	rate = client->rate;
	if ( sv_maxRate->integer ) {
		if ( sv_maxRate->integer < 1000 ) {
			Cvar_Set( "sv_MaxRate", "1000" );
		}
		if ( sv_maxRate->integer < rate ) {
			rate = sv_maxRate->integer;
		}
	}

	return ( messageSize + 48 ) * 1000 / rate;
}

void SV_SendMessageToClient( msg_t *msg, client_t *client ) {
	int rateMsec;
	int len;
	byte outBuf[MAX_MSGLEN];

	*(int *)outBuf = *(const int *)msg->data;
	len = 4 + MSG_WriteBitsCompress( msg->data + 4, msg->cursize - 4, outBuf + 4 );

	if ( client->dropReason ) {
		SV_DropClient( client, client->dropReason );
	}

	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSize = len;
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSent = svs.time;
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageAcked = -1;

	SV_Netchan_Transmit( client, outBuf, len );

	if ( client->netchan.remoteAddress.type == NA_LOOPBACK
		 || Sys_IsLANAddress( client->netchan.remoteAddress ) ) {
		client->nextSnapshotTime = svs.time - 1;
		return;
	}

	rateMsec = SV_RateMsec( client, len );
	if ( rateMsec < client->snapshotMsec ) {
		rateMsec = client->snapshotMsec;
		client->rateDelayed = qfalse;
	} else {
		client->rateDelayed = qtrue;
	}

	client->nextSnapshotTime = svs.time + rateMsec;

	if ( client->state != CS_ACTIVE && !client->downloadName[0]
		 && client->nextSnapshotTime < svs.time + 1000 ) {
		client->nextSnapshotTime = svs.time + 1000;
	}

	sv.bpsTotalBytes += len;
}

void SV_SendClientSnapshot( client_t *cl ) {
	msg_t msg;
	byte msgBuffer[MAX_MSGLEN];

	if ( cl->state == CS_ACTIVE || cl->state == CS_ZOMBIE ) {
		SV_BuildClientSnapshot( cl );
	}

	MSG_Init( &msg, msgBuffer, sizeof( msgBuffer ) );

	MSG_WriteLong( &msg, cl->lastClientCommand );

	if ( cl->state == CS_ACTIVE || cl->state == CS_ZOMBIE ) {
		SV_UpdateServerCommandsToClient( cl, &msg );
		SV_WriteSnapshotToClient( cl, &msg );
	}
	if ( cl->state != CS_ZOMBIE ) {
		SV_WriteDownloadToClient( cl, &msg );
	}

	MSG_WriteByte( &msg, svc_EOF );

	if ( msg.overflowed ) {
		Com_Printf( "WARNING: msg overflowed for %s, trying to recover\n",
					cl->name );

		if ( cl->state == CS_ACTIVE || cl->state == CS_ZOMBIE ) {
			SV_PrintServerCommandsForClient( cl );

			MSG_Init( &msg, msgBuffer, sizeof( msgBuffer ) );
			MSG_WriteLong( &msg, cl->lastClientCommand );
			SV_UpdateServerCommandsToClient_PreventOverflow( &msg, cl, MAX_MSGLEN );
			MSG_WriteByte( &msg, svc_EOF );
		}

		if ( msg.overflowed ) {
			Com_Printf( "WARNING: client disconnected for msg overflow: %s\n",
						cl->name );
			NET_OutOfBandPrint( NS_SERVER, cl->netchan.remoteAddress,
								"disconnect" );
			SV_DropClient( cl, "EXE_SERVERMESSAGEOVERFLOW" );
		}
	}

	SV_SendMessageToClient( &msg, cl );
}

/* entities that are archived even if they are in no PVS cluster */
#define SVF_ARCHIVE_ALWAYS      ( SVF_BROADCAST | SVF_PORTAL )

void SV_ArchiveSnapshot( void ) {
	msg_t msg;
	cachedSnapshot_t    *cache;
	cachedSnapshot_t    *candidate;
	archivedSnapshot_t  *archived;
	cachedClient_t      *cc;
	archivedEntity_t    *ae;
	archivedEntity_t localEnt;
	sharedEntity_t           *ent;
	svEntity_t          *svEnt;
	client_t            *cl;
	playerState_t ps;
	int clientIndex, cachedIndex, cachedNum;
	int maxclients, numCached;
	int frameIndex, oldestFrame, staleBefore;
	int i, len, offset, room;
	byte buf[SV_ARCHIVE_MSG_BYTES];

	if ( sv.state != SS_GAME ) {
		return;
	}
	if ( !svs.archiveEnabled ) {
		return;
	}

	MSG_Init( &msg, buf, SV_ARCHIVE_MSG_BYTES );

	oldestFrame = svs.nextCachedSnapshotFrames - SV_NUM_CACHED_SNAPSHOT_FRAMES;
	if ( oldestFrame < 0 ) {
		oldestFrame = 0;
	}
	staleBefore = svs.nextArchivedSnapshotFrames - sv_fps->integer;

	cache = NULL;
	for ( frameIndex = svs.nextCachedSnapshotFrames - 1
		; frameIndex >= oldestFrame
		; frameIndex-- ) {
		candidate = &svs.cachedSnapshotFrames[ frameIndex % SV_NUM_CACHED_SNAPSHOT_FRAMES ];
		if ( candidate->archivedFrame >= staleBefore && !candidate->usesDelta ) {
			cache = candidate;
			break;
		}
	}

	if ( cache
		 && cache->first_entity
			>= svs.nextCachedSnapshotEntities - SV_NUM_CACHED_SNAPSHOT_ENTITIES
		 && cache->first_client
			>= svs.nextCachedSnapshotClients - SV_NUM_CACHED_SNAPSHOT_CLIENTS ) {
		/* delta from the cached snapshot */
#pragma inline_depth(0)
		MSG_WriteBit0( &msg );
#pragma inline_depth()
		MSG_WriteLong( &msg, cache->archivedFrame );
		MSG_WriteLong( &msg, svs.gameTime );

		maxclients = sv_maxclients->integer;
		numCached = cache->num_clients;
		cc = NULL;
		clientIndex = 0;
		cachedIndex = 0;

		while ( clientIndex < maxclients || cachedIndex < numCached ) {
			if ( clientIndex < maxclients
				 && svs.clients[clientIndex].state < CS_CONNECTED ) {
				clientIndex++;
				continue;
			}

			if ( cachedIndex >= numCached ) {
				cachedNum = 9999;
			} else {
				cc = &svs.cachedSnapshotClients[ ( cache->first_client + cachedIndex )
										  % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
				cachedNum = cc->cs.clientNum;
			}

			if ( clientIndex == cachedNum ) {
				MSG_WriteDeltaClient( &msg, &cc->cs, SV_GetClientState( clientIndex ), qtrue );
				if ( VM_Call( vm, GAME_GET_CLIENT_INFO, clientIndex, &ps ) ) {
					MSG_WriteBit1( &msg );
					MSG_WriteDeltaPlayerstate( &msg, &cc->ps, &ps );
				} else {
#pragma inline_depth(0)
					MSG_WriteBit0( &msg );
#pragma inline_depth()
				}
				cachedIndex++;
				clientIndex++;
				continue;
			}

			if ( clientIndex < cachedNum ) {
				MSG_WriteDeltaClient( &msg, NULL, SV_GetClientState( clientIndex ),
									  qtrue );
				if ( VM_Call( vm, GAME_GET_CLIENT_INFO, clientIndex, &ps ) ) {
					MSG_WriteBit1( &msg );
					MSG_WriteDeltaPlayerstate( &msg, NULL, &ps );
				} else {
#pragma inline_depth(0)
					MSG_WriteBit0( &msg );
#pragma inline_depth()
				}
				clientIndex++;
				continue;
			}

			if ( clientIndex > cachedNum ) {
				cachedIndex++;
				continue;
			}
		}

#pragma inline_depth(0)
		MSG_WriteBit0( &msg );
#pragma inline_depth()

		for ( i = 0 ; i < sv.num_entities ; i++ ) {
			ent = SV_GentityNum( i );
			if ( !ent->r.linked ) {
				continue;
			}
			if ( ent->r.svFlags & SVF_NOCLIENT ) {
				continue;
			}
#pragma inline_depth(0)
			svEnt = SV_SvEntityForGentity( ent );
#pragma inline_depth()
			if ( !( ent->r.svFlags & SVF_ARCHIVE_ALWAYS )
				 && !svEnt->numClusters && !ent->r.broadcastTime ) {
				continue;
			}

			localEnt.s = ent->s;
			localEnt.svFlags = ent->r.svFlags;
			if ( ent->r.broadcastTime ) {
				localEnt.svFlags |= SVF_BROADCAST;
			}
			localEnt.singleClient = ent->r.singleClient;
			VectorCopy( ent->r.absmin, localEnt.absmin );
			VectorCopy( ent->r.absmax, localEnt.absmax );
			MSG_WriteDeltaArchivedEntity( &msg,
				(const byte *)&SV_SvEntityNum( ent->s.number )->baseline,
				(const byte *)&localEnt, qtrue );
		}
	} else {
		MSG_WriteBit1( &msg );
		MSG_WriteLong( &msg, svs.gameTime );

		cache = &svs.cachedSnapshotFrames[ svs.nextCachedSnapshotFrames
									% SV_NUM_CACHED_SNAPSHOT_FRAMES ];
		cache->archivedFrame = svs.nextArchivedSnapshotFrames;
		cache->num_entities  = 0;
		cache->first_entity  = svs.nextCachedSnapshotEntities;
		cache->num_clients   = 0;
		cache->first_client  = svs.nextCachedSnapshotClients;
		cache->usesDelta     = 0;
		cache->time          = svs.gameTime;

		for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
			if ( cl->state < CS_CONNECTED ) {
				continue;
			}

			cc = &svs.cachedSnapshotClients[ svs.nextCachedSnapshotClients
									  % SV_NUM_CACHED_SNAPSHOT_CLIENTS ];
			memcpy( &cc->cs, SV_GetClientState( i ), sizeof( cc->cs ) );
			MSG_WriteDeltaClient( &msg, NULL, &cc->cs, qtrue );

			cc->havePlayerState = VM_Call( vm, GAME_GET_CLIENT_INFO, i, &cc->ps );
			if ( cc->havePlayerState ) {
				MSG_WriteBit1( &msg );
				MSG_WriteDeltaPlayerstate( &msg, NULL, &cc->ps );
			} else {
				MSG_WriteBit0( &msg );
			}

			svs.nextCachedSnapshotClients++;
			if ( svs.nextCachedSnapshotClients >= SV_SNAPSHOT_COUNTER_LIMIT ) {
				Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotClients wrapped" );
			}
			cache->num_clients++;
		}

		MSG_WriteBit0( &msg );

		for ( i = 0 ; i < sv.num_entities ; i++ ) {
			ent = SV_GentityNum( i );
			if ( !ent->r.linked ) {
				continue;
			}
			if ( ent->r.svFlags & SVF_NOCLIENT ) {
				continue;
			}
			svEnt = SV_SvEntityForGentity( ent );
			if ( !( ent->r.svFlags & SVF_ARCHIVE_ALWAYS )
				 && !svEnt->numClusters && !ent->r.broadcastTime ) {
				continue;
			}

			ae = &svs.cachedSnapshotEntities[ svs.nextCachedSnapshotEntities
									   % SV_NUM_CACHED_SNAPSHOT_ENTITIES ];
			ae->s = ent->s;
			ae->svFlags = ent->r.svFlags;
			if ( ent->r.broadcastTime ) {
				ae->svFlags |= SVF_BROADCAST;
			}
			ae->singleClient = ent->r.singleClient;
			VectorCopy( ent->r.absmin, ae->absmin );
			VectorCopy( ent->r.absmax, ae->absmax );
			MSG_WriteDeltaArchivedEntity( &msg,
				(const byte *)&SV_SvEntityNum( ent->s.number )->baseline,
				(const byte *)ae, qtrue );

			svs.nextCachedSnapshotEntities++;
			if ( svs.nextCachedSnapshotEntities >= SV_SNAPSHOT_COUNTER_LIMIT ) {
				Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotEntities wrapped" );
			}
			cache->num_entities++;
		}

		svs.nextCachedSnapshotFrames++;
		if ( svs.nextCachedSnapshotFrames >= SV_SNAPSHOT_COUNTER_LIMIT ) {
			Com_Error( ERR_FATAL, "\x15svs.nextCachedSnapshotFrames wrapped" );
		}
	}

	MSG_WriteBits( &msg, ENTITYNUM_NONE, 10 );
	len = msg.cursize;

	archived = &svs.archivedSnapshotFrames[ svs.nextArchivedSnapshotFrames
											% SV_NUM_ARCHIVED_SNAPSHOT_FRAMES ];
	archived->start = svs.nextArchivedSnapshotBuffer;
	archived->len = len;

	offset = svs.nextArchivedSnapshotBuffer % SV_ARCHIVED_SNAPSHOT_BUFFER_BYTES;

	svs.nextArchivedSnapshotBuffer += len;
	if ( svs.nextArchivedSnapshotBuffer >= SV_SNAPSHOT_COUNTER_LIMIT ) {
		Com_Error( ERR_FATAL, "\x15svs.nextArchivedSnapshotBuffer wrapped" );
	}

	room = SV_ARCHIVED_SNAPSHOT_BUFFER_BYTES - offset;
	if ( len <= room ) {
		memcpy( svs.archivedSnapshotBuffer + offset, msg.data, (size_t)len );
	} else {
		memcpy( svs.archivedSnapshotBuffer + offset, msg.data, (size_t)room );
		memcpy( svs.archivedSnapshotBuffer, msg.data + room, (size_t)( len - room ) );
	}

	svs.nextArchivedSnapshotFrames++;
	if ( svs.nextArchivedSnapshotFrames >= SV_SNAPSHOT_COUNTER_LIMIT ) {
		Com_Error( ERR_FATAL, "\x15svs.nextArchivedSnapshotFrames wrapped" );
	}
}

void SV_SendClientMessages( void ) {
	int i;
	client_t    *c;
	int numclients = 0;

	sv.bpsTotalBytes = 0;
	sv.ubpsTotalBytes = 0;

	for ( i = 0, c = svs.clients ; i < sv_maxclients->integer ; i++, c++ ) {
		if ( !c->state ) {
			continue;
		}
		if ( svs.time < c->nextSnapshotTime ) {
			continue;
		}

		numclients++;

		if ( c->netchan.unsentFragments ) {
			c->nextSnapshotTime = svs.time
								  + SV_RateMsec( c,
												 c->netchan.unsentLength
												 - c->netchan.unsentFragmentStart );
			SV_Netchan_TransmitNextFragment( &c->netchan );
			continue;
		}

		SV_SendClientSnapshot( c );
	}

	if ( sv_showAverageBPS->integer && numclients > 0 ) {
		float ave = 0, uave = 0;

		for ( i = 0 ; i < MAX_BPS_WINDOW - 1 ; i++ ) {
			sv.bpsWindow[i] = sv.bpsWindow[i + 1];
			ave += sv.bpsWindow[i];

			sv.ubpsWindow[i] = sv.ubpsWindow[i + 1];
			uave += sv.ubpsWindow[i];
		}

		sv.bpsWindow[MAX_BPS_WINDOW - 1] = sv.bpsTotalBytes;
		ave += sv.bpsTotalBytes;

		sv.ubpsWindow[MAX_BPS_WINDOW - 1] = sv.ubpsTotalBytes;
		uave += sv.ubpsTotalBytes;

		if ( sv.bpsTotalBytes >= sv.bpsMaxBytes ) {
			sv.bpsMaxBytes = sv.bpsTotalBytes;
		}
		if ( sv.ubpsTotalBytes >= sv.ubpsMaxBytes ) {
			sv.ubpsMaxBytes = sv.ubpsTotalBytes;
		}

		sv.bpsWindowSteps++;

		if ( sv.bpsWindowSteps >= MAX_BPS_WINDOW ) {
			float comp_ratio;

			sv.bpsWindowSteps = 0;

			ave = ( ave / (float)MAX_BPS_WINDOW );
			uave = ( uave / (float)MAX_BPS_WINDOW );

			comp_ratio = ( 1 - ave / uave ) * 100.f;
			sv.ucompAve += comp_ratio;
			sv.ucompNum++;

			Com_DPrintf( "bpspc(%2.0f) bps(%2.0f) pk(%i) ubps(%2.0f) upk(%i) cr(%2.2f) acr(%2.2f)\n",
						 ave / (float)numclients, ave, sv.bpsMaxBytes, uave, sv.ubpsMaxBytes,
						 comp_ratio, sv.ucompAve / sv.ucompNum );
		}
	}
}
