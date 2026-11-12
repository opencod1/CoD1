/*****************************************************************************
 * name:		l_memory.h
 *
 * desc:		memory management
 *
 *
 *****************************************************************************/

#ifndef __L_MEMORY_H__
#define __L_MEMORY_H__

void *GetMemory( unsigned long size );
void *GetClearedMemory( unsigned long size );
void *GetHunkMemory( unsigned long size );
void *GetClearedHunkMemory( unsigned long size );
void FreeMemory( void *ptr );

#endif /* __L_MEMORY_H__ */
