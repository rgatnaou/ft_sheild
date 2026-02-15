#include "ft_shield.h"

static const unsigned char	g_encoded_pass[] = {
	0x6E, 0x68, 0x6E, 0x68, 0x00
};

void	ft_shield_decode_password(char *out, int max_len)
{
	int	i;
	int	len;

	len = ENCODED_PASS_LEN;
	if (len >= max_len)
		len = max_len - 1;

	i = 0;
	while (i < len)
	{
		out[i] = g_encoded_pass[i] ^ XOR_KEY;
		i++;
	}
	out[i] = '\0';
}

int	ft_shield_verify_password(const char *input)
{
	char	decoded[PASSWORD_MAX_LEN];
	int		result;

	if (!input)
		return (0);

	ft_shield_decode_password(decoded, sizeof(decoded));

	result = (strcmp(input, decoded) == 0);

	memset(decoded, 0, sizeof(decoded));

	return (result);
}

int	ft_shield_authenticate(int client_fd)
{
	char	buf[PASSWORD_MAX_LEN];
	int		n;

	while (1)
	{
		ft_shield_send(client_fd, "Keycode: ", 9);

		memset(buf, 0, sizeof(buf));
		n = ft_shield_recv(client_fd, buf, sizeof(buf));

		if (n <= 0)
			return (0);

		while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
		{
			n--;
			buf[n] = '\0';
		}

		if (ft_shield_verify_password(buf))
		{
			memset(buf, 0, sizeof(buf));
			return (1);
		}
	}
}
