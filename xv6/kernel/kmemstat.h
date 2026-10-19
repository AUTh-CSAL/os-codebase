// Lab 4: statistics of the physical page allocator, returned to user
// programs by the kmemstat() system call.
struct kmemstat {
  uint64 nacquire; // times the allocator's lock was acquired
  uint64 nspin;    // times acquire() found it held and tried again
  uint64 nfree;    // free physical pages
};
