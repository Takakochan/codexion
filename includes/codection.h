# ifndef CODEXION_H
# define CODEXION_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct s_params
{
	int		number_of_coders;
	int		time_to_burnout;
	int		time_to_compile;
	int		time_to_debug;
	int		time_to_refactor;
	int		number_of_compiles_required;
	int		dongle_cooldown;
	char	*scheduler;
}	t_params;

/*perser error */

int error_num_parameter(int argc);
int is_valid_num(char *str);
int is_fifo_edf(char *arg);
int num_coders(char *str);
int perser_error_hadler(int argc, char **argv);
t_params perser(int argc, char **argv);



# endif