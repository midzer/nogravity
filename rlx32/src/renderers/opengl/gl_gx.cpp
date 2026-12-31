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
*/
//-------------------------------------------------------------------------

#include "gl_batch.h"
#include "_rlx.h"
#include "v3xdefs.h"
#include "v3xrend.h"
#include "fixops.h"

static const uint8_t *GetColor(uint32_t colour, int alpha)
{
    static rgb32_t cl;
    g_pRLX->pfGetPixelFormat((rgb24_t*)&cl, colour);
    cl.a = (uint8_t)alpha;
    return (const uint8_t *)&cl;
}

static void  CALLING_C drawAnyLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t colour)
{
    Batch_SetState(0, BATCH_OPAQUE, BATCH_DEPTH_OFF);
    Batch_Line(x1, y1, x2, y2, GetColor(colour, 255));
}

static void  CALLING_C drawHorizontalLine(int32_t x1, int32_t y1, int32_t lx, uint32_t colour)
{
    drawAnyLine(x1, y1, x1 + lx, y1, colour);
}

static void  CALLING_C drawVerticalLine(int32_t x1, int32_t y1, int32_t lx, uint32_t colour)
{
    drawAnyLine(x1, y1, x1, y1 + lx, colour);
}

static void  CALLING_C drawWiredRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t colour)
{
    drawAnyLine(x1, y2, x2, y2, colour);
    drawAnyLine(x2, y2, x2, y1, colour);
    drawAnyLine(x2, y1, x1, y1, colour);
    drawAnyLine(x1, y1, x1, y2, colour);
}

static void  CALLING_C drawShadedRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2, void *palette)
{
    UNUSED(palette);
    Batch_SetState(0, BATCH_ALPHA, BATCH_DEPTH_OFF);
    Batch_Rect(x1, y1, x2 + 1, y2, 0.f, 0.f, GetColor(g_pRLX->pGX->csp_cfg.color, g_pRLX->pGX->csp_cfg.alpha));
}

static void  CALLING_C drawMeshedRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t colour)
{
    Batch_SetState(0, BATCH_ALPHA, BATCH_DEPTH_OFF);
    Batch_Rect(x1, y1, x2 + 1, y2, 0.f, 0.f, GetColor(colour, g_pRLX->pGX->csp_cfg.alpha));
}

static void  CALLING_C drawFilledRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t colour)
{
    Batch_SetState(0, BATCH_OPAQUE, BATCH_DEPTH_OFF);
    Batch_Rect(x1, y1, x2 + 1, y2, 0.f, 0.f, GetColor(colour, 255));
}

static void  CALLING_C drawPixel(int32_t x, int32_t y, uint32_t colour)
{
    drawFilledRect(x, y, x, y + 1, colour);
}

static void CALLING_C clearBackBuffer(void)
{
    Batch_Clear(GL_COLOR_BUFFER_BIT);
}

static void CALLING_C clearVideo(void)
{
    Batch_Clear(GL_COLOR_BUFFER_BIT);
}

static void CALLING_C waitDrawing(void)
{
    Batch_Flush();
}

static void CALLING_C setPalette(uint32_t a, uint32_t b, void * pal)
{
}

// The game never reads from the screen.
static uint32_t CALLING_C getPixel(int32_t x, int32_t y)
{
    return 0;
}

static void CALLING_C blit(uint32_t dest, uint32_t src)
{
}

static void CALLING_C setCursor(int32_t x, int32_t y){}
static void CALLING_C copyCursor(uint8_t *map){}

enum SpriteMode
{
    SPRITE_KEYED, // with transparent pixels
    SPRITE_OPAQUE,
    SPRITE_ADD,
    SPRITE_ALPHA
};

static void DrawSprite(GXSPRITE *sp, int32_t x, int32_t y, int32_t lx, int32_t ly, SpriteMode mode)
{
    static const BatchBlend blend[] = { BATCH_ALPHA, BATCH_OPAQUE, BATCH_ADD, BATCH_ALPHA };
    GXSPRITEGL *pSprite = (GXSPRITEGL *)sp->handle;
    SYS_ASSERT(pSprite);
    Batch_SetState(pSprite->handle, blend[mode], BATCH_DEPTH_OFF);
    Batch_Rect(x, y, x + lx, y + ly, 1.f, 1.f,
        GetColor(g_pRLX->pGX->csp_cfg.color, mode == SPRITE_ALPHA ? g_pRLX->pGX->csp_cfg.alpha : 255));
}

template<SpriteMode mode> static void CALLING_C gl_csp(int32_t x, int32_t y, GXSPRITE *sp)
{
    DrawSprite(sp, x, y, sp->LX, sp->LY, mode);
}

template<SpriteMode mode> static void CALLING_C gl_csp_zoom(GXSPRITE *sp, int32_t x, int32_t y, int32_t lx, int32_t ly)
{
    DrawSprite(sp, x, y, lx, ly, mode);
}

// Images come with a palette, or with red, green and blue bytes.
static void RLXAPI GL_DownloadSprite(GXSPRITE *sp, rgb24_t *colorTable, int bpp)
{
    GXSPRITEGL *pSprite = (GXSPRITEGL*) g_pRLX->mm_std->malloc(sizeof(GXSPRITEGL));
    GLenum format = bpp == 3 ? GL_RGB : GL_RGBA;

    glGenTextures(1, &pSprite->handle);
    Batch_BindTexture(pSprite->handle);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // Without this WebGL 1 would only accept powers of two.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (sp->data)
    {
        uint8_t *pixels = sp->data;
        if (bpp == 1)
        {
            pixels = (uint8_t*)g_pRLX->mm_std->malloc(sp->LX * sp->LY * 4);
            g_pRLX->pfSmartConverter(pixels, NULL, 4, sp->data, colorTable, 1, sp->LX*sp->LY);
        }
        glTexImage2D(GL_TEXTURE_2D, 0, format, sp->LX, sp->LY, 0, format, GL_UNSIGNED_BYTE, pixels);
        if (pixels != sp->data)
            g_pRLX->mm_std->free(pixels);
    }

    sp->handle = pSprite;
}

static void RLXAPI GL_ReleaseSprite(GXSPRITE *sp)
{
    GXSPRITEGL *pSprite = (GXSPRITEGL *)sp->handle;
    if (sp->data)
    {
        g_pRLX->mm_heap->free(sp->data);
        sp->data = NULL;
    }

    if (pSprite)
    {
        Batch_DeleteTexture(pSprite->handle);
        g_pRLX->mm_std->free(sp->handle);
        sp->handle = NULL;
    }
}

static unsigned RLXAPI GL_UpdateSprite(GXSPRITE *sp, const uint8_t *bitmap, const rgb24_t *colorTable)
{
    GXSPRITEGL *pSprite = (GXSPRITEGL *)sp->handle;
    if (pSprite)
    {
        uint8_t *pixels = (uint8_t*)g_pRLX->mm_std->malloc(sp->LX*sp->LY*4);
        g_pRLX->pfSmartConverter(pixels, NULL, 4, (void*)bitmap, (rgb24_t*)colorTable, 1, sp->LX*sp->LY);
        Batch_Flush();
        Batch_BindTexture(pSprite->handle);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sp->LX, sp->LY, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        g_pRLX->mm_std->free(pixels);
    }

    return 0;
}

GXGRAPHICINTERFACE GI_OpenGL =
{
    drawAnyLine,
	drawAnyLine,
    drawHorizontalLine,
    drawVerticalLine,
    drawWiredRect,
    drawShadedRect,
    drawMeshedRect,
    drawFilledRect,
    drawPixel,
	drawPixel,
    getPixel,
    clearBackBuffer,
    clearVideo,
    blit,
    waitDrawing,
    setPalette,
    setCursor,
    copyCursor
};

GXSPRITEINTERFACE CSP_OpenGL = {
    0,
    gl_csp<SPRITE_KEYED>,
    gl_csp<SPRITE_OPAQUE>,
    gl_csp<SPRITE_OPAQUE>,
    //
    gl_csp<SPRITE_ALPHA>,
    gl_csp<SPRITE_ADD>,
    gl_csp<SPRITE_ADD>,
    gl_csp<SPRITE_ALPHA>,
    //
    gl_csp_zoom<SPRITE_OPAQUE>,
    gl_csp_zoom<SPRITE_KEYED>,
    gl_csp_zoom<SPRITE_ALPHA>,
    gl_csp_zoom<SPRITE_ADD>,
    gl_csp_zoom<SPRITE_ADD>,
    gl_csp_zoom<SPRITE_ALPHA>
};

extern GXCLIENTDRIVER GX_OpenGL ;

void SetPrimitiveSprites()
{
	GX_OpenGL.UploadSprite = GL_DownloadSprite;
	GX_OpenGL.UpdateSprite = GL_UpdateSprite;
	GX_OpenGL.ReleaseSprite = GL_ReleaseSprite;
}

