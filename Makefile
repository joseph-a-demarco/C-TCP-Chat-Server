# Joseph DeMarco
# Unix & C Programming
#
# TCP Chat Server and Client
#
# Makefile compiles Server.c and Client.c to an executables: make
# delete all build outputs: make clean

CC = gcc
CFLAGS = -Wall -Wextra

.PHONY: all clean

all: server client

server: Server.c
		$(CC) $(CFLAGS) Server.c -o server
client: Client.c
		$(CC) $(CFLAGS) Client.c -o client

# make clean deletes everything make built.
clean:
		rm -f server client