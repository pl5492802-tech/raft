#ifndef RAFT_GAMEPLAY_H
#define RAFT_GAMEPLAY_H
#include <stdbool.h>
#include <stdint.h>
#include "math3d.h"
#define GAME_PICKUP_COUNT 12

typedef enum { RESOURCE_WOOD=0, RESOURCE_PLASTIC=1, RESOURCE_LEAF=2 } ResourceType;
typedef enum { PICKUP_CRATE=0, PICKUP_BARREL=1, PICKUP_PLANKS=2, PICKUP_JERRYCAN=3, PICKUP_LEAF_BUNDLE=4 } PickupVisual;
typedef struct { Vec3 position; ResourceType type; PickupVisual visual; bool active; } Pickup;
typedef struct {
    Pickup pickups[GAME_PICKUP_COUNT];
    uint32_t wood, plastic, leaves;
    float hunger, thirst, health;
    float survival_clock;
    float status_clock;
} GameState;

void GameInit(GameState *game);
void GameUpdate(GameState *game, float dt);
int GameTryCollect(GameState *game, Vec3 player_position, float reach);
bool GameEat(GameState *game);
bool GameDrink(GameState *game);
bool GameIsAlive(const GameState *game);
#endif
