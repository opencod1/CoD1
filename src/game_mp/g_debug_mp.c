// g_debug_mp.c -- debug drawing helpers built on trap_AddDebugLine

#include <math.h>

#include "g_local.h"

// the 12 edges of a box, as index pairs into the 8 corners G_DebugBox builds
static const int boxEdges[12][2] = {
	{ 0, 1 }, { 0, 2 }, { 0, 4 }, { 1, 3 },
	{ 1, 5 }, { 2, 3 }, { 2, 6 }, { 3, 7 },
	{ 4, 5 }, { 4, 6 }, { 5, 7 }, { 6, 7 }
};

void G_DebugLine( const vec3_t start, const vec3_t end, const vec3_t color, int depthTest, int duration ) {
	trap_AddDebugLine( start, end, color, depthTest, duration );
}

void G_DebugBox( const vec3_t mins, const vec3_t maxs, const vec3_t color, int depthTest, int duration ) {
	vec3_t corners[8];
	int i, j;

	for ( i = 0 ; i < 8 ; i++ ) {
		for ( j = 0 ; j < 3 ; j++ ) {
			corners[i][j] = ( i & ( 1 << j ) ) ? maxs[j] : mins[j];
		}
	}

	for ( i = 0 ; i < sizeof( boxEdges ) / sizeof( boxEdges[0] ) ; i++ ) {
		G_DebugLine( corners[boxEdges[i][0]], corners[boxEdges[i][1]], color, depthTest, duration );
	}
}

/*
==================
G_DebugCircle

flat draws the circle on the ground; otherwise it is turned to face the first
client's eye.
==================
*/
void G_DebugCircle( const vec3_t org, qboolean flat, float radius, const vec3_t color, int depthTest, int duration ) {
	vec3_t dir;
	vec3_t viewOrigin;

	if ( flat ) {
		VectorSet( dir, 0, 0, 1 );
	} else {
		VectorCopy( level.clients->ps.origin, viewOrigin );
		viewOrigin[2] += level.clients->ps.viewHeightCurrent;
		VectorSubtract( org, viewOrigin, dir );
	}

	G_DebugCircleEx( dir, org, radius, color, depthTest, duration );
}

void G_DebugCircleEx( const vec3_t dir, const vec3_t org, float radius, const vec3_t color, int depthTest, int duration ) {
	vec3_t axis, vRight, vUp;
	vec3_t points[16];
	float angle, s, c;
	int i;

	VectorNormalize2( dir, axis );
	PerpendicularVector( vRight, axis );
	CrossProduct( axis, vRight, vUp );

	for ( i = 0 ; i < sizeof( points ) / sizeof( points[0] ) ; i++ ) {
		angle = i * ( 2 * M_PI / 16 );
		SinCos( angle, &s, &c );
		s *= radius;
		c *= radius;
		VectorScale( vUp, s, points[i] );
		VectorMA( points[i], c, vRight, points[i] );
		VectorAdd( points[i], org, points[i] );
	}

	for ( i = 0 ; i < sizeof( points ) / sizeof( points[0] ) ; i++ ) {
		G_DebugLine( points[i], points[( i + 1 ) & 15], color, depthTest, duration );
	}
}

/*
==================
G_DebugArc

Part of a circle around org in the xy plane, from startAngle to endAngle
==================
*/
void G_DebugArc( const vec3_t org, float radius, float startAngle, float endAngle, const vec3_t color, int depthTest, int duration ) {
	vec3_t points[16];
	float step, s, c;
	int i;

	step = ( endAngle - startAngle ) / 15.0f;
	if ( step < 0 ) {
		startAngle -= 360.0f;
		step = ( endAngle - startAngle ) / 15.0f;
	}

	for ( i = 0 ; i < sizeof( points ) / sizeof( points[0] ) ; i++ ) {
		SinCos( DEG2RAD( i * step + startAngle ), &s, &c );
		points[i][0] = c * radius + org[0];
		points[i][1] = s * radius + org[1];
		points[i][2] = org[2];
	}

	for ( i = 0 ; i < 15 ; i++ ) {
		G_DebugLine( points[i], points[i + 1], color, depthTest, duration );
	}
}

/*
==================
Q_rint

Rounds up.  The bias is just short of a half so a whole number stays as it is.
==================
*/
int Q_rint( float f ) {
	double bias = 0.5 - 1.0 / ( 1 << 30 );
	int i;

	__asm {
		fld f
		fadd bias
		fistp i
	}
	return i;
}
