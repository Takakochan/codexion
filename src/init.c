/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   init.c                                             :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tkunugi <takakokunugi@gmail.com>           +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/28 13:49:03 by tkunugi           #+#    #+#             */
/*   Updated: 2026/09/12 14:23:19 by tkunugi          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

/**
 * @brief [EN] Allocates and initializes the N dongles shared by the
 *        coders: id, holder (starts free), cooldown bookkeeping,
 *        parameters, an empty wait queue, a back-pointer to the
 *        session, and the mutex/condition variable used to protect
 *        and arbitrate access to it.
 *        [JA] コーダー同士で共有する N個の dongle を確保・初期化する。
 *        id、holder（最初は誰も持っていない状態）、クールダウン管理用
 *        の値、パラメータ、空の待ち行列、session への逆ポインタ、
 *        そしてアクセス保護・調停に使う mutex と条件変数を設定する。
 *
 * @param params [EN] Simulation parameters, copied into every dongle
 *               (cooldown, scheduler, etc.).
 *               [JA] シミュレーションパラメータ。各dongleにコピー
 *               される（cooldownやschedulerなど）。
 * @param session [EN] The session these dongles belong to.
 *                [JA] これらのdongleが属するsession。
 * @param N [EN] Number of dongles to create (equals number_of_coders).
 *          [JA] 作成するdongleの数（number_of_coders と同じ）。
 * @return [EN] Newly malloc'd array of N dongles, or NULL on
 *         allocation failure.
 *         [JA] 新しく malloc された N個の dongle 配列。確保に失敗した
 *         場合は NULL。
 */
t_dongle	*init_dongles(t_parameter params, t_session *session, int N)
{

	t_dongle	*dongles;


	dongles = malloc(sizeof(t_dongle) * N);
	for (int i = 0; i < N; i++)
	{
		dongles[i].dongle_id = i;
		dongles[i].released_time = 0;
		dongles[i].holder = NULL;
		dongles[i].parameter = params;
		dongles[i].que.size = 0;
		dongles[i].session = session;
		pthread_mutex_init(&dongles[i].mutex, NULL);
		pthread_cond_init(&dongles[i].condition, NULL);
	}
	return (dongles);
}

/**
 * @brief [EN] Allocates and initializes the N coders. Each coder is
 *        seated in a ring: its left hand is dongle i and its right
 *        hand is dongle (i + 1) % N, so consecutive coders share one
 *        dongle (and, with N == 1, both hands point at the single
 *        dongle that exists).
 *        [JA] N人のコーダーを確保・初期化する。各コーダーは円環状に
 *        並び、左手は dongle i、右手は dongle (i + 1) % N を指す。
 *        これにより隣り合うコーダー同士は1つの dongle を共有する
 *        （N == 1 のときは、両手とも唯一存在する dongle を指す）。
 *
 * @param session [EN] The session these coders belong to (its
 *                dongles array must already be built).
 *                [JA] これらのコーダーが属するsession（dongles配列は
 *                先に構築済みであること）。
 * @param N [EN] Number of coders to create.
 *          [JA] 作成するコーダーの数。
 * @return [EN] Newly malloc'd array of N coders.
 *         [JA] 新しく malloc された N人分のコーダー配列。
 */
t_coder	*init_coders(t_session *session, int N)
{
	t_coder	*coders;

	coders = malloc(sizeof(t_coder) * N);
	for (int i = 0; i < N; i++)
	{
		coders[i].coder_id = i;
		coders[i].left_hand = &session->dongles[i];
		coders[i].right_hand = &session->dongles[(i + 1) % N];
		coders[i].last_compiled = session->start_time;
		coders[i].compile_count = 0;
		coders[i].session = session;
	}
	return (coders);
}

/**
 * @brief [EN] Builds the whole t_session for one simulation run:
 *        copies the parameters, records the start time, then builds
 *        the dongle array and the coder array (which references it),
 *        and initializes the session-wide mutexes.
 *        [JA] 1回のシミュレーション実行分の t_session をまるごと
 *        構築する。パラメータをコピーし、開始時刻を記録したうえで、
 *        dongle配列と（それを参照する）coder配列を構築し、
 *        session全体で使う mutex を初期化する。
 *
 * @param params [EN] Simulation parameters, already validated by the
 *               parser.
 *               [JA] パーサーで検証済みのシミュレーションパラメータ。
 * @return [EN] Newly malloc'd, fully-initialized session, or NULL if
 *         allocation failed.
 *         [JA] 新しく malloc された、初期化済みのsession。確保に
 *         失敗した場合は NULL。
 */
t_session	*init_session(t_parameter params)
{
	int			N;
	t_session	*session;

	N = params.number_of_coders;
	session = malloc(sizeof(t_session));
	if (!session)
		return (NULL);
	session->parameter = params;
	session->start_time = codexion_clock();
	session->dongles = init_dongles(params, session, N);
	if (!session->dongles)
		return (free(session), NULL);
	session->coders = init_coders(session, N);
	session->someone_died = 0;
	pthread_mutex_init(&session->session_mutex, NULL);
	pthread_mutex_init(&session->log_mutex, NULL);
	return (session);
}
