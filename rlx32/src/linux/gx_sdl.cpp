//-------------------------------------------------------------------------
/*
Copyright (C) 1996, 2005 - realtech VR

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
#include <stdio.h>
#include <string.h>
#include "_rlx32.h"
#include "_rlx.h"

#include "systools.h"
#include "sysctrl.h"
#include "sysresmx.h"
#include "gx_struc.h"
#include "gx_init.h"
#include "gx_tools.h"
#include "gx_rgb.h"
#include "gx_csp.h"
#include "gx_init.h"
#include "sdl_video.h"

#define GET_GX() g_pRLX->pGX

__extern_c

void V3XRef_HardwareRegister(int bpp);
extern struct RLXSYSTEM *	g_pRLX;

static SDL_Surface *g_pSurface = NULL;

__end_extern_c

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void CALLING_C Flip(void)
*
* DESCRIPTION :
*
*/
static void CALLING_C Flip(void)
{
  // The desktop has its own size and pixel format.
  SDL_Surface *pWindow = SDL_GetWindowSurface(g_pWindow);
  if (pWindow != NULL)
  {
    SDL_BlitScaled(g_pSurface, NULL, pWindow, NULL);
    SDL_UpdateWindowSurface(g_pWindow);
  }
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  void GX_SetPrimitive(void)
*
* DESCRIPTION :
*
*/
static void SetPrimitive(void)
{
    GX_GetGraphicInterface(GET_GX());
    g_pRLX->pGX->View.Flip = Flip;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static uint8_t *Lock(void)
*
* DESCRIPTION :  Lock framebuffer. Returns a pointer to the framebuffer + fills information (pitch = bytes / row)
*
*/
static uint8_t *Lock(void)
{
  SDL_LockSurface(g_pSurface);
  GET_GX()->View.lPitch = g_pSurface->pitch;;
  GET_GX()->View.lpBackBuffer = (uint8_t *)g_pSurface->pixels;
  return GET_GX()->View.lpBackBuffer;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void Unlock(void)
*
* DESCRIPTION : Unlock frame buffer
*
*/
static void Unlock(void)
{
  SDL_UnlockSurface(g_pSurface);
}

static void RLXAPI GetDisplayInfo(GXDISPLAYMODEHANDLE mode)
{
  SDLVideo_SetupView(mode);
#ifdef __BIG_ENDIAN__
  int a = g_pRLX->pGX->View.ColorMask.BlueFieldPosition;
  g_pRLX->pGX->View.ColorMask.BlueFieldPosition =  g_pRLX->pGX->View.ColorMask.RedFieldPosition;
  g_pRLX->pGX->View.ColorMask.RedFieldPosition = a;
#endif

  SetPrimitive();
}

static void RLXAPI ReleaseSurfaces(void)
{
  SDL_FreeSurface(g_pSurface);
  g_pSurface = NULL;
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
  V3XRef_HardwareRegister(GET_GX()->View.BytePerPixel);
  return g_pRLX->pGX->Client->SetDisplayMode(mode);
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void CreateSurface(int npages)
*
* DESCRIPTION :
*
*/
static int CreateSurface(int BackBufferCount)
{
  SYS_ASSERT(g_pSurface == NULL);
  int w, h;
  if (SDLVideo_SetWindow(0) != 0)
  {
    SYS_Error("Can't create a window: %s", SDL_GetError());
  }
  SDLVideo_GetModeSize(&w, &h);
  g_pSurface = SDL_CreateRGBSurface(0, w, h, 32, 0xff, 0xff00, 0xff0000, 0);
  g_pRLX->pGX->Surfaces.maxSurface = BackBufferCount;
  return 0;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void UploadSprite(GXSPRITE *sp)
*
* DESCRIPTION :
*
*/
static void UploadSprite(GXSPRITE *sp, rgb24_t *colorTable, int bpp)
{
	GXSPRITESW *p = (GXSPRITESW*) g_pRLX->mm_heap->malloc(sizeof(GXSPRITESW));
	int i;
	if (bpp == 3)
	{
	  int BytePerPixel = GET_GX()->View.BytePerPixel;
	  uint8_t * src_buf = (uint8_t*)g_pRLX->mm_std->malloc(sp->LX * sp->LY * BytePerPixel);
	  g_pRLX->pfSmartConverter(src_buf, NULL, BytePerPixel,
				   sp->data, colorTable, bpp, sp->LX*sp->LY);
	  g_pRLX->mm_heap->free(sp->data);
	  sp->data = src_buf;
	  bpp = BytePerPixel;
	}
	else
	if (bpp == 1)
	{
		for (i=0;i<256;i++)
			p->palette[i] = g_pRLX->pfSetPixelFormat(colorTable[i].r, colorTable[i].g, colorTable[i].b); // rgb ?
	}
	else
	{
		SYS_ASSERT(bpp);
	}
	sp->handle = p;
	p->bpp = bpp;
    UNUSED(sp);
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void ReleaseSprite(GXSPRITE *sp)
*
* DESCRIPTION :
*
*/
static void ReleaseSprite(GXSPRITE *sp)
{
	GXSPRITESW *p = (GXSPRITESW*) sp->handle;
	g_pRLX->mm_heap->free(p);
	sp->data = NULL;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  unsigned UpdateSprite(GXSPRITE *sp, const uint8_t *bitmap, const rgb24_t *colorTable)
*
* DESCRIPTION :
*
*/
static unsigned UpdateSprite(GXSPRITE *sp, const uint8_t *bitmap, const rgb24_t *colorTable)
{
	GXSPRITESW *p = (GXSPRITESW*) sp->handle;
	int i;
	for (i=0;i<256;i++)
		p->palette[i] = g_pRLX->pfSetPixelFormat(colorTable[i].r, colorTable[i].g, colorTable[i].b);
	sysMemCpy(sp->data, bitmap, sp->LX * sp->LY);
    return 0;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  void GET_GX()->ClientEntryPoint(void)
*
* DESCRIPTION :
*
*/
void GX_EntryPoint(struct RLXSYSTEM *p)
{
    static GXCLIENTDRIVER driver = {
        Lock,
        Unlock,
        SDLVideo_EnumDisplayList,
        GetDisplayInfo,
        SDLVideo_SetDisplayMode,
        SDLVideo_SearchDisplayMode,
        CreateSurface,
        ReleaseSurfaces,
        UploadSprite,
        ReleaseSprite,
        UpdateSprite,
        RegisterMode,
        SDLVideo_Shutdown,
        SDLVideo_Open,
        SDLVideo_NotifyEvent,
		"SDL Software Renderer"
    };
	g_pRLX = p;
	GET_GX()->Client = &driver;
}

