/* ************************************************************************** */
/*                                                                            */
/*                                                        ::::::::            */
/*   eye.c                                              :+:    :+:            */
/*                                                     +:+                    */
/*   By: tkunugi <takakokunugi@gmail.com>             +#+                     */
/*                                                   +#+                      */
/*   Created: 2026/08/26 15:13:36 by tkunugi       #+#    #+#                 */
/*   Updated: 2026/09/16 09:52:16 by tkunugi       ########   odam.nl         */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

// int	is_he_burnedout(t_coder *coder)
// {
// 	pthread_mutex_lock(&coder->session->session_mutex);
// 	if (codexion_clock() - coder->last_compiled >= coder->session->parameter.time_to_burnout)
// 		 = 1;

// 	if (coder->session->someone_died == 1)
// 	{
// 		pthread_mutex_unlock(&coder->session->session_mutex);
// 		return (1);
// 	}
// 	pthread_mutex_unlock(&coder->session->session_mutex);
// 	return (0);
// }

int	is_he_burnedout(t_coder *coder)
{
	// 1. Lock the session mutex to read/write shared session state safely
	pthread_mutex_lock(&coder->session->session_mutex);

	// If someone already died, unlock and stop immediately
	if (coder->session->someone_died)
	{
		pthread_mutex_unlock(&coder->session->session_mutex);
		return (1);
	}

	// 2. Check the burnout condition
	// NOTE: If coder->last_compiled is modified by another thread,
	// you must protect that modification with this same session_mutex!
	if (codexion_clock() - coder->last_compiled >= coder->session->parameter.time_to_burnout)
	{
		coder->session->someone_died = 1;
		pthread_mutex_unlock(&coder->session->session_mutex);
		return (1);
	}

	pthread_mutex_unlock(&coder->session->session_mutex);
	return (0);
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

void burned_out(t_coder *coder)
{
	char	*timestamp;
	char	*coder_id_char;


	timestamp = ft_itoa(codexion_clock() - coder->session->start_time);
	coder_id_char = ft_itoa(coder->coder_id + 1);
	pthread_mutex_lock(&coder->session->log_mutex);
	write(1, timestamp, strlen(timestamp));
	write(1, " ", 1);
	write(1, coder_id_char, strlen(coder_id_char));
	write(1, " burned out\n", strlen(" burned out\n"));
	pthread_mutex_unlock(&coder->session->log_mutex);
	
	pthread_mutex_lock(&coder->session->session_mutex);
	coder->session->someone_died = 1;
	pthread_mutex_unlock(&coder->session->session_mutex);
	

	free(timestamp);
	free(coder_id_char);

	int N = coder->session->parameter.number_of_coders;
	int i = 0;
	pthread_mutex_lock(&coder->session->log_mutex);
	while (i < N)
	{
		pthread_mutex_lock(&coder->session->dongles[i].mutex);
		pthread_cond_broadcast(&coder->session->dongles[i].condition);
		pthread_mutex_unlock(&coder->session->dongles[i].mutex);
		i++;
	}
	pthread_mutex_unlock(&coder->session->log_mutex);
}

// void burned_out(t_coder *coder)
// {
// 	char	*timestamp;
// 	char	*coder_id_char;
// 	int		i;
// 	int		n;

// 	timestamp = ft_itoa(codexion_clock() - coder->session->start_time);
// 	coder_id_char = ft_itoa(coder->coder_id + 1);

// 	// 1. 出力とフラグ更新を完全に同じロックで守る
// 	pthread_mutex_lock(&coder->session->log_mutex);

// 	// すでに誰かが死亡ログを出していたら、二重出力しない
// 	if (coder->session->someone_died)
// 	{
// 		pthread_mutex_unlock(&coder->session->log_mutex);
// 		free(timestamp);
// 		free(coder_id_char);
// 		return ; // exit(0)せず関数を抜ける
// 	}

// 	coder->session->someone_died = 1;

// 	write(1, timestamp, strlen(timestamp));
// 	write(1, " ", 1);
// 	write(1, coder_id_char, strlen(coder_id_char));
// 	write(1, " burned out\n", strlen(" burned out\n"));

// 	free(timestamp);
// 	free(coder_id_char);

// 	// 2. コメントアウトされていた処理を復活（無限待機している他スレッドを安全に起こして終了させる）
// 	n = coder->session->parameter.number_of_coders;
// 	i = 0;
// 	while (i < n)
// 	{
// 		pthread_mutex_lock(&coder->session->dongles[i].mutex);
// 		pthread_cond_broadcast(&coder->session->dongles[i].condition);
// 		pthread_mutex_unlock(&coder->session->dongles[i].mutex);
// 		i++;
// 	}
// 	pthread_mutex_unlock(&coder->session->log_mutex);

// 	// 注意: ここで exit(0) するのではなく、このスレッドのメインループが
// 	// session->someone_died を検知して正常に return (NULL) するように設計してください。
// }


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
			if (is_he_burnedout(&session->coders[i]))
			{
				burned_out(&session->coders[i]);
				return (NULL);
			}
			i++;
		}
		if (is_all_coder_done(session))
		{
			pthread_mutex_lock(&session->log_mutex);
			write(1,"finished\n", strlen("finished\n"));
			pthread_mutex_unlock(&session->log_mutex);
			return (NULL);
		}
		usleep(1000);
	}
	return (NULL);
}
