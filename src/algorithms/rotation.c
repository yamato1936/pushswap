#include "push_swap.h"

int	abs_i(int x)
{
	if (x < 0)
		return (-x);
	return (x);
}

static int	pair_cost(int a, int b)
{
	if ((a >= 0 && b >= 0) || (a <= 0 && b <= 0))
	{
		if (abs_i(a) > abs_i(b))
			return (abs_i(a));
		return (abs_i(b));
	}
	return (abs_i(a) + abs_i(b));
}

static void	consider(t_move *m, int a, int b)
{
	int	c;

	c = pair_cost(a, b) + 1;
	if (c < m->cost)
	{
		m->a = a;
		m->b = b;
		m->cost = c;
		m->score = c;
	}
}

t_move	rotation_cost(int i, int j, int m, int k)
{
	t_move	r;
	int		rev_a;
	int		rev_b;

	r.cost = INT_MAX;
	rev_a = 0;
	rev_b = 0;
	if (i)
		rev_a = i - m;
	if (j)
		rev_b = j - k;
	consider(&r, i, j);
	consider(&r, rev_a, rev_b);
	consider(&r, i, rev_b);
	consider(&r, rev_a, j);
	return (r);
}
