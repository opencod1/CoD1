#include "../qcommon/qcommon.h"
#include "tr_local.h"

int s_fftBitReverse[256];
int s_waterCount;


/* ------------------------------------------------------------------------- *
 *  The animated-water shader deforms a heightfield with an inverse FFT of a
 *  Phillips-style ocean spectrum, then bakes the result into a normal map that
 *  is re-uploaded each frame.
 * ------------------------------------------------------------------------- */

/* 256 { cos, sin } twiddle pairs, angle step 2*pi/256. */
static complex_t s_fftTwiddle[256];

/* the cached water maps */
static water_t s_water[16];

/*
=================
FFT_Init

Build the two lookup tables the FFT needs: the 8-bit bit-reversal permutation
and the twiddle-factor circle (angle step 2*pi/256).
=================
*/
void FFT_Init( void ) {
	int i;
	int bit;

	for ( i = 0; i < 256; ++i ) {
		s_fftBitReverse[i] = 0;
		for ( bit = 0; bit < 8; ++bit ) {
			if ( ( i & ( 1 << bit ) ) != 0 )
				s_fftBitReverse[i] |= 1 << ( 7 - bit );
		}

		SinCos( i * ( 2.0f * M_PI / 256.0f ), &s_fftTwiddle[i].imag, &s_fftTwiddle[i].real );
	}
}

/*
=================
FFT

In-place inverse FFT over count = 1 << bits complex samples spaced stride
apart.  count must be at least 4.
=================
*/
void FFT( int bits, complex_t *data, int stride ) {
	int            shift;          /* 8 - bits, then the twiddle shift */
	int            count;
	int            span;
	int            i;
	int            twiddleIndex;
	int            doubleSpan;
	complex_t twiddle;

	count = 1 << bits;
	shift = 8 - bits;

	/* ---- bit-reversal reorder ---- */
	for ( i = 0; i < count; ++i ) {
		int reversed = s_fftBitReverse[i] >> shift;

		if ( reversed < i ) {
			complex_t tmp      = data[i * stride];
			data[i * stride]        = data[reversed * stride];
			data[reversed * stride] = tmp;
		}
	}

	/* ---- radix-4 first pass ---- */
	__asm
	{
		mov     eax, stride
		mov     edi, data
		mov     ecx, count
		lea     eax, [eax*8]
		shr     ecx, 2
		lea     esi, [edi+eax]
	radix4:
		fld     dword ptr [edi+4]
		fld     dword ptr [edi+eax*2]
		fld     dword ptr [edi+eax*2+4]
		fld     dword ptr [edi]
		fld     dword ptr [edi]
		fld     dword ptr [edi+eax*2]
		fxch    st(1)
		fadd    dword ptr [esi]
		fxch    st(1)
		fadd    dword ptr [esi+eax*2]
		fld     st(1)
		fld     st(1)
		faddp   st(1), st
		fxch    st(2)
		fsubrp  st(1), st
		fxch    st(1)
		fstp    dword ptr [edi]
		fstp    dword ptr [edi+eax*2]
		fld     dword ptr [edi+4]
		fld     dword ptr [edi+eax*2+4]
		fxch    st(1)
		fadd    dword ptr [esi+4]
		fxch    st(1)
		fadd    dword ptr [esi+eax*2+4]
		fld     st(1)
		fld     st(1)
		faddp   st(1), st
		fxch    st(2)
		fsubrp  st(1), st
		fxch    st(1)
		fstp    dword ptr [edi+4]
		fstp    dword ptr [edi+eax*2+4]
		fsubr   dword ptr [esi]
		fxch    st(1)
		fsubr   dword ptr [esi+eax*2+4]
		fld     st(1)
		fld     st(1)
		fsubp   st(1), st
		fxch    st(2)
		faddp   st(1), st
		fxch    st(1)
		fstp    dword ptr [esi]
		fxch    st(1)
		fsubr   dword ptr [esi+eax*2]
		fxch    st(1)
		fstp    dword ptr [esi+eax*2]
		fxch    st(1)
		fsubr   dword ptr [esi+4]
		fld     st(1)
		fld     st(1)
		faddp   st(1), st
		fxch    st(2)
		fsubp   st(1), st
		fxch    st(1)
		fstp    dword ptr [esi+4]
		fstp    dword ptr [esi+eax*2+4]
		dec     ecx
		lea     edi, [edi+eax*4]
		lea     esi, [esi+eax*4]
		jne     radix4
	}

	/* ---- radix-2 combine passes ---- */
	span  = 4;
	shift = 5;
	while ( span < count ) {
		doubleSpan = 2 * span;
		for ( twiddleIndex = 0; twiddleIndex < span; ++twiddleIndex ) {
			unsigned index;

			twiddle = s_fftTwiddle[twiddleIndex << shift];
			for ( index = twiddleIndex * stride; index < (unsigned)( count * stride ); index += doubleSpan * stride ) {
				complex_t *upper = &data[index + span * stride];
				float           productReal      = twiddle.real * upper->real - twiddle.imag * upper->imag;
				float           productImaginary = twiddle.real * upper->imag;

				productImaginary += twiddle.imag * upper->real;

				upper->real            = data[index].real - productReal;
				upper->imag       = data[index].imag - productImaginary;
				data[index].real      += productReal;
				data[index].imag += productImaginary;
			}
		}

		span = doubleSpan;
		--shift;
	}
}

/*
=================
GaussianRandom

Marsaglia polar method: two standard normals from rejection-sampled points
in the unit disc.
=================
*/
void GaussianRandom( float *real, float *imaginary ) {
	float  x;
	float y;
	float radiusSquared;
	float scale;

	do {
		x = 2.0f * ( rand() / 32768.0f ) - 1.0f;
		y = 2.0f * ( rand() / 32768.0f ) - 1.0f;
		radiusSquared = y * y + x * x;
	} while ( radiusSquared > 1.0f );

	scale      = sqrt( log( radiusSquared ) * -2.0 / radiusSquared );
	*real      = x * scale;
	*imaginary = scale * y;
}

#define R_WaterExp( x ) exp( x )

/*
======================
PickWaterFrequencies

Fill the map's h0(k) spectrum and per-bin angular frequency from a
Phillips-style ocean spectrum shaped by wind speed/direction.
======================
*/
void PickWaterFrequencies( water_t *waterMap ) {
	int   textureWidth  = waterMap->M;
	int   textureHeight = waterMap->N;
	float windLengthScaleSquared;
	float rowWaveStep;
	float columnWaveStep;
	int   frequencyIndex = 0;
	int   row, column;

	windLengthScaleSquared = waterMap->windvel * waterMap->windvel / waterMap->gravity
	                       * ( waterMap->windvel * waterMap->windvel );
	rowWaveStep    = ( 2.0f * M_PI ) / ( textureHeight * waterMap->Lx );
	columnWaveStep = ( 2.0f * M_PI ) / ( textureWidth  * waterMap->Lz );

	for ( row = -waterMap->N / 2; row < waterMap->N / 2; ++row ) {
		float rowWaveNumber = row * rowWaveStep;

		for ( column = -waterMap->M / 2; column < waterMap->M / 2; ++column ) {
			float  columnWaveNumber = column * columnWaveStep;
			float  rowWaveNumberSquared;
			float waveNumberSquared;
			float  angularFrequencySquared;
			float windDotWave;
			complex_t gaussian;

			GaussianRandom( &gaussian.real, &gaussian.imag );

			rowWaveNumberSquared    = rowWaveNumber * rowWaveNumber;
			waveNumberSquared       = columnWaveNumber * columnWaveNumber + rowWaveNumberSquared;
			angularFrequencySquared = sqrt( waveNumberSquared ) * waterMap->gravity;
			windDotWave             = columnWaveNumber * waterMap->winddir[1]
			                        + rowWaveNumber    * waterMap->winddir[0];

			if ( windDotWave <= 0.0f ) {
				waterMap->H0[frequencyIndex].real      = 0.0f;
				waterMap->H0[frequencyIndex].imag = 0.0f;
				waterMap->wTerm[frequencyIndex]           = 0.0f;
			} else {
				float phillips;
				float scale;

				phillips = R_WaterExp( -1.0f / ( waveNumberSquared * windLengthScaleSquared ) ) * waterMap->amplitude
				         / ( waveNumberSquared * waveNumberSquared * waveNumberSquared )
				         * ( windDotWave * windDotWave );
				scale    = sqrt( phillips * 0.5f ) * waterMap->amplitude;

				waterMap->H0[frequencyIndex].real      = gaussian.real * scale;
				waterMap->H0[frequencyIndex].imag = gaussian.imag * scale;
				waterMap->wTerm[frequencyIndex]           = sqrt( angularFrequencySquared );
			}

			++frequencyIndex;
		}
	}
}

/*
========================
WaterFrequenciesAtTime

Rotate each spectrum bin by its phase at timeSeconds, sampling tr.sinTable
(the +255 offset gives the cosine term for the real part).
========================
*/
void WaterFrequenciesAtTime( complex_t *frequencies, water_t *waterMap, float timeSeconds ) {
	int index = 0;
	int row, column;

	for ( row = -waterMap->N / 2; row < waterMap->N / 2; ++row ) {
		for ( column = -waterMap->M / 2; column < waterMap->M / 2; ++column ) {
			if ( waterMap->wTerm[index] == 0.0f ) {
				frequencies[index].real      = 0.0f;
				frequencies[index].imag = 0.0f;
			} else {
				int sineIndex   = myftol( timeSeconds * waterMap->wTerm[index] * ( FUNCTABLE_SIZE / ( 2.0f * M_PI ) ) ) & 0x3FF;
				int cosineIndex = ( sineIndex + 255 ) & 0x3FF;

				frequencies[index].real      = tr.sinTable[cosineIndex] * waterMap->H0[index].real;
				frequencies[index].imag = tr.sinTable[sineIndex]   * waterMap->H0[index].imag;
			}

			++index;
		}
	}
}

/*
================================
WaterAmplitudesFromFrequencies

Inverse-transform the time-rotated spectrum into a spatial heightfield: an
FFT along every row, then along every column.
================================
*/
void WaterAmplitudesFromFrequencies( water_t *waterMap, complex_t *amplitudes ) {
	int rowLog2;       /* log2(textureHeight) */
	int columnLog2;    /* log2(textureWidth)  */
	int i;

	rowLog2 = 0;
	while ( waterMap->N != ( 1 << rowLog2 ) )
		++rowLog2;
	columnLog2 = 0;
	while ( waterMap->M != ( 1 << columnLog2 ) )
		++columnLog2;

	for ( i = 0; i < waterMap->N; ++i )
		FFT( columnLog2, amplitudes + i * waterMap->M, 1 );

	for ( i = 0; i < waterMap->M; ++i )
		FFT( rowLog2, amplitudes + i, waterMap->M );
}

/*
============================
WaterNormalsFromAmplitudes

Turn the heightfield into a packed RGBA normal map.
============================
*/
void WaterNormalsFromAmplitudes( unsigned int *normalPixels, complex_t *amplitudes, water_t *waterMap ) {
	int   currentIndex;
	int   previousColumnIndex;
	int   texelCount;
	int   previousRowIndex;
	int   row;
	float normalScale;
	float normalZSquared;
	int   textureWidth;
	int   component;
	int   texelMask;
	int   index;

	texelCount     = waterMap->M * waterMap->N;
	normalZSquared = (int)( (unsigned)texelCount * (unsigned)texelCount );
	textureWidth   = waterMap->M;
	normalScale    = 127.0f;

	/* collapse each complex amplitude to its magnitude, stored back in .real */
	for ( index = 0; index < texelCount; ++index )
		amplitudes[index].real = sqrt( amplitudes[index].imag * amplitudes[index].imag
		                             + amplitudes[index].real * amplitudes[index].real );

	texelMask           = texelCount - 1;
	currentIndex        = 0;
	previousColumnIndex = waterMap->M - 1;
	previousRowIndex    = texelCount - waterMap->M;

	for ( row = 0; row < waterMap->N; ++row ) {
		__asm
		{
			mov     esi, amplitudes
			mov     ebx, previousColumnIndex
			mov     edx, previousRowIndex
			mov     eax, currentIndex
			mov     ecx, textureWidth
			mov     edi, normalPixels
			lea     ebx, [esi+ebx*8]
			lea     edx, [esi+edx*8]
			lea     esi, [esi+eax*8]
		nextTexel:
			fld     dword ptr [ebx]          /* previous column height */
			fld     dword ptr [edx]          /* previous row height */
			fxch    st(1)
			fsub    dword ptr [esi]          /* columnDifference */
			fxch    st(1)
			fsub    dword ptr [esi]          /* rowDifference */
			fld     st(1)
			fmul    st(0), st
			fld     st(1)
			fmul    st(0), st
			fxch    st(1)
			fadd    normalZSquared           /* ( cd^2 + Z ) + rd^2 */
			faddp   st(1), st
			fsqrt
			fld     normalScale
			fdivrp  st(1), st                /* scale = 127 / length */
			mov     ebx, esi
			add     edx, 8
			add     esi, 8
			fild    texelCount
			mov     eax, 0FF7Fh
			fmul    st, st(1)
			fistp   component                /* normal Z */
			add     eax, component
			fxch    st(1)
			shl     eax, 8
			fmul    st, st(1)
			add     eax, 7Fh
			fistp   component                /* normal Y */
			add     eax, component
			fmulp   st(1), st
			shl     eax, 8
			fistp   component                /* normal X */
			add     eax, 7Fh
			add     eax, component
			mov     [edi], eax
			add     edi, 4
			dec     ecx
			jne     nextTexel
			mov     normalPixels, edi
		}

		currentIndex        += waterMap->M;
		previousColumnIndex += waterMap->M;
		previousRowIndex     = ( currentIndex - waterMap->M + texelCount ) & texelMask;
	}
}

/*
==================
WatersEquivalent

True if the two configs are alike enough to share a texture.
==================
*/
int WatersEquivalent( const water_t *a, const water_t *b ) {
	float dot;
	float mag;

	if ( a->M != b->M
		|| a->N != b->N
		|| a->Lx != b->Lx
		|| a->Lz != b->Lz
		|| fabs( a->amplitude - b->amplitude ) > 0.001f
		|| fabs( a->gravity - b->gravity ) > 0.1
		|| fabs( a->windvel - b->windvel ) > 0.1 )
		return 0;

	/* compare wind directions by the cosine of the angle between them */
	dot  = a->winddir[0] * b->winddir[0];
	dot += a->winddir[1] * b->winddir[1];
	mag = sqrt( (double)( b->winddir[0] * b->winddir[0] + b->winddir[1] * b->winddir[1] )
	          * (double)( a->winddir[0] * a->winddir[0] + a->winddir[1] * a->winddir[1] ) )
			+ 1e-10;
	if ( fabs( dot / mag - 1.0f ) > 0.001f )
		return 0;

	return 1;
}

/*
=================
R_InitWater

Reset the water-map cache and (re)build the FFT tables.
=================
*/
void R_InitWater( void ) {
	s_waterCount = 0;
	FFT_Init();
}

/*
===================
R_GetWaterTexture

Find a cached water map for the config, or make a new one.  Returns NULL if its
image can't be created.
===================
*/
water_t *R_GetWaterTexture( water_t *config ) {
	water_t *waterMap;
	int         mapIndex;
	int         texelCount;
	void       *pixels;

	for ( mapIndex = 0; mapIndex < s_waterCount; ++mapIndex ) {
		if ( WatersEquivalent( &s_water[mapIndex], config ) )
			return &s_water[mapIndex];
	}

	if ( mapIndex == 16 )
		ri.Error( ERR_DROP, "\x15" "map uses more than %i waterMap textures", 16 );

	texelCount = config->M * config->N;
	waterMap   = &s_water[mapIndex];

	/* copy the whole config, then replace the image and the two spectrum pointers */
	memcpy( waterMap, config, sizeof( water_t ) );
	s_water[mapIndex].H0 = (complex_t *)ri.Hunk_Alloc( texelCount * ( sizeof( complex_t ) + sizeof( float ) ) );
	s_water[mapIndex].wTerm = (float *)&s_water[mapIndex].H0[texelCount];
	PickWaterFrequencies( waterMap );

	pixels = (void *)ri.Hunk_AllocateTempMemory( 4 * config->M * config->N );
	memset( pixels, 0xFF, 4 * config->M * config->N );

	waterMap->image = (void *)R_CreateImage( va( "*water%i", mapIndex ), 0, 8, (unsigned char *)pixels,
	                                         config->M, config->N, GL_RGBA, 0 );
	ri.Hunk_FreeTempMemory( pixels );

	if ( !waterMap->image )
		return 0;

	++s_waterCount;
	return waterMap;
}

/*
=======================
RB_UploadWaterTexture

Once per frame, re-derive the water normal map for the current time and blit
it into the map's texture on the given texture unit.
=======================
*/
void RB_UploadWaterTexture( water_t *water, int time, int textureUnit ) {
	byte           normalPixels[65536 * 4];  /* 256*256 packed RGBA normals */
	complex_t amplitudes[65536];        /* 256*256 complex working buffer */

	if ( water->uploadFrame != tr.frameCount ) {
		water->uploadFrame = tr.frameCount;

		WaterFrequenciesAtTime( amplitudes, water, time * 0.001f );   /* ms -> s */
		WaterAmplitudesFromFrequencies( water, amplitudes );
		WaterNormalsFromAmplitudes( (unsigned int *)normalPixels, amplitudes, water );

		if ( glState.currenttmu != textureUnit ) {
			qglActiveTextureARB( textureUnit + GL_TEXTURE0_ARB );
			glState.currenttmu = textureUnit;
		}
		if ( glState.currentClientTmu != textureUnit ) {
			qglClientActiveTextureARB( textureUnit + GL_TEXTURE0_ARB );
			glState.currentClientTmu = textureUnit;
		}

		GL_Bind( water->image );
		qglTexSubImage2D(
			GL_TEXTURE_2D,
			0,
			0,
			0,
			water->image->width,
			water->image->height,
			GL_RGBA,
			GL_UNSIGNED_BYTE,
			normalPixels );
	}
}
