CC = gcc
CFLAGS = -std=c23 -Wall -Wextra -Wpedantic -Werror
LDFLAGS = -lpthread

all: birthday-boy

birthday-boy: birthday-boy.c graph.c
		$(CC) $(CFLAGS) -o birthday-boy birthday-boy.c graph.c $(LDFLAGS)

clean:
		rm -f birthday-boy

.PHONY: all clean