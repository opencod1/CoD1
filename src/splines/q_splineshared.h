// q_splineshared.h -- what the splines library takes from the engine

#ifndef __Q_SPLINESHARED_H__
#define __Q_SPLINESHARED_H__

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <ctype.h>

extern "C" {
#include "../universal/q_shared.h"
}

#include "math_vector.h"
#include "math_angles.h"
#include "math_matrix.h"
#include "math_quaternion.h"

// the engine's text parser (universal/q_parse.c) and string helpers
extern "C" {
void Com_Printf( const char *msg, ... );
char *va( const char *format, ... );

int Q_stricmp( const char *s1, const char *s2 );
int Q_stricmpn( const char *s1, const char *s2, int n );

void Com_BeginParseSession( const char *name );
void Com_EndParseSession( void );
void Com_SetSpaceDelimited( qboolean enabled );
const char *Com_Parse( const char *( *data_p ) );
const char *Com_ParseOnLine( const char *( *data_p ) );
void Com_UngetToken( void );
void COM_MatchToken( const char *( *buf_p ), const char *match, int warning );
float Com_ParseFloat( const char *( *buf_p ) );
void Com_Parse1DMatrix( const char *( *buf_p ), int x, float *m );
}

#define Com_MatchToken( buf_p, match )    COM_MatchToken( buf_p, match, qfalse )

#endif
