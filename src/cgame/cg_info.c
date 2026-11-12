// cg_info.c -- display information while data is being loading
// the register traps call CG_DrawInformation, so it guards against recursion

#include "cg_local.h"

static int cg_infoDrawTime;
int cg_drawingInformation;         // reject recursive calls

/*
====================
CG_DrawInformation

Keep the briefing up while the level loads, redrawn at most every 100 msec
====================
*/
void CG_DrawInformation( void ) {
	int time;

	if ( cg.infoScreenDone || cg_drawingInformation ) {
		return;     // we are in the world, no need to draw information
	}

	time = trap_Milliseconds();
	if ( cg_infoDrawTime <= time && cg_infoDrawTime > time - 100 ) {
		return;
	}
	cg_infoDrawTime = time;

	cg_drawingInformation++;
	trap_UI_Popup( "briefing" );
	trap_UpdateScreen();
	cg_drawingInformation--;
}
