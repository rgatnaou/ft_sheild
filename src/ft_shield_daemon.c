#include "ft_shield.h"

int	ft_shield_daemonize(void)
{
	pid_t	pid;
	int		devnull;

	pid = fork();
	if (pid < 0)
		return (-1);
	if (pid > 0)
		_exit(0);

	if (setsid() < 0)
		return (-1);

	pid = fork();
	if (pid < 0)
		return (-1);
	if (pid > 0)
		_exit(0);

	if (chdir("/") < 0)
		return (-1);

	umask(0);

	close(STDIN_FILENO);
	close(STDOUT_FILENO);
	close(STDERR_FILENO);

	devnull = open("/dev/null", O_RDWR);
	if (devnull < 0)
		return (-1);

	dup2(devnull, STDIN_FILENO);
	dup2(devnull, STDOUT_FILENO);
	dup2(devnull, STDERR_FILENO);

	if (devnull > 2)
		close(devnull);

	return (0);
}

int	ft_shield_check_single_instance(void)
{
	int				fd;
	struct flock	fl;
	char			pid_str[32];
	int				len;

	fd = open(PID_FILE, O_CREAT | O_RDWR, 0644);
	if (fd < 0)
		return (-1);

	memset(&fl, 0, sizeof(fl));
	fl.l_type = F_WRLCK;
	fl.l_whence = SEEK_SET;
	fl.l_start = 0;
	fl.l_len = 0;

	if (fcntl(fd, F_SETLK, &fl) < 0)
	{
		close(fd);
		return (-1);
	}

	if (ftruncate(fd, 0) < 0)
	{
		close(fd);
		return (-1);
	}

	{
		pid_t	p;
		int		i;

		p = getpid();
		i = 0;
		if (p == 0)
			pid_str[i++] = '0';
		else
		{
			while (p > 0)
			{
				pid_str[i++] = '0' + (p % 10);
				p /= 10;
			}
		}
		{
			int	a;
			int	b;
			char	tmp;

			a = 0;
			b = i - 1;
			while (a < b)
			{
				tmp = pid_str[a];
				pid_str[a] = pid_str[b];
				pid_str[b] = tmp;
				a++;
				b--;
			}
		}
		pid_str[i++] = '\n';
		len = i;
	}
	if (write(fd, pid_str, len) < 0)
	{
		close(fd);
		return (-1);
	}

	return (fd);
}

int	ft_shield_init_shared(void)
{
	g_daemon.shared = mmap(
			NULL,
			sizeof(t_shared_state),
			PROT_READ | PROT_WRITE,
			MAP_SHARED | MAP_ANONYMOUS,
			-1,
			0
			);

	if (g_daemon.shared == MAP_FAILED)
	{
		g_daemon.shared = NULL;
		return (-1);
	}

	g_daemon.shared->shell_ready = 0;
	g_daemon.shared->active_clients = 0;
	g_daemon.shared->total_bytes_sent = 0;
	g_daemon.shared->total_bytes_recv = 0;

	return (0);
}

int	ft_shield_create_socket(void)
{
	struct sockaddr_in	addr;
	int					fd;
	int					reuse;

	fd = socket(AF_INET, SOCK_STREAM, 0);
	if (fd < 0)
		return (-1);

	reuse = 1;
	if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
	{
		close(fd);
		return (-1);
	}

	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(SHIELD_PORT);

	if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
	{
		close(fd);
		return (-1);
	}

	if (listen(fd, 5) < 0)
	{
		close(fd);
		return (-1);
	}

	return (fd);
}

static void	ft_shield_handle_client(int client_fd)
{
	if (g_daemon.shared->shell_ready)
	{
		g_daemon.shared->shell_ready = 0;
		ft_shield_root_shell(client_fd);
	}
	else
	{
		if (ft_shield_authenticate(client_fd))
			ft_shield_command_loop(client_fd);
	}
}

void	ft_shield_daemon_start(void)
{
	int					client_fd;
	struct sockaddr_in	client_addr;
	socklen_t			client_len;
	pid_t				child;

	if (ft_shield_daemonize() < 0)
		_exit(1);

	g_daemon.pid_fd = ft_shield_check_single_instance();
	if (g_daemon.pid_fd < 0)
		_exit(0);

	if (ft_shield_setup_signals() < 0)
		_exit(1);

	if (ft_shield_init_shared() < 0)
		_exit(1);

	g_daemon.listen_socket = ft_shield_create_socket();
	if (g_daemon.listen_socket < 0)
		_exit(1);

	g_daemon.is_running = 1;
	g_daemon.daemon_pid = getpid();

	while (g_daemon.is_running)
	{
		while (waitpid(-1, NULL, WNOHANG) > 0)
		{
			if (g_daemon.shared->active_clients > 0)
				g_daemon.shared->active_clients--;
		}

		client_len = sizeof(client_addr);
		client_fd = accept(g_daemon.listen_socket,
				(struct sockaddr *)&client_addr, &client_len);

		if (client_fd < 0)
		{
			if (errno == EINTR)
				continue ;
			continue ;
		}

		if (g_daemon.shared->active_clients >= MAX_CLIENTS)
		{
			ft_shield_send(client_fd,
				"ft_shield: Maximum clients reached.\n", 36);
			close(client_fd);
			continue ;
		}

		child = fork();
		if (child < 0)
		{
			close(client_fd);
			continue ;
		}

		if (child == 0)
		{
			close(g_daemon.listen_socket);
			ft_shield_handle_client(client_fd);
			close(client_fd);
			_exit(0);
		}

		g_daemon.shared->active_clients++;
		close(client_fd);
	}

	ft_shield_cleanup();
	_exit(0);
}
