/* SPDX-License-Identifier: MPL-2.0 */
/* DCO-8: the app's half of the contract with fm1-base (include/plat.h). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "DCO-8"
#ifndef APP_VERSION
#define APP_VERSION "0.3.0"
#endif
#define APP_SPLASH                       /* the boot screen is the first picture of the intro (app.c draw_intro) */
#define APP_BLOCK 128u                   /* frames per audio block: 2.9 ms */
#define APP_TOUCH                        /* velocity and pressure from the keys */
#define APP_USB_CAPTURE                  /* the computer or phone gets its own frames: the speaker can be silent */

enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_USER, OBJ_USER2, OBJ_MEM_A, OBJ_MEM_B, OBJ_MEM_C, OBJ_MEM_D, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDA000u, 0xD8000u, 0xD6000u, 0xD4000u, 0xD2000u, 0xD0000u}

/* backup and restore over USB: the sounds, the sequencer's memories and the settings */
#define APP_BACKUP_OBJS {OBJ_SETTINGS, OBJ_USER, OBJ_USER2, OBJ_MEM_A, OBJ_MEM_B, OBJ_MEM_C, OBJ_MEM_D}
#define APP_BACKUP_MAGIC 0x384F4344u     /* "DCO8" */
#define APP_BACKUP_VERSION 1u
#define APP_BACKUP_WHAT "replaces sounds"
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

const int32_t *app_usb_capture(const int32_t *lr, uint32_t n);

void app_splash(void);
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
