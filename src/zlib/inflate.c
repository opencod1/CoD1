/*
 * inflate.c -- zlib decompression (zlib 1.1.4)
 *
 * The game only inflates; the deflate side is unused.  Several functions take
 * their arguments in a different order from zlib's.
 */

#include "../qcommon/qcommon.h"
#include "zlib_types.h"

int inflateSync( z_streamp z );

/* inflateSync's `static const Byte mark[4]`, the 00 00 FF FF of an
 * empty stored block. */
static const unsigned char zlib_mark[4] = { 0x00, 0x00, 0xff, 0xff };

#undef NEEDBYTE
#undef NEXTBYTE

#undef GRABBITS
#undef UNGRAB

int inflateReset(z_streamp z)
{
  if (z == Z_NULL || z->state == Z_NULL)
    return Z_STREAM_ERROR;
  z->total_in = z->total_out = 0;
  z->msg = Z_NULL;
  z->state->mode = z->state->nowrap ? BLOCKS : METHOD;
  inflate_blocks_reset(Z_NULL, z, z->state->blocks);
  return Z_OK;
}

int inflateEnd(z_streamp z)
{
  if (z == Z_NULL || z->state == Z_NULL || z->zfree == Z_NULL)
    return Z_STREAM_ERROR;
  if (z->state->blocks != Z_NULL)
    inflate_blocks_free(z, z->state->blocks);
  ZFREE(z, z->state);
  z->state = Z_NULL;
  return Z_OK;
}

int inflateInit2_(z_streamp z, int w, const char *version, int stream_size)
{
  if (version == Z_NULL || version[0] != '1' ||   /* ZLIB_VERSION[0] */
      stream_size != sizeof(z_stream))
      return Z_VERSION_ERROR;

  /* initialize state */
  if (z == Z_NULL)
    return Z_STREAM_ERROR;
  z->msg = Z_NULL;
  if (z->zalloc == Z_NULL)
  {
    z->zalloc = (alloc_func)zcalloc;
    z->opaque = (voidpf)0;
  }
  if (z->zfree == Z_NULL) z->zfree = (free_func)zcfree;
  if ((z->state = (struct internal_state *)
       ZALLOC(z,1,sizeof(struct internal_state))) == Z_NULL)
    return Z_MEM_ERROR;
  z->state->blocks = Z_NULL;

  /* handle undocumented nowrap option (no zlib header or check) */
  z->state->nowrap = 0;
  if (w < 0)
  {
    w = - w;
    z->state->nowrap = 1;
  }

  /* set window size */
  if (w < 8 || w > 15)
  {
    inflateEnd(z);
    return Z_STREAM_ERROR;
  }
  z->state->wbits = (uInt)w;

  /* create inflate_blocks state */
  if ((z->state->blocks =
      inflate_blocks_new(z, z->state->nowrap ? Z_NULL : (check_func)adler32, (uInt)1 << w))
      == Z_NULL)
  {
    inflateEnd(z);
    return Z_MEM_ERROR;
  }

  /* reset state */
  inflateReset(z);
  return Z_OK;
}

/*
 * The arguments are (stream_size, z, version), not zlib's
 * (z, version, stream_size).
 */
int inflateInit_(int stream_size, z_streamp z, const char *version)
{
  return inflateInit2_(z, 15, version, stream_size);   /* DEF_WBITS */
}

#define PRESET_DICT 0x20 /* preset dictionary flag in zlib header (zutil.h) */
#define NEEDBYTE {if(z->avail_in==0)return r;r=f;}
#define NEXTBYTE (z->avail_in--,z->total_in++,*z->next_in++)

int inflate(z_streamp z, int f)
{
  int r;
  uInt b;

  if ( z == 0 || z->state == 0 || z->next_in == 0 )
    return Z_STREAM_ERROR;
  f = f == Z_FINISH ? Z_BUF_ERROR : Z_OK;
  r = Z_BUF_ERROR;
  while ( 1 ) switch ( z->state->mode )
  {
    case METHOD:
      NEEDBYTE
      if ( ((z->state->sub.method = NEXTBYTE) & 0xf) != Z_DEFLATED )
      {
        z->state->mode = IBAD;
        z->msg = (char*)"unknown compression method";
        z->state->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      if ( (z->state->sub.method >> 4) + 8 > z->state->wbits )
      {
        z->state->mode = IBAD;
        z->msg = (char*)"invalid window size";
        z->state->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      z->state->mode = FLAG;
    case FLAG:
      NEEDBYTE
      b = NEXTBYTE;
      if ( ((z->state->sub.method << 8) + b) % 31 )
      {
        z->state->mode = IBAD;
        z->msg = (char*)"incorrect header check";
        z->state->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      if ( !(b & PRESET_DICT) )
      {
        z->state->mode = BLOCKS;
        break;
      }
      z->state->mode = DICT4;
    case DICT4:
      NEEDBYTE
      z->state->sub.check.need = (uInt)NEXTBYTE << 24;
      z->state->mode = DICT3;
    case DICT3:
      NEEDBYTE
      z->state->sub.check.need += (uInt)NEXTBYTE << 16;
      z->state->mode = DICT2;
    case DICT2:
      NEEDBYTE
      z->state->sub.check.need += (uInt)NEXTBYTE << 8;
      z->state->mode = DICT1;
    case DICT1:
      NEEDBYTE
      z->state->sub.check.need += (uInt)NEXTBYTE;
      z->adler = z->state->sub.check.need;
      z->state->mode = DICT0;
      return Z_NEED_DICT;
    case DICT0:
      z->state->mode = IBAD;
      z->msg = (char*)"need dictionary";
      z->state->sub.marker = 0;         /* can try inflateSync */
      return Z_STREAM_ERROR;
    case BLOCKS:
      r = inflate_blocks(z->state->blocks, z, r);
      if ( r == Z_DATA_ERROR )
      {
        z->state->mode = IBAD;
        z->state->sub.marker = 0;       /* can try inflateSync */
        break;
      }
      if ( r == Z_OK )
        r = f;
      if ( r != Z_STREAM_END )
        return r;
      r = f;
      inflate_blocks_reset(&z->state->sub.check.was, z, z->state->blocks);
      if ( z->state->nowrap )
      {
        z->state->mode = IDONE;
        break;
      }
      z->state->mode = CHECK4;
    case CHECK4:
      NEEDBYTE
      z->state->sub.check.need = (uInt)NEXTBYTE << 24;
      z->state->mode = CHECK3;
    case CHECK3:
      NEEDBYTE
      z->state->sub.check.need += (uInt)NEXTBYTE << 16;
      z->state->mode = CHECK2;
    case CHECK2:
      NEEDBYTE
      z->state->sub.check.need += (uInt)NEXTBYTE << 8;
      z->state->mode = CHECK1;
    case CHECK1:
      NEEDBYTE
      z->state->sub.check.need += (uInt)NEXTBYTE;

      if ( z->state->sub.check.was != z->state->sub.check.need )
      {
        z->state->mode = IBAD;
        z->msg = (char*)"incorrect data check";
        z->state->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      z->state->mode = IDONE;
    case IDONE:                                     /* DONE */
      return Z_STREAM_END;
    case IBAD:                                     /* BAD */
      return Z_DATA_ERROR;
    default:
      return Z_STREAM_ERROR;
  }
}

int inflateSetDictionary(z_streamp z, Bytef *dictionary, uInt dictLength)
{
  uInt length = dictLength;

  if (z == Z_NULL || z->state == Z_NULL || z->state->mode != DICT0)
    return Z_STREAM_ERROR;

  if (adler32(1L, dictionary, dictLength) != z->adler) return Z_DATA_ERROR;
  z->adler = 1L;

  if (length >= ((uInt)1<<z->state->wbits))
  {
    length = (1<<z->state->wbits)-1;
    dictionary += dictLength - length;
  }
  inflate_set_dictionary(z->state->blocks, length, dictionary);
  z->state->mode = BLOCKS;
  return Z_OK;
}

/*
 * zlib 1.1.4 inflate.c inflateSync: skip input until the 00 00 FF FF of an
 * empty stored block (zlib_mark), then restart the decoder at BLOCKS with the
 * byte counters preserved across the reset.
 */
int inflateSync( z_streamp z )
{
	uInt  n;      /* number of bytes to look at */
	Bytef *p;     /* pointer to bytes */
	uInt  m;      /* number of marker bytes found in a row */
	uLong r, w;   /* temporaries to save total_in and total_out */

	/* set up */
	if ( z == Z_NULL || z->state == Z_NULL ) {
		return Z_STREAM_ERROR;
	}
	if ( z->state->mode != IBAD ) {         /* enter BAD, restart the search */
		z->state->mode = IBAD;
		z->state->sub.marker = 0;
	}
	if ( ( n = z->avail_in ) == 0 ) {
		return Z_BUF_ERROR;
	}
	p = z->next_in;
	m = z->state->sub.marker;

	/* search: a 00 byte that breaks a partial match can itself start a new
	 * one, which is what the 4 - m does */
	while ( n && m < 4 ) {
		if ( *p == zlib_mark[m] ) {
			m++;
		} else if ( *p ) {
			m = 0;
		} else {
			m = 4 - m;
		}
		p++;
		n--;
	}

	/* restore */
	z->total_in += p - z->next_in;
	z->next_in = p;
	z->avail_in = n;
	z->state->sub.marker = m;

	/* return no joy or set up to restart on a new block */
	if ( m != 4 ) {
		return Z_DATA_ERROR;
	}
	r = z->total_in;  w = z->total_out;
	inflateReset( z );
	z->total_in = r;  z->total_out = w;
	z->state->mode = BLOCKS;
	return Z_OK;
}

int inflateSyncPoint(z_streamp z)
{
  if (z == Z_NULL || z->state == Z_NULL || z->state->blocks == Z_NULL)
    return Z_STREAM_ERROR;
  return inflate_blocks_sync_point(z->state->blocks);
}
