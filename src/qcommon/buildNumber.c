#include "qcommon.h"

#define PRODUCT_BUILD_NUMBER    4500

#ifndef PRODUCT_BUILD_DATE
#define PRODUCT_BUILD_DATE      "Oct  5 2003"
#endif
#ifndef PRODUCT_BUILD_TIME
#define PRODUCT_BUILD_TIME      "21:07:42"
#endif

static char buildnum[1024];

char *getBuildNumber( void ) {
	sprintf( buildnum, "%d %s %s", PRODUCT_BUILD_NUMBER, PRODUCT_BUILD_DATE, PRODUCT_BUILD_TIME );
	return buildnum;
}
