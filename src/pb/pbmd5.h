/*
 * pbmd5.h
 *
 * The MD5 message digest (RSA Data Security reference implementation) with
 * PunkBuster's seeded initialisation; the client derives its GUID with it.
 */
#ifndef __PBMD5_H__
#define __PBMD5_H__

typedef unsigned int UINT4;

/* data structure for MD5 (Message Digest) computation */
typedef struct {
  UINT4 i[2];                   /* number of _bits_ handled mod 2^64 */
  UINT4 buf[4];                                    /* scratch buffer */
  unsigned char in[64];                              /* input buffer */
  unsigned char digest[16];     /* actual digest after MD5Final call */
} MD5_CTX;

void MD5Init( MD5_CTX *mdContext, unsigned long pseudoRandomNumber );
void MD5Update( MD5_CTX *mdContext, unsigned char *inBuf, unsigned int inLen );
void MD5Final( MD5_CTX *mdContext );

#endif /* __PBMD5_H__ */
