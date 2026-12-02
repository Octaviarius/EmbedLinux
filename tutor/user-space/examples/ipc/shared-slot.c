#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

struct slot {
    sem_t ready;
    unsigned int value;
};

int main(int argc, char **argv)
{
    char name[64];
    int fd;
    int status;
    int failed = 0;
    pid_t child;
    struct slot *shared;

    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--exclusive") != 0)) {
        fprintf(stderr, "usage: %s [--exclusive]\n", argv[0]);
        return EXIT_FAILURE;
    }

    snprintf(name, sizeof(name), "/embedlinux-slot-%ld", (long)getpid());
    fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0) {
        perror("shm_open");
        return EXIT_FAILURE;
    }

    if (argc == 2) {
        int second = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0600);
        int saved = errno;

        if (second >= 0) {
            close(second);
        }
        close(fd);
        if (shm_unlink(name) < 0) {
            perror("shm_unlink");
            return EXIT_FAILURE;
        }
        if (second < 0 && saved == EEXIST) {
            if (puts("EEXIST detected") == EOF || fflush(stdout) == EOF) {
                perror("stdout");
                return EXIT_FAILURE;
            }
            return EXIT_SUCCESS;
        }
        return EXIT_FAILURE;
    }

    if (ftruncate(fd, (off_t)sizeof(*shared)) < 0) {
        perror("ftruncate");
        close(fd);
        shm_unlink(name);
        return EXIT_FAILURE;
    }
    shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE,
                  MAP_SHARED, fd, 0);
    close(fd);
    if (shared == MAP_FAILED) {
        perror("mmap");
        shm_unlink(name);
        return EXIT_FAILURE;
    }

    /* Only this creator initializes the semaphore, before fork. */
    if (sem_init(&shared->ready, 1, 0) < 0) {
        perror("sem_init");
        munmap(shared, sizeof(*shared));
        shm_unlink(name);
        return EXIT_FAILURE;
    }
    if (shm_unlink(name) < 0) {
        perror("shm_unlink");
        sem_destroy(&shared->ready);
        munmap(shared, sizeof(*shared));
        return EXIT_FAILURE;
    }

    child = fork();
    if (child < 0) {
        perror("fork");
        sem_destroy(&shared->ready);
        munmap(shared, sizeof(*shared));
        return EXIT_FAILURE;
    }
    if (child == 0) {
        while (sem_wait(&shared->ready) < 0) {
            if (errno != EINTR) {
                _exit(1);
            }
        }
        status = shared->value == 42 ? 0 : 1;
        munmap(shared, sizeof(*shared));
        _exit(status);
    }

    shared->value = 42;
    if (sem_post(&shared->ready) < 0) {
        /* Unexpected synchronization failure: do not leave a waiter behind. */
        perror("sem_post");
        kill(child, SIGKILL);
        failed = 1;
    }
    while (waitpid(child, &status, 0) < 0) {
        if (errno != EINTR) {
            perror("waitpid");
            return EXIT_FAILURE;
        }
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        failed = 1;
    }
    if (sem_destroy(&shared->ready) < 0 ||
        munmap(shared, sizeof(*shared)) < 0) {
        perror("cleanup");
        failed = 1;
    }
    if (!failed) {
        puts("shared value=42");
    }

    if (fflush(stdout) == EOF) {
        perror("stdout");
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
