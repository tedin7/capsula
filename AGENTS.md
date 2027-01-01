# AGENTS.md — `capsula`

Guide for AI coding agents working in `tedin7/capsula`.

## Fast Orientation

1. Read `llms.txt` and `docs/ROADMAP.md` first for compact architecture context.
2. Run `blood map --sig` to inspect exported signatures without reading every file.
3. Check open issues (`https://github.com/tedin7/capsula/issues`) and `JOIN.md` before starting work.

## Constraints

- **Capabilities & safety:** Isolated C11 shim under ffi.linux; zero std.Unsafe in Blood code; injectable capsula.Fake backend
- **Never widen capabilities** or introduce `std.Unsafe` without explicit justification and maintainer approval.
- Keep changes minimal, scoped to a single issue, and covered by behavioral tests.
- Never commit secrets, real user IPs, keys, or private fixtures (use RFC 5737 documentation IPs and synthetic test keys).

## Verification Commands

```sh
blood check --all-errors
blood lint
BLOOD_NO_VERDICT_CACHE=1 blood test
```

See `CONTRIBUTING.md` for full PR checklist and `SECURITY.md` for security scope notes.
