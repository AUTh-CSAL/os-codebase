// race: THREADS threads each add 1 to a shared counter ROUNDS times.
//
//   ./race THREADS ROUNDS          without a lock
//   ./race THREADS ROUNDS lock     with a lock around the counter
//
// The total should be THREADS * ROUNDS.

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// volatile: every counter++ really reads and writes memory, as it would in
// a bigger program; without it, the compiler may add all at once.
static volatile long counter = 0;
static long rounds;
static int use_lock = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void *
work(void *arg)
{
    for (long i = 0; i < rounds; i++) {
        if (use_lock) {
            // TODO (Lab 4): take the lock here.
        }
        counter++;
        if (use_lock) {
            // TODO (Lab 4): give the lock back here.
        }
    }
    return NULL;
}

int
main(int argc, char *argv[])
{
    if (argc < 3) {
        fprintf(stderr, "usage: race THREADS ROUNDS [lock]\n");
        return 1;
    }
    int nthreads = atoi(argv[1]);
    rounds = atol(argv[2]);
    use_lock = argc > 3 && strcmp(argv[3], "lock") == 0;

    pthread_t t[nthreads];
    for (int i = 0; i < nthreads; i++)
        pthread_create(&t[i], NULL, work, NULL);
    for (int i = 0; i < nthreads; i++)
        pthread_join(t[i], NULL);

    pthread_mutex_destroy(&lock);

    printf("%d threads x %ld rounds: counter = %ld, expected %ld\n",
           nthreads, rounds, counter, nthreads * rounds);
    return 0;
}
