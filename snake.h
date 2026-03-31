#ifndef SNAKE_H
#define SNAKE_H

#include <stdbool.h>

#define MAX_LENGTH 100
#define GRID_WIDTH 30
#define GRID_HEIGHT 20
#define CELL_SIZE 24

typedef struct {
    int x;
    int y;
} Cell;

typedef enum {
    DIR_UP = 0,
    DIR_RIGHT,
    DIR_DOWN,
    DIR_LEFT
} Direction;

typedef struct {
    Cell body[MAX_LENGTH];
    int length;
    Direction direction;
    Direction nextDirection;
} Snake;

typedef struct {
    Cell position;
} Food;

typedef struct {
    Snake snake;
    Food food;
    int score;
    bool gameOver;
    float tickDuration;
    float tickAccumulator;
} GameState;

void GameInit(GameState *game);
void GameHandleInput(GameState *game);
void GameUpdate(GameState *game);
void GameDraw(const GameState *game);
void GameReset(GameState *game);

int GetWindowWidthPx(void);
int GetWindowHeightPx(void);

#endif
