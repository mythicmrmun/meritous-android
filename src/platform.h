//
//   platform.h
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
//   SDL2 platform layer: replaces SDL 1.2's SDL_SetVideoMode screen with a
//   window + renderer + streaming texture, emulates SDL 1.2's separate
//   logical/physical palettes, and provides SDL_RWops-based data file access
//   so game data can live in Android APK assets.

#ifndef PLATFORM_H
#define PLATFORM_H

#include <SDL.h>

// SDL_Init + working directory setup. Call first thing in main().
void Platform_Init(void);

// Creates the window/renderer and returns the 8-bit 640x480 game surface.
SDL_Surface *Platform_InitVideo(int w, int h, int fullscreen, const char *title, SDL_Surface *icon);
void Platform_Shutdown(void);

// Present the 8-bit game surface through the physical palette.
void Platform_Present(SDL_Surface *screen);

// SDL 1.2 SDL_SetPalette(..., SDL_LOGPAL, ...): the palette used for blits
// into the surface (sets the surface's own palette).
void Platform_SetLogicalPalette(SDL_Surface *s, const SDL_Color *colors, int first, int n);
// SDL 1.2 SDL_SetPalette(screen, SDL_PHYSPAL, ...): the palette used only for
// display; does not affect blits.
void Platform_SetPhysicalPalette(const SDL_Color *colors, int first, int n);

// Data files: relative to the data directory (APK assets on Android).
SDL_RWops *Platform_OpenData(const char *path);
int Platform_DataExists(const char *path);
// fgetc / fgets equivalents for SDL_RWops (return -1 / NULL at EOF).
int RW_getc(SDL_RWops *rw);
char *RW_gets(char *buf, int size, SDL_RWops *rw);

// Desktop autotest only: append a line to autotest.log (no-op otherwise).
#ifndef __ANDROID__
void Platform_DebugLog(const char *fmt, ...);
#else
#define Platform_DebugLog(...) ((void)0)
#endif

// Full path of a writable file in the per-user save directory.
void Platform_SavePath(char *out, size_t outsize, const char *filename);

// Replacement for SDL_PollEvent in the game's event loops. Swallows events
// SDL 1.2 code does not expect (key auto-repeat, window events, ...) so the
// game only sees SDL_KEYDOWN / SDL_KEYUP / SDL_QUIT as before.
int Platform_PollEvent(SDL_Event *ev);

#endif
