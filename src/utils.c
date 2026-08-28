#include <stdio.h>
#include <sys/time.h>

long codexion_clock(void)
{
    struct timeval tv;
    
    if (gettimeofday(&tv, NULL) != 0)
        return (-1);
    return ((long)tv.tv_sec * 1000 + tv.tv_usec / 1000);
}