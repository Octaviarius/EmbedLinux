#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>

int main(void)
{
    int result = EXIT_FAILURE;

    if (prctl(PR_SET_NO_NEW_PRIVS, 1L, 0L, 0L, 0L) < 0) {
        perror("PR_SET_NO_NEW_PRIVS");
    } else {
        int enabled = prctl(PR_GET_NO_NEW_PRIVS, 0L, 0L, 0L, 0L);

        if (enabled < 0) {
            perror("PR_GET_NO_NEW_PRIVS");
        } else {
            printf("no_new_privs=%d\n", enabled);
            result = enabled == 1 ? EXIT_SUCCESS : EXIT_FAILURE;
        }
    }
    if (fflush(stdout) == EOF) {
        perror("fflush stdout");
        result = EXIT_FAILURE;
    }
    return result;
}
