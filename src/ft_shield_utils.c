/*
** ==========================================================================
** ft_shield_utils.c - Signals, cleanup, and utility functions
** ==========================================================================
**
** Provides:
**   - Signal handlers (SIGTERM, SIGINT, SIGCHLD, SIGPIPE)
**   - Signal setup (sigaction configuration)
**   - Daemon cleanup (socket close, PID file removal, shared memory unmap)
**   - Network I/O helpers (send, recv with error handling)
**   - Username retrieval (for login display)
**   - Silent error function (no-op: daemon must never show errors)
**
** SUBJECT REQUIREMENT:
**   "No error message must appear during the creation or the use of the
**    binary on the targeted machine!!!!!!"
**
** CORRECTION CHECK:
**   "The trojan should never show any error message on the infected
**    computer (outport or log)."
*/

#include "ft_shield.h"

/*
** Global daemon instance — defined here, declared extern in header.
** All modules reference this single instance.
*/
t_daemon	g_daemon = {
	.listen_socket = -1,
	.is_running = 0,
	.pid_fd = -1,
	.daemon_pid = 0,
	.shared = NULL
};

/* ======================================================================= */
/*  ft_shield_signal_handler                                                */
/* ======================================================================= */
/*
** Handles SIGTERM and SIGINT signals.
**
** SIGTERM: sent by `kill <pid>` or `service ft_shield stop`.
** SIGINT:  sent by Ctrl+C (shouldn't happen for daemon, but handle it).
**
** Action: set is_running = 0 to break the accept loop gracefully.
** The daemon then proceeds to ft_shield_cleanup() and exits.
**
** WHY NOT exit() DIRECTLY:
**   Calling exit() from a signal handler is unsafe (not async-signal-safe).
**   Setting a flag and letting the main loop exit is the POSIX-correct way.
**
** @param sig  Signal number (SIGTERM or SIGINT).
*/
void	ft_shield_signal_handler(int sig)
{
	(void)sig;
	g_daemon.is_running = 0;
}

/* ======================================================================= */
/*  ft_shield_sigchld_handler                                               */
/* ======================================================================= */
/*
** Handles SIGCHLD — sent when a child process exits.
**
** PURPOSE:
**   This handler is intentionally EMPTY. Its only job is to exist
**   so that SIGCHLD interrupts the blocking accept() call.
**
**   When accept() is interrupted by SIGCHLD, it returns -1 with
**   errno == EINTR. The main loop then calls waitpid(WNOHANG) to
**   reap zombie children and decrement active_clients.
**
** WHY NOT waitpid() IN THE HANDLER:
**   We modify g_daemon.shared->active_clients in the main loop
**   instead of in the signal handler, because modifying shared
**   memory in a signal handler context could race with the main loop.
**
** @param sig  Signal number (SIGCHLD).
*/
void	ft_shield_sigchld_handler(int sig)
{
	(void)sig;
	/* Intentionally empty — just interrupts accept() */
}

/* ======================================================================= */
/*  ft_shield_setup_signals                                                 */
/* ======================================================================= */
/*
** Configures all signal handlers using sigaction().
**
** SIGNALS:
**   SIGTERM → ft_shield_signal_handler (graceful shutdown)
**   SIGINT  → ft_shield_signal_handler (graceful shutdown)
**   SIGCHLD → ft_shield_sigchld_handler (interrupt accept for reaping)
**   SIGPIPE → SIG_IGN (ignore broken pipe from dead clients)
**
** WHY sigaction() INSTEAD OF signal():
**   sigaction() is the POSIX-standard way. It provides:
**   - Explicit control over SA_RESTART behavior.
**   - No undefined behavior between signal delivery and handler reset.
**   - Reliable signal semantics across all UNIX systems.
**
** SA_RESTART:
**   For SIGTERM/SIGINT: we use SA_RESTART so other syscalls aren't
**   interrupted unnecessarily.
**   For SIGCHLD: we DO NOT use SA_RESTART, because we WANT accept()
**   to be interrupted so we can reap children promptly.
**
** @return 0 on success, -1 on failure.
*/
int	ft_shield_setup_signals(void)
{
	struct sigaction	sa_term;
	struct sigaction	sa_chld;
	struct sigaction	sa_pipe;

	/* --- SIGTERM and SIGINT: graceful shutdown --- */
	memset(&sa_term, 0, sizeof(sa_term));
	sa_term.sa_handler = ft_shield_signal_handler;
	sigemptyset(&sa_term.sa_mask);
	sa_term.sa_flags = SA_RESTART;
	if (sigaction(SIGTERM, &sa_term, NULL) < 0)
		return (-1);
	if (sigaction(SIGINT, &sa_term, NULL) < 0)
		return (-1);

	/* --- SIGCHLD: interrupt accept() for zombie reaping --- */
	memset(&sa_chld, 0, sizeof(sa_chld));
	sa_chld.sa_handler = ft_shield_sigchld_handler;
	sigemptyset(&sa_chld.sa_mask);
	sa_chld.sa_flags = 0; /* NO SA_RESTART — let accept() return EINTR */
	if (sigaction(SIGCHLD, &sa_chld, NULL) < 0)
		return (-1);

	/*
	** --- SIGPIPE: ignore ---
	** When a client disconnects abruptly, writing to their socket
	** generates SIGPIPE. Default action kills the process.
	** We ignore it and let send() return -1/EPIPE instead.
	*/
	memset(&sa_pipe, 0, sizeof(sa_pipe));
	sa_pipe.sa_handler = SIG_IGN;
	sigemptyset(&sa_pipe.sa_mask);
	sa_pipe.sa_flags = 0;
	if (sigaction(SIGPIPE, &sa_pipe, NULL) < 0)
		return (-1);

	return (0);
}

/* ======================================================================= */
/*  ft_shield_cleanup                                                       */
/* ======================================================================= */
/*
** Releases all daemon resources on shutdown.
**
** CALLED BY: main accept loop after is_running becomes 0.
**
** RESOURCES CLEANED:
**   1. Listening socket (close)
**   2. PID file lock fd (close — releases fcntl lock)
**   3. PID file itself (unlink)
**   4. Shared memory mapping (munmap)
**
** ORDER MATTERS:
**   - Close PID fd BEFORE unlinking the file.
**   - Close socket BEFORE munmap (children might still reference shared).
*/
void	ft_shield_cleanup(void)
{
	/* Close the listening socket */
	if (g_daemon.listen_socket >= 0)
	{
		close(g_daemon.listen_socket);
		g_daemon.listen_socket = -1;
	}

	/* Release PID file lock and remove file */
	if (g_daemon.pid_fd >= 0)
	{
		close(g_daemon.pid_fd);
		g_daemon.pid_fd = -1;
	}
	unlink(PID_FILE);

	/* Unmap shared memory */
	if (g_daemon.shared)
	{
		munmap(g_daemon.shared, sizeof(t_shared_state));
		g_daemon.shared = NULL;
	}
}

/* ======================================================================= */
/*  ft_shield_silent_error                                                  */
/* ======================================================================= */
/*
** Intentional no-op: the daemon must NEVER display error messages.
**
** SUBJECT:
**   "No error message must appear during the creation or the use of the
**    binary on the targeted machine!!!!!!"
**
** CORRECTION:
**   "The trojan should never show any error message on the infected
**    computer (outport or log)."
**
** This function exists as a documentation marker. Code that would
** normally log errors calls this instead, making it clear that the
** suppression is intentional.
**
** @param msg  Error message (ignored).
*/
void	ft_shield_silent_error(const char *msg)
{
	(void)msg;
	/* Intentionally silent — per subject requirements */
}

/* ======================================================================= */
/*  ft_shield_get_username                                                  */
/* ======================================================================= */
/*
** Retrieves the login name of the current user.
**
** SUBJECT:
**   "When launching ft_shield, it will only show your login on the
**    standard output."
**
** CORRECTION:
**   "The student's login is visible on the standard output."
**
** APPROACH:
**   1. Try getenv("SUDO_USER") — set by sudo to the ORIGINAL user.
**      Without this, running `sudo ./ft_shield` would print "root".
**   2. Try getenv("USER") — fastest, set by shell.
**   3. Try getenv("LOGNAME") — POSIX standard.
**   4. Try getpwuid(getuid()) — fallback via passwd database.
**   5. Return "unknown" if all fail.
**
** @return Dynamically allocated string (caller must free), or NULL.
*/
char	*ft_shield_get_username(void)
{
	const char		*name;
	struct passwd	*pw;

	/*
	** Check SUDO_USER first — when running `sudo ./ft_shield`,
	** USER is "root" but SUDO_USER is the student's real login.
	** The subject requires showing the student login, not "root".
	*/
	name = getenv("SUDO_USER");
	if (!name)
		name = getenv("USER");
	if (!name)
		name = getenv("LOGNAME");

	/* Fall back to password database lookup */
	if (!name)
	{
		pw = getpwuid(getuid());
		if (pw)
			name = pw->pw_name;
	}

	/* Last resort */
	if (!name)
		name = "unknown";

	return (strdup(name));
}

/* ======================================================================= */
/*  ft_shield_send                                                          */
/* ======================================================================= */
/*
** Sends data to a client socket, handling partial writes.
**
** WHY NOT just send() once:
**   send() may write fewer bytes than requested (partial write).
**   This happens under heavy load or with large buffers.
**   We loop until all bytes are sent or an error occurs.
**
** EINTR HANDLING:
**   If send() is interrupted by a signal, we retry.
**   This is standard practice for robust network I/O.
**
** @param fd    Client socket descriptor.
** @param data  Pointer to data to send.
** @param len   Number of bytes to send.
** @return Number of bytes sent, or -1 on error.
*/
int	ft_shield_send(int fd, const char *data, size_t len)
{
	ssize_t	sent;
	size_t	total;

	total = 0;
	while (total < len)
	{
		sent = send(fd, data + total, len - total, 0);
		if (sent < 0)
		{
			if (errno == EINTR)
				continue ;
			return (-1);
		}
		if (sent == 0)
			return (-1);
		total += (size_t)sent;
	}
	return ((int)total);
}

/* ======================================================================= */
/*  ft_shield_recv                                                          */
/* ======================================================================= */
/*
** Receives data from a client socket.
**
** Unlike send(), we do NOT loop — a single recv() is sufficient
** for command input. The client sends a line, we read what's
** available, and process it.
**
** BUFFER HANDLING:
**   We read at most (size - 1) bytes and null-terminate the buffer.
**   This ensures the returned string is always safe for str*() functions.
**
** RETURN VALUES:
**   > 0  : Number of bytes received.
**   == 0 : Client closed connection (EOF).
**   < 0  : Error (checked errno for EINTR).
**
** @param fd    Client socket descriptor.
** @param buf   Destination buffer.
** @param size  Buffer size (including space for null terminator).
** @return Number of bytes received, 0 on EOF, -1 on error.
*/
int	ft_shield_recv(int fd, char *buf, size_t size)
{
	ssize_t	n;

	n = recv(fd, buf, size - 1, 0);
	if (n < 0)
	{
		if (errno == EINTR)
			return (0);
		return (-1);
	}
	buf[n] = '\0';
	return ((int)n);
}
