#include "qcommon.h"

#define PRODUCT_BUILD_NUMBER    1787

#ifndef PRODUCT_BUILD_DATE
#define PRODUCT_BUILD_DATE      "Jan 20 2004"
#endif
#ifndef PRODUCT_BUILD_TIME
#define PRODUCT_BUILD_TIME      "18:48:47"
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
