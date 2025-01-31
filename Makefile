release: bin/client bin/server

client_sources = src/client.c src/snake.c src/network/socks.c src/network/protocol.c
server_sources = src/client.c src/snake.c src/network/socks.c src/network/protocol.c

debug_flags = -g -O -static
release_flags = -O2 -static

unix_compiler = cc
nt_compiler = x86_64-w64-mingw32-cc

nt_flags = -lws2_32

bin/client_debug: $(client_sources)
	$(unix_compiler) $< $(debug_flags) -lraylib -lm -o $@
bin/client: $(client_sources)
	$(unix_compiler) $< $(release_flags) -lraylib -lm -o $@

bin/server_debug: $(server_sources)
	$(unix_compiler) $< $(debug_flags) -o $@
bin/server: $(server_sources)
	$(unix_compiler) $< $(release_flags) -lraylib -lm -o $@
bin/server_debug.exe: $(server_sources)
	$(nt_compiler) $< $(debug_flags) $(nt_flags) -o $@
bin/server.exe: $(server_sources)
	$(nt_compiler) $< $(release_flags) $(nt_flags) -o $@

client_run: bin/client_debug
	$<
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
