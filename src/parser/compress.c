#include "push_swap.h"

int	compress(int *v, int *ranks, int n)
{
	int	i;
	int	j;
	int	rank;

	i = 0;
	while (i < n)
	{
		rank = 0;
		j = 0;
		while (j < n)
		{
			if (i != j && v[i] == v[j])
				return (0);
			if (v[j] < v[i])
				rank++;
			j++;
		}
		ranks[i++] = rank;
	}
	return (1);
}
