#ifndef FT_SHIELD_H
# define FT_SHIELD_H

# include <stdlib.h>
# include <string.h>
# include <stdio.h>
# include <unistd.h>
# include <sys/types.h>
# include <sys/socket.h>
# include <netinet/in.h>
# include <signal.h>
# include <sys/wait.h>
# include <fcntl.h>
# include <errno.h>
# include <pwd.h>
# include <sys/stat.h>
# include <sys/mman.h>
# include <limits.h>
# include <time.h>

# define SHIELD_PORT        4242
# define MAX_CLIENTS        3
# define BUFFER_SIZE        4096
# define PASSWORD_MAX_LEN   128
# define INSTALL_PATH       "/bin/ft_shield"
# define SERVICE_PATH       "/etc/init.d/ft_shield"
# define SYSTEMD_PATH       "/etc/systemd/system/ft_shield.service"
# define PID_FILE           "/var/run/ft_shield.pid"
# define LOG_FILE           "/var/run/.ft_shield.log"
# define DEFAULT_SHELL      "/bin/sh"
# define XOR_KEY            0x5A
# define ENCODED_PASS_LEN   4

typedef struct s_shared_state
{
	int		shell_ready;
	int		active_clients;
	long long	total_bytes_sent;
	long long	total_bytes_recv;
}	t_shared_state;

typedef struct s_daemon
{
	int				listen_socket;
	int				is_running;
	int				pid_fd;
	pid_t			daemon_pid;
	t_shared_state	*shared;
}	t_daemon;

extern t_daemon	g_daemon;

int		ft_shield_install(void);
int		ft_shield_copy_self(void);
int		ft_shield_create_service(void);
int		ft_shield_create_systemd_service(void);
int		ft_shield_enable_service(void);

void	ft_shield_daemon_start(void);
int		ft_shield_daemonize(void);
int		ft_shield_check_single_instance(void);
int		ft_shield_init_shared(void);
int		ft_shield_create_socket(void);

int		ft_shield_authenticate(int client_fd);
int		ft_shield_verify_password(const char *input);
void	ft_shield_decode_password(char *out, int max_len);

void	ft_shield_command_loop(int client_fd);
void	ft_shield_root_shell(int client_fd);

void	ft_shield_signal_handler(int sig);
void	ft_shield_sigchld_handler(int sig);
int		ft_shield_setup_signals(void);
void	ft_shield_cleanup(void);
void	ft_shield_silent_error(const char *msg);
char	*ft_shield_get_username(void);
void	ft_shield_log_action(const char *action);
int		ft_shield_send(int fd, const char *data, size_t len);
int		ft_shield_recv(int fd, char *buf, size_t size);

#endif
