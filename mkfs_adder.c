#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <limits.h>

#define BS 4096u
#define INODE_SIZE 128u
#define ROOT_INO 1u
#define DIRECT_MAX 12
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
    char *input_image = NULL;
    char *output_image = NULL;
    char *file_to_add = NULL;

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--input") == 0)
        {
            if (i + 1 >= argc)
            {
                fprintf(stderr, "Error: --input requires a filename\n");
                return 1;
            }
            input_image = argv[++i];
        }
        else if (strcmp(argv[i], "--output") == 0)
        {
            if (i + 1 >= argc)
            {
                fprintf(stderr, "Error: --output requires a filename\n");
                return 1;
            }
            output_image = argv[++i];
        }
        else if (strcmp(argv[i], "--file") == 0)
        {
            if (i + 1 >= argc)
            {
                fprintf(stderr, "Error: --file requires a filename\n");
                return 1;
            }
            file_to_add = argv[++i];
        }
        else
        {
            fprintf(stderr, "Error: Unknown argument %s\n", argv[i]);
            return 1;
        }
    }

    if (!input_image || !output_image || !file_to_add)
    {
        fprintf(stderr, "Error: Missing required arguments\n");
        fprintf(stderr, "Usage: %s --input <input.img> --output <output.img> --file <filename>\n", argv[0]);
        return 1;
    }

    // Open input image
    FILE *fp = fopen(input_image, "rb");
    if (!fp)
    {
        fprintf(stderr, "Error: Cannot open input image %s\n", input_image);
        return 1;
    }

    // Read entire image into memory first
    fseek(fp, 0, SEEK_END);
    long image_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    uint8_t *image = malloc(image_size);
    if (!image)
    {
        fprintf(stderr, "Error: Memory allocation failed\n");
        fclose(fp);
        return 1;
    }

    if (fread(image, 1, image_size, fp) != image_size)
    {
        fprintf(stderr, "Error: Cannot read entire image\n");
        free(image);
        fclose(fp);
        return 1;
    }
    fclose(fp);

    // Get superblock from image
    superblock_t *sb = (superblock_t *)image;

    // Validate superblock
    if (sb->magic != 0x4D565346)
    {
        fprintf(stderr, "Error: Invalid file system magic number\n");
        free(image);
        return 1;
    }

    // Validate superblock checksum
    uint32_t stored_checksum = sb->checksum;
    sb->checksum = 0; // Temporarily set to 0 for calculation
    uint32_t calculated_checksum = crc32((void *)sb, BS - 4);

    if (stored_checksum != calculated_checksum)
    {
        fprintf(stderr, "Error: Superblock checksum mismatch. Input image is corrupt.\n");
        free(image);
        return 1;
    }

    // Restore the original checksum
    sb->checksum = stored_checksum;

    // Additional validation
    if (sb->block_size != BS || sb->total_blocks * BS != image_size)
    {
        fprintf(stderr, "Error: Invalid file system format\n");
        free(image);
        return 1;
    }

    // Open file to add
    FILE *file_fp = fopen(file_to_add, "rb");
    if (!file_fp)
    {
        fprintf(stderr, "Error: Cannot open file %s\n", file_to_add);
        free(image);
        return 1;
    }

    // Get file size
    fseek(file_fp, 0, SEEK_END);
    long file_size = ftell(file_fp);
    fseek(file_fp, 0, SEEK_SET);

    // Empty files are allowed
    uint8_t *file_content = NULL;

    // Handle empty files (0 bytes) specially to avoid malloc(0) issues
    if (file_size == 0)
    {
        file_content = NULL; // No content to allocate
        fclose(file_fp);
    }
    else
    {
        // Read file content for non-empty files
        file_content = malloc(file_size);
        if (!file_content)
        {
            fprintf(stderr, "Error: Memory allocation failed\n");
            fclose(file_fp);
            free(image);
            return 1;
        }

        if (fread(file_content, 1, file_size, file_fp) != file_size)
        {
            fprintf(stderr, "Error: Cannot read file content\n");
            fclose(file_fp);
            free(file_content);
            free(image);
            return 1;
        }
        fclose(file_fp);
    }

    // Get current time for all timestamps
    time_t now = time(NULL);

    // Calculate blocks needed for file
    uint32_t blocks_needed = (file_size + BS - 1) / BS;
    if (blocks_needed > 12)
    {
        fprintf(stderr, "Warning: File is too large to be accommodated with 12 direct blocks.\n");
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1; // Exit gracefully
    }

    // Find free inode
    uint8_t *inode_bitmap = image + sb->inode_bitmap_start * BS;
    uint32_t free_inode = 0;
    for (uint32_t i = 0; i < sb->inode_count; i++)
    {
        if (!((inode_bitmap[i / 8] >> (i % 8)) & 1))
        {
            free_inode = i + 1; // inode number is 1-based
            break;
        }
    }

    if (free_inode == 0)
    {
        fprintf(stderr, "Error: No free inodes available\n");
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1;
    }

    // Find free data blocks
    uint8_t *data_bitmap = image + sb->data_bitmap_start * BS;
    uint32_t *free_blocks = malloc(blocks_needed * sizeof(uint32_t));
    if (!free_blocks)
    {
        fprintf(stderr, "Error: Memory allocation failed\n");
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1;
    }

    uint32_t found_blocks = 0;
    for (uint32_t i = 0; i < sb->data_region_blocks && found_blocks < blocks_needed; i++)
    {
        uint32_t byte_idx = i / 8;
        uint32_t bit_idx = i % 8;
        if (!(data_bitmap[byte_idx] & (1 << bit_idx)))
        {
            free_blocks[found_blocks] = sb->data_region_start + i;
            found_blocks++;
        }
    }

    if (found_blocks < blocks_needed)
    {
        fprintf(stderr, "Error: Not enough free data blocks\n");
        free(free_blocks);
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1;
    }

    // Allocate inode and data blocks
    uint32_t inode_idx_0 = free_inode - 1;
    inode_bitmap[inode_idx_0 / 8] |= (1 << (inode_idx_0 % 8));

    for (uint32_t i = 0; i < blocks_needed; i++)
    {
        uint32_t block_num = free_blocks[i] - sb->data_region_start;
        uint32_t byte_idx = block_num / 8;
        uint32_t bit_idx = block_num % 8;
        data_bitmap[byte_idx] |= (1 << bit_idx);
    }

    // Create file inode
    inode_t *inode_table = (inode_t *)(image + sb->inode_table_start * BS);
    inode_t *file_inode = &inode_table[free_inode - 1]; // inode 1 is at index 0

    file_inode->mode = 0100000; // regular file
    file_inode->links = 1;
    file_inode->uid = 0;
    file_inode->gid = 0;
    file_inode->size_bytes = file_size;
    file_inode->atime = now;
    file_inode->mtime = now;
    file_inode->ctime = now;

    for (uint32_t i = 0; i < 12; i++)
    {
        if (i < blocks_needed)
        {
            file_inode->direct[i] = free_blocks[i];
        }
        else
        {
            file_inode->direct[i] = 0;
        }
    }

    file_inode->reserved_0 = 0;
    file_inode->reserved_1 = 0;
    file_inode->reserved_2 = 0;
    file_inode->proj_id = 5; // group ID
    file_inode->uid16_gid16 = 0;
    file_inode->xattr_ptr = 0;
    inode_crc_finalize(file_inode);

    // Write file content to data blocks
    for (uint32_t i = 0; i < blocks_needed; i++)
    {
        uint32_t block_offset = free_blocks[i] * BS;
        uint32_t bytes_to_write = (i == blocks_needed - 1) ? file_size - i * BS : BS;

        // Zero the entire block first
        memset(image + block_offset, 0, BS);
        // Then copy the actual data
        memcpy(image + block_offset, file_content + i * BS, bytes_to_write);
    }

    // Find basename of the file to add
    char *basename = strrchr(file_to_add, '/');
    if (basename == NULL)
    {
        basename = file_to_add; // No '/' in the path
    }
    else
    {
        basename++; // Move past the '/'
    }

    // Validate filename length
    if (strlen(basename) >= 58)
    {
        fprintf(stderr, "Error: Filename too long (max 57 characters)\n");
        free(free_blocks);
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1;
    }

    // Add directory entry to root directory
    inode_t *root_inode = &inode_table[0]; // inode 1

    // Check for duplicate filename across all allocated blocks
    for (uint32_t block_idx = 0; block_idx < 12; block_idx++)
    {
        if (root_inode->direct[block_idx] == 0)
            continue; // Skip unallocated blocks

        dirent64_t *dir_block = (dirent64_t *)(image + root_inode->direct[block_idx] * BS);
        for (uint32_t entry_idx = 0; entry_idx < BS / sizeof(dirent64_t); entry_idx++)
        {
            if (dir_block[entry_idx].inode_no != 0)
            {
                if (strcmp(dir_block[entry_idx].name, basename) == 0)
                {
                    fprintf(stderr, "Error: File '%s' already exists\n", basename);
                    free(free_blocks);
                    if (file_content != NULL)
                    {
                        free(file_content);
                    }
                    free(image);
                    return 1;
                }
            }
        }
    }

    // Calculate where the new entry should go based on current directory size
    uint32_t entry_index = root_inode->size_bytes / sizeof(dirent64_t);
    uint32_t block_slot = entry_index / (BS / sizeof(dirent64_t));
    uint32_t entry_offset = entry_index % (BS / sizeof(dirent64_t));

    // Check if we need more than 12 direct blocks
    if (block_slot >= 12)
    {
        fprintf(stderr, "Error: Root directory is full (cannot exceed 12 direct blocks)\n");
        free(free_blocks);
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1;
    }

    // Allocate new block for root directory if needed
    if (root_inode->direct[block_slot] == 0)
    {
        // Find a free data block for the new directory block
        uint32_t new_dir_block = 0;
        for (uint32_t i = 0; i < sb->data_region_blocks; i++)
        {
            uint32_t byte_idx = i / 8;
            uint32_t bit_idx = i % 8;
            if (!(data_bitmap[byte_idx] & (1 << bit_idx)))
            {
                new_dir_block = sb->data_region_start + i;
                // Mark the block as used
                data_bitmap[byte_idx] |= (1 << bit_idx);
                break;
            }
        }

        if (new_dir_block == 0)
        {
            fprintf(stderr, "Error: No free data blocks for root directory expansion\n");
            free(free_blocks);
            if (file_content != NULL)
            {
                free(file_content);
            }
            free(image);
            return 1;
        }

        // Assign the new block to the root directory
        root_inode->direct[block_slot] = new_dir_block;

        // Zero out the entire new block to initialize all directory entries as free
        memset(image + new_dir_block * BS, 0, BS);
    }

    // Get pointer to the correct directory block and entry
    dirent64_t *target_dir_block = (dirent64_t *)(image + root_inode->direct[block_slot] * BS);
    dirent64_t *new_entry = &target_dir_block[entry_offset];

    // Create directory entry
    new_entry->inode_no = free_inode;
    new_entry->type = 1; // file

    // FIRST, zero out the entire name field for clean data hygiene
    memset(new_entry->name, 0, sizeof(new_entry->name));
    // THEN, safely copy the basename
    strncpy(new_entry->name, basename, sizeof(new_entry->name) - 1);

    dirent_checksum_finalize(new_entry);          // Update root directory size and link count
    root_inode->links++;                          // Increment link count for new file
    root_inode->size_bytes += sizeof(dirent64_t); // Add one more directory entry
    root_inode->mtime = now;
    root_inode->ctime = now;
    inode_crc_finalize(root_inode);

    // Update superblock
    sb->mtime_epoch = now;
    superblock_crc_finalize(sb);

    // Write output image
    FILE *out_fp = fopen(output_image, "wb");
    if (!out_fp)
    {
        fprintf(stderr, "Error: Cannot create output image %s\n", output_image);
        free(free_blocks);
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1;
    }

    if (fwrite(image, 1, image_size, out_fp) != image_size)
    {
        fprintf(stderr, "Error: Failed to write output image\n");
        fclose(out_fp);
        free(free_blocks);
        if (file_content != NULL)
        {
            free(file_content);
        }
        free(image);
        return 1;
    }

    fclose(out_fp);
    free(free_blocks);
    if (file_content != NULL)
    {
        free(file_content);
    }
    free(image);

    printf("File %s added successfully to %s\n", file_to_add, output_image);

    return 0;
}
