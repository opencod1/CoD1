// sentient_fields.cpp -- the script fields of a sentient

#include "g_local.h"

/*
==============================================================================

SCRIPT FIELDS

==============================================================================
*/

typedef void ( *ScriptCallbackSentient )( sentient_t *self, int fieldnum );

typedef struct {
	const char              *name;
	int                     ofs;
	fieldtype_t             type;
	ScriptCallbackSentient  setter;     // NULL uses Scr_SetGenericField
	ScriptCallbackSentient  getter;     // NULL uses Scr_GetGenericField
} sentient_fields_t;

#define SFOFS( x )      ( (int)&( ( (sentient_t *)0 )->x ) )

static void SentientScr_ReadOnly( sentient_t *self, int fieldnum );
static void SentientScr_SetTeam( sentient_t *self, int fieldnum );
static void SentientScr_GetTeam( sentient_t *self, int fieldnum );
static void SentientScr_SetGoalRadius( sentient_t *self, int fieldnum );
static void SentientScr_SetGoalAngleTolerance( sentient_t *self, int fieldnum );

static const sentient_fields_t sentientFields[] = {
	{ "team",               SFOFS( eTeam ),                 F_INT,      SentientScr_SetTeam,    SentientScr_GetTeam },
	{ "threatbias",         SFOFS( iThreatBias ),           F_INT,      NULL,                   NULL },
	{ "scariness",          SFOFS( fScariness ),            F_FLOAT,    NULL,                   NULL },
	{ "node",               SFOFS( pClaimedNode ),          F_PATHNODE, SentientScr_ReadOnly,   NULL },
	{ "chainnode",          SFOFS( pDesiredChainPos ),      F_PATHNODE, SentientScr_ReadOnly,   NULL },
	{ "goalradius",         SFOFS( fGoalRadius ),           F_FLOAT,    SentientScr_SetGoalRadius, NULL },
	{ "goalangletolerance", SFOFS( fGoalAngleTolerance ),   F_FLOAT,    SentientScr_SetGoalAngleTolerance, NULL },
	{ "enemy",              SFOFS( pEnemy ),                F_SENTIENT, SentientScr_ReadOnly,   NULL },
	{ "ignoreme",           SFOFS( bIgnoreMe ),             F_INT,      NULL,                   NULL },
	{ NULL }
};

/*
=================
SentientScr_ReadOnly
=================
*/
static void SentientScr_ReadOnly( sentient_t *self, int fieldnum ) {
	Scr_Error( va( "sentient property '%s' is read-only\n", sentientFields[fieldnum].name ) );
}

/*
=================
SentientScr_SetTeam
=================
*/
static void SentientScr_SetTeam( sentient_t *self, int fieldnum ) {
	const char *teamName;

	teamName = Scr_GetString( 0 );
	if ( !_stricmp( teamName, "axis" ) ) {
		Sentient_SetTeam( self, TEAM_AXIS );
	} else if ( !_stricmp( teamName, "allies" ) ) {
		Sentient_SetTeam( self, TEAM_ALLIES );
	} else if ( !_stricmp( teamName, "neutral" ) ) {
		Sentient_SetTeam( self, TEAM_NEUTRAL );
	} else {
		Scr_Error( va( "unknown team '%s', should be axis, allies, or neutral\n", teamName ) );
	}
}

/*
=================
SentientScr_GetTeam
=================
*/
static void SentientScr_GetTeam( sentient_t *self, int fieldnum ) {
	switch ( self->eTeam ) {
	case TEAM_AXIS:
		Scr_AddString( "axis" );
		break;
	case TEAM_ALLIES:
		Scr_AddString( "allies" );
		break;
	case TEAM_NEUTRAL:
		Scr_AddString( "neutral" );
		break;
	case TEAM_DEAD:
		Scr_AddString( "dead" );
		break;
	default:
		break;
	}
}

/*
=================
SentientScr_SetGoalRadius
=================
*/
static void SentientScr_SetGoalRadius( sentient_t *self, int fieldnum ) {
	float fRadius;

	fRadius = Scr_GetFloat( 0 ) < 0 ? 0 : Scr_GetFloat( 0 );
	Sentient_SetGoalRadius( self, fRadius );
}

/*
=================
SentientScr_SetGoalAngleTolerance
=================
*/
static void SentientScr_SetGoalAngleTolerance( sentient_t *self, int fieldnum ) {
	float fTolerance;

	fTolerance = fabs( Scr_GetFloat( 0 ) );
	self->fGoalAngleTolerance = 180.0f < fTolerance ? 180.0f : fTolerance;
}

/*
=================
GScr_AddFieldsForSentient
=================
*/
void GScr_AddFieldsForSentient( unsigned short classnum ) {
	const sentient_fields_t *f;

	for ( f = sentientFields; f->name; f++ ) {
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
			Scr_AddClassField( classnum, f->name, ( f - sentientFields ) | SENTIENT_FIELD_MASK );
			break;
		default:
			break;
		}
	}
}

/*
=================
Scr_SetSentientField
=================
*/
void Scr_SetSentientField( sentient_t *self, int fieldnum ) {
	const sentient_fields_t *f;

	f = &sentientFields[fieldnum];
	if ( f->setter ) {
		f->setter( self, fieldnum );
	} else {
		Scr_SetGenericField( self, f->type, f->ofs );
	}
}

/*
=================
Scr_GetSentientField
=================
*/
void Scr_GetSentientField( sentient_t *self, int fieldnum ) {
	const sentient_fields_t *f;

	f = &sentientFields[fieldnum];
	if ( f->getter ) {
		f->getter( self, fieldnum );
	} else {
		Scr_GetGenericField( self, f->type, f->ofs );
	}
}
