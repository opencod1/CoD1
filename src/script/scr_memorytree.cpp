#include "scr_local.h"

#pragma bss_seg(push, ".bss$mt0")
extern "C" {
MemoryNode   nodes[SCR_MT_BLOCK_COUNT];
}
#pragma bss_seg(pop)

unsigned short  head[SCR_MT_BUCKET_COUNT];

extern "C" {
int             g_totalAllocBuckets;
}
int             g_totalAlloc;

const char     *mt_hunkstart;
const char     *mt_hunkend;
int             mt_hunklen;

/* the arena base */
extern "C" {
int             mt_buffer;
}

/* MT_InitBits fills these once */
static unsigned char    numBits[SCR_MT_LOOKUP_COUNT];
static unsigned char    leftBits[SCR_MT_LOOKUP_COUNT];
#pragma bss_seg(push, ".bss$mt1")
static unsigned char    logBits[SCR_MT_LOOKUP_COUNT];
#pragma bss_seg(pop)

static void MT_InitBits( void ) {
	int             value;
	int             bits;
	int             count;

	for ( value = 0; value < SCR_MT_LOOKUP_COUNT; value++ ) {
		count = 0;
		for ( bits = value; bits; bits >>= 1 ) {
			if ( bits & 1 ) {
				count++;
			}
		}
		numBits[value] = count;

		count = 8;
		while ( ( ( ( 1 << count ) - 1 ) & value ) != 0 ) {
			count--;
		}
		leftBits[value] = count;

		count = 0;
		for ( bits = value; bits; bits >>= 1 ) {
			count++;
		}
		logBits[value] = count;
	}
}

static int MT_GetScore( int blockIndex ) {
	int distance;
	int lowByte;
	int highByte;
	int score;
	int trailingZeros;

	distance = SCR_MT_BLOCK_COUNT - blockIndex;
	lowByte  = (unsigned char)distance;
	highByte = ( distance >> 8 ) & 0xFF;

	score = distance - numBits[highByte] - numBits[lowByte];

	trailingZeros = leftBits[lowByte];
	if ( lowByte == 0 ) {
		trailingZeros += leftBits[highByte];
	}

	return score + ( 1 << trailingZeros );
}

static int MT_GetSubTreeSize( int blockIndex ) {
	if ( blockIndex == 0 ) {
		return 0;
	}
	return MT_GetSubTreeSize( nodes[blockIndex].right )
		 + MT_GetSubTreeSize( nodes[blockIndex].left )
		 + 1;
}

void MT_DumpTree( void ) {
	int bucket;
	int nodes;

	Com_Printf( "********************************\n" );
	for ( bucket = 0; bucket <= SCR_MT_MAX_BUCKET; bucket++ ) {
		nodes = MT_GetSubTreeSize( head[bucket] );
		Com_Printf( "%d subtree has %d * %d = %d free buckets\n",
					bucket, nodes, 1 << bucket, nodes * ( 1 << bucket ) );
	}
	Com_Printf( "********************************\n" );
	Com_Printf( "********************************\n" );
	Com_Printf( "total memory alloc buckets: %d (%d instances)\n",
				g_totalAllocBuckets, g_totalAlloc );
	Com_Printf( "total memory free buckets: %d\n",
				0xFFFF - g_totalAllocBuckets );
	Com_Printf( "********************************\n" );
}

int Scr_GetStringUsage( void ) {
	return g_totalAllocBuckets;
}

static void MT_Error( const char *caller, int size ) {
	MT_DumpTree();
	Scr_TerminalError( va( "%s: failed allocation of %d bytes for script usage", caller, size ) );
}

static int MT_GetSize( int size ) {
	int blocks;

	if ( size < SCR_MT_MAX_ALLOC_SIZE ) {
		blocks = ( size + SCR_MT_BLOCK_SIZE - 1 ) / SCR_MT_BLOCK_SIZE - 1;
		if ( blocks <= 255 ) {
			return logBits[blocks];
		}
		return logBits[blocks >> 8] + 8;
	}
	MT_Error( "MT_GetSize: max allocation exceeded", size );
	return 0;
}

static void MT_AddMemoryNode( int blockIndex, int bucket ) {
	unsigned short *link;
	int             current;
	int             blockKey;
	int             centre;
	int             span;

	link = &head[bucket];
	current = *link;

	if ( current != 0 ) {
		blockKey = MT_GetScore( blockIndex );
		centre = 0;
		span = SCR_MT_BLOCK_COUNT;

		do {
			if ( MT_GetScore( current ) < blockKey ) {
				for ( ;; ) {
					*link = (unsigned short)blockIndex;
					nodes[blockIndex] = nodes[current];

					if ( current == 0 ) {
						return;
					}

					span >>= 1;
					if ( current < centre ) {
						link = &nodes[blockIndex].left;
						centre -= span;
					} else {
						link = &nodes[blockIndex].right;
						centre += span;
					}
					blockIndex = current;
					current = *link;
				}
			}

			span >>= 1;
			if ( blockIndex < centre ) {
				link = &nodes[current].left;
				centre -= span;
			} else {
				link = &nodes[current].right;
				centre += span;
			}
			current = *link;
		} while ( current != 0 );
	}

	*link = (unsigned short)blockIndex;
	nodes[blockIndex].left = 0;
	nodes[blockIndex].right = 0;
}

static bool MT_RemoveMemoryNode( int blockIndex, int bucket ) {
	unsigned short *link;
	int             current;
	int             next;
	int             centre;
	int             span;
	int             leftScore;
	int             rightScore;
	MemoryNode    replacement;
	MemoryNode    moved;

	centre = 0;
	span = SCR_MT_BLOCK_COUNT;
	link = &head[bucket];

	for ( ;; ) {
		current = *link;
		if ( current == 0 ) {
			return qfalse;
		}
		if ( blockIndex == current ) {
			break;
		}
		if ( blockIndex == centre ) {
			return qfalse;
		}

		span >>= 1;
		if ( blockIndex < centre ) {
			link = &nodes[current].left;
			centre -= span;
		} else {
			link = &nodes[current].right;
			centre += span;
		}
	}

	replacement = nodes[blockIndex];
	for ( ;; ) {
		if ( replacement.left == 0 ) {
			next = replacement.right;
			*link = (unsigned short)next;
			if ( next == 0 ) {
				return qtrue;
			}
			link = &nodes[next].right;
		} else if ( replacement.right == 0 ) {
			next = replacement.left;
			*link = (unsigned short)next;
			link = &nodes[next].left;
		} else {
			leftScore = MT_GetScore( replacement.left );
			rightScore = MT_GetScore( replacement.right );
			if ( leftScore < rightScore ) {
				next = replacement.right;
				*link = (unsigned short)next;
				link = &nodes[next].right;
			} else {
				next = replacement.left;
				*link = (unsigned short)next;
				link = &nodes[next].left;
			}
		}

		moved = replacement;
		replacement = nodes[next];
		nodes[next] = moved;
	}
}

static void MT_RemoveHeadMemoryNode( int bucket ) {
	unsigned short *link;
	int             next;
	int             leftScore;
	int             rightScore;
	MemoryNode    replacement;
	MemoryNode    moved;

	link = &head[bucket];
	replacement = nodes[*link];

	for ( ;; ) {
		if ( replacement.left == 0 ) {
			next = replacement.right;
			*link = (unsigned short)next;
			if ( next == 0 ) {
				return;
			}
			link = &nodes[next].right;
		} else if ( replacement.right == 0 ) {
			next = replacement.left;
			*link = (unsigned short)next;
			link = &nodes[next].left;
		} else {
			leftScore = MT_GetScore( replacement.left );
			rightScore = MT_GetScore( replacement.right );
			if ( leftScore < rightScore ) {
				next = replacement.right;
				*link = (unsigned short)next;
				link = &nodes[next].right;
			} else {
				next = replacement.left;
				*link = (unsigned short)next;
				link = &nodes[next].left;
			}
		}

		moved = replacement;
		replacement = nodes[next];
		nodes[next] = moved;
	}
}

void MT_Init( void ) {
	int bucket;

	mt_buffer = (int)nodes;

	MT_InitBits();

	for ( bucket = 0; bucket < SCR_MT_BUCKET_COUNT; bucket++ ) {
		head[bucket] = 0;
	}

	nodes[0].left = 0;
	nodes[0].right = 0;

	mt_hunkstart = (const char *)&nodes[SCR_MT_BLOCK_COUNT];
	mt_hunkend = (const char *)&nodes[SCR_MT_BLOCK_COUNT];
	mt_hunklen = 0;

	for ( bucket = 0; bucket < SCR_MT_MAX_BUCKET; bucket++ ) {
		MT_AddMemoryNode( 1 << bucket, bucket );
	}

	g_totalAlloc = 0;
	g_totalAllocBuckets = 0;
}

unsigned short MT_AllocIndex( int size, int type ) {
	int             wanted;
	int             bucket;
	int             blockIndex;

	(void)type;

	wanted = MT_GetSize( size );

	for ( bucket = wanted; bucket <= SCR_MT_MAX_BUCKET; bucket++ ) {
		blockIndex = head[bucket];
		if ( blockIndex ) {
			MT_RemoveHeadMemoryNode( bucket );

			while ( bucket != wanted ) {
				bucket--;
				MT_AddMemoryNode( blockIndex + ( 1 << bucket ), bucket );
			}

			g_totalAlloc++;
			g_totalAllocBuckets += 1 << wanted;

			return (unsigned short)blockIndex;
		}
	}

	MT_Error( "MT_AllocIndex", size );
	return 0;
}

void MT_FreeIndex( unsigned short blockIndex, unsigned int size ) {
	int bucket;
	int bucketSize;

	bucket = MT_GetSize( (int)size );

	g_totalAlloc--;
	g_totalAllocBuckets -= 1 << bucket;

	bucketSize = 1 << bucket;
	while ( bucket != SCR_MT_MAX_BUCKET ) {
		if ( !MT_RemoveMemoryNode( blockIndex ^ bucketSize, bucket ) ) {
			break;
		}
		blockIndex = (unsigned short)( blockIndex & ~bucketSize );
		bucket++;
		bucketSize = 1 << bucket;
	}

	MT_AddMemoryNode( blockIndex, bucket );
}

void *MT_Alloc( int size, int type ) {
	return &nodes[MT_AllocIndex( size, type )];
}

void MT_Free( void *p, unsigned int size ) {
	MT_FreeIndex( (unsigned short)( (MemoryNode *)p - nodes ), size );
}

qboolean MT_Realloc( int oldSize, int newSize ) {
	return MT_GetSize( oldSize ) == MT_GetSize( newSize ) ? qtrue : qfalse;
}
