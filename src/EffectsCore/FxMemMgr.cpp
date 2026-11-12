#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif

/* The arena's manager: its constructor marks every block of the arena
 * unclaimed. */
struct FxMemMgr
{
	FxMemMgr();
};


/* The arena: 64 blocks of 32768. */
unsigned char   fxMemBlocks[0x200000];
FxMemMgr        theFxMemMgr;
int             fxMemHighWaterBytes;

void FxMem_Init( void )
{
	unsigned int off;

	for ( off = 0; off < FX_ARENA_SIZE; off += FX_BLOCK_SIZE )
		( (FxMemBlock *)( fxMemBlocks + off ) )->freeCount = -1;
}


FxMemMgr::FxMemMgr()
{
	FxMem_Init();
}


FxMemBlock *FxMem_ClaimBlock( FxMemBlock *prev, int count, unsigned long elemSize )
{
	FxMemBlock *block;
	unsigned int   off;
	int            i;

	block = (FxMemBlock *)fxMemBlocks;
	for ( off = 0; off < FX_ARENA_SIZE; off += FX_BLOCK_SIZE, block++ )
	{
		if ( ( (FxMemBlock *)( fxMemBlocks + off ) )->freeCount < 0 )
			goto found;
	}
	Com_DPrintf( "^1Out of effects memory!\n" );
	return 0;

found:
	if ( fxMemHighWaterBytes < (int)( off + FX_BLOCK_SIZE ) )
		fxMemHighWaterBytes = off + FX_BLOCK_SIZE;

	/* thread the free list through the slab: element i points at element i + 1 */
	block->freeCount = count;
	for ( i = 0; i < count - 1; i++ )
		*(void **)( block->storage + i * elemSize ) = block->storage + ( i + 1 ) * elemSize;
	*(void **)( block->storage + i * elemSize ) = 0;
	block->freeList = block;
	if ( prev )
		prev->prev = block;
	block->next = prev;
	block->prev = 0;
	return block;
}

void FxMem_UnlinkBlock( FxMemBlock *block )
{
	if ( block->prev )
		block->prev->next = block->next;
	if ( block->next )
		block->next->prev = block->prev;
	block->prev = 0;
	block->next = 0;
}

/*
====================
FxMem_ReleaseBlock

Unlinks the block and marks it unclaimed.
====================
*/
void FxMem_ReleaseBlock( FxMemBlock *block )
{
	if ( block->prev )
		block->prev->next = block->next;
	if ( block->next )
		block->next->prev = block->prev;
	block->prev = NULL;
	block->next = NULL;
	block->freeCount = -1;
}

void FxMem_FreeElem( char *element )
{
	FxMemBlock *block;

	/* push the element back on its block's free list */
	block = (FxMemBlock *)( (char *)&fxMemBlocks + ( ( element - (char *)&fxMemBlocks ) & 0xFFFF8000 ) );
	*(void **)element = block->freeList;
	block->freeList = element;
	++block->freeCount;
}
