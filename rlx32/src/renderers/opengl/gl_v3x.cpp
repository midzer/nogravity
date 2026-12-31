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
#include "sysctrl.h"

static float g_fInvZFar;
static GLint gl_lx, gl_ly;
static bool g_bDepth;

void GL_InstallExtensions()
{
    GLint n = 0;
    GLint g_nTextureMaxSize = 0;

    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &n);
    while (n!=0)  {g_nTextureMaxSize++;n>>=1;}
	g_pRLX->pV3X->Client->texMaxSize = g_nTextureMaxSize;

	Batch_Create();
}

// The game's picture is always 640x480, or 4:3. The rest of the window stays black.
static int gl_x, gl_y;
static float gl_mouseScale = 1.f, gl_mouseX, gl_mouseY;

typedef unsigned long (*PFMOUSECALLBACK)(void *);
typedef void (*PFMOUSESETPOSITION)(uint32_t x, uint32_t y);
static PFMOUSECALLBACK pMouseCallback;
static PFMOUSESETPOSITION pMouseSetPosition;

static int Clamp(float value, int limit)
{
	return value < 0.f ? 0 : (value > (float)limit ? limit : (int)value);
}

static unsigned long Update(void *device)
{
	MSE_ClientDriver *m = g_pRLX->Control.mouse;
	unsigned long ret;
	ret = pMouseCallback(device);
	m->x = Clamp((m->x - gl_mouseX) * gl_mouseScale, g_pRLX->pGX->View.lWidth - 1);
	m->y = Clamp((m->y - gl_mouseY) * gl_mouseScale, g_pRLX->pGX->View.lHeight - 1);
	return ret;
}

static void SetPosition(uint32_t x, uint32_t y)
{
	pMouseSetPosition((uint32_t)(x / gl_mouseScale + gl_mouseX), (uint32_t)(y / gl_mouseScale + gl_mouseY));
}

// Size of the window as the mouse sees it, and in pixels
void GL_SetWindowSize(int width, int height, int drawWidth, int drawHeight)
{
	if (width < 1 || height < 1 || drawWidth < 1 || drawHeight < 1)
		return;
	gl_lx = drawWidth;
	gl_ly = drawHeight;
	if (gl_lx * 3 > gl_ly * 4)
		gl_lx = gl_ly * 4 / 3;
	else
		gl_ly = gl_lx * 3 / 4;
	gl_x = (drawWidth - gl_lx) / 2;
	gl_y = (drawHeight - gl_ly) / 2;

	gl_mouseScale = 640.f * drawWidth / ((float)width * gl_lx);
	gl_mouseX = (float)gl_x * width / drawWidth;
	gl_mouseY = (float)gl_y * height / drawHeight;
}

void GL_FakeViewPort()
{
	MSE_ClientDriver *m = g_pRLX->Control.mouse;

	g_pRLX->pGX->View.lWidth = 640;
	g_pRLX->pGX->View.lHeight = 480;
	g_pRLX->pGX->View.xmax = g_pRLX->pGX->View.lWidth-1;
	g_pRLX->pGX->View.ymax = g_pRLX->pGX->View.lHeight-1;

	if (m->Update!=Update)
	{
		pMouseCallback= m->Update;
		m->Update = Update;
		pMouseSetPosition = m->SetPosition;
		m->SetPosition = SetPosition;
	}
}


static int V3XAPI HardwareSetup(void)
{
    return 0;
}

static void V3XAPI HardwareShutdown(void)
{
}

static unsigned V3XAPI ZbufferClear(rgb24_t *color, V3XSCALAR z, void *bitmap)
{
    UNUSED(color);
    UNUSED(z);
    UNUSED(bitmap);
    return 0; // See StartList()
}

static unsigned V3XAPI SetState(unsigned command, uintptr_t value)
{
    switch(command) {
        case V3XCMD_SETBACKGROUNDCOLOR:
        {
            rgb24_t *cl = (rgb24_t*) value;
            g_pRLX->pV3X->ViewPort.backgroundColor = RGB_Make32bit(cl->r, cl->g, cl->b, 255);
        }
        return 1;
        case V3XCMD_SETZBUFFERSTATE:
        {
            if (value) g_pRLX->pV3X->Client->Capabilities|=GXSPEC_ENABLEZBUFFER;
            else g_pRLX->pV3X->Client->Capabilities&=~GXSPEC_ENABLEZBUFFER;
        }
        return 1;
        case V3XCMD_SETZBUFFERCOMP:
        {
        }
        return 1;
    }
    return 0;
}

static bool IsPowerOfTwo(int n)
{
	return (n & (n - 1)) == 0;
}

static void ConvertPalette(uint8_t *target, int bytes, uint8_t *source, const rgb24_t *colorTable, int count, int opaque)
{
	int i;
	g_pRLX->pfSmartConverter(target, NULL, bytes, source, (rgb24_t*)colorTable, 1, count);
	if (bytes == 4 && opaque)
		for (i=0;i<count;i++)
			target[i*4+3] = 255;
}

static int V3XAPI TextureModify(GXSPRITE *sp, uint8_t *bitmap, const rgb24_t *colorTable)
{
	GL_TexHandle *hnd = (GL_TexHandle *)sp->handle;
	uint8_t *pixels = (uint8_t *)hnd->tmpbuf;
	if (!pixels)
		return -1;

	ConvertPalette(pixels, 4, bitmap, colorTable, sp->LX*sp->LY, hnd->opaque);
	Batch_Flush();
	Batch_BindTexture(hnd->handle);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sp->LX, sp->LY, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	if (hnd->mipmaps)
		glGenerateMipmap(GL_TEXTURE_2D);
	return 1;
}

static void V3XAPI FreeTexture(void *sp)
{
	GL_TexHandle *hnd = (GL_TexHandle *)sp;
	Batch_DeleteTexture(hnd->handle);
	if (hnd->tmpbuf)
		g_pRLX->mm_std->free(hnd->tmpbuf);
	g_pRLX->mm_std->free(hnd);
}

static void V3XAPI *UploadTexture(const GXSPRITE *sp, const rgb24_t *colorTable, int bpp, unsigned options)
{
	GL_TexHandle *hnd = (GL_TexHandle *)g_pRLX->mm_std->malloc(sizeof(GL_TexHandle));
	bool powerOfTwo = IsPowerOfTwo(sp->LX) && IsPowerOfTwo(sp->LY);
	uint8_t *pixels = sp->data;
	int bytes = (bpp+7)>>3;
	GLenum format, internalFormat;
	SYS_ASSERT(pixels);

	hnd->opaque = !(options & V3XTEXDWNOPTION_COLORKEY);
	if (bpp<=8)
	{
		// TextureModify() always writes 4 bytes
		int target = options & (V3XTEXDWNOPTION_COLORKEY | V3XTEXDWNOPTION_DYNAMIC) ? 4 : 3;
		pixels = (uint8_t*)g_pRLX->mm_std->malloc(sp->LX*sp->LY*target);
		ConvertPalette(pixels, target, sp->data, colorTable, sp->LX*sp->LY, hnd->opaque);
		bytes = target;
	}
	internalFormat = format = bytes == 4 ? GL_RGBA : GL_RGB;
#ifndef __EMSCRIPTEN__
	if ((g_pRLX->pV3X->Client->Capabilities & GXSPEC_ENABLECOMPRESSION) && !(options & V3XTEXDWNOPTION_DYNAMIC))
		internalFormat = bytes == 4 ? GL_COMPRESSED_RGBA_S3TC_DXT5_EXT : GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
#endif

	hnd->tmpbuf = (options & V3XTEXDWNOPTION_DYNAMIC) ? g_pRLX->mm_std->malloc(sp->LX*sp->LY*4) : NULL;
	// WebGL 1 can do mipmaps and repeating only with powers of two.
	hnd->mipmaps = powerOfTwo && (g_pRLX->pV3X->Client->Capabilities & GXSPEC_ENABLEFILTERING);

	glGenTextures(1, &hnd->handle);
	Batch_BindTexture(hnd->handle);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, hnd->mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, powerOfTwo ? GL_REPEAT : GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, powerOfTwo ? GL_REPEAT : GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, sp->LX, sp->LY, 0, format, GL_UNSIGNED_BYTE, pixels);
	if (hnd->mipmaps)
		glGenerateMipmap(GL_TEXTURE_2D);

	if (pixels != sp->data)
		g_pRLX->mm_std->free(pixels);

	return (void*)hnd;
}

#define xMUL8(a,b) (((unsigned)(a)*(unsigned)(b))>>8)

static inline uint8_t Light(unsigned ambient, unsigned light, unsigned diffuse)
{
	return (uint8_t)min(255u, (ambient>>2) + xMUL8(light, diffuse));
}

static inline void SetLight(uint8_t *color, const V3XPOLY *fce, const V3XMATERIAL *pMat, int i)
{
	color[0] = Light(pMat->ambient.r, fce->rgb[i].r, pMat->diffuse.r);
	color[1] = Light(pMat->ambient.g, fce->rgb[i].g, pMat->diffuse.g);
	color[2] = Light(pMat->ambient.b, fce->rgb[i].b, pMat->diffuse.b);
	color[3] = fce->rgb[i].a;
}

static inline float GetDepth(float z)
{
	return 1.f - z * g_fInvZFar;
}

static void SetMaterial(const V3XMATERIAL *pMat)
{
	GLuint texture = 0;
	BatchBlend blend;

	if (pMat->info.Texturized)
	{
		const GL_TexHandle *hnd = (const GL_TexHandle*)pMat->texture[0].handle;
		if (hnd)
			texture = hnd->handle;
	}

	switch(pMat->info.Transparency)
	{
		case V3XBLENDMODE_SUB:   blend = BATCH_SUB; break;
		case V3XBLENDMODE_ADD:   blend = BATCH_ADD; break;
		case V3XBLENDMODE_ALPHA: blend = BATCH_ALPHA; break;
		default:                 blend = BATCH_OPAQUE; break;
	}

	Batch_SetState(texture, blend,
		!g_bDepth ? BATCH_DEPTH_OFF : (pMat->info.Transparency ? BATCH_DEPTH_TEST : BATCH_DEPTH_WRITE));
}

static void DrawPoly(const V3XPOLY *fce, const V3XMATERIAL *pMat)
{
	int i, count = fce->numEdges;
	uint8_t color[4];
	BatchVertex *p;

	switch(pMat->info.Shade)
	{
		case 0:
			color[0] = pMat->diffuse.r;
			color[1] = pMat->diffuse.g;
			color[2] = pMat->diffuse.b;
			color[3] = pMat->alpha;
		break;
		case 1:
			SetLight(color, fce, pMat, 0);
		break;
	}

	if (pMat->Render == V3XRCLASS_wired)
	{
		if (pMat->info.Shade > 1)
			SetLight(color, fce, pMat, 0);
		for (i=0;i<count;i++)
		{
			const V3XPTS *a = fce->dispTab + i, *b = fce->dispTab + (i+1 < count ? i+1 : 0);
			Batch_Line(a->x, a->y, b->x, b->y, color);
		}
		return;
	}

	p = Batch_Polygon(count);
	for (i=0;i<count;i++, p++)
	{
		p->x = fce->dispTab[i].x;
		p->y = fce->dispTab[i].y;
		p->z = GetDepth(fce->dispTab[i].z);
		if (!pMat->info.Texturized)
		{
			p->u = p->v = 0.f;
			p->q = 1.f;
		}
		else
		if (pMat->info.Perspective)
		{
			p->u = fce->ZTab[i].uow;
			p->v = fce->ZTab[i].vow;
			p->q = fce->ZTab[i].oow;
		}
		else
		{
			p->u = fce->uvTab[0][i].u;
			p->v = fce->uvTab[0][i].v;
			p->q = 1.f;
		}
		if (pMat->info.Shade > 1)
			SetLight(p->color, fce, pMat, i);
		else
			memcpy(p->color, color, 4);
	}
}

static void V3XAPI RenderPoly(V3XPOLY **fe, int count)
{
	const V3XMATERIAL *pLast = NULL;

    for (;count!=0;fe++, count--)
    {
        V3XPOLY *fce = *fe;
        const V3XMATERIAL *pMat = (const V3XMATERIAL*)fce->Mat;
        if (pMat->Render==255)
        {
			SYS_ASSERT(pMat->render_clip);
            pMat->render_clip(fce);
			pLast = NULL;
        }
        else
		if ((pMat->RenderID != V3XRCLASS_shadow) && (fce->numEdges > 2))
        {
			if (pLast != pMat)
			{
				pLast = pMat;
				SetMaterial(pMat);
			}
			DrawPoly(fce, pMat);
        }
    }
	g_bDepth = false;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void V3XAPI StartList(void)
*
* DESCRIPTION :
*
*/
static void V3XAPI StartList(void)
{
    g_fInvZFar = 1.f / g_pRLX->pV3X->Clip.Far;
	g_bDepth = (g_pRLX->pV3X->Client->Capabilities&GXSPEC_ENABLEZBUFFER) != 0;
	if (g_bDepth)
		Batch_Clear(GL_DEPTH_BUFFER_BIT);

	g_pRLX->pGX->View.State|=GX_STATE_SCENEBEGUN;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void V3XAPI EndList(void)
*
* DESCRIPTION :
*
*/
static void V3XAPI EndList(void)
{
    g_pRLX->pGX->View.State&=~GX_STATE_SCENEBEGUN;
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void V3XAPI RenderDisplay(void)
*
* DESCRIPTION :
*
*/
static void V3XAPI RenderDisplay(void)
{
    int n = g_pRLX->pV3X->Buffer.MaxFaces;
    V3XPOLY **f = g_pRLX->pV3X->Buffer.RenderedFaces;
    if (!n)
		return;
    RenderPoly(f, n);
}

/*------------------------------------------------------------------------
*
* PROTOTYPE  :  static void V3XAPI DrawPrimitives(V3XVECTOR *vertexes, uint16_t *indexTab, unsigned NumIndexes, unsigned NumVertexes, int option, rgb32_t *color)
*
* DESCRIPTION :
*
*/
static void V3XAPI DrawPrimitives(V3XVECTOR *vertexes, uint16_t *indexTab, unsigned NumIndexes, unsigned NumVertexes, int option, rgb32_t *color)
{
	// Star trails and the like. Disabled for years, they don't look right.
}

V3X_GXSystem V3X_OpenGL=
{
    NULL,
    RenderDisplay,
    UploadTexture,
    FreeTexture,
    TextureModify,
    HardwareSetup,
    HardwareShutdown,
    SetState,
    ZbufferClear,
    RenderPoly,
    StartList,
    EndList,
    DrawPrimitives,
    "OpenGL",
    256+10,
    GXSPEC_ZBUFFER|
    GXSPEC_OPACITYTRANSPARENT|
    GXSPEC_SPRITEAREPOLY|
    GXSPEC_UVNORMALIZED|
	GXSPEC_FULLHWSPRITE|
    GXSPEC_RESIZABLEMAP|
    GXSPEC_ALPHABLENDING_ADD|
    GXSPEC_HARDWAREBLENDING|
    GXSPEC_ANTIALIASEDLINE|
    GXSPEC_ENABLEFILTERING|
    GXSPEC_HARDWARE|
    GXSPEC_ENABLEPERSPECTIVE|
    0,
    0x000000,
    1 // Texture en (256>>1)=128x128 par defaut
};

void GL_ResetViewport(void)
{
	Batch_Flush();
	glViewport(gl_x, gl_y, gl_lx, gl_ly);
}
