
# ifndef CODEXION_H
# define CODEXION_H

# include <stdio.h>
# include <stdlib.h>
# include <string.h>
# include <pthread.h>


typedef struct s_parameter{
    int number_of_coders;
    int time_to_burnout;
    int time_to_compile;
    int time_to_debug;
    int time_to_refactor;
    int number_of_compiles_required;
    int dongle_cooldown;
    char    *scheduler;
} t_parameter;


typedef struct s_dongle{
    unsigned int dongle_id;
    long released_time;
    t_parameter parameter;
    pthread_mutex_t mutex;
    pthread_cond_t condition;
} t_dongle;


typedef struct s_coder{
    unsigned int coder_id;
    t_dongle *left_hand;
    t_dongle *right_hand;
    long last_compiled;
    unsigned int compile_count;
    pthread_cond_t condition;
} t_coder;


typedef struct s_session{
    t_parameter parameter;
    t_dongle *dongles;
    t_coder *coders;
    long start_time;
} t_session;

// t_dongle *init(
//     unsigned int dongle_id,
//     long released_time,
//     t_parameter parameter,
//     pthread_mutex_t mutex,
//     pthread_cond_t condition);
// t_dongle *init_dongles(t_parameter params, int N);
// t_coder *init_coders(t_parameter params, int N);
// t_session *init_session(t_parameter params);

// t_dongle *init(unsigned int dongle_id, long released_time, t_parameter s_parameter, pthread_mutex_t mutex, pthread_cond_t condition);
t_dongle *init_dongles(t_parameter params, int N);
t_coder *init_coders(t_parameter params, int N);
t_session *init_param(t_parameter params);

/*main*/

int main(int argc, char **argv);
int error_num_parameter(int argc);
int is_valid_num(char *str);
int is_fifo_edf(char *str);
int parser_error_handler(int argc, char **argv);

/*parser_init*/
t_parameter parser_init_param(int argc, char **argv);

/*init*/
t_dongle *init_dongles(t_parameter params, int N);
t_coder *init_coders(t_session *session, int N);
t_session *init_session(t_parameter params);

/* utils*/
long codexion_clock(void);
#endif
