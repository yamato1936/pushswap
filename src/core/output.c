#include "push_swap.h"

char	*op_name(t_op op)
{
	char	*names[11];

	names[SA] = "sa\n";
	names[SB] = "sb\n";
	names[SS] = "ss\n";
	names[PA] = "pa\n";
	names[PB] = "pb\n";
	names[RA] = "ra\n";
	names[RB] = "rb\n";
	names[RR] = "rr\n";
	names[RRA] = "rra\n";
	names[RRB] = "rrb\n";
	names[RRR] = "rrr\n";
	return (names[op]);
}

int	error(void)
{
	if (write(2, "Error\n", 6) != 6)
		return (1);
	return (1);
}

int	print_log(t_log *l)
{
	size_t	i;
	size_t	n;
	char	*s;

	i = 0;
	while (i < l->len)
	{
		s = op_name(l->data[i++]);
		n = 0;
		while (s[n])
			n++;
		if (write(1, s, n) != (ssize_t)n)
			return (0);
	}
	return (1);
}
