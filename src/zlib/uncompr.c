/* uncompr.c -- decompress a memory buffer (zlib 1.1.4) */

#include "../qcommon/qcommon.h"
#include "zlib_types.h"

int uncompress(
        unsigned char *dest,
        unsigned long *destLen,
        const unsigned char *source,
        unsigned long sourceLen)
{
  z_stream stream;
  int err;

  stream.next_in = (unsigned char *)source;
  stream.avail_in = (unsigned int)sourceLen;
  stream.next_out = dest;
  stream.avail_out = (unsigned int)*destLen;
  stream.zalloc = 0;
  stream.zfree = 0;

  err = inflateInit2_(&stream, MAX_WBITS, ZLIB_VERSION, sizeof(stream));
  if ( err != Z_OK )
    return err;

  err = inflate(&stream, Z_FINISH);
  if ( err != Z_STREAM_END )
  {
    inflateEnd(&stream);
    return err == Z_OK ? Z_BUF_ERROR : err;
  }
  *destLen = stream.total_out;

  err = inflateEnd(&stream);
  return err;
}
