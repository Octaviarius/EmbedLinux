#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

static void fail(const char *what)
{
    perror(what);
    exit(EXIT_FAILURE);
}

int main(void)
{
    sigset_t mask;
    int signal_fd;
    int timer_fd;
    int epoll_fd;
    struct itimerspec timer = {
        .it_interval = {.tv_sec = 0, .tv_nsec = 100000000},
        .it_value = {.tv_sec = 0, .tv_nsec = 100000000}
    };
    struct epoll_event registration = {0};
    uint64_t ticks = 0;
    int stopped = 0;

    if (sigemptyset(&mask) == -1 || sigaddset(&mask, SIGTERM) == -1 ||
        sigaddset(&mask, SIGINT) == -1)
        fail("signal set");
    if (sigprocmask(SIG_BLOCK, &mask, NULL) == -1)
        fail("sigprocmask");

    signal_fd = signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
    if (signal_fd == -1)
        fail("signalfd");
    timer_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (timer_fd == -1)
        fail("timerfd_create");
    epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    if (epoll_fd == -1)
        fail("epoll_create1");

    registration.events = EPOLLIN;
    registration.data.fd = signal_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, signal_fd, &registration) == -1)
        fail("epoll_ctl signal");
    registration.data.fd = timer_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, timer_fd, &registration) == -1)
        fail("epoll_ctl timer");
    if (timerfd_settime(timer_fd, 0, &timer, NULL) == -1)
        fail("timerfd_settime");

    puts("ready");
    if (fflush(stdout) == EOF)
        fail("fflush");

    while (!stopped) {
        struct epoll_event events[2];
        int count = epoll_wait(epoll_fd, events, 2, -1);

        if (count == -1 && errno == EINTR)
            continue;
        if (count == -1)
            fail("epoll_wait");
        for (int i = 0; i < count && !stopped; ++i) {
            ssize_t bytes;
            size_t expected;

            if ((events[i].events & (EPOLLERR | EPOLLHUP)) != 0) {
                fprintf(stderr, "unexpected descriptor failure\n");
                return EXIT_FAILURE;
            }
            if (events[i].data.fd == timer_fd) {
                uint64_t expirations;

                expected = sizeof(expirations);
                bytes = read(timer_fd, &expirations, sizeof(expirations));
                if (bytes == (ssize_t)sizeof(expirations)) {
                    ticks += expirations;
                    if (ticks >= 3) {
                        puts("stop=timer");
                        stopped = 1;
                    }
                }
            } else {
                struct signalfd_siginfo info;

                expected = sizeof(info);
                bytes = read(signal_fd, &info, sizeof(info));
                if (bytes == (ssize_t)sizeof(info)) {
                    printf("stop=signal number=%u\n", info.ssi_signo);
                    stopped = 1;
                }
            }
            if (bytes == -1 && (errno == EINTR || errno == EAGAIN ||
                                errno == EWOULDBLOCK))
                continue;
            if (bytes != (ssize_t)expected)
                fail("event read");
        }
    }

    printf("ticks=%llu\n", (unsigned long long)ticks);
    if (close(epoll_fd) == -1)
        fail("close epoll");
    if (close(timer_fd) == -1)
        fail("close timer");
    if (close(signal_fd) == -1)
        fail("close signal");
    if (fflush(stdout) == EOF)
        fail("fflush");
    return EXIT_SUCCESS;
}
