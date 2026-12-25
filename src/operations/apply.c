#include "push_swap.h"

void	rotate(t_stack *s)
{
	int	x;

	if (s->len < 2)
		return ;
	x = pop(s);
	s->data[((size_t)s->head + s->len) % s->cap] = x;
	s->len++;
}

void	rev_rotate(t_stack *s)
{
	int	x;

	if (s->len < 2)
		return ;
	x = at(s, s->len - 1);
	s->len--;
	push(s, x);
}

void	apply(t_state *s, t_op op)
{
	if (op == SA || op == SS)
		swap(&s->a);
	if (op == SB || op == SS)
		swap(&s->b);
	if (op == PA && s->b.len)
		push(&s->a, pop(&s->b));
	if (op == PB && s->a.len)
		push(&s->b, pop(&s->a));
	if (op == RA || op == RR)
		rotate(&s->a);
	if (op == RB || op == RR)
		rotate(&s->b);
	if (op == RRA || op == RRR)
		rev_rotate(&s->a);
	if (op == RRB || op == RRR)
		rev_rotate(&s->b);
}
