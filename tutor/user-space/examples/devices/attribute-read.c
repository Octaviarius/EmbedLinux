#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fputs("usage: attribute-read PATH\n", stderr);
        return EXIT_FAILURE;
    }

    int fd = open(argv[1], O_RDONLY | O_CLOEXEC | O_NOCTTY);

    if (fd == -1) {
        perror("open");
        return EXIT_FAILURE;
    }

    char value[4096];
    size_t used = 0;
    int status = EXIT_SUCCESS;

    while (used < sizeof(value)) {
        ssize_t count = read(fd, value + used, sizeof(value) - used);

        if (count > 0) {
            used += (size_t)count;
        } else if (count == 0) {
            break;
        } else if (errno != EINTR) {
            perror("read attribute");
            status = EXIT_FAILURE;
            break;
        }
    }

    if (status == EXIT_SUCCESS && used == sizeof(value)) {
        fputs("attribute exceeds supported length\n", stderr);
        status = EXIT_FAILURE;
    }

    if (close(fd) == -1) {
        perror("close");
        status = EXIT_FAILURE;
    }

    if (status == EXIT_SUCCESS &&
        (fwrite(value, 1, used, stdout) != used || fflush(stdout) == EOF)) {
        perror("stdout");
        status = EXIT_FAILURE;
    }

    return status;
}
