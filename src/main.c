#include "ft_shield.h"

int	main(int argc, char **argv)
{
	char	exe_path[PATH_MAX];
	char	resolved_install[PATH_MAX];
	ssize_t	len;
	int		is_installed;

	(void)argc;
	(void)argv;

	if (getuid() != 0)
		return (1);

	len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
	if (len < 0)
		return (1);
	exe_path[len] = '\0';

	is_installed = (strcmp(exe_path, INSTALL_PATH) == 0);
	if (!is_installed)
	{
		if (realpath(INSTALL_PATH, resolved_install) != NULL)
			is_installed = (strcmp(exe_path, resolved_install) == 0);
	}

	if (is_installed)
		ft_shield_daemon_start();
	else
		ft_shield_install();

	return (0);
}
