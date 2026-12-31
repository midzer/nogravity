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

#include <SDL2/SDL.h>

#include "_rlx32.h"
#include "_rlx.h"
#include "sysctrl.h"

static int KeyboardOpen(void *hnd)
{
  // Nothing to do.

  return TRUE;
}

static void KeyboardRelease(void)
{
  // Nothing to do.
}

static char *KeyboardNameScanCode(int scn)
{
  static const char *name[] =
  {
    "", "ESCAPE", "1", "2", "3", "4", "5", "6",
    "7", "8", "9", "0", "-", "=", "BACKSPACE", "TAB",
    "Q", "W", "E", "R", "T", "Y", "U", "I",
    "O", "P", "[", "]", "RETURN", "CTRL", "A", "S",
    "D", "F", "G", "H", "J", "K", "L", ";",
    "'", "~", "LEFT SHIFT", "\\", "Z", "X", "C", "V",
    "B", "N", "M", ",", ".", "/", "RIGHT SHIFT", "PRINT SCREEN",
    "ALT", "SPACE", "CAPS LOCK", "F1", "F2", "F3", "F4", "F5",

    "F6", "F7", "F8", "F9", "F10", "NUM LOCK", "SCROLL LOCK", "KEYPAD 7",
    "KEYPAD 8", "KEYPAD 9", "KEYPAD -", "KEYPAD 4", "KEYPAD 5", "KEYPAD 6", "KEYPAD +", "KEYPAD 1",
    "KEYPAD 2", "KEYPAD 3", "KEYPAD 0", "KEYPAD .", "", "", "", "F11",
    "F12", "", "", "LEFT WINDOWS", "RIGHT WINDOWS", "MENU", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "JOY LEFT", "JOY RIGHT",
    "JOY UP", "JOY DOWN", "", "", "", "", "", "",
    "JOY BUTTON 1", "JOY BUTTON 2", "JOY BUTTON 3", "", "", "", "", "",

    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",

    "", "", "", "", "", "", "", "HOME",
    "UP", "PAGE UP", "", "LEFT", "", "RIGHT", "", "END",
    "DOWN", "PAGE DOWN", "INSERT", "DELETE", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "",
  };

  return (char *)name[scn];
}

static const enum s_keymap map[SDL_NUM_SCANCODES] =
{
  [SDL_SCANCODE_ESCAPE]      = s_esc,
  [SDL_SCANCODE_1]           = s_1,
  [SDL_SCANCODE_2]           = s_2,
  [SDL_SCANCODE_3]           = s_3,
  [SDL_SCANCODE_4]           = s_4,
  [SDL_SCANCODE_5]           = s_5,
  [SDL_SCANCODE_6]           = s_6,
  [SDL_SCANCODE_7]           = s_7,
  [SDL_SCANCODE_8]           = s_8,
  [SDL_SCANCODE_9]           = s_9,
  [SDL_SCANCODE_0]           = s_0,
  [SDL_SCANCODE_MINUS]       = s_minus,
  [SDL_SCANCODE_EQUALS]      = s_equals,
  [SDL_SCANCODE_BACKSPACE]   = s_backspace,
  [SDL_SCANCODE_TAB]         = s_tab,
  [SDL_SCANCODE_Q]           = s_q,
  [SDL_SCANCODE_W]           = s_w,
  [SDL_SCANCODE_E]           = s_e,
  [SDL_SCANCODE_R]           = s_r,
  [SDL_SCANCODE_T]           = s_t,
  [SDL_SCANCODE_Y]           = s_y,
  [SDL_SCANCODE_U]           = s_u,
  [SDL_SCANCODE_I]           = s_i,
  [SDL_SCANCODE_O]           = s_o,
  [SDL_SCANCODE_P]           = s_p,
  [SDL_SCANCODE_LEFTBRACKET]  = s_opensquare,
  [SDL_SCANCODE_RIGHTBRACKET] = s_closesquare,
  [SDL_SCANCODE_RETURN]       = s_return,
  [SDL_SCANCODE_LCTRL]        = s_ctrl,
  [SDL_SCANCODE_RCTRL]        = s_ctrl,
  [SDL_SCANCODE_A]           = s_a,
  [SDL_SCANCODE_S]           = s_s,
  [SDL_SCANCODE_D]           = s_d,
  [SDL_SCANCODE_F]           = s_f,
  [SDL_SCANCODE_G]           = s_g,
  [SDL_SCANCODE_H]           = s_h,
  [SDL_SCANCODE_J]           = s_j,
  [SDL_SCANCODE_K]           = s_k,
  [SDL_SCANCODE_L]           = s_l,
  [SDL_SCANCODE_SEMICOLON]   = s_semicolon,
  [SDL_SCANCODE_APOSTROPHE]  = s_quote,
  [SDL_SCANCODE_GRAVE]       = s_tilda,
  [SDL_SCANCODE_LSHIFT]      = s_leftshift,
  [SDL_SCANCODE_BACKSLASH]   = s_backslash,
  [SDL_SCANCODE_Z]           = s_z,
  [SDL_SCANCODE_X]           = s_x,
  [SDL_SCANCODE_C]           = s_c,
  [SDL_SCANCODE_V]           = s_v,
  [SDL_SCANCODE_B]           = s_b,
  [SDL_SCANCODE_N]           = s_n,
  [SDL_SCANCODE_M]           = s_m,
  [SDL_SCANCODE_COMMA]       = s_coma,
  [SDL_SCANCODE_PERIOD]      = s_period,
  [SDL_SCANCODE_SLASH]       = s_slash,
  [SDL_SCANCODE_RSHIFT]      = s_rightshift,
  [SDL_SCANCODE_PRINTSCREEN] = s_printscreen,
  [SDL_SCANCODE_LALT]        = s_alt,
  [SDL_SCANCODE_RALT]        = s_alt,
  [SDL_SCANCODE_KP_ENTER]    = s_return,
  [SDL_SCANCODE_SPACE]       = s_space,
  [SDL_SCANCODE_CAPSLOCK]    = s_capslock,
  [SDL_SCANCODE_F1]          = s_f1,
  [SDL_SCANCODE_F2]          = s_f2,
  [SDL_SCANCODE_F3]          = s_f3,
  [SDL_SCANCODE_F4]          = s_f4,
  [SDL_SCANCODE_F5]          = s_f5,
  [SDL_SCANCODE_F6]          = s_f6,
  [SDL_SCANCODE_F7]          = s_f7,
  [SDL_SCANCODE_F8]          = s_f8,
  [SDL_SCANCODE_F9]          = s_f9,
  [SDL_SCANCODE_F10]         = s_f10,
  [SDL_SCANCODE_NUMLOCKCLEAR]= s_numlock,
  [SDL_SCANCODE_SCROLLLOCK]  = s_scrolllock,
  /* Numpad block */
  [SDL_SCANCODE_KP_7]        = s_numhome,
  [SDL_SCANCODE_KP_8]        = s_numup,
  [SDL_SCANCODE_KP_9]        = s_numpageup,
  [SDL_SCANCODE_KP_MINUS]    = s_numminus,
  [SDL_SCANCODE_KP_4]        = s_numleft,
  [SDL_SCANCODE_KP_5]        = s_num5,
  [SDL_SCANCODE_KP_6]        = s_numright,
  [SDL_SCANCODE_KP_PLUS]     = s_numplus,
  [SDL_SCANCODE_KP_1]        = s_numend,
  [SDL_SCANCODE_KP_2]        = s_numdown,
  [SDL_SCANCODE_KP_3]        = s_numpagedown,
  [SDL_SCANCODE_KP_0]        = s_numinsert,
  [SDL_SCANCODE_KP_PERIOD]   = s_numdelete,
  /* F11, F12, Windows, Menu */
  [SDL_SCANCODE_F11]         = s_f11,
  [SDL_SCANCODE_F12]         = s_f12,
  [SDL_SCANCODE_LGUI]        = s_winleft,
  [SDL_SCANCODE_RGUI]        = s_winright,
  [SDL_SCANCODE_APPLICATION] = s_winapp,
  /* Navigation - main block */
  [SDL_SCANCODE_HOME]        = s_home,
  [SDL_SCANCODE_UP]          = s_up,
  [SDL_SCANCODE_PAGEUP]      = s_pageup,
  [SDL_SCANCODE_RIGHT]       = s_right,
  [SDL_SCANCODE_LEFT]        = s_left,
  [SDL_SCANCODE_END]         = s_end,
  [SDL_SCANCODE_DOWN]        = s_down,
  [SDL_SCANCODE_PAGEDOWN]    = s_pagedown,
  [SDL_SCANCODE_INSERT]      = s_insert,
  [SDL_SCANCODE_DELETE]      = s_delete,
};

static uint8_t keys[SKEY_SCANTABLESIZE] = {0};

// Went down since the last update. Otherwise a very short press would get lost.
static uint8_t pressed[SKEY_SCANTABLESIZE] = {0};

int g_nSDLWheel = 0;
int g_bSDLQuit = 0;

void KEY_SetKey(int key, char character, int down)
{
  if (down)
  {
    SKEY_SET_BIT(keys, key, 1);
    SKEY_SET_BIT(pressed, key, 1);
    sKEY->scanCode = (uint8_t)key;
    if (character != 0)
    {
      sKEY->charCode = character;
    }
  }
  else
  {
    SKEY_SET_BIT(keys, key, 0);
    sKEY->scanCode = 0;
    sKEY->charCode = 0;
  }
}

// The only place where SDL events are read.
static void HandleEvent(const SDL_Event *evt)
{
  switch (evt->type)
  {
    case SDL_KEYDOWN:
    case SDL_KEYUP:
    {
      SDL_Scancode sc = evt->key.keysym.scancode;
      SDL_Keycode kc = evt->key.keysym.sym;
      if ((sc >= SDL_NUM_SCANCODES) || (map[sc] == 0) || evt->key.repeat)
      {
        break;
      }
      // Only valid ASCII characters
      KEY_SetKey(map[sc], ((kc >= 32) && (kc < 127)) ? (char)kc : 0, evt->type == SDL_KEYDOWN);
    }
    break;

    case SDL_MOUSEWHEEL:
      g_nSDLWheel += evt->wheel.y;
    break;

    case SDL_WINDOWEVENT:
      // Keys released elsewhere would stay held forever.
      if (evt->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
      {
        memset(keys, 0, sizeof(keys));
        sKEY->scanCode = 0;
        sKEY->charCode = 0;
      }
    break;

    case SDL_QUIT:
      g_bSDLQuit = 1;
    break;
  }
}

static unsigned long KeyboardUpdate(void *dev)
{
  SDL_Event evt;
  int i;

  // Copy the current key state to be the old key state.
  memcpy(sKEY->steButtons, sKEY->rgbButtons, SKEY_SCANTABLESIZE);

  while (SDL_PollEvent(&evt) != 0)
  {
    HandleEvent(&evt);
  }

  // Copy our private key state into the keyboard state structure.
  for (i = 0; i < SKEY_SCANTABLESIZE; i ++)
  {
    sKEY->rgbButtons[i] = keys[i] | pressed[i];
    pressed[i] = 0;
  }

  return TRUE;
}

_RLXEXPORTFUNC KEY_ClientDriver *KEY_SystemGetInterface_STD(void)
{
  static KEY_ClientDriver driver =
  {
    KeyboardOpen,
    KeyboardRelease,
    KeyboardNameScanCode,
    KeyboardUpdate
  };

  // Set the driver.
  sKEY = &driver;

  return sKEY;
}

