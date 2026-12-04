CC := gcc
CFLAGS := -Wall -Wextra -Iinclude
LDFLAGS := -lm

TARGET := main
SRCS := src/main.c src/rocket.c src/physics.c src/simulation.c src/display.c
OBJS := $(SRCS:.c=.o)

.PHONY: all clean check

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

check: $(TARGET)
	./$(TARGET) --check

clean:
	rm -f $(OBJS) $(TARGET)
