CC       := gcc
TARGET   := app.out
BUILD    := build

SRC      := main.c $(wildcard matlib/*.c) external/glad/glad.c
OBJ      := $(SRC:%.c=$(BUILD)/%.o)
DEP      := $(OBJ:.o=.d)

CPPFLAGS := -I. -I./external -DDEBUG_INFO -MMD -MP
CFLAGS   := -std=c99 -Wextra -g
LDFLAGS  :=
LDLIBS   := -lSDL3 -lm

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

run: all
	./$(TARGET)

clean:
	rm -rf $(BUILD) $(TARGET)

-include $(DEP)
