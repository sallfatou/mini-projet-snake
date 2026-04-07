#include "snake.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 840

#define BOARD_OFFSET_X 64
#define BOARD_OFFSET_Y 110
#define BOARD_PIXEL_WIDTH (GRID_WIDTH * CELL_SIZE)
#define BOARD_PIXEL_HEIGHT (GRID_HEIGHT * CELL_SIZE)
#define SIDE_PANEL_X (BOARD_OFFSET_X + BOARD_PIXEL_WIDTH + 36)
#define SIDE_PANEL_WIDTH (WINDOW_WIDTH - SIDE_PANEL_X - 36)

#define SAVE_FILE_PATH "players.json"
#define SAVE_FILE_TMP "players.json.tmp"

#define LEVEL_STEP_SCORE 60
#define LEVEL_MAX 10
#define BASE_TICK_DURATION 0.20f
#define LEVEL_TICK_STEP 0.013f
#define MIN_TICK_DURATION 0.055f
#define PVP_ROUND_LIMIT_SECONDS 180.0f

#define MENU_ITEM_COUNT 4
#define SETUP_VISIBLE_NAMES 10
#define OBSTACLE_SPAWN_SAFE_MARGIN 2

static const char *kModeNames[MODE_COUNT] = {"Solo", "PvP", "PvAI"};
static const char *kAiDifficultyNames[AI_COUNT] = {"Easy", "Normal", "Hard"};
static const char *kMenuItems[MENU_ITEM_COUNT] = {"Start Solo", "Start PvP", "Start PvAI", "Quit"};

static float ClampFloat(float value, float minValue, float maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

static int ClampInt(int value, int minValue, int maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

static bool CellsEqual(Cell a, Cell b) {
    return a.x == b.x && a.y == b.y;
}

static bool IsOpposite(Direction a, Direction b) {
    return ((a == DIR_UP && b == DIR_DOWN) ||
            (a == DIR_DOWN && b == DIR_UP) ||
            (a == DIR_LEFT && b == DIR_RIGHT) ||
            (a == DIR_RIGHT && b == DIR_LEFT));
}

static Cell MoveCell(Cell cell, Direction direction) {
    if (direction == DIR_UP) {
        cell.y -= 1;
    } else if (direction == DIR_RIGHT) {
        cell.x += 1;
    } else if (direction == DIR_DOWN) {
        cell.y += 1;
    } else {
        cell.x -= 1;
    }
    return cell;
}

static bool IsOutOfBounds(Cell cell) {
    return (cell.x < 0 || cell.x >= GRID_WIDTH || cell.y < 0 || cell.y >= GRID_HEIGHT);
}

static int ManhattanDistance(Cell a, Cell b) {
    int dx = a.x - b.x;
    int dy = a.y - b.y;
    if (dx < 0) {
        dx = -dx;
    }
    if (dy < 0) {
        dy = -dy;
    }
    return dx + dy;
}

static float DirectionRotationDegrees(Direction direction) {
    if (direction == DIR_UP) {
        return -90.0f;
    }
    if (direction == DIR_RIGHT) {
        return 0.0f;
    }
    if (direction == DIR_DOWN) {
        return 90.0f;
    }
    return 180.0f;
}

static void CopyText(char *destination, size_t destinationSize, const char *source) {
    if (destinationSize == 0) {
        return;
    }
    if (source == NULL) {
        destination[0] = '\0';
        return;
    }
    snprintf(destination, destinationSize, "%s", source);
    destination[destinationSize - 1] = '\0';
}

static void TrimName(char *text) {
    size_t length;
    size_t start = 0;

    if (text == NULL) {
        return;
    }

    length = strlen(text);
    while (length > 0 && isspace((unsigned char)text[length - 1])) {
        text[length - 1] = '\0';
        length -= 1;
    }

    while (text[start] != '\0' && isspace((unsigned char)text[start])) {
        start += 1;
    }

    if (start > 0) {
        memmove(text, text + start, strlen(text + start) + 1U);
    }
}

static bool NamesEqualIgnoreCase(const char *a, const char *b) {
    size_t index = 0;
    if (a == NULL || b == NULL) {
        return false;
    }

    while (a[index] != '\0' && b[index] != '\0') {
        if (tolower((unsigned char)a[index]) != tolower((unsigned char)b[index])) {
            return false;
        }
        index += 1;
    }

    return a[index] == '\0' && b[index] == '\0';
}

static int FindPlayerIndex(const PlayerStore *players, const char *name) {
    int index;
    for (index = 0; index < players->count; ++index) {
        if (NamesEqualIgnoreCase(players->names[index], name)) {
            return index;
        }
    }
    return -1;
}

static bool PlayerStoreAdd(PlayerStore *players, const char *name) {
    char sanitized[MAX_NAME_LENGTH + 1];

    if (players->count >= MAX_SAVED_PLAYERS) {
        return false;
    }

    CopyText(sanitized, sizeof(sanitized), name);
    TrimName(sanitized);
    if (sanitized[0] == '\0') {
        return false;
    }

    if (FindPlayerIndex(players, sanitized) >= 0) {
        return true;
    }

    CopyText(players->names[players->count], sizeof(players->names[players->count]), sanitized);
    players->count += 1;
    return true;
}

static void EnsureDefaultPlayers(PlayerStore *players) {
    if (players->count > 0) {
        return;
    }

    PlayerStoreAdd(players, "Player One");
    PlayerStoreAdd(players, "Player Two");
    PlayerStoreAdd(players, "Forest Cobra");
    PlayerStoreAdd(players, "Golden Viper");
}

static char *ReadTextFile(const char *filePath, size_t *outSize) {
    FILE *file;
    long fileSize;
    char *buffer;

    if (outSize != NULL) {
        *outSize = 0U;
    }

    file = fopen(filePath, "rb");
    if (file == NULL) {
        return NULL;
    }

    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }

    fileSize = ftell(file);
    if (fileSize < 0) {
        fclose(file);
        return NULL;
    }

    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    buffer = (char *)malloc((size_t)fileSize + 1U);
    if (buffer == NULL) {
        fclose(file);
        return NULL;
    }

    if (fileSize > 0) {
        size_t bytesRead = fread(buffer, 1U, (size_t)fileSize, file);
        if (bytesRead != (size_t)fileSize) {
            free(buffer);
            fclose(file);
            return NULL;
        }
    }

    buffer[fileSize] = '\0';
    fclose(file);

    if (outSize != NULL) {
        *outSize = (size_t)fileSize;
    }

    return buffer;
}

static void WriteEscapedJsonString(FILE *file, const char *text) {
    size_t index;
    for (index = 0; text[index] != '\0'; ++index) {
        unsigned char ch = (unsigned char)text[index];
        if (ch == '"' || ch == '\\') {
            fputc('\\', file);
            fputc((int)ch, file);
        } else if (ch == '\n') {
            fputs("\\n", file);
        } else if (ch == '\r') {
            fputs("\\r", file);
        } else if (ch == '\t') {
            fputs("\\t", file);
        } else if (ch < 32U) {
            fputc(' ', file);
        } else {
            fputc((int)ch, file);
        }
    }
}

static bool SavePlayersToJson(const PlayerStore *players) {
    FILE *file;
    int index;

    file = fopen(SAVE_FILE_TMP, "wb");
    if (file == NULL) {
        return false;
    }

    fputs("{\n  \"players\": [\n", file);
    for (index = 0; index < players->count; ++index) {
        fputs("    \"", file);
        WriteEscapedJsonString(file, players->names[index]);
        if (index + 1 < players->count) {
            fputs("\",\n", file);
        } else {
            fputs("\"\n", file);
        }
    }
    fputs("  ]\n}\n", file);

    fclose(file);

    remove(SAVE_FILE_PATH);
    if (rename(SAVE_FILE_TMP, SAVE_FILE_PATH) != 0) {
        remove(SAVE_FILE_TMP);
        return false;
    }

    return true;
}

static bool LoadPlayersFromJson(PlayerStore *players) {
    char *buffer;
    const char *playersKey;
    const char *arrayStart;
    const char *arrayEnd;
    const char *cursor;

    players->count = 0;
    buffer = ReadTextFile(SAVE_FILE_PATH, NULL);
    if (buffer == NULL) {
        EnsureDefaultPlayers(players);
        return false;
    }

    playersKey = strstr(buffer, "\"players\"");
    if (playersKey == NULL) {
        free(buffer);
        EnsureDefaultPlayers(players);
        return false;
    }

    arrayStart = strchr(playersKey, '[');
    if (arrayStart == NULL) {
        free(buffer);
        EnsureDefaultPlayers(players);
        return false;
    }

    arrayEnd = strchr(arrayStart, ']');
    if (arrayEnd == NULL) {
        free(buffer);
        EnsureDefaultPlayers(players);
        return false;
    }

    cursor = arrayStart + 1;
    while (cursor < arrayEnd && players->count < MAX_SAVED_PLAYERS) {
        char name[MAX_NAME_LENGTH + 1];
        int length = 0;
        bool closed = false;

        while (cursor < arrayEnd && *cursor != '"') {
            cursor += 1;
        }

        if (cursor >= arrayEnd) {
            break;
        }

        cursor += 1;
        while (cursor < arrayEnd) {
            char ch = *cursor;
            cursor += 1;

            if (ch == '\\' && cursor < arrayEnd) {
                char escaped = *cursor;
                cursor += 1;

                if (escaped == '"' || escaped == '\\' || escaped == '/') {
                    ch = escaped;
                } else if (escaped == 'n' || escaped == 'r' || escaped == 't' || escaped == 'b' || escaped == 'f') {
                    ch = ' ';
                } else if (escaped == 'u') {
                    int skip;
                    for (skip = 0; skip < 4 && cursor < arrayEnd; ++skip) {
                        cursor += 1;
                    }
                    ch = '?';
                } else {
                    ch = escaped;
                }
            } else if (ch == '"') {
                closed = true;
                break;
            }

            if ((unsigned char)ch >= 32U && length < MAX_NAME_LENGTH) {
                name[length] = ch;
                length += 1;
            }
        }

        if (!closed) {
            break;
        }

        name[length] = '\0';
        TrimName(name);
        if (name[0] != '\0') {
            PlayerStoreAdd(players, name);
        }

        while (cursor < arrayEnd && *cursor != ',') {
            cursor += 1;
        }
        if (cursor < arrayEnd && *cursor == ',') {
            cursor += 1;
        }
    }

    free(buffer);
    EnsureDefaultPlayers(players);
    return true;
}

static void SetStatusMessage(GameState *game, const char *text, float durationSeconds) {
    CopyText(game->statusMessage, sizeof(game->statusMessage), text);
    game->statusMessageTimer = durationSeconds;
}

static Rectangle GetBoardRect(void) {
    Rectangle rectangle = {
        (float)BOARD_OFFSET_X,
        (float)BOARD_OFFSET_Y,
        (float)BOARD_PIXEL_WIDTH,
        (float)BOARD_PIXEL_HEIGHT
    };
    return rectangle;
}

static Rectangle GetSidePanelRect(void) {
    Rectangle rectangle = {
        (float)SIDE_PANEL_X,
        (float)BOARD_OFFSET_Y,
        (float)SIDE_PANEL_WIDTH,
        (float)BOARD_PIXEL_HEIGHT
    };
    return rectangle;
}

static Rectangle GetMenuItemRect(int index) {
    Rectangle rectangle = {
        (float)(WINDOW_WIDTH / 2 - 180),
        300.0f + (float)index * 82.0f,
        360.0f,
        62.0f
    };
    return rectangle;
}

static Rectangle GetSetupNameRect(int visualIndex) {
    Rectangle rectangle = {
        125.0f,
        240.0f + (float)visualIndex * 47.0f,
        420.0f,
        40.0f
    };
    return rectangle;
}

static Rectangle GetSetupAddButtonRect(void) {
    Rectangle rectangle = {590.0f, 245.0f, 220.0f, 52.0f};
    return rectangle;
}

static Rectangle GetSetupStartButtonRect(void) {
    Rectangle rectangle = {590.0f, 320.0f, 220.0f, 52.0f};
    return rectangle;
}

static Rectangle GetSetupBackButtonRect(void) {
    Rectangle rectangle = {590.0f, 395.0f, 220.0f, 52.0f};
    return rectangle;
}

static Vector2 CellToPixel(Cell cell) {
    Vector2 position = {
        (float)(BOARD_OFFSET_X + cell.x * CELL_SIZE),
        (float)(BOARD_OFFSET_Y + cell.y * CELL_SIZE)
    };
    return position;
}

static Color LerpColor(Color a, Color b, float t) {
    Color color;
    t = ClampFloat(t, 0.0f, 1.0f);

    color.r = (unsigned char)((float)a.r + ((float)b.r - (float)a.r) * t);
    color.g = (unsigned char)((float)a.g + ((float)b.g - (float)a.g) * t);
    color.b = (unsigned char)((float)a.b + ((float)b.b - (float)a.b) * t);
    color.a = (unsigned char)((float)a.a + ((float)b.a - (float)a.a) * t);
    return color;
}

static void DrawImageCircle(Image *image, int centerX, int centerY, int radius, Color color) {
    int x;
    int y;

    for (y = -radius; y <= radius; ++y) {
        for (x = -radius; x <= radius; ++x) {
            if ((x * x + y * y) <= radius * radius) {
                int px = centerX + x;
                int py = centerY + y;
                if (px >= 0 && px < image->width && py >= 0 && py < image->height) {
                    ImageDrawPixel(image, px, py, color);
                }
            }
        }
    }
}

static Texture2D BuildSnakeBodyTexture(void) {
    int x;
    int y;
    Image image = GenImageColor(CELL_SIZE, CELL_SIZE, BLANK);

    Color base = {76, 112, 45, 255};
    Color deep = {40, 66, 24, 255};
    Color belly = {200, 171, 119, 255};

    for (y = 0; y < CELL_SIZE; ++y) {
        for (x = 0; x < CELL_SIZE; ++x) {
            float nx = ((float)x - ((float)CELL_SIZE - 1.0f) * 0.5f) / ((float)CELL_SIZE * 0.5f);
            float ny = ((float)y - ((float)CELL_SIZE - 1.0f) * 0.5f) / ((float)CELL_SIZE * 0.5f);
            float radius = sqrtf(nx * nx + ny * ny);
            float stripe = 0.5f + 0.5f * sinf((float)x * 0.95f + (float)y * 0.55f);
            float edgeDark;
            float bellyGlow;
            Color color;

            if (radius > 0.99f) {
                ImageDrawPixel(&image, x, y, BLANK);
                continue;
            }

            color = LerpColor(base, deep, 0.26f + stripe * 0.42f);

            bellyGlow = 1.0f - fabsf(((float)y / (float)CELL_SIZE) - 0.73f) * 3.6f;
            bellyGlow = ClampFloat(bellyGlow, 0.0f, 1.0f);
            color = LerpColor(color, belly, bellyGlow * 0.34f);

            edgeDark = ClampFloat((radius - 0.68f) * 2.8f, 0.0f, 1.0f);
            color = LerpColor(color, (Color){18, 30, 11, 255}, edgeDark);

            if (((x + y) % 7) == 0) {
                color = LerpColor(color, (Color){110, 149, 76, 255}, 0.28f);
            }

            ImageDrawPixel(&image, x, y, color);
        }
    }

    {
        Texture2D texture = LoadTextureFromImage(image);
        UnloadImage(image);
        return texture;
    }
}

static Texture2D BuildSnakeHeadTexture(void) {
    int x;
    int y;
    Image image = GenImageColor(CELL_SIZE, CELL_SIZE, BLANK);

    Color base = {83, 120, 48, 255};
    Color deep = {42, 67, 26, 255};

    for (y = 0; y < CELL_SIZE; ++y) {
        for (x = 0; x < CELL_SIZE; ++x) {
            float nx = ((float)x - ((float)CELL_SIZE - 1.0f) * 0.5f) / ((float)CELL_SIZE * 0.5f);
            float ny = ((float)y - ((float)CELL_SIZE - 1.0f) * 0.5f) / ((float)CELL_SIZE * 0.5f);
            float radius = sqrtf(nx * nx + ny * ny);
            float forehead = ClampFloat(((float)x / (float)CELL_SIZE) * 1.2f, 0.0f, 1.0f);
            Color color;

            if (radius > 0.99f) {
                ImageDrawPixel(&image, x, y, BLANK);
                continue;
            }

            color = LerpColor(base, deep, radius * 0.55f);
            color = LerpColor(color, (Color){130, 162, 88, 255}, forehead * 0.35f);
            ImageDrawPixel(&image, x, y, color);
        }
    }

    DrawImageCircle(&image, (int)((float)CELL_SIZE * 0.70f), (int)((float)CELL_SIZE * 0.33f), 2, BLACK);
    DrawImageCircle(&image, (int)((float)CELL_SIZE * 0.70f), (int)((float)CELL_SIZE * 0.67f), 2, BLACK);
    DrawImageCircle(&image, (int)((float)CELL_SIZE * 0.74f), (int)((float)CELL_SIZE * 0.33f), 1, RAYWHITE);
    DrawImageCircle(&image, (int)((float)CELL_SIZE * 0.74f), (int)((float)CELL_SIZE * 0.67f), 1, RAYWHITE);

    ImageDrawPixel(&image, (int)((float)CELL_SIZE * 0.88f), (int)((float)CELL_SIZE * 0.48f), (Color){220, 80, 80, 255});
    ImageDrawPixel(&image, (int)((float)CELL_SIZE * 0.88f), (int)((float)CELL_SIZE * 0.52f), (Color){220, 80, 80, 255});

    {
        Texture2D texture = LoadTextureFromImage(image);
        UnloadImage(image);
        return texture;
    }
}

static Texture2D BuildFoodTexture(void) {
    int x;
    int y;
    Image image = GenImageColor(CELL_SIZE, CELL_SIZE, BLANK);

    for (y = 0; y < CELL_SIZE; ++y) {
        for (x = 0; x < CELL_SIZE; ++x) {
            float nx = ((float)x - ((float)CELL_SIZE - 1.0f) * 0.50f) / ((float)CELL_SIZE * 0.43f);
            float ny = ((float)y - ((float)CELL_SIZE - 1.0f) * 0.57f) / ((float)CELL_SIZE * 0.43f);
            float radius = nx * nx + ny * ny;

            if (radius <= 1.0f) {
                float highlight = ClampFloat(1.0f - (((float)x / (float)CELL_SIZE) * 0.8f + ((float)y / (float)CELL_SIZE) * 0.7f), 0.0f, 1.0f);
                Color color = LerpColor((Color){155, 21, 21, 255}, (Color){226, 49, 49, 255}, highlight * 0.9f);
                ImageDrawPixel(&image, x, y, color);
            }
        }
    }

    DrawImageCircle(&image, (int)((float)CELL_SIZE * 0.38f), (int)((float)CELL_SIZE * 0.41f), 2, Fade(RAYWHITE, 0.65f));
    DrawImageCircle(&image, (int)((float)CELL_SIZE * 0.54f), (int)((float)CELL_SIZE * 0.19f), 3, (Color){69, 140, 58, 255});

    {
        Texture2D texture = LoadTextureFromImage(image);
        UnloadImage(image);
        return texture;
    }
}

static bool TryLoadTexture(Texture2D *texture, const char *path) {
    Image image;

    if (!FileExists(path)) {
        return false;
    }

    image = LoadImage(path);
    if (image.data == NULL) {
        return false;
    }

    ImageResize(&image, CELL_SIZE, CELL_SIZE);
    *texture = LoadTextureFromImage(image);
    UnloadImage(image);

    return texture->id != 0;
}

static void LoadGameTextures(GameState *game) {
    bool bodyLoaded;
    bool headLoaded;
    bool foodLoaded;

    bodyLoaded = TryLoadTexture(&game->snakeTexture, "assets/snake_skin.png");
    headLoaded = TryLoadTexture(&game->headTexture, "assets/snake_head.png");
    foodLoaded = TryLoadTexture(&game->foodTexture, "assets/food.png");

    if (!bodyLoaded) {
        game->snakeTexture = BuildSnakeBodyTexture();
    }

    if (!headLoaded) {
        game->headTexture = BuildSnakeHeadTexture();
    }

    if (!foodLoaded) {
        game->foodTexture = BuildFoodTexture();
    }

    game->texturesReady = (game->snakeTexture.id != 0 && game->headTexture.id != 0 && game->foodTexture.id != 0);
    game->externalSkinLoaded = bodyLoaded || headLoaded;
}

static void UnloadGameTextures(GameState *game) {
    if (game->snakeTexture.id != 0) {
        UnloadTexture(game->snakeTexture);
        game->snakeTexture.id = 0;
    }

    if (game->headTexture.id != 0) {
        UnloadTexture(game->headTexture);
        game->headTexture.id = 0;
    }

    if (game->foodTexture.id != 0) {
        UnloadTexture(game->foodTexture);
        game->foodTexture.id = 0;
    }

    game->texturesReady = false;
}

static bool IsCellOccupiedBySnakes(const MatchState *match, Cell cell) {
    int snakeIndex;

    for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
        int segment;
        const SnakeEntity *snake = &match->snakes[snakeIndex];

        if (!snake->alive) {
            continue;
        }

        for (segment = 0; segment < snake->length; ++segment) {
            if (CellsEqual(snake->body[segment], cell)) {
                return true;
            }
        }
    }

    return false;
}

static bool IsCellObstacle(const MatchState *match, Cell cell) {
    int index;
    for (index = 0; index < match->obstacleCount; ++index) {
        if (CellsEqual(match->obstacles[index], cell)) {
            return true;
        }
    }
    return false;
}

static bool IsCellInSpawnSafeZone(Cell cell) {
    int midY = GRID_HEIGHT / 2;
    int leftSafeMaxX = 10;
    int rightSafeMinX = GRID_WIDTH - 11;

    if (cell.x <= leftSafeMaxX && abs(cell.y - midY) <= OBSTACLE_SPAWN_SAFE_MARGIN) {
        return true;
    }

    if (cell.x >= rightSafeMinX && abs(cell.y - midY) <= OBSTACLE_SPAWN_SAFE_MARGIN) {
        return true;
    }

    return false;
}

static bool CanPlaceObstacle(const MatchState *match, Cell cell) {
    if (IsOutOfBounds(cell)) {
        return false;
    }

    if (IsCellInSpawnSafeZone(cell)) {
        return false;
    }

    if (IsCellOccupiedBySnakes(match, cell) || IsCellObstacle(match, cell)) {
        return false;
    }

    return true;
}

static void TryAddObstacle(MatchState *match, int x, int y) {
    Cell cell;

    if (match->obstacleCount >= MAX_OBSTACLES) {
        return;
    }

    cell.x = x;
    cell.y = y;

    if (!CanPlaceObstacle(match, cell)) {
        return;
    }

    match->obstacles[match->obstacleCount] = cell;
    match->obstacleCount += 1;
}

static void AddObstacleLine(MatchState *match, int x1, int y1, int x2, int y2) {
    int dx;
    int dy;
    int steps;
    int step;

    dx = x2 - x1;
    dy = y2 - y1;
    steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);

    if (steps == 0) {
        TryAddObstacle(match, x1, y1);
        return;
    }

    for (step = 0; step <= steps; ++step) {
        int x = x1 + (dx * step) / steps;
        int y = y1 + (dy * step) / steps;
        TryAddObstacle(match, x, y);
    }
}

static void BuildObstacleLayoutForLevel(MatchState *match) {
    int pattern;
    int x;
    int y;

    match->obstacleCount = 0;
    if (!match->advancedMapEnabled) {
        return;
    }

    pattern = (match->level - 1) % 4;

    if (pattern == 0) {
        int gapCenter = GRID_HEIGHT / 2 + ((match->level % 3) - 1);
        for (y = 2; y < GRID_HEIGHT - 2; ++y) {
            if (y >= gapCenter - 1 && y <= gapCenter + 1) {
                continue;
            }
            TryAddObstacle(match, GRID_WIDTH / 3, y);
            TryAddObstacle(match, (GRID_WIDTH * 2) / 3, y);
        }
    } else if (pattern == 1) {
        for (x = 3; x < GRID_WIDTH - 3; ++x) {
            if (x >= GRID_WIDTH / 2 - 2 && x <= GRID_WIDTH / 2 + 2) {
                continue;
            }
            TryAddObstacle(match, x, GRID_HEIGHT / 3);
            TryAddObstacle(match, x, (GRID_HEIGHT * 2) / 3);
        }
    } else if (pattern == 2) {
        AddObstacleLine(match, GRID_WIDTH / 2 - 5, GRID_HEIGHT / 2 - 3, GRID_WIDTH / 2 + 5, GRID_HEIGHT / 2 - 3);
        AddObstacleLine(match, GRID_WIDTH / 2 - 5, GRID_HEIGHT / 2 + 3, GRID_WIDTH / 2 + 5, GRID_HEIGHT / 2 + 3);
        AddObstacleLine(match, GRID_WIDTH / 2 - 5, GRID_HEIGHT / 2 - 3, GRID_WIDTH / 2 - 5, GRID_HEIGHT / 2 + 3);
        AddObstacleLine(match, GRID_WIDTH / 2 + 5, GRID_HEIGHT / 2 - 3, GRID_WIDTH / 2 + 5, GRID_HEIGHT / 2 + 3);
        for (y = 3; y < GRID_HEIGHT - 3; ++y) {
            if (y >= GRID_HEIGHT / 2 - 1 && y <= GRID_HEIGHT / 2 + 1) {
                continue;
            }
            TryAddObstacle(match, GRID_WIDTH / 2, y);
        }
    } else {
        for (x = 3; x <= 6; ++x) {
            for (y = 3; y <= 5; ++y) {
                TryAddObstacle(match, x, y);
                TryAddObstacle(match, GRID_WIDTH - 1 - x, y);
                TryAddObstacle(match, x, GRID_HEIGHT - 1 - y);
                TryAddObstacle(match, GRID_WIDTH - 1 - x, GRID_HEIGHT - 1 - y);
            }
        }

        for (y = 5; y < GRID_HEIGHT - 5; y += 3) {
            TryAddObstacle(match, GRID_WIDTH / 2 - 4, y);
            TryAddObstacle(match, GRID_WIDTH / 2 + 4, y);
        }
    }

    {
        int extraGoal = ClampInt(2 + match->level, 2, 14);
        int added = 0;
        int attempts;

        for (attempts = 0; attempts < 500 && added < extraGoal; ++attempts) {
            Cell randomCell;
            int before = match->obstacleCount;

            randomCell.x = GetRandomValue(2, GRID_WIDTH - 3);
            randomCell.y = GetRandomValue(2, GRID_HEIGHT - 3);

            if (((randomCell.x + randomCell.y + match->level) % 4) == 0) {
                continue;
            }

            TryAddObstacle(match, randomCell.x, randomCell.y);
            if (match->obstacleCount > before) {
                added += 1;
            }
        }
    }
}

static bool TrySpawnFood(MatchState *match) {
    int attempt;
    Cell candidate;

    for (attempt = 0; attempt < 1000; ++attempt) {
        candidate.x = GetRandomValue(0, GRID_WIDTH - 1);
        candidate.y = GetRandomValue(0, GRID_HEIGHT - 1);
        if (!IsCellOccupiedBySnakes(match, candidate) && !IsCellObstacle(match, candidate)) {
            match->food.position = candidate;
            match->food.active = true;
            return true;
        }
    }

    for (candidate.y = 0; candidate.y < GRID_HEIGHT; ++candidate.y) {
        for (candidate.x = 0; candidate.x < GRID_WIDTH; ++candidate.x) {
            if (!IsCellOccupiedBySnakes(match, candidate) && !IsCellObstacle(match, candidate)) {
                match->food.position = candidate;
                match->food.active = true;
                return true;
            }
        }
    }

    match->food.active = false;
    return false;
}

static int ComputeLevel(int totalScore) {
    int level = 1 + totalScore / LEVEL_STEP_SCORE;
    return ClampInt(level, 1, LEVEL_MAX);
}

static float ComputeTickDuration(int level) {
    float tickDuration = BASE_TICK_DURATION - (float)(level - 1) * LEVEL_TICK_STEP;
    if (tickDuration < MIN_TICK_DURATION) {
        tickDuration = MIN_TICK_DURATION;
    }
    return tickDuration;
}

static void ResetSnake(SnakeEntity *snake,
                       Cell head,
                       Direction direction,
                       const char *name,
                       Color bodyTint,
                       Color headTint) {
    int index;
    int dx = 0;
    int dy = 0;

    if (direction == DIR_UP) {
        dy = -1;
    } else if (direction == DIR_RIGHT) {
        dx = 1;
    } else if (direction == DIR_DOWN) {
        dy = 1;
    } else {
        dx = -1;
    }

    snake->length = 4;
    snake->direction = direction;
    snake->nextDirection = direction;
    snake->alive = true;
    snake->score = 0;
    snake->bodyTint = bodyTint;
    snake->headTint = headTint;
    CopyText(snake->name, sizeof(snake->name), name);

    for (index = 0; index < snake->length; ++index) {
        snake->body[index].x = head.x - index * dx;
        snake->body[index].y = head.y - index * dy;
    }
}

static int GetHumanCountForMode(GameMode mode) {
    return (mode == MODE_PVP) ? 2 : 1;
}

static void ResetPlayerSetup(GameState *game) {
    game->activeSetupPlayer = 0;
    game->enteringName = false;
    game->nameInput[0] = '\0';
    game->nameInputLength = 0;

    if (game->selectedAIDifficulty < AI_EASY || game->selectedAIDifficulty >= AI_COUNT) {
        game->selectedAIDifficulty = AI_NORMAL;
    }

    if (game->players.count <= 0) {
        EnsureDefaultPlayers(&game->players);
    }

    game->selectedNameIndex[0] = ClampInt(game->selectedNameIndex[0], 0, game->players.count - 1);
    game->selectedNameIndex[1] = ClampInt(game->selectedNameIndex[1], 0, game->players.count - 1);
}

static void ResolveWinnerFromScores(MatchState *match) {
    if (match->snakeCount < 2) {
        match->winnerIndex = match->snakes[0].alive ? 0 : -1;
        return;
    }

    if (match->snakes[0].score > match->snakes[1].score) {
        match->winnerIndex = 0;
    } else if (match->snakes[1].score > match->snakes[0].score) {
        match->winnerIndex = 1;
    } else {
        match->winnerIndex = -1;
    }
}

static void StartMatch(GameState *game) {
    MatchState *match = &game->match;
    const char *playerOneName;
    const char *playerTwoName;

    game->selectedNameIndex[0] = ClampInt(game->selectedNameIndex[0], 0, game->players.count - 1);
    game->selectedNameIndex[1] = ClampInt(game->selectedNameIndex[1], 0, game->players.count - 1);

    playerOneName = game->players.names[game->selectedNameIndex[0]];
    playerTwoName = game->players.names[game->selectedNameIndex[1]];

    memset(match, 0, sizeof(*match));

    match->mode = game->selectedMode;
    match->aiDifficulty = game->selectedAIDifficulty;
    match->advancedMapEnabled = game->advancedMapEnabled;
    match->level = 1;
    match->previousLevel = 1;
    match->tickDuration = BASE_TICK_DURATION;
    match->tickAccumulator = 0.0f;
    match->levelBannerTimer = 0.0f;
    match->elapsedSeconds = 0.0f;
    match->winnerIndex = -1;
    match->finished = false;
    match->food.pulseTime = 0.0f;
    match->snakeCount = (game->selectedMode == MODE_SOLO) ? 1 : 2;

    ResetSnake(&match->snakes[0],
               (Cell){7, GRID_HEIGHT / 2},
               DIR_RIGHT,
               playerOneName,
               (Color){122, 178, 89, 255},
               (Color){172, 217, 131, 255});

    if (match->snakeCount > 1) {
        if (game->selectedMode == MODE_PVAI) {
            playerTwoName = "COBRA AI";
        }

        ResetSnake(&match->snakes[1],
                   (Cell){GRID_WIDTH - 8, GRID_HEIGHT / 2},
                   DIR_LEFT,
                   playerTwoName,
                   (Color){206, 138, 77, 255},
                   (Color){239, 185, 132, 255});
    }

    BuildObstacleLayoutForLevel(match);
    TrySpawnFood(match);
    game->screen = SCREEN_PLAYING;
}

static void RequestDirection(SnakeEntity *snake, Direction requested) {
    if (!snake->alive) {
        return;
    }

    if (!IsOpposite(snake->direction, requested)) {
        snake->nextDirection = requested;
    }
}

static void HandleHumanDirections(MatchState *match) {
    SnakeEntity *playerOne = &match->snakes[0];

    if (match->mode == MODE_PVP) {
        SnakeEntity *playerTwo = &match->snakes[1];

        if (IsKeyPressed(KEY_UP)) {
            RequestDirection(playerOne, DIR_UP);
        } else if (IsKeyPressed(KEY_RIGHT)) {
            RequestDirection(playerOne, DIR_RIGHT);
        } else if (IsKeyPressed(KEY_DOWN)) {
            RequestDirection(playerOne, DIR_DOWN);
        } else if (IsKeyPressed(KEY_LEFT)) {
            RequestDirection(playerOne, DIR_LEFT);
        }

        if (IsKeyPressed(KEY_W)) {
            RequestDirection(playerTwo, DIR_UP);
        } else if (IsKeyPressed(KEY_D)) {
            RequestDirection(playerTwo, DIR_RIGHT);
        } else if (IsKeyPressed(KEY_S)) {
            RequestDirection(playerTwo, DIR_DOWN);
        } else if (IsKeyPressed(KEY_A)) {
            RequestDirection(playerTwo, DIR_LEFT);
        }

        return;
    }

    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        RequestDirection(playerOne, DIR_UP);
    } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        RequestDirection(playerOne, DIR_RIGHT);
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        RequestDirection(playerOne, DIR_DOWN);
    } else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        RequestDirection(playerOne, DIR_LEFT);
    }
}

static bool WouldCollideWithSnake(const SnakeEntity *snake,
                                  Cell candidate,
                                  bool includeHead,
                                  bool snakeWillGrow) {
    int start = includeHead ? 0 : 1;
    int segment;

    for (segment = start; segment < snake->length; ++segment) {
        bool isTail = (segment == snake->length - 1);
        if (isTail && !snakeWillGrow) {
            continue;
        }

        if (CellsEqual(candidate, snake->body[segment])) {
            return true;
        }
    }

    return false;
}

static bool IsCandidateSafeForAi(const MatchState *match, int snakeIndex, Cell candidate) {
    int targetIndex;

    if (IsOutOfBounds(candidate) || IsCellObstacle(match, candidate)) {
        return false;
    }

    for (targetIndex = 0; targetIndex < match->snakeCount; ++targetIndex) {
        const SnakeEntity *target = &match->snakes[targetIndex];
        bool targetWillGrow = false;

        if (!target->alive) {
            continue;
        }

        if (match->food.active && targetIndex == snakeIndex && CellsEqual(candidate, match->food.position)) {
            targetWillGrow = true;
        }

        if (WouldCollideWithSnake(target, candidate, true, targetWillGrow)) {
            return false;
        }
    }

    return true;
}

static int CountSafeNeighbors(const MatchState *match, int snakeIndex, Cell origin) {
    int direction;
    int safeCount = 0;

    for (direction = DIR_UP; direction <= DIR_LEFT; ++direction) {
        Cell neighbor = MoveCell(origin, (Direction)direction);
        if (IsCandidateSafeForAi(match, snakeIndex, neighbor)) {
            safeCount += 1;
        }
    }

    return safeCount;
}

static Direction ChooseAiDirection(const MatchState *match, int snakeIndex) {
    const SnakeEntity *snake = &match->snakes[snakeIndex];
    Direction safeDirections[4];
    int safeCount = 0;
    Direction bestDirection = snake->direction;
    int bestScore = -100000;
    int direction;

    for (direction = DIR_UP; direction <= DIR_LEFT; ++direction) {
        Direction candidateDirection = (Direction)direction;
        Cell nextHead;

        if (IsOpposite(snake->direction, candidateDirection)) {
            continue;
        }

        nextHead = MoveCell(snake->body[0], candidateDirection);
        if (!IsCandidateSafeForAi(match, snakeIndex, nextHead)) {
            continue;
        }

        safeDirections[safeCount] = candidateDirection;
        safeCount += 1;
    }

    if (safeCount == 0) {
        for (direction = DIR_UP; direction <= DIR_LEFT; ++direction) {
            Direction candidateDirection = (Direction)direction;
            Cell nextHead;

            if (IsOpposite(snake->direction, candidateDirection)) {
                continue;
            }

            nextHead = MoveCell(snake->body[0], candidateDirection);
            if (!IsOutOfBounds(nextHead) && !IsCellObstacle(match, nextHead)) {
                return candidateDirection;
            }
        }

        return bestDirection;
    }

    if (match->aiDifficulty == AI_EASY) {
        if (safeCount > 0 && GetRandomValue(0, 99) < 60) {
            return safeDirections[GetRandomValue(0, safeCount - 1)];
        }

        for (direction = 0; direction < safeCount; ++direction) {
            Direction candidateDirection = safeDirections[direction];
            Cell nextHead = MoveCell(snake->body[0], candidateDirection);
            int distanceToFood = match->food.active ? ManhattanDistance(nextHead, match->food.position) : 0;
            int score = -distanceToFood * 7 + GetRandomValue(0, 6);

            if (candidateDirection == snake->direction) {
                score += 2;
            }

            if (score > bestScore) {
                bestScore = score;
                bestDirection = candidateDirection;
            }
        }

        return bestDirection;
    }

    for (direction = 0; direction < safeCount; ++direction) {
        Direction candidateDirection = safeDirections[direction];
        Cell nextHead = MoveCell(snake->body[0], candidateDirection);
        int distanceToFood = match->food.active ? ManhattanDistance(nextHead, match->food.position) : 0;
        int openSpace = CountSafeNeighbors(match, snakeIndex, nextHead);
        int score;

        if (match->aiDifficulty == AI_HARD) {
            int nextOpenSpace = 0;
            int lookDirection;

            for (lookDirection = DIR_UP; lookDirection <= DIR_LEFT; ++lookDirection) {
                Cell nextCandidate = MoveCell(nextHead, (Direction)lookDirection);
                if (IsCandidateSafeForAi(match, snakeIndex, nextCandidate)) {
                    nextOpenSpace += 1;
                }
            }

            score = -distanceToFood * 15 + openSpace * 10 + nextOpenSpace * 8;
            if (openSpace <= 1) {
                score -= 40;
            }
            if (candidateDirection == snake->direction) {
                score += 4;
            }
        } else {
            score = -distanceToFood * 9 + openSpace * 7 + GetRandomValue(0, 2);
            if (candidateDirection == snake->direction) {
                score += 3;
            }
        }

        if (score > bestScore) {
            bestScore = score;
            bestDirection = candidateDirection;
        }
    }

    return bestDirection;
}

static void AdvanceMatchOneTick(GameState *game) {
    MatchState *match = &game->match;
    Cell nextHeads[2] = {{0, 0}, {0, 0}};
    bool willGrow[2] = {false, false};
    bool dead[2] = {false, false};
    bool anyFoodEaten = false;
    int snakeIndex;

    if (match->finished) {
        return;
    }

    for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
        SnakeEntity *snake = &match->snakes[snakeIndex];

        if (!snake->alive) {
            dead[snakeIndex] = true;
            continue;
        }

        if (!IsOpposite(snake->direction, snake->nextDirection)) {
            snake->direction = snake->nextDirection;
        }

        nextHeads[snakeIndex] = MoveCell(snake->body[0], snake->direction);
        if (match->food.active && CellsEqual(nextHeads[snakeIndex], match->food.position)) {
            willGrow[snakeIndex] = true;
        }

        if (IsOutOfBounds(nextHeads[snakeIndex])) {
            dead[snakeIndex] = true;
        } else if (IsCellObstacle(match, nextHeads[snakeIndex])) {
            dead[snakeIndex] = true;
        }
    }

    for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
        int targetSnake;
        Cell candidate = nextHeads[snakeIndex];

        if (!match->snakes[snakeIndex].alive || dead[snakeIndex]) {
            continue;
        }

        for (targetSnake = 0; targetSnake < match->snakeCount; ++targetSnake) {
            const SnakeEntity *target = &match->snakes[targetSnake];
            if (!target->alive) {
                continue;
            }

            if (WouldCollideWithSnake(target, candidate, true, willGrow[targetSnake])) {
                dead[snakeIndex] = true;
                break;
            }
        }
    }

    if (match->snakeCount > 1 && match->snakes[0].alive && match->snakes[1].alive) {
        if (!dead[0] && !dead[1] && CellsEqual(nextHeads[0], nextHeads[1])) {
            dead[0] = true;
            dead[1] = true;
        }

        if (!dead[0] && !dead[1] &&
            CellsEqual(nextHeads[0], match->snakes[1].body[0]) &&
            CellsEqual(nextHeads[1], match->snakes[0].body[0])) {
            dead[0] = true;
            dead[1] = true;
        }
    }

    for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
        SnakeEntity *snake = &match->snakes[snakeIndex];

        if (!snake->alive) {
            continue;
        }

        if (dead[snakeIndex]) {
            snake->alive = false;
            continue;
        }

        {
            int targetLength = snake->length + (willGrow[snakeIndex] ? 1 : 0);
            int segment;

            if (targetLength > MAX_LENGTH) {
                targetLength = MAX_LENGTH;
            }

            for (segment = targetLength - 1; segment > 0; --segment) {
                snake->body[segment] = snake->body[segment - 1];
            }

            snake->body[0] = nextHeads[snakeIndex];
            snake->length = targetLength;
        }

        if (willGrow[snakeIndex]) {
            snake->score += 10;
            anyFoodEaten = true;
        }
    }

    if (anyFoodEaten) {
        TrySpawnFood(match);
    }

    {
        int totalScore = 0;
        int newLevel;

        for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
            totalScore += match->snakes[snakeIndex].score;
        }

        newLevel = ComputeLevel(totalScore);
        if (newLevel != match->level) {
            match->previousLevel = match->level;
            match->level = newLevel;
            match->levelBannerTimer = 2.2f;

            BuildObstacleLayoutForLevel(match);
            if (match->food.active && IsCellObstacle(match, match->food.position)) {
                TrySpawnFood(match);
            }
        }

        match->tickDuration = ComputeTickDuration(match->level);
    }

    if (!match->food.active) {
        match->finished = true;
        ResolveWinnerFromScores(match);
    }

    if (!match->finished) {
        int aliveCount = 0;
        int lastAlive = -1;

        for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
            if (match->snakes[snakeIndex].alive) {
                aliveCount += 1;
                lastAlive = snakeIndex;
            }
        }

        if (match->mode == MODE_SOLO) {
            if (!match->snakes[0].alive) {
                match->finished = true;
                match->winnerIndex = -1;
            }
        } else if (match->mode == MODE_PVP) {
            if (aliveCount <= 1) {
                match->finished = true;
                match->winnerIndex = (aliveCount == 1) ? lastAlive : -1;
            } else if (match->elapsedSeconds >= PVP_ROUND_LIMIT_SECONDS) {
                match->finished = true;
                ResolveWinnerFromScores(match);
            }
        } else if (match->mode == MODE_PVAI) {
            if (aliveCount <= 1) {
                match->finished = true;
                match->winnerIndex = (aliveCount == 1) ? lastAlive : -1;
            }
        }
    }

    if (match->finished) {
        game->screen = SCREEN_GAME_OVER;
    }
}

static void ActivateMenuItem(GameState *game, int index) {
    if (index == 0) {
        game->selectedMode = MODE_SOLO;
        ResetPlayerSetup(game);
        game->screen = SCREEN_PLAYER_SETUP;
    } else if (index == 1) {
        game->selectedMode = MODE_PVP;
        ResetPlayerSetup(game);
        game->screen = SCREEN_PLAYER_SETUP;
    } else if (index == 2) {
        game->selectedMode = MODE_PVAI;
        ResetPlayerSetup(game);
        game->screen = SCREEN_PLAYER_SETUP;
    } else {
        game->requestExit = true;
    }
}

static void HandleMenuInput(GameState *game) {
    int index;
    Vector2 mouse = GetMousePosition();

    for (index = 0; index < MENU_ITEM_COUNT; ++index) {
        Rectangle itemRect = GetMenuItemRect(index);
        if (CheckCollisionPointRec(mouse, itemRect)) {
            game->menuIndex = index;
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                ActivateMenuItem(game, index);
                return;
            }
        }
    }

    if (IsKeyPressed(KEY_UP)) {
        game->menuIndex = (game->menuIndex + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
    }
    if (IsKeyPressed(KEY_DOWN)) {
        game->menuIndex = (game->menuIndex + 1) % MENU_ITEM_COUNT;
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        ActivateMenuItem(game, game->menuIndex);
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        game->requestExit = true;
    }
}

static void HandleNameTyping(GameState *game) {
    int pressedChar;

    pressedChar = GetCharPressed();
    while (pressedChar > 0) {
        if (game->nameInputLength < MAX_NAME_LENGTH) {
            if (isalnum((unsigned char)pressedChar) || pressedChar == ' ' || pressedChar == '_' || pressedChar == '-') {
                game->nameInput[game->nameInputLength] = (char)pressedChar;
                game->nameInputLength += 1;
                game->nameInput[game->nameInputLength] = '\0';
            }
        }

        pressedChar = GetCharPressed();
    }

    if (IsKeyPressed(KEY_BACKSPACE) && game->nameInputLength > 0) {
        game->nameInputLength -= 1;
        game->nameInput[game->nameInputLength] = '\0';
    }

    if (IsKeyPressed(KEY_ENTER)) {
        char sanitizedName[MAX_NAME_LENGTH + 1];
        int existingIndex;

        CopyText(sanitizedName, sizeof(sanitizedName), game->nameInput);
        TrimName(sanitizedName);

        if (sanitizedName[0] == '\0') {
            SetStatusMessage(game, "Name cannot be empty.", 2.0f);
            return;
        }

        if (!PlayerStoreAdd(&game->players, sanitizedName)) {
            SetStatusMessage(game, "Cannot add more names.", 2.0f);
            return;
        }

        existingIndex = FindPlayerIndex(&game->players, sanitizedName);
        if (existingIndex >= 0) {
            game->selectedNameIndex[game->activeSetupPlayer] = existingIndex;
        }

        if (SavePlayersToJson(&game->players)) {
            SetStatusMessage(game, "Name saved to players.json", 2.5f);
        } else {
            SetStatusMessage(game, "Failed to save players.json", 2.5f);
        }

        game->enteringName = false;
        game->nameInput[0] = '\0';
        game->nameInputLength = 0;
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        game->enteringName = false;
        game->nameInput[0] = '\0';
        game->nameInputLength = 0;
    }
}

static void StartNameEntry(GameState *game) {
    game->enteringName = true;
    game->nameInput[0] = '\0';
    game->nameInputLength = 0;
}

static void HandleSetupInput(GameState *game) {
    int requiredHumans = GetHumanCountForMode(game->selectedMode);
    int activeIndex = game->activeSetupPlayer;
    int selected = game->selectedNameIndex[activeIndex];
    int start;
    int end;
    int index;
    Vector2 mouse;

    if (game->enteringName) {
        HandleNameTyping(game);
        return;
    }

    if (game->players.count <= 0) {
        EnsureDefaultPlayers(&game->players);
    }

    game->selectedAIDifficulty = (AIDifficulty)ClampInt((int)game->selectedAIDifficulty, AI_EASY, AI_HARD);

    selected = ClampInt(selected, 0, game->players.count - 1);
    game->selectedNameIndex[activeIndex] = selected;

    if (IsKeyPressed(KEY_UP)) {
        selected = (selected + game->players.count - 1) % game->players.count;
        game->selectedNameIndex[activeIndex] = selected;
    }
    if (IsKeyPressed(KEY_DOWN)) {
        selected = (selected + 1) % game->players.count;
        game->selectedNameIndex[activeIndex] = selected;
    }

    if (IsKeyPressed(KEY_O)) {
        game->advancedMapEnabled = !game->advancedMapEnabled;
    }

    if (game->selectedMode == MODE_PVAI) {
        if (IsKeyPressed(KEY_RIGHT)) {
            game->selectedAIDifficulty = (AIDifficulty)(((int)game->selectedAIDifficulty + 1) % AI_COUNT);
        }
        if (IsKeyPressed(KEY_LEFT)) {
            game->selectedAIDifficulty = (AIDifficulty)(((int)game->selectedAIDifficulty + AI_COUNT - 1) % AI_COUNT);
        }
    }

    if (requiredHumans == 2 && IsKeyPressed(KEY_TAB)) {
        game->activeSetupPlayer = 1 - game->activeSetupPlayer;
    }

    if (IsKeyPressed(KEY_N)) {
        StartNameEntry(game);
        return;
    }

    if (IsKeyPressed(KEY_ENTER)) {
        StartMatch(game);
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        game->screen = SCREEN_MENU;
        return;
    }

    mouse = GetMousePosition();

    start = selected - (SETUP_VISIBLE_NAMES / 2);
    if (start < 0) {
        start = 0;
    }
    if (start > game->players.count - SETUP_VISIBLE_NAMES) {
        start = game->players.count - SETUP_VISIBLE_NAMES;
    }
    if (start < 0) {
        start = 0;
    }

    end = start + SETUP_VISIBLE_NAMES;
    if (end > game->players.count) {
        end = game->players.count;
    }

    for (index = start; index < end; ++index) {
        Rectangle rowRect = GetSetupNameRect(index - start);
        if (CheckCollisionPointRec(mouse, rowRect)) {
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                game->selectedNameIndex[activeIndex] = index;
            }
        }
    }

    if (CheckCollisionPointRec(mouse, GetSetupAddButtonRect()) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        StartNameEntry(game);
        return;
    }

    if (CheckCollisionPointRec(mouse, GetSetupStartButtonRect()) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        StartMatch(game);
        return;
    }

    if (CheckCollisionPointRec(mouse, GetSetupBackButtonRect()) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        game->screen = SCREEN_MENU;
    }
}

static void HandlePlayingInput(GameState *game) {
    if (IsKeyPressed(KEY_P)) {
        game->screen = SCREEN_PAUSED;
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        game->screen = SCREEN_MENU;
        return;
    }

    HandleHumanDirections(&game->match);
}

static void HandlePausedInput(GameState *game) {
    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ENTER)) {
        game->screen = SCREEN_PLAYING;
        return;
    }

    if (IsKeyPressed(KEY_M) || IsKeyPressed(KEY_ESCAPE)) {
        game->screen = SCREEN_MENU;
    }
}

static void HandleGameOverInput(GameState *game) {
    if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER)) {
        StartMatch(game);
        return;
    }

    if (IsKeyPressed(KEY_M) || IsKeyPressed(KEY_ESCAPE)) {
        game->screen = SCREEN_MENU;
    }
}

static void DrawBackgroundDecor(const GameState *game) {
    int index;

    DrawRectangleGradientV(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, (Color){10, 24, 34, 255}, (Color){4, 11, 16, 255});

    for (index = 0; index < 8; ++index) {
        float phase = game->uiTime * 0.42f + (float)index * 0.63f;
        float x = 120.0f + (float)index * 150.0f + 26.0f * sinf(phase);
        float y = 90.0f + (float)(index % 3) * 210.0f + 22.0f * cosf(phase * 0.85f);
        float radius = 120.0f + 20.0f * sinf(phase * 0.72f);
        DrawCircleV((Vector2){x, y}, radius, Fade((Color){69, 121, 86, 255}, 0.10f));
    }
}

static void DrawBoard(const MatchState *match) {
    int x;
    int y;
    int index;
    Rectangle boardRect = GetBoardRect();

    DrawRectangleRounded((Rectangle){boardRect.x - 10.0f, boardRect.y - 10.0f, boardRect.width + 20.0f, boardRect.height + 20.0f},
                         0.02f,
                         8,
                         Fade(BLACK, 0.34f));

    DrawRectangleRounded(boardRect, 0.02f, 8, (Color){23, 48, 31, 255});
    DrawRectangleRounded((Rectangle){boardRect.x + 5.0f, boardRect.y + 5.0f, boardRect.width - 10.0f, boardRect.height - 10.0f},
                         0.02f,
                         8,
                         (Color){29, 59, 38, 255});

    for (y = 0; y < GRID_HEIGHT; ++y) {
        for (x = 0; x < GRID_WIDTH; ++x) {
            Color cellColor = ((x + y) % 2 == 0) ? (Color){34, 70, 44, 255} : (Color){30, 64, 40, 255};
            DrawRectangle(BOARD_OFFSET_X + x * CELL_SIZE, BOARD_OFFSET_Y + y * CELL_SIZE, CELL_SIZE, CELL_SIZE, cellColor);
        }
    }

    for (index = 0; index < match->obstacleCount; ++index) {
        Cell obstacle = match->obstacles[index];
        float px = (float)(BOARD_OFFSET_X + obstacle.x * CELL_SIZE);
        float py = (float)(BOARD_OFFSET_Y + obstacle.y * CELL_SIZE);
        Rectangle obstacleRect = {px + 2.0f, py + 2.0f, (float)CELL_SIZE - 4.0f, (float)CELL_SIZE - 4.0f};

        DrawRectangleRounded(obstacleRect, 0.25f, 8, (Color){88, 98, 114, 255});
        DrawRectangleRounded((Rectangle){obstacleRect.x + 3.0f,
                                         obstacleRect.y + 3.0f,
                                         obstacleRect.width - 6.0f,
                                         obstacleRect.height - 6.0f},
                             0.18f,
                             8,
                             (Color){118, 127, 145, 255});
        DrawRectangleLinesEx(obstacleRect, 1.5f, Fade(BLACK, 0.45f));
    }

    for (x = 0; x <= GRID_WIDTH; ++x) {
        DrawLine(BOARD_OFFSET_X + x * CELL_SIZE,
                 BOARD_OFFSET_Y,
                 BOARD_OFFSET_X + x * CELL_SIZE,
                 BOARD_OFFSET_Y + BOARD_PIXEL_HEIGHT,
                 Fade(BLACK, 0.18f));
    }

    for (y = 0; y <= GRID_HEIGHT; ++y) {
        DrawLine(BOARD_OFFSET_X,
                 BOARD_OFFSET_Y + y * CELL_SIZE,
                 BOARD_OFFSET_X + BOARD_PIXEL_WIDTH,
                 BOARD_OFFSET_Y + y * CELL_SIZE,
                 Fade(BLACK, 0.18f));
    }
}

static void DrawSnakeSegment(const GameState *game,
                             Cell cell,
                             bool isHead,
                             Direction direction,
                             Color tint) {
    Vector2 pixel = CellToPixel(cell);
    Rectangle destination = {pixel.x + 1.0f, pixel.y + 1.0f, (float)CELL_SIZE - 2.0f, (float)CELL_SIZE - 2.0f};

    if (game->texturesReady) {
        Texture2D texture = isHead ? game->headTexture : game->snakeTexture;
        Rectangle source = {0.0f, 0.0f, (float)texture.width, (float)texture.height};
        Vector2 origin = {destination.width * 0.5f, destination.height * 0.5f};
        float rotation = isHead ? DirectionRotationDegrees(direction) : 0.0f;

        DrawTexturePro(texture, source, destination, origin, rotation, tint);
    } else {
        DrawRectangleRounded(destination, 0.28f, 8, tint);
    }
}

static void DrawSnakeEntity(const GameState *game, const SnakeEntity *snake) {
    int segment;

    if (!snake->alive && snake->length <= 0) {
        return;
    }

    for (segment = snake->length - 1; segment >= 0; --segment) {
        bool isHead = (segment == 0);
        Color tint = isHead ? snake->headTint : snake->bodyTint;

        if (!snake->alive) {
            tint = Fade(tint, 0.45f);
        }

        DrawSnakeSegment(game, snake->body[segment], isHead, snake->direction, tint);
    }
}

static void DrawFood(const GameState *game, const Food *food) {
    Vector2 pixel;
    Rectangle destination;
    float pulse;
    float size;
    float offset;

    if (!food->active) {
        return;
    }

    pixel = CellToPixel(food->position);
    pulse = 0.88f + 0.16f * sinf(food->pulseTime * 5.0f);
    size = ((float)CELL_SIZE - 4.0f) * pulse;
    offset = ((float)CELL_SIZE - size) * 0.5f;

    destination = (Rectangle){pixel.x + offset, pixel.y + offset, size, size};

    if (game->texturesReady) {
        Rectangle source = {0.0f, 0.0f, (float)game->foodTexture.width, (float)game->foodTexture.height};
        DrawTexturePro(game->foodTexture, source, destination, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
    } else {
        DrawRectangleRounded(destination, 0.4f, 8, RED);
    }
}

static void DrawHudCard(const SnakeEntity *snake, float x, float y, float width) {
    Rectangle card = {x, y, width, 90.0f};
    Color statusColor = snake->alive ? (Color){133, 214, 135, 255} : (Color){220, 112, 112, 255};

    DrawRectangleRounded(card, 0.12f, 8, Fade((Color){12, 24, 30, 255}, 0.88f));
    DrawRectangleLinesEx(card, 2.0f, Fade(snake->bodyTint, 0.92f));

    DrawText(snake->name, (int)(card.x + 14.0f), (int)(card.y + 10.0f), 26, RAYWHITE);
    DrawText(TextFormat("Score: %d", snake->score), (int)(card.x + 14.0f), (int)(card.y + 48.0f), 20, Fade(RAYWHITE, 0.95f));
    DrawText(snake->alive ? "Alive" : "Out", (int)(card.x + width - 74.0f), (int)(card.y + 50.0f), 18, statusColor);
}

static void DrawSidePanel(const GameState *game) {
    const MatchState *match = &game->match;
    Rectangle panel = GetSidePanelRect();
    float cursorY = panel.y + 24.0f;
    int index;

    DrawRectangleRounded(panel, 0.05f, 8, Fade((Color){7, 15, 20, 255}, 0.87f));
    DrawRectangleLinesEx(panel, 2.0f, Fade((Color){118, 172, 118, 255}, 0.72f));

    DrawText("Snake Arena", (int)(panel.x + 20.0f), (int)cursorY, 38, RAYWHITE);
    cursorY += 52.0f;

    DrawText(TextFormat("Mode: %s", kModeNames[match->mode]), (int)(panel.x + 20.0f), (int)cursorY, 24, Fade(RAYWHITE, 0.92f));
    cursorY += 34.0f;

    DrawText(TextFormat("Map: %s", match->advancedMapEnabled ? "Advanced" : "Classic"),
             (int)(panel.x + 20.0f),
             (int)cursorY,
             22,
             Fade((Color){189, 205, 225, 255}, 0.92f));
    cursorY += 30.0f;

    if (match->mode == MODE_PVAI) {
        DrawText(TextFormat("AI: %s", kAiDifficultyNames[match->aiDifficulty]),
                 (int)(panel.x + 20.0f),
                 (int)cursorY,
                 22,
                 Fade((Color){236, 212, 156, 255}, 0.95f));
        cursorY += 30.0f;
    }

    DrawText(TextFormat("Level: %d", match->level), (int)(panel.x + 20.0f), (int)cursorY, 24, Fade((Color){170, 220, 140, 255}, 0.96f));
    cursorY += 34.0f;

    DrawText(TextFormat("Speed: %.2f cells/s", 1.0f / match->tickDuration), (int)(panel.x + 20.0f), (int)cursorY, 20, Fade(RAYWHITE, 0.9f));
    cursorY += 30.0f;

    if (match->mode == MODE_PVP) {
        float remaining = PVP_ROUND_LIMIT_SECONDS - match->elapsedSeconds;
        if (remaining < 0.0f) {
            remaining = 0.0f;
        }
        DrawText(TextFormat("Round timer: %.0fs", remaining), (int)(panel.x + 20.0f), (int)cursorY, 20, Fade((Color){236, 204, 132, 255}, 0.95f));
        cursorY += 34.0f;
    } else {
        DrawText(TextFormat("Elapsed: %.0fs", match->elapsedSeconds), (int)(panel.x + 20.0f), (int)cursorY, 20, Fade((Color){216, 211, 180, 255}, 0.92f));
        cursorY += 34.0f;
    }

    for (index = 0; index < match->snakeCount; ++index) {
        DrawHudCard(&match->snakes[index], panel.x + 16.0f, cursorY, panel.width - 32.0f);
        cursorY += 108.0f;
    }

    cursorY += 8.0f;
    DrawText("Controls", (int)(panel.x + 20.0f), (int)cursorY, 24, Fade(RAYWHITE, 0.92f));
    cursorY += 34.0f;

    if (match->mode == MODE_PVP) {
        DrawText("P1: Arrows", (int)(panel.x + 20.0f), (int)cursorY, 20, Fade(RAYWHITE, 0.88f));
        cursorY += 26.0f;
        DrawText("P2: WASD", (int)(panel.x + 20.0f), (int)cursorY, 20, Fade(RAYWHITE, 0.88f));
        cursorY += 26.0f;
    } else {
        DrawText("Move: Arrows or WASD", (int)(panel.x + 20.0f), (int)cursorY, 20, Fade(RAYWHITE, 0.88f));
        cursorY += 26.0f;
    }

    DrawText("P: Pause", (int)(panel.x + 20.0f), (int)cursorY, 20, Fade(RAYWHITE, 0.88f));
    cursorY += 26.0f;
    DrawText("Esc: Back to menu", (int)(panel.x + 20.0f), (int)cursorY, 20, Fade(RAYWHITE, 0.88f));
}

static void DrawLevelBanner(const MatchState *match) {
    if (match->levelBannerTimer <= 0.0f) {
        return;
    }

    {
        float alpha = ClampFloat(match->levelBannerTimer / 2.2f, 0.0f, 1.0f);
        Rectangle banner = {(float)(WINDOW_WIDTH / 2 - 180), 42.0f, 360.0f, 56.0f};
        DrawRectangleRounded(banner, 0.2f, 8, Fade((Color){12, 26, 16, 255}, 0.85f * alpha));
        DrawRectangleLinesEx(banner, 2.0f, Fade((Color){150, 220, 136, 255}, alpha));
        DrawText(TextFormat("LEVEL %d", match->level), (int)(banner.x + 112.0f), (int)(banner.y + 14.0f), 30, Fade(RAYWHITE, alpha));
    }
}

static void DrawStatusMessage(const GameState *game) {
    int textWidth;
    Rectangle bubble;

    if (game->statusMessageTimer <= 0.0f || game->statusMessage[0] == '\0') {
        return;
    }

    textWidth = MeasureText(game->statusMessage, 22);
    bubble = (Rectangle){(float)(WINDOW_WIDTH / 2 - textWidth / 2 - 20), 24.0f, (float)(textWidth + 40), 40.0f};

    DrawRectangleRounded(bubble, 0.2f, 8, Fade((Color){8, 17, 21, 255}, 0.84f));
    DrawRectangleLinesEx(bubble, 2.0f, Fade((Color){148, 198, 153, 255}, 0.88f));
    DrawText(game->statusMessage, (int)(bubble.x + 20.0f), (int)(bubble.y + 10.0f), 22, RAYWHITE);
}

static void DrawPlayingScene(const GameState *game) {
    const MatchState *match = &game->match;
    int index;

    DrawBackgroundDecor(game);
    DrawBoard(match);
    DrawFood(game, &match->food);

    for (index = 0; index < match->snakeCount; ++index) {
        DrawSnakeEntity(game, &match->snakes[index]);
    }

    DrawSidePanel(game);
    DrawLevelBanner(match);
    DrawStatusMessage(game);
}

static void DrawMenuScreen(const GameState *game) {
    int index;
    Vector2 mouse = GetMousePosition();

    DrawBackgroundDecor(game);

    DrawText("SNAKE APEX", WINDOW_WIDTH / 2 - 240, 120, 82, RAYWHITE);
    DrawText("Desktop C11 game with levels, PvP and PvAI", WINDOW_WIDTH / 2 - 250, 210, 28, Fade((Color){198, 220, 195, 255}, 0.95f));

    for (index = 0; index < MENU_ITEM_COUNT; ++index) {
        Rectangle itemRect = GetMenuItemRect(index);
        bool hovered = CheckCollisionPointRec(mouse, itemRect);
        bool selected = (index == game->menuIndex);
        Color fillColor = selected ? (Color){83, 131, 85, 255} : (Color){34, 59, 41, 255};

        if (hovered) {
            fillColor = LerpColor(fillColor, (Color){107, 148, 94, 255}, 0.35f);
        }

        DrawRectangleRounded(itemRect, 0.25f, 8, Fade(fillColor, 0.95f));
        DrawRectangleLinesEx(itemRect, 2.0f, selected ? Fade((Color){188, 235, 170, 255}, 0.95f) : Fade((Color){93, 141, 99, 255}, 0.8f));
        DrawText(kMenuItems[index],
                 (int)(itemRect.x + itemRect.width / 2.0f - (float)MeasureText(kMenuItems[index], 32) / 2.0f),
                 (int)(itemRect.y + 16.0f),
                 32,
                 RAYWHITE);
    }

    DrawText("Use Arrow keys + Enter or mouse", WINDOW_WIDTH / 2 - 195, 650, 24, Fade(RAYWHITE, 0.86f));
    DrawText("Esc to quit", WINDOW_WIDTH / 2 - 60, 682, 22, Fade(RAYWHITE, 0.75f));

    if (game->externalSkinLoaded) {
        DrawText("Snake skin: external texture", 24, WINDOW_HEIGHT - 34, 20, Fade((Color){176, 222, 169, 255}, 0.9f));
    } else {
        DrawText("Snake skin: procedural realistic texture", 24, WINDOW_HEIGHT - 34, 20, Fade((Color){176, 222, 169, 255}, 0.9f));
    }

    DrawStatusMessage(game);
}

static void DrawSetupScreen(const GameState *game) {
    int requiredHumans = GetHumanCountForMode(game->selectedMode);
    int activePlayer = game->activeSetupPlayer;
    int selected = game->selectedNameIndex[activePlayer];
    int start;
    int end;
    int index;
    Vector2 mouse = GetMousePosition();

    DrawBackgroundDecor(game);

    DrawText("Player Setup", 118, 92, 66, RAYWHITE);
    DrawText(TextFormat("Mode: %s", kModeNames[game->selectedMode]), 126, 165, 30, Fade((Color){194, 222, 186, 255}, 0.95f));

    DrawRectangleRounded((Rectangle){112.0f, 210.0f, 440.0f, 500.0f}, 0.06f, 8, Fade((Color){8, 17, 22, 255}, 0.86f));
    DrawRectangleLinesEx((Rectangle){112.0f, 210.0f, 440.0f, 500.0f}, 2.0f, Fade((Color){106, 156, 108, 255}, 0.8f));

    for (index = 0; index < requiredHumans; ++index) {
        Rectangle slotRect = {590.0f, 470.0f + (float)index * 82.0f, 300.0f, 70.0f};
        bool active = (index == activePlayer);
        int chosenIndex = game->selectedNameIndex[index];

        chosenIndex = ClampInt(chosenIndex, 0, game->players.count - 1);

        DrawRectangleRounded(slotRect, 0.15f, 8, Fade((Color){13, 26, 33, 255}, 0.92f));
        DrawRectangleLinesEx(slotRect, 2.0f, active ? Fade((Color){170, 220, 136, 255}, 0.95f) : Fade((Color){95, 134, 98, 255}, 0.8f));

        DrawText(TextFormat("P%d", index + 1), (int)(slotRect.x + 12.0f), (int)(slotRect.y + 18.0f), 30, Fade((Color){206, 226, 197, 255}, 0.95f));
        DrawText(game->players.names[chosenIndex], (int)(slotRect.x + 62.0f), (int)(slotRect.y + 24.0f), 26, RAYWHITE);
    }

    selected = ClampInt(selected, 0, game->players.count - 1);

    start = selected - (SETUP_VISIBLE_NAMES / 2);
    if (start < 0) {
        start = 0;
    }
    if (start > game->players.count - SETUP_VISIBLE_NAMES) {
        start = game->players.count - SETUP_VISIBLE_NAMES;
    }
    if (start < 0) {
        start = 0;
    }

    end = start + SETUP_VISIBLE_NAMES;
    if (end > game->players.count) {
        end = game->players.count;
    }

    for (index = start; index < end; ++index) {
        Rectangle rowRect = GetSetupNameRect(index - start);
        bool isSelected = (index == selected);
        bool hovered = CheckCollisionPointRec(mouse, rowRect);
        Color rowColor = isSelected ? (Color){69, 106, 70, 255} : (Color){26, 46, 33, 255};

        if (hovered) {
            rowColor = LerpColor(rowColor, (Color){96, 127, 84, 255}, 0.24f);
        }

        DrawRectangleRounded(rowRect, 0.12f, 8, Fade(rowColor, 0.96f));
        DrawRectangleLinesEx(rowRect, 1.5f, isSelected ? Fade((Color){167, 218, 146, 255}, 0.95f) : Fade((Color){76, 111, 73, 255}, 0.8f));

        DrawText(game->players.names[index], (int)(rowRect.x + 14.0f), (int)(rowRect.y + 8.0f), 24, RAYWHITE);
    }

    {
        Rectangle addButton = GetSetupAddButtonRect();
        Rectangle startButton = GetSetupStartButtonRect();
        Rectangle backButton = GetSetupBackButtonRect();

        DrawRectangleRounded(addButton, 0.2f, 8, Fade((Color){42, 86, 69, 255}, 0.96f));
        DrawRectangleRounded(startButton, 0.2f, 8, Fade((Color){55, 114, 76, 255}, 0.96f));
        DrawRectangleRounded(backButton, 0.2f, 8, Fade((Color){58, 74, 82, 255}, 0.96f));

        DrawRectangleLinesEx(addButton, 2.0f, Fade((Color){147, 212, 169, 255}, 0.85f));
        DrawRectangleLinesEx(startButton, 2.0f, Fade((Color){176, 231, 155, 255}, 0.85f));
        DrawRectangleLinesEx(backButton, 2.0f, Fade((Color){164, 189, 198, 255}, 0.85f));

        DrawText("New Name (N)", (int)(addButton.x + 34.0f), (int)(addButton.y + 14.0f), 24, RAYWHITE);
        DrawText("Start Match", (int)(startButton.x + 38.0f), (int)(startButton.y + 14.0f), 24, RAYWHITE);
        DrawText("Back", (int)(backButton.x + 84.0f), (int)(backButton.y + 14.0f), 24, RAYWHITE);
    }

    DrawText("Use Up/Down to select name", 590, 225, 24, Fade(RAYWHITE, 0.9f));
    if (requiredHumans == 2) {
        DrawText("Tab switches active player", 590, 260, 22, Fade(RAYWHITE, 0.82f));
    }
    DrawText("Enter starts the game", 590, 290, 22, Fade(RAYWHITE, 0.82f));
    DrawText(TextFormat("Advanced map [O]: %s", game->advancedMapEnabled ? "ON" : "OFF"),
             590,
             322,
             22,
             Fade((Color){188, 208, 228, 255}, 0.9f));
    if (game->selectedMode == MODE_PVAI) {
        DrawText(TextFormat("AI [Left/Right]: %s", kAiDifficultyNames[game->selectedAIDifficulty]),
                 590,
                 354,
                 22,
                 Fade((Color){236, 212, 156, 255}, 0.9f));
    }

    if (game->enteringName) {
        Rectangle overlay = {240.0f, 300.0f, 800.0f, 180.0f};
        DrawRectangleRounded(overlay, 0.1f, 8, Fade(BLACK, 0.82f));
        DrawRectangleLinesEx(overlay, 2.0f, Fade((Color){175, 228, 165, 255}, 0.92f));

        DrawText("Type a new player name", (int)(overlay.x + 220.0f), (int)(overlay.y + 24.0f), 34, RAYWHITE);
        DrawRectangleRounded((Rectangle){overlay.x + 50.0f, overlay.y + 80.0f, overlay.width - 100.0f, 60.0f},
                             0.12f,
                             8,
                             Fade((Color){19, 35, 26, 255}, 0.94f));
        DrawText(game->nameInput, (int)(overlay.x + 72.0f), (int)(overlay.y + 96.0f), 32, RAYWHITE);
        DrawText("Enter: save    Esc: cancel", (int)(overlay.x + 240.0f), (int)(overlay.y + 148.0f), 24, Fade(RAYWHITE, 0.88f));
    }

    DrawStatusMessage(game);
}

static void DrawPauseOverlay(void) {
    Rectangle overlay = {(float)(WINDOW_WIDTH / 2 - 260), (float)(WINDOW_HEIGHT / 2 - 120), 520.0f, 240.0f};

    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Fade(BLACK, 0.52f));
    DrawRectangleRounded(overlay, 0.12f, 8, Fade((Color){7, 16, 20, 255}, 0.9f));
    DrawRectangleLinesEx(overlay, 2.0f, Fade((Color){161, 214, 159, 255}, 0.95f));

    DrawText("PAUSED", WINDOW_WIDTH / 2 - 98, WINDOW_HEIGHT / 2 - 72, 56, RAYWHITE);
    DrawText("Press P or Enter to continue", WINDOW_WIDTH / 2 - 172, WINDOW_HEIGHT / 2 + 8, 28, Fade(RAYWHITE, 0.92f));
    DrawText("Press M to return to menu", WINDOW_WIDTH / 2 - 156, WINDOW_HEIGHT / 2 + 44, 24, Fade(RAYWHITE, 0.82f));
}

static void DrawGameOverOverlay(const GameState *game) {
    const MatchState *match = &game->match;
    Rectangle overlay = {(float)(WINDOW_WIDTH / 2 - 330), (float)(WINDOW_HEIGHT / 2 - 170), 660.0f, 340.0f};
    Rectangle replayButton = {(float)(overlay.x + 28.0f), (float)(overlay.y + 252.0f), 292.0f, 56.0f};
    Rectangle menuButton = {(float)(overlay.x + 340.0f), (float)(overlay.y + 252.0f), 292.0f, 56.0f};
    char headline[96];

    if (match->mode == MODE_SOLO) {
        CopyText(headline, sizeof(headline), "Game Over");
    } else if (match->winnerIndex >= 0) {
        snprintf(headline, sizeof(headline), "%s wins", match->snakes[match->winnerIndex].name);
    } else {
        CopyText(headline, sizeof(headline), "Draw");
    }

    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Fade(BLACK, 0.58f));
    DrawRectangleRounded(overlay, 0.10f, 8, Fade((Color){6, 14, 18, 255}, 0.92f));
    DrawRectangleLinesEx(overlay, 2.0f, Fade((Color){166, 223, 156, 255}, 0.95f));

    DrawText(headline,
             (int)(overlay.x + overlay.width / 2.0f - (float)MeasureText(headline, 54) / 2.0f),
             (int)(overlay.y + 36.0f),
             54,
             RAYWHITE);

    DrawText(TextFormat("Level reached: %d", match->level), (int)(overlay.x + 32.0f), (int)(overlay.y + 126.0f), 32, Fade(RAYWHITE, 0.9f));

    if (match->snakeCount == 1) {
        DrawText(TextFormat("Score: %d", match->snakes[0].score), (int)(overlay.x + 32.0f), (int)(overlay.y + 170.0f), 34, Fade((Color){180, 226, 171, 255}, 0.95f));
    } else {
        DrawText(TextFormat("%s: %d", match->snakes[0].name, match->snakes[0].score), (int)(overlay.x + 32.0f), (int)(overlay.y + 170.0f), 30, Fade((Color){170, 216, 160, 255}, 0.95f));
        DrawText(TextFormat("%s: %d", match->snakes[1].name, match->snakes[1].score), (int)(overlay.x + 32.0f), (int)(overlay.y + 208.0f), 30, Fade((Color){230, 188, 141, 255}, 0.95f));
    }

    DrawRectangleRounded(replayButton, 0.18f, 8, Fade((Color){18, 76, 36, 255}, 0.96f));
    DrawRectangleLinesEx(replayButton, 2.0f, Fade((Color){199, 240, 178, 255}, 0.98f));
    DrawText("R or Enter: Replay",
             (int)(replayButton.x + replayButton.width / 2.0f - (float)MeasureText("R or Enter: Replay", 27) / 2.0f),
             (int)(replayButton.y + 14.0f),
             27,
             RAYWHITE);

    DrawRectangleRounded(menuButton, 0.18f, 8, Fade((Color){45, 57, 76, 255}, 0.96f));
    DrawRectangleLinesEx(menuButton, 2.0f, Fade((Color){198, 221, 247, 255}, 0.98f));
    DrawText("M or Esc: Menu",
             (int)(menuButton.x + menuButton.width / 2.0f - (float)MeasureText("M or Esc: Menu", 27) / 2.0f),
             (int)(menuButton.y + 14.0f),
             27,
             RAYWHITE);
}

void GameInit(GameState *game) {
    memset(game, 0, sizeof(*game));

    SetRandomSeed((unsigned int)time(NULL));

    game->screen = SCREEN_MENU;
    game->selectedMode = MODE_SOLO;
    game->selectedAIDifficulty = AI_NORMAL;
    game->advancedMapEnabled = false;
    game->menuIndex = 0;
    game->selectedNameIndex[0] = 0;
    game->selectedNameIndex[1] = 1;
    game->statusMessageTimer = 0.0f;
    game->uiTime = 0.0f;
    game->requestExit = false;

    LoadPlayersFromJson(&game->players);
    EnsureDefaultPlayers(&game->players);

    if (game->players.count == 1) {
        game->selectedNameIndex[1] = 0;
    } else {
        game->selectedNameIndex[1] = 1;
    }

    LoadGameTextures(game);

    if (game->externalSkinLoaded) {
        SetStatusMessage(game, "External snake avatar texture loaded.", 3.0f);
    } else {
        SetStatusMessage(game, "Using procedural realistic snake avatar.", 3.0f);
    }

    SavePlayersToJson(&game->players);
}

void GameShutdown(GameState *game) {
    SavePlayersToJson(&game->players);
    UnloadGameTextures(game);
}

void GameHandleInput(GameState *game) {
    if (game->screen == SCREEN_MENU) {
        HandleMenuInput(game);
    } else if (game->screen == SCREEN_PLAYER_SETUP) {
        HandleSetupInput(game);
    } else if (game->screen == SCREEN_PLAYING) {
        HandlePlayingInput(game);
    } else if (game->screen == SCREEN_PAUSED) {
        HandlePausedInput(game);
    } else if (game->screen == SCREEN_GAME_OVER) {
        HandleGameOverInput(game);
    }
}

void GameUpdate(GameState *game) {
    float frameTime = GetFrameTime();

    game->uiTime += frameTime;

    if (game->statusMessageTimer > 0.0f) {
        game->statusMessageTimer -= frameTime;
        if (game->statusMessageTimer <= 0.0f) {
            game->statusMessageTimer = 0.0f;
            game->statusMessage[0] = '\0';
        }
    }

    if (game->screen == SCREEN_PLAYING) {
        MatchState *match = &game->match;

        match->food.pulseTime += frameTime;
        if (match->levelBannerTimer > 0.0f) {
            match->levelBannerTimer -= frameTime;
            if (match->levelBannerTimer < 0.0f) {
                match->levelBannerTimer = 0.0f;
            }
        }

        match->elapsedSeconds += frameTime;
        match->tickAccumulator += frameTime;

        while (match->tickAccumulator >= match->tickDuration && !match->finished) {
            match->tickAccumulator -= match->tickDuration;

            if (match->mode == MODE_PVAI && match->snakeCount > 1 && match->snakes[1].alive) {
                Direction aiDirection = ChooseAiDirection(match, 1);
                RequestDirection(&match->snakes[1], aiDirection);
            }

            AdvanceMatchOneTick(game);
        }
    }
}

void GameDraw(const GameState *game) {
    if (game->screen == SCREEN_MENU) {
        DrawMenuScreen(game);
    } else if (game->screen == SCREEN_PLAYER_SETUP) {
        DrawSetupScreen(game);
    } else if (game->screen == SCREEN_PLAYING) {
        DrawPlayingScene(game);
    } else if (game->screen == SCREEN_PAUSED) {
        DrawPlayingScene(game);
        DrawPauseOverlay();
    } else if (game->screen == SCREEN_GAME_OVER) {
        DrawPlayingScene(game);
        DrawGameOverOverlay(game);
    }
}

int GetWindowWidthPx(void) {
    return WINDOW_WIDTH;
}

int GetWindowHeightPx(void) {
    return WINDOW_HEIGHT;
}
