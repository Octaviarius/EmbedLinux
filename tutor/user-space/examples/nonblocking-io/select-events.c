#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/select.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

static void fail(const char *operation)
{
    perror(operation);
    exit(EXIT_FAILURE);
}

static int read_event(int fd, void *record, size_t length)
{
    ssize_t count;

    do {
        count = read(fd, record, length);
    } while (count == -1 && errno == EINTR);

    if (count == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        return 0;
    }
    if (count == -1) {
        fail("read event");
    }
    if (count != (ssize_t)length) {
        fputs("unexpected event record size\n", stderr);
        exit(EXIT_FAILURE);
    }

    return 1;
}

int main(void)
{
    sigset_t mask;
    sigset_t previous;
    struct itimerspec period = {
        .it_interval = {.tv_sec = 1},
        .it_value = {.tv_sec = 1}
    };

    if (fcntl(STDIN_FILENO, F_GETFD) == -1) {
        fail("stdin");
    }
    if (sigemptyset(&mask) == -1 || sigaddset(&mask, SIGINT) == -1 ||
        sigaddset(&mask, SIGTERM) == -1 ||
        sigprocmask(SIG_BLOCK, &mask, &previous) == -1) {
        fail("block signals");
    }

    int signal_fd = signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK);

    if (signal_fd == -1) {
        fail("signalfd");
    }

    int timer_fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);

    if (timer_fd == -1) {
        fail("timerfd_create");
    }
    if (signal_fd >= FD_SETSIZE || timer_fd >= FD_SETSIZE) {
        fputs("descriptor exceeds FD_SETSIZE\n", stderr);
        return EXIT_FAILURE;
    }
    if (timerfd_settime(timer_fd, 0, &period, NULL) == -1) {
        fail("timerfd_settime");
    }

    fd_set watched;
    int max_fd = signal_fd > timer_fd ? signal_fd : timer_fd;
    uint64_t ticks = 0;
    int stopped = 0;

    FD_ZERO(&watched);
    FD_SET(STDIN_FILENO, &watched);
    FD_SET(signal_fd, &watched);
    FD_SET(timer_fd, &watched);

    if (puts("ready: stdin, timer, SIGINT/SIGTERM") == EOF || fflush(stdout) == EOF) {
        fail("stdout");
    }

    while (!stopped) {
        fd_set readable = watched;
        int ready = select(max_fd + 1, &readable, NULL, NULL, NULL);

        if (ready == -1 && errno == EINTR) {
            continue;
        }
        if (ready == -1) {
            fail("select");
        }

        if (FD_ISSET(signal_fd, &readable)) {
            struct signalfd_siginfo event;

            if (read_event(signal_fd, &event, sizeof(event))) {
                if (printf("stop signal=%" PRIu32 "\n", event.ssi_signo) < 0) {
                    fail("stdout");
                }
                stopped = 1;
            }
        }

        if (!stopped && FD_ISSET(STDIN_FILENO, &readable)) {
            char data[128];
            ssize_t count = read(STDIN_FILENO, data, sizeof(data));

            if (count == 0) {
                FD_CLR(STDIN_FILENO, &watched);
                if (puts("stdin: eof, removed from watched set") == EOF) {
                    fail("stdout");
                }
            } else if (count > 0) {
                if (fputs("stdin: ", stdout) == EOF ||
                    fwrite(data, 1, (size_t)count, stdout) != (size_t)count ||
                    (data[count - 1] != '\n' && putchar('\n') == EOF)) {
                    fail("stdout");
                }
            } else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
                fail("read stdin");
            }
        }

        if (!stopped && FD_ISSET(timer_fd, &readable)) {
            uint64_t expirations;

            if (read_event(timer_fd, &expirations, sizeof(expirations))) {
                ticks += expirations;
                if (printf("timer: expirations=%" PRIu64 " total=%" PRIu64 "\n",
                           expirations, ticks) < 0) {
                    fail("stdout");
                }
                if (ticks >= 3) {
                    if (puts("stop: three timer periods") == EOF) {
                        fail("stdout");
                    }
                    stopped = 1;
                }
            }
        }

        if (fflush(stdout) == EOF) {
            fail("stdout");
        }
    }

    if (close(timer_fd) == -1) {
        fail("close timer");
    }
    if (close(signal_fd) == -1) {
        fail("close signals");
    }
    if (sigprocmask(SIG_SETMASK, &previous, NULL) == -1) {
        fail("restore signal mask");
    }

    return EXIT_SUCCESS;
}
