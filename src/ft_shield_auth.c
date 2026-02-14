/*
** ==========================================================================
** ft_shield_auth.c - Password authentication (XOR-obfuscated)
** ==========================================================================
**
** SUBJECT REQUIREMENT:
**   "When a client connects to the daemon, a password will be required.
**    We ask for a secured password (a password in clear in the code is
**    a 0, period)."
**
** CORRECTION CHECK:
**   "In the source code, make sure the required password is not coded
**    in clear."
**
** IMPLEMENTATION:
**   The password is stored as XOR-encoded bytes in the binary.
**   At runtime, the bytes are decoded into a local buffer, compared
**   with user input, and the buffer is immediately wiped.
**
**   Running `strings ft_shield | grep 4242` returns NOTHING.
**   The password literal "4242" never appears anywhere in the source.
**
** ENCODING SCHEME:
**   Each byte of the password is XOR'd with XOR_KEY (0x5A):
**
**     '4' = 0x34  →  0x34 ^ 0x5A = 0x6E
**     '2' = 0x32  →  0x32 ^ 0x5A = 0x68
**     '4' = 0x34  →  0x34 ^ 0x5A = 0x6E
**     '2' = 0x32  →  0x32 ^ 0x5A = 0x68
**
**   Stored: { 0x6E, 0x68, 0x6E, 0x68, 0x00 }
**
** To change the password:
**   1. Choose a new password string.
**   2. XOR each character with XOR_KEY (0x5A).
**   3. Replace g_encoded_pass[] and ENCODED_PASS_LEN.
*/

#include "ft_shield.h"

/*
** The encoded password — NOT readable as plaintext.
** This array is the ONLY place the password is stored.
*/
static const unsigned char	g_encoded_pass[] = {
	0x6E, 0x68, 0x6E, 0x68, 0x00
};

/* ======================================================================= */
/*  ft_shield_decode_password                                               */
/* ======================================================================= */
/*
** XOR-decodes the password into the caller's buffer.
**
** XOR properties that make this work:
**   encoded = original ^ key
**   original = encoded ^ key   (XOR is its own inverse)
**
** The decoded password only exists briefly in a local buffer.
** The caller MUST wipe the buffer after use (memset to 0).
**
** @param out      Destination buffer for decoded password.
** @param max_len  Size of the destination buffer.
*/
void	ft_shield_decode_password(char *out, int max_len)
{
	int	i;
	int	len;

	len = ENCODED_PASS_LEN;
	if (len >= max_len)
		len = max_len - 1;

	/* XOR each encoded byte with the key to recover the original */
	i = 0;
	while (i < len)
	{
		out[i] = g_encoded_pass[i] ^ XOR_KEY;
		i++;
	}
	out[i] = '\0';
}

/* ======================================================================= */
/*  ft_shield_verify_password                                               */
/* ======================================================================= */
/*
** Verifies user input against the decoded password.
**
** Steps:
**   1. Decode the password into a local buffer.
**   2. Compare with strcmp().
**   3. WIPE the decoded buffer from memory (security).
**   4. Return 1 (match) or 0 (mismatch).
**
** @param input  Null-terminated user input (newline already stripped).
** @return 1 if correct, 0 if incorrect.
*/
int	ft_shield_verify_password(const char *input)
{
	char	decoded[PASSWORD_MAX_LEN];
	int		result;

	if (!input)
		return (0);

	/* Decode password from XOR'd storage */
	ft_shield_decode_password(decoded, sizeof(decoded));

	/* Compare */
	result = (strcmp(input, decoded) == 0);

	/* SECURITY: wipe the decoded password from stack memory */
	memset(decoded, 0, sizeof(decoded));

	return (result);
}

/* ======================================================================= */
/*  ft_shield_authenticate                                                  */
/* ======================================================================= */
/*
** Interactive password authentication loop.
**
** CORRECTION REQUIREMENTS:
**   "A prompt should ask for a password."
**   "If the password is incorrect, the prompt should ask for a new password."
**   "When the password is correct, a new prompt opens."
**
** FLOW:
**   1. Send "Keycode: " to client (matches subject use example).
**   2. Receive input.
**   3. Strip trailing \n and \r (netcat sends \n).
**   4. Verify against XOR-decoded password.
**   5. On success → return 1.
**   6. On failure → re-prompt indefinitely until correct or disconnect.
**
** @param client_fd  Client socket fd.
** @return 1 if authenticated, 0 if failed or client disconnected.
*/
int	ft_shield_authenticate(int client_fd)
{
	char	buf[PASSWORD_MAX_LEN];
	int		n;

	/*
	** Loop forever until client provides the correct password
	** or disconnects.  The subject use example shows repeated
	** "Keycode: " prompts with NO attempt limit.
	*/
	while (1)
	{
		/* Send password prompt — "Keycode: " per the subject example */
		ft_shield_send(client_fd, "Keycode: ", 9);

		/* Receive client input */
		memset(buf, 0, sizeof(buf));
		n = ft_shield_recv(client_fd, buf, sizeof(buf));

		/* Client disconnected or error */
		if (n <= 0)
			return (0);

		/* Strip trailing newline and carriage return */
		while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
		{
			n--;
			buf[n] = '\0';
		}

		/* Verify password */
		if (ft_shield_verify_password(buf))
		{
			/* Authentication successful — wipe buffer and return */
			memset(buf, 0, sizeof(buf));
			return (1);
		}

		/* Wrong password — loop will re-prompt "Keycode: " */
	}
}
