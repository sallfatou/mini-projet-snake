#include "snake.h"

#include <stdlib.h>
#include <time.h>

#include "raylib.h"

static bool IsOpposite(Direction a, Direction b) {
    return ((a == DIR_UP && b == DIR_DOWN) ||
            (a == DIR_DOWN && b == DIR_UP) ||
            (a == DIR_LEFT && b == DIR_RIGHT) ||
            (a == DIR_RIGHT && b == DIR_LEFT));
}

static bool IsCellOnSnake(const Snake *snake, Cell cell, bool includeHead) {
    int start = includeHead ? 0 : 1;
    for (int i = start; i < snake->length; ++i) {
        if (snake->body[i].x == cell.x && snake->body[i].y == cell.y) {
            return true;
        }
    }
    return false;
}

static Cell RandomFreeCell(const Snake *snake) {
    Cell cell = {0, 0};
    bool valid = false;

    while (!valid) {
        cell.x = GetRandomValue(0, GRID_WIDTH - 1);
        cell.y = GetRandomValue(0, GRID_HEIGHT - 1);
        valid = !IsCellOnSnake(snake, cell, true);
    }

    return cell;
}

static Cell NextHeadPosition(const Snake *snake) {
    Cell head = snake->body[0];

    if (snake->direction == DIR_UP) {
        head.y -= 1;
    } else if (snake->direction == DIR_RIGHT) {
        head.x += 1;
    } else if (snake->direction == DIR_DOWN) {
        head.y += 1;
    } else {
        head.x -= 1;
    }

    return head;
}

int GetWindowWidthPx(void) {
    return GRID_WIDTH * CELL_SIZE;
}

int GetWindowHeightPx(void) {
    return GRID_HEIGHT * CELL_SIZE;
}

void GameReset(GameState *game) {
    game->snake.length = 3;
    game->snake.body[0] = (Cell){GRID_WIDTH / 2, GRID_HEIGHT / 2};
    game->snake.body[1] = (Cell){(GRID_WIDTH / 2) - 1, GRID_HEIGHT / 2};
    game->snake.body[2] = (Cell){(GRID_WIDTH / 2) - 2, GRID_HEIGHT / 2};
    game->snake.direction = DIR_RIGHT;
    game->snake.nextDirection = DIR_RIGHT;

    game->food.position = RandomFreeCell(&game->snake);
    game->score = 0;
    game->gameOver = false;
    game->tickDuration = 0.18f;
    game->tickAccumulator = 0.0f;
}

void GameInit(GameState *game) {
    SetRandomSeed((unsigned int)time(NULL));
    GameReset(game);
}

void GameHandleInput(GameState *game) {
    Direction requested = game->snake.nextDirection;

    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        requested = DIR_UP;
    } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        requested = DIR_RIGHT;
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        requested = DIR_DOWN;
    } else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        requested = DIR_LEFT;
    }

    if (!IsOpposite(game->snake.direction, requested)) {
        game->snake.nextDirection = requested;
    }

    if (game->gameOver && IsKeyPressed(KEY_R)) {
        GameReset(game);
    }
}

void GameUpdate(GameState *game) {
    if (game->gameOver) {
        return;
    }

    game->tickAccumulator += GetFrameTime();
    if (game->tickAccumulator < game->tickDuration) {
        return;
    }
    game->tickAccumulator = 0.0f;

    game->snake.direction = game->snake.nextDirection;
    Cell nextHead = NextHeadPosition(&game->snake);

    if (nextHead.x < 0 || nextHead.x >= GRID_WIDTH || nextHead.y < 0 || nextHead.y >= GRID_HEIGHT) {
        game->gameOver = true;
        return;
    }

    if (IsCellOnSnake(&game->snake, nextHead, false)) {
        game->gameOver = true;
        return;
    }

    bool ateFood = (nextHead.x == game->food.position.x && nextHead.y == game->food.position.y);
    int targetLength = game->snake.length + (ateFood ? 1 : 0);
    if (targetLength > MAX_LENGTH) {
        targetLength = MAX_LENGTH;
    }

    for (int i = targetLength - 1; i > 0; --i) {
        game->snake.body[i] = game->snake.body[i - 1];
    }
    game->snake.body[0] = nextHead;
    game->snake.length = targetLength;

    if (ateFood) {
        game->score += 10;
        game->food.position = RandomFreeCell(&game->snake);
        game->tickDuration -= 0.005f;
        if (game->tickDuration < 0.06f) {
            game->tickDuration = 0.06f;
        }
    }
}

void GameDraw(const GameState *game) {
    for (int y = 0; y < GRID_HEIGHT; ++y) {
        for (int x = 0; x < GRID_WIDTH; ++x) {
            DrawRectangleLines(x * CELL_SIZE, y * CELL_SIZE, CELL_SIZE, CELL_SIZE, Fade(BLACK, 0.08f));
        }
    }

    DrawRectangle(game->food.position.x * CELL_SIZE, game->food.position.y * CELL_SIZE, CELL_SIZE, CELL_SIZE, RED);

    for (int i = 0; i < game->snake.length; ++i) {
        Color segmentColor = (i == 0) ? DARKGREEN : GREEN;
        DrawRectangle(game->snake.body[i].x * CELL_SIZE, game->snake.body[i].y * CELL_SIZE, CELL_SIZE, CELL_SIZE, segmentColor);
    }

    DrawRectangle(0, 0, GetWindowWidthPx(), 36, Fade(RAYWHITE, 0.95f));
    DrawText(TextFormat("Score: %d", game->score), 12, 10, 20, BLACK);
    DrawText("Arrows/WASD to move", 190, 10, 20, DARKGRAY);

    if (game->gameOver) {
        DrawRectangle(0, 0, GetWindowWidthPx(), GetWindowHeightPx(), Fade(BLACK, 0.45f));
        DrawText("GAME OVER", GetWindowWidthPx() / 2 - 95, GetWindowHeightPx() / 2 - 40, 40, RAYWHITE);
        DrawText("Press R to restart", GetWindowWidthPx() / 2 - 90, GetWindowHeightPx() / 2 + 10, 20, RAYWHITE);
    }
}