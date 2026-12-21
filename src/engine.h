/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct MashinaEngine MashinaEngine;
MashinaEngine* mashina_engine_create(void);
void mashina_engine_destroy(MashinaEngine*);
int mashina_engine_render(MashinaEngine*,float*,float*,uint32_t);
int mashina_engine_midi(MashinaEngine*,uint32_t,uint32_t,uint32_t);
int mashina_engine_preset(MashinaEngine*,uint32_t);
int mashina_engine_rate(MashinaEngine*,uint32_t);
void mashina_engine_panic(MashinaEngine*);
#ifdef __cplusplus
}
#endif
