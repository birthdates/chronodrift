CC      := cc
CFLAGS  := -std=c99 -O2 -Wall -Wextra -Wpedantic -Iinclude
LDFLAGS := -lm

CORE_SRC := src/engine.c src/levels.c src/render_ppm.c
APP_SRC  := $(CORE_SRC) src/server.c src/main.c
TEST_SRC := $(CORE_SRC) tests/test_engine.c

.PHONY: all run test preview clean

all: chronodrift

chronodrift: $(APP_SRC) include/chronodrift.h
	$(CC) $(CFLAGS) -o $@ $(APP_SRC) $(LDFLAGS)

run: chronodrift
	./chronodrift --port 8080

test: chronodrift_test
	./chronodrift_test

chronodrift_test: $(TEST_SRC) include/chronodrift.h
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC) $(LDFLAGS)

preview: chronodrift
	./chronodrift --preview docs/screenshots
	python3 -c "import glob; from PIL import Image; [Image.open(p).save(p[:-4]+'.png') for p in glob.glob('docs/screenshots/*.ppm')]"
	rm -f docs/screenshots/*.ppm

clean:
	rm -f chronodrift chronodrift_test docs/screenshots/*.ppm
