#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static int remaining_ms(const struct timespec *deadline)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
        return -1;
    }

    long long nanoseconds = (long long)(deadline->tv_sec - now.tv_sec) * 1000000000LL;

    nanoseconds += deadline->tv_nsec - now.tv_nsec;
    if (nanoseconds <= 0) {
        return 0;
    }

    return (int)((nanoseconds + 999999LL) / 1000000LL);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fputs("usage: uart-receive TTY_PATH\n", stderr);
        return EXIT_FAILURE;
    }

    int fd = open(argv[1], O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);

    if (fd == -1) {
        perror("open tty");
        return EXIT_FAILURE;
    }

    struct termios settings;
    int status = EXIT_SUCCESS;

    if (tcgetattr(fd, &settings) == -1) {
        perror("tcgetattr");
        status = EXIT_FAILURE;
    } else {
        cfmakeraw(&settings);
        settings.c_cflag |= CLOCAL | CREAD;
        settings.c_cflag &= ~(CRTSCTS | CSTOPB);
        settings.c_cc[VMIN] = 1;
        settings.c_cc[VTIME] = 0;

        if (cfsetispeed(&settings, B115200) == -1 ||
            cfsetospeed(&settings, B115200) == -1 ||
            tcsetattr(fd, TCSANOW, &settings) == -1) {
            perror("configure tty");
            status = EXIT_FAILURE;
        }
    }

    struct timespec deadline;

    if (status == EXIT_SUCCESS && clock_gettime(CLOCK_MONOTONIC, &deadline) == -1) {
        perror("clock_gettime");
        status = EXIT_FAILURE;
    }

    if (status == EXIT_SUCCESS) {
        deadline.tv_nsec += 500000000L;
        if (deadline.tv_nsec >= 1000000000L) {
            ++deadline.tv_sec;
            deadline.tv_nsec -= 1000000000L;
        }
        if (puts("ready") == EOF || fflush(stdout) == EOF) {
            perror("stdout");
            status = EXIT_FAILURE;
        }
    }

    while (status == EXIT_SUCCESS) {
        int timeout = remaining_ms(&deadline);

        if (timeout == -1) {
            perror("clock_gettime");
            status = EXIT_FAILURE;
            break;
        }
        if (timeout == 0) {
            fputs("receive timeout\n", stderr);
            status = EXIT_FAILURE;
            break;
        }

        struct pollfd source = {.fd = fd, .events = POLLIN};
        int ready = poll(&source, 1, timeout);

        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll tty");
            status = EXIT_FAILURE;
            break;
        }
        if (ready == 0) {
            continue;
        }
        if (source.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fputs("tty disconnected or invalid\n", stderr);
            status = EXIT_FAILURE;
            break;
        }
        if (source.revents & POLLIN) {
            unsigned char data[256];
            ssize_t count = read(fd, data, sizeof(data));

            if (count == -1 && (errno == EINTR || errno == EAGAIN)) {
                continue;
            }
            if (count <= 0) {
                fputs("cannot read tty data\n", stderr);
                status = EXIT_FAILURE;
                break;
            }

            for (ssize_t i = 0; i < count; ++i) {
                if (printf("%02x%s", (unsigned int)data[i],
                           i + 1 == count ? "\n" : " ") < 0) {
                    status = EXIT_FAILURE;
                    break;
                }
            }
            if (fflush(stdout) == EOF) {
                perror("stdout");
                status = EXIT_FAILURE;
            }
            break;
        }
    }

    if (close(fd) == -1) {
        perror("close tty");
        status = EXIT_FAILURE;
    }

    return status;
}
