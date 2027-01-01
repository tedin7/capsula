# Security Policy — `capsula`

## Scope & Guarantees

- Zero `std.Unsafe` in Blood code; Linux New Mount API syscalls live in `c/capsula_shim.c` (`-Wall -Wextra -Werror`).
- Detached `open_tree` clones are immediately marked recursively `MS_PRIVATE` via `mount_setattr(AT_EMPTY_PATH)` to prevent mount propagation back to the host.
- Fail-closed validation and FD cleanup guarantee unconsumed tree descriptors are closed without double-closing.
- Irreversible drop order: `PR_CAPBSET_DROP` (0..63) -> `setgroups(0, NULL)` -> `setresgid`/`setresuid` -> `capset=0` -> optional `PR_SET_NO_NEW_PRIVS`.

## Reporting a Vulnerability

Please **do not** open a public GitHub issue for security vulnerabilities.

Instead, report vulnerabilities privately via **GitHub Security Advisories** on this repository:
`https://github.com/tedin7/capsula/security/advisories/new`

Include:
- Affected version / commit SHA
- Minimal reproduction steps or test case
- Expected vs. actual behavior and impact assessment

We aim to acknowledge reports within 72 hours and coordinate a fix before public disclosure.

## Supported Versions

Only the latest release tag (`v0.1.1`) and `main` branch receive security fixes.
