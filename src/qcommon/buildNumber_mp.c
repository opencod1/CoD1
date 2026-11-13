#include "qcommon.h"

#define PRODUCT_BUILD_NUMBER    1948

#ifndef PRODUCT_BUILD_DATE
#define PRODUCT_BUILD_DATE      "Apr 13 2004"
#endif
#ifndef PRODUCT_BUILD_TIME
#define PRODUCT_BUILD_TIME      "17:31:28"
#endif

static char buildnum[32];

char *getBuildNumber( void ) {
	sprintf( buildnum, "%d %s %s", PRODUCT_BUILD_NUMBER, PRODUCT_BUILD_DATE, PRODUCT_BUILD_TIME );
	return buildnum;
}
