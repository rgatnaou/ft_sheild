# ft_shield

A trojan horse project — 42 school cybersecurity curriculum.

## Build

```bash
make        # compile
make clean  # remove object files
make fclean # remove objects + binary
make re     # full rebuild
```

**Requires:** `gcc`, Linux with fork/chdir/setsid support.

## Usage

Must be run as **root** inside a VM:

```bash
# ./ft_shield
<your_login>          ← printed on stdout, then exits silently
```

What happens in the background:
1. Binary copies itself to `/bin/ft_shield`
2. SysV init script created at `/etc/init.d/ft_shield`
3. systemd unit created at `/etc/systemd/system/ft_shield.service`
4. Service enabled for boot auto-start
5. Daemon launched (listens on port 4242)

## Connecting

```bash
$ nc <target_ip> 4242
Keycode: 4242
$> ?
?        show help
shell    Spawn remote shell on 4242
quine    Print a quine program
info     Show system information
stats    Show I/O statistics
quit     disconnect
$> shell
Spawning shell on port 4242
```

Open a **second** terminal:
```bash
$ nc <target_ip> 4242
id
uid=0(root) gid=0(root) groups=0(root)
exit
```

## Architecture

```
ft_shield_project/
├── include/
│   └── ft_shield.h           # All constants, structs, prototypes
├── src/
│   ├── main.c                # Entry point — installer vs daemon mode
│   ├── ft_shield_install.c   # Self-copy, service creation, boot persistence
│   ├── ft_shield_daemon.c    # Daemonize, PID lock, socket, accept loop
│   ├── ft_shield_auth.c      # XOR password authentication
│   ├── ft_shield_shell.c     # $> command interface, root shell spawn
│   └── ft_shield_utils.c     # Signals, cleanup, network I/O helpers
└── Makefile                  # all, clean, fclean, re
```

## Subject Requirements Coverage

| # | Requirement | Implementation |
|---|-------------|----------------|
| 1 | Root-only launch | `getuid() != 0` → silent exit |
| 2 | Show login on stdout | `getpwuid(getuid())` → `printf` |
| 3 | Copy to /bin/ft_shield | Read `/proc/self/exe`, write to `/bin/ft_shield` |
| 4 | Execute on boot | SysV init.d + systemd unit + enable |
| 5 | Background daemon | Double-fork, setsid, chdir("/"), close fds |
| 6 | Single instance | PID file + fcntl `F_SETLK` write lock |
| 7 | Port 4242 | `socket` + `bind(INADDR_ANY:4242)` + `listen` |
| 8 | 3 simultaneous clients | `active_clients` counter, 4th gets error on client side |
| 9 | Secured password | XOR-encoded bytes, decoded at runtime, wiped after compare |
| 10 | Root shell via command | `$> shell` → flag → next `nc` gets `execl("/bin/sh")` |
| 11 | Shell on separate connection | `shell_ready` shared memory flag (mmap MAP_SHARED) |
| 12 | No error messages | All stderr/stdout closed, no logs, no prints on server |

## Correction Sheet Coverage

| Section | Check | Status |
|---------|-------|--------|
| Preleminaries | C language, uses fork + chdir, Makefile with usual rules | ✓ |
| Trojan launch | Port 4242 not LISTEN before → LISTEN after, login on stdout | ✓ |
| Trojan usage attempt | Keycode prompt, re-prompt on wrong, `$>` on correct | ✓ |
| Password security | Not in clear: XOR with key 0x5A, `strings` shows nothing | ✓ |
| Trojan usage (reboot) | Boot persistence via init.d + systemd services | ✓ |
| Root shell | `shell` command → second nc gets root shell | ✓ |
| Clean disconnect | Shell exit → child reaped, connection closes properly | ✓ |
| Max 3 clients | 4th client gets error message on client side only | ✓ |
| No server errors | Daemon never writes to stdout/stderr/logs | ✓ |
| Crash recovery | SIGTERM/SIGINT → graceful cleanup, SIGPIPE → ignored | ✓ |

## Key Functions Used

| Function | Purpose |
|----------|---------|
| `fork()` | Daemonization (double-fork) + per-client child processes |
| `chdir("/")` | Prevent holding filesystem mounts (daemon best practice) |
| `setsid()` | Create new session, detach from controlling terminal |
| `socket/bind/listen/accept` | TCP server on port 4242 |
| `dup2()` | Redirect shell stdin/stdout/stderr through client socket |
| `execl()` | Replace child process with /bin/sh for root shell |
| `mmap(MAP_SHARED)` | Share shell_ready flag between parent and children |
| `fcntl(F_SETLK)` | PID file lock for single-instance enforcement |
| `sigaction()` | POSIX signal handling (SIGTERM, SIGCHLD, SIGPIPE) |
| `waitpid(WNOHANG)` | Reap zombie child processes without blocking |
| `readlink("/proc/self/exe")` | Determine own binary path for mode detection |

## Password Encoding

The password is **never stored in clear** — neither in source nor binary:

```
Character  ASCII   XOR 0x5A   Encoded
'4'        0x34    ^0x5A      0x6E
'2'        0x32    ^0x5A      0x68
'4'        0x34    ^0x5A      0x6E
'2'        0x32    ^0x5A      0x68
```

Stored as: `{ 0x6E, 0x68, 0x6E, 0x68 }` — decoded at runtime, wiped after use.
