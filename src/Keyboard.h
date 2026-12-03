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

#include "Device.h"
#include "Bus.h"
#include "Observer.h"

class CKeyboard final : public CDevice {
public:
	CKeyboard(CBus& bus);
	// CDevice
	byte read(const word addr, const uint64_t cycles) override;
	void write(const word addr, const byte data, const uint64_t cycles) override;
	void update(const uint64_t cycles) override;
	void reset() override;
	void keyEvent(SDL_KeyboardEvent&);
	// The TK2000 keys down now, for the keyboard animation: the matrix rows (bit 0-5 = KBIN), CTRL
	// and SHIFT (the TK2000 SHIFT, which some PC keys press by themselves, e.g. / is SHIFT+?)
	void getKeysDown(byte matrix[8], bool& ctrl, bool& shift) const;
	// Simulated typing (e.g. a BASIC listing), timed in emulated CPU cycles
	void typeText(const std::string& text);
	bool isTyping();
private:
	struct STypedKey {
		SDL_Keycode sym;		// 0 = only wait
		bool shift;
		uint64_t waitCycles;	// pause after releasing the key
	};
	std::mutex mTypeMutex;
	std::deque<STypedKey> mTypeQueue;
	bool mTypeKeyDown{ false };
	uint64_t mTypeNextCycle{ 0 };
	uint64_t mLastReadCycle{ 0 };		// Last time the ROM scanned the keyboard
	uint64_t mScanStartCycle{ 0 };		// Start of the current continuous scanning period
	bool mPcShift{ false };				// SHIFT in the last key event
	byte mShownMatrix[8]{ 0 };			// Keys down at the last noteChanges (for the sounds)
	bool mShownCtrl{ false };
	bool mShownShift{ false };
	std::mutex mShownMutex;
	void keyEventImpl(SDL_KeyboardEvent&);
	void noteChanges();					// A sound for each key that went down or up
private:
	byte mMatrix[8]{ 0 };
	bool mCtrl{ false };
	bool mShift{ false };
	byte mKbOut{ 0 };
	bool mKbOutCtrl{ 0 };
};
