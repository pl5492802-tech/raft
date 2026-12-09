/*
 * Backend de audio temporariamente silencioso para o toolchain XSDK-GCC.
 *
 * O pacote original usava XAudio2 (xaudio2.h), mas esse header nao existe
 * no sysroot usado pelo workflow atual. Mantemos a API para nao alterar
 * gameplay/main.c; os efeitos de trovao ficam desativados ate integrar
 * um backend de audio disponivel no XSDK.
 */
#include "thunder_audio.h"

static float s_volume = 1.0f;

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
    s_volume = volume;
    (void)s_volume;
}

extern "C" void ThunderAudioShutdown(void)
{
}
