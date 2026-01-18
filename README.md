# Tank Game

A simple multiplayer game made with raylib and ENet in c++\
The project contains the source files for both the client and server\
Players move tanks, shoot, collide with walls

## Controls
- Move: WASD
- Aim: Aims towards mouse pointer
- Shoot: Mouse left

## Features
- Multiplayer client - server structure
- Health system
- Tile based maps
- Restart when one player remains

## Client
Connects to server, sends player input and draws the recieved gamestate
Server IP address is read from server_ip.txt where the IP is the first line and the port is the second one

## Maps
Maps are loaded by the server and sent to the players as data. This allows you to easely add new maps on the server-side while the server is running without having to update the client.\
Maps are plain text files in the server/maps dir with simple symbols defining the elements on the map
- \# = wall
- S = Player spawn point
- Space = Empty space

## Server
The server recieved player input, simulates the tanks and bullets and broadcasts the gamestate to the clients
The game restarts when one player remains
The port is read from port.txt
