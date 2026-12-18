#pragma once
#include <ppu-types.h>
typedef struct {int placeholder;} gcmContextData;
#define GCM_FLIP_VSYNC 2
s32 rsxInit(gcmContextData**,u32,u32,const void*);
void *rsxMemalign(u32,u32);
s32 rsxAddressToOffset(const void*,u32*);
void rsxFlushBuffer(gcmContextData*);
s32 gcmSetDisplayBuffer(u8,u32,u32,u32,u32);
s32 gcmSetFlip(gcmContextData*,u8);
void gcmSetFlipMode(u32);
void gcmSetWaitFlip(gcmContextData*);
void gcmResetFlipStatus(void);
u32 gcmGetFlipStatus(void);
