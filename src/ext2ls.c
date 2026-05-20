#define _DEFAULT_SOURCE

#include "ext2_reader.h"

#include <endian.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t u16(uint16_t x) {
    return le16toh(x);
}

static uint32_t u32(uint32_t x) {
    return le32toh(x);
}

struct ls_context {
    struct ext2_fs *fs;
};

static const char *dir_entry_type_name(uint8_t file_type) {
    switch (file_type) {
        case EXT2_FT_REG_FILE:
            return "file";
        case EXT2_FT_DIR:
            return "dir";
        case EXT2_FT_CHRDEV:
            return "chrdev";
        case EXT2_FT_BLKDEV:
            return "blkdev";
        case EXT2_FT_FIFO:
            return "fifo";
        case EXT2_FT_SOCK:
            return "sock";
        case EXT2_FT_SYMLINK:
            return "symlink";
        case EXT2_FT_UNKNOWN:
        default:
            return "unknown";
    }
}

static int print_dir_block(uint32_t block_number, void *arg) {
    struct ls_context *context = arg;

    unsigned char *buf = malloc(context->fs->block_size);
    if (buf == NULL) {
        perror("malloc");
        return -1;
    }

    if (ext2_read_block(context->fs, block_number, buf) < 0) {
        perror("read directory block");
        free(buf);
        return -1;
    }

    uint32_t offset = 0;

    while (offset < context->fs->block_size) {
        struct ext2_dir_entry *de = (struct ext2_dir_entry *)(buf + offset);

        uint32_t inode_number = u32(de->inode);
        uint16_t rec_len = u16(de->rec_len);
        uint8_t name_len = de->name_len;

        if (rec_len == 0) {
            fprintf(stderr, "bad directory entry: rec_len is zero at block %u offset %u\n", block_number, offset);

            free(buf);
            return -1;
        }

        if (offset + rec_len > context->fs->block_size) {
            fprintf(stderr, "bad directory entry: rec_len goes past block at block %u offset %u\n", block_number, offset);
            
            free(buf);
            return -1;
        }

        if (name_len > rec_len) {
            fprintf(stderr, "bad directory entry: invalid name_len at block %u offset %u\n", block_number, offset);

            free(buf);
            return -1;
        }

        if (inode_number != 0) {
            printf("%u %s ", inode_number, dir_entry_type_name(de->file_type));
            fwrite(de->name, 1, name_len, stdout);
            putchar('\n');
        }

        offset += rec_len;
    }

    free(buf);
    return 0;
}

static int parse_inode_number(const char *s, uint32_t *out) {
    char *end = NULL;
    errno = 0;

    unsigned long value = strtoul(s, &end, 10);

    if (errno != 0 || end == s || *end != '\0' || value == 0 || value > UINT32_MAX) {
        return -1;
    }

    *out = (uint32_t)value;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <ext2-image-or-block-device> <directory-inode>\n", argv[0]);
        return 1;
    }

    uint32_t inode_number;
    if (parse_inode_number(argv[2], &inode_number) < 0) {
        fprintf(stderr, "bad inode number: %s\n", argv[2]);
        return 1;
    }
    
    struct ext2_fs fs;
    if (ext2_open(&fs, argv[1]) < 0) {
        return 1;
    }

    struct ext2_inode inode;
    if (ext2_read_inode(&fs, inode_number, &inode) < 0) {
        ext2_close(&fs);
        return 1;
    }

    uint16_t mode = u16(inode.i_mode);

    if ((mode & EXT2_S_IFMT) != EXT2_S_IFDIR) {
        fprintf(stderr, "inode %u is not a directory, type: %s\n",
                inode_number, ext2_file_type(mode));
        ext2_close(&fs);
        return 1;
    }

    struct ls_context context;
    context.fs = &fs;

    if (ext2_for_each_data_block(&fs, &inode, print_dir_block, &context) < 0) {
        ext2_close(&fs);
        return 1;
    }

    ext2_close(&fs);
    return 0;
}