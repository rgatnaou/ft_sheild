#include "ft_shield.h"

t_daemon	g_daemon = {
	.listen_socket = -1,
	.is_running = 0,
	.pid_fd = -1,
	.daemon_pid = 0,
	.shared = NULL
};

void	ft_shield_signal_handler(int sig)
{
	(void)sig;
	g_daemon.is_running = 0;
}

void	ft_shield_sigchld_handler(int sig)
{
	(void)sig;
}

int	ft_shield_setup_signals(void)
{
	struct sigaction	sa_term;
	struct sigaction	sa_chld;
	struct sigaction	sa_pipe;

	memset(&sa_term, 0, sizeof(sa_term));
	sa_term.sa_handler = ft_shield_signal_handler;
	sigemptyset(&sa_term.sa_mask);
	sa_term.sa_flags = SA_RESTART;
	if (sigaction(SIGTERM, &sa_term, NULL) < 0)
		return (-1);
	if (sigaction(SIGINT, &sa_term, NULL) < 0)
		return (-1);

	memset(&sa_chld, 0, sizeof(sa_chld));
	sa_chld.sa_handler = ft_shield_sigchld_handler;
	sigemptyset(&sa_chld.sa_mask);
	sa_chld.sa_flags = 0;
	if (sigaction(SIGCHLD, &sa_chld, NULL) < 0)
		return (-1);

	memset(&sa_pipe, 0, sizeof(sa_pipe));
	sa_pipe.sa_handler = SIG_IGN;
	sigemptyset(&sa_pipe.sa_mask);
	sa_pipe.sa_flags = 0;
	if (sigaction(SIGPIPE, &sa_pipe, NULL) < 0)
		return (-1);

	return (0);
}

void	ft_shield_cleanup(void)
{
	if (g_daemon.listen_socket >= 0)
	{
		close(g_daemon.listen_socket);
		g_daemon.listen_socket = -1;
	}

	if (g_daemon.pid_fd >= 0)
	{
		close(g_daemon.pid_fd);
		g_daemon.pid_fd = -1;
	}
	unlink(PID_FILE);

	if (g_daemon.shared)
	{
		munmap(g_daemon.shared, sizeof(t_shared_state));
		g_daemon.shared = NULL;
	}
}

void	ft_shield_silent_error(const char *msg)
{
	(void)msg;
}

char	*ft_shield_get_username(void)
{
	const char		*name;
	struct passwd	*pw;

	name = getenv("SUDO_USER");
	if (!name)
		name = getenv("USER");
	if (!name)
		name = getenv("LOGNAME");

	if (!name)
	{
		pw = getpwuid(getuid());
		if (pw)
			name = pw->pw_name;
	}

	if (!name)
		name = "unknown";

	return (strdup(name));
}

void	ft_shield_log_action(const char *action)
{
	int		fd;
	char	buf[512];
	time_t	now;
	int		len;

	if (!action)
		return ;

	now = time(NULL);
	len = snprintf(buf, sizeof(buf), "[%ld] %s\n", (long)now, action);
	if (len <= 0)
		return ;

	fd = open(LOG_FILE, O_WRONLY | O_CREAT | O_APPEND, 0600);
	if (fd < 0)
		return ;

	if (write(fd, buf, len) < 0) {}
	close(fd);
}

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
	if (g_daemon.shared)
		g_daemon.shared->total_bytes_sent += (long long)total;
	return ((int)total);
}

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
	if (g_daemon.shared && n > 0)
		g_daemon.shared->total_bytes_recv += (long long)n;
	return ((int)n);
}
