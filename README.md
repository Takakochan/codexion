*This project has been created as part of the 42 curriculum by tkunugi.*

# Codexion

## Description

Codexion is a multithreaded C simulation of the classic **Dining Philosophers** problem, reskinned around a coding theme.

A number of **coders** sit around a shared, circular co-working space. In the middle there is a shared **Quantum Compiler**. On the table there are **USB dongles** — exactly as many dongles as coders. Each coder repeatedly cycles through three states:

- **compiling** — requires holding *two* dongles at once (one "left hand", one "right hand"), shared with the coder's two neighbors,
- **debugging**,
- **refactoring**, after which the coder immediately tries to compile again.

Because neighboring coders share a dongle, only one of any two neighbors can compile at a time — the exact same resource-contention shape as the original Dining Philosophers problem, just with dongles instead of forks and compiling instead of eating.

A coder who does not manage to *start* compiling within `time_to_burnout` milliseconds of the start of their last compile (or of the simulation, if they never compiled) **burns out**, which stops the whole simulation. The goal of the project is to let every coder compile `number_of_compiles_required` times each without anyone burning out — while avoiding deadlocks and starvation.

## Instructions

### Compilation

```sh
make        # builds the "codexion" binary
make re     # full rebuild
make clean  # removes object files
make fclean # removes object files and the binary
```

The project is compiled with `cc -Wall -Wextra -Werror -pthread`, no external library.

### Running

```sh
./codexion number_of_coders time_to_burnout time_to_compile time_to_debug time_to_refactor number_of_compiles_required dongle_cooldown scheduler
```

| Argument                       | Meaning                                                                                          |
|---------------------------------|---------------------------------------------------------------------------------------------------|
| `number_of_coders`               | Number of coders, and also the number of dongles.                                                |
| `time_to_burnout` (ms)           | Time since the start of a coder's last compile (or simulation start) after which they burn out.   |
| `time_to_compile` (ms)           | Time spent compiling. Both dongles are held for this whole duration.                             |
| `time_to_debug` (ms)             | Time spent debugging.                                                                            |
| `time_to_refactor` (ms)          | Time spent refactoring, after which the coder immediately tries to compile again.                 |
| `number_of_compiles_required`    | The simulation stops successfully once every coder has compiled at least this many times.         |
| `dongle_cooldown` (ms)           | After being released, a dongle stays unavailable for this long before it can be taken again.       |
| `scheduler`                      | `fifo` (first requester served first) or `edf` (earliest deadline — i.e. closest to burnout — served first). |

All arguments are mandatory and validated: a wrong argument count, a negative or non-numeric value, or a scheduler other than `fifo`/`edf` makes the program print an error and exit.

Example:

```sh
./codexion 5 800 200 200 200 7 200 fifo
```

Example output:

```
0 1 has taken a dongle
1 1 has taken a dongle
1 1 is compiling
201 1 is debugging
401 1 is refactoring
...
finished
```

or, if a coder burns out:

```
...
1204 3 burned out
```

### Tests

`make test` runs `tests/test_perser.sh` (exercises the argument parser in `parser.c` against valid and invalid inputs) followed by `tests/test_logic.sh` (black-box checks on the compiled binary's behavior: mutual exclusion between coders sharing a dongle, liveness under comfortable parameters, the `N == 1` edge case, and burnout-timing precision). `tests/test_codexion.sh` is a third, more extensive script covering the same ground plus scheduler comparisons and timestamp-ordering checks; it is not wired into `make test`, so run it directly (`./tests/test_codexion.sh`, or with a section name such as `death`/`finish`/`sched` to run just that part). All three are development helpers and are not part of the graded deliverable.

## Resources

- Dijkstra, E. W. — *Dining Philosophers Problem* (1965), the classic formulation this project is themed after.
- The **resource-hierarchy / consistent-ordering solution** to the Dining Philosophers problem, and **Coffman's conditions** for deadlock (mutual exclusion, hold-and-wait, no preemption, circular wait) — the acquisition order in `coder_hand` is a direct application of breaking the circular-wait condition.
- POSIX threads documentation: `man pthread_create`, `man pthread_mutex_lock`, `man pthread_cond_broadcast`, `man pthread_cond_timedwait`, `man gettimeofday`.
- **Earliest Deadline First (EDF)** scheduling, used here as one of the two dongle-arbitration policies (`scheduler` argument).

### AI usage

AI (Claude, via Claude Code) was used throughout this project's development and debugging, always with the actual behavior of the program checked against its explanation rather than taken on faith:

- Reviewing the multithreaded design in `dongle.c`, `heap.c`, `coder.c` and `eye.c` for concurrency bugs — deadlocks, starvation, and races around the shared `dongle->holder` state and the `someone_died` flag.
- Diagnosing concrete bugs found this way, including: a race where two coders could both believe they had been granted the same dongle, a self-deadlock inside the dongle-acquisition wait path, a memory leak caused by calling `exit()` from the monitor thread on burnout (which skipped the normal `pthread_join`/`free` cleanup in `main.c`), and the burnout log always reporting coder 1 regardless of who actually burned out.
- Verifying fixes empirically rather than just by reading the code: rebuilding and running many scenarios, checking memory with **Valgrind** (`--leak-check=full`) and thread issues with **Helgrind**, and using a temporarily instrumented build to log every dongle grant/release and check, offline, that mutual exclusion, the cooldown window, and FIFO ordering were never violated across dozens of stress runs.
- Reading this project's own PDF subject to check the implementation against its explicit requirements (Makefile flags, Norm compliance, the required log format, the allowed external functions, the required README sections).

## Blocking cases handled

- **Deadlock prevention (breaking the circular-wait condition).** A deadlock in the classic Dining Philosophers problem happens when every coder grabs their left dongle and then waits forever for their right one, forming a cycle. Codexion avoids this by always acquiring the **lower-numbered dongle first**: in `coder_hand` (`src/coder.c`), whichever of `left_hand`/`right_hand` has the smaller `dongle_id` is requested first. Because every coder follows the same global order, the "hold one resource while waiting for the next one in a cycle" pattern can never form — this is the standard resource-ordering fix for one of Coffman's four deadlock conditions (circular wait).
- **Starvation prevention.** Each dongle keeps a small wait queue (`t_queue`, at most 2 entries — exactly the number of coders that can ever want the same dongle) and grants it fairly through `pick_next` (`src/heap.c`), using either `fifo` (earliest request wins) or `edf` (the coder closest to burning out wins).
- **Cooldown handling.** `dongle_release` records `released_time`; `grant_next` refuses to grant a dongle until `dongle_cooldown` milliseconds have passed since that release, so a dongle genuinely stays unavailable for the required window.
- **Precise, correctly-attributed burnout detection.** A dedicated monitor thread (`eying_on` in `src/eye.c`) polls every 1 ms and, as soon as a coder crosses its burnout deadline, immediately prints the burnout line for **that exact coder** and flips a shared `someone_died` flag — it does not wait for other threads to notice first, so the message appears within a few milliseconds of the actual burnout. `is_he_burnedout` (`src/eye.c`) also exempts a coder that has already reached `number_of_compiles_required`: such a coder's thread has exited and its `last_compiled` will never be updated again, so without this exemption it would eventually look "stuck" and be reported as a false burnout even though it already succeeded.
- **Log serialization.** All standard output goes through `print_log` (`src/utils.c`) or the `write()` calls in `burned_out` (`src/eye.c`), both guarded by the session's `log_mutex`, so two coders' log lines (or a log line and the burnout line) never interleave on the same line.
- **The single-coder (`N == 1`) edge case.** With one coder, both hands point at the *same* single dongle. The second `dongle_take` on that dongle recognizes it is already held by the calling coder itself and, since that can never resolve, simply waits for the simulation to end rather than deadlocking — the coder correctly burns out instead of hanging forever.

## Thread synchronization mechanisms

- **One thread per coder** (`pthread_create` in `start_end_session`, `src/main.c`) plus **one monitor thread** running `eying_on`. All threads are `pthread_join`-ed before the session's memory is freed.
- **Per-dongle mutex** (`t_dongle.mutex`): every read or write of `dongle->holder` and its wait queue (`dongle->que`) happens while this mutex is held, in `dongle_take`, `dongle_release`, and `grant_next`. This is what actually enforces "only one coder holds a given dongle at a time."
- **Per-dongle condition variable** (`t_dongle.condition`): declared and signaled with `pthread_cond_broadcast` whenever a dongle is released or granted, so that any thread that *is* waiting on it (directly, or indirectly through code built on top of it) can be woken up. The current waiting loop in `dongle_wait` (`src/dongle.c`) waits by repeatedly unlocking `dongle->mutex`, sleeping for a short slice (`usleep`), and relocking it, rather than calling `pthread_cond_wait`/`pthread_cond_timedwait` directly — this still lets other threads make progress while one is waiting, at the cost of polling instead of being woken up immediately.
- **Session-wide mutex** (`t_session.session_mutex`): protects state shared across *all* coders and the monitor — `someone_died`, each coder's `last_compiled` and `compile_count`. Every read of `someone_died` used to decide whether to keep working (in `coder_workflow`, `dongle_take`, `dongle_wait`, `is_he_burnedout`, `print_log`) goes through this same mutex, which is what makes "stop eversyone once a burnout is detected" race-free: a coder can never observe a half-written state.
- **Log mutex** (`t_session.log_mutex`): serializes all terminal output, as described above.
- **How a race is avoided, concretely:** when the monitor thread flips `someone_died` to `1` inside `session_mutex`, every coder thread's next check of that same flag (guarded by the same mutex) is guaranteed to see the update; a coder blocked inside `dongle_wait` also re-checks `someone_died` (under `session_mutex`) every time it wakes from its sleep slice, so it converges on stopping within one polling interval instead of spinning or hanging.
