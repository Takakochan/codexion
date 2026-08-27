# ifndef CODEXION_H
# define CODEXION_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

typedef struct s_params
{
	unsigned int		number_of_coders;
	unsigned int		time_to_burnout;
	unsigned int		time_to_compile;
	unsigned int		time_to_debug;
	unsigned int		time_to_refactor;
	unsigned int		number_of_compiles_required;
	unsigned int		dongle_cooldown;
	char	*scheduler;
}	t_params;

typedef struct s_dongle
{
	unsigned int	dongle_id;
	unsigned int	in_use;
	long			released_at_ms;
	pthread_mutex_t	lock;
	pthread_cond_t	cond;
}	t_dongle;


typedef struct s_coder
{
	unsigned int	coder_id;
	long 	compile_start;
    unsigned int    count;
	t_dongle		*left_dongle;
	t_dongle		*right_dongle;
    t_params        *params;
	pthread_t		thread;
}	t_coder;



/*perser error */

int error_num_parameter(int argc);
int is_valid_num(char *str);
int is_fifo_edf(char *arg);
int num_coders(char *str);
int perser_error_hadler(int argc, char **argv);
t_params perser(int argc, char **argv);



# endif