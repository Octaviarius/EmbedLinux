#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static int transfer(int fd, void *data, size_t size, int sending)
{
    unsigned char *cursor = data;

    while (size > 0) {
        ssize_t n = sending ? send(fd, cursor, size, MSG_NOSIGNAL) :
                              recv(fd, cursor, size, 0);

        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return -1;
        }
        cursor += n;
        size -= (size_t)n;
    }

    return 0;
}

static int set_timeout(int fd)
{
    struct timeval timeout = {.tv_sec = 3, .tv_usec = 0};

    return setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) |
           setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
}

int main(int argc, char **argv)
{
    struct sockaddr_in address = {0};
    socklen_t address_size = sizeof(address);
    int listener;
    int connection;
    int status;
    int failed = 0;
    int reject;
    pid_t child;
    uint32_t length;
    char payload[64];

    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--oversize") != 0)) {
        fprintf(stderr, "usage: %s [--oversize]\n", argv[0]);
        return EXIT_FAILURE;
    }
    reject = argc == 2;
    listener = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (listener < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(0);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        getsockname(listener, (struct sockaddr *)&address, &address_size) < 0 ||
        listen(listener, 1) < 0 || set_timeout(listener) < 0) {
        perror("listener");
        close(listener);
        return EXIT_FAILURE;
    }

    child = fork();
    if (child < 0) {
        perror("fork");
        close(listener);
        return EXIT_FAILURE;
    }
    if (child == 0) {
        int client;
        char reply[2];
        char eof;

        close(listener);
        client = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (client < 0 || set_timeout(client) < 0 ||
            connect(client, (struct sockaddr *)&address, sizeof(address)) < 0) {
            _exit(1);
        }
        length = htonl(reject ? 1000U : 5U);
        if (transfer(client, &length, sizeof(length), 1) < 0 ||
            (!reject && transfer(client, "hello", 5, 1) < 0) ||
            shutdown(client, SHUT_WR) < 0) {
            _exit(1);
        }
        if (!reject && (transfer(client, reply, 2, 0) < 0 ||
                        memcmp(reply, "OK", 2) != 0)) {
            _exit(1);
        }
        if (recv(client, &eof, 1, 0) != 0) {
            _exit(1);
        }
        close(client);
        _exit(0);
    }

    do {
        connection = accept4(listener, NULL, NULL, SOCK_CLOEXEC);
    } while (connection < 0 && errno == EINTR);
    close(listener);
    if (connection < 0) {
        perror("accept4");
        kill(child, SIGKILL);
        failed = 1;
    } else {
        if (set_timeout(connection) < 0 ||
            transfer(connection, &length, sizeof(length), 0) < 0) {
            failed = 1;
        } else if (ntohl(length) > sizeof(payload)) {
            failed = !reject;
        } else if (reject || ntohl(length) != 5 ||
                   transfer(connection, payload, ntohl(length), 0) < 0 ||
                   memcmp(payload, "hello", 5) != 0) {
            failed = 1;
        } else {
            char eof;

            if (recv(connection, &eof, 1, 0) != 0 ||
                transfer(connection, "OK", 2, 1) < 0) {
                failed = 1;
            }
        }
        if (shutdown(connection, SHUT_WR) < 0) {
            failed = 1;
        }
        close(connection);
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
    if (!failed) {
        puts(reject ? "oversize frame rejected" : "frame=hello reply=OK half-close verified");
    }

    if (fflush(stdout) == EOF) {
        perror("stdout");
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
