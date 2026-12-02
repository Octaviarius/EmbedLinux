#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char name[64];
    char data[32];
    struct mq_attr attr = {0};
    mqd_t queue;
    unsigned int priority;
    ssize_t size;
    int failed = 0;

    if (argc != 1) {
        fprintf(stderr, "usage: %s\n", argv[0]);
        return EXIT_FAILURE;
    }

    attr.mq_maxmsg = 2;
    attr.mq_msgsize = sizeof(data);
    snprintf(name, sizeof(name), "/embedlinux-mq-%ld", (long)getpid());
    queue = mq_open(name, O_CREAT | O_EXCL | O_RDWR | O_NONBLOCK, 0600, &attr);
    if (queue == (mqd_t)-1) {
        perror("mq_open");
        return EXIT_FAILURE;
    }
    if (mq_unlink(name) < 0) {
        perror("mq_unlink");
        mq_close(queue);
        return EXIT_FAILURE;
    }

    if (mq_send(queue, "normal", 6, 1) < 0 ||
        mq_send(queue, "urgent", 6, 5) < 0) {
        perror("mq_send");
        mq_close(queue);
        return EXIT_FAILURE;
    }
    errno = 0;
    if (mq_send(queue, "full", 4, 0) != -1 || errno != EAGAIN) {
        failed = 1;
    }
    errno = 0;
    if (mq_receive(queue, data, 1, NULL) != -1 || errno != EMSGSIZE) {
        failed = 1;
    }

    size = mq_receive(queue, data, sizeof(data), &priority);
    if (size != 6 || priority != 5 || memcmp(data, "urgent", 6) != 0) {
        failed = 1;
    }
    size = mq_receive(queue, data, sizeof(data), &priority);
    if (size != 6 || priority != 1 || memcmp(data, "normal", 6) != 0) {
        failed = 1;
    }
    errno = 0;
    if (mq_receive(queue, data, sizeof(data), NULL) != -1 || errno != EAGAIN) {
        failed = 1;
    }
    if (mq_close(queue) < 0) {
        perror("mq_close");
        failed = 1;
    }
    if (!failed) {
        puts("priorities=5,1 EAGAIN and EMSGSIZE detected");
    }

    if (fflush(stdout) == EOF) {
        perror("stdout");
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
