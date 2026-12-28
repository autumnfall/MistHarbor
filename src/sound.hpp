#pragma once
#include <stdint.h>
namespace mh {
// The shared bank is signed 16-bit mono PCM. Runtime state never enters a save.
enum AudioOption : int { Music=1,Effects=2 };
enum Cue : int { Theme,Click,Cannon,Deflect,Impact,Cash,Fanfare,Clips };
constexpr int SampleRate=16000;
struct Clip { const int16_t *samples; int length; };
extern const Clip sounds[Clips];
} // namespace mh
