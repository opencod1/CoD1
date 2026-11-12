// sentient_script_cmd.cpp -- the script methods of a sentient

#include "g_local.h"

/*
==============================================================================

SCRIPT METHODS

==============================================================================
*/

// the sentient a method was called on
class SentientCmdHelper {
public:
	SentientCmdHelper( sentient_t *sentient, const char *pszCmdName );
	~SentientCmdHelper();

	sentient_t *m_sentient;
};

/*
=================
SentientCmdHelper::SentientCmdHelper
=================
*/
SentientCmdHelper::SentientCmdHelper( sentient_t *sentient, const char *pszCmdName ) {
	m_sentient = sentient;
}

/*
=================
SentientCmdHelper::~SentientCmdHelper
=================
*/
SentientCmdHelper::~SentientCmdHelper() {
}

/*
=================
Sentient_Get

The sentient of the entity a method was called on
=================
*/
sentient_t *Sentient_Get( unsigned int entnum ) {
	if ( entnum < MAX_GENTITIES && g_entities[entnum].sentient ) {
		return g_entities[entnum].sentient;
	}

	Scr_ObjectError( "not a sentient" );
	return NULL;
}

/*
=================
SentientCmd_SetGoalNode
=================
*/
static void SentientCmd_SetGoalNode( unsigned int entnum ) {
	sentient_t *self;
	pathnode_t *node;

	self = Sentient_Get( entnum );
	SentientCmdHelper helper( self, "SentientCmd_SetGoalNode" );

	node = Scr_GetPathnode( 0 );
	Sentient_SetGoalPos( self, node->vOrigin );
	if ( node->spawnflags & PNF_ANGLEVALID ) {
		Sentient_SetGoalAngle( self, node->fAngle );
	}
}

/*
=================
SentientCmd_SetGoalPos
=================
*/
static void SentientCmd_SetGoalPos( unsigned int entnum ) {
	sentient_t *self;
	vec3_t vPos;
	vec3_t vGoalPos;

	self = Sentient_Get( entnum );
	SentientCmdHelper helper( self, "SentientCmd_SetGoalPos" );

	Scr_GetVector( 0, vPos );
	VectorCopy( vPos, vGoalPos );
	Sentient_SetGoalPos( self, vGoalPos );
	if ( Scr_GetNumParam() > 1 ) {
		Sentient_SetGoalAngle( self, Scr_GetFloat( 1 ) );
	}
}

/*
=================
SentientCmd_SetGoalEntity
=================
*/
static void SentientCmd_SetGoalEntity( unsigned int entnum ) {
	sentient_t *self;

	self = Sentient_Get( entnum );
	SentientCmdHelper helper( self, "SentientCmd_SetGoalEntity" );

	Sentient_SetGoalEntity( self, Scr_GetEntity( 0 ) );
	Sentient_ClearGoalAngle( self );
}

/*
=================
SentientCmd_GetEnemySqDist
=================
*/
static void SentientCmd_GetEnemySqDist( unsigned int entnum ) {
	SentientCmdHelper helper( Sentient_Get( entnum ), "SentientCmd_GetEnemySqDist" );

	Scr_Error( "GetEnemySqDist is depricated, use GetClosestEnemySqDist.\n" );
}

/*
=================
SentientCmd_GetClosestEnemySqDist

The distance squared to the closest enemy the actor knows the position of
=================
*/
static void SentientCmd_GetClosestEnemySqDist( unsigned int entnum ) {
	sentient_t *self;
	sentient_t *other;
	actor_t *actor;
	team_t eEnemyTeam;
	int iTeamFlags;
	vec3_t vOrigin;
	vec3_t vEnemyOrigin;
	vec3_t vDelta;
	float fDistSqrd;
	float fBestDistSqrd;

	self = Sentient_Get( entnum );
	SentientCmdHelper helper( self, "SentientCmd_GetClosestEnemySqDist" );

	eEnemyTeam = Sentient_EnemyTeam( self->eTeam );
	fBestDistSqrd = 100000000.0f;
	if ( !eEnemyTeam ) {
		return;
	}

	iTeamFlags = 1 << eEnemyTeam;
	Sentient_GetOrigin( self, vOrigin );
	for ( other = Sentient_FirstSentient( iTeamFlags ); other; other = Sentient_NextSentient( other, iTeamFlags ) ) {
		actor = self->ent->actor;
		if ( actor->sentientInfo[other - level.sentients].iLastKnownPosTime <= 0 ) {
			continue;
		}
		if ( other->ent->flags & FL_NOTARGET ) {
			continue;
		}
		if ( other->bIgnoreMe ) {
			continue;
		}
		Sentient_GetOrigin( other, vEnemyOrigin );
		VectorSubtract( vEnemyOrigin, vOrigin, vDelta );
		fDistSqrd = DotProduct( vDelta, vDelta );
		if ( fDistSqrd < fBestDistSqrd ) {
			fBestDistSqrd = fDistSqrd;
		}
	}

	Scr_AddFloat( fBestDistSqrd );
}

static const BuiltinMethodDef sentientMethods[] = {
	{ "setgoalpos",             SentientCmd_SetGoalPos },
	{ "setgoalnode",            SentientCmd_SetGoalNode },
	{ "setgoalentity",          SentientCmd_SetGoalEntity },
	{ "getenemysqdist",         SentientCmd_GetEnemySqDist },
	{ "getclosestenemysqdist",  SentientCmd_GetClosestEnemySqDist }
};

/*
=================
Sentient_GetMethod
=================
*/
BuiltinMethod Sentient_GetMethod( const char **pName ) {
	unsigned int i;

	for ( i = 0; i < sizeof( sentientMethods ) / sizeof( sentientMethods[0] ); i++ ) {
		if ( !strcmp( *pName, sentientMethods[i].actionString ) ) {
			*pName = sentientMethods[i].actionString;
			return sentientMethods[i].actionFunc;
		}
	}

	return NULL;
}
