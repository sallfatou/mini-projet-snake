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
#define LEADERBOARD_FILE_PATH "leaderboard_local.txt"
#define LEADERBOARD_FILE_TMP "leaderboard_local.tmp"
#define LEADERBOARD_MAX_ENTRIES 5

#define LEVEL_STEP_SCORE 60
#define LEVEL_MAX 10
#define BASE_TICK_DURATION 0.20f
#define LEVEL_TICK_STEP 0.013f
#define MIN_TICK_DURATION 0.055f
#define PVP_ROUND_LIMIT_SECONDS 180.0f

#define NORMAL_FOOD_SCORE 10
#define GOLDEN_FOOD_SCORE 25
#define GOLDEN_FOOD_CHANCE_PERCENT 16
#define GOLDEN_FOOD_MIN_LEVEL 2
#define GOLDEN_FOOD_LIFETIME_SECONDS 8.0f
#define DANGER_FOOD_CHANCE_PERCENT 36
#define DANGER_FOOD_MIN_LEVEL 2
#define FRUIT_NEAR_SNAKE_CHANCE_PERCENT 65
#define FRUIT_NEAR_SNAKE_MIN_DISTANCE 2
#define FRUIT_NEAR_SNAKE_MAX_DISTANCE 9
#define LEVEL_THEME_COUNT 6
#define COMBO_WINDOW_SECONDS 4.25f
#define COMBO_BONUS_STEP 4
#define COMBO_BONUS_MAX 24
#define MATCH_INTRO_COUNTDOWN_SECONDS 3.0f
#define MATCH_INTRO_GO_SECONDS 1.05f

#define MENU_ITEM_COUNT 4
#define SETUP_VISIBLE_NAMES 10
#define OBSTACLE_SPAWN_SAFE_MARGIN 2

static const char *kModeNames[MODE_COUNT] = {"Solo", "PvP", "PvAI"};
static const char *kAiDifficultyNames[AI_COUNT] = {"Easy", "Normal", "Hard"};
static const char *kMenuItems[MENU_ITEM_COUNT] = {"Start Solo", "Start PvP", "Start PvAI", "Quit"};
static const char *kFruitNames[FRUIT_COUNT] = {"Apple", "Orange", "Grape", "Kiwi"};
static const char *kCreatorName = "Fatoumata Sall";
static const char *kCreatorSignature = "Cree par Fatoumata Sall";
static const char *kThemeNames[LEVEL_THEME_COUNT] = {
    "Jungle Fatou",
    "Neon Queen",
    "Royal Emerald",
    "Fatoumata",
    "Sall",
    "Fatou Sall"
};
static const char *kStartWords[] = {
    "GO QUEEN!",
    "FATOU FIRE!",
    "SALL ENERGY!",
    "ROYAL START!",
    "SERPENT MODE!"
};
static const char *kEncouragementLines[] = {
    "Fatoumata Sall: bravo %s! %s t apporte de la force.",
    "Fatoumata Sall: excellent %s! Continue, tu montes.",
    "Fatoumata Sall: super %s! Ton rythme est top.",
    "Fatoumata Sall: bien joue %s! Tu geres ce serpent.",
    "Fatoumata Sall: avance %s! %s te booste.",
    "Fatoumata Sall: magnifique %s! La victoire arrive."
};
static const Color kFruitColors[FRUIT_COUNT] = {
    {220, 74, 74, 255},
    {238, 146, 46, 255},
    {164, 103, 208, 255},
    {118, 196, 94, 255}
};
static const Color kSnakeBodyThemes[LEVEL_THEME_COUNT][2] = {
    {{116, 184, 90, 255}, {190, 143, 88, 255}},
    {{56, 230, 214, 255}, {246, 93, 177, 255}},
    {{45, 132, 103, 255}, {186, 152, 66, 255}},
    {{219, 118, 166, 255}, {255, 173, 95, 255}},
    {{74, 166, 238, 255}, {137, 219, 159, 255}},
    {{108, 116, 232, 255}, {247, 144, 206, 255}}
};
static const Color kSnakeHeadThemes[LEVEL_THEME_COUNT][2] = {
    {{170, 222, 132, 255}, {235, 190, 137, 255}},
    {{140, 250, 236, 255}, {255, 152, 208, 255}},
    {{89, 194, 151, 255}, {245, 216, 120, 255}},
    {{245, 166, 206, 255}, {255, 206, 144, 255}},
    {{116, 199, 255, 255}, {179, 239, 196, 255}},
    {{146, 157, 246, 255}, {255, 183, 226, 255}}
};

typedef struct {
    char name[MAX_NAME_LENGTH + 1];
    int score;
    int level;
    int combo;
    int fruits;
    float elapsedSeconds;
    GameMode mode;
} LeaderboardEntry;

static Font gUiFont;
static bool gUiFontLoaded = false;
static LeaderboardEntry gLeaderboard[LEADERBOARD_MAX_ENTRIES];
static int gLeaderboardCount = 0;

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

static void FitTextWithEllipsis(char *destination,
                                size_t destinationSize,
                                const char *source,
                                int fontSize,
                                int maxWidth) {
    size_t length;

    if (destinationSize == 0) {
        return;
    }

    destination[0] = '\0';

    if (source == NULL || maxWidth <= 0) {
        return;
    }

    CopyText(destination, destinationSize, source);
    if (MeasureText(destination, fontSize) <= maxWidth) {
        return;
    }

    if (MeasureText("...", fontSize) > maxWidth) {
        destination[0] = '\0';
        return;
    }

    length = strlen(source);
    while (length > 0) {
        snprintf(destination, destinationSize, "%.*s...", (int)length, source);
        if (MeasureText(destination, fontSize) <= maxWidth) {
            return;
        }
        length -= 1;
    }

    CopyText(destination, destinationSize, "...");
}

static void LoadUIFont(void) {
    const char *fontCandidates[] = {
        "assets/ui_font.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/calibri.ttf"
    };
    int index;

    gUiFontLoaded = false;

    for (index = 0; index < (int)(sizeof(fontCandidates) / sizeof(fontCandidates[0])); ++index) {
        if (!FileExists(fontCandidates[index])) {
            continue;
        }

        gUiFont = LoadFontEx(fontCandidates[index], 64, NULL, 0);
        if (gUiFont.texture.id > 0) {
            SetTextureFilter(gUiFont.texture, TEXTURE_FILTER_BILINEAR);
            gUiFontLoaded = true;
            return;
        }
    }
}

static void UnloadUIFont(void) {
    if (!gUiFontLoaded) {
        return;
    }

    UnloadFont(gUiFont);
    gUiFontLoaded = false;
    gUiFont = (Font){0};
}

static float MeasureUiTextWidth(const char *text, float fontSize) {
    if (text == NULL || text[0] == '\0') {
        return 0.0f;
    }

    if (gUiFontLoaded) {
        return MeasureTextEx(gUiFont, text, fontSize, 1.0f).x;
    }

    return (float)MeasureText(text, (int)fontSize);
}

static void DrawUiText(const char *text, float x, float y, float fontSize, Color color) {
    if (text == NULL || text[0] == '\0') {
        return;
    }

    if (gUiFontLoaded) {
        DrawTextEx(gUiFont, text, (Vector2){x, y}, fontSize, 1.0f, color);
    } else {
        DrawText(text, (int)x, (int)y, (int)fontSize, color);
    }
}

static void FitUiTextWithEllipsis(char *destination,
                                  size_t destinationSize,
                                  const char *source,
                                  float fontSize,
                                  float maxWidth) {
    size_t length;

    if (destinationSize == 0) {
        return;
    }

    destination[0] = '\0';

    if (source == NULL || maxWidth <= 0.0f) {
        return;
    }

    CopyText(destination, destinationSize, source);
    if (MeasureUiTextWidth(destination, fontSize) <= maxWidth) {
        return;
    }

    if (MeasureUiTextWidth("...", fontSize) > maxWidth) {
        destination[0] = '\0';
        return;
    }

    length = strlen(source);
    while (length > 0) {
        snprintf(destination, destinationSize, "%.*s...", (int)length, source);
        if (MeasureUiTextWidth(destination, fontSize) <= maxWidth) {
            return;
        }
        length -= 1;
    }

    CopyText(destination, destinationSize, "...");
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

static int CompareLeaderboardEntries(const LeaderboardEntry *left, const LeaderboardEntry *right) {
    if (left->score != right->score) {
        return (left->score > right->score) ? 1 : -1;
    }
    if (left->level != right->level) {
        return (left->level > right->level) ? 1 : -1;
    }
    if (left->combo != right->combo) {
        return (left->combo > right->combo) ? 1 : -1;
    }
    if (left->fruits != right->fruits) {
        return (left->fruits > right->fruits) ? 1 : -1;
    }
    if (left->elapsedSeconds != right->elapsedSeconds) {
        return (left->elapsedSeconds > right->elapsedSeconds) ? 1 : -1;
    }
    return 0;
}

static void SortLeaderboard(void) {
    int i;
    int j;

    for (i = 0; i < gLeaderboardCount - 1; ++i) {
        for (j = i + 1; j < gLeaderboardCount; ++j) {
            if (CompareLeaderboardEntries(&gLeaderboard[j], &gLeaderboard[i]) > 0) {
                LeaderboardEntry temp = gLeaderboard[i];
                gLeaderboard[i] = gLeaderboard[j];
                gLeaderboard[j] = temp;
            }
        }
    }
}

static bool SaveLeaderboard(void) {
    FILE *file;
    int index;

    file = fopen(LEADERBOARD_FILE_TMP, "wb");
    if (file == NULL) {
        return false;
    }

    for (index = 0; index < gLeaderboardCount; ++index) {
        const LeaderboardEntry *entry = &gLeaderboard[index];
        fprintf(file,
                "%s\t%d\t%d\t%d\t%d\t%.2f\t%d\n",
                entry->name,
                entry->score,
                entry->level,
                entry->combo,
                entry->fruits,
                entry->elapsedSeconds,
                (int)entry->mode);
    }

    fclose(file);

    remove(LEADERBOARD_FILE_PATH);
    if (rename(LEADERBOARD_FILE_TMP, LEADERBOARD_FILE_PATH) != 0) {
        remove(LEADERBOARD_FILE_TMP);
        return false;
    }

    return true;
}

static void LoadLeaderboard(void) {
    FILE *file;
    char line[256];

    gLeaderboardCount = 0;
    memset(gLeaderboard, 0, sizeof(gLeaderboard));

    file = fopen(LEADERBOARD_FILE_PATH, "rb");
    if (file == NULL) {
        return;
    }

    while (fgets(line, (int)sizeof(line), file) != NULL && gLeaderboardCount < LEADERBOARD_MAX_ENTRIES) {
        LeaderboardEntry entry;
        char name[MAX_NAME_LENGTH + 1];
        int score;
        int level;
        int combo;
        int fruits;
        float elapsed;
        int mode;

        if (sscanf(line,
                   "%31[^\t]\t%d\t%d\t%d\t%d\t%f\t%d",
                   name,
                   &score,
                   &level,
                   &combo,
                   &fruits,
                   &elapsed,
                   &mode) != 7) {
            continue;
        }

        CopyText(entry.name, sizeof(entry.name), name);
        TrimName(entry.name);
        if (entry.name[0] == '\0') {
            continue;
        }

        entry.score = score;
        entry.level = ClampInt(level, 1, LEVEL_MAX);
        entry.combo = ClampInt(combo, 0, 999);
        entry.fruits = ClampInt(fruits, 0, 9999);
        entry.elapsedSeconds = elapsed;
        entry.mode = (GameMode)ClampInt(mode, MODE_SOLO, MODE_PVAI);

        gLeaderboard[gLeaderboardCount] = entry;
        gLeaderboardCount += 1;
    }

    fclose(file);
    SortLeaderboard();
}

static const char *GetModeShortName(GameMode mode) {
    if (mode == MODE_PVP) {
        return "PVP";
    }
    if (mode == MODE_PVAI) {
        return "PVAI";
    }
    return "SOLO";
}

static void RegisterMatchInLeaderboard(const MatchState *match) {
    LeaderboardEntry entry;
    int scoreA = match->snakes[0].score;
    int scoreB = (match->snakeCount > 1) ? match->snakes[1].score : scoreA;
    int bestScore = (scoreA > scoreB) ? scoreA : scoreB;
    const char *name = match->snakes[0].name;

    if (match->snakeCount > 1) {
        if (match->winnerIndex >= 0) {
            name = match->snakes[match->winnerIndex].name;
        } else {
            name = (scoreA >= scoreB) ? match->snakes[0].name : match->snakes[1].name;
        }
    }

    memset(&entry, 0, sizeof(entry));
    CopyText(entry.name, sizeof(entry.name), name);
    entry.score = bestScore;
    entry.level = match->level;
    entry.combo = match->maxComboStreak;
    entry.fruits = match->fruitsEatenTotal;
    entry.elapsedSeconds = match->elapsedSeconds;
    entry.mode = match->mode;

    if (gLeaderboardCount < LEADERBOARD_MAX_ENTRIES) {
        gLeaderboard[gLeaderboardCount] = entry;
        gLeaderboardCount += 1;
    } else {
        if (CompareLeaderboardEntries(&entry, &gLeaderboard[gLeaderboardCount - 1]) <= 0) {
            return;
        }
        gLeaderboard[gLeaderboardCount - 1] = entry;
    }

    SortLeaderboard();
    SaveLeaderboard();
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
    Rectangle rectangle = {590.0f, 320.0f, 220.0f, 52.0f};
    return rectangle;
}

static Rectangle GetSetupStartButtonRect(void) {
    Rectangle rectangle = {590.0f, 386.0f, 220.0f, 52.0f};
    return rectangle;
}

static Rectangle GetSetupBackButtonRect(void) {
    Rectangle rectangle = {590.0f, 452.0f, 220.0f, 52.0f};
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

static bool IsCellDanger(const MatchState *match, Cell cell) {
    return match->danger.active && CellsEqual(match->danger.position, cell);
}

static int GetLevelVisualStyle(int level) {
    int normalizedLevel = ClampInt(level, 1, LEVEL_MAX);
    return (normalizedLevel - 1) % 4;
}

static int GetLevelThemeIndex(int level) {
    int normalizedLevel = ClampInt(level, 1, LEVEL_MAX);
    return (normalizedLevel - 1) % LEVEL_THEME_COUNT;
}

static const char *GetCurrentThemeName(const MatchState *match) {
    return kThemeNames[GetLevelThemeIndex(match->level)];
}

static Vector2 DirectionToUnitVector(Direction direction) {
    if (direction == DIR_UP) {
        return (Vector2){0.0f, -1.0f};
    }
    if (direction == DIR_RIGHT) {
        return (Vector2){1.0f, 0.0f};
    }
    if (direction == DIR_DOWN) {
        return (Vector2){0.0f, 1.0f};
    }
    return (Vector2){-1.0f, 0.0f};
}

static void ApplyLevelVisualTheme(MatchState *match) {
    int themeIndex = GetLevelThemeIndex(match->level);
    int snakeIndex;

    for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
        int colorSlot = snakeIndex % 2;
        match->snakes[snakeIndex].bodyTint = kSnakeBodyThemes[themeIndex][colorSlot];
        match->snakes[snakeIndex].headTint = kSnakeHeadThemes[themeIndex][colorSlot];
    }
}

static FruitType PickNextFruitType(FruitType previousType) {
    int candidate = GetRandomValue(0, FRUIT_COUNT - 1);

    if (FRUIT_COUNT > 1 && candidate == (int)previousType) {
        candidate = (candidate + GetRandomValue(1, FRUIT_COUNT - 1)) % FRUIT_COUNT;
    }

    return (FruitType)candidate;
}

static bool IsCellValidForFood(const MatchState *match, Cell cell) {
    if (IsOutOfBounds(cell)) {
        return false;
    }

    if (IsCellOccupiedBySnakes(match, cell) || IsCellObstacle(match, cell) || IsCellDanger(match, cell)) {
        return false;
    }

    return true;
}

static bool PlaceFoodAt(MatchState *match, Cell cell, bool golden) {
    if (!IsCellValidForFood(match, cell)) {
        return false;
    }

    match->food.position = cell;
    match->food.active = true;
    match->food.type = PickNextFruitType(match->food.type);
    match->food.golden = golden;
    match->food.pulseTime = 0.0f;
    match->food.lifetime = golden ? GOLDEN_FOOD_LIFETIME_SECONDS : 0.0f;
    return true;
}

static bool TrySpawnFoodNearSnake(MatchState *match, bool golden) {
    int attempt;

    if (match->snakeCount <= 0) {
        return false;
    }

    for (attempt = 0; attempt < 260; ++attempt) {
        int snakeIndex = GetRandomValue(0, match->snakeCount - 1);
        const SnakeEntity *snake = &match->snakes[snakeIndex];
        Cell candidate;
        int distance;

        if (!snake->alive) {
            continue;
        }

        candidate.x = snake->body[0].x + GetRandomValue(-FRUIT_NEAR_SNAKE_MAX_DISTANCE, FRUIT_NEAR_SNAKE_MAX_DISTANCE);
        candidate.y = snake->body[0].y + GetRandomValue(-FRUIT_NEAR_SNAKE_MAX_DISTANCE, FRUIT_NEAR_SNAKE_MAX_DISTANCE);

        if (IsOutOfBounds(candidate)) {
            continue;
        }

        distance = ManhattanDistance(candidate, snake->body[0]);
        if (distance < FRUIT_NEAR_SNAKE_MIN_DISTANCE || distance > FRUIT_NEAR_SNAKE_MAX_DISTANCE) {
            continue;
        }

        if (PlaceFoodAt(match, candidate, golden)) {
            return true;
        }
    }

    return false;
}

static void SetPersonalEncouragement(GameState *game,
                                     const MatchState *match,
                                     int eaterIndex,
                                     FruitType eatenFruitType,
                                     bool eatenGolden,
                                     int comboStreak,
                                     int comboBonus) {
    const char *playerName = "Champion";
    const char *fruitName = kFruitNames[(int)eatenFruitType];

    if (eaterIndex >= 0 && eaterIndex < match->snakeCount) {
        playerName = match->snakes[eaterIndex].name;
    }

    if (eatenGolden && comboBonus > 0) {
        SetStatusMessage(game,
                         TextFormat("Fatoumata: %s, Golden %s! Combo x%d +%d.",
                                    playerName,
                                    fruitName,
                                    comboStreak,
                                    comboBonus),
                         3.2f);
        return;
    }

    if (eatenGolden) {
        SetStatusMessage(game,
                         TextFormat("Fatoumata: wow %s! Golden %s +25.", playerName, fruitName),
                         3.2f);
        return;
    }

    if (comboBonus > 0) {
        SetStatusMessage(game,
                         TextFormat("Fatoumata: %s, %s! Combo x%d +%d.",
                                    playerName,
                                    fruitName,
                                    comboStreak,
                                    comboBonus),
                         3.0f);
        return;
    }

    SetStatusMessage(game,
                     TextFormat(kEncouragementLines[GetRandomValue(0, (int)(sizeof(kEncouragementLines) / sizeof(kEncouragementLines[0])) - 1)],
                                playerName,
                                fruitName),
                     3.0f);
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
    bool golden;

    golden = (match->level >= GOLDEN_FOOD_MIN_LEVEL &&
              GetRandomValue(1, 100) <= GOLDEN_FOOD_CHANCE_PERCENT);

    if (GetRandomValue(1, 100) <= FRUIT_NEAR_SNAKE_CHANCE_PERCENT) {
        if (TrySpawnFoodNearSnake(match, golden)) {
            return true;
        }
    }

    for (attempt = 0; attempt < 1000; ++attempt) {
        candidate.x = GetRandomValue(0, GRID_WIDTH - 1);
        candidate.y = GetRandomValue(0, GRID_HEIGHT - 1);
        if (PlaceFoodAt(match, candidate, golden)) {
            return true;
        }
    }

    for (candidate.y = 0; candidate.y < GRID_HEIGHT; ++candidate.y) {
        for (candidate.x = 0; candidate.x < GRID_WIDTH; ++candidate.x) {
            if (PlaceFoodAt(match, candidate, golden)) {
                return true;
            }
        }
    }

    match->food.active = false;
    match->food.type = FRUIT_APPLE;
    match->food.golden = false;
    match->food.lifetime = 0.0f;
    return false;
}

static bool TrySpawnDangerFood(MatchState *match) {
    int attempt;
    Cell candidate;
    bool spawnDanger = (match->level >= DANGER_FOOD_MIN_LEVEL &&
                        GetRandomValue(1, 100) <= DANGER_FOOD_CHANCE_PERCENT);

    if (!spawnDanger) {
        match->danger.active = false;
        match->danger.pulseTime = 0.0f;
        return true;
    }

    for (attempt = 0; attempt < 1000; ++attempt) {
        candidate.x = GetRandomValue(0, GRID_WIDTH - 1);
        candidate.y = GetRandomValue(0, GRID_HEIGHT - 1);

        if (IsCellOccupiedBySnakes(match, candidate) || IsCellObstacle(match, candidate)) {
            continue;
        }
        if (match->food.active && CellsEqual(match->food.position, candidate)) {
            continue;
        }

        match->danger.position = candidate;
        match->danger.active = true;
        match->danger.pulseTime = 0.0f;
        return true;
    }

    for (candidate.y = 0; candidate.y < GRID_HEIGHT; ++candidate.y) {
        for (candidate.x = 0; candidate.x < GRID_WIDTH; ++candidate.x) {
            if (IsCellOccupiedBySnakes(match, candidate) || IsCellObstacle(match, candidate)) {
                continue;
            }
            if (match->food.active && CellsEqual(match->food.position, candidate)) {
                continue;
            }

            match->danger.position = candidate;
            match->danger.active = true;
            match->danger.pulseTime = 0.0f;
            return true;
        }
    }

    match->danger.active = false;
    match->danger.pulseTime = 0.0f;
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
    match->comboTimer = 0.0f;
    match->introCountdownTimer = MATCH_INTRO_COUNTDOWN_SECONDS;
    match->introGoTimer = 0.0f;
    match->winnerIndex = -1;
    match->finished = false;
    match->comboStreak = 0;
    match->comboLastBonus = 0;
    match->maxComboStreak = 0;
    match->fruitsEatenTotal = 0;
    match->goldenFruitsEaten = 0;
    match->toxicHits = 0;
    match->introWordIndex = GetRandomValue(0, (int)(sizeof(kStartWords) / sizeof(kStartWords[0])) - 1);
    match->food.type = FRUIT_APPLE;
    match->food.pulseTime = 0.0f;
    match->food.golden = false;
    match->food.lifetime = 0.0f;
    match->danger.active = false;
    match->danger.pulseTime = 0.0f;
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

    ApplyLevelVisualTheme(match);

    BuildObstacleLayoutForLevel(match);
    TrySpawnFood(match);
    TrySpawnDangerFood(match);
    SetStatusMessage(game, "Prepare-toi... debut du match dans 3 secondes!", 2.0f);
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

        if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_Z)) {
            RequestDirection(playerTwo, DIR_UP);
        } else if (IsKeyPressed(KEY_D)) {
            RequestDirection(playerTwo, DIR_RIGHT);
        } else if (IsKeyPressed(KEY_S)) {
            RequestDirection(playerTwo, DIR_DOWN);
        } else if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_Q)) {
            RequestDirection(playerTwo, DIR_LEFT);
        }

        return;
    }

    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || IsKeyPressed(KEY_Z)) {
        RequestDirection(playerOne, DIR_UP);
    } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        RequestDirection(playerOne, DIR_RIGHT);
    } else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        RequestDirection(playerOne, DIR_DOWN);
    } else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || IsKeyPressed(KEY_Q)) {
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

    if (IsOutOfBounds(candidate) || IsCellObstacle(match, candidate) || IsCellDanger(match, candidate)) {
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
    bool ateDanger[2] = {false, false};
    bool anyFoodEaten = false;
    int eaterIndex = -1;
    FruitType eatenFruitType = match->food.type;
    bool eatenGolden = match->food.golden;
    int comboStreakForMessage = 0;
    int comboBonusForMessage = 0;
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
        } else if (IsCellDanger(match, nextHeads[snakeIndex])) {
            dead[snakeIndex] = true;
            ateDanger[snakeIndex] = true;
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
            snake->score += match->food.golden ? GOLDEN_FOOD_SCORE : NORMAL_FOOD_SCORE;
            match->fruitsEatenTotal += 1;
            if (match->food.golden) {
                match->goldenFruitsEaten += 1;
            }
            anyFoodEaten = true;
            if (eaterIndex == -1) {
                eaterIndex = snakeIndex;
            }
        }
    }

    {
        bool dangerTriggered = false;

        if (anyFoodEaten && eaterIndex >= 0) {
            SnakeEntity *eater = &match->snakes[eaterIndex];
            int comboBonus;

            match->comboStreak = (match->comboTimer > 0.0f) ? (match->comboStreak + 1) : 1;
            match->comboTimer = COMBO_WINDOW_SECONDS;
            if (match->comboStreak > match->maxComboStreak) {
                match->maxComboStreak = match->comboStreak;
            }

            comboBonus = (match->comboStreak > 1)
                         ? ClampInt((match->comboStreak - 1) * COMBO_BONUS_STEP, 0, COMBO_BONUS_MAX)
                         : 0;

            if (comboBonus > 0) {
                eater->score += comboBonus;
            }

            match->comboLastBonus = comboBonus;
            comboStreakForMessage = match->comboStreak;
            comboBonusForMessage = comboBonus;
        }

        for (snakeIndex = 0; snakeIndex < match->snakeCount; ++snakeIndex) {
            if (ateDanger[snakeIndex]) {
                SetStatusMessage(game, TextFormat("Oups %s! Fruit toxique mange, tu perds.", match->snakes[snakeIndex].name), 2.2f);
                match->toxicHits += 1;
                match->comboStreak = 0;
                match->comboLastBonus = 0;
                match->comboTimer = 0.0f;
                dangerTriggered = true;
                break;
            }
        }

        if (anyFoodEaten) {
            TrySpawnFood(match);
            TrySpawnDangerFood(match);

            if (!dangerTriggered) {
                SetPersonalEncouragement(game,
                                         match,
                                         eaterIndex,
                                         eatenFruitType,
                                         eatenGolden,
                                         comboStreakForMessage,
                                         comboBonusForMessage);
            }
        }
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
            ApplyLevelVisualTheme(match);

            BuildObstacleLayoutForLevel(match);
            if (match->food.active && IsCellObstacle(match, match->food.position)) {
                TrySpawnFood(match);
                TrySpawnDangerFood(match);
            }
            if (match->danger.active && IsCellObstacle(match, match->danger.position)) {
                TrySpawnDangerFood(match);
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
        RegisterMatchInLeaderboard(match);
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
    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) {
        game->screen = SCREEN_PAUSED;
        SetStatusMessage(game, "Pause active. P/Espace/Enter pour reprendre.", 2.0f);
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        game->screen = SCREEN_MENU;
        return;
    }

    if (game->match.introCountdownTimer > 0.0f || game->match.introGoTimer > 0.0f) {
        return;
    }

    HandleHumanDirections(&game->match);
}

static void HandlePausedInput(GameState *game) {
    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)) {
        game->screen = SCREEN_PLAYING;
        SetStatusMessage(game, "Reprise de la partie!", 1.1f);
        return;
    }

    if (IsKeyPressed(KEY_M) || IsKeyPressed(KEY_SEMICOLON) || IsKeyPressed(KEY_ESCAPE)) {
        game->screen = SCREEN_MENU;
    }
}

static void HandleGameOverInput(GameState *game) {
    if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER)) {
        StartMatch(game);
        return;
    }

    if (IsKeyPressed(KEY_M) || IsKeyPressed(KEY_SEMICOLON) || IsKeyPressed(KEY_ESCAPE)) {
        game->screen = SCREEN_MENU;
    }
}

static void DrawFilledDiamond(Vector2 center, float radius, Color color);

static void DrawBackgroundDecor(const GameState *game) {
    int index;
    Color topColor = (Color){10, 24, 34, 255};
    Color bottomColor = (Color){4, 11, 16, 255};
    Color auraColor = (Color){69, 121, 86, 255};

    if (game->screen == SCREEN_PLAYING || game->screen == SCREEN_PAUSED || game->screen == SCREEN_GAME_OVER) {
        int themeIndex = GetLevelThemeIndex(game->match.level);

        if (themeIndex == 0) {
            topColor = (Color){9, 35, 25, 255};
            bottomColor = (Color){4, 18, 13, 255};
            auraColor = (Color){116, 186, 98, 255};
        } else if (themeIndex == 1) {
            topColor = (Color){10, 16, 48, 255};
            bottomColor = (Color){4, 8, 28, 255};
            auraColor = (Color){83, 228, 220, 255};
        } else if (themeIndex == 2) {
            topColor = (Color){12, 31, 28, 255};
            bottomColor = (Color){6, 18, 16, 255};
            auraColor = (Color){212, 186, 102, 255};
        } else if (themeIndex == 3) {
            topColor = (Color){44, 19, 39, 255};
            bottomColor = (Color){23, 11, 21, 255};
            auraColor = (Color){244, 139, 190, 255};
        } else if (themeIndex == 4) {
            topColor = (Color){11, 27, 46, 255};
            bottomColor = (Color){6, 16, 29, 255};
            auraColor = (Color){132, 198, 255, 255};
        } else {
            topColor = (Color){25, 12, 42, 255};
            bottomColor = (Color){11, 7, 22, 255};
            auraColor = (Color){249, 157, 219, 255};
        }
    }

    DrawRectangleGradientV(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, topColor, bottomColor);

    for (index = 0; index < 8; ++index) {
        float phase = game->uiTime * 0.42f + (float)index * 0.63f;
        float x = 120.0f + (float)index * 150.0f + 26.0f * sinf(phase);
        float y = 90.0f + (float)(index % 3) * 210.0f + 22.0f * cosf(phase * 0.85f);
        float radius = 120.0f + 20.0f * sinf(phase * 0.72f);
        DrawCircleV((Vector2){x, y}, radius, Fade(auraColor, 0.07f + 0.04f * (0.5f + 0.5f * sinf(phase * 0.8f))));
    }
}

static void DrawBoard(const MatchState *match) {
    int x;
    int y;
    int index;
    int themeIndex = GetLevelThemeIndex(match->level);
    Rectangle boardRect = GetBoardRect();
    Color frameOuter;
    Color frameInner;
    Color cellEven;
    Color cellOdd;
    Color gridColor;
    Color motifColor;
    Color motifAccent;
    Color obstacleOuter;
    Color obstacleInner;
    Color obstacleBorder;

    if (themeIndex == 0) {
        frameOuter = (Color){24, 58, 36, 255};
        frameInner = (Color){31, 77, 46, 255};
        cellEven = (Color){43, 100, 58, 255};
        cellOdd = (Color){36, 87, 52, 255};
        gridColor = Fade((Color){15, 35, 20, 255}, 0.40f);
        motifColor = Fade((Color){160, 212, 123, 255}, 0.28f);
        motifAccent = Fade((Color){206, 239, 178, 255}, 0.20f);
        obstacleOuter = (Color){96, 120, 84, 255};
        obstacleInner = (Color){122, 150, 104, 255};
        obstacleBorder = Fade((Color){27, 46, 24, 255}, 0.72f);
    } else if (themeIndex == 1) {
        frameOuter = (Color){17, 24, 72, 255};
        frameInner = (Color){25, 37, 104, 255};
        cellEven = (Color){28, 48, 116, 255};
        cellOdd = (Color){23, 41, 101, 255};
        gridColor = Fade((Color){98, 238, 231, 255}, 0.30f);
        motifColor = Fade((Color){85, 241, 225, 255}, 0.30f);
        motifAccent = Fade((Color){249, 138, 208, 255}, 0.24f);
        obstacleOuter = (Color){78, 92, 164, 255};
        obstacleInner = (Color){113, 132, 207, 255};
        obstacleBorder = Fade((Color){28, 38, 79, 255}, 0.76f);
    } else if (themeIndex == 2) {
        frameOuter = (Color){17, 52, 43, 255};
        frameInner = (Color){24, 70, 56, 255};
        cellEven = (Color){35, 93, 74, 255};
        cellOdd = (Color){30, 82, 66, 255};
        gridColor = Fade((Color){230, 197, 111, 255}, 0.28f);
        motifColor = Fade((Color){239, 211, 127, 255}, 0.27f);
        motifAccent = Fade((Color){125, 216, 180, 255}, 0.22f);
        obstacleOuter = (Color){130, 106, 59, 255};
        obstacleInner = (Color){170, 142, 82, 255};
        obstacleBorder = Fade((Color){61, 49, 26, 255}, 0.78f);
    } else if (themeIndex == 3) {
        frameOuter = (Color){70, 26, 61, 255};
        frameInner = (Color){95, 36, 84, 255};
        cellEven = (Color){120, 56, 105, 255};
        cellOdd = (Color){105, 48, 93, 255};
        gridColor = Fade((Color){255, 193, 227, 255}, 0.25f);
        motifColor = Fade((Color){246, 157, 207, 255}, 0.30f);
        motifAccent = Fade((Color){255, 216, 184, 255}, 0.22f);
        obstacleOuter = (Color){154, 86, 141, 255};
        obstacleInner = (Color){189, 118, 174, 255};
        obstacleBorder = Fade((Color){65, 27, 59, 255}, 0.74f);
    } else if (themeIndex == 4) {
        frameOuter = (Color){20, 52, 85, 255};
        frameInner = (Color){30, 69, 108, 255};
        cellEven = (Color){47, 97, 146, 255};
        cellOdd = (Color){40, 84, 128, 255};
        gridColor = Fade((Color){188, 231, 255, 255}, 0.26f);
        motifColor = Fade((Color){157, 221, 255, 255}, 0.29f);
        motifAccent = Fade((Color){194, 248, 194, 255}, 0.22f);
        obstacleOuter = (Color){87, 125, 169, 255};
        obstacleInner = (Color){122, 160, 200, 255};
        obstacleBorder = Fade((Color){31, 48, 76, 255}, 0.75f);
    } else {
        frameOuter = (Color){44, 26, 78, 255};
        frameInner = (Color){62, 36, 106, 255};
        cellEven = (Color){85, 52, 143, 255};
        cellOdd = (Color){73, 45, 126, 255};
        gridColor = Fade((Color){255, 202, 235, 255}, 0.28f);
        motifColor = Fade((Color){247, 145, 214, 255}, 0.30f);
        motifAccent = Fade((Color){170, 193, 255, 255}, 0.24f);
        obstacleOuter = (Color){124, 92, 177, 255};
        obstacleInner = (Color){157, 124, 208, 255};
        obstacleBorder = Fade((Color){50, 32, 84, 255}, 0.75f);
    }

    DrawRectangleRounded((Rectangle){boardRect.x - 10.0f, boardRect.y - 10.0f, boardRect.width + 20.0f, boardRect.height + 20.0f},
                         0.02f,
                         8,
                         Fade(frameOuter, 0.92f));

    DrawRectangleRounded(boardRect, 0.02f, 8, frameInner);
    DrawRectangleRounded((Rectangle){boardRect.x + 5.0f, boardRect.y + 5.0f, boardRect.width - 10.0f, boardRect.height - 10.0f},
                         0.02f,
                         8,
                         LerpColor(frameInner, BLACK, 0.08f));

    for (y = 0; y < GRID_HEIGHT; ++y) {
        for (x = 0; x < GRID_WIDTH; ++x) {
            float shimmer = 0.10f * (0.5f + 0.5f * sinf((float)x * 0.72f + (float)y * 0.59f + match->elapsedSeconds * 1.35f));
            Color baseColor = ((x + y) % 2 == 0) ? cellEven : cellOdd;
            Color cellColor = LerpColor(baseColor, WHITE, shimmer);
            float px = (float)(BOARD_OFFSET_X + x * CELL_SIZE);
            float py = (float)(BOARD_OFFSET_Y + y * CELL_SIZE);

            DrawRectangle(BOARD_OFFSET_X + x * CELL_SIZE, BOARD_OFFSET_Y + y * CELL_SIZE, CELL_SIZE, CELL_SIZE, cellColor);

            if (themeIndex == 0) {
                if (((x * 7 + y * 11 + match->level) % 19) == 0) {
                    DrawCircleV((Vector2){px + CELL_SIZE * 0.28f, py + CELL_SIZE * 0.34f}, 2.8f, motifColor);
                    DrawCircleV((Vector2){px + CELL_SIZE * 0.62f, py + CELL_SIZE * 0.62f}, 1.8f, motifAccent);
                }
            } else if (themeIndex == 1) {
                if (((x + y + match->level) % 6) == 0) {
                    Vector2 center = {px + CELL_SIZE * 0.5f, py + CELL_SIZE * 0.5f};
                    DrawLineEx((Vector2){center.x - 3.8f, center.y}, (Vector2){center.x + 3.8f, center.y}, 1.4f, motifColor);
                    DrawLineEx((Vector2){center.x, center.y - 3.8f}, (Vector2){center.x, center.y + 3.8f}, 1.4f, motifAccent);
                }
            } else if (themeIndex == 2) {
                if ((x % 5 == 0) && (y % 4 == 0)) {
                    DrawRectangle((int)(px + CELL_SIZE * 0.22f), (int)(py + CELL_SIZE * 0.22f), 4, 4, motifColor);
                    DrawRectangle((int)(px + CELL_SIZE * 0.62f), (int)(py + CELL_SIZE * 0.62f), 3, 3, motifAccent);
                }
            } else if (themeIndex == 3) {
                if (((x * 3 + y * 5 + match->level) % 11) == 0) {
                    DrawCircleV((Vector2){px + CELL_SIZE * 0.5f, py + CELL_SIZE * 0.5f}, 2.6f, motifColor);
                    DrawCircleLines((int)(px + CELL_SIZE * 0.5f), (int)(py + CELL_SIZE * 0.5f), 4.2f, motifAccent);
                }
            } else if (themeIndex == 4) {
                if (((x + 2 * y + match->level) % 7) == 0) {
                    DrawLineEx((Vector2){px + CELL_SIZE * 0.22f, py + CELL_SIZE * 0.22f},
                               (Vector2){px + CELL_SIZE * 0.78f, py + CELL_SIZE * 0.78f},
                               1.4f,
                               motifColor);
                    DrawLineEx((Vector2){px + CELL_SIZE * 0.78f, py + CELL_SIZE * 0.22f},
                               (Vector2){px + CELL_SIZE * 0.22f, py + CELL_SIZE * 0.78f},
                               1.2f,
                               motifAccent);
                }
            } else {
                if (((x * 5 + y * 7 + match->level) % 13) == 0) {
                    DrawFilledDiamond((Vector2){px + CELL_SIZE * 0.5f, py + CELL_SIZE * 0.5f}, 3.0f, motifColor);
                    DrawFilledDiamond((Vector2){px + CELL_SIZE * 0.5f, py + CELL_SIZE * 0.5f}, 1.5f, motifAccent);
                }
            }
        }
    }

    for (index = 0; index < match->obstacleCount; ++index) {
        Cell obstacle = match->obstacles[index];
        float px = (float)(BOARD_OFFSET_X + obstacle.x * CELL_SIZE);
        float py = (float)(BOARD_OFFSET_Y + obstacle.y * CELL_SIZE);
        Rectangle obstacleRect = {px + 2.0f, py + 2.0f, (float)CELL_SIZE - 4.0f, (float)CELL_SIZE - 4.0f};

        DrawRectangleRounded(obstacleRect, 0.25f, 8, obstacleOuter);
        DrawRectangleRounded((Rectangle){obstacleRect.x + 3.0f,
                                         obstacleRect.y + 3.0f,
                                         obstacleRect.width - 6.0f,
                                         obstacleRect.height - 6.0f},
                             0.18f,
                             8,
                             obstacleInner);
        DrawRectangleLinesEx(obstacleRect, 1.5f, obstacleBorder);
    }

    for (x = 0; x <= GRID_WIDTH; ++x) {
        DrawLine(BOARD_OFFSET_X + x * CELL_SIZE,
                 BOARD_OFFSET_Y,
                 BOARD_OFFSET_X + x * CELL_SIZE,
                 BOARD_OFFSET_Y + BOARD_PIXEL_HEIGHT,
                 gridColor);
    }

    for (y = 0; y <= GRID_HEIGHT; ++y) {
        DrawLine(BOARD_OFFSET_X,
                 BOARD_OFFSET_Y + y * CELL_SIZE,
                 BOARD_OFFSET_X + BOARD_PIXEL_WIDTH,
                 BOARD_OFFSET_Y + y * CELL_SIZE,
                 gridColor);
    }

    if (themeIndex == 2 || themeIndex == 5) {
        DrawText("FS",
                 (int)(boardRect.x + 8.0f),
                 (int)(boardRect.y + 6.0f),
                 18,
                 Fade((Color){239, 211, 127, 255}, 0.42f));
        DrawText("FS",
                 (int)(boardRect.x + boardRect.width - 30.0f),
                 (int)(boardRect.y + boardRect.height - 26.0f),
                 18,
                 Fade((Color){239, 211, 127, 255}, 0.42f));
    }
}

static void DrawFilledDiamond(Vector2 center, float radius, Color color) {
    Vector2 top = {center.x, center.y - radius};
    Vector2 right = {center.x + radius, center.y};
    Vector2 bottom = {center.x, center.y + radius};
    Vector2 left = {center.x - radius, center.y};

    DrawTriangle(top, right, bottom, color);
    DrawTriangle(top, bottom, left, color);
}

static Vector2 PolarPoint(Vector2 center, float radius, float angle) {
    Vector2 point = {
        center.x + cosf(angle) * radius,
        center.y + sinf(angle) * radius
    };
    return point;
}

static void DrawStarToken(Vector2 center,
                          float outerRadius,
                          float innerRadius,
                          int spikes,
                          float rotation,
                          Color fillColor,
                          Color outlineColor) {
    float step = 6.28318530718f / (float)spikes;
    int index;

    for (index = 0; index < spikes; ++index) {
        float angleA = rotation + step * (float)index;
        float angleB = angleA + step * 0.5f;
        float angleC = angleA + step;
        Vector2 pointA = PolarPoint(center, outerRadius, angleA);
        Vector2 pointB = PolarPoint(center, innerRadius, angleB);
        Vector2 pointC = PolarPoint(center, outerRadius, angleC);

        DrawTriangle(pointA, pointB, pointC, fillColor);
        DrawLineEx(pointA, pointB, 1.4f, outlineColor);
        DrawLineEx(pointB, pointC, 1.4f, outlineColor);
    }

    DrawCircleV(center, innerRadius * 0.82f, Fade(LerpColor(fillColor, WHITE, 0.22f), 0.95f));
    DrawCircleLines((int)center.x, (int)center.y, innerRadius * 0.82f, Fade(outlineColor, 0.85f));
}

static void DrawSnakeSegment(const GameState *game,
                             Cell cell,
                             bool isHead,
                             Direction direction,
                             Color tint) {
    int style = GetLevelVisualStyle(game->match.level);
    Vector2 pixel = CellToPixel(cell);
    Rectangle destination = {pixel.x + 1.0f, pixel.y + 1.0f, (float)CELL_SIZE - 2.0f, (float)CELL_SIZE - 2.0f};
    Vector2 center = {destination.x + destination.width * 0.5f, destination.y + destination.height * 0.5f};
    float radius = destination.width * 0.46f;

    if (style == 0 && game->texturesReady) {
        Texture2D texture = isHead ? game->headTexture : game->snakeTexture;
        Rectangle source = {0.0f, 0.0f, (float)texture.width, (float)texture.height};
        Vector2 origin = {destination.width * 0.5f, destination.height * 0.5f};
        float rotation = isHead ? DirectionRotationDegrees(direction) : 0.0f;

        DrawTexturePro(texture, source, destination, origin, rotation, tint);
        return;
    }

    if (style == 0) {
        DrawRectangleRounded(destination, 0.28f, 8, tint);
        DrawRectangleLinesEx(destination, 1.2f, Fade(LerpColor(tint, BLACK, 0.45f), 0.75f));
    } else if (style == 1) {
        DrawCircleV(center, radius, tint);
        DrawCircleLines((int)center.x, (int)center.y, radius, Fade(LerpColor(tint, BLACK, 0.40f), 0.78f));
    } else if (style == 2) {
        DrawFilledDiamond(center, radius, tint);
        DrawFilledDiamond(center, radius * 0.72f, Fade(LerpColor(tint, WHITE, 0.2f), 0.75f));
        DrawLineEx((Vector2){center.x, center.y - radius}, (Vector2){center.x + radius, center.y}, 1.3f, Fade(BLACK, 0.55f));
        DrawLineEx((Vector2){center.x + radius, center.y}, (Vector2){center.x, center.y + radius}, 1.3f, Fade(BLACK, 0.55f));
        DrawLineEx((Vector2){center.x, center.y + radius}, (Vector2){center.x - radius, center.y}, 1.3f, Fade(BLACK, 0.55f));
        DrawLineEx((Vector2){center.x - radius, center.y}, (Vector2){center.x, center.y - radius}, 1.3f, Fade(BLACK, 0.55f));
    } else {
        Rectangle block = {destination.x + 1.0f, destination.y + 1.0f, destination.width - 2.0f, destination.height - 2.0f};
        DrawRectangleRounded(block, 0.08f, 8, tint);
        DrawRectangleRounded((Rectangle){block.x + 4.0f, block.y + 4.0f, block.width - 8.0f, block.height - 8.0f},
                             0.08f,
                             8,
                             Fade(LerpColor(tint, WHITE, 0.25f), 0.8f));
        DrawRectangleLinesEx(block, 1.4f, Fade(LerpColor(tint, BLACK, 0.45f), 0.8f));
    }

    if (isHead) {
        Vector2 forward = DirectionToUnitVector(direction);
        Vector2 side = {-forward.y, forward.x};
        Vector2 eyeA = {center.x + forward.x * radius * 0.25f + side.x * radius * 0.20f,
                        center.y + forward.y * radius * 0.25f + side.y * radius * 0.20f};
        Vector2 eyeB = {center.x + forward.x * radius * 0.25f - side.x * radius * 0.20f,
                        center.y + forward.y * radius * 0.25f - side.y * radius * 0.20f};
        Vector2 nose = {center.x + forward.x * radius * 0.52f, center.y + forward.y * radius * 0.52f};

        DrawCircleV(eyeA, radius * 0.11f, BLACK);
        DrawCircleV(eyeB, radius * 0.11f, BLACK);
        DrawCircleV((Vector2){eyeA.x + radius * 0.04f, eyeA.y - radius * 0.04f}, radius * 0.03f, RAYWHITE);
        DrawCircleV((Vector2){eyeB.x + radius * 0.04f, eyeB.y - radius * 0.04f}, radius * 0.03f, RAYWHITE);
        DrawCircleV(nose, radius * 0.07f, (Color){220, 80, 80, 255});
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
    Vector2 center;
    float pulse;
    float size;
    float offset;
    float radius;
    float rotation;
    Color fruitColor;
    Color edgeColor;

    (void)game;

    if (!food->active) {
        return;
    }

    pixel = CellToPixel(food->position);
    pulse = food->golden
            ? (0.82f + 0.22f * sinf(food->pulseTime * 8.0f))
            : (0.88f + 0.16f * sinf(food->pulseTime * 5.0f));
    size = ((float)CELL_SIZE - 4.0f) * pulse;
    offset = ((float)CELL_SIZE - size) * 0.5f;
    fruitColor = kFruitColors[(int)food->type];
    edgeColor = Fade(LerpColor(fruitColor, BLACK, 0.46f), 0.92f);

    center = (Vector2){pixel.x + offset + size * 0.5f, pixel.y + offset + size * 0.5f};
    radius = size * 0.45f;
    rotation = food->pulseTime * 0.9f + (float)food->type * 0.45f;

    if (food->golden) {
        DrawCircleV(center, radius * 1.24f, Fade((Color){255, 224, 132, 255}, 0.24f));
        DrawStarToken(center,
                      radius * 1.02f,
                      radius * 0.46f,
                      10,
                      rotation,
                      (Color){251, 198, 68, 255},
                      (Color){154, 103, 18, 255});
    } else {
        DrawCircleV(center, radius * 1.22f, Fade(fruitColor, 0.25f));
        DrawStarToken(center,
                      radius,
                      radius * 0.43f,
                      8,
                      rotation,
                      fruitColor,
                      edgeColor);
    }

    if (food->golden) {
        float ringRadius = radius * 1.30f + 1.4f * sinf(food->pulseTime * 8.0f);
        DrawCircleLines((int)center.x, (int)center.y, ringRadius, Fade((Color){255, 232, 164, 255}, 0.86f));
    }

    if (!food->golden) {
        Color iconColor = Fade(RAYWHITE, 0.92f);

        if (food->type == FRUIT_APPLE) {
            DrawCircleV(center, radius * 0.21f, iconColor);
        } else if (food->type == FRUIT_ORANGE) {
            DrawCircleLines((int)center.x, (int)center.y, radius * 0.36f, iconColor);
            DrawLineEx((Vector2){center.x - radius * 0.32f, center.y},
                       (Vector2){center.x + radius * 0.32f, center.y},
                       2.2f,
                       iconColor);
        } else if (food->type == FRUIT_GRAPE) {
            DrawCircleV((Vector2){center.x - radius * 0.14f, center.y - radius * 0.08f}, radius * 0.13f, iconColor);
            DrawCircleV((Vector2){center.x + radius * 0.14f, center.y - radius * 0.08f}, radius * 0.13f, iconColor);
            DrawCircleV((Vector2){center.x, center.y + radius * 0.14f}, radius * 0.13f, iconColor);
        } else {
            DrawCircleLines((int)center.x, (int)center.y, radius * 0.32f, iconColor);
            DrawCircleV(center, radius * 0.10f, iconColor);
        }
    }
}

static void DrawDangerItem(const MatchState *match) {
    Vector2 pixel;
    Vector2 center;
    float pulse;
    float size;
    float offset;
    float radius;
    int tooth;

    if (!match->danger.active) {
        return;
    }

    pixel = CellToPixel(match->danger.position);
    pulse = 0.86f + 0.18f * sinf(match->danger.pulseTime * 7.5f);
    size = ((float)CELL_SIZE - 4.0f) * pulse;
    offset = ((float)CELL_SIZE - size) * 0.5f;
    center = (Vector2){pixel.x + offset + size * 0.5f, pixel.y + offset + size * 0.5f};
    radius = size * 0.46f;

    DrawCircleV(center, radius + 3.0f, Fade((Color){214, 82, 94, 255}, 0.35f));
    DrawCircleLines((int)center.x, (int)center.y, radius + 3.0f, Fade((Color){254, 156, 169, 255}, 0.72f));

    DrawLineEx((Vector2){center.x - radius * 1.05f, center.y + radius * 0.80f},
               (Vector2){center.x + radius * 1.05f, center.y - radius * 0.80f},
               4.0f,
               (Color){233, 225, 206, 255});
    DrawLineEx((Vector2){center.x - radius * 1.05f, center.y - radius * 0.80f},
               (Vector2){center.x + radius * 1.05f, center.y + radius * 0.80f},
               4.0f,
               (Color){233, 225, 206, 255});

    DrawCircleV((Vector2){center.x - radius * 1.02f, center.y + radius * 0.78f}, radius * 0.23f, (Color){224, 214, 196, 255});
    DrawCircleV((Vector2){center.x + radius * 1.02f, center.y - radius * 0.78f}, radius * 0.23f, (Color){224, 214, 196, 255});
    DrawCircleV((Vector2){center.x - radius * 1.02f, center.y - radius * 0.78f}, radius * 0.23f, (Color){224, 214, 196, 255});
    DrawCircleV((Vector2){center.x + radius * 1.02f, center.y + radius * 0.78f}, radius * 0.23f, (Color){224, 214, 196, 255});

    DrawCircleV(center, radius * 0.78f, (Color){240, 233, 217, 255});
    DrawRectangleRounded((Rectangle){center.x - radius * 0.52f, center.y + radius * 0.22f, radius * 1.04f, radius * 0.52f},
                         0.28f,
                         8,
                         (Color){232, 224, 207, 255});
    DrawCircleV((Vector2){center.x - radius * 0.26f, center.y - radius * 0.08f}, radius * 0.18f, (Color){28, 29, 33, 255});
    DrawCircleV((Vector2){center.x + radius * 0.26f, center.y - radius * 0.08f}, radius * 0.18f, (Color){28, 29, 33, 255});
    DrawTriangle((Vector2){center.x, center.y + radius * 0.07f},
                 (Vector2){center.x - radius * 0.13f, center.y + radius * 0.30f},
                 (Vector2){center.x + radius * 0.13f, center.y + radius * 0.30f},
                 (Color){36, 38, 44, 255});
    DrawLineEx((Vector2){center.x - radius * 0.36f, center.y + radius * 0.47f},
               (Vector2){center.x + radius * 0.36f, center.y + radius * 0.47f},
               2.0f,
               (Color){88, 82, 74, 255});
    for (tooth = 1; tooth <= 3; ++tooth) {
        float x = center.x - radius * 0.34f + (float)tooth * radius * 0.17f;
        DrawLineEx((Vector2){x, center.y + radius * 0.38f},
                   (Vector2){x, center.y + radius * 0.56f},
                   1.6f,
                   (Color){120, 110, 95, 255});
    }
}

static void DrawHudCard(const SnakeEntity *snake, float x, float y, float width, float height) {
    Rectangle card = {x, y, width, height};
    Color statusColor = snake->alive ? (Color){133, 214, 135, 255} : (Color){220, 112, 112, 255};
    int nameFont = ClampInt((int)(height * 0.30f), 16, 26);
    int scoreFont = ClampInt((int)(height * 0.23f), 14, 20);
    int statusFont = ClampInt((int)(height * 0.20f), 12, 18);
    const char *statusLabel = snake->alive ? "Alive" : "Out";
    int statusWidth = MeasureText(statusLabel, statusFont);
    int maxNameWidth = (int)(width - 52.0f - (float)statusWidth);
    int statusX = (int)(card.x + width - 14.0f - (float)statusWidth);
    int nameY = (int)(card.y + 8.0f);
    int scoreY = (int)(card.y + height * 0.56f);
    char displayName[MAX_NAME_LENGTH + 4];

    DrawRectangleRounded(card, 0.12f, 8, Fade((Color){12, 24, 30, 255}, 0.88f));
    DrawRectangleLinesEx(card, 2.0f, Fade(snake->bodyTint, 0.92f));

    FitTextWithEllipsis(displayName, sizeof(displayName), snake->name, nameFont, maxNameWidth);

    DrawText(displayName, (int)(card.x + 14.0f), nameY, nameFont, RAYWHITE);
    DrawText(TextFormat("Score: %d", snake->score), (int)(card.x + 14.0f), scoreY, scoreFont, Fade(RAYWHITE, 0.95f));
    DrawText(statusLabel, statusX, scoreY + 1, statusFont, statusColor);
}

static void DrawSidePanel(const GameState *game) {
    const MatchState *match = &game->match;
    Rectangle panel = GetSidePanelRect();
    float cursorY = panel.y + 24.0f;
    float controlsHeight = (match->mode == MODE_PVP) ? 122.0f : 98.0f;
    float controlsTop = panel.y + panel.height - controlsHeight;
    float cardsTop;
    float availableForCards;
    float cardGap = (match->snakeCount > 1) ? 10.0f : 0.0f;
    float cardHeight;
    int index;

    DrawRectangleRounded(panel, 0.05f, 8, Fade((Color){7, 15, 20, 255}, 0.87f));
    DrawRectangleLinesEx(panel, 2.0f, Fade((Color){118, 172, 118, 255}, 0.72f));

    DrawText("Snake Arena", (int)(panel.x + 20.0f), (int)cursorY, 38, RAYWHITE);
    cursorY += 52.0f;

    DrawText(kCreatorSignature,
             (int)(panel.x + 20.0f),
             (int)cursorY,
             18,
             Fade((Color){210, 227, 188, 255}, 0.9f));
    cursorY += 28.0f;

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

    DrawText(TextFormat("Style: %s", GetCurrentThemeName(match)),
             (int)(panel.x + 20.0f),
             (int)cursorY,
             20,
             Fade((Color){198, 224, 244, 255}, 0.93f));
    cursorY += 28.0f;

    DrawText(TextFormat("Speed: %.2f cells/s", 1.0f / match->tickDuration), (int)(panel.x + 20.0f), (int)cursorY, 20, Fade(RAYWHITE, 0.9f));
    cursorY += 30.0f;

    DrawText(TextFormat("Fruit: %s%s",
                        kFruitNames[(int)match->food.type],
                        match->food.golden ? " (gold)" : ""),
             (int)(panel.x + 20.0f),
             (int)cursorY,
             19,
             Fade(kFruitColors[(int)match->food.type], 0.96f));
    cursorY += 26.0f;

    if (match->comboStreak > 1 && match->comboTimer > 0.0f) {
        DrawText(TextFormat("Combo: x%d  bonus +%d", match->comboStreak, match->comboLastBonus),
                 (int)(panel.x + 20.0f),
                 (int)cursorY,
                 18,
                 Fade((Color){255, 217, 129, 255}, 0.96f));
    } else if (match->comboTimer > 0.0f) {
        DrawText("Combo: x1 (enchaine vite)",
                 (int)(panel.x + 20.0f),
                 (int)cursorY,
                 18,
                 Fade((Color){214, 232, 177, 255}, 0.9f));
    } else {
        DrawText("Combo: pret",
                 (int)(panel.x + 20.0f),
                 (int)cursorY,
                 18,
                 Fade((Color){188, 198, 204, 255}, 0.84f));
    }
    cursorY += 24.0f;

    DrawText(match->danger.active ? "Danger: tete d os (evite)" : "Danger: none",
             (int)(panel.x + 20.0f),
             (int)cursorY,
             18,
             match->danger.active ? Fade((Color){255, 157, 157, 255}, 0.96f) : Fade((Color){188, 198, 204, 255}, 0.84f));
    cursorY += 28.0f;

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

    cardsTop = cursorY;
    availableForCards = controlsTop - cardsTop - 10.0f;
    if (availableForCards < 72.0f) {
        availableForCards = 72.0f;
    }

    cardHeight = (availableForCards - cardGap * (float)(match->snakeCount - 1)) / (float)match->snakeCount;
    cardHeight = ClampFloat(cardHeight, 64.0f, 94.0f);

    cursorY = cardsTop;
    for (index = 0; index < match->snakeCount; ++index) {
        DrawHudCard(&match->snakes[index], panel.x + 16.0f, cursorY, panel.width - 32.0f, cardHeight);
        cursorY += cardHeight + cardGap;
    }

    cursorY = controlsTop + 2.0f;
    DrawText("Controls", (int)(panel.x + 20.0f), (int)cursorY, 22, Fade(RAYWHITE, 0.92f));
    cursorY += 30.0f;

    if (match->mode == MODE_PVP) {
        DrawText("P1: Arrows", (int)(panel.x + 20.0f), (int)cursorY, 18, Fade(RAYWHITE, 0.88f));
        cursorY += 22.0f;
        DrawText("P2: WASD / ZQSD", (int)(panel.x + 20.0f), (int)cursorY, 18, Fade(RAYWHITE, 0.88f));
        cursorY += 22.0f;
    } else {
        DrawText("Move: Arrows or WASD / ZQSD", (int)(panel.x + 20.0f), (int)cursorY, 18, Fade(RAYWHITE, 0.88f));
        cursorY += 22.0f;
    }

    DrawText("P / Space: Pause", (int)(panel.x + 20.0f), (int)cursorY, 18, Fade(RAYWHITE, 0.88f));
    cursorY += 22.0f;
    DrawText("Esc: Back to menu", (int)(panel.x + 20.0f), (int)cursorY, 18, Fade(RAYWHITE, 0.88f));
}

static void DrawLevelBanner(const MatchState *match) {
    if (match->levelBannerTimer <= 0.0f) {
        return;
    }

    {
        char bannerText[96];
        int textWidth;
        float alpha = ClampFloat(match->levelBannerTimer / 2.2f, 0.0f, 1.0f);
        Rectangle banner = {(float)(WINDOW_WIDTH / 2 - 260), 42.0f, 520.0f, 56.0f};

        snprintf(bannerText, sizeof(bannerText), "LEVEL %d - %s", match->level, GetCurrentThemeName(match));
        textWidth = MeasureText(bannerText, 28);

        DrawRectangleRounded(banner, 0.2f, 8, Fade((Color){12, 26, 16, 255}, 0.85f * alpha));
        DrawRectangleLinesEx(banner, 2.0f, Fade((Color){150, 220, 136, 255}, alpha));
        DrawText(bannerText,
                 (int)(banner.x + banner.width * 0.5f - (float)textWidth * 0.5f),
                 (int)(banner.y + 14.0f),
                 28,
                 Fade(RAYWHITE, alpha));
    }
}

static void DrawMatchIntroOverlay(const MatchState *match) {
    Rectangle overlay;
    char matchupLine[160];
    char matchupDisplay[160];
    char sublineDisplay[96];

    if (match->introCountdownTimer <= 0.0f && match->introGoTimer <= 0.0f) {
        return;
    }

    if (match->snakeCount == 1) {
        snprintf(matchupLine, sizeof(matchupLine), "Joueuse: %s", match->snakes[0].name);
    } else {
        snprintf(matchupLine,
                 sizeof(matchupLine),
                 "Match: %s vs %s",
                 match->snakes[0].name,
                 match->snakes[1].name);
    }

    FitUiTextWithEllipsis(matchupDisplay, sizeof(matchupDisplay), matchupLine, 23.0f, 420.0f);

    overlay = (Rectangle){(float)(WINDOW_WIDTH / 2 - 230), (float)(WINDOW_HEIGHT / 2 - 120), 460.0f, 240.0f};

    DrawRectangleRounded(overlay, 0.14f, 8, Fade((Color){6, 14, 20, 255}, 0.88f));
    DrawRectangleLinesEx(overlay, 2.0f, Fade((Color){181, 223, 168, 255}, 0.90f));
    DrawRectangleRounded((Rectangle){overlay.x + 18.0f, overlay.y + 10.0f, overlay.width - 36.0f, 34.0f},
                         0.30f,
                         8,
                         Fade((Color){13, 29, 40, 255}, 0.82f));
    DrawUiText("MATCH INTRO",
             overlay.x + overlay.width * 0.5f - MeasureUiTextWidth("MATCH INTRO", 20.0f) * 0.5f,
             overlay.y + 16.0f,
             20.0f,
             Fade((Color){192, 227, 243, 255}, 0.94f));

    if (match->introCountdownTimer > 0.0f) {
        int seconds = ClampInt((int)ceilf(match->introCountdownTimer), 1, 3);
        float pulse = 0.58f + 0.42f * sinf(match->introCountdownTimer * 8.5f);
        int countdownFont = 96 + (int)(8.0f * pulse);
        float titleWidth = MeasureUiTextWidth("PRET ?", 36.0f);
        float secondsWidth = MeasureUiTextWidth(TextFormat("%d", seconds), (float)countdownFont);

        DrawUiText("PRET ?",
                 overlay.x + overlay.width * 0.5f - titleWidth * 0.5f,
                 overlay.y + 48.0f,
                 36.0f,
                 Fade((Color){226, 237, 214, 255}, 0.96f));
        DrawUiText(TextFormat("%d", seconds),
                 overlay.x + overlay.width * 0.5f - secondsWidth * 0.5f,
                 overlay.y + 86.0f,
                 (float)countdownFont,
                 Fade((Color){255, 226, 159, 255}, 0.98f));

        FitUiTextWithEllipsis(sublineDisplay,
                              sizeof(sublineDisplay),
                              "Le match commence...",
                              23.0f,
                              420.0f);
        DrawUiText(matchupDisplay,
                 overlay.x + overlay.width * 0.5f - MeasureUiTextWidth(matchupDisplay, 23.0f) * 0.5f,
                 overlay.y + 176.0f,
                 23.0f,
                 Fade((Color){227, 236, 248, 255}, 0.95f));
        DrawUiText(sublineDisplay,
                 overlay.x + overlay.width * 0.5f - MeasureUiTextWidth(sublineDisplay, 21.0f) * 0.5f,
                 overlay.y + 205.0f,
                 21.0f,
                 Fade((Color){218, 228, 236, 255}, 0.92f));
    } else {
        const char *startWord = kStartWords[ClampInt(match->introWordIndex, 0, (int)(sizeof(kStartWords) / sizeof(kStartWords[0])) - 1)];
        float alpha = ClampFloat(match->introGoTimer / MATCH_INTRO_GO_SECONDS, 0.0f, 1.0f);
        int startFont = 68 + (int)((1.0f - alpha) * 20.0f);
        float wordWidth = MeasureUiTextWidth(startWord, (float)startFont);

        DrawUiText(startWord,
                 overlay.x + overlay.width * 0.5f - wordWidth * 0.5f,
                 overlay.y + 78.0f,
                 (float)startFont,
                 Fade((Color){255, 197, 111, 255}, 0.95f));

        FitUiTextWithEllipsis(sublineDisplay,
                              sizeof(sublineDisplay),
                              "Fatoumata mode active!",
                              24.0f,
                              420.0f);
        DrawUiText(matchupDisplay,
                 overlay.x + overlay.width * 0.5f - MeasureUiTextWidth(matchupDisplay, 22.0f) * 0.5f,
                 overlay.y + 170.0f,
                 22.0f,
                 Fade((Color){226, 235, 247, 255}, 0.95f));
        DrawUiText(sublineDisplay,
                 overlay.x + overlay.width * 0.5f - MeasureUiTextWidth(sublineDisplay, 24.0f) * 0.5f,
                 overlay.y + 198.0f,
                 24.0f,
                 Fade((Color){227, 236, 248, 255}, 0.93f));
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
    DrawDangerItem(match);

    for (index = 0; index < match->snakeCount; ++index) {
        DrawSnakeEntity(game, &match->snakes[index]);
    }

    DrawSidePanel(game);
    DrawLevelBanner(match);
    DrawMatchIntroOverlay(match);
    DrawStatusMessage(game);
}

static void DrawMenuScreen(const GameState *game) {
    int index;
    Vector2 mouse = GetMousePosition();

    DrawBackgroundDecor(game);

    DrawText("SNAKE APEX", WINDOW_WIDTH / 2 - 240, 120, 82, RAYWHITE);
    DrawText("Desktop C11 game with levels, PvP and PvAI", WINDOW_WIDTH / 2 - 250, 210, 28, Fade((Color){198, 220, 195, 255}, 0.95f));
    DrawText(TextFormat("A personal game by %s", kCreatorName), WINDOW_WIDTH / 2 - 188, 248, 24, Fade((Color){221, 236, 188, 255}, 0.95f));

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
    char displayName[MAX_NAME_LENGTH + 4];
    float slotsStartY = 602.0f;
    Vector2 mouse = GetMousePosition();

    DrawBackgroundDecor(game);

    DrawText("Player Setup", 118, 92, 66, RAYWHITE);
    DrawText(TextFormat("Mode: %s", kModeNames[game->selectedMode]), 126, 165, 30, Fade((Color){194, 222, 186, 255}, 0.95f));

    DrawRectangleRounded((Rectangle){112.0f, 210.0f, 440.0f, 500.0f}, 0.06f, 8, Fade((Color){8, 17, 22, 255}, 0.86f));
    DrawRectangleLinesEx((Rectangle){112.0f, 210.0f, 440.0f, 500.0f}, 2.0f, Fade((Color){106, 156, 108, 255}, 0.8f));

    DrawRectangleRounded((Rectangle){590.0f, 210.0f, 300.0f, 96.0f}, 0.12f, 8, Fade((Color){10, 22, 29, 255}, 0.92f));
    DrawRectangleLinesEx((Rectangle){590.0f, 210.0f, 300.0f, 96.0f}, 2.0f, Fade((Color){97, 142, 116, 255}, 0.82f));
    DrawText("Use Up/Down to select name", 605, 224, 21, Fade(RAYWHITE, 0.92f));
    if (requiredHumans == 2) {
        DrawText("Tab switches active player", 605, 250, 20, Fade(RAYWHITE, 0.84f));
    } else {
        DrawText("Selected player shown below", 605, 250, 20, Fade(RAYWHITE, 0.84f));
    }
    DrawText("Enter starts the game", 605, 274, 20, Fade(RAYWHITE, 0.84f));

    for (index = 0; index < requiredHumans; ++index) {
        Rectangle slotRect = {590.0f, slotsStartY + (float)index * 82.0f, 300.0f, 70.0f};
        bool active = (index == activePlayer);
        int chosenIndex = game->selectedNameIndex[index];

        chosenIndex = ClampInt(chosenIndex, 0, game->players.count - 1);

        DrawRectangleRounded(slotRect, 0.15f, 8, Fade((Color){13, 26, 33, 255}, 0.92f));
        DrawRectangleLinesEx(slotRect, 2.0f, active ? Fade((Color){170, 220, 136, 255}, 0.95f) : Fade((Color){95, 134, 98, 255}, 0.8f));

        FitTextWithEllipsis(displayName,
                    sizeof(displayName),
                    game->players.names[chosenIndex],
                    24,
                    (int)(slotRect.width - 78.0f));

        DrawText(TextFormat("P%d", index + 1), (int)(slotRect.x + 12.0f), (int)(slotRect.y + 18.0f), 30, Fade((Color){206, 226, 197, 255}, 0.95f));
        DrawText(displayName, (int)(slotRect.x + 62.0f), (int)(slotRect.y + 24.0f), 24, RAYWHITE);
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

        FitTextWithEllipsis(displayName,
                    sizeof(displayName),
                    game->players.names[index],
                    22,
                    (int)(rowRect.width - 30.0f));
        DrawText(displayName, (int)(rowRect.x + 14.0f), (int)(rowRect.y + 9.0f), 22, RAYWHITE);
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

    DrawRectangleRounded((Rectangle){590.0f, 518.0f, 300.0f, 72.0f}, 0.12f, 8, Fade((Color){10, 22, 29, 255}, 0.92f));
    DrawRectangleLinesEx((Rectangle){590.0f, 518.0f, 300.0f, 72.0f}, 2.0f, Fade((Color){97, 142, 116, 255}, 0.82f));

    DrawText(TextFormat("Advanced map [O]: %s", game->advancedMapEnabled ? "ON" : "OFF"),
             605,
             532,
             20,
             Fade((Color){188, 208, 228, 255}, 0.9f));
    if (game->selectedMode == MODE_PVAI) {
        DrawText(TextFormat("AI [Left/Right]: %s", kAiDifficultyNames[game->selectedAIDifficulty]),
                 605,
                 556,
                 20,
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
    DrawText("Press P / Space / Enter to continue", WINDOW_WIDTH / 2 - 216, WINDOW_HEIGHT / 2 + 8, 28, Fade(RAYWHITE, 0.92f));
    DrawText("Press M / ; / Esc for menu", WINDOW_WIDTH / 2 - 188, WINDOW_HEIGHT / 2 + 44, 24, Fade(RAYWHITE, 0.82f));
}

static void DrawGameOverOverlay(const GameState *game) {
    const MatchState *match = &game->match;
    Rectangle overlay = {(float)(WINDOW_WIDTH / 2 - 380), (float)(WINDOW_HEIGHT / 2 - 260), 760.0f, 520.0f};
    Rectangle replayButton = {(float)(overlay.x + 30.0f), (float)(overlay.y + overlay.height - 74.0f), 336.0f, 56.0f};
    Rectangle menuButton = {(float)(overlay.x + overlay.width - 366.0f), (float)(overlay.y + overlay.height - 74.0f), 336.0f, 56.0f};
    Rectangle leaderboardRect = {(float)(overlay.x + 16.0f), (float)(overlay.y + 256.0f), (float)(overlay.width - 32.0f), 176.0f};
    char headline[96];
    char headlineDisplay[96];
    char lineOne[128];
    char lineTwo[128];
    char lineThree[128];
    char lineFour[128];
    char leaderboardRowLeft[128];
    char leaderboardRowRight[128];
    char leaderboardLeftDisplay[128];
    char leaderboardRightDisplay[128];
    char matchupLine[160];
    char flairLine[128];
    char lineOneDisplay[128];
    char lineTwoDisplay[128];
    char lineThreeDisplay[128];
    char lineFourDisplay[128];
    char matchupDisplay[160];
    char flairDisplay[128];
    int performanceScore;
    int rankIndex;
    const char *badgeLabel = "BRONZE";
    Color badgeColor = (Color){184, 138, 95, 255};
    float headlineFont = 48.0f;
    float actionFont = 25.0f;
    float maxTextWidth = overlay.width - 64.0f;
    float glowPulse = 0.5f + 0.5f * sinf(game->uiTime * 5.0f);
    Color accentColor;

    if (match->mode == MODE_SOLO) {
        CopyText(headline, sizeof(headline), "Game Over");
        CopyText(flairLine, sizeof(flairLine), "Mode Fatou: reviens plus forte!");
        snprintf(matchupLine, sizeof(matchupLine), "Joueuse: %s", match->snakes[0].name);
        accentColor = (Color){255, 183, 118, 255};
    } else if (match->winnerIndex >= 0) {
        snprintf(headline, sizeof(headline), "%s wins", match->snakes[match->winnerIndex].name);
        snprintf(flairLine, sizeof(flairLine), "Mode Fatou: %s prend la couronne!", match->snakes[match->winnerIndex].name);
        snprintf(matchupLine,
                 sizeof(matchupLine),
                 "Match joue: %s vs %s",
                 match->snakes[0].name,
                 match->snakes[1].name);
        accentColor = (Color){169, 239, 158, 255};
    } else {
        CopyText(headline, sizeof(headline), "Draw");
        CopyText(flairLine, sizeof(flairLine), "Mode Fatou: duel intense, rematch!");
        snprintf(matchupLine,
                 sizeof(matchupLine),
                 "Match joue: %s vs %s",
                 match->snakes[0].name,
                 match->snakes[1].name);
        accentColor = (Color){159, 218, 255, 255};
    }

    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Fade(BLACK, 0.58f));
    DrawRectangleRounded(overlay, 0.10f, 8, Fade((Color){6, 14, 18, 255}, 0.92f));
    DrawRectangleLinesEx(overlay, 2.0f, Fade((Color){166, 223, 156, 255}, 0.95f));
    DrawRectangleLinesEx((Rectangle){overlay.x - 3.0f, overlay.y - 3.0f, overlay.width + 6.0f, overlay.height + 6.0f},
                         2.0f,
                         Fade(accentColor, 0.34f + 0.32f * glowPulse));

    DrawRectangleRounded((Rectangle){overlay.x + 16.0f, overlay.y + 22.0f, overlay.width - 32.0f, 70.0f},
                         0.16f,
                         8,
                         Fade((Color){12, 25, 31, 255}, 0.74f));
    DrawRectangleRounded((Rectangle){overlay.x + 16.0f, overlay.y + 114.0f, overlay.width - 32.0f, 128.0f},
                         0.12f,
                         8,
                         Fade((Color){10, 22, 28, 255}, 0.62f));

    FitUiTextWithEllipsis(headlineDisplay, sizeof(headlineDisplay), headline, headlineFont, maxTextWidth);

    DrawUiText(headlineDisplay,
             overlay.x + overlay.width / 2.0f - MeasureUiTextWidth(headlineDisplay, headlineFont) / 2.0f + 2.0f,
             overlay.y + 36.0f + 2.0f,
             headlineFont,
             Fade(BLACK, 0.72f));
    DrawUiText(headlineDisplay,
             overlay.x + overlay.width / 2.0f - MeasureUiTextWidth(headlineDisplay, headlineFont) / 2.0f,
             overlay.y + 36.0f,
             headlineFont,
             RAYWHITE);

    FitUiTextWithEllipsis(flairDisplay, sizeof(flairDisplay), flairLine, 24.0f, maxTextWidth);
    DrawUiText(flairDisplay,
             overlay.x + overlay.width / 2.0f - MeasureUiTextWidth(flairDisplay, 24.0f) / 2.0f,
             overlay.y + 96.0f,
             24.0f,
             Fade(accentColor, 0.96f));

    FitUiTextWithEllipsis(matchupDisplay, sizeof(matchupDisplay), matchupLine, 23.0f, maxTextWidth);
    DrawUiText(matchupDisplay,
             overlay.x + overlay.width / 2.0f - MeasureUiTextWidth(matchupDisplay, 23.0f) / 2.0f,
             overlay.y + 122.0f,
             23.0f,
             Fade((Color){224, 235, 244, 255}, 0.95f));

    performanceScore = (match->snakeCount == 1)
                       ? match->snakes[0].score
                       : ((match->snakes[0].score > match->snakes[1].score) ? match->snakes[0].score : match->snakes[1].score);

    if (performanceScore >= 260 || match->level >= 9 || match->maxComboStreak >= 10) {
        badgeLabel = "LEGENDARY";
        badgeColor = (Color){255, 216, 126, 255};
    } else if (performanceScore >= 170 || match->level >= 7 || match->maxComboStreak >= 7) {
        badgeLabel = "GOLD";
        badgeColor = (Color){244, 199, 103, 255};
    } else if (performanceScore >= 90 || match->level >= 4 || match->maxComboStreak >= 4) {
        badgeLabel = "SILVER";
        badgeColor = (Color){184, 216, 236, 255};
    }

    {
        Rectangle badgeRect = {overlay.x + overlay.width - 208.0f, overlay.y + 32.0f, 176.0f, 42.0f};
        int badgeTextWidth = MeasureText(badgeLabel, 27);

        DrawRectangleRounded(badgeRect, 0.35f, 8, Fade((Color){11, 20, 26, 255}, 0.92f));
        DrawRectangleLinesEx(badgeRect, 2.0f, Fade(badgeColor, 0.95f));
        DrawText(badgeLabel,
                 (int)(badgeRect.x + badgeRect.width * 0.5f - (float)badgeTextWidth * 0.5f),
                 (int)(badgeRect.y + 8.0f),
                 27,
                 badgeColor);
    }

    snprintf(lineOne, sizeof(lineOne), "Niveau: %d  |  Temps: %.0fs", match->level, match->elapsedSeconds);
    if (match->snakeCount == 1) {
        snprintf(lineTwo, sizeof(lineTwo), "Score: %d  |  Badge: %s", match->snakes[0].score, badgeLabel);
    } else {
        snprintf(lineTwo,
                 sizeof(lineTwo),
                 "Scores: %s %d  |  %s %d",
                 match->snakes[0].name,
                 match->snakes[0].score,
                 match->snakes[1].name,
                 match->snakes[1].score);
    }
    snprintf(lineThree,
             sizeof(lineThree),
             "Fruits: %d (gold %d)  |  Combo max: x%d",
             match->fruitsEatenTotal,
             match->goldenFruitsEaten,
             match->maxComboStreak);
    snprintf(lineFour,
             sizeof(lineFour),
             "Impact toxique: %d  |  Signature: Fatoumata Sall",
             match->toxicHits);

    FitUiTextWithEllipsis(lineOneDisplay, sizeof(lineOneDisplay), lineOne, 22.0f, maxTextWidth);
    FitUiTextWithEllipsis(lineTwoDisplay, sizeof(lineTwoDisplay), lineTwo, 22.0f, maxTextWidth);
    FitUiTextWithEllipsis(lineThreeDisplay, sizeof(lineThreeDisplay), lineThree, 20.0f, maxTextWidth);
    FitUiTextWithEllipsis(lineFourDisplay, sizeof(lineFourDisplay), lineFour, 19.0f, maxTextWidth);

    DrawUiText(lineOneDisplay,
             overlay.x + 35.0f,
             overlay.y + 155.0f,
             22.0f,
             Fade((Color){232, 240, 247, 255}, 0.95f));
    DrawUiText(lineTwoDisplay,
             overlay.x + 35.0f,
             overlay.y + 181.0f,
             22.0f,
             Fade((Color){196, 232, 189, 255}, 0.96f));
    DrawUiText(lineThreeDisplay,
             overlay.x + 35.0f,
             overlay.y + 206.0f,
             20.0f,
             Fade((Color){247, 221, 153, 255}, 0.95f));
    DrawUiText(lineFourDisplay,
             overlay.x + 35.0f,
             overlay.y + 228.0f,
             19.0f,
             Fade((Color){176, 216, 255, 255}, 0.95f));

    DrawRectangleRounded(leaderboardRect, 0.12f, 8, Fade((Color){9, 20, 25, 255}, 0.72f));
    DrawRectangleLinesEx(leaderboardRect, 1.5f, Fade((Color){125, 181, 150, 255}, 0.84f));
    DrawUiText("Top 5 local", leaderboardRect.x + 16.0f, leaderboardRect.y + 10.0f, 22.0f, Fade((Color){201, 232, 193, 255}, 0.96f));

    for (rankIndex = 0; rankIndex < LEADERBOARD_MAX_ENTRIES; ++rankIndex) {
        Rectangle rowRect = {
            leaderboardRect.x + 12.0f,
            leaderboardRect.y + 42.0f + (float)rankIndex * 26.0f,
            leaderboardRect.width - 24.0f,
            24.0f
        };
        Color rowColor = (rankIndex % 2 == 0) ? (Color){16, 32, 40, 255} : (Color){13, 26, 33, 255};

        DrawRectangleRounded(rowRect, 0.2f, 6, Fade(rowColor, 0.86f));

        if (rankIndex < gLeaderboardCount) {
            const LeaderboardEntry *entry = &gLeaderboard[rankIndex];

            snprintf(leaderboardRowLeft, sizeof(leaderboardRowLeft), "%d. %s", rankIndex + 1, entry->name);
            snprintf(leaderboardRowRight,
                     sizeof(leaderboardRowRight),
                     "S:%d  L:%d  Cx%d  %s",
                     entry->score,
                     entry->level,
                     entry->combo,
                     GetModeShortName(entry->mode));
        } else {
            snprintf(leaderboardRowLeft, sizeof(leaderboardRowLeft), "%d. ---", rankIndex + 1);
            CopyText(leaderboardRowRight, sizeof(leaderboardRowRight), "S:--  L:--  Cx--");
        }

        FitUiTextWithEllipsis(leaderboardLeftDisplay,
                              sizeof(leaderboardLeftDisplay),
                              leaderboardRowLeft,
                              19.0f,
                              (int)(leaderboardRect.width * 0.46f));
        FitUiTextWithEllipsis(leaderboardRightDisplay,
                              sizeof(leaderboardRightDisplay),
                              leaderboardRowRight,
                              18.0f,
                              (int)(leaderboardRect.width * 0.42f));

        DrawUiText(leaderboardLeftDisplay,
                 rowRect.x + 12.0f,
                 rowRect.y + 2.0f,
                 19.0f,
                 Fade((Color){228, 236, 243, 255}, 0.95f));
        DrawUiText(leaderboardRightDisplay,
                 rowRect.x + rowRect.width - 12.0f - MeasureUiTextWidth(leaderboardRightDisplay, 18.0f),
                 rowRect.y + 3.0f,
                 18.0f,
                 Fade((Color){178, 223, 181, 255}, 0.95f));
    }

    if (gLeaderboardCount == 0) {
        DrawUiText("Premier score? Lance une partie pour remplir le classement.",
                 leaderboardRect.x + leaderboardRect.width / 2.0f - MeasureUiTextWidth("Premier score? Lance une partie pour remplir le classement.", 16.0f) / 2.0f,
                 leaderboardRect.y + leaderboardRect.height - 24.0f,
                 16.0f,
                 Fade((Color){189, 208, 220, 255}, 0.9f));
    }

    DrawRectangleRounded(replayButton, 0.18f, 8, Fade((Color){18, 76, 36, 255}, 0.96f));
    DrawRectangleLinesEx(replayButton, 2.0f, Fade((Color){199, 240, 178, 255}, 0.98f));
    DrawUiText("R or Enter: Replay",
             replayButton.x + replayButton.width / 2.0f - MeasureUiTextWidth("R or Enter: Replay", actionFont) / 2.0f + 1.0f,
             replayButton.y + 15.0f,
             actionFont,
             Fade(BLACK, 0.70f));
    DrawUiText("R or Enter: Replay",
             replayButton.x + replayButton.width / 2.0f - MeasureUiTextWidth("R or Enter: Replay", actionFont) / 2.0f,
             replayButton.y + 14.0f,
             actionFont,
             RAYWHITE);

    DrawRectangleRounded(menuButton, 0.18f, 8, Fade((Color){45, 57, 76, 255}, 0.96f));
    DrawRectangleLinesEx(menuButton, 2.0f, Fade((Color){198, 221, 247, 255}, 0.98f));
    DrawUiText("Menu: M / ; / Esc",
             menuButton.x + menuButton.width / 2.0f - MeasureUiTextWidth("Menu: M / ; / Esc", actionFont) / 2.0f + 1.0f,
             menuButton.y + 15.0f,
             actionFont,
             Fade(BLACK, 0.70f));
    DrawUiText("Menu: M / ; / Esc",
             menuButton.x + menuButton.width / 2.0f - MeasureUiTextWidth("Menu: M / ; / Esc", actionFont) / 2.0f,
             menuButton.y + 14.0f,
             actionFont,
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
    LoadLeaderboard();

    if (game->players.count == 1) {
        game->selectedNameIndex[1] = 0;
    } else {
        game->selectedNameIndex[1] = 1;
    }

    LoadGameTextures(game);
    LoadUIFont();

    if (game->externalSkinLoaded) {
        SetStatusMessage(game, "External snake avatar texture loaded.", 3.0f);
    } else {
        SetStatusMessage(game, "Using procedural realistic snake avatar.", 3.0f);
    }

    SavePlayersToJson(&game->players);
}

void GameShutdown(GameState *game) {
    SavePlayersToJson(&game->players);
    SaveLeaderboard();
    UnloadUIFont();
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

        if (match->introCountdownTimer > 0.0f) {
            match->introCountdownTimer -= frameTime;
            if (match->introCountdownTimer <= 0.0f) {
                match->introCountdownTimer = 0.0f;
                match->introGoTimer = MATCH_INTRO_GO_SECONDS;
                SetStatusMessage(game,
                                 TextFormat("%s  Go!", kStartWords[ClampInt(match->introWordIndex,
                                                                           0,
                                                                           (int)(sizeof(kStartWords) / sizeof(kStartWords[0])) - 1)]),
                                 1.2f);
            }
            return;
        }

        if (match->introGoTimer > 0.0f) {
            match->introGoTimer -= frameTime;
            if (match->introGoTimer < 0.0f) {
                match->introGoTimer = 0.0f;
            }
            return;
        }

        if (match->comboTimer > 0.0f) {
            match->comboTimer -= frameTime;
            if (match->comboTimer <= 0.0f) {
                match->comboTimer = 0.0f;
                match->comboStreak = 0;
                match->comboLastBonus = 0;
            }
        }

        match->food.pulseTime += frameTime;
        if (match->danger.active) {
            match->danger.pulseTime += frameTime;
        }
        if (match->food.active && match->food.golden) {
            match->food.lifetime -= frameTime;
            if (match->food.lifetime <= 0.0f) {
                match->food.active = false;
                match->food.golden = false;
                match->food.lifetime = 0.0f;
                TrySpawnFood(match);
                TrySpawnDangerFood(match);
                SetStatusMessage(game, "Golden food faded away.", 1.2f);
            }
        }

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
