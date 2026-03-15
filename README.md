# Multisnake - Multiplayer snake written in C with Raylib, Clay, and barebones Unix sockets
I wrote this game as a school assignment. During the process I got too fascinated and invested in it *a little* more
time, than was requered. This game uses Raylib as a multimedia library, Clay for the game UI, Unix sockets over custom
protocol for Server-Client communication that uses both UDP and TCP for transport, and TOML for configuration files.

## Building and running
| Intention              | Command        |
|------------------------|----------------|
| Build for all targets  | `make`         |
| Build for Linux        | `make linux`   |
| Build for Windows      | `make windows` |

## Dependencies
Linux: clang  
Windows: mingw32

## Project status
Migration to protobuf has started in the development branch. The development branch is a rewrite of the server and
client's network code, it also introduces protobuf instead of a custom application level protocol. Still WIP.

## Known issues
- When clients disconnect not in the reverse order they connected in, game starts having issues with identifing clients.
- All used libraries are bundled, and linked statically.
