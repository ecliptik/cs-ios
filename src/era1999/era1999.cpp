/*
 * era1999: entry points, the engine-table translation, and the small exports.
 *
 * Written for this port against the interfaces of Valve's Half-Life SDK
 * (https://github.com/ValveSoftware/halflife); the export declarations follow it.
 * Half Life 1 SDK Copyright(c) Valve Corp. Licensed under the Half Life 1 SDK
 * license: see LICENSE in this folder. Free of charge only.
 */
#include <stddef.h>
#include <string.h>
#include "era1999.h"

/* The client's own Initialize and HUD_Init, renamed at compile time
 * (scripts/build-client.sh) so this layer can wrap them. */
extern "C" int Client_Initialize(cl_enginefunc_t *pEnginefuncs, int iVersion);
extern "C" void Client_HUD_Init(void);

/* Facts about Xash3D's table, from engtable_sdk.cpp. */
extern "C" const size_t era_sdk_table_size;
extern "C" const size_t era_sdk_textcolor_offset;
extern "C" const size_t era_sdk_centerprint_offset;

/*
 * Xash3D passes the SDK's table, which has pfnDrawSetTextColor between
 * DrawConsoleString and DrawConsoleStringLen. The 1999 table has no such
 * member (see the client's own
 * APIProxy.h), so every member after it sits one slot earlier. Rebuild the
 * table in the client's layout: everything before the gap as is, everything
 * after it shifted down by one pointer.
 */
static cl_enginefunc_t era_table;

ERA_EXPORT int Initialize(void *sdk_table, int iVersion)
{
	const size_t ptr = sizeof(void *);
	const size_t gap = era_sdk_textcolor_offset;

	/* The layouts must agree around the gap, or calling anything is unsafe. */
	if (gap != offsetof(cl_enginefunc_t, pfnDrawConsoleStringLen) ||
	    era_sdk_centerprint_offset != offsetof(cl_enginefunc_t, pfnCenterPrint) + ptr ||
	    era_sdk_table_size < sizeof(era_table) + ptr)
		return 0;

	memcpy(&era_table, sdk_table, gap);
	memcpy((char *)&era_table + gap, (const char *)sdk_table + gap + ptr,
	       sizeof(era_table) - gap);

	/* Xash3D passes its own interface version, 7. A shipped 1999 client accepts
	 * only 6, and the table is in the client's layout by now, so pass the
	 * version the client's own header names. */
	(void)iVersion;
	return Client_Initialize(&era_table, CLDLL_INTERFACE_VERSION);
}

ERA_EXPORT void HUD_Init(void)
{
	Client_HUD_Init();
	Era_InitInput();
	Era_InitView();
}

/*
 * client_data_t: Xash3D's is the SDK's (origin, viewangles, iWeaponBits, fov:
 * 32 bytes). The 1999 one is 64 bytes, with padding, iKeyBits, and two floats
 * the client writes back (the client's cdll_int.h has the layout). Passing
 * Xash3D's straight through hides the HUD (weapon bits read from padding) and
 * writes past its end. Translate both ways, and do what the 1999 engine did
 * with the extra fields.
 */
struct sdk_client_data {
	float origin[3];
	float viewangles[3];
	int iWeaponBits;
	float fov;
};

extern "C" int Client_HUD_UpdateClientData(client_data_t *pcldata, float flTime);
float era_client_sensitivity;

ERA_EXPORT int HUD_UpdateClientData(void *pcldata, float flTime)
{
	sdk_client_data *x = (sdk_client_data *)pcldata;
	client_data_t c;

	memset(&c, 0, sizeof(c));
	memcpy(c.origin, x->origin, sizeof(x->origin));
	memcpy(c.viewangles, x->viewangles, sizeof(x->viewangles));
	c.iWeaponBits = x->iWeaponBits;
	c.fov = x->fov;
	c.iKeyBits = Era_HeldButtons();
	const int held = c.iKeyBits;

	const int changed = Client_HUD_UpdateClientData(&c, flTime);

	memcpy(x->viewangles, c.viewangles, sizeof(x->viewangles));
	x->fov = c.fov;
	/* A button the client cleared is consumed (fire picks from the weapon
	 * menu instead of shooting). */
	Era_ReleaseButtons(held & ~c.iKeyBits);
	/* Set while zoomed; 0 means use "sensitivity". */
	era_client_sensitivity = c.flMouseSensitivity;
	return changed;
}

/* Hulls as the 1999 engine sets them: standing, crouched, point, large. */
ERA_EXPORT int HUD_GetHullBounds(int hullnumber, float *mins, float *maxs)
{
	static const float hmins[4][3] = { { -16, -16, -36 }, { -16, -16, -18 }, { 0, 0, 0 }, { -32, -32, -32 } };
	static const float hmaxs[4][3] = { { 16, 16, 36 }, { 16, 16, 18 }, { 0, 0, 0 }, { 32, 32, 32 } };

	if (hullnumber < 0 || hullnumber > 3)
		return 0;
	memcpy(mins, hmins[hullnumber], sizeof(hmins[0]));
	memcpy(maxs, hmaxs[hullnumber], sizeof(hmaxs[0]));
	return 1;
}

ERA_EXPORT void HUD_Shutdown(void) {}
ERA_EXPORT void HUD_Frame(double time) { (void)time; }

ERA_EXPORT int HUD_ConnectionlessPacket(const struct netadr_s *net_from, const char *args,
	char *response_buffer, int *response_buffer_size)
{
	(void)net_from; (void)args; (void)response_buffer;
	*response_buffer_size = 0;
	return 0;
}

/* 1 lets the engine handle every key, as the 1999 engine did all of them. */
ERA_EXPORT int HUD_Key_Event(int eventcode, int keynum, const char *pszCurrentBinding)
{
	(void)eventcode; (void)keynum; (void)pszCurrentBinding;
	return 1;
}

ERA_EXPORT void Demo_ReadBuffer(int size, unsigned char *buffer) { (void)size; (void)buffer; }
ERA_EXPORT void HUD_DrawNormalTriangles(void) {}
ERA_EXPORT void HUD_DrawTransparentTriangles(void) {}

/* Camera: first person only. */
ERA_EXPORT void CAM_Think(void) {}
ERA_EXPORT int CL_IsThirdPerson(void) { return 0; }
ERA_EXPORT void CL_CameraOffset(float *ofs) { ofs[0] = ofs[1] = ofs[2] = 0; }
