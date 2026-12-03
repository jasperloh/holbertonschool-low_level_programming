# Crash Report — crash_example.c

## Quick summary for peer review

The root cause is an unchecked NULL return from allocate_numbers(0). The function returns before malloc, so no integer array exists. Line 32 attempts to write through NULL; the observed result is SIGSEGV. I distinguish the predictable invalid operation from the particular crash behaviour, which C does not guarantee.

## 1. Objective

My objective is to identify the exact memory misuse that caused the segmentation fault and explain the full sequence of events using the source code, my memory maps and my previous Valgrind results. I did not modify the original program.

## 2. Description of the crash

I previously ran the program normally on my MacBook using:

```bash
./crash_example
```

My terminal output was:

```text
crash_example: deterministic NULL dereference (segmentation fault)
  requesting n=0
zsh: segmentation fault  ./crash_example
```

I also ran the program in the Holberton Linux environment using Valgrind 3.18.1:

```bash
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./crash_example
```

The relevant output was:

```text
==540== Invalid write of size 4
==540==    at 0x10928A: main (crash_example.c:32)
==540==  Address 0x0 is not stack'd, malloc'd or (recently) free'd
==540== Process terminating with default action of signal 11 (SIGSEGV): dumping core
==540==  Access not within mapped region at address 0x0
==540==    at 0x10928A: main (crash_example.c:32)
```

Valgrind reported one error from one context. The program stopped before printing the value of `nums[0]`. These are results from my earlier executions, not a new test.

## 3. Root cause analysis

I traced the failure through the original source code.

| Line | Code | Explanation |
| --- | --- | --- |
| 24 | `int *nums = NULL;` | The pointer is initialised to NULL. |
| 25 | `int n = 0;` | The requested array size is zero. |
| 30 | `nums = allocate_numbers(n);` | The function receives zero as its argument. |
| 6–7 | `int *arr = NULL;` and `int i = 0;` | The called function initialises its local variables. |
| 9–10 | `if (n <= 0)` followed by `return NULL;` | The condition is true, so the function returns immediately. |
| 12 | `arr = (int *)malloc((size_t)n * sizeof(int));` | This statement is skipped. No integer array is allocated. |
| 30 | `nums = allocate_numbers(n);` | The returned NULL value is assigned to `nums`. |
| 32 | `nums[0] = 42;` | The program attempts to write through the NULL pointer. |

The root cause is the missing check of the returned pointer in `main()`. Returning NULL for an invalid array size is intentional and is not itself a memory error. The caller incorrectly assumes that the function returned a valid array.

## 4. Step-by-step memory map

These maps show logical object lifetimes rather than exact physical stack layouts. Heap labels refer to the intended integer array, not internal library allocations.

### Step 1: Enter main()

```text
STACK: main()
+------------------+
| nums = NULL      |
| n = 0            |
+------------------+

HEAP: No integer array
```

Both local variables are alive. Initialising a pointer to NULL is valid.

### Step 2: Call allocate_numbers(0)

```text
STACK: main()                 STACK: allocate_numbers()
+------------------+          +------------------+
| nums = NULL      |          | n = 0            |
| n = 0            |          | arr = NULL       |
+------------------+          | i = 0            |
                              +------------------+

HEAP: No integer array
```

The function parameter and local variables belong to the called function. Since `n <= 0` is true, the function returns NULL before reaching malloc.

### Step 3: Return to main()

```text
STACK: main()
+------------------+
| nums = NULL      |
| n = 0            |
+------------------+

allocate_numbers() frame: ended
HEAP: No integer array
```

The called function's local variables have reached the end of their lifetimes. The returned NULL value is assigned to `nums`. There is no heap array to access and no dangling pointer to a former array. If allocation had succeeded, main would own the returned array and would need to free it once. On this path, no ownership is transferred.

### Step 4: Attempt the invalid write

```text
STACK: main()
+------------------+
| nums = NULL      | ---- X ----> No valid integer object
| n = 0            |             Attempted write: 42
+------------------+             Observed address: 0x0

HEAP: No integer array
```

The expression `nums[0]` is equivalent to `*(nums + 0)`. It requires a valid array element. Because `nums` is NULL, the operation has undefined behaviour. In the observed Linux execution, the generated code attempted a four-byte write at address `0x0`, which was not mapped for access. The operating system delivered SIGSEGV and the program terminated.

## 5. Memory category and undefined behaviour

The error is a NULL pointer dereference involving an invalid write. It is not a read, a use-after-free or an uninitialised memory access.

The pointer variable itself has automatic storage duration and is normally stored on the stack or in a register. The intended array would have been allocated on the heap, but it was never created. The attempted access is therefore not to a valid object in either region. This is not a stack overflow or a heap buffer overflow.

Although the crash was reproducible in my executions, C does not guarantee that undefined behaviour always produces a segmentation fault. The invalid operation can be identified from the code without running the program again.

## 6. Explanation of the remaining heap memory

Valgrind also reported:

```text
in use at exit: 1,024 bytes in 1 blocks
still reachable: 1,024 bytes in 1 blocks
definitely lost: 0 bytes in 0 blocks
```

The allocation trace points to `_IO_file_doallocate` and `puts`, called from line 27 of `main()`. This is a standard library output buffer, not the intended integer array. The abnormal termination occurred before normal cleanup. Valgrind could still find a reference to this block, so it classified the memory as still reachable rather than definitely lost. It is not evidence that a failed integer allocation or a lost-ownership leak caused the crash.

## 7. Critical evaluation of AI suggestions

I used AI to propose possible explanations and compared them with the source code and terminal evidence. The following are the results of that comparison; I should independently review these conclusions before submission.

| AI-proposed explanation | Evaluation and reason |
| --- | --- |
| The caller dereferences a NULL pointer. | Correct. Lines 9–10 return NULL and line 32 attempts the write. Valgrind confirms the access at address 0x0. |
| A failed malloc call caused the NULL pointer. | Incorrect for this execution. The function returns at line 10, before malloc at line 12. |
| A stack overflow caused the segmentation fault. | Unsupported. Valgrind includes a generic stack overflow suggestion, but the source has no recursive call or large local array here. The reported access is at 0x0. Increasing stack size does not address the missing pointer check. |
| The pointer refers to freed memory. | Incorrect. No integer array was allocated or freed before the crash. |
| The pointer was uninitialised. | Incorrect. Line 24 explicitly initialises nums to NULL. |

### Documented AI correction

In an earlier explanation, AI described the two possible outcomes of malloc and explained how allocation failure could lead to a NULL dereference. That is useful general guidance, but applying the allocation-failure explanation to this particular crash would be misleading. The actual cause is the early return for an invalid size, not an unsuccessful malloc call.

I distinguish these two paths by checking lines 9–14. With `n = 0`, the first return is taken and the allocation statement is unreachable on that path. The corrected explanation is that the caller fails to handle the function's intentional NULL return. A NULL check is appropriate regardless of which path returned NULL.

Another limitation of describing the crash as deterministic is that a segmentation fault is not guaranteed by the C language. The undefined behaviour is established by the source; SIGSEGV is the observed consequence in these environments.

## 8. Optional suggested fix (not applied)

The AI suggested checking the pointer before using it. This directly addresses the invalid access:

```c
nums = allocate_numbers(n);
if (nums == NULL)
{
    fprintf(stderr, "Invalid array size or allocation failure\n");
    return 1;
}
nums[0] = 42;
```

For the current input, the check would prevent the write and terminate with an error status. Validating `n` before calling the function would also help, but checking the returned pointer remains necessary because a positive-size allocation could fail. Changing `n` to a positive value alone would not address every possible NULL return. Setting the pointer to NULL again, calling free(NULL), or increasing stack size would not make the original write valid.

I have not applied or tested this suggested fix because the task requires analysis without modifying the original code.

## 9. Conclusion

The causal chain is: zero array size -> early NULL return -> unchecked pointer assignment -> invalid four-byte write -> SIGSEGV in the observed environment. The underlying bug is the missing return-value check, and the category of undefined behaviour is NULL pointer dereference. The segmentation fault is the observable result, not the root cause.

The source code and existing runtime evidence are sufficient to explain the failure without repeated execution or trial-and-error debugging. Before submission, I still need to independently verify the AI-assisted reasoning and be able to explain this causal chain myself.

## References used for verification

- `programs/crash_example.c`, lines 4–38.
- Previous normal macOS terminal output and Linux Valgrind output (process 540).
- `analysis/memory_maps.md` and `analysis/valgrind_analysis.md` from the previous tasks.
