/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "state_format.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct MashinaEngine MashinaEngine;
MashinaEngine* mashina_engine_create(void);
MashinaEngine* mashina_engine_restore(const uint8_t*,uint32_t);
uint32_t mashina_engine_capture(MashinaEngine*,uint8_t*,uint32_t);
uint32_t mashina_engine_master(MashinaEngine*);
MashinaEngine* mashina_engine_import_mfb(const uint8_t*,uint32_t,uint32_t master);
uint32_t mashina_engine_export_mfb(MashinaEngine*,uint8_t*,uint32_t);
void mashina_engine_destroy(MashinaEngine*);
int mashina_engine_render(MashinaEngine*,float*,float*,uint32_t);
int mashina_engine_midi(MashinaEngine*,uint32_t,uint32_t,uint32_t);
int mashina_engine_preset(MashinaEngine*,uint32_t);
int mashina_engine_rate(MashinaEngine*,uint32_t);
void mashina_engine_panic(MashinaEngine*);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
int mashina_engine_panel_event(MashinaEngine*,uint32_t action,uint32_t role,int32_t value);
int mashina_engine_panel_frame(MashinaEngine*,uint16_t* pixels,uint32_t* draws,
                               uint32_t* buttons,uint32_t* dimButtons,uint32_t* keys,uint32_t* dimKeys);
#ifdef __cplusplus
}
#endif
