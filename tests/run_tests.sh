#!/usr/bin/env bash

set -e

IMG="ext2_test_$(date +%Y%m%d_%H%M%S).img"
MNT="test_mnt"

mkdir -p "$MNT"

if mountpoint -q "$MNT"; then
    echo "$MNT is already mounted"
    exit 1
fi

make

truncate -s 64M "$IMG"
mkfs.ext2 -q "$IMG"

sudo mount -t ext2 "$IMG" "$MNT"

echo "hello from ext2" | sudo tee "$MNT/hello.txt" > /dev/null
sudo dd if=/dev/urandom of="$MNT/direct.bin" bs=4096 count=8 status=none
sudo dd if=/dev/urandom of="$MNT/indirect.bin" bs=1024 count=100 status=none
sudo dd if=/dev/urandom of="$MNT/double.bin" bs=1M count=6 status=none
sudo touch "$MNT/empty.txt"

sudo mkdir "$MNT/dir1"
echo "inside dir1" | sudo tee "$MNT/dir1/nested.txt" > /dev/null

sync

HELLO_INO=$(stat -c '%i' "$MNT/hello.txt")
DIRECT_INO=$(stat -c '%i' "$MNT/direct.bin")
INDIRECT_INO=$(stat -c '%i' "$MNT/indirect.bin")
DOUBLE_INO=$(stat -c '%i' "$MNT/double.bin")
EMPTY_INO=$(stat -c '%i' "$MNT/empty.txt")
DIR1_INO=$(stat -c '%i' "$MNT/dir1")
NESTED_INO=$(stat -c '%i' "$MNT/dir1/nested.txt")

HELLO_HASH=$(sha512sum "$MNT/hello.txt" | awk '{print $1}')
DIRECT_HASH=$(sha512sum "$MNT/direct.bin" | awk '{print $1}')
INDIRECT_HASH=$(sha512sum "$MNT/indirect.bin" | awk '{print $1}')
DOUBLE_HASH=$(sha512sum "$MNT/double.bin" | awk '{print $1}')
EMPTY_HASH=$(sha512sum "$MNT/empty.txt" | awk '{print $1}')
NESTED_HASH=$(sha512sum "$MNT/dir1/nested.txt" | awk '{print $1}')

sudo umount "$MNT"

test "$(./ext2cat "$IMG" "$HELLO_INO" | sha512sum | awk '{print $1}')" = "$HELLO_HASH"
test "$(./ext2cat "$IMG" "$DIRECT_INO" | sha512sum | awk '{print $1}')" = "$DIRECT_HASH"
test "$(./ext2cat "$IMG" "$INDIRECT_INO" | sha512sum | awk '{print $1}')" = "$INDIRECT_HASH"
test "$(./ext2cat "$IMG" "$DOUBLE_INO" | sha512sum | awk '{print $1}')" = "$DOUBLE_HASH"
test "$(./ext2cat "$IMG" "$EMPTY_INO" | sha512sum | awk '{print $1}')" = "$EMPTY_HASH"
test "$(./ext2cat "$IMG" "$NESTED_INO" | sha512sum | awk '{print $1}')" = "$NESTED_HASH"

./ext2stat "$IMG" 2 | grep -q "type: directory"
./ext2stat "$IMG" "$HELLO_INO" | grep -q "type: regular file"

./ext2ls "$IMG" 2 | grep -q "$HELLO_INO file hello.txt"
./ext2ls "$IMG" 2 | grep -q "$DIRECT_INO file direct.bin"
./ext2ls "$IMG" 2 | grep -q "$INDIRECT_INO file indirect.bin"
./ext2ls "$IMG" 2 | grep -q "$DOUBLE_INO file double.bin"
./ext2ls "$IMG" 2 | grep -q "$EMPTY_INO file empty.txt"
./ext2ls "$IMG" 2 | grep -q "$DIR1_INO dir dir1"

./ext2ls "$IMG" "$DIR1_INO" | grep -q "$DIR1_INO dir ."
./ext2ls "$IMG" "$DIR1_INO" | grep -q "2 dir .."
./ext2ls "$IMG" "$DIR1_INO" | grep -q "$NESTED_INO file nested.txt"

if ./ext2cat "$IMG" 2 > /dev/null 2>&1; then
    echo "ext2cat accepted directory inode"
    exit 1
fi

if ./ext2ls "$IMG" "$HELLO_INO" > /dev/null 2>&1; then
    echo "ext2ls accepted regular file inode"
    exit 1
fi

echo "Image left at: $IMG"
echo "All tests passed"