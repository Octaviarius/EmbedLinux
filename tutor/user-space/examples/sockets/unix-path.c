#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char directory[] = "/tmp/embedlinux-unix-XXXXXX";
    struct sockaddr_un address = {0};
    socklen_t length;
    char data[8];
    int server;
    int client;
    int failed = 0;

    if (argc != 1) {
        fprintf(stderr, "usage: %s\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (mkdtemp(directory) == NULL) {
        perror("mkdtemp");
        return EXIT_FAILURE;
    }

    address.sun_family = AF_UNIX;
    if (snprintf(address.sun_path, sizeof(address.sun_path), "%s/control", directory)
        >= (int)sizeof(address.sun_path)) {
        rmdir(directory);
        return EXIT_FAILURE;
    }
    length = (socklen_t)(offsetof(struct sockaddr_un, sun_path) +
                         strlen(address.sun_path) + 1);
    server = socket(AF_UNIX, SOCK_DGRAM, 0);
    client = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (server < 0 || client < 0) {
        perror("socket");
        failed = 1;
    } else if (bind(server, (struct sockaddr *)&address, length) < 0) {
        perror("bind");
        failed = 1;
    } else {
        errno = 0;
        if (bind(client, (struct sockaddr *)&address, length) != -1 ||
            errno != EADDRINUSE) {
            failed = 1;
        }
        if (sendto(client, "status", 6, 0, (struct sockaddr *)&address, length) != 6 ||
            recv(server, data, sizeof(data), MSG_DONTWAIT) != 6 ||
            memcmp(data, "status", 6) != 0) {
            failed = 1;
        }
        /* Directory is private; this invocation owns the pathname. */
        if (unlink(address.sun_path) < 0) {
            failed = 1;
        }
    }

    if (server >= 0) {
        close(server);
    }
    if (client >= 0) {
        close(client);
    }
    if (rmdir(directory) < 0) {
        perror("rmdir");
        failed = 1;
    }
    if (!failed) {
        puts("unix message=status EADDRINUSE detected pathname removed");
    }

    if (fflush(stdout) == EOF) {
        perror("stdout");
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
