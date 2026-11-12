/* Stand-in for the static member of RAD's mss32.lib (Miles Sound System SDK) that the
 * retail link pulled in: MSS_auto_cleanup() registers AIL_shutdown with atexit through a
 * cdecl stub, and the SDK header's AIL_startup() macro calls it (retail MSS_Init,
 * 0x0044FEAF).  Retail places it between two runs of the mss32 import thunks
 * (0x00524F30 / 0x00524F40), so it is compiled without /GL and linked as a library object
 * (tools/vc7/exe_imports.json "library_objects"); the tree's mss32.lib is made from
 * src/miles/mss32.def and has no such member.  The modern build defines both functions in
 * src/miles/snd_miles.c (#ifndef COD1_VC7). */
#include <stdlib.h>

__declspec( dllimport ) void __stdcall AIL_shutdown( void );

/* MSS_ShutdownAtExit  0x00524F30 */
static void MSS_ShutdownAtExit( void )
{
	AIL_shutdown();
}

/* MSS_auto_cleanup  0x00524F40 */
int __cdecl MSS_auto_cleanup( void )
{
	atexit( MSS_ShutdownAtExit );
	return 0;
}
