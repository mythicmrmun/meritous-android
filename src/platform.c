//
//   platform.c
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <SDL.h>

#ifdef _WIN32
#include <direct.h>
#define chdir _chdir
#elif !defined(__ANDROID__)
#include <unistd.h>
#endif

#include "platform.h"
#include "input.h"

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture *texture = NULL;
static Uint32 phys_lut[256];   // physical palette as ARGB8888
static Uint32 *frame_argb = NULL;
static int frame_w, frame_h;

#ifndef __ANDROID__
// ---------------------------------------------------------------------------
// Desktop autotest: MERITOUS_AUTOTEST="frame:action;frame:action;..."
// lets the game be driven and checked without a human or any desktop
// automation. frame = number of presented frames. Actions:
//   Key     tap a key (SDL key name, e.g. Return, Space, Up, Tab, Escape)
//   +Key    press and hold        -Key   release
//   shot=N  save the presented frame as N.bmp (in the working directory)
//   quit    exit the game
//   fd=id,x,y / fm=id,x,y / fu=id,x,y   finger down / move / up at
//           normalized window coordinates (0..1), to test touch controls
// MERITOUS_WINDOW=WxH sets the (hidden) window size, e.g. 2392x1080 to
// match a phone in landscape.
// Everything done is logged to autotest.log.
static char *autotest = NULL;
static FILE *autotest_log = NULL;
static SDL_Keycode autotest_release = SDLK_UNKNOWN;

static void PushKey(SDL_Keycode k, int down)
{
	SDL_Event ev;
	SDL_zero(ev);
	ev.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	ev.key.state = down ? SDL_PRESSED : SDL_RELEASED;
	ev.key.keysym.sym = k;
	ev.key.keysym.scancode = SDL_GetScancodeFromKey(k);
	SDL_PushEvent(&ev);
}

void Platform_DebugLog(const char *fmt, ...)
{
	va_list ap;
	if (!autotest_log) return;
	va_start(ap, fmt);
	vfprintf(autotest_log, fmt, ap);
	va_end(ap);
	fputc('\n', autotest_log);
	fflush(autotest_log);
}

static void PushFinger(Uint32 type, const char *args)
{
	SDL_Event ev;
	int id = 1;
	float x = 0, y = 0;
	SDL_zero(ev);
	char *end;
	id = (int)SDL_strtol(args, &end, 10);
	if (*end == ',') x = (float)SDL_strtod(end + 1, &end);
	if (*end == ',') y = (float)SDL_strtod(end + 1, &end);
	ev.type = type;
	ev.tfinger.timestamp = SDL_GetTicks();
	ev.tfinger.touchId = 1;
	ev.tfinger.fingerId = id;
	ev.tfinger.x = x;
	ev.tfinger.y = y;
	ev.tfinger.pressure = 1.0f;
	if (autotest_log) {
		int ow = 0, oh = 0, ww = 0, wh = 0;
		SDL_GetRendererOutputSize(renderer, &ow, &oh);
		SDL_GetWindowSize(window, &ww, &wh);
		fprintf(autotest_log, "  finger %d (%.3f, %.3f) output %dx%d window %dx%d\n", id, x, y, ow, oh, ww, wh);
	}
	SDL_PushEvent(&ev);
}

static void SaveFrame(const char *name)
{
	// Captures the whole rendered output (game picture + touch overlay).
	char fn[256];
	int ow, oh;
	SDL_Surface *s;
	SDL_GetRendererOutputSize(renderer, &ow, &oh);
	s = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
	SDL_snprintf(fn, sizeof(fn), "%s.bmp", name);
	if (s) {
		SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
		SDL_SaveBMP(s, fn);
		SDL_FreeSurface(s);
	}
}

static void AutotestFrame(int frame)
{
	char *p, *entry, *save = NULL, *copy;
	if (!autotest) return;
	if (autotest_release != SDLK_UNKNOWN) {
		PushKey(autotest_release, 0);
		autotest_release = SDLK_UNKNOWN;
	}
	copy = SDL_strdup(autotest);
	for (entry = SDL_strtokr(copy, ";", &save); entry; entry = SDL_strtokr(NULL, ";", &save)) {
		int f = SDL_atoi(entry);
		if (f != frame) continue;
		p = SDL_strchr(entry, ':');
		if (!p) continue;
		p++;
		if (autotest_log) { fprintf(autotest_log, "frame %d: %s\n", frame, p); fflush(autotest_log); }
		if (!SDL_strncmp(p, "shot=", 5)) {
			SaveFrame(p + 5);
		} else if (!SDL_strcmp(p, "quit")) {
			if (autotest_log) fclose(autotest_log);
			exit(0);
		} else if (!SDL_strncmp(p, "fd=", 3)) {
			PushFinger(SDL_FINGERDOWN, p + 3);
		} else if (!SDL_strncmp(p, "fm=", 3)) {
			PushFinger(SDL_FINGERMOTION, p + 3);
		} else if (!SDL_strncmp(p, "fu=", 3)) {
			PushFinger(SDL_FINGERUP, p + 3);
		} else if (p[0] == '+' || p[0] == '-') {
			PushKey(SDL_GetKeyFromName(p + 1), p[0] == '+');
		} else {
			SDL_Keycode k = SDL_GetKeyFromName(p);
			PushKey(k, 1);
			autotest_release = k;
		}
	}
	SDL_free(copy);
}
#endif

static void ChangeToBaseDir(void)
{
#ifndef __ANDROID__
	// Data is looked up relative to the executable ("dat/..."), so the game
	// works no matter which directory it is launched from.
	char *base = SDL_GetBasePath();
	if (base) {
		if (chdir(base) != 0) {
			SDL_Log("Could not chdir to %s", base);
		}
		SDL_free(base);
	}
#endif
}

SDL_Surface *Platform_InitVideo(int w, int h, int fullscreen, const char *title, SDL_Surface *icon)
{
	Uint32 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
	int win_w = w, win_h = h;
	SDL_Surface *screen;
	SDL_DisplayMode dm;
	int i;

#ifdef __ANDROID__
	fullscreen = 1;
#endif
	if (fullscreen) {
		flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
	} else if (SDL_GetDesktopDisplayMode(0, &dm) == 0) {
		// Open at the largest integer scale that comfortably fits the desktop.
		int scale = 1;
		while ((w * (scale + 1) <= dm.w * 9 / 10) && (h * (scale + 1) <= dm.h * 9 / 10)) scale++;
		win_w = w * scale;
		win_h = h * scale;
	}

#ifndef __ANDROID__
	// Autotest runs headless: never show a window or take keyboard focus.
	if (autotest) {
		flags |= SDL_WINDOW_HIDDEN;
		flags &= ~SDL_WINDOW_FULLSCREEN_DESKTOP;
	}
	if (getenv("MERITOUS_WINDOW")) {
		SDL_sscanf(getenv("MERITOUS_WINDOW"), "%dx%d", &win_w, &win_h);
		flags &= ~SDL_WINDOW_FULLSCREEN_DESKTOP;
	}
#endif
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
	window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
	                          win_w, win_h, flags);
	if (!window) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateWindow: %s", SDL_GetError());
		exit(1);
	}
	if (icon) SDL_SetWindowIcon(window, icon);

	renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
	if (!renderer) renderer = SDL_CreateRenderer(window, -1, 0);
	if (!renderer) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateRenderer: %s", SDL_GetError());
		exit(1);
	}
	Input_Init(renderer);

	texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
	                            SDL_TEXTUREACCESS_STREAMING, w, h);
	if (!texture) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateTexture: %s", SDL_GetError());
		exit(1);
	}

	screen = SDL_CreateRGBSurfaceWithFormat(0, w, h, 8, SDL_PIXELFORMAT_INDEX8);
	if (!screen) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Screen surface: %s", SDL_GetError());
		exit(1);
	}
	frame_w = w;
	frame_h = h;
	frame_argb = malloc(w * h * sizeof(Uint32));

	// Start with a greyscale palette for both logical and physical.
	for (i = 0; i < 256; i++) {
		SDL_Color c;
		c.r = c.g = c.b = i;
		c.a = 255;
		Platform_SetLogicalPalette(screen, &c, i, 1);
		Platform_SetPhysicalPalette(&c, i, 1);
	}

	SDL_StopTextInput();
	return screen;
}

void Platform_Shutdown(void)
{
	Input_Shutdown();
	if (texture) SDL_DestroyTexture(texture);
	if (renderer) SDL_DestroyRenderer(renderer);
	if (window) SDL_DestroyWindow(window);
	free(frame_argb);
	texture = NULL; renderer = NULL; window = NULL; frame_argb = NULL;
}

void Platform_Present(SDL_Surface *screen)
{
	int x, y;
	const Uint8 *src;
	Uint32 *dst = frame_argb;

	if (!renderer) return;

	if (SDL_MUSTLOCK(screen)) SDL_LockSurface(screen);
	for (y = 0; y < frame_h; y++) {
		src = (const Uint8 *)screen->pixels + y * screen->pitch;
		for (x = 0; x < frame_w; x++) {
			*dst++ = phys_lut[src[x]];
		}
	}
	if (SDL_MUSTLOCK(screen)) SDL_UnlockSurface(screen);

	SDL_UpdateTexture(texture, NULL, frame_argb, frame_w * sizeof(Uint32));
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	SDL_RenderClear(renderer);

	// Letterbox by hand rather than with SDL_RenderSetLogicalSize: with a
	// logical size set, SDL rewrites touch coordinates relative to the
	// picture and clamps touches in the side bars, where the controls are.
	// On-screen controls are then drawn in real output pixels.
	{
		int ow, oh;
		float scale;
		SDL_Rect game;
		SDL_GetRendererOutputSize(renderer, &ow, &oh);
		scale = SDL_min((float)ow / frame_w, (float)oh / frame_h);
		game.w = (int)(frame_w * scale);
		game.h = (int)(frame_h * scale);
		game.x = (ow - game.w) / 2;
		game.y = (oh - game.h) / 2;
		SDL_RenderCopy(renderer, texture, NULL, &game);
		Input_Draw(renderer, ow, oh, &game);
	}

#ifndef __ANDROID__
	{
		// Before presenting, so "shot=" can read back this frame.
		static int frame = 0;
		AutotestFrame(++frame);
	}
#endif
	SDL_RenderPresent(renderer);
}

void Platform_SetLogicalPalette(SDL_Surface *s, const SDL_Color *colors, int first, int n)
{
	SDL_Color tmp[256];
	int i;
	if (!s || !s->format->palette) return;
	if (n > 256) n = 256;
	for (i = 0; i < n; i++) {
		tmp[i] = colors[i];
		tmp[i].a = 255;  // SDL 1.2 palettes had no alpha
	}
	SDL_SetPaletteColors(s->format->palette, tmp, first, n);
}

void Platform_SetPhysicalPalette(const SDL_Color *colors, int first, int n)
{
	int i;
	for (i = 0; i < n && first + i < 256; i++) {
		phys_lut[first + i] = 0xFF000000u | ((Uint32)colors[i].r << 16)
		                      | ((Uint32)colors[i].g << 8) | (Uint32)colors[i].b;
	}
}

SDL_RWops *Platform_OpenData(const char *path)
{
	SDL_RWops *rw = SDL_RWFromFile(path, "rb");
	if (!rw) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot open %s: %s", path, SDL_GetError());
	}
	return rw;
}

int Platform_DataExists(const char *path)
{
	SDL_RWops *rw = SDL_RWFromFile(path, "rb");
	if (rw) {
		SDL_RWclose(rw);
		return 1;
	}
	return 0;
}

int RW_getc(SDL_RWops *rw)
{
	Uint8 c;
	if (!rw || SDL_RWread(rw, &c, 1, 1) != 1) return -1;
	return c;
}

char *RW_gets(char *buf, int size, SDL_RWops *rw)
{
	int n = 0, c;
	if (size <= 0) return NULL;
	while (n < size - 1) {
		c = RW_getc(rw);
		if (c < 0) break;
		buf[n++] = (char)c;
		if (c == '\n') break;
	}
	if (n == 0) return NULL;
	buf[n] = 0;
	return buf;
}

void Platform_SavePath(char *out, size_t outsize, const char *filename)
{
	char *pref = SDL_GetPrefPath("asceai", "meritous");
	if (pref) {
		SDL_snprintf(out, outsize, "%s%s", pref, filename);
		SDL_free(pref);
	} else {
		SDL_snprintf(out, outsize, "%s", filename);
	}
}

int Platform_PollEvent(SDL_Event *ev)
{
	while (SDL_PollEvent(ev)) {
		// Touch, gamepad and lifecycle events become key events here.
		if (Input_HandleEvent(ev)) continue;
		switch (ev->type) {
		case SDL_QUIT:
			return 1;
		case SDL_KEYDOWN:
			// SDL 1.2 had key repeat off unless enabled; the game expects
			// one KEYDOWN per physical press.
			if (ev->key.repeat) break;
			// fall through
		case SDL_KEYUP:
			// Android Back button behaves like Escape (map / quit prompt).
			if (ev->key.keysym.sym == SDLK_AC_BACK) {
				ev->key.keysym.sym = SDLK_ESCAPE;
				ev->key.keysym.scancode = SDL_SCANCODE_ESCAPE;
			}
			return 1;
		default:
			break;
		}
	}
	return 0;
}

// Called by main() before anything else.
void Platform_Init(void)
{
	ChangeToBaseDir();
#ifndef __ANDROID__
	if (getenv("MERITOUS_AUTOTEST")) {
		autotest = SDL_strdup(getenv("MERITOUS_AUTOTEST"));
		// Silent: no sound out of the speakers during automated runs.
		SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
		autotest_log = fopen("autotest.log", "w");
	}
#endif
#ifdef __ANDROID__
	// Deliver Back as a key (SDLK_AC_BACK) instead of closing the activity,
	// and allow both landscape orientations.
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init: %s", SDL_GetError());
		exit(1);
	}
}
