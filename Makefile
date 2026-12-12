
CC = gcc
CFLAGS = -Wall -Wextra -std=c11

all: Server Client

Server: ChatServer.c
	$(CC) $(CFLAGS) -o server ChatServer.c

Client: ChatClient.c
	$(CC) $(CFLAGS) -o client ChatClient.c

clean:
	rm -f Server Client

.PHONY: all clean
