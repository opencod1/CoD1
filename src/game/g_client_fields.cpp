// g_client_fields.cpp -- the script fields of a player

#include "g_local.h"

/*
=======================================================================

  script fields of a player

=======================================================================
*/

const client_fields_t clientFields[] = {
	{ NULL, 0, F_INT, NULL, NULL }
};

void GScr_AddFieldsForClient( unsigned short classnum ) {
}

void Scr_SetClientField( gclient_t *client, int fieldnum ) {
	const client_fields_t *f;

	f = &clientFields[fieldnum];
	if ( f->setter ) {
		f->setter( client, client, f );
		return;
	}

	Scr_SetGenericField( client, f->type, f->ofs );
}

void Scr_GetClientField( gclient_t *client, int fieldnum ) {
	const client_fields_t *f;

	f = &clientFields[fieldnum];
	if ( f->getter ) {
		f->getter( client, client, f );
		return;
	}

	Scr_GetGenericField( client, f->type, f->ofs );
}
