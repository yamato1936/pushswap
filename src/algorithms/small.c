#include "push_swap.h"

static void	sort_three(t_solver *p)
{
	int	a;
	int	b;
	int	c;

	a = at(&p->s.a, 0);
	b = at(&p->s.a, 1);
	c = at(&p->s.a, 2);
	if (a > b && a > c)
		emit(p, RA);
	else if (b > a && b > c)
		emit(p, RRA);
	if (at(&p->s.a, 0) > at(&p->s.a, 1))
		emit(p, SA);
}

static void	push_min(t_solver *p)
{
	int	i;
	int	m;

	i = 1;
	m = 0;
	while (i < p->s.a.len)
	{
		if (at(&p->s.a, i) < at(&p->s.a, m))
			m = i;
		i++;
	}
	if (m <= p->s.a.len / 2)
	{
		while (m-- > 0)
			emit(p, RA);
	}
	else
	{
		while (m++ < p->s.a.len)
			emit(p, RRA);
	}
	emit(p, PB);
}

void	sort_small(t_solver *p)
{
	if (sorted(&p->s))
		return ;
	if (p->s.a.len == 2)
	{
		emit(p, SA);
		return ;
	}
	while (p->s.a.len > 3)
		push_min(p);
	sort_three(p);
	while (p->s.b.len)
		emit(p, PA);
}
