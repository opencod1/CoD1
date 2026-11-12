#include "jinclude.h"
#include "jpeglib.h"
#include "jerror.h"

#define COD_JPEG_INPUT_BUF_SIZE  4096

/*
 * In-memory JPEG source manager: libjpeg's jdatasrc.c `my_source_mgr`, except
 * `infile` points into the already-loaded file image rather than being a FILE*.
 */
typedef struct {
  struct jpeg_source_mgr pub;   /* base source-mgr (jpeglib.h) */
  const JOCTET *infile;         /* next byte in the source image */
  JOCTET *buffer;               /* 4 KiB staging buffer */
  boolean start_of_file;        /* set by init_source, cleared by fill */
} cod_source_mgr;

typedef cod_source_mgr *cod_src_ptr;


static void
CoD_jpeg_init_source( j_decompress_ptr cinfo )
{
  cod_src_ptr src = (cod_src_ptr) cinfo->src;

  src->start_of_file = TRUE;
}


static boolean
CoD_jpeg_fill_input_buffer( j_decompress_ptr cinfo )
{
  cod_src_ptr src = (cod_src_ptr) cinfo->src;

  MEMCOPY( src->buffer, src->infile, COD_JPEG_INPUT_BUF_SIZE );
  src->infile += COD_JPEG_INPUT_BUF_SIZE;

  src->pub.next_input_byte = src->buffer;
  src->pub.bytes_in_buffer = COD_JPEG_INPUT_BUF_SIZE;
  src->start_of_file = FALSE;

  return TRUE;
}


static void
CoD_jpeg_skip_input_data( j_decompress_ptr cinfo, long num_bytes )
{
  cod_src_ptr src = (cod_src_ptr) cinfo->src;

  if ( num_bytes > 0 ) {
    while ( num_bytes > (long) src->pub.bytes_in_buffer ) {
      num_bytes -= (long) src->pub.bytes_in_buffer;
      (void) CoD_jpeg_fill_input_buffer( cinfo );
    }
    src->pub.next_input_byte += (size_t) num_bytes;
    src->pub.bytes_in_buffer -= (size_t) num_bytes;
  }
}


static void
CoD_jpeg_term_source( j_decompress_ptr cinfo )
{
  (void) cinfo;
}


void
CoD_jpeg_mem_src( j_decompress_ptr cinfo, const unsigned char *inbuffer )
{
  cod_src_ptr src;

  if ( cinfo->src == NULL ) {
    cinfo->src = (struct jpeg_source_mgr *)
      (*cinfo->mem->alloc_small) ( (j_common_ptr) cinfo, JPOOL_PERMANENT,
                                   SIZEOF( cod_source_mgr ) );
    src = (cod_src_ptr) cinfo->src;
    src->buffer = (JOCTET *)
      (*cinfo->mem->alloc_small) ( (j_common_ptr) cinfo, JPOOL_PERMANENT,
                                   COD_JPEG_INPUT_BUF_SIZE * SIZEOF( JOCTET ) );
  }

  src = (cod_src_ptr) cinfo->src;
  src->pub.init_source       = CoD_jpeg_init_source;
  src->pub.fill_input_buffer = CoD_jpeg_fill_input_buffer;
  src->pub.skip_input_data   = CoD_jpeg_skip_input_data;
  src->pub.resync_to_restart = jpeg_resync_to_restart;
  src->pub.term_source       = CoD_jpeg_term_source;
  src->infile                = (const JOCTET *) inbuffer;
  src->pub.bytes_in_buffer   = 0;
  src->pub.next_input_byte   = NULL;
}
