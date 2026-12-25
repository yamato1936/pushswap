#include "push_swap.h"

int	solver_init(t_solver *p, int *ranks, int n)
{
	p->n = n;
	p->mode = 0;
	log_init(&p->log);
	if (!state_init(&p->s, ranks, n))
		return (0);
	p->pos = malloc(sizeof(int) * (size_t)n);
	p->keep = malloc(sizeof(int) * (size_t)n);
	p->prev = malloc(sizeof(int) * (size_t)n);
	p->tails = malloc(sizeof(int) * (size_t)n);
	if (!p->pos || !p->keep || !p->prev || !p->tails)
	{
		solver_free(p);
		return (0);
	}
	return (1);
}

void	solver_free(t_solver *p)
{
	state_free(&p->s);
	log_free(&p->log);
	free(p->pos);
	free(p->keep);
	free(p->prev);
	free(p->tails);
}

static void	take_best(t_solver *p, t_log *best)
{
	t_log	tmp;

	if (p->log.ok && sorted(&p->s)
		&& (!best->ok || p->log.len < best->len))
	{
		tmp = *best;
		*best = p->log;
		p->log = tmp;
	}
	p->log.len = 0;
	p->log.ok = 1;
}

static void	trials(t_solver *p, int *ranks, t_log *best)
{
	int	i;
	int	mode;
	int	count;

	count = 8;
	if (p->n < count)
		count = p->n;
	i = 0;
	while (i < count)
	{
		mode = 0;
		while (mode < 16)
		{
			state_reset(&p->s, ranks, p->n);
			sort_greedy(p, (int)((size_t)i * p->n / count), mode);
			take_best(p, best);
			mode++;
		}
		i++;
	}
}

int	solve(int *ranks, int n, t_log *best)
{
	t_solver	p;

	log_init(best);
	if (!solver_init(&p, ranks, n))
		return (0);
	best->ok = 0;
	if (sorted(&p.s))
		take_best(&p, best);
	else if (n <= 5)
	{
		sort_exact(&p);
		take_best(&p, best);
	}
	else
		trials(&p, ranks, best);
	solver_free(&p);
	return (best->ok);
}
