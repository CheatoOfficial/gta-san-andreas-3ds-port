#pragma once
#include <stdint.h>
#include <stdbool.h>
/* Pointer-sized fake IPC words let the production driver run on a 64-bit host.
   Shared-memory protocol words remain explicitly uint32_t in production. */
typedef uintptr_t u32;
typedef uint64_t u64;
typedef int32_t Result;
typedef unsigned Handle;
#define R_FAILED(x) ((x) < 0)
#define MEMPERM_READ 1
#define MEMPERM_READWRITE 3
#define SYSCLOCK_ARM11 1000000ull
#define KEY_ZL (1u << 14)
#define KEY_ZR (1u << 15)
#define KEY_R (1u << 8)
#define IPC_MakeHeader(id,n,t) (((id)<<16)|((n)<<6)|(t))
#define IPC_Desc_StaticBuffer(size,index) (((size)<<14)|((index)<<10)|2)
#define IPC_Desc_SharedHandles(n) (((n)-1)<<26)
Result APT_CheckNew3DS(bool *out);
Result srvGetServiceHandle(Handle *out, const char *name);
Result svcCreateMemoryBlock(Handle *out, u32 addr, u32 size, unsigned own, unsigned other);
Result svcCloseHandle(Handle handle);
u32 *getThreadCommandBuffer(void);
Result svcSendSyncRequest(Handle handle);
u64 svcGetSystemTick(void);
