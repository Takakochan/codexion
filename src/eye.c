
#include "codexion.h"

void	is_he_burnedout(t_coder *coder)
{
	char	*timestamp;
	char	*coder_id_char;
	int	is_burned;
	is_burned = 0;

	pthread_mutex_lock(&coder->session->session_mutex);
	if (codexion_clock() - coder->last_compiled >= coder->session->parameter.time_to_burnout)
		is_burned = 1;
	pthread_mutex_unlock(&coder->session->session_mutex);

	if (is_burned)
	{
		pthread_mutex_lock(&coder->session->log_mutex);
		timestamp = ft_itoa(codexion_clock() - coder->session->start_time);
		coder_id_char = ft_itoa(coder->coder_id + 1);
		write(1, timestamp, strlen(timestamp));
		write(1, " ", 1);
		write(1, coder_id_char, strlen(coder_id_char));
		write(1, " burned out\n", strlen(" burned out\n"));
		pthread_mutex_unlock(&coder->session->log_mutex);
		exit(EXIT_FAILURE);
	}

}

int is_all_coder_done(t_session *session)
{
	int i;
	int count;
	i = 0;
	count = 0;
	pthread_mutex_lock(&session->session_mutex);
	while(i < session->parameter.number_of_coders)
	{
		if(session->coders[i].compile_count == session->parameter.number_of_compiles_required)
			count ++;
		i++;
	}
	pthread_mutex_unlock(&session->session_mutex);
	if (count == session->parameter.number_of_coders)
		return (1);
	return (0);
}

void *eying_on(void *arg)
{
	t_session *session;
	int	i;
	int	N;

	session = (t_session *)arg;
	N = session->parameter.number_of_coders;

	while (1)
	{
		i = 0;
		while (i < N)
		{
			is_he_burnedout(&session->coders[i]);
			i++;
		}
		if (is_all_coder_done(session))
		{
				pthread_mutex_lock(&session->log_mutex);
				fflush(stdout);
				printf("finished");
				pthread_mutex_unlock(&session->log_mutex);
				exit(EXIT_FAILURE);
		}
		usleep(1000);
	}
	return (NULL);
}
