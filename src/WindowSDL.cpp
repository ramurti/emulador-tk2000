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

#include "pch.h"
#include "WindowSDL.h"
#include "Video.h"
#include "Keyboard.h"
#include "KeyClick.h"
#include "media.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

static const char* FRAME_FILE = "tk2000-frame.png";

/*****************************************************************************/
// Keyboard animation: where each TK2000 key is in tk2000-frame.png, by its place in the keyboard
// matrix (row = KBOUT bit, bit = KBIN bit; see Keyboard.cpp), SHIFT and CTRL apart
constexpr int KEY_SHIFT = -1;
constexpr int KEY_CTRL = -2;
struct SKeyPos {
	int row;
	int bit;
	SDL_Rect rect;
};
static const SKeyPos KEY_POS[] = {
	{ 0, 1, { 732, 876, 56, 34 } },	// B
	{ 0, 2, { 670, 876, 56, 34 } },	// V
	{ 0, 3, { 608, 876, 56, 34 } },	// C
	{ 0, 4, { 546, 876, 56, 34 } },	// X
	{ 0, 5, { 484, 876, 56, 34 } },	// Z
	{ 1, 1, { 703, 838, 54, 32 } },	// G
	{ 1, 2, { 643, 838, 54, 32 } },	// F
	{ 1, 3, { 583, 838, 54, 32 } },	// D
	{ 1, 4, { 524, 838, 54, 32 } },	// S
	{ 1, 5, { 464, 838, 54, 32 } },	// A
	{ 2, 0, { 500, 925, 588, 58 } },	// space
	{ 2, 1, { 693, 801, 52, 30 } },	// T
	{ 2, 2, { 636, 801, 52, 30 } },	// R
	{ 2, 3, { 578, 801, 52, 30 } },	// E
	{ 2, 4, { 520, 801, 52, 30 } },	// W
	{ 2, 5, { 463, 801, 52, 30 } },	// Q
	{ 3, 0, { 1061, 838, 54, 32 } },	// left
	{ 3, 1, { 667, 766, 50, 30 } },	// 5
	{ 3, 2, { 611, 766, 50, 30 } },	// 4
	{ 3, 3, { 555, 766, 50, 30 } },	// 3
	{ 3, 4, { 499, 766, 50, 30 } },	// 2
	{ 3, 5, { 443, 766, 50, 30 } },	// 1
	{ 4, 0, { 1121, 838, 54, 32 } },	// right
	{ 4, 1, { 723, 766, 50, 30 } },	// 6
	{ 4, 2, { 778, 766, 50, 30 } },	// 7
	{ 4, 3, { 834, 766, 50, 30 } },	// 8
	{ 4, 4, { 890, 766, 50, 30 } },	// 9
	{ 4, 5, { 946, 766, 50, 30 } },	// 0
	{ 5, 0, { 1096, 801, 52, 30 } },	// down
	{ 5, 1, { 750, 801, 52, 30 } },	// Y
	{ 5, 2, { 808, 801, 52, 30 } },	// U
	{ 5, 3, { 866, 801, 52, 30 } },	// I
	{ 5, 4, { 923, 801, 52, 30 } },	// O
	{ 5, 5, { 980, 801, 52, 30 } },	// P
	{ 6, 0, { 1038, 801, 52, 30 } },	// up
	{ 6, 1, { 763, 838, 54, 32 } },	// H
	{ 6, 2, { 822, 838, 54, 32 } },	// J
	{ 6, 3, { 882, 838, 54, 32 } },	// K
	{ 6, 4, { 942, 838, 54, 32 } },	// L
	{ 6, 5, { 1001, 838, 54, 32 } },	// :
	{ 7, 0, { 1150, 799, 88, 30 } },	// return
	{ 7, 1, { 794, 876, 56, 34 } },	// N
	{ 7, 2, { 856, 876, 56, 34 } },	// M
	{ 7, 3, { 918, 876, 56, 34 } },	// <
	{ 7, 4, { 980, 876, 56, 34 } },	// >
	{ 7, 5, { 1042, 876, 56, 34 } },	// ?
	{ KEY_SHIFT, 0, { 328, 876, 150, 36 } },	// shift
	{ KEY_CTRL, 0, { 346, 838, 116, 32 } },	// ctrl
};
// A key pushed down: the cap goes down KEY_DROP pixels (its front edge goes under the key in
// front), a bit darker, and the gap that opens above it is in the shadow
constexpr int KEY_DROP = 3;
constexpr int KEY_CAP_LIGHT = 84;		// %
constexpr int KEY_GAP_LIGHT = 45;		// %


/*****************************************************************************/
void CWindowSDL::nextScanline() noexcept {
	mScanLines = mScanLines == 0 ? 25 : mScanLines == 25 ? 35 : 0;
}

/*****************************************************************************/
int CWindowSDL::getScanline() const noexcept {
	return mScanLines;
}

/*****************************************************************************/
bool CWindowSDL::getFullScreen() const noexcept {
	return mFullScreen;
}

/*****************************************************************************/
void CWindowSDL::toggleFullScreen() noexcept {
	setFullScreen(!mFullScreen);
}

/*****************************************************************************/
void CWindowSDL::setFullScreen(bool val) noexcept {
	mFullScreen = val;
	SDL_SetWindowFullscreen(mWindow, mFullScreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

/*****************************************************************************/
void CWindowSDL::setFrameMode(EFrameMode mode) noexcept {
	mFrameMode = mFrame != nullptr ? mode : EFrameMode::Off;
	mShowFrame = mFrameMode != EFrameMode::Off;
	// Monitor only: from just above the monitor to the TK2000 label, before the keys
	// (tk2000-frame.png coordinates, limited to the picture)
	mFrameView = { 0, 0, mFrameW, mFrameH };
	if (mFrameMode == EFrameMode::Monitor) {
		SDL_Rect monitor{ 240, 20, 1120, 746 };
		SDL_IntersectRect(&monitor, &mFrameView, &mFrameView);
	}
	int w = mShowFrame ? mFrameView.w : VIDEOWIDTH * 2;
	int h = mShowFrame ? mFrameView.h : VIDEOHEIGHT * 2;
	// Render at a fixed logical resolution, SDL scales it to the window size keeping the aspect ratio
	SDL_RenderSetLogicalSize(mRenderer, w, h);
	// Smooth scaling for the screen inside the frame, sharp pixels otherwise
	SDL_SetTextureScaleMode(mTarget, mShowFrame ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
	if (!mFullScreen) {
		// Default window size: 1200 wide with frame, 3x without, limited to the usable display area
		int winW = mShowFrame ? 1200 : VIDEOWIDTH * 3;
		int winH = winW * h / w;
		SDL_Rect usable;
		if (SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(mWindow), &usable) == 0 && winH > usable.h * 9 / 10) {
			winH = usable.h * 9 / 10;
			winW = winH * w / h;
		}
		SDL_SetWindowSize(mWindow, winW, winH);
		// Centered, so a taller window does not go below the screen
		int display = SDL_GetWindowDisplayIndex(mWindow);
		SDL_SetWindowPosition(mWindow, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
	}
}

/*****************************************************************************/
EFrameMode CWindowSDL::getFrameMode() const noexcept {
	return mFrameMode;
}

/*****************************************************************************/
void CWindowSDL::nextFrameMode() noexcept {
	switch (mFrameMode) {
	case EFrameMode::Full:		setFrameMode(EFrameMode::Monitor); break;
	case EFrameMode::Monitor:	setFrameMode(EFrameMode::Off); break;
	case EFrameMode::Off:		setFrameMode(EFrameMode::Full); break;
	}
}

/*****************************************************************************/
void CWindowSDL::loadFrame() {
	// Look next to the executable first, then in the res directory (running from the repository root)
	std::string paths[2];
	char* base = SDL_GetBasePath();
	if (base) {
		paths[0] = std::string(base) + FRAME_FILE;
		SDL_free(base);
	}
	paths[1] = std::string("res/") + FRAME_FILE;
	for (auto& path : paths) {
		int w, h, n;
		byte* data = path.empty() ? nullptr : stbi_load(path.c_str(), &w, &h, &n, 4);
		if (!data) {
			continue;
		}
		// Glass area = bounding box of the transparent pixels
		int x0 = w, y0 = h, x1 = -1, y1 = -1;
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				if (data[(y * w + x) * 4 + 3] < 128) {
					x0 = std::min(x0, x); x1 = std::max(x1, x);
					y0 = std::min(y0, y); y1 = std::max(y1, y);
				}
			}
		}
		SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormatFrom(data, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
		if (surface && x1 >= 0) {
			mFrame = SDL_CreateTextureFromSurface(mRenderer, surface);
			SDL_SetTextureBlendMode(mFrame, SDL_BLENDMODE_BLEND);
			SDL_SetTextureScaleMode(mFrame, SDL_ScaleModeLinear);
			mFrameW = w;
			mFrameH = h;
			mGlassRect = { x0, y0, x1 - x0 + 1, y1 - y0 + 1 };
			makeKeysDown(data, w, h);
		}
		SDL_FreeSurface(surface);
		stbi_image_free(data);
		if (mFrame) {
			return;
		}
	}
}

/*****************************************************************************/
// The frame picture with every key pushed down, transparent elsewhere; the edge of each key fades
// into the picture around it (rounded corners, a small blur), so no outline shows
void CWindowSDL::makeKeysDown(const uint8_t* rgba, int w, int h) {
	std::vector<byte> out((size_t)w * h * 4, 0);
	for (const auto& k : KEY_POS) {
		const SDL_Rect& r = k.rect;
		if (r.x < 0 || r.y < 0 || r.x + r.w > w || r.y + r.h > h) {
			continue;
		}
		// Mask: a rounded rectangle 2 pixels in from the sides, 1 from top and bottom, blurred
		std::vector<float> mask((size_t)r.w * r.h, 0.0f), tmp(mask.size());
		const float rad = 4.0f, mx0 = 2, my0 = 1, mx1 = r.w - 3.0f, my1 = r.h - 2.0f;
		for (int y = 0; y < r.h; y++) {
			for (int x = 0; x < r.w; x++) {
				const float cx = std::clamp((float)x, mx0 + rad, mx1 - rad);
				const float cy = std::clamp((float)y, my0 + rad, my1 - rad);
				const bool in = x >= mx0 && x <= mx1 && y >= my0 && y <= my1 &&
					(x - cx) * (x - cx) + (y - cy) * (y - cy) <= rad * rad;
				mask[y * r.w + x] = in ? 1.0f : 0.0f;
			}
		}
		float g[9], gsum = 0;				// Gaussian, sigma 1.5, normalized
		for (int i = -4; i <= 4; i++) {
			gsum += g[i + 4] = std::exp(-(float)(i * i) / (2 * 1.5f * 1.5f));
		}
		for (auto& v : g) {
			v /= gsum;
		}
		for (int pass = 0; pass < 2; pass++) {		// separable Gaussian, sigma 1.5: rows, then columns
			for (int y = 0; y < r.h; y++) {
				for (int x = 0; x < r.w; x++) {
					float sum = 0;
					for (int i = -4; i <= 4; i++) {
						const int xx = pass == 0 ? std::clamp(x + i, 0, r.w - 1) : x;
						const int yy = pass == 1 ? std::clamp(y + i, 0, r.h - 1) : y;
						sum += g[i + 4] * mask[yy * r.w + xx];
					}
					tmp[y * r.w + x] = sum;
				}
			}
			mask.swap(tmp);
		}
		for (int y = 0; y < r.h; y++) {
			for (int x = 0; x < r.w; x++) {
				const bool cap = y >= KEY_DROP;
				const int sy = r.y + (cap ? y - KEY_DROP : y);
				const int light = cap ? KEY_CAP_LIGHT : KEY_GAP_LIGHT;
				const byte* src = rgba + ((size_t)sy * w + r.x + x) * 4;
				byte* dst = out.data() + ((size_t)(r.y + y) * w + r.x + x) * 4;
				for (int c = 0; c < 3; c++) {
					dst[c] = (byte)(src[c] * light / 100);
				}
				dst[3] = (byte)std::clamp(std::lround(mask[y * r.w + x] * 255.0f), 0L, 255L);
			}
		}
	}
	SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormatFrom(out.data(), w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
	if (surface) {
		mKeysDown = SDL_CreateTextureFromSurface(mRenderer, surface);
		SDL_SetTextureBlendMode(mKeysDown, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(mKeysDown, SDL_ScaleModeLinear);
		SDL_FreeSurface(surface);
	}
}

/*****************************************************************************/
// Over the frame picture, the keys the emulated keyboard has down
void CWindowSDL::renderKeysDown() {
	if (!mKeyAnim || !mKeysDown || !mKeyboard || mFrameMode != EFrameMode::Full) {
		return;
	}
	byte matrix[8];
	bool ctrl, shift;
	mKeyboard->getKeysDown(matrix, ctrl, shift);
	for (const auto& k : KEY_POS) {
		const bool down = k.row == KEY_SHIFT ? shift : k.row == KEY_CTRL ? ctrl : (matrix[k.row] & (1 << k.bit)) != 0;
		if (down) {
			SDL_Rect dst{ k.rect.x - mFrameView.x, k.rect.y - mFrameView.y, k.rect.w, k.rect.h };
			SDL_RenderCopy(mRenderer, mKeysDown, &k.rect, &dst);
		}
	}
}

/*****************************************************************************/
void CWindowSDL::setKeyboard(const CKeyboard* keyboard) noexcept {
	mKeyboard = keyboard;
}

/*****************************************************************************/
bool CWindowSDL::getKeyAnim() const noexcept {
	return mKeyAnim;
}

/*****************************************************************************/
void CWindowSDL::toggleKeyAnim() noexcept {
	mKeyAnim = !mKeyAnim;
	CKeyClick::setEnabled(mKeyAnim);
}

/*****************************************************************************/
CWindowSDL::CWindowSDL(CVideo& video) :
	mVideo(video)
{
	mWindow = SDL_CreateWindow("TK2000 Emulator", SDL_WINDOWPOS_UNDEFINED,
		SDL_WINDOWPOS_UNDEFINED, VIDEOWIDTH * 3, VIDEOHEIGHT * 3,
		SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);

	if (!mWindow) {
		std::string error{ "Window could not be created! SDL Error: " };
		error.append(SDL_GetError());
		throw std::runtime_error(error);
	}
	SDL_Surface* sIcon{};
	sIcon = SDL_LoadBMP_RW(SDL_RWFromConstMem(iconBMP, sizeof(iconBMP)), true);
	if (sIcon) {
		SDL_SetColorKey(sIcon, SDL_TRUE, SDL_MapRGB(sIcon->format, 255, 0, 255));
		SDL_SetWindowIcon(mWindow, sIcon);
		SDL_FreeSurface(sIcon);
	}

	mRenderer = SDL_CreateRenderer(mWindow, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!mRenderer) {
		std::string error{ "Error creating renderer! SDL Error: " };
		error.append(SDL_GetError());
		throw std::runtime_error(error);
	}
	mTarget = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
		VIDEOWIDTH * 2, VIDEOHEIGHT * 2);
	if (!mTarget) {
		std::string error{ "Error creating target texture! SDL Error: " };
		error.append(SDL_GetError());
		throw std::runtime_error(error);
	}
	mScreen = SDL_CreateTexture(mRenderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING,
		VIDEOWIDTH, VIDEOHEIGHT * 2);
	if (!mScreen) {
		std::string error{ "Error creating screen texture! SDL Error: " };
		error.append(SDL_GetError());
		throw std::runtime_error(error);
	}
	SDL_Surface* surface = SDL_LoadBMP_RW(SDL_RWFromConstMem(cpuBMP, sizeof(cpuBMP)), true);
	SDL_SetColorKey(surface, SDL_TRUE, SDL_MapRGB(surface->format, 0, 0, 0));
	mCpuIcon = SDL_CreateTextureFromSurface(mRenderer, surface);
	SDL_FreeSurface(surface);
	surface = SDL_LoadBMP_RW(SDL_RWFromConstMem(tapeBMP, sizeof(tapeBMP)), true);
	SDL_SetColorKey(surface, SDL_TRUE, SDL_MapRGB(surface->format, 0, 0, 0));
	mTapeIcon = SDL_CreateTextureFromSurface(mRenderer, surface);
	SDL_FreeSurface(surface);
	// Optional frame picture; without it, only the screen is shown
	loadFrame();
	setFrameMode(EFrameMode::Full);
}

/*****************************************************************************/
CWindowSDL::~CWindowSDL() {
	for (auto& pad : mPads) {
		SDL_GameControllerClose(pad.second);
	}
	SDL_DestroyTexture(mCpuIcon);
	SDL_DestroyTexture(mTapeIcon);
	SDL_DestroyTexture(mFrame);
	SDL_DestroyTexture(mKeysDown);
	SDL_DestroyTexture(mTarget);
	SDL_DestroyTexture(mScreen);
	SDL_DestroyRenderer(mRenderer);		//Free resources and close SDL
	SDL_DestroyWindow(mWindow);			//Destroy window
}

/*****************************************************************************/
void CWindowSDL::render(bool cpuState, bool tapeState) {
	// Compose the emulated screen, icons and menu at native size
	SDL_SetRenderTarget(mRenderer, mTarget);
	SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(mRenderer);
	char* fb = (char*)mVideo.getFrameBuffer();
	char* ptr;
	int pitch;
	SDL_LockTexture(mScreen, nullptr, (void **)&ptr, &pitch);
	memset(ptr, 0, VIDEOHEIGHT * 2 * pitch);
	for (int i = 0; i < VIDEOHEIGHT; i++) {
		memcpy(ptr, fb, pitch);
		ptr += pitch;
		if (mScanLines) {
			// Light TV scan lines: the second row of each line 25% or 35% darker
			const int keep = 100 - mScanLines;
			for (int j = 0; j < pitch; j++) {
				ptr[j] = (char)((byte)fb[j] * keep / 100);
			}
		} else {
			memcpy(ptr, fb, pitch);
		}
		ptr += pitch;
		fb += pitch;
	}
	SDL_UnlockTexture(mScreen);
	if (mMenu) {
		SDL_SetTextureBlendMode(mScreen, SDL_BLENDMODE_BLEND);
		SDL_SetTextureColorMod(mScreen, 100, 100, 100);
	} else {
		SDL_SetTextureBlendMode(mScreen, SDL_BLENDMODE_NONE);
		SDL_SetTextureColorMod(mScreen, 255, 255, 255);
	}
	SDL_RenderCopy(mRenderer, mScreen, NULL, NULL);

	// Render states
	SDL_SetTextureBlendMode(mCpuIcon, SDL_BLENDMODE_BLEND);
	if (cpuState) {
		SDL_SetTextureColorMod(mCpuIcon, 0, 160, 0);
	} else {
		SDL_SetTextureColorMod(mCpuIcon, 160, 0, 0);
	}
	SDL_SetTextureAlphaMod(mCpuIcon, 128);

	SDL_SetTextureBlendMode(mTapeIcon, SDL_BLENDMODE_BLEND);
	if (tapeState) {
		SDL_SetTextureColorMod(mTapeIcon, 0, 160, 0);
	} else {
		SDL_SetTextureColorMod(mTapeIcon, 160, 0, 0);
	}
	SDL_SetTextureAlphaMod(mTapeIcon, 128);

	SDL_Rect r{VIDEOWIDTH * 2 - 32, VIDEOHEIGHT * 2 - 16, 16, 16};
	SDL_RenderCopy(mRenderer, mCpuIcon, nullptr, &r);
	r.x += 16;
	SDL_RenderCopy(mRenderer, mTapeIcon, nullptr, &r);

	// Render menu if active
	if (mMenu) {
		mMenu->render();
	}

	// Scale the composed screen to the window, inside the monitor glass when the frame is shown
	SDL_SetRenderTarget(mRenderer, nullptr);
	SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(mRenderer);			// Clear letterbox borders
	if (mShowFrame) {
		// Dark CRT glass, picture with some overscan margin, frame on top hides the glass corners.
		// The picture is added to the glass color, so its black is exactly the glass color.
		// (in the shown part of the frame picture)
		SDL_Rect glass{ mGlassRect.x - mFrameView.x, mGlassRect.y - mFrameView.y, mGlassRect.w, mGlassRect.h };
		SDL_SetRenderDrawColor(mRenderer, 16, 20, 18, SDL_ALPHA_OPAQUE);
		SDL_RenderFillRect(mRenderer, &glass);
		SDL_Rect pic{ glass.x + glass.w * 6 / 100, glass.y + glass.h * 7 / 100,
			glass.w * 88 / 100, glass.h * 86 / 100 };
		SDL_SetTextureBlendMode(mTarget, SDL_BLENDMODE_ADD);
		SDL_RenderCopy(mRenderer, mTarget, nullptr, &pic);
		SDL_RenderCopy(mRenderer, mFrame, &mFrameView, nullptr);
		renderKeysDown();
	} else {
		SDL_SetTextureBlendMode(mTarget, SDL_BLENDMODE_NONE);
		SDL_RenderCopy(mRenderer, mTarget, nullptr, nullptr);
	}
	// Present the screen
	SDL_RenderPresent(mRenderer);
}

/*****************************************************************************/
bool CWindowSDL::loop() {
	//Event handler
	SDL_Event e;
	bool processed = false;

	//Handle events on queue
	while (SDL_PollEvent(&e) != 0) {
		switch (e.type) {
		case SDL_QUIT:
			return true;

		case SDL_KEYDOWN:
			switch (e.key.keysym.sym) {
			case SDLK_UP:
				if (mMenu) {
					processed = true;
					mMenu->up();
				}
				break;

			case SDLK_DOWN:
				if (mMenu) {
					processed = true;
					mMenu->down();
				}
				break;

			case SDLK_RETURN:
			case SDLK_KP_ENTER:
				if (mMenu) {
					processed = true;
					mMenuSel = mMenu->getSelected();
				}
				break;

			case SDLK_F7:
				nextScanline();
				processed = true;
				break;

			case SDLK_F8:
				toggleFullScreen();
				processed = true;
				break;

			case SDLK_F9:
				nextFrameMode();
				processed = true;
				break;

			case SDLK_F10:
				toggleKeyAnim();
				processed = true;
				break;

			}
			if (!processed) {
				// Notify all observers
				notify(e.key);
			}
			break;

		case SDL_KEYUP:
			// Notify all observers
			notify(e.key);
			break;

		case SDL_CONTROLLERDEVICEADDED:
		case SDL_CONTROLLERDEVICEREMOVED:
		case SDL_CONTROLLERBUTTONDOWN:
		case SDL_CONTROLLERBUTTONUP:
		case SDL_CONTROLLERAXISMOTION:
			padEvent(e);
			break;

		}
	}
	return false;
}

/*****************************************************************************/
// A key press made by the gamepad: queued like a real one, so the menu, the F keys and the
// emulated keyboard handle it the same way
void CWindowSDL::sendKey(SDL_Keycode key, bool down) {
	SDL_Event k{};
	k.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	k.key.state = down ? SDL_PRESSED : SDL_RELEASED;
	k.key.keysym.sym = key;
	k.key.keysym.scancode = SDL_GetScancodeFromKey(key);
	k.key.windowID = SDL_GetWindowID(mWindow);
	SDL_PushEvent(&k);
}

/*****************************************************************************/
// Gamepad: d-pad or left stick = arrows; A, B, X, Y and the shoulder buttons = SPACE (fire);
// START = RETURN; BACK (SELECT, -) = F2 (the menu). In the menu, A = ENTER and B = ESC.
void CWindowSDL::padEvent(const SDL_Event& e) {
	switch (e.type) {
	case SDL_CONTROLLERDEVICEADDED:
		if (SDL_GameController* pad = SDL_GameControllerOpen(e.cdevice.which)) {
			mPads[SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))] = pad;
		}
		break;

	case SDL_CONTROLLERDEVICEREMOVED: {
		auto it = mPads.find(e.cdevice.which);
		if (it != mPads.end()) {
			SDL_GameControllerClose(it->second);
			mPads.erase(it);
		}
		break;
	}

	case SDL_CONTROLLERBUTTONDOWN:
	case SDL_CONTROLLERBUTTONUP: {
		const int b = e.cbutton.button;
		if (b < 0 || b >= SDL_CONTROLLER_BUTTON_MAX) {
			break;
		}
		if (e.type == SDL_CONTROLLERBUTTONUP) {
			if (mPadKey[b]) {
				sendKey(mPadKey[b], false);
				mPadKey[b] = 0;
			}
			break;
		}
		SDL_Keycode key = 0;
		switch (b) {
		case SDL_CONTROLLER_BUTTON_DPAD_LEFT:	key = SDLK_LEFT; break;
		case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:	key = SDLK_RIGHT; break;
		case SDL_CONTROLLER_BUTTON_DPAD_UP:		key = SDLK_UP; break;
		case SDL_CONTROLLER_BUTTON_DPAD_DOWN:	key = SDLK_DOWN; break;
		case SDL_CONTROLLER_BUTTON_START:		key = SDLK_RETURN; break;
		case SDL_CONTROLLER_BUTTON_BACK:		key = SDLK_F2; break;
		case SDL_CONTROLLER_BUTTON_A:			key = mMenu ? SDLK_RETURN : SDLK_SPACE; break;
		case SDL_CONTROLLER_BUTTON_B:			key = mMenu ? SDLK_ESCAPE : SDLK_SPACE; break;
		case SDL_CONTROLLER_BUTTON_X:
		case SDL_CONTROLLER_BUTTON_Y:
		case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
		case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: key = SDLK_SPACE; break;
		}
		if (key) {
			mPadKey[b] = key;
			sendKey(key, true);
		}
		break;
	}

	case SDL_CONTROLLERAXISMOTION: {
		// the left stick as arrows, with some slack so it doesn't flicker at the edge
		const int axis = e.caxis.axis;
		if (axis != SDL_CONTROLLER_AXIS_LEFTX && axis != SDL_CONTROLLER_AXIS_LEFTY) {
			break;
		}
		const int v = e.caxis.value;
		const int neg = axis == SDL_CONTROLLER_AXIS_LEFTX ? 1 : 4;		// left or up
		const int pos = neg * 2;										// right or down
		const SDL_Keycode kneg = axis == SDL_CONTROLLER_AXIS_LEFTX ? SDLK_LEFT : SDLK_UP;
		const SDL_Keycode kpos = axis == SDL_CONTROLLER_AXIS_LEFTX ? SDLK_RIGHT : SDLK_DOWN;
		const int on = 16000, off = 8000;
		const bool wantNeg = (mStick & neg) ? v < -off : v < -on;
		const bool wantPos = (mStick & pos) ? v > off : v > on;
		if (wantNeg != bool(mStick & neg)) {
			mStick ^= neg;
			sendKey(kneg, wantNeg);
		}
		if (wantPos != bool(mStick & pos)) {
			mStick ^= pos;
			sendKey(kpos, wantPos);
		}
		break;
	}
	}
}

/*****************************************************************************/
SDL_Window* CWindowSDL::getWindow() const {
	return mWindow;
}

/*****************************************************************************/
SDL_Renderer* CWindowSDL::getRenderer() const {
	return mRenderer;
}

/*****************************************************************************/
CMenu* CWindowSDL::getMenu() const {
	return mMenu;
}

/*****************************************************************************/
void CWindowSDL::setMenu(CMenu* menu) {
	mMenu = menu;
	mMenuSel = -1;
}

/*****************************************************************************/
int CWindowSDL::getMenuSel() const {
	return mMenuSel;
}