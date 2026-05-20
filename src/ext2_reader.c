#define _DEFAULT_SOURCE

#include "ext2_reader.h"

#include <stdlib.h>
#include <endian.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static uint16_t u16(uint16_t x) {
    return le16toh(x);
}

static uint32_t u32(uint32_t x) {
    return le32toh(x);
}

static int read_exact(int fd, void *buf, size_t size, off_t offset) {
    char *p = buf;
    size_t done = 0;

    while (done < size) {
        ssize_t got = pread(fd, p + done, size - done, offset + (off_t)done);
        if (got < 0) {
            return -1;
        }

        if (got == 0) {
            errno = EIO;
            return -1;
        }
        done += (size_t)got;
    }

    return 0;
}

int ext2_open(struct ext2_fs *fs, const char *path) {
    memset(fs, 0, sizeof(*fs));
    fs->fd = -1;

    fs->fd = open(path, O_RDONLY);
    if (fs->fd < 0) {
        perror("open");
        return -1;
    }

    if (read_exact(fs->fd, &fs->sb, sizeof(fs->sb), EXT2_SUPERBLOCK_OFFSET) < 0) {
        perror("read superblock");
        close(fs->fd);
        fs->fd = -1;
        return -1;
    }

    if (u16(fs->sb.s_magic) != EXT2_SUPER_MAGIC) {
        fprintf(stderr, "not an ext2 filesystem: bad magic 0x%04x\n", u16(fs->sb.s_magic));
        close(fs->fd);
        fs->fd = -1;
        return -1;
    }

    fs->block_size = 1024U << u32(fs->sb.s_log_block_size);

    if (u16(fs->sb.s_inode_size) != 0) {
        fs->inode_size = u16(fs->sb.s_inode_size);
    } else {
        fs->inode_size = 128;
    }

    return 0;
}

void ext2_close(struct ext2_fs *fs) {
    if (fs->fd >= 0) {
        close(fs->fd);
        fs->fd = -1;
    }
}

int ext2_read_block(struct ext2_fs *fs, uint32_t block_number, void *buf) {
    off_t offset = (off_t)block_number * (off_t)fs->block_size;
    return read_exact(fs->fd, buf, fs->block_size, offset);
}

int ext2_read_group_desc(struct ext2_fs *fs, uint32_t group_number, struct ext2_group_desc *gd) {
    off_t gd_table_offset;

    if (fs->block_size == 1024) {
        gd_table_offset = 2 * 1024;
    } else {
        gd_table_offset = fs->block_size;
    }

    off_t offset = gd_table_offset + (off_t)group_number * (off_t)sizeof(struct ext2_group_desc);

    if (read_exact(fs->fd, gd, sizeof(*gd), offset) < 0) {
        perror("read group descriptor");
        return -1;
    }

    return 0;
}

int ext2_read_inode(struct ext2_fs *fs, uint32_t inode_number, struct ext2_inode *inode) {
    if (inode_number == 0) {
        fprintf(stderr, "bad inode number: 0\n");
        return -1;
    }

    uint32_t inodes_per_group = u32(fs->sb.s_inodes_per_group);
    uint32_t group_number = (inode_number - 1) / inodes_per_group;
    uint32_t index_in_group = (inode_number - 1) % inodes_per_group;

    struct ext2_group_desc gd;
    if (ext2_read_group_desc(fs, group_number, &gd) < 0) {
        return -1;
    }

    uint32_t inode_table_block = u32(gd.bg_inode_table);

    off_t inode_table_offset = (off_t)inode_table_block * (off_t)fs->block_size;
    off_t inode_offset = inode_table_offset + (off_t)index_in_group * (off_t)fs->inode_size;

    if (read_exact(fs->fd, inode, sizeof(*inode), inode_offset) < 0) {
        perror("read inode");
        return -1;
    }

    return 0;
}

const char *ext2_file_type(uint16_t mode) {
    switch (mode & EXT2_S_IFMT) {
        case EXT2_S_IFREG:
            return "regular file";
        case EXT2_S_IFDIR:
            return "directory";
        case EXT2_S_IFLNK:
            return "symbolic link";
        case EXT2_S_IFCHR:
            return "character device";
        case EXT2_S_IFBLK:
            return "block device";
        case EXT2_S_IFIFO:
            return "fifo";
        case EXT2_S_IFSOCK:
            return "socket";
        default:
            return "unknown";
    }
}

static int foreach_block_in_indirect(
    struct ext2_fs *fs,
    uint32_t indirect_block_number,
    uint32_t depth,
    ext2_block_callback callback,
    void *arg
) {
    if (indirect_block_number == 0)
        return 0;

    uint32_t pointers_per_block = fs->block_size / sizeof(uint32_t);

    uint32_t *buf = malloc(fs->block_size);
    if (buf == NULL) {
        perror("malloc");
        return -1;
    }

    if (ext2_read_block(fs, indirect_block_number, buf) < 0) {
        perror("read indirect block");
        free(buf);
        return -1;
    }

    for (uint32_t i = 0; i < pointers_per_block; ++i) {
        uint32_t block_number = le32toh(buf[i]);

        if (block_number == 0) {
            continue;
        }

        if (depth == 1) {
            if (callback(block_number, arg) < 0) {
                free(buf);
                return -1;
            }
        } else {
            if (foreach_block_in_indirect(fs, block_number, depth - 1, callback, arg) < 0) {
                free(buf);
                return -1;
            }
        }
    }

    free(buf);
    return 0;
}

int ext2_for_each_data_block(
    struct ext2_fs *fs,
    const struct ext2_inode *inode,
    ext2_block_callback callback,
    void *arg
) {
    for (int i = 0; i < 12; ++i) {
        uint32_t block_number = le32toh(inode->i_block[i]);

        if (block_number == 0) {
            continue;
        }

        if (callback(block_number, arg) < 0) {
            return -1;
        }
    }

    if (foreach_block_in_indirect(fs, le32toh(inode->i_block[12]), 1, callback, arg) < 0) {
        return -1;
    }

    if (foreach_block_in_indirect(fs, le32toh(inode->i_block[13]), 2, callback, arg) < 0) {
        return -1;
    }

    if (foreach_block_in_indirect(fs, le32toh(inode->i_block[14]), 3, callback, arg) < 0) {
        return -1;
    }

    return 0;
}