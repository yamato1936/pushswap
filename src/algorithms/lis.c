#include "push_swap.h"

static int	find_slot(t_solver *p, int size, int value)
{
	int	lo;
	int	hi;
	int	mid;

	lo = 0;
	hi = size;
	while (lo < hi)
	{
		mid = lo + (hi - lo) / 2;
		if (p->tails[mid] < value)
			lo = mid + 1;
		else
			hi = mid;
	}
	return (lo);
}

static int	value_at(t_solver *p, int offset, int i, int anchor)
{
	int	x;

	x = at(&p->s.a, ((size_t)offset + i) % p->n);
	if (x < anchor)
		return (x + (p->n - anchor));
	return (x - anchor);
}

static int	lis(t_solver *p, int offset, int anchor)
{
	int	i;
	int	size;
	int	x;
	int	slot;

	i = 0;
	size = 0;
	while (i < p->n)
	{
		x = value_at(p, offset, i, anchor);
		slot = find_slot(p, size, x);
		p->prev[x] = -1;
		if (slot)
			p->prev[x] = p->tails[slot - 1];
		p->tails[slot] = x;
		if (slot == size)
			size++;
		i++;
	}
	return (p->tails[size - 1]);
}

void	keep_lis(t_solver *p, int offset, int anchor)
{
	int	i;
	int	x;
	int	original;

	i = 0;
	while (i < p->n)
		p->keep[i++] = 0;
	x = lis(p, offset, anchor);
	while (x != -1)
	{
		original = ((size_t)x + anchor) % p->n;
		p->keep[original] = 1;
		x = p->prev[x];
	}
}
