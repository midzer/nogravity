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
#ifdef __EMSCRIPTEN__

#include <stdio.h>
#include <string.h>
#include <emscripten.h>

#include "_rlx32.h"
#include "_rlx.h"
#include "sysctrl.h"
#include "systools.h"
#include "gx_init.h"
#include "gx_rgb.h"
#include "sysresmx.h"
#include "gx_struc.h"
#include "gx_csp.h"
#include "gx_flc.h"
#include "v3xdefs.h"
#include "v3x_2.h"
#include "v3xcoll.h"
#include "v3xrend.h"
#include "v3xmaps.h"
#include "v3xscene.h"

#include "gui_os.h"
#include "iss_defs.h"
#include "iss_fx.h"
//
#include "lt_struc.h"
#include "lt_data.h"
#include "lt_web.h"

extern "C" void KEY_SetKey(int key, char character, int down); // syskeyb.c

// Bits of the touch buttons, keep in sync with web/touch.js
enum
{
	TOUCH_UP,
	TOUCH_DOWN,
	TOUCH_LEFT,
	TOUCH_RIGHT,
	TOUCH_FIRE, // OK in menus
	TOUCH_WEAPON, // Back in menus
	TOUCH_THRUST,
	TOUCH_TURBO,
	TOUCH_LOCK,
	TOUCH_NAV,
	TOUCH_PAUSE,
	TOUCH_MAX
};

static int g_nLayout = -1;
static int g_bTouch;
static unsigned g_nButtons;
static int g_nPressedKey[TOUCH_MAX]; // The layout can change while a button is held
static float g_fDragX, g_fDragY;
static char g_szText[64];
static int g_bText;

static int KeyForButton(int button, char *character)
{
	*character = 0;
	if (g_nLayout == WEB_MISSION)
	{
		switch(button)
		{
			// The arrows steer, see WebReadSteering()
			case TOUCH_FIRE:   return LK_FIRE;
			case TOUCH_WEAPON: return LK_NEXTWEAPON;
			case TOUCH_THRUST: return LK_THROTTLE;
			case TOUCH_TURBO:  return LK_THRUST;
			case TOUCH_LOCK:   return LK_LOCK;
			case TOUCH_NAV:    return LK_NEXTNAV;
			case TOUCH_PAUSE:  return s_esc;
		}
		return 0;
	}

	switch(button)
	{
		case TOUCH_UP:    return s_up;
		case TOUCH_DOWN:  return s_down;
		case TOUCH_LEFT:  return s_left;
		case TOUCH_RIGHT: return s_right;
		case TOUCH_FIRE:
		if (g_nLayout == WEB_QUESTION)
		{
			*character = 'y';
			return s_y;
		}
		*character = 13;
		return s_return;
		case TOUCH_WEAPON:
		case TOUCH_PAUSE:
		return s_esc;
	}
	return 0;
}

extern "C"
{

void WebSetLayout(int layout)
{
	if (g_nLayout == layout)
		return;
	g_nLayout = layout;
	g_fDragX = g_fDragY = 0.f;
	EM_ASM({ Module["page"]["setLayout"]($0); }, layout);
}

int WebIsTouch(void)
{
	return g_bTouch;
}

void WebReadSteering(int *x, int *y, float *dragX, float *dragY)
{
	*x = (int)((g_nButtons>>TOUCH_RIGHT)&1) - (int)((g_nButtons>>TOUCH_LEFT)&1);
	*y = (int)((g_nButtons>>TOUCH_DOWN)&1) - (int)((g_nButtons>>TOUCH_UP)&1);
	*dragX = g_fDragX * 640.f;
	*dragY = g_fDragY * 480.f;
	g_fDragX = g_fDragY = 0.f;
}

void WebAskText(const char *text, int maxLength)
{
	g_bText = 0;
	EM_ASM({ Module["page"]["askText"](UTF8ToString($0), $1); }, text, maxLength);
}

int WebGetText(char *text, int size)
{
	if (!g_bText)
		return 0;
	g_bText = 0;
	snprintf(text, size, "%s", g_szText);
	return 1;
}

void WebLoadFiles(void)
{
	EM_ASM({
		const path = UTF8ToString($0);
		for (const extension of ["ini", "pts", "hsc"]) {
			const text = Module["page"]["readStorage"](extension);
			if (text === null)
				continue;
			try {
				FS.writeFile(`${path}/nogravity.${extension}`, Uint8Array.from(atob(text), (c) => c.charCodeAt(0)));
			} catch (error) {
				console.warn(`Can not read the saved ${extension}:`, error);
			}
		}
	}, RLX.IniPath);
}

void WebSaveFile(const char *extension)
{
	EM_ASM({
		const extension = UTF8ToString($1);
		const data = FS.readFile(`${UTF8ToString($0)}/nogravity.${extension}`);
		Module["page"]["writeStorage"](extension, btoa(String.fromCharCode(...data)));
	}, RLX.IniPath, extension);
}

// ---------------------------------------------------------------- Called by the page

EMSCRIPTEN_KEEPALIVE void Web_Touch(unsigned buttons)
{
	int i;
	for (i=0;i<TOUCH_MAX;i++)
	{
		unsigned bit = 1u<<i;
		if ((buttons & bit) == (g_nButtons & bit))
			continue;
		if (buttons & bit)
		{
			char character;
			g_nPressedKey[i] = KeyForButton(i, &character);
			if (g_nPressedKey[i])
				KEY_SetKey(g_nPressedKey[i], character, 1);
		}
		else
		if (g_nPressedKey[i])
			KEY_SetKey(g_nPressedKey[i], 0, 0);
	}
	g_nButtons = buttons;
}

// In parts of the picture's size
EMSCRIPTEN_KEEPALIVE void Web_Drag(float x, float y)
{
	g_fDragX += x;
	g_fDragY += y;
}

EMSCRIPTEN_KEEPALIVE void Web_SetTouch(int touch)
{
	g_bTouch = touch;
}

EMSCRIPTEN_KEEPALIVE void Web_SetText(const char *text)
{
	int i, n = 0;
	// The game's fonts have nothing else
	for (i=0;text[i] && n < (int)sizeof(g_szText)-1;i++)
		if (text[i]>=32 && text[i]<127)
			g_szText[n++] = text[i];
	g_szText[n] = 0;
	g_bText = 1;
}

// For web/test.mjs: 0 if no menu is open, else 100 * menus opened so far + entries
EMSCRIPTEN_KEEPALIVE int Web_Menu(void)
{
	return RW.pOpen ? RW.numOpened * 100 + RW.pOpen->numItem : 0;
}

EMSCRIPTEN_KEEPALIVE void Web_PageHidden(void)
{
	if (g_nLayout == WEB_MISSION)
	{
		KEY_SetKey(s_esc, 0, 1);
		KEY_SetKey(s_esc, 0, 0);
	}
}

}

#endif // __EMSCRIPTEN__
