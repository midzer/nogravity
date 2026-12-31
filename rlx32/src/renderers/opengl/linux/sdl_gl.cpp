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
#include <stdio.h>
#include <stdlib.h>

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
#include "sdl_video.h"
#include "../gl_batch.h"
#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

struct RLXSYSTEM *g_pRLX;

static SDL_GLContext g_pContext = NULL;

// The window can change its size at any time.
static void CheckWindowSize(void)
{
  static int old[4];
  int now[4];
#ifdef __EMSCRIPTEN__
  // The page decides how large the canvas is. SDL counts the mouse's position in 640x480.
  double width, height, scale = min(emscripten_get_device_pixel_ratio(), 2.0);
  int canvasWidth, canvasHeight;
  now[0] = 640;
  now[1] = 480;
  emscripten_get_element_css_size("#canvas", &width, &height);
  now[2] = max((int)(width * scale + 0.5), 1);
  now[3] = max((int)(height * scale + 0.5), 1);
  emscripten_get_canvas_element_size("#canvas", &canvasWidth, &canvasHeight);
  if ((canvasWidth != now[2]) || (canvasHeight != now[3]))
  {
    emscripten_set_canvas_element_size("#canvas", now[2], now[3]);
  }
#else
  SDL_GetWindowSize(g_pWindow, &now[0], &now[1]);
  SDL_GL_GetDrawableSize(g_pWindow, &now[2], &now[3]);
#endif
  if (memcmp(old, now, sizeof(now)) != 0)
  {
    memcpy(old, now, sizeof(now));
    GL_SetWindowSize(now[0], now[1], now[2], now[3]);
    GL_ResetViewport();
  }
}

static void CheckVerticalSync(void)
{
#ifndef __EMSCRIPTEN__
  static int current = -1;
  if (current != g_SGSettings.VerticalSync)
  {
    current = g_SGSettings.VerticalSync;
    SDL_GL_SetSwapInterval(current ? 1 : 0);
  }
#endif
}

static void RLXAPI Flip(void)
{
  Batch_Flush();
  glFinish();
  SDL_GL_SwapWindow(g_pWindow);
  Batch_Clear(GL_COLOR_BUFFER_BIT); // for the borders
  CheckVerticalSync();
  CheckWindowSize();
}

static uint8_t RLXAPI *Lock(void)
{
  return NULL;
}

static void RLXAPI Unlock(void)
{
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
  SDLVideo_SetupView(mode);
  SetPrimitive();
  GL_FakeViewPort();
}

static int CreateContext(void)
{
#ifdef __EMSCRIPTEN__
  Uint32 flags = SDL_WINDOW_OPENGL;
#else
  Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI;
#endif
  if (SDLVideo_SetWindow(flags) != 0)
  {
    return -1;
  }
  g_pContext = SDL_GL_CreateContext(g_pWindow);
  if (g_pContext == NULL)
  {
    SDL_DestroyWindow(g_pWindow);
    g_pWindow = NULL;
    return -1;
  }
  return 0;
}

static int RLXAPI CreateSurface(int BackBufferCount)
{
  if (g_pContext != NULL)
  {
    // Only the size changes: a new context would lose all textures.
    // That's why another multisampling mode needs a restart.
    SDLVideo_SetWindow(0);
  }
  else
  {
    int samples = (g_pRLX->pGX->View.Flags & GX_CAPS_MULTISAMPLING) ? g_pRLX->pGX->View.Multisampling : 0;
#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples ? 1 : 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);

    // If multisampling isn't possible, go without.
    if ((CreateContext() != 0) && (samples != 0))
    {
      SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
      SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
      CreateContext();
    }
    if (g_pContext == NULL)
    {
      SYS_Error("Can't create an OpenGL window: %s", SDL_GetError());
    }
#ifdef _DEBUG
    SYS_Debug("...%s\n", glGetString(GL_VENDOR));
    SYS_Debug("...%s\n", glGetString(GL_VERSION));
    SYS_Debug("...%s\n", glGetString(GL_RENDERER));
#endif
    GL_InstallExtensions();
  }

  CheckWindowSize();
  GL_ResetViewport();
  g_pRLX->pGX->Surfaces.maxSurface = BackBufferCount;
  return 0;
}

static void RLXAPI ReleaseSurfaces(void)
{
  g_pRLX->pGX->Surfaces.maxSurface = 0;
}

static int RLXAPI RegisterMode(GXDISPLAYMODEHANDLE mode)
{
  if (mode < 0)
  {
    mode = 0;
  }
  g_pRLX->pGX->View.DisplayMode = (uint16_t)mode;
  g_pRLX->pGX->Client->GetDisplayInfo(mode);
  return g_pRLX->pGX->Client->SetDisplayMode(mode);
}

static void RLXAPI Shutdown(void)
{
  if (g_pContext != NULL)
  {
    SDL_GL_DeleteContext(g_pContext);
    g_pContext = NULL;
  }
  SDLVideo_Shutdown();
}

GXCLIENTDRIVER GX_OpenGL = {
    Lock,
    Unlock,
    SDLVideo_EnumDisplayList,
    GetDisplayInfo,
    SDLVideo_SetDisplayMode,
    SDLVideo_SearchDisplayMode,
    CreateSurface,
    ReleaseSurfaces,
    NULL,
    NULL,
    NULL,
    RegisterMode,
    Shutdown,
    SDLVideo_Open,
    SDLVideo_NotifyEvent,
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
