# Home Tabs. "make" builds the payload (needs PS5_PAYLOAD_SDK), "make host" a copy for tests on Linux.
# SPDX-License-Identifier: GPL-3.0-or-later
SQL := -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION=1 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_MAX_MMAP_SIZE=0 -DSQLITE_TEMP_STORE=3 -DSQLITE_OMIT_DEPRECATED=1 -DSQLITE_DQS=0
OPT := -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
all: build/home-tabs.elf
ifdef PS5_PAYLOAD_SDK
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
endif
# js/tabs.min.js and js/rows.min.js are made from tabs.js and rows.js by js/small.js, because space is tight
GEN := build/scripts.h build/page.h build/fonts.h build/at9js.h
build/scripts.h: js/rows.min.js js/fold.js js/tabs.min.js js/hub.min.js
	mkdir -p build
	cd js && tr -d '\r' < fold.js > ../build/fold.js; cp tabs.min.js ../build/tabs.js; cp rows.min.js ../build/rows.js; cp hub.min.js ../build/hub.js
	cd build && for f in rows fold tabs hub; do xxd -i -n js_$$f $$f.js; done > scripts.h
build/page.h: web/index.html
	mkdir -p build
	xxd -i -n page_html $< > $@
build/at9js.h: web/atrac9.js
	mkdir -p build
	xxd -i -n at9_js $< > $@
build/fonts.h: $(wildcard web/fonts/*.woff2)
	mkdir -p build
	( cd web/fonts && for f in *.woff2; do xxd -i -n font_$${f%.woff2} $$f; done; echo 'static const struct { const char *name; const unsigned char *data; unsigned size; } FONTS[] = {'; \
	  for f in *.woff2; do n=$${f%.woff2}; echo "{\"$$n\", font_$$n, sizeof font_$$n},"; done; echo '};' ) > $@
build/home-tabs.elf: src/main.c src/patch.c $(GEN)
	$(CC) -O2 -w $(SQL) -c -o build/sqlite.o third_party/sqlite3.c
	$(CC) $(OPT) -Ibuild -c -o build/main.o src/main.c
	$(CC) $(OPT) -Ibuild -c -o build/patch.o src/patch.c
	$(CC) -o $@ build/main.o build/patch.o build/sqlite.o -lpthread -lSceSystemService
host: $(GEN)
	clang -O1 -w $(SQL) -c -o build/sqlite-host.o third_party/sqlite3.c
	clang $(OPT) -DHOST -DTRY_SECONDS=4 -g -fsanitize=address,undefined -Ibuild -o build/home-tabs-host src/main.c src/patch.c build/sqlite-host.o -lpthread -ldl -lm
.PHONY: all host
