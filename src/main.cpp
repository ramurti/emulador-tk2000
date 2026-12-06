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
#include "Machine.h"

/*****************************************************************************/
int main(int argc, char* argv[]) {


	// Initialize log
	SDL_LogSetAllPriority(SDL_LOG_PRIORITY_WARN);

	//Initialize SDL
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL could not initialize! SDL Error: %s\n", SDL_GetError());
		return EXIT_FAILURE;
	}
	//Set texture filtering to linear
	if (!SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0")) {	// 0 = Nearest pixel sampling
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Warning: SDL_HINT_RENDER_SCALE_QUALITY error!");
	}

	auto theMachine = std::make_unique<CMachine>();

	if (argc == 2) {
		// A disk image (.dsk, .do, .po, .nib) or a tape (.ct2)
		std::string ext = std::filesystem::path(argv[1]).extension().string();
		std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
		const bool disk = ext == ".dsk" || ext == ".do" || ext == ".po" || ext == ".nib";
		if (!(disk ? theMachine->setDiskFile(argv[1]) : theMachine->setTapeFile(argv[1]))) {
			char temp[200];
			sprintf(temp, "Error inserting %s %s file\n", argv[1], disk ? "disk" : "tape");
			SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "ERROR", temp, nullptr);
		}
	}
	theMachine->loop();
	theMachine.reset();		// the window's textures and renderer go before SDL is shut down
	SDL_Quit();
	return EXIT_SUCCESS;
}
