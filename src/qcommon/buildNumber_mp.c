#include "qcommon.h"

#define PRODUCT_BUILD_NUMBER    1903

#ifndef PRODUCT_BUILD_DATE
#define PRODUCT_BUILD_DATE      "Feb 19 2004"
#endif
#ifndef PRODUCT_BUILD_TIME
#define PRODUCT_BUILD_TIME      "19:53:36"
#endif

static char buildnum[32];

char *getBuildNumber( void ) {
	sprintf( buildnum, "%d %s %s", PRODUCT_BUILD_NUMBER, PRODUCT_BUILD_DATE, PRODUCT_BUILD_TIME );
	return buildnum;
}

void CL_SwapShort( void ) {
}

void CL_SwapLong( void ) {
}

float CL_SwapFloat( float f ) {
	return f;
}
