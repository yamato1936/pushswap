#include "push_swap.h"

static t_op	inverse(t_op op)
{
	if (op == PA)
		return (PB);
	if (op == PB)
		return (PA);
	if (op >= RA && op <= RR)
		return ((t_op)(op + 3));
	if (op >= RRA)
		return ((t_op)(op - 3));
	return (op);
}

static void	expand(t_solver *p, unsigned char *seen, int *q, int *end)
{
	int		op;
	int		k;
	int		current;

	current = q[0];
	op = 0;
	while (op < 11)
	{
		small_unpack(p, current);
		apply(&p->s, (t_op)op);
		k = small_key(&p->s);
		if (!seen[k])
		{
			seen[k] = inverse((t_op)op) + 1;
			*end += 1;
			q[*end] = k;
		}
		op++;
	}
}

static void	search(t_solver *p, unsigned char *seen, int start, int goal)
{
	int	q[QUEUE_COUNT + 1];
	int	front;
	int	end;

	front = 1;
	end = 1;
	q[1] = goal;
	seen[goal] = 255;
	while (!seen[start] && front <= end)
	{
		q[0] = q[front++];
		expand(p, seen, q, &end);
	}
	small_unpack(p, start);
	while (seen[small_key(&p->s)] != 255)
		emit(p, (t_op)(seen[small_key(&p->s)] - 1));
}

void	sort_exact(t_solver *p)
{
	unsigned char	*seen;
	int				start;
	int				goal;
	int				i;

	seen = malloc(KEY_COUNT);
	if (!seen)
	{
		sort_small(p);
		return ;
	}
	i = 0;
	while (i < KEY_COUNT)
		seen[i++] = 0;
	start = small_key(&p->s);
	goal = 0;
	i = 0;
	while (i < p->n)
		goal = (goal << 3) | i++;
	goal = (goal << 3) | p->n;
	search(p, seen, start, goal);
	free(seen);
}
