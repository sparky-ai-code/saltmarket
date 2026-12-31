// All sound is synthesised at start-up. Nothing is loaded from disk.
#pragma once
#include "core.h"

enum class Snd : uint8_t { Beep, Coins, Card, Bell, PickUp, Drop, Place, Take, Tear, Trash, LevelUp, Click, Error, Horn, Sweep, Switch, Build, Step, StepOut, Gull, Notify, COUNT };
namespace audio {
void init();
void shutdown();
void suspend();  // the app left the screen: silence
void resume();
void play(Snd s, float volume = 1, float pan = 0, float pitch = 1);
void setMix(float master, float music, float effects);
void ambience(float outdoors, float engine);  // 0..1 each
}
