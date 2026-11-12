// actor_badplace.cpp -- bad places: script-made cylinders and arcs that the
// path searches of the given teams avoid

#include "g_local.h"

badplace_t g_badplaces[PATH_MAX_BADPLACES];

/*
=================
Path_UpdateBadPlaceCount

Adds delta to the bad place counts of the links the place covers
=================
*/
void Path_UpdateBadPlaceCount( badplace_t *place, int delta ) {
	switch ( place->type ) {
	case BADPLACE_ARC:
		Path_UpdateArcBadPlaceCount( &place->parms, place->teamflags, delta );
		break;
	}
	if ( delta > 0 ) {
		Actor_BadPlacesChanged();
	}
}

/*
=================
Path_FreeBadPlace
=================
*/
static void Path_FreeBadPlace( int index ) {
	if ( index < 0 ) {
		return;
	}
	Path_UpdateBadPlaceCount( &g_badplaces[index], -1 );
	g_badplaces[index].type = BADPLACE_FREE;
	Scr_SetString( &g_badplaces[index].name, 0 );
}

/*
=================
Path_FindBadPlace
=================
*/
static int Path_FindBadPlace( unsigned short name ) {
	int i;

	for ( i = 0; i < PATH_MAX_BADPLACES; i++ ) {
		if ( g_badplaces[i].name == name ) {
			return i;
		}
	}
	return -1;
}

/*
=================
Path_AllocBadPlace

A named place replaces the one with the same name
=================
*/
static badplace_t *Path_AllocBadPlace( unsigned short name, int duration ) {
	int i;
	int endtime;

	if ( name ) {
		Path_FreeBadPlace( Path_FindBadPlace( name ) );
	}

	endtime = level.time + duration;
	if ( duration <= 0 ) {
		if ( !name ) {
			Scr_Error( "anonymous bad places must have a duration" );
			return NULL;
		}
		endtime = 0x7fffffff;
	}

	for ( i = 0; i < PATH_MAX_BADPLACES; i++ ) {
		if ( g_badplaces[i].type == BADPLACE_FREE ) {
			Scr_SetString( &g_badplaces[i].name, name );
			g_badplaces[i].endtime = endtime;
			return &g_badplaces[i];
		}
	}
	Scr_Error( va( "too many bad places (more than %i)", PATH_MAX_BADPLACES ) );
	return NULL;
}

/*
=================
Path_RemoveBadPlace
=================
*/
void Path_RemoveBadPlace( unsigned short name ) {
	Path_FreeBadPlace( Path_FindBadPlace( name ) );
}

/*
=================
Path_MakeBadPlace
=================
*/
static void Path_MakeBadPlace( unsigned short name, int duration, int teamflags, int type, badplace_parms_t *parms ) {
	badplace_t *place;

	place = Path_AllocBadPlace( name, duration );
	if ( !place ) {
		return;
	}
	place->teamflags = teamflags;
	place->type = type;
	place->parms = *parms;
	Path_UpdateBadPlaceCount( place, 1 );
}

/*
=================
Path_MakeArcBadPlace
=================
*/
void Path_MakeArcBadPlace( unsigned short name, int duration, int teamflags, badplace_parms_t *parms ) {
	badplace_parms_t arcParms;

	arcParms = *parms;
	Path_MakeBadPlace( name, duration, teamflags, BADPLACE_ARC, &arcParms );
}

/*
=================
Path_DrawBadPlace
=================
*/
static void Path_DrawBadPlace( badplace_t *place ) {
	vec3_t vOrigin;
	vec3_t vEnd;
	vec3_t vDir0;
	vec3_t vDir1;

	switch ( place->type ) {
	case BADPLACE_ARC:
		break;
	default:
		return;
	}

	if ( place->parms.angle0 == 0 && place->parms.angle1 == 360.0f ) {
		VectorCopy( place->parms.origin, vOrigin );
		vOrigin[2] -= place->parms.halfheight;
		G_DebugCircle( vOrigin, qtrue, place->parms.radius, colorRed, 1, 0 );
		vOrigin[2] += 2 * place->parms.halfheight;
		G_DebugCircle( vOrigin, qtrue, place->parms.radius, colorRed, 1, 0 );
		return;
	}

	YawVectors( place->parms.angle0, vDir0, NULL );
	YawVectors( place->parms.angle1, vDir1, NULL );

	VectorCopy( place->parms.origin, vOrigin );
	vOrigin[2] -= place->parms.halfheight;
	G_DebugArc( vOrigin, place->parms.radius, place->parms.angle0, place->parms.angle1, colorRed, 1, 0 );
	VectorMA( vOrigin, place->parms.radius, vDir0, vEnd );
	G_DebugLine( vOrigin, vEnd, colorRed, 1, 0 );
	VectorMA( vOrigin, place->parms.radius, vDir1, vEnd );
	G_DebugLine( vOrigin, vEnd, colorRed, 1, 0 );

	vOrigin[2] += 2 * place->parms.halfheight;
	VectorMA( vOrigin, place->parms.radius, vDir0, vEnd );
	G_DebugArc( vOrigin, place->parms.radius, place->parms.angle0, place->parms.angle1, colorRed, 1, 0 );
	VectorMA( vOrigin, place->parms.radius, vDir0, vEnd );
	G_DebugLine( vOrigin, vEnd, colorRed, 1, 0 );
	VectorMA( vOrigin, place->parms.radius, vDir1, vEnd );
	G_DebugLine( vOrigin, vEnd, colorRed, 1, 0 );
}

/*
=================
Path_InitBadPlaces
=================
*/
void Path_InitBadPlaces( void ) {
	memset( g_badplaces, 0, sizeof( g_badplaces ) );
}

/*
=================
Path_ShutdownBadPlaces
=================
*/
void Path_ShutdownBadPlaces( void ) {
	int i;
	badplace_t *place;

	for ( i = 0, place = g_badplaces; i < PATH_MAX_BADPLACES; i++, place++ ) {
		Scr_SetString( &place->name, 0 );
	}
	memset( g_badplaces, 0, sizeof( g_badplaces ) );
}

/*
=================
Path_RunBadPlaces

Frees the places that timed out
=================
*/
void Path_RunBadPlaces( void ) {
	unsigned int i;

	for ( i = 0; i < PATH_MAX_BADPLACES; i++ ) {
		if ( g_badplaces[i].type == BADPLACE_FREE ) {
			continue;
		}
		if ( level.time >= g_badplaces[i].endtime ) {
			Path_FreeBadPlace( i );
		}
		if ( ai_showBadPlaces.integer ) {
			Path_DrawBadPlace( &g_badplaces[i] );
		}
	}
}
