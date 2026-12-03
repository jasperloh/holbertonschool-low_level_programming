# C Memory Maps — AI Memory Visualizer

## Quick summary for peer review

| Program | Main memory lesson |
|---|---|
| stack_example | Automatic objects end at function return; reused addresses do not extend lifetimes. |
| heap_example | The caller owns two separate allocations per person; incomplete cleanup loses Alice’s name. |
| aliasing_example | Two pointers share one allocation; freeing it invalidates both aliases. |
| crash_example | An unchecked NULL return leads to an invalid write, not a failed allocation in this run. |

## 1. Method and evidence

Programs: `stack_example.c`, `heap_example.c`, `aliasing_example.c`, `crash_example.c`.

The build and run commands for my analysis are from `programs/`, without Valgrind:

```sh
make
./stack_example
./heap_example
./aliasing_example
./crash_example
```

I used the terminal output from my MacBook Pro for all four programs. I also ran this command:

```sh
make aliasing_example CFLAGS="-Wall -Wextra -Werror -pedantic -std=gnu89 -g -Wno-error=use-after-free"
```

Make reported that `aliasing_example` was up to date, so this command did not rebuild it. No Valgrind was used for these runs. I used the source code to build the memory maps below and compared them with the printed output. They are not direct snapshots of memory. `X` means an object's lifetime has ended, not that its bytes have been erased. Heap maps exclude memory used internally by the standard library. I use stack diagrams as a logical model of automatic storage duration; a compiler may keep some variables in registers. An object becoming invalid does not mean its old bytes are immediately erased.

## 2. stack_example.c

### Execution points and lifetimes

- Line 35: `main` calls `walk_stack(0, 3)`.
- Line 21: each function call creates its own `marker`; parameters `depth` and `max_depth` belong to that function call.
- Lines 5–10: `dump_frame` creates `local_int`, `local_buf[16]` and `p_local`; initializes the pointer to `&local_int`, and writes the first two array elements. The remaining 14 characters are uninitialized and not read.
- Line 17: `dump_frame` returns; its parameters and locals reach the end of their lifetime.
- Lines 25–26: recursion creates another `walk_stack` function call if depth < 3.
- Line 28: a fresh `dump_frame` function call prints exit information.
- Line 30: the current `walk_stack` function call ends; its marker and parameters reach the end of their lifetime.

### Observed addresses (Mac run)

| Depth | marker address | marker | local_int address / p_local value | local_int | local_buf address | first character |
|---|---|---:|---|---:|---|---|
| 0 | 0x16b0be744 | 0 | 0x16b0be6e8 | 100 | 0x16b0be6f8 | A |
| 1 | 0x16b0be704 | 10 | 0x16b0be6a8 | 101 | 0x16b0be6b8 | B |
| 2 | 0x16b0be6c4 | 20 | 0x16b0be668 | 102 | 0x16b0be678 | C |
| 3 | 0x16b0be684 | 30 | 0x16b0be628 | 103 | 0x16b0be638 | D |

I observed the same addresses and values at entry and exit for each depth. I could not determine the address of `p_local` itself because it was not printed.

### Step-by-step maps

In my maps, Wd = walk_stack(depth=d, max_depth=3), Md = its marker, Dd = temporary dump_frame(label, depth=d). Each Dd has its own local_int, buffer and pointer, as detailed above. The active stack is listed oldest to newest.

#### Enter depth 0

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  D0 (enter): depth=0, label -> static "enter"
    p_local -> local_int=100
    local_buf[16] = [A, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D0 returns before the marker is printed; its locals end. W0 remains active and calls W1. 

#### Enter depth 1

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  W1: depth=1, max_depth=3, marker=10
  D1 (enter): depth=1, label -> static "enter"
    p_local -> local_int=101
    local_buf[16] = [B, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D1 returns before the marker is printed; its locals end. W1 remains active and calls W2. 

#### Enter depth 2

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  W1: depth=1, max_depth=3, marker=10
  W2: depth=2, max_depth=3, marker=20
  D2 (enter): depth=2, label -> static "enter"
    p_local -> local_int=102
    local_buf[16] = [C, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D2 returns before the marker is printed; its locals end. W2 remains active and calls W3. 

#### Enter depth 3

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  W1: depth=1, max_depth=3, marker=10
  W2: depth=2, max_depth=3, marker=20
  W3: depth=3, max_depth=3, marker=30
  D3 (enter): depth=3, label -> static "enter"
    p_local -> local_int=103
    local_buf[16] = [D, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D3 returns before the marker is printed; its locals end. The recursion condition is false; the exit dump follows. 

#### Exit depth 3

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  W1: depth=1, max_depth=3, marker=10
  W2: depth=2, max_depth=3, marker=20
  W3: depth=3, max_depth=3, marker=30
  D3 (exit): depth=3, label -> static "exit"
    p_local -> local_int=103
    local_buf[16] = [D, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D3 returns before the marker is printed; its locals end. W3 then returns and its marker lifetime ends. 

#### Exit depth 2

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  W1: depth=1, max_depth=3, marker=10
  W2: depth=2, max_depth=3, marker=20
  D2 (exit): depth=2, label -> static "exit"
    p_local -> local_int=102
    local_buf[16] = [C, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D2 returns before the marker is printed; its locals end. W2 then returns and its marker lifetime ends. 

#### Exit depth 1

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  W1: depth=1, max_depth=3, marker=10
  D1 (exit): depth=1, label -> static "exit"
    p_local -> local_int=101
    local_buf[16] = [B, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D1 returns before the marker is printed; its locals end. W1 then returns and its marker lifetime ends. 

#### Exit depth 0

```text
STACK (oldest -> newest)
main
  W0: depth=0, max_depth=3, marker=0
  D0 (exit): depth=0, label -> static "exit"
    p_local -> local_int=100
    local_buf[16] = [A, NUL, 14 uninitialized bytes]
HEAP: no explicit allocations
```

D0 returns before the marker is printed; its locals end. W0 then returns and its marker lifetime ends. 

After W0 returns, only main remains; after main returns, its function call ends too.

### Validation

I observed that marker addresses at consecutive depths differ by `0x40` (64 bytes) in the Mac run; depth 0 to 3 differs by `0xC0` (192 bytes). For comparison, my normal Holberton Linux run printed marker addresses `0x7ffe9ec77e14`, `0x7ffe9ec77de4`, `0x7ffe9ec77db4`, `0x7ffe9ec77d84`, spaced 48 bytes apart. My Valgrind run also showed 48-byte spacing. Both show descending addresses and reverse-order returns. I cannot use either run to establish a universal C stack frame size. There are no explicit heap allocations or pointer reassignments within a dump_frame function call.

## 3. heap_example.c

### Step 1 — main entry (46–47)

```text
STACK main: alice=NULL, bob=NULL
HEAP: no explicit application allocations
```

### Step 2 — person_new("Alice", 30) (51; 10–33)

```text
STACK main: alice=NULL, bob=NULL
STACK person_new: name -> static "Alice", age=30, i=0, len=0
                  p -> H1
HEAP H1: Person {name=uninitialized, age=uninitialized}
```

Line 14 allocates H1. Lines 18–21 count five characters and allocate H2 (6 bytes). The member `p->name` is assigned H2. Lines 28–32 copy characters, append NUL and assign age.

```text
STACK person_new: p -> H1, len=5, i=5
HEAP H1: Person {name -> H2, age=30}
HEAP H2: [A,l,i,c,e,NUL]
```

Line 33 returns p. Its local pointer lifetime ends but H1 and H2 remain alive; main receives H1 in alice. On successful return, ownership of both allocations transfers to main: it must free the name first and then the Person structure. The name pointer inside the structure is the reference needed to release the separate string.

### Step 3 — Bob created (52)

The same sequence allocates H3 (Person) and H4 (4-byte string). During the call, p points to H3 and name points to the static literal "Bob". After return:

```text
STACK main: alice -> H1, bob -> H3
HEAP H1: Person {name -> H2, age=30}
HEAP H2: [A,l,i,c,e,NUL]
HEAP H3: Person {name -> H4, age=41}
HEAP H4: [B,o,b,NUL]
```

My Mac terminal output:

```text
alice=0x100cfd5a0 name=0x100cfd5b0 age=30
bob=0x100cfd5c0 name=0x100cfd5d0 age=41
```

I matched H1–H4 to these four distinct addresses. On a typical 64-bit ABI with 16-byte Person, total requested memory is 42 bytes (16+6+16+4); this size assumption is not established by the printed output alone.

### Step 4 — free Bob's name (66)

```text
STACK main: alice -> H1, bob -> H3
HEAP H1 -> H2 (both live)
HEAP H3: Person {name: dangling reference to former H4, age=41}
HEAP H4: X (lifetime ended)
```

### Step 5 — free Bob's structure (67)

```text
STACK main: alice -> H1, bob: dangling (former H3)
HEAP H1 -> H2 (both live)
HEAP H3, H4: X
```

### Step 6 — partial cleanup of Alice (69; 36–42)

On entry to person_free_partial, its parameter p aliases alice (both reference H1). Line 41 frees H1 only.

```text
STACK main: alice: dangling (former H1), bob: dangling (former H3)
STACK person_free_partial: p: dangling (former H1)
HEAP H1, H3, H4: X
HEAP H2: [A,l,i,c,e,NUL] — still allocated, no live owning reference
```

The helper returns, ending p's lifetime. Main returns, ending alice and bob's lifetimes. H2 is leaked: six requested bytes are not freed by the program. Process termination normally allows the OS to reclaim its memory, but that does not correct the program's leak. I observed that the program printed both people and did not visibly crash. I cannot confirm that all memory was freed from normal output alone.

If structure allocation fails, person_new returns NULL. If string allocation fails, it frees the structure first. If one person succeeds and the other fails, main's partial cleanup still leaks the successful person's name. I identified these failure paths from the source code, but did not observe them during my runs.

Correction to code (not applied to demonstration): free `p->name` before `p`, and use complete cleanup in both success and failure paths.

## 4. aliasing_example.c

### Step 1 — main entry (24–26)

```text
STACK main: a=NULL, b=NULL, n=5
HEAP: no explicit application allocations
```

### Step 2 — make_numbers (30; 4–20)

Line 12 allocates H1 (5 * sizeof(int), normally 20 bytes). The helper's arr points to H1; i iterates from 0 to 5 and initializes each element. On return, arr and i reach the end of their lifetime, but H1 survives and a receives its address.

```text
STACK main: a -> H1, b=NULL, n=5
HEAP H1: [0,11,22,33,44]
```

If allocation fails, main returns 1 before aliasing. I did not observe this path.

### Step 3 — b = a (34)

```text
STACK main: a ----+
                  +--> H1: [0,11,22,33,44] (HEAP)
            b ----+
            n=5
```

The pointer variables are separate, but their values refer to the same allocation. Main owns H1 and must release it exactly once; b is an alias, not a second independently owned allocation. No second array is created. I observed: `a=0x100d795a0 b=0x100d795a0 a[2]=22 b[2]=22`.

### Step 4 — free(a) (38)

```text
STACK main: a: dangling (former H1)
            b: dangling (former H1)
            n=5
HEAP H1: X (all five integer lifetimes ended)
```

The allocation is freed exactly once. Neither pointer is automatically set to NULL. The former address is historical information, not a guaranteed usable pointer value. In C, pointer values become indeterminate when the pointed-to object's lifetime ends.

### Step 5 — invalid accesses (40–45)

```text
Former H1 address: 0x100d795a0
Former element offsets (assuming 4-byte int):
  +0     +4     +8       +12       +16
  [X]    [X]    [X]      [X]       [X]
                read     write/read
                line 42  lines 44/45
```

Line 40 attempts to print a dangling pointer; this is not a portable safe operation. Line 42 reads former element 2; line 44 writes former element 3; line 45 reads former element 3. All occur after the allocation's lifetime ended and have undefined behaviour (C does not guarantee what happens). My Mac terminal printed:

```text
after free(a): b=0x100d795a0 (dangling)
reading b[2]=4
wrote b[3]=1234
```

I observed that the program continued running. Before free, b[2] was 22; after free, it printed 4. This shows that the old value cannot be relied on. I cannot determine exactly why it changed from the output alone. Printing 1234 does not mean the write was safe. The array was already freed. No explicit allocation remains unfreed on this path, but the program is unsafe. Main's local pointer lifetimes end at return if execution reaches it.

Correction to code (not applied): perform all accesses before free(a), then assign both a and b NULL. Do not free b separately.

## 5. crash_example.c

### Step 1 — main entry (24–25)

```text
STACK main: nums=NULL, n=0
HEAP: no explicit application allocations
```

### Step 2 — allocate_numbers(0) (30; 4–10)

```text
STACK main: nums=NULL, n=0
STACK allocate_numbers: n=0, arr=NULL, i=0
HEAP: no explicit application allocations
```

The condition n <= 0 is true. Line 10 returns NULL before malloc at line 12 is reached. The helper's local variables end; nums receives NULL again.

### Step 3 — NULL dereference (32)

```text
STACK main: nums=NULL, n=0
HEAP: no integer array allocated
nums[0] = 42 -> attempts to access an integer through NULL
                no live integer object exists at the target
```

Array indexing is defined in terms of pointer arithmetic and dereferencing. This operation has undefined behaviour. My Mac terminal printed:

```text
crash_example: deterministic NULL dereference (segmentation fault)
  requesting n=0
zsh: segmentation fault  ./crash_example
```

I observed a segmentation fault reported by the shell. I did not record the numeric exit status. Lines 34 and 36 were not reached in the observed execution. No integer array was allocated or leaked. There is no array ownership to transfer to main on this path. The process terminated abnormally rather than returning normally from main. The C language does not guarantee a segmentation fault for every NULL dereference.

Correction to code (not applied): check nums == NULL immediately after allocate_numbers and return an error before accessing nums[0]. A positive n alone does not eliminate allocation failure.

## 6. Critical review of AI-generated explanations

I used the source code and terminal output to identify the following problems in the earlier AI explanations. These are proposed corrections for me to independently review before submitting.

| Earlier AI explanation | Problem | Corrected model and evidence |
|---|---|---|
| “Each recursive function call has its own local variables,” with local_int, local_buf and marker grouped together by depth. | Incomplete: this can imply that all three variables persist across recursive calls. | I distinguish the lifetimes: only marker and the walk_stack parameters persist within each active recursive function call. dump_frame returns before recursion (lines 22–26), and line 28 calls it again. Identical entry/exit addresses demonstrate reuse, not continuous lifetime. |
| The stack frame address spacing is 64 bytes. | Misleading if generalized to every build or interpreted as a complete memory layout. | I observed 64-byte spacing on my Mac; my normal Holberton Linux execution showed 48-byte spacing. These are observed differences between corresponding addresses, not a universal C rule. |
| The pointer still contains the old address after free. | Useful as a conceptual picture but incomplete as a portable C statement. | I corrected the map to show that both aliases lose their valid target when free(a) ends the allocation's lifetime. The old address was printed in the observed run, but dangling pointer values are not safe to evaluate or rely on in C. |

## 7. Conclusion and verification status

From this exercise, I learned that the automatic local objects in these examples reach the end of their lifetimes when their functions return, while heap objects survive function return until deallocation. I also learned that copying a pointer does not copy its target, freeing a structure does not free the separate allocations referenced by its members, and a program can finish without crashing while still having memory errors.

I have included my Mac terminal output for all four programs alongside the AI-generated memory maps. I can identify the leak from the source code, not from normal terminal output. I cannot determine the exact stack layout or allocator behaviour from these logs alone. I still need to personally review the AI corrections before submission. No original C files or Makefile were changed.
