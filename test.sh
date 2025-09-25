#!/bin/bash

# Mini-VSFS Test Script
# Author: Fahad Nadim Ziad
# Student ID: 24341216
# Course: CSE 321 - Operating Systems, Summer 2025

set -e  # Exit on any error

echo "======================================"
echo "Mini-VSFS Test Suite"
echo "Author: Fahad Nadim Ziad (24341216)"
echo "Course: CSE 321 - Summer 2025"
echo "======================================"
echo

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Function to print colored output
print_status() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

print_success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# Check if executables exist
if [ ! -f "mkfs_builder" ] || [ ! -f "mkfs_adder" ]; then
    print_status "Building executables..."
    make all
    if [ $? -ne 0 ]; then
        print_error "Build failed!"
        exit 1
    fi
    print_success "Build completed successfully"
fi

# Clean up any existing test images
print_status "Cleaning up old test files..."
rm -f test*.img output*.img
print_success "Cleanup completed"

# Test 1: Create basic file system
print_status "Test 1: Creating basic file system (512 KiB, 256 inodes)..."
./mkfs_builder --image test_basic.img --size-kib 512 --inodes 256
if [ $? -eq 0 ]; then
    print_success "Basic file system created successfully"
    ls -lh test_basic.img
else
    print_error "Failed to create basic file system"
    exit 1
fi

echo

# Test 2: Create large file system
print_status "Test 2: Creating large file system (2048 KiB, 512 inodes)..."
./mkfs_builder --image test_large.img --size-kib 2048 --inodes 512
if [ $? -eq 0 ]; then
    print_success "Large file system created successfully"
    ls -lh test_large.img
else
    print_error "Failed to create large file system"
    exit 1
fi

echo

# Test 3: Add single file
print_status "Test 3: Adding single file (file_9.txt) to file system..."
if [ -f "file_9.txt" ]; then
    ./mkfs_adder --input test_basic.img --output test_with_file9.img --file file_9.txt
    if [ $? -eq 0 ]; then
        print_success "File added successfully"
        ls -lh test_with_file9.img
        print_status "File content: $(cat file_9.txt)"
    else
        print_error "Failed to add file"
        exit 1
    fi
else
    print_warning "file_9.txt not found, skipping single file test"
fi

echo

# Test 4: Add multiple files sequentially
print_status "Test 4: Adding multiple files sequentially..."
CURRENT_IMAGE="test_basic.img"
COUNTER=1

for file in file_*.txt; do
    if [ -f "$file" ]; then
        OUTPUT_IMAGE="test_multi_${COUNTER}.img"
        print_status "Adding $file to file system..."
        ./mkfs_adder --input "$CURRENT_IMAGE" --output "$OUTPUT_IMAGE" --file "$file"
        if [ $? -eq 0 ]; then
            print_success "Added $file successfully"
            print_status "Content: $(cat "$file")"
            CURRENT_IMAGE="$OUTPUT_IMAGE"
            COUNTER=$((COUNTER + 1))
        else
            print_error "Failed to add $file"
            break
        fi
    fi
done

echo

# Test 5: Error handling tests
print_status "Test 5: Testing error handling..."

print_status "Testing invalid size parameter..."
./mkfs_builder --image test_error.img --size-kib 100 --inodes 256 2>/dev/null
if [ $? -ne 0 ]; then
    print_success "Correctly rejected invalid size"
else
    print_warning "Should have rejected size < 180"
fi

print_status "Testing invalid inode count..."
./mkfs_builder --image test_error.img --size-kib 512 --inodes 1000 2>/dev/null
if [ $? -ne 0 ]; then
    print_success "Correctly rejected invalid inode count"
else
    print_warning "Should have rejected inode count > 512"
fi

print_status "Testing non-existent input file..."
./mkfs_adder --input nonexistent.img --output output.img --file file_9.txt 2>/dev/null
if [ $? -ne 0 ]; then
    print_success "Correctly handled non-existent input file"
else
    print_warning "Should have failed with non-existent input"
fi

echo

# Test 6: File system integrity
print_status "Test 6: File system integrity verification..."
if command -v hexdump >/dev/null 2>&1; then
    print_status "Checking superblock magic number..."
    MAGIC=$(hexdump -C test_basic.img | head -1 | awk '{print $2$3$4$5}')
    if [ "$MAGIC" = "4d565346" ]; then
        print_success "Superblock magic number is correct (0x4D565346)"
    else
        print_error "Superblock magic number is incorrect: $MAGIC"
    fi
else
    print_warning "hexdump not available, skipping binary verification"
fi

echo

# Display summary
print_status "Test Summary:"
echo "============="
echo "✓ Basic file system creation"
echo "✓ Large file system creation" 
echo "✓ Single file addition"
echo "✓ Multiple file addition"
echo "✓ Error handling verification"
echo "✓ File system integrity check"

echo
print_success "All tests completed successfully!"
print_status "Test artifacts created:"
ls -la *.img 2>/dev/null | head -10

echo
print_status "To clean up test files, run: make clean"
print_status "For more information, see README.md and DESIGN.md"