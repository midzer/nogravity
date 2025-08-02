//-------------------------------------------------------------------------
/*
Copyright (C) 1996, 2004 - realtech VR

This file is part of Space Girl 1.9

Space Girl is free software; you can redistribute it and/or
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
#include <stdio.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
#include <GL/gl.h>

#include "_rlx32.h"
#include "_rlx.h"
#include "_nginfo.h"

#include "systools.h"
#include "gx_struc.h"
#include "gx_init.h"
#include "gx_csp.h"
#include "gx_rgb.h"
#include "v3xdefs.h"
#include "v3x_2.h"
#include "v3xrend.h"
#include "../gl_v3x.h"

struct RLXSYSTEM *g_pRLX;

#define ISFULLSCREEN() (!(g_pRLX->Video.Config&RLXVIDEO_Windowed))
int GL_IsSupported(const char *extension);

// GL Driver Specific
static SDL_Window *g_pWindow = NULL;
static SDL_Surface *g_pSurface = NULL;
static GXDISPLAYMODEINFO *g_pDisplays = NULL;
static int g_Mode = -1;

static void RLXAPI Flip(void)
{
    glFinish();
    SDL_GL_SwapWindow(g_pWindow);
}

static uint8_t RLXAPI *Lock(void)
{
    return NULL;
}

static void RLXAPI Unlock(void)
{
}

static GXDISPLAYMODEINFO RLXAPI *EnumDisplayList(int bpp)
{
  // Hardcoded fallback modes to keep
  static const struct { int w, h; } fallback_modes[] = {
    {640, 480},
    {800, 600}
  };
  const int num_fallback_modes = sizeof(fallback_modes) / sizeof(fallback_modes[0]);

  if (g_pDisplays != NULL)
  {
    // Already enumerated before — just return a copy
    int count = 0;
    while (g_pDisplays[count].BitsPerPixel != 0)
      count++;

    GXDISPLAYMODEINFO *displays_copy = (GXDISPLAYMODEINFO *)g_pRLX->mm_heap->malloc((count + 1) * sizeof(GXDISPLAYMODEINFO));
    if (!displays_copy)
      return NULL;
    memcpy(displays_copy, g_pDisplays, (count + 1) * sizeof(GXDISPLAYMODEINFO));
    return displays_copy;
  }

  const int display_index = 0;
  int num_modes = SDL_GetNumDisplayModes(display_index);
  if (num_modes < 0)
  {
    SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO,
                "SDL_GetNumDisplayModes failed: %s\n", SDL_GetError());
    num_modes = 0;
  }

  // Allocate enough space for SDL modes + fallback + sentinel
  int max_modes = num_modes + num_fallback_modes;
  GXDISPLAYMODEINFO *displays = (GXDISPLAYMODEINFO *)g_pRLX->mm_heap->malloc((max_modes + 1) * sizeof(GXDISPLAYMODEINFO));
  if (!displays)
    return NULL;

  int display_count = 0;

  // Enumerate SDL display modes
  for (int i = 0; i < num_modes; i++)
  {
    SDL_DisplayMode mode;
    if (SDL_GetDisplayMode(display_index, i, &mode) != 0)
    {
      continue;
    }

    int mode_bpp = SDL_BITSPERPIXEL(mode.format);

    if ((bpp != 0) && (mode_bpp != bpp))
      continue;

    displays[display_count].lWidth = mode.w;
    displays[display_count].lHeight = mode.h;
    displays[display_count].BitsPerPixel = mode_bpp;
    displays[display_count].mode = display_count;
    display_count++;
  }

  // Add fallback modes if not already present
  for (int i = 0; i < num_fallback_modes; i++)
  {
    int w = fallback_modes[i].w;
    int h = fallback_modes[i].h;

    // Check duplicates
    int exists = 0;
    for (int j = 0; j < display_count; j++)
    {
      if (displays[j].lWidth == w && displays[j].lHeight == h)
      {
        exists = 1;
        break;
      }
    }
    if (!exists)
    {
      displays[display_count].lWidth = w;
      displays[display_count].lHeight = h;
      displays[display_count].BitsPerPixel = (bpp != 0) ? bpp : 24;
      displays[display_count].mode = display_count;
      display_count++;
    }
  }

  // Sentinel entry
  displays[display_count].lWidth = 0;
  displays[display_count].lHeight = 0;
  displays[display_count].BitsPerPixel = 0;
  displays[display_count].mode = 0;

  // Cache for future calls
  g_pDisplays = (GXDISPLAYMODEINFO *)g_pRLX->mm_heap->malloc((display_count + 1) * sizeof(GXDISPLAYMODEINFO));
  if (g_pDisplays)
  {
    memcpy(g_pDisplays, displays, (display_count + 1) * sizeof(GXDISPLAYMODEINFO));
  }
  else
  {
    g_pRLX->mm_heap->free(displays);
    return NULL;
  }

  return displays;
}

extern GXGRAPHICINTERFACE GI_OpenGL;
extern GXSPRITEINTERFACE CSP_OpenGL;
static void RLXAPI SetPrimitive()
{
  g_pRLX->pGX->View.Flip = Flip;
  g_pRLX->pGX->gi = GI_OpenGL;
  g_pRLX->pGX->csp = CSP_OpenGL;

  g_pRLX->pGX->csp_cfg.put.fonct = g_pRLX->pGX->csp.put;
  g_pRLX->pGX->csp_cfg.pset.fonct = g_pRLX->pGX->csp.pset;
  g_pRLX->pGX->csp_cfg.transp.fonct = g_pRLX->pGX->csp.Trsp50;
  g_pRLX->pGX->csp_cfg.op = g_pRLX->pGX->csp.put;
}

static void RLXAPI GetDisplayInfo(GXDISPLAYMODEHANDLE mode)
{
  SYS_ASSERT(g_pDisplays != NULL);

  // If we've been given a negative (invalid) mode and we have a valid mode...
  if ((mode < 0) &&
      (g_pDisplays[0].BitsPerPixel != 0))
  {
    // Use it.
    mode = 0;
  }

  g_pRLX->pfSetViewPort(&g_pRLX->pGX->View, g_pDisplays[mode].lWidth, g_pDisplays[mode].lHeight, g_pDisplays[mode].BitsPerPixel);
  if (g_pDisplays[mode].BitsPerPixel == 16)
  {
    g_pRLX->pGX->View.ColorMask.RedMaskSize = 5;
    g_pRLX->pGX->View.ColorMask.GreenMaskSize = 6;
    g_pRLX->pGX->View.ColorMask.BlueMaskSize = 5;
    g_pRLX->pGX->View.ColorMask.RsvdMaskSize = 0;
    g_pRLX->pGX->View.ColorMask.RedFieldPosition = 0;
    g_pRLX->pGX->View.ColorMask.GreenFieldPosition = 5;
    g_pRLX->pGX->View.ColorMask.BlueFieldPosition = 11;
    g_pRLX->pGX->View.ColorMask.RsvdFieldPosition = 16;
  }
  else if (g_pDisplays[mode].BitsPerPixel == 24)
  {
    g_pRLX->pGX->View.ColorMask.RedMaskSize = 8;
    g_pRLX->pGX->View.ColorMask.GreenMaskSize = 8;
    g_pRLX->pGX->View.ColorMask.BlueMaskSize = 8;
    g_pRLX->pGX->View.ColorMask.RsvdMaskSize = 0;
    g_pRLX->pGX->View.ColorMask.RedFieldPosition = 0;
    g_pRLX->pGX->View.ColorMask.GreenFieldPosition = 8;
    g_pRLX->pGX->View.ColorMask.BlueFieldPosition = 16;
    g_pRLX->pGX->View.ColorMask.RsvdFieldPosition = 24;
  }
  else if (g_pDisplays[mode].BitsPerPixel == 32)
  {
    g_pRLX->pGX->View.ColorMask.RedMaskSize = 8;
    g_pRLX->pGX->View.ColorMask.GreenMaskSize = 8;
    g_pRLX->pGX->View.ColorMask.BlueMaskSize = 8;
    g_pRLX->pGX->View.ColorMask.RsvdMaskSize = 8;
    g_pRLX->pGX->View.ColorMask.RedFieldPosition = 0;
    g_pRLX->pGX->View.ColorMask.GreenFieldPosition = 8;
    g_pRLX->pGX->View.ColorMask.BlueFieldPosition = 16;
    g_pRLX->pGX->View.ColorMask.RsvdFieldPosition = 24;
  }
  SetPrimitive();
  GL_FakeViewPort();
}

static int RLXAPI SetDisplayMode(GXDISPLAYMODEHANDLE mode)
{
  // If we've been given a negative (invalid) mode and we have a valid mode...
  if ((mode < 0) &&
      (g_pDisplays[0].BitsPerPixel != 0))
  {
    // Use it.
    mode = 0;
  }

  g_Mode = mode;
  return 0;
}

static GXDISPLAYMODEHANDLE RLXAPI SearchDisplayMode(int lx, int ly, int bpp)
{
  GXDISPLAYMODEHANDLE mode;
  SYS_ASSERT(g_pDisplays != NULL);

  // Search through the displays, looking for one that matches the criteria.
  for (mode = 0; g_pDisplays[mode].BitsPerPixel != 0; mode ++)
  {
    if ((g_pDisplays[mode].lWidth == lx) &&
        (g_pDisplays[mode].lHeight == ly) &&
	(g_pDisplays[mode].BitsPerPixel == bpp))
    {
      break;
    }
  }

  // If the mode is out of range, i.e. we did not find the requested mode...
  if (g_pDisplays[mode].BitsPerPixel == 0)
  {
    // If we have at least one valid mode....
    if (g_pDisplays[0].BitsPerPixel != 0)
    {
      // Use it.
      mode = 0;
    }
    else
    {
      // Return -1.  This may cause the program to crash.
      mode = - 1;
    }
  }

  return mode;
}

static int RLXAPI CreateSurface(int BackBufferCount)
{
  int multisampling = FALSE;
  SYS_ASSERT(g_pWindow == NULL);
  SYS_ASSERT(g_pSurface == NULL);
  SYS_ASSERT(g_pDisplays != NULL);
  SYS_ASSERT(g_Mode != -1);

  int width = g_pDisplays[g_Mode].lWidth;
  int height = g_pDisplays[g_Mode].lHeight;
  int bpp = g_pDisplays[g_Mode].BitsPerPixel;

  Uint32 sdl_flags = SDL_WINDOW_OPENGL;
  if (!g_SGSettings.Windowed) {
    sdl_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    width = 0;
    height = 0;
  }

  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

  if ((g_pRLX->pGX->View.Flags & GX_CAPS_MULTISAMPLING) &&
    (g_pRLX->pGX->View.Multisampling != 0))
  {
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, g_pRLX->pGX->View.Multisampling);
    g_pWindow = SDL_CreateWindow(
      "No Gravity", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
      width, height, sdl_flags
    );
    multisampling = TRUE;
  }

    // If we haven't tried (or tried and failed), create a surface without multisampling.
  if (g_pWindow == NULL)
  {
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
    g_pWindow = SDL_CreateWindow(
      "No Gravity", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
      width, height, sdl_flags
    );
  }

  if (g_pWindow == NULL)
  {
    SYS_Debug("Unable to create SDL window: %s\n", SDL_GetError());
    return -1;
  }

  SDL_GLContext gl_context = SDL_GL_CreateContext(g_pWindow);
  if (!gl_context) {
    SYS_Debug("Unable to create OpenGL context: %s\n", SDL_GetError());
    SDL_DestroyWindow((SDL_Window*)g_pSurface);
    g_pSurface = NULL;
    return -1;
  }

  int winw, winh;
  SDL_GetWindowSize(g_pWindow, &winw, &winh);
  glViewport(0, 0, winw, winh);

  // Reset engine
  GL_InstallExtensions();
  GL_ResetViewport();

#ifdef _DEBUG
  SYS_Debug("...%s\n", glGetString(GL_VENDOR));
  SYS_Debug("...%s\n", glGetString(GL_VERSION));
  SYS_Debug("...%s\n", glGetString(GL_RENDERER));
#endif

  if (multisampling)
  {
    glEnable(GL_MULTISAMPLE_ARB);
  }

  g_pRLX->pGX->Surfaces.maxSurface = BackBufferCount;

  return 0;
}

static void RLXAPI ReleaseSurfaces(void)
{
  SDL_FreeSurface(g_pSurface);
  g_pRLX->pGX->Surfaces.maxSurface = 0;
  g_pSurface = NULL;
}

static int RLXAPI RegisterMode(GXDISPLAYMODEHANDLE mode)
{
  // If we've been given a negative (invalid) mode and we have a valid mode...
  if ((mode < 0) &&
      (g_pDisplays[0].BitsPerPixel != 0))
  {
    // Use it.
    mode = 0;
  }
  g_pRLX->pGX->View.DisplayMode = (uint16_t)mode;
  g_pRLX->pGX->Client->GetDisplayInfo(mode);
  return g_pRLX->pGX->Client->SetDisplayMode(mode);
}

static void RLXAPI Shutdown(void)
{
	if (g_pDisplays != NULL)
	{
		g_pRLX->mm_heap->free(g_pDisplays);
	}

	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

static int Open(void *hnd)
{
	SDL_InitSubSystem(SDL_INIT_VIDEO);
	return 0;
}

static unsigned NotifyEvent(enum GX_EVENT_MODE mode, int x, int y)
{
    UNUSED(mode);
    UNUSED(x);
    UNUSED(y);
    return mode;
}

GXCLIENTDRIVER GX_OpenGL = {
    Lock,
    Unlock,
    EnumDisplayList,
    GetDisplayInfo,
    SetDisplayMode,
    SearchDisplayMode,
    CreateSurface,
    ReleaseSurfaces,
    NULL,
    NULL,
    NULL,
    RegisterMode,
    Shutdown,
    Open,
    NotifyEvent,
    "OpenGL"
};

extern void SetPrimitiveSprites();

_RLXEXPORTFUNC void RLXAPI GX_EntryPoint(struct RLXSYSTEM *p)
{
    g_pRLX = p;
	SetPrimitiveSprites();
	g_pRLX->pGX->Client = &GX_OpenGL;
}

extern V3X_GXSystem V3X_OpenGL;

// _V3XEXPORTUNC
void RLXAPI V3X_EntryPoint(struct RLXSYSTEM *p)
{
	GX_EntryPoint(p);
    g_pRLX->pV3X->Client = &V3X_OpenGL;
}

