/* The FM app's controls with a simulated tuner and RDS decoder. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app/apps.h"
#include "app/bcast.h"
#include "app/fmdiag.h"
#include "app/keys.h"
#include "driver/system.h"
#include "platform/jl_sdk/fmrx.h"
#include "radio/radio.h"
#include "radio/rds.h"
#include "ui/screen_apps.h"

extern const AppDef_t APP_FM;
uint16_t gAppTickMs = 5;
void (*gSystemIdle)(void);

static UiFm_t fm;
static UiRds_t page;
static RdsInfo_t rds;
static bool detail, tuned, fm_ok, rds_pending;
static bool station_present = true;
static unsigned tune_count, last_frequency;
static uint8_t volume, tuned_volume;
static bool menu;

char *APPS_PutInt(char *dest, int value) { return dest + sprintf(dest, "%d", value); }
uint32_t APP_FmKhz(void) { return 100700u; }
uint8_t APP_FmVolume(void) { return 10; }
void APP_SetFm(uint32_t f, uint8_t vol) { (void)f; (void)vol; }
void BCAST_ClockCheck(void) {}
void FMDIAG_Last(char diag[3][22]) { strcpy(diag[0], "LAST ERROR"); }
void FMDIAG_Live(char diag[3][22]) { (void)diag; }
bool FMDIAG_Open(uint32_t f, uint32_t mode) { last_frequency = f; (void)mode; return fm_ok; }
bool FMRX_BeepPrepare(void) { return true; }
void FMRX_Close(void) {}
int FMRX_Rssi(void) { return 35; }
void FMRX_SetVolume(uint8_t v) { volume = v; }
bool FMRX_Stereo(void) { return tuned; }
void FMRX_ToneFill(void) {}
bool FMRX_TooFast(void) { return false; }
bool FMRX_Tune(uint32_t f)
{
	rds = (RdsInfo_t){0};
	tune_count++;
	last_frequency = f;
	tuned_volume = volume;
	tuned = station_present && f == 101000u;
	return tuned;
}
void RADIO_ProbeBegin(void) {}
void RADIO_ProbeEnd(void) {}
void RDS_CallSign(uint16_t pi, char out[5]) { (void)pi; out[0] = 0; }
const RdsInfo_t *RDS_Info(void) { return &rds; }
bool RDS_Poll(void) { bool ready = rds_pending; rds_pending = false; return ready; }
const char *RDS_PtyName(uint8_t pty) { (void)pty; return ""; }
void SYSTEM_SetTicksPerSec(uint32_t hz) { (void)hz; }
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color)
{ (void)x; (void)y; (void)w; (void)h; (void)color; }
void UI_TitleBar(const char *title, const char *right) { menu = !strcmp(title, "FM RADIO") && !strcmp(right, "MENU"); }
uint8_t UI_PrintPadded(const char *s, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t w)
{ (void)s; (void)x; (void)y; (void)fg; (void)bg; (void)w; return 0; }
void UI_FmDraw(const UiFm_t *drawn, bool full) { (void)full; fm = *drawn; detail = menu = false; }
void UI_RdsDraw(const UiRds_t *drawn, bool full) { (void)full; page = *drawn; detail = true; menu = false; }

static void tick(unsigned ms)
{
	for (unsigned i = 0; i < ms; i += gAppTickMs)
		APP_FM.tick(false);
}

int main(void)
{
	APP_FM.enter();
	assert(!strcmp(fm.diag[0], "LAST ERROR"));
	tick(2100);
	assert(!strcmp(fm.bottom, "MENU: RETRY FM"));

	fm_ok = true;
	APP_FM.key(KEY_ACT_MENU);
	assert(!fm.diag[0][0]);
	strcpy(rds.ps, "        ");
	APP_FM.key(KEY_ACT_AB);
	assert(detail && strstr(page.line[1], "NO RDS YET"));

	rds.pi = 0x1234;
	strcpy(rds.ps, "TEST FM");
	strcpy(rds.rt, "Station text");
	rds_pending = true;
	tick(5);
	assert(detail && strstr(page.line[1], "TEST FM"));
	APP_FM.key(KEY_ACT_VM);
	assert(!detail && !strcmp(fm.ps, "TEST FM") && !strcmp(fm.rt, "Station text"));

	APP_FM.key(KEY_ACT_UP);
	assert(!strcmp(fm.bottom, "SEARCHING...") && volume == 0);
	tick(5);
	assert(tune_count == 1 && !fm.ps[0] && tuned_volume == 0);
	tick(40);
	assert(tuned && tune_count == 3 && !strcmp(fm.freq, "101.0"));
	assert(volume == 10 && !strcmp(fm.bottom, "MENU      A/B RDS"));

	APP_FM.key(KEY_ACT_DOWN);
	tick(5);
	assert(tune_count == 4 && last_frequency == 100900u && tuned_volume == 0);
	APP_FM.key(KEY_HASH);                  /* the level changes but stays muted */
	assert(volume == 0);
	APP_FM.leave();                       /* qualified VFO reception */
	APP_FM.key(KEY_FM_RESUME);
	APP_FM.enter();
	tick(5);
	assert(volume == 0 && last_frequency == 100900u);
	tick(20);
	assert(last_frequency == 100800u && volume == 0 && tuned_volume == 0);
	assert(APP_FM.key(KEY_ACT_EXIT) == APPS_STAY);
	assert(last_frequency == 101000u && volume == 11);

	APP_FM.key(KEY_ACT_MENU);
	assert(menu);
	APP_FM.key(KEY_ACT_DOWN);
	APP_FM.key(KEY_ACT_DOWN);
	APP_FM.key(KEY_ACT_MENU);             /* manual 100 kHz steps */
	APP_FM.key(KEY_ACT_EXIT);
	assert(!menu);
	APP_FM.key(KEY_ACT_UP);
	assert(last_frequency == 101100u && tuned_volume == 11);
	APP_FM.key(KEY_ACT_DOWN);
	assert(last_frequency == 101000u && tuned_volume == 11);
	station_present = false;
	APP_FM.key(KEY_EQUALS);
	tick(5);
	assert(tuned_volume == 0);
	APP_FM.key(KEY_ACT_DOWN);
	assert(last_frequency == 100900u && tuned_volume == 11);
	APP_FM.key(KEY_ACT_UP);
	assert(last_frequency == 101000u);
	unsigned before = tune_count;
	APP_FM.key(KEY_EQUALS);
	tick(8805);
	assert(tune_count == before + 441 && last_frequency == 101000u && volume == 11);
	assert(!strcmp(fm.bottom, "MENU      A/B RDS"));
	APP_FM.key(KEY_ACT_AB);
	assert(APP_FM.key(KEY_ACT_EXIT) == APPS_STAY && !detail);
	assert(APP_FM.key(KEY_ACT_EXIT) == APPS_EXIT);
	APP_FM.leave();
	puts("FM retry, silent seek in both directions, VFO pause, arrow settings and RDS passed");
}
