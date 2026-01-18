#include <enet/enet.h>
#include <iostream>
#include <fstream>
#include <cstring>
#include <unordered_map>
#include "networkhelper.h"
#include "maps.h"

static ENetHost* client = nullptr;
static ENetPeer* peer   = nullptr;

uint8_t player_id = 0;

struct ServerAddress {
    std::string ip;
    uint16_t port;
};

ServerAddress ReadServerIP(const std::string& filename)
{
    std::ifstream file(filename);
    ServerAddress addr;

    if (!file.is_open()) {
        std::cout << "NETWORK: Failed to open IP file, using localhost:1234\n";
        addr.ip = "127.0.0.1";
        addr.port = 1234;
        return addr;
    }

    // Read IP
    std::string line;
    if (!std::getline(file, line) || line.empty()) {
        std::cout << "NETWORK: IP file empty, using localhost\n";
        addr.ip = "127.0.0.1";
    } else {
        addr.ip = line;
    }

    // Read port
    if (!std::getline(file, line) || line.empty()) {
        std::cout << "NETWORK: No port specified, using 1234\n";
        addr.port = 1234;
    } else {
        try {
            addr.port = static_cast<uint16_t>(std::stoi(line));
        } catch (...) {
            std::cout << "NETWORK: Invalid port, using 1234\n";
            addr.port = 1234;
        }
    }

    return addr;
}

bool Network_Init() {
	if (enet_initialize() != 0) {
		std::cout << "NETWORK: Failed to initialize ENet\n";
		return false;
	}

	client = enet_host_create(nullptr, 1, 2, 0, 0);
	if (!client) {
		std::cout << "NETWORK: Failed to create ENet client\n";
		return false;
	}

	ENetAddress address;
	ServerAddress addr = ReadServerIP("server_ip.txt");
	enet_address_set_host(&address, addr.ip.c_str());
	address.port = addr.port;

	peer = enet_host_connect(client, &address, 2, 0);
	if (!peer) {
		std::cout << "NETWORK: Failed to connect to server\n";
		return false;
	}

	ENetEvent event;
	if (enet_host_service(client, &event, 4000) > 0 &&
		event.type == ENET_EVENT_TYPE_CONNECT) {
		std::cout << "NETWORK: Connected to server\n";
	} else {
		std::cout << "NETWORK: Connection timeout\n";
		return false;
	}

	return true;
}

void Network_Send_Player_Input(float x, float y, float rot, bool shoot){
	struct InputPacket {
		float x;
		float y;
		float rot;
		bool shoot;
	} input = {x, y, rot, shoot};
	
	ENetPacket* packet = enet_packet_create(
		&input,
		sizeof(input),
		ENET_PACKET_FLAG_RELIABLE
	);
	
	enet_peer_send(peer, 0, packet);
	enet_host_flush(client);
}

void Network_Update() {
	if (!client) return;

	ENetEvent event;
	while (enet_host_service(client, &event, 0) > 0) {
		if (event.type == ENET_EVENT_TYPE_RECEIVE) {

			uint8_t* data = event.packet->data;
			uint8_t type  = data[0];

			switch (type) {
				case PACKET_ID: {
					if (event.packet->dataLength >= 2) {
						uint8_t id = data[1];
						player_id = id;
						std::cout << "NETWORK: Assigned player ID: " << (int)id << "\n";
					}
					break;
				}
				
				case PACKET_GAMESTATE: {
					uint8_t* data = event.packet->data;
					size_t len = event.packet->dataLength;

					// Minimum size
					if (len < sizeof(GameStateHeader)) {
						std::cout << "NETWORK: Gamestate packet too small\n";
						break;
					}

					GameStateHeader header;
					std::memcpy(&header, data, sizeof(header));

					size_t expected =
						sizeof(GameStateHeader) +
						header.tank_count * sizeof(TankState) +
						header.bullet_count * sizeof(BulletState);

					if (len != expected) {
						std::cout << "NETWORK: Gamestate size mismatch\n";
						break;
					}

					uint8_t* ptr = data + sizeof(GameStateHeader);

					tanks.clear();
					for (uint8_t i = 0; i < header.tank_count; ++i) {
						TankState state;
						std::memcpy(&state, ptr, sizeof(TankState));
						ptr += sizeof(TankState);

						tanks[state.id] = state;
					}
					
					bullets.clear();
					for (uint8_t i = 0; i < header.bullet_count; ++i) {
						BulletState state;
						std::memcpy(&state, ptr, sizeof(BulletState));
						ptr += sizeof(BulletState);

						bullets[state.id] = state;
					}
					// std::cout << "NETWORK: Gamestate recieved\n";
					break;
				}
				
				case PACKET_BULLET: {
						std::cout << "NETWORK: BULLETS\n";
					break;
				}
				
				case PACKET_MAP: {
					if (event.packet->dataLength < 3)
						break;
					uint8_t width  = data[1];
					uint8_t height = data[2];
					
					for (int y = 0; y < height; y++)
						for (int x = 0; x < width; x++)
							map[y][x] = data[3 + y * width + x];
					
					std::cout << "Map received: " << (int)width << "x" << (int)height << "\n";
					break;
				}


				default:
					std::cout << "NETWORK: Unknown packet type " << (int)type << "\n";
					break;
			}

			enet_packet_destroy(event.packet);
		}
	}
}

void Network_Shutdown() {
	if (!client) return;

	enet_peer_disconnect(peer, 0);
	enet_host_destroy(client);
	enet_deinitialize();

	client = nullptr;
	peer   = nullptr;
}
