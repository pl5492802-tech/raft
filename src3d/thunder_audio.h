#ifndef THUNDER_AUDIO_H
#define THUNDER_AUDIO_H
#ifdef __cplusplus
extern "C" {
#endif
int ThunderAudioInit(void);
void ThunderAudioUpdate(float time, float flash);
void ThunderAudioSetVolume(float volume);
void ThunderAudioShutdown(void);
#ifdef __cplusplus
}
#endif
#endif
