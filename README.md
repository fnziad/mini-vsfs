# Mini-VSFS (Very Simple File System)

**Author:** Fahad Nadim Ziad  
**Student ID:** 24341216  
**Email:** fahad.nadim.ziad@g.bracu.ac.bd  
**Course:** CSE 321 - Operating Systems  
**Session:** Summer 2025  
**Institution:** BRAC University  

## Project Overview

This project implements a **Mini Very Simple File System (Mini-VSFS)**, a simplified file system designed for educational purposes. The project consists of two main components:

1. **mkfs_builder** - A file system creator that initializes a Mini-VSFS image
2. **mkfs_adder** - A utility to add files to an existing Mini-VSFS image

## Features

- **Custom File System Implementation**: Built from scratch with proper data structures
- **Superblock Management**: Complete metadata storage with CRC32 checksums
- **Inode System**: Traditional Unix-style inode implementation with 128-byte inodes
- **Directory Structure**: Support for hierarchical directory organization
- **Bitmap Management**: Efficient allocation tracking for both inodes and data blocks
- **Data Integrity**: CRC32 checksums for superblock, inodes, and directory entries
- **Direct Block Addressing**: Support for up to 12 direct block pointers per file

## Technical Specifications

### File System Layout
```
Block 0: Superblock (4096 bytes)
Block 1: Inode Bitmap (4096 bytes)
Block 2: Data Bitmap (4096 bytes)
Block 3+: Inode Table (variable size)
Data Region: File and directory data blocks
```

### Key Data Structures

#### Superblock (116 bytes)
- Magic number: `0x4D565346` ("MVSF")
- Version: 1
- Block size: 4096 bytes
- Total blocks, inode count, and region layout information
- CRC32 checksum for integrity

#### Inode (128 bytes)
- File type and permissions
- User/group IDs
- File size and timestamps (atime, mtime, ctime)
- 12 direct block pointers
- CRC32 checksum

#### Directory Entry (64 bytes)
- Inode number
- File type (1=file, 2=directory)
- Filename (up to 57 characters)
- XOR checksum

## Build Instructions

### Prerequisites
- GCC compiler
- Unix-like operating system (Linux, macOS, etc.)

### Compilation
```bash
# Build the file system creator
gcc -O2 -std=c17 -Wall -Wextra mkfs_builder.c -o mkfs_builder

# Build the file adder utility
gcc -O2 -std=c17 -Wall -Wextra mkfs_adder.c -o mkfs_adder
```

## Usage

### Creating a File System Image

```bash
./mkfs_builder --image <filename> --size-kib <size> --inodes <count>
```

**Parameters:**
- `--image`: Output file system image name
- `--size-kib`: Size in KiB (180-4096, must be multiple of 4)
- `--inodes`: Number of inodes (128-512)

**Example:**
```bash
./mkfs_builder --image myfs.img --size-kib 1024 --inodes 256
```

### Adding Files to the File System

```bash
./mkfs_adder --input <input_image> --output <output_image> --file <filename>
```

**Parameters:**
- `--input`: Input file system image
- `--output`: Output file system image
- `--file`: File to add to the file system

**Example:**
```bash
./mkfs_adder --input myfs.img --output myfs_with_file.img --file document.txt
```

## Project Structure

```
MINI_VSFS/
├── README.md                 # This documentation
├── mkfs_builder.c           # File system creator source code
├── mkfs_adder.c             # File addition utility source code
├── file_9.txt               # Test file 1
├── file_13.txt              # Test file 2
├── file_20.txt              # Test file 3
├── file_34.txt              # Test file 4
└── [PDF Documentation]      # Course project specifications
```

## Implementation Details

### File System Creation Process
1. Parse command-line arguments and validate parameters
2. Calculate file system layout (blocks allocation)
3. Initialize superblock with metadata
4. Set up inode and data bitmaps
5. Create root directory inode and entries ("." and "..")
6. Apply CRC32 checksums for data integrity

### File Addition Process
1. Validate input file system image
2. Verify superblock integrity via CRC32
3. Find free inode and data blocks
4. Create new inode for the file
5. Copy file content to allocated data blocks
6. Add directory entry to root directory
7. Update bitmaps and checksums

### Error Handling
- Comprehensive input validation
- File system corruption detection
- Proper error messages for debugging
- Graceful handling of edge cases (empty files, full file system, etc.)

## Key Features Implemented

- ✅ **Complete File System Structure**: Proper superblock, inode table, and data regions
- ✅ **Bitmap Management**: Efficient tracking of allocated inodes and data blocks
- ✅ **Data Integrity**: CRC32 checksums for critical data structures
- ✅ **Directory Operations**: Root directory with proper "." and ".." entries
- ✅ **File Operations**: Add files with proper metadata and content storage
- ✅ **Error Recovery**: Robust error handling and validation
- ✅ **Memory Safety**: Careful memory allocation and deallocation

## Testing

The project includes several test files with various content types to verify file system functionality:

- `file_9.txt`: Sample text content
- `file_13.txt`: Animal names test data
- `file_20.txt`: Mixed content validation
- `file_34.txt`: Additional test scenarios

## Academic Context

This project was developed as part of the CSE 321 Operating Systems course at BRAC University during Summer 2025. It demonstrates understanding of:

- File system design principles
- Low-level data structure implementation
- Memory management in C
- Data integrity and error handling
- Unix-style file system concepts

## Future Enhancements

Potential improvements for this file system implementation:
- Indirect block addressing for larger files
- Subdirectory support beyond root
- File deletion and modification operations
- Advanced permission systems
- Journal-based crash recovery

## License

This project is developed for educational purposes as part of coursework at BRAC University.

---

**Contact Information:**  
Fahad Nadim Ziad  
Student ID: 24341216  
Email: fahad.nadim.ziad@g.bracu.ac.bd  
BRAC University, CSE 321 - Summer 2025