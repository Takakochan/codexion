/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.c                                             :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tkunugi <takakokunugi@gmail.com>           +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/26 15:14:41 by tkunugi           #+#    #+#             */
/*   Updated: 2026/09/15 12:29:54 by tkunugi          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

/**
 * @brief [EN] Runs one full simulation: starts the monitor thread and
 *        one thread per coder, waits for all of them to finish (a
 *        coder thread stops either once it has compiled enough times
 *        or once someone_died is set, and the monitor stops once it
 *        detects a burnout or sees everyone finished), then frees
 *        every heap-allocated resource in the session.
 *        [JA] シミュレーションを1回実行する。monitorスレッドと
 *        コーダーごとのスレッドを起動し、全員が終わるのを待つ
 *        （コーダーのスレッドは、必要な回数コンパイルし終えるか
 *        someone_diedがセットされたら止まり、monitorはburnoutを
 *        検知するか全員の完了を確認したら止まる）。その後、session内で
 *        ヒープ確保した資源をすべて解放する。
 *
 * @param session [EN] The fully-initialized session to run and then
 *                free.
 *                [JA] 実行対象の、初期化済みsession。実行後は
 *                このsessionを解放する。
 */
void start_end_session(t_session *session)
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
 * @brief [EN] Program entry point. Parses and validates the command
 *        line arguments into a t_parameter, builds the t_session from
 *        it, and runs the simulation.
 *        [JA] プログラムのエントリーポイント。コマンドライン引数を
 *        解析・検証して t_parameter を作り、それを元に t_session を
 *        構築してシミュレーションを実行する。
 *
 * @param argc [EN] Argument count (must be 9: program name + 8
 *             parameters).
 *             [JA] 引数の数（プログラム名込みで9個であること）。
 * @param argv [EN] Argument values: number_of_coders time_to_burnout
 *             time_to_compile time_to_debug time_to_refactor
 *             number_of_compiles_required dongle_cooldown scheduler.
 *             [JA] 引数の中身：number_of_coders time_to_burnout
 *             time_to_compile time_to_debug time_to_refactor
 *             number_of_compiles_required dongle_cooldown scheduler。
 * @return [EN] 0 on a normal run, 1 if the session could not be
 *         allocated.
 *         [JA] 正常終了なら0。sessionの確保に失敗した場合は1。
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

