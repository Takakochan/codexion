#include "codexion.h"
#include <pthread.h>
#include <stdio.h>

#include "codexion.h"


void start_end_session(t_session *session)
{
	int i;
	int N;
	pthread_t monitor_thread;

	N = session->parameter.number_of_coders;
	i = 0;
	while (i < N)
	{
		pthread_create(&session->coders[i].thread, NULL, coder_workflow, &session->coders[i]);
		i++;
	}
	pthread_create(&monitor_thread, NULL, eying_on, session);
	i = 0;
	while (i < N)
	{
		pthread_join(session->coders[i].thread, NULL);
		i++;
	}
	pthread_join(monitor_thread,NULL);

	if (session->dongles)
	{
		i = 0;
		while (i < N)
		{
			pthread_mutex_destroy(&session->dongles[i].mutex);
			pthread_cond_destroy(&session->dongles[i].condition);
			i++;
		}
		free (session->dongles);
	}
	if (session->coders)
	{
		// i = 0;
		// while(i < N)
		// {
		// 	pthread_cond_destroy(&session->coders[i].condition);
		// 	i++;
		// }
		free(session->coders);
	}
	free(session);
}



int	main(int argc, char **argv)
{
	t_parameter	params;
	t_session	*session;

	params = parser_init_param(argc, argv);
	session = init_session(params);
	if (!session)
		return (1);
	start_end_session(session);

	
	return (0);
}

