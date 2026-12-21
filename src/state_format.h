/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#define MASHINA_NOR_BYTES (1024u * 1024u)
#define MASHINA_STATE_MAX (MASHINA_NOR_BYTES + 8192u)
#define MASHINA_INNER_MAGIC 0x3153564du /* MVS1: exact pinned firmware format */
#define MASHINA_INNER_HEADER 20u
static inline uint32_t mashina_read32(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static inline void mashina_write32(uint8_t *p,uint32_t v)
{p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
#define MASHINA_MFB_MAX (508u+32u*304u+27u*3648u+3840u+3649u)
