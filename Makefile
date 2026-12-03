CC      = gcc
CFLAGS  = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -g -Iinclude -pthread
LDFLAGS = -pthread -lrt

ifeq ($(SAN),thread)
	CFLAGS  += -fsanitize=thread
	LDFLAGS += -fsanitize=thread
else ifeq ($(SAN),address)
	CFLAGS  += -fsanitize=address -fsanitize=undefined
	LDFLAGS += -fsanitize=address -fsanitize=undefined
endif

TARGET  = mchat-server
SRCS    = src/server.c

all: $(TARGET)

$(TARGET): $(SRCS) include/common.h
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

clean:
	rm -f $(TARGET)

.PHONY: all clean