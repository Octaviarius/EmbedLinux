#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct calculation {
    const int *values;
    size_t count;
    int sum;
};

static void *calculate(void *argument)
{
    struct calculation *context = argument;
    int sum = 0;

    for (size_t i = 0; i < context->count; ++i) {
        sum += context->values[i];
    }

    context->sum = sum;
    return context;
}

int main(void)
{
    const int values[] = {1, 2, 3, 4, 5};
    struct calculation context = {
        .values = values,
        .count = sizeof(values) / sizeof(values[0]),
        .sum = 0
    };
    pthread_t thread;
    void *result = NULL;
    int error = pthread_create(&thread, NULL, calculate, &context);

    if (error != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(error));
        return EXIT_FAILURE;
    }

    error = pthread_join(thread, &result);
    if (error != 0) {
        fprintf(stderr, "pthread_join: %s\n", strerror(error));
        return EXIT_FAILURE;
    }

    if (result != &context || context.sum != 15) {
        fputs("unexpected calculation result\n", stderr);
        return EXIT_FAILURE;
    }

    if (printf("sum=%d\n", context.sum) < 0 || fflush(stdout) == EOF) {
        perror("stdout");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
