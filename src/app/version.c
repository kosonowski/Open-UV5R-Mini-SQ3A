/* Open-UV5R-Mini: the build id (see app/version.h). The Makefile rebuilds this file every time. */
#include "app/version.h"

#ifndef FW_BUILD
#define FW_BUILD "dev"
#endif

/* in the system header (module/map.h): <tag|sha>[-dirty][-web-<compiler>][-c<switches>] (docs/PATCH-UPDATE.md) */
const char gSysBuild[40] __attribute__((section(".syshead.build"), used)) = FW_BUILD;
_Static_assert(sizeof(FW_BUILD) <= sizeof(gSysBuild), "FW_BUILD is longer than .syshead.build");

const char *VERSION_Build(void) { return gSysBuild; }

/* FW_SHOW is the release number or short commit. Keep the existing update-protocol spelling. */
#ifndef FW_SHOW
#define FW_SHOW FW_VERSION
#endif
#ifndef FW_LABEL
#define FW_LABEL FW_SHOW
#endif
const char *VERSION_Show(void) { return "SQ3A-" FW_SHOW; }
const char *VERSION_Label(void)
{
	return FW_SHOW[0] == '2' && FW_SHOW[1] == '.' ? "v" FW_SHOW : FW_PREFIX FW_LABEL;
}

#ifdef FW_STAMP
_Static_assert(sizeof(FW_STAMP) == 20, "expected UTC build time YYYY-MM-DD HH:MM:SS");
#else
#define FW_STAMP ""  /* optional for other build systems */
#endif
const char *VERSION_Stamp(void) { return FW_STAMP; }
