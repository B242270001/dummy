#include "fs.h"

#include <stdio.h>
#include <stdlib.h>

static void rollback(struct fs *fs, uint32_t inum)
{
    struct inode ino;
    if (inode_read(fs, inum, &ino) == 0)
        inode_truncate(fs, &ino);
    inode_free(fs, inum);
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "хэрэглээ: %s disk.img host_file /name\n", argv[0]);
        return 1;
    }
    const char *name = path_to_name(argv[3]);
    if (name == NULL) {
        fprintf(stderr, "%s: буруу зам (жишээ нь /a, нэр %d тэмдэгтээс бага)\n",
                argv[3], NAME_LEN - 1);
        return 1;
    }

    FILE *in = fopen(argv[2], "rb");
    if (in == NULL) {
        perror(argv[2]);
        return 1;
    }
    uint8_t *data = malloc(MAX_FILE_SIZE + 1);
    if (data == NULL) {
        fclose(in);
        return 1;
    }
    size_t n = fread(data, 1, MAX_FILE_SIZE + 1, in);
    fclose(in);
    if (n > MAX_FILE_SIZE) {
        fprintf(stderr, "%s: файл хэт том (дээд хэмжээ %u байт)\n",
                argv[2], (unsigned)MAX_FILE_SIZE);
        free(data);
        return 1;
    }

    struct fs fs;
    if (fs_open(&fs, argv[1]) < 0) {
        free(data);
        return 1;
    }

    int status = 1;
    if (dir_lookup(&fs, name) != 0) {
        fprintf(stderr, "/%s: ийм нэртэй файл байна\n", name);
        goto out;
    }

    uint32_t inum = inode_alloc(&fs, T_FILE);
    if (inum == 0) {
        fprintf(stderr, "i-node дууссан\n");
        goto out;
    }

    struct inode ino;
    inode_read(&fs, inum, &ino);
    if (n > 0 && file_write(&fs, inum, &ino, 0, data, (uint32_t)n) != (ssize_t)n) {
        fprintf(stderr, "дискэнд зай хүрэлцсэнгүй\n");
        rollback(&fs, inum);
        goto out;
    }
    if (dir_add(&fs, name, inum) < 0) {
        fprintf(stderr, "/%s: хавтсанд нэмж чадсангүй\n", name);
        rollback(&fs, inum);
        goto out;
    }
    status = 0;

out:
    fs_close(&fs);
    free(data);
    return status;
}
