#ifndef SNAKE_H
#define SNAKE_H

#include <stdbool.h>

#include "raylib.h"

#define MAX_LENGTH 120
#define GRID_WIDTH 30
#define GRID_HEIGHT 20
#define CELL_SIZE 28
#define MAX_SAVED_PLAYERS 24
#define MAX_NAME_LENGTH 31
#define MAX_OBSTACLES 72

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

typedef enum {
    MODE_SOLO = 0,
    MODE_PVP,
    MODE_PVAI,
    MODE_COUNT
} GameMode;

typedef enum {
    AI_EASY = 0,
    AI_NORMAL,
    AI_HARD,
    AI_COUNT
} AIDifficulty;

typedef enum {
    SCREEN_MENU = 0,
    SCREEN_PLAYER_SETUP,
    SCREEN_PLAYING,
    SCREEN_PAUSED,
    SCREEN_GAME_OVER
} ScreenState;

typedef struct {
    Cell body[MAX_LENGTH];
    int length;
    Direction direction;
    Direction nextDirection;
    bool alive;
    int score;
    char name[MAX_NAME_LENGTH + 1];
    Color bodyTint;
    Color headTint;
} SnakeEntity;

typedef struct {
    Cell position;
    bool active;
    float pulseTime;
} Food;

typedef struct {
    int count;
    char names[MAX_SAVED_PLAYERS][MAX_NAME_LENGTH + 1];
} PlayerStore;

typedef struct {
    GameMode mode;
    AIDifficulty aiDifficulty;
    bool advancedMapEnabled;
    int level;
    int previousLevel;
    float tickDuration;
    float tickAccumulator;
    float levelBannerTimer;
    float elapsedSeconds;
    int winnerIndex;
    bool finished;
    int snakeCount;
    int obstacleCount;
    Cell obstacles[MAX_OBSTACLES];
    SnakeEntity snakes[2];
    Food food;
} MatchState;

typedef struct {
    ScreenState screen;
    GameMode selectedMode;
    AIDifficulty selectedAIDifficulty;
    bool advancedMapEnabled;
    int menuIndex;
    int activeSetupPlayer;
    int selectedNameIndex[2];
    bool enteringName;
    char nameInput[MAX_NAME_LENGTH + 1];
    int nameInputLength;
    char statusMessage[96];
    float statusMessageTimer;
    float uiTime;
    bool requestExit;

    MatchState match;
    PlayerStore players;

    Texture2D snakeTexture;
    Texture2D headTexture;
    Texture2D foodTexture;
    bool texturesReady;
    bool externalSkinLoaded;
} GameState;

void GameInit(GameState *game);
void GameShutdown(GameState *game);
void GameHandleInput(GameState *game);
void GameUpdate(GameState *game);
void GameDraw(const GameState *game);

int GetWindowWidthPx(void);
int GetWindowHeightPx(void);

#endif
