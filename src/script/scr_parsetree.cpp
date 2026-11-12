extern "C" {
#include "../qcommon/qcommon.h"
}
#include "scr_local.h"


sval_u node1_( int type ) {
	sval_u result;

	result.type = type;
	return result;
}

sval_u node_pos( unsigned int sourcePos ) {
	sval_u result;

	result.sourcePosValue = sourcePos;
	return result;
}

sval_u node0( int type ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 4 );

	node[0].type = type;
	result.node = node;
	return result;
}

sval_u node1( int type, sval_u a ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 8 );

	node[0].type = type;
	node[1] = a;
	result.node = node;
	return result;
}

sval_u node2( int type, sval_u a, sval_u b ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 12 );

	node[0].type = type;
	node[1] = a;
	node[2] = b;
	result.node = node;
	return result;
}

sval_u node2_( sval_u a, sval_u b ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 8 );

	node[0] = a;
	node[1] = b;
	result.node = node;
	return result;
}

sval_u node3( int type, sval_u a, sval_u b, sval_u c ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 16 );

	node[0].type = type;
	node[1] = a;
	node[2] = b;
	node[3] = c;
	result.node = node;
	return result;
}

sval_u node3_( sval_u a, sval_u b, sval_u c ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 12 );

	node[0] = a;
	node[1] = b;
	node[2] = c;
	result.node = node;
	return result;
}

sval_u node4( int type, sval_u a, sval_u b, sval_u c, sval_u d ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 20 );

	node[0].type = type;
	node[1] = a;
	node[2] = b;
	node[3] = c;
	node[4] = d;
	result.node = node;
	return result;
}

sval_u node4_( sval_u a, sval_u b, sval_u c, sval_u d ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 16 );

	node[0] = a;
	node[1] = b;
	node[2] = c;
	node[3] = d;
	result.node = node;
	return result;
}

sval_u node5( int type, sval_u a, sval_u b, sval_u c, sval_u d, sval_u e ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 24 );

	node[0].type = type;
	node[1] = a;
	node[2] = b;
	node[3] = c;
	node[4] = d;
	node[5] = e;
	result.node = node;
	return result;
}

sval_u node6( int type, sval_u a, sval_u b, sval_u c, sval_u d, sval_u e, sval_u f ) {
	sval_u  result;
	sval_u *node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 28 );

	node[0].type = type;
	node[1] = a;
	node[2] = b;
	node[3] = c;
	node[4] = d;
	node[5] = e;
	node[6] = f;
	result.node = node;
	return result;
}

sval_u linked_list_end( sval_u a ) {
	sval_u *cell;
	sval_u *list;
	sval_u  result;

	cell = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 8 );
	cell[0] = a;
	cell[1].node = NULL;

	list = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 8 );
	list[0].node = cell;
	list[1].node = cell;
	result.node = list;
	return result;
}

sval_u prepend_node( sval_u val1, sval_u val2 ) {
	sval_u *node;

	node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 8 );
	node[0] = val1;
	node[1] = val2.node[0];
	val2.node[0].node = node;
	return val2;
}

sval_u append_node( sval_u val1, sval_u val2 ) {
	sval_u *node;

	node = (sval_u *)Hunk_AllocateTempMemoryHighInternal( 8 );
	node[0] = val2;
	node[1].node = NULL;
	val1.node[1].node[1].node = node;
	val1.node[1].node = node;
	return val1;
}

sval_u append_list( sval_u val1, sval_u val2 ) {
	val1.node[1].node[1] = val2.node[0];
	val1.node[1] = val2.node[1];
	return val1;
}
