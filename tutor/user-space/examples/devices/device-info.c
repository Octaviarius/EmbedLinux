#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fputs("usage: device-info PATH\n", stderr);
        return EXIT_FAILURE;
    }

    int fd = open(argv[1], O_RDONLY | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);

    if (fd == -1) {
        perror("open");
        return EXIT_FAILURE;
    }

    struct stat information;
    int status = EXIT_SUCCESS;

    if (fstat(fd, &information) == -1) {
        perror("fstat");
        status = EXIT_FAILURE;
    } else if (!S_ISCHR(information.st_mode) && !S_ISBLK(information.st_mode)) {
        fputs("not a character or block device\n", stderr);
        status = EXIT_FAILURE;
    } else if (printf("type=%s major=%u minor=%u\n",
                      S_ISCHR(information.st_mode) ? "character" : "block",
                      (unsigned int)major(information.st_rdev),
                      (unsigned int)minor(information.st_rdev)) < 0 ||
               fflush(stdout) == EOF) {
        perror("stdout");
        status = EXIT_FAILURE;
    }

    if (close(fd) == -1) {
        perror("close");
        status = EXIT_FAILURE;
    }

    return status;
}
