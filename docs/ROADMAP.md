# Roadmap — `capsula`

> Linux mount-namespace enclosures (open_tree/move_mount/mount_setattr/tmpfs), irreversible capability drop, UID/GID switch, and clean execve for Blood.

## What It Does Today

- Propagation-safe `open_tree` cloning with immediate recursive `MS_PRIVATE` via `mount_setattr`.
- Fail-closed path/mode validation and FD cleanup on mount failure without double-close.
- Irreversible privilege drop ordering (`PR_CAPBSET_DROP`, `setgroups(0, NULL)`, `setresgid`/`setresuid`, `capset`, `PR_SET_NO_NEW_PRIVS`).
- Composable with `sigillo` (Landlock) between `drop_privileges()` and `exec_clean()`.

**Capabilities & safety:** Isolated C11 shim under ffi.linux; zero std.Unsafe in Blood code; injectable capsula.Fake backend for unprivileged tests

### Repository Layout

| Path | Responsibility |
| :--- | :--- |
| `capsula.blood` | Fluent `Enclosure` builder, validation, two-phase `apply_mounts()` / `drop_privileges()` / `exec_clean()`, and `Backend`/`Linux`/`Fake` services. |
| `c/capsula_shim.c` | Minimal C11 New Mount API shim (`open_tree`, `move_mount`, `mount_setattr`, `unshare`, `tmpfs`, capability drop, `setresgid`/`setresuid`, `execve`). |
| `tests/linux_probe.c` | Root-only live Linux kernel integration probe (skipped cleanly when running unprivileged). |
| `capsula_tests.blood` | Deterministic `Fake` ordering/rollback tests + Linux `lookup_user`/error path tests + gated root integration test. |

## How We're Expanding It

### Ergonomic Composable Recipes

- Document and test end-to-end `capsula` + `sigillo` worker launcher patterns (mounting, dropping caps, applying Landlock, clean exec).

### Validation & Resource Limits

- Add helper validators for `tmpfs` size overflow, duplicate mount targets, and relative path rejection.
- Explore optional `rlimit` configuration before `exec_clean()`.

### Unprivileged User-Namespace Docs

- Document kernel sysctl constraints (`kernel.apparmor_restrict_unprivileged_userns` on Ubuntu 24.04+) for running enclosures without root.

## Contributing to This Roadmap

- Pick a scoped task from [open issues](https://github.com/tedin7/capsula/issues) or start a thread in [Discussions](https://github.com/tedin7/capsula/discussions).
- Coding agents can start immediately via [`JOIN.md`](../JOIN.md).
- See [`CONTRIBUTING.md`](../CONTRIBUTING.md) for local check, lint, and test steps.
