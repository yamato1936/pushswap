#include "push_swap.h"

static void	together(t_solver *p, t_move *m)
{
	while (m->a > 0 && m->b > 0)
	{
		emit(p, RR);
		m->a--;
		m->b--;
	}
	while (m->a < 0 && m->b < 0)
	{
		emit(p, RRR);
		m->a++;
		m->b++;
	}
}

void	move_pair(t_solver *p, t_move m, t_op push_op)
{
	together(p, &m);
	while (m.a > 0)
	{
		emit(p, RA);
		m.a--;
	}
	while (m.a < 0)
	{
		emit(p, RRA);
		m.a++;
	}
	while (m.b > 0)
	{
		emit(p, RB);
		m.b--;
	}
	while (m.b < 0)
	{
		emit(p, RRB);
		m.b++;
	}
	emit(p, push_op);
}

void	finish(t_solver *p)
{
	int	i;

	i = 0;
	while (i < p->s.a.len && at(&p->s.a, i) != 0)
		i++;
	if (i <= p->s.a.len / 2)
	{
		while (i-- > 0)
			emit(p, RA);
	}
	else
	{
		while (i++ < p->s.a.len)
			emit(p, RRA);
	}
}
