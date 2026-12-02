#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    QUEUE_CAPACITY = 4,
    WORKER_COUNT = 2,
    JOB_COUNT = 10
};

struct work_queue {
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
    int jobs[QUEUE_CAPACITY];
    size_t head;
    size_t count;
    bool closed;
    unsigned int processed;
    int sum;
};

static void check_pthread(int error, const char *operation)
{
    if (error != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        exit(EXIT_FAILURE);
    }
}

static void *worker(void *argument)
{
    struct work_queue *queue = argument;

    for (;;) {
        check_pthread(pthread_mutex_lock(&queue->mutex), "lock queue");

        while (queue->count == 0 && !queue->closed) {
            check_pthread(pthread_cond_wait(&queue->not_empty, &queue->mutex),
                          "wait for job");
        }

        if (queue->count == 0 && queue->closed) {
            check_pthread(pthread_mutex_unlock(&queue->mutex), "unlock queue");
            break;
        }

        int value = queue->jobs[queue->head];

        queue->head = (queue->head + 1) % QUEUE_CAPACITY;
        --queue->count;

        check_pthread(pthread_cond_signal(&queue->not_full), "notify space");
        check_pthread(pthread_mutex_unlock(&queue->mutex), "unlock queue");

        /* Real processing belongs outside the queue lock. */
        int result = value;

        check_pthread(pthread_mutex_lock(&queue->mutex), "lock statistics");
        ++queue->processed;
        queue->sum += result;
        check_pthread(pthread_mutex_unlock(&queue->mutex), "unlock statistics");
    }

    return NULL;
}

int main(void)
{
    struct work_queue queue = {
        .mutex = PTHREAD_MUTEX_INITIALIZER,
        .not_empty = PTHREAD_COND_INITIALIZER,
        .not_full = PTHREAD_COND_INITIALIZER
    };
    pthread_t workers[WORKER_COUNT];
    size_t created = 0;
    int status = EXIT_SUCCESS;

    for (size_t i = 0; i < WORKER_COUNT; ++i) {
        int error = pthread_create(&workers[i], NULL, worker, &queue);

        if (error != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(error));
            status = EXIT_FAILURE;
            break;
        }
        ++created;
    }

    if (status == EXIT_SUCCESS) {
        for (int value = 1; value <= JOB_COUNT; ++value) {
            check_pthread(pthread_mutex_lock(&queue.mutex), "lock producer");

            while (queue.count == QUEUE_CAPACITY) {
                check_pthread(pthread_cond_wait(&queue.not_full, &queue.mutex),
                              "wait for space");
            }

            size_t tail = (queue.head + queue.count) % QUEUE_CAPACITY;

            queue.jobs[tail] = value;
            ++queue.count;

            check_pthread(pthread_cond_signal(&queue.not_empty), "notify job");
            check_pthread(pthread_mutex_unlock(&queue.mutex), "unlock producer");
        }
    }

    check_pthread(pthread_mutex_lock(&queue.mutex), "lock closing queue");
    queue.closed = true;
    check_pthread(pthread_cond_broadcast(&queue.not_empty), "notify closure");
    check_pthread(pthread_mutex_unlock(&queue.mutex), "unlock closing queue");

    for (size_t i = 0; i < created; ++i) {
        check_pthread(pthread_join(workers[i], NULL), "pthread_join");
    }

    check_pthread(pthread_cond_destroy(&queue.not_full), "destroy not_full");
    check_pthread(pthread_cond_destroy(&queue.not_empty), "destroy not_empty");
    check_pthread(pthread_mutex_destroy(&queue.mutex), "destroy mutex");

    if (status == EXIT_SUCCESS) {
        if (queue.processed != JOB_COUNT || queue.sum != 55) {
            fputs("unexpected queue result\n", stderr);
            status = EXIT_FAILURE;
        } else if (printf("processed=%u sum=%d\n", queue.processed, queue.sum) < 0 ||
                   fflush(stdout) == EOF) {
            perror("stdout");
            status = EXIT_FAILURE;
        }
    }

    return status;
}
