# `log.c` — Line-by-Line README

> **⚠️ WARNING — This file is a Linux rootkit / persistent backdoor named `ft_shield`.**  
> It requires root privileges to run. It installs itself as a persistent system service,
> listens on a TCP port, and provides an authenticated remote shell to the attacker.  
> This README is provided for **educational / malware-analysis purposes only.**

---

## Table of Contents

1. [High-Level Summary](#high-level-summary)
2. [Imported Headers & Functions](#imported-headers--functions)
3. [Macros & Constants](#macros--constants)
4. [Data Structures](#data-structures)
5. [Global Variables & Obfuscated Strings](#global-variables--obfuscated-strings)
6. [Function Reference (line-by-line)](#function-reference-line-by-line)
7. [Program Flow](#program-flow)

---

## High-Level Summary

`log.c` implements a self-installing, self-replicating, persistent TCP backdoor for Linux.

| Capability | Detail |
|---|---|
| Persistence | Installs as a SysV init script **and** a systemd unit |
| Self-replication | Writes its own source to `/tmp/.hidden/log.c`, compiles it with GCC, copies binary to `/bin/ft_shield` |
| Remote access | Listens on a TCP port, authenticates with a XOR-obfuscated password, then offers an interactive command menu or a full root shell |
| Obfuscation | All sensitive strings (paths, commands, port, password) are stored as XOR-encoded byte arrays and decoded at runtime |
| Stealth | Daemonizes itself (double-fork), redirects stdio to `/dev/null`, uses a PID lock file |

---

## Imported Headers & Functions

### `#include <stdlib.h>` (line 2)
Standard library. Functions used:
- `malloc(size)` — allocates heap memory (used everywhere to decode strings)
- `free(ptr)` — releases heap memory
- `exit(code)` — terminates the process
- `getenv(name)` — read environment variable (imported but not explicitly called)
- `atoi(str)` — converts ASCII string to integer (used to decode port number, buffer size, password length)

### `#include <string.h>` (line 3)
String utilities. Functions used:
- `memset(ptr, val, n)` — fills memory with a value (used to zero-out password buffers before freeing)
- `strcmp(a, b)` — compares two strings (used in command loop and password check)
- `strlen(s)` — string length (imported; not directly visible in user code)
- `strncpy(dst, src, n)` — bounded string copy (imported; not directly visible)

### `#include <stdio.h>` (line 4)
Standard I/O. Functions used:
- `printf(fmt, ...)` — print to stdout (imported; not directly called)
- `snprintf(buf, size, fmt, ...)` — safe formatted print into a buffer (used in log and stats)
- `sprintf(buf, fmt, ...)` — formatted print (imported)
- `fprintf(fp, fmt, ...)` — print to file stream (used in `ft_quine` to write source)
- `fopen(path, mode)` — opens a file as a stream (used in `ft_quine`)
- `fclose(fp)` — closes a file stream

### `#include <unistd.h>` (line 5)
POSIX API. Functions used:
- `fork()` — creates a child process (daemonization, per-client process, shell execution)
- `execl(path, arg0, ...)` — replaces the process image with another program (used to exec the installed binary)
- `execv(path, argv[])` — exec with argv array (used in silent exec helper)
- `chdir(path)` — changes working directory (daemon changes to `/`)
- `close(fd)` — closes a file descriptor
- `dup2(old, new)` — duplicates a file descriptor (redirects stdin/stdout/stderr)
- `getuid()` — returns the real user ID (checks for root at startup)
- `read(fd, buf, n)` — reads raw bytes from a file descriptor
- `write(fd, buf, n)` — writes raw bytes to a file descriptor
- `readlink(path, buf, n)` — reads the target of a symlink (used to find `/proc/self/exe`)
- `setsid()` — creates a new session (used during daemonization)
- `access(path, mode)` — checks file accessibility (used to find `systemctl`)
- `usleep(us)` — microsecond sleep (used when killing old daemon)
- `_exit(code)` — immediate exit without flushing buffers (used in child processes)

### `#include <sys/types.h>` (line 6)
Type definitions:
- `pid_t` — process ID type
- `ssize_t` — signed size type (return value of `read`/`write`)
- `uid_t` — user ID type

### `#include <sys/socket.h>` (line 7)
BSD sockets. Functions used:
- `socket(domain, type, protocol)` — creates a socket
- `bind(fd, addr, len)` — binds the socket to an address/port
- `listen(fd, backlog)` — marks socket as passive (listening)
- `accept(fd, addr, len)` — accepts a new client connection
- `send(fd, buf, len, flags)` — sends data over a socket
- `recv(fd, buf, len, flags)` — receives data from a socket
- `setsockopt(fd, level, opt, val, len)` — sets socket options (SO_REUSEADDR)

### `#include <netinet/in.h>` (line 8)
Internet address structures:
- `struct sockaddr_in` — IPv4 socket address (family, port, IP)
- `htons(port)` — converts host byte order → network byte order (16-bit port)
- `htonl(addr)` — converts host byte order → network byte order (32-bit address)
- `INADDR_ANY` — constant meaning "listen on all interfaces"

### `#include <signal.h>` (line 9)
Signal handling. Functions used:
- `sigaction(sig, act, old)` — installs a signal handler with full control
- `sigemptyset(set)` — initializes an empty signal set
- `kill(pid, sig)` — sends a signal to a process (used to kill old daemon instance)
- `SIGTERM`, `SIGINT`, `SIGCHLD`, `SIGPIPE` — signal numbers handled
- `SA_RESTART` — flag: restart syscalls interrupted by signal
- `SA_NOCLDWAIT` — flag: don't create zombie children

### `#include <sys/wait.h>` (line 10)
Process waiting. Functions used:
- `waitpid(pid, status, options)` — waits for a specific child process
- `WNOHANG` — option: return immediately if no child has exited (imported but not used directly)

### `#include <fcntl.h>` (line 11)
File control. Functions used:
- `open(path, flags, mode)` — opens/creates a file by path
- `O_RDONLY`, `O_WRONLY`, `O_RDWR` — open-mode flags
- `O_CREAT`, `O_APPEND`, `O_TRUNC` — creation/truncation flags
- `fcntl(fd, cmd, ...)` — file descriptor control; used with `F_SETLK` to place a write lock (single-instance check)

### `#include <errno.h>` (line 12)
Error codes. Values used:
- `errno` — global error variable set by failing syscalls
- `EINTR` — error: syscall interrupted by a signal (handled in send/recv loops)
- `EAGAIN` — error: resource temporarily unavailable (imported)

### `#include <pwd.h>` (line 13)
Password database. Functions used:
- `getpwuid(uid)` — looks up a user's entry by UID, returning a `struct passwd`
- `struct passwd` — contains `pw_name` (username string); used to log who ran commands

### `#include <sys/stat.h>` (line 14)
File metadata. Functions used:
- `chmod(path, mode)` — changes file permissions (makes binary executable)
- `mkdir(path, mode)` — creates a directory
- `stat(path, buf)` — queries file metadata (imported)
- `umask(mask)` — sets the file-creation mask (set to 0 in daemon)

### `#include <sys/mman.h>` (line 15)
Memory mapping. Functions used:
- `mmap(addr, len, prot, flags, fd, offset)` — maps memory; used with `MAP_SHARED | MAP_ANONYMOUS` to create shared memory between the parent daemon and child processes (tracks active clients, byte counters)
- `munmap(addr, len)` — unmaps the shared memory on cleanup
- `MAP_SHARED` — mapping is shared between processes
- `MAP_ANONYMOUS` — not backed by a file (pure RAM)

### `#include <limits.h>` (line 16)
Limits:
- `PATH_MAX` — maximum path length (used for `exe_path` and `resolved_install` buffers)

### `#include <time.h>` (line 17)
Time functions:
- `time(t)` — returns current time (imported; not directly called in visible code)

---

## Macros & Constants

```c
#define XOR_KEY          0x2A   // line 19 — the XOR byte (42) used to encode/decode all strings
#define ENCODED_PASS_LEN 4      // line 20 — length of the hardcoded password (4 chars)
```

---

## Data Structures

### `t_shared_state` (lines 22–28)
Shared memory block visible to all forked child processes:
```c
typedef struct s_shared_state {
    int       shell_ready;        // flag: next connection gets a raw shell (no auth menu)
    int       active_clients;     // count of currently connected clients
    long long total_bytes_sent;   // cumulative bytes sent to all clients
    long long total_bytes_recv;   // cumulative bytes received from all clients
} t_shared_state;
```

### `t_daemon` (lines 30–38)
Global daemon state:
```c
typedef struct s_daemon {
    int            listen_socket;  // file descriptor of the TCP listening socket
    int            is_running;     // main loop flag; set to 0 by SIGTERM/SIGINT handler
    int            pid_fd;         // file descriptor of the PID lock file
    pid_t          daemon_pid;     // PID of the daemon process itself
    t_shared_state *shared;        // pointer to the mmap'd shared memory block
    int            attempts;       // (reserved; not used in visible code)
} t_daemon;
```

---

## Global Variables & Obfuscated Strings

All sensitive strings are XOR-encoded with key `0x2A`. They are decoded at runtime via
`ft_shield_decrypt()`. Comments below show the decoded value.

| Variable | Lines | Decoded Value |
|---|---|---|
| `g_daemon` | 40–47 | Global daemon state, zero-initialized |
| `SHIELD_PORT` | 50 | TCP port the backdoor listens on |
| `MAX_CLIENTS` | 52 | Maximum simultaneous clients |
| `BUFFER_SIZE` | 54 | Input buffer size for command loop |
| `PASSWORD_MAX_LEN` | 56 | Maximum password buffer length |
| `INSTALL_PATH` | 58 | `/bin/ft_shield` — install destination |
| `SERVICE_PATH` | 60 | `/etc/init.d/ft_shield` — SysV service script path |
| `SYSTEMD_PATH` | 62 | `/etc/systemd/system/ft_shield.service` — systemd unit path |
| `PID_FILE` | 64 | `/var/run/ft_shield.pid` — lock/PID file |
| `LOG_FILE` | 66 | `/var/log/.ft_shield.log` — action log file |
| `DEFAULT_SHELL` | 68 | `/bin/sh` — shell used for command execution |
| `g_init_script` | 70 | Full SysV init script content (951 bytes) |
| `g_systemd_unit` | 72 | Full systemd unit file content (196 bytes) |
| `g_encoded_pass` | 74 | XOR-encoded 4-character password |
| `g_help_text` | 76 | Help menu text shown to authenticated clients |
| `g_quine_program` | 78 | Quine C source template (self-reproduction code) |
| `g_info_msg` | 80 | Info message shown on `info` command |
| `prompt` | 82 | The prompt string sent to the client |
| `shell_msg` | 84 | Message sent when shell mode is activated |
| `unknown_msg` | 86 | "Unknown command" error message |
| `shell` / `help` / `quine` / `info` / `stats` / `quit` | 88–98 | Decoded command keywords |
| `question_mark` | 100 | `?` — alias for the `help` command |
| `keycode` | 102 | Password prompt string sent to client |
| `nul` | 104 | `/dev/null` |
| `self_exe` | 106 | `/proc/self/exe` — path to the running binary |
| `chdir_root` | 109 | `/` |
| `tmp_hidden` | 112 | `/tmp/.hidden` |
| `tmp_hidden_logc` | 115 | `/tmp/.hidden/log.c` |
| `gcc_cmd` | 118 | `gcc /tmp/.hidden/log.c -o /bin/ft_shield` |
| `etc_systemd` | 121 | `/etc/systemd` |
| `etc_systemd_sys` | 124 | `/etc/systemd/system` |
| `bin_systemctl` / `usr_bin_systemctl` / `str_systemctl` | 127–133 | Paths/name of `systemctl` |
| `str_daemon_reload` / `str_enable` / `str_ft_shield` | 136–142 | `systemctl` subcommand strings |
| `max_clients_msg` | 145 | "ft_shield: Maximum clients reached." |
| `rgatnaou` | 148 | `rgatnaou\n` (anagram of "guarantor"; likely a marker string printed on install) |
| `code_open` / `code_close` | 151–154 | C array wrapper strings used when writing the quine source |
| `stats_format` | 157 | Printf format string for the `stats` command |

---

## Function Reference (line-by-line)

---

### `ft_shield_signal_handler(int sig)` — line 159
```c
void ft_shield_signal_handler(int sig)
```
**Purpose:** Handles `SIGTERM` and `SIGINT`.  
**Line 161:** `(void)sig` — suppresses unused-parameter warning.  
**Line 162:** Sets `g_daemon.is_running = 0` to break the main accept loop gracefully.

---

### `ft_shield_sigchld_handler(int sig)` — line 165
```c
void ft_shield_sigchld_handler(int sig)
```
**Purpose:** Handles `SIGCHLD` (child process exit).  
**Lines 168–169:** Decrements `active_clients` in shared memory when a client child exits.

---

### `ft_shield_setup_signals()` — line 172
```c
int ft_shield_setup_signals(void)
```
**Purpose:** Registers all signal handlers.

| Lines | What happens |
|---|---|
| 174–185 | Sets `SIGTERM` and `SIGINT` to call `ft_shield_signal_handler` |
| 187–192 | Sets `SIGCHLD` to call `ft_shield_sigchld_handler` with `SA_RESTART | SA_NOCLDWAIT` |
| 194–199 | Sets `SIGPIPE` to `SIG_IGN` (ignore broken-pipe, common with network connections) |

Returns `0` on success, `-1` on failure.

---

### `ft_shield_decrypt(data, len)` — line 204
```c
char* ft_shield_decrypt(const unsigned char *data, size_t len)
```
**Purpose:** Core obfuscation decoder.  
**Line 209:** `malloc(len + 1)` — allocates buffer for decoded string.  
**Lines 212–214:** XORs each byte with `XOR_KEY` (0x2A).  
**Line 216:** Null-terminates the result.  
Returns a heap-allocated decoded string. **Caller must `free()` it.**

---

### `ft_shield_cleanup()` — line 220
```c
void ft_shield_cleanup(void)
```
**Purpose:** Releases all daemon resources on shutdown.

| Lines | What happens |
|---|---|
| 222–226 | Closes the listening socket if open |
| 228–231 | Closes the PID file descriptor |
| 233–237 | Decodes PID file path, calls `unlink()` to delete it |
| 239–243 | Calls `munmap()` to release shared memory |

---

### `ft_shield_log_action(action)` — line 246
```c
void ft_shield_log_action(const char *action)
```
**Purpose:** Appends a timestamped entry to the hidden log file.

| Lines | What happens |
|---|---|
| 257 | `getpwuid(getuid())` — looks up the current user's name |
| 259 | `snprintf()` formats `"[ username ] action\n"` |
| 264–266 | Decodes log file path, opens it with `O_WRONLY | O_CREAT | O_APPEND` (creates if absent, appends) |
| 271 | `write()` appends the line |

---

### `ft_shield_send(fd, data, len)` — line 275
```c
int ft_shield_send(int fd, const char *data, size_t len)
```
**Purpose:** Reliably sends all `len` bytes to a socket.

| Lines | What happens |
|---|---|
| 281–293 | Loop calling `send()` until all bytes are sent; retries on `EINTR` |
| 294–295 | Updates `total_bytes_sent` in shared memory |

Returns total bytes sent, or `-1` on error.

---

### `ft_shield_recv(fd, buf, size)` — line 299
```c
int ft_shield_recv(int fd, char *buf, size_t size)
```
**Purpose:** Receives up to `size-1` bytes from a socket, null-terminates the buffer.  
**Line 311–312:** Updates `total_bytes_recv` in shared memory.  
Returns byte count, `0` on `EINTR`, `-1` on error.

---

### `ft_shield_command_loop(client_fd)` — line 316
```c
void ft_shield_command_loop(int client_fd)
```
**Purpose:** Interactive command menu for authenticated clients.

Decodes all command keywords (lines 318–328), then enters a loop:

| Command | Action |
|---|---|
| `?` | Sends help text |
| `shell` | Sets `shell_ready = 1`, sends shell message, logs, **breaks** (next connection gets raw shell) |
| `quine` | Sends the quine program source |
| `info` | Sends informational message |
| `stats` | Sends byte counters from shared memory |
| `quit` | Breaks the loop (disconnects) |
| *(anything else)* | Sends "Unknown command" |

Every valid command is logged via `ft_shield_log_action()`. The prompt is re-sent after each command.

---

### `ft_shield_root_shell(client_fd)` — line 417
```c
void ft_shield_root_shell(int client_fd)
```
**Purpose:** Provides a fully interactive root shell over the network connection.

| Lines | What happens |
|---|---|
| 422–436 | Receives a line of input, strips trailing newline |
| 439 | Logs the command |
| 446–463 | `fork()` + `dup2()` to redirect the child's stdin/stdout/stderr to the client socket, then `execl("/bin/sh", "/bin/sh", "-c", cmd, NULL)` to execute it |
| 463 | Parent waits with `waitpid()` |

---

### `ft_shield_decode_password(out, max_len)` — line 469
```c
void ft_shield_decode_password(char *out, int max_len)
```
**Purpose:** Decodes the hardcoded password into `out`.  
Calls `ft_shield_decrypt(g_encoded_pass, 5)` then copies at most `ENCODED_PASS_LEN` (4) characters.

---

### `ft_shield_verify_password(input)` — line 489
```c
int ft_shield_verify_password(const char *input)
```
**Purpose:** Compares user-supplied input against the decoded password.

| Lines | What happens |
|---|---|
| 491–492 | Decodes `PASSWORD_MAX_LEN` string, converts to int with `atoi()` |
| 500 | Calls `ft_shield_decode_password()` |
| 502 | `strcmp()` comparison |
| 504 | `memset()` zeroes the decoded password buffer (anti-forensics) |

Returns `1` if password matches, `0` otherwise.

---

### `ft_shield_authenticate(client_fd)` — line 509
```c
int ft_shield_authenticate(int client_fd)
```
**Purpose:** Prompts the client for a password, allowing 3 attempts.

| Lines | What happens |
|---|---|
| 520–548 | Loop up to 3 times: send the `keycode` prompt, receive input, strip newlines, call `ft_shield_verify_password()` |
| 543 | On success, zeroes buffer and returns `1` |
| 546–547 | On failure, zeroes buffer and increments attempt counter |

Returns `1` on success, `0` after 3 failures.

---

### `ft_shield_daemonize()` — line 553
```c
int ft_shield_daemonize(void)
```
**Purpose:** Converts the process into a proper Unix daemon using the double-fork technique.

| Lines | What happens |
|---|---|
| 559–563 | First `fork()`: parent exits with `_exit(0)` |
| 565–566 | `setsid()` — creates a new session, detaches from the terminal |
| 568–572 | Second `fork()`: session leader exits, grandchild cannot acquire a terminal |
| 574–582 | `chdir("/")` — avoids holding a mount point |
| 584 | `umask(0)` — don't restrict file creation permissions |
| 586–588 | Close stdin/stdout/stderr |
| 590–600 | Reopen all three to `/dev/null` via `dup2()` |

---

### `ft_shield_check_single_instance()` — line 605
```c
int ft_shield_check_single_instance(void)
```
**Purpose:** Ensures only one daemon runs at a time using a PID file with a write lock.

| Lines | What happens |
|---|---|
| 612–616 | Opens (or creates) the PID file |
| 620–629 | Uses `fcntl(F_SETLK)` to place an exclusive write lock — fails immediately if another instance holds it |
| 632–636 | `ftruncate()` clears the file |
| 638–671 | Manually converts `getpid()` to decimal string (no `sprintf`) and writes it to the file |

Returns the open file descriptor (lock is held for the daemon's lifetime), or `-1` on failure.

---

### `ft_shield_init_shared()` — line 682
```c
int ft_shield_init_shared(void)
```
**Purpose:** Creates anonymous shared memory visible to all forked children.  
**Line 684–691:** `mmap(NULL, sizeof(t_shared_state), PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0)`  
**Lines 699–702:** Zeroes all counters.  
Returns `0` on success, `-1` on failure.

---

### `ft_shield_create_socket()` — line 707
```c
int ft_shield_create_socket(void)
```
**Purpose:** Creates and binds the TCP listening socket.

| Lines | What happens |
|---|---|
| 712 | Decodes the port number string |
| 714 | `socket(AF_INET, SOCK_STREAM, 0)` — creates a TCP socket |
| 722 | `setsockopt(SO_REUSEADDR)` — allows re-binding the port quickly after restart |
| 729–732 | Fills `sockaddr_in`: listens on all interfaces, converts port with `htons(atoi(port))` |
| 735 | `bind()` |
| 741 | `listen(fd, 5)` — backlog of 5 pending connections |

Returns the socket fd, or `-1` on failure.

---

### `ft_shield_handle_client(client_fd)` — line 750
```c
void ft_shield_handle_client(int client_fd)
```
**Purpose:** Routes a new connection to either raw shell or auth menu.

| Lines | What happens |
|---|---|
| 752–755 | If `shell_ready == 1`: clears flag, enters `ft_shield_root_shell()` directly (no auth) |
| 759–760 | Otherwise: authenticate first, then enter `ft_shield_command_loop()` |

---

### `ft_shield_daemon_start()` — line 764
```c
void ft_shield_daemon_start(void)
```
**Purpose:** Main daemon entry point.

| Lines | What happens |
|---|---|
| 772–773 | `ft_shield_daemonize()` — background the process |
| 775 | Decode `MAX_CLIENTS` |
| 777–779 | `ft_shield_check_single_instance()` — exit silently if already running |
| 781–782 | `ft_shield_setup_signals()` |
| 784–785 | `ft_shield_init_shared()` |
| 787–789 | `ft_shield_create_socket()` |
| 791–792 | Set `is_running = 1`, record PID |
| 794–841 | **Main accept loop:** `accept()` new connections; if max clients exceeded, send error and close; otherwise `fork()` a child that calls `ft_shield_handle_client()` |
| 840–841 | `ft_shield_cleanup()`, `_exit(0)` |

---

### `ft_quine()` — line 844
```c
int ft_quine(void)
```
**Purpose:** Self-replication — writes this program's own source to disk and recompiles it.

| Lines | What happens |
|---|---|
| 848–852 | Decodes `/tmp/.hidden`, `/tmp/.hidden/log.c`, the gcc command, and array-wrapper strings |
| 855–856 | `mkdir("/tmp/.hidden", 0755)` |
| 857–858 | `fopen("/tmp/.hidden/log.c", "w")` |
| 865 | `fprintf()` writes `unsigned char code[] = {\n    ` opener |
| 866–872 | Loops through the embedded `code[]` array writing each byte as `0xNN, ` (12 per line) |
| 873 | Writes `};\n\n` closer |
| 876–878 | Writes raw binary bytes of `code[]` (the rest of the source) |
| 881 | `system(gcc)` — compiles `/tmp/.hidden/log.c` → `/bin/ft_shield` |
| 885 | `chmod("/bin/ft_shield", 0755)` |

---

### `ft_shield_create_service()` — line 891
```c
int ft_shield_create_service(void)
```
**Purpose:** Writes a SysV init script to `/etc/init.d/ft_shield`.  
Decodes `SERVICE_PATH` and `g_init_script`, opens the file with `O_CREAT | O_TRUNC`, writes 951 bytes, sets permissions to `0755`.

---

### `ft_shield_create_systemd_service()` — line 918
```c
int ft_shield_create_systemd_service(void)
```
**Purpose:** Writes a systemd unit file to `/etc/systemd/system/ft_shield.service`.  
Also `mkdir`s `/etc/systemd` and `/etc/systemd/system` if they don't exist.  
Decodes `SYSTEMD_PATH` and `g_systemd_unit`, writes 196 bytes.

---

### `ft_shield_exec_silent(path, argv[])` — line 953
```c
void ft_shield_exec_silent(const char *path, char *const argv[])
```
**Purpose:** Runs a command with stdin/stdout/stderr redirected to `/dev/null` (silent execution).  
Uses `fork()` + `dup2()` + `execv()`. Parent waits with `waitpid()`.

---

### `ft_shield_enable_service()` — line 980
```c
int ft_shield_enable_service(void)
```
**Purpose:** Enables the systemd service so it starts on boot.  
Checks for `systemctl` at `/bin/systemctl` or `/usr/bin/systemctl`.  
Calls `ft_shield_exec_silent` twice: once for `systemctl daemon-reload`, once for `systemctl enable ft_shield`.

---

### `ft_shield_stop_old_daemon()` — line 1027
```c
void ft_shield_stop_old_daemon(void)
```
**Purpose:** Kills any previously running instance before installing the new one.  
Reads the PID from `/var/run/ft_shield.pid`, parses it as an integer, calls `kill(old_pid, SIGTERM)`, sleeps 500ms, then `unlink`s the PID file.

---

### `ft_shield_install()` — line 1067
```c
int ft_shield_install(void)
```
**Purpose:** First-run installation sequence.

| Lines | What happens |
|---|---|
| 1073–1075 | Prints the `rgatnaou` marker string to stdout |
| 1078 | `ft_quine()` — self-replicate and compile to `/bin/ft_shield` |
| 1083 | `ft_shield_create_service()` — write SysV init script |
| 1084 | `ft_shield_create_systemd_service()` — write systemd unit |
| 1086 | `ft_shield_enable_service()` — enable on boot |
| 1088 | `ft_shield_stop_old_daemon()` — kill any stale process |
| 1089–1116 | `fork()`: child redirects stdio to `/dev/null`, then `execl("/bin/ft_shield", ...)` — launches the installed daemon; parent `waitpid()` |

---

### `main(argc, argv)` — line 1121
```c
int main(int argc, char **argv)
```
**Purpose:** Entry point. Decides whether to install or run as daemon.

| Lines | What happens |
|---|---|
| 1132–1133 | `getuid() != 0` — exits immediately if not root |
| 1135 | `readlink("/proc/self/exe", exe_path, ...)` — resolves the actual path of the running binary |
| 1141–1151 | Compares `exe_path` to `/bin/ft_shield` (also tries `realpath()`) |
| 1152–1155 | **If already installed** → `ft_shield_daemon_start()` (become the backdoor daemon) / **If not installed** → `ft_shield_install()` (install first) |

---

## Program Flow

```
main()
 ├── check root (getuid)
 ├── readlink /proc/self/exe
 ├── already at /bin/ft_shield?
 │    YES → ft_shield_daemon_start()
 │           ├── ft_shield_daemonize()       (double-fork, setsid, /dev/null)
 │           ├── ft_shield_check_single_instance()  (PID file + fcntl lock)
 │           ├── ft_shield_setup_signals()
 │           ├── ft_shield_init_shared()     (mmap shared memory)
 │           ├── ft_shield_create_socket()   (TCP bind + listen)
 │           └── accept loop
 │                └── fork() child → ft_shield_handle_client()
 │                      ├── shell_ready?  → ft_shield_root_shell()
 │                      └── else          → ft_shield_authenticate()
 │                                              └── ft_shield_command_loop()
 │
 └── NO → ft_shield_install()
           ├── ft_quine()                    (write + compile source to /bin/ft_shield)
           ├── ft_shield_create_service()    (SysV init script)
           ├── ft_shield_create_systemd_service()  (systemd unit)
           ├── ft_shield_enable_service()    (systemctl enable)
           ├── ft_shield_stop_old_daemon()   (kill old PID)
           └── execl /bin/ft_shield          (launch daemon)
```