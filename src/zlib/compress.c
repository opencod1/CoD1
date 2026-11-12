/* compress.c -- compress a memory buffer (zlib 1.1.4) */

#include "../qcommon/qcommon.h"
#include "zlib_types.h"

unsigned int compress2(int source, int dest, int sourceLen, int *destLen, unsigned int level)
{
  z_stream     stream;
  unsigned int result;
  int          ret;

  stream.next_in   = (Byte *)source;
  stream.avail_in  = (uInt)sourceLen;
  stream.next_out  = (Byte *)dest;
  stream.avail_out = (uInt)*destLen;
  stream.zalloc = NULL; stream.zfree = NULL; stream.opaque = NULL;

  result = deflateInit2_( &stream, level, Z_DEFLATED, 15, 8, 0, "1.1.4", sizeof( z_stream ) );   /* deflateInit(&stream, level) */
  if ( result ) return result;
  ret = deflate( &stream, Z_FINISH );
  if ( ret != Z_STREAM_END ) { deflateEnd( &stream ); return ret == Z_OK ? Z_BUF_ERROR : ret; }
  *destLen = stream.total_out;
  return deflateEnd( &stream );
}

unsigned int compress(int *destLen, int dest, int sourceLen, int source)
{
  return compress2(source, dest, sourceLen, destLen, 0xFFFFFFFF);
}
