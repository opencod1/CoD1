#include <malloc.h>

#include "../qcommon/qcommon.h"
#include "tr_local.h"

#define JPEG_INTERNALS
#include "../jpeg-6/jinclude.h"
#include "../jpeg-6/jpeglib.h"

void CoD_jpeg_mem_src( j_decompress_ptr cinfo, const unsigned char *inbuffer );

int numAllocations;
int hackSize;
int r_usedImageFrame;
image_t *hashTable[4096];
int r_usedImageMemory;
int r_usedLightmapMemory;
int r_usedTextureMemory;


int param         = GL_LINEAR_MIPMAP_NEAREST;   /* minification filter */
int gl_filter_max  = GL_LINEAR;

void R_LoadImage( const char *name, int *data, unsigned short *width, unsigned short *height, int *format, unsigned int *hasMipmaps, int readFlag );

#define R_MAX_IMAGE_ALLOCATIONS   32

/* image->imageTrack; r_imageTrackNames has their names */
#define R_IMAGE_TRACK_LIGHTMAP   3

/* ------------------------------------------------------------------------- *
 *  A node of a texture sheet.  A nonterminal one uses u.child, the terminal
 *  one (next == NULL) u.image.  MergeImageList builds the tree and
 *  UploadImageGroup_r walks it.  Tall images are rotated, so that width is
 *  always the larger dimension.
 * ------------------------------------------------------------------------- */
typedef struct imageGroupNode_s imageGroupNode_t;
struct imageGroupNode_s {
	union {
		imageGroupNode_t *child;      /* nonterminal */
		image_t          *image;      /* terminal (next == NULL) */
	} u;
	imageGroupNode_t *next;
	int               triangleCount;  /* packing priority */
	int               group;
	int               width;          /* larger dimension */
	int               height;         /* smaller dimension */
};


unsigned char s_gammatable[ 256 ];
unsigned char s_intensitytable[ 256 ];

#define R_IMAGE_ALLOCATION_FILE        0
#define R_IMAGE_ALLOCATION_TEMP_MEMORY 1

typedef struct {
	int   kind;
	void *memory;
} imageAllocation_t;

imageAllocation_t allocations[ R_MAX_IMAGE_ALLOCATIONS ];

#ifdef SINGLEPLAYER
static int IsPowerOfTwo( int x ) {
	return ( x & ( x - 1 ) ) == 0;
}

/* max( x, 0 ) without a branch */
static int ClampPositiveInt( int x ) {
	return ~( x >> 31 ) & x;
}
#else
int IsPowerOfTwo( int x );
int ClampPositiveInt( int x );

/*
====================
R_SwapImageShort
====================
*/
void R_SwapImageShort( void ) {
}
#endif

int R_PicmipForImageFlags( int flags ) {
	int picmip;
	int clamped;

	if ( flags & IMAGE_FLAG_USE_PICMIP2 )
		picmip = r_picmip2->integer;
	else
		picmip = r_picmip->integer;

	if ( !( flags & IMAGE_FLAG_ALLOW_PICMIP ) )
		return 0;

	clamped = picmip > 3 ? 3 : picmip;
	return ClampPositiveInt( clamped );
}

void R_RememberImageAllocation( void *memory, int kind ) {
	allocations[ numAllocations ].kind   = kind;
	allocations[ numAllocations ].memory = memory;
	++numAllocations;
}

void R_ResetImageAllocations( void ) {
	numAllocations = 0;
}

void R_FreeImageAllocations( void ) {
	while ( numAllocations > 0 ) {
		imageAllocation_t *a = &allocations[ --numAllocations ];

		switch ( a->kind ) {
		case R_IMAGE_ALLOCATION_FILE:
			ri.FS_FreeFile( a->memory );
			break;
		case R_IMAGE_ALLOCATION_TEMP_MEMORY:
			ri.Hunk_FreeTempMemory( a->memory );
			break;
		}
	}
}

void *R_AllocTempMemory( int size, const char *name ) {
	void *memory = ri.Hunk_AllocateTempMemory( size );

	if ( memory )
		R_RememberImageAllocation( memory, R_IMAGE_ALLOCATION_TEMP_MEMORY );
	return memory;
}

int R_ReadFile( const char *name, void **buffer ) {
	int len = ri.FS_ReadFile( name, buffer );

	if ( len >= 0 )
		R_RememberImageAllocation( *buffer, R_IMAGE_ALLOCATION_FILE );
	return len;
}

void R_GammaCorrect( unsigned char *buffer, int bytes ) {
	int i;

	for ( i = 0; i < bytes; ++i )
		buffer[ i ] = s_gammatable[ buffer[ i ] ];
}

/* return a hash value for the filename */
static int generateHashValue( char *name ) {
	int  i;
	long hash;
	int  letter;

	hash = 0;
	i = 0;
	while ( name[i] != '\0' ) {
		letter = tolower( name[i] );
		if ( letter == '.' )
			break;
		if ( letter == '\\' )
			letter = '/';
		hash += (long)( letter ) * ( i + 119 );
		i++;
	}
	hash &= 0xFFF;
	return hash;
}

typedef struct textureMode_s {
	const char *name;
	int         minimize;
	int         maximize;
} textureMode_t;

static textureMode_t r_textureModes[6] = {
	{ "GL_NEAREST",                GL_NEAREST, GL_NEAREST },
	{ "GL_LINEAR",                 GL_LINEAR, GL_LINEAR },
	{ "GL_NEAREST_MIPMAP_NEAREST", GL_NEAREST_MIPMAP_NEAREST, GL_NEAREST },
	{ "GL_LINEAR_MIPMAP_NEAREST",  GL_LINEAR_MIPMAP_NEAREST, GL_LINEAR },
	{ "GL_NEAREST_MIPMAP_LINEAR",  GL_NEAREST_MIPMAP_LINEAR, GL_NEAREST },
	{ "GL_LINEAR_MIPMAP_LINEAR",   GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR }
};

void GL_TextureMode( const char *string ) {
	int i;

	for ( i = 0; i < 6; ++i ) {
		if ( !Q_stricmp( r_textureModes[i].name, string ) )
			break;
	}
	if ( i == 6 ) {
		ri.Printf( PRINT_ALL, "bad filter name\n" );
		return;
	}

	param          = r_textureModes[i].minimize;
	gl_filter_max  = r_textureModes[i].maximize;

	for ( i = 0; i < tr.numImages; ++i ) {
		image_t *image = tr.images[i];

		if ( image->flags & IMAGE_FLAG_MIPMAP ) {
			GL_Bind( image );
			qglTexParameteri( image->target, GL_TEXTURE_MIN_FILTER , param );
			qglTexParameteri( image->target, GL_TEXTURE_MAG_FILTER , gl_filter_max );
		}
	}
}

void R_SumOfUsedImages( int *imageMemoryOut, unsigned int *lightmapMemoryOut,
                                   unsigned int *textureMemoryOut ) {
	int      i;
	image_t *image;

	if ( r_usedImageFrame != tr.frameCount ) {
		r_usedImageFrame     = tr.frameCount;
		r_usedImageMemory    = 0;
		r_usedLightmapMemory = 0;
		r_usedTextureMemory  = 0;

		for ( i = 0; i < tr.numImages; i++ ) {
			image = tr.images[i];
			if ( image->frameUsed == tr.frameCount || image->frameUsed == tr.frameCount - 1 ) {
				r_usedImageMemory += image->cardMemory;
				if ( image->imageTrack == R_IMAGE_TRACK_LIGHTMAP )
					r_usedLightmapMemory += image->cardMemory;
				r_usedTextureMemory += image->textureMemory;
			}
		}

		if ( com_statmon->integer && r_usedTextureMemory > 0x1400000 )
			StatMon_Warning( 6, 3000, "gfx/2d/warning@textures.jpg" );
	}

	if ( imageMemoryOut )
		*imageMemoryOut = r_usedImageMemory;
	if ( lightmapMemoryOut )
		*lightmapMemoryOut = r_usedLightmapMemory;
	if ( textureMemoryOut )
		*textureMemoryOut = r_usedTextureMemory;
}

static const char *r_imageTrackNames[11] = {
	"misc  ", "debug ", "ui    ", "lmap  ", "effect", "hud   ",
	"vmodel", "model ", "world ", "f/x ", "$tex+?"
};

/* qsort comparator over image indices: sort by imageTrack, then cardMemory */
int imagecompare( const void *a, const void *b ) {
	image_t *imageA = tr.images[ *(const int *)a ];
	image_t *imageB = tr.images[ *(const int *)b ];

	if ( imageA->imageTrack < imageB->imageTrack )
		return -1;
	if ( imageA->imageTrack > imageB->imageTrack )
		return 1;
	return imageA->cardMemory - imageB->cardMemory;
}

int RE_GetImageMemory( void ) {
	return tr.imageMemory;
}

void R_ImageList_f( void ) {
	int          i;
	image_t     *image;
	int          texels;
	int          totalBytes;
	int          trackBytes[11];
	int          sorted[2048];
	const char  *yesno[] = { "no ", "yes" };

	totalBytes = 0;
	memset( trackBytes, 0, sizeof( trackBytes ) );

	for ( i = 0; i < tr.numImages; i++ )
		sorted[i] = i;

	qsort_m( sorted, tr.numImages, sizeof( sorted[0] ), imagecompare );

	ri.Printf( PRINT_ALL, "\n      -w-- -h-- -mm- -if--- wrap- -type- -KB--- --name-------\n" );

	texels = 0;
	for ( i = 0; i < tr.numImages; i++ ) {
		image = tr.images[ sorted[i] ];

		texels += image->uploadWidth * image->uploadHeight;
		ri.Printf( PRINT_ALL, "%4i: %4i %4i  %s  ",
		           sorted[i], image->uploadWidth, image->uploadHeight, yesno[ image->flags & IMAGE_FLAG_MIPMAP ] );

		switch ( (int)image->internalFormat ) {
			case 1:
				ri.Printf( PRINT_ALL, "I    " );
				break;
			case 2:
				ri.Printf( PRINT_ALL, "IA   " );
				break;
			case 3:
				ri.Printf( PRINT_ALL, "RGB  " );
				break;
			case 4:
			case GL_RGBA:
				ri.Printf( PRINT_ALL, "RGBA " );
				break;
			case GL_RGBA8:
				ri.Printf( PRINT_ALL, "RGBA8" );
				break;
			case GL_RGB8:
				ri.Printf( PRINT_ALL, "RGB8 " );
				break;
			case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
			case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
				ri.Printf( PRINT_ALL, "DXT1 " );
				break;
			case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
				ri.Printf( PRINT_ALL, "DXT3 " );
				break;
			case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
				ri.Printf( PRINT_ALL, "DXT5 " );
				break;
			case GL_RGB4_S3TC:
				ri.Printf( PRINT_ALL, "S3TC4" );
				break;
			case GL_RGBA4:
				ri.Printf( PRINT_ALL, "RGBA4" );
				break;
			case GL_RGB5:
				ri.Printf( PRINT_ALL, "RGB5 " );
				break;
			default:
				ri.Printf( PRINT_ALL, "?????" );
				break;
		}

		switch ( image->flags & ( IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T ) ) {
			case 0x00:
				ri.Printf( PRINT_ALL, " repeat " );
				break;
			case IMAGE_FLAG_CLAMP_S:
				ri.Printf( PRINT_ALL, " clampx " );
				break;
			case IMAGE_FLAG_CLAMP_T:
				ri.Printf( PRINT_ALL, " clampy " );
				break;
			case IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T:
				ri.Printf( PRINT_ALL, " clamp  " );
				break;
		}

		ri.Printf( PRINT_ALL, " %s %6.1f %s\n", r_imageTrackNames[ image->imageTrack ], image->cardMemory / 1024.0f, image->imgName );
		totalBytes += image->cardMemory;
		trackBytes[ image->imageTrack ] += image->cardMemory;
	}

	ri.Printf( PRINT_ALL, " ---------\n" );
	ri.Printf( PRINT_ALL, " %i total texels (not including mipmaps)\n", texels );
	ri.Printf( PRINT_ALL, " %i total images\n", tr.numImages );
	ri.Printf( PRINT_ALL, " %.2f MB total image size\n\n", totalBytes / ( 1024.0f * 1024.0f ) );
	for ( i = 0; i < 11; i++ )
		ri.Printf( PRINT_ALL, "%s: %.2f MB\n", r_imageTrackNames[i], trackBytes[i] / ( 1024.0f * 1024.0f ) );
}

void R_LightScaleTexture( unsigned char *pixels, int width, int height,
                                  int onlyGamma, int format ) {
	if ( format != GL_RGBA )
		return;

	if ( onlyGamma ) {
		if ( !glConfig.deviceSupportsGamma ) {
			int   i, c;
			byte *p;

			p = pixels;
			c = width * height;
			for ( i = 0; i < c; i++, p += 4 ) {
				p[0] = s_gammatable[p[0]];
				p[1] = s_gammatable[p[1]];
				p[2] = s_gammatable[p[2]];
			}
		}
	} else {
		int   i, c;
		byte *p;

		p = pixels;
		c = width * height;
		if ( glConfig.deviceSupportsGamma ) {
			for ( i = 0; i < c; i++, p += 4 ) {
				p[0] = s_intensitytable[p[0]];
				p[1] = s_intensitytable[p[1]];
				p[2] = s_intensitytable[p[2]];
			}
		} else {
			for ( i = 0; i < c; i++, p += 4 ) {
				p[0] = s_gammatable[s_intensitytable[p[0]]];
				p[1] = s_gammatable[s_intensitytable[p[1]]];
				p[2] = s_gammatable[s_intensitytable[p[2]]];
			}
		}
	}
}

int GetCardMemoryAmount( int format, int width, int height ) {
	switch ( format ) {
		case 3:
		case 4:
		case GL_RGBA:
		case GL_RGB8:
		case GL_RGBA8:
		case GL_BGR_EXT:
		case GL_BGRA_EXT:
			return 4 * width * height;
		case GL_RGB:
			return ( glConfig.colorBits > 16 ? 4 : 2 ) * width * height;
		case GL_LUMINANCE:
			return width * height;
		case GL_RGB5:
		case GL_RGBA4:
			return 2 * width * height;
		case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
		case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
			return 8 * ( ( width + 3 ) / 4 ) * ( ( height + 3 ) / 4 );
		case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
		case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
			return 16 * ( ( width + 3 ) / 4 ) * ( ( height + 3 ) / 4 );
		default:
			return 0;
	}
}

/* Operates in place, quartering the size of the texture
 * Proper linear filter */
void R_MipMap2( unsigned *in, int inWidth, int inHeight ) {
	int i, j, k;
	byte *outpix;
	int inWidthMask, inHeightMask;
	int total;
	int outWidth, outHeight;
	unsigned *temp;

	outWidth = inWidth >> 1;
	outHeight = inHeight >> 1;
	temp = (unsigned *)ri.Hunk_AllocateTempMemory( outWidth * outHeight * 4 );

	inWidthMask = inWidth - 1;
	inHeightMask = inHeight - 1;

	for ( i = 0 ; i < outHeight ; i++ ) {
		for ( j = 0 ; j < outWidth ; j++ ) {
			outpix = (byte *) ( temp + i * outWidth + j );
			for ( k = 0 ; k < 4 ; k++ ) {
				total =
					1 * ( (byte *)&in[ ( ( i * 2 - 1 ) & inHeightMask ) * inWidth + ( ( j * 2 - 1 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 - 1 ) & inHeightMask ) * inWidth + ( ( j * 2 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 - 1 ) & inHeightMask ) * inWidth + ( ( j * 2 + 1 ) & inWidthMask ) ] )[k] +
					1 * ( (byte *)&in[ ( ( i * 2 - 1 ) & inHeightMask ) * inWidth + ( ( j * 2 + 2 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 ) & inHeightMask ) * inWidth + ( ( j * 2 - 1 ) & inWidthMask ) ] )[k] +
					4 * ( (byte *)&in[ ( ( i * 2 ) & inHeightMask ) * inWidth + ( ( j * 2 ) & inWidthMask ) ] )[k] +
					4 * ( (byte *)&in[ ( ( i * 2 ) & inHeightMask ) * inWidth + ( ( j * 2 + 1 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 ) & inHeightMask ) * inWidth + ( ( j * 2 + 2 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 + 1 ) & inHeightMask ) * inWidth + ( ( j * 2 - 1 ) & inWidthMask ) ] )[k] +
					4 * ( (byte *)&in[ ( ( i * 2 + 1 ) & inHeightMask ) * inWidth + ( ( j * 2 ) & inWidthMask ) ] )[k] +
					4 * ( (byte *)&in[ ( ( i * 2 + 1 ) & inHeightMask ) * inWidth + ( ( j * 2 + 1 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 + 1 ) & inHeightMask ) * inWidth + ( ( j * 2 + 2 ) & inWidthMask ) ] )[k] +
					1 * ( (byte *)&in[ ( ( i * 2 + 2 ) & inHeightMask ) * inWidth + ( ( j * 2 - 1 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 + 2 ) & inHeightMask ) * inWidth + ( ( j * 2 ) & inWidthMask ) ] )[k] +
					2 * ( (byte *)&in[ ( ( i * 2 + 2 ) & inHeightMask ) * inWidth + ( ( j * 2 + 1 ) & inWidthMask ) ] )[k] +
					1 * ( (byte *)&in[ ( ( i * 2 + 2 ) & inHeightMask ) * inWidth + ( ( j * 2 + 2 ) & inWidthMask ) ] )[k];
				outpix[k] = total / 36;
			}
		}
	}

	Com_Memcpy( in, temp, outWidth * outHeight * 4 );
	ri.Hunk_FreeTempMemory( temp );
}

/* In-place quarter-size box filter for single-byte (alpha/luminance) images.
 * 2D path averages each 2x2 block; when one dimension is 1 it averages pairs
 * along the other. */
void R_MipMap8( unsigned char *data, int width, int height ) {
	int            i, j;
	unsigned char *out;
	int            row;

	if ( width == 1 && height == 1 )
		return;

	row = width;
	out = data;
	width >>= 1;
	height >>= 1;

	if ( width && height ) {
		for ( i = 0; i < height; i++, data += row ) {
			for ( j = 0; j < width; j++, out++, data += 2 )
				out[0] = (unsigned char)( ( data[0] + data[1] + data[row] + data[row + 1] ) >> 2 );
		}
	} else {
		width += height;
		for ( i = 0; i < width; i++, out++, data += 2 )
			out[0] = (unsigned char)( ( data[0] + data[1] ) >> 1 );
	}
}

/*
=================
R_MipMap

Quarter one mip level in place and return the start of the next level's
data.  RGBA levels may be replaced by a custom "name#N+1" image; otherwise
they are box filtered (r_simpleMipMaps), optionally weighted toward the
top-left texel by r_weightMipMaps, or 4x4 filtered by R_MipMap2.
=================
*/
byte *R_MipMap( unsigned int format, byte *data,
                                  char *name, int width, int height, int flags ) {
	int               i, j;
	byte  *result;
	int               row;
	float             weight, blend;
	char             *hash;
	char             *p;
	byte  *pic;
	unsigned short  picWidth;
	unsigned short  picHeight;
	int               picFormat;
	int               picHasMipMaps;
	char              tail[64];

	switch ( format ) {
	case GL_RGBA:
		break;
	case GL_LUMINANCE:
		R_MipMap8( data, width, height );
		return data;
	case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
	case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
	case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
	case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
		return &data[ GetCardMemoryAmount( format, width, height ) ];
	default:
		return data;
	}

	hash = strstr( name, "#" );
	if ( hash ) {
		for ( p = hash + 1; isdigit( *p ); p++ )
			;
		strcpy( tail, p );
		*p = 0;
		i = Q_atoi( hash + 1 );
		sprintf( hash + 1, "%i%s", i + 1, tail );

		R_LoadImage( name, (int *)&pic, &picWidth, &picHeight, &picFormat, (unsigned int *)&picHasMipMaps, flags );
		if ( pic ) {
			if ( picWidth == ( width + 1 ) >> 1 && picHeight == ( height + 1 ) >> 1 ) {
				Com_Memcpy( data, pic, 4 * picWidth * picHeight );
				return data;
			}
			ri.Printf( PRINT_WARNING,
			           "WARNING: custom mipmap image '%s' should have dimensions %i x %i instead of %i x %i, refusing to load\n",
			           name, ( width + 1 ) >> 1, ( height + 1 ) >> 1, picWidth, picHeight );
			return 0;
		}
	}

	if ( !r_simpleMipMaps->integer ) {
		R_MipMap2( (unsigned *)data, width, height );
		return data;
	}

	if ( width == 1 && height == 1 )
		return data;

	row = width * 4;
	pic = data;
	width >>= 1;
	height >>= 1;
	result = data;

	if ( width && height ) {
		weight = r_weightMipMaps->value;
		if ( weight <= 0.0f || weight > 1.0f ) {
			for ( i = 0; i < height; i++, data += row ) {
				for ( j = 0; j < width; j++, pic += 4, data += 8 ) {
					byte *secondRow = data + row;
					pic[0] = (byte)( ( data[0] + data[4] + secondRow[0] + secondRow[4] ) >> 2 );
					pic[1] = (byte)( ( data[1] + data[5] + data[row + 1] + data[row + 5] ) >> 2 );
					pic[2] = (byte)( ( data[2] + data[6] + data[row + 2] + data[row + 6] ) >> 2 );
					pic[3] = (byte)( ( data[3] + data[7] + data[row + 3] + data[row + 7] ) >> 2 );
				}
			}
		} else {
			blend = ( 1.0f - weight ) * 0.25f;
			for ( i = 0; i < height; i++, data += row ) {
				for ( j = 0; j < width; j++, pic += 4, data += 8 ) {
					pic[0] = (byte)( ( data[0] + data[4] + data[row + 4] + data[row + 0] ) * blend + data[0] * weight );
					pic[1] = (byte)( ( data[1] + data[5] + data[row + 5] + data[row + 1] ) * blend + data[1] * weight );
					pic[2] = (byte)( ( data[2] + data[6] + data[row + 6] + data[row + 2] ) * blend + data[2] * weight );
					pic[3] = (byte)( ( data[3] + data[7] + data[row + 7] + data[row + 3] ) * blend + data[3] * weight );
				}
			}
		}
		return result;
	}

	width += height;   /* one dimension is already 1: average along the other */
	for ( i = 0; i < width; i++, pic += 4, data += 8 ) {
		pic[0] = (byte)( ( data[0] + data[4] ) >> 1 );
		pic[1] = (byte)( ( data[1] + data[5] ) >> 1 );
		pic[2] = (byte)( ( data[2] + data[6] ) >> 1 );
		pic[3] = (byte)( ( data[3] + data[7] ) >> 1 );
	}
	return result;
}

void R_BlendOverTexture_RGBA(
		byte *pixels,
		int count,
		byte *blendColor ) {
	int i;
	int inverseAlpha;
	int premult[3];

	inverseAlpha = 255 - blendColor[3];
	premult[0] = blendColor[0] * blendColor[3];
	premult[1] = blendColor[1] * blendColor[3];
	premult[2] = blendColor[2] * blendColor[3];

	for ( i = 0; i < count; i++, pixels += 4 ) {
		pixels[0] = (byte)( ( pixels[0] * inverseAlpha + premult[0] ) >> 8 );
		pixels[1] = (byte)( ( pixels[1] * inverseAlpha + premult[1] ) >> 8 );
		pixels[2] = (byte)( ( pixels[2] * inverseAlpha + premult[2] ) >> 8 );
	}
}

/* Blends the two RGB565 endpoint colors of each DXT color block toward
 * blendColor.  For 16-byte blocks the endpoints are swapped back (and the
 * 0/1 indices flipped) when the blend reversed their order. */
void R_BlendOverTexture_S3TC( int pixelCount, const unsigned char *blendColor,
                                      unsigned char *data, int stride ) {
	int alpha;
	int inverseAlpha;
	int premult[3];
	int p, i;
	unsigned short oldColor[2];
	unsigned short newColor[2];
	int r[2], g[2], b[2];

	alpha        = blendColor[3];
	premult[0]   = alpha * ( ( blendColor[0] >> 3 ) << 11 );
	premult[1]   = alpha * ( ( blendColor[1] >> 2 ) << 5 );
	premult[2]   = alpha * ( blendColor[2] >> 3 );
	inverseAlpha = 255 - alpha;

	for ( p = 0; p < pixelCount; p += 16 ) {
		for ( i = 0; i < 2; i++ ) {
			oldColor[i] = ( (unsigned short *)data )[i];
			r[i] = ( ( oldColor[i] & 0xF800 ) * inverseAlpha + premult[0] ) >> 8 & 0xF800;
			g[i] = ( ( oldColor[i] & 0x07E0 ) * inverseAlpha + premult[1] ) >> 8 & 0x07E0;
			b[i] = ( ( oldColor[i] & 0x001F ) * inverseAlpha + premult[2] ) >> 8 & 0x001F;
			newColor[i] = (unsigned short)( g[i] | b[i] | r[i] );
		}
		if ( stride == 8 || ( oldColor[1] < oldColor[0] ) == ( newColor[1] < newColor[0] ) ) {
			( (unsigned short *)data )[0] = newColor[0];
			( (unsigned short *)data )[1] = newColor[1];
		} else {
			( (unsigned short *)data )[0] = newColor[1];
			( (unsigned short *)data )[1] = newColor[0];
			( (unsigned int *)data )[1] ^= ( ~( (unsigned int *)data )[1] >> 1 ) & 0x55555555;
		}
		data += stride;
	}
}

void R_BlendOverTexture(
		unsigned char *pixels,
		int pixelCount,
		unsigned char *blendColor,
		unsigned int format ) {
	switch ( format ) {
		case GL_RGBA:
			R_BlendOverTexture_RGBA( pixels, pixelCount, blendColor );
			break;
		case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:    /* DXT1 */
		case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
			R_BlendOverTexture_S3TC( pixelCount, blendColor, pixels, 8 );
			break;
		case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:    /* DXT3 / DXT5: color block follows the 8-byte alpha block */
		case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
			R_BlendOverTexture_S3TC( pixelCount, blendColor, pixels + 8, 16 );
			break;
	}
}

void R_TexImage2D( unsigned int target, int level,
                           int internalFormat, int width, int height,
                           unsigned int format, const void *pixels ) {
	qglGetError();

	if ( internalFormat >= GL_COMPRESSED_RGB_S3TC_DXT1_EXT && internalFormat <= GL_COMPRESSED_RGBA_S3TC_DXT5_EXT ) {
		qglCompressedTexImage2DARB(
			target, level, internalFormat, width, height, 0,
			GetCardMemoryAmount( internalFormat, width, height ),
			pixels );
	} else {
		qglTexImage2D( target, level, internalFormat, width, height, 0,
		              format, GL_UNSIGNED_BYTE , pixels );
	}

	qglGetError();
}

int PickInternalFormat( const unsigned char *pixels, int format,
                                int width, int height, int flags,
                                int isLightmap ) {
	int count;
	int i;
	int samples;

	if ( format != GL_RGBA  )
		return format;

	if ( isLightmap )
		return GL_RGBA8;

	if ( flags & IMAGE_FLAG_COLOR_DEPTH ) {
		switch ( glConfig.colorBits ) {
		case 32:
			return GL_RGBA;
		case 24:
			return GL_RGB;
		case 15:
		case 16:
			return GL_RGB5;
		default:
			break;
		}
	}

	samples = 3;
	count   = width * height;
	for ( i = 0; i < count; ++i ) {
		if ( pixels[ 4 * i + 3 ] != 0xFF ) {
			samples = 4;
			break;
		}
	}

	if ( samples == 3 ) {
		if ( r_texturebits->integer == 16 )
			return GL_RGB5;
		if ( r_texturebits->integer == 32 )
			return GL_RGB8;
		return 3;
	}
	if ( r_texturebits->integer == 16 )
		return GL_RGBA4;
	if ( r_texturebits->integer == 32 )
		return GL_RGBA8;
	return 4;
}

/*
=================
UploadImage

Upload an image, scaled down if needed, and all its mip levels if it has them.
The card and texture memory totals skip the levels that picmip would have dropped.
=================
*/
int UploadImage( const char *name, unsigned char *pixels,
                         unsigned int textureTarget, unsigned int uploadTarget,
                         unsigned int format, int width, int height,
                         int flags, int isLightmap,
                         unsigned int *internalFormat,
                         unsigned short *uploadWidth,
                         unsigned short *uploadHeight,
                         int *cardMemory, int *textureMemory ) {
	char mipName[ 64 ];
	int  scaledWidth;
	int  scaledHeight;
	int  picmip;
	int  textureMipSkips;
	int  selectedFormat;
	int  mipmap;
	int  levelCost;
	int  level;
	static unsigned char mipBlendColors[16][4] = {
		{   0,   0,   0,   0 },
		{ 255,   0,   0, 128 },
		{   0, 255,   0, 128 },
		{   0,   0, 255, 128 },
		{ 255, 255,   0, 128 },
		{   0, 255, 255, 128 },
		{ 255,   0, 255, 128 },
		{ 255,   0,   0, 128 },
		{   0, 255,   0, 128 },
		{   0,   0, 255, 128 },
		{ 255, 128,   0, 128 },
		{   0, 255, 128, 128 },
		{ 128,   0, 255, 128 },
		{ 255,   0,   0, 128 },
		{   0, 255,   0, 128 },
		{   0,   0, 255, 128 }
	};

	strcpy( mipName, name );
	*cardMemory    = 0;
	*textureMemory = 0;

	if ( !IsPowerOfTwo( width ) || !IsPowerOfTwo( height ) ) {
		ri.Printf( PRINT_WARNING, "WARNING: image '%s' is %i x %i, which is not a power of 2 on both sides\n",
		           name, width, height );
		return 0;
	}

	picmip = R_PicmipForImageFlags( flags );

	if ( flags & IMAGE_FLAG_ALLOW_PICMIP ) {
		textureMipSkips = 2 - picmip < 0 ? 0 : 2 - picmip;
	} else {
		textureMipSkips = 0;
	}

	scaledWidth  = width  >> picmip;
	scaledHeight = height >> picmip;
	while ( scaledWidth > glConfig.maxTextureSize || scaledHeight > glConfig.maxTextureSize ) {
		scaledWidth  >>= 1;
		scaledHeight >>= 1;
	}
	if ( scaledWidth < 1 )
		scaledWidth = 1;
	if ( scaledHeight < 1 )
		scaledHeight = 1;

	selectedFormat = PickInternalFormat( pixels, (int)format, width, height,
	                                     flags, isLightmap );

	if ( scaledWidth == width && scaledHeight == height ) {
		mipmap = flags & IMAGE_FLAG_MIPMAP;
		if ( !( flags & IMAGE_FLAG_MIPMAP ) ) {
			R_TexImage2D( uploadTarget, 0, (unsigned int)selectedFormat,
			              scaledWidth, scaledHeight, format, pixels );

			*uploadWidth    = (unsigned short)scaledWidth;
			*uploadHeight   = (unsigned short)scaledHeight;
			*internalFormat = (unsigned int)selectedFormat;

			levelCost = GetCardMemoryAmount( selectedFormat, scaledWidth, scaledHeight );
			*cardMemory    += levelCost;
			*textureMemory += levelCost;
			goto done;
		}
	} else {
		/* use the normal mip-mapping function to go down from here */
		while ( width > scaledWidth || height > scaledHeight ) {
			pixels = R_MipMap( format, pixels, mipName, width, height, 1 );
			if ( !pixels )
				return 0;

			width  >>= 1;
			height >>= 1;
			if ( width < 1 )
				width = 1;
			if ( height < 1 )
				height = 1;
		}
	}

	R_LightScaleTexture( pixels, scaledWidth, scaledHeight, !( flags & IMAGE_FLAG_MIPMAP ), (int)format );

	*uploadWidth    = (unsigned short)scaledWidth;
	*uploadHeight   = (unsigned short)scaledHeight;
	*internalFormat = (unsigned int)selectedFormat;

	levelCost = GetCardMemoryAmount( selectedFormat, scaledWidth, scaledHeight );
	*cardMemory += levelCost;

	if ( textureMipSkips == 0 ) {
		*textureMemory += levelCost;
	} else if ( flags & IMAGE_FLAG_MIPMAP ) {
		--textureMipSkips;
	} else {
		*textureMemory += levelCost >> ( 2 * textureMipSkips );
	}

	R_TexImage2D( uploadTarget, 0, (unsigned int)selectedFormat,
	              scaledWidth, scaledHeight, format, pixels );

	mipmap = flags & IMAGE_FLAG_MIPMAP;
	if ( flags & IMAGE_FLAG_MIPMAP ) {
		level = 0;

		while ( scaledWidth > 1 || scaledHeight > 1 ) {
			pixels = R_MipMap( format, pixels, mipName, scaledWidth, scaledHeight, 1 );
			if ( !pixels )
				return 0;

			scaledWidth  >>= 1;
			scaledHeight >>= 1;
			if ( scaledWidth < 1 )
				scaledWidth = 1;
			if ( scaledHeight < 1 )
				scaledHeight = 1;

			++level;

			levelCost = GetCardMemoryAmount( selectedFormat, scaledWidth, scaledHeight );
			*cardMemory += levelCost;
			if ( textureMipSkips )
				--textureMipSkips;
			else
				*textureMemory += levelCost;

			if ( r_colorMipLevels->integer )
				R_BlendOverTexture( pixels, scaledWidth * scaledHeight,
				                    mipBlendColors[ level ], format );

			R_TexImage2D( uploadTarget, level, (unsigned int)selectedFormat,
			              scaledWidth, scaledHeight, format, pixels );
		}
	}

done:
	if ( mipmap ) {
		qglTexParameteri( textureTarget, GL_TEXTURE_MIN_FILTER , param );
		qglTexParameteri( textureTarget, GL_TEXTURE_MAG_FILTER , gl_filter_max );
	} else {
		qglTexParameteri( textureTarget, GL_TEXTURE_MIN_FILTER, GL_LINEAR  );
		qglTexParameteri( textureTarget, GL_TEXTURE_MAG_FILTER, GL_LINEAR  );
	}

	GL_CheckErrors( "uploading an image" );
	return 1;
}

image_t *R_AllocImage( const char *name, unsigned int target,
                                int width, int height, unsigned int flags,
                                int imageTrack ) {
	image_t *image;
	int      hash;

	if ( strlen( name ) >= 64 )
		ri.Error( ERR_DROP, "\025R_AllocImage: \"%s\" is too long\n", name );
	if ( tr.numImages == MAX_DRAWIMAGES )
		ri.Error( ERR_DROP, "\025R_AllocImage: MAX_DRAWIMAGES hit\n" );

	tr.images[ tr.numImages ] = (image_t *)ri.Hunk_Alloc( (sizeof( *image )) );
	image = tr.images[ tr.numImages ];
	image->texnum = (unsigned int)tr.numImages + 1024;
	++tr.numImages;

	strcpy( image->imgName, name );
	image->width         = (unsigned short)width;
	image->height        = (unsigned short)height;
	image->flags         = flags;
	image->target        = target;
	image->cardMemory    = 0;
	image->textureMemory = 0;

	hash = generateHashValue( (char *)name );
	image->next = hashTable[ hash ];
	hashTable[ hash ] = image;
	image->imageTrack = imageTrack;
	return image;
}

void R_DeleteImage( image_t *image ) {
	if ( (unsigned int)glState.currenttextures[ glState.currenttmu ] == image->texnum ) {
		qglBindTexture( image->target, 0 );
		glState.currenttextures[ glState.currenttmu ] = 0;
	}
	qglDeleteTextures( 1, &image->texnum );
}

void R_FreeImage( image_t *image ) {
	int hash = generateHashValue( image->imgName );

	hashTable[ hash ] = image->next;
	--tr.numImages;

	if ( (unsigned int)glState.currenttextures[ glState.currenttmu ] == image->texnum ) {
		qglBindTexture( image->target, 0 );
		glState.currenttextures[ glState.currenttmu ] = 0;
	}
	qglDeleteTextures( 1, &image->texnum );
}

#define IMAGE_MAX( a, b ) ( ( a ) > ( b ) ? ( a ) : ( b ) )
#define IMAGE_MIN( a, b ) ( ( a ) < ( b ) ? ( a ) : ( b ) )

int R_CreateImageInternal( image_t *image, const float *colorScale,
                                   unsigned char *pixels,
                                   unsigned int uploadTarget,
                                   unsigned int format ) {
	int isLightmap;
	int cardMemory;
	int textureMemory;
	int i;
	int c;

	isLightmap = 0;
	if ( !strncmp( image->imgName, "*lightmap", 9 ) )
		isLightmap = 1;

	if ( colorScale ) {
		for ( i = 0; i < image->width * image->height; ++i ) {
			for ( c = 0; c < 4; ++c )
				pixels[ 4 * i + c ] = (unsigned char)(int)IMAGE_MIN( 255.0f,
					IMAGE_MAX( 0.0f, (float)pixels[ 4 * i + c ] * colorScale[ c ] ) );
		}
	}

	GL_Bind( image );

	if ( !UploadImage( image->imgName, pixels, image->target, uploadTarget,
	                   format, (int)image->width, (int)image->height,
	                   (int)image->flags, isLightmap,
	                   &image->internalFormat,
	                   &image->uploadWidth, &image->uploadHeight,
	                   &cardMemory, &textureMemory ) ) {
		return 0;
	}

	image->cardMemory    += cardMemory;
	image->textureMemory += textureMemory;
	tr.imageMemory        += cardMemory;

	qglTexParameteri( image->target, GL_TEXTURE_WRAP_S ,
	                 ( image->flags & IMAGE_FLAG_CLAMP_S ) ? GL_CLAMP_TO_EDGE : GL_REPEAT );
	qglTexParameteri( image->target, GL_TEXTURE_WRAP_T ,
	                 ( image->flags & IMAGE_FLAG_CLAMP_T ) ? GL_CLAMP_TO_EDGE : GL_REPEAT );
	return 1;
}

image_t *R_CreateImage( char *name, int flags, int imageTrack,
                           byte *pixels, int width, int height,
                           int format, float *colorScale ) {
	image_t *image = R_AllocImage( name, GL_TEXTURE_2D, width, height, flags, imageTrack );

	if ( flags & IMAGE_FLAG_DELAYED_UPLOAD ) {
		if ( format == GL_RGBA || ( width >= 4 && height >= 4 ) ) {
			image->internalFormat            = format;
			image->link.delayedShader        = 0;
			image->state.delay.group         = tr.delayedImageGroup;
			image->state.delay.groupTriCount = tr.delayedImageGroupTriCount;
			return image;
		}
		image->flags &= ~IMAGE_FLAG_DELAYED_UPLOAD;
		--tr.delayedImageCount;
	}
	if ( !R_CreateImageInternal( image, colorScale, pixels, GL_TEXTURE_2D, format ) ) {
		R_FreeImage( image );
		image = 0;
	}
	return image;
}

/* Transposes one 4x4 DXT1 color block: copies the two endpoint colors and
 * swaps the 2-bit index of pixel (r,c) with pixel (c,r). */
void TransposeDDSBlockDXT1( const unsigned char *src, unsigned char *dst ) {
	*(int *)dst = *(const int *)src;
	dst[4] = (unsigned char)( ( ( ( ( src[7] << 2 ) | ( src[6] & 3 ) ) << 2 | ( src[5] & 3 ) ) << 2 ) | ( src[4] & 3 ) );
	dst[5] = (unsigned char)( ( ( ( ( src[7] & 0xFC ) << 2 ) | ( src[6] & 0x0C ) ) << 2 | ( ( src[4] >> 2 ) & 3 ) ) | ( src[5] & 0x0C ) );
	dst[6] = (unsigned char)( ( ( ( ( src[4] >> 2 ) & 0x0C ) | ( src[5] & 0x30 ) ) >> 2 ) | ( ( src[7] & 0xF0 ) << 2 ) | ( src[6] & 0x30 ) );
	dst[7] = (unsigned char)( ( ( ( ( ( src[4] >> 2 ) | ( src[5] & 0xCF ) ) >> 2 ) | ( src[6] & 0xC3 ) ) >> 2 ) | ( src[7] & 0xC0 ) );
}

/* DXT1 color block at +8, then the 4-bit explicit alpha nibbles transposed. */
void TransposeDDSBlockDXT3( unsigned char *dst, const unsigned char *src ) {
	TransposeDDSBlockDXT1( src + 8, dst + 8 );
	dst[0] = (unsigned char)( ( src[0] & 0x0F ) | ( src[2] << 4 ) );
	dst[1] = (unsigned char)( ( src[6] << 4 ) | ( src[4] & 0x0F ) );
	dst[2] = (unsigned char)( ( src[0] >> 4 ) | ( src[2] & 0xF0 ) );
	dst[3] = (unsigned char)( ( src[4] >> 4 ) | ( src[6] & 0xF0 ) );
	dst[4] = (unsigned char)( ( src[3] << 4 ) | ( src[1] & 0x0F ) );
	dst[5] = (unsigned char)( ( src[7] << 4 ) | ( src[5] & 0x0F ) );
	dst[6] = (unsigned char)( ( src[1] >> 4 ) | ( src[3] & 0xF0 ) );
	dst[7] = (unsigned char)( ( src[5] >> 4 ) | ( src[7] & 0xF0 ) );
}

void TransposeDDSBlockDXT5( const unsigned char *in, unsigned char *out ) {
	/* the sixteen 3-bit alpha indices: rows 0-1 in in[2..4], rows 2-3 in in[5..7] */
	unsigned int bits[4];

	TransposeDDSBlockDXT1( in + 8, out + 8 );

	( (unsigned char *)bits )[0] = in[2];
	( (unsigned char *)bits )[1] = in[3];
	( (unsigned char *)bits )[2] = in[4];
	( (unsigned char *)bits )[4] = in[5];
	( (unsigned char *)bits )[5] = in[6];
	( (unsigned char *)bits )[6] = in[7];

	bits[2] = ( ( ( ( ( bits[1] & 0x38 ) << 6 | ( bits[0] & 0x38 ) ) << 3 | ( bits[1] & 0x38007 ) ) << 6 )
	           | ( ( ( bits[1] & 0x7000 ) | ( ( bits[0] >> 6 ) & 0x1C0 ) ) >> 3 )
	           | ( bits[0] & 0x38007 ) );
	bits[3] = ( ( ( ( ( bits[0] >> 6 ) & 0x7000 ) | ( bits[1] & 0x1C0000 ) ) >> 3 | ( bits[0] & 0xE001C0 ) ) >> 6 )
	           | ( ( bits[1] & 0xE00 ) << 6 | ( bits[0] & 0xE00 ) ) << 3
	           | ( bits[1] & 0xE001C0 );

	out[0] = in[0];
	out[1] = in[1];
	out[2] = ( (unsigned char *)bits )[8];
	out[3] = ( (unsigned char *)bits )[9];
	out[4] = ( (unsigned char *)bits )[10];
	out[5] = ( (unsigned char *)bits )[12];
	out[6] = ( (unsigned char *)bits )[13];
	out[7] = ( (unsigned char *)bits )[14];
}

/* the DDS file header */
typedef struct {
	unsigned int magic;                 /* "DDS " */
	unsigned int size;                  /* 124 */
	unsigned int flags;
	unsigned int height;
	unsigned int width;
	unsigned int pitchOrLinearSize;
	unsigned int depth;
	unsigned int mipMapCount;
	unsigned int reserved1[11];
	unsigned int pixelFormatSize;
	unsigned int pixelFormatFlags;
	unsigned int fourCC;
	unsigned int reserved2[10];
} ddsHeader_t;

void LoadDDS( const char *name, int *pixels, unsigned short *width, unsigned short *height, unsigned int *internalFormat, unsigned int *hasMipmaps, int loadData ) {
	ddsHeader_t *header;
	int fileLen;
	void *fileData;
	int allocIndex;
	int fourCC;
	int ddsWidth;
	unsigned int mipMapCount;
	unsigned int maxDim;
	int fileHandle;
	void *fileBuffer;
	ddsHeader_t headerBuf;

	if ( !loadData ) {
		if ( ri.FS_FOpenFileByMode( name, &fileHandle, 0 ) <= 128 )
			return;
		ri.FS_Read( &headerBuf, 128, fileHandle );
		ri.FS_FCloseFile( fileHandle );
		header = &headerBuf;
	} else {
		fileLen = ( ri.FS_ReadFile( (name), (&fileBuffer) ) );
		fileData = fileBuffer;
		if ( fileLen >= 0 ) {
			allocIndex = numAllocations;
			allocations[numAllocations].kind = 0;
			allocations[allocIndex].memory = fileData;
			numAllocations = allocIndex + 1;
		}
		if ( fileLen <= 128 )
			return;
		header = (ddsHeader_t *)fileData;
	}
	if ( header->magic != 542327876 )
		return;
	fourCC = header->fourCC;
	switch ( fourCC ) {
		case 827611204:
			*internalFormat = GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
			break;
		case 861165636:
			*internalFormat = GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
			break;
		case 894720068:
			*internalFormat = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
			break;
		default:
			return;
	}
	if ( header->size == 124 ) {
		ddsWidth = header->width;
		if ( !IsPowerOfTwo( ddsWidth ) || !IsPowerOfTwo( header->height ) ) {
			ri.Printf( PRINT_WARNING, "WARNING: image '%s' is %i x %i, which is not a power of 2 on both sides\n", name, ddsWidth, header->height );
			*internalFormat = 0;
		} else {
			*hasMipmaps = 0;
			mipMapCount = header->mipMapCount;
			if ( mipMapCount != 0 && mipMapCount != 1 ) {
				maxDim = header->width;
				if ( maxDim <= header->height )
					maxDim = header->height;
				if ( 1 << mipMapCount != 2 * maxDim ) {
					ri.Printf( PRINT_WARNING, "WARNING: image '%s' does not have the correct number of mipmaps", name );
					*internalFormat = 0;
					return;
				}
				*hasMipmaps = 1;
			}
			if ( header->width > 0x8000 || header->height > 0x8000 ) {
				ri.Printf( PRINT_WARNING, "WARNING: image '%s' is greater than %i on one or more axes", name, 0x8000 );
				*internalFormat = 0;
			} else {
				*width = (unsigned short)header->width;
				*height = (unsigned short)header->height;
				if ( loadData )
					*pixels = (int)( header + 1 );
			}
		}
	}
}

#pragma pack( push, 1 )
typedef struct _TargaHeader {
	unsigned char  id_length, colormap_type, image_type;
	unsigned short colormap_index, colormap_length;
	unsigned char  colormap_size;
	unsigned short x_origin, y_origin, width, height;
	unsigned char  pixel_size, attributes;
} TargaHeader;
#pragma pack( pop )

void LoadTGA( const char *name, int *pic, unsigned short *width, unsigned short *height,
                      unsigned int *format, int readMode ) {
	unsigned short columns, rows;
	int            numPixels;
	unsigned char *pixbuf;
	int            row, column;
	unsigned char *buf_p;
	TargaHeader    targa_header;
	unsigned char *targa_rgba;
	int            pixelStride, rowAdvance;

	if ( !readMode ) {
		int f;

		if ( ri.FS_FOpenFileByMode( name, &f, 0 ) < 18 )
			return;
		ri.FS_Read( &targa_header, 18, f );
		ri.FS_FCloseFile( f );
		buf_p = 0;
	} else {
		void *buffer;

		R_ReadFile( name, &buffer );
		if ( !buffer )
			return;
		buf_p = (unsigned char *)buffer;

		targa_header.id_length       = *buf_p++;
		targa_header.colormap_type   = *buf_p++;
		targa_header.image_type      = *buf_p++;
		targa_header.colormap_index  = LittleShort( *(short *)buf_p );
		buf_p += 2;
		targa_header.colormap_length = LittleShort( *(short *)buf_p );
		buf_p += 2;
		targa_header.colormap_size   = *buf_p++;
		targa_header.x_origin        = LittleShort( *(short *)buf_p );
		buf_p += 2;
		targa_header.y_origin        = LittleShort( *(short *)buf_p );
		buf_p += 2;
		targa_header.width           = LittleShort( *(short *)buf_p );
		buf_p += 2;
		targa_header.height          = LittleShort( *(short *)buf_p );
		buf_p += 2;
		targa_header.pixel_size      = *buf_p++;
		targa_header.attributes      = *buf_p++;
	}

	if ( targa_header.image_type != 2 && targa_header.image_type != 10 && targa_header.image_type != 3 )
		ri.Error( ERR_DROP, "\x15" "LoadTGA: Only type 2 (RGB), 3 (gray), and 10 (RGB) TGA images supported\n" );
	if ( targa_header.colormap_type != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadTGA: colormaps not supported\n" );
	if ( ( targa_header.pixel_size != 32 && targa_header.pixel_size != 24 ) && targa_header.image_type != 3 )
		ri.Error( ERR_DROP, "\x15" "LoadTGA: Only 32 or 24 bit images supported (no colormaps)\n" );

	columns   = targa_header.width;
	rows      = targa_header.height;
	numPixels = columns * rows;

	*width  = columns;
	*height = rows;
	*format = GL_RGBA;

	if ( !readMode )
		return;

	if ( targa_header.attributes & 0x20 ) {
		pixelStride = 4;
		rowAdvance = 0;
	} else {
		pixelStride = 4;
		rowAdvance = -columns * 8;
	}

	targa_rgba = (unsigned char *)R_AllocTempMemory( numPixels * 4, "LoadTGA" );
	*pic       = (int)targa_rgba;

	pixbuf = targa_rgba;
	if ( rowAdvance < 0 )
		pixbuf = targa_rgba + ( rows - 1 ) * columns * 4;

	if ( readMode == 2 && *width < *height ) {
		/* sheet load of a tall image: store it transposed (landscape) */
		*width  = rows;
		*height = columns;
		pixbuf  = targa_rgba;
		if ( targa_header.attributes & 0x20 ) {
			pixelStride = rows * 4;
			rowAdvance  = 4 - columns * pixelStride;
		} else {
			pixelStride = rows * 4;
			rowAdvance  = -4 - columns * pixelStride;
			pixbuf      = targa_rgba + 4 * ( rows - 1 );
		}
	}

	if ( targa_header.id_length != 0 )
		buf_p += targa_header.id_length;  /* skip TARGA image comment */

	if ( targa_header.image_type == 2 || targa_header.image_type == 3 ) {
		/* uncompressed RGB or gray scale image */
		for ( row = 0; row < rows; row++ ) {
			for ( column = 0; column < columns; column++ ) {
				unsigned char red, green, blue, alphabyte;

				switch ( targa_header.pixel_size ) {
				case 8:
					blue  = *buf_p++;
					green = blue;
					red   = blue;
					pixbuf[0] = red;
					pixbuf[1] = green;
					pixbuf[2] = blue;
					pixbuf[3] = 255;
					break;
				case 24:
					blue  = *buf_p++;
					green = *buf_p++;
					red   = *buf_p++;
					pixbuf[0] = red;
					pixbuf[1] = green;
					pixbuf[2] = blue;
					pixbuf[3] = 255;
					break;
				case 32:
					blue      = *buf_p++;
					green     = *buf_p++;
					red       = *buf_p++;
					alphabyte = *buf_p++;
					pixbuf[0] = red;
					pixbuf[1] = green;
					pixbuf[2] = blue;
					pixbuf[3] = alphabyte;
					break;
				default:
					ri.Error( ERR_DROP, "\x15" "LoadTGA: illegal pixel_size '%d' in file '%s'\n", targa_header.pixel_size, name );
					break;
				}
				pixbuf += pixelStride;
			}
			pixbuf += rowAdvance;
		}
	} else if ( targa_header.image_type == 10 ) {
		/* run-length encoded RGB images */
		unsigned char red, green, blue, alphabyte, packetHeader, j;
		int           packetSize;

		red       = 0;
		green     = 0;
		blue      = 0;
		alphabyte = 0xff;

		for ( row = 0; row < rows; ) {
			for ( column = 0; column < columns; ) {
				packetHeader = *buf_p++;
				packetSize   = 1 + ( packetHeader & 0x7f );
				if ( packetHeader & 0x80 ) {
					/* run-length packet */
					switch ( targa_header.pixel_size ) {
					case 24:
						blue      = *buf_p++;
						green     = *buf_p++;
						red       = *buf_p++;
						alphabyte = 255;
						break;
					case 32:
						blue      = *buf_p++;
						green     = *buf_p++;
						red       = *buf_p++;
						alphabyte = *buf_p++;
						break;
					default:
						ri.Error( ERR_DROP, "\x15" "LoadTGA: illegal pixel_size '%d' in file '%s'\n", targa_header.pixel_size, name );
						break;
					}

					for ( j = 0; j < packetSize; j++ ) {
						pixbuf[0] = red;
						pixbuf[1] = green;
						pixbuf[2] = blue;
						pixbuf[3] = alphabyte;
						pixbuf += pixelStride;
						column++;
						if ( column == columns ) {
							/* run spans across rows */
							column = 0;
							row++;
							if ( row == rows )
								return;
							pixbuf += rowAdvance;
						}
					}
				} else {
					/* non run-length packet */
					for ( j = 0; j < packetSize; j++ ) {
						switch ( targa_header.pixel_size ) {
						case 24:
							blue  = *buf_p++;
							green = *buf_p++;
							red   = *buf_p++;
							pixbuf[0] = red;
							pixbuf[1] = green;
							pixbuf[2] = blue;
							pixbuf[3] = 255;
							break;
						case 32:
							blue      = *buf_p++;
							green     = *buf_p++;
							red       = *buf_p++;
							alphabyte = *buf_p++;
							pixbuf[0] = red;
							pixbuf[1] = green;
							pixbuf[2] = blue;
							pixbuf[3] = alphabyte;
							break;
						default:
							ri.Error( ERR_DROP, "\x15" "LoadTGA: illegal pixel_size '%d' in file '%s'\n", targa_header.pixel_size, name );
							break;
						}
						pixbuf += pixelStride;
						column++;
						if ( column == columns ) {
							/* pixel packet run spans across rows */
							column = 0;
							row++;
							if ( row == rows )
								return;
							pixbuf += rowAdvance;
						}
					}
				}
			}
		}
	}
}

void LoadJPG( const char *name, unsigned int *pixelsOut, unsigned short *widthOut, unsigned short *heightOut, unsigned int *formatOut, int readMode ) {
	struct jpeg_decompress_struct cinfo;
	struct jpeg_error_mgr         jerr;

	void         *fileBuf;
	JSAMPROW      rowPtr;
	unsigned int  x;
	byte        *out;
	byte        *src;
	int           rowBytes;
	int           j;

	if ( ( ri.FS_ReadFile( (name), (&fileBuf) ) ) >= 0 )
		R_RememberImageAllocation( fileBuf, 0 );
	if ( !fileBuf )
		return;

	cinfo.err = jpeg_std_error( &jerr );

	jpeg_create_decompress( &cinfo );
	CoD_jpeg_mem_src( &cinfo, (const unsigned char *)fileBuf );
	jpeg_read_header( &cinfo, 1 );
	jpeg_start_decompress( &cinfo );

	if ( cinfo.output_width > 0x8000 || cinfo.output_height > 0x8000 ) {
		ri.Printf( PRINT_WARNING, "WARNING: image '%s' is larger than %i on at least one side\n", name, 0x8000 );
		if ( cinfo.mem )
			( *cinfo.mem->self_destruct )( (j_common_ptr)&cinfo );
		return;
	}

	if ( cinfo.output_components != 4 ) {
		ri.Printf( PRINT_WARNING, "WARNING: jpeg image '%s' is not RGB\n", name );
		if ( cinfo.mem )
			( *cinfo.mem->self_destruct )( (j_common_ptr)&cinfo );
		return;
	}

	*widthOut  = (unsigned short)cinfo.output_width;
	*heightOut = (unsigned short)cinfo.output_height;
	*formatOut = GL_RGBA;

	if ( !readMode ) {
		jpeg_destroy_decompress( &cinfo );
		return;
	}

	out        = (byte *)R_AllocTempMemory( 4 * cinfo.output_width * cinfo.output_height, "LoadJPG" );
	*pixelsOut = (unsigned int)out;
	rowBytes   = 4 * cinfo.output_width;

	if ( readMode == 2 && cinfo.output_width < cinfo.output_height ) {
		/* sheet load of a tall image: read each row into a scratch line and store
		   it as a column, so the tile comes out rotated to landscape */
		src = (byte *)_alloca( rowBytes );
		while ( cinfo.output_scanline < cinfo.output_height ) {
			rowPtr = (JSAMPROW)src;
			jpeg_read_scanlines( &cinfo, &rowPtr, 1 );

			for ( x = 0; x < cinfo.output_width; x++ ) {
				out[0] = src[4 * x + 0];
				out[1] = src[4 * x + 1];
				out[2] = src[4 * x + 2];
				out[3] = 0xFF;
				out   += rowBytes;
			}
			out += 4 - cinfo.output_width * rowBytes;
		}
		*widthOut  = (unsigned short)cinfo.output_height;
		*heightOut = (unsigned short)cinfo.output_width;
	} else {
		while ( cinfo.output_scanline < cinfo.output_height ) {
			rowPtr = (JSAMPROW)out;
			jpeg_read_scanlines( &cinfo, &rowPtr, 1 );
			for ( j = 3; j < rowBytes; j += 4 )
				out[j] = 0xFF;
			out += rowBytes;
		}
	}

	jpeg_finish_decompress( &cinfo );
	if ( cinfo.mem )
		( *cinfo.mem->self_destruct )( (j_common_ptr)&cinfo );
}

typedef struct {
	struct jpeg_destination_mgr pub; /* public fields */

	byte *outfile;                   /* target stream */
	int   size;
} my_destination_mgr;

typedef my_destination_mgr *my_dest_ptr;

void init_destination( j_compress_ptr cinfo ) {
	my_dest_ptr dest;
	int bufferSize;

	dest = (my_dest_ptr)cinfo->dest;
	bufferSize = dest->size;
	dest->pub.next_output_byte = dest->outfile;
	dest->pub.free_in_buffer = bufferSize;
}

boolean empty_output_buffer( j_compress_ptr cinfo ) {
	(void)cinfo;
	return TRUE;
}

void jpeg_start_compress( j_compress_ptr cinfo, boolean write_all_tables ) {
	char rawDataIn;

	if ( cinfo->global_state != CSTATE_START ) {
		cinfo->err->msg_code = 17;                         /* JERR_BAD_STATE */
		cinfo->err->msg_parm.i[0] = cinfo->global_state;
		(*cinfo->err->error_exit)((j_common_ptr)cinfo);
	}
	if ( write_all_tables )
		jpeg_suppress_tables( cinfo, FALSE );
	(*cinfo->err->reset_error_mgr)((j_common_ptr)cinfo);
	(*cinfo->dest->init_destination)(cinfo);
	jinit_compress_master( cinfo );
	(*(void (**)(j_compress_ptr))cinfo->master)(cinfo);   /* prepare_for_pass */
	rawDataIn = cinfo->raw_data_in;
	cinfo->next_scanline = 0;
	cinfo->global_state = (rawDataIn != 0) + 101;        /* CSTATE_SCANNING, CSTATE_RAW_OK */
}

unsigned int jpeg_write_scanlines( j_compress_ptr cinfo, JSAMPARRAY scanlines,
                                           unsigned int num_lines ) {
	unsigned int lineCount = num_lines;
	{
		struct jpeg_progress_mgr *progress;
		int result;
		int rowsWritten;

		if ( cinfo->global_state != CSTATE_SCANNING ) {
			cinfo->err->msg_code = 17;                         /* JERR_BAD_STATE */
			cinfo->err->msg_parm.i[0] = cinfo->global_state;
			(*cinfo->err->error_exit)((j_common_ptr)cinfo);
		}
		if ( cinfo->next_scanline >= cinfo->image_height ) {
			cinfo->err->msg_code = 117;                        /* JWRN_TOO_MUCH_DATA */
			(*cinfo->err->emit_message)((j_common_ptr)cinfo, -1);
		}
		progress = cinfo->progress;
		if ( progress ) {
			progress->pass_counter = cinfo->next_scanline;
			cinfo->progress->pass_limit = cinfo->image_height;
			(*cinfo->progress->progress_monitor)((j_common_ptr)cinfo);
		}
		if ( cinfo->master->call_pass_startup )
			(*cinfo->master->pass_startup)(cinfo);
		if ( lineCount > cinfo->image_height - cinfo->next_scanline )
			lineCount = cinfo->image_height - cinfo->next_scanline;
		rowsWritten = 0;
		(*cinfo->main->process_data)(cinfo, scanlines, &rowsWritten, lineCount);
		result = rowsWritten;
		cinfo->next_scanline += rowsWritten;
		return (unsigned int)result;
	}
}

void term_destination( j_compress_ptr cinfo ) {
	my_dest_ptr dest;

	dest = (my_dest_ptr)cinfo->dest;
	hackSize = dest->size - dest->pub.free_in_buffer;
}

void
jpegDest( j_compress_ptr cinfo, unsigned char *buffer, unsigned int bufferSize ) {
	my_dest_ptr dest;

	if ( cinfo->dest == NULL ) {
		cinfo->dest = (struct jpeg_destination_mgr *)
			(*cinfo->mem->alloc_small) ( (j_common_ptr) cinfo, JPOOL_PERMANENT,
			                             SIZEOF( my_destination_mgr ) );
	}

	dest = (my_dest_ptr) cinfo->dest;
	dest->pub.init_destination    = init_destination;
	dest->pub.empty_output_buffer = empty_output_buffer;
	dest->pub.term_destination    = term_destination;
	dest->outfile                  = buffer;
	dest->size               = bufferSize;
}

void SaveJPG( const char *fileName, int quality, int width, unsigned int height, int flipped, const unsigned char *pixels ) {
	struct jpeg_compress_struct cinfo;
	struct jpeg_error_mgr       jerr;
	unsigned char *buffer;
	unsigned int   bufferSize;
	unsigned int   rowBytes;
	JSAMPROW       rowPointer[1];

	cinfo.err = jpeg_std_error( &jerr );
	jpeg_create_compress( &cinfo );

	bufferSize = 4 * height * width;
	buffer = (unsigned char *)ri.Hunk_AllocateTempMemory( bufferSize );
	jpegDest( &cinfo, buffer, bufferSize );

	cinfo.image_width      = width;
	cinfo.image_height     = height;
	cinfo.input_components = 4;
	cinfo.in_color_space   = JCS_RGB;

	jpeg_set_defaults( &cinfo );
	jpeg_set_quality( &cinfo, quality, 1 );
	jpeg_start_compress( &cinfo, 1 );

	rowBytes = 4 * width;
	while ( cinfo.next_scanline < cinfo.image_height ) {
		if ( flipped )
			rowPointer[0] = (JSAMPROW)(pixels + rowBytes * ( cinfo.image_height - 1 - cinfo.next_scanline ));
		else
			rowPointer[0] = (JSAMPROW)(pixels + cinfo.next_scanline * rowBytes);
		jpeg_write_scanlines( &cinfo, rowPointer, 1 );
	}

	jpeg_finish_compress( &cinfo );
	ri.FS_WriteFile( fileName, buffer, hackSize );
	( (*(void (**)(void *))&ri.Hunk_FreeTempMemory)( (buffer) ) );

	if ( cinfo.mem )
		(*cinfo.mem->self_destruct)( (j_common_ptr)&cinfo );
}

/* Encodes the target/flags (and optional color scale or height scale) into a
 * synthetic "$tex_"/"$h2n_" image name. */
char *R_MangleTextureName( int target, int flags, float *colorScale,
                                   const char *name, float heightScale ) {
	char *result;

	if ( flags & IMAGE_FLAG_HEIGHT_TO_NORMAL ) {
		result = va( "$h2n_%s:%x/%x/%g", name, target, flags, heightScale );
	} else if ( !colorScale ) {
		result = va( "$tex_%s:%x/%x", name, target, flags );
	} else if ( *(const unsigned int *)&colorScale[3] != 0x3F800000u ) {
		result = va( "$tex_%s:%x/%x/%g/%g/%g/%g", name, target, flags,
		             colorScale[0], colorScale[1], colorScale[2], colorScale[3] );
	} else {
		if ( colorScale[0] != colorScale[1] || colorScale[0] != colorScale[2] ) {
			result = va( "$tex_%s:%x/%x/%g/%g/%g", name, target, flags,
			             colorScale[0], colorScale[1], colorScale[2] );
		} else if ( *(const unsigned int *)&colorScale[0] != 0x3F800000u ) {
			result = va( "$tex_%s:%x/%x/%g", name, target, flags, colorScale[0] );
		} else {
			result = va( "$tex_%s:%x/%x", name, target, flags );
		}
	}

	if ( strlen( result ) >= 0x40 ) {
		ri.Printf( PRINT_WARNING, "WARNING: mangled name for $texturename + %s is too long\n", name );
		return 0;
	}
	return result;
}

/* Splits a "$tex_<prefix>:<params>" / "$h2n_<prefix>:<params>" instance name:
 * outName = baseName (extension stripped and <prefix> appended when present),
 * then the hex target/flags and the color or height scales from <params>. */
void R_UnmangleTextureName( char *outName, float *colorScale,
                                    const char *baseName, const char *mangledName,
                                    int *outTarget, int *outFlags,
                                    float *outHeightScale ) {
	const char *colon;
	const char *prefix;
	int         prefixLen;
	int         nameLen;
	int         count;

	prefix    = mangledName + 5;
	colon     = strchr( prefix, ':' );
	prefixLen = colon - prefix;
	if ( !prefixLen ) {
		strcpy( outName, baseName );
	} else {
		Com_StripExtension( baseName, outName );
		nameLen = strlen( outName );
		Com_Memcpy( outName + nameLen, prefix, prefixLen );
		outName[ nameLen + prefixLen ] = 0;
	}

	colon++;
	if ( !strncmp( mangledName, "$h2n", 4 ) ) {
		sscanf( colon, "%x/%x/%g", outTarget, outFlags, outHeightScale );
		colorScale[0] = 1.0f;
		colorScale[1] = 1.0f;
		colorScale[2] = 1.0f;
		colorScale[3] = 1.0f;
	} else {
		count = sscanf( colon, "%x/%x/%g/%g/%g/%g", outTarget, outFlags,
		                &colorScale[0], &colorScale[1], &colorScale[2], &colorScale[3] );
		if ( count < 3 )
			colorScale[0] = 1.0f;
		if ( count < 5 ) {
			colorScale[1] = colorScale[0];
			colorScale[2] = colorScale[0];
		}
		if ( count < 6 )
			colorScale[3] = 1.0f;
		*outHeightScale = 1.0f;
	}
}

void R_HeightmapImage( unsigned char *pixels, int width, int height, float heightScale ) {
	float          invScale;
	unsigned char *out;
	int            x, y;
	int            yUp, yDown;
	int            xLeft, xRight;
	int            left, right, up, down, center;
	float          dx, dy, invLen;

	invScale = 1.0f;
	if ( heightScale > 0.0f )
		invScale = 1.0f / heightScale;

	out = (unsigned char *)ri.Hunk_AllocateTempMemory( 4 * width * height );
	for ( y = 0; y < height; y++ ) {
		/* neighbors wrap around */
		yUp   = ( !y ? height : y ) - 1;
		yDown = ( y + 1 == height ) ? 0 : y + 1;
		for ( x = 0; x < width; x++ ) {
			xLeft  = ( !x ? height : x ) - 1;
			xRight = ( x + 1 == height ) ? 0 : x + 1;

			center = 4 * ( y * width + x );
			left   = 4 * ( y * width + xLeft );
			right  = 4 * ( y * width + xRight );
			up     = 4 * ( yUp * width + x );
			down   = 4 * ( yDown * width + x );

			dx = (float)( ( pixels[right + 0] + pixels[right + 1] + pixels[right + 2] ) - ( pixels[left + 0] + pixels[left + 1] + pixels[left + 2] ) ) * ( 1.0f / 1530.0f );
			dy = (float)( ( pixels[down + 0] + pixels[down + 1] + pixels[down + 2] ) - ( pixels[up + 0] + pixels[up + 1] + pixels[up + 2] ) ) * ( 1.0f / 1530.0f );
			invLen = 1.0 / sqrt( dx * dx + dy * dy + invScale * invScale );

			out[center + 0] = (unsigned char)FastRound( ( invLen * dx + 1.0f ) * 127.5f );
			out[center + 1] = (unsigned char)FastRound( ( (float)(invLen * dy) + 1.0f ) * 127.5f );
			out[center + 2] = (unsigned char)FastRound( ( invLen * invScale + 1.0f ) * 127.5f );
			out[center + 3] = pixels[center + 3];
		}
	}
	Com_Memcpy( pixels, out, 4 * width * height );
	( (*(void (**)(void *))&ri.Hunk_FreeTempMemory)( (out) ) );
}

/* In-place transpose of a square RGBA image. */
void R_FlipImageDiagonally( unsigned int *pixels, int height, int width ) {
	int i, j;

	if ( width == height ) {
		for ( i = 1; i < width; ++i ) {
			for ( j = 0; j < i; ++j ) {
				unsigned int tmp = pixels[ j * width + i ];
				pixels[ j * width + i ] = pixels[ i * width + j ];
				pixels[ i * width + j ] = tmp;
			}
		}
	}
}

/* Mirror each row left-to-right. */
void R_FlipImageHorizontally( int width, int height, unsigned int *pixels ) {
	int i, j;

	for ( i = 0; i < height; ++i ) {
		unsigned int *left  = pixels + i * width;
		unsigned int *right = left + width - 1;

		for ( j = 0; j < width / 2; ++j ) {
			unsigned int tmp = left[j];
			left[j]   = right[-j];
			right[-j] = tmp;
		}
	}
}

/* Mirror rows top-to-bottom. */
void R_FlipImageVertically( int height, unsigned int *pixels, int width ) {
	int i, j;
	int lastRow = ( height - 1 ) * width;

	for ( i = 0; i < width; ++i ) {
		unsigned int *top    = pixels + i;
		unsigned int *bottom = top + lastRow;

		for ( j = 0; j < height / 2; ++j ) {
			unsigned int tmp = top[j * width];
			top[j * width]     = bottom[-j * width];
			bottom[-j * width] = tmp;
		}
	}
}

/* Tries <name>.dds, then <name>.tga, then <name>.jpg.  readFlag: 0 = header only,
 * 1 = full load, 2 = sheet load. */
void R_LoadImage( const char *name, int *data, unsigned short *width,
                          unsigned short *height, int *format,
                          unsigned int *hasMipmaps, int readFlag ) {
	char filename[MAX_QPATH];
	int  len;
	int  result = 0;

	*data       = 0;
	*width      = 0;
	*height     = 0;
	*format     = 0;
	*hasMipmaps = 0;

	len = strlen( name );
	if ( len < 5 )
		return;

	if ( len >= 64 )
		ri.Error( ERR_DROP, "\x15" "image name '%s' is longer than %i characters\n", name, 63 );
	if ( name[len - 4] == '.' )
		len -= 4;
	if ( len >= 60 )
		ri.Error( ERR_DROP, "\x15" "image name '%s' with its extension is longer than %i characters\n", name, 63 );

	memcpy( filename, name, len );
	filename[len]     = '.';

	filename[len + 4] = 0;


	filename[len + 1] = 'd';
	filename[len + 2] = 'd';
	filename[len + 3] = 's';
	LoadDDS( filename, data, width, height, format, hasMipmaps, readFlag );
	result = *format;

	if ( !*format ) {
		*hasMipmaps = 1;
		filename[len + 1] = 't';
		filename[len + 2] = 'g';
		filename[len + 3] = 'a';
		LoadTGA( filename, data, width, height, format, readFlag );
		result = *format;

		if ( !*format ) {
			filename[len + 1] = 'j';
			filename[len + 2] = 'p';
			filename[len + 3] = 'g';
			LoadJPG( filename, data, width, height, format, readFlag );
			result = *format;
		}
	}

	if ( *format && !*data )
		++tr.delayedImageCount;

	return;
}

image_t *R_LoadCubeMapImage( const char *name, int flags, int imageTrack,
                                const float *colorScale ) {
	const char    *suffix[6];
	unsigned char *faces[6];
	char           filename[MAX_QPATH];
	image_t       *image;
	unsigned short loadedWidth, loadedHeight;
	int   loadedFormat, loadedSpare;
	int   height, width, format;
	int   face, s, t, i;
	int   len;

	suffix[0] = "rt";
	suffix[1] = "lf";
	suffix[2] = "bk";
	suffix[3] = "ft";
	suffix[4] = "up";
	suffix[5] = "dn";

	if ( !Q_stricmp( name, "$renormalize" ) ) {
		int   axis[6][3];
		float sign[6][3];
		float dir[3];
		float normalized[3];

		axis[0][0] = 0; axis[0][1] = 2; axis[0][2] = 1;
		axis[1][0] = 0; axis[1][1] = 2; axis[1][2] = 1;
		axis[2][0] = 1; axis[2][1] = 0; axis[2][2] = 2;
		axis[3][0] = 1; axis[3][1] = 0; axis[3][2] = 2;
		axis[4][0] = 2; axis[4][1] = 0; axis[4][2] = 1;
		axis[5][0] = 2; axis[5][1] = 0; axis[5][2] = 1;

		sign[0][0] =  1.0f; sign[0][1] = -1.0f; sign[0][2] = -1.0f;
		sign[1][0] = -1.0f; sign[1][1] =  1.0f; sign[1][2] = -1.0f;
		sign[2][0] =  1.0f; sign[2][1] =  1.0f; sign[2][2] =  1.0f;
		sign[3][0] = -1.0f; sign[3][1] =  1.0f; sign[3][2] = -1.0f;
		sign[4][0] =  1.0f; sign[4][1] =  1.0f; sign[4][2] = -1.0f;
		sign[5][0] = -1.0f; sign[5][1] = -1.0f; sign[5][2] = -1.0f;

		flags &= ~( IMAGE_FLAG_MIPMAP | IMAGE_FLAG_ALLOW_PICMIP | IMAGE_FLAG_USE_PICMIP2 );
		width  = 64;
		height = 64;

		for ( face = 0; face < 6; face++ ) {
			faces[face] = (unsigned char *)R_AllocTempMemory( 0x4000, "R_LoadCubeMapImage" );

			dir[ axis[face][0] ] = sign[face][0];

			for ( t = 0; t < 64; t++ ) {
				dir[ axis[face][2] ] = ( (float)( 2 * t + 1 ) * 0.015625f - 1.0f ) * sign[face][2];

				for ( s = 0; s < 64; s++ ) {
					dir[ axis[face][1] ] = ( (float)( 2 * s + 1 ) * 0.015625f - 1.0f ) * sign[face][1];

					VectorNormalize2( dir, normalized );

					faces[face][4 * ( t * 64 + s ) + 0] = (unsigned char)FastRound( ( normalized[0] + 1.0f ) * 127.5f );
					faces[face][4 * ( t * 64 + s ) + 1] = (unsigned char)FastRound( ( normalized[1] + 1.0f ) * 127.5f );
					faces[face][4 * ( t * 64 + s ) + 2] = (unsigned char)FastRound( ( normalized[2] + 1.0f ) * 127.5f );
					faces[face][4 * ( t * 64 + s ) + 3] = 0xFF;
				}
			}
		}
	} else {
		len = strlen( name );
		if ( len + 7 >= 64 ) {
			ri.Printf( PRINT_WARNING, "Cube map name will exceed max qpath\n" );
			return 0;
		}

		strcpy( filename, name );
		strcat( filename, "_**.tga" );
		len++;   /* suffix goes after the '_' */

		width  = 0;
		height = 0;
		format = 0;
		for ( face = 0; face < 6; face++ ) {
			strcpy( filename + len, suffix[face] );

			R_LoadImage( filename, (int *)&faces[face], &loadedWidth, &loadedHeight,
			             &loadedFormat, (unsigned int *)&loadedSpare, 1 );

			if ( !faces[face] )
				return 0;

			if ( face == 0 ) {
				width  = loadedWidth;
				height = loadedHeight;
				format = loadedFormat;
				if ( width != height ) {
					ri.Printf( PRINT_WARNING, "Cube map face images should be square ('%s')\n", filename );
					return 0;
				}
			} else {
				if ( width != loadedWidth || height != loadedHeight ) {
					ri.Printf( PRINT_WARNING, "Cube map face images are not all the same size ('%s')\n", filename );
					return 0;
				}
				if ( format != loadedFormat ) {
					ri.Printf( PRINT_WARNING, "Cube map face images are not all the same format ('%s')\n", filename );
					return 0;
				}
			}
		}


		R_FlipImageDiagonally( (unsigned int *)faces[0], height, width );
		R_FlipImageDiagonally( (unsigned int *)faces[1], height, width );
		R_FlipImageHorizontally( width, height, (unsigned int *)faces[1] );
		R_FlipImageVertically( height, (unsigned int *)faces[1], width );
		R_FlipImageVertically( height, (unsigned int *)faces[2], width );
		R_FlipImageHorizontally( width, height, (unsigned int *)faces[3] );
		R_FlipImageDiagonally( (unsigned int *)faces[4], height, width );
		R_FlipImageDiagonally( (unsigned int *)faces[5], height, width );
	}

	image = R_AllocImage( name, GL_TEXTURE_CUBE_MAP_ARB, width, height, flags | 0x30, imageTrack );

	for ( i = 0; i < 6; i++ ) {
		if ( !R_CreateImageInternal( image, colorScale, faces[i],
		                             GL_TEXTURE_CUBE_MAP_POSITIVE_X_ARB + i, GL_RGBA ) ) {
			R_FreeImage( image );
			return 0;
		}
	}

	return image;
}

image_t *R_FindExistingImage( char *name, int target, int flags, int trackType ) {
	image_t *image = hashTable[ generateHashValue( name ) ];
	int      diff;

	while ( image ) {
		if ( name && image && !Q_stricmp( name, image->imgName ) )
			break;
		image = image->next;
	}
	if ( !image )
		return 0;

	diff = (int)image->flags ^ flags;
	if ( diff
	  && strcmp( name, "*white" )
	  && strcmp( name, "*gray" ) ) {
		if ( diff & IMAGE_FLAG_MIPMAP )
			ri.Printf( PRINT_DEVELOPER, "WARNING: reused image %s with mixed mipmap allowance\n", name );
		if ( diff & IMAGE_FLAG_ALLOW_PICMIP )
			ri.Printf( PRINT_DEVELOPER, "WARNING: reused image %s with mixed picmip allowance\n", name );
		if ( diff & IMAGE_FLAG_USE_PICMIP2 )
			ri.Printf( PRINT_DEVELOPER, "WARNING: reused image %s with mixed picmip type (model / world)\n", name );
		if ( diff & ( IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T ) )
			ri.Printf( PRINT_ALL, "WARNING: reused image %s with mixed clamp modes\n", name );
	}

	if ( image->target != (unsigned int)target )
		ri.Printf( PRINT_WARNING, "ERROR: image '%s' cannot be used in a cube map and in a normal texture", name );

	if ( image->imageTrack != trackType )
		ri.Printf( PRINT_ALL, "WARNING: image '%s' changed type from %s to %s.\n", name,
		           r_imageTrackNames[ image->imageTrack ],
		           r_imageTrackNames[ trackType ] );
	image->imageTrack = trackType;

	return image;
}

/* Reloads a delayed image and uploads it.  If that fails it becomes a copy of the
 * default image. */
void R_LoadSingleDelayedImage( image_t *image ) {
	int             loadedData;
	unsigned short  loadedWidth;
	unsigned short  loadedHeight;
	int             loadedFormat;
	int             hasMipmaps;
	char            savedName[MAX_QPATH];
	image_t        *savedHashNext;

	image->flags &= ~IMAGE_FLAG_DELAYED_UPLOAD;
	image->link.textureSheet   = 0;
	image->state.sheet.x       = 0;
	image->state.sheet.y       = 0;
	image->state.sheet.rotated = 0;
	--tr.delayedImageCount;
	loadedData = 0;
	loadedWidth  = 0;
	loadedHeight = 0;
	loadedFormat = 0;

	R_LoadImage( image->imgName, &loadedData, &loadedWidth, &loadedHeight,
	             &loadedFormat, (unsigned int *)&hasMipmaps, 1 );

	if ( loadedWidth  != image->width
	  || loadedHeight != image->height
	  || loadedFormat != (int)image->internalFormat
	  || ( loadedFormat != GL_RGBA && !hasMipmaps && ( image->flags & IMAGE_FLAG_MIPMAP ) ) ) {
		R_FreeImageAllocations();
		ri.Error(
			ERR_DROP,
			"\x15" "delayed-load image '%s' changed from %ix%i type 0x%04x %s mipmaps to %ix%i type 0x%04x %s mipmaps\n",
			image->imgName,
			loadedWidth,
			loadedHeight,
			loadedFormat,
			( image->flags & IMAGE_FLAG_MIPMAP ) ? "with" : "without",
			image->width,
			image->height,
			image->internalFormat,
			hasMipmaps ? "with" : "without" );
	}

	if ( !R_CreateImageInternal( image, 0, (unsigned char *)loadedData, GL_TEXTURE_2D, loadedFormat ) ) {
		strcpy( savedName, image->imgName );
		savedHashNext = image->next;
		R_DeleteImage( image );
		memcpy( image, tr.defaultImage, sizeof( *image ) );
		strcpy( image->imgName, savedName );
		image->next = savedHashNext;
	}
	R_FreeImageAllocations();
}

/* Loads a delayed image now, or adds it to the current group.  It also has to be
 * loaded if a second shader wants it that can't be merged with the first. */
void R_UpdateDelayLoadImage( image_t *image, shader_t *shader, int forceLoad ) {
	shader_t        *existingShader;
	int              group;
	int              i;

	if ( !( image->flags & IMAGE_FLAG_DELAYED_UPLOAD ) )  /* not delay-loaded */
		return;

	if ( forceLoad ) {
		R_LoadSingleDelayedImage( image );
		return;
	}

	existingShader = image->link.delayedShader;
	if ( shader == existingShader )
		return;

	if ( !existingShader )
		image->link.delayedShader = shader;
	else if ( CompareMergableShaders( shader, existingShader, image, image ) ) {
		R_LoadSingleDelayedImage( image );
		return;
	}

	group = image->state.delay.group;
	if ( group != tr.delayedImageGroup ) {
		for ( i = 0; i < tr.numImages; ++i ) {
			image_t *other = tr.images[i];

			if ( other
			  && ( other->flags & IMAGE_FLAG_DELAYED_UPLOAD )
			  && other->state.delay.group == group )
				other->state.delay.group = tr.delayedImageGroup;
		}
	}
}

image_t *R_FindImageFile( char *name, int target, int flags, int trackType,
                             const float *colorScale, float heightScale ) {
	image_t        *image;
	unsigned short  width;
	unsigned short  height;
	unsigned char  *pic;
	unsigned int    format;
	int             hasMipmaps;

	if ( !name )
		return 0;

	if ( !r_optimize->integer || !r_optimizeTextures->integer )
		flags &= ~IMAGE_FLAG_DELAYED_UPLOAD;

	if ( trackType == 10 ) {
		name = R_MangleTextureName( target, flags, (float *)colorScale, name, heightScale );
		if ( !name )
			return 0;
	}

	image = R_FindExistingImage( name, target, flags, trackType );
	if ( image ) {
		/* not uploaded yet */
		if ( (signed char)image->flags >> 7 ) {
			R_UpdateDelayLoadImage( image, 0, ( flags & IMAGE_FLAG_DELAYED_UPLOAD ) == 0 );
			if ( (signed char)image->flags >> 7 )
				image->state.delay.groupTriCount += tr.delayedImageGroupTriCount;
		} else if ( image->link.delayedShader ) {
			ri.Error( ERR_DROP, "\x15" "tried to load image '%s', which has been merged with other textures, after the map finished loading\n", name );
			return 0;
		}
		return image;
	}

	if ( trackType == 10 ) {
		image = R_AllocImage( name, target, 0, 0, flags, 10 );
	} else if ( target == GL_TEXTURE_2D ) {
		if ( ( flags & IMAGE_FLAG_DELAYED_UPLOAD )
		  && ( ( flags & IMAGE_FLAG_HEIGHT_TO_NORMAL )
		    || ( colorScale
		      && ( colorScale[0] != 1.0f || colorScale[1] != 1.0f
		        || colorScale[2] != 1.0f || colorScale[3] != 1.0f ) ) ) ) {
			flags &= ~IMAGE_FLAG_DELAYED_UPLOAD;
		}

		R_LoadImage( name, (int *)&pic, &width, &height, (int *)&format, (unsigned int *)&hasMipmaps,
		             ( flags & IMAGE_FLAG_DELAYED_UPLOAD ) == 0 );

		if ( !hasMipmaps && ( flags & IMAGE_FLAG_MIPMAP ) ) {
			ri.Printf( PRINT_WARNING, "image '%s' requested mipmaps, but they aren't available\n", name );
			image = 0;
		} else if ( !format ) {
			image = 0;
		} else if ( flags & IMAGE_FLAG_HEIGHT_TO_NORMAL ) {
			switch ( format ) {
			case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
			case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
			case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
			case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
				ri.Printf( PRINT_WARNING, "image '%s': heightToNormal not valid for DDS textures\n", name );
				image = 0;
				break;
			case GL_RGBA:
				if ( !( flags & IMAGE_FLAG_DELAYED_UPLOAD ) )
					R_HeightmapImage( pic, width, height, heightScale );
				image = R_CreateImage( name, flags, trackType, pic, width, height, GL_RGBA, (float *)colorScale );
				break;
			default:
				image = 0;
				break;
			}
		} else {
			image = R_CreateImage( name, flags, trackType, pic, width, height, format, (float *)colorScale );
		}
	} else if ( target == GL_TEXTURE_CUBE_MAP_ARB ) {
		image = R_LoadCubeMapImage( name, flags, trackType, colorScale );
	} else {
		ri.Printf( PRINT_WARNING, "Unknown texture target 0x%04x\n", target );
		image = 0;
	}
	R_FreeImageAllocations();
	return image;
}

/* R_FindImageFile for a mangled "$tex_"/"$h2n_" name; the upload is delayed if it
 * can be. */
image_t *R_FindImageInstance( char *baseName, int trackType, char *mangledName, int disableDelay, shader_t *shader ) {
	float  colorScale[4];
	float  heightScale;
	int    target;
	int    flags;
	char   name[MAX_QPATH];
	float *colorScalePtr;
	image_t *result;

	R_UnmangleTextureName( name, colorScale, baseName, mangledName,
	                       &target, &flags, &heightScale );

	if ( colorScale[0] == 1.0f && colorScale[1] == 1.0f
	  && colorScale[2] == 1.0f && colorScale[3] == 1.0f )
		colorScalePtr = 0;
	else
		colorScalePtr = colorScale;

	if ( disableDelay || !r_optimizeTextures->integer || !r_optimize->integer
	  || ( flags & IMAGE_FLAG_NO_TEXTURE_SHEET ) )
		flags &= ~IMAGE_FLAG_DELAYED_UPLOAD;
	else
		flags |= IMAGE_FLAG_DELAYED_UPLOAD;

	result = R_FindImageFile( name, target, flags, trackType, colorScalePtr, heightScale );
	if ( result )
		R_UpdateDelayLoadImage( result, shader, disableDelay );
	return result;
}

void R_BeginDelayedImageGroup( const char *modelName ) {
	if ( !tr.modelsFinishedLoading ) {
		tr.delayedImageGroup = ++tr.delayedImageGroupSequence;
	} else if ( r_errorOnConflicts->integer && !tr.ignorePrecacheErrorCount ) {
		ri.Error( ERR_DROP, "\x15" "model '%s' not precached\n", modelName );
	}
}

void R_SetImageGroupTriCount( int triCount ) {
	if ( tr.delayedImageGroup )
		tr.delayedImageGroupTriCount = triCount;
}

void R_SetImageGroupTileMode( int tileMode ) {
	if ( tr.delayedImageGroup )
		tr.delayedImageGroupTileMode = tileMode;
}

void R_EndDelayedImageGroup( void ) {
	int result;

	result = 0;
	tr.delayedImageGroup = 0;
	tr.delayedImageGroupTriCount = 0;
}

void CopyImageTileLevel_DXT1( unsigned short imageWidth, unsigned char *dst, const unsigned char *src,
                                      unsigned short x, unsigned short y, unsigned short width, unsigned short height ) {
	unsigned char       *out;
	const unsigned char *in;
	const unsigned char *cursor;
	unsigned short       i;
	unsigned short       j;

	cursor = src;
	out = dst + y * imageWidth / 2 + 2 * x;
	if ( width >= height ) {
		for ( j = 0; j < height; j += 4 ) {
			Com_Memcpy( out, cursor, 2 * width );
			cursor += 2 * width;
			out += 2 * imageWidth;
		}
	} else {
		for ( i = 0; i < width; i += 4 ) {
			in = src + 2 * i;
			for ( j = 0; j < height; j += 4 ) {
				TransposeDDSBlockDXT1( in, out );
				in += 2 * width;
				out += 8;
			}
			out += 2 * ( imageWidth - height );
		}
	}
}

void CopyImageTile_DXT1( const image_t *sheet, unsigned char *dst, const unsigned char *src, int bufferEnd,
                                 unsigned short x, unsigned short y, unsigned short width, unsigned short height ) {
	unsigned short levelWidth;
	unsigned short levelHeight;

	(void)bufferEnd;
	CopyImageTileLevel_DXT1( sheet->width, dst, src, x, y, width, height );
	if ( sheet->flags & IMAGE_FLAG_MIPMAP ) {
		levelWidth  = sheet->width;
		levelHeight = sheet->height;
		do {
			dst += GetCardMemoryAmount( sheet->internalFormat, levelWidth, levelHeight );
			levelWidth >>= 1;
			levelHeight >>= 1;
			src += GetCardMemoryAmount( sheet->internalFormat, width, height );
			x >>= 1;
			width >>= 1;
			height >>= 1;
			y >>= 1;
			if ( x & 3 )
				break;
			if ( y & 3 )
				break;
			CopyImageTileLevel_DXT1( levelWidth, dst, src, x, y, width, height );
		} while ( width > 1 || height > 1 );
	}
}

void CopyImageTileLevel_DXT3( unsigned short imageWidth, unsigned char *dst, const unsigned char *src,
                                      unsigned short x, unsigned short y, unsigned short width, unsigned short height ) {
	unsigned char       *out;
	const unsigned char *in;
	const unsigned char *cursor;
	unsigned short       i;
	unsigned short       j;

	cursor = src;
	out = dst + y * imageWidth + 4 * x;
	if ( width >= height ) {
		for ( j = 0; j < height; j += 4 ) {
			Com_Memcpy( out, cursor, 4 * width );
			cursor += 4 * width;
			out += 4 * imageWidth;
		}
	} else {
		for ( i = 0; i < width; i += 4 ) {
			in = src + 4 * i;
			for ( j = 0; j < height; j += 4 ) {
				TransposeDDSBlockDXT3( out, in );
				in += 4 * width;
				out += 16;
			}
			out += 4 * ( imageWidth - height );
		}
	}
}

void CopyImageTile_DXT3( const image_t *sheet, unsigned char *dst, const unsigned char *src, int bufferEnd,
                                 unsigned short x, unsigned short y, unsigned short width, unsigned short height ) {
	unsigned short levelWidth;
	unsigned short levelHeight;

	(void)bufferEnd;
	CopyImageTileLevel_DXT3( sheet->width, dst, src, x, y, width, height );
	if ( sheet->flags & IMAGE_FLAG_MIPMAP ) {
		levelWidth  = sheet->width;
		levelHeight = sheet->height;
		do {
			dst += GetCardMemoryAmount( sheet->internalFormat, levelWidth, levelHeight );
			levelWidth >>= 1;
			levelHeight >>= 1;
			src += GetCardMemoryAmount( sheet->internalFormat, width, height );
			x >>= 1;
			width >>= 1;
			height >>= 1;
			y >>= 1;
			if ( x & 3 )
				break;
			if ( y & 3 )
				break;
			CopyImageTileLevel_DXT3( levelWidth, dst, src, x, y, width, height );
		} while ( width > 1 || height > 1 );
	}
}

void CopyImageTileLevel_DXT5( unsigned short imageWidth, unsigned char *dst, const unsigned char *src,
                                      unsigned short x, unsigned short y, unsigned short width, unsigned short height ) {
	unsigned char       *out;
	const unsigned char *in;
	const unsigned char *cursor;
	unsigned short       i;
	unsigned short       j;

	cursor = src;
	out = dst + y * imageWidth + 4 * x;
	if ( width >= height ) {
		for ( j = 0; j < height; j += 4 ) {
			Com_Memcpy( out, cursor, 4 * width );
			cursor += 4 * width;
			out += 4 * imageWidth;
		}
	} else {
		for ( i = 0; i < width; i += 4 ) {
			in = src + 4 * i;
			for ( j = 0; j < height; j += 4 ) {
				TransposeDDSBlockDXT5( in, out );
				in += 4 * width;
				out += 16;
			}
			out += 4 * ( imageWidth - height );
		}
	}
}

void CopyImageTile_DXT5( const image_t *sheet, unsigned char *dst, const unsigned char *src, int bufferEnd,
                                 unsigned short x, unsigned short y, unsigned short width, unsigned short height ) {
	unsigned short levelWidth;
	unsigned short levelHeight;

	(void)bufferEnd;
	CopyImageTileLevel_DXT5( sheet->width, dst, src, x, y, width, height );
	if ( sheet->flags & IMAGE_FLAG_MIPMAP ) {
		levelWidth  = sheet->width;
		levelHeight = sheet->height;
		do {
			dst += GetCardMemoryAmount( sheet->internalFormat, levelWidth, levelHeight );
			levelWidth >>= 1;
			levelHeight >>= 1;
			src += GetCardMemoryAmount( sheet->internalFormat, width, height );
			x >>= 1;
			width >>= 1;
			height >>= 1;
			y >>= 1;
			if ( x & 3 )
				break;
			if ( y & 3 )
				break;
			CopyImageTileLevel_DXT5( levelWidth, dst, src, x, y, width, height );
		} while ( width > 1 || height > 1 );
	}
}

void CopyImageTile_RGBA(
		unsigned short height,
		const unsigned char *src,
		unsigned short tileY,
		image_t *sheet,
		unsigned char *dst,
		unsigned short tileX,
		unsigned short width ) {
	unsigned short y;

	dst += 4 * (tileX + sheet->width * tileY);
	for ( y = 0; y < height; y++ ) {
		Com_Memcpy( dst, src, 4 * width );
		src += 4 * width;
		dst += 4 * sheet->width;
	}
}

/* Loads a delayed image into its place on the sheet. */
void LoadImageTile( image_t *image, image_t *sheet, unsigned char *buffer, int bufferEnd,
                           unsigned short slotX, unsigned short slotY ) {
	unsigned char  *loadedPixels;
	unsigned short  loadedWidth;
	unsigned short  loadedHeight;
	unsigned int    loadedFormat;
	int             hasMipmaps;
	int             picmip;

	image->flags &= ~IMAGE_FLAG_DELAYED_UPLOAD;
	image->texnum              = sheet->texnum;
	image->link.textureSheet   = sheet;
	image->state.sheet.x       = slotX;
	image->state.sheet.y       = slotY;
	image->state.sheet.rotated = (unsigned char)( image->width < image->height );
	--tr.delayedImageCount;

	R_LoadImage( image->imgName, (int *)&loadedPixels, &loadedWidth, &loadedHeight,
	             (int *)&loadedFormat, (unsigned int *)&hasMipmaps, 2 );
	if ( !loadedPixels ) {
		ri.Error( ERR_DROP, "\x15" "image '%s' got deleted between initial scan and actual load\n", image->imgName );
		return;
	}

	if ( loadedWidth + loadedHeight != image->width + image->height
	  || ( loadedWidth != image->width && loadedWidth != image->height )
	  || loadedFormat != image->internalFormat
	  || ( loadedFormat != GL_RGBA && !hasMipmaps && ( image->flags & IMAGE_FLAG_MIPMAP ) ) ) {
		ri.Error( ERR_DROP, "\x15" "image '%s' changed between initial scan and actual load\n", image->imgName );
		return;
	}

	picmip = R_PicmipForImageFlags( image->flags );
	if ( picmip ) {
		do {
			if ( loadedWidth <= 4u || loadedHeight <= 4u )
				break;
			loadedPixels = R_MipMap( loadedFormat, loadedPixels, image->imgName,
			                         loadedWidth, loadedHeight, 2 );
			if ( !loadedPixels )
				ri.Error( ERR_DROP, "\x15" "tried to put image '%s' on a texture sheet, but it has an invalid custom mipmap\n", image->imgName );
			loadedWidth  >>= 1;
			loadedHeight >>= 1;
			--picmip;
		} while ( picmip );
	}

	switch ( (int)sheet->internalFormat ) {
		case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
			CopyImageTile_DXT5( sheet, buffer, loadedPixels, bufferEnd, slotX, slotY, loadedWidth, loadedHeight );
			break;
		case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
			CopyImageTile_DXT3( sheet, buffer, loadedPixels, bufferEnd, slotX, slotY, loadedWidth, loadedHeight );
			break;
		case GL_RGBA:
			CopyImageTile_RGBA( loadedHeight, loadedPixels, slotY, sheet, buffer, slotX, loadedWidth );
			break;
		case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
		case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
			CopyImageTile_DXT1( sheet, buffer, loadedPixels, bufferEnd, slotX, slotY, loadedWidth, loadedHeight );
			break;
	}

	R_FreeImageAllocations();
}

/* Loads the images of a group into the sheet.  Siblings as wide as the group are
 * stacked, others are side by side. */
void UploadImageGroup_r( imageGroupNode_t *node, image_t *sheet, unsigned char *buffer, int bufferEnd,
                                 unsigned short x, unsigned short y ) {
	if ( node->next ) {
		if ( node->width == node->u.child->width ) {
			UploadImageGroup_r( node->u.child, sheet, buffer, bufferEnd, x, y );
			UploadImageGroup_r( node->next, sheet, buffer, bufferEnd, x, y + node->u.child->height );
		} else {
			UploadImageGroup_r( node->u.child, sheet, buffer, bufferEnd, x, y );
			UploadImageGroup_r( node->next, sheet, buffer, bufferEnd, x + node->u.child->width, y );
		}
	} else {
		if ( r_debugOptTex->integer )
			ri.Printf(
				PRINT_ALL,
				"  %-36s(%4i,%4i)%4i x %4i from %4i x %4i\n",
				node->u.image->imgName,
				x,
				y,
				node->width,
				node->height,
				node->u.image->width,
				node->u.image->height );
		LoadImageTile( node->u.image, sheet, buffer, bufferEnd, x, y );
	}
}

/* Uploads a single image directly, the images of a group on one "*sheetNNN". */
void UploadImageGroup( int *nodePtr, int groupIndex, int format, int flags ) {
	imageGroupNode_t *node = (imageGroupNode_t *)nodePtr;
	image_t          *sheet;
	int               cardMemory;
	int               w, h;
	unsigned char    *buffer;

	if ( !node->next ) {
		if ( r_debugOptTex->integer )
			ri.Printf(
				PRINT_ALL,
				"image %2i: %4i x %4i from %4i x %4i -- %s\n",
				groupIndex,
				node->width,
				node->height,
				node->u.image->width,
				node->u.image->height,
				node->u.image->imgName );
		R_LoadSingleDelayedImage( node->u.image );
		return;
	}

	if ( r_debugOptTex->integer )
		ri.Printf( PRINT_ALL, "sheet %2i: %4i x %4i\n", groupIndex, node->width, node->height );
	sheet = R_AllocImage( va( "*sheet%03i", groupIndex ), GL_TEXTURE_2D, node->width, node->height, flags, 7 );
	sheet->internalFormat = format;
	cardMemory = GetCardMemoryAmount( format, node->width, node->height );
	if ( format != GL_RGBA && ( sheet->flags & IMAGE_FLAG_MIPMAP ) ) {
		w = node->width;
		h = node->height;
		do {
			do {
				w = ( w + 1 ) >> 1;
				h = ( h + 1 ) >> 1;
				cardMemory += GetCardMemoryAmount( format, w, h );
			} while ( w != 1 );
		} while ( h != 1 );
	}
	buffer = (unsigned char *)ri.Malloc( cardMemory );
	UploadImageGroup_r( node, sheet, buffer, (int)&buffer[cardMemory], 0, 0 );
	if ( format == GL_RGBA && r_debugOptTex->integer )
		SaveJPG( va( "%s.jpg", sheet->imgName + 1 ), 100, sheet->width, sheet->height, 0, buffer );
	R_CreateImageInternal( sheet, 0, buffer, GL_TEXTURE_2D, format );
	ri.Free( buffer );
}

/* Orders two packing nodes by min(width,height), then by width+height, then by
 * triangleCount. */
int compare_mergable_common( unsigned int *nodeA, unsigned int *nodeB ) {
	imageGroupNode_t *n1 = (imageGroupNode_t *)nodeA;
	imageGroupNode_t *n2 = (imageGroupNode_t *)nodeB;
	int min1 = ( n1->width < n1->height ) ? n1->width : n1->height;
	int min2 = ( n2->width < n2->height ) ? n2->width : n2->height;
	int result;

	result = min1 - min2;
	if ( !result ) {
		result = ( n1->width + n1->height ) - ( n2->width + n2->height );
		if ( !result )
			return n1->triangleCount - n2->triangleCount;
	}
	return result;
}

/* qsort comparator over node pointers: group first, then compare_mergable_common. */
int compare_mergable_grouped( const void *a, const void *b ) {
	imageGroupNode_t *n1 = *(imageGroupNode_t **)a;
	imageGroupNode_t *n2 = *(imageGroupNode_t **)b;
	int result = n1->group - n2->group;

	if ( !result )
		return compare_mergable_common( (unsigned int *)n1, (unsigned int *)n2 );
	return result;
}

/* qsort comparator over node pointers that sinks NULL entries to the end,
 * otherwise ordering by compare_mergable_common. */
int compare_mergable_ungrouped( const void *a, const void *b ) {
	imageGroupNode_t *n1 = *(imageGroupNode_t **)a;
	imageGroupNode_t *n2 = *(imageGroupNode_t **)b;

	if ( !n1 )
		return n2 != 0;
	if ( !n2 )
		return -1;
	return compare_mergable_common( (unsigned int *)n1, (unsigned int *)n2 );
}

int PickMergeDirection( imageGroupNode_t **list, int count, int startIndex ) {
	int width;
	int height;
	int i;

	height = list[startIndex]->height;
	width  = list[startIndex]->width;
	if ( width == height )
		return 0;
	if ( width != glConfig.maxTextureSize ) {
		for ( i = startIndex + 1; i < count; ++i ) {
			if ( list[i]->height != height )
				break;
			if ( list[i]->width > 2 * width )
				break;
			if ( list[i]->width == 2 * width ) {
				for ( ; i < count; ++i ) {
					if ( list[i]->height != height )
						break;
				}
				for ( ; i < count; ++i ) {
					if ( list[i]->width >= width || list[i]->height != 2 * height )
						break;
				}
				if ( i < count && list[i]->width == width && list[i]->height == 2 * height )
					return 1;
				return 0;
			}
		}
	}
	return 1;
}

int MergeImageList( imageGroupNode_t *pool, imageGroupNode_t **list, int count, int outIndex ) {
	int                i;
	int                j;

	if ( count == 1 )
		return outIndex;
	for ( i = 1; i < count; ) {
		if ( list[i]->height == glConfig.maxTextureSize )
			return outIndex;
		if ( list[i]->width == list[i - 1]->width && list[i]->height == list[i - 1]->height ) {
			pool[outIndex].u.child       = list[i - 1];
			pool[outIndex].next          = list[i];
			pool[outIndex].group         = list[i]->group;
			pool[outIndex].triangleCount = list[i]->triangleCount + list[i - 1]->triangleCount;
			switch ( PickMergeDirection( list, count, i ) ) {
				case 0:
					pool[outIndex].width  = 2 * list[i]->width;
					pool[outIndex].height = list[i]->height;
					break;
				case 1:
					pool[outIndex].width  = list[i]->width;
					pool[outIndex].height = 2 * list[i]->height;
					break;
			}
			for ( j = i + 1; j < count; j++ ) {
				if ( list[j]->height > pool[outIndex].height
					|| ( list[j]->height == pool[outIndex].height && list[j]->width >= pool[outIndex].width ) )
					break;
				list[j - 2] = list[j];
			}
			list[j - 2] = &pool[outIndex];
			for ( ; j < count; j++ )
				list[j - 1] = list[j];
			list[j - 1] = 0;
			count--;
			outIndex++;
		} else {
			i++;
		}
	}
	return outIndex;
}

int CombineImageGroups( unsigned int *countPtr, unsigned int nodes ) {
	imageGroupNode_t **list = (imageGroupNode_t **)nodes;
	int                i;
	int                j;
	int                keepGroup;
	int                mergeGroup;

	qsort_m( (void *)nodes, *countPtr, sizeof( void * ), compare_mergable_ungrouped );
	while ( *countPtr && !list[*countPtr - 1] )
		--*countPtr;
	for ( i = 1; i < (int)*countPtr; i++ ) {
		if ( list[i]->height == glConfig.maxTextureSize )
			break;
		if ( list[i]->width == list[i - 1]->width && list[i]->height == list[i - 1]->height ) {
			mergeGroup = list[i]->group;
			keepGroup  = list[i - 1]->group;
			for ( j = 0; j < (int)*countPtr; j++ ) {
				if ( list[j]->group == mergeGroup )
					list[j]->group = keepGroup;
			}
			qsort_m( (void *)nodes, *countPtr, sizeof( void * ), compare_mergable_grouped );
			return keepGroup;
		}
	}
	return 0;
}

void MergeAndLoadDelayedImages( image_t **images, int count, int format, int flags ) {
	imageGroupNode_t  *records;
	imageGroupNode_t **list;
	int                i;
	int                picmip;
	int                outIndex;
	int                group;
	int                start;
	int                end;

	if ( r_debugOptTex->integer )
		ri.Printf( PRINT_ALL, "%i groups -> ", count );
	/* n leaves merge into at most n - 1 interior records */
	records = (imageGroupNode_t *)_alloca( ( 2 * count - 1 ) * sizeof( imageGroupNode_t ) );
	list    = (imageGroupNode_t **)_alloca( ( 2 * count - 1 ) * sizeof( imageGroupNode_t * ) );
	for ( i = 0; i < count; i++ ) {
		records[i].u.image       = images[i];
		records[i].next          = 0;
		records[i].group         = images[i]->state.delay.group;
		records[i].triangleCount = images[i]->state.delay.groupTriCount;
		records[i].width  = images[i]->width > images[i]->height ? images[i]->width : images[i]->height;
		records[i].height = images[i]->width + images[i]->height - records[i].width;
		if ( images[i]->flags & IMAGE_FLAG_ALLOW_PICMIP ) {
			for ( picmip = R_PicmipForImageFlags( images[i]->flags ); picmip && records[i].width > 4 && records[i].height > 4; picmip-- ) {
				records[i].width  >>= 1;
				records[i].height >>= 1;
			}
		}
		while ( records[i].width > glConfig.maxTextureSize ) {
			records[i].width  >>= 1;
			records[i].height >>= 1;
		}
		list[i] = &records[i];
	}
	outIndex = count;
	qsort_m( list, count, sizeof( list[0] ), compare_mergable_grouped );
	for ( start = 0; start < count; start = end ) {
		for ( end = start + 1; end < count; end++ ) {
			if ( list[start]->group != list[end]->group )
				break;
		}
		outIndex = MergeImageList( records, &list[start], end - start, outIndex );
	}
	while ( ( group = CombineImageGroups( (unsigned int *)&count, (unsigned int)list ) ) != 0 ) {
		for ( start = 0; list[start]->group != group; start++ )
			;
		for ( end = start + 1; end < count; end++ ) {
			if ( list[start]->group != list[end]->group )
				break;
		}
		outIndex = MergeImageList( records, &list[start], end - start, outIndex );
	}
	if ( r_debugOptTex->integer )
		ri.Printf( PRINT_ALL, "%i groups\n", count );
	for ( i = 0; i < count; i++ )
		UploadImageGroup( (int *)list[i], i, format, flags );
}

/* qsort comparator over image-pointer slots: internalFormat then mipmap flag. */
int compare_image_types( const void *a, const void *b ) {
	image_t *imageA = *(image_t **)a;
	image_t *imageB = *(image_t **)b;
	int result = (int)imageA->internalFormat - (int)imageB->internalFormat;

	if ( !result )
		return ( imageA->flags & IMAGE_FLAG_MIPMAP ) - ( imageB->flags & IMAGE_FLAG_MIPMAP );
	return result;
}

/* Uploads all the delayed images, the ones with the same format and mipmap flag
 * merged into sheets. */
void R_LoadDelayedImages( void ) {
	image_t **delayed;
	int       count;
	int       i;
	int       start;
	int       end;

	tr.delayedImageGroup = 0;
	if ( !tr.delayedImageCount )
		return;

	delayed = (image_t **)_alloca( tr.delayedImageCount * sizeof( image_t * ) );
	count = 0;
	for ( i = 0; i < tr.numImages; i++ ) {
		if ( tr.images[i] && ( tr.images[i]->flags & IMAGE_FLAG_DELAYED_UPLOAD ) )
			delayed[count++] = tr.images[i];
	}

	qsort_m( delayed, count, sizeof( delayed[0] ), compare_image_types );

	for ( start = 0; start < count; start = end ) {
		for ( end = start + 1; end < count; end++ ) {
			if ( delayed[start]->internalFormat != delayed[end]->internalFormat )
				break;
			if ( ( delayed[start]->flags ^ delayed[end]->flags ) & IMAGE_FLAG_MIPMAP )
				break;
		}
		MergeAndLoadDelayedImages( &delayed[start], end - start, delayed[start]->internalFormat,
		                           delayed[start]->flags & IMAGE_FLAG_MIPMAP );
	}

	tr.delayedImageCount = 0;
}

void R_CreateDlightImage( void ) {
	int            x, y;
	int            b;
	unsigned char  data[64][64][4];
	unsigned char  tga[18 + sizeof( data )];   /* header and pixels */
	cvar_t        *radiusCvar;
	cvar_t        *shiftCvar;
	float          shiftSq;
	float          scale;
#ifdef SINGLEPLAYER
	image_t       *image;
#endif

	radiusCvar = ri.Cvar_Get( "r_dlightRadius", "0.1124278", 0 );
	shiftCvar  = ri.Cvar_Get( "r_dlightShift", "0.3162278", 0 );
	shiftSq = (float)shiftCvar->value * shiftCvar->value;
	scale   = 255.0f / ( 1.0f / ( (float)radiusCvar->value * radiusCvar->value + shiftSq )
	                     - 1.0f / ( shiftSq + 1.0f ) );

	for ( x = 0; x < 64; ++x ) {
		for ( y = 0; y < 64; ++y ) {
			b = (int)( scale / ( (float)( ( 31.5f - x ) * ( 31.5f - x ) + ( 31.5f - y ) * ( 31.5f - y ) )
			                     / ( 31.5f * 31.5f ) + shiftSq )
			           - 1.0f / ( shiftSq + 1.0f ) * scale );
			if ( b > 255 )
				b = 255;
			else if ( b < 0 )
				b = 0;
			data[y][x][0] =
			data[y][x][1] =
			data[y][x][2] = (unsigned char)b;
			data[y][x][3] = 255;
		}
	}

#ifdef SINGLEPLAYER
	image = R_AllocImage( "*dlight", GL_TEXTURE_2D, 64, 64, IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T, 0 );
	if ( !R_CreateImageInternal( image, 0, (unsigned char *)data, GL_TEXTURE_2D, GL_RGBA ) ) {
		R_FreeImage( image );
		image = 0;
	}
	tr.dlightImage = image;
#else
	tr.dlightImage = R_CreateImage( "*dlight", IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T, 0, (unsigned char *)data, 64, 64, GL_RGBA, 0 );
#endif

	if ( radiusCvar->modificationCount > 1 || shiftCvar->modificationCount > 1 ) {
		memset( tga, 0, 18 );
		tga[2]  = 2;    /* uncompressed true-color */
		tga[12] = 64;   /* width */
		tga[13] = 0;
		tga[14] = 64;   /* height */
		tga[15] = 0;
		tga[16] = 32;   /* bits per pixel */
		memcpy( tga + 18, data, sizeof( data ) );
		ri.FS_WriteFile( "dlight.tga", tga, sizeof( tga ) );
	}
}

/* the default image will be a box, to allow you to see the mapping coordinates */
void R_CreateDefaultImage( void ) {
	int           x;
	unsigned char data[16][16][4];
	image_t      *image;

	memset( data, 32, sizeof( data ) );
	for ( x = 0; x < 16; ++x ) {
		data[0][x][0] =
		data[0][x][1] =
		data[0][x][2] = 0;
		data[0][x][3] = 255;

		data[15][x][0] =
		data[15][x][1] =
		data[15][x][2] = 0;
		data[15][x][3] = 255;

		data[x][0][0] =
		data[x][0][1] =
		data[x][0][2] = 0;
		data[x][0][3] = 255;

		data[x][15][0] =
		data[x][15][1] =
		data[x][15][2] = 0;
		data[x][15][3] = 255;
	}

	image = R_AllocImage( "*default", GL_TEXTURE_2D, 16, 16, IMAGE_FLAG_MIPMAP, 0 );
	if ( !R_CreateImageInternal( image, 0, (unsigned char *)data, GL_TEXTURE_2D, GL_RGBA ) ) {
		R_FreeImage( image );
		image = 0;
	}
	tr.defaultImage = image;
}

/* Rounds size up to the next power of two (>= 1). */
int SmallestTextureSizeFitting( int size ) {
	int result = 1;

	for ( --size; size; size >>= 1 )
		result <<= 1;
	return result;
}

/* Full-white capture image sized to the next power of two on each axis. */
void R_CreateScreenImage( void ) {
	int      width  = SmallestTextureSizeFitting( glConfig.vidWidth );
	int      height = SmallestTextureSizeFitting( glConfig.vidHeight );
	int     *pixels;
	image_t *image;

	pixels = (int *)ri.Hunk_AllocateTempMemory( 4 * width * height );
	Com_Memset( pixels, 255, 4 * width * height );

	image = R_AllocImage( "*screen", GL_TEXTURE_2D, width, height, IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T | IMAGE_FLAG_COLOR_DEPTH, 0 );
	if ( !R_CreateImageInternal( image, 0, (unsigned char *)pixels, GL_TEXTURE_2D, GL_RGBA ) ) {
		R_FreeImage( image );
		image = 0;
	}
	tr.screenImage       = image;
	tr.screenImageWidth  = width;
	tr.screenImageHeight = height;
	ri.Hunk_FreeTempMemory( pixels );
}

/* Creates the *default / *white / *identityLight / *gray images, 32 *scratch
 * images, the *dlight image and the *screen image. */
void R_CreateBuiltinImages( void ) {
	int           x, y;
	unsigned char data[16][16][4];
	image_t      *image;

	R_CreateDefaultImage();

	/* we use a solid white image instead of disabling texturing */
	memset( data, 255, sizeof( data ) );
	image = R_AllocImage( "*white", GL_TEXTURE_2D, 8, 8, 0, 0 );
	if ( !R_CreateImageInternal( image, 0, (unsigned char *)data, GL_TEXTURE_2D, GL_RGBA ) ) {
		R_FreeImage( image );
		image = 0;
	}
	tr.whiteImage = image;

	/* with overbright bits active, we need an image which is some fraction of full color,
	 * for default lightmaps, etc */
	for ( x = 0; x < 16; ++x ) {
		for ( y = 0; y < 16; ++y ) {
			data[y][x][0] =
			data[y][x][1] =
			data[y][x][2] = (unsigned char)tr.identityLightByte;
			data[y][x][3] = 255;
		}
	}
	image = R_AllocImage( "*identityLight", GL_TEXTURE_2D, 8, 8, 0, 0 );
	if ( !R_CreateImageInternal( image, 0, (unsigned char *)data, GL_TEXTURE_2D, GL_RGBA ) ) {
		R_FreeImage( image );
		image = 0;
	}
	tr.identityLightImage = image;

	memset( data, 0xC0, sizeof( data ) );
	image = R_AllocImage( "*gray", GL_TEXTURE_2D, 8, 8, 0, 0 );
	if ( !R_CreateImageInternal( image, 0, (unsigned char *)data, GL_TEXTURE_2D, GL_RGBA ) ) {
		R_FreeImage( image );
		image = 0;
	}
	tr.grayImage = image;

	/* scratchimage is usually used for cinematic drawing */
	for ( x = 0; x < 32; ++x ) {
		image = R_AllocImage( "*scratch", GL_TEXTURE_2D, 16, 16, IMAGE_FLAG_ALLOW_PICMIP | IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T, 0 );
		if ( !R_CreateImageInternal( image, 0, (unsigned char *)data, GL_TEXTURE_2D, GL_RGBA ) ) {
			R_FreeImage( image );
			image = 0;
		}
		tr.scratchImage[x] = image;
	}

	R_CreateDlightImage();
	R_CreateScreenImage();
}

/* Builds the gamma and intensity lookup tables from r_overBrightBits / r_gamma /
 * r_intensity, and sets the hardware gamma if there is any. */
void R_SetColorMappings( void ) {
	int   i, j;
	float g;
	int   inf;
	int   shift;

#ifdef SINGLEPLAYER
	tr.overbrightBits = r_overBrightBits->integer;
	if ( !glConfig.deviceSupportsGamma )
		tr.overbrightBits = 0;
	if ( !glConfig.isFullscreen )
		tr.overbrightBits = 0;

	if ( glConfig.colorBits > 16 ) {
		if ( tr.overbrightBits > 2 )
			tr.overbrightBits = 2;
	} else {
		if ( tr.overbrightBits > 1 )
			tr.overbrightBits = 1;
	}
	if ( tr.overbrightBits < 0 )
		tr.overbrightBits = 0;
#else
	/* one overbright bit at most, and only with fullscreen hardware gamma */
	tr.overbrightBits = 0;
	if ( glConfig.deviceSupportsGamma && glConfig.isFullscreen && r_overBrightBits->integer )
		tr.overbrightBits = 1;
#endif

	tr.identityLight     = 1.0f / ( 1 << tr.overbrightBits );
	tr.identityLightByte = (unsigned char)(int)( 255 * tr.identityLight );

	if ( r_intensity->value <= 1 )
		ri.Cvar_Set( "r_intensity", "1" );

	if ( r_gamma->value < 0.5f )
		ri.Cvar_Set( "r_gamma", "0.5" );
	else if ( r_gamma->value > 3.0f )
		ri.Cvar_Set( "r_gamma", "3.0" );

	g = r_gamma->value;

	shift = tr.overbrightBits;

	for ( i = 0; i < 256; ++i ) {
		if ( g == 1 )
			inf = i;
		else
			inf = (int)( 255 * pow( (float)i / 255.0f, 1.0f / (float)g ) + 0.5f );
		inf <<= shift;
		if ( inf < 0 )
			inf = 0;
		if ( inf > 255 )
			inf = 255;
		s_gammatable[i] = (unsigned char)inf;
	}

	for ( i = 0; i < 256; ++i ) {
		j = (int)( (float)i * r_intensity->value );
		if ( j > 255 )
			j = 255;
		s_intensitytable[i] = (unsigned char)j;
	}

	if ( glConfig.deviceSupportsGamma )
		GLimp_SetGamma( (unsigned char *)s_gammatable,
		                (unsigned char *)s_gammatable,
		                (unsigned char *)s_gammatable );
}

void R_InitImages( void ) {
	memset( hashTable, 0, sizeof( hashTable ) );
	R_SetColorMappings();
	R_CreateBuiltinImages();
}

void R_DeleteTextures( void ) {
	int i;

	for ( i = 0; i < tr.numImages; ++i )
		qglDeleteTextures( 1, &tr.images[i]->texnum );
	memset( tr.images, 0, MAX_DRAWIMAGES * sizeof( image_t * ) );
	memset( glState.currenttextures, 0, sizeof( glState.currenttextures ) );
	if ( qglBindTexture ) {
		if ( qglActiveTextureARB ) {
			GL_SelectTexture( 1 );
			qglBindTexture( GL_TEXTURE_2D, 0 );
			GL_SelectTexture( 0 );
			qglBindTexture( GL_TEXTURE_2D, 0 );
		} else {
			qglBindTexture( GL_TEXTURE_2D, 0 );
		}
	}
}


/* return a shader index for a given model's surface
 * if the surface's shader is lightmapped, a copy without the lightmap is used instead */
int RE_GetShaderFromModel( int modelIndex, int surfaceNum ) {
	model_t     *model;
	bmodel_t    *bmodel;
	msurface_t  *surfaces;
	msurface_t  *surf;
	shader_t    *shader;
	image_t     *image;
	int          mipmapAllowed;
	int          hash;

	if ( surfaceNum < 0 )
		surfaceNum = 0;
	model = R_GetModelByHandle( modelIndex );
	if ( !model || !( bmodel = model->bmodel ) || !( surfaces = bmodel->firstSurface ) )
		return 0;
	if ( surfaceNum >= bmodel->numSurfaces )
		surfaceNum = 0;
	surf = &surfaces[ surfaceNum ];

	shader = surf->shader;
	if ( shader->lightmapIndex > -1 ) {
		mipmapAllowed = 1;
		hash = generateHashValue( surf->shader->name );
		for ( image = hashTable[ hash ]; image; image = image->next ) {
			if ( !strcmp( surf->shader->name, image->imgName ) ) {
				mipmapAllowed = image->flags & IMAGE_FLAG_MIPMAP;
				break;
			}
		}

		shader = R_FindShader( surf->shader->name, -1, mipmapAllowed, 8 );
		shader->stages[0]->rgbGen = CGEN_LIGHTING_DIFFUSE;
		shader->stages[0]->stateBits = GLS_DEPTHMASK_TRUE | GLS_LIGHTING;
	}
	return shader->index;
}

/* the image with a GL texture number (texnums start at 1024) */
image_t *R_ImageForTexnum( int texnum ) {
	return tr.images[ texnum - 1024 ];
}
