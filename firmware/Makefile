L=components/lvgl
D=components/duktape
FLAGS=-DLV_CONF_SKIP -DLV_KCONFIG_IGNORE -DLV_USE_TJPGD=1 -DLV_USE_FS_MEMFS=1 -DLV_FS_MEMFS_LETTER=77 -DLV_FONT_MONTSERRAT_24=1 -DLV_MEM_SIZE=131072 -DLV_COLOR_DEPTH=16
CPPFLAGS=$(FLAGS) -I$(L) -I$(D) -Ibuild
CFLAGS=-std=gnu11 -O0 -g0
SRC=$(shell find $(L)/src -name '*.c') $(D)/duktape.c main/engine.c main/port.c
OBJ=$(SRC:%.c=build/%.o)
build/reader: $(OBJ)
	$(CC) $^ -lm -o $@
build/%.o: %.c
	@mkdir -p $(@D)
	@$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/main/engine.o: build/assets.h
build/assets.h: pack.py $(wildcard site/*) site
	@mkdir -p build
	python3 pack.py $@
test: build/reader
	python3 test.py
