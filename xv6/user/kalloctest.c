// kalloctest: three processes allocate and free memory at the same time,
// to put the physical page allocator, and its lock, under pressure.

#include "kernel/types.h"
#include "kernel/kmemstat.h"
#include "user/user.h"

#define NCHILD 3
#define ROUNDS 300
#define PAGES 16

int
main(int argc, char *argv[])
{
  struct kmemstat before, after;

  kmemstat(&before);
  for (int i = 0; i < NCHILD; i++) {
    int pid = fork();
    if (pid < 0) {
      fprintf(2, "kalloctest: fork failed\n");
      exit(1);
    }
    if (pid == 0) {
      for (int r = 0; r < ROUNDS; r++) {
        if (sbrk(PAGES * 4096) == SBRK_ERROR) { // allocate PAGES pages
          fprintf(2, "kalloctest: out of memory\n");
          exit(1);
        }
        sbrk(-PAGES * 4096); // and free them again
      }
      exit(0);
    }
  }
  for (int i = 0; i < NCHILD; i++)
    wait(0);
  kmemstat(&after);

  uint64 acq = after.nacquire - before.nacquire;
  uint64 spin = after.nspin - before.nspin;
  printf("kmem lock: %ld acquires, %ld spins\n", acq, spin);
  printf("free pages: %ld before, %ld after\n", before.nfree, after.nfree);
  if (after.nfree == before.nfree)
    printf("kalloctest: OK, no pages lost\n");
  else
    printf("kalloctest: %ld pages LOST\n", (long)(before.nfree - after.nfree));
  exit(0);
}
