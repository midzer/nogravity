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
#include <SDL2/SDL.h>
#include <time.h>

#include "_rlx32.h"
#include "systools.h"
#include "systime.h"
#include "bench.h"

// Time in millisecond
uint32_t timer_ms(void)
{
  if (g_iBenchClock >= 0)
    return (uint32_t)(g_iBenchClock / 1000);
  // Return the value from SDL_GetTicks(), which returns time in ms.
  return (uint32_t)SDL_GetTicks();
}

// Time in seconds
uint32_t timer_sec(void)
{
  if (g_iBenchClock >= 0)
    return (uint32_t)(g_iBenchClock / 1000000);
  // Return the value from SDL_GetTicks(), converting to seconds.
  return (uint32_t)(SDL_GetTicks() / 1000);
}

// Snooze (wait + release CPU)
void timer_snooze(uint32_t t)
{
  // Just call through into SDL.
  SDL_Delay(t);
}

static const int64_t g_iFreq = 1000000;

// Time in microseconds
static int64_t GetTick(void)
{
	if (g_iBenchClock >= 0)
		return g_iBenchClock;
	return (int64_t)((double)SDL_GetPerformanceCounter() * (double)g_iFreq / (double)SDL_GetPerformanceFrequency());
}

// stop timer
void timer_Stop(SYS_TIMER *tm)
{
    tm->flags &= ~SYS_TIMER_FLAGS_START;
}

// clear timer
void timer_Reset(SYS_TIMER *tm)
{
    tm->iCounter = 0;
    tm->fCounter = 0.f;
}

double g_fFramePeriod; // in seconds, what the last timer_Update() waited for

void timer_Update(SYS_TIMER *tm)
{
    int64_t ticks_to_wait = tm->iMinFrame ? (int64_t)tm->iMinFrame * g_iFreq / (int64_t)tm->iFreq : (int64_t)0; // in microseconds
    int64_t ticks_passed;

	tm->tEnd = GetTick();
	ticks_passed = tm->tEnd - tm->tStart;
	g_fFramePeriod = (double)ticks_to_wait / (double)g_iFreq;

	if (g_iBenchClock >= 0)
		ticks_to_wait = ticks_passed = g_iFreq / 70;

#ifdef __EMSCRIPTEN__
	// A browser can't wait here, see Frame() in _stublinux.cpp. The game divides by
	// the time, so it must not be 0. After a pause (hidden tab) don't jump ahead.
	if (ticks_passed < ticks_to_wait / 2)
		ticks_passed = ticks_to_wait / 2;
	if (ticks_passed > g_iFreq / 4)
		ticks_passed = g_iFreq / 4;
#else
	while (ticks_passed < ticks_to_wait)
	{
		struct timespec left = { 0, (long)(ticks_to_wait - ticks_passed) * 1000L };
		nanosleep(&left, NULL);
		tm->tEnd = GetTick();
		ticks_passed = tm->tEnd - tm->tStart;
	}
#endif

	tm->fFrameDelta = (float)((double)ticks_passed / (double)g_iFreq);
	tm->fCounter = tm->fFrameDelta * (float) tm->iFreq;
    tm->iCounter = (int32_t)(tm->fCounter * 65535.f);

    tm->tStart = GetTick();
}

void timer_Start(SYS_TIMER *tm, int iFreq, int iMinFrame)
{
	tm->iFreq = iFreq;
	tm->iMinFrame = iMinFrame;

    tm->tStart = GetTick();
    timer_Update(tm);
}

int32_t thread_begin(SYS_THREAD *pThread, enum SYS_THREAD_PRIORITY_ENUM priority)
{
  pThread->nStatus = 0;
  pThread->hThread = (void *)SDL_CreateThread((int(*)(void *))pThread->pFunc, "music", pThread->pArgument);
  if (pThread->hThread != NULL)
  {
    pThread->nStatus = 1;
    return 0;
  }
  else
    return -1;
}

void thread_end(SYS_THREAD *pThread)
{
  SDL_WaitThread(pThread->hThread, NULL);
  pThread->nStatus = 0;
}

void thread_exit(int code)
{
  // TODO: Implement. However, this function is not actually necessary for No Gravity.
}

int mutex_init(SYS_MUTEX *mutex)
{
  if (mutex == NULL)
  {
    return -1;
  }
  if (mutex->hMutex != NULL)
  {
    SDL_DestroyMutex((SDL_mutex *)mutex->hMutex);
  }
  mutex->hMutex = SDL_CreateMutex();
  return (mutex->hMutex != NULL) ? 0 : -1;
}

int mutex_destroy(SYS_MUTEX *mutex)
{
  if ((mutex == NULL) ||
      (mutex->hMutex == NULL))
  {
    return -1;
  }
  SDL_DestroyMutex((SDL_mutex *)mutex->hMutex);
  mutex->hMutex = NULL;
  return 0;
}

int mutex_lock(SYS_MUTEX *mutex)
{
  if ((mutex == NULL) ||
      (mutex->hMutex == NULL))
  {
    return -1;
  }
  SDL_mutexP((SDL_mutex *)mutex->hMutex);
  return 0;
}

int mutex_unlock(SYS_MUTEX *mutex)
{
  if ((mutex == NULL) ||
      (mutex->hMutex == NULL))
  {
    return -1;
  }
  SDL_mutexV((SDL_mutex *)mutex->hMutex);
  return 0;
}

