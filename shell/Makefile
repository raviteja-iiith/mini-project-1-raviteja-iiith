# Makefile for shell project (organized structure with src/ and include/)

# Compiler and flags
CC = gcc
CFLAGS = -std=c99 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -Wall -Wextra -Werror -Wno-unused-parameter -fno-asm -Iinclude

# Directories
SRCDIR = src
INCDIR = include
OBJDIR = obj

# Source files (in src/ directory)
SRCS = shell.c prompt.c parser.c builtins.c exec.c jobs.c history.c utils.c

# Object files (in obj/ directory)
OBJS = $(SRCS:%.c=$(OBJDIR)/%.o)

# Output executable
OUT = shell.out

# Default target
all: $(OBJDIR) $(OUT)

# Create object directory
$(OBJDIR):
	mkdir -p $(OBJDIR)

# Build the main executable
$(OUT): $(OBJS)
	$(CC) $(CFLAGS) -o $(OUT) $(OBJS)

# Build object files from source files
$(OBJDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

# Header dependencies (optional but good practice)
$(OBJDIR)/exec.o: $(SRCDIR)/exec.c $(INCDIR)/exec.h
$(OBJDIR)/history.o: $(SRCDIR)/history.c $(INCDIR)/history.h
$(OBJDIR)/jobs.o: $(SRCDIR)/jobs.c $(INCDIR)/jobs.h
$(OBJDIR)/parser.o: $(SRCDIR)/parser.c $(INCDIR)/parser.h
$(OBJDIR)/prompt.o: $(SRCDIR)/prompt.c $(INCDIR)/prompt.h
$(OBJDIR)/utils.o: $(SRCDIR)/utils.c $(INCDIR)/utils.h
$(OBJDIR)/shell.o: $(SRCDIR)/shell.c
$(OBJDIR)/builtins.o: $(SRCDIR)/builtins.c

# Clean build artifacts
clean:
	rm -rf $(OBJDIR) $(OUT)

# Rebuild everything
rebuild: clean all

# Run the shell
run: $(OUT)
	./$(OUT)

# Debug with gdb
debug: $(OUT)
	gdb ./$(OUT)

# Show help
help:
	@echo "Available targets:"
	@echo "  all      - Build the shell executable (default)"
	@echo "  clean    - Remove object files and executable"
	@echo "  rebuild  - Clean and build"
	@echo "  run      - Build and run the shell"
	@echo "  debug    - Build and run with gdb debugger"
	@echo "  help     - Show this help message"

# Declare phony targets
.PHONY: all clean rebuild run debug help