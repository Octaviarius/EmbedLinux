#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void fail(const char *what)
{
    perror(what);
    exit(EXIT_FAILURE);
}

int main(void)
{
    int pipefd[2];
    char buffer[100003] = {0};
    size_t written = 0;
    size_t received = 0;
    unsigned int partial = 0;
    struct pollfd ready;

    if (pipe2(pipefd, O_NONBLOCK | O_CLOEXEC) == -1)
        fail("pipe2");

    ready.fd = pipefd[0];
    ready.events = POLLIN;
    ready.revents = 0;
    if (poll(&ready, 1, 20) != 0) {
        fprintf(stderr, "empty pipe: expected timeout\n");
        return EXIT_FAILURE;
    }

    for (;;) {
        ssize_t count = write(pipefd[1], buffer, sizeof(buffer));

        if (count > 0) {
            written += (size_t)count;
            if ((size_t)count < sizeof(buffer))
                ++partial;
        } else if (count == -1 && errno == EINTR) {
            continue;
        } else if (count == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            break;
        } else {
            fail("write");
        }
    }

    /* Buffered bytes must be consumed even when POLLHUP is present. */
    if (close(pipefd[1]) == -1)
        fail("close writer");

    for (;;) {
        int result = poll(&ready, 1, 1000);

        if (result == -1 && errno == EINTR)
            continue;
        if (result <= 0) {
            fprintf(stderr, "poll failed or timed out\n");
            return EXIT_FAILURE;
        }
        if ((ready.revents & (POLLERR | POLLNVAL)) != 0) {
            fprintf(stderr, "unexpected pipe event\n");
            return EXIT_FAILURE;
        }
        if ((ready.revents & (POLLIN | POLLHUP)) != 0) {
            ssize_t count = read(pipefd[0], buffer, sizeof(buffer));

            if (count > 0)
                received += (size_t)count;
            else if (count == 0)
                break;
            else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)
                fail("read");
        }
    }

    if (close(pipefd[0]) == -1)
        fail("close reader");
    if (written == 0 || written != received || partial == 0) {
        fprintf(stderr, "byte accounting mismatch\n");
        return EXIT_FAILURE;
    }
    printf("timeout=ok backpressure=ok partial=%u written=%zu read=%zu eof=ok\n",
           partial, written, received);
    if (fflush(stdout) == EOF)
        fail("fflush");
    return EXIT_SUCCESS;
}
