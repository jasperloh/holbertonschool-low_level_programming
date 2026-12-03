# Valgrind Analysis

## Quick summary for peer review

I observed five reported errors across four separate runs: one lost allocation, three use-after-free accesses and one NULL-pointer write. The stack example reported no errors. The crash also left a reachable library buffer, which is not a definitely lost allocation.

## Objective and testing environment

I used Valgrind Memcheck 3.18.1 in my Holberton Linux environment to investigate the four C programs from Task 1. I compared the reported errors with the pointer relationships and object lifetimes described in my memory maps. I did not change the C programs to fix their deliberate errors.

I used the following commands from the `programs/` directory:

```bash
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./stack_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./heap_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./aliasing_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./crash_example
```

The flags request detailed leak reports, all leak categories and origins of uninitialised values. The addresses below come from my Linux Valgrind runs, not my earlier macOS runs.

## 1. stack_example.c

### Runtime evidence

```text
in use at exit: 0 bytes in 0 blocks
total heap usage: 1 allocs, 1 frees, 1,024 bytes allocated
All heap blocks were freed -- no leaks are possible
ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```

### Memory reasoning

I observed that each recursive invocation of `walk_stack()` had its own `marker`. Under Valgrind, the marker addresses were:

| Depth | Address | Value |
|---|---|---:|
| 0 | 0x1fff000224 | 0 |
| 1 | 0x1fff0001f4 | 10 |
| 2 | 0x1fff0001c4 | 20 |
| 3 | 0x1fff000194 | 30 |

The difference is 0x30, or 48 bytes, between consecutive invocations. My normal Linux run also showed 48-byte spacing, whereas my earlier Mac run showed 64 bytes. These are observations of particular builds, not a rule of C.

At depth 3, the logical memory map is:

```text
Stack (active calls)
main
walk_stack(0): marker = 0
walk_stack(1): marker = 10
walk_stack(2): marker = 20
walk_stack(3): marker = 30
    dump_frame: local_int = 103
                p_local -> local_int (0x1fff000144)
                local_buf[0] = 'D'

Heap: no explicit allocation by my source code
```

The temporary `dump_frame()` call returns before the next recursive call. Its local variables cease to exist when it returns. The exit call creates new local objects, even if their addresses are reused. Each `marker` remains alive until its own `walk_stack()` invocation returns.

The single 1,024-byte heap allocation was freed. It is consistent with standard library output buffering, although the stack report does not provide its allocation trace. No invalid accesses, leaks or uninitialised-value errors were reported. This does not prove that every possible execution of a program is safe.

## 2. heap_example.c

### Runtime evidence

```text
alice=0x4a8c480 name=0x4a8c4d0 age=30
bob=0x4a8c520 name=0x4a8c570 age=41
in use at exit: 6 bytes in 1 blocks
total heap usage: 5 allocs, 4 frees, 1,066 bytes allocated
6 bytes in 1 blocks are definitely lost in loss record 1 of 1
    by person_new (heap_example.c:21)
    by main (heap_example.c:51)
ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
```

### Classification: definitely lost memory (leak due to lost ownership)

The leaked object is Alice's separately allocated name at `0x4a8c4d0`. The allocation is six bytes: five characters plus the terminating null character.

```text
Before cleanup:

Stack                    Heap
alice -----------------> Person (0x4a8c480)
                          name ----> "Alice\0" (0x4a8c4d0)
                          age = 30
bob -------------------> Person (0x4a8c520)
                          name ----> "Bob\0" (0x4a8c570)
                          age = 41
```

On successful return from person_new(), main owns both the Person and its separately allocated name. It must release the name before the structure. Bob's name and structure are both freed at lines 66 and 67. However, `person_free_partial(alice)` frees only Alice's structure. Freeing a structure does not automatically free another allocation referenced by one of its pointer members.

```text
After cleanup:

Alice structure: freed
Bob structure:   freed
Bob name:        freed
Alice name:      still allocated (6 bytes), no reachable owner
```

The lifetime of Alice's name allocation has not ended through `free()`. Instead, the program loses the pointer needed to release it. This is why Valgrind classifies it as definitely lost, rather than indirectly lost: the parent structure has already been freed, not merely leaked.

The allocation trace identifies line 21 in `person_new()` and its caller at line 51 in `main()`. The trace identifies where the leaked block was allocated; the cause is the incomplete cleanup at line 69, which calls person_free_partial() and frees only the structure at line 41.

The report shows zero indirectly lost, possibly lost, still reachable and suppressed bytes. No invalid accesses or uninitialised-value errors were reported.

The five allocations are consistent with four explicit allocations (two structures and two names) plus a 1,024-byte library allocation. On this build, the totals are consistent with two 16-byte structures, six bytes for Alice and four bytes for Bob: 32 + 6 + 4 + 1,024 = 1,066 bytes.

## 3. aliasing_example.c

### Memory map and lifetime

The program allocated five integers at `0x4a8c480`. Each integer occupies four bytes in this run, giving a 20-byte block.

```text
Before free(a):

Stack                 Heap (20 bytes)
a ----+
      +-------------> [0]  0   0x4a8c480
b ----+               [1] 11   0x4a8c484
                      [2] 22   0x4a8c488
                      [3] 33   0x4a8c48c
                      [4] 44   0x4a8c490
```

The assignment `b = a` copies the pointer, not the array. Both pointers refer to the same allocation. Main owns that block and must free it exactly once; b is an alias. At line 38, `free(a)` ends the lifetime of the entire array. Both pointers become dangling; `free()` does not automatically set them to NULL.

```text
After free(a):

a --x--+
       +-- former array at 0x4a8c480 (freed)
b --x--+

No live integer array remains at that allocation.
```

Line 40 also prints a dangling pointer value. This is not a portable safe operation because the pointer value becomes indeterminate when its target lifetime ends. Memcheck did not report a separate error for that print; its silence does not establish that the operation is safe.

### Error 1: invalid read of size 4 (use-after-free)

```text
Invalid read of size 4
    at main (aliasing_example.c:42)
Address 0x4a8c488 is 8 bytes inside a block of size 20 free'd
```

The statement reading `b[2]` accesses the third integer of the freed array. Its offset is 2 × 4 = 8 bytes. The allocation was made in `make_numbers()` at line 12, called from `main()` at line 30, and freed at line 38.

Although Valgrind's run printed `reading b[2]=22`, the read is invalid because the array's lifetime has ended. My earlier Mac run printed 4 instead. Neither value is guaranteed by C.

### Error 2: invalid write of size 4 (use-after-free)

```text
Invalid write of size 4
    at main (aliasing_example.c:44)
Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd
```

The statement `b[3] = 1234` attempts to write to the fourth integer, at offset 3 × 4 = 12 bytes. The same allocation and deallocation trace applies. The index would have been within bounds while the array was alive, but it is no longer legal to access any element.

### Error 3: invalid read of size 4 (use-after-free)

```text
Invalid read of size 4
    at main (aliasing_example.c:45)
Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd
```

The following print statement reads `b[3]` again to display `wrote b[3]=1234`. This is a separate invalid read, even though it accesses the same address as the previous invalid write.

### Heap summary

```text
in use at exit: 0 bytes in 0 blocks
total heap usage: 2 allocs, 2 frees, 1,044 bytes allocated
All heap blocks were freed -- no leaks are possible
ERROR SUMMARY: 3 errors from 3 contexts (suppressed: 0 from 0)
```

There is no reported memory leak. The 1,044 bytes are consistent with the 20-byte array and 1,024 bytes of library buffering. Freeing all allocations does not make the program memory-safe: all three errors involve access after the array's lifetime ended. No uninitialised-value errors were reported.

## 4. crash_example.c

### Error 1: invalid write of size 4 (NULL pointer dereference)

```text
requesting n=0
Invalid write of size 4
    at main (crash_example.c:32)
Address 0x0 is not stack'd, malloc'd or (recently) free'd
Process terminating with default action of signal 11 (SIGSEGV): dumping core
Access not within mapped region at address 0x0
```

The function `allocate_numbers(n)` returns NULL when `n <= 0`. Since `n` is zero, no integer array is allocated. The caller then executes `nums[0] = 42` without checking the returned pointer.

```text
Stack                     Heap
n = 0                     No integer array allocated
nums = NULL --x--> 0x0

Attempted operation: nums[0] = 42
```

This is a NULL pointer dereference, not use-after-free: the intended array never existed. The invalid write causes undefined behaviour in C and produced SIGSEGV in this run. The signal is a consequence of the invalid write, not a second Memcheck error. The generic stack-overflow suggestion in the report is not the cause here; the address and source line identify the NULL access.

### Still reachable memory: standard library output buffer

```text
in use at exit: 1,024 bytes in 1 blocks
total heap usage: 1 allocs, 0 frees, 1,024 bytes allocated
1,024 bytes in 1 blocks are still reachable in loss record 1 of 1
    by _IO_file_doallocate (filedoalloc.c:101)
    ...
    by puts (ioputs.c:40)
    by main (crash_example.c:27)
ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
```

The allocation trace identifies a standard library output buffer created during `puts()`. It is not the integer array. The crash interrupts normal cleanup, leaving the buffer reachable through library state at termination.

I classify this as still reachable memory, not a definitely lost leak. The report shows zero definitely lost, indirectly lost, possibly lost and suppressed bytes. The single counted error is the invalid write. No uninitialised-value errors were reported.

## 5. AI explanation and correction

The earlier AI prediction listed only two errors for `aliasing_example.c`: an invalid read of `b[2]` and an invalid write to `b[3]`.

This was incomplete. The actual report identifies three errors, including a second invalid read at line 45. The print statement after the write must read `b[3]` to display its value. The array was freed at line 38, so this additional access is also a use-after-free.

The corrected sequence is:

| Line | Operation | Classification |
|---|---|---|
| 38 | `free(a)` | Ends array lifetime |
| 42 | Read `b[2]` | Invalid read, use-after-free |
| 44 | Write `b[3]` | Invalid write, use-after-free |
| 45 | Read `b[3]` for printing | Invalid read, use-after-free |

The allocation and free traces, the eight- and twelve-byte offsets, and the memory map all support this correction. A successful-looking print does not prove that a memory access is legal.

Another important clarification is that heap memory reported at exit is not always definitely lost. In `crash_example`, the 1,024-byte buffer remains reachable and the allocation trace points to the standard library, not `allocate_numbers()`.

## 6. Summary

| Program | Errors | Definitely lost | Still reachable |
|---|---:|---:|---:|
| stack_example | 0 | 0 bytes | 0 bytes |
| heap_example | 1 | 6 bytes | 0 bytes |
| aliasing_example | 3 | 0 bytes | 0 bytes |
| crash_example | 1 | 0 bytes | 1,024 bytes |
| Total across separate runs | 5 | 6 bytes | 1,024 bytes |

No uninitialised memory errors were reported in these runs. This does not mean that every byte of every local array was initialised; Memcheck reports relevant uses of undefined values, not merely the existence of unused uninitialised storage.

## 7. Reflection

The main lesson is that memory safety depends on object lifetime and ownership, not simply whether a pointer contains an address or whether a program finishes without crashing.

The heap example demonstrates lost ownership. The aliasing example demonstrates that freeing an allocation affects all aliases. The crash example demonstrates that a NULL pointer does not refer to an allocated object. The stack example demonstrates automatic object lifetimes and memory reuse.

The Valgrind evidence allows me to connect each diagnostic to a particular object and operation rather than relying on the error message alone.

Before submission, I need to independently check the cited source lines and compare these explanations with my Task 1 memory maps, especially the additional read at line 45. The report uses my supplied terminal logs; it does not claim that I have already completed this independent review.
