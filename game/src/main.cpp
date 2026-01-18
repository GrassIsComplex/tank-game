#include <raylib.h>
#include <raymath.h>
#include <vector>
#include <iostream>
#include "networkhelper.h"
#include "maps.h"

Texture tank_body_tex;
Texture tank_top_tex;
Texture bullet_tex;

float LerpAngle(float from, float to, float t) {
	float delta = fmod(to - from, 360.0f);
	if (delta > 180.0f) delta -= 360.0f;
	if (delta < -180.0f) delta += 360.0f;
	return from + delta * t;
}

class Tank{
	public:
		Vector2 position = {0.0, 0.0};
		Vector2 velocity = {0.0, 0.0};
		float body_rotation = 0.0f;
		float top_rotation = 0.0f;
		uint8_t health = 3;
		Color col = WHITE;
		void Update(){
			float len = Vector2Length(velocity);
			if (len > 5.0f) velocity = Vector2Normalize(velocity) * 5.0f;
			
			if (len > 0.1f) {
				float target_rotation = (atan2(velocity.y, velocity.x) + PI/2.0f) * RAD2DEG;
				
				float rotation_speed = 0.2f;
				body_rotation = LerpAngle(body_rotation, target_rotation, rotation_speed);
			}
			
			position.x += velocity.x;
			position.y += velocity.y;
			
			velocity *= 0.75;
		}
		void Draw() {
			float size = 256.0f / 8.0f;

			Rectangle src = { 0, 0, 256, 256 };
			Rectangle dst = { position.x, position.y, size, size };
			Vector2 origin = { size / 2.0f, size / 2.0f };

			DrawTexturePro(tank_body_tex, src, dst, origin, body_rotation, health <= 0 ? ColorBrightness(col, -0.6f) : col);
			DrawTexturePro(tank_top_tex,  src, dst, origin, top_rotation, health <= 0 ? ColorBrightness(col, -0.6f) : col);
		};
};

class Bullet{
	public:
		uint8_t origin_id;
		Vector2 position = {0.0, 0.0};
		Vector2 velocity = {0.0, 0.0};
		void Update(){
			position += velocity;
		}
		void Draw(){
			/*float size = 16.0f;

			Rectangle src = { 0, 0, 128, 128 };
			Rectangle dst = { position.x, position.y, size, size };
			Vector2 origin = { size / 2.0f, size / 2.0f };

			DrawTexturePro(bullet_tex, src, dst, origin, 0.0f, WHITE);
			*/
			DrawCircleV(position, 6, {200,200,200,255});
			DrawCircleLinesV(position, 6, BLACK);
		};
};

std::unordered_map<uint8_t, TankState> tanks;
std::unordered_map<uint8_t, BulletState> bullets;

std::unordered_map<uint8_t, Tank> client_tanks;
std::unordered_map<uint8_t, Bullet> client_bullets;

uint8_t map[MAP_HEIGHT][MAP_WIDTH];

void TankAdapter() {
	for (auto& [id, tank_state] : tanks) {
		auto t = client_tanks.find(id);
		if (t != client_tanks.end()) {
			float lerp_factor = 0.6f;
			t->second.position.x = Lerp(t->second.position.x, tank_state.x,  lerp_factor);
			t->second.position.y = Lerp(t->second.position.y, tank_state.y,  lerp_factor);
			t->second.velocity.x = Lerp(t->second.velocity.x, tank_state.vx, lerp_factor);
			t->second.velocity.y = Lerp(t->second.velocity.y, tank_state.vy, lerp_factor);
			t->second.health = tank_state.health;
			if (id != player_id) t->second.top_rotation = tank_state.rot; // t->second.top_rotation = Lerp(t->second.top_rotation, tank_state.rot, lerp_factor);
		} else {
			Tank tank;
			tank.position.x = tank_state.x;
			tank.position.y = tank_state.y;
			tank.velocity.x = tank_state.vx;
			tank.velocity.y = tank_state.vy;
			tank.top_rotation = tank_state.rot;
			tank.health = tank_state.health;
			client_tanks.emplace(id, tank);
		}
	}

	for (auto t = client_tanks.begin(); t != client_tanks.end(); ) {
		if (tanks.find(t->first) == tanks.end()) {
			t = client_tanks.erase(t);
		} else {
			++t;
		}
	}
}

void BulletAdapter() {
	for (auto& [id, bullet_state] : bullets) {
		auto t = client_bullets.find(id);
		if (t != client_bullets.end()) {
			float lerp_factor = 0.6f;
			t->second.position.x = Lerp(t->second.position.x, bullet_state.x,  lerp_factor);
			t->second.position.y = Lerp(t->second.position.y, bullet_state.y,  lerp_factor);
			t->second.velocity.x = Lerp(t->second.velocity.x, bullet_state.vx, lerp_factor);
			t->second.velocity.y = Lerp(t->second.velocity.y, bullet_state.vy, lerp_factor);
		} else {
			Bullet bullet;
			bullet.position.x = bullet_state.x;
			bullet.position.y = bullet_state.y;
			bullet.velocity.x = bullet_state.vx;
			bullet.velocity.y = bullet_state.vy;
			client_bullets.emplace(id, bullet);
		}
	}

	for (auto t = client_bullets.begin(); t != client_bullets.end(); ) {
		if (bullets.find(t->first) == bullets.end()) {
			t = client_bullets.erase(t);
		} else {
			++t;
		}
	}
}

void Update() {
	float input_x = 0.0;
	float input_y = 0.0;
	if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) input_x += 1.0f;
	if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) input_x -= 1.0f;
	if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) input_y -= 1.0f;
	if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) input_y += 1.0f;

	for (auto& [id, tank] : client_tanks) {
		tank.Update();
	}
	for (auto& [id, bullet] : client_bullets) {
		bullet.Update();
	}
	
	Vector2 mouse_pos = GetMousePosition();
	Vector2 d = Vector2Subtract(client_tanks[player_id].position, mouse_pos);
	float rot = (atan2(d.y, d.x) - PI/2) * RAD2DEG;
	
	client_tanks[player_id].top_rotation = rot;
	if (client_tanks[player_id].health > 0) client_tanks[player_id].velocity = {input_x, input_y};
	
	Network_Send_Player_Input(input_x, input_y, rot, IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
	
	Network_Update();

	TankAdapter();
	BulletAdapter();
}

void DrawMap() {
	for (int i = 0; i < MAP_HEIGHT; i++){
		for (int j = 0; j < MAP_WIDTH; j++){
			if (map[i][j] == 1) DrawRectangle(j*TILE_SIZE,i*TILE_SIZE,TILE_SIZE,TILE_SIZE,BLACK);
		}
	}
}

#define HBAR_SEG_WIDTH 6
#define HBAR_SEG_HEIGHT 8
#define HBAR_SEG_SEP 4
const int HBAR_WIDTH = 3 * HBAR_SEG_WIDTH + 2 * HBAR_SEG_SEP;
const int HBAR_WIDTH_OFFSET = HBAR_WIDTH / 2;
void DrawHealthbars() {
	for (auto& [id, tank] : client_tanks) {
		for (int i = 0; i < 3; i++){
			DrawRectangle(tank.position.x - HBAR_WIDTH_OFFSET + (HBAR_SEG_WIDTH + HBAR_SEG_SEP) * i-2, tank.position.y + 16-2, HBAR_SEG_WIDTH+4, HBAR_SEG_HEIGHT+4,	BLACK);
			DrawRectangle(tank.position.x - HBAR_WIDTH_OFFSET + (HBAR_SEG_WIDTH + HBAR_SEG_SEP) * i, tank.position.y + 16, HBAR_SEG_WIDTH, HBAR_SEG_HEIGHT, i < tank.health ? GREEN : RED);
		}
	}
}

void Draw() {
	BeginDrawing();
		ClearBackground(RAYWHITE);
		
		DrawMap();
		
		for (auto& [id, tank] : client_tanks) {
			float hue = fmodf(id * 137.5f, 360.0f);
			tank.col = ColorFromHSV(hue, 0.85f, 0.9f);
			tank.Draw();
		}
		for (auto& [id, bullet] : client_bullets) {
			bullet.Draw();
		}
		DrawHealthbars();
		
	EndDrawing();
}

int main() {
	if (!Network_Init())
		return 1;
	
	InitWindow(800, 448, "TankGame"); // 25x14 32px tiles
	SetTargetFPS(60);

	tank_body_tex = LoadTexture("tank_body.png");
	tank_top_tex  = LoadTexture("tank_top.png");

	while (!WindowShouldClose()) {
		Update();
		Draw();
	}

	Network_Shutdown();
	CloseWindow();
	return 0;
}