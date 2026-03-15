client_sources = src/client.c src/snake.c src/network/socks.c src/network/protocol-udp.c src/network/protocol-tcp.c
server_sources = src/server.c src/snake.c src/network/socks.c src/network/protocol-udp.c src/network/protocol-tcp.c

debug_flags = -std=c99 -D_DEFAULT_SOURCE -g -Wall -Wextra -Wno-alloc-size
release_flags = -std=c99 -D_DEFAULT_SOURCE -Os -Wall

unix_compiler = gcc
nt_compiler = x86_64-w64-mingw32-gcc

nt_flags = -lws2_32 -liphlpapi -static

all: linux windows
linux: bin/client bin/server
windows: bin/client.exe bin/server.exe

bin/:
	mkdir -p bin

bin/client_debug: $(client_sources) bin/
	$(unix_compiler) $< $(debug_flags) -I./deps/raylib-5.5_linux_amd64/include/ \
	-L./deps/raylib-5.5_linux_amd64/lib/ -lm -lraylib -lglfw -lGL -o $@
bin/client: $(client_sources) bin/
	$(unix_compiler) $< $(release_flags) -I./deps/raylib-5.5_linux_amd64/include/ \
	-L./deps/raylib-5.5_linux_amd64/lib/ -lm -lraylib -o $@
bin/client_debug.exe: $(client_sources) bin/
	$(nt_compiler) $< $(debug_flags) $(nt_flags) -I./deps/raylib-5.5_win64_mingw-w64/include/ \
	-L./deps/raylib-5.5_win64_mingw-w64/lib/ -lm -lraylib -lopengl32 -lgdi32 -lwinmm -o $@
bin/client.exe: $(client_sources) bin/
	$(nt_compiler) $< $(release_flags) $(nt_flags) -I./deps/raylib-5.5_win64_mingw-w64/include/ \
	-L./deps/raylib-5.5_win64_mingw-w64/lib/ -lm -lraylib -lopengl32 -lgdi32 -lwinmm -mwindows -o $@

bin/server_debug: $(server_sources) bin/
	$(unix_compiler) $< $(debug_flags) -o $@
bin/server: $(server_sources) bin/
	$(unix_compiler) $< $(release_flags) -o $@
bin/server_debug.exe: $(server_sources) bin/
	$(nt_compiler) $< $(debug_flags) $(nt_flags) -o $@
bin/server.exe: $(server_sources) bin/
	$(nt_compiler) $< $(release_flags) $(nt_flags) -o $@

client_run: bin/client_debug
	$<
client_nt_run: bin/client_debug.exe
	wine $<
server_run: bin/server_debug
	$<
server_nt_run: bin/server_debug.exe
	wine $<

client_debug: bin/client_debug
	gdb $<
server_debug: bin/server_debug
	gdb $<

clean:
	rm -r bin
