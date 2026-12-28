#pragma once
#include <stdint.h>

namespace mh {
struct Art { const uint32_t* pixels; int w,h; };
extern const Art seas[9], actors[16], faces[3], icons[12];
extern const Art harbors[3], treasures[18];
} // namespace mh
