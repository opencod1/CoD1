#include "../qcommon/qcommon.h"
#include "cl_vm.h"
#include "cl_local.h"

/*
=================
CL_Netchan_Transmit
=================
*/
void CL_Netchan_Transmit( netchan_t *chan, msg_t *msg ) {
	MSG_WriteByte( msg, clc_EOF );
	Netchan_Transmit( chan, msg->cursize, msg->data );
}

/*
=================
CL_Netchan_Process
=================
*/
qboolean CL_Netchan_Process( netchan_t *chan, msg_t *msg ) {
	return Netchan_Process( chan, msg );
}
