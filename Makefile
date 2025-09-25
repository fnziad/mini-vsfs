# Mini-VSFS Makefile
# Author: Fahad Nadim Ziad
# Student ID: 24341216
# Course: CSE 321 - Operating Systems, Summer 2025

CC = gcc
CFLAGS = -O2 -std=c17 -Wall -Wextra -Wno-unused-parameter
TARGETS = mkfs_builder mkfs_adder

# Default target
all: $(TARGETS)

# Build file system creator
mkfs_builder: mkfs_builder.c
	$(CC) $(CFLAGS) -o $@ $<

# Build file adder utility
mkfs_adder: mkfs_adder.c
	$(CC) $(CFLAGS) -o $@ $<

# Clean build artifacts
clean:
	rm -f $(TARGETS) *.img

# Create test file system
test: mkfs_builder mkfs_adder
	@echo "Creating test file system..."
	./mkfs_builder --image test.img --size-kib 1024 --inodes 256
	@echo "Adding test files..."
	./mkfs_adder --input test.img --output test_with_file9.img --file file_9.txt
	./mkfs_adder --input test_with_file9.img --output test_with_file13.img --file file_13.txt
	@echo "Test file system created successfully!"

# Install targets (optional)
install: all
	cp $(TARGETS) /usr/local/bin/

# Show usage information
help:
	@echo "Mini-VSFS Build System"
	@echo "======================"
	@echo ""
	@echo "Available targets:"
	@echo "  all       - Build all executables"
	@echo "  clean     - Remove build artifacts"
	@echo "  test      - Create and populate test file system"
	@echo "  install   - Install executables to /usr/local/bin"
	@echo "  help      - Show this help message"
	@echo ""
	@echo "Individual targets:"
	@echo "  mkfs_builder - Build file system creator"
	@echo "  mkfs_adder   - Build file addition utility"
	@echo ""
	@echo "Usage Examples:"
	@echo "  make                    # Build all"
	@echo "  make test               # Run test scenario"
	@echo "  make clean              # Clean up"

.PHONY: all clean test install help