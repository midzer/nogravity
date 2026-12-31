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
#include <stdlib.h>
#include <string.h>

#include "sdl_video.h"
#include "systools.h"

SDL_Window *g_pWindow = NULL;

static GXDISPLAYMODEINFO *g_pDisplays = NULL;
static int g_Mode = 0;

static void AddMode(int *count, int w, int h)
{
  int i;
  for (i = 0; i < *count; i ++)
  {
    if ((g_pDisplays[i].lWidth == w) && (g_pDisplays[i].lHeight == h))
    {
      return;
    }
  }
  // The pixel format of the desktop is not our business anymore. Colors are always calculated with 32 bits.
  g_pDisplays[i].mode = (short)i;
  g_pDisplays[i].lWidth = (uint16_t)w;
  g_pDisplays[i].lHeight = (uint16_t)h;
  g_pDisplays[i].BitsPerPixel = 32;
  (*count) ++;
}

GXDISPLAYMODEINFO *RLXAPI SDLVideo_EnumDisplayList(int bpp)
{
  GXDISPLAYMODEINFO *displays;
  int count = 0;
  UNUSED(bpp);

  if (g_pDisplays == NULL)
  {
    int idx;
    int num_modes = SDL_GetNumDisplayModes(0);
    if (num_modes < 0)
    {
      num_modes = 0;
    }
    // Two modes that are always there, and the end mark.
    g_pDisplays = (GXDISPLAYMODEINFO *)calloc(num_modes + 3, sizeof(GXDISPLAYMODEINFO));
    AddMode(&count, 640, 480);
    AddMode(&count, 800, 600);
    // SDL has the largest ones first.
    for (idx = num_modes - 1; idx >= 0; idx --)
    {
      SDL_DisplayMode mode;
      if (SDL_GetDisplayMode(0, idx, &mode) == 0)
      {
        AddMode(&count, mode.w, mode.h);
      }
    }
  }

  for (count = 0; g_pDisplays[count].BitsPerPixel != 0; count ++)
  {
    // Do nothing.
  }

  // The caller frees this one.
  displays = (GXDISPLAYMODEINFO *)MM_heap.malloc((count + 1) * sizeof(GXDISPLAYMODEINFO));
  memcpy(displays, g_pDisplays, (count + 1) * sizeof(GXDISPLAYMODEINFO));
  return displays;
}

GXDISPLAYMODEHANDLE RLXAPI SDLVideo_SearchDisplayMode(int lx, int ly, int bpp)
{
  GXDISPLAYMODEHANDLE mode;
  UNUSED(bpp);
  SYS_ASSERT(g_pDisplays != NULL);

  for (mode = 0; g_pDisplays[mode].BitsPerPixel != 0; mode ++)
  {
    if ((g_pDisplays[mode].lWidth == lx) && (g_pDisplays[mode].lHeight == ly))
    {
      return mode;
    }
  }
  return 0;
}

int RLXAPI SDLVideo_SetDisplayMode(GXDISPLAYMODEHANDLE mode)
{
  g_Mode = (mode < 0) ? 0 : mode;
  return 0;
}

void SDLVideo_SetupView(GXDISPLAYMODEHANDLE mode)
{
  GXRGBCOMPONENT *mask = &GX.View.ColorMask;
  SYS_ASSERT(g_pDisplays != NULL);
  if (mode < 0)
  {
    mode = 0;
  }
  RLX.pfSetViewPort(&GX.View, g_pDisplays[mode].lWidth, g_pDisplays[mode].lHeight, g_pDisplays[mode].BitsPerPixel);
  mask->RedMaskSize = mask->GreenMaskSize = mask->BlueMaskSize = mask->RsvdMaskSize = 8;
  mask->RedFieldPosition = 0;
  mask->GreenFieldPosition = 8;
  mask->BlueFieldPosition = 16;
  mask->RsvdFieldPosition = 24;
}

void SDLVideo_GetModeSize(int *w, int *h)
{
  *w = g_pDisplays[g_Mode].lWidth;
  *h = g_pDisplays[g_Mode].lHeight;
}

int SDLVideo_SetWindow(Uint32 flags)
{
  int w, h;
  SDLVideo_GetModeSize(&w, &h);

  if (g_pWindow != NULL)
  {
#ifndef __EMSCRIPTEN__
    int windowed = RLX.Video.Config & RLXVIDEO_Windowed;
    SDL_SetWindowFullscreen(g_pWindow, windowed ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (windowed)
    {
      SDL_SetWindowSize(g_pWindow, w, h);
      SDL_SetWindowPosition(g_pWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
#endif
    return 0;
  }

#ifdef __EMSCRIPTEN__
  // See CheckWindowSize() in sdl_gl.cpp
  w = 640;
  h = 480;
#else
  flags |= SDL_WINDOW_RESIZABLE;
  // The desktop's resolution is never changed. That's what today's screens and window managers like best.
  if ((RLX.Video.Config & RLXVIDEO_Windowed) == 0)
  {
    flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
  }
#endif
  g_pWindow = SDL_CreateWindow("No Gravity", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
  return (g_pWindow != NULL) ? 0 : -1;
}

int SDLVideo_Open(void *hnd)
{
  UNUSED(hnd);
  if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
  {
    SYS_Error("Can't initialize video: %s", SDL_GetError());
  }
  return 0;
}

void RLXAPI SDLVideo_Shutdown(void)
{
  free(g_pDisplays);
  g_pDisplays = NULL;
  if (g_pWindow != NULL)
  {
    SDL_DestroyWindow(g_pWindow);
    g_pWindow = NULL;
  }
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

unsigned RLXAPI SDLVideo_NotifyEvent(enum GX_EVENT_MODE mode, int x, int y)
{
  UNUSED(x);
  UNUSED(y);
  return mode;
}
