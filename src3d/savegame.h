#ifndef RAFT_SAVEGAME_H
#define RAFT_SAVEGAME_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "gameplay.h"

/* Tudo que precisa sobreviver entre sessões. */
typedef struct {
    GameState game;
    float world_time;               /* relógio do mar/tempestade */
    float cam_x, cam_z, cam_yaw, cam_pitch;
    float vol_master, vol_music, vol_sfx;
    bool invert_y, invert_x;
} SaveData;

enum { SAVE_MAX_BYTES = 512 };

/* Serialização portável (big-endian, campo a campo, com CRC32). Retorna o tamanho ou 0. */
size_t SaveSerialize(const SaveData *s, uint8_t *out, size_t cap);
/* Valida magic, versão, tamanho, CRC e faixas de valores. */
bool SaveDeserialize(const uint8_t *in, size_t len, SaveData *s);

/* Armazenamento (savefile_xbox.c): grava/lê o arquivo de save no console. */
bool SaveStorageWrite(const uint8_t *data, size_t len);
bool SaveStorageRead(uint8_t *out, size_t cap, size_t *len);
bool SaveStorageExists(void);

bool SaveGameToDisk(const SaveData *s);
bool SaveGameFromDisk(SaveData *s);
#endif
