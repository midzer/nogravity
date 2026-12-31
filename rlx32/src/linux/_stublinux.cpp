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
#include <stdlib.h>
#include <SDL2/SDL.h>

#include "_rlx32.h"
#include "_rlx.h"
#include "_stub.h"

#include "task.h"

extern "C" int g_bSDLQuit; // syskeyb.c
extern "C" double g_fFramePeriod; // systime.c

static Task<void> g_cMain;

int STUB_TaskControl(void)
{
  return g_bSDLQuit;
}

static void Startup(void)
{
  STUB_OsStartup(NULL);
  STUB_Default();
  STUB_OsCustom(NULL);
  STUB_CheckUp(NULL);
  STUB_ReadyToRun();
  RLX.System.Running = TRUE;
  g_cMain = STUB_MainCode();
  g_cMain.Start();
}

static void Shutdown(bool interrupted)
{
  if (interrupted)
  {
    STUB_Interrupted();
  }
  STUB_Down();
  STUB_QuitRequested();
}

#ifdef __EMSCRIPTEN__

#include <emscripten.h>
#include "lt_web.h"

// Called by the browser whenever it wants a new picture
static void Frame(void)
{
  // The game counts on at most 70 pictures per second. Faster displays show
  // every second or third one, which looks better than an uneven rhythm.
  static double last;
  double now = emscripten_get_now();
  if (now - last < g_fFramePeriod * 700.0)
  {
    return;
  }
  last = now;

  if (!TaskRun())
  {
    emscripten_cancel_main_loop();
    Shutdown(false);
    EM_ASM({ Module['page']['gameEnded'](); });
  }
}

int main(int argc, char *argv[])
{
  Startup();
  WebSetLayout(WEB_MENU);
  emscripten_set_main_loop(Frame, 0, 0);
  return 0;
}

#else

int main(int argc, char *argv[])
{
  // When we finish, call SDL_Quit to make sure we're all tidied up.
  atexit(SDL_Quit);

  Startup();

  // Closing the window stops the game wherever it is
  bool running;
  while ((running = TaskRun()) && !g_bSDLQuit)
  {
  }
  Shutdown(running);

  return 0;
}

#endif
