#ifndef PUSH_SWAP_H
# define PUSH_SWAP_H

# include <limits.h>
# include <stddef.h>
# include <stdlib.h>
# include <unistd.h>

# define KEY_COUNT 262144
# define QUEUE_COUNT 720

typedef enum e_op
{
	SA,
	SB,
	SS,
	PA,
	PB,
	RA,
	RB,
	RR,
	RRA,
	RRB,
	RRR
}	t_op;

typedef struct s_stack
{
	int	*data;
	int	cap;
	int	head;
	int	len;
}	t_stack;

typedef struct s_state
{
	t_stack	a;
	t_stack	b;
}	t_state;

typedef struct s_log
{
	t_op	*data;
	size_t	len;
	size_t	cap;
	int		ok;
}	t_log;

typedef struct s_move
{
	int	a;
	int	b;
	int	cost;
	int	score;
}	t_move;

typedef struct s_solver
{
	t_state	s;
	t_log	log;
	int		*pos;
	int		*keep;
	int		*prev;
	int		*tails;
	int		n;
	int		mode;
}	t_solver;

int		space(int c);
int		parse_number(const char **s, int *value);
int		parse_ints(int argc, char **argv, int **ranks, int *n);
int		compress(int *v, int *ranks, int n);
int		state_init(t_state *s, int *ranks, int n);
void	state_free(t_state *s);
void	state_reset(t_state *s, int *ranks, int n);
int		at(t_stack *s, int i);
void	push(t_stack *s, int value);
int		pop(t_stack *s);
void	swap(t_stack *s);
void	rotate(t_stack *s);
void	rev_rotate(t_stack *s);
void	apply(t_state *s, t_op op);
int		sorted(t_state *s);
void	log_init(t_log *l);
void	log_free(t_log *l);
void	record(t_log *l, t_op op);
int		combine(t_op a, t_op b);
int		effective(t_state *s, t_op op);
void	emit(t_solver *p, t_op op);
char	*op_name(t_op op);
int		error(void);
int		print_log(t_log *l);
int		abs_i(int x);
t_move	rotation_cost(int i, int j, int m, int k);
void	move_pair(t_solver *p, t_move m, t_op push_op);
void	positions(t_solver *p, t_stack *s, int ascending);
t_move	best_move(t_solver *p, int to_a, int keep_only);
void	finish(t_solver *p);
void	keep_lis(t_solver *p, int offset, int anchor);
void	sort_small(t_solver *p);
void	sort_exact(t_solver *p);
int		small_key(t_state *s);
void	small_unpack(t_solver *p, int k);
int		solve(int *ranks, int n, t_log *best);
int		solver_init(t_solver *p, int *ranks, int n);
void	solver_free(t_solver *p);
void	sort_greedy(t_solver *p, int offset, int mode);
void	push_chunks(t_solver *p, int left, int width);

#endif
