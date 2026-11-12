#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif


char CFxArchive::ReadByte()
{
	char value;

	ReadData( (byte *)&value, 1 );
	return value;
}

short CFxArchive::ReadShort()
{
	short value;

	ReadData( (byte *)&value, 2 );
	return value;
}

void CFxArchive::WriteByte( char value )
{
	WriteData( (byte *)&value, 1 );
}

void CFxArchive::WriteShort( int value )
{
	WriteData( (byte *)&value, 2 );
}

CFxArchive *CFxArchive__ctor( CFxArchive *ar )
{
	ar->buffer         = NULL;
	ar->size           = 0;
	ar->pos            = 0;
	ar->reading        = 0;
	ar->writing        = 0;
	ar->bytesProcessed = 0;
	ar->rleMarker      = 0;
	ar->rleState       = 0;
	ar->rleCount       = 0;
	return ar;
}

int CFxArchive::BeginReading( unsigned char *buffer, int size )
{
	this->buffer   = buffer;
	this->size     = size;
	pos            = 0;
	reading        = 1;
	writing        = 0;
	bytesProcessed = 0;
	rleMarker      = 0;
	rleState       = 0;
	rleCount       = 0;
	memset(table, 0, sizeof(table));
	return 0;
}

CFxArchive * CFxArchive::BeginWriting( unsigned char *buffer, int size )
{
	this->buffer   = buffer;
	this->size     = size;
	pos            = 0;
	reading        = 0;
	writing        = 1;
	bytesProcessed = 0;
	rleMarker      = 0;
	rleState       = 0;
	rleCount       = 0;
	return this;
}

CFxArchive * CFxArchive::MapEffectID( int index, int value )
{
	table[index] = value;
	return this;
}

int CFxArchive::ReadEffectID()
{
	short    index;

	ReadData( (byte *)&index, 2 );
	return table[index];
}

int CFxArchive::ReadShader()
{
	int             len;
	byte nameLen;
	byte           name[64];

	ReadData( &nameLen, 1 );
	if ( !nameLen || nameLen >= MAX_QPATH )
		return 0;
	len = nameLen;
	ReadData( name, nameLen );
	name[len] = 0;
	return re_RegisterShader(name, 9);
}

DObj * CFxArchive::ReadModel()
{
	int             len;
	byte nameLen;
	char            name[64];

	ReadData( &nameLen, 1 );
	if ( !nameLen || nameLen >= MAX_QPATH )
		return 0;
	len = nameLen;
	ReadData( (byte *)name, nameLen );
	name[len] = 0;
	return CFxModel::Register(name);
}

/* RLE decoder for CFxArchive::WriteData's stream: rleState literals, then
 * rleCount zeros, then the next tag. */
void CFxArchive::ReadData( void *buf, int count )
{
	byte          *dst = (byte *)buf;
	unsigned char  tag;

	bytesProcessed += count;
	while ( 1 )
	{
		while ( rleState )
		{
			rleState--;
			count--;
			if ( pos >= size )
				Com_Error(ERR_DROP, "\x15Loading FX system state: read past the end of the buffer\n");
			*dst++ = buffer[pos];
			pos++;
			if ( !count )
				return;
		}
		while ( rleCount && count )
		{
			rleCount--;
			count--;
			*dst++ = 0;
			if ( !count )
				return;
		}
		if ( pos >= size )
			Com_Error(ERR_DROP, "\x15Loading FX system state: read past the end of the buffer\n");
		tag = buffer[pos];
		pos++;
		switch ( tag & 0xC0 )
		{
		case 0x00:
			rleState = 1;
			rleCount = (tag & 0x3F) + 1;
			break;
		case 0x40:
			rleState = 2;
			rleCount = (tag & 0x3F) + 1;
			break;
		case 0x80:
			rleState = 4;
			rleCount = (tag & 0x3F) + 1;
			break;
		default:
			rleState = (tag & 0x3F) + 1;
			rleCount = 0;
			break;
		}
	}
}

void CFxArchive::WriteEffectID( int effectIndex )
{
	int value;

	value = effectIndex;
	WriteData( (byte *)&value, 2 );
}

void CFxArchive::WriteShader( int shader )
{
	char *name;
	int   len;
	byte lenByte[4];

	name = (char *)re_GetShaderName(shader);
	if ( !name )
		name = "";
	len = strlen(name);
	lenByte[0] = len;
	WriteData( lenByte, 1 );
	if ( len )
		WriteData( (byte *)name, len );
}

void CFxArchive::WriteModel( DObj *model )
{
	char *name;
	int   len;
	byte lenByte[4];

	name = CFxModel::NameForDObj( model );
	if ( !name )
		name = "";
	len = strlen(name);
	lenByte[0] = len;
	WriteData( lenByte, 1 );
	if ( len )
		WriteData( (byte *)name, len );
}

/* RLE encoder: a 0xC0|n tag opens n+1 literals; a 0x00/0x40/0x80|n tag
 * holds 1/2/4 literals followed by n+1 zeros. */
void CFxArchive::WriteData( const void *buf, int count )
{
	const byte     *data = (const byte *)buf;
	int            i;
	unsigned char  tag;
	unsigned char  run;

	bytesProcessed += count;
	if ( rleMarker == pos )
	{
		buffer[rleMarker] = 0xC0;
		buffer[pos + 1] = *data++;
		pos += 2;
		count--;
	}
	if ( pos + count > size )
		Com_Error(ERR_DROP, "\x15Saving FX system state: out of memory (%i bytes exceeded on writing %i byte(s))\n", size, count);
	for ( i = 0; i < count; )
	{
		switch ( buffer[rleMarker] & 0xC0 )
		{
		case 0x00:
		case 0x40:
		case 0x80:
			/* zero run: absorb zeros until a literal or a full run */
			if ( i >= count )
				return;
			do
			{
				if ( data[i] )
					goto newLiteral;
				if ( (buffer[rleMarker] & 0x3F) == 0x3F )
					goto newLiteral;
				buffer[rleMarker]++;
			}
			while ( ++i < count );
			return;
		default:
			/* literal run */
			if ( i >= count )
				return;
			do
			{
				tag = buffer[rleMarker];
				run = tag & 0x3F;
				if ( run == 0 )
				{
					if ( !data[i] )
					{
						buffer[rleMarker] = 0x00;
						i++;
						goto next;
					}
				}
				else if ( run == 1 )
				{
					if ( !data[i] )
					{
						buffer[rleMarker] = 0x40;
						i++;
						goto next;
					}
				}
				else if ( run == 3 )
				{
					if ( !data[i] )
					{
						buffer[rleMarker] = 0x80;
						i++;
						goto next;
					}
				}
				else if ( run == 0x3F )
				{
					rleMarker = pos;
					buffer[pos] = 0xC0;
					buffer[pos + 1] = data[i];
					pos += 2;
					i++;
					continue;
				}
				else if ( run > 5 && !data[i] && !buffer[pos - 2] && !buffer[pos - 1] )
				{
					/* the last two literals were zeros too: move them into a 0x00 run */
					buffer[rleMarker] -= 3;
					buffer[pos - 2] = buffer[pos - 3];
					buffer[pos - 3] = 2;
					rleMarker = pos - 3;
					pos--;
					i++;
					goto next;
				}
				buffer[rleMarker] = tag + 1;
				buffer[pos] = data[i];
				pos++;
				i++;
			}
			while ( i < count );
			return;
		}
newLiteral:
		rleMarker = pos;
		buffer[pos] = 0xC0;
		buffer[pos + 1] = data[i];
		pos += 2;
		i++;
next:
		;
	}
}

void CFxArchive::ArchiveData( void *data, int count )
{
	if ( reading )
		ReadData( data, count );
	else
		WriteData( data, count );
}

void CFxArchive::ArchiveEffectID( int *value )
{
	short    idx;

	if ( reading )
	{
		ReadData( (byte *)&idx, 2 );
		*value = table[idx];
	}
	else
	{
		idx = *value;
		WriteData( (byte *)&idx, 2 );
	}
}

void CFxArchive::ArchiveShader( int *value )
{
	if ( reading )
		*value = ReadShader();
	else
		WriteShader( *value );
}

void CFxArchive::ArchiveModel( DObj **value )
{
	if ( reading )
		*value = ReadModel();
	else
		WriteModel( *value );
}
