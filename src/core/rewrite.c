#include "push_swap.h"

/* Both pushes must have been effective. emit() filters no-ops. */
static int	push_pair(t_op a, t_op b)
{
	if ((a == PA && b == PB) || (a == PB && b == PA))
		return (-2);
	return (-1);
}

static int	rotate_mask(t_op op, int axis)
{
	int	sign;
	int	mask;

	sign = 1;
	mask = op - RA + 1;
	if (op >= RRA)
	{
		sign = -1;
		mask = op - RRA + 1;
	}
	if (mask & axis)
		return (sign);
	return (0);
}

static int	rotation_pair(t_op a, t_op b)
{
	int	x;
	int	y;
	int	base;

	x = rotate_mask(a, 1) + rotate_mask(b, 1);
	y = rotate_mask(a, 2) + rotate_mask(b, 2);
	if (!x && !y)
		return (-2);
	if (abs_i(x) > 1 || abs_i(y) > 1 || x * y < 0)
		return (-1);
	base = RA;
	if (x < 0 || y < 0)
		base = RRA;
	return (base + abs_i(x) + 2 * abs_i(y) - 1);
}

int	combine(t_op a, t_op b)
{
	int	mask;

	if (a <= SS && b <= SS)
	{
		mask = (a + 1) ^ (b + 1);
		if (!mask)
			return (-2);
		return (mask - 1);
	}
	if (a >= RA && b >= RA)
		return (rotation_pair(a, b));
	return (push_pair(a, b));
}

int	effective(t_state *s, t_op op)
{
	if (op == PA)
		return (s->b.len > 0);
	if (op == PB)
		return (s->a.len > 0);
	if (op == SA || op == RA || op == RRA)
		return (s->a.len > 1);
	if (op == SB || op == RB || op == RRB)
		return (s->b.len > 1);
	return (s->a.len > 1 || s->b.len > 1);
}
