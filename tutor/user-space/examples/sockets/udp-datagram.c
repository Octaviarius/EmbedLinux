#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct sockaddr_in address = {0};
    struct sockaddr_in peer = {0};
    socklen_t address_size = sizeof(address);
    socklen_t peer_size = sizeof(peer);
    struct timeval timeout = {.tv_sec = 2, .tv_usec = 0};
    char data[4];
    int receiver;
    int sender;
    int failed = 0;
    ssize_t n;

    if (argc != 1) {
        fprintf(stderr, "usage: %s\n", argv[0]);
        return EXIT_FAILURE;
    }

    receiver = socket(AF_INET, SOCK_DGRAM, 0);
    sender = socket(AF_INET, SOCK_DGRAM, 0);
    if (receiver < 0 || sender < 0) {
        perror("socket");
        if (receiver >= 0) {
            close(receiver);
        }
        if (sender >= 0) {
            close(sender);
        }
        return EXIT_FAILURE;
    }
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(receiver, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        getsockname(receiver, (struct sockaddr *)&address, &address_size) < 0 ||
        setsockopt(receiver, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        perror("receiver");
        close(receiver);
        close(sender);
        return EXIT_FAILURE;
    }

    if (sendto(sender, "abcdefgh", 8, 0, (struct sockaddr *)&address,
               sizeof(address)) != 8) {
        perror("sendto");
        failed = 1;
    } else {
        /* Linux MSG_TRUNC returns original datagram length. */
        n = recvfrom(receiver, data, sizeof(data), MSG_TRUNC,
                     (struct sockaddr *)&peer, &peer_size);
        if (n != 8 || memcmp(data, "abcd", 4) != 0) {
            failed = 1;
        }
    }
    if (!failed && sendto(sender, "", 0, 0, (struct sockaddr *)&address,
                          sizeof(address)) != 0) {
        failed = 1;
    }
    if (!failed && recvfrom(receiver, data, sizeof(data), 0, NULL, NULL) != 0) {
        failed = 1;
    }
    errno = 0;
    if (!failed && (recvfrom(receiver, data, sizeof(data), MSG_DONTWAIT,
                            NULL, NULL) != -1 || errno != EAGAIN)) {
        failed = 1;
    }

    close(sender);
    close(receiver);
    if (!failed) {
        puts("length=8 copied=4 zero datagram=0 EAGAIN detected");
    }

    if (fflush(stdout) == EOF) {
        perror("stdout");
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
