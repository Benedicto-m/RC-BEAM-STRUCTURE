CC     ?= gcc
CFLAGS ?= -std=c99 -Wall -Wextra -pedantic -O2
SRC     = src/main.c src/bael.c src/semelle.c src/poutre.c src/fleche.c src/json_flat.c

build/bael_cli: $(SRC) include/*.h
	@mkdir -p build
	@start=$$(date +%s.%N); \
	$(CC) $(CFLAGS) -Iinclude -o $@ $(SRC) -lm; \
	end=$$(date +%s.%N); \
	echo "Compiled in $$(awk "BEGIN {printf \"%.3f\", $$end - $$start}") seconds"

clean:
	rm -rf build
