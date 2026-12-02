#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    WORKER_COUNT = 4,
    INCREMENTS = 100000
};

static void *increment(void *argument)
{
    atomic_uint *counter = argument;

    for (unsigned int i = 0; i < INCREMENTS; ++i) {
        atomic_fetch_add_explicit(counter, 1, memory_order_relaxed);
    }

    return NULL;
}

int main(void)
{
    atomic_uint counter;
    pthread_t workers[WORKER_COUNT];
    size_t created = 0;
    int status = EXIT_SUCCESS;

    atomic_init(&counter, 0);

    for (size_t i = 0; i < WORKER_COUNT; ++i) {
        int error = pthread_create(&workers[i], NULL, increment, &counter);

        if (error != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(error));
            status = EXIT_FAILURE;
            break;
        }
        ++created;
    }

    for (size_t i = 0; i < created; ++i) {
        int error = pthread_join(workers[i], NULL);

        if (error != 0) {
            fprintf(stderr, "pthread_join: %s\n", strerror(error));
            return EXIT_FAILURE;
        }
    }

    if (status == EXIT_SUCCESS) {
        unsigned int result = atomic_load_explicit(&counter, memory_order_relaxed);

        if (result != WORKER_COUNT * INCREMENTS) {
            fputs("unexpected counter result\n", stderr);
            status = EXIT_FAILURE;
        } else if (printf("counter=%u\n", result) < 0 || fflush(stdout) == EOF) {
            perror("stdout");
            status = EXIT_FAILURE;
        }
    }

    return status;
}
