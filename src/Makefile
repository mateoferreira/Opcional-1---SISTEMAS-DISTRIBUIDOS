CC=gcc
CFLAGS= -Wshadow -Wall -Wextra -Werror -O2
OBJ = Latencias.o
LIBS = -lpthread

%.o: %.c
	$(CC) -c -o $@ $< $(CFLAGS)

all: Latencias

latencias: $(OBJ)
	$(CC) -o $@ $^ $(CFLAGS) $(LIBS)


clean:
	rm -f *.o Latencias