#include "push_swap.h"

static int	nearest(t_solver *p, int limit)
{
	int	i;
	int	j;
	int	x;

	i = 0;
	while (i <= p->s.a.len / 2)
	{
		x = at(&p->s.a, i);
		if (!p->keep[x] && x < limit)
			return (i);
		j = p->s.a.len - i;
		if (i && j != i)
		{
			x = at(&p->s.a, j);
			if (!p->keep[x] && x < limit)
				return (-i);
		}
		i++;
	}
	return (INT_MAX);
}

static void	bring(t_solver *p, int i)
{
	while (i > 0)
	{
		emit(p, RA);
		i--;
	}
	while (i < 0)
	{
		emit(p, RRA);
		i++;
	}
}

void	push_chunks(t_solver *p, int left, int width)
{
	int	limit;
	int	i;
	int	x;

	limit = width;
	while (p->s.a.len > left)
	{
		i = nearest(p, limit);
		if (i == INT_MAX)
		{
			if (limit > p->n - width)
				limit = p->n;
			else
				limit += width;
			continue ;
		}
		bring(p, i);
		x = at(&p->s.a, 0);
		emit(p, PB);
		if (x < limit - width / 2)
			emit(p, RB);
	}
}
