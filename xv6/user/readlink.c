#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(2, "Usage: readlink symlink\n");
        exit(1);
    }

    // Open with O_NOFOLLOW to open the symlink itself, not its target
    int fd = open(argv[1], O_RDONLY | O_NOFOLLOW);
    if (fd < 0) {
        fprintf(2, "readlink: cannot open %s\n", argv[1]);
        exit(1);
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        fprintf(2, "readlink: cannot stat %s\n", argv[1]);
        close(fd);
        exit(1);
    }

    // Enforce that the file is actually a symlink
    if (st.type != T_SYMLINK) {
        fprintf(2, "readlink: %s is not a symlink\n", argv[1]);
        close(fd);
        exit(1);
    }

    char buf[128];  // MAXPATH is 128
    int n = read(fd, buf, sizeof(buf) - 1);
    if (n < 0) {
        fprintf(2, "readlink: read failure\n");
        close(fd);
        exit(1);
    }
    buf[n] = '\0';

    printf("%s\n", buf);

    close(fd);
    exit(0);
}