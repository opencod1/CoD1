#include "scr_local.h"
#include <malloc.h>

HashEntry     hashTable[SCR_STRING_HASH_SLOT_COUNT];

HashEntry    *g_nextFreeEntry;


RefString *GetRefString( unsigned short handle ) {
	return (RefString *)( (MemoryNode *)mt_buffer + handle );
}

RefString *GetRefString( const char *text ) {
	return (RefString *)( text - SCR_STRING_ENTRY_HEADER_SIZE );
}

const char *SL_ConvertToString( unsigned short handle ) {
	return handle ? GetRefString( handle )->str : NULL;
}

unsigned short SL_ConvertFromString( const char *text ) {
	RefString *entry = GetRefString( text );

	return (unsigned short)( ( (const char *)entry - (const char *)mt_buffer )
							 / SCR_MT_BLOCK_SIZE );
}

static unsigned short GetHashCode( const char *text, unsigned int size ) {
	unsigned int hash;

	if ( size < SCR_STRING_HASH_SHORT_LIMIT ) {
		for ( hash = 0; size; size-- ) {
			hash = hash * SCR_STRING_HASH_MULTIPLIER + (unsigned int)(int)(signed char)*text++;
		}
		return (unsigned short)( hash % SCR_STRING_HASH_LINK_MASK + SCR_STRING_HASH_FIRST_SLOT );
	}

	return (unsigned short)( ( size >> 2 ) % SCR_STRING_HASH_LINK_MASK + SCR_STRING_HASH_FIRST_SLOT );
}

void SL_Init( void ) {
	unsigned short          previous;
	unsigned int            slot;
	HashEntry    *entry;

	MT_Init();

	hashTable[0].status_next = 0;
	previous = 0;
	for ( slot = SCR_STRING_HASH_FIRST_SLOT;
		  slot < SCR_STRING_HASH_SLOT_COUNT;
		  slot++ ) {
		entry = &hashTable[slot];
		entry->status_next = SCR_STRING_HASH_EMPTY;
		hashTable[previous].status_next =
			(unsigned short)( hashTable[previous].status_next | slot );
		entry->u.prev = previous;
		previous = (unsigned short)slot;
	}
	hashTable[0].u.prev = previous;
}

unsigned short SL_FindStringOfLen( const char *text, unsigned int size ) {
	unsigned short          hash;
	HashEntry    *head;
	HashEntry    *current;
	RefString       *entry;
	unsigned short          previousSlot;
	unsigned short          currentSlot;
	unsigned short          movedHandle;

	hash = GetHashCode( text, size );
	head = &hashTable[hash];

	if ( ( head->status_next & SCR_STRING_HASH_FLAGS_MASK )
		 == SCR_STRING_HASH_OCCUPIED ) {
		entry = GetRefString( head->u.str );
		if ( entry->byteLen == (unsigned char)size
			 && memcmp( entry->str, text, size ) == 0 ) {
			return head->u.str;
		}

		previousSlot = hash;
		currentSlot = (unsigned short)( head->status_next & SCR_STRING_HASH_LINK_MASK );
		current = &hashTable[currentSlot];
		while ( current != head ) {
			entry = GetRefString( current->u.str );
			if ( entry->byteLen == (unsigned char)size
				 && memcmp( entry->str, text, size ) == 0 ) {
				hashTable[previousSlot].status_next =
					(unsigned short)( ( current->status_next & SCR_STRING_HASH_LINK_MASK )
									  | ( hashTable[previousSlot].status_next
										  & SCR_STRING_HASH_FLAGS_MASK ) );
				current->status_next =
					(unsigned short)( ( head->status_next & SCR_STRING_HASH_LINK_MASK )
									  | ( current->status_next & SCR_STRING_HASH_FLAGS_MASK ) );
				head->status_next =
					(unsigned short)( currentSlot
									  | ( head->status_next & SCR_STRING_HASH_FLAGS_MASK ) );

				movedHandle = current->u.str;
				current->u.str = head->u.str;
				head->u.str = movedHandle;
				return movedHandle;
			}
			previousSlot = currentSlot;
			currentSlot = (unsigned short)( current->status_next & SCR_STRING_HASH_LINK_MASK );
			current = &hashTable[currentSlot];
		}
	}

	return 0;
}

unsigned short SL_FindString( const char *text ) {
	return SL_FindStringOfLen( text, (unsigned int)strlen( text ) + 1 );
}

unsigned short SL_FindLowercaseString( const char *text ) {
	unsigned int    size;
	char           *lowercase;
	int             i;

	size = (unsigned int)strlen( text ) + 1;
	lowercase = (char *)_alloca( size );

	for ( i = (int)size - 1; i >= 0; i-- ) {
		lowercase[i] = (char)tolower( text[i] );
	}

	return SL_FindStringOfLen( lowercase, size );
}

unsigned short SL_GetStringOfLen( const char *text, unsigned char user,
								  unsigned int size, int type ) {
	unsigned short          hash;
	HashEntry    *head;
	HashEntry    *current;
	HashEntry    *freeEntry;
	RefString       *entry;
	unsigned short          previousSlot;
	unsigned short          currentSlot;
	unsigned short          freeSlot;
	unsigned short          nextFree;
	unsigned short          movedHandle;

	hash = GetHashCode( text, size );
	head = &hashTable[hash];

	if ( ( head->status_next & SCR_STRING_HASH_FLAGS_MASK )
		 == SCR_STRING_HASH_OCCUPIED ) {
		entry = GetRefString( head->u.str );
		if ( entry->byteLen == (unsigned char)size
			 && memcmp( entry->str, text, size ) == 0 ) {
			if ( ( entry->user & user ) == 0 ) {
				entry->user = (unsigned char)( entry->user | user );
				entry->refCount++;
			}
			return head->u.str;
		}

		currentSlot = (unsigned short)( head->status_next & SCR_STRING_HASH_LINK_MASK );
		current = &hashTable[currentSlot];
		previousSlot = hash;
		while ( current != head ) {
			entry = GetRefString( current->u.str );
			if ( entry->byteLen == (unsigned char)size
				 && memcmp( entry->str, text, size ) == 0 ) {
				hashTable[previousSlot].status_next =
					(unsigned short)( ( current->status_next & SCR_STRING_HASH_LINK_MASK )
									  | ( hashTable[previousSlot].status_next
										  & SCR_STRING_HASH_FLAGS_MASK ) );
				current->status_next =
					(unsigned short)( ( head->status_next & SCR_STRING_HASH_LINK_MASK )
									  | ( current->status_next & SCR_STRING_HASH_FLAGS_MASK ) );
				head->status_next =
					(unsigned short)( currentSlot
									  | ( head->status_next & SCR_STRING_HASH_FLAGS_MASK ) );

				movedHandle = current->u.str;
				current->u.str = head->u.str;
				head->u.str = movedHandle;

				if ( ( entry->user & user ) == 0 ) {
					entry->user = (unsigned char)( entry->user | user );
					entry->refCount++;
				}
				return head->u.str;
			}
			previousSlot = currentSlot;
			currentSlot = (unsigned short)( current->status_next & SCR_STRING_HASH_LINK_MASK );
			current = &hashTable[currentSlot];
		}

		freeSlot = hashTable[0].status_next;
		if ( freeSlot == 0 ) {
			Scr_DumpScriptThreads();
			Com_Error( ERR_DROP, "\x15" "exceeded maximum number of script strings\n" );
		}
		/* pop the free list */
		freeEntry = &hashTable[freeSlot];
		nextFree = (unsigned short)( freeEntry->status_next & SCR_STRING_HASH_LINK_MASK );
		hashTable[0].status_next = nextFree;
		hashTable[nextFree].u.prev = 0;

		freeEntry->status_next =
			(unsigned short)( ( head->status_next & SCR_STRING_HASH_LINK_MASK )
							  | SCR_STRING_HASH_CHAINED );
		head->status_next =
			(unsigned short)( ( freeSlot & SCR_STRING_HASH_LINK_MASK )
							  | ( head->status_next & SCR_STRING_HASH_FLAGS_MASK ) );
		freeEntry->u.str = head->u.str;
	} else {
		if ( ( head->status_next & SCR_STRING_HASH_FLAGS_MASK ) == SCR_STRING_HASH_EMPTY ) {
			previousSlot = head->u.str;
			currentSlot = (unsigned short)( head->status_next & SCR_STRING_HASH_LINK_MASK );
			hashTable[previousSlot].status_next =
				(unsigned short)( currentSlot
								  | ( hashTable[previousSlot].status_next
									  & SCR_STRING_HASH_FLAGS_MASK ) );
			hashTable[currentSlot].u.prev = previousSlot;
		} else {
			currentSlot = (unsigned short)( head->status_next & SCR_STRING_HASH_LINK_MASK );
			previousSlot = currentSlot;
			while ( ( hashTable[previousSlot].status_next
					  & SCR_STRING_HASH_LINK_MASK ) != hash ) {
				previousSlot = (unsigned short)( hashTable[previousSlot].status_next
												 & SCR_STRING_HASH_LINK_MASK );
			}

			freeSlot = hashTable[0].status_next;
			if ( freeSlot == 0 ) {
				Scr_DumpScriptThreads();
				Com_Error( ERR_DROP, "\x15" "exceeded maximum number of script strings\n" );
			}
			freeEntry = &hashTable[freeSlot];
			nextFree = (unsigned short)( freeEntry->status_next & SCR_STRING_HASH_LINK_MASK );
			hashTable[0].status_next = nextFree;
			hashTable[nextFree].u.prev = 0;

			hashTable[previousSlot].status_next =
				(unsigned short)( freeSlot
								  | ( hashTable[previousSlot].status_next
									  & SCR_STRING_HASH_FLAGS_MASK ) );
			freeEntry->status_next = (unsigned short)( currentSlot | SCR_STRING_HASH_CHAINED );
			freeEntry->u.str = head->u.str;
		}
		head->status_next = (unsigned short)( hash | SCR_STRING_HASH_OCCUPIED );
	}

	head->u.str =
		MT_AllocIndex( (int)( size + SCR_STRING_ENTRY_HEADER_SIZE ), type );
	entry = GetRefString( head->u.str );
	Com_Memcpy( entry->str, text, size );
	entry->user = user;
	entry->refCount = 0;
	entry->byteLen = (unsigned char)size;

	return head->u.str;
}

unsigned short SL_GetString_( const char *text, unsigned char user, int type ) {
	return SL_GetStringOfLen( text, user, (unsigned int)strlen( text ) + 1, type );
}

unsigned short SL_GetString( const char *text, unsigned char user ) {
	return SL_GetString_( text, user, 6 );
}

unsigned short SL_GetLowercaseStringOfLen( const char *text, unsigned char user,
										   unsigned int size, int type ) {
	char   *lowercase;
	int     i;

	lowercase = (char *)_alloca( size );
	for ( i = (int)size - 1; i >= 0; i-- ) {
		lowercase[i] = (char)tolower( text[i] );
	}

	return SL_GetStringOfLen( lowercase, user, size, type );
}

unsigned short SL_GetLowercaseString_( const char *text, unsigned char user, int type ) {
	return SL_GetLowercaseStringOfLen( text, user,
									   (unsigned int)strlen( text ) + 1, type );
}

unsigned short SL_GetLowercaseString( const char *text, unsigned char user ) {
	return SL_GetLowercaseString_( text, user, 6 );
}

void SL_TransferRefToString( unsigned short handle, unsigned char usage ) {
	RefString *entry = GetRefString( handle );

	if ( entry->user & usage ) {
		entry->refCount--;
		return;
	}
	entry->user = (unsigned char)( entry->user | usage );
}

void SL_AddRefToString( unsigned short handle ) {
	GetRefString( handle )->refCount++;
}

void SL_FreeString( unsigned short handle, const char *text, unsigned int size ) {
	unsigned short          hash;
	HashEntry    *head;
	HashEntry    *replacement;
	unsigned short          replacementSlot;
	unsigned short          previousSlot;
	unsigned short          oldFreeHead;

	hash = GetHashCode( text, size );
	head = &hashTable[hash];

	MT_FreeIndex( handle, size + SCR_STRING_ENTRY_HEADER_SIZE );

	replacementSlot = (unsigned short)( head->status_next & SCR_STRING_HASH_LINK_MASK );
	replacement = &hashTable[replacementSlot];

	if ( head->u.str == handle ) {
		if ( replacement != head ) {
			head->status_next =
				(unsigned short)( ( replacement->status_next
									& SCR_STRING_HASH_LINK_MASK )
								  | SCR_STRING_HASH_OCCUPIED );
			head->u.str = replacement->u.str;
			g_nextFreeEntry = head;
		} else {
			/* already equal */
			replacement = head;
			replacementSlot = hash;
		}
	} else {
		previousSlot = hash;
		while ( replacement->u.str != handle ) {
			previousSlot = replacementSlot;
			replacementSlot = (unsigned short)( replacement->status_next
												& SCR_STRING_HASH_LINK_MASK );
			replacement = &hashTable[replacementSlot];
		}
		hashTable[previousSlot].status_next =
			(unsigned short)( ( replacement->status_next & SCR_STRING_HASH_LINK_MASK )
							  | ( hashTable[previousSlot].status_next
								  & SCR_STRING_HASH_FLAGS_MASK ) );
	}

	oldFreeHead = hashTable[0].status_next;
	replacement->status_next = hashTable[0].status_next;
	replacement->u.str = 0;
	hashTable[oldFreeHead].u.str = replacementSlot;
	hashTable[0].status_next = replacementSlot;
}

void SL_RemoveRefToString( unsigned short handle ) {
	RefString *entry = GetRefString( handle );

	if ( entry->refCount ) {
		entry->refCount--;
		return;
	}
	SL_FreeString( handle, entry->str, (unsigned int)strlen( entry->str ) + 1 );
}

void SL_RemoveRefToStringOfLen( unsigned short handle, unsigned int size ) {
	RefString *entry = GetRefString( handle );

	if ( entry->refCount ) {
		entry->refCount--;
		return;
	}
	SL_FreeString( handle, entry->str, size );
}

void Scr_SetString( unsigned short *slot, unsigned short value ) {
	if ( *slot ) {
		SL_RemoveRefToString( *slot );
	}
	if ( value ) {
		SL_AddRefToString( value );
	}
	*slot = value;
}

unsigned short Scr_AllocString( const char *text ) {
	return SL_GetString( text, SCR_STRING_USER_SCRIPT );
}

unsigned short SL_GetStringForFloat( float value ) {
	char text[SCR_STRING_FORMAT_BUFFER_SIZE];

	sprintf( text, "%g", (double)value );
	return SL_GetString_( text, 0, 14 );
}

unsigned short SL_GetStringForInt( int value ) {
	char text[SCR_STRING_FORMAT_BUFFER_SIZE];

	sprintf( text, "%i", value );
	return SL_GetString_( text, 0, 14 );
}

unsigned short SL_GetStringForVector( const float *v ) {
	char text[SCR_STRING_FORMAT_BUFFER_SIZE];

	sprintf( text, "(%.2f, %.2f, %.2f)", (double)v[0], (double)v[1], (double)v[2] );
	return SL_GetString_( text, 0, 14 );
}

void SL_ShutdownSystem( unsigned char usage ) {
	unsigned int            slot;
	HashEntry    *hashSlot;
	RefString       *entry;

	for ( slot = SCR_STRING_HASH_FIRST_SLOT;
		  slot < SCR_STRING_HASH_SLOT_COUNT;
		  slot++ ) {
		do {
			hashSlot = &hashTable[slot];
			if ( ( hashSlot->status_next & SCR_STRING_HASH_FLAGS_MASK )
				 == SCR_STRING_HASH_EMPTY ) {
				break;
			}

			entry = GetRefString( hashSlot->u.str );
			if ( ( entry->user & usage ) == 0 ) {
				break;
			}
			entry->user = (unsigned char)( entry->user & ~usage );

			g_nextFreeEntry = NULL;
			SL_RemoveRefToString( hashSlot->u.str );
		} while ( g_nextFreeEntry );
	}
}

void CreateCanonicalFilename( char *dest, const char *source, int maxLength ) {
	char ch;

	for ( ;; ) {
		do {
			do {
				ch = *source++;
			} while ( ch == '\\' );
		} while ( ch == '/' );

		while ( (unsigned char)ch >= ' ' ) {
			*dest++ = (char)tolower( ch );
			maxLength--;
			if ( maxLength == 0 ) {
				Com_Error( ERR_DROP,
						   "\x15" "Filename '%s' exceeds maximum length of %d",
						   source, maxLength );
			}
			if ( ch == '\\' ) {
				break;
			}

			ch = *source++;
			if ( ch == '/' ) {
				ch = '\\';
			}
		}

		if ( ch == '\0' ) {
			*dest = '\0';
			return;
		}
	}
}

unsigned short Scr_CreateCanonicalFilename( const char *filename ) {
	char canonical[SCR_STRING_CANONICAL_LIMIT];

	CreateCanonicalFilename( canonical, filename, SCR_STRING_CANONICAL_LIMIT );
	return SL_GetString_( canonical, 0, 7 );
}
