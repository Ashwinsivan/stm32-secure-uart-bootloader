CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2
ROOT := ../..
OUT := host_tests

SOURCES := flash_sim.c test_metadata.c test_security.c test_auth.c \
           test_image.c test_main.c $(ROOT)/Core/Src/sha256.c \
           $(ROOT)/Core/Src/secure_mem.c

.PHONY: test clean

test: $(OUT)
	./$(OUT)
	python3 test_hmac.py

$(OUT): $(SOURCES)
	$(CC) $(CFLAGS) -I. -I$(ROOT)/Core/Inc $(SOURCES) -o $@

clean:
	rm -f $(OUT)
