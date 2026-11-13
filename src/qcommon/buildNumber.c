#include "qcommon.h"

#define PRODUCT_BUILD_NUMBER    4511

#ifndef PRODUCT_BUILD_DATE
#define PRODUCT_BUILD_DATE      "Mar  2 2004"
#endif
#ifndef PRODUCT_BUILD_TIME
#define PRODUCT_BUILD_TIME      "00:03:16"
#endif

static char buildnum[1024];

char *getBuildNumber( void ) {
	sprintf( buildnum, "%d %s %s", PRODUCT_BUILD_NUMBER, PRODUCT_BUILD_DATE, PRODUCT_BUILD_TIME );
	return buildnum;
}
