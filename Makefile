CC = gcc
CFLAGS = -Wall -Werror -g

SERVER_OBJS = server.o players.o net_util.o protocol.o game.o socket.o
CLIENT_OBJS = client.o net_util.o protocol.o socket.o
TEST_OBJS = test_game.o game.o

HEADERS = $(wildcard *.h)FLAGS = -Wall -Werror -g

all: server clients

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $(SERVER_OBJS)

client: $(CLIENT_OBJS)s
	$(CC) $(CFLAGS) -o $@ $(CLIENT_OBJS)

test_game: $(TEST_OBJS)
	$(CC) $(CFLAGS) -o $@ $(TEST_OBJS)

# Separate compilation: each .c file becomes a .o file. Every object is
# rebuilt when any header changes, so a stale object can never be linked.
%.o: %.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $<

.PHONY: clean all
clean:
	rm *.o server clients test_game