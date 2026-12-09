/*
 * Backend silencioso para a compilacao XSDK do Xbox 360.
 * Mantem a API chamada por main.c sem depender de XAudio2.
 * Os efeitos sonoros de trovao ficam desativados nesta build.
 */
#include "thunder_audio.h"

static float g_thunder_volume = 1.0f;

extern "C" int ThunderAudioInit(void)
{
    return 1;
}

extern "C" void ThunderAudioUpdate(float time, float flash)
{
    (void)time;
    (void)flash;
}

extern "C" void ThunderAudioSetVolume(float volume)
{
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    g_thunder_volume = volume;
    (void)g_thunder_volume;
}

extern "C" void ThunderAudioShutdown(void)
{
}
