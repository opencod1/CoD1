#include "qcommon.h"

#define PRODUCT_BUILD_NUMBER    1412

#ifndef PRODUCT_BUILD_DATE
#define PRODUCT_BUILD_DATE      "Oct  8 2003"
#endif
#ifndef PRODUCT_BUILD_TIME
#define PRODUCT_BUILD_TIME      "17:17:54"
#endif

static char buildnum[32];

char *getBuildNumber( void ) {
	sprintf( buildnum, "%d %s %s", PRODUCT_BUILD_NUMBER, PRODUCT_BUILD_DATE, PRODUCT_BUILD_TIME );
	return buildnum;
}
