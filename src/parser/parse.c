#include "push_swap.h"

int	space(int c)
{
	return (c == ' ' || (c >= 9 && c <= 13));
}

static int	scan(const char *s, int *v, int *n)
{
	int	x;
	int	before;

	before = *n;
	while (*s)
	{
		while (space(*s))
			s++;
		if (!*s)
			break ;
		if (*n == INT_MAX || !parse_number(&s, &x))
			return (0);
		if (v)
			v[*n] = x;
		(*n)++;
	}
	return (*n != before);
}

static int	scan_args(int argc, char **argv, int *v, int *n)
{
	int	i;

	*n = 0;
	i = 1;
	while (i < argc)
	{
		if (!scan(argv[i], v, n))
			return (0);
		i++;
	}
	return (1);
}

int	parse_ints(int argc, char **argv, int **ranks, int *n)
{
	int	*v;
	int	ok;

	*ranks = NULL;
	if (!scan_args(argc, argv, NULL, n))
		return (0);
	if (*n == 0)
		return (1);
	if ((size_t)*n > (size_t)-1 / sizeof(int))
		return (0);
	v = malloc(sizeof(int) * (size_t)*n);
	*ranks = malloc(sizeof(int) * (size_t)*n);
	ok = v && *ranks && scan_args(argc, argv, v, n);
	if (ok)
		ok = compress(v, *ranks, *n);
	free(v);
	if (!ok)
	{
		free(*ranks);
		*ranks = NULL;
	}
	return (ok);
}
