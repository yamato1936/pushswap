#include "push_swap.h"

void	state_reset(t_state *s, int *ranks, int n)
{
	int	i;

	s->a.head = 0;
	s->a.len = n;
	s->b.head = 0;
	s->b.len = 0;
	i = 0;
	while (i < n)
	{
		s->a.data[i] = ranks[i];
		i++;
	}
}

int	state_init(t_state *s, int *ranks, int n)
{
	s->a.data = malloc(sizeof(int) * (size_t)n);
	s->b.data = malloc(sizeof(int) * (size_t)n);
	if (!s->a.data || !s->b.data)
	{
		state_free(s);
		return (0);
	}
	s->a.cap = n;
	s->b.cap = n;
	state_reset(s, ranks, n);
	return (1);
}

void	state_free(t_state *s)
{
	free(s->a.data);
	free(s->b.data);
}

int	sorted(t_state *s)
{
	int	i;

	if (s->b.len)
		return (0);
	i = 1;
	while (i < s->a.len)
	{
		if (at(&s->a, i - 1) > at(&s->a, i))
			return (0);
		i++;
	}
	return (1);
}
