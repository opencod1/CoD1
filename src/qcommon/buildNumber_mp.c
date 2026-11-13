#include "qcommon.h"

#define PRODUCT_BUILD_NUMBER    2040

#ifndef PRODUCT_BUILD_DATE
#define PRODUCT_BUILD_DATE      "Nov 16 2004"
#endif
#ifndef PRODUCT_BUILD_TIME
#define PRODUCT_BUILD_TIME      "18:55:03"
#endif

static char buildnum[32];

char *getBuildNumber( void ) {
	sprintf( buildnum, "%d %s %s", PRODUCT_BUILD_NUMBER, PRODUCT_BUILD_DATE, PRODUCT_BUILD_TIME );
	return buildnum;
}
