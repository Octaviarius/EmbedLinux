/* Intentionally invalid diagnostic specimen. Never use in application code. */
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    int *values = malloc(4 * sizeof(*values));
    int result = EXIT_FAILURE;

    (void)argv;
    if (values != NULL) {
        /* argc is 1 without arguments: element 4 is outside the allocation. */
        values[argc + 3] = 42;
        printf("%d\n", values[argc + 3]);
        free(values);
        result = EXIT_SUCCESS;
    }
    return result;
}
