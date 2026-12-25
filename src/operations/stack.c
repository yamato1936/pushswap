#include "push_swap.h"

int	at(t_stack *s, int i)
{
	return (s->data[((size_t)s->head + i) % s->cap]);
}

void	push(t_stack *s, int value)
{
	if (s->head == 0)
		s->head = s->cap - 1;
	else
		s->head--;
	s->data[s->head] = value;
	s->len++;
}

int	pop(t_stack *s)
{
	int	x;

	x = s->data[s->head];
	s->head = (s->head + 1) % s->cap;
	s->len--;
	return (x);
}

void	swap(t_stack *s)
{
	int	i;
	int	tmp;

	if (s->len < 2)
		return ;
	i = (s->head + 1) % s->cap;
	tmp = s->data[s->head];
	s->data[s->head] = s->data[i];
	s->data[i] = tmp;
}
