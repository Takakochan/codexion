/* ************************************************************************** */
/*                                                                            */
/*                                                        ::::::::            */
/*   eye.c                                              :+:    :+:            */
/*                                                     +:+                    */
/*   By: tkunugi <takakokunugi@gmail.com>             +#+                     */
/*                                                   +#+                      */
/*   Created: 2026/08/26 15:13:36 by tkunugi       #+#    #+#                 */
/*   Updated: 2026/09/12 00:07:22 by tkunugi       ########   odam.nl         */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

/**
 * @brief   Checks whether coder has gone too long without starting
 *        a compile: if the time since last_compiled (the start of
 *        their last compile, or the simulation start if they never
 *        compiled) has reached time_to_burnout, marks the whole
 *        session as someone_died. Also returns true if someone_died
 *        was already set by a previous check (on this or another
 *        coder), so the monitor's caller can stop as soon as any
 *        coder has burned out.
 *          coder が compile を開始しないまま長く経ちすぎていない
 *        かを確認する。last_compiled（直前のcompileの開始時刻、
 *        一度もcompileしていなければシミュレーション開始時刻）から
 *        の経過時間が time_to_burnout に達していたら、session全体を
 *        someone_died状態にする。以前の確認（このcoder、あるいは
 *        他のcoderに対するもの）ですでに someone_died がセット
 *        済みの場合も true を返すので、呼び出し元のmonitorは誰か
 *        1人でもburnoutした時点ですぐ止まれる。
 *
 * @param coder   The coder to check.
 *                確認対象のコーダー。
 * @return   1 if this coder just burned out or the session had
 *         already burned out, 0 otherwise.
 *           このコーダーが今burnoutしたか、すでにsessionが
 *         burnout状態だった場合は1。それ以外は0。
 */
int	is_he_burnedout(t_coder *coder)
{
	pthread_mutex_lock(&coder->session->session_mutex);
	if (codexion_clock() - coder->last_compiled >= coder->session->parameter.time_to_burnout)
		coder->session->someone_died = 1;

	if (coder->session->someone_died)
	{
		pthread_mutex_unlock(&coder->session->session_mutex);
		return (1);
	}
	pthread_mutex_unlock(&coder->session->session_mutex);
	return (0);
}

/**
 * @brief   Checks whether every coder has reached
 *        number_of_compiles_required compiles, meaning the simulation
 *        can stop successfully (as opposed to stopping because of a
 *        burnout).
 *          全コーダーが number_of_compiles_required 回の
 *        コンパイルに到達しているかを確認する。到達していれば
 *        （burnoutによる停止ではなく）正常にシミュレーションを
 *        終了できる。
 *
 * @param session   The session to check.
 *                  確認対象のsession。
 * @return   1 if every coder is done, 0 otherwise.
 *           全員が完了していれば1、そうでなければ0。
 */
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

/**
 * @brief   Prints the "<timestamp> <coder> burned out" log line
 *        for coder, using write() (as required for this specific
 *        message) instead of printf. Serialized with the session's
 *        log_mutex, the same lock print_log uses, so this line can
 *        never interleave with a state-change log line.
 *          coder に対する "<timestamp> <coder> burned out" という
 *        ログ行を、（このメッセージについては規定により）printf
 *        ではなく write() を使って出力する。print_log と同じ
 *        session の log_mutex で直列化しているので、この行が
 *        状態変化のログ行と混ざることはない。
 *
 * @param coder   The coder that burned out.
 *                burnoutしたコーダー。
 */
void burned_out(t_coder *coder)
{
	char	*timestamp;
	char	*coder_id_char;

	pthread_mutex_lock(&coder->session->log_mutex);
	timestamp = ft_itoa(codexion_clock() - coder->session->start_time);
	coder_id_char = ft_itoa(coder->coder_id + 1);
	write(1, timestamp, strlen(timestamp));
	write(1, " ", 1);
	write(1, coder_id_char, strlen(coder_id_char));
	write(1, " burned out\n", strlen(" burned out\n"));
	pthread_mutex_unlock(&coder->session->log_mutex);
}

/**
 * @brief   Thread entry point for the monitor: every 1ms, checks
 *        every coder for burnout and stops the simulation the moment
 *        one is found — printing the burnout line for that exact
 *        coder right here, rather than deferring it to main after all
 *        threads join, so the message reliably appears within a few
 *        milliseconds of the actual burnout. If no one has burned out,
 *        also checks whether every coder has finished, in which case
 *        it prints "finished" and stops.
 *          monitor スレッドのエントリーポイント。1msごとに全
 *        コーダーのburnoutを確認し、1人でも見つかった時点で
 *        シミュレーションを止める――その場でそのコーダーに対する
 *        burnoutログを出力する（全スレッドのjoin後にmainへ委ねる
 *        のではなく）ことで、実際のburnoutから数ミリ秒以内に
 *        確実にメッセージが出るようにしている。誰もburnoutして
 *        いなければ、全コーダーが完了したかも確認し、完了していれば
 *        "finished" を出力して止まる。
 *
 * @param arg   The t_session to monitor, passed as void* per the
 *            pthread_create signature.
 *              監視対象の t_session。pthread_create のシグネチャ
 *            に合わせて void* で受け取る。
 * @return   Always NULL.
 *           常に NULL。
 */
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
				printf("finished\n");
				pthread_mutex_unlock(&session->log_mutex);
				return (NULL);
				// exit(1);
				// break;
		}
		usleep(1000);
	}
	return (NULL);
}
