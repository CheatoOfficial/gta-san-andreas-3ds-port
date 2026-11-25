#ifndef TEST_3DS_STUB_H
#define TEST_3DS_STUB_H
#include <stdint.h>
#include <stdlib.h>
void GSPGPU_FlushDataCache(const void *, uint32_t);
static inline uint64_t svcGetSystemTick(void) { return 0; } /* host stub: conversion timing reads zero */
static inline void *linearAlloc(size_t size) { return malloc(size); }   /* host stub: no linear heap */
static inline void linearFree(void *p) { free(p); }
#endif
