NAME := pstree
export MODULE := M2

CC := gcc
CFLAGS := -Wall -Wextra -D_DEFAULT_SOURCE -I../testkit

# Main executable
$(NAME): pstree.c
	$(CC) $(CFLAGS) -o $@ $<

# Test executable
$(NAME)-test: tests.c ../testkit/testkit.c pstree.c
	$(CC) $(CFLAGS) -o $@ tests.c ../testkit/testkit.c pstree.c

all: $(NAME)

test: $(NAME)-test
	TK_VERBOSE=1 ./$(NAME)-test

clean:
	rm -f $(NAME) $(NAME)-test

.PHONY: all test clean
