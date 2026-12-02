#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <inttypes.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

int main(void)
{
    sigset_t signals;
    sigset_t previous;
    struct itimerspec setting = {
        .it_interval = {.tv_nsec = 100000000L},
        .it_value = {.tv_nsec = 100000000L}
    };
    int status = EXIT_SUCCESS;
    int stop = 0;

    if (sigemptyset(&signals) == -1 ||
        sigaddset(&signals, SIGINT) == -1 ||
        sigaddset(&signals, SIGTERM) == -1 ||
        sigprocmask(SIG_BLOCK, &signals, &previous) == -1) {
        perror("block signals");
        return EXIT_FAILURE;
    }

    int signal_fd = signalfd(-1, &signals, SFD_CLOEXEC | SFD_NONBLOCK);
    int timer_fd = timerfd_create(CLOCK_MONOTONIC,
                                  TFD_CLOEXEC | TFD_NONBLOCK);

    if (signal_fd == -1 || timer_fd == -1) {
        perror("create event descriptors");
        status = EXIT_FAILURE;
    } else if (timerfd_settime(timer_fd, 0, &setting, NULL) == -1) {
        perror("timerfd_settime");
        status = EXIT_FAILURE;
    }

    struct pollfd sources[2] = {
        {.fd = signal_fd, .events = POLLIN},
        {.fd = timer_fd, .events = POLLIN}
    };

    if (status == EXIT_SUCCESS &&
        (puts("ready") == EOF || fflush(stdout) == EOF)) {
        perror("stdout");
        status = EXIT_FAILURE;
    }

    while (status == EXIT_SUCCESS && !stop) {
        int ready = poll(sources, 2, -1);

        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            status = EXIT_FAILURE;
            break;
        }

        for (int i = 0; i < 2; ++i) {
            if (sources[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                fputs("unexpected descriptor state\n", stderr);
                status = EXIT_FAILURE;
            }
        }
        if (status != EXIT_SUCCESS) {
            break;
        }

        if (sources[0].revents & POLLIN) {
            struct signalfd_siginfo event;
            ssize_t size;

            do {
                size = read(signal_fd, &event, sizeof(event));
            } while (size == -1 && errno == EINTR);

            if (size == (ssize_t)sizeof(event)) {
                stop = 1;
                if (printf("stop signal=%" PRIu32 "\n", event.ssi_signo) < 0) {
                    perror("stdout");
                    status = EXIT_FAILURE;
                }
            } else if (!(size == -1 && errno == EAGAIN)) {
                fputs("cannot read signal record\n", stderr);
                status = EXIT_FAILURE;
            }
        }

        if (!stop && status == EXIT_SUCCESS && (sources[1].revents & POLLIN)) {
            uint64_t expirations;
            ssize_t size;

            do {
                size = read(timer_fd, &expirations, sizeof(expirations));
            } while (size == -1 && errno == EINTR);

            if (size == (ssize_t)sizeof(expirations)) {
                if (printf("timer expirations=%" PRIu64 "\n", expirations) < 0) {
                    perror("stdout");
                    status = EXIT_FAILURE;
                }
            } else if (!(size == -1 && errno == EAGAIN)) {
                fputs("cannot read timer record\n", stderr);
                status = EXIT_FAILURE;
            }
        }

        if (fflush(stdout) == EOF) {
            perror("stdout");
            status = EXIT_FAILURE;
        }
    }

    if (timer_fd != -1 && close(timer_fd) == -1) {
        perror("close timer");
        status = EXIT_FAILURE;
    }
    if (signal_fd != -1 && close(signal_fd) == -1) {
        perror("close signals");
        status = EXIT_FAILURE;
    }
    if (sigprocmask(SIG_SETMASK, &previous, NULL) == -1) {
        perror("restore mask");
        status = EXIT_FAILURE;
    }

    return status;
}
