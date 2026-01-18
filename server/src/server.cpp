#include <enet/enet.h>
#include <unordered_map>
#include <utility>
#include <vector>
#include <cstring>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <chrono>
#include "maps.h"

constexpr float TICK_RATE = 60.0f;
constexpr float DT = 1.0f / TICK_RATE;

const float TANK_SPEED = 5.0f;
const float BULLET_SPEED = 8.0f;

const float BULLET_SIZE = 6.0f;

static ENetHost* server = nullptr;

enum PacketType : uint8_t {
	PACKET_ID = 1,
	PACKET_INPUT = 2,
	PACKET_GAMESTATE = 3,
	PACKET_BULLET = 4,
	PACKET_MAP = 5
};

struct IdPacket {
	uint8_t type;
	uint8_t id;
};

struct MapPacket {
    uint8_t type;
    uint8_t width;
    uint8_t height;
    uint8_t data[MAP_HEIGHT * MAP_WIDTH];
};

struct GameStateHeader {
	uint8_t type;
	uint8_t tank_count;
	uint8_t bullet_count;
};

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

struct Player {
	uint8_t id = 0;
	ENetPeer* peer = nullptr;

	float input_x = 0.0f;
	float input_y = 0.0f;

	TankState tank_state{};
};

std::unordered_map<uint8_t, Player> players;
std::unordered_map<uint8_t, BulletState> bullets;

struct vec2 { float x; float y;};
std::vector<vec2> spawn_points;

uint8_t current_map[MAP_HEIGHT][MAP_WIDTH];

bool game_ended = false;

void NormalizeVector(float x, float y, float& out_x, float& out_y)
{
	float length = std::sqrt(x*x + y*y);

	if (length == 0.0f) {
		out_x = 0.0f;
		out_y = 0.0f;
		return;
	}

	out_x = x / length;
	out_y = y / length;
}

bool existsPlayerWithId(uint8_t id) {
	return players.find(id) != players.end();
}

int getPeerId(ENetPeer* peer) {
	for (auto& [id, player] : players) {
		if (player.peer == peer)
			return id;
	}
	return -1;
}

void SetupTank(uint8_t id, TankState& tank_state) {
	vec2 spawn_pos = spawn_points[id % spawn_points.size()];
	tank_state.x = spawn_pos.x;
	tank_state.y = spawn_pos.y;
	tank_state.vx = 0.0f;
	tank_state.vy = 0.0f;
	tank_state.rot = 0.0f;
	tank_state.shot = false;
	tank_state.health = 3;
}

void BroadcastMap() {
    MapPacket pkt;
    pkt.type = PACKET_MAP;
    pkt.width = MAP_WIDTH;
    pkt.height = MAP_HEIGHT;

    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++)
            pkt.data[y * MAP_WIDTH + x] = current_map[y][x];

    ENetPacket* packet = enet_packet_create(
        &pkt,
        sizeof(pkt),
        ENET_PACKET_FLAG_RELIABLE
    );

	enet_host_broadcast(server, 0, packet);
    enet_host_flush(server);
	
	std::cout << "Map data broadcast\n";
}

void OnClientConnect(ENetEvent event) {
	uint8_t id = 0;
	do {
		++id;
	} while (existsPlayerWithId(id));

	Player new_player;
	new_player.id = id;
	new_player.peer = event.peer;

	new_player.input_x = 0.0f;
	new_player.input_y = 0.0f;
	
	SetupTank(id, new_player.tank_state);

	players.emplace(id, new_player);

	IdPacket pkt;
	pkt.type = PACKET_ID;
	pkt.id = id;

	ENetPacket* packet = enet_packet_create(
		&pkt,
		sizeof(pkt),
		ENET_PACKET_FLAG_RELIABLE
	);

	enet_peer_send(event.peer, 0, packet);
	enet_host_flush(server);

	enet_peer_timeout(event.peer, 0, 0, 1500);
	
	std::cout << "Player connected with id " << (int)id << '\n';
	
	BroadcastMap();
}

void OnClientDisconnect(ENetEvent event) {
	int id = getPeerId(event.peer);
	if (id != -1) {
		players.erase(id);
		std::cout << "Player " << id << " disconnected\n";
	}
}

void OnEventRecieved(ENetEvent event) {
	struct InputPacket {
		float x;
		float y;
		float rot;
		bool shoot;
	};
	
	if (event.packet->dataLength == sizeof(InputPacket)) {
		InputPacket input;
		std::memcpy(&input, event.packet->data, sizeof(InputPacket));
		
		int id = getPeerId(event.peer);
		if (id != 0) {
			NormalizeVector(input.x, input.y,
							players[id].input_x, players[id].input_y);
			players[id].tank_state.rot = input.rot;
			players[id].tank_state.shot = input.shoot;
		}
	} else {
		std::cout << "Received packet with unexpected size: "
				  << event.packet->dataLength << " (expected " 
				  << sizeof(InputPacket) << ")\n";
	}
	
	enet_packet_destroy(event.packet);
}

bool LoadMapFromFile(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cout << "Failed to open map file: " << path << "\n";
        return false;
    }

    std::string line;
    for (int y = 0; y < MAP_HEIGHT; y++) {
        if (!std::getline(file, line) || (int)line.size() < MAP_WIDTH) {
            std::cout << "Invalid map format: " << path << "\n";
            return false;
        }

        for (int x = 0; x < MAP_WIDTH; x++) {
            switch (line[x]) {
                case '#': current_map[y][x] = 1; break;
                case 'S': current_map[y][x] = 2; break;
                default:  current_map[y][x] = 0; break;
            }
        }
    }

    return true;
}

bool LoadRandomMap()
{
    namespace fs = std::filesystem;

    std::vector<fs::path> files;

    for (const auto& entry : fs::directory_iterator("maps")) {
        if (entry.is_regular_file())
            files.push_back(entry.path());
    }

    if (files.empty()) {
        std::cout << "No map files found \n";
        return false;
    }

    const fs::path& chosen = files[rand()%files.size()];

    std::cout << "Loading map: " << chosen.filename().string() << "\n";

    return LoadMapFromFile(chosen.string());
}

void GetSpawns()
{
    spawn_points.clear();
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++)
            if (current_map[y][x] == 2)
                spawn_points.push_back({x * TILE_SIZE + TILE_SIZE / 2.0f, y * TILE_SIZE + TILE_SIZE / 2.0f});
}

void RestartGame(){
	// Erase bullets
	bullets.clear();
	// Set all tanks to inital state
	for (auto& [id, p] : players) {
		SetupTank(id, p.tank_state);
	}
	
	LoadRandomMap();
	GetSpawns();
	BroadcastMap();
	
	game_ended = false;
}

bool IsWall(float x, float y){
	int tx = (int)(x/TILE_SIZE);
	int ty = (int)(y/TILE_SIZE);

    if (tx < 0 || ty < 0 || tx >= MAP_WIDTH || ty >= MAP_HEIGHT) return true;

    return current_map[ty][tx] == 1;
}

void SimulateTanks(float dt) {
	for (auto& [id, p] : players) {
		TankState& t = p.tank_state;
		
		if (t.health <= 0) continue; // Skip if dead 👍
		
		t.vx += p.input_x * 2.0f;
		t.vy += p.input_y * 2.0f;

		float len = sqrt(t.vx * t.vx +
						 t.vy * t.vy);

		if (len > TANK_SPEED) {
			t.vx = (t.vx / len) * TANK_SPEED;
			t.vy = (t.vy / len) * TANK_SPEED;
		}

		// Check for wall and move
		float nextx = t.x + t.vx;
		float nexty = t.y + t.vy;
			
		if (!IsWall(nextx, t.y)) t.x = nextx;
		if (!IsWall(t.x, nexty)) t.y = nexty;

		t.vx *= 0.75f;
		t.vy *= 0.75f;
		
		if (t.shot) {
			t.shot = false;
			
			float vx = std::cos((t.rot-90.0f)*0.017453292519943295f) * BULLET_SPEED;
			float vy = std::sin((t.rot-90.0f)*0.017453292519943295f) * BULLET_SPEED;
			
			uint8_t id = 0;
			do {
				++id;
			} while (bullets.find(id) != bullets.end());
			
			BulletState b;
			b.x = t.x;
			b.y = t.y;
			b.vx = vx;
			b.vy = vy;
			b.origin_id = p.id;
			b.id = id;
			
			bullets.emplace(id, b);
		}
	}
}

void SimulateBullets(float dt)
{
    const float BULLET_RADIUS = 6.0f;
    const float TANK_RADIUS = 18.0f;
	const float DIST = BULLET_RADIUS + TANK_RADIUS;
	const float DIST_SQ = DIST * DIST;

    for (auto it = bullets.begin(); it != bullets.end(); ) {
        BulletState& b = it->second;

        b.x += b.vx;
        b.y += b.vy;

        bool destroyed = false;

        for (auto& [pid, player] : players) {
            TankState& t = player.tank_state;
			
            if (pid == b.origin_id || t.health <= 0)
                continue;

            float dx = b.x - t.x;
            float dy = b.y - t.y;

            float dist_sq = dx * dx + dy * dy;

            if (dist_sq <= DIST_SQ) {
                std::cout << "HIT tank " << (int)pid << "\n";
                t.health--;
                destroyed = true;
                break;
            }
        }

        if (destroyed ||
            b.x < -50 || b.x > 850 ||
            b.y < -50 || b.y > 500 ||
			IsWall(b.x,b.y)) {
            it = bullets.erase(it);
        } else {
            ++it;
        }
    }
}

void BroadcastState() {
	uint8_t tank_count   = (uint8_t)players.size();
	uint8_t bullet_count = (uint8_t)bullets.size();

	size_t packet_size =
		sizeof(GameStateHeader) +
		tank_count   * sizeof(TankState) +
		bullet_count * sizeof(BulletState);

	std::vector<uint8_t> buffer(packet_size);
	uint8_t* ptr = buffer.data();

	GameStateHeader header;
	header.type = PACKET_GAMESTATE;
	header.tank_count = tank_count;
	header.bullet_count = bullet_count;

	std::memcpy(ptr, &header, sizeof(header));
	ptr += sizeof(header);

	for (auto& [id, p] : players) {
		TankState state = p.tank_state;
		state.id = id;

		std::memcpy(ptr, &state, sizeof(TankState));
		ptr += sizeof(TankState);
	}

	for (auto& [id, b] : bullets) {
		std::memcpy(ptr, &b, sizeof(BulletState));
		ptr += sizeof(BulletState);
	}

	ENetPacket* packet = enet_packet_create(
		buffer.data(),
		buffer.size(),
		ENET_PACKET_FLAG_UNSEQUENCED
	);

	enet_host_broadcast(server, 0, packet);
}

void CheckWinCondition(){
	int alive_tanks = 0;
	for (auto& [id, p] : players) {
		if (p.tank_state.health > 0) alive_tanks++;
	}
	if (alive_tanks <= 1 && players.size() > 1) game_ended = true;
}

uint16_t ReadPortFromFile(const std::string& filename)
{
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cout << "PORT: Failed to open " << filename << ", using default 1234\n";
        return 1234;
    }

    int port = 1234;
    file >> port; // read number directly
    if (port <= 0 || port > 65535) {
        std::cout << "PORT: Invalid port in file, using default 1234\n";
        return 1234;
    }

    return static_cast<uint16_t>(port);
}

int main() {
	if (enet_initialize() != 0) {
		std::cerr << "Failed to initialize ENet\n";
		return 1;
	}
	atexit(enet_deinitialize);

	ENetAddress address;
	address.host = ENET_HOST_ANY;
	address.port = ReadPortFromFile("port.txt");

	server = enet_host_create(
		&address,  // bind address
		32,		// max clients
		2,		 // channels
		0,		 // incoming bandwidth
		0		  // outgoing bandwidth
	);

	if (!server) {
		return 1;
	}

	std::cout << "Server started on port "<< address.port << "...\n";

	srand(time(0));

	LoadRandomMap();
	GetSpawns();
	BroadcastMap();

	auto last = std::chrono::high_resolution_clock::now();
	float accumulator = 0.0f;
	
	ENetEvent event;
	while (true) {
		while (enet_host_service(server, &event, 0) > 0) {
			switch (event.type) {
				case ENET_EVENT_TYPE_CONNECT:
					OnClientConnect(event);
					break;
				case ENET_EVENT_TYPE_RECEIVE:
					OnEventRecieved(event);
					break;
				case ENET_EVENT_TYPE_DISCONNECT:
					OnClientDisconnect(event);
					break;
				default:
					std::cout << "Enet event type not handled\n";
					break;
			}
		}

		// Process player imput
		auto now = std::chrono::high_resolution_clock::now();
		float frameTime = std::chrono::duration<float>(now - last).count();
		last = now;

		accumulator += frameTime;
		while (accumulator >= DT) {
			SimulateTanks(DT);
			SimulateBullets(DT);
			CheckWinCondition();
			if (game_ended) RestartGame();
			BroadcastState();
			accumulator -= DT;
		}
	}

	enet_host_destroy(server);
	return 0;
}
