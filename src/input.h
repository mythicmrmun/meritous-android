//
//   input.h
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
//   Touch controls and gamepad support. Both are translated into the
//   keyboard events the original game already understands (arrows, Space,
//   Enter, Tab, H, P, Escape), so the game logic is unchanged.

#ifndef INPUT_H
#define INPUT_H

#include <SDL.h>

void Input_Init(SDL_Renderer *renderer);
void Input_Shutdown(void);

// Offered every event by Platform_PollEvent. Returns 1 if the event was
// consumed (touch, gamepad, app lifecycle); the resulting key events are
// pushed onto the SDL queue.
int Input_HandleEvent(SDL_Event *ev);

// Draws the on-screen controls (window pixel coordinates). game is where the
// 640x480 picture sits inside the output.
void Input_Draw(SDL_Renderer *renderer, int out_w, int out_h, const SDL_Rect *game);

// A tap inside the game picture also sends Enter. Input_ConsumeTap returns 1
// (and the tap position in 640x480 game coordinates) if there has been a tap
// since the last call or Input_ClearTap. The tap and its Enter are produced
// in the same event-polling pass, so calling this right after the game
// handles its events pairs them up.
void Input_ClearTap(void);
int Input_ConsumeTap(int *gx, int *gy);

#endif
