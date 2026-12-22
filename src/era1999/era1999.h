/*
 * era1999: the client-interface layer for the 1999 Counter-Strike betas
 * (3.1, 4, 5.2, 6.1) on Xash3D FWGS.
 *
 * A 1999 client.dll exports six functions (Initialize, HUD_Init, HUD_VidInit,
 * HUD_Redraw, HUD_UpdateClientData, HUD_Reset); input, the view, movement,
 * temporary entities and studio events lived in the 1999 engine. Xash3D
 * follows the later SDK and expects the client to do those, so this layer does
 * them as the 1999 engine did, linked into the same dylib as the beta's client.
 *
 * Its engine table is the client's own (gEngfuncs, the 1999 layout); see
 * Initialize in era1999.cpp for the translation from Xash3D's.
 *
 * The type declarations and include order follow cl_dll/cl_dll.h in Valve's
 * Half-Life SDK (https://github.com/ValveSoftware/halflife).
 * Half Life 1 SDK Copyright(c) Valve Corp. Licensed under the Half Life 1 SDK
 * license: see LICENSE in this folder. Free of charge only.
 */
#ifndef ERA1999_H
#define ERA1999_H

typedef unsigned char byte;
typedef unsigned short word;
typedef float vec_t;
typedef int (*pfnUserMsgHook)(const char *pszName, int iSize, void *pbuf);

#include "util_vector.h"
#include "wrect.h"
#include "cvardef.h"
#include "cdll_int.h"        /* the client's 1999 cl_enginefunc_t */
#include "usercmd.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "ref_params.h"
#include "r_efx.h"
#include "event_api.h"
#include "pmtrace.h"
#include "pm_defs.h"
#include "studio_event.h"
#include "in_buttons.h"
#include "weaponinfo.h"

#define ERA_EXPORT extern "C" __attribute__((visibility("default")))

extern cl_enginefunc_t gEngfuncs;   /* the client's copy, filled by its Initialize */

/* The client's zoom-adjusted mouse sensitivity from client_data_t, or 0. */
extern float era_client_sensitivity;

void Era_InitInput(void);
void Era_InitView(void);
int Era_HeldButtons(void);              /* IN_* bits of the buttons held now */
void Era_ReleaseButtons(int bits);      /* release these until pressed again */

#endif
