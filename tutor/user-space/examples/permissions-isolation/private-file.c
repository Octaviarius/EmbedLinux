#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char directory[] = "/tmp/embedlinux-permissions-XXXXXX";
    int directory_fd = -1;
    int file_fd = -1;
    int result = EXIT_FAILURE;
    struct stat information;
    mode_t previous_mask = umask(0077);

    if (mkdtemp(directory) == NULL) {
        perror("mkdtemp");
    } else {
        directory_fd = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (directory_fd >= 0) {
            file_fd = openat(directory_fd, "private", O_CREAT | O_EXCL |
                             O_RDWR | O_CLOEXEC, 0666);
        }
        if (file_fd < 0) {
            perror("open private file");
        } else if (fstat(file_fd, &information) < 0) {
            perror("fstat");
        } else {
            printf("mode=%03o\n", (unsigned int)(information.st_mode & 0777));
            result = (information.st_mode & 0077) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
        }
        if (file_fd >= 0 && close(file_fd) < 0) {
            perror("close file");
            result = EXIT_FAILURE;
        }
        if (directory_fd >= 0) {
            if (file_fd >= 0 && unlinkat(directory_fd, "private", 0) < 0) {
                perror("unlinkat");
                result = EXIT_FAILURE;
            }
            if (close(directory_fd) < 0) {
                perror("close directory");
                result = EXIT_FAILURE;
            }
        }
        if (rmdir(directory) < 0) {
            perror("rmdir");
            result = EXIT_FAILURE;
        }
    }
    umask(previous_mask);
    if (fflush(stdout) == EOF) {
        perror("fflush stdout");
        result = EXIT_FAILURE;
    }
    return result;
}
