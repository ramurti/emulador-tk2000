// Copyright (c) 2024 FBLabs
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

#pragma once

#include "Subject.h"
#include "Menu.h"
#include <map>

/* Prototypes */

class CVideo;
class CKeyboard;

/*************************************************************************************************/
// Picture around the screen: the TK2000 with its monitor, the monitor and the TK2000 label only, none
enum class EFrameMode { Full, Monitor, Off };

/*************************************************************************************************/
class CWindowSDL final : public CSubject<SDL_KeyboardEvent> {
private:
	SDL_Window* mWindow{};
	SDL_Renderer* mRenderer{};
	SDL_Texture* mScreen{};
	int mScanLines{ 0 };				// scan lines: how much darker (%) the second row of each line is (0: off)
	CVideo& mVideo;
	bool mFullScreen{ false };
	CMenu* mMenu = nullptr;
	int mMenuSel = -1;
	SDL_Texture* mCpuIcon{};
	SDL_Texture* mTapeIcon{};
	SDL_Texture* mTarget{};				// Emulated screen + icons + menu, composed before scaling
	SDL_Texture* mFrame{};				// Computer/monitor picture with a transparent glass area
	int mFrameW{ 0 };
	int mFrameH{ 0 };
	SDL_Rect mGlassRect{};				// Bounding box of the transparent glass area in mFrame
	bool mShowFrame{ false };
	EFrameMode mFrameMode{ EFrameMode::Off };
	SDL_Rect mFrameView{};				// Part of mFrame shown: all of it, or the monitor and the TK2000 label
	SDL_Texture* mKeysDown{};			// mFrame with every key pushed down (only the keys are opaque)
	bool mKeyAnim{ false };				// Keyboard animation: keys pushed down and their sound
	const CKeyboard* mKeyboard{};
	// Gamepads (SDL game controllers: Xbox, PlayStation, Switch, 8BitDo...): their buttons become
	// key presses (see padEvent)
	std::map<SDL_JoystickID, SDL_GameController*> mPads;
	SDL_Keycode mPadKey[SDL_CONTROLLER_BUTTON_MAX]{};	// the key each pressed button sent (to release it)
	int mStick{ 0 };					// left stick directions held: bits 0-3 = left, right, up, down
private:
	void setFullScreen(bool val) noexcept;
	void loadFrame();
	void makeKeysDown(const uint8_t* rgba, int w, int h);
	void renderKeysDown();
	void sendKey(SDL_Keycode key, bool down);
	void padEvent(const SDL_Event& e);
public:
	CWindowSDL(CVideo& video);
	~CWindowSDL();
	// Native
	void render(bool cpuState, bool tapeState);
	void nextScanline() noexcept;		// off, 25%, 35%, off again
	int getScanline() const noexcept;
	void setFrameMode(EFrameMode mode) noexcept;
	EFrameMode getFrameMode() const noexcept;
	void nextFrameMode() noexcept;
	bool getFullScreen() const noexcept;
	void toggleFullScreen() noexcept;	// borderless full screen over the whole display, or back to the window
	void setKeyboard(const CKeyboard* keyboard) noexcept;
	bool getKeyAnim() const noexcept;
	void toggleKeyAnim() noexcept;		// keyboard animation (F10): on or off
	bool loop();
	SDL_Window* getWindow() const;
	SDL_Renderer* getRenderer() const;
	CMenu* getMenu() const;
	void setMenu(CMenu* menu);
	int getMenuSel() const;
};
