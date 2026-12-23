#pragma once
#include "core/input.h"

namespace game {

// GameInfo::pad: the title sees no button while a film plays, nor after it until they are let go
void FilmPad(int port, input::Pad& pad);

// the boot's logos and legal screen never start; set before the title runs
extern bool g_skip_intros;

}  // namespace game
