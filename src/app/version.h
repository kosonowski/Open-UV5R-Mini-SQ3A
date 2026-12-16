/* Open-UV5R-Mini: firmware name and version, shown in MENU -> ABOUT.
 *
 * FW_VERSION is raised by hand when a build is handed out (major.minor.patch). FW_BUILD is the git commit the image
 * was built from, set by the Makefile ("-dirty" if there were uncommitted changes); "dev" when built without git. */
#ifndef APP_VERSION_H
#define APP_VERSION_H

#define FW_NAME    "UV-5R MINI"
#define FW_PREFIX  "S."
#define FW_VERSION "1.0.41"
#define FW_AUTHOR  "Artur Kosonowski"
#define FW_UPSTREAM_BASE "v1.0.25"       /* starting release of the SQ3A fork */
#include "variant.h"
#define FW_TARGET  (gVariant.target)     /* the only kind of radio this build is for (AGENTS.md rule 4) */

const char *VERSION_Build(void);
const char *VERSION_Stamp(void);       /* YYYY-MM-DD HH:MM:SS, UTC */
const char *VERSION_Show(void);        /* legacy SQ3A identifier for the update protocol */
const char *VERSION_Label(void);       /* the short label shown on the radio */

#endif
