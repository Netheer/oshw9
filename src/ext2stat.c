#define _DEFAULT_SOURCE

#include "ext2_reader.h"

#include <endian.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static uint16_t u16(uint16_t x) {
    return le16toh(x);
}

static uint32_t u32(uint32_t x) {
    return le32toh(x);
}


static void print_time_field(const char *name, uint32_t raw_time) {
    time_t t = (time_t)raw_time;
    struct tm tm_buf;
    char buf[64];

    if (raw_time == 0) {
        printf("%s: 0\n", name);
        return;
    }

    if (localtime_r(&t, &tm_buf) == NULL) {
        printf("%s: %u\n", name, raw_time);
        return;
    }

    if (strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S %z", &tm_buf) == 0) {
        printf("%s: %u\n", name, raw_time);
        return;
    }

    printf("%s: %s\n", name, buf);
}


static void print_inode_blocks(const struct ext2_inode *inode) {
    printf("blocks:\n");

    for (int i = 0; i < 12; ++i) {
        uint32_t block_number = u32(inode->i_block[i]);
        if (block_number != 0) {
            printf("  direct[%d]: %u\n", i, block_number);
        }
    }

    printf("  single indirect: %u\n", u32(inode->i_block[12]));
    printf("  double indirect: %u\n", u32(inode->i_block[13]));
    printf("  triple indirect: %u\n", u32(inode->i_block[14]));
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
        fprintf(stderr, "bad inode number: %s\n", argv[2]);
        return 1;
    }
    
    if (ext2_open(&fs, argv[1]) < 0) {
        return 1;
    }

    struct ext2_inode inode;
    if (ext2_read_inode(&fs, inode_number, &inode) < 0) {
        ext2_close(&fs);
        return 1;
    }

    uint16_t mode = u16(inode.i_mode);

    printf("inode: %u\n", inode_number);
    printf("type: %s\n", ext2_file_type(mode));
    printf("mode: 0%o\n", mode);
    printf("uid: %u\n", u16(inode.i_uid));
    printf("gid: %u\n", u16(inode.i_gid));
    printf("size: %u\n", u32(inode.i_size));
    printf("links count: %u\n", u16(inode.i_links_count));
    printf("blocks count: %u\n", u32(inode.i_blocks));
    printf("flags: 0x%08x\n", u32(inode.i_flags));

    print_time_field("atime", u32(inode.i_atime));
    print_time_field("ctime", u32(inode.i_ctime));
    print_time_field("mtime", u32(inode.i_mtime));
    print_time_field("dtime", u32(inode.i_dtime));

    printf("filesystem:\n");
    printf("  block size: %u\n", fs.block_size);
    printf("  inode size: %u\n", fs.inode_size);
    printf("  inodes per group: %u\n", u32(fs.sb.s_inodes_per_group));
    printf("  blocks per group: %u\n", u32(fs.sb.s_blocks_per_group));

    print_inode_blocks(&inode);

    ext2_close(&fs);


    return 0;
}