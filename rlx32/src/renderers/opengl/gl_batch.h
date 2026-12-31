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
// Collects everything that is drawn and sends it to the graphics card at once.
//
// Works with OpenGL 2.1, OpenGL ES 2.0 and WebGL 1: a single shader, 16 bit
// indices, and only triangles. Coordinates are those of the 640x480 picture.
#ifndef __GL_BATCH_H
#define __GL_BATCH_H

#include "gl_v3x.h"

enum BatchBlend
{
	BATCH_OPAQUE,
	BATCH_ALPHA,
	BATCH_ADD,
	BATCH_SUB
};

enum BatchDepth
{
	BATCH_DEPTH_OFF,
	BATCH_DEPTH_TEST,
	BATCH_DEPTH_WRITE // and test
};

struct BatchVertex
{
	float x, y, z;
	float u, v, q; // The texture is read at u/q, v/q
	uint8_t color[4];
};

void Batch_Create(void);

// How to draw what follows. Texture 0 is plain white.
void Batch_SetState(GLuint texture, BatchBlend blend, BatchDepth depth);

// Returns the vertices to fill in, of a convex polygon.
BatchVertex *Batch_Polygon(int numVertices);

void Batch_Rect(float x1, float y1, float x2, float y2, float u, float v, const uint8_t *color);
void Batch_Line(float x1, float y1, float x2, float y2, const uint8_t *color);
void Batch_Clear(GLbitfield mask);

// Before changing or deleting a texture that is in use, and at the end of the frame.
void Batch_Flush(void);

// Textures must be bound with this one, because the last one is remembered.
void Batch_BindTexture(GLuint texture);
void Batch_DeleteTexture(GLuint texture);

#endif
