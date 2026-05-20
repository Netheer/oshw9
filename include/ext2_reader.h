#ifndef EXT2_READER_H
#define EXT2_READER_H

#include <stdint.h>
#include "ext2.h"

struct ext2_fs {
    int fd;
    uint32_t block_size;
    uint32_t inode_size;
    struct ext2_super_block sb;
};

typedef int (*ext2_block_callback)(uint32_t block_number, void *arg);

int ext2_open(struct ext2_fs *fs, const char *path);
void ext2_close(struct ext2_fs *fs);

int ext2_read_block(struct ext2_fs *fs, uint32_t block_number, void *buf);
int ext2_read_group_desc(struct ext2_fs *fs, uint32_t group_number, struct ext2_group_desc *gd);
int ext2_read_inode(struct ext2_fs *fs, uint32_t inode_number, struct ext2_inode *inode);

int ext2_for_each_data_block(
    struct ext2_fs *fs,
    const struct ext2_inode *inode,
    ext2_block_callback callback,
    void *arg
);

const char *ext2_file_type(uint16_t mode);

#endif