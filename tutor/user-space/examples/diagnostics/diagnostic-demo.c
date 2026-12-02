#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int read_directory(void)
{
    char byte;
    int descriptor = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    int result = EXIT_FAILURE;

    if (descriptor < 0) {
        perror("open directory");
    } else {
        ssize_t count = read(descriptor, &byte, sizeof(byte));
        int saved_errno = errno;

        if (count < 0) {
            fprintf(stderr, "operation=read-directory errno=%d message=%s\n",
                    saved_errno, strerror(saved_errno));
        } else {
            fprintf(stderr, "unexpected successful directory read\n");
        }
        if (close(descriptor) < 0) {
            perror("close directory");
        }
    }
    if (fflush(stdout) == EOF) {
        perror("fflush stdout");
        result = EXIT_FAILURE;
    }
    return result;
}

int main(int argc, char *argv[])
{
    int result = EXIT_SUCCESS;

    if (argc == 1) {
        puts("diagnostic demo: normal path");
    } else if (argc == 2 && strcmp(argv[1], "--error") == 0) {
        result = read_directory();
    } else {
        fprintf(stderr, "usage: %s [--error]\n", argv[0]);
        result = 2;
    }
    if (fflush(stdout) == EOF) {
        perror("fflush stdout");
        result = EXIT_FAILURE;
    }
    return result;
}
