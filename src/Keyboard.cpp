// Copyright (c) 2024 FBLabs
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSe->  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

#include "pch.h"
#include "Keyboard.h"
#include "KeyClick.h"

/*
 *   TK2000 Keyboard Matrix
 *   ======================
 *
 *                         KBIN
 *             0   1   2   3   4   5
 *         0       B   V   C   X   Z
 *     K   1  SHFT G   F   D   S   A
 *     B   2  " "  T   R   E   W   Q
 *     O   3  LFT  5   4   3   2   1
 *     U   4  RGT  6   7   8   9   0
 *     T   5  DWN  Y   U   I   O   P
 *         6  UP   H   J   K   L   :
 *         7  RTN  N   M   ,   .   ?
*/


// Gap between keyboard reads that means the ROM is not waiting for a key
constexpr uint64_t SCAN_GAP_CYCLES = CPU_CLOCK * 2 / 1000;			// 2 ms

/*************************************************************************************************/
CKeyboard::CKeyboard(CBus& bus) {
	bus.addDevice(EDevices::KEYBOARD, this);
	bus.registerAddr(EDevices::KEYBOARD, 0xC000, 0xC01F);
	bus.registerAddr(EDevices::KEYBOARD, 0xC05E, 0xC05F);
}

/*************************************************************************************************/
byte CKeyboard::read(const word addr, const uint64_t cycles) {
	if (cycles - mLastReadCycle > SCAN_GAP_CYCLES) {
		mScanStartCycle = cycles;
	}
	mLastReadCycle = cycles;
	if (mKbOut == 1 && mShift) {
		return 1;
	}
	byte result = ((mKbOutCtrl && mCtrl) ? 1 : 0);
	for (int l = 0; l < 8; l++) {
		if (mKbOut & (1 << l)) {
			result |= mMatrix[l];
		}
	}
	return result;
}

/*************************************************************************************************/
void CKeyboard::write(const word addr, byte data, const uint64_t cycles) {
	if (addr == 0xC05E) {
		mKbOutCtrl = false;
		return;
	} else if (addr == 0xC05F) {
		mKbOutCtrl = true;
		return;
	}
	if ((addr & 0xF0) == 0x00) {
		mKbOut = data;
	}
}

/*************************************************************************************************/
void CKeyboard::reset() {
	for (int i = 0; i < 8; i++) {
		mMatrix[i] = 0;
	}
	mCtrl = false;
	mShift = false;
	mPcShift = false;
	noteChanges();
	std::lock_guard<std::mutex> lock(mTypeMutex);
	mTypeQueue.clear();
	mTypeKeyDown = false;
}

/*************************************************************************************************/
void CKeyboard::getKeysDown(byte matrix[8], bool& ctrl, bool& shift) const {
	bool any = false;
	for (int i = 0; i < 8; i++) {
		matrix[i] = mMatrix[i];
		any |= mMatrix[i] != 0;
	}
	ctrl = mCtrl;
	// With a key down, the SHIFT the TK2000 reads; alone, the SHIFT the person holds
	shift = any ? mShift : mPcShift;
}

/*************************************************************************************************/
void CKeyboard::noteChanges() {
	std::lock_guard<std::mutex> lock(mShownMutex);
	byte matrix[8];
	bool ctrl, shift;
	getKeysDown(matrix, ctrl, shift);
	for (int r = 0; r < 8; r++) {
		const byte changed = matrix[r] ^ mShownMatrix[r];
		for (int b = 0; b < 6; b++) {
			if (changed & (1 << b)) {
				// big keys: SPACE (row 2) and RETURN (row 7), both bit 0
				CKeyClick::keyChange(matrix[r] & (1 << b), b == 0 && (r == 2 || r == 7));
			}
		}
		mShownMatrix[r] = matrix[r];
	}
	if (ctrl != mShownCtrl) {
		CKeyClick::keyChange(ctrl, true);
	}
	if (shift != mShownShift) {
		CKeyClick::keyChange(shift, true);
	}
	mShownCtrl = ctrl;
	mShownShift = shift;
}

/*************************************************************************************************/
// Simulated typing: press and release one queued key at a time, giving the ROM time to scan it
void CKeyboard::update(const uint64_t cycles) {
	constexpr uint64_t KEY_DOWN_CYCLES = CPU_CLOCK * 40 / 1000;		// 40 ms
	constexpr uint64_t SCAN_STEADY_CYCLES = CPU_CLOCK * 10 / 1000;		// 10 ms
	std::lock_guard<std::mutex> lock(mTypeMutex);
	if (mTypeQueue.empty() || cycles < mTypeNextCycle) {
		return;
	}
	// Only press a key while the ROM is steadily scanning the keyboard (waiting for input); it stops
	// scanning while busy (e.g. scrolling the screen after a RETURN) and a key pressed then is lost
	const bool scanning = cycles - mLastReadCycle <= SCAN_GAP_CYCLES && cycles - mScanStartCycle >= SCAN_STEADY_CYCLES;
	if (!mTypeKeyDown && mTypeQueue.front().sym != 0 && !scanning) {
		return;
	}
	const STypedKey& k = mTypeQueue.front();
	if (k.sym == 0) {
		mTypeNextCycle = cycles + k.waitCycles;
		mTypeQueue.pop_front();
		return;
	}
	SDL_KeyboardEvent e{};
	e.keysym.sym = k.sym;
	e.keysym.mod = k.shift ? KMOD_LSHIFT : KMOD_NONE;
	if (!mTypeKeyDown) {
		e.state = SDL_PRESSED;
		keyEvent(e);
		mTypeKeyDown = true;
		mTypeNextCycle = cycles + KEY_DOWN_CYCLES;
	} else {
		e.state = SDL_RELEASED;
		keyEvent(e);
		mShift = false;
		mPcShift = false;
		noteChanges();
		mTypeKeyDown = false;
		mTypeNextCycle = cycles + k.waitCycles;
		mTypeQueue.pop_front();
	}
}

/*************************************************************************************************/
// Queue text to be typed; characters without a TK2000 key are skipped, lowercase becomes uppercase
void CKeyboard::typeText(const std::string& text) {
	constexpr uint64_t START_CYCLES = CPU_CLOCK * 3;				// 3 s, time for the ROM to boot if needed
	constexpr uint64_t KEY_UP_CYCLES = CPU_CLOCK * 40 / 1000;		// 40 ms
	constexpr uint64_t RETURN_CYCLES = CPU_CLOCK * 300 / 1000;		// 300 ms, time for BASIC to store the line
	static const std::string keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 !\"#$%&'()*+,-./:;<=>?@^";
	std::lock_guard<std::mutex> lock(mTypeMutex);
	mTypeQueue.push_back({ 0, false, START_CYCLES });
	for (char c : text) {
		if (c == '\n') {
			mTypeQueue.push_back({ SDLK_RETURN, false, RETURN_CYCLES });
			continue;
		}
		if (c == '\t') {
			c = ' ';
		}
		c = (char)toupper((unsigned char)c);
		if (keys.find(c) == std::string::npos) {
			continue;
		}
		if (c >= 'A' && c <= 'Z') {
			mTypeQueue.push_back({ (SDL_Keycode)tolower(c), false, KEY_UP_CYCLES });
		} else if (c == '<' || c == '>') {
			mTypeQueue.push_back({ c == '<' ? SDLK_COMMA : SDLK_PERIOD, true, KEY_UP_CYCLES });
		} else {
			mTypeQueue.push_back({ (SDL_Keycode)c, false, KEY_UP_CYCLES });	// SDL keycodes are ASCII
		}
	}
}

/*************************************************************************************************/
bool CKeyboard::isTyping() {
	std::lock_guard<std::mutex> lock(mTypeMutex);
	return !mTypeQueue.empty();
}

/*************************************************************************************************/
// Receiving keyboard notification from event loop
void CKeyboard::keyEvent(SDL_KeyboardEvent& e) {
	if (e.repeat) {
		return;
	}
	keyEventImpl(e);
	noteChanges();
}

/*************************************************************************************************/
void CKeyboard::keyEventImpl(SDL_KeyboardEvent& e) {
	mShift = e.keysym.mod & (KMOD_LSHIFT | KMOD_RSHIFT);
	mPcShift = mShift;
	bool down = e.state == SDL_PRESSED;

	switch (e.keysym.sym){

	case SDLK_LCTRL:
	case SDLK_RCTRL:
		mCtrl = down;
		break;

	case SDLK_a:
		if (down) {
			mMatrix[1] |= 1 << 5;
		} else {
			mMatrix[1] &= ~(1 << 5);
		}
		return;

	case SDLK_b:
		if (down) {
			mMatrix[0] |= 1 << 1;
		} else {
			mMatrix[0] &= ~(1 << 1);
		}
		return;

	case SDLK_c:
		if (down) {
			mMatrix[0] |= 1 << 3;
		} else {
			mMatrix[0] &= ~(1 << 3);
		}
		return;

	case SDLK_d:
		if (down) {
			mMatrix[1] |= 1 << 3;
		} else {
			mMatrix[1] &= ~(1 << 3);
		}
		return;

	case SDLK_e:
		if (down) {
			mMatrix[2] |= 1 << 3;
		} else {
			mMatrix[2] &= ~(1 << 3);
		}
		return;

	case SDLK_f:
		if (down) {
			mMatrix[1] |= 1 << 2;
		} else {
			mMatrix[1] &= ~(1 << 2);
		}
		return;

	case SDLK_g:
		if (down) {
			mMatrix[1] |= 1 << 1;
		} else {
			mMatrix[1] &= ~(1 << 1);
		}
		return;

	case SDLK_h:
		if (down) {
			mMatrix[6] |= 1 << 1;
		} else {
			mMatrix[6] &= ~(1 << 1);
		}
		return;

	case SDLK_i:
		if (down) {
			mMatrix[5] |= 1 << 3;
		} else {
			mMatrix[5] &= ~(1 << 3);
		}
		return;

	case SDLK_j:
		if (down) {
			mMatrix[6] |= 1 << 2;
		} else {
			mMatrix[6] &= ~(1 << 2);
		}
		return;

	case SDLK_k:
		if (down) {
			mMatrix[6] |= 1 << 3;
		} else {
			mMatrix[6] &= ~(1 << 3);
		}
		return;

	case SDLK_l:
		if (down) {
			mMatrix[6] |= 1 << 4;
		} else {
			mMatrix[6] &= ~(1 << 4);
		}
		return;

	case SDLK_m:
		if (down) {
			mMatrix[7] |= 1 << 2;
		} else {
			mMatrix[7] &= ~(1 << 2);
		}
		return;

	case SDLK_n:
		if (down) {
			mMatrix[7] |= 1 << 1;
		} else {
			mMatrix[7] &= ~(1 << 1);
		}
		return;

	case SDLK_o:
		if (down) {
			mMatrix[5] |= 1 << 4;
		} else {
			mMatrix[5] &= ~(1 << 4);
		}
		return;

	case SDLK_p:
		if (down) {
			mMatrix[5] |= 1 << 5;
		} else {
			mMatrix[5] &= ~(1 << 5);
		}
		return;

	case SDLK_q:
		if (down) {
			mMatrix[2] |= 1 << 5;
		} else {
			mMatrix[2] &= ~(1 << 5);
		}
		return;

	case SDLK_r:
		if (down) {
			mMatrix[2] |= 1 << 2;
		} else {
			mMatrix[2] &= ~(1 << 2);
		}
		return;

	case SDLK_s:
		if (down) {
			mMatrix[1] |= 1 << 4;
		} else {
			mMatrix[1] &= ~(1 << 4);
		}
		return;

	case SDLK_t:
		if (down) {
			mMatrix[2] |= 1 << 1;
		} else {
			mMatrix[2] &= ~(1 << 1);
		}
		return;

	case SDLK_u:
		if (down) {
			mMatrix[5] |= 1 << 2;
		} else {
			mMatrix[5] &= ~(1 << 2);
		}
		return;

	case SDLK_v:
		if (down) {
			mMatrix[0] |= 1 << 2;
		} else {
			mMatrix[0] &= ~(1 << 2);
		}
		return;

	case SDLK_w:
		if (down) {
			mMatrix[2] |= 1 << 4;
		} else {
			mMatrix[2] &= ~(1 << 4);
		}
		return;

	case SDLK_x:
		if (down) {
			mMatrix[0] |= 1 << 4;
		} else {
			mMatrix[0] &= ~(1 << 4);
		}
		return;

	case SDLK_y:
		if (down) {
			mMatrix[5] |= 1 << 1;
		} else {
			mMatrix[5] &= ~(1 << 1);
		}
		return;

	case SDLK_z:
		if (down) {
			mMatrix[0] |= 1 << 5;
		} else {
			mMatrix[0] &= ~(1 << 5);
		}
		return;

	case SDLK_1:
	case SDLK_KP_1:
		if (down) {
			mMatrix[3] |= 1 << 5;
		} else {
			mMatrix[3] &= ~(1 << 5);
		}
		return;

	case SDLK_2:
	case SDLK_KP_2:
		if (down) {
			mMatrix[3] |= 1 << 4;
		} else {
			mMatrix[3] &= ~(1 << 4);
		}
		return;

	case SDLK_3:
	case SDLK_KP_3:
		if (down) {
			mMatrix[3] |= 1 << 3;
		} else {
			mMatrix[3] &= ~(1 << 3);
		}
		return;

	case SDLK_4:
	case SDLK_KP_4:
		if (down) {
			mMatrix[3] |= 1 << 2;
		} else {
			mMatrix[3] &= ~(1 << 2);
		}
		return;

	case SDLK_5:
	case SDLK_KP_5:
		if (down) {
			mMatrix[3] |= 1 << 1;
		} else {
			mMatrix[3] &= ~(1 << 1);
		}
		return;

	case SDLK_6:
	case SDLK_KP_6:
		if (down) {
			mMatrix[4] |= 1 << 1;
		} else {
			mMatrix[4] &= ~(1 << 1);
		}
		return;

	case SDLK_7:
	case SDLK_KP_7:
		if (down) {
			mMatrix[4] |= 1 << 2;
		} else {
			mMatrix[4] &= ~(1 << 2);
		}
		return;

	case SDLK_8:
	case SDLK_KP_8:
		if (down) {
			mMatrix[4] |= 1 << 3;
		} else {
			mMatrix[4] &= ~(1 << 3);
		}
		return;

	case SDLK_9:
	case SDLK_KP_9:
		if (down) {
			mMatrix[4] |= 1 << 4;
		} else {
			mMatrix[4] &= ~(1 << 4);
		}
		return;

	case SDLK_0:
	case SDLK_KP_0:
		if (down) {
			mMatrix[4] |= 1 << 5;
		} else {
			mMatrix[4] &= ~(1 << 5);
		}
		return;

	case SDLK_COMMA:
		if (down) {
			mMatrix[7] |= 1 << 3;
		} else {
			mMatrix[7] &= ~(1 << 3);
		}
		return;

	case SDLK_PERIOD:
	case SDLK_KP_PERIOD:
		if (down) {
			mMatrix[7] |= 1 << 4;
		} else {
			mMatrix[7] &= ~(1 << 4);
		}
		return;

	case SDLK_COLON:
		if (down) {
			mMatrix[6] |= 1 << 5;
		} else {
			mMatrix[6] &= ~(1 << 5);
		}
		return;

	case SDLK_QUESTION:
		if (down) {
			mMatrix[7] |= 1 << 5;
		} else {
			mMatrix[7] &= ~(1 << 5);
		}
		return;

	case SDLK_EXCLAIM:
		if (down) {
			mMatrix[3] |= 1 << 5;
		} else {
			mMatrix[3] &= ~(1 << 5);
		}
		mShift = true;
		return;

	case SDLK_SEMICOLON:
		if (down) {
			mMatrix[6] |= 1 << 5;
		} else {
			mMatrix[6] &= ~(1 << 5);
		}
		mShift = !mShift;
		break;

	case SDLK_QUOTE:
		if (down) {
			mMatrix[4] |= 1 << 2;
		} else {
			mMatrix[4] &= ~(1 << 2);
		}
		mShift = true;
		return;

	case SDLK_QUOTEDBL:
		if (down) {
			mMatrix[3] |= 1 << 4;
		} else {
			mMatrix[3] &= ~(1 << 4);
		}
		mShift = true;
		return;

	case SDLK_HASH:
		if (down) {
			mMatrix[3] |= 1 << 3;
		} else {
			mMatrix[3] &= ~(1 << 3);
		}
		mShift = true;
		return;

	case SDLK_DOLLAR:
		if (down) {
			mMatrix[3] |= 1 << 2;
		} else {
			mMatrix[3] &= ~(1 << 2);
		}
		mShift = true;
		return;

	case SDLK_PERCENT:
		if (down) {
			mMatrix[3] |= 1 << 1;
		} else {
			mMatrix[3] &= ~(1 << 1);
		}
		mShift = true;
		return;

	case SDLK_AMPERSAND:
		if (down) {
			mMatrix[4] |= 1 << 1;
		} else {
			mMatrix[4] &= ~(1 << 1);
		}
		mShift = true;
		return;

	case SDLK_LEFTPAREN:
		if (down) {
			mMatrix[4] |= 1 << 3;
		} else {
			mMatrix[4] &= ~(1 << 3);
		}
		mShift = true;
		return;

	case SDLK_RIGHTPAREN:
		if (down) {
			mMatrix[4] |= 1 << 4;
		} else {
			mMatrix[4] &= ~(1 << 4);
		}
		mShift = true;
		return;

	case SDLK_SLASH:
	case SDLK_KP_DIVIDE:
		if (down) {
			mMatrix[7] |= 1 << 5;
		} else {
			mMatrix[7] &= ~(1 << 5);
		}
		mShift = !mShift;
		return;

	case SDLK_EQUALS:
		if (down) {
			mMatrix[5] |= 1 << 4;
		} else {
			mMatrix[5] &= ~(1 << 4);
		}
		mShift = true;
		return;

	case SDLK_MINUS:
	case SDLK_KP_MINUS:
		if (down) {
			mMatrix[5] |= 1 << 3;
		} else {
			mMatrix[5] &= ~(1 << 3);
		}
		mShift = true;
		return;

	case SDLK_PLUS:
	case SDLK_KP_PLUS:
		if (down) {
			mMatrix[5] |= 1 << 5;
		} else {
			mMatrix[5] &= ~(1 << 5);
		}
		mShift = true;
		return;

	case SDLK_ASTERISK:
	case SDLK_KP_MULTIPLY:
		if (down) {
			mMatrix[4] |= 1 << 5;
		} else {
			mMatrix[4] &= ~(1 << 5);
		}
		mShift = true;
		return;

	case SDLK_CARET:
		if (down) {
			mMatrix[6] |= 1 << 3;
		} else {
			mMatrix[6] &= ~(1 << 3);
		}
		mShift = true;
		return;

	case SDLK_AT:
		if (down) {
			mMatrix[6] |= 1 << 4;
		} else {
			mMatrix[6] &= ~(1 << 4);
		}
		mShift = true;
		return;

	case SDLK_UP:
		if (down) {
			mMatrix[6] |= 1 << 0;
		} else {
			mMatrix[6] &= ~(1 << 0);
		}
		return;

	case SDLK_DOWN:
		if (down) {
			mMatrix[5] |= 1 << 0;
		} else {
			mMatrix[5] &= ~(1 << 0);
		}
		return;

	case SDLK_LEFT:
	case SDLK_BACKSPACE:
		if (down) {
			mMatrix[3] |= 1 << 0;
		} else {
			mMatrix[3] &= ~(1 << 0);
		}
		return;

	case SDLK_RIGHT:
		if (down) {
			mMatrix[4] |= 1 << 0;
		} else {
			mMatrix[4] &= ~(1 << 0);
		}
		return;

	case SDLK_RETURN:
	case SDLK_KP_ENTER:
		if (down) {
			mMatrix[7] |= 1 << 0;
		} else {
			mMatrix[7] &= ~(1 << 0);
		}
		return;

	case SDLK_SPACE:
		if (down) {
			mMatrix[2] |= 1 << 0;
		} else {
			mMatrix[2] &= ~(1 << 0);
		}
		return;
	}
}

