// Mutual exclusion lock.
struct spinlock {
  uint locked; // Is the lock held?

  // For debugging:
  char *name;      // Name of lock.
  struct cpu *cpu; // The cpu holding the lock.

  // Lab 4: statistics.
  uint64 nacquire; // times the lock was acquired
  uint64 nspin;    // times acquire() found it held and tried again
};
