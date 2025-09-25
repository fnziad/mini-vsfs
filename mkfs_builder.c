// Build: gcc -O2 -std=c17 -Wall -Wextra mkfs_minivsfs.c -o mkfs_builder
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <errno.h>
#include <time.h>
#include <assert.h>

#define BS 4096u // block size
#define INODE_SIZE 128u
#define ROOT_INO 1u

uint64_t g_random_seed = 0; // This should be replaced by seed value from the CLI.

// below contains some basic structures you need for your project
// you are free to create more structures as you require

#pragma pack(push, 1)
typedef struct
{
    // CREATE YOUR SUPERBLOCK HERE
    // ADD ALL FIELDS AS PROVIDED BY THE SPECIFICATION
    uint32_t magic;               // 0x4D565346
    uint32_t version;             // 1
    uint32_t block_size;          // 4096
    uint64_t total_blocks;        // calculated from size_kib
    uint64_t inode_count;         // from CLI parameter
    uint64_t inode_bitmap_start;  // block 1
    uint64_t inode_bitmap_blocks; // 1
    uint64_t data_bitmap_start;   // block 2
    uint64_t data_bitmap_blocks;  // 1
    uint64_t inode_table_start;   // block 3
    uint64_t inode_table_blocks;  // calculated
    uint64_t data_region_start;   // calculated
    uint64_t data_region_blocks;  // calculated
    uint64_t root_inode;          // 1
    uint64_t mtime_epoch;         // build time
    uint32_t flags;               // 0

    // THIS FIELD SHOULD STAY AT THE END
    // ALL OTHER FIELDS SHOULD BE ABOVE THIS
    uint32_t checksum; // crc32(superblock[0..4091])
} superblock_t;
#pragma pack(pop)
_Static_assert(sizeof(superblock_t) == 116, "superblock must fit in one block");

#pragma pack(push, 1)
typedef struct
{
    // CREATE YOUR INODE HERE
    // IF CREATED CORRECTLY, THE STATIC_ASSERT ERROR SHOULD BE GONE
    uint16_t mode;        // file type and permissions
    uint16_t links;       // number of hard links
    uint32_t uid;         // user ID
    uint32_t gid;         // group ID
    uint64_t size_bytes;  // file size in bytes
    uint64_t atime;       // access time (Unix epoch)
    uint64_t mtime;       // modification time (Unix epoch)
    uint64_t ctime;       // change time (Unix epoch)
    uint32_t direct[12];  // direct block pointers
    uint32_t reserved_0;  // 0
    uint32_t reserved_1;  // 0
    uint32_t reserved_2;  // 0
    uint32_t proj_id;     // group ID (5)
    uint32_t uid16_gid16; // 0
    uint64_t xattr_ptr;   // 0

    // THIS FIELD SHOULD STAY AT THE END
    // ALL OTHER FIELDS SHOULD BE ABOVE THIS
    uint64_t inode_crc; // low 4 bytes store crc32 of bytes [0..119]; high 4 bytes 0

} inode_t;
#pragma pack(pop)
_Static_assert(sizeof(inode_t) == INODE_SIZE, "inode size mismatch");

#pragma pack(push, 1)
typedef struct
{
    // CREATE YOUR DIRECTORY ENTRY STRUCTURE HERE
    // IF CREATED CORRECTLY, THE STATIC_ASSERT ERROR SHOULD BE GONE
    uint32_t inode_no; // inode number (0 if free)
    uint8_t type;      // 1=file, 2=dir
    char name[58];     // filename (null-terminated)
    uint8_t checksum;  // XOR of bytes 0..62
} dirent64_t;
#pragma pack(pop)
_Static_assert(sizeof(dirent64_t) == 64, "dirent size mismatch");

// ==========================DO NOT CHANGE THIS PORTION=========================
// These functions are there for your help. You should refer to the specifications to see how you can use them.
// ====================================CRC32====================================
uint32_t CRC32_TAB[256];
void crc32_init(void)
{
    for (uint32_t i = 0; i < 256; i++)
    {
        uint32_t c = i;
        for (int j = 0; j < 8; j++)
            c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        CRC32_TAB[i] = c;
    }
}
uint32_t crc32(const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++)
        c = CRC32_TAB[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
// ====================================CRC32====================================

// WARNING: CALL THIS ONLY AFTER ALL OTHER SUPERBLOCK ELEMENTS HAVE BEEN FINALIZED
static uint32_t superblock_crc_finalize(superblock_t *sb)
{
    sb->checksum = 0;
    uint32_t s = crc32((void *)sb, BS - 4);
    sb->checksum = s;
    return s;
}

// WARNING: CALL THIS ONLY AFTER ALL OTHER SUPERBLOCK ELEMENTS HAVE BEEN FINALIZED
void inode_crc_finalize(inode_t *ino)
{
    uint8_t tmp[INODE_SIZE];
    memcpy(tmp, ino, INODE_SIZE);
    // zero crc area before computing
    memset(&tmp[120], 0, 8);
    uint32_t c = crc32(tmp, 120);
    ino->inode_crc = (uint64_t)c; // low 4 bytes carry the crc
}

// WARNING: CALL THIS ONLY AFTER ALL OTHER SUPERBLOCK ELEMENTS HAVE BEEN FINALIZED
void dirent_checksum_finalize(dirent64_t *de)
{
    const uint8_t *p = (const uint8_t *)de;
    uint8_t x = 0;
    for (int i = 0; i < 63; i++)
        x ^= p[i]; // covers ino(4) + type(1) + name(58)
    de->checksum = x;
}

int main(int argc, char *argv[])
{
    crc32_init();

    // Parse command line arguments
    char *image_name = NULL;
    uint32_t size_kib = 0;
    uint32_t inode_count = 0;

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--image") == 0)
        {
            if (i + 1 >= argc)
            {
                fprintf(stderr, "Error: --image requires a filename\n");
                return 1;
            }
            image_name = argv[++i];
        }
        else if (strcmp(argv[i], "--size-kib") == 0)
        {
            if (i + 1 >= argc)
            {
                fprintf(stderr, "Error: --size-kib requires a value\n");
                return 1;
            }
            char *endptr;
            size_kib = strtol(argv[++i], &endptr, 10);
            if (*endptr != '\0' || size_kib < 180 || size_kib > 4096 || size_kib % 4 != 0)
            {
                fprintf(stderr, "Error: size-kib must be a valid integer between 180 and 4096 and multiple of 4\n");
                return 1;
            }
        }
        else if (strcmp(argv[i], "--inodes") == 0)
        {
            if (i + 1 >= argc)
            {
                fprintf(stderr, "Error: --inodes requires a value\n");
                return 1;
            }
            char *endptr;
            inode_count = strtol(argv[++i], &endptr, 10);
            if (*endptr != '\0' || inode_count < 128 || inode_count > 512)
            {
                fprintf(stderr, "Error: inodes must be a valid integer between 128 and 512\n");
                return 1;
            }
        }
        else
        {
            fprintf(stderr, "Error: Unknown argument %s\n", argv[i]);
            return 1;
        }
    }

    if (!image_name || size_kib == 0 || inode_count == 0)
    {
        fprintf(stderr, "Error: Missing required arguments\n");
        fprintf(stderr, "Usage: %s --image <filename> --size-kib <180-4096> --inodes <128-512>\n", argv[0]);
        return 1;
    }

    // Calculate file system layout
    uint64_t total_blocks = size_kib * 1024 / BS;
    uint64_t inode_table_blocks = (inode_count * INODE_SIZE + BS - 1) / BS;
    uint64_t data_region_start = 3 + inode_table_blocks; // superblock(1) + bitmaps(2) + inode_table
    uint64_t data_region_blocks = total_blocks - data_region_start;

    if (data_region_blocks < 1)
    {
        fprintf(stderr, "Error: Insufficient blocks for root directory data\n");
        return 1;
    }

    // Check inode bitmap capacity
    if (inode_count > BS * 8)
    {
        fprintf(stderr, "Error: Inode count exceeds bitmap capacity\n");
        return 1;
    }

    // Create file system image
    FILE *fp = fopen(image_name, "wb");
    if (!fp)
    {
        fprintf(stderr, "Error: Cannot create image file %s\n", image_name);
        return 1;
    }

    // Initialize image with zeros
    uint8_t *image = calloc(total_blocks, BS);
    if (!image)
    {
        fprintf(stderr, "Error: Memory allocation failed\n");
        fclose(fp);
        return 1;
    }

    // Get current time for all timestamps
    time_t now = time(NULL);

    // Create superblock
    superblock_t *sb = (superblock_t *)image;
    sb->magic = 0x4D565346;
    sb->version = 1;
    sb->block_size = BS;
    sb->total_blocks = total_blocks;
    sb->inode_count = inode_count;
    sb->inode_bitmap_start = 1;
    sb->inode_bitmap_blocks = 1;
    sb->data_bitmap_start = 2;
    sb->data_bitmap_blocks = 1;
    sb->inode_table_start = 3;
    sb->inode_table_blocks = inode_table_blocks;
    sb->data_region_start = data_region_start;
    sb->data_region_blocks = data_region_blocks;
    sb->root_inode = 1;
    sb->mtime_epoch = now;
    sb->flags = 0;
    superblock_crc_finalize(sb);

    // Set up bitmaps
    uint8_t *inode_bitmap = image + BS;
    uint8_t *data_bitmap = image + 2 * BS;

    // Mark inode 1 (root) as used
    inode_bitmap[0] = 0x01; // bit 0 (inode 1) is set

    // Mark first data block as used (for root directory)
    data_bitmap[0] = 0x01; // bit 0 (first data block) is set

    // Create root directory inode
    inode_t *inode_table = (inode_t *)(image + 3 * BS);
    inode_t *root_inode = &inode_table[0]; // inode 1 is at index 0

    root_inode->mode = 0040000; // directory
    root_inode->links = 2;      // . and ..
    root_inode->uid = 0;
    root_inode->gid = 0;
    root_inode->size_bytes = 2 * sizeof(dirent64_t); // . and .. entries
    root_inode->atime = now;
    root_inode->mtime = now;
    root_inode->ctime = now;
    root_inode->direct[0] = data_region_start; // first data block
    for (int i = 1; i < 12; i++)
    {
        root_inode->direct[i] = 0;
    }
    root_inode->reserved_0 = 0;
    root_inode->reserved_1 = 0;
    root_inode->reserved_2 = 0;
    root_inode->proj_id = 5; // group ID
    root_inode->uid16_gid16 = 0;
    root_inode->xattr_ptr = 0;
    inode_crc_finalize(root_inode);

    // Create root directory entries (. and ..)
    dirent64_t *root_dir = (dirent64_t *)(image + data_region_start * BS);

    // . entry
    root_dir[0].inode_no = 1;
    root_dir[0].type = 2; // directory
    strcpy(root_dir[0].name, ".");
    memset(root_dir[0].name + strlen("."), 0, 58 - strlen("."));
    dirent_checksum_finalize(&root_dir[0]);

    // .. entry
    root_dir[1].inode_no = 1;
    root_dir[1].type = 2; // directory
    strcpy(root_dir[1].name, "..");
    memset(root_dir[1].name + strlen(".."), 0, 58 - strlen(".."));
    dirent_checksum_finalize(&root_dir[1]);

    // Write image to file
    if (fwrite(image, BS, total_blocks, fp) != total_blocks)
    {
        fprintf(stderr, "Error: Failed to write image file\n");
        free(image);
        fclose(fp);
        return 1;
    }

    free(image);
    fclose(fp);

    printf("File system created successfully: %s\n", image_name);
    printf("Size: %u KiB, Inodes: %u, Data blocks: %llu\n", size_kib, inode_count, data_region_blocks);

    return 0;
}
