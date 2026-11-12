// g_vehicle_path.cpp -- the info_vehicle_node paths script vehicles drive along

#include "g_local.h"

#define VectorCompare( a,b )        ( (a)[0]==(b)[0] && (a)[1]==(b)[1] && (a)[2]==(b)[2] )

#define MAX_VEHICLE_NODES           1500


static short s_numVehicleNodes;
static vehicle_node_t s_vehicleNodes[MAX_VEHICLE_NODES];

static qboolean s_debugLineStart = qtrue;
// angles that were not given: the node takes them from its neighbors
static vec3_t s_unsetAngles = { M_PI, M_PI, M_PI };

static vehicle_node_field_t vehicleNodeFields[] = {
	{"targetname", VNFOFS( name ), F_STRING},
	{"target", VNFOFS( target ), F_STRING},
	{"origin", VNFOFS( origin ), F_VECTOR},
	{"angles", VNFOFS( angles ), F_VECTOR},
	{"speed", VNFOFS( speed ), F_FLOAT},
	{"lookahead", VNFOFS( lookAhead ), F_FLOAT},
	{NULL, 0, F_INT}
};

/*
================
VP_AddDebugLine

Draws the path a segment at a time, merging the segments that run in the same
direction into one line.
================
*/
static vec3_t s_debugLineDir;
static vec3_t s_debugLineEnd;
static vec3_t s_debugLineBegin;

static void VP_AddDebugLine( const float *start, const float *end, int forceDraw ) {
	vec3_t dir;
	vec4_t color;

	VectorSubtract( end, start, dir );
	VectorNormalize( dir );

	if ( s_debugLineStart ) {
		VectorCopy( start, s_debugLineBegin );
		VectorCopy( end, s_debugLineEnd );
		VectorCopy( dir, s_debugLineDir );
		s_debugLineStart = qfalse;
		return;
	}

	if ( DotProduct( s_debugLineDir, dir ) < 0.9999f || forceDraw ) {
		color[0] = 1.0f;
		color[1] = 0;
		color[2] = 0;
		color[3] = 1.0f;
		trap_AddDebugLine( s_debugLineBegin, s_debugLineEnd, color, qtrue, 0 );
		VectorCopy( start, s_debugLineBegin );
		VectorCopy( end, s_debugLineEnd );
		VectorCopy( dir, s_debugLineDir );
		return;
	}

	VectorCopy( end, s_debugLineEnd );
}

/*
================
VP_SetScriptVariable

A spawn key that is not a node field may still be a field a script declared.
================
*/
static void VP_SetScriptVariable( const char *key, const char *value, vehicle_node_t *node ) {
	unsigned short fieldnum;
	int type;
	float f;

	fieldnum = Scr_FindField( key, &type );
	if ( !fieldnum ) {
		return;
	}

	switch ( type ) {
	case VAR_STRING:
		Scr_AddString( value );
		break;
	case VAR_FLOAT:
		f = atof( value );
		Scr_AddFloat( f );
		break;
	case VAR_INTEGER:
		Scr_AddInt( atoi( value ) );
		break;
	default:
		return;
	}

	Scr_SetDynamicEntityField( node->index, SCR_CLASS_VEHICLENODE, fieldnum );
}

static void VP_ParseField( const char *key, const char *value, vehicle_node_t *node ) {
	const vehicle_node_field_t *f;
	byte *b;
	vec3_t v;

	for ( f = vehicleNodeFields ; f->name ; f++ ) {
		if ( !Q_stricmp( f->name, key ) ) {
			b = (byte *)node;

			switch ( f->type ) {
			case F_STRING:
				Scr_SetString( (unsigned short *)( b + f->ofs ), 0 );
				*(unsigned short *)( b + f->ofs ) = G_NewString( value );
				break;
			case F_VECTOR:
				sscanf( value, "%f %f %f", &v[0], &v[1], &v[2] );
				( (float *)( b + f->ofs ) )[0] = v[0];
				( (float *)( b + f->ofs ) )[1] = v[1];
				( (float *)( b + f->ofs ) )[2] = v[2];
				break;
			case F_INT:
				*(int *)( b + f->ofs ) = atoi( value );
				break;
			case F_SHORT:
				*(short *)( b + f->ofs ) = atoi( value );
				break;
			case F_BYTE:
				*(byte *)( b + f->ofs ) = atoi( value );
				break;
			case F_FLOAT:
				*(float *)( b + f->ofs ) = atof( value );
				break;
			case F_VECTORHACK:
				sscanf( value, "%f %f %f", &v[0], &v[1], &v[2] );
				*(float *)( b + f->ofs ) = AngleNormalize360Accurate( v[1] );
				break;
			default:
				break;
			}
			return;
		}
	}

	VP_SetScriptVariable( key, value, node );
}

static void VP_ParseFields( vehicle_node_t *node ) {
	int i;

	for ( i = 0 ; i < level.numSpawnVars ; i++ ) {
		VP_ParseField( level.spawnVars[i][0], level.spawnVars[i][1], node );
	}
}

static void VP_InitNode( vehicle_node_t *node, short index ) {
	Scr_SetString( &node->name, 0 );
	Scr_SetString( &node->target, 0 );
	node->index = index;
	node->rotate = qfalse;
	node->speed = -1;
	node->lookAhead = -1;
	VectorClear( node->origin );
	VectorClear( node->dir );
	VectorCopy( s_unsetAngles, node->angles );
	node->length = 0;
	node->nextIdx = -1;
	node->prevIdx = -1;
}

static void VP_CopyNode( const vehicle_node_t *src, vehicle_node_t *dst ) {
	Scr_SetString( &dst->name, src->name );
	Scr_SetString( &dst->target, src->target );
	dst->index = src->index;
	dst->rotate = src->rotate;
	dst->speed = src->speed;
	dst->lookAhead = src->lookAhead;
	VectorCopy( src->origin, dst->origin );
	VectorCopy( src->dir, dst->dir );
	VectorCopy( src->angles, dst->angles );
	dst->length = src->length;
	dst->nextIdx = src->nextIdx;
	dst->prevIdx = src->prevIdx;
}

/*
================
VP_GetNodeIndex

The node with that name (and origin, if one is given), -1 for none.
================
*/
static short VP_GetNodeIndex( unsigned short name, const float *origin ) {
	short i;
	vehicle_node_t *node;

	if ( !name ) {
		return -1;
	}

	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		node = &s_vehicleNodes[i];
		if ( node->name != name ) {
			continue;
		}
		if ( !origin || VectorCompare( node->origin, origin ) ) {
			return i;
		}
	}

	return -1;
}

/*
================
VP_CalcNodeSpeed

A node without a speed takes it from the nearest nodes that have one, in
proportion to the path length to each.
================
*/
static float VP_CalcNodeSpeed( short nodeIndex ) {
	vehicle_node_t *node;
	vehicle_node_t *n;
	float prevValue, nextValue;
	float dist0, dist1;
	float totalDist;
	short i;

	node = &s_vehicleNodes[nodeIndex];
	if ( node->speed >= 0 ) {
		return node->speed;
	}

	dist1 = 0;
	dist0 = 0;
	nextValue = -1;
	prevValue = -1;

	if ( node->prevIdx >= 0 ) {
		i = 0;
		n = &s_vehicleNodes[node->prevIdx];
		for ( ; i < s_numVehicleNodes ; ) {
			dist0 += n->length;
			i++;
			if ( n->speed >= 0 ) {
				prevValue = n->speed;
				break;
			}
			if ( n->prevIdx < 0 || n->prevIdx == nodeIndex ) {
				break;
			}
			n = &s_vehicleNodes[n->prevIdx];
		}
	}

	n = &s_vehicleNodes[nodeIndex];
	for ( i = 0 ; i < s_numVehicleNodes ; ) {
		i++;
		if ( n->speed >= 0 ) {
			nextValue = n->speed;
			break;
		}
		if ( n->nextIdx < 0 || n->nextIdx == nodeIndex ) {
			break;
		}
		dist1 += n->length;
		n = &s_vehicleNodes[n->nextIdx];
	}

	if ( prevValue < 0 && nextValue < 0 ) {
		return 0;
	}
	if ( prevValue < 0 ) {
		return nextValue;
	}
	if ( nextValue < 0 ) {
		return prevValue;
	}

	totalDist = dist0 + dist1;
	if ( totalDist <= 0 ) {
		return 0;
	}

	return prevValue + ( nextValue - prevValue ) * ( dist0 / totalDist );
}

static float VP_CalcNodeLookAhead( short nodeIndex ) {
	vehicle_node_t *node;
	vehicle_node_t *n;
	float prevValue, nextValue;
	float dist0, dist1;
	float totalDist;
	short i;

	node = &s_vehicleNodes[nodeIndex];
	if ( node->lookAhead >= 0 ) {
		return node->lookAhead;
	}

	dist1 = 0;
	dist0 = 0;
	nextValue = -1;
	prevValue = -1;

	if ( node->prevIdx >= 0 ) {
		i = 0;
		n = &s_vehicleNodes[node->prevIdx];
		for ( ; i < s_numVehicleNodes ; ) {
			dist0 += n->length;
			i++;
			if ( n->lookAhead > 0 ) {
				prevValue = n->lookAhead;
				break;
			}
			if ( n->prevIdx < 0 || n->prevIdx == nodeIndex ) {
				break;
			}
			n = &s_vehicleNodes[n->prevIdx];
		}
	}

	n = &s_vehicleNodes[nodeIndex];
	for ( i = 0 ; i < s_numVehicleNodes ; ) {
		i++;
		if ( n->lookAhead > 0 ) {
			nextValue = n->lookAhead;
			break;
		}
		if ( n->nextIdx < 0 || n->nextIdx == nodeIndex ) {
			break;
		}
		dist1 += n->length;
		n = &s_vehicleNodes[n->nextIdx];
	}

	if ( prevValue < 0 && nextValue < 0 ) {
		return 0;
	}
	if ( prevValue < 0 ) {
		return nextValue;
	}
	if ( nextValue < 0 ) {
		return prevValue;
	}

	totalDist = dist0 + dist1;
	if ( totalDist <= 0 ) {
		return 0;
	}

	return prevValue + ( nextValue - prevValue ) * ( dist0 / totalDist );
}

/*
================
VP_CalcNodeAngles

The angles of a rotate node without "angles": interpolated between the
nearest nodes that have them.
================
*/
static void VP_CalcNodeAngles( short nodeIndex, float *angles ) {
	vehicle_node_t *node;
	vehicle_node_t *n;
	vec3_t prevAngles, nextAngles;
	float prevDist, nextDist;
	float totalDist, frac;
	short i;

	node = &s_vehicleNodes[nodeIndex];
	if ( !VectorCompare( node->angles, s_unsetAngles ) ) {
		VectorCopy( node->angles, angles );
		return;
	}

	prevDist = nextDist = 0;
	VectorCopy( s_unsetAngles, prevAngles );
	VectorCopy( s_unsetAngles, nextAngles );

	if ( node->prevIdx >= 0 ) {
		i = 0;
		n = &s_vehicleNodes[node->prevIdx];
		for ( ; i < s_numVehicleNodes ; n = &s_vehicleNodes[n->prevIdx] ) {
			prevDist += n->length;
			i++;
			if ( !VectorCompare( n->angles, s_unsetAngles ) ) {
				VectorCopy( n->angles, prevAngles );
				break;
			}
			if ( n->prevIdx < 0 || n->prevIdx == nodeIndex ) {
				break;
			}
		}
	}

	i = 0;
	n = &s_vehicleNodes[nodeIndex];
	for ( ; i < s_numVehicleNodes ; n = &s_vehicleNodes[n->nextIdx] ) {
		i++;
		if ( !VectorCompare( n->angles, s_unsetAngles ) ) {
			VectorCopy( n->angles, nextAngles );
			break;
		}
		if ( n->nextIdx < 0 || n->nextIdx == nodeIndex ) {
			break;
		}
		nextDist += n->length;
	}

	if ( VectorCompare( prevAngles, s_unsetAngles ) && VectorCompare( nextAngles, s_unsetAngles ) ) {
		VectorClear( angles );
		return;
	}
	if ( VectorCompare( prevAngles, s_unsetAngles ) ) {
		VectorCopy( nextAngles, angles );
		return;
	}
	if ( VectorCompare( nextAngles, s_unsetAngles ) ) {
		VectorCopy( prevAngles, angles );
		return;
	}

	totalDist = prevDist + nextDist;
	if ( totalDist <= 0 ) {
		VectorClear( angles );
		return;
	}

	frac = prevDist / totalDist;
	angles[0] = LerpAngle( prevAngles[0], nextAngles[0], frac );
	angles[1] = LerpAngle( prevAngles[1], nextAngles[1], frac );
	angles[2] = LerpAngle( prevAngles[2], nextAngles[2], frac );
}

static float VP_GetSpeed( const vehicle_pathpos_t *vpp ) {
	const vehicle_node_t *node;

	node = &s_vehicleNodes[vpp->nodeIdx];
	if ( node->nextIdx < 0 ) {
		return node->speed;
	}

	return ( s_vehicleNodes[node->nextIdx].speed - node->speed ) * vpp->frac + node->speed;
}

static float VP_GetLookAhead( const vehicle_pathpos_t *vpp ) {
	const vehicle_node_t *node;

	node = &s_vehicleNodes[vpp->nodeIdx];
	if ( node->nextIdx < 0 ) {
		return node->lookAhead;
	}

	return ( s_vehicleNodes[node->nextIdx].lookAhead - node->lookAhead ) * vpp->frac + node->lookAhead;
}

/*
================
VP_GetSlide

How far between "follow the path" (0) and "keep the node angles" (1) the
vehicle is: rotate nodes keep their angles.
================
*/
static float VP_GetSlide( const vehicle_pathpos_t *vpp ) {
	const vehicle_node_t *node;
	const vehicle_node_t *next;

	node = &s_vehicleNodes[vpp->nodeIdx];
	if ( node->nextIdx < 0 ) {
		if ( node->rotate ) {
			return 1.0f;
		}
		return 0;
	}

	next = &s_vehicleNodes[node->nextIdx];
	if ( node->rotate && next->rotate ) {
		return 1.0f;
	}
	if ( !node->rotate && next->rotate ) {
		return vpp->frac;
	}
	if ( node->rotate && !next->rotate ) {
		return 1.0f - vpp->frac;
	}

	return 0;
}

static void VP_GetAngles( const vehicle_pathpos_t *vpp, float *angles ) {
	const vehicle_node_t *node;
	const vehicle_node_t *next;
	vec3_t from, to;
	int i;

	node = &s_vehicleNodes[vpp->nodeIdx];
	if ( node->nextIdx < 0 ) {
		if ( node->rotate ) {
			VectorCopy( node->angles, angles );
		}
		return;
	}

	next = &s_vehicleNodes[node->nextIdx];
	if ( !node->rotate && !next->rotate ) {
		return;
	}

	if ( node->rotate && next->rotate ) {
		VectorCopy( node->angles, from );
		VectorCopy( next->angles, to );
	} else if ( !node->rotate && next->rotate ) {
		VectorCopy( angles, from );
		VectorCopy( next->angles, to );
	} else {
		VectorCopy( node->angles, from );
		VectorCopy( angles, to );
	}

	for ( i = 0 ; i < 3 ; i++ ) {
		angles[i] = LerpAngle( from[i], to[i], vpp->frac );
		angles[i] = AngleNormalize180( angles[i] );
	}
}

/*
================
VP_GetLookAheadXYZ

The point lookAhead seconds ahead along the path.
================
*/
static void VP_GetLookAheadXYZ( const vehicle_pathpos_t *vpp, float *lookPos ) {
	const vehicle_node_t *node;
	float dist;
	short i;

	node = &s_vehicleNodes[vpp->nodeIdx];
	dist = node->length * vpp->frac + vpp->lookAhead * vpp->speed;

	for ( i = 0 ; i < s_numVehicleNodes ; ) {
		i++;
		if ( node->nextIdx < 0 || node->length == 0 ) {
			dist = 0;
			break;
		}
		if ( dist < node->length ) {
			break;
		}
		dist -= node->length;
		node = &s_vehicleNodes[node->nextIdx];
	}

	VectorMA( node->origin, dist, node->dir, lookPos );
}

/*
================
VP_UpdatePathPos

Moves the path position on to the node segment the vehicle origin is in.
Returns qtrue when it passed the node it was asked to report.
================
*/
static int VP_UpdatePathPos( vehicle_pathpos_t *vpp, const float *dir, short reportNode ) {
	vehicle_node_t *node;
	vehicle_node_t *next;
	short nodeIdx;
	short nextIdx;
	vec3_t delta;
	float d0, d1;
	float frac;
	int reached;
	short i;

	frac = vpp->frac;
	nodeIdx = vpp->nodeIdx;
	node = &s_vehicleNodes[nodeIdx];
	reached = qfalse;

	for ( i = 0 ; i < s_numVehicleNodes ; ) {
		i++;
		node = &s_vehicleNodes[nodeIdx];
		if ( nodeIdx == reportNode ) {
			reached = qtrue;
		}
		nextIdx = node->nextIdx;
		if ( nextIdx < 0 || node->length == 0 ) {
			frac = 0;
			break;
		}
		next = &s_vehicleNodes[nextIdx];
		VectorSubtract( vpp->origin, node->origin, delta );
		d0 = DotProduct( delta, dir );
		VectorSubtract( next->origin, vpp->origin, delta );
		d1 = DotProduct( delta, dir );
		if ( d0 == 0 && d1 == 0 ) {
			frac = 0;
			break;
		}
		if ( d0 < 0 || d1 < 0 ) {
			nodeIdx = nextIdx;
			continue;
		}
		frac = d0 / ( d0 + d1 );
		break;
	}

	vpp->nodeIdx = nodeIdx;
	vpp->endOfPath = node->nextIdx < 0;
	vpp->frac = frac;
	vpp->speed = VP_GetSpeed( vpp );
	vpp->lookAhead = VP_GetLookAhead( vpp );
	vpp->slide = VP_GetSlide( vpp );

	return reached;
}

// the switch node replaces the path node of its name while the vehicle
// position is worked out
static void VP_BeginSwitchNode( vehicle_pathpos_t *vpp ) {
	short nodeIdx;

	nodeIdx = VP_GetNodeIndex( vpp->switchNode[0].name, NULL );
	if ( nodeIdx < 0 ) {
		return;
	}

	VP_CopyNode( &vpp->switchNode[0], &s_vehicleNodes[nodeIdx] );
}

static void VP_EndSwitchNode( vehicle_pathpos_t *vpp ) {
	short nodeIdx;

	nodeIdx = VP_GetNodeIndex( vpp->switchNode[0].name, NULL );
	if ( nodeIdx < 0 ) {
		return;
	}

	VP_CopyNode( &vpp->switchNode[1], &s_vehicleNodes[nodeIdx] );
}

static void VP_DrawPath( const vehicle_pathpos_t *vpp ) {
	vehicle_pathpos_t pos;
	vehicle_pathpos_t lastPos;
	vehicle_node_t *node;
	vec3_t mins, maxs;
	vec4_t startColor, color;
	short reportNode;
	int forceDraw;
	int reached;
	int i;

	lastPos = *vpp;
	forceDraw = qfalse;
	reportNode = -1;
	pos = *vpp;
	s_debugLineStart = qtrue;

	i = 0;
	while ( !forceDraw ) {
		if ( ++i > 50000 ) {
			Com_Printf( "WARNING: Invalid vehicle path.  Possible infinite loop\n" );
			break;
		}
		if ( lastPos.nodeIdx != vpp->nodeIdx ) {
			reportNode = vpp->nodeIdx;
		}
		lastPos = pos;
		reached = G_VehUpdatePathPos( &pos, reportNode );
		if ( pos.endOfPath || reached ) {
			forceDraw = qtrue;
		}
		VP_AddDebugLine( lastPos.origin, pos.origin, forceDraw );
	}

	startColor[0] = 0;
	startColor[1] = 1.0f;
	startColor[2] = 0;
	startColor[3] = 1.0f;
	color[0] = 0;
	color[1] = 0;
	color[2] = 1.0f;
	color[3] = 1.0f;

	node = &s_vehicleNodes[vpp->nodeIdx];
	for ( i = 0 ; i < s_numVehicleNodes ; ) {
		i++;
		maxs[0] = node->origin[0] + 4.0f;
		maxs[1] = node->origin[1] + 4.0f;
		maxs[2] = node->origin[2] + 4.0f;
		mins[0] = node->origin[0] - 4.0f;
		mins[1] = node->origin[1] - 4.0f;
		mins[2] = node->origin[2] - 4.0f;
		if ( node == &s_vehicleNodes[vpp->nodeIdx] ) {
			G_DebugBox( maxs, mins, startColor, 1, 0 );
		} else {
			G_DebugBox( maxs, mins, color, 1, 0 );
		}
		if ( node->nextIdx < 0 || node->nextIdx == vpp->nodeIdx ) {
			break;
		}
		node = &s_vehicleNodes[node->nextIdx];
	}
}

void G_InitVehiclePaths( void ) {
	s_numVehicleNodes = 0;
}

void G_FreeVehiclePaths( void ) {
	vehicle_node_t *node;
	short i;

	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		node = &s_vehicleNodes[i];
		Scr_FreeEntityNum( node->index, SCR_CLASS_VEHICLENODE );
		Scr_SetString( &node->name, 0 );
		Scr_SetString( &node->target, 0 );
	}

	s_numVehicleNodes = 0;
}

void G_FreeVehiclePathsScriptInfo( void ) {
	short i;

	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		Scr_FreeEntityNum( s_vehicleNodes[i].index, SCR_CLASS_VEHICLENODE );
	}
}

/*
================
G_SetupVehiclePaths

Once every node is spawned: link the nodes by name, then fill in the
directions, lengths, speeds and angles the nodes did not get from the map.
================
*/
void G_SetupVehiclePaths( void ) {
	vehicle_node_t *node;
	short i, j;
	float speed;

	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		node = &s_vehicleNodes[i];
		if ( node->target ) {
			node->nextIdx = VP_GetNodeIndex( node->target, NULL );
		}
		for ( j = 0 ; j < s_numVehicleNodes ; j++ ) {
			if ( i != j && node->name == s_vehicleNodes[j].target ) {
				node->prevIdx = j;
				break;
			}
		}
		if ( node->nextIdx == i ) {
			node->nextIdx = -1;
		}
		if ( node->prevIdx == i ) {
			node->prevIdx = -1;
		}
	}

	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		node = &s_vehicleNodes[i];
		if ( node->nextIdx < 0 ) {
			continue;
		}
		VectorSubtract( s_vehicleNodes[node->nextIdx].origin, node->origin, node->dir );
		node->length = VectorNormalize( node->dir );
		if ( !node->rotate ) {
			vectoangles( node->dir, node->angles );
		}
	}

	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		node = &s_vehicleNodes[i];
		speed = VP_CalcNodeSpeed( i );
		node->speed = speed;
		node->lookAhead = VP_CalcNodeLookAhead( i );
		if ( speed < 0 ) {
			Com_Error( ERR_DROP, "\x15Vehicle path node at( %f, %f, %f ) has negative speed\n",
					   node->origin[0], node->origin[1], node->origin[2] );
		}
		if ( node->rotate ) {
			VP_CalcNodeAngles( i, node->angles );
		}
		node->angles[0] = AngleNormalize180( node->angles[0] );
		node->angles[1] = AngleNormalize180( node->angles[1] );
		node->angles[2] = AngleNormalize180( node->angles[2] );
		if ( node->speed <= 0 || node->lookAhead <= 0 ) {
			node->nextIdx = -1;
		}
		if ( node->nextIdx < 0 ) {
			if ( node->speed <= 0 ) {
				node->speed = 1.0f;
			}
			if ( node->lookAhead <= 0 ) {
				node->lookAhead = 1.0f;
			}
		}
	}
}

void G_DrawVehiclePaths( void ) {
	vehicle_pathpos_t vpp;
	const char *name;
	short i;

	if ( !g_vehicleDrawPath.string[0] || g_vehicleDrawPath.string[0] == '0' ) {
		return;
	}

	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		name = SL_ConvertToString( s_vehicleNodes[i].name );
		if ( !strcmp( name, g_vehicleDrawPath.string ) ) {
			vpp.switchNode[0].name = 0;
			vpp.switchNode[0].target = 0;
			vpp.switchNode[1].name = 0;
			vpp.switchNode[1].target = 0;
			G_VehSetUpPathPos( &vpp, i );
			VP_DrawPath( &vpp );
			return;
		}
	}
}

void G_VehInitPathPos( vehicle_pathpos_t *vpp ) {
	vpp->nodeIdx = -1;
	vpp->endOfPath = 0;
	vpp->frac = 0;
	vpp->speed = 0;
	vpp->lookAhead = 0;
	vpp->slide = 0;
	VectorClear( vpp->origin );
	VectorClear( vpp->angles );
	VectorClear( vpp->lookPos );
	VP_InitNode( &vpp->switchNode[0], -1 );
	VP_InitNode( &vpp->switchNode[1], -1 );
}

void G_VehFreePathPos( vehicle_pathpos_t *vpp ) {
	Scr_SetString( &vpp->switchNode[0].name, 0 );
	Scr_SetString( &vpp->switchNode[0].target, 0 );
	Scr_SetString( &vpp->switchNode[1].name, 0 );
	Scr_SetString( &vpp->switchNode[1].target, 0 );
}

void G_VehSetUpPathPos( vehicle_pathpos_t *vpp, short nodeIdx ) {
	vehicle_node_t *node;

	node = &s_vehicleNodes[nodeIdx];
	vpp->nodeIdx = nodeIdx;
	vpp->endOfPath = 0;
	vpp->frac = 0;
	vpp->speed = node->speed;
	vpp->lookAhead = node->lookAhead;
	vpp->slide = node->rotate ? 1.0f : 0.0f;
	VectorCopy( node->origin, vpp->origin );
	VectorCopy( node->angles, vpp->angles );
	VectorCopy( node->origin, vpp->lookPos );
	VP_InitNode( &vpp->switchNode[0], -1 );
	VP_InitNode( &vpp->switchNode[1], -1 );
}

/*
================
G_VehUpdatePathPos

Moves the path position one frame along the path.  Returns qtrue when it
passed reportNode.
================
*/
int G_VehUpdatePathPos( vehicle_pathpos_t *vpp, short reportNode ) {
	vec3_t dir;
	int reached;

	reached = qfalse;
	if ( vpp->endOfPath ) {
		return qfalse;
	}

	VP_BeginSwitchNode( vpp );

	VP_GetLookAheadXYZ( vpp, vpp->lookPos );
	VectorSubtract( vpp->lookPos, vpp->origin, dir );
	if ( VectorNormalize( dir ) > 0 ) {
		vectoangles( dir, vpp->angles );
		vpp->angles[0] = AngleNormalize180( vpp->angles[0] );
		vpp->angles[1] = AngleNormalize180( vpp->angles[1] );
		vpp->angles[2] = AngleNormalize180( vpp->angles[2] );
		VectorMA( vpp->origin, vpp->speed * 0.05f, dir, vpp->origin );
		reached = VP_UpdatePathPos( vpp, dir, reportNode );
		VP_GetAngles( vpp, vpp->angles );
	} else {
		vpp->endOfPath = 1;
	}

	VP_EndSwitchNode( vpp );

	return reached;
}

/*
================
G_VehSetSwitchNode

From srcNode the vehicle goes on to dstNode instead of the next node.
================
*/
void G_VehSetSwitchNode( vehicle_pathpos_t *vpp, short srcNodeIdx, short dstNodeIdx ) {
	vehicle_node_t *srcNode;
	vehicle_node_t *dstNode;

	VP_InitNode( &vpp->switchNode[0], -1 );
	VP_InitNode( &vpp->switchNode[1], -1 );

	if ( srcNodeIdx < 0 || dstNodeIdx < 0 ) {
		return;
	}

	srcNode = &s_vehicleNodes[srcNodeIdx];
	dstNode = &s_vehicleNodes[dstNodeIdx];
	VP_CopyNode( srcNode, &vpp->switchNode[0] );
	VP_CopyNode( srcNode, &vpp->switchNode[1] );
	vpp->switchNode[0].nextIdx = dstNodeIdx;
	VectorSubtract( dstNode->origin, srcNode->origin, vpp->switchNode[0].dir );
	vpp->switchNode[0].length = VectorNormalize( vpp->switchNode[0].dir );
}

/*QUAKED info_vehicle_node (1 0 0) (-4 -4 -4) (4 4 4)
A point on a script_vehicle path; info_vehicle_node_rotate also turns the
vehicle to its "angles".
"targetname" this node, "target" the next node,
"speed" in miles per hour, "lookahead" in seconds
*/
void SP_info_vehicle_node( int rotate ) {
	vehicle_node_t *node;

	if ( s_numVehicleNodes >= MAX_VEHICLE_NODES ) {
		Com_Error( ERR_DROP, "\x15Hit max vehicle path node count [%d]\n", MAX_VEHICLE_NODES );
	}

	node = &s_vehicleNodes[s_numVehicleNodes];
	VP_InitNode( node, s_numVehicleNodes );
	s_numVehicleNodes++;
	VP_ParseFields( node );
	node->rotate = rotate;

	if ( !node->name ) {
		Com_Error( ERR_DROP, "\x15Vehicle path node( %f, %f, %f ) found with no name\n",
				   node->origin[0], node->origin[1], node->origin[2] );
	}

	if ( node->speed >= 0 ) {
		node->speed *= MPH_TO_UPS;
	}
}

short GScr_GetVehicleNodeIndex( unsigned int paramIndex ) {
	int classnum;
	unsigned int nodeIdx;

	nodeIdx = Scr_GetEntityNum( paramIndex, &classnum );
	if ( classnum == SCR_CLASS_VEHICLENODE && nodeIdx < (unsigned int)s_numVehicleNodes ) {
		return nodeIdx;
	}

	Scr_ParamError( paramIndex, "Not a vehicle node" );
	return -1;
}

void GScr_AddFieldsForVehicleNode( void ) {
	const vehicle_node_field_t *f;
	unsigned short classnum;

	classnum = SCR_CLASSMAP_ID( SCR_CLASS_VEHICLENODE );

	for ( f = vehicleNodeFields ; f->name ; f++ ) {
		switch ( f->type ) {
		case F_INT:
		case F_SHORT:
		case F_BYTE:
		case F_FLOAT:
		case F_STRING:
		case F_VECTOR:
		case F_ENTITY:
		case F_ACTOR:
		case F_SENTIENT:
		case F_PATHNODE:
		case F_VECTORHACK:
			Scr_AddClassField( classnum, f->name, (unsigned short)( f - vehicleNodeFields ) );
			break;
		default:
			break;
		}
	}
}

void Scr_GetVehicleNodeField( int nodeIndex, int fieldnum ) {
	const vehicle_node_field_t *f;

	f = &vehicleNodeFields[fieldnum];
	Scr_GetGenericField( &s_vehicleNodes[nodeIndex], f->type, f->ofs );
}

/*
================
GScr_GetVehicleNode

getVehicleNode( value, key ): the one node whose string field key is value.
================
*/
void GScr_GetVehicleNode( void ) {
	unsigned short value;
	const char *key;
	int fieldnum;
	const vehicle_node_field_t *f;
	vehicle_node_t *node, *found;
	short i;

	value = Scr_GetConstString( 0 );
	key = Scr_GetString( 1 );

	fieldnum = Scr_GetOffset( SCR_CLASSMAP_ID( SCR_CLASS_VEHICLENODE ), key );
	if ( fieldnum < 0 ) {
		return;
	}

	f = &vehicleNodeFields[fieldnum];
	if ( f->type != F_STRING ) {
		Scr_ParamError( 1, "key is not internally a string" );
	}

	found = NULL;
	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		node = &s_vehicleNodes[i];
		if ( !*(unsigned short *)( (byte *)node + f->ofs ) ) {
			continue;
		}
		if ( *(unsigned short *)( (byte *)node + f->ofs ) != value ) {
			continue;
		}
		if ( found ) {
			Scr_Error( "GetVehicleNode used with more than one node" );
		}
		found = node;
	}

	if ( found ) {
		Scr_AddEntityNum( found->index, SCR_CLASS_VEHICLENODE );
	}
}

void GScr_GetVehicleNodeArray( void ) {
	unsigned short value;
	const char *key;
	int fieldnum;
	const vehicle_node_field_t *f;
	vehicle_node_t *node;
	short i;

	value = Scr_GetConstString( 0 );
	key = Scr_GetString( 1 );

	fieldnum = Scr_GetOffset( SCR_CLASSMAP_ID( SCR_CLASS_VEHICLENODE ), key );
	if ( fieldnum < 0 ) {
		return;
	}

	f = &vehicleNodeFields[fieldnum];
	if ( f->type != F_STRING ) {
		Scr_ParamError( 1, "key is not internally a string" );
	}

	Scr_MakeArray();
	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		node = &s_vehicleNodes[i];
		if ( !*(unsigned short *)( (byte *)node + f->ofs ) ) {
			continue;
		}
		if ( *(unsigned short *)( (byte *)node + f->ofs ) != value ) {
			continue;
		}
		Scr_AddEntityNum( node->index, SCR_CLASS_VEHICLENODE );
		Scr_AddArray();
	}
}

void GScr_GetAllVehicleNodes( void ) {
	short i;

	Scr_MakeArray();
	for ( i = 0 ; i < s_numVehicleNodes ; i++ ) {
		Scr_AddEntityNum( s_vehicleNodes[i].index, SCR_CLASS_VEHICLENODE );
		Scr_AddArray();
	}
}
