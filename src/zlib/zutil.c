/* zutil.c -- target dependent utility functions for the compression library (zlib 1.1.4) */

#include "../qcommon/qcommon.h"
#include "zlib_types.h"

const char *z_errmsg[10] = {
	"need dictionary",
	"stream end",
	"",
	"file error",
	"stream error",
	"data error",
	"insufficient memory",
	"buffer error",
	"incompatible version",
	""
};

const char *zlibVersion()
{
  return ZLIB_VERSION;
}

const char *zError(int err)
{
  return z_errmsg[Z_NEED_DICT - err];   /* ERR_MSG(err) */
}

/*
 * Not zutil.c's: allocates through Z_MallocInternal (zeroed, fatal on
 * failure) rather than calloc.
 */
int *zcalloc(int opaque, int items, int size)
{
  return Z_MallocInternal(size * items);
}

/*
 * Frees with the CRT free() although zcalloc allocates through
 * Z_MallocInternal; correct only while that wraps malloc.
 */
void zcfree(int opaque, void *ptr)
{
  Z_FreeInternal(ptr);
}
