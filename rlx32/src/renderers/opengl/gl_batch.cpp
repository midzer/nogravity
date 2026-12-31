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
#include <math.h>
#include <stddef.h>
#include "gl_batch.h"
#include "_rlx.h"

#define MAX_VERTICES 16384
#define MAX_INDICES  (MAX_VERTICES * 3)
#define MAX_COMMANDS 2048

struct Command
{
	GLuint texture;
	uint8_t blend, depth;
	GLbitfield clear; // Not a drawing but a glClear()
	int firstIndex, numIndices;
};

static BatchVertex vertices[MAX_VERTICES];
static uint16_t indices[MAX_INDICES];
static Command commands[MAX_COMMANDS];
static int numVertices, numIndices, numCommands;

// What the following drawings want
static Command wanted;

// What OpenGL is set to
static GLuint boundTexture;
static int currentBlend, currentDepth;

static GLuint whiteTexture, buffers[2];

enum { ATTRIB_POSITION, ATTRIB_TEXTURE, ATTRIB_COLOR };

static const char vertexShader[] =
	"attribute vec3 position;\n"
	"attribute vec3 texturePosition;\n"
	"attribute vec4 color;\n"
	"varying vec4 vColor;\n"
	"varying vec3 vTexture;\n"
	"void main()\n"
	"{\n"
	"	vColor = color;\n"
	"	vTexture = texturePosition;\n"
	"	gl_Position = vec4(position.x / 320.0 - 1.0, 1.0 - position.y / 240.0, -position.z, 1.0);\n"
	"}\n";

static const char fragmentShader[] =
	"#ifdef GL_ES\n"
	"#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
	"precision highp float;\n"
	"#else\n"
	"precision mediump float;\n"
	"#endif\n"
	"#endif\n"
	"uniform sampler2D image;\n"
	"varying vec4 vColor;\n"
	"varying vec3 vTexture;\n"
	"void main()\n"
	"{\n"
	"	gl_FragColor = vColor * texture2DProj(image, vTexture);\n"
	"}\n";

static GLuint CompileShader(GLenum type, const char *source)
{
	GLint ok = 0;
	GLuint shader = glCreateShader(type);
	glShaderSource(shader, 1, &source, NULL);
	glCompileShader(shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		static char log[1024];
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		SYS_Error("Can't compile a shader: %s", log);
	}
	return shader;
}

void Batch_Create(void)
{
	static const uint8_t white[4] = { 255, 255, 255, 255 };
	GLint ok = 0;
	GLuint program = glCreateProgram();
	glAttachShader(program, CompileShader(GL_VERTEX_SHADER, vertexShader));
	glAttachShader(program, CompileShader(GL_FRAGMENT_SHADER, fragmentShader));
	glBindAttribLocation(program, ATTRIB_POSITION, "position");
	glBindAttribLocation(program, ATTRIB_TEXTURE, "texturePosition");
	glBindAttribLocation(program, ATTRIB_COLOR, "color");
	glLinkProgram(program);
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	if (!ok)
	{
		SYS_Error("Can't link the shaders.");
	}
	glUseProgram(program);
	glUniform1i(glGetUniformLocation(program, "image"), 0);

	glGenBuffers(2, buffers);
	glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
	glEnableVertexAttribArray(ATTRIB_POSITION);
	glEnableVertexAttribArray(ATTRIB_TEXTURE);
	glEnableVertexAttribArray(ATTRIB_COLOR);
	glVertexAttribPointer(ATTRIB_POSITION, 3, GL_FLOAT, GL_FALSE, sizeof(BatchVertex), (void *)offsetof(BatchVertex, x));
	glVertexAttribPointer(ATTRIB_TEXTURE, 3, GL_FLOAT, GL_FALSE, sizeof(BatchVertex), (void *)offsetof(BatchVertex, u));
	glVertexAttribPointer(ATTRIB_COLOR, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(BatchVertex), (void *)offsetof(BatchVertex, color));

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glDepthFunc(GL_LEQUAL);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	currentBlend = BATCH_OPAQUE;
	currentDepth = BATCH_DEPTH_OFF;

	glGenTextures(1, &whiteTexture);
	Batch_BindTexture(whiteTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

void Batch_BindTexture(GLuint texture)
{
	if (boundTexture != texture)
	{
		boundTexture = texture;
		glBindTexture(GL_TEXTURE_2D, texture);
	}
}

void Batch_DeleteTexture(GLuint texture)
{
	Batch_Flush();
	glDeleteTextures(1, &texture);
	if (boundTexture == texture)
		boundTexture = 0;
	if (wanted.texture == texture)
		wanted.texture = 0;
}

static void SetBlend(int blend)
{
	if (currentBlend == blend)
		return;
	if (blend == BATCH_OPAQUE)
		glDisable(GL_BLEND);
	else
	if (currentBlend == BATCH_OPAQUE)
		glEnable(GL_BLEND);

	switch (blend)
	{
		case BATCH_ALPHA:
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		break;
		case BATCH_ADD:
		glBlendFunc(GL_ONE, GL_ONE);
		break;
		case BATCH_SUB:
		glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
		break;
	}
	currentBlend = blend;
}

static void SetDepth(int depth)
{
	if (currentDepth == depth)
		return;
	if (depth == BATCH_DEPTH_OFF)
		glDisable(GL_DEPTH_TEST);
	else
	{
		if (currentDepth == BATCH_DEPTH_OFF)
			glEnable(GL_DEPTH_TEST);
		glDepthMask(depth == BATCH_DEPTH_WRITE ? GL_TRUE : GL_FALSE);
	}
	currentDepth = depth;
}

void Batch_Flush(void)
{
	int i;
	if (!numCommands)
		return;

	if (numIndices)
	{
		// New storage each time, the card may still read from the old one.
		glBufferData(GL_ARRAY_BUFFER, numVertices * sizeof(BatchVertex), vertices, GL_STREAM_DRAW);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, numIndices * sizeof(uint16_t), indices, GL_STREAM_DRAW);
	}

	for (i = 0; i < numCommands; i++)
	{
		const Command *c = commands + i;
		if (c->clear)
		{
			if (c->clear & GL_DEPTH_BUFFER_BIT)
				SetDepth(BATCH_DEPTH_WRITE);
			glClear(c->clear);
		}
		else
		{
			SetBlend(c->blend);
			SetDepth(c->depth);
			Batch_BindTexture(c->texture ? c->texture : whiteTexture);
			glDrawElements(GL_TRIANGLES, c->numIndices, GL_UNSIGNED_SHORT, (void *)(c->firstIndex * sizeof(uint16_t)));
		}
	}

	numVertices = numIndices = numCommands = 0;
}

static Command *AddCommand(void)
{
	Command *c;
	if (numCommands == MAX_COMMANDS)
		Batch_Flush();
	c = commands + numCommands++;
	*c = wanted;
	c->firstIndex = numIndices;
	return c;
}

void Batch_Clear(GLbitfield mask)
{
	AddCommand()->clear = mask;
}

void Batch_SetState(GLuint texture, BatchBlend blend, BatchDepth depth)
{
	wanted.texture = texture;
	wanted.blend = (uint8_t)blend;
	wanted.depth = (uint8_t)depth;
}

BatchVertex *Batch_Polygon(int count)
{
	int i, n = (count - 2) * 3;
	uint16_t *index;
	Command *c;

	if ((numVertices + count > MAX_VERTICES) || (numIndices + n > MAX_INDICES))
		Batch_Flush();

	c = numCommands ? commands + numCommands - 1 : NULL;
	if (!c || c->clear || c->texture != wanted.texture || c->blend != wanted.blend || c->depth != wanted.depth)
		c = AddCommand();

	index = indices + numIndices;
	for (i = 2; i < count; i++)
	{
		*index++ = (uint16_t)numVertices;
		*index++ = (uint16_t)(numVertices + i - 1);
		*index++ = (uint16_t)(numVertices + i);
	}
	c->numIndices += n;
	numIndices += n;
	numVertices += count;
	return vertices + numVertices - count;
}

static void SetVertex(BatchVertex *p, float x, float y, float u, float v, const uint8_t *color)
{
	p->x = x;
	p->y = y;
	p->z = 0.f;
	p->u = u;
	p->v = v;
	p->q = 1.f;
	memcpy(p->color, color, 4);
}

void Batch_Rect(float x1, float y1, float x2, float y2, float u, float v, const uint8_t *color)
{
	BatchVertex *p = Batch_Polygon(4);
	SetVertex(p + 0, x1, y1, 0.f, 0.f, color);
	SetVertex(p + 1, x1, y2, 0.f, v, color);
	SetVertex(p + 2, x2, y2, u, v, color);
	SetVertex(p + 3, x2, y1, u, 0.f, color);
}

// One pixel of the 640x480 picture wide, whatever the size of the window is.
// Without the last pixel, like OpenGL does it.
void Batch_Line(float x1, float y1, float x2, float y2, const uint8_t *color)
{
	BatchVertex *p = Batch_Polygon(4);
	float dx = x2 - x1, dy = y2 - y1, l = sqrtf(dx * dx + dy * dy);
	if (l > 0.f)
	{
		dx *= .5f / l;
		dy *= .5f / l;
	}
	x1 += .5f; y1 += .5f; x2 += .5f; y2 += .5f;
	SetVertex(p + 0, x1 - dx - dy, y1 - dy + dx, 0.f, 0.f, color);
	SetVertex(p + 1, x1 - dx + dy, y1 - dy - dx, 0.f, 0.f, color);
	SetVertex(p + 2, x2 - dx + dy, y2 - dy - dx, 0.f, 0.f, color);
	SetVertex(p + 3, x2 - dx - dy, y2 - dy + dx, 0.f, 0.f, color);
}
