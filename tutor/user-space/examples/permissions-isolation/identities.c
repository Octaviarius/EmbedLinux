#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    gid_t *groups = NULL;
    int count = getgroups(0, NULL);
    int result = EXIT_FAILURE;

    if (count < 0) {
        perror("getgroups");
        return result;
    }
    if (count > 0) {
        groups = calloc((size_t)count, sizeof(*groups));
        if (groups == NULL) {
            perror("calloc");
            return result;
        }
        count = getgroups(count, groups);
    }
    if (count >= 0) {
        printf("uid=%ju euid=%ju gid=%ju egid=%ju\n",
               (uintmax_t)getuid(), (uintmax_t)geteuid(),
               (uintmax_t)getgid(), (uintmax_t)getegid());
        for (int index = 0; index < count; ++index) {
            printf("group=%ju\n", (uintmax_t)groups[index]);
        }
        result = EXIT_SUCCESS;
    } else {
        perror("getgroups");
    }
    free(groups);
    if (fflush(stdout) == EOF) {
        perror("fflush stdout");
        result = EXIT_FAILURE;
    }
    return result;
}
