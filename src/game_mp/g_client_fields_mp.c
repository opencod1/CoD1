// g_client_fields_mp.c -- the script-visible fields of a player
// fields with offset 0 exist only through their setter / getter
// status and head icons are 1-based indexes into CS_STATUSICONS / CS_HEADICONS (0 = none)

#include <stdlib.h>

#include "g_local.h"

#define CFOFS( x ) ( (int)&( ( (gclient_t *)0 )->x ) )

static void ClientScr_ReadOnly( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	Scr_Error( va( "player field %s is read-only\n", field->name ) );
}

static void ClientScr_SetSessionTeam( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	unsigned short string;

	string = Scr_GetConstString( 0 );

	if ( string == scr_const.axis ) {
		client->sess.cs.team = TEAM_AXIS;
	} else if ( string == scr_const.allies ) {
		client->sess.cs.team = TEAM_ALLIES;
	} else if ( string == scr_const.spectator ) {
		client->sess.cs.team = TEAM_SPECTATOR;
	} else if ( string == scr_const.none ) {
		client->sess.cs.team = TEAM_FREE;
	} else {
		Scr_Error( va( "'%s' is an illegal sessionteam string. Must be allies, axis, none, or spectator.",
					   SL_ConvertToString( string ) ) );
	}

	ClientUserinfoChanged( client - level.clients );
	CalculateRanks();
}

static void ClientScr_SetSessionSquad( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	unsigned short string;

	string = Scr_GetConstString( 0 );

	if ( string == scr_const.squad_alpha ) {
		client->sess.squad = 1;
	} else if ( string == scr_const.squad_bravo ) {
		client->sess.squad = 2;
	} else if ( string == scr_const.none ) {
		client->sess.squad = 0;
	} else {
		Scr_Error( va( "'%s' is an illegal sessionsquad string. Must be squad_alpha, squad_bravo, or none.",
					   SL_ConvertToString( string ) ) );
	}

	ClientUserinfoChanged( client - level.clients );
}

static void ClientScr_GetSessionSquad( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	switch ( client->sess.squad ) {
	case 0:
		Scr_AddConstString( scr_const.none );
		break;
	case 1:
		Scr_AddConstString( scr_const.squad_alpha );
		break;
	case 2:
		Scr_AddConstString( scr_const.squad_bravo );
		break;
	default:
		break;
	}
}

static void ClientScr_GetSessionTeam( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	switch ( client->sess.cs.team ) {
	case TEAM_ALLIES:
		Scr_AddConstString( scr_const.allies );
		break;
	case TEAM_AXIS:
		Scr_AddConstString( scr_const.axis );
		break;
	case TEAM_SPECTATOR:
		Scr_AddConstString( scr_const.spectator );
		break;
	case TEAM_FREE:
		Scr_AddConstString( scr_const.none );
		break;
	default:
		break;
	}
}

static void ClientScr_SetSessionState( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	unsigned short string;

	string = Scr_GetConstString( 0 );

	if ( string == scr_const.playing ) {
		client->sess.sessionState = STATE_PLAYING;
	} else if ( string == scr_const.dead ) {
		client->sess.sessionState = STATE_DEAD;
	} else if ( string == scr_const.spectator ) {
		client->sess.sessionState = STATE_SPECTATOR;
	} else if ( string == scr_const.intermission ) {
		client->sess.sessionState = STATE_INTERMISSION;
	} else {
		Scr_Error( va( "'%s' is an illegal sessionstate string. Must be playing, dead, spectator, or intermission.",
					   SL_ConvertToString( string ) ) );
	}
}

static void ClientScr_GetSessionState( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	switch ( client->sess.sessionState ) {
	case STATE_PLAYING:
		Scr_AddConstString( scr_const.playing );
		break;
	case STATE_DEAD:
		Scr_AddConstString( scr_const.dead );
		break;
	case STATE_SPECTATOR:
		Scr_AddConstString( scr_const.spectator );
		break;
	case STATE_INTERMISSION:
		Scr_AddConstString( scr_const.intermission );
		break;
	default:
		break;
	}
}

static void ClientScr_SetMaxHealth( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	client->sess.maxHealth = Scr_GetInt( 0 );

	if ( client->sess.maxHealth < 1 ) {
		client->sess.maxHealth = 1;
	}

	if ( client->ps.stats[STAT_HEALTH] > client->sess.maxHealth ) {
		client->ps.stats[STAT_HEALTH] = client->sess.maxHealth;
	}

	g_entities[client - level.clients].health = client->ps.stats[STAT_HEALTH];
	client->ps.stats[STAT_MAX_HEALTH] = client->sess.maxHealth;
}

static void ClientScr_SetMaxSpeed( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	client->sess.maxSpeed = Scr_GetInt( 0 );

	if ( client->sess.maxSpeed < 0 ) {
		client->sess.maxSpeed = 0;
	}

	g_entities[client - level.clients].speed = client->sess.maxSpeed;
}

static void ClientScr_SetScore( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	client->sess.score = Scr_GetInt( 0 );
	CalculateRanks();
}

static void ClientScr_SetSpectatorClient( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	int num;

	num = Scr_GetInt( 0 );

	if ( num < -1 || num >= MAX_CLIENTS ) {
		Scr_Error( "spectatorclient can only be set to -1, or a valid client number" );
	}

	client->sess.forceSpectatorClient = num;
}

static void ClientScr_SetStatusIcon( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	client->sess.status_icon = GScr_GetStatusIconIndex( Scr_GetString( 0 ) );
}

static void ClientScr_GetStatusIcon( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	char string[MAX_STRING_CHARS];

	if ( !client->sess.status_icon ) {
		Scr_AddString( "" );
		return;
	}

	if ( client->sess.status_icon > CS_STATUSICONS_COUNT ) {
		return;
	}

	trap_GetConfigstring( CS_STATUSICONS + client->sess.status_icon - 1, string, sizeof( string ) );
	Scr_AddString( string );
}

static void ClientScr_SetHeadIcon( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	gentity_t *ent;

	ent = &g_entities[client - level.clients];
	ent->s.iHeadIcon = GScr_GetHeadIconIndex( Scr_GetString( 0 ) );
}

static void ClientScr_GetHeadIcon( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	gentity_t *ent;
	char string[MAX_STRING_CHARS];

	ent = &g_entities[client - level.clients];

	if ( !ent->s.iHeadIcon ) {
		Scr_AddString( "" );
		return;
	}

	if ( ent->s.iHeadIcon > CS_HEADICONS_COUNT ) {
		return;
	}

	trap_GetConfigstring( CS_HEADICONS + ent->s.iHeadIcon - 1, string, sizeof( string ) );
	Scr_AddString( string );
}

static void ClientScr_SetHeadIconTeam( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	gentity_t *ent;
	unsigned short string;

	ent = &g_entities[client - level.clients];
	string = Scr_GetConstString( 0 );

	if ( string == scr_const.none ) {
		ent->s.iHeadIconTeam = TEAM_FREE;
	} else if ( string == scr_const.allies ) {
		ent->s.iHeadIconTeam = TEAM_ALLIES;
	} else if ( string == scr_const.axis ) {
		ent->s.iHeadIconTeam = TEAM_AXIS;
	} else if ( string != scr_const.spectator ) {
		ent->s.iHeadIconTeam = TEAM_SPECTATOR;
	} else {
		Scr_Error( va( "'%s' is an illegal head icon team string. Must be none, allies, axis, or spectator.",
					   SL_ConvertToString( string ) ) );
	}
}

static void ClientScr_GetHeadIconTeam( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	gentity_t *ent;

	ent = &g_entities[client - level.clients];

	switch ( ent->s.iHeadIconTeam ) {
	case TEAM_AXIS:
		Scr_AddConstString( scr_const.axis );
		break;
	case TEAM_ALLIES:
		Scr_AddConstString( scr_const.allies );
		break;
	case TEAM_SPECTATOR:
		Scr_AddConstString( scr_const.spectator );
		break;
	default:
		Scr_AddConstString( scr_const.none );
		break;
	}
}

static void ClientScr_SetArchiveTime( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	client->sess.archiveTime = (int)( Scr_GetFloat( 0 ) * 1000.0f );
}

static void ClientScr_GetArchiveTime( gclient_t *client, gclient_t *self, const client_fields_t *field ) {
	Scr_AddFloat( client->sess.archiveTime * 0.001f );
}

const client_fields_t clientFields[] = {
	{ "name",               CFOFS( sess.cs.name ),                     F_CSTRING,      ClientScr_ReadOnly,             NULL },
	{ "sessionteam",        0,                                      F_STRING,       ClientScr_SetSessionTeam,       ClientScr_GetSessionTeam },
	{ "sessionsquad",       0,                                      F_STRING,       ClientScr_SetSessionSquad,      ClientScr_GetSessionSquad },
	{ "sessionstate",       0,                                      F_STRING,       ClientScr_SetSessionState,      ClientScr_GetSessionState },
	{ "maxhealth",          CFOFS( sess.maxHealth ),                F_INT,          ClientScr_SetMaxHealth,         NULL },
	{ "maxspeed",           CFOFS( sess.maxSpeed ),                 F_INT,          ClientScr_SetMaxSpeed,          NULL },
	{ "handicap",           CFOFS( sess.handicap ),                 F_INT,          ClientScr_ReadOnly,             NULL },
	{ "score",              CFOFS( sess.score ),                    F_INT,          ClientScr_SetScore,             NULL },
	{ "deaths",             CFOFS( sess.deaths ),                   F_INT,          NULL,                           NULL },
	{ "statusicon",         0,                                      F_STRING,       ClientScr_SetStatusIcon,        ClientScr_GetStatusIcon },
	{ "headicon",           0,                                      F_STRING,       ClientScr_SetHeadIcon,          ClientScr_GetHeadIcon },
	{ "headiconteam",       0,                                      F_STRING,       ClientScr_SetHeadIconTeam,      ClientScr_GetHeadIconTeam },
	{ "spectatorclient",    CFOFS( sess.forceSpectatorClient ),     F_INT,          ClientScr_SetSpectatorClient,   NULL },
	{ "archivetime",        CFOFS( sess.archiveTime ),              F_FLOAT,        ClientScr_SetArchiveTime,       ClientScr_GetArchiveTime },
	{ "pers",               CFOFS( sess.scriptPersId ),                     F_OBJECT,       ClientScr_ReadOnly,             NULL },

	{ NULL, 0, F_INT, NULL, NULL }
};

void GScr_AddFieldsForClient( unsigned short classnum ) {
	const client_fields_t *f;

	for ( f = clientFields ; f->name ; f++ ) {
		switch ( f->type ) {
		case F_INT:
		case F_FLOAT:
		case F_CSTRING:
		case F_STRING:
		case F_VECTOR:
		case F_ENTITY:
		case F_OBJECT:
			Scr_AddClassField( classnum, f->name, ( f - clientFields ) | CLIENT_FIELD_MASK );
			break;
		default:
			break;
		}
	}
}

void Scr_SetClientField( gclient_t *client, unsigned int fieldnum ) {
	const client_fields_t *f;

	f = &clientFields[fieldnum];
	if ( f->setter ) {
		f->setter( client, client, f );
		return;
	}

	Scr_SetGenericField( client, f->type, f->ofs );
}

void Scr_GetClientField( gclient_t *client, unsigned int fieldnum ) {
	const client_fields_t *f;

	f = &clientFields[fieldnum];
	if ( f->getter ) {
		f->getter( client, client, f );
		return;
	}

	Scr_GetGenericField( client, f->type, f->ofs );
}
