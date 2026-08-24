# ifndef CODEXION_H
# define CODEXION_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*perser error */

int error_num_parameter(int argc);
int is_valid_num(char *str);
int is_fifo_edf(char *arg);
int perser_error_hadler(int argc, char **argv);



# endif