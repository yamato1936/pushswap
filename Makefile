NAME := push_swap
CHECKER := checker
CC := cc
CFLAGS := -Wall -Wextra -Werror -O2
CPPFLAGS := -Iinclude

COMMON := src/parser/parse.c src/parser/number.c src/parser/compress.c src/core/state.c \
	src/core/output.c src/operations/stack.c src/operations/apply.c
SOLVER := src/core/rewrite.c src/core/log.c src/core/solver.c src/algorithms/rotation.c \
	src/algorithms/execute_move.c src/algorithms/target.c \
	src/algorithms/lis.c src/algorithms/greedy.c src/algorithms/small.c \
	src/algorithms/exact.c src/algorithms/exact_state.c src/algorithms/chunk.c
OBJ := $(COMMON:.c=.o) $(SOLVER:.c=.o) src/main.o
BONUS_OBJ := $(COMMON:.c=.o) bonus/checker_bonus.o

all: $(NAME)

$(NAME): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $@

bonus: $(CHECKER)

$(CHECKER): $(BONUS_OBJ)
	$(CC) $(CFLAGS) $(BONUS_OBJ) -o $@

%.o: %.c include/push_swap.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(BONUS_OBJ)

fclean: clean
	rm -f $(NAME) $(CHECKER)

re: fclean
	$(MAKE) all

.PHONY: all bonus clean fclean re
