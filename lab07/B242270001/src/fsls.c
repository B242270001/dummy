#include "fs.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "хэрэглээ: %s disk.img /\n", argv[0]);
        return 1;
    }
    if (strcmp(argv[2], "/") != 0) {
        fprintf(stderr, "%s: зөвхөн / хавтас дэмжигдэнэ\n", argv[2]);
        return 1;
    }

    struct fs fs;
    if (fs_open(&fs, argv[1]) < 0)
        return 1;
    int r = dir_list(&fs);
    fs_close(&fs);
    return r < 0 ? 1 : 0;
}
