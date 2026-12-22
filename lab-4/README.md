# Lab 4 — Concurrency

*Operating Systems · Aristotle University of Thessaloniki · Fall 2026*

> **Time:** about 1½ hours of work, at any time while the lab is open (two weeks).
> Sections 1–5 take about 20, 15, 15, 30, and 5 minutes.
> **Help:** ask in [**#OS-Labs-2026**](https://auth-os.zulipchat.com/#narrow/channel/646188-OS-Labs-2026)
> on Zulip, not by private message.
>
> **Before you start**, get this lab's code: `git pull --no-edit upstream main`
> in your `os-lab` directory, then commit and push.

> [!NOTE]
> **Lecture connection (lectures 04–06).** Section 1 uses **threads**
> (lecture 04) and shows a **race condition** and its fix by **mutual
> exclusion** (lecture 05). Section 3 is lecture 05's **hardware support**
> for mutual exclusion: xv6's lock is built on an atomic exchange
> instruction, and spins (**busy waiting**). It also shows how xv6 avoids
> a **deadlock** (lecture 06) between a lock and an interrupt, and finds
> lecture 05's **producer/consumer** problem in xv6's pipes.

---

## 1. A race on Linux

A **thread** is a flow of execution inside a process. All the threads of a
process share its memory, so they can work on the same data at the same
time, on different processors. That is their power, and their danger.

### 1.1 Losing additions

`lab-4/race.c` starts several threads, and each one adds 1 to a shared
counter, many times. Read it, compile it, and run it with 2 threads of a
million additions each:

```bash
cd ~/os-lab/lab-4        # Codespaces: cd /workspaces/os-lab/lab-4
less race.c
gcc -Wall -pthread -o race race.c
./race 2 1000000
./race 2 1000000
./race 1 2000000
```

```text
2 threads x 1000000 rounds: counter = 1035835, expected 2000000
2 threads x 1000000 rounds: counter = 1041778, expected 2000000
1 threads x 2000000 rounds: counter = 2000000, expected 2000000
```

With two threads, almost half of the additions are lost, and a different
number every time. One thread alone gets it right. (`-pthread` links the
threads library. If your computer has only one processor, you may see few
losses; the threads then only take turns.)

### 1.2 Why

`counter++` looks like one step, but the processor does three: **read**
`counter` from memory into a register, **add** 1, **write** it back. Two
threads on two processors can interleave those steps:

```text
  thread A                     thread B                 counter
  read counter    (5)                                      5
                               read counter    (5)         5
  add 1           (6)                                      5
                               add 1           (6)         5
  write counter   (6)                                      6
                               write counter   (6)         6   one addition lost
```

When the result depends on the exact timing of threads, the program has a
**race condition**. The lines that touch the shared data, here
`counter++`, are a **critical section**: at most one thread may be inside
it at a time. That is **mutual exclusion**, and the usual way to get it is a
**lock**.

### 1.3 The fix

`race.c` already has a lock, `lock`, but does not use it: fill in the two
`TODO`s in `work()`, so that with the `lock` option each thread takes the
lock before `counter++` and gives it back after:

```c
pthread_mutex_lock(&lock);      // wait until no one else holds it, take it
pthread_mutex_unlock(&lock);    // give it back
```

Compile and run with the lock:

```bash
gcc -Wall -pthread -o race race.c
./race 2 1000000 lock
```

```text
2 threads x 1000000 rounds: counter = 2000000, expected 2000000
```

Correct, every time. Commit your change:

```bash
git add race.c
git commit -m "Lock the counter in race.c"
git push
```

---

## 2. Measure it with a script

Correct, but at what price? Measure it, the way engineers do: with a script
that runs every combination and writes the results to a file. Create
`measure.sh` in the `lab-4` directory:

```bash
#!/usr/bin/env bash
# measure: run race with 1, 2, 4, 8 threads, without and with the lock.
total=4000000                   # additions in total, shared by the threads
echo "threads,lock,seconds,counter" > results.csv
for t in 1 2 4 8; do
  for mode in nolock lock; do
    start=$(date +%s.%N)
    out=$(./race $t $(( total / t )) $mode)
    end=$(date +%s.%N)
    seconds=$(echo "$end - $start" | bc)
    counter=$(echo "$out" | sed 's/.*counter = \([0-9]*\).*/\1/')
    echo "$t,$mode,$seconds,$counter" >> results.csv
  done
done
column -t -s, results.csv
```

What is new compared with Lab 3:

- `for t in 1 2 4 8; do ... done` runs the lines inside once for each
  value, with `$t` set to it. Here, two loops inside each other: 8 runs.
- `date +%s.%N` prints the time in seconds, to the nanosecond, and `bc`
  computes the difference: how long `./race` took.
- `sed 's/.../\1/'` cuts the counter's value out of the output line.
- `results.csv` gets one line per run, with commas between the values: a
  **CSV** file, which any spreadsheet or plotting tool reads.
  `column -t -s,` shows it as a table.

Run it in the `lab-4` directory, where `race` is compiled. `bash measure.sh`
runs it with bash; or make it executable and run it as `./measure.sh`, as you
did with `greet.sh` in Lab 3.

```bash
bash measure.sh
```

```text
threads  lock    seconds     counter
1        nolock  .008446865  4000000
1        lock    .028090106  4000000
2        nolock  .005526562  2047769
2        lock    .115639225  4000000
4        nolock  .006785234  2806889
4        lock    .115313599  4000000
8        nolock  .006268065  2556847
8        lock    .115058056  4000000
```

Your numbers will differ: they depend on your processor, how many cores it
has (`nproc` tells you), and what else is running. Codespaces and the Lima
virtual machine have 2. Look for the pattern instead:

- Without the lock, additions get lost as soon as there is more than one
  thread; one thread never loses any.
- With the lock, every result is right, but the same work takes far longer:
  here, with 2 threads, 20 times longer than without the lock, and 4 times
  longer than **one** thread doing all of it with the lock.
- More threads do not help: they all wait for the same lock. A lock that
  many threads want at once is **contended**, and contention, not the
  work itself, sets the speed.

Commit your script and results:

```bash
git add measure.sh results.csv
git commit -m "Measure the race"
git push
```

---

## 3. How a lock works

From here on you work in xv6:

```bash
cd ~/os-lab/xv6          # Codespaces: cd /workspaces/os-lab/xv6
```

How does `pthread_mutex_lock` make sure that only one thread gets the lock,
when two may try at the very same moment? Look at the lock xv6's kernel uses
everywhere, `acquire()` in `kernel/spinlock.c`:

```c
void
acquire(struct spinlock *lk)
{
  push_off(); // disable interrupts to avoid deadlock.
  ...
  while (__atomic_exchange_n(&lk->locked, 1, __ATOMIC_ACQUIRE) != 0) {
    ...
  }
  ...
}
```

`lk->locked` is 0 when the lock is free and 1 when it is held.
`__atomic_exchange_n` becomes one RISC-V instruction, **`amoswap`**:
it writes 1 into `locked` and returns the old value, as **one indivisible
step**. No other processor can read or write `locked` in between: the
hardware guarantees it. If the old value was 0, the lock was free, and this
processor has just taken it. If it was 1, someone else holds it: try again,
and again. The processor **spins** in the loop until the holder calls
`release()`, which sets `locked` back to 0. This is a **spinlock**: it wastes
processor time while it waits (**busy waiting**), which is fine only because
the kernel holds its locks for very short times.

Compare with `counter++` in Section 1: there, reading and writing were two
separate steps, and another processor could come between them. The whole
point of `amoswap` is that it cannot.

**Why disable interrupts?** Suppose code on one processor holds a lock, and
an interrupt arrives on that processor whose handler needs the same lock.
The handler spins, waiting for the lock to be released; but the code that
holds it cannot run again until the handler finishes. Neither can continue:
a **deadlock**. `push_off()` turns interrupts off on this processor before
taking any lock, so this cannot happen. (`release()` turns them back on
once the processor has released its last lock, if they were on before.)

> [!NOTE]
> **Spinning or sleeping.** `pthread_mutex_lock` rests on the same kind of
> atomic instruction, but it does not spin for long: a thread that finds the
> lock taken asks the Linux kernel to put it to sleep until the lock is
> released. That costs a trip into the kernel, which is part of why the
> locked runs in Section 2 were so slow. A spinlock suits the kernel, which
> holds its locks for a few instructions; a sleeping lock suits programs,
> which may hold theirs much longer.

> [!NOTE]
> **Producer and consumer.** You already used one of lecture 05's classic
> problems: a pipe is a bounded buffer between a producer, the writer, and a
> consumer, the reader. Open `kernel/pipe.c`: `pipewrite()` takes the pipe's
> lock, and when the buffer is full it **releases the lock** and sleeps
> (`sleep_prepare()`, `release()`, `sleep()`) until a reader makes room and
> calls `wakeup()`; then it takes the lock again. `piperead()` does the
> opposite when the buffer is empty. Releasing before sleeping matters:
> a writer that slept holding the lock would keep every reader out, and
> nothing would ever wake it. The lock protects the buffer; sleep and wakeup
> make the two sides wait for each other without spinning.

---

## 4. One lock, three processors

xv6's memory allocator keeps all free pages of physical memory in one list,
`kmem.freelist` in `kernel/kalloc.c`, protected by one lock, `kmem.lock`.
`kalloc()` takes a page from the list, `kfree()` puts one back, and both
`acquire` the lock. On three processors, all wanting memory at once, how
often do they have to wait for each other? The lock does not keep count yet.
You will make it.

### 4.1 Counting

This lab's update added two counters to every spinlock (`kernel/spinlock.h`):
`nacquire`, how many times it was acquired, and `nspin`, how many times
`acquire()` found it held and had to try again. Your job is to update them,
at the two `TODO`s in `acquire()`:

- After the loop, the lock is ours: add 1 to `lk->nacquire`. A plain
  `lk->nacquire++` is safe here. Why? Only the processor holding the lock
  can be at this line.
- Inside the loop, add 1 to `lk->nspin` for each failed attempt. **Not**
  with `++`: several processors may be spinning on the same lock at the same
  moment, and `nspin++` would be a race exactly like `counter++` in
  Section 1. Use an atomic addition instead:

```c
__atomic_fetch_add(&lk->nspin, 1, __ATOMIC_RELAXED);
```

### 4.2 Measuring contention

`user/kalloctest.c` makes three processes allocate and free memory at the
same time, 4800 times each, and reads the allocator's counters with a new
system call, `kmemstat()`. Add `$U/_kalloctest\` to `UPROGS`, run
`make qemu`, and run it a few times:

```text
$ kalloctest
kmem lock: 28861 acquires, 276 spins
free pages: 32531 before, 32531 after
kalloctest: OK, no pages lost
$ kalloctest
kmem lock: 28861 acquires, 56833 spins
free pages: 32531 before, 32531 after
kalloctest: OK, no pages lost
```

The same work, the same number of acquisitions, but the spins vary wildly
from run to run: they depend on how the three processes happen to overlap in
time, which depends on your computer. Spins mean processors standing still,
waiting for the one lock. (If you see 0 acquires, your counters from 4.1 are
not working yet.)

### 4.3 Breaking it

What exactly does the lock protect against? Find out. In `kalloc()` and
`kfree()`, turn the `acquire(&kmem.lock);` and `release(&kmem.lock);` lines
into comments, `make qemu`, and run `kalloctest`. Run it several times,
restarting xv6 when it dies. If xv6 hangs instead, leave it with
**Ctrl + A**, **X**, and `make qemu` again; and if a run says OK, it was
lucky: try again. Some of what happened when we tried:

```text
$ kalloctest
scause=0xd sepc=0x80000b36 stval=0x505050505050505
panic: kerneltrap
```

```text
$ kalloctest
kalloctest: out of memory
kalloctest: out of memory
```

Most times, the **kernel** crashed, on a load page fault at the address
`0x0505050505050505`. That is no real address: to catch mistakes,
`kalloc()` fills every page it hands out with bytes of value 5, and
`kfree()` fills every page it takes back with bytes of value 1. Each free
page keeps the address of the next free page in its first bytes. Two
processors updated the free list at once, so a page was handed out while
it was still in the list. Filling it with 5s overwrote its "next page"
pointer, and the next `kalloc()` followed that pointer. You may also see
`0x0101010101010101`: then a page was freed twice, and the second
`kfree()` filled it with 1s while it was already back in the list.
Another time, many free pages simply vanished from the list, and the
processes ran out of memory. Same bug, different damage each time: that
is what races do. (Your output may be garbled, too: two processors
printing their panic messages at the same time.)

Put the lock back, with `git restore kernel/kalloc.c`, and check that
`kalloctest` says OK again.

> [!NOTE]
> **How would you reduce the contention?** Give each processor its own free
> list, with its own lock. A processor then competes for a lock only when its
> own list runs empty and it has to borrow pages from another. This is how
> real kernels manage memory, and it is an exercise in MIT's version of
> this lab, if you want a challenge.

Save your work:

```bash
git add kernel/spinlock.c Makefile
git commit -m "Count lock acquisitions and spins"
git push
```

---

## 5. Prove that you did it

Run the command from the Moodle question. `proof` makes two processes
allocate and free a number of pages, a number of times, both derived from
your attempt's code. Every allocation and every free acquires the
allocator's lock, so your `nacquire` counter must count at least that many,
and no page may be lost:

```text
$ proof 4 maria 4f1c92
kmem lock: 2013 acquires, 0 spins; free pages 32530 before, 32530 after
Copy this whole line into the Moodle answer box:

L4-1792368979-09E36ECE-60B0-50BB-AF4A-T
```

The spins are shown, but not checked: they depend on your computer.

| `proof` says | Check |
|---|---|
| `the lock counted no acquisitions` | `lk->nacquire` in `acquire()` (4.1), and that you rebuilt |
| `counted too few acquisitions` | you count after the loop, once per acquisition |
| `pages were lost` | the lock is back in `kalloc()` and `kfree()` (4.3) |

### 5.1 Checkpoint

- Why does `counter++` lose additions when two threads run it at once?
- What makes `amoswap` different from `counter++`?
- Why is `lk->nacquire++` safe in `acquire()`, but `lk->nspin++` is not?
- Why does `acquire()` disable interrupts?
- Why did adding threads not make `race` faster with the lock?
