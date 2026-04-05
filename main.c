#include "raylib.h"
#include "snake.h"

int main(void) {
	GameState game = {0};

	InitWindow(GetWindowWidthPx(), GetWindowHeightPx(), "Snake Arena - Mini Project C");
	SetTargetFPS(60);

	GameInit(&game);

	while (!WindowShouldClose() && !game.requestExit) {
		GameHandleInput(&game);
		GameUpdate(&game);

		BeginDrawing();
		ClearBackground(BLACK);
		GameDraw(&game);
		EndDrawing();
	}

	GameShutdown(&game);
	CloseWindow();
	return 0;
}


