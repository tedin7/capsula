<p align="center">
  <a href="https://tedin7.github.io/capsula/">
    <img src="site/headline.png" alt="capsula — Linux mount-namespace enclosures (open_tree/move_mount/mount_setattr/tmpfs), irreversible capability drop, non-root UID/GID switching, and clean execve for Blood." width="838">
  </a>
</p>

<p align="center">
  <a href="https://tedin7.github.io/capsula/"><strong>Live Site &amp; Interactive Demo</strong></a> &middot;
  <a href="https://github.com/tedin7/capsula/actions/workflows/ci.yml">CI</a> &middot;
  <a href="docs/ROADMAP.md">Roadmap</a> &middot;
  <a href="CONTRIBUTING.md">Contributing</a> &middot;
  <a href="SECURITY.md">Security</a> &middot;
  <a href="llms.txt">llms.txt</a>
</p>

Linux mount-namespace enclosures (open_tree/move_mount/mount_setattr/tmpfs), irreversible capability drop, non-root UID/GID switching, and clean execve for Blood.

<p align="center">
  <a href="https://tedin7.github.io/capsula/">
    <picture>
      <source srcset="site/demo.webp" type="image/webp">
      <img src="site/headline.png" width="800" alt="capsula live demo preview">
    </picture>
  </a>
</p>

## Install

```sh
blood pkg add github:tedin7/capsula@v0.1.1 --name capsula --allow-ffi
```

## You Need | You Write

| You need | You write |
| --- | --- |
| Record syscall order offline (no root) | `provide { capsula.Fake(rec.handle()) } { enc.apply()? }` |
| Two-phase mount + drop (for Landlock) | `enc.apply_mounts()?; /* sigillo */ enc.drop_privileges()?;` |
| Expose read-only bind tree safely | `.expose_ro("/srv/app", "/srv/app")` |
| Clean execve with explicit argv/envp | `capsula.exec_clean(path, argv.view_of(), envp.view_of())?` |
| Resolve passwd UID/GID | `let nobody = capsula.lookup_user("nobody")?` |

## Agent Skill

```sh
npx skills add tedin7/capsula
```

## Help Build It

Pick a scoped task from [open issues](https://github.com/tedin7/capsula/issues) or paste into your coding agent:

```text
Clone https://github.com/tedin7/capsula, read AGENTS.md and JOIN.md, pick an open issue, and run blood check --all-errors and BLOOD_NO_VERDICT_CACHE=1 blood test before opening a PR.
```

---

## Capabilities and Safety Guarantees

- **Zero `std.Unsafe` in Blood code:** All Linux syscalls live inside the single C11 shim [`c/capsula_shim.c`](c/capsula_shim.c) (~300 lines, `-Wall -Wextra -Werror` clean, no external C libraries). Consuming packages grant FFI access explicitly with `allow_ffi: true`.
- **Propagation-safe `open_tree` cloning:** `capsula_open_tree` immediately marks each detached clone `MS_PRIVATE` (recursively when requested) via `mount_setattr(AT_EMPTY_PATH)`, preventing subsequent mounts inside the enclosure from propagating back into the host mount namespace even if trees are opened before `unshare(2)`.
- **Fail-closed validation and FD cleanup:** All paths and `tmpfs` modes are validated before the first backend call. On any mount failure, `Enclosure.apply_mounts()` closes every unconsumed tree descriptor without double-closing already-consumed ones.
- **Irreversible privilege drop order:** `capsula_drop_all_caps_and_switch_ids` drops the bounding capability set (`PR_CAPBSET_DROP` for caps `0..63`) first while still root, clears supplementary groups (`setgroups(0, NULL)`), switches real/effective/saved GID and UID via `setresgid`/`setresuid`, zeros effective/permitted/inheritable capabilities via `capset`, and optionally sets `PR_SET_NO_NEW_PRIVS`.
- **Offline dry-run testing:** Every operation goes through the injectable `capsula.Backend` service. `capsula.Fake` records the exact syscall sequence in memory with zero OS syscalls, letting you test ordering, validation, and rollback deterministically on any host.
- **Composable with Landlock (e.g. `sigillo`):** `apply_mounts()`, `drop_privileges()`, and `exec_clean()` are separate steps so callers can install Landlock rules between mounting, dropping privileges, and calling `execve`.

## Install

```sh
blood pkg add github:tedin7/capsula@v0.1.1 --name capsula --allow-ffi
blood pkg lock
```

Or in `package.blood`:

```blood
Dep {
    name: "capsula"
    source: .Git { url: "https://github.com/tedin7/capsula.git", tag: "v0.1.1" }
    allow_ffi: true
}
```

## Quickstart

### Offline test with `capsula.Fake`

```blood
let rec = capsula.FakeRecorder.new(capsula.FakeState.new())
defer rec.release()

let enc = capsula.Enclosure.new()
    .namespaces(capsula.NsFlags.standard())
    .mask_tmpfs("/srv/sandbox", 0o700, 16777216, false)
    .mask_file("/etc/shadow")
    .expose_ro("/srv/sandbox/app", "/srv/sandbox/app")
    .expose_rw("/srv/sandbox/work", "/srv/sandbox/work")
    .identity(65534, 65534)
    .workdir("/srv/sandbox/work")

let report = provide { capsula.Fake(rec.handle()) } {
    enc.apply()?
}
assert report.tree_mounts_applied == 2
assert report.privileges_dropped
```

### Real Linux enclosure (two-phase + `exec_clean`)

```blood
provide { capsula.Raw, capsula.Linux } {
    let nobody = capsula.lookup_user("nobody")?

    let enc = capsula.Enclosure.new()
        .namespaces(capsula.NsFlags.standard())
        .mask_tmpfs("/srv/sandbox", 0o755, 67108864, false)
        .expose_ro("/srv/sandbox/app", "/srv/sandbox/app")
        .expose_rw("/srv/sandbox/work", "/srv/sandbox/work")
        .identity(nobody.uid, nobody.gid)

    // 1. Mount namespace, tmpfs masks, and re-exposed trees while privileged.
    let _ = enc.apply_mounts()?

    // 2. Irreversibly drop bounding caps, switch UID/GID, zero capset, set NO_NEW_PRIVS.
    let _ = enc.drop_privileges()?

    // Optional: apply Landlock rules here (e.g. via `sigillo`).

    // 3. Replace the process image with an explicit argv and envp.
    let argv: Vec<str> = ["/srv/sandbox/app/worker", "--run"]
    let envp: Vec<str> = ["PATH=/usr/bin:/bin"]
    capsula.exec_clean("/srv/sandbox/app/worker", argv.view_of(), envp.view_of())?
}
```

## Limits

- **Linux 5.12+ required** for `open_tree`, `move_mount`, and `mount_setattr`.
- **Privileges required before drop:** `unshare(CLONE_NEWNS)` and mounting require `CAP_SYS_ADMIN` (or an unprivileged user namespace), and switching UID/GID requires `CAP_SETUID`/`CAP_SETGID`.
- **Directory vs. file helpers:** `expose_ro` and `expose_rw` create target mount points with `mkdir_p` and attach cloned directory trees with `move_mount`. `mask_file` bind-mounts `/dev/null` read-only onto an existing file; on Linux, `MOUNT_ATTR_RDONLY` sets `ST_RDONLY` on the mount and hides the original file contents (reads return EOF), while regular files on read-only tree mounts return `EROFS` on write.
- **No `fork()` wrapper:** Apply the enclosure in a dedicated child process before `exec_clean`.
- **No seccomp or Landlock built in:** Pair with a Landlock library such as `sigillo` for filesystem path rules after mount setup.
- **Platform support:** `package.blood` compiles `c/capsula_shim.c` on Linux only. `capsula.Fake` and the enclosure builder work on every platform for testing.

## Tests

```sh
blood check --all-errors
blood lint
blood test --release
```

When running as `root` on Linux, the test suite also compiles and executes [`tests/linux_probe.c`](tests/linux_probe.c) against the real kernel to verify `tmpfs` masking, `open_tree`/`move_mount` re-exposure with `MS_PRIVATE` propagation isolation, `EROFS` enforcement, `/dev/null` file masking, capability/UID/GID dropping via `/proc/self/status`, and clean `execve`.

## AI Assistance

This library, its C syscall shim, tests, and documentation were developed with AI assistance and verified directly against Blood `0.0.24` and Linux `6.12`.

## License

MIT. See [LICENSE](LICENSE).
