CC=gcc
CFLAGS=-Iinclude -Wall -Wextra

all: ollama_path

ollama_path: src/main.c
	$(CC) $(CFLAGS) src/main.c src/cJSON.c -o ollama_path

clean:
	rm -f ollama_path
