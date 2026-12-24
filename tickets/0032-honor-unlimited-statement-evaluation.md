# Honor unlimited evaluation for arithmetic statements

At commit `898c13a`, `jbocc --run --no-loop-limit` still rejects a
finite program once it evaluates more than 1,048,576 arithmetic
statements. Commune hit the ceiling while running RFC 7914 scrypt
interoperability fixtures. The following standalone reproducer uses
only a loop and scalar assignments.

```jbo
tally = 0.
cabna tally < 1048576 gasnu
    tally = tally + 1.
fanmo cabna.
tally.
```

Run `jbocc --run --no-loop-limit repro.jbo`. The existing compiler
exits with `too many statements`. The expected result is a successful
exit and one line containing `1048576`.

`compile_math` in `src/arithmetic.c` combines the unconditional
cumulative evaluation counter with a separate `reserve_instruction()`
check. The scalar loop replays the same assignment without emitting
one instruction for each evaluation. Keep the instruction storage
check independent of the evaluation budget. Ticket 0031 already
tracks the operator-overload ceiling.

## Acceptance criteria

- Skip the cumulative arithmetic-statement budget under
  `--no-loop-limit` and retain it in bounded mode.
- Preserve the emitted instruction capacity check, allocation failure
  handling, and existing recursion and loop nesting guards.
- Add a CLI regression for the reproducer and verify that bounded
  execution of the same source still fails at an evaluation limit.
- If feasible, add a focused bounded-mode check that reaches the
  statement cap before the loop iteration cap, so the test covers
  both guards independently.
- Update the option help and evaluator documentation to describe
  which evaluation budgets the flag relaxes.
