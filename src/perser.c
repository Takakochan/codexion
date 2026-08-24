#include <stdio.h>
#include <stdlib.h>
#include <string.h>


int error_num_parameter(int argc)
{
    if (argc != 9)
    {
        printf("Error: Missing some parameter!")
    }
}

void error_invalid_num(int count)
{
    printf("Error: invald ")
}
int is_valid_num(char *str)
{
    int i;

    i = 0;
    if (str[i] == '\0')
        return (0);
    while (str[i])
    {
        if (str[i] < '0' || str[i] > '9')
            return (0);
        i++;
    }
    return (1);
}

int is_fifo_edf(char *arg)
{
    int count = 0;
    if (strcmp(arg, "fifo") != 0 && strcmp(arg, "edf") != 0)
    {
        fprintf(stderr, "Error: Scheduler must be 'fifo' or 'edf'\n");
        exit(EXIT_FAILURE);
    }
    return (1);
}

int perser_error_hadler(int argc, char **argv)
{

}


void perser(int argc, char **argv)
{
    int number_of_coders = atoi(argv[1]);
    int time_to_burnout = atoi(argv[2]);
    int time_to_compile = atoi(argv[3]);
    int time_to_debug = atoi(argv[4]);
    int time_to_refactor = atoi(argv[5]);
    number_of_compiles_required = atoi(argv[6]);
    dongle_cooldown = atoi(argv[7]);
    scheduler = atoi(argv[8]);
}

