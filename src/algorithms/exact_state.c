#include "push_swap.h"

int	small_key(t_state *s)
{
	int	i;
	int	k;

	i = 0;
	k = 0;
	while (i < s->a.len)
		k = (k << 3) | at(&s->a, i++);
	i = 0;
	while (i < s->b.len)
		k = (k << 3) | at(&s->b, i++);
	return ((k << 3) | s->a.len);
}

void	small_unpack(t_solver *p, int k)
{
	int	i;
	int	split;

	split = k & 7;
	k >>= 3;
	p->s.a.head = 0;
	p->s.b.head = 0;
	p->s.a.len = split;
	p->s.b.len = p->n - split;
	i = p->n - 1;
	while (i >= 0)
	{
		if (i < split)
			p->s.a.data[i] = k & 7;
		else
			p->s.b.data[i - split] = k & 7;
		k >>= 3;
		i--;
	}
}

