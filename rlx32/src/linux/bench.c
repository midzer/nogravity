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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bench.h"

extern int g_bSDLQuit; // syskeyb.c

int g_bBench;
int64_t g_iBenchClock = -1;

static double g_fTimes[BENCH_FRAMES];
static int g_nFrames;

void Bench_Start(void)
{
	g_iBenchClock = 100000000;
	g_nFrames = 0;
	srand(1);
}

static int Compare(const void *a, const void *b)
{
	double x = *(const double *)a, y = *(const double *)b;
	return (x > y) - (x < y);
}

void Bench_Frame(double ms)
{
	double sum = 0;
	int i;
	if (g_iBenchClock < 0)
		return;
	g_iBenchClock += 1000000 / 70;
	if (g_nFrames == BENCH_FRAMES)
		return;
	g_fTimes[g_nFrames++] = ms;
	if (g_nFrames < BENCH_FRAMES)
		return;

	for (i=0;i<g_nFrames;i++)
		sum += g_fTimes[i];
	qsort(g_fTimes, g_nFrames, sizeof(double), Compare);
	printf("bench: %d frames, average %.3f ms, median %.3f ms, 95%% below %.3f ms, longest %.3f ms\n", g_nFrames,
		sum / g_nFrames, g_fTimes[g_nFrames/2], g_fTimes[g_nFrames*95/100], g_fTimes[g_nFrames-1]);
	fflush(stdout);
	g_bSDLQuit = 1;
}
