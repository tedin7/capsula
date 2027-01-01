---
name: capsula
description: Use when building Linux mount-namespace sandboxes, propagation-safe open_tree/MS_PRIVATE enclosures, irreversible capability drops, UID/GID switching, or clean execve in Blood using capsula (tedin7/capsula).
---

# capsula

Linux mount-namespace enclosures (open_tree/move_mount/mount_setattr/tmpfs), irreversible capability drop, non-root UID/GID switching, and clean execve for Blood.

## Install

```sh
blood pkg add github:tedin7/capsula@v0.1.1 --name capsula --allow-ffi
```

- **Repository:** https://github.com/tedin7/capsula
- **Live demo & docs:** https://tedin7.github.io/capsula/
- **Package name:** `capsula`
- **Capabilities:** Isolated C11 shim under ffi.linux; zero std.Unsafe in Blood code; injectable capsula.Fake backend

## Quick API Map

| You need | You write |
| --- | --- |
| Record syscall order offline (no root) | `provide { capsula.Fake(rec.handle()) } { enc.apply()? }` |
| Two-phase mount + drop (for Landlock) | `enc.apply_mounts()?; /* sigillo */ enc.drop_privileges()?;` |
| Expose read-only bind tree safely | `.expose_ro("/srv/app", "/srv/app")` |
| Clean execve with explicit argv/envp | `capsula.exec_clean(path, argv.view_of(), envp.view_of())?` |
| Resolve passwd UID/GID | `let nobody = capsula.lookup_user("nobody")?` |

## Key Exports

- `capsula.blood`: `Enclosure`, `NsFlags`, `MountAttrs`, `ApplyReport`, `Error`, `Op`, `FakeState`, `FakeRecorder`, `Backend`, `Raw`, `Linux`, `Fake`, `lookup_user`, `exec_clean`

## Inspect Signatures & Verify

```sh
blood map --sig
blood check --all-errors
blood lint
BLOOD_NO_VERDICT_CACHE=1 blood test
```

## Docs

- `README.md` — full overview, examples, and limits
- `docs/ROADMAP.md` — current features and open expansion areas
- `SECURITY.md` — scope disclaimers and vulnerability reporting
- `llms.txt` — compact machine-readable index
