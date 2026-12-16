/* Use the same app for an optional built-in copy. */
#include "app/apps.h"
#if APP_WEATHER_ENABLE
#define APP_USER APP_WEATHER
#include "../../apps/sq3a/weather/weather.c"
#endif
