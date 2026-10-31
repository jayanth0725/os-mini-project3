CC = gcc
CFLAGS = -std=c23 -D_POSIX_C_SOURCE=200112L -Wall -Wextra -Wpedantic -Werror
LDFLAGS = -lpthread

all: birthday-boy

birthday-boy: birthday-boy.c graph.c
		$(CC) $(CFLAGS) -o birthday-boy birthday-boy.c graph.c $(LDFLAGS)

clean:
		rm -f birthday-boy

.PHONY: all clean