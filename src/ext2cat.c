#define _DEFAULT_SOURCE

#include "ext2_reader.h"

#include <endian.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static uint16_t u16(uint16_t x) {
    return le16toh(x);
}

static uint32_t u32(uint32_t x) {
    return le32toh(x);
}

struct cat_context {
    struct ext2_fs *fs;
    uint64_t remaining;
};

static int write_all(int fd, const void *buf, size_t size) {
    const char *p = buf;
    size_t done = 0;

    while (done < size) {
        ssize_t written = write(fd, p + done, size - done);

        if (written < 0) {
            return -1;
        }

        if (written == 0) {
            errno = EIO;
            return -1;
        }

        done += (size_t)written;
    }

    return 0;
}

static int cat_block_callback(uint32_t block_number, void *arg) {
    struct cat_context *context = arg;

    if (context->remaining == 0) {
        return 0;
    }

    void *buf = malloc(context->fs->block_size);
    if (buf == NULL) {
        perror("malloc");
        return -1;
    }

    if (ext2_read_block(context->fs, block_number, buf) < 0) {
        perror("read data block");
        free(buf);
        return -1;
    }

    size_t to_write = context->fs->block_size;

    if (context->remaining < to_write) {
        to_write = (size_t)context->remaining;
    }

    if (write_all(STDOUT_FILENO, buf, to_write) < 0) {
        perror("write");
        free(buf);
        return -1;
    }

    context->remaining -= to_write;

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
        fprintf(stderr, "usage: %s <ext2-image-or-block-device> <inode>\n", argv[0]);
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

    if ((mode & EXT2_S_IFMT) != EXT2_S_IFREG) {
        fprintf(stderr, "inode %u is not a regular file, type: %s\n",
            inode_number, ext2_file_type(mode));
        ext2_close(&fs);
        return 1;
    }

    struct cat_context context;
    context.fs = &fs;
    context.remaining = u32(inode.i_size);

    if (ext2_for_each_data_block(&fs, &inode, cat_block_callback, &context) < 0) {
        ext2_close(&fs);
        return 1;
    }

    ext2_close(&fs);
    return 0;
}