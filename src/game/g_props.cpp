// g_props.cpp

#include "g_local.h"

#define CS_SKYBOXORG            10      // the portal sky camera: origin, fov and fog

/*
==============
G_TryDoorSilent

Opens a door by the same rules as G_TryDoor, without the script notify or
the locked sound.
==============
*/
void G_TryDoorSilent( gentity_t *ent, gentity_t *activator ) {
	if ( ent->s.apos.trType != TR_STATIONARY || ent->s.pos.trType != TR_STATIONARY ) {
		return;
	}
	if ( ent->active ) {
		return;
	}
	if ( ent->key ) {   // door locked
		return;
	}

	if ( ent->teammaster && ent->team && ent != ent->teammaster ) {
		ent->teammaster->active = qtrue;
		Use_BinaryMover( ent->teammaster, activator, activator );
	} else {
		ent->active = qtrue;
		Use_BinaryMover( ent, activator, activator );
	}
}

/*QUAKED props_skyportal (.6 .7 .7) (-8 -8 0) (8 8 16)
"fov" for the skybox default is 90
To have the portal sky fogged, enter any of the following values:
"fogcolor" (r g b) (values 0.0-1.0)
"fognear" distance from entity to start fogging
"fogfar" distance from entity that fog is opaque
*/
void SP_props_skyportal( gentity_t *ent ) {
	char    *fov;
	vec3_t fogv;
	int fogn;
	int fogf;
	int isfog = 0;
	float fov_x;

	G_SpawnString( "fov", "90", &fov );
	fov_x = atof( fov );

	isfog += G_SpawnVector( "fogcolor", "0 0 0", fogv );
	isfog += G_SpawnInt( "fognear", "0", &fogn );
	isfog += G_SpawnInt( "fogfar", "300", &fogf );

	trap_SetConfigstring( CS_SKYBOXORG, va( "%.2f %.2f %.2f %.1f %i %.2f %.2f %.2f %i %i",
											ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2],
											fov_x, isfog, fogv[0], fogv[1], fogv[2], fogn, fogf ) );
}
