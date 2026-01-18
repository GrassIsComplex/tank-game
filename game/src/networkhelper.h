#pragma once

#include <cstdint>
#include <unordered_map>
#include "maps.h"

struct TankState {
    uint8_t id;
    float x;
    float y;
    float vx;
    float vy;
	float rot;
	bool shot;
	uint8_t health;
};

struct BulletState {
	uint8_t origin_id;
	uint8_t id;
	float x;
	float y;
	float vx;
	float vy;
};

enum PacketType : uint8_t {
    PACKET_ID = 1,
    PACKET_INPUT = 2,
    PACKET_GAMESTATE = 3,
	PACKET_BULLET = 4,
	PACKET_MAP = 5
};

struct GameStateHeader {
	uint8_t type;
	uint8_t tank_count;
	uint8_t bullet_count;
};

struct MapPacket {
    uint8_t type;
    uint8_t width;
    uint8_t height;
    uint8_t data[MAP_HEIGHT * MAP_WIDTH];
};


extern std::unordered_map<uint8_t, TankState> tanks;
extern std::unordered_map<uint8_t, BulletState> bullets;

extern uint8_t map[MAP_HEIGHT][MAP_WIDTH];

extern uint8_t player_id;

// Network API
bool Network_Init();
void Network_Update();
void Network_Send_Player_Input(float x, float y, float rot, bool shoot);
void Network_Shutdown();
