/* ************************************************************************** */
/*                                                                            */
/*                                                        ::::::::            */
/*   eye.c                                              :+:    :+:            */
/*                                                     +:+                    */
/*   By: tkunugi <takakokunugi@gmail.com>             +#+                     */
/*                                                   +#+                      */
/*   Created: 2026/08/26 15:13:36 by tkunugi       #+#    #+#                 */
/*   Updated: 2026/09/25 08:52:31 by tkunugi       ########   odam.nl         */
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

/**
 * @brief [EN] Checks whether coder has gone too long without starting
 *        a compile. Returns true immediately if someone_died is
 *        already set (propagating the stop signal). A coder that has
 *        already reached number_of_compiles_required is exempted
 *        entirely — its thread has finished and its last_compiled
 *        will never be updated again, so without this check it would
 *        eventually look "stuck" and be flagged as a false burnout
 *        even though it already succeeded. Otherwise, if the time
 *        since last_compiled (the start of the last compile, or the
 *        simulation start if it never compiled) has reached
 *        time_to_burnout, marks the whole session as someone_died.
 *        [JA] coder が compile を開始しないまま長く経ちすぎていない
 *        かを確認する。すでに someone_died がセットされていれば
 *        （停止シグナルを伝播するため）即座に true を返す。すでに
 *        number_of_compiles_required 回に到達しているコーダーは
 *        完全に対象外にする――そのスレッドはもう終了していて
 *        last_compiled は二度と更新されないので、このチェックが
 *        無いと、実際には成功しているのに「サボっている」と誤解され
 *        て偽のburnoutと判定されてしまう。それ以外の場合、
 *        last_compiled（直前のcompileの開始時刻、一度もcompileして
 *        いなければシミュレーション開始時刻）からの経過時間が
 *        time_to_burnout に達していたら、session全体を someone_died
 *        状態にする。
 *
 * @param coder [EN] The coder to check.
 *              [JA] 確認対象のコーダー。
 * @return [EN] 1 if this coder just burned out or the session had
 *         already burned out, 0 otherwise (including when the coder
 *         has already finished).
 *         [JA] このコーダーが今burnoutしたか、すでにsessionが
 *         burnout状態だった場合は1。それ以外（すでに完了している
 *         場合を含む）は0。
 */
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
	if (coder->compile_count >= coder->session->parameter.number_of_compiles_required)
	{
		pthread_mutex_unlock(&coder->session->session_mutex);
		return (0);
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

/**
 * @brief [EN] Checks whether every coder has reached
 *        number_of_compiles_required compiles, meaning the simulation
 *        can stop successfully (as opposed to stopping because of a
 *        burnout).
 *        [JA] 全コーダーが number_of_compiles_required 回の
 *        コンパイルに到達しているかを確認する。到達していれば
 *        （burnoutによる停止ではなく）正常にシミュレーションを
 *        終了できる。
 *
 * @param session [EN] The session to check.
 *                [JA] 確認対象のsession。
 * @return [EN] 1 if every coder is done, 0 otherwise.
 *         [JA] 全員が完了していれば1、そうでなければ0。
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
 * @brief [EN] Reports that coder has burned out: prints the
 *        "<timestamp> <coder> burned out" line via write() inside
 *        log_mutex (so it can never interleave with a print_log line
 *        from another thread), then sets session->someone_died under
 *        session_mutex — the same lock every other reader/writer of
 *        that flag uses — and finally broadcasts on every dongle's
 *        condition variable so nothing is left waiting unnecessarily.
 *        Does not exit() the process: the caller (eying_on) simply
 *        returns after this, and every other thread notices
 *        someone_died on its own and unwinds normally through
 *        start_end_session's usual join/free path.
 *        [JA] coder がburnoutしたことを報告する： "<timestamp>
 *        <coder> burned out" という行を、log_mutex の中で write() を
 *        使って出力し（他スレッドの print_log の行と混ざることは
 *        ない）、そのあと session->someone_died を session_mutex――
 *        このフラグを読み書きする他の箇所と同じロック――の中で
 *        セットし、最後に各dongleの条件変数をbroadcastして、
 *        不要に待ち続けているスレッドが残らないようにする。
 *        exit()はしない：呼び出し元（eying_on）はこの後ただ
 *        returnするだけで、他の全スレッドはそれぞれ自分で
 *        someone_died に気付いて、start_end_session のいつもの
 *        join/free の流れで正常に終了する。
 *
 * @param coder [EN] The coder that burned out.
 *              [JA] burnoutしたコーダー。
 */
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


/**
 * @brief [EN] Thread entry point for the monitor: every 1ms, checks
 *        every coder for burnout and stops the simulation the moment
 *        one is found — printing the burnout line for that exact
 *        coder right here, rather than deferring it to main after all
 *        threads join, so the message reliably appears within a few
 *        milliseconds of the actual burnout. If no one has burned out,
 *        also checks whether every coder has finished, in which case
 *        it prints "finished" and stops.
 *        [JA] monitor スレッドのエントリーポイント。1msごとに全
 *        コーダーのburnoutを確認し、1人でも見つかった時点で
 *        シミュレーションを止める――その場でそのコーダーに対する
 *        burnoutログを出力する（全スレッドのjoin後にmainへ委ねる
 *        のではなく）ことで、実際のburnoutから数ミリ秒以内に
 *        確実にメッセージが出るようにしている。誰もburnoutして
 *        いなければ、全コーダーが完了したかも確認し、完了していれば
 *        "finished" を出力して止まる。
 *
 * @param arg [EN] The t_session to monitor, passed as void* per the
 *            pthread_create signature.
 *            [JA] 監視対象の t_session。pthread_create のシグネチャ
 *            に合わせて void* で受け取る。
 * @return [EN] Always NULL.
 *         [JA] 常に NULL。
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
			write(1,"finished\n", strlen("finished\n"));
			pthread_mutex_unlock(&session->log_mutex);
			return (NULL);
		}
		usleep(1000);
	}
	return (NULL);
}
