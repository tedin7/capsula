# Contributing to `capsula`

Thanks for contributing to `capsula`! Contributions from both humans and coding agents are welcome. For a fast agent-ready prompt, see [`JOIN.md`](JOIN.md).

## Requirements

- [Blood](https://github.com/anomalyco/blood) toolchain `0.0.28` (verified in CI)
- Clang 16+ (to compile the Linux C11 shim)

## Project Layout

| Path | What Lives Here |
| :--- | :--- |
| `capsula.blood` | Fluent `Enclosure` builder, validation, two-phase `apply_mounts()` / `drop_privileges()` / `exec_clean()`, and `Backend`/`Linux`/`Fake` services. |
| `c/capsula_shim.c` | Minimal C11 New Mount API shim (`open_tree`, `move_mount`, `mount_setattr`, `unshare`, `tmpfs`, capability drop, `setresgid`/`setresuid`, `execve`). |
| `tests/linux_probe.c` | Root-only live Linux kernel integration probe (skipped cleanly when running unprivileged). |
| `capsula_tests.blood` | Deterministic `Fake` ordering/rollback tests + Linux `lookup_user`/error path tests + gated root integration test. |

## Local Checks

Use the fast dev loop while iterating, then run the full CI gate before opening a PR:

```sh
# Fast inner loop
blood check --all-errors
blood test --dev

# Full verification gate (matches CI)
blood check --all-errors
blood lint
BLOOD_NO_VERDICT_CACHE=1 blood test
```

## Guidelines

1. **Preserve capability boundaries:** Isolated C11 shim under ffi.linux; zero std.Unsafe in Blood code; injectable capsula.Fake backend for unprivileged tests. Do not add unnecessary capabilities, `unsafe`, or third-party dependencies.
2. **One focused change per PR:** Keep diffs minimal and add deterministic unit tests for behavior changes.
3. **Public hygiene:** Use a noreply Git commit email; never commit secrets, tokens, private paths, or personal data.
4. **Honest verification:** List the exact commands you ran in your PR description. If you did not run optional checks (root-only kernel tests, Android device builds, or WASM smoke tests), say so clearly.

## PR Checklist

- [ ] Focused diff addressing a single issue or feature
- [ ] `blood check --all-errors` passes
- [ ] `blood lint` reports 0 findings
- [ ] `BLOOD_NO_VERDICT_CACHE=1 blood test` passes
- [ ] Tests added/updated for new behavior or bug fixes
- [ ] Documentation (`README.md`, `docs/ROADMAP.md`, `llms.txt`) updated if public API or limits changed
- [ ] Contributions are licensed under MIT (see [`LICENSE`](LICENSE))
