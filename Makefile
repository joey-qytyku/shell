SOURCES := $(wildcard src/*.c)
OBJECTS := $(patsubst src/%.c,build/%.o,$(SOURCES))
DEPS    := $(OBJECTS:.o=.d)

build/%.o: src/%.c
	$(CC) -MP $< -o $@

build/s90: $(OBJECTS)
	$(CC) build/*.o -o $@

clean:
	-rm build/*.o

all: build/s90

-include $(DEPS)
