CC     = gcc
CFLAGS = -Wall -Wextra -Wvla

tb: tb.c tpg.c tpg.h
	$(CC) $(CFLAGS) -o tb tb.c tpg.c

test: tb
	./tb

clean:
	rm -f tb