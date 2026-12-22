/*
 * era1999 view: the first-person view the 1999 engine computed, set into
 * ref_params_t for Xash3D. Defaults are the WON engine's (hw.dll 1.0.1.6):
 * cl_bob 0.01, cl_bobcycle 0.8, cl_bobup 0.5, cl_rollangle 2.0,
 * cl_rollspeed 200, v_iyaw_level 0.3, v_iroll_level 0.1, v_ipitch_level 0.3,
 * v_iroll_cycle 0.5.
 *
 * Adapted from cl_dll/view.cpp in Valve's Half-Life SDK
 * (https://github.com/ValveSoftware/halflife), which comes from id Software's
 * QuakeWorld client (view.c), (c) 1996 Id Software, Inc.
 * Half Life 1 SDK Copyright(c) Valve Corp. Licensed under the Half Life 1 SDK
 * license: see LICENSE in this folder. Free of charge only.
 */
#include <math.h>
#include <string.h>
#include "era1999.h"

static cvar_t *cl_bob, *cl_bobcycle, *cl_bobup, *cl_rollangle, *cl_rollspeed;
static cvar_t *v_idlescale, *v_iyaw_cycle, *v_iroll_cycle, *v_ipitch_cycle;
static cvar_t *v_iyaw_level, *v_iroll_level, *v_ipitch_level;
static cvar_t *scr_ofsx, *scr_ofsy, *scr_ofsz;

void Era_InitView(void)
{
	cl_bob         = gEngfuncs.pfnRegisterVariable("cl_bob", "0.01", 0);
	cl_bobcycle    = gEngfuncs.pfnRegisterVariable("cl_bobcycle", "0.8", 0);
	cl_bobup       = gEngfuncs.pfnRegisterVariable("cl_bobup", "0.5", 0);
	cl_rollangle   = gEngfuncs.pfnRegisterVariable("cl_rollangle", "2.0", 0);
	cl_rollspeed   = gEngfuncs.pfnRegisterVariable("cl_rollspeed", "200", 0);
	v_idlescale    = gEngfuncs.pfnRegisterVariable("v_idlescale", "0", 0);
	v_iyaw_cycle   = gEngfuncs.pfnRegisterVariable("v_iyaw_cycle", "2", 0);
	v_iroll_cycle  = gEngfuncs.pfnRegisterVariable("v_iroll_cycle", "0.5", 0);
	v_ipitch_cycle = gEngfuncs.pfnRegisterVariable("v_ipitch_cycle", "1", 0);
	v_iyaw_level   = gEngfuncs.pfnRegisterVariable("v_iyaw_level", "0.3", 0);
	v_iroll_level  = gEngfuncs.pfnRegisterVariable("v_iroll_level", "0.1", 0);
	v_ipitch_level = gEngfuncs.pfnRegisterVariable("v_ipitch_level", "0.3", 0);
	scr_ofsx       = gEngfuncs.pfnRegisterVariable("scr_ofsx", "0", 0);
	scr_ofsy       = gEngfuncs.pfnRegisterVariable("scr_ofsy", "0", 0);
	scr_ofsz       = gEngfuncs.pfnRegisterVariable("scr_ofsz", "0", 0);
}

static float Dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* Vertical bob from horizontal speed: up for cl_bobup of each cycle, down
 * for the rest. */
static float CalcBob(const ref_params_t *p)
{
	const float cycle_len = cl_bobcycle->value;
	if (cycle_len <= 0 || cl_bobup->value <= 0 || cl_bobup->value >= 1)
		return 0;

	float cycle = p->time - (int)(p->time / cycle_len) * cycle_len;
	cycle /= cycle_len;
	if (cycle < cl_bobup->value)
		cycle = (float)M_PI * cycle / cl_bobup->value;
	else
		cycle = (float)M_PI + (float)M_PI * (cycle - cl_bobup->value) / (1.0f - cl_bobup->value);

	float bob = sqrtf(p->simvel[0] * p->simvel[0] + p->simvel[1] * p->simvel[1]) * cl_bob->value;
	bob = bob * 0.3f + bob * 0.7f * sinf(cycle);
	if (bob > 4) bob = 4;
	if (bob < -7) bob = -7;
	return bob;
}

/* Roll into sideways movement, up to cl_rollangle at cl_rollspeed. */
static float CalcRoll(const float *angles, const float *velocity)
{
	vec3_t forward, right, up;
	gEngfuncs.pfnAngleVectors(angles, forward, right, up);

	float side = Dot(velocity, right);
	const float sign = side < 0 ? -1.0f : 1.0f;
	side = fabsf(side);
	if (side < cl_rollspeed->value)
		side = side * cl_rollangle->value / cl_rollspeed->value;
	else
		side = cl_rollangle->value;
	return side * sign;
}

/* Smooth stepping up stairs so the view does not jump. */
static float StepSmooth(const ref_params_t *p)
{
	static float oldz, lasttime;
	float ofs = 0;

	if (p->onground && p->simorg[2] - oldz > 0) {
		float steptime = p->time - lasttime;
		if (steptime < 0)
			steptime = 0;
		oldz += steptime * 150;
		if (oldz > p->simorg[2])
			oldz = p->simorg[2];
		if (p->simorg[2] - oldz > 18)
			oldz = p->simorg[2] - 18;
		ofs = oldz - p->simorg[2];
	} else {
		oldz = p->simorg[2];
	}
	lasttime = p->time;
	return ofs;
}

ERA_EXPORT void V_CalcRefdef(struct ref_params_s *p)
{
	cl_entity_t *view = gEngfuncs.GetViewModel();
	int i;

	if (p->intermission) {
		/* The server places the camera; no bob, no weapon. */
		for (i = 0; i < 3; i++) {
			p->vieworg[i] = p->simorg[i] + p->viewheight[i];
			p->viewangles[i] = p->cl_viewangles[i];
		}
		gEngfuncs.pfnAngleVectors(p->viewangles, p->forward, p->right, p->up);
		if (view)
			view->model = NULL;
		p->nextView = 0;
		return;
	}

	const float bob = p->paused ? 0 : CalcBob(p);

	for (i = 0; i < 3; i++) {
		p->vieworg[i] = p->simorg[i] + p->viewheight[i];
		p->viewangles[i] = p->cl_viewangles[i];
	}
	p->vieworg[2] += bob;
	/* A fraction of a unit off the grid, so the view never sits exactly on
	 * a plane. */
	p->vieworg[0] += 1.0f / 32;
	p->vieworg[1] += 1.0f / 32;
	p->vieworg[2] += 1.0f / 32;

	p->viewangles[2] += CalcRoll(p->viewangles, p->simvel);
	if (p->health <= 0 && p->viewheight[2] != 0)
		p->viewangles[2] = 80;   /* dead: lie on the side */

	if (v_idlescale->value) {
		p->viewangles[2] += v_idlescale->value * sinf(p->time * v_iroll_cycle->value) * v_iroll_level->value;
		p->viewangles[0] += v_idlescale->value * sinf(p->time * v_ipitch_cycle->value) * v_ipitch_level->value;
		p->viewangles[1] += v_idlescale->value * sinf(p->time * v_iyaw_cycle->value) * v_iyaw_level->value;
	}

	gEngfuncs.pfnAngleVectors(p->viewangles, p->forward, p->right, p->up);
	for (i = 0; i < 3; i++)
		p->vieworg[i] += scr_ofsx->value * p->forward[i] + scr_ofsy->value * p->right[i] + scr_ofsz->value * p->up[i];

	const float step = StepSmooth(p);
	p->vieworg[2] += step;

	/* The weapon: at the eye, bobbing forward and up; studio pitch is inverted. */
	if (view) {
		for (i = 0; i < 3; i++) {
			view->origin[i] = p->simorg[i] + p->viewheight[i] + p->forward[i] * bob * 0.4f;
			view->angles[i] = p->cl_viewangles[i];
		}
		view->origin[2] += bob + step;
		view->angles[0] = -view->angles[0];
		view->angles[0] -= bob * 0.3f;
		view->angles[1] -= bob * 0.5f;
		view->angles[2] -= bob;
		if (p->health <= 0)
			view->model = NULL;
	}

	/* Punch from the server (recoil, damage) after the weapon is placed. */
	for (i = 0; i < 3; i++)
		p->viewangles[i] += p->punchangle[i];

	p->nextView = 0;
}
