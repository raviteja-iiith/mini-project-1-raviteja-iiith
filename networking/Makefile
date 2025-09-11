CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -g
LDFLAGS = -lcrypto

# Check if we're on macOS and use Homebrew paths
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
    OPENSSL_PREFIX := $(shell brew --prefix openssl 2>/dev/null || echo "/usr/local/opt/openssl")
    CFLAGS += -I$(OPENSSL_PREFIX)/include
    LDFLAGS += -L$(OPENSSL_PREFIX)/lib
endif

SRCDIR = .
SOURCES = sham_utils.c
HEADERS = sham.h

# Targets
all: client server

client: $(SRCDIR)/client.c $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SRCDIR)/client.c $(SOURCES) $(LDFLAGS)

server: $(SRCDIR)/server.c $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SRCDIR)/server.c $(SOURCES) $(LDFLAGS)

clean:
	rm -f client server *.o *_log.txt received_file

test: all
	@echo "Testing file transfer without packet loss..."
	@echo "Hello, World! This is a test file." > test_input.txt
	@./server 8080 &
	@SERVER_PID=$$!; \
	sleep 1; \
	./client 127.0.0.1 8080 test_input.txt output.txt; \
	sleep 1; \
	kill $$SERVER_PID 2>/dev/null || true; \
	if cmp -s test_input.txt received_file; then \
		echo "✓ File transfer test passed"; \
	else \
		echo "✗ File transfer test failed"; \
	fi; \
	rm -f test_input.txt received_file

test-loss: all
	@echo "Testing file transfer with 10% packet loss..."
	@echo "Hello, World! This is a test file with packet loss simulation." > test_input_loss.txt
	@RUDP_LOG=1 ./server 8081 0.1 &
	@SERVER_PID=$$!; \
	sleep 1; \
	RUDP_LOG=1 ./client 127.0.0.1 8081 test_input_loss.txt output_loss.txt 0.1; \
	sleep 1; \
	kill $$SERVER_PID 2>/dev/null || true; \
	if cmp -s test_input_loss.txt received_file; then \
		echo "✓ File transfer with packet loss test passed"; \
		echo "Check server_log.txt and client_log.txt for detailed logs"; \
	else \
		echo "✗ File transfer with packet loss test failed"; \
	fi; \
	rm -f test_input_loss.txt received_file

.PHONY: all clean test test-loss