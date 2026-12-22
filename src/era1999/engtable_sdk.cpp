/*
 * The engine-function table as Xash3D FWGS passes it: Valve's SDK layout
 * (engine/APIProxy.h), which has pfnDrawSetTextColor. This file is built with
 * the SDK's engine directory ahead of the client's own headers, so it sees that
 * layout; everything else in the adapter sees the client's 1999 layout.
 *
 * The type declarations and include order follow cl_dll/cl_dll.h in Valve's
 * Half-Life SDK (https://github.com/ValveSoftware/halflife).
 * Half Life 1 SDK Copyright(c) Valve Corp. Licensed under the Half Life 1 SDK
 * license: see LICENSE in this folder. Free of charge only.
 */
#include <stddef.h>

typedef unsigned char byte;
typedef unsigned short word;
typedef float vec_t;
typedef int (*pfnUserMsgHook)(const char *pszName, int iSize, void *pbuf);
#include "util_vector.h"
#include "wrect.h"
#include "cvardef.h"
#include "engine/cdll_int.h"

/* extern on each: a namespace-scope const is otherwise internal in C++. */
extern "C" const size_t era_sdk_table_size = sizeof(cl_enginefunc_t);
extern "C" const size_t era_sdk_textcolor_offset = offsetof(cl_enginefunc_t, pfnDrawSetTextColor);
extern "C" const size_t era_sdk_centerprint_offset = offsetof(cl_enginefunc_t, pfnCenterPrint);
