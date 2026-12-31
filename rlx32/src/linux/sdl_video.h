//-------------------------------------------------------------------------
/*
Copyright (C) 1996, 2004 - realtech VR

This file is part of No Gravity 1.9

No Gravity is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

Original Source: 1996 - Stephane Denis
Prepared for public release: 02/24/2004 - Stephane Denis, realtech VR
Linux/SDL Port: 2005 - Matt Williams
*/
//-------------------------------------------------------------------------
#ifndef __SDL_VIDEO_H
#define __SDL_VIDEO_H

// Window and display mode handling, shared by the OpenGL and the software renderer.

#include <SDL2/SDL.h>

#include "_rlx32.h"
#include "_rlx.h"
#include "gx_struc.h"

__extern_c

extern SDL_Window *g_pWindow;

GXDISPLAYMODEINFO *RLXAPI SDLVideo_EnumDisplayList(int bpp);
GXDISPLAYMODEHANDLE RLXAPI SDLVideo_SearchDisplayMode(int lx, int ly, int bpp);
int RLXAPI SDLVideo_SetDisplayMode(GXDISPLAYMODEHANDLE mode);
int SDLVideo_Open(void *hnd);
void RLXAPI SDLVideo_Shutdown(void);
unsigned RLXAPI SDLVideo_NotifyEvent(enum GX_EVENT_MODE mode, int x, int y);

// Set size and pixel format of the view.
void SDLVideo_SetupView(GXDISPLAYMODEHANDLE mode);

// Create the window, or change the size of the present one. Returns 0 if this worked.
int SDLVideo_SetWindow(Uint32 flags);

// The size of the current mode
void SDLVideo_GetModeSize(int *w, int *h);

__end_extern_c

#endif
