#pragma once
#include "canvas.hpp"

namespace mh {
// Screen sizes are determined by App::layout. Neither renderer changes game state.
void render(const App& app,Canvas top,Canvas bottom);
void renderPhone(const App& app,Ink* pixels,int stride=Layout::Width);
void badge(Canvas c,bool banner);
} // namespace mh
