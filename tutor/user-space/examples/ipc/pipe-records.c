#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int send_all(int fd, const char *data, size_t size)
{
    while (size > 0) {
        ssize_t n = write(fd, data, size);

        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return -1;
        }

        data += n;
        size -= (size_t)n;
    }

    return 0;
}

int main(int argc, char **argv)
{
    int channel[2];
    int status;
    int failed = 0;
    pid_t child;
    struct sigaction action = {0};

    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--broken") != 0)) {
        fprintf(stderr, "usage: %s [--broken]\n", argv[0]);
        return EXIT_FAILURE;
    }

    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGPIPE, &action, NULL) < 0 ||
        pipe2(channel, O_CLOEXEC) < 0) {
        perror("setup");
        return EXIT_FAILURE;
    }

    if (argc == 2) {
        close(channel[0]);
        errno = 0;
        failed = send_all(channel[1], "x", 1) != -1 || errno != EPIPE;
        close(channel[1]);
        if (!failed) {
            puts("EPIPE detected");
        }
        if (fflush(stdout) == EOF) {
            perror("stdout");
            failed = 1;
        }

        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    child = fork();
    if (child < 0) {
        perror("fork");
        close(channel[0]);
        close(channel[1]);
        return EXIT_FAILURE;
    }

    if (child == 0) {
        char buffer[3];
        char record[32];
        size_t used = 0;
        unsigned int records = 0;

        close(channel[1]);
        for (;;) {
            ssize_t n = read(channel[0], buffer, sizeof(buffer));

            if (n < 0 && errno == EINTR) {
                continue;
            }
            if (n < 0) {
                _exit(1);
            }
            if (n == 0) {
                break;
            }

            for (ssize_t i = 0; i < n; ++i) {
                if (buffer[i] == '\n') {
                    record[used] = '\0';
                    if ((records == 0 && strcmp(record, "temperature=21") != 0) ||
                        (records == 1 && strcmp(record, "temperature=22") != 0) ||
                        records > 1) {
                        _exit(1);
                    }
                    ++records;
                    used = 0;
                } else {
                    if (used == sizeof(record) - 1) {
                        _exit(1);
                    }
                    record[used++] = buffer[i];
                }
            }
        }
        close(channel[0]);
        _exit(used == 0 && records == 2 ? 0 : 1);
    }

    close(channel[0]);
    if (send_all(channel[1], "temperature=21\ntemperature=22\n", 30) < 0) {
        perror("write");
        failed = 1;
    }
    close(channel[1]);

    while (waitpid(child, &status, 0) < 0) {
        if (errno != EINTR) {
            perror("waitpid");
            return EXIT_FAILURE;
        }
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        failed = 1;
    }
    if (!failed) {
        puts("records=2 EOF detected");
    }

    if (fflush(stdout) == EOF) {
        perror("stdout");
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
