/* C units reach these names */
extern "C" {
#include "../qcommon/qcommon.h"

unsigned char MD5_PADDING[64] = { 0x80 };   /* RFC 1321 padding: 0x80 then 63 zero bytes */

/*
 * RFC 1321 MD5 core.  F/G/H/I are the four per-round nonlinear mixing
 * functions; FF/GG/HH/II apply one step: a = b + rotl(a + mix + X + T, s).
 * These are #undef'd immediately after MD5Transform.
 */
#define MD5_F(x, y, z) (((x) & (y)) | (~(x) & (z)))
#define MD5_G(x, y, z) (((x) & (z)) | ((y) & ~(z)))
#define MD5_H(x, y, z) ((x) ^ (y) ^ (z))
#define MD5_I(x, y, z) ((y) ^ ((x) | ~(z)))
#define MD5_ROTL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
#define FF(a, b, c, d, x, s, ac) {(a) += MD5_F ((b), (c), (d)) + (x) + (UINT4)(ac); (a) = MD5_ROTL ((a), (s)); (a) += (b); }
#define GG(a, b, c, d, x, s, ac) {(a) += MD5_G ((b), (c), (d)) + (x) + (UINT4)(ac); (a) = MD5_ROTL ((a), (s)); (a) += (b); }
#define HH(a, b, c, d, x, s, ac) {(a) += MD5_H ((b), (c), (d)) + (x) + (UINT4)(ac); (a) = MD5_ROTL ((a), (s)); (a) += (b); }
#define II(a, b, c, d, x, s, ac) {(a) += MD5_I ((b), (c), (d)) + (x) + (UINT4)(ac); (a) = MD5_ROTL ((a), (s)); (a) += (b); }

typedef unsigned int UINT4;

/* RSA Transform (buf, in): the state words first, then the 16 input words. */
void MD5Transform( UINT4 *buf, UINT4 *in ) {
	UINT4 a = buf[0], b = buf[1], c = buf[2], d = buf[3];

	/* Round 1 */
	FF ( a, b, c, d, in[ 0],  7, 0xd76aa478u); /* 1 */
	FF ( d, a, b, c, in[ 1], 12, 0xe8c7b756u); /* 2 */
	FF ( c, d, a, b, in[ 2], 17, 0x242070dbu); /* 3 */
	FF ( b, c, d, a, in[ 3], 22, 0xc1bdceeeu); /* 4 */
	FF ( a, b, c, d, in[ 4],  7, 0xf57c0fafu); /* 5 */
	FF ( d, a, b, c, in[ 5], 12, 0x4787c62au); /* 6 */
	FF ( c, d, a, b, in[ 6], 17, 0xa8304613u); /* 7 */
	FF ( b, c, d, a, in[ 7], 22, 0xfd469501u); /* 8 */
	FF ( a, b, c, d, in[ 8],  7, 0x698098d8u); /* 9 */
	FF ( d, a, b, c, in[ 9], 12, 0x8b44f7afu); /* 10 */
	FF ( c, d, a, b, in[10], 17, 0xffff5bb1u); /* 11 */
	FF ( b, c, d, a, in[11], 22, 0x895cd7beu); /* 12 */
	FF ( a, b, c, d, in[12],  7, 0x6b901122u); /* 13 */
	FF ( d, a, b, c, in[13], 12, 0xfd987193u); /* 14 */
	FF ( c, d, a, b, in[14], 17, 0xa679438eu); /* 15 */
	FF ( b, c, d, a, in[15], 22, 0x49b40821u); /* 16 */

	/* Round 2 */
	GG ( a, b, c, d, in[ 1],  5, 0xf61e2562u); /* 17 */
	GG ( d, a, b, c, in[ 6],  9, 0xc040b340u); /* 18 */
	GG ( c, d, a, b, in[11], 14, 0x265e5a51u); /* 19 */
	GG ( b, c, d, a, in[ 0], 20, 0xe9b6c7aau); /* 20 */
	GG ( a, b, c, d, in[ 5],  5, 0xd62f105du); /* 21 */
	GG ( d, a, b, c, in[10],  9, 0x02441453u); /* 22 */
	GG ( c, d, a, b, in[15], 14, 0xd8a1e681u); /* 23 */
	GG ( b, c, d, a, in[ 4], 20, 0xe7d3fbc8u); /* 24 */
	GG ( a, b, c, d, in[ 9],  5, 0x21e1cde6u); /* 25 */
	GG ( d, a, b, c, in[14],  9, 0xc33707d6u); /* 26 */
	GG ( c, d, a, b, in[ 3], 14, 0xf4d50d87u); /* 27 */
	GG ( b, c, d, a, in[ 8], 20, 0x455a14edu); /* 28 */
	GG ( a, b, c, d, in[13],  5, 0xa9e3e905u); /* 29 */
	GG ( d, a, b, c, in[ 2],  9, 0xfcefa3f8u); /* 30 */
	GG ( c, d, a, b, in[ 7], 14, 0x676f02d9u); /* 31 */
	GG ( b, c, d, a, in[12], 20, 0x8d2a4c8au); /* 32 */

	/* Round 3 */
	HH ( a, b, c, d, in[ 5],  4, 0xfffa3942u); /* 33 */
	HH ( d, a, b, c, in[ 8], 11, 0x8771f681u); /* 34 */
	HH ( c, d, a, b, in[11], 16, 0x6d9d6122u); /* 35 */
	HH ( b, c, d, a, in[14], 23, 0xfde5380cu); /* 36 */
	HH ( a, b, c, d, in[ 1],  4, 0xa4beea44u); /* 37 */
	HH ( d, a, b, c, in[ 4], 11, 0x4bdecfa9u); /* 38 */
	HH ( c, d, a, b, in[ 7], 16, 0xf6bb4b60u); /* 39 */
	HH ( b, c, d, a, in[10], 23, 0xbebfbc70u); /* 40 */
	HH ( a, b, c, d, in[13],  4, 0x289b7ec6u); /* 41 */
	HH ( d, a, b, c, in[ 0], 11, 0xeaa127fau); /* 42 */
	HH ( c, d, a, b, in[ 3], 16, 0xd4ef3085u); /* 43 */
	HH ( b, c, d, a, in[ 6], 23, 0x04881d05u); /* 44 */
	HH ( a, b, c, d, in[ 9],  4, 0xd9d4d039u); /* 45 */
	HH ( d, a, b, c, in[12], 11, 0xe6db99e5u); /* 46 */
	HH ( c, d, a, b, in[15], 16, 0x1fa27cf8u); /* 47 */
	HH ( b, c, d, a, in[ 2], 23, 0xc4ac5665u); /* 48 */

	/* Round 4 */
	II ( a, b, c, d, in[ 0],  6, 0xf4292244u); /* 49 */
	II ( d, a, b, c, in[ 7], 10, 0x432aff97u); /* 50 */
	II ( c, d, a, b, in[14], 15, 0xab9423a7u); /* 51 */
	II ( b, c, d, a, in[ 5], 21, 0xfc93a039u); /* 52 */
	II ( a, b, c, d, in[12],  6, 0x655b59c3u); /* 53 */
	II ( d, a, b, c, in[ 3], 10, 0x8f0ccc92u); /* 54 */
	II ( c, d, a, b, in[10], 15, 0xffeff47du); /* 55 */
	II ( b, c, d, a, in[ 1], 21, 0x85845dd1u); /* 56 */
	II ( a, b, c, d, in[ 8],  6, 0x6fa87e4fu); /* 57 */
	II ( d, a, b, c, in[15], 10, 0xfe2ce6e0u); /* 58 */
	II ( c, d, a, b, in[ 6], 15, 0xa3014314u); /* 59 */
	II ( b, c, d, a, in[13], 21, 0x4e0811a1u); /* 60 */
	II ( a, b, c, d, in[ 4],  6, 0xf7537e82u); /* 61 */
	II ( d, a, b, c, in[11], 10, 0xbd3af235u); /* 62 */
	II ( c, d, a, b, in[ 2], 15, 0x2ad7d2bbu); /* 63 */
	II ( b, c, d, a, in[ 9], 21, 0xeb86d391u); /* 64 */

	buf[0] += a;
	buf[1] += b;
	buf[2] += c;
	buf[3] += d;
}
#undef MD5_F
#undef MD5_G
#undef MD5_H
#undef MD5_I
#undef MD5_ROTL
#undef FF
#undef GG
#undef HH
#undef II

/* RSA Data Security MD5 (1990 md5.c): MD5_CTX and the byte-wise update */
typedef struct {
	UINT4 i[2];                   /* number of _bits_ handled mod 2^64 */
	UINT4 buf[4];                                    /* scratch buffer */
	unsigned char in[64];                              /* input buffer */
	unsigned char digest[16];     /* actual digest after MD5Final call */
} MD5_CTX;

/*
=================
MD5Init

RSA MD5Init with the seeded constants.
=================
*/
void MD5Init( MD5_CTX *mdContext, unsigned long pseudoRandomNumber ) {
	mdContext->i[0] = mdContext->i[1] = (UINT4)0;

	/* Load magic initialization constants. */
	mdContext->buf[0] = (UINT4)0x67452301 + ( pseudoRandomNumber * 11 );
	mdContext->buf[1] = (UINT4)0xefcdab89 + ( pseudoRandomNumber * 71 );
	mdContext->buf[2] = (UINT4)0x98badcfe + ( pseudoRandomNumber * 37 );
	mdContext->buf[3] = (UINT4)0x10325476 + ( pseudoRandomNumber * 97 );
}

void MD5Update( unsigned int inLen, MD5_CTX *mdContext, unsigned char *inBuf ) {
	UINT4 in[16];
	int mdi;
	unsigned int i, ii;

	/* compute number of bytes mod 64 */
	mdi = (int)((mdContext->i[0] >> 3) & 0x3F);

	/* update number of bits */
	if ( (mdContext->i[0] + ((UINT4)inLen << 3)) < mdContext->i[0] )
		mdContext->i[1]++;
	mdContext->i[0] += ((UINT4)inLen << 3);
	mdContext->i[1] += ((UINT4)inLen >> 29);

	while ( inLen-- ) {
		/* add new character to buffer, increment mdi */
		mdContext->in[mdi++] = *inBuf++;

		/* transform if necessary */
		if ( mdi == 0x40 ) {
			for ( i = 0, ii = 0; i < 16; i++, ii += 4 )
				in[i] = (((UINT4)mdContext->in[ii+3]) << 24) |
				        (((UINT4)mdContext->in[ii+2]) << 16) |
				        (((UINT4)mdContext->in[ii+1]) << 8) |
				        ((UINT4)mdContext->in[ii]);
			MD5Transform (mdContext->buf, in);
			mdi = 0;
		}
	}
}

void MD5Final( MD5_CTX *mdContext ) {
	UINT4 in[16];
	int mdi;
	unsigned int i, ii;
	unsigned int padLen;

	/* save number of bits */
	in[14] = mdContext->i[0];
	in[15] = mdContext->i[1];

	/* compute number of bytes mod 64 */
	mdi = (int)((mdContext->i[0] >> 3) & 0x3F);

	/* pad out to 56 mod 64 */
	padLen = (mdi < 56) ? (56 - mdi) : (120 - mdi);
	MD5Update (padLen, mdContext, MD5_PADDING);

	/* append length in bits and transform */
	for ( i = 0, ii = 0; i < 14; i++, ii += 4 )
		in[i] = (((UINT4)mdContext->in[ii+3]) << 24) |
		        (((UINT4)mdContext->in[ii+2]) << 16) |
		        (((UINT4)mdContext->in[ii+1]) << 8) |
		        ((UINT4)mdContext->in[ii]);
	MD5Transform (mdContext->buf, in);

	/* store buffer in digest */
	for ( i = 0, ii = 0; i < 4; i++, ii += 4 ) {
		mdContext->digest[ii] = (unsigned char)(mdContext->buf[i] & 0xFF);
		mdContext->digest[ii+1] =
			(unsigned char)((mdContext->buf[i] >> 8) & 0xFF);
		mdContext->digest[ii+2] =
			(unsigned char)((mdContext->buf[i] >> 16) & 0xFF);
		mdContext->digest[ii+3] =
			(unsigned char)((mdContext->buf[i] >> 24) & 0xFF);
	}
}
}
