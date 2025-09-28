# Moore Automaton Library

This project implements a C library for modeling and simulating **Moore automata**. The library provides functions to create, connect, control, and execute multiple automata in parallel.

---

## Library Overview

The library allows the user to manage Moore automata, where each automaton has a set of input and output signals, and a state represented as a set of bits. Automata can be connected to each other, operated step by step, and queried for outputs.

---

## Main Functions

**ma_connect**  
Connects consecutive input signals of one automaton (`a_in`) to consecutive output signals of another automaton (`a_out`). Existing connections are updated as needed.  
`int ma_connect(moore_t *a_in, size_t in, moore_t *a_out, size_t out, size_t num);`  
Returns: `0` on success, `-1` on error (invalid pointers, zero `num`, invalid input/output ranges, or memory allocation errors).

**ma_disconnect**  
Disconnects consecutive input signals of an automaton from any connected outputs, starting from the specified input index.  
`int ma_disconnect(moore_t *a_in, size_t in, size_t num);`  
Returns: `0` on success, `-1` on error (invalid pointer, zero `num`, or invalid input range).

**ma_set_input**  
Sets the values of unconnected input signals of an automaton. Signals that are connected to other automata are ignored.  
`int ma_set_input(moore_t *a, uint64_t const *input);`  
Returns: `0` on success, `-1` on error (automaton has no inputs or invalid pointers).

**ma_set_state**  
Sets the internal state of an automaton.  
`int ma_set_state(moore_t *a, uint64_t const *state);`  
Returns: `0` on success, `-1` on invalid pointer.

**ma_get_output**  
Returns a pointer to the current output signals of an automaton. The pointer remains valid until the automaton is deleted.  
`uint64_t const * ma_get_output(moore_t const *a);`  
Returns: pointer to output bits, or `NULL` if invalid pointer.

**ma_step**  
Performs one computation step for an array of automata. All automata update their states and outputs synchronously and in parallel.  
`int ma_step(moore_t *at[], size_t num);`  
Returns: `0` on success, `-1` if the array is invalid, contains NULL pointers, zero `num`, or memory allocation failed.

---

## Functional Requirements

- Input signals can be set via `ma_set_input` or connected to outputs of other automata.  
- Inputs with no assigned value are considered **undefined**.  
- Proper disconnection is ensured when removing or reconnecting automata to prevent "dangling" connections.  
- The library guarantees **basic memory safety**, ensuring data structures remain valid even after memory allocation failures.

---

## Implementation Details

- Implemented in C (C17 standard) and compiled into a shared object `libma.so`.  
- Compilation flags: `-Wall -Wextra -Wno-implicit-fallthrough -std=gnu17 -fPIC -O2`  
- Linking flags: `-shared -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=reallocarray -Wl,--wrap=free -Wl,--wrap=strdup -Wl,--wrap=strndup`  
- Wrapped memory functions are defined in the included `memory_tests.c`.  
- Designed to work under Linux and supports arbitrarily large automata, constrained only by system memory.  
- Valgrind checks confirm no memory leaks and consistent data structure states.

---

## Project Structure

- `ma.c` – main library implementation  
- `ma.h` – library header file  
- `memory_tests.c` – memory handling and tests  
- `Makefile` – build script to produce `libma.so` and example usage

---

## Example Usage

```c
#include "ma.h"

moore_t *automata[2];
// Initialize automata, set inputs, connect, and step
ma_step(automata, 2);
uint64_t const *output = ma_get_output(automata[0]);
```

This library provides a complete framework for simulating interconnected Moore automata with robust memory management and synchronous execution. This project is part of the university curriculum, and the files `ma_example.c`, `ma.h`, `memory_tests.h`, and `memory_tests.c` were provided by the university.

