#include "server.h"
#include "../xanim/xanim_local.h"

/*
=============================================================================

Delta encode a client frame onto the network channel

A normal server packet will look like:

4	sequence number (high bit set if an oversize fragment)
<optional reliable commands>
1	svc_snapshot
4	last client command
4	serverTime
1	snapFlags
<playerstate>
<entity numbers>

Single player sends only the numbers of the visible entities: the client
reads them from the game directly.

=============================================================================
*/

int sv_lastSnapshotFrame;

/*
==================
SV_WriteSnapshotToClient
==================
*/
static void SV_WriteSnapshotToClient( client_t *client, msg_t *msg ) {
	int i;

	MSG_WriteByte( msg, svc_snapshot );

	// send over the current server time so the client can drift
	// its view of time to try to match
	MSG_WriteLong( msg, VM_Call( vm, GAME_GET_TIME ) );

	MSG_WriteByte( msg, svs.snapFlagServerBit );

	// delta encode the playerstate
	MSG_WriteDeltaPlayerstate( msg, NULL, &client->ps );

	// write the entity numbers
	for ( i = 0 ; i < sv.numSnapshotEntities ; i++ ) {
		MSG_WriteBits( msg, sv.snapshotEntities[i], GENTITYNUM_BITS );
	}
	MSG_WriteBits( msg, ENTITYNUM_NONE, GENTITYNUM_BITS );
}

/*
==================
SV_UpdateServerCommandsToClient

(re)send all server commands the client hasn't acknowledged yet
==================
*/
static void SV_UpdateServerCommandsToClient( client_t *client, msg_t *msg ) {
	int i;

	// write any unacknowledged serverCommands
	for ( i = client->reliableAcknowledge + 1 ; i <= client->reliableSequence ; i++ ) {
		MSG_WriteByte( msg, svc_serverCommand );
		MSG_WriteLong( msg, i );
		MSG_WriteString( msg, SV_GetReliableCommand( client, i & ( MAX_RELIABLE_COMMANDS_SP - 1 ) ) );
	}
	client->reliableSent = client->reliableSequence;
}

/*
=============================================================================

Build a client snapshot structure

=============================================================================
*/

/*
===============
SV_AddEntToSnapshot
===============
*/
static void SV_AddEntToSnapshot( int entityNum ) {
	sv.snapshotEntities[sv.numSnapshotEntities] = entityNum;
	sv.numSnapshotEntities++;
}

/*
===============
SV_AddEntitiesVisibleFromPoint
===============
*/
static void SV_AddEntitiesVisibleFromPoint( int leafnum, int clientNum ) {
	int e, i;
	sharedEntity_t *ent;
	svEntity_t  *svEnt;
	int l;
	int clientarea, clientcluster;
	byte    *clientpvs;
	byte    *bitvector;

	// during an error shutdown message we may need to transmit
	// the shutdown message after the server has shutdown, so
	// specfically check for it
	if ( !sv.state ) {
		return;
	}

	clientarea = CM_LeafArea( leafnum );
	clientcluster = CM_LeafCluster( leafnum );

	clientpvs = CM_ClusterPVS( clientcluster );

	for ( e = 0 ; e < sv.num_entities ; e++ ) {
		ent = SV_GentityNum( e );

		// never send entities that aren't linked in
		if ( !ent->r.linked ) {
			continue;
		}

		// entities can be flagged to explicitly not be sent to the client
		if ( ent->r.svFlags & SVF_NOCLIENT ) {
			continue;
		}

		// entities can be flagged to be sent to only one client
		if ( ent->r.svFlags & SVF_SINGLECLIENT ) {
			if ( ent->r.singleClient != clientNum ) {
				continue;
			}
		}
		// entities can be flagged to be sent to everyone but one client
		if ( ent->r.svFlags & SVF_NOTSINGLECLIENT ) {
			if ( ent->r.singleClient == clientNum ) {
				continue;
			}
		}

		// the client's own entity goes in its playerstate
		if ( e == clientNum ) {
			continue;
		}

		// broadcast entities are always sent
		if ( ent->r.svFlags & SVF_BROADCAST ) {
			SV_AddEntToSnapshot( e );
			continue;
		}

		svEnt = SV_SvEntityForGentity( ent );

		// entities that are in no cluster are always sent
		if ( svEnt->numClusters ) {
			// ignore if not touching a PV leaf
			// check area
			if ( !CM_AreasConnected( clientarea, svEnt->areanum ) ) {
				// doors can legally straddle two areas, so
				// we may need to check another one
				if ( !CM_AreasConnected( clientarea, svEnt->areanum2 ) ) {
					goto notVisible;    // blocked by a door
				}
			}

			bitvector = clientpvs;

			// check individual leafs
			l = 0;
			for ( i = 0 ; i < svEnt->numClusters ; i++ ) {
				l = svEnt->clusternums[i];
				if ( bitvector[l >> 3] & ( 1 << ( l & 7 ) ) ) {
					break;
				}
			}

			// if we haven't found it to be visible,
			// check overflow clusters that coudln't be stored
			if ( i == svEnt->numClusters ) {
				if ( svEnt->lastCluster ) {
					for ( ; l <= svEnt->lastCluster ; l++ ) {
						if ( bitvector[l >> 3] & ( 1 << ( l & 7 ) ) ) {
							break;
						}
					}
					if ( l == svEnt->lastCluster ) {
						goto notVisible;    // not visible
					}
				} else {
					goto notVisible;
				}
			}
		}

		// add it
		SV_AddEntToSnapshot( e );
		continue;

notVisible:
		// the game can have an entity sent anyway, to process its events
		if ( ent->r.eventTime ) {
			ent->s.eFlags |= EF_NODRAW;     // don't draw, just process events
			SV_AddEntToSnapshot( e );
		}
	}
}

/*
=============
SV_BuildClientSnapshot

Decides which entities are going to be visible to the client, and
copies off the playerstate.
=============
*/
static void SV_BuildClientSnapshot( client_t *client ) {
	vec3_t org;
	int clientNum;
	playerState_t   *ps;

	if ( !client->gentity ) {
		return;
	}

	// clear everything in this snapshot
	sv.numSnapshotEntities = 0;

	// grab the current playerState_t
	ps = &client->ps;
	*ps = *SV_GameClientNum( client - svs.clients );

	// never send client's own entity, because it can
	// be regenerated from the playerstate
	clientNum = ps->clientNum;
	if ( clientNum < 0 || clientNum >= MAX_GENTITIES ) {
		Com_Error( ERR_DROP, "\x15SV_BuildClientSnapshot: bad gEnt" );
	}

	// find the client's viewpoint
	VectorCopy( ps->origin, org );
	org[2] += ps->viewHeightCurrent;
	AddLeanToPosition( org, ps->viewangles[1], ps->leanf, 16, 20 );

	// add all the entities directly visible to the eye, which
	// may include portal entities that merge other viewpoints
	SV_AddEntitiesVisibleFromPoint( CM_PointLeafnum( org ), clientNum );
}

/*
=============
SV_DObjTransfer

The client reads the server's DObjs; their trees move on to this frame's times
(the client slots are skipped)
=============
*/
static void SV_DObjTransfer( void ) {
	int i;
	DObj *obj;

	for ( i = MAX_CLIENTS_SP ; i < MAX_GENTITIES ; i++ ) {
		obj = Com_GetServerDObj( i );
		if ( obj ) {
			DObjTransfer( obj );
		}
	}
}

/*
=======================
SV_SendMessageToClient

Called by SV_SendClientSnapshot and SV_SendClientGameState
=======================
*/
void SV_SendMessageToClient( msg_t *msg, client_t *client ) {
	sv_lastSnapshotFrame = com_frameNumber;

	// send the datagram
	SV_Netchan_Transmit( client, msg );
}

/*
=======================
SV_SendClientSnapshot

Also called by SV_FinalMessage
=======================
*/
void SV_SendClientSnapshot( client_t *client ) {
	byte msg_buf[MAX_MSGLEN];
	msg_t msg;

	// build the snapshot
	SV_BuildClientSnapshot( client );

	MSG_Init( &msg, msg_buf, sizeof( msg_buf ) );

	// let the client know which reliable clientCommands we have received
	MSG_WriteLong( &msg, client->lastClientCommand );

	// (re)send any reliable server commands
	SV_UpdateServerCommandsToClient( client, &msg );

	// send over all the relevant entityState_t
	// and the playerState_t
	SV_WriteSnapshotToClient( client, &msg );

	// check for overflow
	if ( msg.overflowed ) {
		Com_Error( ERR_DROP, "\x15msg overflowed" );
	}

	SV_SendMessageToClient( &msg, client );

	SV_DObjTransfer();
}

/*
=======================
SV_SendClientMessages
=======================
*/
void SV_SendClientMessages( void ) {
	VM_Call( vm, GAME_PREPARE_SNAPSHOT );

	SV_SendClientSnapshot( svs.clients );

	sv_frameStarted = qfalse;
}
