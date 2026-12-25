#include "push_swap.h"

static int	signed_value(unsigned int x, int neg)
{
	if (neg && x == (unsigned int)INT_MAX + 1)
		return (INT_MIN);
	if (neg)
		return (-(int)x);
	return ((int)x);
}

int	parse_number(const char **s, int *value)
{
	unsigned int	x;
	unsigned int	limit;
	int				neg;

	neg = (**s == '-');
	if (**s == '+' || **s == '-')
		(*s)++;
	if (**s < '0' || **s > '9')
		return (0);
	x = 0;
	limit = (unsigned int)INT_MAX + neg;
	while (**s >= '0' && **s <= '9')
	{
		if (x > (limit - (**s - '0')) / 10)
			return (0);
		x = x * 10 + (**s - '0');
		(*s)++;
	}
	if (**s && !space(**s))
		return (0);
	*value = signed_value(x, neg);
	return (1);
}

