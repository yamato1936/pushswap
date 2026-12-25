#include "push_swap.h"

int	main(int argc, char **argv)
{
	int		*ranks;
	int		n;
	int		ok;
	t_log	log;

	if (!parse_ints(argc, argv, &ranks, &n))
		return (error());
	if (!n)
		return (0);
	ok = solve(ranks, n, &log);
	free(ranks);
	if (ok)
		ok = print_log(&log);
	log_free(&log);
	if (!ok)
		return (error());
	return (0);
}
