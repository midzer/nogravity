//-------------------------------------------------------------------------
/*
Copyright (C) 2026 - No Gravity contributors

This file is part of No Gravity

No Gravity is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.
*/
//-------------------------------------------------------------------------
// The web version's connection to its page, see web/page.js and web/touch.js.
#ifndef __LT_WEB_H
#define __LT_WEB_H

#include <stdint.h>

// What the page shows its touch controls for
enum WebLayout
{
	WEB_MENU,
	WEB_MISSION,
	WEB_QUESTION // yes or no
};

#ifdef __EMSCRIPTEN__

#ifdef __cplusplus
extern "C" {
#endif

void WebSetLayout(int layout);

// Is the player using a touch screen now?
int WebIsTouch(void);

// How to steer: -1, 0, 1 for the arrows, and how far a finger was dragged since
// the last call, in pixels of the 640x480 picture.
void WebReadSteering(int *x, int *y, float *dragX, float *dragY);

// Ask for a text with the phone's keyboard. WebGetText() returns 1 when it's there.
void WebAskText(const char *text, int maxLength);
int WebGetText(char *text, int size);

// Copy the game's small files (settings, pilots, high scores) from and to localStorage
void WebLoadFiles(void);
void WebSaveFile(const char *extension);

#ifdef __cplusplus
}
#endif

#else

static inline void WebSetLayout(int layout) { (void)layout; }
static inline int WebIsTouch(void) { return 0; }
static inline void WebSaveFile(const char *extension) { (void)extension; }

#endif
#endif
