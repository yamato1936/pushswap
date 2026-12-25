#include "push_swap.h"

void	log_init(t_log *l)
{
	l->data = NULL;
	l->len = 0;
	l->cap = 0;
	l->ok = 1;
}

void	log_free(t_log *l)
{
	free(l->data);
	log_init(l);
}

static int	grow(t_log *l)
{
	t_op	*data;
	size_t	cap;
	size_t	i;

	cap = 128;
	if (l->cap)
		cap = l->cap * 2;
	if (cap < l->cap || cap > (size_t)-1 / sizeof(t_op))
		return (0);
	data = malloc(cap * sizeof(t_op));
	if (!data)
		return (0);
	i = 0;
	while (i < l->len)
	{
		data[i] = l->data[i];
		i++;
	}
	free(l->data);
	l->data = data;
	l->cap = cap;
	return (1);
}

void	record(t_log *l, t_op op)
{
	int	joined;

	if (!l->ok)
		return ;
	while (l->len)
	{
		joined = combine(l->data[l->len - 1], op);
		if (joined == -1)
			break ;
		l->len--;
		if (joined == -2)
			return ;
		op = (t_op)joined;
	}
	if (l->len == l->cap && !grow(l))
		l->ok = 0;
	if (l->ok)
		l->data[l->len++] = op;
}

void	emit(t_solver *p, t_op op)
{
	if (effective(&p->s, op))
	{
		apply(&p->s, op);
		record(&p->log, op);
	}
}
