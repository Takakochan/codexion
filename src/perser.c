#include "codection.h"


int error_num_parameter(int argc)
{
    if (argc != 9)
    {
        fprintf(stderr, "Error: Missing some parameter!\n");
        exit(EXIT_FAILURE);
    }
    return (1);
}

int is_valid_num(char *str)
{
    int i;

    i = 0;
    if (str[i] == '\0')
    {
        fprintf (stderr, "Error: invalid numeric argument\n");
        exit(EXIT_FAILURE);
    }
    while (str[i])
    {
        if (str[i] < '0' || str[i] > '9')
        {
            fprintf(stderr, "Error: invalid numeric argument '%s'\n", str);
            exit(EXIT_FAILURE);
        }
        i++;
    }
    return (1);
}

int is_fifo_edf(char *arg)
{
    if (strcmp(arg, "fifo") != 0 && strcmp(arg, "edf") != 0)
    {
        fprintf(stderr, "Error: Scheduler must be 'fifo' or 'edf'\n");
        exit(EXIT_FAILURE);
    }
    return (1);
}

int num_coders(char *str)
{
    if (atoi(str) == 0)
    {
        fprintf(stderr, "Error: number_of_coders must be greater than 0\n");
        exit(EXIT_FAILURE);
    }
    return (1);
}

int perser_error_hadler(int argc, char **argv)
{
    int i;

    error_num_parameter(argc);
    i = 1;
    while (i <= 7)
    {
        is_valid_num(argv[i]);
        i++;
    }
    num_coders(argv[1]);
    is_fifo_edf(argv[8]);
    return (1);
}


t_params perser(int argc, char **argv)
{
    t_params params;

    perser_error_hadler(argc, argv);
    params.number_of_coders = atoi(argv[1]);
    params.time_to_burnout = atoi(argv[2]);
    params.time_to_compile = atoi(argv[3]);
    params.time_to_debug = atoi(argv[4]);
    params.time_to_refactor = atoi(argv[5]);
    params.number_of_compiles_required = atoi(argv[6]);
    params.dongle_cooldown = atoi(argv[7]);
    params.scheduler = argv[8];
    is_fifo_edf(params.scheduler);
    return (params);
}

