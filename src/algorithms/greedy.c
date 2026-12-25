#include "push_swap.h"

static int	count_keep(t_solver *p)
{
	int	i;
	int	n;

	i = 0;
	n = 0;
	while (i < p->n)
		n += p->keep[i++];
	return (n);
}

static void	push_sweep(t_solver *p, int mode, int left)
{
	int	x;

	while (p->s.a.len > left)
	{
		x = at(&p->s.a, 0);
		if (p->keep[x])
			emit(p, RA);
		else
		{
			emit(p, PB);
			if (mode == 2 && x < p->n / 2)
				emit(p, RB);
			if (mode == 3 && x < p->n / 3)
				emit(p, RB);
		}
	}
}

static void	push_greedy(t_solver *p, int left)
{
	t_move	m;

	while (p->s.a.len > left)
	{
		m = best_move(p, 0, 1);
		move_pair(p, m, PB);
	}
}

void	sort_greedy(t_solver *p, int offset, int mode)
{
	int		left;
	int		anchor;
	t_move	m;

	p->mode = mode;
	anchor = 0;
	if (mode >= 4)
		anchor = at(&p->s.a, offset);
	keep_lis(p, offset, anchor);
	left = count_keep(p);
	if (mode >= 8)
		push_chunks(p, left, p->n / (mode - 5) + 1);
	else if (mode % 4 < 2)
		push_greedy(p, left);
	else
		push_sweep(p, mode % 4, left);
	while (p->s.b.len)
	{
		m = best_move(p, 1, 0);
		move_pair(p, m, PA);
	}
	finish(p);
}
