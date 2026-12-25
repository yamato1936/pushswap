#include "push_swap.h"

static int	match(char *a, char *b)
{
	while (*a && *a == *b)
	{
		a++;
		b++;
	}
	return (*a == *b);
}

static int	line_op(char *line)
{
	int	i;

	i = 0;
	while (i < 11)
	{
		if (match(line, op_name((t_op)i)))
			return (i);
		i++;
	}
	return (-1);
}

static int	execute(t_state *s)
{
	char	line[5];
	char	c;
	int		i;
	int		op;
	ssize_t	got;

	i = 0;
	got = read(0, &c, 1);
	while (got == 1)
	{
		if (i == 4 || c == '\0')
			return (0);
		line[i++] = c;
		if (c == '\n')
		{
			line[i] = '\0';
			op = line_op(line);
			if (op == -1)
				return (0);
			apply(s, (t_op)op);
			i = 0;
		}
		got = read(0, &c, 1);
	}
	return (got == 0 && i == 0);
}

int	main(int argc, char **argv)
{
	t_state	s;
	int		*ranks;
	int		n;
	int		ok;

	if (!parse_ints(argc, argv, &ranks, &n))
		return (error());
	if (!n)
		return (0);
	ok = state_init(&s, ranks, n);
	free(ranks);
	if (!ok)
		return (error());
	ok = execute(&s);
	if (ok && sorted(&s))
		ok = (write(1, "OK\n", 3) == 3);
	else if (ok)
		ok = (write(1, "KO\n", 3) == 3);
	state_free(&s);
	if (!ok)
		return (error());
	return (0);
}
