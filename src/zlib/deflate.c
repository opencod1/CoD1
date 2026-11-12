/* deflate.c -- compress data using the deflation algorithm (zlib 1.1.4) */

#include "../qcommon/qcommon.h"

extern const unsigned char _dist_code[512];   /* trees.c */
extern const unsigned char _length_code[256];
extern const char *z_errmsg[10];              /* zutil.c */

extern int zcalloc();
extern int zcfree();

extern int _tr_init( struct internal_state *s );
extern int _tr_stored_block( struct internal_state *s, int eof, char *buf, int stored_len );
extern int _tr_align( struct internal_state *s );
extern void _tr_flush_block(struct internal_state *s, char *buf, unsigned int stored_len, int eof);

int adler32( unsigned int adler, unsigned char *buf, unsigned int len );
int deflateInit2_( struct z_stream_s *strm, int level, int method, int windowBits, int memLevel,
                           int strategy, const char *version, int stream_size );
int deflateReset( struct z_stream_s *strm );

/* zlib 1.1.4 zlib.h, deflate.h */
typedef unsigned char   Byte;
typedef unsigned int    uInt;
typedef unsigned long   uLong;
typedef unsigned char   uch;
typedef unsigned short  ush;
typedef unsigned long   ulg;
typedef ush             Pos;
typedef unsigned        IPos;

typedef struct z_stream_s {
	Byte   *next_in;
	uInt    avail_in;
	uLong   total_in;
	Byte   *next_out;
	uInt    avail_out;
	uLong   total_out;
	char   *msg;
	struct internal_state *state;
	void *( *zalloc )( void *opaque, uInt items, uInt size );
	void  ( *zfree )( void *opaque, void *address );
	void   *opaque;
	int     data_type;
	uLong   adler;
	uLong   reserved;
} z_stream;
typedef z_stream *z_streamp;
typedef void *( *alloc_func )( void *opaque, uInt items, uInt size );
typedef void  ( *free_func )( void *opaque, void *address );

typedef struct ct_data_s {
	union { ush freq; ush code; } fc;
	union { ush dad;  ush len;  } dl;
} ct_data;

typedef struct tree_desc_s {
	ct_data *dyn_tree;
	int      max_code;
	void    *stat_desc;
} tree_desc;

#define Z_PARTIAL_FLUSH 1
#define Z_FULL_FLUSH    3
#define Z_FINISH        4
#define Z_OK            0
#define Z_STREAM_END    1
#define Z_NEED_DICT     2
#define Z_STREAM_ERROR  (-2)
#define Z_DATA_ERROR    (-3)
#define Z_MEM_ERROR     (-4)
#define Z_BUF_ERROR     (-5)
#define Z_FILTERED      1
#define Z_HUFFMAN_ONLY  2
#define Z_DEFLATED      8
#define Z_DEFAULT_COMPRESSION (-1)
#define Z_NO_FLUSH      0

#define LENGTH_CODES 29
#define LITERALS     256
#define L_CODES      ( LITERALS + 1 + LENGTH_CODES )
#define D_CODES      30
#define BL_CODES     19
#define HEAP_SIZE    ( 2 * L_CODES + 1 )
#define MAX_BITS     15
#define INIT_STATE   42
#define BUSY_STATE   113
#define FINISH_STATE 666
#define MIN_MATCH    3
#define MAX_MATCH    258
#define MIN_LOOKAHEAD ( MAX_MATCH + MIN_MATCH + 1 )
#define MAX_DIST( s ) ( ( s )->w_size - MIN_LOOKAHEAD )
#define NIL          0
#define TOO_FAR      4096
#define PRESET_DICT  0x20

typedef struct internal_state {
	z_streamp strm;
	int       status;
	Byte     *pending_buf;
	ulg       pending_buf_size;
	Byte     *pending_out;
	int       pending;
	int       noheader;
	Byte      data_type;
	Byte      method;
	int       last_flush;
	uInt      w_size;
	uInt      w_bits;
	uInt      w_mask;
	Byte     *window;
	ulg       window_size;
	Pos      *prev;
	Pos      *head;
	uInt      ins_h;
	uInt      hash_size;
	uInt      hash_bits;
	uInt      hash_mask;
	uInt      hash_shift;
	long      block_start;
	uInt      match_length;
	IPos      prev_match;
	int       match_available;
	uInt      strstart;
	uInt      match_start;
	uInt      lookahead;
	uInt      prev_length;
	uInt      max_chain_length;
	uInt      max_lazy_match;
	int       level;
	int       strategy;
	uInt      good_match;
	int       nice_match;
	ct_data   dyn_ltree[HEAP_SIZE];
	ct_data   dyn_dtree[2 * D_CODES + 1];
	ct_data   bl_tree[2 * BL_CODES + 1];
	tree_desc l_desc;
	tree_desc d_desc;
	tree_desc bl_desc;
	ush       bl_count[MAX_BITS + 1];
	int       heap[2 * L_CODES + 1];
	int       heap_len;
	int       heap_max;
	uch       depth[2 * L_CODES + 1];
	uch      *l_buf;
	uInt      lit_bufsize;
	uInt      last_lit;
	ush      *d_buf;
	ulg       opt_len;
	ulg       static_len;
	uInt      matches;
	int       last_eob_len;
	ush       bi_buf;
	int       bi_valid;
} deflate_state;

typedef enum { need_more, block_done, finish_started, finish_done } block_state;

int deflateParams( z_streamp strm, int level, int strategy );
void putShortMSB( deflate_state *s, uInt b );
void flush_pending( z_streamp strm );
int deflate( z_streamp strm, int flush );
int deflateEnd( z_streamp strm );
unsigned int deflate_read_buf( z_streamp strm, Byte *buf, unsigned int size );
void lm_init( deflate_state *s );
uInt longest_match( deflate_state *s, IPos cur_match );
void deflate_fill_window( deflate_state *s );
int deflate_stored( deflate_state *s, int flush );
int deflate_fast( deflate_state *s, int flush );
int deflate_slow( deflate_state *s, int flush );


typedef struct {
	unsigned short good_length;
	unsigned short max_lazy;
	unsigned short nice_length;
	unsigned short max_chain;
	int ( *func )( deflate_state *s, int flush );
} deflate_config_t;

const char deflate_copyright[] = " deflate 1.1.4 Copyright 1995-2002 Jean-loup Gailly ";

static const deflate_config_t deflate_configuration_table[10] = {
	{  0,   0,   0,    0, deflate_stored },  /* store only */
	{  4,   4,   8,    4, deflate_fast   },  /* maximum speed, no lazy matches */
	{  4,   5,  16,    8, deflate_fast   },
	{  4,   6,  32,   32, deflate_fast   },
	{  4,   4,  16,   16, deflate_slow   },  /* lazy matches */
	{  8,  16,  32,   32, deflate_slow   },
	{  8,  16, 128,  128, deflate_slow   },
	{  8,  32, 128,  256, deflate_slow   },
	{ 32, 128, 258, 1024, deflate_slow   },
	{ 32, 258, 258, 4096, deflate_slow   }   /* maximum compression */
};

/* zlib 1.1.4 deflate.c macros (no DEBUG: the inline _tr_tally forms) */
#define ERR_MSG( err ) ( (char *)z_errmsg[Z_NEED_DICT - ( err )] )
#define ERR_RETURN( strm, err ) return ( ( strm )->msg = ERR_MSG( err ), ( err ) )
#define ZALLOC( strm, items, size ) ( *( ( strm )->zalloc ) )( ( strm )->opaque, ( items ), ( size ) )
#define ZFREE( strm, addr ) ( *( ( strm )->zfree ) )( ( strm )->opaque, (void *)( addr ) )
#define TRY_FREE( s, p ) { if ( p ) ZFREE( s, p ); }
#define UPDATE_HASH( s, h, c ) ( h = ( ( ( h ) << s->hash_shift ) ^ ( c ) ) & s->hash_mask )
#define INSERT_STRING( s, str, match_head ) \
	( UPDATE_HASH( s, s->ins_h, s->window[( str ) + ( MIN_MATCH - 1 )] ), \
	  s->prev[( str ) & s->w_mask] = match_head = s->head[s->ins_h], \
	  s->head[s->ins_h] = (Pos)( str ) )
#define CLEAR_HASH( s ) \
	s->head[s->hash_size - 1] = NIL; \
	memset( (Byte *)s->head, 0, (unsigned)( s->hash_size - 1 ) * sizeof( *s->head ) );
#define d_code( dist ) \
	( ( dist ) < 256 ? (int)_dist_code[dist] : (int)_dist_code[256 + ( ( dist ) >> 7 )] )
#define _tr_tally_lit( s, c, flush ) \
	{ uch cc = ( c ); \
	  s->d_buf[s->last_lit] = 0; \
	  s->l_buf[s->last_lit++] = cc; \
	  s->dyn_ltree[cc].fc.freq++; \
	  flush = ( s->last_lit == s->lit_bufsize - 1 ); \
	}
#define _tr_tally_dist( s, distance, length, flush ) \
	{ uch len = ( length ); \
	  ush dist = ( distance ); \
	  s->d_buf[s->last_lit] = dist; \
	  s->l_buf[s->last_lit++] = len; \
	  dist--; \
	  s->dyn_ltree[_length_code[len] + LITERALS + 1].fc.freq++; \
	  s->dyn_dtree[d_code( dist )].fc.freq++; \
	  flush = ( s->last_lit == s->lit_bufsize - 1 ); \
	}
#define FLUSH_BLOCK_ONLY( s, eof ) { \
	_tr_flush_block( s, ( s->block_start >= 0L ? \
	                 (char *)&s->window[(unsigned)s->block_start] : \
	                 (char *)NULL ), \
	                 (ulg)( (long)s->strstart - s->block_start ), \
	                 ( eof ) ); \
	s->block_start = s->strstart; \
	flush_pending( s->strm ); \
}
#define FLUSH_BLOCK( s, eof ) { \
	FLUSH_BLOCK_ONLY( s, eof ); \
	if ( s->strm->avail_out == 0 ) return ( eof ) ? finish_started : need_more; \
}

int deflateInit_(int stream_size, z_streamp strm, unsigned int level, const char *version)
{
  return deflateInit2_(strm, level, Z_DEFLATED, 15, 8, 0, version, stream_size);
}

/* deflate.c: `static const char* my_version = ZLIB_VERSION;` */
static const char *my_version = "1.1.4";

int deflateInit2_(
        z_streamp strm,
        int level,
        int method,
        int windowBits,
        int memLevel,
        int strategy,
        const char *version,
        int stream_size)
{
  deflate_state *s;
  int            noheader = 0;
  ush           *overlay;

  if ( version == NULL || version[0] != my_version[0] || stream_size != sizeof( z_stream ) )
    return -6;                     /* Z_VERSION_ERROR */
  if ( strm == NULL )
    return Z_STREAM_ERROR;

  strm->msg = NULL;
  if ( !strm->zalloc )
  {
    strm->zalloc = (alloc_func)zcalloc;
    strm->opaque = NULL;
  }
  if ( !strm->zfree )
    strm->zfree = (free_func)zcfree;

  if ( level == Z_DEFAULT_COMPRESSION )
    level = 6;

  if ( windowBits < 0 )            /* undocumented feature: suppress zlib header */
  {
    noheader = 1;
    windowBits = -windowBits;
  }
  if ( memLevel < 1 || memLevel > 9 || method != Z_DEFLATED ||
       windowBits < 9 || windowBits > 15 || level < 0 || level > 9 ||
       strategy < 0 || strategy > Z_HUFFMAN_ONLY )
    return Z_STREAM_ERROR;

  s = (deflate_state *)ZALLOC( strm, 1, sizeof( deflate_state ) );
  if ( s == NULL )
    return Z_MEM_ERROR;
  strm->state = s;
  s->strm = strm;

  s->noheader = noheader;
  s->w_bits = windowBits;
  s->w_size = 1 << s->w_bits;
  s->w_mask = s->w_size - 1;

  s->hash_bits = memLevel + 7;
  s->hash_size = 1 << s->hash_bits;
  s->hash_mask = s->hash_size - 1;
  s->hash_shift = ( s->hash_bits + MIN_MATCH - 1 ) / MIN_MATCH;

  s->window = (Byte *)ZALLOC( strm, s->w_size, 2 * sizeof( Byte ) );
  s->prev   = (Pos *)ZALLOC( strm, s->w_size, sizeof( Pos ) );
  s->head   = (Pos *)ZALLOC( strm, s->hash_size, sizeof( Pos ) );

  s->lit_bufsize = 1 << ( memLevel + 6 );   /* 16K elements by default */

  overlay = (ush *)ZALLOC( strm, s->lit_bufsize, sizeof( ush ) + 2 );
  s->pending_buf = (uch *)overlay;
  s->pending_buf_size = (ulg)s->lit_bufsize * ( sizeof( ush ) + 2L );

  if ( s->window == NULL || s->prev == NULL || s->head == NULL || s->pending_buf == NULL )
  {
    strm->msg = ERR_MSG( Z_MEM_ERROR );
    deflateEnd( strm );
    return Z_MEM_ERROR;
  }
  s->d_buf = overlay + s->lit_bufsize / sizeof( ush );
  s->l_buf = s->pending_buf + ( 1 + sizeof( ush ) ) * s->lit_bufsize;

  s->level = level;
  s->strategy = strategy;
  s->method = (Byte)method;

  return deflateReset( strm );
}

/* zlib 1.1.4 deflate.c; nothing calls it */
int deflateSetDictionary( z_streamp strm, const Byte *dictionary, uInt dictLength )
{
	deflate_state *s;
	uInt length = dictLength;
	uInt n;
	IPos hash_head = 0;

	if ( strm == NULL || strm->state == NULL || dictionary == NULL ||
		 strm->state->status != INIT_STATE ) return Z_STREAM_ERROR;

	s = strm->state;
	strm->adler = adler32( strm->adler, (unsigned char *)dictionary, dictLength );

	if ( length < MIN_MATCH ) return Z_OK;
	if ( length > MAX_DIST( s ) ) {
		length = MAX_DIST( s );
		dictionary += dictLength - length; /* use the tail of the dictionary */
	}
	memcpy( s->window, dictionary, length );
	s->strstart = length;
	s->block_start = (long)length;

	/* Insert all strings in the hash table (except for the last two bytes).
	 * s->lookahead stays null, so s->ins_h will be recomputed at the next
	 * call of fill_window.
	 */
	s->ins_h = s->window[0];
	UPDATE_HASH( s, s->ins_h, s->window[1] );
	for ( n = 0; n <= length - MIN_MATCH; n++ ) {
		INSERT_STRING( s, n, hash_head );
	}
	if ( hash_head ) hash_head = 0;  /* to make compiler happy */
	return Z_OK;
}

/* zlib 1.1.4 deflate.c */
int deflateReset(z_streamp strm)
{
  deflate_state *s;

  if ( strm == NULL || strm->state == NULL || !strm->zalloc || !strm->zfree )
    return Z_STREAM_ERROR;

  strm->total_in = strm->total_out = 0;
  strm->msg = NULL;
  strm->data_type = 2;             /* Z_UNKNOWN */

  s = strm->state;
  s->pending = 0;
  s->pending_out = s->pending_buf;

  if ( s->noheader < 0 )
    s->noheader = 0;               /* was set to -1 by deflate(..., Z_FINISH) */
  s->status = s->noheader ? BUSY_STATE : INIT_STATE;
  strm->adler = 1;
  s->last_flush = Z_NO_FLUSH;

  _tr_init( s );
  lm_init( s );
  return Z_OK;
}

/* zlib 1.1.4 deflate.c */
int deflateParams( z_streamp strm, int level, int strategy )
{
	deflate_state *s;
	int ( *func )( deflate_state *s, int flush );
	int err = Z_OK;

	if ( strm == NULL || strm->state == NULL ) return Z_STREAM_ERROR;
	s = strm->state;

	if ( level == Z_DEFAULT_COMPRESSION ) {
		level = 6;
	}
	if ( level < 0 || level > 9 || strategy < 0 || strategy > Z_HUFFMAN_ONLY ) {
		return Z_STREAM_ERROR;
	}
	func = deflate_configuration_table[s->level].func;

	if ( func != deflate_configuration_table[level].func && strm->total_in != 0 ) {
		/* Flush the last buffer: */
		err = deflate( strm, Z_PARTIAL_FLUSH );
	}
	if ( s->level != level ) {
		s->level = level;
		s->max_lazy_match   = deflate_configuration_table[level].max_lazy;
		s->good_match       = deflate_configuration_table[level].good_length;
		s->nice_match       = deflate_configuration_table[level].nice_length;
		s->max_chain_length = deflate_configuration_table[level].max_chain;
	}
	s->strategy = strategy;
	return err;
}

/* zlib 1.1.4 deflate.c: put_byte( s, c ) is s->pending_buf[s->pending++] = c */
void putShortMSB( deflate_state *s, uInt b )
{
	s->pending_buf[s->pending++] = (Byte)( b >> 8 );
	s->pending_buf[s->pending++] = (Byte)( b & 0xff );
}

/* zlib 1.1.4 deflate.c */
void flush_pending( z_streamp strm )
{
	unsigned len = strm->state->pending;

	if ( len > strm->avail_out ) len = strm->avail_out;
	if ( len == 0 ) return;

	memcpy( strm->next_out, strm->state->pending_out, len );
	strm->next_out  += len;
	strm->state->pending_out  += len;
	strm->total_out += len;
	strm->avail_out  -= len;
	strm->state->pending -= len;
	if ( strm->state->pending == 0 ) {
		strm->state->pending_out = strm->state->pending_buf;
	}
}

/* zlib 1.1.4 deflate.c */
int deflate( z_streamp strm, int flush )
{
	int old_flush; /* value of flush param for previous deflate call */
	deflate_state *s;

	if ( strm == NULL || strm->state == NULL ||
		flush > Z_FINISH || flush < 0 ) {
		return Z_STREAM_ERROR;
	}
	s = strm->state;

	if ( strm->next_out == NULL ||
		( strm->next_in == NULL && strm->avail_in != 0 ) ||
		( s->status == FINISH_STATE && flush != Z_FINISH ) ) {
		ERR_RETURN( strm, Z_STREAM_ERROR );
	}
	if ( strm->avail_out == 0 ) ERR_RETURN( strm, Z_BUF_ERROR );

	s->strm = strm; /* just in case */
	old_flush = s->last_flush;
	s->last_flush = flush;

	/* Write the zlib header */
	if ( s->status == INIT_STATE ) {

		uInt header = ( Z_DEFLATED + ( ( s->w_bits - 8 ) << 4 ) ) << 8;
		uInt level_flags = ( s->level - 1 ) >> 1;

		if ( level_flags > 3 ) level_flags = 3;
		header |= ( level_flags << 6 );
		if ( s->strstart != 0 ) header |= PRESET_DICT;
		header += 31 - ( header % 31 );

		s->status = BUSY_STATE;
		putShortMSB( s, header );

		/* Save the adler32 of the preset dictionary: */
		if ( s->strstart != 0 ) {
			putShortMSB( s, (uInt)( strm->adler >> 16 ) );
			putShortMSB( s, (uInt)( strm->adler & 0xffff ) );
		}
		strm->adler = 1L;
	}

	/* Flush as much pending output as possible */
	if ( s->pending != 0 ) {
		flush_pending( strm );
		if ( strm->avail_out == 0 ) {
			/* Since avail_out is 0, deflate will be called again with
			 * more output space, but possibly with both pending and
			 * avail_in equal to zero. There won't be anything to do,
			 * but this is not an error situation so make sure we
			 * return OK instead of BUF_ERROR at next call of deflate: */
			s->last_flush = -1;
			return Z_OK;
		}

	/* Make sure there is something to do and avoid duplicate consecutive
	 * flushes. For repeated and useless calls with Z_FINISH, we keep
	 * returning Z_STREAM_END instead of Z_BUFF_ERROR. */
	} else if ( strm->avail_in == 0 && flush <= old_flush &&
		flush != Z_FINISH ) {
		ERR_RETURN( strm, Z_BUF_ERROR );
	}

	/* User must not provide more input after the first FINISH: */
	if ( s->status == FINISH_STATE && strm->avail_in != 0 ) {
		ERR_RETURN( strm, Z_BUF_ERROR );
	}

	/* Start a new block or continue the current one. */
	if ( strm->avail_in != 0 || s->lookahead != 0 ||
		( flush != Z_NO_FLUSH && s->status != FINISH_STATE ) ) {
		int bstate;

		bstate = ( *( deflate_configuration_table[s->level].func ) )( s, flush );

		if ( bstate == finish_started || bstate == finish_done ) {
			s->status = FINISH_STATE;
		}
		if ( bstate == need_more || bstate == finish_started ) {
			if ( strm->avail_out == 0 ) {
				s->last_flush = -1; /* avoid BUF_ERROR next call, see above */
			}
			return Z_OK;
		}
		if ( bstate == block_done ) {
			if ( flush == Z_PARTIAL_FLUSH ) {
				_tr_align( s );
			} else { /* FULL_FLUSH or SYNC_FLUSH */
				_tr_stored_block( s, 0, (char *)0, 0 );
				/* For a full flush, this empty block will be recognized
				 * as a special marker by inflate_sync(). */
				if ( flush == Z_FULL_FLUSH ) {
					CLEAR_HASH( s );             /* forget history */
				}
			}
			flush_pending( strm );
			if ( strm->avail_out == 0 ) {
				s->last_flush = -1; /* avoid BUF_ERROR at next call, see above */
				return Z_OK;
			}
		}
	}

	if ( flush != Z_FINISH ) return Z_OK;
	if ( s->noheader ) return Z_STREAM_END;

	/* Write the zlib trailer (adler32) */
	putShortMSB( s, (uInt)( strm->adler >> 16 ) );
	putShortMSB( s, (uInt)( strm->adler & 0xffff ) );
	flush_pending( strm );
	/* If avail_out is zero, the application will call deflate again
	 * to flush the rest. */
	s->noheader = -1; /* write the trailer only once! */
	return s->pending != 0 ? Z_OK : Z_STREAM_END;
}

/* zlib 1.1.4 deflate.c */
int deflateEnd( z_streamp strm )
{
	int status;

	if ( strm == NULL || strm->state == NULL ) return Z_STREAM_ERROR;

	status = strm->state->status;
	if ( status != INIT_STATE && status != BUSY_STATE &&
		status != FINISH_STATE ) {
		return Z_STREAM_ERROR;
	}

	/* Deallocate in reverse order of allocations: */
	TRY_FREE( strm, strm->state->pending_buf );
	TRY_FREE( strm, strm->state->head );
	TRY_FREE( strm, strm->state->prev );
	TRY_FREE( strm, strm->state->window );

	ZFREE( strm, strm->state );
	strm->state = NULL;

	return status == BUSY_STATE ? Z_DATA_ERROR : Z_OK;
}

/* zlib 1.1.4 deflate.c */
int deflateCopy( z_streamp dest, z_streamp source )
{
	deflate_state *ds;
	deflate_state *ss;
	ush *overlay;

	if ( source == NULL || dest == NULL || source->state == NULL ) {
		return Z_STREAM_ERROR;
	}

	ss = source->state;

	*dest = *source;

	ds = (deflate_state *)ZALLOC( dest, 1, sizeof( deflate_state ) );
	if ( ds == NULL ) return Z_MEM_ERROR;
	dest->state = (struct internal_state *)ds;
	*ds = *ss;
	ds->strm = dest;

	ds->window = (Byte *)ZALLOC( dest, ds->w_size, 2 * sizeof( Byte ) );
	ds->prev   = (Pos *)ZALLOC( dest, ds->w_size, sizeof( Pos ) );
	ds->head   = (Pos *)ZALLOC( dest, ds->hash_size, sizeof( Pos ) );
	overlay = (ush *)ZALLOC( dest, ds->lit_bufsize, sizeof( ush ) + 2 );
	ds->pending_buf = (uch *)overlay;

	if ( ds->window == NULL || ds->prev == NULL || ds->head == NULL ||
		ds->pending_buf == NULL ) {
		deflateEnd( dest );
		return Z_MEM_ERROR;
	}
	/* following zmemcpy do not work for 16-bit MSDOS */
	memcpy( ds->window, ss->window, ds->w_size * 2 * sizeof( Byte ) );
	memcpy( ds->prev, ss->prev, ds->w_size * sizeof( Pos ) );
	memcpy( ds->head, ss->head, ds->hash_size * sizeof( Pos ) );
	memcpy( ds->pending_buf, ss->pending_buf, (uInt)ds->pending_buf_size );

	ds->pending_out = ds->pending_buf + ( ss->pending_out - ss->pending_buf );
	ds->d_buf = overlay + ds->lit_bufsize / sizeof( ush );
	ds->l_buf = ds->pending_buf + ( 1 + sizeof( ush ) ) * ds->lit_bufsize;

	ds->l_desc.dyn_tree = ds->dyn_ltree;
	ds->d_desc.dyn_tree = ds->dyn_dtree;
	ds->bl_desc.dyn_tree = ds->bl_tree;

	return Z_OK;
}

/* zlib 1.1.4 deflate.c read_buf */
unsigned int deflate_read_buf( z_streamp strm, Byte *buf, unsigned int size )
{
  unsigned int len = strm->avail_in;

  if ( len > size )
    len = size;
  if ( !len )
    return 0;
  strm->avail_in -= len;
  if ( !strm->state->noheader )   /* only checksum when writing a header */
    strm->adler = adler32( strm->adler, strm->next_in, len );
  memcpy( buf, strm->next_in, len );
  strm->next_in  += len;
  strm->total_in += len;
  return len;
}

/* zlib 1.1.4 deflate.c */
void lm_init( deflate_state *s )
{
  int level;

  s->window_size = (ulg)2L * s->w_size;

  CLEAR_HASH( s );

  level = s->level;
  s->max_lazy_match   = deflate_configuration_table[level].max_lazy;
  s->good_match       = deflate_configuration_table[level].good_length;
  s->nice_match       = deflate_configuration_table[level].nice_length;
  s->max_chain_length = deflate_configuration_table[level].max_chain;

  s->strstart = 0;
  s->block_start = 0L;
  s->lookahead = 0;
  s->match_length = s->prev_length = MIN_MATCH - 1;
  s->match_available = 0;
  s->ins_h = 0;
}

/* zlib 1.1.4 deflate.c (no ASM_OBJ, no UNALIGNED_OK) */
uInt longest_match( deflate_state *s, IPos cur_match )
{
	unsigned chain_length = s->max_chain_length;/* max hash chain length */
	register Byte *scan = s->window + s->strstart; /* current string */
	register Byte *match;                       /* matched string */
	register int len;                           /* length of current match */
	int best_len = s->prev_length;              /* best match length so far */
	int nice_match = s->nice_match;             /* stop if match long enough */
	IPos limit = s->strstart > (IPos)MAX_DIST( s ) ?
		s->strstart - (IPos)MAX_DIST( s ) : NIL;
	/* Stop when cur_match becomes <= limit. To simplify the code,
	 * we prevent matches with the string of window index 0. */
	Pos *prev = s->prev;
	uInt wmask = s->w_mask;

	register Byte *strend = s->window + s->strstart + MAX_MATCH;
	register Byte scan_end1  = scan[best_len - 1];
	register Byte scan_end   = scan[best_len];

	/* Do not waste too much time if we already have a good match: */
	if ( s->prev_length >= s->good_match ) {
		chain_length >>= 2;
	}
	/* Do not look for matches beyond the end of the input. This is necessary
	 * to make deflate deterministic. */
	if ( (uInt)nice_match > s->lookahead ) nice_match = s->lookahead;

	do {
		match = s->window + cur_match;

		/* Skip to next match if the match length cannot increase
		 * or if the match length is less than 2: */
		if ( match[best_len]   != scan_end  ||
			match[best_len - 1] != scan_end1 ||
			*match            != *scan     ||
			*++match          != scan[1] )      continue;

		/* It is not necessary to compare scan[2] and match[2] since they
		 * are always equal when the other bytes match, given that
		 * the hash keys are equal and that HASH_BITS >= 8. */
		scan += 2, match++;

		/* We check for insufficient lookahead only every 8th comparison;
		 * the 256th check will be made at strstart+258. */
		do {
		} while ( *++scan == *++match && *++scan == *++match &&
			*++scan == *++match && *++scan == *++match &&
			*++scan == *++match && *++scan == *++match &&
			*++scan == *++match && *++scan == *++match &&
			scan < strend );

		len = MAX_MATCH - (int)( strend - scan );
		scan = strend - MAX_MATCH;

		if ( len > best_len ) {
			s->match_start = cur_match;
			best_len = len;
			if ( len >= nice_match ) break;
			scan_end1  = scan[best_len - 1];
			scan_end   = scan[best_len];
		}
	} while ( ( cur_match = prev[cur_match & wmask] ) > limit
		&& --chain_length != 0 );

	if ( (uInt)best_len <= s->lookahead ) return (uInt)best_len;
	return s->lookahead;
}

/* zlib 1.1.4 deflate.c fill_window */
void deflate_fill_window( deflate_state *s )
{
	register unsigned n, m;
	register Pos *p;
	unsigned more;    /* Amount of free space at the end of the window. */
	uInt wsize = s->w_size;

	do {
		more = (unsigned)( s->window_size - (ulg)s->lookahead - (ulg)s->strstart );

		/* Deal with !@#$% 64K limit: */
		if ( more == 0 && s->strstart == 0 && s->lookahead == 0 ) {
			more = wsize;

		} else if ( more == (unsigned)( -1 ) ) {
			/* Very unlikely, but possible on 16 bit machine if strstart == 0
			 * and lookahead == 1 (input done one byte at time) */
			more--;

		/* If the window is almost full and there is insufficient lookahead,
		 * move the upper half to the lower one to make room in the upper half. */
		} else if ( s->strstart >= wsize + MAX_DIST( s ) ) {

			memcpy( s->window, s->window + wsize, (unsigned)wsize );
			s->match_start -= wsize;
			s->strstart    -= wsize; /* we now have strstart >= MAX_DIST */
			s->block_start -= (long)wsize;

			/* Slide the hash table (could be avoided with 32 bit values
			 * at the expense of memory usage). */
			n = s->hash_size;
			p = &s->head[n];
			do {
				m = *--p;
				*p = (Pos)( m >= wsize ? m - wsize : NIL );
			} while ( --n );

			n = wsize;
			p = &s->prev[n];
			do {
				m = *--p;
				*p = (Pos)( m >= wsize ? m - wsize : NIL );
				/* If n is not on any hash chain, prev[n] is garbage but
				 * its value will never be used. */
			} while ( --n );
			more += wsize;
		}
		if ( s->strm->avail_in == 0 ) return;

		n = deflate_read_buf( s->strm, s->window + s->strstart + s->lookahead, more );
		s->lookahead += n;

		/* Initialize the hash value now that we have some input: */
		if ( s->lookahead >= MIN_MATCH ) {
			s->ins_h = s->window[s->strstart];
			UPDATE_HASH( s, s->ins_h, s->window[s->strstart + 1] );
		}
		/* If the whole input has less than MIN_MATCH bytes, ins_h is garbage,
		 * but this is not important since only literal bytes will be emitted. */

	} while ( s->lookahead < MIN_LOOKAHEAD && s->strm->avail_in != 0 );
}

/* zlib 1.1.4 deflate.c */
int deflate_stored( deflate_state *s, int flush )
{
	/* Stored blocks are limited to 0xffff bytes, pending_buf is limited
	 * to pending_buf_size, and each stored block has a 5 byte header: */
	ulg max_block_size = 0xffff;
	ulg max_start;

	if ( max_block_size > s->pending_buf_size - 5 ) {
		max_block_size = s->pending_buf_size - 5;
	}

	/* Copy as much as possible from input to output: */
	for ( ;; ) {
		/* Fill the window as much as possible: */
		if ( s->lookahead <= 1 ) {

			deflate_fill_window( s );
			if ( s->lookahead == 0 && flush == Z_NO_FLUSH ) return need_more;

			if ( s->lookahead == 0 ) break; /* flush the current block */
		}

		s->strstart += s->lookahead;
		s->lookahead = 0;

		/* Emit a stored block if pending_buf will be full: */
		max_start = s->block_start + max_block_size;
		if ( s->strstart == 0 || (ulg)s->strstart >= max_start ) {
			/* strstart == 0 is possible when wraparound on 16-bit machine */
			s->lookahead = (uInt)( s->strstart - max_start );
			s->strstart = (uInt)max_start;
			FLUSH_BLOCK( s, 0 );
		}
		/* Flush if we may have to slide, otherwise block_start may become
		 * negative and the data will be gone: */
		if ( s->strstart - (uInt)s->block_start >= MAX_DIST( s ) ) {
			FLUSH_BLOCK( s, 0 );
		}
	}
	FLUSH_BLOCK( s, flush == Z_FINISH );
	return flush == Z_FINISH ? finish_done : block_done;
}

/* zlib 1.1.4 deflate.c */
int deflate_fast( deflate_state *s, int flush )
{
	IPos hash_head = NIL; /* head of the hash chain */
	int bflush;           /* set if current block must be flushed */

	for ( ;; ) {
		/* Make sure that we always have enough lookahead, except
		 * at the end of the input file. We need MAX_MATCH bytes
		 * for the next match, plus MIN_MATCH bytes to insert the
		 * string following the next match. */
		if ( s->lookahead < MIN_LOOKAHEAD ) {
			deflate_fill_window( s );
			if ( s->lookahead < MIN_LOOKAHEAD && flush == Z_NO_FLUSH ) {
				return need_more;
			}
			if ( s->lookahead == 0 ) break; /* flush the current block */
		}

		/* Insert the string window[strstart .. strstart+2] in the
		 * dictionary, and set hash_head to the head of the hash chain: */
		if ( s->lookahead >= MIN_MATCH ) {
			INSERT_STRING( s, s->strstart, hash_head );
		}

		/* Find the longest match, discarding those <= prev_length.
		 * At this point we have always match_length < MIN_MATCH */
		if ( hash_head != NIL && s->strstart - hash_head <= MAX_DIST( s ) ) {
			/* To simplify the code, we prevent matches with the string
			 * of window index 0 (in particular we have to avoid a match
			 * of the string with itself at the start of the input file). */
			if ( s->strategy != Z_HUFFMAN_ONLY ) {
				s->match_length = longest_match( s, hash_head );
			}
			/* longest_match() sets match_start */
		}
		if ( s->match_length >= MIN_MATCH ) {
			_tr_tally_dist( s, s->strstart - s->match_start,
				s->match_length - MIN_MATCH, bflush );

			s->lookahead -= s->match_length;

			/* Insert new strings in the hash table only if the match length
			 * is not too large. This saves time but degrades compression. */
			if ( s->match_length <= s->max_lazy_match &&
				s->lookahead >= MIN_MATCH ) {
				s->match_length--; /* string at strstart already in hash table */
				do {
					s->strstart++;
					INSERT_STRING( s, s->strstart, hash_head );
					/* strstart never exceeds WSIZE-MAX_MATCH, so there are
					 * always MIN_MATCH bytes ahead. */
				} while ( --s->match_length != 0 );
				s->strstart++;
			} else {
				s->strstart += s->match_length;
				s->match_length = 0;
				s->ins_h = s->window[s->strstart];
				UPDATE_HASH( s, s->ins_h, s->window[s->strstart + 1] );
				/* If lookahead < MIN_MATCH, ins_h is garbage, but it does not
				 * matter since it will be recomputed at next deflate call. */
			}
		} else {
			/* No match, output a literal byte */
			_tr_tally_lit( s, s->window[s->strstart], bflush );
			s->lookahead--;
			s->strstart++;
		}
		if ( bflush ) FLUSH_BLOCK( s, 0 );
	}
	FLUSH_BLOCK( s, flush == Z_FINISH );
	return flush == Z_FINISH ? finish_done : block_done;
}

/* zlib 1.1.4 deflate.c */
int deflate_slow( deflate_state *s, int flush )
{
	IPos hash_head = NIL;    /* head of hash chain */
	int bflush;              /* set if current block must be flushed */

	/* Process the input block. */
	for ( ;; ) {
		/* Make sure that we always have enough lookahead, except
		 * at the end of the input file. We need MAX_MATCH bytes
		 * for the next match, plus MIN_MATCH bytes to insert the
		 * string following the next match. */
		if ( s->lookahead < MIN_LOOKAHEAD ) {
			deflate_fill_window( s );
			if ( s->lookahead < MIN_LOOKAHEAD && flush == Z_NO_FLUSH ) {
				return need_more;
			}
			if ( s->lookahead == 0 ) break; /* flush the current block */
		}

		/* Insert the string window[strstart .. strstart+2] in the
		 * dictionary, and set hash_head to the head of the hash chain: */
		if ( s->lookahead >= MIN_MATCH ) {
			INSERT_STRING( s, s->strstart, hash_head );
		}

		/* Find the longest match, discarding those <= prev_length. */
		s->prev_length = s->match_length, s->prev_match = s->match_start;
		s->match_length = MIN_MATCH - 1;

		if ( hash_head != NIL && s->prev_length < s->max_lazy_match &&
			s->strstart - hash_head <= MAX_DIST( s ) ) {
			/* To simplify the code, we prevent matches with the string
			 * of window index 0 (in particular we have to avoid a match
			 * of the string with itself at the start of the input file). */
			if ( s->strategy != Z_HUFFMAN_ONLY ) {
				s->match_length = longest_match( s, hash_head );
			}
			/* longest_match() sets match_start */

			if ( s->match_length <= 5 && ( s->strategy == Z_FILTERED ||
				( s->match_length == MIN_MATCH &&
				  s->strstart - s->match_start > TOO_FAR ) ) ) {

				/* If prev_match is also MIN_MATCH, match_start is garbage
				 * but we will ignore the current match anyway. */
				s->match_length = MIN_MATCH - 1;
			}
		}
		/* If there was a match at the previous step and the current
		 * match is not better, output the previous match: */
		if ( s->prev_length >= MIN_MATCH && s->match_length <= s->prev_length ) {
			uInt max_insert = s->strstart + s->lookahead - MIN_MATCH;
			/* Do not insert strings in hash table beyond this. */

			_tr_tally_dist( s, s->strstart - 1 - s->prev_match,
				s->prev_length - MIN_MATCH, bflush );

			/* Insert in hash table all strings up to the end of the match.
			 * strstart-1 and strstart are already inserted. If there is not
			 * enough lookahead, the last two strings are not inserted in
			 * the hash table. */
			s->lookahead -= s->prev_length - 1;
			s->prev_length -= 2;
			do {
				if ( ++s->strstart <= max_insert ) {
					INSERT_STRING( s, s->strstart, hash_head );
				}
			} while ( --s->prev_length != 0 );
			s->match_available = 0;
			s->match_length = MIN_MATCH - 1;
			s->strstart++;

			if ( bflush ) FLUSH_BLOCK( s, 0 );

		} else if ( s->match_available ) {
			/* If there was no match at the previous position, output a
			 * single literal. If there was a match but the current match
			 * is longer, truncate the previous match to a single literal. */
			_tr_tally_lit( s, s->window[s->strstart - 1], bflush );
			if ( bflush ) {
				FLUSH_BLOCK_ONLY( s, 0 );
			}
			s->strstart++;
			s->lookahead--;
			if ( s->strm->avail_out == 0 ) return need_more;
		} else {
			/* There is no previous match to compare with, wait for
			 * the next step to decide. */
			s->match_available = 1;
			s->strstart++;
			s->lookahead--;
		}
	}
	if ( s->match_available ) {
		_tr_tally_lit( s, s->window[s->strstart - 1], bflush );
		s->match_available = 0;
	}
	FLUSH_BLOCK( s, flush == Z_FINISH );
	return flush == Z_FINISH ? finish_done : block_done;
}
