CC = gcc
CFLAGS = -Wall -Wextra -pthread -std=c23

all: airport-troubles

airport-troubles: airport-troubles.c
		$(CC) $(CFLAGS) -o airport-troubles airport-troubles.c
	
clean:
		rm -f airport-troubles

.PHONY: all clean