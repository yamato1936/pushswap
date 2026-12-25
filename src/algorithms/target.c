#include "push_swap.h"

static int	mark(t_solver *p, t_stack *s, int asc)
{
	int	i;
	int	x;
	int	boundary;

	i = 0;
	while (i < p->n)
		p->pos[i++] = -1;
	i = 0;
	boundary = 0;
	while (i < s->len)
	{
		x = at(s, i);
		p->pos[x] = i;
		if ((asc && x < at(s, boundary))
			|| (!asc && x > at(s, boundary)))
			boundary = i;
		i++;
	}
	return (boundary);
}

/* For each absent rank, map to its successor (ascending) or
 * predecessor (descending) in the destination's cyclic order. */
void	positions(t_solver *p, t_stack *s, int ascending)
{
	int	i;
	int	next;

	next = mark(p, s, ascending);
	i = 0;
	if (ascending)
		i = p->n - 1;
	while (i >= 0 && i < p->n)
	{
		if (p->pos[i] >= 0)
			next = p->pos[i];
		else
			p->pos[i] = next;
		if (ascending)
			i--;
		else
			i++;
	}
}

static t_move	candidate(t_solver *p, int i, int to_a)
{
	t_move	m;
	int		x;

	if (to_a)
	{
		x = at(&p->s.b, i);
		m = rotation_cost(p->pos[x], i, p->s.a.len, p->s.b.len);
	}
	else
	{
		x = at(&p->s.a, i);
		m = rotation_cost(i, p->pos[x], p->s.a.len, p->s.b.len);
	}
	return (m);
}

t_move	best_move(t_solver *p, int to_a, int keep_only)
{
	t_move	best;
	t_move	m;
	t_stack	*src;
	int		i;

	src = &p->s.a;
	if (to_a)
		src = &p->s.b;
	positions(p, &p->s.b, 0);
	if (to_a)
		positions(p, &p->s.a, 1);
	best.cost = INT_MAX;
	i = 0;
	while (i < src->len)
	{
		if (!keep_only || !p->keep[at(src, i)])
		{
			m = candidate(p, i, to_a);
			if (m.cost < best.cost
				|| (m.cost == best.cost && p->mode % 2))
				best = m;
		}
		i++;
	}
	return (best);
}
