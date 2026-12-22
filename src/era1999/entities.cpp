/*
 * era1999 entities: what the 1999 engine did with player states, prediction
 * data, studio model events, movement prediction and temporary entities.
 *
 * Adapted from cl_dll/entity.cpp in Valve's Half-Life SDK
 * (https://github.com/ValveSoftware/halflife).
 * Half Life 1 SDK Copyright(c) Valve Corp. Licensed under the Half Life 1 SDK
 * license: see LICENSE in this folder. Free of charge only.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "era1999.h"

extern "C" {
#include "pm_shared.h"
}

/* ---- Player state and prediction ---- */

ERA_EXPORT void HUD_ProcessPlayerState(struct entity_state_s *dst, const struct entity_state_s *src)
{
	*dst = *src;   /* the 1999 engine kept the whole state */
}

ERA_EXPORT void HUD_TxferLocalOverrides(struct entity_state_s *state, const struct clientdata_s *client)
{
	memcpy(state->origin, client->origin, sizeof(state->origin));
	state->iuser1 = client->iuser1;
	state->iuser2 = client->iuser2;
	state->iuser3 = client->iuser3;
	state->iuser4 = client->iuser4;
}

ERA_EXPORT void HUD_TxferPredictionData(struct entity_state_s *ps, const struct entity_state_s *pps,
	struct clientdata_s *pcd, const struct clientdata_s *ppcd,
	struct weapon_data_s *wd, const struct weapon_data_s *pwd)
{
	(void)wd; (void)pwd;   /* no weapon prediction in 1999 */

	ps->oldbuttons = pps->oldbuttons;
	ps->flFallVelocity = pps->flFallVelocity;
	ps->iStepLeft = pps->iStepLeft;
	ps->playerclass = pps->playerclass;

	pcd->viewmodel = ppcd->viewmodel;
	pcd->m_iId = ppcd->m_iId;
	pcd->ammo_shells = ppcd->ammo_shells;
	pcd->ammo_nails = ppcd->ammo_nails;
	pcd->ammo_cells = ppcd->ammo_cells;
	pcd->ammo_rockets = ppcd->ammo_rockets;
	pcd->m_flNextAttack = ppcd->m_flNextAttack;
	pcd->fov = ppcd->fov;
	pcd->weaponanim = ppcd->weaponanim;
	pcd->tfstate = ppcd->tfstate;
	pcd->maxspeed = ppcd->maxspeed;
	pcd->deadflag = ppcd->deadflag;
	pcd->flSwimTime = ppcd->flSwimTime;
	pcd->waterjumptime = ppcd->waterjumptime;
	pcd->pushmsec = ppcd->pushmsec;
	pcd->iuser1 = ppcd->iuser1; pcd->iuser2 = ppcd->iuser2;
	pcd->iuser3 = ppcd->iuser3; pcd->iuser4 = ppcd->iuser4;
	pcd->fuser1 = ppcd->fuser1; pcd->fuser2 = ppcd->fuser2;
	pcd->fuser3 = ppcd->fuser3; pcd->fuser4 = ppcd->fuser4;
	memcpy(pcd->vuser1, ppcd->vuser1, sizeof(pcd->vuser1));
	memcpy(pcd->vuser2, ppcd->vuser2, sizeof(pcd->vuser2));
	memcpy(pcd->vuser3, ppcd->vuser3, sizeof(pcd->vuser3));
	memcpy(pcd->vuser4, ppcd->vuser4, sizeof(pcd->vuser4));
}

ERA_EXPORT void HUD_PostRunCmd(struct local_state_s *from, struct local_state_s *to,
	struct usercmd_s *cmd, int runfuncs, double time, unsigned int random_seed)
{
	(void)from; (void)to; (void)cmd; (void)runfuncs; (void)time; (void)random_seed;
}

/* Movement prediction: the shared player physics (the SDK's pm_shared, the
 * engine's own movement code moved out in SDK 2.0). */
ERA_EXPORT void HUD_PlayerMoveInit(struct playermove_s *ppmove) { PM_Init(ppmove); }
ERA_EXPORT void HUD_PlayerMove(struct playermove_s *ppmove, int server) { PM_Move(ppmove, server); }
ERA_EXPORT char HUD_PlayerMoveTexture(char *name) { return PM_FindTextureType(name); }

/* ---- Entities ---- */

ERA_EXPORT int HUD_AddEntity(int type, struct cl_entity_s *ent, const char *modelname)
{
	(void)type; (void)ent; (void)modelname;
	return 1;
}

ERA_EXPORT void HUD_CreateEntities(void) {}
ERA_EXPORT struct cl_entity_s *HUD_GetUserEntity(int index) { (void)index; return NULL; }

/* Studio model events the 1999 engine handled: muzzle flashes at each
 * attachment, sparks, and sounds named in the model (reloads, bolts). */
ERA_EXPORT void HUD_StudioEvent(const struct mstudioevent_s *event, const struct cl_entity_s *entity)
{
	float *att0 = (float *)&entity->attachment[0];

	switch (event->event) {
	case 5001: gEngfuncs.pEfxAPI->R_MuzzleFlash(att0, atoi(event->options)); break;
	case 5011: gEngfuncs.pEfxAPI->R_MuzzleFlash((float *)&entity->attachment[1], atoi(event->options)); break;
	case 5021: gEngfuncs.pEfxAPI->R_MuzzleFlash((float *)&entity->attachment[2], atoi(event->options)); break;
	case 5031: gEngfuncs.pEfxAPI->R_MuzzleFlash((float *)&entity->attachment[3], atoi(event->options)); break;
	case 5002: gEngfuncs.pEfxAPI->R_SparkEffect(att0, atoi(event->options), -100, 100); break;
	case 5004: gEngfuncs.pfnPlaySoundByNameAtLocation((char *)event->options, 1.0f, att0); break;
	default: break;
	}
}

/* ---- Temporary entities ---- */

static float Frand(float lo, float hi) { return lo + (hi - lo) * (float)rand() / (float)RAND_MAX; }

/* Move a colliding tempent; returns 0 if it should be removed. */
static int TempEntCollide(TEMPENTITY *t, const float *start, float frametime,
	void (*play_sound)(TEMPENTITY *, float))
{
	pmtrace_t tr;
	const int all = (t->flags & FTENT_COLLIDEALL) != 0;

	gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction(0, 1);
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetSolidPlayers(all ? -1 : 0);
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	gEngfuncs.pEventAPI->EV_PlayerTrace((float *)start, t->entity.origin,
		all ? PM_STUDIO_BOX : PM_WORLD_ONLY, all ? t->clientIndex : -1, &tr);
	gEngfuncs.pEventAPI->EV_PopPMStates();

	if (tr.fraction == 1.0f)
		return 1;
	if (t->flags & FTENT_COLLIDEKILL)
		return 0;

	float *vel = t->entity.baseline.origin;
	for (int i = 0; i < 3; i++)
		t->entity.origin[i] = start[i] + (t->entity.origin[i] - start[i]) * tr.fraction;

	float damp = t->bounceFactor;
	if (t->flags & (FTENT_GRAVITY | FTENT_SLOWGRAVITY)) {
		damp *= 0.5f;
		if (tr.plane.normal[2] > 0.9f && vel[2] <= 0 && vel[2] >= -frametime * 800 * 3) {
			/* resting on the floor */
			damp = 0;
			t->flags &= ~(FTENT_ROTATE | FTENT_GRAVITY | FTENT_SLOWGRAVITY | FTENT_COLLIDEWORLD | FTENT_SMOKETRAIL);
			t->entity.angles[0] = 0;
			t->entity.angles[2] = 0;
		}
	}
	if (t->hitSound && play_sound)
		play_sound(t, damp);
	if (t->hitcallback)
		t->hitcallback(t, &tr);

	if (damp != 0) {
		const float proj = vel[0] * tr.plane.normal[0] + vel[1] * tr.plane.normal[1] + vel[2] * tr.plane.normal[2];
		for (int i = 0; i < 3; i++)
			vel[i] = (vel[i] - 2 * proj * tr.plane.normal[i]) * damp;
		t->entity.angles[1] = -t->entity.angles[1];
	} else {
		vel[0] = vel[1] = vel[2] = 0;
	}
	return 1;
}

ERA_EXPORT void HUD_TempEntUpdate(double frametime, double client_time, double cl_gravity,
	TEMPENTITY **ppTempEntFree, TEMPENTITY **ppTempEntActive,
	int (*Callback_AddVisibleEntity)(cl_entity_t *),
	void (*Callback_TempEntPlaySound)(TEMPENTITY *, float))
{
	if (!*ppTempEntActive)
		return;
	if (frametime <= 0) {   /* paused: draw them where they are */
		for (TEMPENTITY *t = *ppTempEntActive; t; t = t->next)
			if (!(t->flags & FTENT_NOMODEL))
				Callback_AddVisibleEntity(&t->entity);
		return;
	}

	const float ft = (float)frametime, now = (float)client_time;
	const float gravity = -ft * (float)cl_gravity;
	const float slow_gravity = gravity * 0.5f;
	TEMPENTITY *prev = NULL, *t = *ppTempEntActive;

	while (t) {
		TEMPENTITY *next = t->next;
		int alive = 1;
		const float life = t->die - now;

		if (life < 0 && !(t->flags & FTENT_SPRANIMATELOOP && t->flags & FTENT_PERSIST))
			alive = 0;

		if (alive && (t->flags & FTENT_CLIENTCUSTOM) && t->callback)
			t->callback(t, ft, now);

		if (alive) {
			vec3_t start;
			memcpy(start, t->entity.origin, sizeof(start));
			float *vel = t->entity.baseline.origin;

			if (t->flags & FTENT_PLYRATTACHMENT) {
				cl_entity_t *owner = gEngfuncs.GetEntityByIndex(t->clientIndex);
				if (owner)
					for (int i = 0; i < 3; i++)
						t->entity.origin[i] = owner->origin[i] + t->tentOffset[i];
			} else if (t->flags & FTENT_SINEWAVE) {
				t->x += vel[0] * ft;
				t->y += vel[1] * ft;
				t->entity.origin[0] = t->x + sinf(vel[2] + now * t->entity.prevstate.frame) * (10 * t->entity.curstate.framerate);
				t->entity.origin[1] = t->y + sinf(vel[2] + now + 0.7f) * (8 * t->entity.curstate.framerate);
				t->entity.origin[2] += vel[2] * ft;
			} else if (t->flags & FTENT_SPIRAL) {
				const float s = sinf(t->entity.baseline.origin[2] + now);
				const float c = cosf(t->entity.baseline.origin[2] + now);
				t->entity.origin[0] += vel[0] * ft + 8 * s;
				t->entity.origin[1] += vel[1] * ft + 4 * c;
				t->entity.origin[2] += vel[2] * ft;
			} else {
				for (int i = 0; i < 3; i++)
					t->entity.origin[i] += vel[i] * ft;
			}

			if (t->flags & FTENT_SPRANIMATE) {
				t->entity.curstate.frame += ft * t->entity.curstate.framerate;
				if (t->entity.curstate.frame >= t->frameMax) {
					t->entity.curstate.frame -= (int)t->entity.curstate.frame;
					if (!(t->flags & FTENT_SPRANIMATELOOP))
						alive = 0;
				}
			} else if (t->flags & FTENT_SPRCYCLE) {
				t->entity.curstate.frame += ft * 10;
				if (t->entity.curstate.frame >= t->frameMax)
					t->entity.curstate.frame -= (int)t->entity.curstate.frame;
			}

			if (t->flags & FTENT_ROTATE)
				for (int i = 0; i < 3; i++)
					t->entity.angles[i] += t->entity.baseline.angles[i] * ft;

			if (t->flags & FTENT_FLICKER && (int)(now * 20) & 1)
				t->entity.curstate.effects |= EF_MUZZLEFLASH;

			if (alive && (t->flags & (FTENT_COLLIDEALL | FTENT_COLLIDEWORLD)))
				alive = TempEntCollide(t, start, ft, Callback_TempEntPlaySound);

			if (alive && (t->flags & FTENT_SMOKETRAIL))
				gEngfuncs.pEfxAPI->R_RocketTrail(start, t->entity.origin, 1);

			if (alive && (t->flags & FTENT_SPARKSHOWER) && now > t->entity.baseline.fuser1) {
				gEngfuncs.pEfxAPI->R_SparkEffect(t->entity.origin, 8, -200, 200);
				t->entity.baseline.fuser1 = now + Frand(0.1f, 0.3f);
			}

			if (t->flags & FTENT_GRAVITY)
				vel[2] += gravity;
			else if (t->flags & FTENT_SLOWGRAVITY)
				vel[2] += slow_gravity;

			if (alive && (t->flags & FTENT_FADEOUT)) {
				if (t->entity.curstate.rendermode == kRenderNormal)
					t->entity.curstate.rendermode = kRenderTransTexture;
				/* fade over the last 1/fadeSpeed seconds of its life */
				const float f = t->fadeSpeed > 0 ? life * t->fadeSpeed : 1;
				if (f < 1)
					t->entity.curstate.renderamt = (int)(t->entity.baseline.renderamt * (f > 0 ? f : 0));
				if (t->entity.curstate.renderamt <= 0 && f < 1)
					alive = 0;
			}

			if (alive && !(t->flags & FTENT_NOMODEL)) {
				if (!Callback_AddVisibleEntity(&t->entity) && !(t->flags & FTENT_PERSIST))
					alive = 0;
			}
		}

		if (alive) {
			prev = t;
		} else {
			/* unlink from the active list onto the free list */
			if (prev)
				prev->next = next;
			else
				*ppTempEntActive = next;
			t->next = *ppTempEntFree;
			*ppTempEntFree = t;
		}
		t = next;
	}
}
