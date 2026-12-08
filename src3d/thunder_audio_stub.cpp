/* Temporary silent thunder audio backend for Linux XSDK CI.
 * Audio playback is disabled until an Xbox 360-compatible backend is added.
 */
#include "thunder_audio.h"

extern "C" int ThunderAudioInit(void) { return 1; }
extern "C" void ThunderAudioUpdate(float time, float flash)
{
    (void)time;
    (void)flash;
}
extern "C" void ThunderAudioShutdown(void) {}
