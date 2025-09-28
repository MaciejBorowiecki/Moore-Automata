# Flagi i linkowanie
CFLAGS  = -Wall -Wextra -Wno-implicit-fallthrough -std=gnu17 -fPIC -O2
LDFLAGS = -shared -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc \
          -Wl,--wrap=reallocarray -Wl,--wrap=free -Wl,--wrap=strdup \
          -Wl,--wrap=strndup

# Budowanie i linkowanie biblioteki
libma.so: ma.o memory_tests.o 
	gcc $(LDFLAGS) ma.o memory_tests.o -o libma.so

# Kompilowanie i tworzenie ma.o
ma.o: ma.c ma.h 
	gcc $(CFLAGS) -c ma.c

# Kompilowanie i tworzenie pliku memory_tests.o
memory_tests.o: memory_tests.c memory_tests.h 
	gcc $(CFLAGS) -c memory_tests.c

# Czyszczenie plików
clean:
	rm ma.o memory_tests.o libma.so

# Pseudocel
.PHONY: clean

