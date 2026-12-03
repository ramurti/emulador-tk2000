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

#include <atomic>
#include <cstdint>
#include "KeyClickData.h"

/*************************************************************************************************/
// The sound of the keyboard animation: a knock when a TK2000 key goes down and a softer one when
// it comes back up (sounds from tools/mkkeyclick.py), mixed into the emulated speaker's sound.
// Keys change in the window thread (real keys) and in the CPU thread (typed text); the sounds
// are mixed in the CPU thread, so the changes are only counted here.
class CKeyClick final {
public:
	static void setEnabled(bool on) noexcept { sEnabled = on; }
	static bool getEnabled() noexcept { return sEnabled; }

	// A key went down or up; big = SPACE, RETURN, SHIFT, CTRL (a deeper sound)
	static void keyChange(bool down, bool big) noexcept {
		if (sEnabled) {
			sPending[(down ? 0 : 1) + (big ? 2 : 0)]++;
		}
	}

	// Add the sounds started since the last call (and the ones still playing) to the samples
	static void mix(int16_t* buf, unsigned count) noexcept {
		static SVoice voices[MAX_VOICES]{};
		static unsigned variant = 0;
		for (int type = 0; type < 4; type++) {
			for (int n = sPending[type].exchange(0); n > 0; n--) {
				const bool down = (type & 1) == 0, big = type >= 2;
				const SKeyClickSound& s = big ? (down ? kClickBigPress : kClickBigRelease) :
					(down ? kClickPress[variant % 4] : kClickRelease[variant % 4]);
				variant = variant * 5 + 3;		// next variant, not in a fixed order
				for (auto& v : voices) {
					if (!v.sound) {
						v.sound = &s;
						v.pos = 0;
						break;
					}
				}
			}
		}
		for (auto& v : voices) {
			if (!sEnabled) {
				v.sound = nullptr;		// turned off: stop what is playing
			}
			if (!v.sound) {
				continue;
			}
			for (unsigned i = 0; i < count && v.pos < v.sound->count; i++) {
				const int s = buf[i] + v.sound->data[v.pos++];
				buf[i] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
			}
			if (v.pos >= v.sound->count) {
				v.sound = nullptr;
			}
		}
	}

private:
	static constexpr int MAX_VOICES = 8;
	struct SVoice {
		const SKeyClickSound* sound;
		unsigned pos;
	};
	static inline std::atomic<bool> sEnabled{ false };
	static inline std::atomic<int> sPending[4]{};	// press, release, big press, big release
};
