#include "scr_local.h"

int currentPos;


void TempMemoryReset( void ) {
	currentPos = 0;
}

/*
=================
TempMalloc

Grow the block by len bytes and return the new space.
=================
*/
void *TempMalloc( int len ) {
	int   newPos;
	char *result;

	newPos = currentPos + len;
	result = (char *)Hunk_ReallocateTempMemory( currentPos + len ) + currentPos;
	currentPos = newPos;
	return result;
}

void TempMemorySetPos( void *pos ) {
	currentPos -= (char *)TempMalloc( 0 ) - (char *)pos;
	Hunk_ReallocateTempMemory( currentPos );
}
