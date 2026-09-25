
# ==================== COLORS ====================
RED     := \033[0;31m
GREEN   := \033[0;32m
YELLOW  := \033[0;33m
BLUE    := \033[0;34m
RESET   := \033[0m

# ==================== PROGRAM NAMES ====================
NAME = codexion


# ==================== COMPILER ===================
CC = cc
CFLAGS = -Wall -Wextra -Werror -pthread	-I includes 
RM          := rm -f
RMDIR       := rm -rf
SRCS     	:= src/main.c src/parser.c src/init.c src/utils.c src/dongle.c src/coder.c src/eye.c src/heap.c
OBJS	    := $(SRCS:.c=.o) 

# ==================== RULES ====================
.PHONY: all clean fclean re bonus help test

all: $(NAME)

$(NAME): $(OBJS)
	$(CC)	$(CFLAGS) $(OBJS) -o $(NAME)

%.o: %.c
	$(CC)	$(CFLAGS)	-c $<	-o $@


# ==================== CLEAN ====================
clean:
	@echo "$(RED)Cleaning object files...$(RESET)"
	@$(RM) $(OBJS)
	@echo "$(GREEN)✓ Everything cleaned!$(RESET)"


fclean: clean
	@echo "$(RED)Removing executables...$(RESET)"
	@$(RM) $(NAME)
	@echo "$(GREEN)✓ Everything cleaned!$(RESET)"

re: fclean all

# ==================== TEST ====================
test: all
	@./tests/test_perser.sh
	@./tests/test_logic.sh