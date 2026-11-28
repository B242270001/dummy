#!/usr/bin/env bash
# Даалгавар 1: loopback ext4. Гаралтыг data/task1_*.txt руу хадгална.
# Хэрэглээ:  bash tests/task1.sh            (mount хэсэгт sudo шаардлагатай)
set -euo pipefail
OUT=$(cd "$(dirname "$0")/.." && pwd)/data
WORK=${WORK:-$HOME/lab07_task1}
MNT=${MNT:-$HOME/mnt}
SUDO=${SUDO-sudo}
mkdir -p "$OUT" "$WORK" "$MNT"
cd "$WORK"

dd if=/dev/zero of=disk.img bs=1M count=256 2>&1 | tee "$OUT/task1_dd.txt"
mkfs.ext4 -F disk.img 2>&1 | tee "$OUT/task1_mkfs.txt"
dumpe2fs -h disk.img 2>/dev/null > "$OUT/task1_dumpe2fs.txt"

$SUDO mount -o loop disk.img "$MNT"
{
  echo '$ mount | grep "$MNT"'; mount | grep " $MNT "
  echo; echo '$ df -T "$MNT"'; df -T "$MNT"
  echo; echo '$ grep "$MNT" /proc/mounts'; grep " $MNT " /proc/mounts
  echo; echo '$ losetup -a'; $SUDO losetup -a | grep disk.img || true
} | tee "$OUT/task1_mount.txt"
$SUDO umount "$MNT"

# Superblock-ийн гол утгууд
awk -F: '
  /^Block size/        {bs=$2}
  /^Inode count/       {ic=$2}
  /^Free blocks/       {fb=$2}
  /^Block count/       {bc=$2}
  /^Blocks per group/  {bpg=$2}
  /^Inodes per group/  {ipg=$2}
  /^Inode size/        {isz=$2}
  END {
    gsub(/ /,"",bs); gsub(/ /,"",ic); gsub(/ /,"",fb); gsub(/ /,"",bc);
    gsub(/ /,"",bpg); gsub(/ /,"",ipg); gsub(/ /,"",isz);
    printf "block_size\t%s\ninode_count\t%s\nfree_blocks\t%s\nblock_count\t%s\nblocks_per_group\t%s\nblock_groups\t%d\ninodes_per_group\t%s\ninode_size\t%s\n",
      bs, ic, fb, bc, bpg, int((bc + bpg - 1) / bpg), ipg, isz
  }' "$OUT/task1_dumpe2fs.txt" | tee "$OUT/task1_summary.tsv"
