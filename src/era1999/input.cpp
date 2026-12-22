/*
 * era1999 input: the key buttons, commands and movement the 1999 engine
 * built into each usercmd. Defaults are the WON engine's (hw.dll 1.0.1.6).
 *
 * Look and analogue movement come from Xash3D through IN_ClientLookEvent and
 * IN_ClientMoveEvent: mouse, touch and gamepad together. The mouse part is
 * already scaled by m_yaw/m_pitch; sensitivity is applied here, as the 1999
 * engine applied it to the mouse.
 *
 * Adapted from cl_dll/input.cpp in Valve's Half-Life SDK
 * (https://github.com/ValveSoftware/halflife), which comes from id Software's
 * QuakeWorld client (cl_input.c), (c) 1996 Id Software, Inc.
 * Half Life 1 SDK Copyright(c) Valve Corp. Licensed under the Half Life 1 SDK
 * license: see LICENSE in this folder. Free of charge only.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "era1999.h"

#define K_MOUSE1 241

/* The layout the engine reads through KB_Find (it tests ->state & 1). */
struct kbutton_t {
	int down[2];
	int state;   /* 1 held, 2 pressed since last frame, 4 released since last frame */
};

static kbutton_t in_mlook, in_klook, in_jlook, in_left, in_right, in_forward, in_back;
static kbutton_t in_lookup, in_lookdown, in_moveleft, in_moveright, in_strafe, in_speed;
static kbutton_t in_use, in_jump, in_attack, in_attack2, in_up, in_down, in_duck, in_reload;
static kbutton_t in_graph;
static int in_impulse;

static cvar_t *lookspring, *lookstrafe, *sensitivity;
static cvar_t *cl_forwardspeed, *cl_backspeed, *cl_sidespeed, *cl_upspeed;
static cvar_t *cl_movespeedkey, *cl_yawspeed, *cl_pitchspeed, *cl_anglespeedkey;
static cvar_t *cl_pitchup, *cl_pitchdown;
static cvar_t *m_forward, *m_side, *m_pitch, *m_yaw;

/* Accumulated from the engine between usercmds. */
static float look_yaw, look_pitch, move_forward, move_side;
static int mouse_buttons;

static void KeyDown(kbutton_t *b)
{
	const char *c = gEngfuncs.Cmd_Argv(1);
	int k = (c && c[0]) ? atoi(c) : -1;   /* -1: typed at the console */

	if (k == b->down[0] || k == b->down[1])
		return;
	if (!b->down[0])
		b->down[0] = k;
	else if (!b->down[1])
		b->down[1] = k;
	else {
		gEngfuncs.Con_DPrintf("Three keys down for a button!\n");
		return;
	}
	if (b->state & 1)
		return;
	b->state |= 1 | 2;
}

static void KeyUp(kbutton_t *b)
{
	const char *c = gEngfuncs.Cmd_Argv(1);

	if (!c || !c[0]) {   /* typed at the console: release everything */
		b->down[0] = b->down[1] = 0;
		b->state = 4;
		return;
	}
	int k = atoi(c);
	if (b->down[0] == k)
		b->down[0] = 0;
	else if (b->down[1] == k)
		b->down[1] = 0;
	else
		return;
	if (b->down[0] || b->down[1])
		return;
	if (!(b->state & 1))
		return;
	b->state &= ~1;
	b->state |= 4;
}

/* The fraction of the frame a button counted as down, and clear its edges. */
static float KeyState(kbutton_t *b)
{
	const int held = b->state & 1, pressed = b->state & 2, released = b->state & 4;
	float val;

	if (pressed && released)
		val = held ? 0.75f : 0.25f;   /* pressed and released, maybe pressed again */
	else if (pressed)
		val = held ? 0.5f : 0.0f;
	else if (released)
		val = 0.0f;
	else
		val = held ? 1.0f : 0.0f;
	b->state &= 1;
	return val;
}

#define BUTTON_CMDS(name, var) \
	static void name##_down(void) { KeyDown(&var); } \
	static void name##_up(void) { KeyUp(&var); }

BUTTON_CMDS(mlook, in_mlook) BUTTON_CMDS(klook, in_klook) BUTTON_CMDS(jlook, in_jlook)
BUTTON_CMDS(left, in_left) BUTTON_CMDS(right, in_right)
BUTTON_CMDS(forward, in_forward) BUTTON_CMDS(back, in_back)
BUTTON_CMDS(lookup, in_lookup) BUTTON_CMDS(lookdown, in_lookdown)
BUTTON_CMDS(moveleft, in_moveleft) BUTTON_CMDS(moveright, in_moveright)
BUTTON_CMDS(strafe, in_strafe) BUTTON_CMDS(speed, in_speed)
BUTTON_CMDS(use, in_use) BUTTON_CMDS(jump, in_jump)
BUTTON_CMDS(attack, in_attack) BUTTON_CMDS(attack2, in_attack2)
BUTTON_CMDS(moveup, in_up) BUTTON_CMDS(movedown, in_down)
BUTTON_CMDS(duck, in_duck) BUTTON_CMDS(reload, in_reload)
BUTTON_CMDS(graph, in_graph)

static void impulse_cmd(void) { in_impulse = atoi(gEngfuncs.Cmd_Argv(1)); }

static void centerview_cmd(void)
{
	vec3_t a;
	gEngfuncs.GetViewAngles(a);
	a[0] = 0;
	gEngfuncs.SetViewAngles(a);
}

void Era_InitInput(void)
{
	struct { const char *name; void (*down)(void); void (*up)(void); } buttons[] = {
		{ "mlook", mlook_down, mlook_up }, { "klook", klook_down, klook_up },
		{ "jlook", jlook_down, jlook_up }, { "left", left_down, left_up },
		{ "right", right_down, right_up }, { "forward", forward_down, forward_up },
		{ "back", back_down, back_up }, { "lookup", lookup_down, lookup_up },
		{ "lookdown", lookdown_down, lookdown_up }, { "moveleft", moveleft_down, moveleft_up },
		{ "moveright", moveright_down, moveright_up }, { "strafe", strafe_down, strafe_up },
		{ "speed", speed_down, speed_up }, { "use", use_down, use_up },
		{ "jump", jump_down, jump_up }, { "attack", attack_down, attack_up },
		{ "attack2", attack2_down, attack2_up }, { "moveup", moveup_down, moveup_up },
		{ "movedown", movedown_down, movedown_up }, { "duck", duck_down, duck_up },
		{ "reload", reload_down, reload_up }, { "graph", graph_down, graph_up },
	};
	char name[32];

	for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
		name[0] = '+'; strncpy(name + 1, buttons[i].name, sizeof(name) - 2); name[sizeof(name) - 1] = 0;
		gEngfuncs.pfnAddCommand(name, buttons[i].down);
		name[0] = '-';
		gEngfuncs.pfnAddCommand(name, buttons[i].up);
	}
	gEngfuncs.pfnAddCommand("impulse", impulse_cmd);
	gEngfuncs.pfnAddCommand("force_centerview", centerview_cmd);

	lookspring       = gEngfuncs.pfnRegisterVariable("lookspring", "0", FCVAR_ARCHIVE);
	lookstrafe       = gEngfuncs.pfnRegisterVariable("lookstrafe", "0", FCVAR_ARCHIVE);
	sensitivity      = gEngfuncs.pfnRegisterVariable("sensitivity", "3", FCVAR_ARCHIVE);
	cl_forwardspeed  = gEngfuncs.pfnRegisterVariable("cl_forwardspeed", "400", FCVAR_ARCHIVE);
	cl_backspeed     = gEngfuncs.pfnRegisterVariable("cl_backspeed", "400", FCVAR_ARCHIVE);
	cl_sidespeed     = gEngfuncs.pfnRegisterVariable("cl_sidespeed", "400", 0);
	cl_upspeed       = gEngfuncs.pfnRegisterVariable("cl_upspeed", "320", 0);
	cl_movespeedkey  = gEngfuncs.pfnRegisterVariable("cl_movespeedkey", "0.3", 0);
	cl_yawspeed      = gEngfuncs.pfnRegisterVariable("cl_yawspeed", "210", 0);
	cl_pitchspeed    = gEngfuncs.pfnRegisterVariable("cl_pitchspeed", "225", 0);
	cl_anglespeedkey = gEngfuncs.pfnRegisterVariable("cl_anglespeedkey", "0.67", 0);
	cl_pitchup       = gEngfuncs.pfnRegisterVariable("cl_pitchup", "89", 0);
	cl_pitchdown     = gEngfuncs.pfnRegisterVariable("cl_pitchdown", "89", 0);
	m_forward        = gEngfuncs.pfnRegisterVariable("m_forward", "1", FCVAR_ARCHIVE);
	m_side           = gEngfuncs.pfnRegisterVariable("m_side", "0.8", FCVAR_ARCHIVE);
	m_pitch          = gEngfuncs.pfnRegisterVariable("m_pitch", "0.022", FCVAR_ARCHIVE);  /* the engine's */
	m_yaw            = gEngfuncs.pfnRegisterVariable("m_yaw", "0.022", FCVAR_ARCHIVE);    /* the engine's */
	/* Kept so the 1999 config.cfg loads without "unknown command". */
	gEngfuncs.pfnRegisterVariable("m_filter", "0", FCVAR_ARCHIVE);
	gEngfuncs.pfnRegisterVariable("joystick", "0", FCVAR_ARCHIVE);
}

static float Sensitivity(void)
{
	return era_client_sensitivity != 0 ? era_client_sensitivity : sensitivity->value;
}

static void ClampAngles(float *a)
{
	if (a[0] > cl_pitchdown->value) a[0] = cl_pitchdown->value;
	if (a[0] < -cl_pitchup->value) a[0] = -cl_pitchup->value;
	if (a[2] > 50) a[2] = 50;
	if (a[2] < -50) a[2] = -50;
}

/* Keyboard turning and looking. */
static void AdjustAngles(float frametime, float *a)
{
	const float speed = (in_speed.state & 1) ? frametime * cl_anglespeedkey->value : frametime;

	if (!(in_strafe.state & 1)) {
		a[1] -= speed * cl_yawspeed->value * KeyState(&in_right);
		a[1] += speed * cl_yawspeed->value * KeyState(&in_left);
		a[1] = fmodf(a[1], 360.0f);
	}
	if (in_klook.state & 1) {
		a[0] -= speed * cl_pitchspeed->value * KeyState(&in_forward);
		a[0] += speed * cl_pitchspeed->value * KeyState(&in_back);
	}
	a[0] -= speed * cl_pitchspeed->value * KeyState(&in_lookup);
	a[0] += speed * cl_pitchspeed->value * KeyState(&in_lookdown);
	ClampAngles(a);
}

static const struct { kbutton_t *b; int bit; } button_map[] = {
	{ &in_attack, IN_ATTACK }, { &in_duck, IN_DUCK }, { &in_jump, IN_JUMP },
	{ &in_forward, IN_FORWARD }, { &in_back, IN_BACK }, { &in_use, IN_USE },
	{ &in_left, IN_LEFT }, { &in_right, IN_RIGHT }, { &in_moveleft, IN_MOVELEFT },
	{ &in_moveright, IN_MOVERIGHT }, { &in_attack2, IN_ATTACK2 }, { &in_reload, IN_RELOAD },
};
#define N_BUTTONS (sizeof(button_map) / sizeof(button_map[0]))

static int ButtonBits(void)
{
	int bits = 0;

	for (size_t i = 0; i < N_BUTTONS; i++) {
		if (button_map[i].b->state & 3)
			bits |= button_map[i].bit;
		button_map[i].b->state &= ~2;   /* a tap counts once */
	}
	return bits;
}

int Era_HeldButtons(void)
{
	int bits = 0;
	for (size_t i = 0; i < N_BUTTONS; i++)
		if (button_map[i].b->state & 3)
			bits |= button_map[i].bit;
	return bits;
}

void Era_ReleaseButtons(int bits)
{
	for (size_t i = 0; i < N_BUTTONS; i++)
		if (bits & button_map[i].bit) {
			button_map[i].b->down[0] = button_map[i].b->down[1] = 0;
			button_map[i].b->state = 0;
		}
}

ERA_EXPORT void CL_CreateMove(float frametime, struct usercmd_s *cmd, int active)
{
	vec3_t a;

	memset(cmd, 0, sizeof(*cmd));
	gEngfuncs.GetViewAngles(a);

	if (active) {
		AdjustAngles(frametime, a);

		/* The engine's deltas are pixels times m_yaw/m_pitch; recover the
		 * pixels for the parts that move instead of look. */
		const float s = Sensitivity();
		const float px = m_yaw->value != 0 ? -look_yaw / m_yaw->value : 0;
		const float py = m_pitch->value != 0 ? look_pitch / m_pitch->value : 0;
		const int mlook = in_mlook.state & 1;

		if ((in_strafe.state & 1) || (lookstrafe->value && mlook))
			cmd->sidemove += m_side->value * px * s;
		else
			a[1] += look_yaw * s;
		if (mlook && !(in_strafe.state & 1))
			a[0] += look_pitch * s;
		else if ((in_strafe.state & 1) && gEngfuncs.IsNoClipping())
			cmd->upmove -= m_forward->value * py * s;
		else
			cmd->forwardmove -= m_forward->value * py * s;
		ClampAngles(a);
		gEngfuncs.SetViewAngles(a);

		if (in_strafe.state & 1) {
			cmd->sidemove += cl_sidespeed->value * KeyState(&in_right);
			cmd->sidemove -= cl_sidespeed->value * KeyState(&in_left);
		}
		cmd->sidemove += cl_sidespeed->value * KeyState(&in_moveright);
		cmd->sidemove -= cl_sidespeed->value * KeyState(&in_moveleft);
		cmd->upmove += cl_upspeed->value * KeyState(&in_up);
		cmd->upmove -= cl_upspeed->value * KeyState(&in_down);
		if (!(in_klook.state & 1)) {
			cmd->forwardmove += cl_forwardspeed->value * KeyState(&in_forward);
			cmd->forwardmove -= cl_backspeed->value * KeyState(&in_back);
		}

		/* Touch sticks and gamepads: -1..1 on each axis. */
		cmd->forwardmove += move_forward * cl_forwardspeed->value;
		cmd->sidemove += move_side * cl_sidespeed->value;

		if (in_speed.state & 1) {
			cmd->forwardmove *= cl_movespeedkey->value;
			cmd->sidemove *= cl_movespeedkey->value;
			cmd->upmove *= cl_movespeedkey->value;
		}

		/* Keep within the server's maxspeed for this player. */
		const float maxspeed = gEngfuncs.GetClientMaxspeed();
		if (maxspeed > 0) {
			const float len = sqrtf(cmd->forwardmove * cmd->forwardmove +
				cmd->sidemove * cmd->sidemove + cmd->upmove * cmd->upmove);
			if (len > maxspeed) {
				const float r = maxspeed / len;
				cmd->forwardmove *= r; cmd->sidemove *= r; cmd->upmove *= r;
			}
		}
	}
	look_yaw = look_pitch = 0;

	cmd->impulse = (byte)in_impulse;
	in_impulse = 0;
	cmd->buttons = (unsigned short)ButtonBits();
	cmd->viewangles[0] = a[0];
	cmd->viewangles[1] = a[1];
	cmd->viewangles[2] = a[2];
}

/* Xash3D FWGS: mouse, touch and gamepad look, already scaled by m_yaw/m_pitch. */
ERA_EXPORT void IN_ClientLookEvent(float relyaw, float relpitch)
{
	look_yaw += relyaw;
	look_pitch += relpitch;
}

/* Xash3D FWGS: touch stick and gamepad movement, -1..1. */
ERA_EXPORT void IN_ClientMoveEvent(float forwardmove, float sidemove)
{
	move_forward = forwardmove;
	move_side = sidemove;
}

/* Mouse buttons become key events, as they were in 1999. */
ERA_EXPORT void IN_MouseEvent(int mstate)
{
	for (int i = 0; i < 5; i++) {
		const int bit = 1 << i;
		if ((mstate & bit) != (mouse_buttons & bit))
			gEngfuncs.Key_Event(K_MOUSE1 + i, (mstate & bit) ? 1 : 0);
	}
	mouse_buttons = mstate;
}

ERA_EXPORT void IN_ActivateMouse(void) {}
ERA_EXPORT void IN_DeactivateMouse(void) {}
ERA_EXPORT void IN_Accumulate(void) {}

ERA_EXPORT void IN_ClearStates(void)
{
	look_yaw = look_pitch = 0;
	move_forward = move_side = 0;
	mouse_buttons = 0;
}

ERA_EXPORT void *KB_Find(const char *name)
{
	static const struct { const char *name; kbutton_t *b; } map[] = {
		{ "in_mlook", &in_mlook }, { "in_klook", &in_klook }, { "in_jlook", &in_jlook },
		{ "in_left", &in_left }, { "in_right", &in_right }, { "in_forward", &in_forward },
		{ "in_back", &in_back }, { "in_lookup", &in_lookup }, { "in_lookdown", &in_lookdown },
		{ "in_moveleft", &in_moveleft }, { "in_moveright", &in_moveright },
		{ "in_strafe", &in_strafe }, { "in_speed", &in_speed }, { "in_use", &in_use },
		{ "in_jump", &in_jump }, { "in_attack", &in_attack }, { "in_attack2", &in_attack2 },
		{ "in_up", &in_up }, { "in_down", &in_down }, { "in_duck", &in_duck },
		{ "in_reload", &in_reload }, { "in_graph", &in_graph },
	};
	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
		if (!strcmp(name, map[i].name))
			return map[i].b;
	return NULL;
}
