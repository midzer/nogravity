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
// "nogravity --bench 1" plays the first of the six demos as fast as it can, with the same time
// step in every frame, and prints how long the frames took.
#ifndef __BENCH_H
#define __BENCH_H

#include <stdint.h>

#define BENCH_FRAMES 1400 // 20 seconds

#ifdef __cplusplus
extern "C" {
#endif

extern int g_bBench; // which demo, 0: none
extern int64_t g_iBenchClock; // in microseconds, -1 while the real clock counts

void Bench_Start(void); // The demo has been loaded
void Bench_Frame(double ms);

#ifdef __cplusplus
}
#endif
#endif
