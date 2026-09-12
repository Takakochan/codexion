/* ************************************************************************** */
/*                                                                            */
/*                                                        ::::::::            */
/*   main.c                                             :+:    :+:            */
/*                                                     +:+                    */
/*   By: tkunugi <takakokunugi@gmail.com>             +#+                     */
/*                                                   +#+                      */
/*   Created: 2026/08/26 15:14:41 by tkunugi       #+#    #+#                 */
/*   Updated: 2026/09/12 00:07:22 by tkunugi       ########   odam.nl         */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

/**
 * @brief   Runs one full simulation: starts the monitor thread and
 *        one thread per coder, waits for all of them to finish (either
 *        every coder reached number_of_compiles_required or someone
 *        burned out), then frees every heap-allocated resource in the
 *        session.
 *          シミュレーションを1回実行する。monitorスレッドと
 *        コーダーごとのスレッドを起動し、全員が終わるのを待つ
 *        （全員が number_of_compiles_required に到達するか、
 *        誰かがburnoutするまで）。その後、session内でヒープ確保
 *        した資源をすべて解放する。
 *
 * @param session   The fully-initialized session to run and then
 *                free.
 *                  実行対象の、初期化済みsession。実行後は
 *                このsessionを解放する。
 */
void	start_end_session(t_session *session)
{
	int i;
	int N;
	pthread_t monitor_thread;

	pthread_create(&monitor_thread, NULL, eying_on, session);
	N = session->parameter.number_of_coders;
	i = 0;
	while (i < N)
	{
		pthread_create(&session->coders[i].thread, NULL, coder_workflow, &session->coders[i]);
		i++;
	}
	i = 0;
	while (i < N)
	{
		pthread_join(session->coders[i].thread, NULL);
		i++;
	}
	pthread_join(monitor_thread, NULL);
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
		free(session->coders);
	free(session);
}



/**
 * @brief   Program entry point. Parses and validates the command
 *        line arguments into a t_parameter, builds the t_session from
 *        it, and runs the simulation.
 *          プログラムのエントリーポイント。コマンドライン引数を
 *        解析・検証して t_parameter を作り、それを元に t_session を
 *        構築してシミュレーションを実行する。
 *
 * @param argc   Argument count (must be 9: program name + 8
 *             parameters).
 *               引数の数（プログラム名込みで9個であること）。
 * @param argv   Argument values: number_of_coders time_to_burnout
 *             time_to_compile time_to_debug time_to_refactor
 *             number_of_compiles_required dongle_cooldown scheduler.
 *               引数の中身：number_of_coders time_to_burnout
 *             time_to_compile time_to_debug time_to_refactor
 *             number_of_compiles_required dongle_cooldown scheduler。
 * @return   0 on a normal run, 1 if the session could not be
 *         allocated.
 *           正常終了なら0。sessionの確保に失敗した場合は1。
 */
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

