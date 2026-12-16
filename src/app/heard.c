/* Use the same app for an optional built-in copy. */
#include "app/apps.h"
#if APP_HEARD_ENABLE
#define APP_USER APP_HEARD
#include "../../apps/sq3a/heard/heard.c"
#endif
