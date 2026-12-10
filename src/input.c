//
//   input.c
//
//   Copyright 2026 Meritous Android port contributors
//
//   This file is part of Meritous.
//
//   Meritous is free software: you can redistribute it and/or modify
//   it under the terms of the GNU General Public License as published by
//   the Free Software Foundation, either version 3 of the License, or
//   (at your option) any later version.
//
//   Meritous is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//   GNU General Public License for more details.
//
//   You should have received a copy of the GNU General Public License
//   along with Meritous.  If not, see <http://www.gnu.org/licenses/>.
//

#include <math.h>
#include <string.h>
#include <SDL.h>

#include "input.h"
#include "platform.h"

// From levelblit.c
extern unsigned char font_data[128][8][8];
extern int game_paused;

// Marks key events we generate, so they are not mistaken for a physical
// keyboard (which hides the touch overlay).
#define SYNTHETIC_WINDOW_ID 0x7EA7u
// The Enter sent by a tap on the picture carries this id instead, so the tap
// position is handed to the game in the same polling pass as its Enter
// (SDL_PollEvent defers events pushed during a pass to the next pass).
#define TAP_WINDOW_ID 0x7EA8u

// ---------------------------------------------------------------------------
// Synthetic keys

// Keys currently held down on behalf of touch/gamepad, with a reference count
// per source so the joystick and the d-pad don't release each other's keys.
enum { SRC_TOUCH = 0, SRC_PAD = 1, NUM_SRC };
static Uint8 held[NUM_SRC][8];

enum { KI_UP, KI_DOWN, KI_LEFT, KI_RIGHT, KI_SPACE, KI_RETURN, KI_COUNT };
static const SDL_Keycode held_keys[KI_COUNT] = {
	SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_SPACE, SDLK_RETURN
};

static void PushKey(SDL_Keycode k, int down)
{
	SDL_Event ev;
	SDL_zero(ev);
	ev.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	ev.key.timestamp = SDL_GetTicks();
	ev.key.windowID = SYNTHETIC_WINDOW_ID;
	ev.key.state = down ? SDL_PRESSED : SDL_RELEASED;
	ev.key.keysym.sym = k;
	ev.key.keysym.scancode = SDL_GetScancodeFromKey(k);
	SDL_PushEvent(&ev);
}

static void TapKey(SDL_Keycode k)
{
	PushKey(k, 1);
	PushKey(k, 0);
}

static void SetHeld(int src, int ki, int down)
{
	int other = held[!src][ki];
	if (held[src][ki] == (down != 0)) return;
	held[src][ki] = (down != 0);
	// Only send an edge if the other source isn't holding the same key.
	if (!other) PushKey(held_keys[ki], down);
}

static void ReleaseAll(int src)
{
	int i;
	for (i = 0; i < KI_COUNT; i++) SetHeld(src, i, 0);
}

// ---------------------------------------------------------------------------
// Touch controls

enum { B_PSI, B_USE, B_MAP, B_HELP, B_PAUSE, B_MENU, NUM_BUTTONS };

typedef struct {
	const char *label;
	SDL_Keycode key;     // key sent
	int held_index;      // KI_* if the key is held while pressed, else -1
	float cx, cy, r;     // layout in output pixels
	int pressed;
	SDL_FingerID finger;
	SDL_Texture *label_tex;
	int label_w;
} Button;

static Button buttons[NUM_BUTTONS] = {
	{ "PSI",  SDLK_SPACE,  KI_SPACE,  0, 0, 0, 0, 0, NULL, 0 },
	{ "USE",  SDLK_RETURN, KI_RETURN, 0, 0, 0, 0, 0, NULL, 0 },
	{ "MAP",  SDLK_TAB,    -1,        0, 0, 0, 0, 0, NULL, 0 },
	{ "?",    SDLK_h,      -1,        0, 0, 0, 0, 0, NULL, 0 },
	{ "II",   SDLK_p,      -1,        0, 0, 0, 0, 0, NULL, 0 },
	{ "MENU", SDLK_ESCAPE, -1,        0, 0, 0, 0, 0, NULL, 0 },
};

static struct {
	int active;
	SDL_FingerID finger;
	float bx, by;        // base centre (where the finger landed)
	float kx, ky;        // knob position
	float rest_x, rest_y;
	float r;
} joy;

static struct {
	int active;
	SDL_FingerID finger;
	float x, y;
	Uint32 t;
} tapcand;

static struct {
	int gx, gy;
	int valid;
} last_tap, pending_tap;

static int touch_visible = 0;
static int out_w = 0, out_h = 0;
static SDL_Rect game_rect = { 0, 0, 640, 480 };
static float joy_zone_right = 0;   // x below which a touch drives the joystick
static float joy_zone_top = 0;     // y above which it doesn't (menu button row)

static SDL_Texture *disc_tex = NULL;
static int labels_made = 0;
static SDL_Texture *ring_tex = NULL;
static SDL_GameController *pad = NULL;

static SDL_Texture *MakeCircleTexture(SDL_Renderer *r, int ring)
{
	const int S = 256;
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, S, S, 32, SDL_PIXELFORMAT_ARGB8888);
	SDL_Texture *t;
	int x, y;
	if (!s) return NULL;
	for (y = 0; y < S; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
		for (x = 0; x < S; x++) {
			float dx = x + 0.5f - S / 2.0f, dy = y + 0.5f - S / 2.0f;
			float d = sqrtf(dx * dx + dy * dy) / (S / 2.0f);   // 0..1 at edge
			float a;
			if (ring) {
				// Ring between 0.86 and 1.0, anti-aliased.
				a = 1.0f - fabsf(d - 0.93f) / 0.07f;
			} else {
				a = (1.0f - d) * (S / 2.0f);   // edge AA over ~1px
			}
			if (a < 0) a = 0;
			if (a > 1) a = 1;
			row[x] = ((Uint32)(a * 255.0f) << 24) | 0x00FFFFFFu;
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

static SDL_Texture *MakeLabelTexture(SDL_Renderer *r, const char *text, int *w)
{
	int len = (int)strlen(text), i, x, y;
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, len * 8, 8, 32, SDL_PIXELFORMAT_ARGB8888);
	SDL_Texture *t;
	if (!s) return NULL;
	for (y = 0; y < 8; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
		for (i = 0; i < len; i++) {
			int c = (unsigned char)text[i] & 127;
			for (x = 0; x < 8; x++) {
				row[i * 8 + x] = ((Uint32)font_data[c][x][y] << 24) | 0x00FFFFFFu;
			}
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t) {
		SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
	}
	*w = len * 8;
	return t;
}

void Input_Init(SDL_Renderer *renderer)
{
	int i;
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	disc_tex = MakeCircleTexture(renderer, 0);
	ring_tex = MakeCircleTexture(renderer, 1);
	// Labels use the game's font, which is loaded after the video is set
	// up, so they are made on first draw.
	(void)i;
	// Show the controls from the start on touch devices (phones).
	touch_visible = SDL_GetNumTouchDevices() > 0;
#ifndef __ANDROID__
	// On desktop the overlay appears once the screen is actually touched.
	touch_visible = 0;
#endif
}

void Input_Shutdown(void)
{
	int i;
	for (i = 0; i < NUM_BUTTONS; i++) {
		if (buttons[i].label_tex) SDL_DestroyTexture(buttons[i].label_tex);
		buttons[i].label_tex = NULL;
	}
	if (disc_tex) SDL_DestroyTexture(disc_tex);
	if (ring_tex) SDL_DestroyTexture(ring_tex);
	disc_tex = ring_tex = NULL;
	if (pad) SDL_GameControllerClose(pad);
	pad = NULL;
}

// Place controls for an output of w x h with the game picture at g.
static void Layout(int w, int h, const SDL_Rect *g)
{
	float H = (float)h;
	float bar_l = (float)g->x;
	float bar_r = (float)(w - (g->x + g->w));
	float big = 0.12f * H, mid = 0.085f * H, small = 0.05f * H, m = 0.05f * H;
	float col_x, sx[3];
	int i;

	out_w = w;
	out_h = h;
	game_rect = *g;

	// Right-hand column: PSI (bottom), USE above it. Centred in the right
	// letterbox bar if it is wide enough, otherwise hugging the edge over
	// the picture.
	if (bar_r >= 2 * big + m) col_x = w - bar_r / 2;
	else col_x = w - big - m;
	buttons[B_PSI].cx = col_x;
	buttons[B_PSI].cy = H - big - m * 1.6f;
	buttons[B_PSI].r = big;
	buttons[B_USE].cx = col_x;
	buttons[B_USE].cy = buttons[B_PSI].cy - big - mid - m * 1.2f;
	buttons[B_USE].r = mid;

	// Small buttons along the top of the right side: MAP, ?, II.
	if (bar_r >= 6 * small + 2 * m) {
		float x0 = w - bar_r;
		sx[0] = x0 + bar_r * 0.22f; sx[1] = x0 + bar_r * 0.5f; sx[2] = x0 + bar_r * 0.78f;
	} else {
		sx[2] = w - small - m * 0.6f;
		sx[1] = sx[2] - 2.4f * small;
		sx[0] = sx[1] - 2.4f * small;
	}
	for (i = 0; i < 3; i++) {
		buttons[B_MAP + i].cx = sx[i];
		buttons[B_MAP + i].cy = small + m * 0.8f;
		buttons[B_MAP + i].r = small;
	}

	// MENU (Escape) at the top of the left side.
	buttons[B_MENU].r = small * 1.1f;
	buttons[B_MENU].cx = (bar_l >= 2 * buttons[B_MENU].r + m) ? bar_l / 2 : buttons[B_MENU].r + m * 0.6f;
	buttons[B_MENU].cy = small + m * 0.8f;

	// Joystick: floating; rests in the lower part of the left bar.
	joy.r = 0.15f * H;
	joy.rest_x = (bar_l >= 2 * joy.r + m) ? bar_l / 2 : joy.r + m;
	joy.rest_y = H - joy.r - m * 1.6f;
	// Any touch in the left bar, or the left third of the picture, drives it.
	joy_zone_right = (float)g->x + g->w * 0.33f;
	if (joy_zone_right < joy.rest_x + joy.r) joy_zone_right = joy.rest_x + joy.r;
	joy_zone_top = buttons[B_MENU].cy + buttons[B_MENU].r * 1.3f;
}

static int HitButton(float x, float y)
{
	int i, best = -1;
	float bestd = 1e9f;
	for (i = 0; i < NUM_BUTTONS; i++) {
		float dx = x - buttons[i].cx, dy = y - buttons[i].cy;
		float d = sqrtf(dx * dx + dy * dy);
		// Generous hit area: 1.3x the drawn radius.
		if (d < buttons[i].r * 1.3f && d < bestd) {
			best = i;
			bestd = d;
		}
	}
	return best;
}

static void UpdateJoystickKeys(void)
{
	float dx = joy.kx - joy.bx, dy = joy.ky - joy.by;
	float nx = dx / joy.r, ny = dy / joy.r;
	const float T = 0.35f;   // dead zone / diagonal threshold
	SetHeld(SRC_TOUCH, KI_UP, joy.active && ny < -T);
	SetHeld(SRC_TOUCH, KI_DOWN, joy.active && ny > T);
	SetHeld(SRC_TOUCH, KI_LEFT, joy.active && nx < -T);
	SetHeld(SRC_TOUCH, KI_RIGHT, joy.active && nx > T);
}

static void MoveKnob(float x, float y)
{
	float dx = x - joy.bx, dy = y - joy.by;
	float d = sqrtf(dx * dx + dy * dy);
	if (d > joy.r) {
		// Drag the base along so the stick never "sticks" past the rim.
		float over = d - joy.r;
		joy.bx += dx / d * over;
		joy.by += dy / d * over;
	}
	joy.kx = x;
	joy.ky = y;
	UpdateJoystickKeys();
}

static void FingerDown(SDL_FingerID id, float x, float y)
{
	int b = HitButton(x, y);
	Platform_DebugLog("  FingerDown %.0f,%.0f button=%d zone<%.0f top>%.0f game=%d,%d %dx%d", x, y, b,
	                  joy_zone_right, joy_zone_top, game_rect.x, game_rect.y, game_rect.w, game_rect.h);
	touch_visible = 1;

	if (b >= 0 && !buttons[b].pressed) {
		buttons[b].pressed = 1;
		buttons[b].finger = id;
		if (buttons[b].held_index >= 0) SetHeld(SRC_TOUCH, buttons[b].held_index, 1);
		else TapKey(buttons[b].key);
		return;
	}
	if (!joy.active && x < joy_zone_right && y > joy_zone_top) {
		joy.active = 1;
		joy.finger = id;
		joy.bx = x;
		joy.by = y;
		MoveKnob(x, y);
		return;
	}
	if (!tapcand.active &&
	    x >= game_rect.x && x < game_rect.x + game_rect.w &&
	    y >= game_rect.y && y < game_rect.y + game_rect.h) {
		tapcand.active = 1;
		tapcand.finger = id;
		tapcand.x = x;
		tapcand.y = y;
		tapcand.t = SDL_GetTicks();
	}
}

static void FingerMove(SDL_FingerID id, float x, float y)
{
	if (joy.active && joy.finger == id) {
		MoveKnob(x, y);
	}
	if (tapcand.active && tapcand.finger == id) {
		float dx = x - tapcand.x, dy = y - tapcand.y;
		if (sqrtf(dx * dx + dy * dy) > 0.04f * out_h) tapcand.active = 0;  // a drag, not a tap
	}
}

static void FingerUp(SDL_FingerID id, float x, float y)
{
	int i;
	for (i = 0; i < NUM_BUTTONS; i++) {
		if (buttons[i].pressed && buttons[i].finger == id) {
			buttons[i].pressed = 0;
			if (buttons[i].held_index >= 0) SetHeld(SRC_TOUCH, buttons[i].held_index, 0);
		}
	}
	if (joy.active && joy.finger == id) {
		joy.active = 0;
		UpdateJoystickKeys();
	}
	if (tapcand.active && tapcand.finger == id) {
		tapcand.active = 0;
		Platform_DebugLog("  tap candidate up after %u ms", SDL_GetTicks() - tapcand.t);
		if (SDL_GetTicks() - tapcand.t < 600) {
			// A tap on the picture acts as Enter (advance text, confirm,
			// activate), and its position is kept for the title menu.
			SDL_Event ev;
			pending_tap.gx = (int)((x - game_rect.x) * 640.0f / game_rect.w);
			pending_tap.gy = (int)((y - game_rect.y) * 480.0f / game_rect.h);
			pending_tap.valid = 1;
			SDL_zero(ev);
			ev.type = SDL_KEYDOWN;
			ev.key.timestamp = SDL_GetTicks();
			ev.key.windowID = TAP_WINDOW_ID;
			ev.key.state = SDL_PRESSED;
			ev.key.keysym.sym = SDLK_RETURN;
			ev.key.keysym.scancode = SDL_SCANCODE_RETURN;
			SDL_PushEvent(&ev);
			ev.type = SDL_KEYUP;
			ev.key.state = SDL_RELEASED;
			SDL_PushEvent(&ev);
		}
	}
}

static void ReleaseAllTouch(void)
{
	int i;
	for (i = 0; i < NUM_BUTTONS; i++) buttons[i].pressed = 0;
	joy.active = 0;
	tapcand.active = 0;
	ReleaseAll(SRC_TOUCH);
}

void Input_ClearTap(void)
{
	last_tap.valid = 0;
}


int Input_ConsumeTap(int *gx, int *gy)
{
	if (!last_tap.valid) return 0;
	last_tap.valid = 0;
	Platform_DebugLog("  ConsumeTap -> %d,%d", last_tap.gx, last_tap.gy);
	*gx = last_tap.gx;
	*gy = last_tap.gy;
	return 1;
}

// ---------------------------------------------------------------------------
// Gamepad

static void PadButton(Uint8 button, int down)
{
	switch (button) {
	case SDL_CONTROLLER_BUTTON_DPAD_UP:    SetHeld(SRC_PAD, KI_UP, down); break;
	case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  SetHeld(SRC_PAD, KI_DOWN, down); break;
	case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  SetHeld(SRC_PAD, KI_LEFT, down); break;
	case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: SetHeld(SRC_PAD, KI_RIGHT, down); break;
	case SDL_CONTROLLER_BUTTON_A:          SetHeld(SRC_PAD, KI_SPACE, down); break;   // psi
	case SDL_CONTROLLER_BUTTON_B:          SetHeld(SRC_PAD, KI_RETURN, down); break;  // use
	case SDL_CONTROLLER_BUTTON_X:          if (down) TapKey(SDLK_TAB); break;         // map
	case SDL_CONTROLLER_BUTTON_Y:          if (down) TapKey(SDLK_h); break;           // help
	case SDL_CONTROLLER_BUTTON_START:      if (down) TapKey(SDLK_p); break;           // pause
	case SDL_CONTROLLER_BUTTON_BACK:       if (down) TapKey(SDLK_ESCAPE); break;      // menu
	default: break;
	}
}

static void PadAxis(Uint8 axis, Sint16 value)
{
	// Left stick with hysteresis: on above 50%, off below 35%.
	const int on = 16384, off = 11500;
	int neg_ki, pos_ki;
	if (axis == SDL_CONTROLLER_AXIS_LEFTX) { neg_ki = KI_LEFT; pos_ki = KI_RIGHT; }
	else if (axis == SDL_CONTROLLER_AXIS_LEFTY) { neg_ki = KI_UP; pos_ki = KI_DOWN; }
	else return;
	// The stick shares held[SRC_PAD] with the d-pad; that is fine in practice.
	if (value < -on) SetHeld(SRC_PAD, neg_ki, 1);
	else if (value > -off) SetHeld(SRC_PAD, neg_ki, 0);
	if (value > on) SetHeld(SRC_PAD, pos_ki, 1);
	else if (value < off) SetHeld(SRC_PAD, pos_ki, 0);
}

// ---------------------------------------------------------------------------

int Input_HandleEvent(SDL_Event *ev)
{
	switch (ev->type) {
	case SDL_FINGERDOWN:
		FingerDown(ev->tfinger.fingerId, ev->tfinger.x * out_w, ev->tfinger.y * out_h);
		return 1;
	case SDL_FINGERMOTION:
		FingerMove(ev->tfinger.fingerId, ev->tfinger.x * out_w, ev->tfinger.y * out_h);
		return 1;
	case SDL_FINGERUP:
		FingerUp(ev->tfinger.fingerId, ev->tfinger.x * out_w, ev->tfinger.y * out_h);
		return 1;

	case SDL_CONTROLLERDEVICEADDED:
		if (!pad) pad = SDL_GameControllerOpen(ev->cdevice.which);
		return 1;
	case SDL_CONTROLLERDEVICEREMOVED:
		if (pad && ev->cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
			SDL_GameControllerClose(pad);
			pad = NULL;
			ReleaseAll(SRC_PAD);
		}
		return 1;
	case SDL_CONTROLLERBUTTONDOWN:
	case SDL_CONTROLLERBUTTONUP:
		touch_visible = 0;
		PadButton(ev->cbutton.button, ev->type == SDL_CONTROLLERBUTTONDOWN);
		return 1;
	case SDL_CONTROLLERAXISMOTION:
		PadAxis(ev->caxis.axis, ev->caxis.value);
		return 1;

	case SDL_KEYDOWN:
		if (ev->key.windowID == TAP_WINDOW_ID) {
			// The game is about to see this tap's Enter: publish its position.
			last_tap = pending_tap;
			pending_tap.valid = 0;
			return 0;
		}
		// A real keyboard hides the touch overlay (Back key excepted).
		if (ev->key.windowID != SYNTHETIC_WINDOW_ID && ev->key.keysym.sym != SDLK_AC_BACK) {
			touch_visible = 0;
		}
		return 0;

	case SDL_APP_WILLENTERBACKGROUND:
		// Let go of everything and pause gameplay while the app is away.
		ReleaseAllTouch();
		ReleaseAll(SRC_PAD);
		if (!game_paused) TapKey(SDLK_p);
		return 1;
	case SDL_WINDOWEVENT:
		if (ev->window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
			ReleaseAllTouch();
			ReleaseAll(SRC_PAD);
		}
		return 0;
	default:
		return 0;
	}
}

// ---------------------------------------------------------------------------
// Drawing

static void DrawCircle(SDL_Renderer *r, SDL_Texture *t, float cx, float cy, float rad,
                       Uint8 cr, Uint8 cg, Uint8 cb, Uint8 a)
{
	SDL_Rect d;
	if (!t) return;
	d.x = (int)(cx - rad);
	d.y = (int)(cy - rad);
	d.w = d.h = (int)(rad * 2);
	SDL_SetTextureColorMod(t, cr, cg, cb);
	SDL_SetTextureAlphaMod(t, a);
	SDL_RenderCopy(r, t, NULL, &d);
}

void Input_Draw(SDL_Renderer *renderer, int w, int h, const SDL_Rect *game)
{
	int i;
	// Pale cyan to match the game's palette.
	const Uint8 cr = 170, cg = 225, cb = 255;

	if (w != out_w || h != out_h || game->x != game_rect.x || game->w != game_rect.w)
		Layout(w, h, game);
	if (!touch_visible) return;
	if (!labels_made) {
		labels_made = 1;
		for (i = 0; i < NUM_BUTTONS; i++) {
			buttons[i].label_tex = MakeLabelTexture(renderer, buttons[i].label, &buttons[i].label_w);
		}
	}

	// Joystick: base + knob, at rest position when not in use.
	{
		float bx = joy.active ? joy.bx : joy.rest_x;
		float by = joy.active ? joy.by : joy.rest_y;
		float kx = joy.active ? joy.kx : bx;
		float ky = joy.active ? joy.ky : by;
		DrawCircle(renderer, disc_tex, bx, by, joy.r, cr, cg, cb, joy.active ? 45 : 30);
		DrawCircle(renderer, ring_tex, bx, by, joy.r, cr, cg, cb, joy.active ? 150 : 90);
		DrawCircle(renderer, disc_tex, kx, ky, joy.r * 0.42f, cr, cg, cb, joy.active ? 140 : 80);
	}

	for (i = 0; i < NUM_BUTTONS; i++) {
		Button *b = &buttons[i];
		int scale;
		SDL_Rect d;
		DrawCircle(renderer, disc_tex, b->cx, b->cy, b->r, cr, cg, cb, b->pressed ? 130 : 45);
		DrawCircle(renderer, ring_tex, b->cx, b->cy, b->r, cr, cg, cb, b->pressed ? 220 : 120);
		if (b->label_tex) {
			// Integer scale so the 8x8 font stays crisp; label fits the circle.
			scale = (int)(b->r * 1.3f / b->label_w);
			if (scale > (int)(b->r * 0.5f / 8)) scale = (int)(b->r * 0.5f / 8);
			if (scale < 1) scale = 1;
			d.w = b->label_w * scale;
			d.h = 8 * scale;
			d.x = (int)(b->cx - d.w / 2);
			d.y = (int)(b->cy - d.h / 2);
			SDL_SetTextureAlphaMod(b->label_tex, b->pressed ? 255 : 170);
			SDL_RenderCopy(renderer, b->label_tex, NULL, &d);
		}
	}
}
