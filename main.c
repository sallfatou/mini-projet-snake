#include "raylib.h"
#include "snake.h"

int main(void) {
	GameState game = {0};

	InitWindow(GetWindowWidthPx(), GetWindowHeightPx(), "Snake - Mini Projet C");
	SetTargetFPS(60);

	GameInit(&game);

	while (!WindowShouldClose()) {
		GameHandleInput(&game);
		GameUpdate(&game);

		BeginDrawing();
		ClearBackground(RAYWHITE);
		GameDraw(&game);
		EndDrawing();
	}

	CloseWindow();
	return 0;
}


