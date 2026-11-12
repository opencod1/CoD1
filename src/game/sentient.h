// sentient.h -- anything that can see and be seen by the actors: the player
// and the actors themselves

#ifndef __SENTIENT_H__
#define __SENTIENT_H__

#define MAX_SENTIENTS               36

typedef struct sentient_s {
	gentity_t *ent;
	team_t eTeam;
	gentity_t *pGoalEnt;            // "goalentity"
	vec3_t vGoalPos;
	float fGoalRadius;              // "goalradius", at least 4
	float fGoalRadiusSqrd;
	float fGoalAngle;               // -1 for none
	float fGoalAngleTolerance;
	int iThreatBias;                // "threatbias"
	float fScariness;               // "scariness"
	qboolean bIgnoreMe;             // "ignoreme"
	struct sentient_s *pEnemy;      // "enemy"
	int iEnemyNotifyTime;           // the enemy is broadcast to the team after this
	int iAttackerCount;             // sentients that have this one as their enemy
	pathnode_t *pClaimedNode;       // "node"
	pathnode_t *pActualChainPos;
	int iActualChainPosTime;
	pathnode_t *pDesiredChainPos;   // "chainnode"
	int iDesiredChainPosTime;       // level.time pDesiredChainPos was last chosen
	pathnode_t *pNearestNode;
	byte bNearestNodeValid;
	byte bNearestNodeBad;
	int iUseTime;                   // level.time it was allocated; < 0 once freed, -1 never used
} sentient_t;

// the team a sentient of eTeam fights
__inline team_t Sentient_EnemyTeam( team_t eTeam ) {
	team_t enemyTeam[] = { TEAM_FREE, TEAM_ALLIES, TEAM_AXIS, TEAM_FREE, TEAM_FREE };

	return enemyTeam[eTeam];
}

//
// sentient.cpp / sentient_fields.cpp / sentient_script_cmd.cpp
//
void        G_InitSentients( void );
sentient_t  *Sentient_Alloc( void );
void        Sentient_Free( sentient_t *self );
void        Sentient_Dissociate( sentient_t *self );
void        Sentient_InheritGoal( sentient_t *self, team_t eTeam, sentient_t *other );
void        Sentient_DissociateSentient( sentient_t *self, sentient_t *other, team_t eTeam );
void        Sentient_DissociateEntity( sentient_t *self, gentity_t *ent );
void        Sentient_GetOrigin( sentient_t *self, vec3_t vOriginOut );
void        __fastcall Sentient_GetForwardDir( sentient_t *self, vec3_t vDirOut );
void        Sentient_GetVelocity( sentient_t *self, vec3_t vVelOut );
void        Sentient_GetCenter( sentient_t *self, vec3_t vCenterOut );
void        Sentient_GetEyePosition( sentient_t *self, vec3_t vEyePosOut );
float       Sentient_GetHeadHeight( sentient_t *self );
void        Sentient_UpdateActualChainPos( sentient_t *self );
void        __stdcall Sentient_UpdateDesiredChainPos( sentient_t *self, int iFollowMin, int iFollowMax );
pathnode_t  * __stdcall Sentient_NearestNode( sentient_t *self, float vClipNormal[][2], float *fClipDist, int iClipCount );
void        Sentient_InvalidateNearestNode( sentient_t *self );
void        __stdcall Sentient_SetGoalFromTarget( sentient_t *self, unsigned short target );
void        __stdcall Sentient_SetGoalEntity( sentient_t *self, gentity_t *ent );
void        Sentient_SetGoalNode( sentient_t *self, pathnode_t *node );
void        __stdcall Sentient_SetGoalPos( sentient_t *self, const vec3_t vGoalPos );
void        Sentient_UpdateGoalPos( sentient_t *self );
void        __stdcall Sentient_SetGoalRadius( sentient_t *self, float fRadius );
void        __stdcall Sentient_SetGoalAngle( sentient_t *self, float fAngle );
void        Sentient_ClearGoalAngle( sentient_t *self );
void        __stdcall Sentient_SetGoalAngleTolerance( sentient_t *self, float fTolerance );
qboolean    Sentient_HasGoalAngle( sentient_t *self );
qboolean    __stdcall Sentient_AngleSatisfiesGoal( sentient_t *self, float fAngle );
void        Sentient_SetEnemy( sentient_t *self, sentient_t *enemy, qboolean bNotify );
sentient_t  *Sentient_FirstSentient( int iTeamFlags );
sentient_t  *Sentient_NextSentient( sentient_t *pPrevSentient, int iTeamFlags );
const char  *Sentient_NameForTeam( team_t eTeam );
void        Sentient_SetTeam( sentient_t *self, team_t eTeam );
void        Sentient_SetDesiredChainNode( sentient_t *self, pathnode_t *node );
void        Sentient_ClaimChainNode( sentient_t *self );
void        Sentient_ClaimNode( sentient_t *self, pathnode_t *node );
void        __stdcall Sentient_NodeClaimRevoked( sentient_t *self, pathnode_t *node );
void        Sentient_UpdatePlayerTrail( playerState_t *ps );
void        Sentient_WriteGlob( void );
void        Sentient_ReadGlob( void );
void        Sentient_GetTrailPos( sentient_t *self, vec3_t vPosOut, int *piTimeOut );
void        GScr_AddFieldsForSentient( unsigned short classnum );
void        Scr_SetSentientField( sentient_t *self, int fieldnum );
void        Scr_GetSentientField( sentient_t *self, int fieldnum );
sentient_t  *Sentient_Get( unsigned int entnum );
BuiltinMethod Sentient_GetMethod( const char **pName );

#endif  // __SENTIENT_H__
