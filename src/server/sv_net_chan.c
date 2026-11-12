#include "server.h"

/*
=================
SV_Netchan_Transmit
=================
*/
void SV_Netchan_Transmit( client_t *client, msg_t *msg ) {
	MSG_WriteByte( msg, svc_EOF );
	Netchan_Transmit( &client->netchan, msg->cursize, msg->data );
}

/*
=================
Netchan_SV_Process
=================
*/
qboolean SV_Netchan_Process( client_t *client, msg_t *msg ) {
	return Netchan_Process( &client->netchan, msg );
}
