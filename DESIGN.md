# Mini-VSFS Design Documentation

## Project Information
**Course:** CSE 321 - Operating Systems (Summer 2025)  
**Student:** Fahad Nadim Ziad  
**ID:** 24341216  
**Email:** fahad.nadim.ziad@g.bracu.ac.bd  
**Institution:** BRAC University  

## Table of Contents
1. [System Architecture](#system-architecture)
2. [Data Structures](#data-structures)
3. [File System Layout](#file-system-layout)
4. [Implementation Details](#implementation-details)
5. [Algorithms](#algorithms)
6. [Error Handling](#error-handling)
7. [Testing Strategy](#testing-strategy)

## System Architecture

The Mini-VSFS is designed as a simple, educational file system that demonstrates core file system concepts including:

- **Block-based storage**: 4KB blocks for efficient I/O operations
- **Metadata management**: Superblock, inode table, and bitmaps
- **Data integrity**: CRC32 checksums for critical structures
- **Unix-style inodes**: Traditional inode-based file representation

### Design Principles
1. **Simplicity**: Easy to understand and implement
2. **Integrity**: Data corruption detection through checksums
3. **Efficiency**: Bitmap-based allocation for fast operations
4. **Compatibility**: Standard C implementation for portability

## Data Structures

### Superblock Structure (116 bytes)
```c
typedef struct {
    uint32_t magic;               // File system identifier (0x4D565346)
    uint32_t version;             // Version number (1)
    uint32_t block_size;          // Block size in bytes (4096)
    uint64_t total_blocks;        // Total number of blocks
    uint64_t inode_count;         // Number of inodes
    uint64_t inode_bitmap_start;  // Starting block of inode bitmap
    uint64_t inode_bitmap_blocks; // Number of inode bitmap blocks
    uint64_t data_bitmap_start;   // Starting block of data bitmap
    uint64_t data_bitmap_blocks;  // Number of data bitmap blocks
    uint64_t inode_table_start;   // Starting block of inode table
    uint64_t inode_table_blocks;  // Number of inode table blocks
    uint64_t data_region_start;   // Starting block of data region
    uint64_t data_region_blocks;  // Number of data region blocks
    uint64_t root_inode;          // Root directory inode number
    uint64_t mtime_epoch;         // File system creation/modification time
    uint32_t flags;               // File system flags
    uint32_t checksum;            // CRC32 checksum of superblock
} superblock_t;
```

### Inode Structure (128 bytes)
```c
typedef struct {
    uint16_t mode;        // File type and permissions
    uint16_t links;       // Number of hard links
    uint32_t uid;         // User ID
    uint32_t gid;         // Group ID
    uint64_t size_bytes;  // File size in bytes
    uint64_t atime;       // Access time (Unix epoch)
    uint64_t mtime;       // Modification time (Unix epoch)
    uint64_t ctime;       // Change time (Unix epoch)
    uint32_t direct[12];  // Direct block pointers
    uint32_t reserved_0;  // Reserved field
    uint32_t reserved_1;  // Reserved field
    uint32_t reserved_2;  // Reserved field
    uint32_t proj_id;     // Project ID
    uint32_t uid16_gid16; // Legacy UID/GID field
    uint64_t xattr_ptr;   // Extended attributes pointer
    uint64_t inode_crc;   // CRC32 checksum of inode
} inode_t;
```

### Directory Entry Structure (64 bytes)
```c
typedef struct {
    uint32_t inode_no; // Inode number (0 if free entry)
    uint8_t type;      // Entry type (1=file, 2=directory)
    char name[58];     // File/directory name (null-terminated)
    uint8_t checksum;  // XOR checksum of entry
} dirent64_t;
```

## File System Layout

```
+------------------+  Block 0
|   Superblock     |  (4096 bytes)
+------------------+  Block 1
|  Inode Bitmap    |  (4096 bytes, up to 32,768 inodes)
+------------------+  Block 2
|   Data Bitmap    |  (4096 bytes, up to 32,768 data blocks)
+------------------+  Block 3
|                  |
|   Inode Table    |  (Variable size, 32 inodes per block)
|                  |
+------------------+  Block 3 + inode_table_blocks
|                  |
|   Data Region    |  (File and directory data)
|                  |
+------------------+
```

### Block Allocation Strategy
- **Superblock**: Always at block 0
- **Inode Bitmap**: Always at block 1
- **Data Bitmap**: Always at block 2
- **Inode Table**: Starts at block 3, size calculated based on inode count
- **Data Region**: Remaining blocks for file and directory content

## Implementation Details

### File System Creation (`mkfs_builder`)

1. **Argument Parsing**: Validate command-line parameters
2. **Layout Calculation**: Determine block allocation for all regions
3. **Image Initialization**: Create and zero-initialize file system image
4. **Superblock Setup**: Populate superblock with metadata
5. **Bitmap Initialization**: Set up inode and data bitmaps
6. **Root Directory Creation**: Create root inode and directory entries
7. **Checksum Generation**: Apply CRC32 checksums for integrity

### File Addition (`mkfs_adder`)

1. **Image Validation**: Verify file system integrity
2. **Resource Allocation**: Find free inode and data blocks
3. **File Content Processing**: Read and validate input file
4. **Inode Creation**: Set up file inode with metadata
5. **Data Block Writing**: Store file content in allocated blocks
6. **Directory Update**: Add entry to root directory
7. **Metadata Update**: Update bitmaps and checksums

### Checksum Implementation

The file system uses CRC32 checksums for data integrity:

```c
// CRC32 table initialization
void crc32_init(void);

// CRC32 calculation
uint32_t crc32(const void *data, size_t n);

// Superblock checksum
uint32_t superblock_crc_finalize(superblock_t *sb);

// Inode checksum
void inode_crc_finalize(inode_t *ino);

// Directory entry checksum (XOR-based)
void dirent_checksum_finalize(dirent64_t *de);
```

## Algorithms

### Free Block Allocation Algorithm
```
FOR each bit in data bitmap:
    IF bit is 0 (free):
        SET bit to 1 (allocated)
        RETURN block number
END FOR
RETURN error (no free blocks)
```

### File Content Storage Algorithm
```
blocks_needed = (file_size + block_size - 1) / block_size
IF blocks_needed > 12:
    RETURN error (file too large)

allocated_blocks = []
FOR i = 0 to blocks_needed:
    block = allocate_data_block()
    allocated_blocks.append(block)

FOR i = 0 to blocks_needed:
    bytes_to_write = min(block_size, remaining_file_size)
    write_block(allocated_blocks[i], file_data + i * block_size, bytes_to_write)
```

### Directory Entry Management
```
entry_index = directory_size / sizeof(dirent64_t)
block_index = entry_index / entries_per_block
entry_offset = entry_index % entries_per_block

IF directory_block[block_index] not allocated:
    allocate_new_directory_block()

SET directory_entry[entry_offset] = new_entry
UPDATE directory_size += sizeof(dirent64_t)
```

## Error Handling

### Input Validation
- **Parameter Ranges**: Enforce size and inode count limits
- **File Existence**: Verify input files exist and are readable
- **Memory Allocation**: Check for malloc() failures
- **File I/O**: Validate read/write operations

### Corruption Detection
- **Magic Number Verification**: Ensure valid file system signature
- **Checksum Validation**: Verify CRC32 integrity for all structures
- **Bitmap Consistency**: Check allocation state consistency
- **Block Boundary Validation**: Ensure pointers are within valid ranges

### Error Recovery
- **Graceful Degradation**: Continue operation when possible
- **Resource Cleanup**: Free allocated memory on error
- **Detailed Error Messages**: Provide specific error information
- **Safe Defaults**: Use conservative values when uncertain

## Testing Strategy

### Unit Testing
- **Data Structure Integrity**: Verify size and alignment requirements
- **Checksum Validation**: Test CRC32 implementation correctness
- **Bitmap Operations**: Validate allocation and deallocation
- **Block I/O**: Test read/write operations

### Integration Testing
- **File System Creation**: Test various size and inode configurations
- **File Addition**: Add files of different sizes and types
- **Error Scenarios**: Test handling of invalid inputs and edge cases
- **Performance**: Measure creation and modification times

### Test Cases Included
1. **Small Files**: `file_9.txt`, `file_13.txt` (single block)
2. **Various Content**: Text files with different character patterns
3. **Empty Files**: Zero-byte file handling
4. **Large Files**: Multi-block file storage (up to 12 blocks)
5. **Duplicate Names**: Filename collision detection
6. **Full File System**: Resource exhaustion scenarios

## Performance Characteristics

### Time Complexity
- **File System Creation**: O(n) where n is number of blocks
- **File Addition**: O(1) for allocation, O(m) for content where m is file size
- **Free Space Search**: O(k) where k is number of bitmap bits

### Space Complexity
- **Metadata Overhead**: ~3 blocks + inode table size
- **File Storage Efficiency**: 100% for files fitting in allocated blocks
- **Directory Scalability**: 64 entries per block, expandable

## Limitations and Future Work

### Current Limitations
1. **No Subdirectories**: Only root directory supported
2. **Direct Blocks Only**: Maximum file size limited to 12 blocks (48KB)
3. **No File Deletion**: Files cannot be removed once added
4. **Single User**: No multi-user permission system
5. **No Journaling**: No crash recovery mechanism

### Potential Enhancements
1. **Indirect Blocks**: Support for larger files
2. **Directory Hierarchy**: Multiple directory levels
3. **File Operations**: Delete, rename, modify operations
4. **Access Control**: User/group permission enforcement
5. **Crash Recovery**: Journal-based consistency maintenance
6. **Compression**: Block-level data compression
7. **Encryption**: File content encryption support

---

This documentation provides a comprehensive overview of the Mini-VSFS implementation, suitable for academic review and future development work.